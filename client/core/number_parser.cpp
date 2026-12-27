#include "core/number_parser.hpp"

#include <bit>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <limits>
#include <string_view>

namespace florr::client::core {
namespace {

constexpr std::uint64_t kSignMask = 0x8000000000000000ull;
constexpr std::uint64_t kBinary128MinNormal = 0x3c01000000000000ull;
constexpr std::uint64_t kBinary128MaxNormal = 0x43ff000000000000ull;
constexpr std::uint64_t kBinary128Infinity = 0x7fff000000000000ull;

constexpr std::uint64_t kBinary64Infinity = 0x7ff0000000000000ull;
constexpr std::uint64_t kBinary64QuietNan = 0x7ff8000000000000ull;
// f1533 uses the original 51-bit payload mask for this NaN path.
constexpr std::uint64_t kNaNPayloadMask = 0x0007ffffffffffffull;

// f613: left-shift a 128-bit pair (low, high), storing the low word first.
void shift_left_128(std::uint64_t& low, std::uint64_t& high,
                    unsigned distance) noexcept {
  if (distance == 0) return;
  const auto original_low = low;
  const auto original_high = high;
  if (distance >= 64) {
    low = 0;
    high = original_low << (distance - 64);
    return;
  }
  low = original_low << distance;
  high = (original_high << distance) | (original_low >> (64 - distance));
}

// f907: right-shift a 128-bit pair (low, high), storing the low word first.
void shift_right_128(std::uint64_t& low, std::uint64_t& high,
                     unsigned distance) noexcept {
  if (distance == 0) return;
  if (distance >= 64) {
    low = distance == 64 ? high : high >> (distance - 64);
    high = 0;
    return;
  }
  const auto original_low = low;
  const auto original_high = high;
  low = (original_low >> distance) | (original_high << (64 - distance));
  high = original_high >> distance;
}

bool ascii_space(char byte) noexcept {
  return byte == ' ' || (byte >= '\t' && byte <= '\r');
}

bool ascii_equal_folded(char left, char right) noexcept {
  if (left >= 'A' && left <= 'Z') left = static_cast<char>(left + ('a' - 'A'));
  if (right >= 'A' && right <= 'Z') right = static_cast<char>(right + ('a' - 'A'));
  return left == right;
}

bool matches_literal(std::string_view input, std::size_t offset,
                     std::string_view literal) noexcept {
  if (literal.size() > input.size() - offset) return false;
  for (std::size_t index = 0; index < literal.size(); ++index) {
    if (!ascii_equal_folded(input[offset + index], literal[index])) return false;
  }
  return true;
}

// The parser is fed by a NUL-terminated client string in normal use, but the
// native recovery API has a bounded linear-memory view. Keep one common path
// for both and let from_chars stop at the first non-number byte.
double parse_bounded(std::string_view input, std::size_t& consumed) noexcept {
  std::size_t first = 0;
  while (first < input.size() && ascii_space(input[first])) ++first;
  if (first == input.size()) {
    consumed = 0;
    return 0.0;
  }

  bool negative = false;
  std::size_t cursor = first;
  if (input[cursor] == '+' || input[cursor] == '-') {
    negative = input[cursor] == '-';
    ++cursor;
  }

  // f1747 accepts the C-family spellings used by the original parser.
  if (matches_literal(input, cursor, "infinity")) {
    consumed = cursor + 8;
    return negative ? -std::numeric_limits<double>::infinity()
                    : std::numeric_limits<double>::infinity();
  }
  if (matches_literal(input, cursor, "inf")) {
    consumed = cursor + 3;
    return negative ? -std::numeric_limits<double>::infinity()
                    : std::numeric_limits<double>::infinity();
  }
  if (matches_literal(input, cursor, "nan")) {
    consumed = cursor + 3;
    const auto nan = std::numeric_limits<double>::quiet_NaN();
    return negative ? -nan : nan;
  }

  std::chars_format format = std::chars_format::general;
  if (cursor + 2 <= input.size() && input[cursor] == '0' &&
      (input[cursor + 1] == 'x' || input[cursor + 1] == 'X')) {
    format = std::chars_format::hex;
    cursor += 2;
  }

  double value{};
  const auto* begin = input.data() + cursor;
  const auto* end = input.data() + input.size();
  const auto parsed = std::from_chars(begin, end, value, format);
  if (parsed.ptr == begin) {
    consumed = 0;
    return 0.0;
  }
  consumed = static_cast<std::size_t>(parsed.ptr - input.data());
  if (format == std::chars_format::hex) {
    // from_chars consumes the mantissa after 0x; include the prefix in the
    // externally visible cursor and restore the sign handled above.
    if (negative) value = -value;
  } else if (negative) {
    value = -value;
  }
  return value;
}

}  // namespace

double round_extended_to_double(std::uint64_t low, std::uint64_t high) noexcept {
  // This is f1533 written with explicit unsigned arithmetic. The two
  // subtraction comparisons below intentionally wrap modulo 2^64, exactly as
  // the WAT i64.lt_u sequence does.
  const auto exponent = high & 0x7fffffffffffffffull;
  std::uint64_t result = 0;

  if (exponent - kBinary128MinNormal < exponent - kBinary128MaxNormal) {
    const auto packed = (high << 4) | (low >> 60);
    const auto fraction = low & 0x0fffffffffffffffull;
    if (fraction >= 0x0800000000000001ull) {
      result = packed + 0x4000000000000001ull;
    } else {
      result = packed - 0xc000000000000000ull;
      if (fraction == 0x0800000000000000ull) {
        result += packed & 1;
      }
    }
  } else {
    // WAT evaluates select(low == 0, exponent < inf, exponent == inf)
    // followed by eqz. WebAssembly selects its first value when the condition
    // is non-zero, hence the conditional expression below.
    const bool finite_zero_or_special =
        exponent == kBinary128Infinity ? (low == 0)
                                       : (exponent < kBinary128Infinity);
    if (!finite_zero_or_special) {
      result = ((high << 4) | (low >> 60)) & kNaNPayloadMask;
      result |= kBinary64QuietNan;
    } else {
      result = kBinary64Infinity;
      if (exponent <= 0x43feffffffffffffull) {
        result = 0;
        const auto exponent_word = static_cast<std::uint32_t>(exponent >> 48);
        if (exponent_word >= 15249u) {
          auto shifted_low = low;
          auto shifted_high =
              (high & 0x0000ffffffffffffull) | 0x0001000000000000ull;
          shift_left_128(shifted_low, shifted_high, exponent_word - 15233u);

          auto rounded_low = low;
          auto rounded_high =
              (high & 0x0000ffffffffffffull) | 0x0001000000000000ull;
          shift_right_128(rounded_low, rounded_high, 15361u - exponent_word);

          auto round_bits = (rounded_high << 4) | (rounded_low >> 60);
          const auto sticky = static_cast<std::uint64_t>(
              (shifted_low | shifted_high) != 0);
          const auto retained = (rounded_low & 0x0fffffffffffffffull) | sticky;
          if (retained >= 0x0800000000000001ull) {
            result = round_bits + 1;
          } else if (retained == 0x0800000000000000ull) {
            result = round_bits + (round_bits & 1);
          } else {
            result = round_bits;
          }
        }
      }
    }
  }

  result |= high & kSignMask;
  return std::bit_cast<double>(result);
}

double parse_number(LinearMemory memory, std::uint32_t address,
                    std::uint32_t end_output) noexcept {
  const auto available = memory.size() - static_cast<std::size_t>(address);
  const auto bytes = memory.region(address, available);
  const auto input = std::string_view(reinterpret_cast<const char*>(bytes.data()),
                                      bytes.size());
  std::size_t consumed = 0;
  const auto value = parse_bounded(input, consumed);
  if (end_output != 0) {
    memory.store<std::uint32_t>(
        end_output, 0,
        address + static_cast<std::uint32_t>(consumed));
  }
  return value;
}

double parse_number_at(LinearMemory memory, std::uint32_t address) noexcept {
  return parse_number(memory, address, 0);
}

}  // namespace florr::client::core
