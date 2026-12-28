#include "core/storage_helpers.hpp"

#include <utility>

namespace florr::client::core {

InvalidStorageRecord invalid_storage_record() noexcept {
  return {};
}

std::uint32_t return_first_argument(std::uint32_t value) noexcept {
  return value;
}

StorageWordAssignment assign_storage_word(std::uint32_t value) noexcept {
  return {value, 0};
}

std::uint32_t activate_storage_record(ActiveStorageRecord& record) noexcept {
  record.active = true;
  return 0;
}

std::uint8_t read_first_byte(std::span<const std::byte> bytes) noexcept {
  if (bytes.empty()) __builtin_trap();
  return std::to_integer<std::uint8_t>(bytes.front());
}

std::uint32_t nested_storage_word(NestedStorageValue record) noexcept {
  return record.value;
}

SixStorageWords cleared_six_storage_words() noexcept {
  return {};
}

ThreeStorageWords cleared_three_storage_words() noexcept {
  return {};
}

StorageByteEdges cleared_storage_edges() noexcept {
  return {};
}

StorageTail copy_storage_tail(StorageTail record) noexcept {
  return record;
}

bool record_tail_is_kind_two(std::optional<std::uint8_t> kind) noexcept {
  return kind.has_value() && *kind == 2;
}

bool reset_storage_flag(std::uint8_t& flag) noexcept {
  if (flag == 0) return false;
  flag = 0;
  return true;
}

void reset_dependent_storage_flags(DependentStorageFlags& flags) noexcept {
  if (reset_storage_flag(flags.primary)) {
    static_cast<void>(reset_storage_flag(flags.secondary));
  }
}

void move_record_with_reset(MovableStorageRecord& destination,
                            MovableStorageRecord& source) noexcept {
  destination.fields = source.fields;
  destination.value = std::exchange(source.value, 0);
}

void copy_effect_record(EffectStorageRecord& destination,
                        const EffectStorageRecord& source) noexcept {
  destination.fields = source.fields;
  destination.active = true;
}

TaggedStorageWord negative_991_storage_word(std::uint32_t value) noexcept {
  return {kStorageNegative991, value};
}

SmallStorageColor small_storage_color() noexcept {
  return {{143, 56, 56}};
}

}  // namespace florr::client::core
