#include "ui/settings_outer.hpp"

#include <cassert>
#include <cmath>
#include <limits>

namespace ui = florr::client::ui;

namespace {

void desktop() {
  const ui::SettingsOuterInput input{
      .constraints = {{640.0f, 608.0f}, {640.0f, 608.0f}},
      .sizing = {{0.0f, 108.5999984741211f}, {470.0f, 0.0f}},
      .content = {{420.0f, 304.3999938964844f}, {420.0f, 20.0f},
                  {420.0f, 304.3999938964844f}},
  };
  const auto result = ui::measure_settings_outer(input);
  assert(result.size.minimum == (ui::CheckboxExtent{476.0f, 419.0f}));
  assert(result.size.preferred ==
         (ui::CheckboxExtent{476.0f, 134.60000610351562f}));
  assert(result.size.maximum == (ui::CheckboxExtent{476.0f, 419.0f}));
  assert(result.content_constraints.minimum ==
         (ui::CheckboxExtent{634.0f, 493.3999938964844f}));
  assert(result.selected_content.minimum ==
         (ui::CheckboxExtent{470.0f, 304.3999938964844f}));
}

void touch_fill_and_lifetime() {
  ui::SettingsOuterInput input{
      .constraints = {{0.0f, 0.0f}, {640.0f, 608.0f}},
      .sizing = {{0.0f, 108.5999984741211f}, {470.0f, 0.0f}},
      .content = {{420.0f, 20.0f}, {420.0f, 20.0f},
                  {420.0f, 304.3999938964844f}},
      .touch_layout = true,
  };
  auto result = ui::measure_settings_outer(input);
  assert(result.size.minimum ==
         (ui::CheckboxExtent{476.0f, 114.5999984741211f}));
  assert(result.size.maximum == (ui::CheckboxExtent{640.0f, 608.0f}));
  assert(result.adapted_content.minimum ==
         (ui::CheckboxExtent{0.0f, 0.0f}));
  assert(result.adapted_content.preferred ==
         (ui::CheckboxExtent{420.0f, 20.0f}));
  assert(input.sizing.reserved_header.height == 108.5999984741211f);

  input.sizing.reserved_header.height = 125.0f;
  result = ui::measure_settings_outer(input);
  assert(result.size.minimum == (ui::CheckboxExtent{476.0f, 131.0f}));
}

void boundary_values() {
  ui::SettingsOuterInput input{
      .constraints = {{-0.0f, -50.0f}, {5.0f, 100.0f}},
      .sizing = {{0.0f, 108.5999984741211f}, {470.0f, 0.0f}},
      .content = {{-10.0f, -5.0f}, {420.0f, 20.0f}, {420.0f, 20.0f}},
  };
  const auto result = ui::measure_settings_outer(input);
  assert(result.content_constraints.minimum == (ui::CheckboxExtent{0.0f, 0.0f}));
  assert(!std::signbit(result.content_constraints.minimum.width));
  assert(result.selected_content.minimum == (ui::CheckboxExtent{470.0f, 0.0f}));
  input.constraints.maximum.height = std::numeric_limits<float>::quiet_NaN();
  assert(std::isnan(ui::settings_outer_content_constraints(
                        input.constraints, input.sizing).maximum.height));
}

}  // namespace

int main() {
  desktop();
  touch_fill_and_lifetime();
  boundary_values();
}
