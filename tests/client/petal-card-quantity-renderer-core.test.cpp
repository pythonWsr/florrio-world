#include "ui/petal_card_quantity_renderer.hpp"

#include <cassert>
#include <cmath>
#include <limits>

namespace {

namespace core = florr::client::core;
namespace render = florr::client::render;
namespace ui = florr::client::ui;

struct Host {
  unsigned calls{};
  ui::PetalCard* card{};

  static double width(void* context, std::string_view text, float font) noexcept {
    auto& self = *static_cast<Host*>(context);
    ++self.calls;
    // A host call must not change this draw's already captured placement.
    if (self.card) self.card->side = 140;
    return static_cast<double>(text.size()) * font * 0.5;
  }
};

void quantity_branch_lifetime() {
  static render::CanvasCommands commands;
  core::LocalizationCatalog catalog;
  catalog.load_resources(core::resources());
  assert(catalog.select_locale("en_US"));
  ui::TooltipQuantityFormatter formatter(catalog);
  ui::PetalCardRegistry registry;
  ui::PetalCard card(registry, 70);
  Host host{0, &card};
  render::TextMeasurer measurer({
      .context = &host, .width = Host::width, .cache_measurements = true});
  card.quantity_label.draw_cached = true;
  ui::PetalCardQuantityPaint paint{.text = {.context = 77}, .alpha = 2};
  const auto parent = paint.text.parent;

  auto result = ui::render_petal_card_quantity(
      commands, card, formatter, measurer, paint, 16);
  assert(!result.visible && !result.draw_cache_invalidated);
  assert(card.quantity_label.text.text() == "2x");
  assert(card.quantity_label.draw_cached && host.calls == 0);
  assert(paint.alpha == 2 && commands.command_size() == 0);

  card.quantity = 1001;
  result = ui::render_petal_card_quantity(commands, card, formatter, measurer, paint, 16);
  assert(result.visible && result.draw_cache_invalidated);
  assert(card.quantity_label.text.text() == "x1.0k");
  assert(!card.quantity_label.draw_cached && card.quantity_label.text.cached());
  assert(card.side == 140 && host.calls == 1);
  assert(paint.alpha == 1 && paint.text.parent == parent);

  commands.clear();
  card.quantity_label.draw_cached = true;
  card.motion.quantity_alpha = 1;
  result = ui::render_petal_card_quantity(commands, card, formatter, measurer, paint, 0);
  assert(result.visible && !result.draw_cache_invalidated);
  assert(card.quantity_label.draw_cached && host.calls == 1);
  assert(commands.command_bytes().front() == std::byte{3});

  commands.clear();
  card.quantity = 1;
  card.motion.quantity_alpha = 0.0001f;
  result = ui::render_petal_card_quantity(commands, card, formatter, measurer, paint, 0);
  assert(!result.visible && commands.command_size() == 0);
  assert(card.quantity_label.text.text() == "x1.0k");

  card.motion.quantity_alpha = 1;
  paint.alpha = -0.0;
  result = ui::render_petal_card_quantity(commands, card, formatter, measurer, paint, 0);
  assert(result.visible && std::signbit(paint.alpha));
  commands.clear();
  paint.alpha = std::numeric_limits<double>::quiet_NaN();
  result = ui::render_petal_card_quantity(commands, card, formatter, measurer, paint, 0);
  assert(result.visible && std::isnan(paint.alpha));
}

}  // namespace

int main() { quantity_branch_lifetime(); }
