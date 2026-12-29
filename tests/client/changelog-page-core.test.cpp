#include "core/changelog.hpp"
#include "ui/changelog_page.hpp"

#include <cassert>
#include <cstdint>
#include <string_view>

namespace ui = florr::client::ui;
namespace input = florr::client::input;
namespace render = florr::client::render;

namespace {

struct Host {
  static double width(void*, std::string_view text, float size) noexcept {
    return static_cast<double>(text.size()) * size * 0.5;
  }
  static render::FontBounds bounds(void*, float size) noexcept {
    return {-size * 0.7f, size * 0.2f};
  }
  static double now(void*) noexcept { return 1000.0; }

  render::TextMeasurementHost callbacks() noexcept {
    return {.context = this,
            .width = width,
            .font_bounds = bounds,
            .cache_measurements = true,
            .native_font_bounds = true};
  }
};

struct Fixture {
  Host host;
  render::TextMeasurer measurer{host.callbacks()};
  ui::ChangelogPage page{measurer, host.callbacks(), {&host, Host::now}};
  render::CanvasCommands commands;
  input::InputRegistry registry;
  ui::PageSelection selection{.current = ui::changelog_page};
  ui::UiViewport viewport{
      {.width = 1280, .height = 720},
      {.width = 1829, .height = 1029},
      0.7f};
  std::uint32_t surface{9};

  void advance() {
    commands.clear();
    registry.dispatch_frame({});
    page.frame(commands, registry, selection, viewport, 16.0, {}, {},
               ui::UiDevice::desktop, surface);
  }

  void settle() {
    for (unsigned index = 0; index < 100; ++index) advance();
  }

  void frame_with_wheel(input::Point wheel) {
    commands.clear();
    registry.dispatch_frame({});
    page.frame(commands, registry, selection, viewport, 16.0, {}, wheel,
               ui::UiDevice::desktop, surface);
  }

  void frame_with_pointer(input::PointerFrame pointer) {
    commands.clear();
    page.frame(commands, registry, selection, viewport, 16.0, pointer, {},
               ui::UiDevice::desktop, surface);
  }
};

void reveal_scroll_layout_and_close() {
  // The page owns wrapped entry lines and four stateful scroll components;
  // keep it off Emscripten's constrained test stack.
  static Fixture fixture;
  fixture.settle();
  assert(fixture.page.rendered());
  assert(fixture.page.panel_alpha() > 0.99f);
  assert(fixture.page.content_height() > 1000.0f);
  assert(fixture.commands.command_size() > 0);

  const float original_height = fixture.page.content_height();
  for (unsigned index = 0; index < 5; ++index)
    fixture.frame_with_wheel({0.0f, 1.0f});
  assert(fixture.page.scroll_offset() > 0.0f);
  assert(fixture.page.scroll_offset() < original_height);

  // Replacing the source rebuilds the typed document and resets old scroll.
  fixture.page.set_source(
      "# comment\n\nJuly 20th 2025\n\tFirst line.\n\tSecond line.\n");
  fixture.advance();
  assert(fixture.page.content_height() < original_height);
  assert(fixture.page.scroll_offset() == 0.0f);

  // Restore the full embedded document and settle the close-control region.
  fixture.page.set_source(
      florr::client::core::changelog_resource("en_US"));
  fixture.settle();
  const input::PointerFrame release{
      .position = {338.5f, 63.4f},
      .primary_down = false,
      .primary_pressed = true,
      .primary_released = true,
  };
  assert(fixture.registry.dispatch_pointer(release,
                                           fixture.registry.generation()));
  fixture.frame_with_pointer(release);
  assert(fixture.selection.current == ui::home_page);
}

}  // namespace

int main() {
  reveal_scroll_layout_and_close();
  return 0;
}
