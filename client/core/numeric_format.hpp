#pragma once

#include "core/ref_counted.hpp"
#include "core/runtime_helpers.hpp"
#include "core/small_string.hpp"

#include <cstdint>

namespace florr::client::core {

struct NumericFormatDataLayout {
  // The frozen data segment contains the byte strings "00" through "99".
  static constexpr std::uint32_t two_digit_table = 4609920;
  static constexpr std::uint32_t two_digit_table_bytes = 200;
  static constexpr std::uint32_t end =
      two_digit_table + two_digit_table_bytes;
};

// Restores data segment 5646, used by f743 and the neighboring decimal writers.
void initialize_numeric_format_data(LinearMemory memory) noexcept;

// f743. Write the four decimal digits of value to destination and return the
// first byte after them. Callers pass a value in [0, 9999].
std::uint32_t write_four_decimal_digits(LinearMemory memory,
                                        std::uint32_t destination,
                                        std::uint32_t value) noexcept;

// f748. Decode ios_base::basefield flags into the numeric radix.
std::uint32_t stream_base(std::uint32_t format_flags) noexcept;

// f1123/f1125. The pair stores the low 32-bit word at address and the high
// word at address + 4. Shift counts are interpreted by Wasm's i32 shift
// rules (the count is masked to five bits).
void shift_word_pair_left(LinearMemory memory, std::uint32_t address,
                          std::uint32_t distance) noexcept;
void shift_word_pair_right(LinearMemory memory, std::uint32_t address,
                           std::uint32_t distance) noexcept;

// f1324/f1121. Parse an unsigned integer with the original optional sign,
// base autodetection, and end-pointer behavior. The result is modulo 2^64
// after applying a leading minus sign.
std::uint64_t parse_unsigned_integer(LinearMemory memory,
                                     std::uint32_t input,
                                     std::uint32_t end_output,
                                     std::uint32_t base) noexcept;

// f1325. Return the first byte in [first, last) that differs from byte, or
// last when the whole range matches.
std::uint32_t scan_byte_range(LinearMemory memory, std::uint32_t first,
                              std::uint32_t last,
                              std::uint32_t byte) noexcept;

// The following helpers retain the ownership and indirect-call boundaries of
// the small string/stream records surrounding f1326-f1328.
struct NumericFormatImports {
  SmallStringImports strings;
  ReleaseImport release;
  IndirectCallImport indirect;
  void* container_context;
  void (*invoke_three)(void* context, std::uint32_t first,
                       std::uint32_t second,
                       std::uint32_t third) noexcept;
};

// f1327. Install the record's concrete vtable, release its small-string
// member, and decrement its shared holder.
std::uint32_t release_numeric_string_holder(
    LinearMemory memory, std::uint32_t object,
    const NumericFormatImports& imports) noexcept;

// f1326. Construct the temporary parser record at object, destroy its
// container member at object - 64, then release object itself.
void dispose_numeric_parser_record(LinearMemory memory, std::uint32_t object,
                                   const NumericFormatImports& imports) noexcept;

// f1328. Destroy the dynamic container at object + 8 and return object.
std::uint32_t release_numeric_record(
    LinearMemory memory, std::uint32_t object,
    const NumericFormatImports& imports) noexcept;

}  // namespace florr::client::core
