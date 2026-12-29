#include "ui/settings_chrome.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace {
using namespace florr::client;

struct Reader {
  std::span<const std::byte> remaining;

  template <class Value>
  Value take() {
    assert(remaining.size() >= sizeof(Value));
    std::array<std::byte, sizeof(Value)> bytes{};
    std::copy_n(remaining.begin(), bytes.size(), bytes.begin());
    remaining = remaining.subspan(bytes.size());
    return std::bit_cast<Value>(bytes);
  }

  void floats(unsigned count) {
    for (unsigned index = 0; index < count; ++index) (void)take<float>();
  }

  std::string text() {
    std::string value;
    for (;;) {
      const auto next = take<char>();
      if (!next) return value;
      value.push_back(next);
    }
  }
};

struct TextDraw {
  std::string text;
  float font_size{};
};

struct Decoded {
  std::vector<TextDraw> text;
  unsigned paths_created{};
  unsigned paths_released{};
  unsigned paths_filled{};
  unsigned rounded_rectangles{};
  unsigned backdrops{};
};

Decoded decode(const render::CanvasCommands& commands) {
  Reader reader{commands.command_bytes()};
  float font_size{};
  Decoded result;
  while (!reader.remaining.empty()) {
    const auto opcode = reader.take<std::uint8_t>();
    (void)reader.take<std::uint32_t>();
    switch (opcode) {
      case 3:
      case 4:
      case 8:
      case 14:
      case 70: break;
      case 6: reader.floats(6); break;
      case 10:
        (void)reader.take<std::uint32_t>();
        assert(reader.take<std::uint8_t>() == 1);
        ++result.paths_filled;
        break;
      case 19:
        reader.floats(4);
        ++result.backdrops;
        break;
      case 21:
      case 22:
        for (unsigned index = 0; index < 3; ++index)
          (void)reader.take<std::uint8_t>();
        break;
      case 30:
        reader.floats(8);
        ++result.rounded_rectangles;
        break;
      case 33: reader.floats(1); break;
      case 40:
      case 41: {
        reader.floats(2);
        auto text = reader.text();
        if (opcode == 40)
          result.text.push_back({std::move(text), font_size});
        break;
      }
      case 42: font_size = reader.take<float>(); break;
      case 43:
      case 44:
      case 45: (void)reader.take<std::uint8_t>(); break;
      case 61: ++result.paths_created; break;
      case 62: ++result.paths_released; break;
      case 63:
      case 64: reader.floats(2); break;
      case 68: reader.floats(4); break;
      default: assert(false && "Unexpected Settings chrome command");
    }
  }
  return result;
}

struct Fixture {
  render::TextMeasurer measurer{
      {nullptr, [](void*, std::string_view text, float size) noexcept {
         return static_cast<double>(text.size()) * size * 0.5;
       }, nullptr, nullptr, false, true}};
  ui::SettingsChrome chrome{measurer};
  input::InputRegistry registry;
  std::unique_ptr<render::CanvasCommands> commands{
      std::make_unique<render::CanvasCommands>()};
  ui::SettingsChromeView view{
      .surface = 77, .tab_color = {65, 97, 130},
      .backdrop_color = {65, 97, 130}, .interactive = true};
  bool touch{};

  Fixture() {
    chrome.set_labels("Settings", {"Game", "Graphics", "Controls", "Credits"});
  }

  ~Fixture() {
    commands->clear();
    chrome.release(*commands, registry);
  }

  Decoded paint() {
    commands->clear();
    registry.clear_registrations();
    (void)chrome.measure({{640.0f, 608.0f}, {640.0f, 608.0f}}, touch);
    chrome.render(*commands, registry, view);
    return decode(*commands);
  }

  input::Point transform(input::Point point) const {
    const auto& matrix = view.transform;
    return {matrix[0] * point.x + matrix[2] * point.y + matrix[4],
            matrix[1] * point.x + matrix[3] * point.y + matrix[5]};
  }

  input::Point tab_center(unsigned index) const {
    const auto origin = chrome.metrics().first_tab_origin;
    return transform({origin.x + 110.0f * static_cast<float>(index) + 50.0f,
                      origin.y + 15.0f});
  }

  input::Point close_center() const {
    const auto& metrics = chrome.metrics();
    return transform({metrics.close_origin.x + metrics.close_side * 0.5f,
                      metrics.close_origin.y + metrics.close_side * 0.5f});
  }

  void press(input::Point point, input::InputTargetId id) {
    assert(registry.dispatch_frame({.position = point, .primary_down = true,
                                    .primary_pressed = true}));
    assert(registry.selected_target() == id);
    (void)paint();
  }

  void release(input::Point point) {
    assert(registry.dispatch_frame({.position = point,
                                    .primary_released = true}));
    (void)paint();
  }
};

void measurements_and_owned_labels() {
  Fixture fixture;
  std::string title = "Settings", game = "Game";
  fixture.chrome.set_labels(title, {game, "Graphics", "Controls", "Credits"});
  title.assign("changed");
  game.assign("changed");
  const auto first = fixture.paint();
  const auto& metrics = fixture.chrome.metrics();
  assert(metrics.size.minimum.width == 640.0f);
  assert(metrics.size.minimum.height == 108.5999984741211f);
  assert(metrics.size.preferred.height == metrics.size.minimum.height);
  assert(metrics.size.maximum.height == metrics.size.minimum.height);
  assert(metrics.close_side == 25.0f);
  assert(metrics.close_origin.x == 601.0f);
  assert(metrics.title_origin.x == 267.0f);
  assert(metrics.first_tab_origin.x == 105.0f);
  assert(metrics.tabs_backdrop.width == 640.0f);
  assert(metrics.tabs_backdrop.height == 50.0f);
  assert(first.text.size() == 5);
  assert(first.text[0].text == "Settings" && first.text[0].font_size == 24.0f);
  assert(first.text[1].text == "Game" && first.text[1].font_size == 16.0f);
  assert(first.rounded_rectangles == 10 && first.backdrops == 1);
  assert(fixture.registry.registration_count() == 5);

  fixture.touch = true;
  (void)fixture.paint();
  assert(fixture.chrome.metrics().size.minimum.height == 125.0f);
  assert(fixture.chrome.metrics().close_side == 50.0f);
  assert(fixture.chrome.metrics().close_origin.x == 576.0f);

  fixture.chrome.set_labels("Preferences", {"Play", "Display", "Input", "About"});
  const auto refreshed = fixture.paint();
  assert(refreshed.text[0].text == "Preferences");
  assert(refreshed.text[4].text == "About");
}

