#include "ui/checkbox.hpp"
#ifdef ROTATED_MEASURED_TEXT_PROBE
#include "ui/rotated_text.hpp"
#endif

#include <bit>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

namespace {

struct Event {
  char kind{};
  std::uint32_t font{};
  std::uint64_t first{};
  std::uint32_t second{};
  std::size_t position{};
};

struct Host {
  florr::client::render::CanvasCommands& commands;
  double factor{};
  unsigned mode{};
  unsigned bounds_sequence{};
  std::vector<Event> events;
  double width_step{};
  unsigned width_sequence{};

  static double width(void* context, std::string_view text, float font) noexcept {
    auto& self = *static_cast<Host*>(context);
    self.commands.set_font_size(9, font);
    double result = self.mode ? self.factor
        : static_cast<double>(text.size()) * static_cast<double>(font) * self.factor;
    if (self.width_step != 0.0) result += self.width_step * ++self.width_sequence;
    self.events.push_back({'w', std::bit_cast<std::uint32_t>(font),
        std::bit_cast<std::uint64_t>(result), 0, self.commands.command_size()});
    return result;
  }

  static florr::client::render::FontBounds bounds(void* context, float font) noexcept {
    auto& self = *static_cast<Host*>(context);
    const float sequence = static_cast<float>(++self.bounds_sequence);
    const float top = font * -0.8f + sequence * 0.125f;
    const float bottom = font * 0.2f + sequence * 0.25f;
    self.events.push_back({'b', std::bit_cast<std::uint32_t>(font),
        std::bit_cast<std::uint32_t>(top), std::bit_cast<std::uint32_t>(bottom),
        self.commands.command_size()});
    return {top, bottom};
  }

  static std::uint32_t eviction(void*, std::uint32_t) noexcept {
    __builtin_trap();
  }
};

std::string read_bytes() {
  std::string token, result;
  std::cin >> token;
  for (std::size_t index = 1; index < token.size(); index += 2)
    result.push_back(static_cast<char>(std::stoul(token.substr(index, 2), nullptr, 16)));
  return result;
}

void write(const florr::client::render::CanvasCommands& commands,
           const florr::client::render::MeasuredText& text, const Host& host) {
  constexpr std::string_view digits = "0123456789abcdef";
  std::cout << "[\"";
  for (const auto byte : commands.command_bytes()) {
    const auto value = std::to_integer<unsigned>(byte);
    std::cout << digits[value >> 4] << digits[value & 15];
  }
  std::cout << "\"," << text.cached() << ",[";
  bool separator = false;
  for (const auto& event : host.events) {
    if (separator) std::cout << ',';
    separator = true;
    std::cout << "[\"" << event.kind << "\"," << event.font << ',';
    if (event.kind == 'w') std::cout << '"' << event.first << '"';
    else std::cout << event.first;
    std::cout << ',' << event.second << ',' << event.position << ']';
  }
  std::cout << "]]\n";
}

}  // namespace

int main() {
  namespace render = florr::client::render;
  namespace ui = florr::client::ui;
  static render::CanvasCommands commands;
  unsigned cache, native, prime_width, prime_bounds, repeats, join, cap, pending, mode;
  std::uint32_t font, ratio;
  std::uint64_t factor;
  while (std::cin >> cache >> native >> prime_width >> prime_bounds >> repeats
         >> join >> cap >> pending >> mode >> font >> ratio >> factor) {
    Host host{commands, std::bit_cast<double>(factor), mode, 0, {}};
    render::TextMeasurer measurer({
        .context = &host, .width = Host::width, .font_bounds = Host::bounds,
        .eviction_index = Host::eviction, .native_font_bounds = native != 0,
        .cache_measurements = cache != 0});
    ui::CheckboxMeasuredTextView view{
        .context = 77, .outline_ratio = std::bit_cast<float>(ratio)};
    florr::client::input::Affine transform;
    for (auto& value : transform) {
      std::uint32_t bits;
      std::cin >> bits;
      value = std::bit_cast<float>(bits);
    }
    if (pending) view.pending_transform = transform;
    for (auto* color : {&view.fill, &view.stroke})
      for (auto& channel : *color) {
        unsigned value;
        std::cin >> value;
        channel = static_cast<std::uint8_t>(value);
      }
    unsigned grayscale;
    std::cin >> grayscale;
    view.palette.transform.grayscale = grayscale != 0;
    for (auto& channel : view.palette.transform.premultiplied_tint) {
      unsigned value;
      std::cin >> value;
      channel = static_cast<std::uint8_t>(value);
    }
#ifdef ROTATED_MEASURED_TEXT_PROBE
    std::uint64_t width_step;
    std::cin >> width_step;
    host.width_step = std::bit_cast<double>(width_step);
    std::uint32_t center_x, center_y, rotation;
    std::cin >> center_x >> center_y >> rotation;
    ui::RotatedTextView rotated{
        .context = view.context, .outline_ratio = view.outline_ratio,
        .fill = view.fill, .stroke = view.stroke, .palette = view.palette,
        .parent = transform,
        .center = {std::bit_cast<float>(center_x), std::bit_cast<float>(center_y)},
        .rotation = std::bit_cast<float>(rotation)};
    for (auto& value : rotated.synchronized_transform) {
      std::uint32_t bits;
      std::cin >> bits;
      value = std::bit_cast<float>(bits);
    }
#endif
    render::MeasuredText text(read_bytes(), std::bit_cast<float>(font));
    if (prime_width) (void)measurer.width(text);
    if (prime_bounds) (void)measurer.font_bounds(text.font_size());
    for (unsigned repeat = 0; repeat < repeats; ++repeat) {
      commands.clear();
      host.events.clear();
#ifdef ROTATED_MEASURED_TEXT_PROBE
      ui::render_rotated_measured_text(
          commands, {join != 0, cap != 0}, measurer, text, rotated);
#else
      ui::render_measured_checkbox_text(
          commands, {join != 0, cap != 0}, measurer, text, view);
#endif
      write(commands, text, host);
    }
  }
}
