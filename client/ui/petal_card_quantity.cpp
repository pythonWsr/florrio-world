#include "ui/petal_card_quantity.hpp"

#include <string>
#include <string_view>

namespace florr::client::ui {
namespace {

std::string_view c_string_prefix(const std::string& value) noexcept {
  return std::string_view(value).substr(0, value.find('\0'));
}

}  // namespace

bool update_petal_card_quantity(
    render::MeasuredText& text, TooltipQuantityFormatter& formatter,
    std::int32_t quantity, std::int32_t secondary_quantity,
    const core::TranslationContext& context) {
  const auto primary = formatter.format(quantity, context);
  std::string value;
  if (secondary_quantity > 0) {
    const auto secondary = formatter.format(secondary_quantity, context);
    value = c_string_prefix(primary);
    value += '/';
    value += c_string_prefix(secondary);
  } else {
    value = 'x';
    value += c_string_prefix(primary);
  }
  if (text.text() == value) return false;
  text.set_text(value);
  return true;
}

PetalCardQuantityPlacement petal_card_quantity_placement(float side) noexcept {
  return {side * 0.5f + -8.0f,
          static_cast<float>(static_cast<double>(side) * -0.36666),
          0x1.921fb6p-2f};
}

}  // namespace florr::client::ui
