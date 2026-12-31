#include "ui/account_header.hpp"

#include <algorithm>
#include <bit>
#include <iomanip>
#include <iostream>
#include <memory>
#include <string>

namespace {
using namespace florr::client;

struct Fixture {
  render::TextMeasurer measurer{
      {nullptr,
       [](void*, std::string_view text, float size) noexcept {
         return static_cast<double>(std::count_if(
                    text.begin(), text.end(), [](unsigned char byte) {
                      return (byte & 0xc0) != 0x80;
                    })) * size * 0.5;
       }, nullptr, nullptr, false, true}};
  ui::ButtonControl close;
  ui::AccountHeader header;
  input::InputRegistry registry;
  std::unique_ptr<render::CanvasCommands> commands =
      std::make_unique<render::CanvasCommands>();

  explicit Fixture(std::string_view title) : header(measurer, close, title) {
    close.target.id = {17};
  }
  ~Fixture() {
    commands->clear();
    header.release(*commands, registry);
  }
};
}  // namespace

int main() {
  std::unique_ptr<Fixture> fixture;
  ui::AccountHeaderView view{.surface = 77, .interactive = true};
  bool construct{}, invalidate{}, primary_released{}, primary_down{}, hovered{};
  unsigned event_generation{}, active_touches{}, released_touches{}, page{};
  std::string title;
  while (std::cin >> construct >> invalidate >> std::quoted(title) >>
         view.constraints.minimum.width >> view.constraints.minimum.height >>
         view.constraints.maximum.width >> view.constraints.maximum.height >>
         view.touch_layout >> event_generation >> primary_released >>
         primary_down >> hovered >> active_touches >> released_touches >> page >>
         view.transform[0] >> view.transform[1] >> view.transform[2] >>
         view.transform[3] >> view.transform[4] >> view.transform[5]) {
    if (construct) fixture = std::make_unique<Fixture>(title);
    if (!fixture) return 1;
    auto& state = *fixture;
    while (state.registry.generation().value < 7)
      (void)state.registry.dispatch_frame({});
    state.close.target.pointer = {
        .generation = {event_generation}, .primary_down = primary_down,
        .primary_released = primary_released, .hovered = hovered};
    state.close.target.pointer.active_touches = active_touches;
    state.close.target.pointer.released_touches = released_touches;
    if (invalidate) state.header.invalidate_measurement();
    state.registry.clear_registrations();
    state.commands->clear();
    const auto size =
        state.header.measure(view.constraints, view.touch_layout).size;
    state.header.render(*state.commands, state.registry, view, page);
    for (const auto value : std::array{
             size.minimum.width, size.minimum.height, size.preferred.width,
             size.preferred.height, size.maximum.width, size.maximum.height})
      std::cout << std::bit_cast<std::uint32_t>(value) << ' ';
    std::cout << page << ' ';
    constexpr std::string_view hex = "0123456789abcdef";
    for (const auto byte : state.commands->command_bytes()) {
      const auto value = std::to_integer<unsigned>(byte);
      std::cout << hex[value >> 4] << hex[value & 15];
    }
    std::cout << '\n';
  }
}
