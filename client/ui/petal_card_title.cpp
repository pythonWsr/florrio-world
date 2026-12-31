#include "ui/petal_card_title.hpp"

#include <array>

namespace florr::client::ui {

bool fit_petal_card_title(render::MeasuredText& text,
                          render::TextMeasurer& measurer,
                          float side, float outline_ratio) noexcept {
  bool changed = false;
  for (float scale = 14.0f; scale >= 6.0f; scale -= 1.0f) {
    const float font = side * scale / 70.0f;
    if (text.font_size() != font) {
      text.set_font_size(font);
      changed = true;
    }
    const float width = measurer.width(text);
    const float padded = width +
        render::text_outline_padding(text.font_size(), outline_ratio);
    if (static_cast<double>(side) * 0.85 > static_cast<double>(padded)) break;
  }
  return changed;
}

PetalCardTitlePreparation prepare_petal_card_title(
    render::MeasuredText& text, bool& dirty, core::LocalizationCatalog& catalog,
    render::TextMeasurer& measurer, const PetalCardTitleFrame& frame,
    const core::TranslationContext& context) {
  PetalCardTitlePreparation result;
  if (!frame.type || !frame.show_title) return result;

  if (dirty) {
    dirty = false;
    const std::array<net::TranslationArgument, 1> arguments{
        net::TranslationEntity{net::TranslationEntity::Kind::petal,
                               frame.type, frame.rarity}};
    const auto translated = catalog.translate("UI/Petal/Name", arguments, context);
    if (text.text() != translated.text) {
      text.set_text(translated.text);
      result.draw_cache_invalidated = true;
    }
    if (fit_petal_card_title(text, measurer, frame.side, frame.outline_ratio))
      result.draw_cache_invalidated = true;
  }

  const float width = measurer.width(text);
  const float padded = width +
      render::text_outline_padding(text.font_size(), frame.outline_ratio);
  const float x = static_cast<float>(0.0 - static_cast<double>(padded) * 0.5);
  const float body_y = static_cast<float>(
      static_cast<double>(frame.side * 0.5f) +
      static_cast<double>(frame.side) * -18.0 / 70.0);
  const float font_line = static_cast<float>(
      static_cast<double>(text.font_size()) * -1.4);
  const float y = static_cast<float>(
      static_cast<double>(body_y) + static_cast<double>(font_line) * 0.5);
  const auto& p = frame.parent;
  const float zero_x = p[4] * 0.0f;
  const float zero_y = p[5] * 0.0f;
  // The explicit identity composition matters for signed zero/nonfinite values.
  result.placement = PetalCardTitlePlacement{{x, y}, {
      zero_x + (p[0] + p[2] * 0.0f),
      zero_y + (p[1] + p[3] * 0.0f),
      zero_x + (p[2] + p[0] * 0.0f),
      zero_y + (p[3] + p[1] * 0.0f),
      p[4] + (p[0] * x + p[2] * y),
      p[5] + (p[1] * x + p[3] * y),
  }};
  return result;
}

}  // namespace florr::client::ui
