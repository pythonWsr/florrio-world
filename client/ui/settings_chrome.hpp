#pragma once

#include "render/text_measurement.hpp"
#include "ui/button.hpp"
#include "ui/checkbox.hpp"
#include "ui/settings.hpp"

#include <array>
#include <optional>
#include <string_view>

namespace florr::client::ui {

struct SettingsChromeInput {
  CheckboxConstraints constraints{};
  CheckboxTextMetrics title{};
  bool touch_layout{};
};

struct SettingsChromeMetrics {
  CheckboxSizeRange size{};
  CheckboxSizeRange title_row{};
  CheckboxSizeRange tabs_row{};
  CheckboxConstraints title_constraints{};
  CheckboxConstraints tabs_constraints{};
  CheckboxExtent title{};
  input::Point title_origin{};
  input::Point close_origin{};
  float close_side{};
  input::Point tabs_origin{};
  CheckboxExtent tabs_backdrop{};
  input::Point first_tab_origin{};
};

// Shared title/close/tab subtree only. Selected page content and the wrapper's
// outer/background/focus lifetime are deliberately not part of this component.
SettingsChromeMetrics measure_settings_chrome(
    const SettingsChromeInput& input) noexcept;

struct SettingsChromeView {
  std::uint32_t surface{};
  input::Affine transform{1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f};
  ButtonColor tab_color{};
  ButtonColor backdrop_color{};
  bool interactive{};
  std::optional<CheckboxClip> clip{};
};

class SettingsChrome {
 public:
  explicit SettingsChrome(render::TextMeasurer& measurer) noexcept;
  SettingsChrome(const SettingsChrome&) = delete;
  SettingsChrome& operator=(const SettingsChrome&) = delete;
  SettingsChrome(SettingsChrome&&) = delete;
  SettingsChrome& operator=(SettingsChrome&&) = delete;

  void set_labels(std::string_view title,
                  const std::array<std::string_view, 4>& tabs);
  CheckboxSizeRange measure(CheckboxConstraints constraints,
                            bool touch_layout) noexcept;
  void set_selected_tab(SettingsTab tab) noexcept;
  SettingsTab selected_tab() const noexcept { return selected_; }

  void render(render::CanvasCommands& commands, input::InputRegistry& registry,
              const SettingsChromeView& view) noexcept;
  // The shared wrapper commits the requested tab after drawing, not per-button.
  std::optional<SettingsTab> commit_tab_selection() noexcept;
  bool take_close_request() noexcept;
  void release(render::CanvasCommands& commands,
               input::InputRegistry& registry) noexcept;
  const SettingsChromeMetrics& metrics() const noexcept { return metrics_; }

  static constexpr input::InputTargetId close_target_id{0x53434c53u};
  static constexpr std::array<input::InputTargetId, 4> tab_target_ids{{
      {0x5354474du}, {0x53544752u}, {0x5354434fu}, {0x53544352u}}};

 private:
  CheckboxTextMetrics text_metrics(render::MeasuredText& text) noexcept;
  void draw_text(render::CanvasCommands& commands, std::uint32_t surface,
                 input::Affine transform, render::MeasuredText& text) noexcept;
  void draw_close_icon(render::CanvasCommands& commands, std::uint32_t surface,
                       input::Affine transform, float side) noexcept;

  render::TextMeasurer& measurer_;
  render::MeasuredText title_{{}, 24.0f};
  std::array<render::MeasuredText, 4> labels_{};
  ButtonControl close_{};
  std::array<ButtonControl, 4> tabs_{};
  SettingsChromeMetrics metrics_{};
  SettingsTab selected_{};
  SettingsTab requested_{};
  std::optional<std::uint32_t> close_path_{};
  bool close_requested_{};
};

bool close_settings_page(std::uint32_t& current_page,
                         std::uint32_t wrapper_page,
                         bool close_requested) noexcept;

}  // namespace florr::client::ui
