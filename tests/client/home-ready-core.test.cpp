#include "ui/home_ready.hpp"

#include <bit>
#include <cassert>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <limits>
#include <string_view>
#include <string>
#include <vector>

namespace {

namespace core = florr::client::core;
namespace net = florr::client::net;
namespace ui = florr::client::ui;

struct Clock {
  double value{};
  unsigned reads{};
  core::ScalarClock view() noexcept {
    return {this, [](void* user) noexcept {
      auto& clock = *static_cast<Clock*>(user);
      ++clock.reads;
      return clock.value;
    }};
  }
};

struct Sink {
  bool accepts{true};
  std::vector<std::vector<std::byte>> commands;
  ui::HomeReadyCommandSink view() noexcept {
    return {this, [](void* user, std::span<const std::byte> bytes) noexcept {
      auto& sink = *static_cast<Sink*>(user);
      if (!sink.accepts) return false;
      sink.commands.emplace_back(bytes.begin(), bytes.end());
      return true;
    }};
  }
};

void profile_projection() {
  net::HomeProfile profile;
  profile.extensions.tag6 = 0xff02;
  profile.extensions.tag7 = 3;
  profile.extensions.tag13 = 100.5;
  auto facts = ui::home_ready_profile_facts(profile, 10);
  assert(facts.available_biomes == 0xff02);
  assert(facts.selected_biome == 3);
  assert(facts.hel_lock_until == 100.5);
  assert(facts.guest_limited);
  assert(!ui::home_ready_profile_facts(profile, 11).guest_limited);
  profile.fixed.header.nickname = "flower";
  assert(!ui::home_ready_profile_facts(profile, 1).guest_limited);
  profile.fixed.header.nickname.clear();
  for (unsigned flag = 0; flag < 4; ++flag) {
    profile.fixed.packed_flags = {};
    profile.fixed.packed_flags[flag] = true;
    assert(ui::home_ready_profile_facts(profile, 1).guest_limited ==
           (flag == 0 || flag == 3));
  }
}

void biome_predicates() {
  ui::HomeReadyProfileFacts profile{.available_biomes = 2, .selected_biome = 1};
  assert(ui::home_biome_available(profile, 100, 0));
  assert(ui::home_biome_available(profile, 100, 1));
  assert(!ui::home_biome_available(profile, 100, 2));
  assert(!ui::home_biome_available(profile, 100, 0xffffffff));
  assert(ui::home_biome_choices_visible(&profile, 100));
  assert(!ui::home_biome_choices_visible(nullptr, 100));
  assert(!ui::home_biome_choices_visible(&profile, std::nullopt));
  profile.hel_lock_until = 101;
  assert(!ui::home_biome_available(profile, 100, 0));
  assert(ui::home_biome_available(profile, 100, 4));
  assert(!ui::home_biome_choices_visible(&profile, 100));
  assert(ui::home_hel_lock_remaining(&profile, 100) == 1);
  assert(!ui::home_hel_lock_remaining(&profile, 101));
  assert(!ui::home_hel_lock_remaining(&profile, std::nullopt));
  assert(!ui::home_hel_lock_remaining(nullptr, 100));
  assert(ui::home_biome_choices_visible(&profile, 101));
  profile.available_biomes = 0xffe0;
  assert(!ui::home_biome_choices_visible(&profile, 100));
  assert(ui::home_biome_available(profile, 100, 4));
  profile.hel_lock_until = std::numeric_limits<double>::quiet_NaN();
  assert(!ui::home_hel_lock_remaining(&profile, 100));
  assert(!ui::home_biome_available(profile, 100, 4));
}

void ready_toggle() {
  ui::HomeReadyModel model;
  ui::HomeReadyInput input;
  Clock clock{100};
  Sink sink;
  assert(!model.checked(input, clock.view()));
  assert(clock.reads == 0);
  assert(model.request_checked(false, input, clock.view(), sink.view()) ==
         ui::HomeReadyRequestResult::unchanged);
  assert(model.request_checked(true, input, clock.view(), sink.view()) ==
         ui::HomeReadyRequestResult::unavailable);
  input.owner_present = true;
  assert(model.request_checked(true, input, clock.view(), sink.view()) ==
         ui::HomeReadyRequestResult::queued);
  assert((sink.commands == std::vector<std::vector<std::byte>>{
      {std::byte{93}, std::byte{1}}}));
  assert(model.pending_toggle().until_ms == 1100);
  assert(model.checked(input, clock.view()));
  assert(model.request_checked(true, input, clock.view(), sink.view()) ==
         ui::HomeReadyRequestResult::unchanged);
  input.first_view_flags = 2;
  assert(model.request_checked(false, input, clock.view(), sink.view()) ==
         ui::HomeReadyRequestResult::queued);
  assert(!model.checked(input, clock.view()));
  clock.value = std::nextafter(1100.0, 0.0);
  assert(!model.checked(input, clock.view()));
  clock.value = 1100;
  assert(model.checked(input, clock.view()));
  assert(!model.pending_toggle().active);
  sink.accepts = false;
  assert(model.request_checked(false, input, clock.view(), sink.view()) ==
         ui::HomeReadyRequestResult::rejected);
  assert(!model.pending_toggle().active);
  sink.accepts = true;
  assert(model.request_checked(false, input, clock.view(), sink.view()) ==
         ui::HomeReadyRequestResult::queued);
  clock.value = std::numeric_limits<double>::quiet_NaN();
  assert(model.checked(input, clock.view()));
  assert(!model.pending_toggle().active);
}

void biome_requests() {
  ui::HomeReadyModel model;
  ui::HomeReadyProfileFacts profile{
      .available_biomes = 31, .selected_biome = 2};
  ui::HomeReadyInput input{.owner_present = true,
      .profile_fresh = true, .profile = &profile, .world_unix_seconds = 100};
  Clock clock{50};
  Sink sink;
  assert(model.selected_biome(input, clock.view()) == 2);
  assert(clock.reads == 0);
  assert(model.request_biome(1, input, clock.view(), sink.view()) ==
         ui::HomeReadyRequestResult::queued);
  assert(sink.commands.back() == std::vector<std::byte>({
      std::byte{75}, std::byte{1}}));
  assert(model.pending_biome().until_ms == 2050);
  assert(model.selected_biome(input, clock.view()) == 1);
  profile.hel_lock_until = 101;
  assert(model.selected_biome(input, clock.view()) == 1);
  clock.value = std::nextafter(2050.0, 0.0);
  assert(model.selected_biome(input, clock.view()) == 1);
  clock.value = 2050;
  assert(model.selected_biome(input, clock.view()) == 4);
  assert(model.pending_biome().active);
  assert(model.request_biome(1, input, clock.view(), sink.view()) ==
         ui::HomeReadyRequestResult::unavailable);
  assert(model.request_biome(4, input, clock.view(), sink.view()) ==
         ui::HomeReadyRequestResult::queued);
  assert(model.request_biome(4, input, clock.view(), sink.view()) ==
         ui::HomeReadyRequestResult::queued);
  input.profile_fresh = false;
  assert(model.request_biome(4, input, clock.view(), sink.view()) ==
         ui::HomeReadyRequestResult::unavailable);
  input.profile_fresh = true;
  input.world_unix_seconds.reset();
  assert(model.request_biome(4, input, clock.view(), sink.view()) ==
         ui::HomeReadyRequestResult::unavailable);
  clock.value = 5000;
  assert(model.selected_biome(input, clock.view()) == 2);
  input.profile = nullptr;
  assert(model.selected_biome(input, clock.view()) == 0);
  input.profile = &profile;
  input.world_unix_seconds = 100;
  sink.accepts = false;
  const auto prior = model.pending_biome().until_ms;
  assert(model.request_biome(4, input, clock.view(), sink.view()) ==
         ui::HomeReadyRequestResult::rejected);
  assert(model.pending_biome().until_ms == prior);
}

void observe_gates() {
  unsigned mask{}, lock_mode{};
  while (std::cin >> mask >> lock_mode) {
    ui::HomeReadyProfileFacts profile{
        .available_biomes = static_cast<std::uint16_t>(mask)};
    if (lock_mode) profile.hel_lock_until = 98.0 + lock_mode;
    for (const auto option : {0xffffffffu, 0u, 1u, 2u, 3u, 4u, 5u, 31u, 0x7fffffffu}) {
      std::cout << ui::home_biome_available(profile, 100, option);
    }
    std::cout << ' ' << ui::home_biome_choices_visible(&profile, 100) << '\n';
  }
}

void observe_toggle() {
  ui::HomeReadyModel model;
  Sink sink;
  Clock clock;
  bool reset{}, owner{}, view{}, desired{};
  unsigned flags{};
  std::string now_bits;
  while (std::cin >> reset >> owner >> view >> flags >> desired >> now_bits) {
    if (reset) {
      model = {};
      sink.commands.clear();
    }
    std::uint64_t bits{};
    const auto parsed = std::from_chars(
        now_bits.data(), now_bits.data() + now_bits.size(), bits, 16);
    assert(parsed.ec == std::errc{} && parsed.ptr == now_bits.data() + now_bits.size());
    clock.value = std::bit_cast<double>(bits);
    const ui::HomeReadyInput input{
        .owner_present = owner,
        .first_view_flags = view
            ? std::optional{static_cast<std::uint8_t>(flags)} : std::nullopt};
    (void)model.request_checked(desired, input, clock.view(), sink.view());
    const auto& pending = model.pending_toggle();
    std::cout << sink.commands.size() << ' ' << pending.active << ' '
              << pending.requested << ' ' << std::hex
              << std::bit_cast<std::uint64_t>(pending.until_ms) << std::dec << ' ';
    for (const auto& command : sink.commands) {
      for (const auto byte : command) {
        constexpr std::string_view hex = "0123456789abcdef";
        const auto value = std::to_integer<unsigned>(byte);
        std::cout << hex[value >> 4] << hex[value & 15];
      }
    }
    std::cout << '\n';
  }
}

}  // namespace

int main(int argc, char** argv) {
  if (argc == 2 && std::string_view(argv[1]) == "observe-gates") {
    observe_gates();
  } else if (argc == 2 && std::string_view(argv[1]) == "observe-toggle") {
    observe_toggle();
  } else {
    profile_projection();
    biome_predicates();
    ready_toggle();
    biome_requests();
  }
}
