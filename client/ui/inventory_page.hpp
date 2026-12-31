#pragma once

#include "core/localization.hpp"
#include "core/scalar_animation.hpp"
#include "input/registry.hpp"
#include "net/packet_reader.hpp"
#include "render/canvas_commands.hpp"
#include "ui/button.hpp"
#include "ui/inventory_content.hpp"
#include "ui/inventory_rarity_layout.hpp"
#include "ui/inventory_search.hpp"
#include "ui/inventory_type_layout.hpp"
#include "ui/inventory_type_order.hpp"
#include "ui/navigation.hpp"
#include "ui/viewport.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace florr::client::ui {

// The toolbar descriptor assigns Inventory page id 4. It is kept here until
// navigation owns a shared page-id enum.
inline constexpr PageId inventory_page_id = 4;

struct InventoryPageCallbacks {
  void* context{};

  // The source is borrowed for the duration of frame(). It supplies the
  // profile, owned quantities and controller reservations already decoded by
  // the host. InventoryPage adds its persistent search predicate on top.
  InventoryCellSource* (*source)(void* context) noexcept{};
  std::span<const std::uint8_t> (*sorted_types)(
      void* context) noexcept{};
  std::span<const InventoryOwnedQuantities> (*quantities)(
      void* context) noexcept{};

  // Card pixels are owned by the recovered petal renderer. A null renderer is
  // an explicit unsupported boundary: the page never draws placeholder
  // petal geometry.
  bool (*draw_card)(void* context, render::CanvasCommands& commands,
                    InventoryCellState& cell, const input::Affine& transform,
                    double delta_ms, std::uint32_t surface) noexcept{};
  void (*card_released)(void* context, net::TypeRarity descriptor) noexcept{};
};

struct InventoryPageMetrics {
  CheckboxSizeRange content;
  std::size_t visible_cells{};
  std::size_t registered_cells{};
  bool supported{};
};

struct InventoryPanelMotion {
  float alpha{};
};

void advance_inventory_panel(InventoryPanelMotion& motion, float elapsed_ms,
                             bool open) noexcept;
bool inventory_panel_visible(InventoryPanelMotion motion) noexcept;
bool inventory_panel_interactive(InventoryPanelMotion motion,
                                 bool open) noexcept;

// Owns the outer Inventory overlay. Persistent inventory/card state remains in
// the existing foundation owners and is updated before each visible frame.
// This class deliberately does not infer inventory from the current server:
// callers provide the decoded profile source and sorted type/quantity spans.
class InventoryPage {
 public:
  InventoryPage(core::LocalizationCatalog& catalog, core::ScalarClock clock,
                bool initial_touch_layout = false,
                InventoryPageCallbacks callbacks = {}) noexcept;
  InventoryPage(const InventoryPage&) = delete;
  InventoryPage& operator=(const InventoryPage&) = delete;
  InventoryPage(InventoryPage&&) = delete;
  InventoryPage& operator=(InventoryPage&&) = delete;

  void set_callbacks(InventoryPageCallbacks callbacks) noexcept {
    callbacks_ = callbacks;
  }
  void set_query(std::string_view query);
  void clear_query();
  [[nodiscard]] std::string_view query() const noexcept {
    return search_.query();
  }

  void frame(render::CanvasCommands& commands, input::InputRegistry& registry,
             PageSelection& selection, const UiViewport& viewport,
             double delta_ms, const input::PointerFrame& pointer,
             input::Point wheel, UiDevice device, std::uint32_t surface);
  void release(render::CanvasCommands& commands,
               input::InputRegistry& registry) noexcept;

  [[nodiscard]] bool rendered() const noexcept { return rendered_; }
  [[nodiscard]] bool supported() const noexcept { return metrics_.supported; }
  [[nodiscard]] float panel_alpha() const noexcept { return motion_.alpha; }
  [[nodiscard]] float scroll_offset() const noexcept { return scroll_y_; }
  [[nodiscard]] const InventoryPageMetrics& metrics() const noexcept {
    return metrics_;
  }
  [[nodiscard]] const InventoryContent& content() const noexcept {
    return content_;
  }
  [[nodiscard]] const InventoryRarityStoreLayout& rarity_layout() const noexcept {
    return rarity_layout_;
  }
  [[nodiscard]] const InventoryTypeGridLayout& type_layout() const noexcept {
    return type_layout_;
  }

  static constexpr input::InputTargetId close_target_id{0x494e5643u};
  static constexpr input::InputTargetId scroll_target_id{0x494e5653u};

 private:
  class FilteredSource final : public InventoryCellSource {
   public:
    void bind(InventoryCellSource* source, InventorySearch* search,
              core::LocalizationCatalog* catalog) noexcept {
      source_ = source;
      search_ = search;
      catalog_ = catalog;
    }
    [[nodiscard]] bool matches(net::TypeRarity descriptor) override;
    [[nodiscard]] bool profile_present() override;
    [[nodiscard]] std::uint32_t owned(net::TypeRarity descriptor) override;
    [[nodiscard]] std::uint32_t used(net::TypeRarity descriptor) override;

   private:
    InventoryCellSource* source_{};
    InventorySearch* search_{};
    core::LocalizationCatalog* catalog_{};
  };

  struct CardTarget {
    ButtonControl control{};
    net::TypeRarity descriptor{};
  };

  void invalidate_layout() noexcept;
  void update_content(InventoryCellSource& source,
                      std::span<const std::uint8_t> sorted_types,
                      std::span<const InventoryOwnedQuantities> quantities);
  void advance_scroll(const UiViewport& viewport,
                      input::InputRegistry& registry,
                      const input::PointerFrame& pointer,
                      input::Point wheel, double delta_ms, bool interactive,
                      input::Point panel_origin, float content_height) noexcept;
  void render_rarity_groups(render::CanvasCommands& commands,
                            input::InputRegistry& registry,
                            const InventoryRarityStoreMetrics& metrics,
                            const input::Affine& transform,
                            const CheckboxClip& clip, InventoryCellSource& source,
                            double delta_ms, std::uint32_t surface,
                            bool interactive);
  void render_type_groups(render::CanvasCommands& commands,
                          input::InputRegistry& registry,
                          const InventoryGridMetrics& metrics,
                          const input::Affine& transform,
                          const CheckboxClip& clip, InventoryCellSource& source,
                          double delta_ms, std::uint32_t surface,
                          bool interactive);
  bool draw_cell(render::CanvasCommands& commands, input::InputRegistry& registry,
                 InventoryCellState& cell, input::Affine transform,
                 InventoryCellSource& source, double delta_ms,
                 std::uint32_t surface, bool interactive,
                 std::size_t& registered_cells);

  core::LocalizationCatalog& catalog_;
  core::ScalarClock clock_;
  InventoryPageCallbacks callbacks_{};
  InventoryPanelMotion motion_{};
  InventorySearch search_{};
  InventoryTypeOrder type_order_{};
  InventoryContent content_{};
  InventoryRarityStoreLayout rarity_layout_{};
  InventoryTypeGridLayout type_layout_{};
  FilteredSource filtered_source_{};
  ButtonControl close_{};
  input::PointerTarget scroll_target_{};
  std::array<CardTarget, 1180> card_targets_{};
  bool last_touch_layout_{};
  bool layout_dirty_{true};
  bool rendered_{};
  float scroll_y_{};
  float content_height_{};
  InventoryPageMetrics metrics_{};
  InventoryCellSource* last_source_{};
  std::size_t last_sorted_size_{};
  std::uint64_t last_inventory_hash_{};
  bool last_profile_present_{};
};

}  // namespace florr::client::ui
