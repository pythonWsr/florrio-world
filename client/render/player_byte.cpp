#include "render/player_byte.hpp"

#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace florr::client::render {
namespace {

template <class T>
struct __attribute__((packed)) MemoryValue {
  T value;
};

template <class T>
void check_range(std::uint32_t address, std::uint32_t offset) noexcept {
  const auto end = static_cast<std::uint64_t>(address) + offset + sizeof(T);
  const auto memory_bytes = static_cast<std::uint64_t>(__builtin_wasm_memory_size(0)) * 65536;
  if (end > memory_bytes) __builtin_trap();
}

template <class T>
T read(std::uint32_t address, std::uint32_t offset = 0) noexcept {
  check_range<T>(address, offset);
  return reinterpret_cast<const volatile MemoryValue<T>*>(
      static_cast<std::uintptr_t>(address) + offset)->value;
}

template <class T>
void write(std::uint32_t address, std::uint32_t offset, T value) noexcept {
  check_range<T>(address, offset);
  reinterpret_cast<volatile MemoryValue<T>*>(
      static_cast<std::uintptr_t>(address) + offset)->value = value;
}

std::array<std::uint8_t, 1 << 20> commands{};
std::uint32_t used{};
double now_ms{1000.0};

template <class T>
void append(T value) noexcept {
  if (used > commands.size() - sizeof(T)) __builtin_trap();
  std::memcpy(commands.data() + used, &value, sizeof(T));
  used += sizeof(T);
}

void context_command(std::uint8_t opcode, std::uint32_t context) noexcept {
  append(opcode);
  append(context);
}

void arc(std::uint32_t context, float x, float y, float radius,
         float start, float end) noexcept {
  context_command(31, context);
  append(x);
  append(y);
  append(radius);
  append(start);
  append(end);
  append<std::uint8_t>(0);
}

double clamp_fraction(double value) noexcept {
  if (std::isnan(value)) return value;
  if (value <= 0.0) return 0.0;
  return value < 1.0 ? value : 1.0;
}

double interpolated(std::uint32_t address) noexcept {
  if (!read<std::uint8_t>(address, 24)) return read<double>(address, 8);
  const double current = read<double>(address, 8);
  const double previous = read<double>(address);
  const double fraction = clamp_fraction((now_ms - read<double>(address, 16)) / 120.0);
  return (current - previous) * fraction + previous;
}

double interpolated_angle(std::uint32_t address) noexcept {
  if (!read<std::uint8_t>(address, 24)) return read<double>(address, 8);
  constexpr double turn = 0x1.921fb54442d18p+2;
  constexpr double half_turn = 0x1.921fb54442d18p+1;
  auto normalize = [](double value) {
    double result = std::fmod(value, turn);
    if (result < -half_turn) result += turn;
    if (result > half_turn) result -= turn;
    return result;
  };
  const double target = normalize(read<double>(address, 8));
  double previous = normalize(read<double>(address));
  if (std::abs(previous + turn - target) < std::abs(previous - target)) previous += turn;
  if (std::abs(previous - turn - target) < std::abs(previous - target)) previous -= turn;
  return (target - previous) *
      clamp_fraction((now_ms - read<double>(address, 16)) / 120.0) + previous;
}

void resolve_position(std::uint32_t transform) noexcept {
  write<std::uint8_t>(transform, 352, 1);
  const std::uint32_t entity = read<std::uint32_t>(transform);
  const std::uint32_t root = read<std::uint32_t>(entity);
  // These root/view and list-binding mechanisms belong to the wider transform subsystem.
  if (read<std::uint32_t>(root, 520) || read<std::uint32_t>(root, 576) ||
      read<std::uint32_t>(transform, 292)) __builtin_trap();
  double parent_x = 0.0, parent_y = 0.0, parent_angle = 0.0;
  if (read<std::uint8_t>(entity, 60) & 4) {
    if (const auto parent = read<std::uint32_t>(entity, 136)) {
      const auto parent_transform = read<std::uint32_t>(parent, 84);
      if (!read<std::uint8_t>(parent_transform, 352)) resolve_position(parent_transform);
      parent_angle = read<double>(parent_transform, 376);
      parent_x = read<double>(parent_transform, 360);
      parent_y = read<double>(parent_transform, 368);
    }
  }
  double x = interpolated(transform + 64);
  double y = interpolated(transform + 96);
  if (std::abs(parent_angle) >= 0x1p-52) {
    const double sine = std::sin(parent_angle);
    const double cosine = std::cos(parent_angle);
    const double rotated_y = x * sine + cosine * y;
    x = x * cosine - sine * y;
    y = rotated_y;
  }
  write<double>(transform, 368, parent_y + y);
  write<double>(transform, 360, parent_x + x);
  const double inherited_angle = read<std::uint32_t>(transform, 384) & 1 ? -0.0 : parent_angle;
  write<double>(transform, 376, inherited_angle +
      static_cast<double>(static_cast<float>(interpolated_angle(transform + 128))));
}

void prepare_matrix(std::uint32_t context) noexcept {
  if (!read<std::uint8_t>(context, 48)) return;
  write<std::uint8_t>(context, 48, 0);
  std::array<float, 6> matrix{};
  if (read<std::uint8_t>(context, 144)) {
    std::array<float, 6> local{}, parent{};
    for (std::uint32_t index = 0; index < 6; ++index) {
      local[index] = read<float>(context, index * 4);
      parent[index] = read<float>(context, 104 + index * 4);
    }
    matrix[0] = parent[4] * 0.0f + (parent[0] * local[0] + parent[2] * local[1]);
    matrix[1] = parent[5] * 0.0f + (parent[1] * local[0] + parent[3] * local[1]);
    matrix[2] = parent[4] * 0.0f + (parent[0] * local[2] + parent[2] * local[3]);
    matrix[3] = parent[5] * 0.0f + (parent[1] * local[2] + parent[3] * local[3]);
    matrix[4] = parent[4] + (parent[0] * local[4] + parent[2] * local[5]);
    matrix[5] = parent[5] + (parent[1] * local[4] + parent[3] * local[5]);
  } else {
    for (std::uint32_t index = 0; index < 6; ++index) matrix[index] = read<float>(context, index * 4);
  }
  bool changed = false;
  for (std::uint32_t index = 0; index < 6; ++index) {
    if (read<std::uint32_t>(context, 24 + index * 4) != std::bit_cast<std::uint32_t>(matrix[index])) {
      changed = true;
    }
  }
  if (!changed) return;
  for (std::uint32_t index = 0; index < 6; ++index) write<float>(context, 24 + index * 4, matrix[index]);
  context_command(6, read<std::uint32_t>(context, 228));
  for (const auto component : matrix) append(component);
}

std::uint8_t channel(float value) noexcept {
  if (!(value >= 0.0f && value < 0x1p32f)) return 0;
  return static_cast<std::uint8_t>(static_cast<std::uint32_t>(value));
}

void fill_color(std::uint32_t context, std::array<std::uint8_t, 3> color) noexcept {
  if (read<std::uint8_t>(context, 192)) {
    const double brightness = color[2] * 0x1.27bb2fec56d5dp-4 +
        (color[0] * 0x1.b367a0f9096bcp-3 + color[1] * 0x1.6e2eb1c432ca5p-1);
    const auto grey = static_cast<std::uint8_t>(static_cast<std::uint32_t>(brightness));
    color.fill(grey);
  }
  if (const auto strength = read<std::uint8_t>(context, 219)) {
    const float remaining = 1.0f - static_cast<float>(static_cast<double>(strength) / 255.0);
    for (std::uint32_t index = 0; index < 3; ++index) {
      const float source = static_cast<float>(static_cast<double>(color[index]) / 255.0);
      const float tint = static_cast<float>(static_cast<double>(
          read<std::uint8_t>(context, 216 + index)) / 255.0);
      color[index] = channel((remaining * source + tint) * 255.0f);
    }
  }
  for (std::uint32_t index = 0; index < 3; ++index) write<std::uint8_t>(context, 64 + index, color[index]);
  write<std::uint8_t>(context, 76, 0);
  context_command(21, read<std::uint32_t>(context, 228));
  for (const auto component : color) append(component);
}

std::uint32_t drawing_context(std::uint32_t descriptor) noexcept {
  return read<std::uint32_t>(read<std::uint32_t>(descriptor));
}

std::array<double, 2> position(std::uint32_t transform) noexcept {
  if (!read<std::uint8_t>(transform, 352)) resolve_position(transform);
  const double x = read<double>(transform, 360);
  if (!read<std::uint8_t>(transform, 352)) resolve_position(transform);
  return {x, read<double>(transform, 368)};
}

constexpr std::uint32_t entity_stride = 408;
constexpr std::uint32_t maximum_selected_entities = 4096;

std::uint32_t entity_for_handle(std::uint32_t root, std::uint32_t value) noexcept {
  const auto chunk = read<std::uint32_t>(
      root + 1504 + ((value >> 7) & 252));
  return chunk ? chunk + (value & 511) * entity_stride : 0;
}

bool selected_entity(std::uint32_t selected, std::uint32_t entity) noexcept {
  if (!selected || !entity) return false;
  if (read<std::uint32_t>(selected, 12) == entity) return true;
  const auto count = read<std::uint32_t>(selected, 80);
  const auto values = read<std::uint32_t>(selected, 88);
  if (!count || !values) return false;
  if (count > maximum_selected_entities) __builtin_trap();
  for (std::uint32_t index = 0; index < count; ++index) {
    if (read<std::uint32_t>(values + index * 12) == entity) return true;
  }
  return false;
}

void render_entity(std::uint32_t descriptor, std::uint32_t selected, std::uint32_t entity,
                   std::uint32_t rgb, bool skip_selected) noexcept {
  if (!entity) return;
  const auto component = read<std::uint32_t>(entity, 68);
  if (!component) return;
  const auto owner = read<std::uint32_t>(component);
  if (skip_selected && selected_entity(selected, owner)) return;
  render_player_byte(descriptor, read<std::uint32_t>(owner, 84),
                     read<std::uint8_t>(component, 16), rgb);
}

}  // namespace

