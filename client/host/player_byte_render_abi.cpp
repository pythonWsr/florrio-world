#include "render/player_byte.hpp"

#include "host/linear_memory.hpp"
#include "host/transform_abi.hpp"
#include "render/player_byte_core.hpp"

#include <array>
#include <bit>
#include <cstdint>

namespace florr::client::render {
namespace {

template <class T>
T read(core::LinearMemory memory, std::uint32_t address,
       std::uint32_t offset = 0) noexcept {
  return memory.load<T>(address, offset);
}

template <class T>
void write(core::LinearMemory memory, std::uint32_t address,
           std::uint32_t offset, T value) noexcept {
  memory.store<T>(address, offset, value);
}

struct ContextLayout {
  static constexpr std::uint32_t matrix = 0;
  static constexpr std::uint32_t cached_matrix = 24;
  static constexpr std::uint32_t matrix_dirty = 48;
  static constexpr std::uint32_t fill_color = 64;
  static constexpr std::uint32_t fill_dirty = 76;
  static constexpr std::uint32_t compose = 144;
  static constexpr std::uint32_t grayscale = 192;
  static constexpr std::uint32_t tint = 216;
  static constexpr std::uint32_t tint_strength = 219;
  static constexpr std::uint32_t parent_matrix = 104;
  static constexpr std::uint32_t command_target = 228;
};

struct DescriptorLayout {
  static constexpr std::uint32_t context_holder = 0;
  static constexpr std::uint32_t scale_holder = 4;
};

PlayerByteContextState read_context(core::LinearMemory memory,
                                    std::uint32_t address) noexcept {
  PlayerByteContextState result{
      .id = read<std::uint32_t>(memory, address, ContextLayout::command_target),
      .matrix_dirty =
          read<std::uint8_t>(memory, address, ContextLayout::matrix_dirty) != 0,
      .compose =
          read<std::uint8_t>(memory, address, ContextLayout::compose) != 0,
      .grayscale =
          read<std::uint8_t>(memory, address, ContextLayout::grayscale) != 0,
      .tint_strength =
          read<std::uint8_t>(memory, address, ContextLayout::tint_strength),
      .fill_dirty =
          read<std::uint8_t>(memory, address, ContextLayout::fill_dirty),
  };
  for (std::size_t index = 0; index < result.local_matrix.size(); ++index) {
    result.local_matrix[index] = read<float>(
        memory, address, ContextLayout::matrix + index * sizeof(float));
    result.cached_matrix[index] = read<float>(
        memory, address, ContextLayout::cached_matrix + index * sizeof(float));
    result.parent_matrix[index] = read<float>(
        memory, address, ContextLayout::parent_matrix + index * sizeof(float));
  }
  for (std::size_t index = 0; index < result.tint.size(); ++index) {
    result.tint[index] = read<std::uint8_t>(
        memory, address, ContextLayout::tint + index);
    result.fill_color[index] = read<std::uint8_t>(
        memory, address, ContextLayout::fill_color + index);
  }
  return result;
}

void write_context(core::LinearMemory memory, std::uint32_t address,
                   const PlayerByteContextState& before,
                   const PlayerByteContextState& after) noexcept {
  if (before.matrix_dirty) {
    write<std::uint8_t>(memory, address, ContextLayout::matrix_dirty,
                        static_cast<std::uint8_t>(after.matrix_dirty));
  }
  for (std::size_t index = 0; index < after.cached_matrix.size(); ++index) {
    if (std::bit_cast<std::uint32_t>(before.cached_matrix[index]) ==
        std::bit_cast<std::uint32_t>(after.cached_matrix[index])) {
      continue;
    }
    write<float>(memory, address,
                 ContextLayout::cached_matrix + index * sizeof(float),
                 after.cached_matrix[index]);
  }
  for (std::size_t index = 0; index < after.fill_color.size(); ++index) {
    write<std::uint8_t>(memory, address, ContextLayout::fill_color + index,
                        after.fill_color[index]);
  }
  write<std::uint8_t>(memory, address, ContextLayout::fill_dirty,
                      after.fill_dirty);
}

}  // namespace

void render_player_byte(std::uint32_t descriptor, std::uint32_t transform,
                        std::uint32_t value, std::uint32_t rgb) noexcept {
  const auto memory = core::wasm_memory();
  const auto context_holder =
      read<std::uint32_t>(memory, descriptor, DescriptorLayout::context_holder);
  const auto context_address =
      read<std::uint32_t>(memory, context_holder, 0);
  auto context = read_context(memory, context_address);
  const auto before = context;
  const auto scale_holder =
      read<std::uint32_t>(memory, descriptor, DescriptorLayout::scale_holder);
  const auto scale = read<float>(memory, scale_holder, 0);
  const auto color = std::array<std::uint8_t, 3>{
      read<std::uint8_t>(memory, rgb, 0),
      read<std::uint8_t>(memory, rgb, 1),
      read<std::uint8_t>(memory, rgb, 2),
  };
  auto milliseconds = clock_milliseconds();
  const host::TransformBinding transforms(
      memory, {&milliseconds, [](void* context) noexcept {
                 return *static_cast<double*>(context);
               }});
  const auto position = transforms.resolve_world(transform).position;
  const PlayerByteGeometry geometry{
      .outer_position = {position.x, position.y},
      .inner_position = {position.x, position.y},
      .outer_scale = scale,
      .inner_scale = scale,
  };
  render_player_byte_core(player_render_command_stream(), context, geometry,
                          value, color);
  write_context(memory, context_address, before, context);
}

}  // namespace florr::client::render

extern "C" {

__attribute__((export_name("player_byte_render")))
void player_byte_render(std::uint32_t descriptor, std::uint32_t transform,
                        std::uint32_t value, std::uint32_t rgb) {
  florr::client::render::render_player_byte(descriptor, transform, value, rgb);
}

}
