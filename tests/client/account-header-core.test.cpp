#include "ui/account_header.hpp"

#include <algorithm>
#include <cassert>
#include <memory>
#include <string>

namespace {
using namespace florr::client;

struct Fixture {
  unsigned width_calls{};
  render::TextMeasurer measurer{
      {this,
       [](void* context, std::string_view text, float size) noexcept {
         ++static_cast<Fixture*>(context)->width_calls;
         return static_cast<double>(text.size()) * size * 0.5;
       }, nullptr, nullptr, false, true}};
  ui::ButtonControl close{.target = {.id = {17}}};
  std::string title = "Account";
  ui::AccountHeader header{measurer, close, title};
  input::InputRegistry registry;
  std::unique_ptr<render::CanvasCommands> commands =
      std::make_unique<render::CanvasCommands>();
  ui::AccountHeaderView view{
      .surface = 77,
      .constraints = {{640.0f, 608.0f}, {640.0f, 608.0f}},
      .interactive = true};
  std::uint32_t page = 2;

  ~Fixture() {
    commands->clear();
    header.release(*commands, registry);
  }

  void paint() {
    commands->clear();
    registry.clear_registrations();
    header.render(*commands, registry, view, page);
  }
};

void measurement_lifetime() {
  Fixture fixture;
  fixture.title.assign("changed");
  const auto desktop = fixture.header.measure(fixture.view.constraints, false);
  assert(desktop.size.minimum.width == 640.0f);
  assert(desktop.size.minimum.height == 53.599998474121094f);
  assert(desktop.title.preferred.width == 620.0f);
  fixture.view.constraints = {{100.0f, 20.0f}, {100.0f, 20.0f}};
  fixture.view.touch_layout = true;
  fixture.paint();
  const auto retained = fixture.header.measure(fixture.view.constraints, true);
  assert(retained.size.minimum.width == 640.0f);
  assert(retained.size.minimum.height == desktop.size.minimum.height);
  assert(fixture.width_calls == 1);
  fixture.header.invalidate_measurement();
  fixture.paint();
  const auto refreshed = fixture.header.measure(fixture.view.constraints, true);
  assert(refreshed.size.minimum.width == 100.0f);
  assert(refreshed.size.minimum.height == 70.0f);
  assert(refreshed.title.preferred.width == 94.0f);
  assert(fixture.width_calls == 1);
}

void natural_pointer_release() {
  for (const bool touch : {false, true}) {
    Fixture fixture;
    fixture.view.touch_layout = touch;
    fixture.view.transform = {1.5f, 0.25f, -0.5f, 1.25f, 10.125f, 20.75f};
    const auto original_transform = fixture.view.transform;
    fixture.paint();
    assert(fixture.registry.registration_count() == 1);
    const auto& region = fixture.close.target.region;
    const input::Point center{
        (region[0].x + region[2].x) * 0.5f,
        (region[0].y + region[2].y) * 0.5f};
    assert(fixture.registry.dispatch_frame(
        {.position = center, .primary_down = true, .primary_pressed = true}));
    assert(fixture.registry.selected_target() == fixture.close.target.id);
    fixture.paint();
    assert(fixture.page == 2);
    assert(fixture.registry.dispatch_frame(
        {.position = center, .primary_released = true}));
    fixture.paint();
    assert(fixture.page == 0);
    assert(fixture.view.transform == original_transform);
  }
}

void release_gate_and_parent_interaction() {
  Fixture fixture;
  fixture.close.target.pointer.released_touches = 1;
  fixture.close.target.pointer.generation = {0};
  fixture.paint();
  assert(fixture.page == 2);
  fixture.close.target.pointer.generation = fixture.registry.generation();
  fixture.page = 4;
  fixture.paint();
  assert(fixture.page == 4);
  fixture.page = 2;
  fixture.view.interactive = false;
  fixture.paint();
  assert(fixture.registry.registration_count() == 0);
  // Parent focus gates registration, not the header's already-delivered release.
  assert(fixture.page == 0);
}

void resource_release_is_idempotent() {
  Fixture fixture;
  fixture.commands->clear();
  fixture.header.release(*fixture.commands, fixture.registry);
  assert(fixture.commands->command_bytes().empty());
  fixture.paint();
  const auto point = fixture.close.target.region[0];
  assert(fixture.registry.dispatch_frame({.position = point}));
  assert(fixture.registry.previous_registrations().size() == 1);
  fixture.commands->clear();
  fixture.header.release(*fixture.commands, fixture.registry);
  assert(fixture.registry.registration_count() == 0);
  assert(fixture.registry.previous_registrations().empty());
  assert(!fixture.registry.selected_target());
  assert(fixture.commands->command_bytes().size() == 5);
  assert(fixture.commands->command_bytes().front() == std::byte{62});
  fixture.commands->clear();
  fixture.header.release(*fixture.commands, fixture.registry);
  assert(fixture.commands->command_bytes().empty());
  fixture.paint();
  assert(fixture.registry.registration_count() == 1);
}
}  // namespace

int main() {
  measurement_lifetime();
  natural_pointer_release();
  release_gate_and_parent_interaction();
  resource_release_is_idempotent();
}
