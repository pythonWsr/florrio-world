#include "host/transform_abi.hpp"

#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace {

using florr::client::core::LinearMemory;
using florr::client::core::ScalarClock;
namespace host = florr::client::host;
namespace world = florr::client::world;

struct TransformLayout {
  static constexpr std::uint32_t entity = 0;
  static constexpr std::uint32_t x = 64;
  static constexpr std::uint32_t y = 96;
  static constexpr std::uint32_t angle = 128;
  static constexpr std::uint32_t pending_x = 160;
  static constexpr std::uint32_t map_reference = 292;
  static constexpr std::uint32_t resolved = 352;
  static constexpr std::uint32_t world_x = 360;
  static constexpr std::uint32_t world_y = 368;
  static constexpr std::uint32_t independent_angle = 384;
  static constexpr std::uint32_t size = 392;
};

struct EntityLayout {
  static constexpr std::uint32_t world = 0;
  static constexpr std::uint32_t handle = 28;
  static constexpr std::uint32_t map_flags = 58;
  static constexpr std::uint32_t parent_flags = 60;
  static constexpr std::uint32_t transform = 84;
  static constexpr std::uint32_t parent = 136;
  static constexpr std::uint32_t size = 144;
};

struct WorldLayout {
  static constexpr std::uint32_t map_controls = 496;
  static constexpr std::uint32_t map_values = 500;
  static constexpr std::uint32_t map_mask = 508;
  static constexpr std::uint32_t map_count = 520;
  static constexpr std::uint32_t maps = 528;
  static constexpr std::uint32_t selected_count = 576;
  static constexpr std::uint32_t selected_values = 584;
  static constexpr std::uint32_t view_root = 1388;
  static constexpr std::uint32_t size = 1392;
};

struct ReferenceLayout {
  static constexpr std::uint32_t target = 0;
  static constexpr std::uint32_t next = 4;
  static constexpr std::uint32_t previous = 8;
};

struct Clock {
  double value = 60.0;
  std::size_t calls{};

  ScalarClock source() noexcept {
    return {this, [](void* context) noexcept {
              auto& clock = *static_cast<Clock*>(context);
              ++clock.calls;
              return clock.value;
            }};
  }
};

struct TransformRecord {
  std::uint32_t entity{};
  std::uint32_t transform{};
};

struct MapRecord {
  std::uint32_t address{};
  std::uint32_t owner{};
  std::uint32_t entity{};
  std::uint32_t handle{};

  std::uint32_t head() const noexcept { return owner + 4; }
};

std::uint64_t table_hash(std::uint32_t handle) noexcept {
  const auto folded = (handle & 32767u) ^ (handle >> 15);
  const auto product = static_cast<std::uint64_t>(folded) * 3432918353u;
  return product ^ (product >> 32);
}

struct Fixture {
  static constexpr std::uint32_t table_capacity = 32;
  static constexpr std::uint32_t table_mask = table_capacity - 1;

  std::vector<std::byte> bytes = std::vector<std::byte>(131072);
  LinearMemory memory{std::span<std::byte>(bytes)};
  std::uint32_t next = 32;
  std::uint32_t world_address = allocate(WorldLayout::size);
  std::uint32_t view_root = allocate(26888);
  std::uint32_t map_values = allocate(sizeof(std::uint32_t));
  std::uint32_t controls{};
  std::uint32_t values{};
  Clock clock;

  Fixture() {
    memory.store<std::uint32_t>(world_address, WorldLayout::view_root, view_root);
    memory.store<std::uint32_t>(world_address, WorldLayout::maps, map_values);
  }

  std::uint32_t allocate(std::uint32_t count) {
    const auto result = (next + 7u) & ~7u;
    next = result + count;
    assert(next <= bytes.size());
    return result;
  }

  host::TransformBinding binding() noexcept {
    return {memory, clock.source()};
  }

  void scalar(std::uint32_t address, double previous, double target,
              std::uint8_t active = 0, double timestamp = 0.0) {
    memory.store<double>(address, 0, previous);
    memory.store<double>(address, 8, target);
    memory.store<double>(address, 16, timestamp);
    memory.store<std::uint8_t>(address, 24, active);
  }

  void ring(std::uint32_t node, std::uint32_t target = 0) {
    memory.store<std::uint32_t>(node, ReferenceLayout::target, target);
    memory.store<std::uint32_t>(node, ReferenceLayout::next, node);
    memory.store<std::uint32_t>(node, ReferenceLayout::previous, node);
  }

