#include "ui/home_toolbar.hpp"
#include "ui/home_toolbar_palette.hpp"

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace {

namespace ui = florr::client::ui;

struct ColorProvider {
  ui::HomeToolbarColor value{};
  unsigned calls{};
};

ui::HomeToolbarColor provide_color(void* context) noexcept {
  auto& provider = *static_cast<ColorProvider*>(context);
  ++provider.calls;
  return provider.value;
}

void fixed_colors() {
  constexpr std::array<ui::HomeToolbarColor, 11> expected{{
      {219, 90, 90},
      {90, 159, 219},
      {170, 170, 170},
      {142, 107, 181},
      {219, 90, 90},
      {31, 219, 222},
      {219, 215, 75},
      {126, 239, 109},
      {155, 181, 107},
      {88, 101, 242},
      {0, 202, 252},
  }};
  for (std::size_t index = 0; index < expected.size(); ++index) {
    const auto color = ui::home_toolbar_fixed_color(index + 1);
    assert(color && *color == expected[index]);
  }
  assert(!ui::home_toolbar_fixed_color(0));
  assert(!ui::home_toolbar_fixed_color(expected.size() + 1));
  assert(!ui::home_toolbar_fixed_color(
      std::numeric_limits<std::size_t>::max()));
}

void descriptor_identity() {
  ui::HomeToolbarDescriptor descriptor{};
  descriptor.slot = 9;
  descriptor.page = 7;
  assert((ui::home_toolbar_color(descriptor) ==
          ui::HomeToolbarColor{155, 181, 107}));
  descriptor.slot = 4;
  assert((ui::home_toolbar_color(descriptor) ==
          ui::HomeToolbarColor{142, 107, 181}));
  descriptor.slot = 0;
  assert(!ui::home_toolbar_color(descriptor));
  descriptor.slot = std::numeric_limits<std::uint8_t>::max();
  assert(!ui::home_toolbar_color(descriptor));
}

void craft_provider() {
  ColorProvider provider{{12, 34, 56}};
  ui::HomeToolbarDescriptor descriptor{};
  descriptor.context = &provider;
  assert(!ui::home_toolbar_color(descriptor));
  assert(provider.calls == 0);
  descriptor.color = provide_color;
  assert(ui::home_toolbar_color(descriptor) == provider.value);
  assert(provider.calls == 1);
  provider.value = {65, 43, 21};
  assert(ui::home_toolbar_color(descriptor) == provider.value);
  assert(provider.calls == 2);
  descriptor.color = nullptr;
  assert(!ui::home_toolbar_color(descriptor));
  assert(provider.calls == 2);
}

void provider_override() {
  ColorProvider provider{{1, 2, 3}};
  ui::HomeToolbarDescriptor descriptor{};
  descriptor.slot = 10;
  descriptor.context = &provider;
  descriptor.color = provide_color;
  assert(ui::home_toolbar_color(descriptor) == provider.value);
  assert(provider.calls == 1);
  provider.value = {4, 5, 6};
  assert(ui::home_toolbar_color(descriptor) == provider.value);
  assert(provider.calls == 2);
  descriptor.slot = std::numeric_limits<std::uint8_t>::max();
  assert(ui::home_toolbar_color(descriptor) == provider.value);
  assert(provider.calls == 3);
  descriptor.slot = 10;
  descriptor.color = nullptr;
  assert((ui::home_toolbar_color(descriptor) ==
          ui::HomeToolbarColor{88, 101, 242}));
  assert(provider.calls == 3);
}

}  // namespace

int main() {
  fixed_colors();
  descriptor_identity();
  craft_provider();
  provider_override();
}
