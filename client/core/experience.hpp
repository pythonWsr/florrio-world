#pragma once

#include <cstdint>

namespace florr::client::core {

struct ExperienceState {
  std::int64_t total{};
  std::uint32_t displayed_level{1};
  std::int64_t remainder{};
};

std::int64_t experience_cost(std::uint32_t displayed_level) noexcept;
void update_experience(ExperienceState& state, std::int64_t total) noexcept;

}  // namespace florr::client::core
