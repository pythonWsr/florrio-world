#include "core/localization_data.hpp"
#include "ui/account_page.hpp"

#include <cassert>
#include <memory>

namespace {
using namespace florr::client;

struct Fixture {
  core::LocalizationCatalog catalog;
  render::TextMeasurer measurer{
      {this,
       [](void*, std::string_view text, float size) noexcept {
         return static_cast<double>(text.size()) * size * 0.5;
       }, nullptr, nullptr, false, true}};
  net::HomeProfileHeader profile;
  input::InputRegistry registry;
  render::CanvasCommands commands;
  ui::PageSelection selection{.current = ui::account_page};
  ui::UiViewport viewport{{844, 390}, {844, 390}, 1.0f};
  std::unique_ptr<ui::AccountPage> page;

  Fixture() {
    catalog.load_resources(core::resources());
    catalog.select_locale("en-US");
    profile.nickname = "Guest";
    page = std::make_unique<ui::AccountPage>(
        measurer, catalog,
        core::ScalarClock{this, [](void*) noexcept { return 1000.0; }},
        250.0f, true,
        ui::AccountPageCallbacks{
            .context = this,
            .state = [](void* user) noexcept {
              return ui::AccountContentState{
                  .profile = &static_cast<Fixture*>(user)->profile};
            }});
  }

  void frame(input::PointerFrame pointer = {}, input::Point wheel = {}) {
    commands.clear();
    registry.dispatch_frame(pointer);
    page->frame(commands, registry, selection, viewport, 16.0, true, false, 9);
    (void)wheel;
  }
};
}  // namespace

int main() {
  static Fixture fixture;
  for (unsigned frame = 0; frame < 100; ++frame) fixture.frame();
  assert(fixture.page->rendered());
  assert(fixture.page->panel_alpha() > 0.99f);
  assert(!fixture.registry.previous_registrations().empty());
  for (const auto* target : fixture.registry.previous_registrations())
    assert(!target->gesture_target);
  fixture.frame({.position = {400, 250},
                 .primary_down = true, .primary_pressed = true});
  fixture.frame({.position = {400, 100}, .primary_down = true}, {0, 3});
  assert(fixture.page->scroll_offset() == 0);
  fixture.frame({.position = {400, 100}, .primary_released = true});
  fixture.page->release(fixture.commands, fixture.registry);
  assert(fixture.registry.previous_registrations().empty());
}
