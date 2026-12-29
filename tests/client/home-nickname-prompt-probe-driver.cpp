#include "browser/home_nickname_prompt.hpp"
#include "core/localization_data.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <memory>
#include <string>
#include <string_view>

namespace {

using namespace florr::client;

std::string unhex(std::string_view value) {
  if (value == "-") return {};
  assert(value.size() % 2 == 0);
  const auto nibble = [](char character) {
    return character <= '9' ? character - '0' : character - 'a' + 10;
  };
  std::string result;
  for (std::size_t index = 0; index < value.size(); index += 2)
    result.push_back(static_cast<char>(
        nibble(value[index]) * 16 + nibble(value[index + 1])));
  return result;
}

void draw(std::string_view input, std::string_view error,
          input::Affine transform, unsigned feedback) {
  render::TextMeasurer measurer{{
      nullptr, [](void*, std::string_view text, float size) noexcept {
        const auto count = std::count_if(
            text.begin(), text.end(), [](unsigned char byte) {
              return (byte & 0xc0) != 0x80;
            });
        return static_cast<double>(count) * size * 0.5;
      }, nullptr, nullptr, false, true}};
  core::LocalizationCatalog catalog;
  assert(catalog.load_resources(core::resources()).invalid == 0);
  browser::HomeNicknamePrompt prompt{measurer, catalog};
  prompt.refresh_labels();
  prompt.set_input(input);
  prompt.set_error(error);
  const auto size = prompt.measure({{640.0f, 608.0f}, {640.0f, 608.0f}});
  for (const auto value : std::array{
           size.minimum.width, size.minimum.height,
           size.preferred.width, size.preferred.height,
           size.maximum.width, size.maximum.height})
    std::cout << std::bit_cast<std::uint32_t>(value) << ' ';
  input::InputRegistry registry;
  const auto commands = std::make_unique<render::CanvasCommands>();
  prompt.begin_frame();
  if (feedback != 0) {
    assert(!prompt.render(*commands, registry, 77, transform));
    const auto& placement = prompt.placement();
    const auto& button = prompt.metrics().button;
    const input::Point center{
        placement.button.x + button.width * 0.5f,
        placement.button.y + button.height * 0.5f};
    auto generation = registry.generation();
    if (feedback == 3) ++generation.value;
    (void)registry.dispatch_pointer(
        {center, feedback == 2, feedback == 2}, generation);
    commands->clear();
    prompt.release(*commands);
    commands->clear();
  }
  assert(!prompt.render(*commands, registry, 77, transform));
  constexpr std::string_view hex = "0123456789abcdef";
  for (const auto byte : commands->command_bytes()) {
    const auto value = std::to_integer<unsigned>(byte);
    std::cout << hex[value >> 4] << hex[value & 15];
  }
  const auto& native = prompt.native_input_placement();
  std::cout << ' ' << native.x << ' ' << native.y << ' ' << native.width
            << ' ' << native.height << ' ' << native.font_size << ' '
            << std::setprecision(17) << native.padding << ' '
            << native.max_length << ' ' << native.enabled << ' '
            << prompt.valid() << '\n';
  registry.reset();
  commands->clear();
  prompt.release(*commands);
}

}  // namespace

int main() {
  std::string input, error;
  input::Affine transform{};
  unsigned feedback{};
  while (std::cin >> input >> error >> feedback >>
         transform[0] >> transform[1] >> transform[2] >>
         transform[3] >> transform[4] >> transform[5])
    draw(unhex(input), unhex(error), transform, feedback);
}
