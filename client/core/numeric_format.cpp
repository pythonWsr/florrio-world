#include "core/numeric_format.hpp"

#include <array>
#include <limits>

namespace florr::client::core {
namespace {

constexpr std::uint32_t kIosBasefield = 74u;  // dec | oct | hex.
constexpr std::uint32_t kStringRecordVtable = 4597800u;
constexpr std::uint32_t kTaggedHolderVtable = 4597736u;
constexpr std::uint32_t kParserRecordVtable = 4598328u;
constexpr std::uint32_t kParserRecordStringVtable = 4598288u;
constexpr std::uint32_t kParserRecordOwnerVtable = 4598308u;
constexpr std::uint32_t kContainerVtable = 4598468u;
constexpr std::uint32_t kParserRecordStringOffset = 12u;
constexpr std::uint32_t kContainerStringArrayOffset = 32u;
constexpr std::uint32_t kContainerPointerArrayOffset = 36u;
constexpr std::uint32_t kContainerCountOffset = 40u;
constexpr std::uint32_t kContainerHolderOffset = 28u;
constexpr std::uint32_t kContainerTailPointerOffset = 48u;
constexpr std::uint32_t kContainerFinalPointerOffset = 60u;

std::uint32_t wasm_shl(std::uint32_t value, std::uint32_t distance) noexcept {
  return value << (distance & 31u);
}

std::uint32_t wasm_shr(std::uint32_t value, std::uint32_t distance) noexcept {
  return value >> (distance & 31u);
}

bool ascii_space(std::uint8_t value) noexcept {
  return value == 32u || (value >= 9u && value <= 13u);
}

std::uint32_t digit_value(std::uint8_t value) noexcept {
  if (value >= static_cast<std::uint8_t>('0') &&
      value <= static_cast<std::uint8_t>('9'))
    return value - static_cast<std::uint8_t>('0');
  if (value >= static_cast<std::uint8_t>('a') &&
      value <= static_cast<std::uint8_t>('z'))
    return value - static_cast<std::uint8_t>('a') + 10u;
  if (value >= static_cast<std::uint8_t>('A') &&
      value <= static_cast<std::uint8_t>('Z'))
    return value - static_cast<std::uint8_t>('A') + 10u;
  return std::numeric_limits<std::uint32_t>::max();
}

void release_allocation_if_present(LinearMemory memory, std::uint32_t address,
                                   const NumericFormatImports& imports) noexcept {
  if (imports.release.release != nullptr && address != 0)
    imports.release.release(imports.release.context, address);
}

// f1329, called by f685 from f1328 and f1119. The callback receives the three
// arguments that the Wasm call_indirect(type 3) sees: zero, the pointer-array
// entry, and the string-array entry.
std::uint32_t destroy_numeric_container(
    LinearMemory memory, std::uint32_t object,
    const NumericFormatImports& imports) noexcept {
  memory.store<std::uint32_t>(object, 0, kContainerVtable);

  auto count = memory.load<std::uint32_t>(object, kContainerCountOffset);
  while (count != 0) {
    --count;
    const auto offset = count << 2;
    const auto pointer_array =
        memory.load<std::uint32_t>(object, kContainerPointerArrayOffset);
    const auto string_array =
        memory.load<std::uint32_t>(object, kContainerStringArrayOffset);
    if (imports.invoke_three != nullptr) {
      imports.invoke_three(
          imports.container_context, 0,
          memory.load<std::uint32_t>(pointer_array, offset),
          memory.load<std::uint32_t>(string_array, offset));
    }
  }

  const auto holder = memory.load<std::uint32_t>(object, kContainerHolderOffset);
  const auto remaining = memory.load<std::uint32_t>(holder, 4) - 1u;
  memory.store<std::uint32_t>(holder, 4, remaining);
  if (remaining == 0xffffffffu && imports.indirect.invoke != nullptr) {
    const auto vtable = memory.load<std::uint32_t>(holder);
    const auto table_index = memory.load<std::uint32_t>(vtable, 8);
    imports.indirect.invoke(imports.indirect.context, table_index, holder);
  }

  release_allocation_if_present(
      memory, memory.load<std::uint32_t>(object, kContainerStringArrayOffset),
      imports);
  release_allocation_if_present(
      memory, memory.load<std::uint32_t>(object, kContainerPointerArrayOffset),
      imports);
  release_allocation_if_present(
      memory, memory.load<std::uint32_t>(object, kContainerTailPointerOffset),
      imports);
  release_allocation_if_present(
      memory, memory.load<std::uint32_t>(object, kContainerFinalPointerOffset),
      imports);
  return object;
}

std::uint32_t construct_numeric_parser_record(
    LinearMemory memory, std::uint32_t object,
    const NumericFormatImports& imports) noexcept {
  memory.store<std::uint32_t>(object, 64, kParserRecordVtable);
  memory.store<std::uint32_t>(object, 0, kParserRecordStringVtable);
  memory.store<std::uint32_t>(object, 8, kParserRecordOwnerVtable);
  release_numeric_string_holder(memory, object + kParserRecordStringOffset,
                                imports);
  destroy_numeric_container(memory, object - 64u, imports);
  return object;
}

}  // namespace

void initialize_numeric_format_data(LinearMemory memory) noexcept {
  for (std::uint32_t value = 0; value < 100u; ++value) {
    memory.store<std::uint8_t>(
        NumericFormatDataLayout::two_digit_table, value * 2u,
        static_cast<std::uint8_t>('0' + value / 10u));
    memory.store<std::uint8_t>(
        NumericFormatDataLayout::two_digit_table, value * 2u + 1u,
        static_cast<std::uint8_t>('0' + value % 10u));
  }
}

// f743.
std::uint32_t write_four_decimal_digits(LinearMemory memory,
                                        std::uint32_t destination,
                                        std::uint32_t value) noexcept {
  const auto hundreds = value / 100u;
  const auto remainder = value - hundreds * 100u;
  memory.store<std::uint16_t>(
      destination, 0,
      memory.load<std::uint16_t>(NumericFormatDataLayout::two_digit_table,
                                 hundreds << 1));
  memory.store<std::uint16_t>(
      destination, 2,
      memory.load<std::uint16_t>(NumericFormatDataLayout::two_digit_table,
                                 remainder << 1));
  return destination + 4u;
}

// f748.
std::uint32_t stream_base(std::uint32_t format_flags) noexcept {
  const auto base_flags = format_flags & kIosBasefield;
  if (base_flags == 0) return 0;
  if (base_flags == 64u) return 8;
  if (base_flags == 8u) return 16;
  return 10;
}

// f1123.
void shift_word_pair_left(LinearMemory memory, std::uint32_t address,
                          std::uint32_t distance) noexcept {
  const auto low = memory.load<std::uint32_t>(address);
  const auto high = memory.load<std::uint32_t>(address, 4);
  if (distance <= 31u) {
    memory.store<std::uint32_t>(address, 0, wasm_shl(low, distance));
    memory.store<std::uint32_t>(
        address, 4,
        wasm_shl(high, distance) | wasm_shr(low, 32u - distance));
    return;
  }
  const auto reduced = distance - 32u;
  memory.store<std::uint32_t>(address, 0, 0);
  memory.store<std::uint32_t>(address, 4, wasm_shl(low, reduced));
}

// f1125.
void shift_word_pair_right(LinearMemory memory, std::uint32_t address,
                           std::uint32_t distance) noexcept {
  const auto low = memory.load<std::uint32_t>(address);
  const auto high = memory.load<std::uint32_t>(address, 4);
  if (distance <= 31u) {
    memory.store<std::uint32_t>(address, 4, wasm_shr(high, distance));
    memory.store<std::uint32_t>(
        address, 0,
        wasm_shl(high, 32u - distance) | wasm_shr(low, distance));
    return;
  }
  const auto reduced = distance - 32u;
  memory.store<std::uint32_t>(address, 4, 0);
  memory.store<std::uint32_t>(address, 0, wasm_shr(high, reduced));
}

// f1324/f1121 with the UINT64_MAX limit passed by f1324.
std::uint64_t parse_unsigned_integer(LinearMemory memory,
                                     std::uint32_t input,
                                     std::uint32_t end_output,
                                     std::uint32_t base) noexcept {
  const auto original = input;
  auto cursor = input;
  while (ascii_space(memory.load<std::uint8_t>(cursor))) ++cursor;

  bool negative = false;
  const auto sign = memory.load<std::uint8_t>(cursor);
  if (sign == static_cast<std::uint8_t>('+') ||
      sign == static_cast<std::uint8_t>('-')) {
    negative = sign == static_cast<std::uint8_t>('-');
    ++cursor;
  }

  bool recognized = false;
  auto radix = base;
  if ((base | 16u) == 16u &&
      memory.load<std::uint8_t>(cursor) == static_cast<std::uint8_t>('0')) {
    recognized = true;
    const auto next = memory.load<std::uint8_t>(cursor, 1);
    if (next == static_cast<std::uint8_t>('x') ||
        next == static_cast<std::uint8_t>('X')) {
      cursor += 2u;
      radix = 16u;
    } else {
      ++cursor;
      if (radix == 0) radix = 8u;
    }
  }
  if (radix == 0) radix = 10u;

  std::uint64_t value = 0;
  bool overflow = false;
  while (true) {
    const auto digit = digit_value(memory.load<std::uint8_t>(cursor));
    if (digit == std::numeric_limits<std::uint32_t>::max() ||
        digit >= radix)
      break;
    recognized = true;
    if (!overflow) {
      const auto unsigned_radix = static_cast<std::uint64_t>(radix);
      const auto unsigned_digit = static_cast<std::uint64_t>(digit);
      if (value > (std::numeric_limits<std::uint64_t>::max() -
                   unsigned_digit) /
                      unsigned_radix) {
        overflow = true;
      } else {
        value = value * unsigned_radix + unsigned_digit;
      }
    }
    ++cursor;
  }

  if (end_output != 0) {
    memory.store<std::uint32_t>(end_output, 0, recognized ? cursor : original);
  }
  if (overflow) return std::numeric_limits<std::uint64_t>::max();
  return negative ? 0u - value : value;
}

// f1325.
std::uint32_t scan_byte_range(LinearMemory memory, std::uint32_t first,
                              std::uint32_t last,
                              std::uint32_t byte) noexcept {
  const auto expected = static_cast<std::uint8_t>(byte & 255u);
  while (first != last && memory.load<std::uint8_t>(first) == expected)
    ++first;
  return first;
}

// f1327.
std::uint32_t release_numeric_string_holder(
    LinearMemory memory, std::uint32_t object,
    const NumericFormatImports& imports) noexcept {
  memory.store<std::uint32_t>(object, 0, kStringRecordVtable);
  destroy_small_string(memory, object + 32u, imports.strings);
  if (imports.indirect.invoke != nullptr) {
    release_tagged_holder(memory, object, imports.indirect);
  } else {
    // Preserve the Wasm-visible holder decrement even when a host resolver is
    // not installed for this static recovery helper.
    const auto holder = memory.load<std::uint32_t>(object, 4);
    const auto remaining = memory.load<std::uint32_t>(holder, 4) - 1u;
    memory.store<std::uint32_t>(holder, 4, remaining);
  }
  return object;
}

// f1326.
void dispose_numeric_parser_record(LinearMemory memory, std::uint32_t object,
                                   const NumericFormatImports& imports) noexcept {
  construct_numeric_parser_record(memory, object, imports);
  release_allocation_if_present(memory, object, imports);
}

// f1328.
std::uint32_t release_numeric_record(
    LinearMemory memory, std::uint32_t object,
    const NumericFormatImports& imports) noexcept {
  destroy_numeric_container(memory, object + 8u, imports);
  return object;
}

}  // namespace florr::client::core
