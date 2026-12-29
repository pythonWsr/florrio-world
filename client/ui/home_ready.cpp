#include "ui/home_ready.hpp"

#include "net/packet_writer.hpp"

#include <array>

namespace florr::client::ui {

HomeReadyProfileFacts home_ready_profile_facts(
    const net::HomeProfile& profile, std::uint32_t displayed_level) noexcept {
  return {
      .available_biomes = profile.extensions.tag6,
      .selected_biome = profile.extensions.tag7,
      .hel_lock_until = profile.extensions.tag13,
      .guest_limited = profile.fixed.header.nickname.empty() &&
          !profile.fixed.overrides_nickname_level_threshold() &&
          displayed_level <= 10,
  };
}

bool home_biome_available(const HomeReadyProfileFacts& profile,
                          double world_unix_seconds,
                          std::uint32_t biome) noexcept {
  if (profile.hel_lock_until &&
      *profile.hel_lock_until > world_unix_seconds) {
    return biome == 4;
  }
  if (biome > 4) return false;
  return biome == 0 ? (profile.available_biomes & 31) != 0
                    : (profile.available_biomes & (1u << biome)) != 0;
}

bool home_biome_choices_visible(
    const HomeReadyProfileFacts* profile,
    std::optional<double> world_unix_seconds) noexcept {
  if (!profile || !world_unix_seconds ||
      !(profile->available_biomes & 31)) return false;
  unsigned count{};
  for (std::uint32_t biome = 0; biome < 5; ++biome) {
    count += home_biome_available(*profile, *world_unix_seconds, biome);
  }
  return count > 1;
}

std::optional<double> home_hel_lock_remaining(
    const HomeReadyProfileFacts* profile,
    std::optional<double> world_unix_seconds) noexcept {
  if (!profile || !world_unix_seconds || !profile->hel_lock_until ||
      !(*profile->hel_lock_until > *world_unix_seconds)) return std::nullopt;
  return *profile->hel_lock_until - *world_unix_seconds;
}

bool HomeReadyModel::checked(
    const HomeReadyInput& input, core::ScalarClock clock) noexcept {
  if (toggle_.active) {
    if (clock.now() < toggle_.until_ms) return toggle_.requested;
    toggle_.active = false;
  }
  return input.owner_present && input.first_view_flags &&
         (*input.first_view_flags & 2) != 0;
}

std::uint32_t HomeReadyModel::selected_biome(
    const HomeReadyInput& input, core::ScalarClock clock) const noexcept {
  if (biome_.active && clock.now() < biome_.until_ms) return biome_.requested;
  if (!input.profile) return 0;
  if (home_hel_lock_remaining(input.profile, input.world_unix_seconds)) return 4;
  return input.profile->selected_biome;
}

HomeReadyRequestResult HomeReadyModel::request_checked(
    bool desired, const HomeReadyInput& input, core::ScalarClock clock,
    HomeReadyCommandSink sink) noexcept {
  if (checked(input, clock) == desired) return HomeReadyRequestResult::unchanged;
  if (!input.owner_present) return HomeReadyRequestResult::unavailable;
  const std::array command{std::byte{93}, static_cast<std::byte>(desired)};
  if (!sink.enqueue || !sink.enqueue(sink.context, command))
    return HomeReadyRequestResult::rejected;
  toggle_ = {desired, clock.now() + 1000.0, true};
  return HomeReadyRequestResult::queued;
}

HomeReadyRequestResult HomeReadyModel::request_biome(
    std::uint32_t biome, const HomeReadyInput& input, core::ScalarClock clock,
    HomeReadyCommandSink sink) noexcept {
  if (!input.profile_fresh || !input.profile || !input.world_unix_seconds ||
      !home_biome_available(*input.profile, *input.world_unix_seconds, biome)) {
    return HomeReadyRequestResult::unavailable;
  }
  std::array<std::byte, 6> command{};
  net::PacketWriter writer(command);
  (void)writer.write_byte(75);
  (void)writer.write_varuint32(biome);
  if (!sink.enqueue || !sink.enqueue(sink.context, writer.bytes()))
    return HomeReadyRequestResult::rejected;
  biome_ = {biome, clock.now() + 2000.0, true};
  return HomeReadyRequestResult::queued;
}

}  // namespace florr::client::ui
