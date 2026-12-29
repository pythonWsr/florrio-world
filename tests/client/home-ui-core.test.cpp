#include "ui/navigation.hpp"
#include "ui/viewport.hpp"

#include <array>
#include <bit>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <limits>

namespace {

namespace ui = florr::client::ui;

bool same_bits(float left, float right) {
  return std::bit_cast<std::uint32_t>(left) ==
         std::bit_cast<std::uint32_t>(right);
}

void scale_devices_and_quality() {
  assert(ui::render_resolution_scale(0) == 0.5f);
  for (const auto quality : {1, 2, 127, 255}) {
    assert(ui::render_resolution_scale(quality) == 1.0f);
  }
  assert(ui::ui_viewport_scale({1920, 1080}, 1, ui::UiDevice::desktop) == 1);
  assert(ui::ui_viewport_scale({3840, 2160}, 1, ui::UiDevice::desktop) == 2);
  assert(ui::ui_viewport_scale({960, 540}, 1, ui::UiDevice::desktop) == 0.7f);
  assert(ui::ui_viewport_scale({960, 540}, 0.5f, ui::UiDevice::desktop) == 0.5f);
  assert(ui::ui_viewport_scale({480, 270}, 0.5f, ui::UiDevice::desktop) == 0.35f);
  assert(ui::ui_viewport_scale({960, 540}, 100, ui::UiDevice::phone) == 0.75f);
  assert(ui::ui_viewport_scale({960, 540}, 100, ui::UiDevice::tablet) == 0.5f);
  const float portrait = 1.5f * static_cast<float>(844.0 / 1080.0);
  assert(same_bits(
      ui::ui_viewport_scale({390, 844}, 1, ui::UiDevice::phone), portrait));
  const float tablet = static_cast<float>(1366.0 / 1080.0);
  assert(same_bits(
      ui::ui_viewport_scale({1024, 1366}, 1, ui::UiDevice::tablet), tablet));
}

void logical_viewport() {
  const auto desktop =
      ui::make_ui_viewport({1280, 720}, 1, ui::UiDevice::desktop);
  assert(desktop.pixels.width == 1280 && desktop.pixels.height == 720);
  assert(desktop.scale == 0.7f);
  assert(desktop.logical.width == 1829 && desktop.logical.height == 1029);
  const auto phone =
      ui::make_ui_viewport({960, 540}, 1, ui::UiDevice::phone);
  assert(phone.scale == 0.75f);
  assert(phone.logical.width == 1280 && phone.logical.height == 720);
  const auto tablet =
      ui::make_ui_viewport({960, 540}, 1, ui::UiDevice::tablet);
  assert(tablet.scale == 0.5f);
  assert(tablet.logical.width == 1920 && tablet.logical.height == 1080);
  const auto zero = ui::make_ui_viewport({0, 0}, 1, ui::UiDevice::desktop);
  assert(zero.scale == 0.7f);
  assert(zero.logical.width == 0 && zero.logical.height == 0);
  const auto zero_mobile =
      ui::make_ui_viewport({0, 0}, 1, ui::UiDevice::phone);
  assert(zero_mobile.scale == 0);
  assert(zero_mobile.logical.width == INT32_MIN &&
         zero_mobile.logical.height == INT32_MIN);
  const auto overflow = ui::make_ui_viewport(
      {INT32_MAX, 1080}, std::numeric_limits<float>::infinity(),
      ui::UiDevice::desktop);
  assert(std::isinf(overflow.scale));
  assert(overflow.logical.width == 0 && overflow.logical.height == 0);
}

void exceptional_scale_inputs() {
  const float nan = std::numeric_limits<float>::quiet_NaN();
  assert(ui::ui_viewport_scale({960, 540}, nan, ui::UiDevice::desktop) == 0.5f);
  assert(ui::ui_viewport_scale({0, 0}, -1, ui::UiDevice::desktop) == 0);
  assert(ui::ui_viewport_scale({-1920, -1080}, 0, ui::UiDevice::phone) == -1.5f);
  const auto signed_zero =
      ui::ui_viewport_scale({0, 0}, -0.0f, ui::UiDevice::desktop);
  assert(same_bits(signed_zero, 0.0f));
  const auto degenerate =
      ui::make_ui_viewport({0, 0}, 0, ui::UiDevice::tablet);
  assert(degenerate.logical.width == INT32_MIN &&
         degenerate.logical.height == INT32_MIN);
  const auto unrepresentable = ui::make_ui_viewport(
      {INT32_MIN, 0}, 0, ui::UiDevice::phone);
  assert(unrepresentable.logical.width == INT32_MIN &&
         unrepresentable.logical.height == INT32_MIN);
}

void navigation_selection() {
  ui::PageSelection selection;
  assert(selection.current == ui::home_page);
  ui::toggle_settings_page(selection);
  assert(selection.current == ui::settings_page);
  ui::toggle_settings_page(selection);
  assert(selection.current == ui::home_page);
  ui::activate_toolbar_page(selection, 3);
  assert(selection.current == 3);
  ui::activate_toolbar_page(selection, 3);
  assert(selection.current == ui::home_page);
  ui::activate_toolbar_page(selection, 9);
  ui::activate_toolbar_page(selection, 2);
  assert(selection.current == 2);
  ui::activate_toolbar_page(selection, ui::home_page);
  assert(selection.current == 2);
  assert(!ui::dismiss_page(selection, 9));
  assert(selection.current == 2);
  assert(ui::dismiss_page(selection, 2));
  assert(selection.current == ui::home_page);
  ui::activate_toolbar_page(selection, UINT32_MAX);
  assert(selection.current == UINT32_MAX);
  ui::toggle_settings_page(selection);
  assert(selection.current == ui::home_page);
  ui::activate_toolbar_page(selection, 257);
  assert(selection.current == 257);
  assert(!ui::dismiss_page(selection, ui::settings_page));
}

}  // namespace

int main() {
  scale_devices_and_quality();
  logical_viewport();
  exceptional_scale_inputs();
  navigation_selection();
}
