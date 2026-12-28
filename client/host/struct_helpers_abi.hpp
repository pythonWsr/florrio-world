#pragma once

#include "host/linear_memory.hpp"
#include "core/struct_helpers.hpp"

#include <cstdint>

namespace florr::client::core {

// Legacy f-number entry points. These wrappers are the only layer that knows
// the frozen linear-memory layout; each delegates to the typed core helpers.
std::uint32_t load_u32(LinearMemory memory, std::uint32_t address) noexcept;
std::uint32_t load_u24(LinearMemory memory, std::uint32_t address) noexcept;
std::uint32_t load_u16(LinearMemory memory, std::uint32_t address) noexcept;

std::uint32_t read_nested_plus_4(LinearMemory memory, std::uint32_t address,
                                 std::uint32_t ignored) noexcept;
std::uint32_t indexed_record_address(LinearMemory memory, std::uint32_t base,
                                     std::uint32_t index) noexcept;
void copy_nested_word_pair(LinearMemory memory, std::uint32_t destination,
                           std::uint32_t base,
                           std::uint32_t ignored) noexcept;
std::uint32_t store_argument_return_three(
    LinearMemory memory, std::uint32_t ignored0, std::uint32_t ignored1,
    std::uint32_t value, std::uint32_t ignored3,
    std::uint32_t destination) noexcept;
float read_nested_f32(LinearMemory memory, std::uint32_t base,
                      std::uint32_t ignored) noexcept;
void write_tagged_eleven(LinearMemory memory, std::uint32_t destination,
                         std::uint32_t ignored0,
                         std::uint32_t ignored1) noexcept;
void copy_two_words(LinearMemory memory, std::uint32_t destination,
                    std::uint32_t ignored,
                    std::uint32_t source) noexcept;
std::uint32_t equal_loaded_words(LinearMemory memory, std::uint32_t ignored,
                                 std::uint32_t left,
                                 std::uint32_t right) noexcept;
std::uint32_t read_byte_628(LinearMemory memory,
                            std::uint32_t address) noexcept;
std::uint32_t read_byte_629(LinearMemory memory,
                            std::uint32_t address) noexcept;
std::uint32_t read_byte_632(LinearMemory memory,
                            std::uint32_t address) noexcept;
std::uint32_t read_byte_1801(LinearMemory memory,
                             std::uint32_t address) noexcept;
std::uint32_t greater_than_point_9999(
    LinearMemory memory, std::uint32_t ignored,
    std::uint32_t address) noexcept;
std::uint32_t equal_two_bytes(LinearMemory memory, std::uint32_t ignored,
                              std::uint32_t left,
                              std::uint32_t right) noexcept;
void clear_edge_bytes(LinearMemory memory, std::uint32_t destination,
                      std::uint32_t ignored0,
                      std::uint32_t ignored1) noexcept;
void copy_u16(LinearMemory memory, std::uint32_t destination,
              std::uint32_t ignored, std::uint32_t source) noexcept;
std::uint32_t select_record_or_zero(LinearMemory memory, std::uint32_t record,
                                    std::uint32_t other) noexcept;
void copy_u32(LinearMemory memory, std::uint32_t ignored0,
              std::uint32_t destination, std::uint32_t source) noexcept;
std::uint32_t unequal_loaded_words(LinearMemory memory, std::uint32_t ignored,
                                   std::uint32_t left,
                                   std::uint32_t right) noexcept;
void write_six_and_copy_pair(LinearMemory memory, std::uint32_t destination,
                             std::uint32_t ignored,
                             std::uint32_t source) noexcept;

float read_f32_field(LinearMemory memory, std::uint32_t ignored,
                     std::uint32_t address) noexcept;
float read_f32_or_90(LinearMemory memory, std::uint32_t ignored,
                     std::uint32_t address) noexcept;
void copy_record_word_pair(LinearMemory memory, std::uint32_t destination,
                           std::uint32_t ignored,
                           std::uint32_t record) noexcept;
void copy_selected_word_pair_plus_4(
    LinearMemory memory, std::uint32_t destination, std::uint32_t owner,
    std::uint32_t record) noexcept;
void copy_selected_word_pair(
    LinearMemory memory, std::uint32_t destination, std::uint32_t owner,
    std::uint32_t record) noexcept;
std::uint32_t read_field_plus_8(LinearMemory memory, std::uint32_t ignored,
                                std::uint32_t address) noexcept;
std::int32_t constant_minus_two(LinearMemory memory, std::uint32_t ignored,
                                std::uint32_t address) noexcept;
std::uint32_t equal_first_bytes(LinearMemory memory, std::uint32_t ignored,
                                std::uint32_t left,
                                std::uint32_t right) noexcept;

}  // namespace florr::client::core
