#pragma once

#include "ui/settings_scroll.hpp"
#include "ui/viewport.hpp"

#include <cstdint>
#include <optional>
#include <span>

namespace florr::client::render {
class CanvasCommands;
}

namespace florr::client::ui {

struct SettingsScrollPointerId {
  enum class Kind { mouse, touch };
  Kind kind{};
  std::int64_t touch_id{};

  bool operator==(const SettingsScrollPointerId&) const = default;
};

struct SettingsScrollPointer {
  SettingsScrollPointerId id{};
  input::Point position{};
};

struct SettingsScrollbar {
  float opacity{};
  std::optional<SettingsScrollPointerId> captured{};
  input::Point previous_pointer{};
};

struct SettingsScrollbars {
  SettingsScrollbar horizontal{};
  SettingsScrollbar vertical{};
};

struct SettingsScrollbarFrame {
  input::Point origin{};
  CheckboxExtent viewport{};
  CheckboxExtent content{};
  PixelExtent surface_pixels{};
  float render_scale{1.0f};
  float padding{};
  UiDevice device{};
  bool desktop_pointer_available{true};
  double elapsed_ms{};
  core::ScalarClock clock{};
  std::span<const SettingsScrollPointer> pointers{};
  // The router supplies the first active pointer owned by each thumb, in its
  // original ordering. Existing captures are resolved from pointers first.
  std::optional<SettingsScrollPointerId> activated_horizontal{};
  std::optional<SettingsScrollPointerId> activated_vertical{};
};

struct SettingsScrollbarThumb {
  bool visible{};
  bool interactive{};
  bool retain_capture{};
  float opacity{};
  float line_width{};
  float track_length{};
  input::Point start{};
  input::Point end{};
  CheckboxClip bounds{};
};

struct SettingsScrollbarLayout {
  SettingsScrollbarThumb horizontal{};
  SettingsScrollbarThumb vertical{};
};

// Width-fit Settings configuration only. Numerical scrolling runs before this
// stage, so a thumb drag updates the target for the following frame.
SettingsScrollbarLayout advance_settings_scrollbars(
    SettingsScrollbars& scrollbars, SettingsScrollMotion& motion,
    const SettingsScrollbarFrame& frame) noexcept;

struct SettingsScrollbarPaint {
  std::uint32_t surface{};
  input::Affine transform{1, 0, 0, 1, 0, 0};
  input::Affine synchronized_transform{1, 0, 0, 1, 0, 0};
  double alpha{1.0};
  bool round_cap_cached{};
  CheckboxPalette palette{};
};

void render_settings_scrollbars(render::CanvasCommands& commands,
                                const SettingsScrollbarLayout& layout,
                                const SettingsScrollbarPaint& paint) noexcept;

}  // namespace florr::client::ui
