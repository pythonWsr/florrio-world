#pragma once

#include "core/linear_memory.hpp"

#include <cstdint>

namespace florr::client::core {

// f386/f399 pass a string view as one i64: the low word is the linear-memory
// address and the high word is the byte length.
struct PackedStringView {
  std::uint32_t address;
  std::uint32_t length;
};

constexpr std::uint64_t pack_string_view(std::uint32_t address,
                                         std::uint32_t length) noexcept {
  return static_cast<std::uint64_t>(address) |
         (static_cast<std::uint64_t>(length) << 32);
}

constexpr PackedStringView unpack_string_view(
    std::uint64_t packed) noexcept {
  return PackedStringView{static_cast<std::uint32_t>(packed),
                          static_cast<std::uint32_t>(packed >> 32)};
}

// f902 is the lazy initializer called by f386. Its body owns localization
// data construction and is intentionally supplied as a callback until that
// larger routine is recovered.
struct StringRegistryHooks {
  void* context{};
  void (*initialize)(void* context, LinearMemory memory) noexcept{};

  // f381/f976/f1631 format a missing translation key. The original runtime
  // owns that formatter; this callback receives the original format literal
  // address (376503) and the packed key view.
  void (*report_missing)(void* context, LinearMemory memory,
                         std::uint32_t format_address,
                         std::uint64_t packed_key) noexcept{};
};

// f386. Writes the resolved u32 value at result + 0 and a one-byte found flag
// at result + 4. On a miss both fields are zero.
void lookup_string_value(LinearMemory memory, std::uint32_t result,
                         std::uint64_t packed_key,
                         const StringRegistryHooks& hooks = {}) noexcept;

// f399. Returns the resolved value, reports a missing key through f381's
// unresolved runtime boundary, and returns zero on a miss.
std::uint32_t lookup_translation(LinearMemory memory,
                                 std::uint64_t packed_key,
                                 const StringRegistryHooks& hooks = {}) noexcept;

}  // namespace florr::client::core
