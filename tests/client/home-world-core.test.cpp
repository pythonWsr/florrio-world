#include "net/home_world.hpp"
#include "net/packet_writer.hpp"

#include <array>
#include <bit>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace {

using namespace florr::client::net;
using Bytes = std::vector<std::uint8_t>;

std::span<const std::byte> bytes(const Bytes& packet) {
  return std::as_bytes(std::span(packet));
}

// Controlled wire fixtures are checked by unchanged original Wasm, independently
// of the server's writers and the candidate parser's expected state.
class FixtureWriter {
 public:
  FixtureWriter() = default;
  FixtureWriter(const FixtureWriter&) = delete;
  FixtureWriter& operator=(const FixtureWriter&) = delete;

  FixtureWriter& byte(std::uint8_t value) {
    assert(writer_.write_byte(value));
    return *this;
  }
  FixtureWriter& varuint(std::uint32_t value) {
    assert(writer_.write_varuint32(value));
    return *this;
  }
  FixtureWriter& append(const Bytes& value) {
    assert(writer_.write_bytes(bytes(value)));
    return *this;
  }
  FixtureWriter& fixed_u32(std::uint32_t value) {
    for (unsigned shift = 0; shift < 32; shift += 8) {
      byte(static_cast<std::uint8_t>(value >> shift));
    }
    return *this;
  }
  FixtureWriter& handle(std::uint32_t value) {
    return fixed_u32(std::rotr(value, 15));
  }
  FixtureWriter& float32(float value) {
    return fixed_u32(std::bit_cast<std::uint32_t>(value));
  }
  FixtureWriter& float64(double value) {
    const auto encoded = std::bit_cast<std::uint64_t>(value);
    fixed_u32(static_cast<std::uint32_t>(encoded));
    return fixed_u32(static_cast<std::uint32_t>(encoded >> 32));
  }
  FixtureWriter& descriptor(TypeRarity value) {
    assert(writer_.write_type_rarity(value));
    return *this;
  }
  Bytes finish() const {
    const auto result = writer_.bytes();
    Bytes output;
    output.reserve(result.size());
    for (const auto value : result) {
      output.push_back(std::to_integer<std::uint8_t>(value));
    }
    return output;
  }

 private:
  std::array<std::byte, 4096> storage_{};
  PacketWriter writer_{storage_};
};

Bytes snapshot(std::span<const Bytes> records, std::uint32_t tick,
               std::span<const std::uint32_t> deleted = {},
               std::uint32_t acknowledgment = 0,
               std::span<const Bytes> commands = {}) {
  FixtureWriter block;
  block.varuint(static_cast<std::uint32_t>(deleted.size())).byte(0);
  for (const auto identity : deleted) block.handle(identity);
  block.byte(0);
  for (const auto& record : records) block.append(record);
  const auto entity_block = block.handle(0).finish();
  FixtureWriter frame;
  frame.byte(1).varuint(7).varuint(tick).varuint(acknowledgment)
      .varuint(static_cast<std::uint32_t>(entity_block.size()))
      .append(entity_block).byte(0).byte(0);
  for (const auto& command : commands) frame.varuint(tick + 1).append(command);
  return frame.varuint(0).byte(0).byte(0).varuint(0).finish();
}

Bytes view(std::uint32_t handle, std::uint8_t flags) {
  return FixtureWriter{}.handle(handle).byte(203).varuint(1)
      .varuint(52 ^ 1).byte(flags).varuint(1).finish();
}

Bytes clock_record(std::uint32_t identity, double monotonic, double unix_time) {
  return FixtureWriter{}.handle(identity).byte(203).varuint(1)
      .varuint(92 ^ 1).float64(unix_time).varuint((94 - 92) ^ 1)
      .float64(monotonic).varuint(1).finish();
}

using ShopOffers = std::array<HomeWorldShopOffer, 10>;

Bytes shop_record(std::uint32_t identity, const ShopOffers& offers,
                  double next_rotation) {
  FixtureWriter record;
  record.handle(identity).byte(203).varuint(1).varuint(36 ^ 1);
  for (const auto& offer : offers) {
    record.descriptor(offer.descriptor).varuint(offer.discount);
  }
  return record.varuint((37 - 36) ^ 1).float64(next_rotation)
      .varuint(1).finish();
}

Bytes unhex(std::string_view text);

