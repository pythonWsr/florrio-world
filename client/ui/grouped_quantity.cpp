#include "ui/grouped_quantity.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <string_view>
#include <system_error>

namespace florr::client::ui {

std::string GroupedQuantityFormatter::format(
    double quantity, std::uint32_t capacity,
    const core::TranslationContext& context) {
  if (capacity <= 1) return {};
  std::string prefix;
  if (quantity < 0.0) {
    prefix = "-";
    --capacity;
    quantity = -quantity;
    if (capacity == 1) return prefix;
  }

  if (!grouping_) {
    const auto source = catalog_.translate("UI/Tooltip/Grouping", {}, context).text;
    std::uint64_t parsed{};
    const auto result = std::from_chars(
        source.data(), source.data() + source.size(), parsed, 10);
    grouping_ = result.ec == std::errc{} ? parsed : 1000;
    squared_grouping_ = *grouping_ * *grouping_;
    cubed_grouping_ = squared_grouping_ * *grouping_;
  }
  const double grouping = static_cast<double>(*grouping_);
  const double squared = static_cast<double>(squared_grouping_);
  const double cubed = static_cast<double>(cubed_grouping_);
  double value = quantity;
  int precision = 0;
  std::string_view key = "UI/Tooltip/Group0";
  if (!(grouping > quantity)) {
    const auto first_fraction_limit =
        static_cast<std::uint32_t>(squared_grouping_ / 10);
    if (quantity < static_cast<double>(first_fraction_limit) &&
        std::fmod(quantity, grouping) != 0.0) {
      value = quantity / grouping;
      precision = 1;
      key = "UI/Tooltip/Group1";
    } else if (squared > quantity) {
      value = quantity / grouping;
      key = "UI/Tooltip/Group1";
    } else if (quantity < static_cast<double>(squared_grouping_ * 10) &&
               std::fmod(quantity, squared) != 0.0) {
      value = quantity / squared;
      precision = 1;
      key = "UI/Tooltip/Group2";
    } else if (cubed > quantity) {
      value = quantity / squared;
      key = "UI/Tooltip/Group2";
    } else {
      value = quantity / cubed;
      if (quantity < static_cast<double>(cubed_grouping_ * 10) &&
          std::fmod(quantity, cubed) != 0.0)
        precision = 1;
      key = "UI/Tooltip/Group3";
    }
  }

  std::array<char, 64> buffer{};
  const auto length = std::snprintf(
      buffer.data(), buffer.size(), "%.*f", precision, value);
  const auto visible = std::min(
      static_cast<std::size_t>(std::max(length, 0)), buffer.size() - 1);
  const std::array<net::TranslationArgument, 1> arguments{
      std::string(buffer.data(), visible)};
  auto text = catalog_.translate(key, arguments, context).text;
  text.resize(std::min(text.size(), static_cast<std::size_t>(capacity - 1)));
  prefix += text;
  return prefix;
}

}  // namespace florr::client::ui
