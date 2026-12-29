#include "ui/settings_standard_content_renderer.hpp"

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <span>
#include <string>
#include <string_view>

namespace ui = florr::client::ui;
namespace render = florr::client::render;
namespace input = florr::client::input;

namespace {

constexpr std::array fields{
    ui::SettingField::auto_join_squads, ui::SettingField::receive_squad_invites,
    ui::SettingField::hide_other_petals, ui::SettingField::equip_drops,
    ui::SettingField::show_damage_numbers, ui::SettingField::screen_shake,
    ui::SettingField::live_icons, ui::SettingField::touch_controls,
    ui::SettingField::keyboard_movement, ui::SettingField::movement_helper,
    ui::SettingField::auto_search_petals, ui::SettingField::fixed_joystick,
    ui::SettingField::invert_attack, ui::SettingField::invert_defend,
    ui::SettingField::auto_save_loadout};

struct Host {
  double factor{0.5};
  std::size_t calls{};
  double time{1000.0};

  static double width(void* opaque, std::string_view text,
                      float font_size) noexcept {
    auto& host = *static_cast<Host*>(opaque);
    ++host.calls;
    return static_cast<double>(text.size()) * font_size * host.factor;
  }

  static double now(void* opaque) noexcept {
    return static_cast<Host*>(opaque)->time;
  }

  render::TextMeasurementHost callbacks() noexcept {
    return {.context = this, .width = width, .cache_measurements = true};
  }
};

struct Store {
  bool value{};
  bool allowed{true};
  unsigned reads{};
  unsigned writes{};

  static bool read(void* opaque) noexcept {
    auto& store = *static_cast<Store*>(opaque);
    ++store.reads;
    return store.value;
  }

  static bool write(void* opaque, bool value) noexcept {
    auto& store = *static_cast<Store*>(opaque);
    ++store.writes;
    if (!store.allowed) return false;
    store.value = value;
    return true;
  }

  ui::CheckboxBinding binding() noexcept {
    return {.context = this, .read = read, .write = write, .initialized = true};
  }
};

struct Fixture {
  Host host;
  render::TextMeasurer measurer{host.callbacks()};
  ui::SettingsStandardContent owner{measurer, host.callbacks()};
  ui::SettingsDropdownOwner language{
      measurer, ui::SettingsDropdown::language,
      {"Language", "Automatic", {"Low", "Medium", "High"}}, 0};
  ui::SettingsDropdownOwner realm{
      measurer, ui::SettingsDropdown::realm,
      {"Realm", "Automatic", {"Low", "Medium", "High"}}, 0};
  ui::SettingsDropdownOwner quality{
      measurer, ui::SettingsDropdown::quality,
      {"Quality", "Automatic", {"Low", "Medium", "High"}}, 2};
  ui::SettingsStandardDropdowns dropdowns{&language, &realm, &quality};
  input::InputRegistry registry;
  ui::SettingsStandardContentView view{
      .context = 77,
      .clip = {-10000.0f, -10000.0f, 20000.0f, 20000.0f},
      .clock = {&host, Host::now}};

  Fixture() {
    for (const auto field : fields) {
      owner.set_label(field, "Label");
      owner.bind(field, {.value = true, .initialized = true});
    }
    owner.set_language_warning("Language warning");
    owner.set_auto_save_help("Help");
  }

  ~Fixture() { owner.release(registry); }

  ui::SettingsStandardContentMetrics measure(
      ui::SettingsTab tab = ui::SettingsTab::graphics,
      ui::SettingsInputFacts facts = {}, ui::SettingsInputMode mode = {}) {
    const auto metrics = owner.measure(
        {.tab = tab,
         .constraints = {{400.0f, 1000.0f}, {400.0f, 1000.0f}},
         .input_facts = facts,
         .input_mode = mode},
        dropdowns);
    assert(metrics);
    return *metrics;
  }

