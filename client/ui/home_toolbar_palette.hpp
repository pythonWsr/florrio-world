#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace florr::client::ui {

struct HomeToolbarDescriptor;

using HomeToolbarColor = std::array<std::uint8_t, 3>;

std::optional<HomeToolbarColor> home_toolbar_fixed_color(
    std::size_t slot) noexcept;

std::optional<HomeToolbarColor> home_toolbar_color(
    const HomeToolbarDescriptor& descriptor) noexcept;

}  // namespace florr::client::ui
