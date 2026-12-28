#include "core/numeric_format.hpp"

#include <array>
#include <cassert>
#include <cmath>
#include <limits>
#include <locale>
#include <string>
#include <string_view>

using namespace florr::client::core;

namespace {

void stream_number_formatting() {
  struct Case {
    double value;
    std::string_view expected;
  };
  const std::array cases{
      Case{0.0, "0"},
      Case{-0.0, "-0"},
      Case{1.23456789, "1.23457"},
      Case{-1.23456789, "-1.23457"},
      Case{0.0001, "0.0001"},
      Case{0.00001, "1e-05"},
      Case{999999.0, "999999"},
      Case{1000000.0, "1e+06"},
      Case{1e20, "1e+20"},
      Case{std::numeric_limits<double>::denorm_min(), "4.94066e-324"},
      Case{std::numeric_limits<double>::min(), "2.22507e-308"},
      Case{std::numeric_limits<double>::max(), "1.79769e+308"},
      Case{std::numeric_limits<double>::infinity(), "inf"},
      Case{-std::numeric_limits<double>::infinity(), "-inf"},
      Case{std::numeric_limits<double>::quiet_NaN(), "nan"},
      Case{std::copysign(std::numeric_limits<double>::quiet_NaN(), -1.0),
           "-nan"},
  };
  for (const auto& [value, expected] : cases) {
    assert(format_stream_number(value) == expected);
  }
}

class CommaNumbers final : public std::numpunct<char> {
  char do_decimal_point() const override { return ','; }
  char do_thousands_sep() const override { return '_'; }
  std::string do_grouping() const override { return "\3"; }
};

void stream_formatting_uses_classic_locale() {
  const auto previous = std::locale::global(
      std::locale(std::locale::classic(), new CommaNumbers));
  assert(format_stream_number(1234.5) == "1234.5");
  assert(format_stream_number(1e20) == "1e+20");
  std::locale::global(previous);
}

}  // namespace

int main() {
  stream_number_formatting();
  stream_formatting_uses_classic_locale();
}
