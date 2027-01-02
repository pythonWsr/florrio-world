#include "app/session.hpp"
#include "app/session_profile.hpp"
#include "app/world_projection.hpp"
#include "app/world_router.hpp"
#include "core/json.hpp"
#include "wire/identity.hpp"
#include "wire/npc_projection.hpp"
#include "wire/projection.hpp"
#include "world/world_snapshot.hpp"

#include <atomic>
#include <future>
#include <iostream>
#include <thread>

using namespace florr;
namespace cc = wire::protocol::client_command;
namespace transport = wire::protocol::transport;
namespace {
void check(bool value, const char* message) {
  if (!value) throw std::runtime_error(message);
}
std::shared_ptr<const world::WorldCatalog> catalog() {
  static const auto value = std::make_shared<const world::WorldCatalog>(
      world::WorldCatalog::load(std::string(WORLD_SOURCE_ROOT) + "/data/catalog/catalog.json"));
  return value;
}
world::GardenMap map(const std::string& name) {
  return world::GardenMap::load_from_text(
      R"({"schema":"world.compiled-map/1","mapId":")" + name + R"(",
      "source":{"sha256":"pipeline"},"grid":{"width":8,"height":8,"tileWidth":512},
      "bounds":{"minX":0,"minY":0,"maxX":4096,"maxY":4096},
      "playableRegion":{"minX":0,"minY":0,"maxX":4096,"maxY":4096},
      "spawn":[512,512],"collision":[],"spawnAreas":[],"checkpoints":[],
      "warps":[{"id":"entry","name":"entry","kind":"warp_destination","x":3072,"y":3072,
                "shape":{"kind":"point","points":[[3072,3072]]}}],
      "respawnAreas":[]})");
}
struct Client {
  app::Session session;
  wire::Codec codec;
  std::vector<app::Bytes> decoded;
  std::uint32_t sequence{}, epoch{}, tick{};
  explicit Client(app::Sessions& sessions) : session(sessions) {}
  void consume(const app::Result& result) {
    check(!result.close, "pipeline client was closed");
    decoded.clear();
    for (const auto& frame : result.frames) {
      decoded.push_back(codec.decode_server(frame));
      wire::Reader reader(decoded.back());
      if (reader.u8() == transport::world_snapshot) {
        epoch = reader.varuint();
        tick = reader.varuint();
      }
    }
  }
  void send(const app::Bytes& value) { consume(session.receive(codec.encode_client(value))); }
  void hello(const std::string& token) {
    send(wire::Writer{}.u8(transport::guest_hello).cstring(wire::identity_build).cstring(token)
             .cstring(wire::identity_build).bytes);
  }
  void request(std::uint32_t command, const app::Bytes& payload = {}) {
    auto body = wire::Writer{}.varuint(++sequence).varuint(command).append(payload).bytes;
    wire::transform_reliable_body(body);
    send(wire::Writer{}.u8(transport::client_reliable).varuint(0).append(body).bytes);
  }
  void acknowledge() {
    send(wire::Writer{}.u8(transport::client_world_receipt).varuint(epoch).varuint(tick).bytes);
  }
  core::JsonValue state() const { return core::parse_json(session.diagnostic()); }
  bool contains(const app::Bytes& record) const {
    return std::ranges::any_of(decoded, [&](const auto& bytes) {
      return std::ranges::search(bytes, record).begin() != bytes.end();
    });
  }
};
struct Fixture {
  store::Guests guests{":memory:"};
  core::ManualWallClock clock{1'000'000};
  world::WorldInstance primary;
  app::WorldRouter router;
  app::Sessions sessions;
  Client client;
  std::string token;
  explicit Fixture(std::string name = "garden", std::size_t threads = 2)
      : primary(core::WorldInstanceId(1), map(name), 7, catalog()),
        router(primary, catalog(), threads),
        sessions(guests, &primary, "pipeline-test", &router, {}, &clock), client(sessions) {
    sessions.configure_rewards(primary);
    token = guests.identify("").token;
    client.hello(token);
    client.request(cc::ready, {1});
    router.step(.05);
  }
  void publish(std::function<void()> next = {}) {
    app::Publication item{&client.session};
    sessions.publish({&item, 1}, {true, std::move(next)});
    if (item.error) std::rethrow_exception(item.error);
    client.consume(item.result);
  }
};

void incremental_profiles_match_reloads() {
  store::Guests guests(":memory:");
  app::LogicalSession state;
  state.identity = guests.identify("").token;
  const auto token = state.identity;
  const auto verify = [&] {
    auto fresh = state;
    fresh.cached_profile.reset();
    std::uint64_t version{};
    const auto projected = app::stored_profile(guests, state, *catalog(), nullptr, 100, &version);
    const auto reloaded = app::stored_profile(guests, fresh, *catalog(), nullptr, 100);
    check(version == guests.profile_version(state.identity) &&
              wire::profile_command(projected) == wire::profile_command(reloaded),
          "incremental profile diverged from durable profile");
  };
  verify();
  guests.pickup(token, "card", 5, 0, 3);
  guests.record_mob_defeat(token, "kill", 1, 0, 42);
  guests.record_mob_defeat(token, "kill", 1, 0, 42);
  guests.acknowledge_pickup(token, "card");
  check(guests.change_equipment(token, "equip", store::equipment_operation::equip_from_inventory,
                               {{0, 5, 0}}).committed, "profile equipment fixture failed");
  verify();
  state.name = "New name";
  state.ban_until = 1234;
  check(guests.activate_bonus(token, "bonus", 100).success &&
            guests.active_bonuses(100).at(token) == 2 &&
            guests.active_bonuses(100 + store::Bonus::duration).empty(),
        "bonus snapshot did not follow activation and expiry");
  guests.pickup(token, "more", 5, 0);
  verify();
  for (int i = 0; i < 40; ++i) {
    guests.record_mob_defeat(token, "wrap-" + std::to_string(i), 2, 1, 1);
  }
  verify();
  guests.prune_operations({}, {});
  guests.pickup(token, "after-prune", 5, 0);
  verify();
  state.identity = guests.identify("").token;
  verify();
}

void snapshot_owns_values_and_interest_closure() {
  world::WorldInstance instance(core::WorldInstanceId(1), map("garden"), 1, catalog());
  const core::AccountId account(1);
  instance.enqueue_join(account, core::ConnectionId(1));
  instance.step(.05);
  const auto* player = instance.players().find_account(account);
  const auto body = player->body;
  const auto life = player->life;
  const auto centipede = instance.spawn_mob_from_catalog(world::Mob::centipede,
                                                         world::Rarity::rare, {1400, 1400});
  const auto cog = instance.spawn_petal_from_catalog(life, world::Petal::cog,
                                                      world::Rarity::common, {1800, 1400}, 100, 0);
  (void)cog;
  instance.spawn_drop(world::Petal::basic, world::Rarity::common, {3800, 3800}, account);
  world::WorldSnapshot snapshot(instance, 0);
  const world::WorldRead frozen(&instance, &snapshot);
  for (int x = -100; x < 4300; x += 197) {
    for (int y = -100; y < 4300; y += 331) {
      const core::Vec2 center{static_cast<double>(x), static_cast<double>(y)};
      check(instance.interest_ids(center, core::Vec2{290, 170}) ==
                snapshot.interest_ids(center, {290, 170}), "snapshot AOI changed reference closure");
    }
  }
  const auto position = frozen.bodies().find(body)->position;
  const auto cursor = frozen.event_cursor();
  instance.bodies().find(body)->position = {3000, 3000};
  instance.erase_entity(centipede);
  const auto successor = instance.spawn_mob(world::Mob::rock, {1700, 1700}, 30, 100);
  const world::WorldSnapshot selected(instance, 0,
      world::SnapshotSelection{{centipede, successor, successor, {}}, {}});
  check(selected.entity_count() == 1 && selected.find_body(successor) &&
            !selected.find_body(centipede), "render union captured stale or repeated IDs");
  instance.step(.05);
  check(frozen.bodies().find(body)->position == position, "snapshot retained a mutable body");
  check(frozen.view(centipede).has_value() && !frozen.view(successor),
        "slot reuse replaced the snapshot generation");
  check(frozen.event_cursor() == cursor && frozen.events_after(cursor) == frozen.events().end(),
        "snapshot cursor included later events");
}

