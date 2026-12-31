#include "browser/snapshot_playback.hpp"

#include <bit>
#include <cstdint>
#include <iomanip>
#include <iostream>

int main() {
  using namespace florr::client::browser;
  unsigned active;
  std::uint64_t applied_bits, now_bits;
  std::uint32_t queued;
  while (std::cin >> std::dec >> active >> std::hex >> applied_bits >>
         std::dec >> queued >> std::hex >> now_bits) {
    SnapshotPlaybackState state{active != 0, std::bit_cast<double>(applied_bits)};
    const auto result = advance_snapshot_playback(
        state, queued, std::bit_cast<double>(now_bits));
    std::cout << std::dec << result.has_value() << ' ' << state.active << ' '
              << std::hex << std::setfill('0') << std::setw(16)
              << std::bit_cast<std::uint64_t>(state.applied_ms) << ' '
              << std::setw(16)
              << std::bit_cast<std::uint64_t>(result.value_or(0.0)) << '\n';
  }
}
