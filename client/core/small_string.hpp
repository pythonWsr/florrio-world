#pragma once

#include "core/byte_memory.hpp"

#include <cstdint>

namespace florr::client::core {

struct SmallStringLayout {
  static constexpr std::uint32_t bytes = 12;
  static constexpr std::uint32_t inline_capacity = 10;
  static constexpr std::uint32_t heap_data = 0;
  static constexpr std::uint32_t heap_size = 4;
  static constexpr std::uint32_t heap_allocation = 8;
  static constexpr std::uint32_t tag = 11;
};

// Allocation, release and abort retain f369, f362 and imported f1 boundaries.
struct SmallStringImports {
  MemoryCopyImport copy;
  void* context;
  std::uint32_t (*allocate)(void* context, std::uint32_t bytes) noexcept;
  void (*release)(void* context, std::uint32_t address) noexcept;
  void (*abort)(void* context) noexcept;
};

[[noreturn]] void abort_string_runtime(const SmallStringImports& imports) noexcept;
[[noreturn]] void fail_string_length(const SmallStringImports& imports) noexcept;
std::uint32_t allocate_required(std::uint32_t bytes,
                                const SmallStringImports& imports) noexcept;
std::uint32_t copy_characters(LinearMemory memory, std::uint32_t destination,
                              std::uint32_t source, std::uint32_t count,
                              const MemoryCopyImport& host) noexcept;
std::uint32_t move_characters(LinearMemory memory, std::uint32_t destination,
                              std::uint32_t source, std::uint32_t count,
                              const MemoryCopyImport& host) noexcept;

std::uint32_t small_string_data(LinearMemory memory, std::uint32_t string) noexcept;
std::uint32_t destroy_small_string(LinearMemory memory, std::uint32_t string,
                                   const SmallStringImports& imports) noexcept;

// The source includes its terminator; construction copies length + 1 bytes.
void construct_small_string(LinearMemory memory, std::uint32_t string,
                            std::uint32_t source, std::uint32_t length,
                            const SmallStringImports& imports) noexcept;
std::uint32_t assign_inline_small_string(LinearMemory memory, std::uint32_t string,
                                         std::uint32_t source, std::uint32_t length,
                                         const SmallStringImports& imports) noexcept;
std::uint32_t assign_heap_small_string(LinearMemory memory, std::uint32_t string,
                                       std::uint32_t source, std::uint32_t length,
                                       const SmallStringImports& imports) noexcept;
void assign_small_string(LinearMemory memory, std::uint32_t string,
                         std::uint32_t source, std::uint32_t length,
                         const SmallStringImports& imports) noexcept;
void assign_small_string_c_string(LinearMemory memory, std::uint32_t string,
                                  std::uint32_t source,
                                  const SmallStringImports& imports) noexcept;
std::uint32_t append_small_string(LinearMemory memory, std::uint32_t string,
                                  std::uint32_t source, std::uint32_t length,
                                  const SmallStringImports& imports) noexcept;
std::uint32_t append_small_string_c_string(
    LinearMemory memory, std::uint32_t string, std::uint32_t source,
    const SmallStringImports& imports) noexcept;
void reserve_small_string(LinearMemory memory, std::uint32_t string,
                           std::uint32_t capacity,
                           const SmallStringImports& imports) noexcept;
std::int32_t compare_small_string(LinearMemory memory, std::uint32_t string,
                                  std::uint32_t source, std::uint32_t length,
                                  const SmallStringImports& imports) noexcept;
bool small_string_equals_c_string(LinearMemory memory, std::uint32_t string,
                                   std::uint32_t source,
                                   const SmallStringImports& imports) noexcept;
void assign_small_string_byte(LinearMemory memory, std::uint32_t string,
                              std::uint32_t value) noexcept;
void push_small_string_byte(LinearMemory memory, std::uint32_t string,
                            std::uint32_t value,
                            const SmallStringImports& imports) noexcept;
void move_assign_small_string(LinearMemory memory, std::uint32_t destination,
                              std::uint32_t source,
                              const SmallStringImports& imports) noexcept;
void set_small_string_size(LinearMemory memory, std::uint32_t string,
                           std::uint32_t data, std::uint32_t length) noexcept;

void grow_replace_small_string(
    LinearMemory memory, std::uint32_t string, std::uint32_t old_capacity,
    std::uint32_t additional_capacity, std::uint32_t old_size,
    std::uint32_t prefix_size, std::uint32_t removed_size,
    std::uint32_t inserted_size, std::uint32_t inserted_data,
    const SmallStringImports& imports) noexcept;

// The caller writes the new size and terminator after this reserve operation.
void grow_preserve_small_string(
    LinearMemory memory, std::uint32_t string, std::uint32_t old_capacity,
    std::uint32_t additional_capacity, std::uint32_t old_size,
    std::uint32_t prefix_size, const SmallStringImports& imports) noexcept;

}  // namespace florr::client::core
