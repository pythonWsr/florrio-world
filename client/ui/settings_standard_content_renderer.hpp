#pragma once

#include "ui/settings_content.hpp"
#include "ui/settings_dropdown.hpp"
#include "ui/wrapped_text.hpp"

#include <array>
#include <optional>
#include <span>
#include <string_view>

namespace florr::client::ui {

struct SettingsStandardDropdowns {
  SettingsDropdownOwner* language{};
  SettingsDropdownOwner* realm{};
  SettingsDropdownOwner* quality{};

  SettingsDropdownOwner& owner(SettingsDropdown kind) const noexcept;
};

struct SettingsStandardContentMetrics {
  SettingsTab tab{};
  SettingsContentMetrics stack{};
  std::array<std::optional<SettingsDropdownMetrics>, 3> dropdowns{};
};

struct SettingsStandardContentView {
  std::uint32_t context{};
  // Positioned at the inner stack, using the scroll owner's absolute affine.
  input::Affine transform{1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f};
  CheckboxClip clip{};
  input::Point clip_origin{};
  std::optional<input::ScreenClip> input_clip{};
  CheckboxPalette palette{};
  CheckboxCanvasState canvas_state{};
  core::ScalarClock clock{};
  std::array<SettingsDropdownFocus, 3> dropdown_focus{};
  bool interactive{true};
};

struct SettingsStandardCheckboxRegion {
  SettingField field{};
  input::Rectangle region{};
};

struct SettingsStandardDropdownAnchor {
  SettingsDropdown kind{};
  SettingsDropdownPopupAnchor anchor{};
};

struct SettingsStandardContentResult {
  std::array<SettingsStandardCheckboxRegion, 8> checkboxes{};
  std::size_t checkbox_count{};
  std::array<SettingsStandardDropdownAnchor, 2> dropdowns{};
  std::size_t dropdown_count{};

  std::span<const SettingsStandardCheckboxRegion> checkbox_regions() const
      noexcept {
    return {checkboxes.data(), checkbox_count};
  }
  std::span<const SettingsStandardDropdownAnchor> dropdown_anchors() const
      noexcept {
    return {dropdowns.data(), dropdown_count};
  }
};

class SettingsStandardContent {
 public:
  SettingsStandardContent(render::TextMeasurer& measurer,
                          render::TextMeasurementHost host) noexcept;
  SettingsStandardContent(const SettingsStandardContent&) = delete;
  SettingsStandardContent& operator=(const SettingsStandardContent&) = delete;
  SettingsStandardContent(SettingsStandardContent&&) = delete;
  SettingsStandardContent& operator=(SettingsStandardContent&&) = delete;

  void set_label(SettingField field, std::string_view text);
  void set_language_warning(std::string_view text);
  void set_auto_save_help(std::string_view text);
  void bind(SettingField field, CheckboxBinding binding) noexcept;
  CheckboxControl& control(SettingField field) noexcept;
  const CheckboxControl& control(SettingField field) const noexcept;
  void invalidate_measurements() noexcept;

  std::optional<SettingsStandardContentMetrics> measure(
      const SettingsContentInput& input,
      const SettingsStandardDropdowns& dropdowns = {});

  // Popup painting and focus/capture routing remain with the page owner.
  SettingsStandardContentResult render(
      render::CanvasCommands& commands, input::InputRegistry& registry,
      const SettingsStandardContentMetrics& metrics,
      const SettingsStandardContentView& view,
      const SettingsStandardDropdowns& dropdowns = {});

  bool activate(SettingField field, const CheckboxActivation& activation,
                input::InputGeneration generation) noexcept;
  void release(input::InputRegistry& registry) noexcept;

 private:
  struct CheckboxOwner {
    render::MeasuredText label{{}, 16.0f};
    CheckboxControl control{};
  };

  static std::size_t checkbox_index(SettingField field) noexcept;
  CheckboxTextMetrics text_metrics(render::MeasuredText& text) noexcept;

  render::TextMeasurer& measurer_;
  render::TextMeasurementHost host_{};
  std::array<CheckboxOwner, 15> checkboxes_{};
  WrappedText language_warning_{{}, 14.0f};
  render::MeasuredText auto_save_help_{{}, 14.0f};
};

}  // namespace florr::client::ui
