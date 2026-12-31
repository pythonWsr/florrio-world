#pragma once

#include "ui/petal_card.hpp"
#include "ui/rotated_text.hpp"
#include "ui/tooltip_quantity.hpp"

namespace florr::client::ui {

struct PetalCardQuantityPaint {
  RotatedTextView text{};
  CheckboxCanvasState state{};
  double alpha{1.0};
};

struct PetalCardQuantityDrawing {
  bool visible{};
  bool draw_cache_invalidated{};
};

// The caller invokes this between badge and tooltip drawing. Alpha restoration
// updates the parent's semantic state, while the affine remains immutable.
[[nodiscard]] PetalCardQuantityDrawing render_petal_card_quantity(
    render::CanvasCommands& commands, PetalCard& card,
    TooltipQuantityFormatter& formatter, render::TextMeasurer& measurer,
    PetalCardQuantityPaint& paint, double delta_ms,
    const core::TranslationContext& context = {});

}  // namespace florr::client::ui
