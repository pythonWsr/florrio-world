#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace florr::client::core {

enum class LocaleNumberStyle {
  plain,
  short_number,
  tooltip,
  percentage,
};

struct GroupedNumber {
  std::string text;
  std::uint32_t group{};
  bool negative{};
};

// The grouping value is the locale's UI/Tooltip/Grouping setting. A zero
// value uses the client fallback of 1000. The returned text is the numeric
// portion, limited to 63 bytes plus an optional sign; callers append the
// locale's Group0..Group3 template. Catalogs may carry Group4 for compatibility,
// but the current formatter never selects it.
[[nodiscard]] GroupedNumber format_locale_grouped(
    double value, std::uint32_t grouping = 1000);

// Formats the value according to a locale argument style. short_number returns
// only its numeric mantissa because suffixes are supplied by the locale
// Group0..Group3 catalog entries (Group4 is not selected). tooltip and
// percentage likewise return the numeric text; translation templates add any
// punctuation such as '%'.
[[nodiscard]] std::string format_locale_number(
    double value, LocaleNumberStyle style);

// f568's ungrouped numeric path: integral values use fixed zero decimals,
// other finite values use two fixed decimals with trailing zeroes and the
// decimal point removed. Output is limited to 255 bytes. The caller chooses
// the grouping path before using it.
[[nodiscard]] std::string format_locale_tooltip_quantity(double value);

// Numeric precision modifiers keep the first 31 bytes of fixed printf output,
// then unconditionally remove trailing zeroes and a trailing decimal point.
// Negative precision selects six decimals.
[[nodiscard]] std::string format_locale_fixed(double value, int precision);

struct LocaleTimeValue {
  std::string_view unit;
  double quantity{};
  bool has_quantity{};
};

// Selects the largest localized time unit. Regular UI time first ceils to
// non-negative uint64 seconds; tooltip time preserves the fractional input.
// `unit` is one of Days, Hours, Minutes, Seconds or Now.
[[nodiscard]] LocaleTimeValue select_locale_time(double seconds,
                                                bool tooltip) noexcept;

}  // namespace florr::client::core
