#include "ui/home_authorization_gates.hpp"

#include <array>
#include <cassert>
#include <cstdint>

namespace {

namespace ui = florr::client::ui;
namespace net = florr::client::net;

ui::HomeSceneGateInput scene_input(unsigned mask) {
  const auto flag = [mask](unsigned bit) { return (mask & (1u << bit)) != 0; };
  return {flag(0), flag(1), flag(2), flag(3),
          flag(4), flag(5), flag(6), flag(7)};
}

void original_scene_category_matrix() {
  constexpr std::array categories{
      ui::ToolbarCategory::unrestricted, ui::ToolbarCategory::profile,
      ui::ToolbarCategory::account, static_cast<ui::ToolbarCategory>(3),
      static_cast<ui::ToolbarCategory>(255)};
  std::uint64_t fingerprint = 0xcbf29ce484222325ull;
  // The original observes both an active scene owner and its null fallback.
  for (unsigned scene_active = 0; scene_active < 2; ++scene_active) {
    for (unsigned mask = 0; mask < 256; ++mask) {
      const auto input = scene_input(mask);
      unsigned result = ui::home_scene_gate(input) ? 1u : 0u;
      for (unsigned index = 0; index < categories.size(); ++index) {
        result |= static_cast<unsigned>(
                      ui::home_toolbar_category_gate(categories[index], input))
                  << (index + 1);
      }
      fingerprint ^= result;
      fingerprint *= 0x100000001b3ull;
    }
  }
  // Independent f891/f664 observation from the frozen artifact.
  assert(fingerprint == 0xe1723985a64926e5ull);
}

void category_two_is_not_category_one_with_extra_requirements() {
  ui::HomeSceneGateInput input;
  assert(ui::home_scene_gate(input));
  assert(!ui::home_toolbar_category_gate(ui::ToolbarCategory::profile, input));
  assert(ui::home_toolbar_category_gate(ui::ToolbarCategory::account, input));

  input.owner_flag = true;
  assert(!ui::home_scene_gate(input));
  assert(ui::home_toolbar_category_gate(ui::ToolbarCategory::profile, input));
  assert(!ui::home_toolbar_category_gate(ui::ToolbarCategory::account, input));
  input.primary_latch = true;
  input.fallback_latch = true;
  assert(ui::home_toolbar_category_gate(ui::ToolbarCategory::account, input));

  input.current_entry_available = true;
  input.current_scene_available = true;
  input.current_scene_flag = true;
  assert(!ui::home_scene_gate(input));
  assert(!ui::home_toolbar_category_gate(ui::ToolbarCategory::account, input));
  input.transition_latch = true;
  assert(ui::home_scene_gate(input));
  assert(ui::home_toolbar_category_gate(ui::ToolbarCategory::account, input));
}

void identity_gate_matrix() {
  for (unsigned mask = 0; mask < 64; ++mask) {
    const net::IdentityInputs identity{
        (mask & 1u) != 0, (mask & 2u) != 0, (mask & 4u) != 0,
        (mask & 8u) != 0, (mask & 16u) != 0};
    const bool warp = (mask & 32u) != 0;
    const auto gates = ui::home_toolbar_identity_gates(identity, warp);
    assert(gates.outer == ((mask & 15u) != 0));
    assert(gates.live == (((mask & 15u) != 0) && !warp));
  }
}

}  // namespace

int main() {
  original_scene_category_matrix();
  category_two_is_not_category_one_with_extra_requirements();
  identity_gate_matrix();
}
