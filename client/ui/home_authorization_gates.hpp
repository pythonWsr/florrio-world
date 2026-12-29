#pragma once

#include "net/identity_operation.hpp"
#include "ui/home_toolbar.hpp"

namespace florr::client::ui {

struct HomeToolbarIdentityGates {
  bool outer{};
  bool live{};
};

HomeToolbarIdentityGates home_toolbar_identity_gates(
    net::IdentityInputs identity, bool warp_active) noexcept;

// These names describe stable gate roles, not unproven account/profile states.
// The owner resolves current-entry and scene references before taking a snapshot.
struct HomeSceneGateInput {
  bool transition_latch{};
  bool warp_active{};
  bool owner_flag{};
  bool primary_latch{};
  bool fallback_latch{};
  bool current_entry_available{};
  bool current_scene_available{};
  bool current_scene_flag{};
};

// Original f891. A true result is inverted only by toolbar category 1.
bool home_scene_gate(const HomeSceneGateInput& input) noexcept;

bool home_toolbar_category_gate(ToolbarCategory category,
                                const HomeSceneGateInput& input) noexcept;

}  // namespace florr::client::ui
