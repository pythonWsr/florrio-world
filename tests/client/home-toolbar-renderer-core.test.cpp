#include "browser/home_toolbar_renderer.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <limits>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace {

using namespace florr::client;

class Reader {
 public:
  explicit Reader(std::span<const std::byte> bytes) : bytes_(bytes) {}

  template <class T>
  T read() {
    assert(bytes_.size() - position_ >= sizeof(T));
    T value;
    std::memcpy(&value, bytes_.data() + position_, sizeof(T));
    position_ += sizeof(T);
    return value;
  }
  std::string text() {
    std::string result;
    for (auto byte = read<std::uint8_t>(); byte; byte = read<std::uint8_t>()) {
      result += static_cast<char>(byte);
    }
    return result;
  }
  bool empty() const { return position_ == bytes_.size(); }

 private:
  std::span<const std::byte> bytes_;
  std::size_t position_{};
};

struct Command {
  std::uint8_t opcode{};
  std::uint32_t target{};
  std::uint32_t source{};
  std::uint32_t width{};
  std::uint32_t height{};
  std::uint8_t option{};
  std::array<std::uint8_t, 3> color{};
  std::array<float, 8> values{};
  std::size_t scalar_count{};
  std::string text;
};

std::vector<Command> decode(const render::CanvasCommands& commands) {
  Reader reader(commands.command_bytes());
  std::vector<Command> result;
  while (!reader.empty()) {
    Command value{
        .opcode = reader.read<std::uint8_t>(), .target = reader.read<std::uint32_t>(), .text = {}};
    switch (value.opcode) {
      case 0:
        value.width = reader.read<std::uint32_t>();
        value.height = reader.read<std::uint32_t>();
        value.option = reader.read<std::uint8_t>();
        break;
      case 2:
      case 43:
      case 44:
      case 45:
      case 50:
      case 52:
        value.option = reader.read<std::uint8_t>();
        break;
      case 10:
        value.source = reader.read<std::uint32_t>();
        value.option = reader.read<std::uint8_t>();
        break;
      case 21:
      case 22:
        for (auto& channel : value.color) {
          channel = reader.read<std::uint8_t>();
        }
        break;
      case 25:
      case 33:
      case 42:
      case 46:
        value.scalar_count = 1;
        break;
      case 34:
        value.source = reader.read<std::uint32_t>();
        value.scalar_count = 2;
        break;
      case 36:
        value.source = reader.read<std::uint32_t>();
        value.scalar_count = 8;
        break;
      case 40:
      case 41:
        value.values[0] = reader.read<float>();
        value.values[1] = reader.read<float>();
        value.text = reader.text();
        break;
      case 63:
      case 64:
      case 26:
      case 27:
        value.scalar_count = 2;
        break;
      case 19:
      case 28:
      case 68:
        value.scalar_count = 4;
        break;
      case 6:
      case 69:
        value.scalar_count = 6;
        break;
      case 30:
        value.scalar_count = 8;
        break;
      case 31:
      case 32:
        value.scalar_count = value.opcode == 31 ? 5 : 7;
        for (std::size_t index = 0; index < value.scalar_count; ++index) {
          value.values[index] = reader.read<float>();
        }
        value.option = reader.read<std::uint8_t>();
        result.push_back(std::move(value));
        continue;
      case 1:
      case 3:
      case 4:
      case 8:
      case 9:
      case 14:
      case 15:
      case 17:
      case 61:
      case 62:
      case 70:
        break;
      default:
        assert(false && "Unexpected toolbar command");
    }
    for (std::size_t index = 0; index < value.scalar_count; ++index) {
      value.values[index] = reader.read<float>();
    }
    result.push_back(std::move(value));
  }
  return result;
}

std::vector<Command> select(std::span<const Command> commands, std::uint8_t opcode) {
  std::vector<Command> result;
  std::copy_if(commands.begin(), commands.end(), std::back_inserter(result),
               [opcode](const auto& value) { return value.opcode == opcode; });
  return result;
}

