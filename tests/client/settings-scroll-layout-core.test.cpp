#include "ui/settings_scroll_layout.hpp"

#include <bit>
#include <cassert>
#include <cstdint>
#include <limits>

namespace ui = florr::client::ui;

namespace {

struct Content {
  unsigned calls{};
  ui::CheckboxConstraints constraints{};
  ui::CheckboxSizeRange size{{360, 500}, {380, 600}, {400, 700}};
};

ui::CheckboxSizeRange measure(void* context,
                             ui::CheckboxConstraints constraints) noexcept {
  auto& content = *static_cast<Content*>(context);
  ++content.calls;
  content.constraints = constraints;
  return content.size;
}

void lifecycle() {
  Content content;
  ui::SettingsScrollPageLayout layout(ui::SettingsTab::game);
  const ui::CheckboxConstraints limits{{0, 0}, {640, 608}};
  const auto& initial = layout.measure(limits, {}, {&content, measure});
  assert(content.calls == 1);
  assert(initial.content_constraints.minimum.width == 365);
  assert(initial.content_constraints.maximum.width == 365);
  assert(initial.scroll.padded_content.minimum.width == 395);
  assert(initial.size.minimum == ui::CheckboxExtent(420, 20));
  assert(initial.size.preferred == ui::CheckboxExtent(420, 20));
  assert(initial.size.maximum == ui::CheckboxExtent(420, 608));

  content.size.minimum.height = 200;
  const auto& retained =
      layout.measure({{10, 100}, {200, 200}}, {1, 8, 0, 8}, {&content, measure});
  assert(content.calls == 1);
  assert(retained.content.minimum.height == 500);
  assert(retained.content_constraints.minimum.width == 365);
  layout.invalidate();
  const auto& updated = layout.measure(limits, {1, 8, 0, 8}, {&content, measure});
  assert(content.calls == 2);
  assert(updated.content.minimum.height == 200);
  assert(updated.content_constraints.minimum.width == 384);
  assert(updated.scroll.padded_content.minimum.width == 376);
}

void limits() {
  constexpr auto infinity = std::numeric_limits<float>::infinity();
  constexpr auto nan = std::numeric_limits<float>::quiet_NaN();
  const auto fixed = ui::settings_scroll_view_constraints(
      ui::SettingsTab::controls, {{-10, -0.0f}, {1, -100}});
  assert(fixed.minimum == ui::CheckboxExtent(400, 0));
  assert(fixed.maximum == ui::CheckboxExtent(400, 0));
  const auto credits = ui::settings_scroll_view_constraints(
      ui::SettingsTab::credits, {{-10, 100}, {100, 200}});
  assert(credits.minimum == ui::CheckboxExtent(0, 80));
  assert(credits.maximum == ui::CheckboxExtent(80, 180));
  const auto unbounded = ui::settings_scroll_content_constraints(
      credits, {-1, 8, 0, 8});
  assert(unbounded.minimum == ui::CheckboxExtent(infinity, infinity));
  assert(unbounded.maximum == ui::CheckboxExtent(infinity, infinity));
  const auto disabled_nan = ui::settings_scroll_content_constraints(
      credits, {nan, 8, 0, 8});
  assert(disabled_nan.minimum == unbounded.minimum);
  const ui::CheckboxSizeRange size{{-0.0f, -0.0f}, {10, 10}, {200, 300}};
  const auto result = ui::measure_settings_scroll_layout(
      {{nan, -10}, {100, -20}}, size, {-1, 8, 0, 8});
  assert(std::bit_cast<std::uint32_t>(result.viewport.minimum.width) ==
         0x80000000u);
  assert(std::bit_cast<std::uint32_t>(result.viewport.minimum.height) ==
         0x80000000u);
  assert(result.viewport.maximum == ui::CheckboxExtent(100, 0));
  assert(result.padded_content.preferred == size.preferred);
}

}  // namespace

int main() {
  lifecycle();
  limits();
}
