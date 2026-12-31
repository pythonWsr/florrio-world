#include "ui/petal_card_title_renderer.hpp"

#include <array>
#include <bit>
#include <cstdint>

namespace florr::client::ui {

PetalCardTitlePreparation render_petal_card_title(
    render::CanvasCommands& commands, render::MeasuredText& text, bool& dirty,
    core::LocalizationCatalog& catalog, render::TextMeasurer& measurer,
    const PetalCardTitleFrame& frame, const PetalCardTitlePaint& paint,
    const core::TranslationContext& context) {
  auto result = prepare_petal_card_title(text, dirty, catalog, measurer, frame, context);
  if (!result.placement) return result;
  const auto& transform = result.placement->transform;
  std::optional<input::Affine> pending;
  if (std::bit_cast<std::array<std::uint32_t, 6>>(transform) !=
      std::bit_cast<std::array<std::uint32_t, 6>>(paint.synchronized_transform))
    pending = transform;
  render_measured_checkbox_text(
      commands, paint.text_state, measurer, text,
      {.context = paint.canvas,
       .outline_ratio = frame.outline_ratio,
       .fill = paint.fill,
       .stroke = paint.stroke,
       .palette = paint.palette,
       .pending_transform = pending});
  return result;
}

}  // namespace florr::client::ui
