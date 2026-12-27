#include "core/string_registry.hpp"

#include "core/byte_memory.hpp"

#include <bit>
#include <cstdint>

namespace florr::client::core {
namespace {

constexpr std::uint32_t kRegistryInitFlag = 4655564;
constexpr std::uint32_t kRegistryControlsGlobal = 4655520;
constexpr std::uint32_t kRegistrySlotsGlobal = 4655516;
constexpr std::uint32_t kRegistryMaskGlobal = 4655528;
constexpr std::uint32_t kBadTranslationFormat = 376503;

constexpr std::uint32_t kMurmurMultiplier = 1540483477u;
constexpr std::uint64_t kFingerprintMultiplier = 0x0101010101010101ull;
constexpr std::uint64_t kHighBitMask = 0x8080808080808080ull;

struct LookupResult {
  std::uint32_t value{};
  bool found{};
};

constexpr std::uint32_t mix_word(std::uint32_t word) noexcept {
  word *= kMurmurMultiplier;
  word ^= word >> 24;
  word *= kMurmurMultiplier;
  return word;
}

// f386's unrolled body is equivalent to MurmurHash2's little-endian word
// recurrence with the view length as its initial state.
std::uint32_t hash_string(LinearMemory memory, PackedStringView view) noexcept {
  auto cursor = view.address;
  auto remaining = view.length;
  auto hash = view.length;

  while (remaining >= 4) {
    const auto word = memory.load<std::uint32_t>(cursor);
    hash = mix_word(word) ^ (hash * kMurmurMultiplier);
    cursor += 4;
    remaining -= 4;
  }

  switch (remaining) {
    case 3:
      hash ^= static_cast<std::uint32_t>(memory.load<std::uint8_t>(cursor, 2))
              << 16;
      [[fallthrough]];
    case 2:
      hash ^= static_cast<std::uint32_t>(memory.load<std::uint8_t>(cursor, 1))
              << 8;
      [[fallthrough]];
    case 1:
      hash ^= memory.load<std::uint8_t>(cursor);
      hash *= kMurmurMultiplier;
      break;
    default:
      break;
  }

  hash ^= hash >> 13;
  hash *= kMurmurMultiplier;
  hash ^= hash >> 15;
  return hash;
}

std::uint64_t mixed_hash64(std::uint32_t hash) noexcept {
  const auto product =
      static_cast<std::uint64_t>(hash) * 3432918353ull;
  return product ^ (product >> 32);
}

std::uint64_t matching_control_bytes(std::uint64_t controls,
                                     std::uint64_t fingerprint) noexcept {
  const auto difference = controls ^ fingerprint;
  return ~difference & (difference - kFingerprintMultiplier) &
         kHighBitMask;
}

bool has_empty_control_byte(std::uint64_t controls) noexcept {
  // This is the WAT expression
  // controls & ((~controls) << 6) & 0x8080808080808080.
  return (controls & ((~controls) << 6) & kHighBitMask) != 0;
}

LookupResult probe_registry(LinearMemory memory,
                            PackedStringView view) noexcept {
  const auto hash = mixed_hash64(hash_string(memory, view));
  const auto fingerprint =
      (hash & 127ull) * kFingerprintMultiplier;
  const auto initial_group =
      static_cast<std::uint32_t>(hash) >> 7;

  const auto controls = memory.load<std::uint32_t>(kRegistryControlsGlobal);
  const auto slots = memory.load<std::uint32_t>(kRegistrySlotsGlobal);
  const auto mask = memory.load<std::uint32_t>(kRegistryMaskGlobal);

  std::uint32_t displacement = 0;
  std::uint32_t group = initial_group;
  for (;;) {
    const auto masked_group = group & mask;
    const auto control =
        memory.load<std::uint64_t>(controls + masked_group);
    auto candidates = matching_control_bytes(control, fingerprint);
    while (candidates != 0) {
      const auto byte =
          static_cast<std::uint32_t>(std::countr_zero(candidates)) >> 3;
      const auto slot = (masked_group + byte) & mask;
      const auto slot_address = slots + slot * 12u;
      const auto packed_slot = memory.load<std::uint64_t>(slot_address);

      bool matches = false;
      if (view.length == 0) {
        // A zero-length packed key is the table's empty-slot sentinel in the
        // original branch and is never a valid localization entry.
        matches = packed_slot < (1ull << 32);
      } else if (static_cast<std::uint32_t>(packed_slot >> 32) ==
                 view.length) {
        matches = compare_bytes(
                      memory, static_cast<std::uint32_t>(packed_slot),
                      view.address, view.length) == 0;
      }

      if (matches) {
        // The final slot at index == mask is a reserved sentinel. f386
        // deliberately treats a match there as a miss.
        if (slot != mask) {
          return LookupResult{memory.load<std::uint32_t>(slot_address, 8),
                              true};
        }
        return {};
      }
      candidates &= candidates - 1;
    }

    if (has_empty_control_byte(control)) return {};

    displacement += 8;
    group = masked_group + displacement;
  }
}

}  // namespace

void lookup_string_value(LinearMemory memory, std::uint32_t result,
                         std::uint64_t packed_key,
                         const StringRegistryHooks& hooks) noexcept {
  if (memory.load<std::uint8_t>(kRegistryInitFlag) == 0) {
    if (hooks.initialize != nullptr) {
      hooks.initialize(hooks.context, memory);
    }
    memory.store<std::uint8_t>(kRegistryInitFlag, 0, 1);
  }

  const auto lookup =
      probe_registry(memory, unpack_string_view(packed_key));
  if (!lookup.found) {
    memory.store<std::uint8_t>(result, 0, 0);
    memory.store<std::uint8_t>(result, 4, 0);
    return;
  }

  memory.store<std::uint32_t>(result, 0, lookup.value);
  memory.store<std::uint8_t>(result, 4, 1);
}

std::uint32_t lookup_translation(LinearMemory memory,
                                 std::uint64_t packed_key,
                                 const StringRegistryHooks& hooks) noexcept {
  const auto view = unpack_string_view(packed_key);
  if (memory.load<std::uint8_t>(kRegistryInitFlag) == 0) {
    if (hooks.initialize != nullptr) {
      hooks.initialize(hooks.context, memory);
    }
    memory.store<std::uint8_t>(kRegistryInitFlag, 0, 1);
  }

  const auto lookup = probe_registry(memory, view);
  if (lookup.found) return lookup.value;

  if (hooks.report_missing != nullptr) {
    hooks.report_missing(hooks.context, memory, kBadTranslationFormat,
                         packed_key);
  }
  return 0;
}

}  // namespace florr::client::core
