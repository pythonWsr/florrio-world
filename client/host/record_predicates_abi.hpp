#pragma once

#include "host/linear_memory.hpp"

#include <cstdint>

namespace florr::client::host {

// Wasm-shaped compatibility entry points. Address interpretation and scalar
// field access stay here; semantic callers use core/record_predicates.hpp.
std::uint32_t record_ready_or_flag(core::LinearMemory memory,
                                   std::uint32_t ignored,
                                   std::uint32_t record) noexcept;  // f2734
std::uint32_t copy_byte_range(core::LinearMemory memory, std::uint32_t ignored,
                              std::uint32_t source_begin,
                              std::uint32_t source_end,
                              std::uint32_t destination) noexcept;  // f2827
std::uint32_t widen_signed_byte_range(core::LinearMemory memory,
                                      std::uint32_t ignored,
                                      std::uint32_t source_begin,
                                      std::uint32_t source_end,
                                      std::uint32_t destination) noexcept;  // f2836
std::int32_t read_signed_byte_at_9(core::LinearMemory memory,
                                   std::uint32_t record) noexcept;  // f2859
std::int32_t read_signed_byte_at_8(core::LinearMemory memory,
                                   std::uint32_t record) noexcept;  // f2860
std::uint32_t read_word_at_12(core::LinearMemory memory,
                              std::uint32_t record) noexcept;  // f2865
std::uint32_t read_word_at_8(core::LinearMemory memory,
                             std::uint32_t record) noexcept;  // f2866
std::uint32_t select_byte_or_record(core::LinearMemory memory,
                                    std::uint32_t record,
                                    std::uint32_t value) noexcept;  // f2988
std::uint32_t select_word_or_pointer(core::LinearMemory memory,
                                     std::uint32_t record) noexcept;  // f2990
std::uint32_t nested_record_has_payload(core::LinearMemory memory,
                                        std::uint32_t record) noexcept;  // f3167
std::uint32_t less_x(core::LinearMemory memory, std::uint32_t left,
                     std::uint32_t right) noexcept;  // f3305
std::uint32_t greater_x(core::LinearMemory memory, std::uint32_t left,
                        std::uint32_t right) noexcept;  // f3306
std::uint32_t less_y(core::LinearMemory memory, std::uint32_t left,
                     std::uint32_t right) noexcept;  // f3307
std::uint32_t greater_y(core::LinearMemory memory, std::uint32_t left,
                        std::uint32_t right) noexcept;  // f3308
void subtract_position(core::LinearMemory memory, std::uint32_t destination,
                       std::uint32_t source, double ignored) noexcept;  // f3361
std::uint32_t record_matches_pair(core::LinearMemory memory,
                                  std::uint32_t record,
                                  std::uint32_t pair) noexcept;  // f5237
std::uint32_t read_second_byte(core::LinearMemory memory,
                               std::uint32_t ignored,
                               std::uint32_t record) noexcept;  // f5349
std::uint32_t record_fields_differ(core::LinearMemory memory,
                                   std::uint32_t ignored,
                                   std::uint32_t left,
                                   std::uint32_t right) noexcept;  // f5410
std::uint32_t record_fields_equal(core::LinearMemory memory,
                                  std::uint32_t ignored,
                                  std::uint32_t left,
                                  std::uint32_t right) noexcept;  // f5411
std::uint32_t read_byte_2096(core::LinearMemory memory,
                             std::uint32_t record) noexcept;  // f5569
std::uint32_t animation_bucket(core::LinearMemory memory,
                               std::uint32_t record) noexcept;  // f7806
float animation_time_scale(core::LinearMemory memory,
                           std::uint32_t record) noexcept;  // f7865
float rarity_time_scale(core::LinearMemory memory,
                        std::uint32_t record) noexcept;  // f7914

}  // namespace florr::client::host
