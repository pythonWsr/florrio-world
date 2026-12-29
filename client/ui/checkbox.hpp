#pragma once

#include "core/scalar_animation.hpp"
#include "input/registry.hpp"
#include "render/canvas_commands.hpp"
#include "render/text_measurement.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>

namespace florr::client::ui {

using CheckboxColor = std::array<std::uint8_t, 3>;
using CheckboxColorModulator = CheckboxColor (*)(void* context,
                                                 CheckboxColor source) noexcept;

struct CheckboxColorTransform {
  bool grayscale{};
  // RGB is premultiplied by alpha by the owning renderer. The byte pipeline
  // adds these channels to the attenuated source without clamping.
  std::array<std::uint8_t, 4> premultiplied_tint{};

  CheckboxColor apply(CheckboxColor source) const noexcept;
};

struct CheckboxPalette {
  CheckboxColor box_fill{102, 102, 102};
  CheckboxColor box_stroke{51, 51, 51};
  CheckboxColor inner_fill{221, 221, 221};
  CheckboxColorTransform transform{};
  void* modulation_context{};
  CheckboxColorModulator modulate{};

  CheckboxColor apply(CheckboxColor source) const noexcept;
};

// The binding is deliberately callback-based.  Settings, profile fields and
// other checkbox users retain ownership of their storage and dirty protocol.
struct CheckboxBinding {
  void* context{};
  bool (*read)(void* context) noexcept{};
  bool (*write)(void* context, bool value) noexcept{};
  bool value{};
  bool initialized{};

  bool checked() const noexcept;
  bool toggle() noexcept;
};

struct CheckboxAnimation {
  float progress{};
  double timestamp{};
  bool timestamp_present{};
};

// f2224's checked-indicator transition.  The elapsed time is narrowed to
// float before applying the exponential rate, as in the Wasm expression.
void update_checkbox_animation(CheckboxAnimation& animation, bool checked,
                               core::ScalarClock clock) noexcept;

struct CheckboxExtent {
  float width{};
  float height{};

