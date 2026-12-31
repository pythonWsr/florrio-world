#include "ui/settings_page.hpp"

#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstddef>
#include <span>
#include <string_view>

namespace ui = florr::client::ui;
namespace input = florr::client::input;
namespace render = florr::client::render;

namespace {

struct Host {
  static double width(void*, std::string_view text, float size) noexcept {
    return static_cast<double>(text.size()) * size * 0.5;
  }
  static double now(void*) noexcept { return 1000.0; }

  render::TextMeasurementHost callbacks() noexcept {
    return {.context = this, .width = width, .cache_measurements = true};
  }
};

struct Fixture {
  Host host;
  render::TextMeasurer measurer{host.callbacks()};
  ui::SettingsPage page{
      measurer, host.callbacks(), {&host, Host::now}};
  render::CanvasCommands commands;
  input::InputRegistry registry;
  input::Keyboard keyboard;
  ui::SettingsModel model{};
  ui::PageSelection selection{.current = ui::settings_page};
  ui::UiViewport viewport{
      {.width = 1280, .height = 720},
      {.width = 1829, .height = 1029},
      0.7f};
  ui::SettingsInputFacts facts{};
  std::uint32_t surface{9};

  Fixture() {
    page.set_chrome_labels("Settings", {"Game", "Graphics", "Controls", "Credits"});
    for (const auto& descriptor : ui::settings_checkboxes())
      page.set_standard_label(descriptor.field, descriptor.translation_key);
    page.set_language_warning("Language warning");
    page.set_auto_save_help("Auto-save help");
    model.account_data = 1;
    model.profile_ready = 1;
    model.initialized = 1;
    model.alpha = 1.0f;
  }

  void frame(const input::PointerFrame& pointer = {}) {
    ui::set_page(model, selection.current);
    ui::advance(model, 16.0f);
    page.frame(commands, registry, model, selection, viewport, facts, true,
               16.0, pointer, keyboard, {}, ui::UiDevice::desktop, surface);
  }

  void advance() {
    registry.dispatch_frame({});
    frame();
  }

  const input::PointerTarget& target(input::InputTargetId id) {
    for (auto* candidate : registry.previous_registrations()) {
      if (candidate && candidate->id == id) return *candidate;
    }
    std::fprintf(stderr, "missing target %08x registrations=%zu previous=%zu\n",
                 id.value, registry.registration_count(),
                 registry.previous_registrations().size());
    assert(false && "Settings target was not registered");
    __builtin_trap();
  }

  static input::Point center(const input::PointerTarget& target) {
    return {(std::min(target.region[0].x, target.region[2].x) +
             std::max(target.region[0].x, target.region[2].x)) * 0.5f,
            (std::min(target.region[0].y, target.region[2].y) +
             std::max(target.region[0].y, target.region[2].y)) * 0.5f};
  }

  void click_here(input::Point point) {
    const input::PointerFrame pressed{
        .position = point,
        .primary_down = true,
        .primary_pressed = true,
    };
    assert(registry.dispatch_frame(pressed));
    frame(pressed);
    const input::PointerFrame released{
        .position = point, .primary_released = true};
    assert(registry.dispatch_frame(released));
    frame(released);
  }

  input::Rectangle click(input::InputTargetId id) {
    // Two frames let a commit from the previous frame (for example a tab
    // switch made after drawing) govern the next render and its registration
    // snapshot before routing the release into that current generation.
    advance();
    advance();
    const auto region = target(id).region;
    click_here(center(target(id)));
    return region;
  }
};

void pointer_activation_tabs_checkbox_and_close() {
  // The complete page owns three popup runtimes and four scrollbar owners; keep
  // that stable fixture out of Emscripten's bounded 1 MiB test stack.
  static Fixture fixture;
  for (unsigned index = 0; index < 100; ++index) fixture.advance();
  assert(fixture.page.rendered());
  assert(fixture.page.panel_alpha() > 0.99f);

  // A newly rendered checkbox is bound to the live account model.
  assert(fixture.model.auto_join_squads.enabled);
  fixture.click({0x53530000u +
                 static_cast<std::uint32_t>(ui::SettingField::auto_join_squads)});
  assert(!fixture.model.auto_join_squads.enabled);
  assert(fixture.model.auto_join_squads.modified);
  assert(fixture.model.dirty == 1);
  ui::flush(fixture.model);
  assert(ui::queue_count(fixture.model) == 1);

  fixture.click(ui::SettingsChrome::tab_target_ids[1]);
  assert(fixture.page.selected_tab() == ui::SettingsTab::graphics);
  assert(fixture.model.tab == ui::SettingsTab::graphics);
  assert(fixture.page.dropdown_open() == false);

  const auto quality = fixture.click(
      ui::SettingsPage::dropdown_target_id(ui::SettingsDropdown::quality));
  assert(fixture.page.dropdown_open());
  fixture.advance();
  const float quality_bottom =
      std::max(quality[0].y, quality[2].y);
  const float quality_center =
      (std::min(quality[0].x, quality[2].x) +
       std::max(quality[0].x, quality[2].x)) * 0.5f;

  // A newly pressed, registry-owned popup target commits the first row.
  fixture.click_here({quality_center, quality_bottom + 10.2f});
  assert(!fixture.page.dropdown_open());

  // Regression: a just-closed popup must not leave an invisible capture that
  // steals the release of the next toolbar-tab click.
  fixture.click(ui::SettingsChrome::tab_target_ids[0]);
  assert(fixture.page.selected_tab() == ui::SettingsTab::game);
  assert(fixture.model.tab == ui::SettingsTab::game);

  fixture.click(ui::SettingsChrome::close_target_id);
  assert(fixture.selection.current == ui::home_page);
}

}  // namespace

int main() {
  pointer_activation_tabs_checkbox_and_close();
  return 0;
}
