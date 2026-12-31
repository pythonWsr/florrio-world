#include "ui/account_content_layout.hpp"

#include <array>
#include <bit>
#include <cstdint>
#include <iomanip>
#include <iostream>

namespace ui = florr::client::ui;

namespace {

float scalar() {
  std::uint32_t bits;
  std::cin >> bits;
  return std::bit_cast<float>(bits);
}

double time_value() {
  std::uint64_t bits;
  std::cin >> bits;
  return std::bit_cast<double>(bits);
}

double read_clock(void* context) noexcept {
  return *static_cast<const double*>(context);
}

void write(ui::CheckboxExtent extent) {
  std::cout << ',' << std::bit_cast<std::uint32_t>(extent.width)
            << ',' << std::bit_cast<std::uint32_t>(extent.height);
}

void write(ui::CheckboxSizeRange size) {
  write(size.minimum);
  write(size.preferred);
  write(size.maximum);
}

}  // namespace

int main() {
  unsigned count;
  while (std::cin >> count) {
    double time = time_value();
    ui::AccountContentLayoutOwner owner({&time, read_clock});
    for (unsigned index = 0; index < count; ++index) {
      char operation;
      std::cin >> operation;
      if (operation == 'U') {
        unsigned available;
        time = time_value();
        std::cin >> available;
        owner.update(available != 0);
      } else {
        ui::AccountContentLayoutInput input;
        input.constraints = {{scalar(), scalar()}, {scalar(), scalar()}};
        input.passkey = {scalar(), scalar()};
        input.discord = {scalar(), scalar()};
        input.apple = {scalar(), scalar()};
        input.provider_button_width = scalar();
        std::array<ui::CheckboxExtent, 2> lines;
        for (auto& line : lines) line = {scalar(), scalar()};
        input.linked_account_lines = lines;
        for (auto* text : {&input.text.display_name, &input.text.account_id_label,
                          &input.text.account_id, &input.text.support_pin,
                          &input.text.support_pin_instructions1,
                          &input.text.support_pin_instructions2})
          *text = {scalar(), 16.0f, scalar()};
        if (operation == 'O') owner.measure_outer(input);
        else if (operation == 'C') owner.measure_content(input);
        else return 1;

        const auto& transition = owner.passkey_transition();
        std::cout << '[' << std::bit_cast<std::uint32_t>(transition.layout)
                  << ',' << std::bit_cast<std::uint32_t>(transition.visual)
                  << ",\"" << std::hex << std::setfill('0') << std::setw(16)
                  << std::bit_cast<std::uint64_t>(owner.last_updated_at())
                  << std::dec << "\"," << owner.content_measured()
                  << ',' << owner.outer_measured();
        const auto& content = owner.measure_content(input);
        write(content.size);
        for (const auto& cell : content.cells) {
          write(cell.constraints.minimum);
          write(cell.constraints.maximum);
          write(cell.size);
        }
        if (operation == 'O') {
          const auto& outer = owner.measure_outer(input);
          write(outer.constraints.minimum);
          write(outer.constraints.maximum);
          write(outer.padded);
          write(outer.size);
        }
        std::cout << "]\n";
        continue;
      }
      const auto& transition = owner.passkey_transition();
      std::cout << '[' << std::bit_cast<std::uint32_t>(transition.layout)
                << ',' << std::bit_cast<std::uint32_t>(transition.visual)
                << ",\"" << std::hex << std::setfill('0') << std::setw(16)
                << std::bit_cast<std::uint64_t>(owner.last_updated_at())
                << std::dec << "\"," << owner.content_measured()
                << ',' << owner.outer_measured() << "]\n";
    }
  }
}
