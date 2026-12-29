#include "home_profile.hpp"

#include "packet_reader.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace florr::client::net {

namespace {

std::optional<std::string> read_public_handle(PacketReader& reader) {
  const auto start = reader.cursor();
  const auto handle = reader.read_cstring();
  const auto consumed = static_cast<std::uint64_t>(reader.cursor()) - start;
  if (consumed != static_cast<std::uint64_t>(handle.size()) + 1) {
    return std::nullopt;
  }
  return std::string(handle);
}

std::vector<std::byte> read_bounded_payload(PacketReader& reader) {
  const auto declared = reader.read_varuint32();
  const auto actual = std::min<std::size_t>(declared, reader.remaining());
  std::vector<std::byte> bytes(actual);
  for (auto& byte : bytes) {
    byte = static_cast<std::byte>(reader.read_byte());
  }
  if (actual < declared) {
    (void)reader.read_byte();
  }
  return bytes;
}

template <std::size_t Size>
std::array<std::uint8_t, Size> payload_prefix(std::span<const std::byte> bytes) {
  std::array<std::uint8_t, Size> result{};
  const auto count = std::min(Size, bytes.size());
  for (std::size_t index = 0; index < count; ++index) {
    result[index] = std::to_integer<std::uint8_t>(bytes[index]);
  }
  return result;
}

double read_normalized_float64(PacketReader& reader) {
  const auto value = reader.read_float64();
  if (!std::isfinite(value) ||
      std::abs(value) < std::numeric_limits<double>::min()) {
    return 0.0;
  }
  return value;
}

std::optional<double> read_optional_float64(PacketReader& reader) {
  if (!reader.read_bit()) {
    return std::nullopt;
  }
  return read_normalized_float64(reader);
}

HomeProfileGallery read_gallery(PacketReader& reader) {
  HomeProfileGallery result;
  const auto mask = read_bounded_payload(reader);
  result.mask = payload_prefix<85>(mask);
  for (std::size_t index = 0; index < result.counts.size(); ++index) {
    if ((result.mask[index / 8] >> (index % 8)) & 1u) {
      result.counts[index] = reader.read_varuint64();
    }
  }
  return result;
}

void read_descriptor_union(PacketReader& reader,
                           HomeProfileDescriptorUnion& result) {
  const auto selector = reader.read_varuint32();
  if (!selector) {
    result = {};
  } else if (selector <= 2) {
    result.alternative =
        selector == 1 ? HomeProfileDescriptorUnion::Alternative::first
                      : HomeProfileDescriptorUnion::Alternative::second;
    result.descriptor = reader.read_mob_pair();
  }
}

HomeProfileDescriptorCounters read_descriptor_counters(PacketReader& reader) {
  (void)reader.read_varuint32();
  HomeProfileDescriptorCounters result;
  result.counter = reader.read_varuint32();
  for (auto& descriptor : result.descriptors) {
    read_descriptor_union(reader, descriptor);
  }
  return result;
}

void read_shop(PacketReader& reader, std::optional<HomeProfileShop>& result) {
  const auto selector = reader.read_varuint32();
  if (!selector) {
    result.reset();
  } else if (selector == 1) {
    HomeProfileShop shop;
    for (auto& offer : shop.offers) {
      offer.descriptor = reader.read_petal_pair();
      offer.quantity = static_cast<std::uint8_t>(reader.read_varuint32());
    }
    result = std::move(shop);
  }
}

void read_extension(std::uint32_t tag, PacketReader& reader,
                    HomeProfileExtensions& result) {
  // Unknown tags have no generic length or payload skip in the native reader.
  if (!tag || tag > 16) return;

  auto bytes = read_bounded_payload(reader);
  PacketReader payload(bytes);
  switch (tag) {
    case 1:
      result.tag1_bitset = payload_prefix<14>(bytes);
      break;
    case 2:
      result.gallery = read_gallery(payload);
      break;
    case 3:
      result.tag3_flag = payload.read_bit() != 0;
      break;
    case 4:
      break;
    case 5:
      result.tag5 = read_descriptor_counters(payload);
      break;
    case 6: {
      const auto prefix = payload_prefix<2>(bytes);
      result.tag6 = static_cast<std::uint16_t>(prefix[0]) |
                    (static_cast<std::uint16_t>(prefix[1]) << 8);
      break;
    }
    case 7:
      result.tag7 = payload.read_varuint32();
      break;
    case 8:
      result.tag8 = read_optional_float64(payload);
      break;
    case 9:
      result.tag9 = read_optional_float64(payload);
      break;
    case 10:
      read_shop(payload, result.shop);
      break;
    case 11:
      result.tag11 = read_optional_float64(payload);
      break;
    case 12:
      result.tag12 = payload.read_varuint32();
      break;
    case 13:
      result.tag13 = read_optional_float64(payload);
      break;
    case 14:
      if (payload.read_bit()) {
        HomeProfileTag14Value value;
        value.unsigned_counter = payload.read_varuint64();
        value.unsigned_value = payload.read_varuint32();
        result.tag14 = value;
      } else {
        result.tag14.reset();
      }
      break;
    case 15:
      result.settings_payload = HomeProfileSettingsPayload{std::move(bytes)};
      break;
    case 16:
      if (payload.read_bit()) {
        HomeProfileTag16Value value;
        value.finite_value = read_normalized_float64(payload);
        value.signed_counter = payload.read_varint64();
        result.tag16 = value;
      } else {
        result.tag16.reset();
      }
      break;
  }
}

}  // namespace

