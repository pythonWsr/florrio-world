#include "settings_local_record.hpp"

#include <array>
#include <bit>
#include <cstdint>
#include <exception>
#include <limits>
#include <span>
#include <utility>

#include "../net/packet_reader.hpp"
#include "../net/packet_writer.hpp"
#include "../third_party/parallel_hashmap/phmap.h"

namespace florr::client::ui {
namespace {

constexpr std::string_view base64_alphabet =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

int base64_digit(unsigned char character) noexcept {
  if (character >= 'A' && character <= 'Z') return character - 'A';
  if (character >= 'a' && character <= 'z') return character - 'a' + 26;
  if (character >= '0' && character <= '9') return character - '0' + 52;
  if (character == '+' || character == '-') return 62;
  if (character == '/' || character == '_') return 63;
  return -1;
}

std::vector<std::byte> decode_record_base64(std::string_view encoded) {
  std::vector<std::byte> decoded;
  decoded.reserve(encoded.size() / 4 * 3 + 2);
  std::uint32_t pending{};
  unsigned bits{};
  for (const unsigned char character : encoded) {
    const int digit = base64_digit(character);
    if (digit < 0) break;
    pending = (pending << 6) | static_cast<unsigned>(digit);
    bits += 6;
    if (bits < 8) continue;
    bits -= 8;
    decoded.push_back(static_cast<std::byte>((pending >> bits) & 255u));
  }
  return decoded;
}

std::string encode_record_base64(std::span<const std::byte> bytes) {
  std::string encoded;
  const auto groups = bytes.size() / 3 + (bytes.size() % 3 != 0);
  if (groups > encoded.max_size() / 4) std::terminate();
  encoded.reserve(groups * 4);
  for (std::size_t index = 0; index < bytes.size(); index += 3) {
    const auto remaining = bytes.size() - index;
    const auto first = std::to_integer<unsigned>(bytes[index]);
    const auto second =
        remaining > 1 ? std::to_integer<unsigned>(bytes[index + 1]) : 0u;
    const auto third =
        remaining > 2 ? std::to_integer<unsigned>(bytes[index + 2]) : 0u;
    encoded.push_back(base64_alphabet[first >> 2]);
    encoded.push_back(base64_alphabet[((first & 3) << 4) | (second >> 4)]);
    encoded.push_back(remaining > 1
                          ? base64_alphabet[((second & 15) << 2) | (third >> 6)]
                          : '=');
    encoded.push_back(remaining > 2 ? base64_alphabet[third & 63] : '=');
  }
  return encoded;
}

}  // namespace

struct SettingsLocalRecordOwner::Favorites {
  phmap::flat_hash_set<std::string> values;

  Favorites() {
    values.reserve(1);
    values.emplace("");
  }
};

SettingsLocalRecordOwner::SettingsLocalRecordOwner()
    : favorites_(std::make_unique<Favorites>()) {}

SettingsLocalRecordOwner::~SettingsLocalRecordOwner() = default;

void SettingsLocalRecordOwner::reset_defaults() {
  favorites_ = std::make_unique<Favorites>();
}

SettingsLocalPreferences SettingsLocalRecordOwner::decode(
    std::string_view encoded) {
  const auto decoded = decode_record_base64(encoded);
  net::PacketReader reader(decoded);
  SettingsLocalPreferences preferences;
  preferences.quality = static_cast<std::uint8_t>(reader.read_varuint32());
  preferences.scale = reader.read_finite_float32();
  favorites_->values.clear();
  const auto count = reader.read_varuint32();
  favorites_->values.reserve(count);
  for (std::uint32_t index = 0; index < count; ++index)
    favorites_->values.emplace(reader.read_cstring());
  return preferences;
}

std::string SettingsLocalRecordOwner::encode(
    const SettingsLocalPreferences& preferences) const {
  std::vector<std::byte> bytes;
  std::size_t byte_count = 14;
  if (favorites_->values.size() > std::numeric_limits<std::uint32_t>::max())
    std::terminate();
  for (const auto& favorite : favorites_->values) {
    if (favorite.size() >= bytes.max_size() - byte_count) std::terminate();
    byte_count += favorite.size() + 1;
  }
  bytes.resize(byte_count);
  net::PacketWriter writer(bytes);
  writer.write_varuint32(preferences.quality);
  const auto bits = std::bit_cast<std::uint32_t>(preferences.scale);
  const std::array scale{
      static_cast<std::byte>(bits), static_cast<std::byte>(bits >> 8),
      static_cast<std::byte>(bits >> 16), static_cast<std::byte>(bits >> 24)};
  writer.write_bytes(scale);
  writer.write_varuint32(
      static_cast<std::uint32_t>(favorites_->values.size()));
  for (const auto& favorite : favorites_->values) writer.write_cstring(favorite);
  if (writer.failed()) std::terminate();
  return encode_record_base64(writer.bytes());
}

SettingsLocalRecordCodec SettingsLocalRecordOwner::codec() noexcept {
  return {
      this,
      [](void* context, std::string_view encoded) {
        return static_cast<SettingsLocalRecordOwner*>(context)->decode(encoded);
      },
      [](void* context, const SettingsLocalPreferences& preferences) {
        return static_cast<SettingsLocalRecordOwner*>(context)->encode(preferences);
      }};
}

std::size_t SettingsLocalRecordOwner::favorite_count() const noexcept {
  return favorites_->values.size();
}

bool SettingsLocalRecordOwner::contains_favorite(std::string_view value) const {
  return favorites_->values.contains(value);
}

std::vector<std::string> SettingsLocalRecordOwner::favorite_values() const {
  return {favorites_->values.begin(), favorites_->values.end()};
}

}  // namespace florr::client::ui
