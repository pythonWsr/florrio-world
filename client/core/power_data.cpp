#include "core/power_data.hpp"

namespace florr::client::core {

void write_power_data(LinearMemory memory) noexcept {
  for (std::uint32_t i = 0; i < power_data_bits.size(); ++i) {
    memory.store<std::uint64_t>(PowerDataLayout::begin, i * sizeof(std::uint64_t),
                                power_data_bits[i]);
  }
}

}  // namespace florr::client::core
