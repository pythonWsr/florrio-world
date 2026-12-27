#pragma once

#include "core/linear_memory.hpp"

#include <cstdint>

namespace florr::client::core {

// Raw little-endian integer readers from the binary codec family.
std::uint32_t load_u32(LinearMemory memory, std::uint32_t address) noexcept;  // f3236
std::uint32_t load_u24(LinearMemory memory, std::uint32_t address) noexcept;  // f3237
std::uint32_t load_u16(LinearMemory memory, std::uint32_t address) noexcept;  // f3238

std::uint32_t read_nested_plus_4(LinearMemory memory, std::uint32_t address,
                                 std::uint32_t ignored) noexcept;  // f872
std::uint32_t indexed_record_address(LinearMemory memory, std::uint32_t base,
                                     std::uint32_t index) noexcept;  // f932
void copy_nested_word_pair(LinearMemory memory, std::uint32_t destination,
                           std::uint32_t base,
                           std::uint32_t ignored) noexcept;  // f942
std::uint32_t store_argument_return_three(
    LinearMemory memory, std::uint32_t ignored0, std::uint32_t ignored1,
    std::uint32_t value, std::uint32_t ignored3,
    std::uint32_t destination) noexcept;  // f1007
float read_nested_f32(LinearMemory memory, std::uint32_t base,
                      std::uint32_t ignored) noexcept;  // f1030
void write_tagged_eleven(LinearMemory memory, std::uint32_t destination,
                         std::uint32_t ignored0,
                         std::uint32_t ignored1) noexcept;  // f1100
void copy_two_words(LinearMemory memory, std::uint32_t destination,
                    std::uint32_t source,
                    std::uint32_t ignored) noexcept;  // f1145
std::uint32_t equal_loaded_words(LinearMemory memory, std::uint32_t ignored,
                                 std::uint32_t left,
                                 std::uint32_t right) noexcept;  // f1551
std::uint32_t read_byte_628(LinearMemory memory,
                            std::uint32_t address) noexcept;  // f1574
std::uint32_t read_byte_629(LinearMemory memory,
                            std::uint32_t address) noexcept;  // f2440
std::uint32_t read_byte_632(LinearMemory memory,
                            std::uint32_t address) noexcept;  // f5243
std::uint32_t read_byte_1801(LinearMemory memory,
                             std::uint32_t address) noexcept;  // f4015
std::uint32_t greater_than_point_9999(
    LinearMemory memory, std::uint32_t ignored,
    std::uint32_t address) noexcept;  // f1951
std::uint32_t equal_two_bytes(LinearMemory memory, std::uint32_t ignored,
                              std::uint32_t left,
                              std::uint32_t right) noexcept;  // f1952
void clear_edge_bytes(LinearMemory memory, std::uint32_t destination,
                      std::uint32_t ignored0,
                      std::uint32_t ignored1) noexcept;  // f1953
void copy_u16(LinearMemory memory, std::uint32_t destination,
              std::uint32_t ignored, std::uint32_t source) noexcept;  // f2101
std::uint32_t select_record_or_zero(LinearMemory memory, std::uint32_t record,
                                    std::uint32_t other) noexcept;  // f2345
void copy_u32(LinearMemory memory, std::uint32_t ignored0,
              std::uint32_t destination, std::uint32_t source) noexcept;  // f2392
std::uint32_t unequal_loaded_words(LinearMemory memory, std::uint32_t ignored,
                                   std::uint32_t left,
                                   std::uint32_t right) noexcept;  // f2396
void write_six_and_copy_pair(LinearMemory memory, std::uint32_t destination,
                             std::uint32_t ignored,
                             std::uint32_t source) noexcept;  // f2437

// Small field/record helpers used by the client-side animation structures.
float read_f32_field(LinearMemory memory, std::uint32_t ignored,
                     std::uint32_t address) noexcept;  // f3513
float read_f32_or_90(LinearMemory memory, std::uint32_t ignored,
                     std::uint32_t address) noexcept;  // f3514
void copy_record_word_pair(LinearMemory memory, std::uint32_t destination,
                           std::uint32_t ignored,
                           std::uint32_t record) noexcept;  // f3515
void copy_selected_word_pair_plus_4(
    LinearMemory memory, std::uint32_t destination, std::uint32_t owner,
    std::uint32_t record) noexcept;  // f3516
void copy_selected_word_pair(
    LinearMemory memory, std::uint32_t destination, std::uint32_t owner,
    std::uint32_t record) noexcept;  // f3517
std::uint32_t read_field_plus_8(LinearMemory memory, std::uint32_t ignored,
                                std::uint32_t address) noexcept;  // f3518
std::int32_t constant_minus_two(LinearMemory memory, std::uint32_t ignored,
                                std::uint32_t address) noexcept;  // f3519
std::uint32_t equal_first_bytes(LinearMemory memory, std::uint32_t ignored,
                                std::uint32_t left,
                                std::uint32_t right) noexcept;  // f3520

}  // namespace florr::client::core
