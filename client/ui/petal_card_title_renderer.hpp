#pragma once

#include "ui/checkbox.hpp"
#include "ui/petal_card_title.hpp"

namespace florr::client::ui {

struct PetalCardTitlePaint {
  std::uint32_t canvas{};
  CheckboxCanvasState text_state{};
  CheckboxColor fill{255, 255, 255};
  CheckboxColor stroke{};
  CheckboxPalette palette{};
  input::Affine synchronized_transform{1, 0, 0, 1, 0, 0};
};

// Parent drawing state is immutable here; the card retains its dirty/cache owner.
[[nodiscard]] PetalCardTitlePreparation render_petal_card_title(
    render::CanvasCommands& commands, render::MeasuredText& text, bool& dirty,
    core::LocalizationCatalog& catalog, render::TextMeasurer& measurer,
    const PetalCardTitleFrame& frame, const PetalCardTitlePaint& paint,
    const core::TranslationContext& context = {});

}  // namespace florr::client::ui
