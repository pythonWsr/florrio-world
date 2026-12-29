#include "net/home_profile.hpp"
#include "net/home_profile_snapshot.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string>
#include <vector>

namespace {

using namespace florr::client::net;

std::vector<std::byte> serialize(const HomeProfile& profile) {
  const auto capacity = home_profile_cache_payload_capacity(profile);
  assert(capacity);
  std::vector<std::byte> storage(*capacity);
  PacketWriter writer(storage);
  assert(write_home_profile_cache_payload(writer, profile));
  assert(!writer.failed());
  assert(writer.size() <= *capacity);
  storage.resize(writer.size());
  return storage;
}

HomeProfile read_snapshot(std::span<const std::byte> bytes) {
  PacketReader reader(bytes);
  assert(reader.read_cstring() == home_profile_cache_build);
  auto result = read_home_profile(reader);
  assert(result);
  assert(!reader.failed());
  assert(reader.cursor() == bytes.size());
  assert(reader.bit_cursor() == 0);
  return std::move(*result);
}

HomeProfile populated() {
  HomeProfile profile;
  auto& fixed = profile.fixed;
  fixed.header.public_handle = "owned-handle";
  fixed.header.support_pin = "support-pin";
  fixed.header.nickname = "nickname";
  fixed.header.ban_until = std::numeric_limits<std::uint64_t>::max();
  fixed.header.flag_after_ban = true;
  fixed.header.first_signed_counter = std::numeric_limits<std::int64_t>::min();
  fixed.header.experience = std::numeric_limits<std::int64_t>::max();
  fixed.inventory_counters.fill(std::numeric_limits<std::uint32_t>::max());
  fixed.progress_bytes.fill(255);
  fixed.packed_flags.fill(true);
  fixed.signed_counter_after_progress = std::numeric_limits<std::int64_t>::min();
  auto& extension = profile.extensions;
  extension.tag1_bitset.fill(255);
  extension.gallery.mask.fill(255);
  extension.gallery.counts.fill(std::numeric_limits<std::uint64_t>::max());
  extension.tag3_flag = true;
  extension.tag5.counter = std::numeric_limits<std::uint32_t>::max();
  for (std::size_t index = 0; index < extension.tag5.descriptors.size(); ++index) {
    auto& descriptor = extension.tag5.descriptors[index];
    descriptor.alternative = index % 2
        ? HomeProfileDescriptorUnion::Alternative::first
        : HomeProfileDescriptorUnion::Alternative::second;
    descriptor.descriptor = {84, 9};
  }
  extension.tag6 = 65535;
  extension.tag7 = std::numeric_limits<std::uint32_t>::max();
  extension.tag8 = std::numeric_limits<double>::max();
  extension.tag9 = -std::numeric_limits<double>::max();
  extension.shop.emplace();
  for (auto& offer : extension.shop->offers) {
    offer.descriptor = {118, 9};
    offer.quantity = 255;
  }
  extension.tag11 = std::numeric_limits<double>::min();
  extension.tag12 = std::numeric_limits<std::uint32_t>::max();
  extension.tag13 = -std::numeric_limits<double>::min();
  extension.tag14 = HomeProfileTag14Value{
      std::numeric_limits<std::uint64_t>::max(),
      std::numeric_limits<std::uint32_t>::max()};
  extension.settings_payload =
      HomeProfileSettingsPayload{{std::byte{255}, std::byte{1}}};
  extension.tag16 = HomeProfileTag16Value{
      std::numeric_limits<double>::max(),
      std::numeric_limits<std::int64_t>::min()};
  return profile;
}

void fixed_and_selected_extensions_roundtrip() {
  const auto source = populated();
  const auto bytes = serialize(source);
  const auto result = read_snapshot(bytes);
  assert(result.fixed.header.public_handle == source.fixed.header.public_handle);
  assert(result.fixed.header.support_pin == source.fixed.header.support_pin);
  assert(result.fixed.header.nickname == source.fixed.header.nickname);
  assert(result.fixed.header.ban_until == source.fixed.header.ban_until);
  assert(result.fixed.header.flag_after_ban == source.fixed.header.flag_after_ban);
  assert(result.fixed.header.first_signed_counter ==
         source.fixed.header.first_signed_counter);
  assert(result.fixed.header.experience == source.fixed.header.experience);
  assert(result.fixed.inventory_counters == source.fixed.inventory_counters);
  assert(result.fixed.progress_bytes == source.fixed.progress_bytes);
  assert(result.fixed.packed_flags == source.fixed.packed_flags);
  assert(result.fixed.signed_counter_after_progress ==
         source.fixed.signed_counter_after_progress);
  const auto& expected = source.extensions;
  const auto& actual = result.extensions;
  assert(actual.tag1_bitset == expected.tag1_bitset);
  assert(actual.gallery.mask == expected.gallery.mask);
  assert(actual.gallery.counts == expected.gallery.counts);
  assert(actual.tag5.counter == expected.tag5.counter);
  for (std::size_t index = 0; index < actual.tag5.descriptors.size(); ++index) {
    assert(actual.tag5.descriptors[index].alternative ==
           expected.tag5.descriptors[index].alternative);
    assert(actual.tag5.descriptors[index].descriptor.type == 84);
    assert(actual.tag5.descriptors[index].descriptor.rarity == 9);
  }
  assert(actual.tag6 == expected.tag6 && actual.tag7 == expected.tag7);
  assert(actual.tag8 == expected.tag8 && actual.tag9 == expected.tag9);
  assert(actual.shop && actual.shop->offers.size() == 10);
  for (const auto& offer : actual.shop->offers) {
    assert(offer.descriptor.type == 118 && offer.descriptor.rarity == 9);
    assert(offer.quantity == 255);
  }
  assert(actual.tag11 == expected.tag11 && actual.tag12 == expected.tag12);
  assert(actual.tag13 == expected.tag13);
  assert(actual.tag16 && actual.tag16->finite_value == expected.tag16->finite_value);
  assert(actual.tag16->signed_counter == expected.tag16->signed_counter);
  assert(!actual.tag3_flag && !actual.tag14 && !actual.settings_payload);
  assert(serialize(result) == bytes);
}

void defaults_and_omitted_fields() {
  const std::array<std::byte, 2> input{std::byte{12}, std::byte{}};
  PacketReader reader(input);
  const auto minimal = read_home_profile(reader);
  assert(minimal && reader.failed());
  const auto baseline = serialize(*minimal);
  assert(baseline.size() == 1524);
  const auto restored = read_snapshot(baseline);
  assert(restored.fixed.header.public_handle.empty());
  assert(!restored.fixed.header.ban_until);
  assert(!restored.extensions.shop && !restored.extensions.tag16);
  assert(serialize(restored) == baseline);

  auto ignored = *minimal;
  ignored.extensions.tag3_flag = true;
  ignored.extensions.tag14 = HomeProfileTag14Value{123, 456};
  ignored.extensions.settings_payload =
      HomeProfileSettingsPayload{{std::byte{1}, std::byte{255}}};
  assert(serialize(ignored) == baseline);
  ignored.extensions.gallery.counts.fill(123);
  assert(serialize(ignored) == baseline);
  ignored.extensions.tag5.descriptors[0].descriptor = {84, 9};
  assert(serialize(ignored) == baseline);
}

void presence_packed_flags_and_strings() {
  for (const bool present : {false, true}) {
    for (const bool flag : {false, true}) {
      for (std::uint8_t packed = 0; packed < 16; ++packed) {
        HomeProfile source;
        if (present) source.fixed.header.ban_until = 0;
        source.fixed.header.flag_after_ban = flag;
        for (std::size_t index = 0; index < 4; ++index) {
          source.fixed.packed_flags[index] = (packed >> index) & 1u;
        }
        const auto bytes = serialize(source);
        const auto result = read_snapshot(bytes);
        assert(result.fixed.header.ban_until == source.fixed.header.ban_until);
        assert(result.fixed.header.flag_after_ban == flag);
        assert(result.fixed.packed_flags == source.fixed.packed_flags);
      }
    }
  }
  for (const auto length : {0u, 10u, 11u, 256u, 4096u}) {
    HomeProfile source;
    source.fixed.header.public_handle = std::string(length, 'h');
    source.fixed.header.support_pin = std::string(length, 'p');
    source.fixed.header.nickname = std::string(length, 'n');
    const auto result = read_snapshot(serialize(source));
    assert(result.fixed.header.public_handle == source.fixed.header.public_handle);
    assert(result.fixed.header.support_pin == source.fixed.header.support_pin);
    assert(result.fixed.header.nickname == source.fixed.header.nickname);
  }
  HomeProfile source;
  source.fixed.header.public_handle = std::string("abc\0def", 7);
  source.fixed.header.support_pin = std::string("\xff\x80", 2);
  const auto result = read_snapshot(serialize(source));
  assert(result.fixed.header.public_handle == "abc");
  assert(result.fixed.header.support_pin == source.fixed.header.support_pin);
}

void bounded_output_and_append() {
  const auto profile = populated();
  const auto expected = serialize(profile);
  constexpr std::byte guard{0x5a};
  for (std::size_t capacity = 0; capacity < expected.size(); ++capacity) {
    std::vector<std::byte> bytes(capacity + 2, guard);
    PacketWriter writer(std::span(bytes).subspan(1, capacity));
    assert(!write_home_profile_cache_payload(writer, profile));
    assert(writer.failed());
    assert(writer.size() <= capacity);
    assert(bytes.front() == guard && bytes.back() == guard);
    const auto prefix = std::span(bytes).subspan(1, writer.size());
    assert(std::equal(prefix.begin(), prefix.end(), expected.begin()));
  }
  std::vector<std::byte> storage(expected.size() + 3, guard);
  PacketWriter writer(storage, 3);
  assert(write_home_profile_cache_payload(writer, profile));
  assert(writer.size() == storage.size());
  assert(storage[0] == guard && storage[1] == guard && storage[2] == guard);
  assert(std::equal(expected.begin(), expected.end(), storage.begin() + 3));
  assert(!writer.write_byte(0));
  const auto before = storage;
  assert(!write_home_profile_cache_payload(writer, profile));
  assert(storage == before);
}

}  // namespace

int main() {
  fixed_and_selected_extensions_roundtrip();
  defaults_and_omitted_fields();
  presence_packed_flags_and_strings();
  bounded_output_and_append();
}
