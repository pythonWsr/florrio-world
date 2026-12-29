#include "browser/home_floating_petals.hpp"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <memory>
#include <string_view>

namespace {

using namespace florr::client;

void scenario() {
  unsigned seed{}, inventory_count{}, frame_count{};
  bool profile_present{};
  std::cin >> seed >> profile_present >> inventory_count >> frame_count;
  browser::HomePetalInventory inventory{};
  for (unsigned index = 0; index < inventory_count; ++index) {
    unsigned type{}, rarity{}, count{};
    std::cin >> type >> rarity >> count;
    inventory[type * 10 + rarity] = count;
  }
  core::ClientRandom random{{true, seed, true}, {}};
  browser::HomeCirclePetalRendererFactory factory;
  browser::HomeFloatingPetals petals{random, factory};
  petals.set_time_origin(1000.0);
  const auto commands = std::make_unique<render::CanvasCommands>();
  for (unsigned index = 0; index < frame_count; ++index) {
    double now{};
    float delta{};
    ui::PixelExtent extent;
    input::Affine parent;
    bool change_inventory{};
    std::cin >> now >> delta >> extent.width >> extent.height;
    for (auto& value : parent) std::cin >> value;
    std::cin >> change_inventory;
    if (change_inventory) {
      std::cin >> profile_present >> inventory_count;
      inventory.fill(0);
      for (unsigned item = 0; item < inventory_count; ++item) {
        unsigned type{}, rarity{}, count{};
        std::cin >> type >> rarity >> count;
        inventory[type * 10 + rarity] = count;
      }
    }
    commands->clear();
    if (!petals.frame(*commands, 77, parent, extent, now, delta,
                      profile_present ? &inventory : nullptr)) return;
    std::cout << std::bit_cast<std::uint32_t>(petals.spawn_timer()) << ' '
              << random.state().engine_state << ' ' << petals.petals().size();
    for (const auto& petal : petals.petals()) {
      const auto& state = petal.state;
      std::cout << ' ' << (unsigned(state.descriptor.type) |
                           (unsigned(state.descriptor.rarity) << 8));
      for (const float value :
           {state.x, state.base_y, state.scale, state.phase, state.angle}) {
        std::cout << ' ' << std::bit_cast<std::uint32_t>(value);
      }
    }
    std::cout << ' ';
    constexpr std::string_view hex = "0123456789abcdef";
    for (const auto byte : commands->command_bytes()) {
      const auto value = std::to_integer<unsigned>(byte);
      std::cout << hex[value >> 4] << hex[value & 15];
    }
    std::cout << '\n';
  }
}

}  // namespace

int main() {
  unsigned threshold_count{};
  std::cin >> threshold_count;
  for (unsigned index = 0; index < threshold_count; ++index) {
    unsigned seed{};
    double total{};
    std::cin >> seed >> total;
    core::ClientRandom random{{true, seed, true}, {}};
    const auto sample = random.uniform_double(0.0, total);
    std::cout << std::bit_cast<std::uint64_t>(sample) << ' '
              << random.state().engine_state << '\n';
  }
  unsigned count{};
  std::cin >> count;
  for (unsigned index = 0; index < count; ++index) scenario();
}