void same_matrix(const Command& command, const input::Affine& matrix) {
  assert(command.opcode == 6);
  for (std::size_t index = 0; index < matrix.size(); ++index) {
    assert(std::bit_cast<std::uint32_t>(command.values[index]) ==
           std::bit_cast<std::uint32_t>(matrix[index]));
  }
}

struct MeasureHost {
  std::vector<std::string> measured;
  std::size_t bounds_calls{};
  double result{32.125};

  render::TextMeasurementHost callbacks() {
    return {.context = this,
            .width =
                [](void* context, std::string_view text, float font_size) noexcept {
                  auto& host = *static_cast<MeasureHost*>(context);
                  assert(font_size == 16.0f);
                  host.measured.emplace_back(text);
                  return host.result;
                },
            .font_bounds =
                [](void* context, float font_size) noexcept {
                  auto& host = *static_cast<MeasureHost*>(context);
                  assert(font_size == 16.0f);
                  ++host.bounds_calls;
                  return render::FontBounds{-13.0f, 3.0f};
                },
            .native_font_bounds = true,
            .cache_measurements = false};
  }
};

struct Fixture {
  MeasureHost host;
  render::TextMeasurer measurer{host.callbacks()};
  core::LocalizationCatalog catalog;
  browser::HomeToolbarRenderer renderer{measurer, catalog};
  std::unique_ptr<render::CanvasCommands> commands{std::make_unique<render::CanvasCommands>()};
  ui::ButtonView button{.context = 41, .width = 60, .height = 60};
  const ui::UiViewport viewport{{800, 600}, {400, 300}, 2.0f};

  Fixture() {
    for (const auto& descriptor : ui::home_toolbar_descriptors()) {
      const auto text =
          std::string(descriptor.title_key) + "=T" + std::to_string(descriptor.slot) + "\n";
      const auto report = catalog.load("en_US", "toolbar.txt", text);
      assert(report.loaded == 1 && report.invalid == 0);
    }
  }

  browser::HomeToolbarIconInput input(std::size_t slot, bool hover = false,
                                      double delta_ms = 16.0) {
    return {ui::home_toolbar_descriptors()[slot], button, {}, 0.125f, 0.0f, delta_ms, hover};
  }

  std::vector<Command> draw(std::size_t slot) {
    commands->clear();
    assert(renderer.draw_icon(*commands, input(slot)));
    return decode(*commands);
  }
};

void cached_icons_reuse_original_geometry_and_dimensions() {
  Fixture fixture;
  constexpr std::array<std::size_t, 7> slots{0, 1, 2, 4, 5, 6, 9};
  constexpr std::array<float, 7> scales{40, 40, 40, 50, 84, 51, 40};
  constexpr std::array<std::size_t, 7> path_sizes{54, 37, 78, 18, 59, 26, 83};
  for (std::size_t index = 0; index < slots.size(); ++index) {
    const auto commands = fixture.draw(slots[index]);
    assert(select(commands, 0).size() == 1);
    assert(select(commands, 61).size() == 1);
    assert(select(commands, 10).size() == 1);
    assert(select(commands, 10)[0].option == 1);
    const auto geometry_count =
        std::count_if(commands.begin(), commands.end(), [](const auto& value) {
          return value.opcode == 63 || value.opcode == 64 || value.opcode == 68 ||
                 value.opcode == 69 || value.opcode == 70;
        });
    assert(static_cast<std::size_t>(geometry_count) == path_sizes[index]);
    const auto images = select(commands, 36);
    assert(images.size() == 1 && images[0].target == 41);
    assert(images[0].values[6] == 512 && images[0].values[7] == 512);
    assert(select(commands, 40).empty());
    const auto matrices = select(commands, 6);
    assert(matrices.size() == 2);
    const auto scale = scales[index];
    same_matrix(matrices.back(), {scale / 512, 0, 0, scale / 512, -scale / 2, -scale / 2});
    for (const auto& alpha : select(commands, 25)) {
      assert(alpha.target != 41);
    }
    const auto repeated = fixture.draw(slots[index]);
    assert(select(repeated, 0).empty());
    assert(select(repeated, 61).empty());
    assert(select(repeated, 36).size() == 1);
  }
  fixture.button.width = 17;
  const auto fixed_top = select(fixture.draw(0), 6);
  same_matrix(fixed_top.back(), {40.0f / 512, 0, 0, 40.0f / 512, -20, -20});
}

