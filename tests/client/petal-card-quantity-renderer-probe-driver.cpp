#include "ui/petal_card_quantity_renderer.hpp"

#include <bit>
#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

namespace {

namespace render = florr::client::render;
namespace ui = florr::client::ui;

std::string read_bytes() {
  std::string token, result;
  std::cin >> token;
  for (std::size_t index = 1; index < token.size(); index += 2)
    result.push_back(static_cast<char>(std::stoul(token.substr(index, 2), nullptr, 16)));
  return result;
}

struct Event {
  std::uint32_t font;
  std::uint64_t width;
  std::size_t position;
};

struct Host {
  render::CanvasCommands& commands;
  ui::PetalCard& card;
  bool mutate;
  std::vector<Event> calls{};

  static double width(void* context, std::string_view text, float font) noexcept {
    auto& self = *static_cast<Host*>(context);
    self.commands.set_font_size(9, font);
    const double result = static_cast<double>(text.size()) * font * 0.5;
    self.calls.push_back({std::bit_cast<std::uint32_t>(font),
                         std::bit_cast<std::uint64_t>(result),
                         self.commands.command_size()});
    if (self.mutate) {
      self.card.side = 140;
      self.card.quantity = 7;
      self.card.secondary_quantity = 8;
    }
    return result;
  }
};

void write_hex(std::string_view bytes) {
  constexpr std::string_view digits = "0123456789abcdef";
  for (const unsigned char value : bytes)
    std::cout << digits[value >> 4] << digits[value & 15];
}

void write(const ui::PetalCard& card, const ui::PetalCardQuantityPaint& paint,
           const Host& host) {
  std::cout << "[\"";
  write_hex(card.quantity_label.text.text());
  std::cout << "\"," << std::bit_cast<std::uint32_t>(card.quantity_label.text.font_size())
            << ',' << card.quantity_label.text.cached() << ','
            << card.quantity_label.draw_cached << ','
            << std::bit_cast<std::uint32_t>(card.motion.quantity_alpha) << ",\""
            << std::bit_cast<std::uint64_t>(paint.alpha) << "\",\"";
  for (const auto byte : host.commands.command_bytes()) {
    const char value = static_cast<char>(std::to_integer<unsigned char>(byte));
    write_hex(std::string_view(&value, 1));
  }
  std::cout << "\",[";
  bool separator = false;
  for (const auto& event : host.calls) {
    if (separator) std::cout << ',';
    separator = true;
    std::cout << '[' << event.font << ",\"" << event.width << "\"," << event.position << ']';
  }
  std::cout << "]," << std::bit_cast<std::uint32_t>(card.side) << ','
            << card.quantity << ',' << card.secondary_quantity << "]\n";
}

}  // namespace

int main() {
  namespace core = florr::client::core;
  static render::CanvasCommands commands;
  std::string locale;
  unsigned cache, prime, draw_cached, mutate;
  std::uint32_t font, ratio, motion;
  while (std::cin >> locale >> cache >> prime >> draw_cached >> font >> ratio) {
    const auto initial = read_bytes();
    std::cin >> motion >> mutate;
    core::LocalizationCatalog catalog;
    catalog.load_resources(core::resources());
    if (!catalog.select_locale(locale)) return 1;
    ui::TooltipQuantityFormatter formatter(catalog);
    ui::PetalCardRegistry registry;
    ui::PetalCard card(registry, 70);
    card.quantity_label.text.set_text(initial);
    card.quantity_label.text.set_font_size(std::bit_cast<float>(font));
    card.quantity_label.outline_ratio = std::bit_cast<float>(ratio);
    card.quantity_label.draw_cached = draw_cached != 0;
    card.motion.quantity_alpha = std::bit_cast<float>(motion);
    Host host{commands, card, mutate != 0};
    render::TextMeasurer measurer({
        .context = &host, .width = Host::width, .cache_measurements = cache != 0});
    ui::PetalCardQuantityPaint paint{.text = {.context = 77}};
    for (auto* transform : {&paint.text.parent, &paint.text.synchronized_transform})
      for (auto& value : *transform) {
        std::uint32_t input;
        std::cin >> input;
        value = std::bit_cast<float>(input);
      }
    for (auto* color : {&paint.text.fill, &paint.text.stroke})
      for (auto& channel : *color) {
        unsigned input;
        std::cin >> input;
        channel = static_cast<std::uint8_t>(input);
      }
    unsigned grayscale, templates, count;
    std::cin >> grayscale;
    paint.text.palette.transform.grayscale = grayscale != 0;
    for (auto& channel : paint.text.palette.transform.premultiplied_tint) {
      unsigned input;
      std::cin >> input;
      channel = static_cast<std::uint8_t>(input);
    }
    std::cin >> templates;
    if (templates) {
      std::string source;
      for (const auto key : {"Grouping", "Group0", "Group1", "Group2"})
        source += std::string("UI/Tooltip/") + key + '=' + read_bytes() + '\n';
      catalog.load("quantity_fixture", "quantity-fixture.txt", source);
      if (!catalog.select_locale("quantity_fixture")) return 1;
    }
    if (prime) (void)measurer.width(card.quantity_label.text);
    std::cin >> count;
    for (unsigned index = 0; index < count; ++index) {
      std::uint32_t side;
      std::uint64_t alpha, delta;
      std::cin >> card.quantity >> card.secondary_quantity >> side >> alpha >> delta;
      card.side = std::bit_cast<float>(side);
      paint.alpha = std::bit_cast<double>(alpha);
      commands.clear();
      host.calls.clear();
      (void)ui::render_petal_card_quantity(
          commands, card, formatter, measurer, paint, std::bit_cast<double>(delta));
      write(card, paint, host);
    }
  }
}
