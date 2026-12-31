#include "ui/account_content_layout.hpp"

#include <array>
#include <cassert>
#include <cmath>

namespace {

struct Clock {
  double time{100.0};
  unsigned reads{};
  florr::client::ui::AccountContentLayoutOwner* owner{};

  static double read(void* context) noexcept {
    auto& clock = *static_cast<Clock*>(context);
    ++clock.reads;
    if (clock.owner) {
      assert(!clock.owner->content_measured());
      assert(!clock.owner->outer_measured());
    }
    return clock.time;
  }
};

void owner_lifetime() {
  namespace ui = florr::client::ui;
  Clock clock;
  ui::AccountContentLayoutOwner owner({&clock, Clock::read});
  assert(clock.reads == 1 && owner.last_updated_at() == 100.0);
  assert(!owner.passkey_transition().initialized);
  ui::AccountContentLayoutInput input{
      .constraints = {{400.0f, 600.0f}, {800.0f, 900.0f}},
      .passkey = {200.0f, 40.0f},
      .discord = {190.0f, 40.0f},
      .apple = {180.0f, 40.0f},
      .linked_account_lines = {},
      .provider_button_width = -1.0f,
      .text = {}};
  clock.owner = &owner;
  owner.update(false);
  assert(clock.reads == 2 && owner.passkey_transition().initialized);
  const auto first = owner.measure_outer(input);
  assert(owner.content_measured() && owner.outer_measured());
  assert(first.content_constraints.minimum == (ui::CheckboxExtent{360, 560}));
  assert(first.content_constraints.maximum == (ui::CheckboxExtent{760, 860}));
  assert(first.size.minimum.width == 400);
  assert(owner.measure_content(input).cells[0].size.minimum ==
         ui::CheckboxExtent{});
  input.constraints = {{900, 1000}, {1100, 1200}};
  input.discord = {2000, 100};
  assert(owner.measure_outer(input).size.minimum == first.size.minimum);
  assert(owner.measure_content(input).cells[1].size.minimum ==
         (ui::CheckboxExtent{200, 50}));
  assert(clock.reads == 2);
  clock.time = 116;
  owner.update(true);
  assert(clock.reads == 3 && owner.last_updated_at() == 116);
  assert(owner.passkey_transition().layout > 0);
  assert(owner.passkey_transition().visual == 0);
  assert(!owner.content_measured() && !owner.outer_measured());
  const auto content_first = owner.measure_content(input);
  assert(content_first.cells[1].size.minimum.width == 2010);
  input.discord = {30, 30};
  input.constraints = {{10, 10}, {30, 30}};
  const auto outer_after = owner.measure_outer(input);
  assert(outer_after.constraints.minimum == (ui::CheckboxExtent{10, 10}));
  assert(outer_after.content_constraints.minimum == ui::CheckboxExtent{});
  assert(outer_after.padded.minimum.width ==
         content_first.size.minimum.width + 40);
}

}  // namespace

int main() {
  namespace ui = florr::client::ui;
  const ui::CheckboxTextMetrics text{100.0f, 16.0f, 0.12f};
  const std::array<ui::CheckboxExtent, 2> linked{{{150.0f, 10.0f}, {80.0f, 20.0f}}};
  ui::AccountContentLayoutInput input{
      .constraints = {{400.0f, 600.0f}, {800.0f, 900.0f}},
      .passkey = {200.0f, 40.0f},
      .discord = {190.0f, 40.0f},
      .apple = {180.0f, 40.0f},
      .passkey_layout_progress = 0.5f,
      .passkey_available = true,
      .linked_account_lines = linked,
      .provider_button_width = -1.0f,
      .text = {text, text, text, text, text, text}};
  const auto result = ui::measure_account_content(input);
  assert((result.cells[0].size.minimum == ui::CheckboxExtent{105.0f, 25.0f}));
  assert((result.cells[0].size.maximum == ui::CheckboxExtent{210.0f, 50.0f}));
  assert(result.cells[1].constraints.minimum.height == 575.0f);
  assert(result.cells[1].constraints.maximum.height == 850.0f);
  assert(result.cells[4].size.minimum == (ui::CheckboxExtent{150.0f, 30.0f}));
  assert(result.cells[6].size.minimum.width == 400.0f);
  assert(result.cells[6].size.maximum.width == 800.0f);
  assert(result.cells[8].size.minimum.width == 106.0f);
  assert(result.size.minimum.width == 400.0f);
  assert(result.size.maximum.width == 800.0f);
  assert(std::abs(result.size.minimum.height - 379.4f) < 0.0001f);
  assert(result.size.preferred.height == result.size.minimum.height);
  assert(result.size.maximum.height == result.size.minimum.height + 25.0f);

  input.passkey_available = false;
  const auto fading = ui::measure_account_content(input);
  assert(fading.cells[0].size.minimum.height == 25.0f);
  assert(fading.cells[0].size.maximum.height == 0.0f);
  input.passkey_layout_progress = 0.00001f;
  const auto hidden = ui::measure_account_content(input);
  assert(hidden.cells[0].size.minimum == ui::CheckboxExtent{});
  input.provider_button_width = 150.0f;
  input.constraints = {};
  const auto narrow = ui::measure_account_content(input);
  assert(narrow.cells[6].size.minimum.width == 150.0f);
  assert(narrow.cells[6].size.maximum.width == 150.0f);
  for (const auto& cell : narrow.cells) {
    assert(cell.constraints.minimum.height == 0.0f);
    assert(cell.constraints.maximum.height == 0.0f);
  }
  owner_lifetime();
}
