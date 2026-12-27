#include "core/small_string.hpp"

#include <cstdint>

namespace florr::client::core {
namespace {

constexpr std::uint32_t long_tag = 0x80000000u;
constexpr std::uint32_t allocation_mask = 0x7fffffffu;

bool uses_heap(LinearMemory memory, std::uint32_t string) noexcept {
  return (memory.load<std::uint8_t>(string, SmallStringLayout::tag) & 128u) != 0;
}

std::uint32_t recommended_allocation(std::uint32_t capacity) noexcept {
  return capacity >= 11 ? (capacity + 16u) & ~15u : 11u;
}

std::uint32_t grown_allocation(std::uint32_t capacity,
                               std::uint32_t additional) noexcept {
  if (capacity > 2147483622u) return 0xffffffefu;
  const auto doubled = capacity << 1;
  const auto needed = capacity + additional;
  return recommended_allocation(needed < doubled ? doubled : needed);
}

}  // namespace

// f413.
[[noreturn]] void abort_string_runtime(const SmallStringImports& imports) noexcept {
  imports.abort(imports.context);
  __builtin_trap();
}

// f630.
[[noreturn]] void fail_string_length(const SmallStringImports& imports) noexcept {
  abort_string_runtime(imports);
}

// f373.
std::uint32_t allocate_required(std::uint32_t bytes,
                                const SmallStringImports& imports) noexcept {
  const auto allocation = imports.allocate(imports.context, bytes != 0 ? bytes : 1u);
  if (allocation == 0) abort_string_runtime(imports);
  return allocation;
}

// f673.
std::uint32_t copy_characters(LinearMemory memory, std::uint32_t destination,
                              std::uint32_t source, std::uint32_t count,
                              const MemoryCopyImport& host) noexcept {
  if (count != 0) copy_bytes(memory, destination, source, count, host);
  return destination;
}

// f1652.
std::uint32_t move_characters(LinearMemory memory, std::uint32_t destination,
                              std::uint32_t source, std::uint32_t count,
                              const MemoryCopyImport& host) noexcept {
  if (count != 0) move_bytes(memory, destination, source, count, host);
  return destination;
}

// f659. The first word is read even when the inline address is selected.
std::uint32_t small_string_data(LinearMemory memory, std::uint32_t string) noexcept {
  const auto heap_data = memory.load<std::uint32_t>(string);
  return uses_heap(memory, string) ? heap_data : string;
}

// f439. Destruction releases ownership without clearing the representation.
std::uint32_t destroy_small_string(LinearMemory memory, std::uint32_t string,
                                   const SmallStringImports& imports) noexcept {
  if (uses_heap(memory, string)) {
    const auto data = memory.load<std::uint32_t>(string);
    imports.release(imports.context, data);
  }
  return string;
}

// f444.
void construct_small_string(LinearMemory memory, std::uint32_t string,
                            std::uint32_t source, std::uint32_t length,
                            const SmallStringImports& imports) noexcept {
  auto destination = string;
  if (length < 11) {
    memory.store<std::uint8_t>(string, 11, static_cast<std::uint8_t>(length));
  } else {
    if (length >= 0xfffffff0u) fail_string_length(imports);
    const auto allocation_size = recommended_allocation(length);
    const auto data = allocate_required(allocation_size, imports);
    memory.store<std::uint32_t>(string, 0, data);
    memory.store<std::uint32_t>(string, 8, allocation_size | long_tag);
    memory.store<std::uint32_t>(string, 4, length);
    destination = data;
  }
  copy_characters(memory, destination, source, length + 1u, imports.copy);
}

// f486. This specialization is entered with an inline representation.
std::uint32_t assign_inline_small_string(LinearMemory memory, std::uint32_t string,
                                         std::uint32_t source, std::uint32_t length,
                                         const SmallStringImports& imports) noexcept {
  if (length <= 10) {
    memory.store<std::uint8_t>(string, 11, static_cast<std::uint8_t>(length));
    const auto data = copy_characters(memory, string, source, length, imports.copy);
    memory.store<std::uint8_t>(data + length, 0, 0);
  } else {
    const auto old_size = memory.load<std::uint8_t>(string, 11);
    grow_replace_small_string(memory, string, 10, length - 10u, old_size,
                              0, old_size, length, source, imports);
  }
  return string;
}

// f499. This specialization is entered with a heap representation.
std::uint32_t assign_heap_small_string(LinearMemory memory, std::uint32_t string,
                                       std::uint32_t source, std::uint32_t length,
                                       const SmallStringImports& imports) noexcept {
  const auto allocation_size = memory.load<std::uint32_t>(string, 8) & allocation_mask;
  if (length < allocation_size) {
    const auto data = memory.load<std::uint32_t>(string);
    memory.store<std::uint32_t>(string, 4, length);
    const auto destination = copy_characters(memory, data, source, length, imports.copy);
    memory.store<std::uint8_t>(destination + length, 0, 0);
  } else {
    const auto old_size = memory.load<std::uint32_t>(string, 4);
    grow_replace_small_string(
        memory, string, allocation_size - 1u, length - allocation_size + 1u,
        old_size, 0, old_size, length, source, imports);
  }
  return string;
}

// f1312. The tag is inspected after any caller's potentially overlapping move.
void set_small_string_size(LinearMemory memory, std::uint32_t string,
                           std::uint32_t data, std::uint32_t length) noexcept {
  if (uses_heap(memory, string)) {
    memory.store<std::uint32_t>(string, 4, length);
  } else {
    memory.store<std::uint8_t>(string, 11, static_cast<std::uint8_t>(length));
  }
  memory.store<std::uint8_t>(data + length, 0, 0);
}

// f415. In-place assignment uses the overlap-safe f1652 path.
void assign_small_string(LinearMemory memory, std::uint32_t string,
                         std::uint32_t source, std::uint32_t length,
                         const SmallStringImports& imports) noexcept {
  const auto capacity = uses_heap(memory, string)
                            ? (memory.load<std::uint32_t>(string, 8) & allocation_mask) - 1u
                            : 10u;
  if (length <= capacity) {
    const auto data = small_string_data(memory, string);
    const auto destination = move_characters(memory, data, source, length, imports.copy);
    set_small_string_size(memory, string, destination, length);
    return;
  }
  const auto heap_size = memory.load<std::uint32_t>(string, 4);
  const auto tag = memory.load<std::uint8_t>(string, 11);
  const auto old_size = (tag & 128u) != 0 ? heap_size : tag;
  grow_replace_small_string(memory, string, capacity, length - capacity,
                            old_size, 0, old_size, length, source, imports);
}

// f580.
void assign_small_string_c_string(LinearMemory memory, std::uint32_t string,
                                  std::uint32_t source,
                                  const SmallStringImports& imports) noexcept {
  const auto length = string_length(memory, source);
  assign_small_string(memory, string, source, length, imports);
}

// f476. An in-place append uses f673, not the overlapping-move specialization.
std::uint32_t append_small_string(LinearMemory memory, std::uint32_t string,
                                  std::uint32_t source, std::uint32_t length,
                                  const SmallStringImports& imports) noexcept {
  const auto capacity = uses_heap(memory, string)
                            ? (memory.load<std::uint32_t>(string, 8) & allocation_mask) - 1u
                            : 10u;
  const auto heap_size = memory.load<std::uint32_t>(string, 4);
  const auto tag = memory.load<std::uint8_t>(string, 11);
  const auto size = (tag & 128u) != 0 ? heap_size : tag;
  if (length <= capacity - size) {
    if (length != 0) {
      const auto data = small_string_data(memory, string);
      copy_characters(memory, data + size, source, length, imports.copy);
      set_small_string_size(memory, string, data, length + size);
    }
  } else {
    grow_replace_small_string(memory, string, capacity, length + size - capacity,
                              size, size, 0, length, source, imports);
  }
  return string;
}

// f477.
std::uint32_t append_small_string_c_string(
    LinearMemory memory, std::uint32_t string, std::uint32_t source,
    const SmallStringImports& imports) noexcept {
  const auto length = string_length(memory, source);
  return append_small_string(memory, string, source, length, imports);
}

// f540. Allocation may change the object, so its copy source is read afterward.
void reserve_small_string(LinearMemory memory, std::uint32_t string,
                           std::uint32_t requested_capacity,
                           const SmallStringImports& imports) noexcept {
  if (requested_capacity >= 0xfffffff0u) fail_string_length(imports);
  const auto capacity = uses_heap(memory, string)
                            ? (memory.load<std::uint32_t>(string, 8) & allocation_mask) - 1u
                            : 10u;
  if (capacity >= requested_capacity) return;

  const auto first_heap_size = memory.load<std::uint32_t>(string, 4);
  const auto first_tag = memory.load<std::uint8_t>(string, 11);
  const auto size = (first_tag & 128u) != 0 ? first_heap_size : first_tag;
  const auto current_capacity =
      uses_heap(memory, string)
          ? (memory.load<std::uint32_t>(string, 8) & allocation_mask) - 1u
          : 10u;
  const auto minimum_capacity = requested_capacity < size ? size : requested_capacity;
  std::uint32_t new_capacity = 10;
  if (minimum_capacity >= 11) {
    const auto allocation = (minimum_capacity + 16u) & ~15u;
    const auto rounded_capacity = allocation - 1u;
    new_capacity = rounded_capacity == 11 ? allocation : rounded_capacity;
  }
  if (current_capacity == new_capacity) return;

  const auto saved_heap_size = memory.load<std::uint32_t>(string, 4);
  const auto saved_tag = memory.load<std::uint8_t>(string, 11);
  const auto saved_size = (saved_tag & 128u) != 0 ? saved_heap_size : saved_tag;
  std::uint32_t destination;
  std::uint32_t source;
  std::uint32_t copy_size;
  bool release_source;
  if (new_capacity == 10) {
    source = memory.load<std::uint32_t>(string);
    release_source = true;
    destination = string;
    copy_size = saved_size;
  } else {
    destination = allocate_required(new_capacity + 1u, imports);
    const auto tag = memory.load<std::uint8_t>(string, 11);
    release_source = (tag & 128u) != 0;
    const auto heap_data = memory.load<std::uint32_t>(string);
    source = release_source ? heap_data : string;
    const auto heap_size = memory.load<std::uint32_t>(string, 4);
    copy_size = release_source ? heap_size : tag;
  }
  destination =
      copy_characters(memory, destination, source, copy_size + 1u, imports.copy);
  if (release_source) imports.release(imports.context, source);
  if (new_capacity != 10) {
    memory.store<std::uint32_t>(string, 8, (new_capacity + 1u) | long_tag);
    memory.store<std::uint32_t>(string, 4, saved_size);
    memory.store<std::uint32_t>(string, 0, destination);
  } else {
    memory.store<std::uint8_t>(string, 11, static_cast<std::uint8_t>(saved_size));
  }
}

// f437. The source length may not be the string's npos sentinel.
std::int32_t compare_small_string(LinearMemory memory, std::uint32_t string,
                                  std::uint32_t source, std::uint32_t length,
                                  const SmallStringImports& imports) noexcept {
  if (length == 0xffffffffu) fail_string_length(imports);
  const auto heap_size = memory.load<std::uint32_t>(string, 4);
  const auto tag = memory.load<std::uint8_t>(string, 11);
  const auto size = (tag & 128u) != 0 ? heap_size : tag;
  const auto data = small_string_data(memory, string);
  const auto common_size = length < size ? length : size;
  const auto result =
      common_size == 0 ? 0 : compare_bytes(memory, data, source, common_size);
  if (result != 0) return result;
  if (length > size) return -1;
  return length < size ? 1 : 0;
}

// f655. Unequal lengths avoid the byte comparison and its npos check.
bool small_string_equals_c_string(LinearMemory memory, std::uint32_t string,
                                   std::uint32_t source,
                                   const SmallStringImports& imports) noexcept {
  const auto length = string_length(memory, source);
  const auto heap_size = memory.load<std::uint32_t>(string, 4);
  const auto tag = memory.load<std::uint8_t>(string, 11);
  const auto size = (tag & 128u) != 0 ? heap_size : tag;
  return length == size && compare_small_string(memory, string, source, length, imports) == 0;
}

// f565.
void assign_small_string_byte(LinearMemory memory, std::uint32_t string,
                              std::uint32_t value) noexcept {
  std::uint32_t data;
  if (uses_heap(memory, string)) {
    data = memory.load<std::uint32_t>(string);
    memory.store<std::uint32_t>(string, 4, 1);
  } else {
    memory.store<std::uint8_t>(string, 11, 1);
    data = string;
  }
  memory.store<std::uint8_t>(data, 0, static_cast<std::uint8_t>(value));
  memory.store<std::uint8_t>(data, 1, 0);
}

// f445.
void push_small_string_byte(LinearMemory memory, std::uint32_t string,
                            std::uint32_t value,
                            const SmallStringImports& imports) noexcept {
  const auto tag = memory.load<std::uint8_t>(string, 11);
  std::uint32_t data;
  std::uint32_t size;
  std::uint32_t capacity;
  if ((tag & 128u) == 0) {
    capacity = 10;
    size = tag;
    if (size != 10) {
      memory.store<std::uint8_t>(string, 11, static_cast<std::uint8_t>(size + 1u));
      const auto end = string + size;
      memory.store<std::uint8_t>(end, 0, static_cast<std::uint8_t>(value));
      memory.store<std::uint8_t>(end, 1, 0);
      return;
    }
  } else {
    size = memory.load<std::uint32_t>(string, 4);
    capacity = (memory.load<std::uint32_t>(string, 8) & allocation_mask) - 1u;
  }
  if (size == capacity) {
    grow_preserve_small_string(memory, string, capacity, 1, capacity, capacity, imports);
    size = capacity;
  }
  data = memory.load<std::uint32_t>(string);
  memory.store<std::uint32_t>(string, 4, size + 1u);
  const auto end = data + size;
  memory.store<std::uint8_t>(end, 0, static_cast<std::uint8_t>(value));
  memory.store<std::uint8_t>(end, 1, 0);
}

// f601. The native routine has no self-assignment guard.
void move_assign_small_string(LinearMemory memory, std::uint32_t destination,
                              std::uint32_t source,
                              const SmallStringImports& imports) noexcept {
  if (uses_heap(memory, destination)) {
    const auto data = memory.load<std::uint32_t>(destination);
    imports.release(imports.context, data);
  }
  const auto first_words = memory.load<std::uint64_t>(source);
  memory.store<std::uint64_t>(destination, 0, first_words);
  const auto final_word = memory.load<std::uint32_t>(source, 8);
  memory.store<std::uint32_t>(destination, 8, final_word);
  memory.store<std::uint8_t>(source, 11, 0);
  memory.store<std::uint8_t>(source, 0, 0);
}

// f1107. Prefix, inserted data and suffix are copied before releasing old storage.
void grow_replace_small_string(
    LinearMemory memory, std::uint32_t string, std::uint32_t old_capacity,
    std::uint32_t additional_capacity, std::uint32_t old_size,
    std::uint32_t prefix_size, std::uint32_t removed_size,
    std::uint32_t inserted_size, std::uint32_t inserted_data,
    const SmallStringImports& imports) noexcept {
  if (additional_capacity > 0xffffffeeu - old_capacity) fail_string_length(imports);
  const auto old_data = small_string_data(memory, string);
  const auto allocation_size = grown_allocation(old_capacity, additional_capacity);
  const auto data = allocate_required(allocation_size, imports);
  if (prefix_size != 0) {
    copy_characters(memory, data, old_data, prefix_size, imports.copy);
  }
  if (inserted_size != 0) {
    copy_characters(memory, data + prefix_size, inserted_data, inserted_size, imports.copy);
  }
  const auto removed_end = prefix_size + removed_size;
  const auto suffix_size = old_size - removed_end;
  if (old_size != removed_end) {
    copy_characters(memory, data + prefix_size + inserted_size,
                    prefix_size + old_data + removed_size, suffix_size, imports.copy);
  }
  if (old_capacity != 10) imports.release(imports.context, old_data);
  memory.store<std::uint32_t>(string, 0, data);
  memory.store<std::uint32_t>(string, 8, allocation_size | long_tag);
  const auto size = prefix_size + inserted_size + suffix_size;
  memory.store<std::uint32_t>(string, 4, size);
  memory.store<std::uint8_t>(size + data, 0, 0);
}

// f1317. This routine changes only the data pointer and tagged allocation size.
void grow_preserve_small_string(
    LinearMemory memory, std::uint32_t string, std::uint32_t old_capacity,
    std::uint32_t additional_capacity, std::uint32_t old_size,
    std::uint32_t prefix_size, const SmallStringImports& imports) noexcept {
  if (additional_capacity > 0xffffffefu - old_capacity) fail_string_length(imports);
  const auto old_data = small_string_data(memory, string);
  const auto allocation_size = grown_allocation(old_capacity, additional_capacity);
  const auto data = allocate_required(allocation_size, imports);
  if (prefix_size != 0) {
    copy_characters(memory, data, old_data, prefix_size, imports.copy);
  }
  if (old_size != prefix_size) {
    copy_characters(memory, data + prefix_size, prefix_size + old_data,
                    old_size - prefix_size, imports.copy);
  }
  if (old_capacity != 10) imports.release(imports.context, old_data);
  memory.store<std::uint32_t>(string, 0, data);
  memory.store<std::uint32_t>(string, 8, allocation_size | long_tag);
}

}  // namespace florr::client::core
