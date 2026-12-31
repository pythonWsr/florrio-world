#include "ui/petal_card.hpp"

#include <bit>
#include <iomanip>
#include <iostream>
#include <map>
#include <memory>
#include <string>

namespace {

void bytes(std::string_view text) {
  std::cout << '"';
  for (const auto value : text)
    std::cout << std::hex << std::setw(2) << std::setfill('0')
              << static_cast<unsigned>(static_cast<unsigned char>(value));
  std::cout << std::dec << '"';
}

}  // namespace

int main() {
  namespace core = florr::client::core;
  namespace render = florr::client::render;
  namespace ui = florr::client::ui;
  core::LocalizationCatalog catalog;
  catalog.load_resources(core::resources());
  render::TextMeasurer measurer({
      .width = [](void*, std::string_view text, float font) noexcept {
        return static_cast<double>(text.size()) * font * 0.5;
      }, .cache_measurements = true});
  std::unique_ptr<ui::PetalCardRegistry> registry =
      std::make_unique<ui::PetalCardRegistry>();
  std::map<unsigned, std::unique_ptr<ui::PetalCard>> cards;
  unsigned operation, id;
  while (std::cin >> operation >> id) {
    if (operation == 0) {
      std::uint32_t side;
      std::cin >> side;
      cards[id] = std::make_unique<ui::PetalCard>(
          *registry, std::bit_cast<float>(side));
    } else if (operation == 1) {
      cards.erase(id);
    } else if (operation == 2) {
      registry->clear();
    } else if (operation == 3) {
      unsigned source;
      std::cin >> source;
      cards[id] = std::make_unique<ui::PetalCard>(std::move(*cards.at(source)));
    } else if (operation == 4) {
      auto& card = *cards.at(id);
      card.title.text.set_text(std::string(128, 't'));
      card.quantity_label.text.set_text(std::string(128, 'q'));
      card.badge_label.text.set_text(std::string(128, 'b'));
      (void)measurer.width(card.title.text);
      (void)measurer.width(card.quantity_label.text);
      (void)measurer.width(card.badge_label.text);
      card.title.draw_cached = true;
      card.quantity_label.draw_cached = true;
      card.badge_label.draw_cached = true;
      card.title_dirty = false;
    } else if (operation == 5) {
      registry = std::make_unique<ui::PetalCardRegistry>();
    } else if (operation == 6) {
      unsigned descriptor;
      std::cin >> descriptor;
      cards.at(id)->set_descriptor({
          static_cast<std::uint8_t>(descriptor),
          static_cast<std::uint8_t>(descriptor >> 8)});
    } else if (operation == 7) {
      std::uint32_t font, gates;
      std::cin >> font >> gates;
      auto& card = *cards.at(id);
      card.quantity_label.text.set_font_size(std::bit_cast<float>(font));
      if (gates & 1) (void)measurer.width(card.quantity_label.text);
      card.quantity_label.draw_cached = (gates & 2) != 0;
      card.title_dirty = (gates & 4) != 0;
    } else if (operation == 8) {
      cards.at(id)->set_side(60.0f);
    } else {
      return 2;
    }
    std::cout << "[[";
    bool comma = false;
    for (const auto* card : registry->cards()) {
      for (const auto& [key, value] : cards) {
        if (value.get() != card) continue;
        if (comma) std::cout << ',';
        comma = true;
        std::cout << key;
      }
    }
    std::cout << "],[";
    comma = false;
    for (const auto& [key, owner] : cards) {
      const auto& card = *owner;
      if (comma) std::cout << ',';
      comma = true;
      std::cout << '[' << key << ','
                << static_cast<unsigned>(card.descriptor.type) << ','
                << static_cast<unsigned>(card.descriptor.rarity) << ','
                << card.registered() << ','
                << card.show_title << ',' << card.show_background << ','
                << std::bit_cast<std::uint32_t>(card.side) << ','
                << card.slot << ',' << card.title_dirty << ','
                << card.quantity << ',' << card.secondary_quantity << ','
                << std::bit_cast<std::uint32_t>(card.motion.badge_scale) << ','
                << std::bit_cast<std::uint32_t>(card.motion.quantity_alpha) << ','
                << std::bit_cast<std::uint32_t>(card.motion.tooltip_alpha);
      for (const auto* text : {&card.title, &card.quantity_label, &card.badge_label}) {
        std::cout << ",[";
        bytes(text->text.text());
        std::cout << ',' << std::bit_cast<std::uint32_t>(text->text.font_size())
                  << ',' << std::bit_cast<std::uint32_t>(text->outline_ratio)
                  << ',' << text->text.cached() << ',' << text->draw_cached << ']';
      }
      std::cout << ']';
    }
    std::cout << "]]\n";
  }
}
