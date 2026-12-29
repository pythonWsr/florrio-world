#include "ui/home_toolbar.hpp"

#include <bit>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <limits>
#include <string_view>

namespace {

namespace ui = florr::client::ui;

struct Counter {
  unsigned calls{};
  bool allowed{true};
};

void action(void* context) noexcept {
  ++static_cast<Counter*>(context)->calls;
}

bool gate(void* context) noexcept {
  return static_cast<Counter*>(context)->allowed;
}

void descriptors() {
  const auto entries = ui::home_toolbar_descriptors();
  assert(entries.size() == 12);
  assert(entries[0].page == 5 && entries[0].group == ui::ToolbarGroup::group_one);
  assert(entries[1].page == 7 && entries[1].shortcut == 27);
  assert(entries[2].page == 4 && entries[2].shortcut == 29);
  assert(entries[3].page == 1 &&
         entries[3].title_key == "UI/Settings/Title");
  assert(entries[4].category == ui::ToolbarCategory::account);
  assert(entries[5].category == ui::ToolbarCategory::profile);
  assert(entries[9].page == 3 &&
         entries[9].title_key == "UI/Changelog/Title");
  assert(entries[10].page == ui::home_page &&
         entries[10].action_url == "https://discord.com/invite/TRMtDSE");
  assert(entries[11].page == ui::home_page &&
         entries[11].action_url == "https://qm.qq.com/q/5dMiUwLocg");
  assert(entries[0].dynamic_title);
  assert(!entries[1].dynamic_title);
}

void shortcuts_and_activation() {
  ui::HomeToolbarModel model;
  ui::PageSelection selection;
  assert(model.activate_shortcut(6, selection));
  assert(selection.current == 5);
  assert(model.activate_shortcut(6, selection));
  assert(selection.current == ui::home_page);
  assert(model.activate_shortcut(41, selection));
  assert(selection.current == ui::settings_page);
  assert(model.activate_shortcut(41, selection));
  assert(selection.current == ui::home_page);
  assert(model.activate_shortcut(29, selection));
  assert(selection.current == 4);
  assert(!model.activate_shortcut(99, selection));

  auto mutable_entries = model.descriptors();
  mutable_entries[0].shortcut_enabled = false;
  assert(!model.activate_shortcut(6, selection));
  assert(selection.current == 4);
  assert(!model.activate(0, selection, {8}, {{7}, false, true}));
  mutable_entries[0].shortcut_enabled = true;
  mutable_entries[0].shortcut = 99;
  assert(!model.activate_shortcut(6, selection));
  assert(model.activate_shortcut(99, selection));
  assert(selection.current == 5);
  assert(model.activate(0, selection, {8}, {{7}, false, true}));
  assert(selection.current == ui::home_page);
  assert(!model.activate(3, selection, {7}, {{7}, false, true}));
  ui::activate_toolbar_page(selection, 4);
  Counter counter;
  mutable_entries[10].context = &counter;
  mutable_entries[10].activate = action;
  const ui::ToolbarActivation activation{{7}, true, false};
  assert(!model.activate(10, selection, {8}, activation));
  assert(!model.activate(10, selection, {7}, { {7}, false, false }));
  assert(model.activate(10, selection, {7}, activation));
  assert(selection.current == 4);
  assert(counter.calls == 1);
  mutable_entries[10].eligibility = gate;
  counter.allowed = false;
  assert(!model.activate(10, selection, {7}, activation));
  assert(counter.calls == 1);
}

void alpha_transition() {
  ui::ToolbarAnimationState state{};
  const ui::ToolbarFadeInput opening{
      true, true, true, std::nullopt, 16.0};
  assert(ui::update_home_toolbar_alpha(state, opening));
  assert(std::bit_cast<std::uint32_t>(state.alpha) == 0x3e45748fu);
  const float first = state.alpha;
  assert(ui::update_home_toolbar_alpha(state, {true, false, true, std::nullopt, 16.0}));
  assert(std::bit_cast<std::uint32_t>(state.alpha) == 0x3e1f6169u);
  assert(state.alpha < first);
  const float held = state.alpha;
  assert(!ui::update_home_toolbar_alpha(state, {false, true, true, std::nullopt, 16.0}));
  assert(state.alpha == held);
  assert(ui::update_home_toolbar_alpha(
      state, {true, true, true, false, std::numeric_limits<double>::quiet_NaN()}));
  assert(std::isnan(state.alpha));
  state.alpha = 0.5f;
  assert(ui::update_home_toolbar_alpha(
      state, {true, true, true, std::nullopt, 1e-100}));
  assert(state.alpha == 0.5f);
}

}  // namespace

int main() {
  descriptors();
  shortcuts_and_activation();
  alpha_transition();
}
