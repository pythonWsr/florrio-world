#include "core/trivial_helpers.hpp"

namespace florr::client::core {

std::uint32_t return_zero3(std::uint32_t, std::uint32_t,
                           std::uint32_t) noexcept {
  return 0;
}

std::uint32_t return_zero2(std::uint32_t, std::uint32_t) noexcept {
  return 0;
}

std::uint32_t return_one2(std::uint32_t, std::uint32_t) noexcept {
  return 1;
}

std::uint32_t return_second(std::uint32_t, std::uint32_t second) noexcept {
  return second;
}

[[noreturn]] void unreachable_helper() noexcept {
  __builtin_trap();
}

std::int32_t return_minus_one(std::uint32_t, std::uint32_t) noexcept {
  return -1;
}

}  // namespace florr::client::core
