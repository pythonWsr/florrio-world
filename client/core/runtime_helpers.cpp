#include "core/runtime_helpers.hpp"

namespace florr::client::core {

std::uint32_t identity(std::uint32_t value) noexcept {
  return value;
}

std::uint32_t zero(std::uint32_t) noexcept {
  return 0;
}

std::uint32_t one(std::uint32_t) noexcept {
  return 1;
}

void noop(std::uint32_t, std::uint32_t, std::uint32_t) noexcept {}

}  // namespace florr::client::core
