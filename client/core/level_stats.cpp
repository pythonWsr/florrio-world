#include "core/level_stats.hpp"

#include "core/numeric.hpp"

#include <algorithm>
#include <cmath>

namespace florr::client::core {
namespace {

constexpr std::uint32_t kStatCapLevel = 55;
constexpr double kNormalGrowthBase = 243.0;
constexpr double kTrainingGrowthBase = 3.6;
constexpr double kGrowthExponent = 0x1.c0e070381c0ep-7;

}  // namespace

double level_growth(std::uint32_t level, bool training_mode) noexcept {
  const auto capped = std::min(level, kStatCapLevel);
  const auto exponent =
      static_cast<double>(capped > 0 ? capped - 1 : std::uint32_t{});
  const auto base =
      training_mode ? kTrainingGrowthBase : kNormalGrowthBase;
  return std::pow(std::pow(base, kGrowthExponent), exponent);
}

std::int32_t level_base_health(std::uint32_t level,
                               bool training_mode) noexcept {
  return static_cast<std::int32_t>(
      round_away(200.0 * level_growth(level, training_mode)));
}

double level_body_damage(std::uint32_t level, bool training_mode) noexcept {
  return 25.0 * level_growth(level, training_mode);
}

std::int32_t level_health_with_talent(std::uint32_t level,
                                      std::uint32_t health_rank,
                                      bool training_mode) noexcept {
  const auto talent_multiplier =
      round_away(100.0 * std::pow(1.3, static_cast<double>(health_rank))) *
      2.0;
  return static_cast<std::int32_t>(
      round_away(level_growth(level, training_mode) * talent_multiplier));
}

}  // namespace florr::client::core
