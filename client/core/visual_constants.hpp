#pragma once

#include "core/linear_memory.hpp"

#include <cstdint>

namespace florr::client::core {

float visual_scale_30_or_10(LinearMemory memory, std::uint32_t record) noexcept;  // f7490
float visual_scale_50_or_25(LinearMemory memory, std::uint32_t record) noexcept;  // f7492
float visual_flag_71(LinearMemory memory, std::uint32_t record) noexcept;  // f7532
float visual_flag_72(LinearMemory memory, std::uint32_t record) noexcept;  // f7540
std::uint32_t visual_is_72(LinearMemory memory, std::uint32_t record) noexcept;  // f7541
float visual_scale_30_or_15(LinearMemory memory, std::uint32_t record) noexcept;  // f7542
float visual_scale_150_or_60(LinearMemory memory, std::uint32_t record) noexcept;  // f7543
float visual_flag_74(LinearMemory memory, std::uint32_t record) noexcept;  // f7572
float visual_scale_15_or_25(LinearMemory memory, std::uint32_t record) noexcept;  // f7573
float visual_scale_10_or_20(LinearMemory memory, std::uint32_t record) noexcept;  // f7673

}  // namespace florr::client::core
