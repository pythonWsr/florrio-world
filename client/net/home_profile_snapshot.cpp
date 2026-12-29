#include "home_profile_snapshot.hpp"

#include <array>
#include <bit>
#include <cstdint>
#include <limits>
#include <span>

namespace florr::client::net {

namespace {

constexpr std::size_t unsigned64_capacity = 10;
constexpr std::size_t unsigned32_capacity = 5;
constexpr std::size_t descriptor_capacity = 3;
constexpr std::size_t gallery_payload_capacity =
    1 + 85 + 680 * unsigned64_capacity;
constexpr std::size_t descriptors_payload_capacity =
    1 + unsigned32_capacity + 4 * (1 + descriptor_capacity);
constexpr std::size_t shop_payload_capacity =
    1 + 10 * (descriptor_capacity + 2);
constexpr std::size_t final_optional_payload_capacity =
    1 + 8 + unsigned64_capacity;
constexpr std::size_t nonstring_capacity =
    home_profile_cache_build.size() + 1 + 1 + 3 + 2 +
    3 * unsigned64_capacity + 1190 * unsigned32_capacity + 142 + 1 +
    unsigned64_capacity + 1 +
    (1 + 1 + 14) + (1 + 2 + gallery_payload_capacity) +
    (1 + 1 + descriptors_payload_capacity) + (1 + 1 + 2) +
    (1 + 1 + unsigned32_capacity) + 4 * (1 + 1 + 9) +
    (1 + 1 + shop_payload_capacity) + (1 + 1 + unsigned32_capacity) +
    (1 + 1 + final_optional_payload_capacity) + 1;

bool write_varuint64(PacketWriter& writer, std::uint64_t value) noexcept {
  do {
    auto byte = static_cast<std::uint8_t>(value & 127u);
    value >>= 7;
    if (value) byte |= 128u;
    if (!writer.write_byte(byte)) return false;
  } while (value);
  return true;
}

bool write_varint64(PacketWriter& writer, std::int64_t value) noexcept {
  const auto bits = std::bit_cast<std::uint64_t>(value);
  return write_varuint64(writer, (bits << 1) ^ (0u - (bits >> 63)));
}

bool write_float64(PacketWriter& writer, double value) noexcept {
  const auto bits = std::bit_cast<std::uint64_t>(value);
  for (std::uint32_t shift = 0; shift < 64; shift += 8) {
    if (!writer.write_byte(static_cast<std::uint8_t>(bits >> shift))) {
      return false;
    }
  }
  return true;
}

bool write_bytes(PacketWriter& writer,
                 std::span<const std::byte> bytes) noexcept {
  for (const auto byte : bytes) {
    if (!writer.write_byte(std::to_integer<std::uint8_t>(byte))) return false;
  }
  return true;
}

template <std::size_t Size>
bool write_bytes(PacketWriter& writer,
                 const std::array<std::uint8_t, Size>& bytes) noexcept {
  for (const auto byte : bytes) {
    if (!writer.write_byte(byte)) return false;
  }
  return true;
}

bool write_field(PacketWriter& writer, std::uint32_t delta,
                 std::span<const std::byte> payload) noexcept {
  return writer.write_varuint32(delta ^ 1u) &&
         writer.write_varuint32(static_cast<std::uint32_t>(payload.size())) &&
         write_bytes(writer, payload);
}

bool write_unsigned_field(PacketWriter& writer, std::uint32_t value) noexcept {
  std::array<std::byte, unsigned32_capacity> bytes{};
  PacketWriter payload(bytes);
  return payload.write_varuint32(value) &&
         write_field(writer, 1, payload.bytes());
}

bool write_optional_float(PacketWriter& writer,
                          const std::optional<double>& value) noexcept {
  std::array<std::byte, 9> bytes{};
  PacketWriter payload(bytes);
  return payload.write_byte(value ? 1 : 0) &&
         (!value || write_float64(payload, *value)) &&
         write_field(writer, 1, payload.bytes());
}

bool write_gallery(PacketWriter& writer,
                   const HomeProfileGallery& gallery) noexcept {
  std::array<std::byte, gallery_payload_capacity> bytes{};
  PacketWriter payload(bytes);
  if (!payload.write_varuint32(static_cast<std::uint32_t>(gallery.mask.size())) ||
      !write_bytes(payload, gallery.mask)) {
    return false;
  }
  for (std::size_t index = 0; index < gallery.counts.size(); ++index) {
    if ((gallery.mask[index / 8] >> (index % 8)) & 1u) {
      if (!write_varuint64(payload, gallery.counts[index])) return false;
    }
  }
  return write_field(writer, 1, payload.bytes());
}

bool write_descriptor_counters(
    PacketWriter& writer, const HomeProfileDescriptorCounters& value) noexcept {
  std::array<std::byte, descriptors_payload_capacity> bytes{};
  PacketWriter payload(bytes);
  if (!payload.write_varuint32(1) ||
      !payload.write_varuint32(value.counter)) {
    return false;
  }
  for (const auto& descriptor : value.descriptors) {
    const auto alternative =
        static_cast<std::uint32_t>(descriptor.alternative);
    if (!payload.write_varuint32(alternative) ||
        (alternative &&
         !payload.write_type_rarity(descriptor.descriptor))) {
      return false;
    }
  }
  return write_field(writer, 3, payload.bytes());
}

bool write_shop(PacketWriter& writer,
                const std::optional<HomeProfileShop>& value) noexcept {
  std::array<std::byte, shop_payload_capacity> bytes{};
  PacketWriter payload(bytes);
  if (!payload.write_varuint32(value ? 1 : 0)) return false;
  if (value) {
    for (const auto& offer : value->offers) {
      if (!payload.write_type_rarity(offer.descriptor) ||
          !payload.write_varuint32(offer.quantity)) {
        return false;
      }
    }
  }
  return write_field(writer, 1, payload.bytes());
}

bool write_final_optional(
    PacketWriter& writer,
    const std::optional<HomeProfileTag16Value>& value) noexcept {
  std::array<std::byte, final_optional_payload_capacity> bytes{};
  PacketWriter payload(bytes);
  return payload.write_byte(value ? 1 : 0) &&
         (!value || (write_float64(payload, value->finite_value) &&
                     write_varint64(payload, value->signed_counter))) &&
         write_field(writer, 3, payload.bytes());
}

std::size_t cstring_length(std::string_view value) noexcept {
  const auto end = value.find('\0');
  return end == std::string_view::npos ? value.size() : end;
}

}  // namespace

std::optional<std::size_t> home_profile_cache_payload_capacity(
    const HomeProfile& profile) noexcept {
  auto capacity = nonstring_capacity;
  const auto& header = profile.fixed.header;
  for (const std::string_view value :
       {header.public_handle, header.support_pin, header.nickname}) {
    const auto length = cstring_length(value);
    if (length > std::numeric_limits<std::size_t>::max() - capacity) {
      return std::nullopt;
    }
    capacity += length;
  }
  return capacity;
}

bool write_home_profile_cache_payload(PacketWriter& writer,
                                     const HomeProfile& profile) noexcept {
  const auto& fixed = profile.fixed;
  const auto& header = fixed.header;
  if (!writer.write_cstring(home_profile_cache_build) ||
      !writer.write_varuint32(12) ||
      !writer.write_cstring(header.public_handle) ||
      !writer.write_cstring(header.support_pin) ||
      !writer.write_cstring(header.nickname)) {
    return false;
  }
  if (header.ban_until) {
    if (!writer.write_byte(1) ||
        !write_varuint64(writer, *header.ban_until) ||
        !writer.write_byte(header.flag_after_ban ? 1 : 0)) {
      return false;
    }
  } else if (!writer.write_byte(header.flag_after_ban ? 2 : 0)) {
    return false;
  }
  if (!write_varint64(writer, header.first_signed_counter) ||
      !write_varint64(writer, header.experience)) {
    return false;
  }
  for (const auto counter : fixed.inventory_counters) {
    if (!writer.write_varuint32(counter)) return false;
  }
  if (!write_bytes(writer, fixed.progress_bytes)) return false;
  std::uint8_t flags{};
  for (std::size_t index = 0; index < fixed.packed_flags.size(); ++index) {
    flags |= static_cast<std::uint8_t>(fixed.packed_flags[index]) << index;
  }
  if (!writer.write_byte(flags) ||
      !write_varint64(writer, fixed.signed_counter_after_progress) ||
      !writer.write_varuint32(0)) {
    return false;
  }

  const auto& extensions = profile.extensions;
  std::array<std::byte, 14> bitset{};
  for (std::size_t index = 0; index < bitset.size(); ++index) {
    bitset[index] = static_cast<std::byte>(extensions.tag1_bitset[index]);
  }
  const std::array<std::byte, 2> fixed_value{
      static_cast<std::byte>(extensions.tag6 & 255u),
      static_cast<std::byte>(extensions.tag6 >> 8)};
  return write_field(writer, 1, bitset) &&
         write_gallery(writer, extensions.gallery) &&
         write_descriptor_counters(writer, extensions.tag5) &&
         write_field(writer, 1, fixed_value) &&
         write_unsigned_field(writer, extensions.tag7) &&
         write_optional_float(writer, extensions.tag8) &&
         write_optional_float(writer, extensions.tag9) &&
         write_shop(writer, extensions.shop) &&
         write_optional_float(writer, extensions.tag11) &&
         write_unsigned_field(writer, extensions.tag12) &&
         write_optional_float(writer, extensions.tag13) &&
         write_final_optional(writer, extensions.tag16) &&
         writer.write_varuint32(1);
}

}  // namespace florr::client::net