void direct_paths_are_materialized_once() {
  Fixture fixture;
  constexpr std::array<std::size_t, 3> slots{8, 10, 11};
  constexpr std::array<std::size_t, 3> sizes{13, 44, 21};
  const float qq_scale = 40.0f * 0x1.a73494p-12f;
  const std::array<input::Affine, 3> transforms{
      {{22.0f / 256, 0, 0, 22.0f / 256, -22, -22},
       {0.5070422291755676f, 0, 0, 0.5070422291755676f, -18, -13.9436616897583f},
       {qq_scale, 0, 0, qq_scale, qq_scale * -0x1.05dp+10f, qq_scale * -0x1.35b666p+10f}}};
  for (std::size_t index = 0; index < slots.size(); ++index) {
    const auto commands = fixture.draw(slots[index]);
    assert(select(commands, 0).empty() && select(commands, 36).empty());
    assert(select(commands, 61).size() == 1);
    const auto fills = select(commands, 10);
    assert(fills.size() == 1 && fills[0].target == 41 && fills[0].option == 1);
    const auto geometry_count =
        std::count_if(commands.begin(), commands.end(),
                      [](const auto& value) { return value.opcode >= 63 && value.opcode <= 70; });
    assert(static_cast<std::size_t>(geometry_count) == sizes[index]);
    same_matrix(select(commands, 6)[0], transforms[index]);
    const auto reused = fixture.draw(slots[index]);
    assert(select(reused, 61).empty());
    assert(reused.size() == 3);
  }
}

void discord_geometry_fingerprint() {
  Fixture fixture;
  const auto commands = fixture.draw(10);
  std::uint64_t fingerprint = 0xcbf29ce484222325ull;
  const auto mix = [&fingerprint](std::uint8_t byte) {
    fingerprint ^= byte;
    fingerprint *= 0x100000001b3ull;
  };
  for (const auto& command : commands) {
    if (command.opcode < 63 || command.opcode > 70) {
      continue;
    }
    mix(command.opcode);
    for (std::size_t index = 0; index < command.scalar_count; ++index) {
      const auto bits = std::bit_cast<std::uint32_t>(command.values[index]);
      for (std::size_t byte = 0; byte < 4; ++byte) {
        mix(static_cast<std::uint8_t>(bits >> (byte * 8)));
      }
    }
  }
  assert(fingerprint == 0x34f527628bbda68dull);
}

void settings_animation_and_color() {
  Fixture fixture;
  ui::SettingsIconState expected_state;
  auto expected = std::make_unique<render::CanvasCommands>();
  for (const auto hovered : {true, true, false}) {
    fixture.commands->clear();
    expected->clear();
    ui::ToolbarIconContext context{.id = 41, .matrix_dirty = true};
    ui::render_settings_toolbar_icon(*expected, context, expected_state,
                                     {.size = 60, .delta_ms = 250, .hovered = hovered});
    fixture.renderer.draw_icon(*fixture.commands, fixture.input(3, hovered, 250));
    const auto actual_bytes = fixture.commands->command_bytes();
    const auto expected_bytes = expected->command_bytes();
    assert(std::equal(actual_bytes.begin(), actual_bytes.end(), expected_bytes.begin(),
                      expected_bytes.end()));
  }
  fixture.commands->clear();
  auto invalid = ui::home_toolbar_descriptors()[3];
  invalid.slot = 12;
  assert(!fixture.renderer.draw_icon(*fixture.commands, {invalid, fixture.button}));
  assert(fixture.commands->command_size() == 0);
  fixture.renderer.set_color_state({.tint = {12, 34, 56}, .tint_strength = 255});
  assert((select(fixture.draw(8), 21)[0].color == std::array<std::uint8_t, 3>{12, 34, 56}));
}