void render_player_byte(std::uint32_t descriptor, std::uint32_t transform,
                        std::uint32_t value, std::uint32_t rgb) noexcept {
  context_command(14, read<std::uint32_t>(drawing_context(descriptor), 228));
  auto context = drawing_context(descriptor);
  auto center = position(transform);
  const float outer_scale = read<float>(read<std::uint32_t>(descriptor, 4));
  prepare_matrix(context);
  const auto byte = value & 255;
  const float start = byte == 9 ? 0x1.921fb6p+0f : byte == 10 ? -0x1.921fb6p+0f : 0.0f;
  const float end = byte == 9 ? 0x1.2d97c8p+2f : byte == 10 ? 0x1.921fb6p+0f : 0x1.921fb6p+2f;
  arc(read<std::uint32_t>(context, 228), static_cast<float>(center[0]),
      static_cast<float>(center[1]),
      static_cast<float>(0x1.cccccccccccccp+1 / static_cast<double>(outer_scale)), start, end);
  fill_color(drawing_context(descriptor), {0, 0, 0});
  context_command(8, read<std::uint32_t>(drawing_context(descriptor), 228));
  context_command(14, read<std::uint32_t>(drawing_context(descriptor), 228));
  context = drawing_context(descriptor);
  center = position(transform);
  const float inner_scale = read<float>(read<std::uint32_t>(descriptor, 4));
  prepare_matrix(context);
  arc(read<std::uint32_t>(context, 228), static_cast<float>(center[0]),
      static_cast<float>(center[1]), 3.0f / inner_scale, start, end);
  const auto blue = read<std::uint8_t>(rgb, 2);
  const auto red_green = read<std::uint16_t>(rgb);
  fill_color(drawing_context(descriptor),
      {static_cast<std::uint8_t>(red_green), static_cast<std::uint8_t>(red_green >> 8), blue});
  context_command(8, read<std::uint32_t>(drawing_context(descriptor), 228));
}

