#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace florr::client::core {

using SmallStringValue = std::string;

[[nodiscard]] std::int32_t compare_small_string(
    std::string_view value, std::string_view other) noexcept;

}  // namespace florr::client::core
