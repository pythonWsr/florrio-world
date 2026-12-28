#pragma once

#include "host/linear_memory.hpp"
#include "core/storage_helpers.hpp"

#include <cstdint>

namespace florr::client::core {

// Compatibility entry points retain the recovered ABI. Semantic callers use
// the typed records in core/storage_helpers.hpp instead.
void initialize_invalid_record(LinearMemory memory, std::uint32_t destination,
                               std::uint32_t ignored0, std::uint32_t ignored1,
                               std::uint32_t ignored2) noexcept;  // f2999
void initialize_invalid_record_with_payload(
    LinearMemory memory, std::uint32_t destination, std::uint32_t ignored0,
    std::int64_t ignored1, std::uint32_t ignored2,
    std::uint32_t ignored3) noexcept;  // f3000
std::uint32_t return_first_argument(std::uint32_t value,
                                    std::uint32_t ignored0,
                                    std::uint32_t ignored1) noexcept;  // f3001
std::uint32_t store_word_at_32_return_zero(
    LinearMemory memory, std::uint32_t ignored0, std::uint32_t destination,
    std::uint32_t source) noexcept;  // f3040
std::uint32_t read_first_byte(LinearMemory memory,
                              std::uint32_t address) noexcept;  // f3240
std::uint32_t set_record_active(LinearMemory memory,
                                std::uint32_t record,
                                std::uint32_t ignored) noexcept;  // f3268
std::uint32_t read_nested_word_plus_8(LinearMemory memory,
                                      std::uint32_t record) noexcept;  // f3275
void clear_six_words(LinearMemory memory, std::uint32_t record) noexcept;  // f3326
void clear_byte_edges_12(LinearMemory memory, std::uint32_t record,
                         std::uint32_t ignored0,
                         std::uint32_t ignored1) noexcept;  // f3381
void clear_byte_edges_8(LinearMemory memory, std::uint32_t record,
                        std::uint32_t ignored0,
                        std::uint32_t ignored1) noexcept;  // f3463
void copy_record_tail(LinearMemory memory, std::uint32_t destination,
                      std::uint32_t source) noexcept;  // f3467
std::uint32_t record_tail_is_kind_two(LinearMemory memory,
                                      std::uint32_t record) noexcept;  // f3468
void reset_byte_372(LinearMemory memory, std::uint32_t record) noexcept;  // f3476
std::uint32_t record_payload_plus_3352(std::uint32_t record) noexcept;  // f3532
void reset_payload_byte_3328(LinearMemory memory,
                             std::uint32_t record) noexcept;  // f3536
void move_record_with_reset(LinearMemory memory, std::uint32_t destination,
                            std::uint32_t source) noexcept;  // f3605
void reset_byte_1928(LinearMemory memory, std::uint32_t record) noexcept;  // f3616
void store_negative_thousand(LinearMemory memory, std::uint32_t ignored,
                             std::uint32_t destination) noexcept;  // f3623
void copy_word_to_40_with_negative_991(LinearMemory memory,
                                       std::uint32_t source,
                                       std::uint32_t destination) noexcept;  // f3654
void store_negative_992(LinearMemory memory, std::uint32_t ignored,
                        std::uint32_t destination) noexcept;  // f3658
void reset_bytes_1664_and_976(LinearMemory memory,
                              std::uint32_t record) noexcept;  // f3661
void copy_effect_record(LinearMemory memory, std::uint32_t destination,
                        std::uint32_t source) noexcept;  // f3739
void clear_two_leading_bytes(LinearMemory memory, std::uint32_t record,
                             std::uint32_t ignored0,
                             std::uint32_t ignored1) noexcept;  // f3776
void clear_two_leading_bytes_alt(LinearMemory memory,
                                 std::uint32_t record,
                                 std::uint32_t ignored0,
                                 std::uint32_t ignored1) noexcept;  // f3806
void clear_three_words(LinearMemory memory, std::uint32_t record,
                       std::uint32_t ignored0,
                       std::uint32_t ignored1) noexcept;  // f3852
void initialize_small_color_record(LinearMemory memory,
                                   std::uint32_t record,
                                   std::uint32_t ignored) noexcept;  // f3989
void clear_byte_48(LinearMemory memory, std::uint32_t record) noexcept;  // f5169

}  // namespace florr::client::core
