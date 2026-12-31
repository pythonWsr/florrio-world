#include "ui/petal_card_badge_renderer.hpp"

#include <array>
#include <bit>
#include <cassert>
#include <cmath>
#include <cstdint>

namespace {

namespace core = florr::client::core;
namespace render = florr::client::render;
namespace ui = florr::client::ui;

struct Host {
  render::CanvasCommands& commands;
  unsigned calls{};
  double factor{0.5};

  static double width(void* context, std::string_view text, float font) noexcept {
    auto& self = *static_cast<Host*>(context);
    ++self.calls;
    self.commands.set_font_size(9, font);
    return static_cast<double>(text.size()) * font * self.factor;
  }
};

void hidden_branch_retains_state() {
  static render::CanvasCommands commands;
  commands.reset();
  core::LocalizationCatalog catalog;
  ui::GroupedQuantityFormatter formatter(catalog);
  render::MeasuredText text("retained", 3);
  bool draw_cached = true;
  ui::PetalCardMotion motion;
  ui::PetalCardBadgePaint paint{
      .line_width = 3, .path_stroke = {7, 8, 9}};
  Host host{commands};
  render::TextMeasurer measurer({.context = &host, .width = Host::width});
  const auto result = ui::render_petal_card_badge(
      commands, text, draw_cached, motion, formatter, measurer,
      {.quantity = 99, .side = 70}, paint, 16);
  assert(!result.visible && !result.draw_cache_invalidated);
  assert(text.text() == "retained" && text.font_size() == 3);
  assert(draw_cached && !text.cached() && host.calls == 0);
  assert(paint.line_width == 3 && paint.path_stroke == ui::CheckboxColor({7, 8, 9}));
  assert(!paint.state.round_cap_cached && !paint.affine_dirty);
  assert(commands.command_size() == 0);
}

void visible_branch_preserves_parent_and_persistent_style() {
  static render::CanvasCommands commands;
  commands.reset();
  core::LocalizationCatalog catalog;
  catalog.load_resources(core::resources());
  assert(catalog.select_locale("en_US"));
  ui::GroupedQuantityFormatter formatter(catalog);
  render::MeasuredText text("1", 14);
  bool draw_cached = true;
  ui::PetalCardMotion motion{.badge_scale = 1};
  ui::PetalCardBadgePaint paint{.canvas = 77};
  const auto parent = paint.parent;
  Host host{commands};
  render::TextMeasurer measurer({
      .context = &host, .width = Host::width, .cache_measurements = true});
  ui::PetalCardBadgeFrame frame{
      .enabled = true, .quantity = 1, .side = 70, .outline_ratio = 0.12f,
      .rarity_color = {255, 128, 0}};
  const auto result = ui::render_petal_card_badge(
      commands, text, draw_cached, motion, formatter, measurer, frame, paint, 0);
  assert(result.visible && !result.draw_cache_invalidated);
  assert(draw_cached && text.cached() && host.calls == 1);
  assert(paint.parent == parent && paint.affine_dirty);
  assert(paint.state.round_cap_cached && !paint.state.round_join_cached);
  assert(paint.line_width == 16 && paint.path_stroke == ui::CheckboxColor({207, 104, 0}));
  assert(paint.synchronized_transform[0] == 1);
  assert(paint.synchronized_transform[3] == 1);
  assert(paint.synchronized_transform[5] == -0x1.00aaaap+5f);
  const auto synchronized = std::bit_cast<std::array<std::uint32_t, 6>>(
      paint.synchronized_transform);
  commands.clear();
  frame.enabled = false;
  frame.quantity = 999;
  const auto fading = ui::render_petal_card_badge(
      commands, text, draw_cached, motion, formatter, measurer, frame, paint, 16);
  assert(fading.visible && !fading.draw_cache_invalidated);
  assert(text.text() == "1" && host.calls == 1 && motion.badge_scale < 1);
  assert((synchronized != std::bit_cast<std::array<std::uint32_t, 6>>(
      paint.synchronized_transform)));
  assert(paint.parent == parent && paint.affine_dirty);
}

void fitted_font_is_measured_again_for_drawing() {
  static render::CanvasCommands commands;
  commands.reset();
  core::LocalizationCatalog catalog;
  catalog.load_resources(core::resources());
  ui::GroupedQuantityFormatter formatter(catalog);
  render::MeasuredText text("stale", 14);
  bool draw_cached = true;
  ui::PetalCardMotion motion{.badge_scale = 1};
  ui::PetalCardBadgePaint paint{.canvas = 77};
  Host host{commands, 0, 100};
  render::TextMeasurer measurer({
      .context = &host, .width = Host::width, .cache_measurements = true});
  const auto result = ui::render_petal_card_badge(
      commands, text, draw_cached, motion, formatter, measurer,
      {.enabled = true, .quantity = 1, .side = 70}, paint, 0);
  assert(result.visible && result.draw_cache_invalidated && !draw_cached);
  assert(text.text() == "1" && text.font_size() == 616.0f / 1400.0f);
  assert(text.cached() && host.calls == 2);
}

}  // namespace

int main() {
  hidden_branch_retains_state();
  visible_branch_preserves_parent_and_persistent_style();
  fitted_font_is_measured_again_for_drawing();
}
