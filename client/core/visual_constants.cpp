#include "core/visual_constants.hpp"

namespace florr::client::core {

float visual_scale_30_or_10(LinearMemory memory,
                            std::uint32_t record) noexcept {
  const auto value = static_cast<std::uint8_t>(
      memory.load<std::uint8_t>(record, 4) - 59u);
  return value < 2 ? 30.0f : 10.0f;
}

float visual_scale_50_or_25(LinearMemory memory,
                            std::uint32_t record) noexcept {
  const auto value = static_cast<std::uint8_t>(
      memory.load<std::uint8_t>(record, 4) - 59u);
  return value < 2 ? 50.0f : 25.0f;
}

float visual_flag_71(LinearMemory memory, std::uint32_t record) noexcept {
  return memory.load<std::uint8_t>(record, 4) == 71 ? 2.0f : 0.0f;
}

float visual_flag_72(LinearMemory memory, std::uint32_t record) noexcept {
  return memory.load<std::uint8_t>(record, 4) == 72 ? 2.0f : 0.0f;
}

std::uint32_t visual_is_72(LinearMemory memory,
                           std::uint32_t record) noexcept {
  return memory.load<std::uint8_t>(record, 4) == 72;
}

float visual_scale_30_or_15(LinearMemory memory,
                            std::uint32_t record) noexcept {
  return memory.load<std::uint8_t>(record, 4) == 72 ? 30.0f : 15.0f;
}

float visual_scale_150_or_60(LinearMemory memory,
                             std::uint32_t record) noexcept {
  return memory.load<std::uint8_t>(record, 4) == 58 ? 150.0f : 60.0f;
}

float visual_flag_74(LinearMemory memory, std::uint32_t record) noexcept {
  return memory.load<std::uint8_t>(record, 4) == 74 ? 2.0f : 0.0f;
}

float visual_scale_15_or_25(LinearMemory memory,
                            std::uint32_t record) noexcept {
  return memory.load<std::uint8_t>(record, 4) == 74 ? 15.0f : 25.0f;
}

float visual_scale_10_or_20(LinearMemory memory,
                            std::uint32_t record) noexcept {
  const auto value = static_cast<std::uint8_t>(
      memory.load<std::uint8_t>(record, 4) - 23u);
  constexpr std::uint32_t mask = 114689u;
  return value <= 16u && ((1u << value) & mask) != 0 ? 20.0f : 10.0f;
}

}  // namespace florr::client::core