  TransformRecord transform(double x, double y, double angle = 0.0) {
    TransformRecord record{allocate(EntityLayout::size),
                           allocate(TransformLayout::size)};
    memory.store<std::uint32_t>(record.entity, EntityLayout::world, world_address);
    memory.store<std::uint32_t>(record.entity, EntityLayout::transform,
                                record.transform);
    memory.store<std::uint32_t>(record.transform, TransformLayout::entity,
                                record.entity);
    scalar(record.transform + TransformLayout::x, x, x);
    scalar(record.transform + TransformLayout::y, y, y);
    scalar(record.transform + TransformLayout::angle, angle, angle);
    ring(record.transform + TransformLayout::map_reference);
    return record;
  }

  MapRecord map(std::uint32_t handle) {
    MapRecord record{allocate(4), allocate(16), allocate(EntityLayout::size),
                     handle};
    memory.store<std::uint32_t>(record.address, 0, record.owner);
    ring(record.head(), record.entity);
    memory.store<std::uint32_t>(record.entity, EntityLayout::world, world_address);
    memory.store<std::uint32_t>(record.entity, EntityLayout::handle, handle);
    memory.store<std::uint8_t>(record.entity, EntityLayout::map_flags, 4);
    return record;
  }

  void active_map(std::uint32_t map) {
    memory.store<std::uint32_t>(world_address, WorldLayout::map_count,
                                map ? 1 : 0);
    memory.store<std::uint32_t>(map_values, 0, map);
  }

  void initialize_table() {
    controls = allocate(table_capacity + 8);
    values = allocate(table_capacity * 8);
    for (std::uint32_t slot = 0; slot < table_capacity + 8; ++slot) {
      memory.store<std::uint8_t>(controls, slot, 0xff);
    }
    memory.store<std::uint32_t>(world_address, WorldLayout::map_controls, controls);
    memory.store<std::uint32_t>(world_address, WorldLayout::map_values, values);
    memory.store<std::uint32_t>(world_address, WorldLayout::map_mask, table_mask);
  }

  void table_entry(std::uint32_t slot, std::uint32_t handle, std::uint32_t map) {
    slot &= table_mask;
    const auto fingerprint = static_cast<std::uint8_t>(table_hash(handle) & 127u);
    memory.store<std::uint8_t>(controls, slot, fingerprint);
    if (slot < 8) {
      memory.store<std::uint8_t>(controls, table_capacity + slot, fingerprint);
    }
    memory.store<std::uint32_t>(values, slot * 8, handle);
    memory.store<std::uint32_t>(values, slot * 8 + 4, map);
  }

  void insert_map(const MapRecord& map) {
    auto slot = static_cast<std::uint32_t>(table_hash(map.handle) >> 7) & table_mask;
    while (memory.load<std::uint8_t>(controls, slot) != 0xff) {
      slot = (slot + 1) & table_mask;
    }
    table_entry(slot, map.handle, map.address);
  }

  void selected(std::uint32_t entity, float x, float y) {
    const auto selection = allocate(16);
    const auto entries = allocate(4);
    memory.store<std::uint32_t>(selection, 12, entity);
    memory.store<std::uint32_t>(entries, 0, selection);
    memory.store<std::uint32_t>(world_address, WorldLayout::selected_count, 1);
    memory.store<std::uint32_t>(world_address, WorldLayout::selected_values,
                                entries);
    memory.store<float>(view_root, 26880, x);
    memory.store<float>(view_root, 26884, y);
  }

  void parent(const TransformRecord& child, const TransformRecord& parent) {
    memory.store<std::uint8_t>(child.entity, EntityLayout::parent_flags, 4);
    memory.store<std::uint32_t>(child.entity, EntityLayout::parent, parent.entity);
  }

  void assert_links(std::uint32_t node, std::uint32_t next_node,
                    std::uint32_t previous_node) {
    assert(memory.load<std::uint32_t>(node, ReferenceLayout::next) == next_node);
    assert(memory.load<std::uint32_t>(node, ReferenceLayout::previous) ==
           previous_node);
  }
};

void assert_near(double actual, double expected) {
  assert(std::abs(actual - expected) < 1e-11);
}

