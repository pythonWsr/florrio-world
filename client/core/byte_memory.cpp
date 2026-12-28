#include "core/byte_memory.hpp"

#include <algorithm>
#include <cstring>

namespace florr::client::core {
namespace {

std::string_view c_string(std::string_view value,
                          std::size_t count) noexcept {
  value = value.substr(0, count);
  return value.substr(0, value.find('\0'));
}

std::uint8_t fold_ascii(std::uint8_t byte) noexcept {
  return byte >= static_cast<std::uint8_t>('A') &&
                 byte <= static_cast<std::uint8_t>('Z')
             ? static_cast<std::uint8_t>(byte + ('a' - 'A'))
             : byte;
}

std::int32_t compare_views(std::string_view left, std::string_view right,
                           std::size_t count, bool folded) noexcept {
  left = c_string(left, count);
  right = c_string(right, count);
  const auto limit = std::min(count, std::max(left.size(), right.size()) + 1);
  for (std::size_t index = 0; index < limit; ++index) {
    const auto left_byte =
        index < left.size() ? static_cast<std::uint8_t>(left[index]) : 0;
    const auto right_byte =
        index < right.size() ? static_cast<std::uint8_t>(right[index]) : 0;
    const auto selected_left = folded ? fold_ascii(left_byte) : left_byte;
    const auto selected_right = folded ? fold_ascii(right_byte) : right_byte;
    if (selected_left != selected_right) {
      return static_cast<std::int32_t>(selected_left) -
             static_cast<std::int32_t>(selected_right);
    }
    if (left_byte == 0 || right_byte == 0) return 0;
  }
  return 0;
}

}  // namespace

void copy_bytes(std::span<std::byte> destination,
                 std::span<const std::byte> source) noexcept {
  if (destination.size() < source.size()) __builtin_trap();
  if (!source.empty())
    std::memcpy(destination.data(), source.data(), source.size());
}

void move_bytes(std::span<std::byte> destination,
                 std::span<const std::byte> source) noexcept {
  if (destination.size() < source.size()) __builtin_trap();
  if (!source.empty())
    std::memmove(destination.data(), source.data(), source.size());
}

void fill_bytes(std::span<std::byte> destination, std::byte value) noexcept {
  if (!destination.empty())
    std::memset(destination.data(), std::to_integer<int>(value),
                destination.size());
}

std::int32_t compare_bytes(std::span<const std::byte> left,
                            std::span<const std::byte> right) noexcept {
  const auto common = std::min(left.size(), right.size());
  const auto mismatch = std::mismatch(left.begin(), left.begin() + common,
                                     right.begin());
  if (mismatch.first != left.begin() + common) {
    return std::to_integer<std::int32_t>(*mismatch.first) -
           std::to_integer<std::int32_t>(*mismatch.second);
  }
  return left.size() == right.size() ? 0 : (left.size() < right.size() ? -1 : 1);
}

std::optional<std::size_t> find_byte(std::span<const std::byte> bytes,
                                    std::byte value) noexcept {
  const auto found = std::find(bytes.begin(), bytes.end(), value);
  if (found == bytes.end()) return std::nullopt;
  return static_cast<std::size_t>(found - bytes.begin());
}

std::size_t string_length(std::string_view value) noexcept {
  return c_string(value, value.size()).size();
}

std::int32_t compare_strings(std::string_view left,
                              std::string_view right) noexcept {
  return compare_views(left, right, std::numeric_limits<std::size_t>::max(),
                        false);
}

std::int32_t compare_strings_n(std::string_view left, std::string_view right,
                                std::size_t count) noexcept {
  return compare_views(left, right, count, false);
}

std::int32_t compare_ascii_folded_strings(std::string_view left,
                                           std::string_view right) noexcept {
  return compare_views(left, right, std::numeric_limits<std::size_t>::max(),
                        true);
}

std::int32_t compare_ascii_folded_strings_n(std::string_view left,
                                             std::string_view right,
                                             std::size_t count) noexcept {
  return compare_views(left, right, count, true);
}

Utf8CodePoint decode_utf8_code_point(
    std::span<const std::byte> input) noexcept {
  if (input.empty()) return {};
  const auto first = std::to_integer<std::uint8_t>(input[0]);
  if (first < 0x80) return {first, 1};

  const auto invalid = Utf8CodePoint{
      std::numeric_limits<std::uint32_t>::max(), -3};
  auto continuation = [&](std::size_t index) noexcept {
    return index < input.size() &&
           (std::to_integer<std::uint8_t>(input[index]) & 0xc0u) == 0x80u;
  };
  std::uint32_t code_point{};
  std::int32_t length{};
  if (first >= 0xc2 && first <= 0xdf) {
    if (!continuation(1)) return invalid;
    code_point = (static_cast<std::uint32_t>(first & 0x1f) << 6) |
                 (std::to_integer<std::uint8_t>(input[1]) & 0x3f);
    length = 2;
  } else if (first >= 0xe0 && first <= 0xef) {
    if (!continuation(1) || !continuation(2)) return invalid;
    const auto second = std::to_integer<std::uint8_t>(input[1]);
    if (first == 0xe0 && second < 0xa0) return invalid;
    if (first == 0xed && second > 0x9f) return invalid;
    code_point = (static_cast<std::uint32_t>(first & 0x0f) << 12) |
                 ((second & 0x3f) << 6) |
                 (std::to_integer<std::uint8_t>(input[2]) & 0x3f);
    length = 3;
  } else if (first >= 0xf0 && first <= 0xf4) {
    if (!continuation(1) || !continuation(2) || !continuation(3)) return invalid;
    const auto second = std::to_integer<std::uint8_t>(input[1]);
    if (first == 0xf0 && second < 0x90) return invalid;
    if (first == 0xf4 && second > 0x8f) return invalid;
    code_point = (static_cast<std::uint32_t>(first & 0x07) << 18) |
                 ((second & 0x3f) << 12) |
                 ((std::to_integer<std::uint8_t>(input[2]) & 0x3f) << 6) |
                 (std::to_integer<std::uint8_t>(input[3]) & 0x3f);
    length = 4;
  } else {
    return invalid;
  }

  return {code_point, length};
}

}  // namespace florr::client::core
