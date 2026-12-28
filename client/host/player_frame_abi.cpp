#include "host/player_frame_abi.hpp"

#include "render/player_byte.hpp"

#include <cstddef>
#include <cstdint>

namespace florr::client::host {
namespace {

struct DescriptorLayout {
  static constexpr std::uint32_t session = 8;
};

struct WorldLayout {
  static constexpr std::uint32_t map_count = 520;
  static constexpr std::uint32_t maps = 528;
  static constexpr std::uint32_t selection_count = 576;
  static constexpr std::uint32_t selections = 584;
  static constexpr std::uint32_t collection_count = 1028;
  static constexpr std::uint32_t collections = 1036;
  static constexpr std::uint32_t group_count = 1096;
  static constexpr std::uint32_t groups = 1104;
  static constexpr std::uint32_t current_map = 25040;
  static constexpr std::uint32_t map_ready = 25044;
};

struct EntityLayout {
  static constexpr std::uint32_t identity = 28;
  static constexpr std::uint32_t player_byte = 68;
  static constexpr std::uint32_t transform = 84;
  static constexpr std::uint32_t stride = 408;
};

struct PlayerByteLayout {
  static constexpr std::uint32_t owner = 0;
  static constexpr std::uint32_t value = 16;
};

struct SelectionLayout {
  static constexpr std::uint32_t primary = 12;
  static constexpr std::uint32_t count = 80;
  static constexpr std::uint32_t values = 88;
  static constexpr std::uint32_t entry_stride = 12;
  static constexpr std::uint32_t maximum_entries = 4096;
};

struct CollectionLayout {
  static constexpr std::uint32_t active = 2444;
  static constexpr std::uint32_t entities = 3568;
  static constexpr std::uint32_t entry_stride = 12;
  static constexpr std::uint32_t capacity = 100;
};

struct GroupLayout {
  static constexpr std::uint32_t root_holder = 0;
  static constexpr std::uint32_t handles = 12;
  static constexpr std::uint32_t active = 204;
  static constexpr std::uint32_t capacity = 4;
};

struct EntityTableLayout {
  static constexpr std::uint32_t chunks = 1504;
  static constexpr std::uint32_t chunk_mask = 252;
  static constexpr std::uint32_t slot_mask = 511;
  static constexpr std::uint32_t minimum_handle = 32768;
  static constexpr std::uint32_t generation_mask = 32767;
};

class ObjectView {
 public:
  ObjectView(core::LinearMemory memory, std::uint32_t address) noexcept
      : memory_(memory), address_(address) {}

  explicit operator bool() const noexcept { return address_ != 0; }
  std::uint32_t address() const noexcept { return address_; }

 protected:
  template <class T>
  T field(std::uint32_t offset) const noexcept {
    return memory_.load<T>(address_, offset);
  }

  core::LinearMemory memory_;
  std::uint32_t address_;
};

class PlayerByteView : public ObjectView {
 public:
  using ObjectView::ObjectView;

  std::uint32_t owner() const noexcept {
    return field<std::uint32_t>(PlayerByteLayout::owner);
  }
  std::uint8_t value() const noexcept {
    return field<std::uint8_t>(PlayerByteLayout::value);
  }
};

class EntityView : public ObjectView {
 public:
  using ObjectView::ObjectView;

  std::uint32_t identity() const noexcept {
    return field<std::uint32_t>(EntityLayout::identity);
  }

  PlayerByteView player_byte() const noexcept {
    return {memory_, field<std::uint32_t>(EntityLayout::player_byte)};
  }

  std::uint32_t transform() const noexcept {
    return field<std::uint32_t>(EntityLayout::transform);
  }
};

class SelectionView : public ObjectView {
 public:
  using ObjectView::ObjectView;

  EntityView primary() const noexcept {
    return {memory_, field<std::uint32_t>(SelectionLayout::primary)};
  }

  std::uint32_t count() const noexcept {
    const auto count = field<std::uint32_t>(SelectionLayout::count);
    if (count == 0 || values() == 0) return 0;
    if (count > SelectionLayout::maximum_entries) __builtin_trap();
    return count;
  }

  EntityView entity(std::uint32_t index) const noexcept {
    return {memory_, memory_.load<std::uint32_t>(
                         values(), index * SelectionLayout::entry_stride)};
  }

  bool contains(std::uint32_t entity_address) const noexcept {
    if (!*this || entity_address == 0) return false;
    if (primary().address() == entity_address) return true;
    const auto size = count();
    for (std::uint32_t index = 0; index < size; ++index) {
      if (entity(index).address() == entity_address) return true;
    }
    return false;
  }

 private:
  std::uint32_t values() const noexcept {
    return field<std::uint32_t>(SelectionLayout::values);
  }
};

class CollectionView : public ObjectView {
 public:
  using ObjectView::ObjectView;

  bool active(std::uint32_t index) const noexcept {
    return field<std::uint8_t>(CollectionLayout::active + index) & 1;
  }

