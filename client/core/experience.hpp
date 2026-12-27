#pragma once

#include <cstddef>
#include <cstdint>

namespace florr::client::core {

struct ExperienceState {
  std::int64_t total{};
  std::uint32_t displayed_level{1};
  std::uint32_t reserved{};
  std::int64_t remainder{};
};

static_assert(sizeof(ExperienceState) == 24);
static_assert(offsetof(ExperienceState, total) == 0);
static_assert(offsetof(ExperienceState, displayed_level) == 8);
static_assert(offsetof(ExperienceState, remainder) == 16);

std::int64_t experience_cost(std::uint32_t displayed_level) noexcept;
void update_experience(ExperienceState& state, std::int64_t total) noexcept;

}  // namespace florr::client::core
