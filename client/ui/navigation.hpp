#pragma once

#include <cstdint>

namespace florr::client::ui {

using PageId = std::uint32_t;

inline constexpr PageId home_page = 0;
inline constexpr PageId settings_page = 1;
inline constexpr PageId account_page = 2;
inline constexpr PageId changelog_page = 3;

struct PageSelection {
  PageId current{home_page};
};

void toggle_settings_page(PageSelection& selection) noexcept;
void activate_toolbar_page(PageSelection& selection, PageId page) noexcept;
bool dismiss_page(PageSelection& selection, PageId page) noexcept;

}  // namespace florr::client::ui
