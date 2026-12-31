#include "ui/petal_card_badge_renderer.hpp"
#include "ui/rarity_palette.hpp"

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

void write_hex(std::string_view bytes) {
  constexpr std::string_view digits = "0123456789abcdef";
  for (const unsigned char value : bytes)
    std::cout << digits[value >> 4] << digits[value & 15];
}

struct Event {
  std::uint32_t font;
  std::uint64_t width;
  std::uint32_t position;
};

struct Host {
  render::CanvasCommands& commands;
  unsigned mode{};
  double factor{};
  double step{};
  unsigned sequence{};
  std::vector<Event> calls{};

  static double width(void* context, std::string_view text, float font) noexcept {
    auto& self = *static_cast<Host*>(context);
    self.commands.set_font_size(9, font);
    double result = self.mode ? self.factor
        : static_cast<double>(text.size()) * font * self.factor;
    if (self.step != 0.0) result += self.step * ++self.sequence;
    self.calls.push_back({std::bit_cast<std::uint32_t>(font),
                         std::bit_cast<std::uint64_t>(result),
                         static_cast<std::uint32_t>(self.commands.command_size())});
    return result;
  }
};

void write(const render::MeasuredText& text, bool draw_cached,
           const ui::PetalCardMotion& motion,
           const ui::PetalCardBadgePaint& paint, const Host& host) {
  std::cout << "[\"";
  write_hex(text.text());
  std::cout << "\"," << std::bit_cast<std::uint32_t>(text.font_size()) << ','
            << text.cached() << ',' << draw_cached << ','
            << std::bit_cast<std::uint32_t>(motion.badge_scale) << ",\"";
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
  std::cout << "],[";
  separator = false;
  for (const float value : paint.synchronized_transform) {
    if (separator) std::cout << ',';
    separator = true;
    std::cout << std::bit_cast<std::uint32_t>(value);
  }
  std::cout << "]," << paint.state.round_cap_cached << ','
            << paint.state.round_join_cached << ',' << paint.affine_dirty << ','
            << std::bit_cast<std::uint32_t>(paint.line_width) << ",["
            << unsigned(paint.path_stroke[0]) << ',' << unsigned(paint.path_stroke[1])
            << ',' << unsigned(paint.path_stroke[2]) << "]]\n";
}

}  // namespace

int main() {
  namespace core = florr::client::core;
  static render::CanvasCommands commands;
  std::string locale;
  unsigned cache, prime, draw, cap, join, dirty, count;
  std::uint32_t font, motion, ratio;
  while (std::cin >> locale >> cache >> prime >> draw >> font >> motion >> ratio) {
    core::LocalizationCatalog catalog;
    catalog.load_resources(core::resources());
    if (!catalog.select_locale(locale)) return 1;
    ui::GroupedQuantityFormatter formatter(catalog);
    render::MeasuredText text(read_bytes(), std::bit_cast<float>(font));
    ui::PetalCardMotion animation{.badge_scale = std::bit_cast<float>(motion)};
    ui::PetalCardBadgePaint paint{.canvas = 77};
    ui::PetalCardBadgeFrame frame{.outline_ratio = std::bit_cast<float>(ratio)};
    for (auto* transform : {&paint.parent, &paint.synchronized_transform})
      for (auto& value : *transform) {
        std::uint32_t input;
        std::cin >> input;
        value = std::bit_cast<float>(input);
      }
    for (auto* color : {&paint.fill, &paint.stroke})
      for (auto& channel : *color) {
        unsigned input;
        std::cin >> input;
        channel = static_cast<std::uint8_t>(input);
      }
    unsigned rarity;
    std::cin >> rarity;
    const auto rarity_color = ui::rarity_color(static_cast<std::uint8_t>(rarity));
    if (!rarity_color) return 3;
    frame.rarity_color = *rarity_color;
    unsigned grayscale;
    std::cin >> grayscale;
    paint.palette.transform.grayscale = grayscale != 0;
    for (auto& channel : paint.palette.transform.premultiplied_tint) {
      unsigned input;
      std::cin >> input;
      channel = static_cast<std::uint8_t>(input);
    }
    std::cin >> cap >> join >> dirty >> count;
    paint.state = {.round_join_cached = join != 0, .round_cap_cached = cap != 0};
    paint.affine_dirty = dirty != 0;
    paint.line_width = 3;
    paint.path_stroke = {7, 8, 9};
    Host host{commands};
    render::TextMeasurer measurer({
        .context = &host, .width = Host::width, .cache_measurements = cache != 0});
    bool draw_cached = draw != 0;
    for (unsigned index = 0; index < count; ++index) {
      unsigned enabled, invalidate, custom;
      std::uint32_t side;
      std::uint64_t delta, factor, step;
      std::cin >> enabled >> frame.quantity >> side >> delta >> host.mode
               >> factor >> step >> invalidate >> custom;
      host.factor = std::bit_cast<double>(factor);
      host.step = std::bit_cast<double>(step);
      frame.enabled = enabled != 0;
      frame.side = std::bit_cast<float>(side);
      if (custom) {
        std::string source;
        for (const auto key : {"Grouping", "Group0", "Group1", "Group2", "Group3"})
          source += std::string("UI/Tooltip/") + key + '=' + read_bytes() + '\n';
        catalog.load("badge_fixture", "badge.txt", source);
        if (!catalog.select_locale("badge_fixture")) return 2;
      }
      if (index == 0 && prime) (void)measurer.width(text);
      if (invalidate) {
        text.invalidate();
        draw_cached = false;
      }
      commands.clear();
      host.calls.clear();
      (void)ui::render_petal_card_badge(
          commands, text, draw_cached, animation, formatter, measurer,
          frame, paint, std::bit_cast<double>(delta));
      write(text, draw_cached, animation, paint, host);
    }
  }
}
