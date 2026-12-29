#include "browser/home_passkey_prompt.hpp"
#include "core/localization_data.hpp"

#include <array>
#include <cassert>
#include <cmath>
#include <limits>
#include <memory>

namespace {

using namespace florr::client;

struct Clock {
  double value{1000.0};
  unsigned reads{};

  core::ScalarClock view() noexcept {
    return {this, [](void* user) noexcept {
              auto& clock = *static_cast<Clock*>(user);
              ++clock.reads;
              return clock.value;
            }};
  }
};

struct Fixture {
  render::TextMeasurer measurer{
      {nullptr,
       [](void*, std::string_view text, float size) noexcept {
         return static_cast<double>(text.size()) * size * 0.5;
       },
       nullptr, nullptr, false, true}};
  core::LocalizationCatalog catalog;
  browser::HomePasskeyPromptScene scene{measurer, catalog};
  input::InputRegistry registry;
  std::unique_ptr<render::CanvasCommands> commands{
      std::make_unique<render::CanvasCommands>()};
  Clock clock;
  browser::HomePasskeyPromptState state{
      .browser_supports_passkeys = true,
      .profile_fresh = true,
      .account_present = true,
      .displayed_level = 50,
      .owner_present = true};

  Fixture() {
    const auto loaded = catalog.load_resources(core::resources());
    assert(loaded.invalid == 0);
    scene.refresh_labels();
    scene.set_provider_button_width(248.0f);
  }

  ~Fixture() {
    registry.reset();
    commands->clear();
    scene.release(*commands);
  }

  void paint(std::optional<ui::CheckboxClip> clip = {}) {
    commands->clear();
    scene.set_state(state);
    scene.begin_frame();
    const auto extent = scene.measure({{640, 608}, {640, 608}});
    assert(extent.minimum == (ui::CheckboxExtent{378.0f, 221.4f}));
    scene.render(*commands, registry, 77, {1, 0, 0, 1, 0, 0},
                 clock.view(), clip);
    assert(scene.rendered());
  }

  void advance(input::PointerFrame frame = {{-1000, -1000}}) {
    assert(registry.dispatch_frame(frame));
  }

  input::Point center(input::InputTargetId id) const {
    for (const auto* target : registry.previous_registrations()) {
      if (target->id != id) continue;
      input::Point center{};
      for (const auto point : target->region) {
        center.x += point.x * 0.25f;
        center.y += point.y * 0.25f;
      }
      return center;
    }
    assert(false && "Expected registered prompt target");
    return {};
  }

