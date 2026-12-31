#pragma once

#include "ui/checkbox.hpp"
#include "ui/petal_card_badge.hpp"
#include "ui/petal_card_motion.hpp"

namespace florr::client::ui {

struct PetalCardBadgeFrame {
  bool enabled{};
  std::uint32_t quantity{};
  float side{};
  float outline_ratio{};
  CheckboxColor rarity_color{};
};

struct PetalCardBadgePaint {
  std::uint32_t canvas{};
  CheckboxCanvasState state{};
  CheckboxColor fill{255, 255, 255};
  CheckboxColor stroke{};
  CheckboxPalette palette{};
  input::Affine parent{1, 0, 0, 1, 0, 0};
  input::Affine synchronized_transform{1, 0, 0, 1, 0, 0};
  bool affine_dirty{};
  float line_width{};
  CheckboxColor path_stroke{};
};

struct PetalCardBadgeDrawing {
  bool visible{};
  bool draw_cache_invalidated{};
};

// The caller retains text, motion and draw-cache ownership. Rarity RGB is the
// original palette entry, before the badge's darkening and parent modulation.
[[nodiscard]] PetalCardBadgeDrawing render_petal_card_badge(
    render::CanvasCommands& commands, render::MeasuredText& text,
    bool& draw_cached, PetalCardMotion& motion,
    GroupedQuantityFormatter& formatter, render::TextMeasurer& measurer,
    const PetalCardBadgeFrame& frame, PetalCardBadgePaint& paint,
    double delta_ms, const core::TranslationContext& context = {});

}  // namespace florr::client::ui