Bytes ordinary_home_snapshot() {
  // Retained original-consumed fixture: home-world-20261229/report.json.
  return unhex(
      "01070a049801000000010002004a050201000000cc410080f6420060e4c300000000"
      "d20401000200cb0129012a0101000200cb015d0000008074d2da4103000000400c242e"
      "410101001a00cb012e0000484102000029c20101001a00cb012d00000000060000c03f"
      "00040101000200cb01250204000305010406020507030604000705010806020907030a"
      "04000b0501000000100478d2da410100000000000000000000");
}

void original_verified_home_snapshot() {
  HomeWorld world;
  world.reset(7);
  const auto packet = ordinary_home_snapshot();
  const auto result = world.apply_snapshot(bytes(packet));
  assert(result.complete() && result.applied_entity_block);
  assert(result.cursor == packet.size() && result.bit_cursor == 0);
  assert(result.tick == 10 && result.acknowledgment == 4);
  assert(world.tick() == 10 && world.maximum_tick() == 10);
  assert(world.entity_count() == 2);
  assert(world.first_view_handle() == 32781);
  assert(world.first_view() && world.first_view()->flags == 4);
  assert(world.first_view()->camera_x == 12.5f);
  assert(world.first_view()->camera_y == -42.25f);
  assert(world.first_view()->zoom == 1.5f);
  const auto* region = world.resolve(32769);
  assert(region && region->arriving && region->radius && region->transform);
  assert(region->radius->flags == 0 && region->radius->value == 25.5f);
  assert(region->transform->position.x == 123.25f);
  assert(region->transform->position.y == -456.75f);
  assert(region->transform->map_handle == 0);
  assert(region->transform->position.angle == 1234 * 0x1.922147658a371p-14);
  assert(region->region && region->region->resource_kind == 1);
  assert(region->region->seed == 42);
  const auto* time = world.time();
  const auto* shop = world.shop();
  assert(time && time->unix_seconds == 1800000000);
  assert(time->monotonic_milliseconds == 987654.125);
  assert(shop && shop->next_rotation == 1800003600.25);
  for (std::size_t index = 0; index < shop->offers.size(); ++index) {
    const auto& actual = shop->offers[index];
    assert(actual.descriptor.type == index + 2);
    assert(actual.descriptor.rarity == index % 4 + 4);
    assert(actual.discount == index % 4);
  }
}

void dense_lifetime_and_tick_order() {
  HomeWorld world;
  world.reset(7);
  auto apply = [&](const std::vector<Bytes>& records, std::uint32_t tick,
                   const std::vector<std::uint32_t>& deleted = {},
                   std::uint32_t acknowledgment = 0) {
    const auto packet = snapshot(records, tick, deleted, acknowledgment);
    const auto result = world.apply_snapshot(bytes(packet));
    assert(result.complete());
    for (std::size_t index = 0; index < world.view_handles().size(); ++index) {
      assert(world.resolve(world.view_handles()[index])->view_pool_index == index);
    }
    return result;
  };
  apply({view(32774, 6), view(32770, 2), view(32775, 7)}, 10);
  assert((std::vector(world.view_handles().begin(), world.view_handles().end()) ==
          std::vector<std::uint32_t>{32774, 32770, 32775}));
  apply({view(32770, 22)}, 11);
  apply({}, 12, {32770});
  assert((std::vector(world.view_handles().begin(), world.view_handles().end()) ==
          std::vector<std::uint32_t>{32774, 32775}));
  apply({}, 13, {65542});
  apply({view(65542, 66)}, 14);
  assert(world.resolve(32774)->view->flags == 66);
  assert(!world.resolve(65542));
  apply({}, 15, {32774});
  assert(world.first_view_handle() == 32775);
  apply({view(65542, 9)}, 16);
  assert(world.resolve(65542) && world.view_handles().back() == 65542);
  const auto old = apply({view(32775, 99)}, 15, {65542}, 23);
  assert(!old.applied_entity_block && world.first_view()->flags == 7);
  assert(world.resolve(65542)->view->flags == 9);
  assert(world.tick() == 15 && world.maximum_tick() == 16);
  assert(world.acknowledgment() == 23);
  const auto equal = apply({view(32775, 88)}, 16, {}, 3);
  assert(!equal.applied_entity_block && world.first_view()->flags == 7);
  assert(world.acknowledgment() == 3);

  auto wrong_epoch = snapshot(std::array{view(32775, 33)}, 17);
  wrong_epoch[1] = 8;
  const auto mismatch = world.apply_snapshot(bytes(wrong_epoch));
  assert(mismatch.status == HomeWorldSnapshotStatus::epoch_mismatch);
  assert(world.first_view()->flags == 7 && world.maximum_tick() == 16);
  world.reset(8);
  assert(world.epoch() == 8 && !world.first_view() && !world.time() &&
         !world.shop());
  assert(world.entity_count() == 0 && world.maximum_tick() == 0);
  assert(world.apply_snapshot(bytes(wrong_epoch)).complete());
  assert(world.first_view()->flags == 33);
}

