#include "world/map_resource.hpp"

namespace florr::client::world {
namespace {

constexpr std::array<MapResourceDefinition, map_resource_kind_count> definitions{{
    {"training_grounds", 30, 45, 512, 512, true},
    {"garden", 121, 121, 512, 512, false},
    {"desert", 121, 121, 512, 512, false},
    {"ocean", 121, 121, 512, 512, false},
    {"jungle", 121, 121, 512, 512, false},
    {"a", 30, 30, 512, 512, false},
    {"b", 30, 30, 512, 512, false},
    {"ant_hell", 123, 123, 512, 512, true},
    {"ant_hole1", 17, 17, 512, 512, true},
    {"ant_hole2", 17, 17, 512, 512, true},
    {"ant_hole3", 10, 10, 512, 512, true},
    {"ant_hole4", 7, 7, 512, 512, true},
    {"ant_hole5", 6, 6, 512, 512, true},
    {"pvp1", 30, 30, 512, 512, false},
    {"pvp2", 30, 30, 512, 512, false},
    {"pvp3", 30, 30, 512, 512, false},
    {"hel", 90, 90, 512, 512, true},
    {"sewers", 90, 90, 512, 512, true},
    {"worm", 12, 12, 512, 512, true},
    {"factory", 90, 90, 512, 512, false},
    {"pyramid", 63, 63, 512, 512, false},
    {"crystal_room", 6, 7, 512, 512, true},
    {"br/main", 50, 51, 512, 512, true},
    {"br/ant_hell", 30, 30, 512, 512, true},
    {"br/factory", 20, 20, 512, 512, false},
    {"br/hel", 40, 40, 512, 512, true},
    {"br/ocean", 20, 20, 512, 512, true},
    {"br/sewers", 30, 30, 512, 512, true},
    {"br/pyramid", 23, 23, 512, 512, false},
    {"br/victory", 8, 8, 512, 512, true},
}};

}  // namespace

std::optional<MapResourceDefinition> map_resource_definition(std::uint16_t resource_kind) noexcept {
  if (resource_kind >= definitions.size()) {
    return std::nullopt;
  }
  return definitions[resource_kind];
}

CameraMapResource camera_map_resource(const MapResourceDefinition& definition) noexcept {
  return {
      .extents = {definition.columns, definition.tile_width, definition.rows,
                  definition.tile_height},
      .bounds_disabled = definition.repeat_border,
  };
}

std::shared_ptr<const MapResourceDescriptor>
MapResourceDescriptorCache::resolve(MapResourceKey key) {
  const auto definition = map_resource_definition(key.resource_kind);
  if (!definition) {
    return {};
  }
  auto& entry = entries_[key.resource_kind];
  if (entry.seed == key.seed) {
    if (auto resource = entry.resource.lock()) {
      return resource;
    }
  }
  auto resource =
      std::make_shared<const MapResourceDescriptor>(MapResourceDescriptor{key, *definition});
  entry.seed = key.seed;
  entry.resource = resource;
  return resource;
}

void MapResourceDescriptorOwner::replace(MapResourceKey key) noexcept {
  resource_.reset();
  key_ = key;
}

const MapResourceDescriptor*
MapResourceDescriptorOwner::resolve(MapResourceDescriptorCache& cache) {
  if (!resource_ && key_.resource_kind != absent_map_resource) {
    resource_ = cache.resolve(key_);
  }
  return resource_.get();
}

bool MapResourcePool::install(MapIdentity identity) {
  if (identity.entity_handle < (1u << 15)) {
    return false;
  }
  const auto slot = identity.entity_handle & 32767u;
  if (slot >= slots_.size()) {
    slots_.resize(slot + 1);
  }
  auto& value = slots_[slot];
  if (value) {
    return value->identity == identity;
  }
  value.emplace(Entry{identity, {}, dense_.size()});
  dense_.push_back(identity);
  return true;
}

bool MapResourcePool::replace(MapIdentity identity, MapResourceKey key) {
  if (!install(identity)) {
    return false;
  }
  entry(identity)->resource.replace(key);
  return true;
}

bool MapResourcePool::remove(MapIdentity identity) noexcept {
  const auto current = entry(identity);
  if (!current) {
    return false;
  }
  const auto index = current->dense_index;
  const auto last = dense_.back();
  dense_[index] = last;
  entry(last)->dense_index = index;
  dense_.pop_back();
  slots_[identity.entity_handle & 32767u].reset();
  return true;
}

void MapResourcePool::reset() noexcept {
  slots_.clear();
  dense_.clear();
}

std::optional<MapIdentity> MapResourcePool::first_identity() const noexcept {
  return dense_.empty() ? std::nullopt : std::optional{dense_.front()};
}

std::optional<MapResourceKey> MapResourcePool::key(MapIdentity identity) const noexcept {
  const auto current = entry(identity);
  return current ? std::optional{current->resource.key()} : std::nullopt;
}

const MapResourceDescriptor* MapResourcePool::resolved(MapIdentity identity) const noexcept {
  const auto current = entry(identity);
  return current ? current->resource.resolved() : nullptr;
}

const MapResourceDescriptor* MapResourcePool::resolve(MapIdentity identity,
                                                      MapResourceDescriptorCache& cache) {
  const auto current = entry(identity);
  return current ? current->resource.resolve(cache) : nullptr;
}

MapResourcePool::Entry* MapResourcePool::entry(MapIdentity identity) noexcept {
  const auto slot = identity.entity_handle & 32767u;
  if (identity.entity_handle < (1u << 15) || slot >= slots_.size()) {
    return nullptr;
  }
  auto& value = slots_[slot];
  return value && value->identity == identity ? &*value : nullptr;
}

const MapResourcePool::Entry* MapResourcePool::entry(MapIdentity identity) const noexcept {
  const auto slot = identity.entity_handle & 32767u;
  if (identity.entity_handle < (1u << 15) || slot >= slots_.size()) {
    return nullptr;
  }
  const auto& value = slots_[slot];
  return value && value->identity == identity ? &*value : nullptr;
}

}  // namespace florr::client::world
