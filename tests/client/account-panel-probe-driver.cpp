#include "ui/account_panel.hpp"

#include <bit>
#include <cstdint>
#include <iostream>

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
  char kind;
  while (std::cin >> kind) {
    unsigned touch;
    std::cin >> touch;
    const ui::CheckboxConstraints constraints{extent(), extent()};
    std::cout << "[0";
    if (kind == 'H') {
      const ui::CheckboxTextMetrics title{scalar(), scalar(), scalar()};
      const auto result =
          ui::measure_account_header(constraints, title, touch != 0);
      write(result.row);
      write(result.title);
      write(result.close);
      write(result.size);
    } else if (kind == 'P') {
      const auto header = extent();
      const ui::CheckboxSizeRange content{extent(), extent(), extent()};
      const auto result = ui::measure_account_panel(
          constraints, header, content, touch != 0);
      write(result.size);
      write(result.constraints.minimum);
      write(result.constraints.maximum);
      write(result.header);
      write(result.content_constraints.minimum);
      write(result.content_constraints.maximum);
      write(result.content);
    } else return 1;
    std::cout << "]\n";
  }
}
