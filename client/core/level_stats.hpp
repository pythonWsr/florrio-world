#pragma once

#include <cstdint>

namespace florr::client::core {

// Level growth is capped independently from the displayed XP level.
[[nodiscard]] double level_growth(std::uint32_t level,
                                  bool training_mode = false) noexcept;

[[nodiscard]] std::int32_t level_base_health(
    std::uint32_t level, bool training_mode = false) noexcept;

[[nodiscard]] double level_body_damage(
    std::uint32_t level, bool training_mode = false) noexcept;

[[nodiscard]] std::int32_t level_health_with_talent(
    std::uint32_t level, std::uint32_t health_rank,
    bool training_mode = false) noexcept;

}  // namespace florr::client::core