void shop_time_lifetimes(bool emit = false) {
  HomeWorld world;
  world.reset(7);
  ShopOffers offers;
  offers.fill({{7, 5}, 2});
  bool first = true;
  if (emit) std::cout << '[';
  const auto apply = [&](std::string_view name, std::vector<Bytes> records,
                         std::uint32_t tick,
                         std::vector<std::uint32_t> deleted = {}) {
    const auto packet = snapshot(records, tick, deleted);
    assert(world.apply_snapshot(bytes(packet)).complete());
    if (!emit) return;
    if (!first) std::cout << ',';
    first = false;
    std::cout << "{\"name\":\"" << name << "\",\"packetHex\":\""
              << std::hex << std::setfill('0');
    for (const auto value : packet) {
      std::cout << std::setw(2) << static_cast<unsigned>(value);
    }
    std::cout << std::dec << std::setprecision(17)
              << "\",\"projection\":{\"shopPresent\":"
              << (world.shop() ? "true" : "false")
              << ",\"timePresent\":" << (world.time() ? "true" : "false")
              << ",\"shop\":";
    if (const auto* shop = world.shop()) {
      std::cout << "{\"nextRotation\":" << shop->next_rotation
                << ",\"offers\":[";
      for (std::size_t index = 0; index < shop->offers.size(); ++index) {
        if (index) std::cout << ',';
        const auto& offer = shop->offers[index];
        std::cout << '[' << static_cast<unsigned>(offer.descriptor.type) << ','
                  << static_cast<unsigned>(offer.descriptor.rarity) << ','
                  << static_cast<unsigned>(offer.discount) << ']';
      }
      std::cout << "]}";
    } else {
      std::cout << "null";
    }
    std::cout << ",\"time\":";
    if (const auto* time = world.time()) {
      std::cout << "{\"unixSeconds\":" << time->unix_seconds
                << ",\"monotonicMilliseconds\":"
                << time->monotonic_milliseconds << '}';
    } else {
      std::cout << "null";
    }
    std::cout << "}}";
  };
  const auto ensured = [](std::uint32_t handle, std::uint32_t component) {
    return FixtureWriter{}.handle(handle).byte(203)
        .varuint(component ^ 1).varuint(1).varuint(1).finish();
  };
  apply("independent-time-and-shop-owners",
        {clock_record(32769, 987654.125, 1800000000),
         shop_record(32770, offers, 1800003600.25)}, 1);
  assert(world.resolve(32769)->has_time && !world.resolve(32769)->has_shop);
  assert(world.resolve(32770)->has_shop && !world.resolve(32770)->has_time);
  assert(world.time()->unix_seconds == 1800000000);
  assert(world.shop()->next_rotation == 1800003600.25);
  apply("delete-shop-preserves-time", {}, 2, {32770});
  assert(!world.shop() && world.time()->unix_seconds == 1800000000);
  apply("recreate-shop-resets-only-shop", {ensured(32770, 9)}, 3);
  assert(world.shop()->next_rotation == 0);
  assert(world.time()->unix_seconds == 1800000000);
  for (const auto& offer : world.shop()->offers) {
    assert(offer.descriptor.type == 0 && offer.descriptor.rarity == 0 &&
           offer.discount == 0);
  }
  apply("update-recreated-shop",
        {shop_record(32770, offers, 1800007200.5)}, 4);
  assert(world.shop()->next_rotation == 1800007200.5);
  apply("delete-time-preserves-shop", {}, 5, {32769});
  assert(!world.time() && world.shop()->next_rotation == 1800007200.5);
  apply("recreate-time-resets-only-time", {ensured(32769, 25)}, 6);
  assert(world.time()->unix_seconds == 0 &&
         world.time()->monotonic_milliseconds == 0);
  assert(world.shop()->next_rotation == 1800007200.5);
  if (emit) std::cout << "]\n";
}

