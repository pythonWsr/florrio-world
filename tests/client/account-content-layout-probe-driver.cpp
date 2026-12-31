#include "ui/account_content_layout.hpp"

#include <bit>
#include <cstdint>
#include <iostream>
#include <vector>

namespace ui = florr::client::ui;

float scalar() {
  std::uint32_t bits;
  std::cin >> bits;
  return std::bit_cast<float>(bits);
}

ui::CheckboxExtent extent() { return {scalar(), scalar()}; }

void write(ui::CheckboxExtent value) {
  std::cout << ',' << std::bit_cast<std::uint32_t>(value.width)
            << ',' << std::bit_cast<std::uint32_t>(value.height);
}

void write(ui::CheckboxSizeRange value) {
  write(value.minimum);
  write(value.preferred);
  write(value.maximum);
}

int main() {
  unsigned available, count;
  while (std::cin >> available) {
    ui::AccountContentLayoutInput input;
    input.passkey_available = available != 0;
    input.constraints = {extent(), extent()};
    input.passkey = extent();
    input.discord = extent();
    input.apple = extent();
    input.passkey_layout_progress = scalar();
    input.provider_button_width = scalar();
    std::vector<ui::CheckboxExtent> lines;
    std::cin >> count;
    if (count > 16) return 1;
    for (unsigned index = 0; index < count; ++index) lines.push_back(extent());
    input.linked_account_lines = lines;
    for (auto* text : {&input.text.display_name, &input.text.account_id_label,
                       &input.text.account_id, &input.text.support_pin,
                       &input.text.support_pin_instructions1,
                       &input.text.support_pin_instructions2}) {
      *text = {scalar(), 16.0f, scalar()};
    }
    const auto result = ui::measure_account_content(input);
    std::cout << "[0";
    write(result.size);
    for (const auto& cell : result.cells) {
      write(cell.constraints.minimum);
      write(cell.constraints.maximum);
      write(cell.size);
    }
    std::cout << "]\n";
  }
}
