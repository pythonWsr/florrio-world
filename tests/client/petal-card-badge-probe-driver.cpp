#include "ui/petal_card_badge.hpp"

#include <bit>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

namespace {

std::string read_bytes() {
  std::string token, result;
  std::cin >> token;
  for (std::size_t index = 1; index < token.size(); index += 2)
    result.push_back(static_cast<char>(std::stoul(token.substr(index, 2), nullptr, 16)));
  return result;
}

void write_bytes(std::string_view value) {
  for (const auto byte : value)
    std::cout << std::hex << std::setw(2) << std::setfill('0')
              << static_cast<unsigned>(static_cast<unsigned char>(byte));
  std::cout << std::dec;
}

struct Measurement {
  unsigned mode{};
  double value{};
  std::vector<std::pair<std::uint32_t, std::uint64_t>> calls;

  static double width(void* context, std::string_view text, float font) noexcept {
    auto& self = *static_cast<Measurement*>(context);
    const auto result = self.mode ? self.value
        : static_cast<double>(text.size()) * static_cast<double>(font) * self.value;
    self.calls.emplace_back(std::bit_cast<std::uint32_t>(font),
                           std::bit_cast<std::uint64_t>(result));
    return result;
  }
};

}  // namespace

int main() {
  namespace core = florr::client::core;
  namespace render = florr::client::render;
  namespace ui = florr::client::ui;
  std::string locale;
  unsigned count, cache, prime, draw;
  std::uint32_t font;
  while (std::cin >> locale >> count >> cache >> prime >> draw >> font) {
    core::LocalizationCatalog catalog;
    catalog.load_resources(core::resources());
    if (!catalog.select_locale(locale)) return 1;
    ui::GroupedQuantityFormatter formatter(catalog);
    render::MeasuredText text(read_bytes(), std::bit_cast<float>(font));
    Measurement host;
    render::TextMeasurer measurer({
        .context = &host, .width = Measurement::width,
        .cache_measurements = cache != 0});
    for (unsigned index = 0; index < count; ++index) {
      unsigned enabled, custom, invalidate;
      std::uint32_t quantity, ratio;
      std::uint64_t value;
      std::cin >> enabled >> quantity >> ratio >> host.mode >> value
               >> custom >> invalidate;
      if (custom) {
        std::string source;
        for (const auto key : {"Grouping", "Group0", "Group1", "Group2", "Group3"}) {
          source += "UI/Tooltip/";
          source += key;
          source += '=';
          source += read_bytes();
          source += '\n';
        }
        const auto loaded = catalog.load("badge_fixture", "badge.txt", source);
        if (loaded.loaded != 5 || loaded.invalid != 0) return 2;
        if (!catalog.select_locale("badge_fixture")) return 3;
      }
      host.value = std::bit_cast<double>(value);
      if (index == 0 && prime) (void)measurer.width(text);
      if (invalidate) {
        text.invalidate();
        draw = false;
      }
      host.calls.clear();
      const auto result = ui::prepare_petal_card_badge(
          text, formatter, measurer, enabled != 0, quantity, std::bit_cast<float>(ratio));
      if (result.draw_cache_invalidated) draw = false;
      std::cout << "[\"";
      write_bytes(text.text());
      std::cout << "\"," << std::bit_cast<std::uint32_t>(text.font_size()) << ','
                << text.cached() << ',' << draw << ','
                << std::bit_cast<std::uint32_t>(result.width) << ",[";
      bool separator = false;
      for (const auto& [size, width] : host.calls) {
        if (separator) std::cout << ',';
        separator = true;
        std::cout << '[' << size << ",\"" << width << "\"]";
      }
      std::cout << "]]\n";
    }
  }
}
