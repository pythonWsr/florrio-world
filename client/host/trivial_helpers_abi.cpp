#include "host/trivial_helpers_abi.hpp"

namespace florr::client::core {

void store_fixed_word(LinearMemory memory, std::uint32_t destination,
                      std::uint32_t) noexcept {
  memory.store<std::uint32_t>(destination, 0, fixed_word_value());
}

std::uint32_t store_two_and_return_three(
    LinearMemory memory, std::uint32_t, std::uint32_t, std::uint32_t first_value,
    std::uint32_t, std::uint32_t first_destination,
    std::uint32_t second_value, std::uint32_t, std::uint32_t second_destination) noexcept {
  const auto result = make_word_pair_result(first_value, second_value);
  memory.store<std::uint32_t>(first_destination, 0, result.first);
  memory.store<std::uint32_t>(second_destination, 0, result.second);
  return result.status;
}

}  // namespace florr::client::core
