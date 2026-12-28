#pragma once

#include <cstdint>
#include <string_view>

namespace florr::client::core {

// Petal and mob ID zero name their explicit "none" registry entries.
// Values outside the corresponding registry return an empty view.
[[nodiscard]] std::string_view petal_key(std::uint32_t id) noexcept;
[[nodiscard]] std::string_view mob_key(std::uint32_t id) noexcept;
[[nodiscard]] std::string_view rarity_key(std::uint32_t id) noexcept;

}  // namespace florr::client::core