void singleton_owner_boundaries() {
  HomeWorld world;
  world.reset(7);
  ShopOffers offers;
  offers.fill({{7, 5}, 2});
  const auto initial = snapshot(
      std::array{clock_record(32769, 987654.125, 1800000000),
                 shop_record(32770, offers, 1800003600.25)}, 1);
  assert(world.apply_snapshot(bytes(initial)).complete());
  for (const auto field : {37u, 92u}) {
    FixtureWriter record;
    record.handle(32771).byte(203).varuint(1)
        .varuint(field ^ 1).byte(0xa5);
    const auto packet = snapshot(std::array{record.finish()}, field);
    const auto result = world.apply_snapshot(bytes(packet));
    assert(result.status ==
           HomeWorldSnapshotStatus::unsupported_component_owner);
    assert(result.entity == 32771 && result.field == field);
    assert(result.component == (field == 37 ? 9u : 25u));
    assert(packet[result.cursor] == 0xa5);
    assert(!world.resolve(32771)->has_shop && !world.resolve(32771)->has_time);
    assert(world.time()->unix_seconds == 1800000000);
    assert(world.shop()->next_rotation == 1800003600.25);
  }
}

void mask_skip_and_arriving_are_independent() {
  HomeWorld world;
  world.reset(7);
  FixtureWriter masked;
  masked.handle(32775).byte(203 ^ 16 ^ 128).fixed_u32(0xc0001000)
      .varuint(52 ^ 1).byte(4).varuint(1);
  const auto first = snapshot(std::array{masked.finish()}, 1);
  assert(world.apply_snapshot(bytes(first)).complete());
  assert(world.first_view()->flags == 4 && world.resolve(32775)->arriving);
  FixtureWriter skipped;
  skipped.handle(32775).byte(203 ^ 64).varuint(52 ^ 1).byte(6).varuint(1);
  const auto second = snapshot(std::array{skipped.finish()}, 2);
  assert(world.apply_snapshot(bytes(second)).complete());
  assert(world.first_view()->flags == 6 && world.resolve(32775)->arriving);

  FixtureWriter installed_by_field;
  installed_by_field.handle(32776).byte(203 ^ 64).varuint(52 ^ 1).byte(7).varuint(1);
  const auto third = snapshot(std::array{installed_by_field.finish()}, 3);
  assert(world.apply_snapshot(bytes(third)).complete());
  assert(world.view_handles().size() == 2);
  assert(world.resolve(32776)->view->flags == 7);
}

void unsupported_boundaries_preserve_prior_mutations() {
  HomeWorld world;
  world.reset(7);
  FixtureWriter unknown;
  unknown.handle(32775).byte(203).varuint(1)
      .varuint(52 ^ 1).byte(4).varuint(0).byte(0xa5).varuint(1);
  const auto packet = snapshot(std::array{unknown.finish()}, 1);
  const auto result = world.apply_snapshot(bytes(packet));
  assert(result.status == HomeWorldSnapshotStatus::unknown_field);
  assert(result.entity == 32775 && result.field == 53);
  assert(result.applied_entity_block && packet[result.cursor] == 0xa5);
  assert(world.first_view() && world.first_view()->flags == 4);

  FixtureWriter full_shop;
  full_shop.handle(32776).byte(203 ^ 1).varuint(9 ^ 1).varuint(1).byte(0xa5);
  const auto full = snapshot(std::array{full_shop.finish()}, 2);
  const auto unsupported = world.apply_snapshot(bytes(full));
  assert(unsupported.status ==
         HomeWorldSnapshotStatus::unsupported_full_component);
  assert(unsupported.component == 9 && full[unsupported.cursor] == 0xa5);
  assert(world.resolve(32776)->has_shop && world.shop());
  assert(world.first_view()->flags == 4);

  FixtureWriter full_time;
  full_time.handle(32778).byte(203 ^ 1).varuint(25 ^ 1).varuint(1).byte(0xa5);
  const auto time_packet = snapshot(std::array{full_time.finish()}, 3);
  const auto time_result = world.apply_snapshot(bytes(time_packet));
  assert(time_result.status ==
         HomeWorldSnapshotStatus::unsupported_full_component);
  assert(time_result.component == 25 && time_packet[time_result.cursor] == 0xa5);
  assert(world.resolve(32778)->has_time && world.time());

  FixtureWriter unknown_component;
  unknown_component.handle(32777).byte(203 ^ 1)
      .varuint(4 ^ 1).varuint((5 - 4) ^ 1).byte(0xa5);
  const auto component_packet = snapshot(std::array{unknown_component.finish()}, 4);
  const auto component_result = world.apply_snapshot(bytes(component_packet));
  assert(component_result.status == HomeWorldSnapshotStatus::unknown_component);
  assert(component_result.component == 5);
  assert(component_packet[component_result.cursor] == 0xa5);
  assert(world.resolve(32777)->radius);

  const std::array command{Bytes{0xa5, 0x5a}};
  const auto with_command =
      snapshot(std::array{view(32775, 6)}, 5, {}, 0, command);
  const auto command_result = world.apply_snapshot(bytes(with_command));
  assert(command_result.status == HomeWorldSnapshotStatus::unsupported_command);
  assert(command_result.command_tick == 6);
  assert(with_command[command_result.cursor] == 0xa5);
  assert(world.first_view()->flags == 6);
}

