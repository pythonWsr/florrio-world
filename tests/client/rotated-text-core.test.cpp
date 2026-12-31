#include "ui/rotated_text.hpp"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <limits>

namespace {

namespace render = florr::client::render;
namespace ui = florr::client::ui;

struct Host {
  render::CanvasCommands& commands;
  unsigned widths{};

  static double width(void* context, std::string_view text, float font) noexcept {
    auto& self = *static_cast<Host*>(context);
    ++self.widths;
    self.commands.set_font_size(9, font);
    return static_cast<double>(text.size()) * font * 0.5;
  }
};

void rotation_threshold_and_empty_text() {
  static render::CanvasCommands commands;
  Host host{commands};
  render::TextMeasurer measurer({.context = &host, .width = Host::width});
  render::MeasuredText text("Basic", 14);
  for (const float angle : {0.0f, -0.0f, 0x1p-23f, -0x1p-23f,
                           std::numeric_limits<float>::quiet_NaN(),
                           std::nextafter(0x1p-23f, 1.0f), 0x1.921fb6p-2f}) {
    commands.clear();
    host.widths = 0;
    const ui::RotatedTextView view{
        .context = 77, .center = {27, -27}, .rotation = angle};
    const auto parent = view.parent;
    ui::render_rotated_measured_text(commands, {}, measurer, text, view);
    assert(host.widths == (std::abs(angle) > 0x1p-23f ? 3u : 2u));
    assert(view.parent == parent);
  }
  commands.clear();
  host.widths = 0;
  text.set_text("");
  ui::render_rotated_measured_text(
      commands, {}, measurer, text, {.context = 77, .rotation = 0.5f});
  assert(host.widths == 2);
  static render::CanvasCommands expected;
  expected.clear();
  expected.set_font_size(9, 14);
  expected.set_font_size(9, 14);
  assert(std::ranges::equal(commands.command_bytes(), expected.command_bytes()));
}

void equal_synchronized_transform_omits_the_command() {
  static render::CanvasCommands actual, expected;
  Host host{actual};
  render::TextMeasurer measurer({.context = &host, .width = Host::width,
                                 .cache_measurements = true});
  render::MeasuredText text("Basic", 14);
  (void)measurer.width(text);
  const florr::client::input::Affine transform{1, 0, 0, 1, 9.5f, -36.8f};
  for (const bool negative_zero : {false, true}) {
    actual.clear();
    expected.clear();
    ui::RotatedTextView view{.context = 77, .synchronized_transform = transform,
                             .center = {27, -27}};
    if (negative_zero) view.synchronized_transform[1] = -0.0f;
    ui::render_rotated_measured_text(actual, {}, measurer, text, view);
    std::optional<florr::client::input::Affine> pending;
    if (negative_zero) pending = transform;
    ui::render_measured_checkbox_text(
        expected, {}, measurer, text, {.context = 77, .pending_transform = pending});
    assert(std::ranges::equal(actual.command_bytes(), expected.command_bytes()));
  }
}

}  // namespace

int main() {
  rotation_threshold_and_empty_text();
  equal_synchronized_transform_omits_the_command();
}
