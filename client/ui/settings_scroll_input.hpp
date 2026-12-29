#pragma once

#include "ui/settings_scrollbars.hpp"

#include <optional>
#include <span>

namespace florr::client::ui {

struct SettingsScrollCapture {
  std::optional<SettingsScrollPointerId> pointer{};
  input::Point previous{};
};

struct SettingsScrollCaptureInput {
  // Present only when the router has exactly one active pointer. The router
  // resolves its live position before calling this stage.
  std::optional<SettingsScrollPointer> sole_active{};
  std::span<const SettingsScrollPointer> live_pointers{};
};

// Returns previous-minus-current framebuffer movement. Acquisition resets
// inertia and contributes zero movement; an existing live capture wins over a
// different sole_active pointer. Multi-pointer gestures remain a separate stage.
std::optional<input::Point> advance_settings_scroll_capture(
    SettingsScrollCapture& capture, SettingsScrollMotion& motion,
    const SettingsScrollCaptureInput& frame) noexcept;

struct SettingsScrollContentGeometry {
  input::Affine transform{};
  CheckboxClip local_clip{};
};

// The viewport is already in framebuffer coordinates. Content painting uses
// this absolute transform rather than composing the parent's matrix twice.
SettingsScrollContentGeometry settings_scroll_content_geometry(
    input::Point viewport_origin, CheckboxExtent viewport,
    const SettingsScrollMotion& motion) noexcept;

}  // namespace florr::client::ui