void tab_requests_commit_after_render() {
  for (const bool touch : {false, true}) {
    Fixture fixture;
    fixture.touch = touch;
    fixture.view.transform = {1.5f, 0.25f, -0.25f, 1.5f, 10.0f, 20.0f};
    (void)fixture.paint();
    assert(fixture.chrome.selected_tab() == ui::SettingsTab::game);
    assert(!fixture.chrome.commit_tab_selection());
    for (unsigned index = 1; index < 4; ++index) {
      const auto previous = fixture.chrome.selected_tab();
      const auto point = fixture.tab_center(index);
      fixture.press(point, ui::SettingsChrome::tab_target_ids[index]);
      assert(!fixture.chrome.commit_tab_selection());
      fixture.release(point);
      assert(fixture.chrome.selected_tab() == previous);
      assert(fixture.chrome.commit_tab_selection() ==
             static_cast<ui::SettingsTab>(index));
      assert(fixture.chrome.selected_tab() == static_cast<ui::SettingsTab>(index));
      assert(!fixture.chrome.commit_tab_selection());
      assert(fixture.registry.dispatch_frame({.position = {-1000.0f, -1000.0f}}));
      (void)fixture.paint();
      assert(!fixture.chrome.commit_tab_selection());
    }
  }
}

void close_requests_and_page_identity() {
  Fixture fixture;
  (void)fixture.paint();
  assert(!fixture.chrome.take_close_request());
  const auto point = fixture.close_center();
  fixture.press(point, ui::SettingsChrome::close_target_id);
  assert(!fixture.chrome.take_close_request());
  fixture.release(point);
  assert(fixture.chrome.take_close_request());
  assert(!fixture.chrome.take_close_request());
  std::uint32_t page = 3;
  assert(!ui::close_settings_page(page, 3, false) && page == 3);
  assert(!ui::close_settings_page(page, 2, true) && page == 3);
  assert(ui::close_settings_page(page, 3, true) && page == 0);
}

void disabled_and_culled_controls() {
  Fixture fixture;
  (void)fixture.paint();
  const auto point = fixture.tab_center(1);
  fixture.press(point, ui::SettingsChrome::tab_target_ids[1]);
  assert(fixture.registry.dispatch_frame({.position = point,
                                          .primary_released = true}));
  fixture.view.interactive = false;
  (void)fixture.paint();
  assert(fixture.registry.registration_count() == 0);
  assert(!fixture.chrome.commit_tab_selection());
  assert(!fixture.chrome.take_close_request());

  fixture.view.interactive = true;
  assert(fixture.registry.dispatch_frame({}));
  (void)fixture.paint();
  fixture.press(point, ui::SettingsChrome::tab_target_ids[1]);
  assert(fixture.registry.dispatch_frame({.position = point,
                                          .primary_released = true}));
  fixture.view.clip = ui::CheckboxClip{10000.0f, 10000.0f, 1.0f, 1.0f};
  const auto hidden = fixture.paint();
  assert(fixture.registry.registration_count() == 0);
  assert(hidden.text.empty() && hidden.paths_filled == 0 && hidden.backdrops == 0);
  assert(!fixture.chrome.commit_tab_selection());

  fixture.view.clip = ui::CheckboxClip{0.0f, 0.0f, 640.0f, 20.0f};
  const auto header_only = fixture.paint();
  assert(header_only.text.size() == 1);
  assert(fixture.registry.registration_count() == 1);
}

void cached_paths_and_registry_release() {
  Fixture fixture;
  const auto first = fixture.paint();
  assert(first.paths_created == 1 && first.paths_filled == 2);
  for (unsigned index = 0; index < 4; ++index) {
    const auto stable = fixture.paint();
    assert(stable.paths_created == 0 && stable.paths_filled == 2);
    assert(stable.paths_released == 0);
  }
  assert(fixture.registry.dispatch_frame({.position = fixture.close_center(),
                                          .primary_down = true,
                                          .primary_pressed = true}));
  assert(fixture.registry.previous_registrations().size() == 5);
  assert(fixture.registry.selected_target());
  (void)fixture.paint();
  fixture.commands->clear();
  fixture.chrome.release(*fixture.commands, fixture.registry);
  assert(fixture.registry.registration_count() == 0);
  assert(fixture.registry.previous_registrations().empty());
  assert(!fixture.registry.selected_target());
  assert(decode(*fixture.commands).paths_released == 1);
  fixture.commands->clear();
  fixture.chrome.release(*fixture.commands, fixture.registry);
  assert(fixture.commands->command_bytes().empty());
  assert(fixture.paint().paths_created == 1);
}

}  // namespace

int main() {
  measurements_and_owned_labels();
  tab_requests_commit_after_render();
  close_requests_and_page_identity();
  disabled_and_culled_controls();
  cached_paths_and_registry_release();
}