  bool operator==(const CheckboxExtent&) const = default;
};

struct CheckboxConstraints {
  CheckboxExtent minimum{};
  CheckboxExtent maximum{};
};

struct CheckboxSizeRange {
  CheckboxExtent minimum{};
  CheckboxExtent preferred{};
  CheckboxExtent maximum{};
};

struct CheckboxTextMetrics {
  float measured_width{};
  float font_size{};
  float outline_ratio{};
};

CheckboxExtent measure_checkbox_text(CheckboxTextMetrics text) noexcept;

struct CheckboxLayoutInput {
  CheckboxConstraints constraints{};
  CheckboxTextMetrics label{};
};

// f2054's content row: a 35px indicator cell, 5px gap, label, 20px gap,
// and a 30px-high attachment. Its height is at least 35px and expands for
// taller labels. Text metrics belong to the renderer, not the animation.
struct CheckboxLayoutMetrics {
  CheckboxSizeRange size{};
  CheckboxExtent indicator{35.0f, 35.0f};
  CheckboxExtent label{};
  CheckboxSizeRange attachment{};
  CheckboxConstraints label_constraints{};
  CheckboxConstraints attachment_constraints{};
};

CheckboxLayoutMetrics measure_checkbox_layout(
    const CheckboxLayoutInput& input) noexcept;

struct CheckboxRowLayoutInput {
  CheckboxConstraints constraints{};
  CheckboxTextMetrics title{};
  CheckboxTextMetrics label{};
};

struct CheckboxRowLayoutMetrics {
  CheckboxSizeRange size{};
  CheckboxExtent title{};
  CheckboxConstraints content_constraints{};
  CheckboxLayoutMetrics content{};
};

// f1212 wraps the content row with its title and 20px horizontal/10px
// vertical content insets.
CheckboxRowLayoutMetrics measure_checkbox_row_layout(
    const CheckboxRowLayoutInput& input) noexcept;

struct CheckboxCanvasState {
  bool round_join_cached{};
  bool round_cap_cached{};
};

struct CheckboxFontBounds {
  float top{};
  float bottom{};
};

CheckboxFontBounds checkbox_fallback_font_bounds(float font_size) noexcept;

struct CheckboxTextView {
  std::uint32_t context{};
  std::string_view text{};
  CheckboxTextMetrics metrics{};
  CheckboxColor fill{255, 255, 255};
  CheckboxColor stroke{};
  CheckboxPalette palette{};
  std::optional<CheckboxFontBounds> font_bounds{};
  float left{};
  float top{};
};

// f401's outlined text uses the existing Canvas stream and preserves parent
// drawing state. The caller owns text/font measurement and affine composition.
void render_checkbox_text(render::CanvasCommands& commands,
                          const CheckboxCanvasState& state,
                          const CheckboxTextView& view) noexcept;

struct CheckboxMeasuredTextView {
  std::uint32_t context{};
  float outline_ratio{};
  CheckboxColor fill{255, 255, 255};
  CheckboxColor stroke{};
  CheckboxPalette palette{};
  std::optional<input::Affine> pending_transform{};
};

// The measured owner preserves the original save/measure/synchronise ordering.
// The measurement host owns any separate measurement-surface commands.
void render_measured_checkbox_text(
    render::CanvasCommands& commands, const CheckboxCanvasState& state,
    render::TextMeasurer& measurer, render::MeasuredText& text,
    const CheckboxMeasuredTextView& view) noexcept;

// f679 centers the title within the allocated row width.
void render_checkbox_title(render::CanvasCommands& commands,
                           const CheckboxCanvasState& state,
                           CheckboxTextView view,
                           float allocated_width) noexcept;

struct CheckboxSquareView {
  std::uint32_t context{};
  float progress{};
  CheckboxPalette palette{};
  std::optional<input::Affine> pending_transform{};
};

// Emits only the confirmed 25-by-25 square and 20-by-20 checked indicator.
// The surrounding renderer retains affine composition; a pending transform
// synchronizes after path setup, before the square is added.
void render_checkbox_square(render::CanvasCommands& commands,
                            CheckboxCanvasState& state,
                            const CheckboxSquareView& view) noexcept;

enum class CheckboxAlignment : std::uint8_t {
  start = 0,
  center = 1,
  end = 2,
};

struct CheckboxClip {
  float left{};
  float top{};
  float width{};
  float height{};
};

struct CheckboxPlacedCell {
  input::Point origin{};
  CheckboxExtent extent{};
  bool visible{};
};

struct CheckboxRowPlacementInput {
  CheckboxRowLayoutInput layout{};
  input::Point origin{};
  CheckboxAlignment horizontal{};
  CheckboxAlignment vertical{};
  std::optional<CheckboxClip> clip{};
};

struct CheckboxRowPlacement {
  CheckboxRowLayoutMetrics metrics{};
  CheckboxPlacedCell title{};
  CheckboxPlacedCell indicator{};
  CheckboxPlacedCell label{};
  CheckboxPlacedCell attachment{};
};

// f2224 positions the cached title/content rows, then the five content cells.
// Culling uses the constrained cell bounds; it does not clip their drawing.
CheckboxRowPlacement arrange_checkbox_row(
    const CheckboxRowPlacementInput& input) noexcept;

struct CheckboxAttachmentRenderer {
  void* context{};
  void (*draw)(void* context, render::CanvasCommands& commands,
               std::uint32_t canvas, const input::Affine& transform,
               CheckboxExtent extent) noexcept{};
};

struct CheckboxRowView {
  std::uint32_t context{};
  input::Affine transform{1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f};
  CheckboxRowPlacement placement{};
  CheckboxTextView title{};
  CheckboxTextView label{};
  CheckboxSquareView indicator{};
  CheckboxAttachmentRenderer attachment{};
};

// Reuses the original Canvas stream. The attachment retains its own editor
// and focus lifetime; this wrapper only supplies its measured local frame.
std::optional<input::Rectangle> render_checkbox_row(
    render::CanvasCommands& commands, const CheckboxCanvasState& state,
    const CheckboxRowView& view) noexcept;

struct CheckboxControl {
  CheckboxBinding binding{};
  input::PointerTarget pointer{};
  CheckboxAnimation animation{};
};

void register_checkbox(input::InputRegistry& registry, CheckboxControl& control,
                       const input::Rectangle& region) noexcept;

struct CheckboxActivation {
  input::InputGeneration generation{};
  bool primary_released{};
  std::uint32_t completed_touches{};
};

// Touch routing remains owned by the input dispatcher. A nonzero completion
// count and a mouse release both cause at most one toggle per invocation.
bool activate_checkbox(CheckboxBinding& binding,
                       const CheckboxActivation& activation,
                       input::InputGeneration generation) noexcept;

bool activate_checkbox(CheckboxControl& control,
                       input::InputGeneration generation) noexcept;

}  // namespace florr::client::ui
