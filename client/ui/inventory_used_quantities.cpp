#include "ui/inventory_used_quantities.hpp"

namespace florr::client::ui {

std::size_t InventoryEquipmentSlots::primary_count() const noexcept {
  if (tenth) return 10;
  if (ninth) return 9;
  if (eighth) return 8;
  if (seventh) return 7;
  return sixth ? 6 : 5;
}

bool accepts_inventory_mimic_predecessor(std::uint8_t type) noexcept {
  if (type > 118) return true;
  switch (type) {
    case 80:
    case 93:
    case 103:
    case 108:
    case 115:
      return false;
    default:
      return true;
  }
}

net::TypeRarity effective_inventory_equipment(
    const InventoryPlayerEquipment& player, std::size_t index) noexcept {
  if (index >= player.equipment.size()) return {};
  auto descriptor = player.equipment[index];
  const auto primary = player.slots.primary_count();
  if (descriptor.type != 93 || index >= primary) return descriptor;
  const auto predecessor = index == 0 ? primary - 1 : index - 1;
  descriptor.type = player.equipment[predecessor].type;
  if (!accepts_inventory_mimic_predecessor(descriptor.type)) return {};
  return descriptor;
}

std::uint32_t count_inventory_used(
    net::TypeRarity descriptor,
    std::span<const InventoryControllerReservation> controllers,
    const InventoryWorldEquipment* world) noexcept {
  std::uint32_t count{};
  for (const auto& controller : controllers) {
    if (controller.descriptor.type != descriptor.type ||
        controller.descriptor.rarity != descriptor.rarity)
      continue;
    switch (controller.use) {
      case InventoryReservationUse::not_reserved:
        break;
      case InventoryReservationUse::reserved:
        ++count;
        break;
      case InventoryReservationUse::unavailable:
        __builtin_trap();
    }
  }
  if (!world || !world->active || !world->reference_present) return count;
  for (const auto& player : world->players) {
    if (!player) continue;
    const auto scanned = player->slots.primary_count() * 2;
    for (std::size_t index = 0; index < scanned; ++index) {
      const auto equipped = effective_inventory_equipment(*player, index);
      if (equipped.type == descriptor.type &&
          equipped.rarity == descriptor.rarity)
        ++count;
    }
  }
  return count;
}

}  // namespace florr::client::ui