std::uint64_t path_fingerprint(std::span<const Command> commands) {
  std::uint64_t result = 0xcbf29ce484222325ull;
  const auto mix = [&result](std::uint8_t value) {
    result ^= value;
    result *= 0x100000001b3ull;
  };
  for (const auto& command : commands) {
    if (command.opcode < 63 || command.opcode > 70) {
      continue;
    }
    mix(command.opcode);
    for (std::size_t index = 0; index < command.scalar_count; ++index) {
      const auto bits = std::bit_cast<std::uint32_t>(command.values[index]);
      for (std::size_t byte = 0; byte < 4; ++byte) {
        mix(static_cast<std::uint8_t>(bits >> (byte * 8)));
      }
    }
  }
  return result;
}

void gallery_composition_density_color_and_lifecycle() {
  Fixture fixture;
  const auto commands = fixture.draw(7);
  const auto surfaces = select(commands, 0);
  assert(surfaces.size() == 1 && surfaces[0].width == 61 && surfaces[0].height == 61 &&
         surfaces[0].option == 3);
  assert(path_fingerprint(commands) == 0x4bdd5df9cbd70c43ull);
  const auto matrices = select(commands, 6);
  assert(matrices.size() == 2);
  same_matrix(matrices[0], {0.4242640733718872f, -0.4242640733718872f, 0.4242640733718872f,
                            0.4242640733718872f, 28.302946090698242f, 31.697057723999023f});
  same_matrix(matrices[1], {0.5454545617103577f, 0, 0, 0.5454545617103577f, 0, 0});
  assert(select(commands, 10)[0].option == 0);
  assert(select(commands, 31).size() == 2 && select(commands, 32).size() == 1);
  assert(select(commands, 9).size() == 4);
  assert(select(commands, 28).size() == 2);
  const auto copied = select(commands, 36);
  assert(copied.size() == 1);
  assert((copied[0].values == std::array<float, 8>{0, 0, 60.000003814697266f, 60.000003814697266f,
                                                   -50, -50, 100, 100}));
  assert(fixture.draw(7).size() == 2);
  fixture.button.width = 58;
  assert(fixture.draw(7).size() == 2);
  fixture.button.width = 120;
  const auto denser = fixture.draw(7);
  assert(select(denser, 0).size() == 1);
  assert(select(denser, 61).empty());
  fixture.renderer.set_color_state({.grayscale = true});
  const auto gray = fixture.draw(7);
  assert(select(gray, 0).size() == 1);
  assert(select(gray, 61).empty());
  assert((select(gray, 21)[0].color == std::array<std::uint8_t, 3>{254, 254, 254}));
  fixture.renderer.set_color_state({.grayscale = true, .tint = {20, 40, 60}, .tint_strength = 128});
  const auto tinted = fixture.draw(7);
  assert(select(tinted, 0).size() == 1 && select(tinted, 1).size() == 1);
  assert(select(tinted, 50)[0].option == 2);
  assert(select(tinted, 19).size() == 1);
  fixture.renderer.set_color_state({});
  fixture.renderer.invalidate_surface(surfaces[0].target);
  fixture.button.width = 60;
  const auto invalidated = fixture.draw(7);
  assert(select(invalidated, 0).size() == 1 && select(invalidated, 61).empty());
  fixture.commands->clear();
  fixture.renderer.release(*fixture.commands);
  const auto released = decode(*fixture.commands);
  assert(select(released, 1).size() == 3 && select(released, 62).size() == 1);
  fixture.renderer.reset();
  fixture.commands->reset();
  fixture.button.width = 0;
  assert(fixture.draw(7).empty());
}

