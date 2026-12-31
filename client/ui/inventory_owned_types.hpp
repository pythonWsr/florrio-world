#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace florr::client::ui {

// The homepage inventory stores one quantity cell for each of the ten
// rarities. The type order is supplied by the original sort owner.
using InventoryOwnedQuantities = std::array<std::uint32_t, 10>;

struct InventoryOwnedTypeCursor {
  // First sorted position to inspect, then the matching position or
  // sorted_types.size() as the sentinel.
  std::size_t position{};
};

// Skips empty types starting at the cursor's current position. To continue
// after a match, the caller increments the cursor before calling again.
// The quantities span is indexed by the type value; entries outside it are
// treated as absent rather than read. This is the typed equivalent of the
// original inventory helper's ten-cell nonzero test.
void advance_inventory_owned_type(
    InventoryOwnedTypeCursor& cursor,
    std::span<const std::uint8_t> sorted_types,
    std::span<const InventoryOwnedQuantities> quantities) noexcept;

}  // namespace florr::client::ui