void full_walks_existing_components_and_bounds_failures() {
  HomeWorld world;
  world.reset(7);
  const auto radius = FixtureWriter{}.handle(32769).byte(203).varuint(1)
      .varuint(20 ^ 1).float32(5).varuint(1).finish();
  const auto initial = snapshot(std::array{radius}, 1);
  assert(world.apply_snapshot(bytes(initial)).complete());
  FixtureWriter full;
  full.handle(32769).byte(203 ^ 1 ^ 64).byte(7).float32(25);
  const auto full_packet = snapshot(std::array{full.finish()}, 2);
  assert(world.apply_snapshot(bytes(full_packet)).complete());
  assert(world.resolve(32769)->radius->flags == 7);
  assert(world.resolve(32769)->radius->value == 25);

  for (std::size_t size = 0; size < full_packet.size(); ++size) {
    HomeWorld bounded;
    bounded.reset(7);
    assert(bounded.apply_snapshot(bytes(initial)).complete());
    const auto result =
        bounded.apply_snapshot(std::as_bytes(std::span(full_packet).first(size)));
    assert(!result.complete() && result.cursor <= size);
  }
  auto trailing = full_packet;
  trailing.push_back(0);
  assert(world.apply_snapshot(bytes(trailing)).status ==
         HomeWorldSnapshotStatus::malformed);
  const Bytes other{2};
  assert(world.apply_snapshot(bytes(other)).status ==
         HomeWorldSnapshotStatus::unexpected_message);

  FixtureWriter unknown_header;
  unknown_header.handle(32770).byte(203 ^ 2).byte(0xa5);
  const auto unsupported = snapshot(std::array{unknown_header.finish()}, 3);
  const auto result = world.apply_snapshot(bytes(unsupported));
  assert(result.status == HomeWorldSnapshotStatus::unknown_header);
  assert(unsupported[result.cursor] == 0xa5);
}

void pending_reference_lifetime() {
  HomeWorld world;
  world.reset(7);
  std::uint32_t tick{};
  const auto apply = [&](std::vector<Bytes> records,
                         std::vector<std::uint32_t> deleted = {}) {
    const auto packet = snapshot(records, ++tick, deleted);
    assert(world.apply_snapshot(bytes(packet)).complete());
  };
  const auto empty = [](std::uint32_t identity) {
    return FixtureWriter{}.handle(identity).byte(203).varuint(1)
        .varuint(1).finish();
  };
  const auto follow = [](std::uint32_t owner, std::uint32_t target) {
    return FixtureWriter{}.handle(owner).byte(203).varuint(1)
        .varuint(44 ^ 1).handle(target).varuint(1).finish();
  };
  const auto references = FixtureWriter{}.handle(32769).byte(203).varuint(1)
      .varuint(48 ^ 1).varuint(3)
      .varuint(1 ^ 1).handle(32770)
      .varuint(1 ^ 1).handle(32770).varuint(1).varuint(1).finish();
  apply({follow(32769, 32770), references});
  assert(world.first_view()->follow_handle == 0);
  assert((world.first_view()->referenced_entities ==
          std::vector<std::uint32_t>{0, 0, 0}));
  apply({empty(32770)});
  assert(world.first_view()->follow_handle == 32770);
  assert((world.first_view()->referenced_entities ==
          std::vector<std::uint32_t>{32770, 32770, 0}));
  apply({}, {65538});
  assert(world.first_view()->follow_handle == 32770);
  apply({}, {32770});
  assert(world.first_view()->follow_handle == 0);
  apply({empty(65538)});
  assert(world.first_view()->follow_handle == 0);
  apply({}, {65538});
  apply({empty(32770)});
  assert(world.first_view()->follow_handle == 32770);
  apply({follow(32769, 32767)});
  assert(world.first_view()->follow_handle == 0);
  apply({}, {32770});
  apply({empty(32770)});
  assert(world.first_view()->follow_handle == 0);
  assert(world.first_view()->referenced_entities[0] == 32770);

  const auto shrink = FixtureWriter{}.handle(32769).byte(203).varuint(1)
      .varuint(48 ^ 1).varuint(1).varuint(1).varuint(1).finish();
  const auto grow = FixtureWriter{}.handle(32769).byte(203).varuint(1)
      .varuint(48 ^ 1).varuint(3).varuint(1).varuint(1).finish();
  apply({shrink, grow});
  assert((world.first_view()->referenced_entities ==
          std::vector<std::uint32_t>{32770, 0, 0}));
  apply({}, {32770});
  apply({empty(32770)});
  assert((world.first_view()->referenced_entities ==
          std::vector<std::uint32_t>{32770, 0, 0}));
  apply({}, {32769, 32770});
  apply({follow(32769, 0), empty(32770)});
  assert(world.first_view()->referenced_entities.empty());
  assert(world.first_view()->follow_handle == 0);
  world.reset(7);
  apply({empty(32770), follow(32769, 0)});
  assert(world.first_view()->follow_handle == 0);
}

