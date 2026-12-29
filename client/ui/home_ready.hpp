#pragma once

#include "core/scalar_animation.hpp"
#include "net/home_profile.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace florr::client::ui {

struct HomeReadyProfileFacts {
  std::uint16_t available_biomes{};
  std::uint32_t selected_biome{};
  std::optional<double> hel_lock_until{};
  bool guest_limited{};
};

HomeReadyProfileFacts home_ready_profile_facts(
    const net::HomeProfile& profile, std::uint32_t displayed_level) noexcept;

bool home_biome_available(const HomeReadyProfileFacts& profile,
                          double world_unix_seconds,
                          std::uint32_t biome) noexcept;
bool home_biome_choices_visible(
    const HomeReadyProfileFacts* profile,
    std::optional<double> world_unix_seconds) noexcept;
std::optional<double> home_hel_lock_remaining(
    const HomeReadyProfileFacts* profile,
    std::optional<double> world_unix_seconds) noexcept;

struct HomeReadyInput {
  bool owner_present{};
  std::optional<std::uint8_t> first_view_flags{};
  bool profile_fresh{};
  const HomeReadyProfileFacts* profile{};
  // An active session owner can exist before the server time component.
  std::optional<double> world_unix_seconds{};
};

struct HomeReadyCommandSink {
  void* context{};
  bool (*enqueue)(void*, std::span<const std::byte>) noexcept{};
};

enum class HomeReadyRequestResult : std::uint8_t {
  queued,
  unchanged,
  unavailable,
  rejected,
};

struct PendingReadyToggle {
  bool requested{};
  double until_ms{};
  bool active{};
};

struct PendingHomeBiome {
  std::uint32_t requested{};
  double until_ms{};
  bool active{};
};

class HomeReadyModel {
 public:
  bool checked(const HomeReadyInput& input, core::ScalarClock clock) noexcept;
  std::uint32_t selected_biome(
      const HomeReadyInput& input, core::ScalarClock clock) const noexcept;

  HomeReadyRequestResult request_checked(
      bool desired, const HomeReadyInput& input, core::ScalarClock clock,
      HomeReadyCommandSink sink) noexcept;
  HomeReadyRequestResult request_biome(
      std::uint32_t biome, const HomeReadyInput& input, core::ScalarClock clock,
      HomeReadyCommandSink sink) noexcept;

  [[nodiscard]] const PendingReadyToggle& pending_toggle() const noexcept {
    return toggle_;
  }
  [[nodiscard]] const PendingHomeBiome& pending_biome() const noexcept {
    return biome_;
  }

 private:
  PendingReadyToggle toggle_{};
  PendingHomeBiome biome_{};
};

}  // namespace florr::client::ui
