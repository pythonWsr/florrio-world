#include "net/home_world.hpp"

#include "server/wire/projection.hpp"
#include "server/wire/shop.hpp"

#include <array>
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
namespace wire = florr::wire;
using Bytes = std::vector<std::uint8_t>;

std::span<const std::byte> bytes(const Bytes& packet) {
  return std::as_bytes(std::span(packet));
}

Bytes snapshot(std::span<const Bytes> records, std::uint32_t tick,
               std::span<const std::uint32_t> deleted = {},
               std::uint32_t acknowledgment = 0) {
  return wire::snapshot_frame(7, tick, acknowledgment, deleted, records);
}

Bytes view(std::uint32_t handle, std::uint8_t flags) {
  return wire::view_delta(handle, 0, flags);
}

std::array<Bytes, 6> ordinary_home_records() {
  wire::ShopOffers offers;
  for (std::uint32_t index = 0; index < offers.size(); ++index) {
    offers[index] = {index + 2, static_cast<std::uint8_t>(index % 4 + 4),
                     static_cast<std::uint8_t>(index % 4)};
  }
  return {
      wire::full_transform_entity(
          {32769, 123.25f, -456.75f, 25.5f, 1234, "", 0}, 0, true),
      wire::map_region_delta(32769, 1, 42),
      wire::world_time_delta(32769, 987654.125, 1800000000),
      wire::camera_delta(32781, 12.5f, -42.25f),
      wire::view_delta(32781, 0, 4, 1.5f),
      wire::world_shop_delta(32769, offers, 1800003600.25),
  };
}

void ordinary_server_home_snapshot() {
  HomeWorld world;
  world.reset(7);
  const auto packet = snapshot(ordinary_home_records(), 10, {}, 4);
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
  assert(region->transform->parent_handle == 0);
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
  wire::ShopOffers offers;
  offers.fill({7, 5, 2});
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
    return wire::Writer{}.u32(handle).u8(203)
        .varuint(component ^ 1).varuint(1).varuint(1).bytes;
  };
  apply("independent-time-and-shop-owners",
        {wire::world_time_delta(32769, 987654.125, 1800000000),
         wire::world_shop_delta(32770, offers, 1800003600.25)}, 1);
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
        {wire::world_shop_delta(32770, offers, 1800007200.5)}, 4);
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
  wire::ShopOffers offers;
  offers.fill({7, 5, 2});
  const auto initial = snapshot(
      std::array{wire::world_time_delta(32769, 987654.125, 1800000000),
                 wire::world_shop_delta(32770, offers, 1800003600.25)}, 1);
  assert(world.apply_snapshot(bytes(initial)).complete());
  for (const auto field : {37u, 92u}) {
    wire::Writer record;
    record.u32(32771).u8(203).varuint(1)
        .varuint(field ^ 1).u8(0xa5);
    const auto packet = snapshot(std::array{record.bytes}, field);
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
  wire::Writer masked;
  masked.u32(32775).u8(203 ^ 16 ^ 128).raw_u32(0xc0001000)
      .varuint(52 ^ 1).u8(4).varuint(1);
  const auto first = snapshot(std::array{masked.bytes}, 1);
  assert(world.apply_snapshot(bytes(first)).complete());
  assert(world.first_view()->flags == 4 && world.resolve(32775)->arriving);
  wire::Writer skipped;
  skipped.u32(32775).u8(203 ^ 64).varuint(52 ^ 1).u8(6).varuint(1);
  const auto second = snapshot(std::array{skipped.bytes}, 2);
  assert(world.apply_snapshot(bytes(second)).complete());
  assert(world.first_view()->flags == 6 && world.resolve(32775)->arriving);

  wire::Writer installed_by_field;
  installed_by_field.u32(32776).u8(203 ^ 64).varuint(52 ^ 1).u8(7).varuint(1);
  const auto third = snapshot(std::array{installed_by_field.bytes}, 3);
  assert(world.apply_snapshot(bytes(third)).complete());
  assert(world.view_handles().size() == 2);
  assert(world.resolve(32776)->view->flags == 7);
}

