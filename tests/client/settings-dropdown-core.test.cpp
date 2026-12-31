#include "ui/settings_dropdown.hpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

using namespace florr::client;

namespace {

struct MetricsFixture {
  std::size_t calls{};
  double factor{0.5};
};

double text_width(void* context, std::string_view text, float font_size) noexcept {
  auto& fixture = *static_cast<MetricsFixture*>(context);
  ++fixture.calls;
  std::size_t codepoints{};
  for (const auto byte : text)
    if ((static_cast<unsigned char>(byte) & 0xc0) != 0x80) ++codepoints;
  return static_cast<double>(codepoints) * font_size * fixture.factor;
}

ui::SettingsDropdownLabels labels(std::string_view title) {
  return {title, "Automatic", {"Low", "Medium", "High"}};
}

void construction_and_labels() {
  MetricsFixture fixture;
  render::TextMeasurer measurer({&fixture, text_width, nullptr, nullptr, false, true});
  ui::SettingsDropdownOwner realm(measurer, ui::SettingsDropdown::realm,
                                  labels("Realm"), 0);
  assert(realm.options().size() == 4);
  assert(realm.options()[0].label.text() == "Automatic");
  assert(realm.options()[1].label.text() == "Juliett (US)");
  assert(std::get<ui::SettingsRealmChoice>(realm.options()[2].value).realm ==
         "vultr-frankfurt");
  assert(realm.state().selected == 0 && realm.state().hover == 0);
  assert(!realm.state().hover_initialized);
  assert(realm.sizing().height == 20.0f && realm.sizing().fill_width);
  assert(!realm.sizing().fit_options);

  ui::SettingsDropdownOwner quality(measurer, ui::SettingsDropdown::quality,
                                    labels("Quality"), 2);
  assert(quality.options().size() == 3 && quality.state().selected == 2);
  assert(std::get<ui::SettingsQuality>(quality.options()[1].value) ==
         ui::SettingsQuality::medium);
  ui::SettingsDropdownOwner language(measurer, ui::SettingsDropdown::language,
                                     labels("Language"), 0);
  assert(language.options().size() == 8);
  assert(std::get<ui::SettingsLanguageChoice>(language.options()[6].value).locale ==
         "ja_JP");
  for (const auto& option : language.options()) {
    assert(option.label.font_size() == 16.0f);
    assert(option.outline_ratio == 0.12f);
  }
  std::string title{"Translated"}, automatic{"Auto"};
  realm.set_labels({title, automatic, {}});
  title.clear();
  automatic.clear();
  assert(realm.label().text() == "Translated");
  assert(realm.options()[0].label.text() == "Auto");
  assert(realm.options()[1].label.text() == "Juliett (US)");
  quality.set_labels({"Qualite", {}, {"Basse", "Moyenne", "Haute"}});
  assert(quality.options()[1].label.text() == "Moyenne");
  assert(quality.state().selected == 2);
}

void measurement_and_caching() {
  MetricsFixture fixture;
  render::TextMeasurer measurer({&fixture, text_width, nullptr, nullptr, false, true});
  ui::SettingsDropdownOwner realm(measurer, ui::SettingsDropdown::realm,
                                  labels("Realm"), 0);
  auto row = realm.measure({{0.0f, 0.0f}, {400.0f, 600.0f}});
  assert(row.size.minimum == (ui::CheckboxExtent{51.0f, 22.399999618530273f}));
  assert(row.size.preferred == row.size.minimum);
  assert(row.size.maximum == row.size.minimum);
  assert(row.remaining_constraints.maximum ==
         (ui::CheckboxExtent{349.0f, 600.0f}));
  assert(row.cells[0].size.minimum.width == 46.0f);
  assert(row.cells[1].constraints.maximum.width == 354.0f);
  assert(row.cells[2].constraints.maximum.width == 349.0f);
  assert(row.cells[2].size.minimum == (ui::CheckboxExtent{0.0f, 20.0f}));
  assert(fixture.calls == 1);
  row = realm.measure({{400.0f, 0.0f}, {400.0f, 600.0f}});
  assert(row.size.minimum.width == 400.0f);
  assert(row.cells[2].size.minimum.width == 349.0f);
  assert(row.remaining_constraints.minimum.width == 0.0f);
  assert(fixture.calls == 1);

  realm.set_sizing({20.0f, false, false});
  row = realm.measure({{0.0f, 0.0f}, {400.0f, 600.0f}});
  assert(row.cells[2].size.minimum.width == 94.5f);
  assert(realm.options()[0].label.font_size() == 13.0f);
  assert(realm.options()[1].label.font_size() == 16.0f);
  assert(fixture.calls == 2);
  realm.measure({{0.0f, 0.0f}, {400.0f, 600.0f}});
  assert(fixture.calls == 2);
  realm.set_sizing({20.0f, false, true});
  row = realm.measure({{0.0f, 0.0f}, {400.0f, 600.0f}});
  assert(row.cells[2].size.minimum.width == 120.5f);
  assert(fixture.calls == 5);
  for (const auto& option : realm.options())
    assert(option.label.font_size() == 13.0f);

  realm.restore_state({std::numeric_limits<std::uint32_t>::max(), 0, false});
  realm.set_sizing({20.0f, false, false});
  row = realm.measure({{0.0f, -0.0f}, {400.0f, -10.0f}});
  assert(row.cells[2].size.minimum.width == 30.0f);
  assert(std::signbit(row.remaining_constraints.minimum.height));
  assert(row.remaining_constraints.maximum.height == -10.0f);
  realm.set_sizing({std::numeric_limits<float>::quiet_NaN(), false, true});
  row = realm.measure({{0.0f, 0.0f}, {400.0f, 600.0f}});
  assert(std::isnan(row.size.minimum.width));
  assert(row.size.minimum.height == 22.399999618530273f);
  assert(std::isnan(row.remaining_constraints.maximum.width));
}

void keyboard_and_focus() {
  MetricsFixture fixture;
  render::TextMeasurer measurer({&fixture, text_width});
  ui::SettingsDropdownOwner realm(measurer, ui::SettingsDropdown::realm,
                                  labels("Realm"), 0);
  const std::array own_focus{
      ui::SettingsDropdownFocus::control,
      ui::SettingsDropdownFocus::scroll_area,
      ui::SettingsDropdownFocus::horizontal_scroll_control,
      ui::SettingsDropdownFocus::vertical_scroll_control,
  };
  for (const auto focus : own_focus) {
    realm.restore_state({0, 2, false});
    assert(realm.advance_popup_keyboard(focus, true, false));
    assert(realm.state().selected == 0 && realm.state().hover == 3);
    assert(realm.state().hover_initialized);
    assert(realm.release_focus(focus) == ui::SettingsDropdownFocus::none);
    assert(realm.advance_popup_keyboard(focus, false, true));
    assert(realm.state().hover == 0 && realm.state().selected == 0);
    realm.restore_state({0, 2, false});
    realm.advance_popup_keyboard(focus, true, true);
    assert(realm.state().hover == 0);
    realm.restore_state({3, 2, false});
    realm.advance_popup_keyboard(focus, true, true);
    assert(realm.state().hover == 3 && realm.state().selected == 3);
  }
  realm.restore_state({2, 3, true});
  realm.advance_popup_keyboard(ui::SettingsDropdownFocus::control, false, false);
  assert(realm.state().hover == 3);
  realm.restore_state({2, std::numeric_limits<std::uint32_t>::max(), true});
  realm.advance_popup_keyboard(ui::SettingsDropdownFocus::control, false, true);
  assert(realm.state().hover == 0 && realm.state().selected == 2);
  realm.restore_state({100, 1, false});
  realm.advance_popup_keyboard(ui::SettingsDropdownFocus::control, false, false);
  assert(realm.state().hover == 0 && realm.state().selected == 100);
  for (const auto focus : {ui::SettingsDropdownFocus::none,
                           ui::SettingsDropdownFocus::unrelated}) {
    realm.restore_state({2, 3, false});
    assert(!realm.advance_popup_keyboard(focus, true, true));
    assert(realm.state().hover == 3 && !realm.state().hover_initialized);
    assert(realm.release_focus(focus) == focus);
  }
  assert(fixture.calls == 0);
}

void closed_and_row_paint() {
  MetricsFixture fixture;
  render::TextMeasurer measurer({&fixture, text_width, nullptr, nullptr, false, true});
  ui::SettingsDropdownOwner realm(measurer, ui::SettingsDropdown::realm,
                                  labels("Realm"), 0);
  static render::CanvasCommands commands;
  const ui::SettingsDropdownPaintContext initial{
      .canvas = 77,
      .transform = {0.75f, -0.25f, 0.4f, 1.5f, 12.3f, -7.7f}};
  auto context = initial;
  realm.render_closed(commands, context, {150.0f, 20.0f},
                      ui::SettingsDropdownFocus::none);
  assert(commands.command_size() > 0);
  assert(context.transform == initial.transform);
  assert(context.synchronized_transform == initial.synchronized_transform);
  assert(context.transform_pending == initial.transform_pending);
  assert(realm.state().selected == 0 && !realm.state().hover_initialized);
  const std::vector closed(commands.command_bytes().begin(),
                           commands.command_bytes().end());

  commands.clear();
  realm.render_closed(commands, context, {150.0f, 20.0f},
                      ui::SettingsDropdownFocus::unrelated);
  assert(std::equal(closed.begin(), closed.end(),
                    commands.command_bytes().begin(),
                    commands.command_bytes().end()));
  commands.clear();
  realm.render_closed(commands, context, {150.0f, 20.0f},
                      ui::SettingsDropdownFocus::control);
  assert(!std::equal(closed.begin(), closed.end(),
                     commands.command_bytes().begin(),
                     commands.command_bytes().end()));
  assert(context.transform == initial.transform);

  const auto metrics = realm.measure({{150.0f, 30.0f}, {150.0f, 30.0f}});
  context = {.canvas = 77};
  commands.clear();
  const auto anchor = realm.render_row(
      commands, context,
      {.metrics = metrics, .focus = ui::SettingsDropdownFocus::control});
  assert(anchor);
  assert(anchor->origin.x == 51.0f && anchor->origin.y == 0.0f);
  assert(anchor->scale.x == 1.0f && anchor->scale.y == 1.0f);
  assert(anchor->allocated_width == 99.0f);
  assert(context.transform == (input::Affine{1, 0, 0, 1, 0, 0}));
  assert(commands.command_size() > 0);

  commands.clear();
  const auto culled = realm.render_row(
      commands, context,
      {.metrics = metrics,
       .clip = ui::CheckboxClip{1000.0f, 1000.0f, 1.0f, 1.0f},
       .focus = ui::SettingsDropdownFocus::control});
  assert(!culled && commands.command_size() == 0);
  realm.restore_state({std::numeric_limits<std::uint32_t>::max(), 0, false});
  realm.render_closed(commands, context, {0.0f, -0.0f},
                      ui::SettingsDropdownFocus::control,
                      {.background_visible = false});
  assert(commands.command_size() > 0);
  assert(realm.state().selected == std::numeric_limits<std::uint32_t>::max());
}

double popup_now(void* context) noexcept {
  return *static_cast<const double*>(context);
}

bool popup_clip(void* context, input::Point point) noexcept {
  return input::contains(*static_cast<const input::Rectangle*>(context), point);
}

void popup_paint_and_selection() {
  MetricsFixture fixture;
  render::TextMeasurer measurer({&fixture, text_width, nullptr, nullptr, false, true});
  ui::SettingsDropdownOwner language(measurer, ui::SettingsDropdown::language,
                                     labels("Language"), 0);
  static render::CanvasCommands commands;
  ui::SettingsDropdownPopupRuntime runtime;
  const ui::SettingsDropdownPaintContext initial{
      .canvas = 77,
      .transform = {0.75f, -0.25f, 0.4f, 1.5f, 12.3f, -7.7f},
      .alpha = 0.37};
  auto context = initial;
  double now{1000};
  ui::SettingsDropdownPopupView view{
      .anchor = {{0, 0}, {1, 1}, 150},
      .focus = ui::SettingsDropdownFocus::control};
  view.scroll.current_input = true;
  view.scroll.elapsed_ms = 16;
  view.scroll.clock = {&now, popup_now};
  view.scrollbars.surface_pixels = {1280, 720};
  view.scrollbars.elapsed_ms = view.scroll.elapsed_ms;
  view.scrollbars.clock = view.scroll.clock;
  auto result = language.render_popup(commands, context, runtime, view);
  assert(result.geometry);
  assert(result.geometry->origin.x == 0 && result.geometry->origin.y == 20);
  assert(result.geometry->viewport ==
         (ui::CheckboxExtent{150, 90.70000457763672f}));
  assert(result.geometry->content ==
         (ui::CheckboxExtent{150, 155.8000030517578f}));
  assert(result.geometry->row_text_height == 15.600000381469727f);
  assert(runtime.motion.maximum_offset.y == 65.0999984741211f);
  assert(runtime.scrollbars.vertical.opacity > 0);
  assert(commands.command_size() > 0);
  assert(context.transform == initial.transform);
  assert(context.alpha == initial.alpha && context.transform_pending);
  const auto measured = fixture.calls;
  commands.clear();
  language.render_popup(commands, context, runtime, view);
  assert(fixture.calls == measured);

  const std::array mouse{ui::SettingsScrollPointerId{}};
  view.input.mouse = {10, 45};
  view.input.mouse_held = true;
  view.input.activated = mouse;
  language.restore_state({0, 0, false});
  result = language.render_popup(commands, context, runtime, view);
  assert(result.focus == ui::SettingsDropdownFocus::none);
  assert(language.state().selected == 1 && language.state().hover == 1);

  language.restore_state({0, 0, false});
  view.input.activated = {};
  result = language.render_popup(commands, context, runtime, view);
  assert(result.focus == ui::SettingsDropdownFocus::control);
  assert(language.state().selected == 0 && language.state().hover == 1);

  const std::array touches{
      ui::SettingsScrollPointer{{ui::SettingsScrollPointerId::Kind::touch, 5},
                                {-10, -10}},
      ui::SettingsScrollPointer{{ui::SettingsScrollPointerId::Kind::touch, 6},
                                {10, 65}}};
  const std::array touch_order{touches[0].id, touches[1].id};
  view.input.pointers = touches;
  view.input.activated = touch_order;
  language.restore_state({0, 0, false});
  result = language.render_popup(commands, context, runtime, view);
  assert(result.focus == ui::SettingsDropdownFocus::control);
  assert(language.state().selected == 0 && language.state().hover == 0);

  auto clip = input::rectangle({1, 0, 0, 1, 0, 0}, 0, 0, 150, 40);
  view.input.clip_context = &clip;
  view.input.inside_carried_clip = popup_clip;
  view.input.activated = mouse;
  language.restore_state({0, 0, false});
  result = language.render_popup(commands, context, runtime, view);
  assert(result.focus == ui::SettingsDropdownFocus::control);
  assert(language.state().selected == 0);

  view.input.inside_carried_clip = nullptr;
  view.input.mouse = {10, 120};
  language.restore_state({0, 0, false});
  result = language.render_popup(commands, context, runtime, view);
  assert(result.focus == ui::SettingsDropdownFocus::control);
  assert(language.state().selected == 0);
  view.input.activated = {};
  view.scroll.wheel_target = true;
  view.scroll.wheel_delta = 1;
  language.render_popup(commands, context, runtime, view);
  assert(runtime.motion.target.y == runtime.motion.maximum_offset.y);
  assert(runtime.motion.last_activity == now && runtime.motion.activity_pending);
  assert(runtime.motion.displayed.y > 0);

  view.focus = ui::SettingsDropdownFocus::none;
  const auto state = language.state();
  commands.clear();
  result = language.render_popup(commands, context, runtime, view);
  assert(!result.geometry && commands.command_size() == 0);
  assert(language.state().selected == state.selected);
  assert(context.transform == initial.transform);
}

void registry_control_focus_and_popup_activation() {
  MetricsFixture fixture;
  render::TextMeasurer measurer({&fixture, text_width});
  ui::SettingsDropdownOwner language(measurer, ui::SettingsDropdown::language,
                                     labels("Language"), 0);
  input::InputRegistry registry;
  input::PointerTarget control{.id = {1}, .accepts_focus = true};
  input::PointerTarget next{.id = {2}, .accepts_focus = true};
  ui::SettingsDropdownPopupRuntime runtime;
  runtime.target.id = {3};
  runtime.horizontal_target.id = {4};
  runtime.vertical_target.id = {5};
  const auto identity = input::Affine{1, 0, 0, 1, 0, 0};
  const auto register_controls = [&] {
    registry.register_target(control, input::rectangle(identity, 0, 0, 150, 20));
    registry.register_target(next, input::rectangle(identity, 200, 0, 150, 20));
  };
  register_controls();
  registry.dispatch_frame(
      {.position = {10, 10}, .primary_down = true, .primary_pressed = true});
  assert(language.advance_control(registry, control, runtime) ==
         ui::SettingsDropdownFocus::control);
  assert(runtime.expanded);
  language.restore_state({0, 2, true});
  register_controls();
  registry.dispatch_frame({}, {},
                          {.activation_pressed = true, .activation_held = true});
  assert(language.advance_control(registry, control, runtime) ==
         ui::SettingsDropdownFocus::none);
  assert(language.state().selected == 2);
  assert(registry.focused_target() == &next);

  static render::CanvasCommands commands;
  ui::SettingsDropdownPaintContext context{.canvas = 77};
  double now{1000};
  ui::SettingsDropdownPopupView view{
      .anchor = {{0, 0}, {1, 1}, 150},
      .focus = ui::SettingsDropdownFocus::control,
      .scroll = {.elapsed_ms = 16, .clock = {&now, popup_now}},
      .scrollbars = {.surface_pixels = {1280, 720},
                    .elapsed_ms = 16,
                    .clock = {&now, popup_now}},
      .registry = &registry,
      .input_clip = input::ScreenClip{0, 0, 150, 200}};
  language.restore_state({0, 0, false});
  registry.focus_target(&control);
  language.render_popup(commands, context, runtime, view);
  assert(runtime.target.accepts_wheel && runtime.target.accepts_focus);
  assert(runtime.vertical_target.accepts_focus);
  registry.dispatch_frame(
      {.position = {10, 45}, .primary_down = true, .primary_pressed = true});
  assert(registry.focused_target() == &runtime.target);
  view.focus = runtime.focus(registry, control);
  view.input.mouse = {10, 45};
  view.input.mouse_held = true;
  const auto result = language.render_popup(commands, context, runtime, view);
  assert(result.focus == ui::SettingsDropdownFocus::none);
  assert(language.state().selected == 1);
  runtime.release_focus(registry, control);
  assert(!registry.focused_target());
  runtime.release(registry);
  registry.forget_target(control);
  registry.forget_target(next);
  assert(registry.registration_count() == 0);
}

}  // namespace

int main() {
  construction_and_labels();
  measurement_and_caching();
  keyboard_and_focus();
  closed_and_row_paint();
  popup_paint_and_selection();
  registry_control_focus_and_popup_activation();
}
