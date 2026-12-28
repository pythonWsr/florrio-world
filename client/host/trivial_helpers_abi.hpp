#pragma once

#include "host/linear_memory.hpp"
#include "core/trivial_helpers.hpp"

#include <cstdint>

namespace florr::client::core {

void store_fixed_word(LinearMemory memory, std::uint32_t destination,
                      std::uint32_t ignored) noexcept;  // f806
std::uint32_t store_two_and_return_three(
    LinearMemory memory, std::uint32_t ignored0, std::uint32_t ignored1,
    std::uint32_t first_value, std::uint32_t ignored3,
    std::uint32_t first_destination, std::uint32_t second_value,
    std::uint32_t ignored6, std::uint32_t second_destination) noexcept;  // f1657

}  // namespace florr::client::core