void render_player_frame(std::uint32_t descriptor, std::uint32_t rgb) noexcept {
  const auto session = read<std::uint32_t>(descriptor, 8);
  if (!session) return;
  const auto world = read<std::uint32_t>(session);
  if (!world) return;
  const auto maps = read<std::uint32_t>(world, 528);
  const auto map = read<std::uint32_t>(world, 520) && maps ? read<std::uint32_t>(maps) : 0;
  const auto map_entity = map ? read<std::uint32_t>(map) : 0;
  if (!map_entity || !read<std::uint8_t>(world, 25044) ||
      read<std::uint32_t>(world, 25040) != read<std::uint32_t>(map_entity, 28)) return;
  const auto selectedList = read<std::uint32_t>(world, 584);
  const auto selected = read<std::uint32_t>(world, 576) && selectedList
      ? read<std::uint32_t>(selectedList) : 0;

  const auto collectionCount = read<std::uint32_t>(world, 1028);
  const auto collections = read<std::uint32_t>(world, 1036);
  const auto collection = collections ? read<std::uint32_t>(collections) : 0;
  if (collection && collectionCount) {
    for (std::uint32_t index = 0; index < 100; ++index) {
      if (!(read<std::uint8_t>(collection, 2444 + index) & 1)) continue;
      const auto entity = read<std::uint32_t>(collection, 3568 + index * 12);
      render_entity(descriptor, selected, entity, rgb, true);
    }
  }

  const auto groupCount = read<std::uint32_t>(world, 1096);
  const auto groups = read<std::uint32_t>(world, 1104);
  const auto group = groups ? read<std::uint32_t>(groups) : 0;
  if (group && groupCount) {
    const auto holder = read<std::uint32_t>(group);
    const auto root = holder ? read<std::uint32_t>(holder) : 0;
    if (root) {
      for (std::uint32_t index = 0; index < 4; ++index) {
        if (!(read<std::uint8_t>(group, 204 + index) & 1)) continue;
        const auto value = read<std::uint32_t>(group, 12 + index * 4);
        if (value < 32768) continue;
        const auto entity = entity_for_handle(root, value);
        if (!entity || (read<std::uint32_t>(entity, 28) ^ value) > 32767) continue;
        render_entity(descriptor, selected, entity, rgb, true);
      }
    }
  }

  if (!selected) return;
  render_entity(descriptor, 0, read<std::uint32_t>(selected, 12), rgb, false);
  const auto count = read<std::uint32_t>(selected, 80);
  const auto values = read<std::uint32_t>(selected, 88);
  if (!count || !values) return;
  if (count > maximum_selected_entities) __builtin_trap();
  for (std::uint32_t index = 0; index < count; ++index) {
    render_entity(descriptor, 0,
                  read<std::uint32_t>(values + index * 12), rgb, false);
  }
}