void resource_release_reset_and_invalidation() {
  Fixture fixture;
  fixture.draw(0);
  fixture.commands->clear();
  fixture.renderer.invalidate_surface(1);
  const auto replacement = fixture.draw(0);
  assert(select(replacement, 0).size() == 1);
  assert(select(replacement, 61).empty());
  fixture.draw(3);
  fixture.draw(8);
  fixture.draw(10);
  fixture.draw(11);
  fixture.commands->clear();
  fixture.renderer.release(*fixture.commands);
  const auto released = decode(*fixture.commands);
  assert(select(released, 1).size() == 1);
  assert(select(released, 62).size() == 5);
  fixture.commands->clear();
  fixture.renderer.release(*fixture.commands);
  assert(fixture.commands->command_size() == 0);
  assert(select(fixture.draw(10), 61).size() == 1);
  fixture.renderer.queue_tooltip(fixture.input(3), {0, 0}, 1);
  fixture.renderer.reset();
  fixture.commands->reset();
  assert(fixture.renderer.pending_tooltips() == 0);
  assert(select(fixture.draw(10), 61)[0].target == 1);
}

std::vector<Command> tooltip(Fixture& fixture, std::size_t slot, input::Point offset = {0, 0},
                             float alpha = 1) {
  fixture.commands->clear();
  fixture.renderer.queue_tooltip(fixture.input(slot), offset, alpha);
  assert(fixture.commands->command_size() == 0);
  fixture.renderer.flush_tooltips(*fixture.commands, fixture.viewport);
  assert(fixture.renderer.pending_tooltips() == 0);
  return decode(*fixture.commands);
}

void tooltip_style_anchor_clamp_and_order() {
  Fixture fixture;
  fixture.button.transform = {2, 0, 0, 2, 200, 100};
  const auto commands = tooltip(fixture, 3, {5, 7}, 0.6f);
  const auto boxes = select(commands, 30);
  assert(boxes.size() == 1);
  const float height = static_cast<float>(16.0 * 1.4);
  const std::array<float, 8> expected{
      105 - 32.125f / 2 - 7, 57 - 7, 32.125f + 14, height + 11, 5, 5, 5, 5};
  assert(boxes[0].values == expected);
  const auto alphas = select(commands, 25);
  assert(alphas.size() == 2);
  assert(alphas[0].values[0] == 0.3f && alphas[1].values[0] == 0.6f);
  same_matrix(select(commands, 6)[0], {2, 0, 0, 2, 0, 0});
  assert(select(commands, 40)[0].text == "T3");
  assert(select(commands, 41)[0].text == "T3");
  assert(select(commands, 42)[0].values[0] == 16);
  assert(commands.front().opcode == 3 && commands.back().opcode == 4);
  // Font-center layout, outline and fill each request uncached bounds.
  assert(fixture.host.bounds_calls == 3);
  assert(!fixture.host.measured.empty());
  assert(std::all_of(fixture.host.measured.begin(), fixture.host.measured.end(),
                     [](const auto& text) { return text == "T3"; }));
  (void)tooltip(fixture, 3, {5, 7}, 0.6f);
  assert(fixture.host.bounds_calls == 6);

  fixture.button.transform = {2, 0, 0, 2, 200, 100};
  const auto side = select(tooltip(fixture, 0), 30)[0];
  assert(side.values[0] == 100 - 7);
  assert(side.values[1] == 50 - height / 2 - 7);
  fixture.button.transform[4] = -100;
  fixture.button.transform[5] = -100;
  const auto low = select(tooltip(fixture, 3), 30)[0];
  assert(low.values[0] == 5 && low.values[1] == 5);
  fixture.button.transform[4] = 2000;
  fixture.button.transform[5] = 2000;
  const auto high = select(tooltip(fixture, 3), 30)[0];
  assert(high.values[0] == 400 - 2 - 32.125f - 7);
  assert(high.values[1] == 300 + 1 - height - 7);

  fixture.commands->clear();
  fixture.renderer.queue_tooltip(fixture.input(3), {0, 0}, 1);
  fixture.renderer.queue_tooltip(fixture.input(4), {0, 0}, 1);
  fixture.commands->fill_rect(41, {1, 2, 3, 4});
  fixture.renderer.flush_tooltips(*fixture.commands, fixture.viewport);
  const auto ordered = decode(*fixture.commands);
  assert(ordered.front().opcode == 19);
  const auto texts = select(ordered, 40);
  assert(texts.size() == 2 && texts[0].text == "T3" && texts[1].text == "T4");
}