std::optional<HomeProfilePrefix> read_home_profile_prefix(PacketReader& reader) {
  // Original f2545; see docs/client/recovery/home-profile-evidence.md.
  constexpr std::uint32_t version = 12;
  if (reader.read_varuint32() != version) return std::nullopt;

  auto handle = read_public_handle(reader);
  if (!handle) return std::nullopt;
  return HomeProfilePrefix{std::move(*handle)};
}

std::optional<HomeProfileHeader> read_home_profile_header(PacketReader& reader) {
  // Original f2545; this boundary ends immediately before its 1190 counters.
  constexpr std::uint32_t version = 12;
  if (reader.read_varuint32() != version) return std::nullopt;

  auto public_handle = read_public_handle(reader);
  if (!public_handle) return std::nullopt;

  HomeProfileHeader result;
  result.public_handle = std::move(*public_handle);
  result.support_pin = std::string(reader.read_cstring());
  result.nickname = std::string(reader.read_cstring());
  if (reader.read_bit()) {
    result.ban_until = reader.read_varuint64();
  }
  result.flag_after_ban = reader.read_bit() != 0;
  result.first_signed_counter = reader.read_varint64();
  result.experience = reader.read_varint64();
  return result;
}

std::optional<HomeProfileFixedFields> read_home_profile_fixed_fields(
    PacketReader& reader) {
  auto header = read_home_profile_header(reader);
  if (!header) return std::nullopt;

  HomeProfileFixedFields result;
  result.header = std::move(*header);
  for (auto& counter : result.inventory_counters) {
    counter = reader.read_varuint32();
  }
  for (auto& byte : result.progress_bytes) {
    byte = reader.read_byte();
  }
  for (auto& flag : result.packed_flags) {
    flag = reader.read_bit() != 0;
  }
  result.signed_counter_after_progress = reader.read_varint64();
  (void)reader.read_varuint32();
  return result;
}

std::optional<HomeProfile> read_home_profile(PacketReader& reader) {
  auto fixed = read_home_profile_fixed_fields(reader);
  if (!fixed) return std::nullopt;

  std::optional<HomeProfile> result(std::in_place);
  result->fixed = std::move(*fixed);
  std::uint32_t tag = 0;
  while (reader.remaining()) {
    const auto delta = reader.read_sparse_delta();
    if (!delta) break;
    tag += delta;
    read_extension(tag, reader, result->extensions);
  }
  return result;
}

}  // namespace florr::client::net
