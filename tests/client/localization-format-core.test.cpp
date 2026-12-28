#include "core/localization_format.hpp"

#include <cassert>
#include <cmath>
#include <limits>
#include <string_view>

using namespace florr::client::core;

namespace {

void grouped_boundaries() {
  const auto zero = format_locale_grouped(999.4);
  assert(zero.text == "999" && zero.group == 0 && !zero.negative);

  const auto first_fraction = format_locale_grouped(1'100.0);
  assert(first_fraction.text == "1.1" && first_fraction.group == 1);

  const auto first_integer = format_locale_grouped(100'500.0);
  assert(first_integer.text == "100" && first_integer.group == 1);

  const auto second_fraction = format_locale_grouped(1'100'000.0);
  assert(second_fraction.text == "1.1" && second_fraction.group == 2);

  const auto second_integer = format_locale_grouped(10'000'000.0);
  assert(second_integer.text == "10" && second_integer.group == 2);

  const auto third_fraction = format_locale_grouped(1'100'000'000.0);
  assert(third_fraction.text == "1.1" && third_fraction.group == 3);

  const auto negative = format_locale_grouped(-1'250.0);
  assert(negative.text == "-1.2" && negative.group == 1 && negative.negative);

  const auto negative_zero = format_locale_grouped(-0.0);
  assert(negative_zero.text == "-0" && negative_zero.group == 0 &&
         !negative_zero.negative);

  const auto custom = format_locale_grouped(12'345.0, 10);
  assert(custom.group == 3 && custom.text == "12");

  const auto east_asian = format_locale_grouped(12'345.0, 10'000);
  assert(east_asian.group == 1 && east_asian.text == "1.2");

  const auto first_exact = format_locale_grouped(1'000.0);
  assert(first_exact.group == 1 && first_exact.text == "1");

  const auto first_round_up = format_locale_grouped(99'999.0);
  assert(first_round_up.group == 1 && first_round_up.text == "100.0");

  const auto second_round_up = format_locale_grouped(9'999'999.0);
  assert(second_round_up.group == 2 && second_round_up.text == "10.0");

  const auto third_round_up = format_locale_grouped(9'999'999'999.0);
  assert(third_round_up.group == 3 && third_round_up.text == "10.0");

  const auto huge = format_locale_grouped(std::numeric_limits<double>::max());
  assert(huge.group == 3 && huge.text.size() == 63);
  assert(huge.text.starts_with("179769313486231"));

  const auto negative_huge =
      format_locale_grouped(-std::numeric_limits<double>::max());
  assert(negative_huge.negative && negative_huge.group == 3);
  assert(negative_huge.text.size() == 64 && negative_huge.text.front() == '-');
}

void number_styles() {
  assert(format_locale_number(1.23456789, LocaleNumberStyle::plain) == "1.23457");
  assert(format_locale_number(1e20, LocaleNumberStyle::plain) == "1e+20");
  assert(format_locale_number(-0.0, LocaleNumberStyle::plain) == "-0");
  assert(format_locale_number(std::numeric_limits<double>::infinity(),
                              LocaleNumberStyle::plain) == "inf");
  assert(format_locale_number(std::numeric_limits<double>::denorm_min(),
                              LocaleNumberStyle::plain) == "4.94066e-324");
  assert(format_locale_tooltip_quantity(42.0) == "42");
  assert(format_locale_tooltip_quantity(42.5) == "42.5");
  assert(format_locale_tooltip_quantity(42.125) == "42.12");
  assert(format_locale_tooltip_quantity(1'000.25) == "1000.25");
  assert(format_locale_tooltip_quantity(-0.001) == "-0");
  assert(format_locale_tooltip_quantity(-0.0) == "-0");
  assert(format_locale_tooltip_quantity(
             std::numeric_limits<double>::infinity()) == "inf");
  assert(format_locale_tooltip_quantity(
             -std::numeric_limits<double>::infinity()) == "-inf");
  assert(format_locale_tooltip_quantity(
             std::numeric_limits<double>::quiet_NaN()) == "nan");
  assert(format_locale_tooltip_quantity(
             std::numeric_limits<double>::max()).size() == 255);
  assert(format_locale_number(1'250.0, LocaleNumberStyle::short_number) == "1.2");
  assert(format_locale_number(0.125, LocaleNumberStyle::percentage) == "12.5");
  assert(format_locale_number(10.0, LocaleNumberStyle::percentage) == "1000");
  assert(format_locale_number(-10.0025, LocaleNumberStyle::percentage) ==
         "-1000.25");
  assert(format_locale_number(std::numeric_limits<double>::max() / 100.0,
                              LocaleNumberStyle::percentage).size() == 127);
  assert(format_locale_number(-std::numeric_limits<double>::max() / 100.0,
                              LocaleNumberStyle::percentage).size() == 255);
  assert(format_locale_fixed(42.125, 2) == "42.12");
  assert(format_locale_fixed(42.125, 0) == "42");
  assert(format_locale_fixed(42.125, -1) == "42.125");
  assert(format_locale_fixed(-0.001, 2) == "-0");
  assert(format_locale_fixed(1'000.0, 0) == "1");
  assert(format_locale_fixed(0.0, 0).empty());
  assert(format_locale_fixed(-0.0, 0) == "-");
  assert(format_locale_fixed(std::numeric_limits<double>::max(), 0) ==
         "1797693134862315708145274237317");
  assert(format_locale_fixed(0.0, std::numeric_limits<int>::max()) == "0");
  assert(format_locale_fixed(0.5, std::numeric_limits<int>::max()) == "0.5");
  assert(format_locale_fixed(std::numeric_limits<double>::denorm_min(),
                             std::numeric_limits<int>::max()) == "0");
}

void time_units() {
  const auto now = select_locale_time(0.0, false);
  assert(now.unit == "Now" && !now.has_quantity);

  const auto second = select_locale_time(0.01, false);
  assert(second.unit == "Seconds" && second.quantity == 1.0);

  const auto ceiled_minute = select_locale_time(59.1, false);
  assert(ceiled_minute.unit == "Minutes" && ceiled_minute.quantity == 1.0);

  const auto minute = select_locale_time(60.0, false);
  assert(minute.unit == "Minutes" && minute.quantity == 1.0);

  const auto day = select_locale_time(86'400.0, false);
  assert(day.unit == "Days" && day.quantity == 1.0);

  const auto invalid = select_locale_time(
      std::numeric_limits<double>::infinity(), false);
  assert(invalid.unit == "Now" && !invalid.has_quantity);

  const auto fractional = select_locale_time(59.9, true);
  assert(fractional.unit == "Seconds" && fractional.quantity == 59.9);

  const auto fractional_minute = select_locale_time(60.5, true);
  assert(fractional_minute.unit == "Minutes" &&
         std::abs(fractional_minute.quantity - (60.5 / 60.0)) < 1e-12);

  const auto infinite_tooltip = select_locale_time(
      std::numeric_limits<double>::infinity(), true);
  assert(infinite_tooltip.unit == "Days" && infinite_tooltip.has_quantity &&
         std::isinf(infinite_tooltip.quantity));

  const auto nan_tooltip = select_locale_time(
      std::numeric_limits<double>::quiet_NaN(), true);
  assert(nan_tooltip.unit == "Now" && !nan_tooltip.has_quantity);
}

}  // namespace

int main() {
  grouped_boundaries();
  number_styles();
  time_units();
}