void parallel_capture_preserves_sparse_views() {
  world::WorldInstance instance(core::WorldInstanceId(1), map("garden"), 1, catalog());
  app::WorldRouter router(instance, catalog(), 4);
  world::SnapshotSelection selection;
  // Include bodies without views at block boundaries. A missing view must
  // never shift a later block's lookup or fill a slot with the wrong generation.
  for (int i = 0; i < 1300; ++i) {
    const core::Vec2 position{500.0 + i, 1200};
    selection.render.push_back(i % 255 == 0
        ? instance.bodies().insert(core::LifeId(10000 + i), position)
        : instance.spawn_mob(world::Mob::rock, position, 25, 100));
  }
  const world::WorldSnapshot serial(instance, 0, selection);
  const world::WorldSnapshot parallel(instance, 0, selection, router.capture_tasks(4));
  check(serial.entity_count() == 1300 && parallel.entity_count() == 1300 &&
            parallel.view_count() == 1294 && serial.view_count() == parallel.view_count(),
        "parallel freeze lost a body or captured a missing view");
  for (const auto id : selection.render) {
    const auto* expected = serial.find_view(id);
    const auto* actual = parallel.find_view(id);
    check(parallel.find_body(id) && parallel.find_body(id)->id == id &&
              (expected ? actual && actual->id == id && actual->position == expected->position
                        : !actual),
          "parallel freeze changed the entity-to-view mapping");
  }
}

void private_drop_interest_and_retirement_cursor() {
  world::WorldInstance instance(core::WorldInstanceId(1), map("garden"), 1, catalog());
  const core::AccountId owner(1), other(2);
  const core::Vec2 center{1400, 1400}, extents{200, 200};
  const auto card = instance.spawn_drop(world::Petal::basic, world::Rarity::common, center, owner);
  const auto shared = instance.spawn_drop(world::Petal::basic, world::Rarity::common, center);
  const auto check_interest = [&] {
    const auto all = instance.interest_ids(center, extents);
    check(instance.interest_ids(center, extents, owner) == all &&
              std::ranges::find(all, card) != all.end() &&
              instance.interest_ids(center, extents, other) == std::vector{shared},
          "observer AOI lost a public card or included another player's private card");
  };
  check_interest();
  instance.step(.05);
  check_interest();
  const auto floor = instance.event_cursor();
  const auto second = instance.spawn_drop(world::Petal::basic, world::Rarity::common, center, owner);
  for (int i = 0; i < 12; ++i) instance.step(.05);
  const world::WorldSnapshot snapshot(instance, floor);
  app::PublishViews seed{world::WorldRead(&instance, &snapshot)};
  const auto& events = seed.events(floor);
  check(events.drops.size() == 1, "expected exactly one private drop merge");
  const auto* merge = events.drops.front();
  auto worker = seed.for_worker();
  const auto& indexed = worker.events(floor);
  check(merge->is<world::event::DropMerged>() && (merge->entity == card || merge->entity == second) &&
            indexed.drop_after(merge->entity, floor) == merge &&
            !indexed.drop_after(merge->entity, merge->sequence) && !indexed.drop_after(shared, floor),
        "shared event index replayed an acknowledged or unrelated drop");
}

void selected_snapshot_keeps_current_lives_and_talent_versions() {
  world::WorldInstance instance(core::WorldInstanceId(1), map("garden"), 4, catalog());
  const core::AccountId offline(1), dead(2), departed(3);
  instance.enqueue_join(offline, core::ConnectionId(1));
  instance.enqueue_join(dead, core::ConnectionId(2));
  instance.enqueue_join(departed, core::ConnectionId(3));
  instance.enqueue_talents(offline, {7});
  instance.step(.05);
  const auto first = *instance.players().find_account(offline);
  const auto second = *instance.players().find_account(dead);
  instance.enqueue_leave(first.controller, sim::LeaveKind::disconnected);
  instance.enqueue_kill(second.life);
  instance.enqueue_leave(core::ConnectionId(3), sim::LeaveKind::transfer);
  instance.step(.05);
  world::WorldSnapshot snapshot(instance, instance.event_cursor(),
      world::SnapshotSelection{{first.body, second.body}, {}});
  const world::WorldRead frozen(&instance, &snapshot);
  check(instance.players().find_account(departed) && !snapshot.find_account(departed),
        "selected snapshot retained a departed player");
  check(snapshot.find_account(offline) && !snapshot.find_account(offline)->controller.valid() &&
            snapshot.find_life(second.life) &&
            snapshot.find_life(second.life)->phase == sim::PlayerPhase::dead,
        "selected snapshot lost a disconnected or dead player");
  instance.enqueue_join(offline, core::ConnectionId(4));
  instance.enqueue_talents(offline, {});
  instance.step(.05);
  check(frozen.player_talents(offline).contains(7) && instance.player_talents(offline).empty(),
        "a later talent change mutated the frozen flower");
}

