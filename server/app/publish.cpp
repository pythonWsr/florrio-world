#include "app/session.hpp"
#include "app/session_profile.hpp"
#include "app/world_projection.hpp"
#include "app/world_router.hpp"
#include "wire/combat_projection.hpp"
#include "wire/npc_projection.hpp"
#include "wire/projection.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <deque>
#include <iterator>
#include <limits>

namespace florr::app {

namespace {
constexpr std::size_t min_capture_observers_per_job = 12;
constexpr std::size_t min_projection_observers_per_job = 16;
constexpr std::size_t max_projection_jobs_per_map = 4;

struct WorldCapture {
  const world::WorldInstance& instance;
  std::vector<const LogicalSession*> observers;
  std::vector<world::SnapshotSelection> parts;

  void collect(std::size_t part) {
    auto& selection = parts[part];
    const auto begin = observers.size() * part / parts.size();
    const auto end = observers.size() * (part + 1) / parts.size();
    selection.interests.reserve(end - begin);
    // Each job owns its marks. AOI IDs are live; a prior handle must still
    // match the world and generation before it can claim a slot.
    std::vector<std::uint8_t> marked;
    const auto add = [&](core::EntityId id, bool live) {
      if (id.slot < marked.size() && marked[id.slot]) return;
      if (!live && !instance.bodies().find(id)) return;
      if (id.slot >= marked.size()) marked.resize(static_cast<std::size_t>(id.slot) + 1);
      marked[id.slot] = 1;
      selection.render.push_back(id);
    };
    for (auto i = begin; i < end; ++i) {
      const auto& state = *observers[i];
      const auto* player = instance.players().find_life(state.life);
      const auto* body = player ? instance.bodies().find(player->body) : nullptr;
      const auto player_position = body ? body->position : instance.spawn_point();
      const auto center = world_interest_center(state, player_position);
      const auto extents = world_interest_extents(state);
      auto ids = instance.interest_ids(center, extents, state.account);
      for (const auto id : ids) add(id, true);
      selection.interests.push_back({state.account, center, extents, std::move(ids)});
      for (const auto& [id, handle] : state.wire_handles) add(id, false);
      for (const auto& [id, retiring] : state.retiring_entities) {
        add(id, false);
        add(retiring.pickup_target, false);
      }
    }
  }

