#include "core/localization_data.hpp"
#include "ui/inventory_page.hpp"

#include <array>
#include <cstdint>
#include <iostream>
#include <span>

namespace {
using namespace florr::client;

struct Source final : ui::InventoryCellSource {
  std::array<ui::InventoryOwnedQuantities, 119> quantities{};
  bool matches(net::TypeRarity descriptor) override {
    return descriptor.type < 119 && descriptor.rarity < 10;
  }
  bool profile_present() override { return true; }
  std::uint32_t owned(net::TypeRarity descriptor) override {
    return descriptor.type < quantities.size()
               ? quantities[descriptor.type][descriptor.rarity]
               : 0;
  }
  std::uint32_t used(net::TypeRarity) override { return 0; }
};

struct Context {
  Source source;
  std::array<std::uint8_t, 3> order{1, 2, 3};
  unsigned draws{};
};
}  // namespace

int main() {
  core::LocalizationCatalog catalog;
  catalog.load_resources(core::resources());
  catalog.select_locale("en-US");
  Context context;
  context.source.quantities[1][9] = 1;
  context.source.quantities[2][5] = 1;
  ui::InventoryPage page(
      catalog, {nullptr, nullptr}, false,
      {.context = &context,
       .source = [](void* value) noexcept -> ui::InventoryCellSource* {
         return &static_cast<Context*>(value)->source;
       },
       .sorted_types = [](void* value) noexcept {
         return std::span<const std::uint8_t>(
             static_cast<Context*>(value)->order);
       },
       .quantities = [](void* value) noexcept {
         return std::span<const ui::InventoryOwnedQuantities>(
             static_cast<Context*>(value)->source.quantities);
       },
       .draw_card =
           [](void* context, render::CanvasCommands&, ui::InventoryCellState&,
              const input::Affine&, double, std::uint32_t) noexcept {
             ++static_cast<Context*>(context)->draws;
             return true;
           }});
  render::CanvasCommands commands;
  input::InputRegistry registry;
  ui::PageSelection selection{.current = ui::inventory_page_id};
  ui::UiViewport viewport{{1280, 720}, {1280, 720}, 1.0f};
  for (unsigned index = 0; index < 100; ++index) {
    registry.dispatch_frame({});
    page.frame(commands, registry, selection, viewport, 16.0, {}, {},
               ui::UiDevice::desktop, 9);
    commands.clear();
  }
  std::cout << "{\"rendered\":" << (page.rendered() ? "true" : "false")
            << ",\"supported\":" << (page.supported() ? "true" : "false")
            << ",\"visibleCells\":" << page.metrics().visible_cells
            << ",\"drawCalls\":" << context.draws
            << ",\"typeGroups\":" << page.content().type_groups().size()
            << "}\n";
}
