#include "host/small_string_legacy.hpp"

#include "host/small_string_abi.hpp"

namespace florr::client::core {

[[noreturn]] void abort_string_runtime(
    const SmallStringImports& imports) noexcept {
  if (imports.abort != nullptr) imports.abort(imports.context);
  __builtin_trap();
}

[[noreturn]] void fail_string_length(
    const SmallStringImports& imports) noexcept {
  abort_string_runtime(imports);
}

std::uint32_t allocate_required(std::uint32_t bytes,
                                const SmallStringImports& imports) noexcept {
  if (imports.allocate == nullptr) abort_string_runtime(imports);
  const auto allocation =
      imports.allocate(imports.context, bytes != 0 ? bytes : 1u);
  if (allocation == 0) abort_string_runtime(imports);
  return allocation;
}

std::uint32_t copy_characters(LinearMemory memory, std::uint32_t destination,
                              std::uint32_t source, std::uint32_t count,
                              const MemoryCopyImport& host) noexcept {
  return copy_bytes(memory, destination, source, count, host);
}

std::uint32_t move_characters(LinearMemory memory, std::uint32_t destination,
                              std::uint32_t source, std::uint32_t count,
                              const MemoryCopyImport& host) noexcept {
  return move_bytes(memory, destination, source, count, host);
}

std::uint32_t small_string_data(LinearMemory memory,
                                std::uint32_t string) noexcept {
  return host::SmallStringAbi(memory, string).state().data;
}

std::uint32_t destroy_small_string(LinearMemory memory, std::uint32_t string,
                                   const SmallStringImports& imports) noexcept {
  host::SmallStringAbi(memory, string).release(imports);
  return string;
}

void construct_small_string(LinearMemory memory, std::uint32_t string,
                            std::uint32_t source, std::uint32_t length,
                            const SmallStringImports& imports) noexcept {
  host::SmallStringAbi(memory, string).construct(source, length, imports);
}

std::uint32_t assign_inline_small_string(
    LinearMemory memory, std::uint32_t string, std::uint32_t source,
    std::uint32_t length, const SmallStringImports& imports) noexcept {
  host::SmallStringAbi(memory, string).assign(source, length, imports, false);
  return string;
}

std::uint32_t assign_heap_small_string(
    LinearMemory memory, std::uint32_t string, std::uint32_t source,
    std::uint32_t length, const SmallStringImports& imports) noexcept {
  host::SmallStringAbi(memory, string).assign(source, length, imports, false);
  return string;
}

void set_small_string_size(LinearMemory memory, std::uint32_t string,
                           std::uint32_t data, std::uint32_t length) noexcept {
  host::SmallStringAbi(memory, string).set_size(data, length);
}

void assign_small_string(LinearMemory memory, std::uint32_t string,
                         std::uint32_t source, std::uint32_t length,
                         const SmallStringImports& imports) noexcept {
  host::SmallStringAbi(memory, string).assign(source, length, imports, true);
}

void assign_small_string_c_string(LinearMemory memory, std::uint32_t string,
                                  std::uint32_t source,
                                  const SmallStringImports& imports) noexcept {
  assign_small_string(memory, string, source, string_length(memory, source),
                      imports);
}

std::uint32_t append_small_string(LinearMemory memory, std::uint32_t string,
                                  std::uint32_t source, std::uint32_t length,
                                  const SmallStringImports& imports) noexcept {
  host::SmallStringAbi(memory, string).append(source, length, imports);
  return string;
}

std::uint32_t append_small_string_c_string(
    LinearMemory memory, std::uint32_t string, std::uint32_t source,
    const SmallStringImports& imports) noexcept {
  return append_small_string(memory, string, source, string_length(memory, source),
                             imports);
}

void reserve_small_string(LinearMemory memory, std::uint32_t string,
                           std::uint32_t capacity,
                           const SmallStringImports& imports) noexcept {
  host::SmallStringAbi(memory, string).reserve(capacity, imports);
}

std::int32_t compare_small_string(LinearMemory memory, std::uint32_t string,
                                  std::uint32_t source, std::uint32_t length,
                                  const SmallStringImports& imports) noexcept {
  return host::SmallStringAbi(memory, string).compare(source, length, imports);
}

bool small_string_equals_c_string(LinearMemory memory, std::uint32_t string,
                                  std::uint32_t source,
                                  const SmallStringImports& imports) noexcept {
  const auto string_abi = host::SmallStringAbi(memory, string);
  const auto length = string_length(memory, source);
  return length == string_abi.state().size &&
         string_abi.compare(source, length, imports) == 0;
}

void assign_small_string_byte(LinearMemory memory, std::uint32_t string,
                              std::uint32_t value) noexcept {
  host::SmallStringAbi(memory, string).assign_byte(
      static_cast<std::uint8_t>(value));
}

void push_small_string_byte(LinearMemory memory, std::uint32_t string,
                            std::uint32_t value,
                            const SmallStringImports& imports) noexcept {
  host::SmallStringAbi(memory, string).push_byte(
      static_cast<std::uint8_t>(value), imports);
}

void move_assign_small_string(LinearMemory memory, std::uint32_t destination,
                              std::uint32_t source,
                              const SmallStringImports& imports) noexcept {
  host::SmallStringAbi(memory, destination).move_from(source, imports);
}

void grow_replace_small_string(
    LinearMemory memory, std::uint32_t string, std::uint32_t old_capacity,
    std::uint32_t additional_capacity, std::uint32_t old_size,
    std::uint32_t prefix_size, std::uint32_t removed_size,
    std::uint32_t inserted_size, std::uint32_t inserted_data,
    const SmallStringImports& imports) noexcept {
  host::SmallStringAbi(memory, string).grow_replace(
      old_capacity, additional_capacity, old_size, prefix_size, removed_size,
      inserted_size, inserted_data, imports);
}

void grow_preserve_small_string(
    LinearMemory memory, std::uint32_t string, std::uint32_t old_capacity,
    std::uint32_t additional_capacity, std::uint32_t old_size,
    std::uint32_t prefix_size, const SmallStringImports& imports) noexcept {
  host::SmallStringAbi(memory, string).grow_preserve(
      old_capacity, additional_capacity, old_size, prefix_size, imports);
}

}  // namespace florr::client::core
