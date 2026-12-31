#include "ui/account_panel.hpp"

#include <cassert>
#include <cmath>
#include <limits>

int main() {
  namespace ui = florr::client::ui;
  const ui::CheckboxConstraints limits{{400, 600}, {800, 900}};
  const auto header =
      ui::measure_account_header(limits, {100, 24, 0.12f}, false);
  assert(header.inner_constraints.minimum == (ui::CheckboxExtent{380, 580}));
  assert(header.size.minimum.width == 400);
  assert(header.close.preferred == (ui::CheckboxExtent{33, 25}));
  const auto touch_header =
      ui::measure_account_header(limits, {100, 24, 0.12f}, true);
  assert(touch_header.size.minimum.height == 70);
  const ui::CheckboxSizeRange content{{100, 200}, {300, 700}, {500, 800}};
  const auto desktop =
      ui::measure_account_panel(limits, {150, 50}, content, false);
  assert(desktop.content_constraints.minimum == (ui::CheckboxExtent{400, 550}));
  assert(desktop.size.minimum == (ui::CheckboxExtent{150, 250}));
  assert(desktop.size.preferred == (ui::CheckboxExtent{300, 750}));
  assert(desktop.size.maximum == (ui::CheckboxExtent{500, 850}));
  const auto touch =
      ui::measure_account_panel(limits, {150, 50}, content, true);
  assert(touch.size.minimum == (ui::CheckboxExtent{400, 600}));
  assert(touch.size.preferred == (ui::CheckboxExtent{400, 750}));
  assert(touch.size.maximum == (ui::CheckboxExtent{800, 900}));
  const auto small =
      ui::measure_account_panel({{0, 0}, {10, 20}}, {30, 50}, content, true);
  assert(small.content_constraints.minimum == ui::CheckboxExtent{});
  assert(small.size.minimum.height == 50);

  ui::AccountPanelMotion motion;
  assert(!ui::account_panel_visible(motion));
  assert(!ui::account_panel_interactive(motion, true));
  ui::advance_account_panel(motion, 16, true);
  assert(motion.alpha > 0.0f && motion.alpha < 0.9f);
  assert(ui::account_panel_visible(motion));
  const float first = motion.alpha;
  ui::advance_account_panel(motion, -1, true);
  assert(motion.alpha == first);
  for (int frame = 0; frame < 100; ++frame)
    ui::advance_account_panel(motion, 16, true);
  assert(ui::account_panel_interactive(motion, true));
  assert(!ui::account_panel_interactive(motion, false));
  for (int frame = 0; frame < 100; ++frame)
    ui::advance_account_panel(motion, 16, false);
  assert(!ui::account_panel_visible(motion));

  const auto desktop_closed =
      ui::place_account_panel({}, false, 1280, 720, 400);
  assert(desktop_closed.origin.x == -450 && desktop_closed.origin.y == 65);
  assert(desktop_closed.constraints.minimum == (ui::CheckboxExtent{1280, 655}));
  const auto touch_closed =
      ui::place_account_panel({}, true, 844, 390, 400);
  assert(touch_closed.origin.x == 0 && touch_closed.origin.y == -390);
  assert(touch_closed.constraints.minimum == (ui::CheckboxExtent{844, 390}));
  assert(ui::place_account_panel({1}, false, 1280, 720, 400).origin.x == 10);
  assert(ui::place_account_panel({1}, true, 844, 390, 400).origin.y == 0);
  motion.alpha = std::numeric_limits<float>::quiet_NaN();
  assert(ui::account_panel_visible(motion));
  assert(ui::account_panel_interactive(motion, true));
  assert(std::isnan(
      ui::place_account_panel(motion, true, 844, 390, 400).origin.y));
}
