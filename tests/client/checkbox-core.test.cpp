#include "ui/checkbox.hpp"

#include <array>
#include <bit>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>
#include <string_view>

namespace {

using florr::client::core::ScalarClock;
using florr::client::input::InputGeneration;
using florr::client::input::InputRegistry;
using florr::client::input::PointerFrame;
using florr::client::input::PointerTarget;
using florr::client::input::Point;
using florr::client::input::Rectangle;
using florr::client::render::CanvasCommands;
using florr::client::ui::CheckboxAnimation;
using florr::client::ui::CheckboxBinding;
using florr::client::ui::CheckboxCanvasState;
using florr::client::ui::CheckboxColor;
using florr::client::ui::CheckboxColorTransform;
using florr::client::ui::CheckboxControl;
using florr::client::ui::CheckboxExtent;
using florr::client::ui::CheckboxLayoutInput;
using florr::client::ui::CheckboxPalette;
using florr::client::ui::CheckboxSquareView;
using florr::client::ui::activate_checkbox;
using florr::client::ui::checkbox_fallback_font_bounds;
using florr::client::ui::measure_checkbox_layout;
using florr::client::ui::measure_checkbox_row_layout;
using florr::client::ui::measure_checkbox_text;
using florr::client::ui::register_checkbox;
using florr::client::ui::render_checkbox_square;
using florr::client::ui::render_checkbox_text;
using florr::client::ui::render_checkbox_title;
using florr::client::ui::update_checkbox_animation;

struct Clock {
  double value{};
  double step{};

  ScalarClock source() noexcept {
    return {this, [](void* context) noexcept {
      auto& clock = *static_cast<Clock*>(context);
      const double result = clock.value;
      clock.value += clock.step;
      return result;
    }};
  }
};

struct Commands {
  std::span<const std::byte> bytes;

  template <class T>
  T take() {
    assert(bytes.size() >= sizeof(T));
    T result{};
    std::memcpy(&result, bytes.data(), sizeof(T));
    bytes = bytes.subspan(sizeof(T));
    return result;
  }

  void context(std::uint8_t opcode, std::uint32_t context_id) {
    assert(take<std::uint8_t>() == opcode);
    assert(take<std::uint32_t>() == context_id);
  }

  void line_width(std::uint32_t context_id, float expected) {
    context(33, context_id);
    assert(take<float>() == expected);
  }

  void font_size(std::uint32_t context_id, float expected) {
    context(42, context_id);
    assert(take<float>() == expected);
  }

  void line_join(std::uint32_t context_id, std::uint8_t expected) {
    context(45, context_id);
    assert(take<std::uint8_t>() == expected);
  }

  void rectangle(std::uint32_t context_id, float x, float y, float width,
                 float height) {
    context(16, context_id);
    assert(take<float>() == x);
    assert(take<float>() == y);
    assert(take<float>() == width);
    assert(take<float>() == height);
  }

  void color(std::uint8_t opcode, std::uint32_t context_id,
             CheckboxColor expected) {
    context(opcode, context_id);
    for (const auto channel : expected) assert(take<std::uint8_t>() == channel);
  }

