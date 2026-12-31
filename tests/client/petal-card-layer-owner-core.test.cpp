#include "ui/petal_card_layer_owner.hpp"

#include <cassert>
#include <string>
#include <vector>

namespace {
namespace core = florr::client::core;
namespace input = florr::client::input;
namespace render = florr::client::render;
namespace ui = florr::client::ui;

struct Host {
  render::CanvasCommands& commands;
  std::string events;
  std::vector<std::string> measured;
  input::Affine live_parent{};
  input::Affine tooltip_parent{};
  bool live_changed_title{};
  bool live_mutates_frame{};
  bool tooltip_checked_labels{};

  static double width(void* user, std::string_view text, float font) noexcept {
    auto& host = *static_cast<Host*>(user);
    host.events += 'M';
    host.measured.emplace_back(text);
    host.commands.set_font_size(9, font);
    return static_cast<double>(text.size()) * font * 0.5;
  }

  static bool live(void* user, render::CanvasCommands&, ui::PetalCard& card,
                   ui::PetalCardBackgroundPaint& paint, double) noexcept {
    auto& host = *static_cast<Host*>(user);
    host.events += 'L';
    host.live_parent = paint.local;
    if (host.live_changed_title) card.show_title = false;
    if (host.live_mutates_frame) paint.local = {2, 0, 0, 2, 500, 600};
    return true;
  }

  static bool tooltip(void* user, render::CanvasCommands&, ui::PetalCard& card,
                      ui::PetalCardBackgroundPaint& paint, double) noexcept {
    auto& host = *static_cast<Host*>(user);
    host.events += 'T';
    host.tooltip_parent = paint.local;
    host.tooltip_checked_labels = !card.title.text.text().empty() &&
        !card.badge_label.text.text().empty() &&
        card.quantity_label.text.text() == "x1.0k";
    return true;
  }
};

struct Fixture {
  Fixture()
      : host{commands, {}, {}, {}, {}, false, false, false},
        measurer({.context = &host, .width = Host::width,
                  .cache_measurements = true}),
        quantity_formatter(catalog), badge_formatter(catalog), card(registry, 70) {
    commands.reset();
    catalog.load_resources(core::resources());
    assert(catalog.select_locale("en_US"));
    card.set_descriptor({1, 0});
    card.quantity = 1001;
    card.badge_quantity = 2345;
    card.badge_enabled = true;
    card.tooltip_active = true;
    card.motion.badge_scale = 1;
    card.motion.quantity_alpha = 1;
    card.motion.tooltip_alpha = 1;
    card.title.outline_ratio = 0;
    card.badge_label.outline_ratio = 0;
    card.title.draw_cached = true;
    card.quantity_label.draw_cached = true;
    card.badge_label.draw_cached = true;
    paint.canvas = 77;
  }

  ~Fixture() { backgrounds.release(commands); }

  ui::PetalCardLayerDependencies dependencies(bool callbacks = true) noexcept {
    return {
        .catalog = &catalog, .measurer = &measurer,
        .quantity_formatter = &quantity_formatter,
        .badge_formatter = &badge_formatter,
        .title_paint = &title_paint, .quantity_paint = &quantity_paint,
        .badge_paint = &badge_paint,
        .live_petal = {.user = &host, .draw = callbacks ? Host::live : nullptr},
        .tooltip = {.user = &host, .draw = callbacks ? Host::tooltip : nullptr}};
  }

  ui::PetalCardLayerDrawing draw(bool callbacks = true, bool direct = false,
                                double delta_ms = 0) {
    return ui::render_petal_card_layers(
        commands, card, backgrounds, paint, dependencies(callbacks),
        direct, false, delta_ms);
  }

