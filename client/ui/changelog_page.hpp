#pragma once

#include "core/scalar_animation.hpp"
#include "input/registry.hpp"
#include "render/text_measurement.hpp"
#include "ui/button.hpp"
#include "ui/navigation.hpp"
#include "ui/settings_panel.hpp"
#include "ui/settings_scroll.hpp"
#include "ui/settings_scroll_input.hpp"
#include "ui/settings_scrollbars.hpp"
#include "ui/viewport.hpp"
#include "ui/wrapped_text.hpp"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace florr::client::ui {

// The complete typed Changelog overlay. The embedded changelog format is
// parsed into date sections and TAB-prefixed entry lines; line wrapping,
// vertical layout, scrolling, animation, hit testing and drawing stay here.
class ChangelogPage {
 public:
  ChangelogPage(render::TextMeasurer& measurer,
                render::TextMeasurementHost host,
                core::ScalarClock clock);
  ChangelogPage(const ChangelogPage&) = delete;
  ChangelogPage& operator=(const ChangelogPage&) = delete;
  ChangelogPage(ChangelogPage&&) = delete;
  ChangelogPage& operator=(ChangelogPage&&) = delete;

  void set_title(std::string_view title);
  void set_bottom_label(std::string_view text);
  // Copies the source and schedules layout for the next frame. The host
  // passes core::changelog_resource(locale) or a browser override.
  void set_source(std::string_view source);
  bool rendered() const noexcept { return rendered_; }
  float panel_alpha() const noexcept {
    return static_cast<float>(panel_motion_.alpha);
  }
  float scroll_offset() const noexcept { return scroll_.displayed.y; }
  float content_height() const noexcept { return content_height_; }

  void frame(render::CanvasCommands& commands, input::InputRegistry& registry,
             PageSelection& selection, const UiViewport& viewport,
             double delta_ms, const input::PointerFrame& pointer,
             input::Point wheel, UiDevice device, std::uint32_t surface);
  void release(render::CanvasCommands& commands,
               input::InputRegistry& registry) noexcept;

  static constexpr input::InputTargetId close_target_id{0x43484c53u};

 private:
  struct Section {
    std::string heading;
    std::vector<WrappedText> paragraphs;
    float heading_baseline{};
    float separator_offset{};
  };

  void rebuild_layout();
  void advance_scroll(const UiViewport& viewport,
                      const input::PointerFrame& pointer, input::Point wheel,
                      double delta_ms, UiDevice device, bool interactive,
                      input::Point panel_origin) noexcept;

  render::TextMeasurer& measurer_;
  render::TextMeasurementHost host_;
  core::ScalarClock clock_;
  SettingsPanelMotion panel_motion_{};
  SettingsScrollMotion scroll_{};
  SettingsScrollbars scrollbars_{};
  SettingsScrollCapture capture_{};
  SettingsScrollbarLayout last_scrollbars_{};
  ButtonControl close_{};
  CheckboxCanvasState canvas_state_{};
  std::string source_;
  std::string title_;
  std::string bottom_label_;
  std::vector<Section> sections_;
  float footer_baseline_{};
  float content_height_{};
  bool layout_dirty_{true};
  bool rendered_{};
  bool round_cap_cached_{};
};

}  // namespace florr::client::ui
