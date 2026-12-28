#include "host/transform_abi.hpp"

#include "host/scalar_animation_abi.hpp"

#include <bit>
#include <optional>

namespace florr::client::host {
namespace {

struct TransformLayout {
  static constexpr std::uint32_t entity = 0;
  static constexpr std::uint32_t angle = 128;
  static constexpr std::uint32_t map_reference = 292;
  static constexpr std::uint32_t resolved = 352;
  static constexpr std::uint32_t world_x = 360;
  static constexpr std::uint32_t world_y = 368;
  static constexpr std::uint32_t world_angle = 376;
  static constexpr std::uint32_t independent_angle = 384;
};

struct EntityLayout {
  static constexpr std::uint32_t world = 0;
  static constexpr std::uint32_t handle = 28;
  static constexpr std::uint32_t map_flags = 58;
  static constexpr std::uint32_t parent_flags = 60;
  static constexpr std::uint32_t transform = 84;
  static constexpr std::uint32_t parent = 136;
};

struct WorldLayout {
  static constexpr std::uint32_t map_controls = 496;
  static constexpr std::uint32_t map_values = 500;
  static constexpr std::uint32_t map_mask = 508;
  static constexpr std::uint32_t map_count = 520;
  static constexpr std::uint32_t maps = 528;
  static constexpr std::uint32_t selected_count = 576;
  static constexpr std::uint32_t selected_values = 584;
  static constexpr std::uint32_t view_root = 1388;
};

struct SelectionLayout {
  static constexpr std::uint32_t entity = 12;
};

struct ViewLayout {
  static constexpr std::uint32_t offset_x = 26880;
  static constexpr std::uint32_t offset_y = 26884;
};

struct ReferenceLayout {
  static constexpr std::uint32_t target = 0;
  static constexpr std::uint32_t next = 4;
  static constexpr std::uint32_t previous = 8;
  static constexpr std::uint32_t owner_head = 4;
};

std::optional<world::TransformMapId> map_id(std::uint32_t value) noexcept {
  if (!value) return std::nullopt;
  return world::TransformMapId{value};
}

}  // namespace

std::uint32_t TransformBinding::map_for_reference(std::uint32_t entity) const noexcept {
  const auto handle = memory_.load<std::uint32_t>(entity, EntityLayout::handle);
  const auto folded = (handle & 32767) ^ (handle >> 15);
  auto hash = static_cast<std::uint64_t>(folded) * 3432918353;
  hash ^= hash >> 32;
  const auto fingerprint = (hash & 127) * 0x0101010101010101ull;
  auto probe = static_cast<std::uint32_t>(hash) >> 7;
  const auto world_address =
      memory_.load<std::uint32_t>(entity, EntityLayout::world);
  const auto values =
      memory_.load<std::uint32_t>(world_address, WorldLayout::map_values);
  const auto mask =
      memory_.load<std::uint32_t>(world_address, WorldLayout::map_mask);
  const auto controls =
      memory_.load<std::uint32_t>(world_address, WorldLayout::map_controls);
  std::uint32_t distance = 0;
  for (;;) {
    const auto group = probe & mask;
    const auto difference =
        memory_.load<std::uint64_t>(controls + group) ^ fingerprint;
    auto matches = (~difference & (difference - 0x0101010101010101ull)) &
                   0x8080808080808080ull;
    while (matches) {
      const auto byte =
          static_cast<std::uint32_t>(std::countr_zero(matches)) >> 3;
      const auto slot = values + (((group + byte) & mask) << 3);
      if (memory_.load<std::uint32_t>(slot) == handle) {
        return memory_.load<std::uint32_t>(slot, sizeof(std::uint32_t));
      }
      matches &= matches - 1;
    }
    distance += 8;
    probe = group + distance;
  }
}

void TransformBinding::replace_map_reference(
    std::uint32_t binding, std::uint32_t desired_map) const noexcept {
  const auto owner = desired_map ? memory_.load<std::uint32_t>(desired_map) : 0;
  const auto target =
      owner ? memory_.load<std::uint32_t>(owner, ReferenceLayout::owner_head) : 0;
  const auto next = memory_.load<std::uint32_t>(binding, ReferenceLayout::next);
  const auto previous =
      memory_.load<std::uint32_t>(binding, ReferenceLayout::previous);
  memory_.store<std::uint32_t>(next, ReferenceLayout::previous, previous);
  memory_.store<std::uint32_t>(previous, ReferenceLayout::next, next);
  memory_.store<std::uint32_t>(binding, ReferenceLayout::target, target);
  if (!owner) {
    memory_.store<std::uint32_t>(binding, ReferenceLayout::next, binding);
    memory_.store<std::uint32_t>(binding, ReferenceLayout::previous, binding);
    return;
  }
  const auto head = owner + ReferenceLayout::owner_head;
  const auto tail =
      memory_.load<std::uint32_t>(head, ReferenceLayout::previous);
  memory_.store<std::uint32_t>(binding, ReferenceLayout::next, head);
  memory_.store<std::uint32_t>(binding, ReferenceLayout::previous, tail);
  memory_.store<std::uint32_t>(tail, ReferenceLayout::next, binding);
  memory_.store<std::uint32_t>(head, ReferenceLayout::previous, binding);
}

world::TransformPoint TransformBinding::sample_local_position(
    std::uint32_t transform) const noexcept {
  const auto entity =
      memory_.load<std::uint32_t>(transform, TransformLayout::entity);
  const auto world_address =
      memory_.load<std::uint32_t>(entity, EntityLayout::world);
  const auto desired_map =
      memory_.load<std::uint32_t>(world_address, WorldLayout::map_count)
          ? memory_.load<std::uint32_t>(
                memory_.load<std::uint32_t>(world_address, WorldLayout::maps))
          : 0;
  const auto reference =
      memory_.load<std::uint32_t>(transform, TransformLayout::map_reference);
  const auto current_map =
      reference && (memory_.load<std::uint8_t>(reference, EntityLayout::map_flags) & 4)
          ? map_for_reference(reference)
          : 0;

  world::TransformState state{
      .animation = read_transform_animation(memory_, transform),
      .bound_map = map_id(current_map),
  };
  world::TransformView view{.active_map = map_id(desired_map)};
  const bool changed_map = state.bound_map != view.active_map;
  if (changed_map) {
    replace_map_reference(transform + TransformLayout::map_reference, desired_map);
  }
  if (memory_.load<std::uint32_t>(world_address, WorldLayout::selected_count)) {
    const auto selected = memory_.load<std::uint32_t>(
        memory_.load<std::uint32_t>(world_address, WorldLayout::selected_values));
    if (selected &&
        entity == memory_.load<std::uint32_t>(selected, SelectionLayout::entity)) {
      const auto root =
          memory_.load<std::uint32_t>(world_address, WorldLayout::view_root);
      view.selected = &state;
      view.selected_offset = {
          static_cast<double>(memory_.load<float>(root, ViewLayout::offset_x)),
          static_cast<double>(memory_.load<float>(root, ViewLayout::offset_y)),
      };
    }
  }
  const auto result = world::sample_local_position(state, view, clock_);
  if (changed_map) write_transform_animation(memory_, transform, state.animation);
  return result;
}

world::TransformPose TransformBinding::cached_world(
    std::uint32_t transform) const noexcept {
  return {
      {memory_.load<double>(transform, TransformLayout::world_x),
       memory_.load<double>(transform, TransformLayout::world_y)},
      memory_.load<double>(transform, TransformLayout::world_angle),
  };
}

world::TransformPose TransformBinding::resolve_world(
    std::uint32_t transform) const noexcept {
  if (memory_.load<std::uint8_t>(transform, TransformLayout::resolved)) {
    return cached_world(transform);
  }
  return update_world(transform);
}

world::TransformPose TransformBinding::update_world(
    std::uint32_t transform) const noexcept {
  memory_.store<std::uint8_t>(transform, TransformLayout::resolved, 1);
  world::TransformPose parent{};
  const auto entity =
      memory_.load<std::uint32_t>(transform, TransformLayout::entity);
  if (memory_.load<std::uint8_t>(entity, EntityLayout::parent_flags) & 4) {
    if (const auto parent_entity =
            memory_.load<std::uint32_t>(entity, EntityLayout::parent)) {
      parent = resolve_world(
          memory_.load<std::uint32_t>(parent_entity, EntityLayout::transform));
    }
  }
  const auto local = sample_local_position(transform);
  const auto angle = interpolate_angle(
      memory_, transform + TransformLayout::angle, clock_);
  const auto independent =
      memory_.load<std::uint32_t>(transform, TransformLayout::independent_angle) & 1;
  const auto result =
      world::compose_world_transform(local, angle, parent, independent != 0);
  memory_.store<double>(transform, TransformLayout::world_y, result.position.y);
  memory_.store<double>(transform, TransformLayout::world_x, result.position.x);
  memory_.store<double>(transform, TransformLayout::world_angle, result.angle);
  return result;
}

}  // namespace florr::client::host
