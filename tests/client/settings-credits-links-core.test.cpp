#include "ui/settings_credits_links.hpp"

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <type_traits>
#include <vector>

namespace ui = florr::client::ui;
namespace input = florr::client::input;
namespace render = florr::client::render;

namespace {

struct Fixture {
  ui::SettingsCreditsLinksOwner owner;
  input::InputRegistry registry;
  unsigned width_calls{};
  render::TextMeasurer measurer{
      {.context = this,
       .width = [](void* opaque, std::string_view text, float size) noexcept {
         ++static_cast<Fixture*>(opaque)->width_calls;
         return static_cast<double>(text.size()) * size * 0.5;
       },
       .cache_measurements = true}};
  // CanvasCommands owns a 1 MiB fixed command buffer; keep it out of the
  // bounded Emscripten test stack.
  inline static render::CanvasCommands commands;
  ui::SettingsCreditsLinksMetrics metrics =
      ui::measure_settings_credits_links({{500, 600}, {500, 600}});
  ui::SettingsCreditsLinksView view{
      .context = 77,
      .transform = {1, 0, 0, 1, 10, 20},
      .clip = {-1000, -1000, 2000, 2000},
      .clip_origin = {10, 20},
      .allocated = {300, 100}};
  struct Action {
    ui::SettingsCreditsLink kind;
    std::size_t registrations;
    std::size_t command_bytes;
  };
  std::vector<Action> actions;

  Fixture() {
    owner.set_label(ui::SettingsCreditsLink::privacy_policy, "Privacy Policy");
    owner.set_label(ui::SettingsCreditsLink::terms_of_service, "Terms of Service");
    owner.control(ui::SettingsCreditsLink::privacy_policy).target.id = {1};
    owner.control(ui::SettingsCreditsLink::terms_of_service).target.id = {2};
  }

  ~Fixture() { owner.release(registry); }