void selected_snapshot_preserves_baseline_and_deltas(const std::string& map_name) {
  world::WorldInstance instance(core::WorldInstanceId(1), map(map_name), 4, catalog());
  const core::AccountId account(1), teammate(2);
  instance.enqueue_join(account, core::ConnectionId(1));
  instance.enqueue_join(teammate, core::ConnectionId(2));
  instance.step(.05);
  const auto player = *instance.players().find_account(account);
  // Keep the enlarged Titan in the AOI but its body and petals away from the test mob.
  instance.bodies().find(player.body)->position = {2048, 2048};
  instance.bodies().find(instance.players().find_account(teammate)->body)->position = {3800, 3800};
  auto mob = instance.spawn_mob_from_catalog(world::Mob::centipede,
                                             world::Rarity::rare, {2936, 2536});
  instance.spawn_petal_from_catalog(player.life, world::Petal::cog,
                                    world::Rarity::common, {3336, 2936}, 100, 0);
  const auto titan = instance.spawn_npc(world::MapObjectKind::titan,
                                       world::Rarity::unique, {512, 512});
  instance.spawn_drop(world::Petal::basic, world::Rarity::common, {3800, 3800}, account);
  if (map_name == "pyramid") {
    const auto* body = std::as_const(instance).bodies().find(mob);
    check(!instance.pyramid_illuminated(body->position, instance.profile(mob)->display_radius),
          "Pyramid AOI fixture must start outside every light circle");
  }
  app::LogicalSession live;
  live.world = &instance;
  live.account = account;
  live.life = player.life;
  live.body = player.body;
  live.playing = true;
  live.squad_accounts = {teammate};
  for (int tick = 0; tick < 20; ++tick) {
    if (tick == 1) {
      check(live.last_entities.contains(mob),
            "teleport fixture must already be visible before its revision changes");
      auto* target = instance.profile(mob);
      check(target != nullptr, "teleport fixture mob must survive until its revision changes");
      ++target->teleport_revision;
    }
    const auto center = std::as_const(instance).bodies().find(player.body)->position;
    const auto extents = app::world_interest_extents(live);
    auto ids = instance.interest_ids(center, extents);
    world::SnapshotSelection selected{ids, {{account, center, extents, ids}}};
    for (const auto& [owner, record] : instance.players().records()) {
      (void)owner;
      selected.render.push_back(record.body);
    }
    for (const auto& [id, handle] : live.wire_handles) {
      (void)handle;
      selected.render.push_back(id);
    }
    for (const auto& [id, retiring] : live.retiring_entities) {
      selected.render.push_back(id);
      selected.render.push_back(retiring.pickup_target);
    }
    world::WorldSnapshot snapshot(instance, live.event_cursor, std::move(selected));
    if (tick == 0) check(snapshot.entity_count() < std::as_const(instance).bodies().size(),
                         "selected snapshot copied unrelated entities");
    auto frozen = live;
    frozen.publication_snapshot = &snapshot;
    app::PhaseDurations phases;
    std::vector<app::Bytes> expected_commands, actual_commands;
    app::PublishViews live_views{app::published_world(live)};
    const auto expected = tick == 0
        ? app::world_baseline_records(live, phases, false, live_views)
        : app::world_delta_records(live, phases, live_views, expected_commands);
    if (tick == 0) check(live.last_entities.contains(mob),
                         "AOI baseline must publish mobs even outside Pyramid light circles");
    if (tick == 0) check(live.last_entities.contains(titan),
                         "AOI baseline must retain the enlarged Titan");
    // The producer moves on before the consumer reads any frozen value.
    instance.bodies().find(player.body)->position.x += 40;
    if (tick == 2) {
      instance.erase_entity(mob);
      mob = instance.spawn_mob(world::Mob::rock, {3236, 2936}, 30, 100);
    }
    instance.step(.05);
    app::PublishViews frozen_views{app::published_world(frozen)};
    const auto actual = tick == 0
        ? app::world_baseline_records(frozen, phases, false, frozen_views)
        : app::world_delta_records(frozen, phases, frozen_views, actual_commands);
    check(actual == expected, "selected snapshot changed baseline/delta protocol records");
    check(actual_commands == expected_commands,
          "selected snapshot changed native teleport commands");
    if (tick == 1) check(expected_commands.size() == 1,
                         "selected snapshot lost the durable teleport revision");
    check(live.wire_handles == frozen.wire_handles &&
              live.pending_deletions == frozen.pending_deletions,
          "selected snapshot changed handle allocation or deletion order");
    check(snapshot.observer_interest(account, center, extents) == ids,
          "selected snapshot did not retain its complete AOI");
    live.event_cursor = world::WorldRead(&instance, &snapshot).event_cursor();
    live.pending_deletions.clear();
  }
}

void feedback_burst_preserves_consumers() {
  world::WorldInstance instance(core::WorldInstanceId(1), map("garden"), 42, catalog());
  instance.set_publication_interval(2);
  instance.enable_rift_deaths();
  instance.enable_mound_contributions();
  const core::AccountId account(1), departing(2);
  instance.enqueue_join(account, core::ConnectionId(1));
  instance.enqueue_join(departing, core::ConnectionId(2));
  instance.step(.03);
  const auto* player = instance.players().find_account(account);
  const auto life = instance.players().find_account(departing)->life;
  instance.enqueue_kill(life);
  check(instance.events().empty(), "join diagnostics leaked into the publication pool");
  const core::Vec2 position{2300, 2300};
  constexpr auto count = world::limits::maximum_event_log + 100;
  const auto target = instance.spawn_mob(world::Mob::rock, position, 40, count);
  instance.profile(target)->armor = instance.profile(target)->damage = 0;
  for (std::size_t i = 0; i < count; ++i) {
    const auto id = instance.spawn_entity(world::EntityKind::petal, "Glass", position, 5,
                                          100, account, player->life);
    auto* value = instance.profile(id);
    value->petal = world::Petal::glass;
    value->orbit = true;
    value->damage = 1;
  }
  instance.step(.03);
  const auto deaths = instance.take_rift_deaths();
  const auto credit = instance.take_mound_contributions();
  check(deaths.size() == 1 && deaths.front().life == life && instance.take_rift_deaths().empty() &&
            credit.size() == 1 && credit.front().contributor == account &&
            credit.front().damage == count && instance.take_mound_contributions().empty(),
        "gameplay consumers lost or replayed a death or contribution during a burst");
  instance.step(.03);
  const world::WorldSnapshot snapshot(instance, 0);
  const world::WorldRead frozen(&instance, &snapshot);
  check(frozen.events().size() == count && frozen.events().front().sequence == 1 &&
            instance.feedback_overflows() == 0, "the publication window lost early mob numbers");
  const app::PublishEvents index(frozen, 0);
  check(index.feedback_after(0).size() == count && index.feedback_after(count - 1).size() == 1 &&
            index.feedback_after(count).empty(), "feedback index lost a number or replayed a cursor");
  for (const auto& event : frozen.events()) {
    const auto* health = event.get<world::event::HealthChange>();
    check(health && event.entity == target && health->hit.source.account == account,
          "diagnostic or unowned hit entered the feedback burst");
  }
  instance.step(.03);
  check(instance.events().size() <= world::limits::maximum_event_log &&
            frozen.events().size() == count, "published overflow did not retire independently");
}

void relic_feedback_is_bounded_by_visible_hits() {
  world::WorldInstance instance(core::WorldInstanceId(1), map("garden"), 42, catalog());
  world::Loadout relic{};
  relic[0] = {world::Petal::relic, world::Rarity::eternal};
  instance.enqueue_loadout(core::AccountId(1), relic);
  constexpr unsigned count = 50;
  for (unsigned i = 1; i <= count; ++i) {
    instance.enqueue_join(core::AccountId(i), core::ConnectionId(i));
  }
  instance.step(.03);
  check(instance.players().live_count() == count, "not all Relic players joined");
  for (auto& [account, player] : instance.players().present()) {
    const auto i = account.value() - 1;
    instance.bodies().find(player.body)->position = {1200. + (i % 10) * 100, 1200. + (i / 10) * 100};
    auto& status = instance.profile(player.body)->status;
    status.invulnerable_until = 0;
    status.poison_dps = 100;
    status.poison_until = 2;
  }
  instance.step(.03);
  for (const auto& [account, player] : instance.players().present()) {
    const auto* flower = instance.profile(player.body);
    check(std::abs(flower->max_health - flower->health - 3) < 1e-6,
          "Relic changed total per-player poison damage");
  }
  check(instance.event_cursor() == 0, "continuous flower damage has no client feedback");
  const auto* owner = instance.players().find_account(core::AccountId(1));
  for (int i = 0; i < 3; ++i) {
    const auto id = instance.spawn_entity(world::EntityKind::projectile, "shot",
                                          instance.bodies().find(owner->body)->position, 2, 10);
    auto* shot = instance.profile(id);
    shot->hostile = true;
    shot->damage = 50 * (i + 1);
    shot->lifetime = 1;
  }
  instance.step(.03);
  check(instance.events().size() == count, "shared impacts must flash each flower only once");
  for (const auto& event : instance.events()) {
    const auto* health = event.get<world::event::HealthChange>();
    check(health && health->hit.damage == 1, "shared impacts must preserve the first hit amount");
  }
}

