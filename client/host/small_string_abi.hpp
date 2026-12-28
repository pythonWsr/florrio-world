#pragma once

#include "host/small_string_legacy.hpp"

#include <cstdint>
#include <string_view>

namespace florr::client::host {

struct SmallStringLayout {
  // This is the sole representation decoder for the legacy 12-byte value.
  static constexpr std::uint32_t bytes = 12;
  static constexpr std::uint32_t heap_data = 0;
  static constexpr std::uint32_t heap_size = 4;
  static constexpr std::uint32_t heap_allocation = 8;
  static constexpr std::uint32_t tag = 11;
  static constexpr std::uint32_t long_tag = 0x80000000u;
  static constexpr std::uint32_t allocation_mask = 0x7fffffffu;
};

// Only compatibility marshalling retains the frozen libc++ capacity policy.
// Native string values use the Emscripten standard library's own allocation.
struct SmallStringCapacity {
  static constexpr std::uint32_t inline_capacity = 10;
  static constexpr std::uint32_t maximum_size = 0xffffffefu;

  [[nodiscard]] static std::uint32_t allocation_for(
      std::uint32_t capacity) noexcept;
  [[nodiscard]] static std::uint32_t grown_allocation(
      std::uint32_t capacity, std::uint32_t additional) noexcept;
};

struct SmallStringState {
  std::uint32_t data{};
  std::uint32_t size{};
  std::uint32_t capacity{};
  bool heap{};
};

class SmallStringAbi {
 public:
  SmallStringAbi(core::LinearMemory memory, std::uint32_t address) noexcept
      : memory_(memory), address_(address) {}

  [[nodiscard]] SmallStringState state() const noexcept;
  [[nodiscard]] core::SmallStringValue value() const;
  void release(const core::SmallStringImports& imports) const noexcept;
  void construct(std::uint32_t source, std::uint32_t length,
                 const core::SmallStringImports& imports) const noexcept;
  void assign(std::uint32_t source, std::uint32_t length,
              const core::SmallStringImports& imports,
              bool overlap_safe) const noexcept;
  void set_size(std::uint32_t data, std::uint32_t length) const noexcept;
  void append(std::uint32_t source, std::uint32_t length,
              const core::SmallStringImports& imports) const noexcept;
  void reserve(std::uint32_t capacity,
               const core::SmallStringImports& imports) const noexcept;
  [[nodiscard]] std::int32_t compare(
      std::uint32_t source, std::uint32_t length,
      const core::SmallStringImports& imports) const noexcept;
  void assign_byte(std::uint8_t value) const noexcept;
  void push_byte(std::uint8_t value,
                 const core::SmallStringImports& imports) const noexcept;
  void move_from(std::uint32_t source,
                 const core::SmallStringImports& imports) const noexcept;
  void grow_replace(
      std::uint32_t old_capacity, std::uint32_t additional_capacity,
      std::uint32_t old_size, std::uint32_t prefix_size,
      std::uint32_t removed_size, std::uint32_t inserted_size,
      std::uint32_t inserted_data,
      const core::SmallStringImports& imports) const noexcept;
  void grow_preserve(
      std::uint32_t old_capacity, std::uint32_t additional_capacity,
      std::uint32_t old_size, std::uint32_t prefix_size,
      const core::SmallStringImports& imports) const noexcept;

 private:
  [[nodiscard]] bool uses_heap() const noexcept;
  [[nodiscard]] std::string_view view(
      std::uint32_t data, std::uint32_t length) const noexcept;
  void set_heap_storage(std::uint32_t data,
                        std::uint32_t allocation) const noexcept;
  void copy_value(std::uint32_t data,
                  std::string_view value) const noexcept;

  core::LinearMemory memory_;
  std::uint32_t address_{};
};

}  // namespace florr::client::host
