#pragma once

#include <cstdint>

namespace florr::client::ui {

struct PetalCardMotion {
  float badge_scale{};
  float quantity_alpha{};
  float tooltip_alpha{};

  // Keep these separate: rendering and its live reads occur between steps.
  [[nodiscard]] bool step_badge(bool enabled, double delta_ms) noexcept;
  [[nodiscard]] bool step_quantity(std::int32_t quantity,
                                   std::int32_t secondary_quantity,
                                   double delta_ms) noexcept;
  [[nodiscard]] bool step_tooltip(bool active, double delta_ms) noexcept;
};

}  // namespace florr::client::ui
