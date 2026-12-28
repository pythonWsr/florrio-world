#include "host/player_frame_abi.hpp"

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace {

using florr::client::core::LinearMemory;
using florr::client::host::PlayerByteDraw;
using florr::client::host::PlayerByteDrawSink;
using florr::client::host::visit_player_byte_frame;

struct Draws {
  std::array<PlayerByteDraw, 16> requests{};
  std::size_t size{};

  static void draw(void* context, PlayerByteDraw request) noexcept {
    auto& result = *static_cast<Draws*>(context);
    assert(result.size < result.requests.size());
    result.requests[result.size++] = request;
  }

  PlayerByteDrawSink sink() noexcept { return {this, draw}; }
};

struct Fixture {
  static constexpr std::uint32_t descriptor = 64;
  static constexpr std::uint32_t session = 128;
  static constexpr std::uint32_t world = 256;
  static constexpr std::uint32_t maps = 30000;
  static constexpr std::uint32_t map = 30100;
  static constexpr std::uint32_t map_entity = 30200;
  static constexpr std::uint32_t collections = 30400;
  static constexpr std::uint32_t collection = 31000;
  static constexpr std::uint32_t groups = 36000;
  static constexpr std::uint32_t group = 36100;
  static constexpr std::uint32_t root_holder = 36400;
  static constexpr std::uint32_t table = 37000;
  static constexpr std::uint32_t chunk = 40000;
  static constexpr std::uint32_t selections = 45000;
  static constexpr std::uint32_t selection = 45100;
  static constexpr std::uint32_t selected_values = 45200;
  static constexpr std::uint32_t pooled = 46000;
  static constexpr std::uint32_t pooled_component = 46200;
  static constexpr std::uint32_t pooled_owner = 46400;
  static constexpr std::uint32_t primary = 47000;
  static constexpr std::uint32_t primary_component = 47200;
  static constexpr std::uint32_t secondary = 48000;
  static constexpr std::uint32_t secondary_component = 48200;
  static constexpr std::uint32_t grouped_component = 49000;
  static constexpr std::uint32_t grouped_owner = 49200;
  static constexpr std::uint32_t grouped_handle = 32771;
  static constexpr std::uint32_t grouped = chunk + 3 * 408;
  static constexpr std::uint32_t stale_handle = 65540;
  static constexpr std::uint32_t stale = chunk + 4 * 408;

  std::vector<std::byte> bytes = std::vector<std::byte>(65536);
  LinearMemory memory{bytes};

  Fixture() {
    memory.store<std::uint32_t>(descriptor, 8, session);
    memory.store<std::uint32_t>(session, 0, world);
    memory.store<std::uint32_t>(world, 520, 1);
    memory.store<std::uint32_t>(world, 528, maps);
    memory.store<std::uint32_t>(maps, 0, map);
    memory.store<std::uint32_t>(map, 0, map_entity);
    memory.store<std::uint32_t>(map_entity, 28, 901);
    memory.store<std::uint32_t>(world, 25040, 901);
    memory.store<std::uint8_t>(world, 25044, 1);

    memory.store<std::uint32_t>(world, 1028, 1);
    memory.store<std::uint32_t>(world, 1036, collections);
    memory.store<std::uint32_t>(collections, 0, collection);
    memory.store<std::uint8_t>(collection, 2444, 1);
    memory.store<std::uint32_t>(collection, 3568, pooled);
    memory.store<std::uint8_t>(collection, 2445, 1);
    memory.store<std::uint32_t>(collection, 3580, primary);
    memory.store<std::uint8_t>(collection, 2446, 1);
    memory.store<std::uint32_t>(collection, 3592, secondary);
    memory.store<std::uint8_t>(collection, 2447, 0);
    memory.store<std::uint32_t>(collection, 3604, pooled);
    entity(pooled, pooled_component, pooled_owner, 101, 7);
    entity(primary, primary_component, primary, 103, 9);
    entity(secondary, secondary_component, secondary, 104, 10);

    memory.store<std::uint32_t>(world, 1096, 1);
    memory.store<std::uint32_t>(world, 1104, groups);
    memory.store<std::uint32_t>(groups, 0, group);
    memory.store<std::uint32_t>(group, 0, root_holder);
    memory.store<std::uint32_t>(root_holder, 0, table);
    memory.store<std::uint32_t>(table, 1504, chunk);
    memory.store<std::uint8_t>(group, 204, 1);
    memory.store<std::uint32_t>(group, 12, grouped_handle);
    memory.store<std::uint8_t>(group, 205, 1);
    memory.store<std::uint32_t>(group, 16, stale_handle);
    memory.store<std::uint8_t>(group, 206, 1);
    memory.store<std::uint32_t>(group, 20, 7);
    memory.store<std::uint8_t>(group, 207, 0);
    memory.store<std::uint32_t>(group, 24, grouped_handle);
    memory.store<std::uint32_t>(grouped, 28, grouped_handle);
    memory.store<std::uint32_t>(stale, 28, 32772);
    entity(grouped, grouped_component, grouped_owner, 102, 8);

    memory.store<std::uint32_t>(world, 576, 1);
    memory.store<std::uint32_t>(world, 584, selections);
    memory.store<std::uint32_t>(selections, 0, selection);
    memory.store<std::uint32_t>(selection, 12, primary);
    memory.store<std::uint32_t>(selection, 80, 1);
    memory.store<std::uint32_t>(selection, 88, selected_values);
    memory.store<std::uint32_t>(selected_values, 0, secondary);
  }

  void entity(std::uint32_t entity_address, std::uint32_t component,
              std::uint32_t owner, std::uint32_t transform,
              std::uint8_t value) {
    memory.store<std::uint32_t>(entity_address, 68, component);
    memory.store<std::uint32_t>(component, 0, owner);
    memory.store<std::uint8_t>(component, 16, value);
    memory.store<std::uint32_t>(owner, 84, transform);
  }

  Draws collect() {
    Draws draws;
    visit_player_byte_frame(memory, descriptor, draws.sink());
    return draws;
  }
};

void order_and_selection() {
  Fixture fixture;
  const auto before = fixture.bytes;
  const auto draws = fixture.collect();
  assert(draws.size == 4);
  assert(draws.requests[0] == (PlayerByteDraw{101, 7}));
  assert(draws.requests[1] == (PlayerByteDraw{102, 8}));
  assert(draws.requests[2] == (PlayerByteDraw{103, 9}));
  assert(draws.requests[3] == (PlayerByteDraw{104, 10}));
  assert(fixture.bytes == before);
}

void readiness_gates() {
  for (const auto [address, offset] :
       std::array{std::array<std::uint32_t, 2>{Fixture::descriptor, 8},
                  std::array<std::uint32_t, 2>{Fixture::session, 0},
                  std::array<std::uint32_t, 2>{Fixture::world, 520},
                  std::array<std::uint32_t, 2>{Fixture::world, 528},
                  std::array<std::uint32_t, 2>{Fixture::maps, 0},
                  std::array<std::uint32_t, 2>{Fixture::map, 0}}) {
    Fixture fixture;
    fixture.memory.store<std::uint32_t>(address, offset, 0);
    assert(fixture.collect().size == 0);
  }
  Fixture fixture;
  fixture.memory.store<std::uint8_t>(Fixture::world, 25044, 0);
  assert(fixture.collect().size == 0);
  fixture.memory.store<std::uint8_t>(Fixture::world, 25044, 1);
  fixture.memory.store<std::uint32_t>(Fixture::world, 25040, 902);
  assert(fixture.collect().size == 0);
}

void absent_selection_and_collections() {
  Fixture fixture;
  fixture.memory.store<std::uint32_t>(Fixture::world, 576, 0);
  auto draws = fixture.collect();
  assert(draws.size == 4);
  assert(draws.requests[0] == (PlayerByteDraw{101, 7}));
  assert(draws.requests[1] == (PlayerByteDraw{103, 9}));
  assert(draws.requests[2] == (PlayerByteDraw{104, 10}));
  assert(draws.requests[3] == (PlayerByteDraw{102, 8}));
  fixture.memory.store<std::uint32_t>(Fixture::world, 1028, 0);
  fixture.memory.store<std::uint32_t>(Fixture::world, 1096, 0);
  assert(fixture.collect().size == 0);
}

void owner_based_exclusion() {
  Fixture fixture;
  fixture.memory.store<std::uint32_t>(
      Fixture::pooled_component, 0, Fixture::primary);
  const auto draws = fixture.collect();
  assert(draws.size == 3);
  assert(draws.requests[0] == (PlayerByteDraw{102, 8}));
  assert(draws.requests[1] == (PlayerByteDraw{103, 9}));
  assert(draws.requests[2] == (PlayerByteDraw{104, 10}));
}

}  // namespace

namespace florr::client::render {

void render_player_byte(std::uint32_t, std::uint32_t, std::uint32_t,
                        std::uint32_t) noexcept {
  assert(false);
}

}  // namespace florr::client::render

int main() {
  order_and_selection();
  readiness_gates();
  absent_selection_and_collections();
  owner_based_exclusion();
}
