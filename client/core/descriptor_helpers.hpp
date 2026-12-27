#pragma once

#include "core/linear_memory.hpp"

#include <cstdint>

namespace florr::client::core {

std::uint32_t descriptor_kind_is_below_seven(LinearMemory memory,
                                             std::uint32_t descriptor,
                                             std::uint32_t ignored) noexcept;  // f2610
std::uint32_t descriptor_parent_flag_clear(LinearMemory memory,
                                           std::uint32_t ignored,
                                           std::uint32_t record) noexcept;  // f2611
void initialize_descriptor_marker(LinearMemory memory, std::uint32_t destination,
                                  std::uint32_t ignored0,
                                  std::uint32_t ignored1) noexcept;  // f2614
void initialize_marker_10(LinearMemory memory, std::uint32_t destination,
                          std::uint32_t ignored0,
                          std::uint32_t ignored1) noexcept;  // f2503
void initialize_marker_14(LinearMemory memory, std::uint32_t destination,
                          std::uint32_t ignored0,
                          std::uint32_t ignored1) noexcept;  // f2653
void initialize_marker_50(LinearMemory memory, std::uint32_t destination,
                          std::uint32_t ignored0,
                          std::uint32_t ignored1) noexcept;  // f7323
void initialize_marker_10_if_present(LinearMemory memory,
                                    std::uint32_t destination,
                                    std::uint32_t ignored,
                                    std::uint32_t source) noexcept;  // f2776
float descriptor_scale_12(LinearMemory memory, std::uint32_t descriptor) noexcept;  // f2615
float descriptor_scale_10(LinearMemory memory, std::uint32_t descriptor) noexcept;  // f2622
float descriptor_scale_54(LinearMemory memory, std::uint32_t descriptor) noexcept;  // f2634
std::uint32_t descriptor_state(LinearMemory memory, std::uint32_t descriptor) noexcept;  // f7186
std::uint32_t descriptor_rarity_bucket(LinearMemory memory,
                                       std::uint32_t descriptor) noexcept;  // f7205
std::uint32_t descriptor_category(LinearMemory memory,
                                  std::uint32_t descriptor) noexcept;  // f7208
float descriptor_color_scale(LinearMemory memory,
                             std::uint32_t descriptor) noexcept;  // f7386

}  // namespace florr::client::core