void reset_commands() noexcept { used = 0; }
const std::uint8_t* command_data() noexcept { return commands.data(); }
std::uint32_t command_bytes() noexcept { return used; }
void set_clock(double milliseconds) noexcept { now_ms = milliseconds; }

}  // namespace florr::client::render

extern "C" {
__attribute__((export_name("player_byte_render")))
void player_byte_render(std::uint32_t descriptor, std::uint32_t transform,
                        std::uint32_t value, std::uint32_t rgb) {
  florr::client::render::render_player_byte(descriptor, transform, value, rgb);
}

__attribute__((export_name("player_frame_render")))
void player_frame_render(std::uint32_t descriptor, std::uint32_t rgb) {
  florr::client::render::render_player_frame(descriptor, rgb);
}

__attribute__((export_name("player_render_reset")))
void player_render_reset() { florr::client::render::reset_commands(); }

__attribute__((export_name("player_render_commands")))
const std::uint8_t* player_render_commands() { return florr::client::render::command_data(); }

__attribute__((export_name("player_render_command_bytes")))
std::uint32_t player_render_command_bytes() { return florr::client::render::command_bytes(); }

__attribute__((export_name("player_render_set_clock")))
void player_render_set_clock(double milliseconds) { florr::client::render::set_clock(milliseconds); }
}