  EntityView entity(std::uint32_t index) const noexcept {
    return {memory_, field<std::uint32_t>(
                         CollectionLayout::entities +
                         index * CollectionLayout::entry_stride)};
  }
};

class EntityTableView : public ObjectView {
 public:
  using ObjectView::ObjectView;

  EntityView resolve(std::uint32_t handle) const noexcept {
    if (handle < EntityTableLayout::minimum_handle) return {memory_, 0};
    const auto chunk_offset =
        (handle >> 7) & EntityTableLayout::chunk_mask;
    const auto chunk =
        field<std::uint32_t>(EntityTableLayout::chunks + chunk_offset);
    if (chunk == 0) return {memory_, 0};
    const auto slot = handle & EntityTableLayout::slot_mask;
    EntityView entity(memory_, chunk + slot * EntityLayout::stride);
    if ((entity.identity() ^ handle) > EntityTableLayout::generation_mask) {
      return {memory_, 0};
    }
    return entity;
  }
};

class GroupView : public ObjectView {
 public:
  using ObjectView::ObjectView;

  EntityTableView table() const noexcept {
    const auto holder = field<std::uint32_t>(GroupLayout::root_holder);
    return {memory_, holder ? memory_.load<std::uint32_t>(holder) : 0};
  }

  bool active(std::uint32_t index) const noexcept {
    return field<std::uint8_t>(GroupLayout::active + index) & 1;
  }

  std::uint32_t handle(std::uint32_t index) const noexcept {
    return field<std::uint32_t>(
        GroupLayout::handles + index * sizeof(std::uint32_t));
  }
};

class WorldView : public ObjectView {
 public:
  using ObjectView::ObjectView;

  bool current_map_ready() const noexcept {
    const auto map = first(WorldLayout::map_count, WorldLayout::maps);
    const EntityView entity(
        memory_, map ? memory_.load<std::uint32_t>(map) : 0);
    return entity && field<std::uint8_t>(WorldLayout::map_ready) &&
           field<std::uint32_t>(WorldLayout::current_map) == entity.identity();
  }

  SelectionView selection() const noexcept {
    return {memory_, first(WorldLayout::selection_count, WorldLayout::selections)};
  }

  CollectionView collection() const noexcept {
    return {memory_,
            first(WorldLayout::collection_count, WorldLayout::collections)};
  }

  GroupView group() const noexcept {
    return {memory_, first(WorldLayout::group_count, WorldLayout::groups)};
  }

 private:
  std::uint32_t first(std::uint32_t count_field,
                      std::uint32_t values_field) const noexcept {
    const auto values = field<std::uint32_t>(values_field);
    return field<std::uint32_t>(count_field) && values
               ? memory_.load<std::uint32_t>(values)
               : 0;
  }
};

WorldView world_for(core::LinearMemory memory,
                    std::uint32_t descriptor) noexcept {
  const auto session = memory.load<std::uint32_t>(
      descriptor, DescriptorLayout::session);
  return {memory, session ? memory.load<std::uint32_t>(session) : 0};
}

}  // namespace

void visit_player_byte_frame(core::LinearMemory memory,
                             std::uint32_t descriptor,
                             PlayerByteDrawSink sink) noexcept {
  const auto world = world_for(memory, descriptor);
  if (!world || !world.current_map_ready()) return;
  const auto selected = world.selection();

  const auto emit = [&](EntityView entity, bool exclude_selected) noexcept {
    if (!entity) return;
    const auto component = entity.player_byte();
    if (!component || (exclude_selected && selected.contains(component.owner()))) {
      return;
    }
    const EntityView owner(memory, component.owner());
    sink.emit({owner.transform(), component.value()});
  };

  if (const auto collection = world.collection()) {
    for (std::uint32_t index = 0; index < CollectionLayout::capacity; ++index) {
      if (collection.active(index)) emit(collection.entity(index), true);
    }
  }
  if (const auto group = world.group()) {
    if (const auto table = group.table()) {
      for (std::uint32_t index = 0; index < GroupLayout::capacity; ++index) {
        if (group.active(index)) emit(table.resolve(group.handle(index)), true);
      }
    }
  }
  if (!selected) return;
  emit(selected.primary(), false);
  const auto selected_count = selected.count();
  for (std::uint32_t index = 0; index < selected_count; ++index) {
    emit(selected.entity(index), false);
  }
}

}  // namespace florr::client::host

namespace florr::client::render {

void render_player_frame(std::uint32_t descriptor, std::uint32_t rgb) noexcept {
  struct DrawContext {
    std::uint32_t descriptor;
    std::uint32_t rgb;
  } context{descriptor, rgb};
  const auto draw = [](void* opaque, host::PlayerByteDraw request) noexcept {
    const auto& context = *static_cast<const DrawContext*>(opaque);
    render_player_byte(context.descriptor, request.transform,
                       request.value, context.rgb);
  };
  host::visit_player_byte_frame(
      core::wasm_memory(), descriptor, {&context, draw});
}

}  // namespace florr::client::render

extern "C" {

__attribute__((export_name("player_frame_render")))
void player_frame_render(std::uint32_t descriptor, std::uint32_t rgb) {
  florr::client::render::render_player_frame(descriptor, rgb);
}

}
