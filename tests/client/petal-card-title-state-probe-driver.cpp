#include "ui/petal_card_title.hpp"
#ifdef PETAL_CARD_TITLE_DRAW_PROBE
#include "ui/petal_card_title_renderer.hpp"
#endif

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
#ifdef PETAL_CARD_TITLE_DRAW_PROBE
  florr::client::render::CanvasCommands* commands{};
#endif
  unsigned mode{};
  double value{};
  std::vector<std::pair<std::uint32_t, std::uint64_t>> calls;

  static double width(void* context, std::string_view text, float font) noexcept {
    auto& self = *static_cast<Measurement*>(context);
#ifdef PETAL_CARD_TITLE_DRAW_PROBE
    self.commands->set_font_size(9, font);
#endif
    const double result = self.mode ? self.value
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
  unsigned count, cache, prime, draw_cached, dirty, custom;
  std::uint32_t font;
  while (std::cin >> locale >> count >> cache >> prime >> draw_cached >> dirty >> font) {
    core::LocalizationCatalog catalog;
    catalog.load_resources(core::resources());
    if (!catalog.select_locale(locale)) return 1;
    render::MeasuredText text(read_bytes(), std::bit_cast<float>(font));
    bool pending = dirty != 0;
    Measurement host;
#ifdef PETAL_CARD_TITLE_DRAW_PROBE
    static render::CanvasCommands commands;
    commands.reset();
    host.commands = &commands;
#endif
    render::TextMeasurer measurer({
        .context = &host, .width = Measurement::width,
        .cache_measurements = cache != 0});
    for (unsigned index = 0; index < count; ++index) {
      unsigned type, rarity, show, mode;
      std::uint32_t side, ratio;
      std::uint64_t value;
      std::cin >> type >> rarity >> show >> side >> ratio >> mode >> value >> custom;
      ui::PetalCardTitleFrame frame{
          .type = static_cast<std::uint8_t>(type),
          .rarity = static_cast<std::uint8_t>(rarity),
          .show_title = show != 0,
          .side = std::bit_cast<float>(side),
          .outline_ratio = std::bit_cast<float>(ratio)};
      for (auto& channel : frame.parent) {
        std::uint32_t bits;
        std::cin >> bits;
        channel = std::bit_cast<float>(bits);
      }
#ifdef PETAL_CARD_TITLE_DRAW_PROBE
      ui::PetalCardTitlePaint paint{.canvas = 77};
      for (auto& channel : paint.synchronized_transform) {
        std::uint32_t bits;
        std::cin >> bits;
        channel = std::bit_cast<float>(bits);
      }
#endif
      if (custom) {
        const auto value = read_bytes();
        const auto resource = std::string("UI/Petal/Name=") + value + '\n';
        const auto loaded = catalog.load("card_title_fixture", "title.txt", resource);
        if (loaded.loaded != 1 || loaded.invalid != 0) return 3;
        if (!catalog.select_locale("card_title_fixture")) return 2;
      }
      host.mode = mode;
      host.value = std::bit_cast<double>(value);
      if (index == 0 && prime) (void)measurer.width(text);
      host.calls.clear();
#ifdef PETAL_CARD_TITLE_DRAW_PROBE
      commands.clear();
      const auto prepared = ui::render_petal_card_title(
          commands, text, pending, catalog, measurer, frame,
          paint);
#else
      const auto prepared = ui::prepare_petal_card_title(
          text, pending, catalog, measurer, frame);
#endif
      if (prepared.draw_cache_invalidated) draw_cached = false;
      std::cout << "[\"";
      write_bytes(text.text());
      std::cout << "\"," << std::bit_cast<std::uint32_t>(text.font_size()) << ','
                << text.cached() << ',' << draw_cached << ',' << pending << ',';
#ifdef PETAL_CARD_TITLE_DRAW_PROBE
      std::cout << '"';
      for (const auto byte : commands.command_bytes())
        std::cout << std::hex << std::setw(2) << std::setfill('0')
                  << std::to_integer<unsigned>(byte);
      std::cout << std::dec;
      std::cout << '"';
#else
      if (prepared.placement) {
        const auto& placement = *prepared.placement;
        std::cout << '[' << std::bit_cast<std::uint32_t>(placement.origin.x)
                  << ',' << std::bit_cast<std::uint32_t>(placement.origin.y);
        for (const auto value : placement.transform)
          std::cout << ',' << std::bit_cast<std::uint32_t>(value);
        std::cout << ']';
      } else {
        std::cout << "null";
      }
#endif
      std::cout << ",[";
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