void tooltip_threshold_capacity_and_alpha() {
  Fixture fixture;
  for (const auto value : {-1.0f, 0.0f, 0.0001f}) {
    fixture.renderer.queue_tooltip(fixture.input(3), {0, 0}, value);
    assert(fixture.renderer.pending_tooltips() == 0);
  }
  const auto accepted = std::nextafter(0.0001f, 1.0f);
  fixture.renderer.queue_tooltip(fixture.input(3), {0, 0}, accepted);
  assert(fixture.renderer.pending_tooltips() == 1);
  for (std::size_t index = 0; index < 40; ++index) {
    fixture.renderer.queue_tooltip(fixture.input(3), {0, 0}, 1);
  }
  assert(fixture.renderer.pending_tooltips() == 32);
  fixture.renderer.flush_tooltips(*fixture.commands, fixture.viewport);
  assert(select(decode(*fixture.commands), 30).size() == 32);
  const auto bright = select(tooltip(fixture, 3, {0, 0}, 4), 25);
  assert(bright.size() == 2 && bright[0].values[0] == 1 && bright[1].values[0] == 1);
  const auto unordered =
      select(tooltip(fixture, 3, {0, 0}, std::numeric_limits<float>::quiet_NaN()), 25);
  assert(unordered.size() == 2 && std::isnan(unordered[0].values[0]) &&
         std::isnan(unordered[1].values[0]));
}

struct Strategy {
  std::string text{"<c>first</c>\nline"};
  std::size_t calls{};
  bool touch{};
};

core::TranslationResult craft_title(void* context, const core::LocalizationCatalog&,
                                    const core::TranslationContext& translation) {
  auto& strategy = *static_cast<Strategy*>(context);
  ++strategy.calls;
  strategy.touch = translation.touch_input;
  return {.text = strategy.text};
}

void title_cache_craft_dirty_and_translation_failure() {
  Fixture fixture;
  fixture.renderer.queue_tooltip(fixture.input(3), {0, 0}, 0);
  fixture.catalog.load("en_US", "updated.txt", "UI/Settings/Title=new\n");
  assert(select(tooltip(fixture, 3), 40)[0].text == "T3");
  fixture.renderer.reset();
  fixture.commands->reset();
  assert(select(tooltip(fixture, 3), 40)[0].text == "new");

  Strategy strategy;
  fixture.renderer.craft_title_strategy() = {.context = &strategy, .provider = craft_title};
  fixture.renderer.set_translation({.touch_input = true});
  assert(select(tooltip(fixture, 0), 40)[0].text == strategy.text);
  assert(strategy.calls == 1 && strategy.touch);
  strategy.text = "updated";
  assert(select(tooltip(fixture, 0), 40)[0].text == "<c>first</c>\nline");
  assert(strategy.calls == 1);
  fixture.renderer.craft_title_strategy().dirty = true;
  assert(select(tooltip(fixture, 0), 40)[0].text == "updated");
  assert(strategy.calls == 2);
  fixture.renderer.craft_title_strategy().provider = nullptr;
  fixture.renderer.craft_title_strategy().dirty = true;
  assert(tooltip(fixture, 0).empty());
  fixture.catalog.reset();
  fixture.renderer.reset();
  fixture.commands->reset();
  assert(tooltip(fixture, 3).empty());
}

bool has_color(std::span<const Command> commands,
               std::array<std::uint8_t, 3> color) {
  return std::any_of(commands.begin(), commands.end(),
                     [color](const auto& command) {
                       return command.color == color;
                     });
}

Command reminder_matrix(const std::vector<Command>& commands) {
  const auto matrices = select(commands, 6);
  assert(matrices.size() >= 2);
  return matrices.back();
}