void scene_bytes_and_failure_order() {
  HomeWorld world;
  world.reset(7);
  const auto ensure = FixtureWriter{}.handle(32769).byte(203)
      .varuint(1 ^ 1).varuint(1).varuint(1).finish();
  assert(world.apply_snapshot(bytes(snapshot(std::array{ensure}, 1))).complete());
  assert(world.resolve(32769)->scene_flags->first == 0);
  assert(world.resolve(32769)->scene_flags->second == 0);
  assert(world.resolve(32769)->scene_flags->third == 0);
  const auto sparse = FixtureWriter{}.handle(32769).byte(203).varuint(1)
      .varuint(1 ^ 1).byte(255)
      .varuint(1 ^ 1).byte(128)
      .varuint(1 ^ 1).byte(37).varuint(1).finish();
  assert(world.apply_snapshot(bytes(snapshot(std::array{sparse}, 2))).complete());
  const auto full = FixtureWriter{}.handle(32769).byte(203 ^ 1 ^ 64)
      .byte(1).byte(2).byte(3).finish();
  assert(world.apply_snapshot(bytes(snapshot(std::array{full}, 3))).complete());
  const auto& flags = *world.resolve(32769)->scene_flags;
  assert(flags.first == 1 && flags.second == 2 && flags.third == 3);

  const auto unsupported = FixtureWriter{}.handle(32769).byte(203).varuint(1)
      .varuint(1 ^ 1).byte(200)
      .varuint((44 - 1) ^ 1).handle(32770)
      .varuint((53 - 44) ^ 1).byte(0xa5).finish();
  const auto packet = snapshot(std::array{unsupported}, 4);
  const auto result = world.apply_snapshot(bytes(packet));
  assert(result.status == HomeWorldSnapshotStatus::unknown_field);
  assert(packet[result.cursor] == 0xa5);
  assert(world.resolve(32769)->scene_flags->first == 200);
  assert(world.first_view()->follow_handle == 0);
  const auto target = FixtureWriter{}.handle(32770).byte(203).varuint(1)
      .varuint(1).finish();
  assert(world.apply_snapshot(bytes(snapshot(std::array{target}, 5))).complete());
  assert(world.first_view()->follow_handle == 32770);
}