  ui::SettingsStandardContentResult paint(
      render::CanvasCommands& commands,
      const ui::SettingsStandardContentMetrics& metrics) {
    commands.reset();
    registry.clear_registrations();
    return owner.render(commands, registry, metrics, view, dropdowns);
  }
};

bool contains_text(std::span<const std::byte> commands, std::string_view text) {
  const auto needle = std::as_bytes(std::span(text.data(), text.size()));
  return std::search(commands.begin(), commands.end(), needle.begin(),
                     needle.end()) != commands.end();
}

bool has_field(const ui::SettingsStandardContentMetrics& metrics,
               ui::SettingField field) {
  return std::ranges::any_of(metrics.stack.content(), [field](const auto& cell) {
    return cell.field == field;
  });
}

void owns_text_and_retains_measurement() {
  Fixture fixture;
  std::string text(50, 'A');
  fixture.owner.set_label(ui::SettingField::screen_shake, text);
  const auto initial = fixture.measure();
  const auto calls = fixture.host.calls;
  text.assign("Changed");
  static render::CanvasCommands commands;
  fixture.paint(commands, initial);
  assert(contains_text(commands.command_bytes(), std::string(50, 'A')));
  assert(!contains_text(commands.command_bytes(), text));
  fixture.measure();
  assert(fixture.host.calls == calls + 1);
  const auto retained_calls = fixture.host.calls;
  fixture.measure();
  assert(fixture.host.calls == retained_calls);
  fixture.host.factor = 1.0;
  assert(fixture.measure().stack.size.minimum == initial.stack.size.minimum);
  fixture.owner.invalidate_measurements();
  assert(fixture.measure().stack.size.minimum.width >
         initial.stack.size.minimum.width);
  assert(!fixture.owner.measure({.tab = ui::SettingsTab::credits}));
}

void controls_branch_and_nested_help() {
  Fixture fixture;
  const auto desktop =
      fixture.measure(ui::SettingsTab::controls, {}, {true});
  assert(!has_field(desktop, ui::SettingField::touch_controls));
  assert(has_field(desktop, ui::SettingField::keyboard_movement));
  assert(has_field(desktop, ui::SettingField::movement_helper));
  assert(has_field(desktop, ui::SettingField::auto_search_petals));
  assert(!has_field(desktop, ui::SettingField::fixed_joystick));
  const auto touch =
      fixture.measure(ui::SettingsTab::controls, {true, true, 1}, {false});
  assert(!has_field(touch, ui::SettingField::touch_controls));
  assert(!has_field(touch, ui::SettingField::keyboard_movement));
  assert(!has_field(touch, ui::SettingField::movement_helper));
  assert(has_field(touch, ui::SettingField::fixed_joystick));
  static render::CanvasCommands commands;
  const auto result = fixture.paint(commands, touch);
  assert(result.checkbox_count == 4);
  assert(contains_text(commands.command_bytes(), "Help"));
  const auto& last = result.checkbox_regions().back();
  assert(last.field == ui::SettingField::auto_save_loadout);
  const float row_top = last.region[0].y - 8.5f;
  fixture.view.clip = {40.0f, row_top + 22.4f + 0.1f, 300.0f, 5.0f};
  fixture.paint(commands, touch);
  assert(contains_text(commands.command_bytes(), "Help"));
  assert(!contains_text(commands.command_bytes(), "Label"));
}

void animation_and_input_lifetime() {
  Fixture fixture;
  Store store{.value = true};
  fixture.owner.bind(ui::SettingField::show_damage_numbers, store.binding());
  const auto metrics = fixture.measure();
  static render::CanvasCommands commands;
  const auto initial = fixture.paint(commands, metrics);
  assert(initial.checkbox_count == 3);
  assert(store.reads == 1);
  auto& control = fixture.owner.control(ui::SettingField::show_damage_numbers);
  assert(control.animation.progress == 1.0f);
  assert(control.animation.timestamp == fixture.host.time);
  assert(fixture.registry.registration_count() == 3);
  store.value = false;
  fixture.host.time += 16.0;
  fixture.view.clip = {1000.0f, 1000.0f, 1.0f, 1.0f};
  fixture.paint(commands, metrics);
  assert(store.reads == 1);
  assert(control.animation.timestamp == 1000.0);
  assert(fixture.registry.registration_count() == 0);

  fixture.view.clip = {-10000.0f, -10000.0f, 20000.0f, 20000.0f};
  fixture.view.interactive = false;
  fixture.paint(commands, metrics);
  assert(store.reads == 2);
  assert(control.animation.progress > 0.0f &&
         control.animation.progress < 1.0f);
  assert(fixture.registry.registration_count() == 0);
  fixture.view.interactive = true;
  fixture.paint(commands, metrics);
  assert(fixture.registry.registration_count() == 3);
  const input::InputGeneration generation{37};
  assert(!fixture.owner.activate(
      ui::SettingField::show_damage_numbers, {{36}, true, 0}, generation));
  assert(fixture.owner.activate(
      ui::SettingField::show_damage_numbers, {generation, true, 0}, generation));
  assert(store.value);
  store.allowed = false;
  assert(!fixture.owner.activate(
      ui::SettingField::show_damage_numbers, {generation, true, 0}, generation));
  assert(store.value);
  assert(store.writes == 2);
  fixture.owner.release(fixture.registry);
  assert(fixture.registry.registration_count() == 0);
}

void input_clip_lifetime() {
  Fixture fixture;
  const auto metrics = fixture.measure();
  static render::CanvasCommands commands;
  const auto original = fixture.paint(commands, metrics);
  const auto& checkbox = original.checkbox_regions().front();
  auto& pointer = fixture.owner.control(checkbox.field).pointer;
  const auto region = checkbox.region;
  const auto equal_regions = [](const input::Rectangle& left,
                                const input::Rectangle& right) {
    return std::equal(left.begin(), left.end(), right.begin(),
                      [](input::Point a, input::Point b) {
                        return a.x == b.x && a.y == b.y;
                      });
  };
  const float middle_x = (region[0].x + region[2].x) * 0.5f;
  const float middle_y = (region[0].y + region[2].y) * 0.5f;
  fixture.view.input_clip =
      input::ScreenClip{middle_x, region[0].y, region[2].x, region[2].y};
  const auto clipped = fixture.paint(commands, metrics);
  assert(equal_regions(clipped.checkbox_regions().front().region, region));
  assert(pointer.clip);
  assert(pointer.region[0].x == middle_x);
  assert(pointer.region[2].x == region[2].x);
  assert(pointer.region[2].y == region[2].y);
  assert(!fixture.registry.dispatch_pointer(
      {.position = {region[0].x + 1.0f, middle_y}}, {41}));
  assert(fixture.registry.dispatch_pointer(
             {.position = {middle_x + 1.0f, middle_y}}, {41}) == pointer.id);
  assert(fixture.registry.dispatch_frame(
      {.position = {middle_x + 1.0f, middle_y}}));
  assert(fixture.registry.previous_registrations().size() == 3);
  fixture.owner.release(fixture.registry);
  assert(fixture.registry.previous_registrations().empty());
  assert(!fixture.registry.selected_target());

  fixture.view.input_clip.reset();
  fixture.paint(commands, metrics);
  assert(!pointer.clip);
  assert(equal_regions(pointer.region, region));
  assert(fixture.registry.dispatch_pointer(
             {.position = {region[0].x + 1.0f, middle_y}}, {42}) == pointer.id);

  fixture.view.input_clip =
      input::ScreenClip{middle_x, middle_y, middle_x, middle_y};
  fixture.paint(commands, metrics);
  assert(!fixture.registry.dispatch_pointer(
      {.position = {middle_x, middle_y}}, {43}));
}

void dropdown_composition_and_square_order() {
  Fixture fixture;
  fixture.view.dropdown_focus[static_cast<unsigned>(ui::SettingsDropdown::quality)] =
      ui::SettingsDropdownFocus::control;
  const auto metrics = fixture.measure();
  static render::CanvasCommands commands;
  const auto result = fixture.paint(commands, metrics);
  assert(result.dropdown_count == 1);
  assert(result.dropdown_anchors().front().kind == ui::SettingsDropdown::quality);
  assert(result.dropdown_anchors().front().anchor.allocated_width > 0.0f);
  assert(contains_text(commands.command_bytes(), "Quality"));
  assert(contains_text(commands.command_bytes(), "High"));
  commands.reset();
  ui::CheckboxCanvasState state;
  ui::render_checkbox_square(
      commands, state,
      {.context = 77,
       .pending_transform = input::Affine{1, 0, 0, 1, 10, 20}});
  const auto bytes = commands.command_bytes();
  assert(bytes[0] == std::byte{33});
  assert(bytes[9] == std::byte{45});
  assert(bytes[15] == std::byte{14});
  assert(bytes[20] == std::byte{6});
}

}  // namespace

int main() {
  owns_text_and_retains_measurement();
  controls_branch_and_nested_help();
  animation_and_input_lifetime();
  input_clip_lifetime();
  dropdown_composition_and_square_order();
}
