#pragma once

#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string_view>

namespace florr::client::core {

// These operations use caller-owned views. Copies require enough destination
// storage; the move form permits overlapping views.
void copy_bytes(std::span<std::byte> destination,
                 std::span<const std::byte> source) noexcept;
void move_bytes(std::span<std::byte> destination,
                 std::span<const std::byte> source) noexcept;
void fill_bytes(std::span<std::byte> destination, std::byte value) noexcept;
std::int32_t compare_bytes(std::span<const std::byte> left,
                            std::span<const std::byte> right) noexcept;
std::optional<std::size_t> find_byte(std::span<const std::byte> bytes,
                                    std::byte value) noexcept;

// The visible string ends at its first NUL. Bounded comparisons examine no
// bytes after count, even when a view has no NUL terminator.
std::size_t string_length(std::string_view value) noexcept;
std::int32_t compare_strings(std::string_view left,
                              std::string_view right) noexcept;
std::int32_t compare_strings_n(std::string_view left, std::string_view right,
                                std::size_t count) noexcept;
std::int32_t compare_ascii_folded_strings(std::string_view left,
                                           std::string_view right) noexcept;
std::int32_t compare_ascii_folded_strings_n(std::string_view left,
                                             std::string_view right,
                                             std::size_t count) noexcept;

struct Utf8CodePoint {
  std::uint32_t value{std::numeric_limits<std::uint32_t>::max()};
  std::int32_t consumed{};

  [[nodiscard]] bool ok() const noexcept { return consumed > 0; }
};

// Consumes a single strict UTF-8 scalar. Empty input returns consumed=0 and
// malformed input returns consumed=-3; both retain the UINT32_MAX sentinel.
Utf8CodePoint decode_utf8_code_point(
    std::span<const std::byte> input) noexcept;

}  // namespace florr::client::core
