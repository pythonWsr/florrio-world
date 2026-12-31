#pragma once

#include "render/text_measurement.hpp"
#include "ui/tooltip_quantity.hpp"

#include <cstdint>

namespace florr::client::ui {

// Called only after the quantity visibility/alpha branch has been reached.
// Returns whether the separately owned draw cache must be invalidated.
[[nodiscard]] bool update_petal_card_quantity(
    render::MeasuredText& text, TooltipQuantityFormatter& formatter,
    std::int32_t quantity, std::int32_t secondary_quantity,
    const core::TranslationContext& context = {});

struct PetalCardQuantityPlacement {
  float x{};
  float y{};
  float rotation{};
};

[[nodiscard]] PetalCardQuantityPlacement petal_card_quantity_placement(
    float side) noexcept;

}  // namespace florr::client::ui
