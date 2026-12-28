#include "world/world_state.hpp"

#include <algorithm>

namespace florr::client::world {
namespace {

bool valid_current(const WorldState& world,
                   std::optional<EntityHandle> handle) noexcept {
  return handle && world.contains(*handle);
}

}  // namespace

void queue_transform_update(
    TransformState& transform, net::WorldTransformField field,
    const net::WorldTransformState& state) noexcept {
  switch (field) {
    case net::WorldTransformField::x:
      transform.animation.pending_x = state.x;
      break;
    case net::WorldTransformField::y:
      transform.animation.pending_y = state.y;
      break;
    case net::WorldTransformField::angle:
      transform.animation.pending_angle = state.angle;
      break;
  }
  transform.resolved = false;
}

net::WorldTransformObserver observe_transform_changes(
    TransformState& transform) noexcept {
  return {.context = &transform,
          .on_change = [](void* context, net::WorldTransformField field,
                          const net::WorldTransformState& state) noexcept {
            queue_transform_update(*static_cast<TransformState*>(context),
                                   field, state);
          }};
}

void queue_radius_update(EntityState::RadiusComponent& radius,
                         const net::WorldRadiusState& state) noexcept {
  radius.animation.target = state.radius;
  radius.pending = state.radius;
  ++radius.update_serial;
}

net::WorldRadiusObserver observe_radius_changes(
    EntityState::RadiusComponent& radius) noexcept {
  return {.context = &radius,
          .on_update = [](void* context, net::WorldRadiusField field,
                          const net::WorldRadiusState& state) noexcept {
            if (field == net::WorldRadiusField::radius) {
              queue_radius_update(
                  *static_cast<EntityState::RadiusComponent*>(context), state);
            }
          }};
}

void WorldState::reset() noexcept {
  entities_.clear();
  web_components_.clear();
  web_tick_ = 0;
  primary_.reset();
  selection_.clear();
  collection_.clear();
  groups_.fill(std::nullopt);
  group_active_.fill(false);
  current_map_.reset();
  map_ready_ = false;
}

WorldMutation WorldState::install(EntityHandle handle) noexcept {
  if (!handle.valid()) return WorldMutation::rejected;
  const auto index = static_cast<std::size_t>(handle.slot());
  if (entities_.size() <= index) entities_.resize(index + 1);
  auto& entry = entities_[index];
  if (entry && entry->handle == handle) return WorldMutation::ignored;
  if (entry) {
    detach_web(*entry);
    clear_references(entry->handle);
  }
  entry = EntityState{.handle = handle};
  return WorldMutation::installed;
}

WorldMutation WorldState::install_player(EntityHandle handle,
                                         net::PlayerByteState state,
                                         std::optional<EntityHandle> owner) noexcept {
  const auto mutation = install(handle);
  if (mutation == WorldMutation::rejected) {
    return mutation;
  }
  auto* entity = resolve(handle);
  if (!entity) return WorldMutation::rejected;
  entity->player =
      EntityState::PlayerByteComponent{.owner = owner.value_or(handle),
                                       .state = state};
  return mutation == WorldMutation::ignored ? WorldMutation::updated : mutation;
}

WorldMutation WorldState::install_web(EntityHandle handle,
                                      std::uint8_t value) noexcept {
  if (!handle.valid()) return WorldMutation::rejected;
  auto* entity = resolve(handle);
  if (!entity) return WorldMutation::ignored;
  if (entity->web) {
    entity->web->value = value;
    return WorldMutation::updated;
  }
  if (web_tick_ == 0) web_tick_ = next_web_tick();
  const auto pool_index = web_components_.size();
  web_components_.push_back(handle);
  entity->web = EntityState::WebComponent{
      .animation = {},
      .value = value,
      // Every attachment consumed in one update packet shares its epoch.
      .attached_tick = web_tick_,
      .pool_index = pool_index,
  };
  return WorldMutation::installed;
}

WorldMutation WorldState::set_web_value(EntityHandle handle,
                                        std::uint8_t value) noexcept {
  return install_web(handle, value);
}

WorldMutation WorldState::remove_web(EntityHandle handle) noexcept {
  if (!handle.valid()) return WorldMutation::rejected;
  auto* entity = resolve(handle);
  if (!entity || !entity->web) return WorldMutation::ignored;
  detach_web(*entity);
  return WorldMutation::removed;
}

void WorldState::begin_web_update() noexcept {
  web_tick_ = next_web_tick();
}

bool WorldState::set_player_owner(EntityHandle handle,
                                  std::optional<EntityHandle> owner) noexcept {
  auto* entity = resolve(handle);
  if (!entity || !entity->player) return false;
  const auto next = owner.value_or(handle);
  if (!next.valid() || !contains(next)) return false;
  if (entity->player->owner == next) return false;
  entity->player->owner = next;
  return true;
}

WorldMutation WorldState::remove(EntityHandle handle) noexcept {
  const auto index = static_cast<std::size_t>(handle.slot());
  if (!handle.valid() || index >= entities_.size() || !entities_[index] ||
      entities_[index]->handle != handle) {
    return WorldMutation::ignored;
  }
  clear_references(handle);
  detach_web(*entities_[index]);
  entities_[index].reset();
  return WorldMutation::removed;
}

EntityState* WorldState::resolve(EntityHandle handle) noexcept {
  const auto index = static_cast<std::size_t>(handle.slot());
  if (!handle.valid() || index >= entities_.size() || !entities_[index] ||
      entities_[index]->handle != handle) {
    return nullptr;
  }
  return &*entities_[index];
}

const EntityState* WorldState::resolve(EntityHandle handle) const noexcept {
  const auto index = static_cast<std::size_t>(handle.slot());
  if (!handle.valid() || index >= entities_.size() || !entities_[index] ||
      entities_[index]->handle != handle) {
    return nullptr;
  }
  return &*entities_[index];
}

EntityState::WebComponent* WorldState::web(EntityHandle handle) noexcept {
  auto* entity = resolve(handle);
  return entity && entity->web ? &*entity->web : nullptr;
}

const EntityState::WebComponent* WorldState::web(
    EntityHandle handle) const noexcept {
  const auto* entity = resolve(handle);
  return entity && entity->web ? &*entity->web : nullptr;
}

EntityState::WebComponent* WorldState::web_for_draw(EntityHandle handle) noexcept {
  const auto index = static_cast<std::size_t>(handle.slot());
  if (!handle.valid() || index >= entities_.size() || !entities_[index] ||
      !entities_[index]->web) {
    return nullptr;
  }
  return &*entities_[index]->web;
}

std::uint8_t WorldState::web_value(EntityHandle handle) const noexcept {
  const auto* component = web(handle);
  return component ? component->value : 0;
}

std::optional<EntityHandle> WorldState::web_handle(
    std::size_t index) const noexcept {
  return index < web_components_.size()
             ? std::optional<EntityHandle>(web_components_[index])
             : std::nullopt;
}

std::size_t WorldState::entity_count() const noexcept {
  return static_cast<std::size_t>(
      std::count_if(entities_.begin(), entities_.end(),
                    [](const auto& value) { return value.has_value(); }));
}

template <typename Decode>
PlayerByteUpdate WorldState::apply_player(EntityHandle handle,
                                          net::PacketReader& reader,
                                          Decode decode) noexcept {
  auto* entity = resolve(handle);
  if (!entity) {
    return {.mutation = WorldMutation::ignored, .packet_failed = reader.failed()};
  }
  if (!entity->player) {
    entity->player =
        EntityState::PlayerByteComponent{.owner = entity->handle};
  }
  const auto unknown = decode(reader, entity->player->state);
  return {.mutation = WorldMutation::updated,
          .unknown_field = unknown,
          .packet_failed = reader.failed()};
}

PlayerByteUpdate WorldState::apply_player_prefix(EntityHandle handle,
                                                 net::PacketReader& reader) noexcept {
  return apply_player(handle, reader, [](net::PacketReader& input,
                                         net::PlayerByteState& state) {
    net::decode_player_byte_prefix(input, state);
    return std::uint32_t{};
  });
}

PlayerByteUpdate WorldState::apply_player_sparse(EntityHandle handle,
                                                 net::PacketReader& reader) noexcept {
  return apply_player(handle, reader, [](net::PacketReader& input,
                                         net::PlayerByteState& state) {
    return net::decode_player_byte_sparse(input, state);
  });
}

PlayerByteUpdate WorldState::apply_player_prefix(
    EntityHandle handle, std::span<const std::byte> packet) noexcept {
  net::PacketReader reader(packet);
  return apply_player_prefix(handle, reader);
}

PlayerByteUpdate WorldState::apply_player_sparse(
    EntityHandle handle, std::span<const std::byte> packet) noexcept {
  net::PacketReader reader(packet);
  return apply_player_sparse(handle, reader);
}

WorldVitalsUpdate WorldState::apply_vitals_sparse(
    EntityHandle handle, net::PacketReader& reader) noexcept {
  auto* entity = resolve(handle);
  if (!entity) {
    return {.mutation = WorldMutation::ignored, .packet_failed = reader.failed()};
  }
  if (!entity->vitals) entity->vitals.emplace();
  const auto unknown =
      net::decode_world_vitals_sparse(reader, entity->vitals->state);
  return {.mutation = WorldMutation::updated,
          .unknown_field = unknown,
          .packet_failed = reader.failed()};
}

WorldVitalsUpdate WorldState::apply_vitals_sparse(
    EntityHandle handle, std::span<const std::byte> packet) noexcept {
  net::PacketReader reader(packet);
  return apply_vitals_sparse(handle, reader);
}

RechargeUpdate WorldState::apply_recharge_sparse(
    EntityHandle handle, net::PacketReader& reader) noexcept {
  auto* entity = resolve(handle);
  if (!entity) {
    return {.mutation = WorldMutation::ignored, .packet_failed = reader.failed()};
  }
  if (!entity->recharge) entity->recharge.emplace();
  const auto unknown =
      net::decode_recharge_sparse(reader, entity->recharge->state);
  return {.mutation = WorldMutation::updated,
          .unknown_field = unknown,
          .packet_failed = reader.failed()};
}

RechargeUpdate WorldState::apply_recharge_sparse(
    EntityHandle handle, std::span<const std::byte> packet) noexcept {
  net::PacketReader reader(packet);
  return apply_recharge_sparse(handle, reader);
}

TransformUpdate WorldState::apply_transform_sparse(
    EntityHandle handle, net::PacketReader& reader) noexcept {
  auto* entity = resolve(handle);
  if (!entity) {
    return {.mutation = WorldMutation::ignored, .packet_failed = reader.failed()};
  }
  if (!entity->transform) entity->transform.emplace();
  auto& component = *entity->transform;
  const auto unknown = net::decode_transform_sparse(
      reader, component.state, observe_transform_changes(component.transform));
  return {.mutation = WorldMutation::updated,
          .unknown_field = unknown,
          .packet_failed = reader.failed()};
}

TransformUpdate WorldState::apply_transform_sparse(
    EntityHandle handle, std::span<const std::byte> packet) noexcept {
  net::PacketReader reader(packet);
  return apply_transform_sparse(handle, reader);
}

RadiusUpdate WorldState::apply_radius_sparse(
    EntityHandle handle, net::PacketReader& reader) noexcept {
  auto* entity = resolve(handle);
  if (!entity) {
    return {.mutation = WorldMutation::ignored, .packet_failed = reader.failed()};
  }
  if (!entity->radius) entity->radius.emplace();
  const auto unknown = net::decode_radius_sparse(
      reader, entity->radius->state, observe_radius_changes(*entity->radius));
  return {.mutation = WorldMutation::updated,
          .unknown_field = unknown,
          .packet_failed = reader.failed()};
}

RadiusUpdate WorldState::apply_radius_sparse(
    EntityHandle handle, std::span<const std::byte> packet) noexcept {
  net::PacketReader reader(packet);
  return apply_radius_sparse(handle, reader);
}

StyleUpdate WorldState::apply_style_sparse(
    EntityHandle handle, net::PacketReader& reader) noexcept {
  auto* entity = resolve(handle);
  if (!entity) {
    return {.mutation = WorldMutation::ignored, .packet_failed = reader.failed()};
  }
  if (!entity->style) entity->style.emplace();
  const auto unknown = net::decode_style_sparse(reader, entity->style->state);
  return {.mutation = WorldMutation::updated,
          .unknown_field = unknown,
          .packet_failed = reader.failed()};
}

StyleUpdate WorldState::apply_style_sparse(
    EntityHandle handle, std::span<const std::byte> packet) noexcept {
  net::PacketReader reader(packet);
  return apply_style_sparse(handle, reader);
}

bool WorldState::set_primary(std::optional<EntityHandle> handle) noexcept {
  if (!valid_current(*this, handle)) handle.reset();
  if (primary_ == handle) return false;
  primary_ = handle;
  return true;
}

bool WorldState::set_selection(std::optional<EntityHandle> primary,
                               std::span<const EntityHandle> handles) noexcept {
  if (!valid_current(*this, primary)) primary.reset();
  std::vector<EntityHandle> next;
  next.reserve(handles.size());
  for (const auto handle : handles) {
    if (contains(handle) &&
        std::find(next.begin(), next.end(), handle) == next.end()) {
      next.push_back(handle);
    }
  }
  const bool changed = primary_ != primary || selection_ != next;
  primary_ = primary;
  selection_ = std::move(next);
  return changed;
}

bool WorldState::set_collection(
    std::span<const EntityHandle> handles) noexcept {
  std::vector<EntityHandle> next;
  next.reserve(handles.size());
  for (const auto handle : handles) {
    if (contains(handle) &&
        std::find(next.begin(), next.end(), handle) == next.end()) {
      next.push_back(handle);
    }
  }
  if (collection_ == next) return false;
  collection_ = std::move(next);
  return true;
}

bool WorldState::set_group(std::size_t index, std::optional<EntityHandle> handle,
                           bool active) noexcept {
  if (index >= group_capacity) return false;
  if (!valid_current(*this, handle)) handle.reset();
  const bool next_active = active && handle.has_value();
  const bool changed =
      groups_[index] != handle || group_active_[index] != next_active;
  groups_[index] = handle;
  group_active_[index] = next_active;
  return changed;
}

bool WorldState::set_current_map(std::optional<EntityHandle> handle,
                                 bool ready) noexcept {
  if (!valid_current(*this, handle)) handle.reset();
  const bool next_ready = ready && handle.has_value();
  const bool changed = current_map_ != handle || map_ready_ != next_ready;
  current_map_ = handle;
  map_ready_ = next_ready;
  return changed;
}

bool WorldState::current_map_ready() const noexcept {
  return map_ready_ && current_map_ && contains(*current_map_);
}

std::optional<EntityHandle> WorldState::group(std::size_t index) const noexcept {
  return index < group_capacity ? groups_[index] : std::nullopt;
}

bool WorldState::group_active(std::size_t index) const noexcept {
  return index < group_capacity && group_active_[index] && groups_[index];
}

bool WorldState::selected(EntityHandle handle) const noexcept {
  return primary_ == handle ||
         std::find(selection_.begin(), selection_.end(), handle) !=
             selection_.end();
}

std::vector<EntityHandle> WorldState::frame_entities() const {
  std::vector<EntityHandle> result;
  const auto append = [&](EntityHandle handle) {
    if (contains(handle) &&
        std::find(result.begin(), result.end(), handle) == result.end()) {
      result.push_back(handle);
    }
  };
  for (const auto handle : collection_) append(handle);
  for (std::size_t index = 0; index < group_capacity; ++index) {
    if (group_active(index)) append(*groups_[index]);
  }
  if (primary_) append(*primary_);
  for (const auto handle : selection_) append(handle);
  return result;
}

void WorldState::clear_references(EntityHandle handle) noexcept {
  if (primary_ == handle) primary_.reset();
  if (current_map_ == handle) {
    current_map_.reset();
    map_ready_ = false;
  }
  selection_.erase(std::remove(selection_.begin(), selection_.end(), handle),
                   selection_.end());
  collection_.erase(std::remove(collection_.begin(), collection_.end(), handle),
                    collection_.end());
  for (std::size_t index = 0; index < group_capacity; ++index) {
    if (groups_[index] == handle) {
      groups_[index].reset();
      group_active_[index] = false;
    }
  }
}

bool WorldState::retained(EntityHandle handle) const noexcept {
  return primary_ == handle || selected(handle) ||
         std::find(collection_.begin(), collection_.end(), handle) !=
             collection_.end();
}

void WorldState::detach_web(EntityState& entity) noexcept {
  if (!entity.web) return;
  const auto index = entity.web->pool_index;
  if (index < web_components_.size() &&
      web_components_[index] == entity.handle) {
    const auto moved = web_components_.back();
    web_components_[index] = moved;
    web_components_.pop_back();
    if (moved != entity.handle) {
      if (auto* replacement = resolve(moved); replacement && replacement->web) {
        replacement->web->pool_index = index;
      }
    }
  } else {
    const auto found =
        std::find(web_components_.begin(), web_components_.end(), entity.handle);
    if (found != web_components_.end()) {
      const auto moved = web_components_.back();
      const auto found_index =
          static_cast<std::size_t>(found - web_components_.begin());
      *found = moved;
      web_components_.pop_back();
      if (moved != entity.handle) {
        if (auto* replacement = resolve(moved); replacement && replacement->web) {
          replacement->web->pool_index = found_index;
        }
      }
    }
  }
  entity.web.reset();
}

std::uint32_t WorldState::next_web_tick() noexcept {
  ++web_tick_;
  if (web_tick_ == 0) ++web_tick_;
  return web_tick_;
}

}  // namespace florr::client::world
