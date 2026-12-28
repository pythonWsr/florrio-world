#pragma once

#include "host/linear_memory.hpp"
#include "core/numeric_format.hpp"

namespace florr::client::core {

void initialize_numeric_format_data(LinearMemory memory) noexcept;
std::uint32_t write_four_decimal_digits(LinearMemory memory,
                                        std::uint32_t destination,
                                        std::uint32_t value) noexcept;
void shift_word_pair_left(LinearMemory memory, std::uint32_t address,
                          std::uint32_t distance) noexcept;
void shift_word_pair_right(LinearMemory memory, std::uint32_t address,
                           std::uint32_t distance) noexcept;
std::uint64_t parse_unsigned_integer(LinearMemory memory,
                                     std::uint32_t input,
                                     std::uint32_t end_output,
                                     std::uint32_t base) noexcept;
std::uint32_t scan_byte_range(LinearMemory memory, std::uint32_t first,
                              std::uint32_t last,
                              std::uint32_t byte) noexcept;

}  // namespace florr::client::core
