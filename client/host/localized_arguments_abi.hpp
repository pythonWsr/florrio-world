#pragma once

#include "net/localized_arguments.hpp"

#include <cstdint>
#include <span>

namespace florr::client::host {

// Handle zero represents an empty argument list. Other handles stay owned by
// localized_arguments_decode until localized_arguments_release is called.
[[nodiscard]] std::span<const net::TranslationArgument> localized_arguments_view(
    std::uint32_t handle);

}  // namespace florr::client::host
