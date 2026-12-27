#pragma once

#include "core/linear_memory.hpp"

#include <cstdint>

namespace florr::client::core {

float descriptor_scale_5(LinearMemory memory, std::uint32_t descriptor) noexcept;  // f2655
std::uint32_t record_ready_or_flag(LinearMemory memory, std::uint32_t ignored,
                                   std::uint32_t record) noexcept;  // f2734
std::uint32_t copy_byte_range(LinearMemory memory, std::uint32_t ignored,
                              std::uint32_t source_begin,
                              std::uint32_t source_end,
                              std::uint32_t destination) noexcept;  // f2827
std::uint32_t widen_signed_byte_range(LinearMemory memory, std::uint32_t ignored,
                                      std::uint32_t source_begin,
                                      std::uint32_t source_end,
                                      std::uint32_t destination) noexcept;  // f2836
std::int32_t read_signed_byte_at_9(LinearMemory memory,
                                   std::uint32_t record) noexcept;  // f2859
std::int32_t read_signed_byte_at_8(LinearMemory memory,
                                   std::uint32_t record) noexcept;  // f2860
std::uint32_t read_word_at_12(LinearMemory memory,
                              std::uint32_t record) noexcept;  // f2865
std::uint32_t read_word_at_8(LinearMemory memory,
                             std::uint32_t record) noexcept;  // f2866
std::uint32_t select_byte_or_record(LinearMemory memory, std::uint32_t record,
                                    std::uint32_t value) noexcept;  // f2988
std::uint32_t select_word_or_pointer(LinearMemory memory,
                                     std::uint32_t record) noexcept;  // f2990
std::uint32_t nested_record_has_payload(LinearMemory memory,
                                        std::uint32_t record) noexcept;  // f3167
std::uint32_t less_x(LinearMemory memory, std::uint32_t left,
                     std::uint32_t right) noexcept;  // f3305
std::uint32_t greater_x(LinearMemory memory, std::uint32_t left,
                        std::uint32_t right) noexcept;  // f3306
std::uint32_t less_y(LinearMemory memory, std::uint32_t left,
                     std::uint32_t right) noexcept;  // f3307
std::uint32_t greater_y(LinearMemory memory, std::uint32_t left,
                        std::uint32_t right) noexcept;  // f3308
void subtract_position(LinearMemory memory, std::uint32_t destination,
                       std::uint32_t source, double ignored) noexcept;  // f3361
std::uint32_t record_matches_pair(LinearMemory memory, std::uint32_t record,
                                  std::uint32_t pair) noexcept;  // f5237
std::uint32_t read_second_byte(LinearMemory memory, std::uint32_t ignored,
                               std::uint32_t record) noexcept;  // f5349
std::uint32_t record_fields_differ(LinearMemory memory, std::uint32_t ignored,
                                   std::uint32_t left,
                                   std::uint32_t right) noexcept;  // f5410
std::uint32_t record_fields_equal(LinearMemory memory, std::uint32_t ignored,
                                  std::uint32_t left,
                                  std::uint32_t right) noexcept;  // f5411
std::uint32_t read_byte_2096(LinearMemory memory,
                             std::uint32_t record) noexcept;  // f5569
std::uint32_t animation_bucket(LinearMemory memory,
                               std::uint32_t record) noexcept;  // f7806
float animation_time_scale(LinearMemory memory,
                           std::uint32_t record) noexcept;  // f7865
float rarity_time_scale(LinearMemory memory,
                        std::uint32_t record) noexcept;  // f7914

}  // namespace florr::client::core