  void text(std::uint8_t opcode, std::uint32_t context_id, float x, float y,
            std::string_view expected) {
    context(opcode, context_id);
    assert(take<float>() == x);
    assert(take<float>() == y);
    for (const auto character : expected) {
      assert(take<char>() == character);
    }
    assert(take<char>() == '\0');
  }
};

struct Store {
  bool value{};
  unsigned writes{};
  bool reject_writes{};
};

bool read_store(void* context) noexcept {
  return static_cast<Store*>(context)->value;
}

bool write_store(void* context, bool value) noexcept {
  auto& store = *static_cast<Store*>(context);
  if (store.reject_writes) return false;
  store.value = value;
  ++store.writes;
  return true;
}

CheckboxColor tint(void*, CheckboxColor source) noexcept {
  return {static_cast<std::uint8_t>(source[0] / 2),
          static_cast<std::uint8_t>(source[1] / 2),
          static_cast<std::uint8_t>(source[2] / 2)};
}

void animation() {
  Clock clock{.value = 100.0};
  CheckboxAnimation first{};
  update_checkbox_animation(first, true, clock.source());
  assert(first.progress == 1.0f);
  assert(first.timestamp == 100.0);
  assert(first.timestamp_present);

  clock.value = 110.0;
  update_checkbox_animation(first, false, clock.source());
  assert(first.progress < 1.0f && first.progress > 0.0f);
  const float intermediate = first.progress;
  clock.value = 90.0;
  update_checkbox_animation(first, true, clock.source());
  assert(first.progress == intermediate);

  clock.value = std::numeric_limits<double>::quiet_NaN();
  update_checkbox_animation(first, false, clock.source());
  assert(std::isnan(first.progress));
}

void layout() {
  const auto metrics = measure_checkbox_layout({
      .constraints = {.minimum = {100.0f, 50.0f},
                      .maximum = {200.0f, 80.0f}},
      .label = {.measured_width = 10.0f,
                .font_size = 20.0f,
                .outline_ratio = 0.25f},
  });
  assert((metrics.indicator == CheckboxExtent{35.0f, 35.0f}));
  assert((metrics.label == CheckboxExtent{30.0f, 28.0f}));
  assert((metrics.label_constraints.minimum == CheckboxExtent{60.0f, 50.0f}));
  assert((metrics.label_constraints.maximum == CheckboxExtent{160.0f, 80.0f}));
  assert((metrics.attachment.minimum == CheckboxExtent{10.0f, 30.0f}));
  assert(metrics.attachment.preferred == metrics.attachment.minimum);
  assert((metrics.attachment.maximum == CheckboxExtent{110.0f, 30.0f}));
  assert((metrics.size.minimum == CheckboxExtent{100.0f, 30.0f}));
  assert(metrics.size.preferred == metrics.size.minimum);
  assert((metrics.size.maximum == CheckboxExtent{200.0f, 30.0f}));

  const auto row = measure_checkbox_row_layout({
      .constraints = {.minimum = {100.0f, 100.0f},
                      .maximum = {200.0f, 150.0f}},
      .title = {.measured_width = 40.0f,
                .font_size = 20.0f,
                .outline_ratio = 0.1f},
      .label = {.measured_width = 10.0f,
                .font_size = 20.0f,
                .outline_ratio = 0.25f},
  });
  assert((row.title == CheckboxExtent{100.0f, 28.0f}));
  assert((row.content_constraints.minimum == CheckboxExtent{60.0f, 52.0f}));
  assert((row.content_constraints.maximum == CheckboxExtent{160.0f, 102.0f}));
  assert((row.size.minimum == CheckboxExtent{100.0f, 78.0f}));
  assert((row.size.preferred == CheckboxExtent{200.0f, 78.0f}));
  assert(row.size.maximum == row.size.preferred);
  assert((row.content.size.minimum == CheckboxExtent{90.0f, 30.0f}));
  assert((row.content.size.maximum == CheckboxExtent{160.0f, 30.0f}));

  const auto wide_title = measure_checkbox_row_layout({
      .constraints = {.minimum = {5.0f, 10.0f},
                      .maximum = {10.0f, 20.0f}},
      .title = {.measured_width = 100.0f,
                .font_size = 20.0f,
                .outline_ratio = 0.1f},
  });
  assert(wide_title.size.minimum.width == 5.0f);
  assert(wide_title.size.preferred.width == 108.0f);
  assert(wide_title.size.maximum.width == 10.0f);
  assert((wide_title.content_constraints.minimum == CheckboxExtent{}));
  assert((wide_title.content_constraints.maximum == CheckboxExtent{}));
}

void layout_boundaries() {
  const auto extent = [](float font_size, float ratio) {
    return measure_checkbox_text({10.0f, font_size, ratio});
  };
  assert(extent(0.5f, 1.0f).width == 12.0f);
  assert(extent(-0.5f, 1.0f).width == 8.0f);
  assert(extent(0x1p30f, 1.0f).width == 10.0f);
  assert(extent(-0x1p30f, 1.0f).width == 10.0f);
  assert(extent(std::numeric_limits<float>::infinity(), 1.0f).width == 10.0f);
  assert(extent(std::numeric_limits<float>::quiet_NaN(), 1.0f).width == 10.0f);
  const float narrow_font = std::bit_cast<float>(std::uint32_t{0x3f0000e2});
  assert(extent(narrow_font, 0.0f).height ==
         static_cast<float>(static_cast<double>(narrow_font) * 1.4));
  assert(extent(narrow_font, 0.0f).height != narrow_font * 1.4f);

  CheckboxLayoutInput input{};
  input.label.font_size = 25.0f;
  assert(measure_checkbox_layout(input).size.minimum.height == 35.0f);
  input.label.font_size = 50.0f;
  assert(measure_checkbox_layout(input).size.minimum.height == 35.0f);
  input.label.font_size = -10.0f;
  assert(measure_checkbox_layout(input).size.minimum.height == 30.0f);
  input.label.font_size = std::numeric_limits<float>::quiet_NaN();
  assert(std::isnan(measure_checkbox_layout(input).size.minimum.height));
  input.label.font_size = 20.0f;
  input.constraints.minimum.width = std::numeric_limits<float>::quiet_NaN();
  assert(std::isnan(measure_checkbox_layout(input).size.minimum.width));
}

void color_transform() {
  const CheckboxColorTransform grayscale{.grayscale = true};
  assert((grayscale.apply({255, 0, 0}) == CheckboxColor{54, 54, 54}));
  assert((grayscale.apply({0, 255, 0}) == CheckboxColor{182, 182, 182}));
  assert((grayscale.apply({0, 0, 255}) == CheckboxColor{18, 18, 18}));
  assert((grayscale.apply({102, 102, 102}) == CheckboxColor{101, 101, 101}));
  assert((grayscale.apply({255, 255, 255}) == CheckboxColor{254, 254, 254}));

  const CheckboxColorTransform tinted{
      .premultiplied_tint = {20, 40, 60, 128}};
  assert((tinted.apply({200, 100, 50}) == CheckboxColor{119, 89, 84}));
  const CheckboxColorTransform opaque{
      .premultiplied_tint = {9, 10, 11, 255}};
  assert((opaque.apply({255, 128, 0}) == CheckboxColor{9, 10, 11}));
  const CheckboxColorTransform unused{
      .premultiplied_tint = {9, 10, 11, 0}};
  assert((unused.apply({255, 128, 0}) == CheckboxColor{255, 128, 0}));
  const CheckboxColorTransform wrap{
      .premultiplied_tint = {255, 255, 255, 1}};
  assert((wrap.apply({255, 255, 255}) == CheckboxColor{253, 253, 253}));
  const CheckboxPalette custom{
      .transform = opaque,
      .modulate = tint,
  };
  assert((custom.apply({255, 128, 0}) == CheckboxColor{4, 5, 5}));
}

void text_commands() {
  static CanvasCommands commands;
  commands.reset();
  CheckboxCanvasState state{};
  render_checkbox_text(commands, state, {
      .context = 9,
      .text = "Enabled",
      .metrics = {.measured_width = 40.0f,
                  .font_size = 20.0f,
                  .outline_ratio = 0.1f},
      .fill = {200, 180, 160},
      .stroke = {10, 20, 30},
      .font_bounds = {{-12.0f, 4.0f}},
      .left = 5.0f,
      .top = 7.0f,
  });
  assert(!state.round_join_cached);
  Commands stream{commands.command_bytes()};
  stream.context(3, 9);
  stream.font_size(9, 20.0f);
  stream.line_join(9, 1);
  stream.context(44, 9);
  assert(stream.take<std::uint8_t>() == 1);
  stream.context(43, 9);
  assert(stream.take<std::uint8_t>() == 1);
  stream.line_width(9, 2.0f);
  stream.color(22, 9, {10, 20, 30});
  stream.color(21, 9, {200, 180, 160});
  stream.text(41, 9, 29.0f, 25.0f, "Enabled");
  stream.text(40, 9, 29.0f, 25.0f, "Enabled");
  stream.context(14, 9);
  stream.context(4, 9);
  assert(stream.bytes.empty());

  commands.clear();
  state.round_join_cached = true;
  state.round_cap_cached = true;
  render_checkbox_title(commands, state, {
      .context = 9,
      .text = "Settings",
      .metrics = {.measured_width = 40.0f, .font_size = 20.0f},
  }, 100.0f);
  stream = Commands{commands.command_bytes()};
  stream.context(3, 9);
  stream.font_size(9, 20.0f);
  stream.context(43, 9);
  assert(stream.take<std::uint8_t>() == 1);
  stream.line_width(9, 0.0f);
  stream.color(22, 9, {0, 0, 0});
  stream.color(21, 9, {255, 255, 255});
  stream.text(40, 9, 50.0f, 21.0f, "Settings");
  stream.context(14, 9);
  stream.context(4, 9);
  assert(stream.bytes.empty());
  const auto fallback = checkbox_fallback_font_bounds(20.0f);
  assert(fallback.top == -18.0f && fallback.bottom == 4.0f);

  commands.clear();
  render_checkbox_text(commands, state, {.context = 9});
  assert(commands.command_bytes().empty());
}

void square_commands() {
  // CanvasCommands owns the fixed command arena; keep that arena out of the
  // small standalone Emscripten test stack.
  static CanvasCommands commands;
  commands.reset();
  CheckboxCanvasState state{};
  render_checkbox_square(commands, state, {
      .context = 7,
      .progress = 0.5f,
      .palette = {
          .modulation_context = nullptr,
          .modulate = tint,
      },
  });
  Commands stream{commands.command_bytes()};
  stream.line_width(7, 4.0f);
  stream.line_join(7, 1);
  stream.context(14, 7);
  stream.rectangle(7, -12.5f, -12.5f, 25.0f, 25.0f);
  stream.color(21, 7, {51, 51, 51});
  stream.color(22, 7, {25, 25, 25});
  stream.context(8, 7);
  stream.context(9, 7);
  stream.context(14, 7);
  stream.rectangle(7, -5.0f, -5.0f, 10.0f, 10.0f);
  stream.color(21, 7, {110, 110, 110});
  stream.context(8, 7);
  assert(stream.bytes.empty());

  commands.clear();
  render_checkbox_square(commands, state, {
      .context = 7,
      .progress = 1.0f,
  });
  stream = Commands{commands.command_bytes()};
  stream.line_width(7, 4.0f);
  stream.context(14, 7);
}

void activation() {
  Store store{};
  CheckboxControl control{
      .binding = CheckboxBinding{
          .context = &store,
          .read = read_store,
          .write = write_store,
          .initialized = true,
      },
      .pointer = PointerTarget{.id = {3}},
  };
  InputRegistry registry;
  Rectangle region{{{-12.5f, -12.5f}, {12.5f, -12.5f},
                    {12.5f, 12.5f}, {-12.5f, 12.5f}}};
  register_checkbox(registry, control, region);
  registry.dispatch_pointer(
      {.position = {}, .primary_down = true, .primary_pressed = true}, {4});
  registry.dispatch_pointer({.position = {}, .primary_released = true}, {5});
  assert(activate_checkbox(control, InputGeneration{5}));
  assert(store.value && store.writes == 1);
  assert(!activate_checkbox(control, InputGeneration{4}));
  control.binding.initialized = false;
  registry.dispatch_pointer(
      {.position = {}, .primary_down = true, .primary_pressed = true}, {6});
  registry.dispatch_pointer({.position = {}, .primary_released = true}, {7});
  assert(!activate_checkbox(control, InputGeneration{7}));

  control.binding.initialized = true;
  assert(activate_checkbox(control.binding, {{8}, false, 3}, {8}));
  assert(!store.value && store.writes == 2);
  assert(activate_checkbox(control.binding, {{9}, true, 2}, {9}));
  assert(store.value && store.writes == 3);
  assert(!activate_checkbox(control.binding, {{9}, false, 1}, {10}));
  assert(!activate_checkbox(control.binding, {{10}, false, 0}, {10}));
  store.reject_writes = true;
  assert(!activate_checkbox(control.binding, {{10}, false, 1}, {10}));
  assert(store.value && store.writes == 3);
}

}  // namespace

int main() {
  animation();
  layout();
  layout_boundaries();
  color_transform();
  text_commands();
  square_commands();
  activation();
}