  static render::CanvasCommands commands;
  core::LocalizationCatalog catalog;
  Host host;
  render::TextMeasurer measurer;
  ui::TooltipQuantityFormatter quantity_formatter;
  ui::GroupedQuantityFormatter badge_formatter;
  ui::PetalCardRegistry registry;
  ui::PetalCard card;
  ui::PetalCardBackgroundRenderer backgrounds;
  ui::PetalCardBackgroundPaint paint{};
  ui::PetalCardTitlePaint title_paint{};
  ui::PetalCardQuantityPaint quantity_paint{};
  ui::PetalCardBadgePaint badge_paint{};
};

render::CanvasCommands Fixture::commands;

std::size_t first(const std::vector<std::string>& values, std::string_view value) {
  for (std::size_t index = 0; index < values.size(); ++index)
    if (values[index] == value) return index;
  assert(false);
  return 0;
}

void layer_order_and_cache_ownership() {
  Fixture fixture;
  const auto result = fixture.draw();
  assert(result.background_visible && result.live_petal_visible);
  assert(result.title_visible && result.quantity_visible && result.badge_visible);
  assert(result.tooltip_visible && result.transformed);
  assert(result.title_cache_invalidated && result.quantity_cache_invalidated);
  assert(result.badge_cache_invalidated);
  assert(!fixture.card.title_dirty);
  assert(!fixture.card.title.draw_cached);
  assert(!fixture.card.quantity_label.draw_cached);
  assert(!fixture.card.badge_label.draw_cached);
  assert(fixture.host.events.front() == 'L');
  assert(fixture.host.events.back() == 'T');
  assert(fixture.host.tooltip_checked_labels);
  const auto title = fixture.card.title.text.text();
  const auto badge = fixture.card.badge_label.text.text();
  assert(first(fixture.host.measured, title) < first(fixture.host.measured, badge));
  assert(first(fixture.host.measured, badge) <
         first(fixture.host.measured, fixture.card.quantity_label.text.text()));
  const input::Affine centered{1, 0, 0, 1, 35, 35};
  const input::Affine live{1, 0, 0, 1, 35, 30};
  const input::Affine identity{1, 0, 0, 1, 0, 0};
  assert((fixture.host.live_parent == live));
  assert((fixture.host.tooltip_parent == centered));
  assert((fixture.paint.local == identity));
  assert(fixture.paint.affine_dirty);
  assert(fixture.paint.round_join_cached && fixture.paint.round_cap_cached);

  fixture.card.title.draw_cached = true;
  fixture.card.quantity_label.draw_cached = true;
  fixture.card.badge_label.draw_cached = true;
  fixture.host.events.clear();
  fixture.host.measured.clear();
  const auto retained = fixture.draw();
  assert(!retained.title_cache_invalidated && !retained.quantity_cache_invalidated);
  assert(!retained.badge_cache_invalidated);
  assert(fixture.card.title.draw_cached && fixture.card.quantity_label.draw_cached);
  assert(fixture.card.badge_label.draw_cached);
}

void centered_frames_and_live_reads() {
  Fixture fixture;
  fixture.card.set_side(140);
  fixture.paint.local = {2, 1, -1, 3, 10, 20};
  const auto original = fixture.paint.local;
  fixture.host.live_mutates_frame = true;
  fixture.host.live_changed_title = true;
  const auto result = fixture.draw();
  const input::Affine centered{2, 1, -1, 3, 80, 300};
  const input::Affine live{4, 2, -2, 6, 90, 270};
  assert((fixture.host.live_parent == live));
  assert((fixture.host.tooltip_parent == centered));
  assert((fixture.quantity_paint.text.parent == centered));
  assert((fixture.badge_paint.parent == centered));
  assert((fixture.paint.local == original));
  assert(fixture.card.title_dirty && !result.title_visible);
  assert(result.quantity_visible && result.badge_visible);
}

void composed_parent_is_explicit_boundary() {
  Fixture fixture;
  fixture.paint.compose = true;
  fixture.paint.parent = {3, 0, 0, 2, 5, 7};
  const auto original = fixture.paint.local;
  const auto result = fixture.draw();
  assert(!result.supported);
  assert(fixture.commands.command_size() == 0);
  assert((fixture.paint.local == original));
  assert(fixture.card.title_dirty);
  assert(fixture.host.events.empty());
  fixture.paint.compose = false;
  fixture.card.set_descriptor({1, 10});
  assert(!fixture.draw().supported);
  assert(fixture.commands.command_size() == 0);
}

void missing_dependencies_and_type_zero() {
  Fixture fixture;
  fixture.card.show_title = false;
  fixture.card.show_background = false;
  fixture.card.badge_enabled = false;
  fixture.card.quantity = 1;
  fixture.card.motion.badge_scale = 0;
  fixture.card.motion.quantity_alpha = 0;
  const auto skipped = fixture.draw(false);
  assert(!skipped.background_visible && !skipped.live_petal_visible);
  assert(!skipped.title_visible && !skipped.quantity_visible);
  assert(!skipped.badge_visible && !skipped.tooltip_visible);
  assert(fixture.host.events.empty());
  assert(fixture.card.title_dirty);

  fixture.card.set_descriptor({0, 0});
  fixture.card.tooltip_active = false;
  fixture.card.motion.tooltip_alpha = 0;
  const auto zero = fixture.draw(true, false, 16);
  assert(!zero.live_petal_visible && !zero.tooltip_visible);
  assert(fixture.host.events.empty());
  fixture.card.set_descriptor({1, 0});
  fixture.card.tooltip_active = true;
  const auto absent = ui::render_petal_card_layers(
      fixture.commands, fixture.card, fixture.backgrounds, fixture.paint,
      {}, false, false, 16);
  assert(!absent.title_visible && !absent.quantity_visible);
  assert(fixture.card.motion.tooltip_alpha > 0);
}

void frame_restore_is_lazy() {
  static render::CanvasCommands commands;
  commands.reset();
  ui::PetalCardBackgroundPaint paint{
      .canvas = 77, .local = {2, 0, 0, 3, 10, 20},
      .synchronized_transform = {1, 0, 0, 1, 400, 500}};
  const auto frame = ui::begin_petal_card_frame(commands, paint, 70);
  const auto synchronized = paint.synchronized_transform;
  const auto size = commands.command_size();
  ui::restore_petal_card_frame(paint, frame);
  assert(commands.command_size() == size);
  assert((paint.local == frame.original));
  assert((paint.synchronized_transform == synchronized));
  assert(paint.affine_dirty);
}
}  // namespace

int main() {
  layer_order_and_cache_ownership();
  centered_frames_and_live_reads();
  composed_parent_is_explicit_boundary();
  missing_dependencies_and_type_zero();
  frame_restore_is_lazy();
}
