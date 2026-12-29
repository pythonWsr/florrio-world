#include "ui/wrapped_text.hpp"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

namespace ui = florr::client::ui;
namespace render = florr::client::render;

namespace {

std::string decode(std::string_view hex) {
  if (hex == "-") return {};
  std::string text;
  text.reserve(hex.size() / 2);
  const auto digit = [](char value) {
    return value <= '9' ? value - '0' : value - 'a' + 10;
  };
  for (std::size_t index = 0; index < hex.size(); index += 2)
    text.push_back(static_cast<char>((digit(hex[index]) << 4) |
                                    digit(hex[index + 1])));
  return text;
}

void write(std::string_view text) {
  if (text.empty()) {
    std::cout << "- ";
    return;
  }
  constexpr std::string_view digits = "0123456789abcdef";
  for (const unsigned char value : text)
    std::cout << digits[value >> 4] << digits[value & 15u];
  std::cout << ' ';
}

struct Measurement {
  std::string text;
  float font_size{};
  double width{};
};

struct Fixture {
  std::vector<Measurement> measurements;
  double factor{};
  double bias{};

  static double width(void* context, std::string_view text,
                       float font_size) noexcept {
    auto& fixture = *static_cast<Fixture*>(context);
    const double measured = static_cast<double>(text.size()) *
                                static_cast<double>(font_size) * fixture.factor +
                            fixture.bias;
    fixture.measurements.push_back(
        {std::string(text), font_size, measured});
    return measured;
  }
};

void write(const ui::WrappedText& text, std::span<const Measurement> measurements) {
  std::cout << text.lines().size() << ' ';
  for (const auto& line : text.lines()) {
    write(line.text());
    std::cout << std::bit_cast<std::uint32_t>(line.font_size()) << ' ';
  }
  std::cout << measurements.size() << ' ';
  for (const auto& measurement : measurements) {
    write(measurement.text);
    std::cout << std::bit_cast<std::uint32_t>(measurement.font_size) << ' '
              << std::bit_cast<std::uint64_t>(measurement.width) << ' ';
  }
}

void write(ui::TextExtent extent, std::span<const Measurement> measurements) {
  std::cout << std::bit_cast<std::uint32_t>(extent.width) << ' '
            << std::bit_cast<std::uint32_t>(extent.height) << ' '
            << measurements.size() << ' ';
  for (const auto& measurement : measurements) {
    write(measurement.text);
    std::cout << std::bit_cast<std::uint32_t>(measurement.font_size) << ' '
              << std::bit_cast<std::uint64_t>(measurement.width) << ' ';
  }
}

}  // namespace

int main() {
  std::uint32_t font_bits{}, width_bits{}, next_width_bits{};
  std::uint64_t factor_bits{}, bias_bits{};
  std::string hex;
  while (std::cin >> font_bits >> width_bits >> next_width_bits >> factor_bits >> bias_bits >> hex) {
    Fixture fixture;
    fixture.factor = std::bit_cast<double>(factor_bits);
    fixture.bias = std::bit_cast<double>(bias_bits);
    const render::TextMeasurementHost host{.context = &fixture,
                                           .width = Fixture::width,
                                           .cache_measurements = true};
    render::TextMeasurer measurer(host);
    ui::WrappedText text(decode(hex), std::bit_cast<float>(font_bits));
    text.layout(std::bit_cast<float>(width_bits), host);
    write(text, fixture.measurements);
    auto count = fixture.measurements.size();
    const auto measured = text.measure(measurer);
    write(measured, std::span(fixture.measurements).subspan(count));
    count = fixture.measurements.size();
    text.layout(std::bit_cast<float>(width_bits), host);
    write(text, std::span(fixture.measurements).subspan(count));
    count = fixture.measurements.size();
    const auto remeasured = text.measure(measurer);
    write(remeasured, std::span(fixture.measurements).subspan(count));
    count = fixture.measurements.size();
    text.layout(std::bit_cast<float>(next_width_bits), host);
    write(text, std::span(fixture.measurements).subspan(count));
    count = fixture.measurements.size();
    const auto resized = text.measure(measurer);
    write(resized, std::span(fixture.measurements).subspan(count));
    std::cout << '\n';
  }
}
