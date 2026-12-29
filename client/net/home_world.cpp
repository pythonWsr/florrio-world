#include "net/home_world.hpp"

#include "net/wire/protocol.hpp"

#include <algorithm>
#include <bit>
#include <limits>

namespace florr::client::net {
namespace {

namespace protocol = ::florr::wire::protocol;
namespace component = protocol::entity_component;
namespace field = protocol::entity_field;
namespace header = protocol::entity_header;

constexpr std::uint32_t entity_slot_mask = (1u << 15) - 1;
constexpr std::uint32_t shop_component = 9;
constexpr std::uint32_t time_component = 25;
constexpr double angle_unit = 0x1.922147658a371p-14;
constexpr std::uint32_t supported_header =
    header::full | header::arriving | header::skip_component_list |
    header::component_bitmask;

double read_normalized_float64(PacketReader& reader) noexcept {
  const auto value = reader.read_float64();
  const auto exponent =
      (std::bit_cast<std::uint64_t>(value) >> 52) & 2047u;
  return exponent == 0 || exponent == 2047 ? 0.0 : value;
}

HomeWorldSnapshotStatus view_status(WorldViewDecodeStatus status) noexcept {
  switch (status) {
    case WorldViewDecodeStatus::complete:
      return HomeWorldSnapshotStatus::complete;
    case WorldViewDecodeStatus::unknown_field:
      return HomeWorldSnapshotStatus::unknown_field;
    case WorldViewDecodeStatus::reference_limit:
      return HomeWorldSnapshotStatus::reference_limit;
    case WorldViewDecodeStatus::invalid_reference_index:
      return HomeWorldSnapshotStatus::invalid_reference_index;
  }
  return HomeWorldSnapshotStatus::unknown_field;
}

}  // namespace

void HomeWorld::reset(std::uint32_t epoch) noexcept {
  entities_.clear();
  view_handles_.clear();
  shop_ = {};
  time_ = {};
  shop_owner_.reset();
  time_owner_.reset();
  epoch_ = epoch;
  tick_ = 0;
  maximum_tick_ = 0;
  acknowledgment_ = 0;
}

const HomeWorldEntity* HomeWorld::resolve(std::uint32_t handle) const noexcept {
  const auto entry =
      entities_.find(static_cast<std::uint16_t>(handle & entity_slot_mask));
  return entry != entities_.end() && entry->second.handle == handle
             ? &entry->second
             : nullptr;
}

const WorldViewState* HomeWorld::first_view() const noexcept {
  if (view_handles_.empty()) return nullptr;
  const auto* entity = resolve(view_handles_.front());
  return entity && entity->view ? &*entity->view : nullptr;
}

std::optional<std::uint32_t> HomeWorld::first_view_handle() const noexcept {
  if (view_handles_.empty()) return std::nullopt;
  return view_handles_.front();
}

void HomeWorld::erase(std::uint32_t handle) noexcept {
  const auto entry =
      entities_.find(static_cast<std::uint16_t>(handle & entity_slot_mask));
  if (entry == entities_.end() || entry->second.handle != handle) return;
  const auto index = entry->second.view_pool_index;
  if (index) {
    const auto moved = view_handles_.back();
    view_handles_[*index] = moved;
    view_handles_.pop_back();
    if (*index < view_handles_.size()) {
      entities_.at(static_cast<std::uint16_t>(moved & entity_slot_mask))
          .view_pool_index = *index;
    }
  }
  if (shop_owner_ == handle) {
    shop_owner_.reset();
  }
  if (time_owner_ == handle) {
    time_owner_.reset();
  }
  entities_.erase(entry);
}

HomeWorldSnapshotStatus HomeWorld::ensure_component(
    HomeWorldEntity& entity, std::uint32_t id) {
  switch (id) {
    case component::radius:
      if (!entity.radius) entity.radius.emplace();
      break;
    case component::transform:
      if (!entity.transform) entity.transform.emplace();
      break;
    case shop_component:
      if (!entity.has_shop) {
        if (shop_owner_ && *shop_owner_ != entity.handle) {
          return HomeWorldSnapshotStatus::unsupported_component_owner;
        }
        shop_ = {};
        shop_owner_ = entity.handle;
        entity.has_shop = true;
      }
      break;
    case time_component:
      if (!entity.has_time) {
        if (time_owner_ && *time_owner_ != entity.handle) {
          return HomeWorldSnapshotStatus::unsupported_component_owner;
        }
        time_ = {};
        time_owner_ = entity.handle;
        entity.has_time = true;
      }
      break;
    case component::region:
      if (!entity.region) entity.region.emplace();
      break;
    case component::view:
      if (!entity.view) {
        entity.view.emplace();
        entity.view_pool_index = view_handles_.size();
        view_handles_.push_back(entity.handle);
      }
      break;
    default:
      return HomeWorldSnapshotStatus::unknown_component;
  }
  return HomeWorldSnapshotStatus::complete;
}

HomeWorldSnapshotResult HomeWorld::read_full(
    PacketReader& reader, HomeWorldEntity& entity) {
  if (entity.radius) {
    entity.radius->flags = reader.read_byte();
    entity.radius->value = reader.read_finite_float32();
    if (reader.failed()) return {HomeWorldSnapshotStatus::malformed};
  }
  if (entity.transform) {
    auto& transform = *entity.transform;
    transform.position.x = reader.read_finite_float32();
    transform.position.y = reader.read_finite_float32();
    transform.parent_handle = reader.read_entity_handle();
    transform.position.angle =
        static_cast<double>(reader.read_fixed_u16()) * angle_unit;
    if (reader.failed()) return {HomeWorldSnapshotStatus::malformed};
  }
  if (entity.has_shop) {
    return {HomeWorldSnapshotStatus::unsupported_full_component, entity.handle,
            shop_component};
  }
  if (entity.region) {
    return {HomeWorldSnapshotStatus::unsupported_full_component, entity.handle,
            component::region};
  }
  if (entity.view) {
    const auto decoded = decode_view_full(reader, *entity.view);
    if (!decoded.complete()) {
      return {view_status(decoded.status), entity.handle, component::view,
              decoded.field};
    }
  }
  if (entity.has_time) {
    return {HomeWorldSnapshotStatus::unsupported_full_component, entity.handle,
            time_component};
  }
  return {};
}

HomeWorldSnapshotResult HomeWorld::read_sparse(
    PacketReader& reader, HomeWorldEntity& entity) {
  std::uint32_t id = 0;
  for (;;) {
    const auto delta = reader.read_sparse_delta();
    if (!delta) return {};
    id += delta;
    std::uint32_t owner{};
    switch (id) {
      case field::radius:
        owner = component::radius;
        break;
      case field::position_x:
      case field::position_y:
      case field::angle:
        owner = component::transform;
        break;
      case field::shop_offers:
      case field::shop_next_rotation:
        owner = shop_component;
        break;
      case field::unix_seconds:
      case field::monotonic_milliseconds:
        owner = time_component;
        break;
      case field::map_resource:
        owner = component::region;
        break;
      case field::view_follow:
      case field::death_source:
      case field::squad_invite:
      case field::camera_x:
      case 48:
      case field::guild_invite:
      case field::camera_y:
      case field::view_zoom:
      case field::view_flags:
        owner = component::view;
        break;
      default:
        return {HomeWorldSnapshotStatus::unknown_field, entity.handle, 0, id};
    }
    const auto installed = ensure_component(entity, owner);
    if (installed != HomeWorldSnapshotStatus::complete) {
      return {installed, entity.handle, owner, id};
    }
    switch (owner) {
      case component::radius:
        entity.radius->value = reader.read_finite_float32();
        break;
      case component::transform:
        (void)decode_transform_field(reader, entity.transform->position, id);
        break;
      case shop_component:
        switch (id) {
          case field::shop_offers:
            for (auto& offer : shop_.offers) {
              offer.descriptor = reader.read_petal_pair();
              offer.discount =
                  static_cast<std::uint8_t>(reader.read_varuint32());
            }
            break;
          case field::shop_next_rotation:
            shop_.next_rotation = read_normalized_float64(reader);
            break;
        }
        break;
      case time_component:
        if (id == field::unix_seconds) {
          time_.unix_seconds = read_normalized_float64(reader);
        } else {
          time_.monotonic_milliseconds = read_normalized_float64(reader);
        }
        break;
      case component::region:
        entity.region->resource_kind =
            static_cast<std::uint16_t>(reader.read_varuint32());
        entity.region->seed = reader.read_varuint32();
        break;
      case component::view: {
        const auto decoded = decode_view_field(reader, *entity.view, id);
        if (!decoded.complete()) {
          return {view_status(decoded.status), entity.handle, owner,
                  decoded.field};
        }
        break;
      }
    }
    if (reader.failed()) {
      return {HomeWorldSnapshotStatus::malformed, entity.handle, owner, id};
    }
  }
}

HomeWorldSnapshotResult HomeWorld::read_record(
    PacketReader& reader, HomeWorldEntity& entity, std::uint8_t flags) {
  if (flags & header::arriving) entity.arriving = true;
  if (flags & ~supported_header) {
    return {HomeWorldSnapshotStatus::unknown_header, entity.handle};
  }
  if (!(flags & header::skip_component_list)) {
    if (flags & header::component_bitmask) {
      const auto mask = reader.read_fixed_u32() & 0x3fffffffu;
      for (std::uint32_t id = 1; id <= 30; ++id) {
        if (!(mask & (1u << (id - 1)))) continue;
        const auto installed = ensure_component(entity, id);
        if (installed != HomeWorldSnapshotStatus::complete) {
          return {installed, entity.handle, id};
        }
      }
    } else {
      std::uint32_t id = 0;
      for (;;) {
        const auto delta = reader.read_sparse_delta();
        if (!delta) break;
        id += delta;
        const auto installed = ensure_component(entity, id);
        if (installed != HomeWorldSnapshotStatus::complete) {
          return {installed, entity.handle, id};
        }
      }
    }
  }
  if (reader.failed()) {
    return {HomeWorldSnapshotStatus::malformed, entity.handle};
  }
  return flags & header::full ? read_full(reader, entity)
                              : read_sparse(reader, entity);
}

HomeWorldSnapshotResult HomeWorld::read_entity_block(PacketReader& reader) {
  const auto deletion_count = reader.read_varuint32();
  (void)reader.read_byte();
  for (std::uint32_t index = 0; index < deletion_count; ++index) {
    const auto handle = reader.read_entity_handle();
    if (reader.failed()) return {HomeWorldSnapshotStatus::malformed};
    erase(handle);
  }
  (void)reader.read_byte();
  for (;;) {
    const auto handle = reader.read_entity_handle();
    if (reader.failed()) return {HomeWorldSnapshotStatus::malformed};
    if (!handle) {
      return reader.remaining() ? HomeWorldSnapshotResult{
                                      HomeWorldSnapshotStatus::malformed}
                                : HomeWorldSnapshotResult{};
    }
    const auto flags =
        static_cast<std::uint8_t>(reader.read_byte() ^ header::xor_mask);
    if (reader.failed()) return {HomeWorldSnapshotStatus::malformed, handle};
    const auto slot =
        static_cast<std::uint16_t>(handle & entity_slot_mask);
    auto [entry, inserted] = entities_.try_emplace(slot);
    if (inserted) entry->second.handle = handle;
    const auto decoded = read_record(reader, entry->second, flags);
    if (!decoded.complete()) return decoded;
  }
}

HomeWorldSnapshotResult HomeWorld::apply_snapshot(
    std::span<const std::byte> frame) {
  PacketReader reader(frame);
  const auto finish = [&](HomeWorldSnapshotResult result,
                          const PacketReader& at,
                          std::uint32_t base = 0) {
    result.cursor = base + at.cursor();
    result.bit_cursor = at.bit_cursor();
    result.tick = tick_;
    result.acknowledgment = acknowledgment_;
    return result;
  };
  if (frame.size() > std::numeric_limits<std::uint32_t>::max()) {
    return finish({HomeWorldSnapshotStatus::malformed}, reader);
  }
  const auto opcode = reader.read_byte();
  if (reader.failed()) {
    return finish({HomeWorldSnapshotStatus::malformed}, reader);
  }
  if (opcode != protocol::transport::world_snapshot) {
    return finish({HomeWorldSnapshotStatus::unexpected_message}, reader);
  }
  const auto epoch = reader.read_varuint32();
  if (reader.failed()) {
    return finish({HomeWorldSnapshotStatus::malformed}, reader);
  }
  if (epoch != epoch_) {
    return finish({HomeWorldSnapshotStatus::epoch_mismatch}, reader);
  }
  const auto previous_maximum = maximum_tick_;
  tick_ = reader.read_varuint32();
  maximum_tick_ = std::max(maximum_tick_, tick_);
  acknowledgment_ = reader.read_varuint32();
  const auto block_length = reader.read_varuint32();
  const auto block_start = reader.cursor();
  const auto bytes = reader.read_bytes(block_length);
  if (reader.failed()) {
    return finish({HomeWorldSnapshotStatus::malformed}, reader);
  }
  const bool apply = tick_ > previous_maximum;
  if (apply) {
    PacketReader block(bytes);
    auto decoded = read_entity_block(block);
    decoded.applied_entity_block = true;
    if (block.failed()) decoded.status = HomeWorldSnapshotStatus::malformed;
    if (!decoded.complete()) return finish(decoded, block, block_start);
  }
  (void)reader.read_bytes(protocol::transport::snapshot_trailer_bytes);
  const auto command_tick = reader.read_varuint32();
  if (reader.failed()) {
    return finish({HomeWorldSnapshotStatus::malformed}, reader);
  }
  if (command_tick) {
    HomeWorldSnapshotResult unsupported{
        HomeWorldSnapshotStatus::unsupported_command};
    unsupported.command_tick = command_tick;
    unsupported.applied_entity_block = apply;
    return finish(unsupported, reader);
  }
  (void)reader.read_bytes(2);
  const auto trailing = reader.read_varuint32();
  HomeWorldSnapshotResult result;
  result.applied_entity_block = apply;
  if (reader.failed() || trailing || reader.remaining()) {
    result.status = HomeWorldSnapshotStatus::malformed;
  }
  return finish(result, reader);
}

}  // namespace florr::client::net
