#include "core/localization_data.hpp"
#include "ui/inventory_page.hpp"

#include <array>
#include <cassert>
#include <cstdint>
#include <span>

namespace {
using namespace florr::client;

struct Source final : ui::InventoryCellSource {
  bool profile{true};
  std::array<ui::InventoryOwnedQuantities, 119> quantities{};
  std::array<bool, 1190> matches_value{};

  bool matches(net::TypeRarity descriptor) override {
    return descriptor.type < 119 && descriptor.rarity < 10 &&
           matches_value[descriptor.type * 10 + descriptor.rarity];
  }
  bool profile_present() override { return profile; }
  std::uint32_t owned(net::TypeRarity descriptor) override {
    return descriptor.type < quantities.size()
               ? quantities[descriptor.type][descriptor.rarity]
               : 0;
  }
  std::uint32_t used(net::TypeRarity) override { return 0; }
};

struct Fixture {
  core::LocalizationCatalog catalog;
  render::CanvasCommands commands;
  input::InputRegistry registry;
  ui::PageSelection selection{.current = ui::inventory_page_id};
  ui::UiViewport viewport{{1280, 720}, {1280, 720}, 1.0f};
  Source source;
  std::array<std::uint8_t, 3> sorted{1, 2, 3};
  unsigned draw_calls{};
  unsigned releases{};
  ui::InventoryPage page;

  Fixture()
      : page(catalog,
             core::ScalarClock{this, [](void*) noexcept { return 1000.0; }},
             false,
             {.context = this,
              .source = [](void* value) noexcept -> ui::InventoryCellSource* {
                return &static_cast<Fixture*>(value)->source;
              },
              .sorted_types = [](void* value) noexcept {
                return std::span<const std::uint8_t>(
                    static_cast<Fixture*>(value)->sorted);
              },
              .quantities = [](void* value) noexcept {
                return std::span<const ui::InventoryOwnedQuantities>(
                    static_cast<Fixture*>(value)->source.quantities);
              },
              .draw_card =
                  [](void* value, render::CanvasCommands&, ui::InventoryCellState&,
                     const input::Affine&, double, std::uint32_t) noexcept {
                    ++static_cast<Fixture*>(value)->draw_calls;
                    return true;
                  },
              .card_released =
                  [](void* value, net::TypeRarity) noexcept {
                    ++static_cast<Fixture*>(value)->releases;
                  }}) {
    catalog.load_resources(core::resources());
    catalog.select_locale("en-US");
    for (auto& value : source.matches_value) value = true;
    source.quantities[1][9] = 3;
    source.quantities[2][5] = 1;
  }

  void frame(input::PointerFrame pointer = {}, input::Point wheel = {}) {
    commands.clear();
    registry.dispatch_frame(pointer);
    page.frame(commands, registry, selection, viewport, 16.0, pointer, wheel,
               ui::UiDevice::desktop, 9);
  }

  void settle() {
    for (unsigned index = 0; index < 100; ++index) frame();
  }
};
}  // namespace

int main() {
  ui::InventoryPanelMotion motion;
  assert(!ui::inventory_panel_visible(motion));
  ui::advance_inventory_panel(motion, 16.0f, true);
  assert(motion.alpha > 0.0f && motion.alpha < 1.0f);
  assert(!ui::inventory_panel_interactive(motion, true));
  motion.alpha = 1.0f;
  assert(ui::inventory_panel_interactive(motion, true));
  assert(!ui::inventory_panel_interactive(motion, false));

  static Fixture fixture;
  fixture.settle();
  assert(fixture.page.rendered());
  assert(fixture.page.supported());
  assert(fixture.page.metrics().visible_cells == 2);
  assert(fixture.draw_calls >= 2);
  assert(fixture.page.content().type_groups().size() == 2);
  assert(fixture.commands.command_size() > 0);

  fixture.page.set_query("mjolnir");
  fixture.source.quantities[1][9] = 0;
  fixture.source.quantities[2][5] = 0;
  fixture.source.quantities[94][9] = 1;
  fixture.source.matches_value[94 * 10 + 9] = true;
  fixture.sorted = {94, 2, 3};
  const unsigned before = fixture.draw_calls;
  fixture.frame();
  assert(fixture.page.query() == "mjolnir");
  assert(fixture.page.metrics().visible_cells == 1);
  assert(fixture.draw_calls == before + 1);

  fixture.selection.current = ui::home_page;
  fixture.frame();
  assert(fixture.page.panel_alpha() > 0.0f);
  fixture.page.release(fixture.commands, fixture.registry);
  assert(fixture.registry.previous_registrations().empty());
}
