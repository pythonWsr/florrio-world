#include "net/home_profile.hpp"
#include "net/packet_reader.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <utility>
#include <vector>

using florr::client::net::HomeProfile;
using florr::client::net::HomeProfileDescriptorUnion;
using florr::client::net::PacketReader;
using florr::client::net::read_home_profile;

namespace {

using Bytes = std::vector<std::uint8_t>;
using Alternative = HomeProfileDescriptorUnion::Alternative;

struct Observation {
  std::optional<HomeProfile> profile;
  std::uint32_t cursor;
  std::uint32_t bit_cursor;
  std::size_t remaining;
  bool failed;
};

void append_unsigned(Bytes& bytes, std::uint64_t value) {
  do {
    const auto byte = static_cast<std::uint8_t>(value & 127);
    value >>= 7;
    bytes.push_back(static_cast<std::uint8_t>(byte | (value ? 128 : 0)));
  } while (value);
}

void append_signed(Bytes& bytes, std::int64_t value) {
  const auto bits = std::bit_cast<std::uint64_t>(value);
  append_unsigned(bytes, (bits << 1) ^ (std::uint64_t{0} - (bits >> 63)));
}

Bytes unsigned_bytes(std::uint64_t value) {
  Bytes bytes;
  append_unsigned(bytes, value);
  return bytes;
}

Bytes floating_payload(double value, bool present = true) {
  Bytes bytes{static_cast<std::uint8_t>(present ? 0xff : 0xfe)};
  const auto bits = std::bit_cast<std::uint64_t>(value);
  for (std::size_t index = 0; index < sizeof(bits); ++index) {
    bytes.push_back(static_cast<std::uint8_t>(bits >> (index * 8)));
  }
  return bytes;
}

Bytes fixed_bytes() {
  Bytes bytes{12, 'h', 0, 'p', 0, 'n', 0, 2};
  append_signed(bytes, -65);
  append_signed(bytes, 123456);
  for (std::uint32_t index = 0; index < 1190; ++index) {
    append_unsigned(bytes, index * 17);
  }
  for (std::uint32_t index = 0; index < 142; ++index) {
    bytes.push_back(static_cast<std::uint8_t>(index * 73 + 19));
  }
  bytes.push_back(0xfd);
  append_signed(bytes, std::numeric_limits<std::int64_t>::min());
  append_unsigned(bytes, std::numeric_limits<std::uint32_t>::max());
  return bytes;
}

void append_tag(Bytes& bytes, std::uint32_t& current, std::uint32_t tag) {
  auto delta = tag - current;
  assert(delta != 0);
  append_unsigned(bytes, delta ^ 1u);
  current = tag;
}

void append_extension(Bytes& bytes, std::uint32_t& current, std::uint32_t tag,
                      std::span<const std::uint8_t> payload) {
  if (tag == current) {
    append_tag(bytes, current, 0);
  }
  append_tag(bytes, current, tag);
  append_unsigned(bytes, payload.size());
  bytes.insert(bytes.end(), payload.begin(), payload.end());
}

void append_extension(Bytes& bytes, std::uint32_t& current, std::uint32_t tag,
                      std::initializer_list<std::uint8_t> payload) {
  append_extension(bytes, current, tag,
                   std::span(payload.begin(), payload.size()));
}

Observation observe(std::span<const std::uint8_t> bytes,
                    std::uint32_t cursor = 0,
                    std::uint32_t bit_cursor = 0) {
  PacketReader reader(std::as_bytes(bytes), cursor, bit_cursor);
  auto profile = read_home_profile(reader);
  return {std::move(profile), reader.cursor(), reader.bit_cursor(),
          reader.remaining(), reader.failed()};
}

Observation one_extension(std::uint32_t tag,
                          std::span<const std::uint8_t> payload) {
  auto bytes = fixed_bytes();
  std::uint32_t current = 0;
  append_extension(bytes, current, tag, payload);
  bytes.push_back(1);
  auto result = observe(bytes);
  assert(result.profile);
  assert(result.cursor == bytes.size());
  assert(result.bit_cursor == 0);
  assert(result.remaining == 0);
  assert(!result.failed);
  return result;
}

Bytes descriptor_payload(std::uint32_t counter = 1234) {
  Bytes bytes;
  append_unsigned(bytes, std::numeric_limits<std::uint32_t>::max());
  append_unsigned(bytes, counter);
  bytes.insert(bytes.end(), {1, 84, 9, 2, 1, 0, 0, 3});
  return bytes;
}

Bytes shop_payload(std::uint8_t selector = 1, std::uint8_t base = 1) {
  Bytes bytes{selector};
  for (std::uint8_t index = 0; index < 10; ++index) {
    bytes.push_back(static_cast<std::uint8_t>(base + index));
    bytes.push_back(index);
    append_unsigned(bytes, 0x1234 + index);
  }
  return bytes;
}

void assert_fixed(const HomeProfile& profile) {
  const auto& fixed = profile.fixed;
  assert(fixed.header.public_handle == "h");
  assert(fixed.header.support_pin == "p");
  assert(fixed.header.nickname == "n");
  assert(!fixed.header.ban_until);
  assert(fixed.header.flag_after_ban);
  assert(fixed.header.first_signed_counter == -65);
  assert(fixed.header.experience == 123456);
  for (std::uint32_t index = 0; index < 1190; ++index) {
    assert(fixed.inventory_counters[index] == index * 17);
  }
  for (std::uint32_t index = 0; index < 142; ++index) {
    assert(fixed.progress_bytes[index] ==
           static_cast<std::uint8_t>(index * 73 + 19));
  }
  assert((fixed.packed_flags == std::array{true, false, true, true}));
  assert(fixed.signed_counter_after_progress ==
         std::numeric_limits<std::int64_t>::min());
}

void complete_profile_has_owned_typed_values() {
  auto bytes = fixed_bytes();
  std::uint32_t current = 0;
  Bytes bitset(19);
  for (std::size_t index = 0; index < bitset.size(); ++index) {
    bitset[index] = static_cast<std::uint8_t>(index * 13 + 7);
  }
  append_extension(bytes, current, 1, bitset);

  Bytes mask(85);
  mask[0] = 1;
  mask[1] = 2;
  mask[84] = 128;
  Bytes gallery;
  append_unsigned(gallery, mask.size());
  gallery.insert(gallery.end(), mask.begin(), mask.end());
  append_unsigned(gallery, std::numeric_limits<std::uint64_t>::max());
  append_unsigned(gallery, std::uint64_t{1} << 40);
  append_unsigned(gallery, 9876);
  append_extension(bytes, current, 2, gallery);
  append_extension(bytes, current, 3, {0xff, 0xaa, 0xbb});
  append_extension(bytes, current, 4, {0x80, 0x81, 0x82});
  append_extension(bytes, current, 5, descriptor_payload());
  append_extension(bytes, current, 6, {0x34, 0x12, 0xaa});
  append_extension(bytes, current, 7,
                   unsigned_bytes(std::numeric_limits<std::uint32_t>::max()));
  append_extension(bytes, current, 8, floating_payload(-12.5));
  append_extension(bytes, current, 9, floating_payload(0.0));
  append_extension(bytes, current, 10, shop_payload());
  append_extension(bytes, current, 11, floating_payload(1.25));
  append_extension(bytes, current, 12, unsigned_bytes(16384));
  append_extension(bytes, current, 13, floating_payload(99.5));
  Bytes tag14{1};
  append_unsigned(tag14, std::numeric_limits<std::uint64_t>::max());
  append_unsigned(tag14, std::numeric_limits<std::uint32_t>::max());
  append_extension(bytes, current, 14, tag14);
  Bytes settings(1003);
  for (std::size_t index = 0; index < settings.size(); ++index) {
    settings[index] = static_cast<std::uint8_t>(index * 79 + 11);
  }
  append_extension(bytes, current, 15, settings);
  auto tag16 = floating_payload(-7.25);
  append_signed(tag16, std::numeric_limits<std::int64_t>::max());
  append_extension(bytes, current, 16, tag16);
  bytes.push_back(1);

  auto result = observe(bytes);
  assert(result.profile);
  assert_fixed(*result.profile);
  assert(result.cursor == bytes.size());
  assert(result.bit_cursor == 0);
  assert(result.remaining == 0);
  assert(!result.failed);
  const auto& tail = result.profile->extensions;
  assert(std::equal(tail.tag1_bitset.begin(), tail.tag1_bitset.end(),
                    bitset.begin()));
  assert(std::equal(tail.gallery.mask.begin(), tail.gallery.mask.end(),
                    mask.begin()));
  assert(tail.gallery.counts[0] == std::numeric_limits<std::uint64_t>::max());
  assert(tail.gallery.counts[9] == std::uint64_t{1} << 40);
  assert(tail.gallery.counts[679] == 9876);
  for (std::size_t index = 0; index < 680; ++index) {
    if (index != 0 && index != 9 && index != 679) {
      assert(tail.gallery.counts[index] == 0);
    }
  }
  assert(tail.tag3_flag == true);
  assert(tail.tag5.counter == 1234);
  assert(tail.tag5.descriptors[0].alternative == Alternative::first);
  assert(tail.tag5.descriptors[0].descriptor.type == 84);
  assert(tail.tag5.descriptors[0].descriptor.rarity == 9);
  assert(tail.tag5.descriptors[1].alternative == Alternative::second);
  assert(tail.tag5.descriptors[1].descriptor.type == 1);
  assert(tail.tag5.descriptors[1].descriptor.rarity == 0);
  assert(tail.tag5.descriptors[2].alternative == Alternative::none);
  assert(tail.tag5.descriptors[3].alternative == Alternative::none);
  assert(tail.tag6 == 0x1234);
  assert(tail.tag7 == std::numeric_limits<std::uint32_t>::max());
  assert(tail.tag8 == -12.5);
  assert(tail.tag9 == 0.0);
  assert(tail.shop);
  for (std::uint8_t index = 0; index < 10; ++index) {
    const auto& offer = tail.shop->offers[index];
    assert(offer.descriptor.type == index + 1);
    assert(offer.descriptor.rarity == index);
    assert(offer.quantity == 0x34 + index);
  }
  assert(tail.tag11 == 1.25);
  assert(tail.tag12 == 16384);
  assert(tail.tag13 == 99.5);
  assert(tail.tag14);
  assert(tail.tag14->unsigned_counter ==
         std::numeric_limits<std::uint64_t>::max());
  assert(tail.tag14->unsigned_value == std::numeric_limits<std::uint32_t>::max());
  assert(tail.settings_payload);
  assert(tail.settings_payload->bytes.size() == settings.size());
  for (std::size_t index = 0; index < settings.size(); ++index) {
    assert(std::to_integer<std::uint8_t>(tail.settings_payload->bytes[index]) ==
           settings[index]);
  }
  assert(tail.tag16);
  assert(tail.tag16->finite_value == -7.25);
  assert(tail.tag16->signed_counter == std::numeric_limits<std::int64_t>::max());
  bytes.assign(bytes.size(), 0);
  assert_fixed(*result.profile);
  assert(tail.gallery.counts[0] == std::numeric_limits<std::uint64_t>::max());
  assert(tail.settings_payload->bytes[0] == static_cast<std::byte>(11));
}

void duplicate_tags_replace_or_update_by_native_branch() {
  auto bytes = fixed_bytes();
  std::uint32_t current = 0;
  append_extension(bytes, current, 1, {0xff, 0xee});
  append_extension(bytes, current, 1, {3});
  append_extension(bytes, current, 2, {1, 3, 7, 8});
  append_extension(bytes, current, 2, {1, 2, 9});
  append_extension(bytes, current, 3, {1});
  append_extension(bytes, current, 3, {});
  append_extension(bytes, current, 4, {0xff, 0xff});
  append_extension(bytes, current, 4, {});
  append_extension(bytes, current, 5, descriptor_payload());
  append_extension(bytes, current, 5, {0, 7, 3, 3, 3, 3});
  append_extension(bytes, current, 6, {0x12, 0x34});
  append_extension(bytes, current, 6, {0x56});
  append_extension(bytes, current, 7, unsigned_bytes(1000));
  append_extension(bytes, current, 7, {});
  append_extension(bytes, current, 8, floating_payload(5.0));
  append_extension(bytes, current, 8, {0});
  append_extension(bytes, current, 9, {0});
  append_extension(bytes, current, 9, floating_payload(-0.0));
  append_extension(bytes, current, 10, shop_payload());
  append_extension(bytes, current, 10, {2});
  append_extension(bytes, current, 11, floating_payload(6.0));
  append_extension(bytes, current, 11, floating_payload(7.0));
  append_extension(bytes, current, 12, unsigned_bytes(777));
  append_extension(bytes, current, 12, unsigned_bytes(888));
  append_extension(bytes, current, 13, floating_payload(8.0));
  append_extension(bytes, current, 13, {});
  append_extension(bytes, current, 14, {1, 127, 126});
  append_extension(bytes, current, 14, {0});
  append_extension(bytes, current, 15, {1, 2, 3});
  append_extension(bytes, current, 15, {4});
  auto tag16 = floating_payload(9.0);
  append_signed(tag16, -65);
  append_extension(bytes, current, 16, tag16);
  append_extension(bytes, current, 16, {0});
  bytes.push_back(1);
  const auto result = observe(bytes);
  assert(result.profile);
  assert(!result.failed);
  assert(result.cursor == bytes.size());
  const auto& tail = result.profile->extensions;
  assert(tail.tag1_bitset[0] == 3);
  assert(std::all_of(tail.tag1_bitset.begin() + 1, tail.tag1_bitset.end(),
                     [](auto value) { return value == 0; }));
  assert(tail.gallery.mask[0] == 2);
  assert(tail.gallery.counts[0] == 0);
  assert(tail.gallery.counts[1] == 9);
  assert(tail.tag3_flag == false);
  assert(tail.tag5.counter == 7);
  for (const auto& descriptor : tail.tag5.descriptors) {
    assert(descriptor.alternative == Alternative::none);
  }
  assert(tail.tag6 == 0x56);
  assert(tail.tag7 == 0);
  assert(!tail.tag8);
  assert(tail.tag9 && !std::signbit(*tail.tag9));
  assert(tail.shop && tail.shop->offers[0].descriptor.type == 1);
  assert(tail.tag11 == 7.0);
  assert(tail.tag12 == 888);
  assert(!tail.tag13);
  assert(!tail.tag14);
  assert(tail.settings_payload);
  assert((tail.settings_payload->bytes == std::vector{std::byte{4}}));
  assert(!tail.tag16);
}

void unknown_tags_do_not_skip_length_prefixed_data() {
  auto bytes = fixed_bytes();
  std::uint32_t current = 0;
  append_tag(bytes, current, 17);
  bytes.insert(bytes.end(), {1, 0x7f, 0x7e});
  const auto result = observe(bytes);
  assert(result.profile);
  assert(result.cursor == bytes.size() - 2);
  assert(result.remaining == 2);
  assert(!result.failed);
  assert(!result.profile->extensions.tag3_flag);
  assert(!result.profile->extensions.settings_payload);

  bytes = fixed_bytes();
  current = 0;
  append_tag(bytes, current, 17);
  append_tag(bytes, current, 0);
  append_extension(bytes, current, 7, {0x81, 1});
  bytes.push_back(1);
  const auto wrapped = observe(bytes);
  assert(wrapped.profile && wrapped.profile->extensions.tag7 == 129);
  assert(wrapped.cursor == bytes.size());
  assert(!wrapped.failed);
}

void bounded_masks_short_data_and_unsigned_counts_keep_fallbacks() {
  const auto short_bits = one_extension(1, Bytes{0xfe, 0xab});
  const auto& bitset = short_bits.profile->extensions.tag1_bitset;
  assert(bitset[0] == 0xfe && bitset[1] == 0xab);
  assert(std::all_of(bitset.begin() + 2, bitset.end(),
                     [](auto value) { return value == 0; }));
  const auto empty_gallery = one_extension(2, Bytes{});
  assert(std::all_of(empty_gallery.profile->extensions.gallery.mask.begin(),
                     empty_gallery.profile->extensions.gallery.mask.end(),
                     [](auto value) { return value == 0; }));
  const auto partial = one_extension(2, Bytes{1, 3, 0xff, 0x81});
  assert(partial.profile->extensions.gallery.mask[0] == 3);
  assert(partial.profile->extensions.gallery.counts[0] == 255);
  assert(partial.profile->extensions.gallery.counts[1] == 0);

  Bytes oversized_mask{90};
  oversized_mask.resize(91, 0);
  oversized_mask[1] = 1;
  oversized_mask[86] = 0xff;
  append_unsigned(oversized_mask, std::uint64_t{1} << 63);
  const auto oversized = one_extension(2, oversized_mask);
  assert(oversized.profile->extensions.gallery.counts[0] ==
         std::uint64_t{1} << 63);
  assert(oversized.profile->extensions.gallery.mask[84] == 0);
  for (const auto count : {0u, 1u, 2u, 3u}) {
    const Bytes payload{0x34, 0x12, 0xab};
    const auto result = one_extension(6, std::span(payload).first(count));
    assert(result.profile->extensions.tag6 ==
           (count > 1 ? 0x1234 : count ? 0x34 : 0));
  }
  for (const auto tag : {7u, 12u}) {
    const auto empty = one_extension(tag, Bytes{});
    const auto partial_integer = one_extension(tag, Bytes{0xff, 0x81});
    assert((tag == 7 ? empty.profile->extensions.tag7
                     : empty.profile->extensions.tag12) == 0);
    assert((tag == 7 ? partial_integer.profile->extensions.tag7
                     : partial_integer.profile->extensions.tag12) == 255);
  }
}

std::optional<double> optional_value(const HomeProfile& profile,
                                    std::uint32_t tag) {
  switch (tag) {
    case 8:
      return profile.extensions.tag8;
    case 9:
      return profile.extensions.tag9;
    case 11:
      return profile.extensions.tag11;
    default:
      return profile.extensions.tag13;
  }
}

void finite_optional_values_preserve_presence_and_negative_finite_values() {
  const std::array values{
      -123.5, -0.0, 0.0, 1.0, std::numeric_limits<double>::denorm_min(),
      std::nextafter(std::numeric_limits<double>::min(), 0.0),
      std::numeric_limits<double>::min(), -std::numeric_limits<double>::min(),
      std::numeric_limits<double>::max(),
      std::numeric_limits<double>::quiet_NaN(),
      std::numeric_limits<double>::infinity(),
      -std::numeric_limits<double>::infinity()};
  for (const auto tag : {8u, 9u, 11u, 13u}) {
    assert(!optional_value(*one_extension(tag, Bytes{}).profile, tag));
    assert(!optional_value(*one_extension(tag, Bytes{0xfe, 0xff}).profile, tag));
    for (const auto value : values) {
      const auto payload = floating_payload(value);
      const auto result = one_extension(tag, payload);
      const auto actual = optional_value(*result.profile, tag);
      assert(actual);
      if (std::isfinite(value) &&
          std::abs(value) >= std::numeric_limits<double>::min()) {
        assert(std::bit_cast<std::uint64_t>(*actual) ==
               std::bit_cast<std::uint64_t>(value));
      } else {
        assert(*actual == 0.0 && !std::signbit(*actual));
      }
    }
    const auto full = floating_payload(123.0);
    for (std::size_t count = 1; count < full.size(); ++count) {
      const auto result = one_extension(tag, std::span(full).first(count));
      const auto actual = optional_value(*result.profile, tag);
      assert(actual && *actual == 0.0);
    }
  }
}

void descriptor_domains_and_shop_alternatives_are_typed() {
  const auto descriptor = one_extension(5, Bytes{
      0, 7, 1, 85, 0, 2, 84, 10, 1, 0, 2, 0xff, 0x00, 9});
  const auto& values = descriptor.profile->extensions.tag5.descriptors;
  assert(values[0].alternative == Alternative::first);
  assert(values[0].descriptor.type == 0);
  assert(values[1].alternative == Alternative::second);
  assert(values[1].descriptor.type == 0);
  assert(values[2].alternative == Alternative::first);
  assert(values[2].descriptor.type == 0);
  assert(values[3].alternative == Alternative::second);
  assert(values[3].descriptor.type == 0);

  auto bytes = fixed_bytes();
  std::uint32_t current = 0;
  append_extension(bytes, current, 10, shop_payload());
  append_extension(bytes, current, 10, shop_payload(1, 21));
  append_extension(bytes, current, 10, {0xff, 0xff, 0xff, 0xff, 0x0f});
  bytes.push_back(1);
  auto result = observe(bytes);
  assert(result.profile && result.profile->extensions.shop);
  assert(result.profile->extensions.shop->offers[0].descriptor.type == 21);
  assert(result.profile->extensions.shop->offers[9].descriptor.type == 30);
  bytes.pop_back();
  append_extension(bytes, current, 10, {0});
  bytes.push_back(1);
  result = observe(bytes);
  assert(result.profile && !result.profile->extensions.shop);

  const auto partial_shop = one_extension(10, Bytes{1, 118, 9, 0xff, 0x81});
  assert(partial_shop.profile->extensions.shop);
  assert(partial_shop.profile->extensions.shop->offers[0].descriptor.type == 118);
  assert(partial_shop.profile->extensions.shop->offers[0].descriptor.rarity == 9);
  assert(partial_shop.profile->extensions.shop->offers[0].quantity == 255);
  for (std::size_t index = 1; index < 10; ++index) {
    assert(partial_shop.profile->extensions.shop->offers[index].descriptor.type ==
           0);
    assert(partial_shop.profile->extensions.shop->offers[index].quantity == 0);
  }
  const auto zero_shop = one_extension(10, Bytes{1});
  assert(zero_shop.profile->extensions.shop);
  const auto invalid_shop = one_extension(10, Bytes{2});
  assert(!invalid_shop.profile->extensions.shop);
  const auto invalid_petal = one_extension(10, Bytes{1, 119, 0, 1});
  assert(invalid_petal.profile->extensions.shop);
  assert(invalid_petal.profile->extensions.shop->offers[0].descriptor.type == 0);
  const auto oversized_quantity = one_extension(
      10, Bytes{1, 1, 0, 0xff, 0xff, 0xff, 0xff, 0x7f, 2, 1, 3});
  assert(oversized_quantity.profile->extensions.shop);
  assert(oversized_quantity.profile->extensions.shop->offers[0].quantity == 255);
  assert(oversized_quantity.profile->extensions.shop->offers[1].descriptor.type ==
         2);
  assert(oversized_quantity.profile->extensions.shop->offers[1].quantity == 3);
  const auto fifth_type_byte_is_discarded = one_extension(
      10, Bytes{1, 0x81, 0x80, 0x80, 0x80, 0xff, 9, 4});
  assert(fifth_type_byte_is_discarded.profile->extensions.shop);
  assert(fifth_type_byte_is_discarded.profile->extensions.shop->offers[0]
             .descriptor.type == 1);
  assert(fifth_type_byte_is_discarded.profile->extensions.shop->offers[0]
             .descriptor.rarity == 9);
  assert(fifth_type_byte_is_discarded.profile->extensions.shop->offers[0]
             .quantity == 4);
}

void unsigned_optional_pair_and_settings_payload_keep_owned_boundaries() {
  for (const auto& bytes : {Bytes{}, Bytes{0}, Bytes{0xfe, 0xff}}) {
    assert(!one_extension(14, bytes).profile->extensions.tag14);
  }
  const auto short_pair = one_extension(14, Bytes{0xff, 0xff, 0x81});
  assert(short_pair.profile->extensions.tag14);
  assert(short_pair.profile->extensions.tag14->unsigned_counter == 255);
  assert(short_pair.profile->extensions.tag14->unsigned_value == 0);
  const auto missing_pair = one_extension(14, Bytes{1});
  assert(missing_pair.profile->extensions.tag14);
  assert(missing_pair.profile->extensions.tag14->unsigned_counter == 0);
  for (const auto size : {0u, 1u, 966u, 967u, 968u, 4096u}) {
    Bytes payload(size, 0xa5);
    auto result = one_extension(15, payload);
    assert(result.profile->extensions.settings_payload);
    assert(result.profile->extensions.settings_payload->bytes.size() == size);
    assert(std::all_of(result.profile->extensions.settings_payload->bytes.begin(),
                       result.profile->extensions.settings_payload->bytes.end(),
                       [](auto value) { return value == std::byte{0xa5}; }));
  }
}

void tag16_short_payloads_read_signed_groups_after_presence() {
  assert(!one_extension(16, Bytes{}).profile->extensions.tag16);
  assert(!one_extension(16, Bytes{0xfe, 0xff}).profile->extensions.tag16);
  const auto present_zero = one_extension(16, Bytes{1});
  assert(present_zero.profile->extensions.tag16);
  assert(present_zero.profile->extensions.tag16->finite_value == 0.0);
  assert(present_zero.profile->extensions.tag16->signed_counter == 0);
  const auto short_payload = one_extension(16, Bytes{1, 0x81, 1});
  assert(short_payload.profile->extensions.tag16);
  assert(short_payload.profile->extensions.tag16->finite_value == 0.0);
  assert(short_payload.profile->extensions.tag16->signed_counter == -65);
  for (const auto value :
       {std::numeric_limits<std::int64_t>::min(), std::int64_t{-65},
        std::int64_t{0}, std::numeric_limits<std::int64_t>::max()}) {
    auto payload = floating_payload(std::numeric_limits<double>::quiet_NaN());
    append_signed(payload, value);
    const auto result = one_extension(16, payload);
    assert(result.profile->extensions.tag16);
    assert(result.profile->extensions.tag16->finite_value == 0.0);
    assert(!std::signbit(result.profile->extensions.tag16->finite_value));
    assert(result.profile->extensions.tag16->signed_counter == value);
  }
  auto payload = floating_payload(25.0);
  Bytes encoded;
  append_signed(encoded, std::numeric_limits<std::int64_t>::min());
  for (std::size_t count = 0; count <= encoded.size(); ++count) {
    auto partial = payload;
    partial.insert(partial.end(), encoded.begin(), encoded.begin() + count);
    const auto result = one_extension(16, partial);
    const auto& value = *result.profile->extensions.tag16;
    assert(value.finite_value == 25.0);
    const auto expected =
        count == encoded.size() ? std::numeric_limits<std::int64_t>::min()
        : count ? -(std::int64_t{1} << (count * 7 - 1)) : 0;
    assert(value.signed_counter == expected);
  }
}

void malformed_lengths_truncation_and_entry_gates_do_not_reject_profiles() {
  const auto fixed = fixed_bytes();
  const auto without_extensions = observe(fixed);
  assert(without_extensions.profile);
  assert(without_extensions.cursor == fixed.size());
  assert(!without_extensions.failed);
  const auto minimal = observe(Bytes{12, 0});
  assert(minimal.profile && minimal.profile->fixed.header.public_handle.empty());
  assert(minimal.failed && minimal.cursor == 2);
  for (const auto& bytes :
       {Bytes{}, Bytes{11, 0}, Bytes{12}, Bytes{12, 'a'}}) {
    assert(!observe(bytes).profile);
  }

  for (const auto tag : {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u,
                         12u, 13u, 14u, 15u, 16u}) {
    auto bytes = fixed;
    std::uint32_t current = 0;
    append_tag(bytes, current, tag);
    append_unsigned(bytes, std::numeric_limits<std::uint32_t>::max());
    bytes.insert(bytes.end(), {0xff, 0x81});
    const auto result = observe(bytes);
    assert(result.profile);
    assert_fixed(*result.profile);
    assert(result.cursor == bytes.size());
    assert(result.bit_cursor == 0);
    assert(result.remaining == 0);
    assert(result.failed);
  }

  auto bytes = fixed;
  std::uint32_t current = 0;
  append_tag(bytes, current, 6);
  bytes.insert(bytes.end(), {0x80, 0x80, 0x80, 0x80, 0xff, 0x34, 0x12});
  const auto oversized_length = observe(bytes);
  assert(oversized_length.profile);
  assert(oversized_length.profile->extensions.tag6 == 0x1234);
  assert(oversized_length.cursor == bytes.size());
  assert(oversized_length.failed);

  bytes = fixed;
  current = 0;
  append_extension(bytes, current, 6, {0x34, 0x12, 0xcc, 0xdd});
  append_extension(bytes, current, 7, {0xac, 2, 0xee});
  bytes.push_back(1);
  const auto boundary = bytes.size();
  bytes.insert(bytes.end(), {0xff, 0xff});
  const auto terminated = observe(bytes);
  assert(terminated.profile);
  assert(terminated.profile->extensions.tag6 == 0x1234);
  assert(terminated.profile->extensions.tag7 == 300);
  assert(terminated.cursor == boundary);
  assert(terminated.remaining == 2);
  assert(!terminated.failed);

  for (std::uint32_t bits = 1; bits < 8; ++bits) {
    auto aligned = Bytes{0xaa};
    aligned.insert(aligned.end(), fixed.begin(), fixed.end());
    aligned.push_back(1);
    const auto result = observe(aligned, 0, bits);
    assert(result.profile);
    assert_fixed(*result.profile);
    assert(result.cursor == aligned.size());
    assert(!result.failed);
  }
}

}  // namespace

int main() {
  complete_profile_has_owned_typed_values();
  duplicate_tags_replace_or_update_by_native_branch();
  unknown_tags_do_not_skip_length_prefixed_data();
  bounded_masks_short_data_and_unsigned_counts_keep_fallbacks();
  finite_optional_values_preserve_presence_and_negative_finite_values();
  descriptor_domains_and_shop_alternatives_are_typed();
  unsigned_optional_pair_and_settings_payload_keep_owned_boundaries();
  tag16_short_payloads_read_signed_groups_after_presence();
  malformed_lengths_truncation_and_entry_gates_do_not_reject_profiles();
}