void publication_keeps_its_camera_and_event_cursor() {
  Fixture fixture;
  const auto* player = fixture.primary.players().find_account(fixture.client.session.account());
  const auto body = player->body;
  const auto floor = fixture.primary.event_cursor();
  fixture.publish([&] {
    fixture.primary.bodies().find(body)->position = {3000, 3000};
    fixture.primary.spawn_drop(world::Petal::basic, world::Rarity::common,
                               {3000, 3000}, player->account);
  });
  check(fixture.client.contains(wire::camera_delta(app::view_handle, 512, 512)),
        "publication read a future camera position");
  check(fixture.client.state().at("eventCursor").as_integer() == static_cast<std::int64_t>(floor),
        "publication skipped events produced after freezing");
  fixture.client.acknowledge();
  const auto next_floor = fixture.primary.event_cursor();
  fixture.primary.enqueue_kill(player->life);
  fixture.publish([&] { fixture.router.start_step(.05); });
  fixture.router.wait_step();
  check(fixture.client.contains(wire::camera_delta(app::view_handle, 3000, 3000)),
        "next publication did not advance its camera");
  check(fixture.client.state().at("eventCursor").as_integer() ==
            static_cast<std::int64_t>(next_floor), "concurrent simulation moved the publish cursor");
  check(fixture.primary.players().find_account(player->account)->phase == sim::PlayerPhase::dead,
        "next simulation did not actually overlap publication");
  check(fixture.primary.event_cursor() > next_floor &&
            fixture.primary.events().back().is<world::event::Pickup>(),
        "the concurrent step must emit a death pickup after the frozen cursor");
  fixture.publish();
  check(fixture.client.state().at("eventCursor").as_integer() ==
            static_cast<std::int64_t>(fixture.primary.event_cursor()), "later events were lost");
}

void saturated_pool_does_not_block_publication() {
  Fixture fixture;
  fixture.router.register_map(std::make_shared<const world::GardenMap>(map("desert")));
  auto* other = fixture.router.admin_world("desert");
  const auto account = fixture.client.session.account();
  std::promise<void> callback_waiting;
  auto pending = callback_waiting.get_future();
  std::atomic<unsigned> effects{};
  const auto owner = std::this_thread::get_id();
  for (auto* instance : {&fixture.primary, other}) {
    if (!instance->players().find_account(account)) {
      instance->enqueue_loadout(account, {});
      instance->enqueue_join(account, core::ConnectionId(1000));
      instance->step(.05);
    }
    const auto life = instance->players().find_account(account)->life;
    const auto mob = instance->spawn_mob(world::Mob::rock, {1200, 1200}, 20, 1);
    instance->profile(mob)->armor = 0;
    const auto shot = instance->spawn_entity(world::EntityKind::projectile, "Reward fixture",
                                             {1200, 1200}, 1, 1, account, life);
    instance->profile(shot)->damage = 1;
    instance->profile(shot)->lifetime = instance->elapsed() + 1;
    instance->set_base_drop_multiplier_handler([&] {
      check(std::this_thread::get_id() == owner, "callback escaped the session owner");
      ++effects;
      return 1u;
    });
  }
  std::atomic<bool> notified{};
  fixture.router.start_step(.05, [&] {
    if (!notified.exchange(true)) callback_waiting.set_value();
  });
  check(pending.wait_for(std::chrono::seconds(5)) == std::future_status::ready,
        "simulation never reached its callback");
  std::atomic<unsigned> projections{};
  std::array<std::function<void()>, 8> jobs;
  for (auto& job : jobs) job = [&] { ++projections; };
  fixture.router.project(jobs, true);
  check(projections == jobs.size() && effects == 0,
        "projection required executing a session callback concurrently");
  fixture.router.wait_step();
  check(effects == 2, "an external callback was repeated or lost");
}

void shutdown_drains_a_future_step_without_waiting_for_its_deadline() {
  Fixture fixture;
  const auto before = fixture.primary.tick();
  const auto started = std::chrono::steady_clock::now();
  fixture.router.start_step(.05, {}, started + std::chrono::hours(1));
  fixture.router.wait_step(true);
  check(fixture.primary.tick() == before + 1 &&
            std::chrono::steady_clock::now() - started < std::chrono::seconds(2),
        "shutdown waited for a future scheduled tick");
}

void forge_commits_before_freezing_and_next_simulation() {
  Fixture fixture("jungle");
  const double titan_radius = world::map_object_definition(world::MapObjectKind::titan).radius;
  fixture.primary.spawn_npc(world::MapObjectKind::titan, world::Rarity::unique,
                            {512 + titan_radius + 100, 512});
  check(fixture.primary.nearby_npc(fixture.client.session.account(),
                                  world::MapObjectKind::titan).has_value(),
        "forge publication fixture must start within Titan interaction range");
  check(fixture.guests.pickup(fixture.token, "forge-material", 5, 7, 5).committed,
        "cannot seed forge materials");
  fixture.publish();
  fixture.client.acknowledge();
  fixture.client.request(59, wire::Writer{}.varuint(5).u8(7).bytes);
  fixture.clock.advance(5001);
  fixture.publish([&] {
    check(fixture.guests.public_uniques().size() == 1, "forge was not committed before freeze");
    fixture.router.start_step(.05);
  });
  fixture.router.wait_step();
  const auto expected = wire::unique_cooldowns_delta(app::region_handle,
      std::array{wire::UniqueCooldown{5, static_cast<std::uint64_t>(
          std::ceil(fixture.guests.forge_states().front().ready_at))}});
  check(fixture.client.contains(expected), "committed forge cooldown missed its frozen publication");
  fixture.publish([&] { fixture.router.start_step(.05); });
  fixture.router.wait_step();
  check(fixture.guests.public_uniques().size() == 1, "forge executed again in the next publication");
}

