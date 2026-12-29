#include "core/experience.hpp"

#include "core/numeric.hpp"

#include <cmath>

namespace florr::client::core {

std::int64_t experience_cost(std::uint32_t displayed_level) noexcept {
  if (displayed_level < 2) return 15;
  // update_experience only requests costs for levels 2 through 199.
  const auto exponent = static_cast<double>((displayed_level << 1) - 1);
  const auto coefficient = static_cast<double>(displayed_level * 82u + 21u);
  const auto integer = static_cast<std::int64_t>(
      std::round(std::pow(1.05, exponent) * coefficient));
  std::int64_t scale = 1;
  for (auto remaining = integer; remaining >= 100; remaining /= 10) scale *= 10;
  return ((integer / scale) + ((integer % scale) >= (scale / 2 + scale % 2))) * scale;
}

void update_experience(ExperienceState& state, std::int64_t total) noexcept {
  if (total == state.total) return;
  if (total > state.total) {
    state.remainder = add_wrapped(state.remainder, subtract_wrapped(total, state.total));
    state.total = total;
    if (state.displayed_level > 199) return;
  } else {
    state.remainder = total;
    state.displayed_level = 1;
    state.total = total;
  }
  do {
    const auto cost = experience_cost(state.displayed_level);
    if (state.remainder < cost) return;
    ++state.displayed_level;
    state.remainder = subtract_wrapped(state.remainder, cost);
  } while (state.displayed_level != 200);
}

}  // namespace florr::client::core
