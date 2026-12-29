#pragma once

#include "net/packet_reader.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace florr::client::net {

struct WorldViewMobSource {
  std::uint8_t type{};
  std::uint8_t rarity{};

  bool operator==(const WorldViewMobSource&) const = default;
};

struct WorldViewSpecialSource {
  std::uint8_t code{};

  bool operator==(const WorldViewSpecialSource&) const = default;
};

using WorldViewDeathSource =
    std::variant<std::string, WorldViewMobSource, WorldViewSpecialSource>;

struct WorldViewGuildInvite {
  std::string tag;
  std::string name;

  bool operator==(const WorldViewGuildInvite&) const = default;
};

struct WorldViewState {
  std::uint32_t follow_handle{};
  WorldViewDeathSource death_source;
  std::optional<std::string> squad_inviter;
  float camera_x{};
  std::vector<std::uint32_t> referenced_entities;
  std::optional<WorldViewGuildInvite> guild_invite;
  float camera_y{};
  float zoom{1};
  std::uint8_t flags{};

  bool operator==(const WorldViewState&) const = default;
};

enum class WorldViewField {
  follow,
  death_source,
  squad_inviter,
  camera_x,
  referenced_entities,
  guild_invite,
  camera_y,
  zoom,
  flags,
};

enum class WorldViewUpdateMode { full, sparse };

struct WorldViewObserver {
  void* context{};
  void (*on_update)(void*, WorldViewField, const WorldViewState&,
                    WorldViewUpdateMode) noexcept{};

  void notify(WorldViewField field, const WorldViewState& state,
              WorldViewUpdateMode mode) const noexcept {
    if (on_update) on_update(context, field, state, mode);
  }
};

enum class WorldViewDecodeStatus {
  complete,
  unknown_field,
  reference_limit,
  invalid_reference_index,
};

struct WorldViewDecodeResult {
  WorldViewDecodeStatus status{WorldViewDecodeStatus::complete};
  std::uint32_t field{};

  [[nodiscard]] bool complete() const noexcept {
    return status == WorldViewDecodeStatus::complete;
  }
};

// Recovery-side allocation bound, not an inferred original-client limit.
inline constexpr std::size_t maximum_view_references = 65536;

// Camera observers run for every wire update, including repeated values.
// Full updates additionally identify the first-value initialization path.
[[nodiscard]] WorldViewDecodeResult decode_view_full(
    PacketReader& reader, WorldViewState& state,
    WorldViewObserver observer = {}) noexcept;
[[nodiscard]] WorldViewDecodeResult decode_view_field(
    PacketReader& reader, WorldViewState& state, std::uint32_t field,
    WorldViewObserver observer = {}) noexcept;
[[nodiscard]] WorldViewDecodeResult decode_view_sparse(
    PacketReader& reader, WorldViewState& state,
    WorldViewObserver observer = {}) noexcept;
void reset_world_view(WorldViewState& state) noexcept;

}  // namespace florr::client::net