void transfer_waits_for_the_boundary_and_fences_old_receipts() {
  Fixture fixture;
  fixture.router.register_map(std::make_shared<const world::GardenMap>(map("desert")));
  fixture.publish();
  const auto source_tick = fixture.client.tick;
  fixture.client.acknowledge();
  const auto account = fixture.client.session.account();
  const auto source = *fixture.primary.players().find_account(account);
  fixture.publish([&] { fixture.router.start_step(.05); });
  bool rejected{};
  try {
    fixture.router.transfer(account, source.controller, source.life, "desert", "entry", "blocked");
  } catch (const std::logic_error&) { rejected = true; }
  bool receipt_rejected{};
  try { fixture.router.confirm_projection(account, fixture.primary); }
  catch (const std::logic_error&) { receipt_rejected = true; }
  fixture.router.wait_step();
  check(rejected && receipt_rejected && fixture.router.world_for(account) == &fixture.primary,
        "transfer mutated authority during simulation");
  const auto first = fixture.router.transfer(account, source.controller, source.life,
                                              "desert", "entry", "pipeline-transfer");
  check(first.committed(), "boundary transfer failed");
  fixture.publish([&] { fixture.router.start_step(.05); });
  fixture.router.wait_step();
  fixture.client.send(wire::Writer{}.u8(transport::client_world_receipt)
                          .varuint(fixture.client.epoch).varuint(source_tick).bytes);
  check(fixture.router.operations().at({account, "pipeline-transfer"}).phase == app::TransferPhase::active,
        "old source receipt completed the destination transfer");
  const auto replay = fixture.router.transfer(account, source.controller, source.life,
                                               "desert", "entry", "pipeline-transfer");
  check(replay.replayed && replay.destination_life == first.destination_life,
        "transfer replay created another destination life");
  check(fixture.client.state().at("mapId").as_string() == "desert",
        "publication failed to synchronize the destination");
}

void respawn_during_departure_keeps_destination_input_fenced() {
  Fixture fixture;
  fixture.router.register_map(std::make_shared<const world::GardenMap>(map("desert")));
  fixture.publish();
  fixture.client.acknowledge();
  const auto account = fixture.client.session.account();
  const auto source = *fixture.primary.players().find_account(account);
  check(fixture.router.transfer(account, source.controller, source.life,
      "desert", "entry", "respawn-during-departure").committed(), "test transfer failed");
  fixture.publish();
  auto* destination = fixture.router.world_for(account);
  const auto arrival = *destination->players().find_account(account);
  destination->enqueue_kill(arrival.life);
  fixture.router.step(.05);
  destination->enqueue_respawn(arrival.controller, arrival.life);
  fixture.router.step(.05);
  check(destination->players().find_account(account)->life != arrival.life,
        "destination did not respawn during departure");
  fixture.publish();
  fixture.client.acknowledge();  // Only departure/clock data has been displayed.
  fixture.client.request(cc::input,
      wire::Writer{}.varuint(4).f32(0).f32(100).u8(255).f32(1).bytes);
  fixture.publish([&] { fixture.router.start_step(.05); });
  fixture.router.wait_step();
  check(destination->players().find_account(account)->lastInputSequence == 0,
        "a departure receipt authorized input to an unseen respawned destination");
  check(fixture.router.operations().at({account, "respawn-during-departure"}).phase ==
            app::TransferPhase::active, "departure receipt completed destination transfer");
}

void compact_wire_deltas_merge_fields_and_suppress_noise() {
  auto instance = world::WorldInstance(core::WorldInstanceId(1), map("garden"), 71, catalog());
  const auto account = core::AccountId(1);
  instance.enqueue_loadout(account, {});
  instance.enqueue_join(account, core::ConnectionId(1));
  instance.step(.05);
  const auto player = *instance.players().find_account(account);
  const auto mob = instance.spawn_mob(world::Mob::rock, {560, 560}, 30, 10000);
  instance.profile(mob)->armor = 0;

  app::LogicalSession state;
  state.account = account;
  state.world = &instance;
  state.playing = true;
  state.life = player.life;
  state.body = player.body;
  state.entity_handle = app::limits::first_player_entity_handle;
  state.event_cursor = instance.event_cursor();
  app::PhaseDurations phases;
  std::vector<app::Bytes> commands;

  // 1. Baseline creation merges all appearance/health/player fields into 1 sparse record per entity.
  {
    app::PublishViews views(instance);
    const auto baseline = app::world_baseline_records(state, phases, true, views);
    const auto mob_handle = state.wire_handles.at(mob);
    std::size_t mob_sparse = 0;
    for (const auto& rec : baseline) {
      wire::Reader r(rec);
      const auto h = r.u32();
      const auto hdr = r.u8();
      if (h == mob_handle && hdr == wire::protocol::entity_header::xor_mask) ++mob_sparse;
    }
    check(mob_sparse == 1, "Mob creation must merge all sparse fields into a single record");
  }

  // 2. Sub-quantization HP change (10000 -> 9999 -> still 254/255? wait: 9999/10000*255=254.97->254,
  //    then 9999 -> 9998 -> still 254!) and sub-pixel <0.25px jitter must emit ZERO mob delta bytes.
  auto* mob_body = instance.bodies().find(mob);
  auto* mob_prof = instance.profile(mob);
  mob_prof->health = 9990;  // drops quantized byte 255 -> 254 (emits once)
  {
    app::PublishViews views(instance);
    const auto first_drop = app::world_delta_records(state, phases, views, commands);
    check(!first_drop.empty(), "First quantized HP drop must emit a delta");
  }
  mob_prof->health = 9985;  // still floor(9985/10000*255) == 254
  mob_body->position.x += 0.10;  // < 0.25px deadzone
  {
    app::PublishViews views(instance);
    const auto quiet = app::world_delta_records(state, phases, views, commands);
    const auto mob_handle = state.wire_handles.at(mob);
    bool saw_mob = false;
    for (const auto& rec : quiet) {
      wire::Reader r(rec);
      if (r.u32() == mob_handle) saw_mob = true;
    }
    check(!saw_mob, "Unchanged quantized HP + sub-pixel jitter must emit zero mob bytes");
  }

  // 3. Drift-free deadzone: accumulating 0.10 + 0.10 + 0.10 = 0.30px >= 0.25px MUST emit position_x
  //    ONLY (omitting unchanged position_y and angle) in a single compact record!
  mob_body->position.x += 0.10;
  {
    app::PublishViews views(instance);
    (void)app::world_delta_records(state, phases, views, commands);
  }
  mob_body->position.x += 0.10;
  {
    app::PublishViews views(instance);
    const auto moved = app::world_delta_records(state, phases, views, commands);
    const auto mob_handle = state.wire_handles.at(mob);
    std::vector<app::Bytes> mob_recs;
    for (const auto& rec : moved) {
      wire::Reader r(rec);
      if (r.u32() == mob_handle) mob_recs.push_back(rec);
    }
    check(mob_recs.size() == 1 && mob_recs[0].size() < 16,
          "Accumulated X-only motion must emit 1 compact sparse record omitting Y and angle");
  }

  // 4. Simultaneous position + angle + radius + health + shield change merges into ONE SparseEntity record.
  mob_body->position.x += 5.0;
  mob_body->position.y += 4.0;
  mob_body->facing = {0.0, 1.0};
  mob_prof->health = 5000;
  mob_prof->display_radius = 45.0;
  mob_prof->status.shield = 2000.0;
  {
    app::PublishViews views(instance);
    const auto multi = app::world_delta_records(state, phases, views, commands);
    const auto mob_handle = state.wire_handles.at(mob);
    std::size_t mob_count = 0;
    for (const auto& rec : multi) {
      wire::Reader r(rec);
      if (r.u32() == mob_handle) ++mob_count;
    }
    check(mob_count == 1, "Multi-field delta must merge into a single SparseEntity record");
  }
}

