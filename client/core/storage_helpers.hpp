#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace florr::client::core {

struct InvalidStorageRecord {
  std::uint64_t value{};
  std::int64_t marker{-1};
};

struct StorageWordAssignment {
  std::uint32_t value{};
  std::uint32_t result{};
};

struct ActiveStorageRecord {
  bool active{};
};

struct NestedStorageValue {
  std::uint32_t value{};
};

struct StorageByteEdges {
  std::uint8_t first{};
  std::uint8_t last{};
};

struct StorageTail {
  std::uint64_t words{};
  std::uint32_t value{};
};

struct DependentStorageFlags {
  std::uint8_t primary{};
  std::uint8_t secondary{};
};

// The copied fields are still opaque. Their extents are known, but neither
// padding nor an external linear-memory layout is part of these records.
struct MovableStorageRecord {
  std::array<std::byte, 13> fields{};
  std::uint32_t value{};
};

struct EffectStorageRecord {
  std::array<std::byte, 30> fields{};
  bool active{};
};

struct TaggedStorageWord {
  std::int32_t tag{};
  std::uint32_t value{};
};

struct SmallStorageColor {
  std::array<std::uint8_t, 3> channels{};
};

using SixStorageWords = std::array<std::uint64_t, 6>;
using ThreeStorageWords = std::array<std::uint64_t, 3>;

inline constexpr std::int32_t kStorageNegativeThousand = -1000;
inline constexpr std::int32_t kStorageNegative991 = -991;
inline constexpr std::int32_t kStorageNegative992 = -992;

[[nodiscard]] InvalidStorageRecord invalid_storage_record() noexcept;
[[nodiscard]] std::uint32_t return_first_argument(std::uint32_t value) noexcept;
[[nodiscard]] StorageWordAssignment assign_storage_word(
    std::uint32_t value) noexcept;
std::uint32_t activate_storage_record(ActiveStorageRecord& record) noexcept;
[[nodiscard]] std::uint8_t read_first_byte(
    std::span<const std::byte> bytes) noexcept;
[[nodiscard]] std::uint32_t nested_storage_word(
    NestedStorageValue record) noexcept;
[[nodiscard]] SixStorageWords cleared_six_storage_words() noexcept;
[[nodiscard]] ThreeStorageWords cleared_three_storage_words() noexcept;
[[nodiscard]] StorageByteEdges cleared_storage_edges() noexcept;
[[nodiscard]] StorageTail copy_storage_tail(StorageTail record) noexcept;
[[nodiscard]] bool record_tail_is_kind_two(
    std::optional<std::uint8_t> kind) noexcept;

// The result states whether a write is needed, preserving the conditional
// reset contract without exposing a storage address.
[[nodiscard]] bool reset_storage_flag(std::uint8_t& flag) noexcept;
void reset_dependent_storage_flags(DependentStorageFlags& flags) noexcept;
void move_record_with_reset(MovableStorageRecord& destination,
                            MovableStorageRecord& source) noexcept;
void copy_effect_record(EffectStorageRecord& destination,
                        const EffectStorageRecord& source) noexcept;
[[nodiscard]] TaggedStorageWord negative_991_storage_word(
    std::uint32_t value) noexcept;
[[nodiscard]] SmallStorageColor small_storage_color() noexcept;

}  // namespace florr::client::core