void unsupported_boundaries_preserve_prior_mutations() {
  HomeWorld world;
  world.reset(7);
  wire::Writer unknown;
  unknown.u32(32775).u8(203).varuint(1)
      .varuint(52 ^ 1).u8(4).varuint(0).u8(0xa5).varuint(1);
  const auto packet = snapshot(std::array{unknown.bytes}, 1);
  const auto result = world.apply_snapshot(bytes(packet));
  assert(result.status == HomeWorldSnapshotStatus::unknown_field);
  assert(result.entity == 32775 && result.field == 53);
  assert(result.applied_entity_block && packet[result.cursor] == 0xa5);
  assert(world.first_view() && world.first_view()->flags == 4);

  wire::Writer full_shop;
  full_shop.u32(32776).u8(203 ^ 1).varuint(9 ^ 1).varuint(1).u8(0xa5);
  const auto full = snapshot(std::array{full_shop.bytes}, 2);
  const auto unsupported = world.apply_snapshot(bytes(full));
  assert(unsupported.status ==
         HomeWorldSnapshotStatus::unsupported_full_component);
  assert(unsupported.component == 9 && full[unsupported.cursor] == 0xa5);
  assert(world.resolve(32776)->has_shop && world.shop());
  assert(world.first_view()->flags == 4);

  wire::Writer full_time;
  full_time.u32(32778).u8(203 ^ 1).varuint(25 ^ 1).varuint(1).u8(0xa5);
  const auto time_packet = snapshot(std::array{full_time.bytes}, 3);
  const auto time_result = world.apply_snapshot(bytes(time_packet));
  assert(time_result.status ==
         HomeWorldSnapshotStatus::unsupported_full_component);
  assert(time_result.component == 25 && time_packet[time_result.cursor] == 0xa5);
  assert(world.resolve(32778)->has_time && world.time());

  wire::Writer unknown_component;
  unknown_component.u32(32777).u8(203 ^ 1)
      .varuint(4 ^ 1).varuint((5 - 4) ^ 1).u8(0xa5);
  const auto component_packet = snapshot(std::array{unknown_component.bytes}, 4);
  const auto component_result = world.apply_snapshot(bytes(component_packet));
  assert(component_result.status == HomeWorldSnapshotStatus::unknown_component);
  assert(component_result.component == 5);
  assert(component_packet[component_result.cursor] == 0xa5);
  assert(world.resolve(32777)->radius);

  const std::array command{Bytes{0xa5, 0x5a}};
  const auto with_command =
      wire::snapshot_frame(7, 5, 0, {}, std::array{view(32775, 6)}, command);
  const auto command_result = world.apply_snapshot(bytes(with_command));
  assert(command_result.status == HomeWorldSnapshotStatus::unsupported_command);
  assert(command_result.command_tick == 6);
  assert(with_command[command_result.cursor] == 0xa5);
  assert(world.first_view()->flags == 6);
}

void full_walks_existing_components_and_bounds_failures() {
  HomeWorld world;
  world.reset(7);
  const auto initial = snapshot(std::array{wire::radius_delta(32769, 5)}, 1);
  assert(world.apply_snapshot(bytes(initial)).complete());
  wire::Writer full;
  full.u32(32769).u8(203 ^ 1 ^ 64).u8(7).f32(25);
  const auto full_packet = snapshot(std::array{full.bytes}, 2);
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

  wire::Writer unknown_header;
  unknown_header.u32(32770).u8(203 ^ 2).u8(0xa5);
  const auto unsupported = snapshot(std::array{unknown_header.bytes}, 3);
  const auto result = world.apply_snapshot(bytes(unsupported));
  assert(result.status == HomeWorldSnapshotStatus::unknown_header);
  assert(unsupported[result.cursor] == 0xa5);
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
  const auto packet = snapshot(ordinary_home_records(), 10, {}, 4);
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
            << ",\"parent\":" << region.transform->parent_handle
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
  ordinary_server_home_snapshot();
  dense_lifetime_and_tick_order();
  shop_time_lifetimes();
  singleton_owner_boundaries();
  mask_skip_and_arriving_are_independent();
  unsupported_boundaries_preserve_prior_mutations();
  full_walks_existing_components_and_bounds_failures();
}