void passive_profile_coalescing_and_bandwidth_metrics() {
  Fixture fixture("garden", 1);
  fixture.sessions.set_passive_profile_interval(std::chrono::milliseconds(120));
  fixture.publish();

  const auto count_reliable_frames = [&] {
    std::size_t n{};
    for (const auto& f : fixture.client.decoded) {
      if (!f.empty() && f.front() == transport::server_reliable) ++n;
    }
    return n;
  };

  // 1. First pickup after idle sends IMMEDIATELY (leading edge, 0ms delay).
  check(fixture.guests.pickup(fixture.token, "lead-1", 1, 1, 1).committed, "Seed leading pickup");
  fixture.publish();
  check(count_reliable_frames() == 1,
        "Leading-edge passive profile update must deliver immediately");

  // 2. Rapid subsequent pickups within the 120ms window are coalesced (0 profile frames).
  check(fixture.guests.pickup(fixture.token, "burst-2", 1, 1, 1).committed, "Seed burst pickup 2");
  check(fixture.guests.pickup(fixture.token, "burst-3", 1, 1, 2).committed, "Seed burst pickup 3");
  fixture.publish();
  check(count_reliable_frames() == 0,
        "Rapid passive profile updates inside throttle window must be coalesced");

  // 3. After interval elapses, ONE coalesced profile update flushes both pickups together.
  std::this_thread::sleep_for(std::chrono::milliseconds(140));
  fixture.publish();
  check(count_reliable_frames() == 1,
        "Trailing-edge passive profile update must flush after interval");

  // 4. Death bypasses throttle and flushes pending profile immediately.
  check(fixture.guests.pickup(fixture.token, "before-death", 1, 1, 1).committed,
        "Seed pre-death pickup");
  const auto* player = fixture.primary.players().find_account(fixture.client.session.account());
  check(player != nullptr, "Expected active player");
  fixture.primary.enqueue_kill(player->life);
  fixture.router.step(0.05);
  fixture.publish();
  check(count_reliable_frames() == 1,
        "Death must bypass passive profile throttle and flush immediately");

  // 5. BandwidthWindow summarizes Mbps and frame averages cleanly.
  app::BandwidthWindow bw_win;
  const auto t0 = app::BandwidthWindow::Clock::now();
  app::BandwidthCounters sample;
  sample.total_bytes = 250'000;
  sample.total_frames = 500;
  sample.world_delta_bytes = 200'000;
  sample.profile_bytes = 25'000;
  sample.guild_bytes = 5'000;
  bw_win.record(sample, t0 - std::chrono::seconds(2));
  bw_win.record(sample, t0);
  const auto summary = bw_win.summarize(100, 40, t0);
  check(summary.total_mbps > 1.9 && summary.total_mbps < 2.1 &&
            summary.world_delta_mbps > 1.5 && summary.profile_mbps > 0.19 &&
            summary.connections == 100 && summary.playing_sessions == 40 &&
            summary.avg_frame_bytes == 500.0,
        "BandwidthWindow Mbps summary mismatch");
}

void offscreen_margin_and_crowded_other_petal_throttling() {
  auto instance = world::WorldInstance(core::WorldInstanceId(1), map("garden"), 73, catalog());
  const auto account1 = core::AccountId(1);
  const auto account2 = core::AccountId(2);
  world::Loadout loadout{};
  loadout[0] = {world::Petal::basic, world::Rarity::common};
  // Spawn both flowers in the map interior so edge-clamped camera AOI does not
  // pull the off-screen margin mob into the visible viewport.
  const core::Vec2 center{2048.0, 2048.0};
  instance.set_reentry_point(account1, center);
  instance.set_reentry_point(account2, center);
  instance.enqueue_loadout(account1, loadout);
  instance.enqueue_loadout(account2, loadout);
  instance.enqueue_join(account1, core::ConnectionId(1));
  instance.enqueue_join(account2, core::ConnectionId(2));
  for (int i = 0; i < 60; ++i) instance.step(.05);
  const auto player1 = *instance.players().find_account(account1);
  const auto player2 = *instance.players().find_account(account2);

  // Off-screen AOI margin mob: strictly outside visible half-width (1040 + radius 20 = 1060)
  // yet inside AOI (1100 + 128 = 1228).
  const auto margin_mob = instance.spawn_mob(world::Mob::rock, {center.x + 1120.0, center.y}, 20, 5000);
  // Populate >120 entities inside AOI so crowded_aoi triggers.
  for (int i = 0; i < 125; ++i) {
    const double dx = -500.0 + (i % 15) * 70.0;
    const double dy = (i < 60 ? -380.0 : 220.0) + ((i / 15) % 4) * 35.0;
    (void)instance.spawn_mob(world::Mob::rock, {center.x + dx, center.y + dy}, 15, 500);
  }

  // Locate one own petal (account1) and one other player's decorative petal (account2).
  core::EntityId own_petal;
  core::EntityId other_petal;
  for (const auto& ps : instance.petal_states()) {
    if (!ps.entity.valid()) continue;
    if (ps.owner_life == player1.life && !own_petal.valid()) own_petal = ps.entity;
    if (ps.owner_life == player2.life && !other_petal.valid()) other_petal = ps.entity;
  }
  check(own_petal.valid() && other_petal.valid(), "Expected both own and other decorative petals");

  app::LogicalSession state;
  state.account = account1;
  state.world = &instance;
  state.playing = true;
  state.life = player1.life;
  state.body = player1.body;
  state.entity_handle = app::limits::first_player_entity_handle;
  state.event_cursor = instance.event_cursor();
  app::PhaseDurations phases;
  std::vector<app::Bytes> commands;

  {
    app::PublishViews views(instance);
    (void)app::world_baseline_records(state, phases, true, views);
  }
  const auto margin_handle = state.wire_handles.at(margin_mob);
  const auto own_petal_handle = state.wire_handles.at(own_petal);
  const auto other_petal_handle = state.wire_handles.at(other_petal);
  const auto has_handle = [](const std::vector<app::Bytes>& recs, std::uint32_t handle) {
    for (const auto& rec : recs) {
      wire::Reader r(rec);
      if (r.u32() == handle) return true;
    }
    return false;
  };

  // 1. Off-screen margin mob: 4px jitter is suppressed (<16px), +14px (18px total) emits cleanly.
  auto* margin_body = instance.bodies().find(margin_mob);
  margin_body->position.x += 4.0;
  {
    ++state.world_tick;
    app::PublishViews views(instance);
    const auto d1 = app::world_delta_records(state, phases, views, commands);
    check(!has_handle(d1, margin_handle), "Off-screen AOI margin mob <16px shift must be suppressed");
  }
  margin_body->position.x += 14.0;
  {
    ++state.world_tick;
    app::PublishViews views(instance);
    const auto d2 = app::world_delta_records(state, phases, views, commands);
    check(has_handle(d2, margin_handle), "Off-screen AOI margin mob >=16px cumulative shift must emit");
  }

  // 2. Crowded AOI (>120 entities): own petal stays full-rate (4/4 ticks),
  //    other player's decorative petal staggers to half-rate (2/4 ticks).
  auto* own_body = instance.bodies().find(own_petal);
  auto* other_body = instance.bodies().find(other_petal);
  std::size_t own_emits = 0;
  std::size_t other_emits = 0;
  for (int tick = 0; tick < 4; ++tick) {
    own_body->position.x += 5.0;
    other_body->position.x += 5.0;
    ++state.world_tick;
    app::PublishViews views(instance);
    const auto d = app::world_delta_records(state, phases, views, commands);
    if (has_handle(d, own_petal_handle)) ++own_emits;
    if (has_handle(d, other_petal_handle)) ++other_emits;
  }
  check(own_emits == 4, "Own petals must remain full-rate even in crowded AOI");
  check(other_emits == 2, "Other players' decorative petals must stagger to half-rate in crowded AOI");
}

