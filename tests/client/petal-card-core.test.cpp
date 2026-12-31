#include "ui/petal_card.hpp"

#include <cassert>
#include <memory>
#include <string>
#include <vector>

int main() {
  namespace core = florr::client::core;
  namespace render = florr::client::render;
  namespace ui = florr::client::ui;
  auto runtime = std::make_unique<ui::PetalCardRegistry>();
  auto first = std::make_unique<ui::PetalCard>(*runtime, 60.0f);
  auto middle = std::make_unique<ui::PetalCard>(*runtime, 70.0f);
  auto last = std::make_unique<ui::PetalCard>(*runtime, 90.0f);
  assert(runtime->size() == 3);
  assert(first->show_title && first->show_background && first->title_dirty);
  assert(first->side == 60.0f && first->slot == -1);
  assert(first->quantity == 1 && first->secondary_quantity == 0);
  assert(first->badge_quantity == 0);
  assert(first->title.text.text().empty());
  assert(first->quantity_label.text.text() == "2x");
  assert(first->badge_label.text.text().empty());
  for (const auto* text : {&first->title, &first->quantity_label,
                           &first->badge_label}) {
    assert(text->text.font_size() == 16.0f);
    assert(text->outline_ratio == 0.12f);
    assert(!text->text.cached() && !text->draw_cached);
  }
  middle.reset();
  assert((std::vector(runtime->cards().begin(), runtime->cards().end()) ==
          std::vector{first.get(), last.get()}));
  first->badge_quantity = 0xffffffff;
  auto moved = std::make_unique<ui::PetalCard>(std::move(*first));
  assert(moved->badge_quantity == 0xffffffff);
  assert(!first->registered() && moved->registered());
  assert((std::vector(runtime->cards().begin(), runtime->cards().end()) ==
          std::vector{moved.get(), last.get()}));
  first.reset();
  assert(runtime->size() == 2);

  core::LocalizationCatalog catalog;
  catalog.load_resources(core::resources());
  render::TextMeasurer measurer({
      .width = [](void*, std::string_view text, float font) noexcept {
        return static_cast<double>(text.size()) * font * 0.5;
      }, .cache_measurements = true});
  const florr::client::input::Affine identity{1, 0, 0, 1, 0, 0};
  assert(!moved->prepare_title(catalog, measurer, identity).placement);
  assert(moved->title_dirty);
  moved->set_descriptor({1, 0});
  assert(moved->prepare_title(catalog, measurer, identity).placement);
  assert(!moved->title_dirty && moved->title.text.text() == "Basic");
  (void)measurer.width(moved->quantity_label.text);
  moved->quantity_label.draw_cached = true;
  moved->set_descriptor({1, 0});
  assert(!moved->title_dirty && moved->quantity_label.text.cached());
  assert(moved->quantity_label.draw_cached);
  moved->side = 90.0f;
  moved->set_descriptor({1, 1});
  assert(moved->title_dirty && moved->quantity_label.text.font_size() == 24.0f);
  assert(!moved->quantity_label.text.cached() && !moved->quantity_label.draw_cached);
  assert(moved->title.text.text() == "Basic" && moved->title.text.cached());
  moved->title_dirty = false;
  moved->set_descriptor({0, 1});
  assert(moved->title_dirty && moved->quantity_label.text.font_size() == 24.0f);
  moved->side = -1.0f;
  moved->set_descriptor({1, 2});
  assert(moved->quantity_label.text.font_size() == 24.0f);
  moved->title_dirty = false;
  moved->set_side(-1.0f);
  assert(!moved->title_dirty && moved->quantity_label.text.font_size() == 24.0f);
  moved->set_side(70.0f);
  assert(moved->title_dirty);
  assert(moved->quantity_label.text.font_size() == 70.0f * 16.0f / 60.0f);
  (void)measurer.width(moved->quantity_label.text);
  moved->quantity_label.draw_cached = true;
  moved->title_dirty = false;
  moved->set_side(70.0f);
  assert(!moved->title_dirty && moved->quantity_label.text.cached());
  assert(moved->quantity_label.draw_cached);
  moved->set_side(-1.0f);
  assert(moved->title_dirty);
  assert(moved->quantity_label.text.font_size() == -1.0f * 16.0f / 60.0f);
  assert(!moved->quantity_label.text.cached() && !moved->quantity_label.draw_cached);
  moved->title_dirty = false;
  runtime->clear();
  assert(!moved->registered() && !last->registered() && !runtime->size());
  assert(moved->title.text.text() == "Basic" && !moved->title_dirty);
  auto next = std::make_unique<ui::PetalCard>(*runtime, 70.0f);
  moved.reset();
  last.reset();
  assert(runtime->size() == 1);
  runtime.reset();
  assert(!next->registered());
}
