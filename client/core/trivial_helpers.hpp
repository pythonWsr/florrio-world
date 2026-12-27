#pragma once

#include "core/linear_memory.hpp"

#include <cstdint>

namespace florr::client::core {

std::uint32_t return_zero3(std::uint32_t ignored0, std::uint32_t ignored1,
                           std::uint32_t ignored2) noexcept;  // f494
std::uint32_t return_zero2(std::uint32_t ignored0,
                           std::uint32_t ignored1) noexcept;  // f537
std::uint32_t return_one2(std::uint32_t ignored0,
                          std::uint32_t ignored1) noexcept;  // f584
std::uint32_t return_second(std::uint32_t ignored0,
                            std::uint32_t second) noexcept;  // f692
[[noreturn]] void unreachable_helper() noexcept;              // f800
void store_fixed_word(LinearMemory memory, std::uint32_t destination,
                      std::uint32_t ignored) noexcept;         // f806
std::int32_t return_minus_one(std::uint32_t ignored0,
                              std::uint32_t ignored1) noexcept;  // f1546
std::uint32_t store_two_and_return_three(
    LinearMemory memory, std::uint32_t ignored0, std::uint32_t ignored1,
    std::uint32_t first_value, std::uint32_t ignored3,
    std::uint32_t first_destination, std::uint32_t second_value,
    std::uint32_t ignored6, std::uint32_t second_destination) noexcept;  // f1657

}  // namespace florr::client::core
