#include "ui/petal_card_background.hpp"

#include <array>
#include <cassert>

int main() {
  namespace render = florr::client::render;
  namespace ui = florr::client::ui;
  static render::CanvasCommands commands;
  ui::PetalCardBackgroundRenderer renderer;
  ui::PetalCardBackgroundPaint paint{.canvas = 77};
  const auto transforms = ui::begin_petal_card_frame(commands, paint, 140);
  assert((transforms.original == florr::client::input::Affine{1, 0, 0, 1, 0, 0}));
  assert((transforms.centered == florr::client::input::Affine{1, 0, 0, 1, 70, 70}));
  assert((transforms.normalized == florr::client::input::Affine{2, 0, 0, 2, 70, 70}));
  for (std::uint8_t rarity = 0; rarity < 10; ++rarity) {
    const auto style = ui::petal_card_background_style({1, rarity}, false);
    assert(style && style->category == rarity);
  }
  const auto empty = ui::petal_card_background_style({0, 0}, true);
  const auto gray = ui::petal_card_background_style({1, 0}, true);
  assert(empty && empty->category == 10);
  assert((empty->fill == std::array<std::uint8_t, 3>{255, 255, 255}));
  assert(gray && gray->category == 11);
  assert((gray->fill == std::array<std::uint8_t, 3>{119, 119, 119}));
  assert(!ui::petal_card_background_style({1, 10}, false));
  const auto first = renderer.draw(commands, paint, {1, 0}, true, false);
  const auto reused = renderer.draw(commands, paint, {1, 0}, true, false);
  assert(first.drawable && first.created);
  assert(reused.drawable && !reused.created && reused.surface == first.surface);
  assert(renderer.entries(0).size() == 1);
  commands.release_surface(first.surface);
  renderer.invalidate_surface(first.surface);
  const auto replacement = renderer.draw(commands, paint, {1, 0}, true, false);
  assert(replacement.created && replacement.surface == first.surface);
  assert(renderer.entries(0).size() == 1);
  commands.clear();
  renderer.release(commands);
  assert(commands.command_size() == 5);
  assert(renderer.entries(0).empty());
  commands.clear();
  renderer.release(commands);
  assert(commands.command_size() == 0);
  assert(renderer.entries(12).empty());
  const auto before_reset = renderer.draw(commands, paint, {1, 9}, true, false);
  assert(before_reset.created);
  renderer.reset();
  commands.reset();
  assert(renderer.entries(9).empty());
  const auto after_reset = renderer.draw(commands, paint, {1, 9}, true, false);
  assert(after_reset.created && after_reset.surface == 1);
  renderer.release(commands);
}
