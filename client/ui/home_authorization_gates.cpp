#include "ui/home_authorization_gates.hpp"

namespace florr::client::ui {

HomeToolbarIdentityGates home_toolbar_identity_gates(
    net::IdentityInputs identity, bool warp_active) noexcept {
  const bool available =
      identity.oauth2_data_available || identity.oauth2_login_available ||
      identity.passkey_login_selected || identity.guest_selected;
  return {available, available && !warp_active};
}

bool home_scene_gate(const HomeSceneGateInput& input) noexcept {
  if (input.transition_latch || input.warp_active) return true;
  if (input.current_entry_available && input.current_scene_available)
    return false;
  if (input.owner_flag) return false;
  if (!input.primary_latch) return true;
  if (input.current_entry_available) {
    return input.current_scene_available && input.current_scene_flag;
  }
  return !input.fallback_latch;
}

bool home_toolbar_category_gate(
    ToolbarCategory category, const HomeSceneGateInput& input) noexcept {
  switch (category) {
    case ToolbarCategory::unrestricted:
      return true;
    case ToolbarCategory::profile:
      return !home_scene_gate(input);
    case ToolbarCategory::account:
      if (home_scene_gate(input)) return true;
      if (!input.primary_latch || input.warp_active) return false;
      if (input.current_entry_available) {
        return !input.current_scene_available || !input.current_scene_flag;
      }
      return input.fallback_latch;
  }
  return false;
}

}  // namespace florr::client::ui