void read_only_local_and_selection() {
  Fixture fixture;
  const auto record = fixture.transform(4.0, 8.0);
  fixture.selected(record.entity, 1.25f, -2.5f);
  const auto before = fixture.bytes;
  const auto selected = fixture.binding().sample_local_position(record.transform);
  assert((selected == world::TransformPoint{5.25, 5.5}));
  assert(fixture.bytes == before);
  assert(fixture.clock.calls == 0);

  fixture.memory.store<std::uint32_t>(
      fixture.world_address, WorldLayout::selected_count, 0);
  const auto plain = fixture.binding().sample_local_position(record.transform);
  assert((plain == world::TransformPoint{4.0, 8.0}));
}

void map_rebinding_and_reference_rings() {
  Fixture fixture;
  const auto first = fixture.transform(2.0, 7.0, 0.5);
  const auto second = fixture.transform(3.0, 9.0);
  const auto map_a = fixture.map(17);
  const auto map_b = fixture.map(33);
  fixture.initialize_table();
  fixture.insert_map(map_a);
  fixture.insert_map(map_b);
  fixture.scalar(first.transform + TransformLayout::x, 2.0, 10.0, 0x5a);
  fixture.scalar(first.transform + TransformLayout::y, 7.0, 13.0);
  fixture.scalar(first.transform + TransformLayout::angle, 0.5, 1.5);
  fixture.memory.store<double>(first.transform, TransformLayout::pending_x, 20.0);
  fixture.memory.store<std::uint8_t>(first.transform,
                                    TransformLayout::pending_x + 8, 0x7f);

  fixture.active_map(map_a.address);
  const auto local = fixture.binding().sample_local_position(first.transform);
  assert((local == world::TransformPoint{20.0, 13.0}));
  assert(fixture.clock.calls == 3);
  assert(fixture.memory.load<double>(first.transform, TransformLayout::x) == 20.0);
  assert(fixture.memory.load<double>(first.transform, TransformLayout::y) == 13.0);
  assert(fixture.memory.load<double>(first.transform, TransformLayout::angle) ==
         1.5);
  assert(fixture.memory.load<std::uint8_t>(
             first.transform, TransformLayout::x + 24) == 0x5a);
  assert(fixture.memory.load<std::uint8_t>(
             first.transform, TransformLayout::pending_x + 8) == 0);

  const auto first_node = first.transform + TransformLayout::map_reference;
  const auto second_node = second.transform + TransformLayout::map_reference;
  assert(fixture.memory.load<std::uint32_t>(first_node) == map_a.entity);
  fixture.assert_links(map_a.head(), first_node, first_node);
  fixture.assert_links(first_node, map_a.head(), map_a.head());

  fixture.binding().sample_local_position(second.transform);
  fixture.assert_links(map_a.head(), first_node, second_node);
  fixture.assert_links(first_node, second_node, map_a.head());
  fixture.assert_links(second_node, map_a.head(), first_node);

  fixture.active_map(map_b.address);
  fixture.binding().sample_local_position(first.transform);
  assert(fixture.memory.load<std::uint32_t>(first_node) == map_b.entity);
  fixture.assert_links(map_a.head(), second_node, second_node);
  fixture.assert_links(second_node, map_a.head(), map_a.head());
  fixture.assert_links(map_b.head(), first_node, first_node);
  fixture.assert_links(first_node, map_b.head(), map_b.head());

  fixture.active_map(0);
  fixture.binding().sample_local_position(first.transform);
  fixture.binding().sample_local_position(second.transform);
  assert(fixture.memory.load<std::uint32_t>(first_node) == 0);
  assert(fixture.memory.load<std::uint32_t>(second_node) == 0);
  fixture.assert_links(first_node, first_node, first_node);
  fixture.assert_links(second_node, second_node, second_node);
  fixture.assert_links(map_a.head(), map_a.head(), map_a.head());
  fixture.assert_links(map_b.head(), map_b.head(), map_b.head());
}