void account_reminder_typed_gates_animation_and_lifecycle() {
  Fixture fixture;
  fixture.renderer.set_account_reminder(
      browser::AccountReminderInput{.now_ms = 0.0, .delta_ms = 0.0});
  assert(select(fixture.draw(4), 40).empty());

  const auto report =
      fixture.catalog.load("en_US", "reminder.txt",
                           "UI/Login/Reminder=Link your account to save progress\n");
  assert(report.loaded == 1 && report.invalid == 0);

  const auto first = fixture.draw(4);
  const auto first_text = select(first, 40);
  assert(first_text.size() == 1 &&
         first_text.front().text == "Link your account to save progress");
  assert(has_color(first, {255, 255, 255}));

  for (const auto input : {
           browser::AccountReminderInput{.current_scene_flag = true},
           browser::AccountReminderInput{.tutorial_active = true},
           browser::AccountReminderInput{.oauth2_data_available = true},
       }) {
    fixture.renderer.set_account_reminder(input);
    assert(select(fixture.draw(4), 40).empty());
  }

  fixture.renderer.set_account_reminder(
      browser::AccountReminderInput{.now_ms = 0.0, .delta_ms = 62.5});
  const auto rotated = fixture.draw(4);
  const auto first_matrix = reminder_matrix(first);
  const auto rotated_matrix = reminder_matrix(rotated);
  assert(first_matrix.values != rotated_matrix.values);

  fixture.renderer.set_account_reminder(
      browser::AccountReminderInput{.now_ms = 0.0, .delta_ms = 1000.0});
  const auto clamped = fixture.draw(4);
  fixture.renderer.set_account_reminder(
      browser::AccountReminderInput{.now_ms = 0.0, .delta_ms = 1000.0});
  const auto clamped_again = fixture.draw(4);
  assert(reminder_matrix(clamped).values == reminder_matrix(clamped_again).values);

  fixture.renderer.set_account_reminder(
      browser::AccountReminderInput{.profile_level = 26, .now_ms = 0.0});
  const auto red = fixture.draw(4);
  assert(has_color(red, {255, 51, 51}));
  fixture.renderer.set_account_reminder(
      browser::AccountReminderInput{.profile_level = 25, .now_ms = 0.0});
  const auto white = fixture.draw(4);
  assert(has_color(white, {255, 255, 255}));

  Fixture reset_fixture;
  reset_fixture.catalog.load("en_US", "reminder.txt",
                             "UI/Login/Reminder=Link your account to save progress\n");
  reset_fixture.renderer.set_account_reminder(
      browser::AccountReminderInput{.now_ms = 0.0, .delta_ms = 62.5});
  const auto before_reset = reset_fixture.draw(4);
  reset_fixture.renderer.set_account_reminder(
      browser::AccountReminderInput{.now_ms = 4000.0});
  const auto at_boundary = reset_fixture.draw(4);
  assert(reminder_matrix(before_reset).values == reminder_matrix(at_boundary).values);
  reset_fixture.renderer.set_account_reminder(
      browser::AccountReminderInput{.now_ms = 4000.1});
  const auto after_reset = reset_fixture.draw(4);
  assert(reminder_matrix(before_reset).values != reminder_matrix(after_reset).values);

  reset_fixture.renderer.reset();
  reset_fixture.commands->reset();
  reset_fixture.renderer.set_account_reminder(
      browser::AccountReminderInput{.now_ms = 0.0});
  assert(select(reset_fixture.draw(4), 40).size() == 1);
}

}  // namespace

int main() {
  cached_icons_reuse_original_geometry_and_dimensions();
  direct_paths_are_materialized_once();
  discord_geometry_fingerprint();
  settings_animation_and_color();
  gallery_composition_density_color_and_lifecycle();
  resource_release_reset_and_invalidation();
  tooltip_style_anchor_clamp_and_order();
  tooltip_threshold_capacity_and_alpha();
  title_cache_craft_dirty_and_translation_failure();
  account_reminder_typed_gates_animation_and_lifecycle();
  std::cout << "home toolbar renderer core tests passed\n";
}
