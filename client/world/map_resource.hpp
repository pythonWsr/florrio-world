#pragma once

#include "world/camera_map_owner.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace florr::client::world {

inline constexpr std::uint16_t absent_map_resource = 65535;
inline constexpr std::size_t map_resource_kind_count = 30;

struct MapResourceKey {
  std::uint16_t resource_kind{absent_map_resource};
  std::uint32_t seed{};

  constexpr bool operator==(const MapResourceKey&) const noexcept = default;
};

// Metadata only. Tile layers, objects and procedural contents have separate
// recovery obligations and are not represented by this descriptor.
struct MapResourceDefinition {
  std::string_view name;
  std::uint32_t columns{};
  std::uint32_t rows{};
  std::uint32_t tile_width{};
  std::uint32_t tile_height{};
  bool repeat_border{};

  constexpr bool operator==(const MapResourceDefinition&) const noexcept = default;
};

struct MapResourceDescriptor {
  MapResourceKey key;
  MapResourceDefinition definition;
};

[[nodiscard]] std::optional<MapResourceDefinition>
map_resource_definition(std::uint16_t resource_kind) noexcept;

[[nodiscard]] CameraMapResource
camera_map_resource(const MapResourceDefinition& definition) noexcept;

// One weak entry per kind, retaining only that kind's most recently resolved
// seed. An older component can still strongly own the preceding resource.
class MapResourceDescriptorCache {
 public:
  [[nodiscard]] std::shared_ptr<const MapResourceDescriptor> resolve(MapResourceKey key);

 private:
  struct Entry {
    std::uint32_t seed{};
    std::weak_ptr<const MapResourceDescriptor> resource;
  };
  std::array<Entry, map_resource_kind_count> entries_;
};

class MapResourceDescriptorOwner {
 public:
  [[nodiscard]] MapResourceKey key() const noexcept { return key_; }
  [[nodiscard]] const MapResourceDescriptor* resolved() const noexcept { return resource_.get(); }

  // A received resource field invalidates the component-local reference even
  // when the pair is unchanged; the weak cache may supply the same resource.
  void replace(MapResourceKey key) noexcept;
  [[nodiscard]] const MapResourceDescriptor* resolve(MapResourceDescriptorCache& cache);

 private:
  MapResourceKey key_;
  std::shared_ptr<const MapResourceDescriptor> resource_;
};

// Receives component lifecycle events using the world's resolved live identity,
// not an incoming record's possibly stale generation.
class MapResourcePool {
 public:
  [[nodiscard]] bool install(MapIdentity identity);
  [[nodiscard]] bool replace(MapIdentity identity, MapResourceKey key);
  [[nodiscard]] bool remove(MapIdentity identity) noexcept;
  void reset() noexcept;

  [[nodiscard]] std::span<const MapIdentity> identities() const noexcept { return dense_; }
  [[nodiscard]] std::optional<MapIdentity> first_identity() const noexcept;
  [[nodiscard]] std::optional<MapResourceKey> key(MapIdentity identity) const noexcept;
  [[nodiscard]] const MapResourceDescriptor* resolved(MapIdentity identity) const noexcept;
  [[nodiscard]] const MapResourceDescriptor* resolve(MapIdentity identity,
                                                     MapResourceDescriptorCache& cache);

 private:
  struct Entry {
    MapIdentity identity;
    MapResourceDescriptorOwner resource;
    std::size_t dense_index{};
  };

  [[nodiscard]] Entry* entry(MapIdentity identity) noexcept;
  [[nodiscard]] const Entry* entry(MapIdentity identity) const noexcept;

  std::vector<std::optional<Entry>> slots_;
  std::vector<MapIdentity> dense_;
};

}  // namespace florr::client::world
