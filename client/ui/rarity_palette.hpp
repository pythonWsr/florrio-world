#pragma once

#include <array>
#include <cstdint>
#include <optional>

namespace florr::client::ui {

using RarityColor = std::array<std::uint8_t, 3>;

RarityColor common_rarity_color() noexcept;
std::optional<RarityColor> rarity_color(std::uint8_t rarity) noexcept;

}  // namespace florr::client::ui
