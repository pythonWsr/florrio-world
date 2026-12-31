#pragma once

#include "render/text_measurement.hpp"
#include "ui/checkbox.hpp"
#include "ui/settings_panel.hpp"
#include "ui/settings_scroll_input.hpp"

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace florr::client::ui {

enum class SettingsQuality : std::uint8_t { low, medium, high };

struct SettingsRealmChoice {
  std::string realm;
};

struct SettingsLanguageChoice {
  std::string locale;
};

using SettingsDropdownValue =
    std::variant<SettingsRealmChoice, SettingsLanguageChoice, SettingsQuality>;

struct SettingsDropdownOption {
  render::MeasuredText label;
  SettingsDropdownValue value;
  float outline_ratio{0.12f};
};

struct SettingsDropdownLabels {
  std::string_view title;
  std::string_view automatic;
  std::array<std::string_view, 3> quality;
  std::array<std::string_view, 3> realm{};
};

struct SettingsDropdownSizing {
  float height{20.0f};
  bool fill_width{true};
  bool fit_options{};
};

struct SettingsDropdownState {
  std::uint32_t selected{};
  std::uint32_t hover{};
  bool hover_initialized{};
};

enum class SettingsDropdownFocus : std::uint8_t {
  none,
  control,
  scroll_area,
  horizontal_scroll_control,
  vertical_scroll_control,
  unrelated,
};

struct SettingsDropdownCell {
  CheckboxConstraints constraints{};
  CheckboxSizeRange size{};
};

struct SettingsDropdownMetrics {
  CheckboxSizeRange size{};
  CheckboxConstraints remaining_constraints{};
  std::array<SettingsDropdownCell, 3> cells{};
};

struct SettingsDropdownStyle {
  bool background_visible{true};
  CheckboxColor fill{221, 221, 221};
  CheckboxColor stroke{51, 51, 51};
  CheckboxColor arrow{};
  float line_width{3.0f};
  CheckboxPalette palette{};
};

struct SettingsDropdownPaintContext {
  std::uint32_t canvas{};
  input::Affine transform{1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f};
  input::Affine synchronized_transform{};
  CheckboxCanvasState text_state{};
  bool transform_pending{true};
  double alpha{1.0};
};

struct SettingsDropdownRowView {
  SettingsDropdownMetrics metrics{};
  CheckboxAlignment vertical_alignment{};
  std::optional<CheckboxClip> clip{};
  input::Point clip_origin{};
  SettingsDropdownFocus focus{};
  SettingsDropdownStyle style{};
};

struct SettingsDropdownPopupAnchor {
  input::Point origin{};
  input::Point scale{};
  float allocated_width{};
};

struct SettingsDropdownPopupRuntime {
  SettingsScrollMotion motion{};
  SettingsScrollbars scrollbars{};
  SettingsScrollCapture capture{};
  input::PointerTarget target{};
  input::PointerTarget horizontal_target{};
  input::PointerTarget vertical_target{};
  std::vector<SettingsScrollPointer> pointers{};
  std::vector<SettingsScrollPointerId> activated{};
  bool expanded{};

  SettingsDropdownFocus focus(const input::InputRegistry& registry,
                              const input::PointerTarget& control) const noexcept;
  void release_focus(input::InputRegistry& registry,
                     const input::PointerTarget& control) noexcept;
  void release(input::InputRegistry& registry) noexcept;
};

struct SettingsDropdownPopupInput {
  input::Point mouse{-1000.0f, -1000.0f};
  bool mouse_held{};
  std::span<const SettingsScrollPointerId> activated{};
  std::span<const SettingsScrollPointer> pointers{};
  void* clip_context{};
  bool (*inside_carried_clip)(void* context, input::Point point) noexcept{};
};

struct SettingsDropdownPopupView {
  SettingsDropdownPopupAnchor anchor{};
  SettingsDropdownFocus focus{};
  bool up{};
  bool down{};
  SettingsDropdownStyle style{};
  SettingsDropdownPopupInput input{};
  SettingsScrollFrame scroll{};
  SettingsScrollbarFrame scrollbars{};
  input::InputRegistry* registry{};
  std::optional<input::ScreenClip> input_clip{};
};

struct SettingsDropdownPopupGeometry {
  input::Point origin{};
  CheckboxExtent viewport{};
  CheckboxExtent content{};
  float row_text_height{};
};

struct SettingsDropdownPopupResult {
  SettingsDropdownFocus focus{};
  std::optional<SettingsDropdownPopupGeometry> geometry{};
};

// Focus/capture ownership and callbacks remain separate from paint state.
class SettingsDropdownOwner {
 public:
  SettingsDropdownOwner(render::TextMeasurer& measurer, SettingsDropdown kind,
                        SettingsDropdownLabels labels,
                        std::uint32_t selected_index);
  SettingsDropdownOwner(const SettingsDropdownOwner&) = delete;
  SettingsDropdownOwner& operator=(const SettingsDropdownOwner&) = delete;
  SettingsDropdownOwner(SettingsDropdownOwner&&) = delete;
  SettingsDropdownOwner& operator=(SettingsDropdownOwner&&) = delete;

  void set_labels(SettingsDropdownLabels labels);
  void set_sizing(SettingsDropdownSizing sizing) noexcept { sizing_ = sizing; }
  SettingsDropdownSizing sizing() const noexcept { return sizing_; }
  void restore_state(SettingsDropdownState state) noexcept { state_ = state; }
  SettingsDropdownState state() const noexcept { return state_; }
  SettingsDropdown kind() const noexcept { return kind_; }
  const render::MeasuredText& label() const noexcept { return label_; }
  std::span<const SettingsDropdownOption> options() const noexcept {
    return options_;
  }

  SettingsDropdownMetrics measure(CheckboxConstraints constraints) noexcept;
  void render_closed(render::CanvasCommands& commands,
                     SettingsDropdownPaintContext& context,
                     CheckboxExtent extent, SettingsDropdownFocus focus,
                     const SettingsDropdownStyle& style = {}) noexcept;
  std::optional<SettingsDropdownPopupAnchor> render_row(
      render::CanvasCommands& commands, SettingsDropdownPaintContext& context,
      const SettingsDropdownRowView& view) noexcept;
  SettingsDropdownPopupResult render_popup(
      render::CanvasCommands& commands, SettingsDropdownPaintContext& context,
      SettingsDropdownPopupRuntime& runtime,
      const SettingsDropdownPopupView& view) noexcept;
  bool advance_popup_keyboard(SettingsDropdownFocus focus, bool up,
                              bool down) noexcept;
  SettingsDropdownFocus advance_control(
      input::InputRegistry& registry, input::PointerTarget& control,
      SettingsDropdownPopupRuntime& runtime) noexcept;
  SettingsDropdownFocus release_focus(SettingsDropdownFocus focus) const noexcept;

  static bool owns_focus(SettingsDropdownFocus focus) noexcept;

 private:
  float measure_option(SettingsDropdownOption& option) noexcept;
  void resize_option_text(SettingsDropdownOption& option) noexcept;
  float measure_control_width(float remaining_minimum_width) noexcept;

  render::TextMeasurer& measurer_;
  SettingsDropdown kind_;
  render::MeasuredText label_{{}, 16.0f};
  std::vector<SettingsDropdownOption> options_;
  SettingsDropdownSizing sizing_{};
  SettingsDropdownState state_{};
};

}  // namespace florr::client::ui
