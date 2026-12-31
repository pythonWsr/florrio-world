#include "ui/inventory_content.hpp"

#include <cassert>

namespace florr::client::ui {
namespace {

// Original synchronization stops when desired input ends. In particular, an
// empty input and obsolete trailing nodes do not destroy existing cell state.
template <class Node, class Key, class Make>
void synchronize(std::vector<std::unique_ptr<Node>>& nodes,
                 std::span<const std::uint8_t> desired,
                 const std::array<std::size_t, 256>& ranks,
                 Key key, Make make) {
  auto current = nodes.begin();
  for (const auto type : desired) {
    while (current != nodes.end() && ranks[key(**current)] < ranks[type])
      current = nodes.erase(current);
    if (current == nodes.end() || key(**current) != type)
      current = nodes.insert(current, make(type));
    ++current;
  }
}

}  // namespace

InventoryTypeGroup::InventoryTypeGroup(std::uint8_t value) : type(value) {
  constexpr std::array<std::uint8_t, 10> order{0, 1, 2, 3, 4, 5, 6, 7, 9, 8};
  for (std::size_t index = 0; index < order.size(); ++index)
    cells[index] = {{type, order[index]}, true, 1.0};
}

InventoryContent::InventoryContent() {
  for (std::size_t index = 0; index < rarity_groups_.size(); ++index)
    rarity_groups_[index].rarity = static_cast<std::uint8_t>(9 - index);
}

void InventoryContent::update(
    bool profile_present, std::span<const std::uint8_t> sorted_types,
    std::span<const InventoryOwnedQuantities> quantities) {
  if (!profile_present) return;
  assert(sorted_types.size() <= 118);
  std::array<std::size_t, 256> ranks;
  ranks.fill(sorted_types.size());
  for (std::size_t index = 0; index < sorted_types.size(); ++index)
    ranks[sorted_types[index]] = index;
  std::array<std::uint8_t, 256> desired;
  for (auto& group : rarity_groups_) {
    std::size_t count{};
    for (const auto type : sorted_types)
      if (type < quantities.size() && quantities[type][group.rarity])
        desired[count++] = type;
    synchronize(group.cells, std::span(desired).first(count), ranks,
        [](const InventoryCellState& cell) { return cell.descriptor.type; },
        [&](std::uint8_t type) {
          return std::make_unique<InventoryCellState>(
              InventoryCellState{{type, group.rarity}, false, 1.0});
        });
  }
  std::size_t count{};
  InventoryOwnedTypeCursor cursor;
  advance_inventory_owned_type(cursor, sorted_types, quantities);
  while (cursor.position < sorted_types.size()) {
    desired[count++] = sorted_types[cursor.position++];
    advance_inventory_owned_type(cursor, sorted_types, quantities);
  }
  synchronize(type_groups_, std::span(desired).first(count), ranks,
      [](const InventoryTypeGroup& group) { return group.type; },
      [](std::uint8_t type) { return std::make_unique<InventoryTypeGroup>(type); });
}

}  // namespace florr::client::ui