  void click(input::InputTargetId id) {
    const auto point = center(id);
    paint();
    advance({point, true, true});
    assert(registry.selected_target() == id);
    paint();
    advance({point, false, false, true});
    assert(registry.selected_target() == id);
    paint();
  }
};

void countdown_and_reset() {
  Fixture fixture;
  fixture.paint();
  assert(fixture.scene.session().timer_started);
  assert(fixture.scene.session().timer_started_at_ms == 1000);
  assert(fixture.clock.reads == 2);
  assert(fixture.scene.skip_label() == "Skip (10)");
  assert(fixture.scene.skip_seconds() == 10);
  for (const auto now : {1000.001, 1999.999, 2000.0, 10999.999}) {
    fixture.clock.value = now;
    fixture.paint();
    assert(fixture.scene.skip_seconds() ==
           static_cast<std::int32_t>(std::ceil((11000.0 - now) / 1000.0)));
    assert(!fixture.scene.skip_enabled());
  }
  fixture.clock.value = 11000;
  fixture.paint();
  assert(fixture.scene.skip_enabled());
  assert(!fixture.scene.skip_seconds());
  assert(fixture.scene.skip_label() == "Skip");
  fixture.scene.reset_session();
  assert(!fixture.scene.session().timer_started);
  assert(!fixture.scene.prompt_skipped());
  assert(fixture.scene.session().timer_started_at_ms == 1000);
}

void policy_and_clipping() {
  Fixture fixture;
  for (unsigned mask = 0; mask != 32; ++mask) {
    fixture.scene.reset_session();
    fixture.state.browser_supports_passkeys = mask & 1;
    fixture.state.profile_fresh = mask & 2;
    fixture.state.account_present = mask & 4;
    fixture.state.displayed_level = mask & 8 ? 50 : 49;
    fixture.state.profile_suppresses_prompt = mask & 16;
    fixture.paint();
    assert(fixture.scene.session().timer_started == (mask == 15));
    assert(fixture.scene.skip_label() == "Skip (10)");
  }
  fixture.state = {.browser_supports_passkeys = true,
                   .profile_fresh = true,
                   .account_present = true,
                   .displayed_level = std::numeric_limits<std::uint32_t>::max()};
  fixture.scene.reset_session();
  const auto reads = fixture.clock.reads;
  fixture.paint(ui::CheckboxClip{10000, 10000, 1, 1});
  assert(!fixture.scene.session().timer_started);
  assert(fixture.clock.reads == reads);
  fixture.paint(ui::CheckboxClip{-1000, -1000, 2000, 1100});
  assert(!fixture.scene.session().timer_started);
  assert(fixture.clock.reads == reads);
  fixture.paint();
  assert(fixture.scene.session().timer_started);
  fixture.state.browser_supports_passkeys = false;
  fixture.clock.value = 12000;
  fixture.paint(ui::CheckboxClip{10000, 10000, 1, 1});
  assert(fixture.scene.session().timer_started);
  fixture.paint();
  assert(!fixture.scene.session().timer_started);
  assert(fixture.scene.session().timer_started_at_ms == 1000);
  assert(fixture.scene.skip_seconds() == 10);
}

void nonfinite_clock() {
  Fixture fixture;
  fixture.paint();
  fixture.clock.value = -1;
  fixture.paint();
  assert(fixture.scene.skip_seconds() == 12);
  for (const auto now : {std::numeric_limits<double>::quiet_NaN(),
                         -std::numeric_limits<double>::infinity()}) {
    fixture.clock.value = now;
    fixture.paint();
    assert(!fixture.scene.skip_enabled());
    assert(fixture.scene.skip_seconds() ==
           std::numeric_limits<std::int32_t>::min());
  }
  fixture.clock.value = std::numeric_limits<double>::infinity();
  fixture.paint();
  assert(fixture.scene.skip_enabled());
  fixture.scene.reset_session();
  fixture.clock.value = std::numeric_limits<double>::quiet_NaN();
  fixture.paint();
  assert(std::isnan(fixture.scene.session().timer_started_at_ms));
  assert(!fixture.scene.skip_enabled());
}

void natural_skip_and_link_actions() {
  Fixture fixture;
  fixture.paint();
  fixture.advance();
  assert(fixture.registry.previous_registrations().size() == 1);
  assert(fixture.scene.take_action() == browser::HomePasskeyPromptAction::none);
  fixture.click(browser::HomePasskeyPromptScene::primary_target_id);
  assert(fixture.scene.take_action() ==
         browser::HomePasskeyPromptAction::link_passkey);
  assert(fixture.scene.take_action() == browser::HomePasskeyPromptAction::none);
  assert(!fixture.scene.prompt_skipped());
  fixture.clock.value = 11000;
  fixture.advance();
  fixture.paint();
  fixture.advance();
  fixture.click(browser::HomePasskeyPromptScene::skip_target_id);
  assert(fixture.scene.prompt_skipped());
  assert(fixture.scene.take_action() == browser::HomePasskeyPromptAction::none);
  fixture.advance();
  fixture.paint();
  assert(!fixture.scene.session().timer_started);
  assert(!fixture.scene.skip_enabled());
  fixture.scene.reset_session();
  assert(!fixture.scene.prompt_skipped());
  assert(fixture.scene.session().timer_started_at_ms == 1000);
}

void link_action_gates() {
  Fixture fixture;
  for (unsigned mask = 0; mask != 64; ++mask) {
    fixture.state.owner_present = mask & 1;
    fixture.state.profile_fresh = mask & 2;
    fixture.state.account_present = mask & 4;
    fixture.state.profile_suppresses_prompt = mask & 8;
    fixture.state.operation_in_flight = mask & 16;
    fixture.state.operation = mask & 32
        ? browser::PasskeyLinkOperation::other
        : browser::PasskeyLinkOperation::idle;
    fixture.state.browser_supports_passkeys = false;
    fixture.state.displayed_level = 0;
    fixture.advance();
    fixture.paint();
    fixture.advance();
    const bool interactive =
        !(fixture.state.account_present &&
          fixture.state.profile_suppresses_prompt);
    assert(fixture.scene.primary_interactive() == interactive);
    if (interactive)
      fixture.click(browser::HomePasskeyPromptScene::primary_target_id);
    const auto expected = mask == 7
        ? browser::HomePasskeyPromptAction::link_passkey
        : browser::HomePasskeyPromptAction::none;
    assert(fixture.scene.take_action() == expected);
  }
  fixture.state = {.operation = browser::PasskeyLinkOperation::link_passkey};
  fixture.paint();
  assert(!fixture.scene.primary_interactive());
}

}  // namespace

int main() {
  countdown_and_reset();
  policy_and_clipping();
  nonfinite_clock();
  natural_skip_and_link_actions();
  link_action_gates();
}
