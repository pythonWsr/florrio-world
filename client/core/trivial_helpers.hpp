#pragma once

#include <cstdint>

namespace florr::client::core {

std::uint32_t return_zero3(std::uint32_t ignored0, std::uint32_t ignored1,
                           std::uint32_t ignored2) noexcept;  // f494
std::uint32_t return_zero2(std::uint32_t ignored0,
                           std::uint32_t ignored1) noexcept;  // f537
std::uint32_t return_one2(std::uint32_t ignored0,
                          std::uint32_t ignored1) noexcept;  // f584
std::uint32_t return_second(std::uint32_t ignored0,
                            std::uint32_t second) noexcept;  // f692
[[noreturn]] void unreachable_helper() noexcept;              // f800
[[nodiscard]] constexpr std::uint32_t fixed_word_value() noexcept {
  return 0x04000302u;
}  // f806
std::int32_t return_minus_one(std::uint32_t ignored0,
                              std::uint32_t ignored1) noexcept;  // f1546

struct WordPairResult {
  std::uint32_t first{};
  std::uint32_t second{};
  std::uint32_t status{3};
};

[[nodiscard]] constexpr WordPairResult make_word_pair_result(
    std::uint32_t first, std::uint32_t second) noexcept {
  return {first, second, 3};
}  // f1657

}  // namespace florr::client::core
