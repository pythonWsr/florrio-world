#include "ui/account_panel_layout.hpp"

#include <array>
#include <bit>
#include <cstdint>
#include <iomanip>
#include <iostream>

namespace ui = florr::client::ui;
namespace render = florr::client::render;

namespace {
float scalar() {
  std::uint32_t bits;
  std::cin >> bits;
  return std::bit_cast<float>(bits);
}

double timestamp() {
  std::uint64_t bits;
  std::cin >> bits;
  return std::bit_cast<double>(bits);
}

double now(void* context) noexcept {
  return *static_cast<double*>(context);
}

void write(ui::CheckboxExtent extent) {
  std::cout << ',' << std::bit_cast<std::uint32_t>(extent.width)
            << ',' << std::bit_cast<std::uint32_t>(extent.height);
}

void write(ui::CheckboxConstraints constraints) {
  write(constraints.minimum);
  write(constraints.maximum);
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
    unsigned initial_touch, prime;
    std::cin >> initial_touch >> prime;
    float width = scalar();
    double time = timestamp();
    render::TextMeasurer measurer({
        &width, [](void* context, std::string_view, float) noexcept {
          return static_cast<double>(*static_cast<float*>(context));
        }, nullptr, nullptr, false, true});
    ui::ButtonControl close;
    ui::AccountHeader header(measurer, close, "Account");
    if (prime) header.measure({{31, 17}, {301, 81}}, initial_touch == 0);
    ui::AccountPanelLayoutOwner owner(header, {&time, now}, initial_touch != 0);
    auto& content = owner.content_layout();
    for (unsigned index = 0; index < count; ++index) {
      char operation;
      unsigned touch;
      std::cin >> operation >> touch;
      const ui::AccountPanelMetrics* panel = nullptr;
      const ui::AccountHeaderMetrics* measured_header = nullptr;
      if (operation == 'U') {
        unsigned available;
        time = timestamp();
        std::cin >> available;
        owner.update(touch != 0, available != 0);
      } else if (operation == 'H') {
        const ui::CheckboxConstraints constraints{
            {scalar(), scalar()}, {scalar(), scalar()}};
        measured_header = &header.measure(constraints, touch != 0);
      } else if (operation == 'M') {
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
        panel = &owner.measure(input, touch != 0);
      } else if (operation != 'S') {
        return 1;
      }
      const auto reserved = owner.reserved_header();
      const auto& transition = content.passkey_transition();
      std::cout << '[' << std::bit_cast<std::uint32_t>(reserved.width)
                << ',' << std::bit_cast<std::uint32_t>(reserved.height)
                << ',' << owner.wrapper_initialized(false)
                << ',' << owner.wrapper_initialized(true)
                << ',' << owner.wrapper_measured(false)
                << ',' << owner.wrapper_measured(true)
                << ',' << content.content_measured()
                << ',' << content.outer_measured()
                << ',' << std::bit_cast<std::uint32_t>(transition.layout)
                << ',' << std::bit_cast<std::uint32_t>(transition.visual)
                << ",\"" << std::hex << std::setfill('0') << std::setw(16)
                << std::bit_cast<std::uint64_t>(content.last_updated_at())
                << std::dec << '"';
      if (panel) {
        write(panel->size);
        write(panel->constraints);
        write(panel->header);
        write(panel->content_constraints);
        write(panel->content);
      }
      if (measured_header) write(measured_header->size);
      std::cout << "]\n";
    }
  }
}
