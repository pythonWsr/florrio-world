#include "host/visual_constants_abi.hpp"

namespace florr::client::core {
namespace {

VisualType visual_type(LinearMemory memory, std::uint32_t record) noexcept {
  return {memory.load<std::uint8_t>(record, 4)};
}

}  // namespace

float visual_scale_30_or_10(LinearMemory memory,
                            std::uint32_t record) noexcept {
  return visual_scale_30_or_10(visual_type(memory, record));
}

float visual_scale_50_or_25(LinearMemory memory,
                            std::uint32_t record) noexcept {
  return visual_scale_50_or_25(visual_type(memory, record));
}

float visual_flag_71(LinearMemory memory, std::uint32_t record) noexcept {
  return visual_flag_71(visual_type(memory, record));
}

float visual_flag_72(LinearMemory memory, std::uint32_t record) noexcept {
  return visual_flag_72(visual_type(memory, record));
}

std::uint32_t visual_is_72(LinearMemory memory,
                           std::uint32_t record) noexcept {
  return visual_is_72(visual_type(memory, record));
}

float visual_scale_30_or_15(LinearMemory memory,
                            std::uint32_t record) noexcept {
  return visual_scale_30_or_15(visual_type(memory, record));
}

float visual_scale_150_or_60(LinearMemory memory,
                             std::uint32_t record) noexcept {
  return visual_scale_150_or_60(visual_type(memory, record));
}

float visual_flag_74(LinearMemory memory, std::uint32_t record) noexcept {
  return visual_flag_74(visual_type(memory, record));
}

float visual_scale_15_or_25(LinearMemory memory,
                            std::uint32_t record) noexcept {
  return visual_scale_15_or_25(visual_type(memory, record));
}

float visual_scale_10_or_20(LinearMemory memory,
                            std::uint32_t record) noexcept {
  return visual_scale_10_or_20(visual_type(memory, record));
}

}  // namespace florr::client::core
