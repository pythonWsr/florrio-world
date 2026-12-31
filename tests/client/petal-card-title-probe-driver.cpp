#include "ui/petal_card_title.hpp"

#include <bit>
#include <cstdint>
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

struct Measurement {
  unsigned mode{};
  double value{};
  std::vector<std::pair<std::uint32_t, std::uint64_t>> calls;

  static double width(void* context, std::string_view text, float font) noexcept {
    auto& self = *static_cast<Measurement*>(context);
    const double result = self.mode ? self.value
        : static_cast<double>(text.size()) * static_cast<double>(font) * self.value;
    self.calls.emplace_back(std::bit_cast<std::uint32_t>(font),
                             std::bit_cast<std::uint64_t>(result));
    return result;
  }
};

}  // namespace

int main() {
  namespace render = florr::client::render;
  namespace ui = florr::client::ui;
  unsigned cache, prime, mode, repeats;
  std::uint32_t side, font, ratio;
  std::uint64_t value;
  while (std::cin >> cache >> prime >> mode >> repeats >> side >> font >> ratio >> value) {
    Measurement host{.mode = mode, .value = std::bit_cast<double>(value), .calls = {}};
    render::TextMeasurer measurer({
        .context = &host, .width = Measurement::width,
        .cache_measurements = cache != 0});
    render::MeasuredText text(read_bytes(), std::bit_cast<float>(font));
    if (prime) (void)measurer.width(text);
    bool draw_cached = true;
    for (unsigned repeat = 0; repeat < repeats; ++repeat) {
      host.calls.clear();
      if (ui::fit_petal_card_title(text, measurer, std::bit_cast<float>(side),
                                   std::bit_cast<float>(ratio)))
        draw_cached = false;
      std::cout << '[' << std::bit_cast<std::uint32_t>(text.font_size()) << ','
                << text.cached() << ',' << draw_cached << ",[";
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