void split_checkpoint_commits_to_owner_without_retry_stall() {
  auto cp_map = world::GardenMap::load_from_text(R"({
    "schema":"world.compiled-map/1","mapId":"ocean",
    "source":{"sha256":"pipeline-cp"},"grid":{"width":8,"height":8,"tileWidth":512},
    "bounds":{"minX":0,"minY":0,"maxX":4096,"maxY":4096},
    "playableRegion":{"minX":0,"minY":0,"maxX":4096,"maxY":4096},
    "spawn":[512,512],"collision":[],"spawnAreas":[],
    "checkpoints":[{
      "id":"cp-1","x":1536,"y":1536,"width":512,"height":512,"center":[1792,1792],"level":1,
      "shape":{"kind":"rectangle","points":[[1536,1536],[2048,1536],[2048,2048],[1536,2048]]}
    },{
      "id":"cp-2","x":2560,"y":1536,"width":512,"height":512,"center":[2816,1792],"level":1,
      "shape":{"kind":"rectangle","points":[[2560,1536],[3072,1536],[3072,2048],[2560,2048]]}
    }],
    "warps":[],"respawnAreas":[]})");
  auto instance = world::WorldInstance(core::WorldInstanceId(1), std::move(cp_map), 79, catalog());
  const auto owner = core::AccountId(42);
  const auto conn = core::ConnectionId(42);
  world::Loadout loadout{};
  loadout[0] = {world::Petal::splitter, world::Rarity::super};
  instance.enqueue_loadout(owner, loadout);
  instance.enqueue_join(owner, conn);
  instance.step(.05);

  const std::array<world::Loadout, 2> part_loadouts{loadout, {}};
  const std::array<world::TalentSet, 2> part_talents{};
  check(instance.sync_split_group(owner, conn, 2, 0, part_loadouts, part_talents),
        "Expected split group creation");
  const auto sibling = world::split_part_account(owner, 1);
  const auto* owner_rec = instance.players().find_account(owner);
  const auto* sibling_rec = instance.players().find_account(sibling);
  check(owner_rec != nullptr && owner_rec->body.valid(), "Expected live split owner");
  check(sibling_rec != nullptr && sibling_rec->body.valid(), "Expected live split sibling");
  check(instance.map().checkpoints().size() == 2, "Expected two equal-tier checkpoints");

  // Move split sibling directly into cp-1 and install a checkpoint handler that
  // ONLY accepts the real owner account (matching Sessions::commit_checkpoint).
  const auto& cp1 = instance.map().checkpoints()[0];
  const auto& cp2 = instance.map().checkpoints()[1];
  instance.bodies().find(sibling_rec->body)->position = cp1.center;

  std::size_t handler_calls = 0;
  instance.set_checkpoint_handler([&](core::AccountId acc, const world::CheckpointProgress&) {
    ++handler_calls;
    return acc == owner;
  });

  // Verify deferred commit: with reward batching enabled, step_until_rewards must
  // NOT call checkpoint_handler_ mid-tick; it commits in the returned finish closure.
  instance.set_reward_batches(
      [](std::span<const world::MobDefeat>) -> std::optional<bool> { return true; },
      [](std::span<const world::PickupRequest> reqs) -> std::optional<std::vector<bool>> {
        return std::vector<bool>(reqs.size(), true);
      });
  instance.enable_drop_snapshot();
  auto finish = instance.step_until_rewards(.05, world::TickTasks{});
  check(handler_calls == 0, "Checkpoint commit must be deferred out of step_until_rewards");
  check(static_cast<bool>(finish), "Deferred checkpoint commit must return a finish closure");
  finish();
  check(handler_calls == 1, "Deferred finish must commit checkpoint once to owner");

  // 4 more ticks while sibling stays in cp-1 AND primary stands in equal-tier cp-2:
  // must NEVER ping-pong between cp-1 and cp-2!
  instance.bodies().find(owner_rec->body)->position = cp2.center;
  for (int i = 0; i < 4; ++i) {
    instance.step(.05);
  }
  check(handler_calls == 1,
        "Split parts in two equal-tier checkpoints must not ping-pong or retry every tick");
  const auto* saved = instance.checkpoint_progress(owner);
  check(saved != nullptr && saved->checkpoint_id == cp1.id,
        "Owner checkpoint progress must remain stably on cp-1");
}

