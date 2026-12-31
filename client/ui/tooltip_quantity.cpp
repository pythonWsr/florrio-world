#include "ui/tooltip_quantity.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <cinttypes>
#include <cstdio>
#include <limits>
#include <string_view>
#include <system_error>

namespace florr::client::ui {
namespace {

std::int32_t multiply(std::int32_t left, std::int32_t right) noexcept {
  return std::bit_cast<std::int32_t>(
      static_cast<std::uint32_t>(left) * static_cast<std::uint32_t>(right));
}

std::int32_t divide(std::int32_t value, std::int32_t divisor) noexcept {
  if (divisor == 0 ||
      (value == std::numeric_limits<std::int32_t>::min() && divisor == -1))
    __builtin_trap();
  return value / divisor;
}

std::string integer_text(std::int32_t value) {
  std::array<char, 32> buffer{};
  const auto length = std::snprintf(buffer.data(), buffer.size(), "%" PRId32, value);
  return {buffer.data(), static_cast<std::size_t>(length)};
}

std::string fractional_text(std::int32_t value, std::int32_t grouping) {
  std::array<char, 32> buffer{};
  const auto length = std::snprintf(buffer.data(), buffer.size(), "%.1f",
      static_cast<double>(value) / static_cast<double>(grouping));
  return {buffer.data(), static_cast<std::size_t>(length)};
}

}  // namespace

std::string TooltipQuantityFormatter::format(
    std::int32_t quantity, const core::TranslationContext& context) {
  if (!grouping_) {
    const auto source = catalog_.translate("UI/Tooltip/Grouping", {}, context).text;
    std::uint32_t parsed{};
    const auto result = std::from_chars(source.data(), source.data() + source.size(),
                                         parsed, 10);
    grouping_ = result.ec == std::errc{} ? std::bit_cast<std::int32_t>(parsed) : 1000;
    squared_grouping_ = multiply(*grouping_, *grouping_);
  }

  const auto grouping = *grouping_;
  std::string value;
  std::string_view key;
  if (quantity < grouping) {
    value = integer_text(quantity);
    key = "UI/Tooltip/Group0";
  } else if (quantity < squared_grouping_) {
    const auto quotient = divide(quantity, grouping);
    if (quantity == multiply(quotient, grouping))
      value = integer_text(quotient);
    else if (quantity < multiply(grouping, 10))
      value = fractional_text(quantity, grouping);
    else
      value = integer_text(quotient);
    key = "UI/Tooltip/Group1";
  } else {
    value = integer_text(divide(quantity, squared_grouping_));
    key = "UI/Tooltip/Group2";
  }
  const std::array<net::TranslationArgument, 1> arguments{std::move(value)};
  auto text = catalog_.translate(key, arguments, context).text;
  text.resize(std::min(text.size(), std::size_t{31}));
  return text;
}

}  // namespace florr::client::ui