void linked_and_map_reference_lifetimes() {
  for (const bool full : {false, true}) {
    HomeWorld world;
    world.reset(7);
    std::uint32_t tick{};
    const auto apply = [&](std::vector<Bytes> records,
                           std::vector<std::uint32_t> deleted = {}) {
      const auto packet = snapshot(records, ++tick, deleted);
      assert(world.apply_snapshot(bytes(packet)).complete());
    };
    const auto empty = [](std::uint32_t identity) {
      return FixtureWriter{}.handle(identity).byte(203).varuint(1)
          .varuint(1).finish();
    };
    const auto references = [full](std::uint32_t target) {
      FixtureWriter record;
      record.handle(32769);
      if (full) {
        record.byte(202).varuint(7 ^ 1).varuint((13 - 7) ^ 1)
            .varuint((27 - 13) ^ 1).varuint(1)
            .float32(1).float32(2).handle(target).byte(0).byte(0)
            .handle(target).byte(0).byte(0).byte(0).float32(0)
            .varuint(1).handle(target).byte(0).float32(0).float32(1)
            .byte(4).handle(target).handle(target);
      } else {
        record.byte(203).varuint(1)
            .varuint(29 ^ 1).float32(1)
            .varuint((30 - 29) ^ 1).float32(2)
            .varuint((31 - 30) ^ 1).handle(target)
            .varuint((44 - 31) ^ 1).handle(target)
            .varuint((48 - 44) ^ 1).varuint(1)
            .varuint(1 ^ 1).handle(target).varuint(1)
            .varuint((100 - 48) ^ 1).handle(target)
            .varuint((101 - 100) ^ 1).handle(target).varuint(1);
      }
      return record.finish();
    };
    const auto expect = [&](std::uint32_t target) {
      const auto& owner = *world.resolve(32769);
      assert(owner.transform->position.x == 1);
      assert(owner.transform->position.y == 2);
      assert(owner.transform->map_handle == target);
      assert(owner.linked_references->parent_handle == target);
      assert(owner.linked_references->second_handle == target);
      assert(owner.view->follow_handle == target);
      assert(owner.view->referenced_entities ==
             std::vector<std::uint32_t>{target});
    };
    apply({references(32770)});
    expect(0);
    apply({empty(32770)});
    expect(32770);
    apply({}, {65538});
    expect(32770);
    apply({}, {32770});
    expect(0);
    apply({empty(65538)});
    expect(0);
    apply({empty(32770)});
    expect(0);
    apply({}, {65538});
    apply({empty(32770)});
    expect(32770);
    apply({references(32767)});
    expect(0);
    apply({}, {32770});
    apply({empty(32770)});
    expect(0);
    apply({references(32770)});
    expect(32770);
    apply({}, {32769, 32770});
    apply({references(0), empty(32770)});
    expect(0);
  }
}

void linked_reference_installation_and_partial_updates() {
  HomeWorld world;
  world.reset(7);
  const auto installed = FixtureWriter{}.handle(32769).byte(203 ^ 16)
      .fixed_u32(1u << 26).varuint(1).finish();
  assert(world.apply_snapshot(bytes(snapshot(std::array{installed}, 1)))
             .complete());
  assert(world.resolve(32769)->linked_references);
  assert(world.resolve(32769)->linked_references->parent_handle == 0);
  const auto repeated = FixtureWriter{}.handle(32769).byte(203)
      .varuint(27 ^ 1).varuint(1)
      .varuint(100 ^ 1).handle(32770).varuint(1).finish();
  assert(world.apply_snapshot(bytes(snapshot(std::array{repeated}, 2)))
             .complete());
  const auto partial = FixtureWriter{}.handle(32769).byte(203).varuint(1)
      .varuint(31 ^ 1).handle(32770)
      .varuint((101 - 31) ^ 1).handle(32770)
      .varuint((103 - 101) ^ 1).byte(0xa5).finish();
  const auto packet = snapshot(std::array{partial}, 3);
  const auto result = world.apply_snapshot(bytes(packet));
  assert(result.status == HomeWorldSnapshotStatus::unknown_field);
  assert(result.field == 103 && packet[result.cursor] == 0xa5);
  const auto target = FixtureWriter{}.handle(32770).byte(203).varuint(1)
      .varuint(1).finish();
  assert(world.apply_snapshot(bytes(snapshot(std::array{target}, 4)))
             .complete());
  const auto& owner = *world.resolve(32769);
  assert(owner.transform->map_handle == 32770);
  assert(owner.linked_references->parent_handle == 32770);
  assert(owner.linked_references->second_handle == 32770);
  world.reset(7);
  assert(world.apply_snapshot(bytes(snapshot(std::array{target, installed}, 1)))
             .complete());
  assert(world.resolve(32769)->linked_references->parent_handle == 0);
  const auto parent = FixtureWriter{}.handle(32769).byte(203).varuint(1)
      .varuint(100 ^ 1).handle(32770).varuint(1).finish();
  assert(world.apply_snapshot(bytes(snapshot(std::array{parent}, 2))).complete());
  const auto time_and_links = FixtureWriter{}.handle(32769).byte(202)
      .varuint(25 ^ 1).varuint((27 - 25) ^ 1).varuint(1)
      .byte(0xa5).handle(0).handle(0).finish();
  const auto full_packet = snapshot(std::array{time_and_links}, 3);
  const auto unsupported = world.apply_snapshot(bytes(full_packet));
  assert(unsupported.status ==
         HomeWorldSnapshotStatus::unsupported_full_component);
  assert(unsupported.component == 25 &&
         full_packet[unsupported.cursor] == 0xa5);
  assert(world.resolve(32769)->linked_references->parent_handle == 32770);
}

