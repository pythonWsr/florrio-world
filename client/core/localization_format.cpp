#include "core/localization_format.hpp"
#include "core/numeric_format.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <limits>
#include <string>
#include <utility>

namespace florr::client::core {
namespace {

constexpr std::string_view kDays = "Days";
constexpr std::string_view kHours = "Hours";
constexpr std::string_view kMinutes = "Minutes";
constexpr std::string_view kSeconds = "Seconds";
constexpr std::string_view kNow = "Now";
constexpr double kSecondsPerMinute = 60.0;
constexpr double kSecondsPerHour = 60.0 * kSecondsPerMinute;
constexpr double kSecondsPerDay = 24.0 * kSecondsPerHour;

constexpr std::size_t kGroupedNumberCapacity = 64;
constexpr std::size_t kTooltipNumberCapacity = 256;
constexpr std::size_t kPercentageNumberCapacity = 128;
constexpr std::size_t kPrecisionNumberCapacity = 32;
constexpr int kMaximumExactFractionDigits =
    std::numeric_limits<double>::digits - std::numeric_limits<double>::min_exponent;

template <std::size_t Capacity>
std::string fixed_text(double value, int precision, bool trim) {
  std::array<char, Capacity> buffer{};
  // More fractional digits only append zeroes to a binary64's exact decimal
  // expansion. Bounding the precision preserves the visible prefix at any size.
  precision = precision < 0 ? 6 : std::min(precision, kMaximumExactFractionDigits);
  const int length =
      std::snprintf(buffer.data(), buffer.size(), "%.*f", precision, value);
  if (length < 0) return {};

  std::string text(buffer.data(),
                   std::min(static_cast<std::size_t>(length), Capacity - 1));
  if (trim) {
    while (!text.empty() && text.back() == '0') text.pop_back();
    if (!text.empty() && text.back() == '.') text.pop_back();
  }
  return text;
}

std::uint64_t ceil_seconds(double seconds) noexcept {
  if (!std::isfinite(seconds) || seconds <= 0.0) return 0;
  const auto ceiled = std::ceil(seconds);
  constexpr double max_exclusive =
      static_cast<double>(std::numeric_limits<std::uint64_t>::max());
  if (!(ceiled < max_exclusive)) return 0;
  return static_cast<std::uint64_t>(ceiled);
}

LocaleTimeValue integer_time(std::uint64_t seconds) noexcept {
  if (seconds >= static_cast<std::uint64_t>(kSecondsPerDay)) {
    return {kDays, static_cast<double>(seconds / 86400u), true};
  }
  if (seconds >= static_cast<std::uint64_t>(kSecondsPerHour)) {
    return {kHours, static_cast<double>(seconds / 3600u), true};
  }
  if (seconds >= static_cast<std::uint64_t>(kSecondsPerMinute)) {
    return {kMinutes, static_cast<double>(seconds / 60u), true};
  }
  if (seconds != 0) return {kSeconds, static_cast<double>(seconds), true};
  return {kNow, 0.0, false};
}

LocaleTimeValue fractional_time(double seconds) noexcept {
  if (seconds >= kSecondsPerDay) {
    return {kDays, seconds / kSecondsPerDay, true};
  }
  if (seconds >= kSecondsPerHour) {
    return {kHours, seconds / kSecondsPerHour, true};
  }
  if (seconds >= kSecondsPerMinute) {
    return {kMinutes, seconds / kSecondsPerMinute, true};
  }
  if (seconds > 0.0) return {kSeconds, seconds, true};
  return {kNow, 0.0, false};
}

}  // namespace

GroupedNumber format_locale_grouped(double value, std::uint32_t grouping) {
  const bool negative = value < 0.0;
  const double magnitude = negative ? -value : value;
  const double radix = grouping == 0 ? 1000.0 : static_cast<double>(grouping);
  const double radix_squared = radix * radix;
  const double radix_cubed = radix_squared * radix;

  std::uint32_t group = 0;
  std::string text;
  if (magnitude < radix) {
    text = fixed_text<kGroupedNumberCapacity>(magnitude, 0, false);
  } else if (magnitude < radix_squared / 10.0 &&
             std::fmod(magnitude, radix) != 0.0) {
    group = 1;
    text = fixed_text<kGroupedNumberCapacity>(magnitude / radix, 1, false);
  } else if (magnitude < radix_squared) {
    group = 1;
    text = fixed_text<kGroupedNumberCapacity>(magnitude / radix, 0, false);
  } else if (magnitude < radix_squared * 10.0 &&
             std::fmod(magnitude, radix_squared) != 0.0) {
    group = 2;
    text = fixed_text<kGroupedNumberCapacity>(magnitude / radix_squared, 1, false);
  } else if (magnitude < radix_cubed) {
    group = 2;
    text = fixed_text<kGroupedNumberCapacity>(magnitude / radix_squared, 0, false);
  } else if (magnitude < radix_cubed * 10.0 &&
             std::fmod(magnitude, radix_cubed) != 0.0) {
    group = 3;
    text = fixed_text<kGroupedNumberCapacity>(magnitude / radix_cubed, 1, false);
  } else {
    group = 3;
    text = fixed_text<kGroupedNumberCapacity>(magnitude / radix_cubed, 0, false);
  }

  if (negative) text.insert(text.begin(), '-');
  return {std::move(text), group, negative};
}

std::string format_locale_tooltip_quantity(double value) {
  if (value == std::floor(value)) {
    return fixed_text<kTooltipNumberCapacity>(value, 0, false);
  }
  auto text = fixed_text<kTooltipNumberCapacity>(value, 2, true);
  return text.empty() ? "0" : text;
}

std::string format_locale_fixed(double value, int precision) {
  return fixed_text<kPrecisionNumberCapacity>(value, precision, true);
}

std::string format_locale_number(double value, LocaleNumberStyle style) {
  switch (style) {
    case LocaleNumberStyle::plain:
      return format_stream_number(value);
    case LocaleNumberStyle::short_number:
      return format_locale_grouped(value).text;
    case LocaleNumberStyle::tooltip:
      return format_locale_tooltip_quantity(value);
    case LocaleNumberStyle::percentage: {
      const double scaled = value * 100.0;
      if (!(scaled < 1000.0)) {
        return fixed_text<kPercentageNumberCapacity>(scaled, 0, false);
      }
      return format_locale_tooltip_quantity(scaled);
    }
  }
  return {};
}

LocaleTimeValue select_locale_time(double seconds, bool tooltip) noexcept {
  return tooltip ? fractional_time(seconds) : integer_time(ceil_seconds(seconds));
}

}  // namespace florr::client::core
