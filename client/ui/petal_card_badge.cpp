#include "ui/petal_card_badge.hpp"

#include <string_view>

namespace florr::client::ui {

PetalCardBadgePreparation prepare_petal_card_badge(
    render::MeasuredText& text, GroupedQuantityFormatter& formatter,
    render::TextMeasurer& measurer, bool enabled, std::uint32_t quantity,
    float outline_ratio, const core::TranslationContext& context) {
  PetalCardBadgePreparation result;
  if (enabled) {
    const auto formatted = formatter.format(static_cast<double>(quantity), 64, context);
    const auto value = std::string_view(formatted).substr(0, formatted.find('\0'));
    if (text.text() != value) {
      text.set_text(value);
      result.draw_cache_invalidated = true;
    }
  }
  if (text.font_size() != 14.0f) {
    text.set_font_size(14.0f);
    result.draw_cache_invalidated = true;
  }
  const float padded = measurer.width(text) +
      render::text_outline_padding(text.font_size(), outline_ratio);
  if (padded > 44.0f) {
    result.width = 44.0f;
    const float font = 616.0f / padded;
    if (text.font_size() != font) {
      text.set_font_size(font);
      result.draw_cache_invalidated = true;
    }
  } else {
    result.width = padded;
  }
  return result;
}

}  // namespace florr::client::ui
