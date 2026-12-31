#pragma once

#include "render/text_measurement.hpp"
#include "ui/grouped_quantity.hpp"

#include <cstdint>

namespace florr::client::ui {

struct PetalCardBadgePreparation {
  float width{};
  bool draw_cache_invalidated{};
};

// Runs inside the visible badge branch, including fade-out frames. A disabled
// badge retains its text but still resets and fits its font.
[[nodiscard]] PetalCardBadgePreparation prepare_petal_card_badge(
    render::MeasuredText& text, GroupedQuantityFormatter& formatter,
    render::TextMeasurer& measurer, bool enabled, std::uint32_t quantity,
    float outline_ratio, const core::TranslationContext& context = {});

}  // namespace florr::client::ui
