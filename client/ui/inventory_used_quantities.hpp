#pragma once

#include "net/packet_reader.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace florr::client::ui {

enum class InventoryReservationUse { not_reserved, reserved, unavailable };

struct InventoryControllerReservation {
  net::TypeRarity descriptor;
  InventoryReservationUse use{};
};

struct InventoryEquipmentSlots {
  bool sixth{};
  bool seventh{};
  bool eighth{};
  bool ninth{};
  bool tenth{};

  [[nodiscard]] std::size_t primary_count() const noexcept;
};

struct InventoryPlayerEquipment {
  InventoryEquipmentSlots slots;
  std::array<net::TypeRarity, 20> equipment{};
};

struct InventoryWorldEquipment {
  bool active{};
  bool reference_present{};
  std::span<const std::optional<InventoryPlayerEquipment>> players;
};

// This predicate is specific to Mimic's predecessor substitution, not a
// general statement that a petal can be equipped, stacked or used.
[[nodiscard]] bool accepts_inventory_mimic_predecessor(
    std::uint8_t type) noexcept;

// Reads any of the twenty stored slots. Only primary Mimic slots substitute
// their predecessor's raw type, retaining their own rarity without recursion.
[[nodiscard]] net::TypeRarity effective_inventory_equipment(
    const InventoryPlayerEquipment& player, std::size_t index) noexcept;

// World availability is distinct from an active flag and a retained reference.
// Matching unavailable controller state preserves the original fatal boundary.
[[nodiscard]] std::uint32_t count_inventory_used(
    net::TypeRarity descriptor,
    std::span<const InventoryControllerReservation> controllers,
    const InventoryWorldEquipment* world = nullptr) noexcept;

}  // namespace florr::client::ui
