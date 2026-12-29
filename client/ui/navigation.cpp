#include "ui/navigation.hpp"

namespace florr::client::ui {

void toggle_settings_page(PageSelection& selection) noexcept {
  selection.current =
      selection.current == home_page ? settings_page : home_page;
}

void activate_toolbar_page(PageSelection& selection, PageId page) noexcept {
  if (page != home_page) {
    selection.current = selection.current == page ? home_page : page;
  }
}

bool dismiss_page(PageSelection& selection, PageId page) noexcept {
  if (selection.current != page) return false;
  selection.current = home_page;
  return true;
}

}  // namespace florr::client::ui
