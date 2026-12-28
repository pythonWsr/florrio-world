#pragma once

#include <cstdint>

namespace florr::client::core {

std::uint32_t identity(std::uint32_t value) noexcept;             // f364
std::uint32_t zero(std::uint32_t value) noexcept;                 // f434
std::uint32_t one(std::uint32_t value) noexcept;                  // f461
void noop(std::uint32_t first, std::uint32_t second,
          std::uint32_t third) noexcept;                          // f474

}  // namespace florr::client::core