void very_crowded_aoi_tiers_and_private_drop_visibility() {
  auto instance = world::WorldInstance(core::WorldInstanceId(1), map("garden"), 88, catalog());
  const auto account1 = core::AccountId(1);
  const auto account2 = core::AccountId(2);
  world::Loadout loadout{};
  loadout[0] = {world::Petal::basic, world::Rarity::common};
  const core::Vec2 center{2048.0, 2048.0};
  instance.set_reentry_point(account1, center);
  instance.set_reentry_point(account2, center);
  instance.enqueue_loadout(account1, loadout);
  instance.enqueue_loadout(account2, loadout);
  instance.enqueue_join(account1, core::ConnectionId(1));
  instance.enqueue_join(account2, core::ConnectionId(2));
  for (int i = 0; i < 60; ++i) instance.step(.05);
  const auto player1 = *instance.players().find_account(account1);
  const auto player2 = *instance.players().find_account(account2);

  // Verify private drops stay visible to their owner (and unfiltered observers)
  // even after excluding private drops from InterestGrid cells.
  const auto drop1 = instance.spawn_drop(
      world::Petal::basic, world::Rarity::common, center + core::Vec2{40.0, 0.0}, account1, 1);
  const auto drop2 = instance.spawn_drop(
      world::Petal::basic, world::Rarity::common, center + core::Vec2{-40.0, 0.0}, account2, 1);
  instance.prepare_visibility();
  const auto seen_by_1 = instance.interest_ids(center, {600.0, 600.0}, account1);
  const auto seen_all = instance.interest_ids(center, {600.0, 600.0}, {});
  check(std::ranges::find(seen_by_1, drop1) != seen_by_1.end(),
        "Owner must still see own private drop after InterestGrid separation");
  check(std::ranges::find(seen_by_1, drop2) == seen_by_1.end(),
        "Other player's private drop must stay hidden from account1");
  check(std::ranges::find(seen_all, drop1) != seen_all.end() &&
            std::ranges::find(seen_all, drop2) != seen_all.end(),
        "Unfiltered interest query must still include all private drops in bounds");

  core::EntityId own_petal;
  core::EntityId other_petal;
  for (const auto& ps : instance.petal_states()) {
    if (!ps.entity.valid()) continue;
    if (ps.owner_life == player1.life && !own_petal.valid()) own_petal = ps.entity;
    if (ps.owner_life == player2.life && !other_petal.valid()) other_petal = ps.entity;
  }
  check(own_petal.valid() && other_petal.valid(), "Expected both own and other petals");

  // Populate >240 entities inside AOI for very_crowded_aoi tier.
  for (int i = 0; i < 255; ++i) {
    const double dx = -600.0 + (i % 20) * 60.0;
    const double dy = -380.0 + (i / 20) * 55.0;
    (void)instance.spawn_mob(world::Mob::rock, {center.x + dx, center.y + dy}, 12, 500);
  }

  app::LogicalSession state;
  state.account = account1;
  state.world = &instance;
  state.playing = true;
  state.life = player1.life;
  state.body = player1.body;
  state.entity_handle = app::limits::first_player_entity_handle;
  state.event_cursor = instance.event_cursor();
  app::PhaseDurations phases;
  std::vector<app::Bytes> commands;

  {
    app::PublishViews views(instance);
    (void)app::world_baseline_records(state, phases, true, views);
  }
  const auto own_handle = state.wire_handles.at(own_petal);
  const auto other_handle = state.wire_handles.at(other_petal);
  const auto has_handle = [](const std::vector<app::Bytes>& recs, std::uint32_t handle) {
    for (const auto& rec : recs) {
      wire::Reader r(rec);
      if (r.u32() == handle) return true;
    }
    return false;
  };

  auto* own_body = instance.bodies().find(own_petal);
  auto* other_body = instance.bodies().find(other_petal);
  std::size_t own_emits = 0;
  std::size_t other_emits = 0;
  for (int tick = 0; tick < 8; ++tick) {
    own_body->position.x += 10.0;
    other_body->position.x += 10.0;
    ++state.world_tick;
    app::PublishViews views(instance);
    const auto d = app::world_delta_records(state, phases, views, commands);
    if (has_handle(d, own_handle)) ++own_emits;
    if (has_handle(d, other_handle)) ++other_emits;
  }
  check(own_emits == 8, "Own petals must stay full-rate in very_crowded_aoi (>240)");
  check(other_emits == 2,
        "Other players' decorative petals must stagger to 1/4 rate in very_crowded_aoi (>240)");

  // Push above >400 entities inside AOI for extreme_crowded_aoi tier.
  for (int i = 0; i < 165; ++i) {
    const double dx = -580.0 + (i % 20) * 60.0;
    const double dy = -350.0 + (i / 20) * 55.0;
    (void)instance.spawn_mob(world::Mob::rock, {center.x + dx, center.y + dy}, 12, 500);
  }
  {
    ++state.world_tick;
    app::PublishViews views(instance);
    (void)app::world_delta_records(state, phases, views, commands);
  }
  own_emits = 0;
  other_emits = 0;
  for (int tick = 0; tick < 8; ++tick) {
    own_body->position.x += 10.0;
    other_body->position.x += 10.0;
    ++state.world_tick;
    app::PublishViews views(instance);
    const auto d = app::world_delta_records(state, phases, views, commands);
    if (has_handle(d, own_handle)) ++own_emits;
    if (has_handle(d, other_handle)) ++other_emits;
  }
  check(own_emits == 8, "Own petals must stay full-rate in extreme_crowded_aoi (>400)");
  check(other_emits == 1,
        "Other players' decorative petals must stagger to 1/8 rate in extreme_crowded_aoi (>400)");

  // Verify PublishEvents intrusive slot chains index impacts accurately.
  const auto cursor = instance.event_cursor();
  const auto target_mob = instance.spawn_mob(world::Mob::rock, center + core::Vec2{5.0, 0.0}, 20, 500);
  instance.step(.05);
  instance.step(.05);
  const app::PublishEvents events(world::WorldRead(&instance), cursor);
  std::size_t indexed_total = 0;
  for (std::size_t slot = 0; slot < events.impact_head_by_slot.size(); ++slot) {
    std::uint64_t prev_seq = std::numeric_limits<std::uint64_t>::max();
    for (std::uint32_t idx = events.impact_head_by_slot[slot];
         idx != app::PublishEvents::invalid_impact; idx = events.impact_next[idx]) {
      check(events.impacts[idx].entity.slot == slot, "Impact slot chain must match entity slot");
      check(events.impacts[idx].sequence <= prev_seq,
            "Impact slot chain must be ordered newest-first");
      prev_seq = events.impacts[idx].sequence;
      ++indexed_total;
    }
  }
  check(indexed_total == events.impacts.size(),
        "PublishEvents slot chains must cover every recorded impact");
  (void)target_mob;
}

void map_edge_interest_center_clamps_to_viewport() {
  auto instance = world::WorldInstance(core::WorldInstanceId(1), map("garden"), 91, catalog());
  const auto account = core::AccountId(1);
  // Spawn player near the right edge of the 4096x4096 map (x=3900), where the client camera
  // clamps at x = 4096 - 960 = 3136 and the viewport spans [2176, 4096].
  const core::Vec2 edge_pos{3900.0, 2048.0};
  instance.set_reentry_point(account, edge_pos);
  instance.enqueue_loadout(account, {});
  instance.enqueue_join(account, core::ConnectionId(1));
  instance.step(.05);
  const auto player = *instance.players().find_account(account);
  const auto far_side_mob =
      instance.spawn_mob(world::Mob::rock, {2300.0, 2048.0}, 20, 1000);
  app::LogicalSession state;
  state.account = account;
  state.world = &instance;
  state.playing = true;
  state.life = player.life;
  state.body = player.body;
  state.entity_handle = app::limits::first_player_entity_handle;
  state.event_cursor = instance.event_cursor();
  const auto interest_center = app::world_interest_center(state, edge_pos);
  check(std::abs(interest_center.x - 3136.0) < 1e-6 &&
            std::abs(interest_center.y - 2048.0) < 1e-6,
        "Edge-adjacent player must clamp AOI interest center to viewport half-width");
  app::PhaseDurations phases;
  app::PublishViews views(instance);
  (void)app::world_baseline_records(state, phases, true, views);
  check(state.wire_handles.contains(far_side_mob),
        "Far-side viewport mob (1600px from edge-adjacent flower) must stay visible in AOI");
}
}  // namespace

int main() {
  try {
    incremental_profiles_match_reloads();
    snapshot_owns_values_and_interest_closure();
    parallel_capture_preserves_sparse_views();
    private_drop_interest_and_retirement_cursor();
    selected_snapshot_keeps_current_lives_and_talent_versions();
    selected_snapshot_preserves_baseline_and_deltas("garden");
    selected_snapshot_preserves_baseline_and_deltas("pyramid");
    feedback_burst_preserves_consumers();
    relic_feedback_is_bounded_by_visible_hits();
    publication_keeps_its_camera_and_event_cursor();
    saturated_pool_does_not_block_publication();
    shutdown_drains_a_future_step_without_waiting_for_its_deadline();
    forge_commits_before_freezing_and_next_simulation();
    transfer_waits_for_the_boundary_and_fences_old_receipts();
    respawn_during_departure_keeps_destination_input_fenced();
    compact_wire_deltas_merge_fields_and_suppress_noise();
    passive_profile_coalescing_and_bandwidth_metrics();
    offscreen_margin_and_crowded_other_petal_throttling();
    split_checkpoint_commits_to_owner_without_retry_stall();
    very_crowded_aoi_tiers_and_private_drop_visibility();
    map_edge_interest_center_clamps_to_viewport();
    std::cout << "frozen publication pipeline passed\n";
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