  void paint() {
    commands.reset();
    owner.render(
        commands, registry, measurer, metrics, view,
        {this, [](void* opaque, ui::SettingsCreditsLink kind) {
           auto& fixture = *static_cast<Fixture*>(opaque);
           fixture.actions.push_back(
               {kind, fixture.registry.registration_count(),
                fixture.commands.command_size()});
         }});
  }
};

void stable_owner_and_fixed_frames() {
  static_assert(!std::is_copy_constructible_v<ui::SettingsCreditsLinksOwner>);
  static_assert(!std::is_move_constructible_v<ui::SettingsCreditsLinksOwner>);
  Fixture fixture;
  fixture.paint();
  assert(fixture.registry.registration_count() == 2);
  const auto& privacy =
      fixture.owner.control(ui::SettingsCreditsLink::privacy_policy);
  const auto& terms =
      std::as_const(fixture.owner).control(ui::SettingsCreditsLink::terms_of_service);
  assert(privacy.interaction_registered && terms.interaction_registered);
  assert(privacy.target.region[0].x == 15 && privacy.target.region[0].y == 45);
  assert(privacy.target.region[2].x == 305 && privacy.target.region[2].y == 75);
  assert(terms.target.region[0].x == 15 && terms.target.region[0].y == 85);
  assert(fixture.metrics.size.minimum == (ui::CheckboxExtent{300, 100}));
}

void activation_happens_before_each_registration_and_draw() {
  Fixture fixture;
  for (const auto kind : {ui::SettingsCreditsLink::privacy_policy,
                          ui::SettingsCreditsLink::terms_of_service}) {
    auto& button = fixture.owner.control(kind);
    button.target.pointer.generation = fixture.registry.generation();
    button.target.pointer.primary_released = true;
  }
  fixture.paint();
  assert(fixture.actions.size() == 2);
  assert(fixture.actions[0].kind == ui::SettingsCreditsLink::privacy_policy);
  assert(fixture.actions[0].registrations == 0);
  assert(fixture.actions[0].command_bytes == 0);
  assert(fixture.actions[1].kind == ui::SettingsCreditsLink::terms_of_service);
  assert(fixture.actions[1].registrations == 1);
  assert(fixture.actions[1].command_bytes > 0);
  assert(fixture.actions[1].command_bytes < fixture.commands.command_size());
}

void feedback_is_not_keyboard_or_incomplete_touch_activation() {
  Fixture fixture;
  auto& privacy = fixture.owner.control(ui::SettingsCreditsLink::privacy_policy);
  privacy.target.pointer.generation = fixture.registry.generation();
  privacy.keyboard_activation_down = true;
  privacy.target.pointer.active_touches = 2;
  fixture.paint();
  assert(fixture.actions.empty());
  assert(ui::button_colors({170, 170, 170}, &privacy,
                           fixture.registry.generation(), false).face ==
         (ui::ButtonColor{153, 153, 153}));
  fixture.registry.clear_registrations();
  privacy.keyboard_activation_down = false;
  privacy.target.pointer.active_touches = 0;
  privacy.target.pointer.released_touches = 1;
  fixture.paint();
  assert(fixture.actions.size() == 1);
  fixture.actions.clear();
  fixture.registry.clear_registrations();
  privacy.target.pointer.generation.value -= 1;
  privacy.target.pointer.primary_released = true;
  fixture.paint();
  assert(fixture.actions.empty());
  assert(ui::button_colors({170, 170, 170}, &privacy,
                           fixture.registry.generation(), false).face ==
         (ui::ButtonColor{170, 170, 170}));
}

void pointer_flow_and_release_lifetime() {
  Fixture fixture;
  fixture.paint();
  assert(fixture.registry.dispatch_frame(
      {{30, 50}, true, true, false, false}));
  fixture.paint();
  assert(fixture.actions.empty());
  assert(fixture.registry.dispatch_frame(
      {{30, 50}, false, false, true, false}));
  fixture.paint();
  assert(fixture.actions.size() == 1);
  assert(fixture.actions.front().kind == ui::SettingsCreditsLink::privacy_policy);
  fixture.owner.release(fixture.registry);
  assert(fixture.registry.registration_count() == 0);
  assert(fixture.registry.previous_registrations().empty());
  assert(!fixture.registry.selected_target());
  assert(!fixture.owner.control(ui::SettingsCreditsLink::privacy_policy)
              .interaction_registered);
}

void group_and_cell_clipping_are_inclusive() {
  Fixture fixture;
  auto& privacy = fixture.owner.control(ui::SettingsCreditsLink::privacy_policy);
  privacy.target.pointer.generation = fixture.registry.generation();
  privacy.target.pointer.primary_released = true;
  fixture.view.clip = {0, 0, 100, 19};
  fixture.paint();
  assert(fixture.commands.command_bytes().empty());
  assert(fixture.registry.registration_count() == 0);
  assert(fixture.actions.empty());
  fixture.view.clip = {15, 45, 290, 0};
  fixture.paint();
  assert(fixture.registry.registration_count() == 1);
  assert(fixture.actions.size() == 1);
  fixture.registry.clear_registrations();
  fixture.actions.clear();
  fixture.view.clip.top = 44;
  fixture.paint();
  assert(fixture.commands.command_bytes().empty());
  assert(fixture.registry.registration_count() == 0);
  assert(fixture.actions.empty());
}

void screen_scissor_controls_actual_pointer_membership() {
  Fixture fixture;
  fixture.view.input_clip = input::ScreenClip{0, 50, 60, 100};
  fixture.paint();
  const auto& privacy =
      fixture.owner.control(ui::SettingsCreditsLink::privacy_policy);
  const input::Rectangle expected{{{15, 50}, {60, 50}, {60, 75}, {15, 75}}};
  for (std::size_t i = 0; i < expected.size(); ++i) {
    assert(privacy.target.region[i].x == expected[i].x);
    assert(privacy.target.region[i].y == expected[i].y);
  }
  fixture.registry.dispatch_frame({{100, 60}, true, true, false, false});
  assert(!fixture.registry.selected_target());
  fixture.paint();
  assert(fixture.actions.empty());
  fixture.registry.dispatch_frame({{30, 60}, true, true, false, false});
  assert(fixture.registry.selected_target() ==
         std::optional(privacy.target.id));
  fixture.paint();
  assert(fixture.registry.dispatch_frame(
      {{30, 60}, false, false, true, false}));
  fixture.paint();
  assert(fixture.actions.size() == 1);
  fixture.actions.clear();
  fixture.registry.dispatch_frame({});
  fixture.view.input_clip = input::ScreenClip{0, 75, 500, 75};
  fixture.paint();
  assert(privacy.interaction_registered);
  assert(!input::contains(privacy.target.region, {30, 75}));
  fixture.registry.dispatch_frame({{30, 75}, true, true, false, false});
  assert(!fixture.registry.selected_target());
  fixture.paint();
  assert(fixture.actions.empty());
}

void measurements_follow_labels_and_explicit_invalidation() {
  Fixture fixture;
  fixture.paint();
  assert(fixture.width_calls == 2);
  fixture.registry.clear_registrations();
  fixture.paint();
  assert(fixture.width_calls == 2);
  fixture.owner.set_label(ui::SettingsCreditsLink::privacy_policy, "Privacy");
  fixture.registry.clear_registrations();
  fixture.paint();
  assert(fixture.width_calls == 3);
  fixture.owner.invalidate_measurements();
  fixture.registry.clear_registrations();
  fixture.paint();
  assert(fixture.width_calls == 5);
  fixture.view.interactive = false;
  fixture.registry.clear_registrations();
  fixture.paint();
  assert(fixture.registry.registration_count() == 0);
}

}  // namespace

int main() {
  stable_owner_and_fixed_frames();
  activation_happens_before_each_registration_and_draw();
  feedback_is_not_keyboard_or_incomplete_touch_activation();
  pointer_flow_and_release_lifetime();
  group_and_cell_clipping_are_inclusive();
  screen_scissor_controls_actual_pointer_membership();
  measurements_follow_labels_and_explicit_invalidation();
}
