#pragma once

#include "browser/home_scene.hpp"
#include "core/localization.hpp"
#include "render/text_measurement.hpp"
#include "render/vector_icon_renderer.hpp"
#include "ui/home_toolbar_icons.hpp"
#include "ui/home_toolbar_titles.hpp"
#include "ui/text_document.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace florr::client::browser {

// Typed owner state for Account's optional login reminder. An absent value
// means that the owner has not resolved the homepage gates yet, so the
// renderer must not infer state from unrelated authorization data.
struct AccountReminderInput {
  bool current_scene_flag{};
  bool tutorial_active{};
  bool oauth2_data_available{};
  std::optional<std::uint32_t> profile_level{};
  double now_ms{};
  double delta_ms{};
};

// Recovered toolbar providers. The owning scene preserves parent Canvas state
// around icons and flushes queued tooltips after its other drawing.
class HomeToolbarRenderer {
 public:
  HomeToolbarRenderer(render::TextMeasurer& measurer,
                      const core::LocalizationCatalog& catalog) noexcept;

  void set_translation(core::TranslationContext translation) noexcept {
    translation_ = translation;
  }
  void set_color_state(ui::ToolbarIconColorState color) noexcept { color_ = color; }
  ui::CraftToolbarTitleStrategy& craft_title_strategy() noexcept { return craft_title_; }
  void set_account_reminder(std::optional<AccountReminderInput> input) noexcept {
    account_reminder_ = input;
  }

  // Account's reminder is a separate recovery gap.
  bool draw_icon(render::CanvasCommands& commands, const HomeToolbarIconInput& input) noexcept;
  void queue_tooltip(const HomeToolbarIconInput& input, input::Point offset, float alpha) noexcept;
  void flush_tooltips(render::CanvasCommands& commands, const ui::UiViewport& viewport) noexcept;
  std::size_t pending_tooltips() const noexcept { return tooltip_count_; }

  void release(render::CanvasCommands& commands) noexcept;
  void invalidate_surface(std::uint32_t surface) noexcept;
  // Pair with CanvasCommands::reset and a cleared host resource pool.
  void reset() noexcept;

 private:
  struct DirectPath {
    std::uint32_t id{};
    bool emitted{};
  };
  struct QueuedTooltip {
    const ui::TextDocument* document{};
    input::Point anchor{};
    float alpha{};
    std::uint32_t surface{};
    ui::ToolbarGroup group{};
  };

  const ui::TextDocument* title_document(std::size_t slot) noexcept;
  void draw_direct(render::CanvasCommands& commands, DirectPath& path,
                   render::VectorIconPathData geometry, const HomeToolbarIconInput& input,
                   const input::Affine& transform) noexcept;
  void draw_gallery(render::CanvasCommands& commands, const HomeToolbarIconInput& input) noexcept;
  void rasterize_gallery(render::CanvasCommands& commands,
                         const render::VectorIconCacheEntry& entry) noexcept;
  void draw_account_reminder(render::CanvasCommands& commands,
                             const HomeToolbarIconInput& input) noexcept;

  render::TextMeasurer& measurer_;
  const core::LocalizationCatalog& catalog_;
  core::TranslationContext translation_{};
  ui::ToolbarIconColorState color_{};
  std::array<render::VectorIconRenderer, 7> vectors_;
  ui::SettingsIconState settings_{};
  DirectPath shop_{};
  DirectPath discord_{};
  DirectPath qq_{};
  DirectPath gallery_stripes_{};
  std::vector<render::VectorIconCacheEntry> gallery_cache_{};
  ui::HomeToolbarTitles titles_{};
  ui::CraftToolbarTitleStrategy craft_title_{ui::initial_craft_toolbar_title_strategy()};
  std::array<std::optional<ui::TextDocument>, 12> documents_{};
  std::optional<AccountReminderInput> account_reminder_{};
  std::optional<core::TranslationResult> account_reminder_title_{};
  std::optional<bool> account_reminder_red_{};
  std::optional<double> account_reminder_reset_ms_{};
  double account_reminder_phase_{};
  std::optional<ui::TextDocument> account_reminder_document_{};
  std::array<QueuedTooltip, 32> tooltips_{};
  std::size_t tooltip_count_{};
};

}  // namespace florr::client::browser
