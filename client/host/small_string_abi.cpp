#include "host/small_string_abi.hpp"

#include <algorithm>
#include <cstring>
#include <limits>

namespace florr::client::host {
namespace {

void release_storage(std::uint32_t data,
                     const core::SmallStringImports& imports) noexcept {
  if (imports.release != nullptr) imports.release(imports.context, data);
}

}  // namespace

std::uint32_t SmallStringCapacity::allocation_for(
    std::uint32_t capacity) noexcept {
  return capacity <= inline_capacity ? inline_capacity + 1u
                                     : (capacity + 16u) & ~15u;
}

std::uint32_t SmallStringCapacity::grown_allocation(
    std::uint32_t capacity, std::uint32_t additional) noexcept {
  if (capacity > 2147483622u) return maximum_size;
  return allocation_for(std::max(capacity * 2u, capacity + additional));
}

bool SmallStringAbi::uses_heap() const noexcept {
  return (memory_.load<std::uint8_t>(address_, SmallStringLayout::tag) &
          0x80u) != 0;
}

SmallStringState SmallStringAbi::state() const noexcept {
  const auto tag =
      memory_.load<std::uint8_t>(address_, SmallStringLayout::tag);
  if ((tag & 0x80u) == 0) {
    return {address_, tag, SmallStringCapacity::inline_capacity, false};
  }
  const auto allocation = memory_.load<std::uint32_t>(
      address_, SmallStringLayout::heap_allocation);
  return {memory_.load<std::uint32_t>(address_, SmallStringLayout::heap_data),
          memory_.load<std::uint32_t>(address_, SmallStringLayout::heap_size),
          (allocation & SmallStringLayout::allocation_mask) - 1u, true};
}

std::string_view SmallStringAbi::view(std::uint32_t data,
                                      std::uint32_t length) const noexcept {
  const auto bytes = memory_.region(data, length);
  return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
}

core::SmallStringValue SmallStringAbi::value() const {
  const auto current = state();
  return core::SmallStringValue(view(current.data, current.size));
}

void SmallStringAbi::set_heap_storage(std::uint32_t data,
                                      std::uint32_t allocation) const noexcept {
  memory_.store<std::uint32_t>(address_, SmallStringLayout::heap_data, data);
  memory_.store<std::uint32_t>(address_, SmallStringLayout::heap_allocation,
                               allocation | SmallStringLayout::long_tag);
}

void SmallStringAbi::copy_value(std::uint32_t data,
                                std::string_view value) const noexcept {
  if (!value.empty()) {
    std::memcpy(memory_.region(data, value.size()).data(), value.data(),
                value.size());
  }
}

void SmallStringAbi::release(
    const core::SmallStringImports& imports) const noexcept {
  if (uses_heap()) {
    release_storage(memory_.load<std::uint32_t>(
                        address_, SmallStringLayout::heap_data),
                    imports);
  }
}

void SmallStringAbi::construct(
    std::uint32_t source, std::uint32_t length,
    const core::SmallStringImports& imports) const noexcept {
  auto data = address_;
  if (length <= SmallStringCapacity::inline_capacity) {
    memory_.store<std::uint8_t>(address_, SmallStringLayout::tag,
                                static_cast<std::uint8_t>(length));
  } else {
    if (length > SmallStringCapacity::maximum_size)
      core::fail_string_length(imports);
    const auto allocation = SmallStringCapacity::allocation_for(length);
    data = core::allocate_required(allocation, imports);
    set_heap_storage(data, allocation);
    memory_.store<std::uint32_t>(address_, SmallStringLayout::heap_size, length);
  }
  core::copy_characters(memory_, data, source, length + 1u, imports.copy);
}

void SmallStringAbi::assign(
    std::uint32_t source, std::uint32_t length,
    const core::SmallStringImports& imports, bool overlap_safe) const noexcept {
  const auto current = state();
  if (length <= current.capacity) {
    if (overlap_safe) {
      core::move_characters(memory_, current.data, source, length, imports.copy);
    } else {
      core::copy_characters(memory_, current.data, source, length, imports.copy);
    }
    set_size(current.data, length);
    return;
  }
  grow_replace(current.capacity, length - current.capacity, current.size, 0,
               current.size, length, source, imports);
}

void SmallStringAbi::set_size(std::uint32_t data,
                              std::uint32_t length) const noexcept {
  if (uses_heap()) {
    memory_.store<std::uint32_t>(address_, SmallStringLayout::heap_size, length);
  } else {
    memory_.store<std::uint8_t>(address_, SmallStringLayout::tag,
                                static_cast<std::uint8_t>(length));
  }
  memory_.store<std::uint8_t>(data, length, 0);
}

void SmallStringAbi::append(
    std::uint32_t source, std::uint32_t length,
    const core::SmallStringImports& imports) const noexcept {
  const auto current = state();
  if (length <= current.capacity - current.size) {
    if (length != 0) {
      core::copy_characters(memory_, current.data + current.size, source, length,
                            imports.copy);
      set_size(current.data, current.size + length);
    }
    return;
  }
  grow_replace(current.capacity, length + current.size - current.capacity,
               current.size, current.size, 0, length, source, imports);
}

void SmallStringAbi::reserve(
    std::uint32_t capacity,
    const core::SmallStringImports& imports) const noexcept {
  if (capacity > SmallStringCapacity::maximum_size)
    core::fail_string_length(imports);
  const auto before = state();
  if (before.capacity >= capacity) return;
  const auto allocation = SmallStringCapacity::allocation_for(
      std::max(capacity, before.size));
  const auto data = core::allocate_required(allocation, imports);
  const auto current = state();
  core::copy_characters(memory_, data, current.data, current.size + 1u,
                        imports.copy);
  if (current.heap) release_storage(current.data, imports);
  set_heap_storage(data, allocation);
  memory_.store<std::uint32_t>(address_, SmallStringLayout::heap_size,
                               before.size);
}

std::int32_t SmallStringAbi::compare(
    std::uint32_t source, std::uint32_t length,
    const core::SmallStringImports& imports) const noexcept {
  if (length == std::numeric_limits<std::uint32_t>::max())
    core::fail_string_length(imports);
  const auto current = state();
  return core::compare_small_string(view(current.data, current.size),
                                    view(source, length));
}

void SmallStringAbi::assign_byte(std::uint8_t value) const noexcept {
  const auto current = state();
  memory_.store<std::uint8_t>(current.data, 0, value);
  set_size(current.data, 1);
}

void SmallStringAbi::push_byte(
    std::uint8_t value, const core::SmallStringImports& imports) const noexcept {
  const auto current = state();
  if (current.size == current.capacity) {
    grow_preserve(current.capacity, 1, current.size, current.size, imports);
  }
  const auto data = state().data;
  memory_.store<std::uint8_t>(data, current.size, value);
  set_size(data, current.size + 1u);
}

void SmallStringAbi::move_from(
    std::uint32_t source,
    const core::SmallStringImports& imports) const noexcept {
  release(imports);
  const auto first_words = memory_.load<std::uint64_t>(source);
  memory_.store<std::uint64_t>(address_, 0, first_words);
  const auto final_word =
      memory_.load<std::uint32_t>(source, SmallStringLayout::heap_allocation);
  memory_.store<std::uint32_t>(
      address_, SmallStringLayout::heap_allocation, final_word);
  memory_.store<std::uint8_t>(source, SmallStringLayout::tag, 0);
  memory_.store<std::uint8_t>(source, 0, 0);
}

void SmallStringAbi::grow_replace(
    std::uint32_t old_capacity, std::uint32_t additional_capacity,
    std::uint32_t old_size, std::uint32_t prefix_size,
    std::uint32_t removed_size, std::uint32_t inserted_size,
    std::uint32_t inserted_data,
    const core::SmallStringImports& imports) const noexcept {
  if (additional_capacity > 0xffffffeeu - old_capacity)
    core::fail_string_length(imports);
  if (prefix_size > old_size || removed_size > old_size - prefix_size)
    core::fail_string_length(imports);
  const auto old_data = state().data;
  const auto allocation = SmallStringCapacity::grown_allocation(
      old_capacity, additional_capacity);
  const auto data = core::allocate_required(allocation, imports);
  const auto suffix_size = old_size - prefix_size - removed_size;
  core::SmallStringValue result(view(old_data, prefix_size));
  result.append(view(inserted_data, inserted_size));
  result.append(view(old_data + prefix_size + removed_size, suffix_size));
  copy_value(data, result);
  if (old_capacity != SmallStringCapacity::inline_capacity)
    release_storage(old_data, imports);
  set_heap_storage(data, allocation);
  set_size(data, static_cast<std::uint32_t>(result.size()));
}

void SmallStringAbi::grow_preserve(
    std::uint32_t old_capacity, std::uint32_t additional_capacity,
    std::uint32_t old_size, std::uint32_t prefix_size,
    const core::SmallStringImports& imports) const noexcept {
  if (additional_capacity > 0xffffffefu - old_capacity)
    core::fail_string_length(imports);
  const auto old_data = state().data;
  const auto allocation = SmallStringCapacity::grown_allocation(
      old_capacity, additional_capacity);
  const auto data = core::allocate_required(allocation, imports);
  const core::SmallStringValue preserved(view(old_data, old_size));
  copy_value(data, preserved);
  if (old_capacity != SmallStringCapacity::inline_capacity)
    release_storage(old_data, imports);
  set_heap_storage(data, allocation);
  (void)prefix_size;
}

}  // namespace florr::client::host