void map_hash_lookup(bool second_probe) {
  Fixture fixture;
  const auto record = fixture.transform(1.0, 4.0);
  std::uint32_t handle = 1;
  while (((table_hash(handle) >> 7) & Fixture::table_mask) < 29) ++handle;
  const auto map = fixture.map(handle);
  const auto hash = table_hash(handle);
  const auto group = static_cast<std::uint32_t>(hash >> 7) & Fixture::table_mask;
  fixture.initialize_table();
  if (second_probe) {
    fixture.table_entry(group + 8, map.handle, map.address);
  } else {
    std::uint32_t collision = handle + 1;
    while ((table_hash(collision) & 4095u) != (hash & 4095u)) ++collision;
    fixture.table_entry(group, collision, 0);
    fixture.table_entry(group + 3, map.handle, map.address);
  }
  fixture.memory.store<std::uint32_t>(
      record.transform, TransformLayout::map_reference, map.entity);
  fixture.scalar(record.transform + TransformLayout::x, 1.0, 13.0, 0x7f);
  fixture.memory.store<double>(record.transform, TransformLayout::pending_x, 99.0);
  fixture.memory.store<std::uint8_t>(record.transform,
                                    TransformLayout::pending_x + 8, 1);
  fixture.active_map(map.address);
  const auto before = fixture.bytes;
  const auto local = fixture.binding().sample_local_position(record.transform);
  assert((local == world::TransformPoint{7.0, 4.0}));
  assert(fixture.bytes == before);
  assert(fixture.clock.calls == 1);
}

void world_update_and_cache() {
  Fixture fixture;
  const auto record = fixture.transform(2.0, 3.0, 0.75);
  const auto initial = fixture.binding().resolve_world(record.transform);
  assert((initial.position == world::TransformPoint{2.0, 3.0}));
  assert(initial.angle == 0.75);
  assert(fixture.memory.load<std::uint8_t>(
             record.transform, TransformLayout::resolved) == 1);

  fixture.memory.store<double>(record.transform, TransformLayout::x + 8, 11.0);
  const auto cached = fixture.binding().resolve_world(record.transform);
  assert(cached.position == initial.position);
  const auto updated = fixture.binding().update_world(record.transform);
  assert((updated.position == world::TransformPoint{11.0, 3.0}));
  assert(fixture.memory.load<double>(
             record.transform, TransformLayout::world_x) == 11.0);
  assert(fixture.clock.calls == 0);
}

void recursive_parent_and_independent_angle() {
  Fixture fixture;
  constexpr double parent_angle = 0x1.921fb54442d18p+0;
  const auto parent = fixture.transform(10.0, 20.0, parent_angle);
  const auto child = fixture.transform(2.0, 3.0, 0.25);
  fixture.parent(child, parent);
  const double sampled_angle = static_cast<double>(static_cast<float>(parent_angle));
  const auto first = fixture.binding().update_world(child.transform);
  assert_near(first.position.x,
              10.0 + 2.0 * std::cos(sampled_angle) -
                  3.0 * std::sin(sampled_angle));
  assert_near(first.position.y,
              20.0 + 2.0 * std::sin(sampled_angle) +
                  3.0 * std::cos(sampled_angle));
  assert(first.angle == sampled_angle + 0.25);
  assert(fixture.memory.load<std::uint8_t>(
             parent.transform, TransformLayout::resolved) == 1);

  fixture.memory.store<double>(parent.transform, TransformLayout::x + 8, 1000.0);
  fixture.memory.store<std::uint32_t>(
      child.transform, TransformLayout::independent_angle, 1);
  const auto independent = fixture.binding().update_world(child.transform);
  assert(independent.position == first.position);
  assert(independent.angle == 0.25);

  fixture.memory.store<std::uint8_t>(
      parent.transform, TransformLayout::resolved, 0);
  const auto refreshed = fixture.binding().update_world(child.transform);
  assert_near(refreshed.position.x, first.position.x + 990.0);
  assert_near(refreshed.position.y, first.position.y);
  assert(refreshed.angle == 0.25);

  fixture.scalar(child.transform + TransformLayout::angle, -0.0, -0.0);
  const auto negative_zero = fixture.binding().update_world(child.transform);
  assert(negative_zero.angle == 0.0);
  assert(std::signbit(negative_zero.angle));
}

void cyclic_parent_uses_marked_cache() {
  Fixture fixture;
  const auto record = fixture.transform(2.0, 3.0, 0.5);
  fixture.parent(record, record);
  fixture.memory.store<double>(record.transform, TransformLayout::world_x, 10.0);
  fixture.memory.store<double>(record.transform, TransformLayout::world_y, 20.0);
  const auto updated = fixture.binding().update_world(record.transform);
  assert((updated.position == world::TransformPoint{12.0, 23.0}));
  assert(updated.angle == 0.5);
}

}  // namespace

int main() {
  read_only_local_and_selection();
  map_rebinding_and_reference_rings();
  map_hash_lookup(false);
  map_hash_lookup(true);
  world_update_and_cache();
  recursive_parent_and_independent_angle();
  cyclic_parent_uses_marked_cache();
}