Bytes unhex(std::string_view text) {
  assert(text.size() % 2 == 0);
  Bytes result;
  const auto digit = [](char value) -> unsigned {
    if (value >= '0' && value <= '9') return value - '0';
    if (value >= 'a' && value <= 'f') return value - 'a' + 10;
    assert(false);
    return 0;
  };
  for (std::size_t index = 0; index < text.size(); index += 2) {
    result.push_back(static_cast<std::uint8_t>((digit(text[index]) << 4) |
                                             digit(text[index + 1])));
  }
  return result;
}

void observe() {
  HomeWorld world;
  world.reset(1);
  std::string line;
  while (std::cin >> line) {
    const auto packet = unhex("0101" + line);
    const auto result = world.apply_snapshot(bytes(packet));
    assert(result.complete());
    std::cout << "{\"pool\":[";
    for (std::size_t index = 0; index < world.view_handles().size(); ++index) {
      if (index) std::cout << ',';
      const auto* entity = world.resolve(world.view_handles()[index]);
      assert(entity && entity->view);
      std::cout << "{\"handle\":" << entity->handle
                << ",\"flags\":" << static_cast<unsigned>(entity->view->flags)
                << ",\"index\":" << *entity->view_pool_index << '}';
    }
    std::cout << "],\"tick\":" << world.tick()
              << ",\"maximumTick\":" << world.maximum_tick()
              << ",\"acknowledgment\":" << world.acknowledgment() << "}\n";
  }
}

void home_fixture() {
  const auto packet = ordinary_home_snapshot();
  HomeWorld world;
  world.reset(7);
  assert(world.apply_snapshot(bytes(packet)).complete());
  const auto& region = *world.resolve(32769);
  const auto& camera = *world.first_view();
  const auto& time = *world.time();
  const auto& shop = *world.shop();
  std::cout << "{\"packetHex\":\"" << std::hex << std::setfill('0');
  for (const auto value : packet) {
    std::cout << std::setw(2) << static_cast<unsigned>(value);
  }
  std::cout << std::dec << std::setprecision(17)
            << "\",\"projection\":{\"radiusFlags\":"
            << static_cast<unsigned>(region.radius->flags)
            << ",\"radius\":" << region.radius->value
            << ",\"x\":" << region.transform->position.x
            << ",\"y\":" << region.transform->position.y
            << ",\"angle\":" << region.transform->position.angle
            << ",\"mapHandle\":" << region.transform->map_handle
            << ",\"arriving\":" << (region.arriving ? "true" : "false")
            << ",\"resourceKind\":" << region.region->resource_kind
            << ",\"seed\":" << region.region->seed
            << ",\"cameraX\":" << camera.camera_x
            << ",\"cameraY\":" << camera.camera_y
            << ",\"zoom\":" << camera.zoom
            << ",\"viewFlags\":" << static_cast<unsigned>(camera.flags)
            << ",\"unixSeconds\":" << time.unix_seconds
            << ",\"monotonicMilliseconds\":" << time.monotonic_milliseconds
            << ",\"shopNextRotation\":" << shop.next_rotation
            << ",\"shopOffers\":[";
  for (std::size_t index = 0; index < shop.offers.size(); ++index) {
    if (index) std::cout << ',';
    const auto& offer = shop.offers[index];
    std::cout << '[' << static_cast<unsigned>(offer.descriptor.type)
              << ',' << static_cast<unsigned>(offer.descriptor.rarity)
              << ',' << static_cast<unsigned>(offer.discount) << ']';
  }
  std::cout << "]}}\n";
}

}  // namespace

int main(int argc, char** argv) {
  if (argc == 2 && std::string_view(argv[1]) == "observe") {
    observe();
    return 0;
  }
  if (argc == 2 && std::string_view(argv[1]) == "home-fixture") {
    home_fixture();
    return 0;
  }
  if (argc == 2 && std::string_view(argv[1]) == "shop-time-fixture") {
    shop_time_lifetimes(true);
    return 0;
  }
  original_verified_home_snapshot();
  dense_lifetime_and_tick_order();
  shop_time_lifetimes();
  singleton_owner_boundaries();
  mask_skip_and_arriving_are_independent();
  unsupported_boundaries_preserve_prior_mutations();
  full_walks_existing_components_and_bounds_failures();
  pending_reference_lifetime();
  scene_bytes_and_failure_order();
  linked_and_map_reference_lifetimes();
  linked_reference_installation_and_partial_updates();
}
