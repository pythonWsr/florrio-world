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
  __builtin_unreachable();
}

void store_fixed_word(LinearMemory memory, std::uint32_t destination,
                      std::uint32_t) noexcept {
  memory.store<std::uint32_t>(destination, 0, 0x04000302u);
}

std::int32_t return_minus_one(std::uint32_t, std::uint32_t) noexcept {
  return -1;
}

std::uint32_t store_two_and_return_three(
    LinearMemory memory, std::uint32_t, std::uint32_t, std::uint32_t first_value,
    std::uint32_t, std::uint32_t first_destination,
    std::uint32_t second_value, std::uint32_t, std::uint32_t second_destination) noexcept {
  memory.store<std::uint32_t>(first_destination, 0, first_value);
  memory.store<std::uint32_t>(second_destination, 0, second_value);
  return 3;
}

}  // namespace florr::client::core
