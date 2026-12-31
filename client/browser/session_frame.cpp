#include "browser/session_frame.hpp"

#include <algorithm>
#include <cmath>

namespace florr::client::browser {

SessionSceneFacts session_scene_facts(const net::HomeWorld& world) noexcept {
  SessionSceneFacts facts{
      .view_collection_nonempty = !world.view_handles().empty()};
  const auto* view = world.first_view();
  facts.first_view_present = view != nullptr;
  if (!view || !view->follow_handle) return facts;
  const auto* followed = world.resolve(view->follow_handle);
  if (!followed) return facts;
  facts.followed_entity_present = true;
  facts.scene_flags_present = followed->scene_flags.has_value();
  facts.scene_flag = followed->scene_flags && followed->scene_flags->first != 0;
  return facts;
}

ui::HomeSceneGateInput session_scene_gate(
    const SessionSceneLatches& latches, const SessionSceneFacts& facts) noexcept {
  return {
      .transition_latch = latches.transition_latch,
      .warp_active = latches.warp_active,
      .owner_flag = latches.owner_flag,
      .primary_latch = latches.primary_latch,
      .fallback_latch = latches.fallback_latch,
      .current_entry_available = facts.first_view_present,
      .current_scene_available = facts.followed_entity_present,
      .current_scene_flag = facts.scene_flag,
  };
}

void advance_session_scene_latches(SessionSceneLatches& latches,
                                   const SessionSceneFacts& facts) noexcept {
  if (latches.transition_latch) {
    if (!facts.view_collection_nonempty || !facts.first_view_present ||
        latches.owner_flag || facts.followed_entity_present)
      return;
    latches.transition_latch = false;
  }
  if (latches.primary_latch) return;
  if (facts.view_collection_nonempty && facts.first_view_present) {
    if (facts.followed_entity_present) {
      latches.fallback_latch = !facts.scene_flags_present || !facts.scene_flag;
      if ((facts.scene_flags_present && facts.scene_flag) ||
          !latches.warp_active)
        latches.primary_latch = true;
      return;
    }
    latches.fallback_latch = true;
  }
  if (!latches.warp_active && latches.owner_flag)
    latches.primary_latch = true;
}

float advance_session_scene_progress(float progress, double delta_ms,
                                     bool target) noexcept {
  const auto narrowed_delta = static_cast<float>(delta_ms);
  const auto step = static_cast<double>(narrowed_delta) / 1000.0 *
                    (target ? 1.0 : -1.0);
  const auto next = static_cast<float>(step + static_cast<double>(progress));
  return next < 0.0f ? 0.0f : std::min(next, 1.0f);
}

float advance_session_socket_progress(float progress, double delta_ms,
                                      bool socket_open) noexcept {
  const auto elapsed = static_cast<double>(static_cast<float>(delta_ms));
  const auto target = socket_open ? 1.0 : 0.0;
  const auto previous = static_cast<double>(progress);
  const auto raw = std::expm1(elapsed * -0x1.1acd906473930p-6);
  const auto amount = raw > 0.0 ? 0.0 : std::min(-raw, 1.0);
  auto next = (target - previous) * amount + previous;
  if (amount > 0.0 && next == previous)
    next = std::nextafter(previous, target);
  return static_cast<float>(next);
}

bool session_scene_uses_offscreen(float progress) noexcept {
  return static_cast<double>(progress) < 0.0001;
}

bool session_scene_transition_target(
    bool socket_open, const ui::HomeSceneGateInput& input) noexcept {
  return socket_open && !ui::home_scene_gate(input);
}

void SessionFrameOwner::reset(std::uint32_t generation) noexcept {
  state_ = {};
  state_.generation = generation;
}

void SessionFrameOwner::observe(std::uint32_t generation,
                                const net::HomeWorld& world,
                                net::HomeConnectionPhase phase,
                                const SessionSceneLatches& latches,
                                double delta_ms) noexcept {
  if (state_.generation != generation) reset(generation);

  state_.socket_open = phase == net::HomeConnectionPhase::open;
  state_.first_view_handle = world.first_view_handle();
  const auto facts = session_scene_facts(world);
  state_.first_view_present = facts.first_view_present;
  state_.followed_entity.reset();
  if (facts.followed_entity_present)
    state_.followed_entity = world.first_view()->follow_handle;
  state_.scene_gate = session_scene_gate(latches, facts);
  state_.transition_target =
      session_scene_transition_target(state_.socket_open, state_.scene_gate);
  state_.scene_progress = advance_session_scene_progress(
      state_.scene_progress, delta_ms, state_.transition_target);
  state_.socket_progress = advance_session_socket_progress(
      state_.socket_progress, delta_ms, state_.socket_open);
  state_.render_to_offscreen =
      session_scene_uses_offscreen(state_.scene_progress);
}

void dispatch_session_frame(SessionFrameEffects& effects) {
  effects.consume_world();
  effects.flush_transport();
  effects.world_frame();
  effects.flush_transport();
  effects.root_ui();
}

}  // namespace florr::client::browser
