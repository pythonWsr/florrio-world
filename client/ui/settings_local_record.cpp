#include "settings_local_record.hpp"

#include "core/base64_record.hpp"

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
  const auto decoded = core::decode_base64_record(encoded);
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
  return core::encode_base64_record(writer.bytes());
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
