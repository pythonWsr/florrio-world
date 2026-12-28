#pragma once

#include "core/descriptor_helpers.hpp"
#include "host/linear_memory.hpp"

#include <cstdint>

namespace florr::client::host {

core::DescriptorFields read_descriptor_fields(core::LinearMemory memory,
                                              std::uint32_t descriptor) noexcept;
std::uint8_t read_descriptor_kind(core::LinearMemory memory,
                                  std::uint32_t descriptor) noexcept;
core::DescriptorHeader read_descriptor_header(core::LinearMemory memory,
                                              std::uint32_t descriptor) noexcept;
void write_descriptor_marker(core::LinearMemory memory,
                             std::uint32_t destination,
                             core::FloatMarker marker) noexcept;
double descriptor_scale(core::LinearMemory memory,
                        std::uint32_t descriptor) noexcept;
float descriptor_scale(core::LinearMemory memory, std::uint32_t descriptor,
                       double multiplier) noexcept;

}  // namespace florr::client::host

namespace florr::client::core {

// Legacy Wasm-shaped entry points. Their layout access lives in this host
// adapter; semantic callers use the typed APIs in descriptor_helpers.hpp.
std::uint8_t descriptor_kind(LinearMemory memory,
                             std::uint32_t descriptor) noexcept;
DescriptorFields descriptor_fields(LinearMemory memory,
                                   std::uint32_t descriptor) noexcept;
std::uint32_t descriptor_kind_is_below_seven(
    LinearMemory memory, std::uint32_t descriptor,
    std::uint32_t ignored) noexcept;  // f2610
std::uint32_t descriptor_parent_flag_clear(
    LinearMemory memory, std::uint32_t ignored,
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
void initialize_marker_10_if_present(
    LinearMemory memory, std::uint32_t destination, std::uint32_t ignored,
    std::uint32_t source) noexcept;  // f2776
float descriptor_scale_12(LinearMemory memory,
                          std::uint32_t descriptor) noexcept;  // f2615
float descriptor_scale_5(LinearMemory memory,
                         std::uint32_t descriptor) noexcept;  // f2655
float descriptor_scale_10(LinearMemory memory,
                          std::uint32_t descriptor) noexcept;  // f2622
float descriptor_scale_54(LinearMemory memory,
                          std::uint32_t descriptor) noexcept;  // f2634
std::uint32_t descriptor_state(LinearMemory memory,
                               std::uint32_t descriptor) noexcept;  // f7186
std::uint32_t descriptor_rarity_bucket(
    LinearMemory memory, std::uint32_t descriptor) noexcept;  // f7205
std::uint32_t descriptor_category(LinearMemory memory,
                                  std::uint32_t descriptor) noexcept;  // f7208
float descriptor_color_scale(LinearMemory memory,
                             std::uint32_t descriptor) noexcept;  // f7386

}  // namespace florr::client::core