  std::unique_ptr<world::WorldSnapshot> freeze(std::uint64_t floor, const world::TickTasks& tasks) {
    instance.prepare_visibility();
    tasks.for_each(parts.size(), 1, [&](std::size_t i) { collect(i); });
    auto& selection = parts.front();
    selection.interests.reserve(observers.size());
    std::size_t render_count{};
    for (const auto& part : parts) render_count += part.render.size();
    selection.render.reserve(render_count);
    for (std::size_t i = 1; i < parts.size(); ++i) {
      auto& part = parts[i];
      selection.render.insert(selection.render.end(), part.render.begin(), part.render.end());
      selection.interests.insert(selection.interests.end(),
                                 std::make_move_iterator(part.interests.begin()),
                                 std::make_move_iterator(part.interests.end()));
    }
    // Remote squad/guild references need flowers, not their surroundings.
    instance.players().for_each_present([&](const auto& record) {
      if (record.body.valid()) selection.render.push_back(record.body);
    });
    return std::make_unique<world::WorldSnapshot>(instance, floor, std::move(selection), tasks);
  }
};

bool world_projection_credit(const LogicalSession& state) {
  std::size_t retained_records{};
  std::size_t retained_bytes{};
  for (const auto& entry : state.pending) {
    retained_records += entry.records.size() + entry.deleted.size();
    retained_bytes += entry.deleted.size() * sizeof(std::uint32_t);
    for (const auto& record : entry.records) {
      retained_bytes += record.size();
    }
    for (const auto& command : entry.commands) {
      retained_bytes += command.size();
    }
  }
  // A wide Antennae view can fill the consumer's next frame by itself. Wait
  // for its cumulative receipt before generating more work, leaving all
  // projection caches and event cursors untouched. The next projection then
  // describes the latest authority instead of retaining obsolete deltas.
  // One complete view is always admitted, so the bound is this credit plus
  // one world-capacity-limited projection, regardless of receipt latency.
  return state.pending.size() < limits::maximum_projection_pending_records &&
         retained_records < limits::maximum_projection_retained_records &&
         retained_bytes < limits::maximum_projection_retained_bytes;
}
}  // namespace

void Session::prepare_world_input() {
  const auto* world = state_->world;
  if (state_->is_split()) {
    const auto& primary = state_->split_parts[0];
    auto slots = core::talent_effects(primary.talents).slots;
    for (const auto locked : world->locked_equipment_slots(state_->account)) {
      slots = std::max(slots, locked + 1);
    }
    const auto equipped_end = primary.equipment.begin() +
                              std::min(slots, primary.equipment.size());
    if (std::none_of(primary.equipment.begin(), equipped_end, [](const auto& item) {
          return item.type == world::client_petal(world::Petal::splitter);
        })) {
      unsplit_session(true);
      state_->profile_refresh_pending = true;
    }
  }
  const auto* base_record = world->players().find_account(state_->account);
  if (!state_->is_split() && state_->playing && world->player_can_split(state_->account)) {
    const auto slots = world->talent_stats(state_->account).slots;
    const auto splitter_type = world::client_petal(world::Petal::splitter);
    std::optional<std::uint8_t> best_rarity;
    for (std::size_t s = 0; s < std::min<std::size_t>(slots, state_->equipment.size()); ++s) {
      if (state_->equipment[s].type == splitter_type &&
          (!best_rarity || state_->equipment[s].rarity > *best_rarity)) {
        best_rarity = state_->equipment[s].rarity;
      }
    }
    if (best_rarity) {
      begin_split(*best_rarity);
    }
  }
  if (state_->is_split()) {
    if (base_record && base_record->phase != sim::PlayerPhase::departed && base_record->body.valid()) {
      sync_split_world();
      const auto previous_part0_life = state_->split_parts[0].life;
      if (previous_part0_life.valid() && previous_part0_life != base_record->life) {
        state_->base_player_handle = next_player_handle(state_->base_player_handle);
      }
      for (auto& part : state_->split_parts) {
        if (const auto* rec = world->players().find_account(part.account)) {
          part.life = rec->life;
          part.body = rec->body;
        }
      }
      const auto active_idx = std::min(state_->active_split_part, state_->split_parts.size() - 1);
      state_->active_split_part = active_idx;
      const auto& active = state_->split_parts[active_idx];
      if (state_->life != active.life || state_->body != active.body) {
        state_->life = active.life;
        state_->body = active.body;
        if (const auto found = state_->wire_handles.find(active.body);
            found != state_->wire_handles.end()) {
          state_->entity_handle = found->second;
        } else if (active_idx == 0) {
          state_->entity_handle = state_->base_player_handle;
        } else if (active.body.valid()) {
          state_->entity_handle = state_->allocate_handle();
          state_->wire_handles[active.body] = state_->entity_handle;
        }
        state_->follow_pending = true;
        state_->pending_input.reset();
        if (!state_->transfer_pending && active.life.valid()) {
          if (const auto* rec = world->players().find_life(active.life);
              rec && rec->phase == sim::PlayerPhase::alive) {
            const std::uint8_t held_buttons =
                state_->last_input && (state_->last_input->buttons & 3u)
                    ? static_cast<std::uint8_t>(state_->last_input->buttons & 3u)
                    : state_->last_alive_buttons;
            if (held_buttons) {
              sim::PlayerInput carried = state_->last_input.value_or(sim::PlayerInput{});
              carried.sequence = std::max<std::uint32_t>(1, carried.sequence);
              carried.buttons = held_buttons;
              carried.distance = 0;
              state_->pending_input = carried;
            }
            state_->revive_input_pending = true;
          }
        }
        clear_petal_slots(*state_, state_->pending_deletions);
        state_->last_npc_interaction.clear();
      }
    }
  } else if (base_record) {
    if (state_->life.valid() && state_->life != base_record->life) {
      state_->base_player_handle = next_player_handle(state_->base_player_handle);
      state_->entity_handle = state_->base_player_handle;
      state_->follow_pending = true;
      state_->pending_input.reset();
      state_->revive_input_pending = false;
      state_->last_confirmed_tick = 0;
      state_->receipt_floor = state_->transfer_pending
          ? std::numeric_limits<std::uint32_t>::max() : state_->world_tick + 1;
      if (!state_->transfer_pending && base_record->phase == sim::PlayerPhase::alive) {
        const std::uint8_t held_buttons =
            state_->last_input && (state_->last_input->buttons & 3u)
                ? static_cast<std::uint8_t>(state_->last_input->buttons & 3u)
                : state_->last_alive_buttons;
        if (held_buttons) {
          sim::PlayerInput carried = state_->last_input.value_or(sim::PlayerInput{});
          carried.sequence = std::max<std::uint32_t>(1, carried.sequence);
          carried.buttons = held_buttons;
          carried.distance = 0;
          state_->pending_input = carried;
        }
        state_->revive_input_pending = true;
      }
    }
    state_->life = base_record->life;
    state_->body = base_record->body;
  }
  // Destination presentation raises its receipt floor inside tick_world. Input
  // preparation now precedes that projection, so retain input until the
  // destination baseline has been emitted and its floor can be acknowledged.
  if (state_->transfer_pending ||
      state_->transfer_animation != LogicalSession::TransferAnimation::none) return;
  if (state_->pending_input && state_->life.valid() &&
      state_->last_confirmed_tick >= state_->receipt_floor) {
    state_->world->enqueue_input(state_->active_connection(connection_), state_->life,
                                  *state_->pending_input);
    state_->pending_input.reset();
    state_->revive_input_pending = false;
  }
}

Bytes Session::encode_snapshot(std::uint32_t tick, std::span<const std::uint32_t> deleted,
                               std::span<const Bytes> records, std::span<const Bytes> commands,
                               PhaseDurations* phases) {
  PhaseTimer timer{phases ? phases->encoding : sessions_.phases.encoding};
  mark_reliable(tick);
  return codec_.encode_server(
      wire::snapshot_frame(state_->epoch, tick, state_->request_ack, deleted, records, commands));
}

void Session::tick_world(Publication& publication, PhaseDurations& phases, PublishViews& views) {
  auto& result = publication.result;
  auto& frames = result.frames;
  if (!publication.world_credit) {
    const auto tick = ++state_->world_tick;
    const std::array<Bytes, 1> clock{world_clock_record()};
    frames.push_back(encode_snapshot(tick, {}, clock, {}, &phases));
    sent_ += frames.size();
    return;
  }
  const auto world = published_world(*state_);
  std::vector<Bytes> records;
  std::vector<Bytes> commands;
  if (state_->transfer_animation == LogicalSession::TransferAnimation::queued) {
    state_->transfer_animation_started = std::chrono::steady_clock::now();
    if (state_->transfer_source_spin_completed) {
      state_->transfer_animation_started -= std::chrono::milliseconds(1000);
      // Publish the final authoritative source endpoint even if the last
      // simulation tick moved after the last ordinary source projection.
      append_transfer_motion(*state_, 0, records);
    } else {
      records.push_back(
          wire::warp_spin_delta(state_->transfer_source_handle, state_->transfer_source_flags));
    }
    state_->transfer_animation = LogicalSession::TransferAnimation::spinning;
  }
  if (state_->transfer_animation == LogicalSession::TransferAnimation::retiring) {
    records.push_back(
        wire::warp_departed_delta(state_->transfer_source_handle, state_->transfer_source_flags));
    state_->transfer_animation = LogicalSession::TransferAnimation::departing;
  }
  const auto animation_elapsed =
      std::chrono::steady_clock::now() - state_->transfer_animation_started;
  if (state_->transfer_animation == LogicalSession::TransferAnimation::spinning &&
      !state_->transfer_source_spin_completed) {
    append_transfer_motion(
        *state_, std::min(1.0, std::chrono::duration<double>(animation_elapsed).count()), records);
  }
  if (state_->transfer_animation == LogicalSession::TransferAnimation::spinning &&
      animation_elapsed >= std::chrono::milliseconds(1000)) {
    records.push_back(
        wire::warp_departure_delta(state_->transfer_source_handle, state_->transfer_source_flags));
    commands.push_back(wire::warp_transition_command(true));
    for (const auto& petal : state_->transfer_source_petals) {
      records.push_back(wire::health_delta(petal.handle, 0, 1));
      records.push_back(wire::entity_render_flags_delta(petal.handle, 1));
    }
    state_->transfer_source_petals.clear();
    // The recording clears field67 with the disappearance update, while its
    // independent camera coordinates remain at the departure location.
    records.push_back(wire::view_delta(view_handle, 0));
    state_->transfer_animation = LogicalSession::TransferAnimation::retiring;
  }
  const bool departing =
      state_->transfer_animation == LogicalSession::TransferAnimation::spinning ||
      state_->transfer_animation == LogicalSession::TransferAnimation::retiring ||
      (state_->transfer_animation == LogicalSession::TransferAnimation::departing &&
       animation_elapsed < std::chrono::milliseconds(2040));
  if (state_->transfer_animation == LogicalSession::TransferAnimation::departing && !departing) {
    state_->transfer_animation = LogicalSession::TransferAnimation::none;
    state_->receipt_floor = state_->world_tick + 1;
  }
  struct FeedbackEvent {
    std::uint32_t index{};
    std::uint8_t pass{};
    core::EntityId entity;
    const world::event::Feedback* feedback{};
    std::uint32_t handle{};
    double max_health{};
    world::EntityKind kind{world::EntityKind::projectile};
    core::AccountId owner;
  };
  const auto& events = views.events(state_->event_cursor);
  const auto cursor = state_->event_cursor;
  std::vector<FeedbackEvent> feedback_events;
  const auto collect_visible_impacts = [&](std::uint8_t pass) {
    if (events.impact_head_by_slot.empty()) return;
    for (const auto& [entity, handle] : state_->wire_handles) {
      if (entity.slot >= events.impact_head_by_slot.size()) continue;
      std::uint32_t idx = events.impact_head_by_slot[entity.slot];
      if (idx == PublishEvents::invalid_impact || events.impacts[idx].sequence <= cursor) {
        continue;
      }
      double max_health = 0.0;
      auto kind = world::EntityKind::projectile;
      core::AccountId owner;
      bool cached_loaded = false;
      for (; idx != PublishEvents::invalid_impact; idx = events.impact_next[idx]) {
        const auto& event = events.impacts[idx];
        if (event.sequence <= cursor) break;
        if (event.entity != entity) continue;
        if (event.feedback.damage() && !event.feedback.flash() &&
            !state_->owns_account(event.feedback.hit.source.account)) {
          continue;
        }
        if (!cached_loaded) {
          cached_loaded = true;
          if (const auto cached = state_->last_entities.find(entity);
              cached != state_->last_entities.end()) {
            max_health = cached->second.max_health;
            kind = cached->second.kind;
            owner = cached->second.owner;
          }
        }
        feedback_events.push_back(
            {idx, pass, entity, &event.feedback, handle, max_health, kind, owner});
      }
    }
  };
  collect_visible_impacts(0);
  // A natural entrance already spent its cancelable 1000 ms in the source
  // simulation. Direct developer transfers retain that spin as presentation;
  // both paths keep the source image through native fade/view closure (~1040 ms).
  std::vector<std::uint32_t> deleted;
  if (!departing) {
    deleted = std::move(state_->pending_deletions);
    state_->pending_deletions.clear();
    // Deletions precede records in the snapshot. A destination baseline can
    // therefore use the source slots with newer generations in the same tick.
    recycle_wire_handles(*state_, deleted);
  }
  const auto* player = world->players().find_life(state_->life);
  // The client follows the zero-health body until the player leaves the run.
  bool baseline_snapshot = false;
  if (!departing && player != nullptr &&
      std::as_const(*world).bodies().find(player->body) != nullptr) {
    if (!state_->world_baseline || state_->spawn_pending) {
      baseline_snapshot = true;
      records = world_baseline_records(*state_, phases, state_->transfer_pending, views, commands);
      append_pyramid_map_command(*state_, commands, true);
      if (state_->transfer_pending) {
        state_->receipt_floor = state_->world_tick + 1;
        commands.push_back(wire::warp_transition_command(false));
      }
      state_->transfer_pending = false;
      state_->spawn_pending = false;
    } else {
      records = world_delta_records(*state_, phases, views, commands);
      append_pyramid_map_command(*state_, commands);
      deleted.insert(deleted.end(), state_->pending_deletions.begin(),
                     state_->pending_deletions.end());
      state_->pending_deletions.clear();
    }
  }
  const bool very_crowded_view = state_->wire_handles.size() > 240;
  const bool extreme_crowded_view = state_->wire_handles.size() > 400;
  if (!departing) {
    collect_visible_impacts(1);
    for (const auto* next : events.after(events.effects, cursor)) {
      const auto& event = *next;
      if (const auto* chat = event.get<world::event::NpcChat>();
          chat && state_->social_settings.local_chat && player) {
        const auto source = state_->last_entities.find(event.entity);
        const auto handle = state_->wire_handles.find(event.entity);
        const auto* listener = std::as_const(*world).bodies().find(player->body);
        if (source != state_->last_entities.end() && handle != state_->wire_handles.end() && listener &&
            (listener->position - event.position).squared_length() <= 1800 * 1800) {
          const auto& speaker = source->second;
          const auto type = world::client_entity_type(speaker.kind, speaker.petal, speaker.mob,
                                                       speaker.map_object);
          commands.push_back(wire::npc_chat_command(
              {type, chat->key(), handle->second, region_handle, event.position, chat->argument()}));
        }
      }
      if (const auto* arc = event.get<world::event::LightningArc>();
          arc && (!very_crowded_view || state_->owns_account(arc->source.account) ||
                  event.entity == state_->body) &&
          (state_->last_entities.contains(event.entity) ||
           state_->last_entities.contains(arc->source.entity))) {
        commands.push_back(wire::lightning_arc_command(static_cast<float>(arc->from.x),
                                                       static_cast<float>(arc->from.y),
                                                       static_cast<float>(event.position.x),
                                                       static_cast<float>(event.position.y)));
      }
      if (event.is<world::event::DamageDodged>() &&
          (!very_crowded_view || event.entity == state_->body)) {
        const auto target = state_->last_entities.find(event.entity);
        const auto handle = state_->wire_handles.find(event.entity);
        if (target != state_->last_entities.end() && handle != state_->wire_handles.end()) {
          const auto kind = target->second.kind;
          if (kind == world::EntityKind::player || kind == world::EntityKind::mob) {
            commands.push_back(wire::combat_number_command(
                handle->second, 0, kind == world::EntityKind::player ? 5 : 4));
          }
        }
      }
    }
  }
  const auto tick = ++state_->world_tick;
  if (!feedback_events.empty()) {
    std::sort(feedback_events.begin(), feedback_events.end(),
              [](const FeedbackEvent& a, const FeedbackEvent& b) {
                return a.index != b.index ? a.index < b.index : a.pass < b.pass;
              });
    std::size_t write = 0;
    for (std::size_t read = 0; read < feedback_events.size(); ++read) {
      if (write > 0 && feedback_events[write - 1].index == feedback_events[read].index) {
        auto& prev = feedback_events[write - 1];
        const auto& dup = feedback_events[read];
        if (!prev.handle) prev.handle = dup.handle;
        if (prev.max_health <= 0 && dup.max_health > 0) {
          prev.max_health = dup.max_health;
          prev.kind = dup.kind;
          prev.owner = dup.owner;
        }
        continue;
      }
      if (write != read) feedback_events[write] = feedback_events[read];
      ++write;
    }
    feedback_events.resize(write);
  }
  std::set<std::uint32_t> flashed;
  for (const auto& pending : feedback_events) {
    if (!pending.handle || pending.max_health <= 0) {
      continue;
    }
    const auto& feedback = *pending.feedback;
    if (feedback.damage()) {
      const auto& hit = feedback.hit;
      const auto damage = hit.damage > 0 ? hit.damage : -feedback.delta;
      // Both Sewers recordings omit numeric flower damage, while retaining
      // native Evade and healing labels. Mob damage retains its original color.
      // Native damage labels and dummy statistics belong to the damage owner.
      if (pending.kind == world::EntityKind::mob && state_->owns_account(hit.source.account)) {
        const auto kind = hit.kind == world::DamageKind::poison      ? 1
                          : hit.kind == world::DamageKind::lightning ? 2
                                                                    : 0;
        commands.push_back(wire::combat_number_command(pending.handle, damage, kind));
      }
      // Recorded snapshots keep every damage number, but flash each target
      // only for its first hit in that projection (before later hits merge).
      // Hit flash also shakes the followed flower's camera. Continuous poison
      // and periodic Sponge repayments have no fresh impact; initial absorption
      // and immediate debt release still flash.
      const bool own_flash =
          pending.entity == state_->body || state_->owns_account(hit.source.account);
      if (feedback.flash() && (!extreme_crowded_view || own_flash || flashed.size() < 16) &&
          flashed.insert(pending.handle).second) {
        commands.push_back(feedback.sponge
                               ? wire::hit_flash_command(pending.handle, std::uint8_t{0})
                               : wire::hit_flash_command(pending.handle, damage, pending.max_health));
      }
    } else if (pending.kind == world::EntityKind::player ||
               pending.kind == world::EntityKind::mob) {
      const bool keep_heal =
          !very_crowded_view || pending.entity == state_->body ||
          (pending.owner.valid() &&
           (state_->owns_account(pending.owner) ||
            std::ranges::find(state_->squad_accounts, world->owner_account(pending.owner)) !=
                state_->squad_accounts.end()));
      if (keep_heal) {
        commands.push_back(wire::healing_number_command(pending.handle, feedback.delta));
      }
    }
  }
  state_->event_cursor = world->event_cursor();
  // Clocks are replaced in every live snapshot, so a resume needs only the
  // retained entity changes and the next current clock, not old clock deltas.
  records.push_back(world_clock_record());
  // Like the recordings, combat commands follow the entity block in the same
  // snapshot. Its tick tag suppresses effects when the projection is replayed.
  for (const auto& cmd : commands) {
    phases.bandwidth.combat_cmd_bytes += cmd.size();
  }
  auto encoded = encode_snapshot(tick, deleted, records, commands, &phases);
  if (baseline_snapshot) {
    phases.bandwidth.world_baseline_bytes += encoded.size();
  } else {
    phases.bandwidth.world_delta_bytes += encoded.size();
  }
  frames.push_back(std::move(encoded));
  // Retained projections replay in their original tick order. Later full
  // records use a new generation, so even a delayed old delete cannot remove
  // a slot's new occupant in the original client.
  recycle_wire_handles(*state_, deleted);
  records.pop_back();  // Clock records are ephemeral and never replayed.
  if (!records.empty() || !deleted.empty() || !commands.empty()) {
    state_->last_projection_tick = tick;
    state_->pending.push_back({std::move(records), std::move(deleted), tick, std::move(commands)});
  }
  sent_ += frames.size();
}

void Session::append_profile_update(std::vector<Bytes>& frames, std::uint32_t tick,
                                    bool allow_throttle,
                                    std::optional<std::uint64_t> known_version) {
  if (state_->profile_version == state_->sent_profile_version && !state_->ban_profile_pending &&
      !state_->profile_refresh_pending) {
    return;
  }
  if (allow_throttle && !state_->ban_profile_pending && !state_->profile_refresh_pending &&
      sessions_.passive_profile_interval() > std::chrono::milliseconds::zero() &&
      state_->last_profile_sent != std::chrono::steady_clock::time_point{}) {
    const auto* player =
        state_->world ? state_->world->players().find_life(state_->life) : nullptr;
    const bool alive = player && player->phase == sim::PlayerPhase::alive;
    if (alive && std::chrono::steady_clock::now() - state_->last_profile_sent <
                     sessions_.passive_profile_interval()) {
      return;
    }
  }
  const auto effective_version =
      (!state_->ban_profile_pending && !state_->profile_refresh_pending) ? known_version
                                                                         : std::nullopt;
  std::vector<wire::ReliableCommand> commands;
  if (!append_profile_commands(commands, tick, effective_version)) return;
  queue_reliable(commands);
  const auto before = frames.size();
  flush_reliable(frames);
  for (std::size_t i = before; i < frames.size(); ++i) {
    sessions_.phases.bandwidth.profile_bytes += frames[i].size();
  }
}

Result Session::resume_world() {
  // Every projection-bearing snapshot belongs to one physical TCP stream.
  // Taking over an existing pool must establish the same replay/rebuild barrier
  // as reconnecting after the last socket closed, before emitting new ticks.
  state_->publisher_connection = connection_;
  std::vector<Bytes> reliable;
  // Replay every unconfirmed effect, with its original reliable sequence,
  // before newer commands or ticks can advance the native consumer.
  flush_reliable(reliable);
  // A closed socket may have queued a projection the client never read.
  // Empty ticks alone cannot repair a missed delta/delete/generation, so
  // an unconfirmed projection is replayed or rebuilt below. Reliable
  // effects keep their original sequence so the native consumer skips repeats.
  const auto next_tick = [this] {
    if (state_->world_tick == std::numeric_limits<std::uint32_t>::max()) {
      throw std::runtime_error("World tick exhausted");
    }
    return ++state_->world_tick;
  };
  if (state_->last_confirmed_tick < state_->last_projection_tick) {
    // A consumer that confirmed a tick keeps its retained world, so the
    // resume replays the unconfirmed projections with their original
    // ticks and in commit order. The native reader skips an already-read
    // tick, including when the previous publisher delivered it before its
    // receipt arrived. A new tick for an old record would apply it twice.
    // Guard against replaying a backlog that would overflow the socket's
    // outgoing queue and trap MultiStream in a 6-second reconnect loop.
    std::vector<Bytes> replay;
    bool replay_fits = state_->last_confirmed_tick >= 1 && !state_->pending.empty() &&
                       reliable.size() + state_->pending.size() + 1 <=
                           limits::maximum_outgoing_frames / 2;
    if (replay_fits) {
      std::size_t estimated_bytes = 0;
      for (const auto& frame : reliable) estimated_bytes += frame.size();
      for (const auto& entry : state_->pending) {
        estimated_bytes += 32 + entry.deleted.size() * 4;
        for (const auto& record : entry.records) estimated_bytes += record.size();
        for (const auto& command : entry.commands) estimated_bytes += command.size();
        if (estimated_bytes > limits::maximum_outgoing_queue_bytes / 2) {
          replay_fits = false;
          break;
        }
      }
    }
    if (replay_fits) {
      for (const auto& entry : state_->pending) {
        replay.push_back(wire::snapshot_frame(state_->epoch, entry.tick, state_->request_ack,
                                              entry.deleted, entry.records, entry.commands));
      }
      // A fresh heartbeat acknowledges this physical socket after every
      // retained projection has been queued on its ordered stream.
      replay.push_back(
          wire::snapshot_frame(state_->epoch, next_tick(), state_->request_ack, {}, {}));
      ++state_->resync_count;
    } else {
      // The consumer may hold only part of the old projection. Delete its
      // current and unconfirmed retired handles before reinstalling authority.
      const bool reset_transition =
          state_->transfer_pending ||
          std::any_of(state_->pending.begin(), state_->pending.end(),
                      [](const auto& entry) { return !entry.commands.empty(); });
      // Deliver missed social effects with their original ticks before the
      // rebuild advances the consumer. Already-read ticks remain no-ops.
      std::vector<std::uint32_t> rebuild_deleted{view_handle, region_handle};
      for (const auto& entry : state_->pending) {
        rebuild_deleted.insert(rebuild_deleted.end(), entry.deleted.begin(), entry.deleted.end());
        if (entry.social) {
          replay.push_back(wire::snapshot_frame(state_->epoch, entry.tick, state_->request_ack, {},
                                                {}, entry.commands));
        }
      }
      state_->pending.clear();
      state_->social_projection.clear();
      state_->projected_guild_value.reset();
      state_->projected_squad_value.reset();
      state_->start_page_pending = false;
      state_->start_page_map_pending = false;
      ++state_->full_resyncs;
      ++state_->resync_count;
      state_->last_projection_tick = next_tick();
      if (state_->guild_handle) {
        rebuild_deleted.push_back(state_->guild_handle);
      }
      if (state_->squad_handle) {
        rebuild_deleted.push_back(state_->squad_handle);
      }
      state_->guild_handle = state_->squad_handle = 0;
      rebuild_deleted.insert(rebuild_deleted.end(), state_->pending_deletions.begin(),
                             state_->pending_deletions.end());
      state_->pending_deletions.clear();
      state_->transfer_pending = false;
      state_->transfer_animation = LogicalSession::TransferAnimation::none;
      state_->transfer_source_petals.clear();
      state_->receipt_floor = state_->world_tick;
      collect_region_deletions(*state_, rebuild_deleted);
      std::sort(rebuild_deleted.begin(), rebuild_deleted.end());
      rebuild_deleted.erase(std::unique(rebuild_deleted.begin(), rebuild_deleted.end()),
                            rebuild_deleted.end());
      recycle_wire_handles(*state_, rebuild_deleted);
      state_->world_baseline = false;
      std::vector<Bytes> rebuilt;
      std::vector<Bytes> rebuild_commands;
      const auto& world = *state_->world;
      const auto* player = world.players().find_life(state_->life);
      if (state_->playing && player && world.bodies().find(player->body)) {
        PublishViews views(world);
        rebuilt = world_baseline_records(*state_, sessions_.phases, true, views, rebuild_commands);
        state_->spawn_pending = false;
      } else {
        // Ready may have been accepted before the simulation applied the join.
        // Recreate the start view; the real body will be projected on a later tick.
        rebuilt = start_page_records(*state_);
        state_->spawn_pending = state_->playing;
      }
      if (reset_transition) {
        rebuild_commands.push_back(wire::warp_transition_command(false));
      }
      append_pyramid_map_command(*state_, rebuild_commands, true);
      replay.push_back(wire::snapshot_frame(state_->epoch, state_->world_tick, state_->request_ack,
                                            rebuild_deleted, rebuilt, rebuild_commands));
      state_->pending.push_back({std::move(rebuilt), std::move(rebuild_deleted),
                                 state_->world_tick, std::move(rebuild_commands)});
    }
    // Reliable replay was encoded first on this physical socket.
    for (auto& logical_frame : replay) {
      logical_frame = codec_.encode_server(logical_frame);
    }
    mark_reliable(state_->world_tick);
    replay.insert(replay.begin(), std::make_move_iterator(reliable.begin()),
                  std::make_move_iterator(reliable.end()));
    for (const auto& frame : replay) sessions_.phases.bandwidth.resume_bytes += frame.size();
    sent_ += replay.size();
    return {std::move(replay), false, {}};
  }
  // The consumer confirmed everything sent so far; it only needs the
  // next ordered tick to continue its retained world.
  reliable.push_back(encode_snapshot(next_tick(), {}, {}));
  for (const auto& frame : reliable) sessions_.phases.bandwidth.resume_bytes += frame.size();
  sent_ += reliable.size();
  return {std::move(reliable), false, {}};
}

bool Session::evicted() const {
  return identified_ && !closed_ && state_ && !state_->connections.contains(connection_);
}

bool Session::publishes() const {
  return identified_ && !closed_ && state_ && state_->connections.contains(connection_) &&
         (state_->access.revoked() || state_->active_publisher_connection == connection_);
}

Result Session::tick_projection(const store::PublishProfiles& profiles, bool& needs_world) {
  // Only one socket publishes this group's ordered world stream. Other open
  // sockets still accept the client's round-robin reliable requests.
  if (!publishes()) {
    return {};
  }
  if (state_->access.revoked()) {
    return reject(wire::disconnect_reason::invalid_token, "Account token was reset");
  }
  if (!sessions_.current(state_)) {
    // A replaced document stays connected but read-only. It still receives
    // empty ordered snapshots so its original transport does not time out and
    // reconnect into a fresh group, where it would steal authority back from
    // the newer document; no world state is projected to it.
    if (state_->world_tick == std::numeric_limits<std::uint32_t>::max()) {
      return {};
    }
    std::vector<Bytes> frames;
    if (state_->ban_profile_pending) append_profile_update(frames, state_->world_tick + 1);
    frames.push_back(encode_snapshot(++state_->world_tick, {}, {}));
    sent_ += frames.size();
    return {std::move(frames), false, {}};
  }
  const auto& profile = profiles.at(state_->identity);
  state_->profile_version = profile.version;
  state_->administrator = profile.administrator;
  state_->squad_accounts = sessions_.squad_map_members(*state_);
  state_->guild_accounts = sessions_.guild_map_members(*state_, profile.guild.get());
  if (state_->publisher_connection != connection_) {
    return resume_world();
  }
  if (state_->start_page_pending) {
    if (state_->world_tick == std::numeric_limits<std::uint32_t>::max()) {
      throw std::runtime_error("World tick exhausted");
    }
    // f1501 retains the ECS and reliable stream. Remove the old projection
    // and clear follow in one tick, preserving its existing region and view.
    std::vector<Bytes> records{
        wire::camera_delta(view_handle, state_->entity_x, state_->entity_y),
        wire::view_delta(view_handle, 0, ready_view_flags),
    };
    append_shop_projection(*state_, records);
    std::vector<Bytes> commands;
    if (state_->transfer_pending || state_->start_page_map_pending) {
      // Leaving during departure deletes the retained source region/view too.
      records = start_page_records(*state_);
      if (state_->transfer_pending) {
        commands.push_back(wire::warp_transition_command(false));
      }
      state_->transfer_pending = false;
      state_->start_page_map_pending = false;
    }
    auto deleted = std::move(state_->pending_deletions);
    state_->pending_deletions.clear();
    state_->start_page_pending = false;
    const auto tick = ++state_->world_tick;
    state_->last_projection_tick = tick;
    state_->pending.push_back({records, deleted, tick, commands});
    std::vector<Bytes> frames;
    append_profile_update(frames, tick, false, profile.version);
    frames.push_back(encode_snapshot(tick, deleted, records, commands));
    recycle_wire_handles(*state_, deleted);
    sent_ += frames.size();
    return {std::move(frames), false, {}};
  }
  if (state_->playing) {
    if (state_->world_tick == std::numeric_limits<std::uint32_t>::max()) {
      throw std::runtime_error("World tick exhausted");
    }
    Result result;
    append_profile_update(result.frames, state_->world_tick + 1, true, profile.version);
    needs_world = true;
    return result;
  }
  if (state_->world_tick == std::numeric_limits<std::uint32_t>::max()) {
    disconnect();
    return {{}, true, "World tick exhausted"};
  }
  const auto tick = ++state_->world_tick;
  std::vector<Bytes> frames;
  append_profile_update(frames, tick, false, profile.version);
  frames.push_back(encode_snapshot(tick, {}, {}));
  sent_ += frames.size();
  return {std::move(frames), false, {}};
}

Result Session::tick() {
  Publication publication{this};
  sessions_.publish({&publication, 1});
  if (publication.error) {
    std::rethrow_exception(publication.error);
  }
  return std::move(publication.result);
}

void Sessions::publish(std::span<Publication> batch, const PublishOptions& options) {
  if (router_ && router_->stepping()) {
    throw std::logic_error("Publication preparation requires a simulation boundary");
  }
  if (!publication_worlds_.empty() || (options.after_freeze && !options.freeze_worlds)) {
    throw std::logic_error("Overlapping publication requires frozen worlds and one publication");
  }
  snapshot_storage = {};
  const auto reset = [this](Sessions*) {
    publication_guilds_.clear();
    publication_offline_names_.clear();
    publication_candidates_.reset();
    if (publication_worlds_.empty()) return;
    PhaseTimer release{phases.snapshot_release};
    for (const auto& [key, state] : sessions_) state->publication_snapshot = nullptr;
    publication_worlds_.clear();
  };
  const std::unique_ptr<Sessions, decltype(reset)> guard(this, reset);
  const auto control_start = TimingWindow::Clock::now();
  // Drain once on the session thread, before a transfer can change the winning squad.
  if (router_) {
    for (const auto& [route, instance] : router_->worlds()) publish_announcements(*instance);
  } else {
    publish_announcements(*world_);
  }
  // Finish transfers and their persistence before reading the profile snapshot.
  // Only the elected publisher can mutate a logical group's projection.
  refresh_shop_projection(*world_->catalog());
  const auto publish_now = unix_seconds();
  const auto publish_day = static_cast<std::int64_t>(std::floor((publish_now + 8 * 3600) / 86400));
  std::vector<std::string> accounts;
  accounts.reserve(batch.size());
  for (auto& item : batch) {
    auto& session = *item.session;
    try {
      if (session.evicted()) {
        session.connection_ = 0;
        session.closed_ = true;
        item.result = {{}, true, "Evicted stale session connection", false, true};
        continue;
      }
      if (session.identified_ && !session.closed_) session.update_ban();
      if (!session.publishes() || !current(session.state_)) continue;
      session.sync_world();
      auto& state = *session.state_;
      if (state.deferred_equipment_resize || publish_day > state.login_stars_day) {
        if (auto admission = guests_.try_write_access()) {
          session.settle_equipment_slots();
          if (publish_day > state.login_stars_day) {
            try_claim_daily_stars(state, publish_now);
          }
        }
      }
      state.shop_projection = shop_projection_;
      accounts.push_back(session.state_->identity);
    } catch (...) {
      item.error = std::current_exception();
    }
  }
  std::vector<Publication*> forge_attempts;
  const auto now = unix_seconds();
  for (auto& item : batch) {
    auto& session = *item.session;
    if (!item.error && session.publishes() && current(session.state_) &&
        session.state_->pending_forge && session.state_->pending_forge->ready_at <= now) {
      forge_attempts.push_back(&item);
    }
  }
  std::stable_sort(forge_attempts.begin(), forge_attempts.end(), [](const auto* a, const auto* b) {
    return a->session->state_->pending_forge->ready_at <
           b->session->state_->pending_forge->ready_at;
  });
  if (!forge_attempts.empty()) {
    if (auto admission = guests_.try_write_access()) {
      for (auto* item : forge_attempts) {
        if (!current(item->session->state_)) {
          continue;
        }
        try {
          item->session->finish_forge();
        } catch (...) {
          item->error = std::current_exception();
        }
      }
    }
  }
  if (forge_projection_dirty_) {
    std::vector<wire::UniqueCooldown> cooldowns;
    forged_unique_types_.clear();
    for (const auto& forge : guests_.forge_states()) {
      cooldowns.push_back({forge.type, static_cast<std::uint64_t>(std::ceil(forge.ready_at))});
      forged_unique_types_.push_back(forge.type);
    }
    forge_projection_ =
        std::make_shared<const Bytes>(wire::unique_cooldowns_delta(region_handle, cooldowns));
    if (router_) {
      for (const auto& [route, world] : router_->worlds()) {
        world->set_forged_unique_types(forged_unique_types_);
      }
    } else {
      world_->set_forged_unique_types(forged_unique_types_);
    }
    forge_projection_dirty_ = false;
  }
  for (auto& item : batch) {
    if (item.session->state_) item.session->state_->unique_cooldowns = forge_projection_;
  }
  prune();
  reconcile_squads();
  std::vector<std::string> guild_tag_accounts;
  if (!session_expiries_.empty()) {
    // Include every disconnected session whose flower may still be visible in a
    // world so guild tags are fetched once in the WAL read batch instead of
    // triggering per-viewer SQLite fallbacks during parallel social projection.
    for (const auto& [deadline, key] : session_expiries_) {
      (void)deadline;
      if (const auto found = sessions_.find(key); found != sessions_.end() && found->second) {
        guild_tag_accounts.push_back(found->second->identity);
      }
    }
  }
  for (const auto& [id, squad] : squads_) {
    (void)id;
    for (const auto& identity : squad.members) {
      const auto found = by_identity_.find(identity);
      const auto teammate = found == by_identity_.end() ? nullptr : found->second.lock();
      if (!teammate || teammate->connections.empty()) guild_tag_accounts.push_back(identity);
    }
  }
  if (!guild_tag_accounts.empty()) {
    std::sort(guild_tag_accounts.begin(), guild_tag_accounts.end());
    guild_tag_accounts.erase(std::unique(guild_tag_accounts.begin(), guild_tag_accounts.end()),
                             guild_tag_accounts.end());
  }
  store::PublishProfiles profiles;
  bool read_failed{};
  const auto read_profiles = [&] {
    PhaseTimer timer{phases.profile_read};
    try {
      profiles = guests_.publish_profiles(accounts, guild_tag_accounts);
    } catch (...) {
      read_failed = true;
    }
  };
  if (options.freeze_worlds && router_ && router_->simulation_threads() > 1 &&
      accounts.size() >= min_capture_observers_per_job && router_->worlds().size() > 1) {
    // The WAL read and grid preparation share no mutable state. Join both
    // before any socket can resume, disconnect or prepare its next input.
    std::vector<std::function<void()>> jobs{read_profiles};
    for (const auto& [route, instance] : router_->worlds()) {
      jobs.emplace_back([instance] { instance->prepare_visibility(); });
    }
    router_->project(jobs);
  } else {
    read_profiles();
  }
  if (read_failed) {
    PhaseTimer timer{phases.profile_read};
    // A failed batch read must not disconnect unrelated players.
    for (auto& item : batch) {
      auto& session = *item.session;
      if (item.error || !session.publishes() || !current(session.state_)) {
        continue;
      }
      try {
        profiles.merge(guests_.publish_profiles({&session.state_->identity, 1}));
      } catch (...) {
        item.error = std::current_exception();
      }
    }
  }
  std::map<const world::WorldInstance*, std::vector<Publication*>> groups;
  for (auto& item : batch) {
    if (item.error || item.result.close) {
      continue;
    }
    try {
      bool needs_world{};
      std::vector<Bytes> reliable;
      auto& session = *item.session;
      if (session.state_ && current(session.state_) &&
          session.state_->publisher_connection == session.connection_) {
        session.flush_reliable(reliable);
        session.sent_ += reliable.size();
      }
      item.result = item.session->tick_projection(profiles, needs_world);
      item.result.frames.insert(item.result.frames.begin(),
                                std::make_move_iterator(reliable.begin()),
                                std::make_move_iterator(reliable.end()));
      if (needs_world) {
        groups[item.session->active_world()].push_back(&item);
      }
    } catch (...) {
      item.error = std::current_exception();
    }
  }

  for (auto& [world, members] : groups) {
    (void)world;
    for (auto* item : members) {
      // Pending records remain unchanged until this observer's worker runs.
      item->world_credit = world_projection_credit(*item->session->state_);
      if (item->world_credit) item->session->prepare_world_input();
    }
  }
  phases.publish_control += TimingWindow::Clock::now() - control_start;
  std::map<const world::WorldInstance*, std::optional<PublishViews>> map_views;
  if (options.freeze_worlds) {
    PhaseTimer timer{phases.freeze};
    std::map<const world::WorldInstance*, std::uint64_t> floors;
    for (const auto& [key, state] : sessions_) {
      if (state->connections.empty() && !current(state)) continue;
      if (state->world) {
        floors.try_emplace(state->world, state->world->event_cursor());
      }
      if (const auto* active = social_world(*state); active && !floors.contains(active)) {
        floors.emplace(active, active->event_cursor());
      }
    }
    // Only observers that can project this round need event history. A slow
    // socket's old cursor must not force every snapshot to copy the whole log.
    for (const auto& [world, members] : groups) {
      for (const auto* member : members) {
        const auto& state = *member->session->state_;
        if (member->world_credit) {
          auto& floor = floors.at(world);
          floor = std::min(floor, state.event_cursor);
        }
      }
    }
    std::deque<WorldCapture> work;
    std::vector<std::function<void()>> captures;
    const auto threads = router_ ? router_->simulation_threads() : 1;
    const world::TickTasks serial;
    const auto& tasks = router_ ? router_->capture_tasks(accounts.size() / min_capture_observers_per_job)
                                : serial;
    for (const auto& [world, floor] : floors) {
      auto& target = publication_worlds_[world];
      auto& capture = work.emplace_back(WorldCapture{*world, {}, {}});
      if (const auto group = groups.find(world); group != groups.end()) {
        for (const auto* member : group->second) {
          if (member->world_credit)
            capture.observers.push_back(member->session->state_.get());
        }
      }
      const auto lanes = std::min(threads, capture.observers.size() / min_capture_observers_per_job);
      capture.parts.resize(lanes > 1 ? lanes * 2 : 1);
      auto& seed = map_views[world];
      captures.emplace_back([world, floor, &capture, &target, &tasks, &seed] {
        target = capture.freeze(floor, tasks);
        if (!capture.observers.empty()) {
          seed.emplace(world::WorldRead(world, target.get())).events(floor);
        }
      });
    }
    // Each map prepares its own lazy indices before lending read-only work
    // to idle lanes. Only the final join must precede the next simulation.
    if (router_) router_->project(captures);
    else for (const auto& job : captures) job();
    for (const auto& [world, snapshot] : publication_worlds_) {
      snapshot_storage.bytes += snapshot->owned_bytes();
      snapshot_storage.entities += snapshot->entity_count();
      snapshot_storage.views += snapshot->view_count();
      ++snapshot_storage.worlds;
    }
    for (const auto& [key, state] : sessions_) {
      const auto found = publication_worlds_.find(state->world);
      if (found != publication_worlds_.end()) state->publication_snapshot = found->second.get();
    }
  }
  if (options.after_freeze) options.after_freeze();

  // Keep small maps together. On crowded maps each job extends a read-only
  // flower snapshot for a disjoint set of elected publishers.
  struct ProjectionWork {
    PhaseDurations phases;
  };
  std::deque<ProjectionWork> work;
  std::vector<std::function<void()>> jobs;
  {
    PhaseTimer timer{phases.world_projection};
    const auto threads = router_ ? router_->simulation_threads() : 1;
    const auto max_map_jobs = std::min(threads, max_projection_jobs_per_map);
    for (auto& [world, members] : groups) {
      const auto count =
          std::clamp(members.size() / min_projection_observers_per_job, std::size_t{1}, max_map_jobs);
      auto& prepared = map_views[world];
      auto& seed = prepared ? *prepared : prepared.emplace(read_world(world));
      if (count > 1 && !options.freeze_worlds) {
        PhaseTimer prepare{phases.aoi};
        try {
          world->prepare_visibility();
          auto floor = world->event_cursor();
          for (const auto* member : members) {
            if (member->world_credit) floor = std::min(floor, member->session->state_->event_cursor);
            const auto* player = world->players().find_account(member->session->account());
            if (player && player->body.valid()) seed.find(player->body);
          }
          seed.events(floor);
        } catch (...) {
          for (auto* member : members) member->error = std::current_exception();
          continue;
        }
      }
      for (std::size_t i = 0; i < count; ++i) {
        const auto begin = members.size() * i / count;
        const auto end = members.size() * (i + 1) / count;
        const auto observers = std::span(members).subspan(begin, end - begin);
        auto& job = work.emplace_back();
        jobs.emplace_back([&seed, observers, &job] {
          auto views = seed.for_worker();
          for (auto* item : observers) {
            try {
              item->session->tick_world(*item, job.phases, views);
            } catch (...) {
              item->error = std::current_exception();
            }
          }
        });
      }
    }
    if (router_) {
      router_->project(jobs, options.freeze_worlds);
    } else {
      for (const auto& job : jobs) {
        job();
      }
    }
  }
  for (const auto& job : work) {
    phases.aoi += job.phases.aoi;
    phases.encoding += job.phases.encoding;
    phases.bandwidth += job.phases.bandwidth;
  }

  // Social state spans maps and references the newly allocated flower handles.
  {
    PhaseTimer social_timer{phases.social_finish};
    prepare_social_finish(batch, profiles);
    std::vector<Publication*> social_active;
    social_active.reserve(batch.size());
    for (auto& item : batch) {
      if (item.error || item.result.close || !item.session) continue;
      if (item.session->state_ && item.session->state_->rift_close) {
        item.result.close = true;
        item.result.reason = "Rift reward selected";
        continue;
      }
      if (!item.session->publishes() || !current(item.session->state_)) continue;
      if (item.session->state_->pending.size() >= 32) continue;
      social_active.push_back(&item);
    }
    const auto threads = router_ ? router_->simulation_threads() : 1;
    constexpr std::size_t min_social_per_job = 128;
    const bool parallel_social =
        options.freeze_worlds && router_ && threads > 1 &&
        social_active.size() >= min_social_per_job * 2;
    if (parallel_social) {
      // Shard only active publishers across at most 8 lanes so social finish
      // stays fast without starving the concurrently running simulation worlds.
      const auto max_social_jobs = std::min<std::size_t>(threads, 8);
      const auto count = std::clamp(social_active.size() / min_social_per_job, std::size_t{2},
                                    max_social_jobs);
      std::deque<ProjectionWork> social_work;
      std::vector<std::function<void()>> social_jobs;
      social_jobs.reserve(count);
      for (std::size_t i = 0; i < count; ++i) {
        const auto begin = social_active.size() * i / count;
        const auto end = social_active.size() * (i + 1) / count;
        const auto slice = std::span(social_active).subspan(begin, end - begin);
        auto& job = social_work.emplace_back();
        social_jobs.emplace_back([slice, &profiles, &job] {
          for (auto* item : slice) {
            try {
              item->session->finish_tick(item->result, profiles, job.phases, true);
            } catch (...) {
              item->error = std::current_exception();
            }
          }
        });
      }
      router_->project(social_jobs, options.freeze_worlds);
      for (const auto& job : social_work) {
        phases.encoding += job.phases.encoding;
        phases.bandwidth += job.phases.bandwidth;
      }
    } else {
      for (auto* item : social_active) {
        try {
          item->session->finish_tick(item->result, profiles, phases, false);
        } catch (...) {
          item->error = std::current_exception();
        }
      }
    }
  }
}

void Session::finish_tick(Result& result, const store::PublishProfiles& profiles,
                          PhaseDurations& worker_phases, bool parallel) {
  if (state_ && state_->rift_close) {
    result.close = true;
    result.reason = "Rift reward selected";
  }
  if (result.close || !publishes() || !sessions_.current(state_)) {
    return;
  }
  // Respect the same bounded projection credit as the world. Slow consumers
  // retain an ordered backlog; roster state is recomputed when credit returns.
  if (state_->pending.size() >= 32) {
    return;
  }
  const auto append = [&](LogicalSession::PendingProjection projection, bool count_social_other) {
    if (projection.commands.empty() && projection.records.empty() && projection.deleted.empty()) {
      return;
    }
    if (state_->world_tick >= std::numeric_limits<std::uint32_t>::max() - 1) {
      // The host closes this socket at its next authority boundary. The next
      // simulation may already be running while social frames are appended.
      if (!parallel && (!sessions_.router_ || !sessions_.router_->stepping())) disconnect();
      result.close = true;
      result.reason = "World tick exhausted";
      return;
    }
    const auto tick = ++state_->world_tick;
    state_->last_projection_tick = tick;
    projection.tick = tick;
    recycle_wire_handles(*state_, projection.deleted);
    auto encoded = encode_snapshot(tick, projection.deleted, projection.records,
                                   projection.commands, &worker_phases);
    if (count_social_other) {
      worker_phases.bandwidth.social_other_bytes += encoded.size();
    }
    result.frames.push_back(std::move(encoded));
    state_->pending.push_back(std::move(projection));
    ++sent_;
  };
  // Name tags target map-owned flower handles and retire with world records.
  LogicalSession::PendingProjection shop;
  append_shop_projection(*state_, shop.records);
  append(std::move(shop), true);
  if (result.close || state_->pending.size() >= 32) return;
  append(sessions_.project_guild_tags(*state_, profiles), true);
  if (result.close || state_->pending.size() >= 32) {
    return;
  }
  const auto guild_before = worker_phases.bandwidth.guild_bytes;
  auto social = sessions_.project_social(*state_, profiles, worker_phases.bandwidth);
  const auto guild_delta_bytes = worker_phases.bandwidth.guild_bytes - guild_before;
  social.social = true;
  const auto frames_before = result.frames.size();
  append(std::move(social), false);
  if (result.frames.size() > frames_before) {
    const auto frame_size = result.frames.back().size();
    if (frame_size > guild_delta_bytes) {
      worker_phases.bandwidth.social_other_bytes += frame_size - guild_delta_bytes;
    }
  }
}

}  // namespace florr::app
