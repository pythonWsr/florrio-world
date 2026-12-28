#pragma once

#include "host/linear_memory.hpp"
#include "core/visual_constants.hpp"

namespace florr::client::core {

float visual_scale_30_or_10(LinearMemory memory, std::uint32_t record) noexcept;
float visual_scale_50_or_25(LinearMemory memory, std::uint32_t record) noexcept;
float visual_flag_71(LinearMemory memory, std::uint32_t record) noexcept;
float visual_flag_72(LinearMemory memory, std::uint32_t record) noexcept;
std::uint32_t visual_is_72(LinearMemory memory, std::uint32_t record) noexcept;
float visual_scale_30_or_15(LinearMemory memory, std::uint32_t record) noexcept;
float visual_scale_150_or_60(LinearMemory memory, std::uint32_t record) noexcept;
float visual_flag_74(LinearMemory memory, std::uint32_t record) noexcept;
float visual_scale_15_or_25(LinearMemory memory, std::uint32_t record) noexcept;
float visual_scale_10_or_20(LinearMemory memory, std::uint32_t record) noexcept;

}  // namespace florr::client::core
