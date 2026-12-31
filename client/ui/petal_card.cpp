#include "ui/petal_card.hpp"

#include <iterator>
#include <utility>

namespace florr::client::ui {

PetalCardRegistry::~PetalCardRegistry() { clear(); }

void PetalCardRegistry::clear() noexcept {
  for (auto* card : cards_) {
    card->registration_.registry = nullptr;
    card->registration_.position = {};
  }
  cards_.clear();
}

PetalCard::Registration::Registration(PetalCardRegistry& owner, PetalCard& card)
    : registry(&owner) {
  owner.cards_.push_back(&card);
  position = std::prev(owner.cards_.end());
}

PetalCard::Registration::~Registration() {
  if (registry) registry->cards_.erase(position);
}

PetalCard::Registration::Registration(
    Registration&& source, PetalCard& card) noexcept
    : registry(std::exchange(source.registry, nullptr)) {
  if (registry) {
    position = source.position;
    *position = &card;
  }
  source.position = {};
}

PetalCard::PetalCard(PetalCardRegistry& registry, float supplied_side)
    : registration_(registry, *this) {
  set_side(supplied_side);
}

PetalCard::~PetalCard() = default;

PetalCard::PetalCard(PetalCard&& source) noexcept
    : registration_(std::move(source.registration_), *this),
      show_title(source.show_title), show_background(source.show_background),
      descriptor(source.descriptor),
      alternate_descriptor(source.alternate_descriptor), side(source.side),
      badge_quantity(source.badge_quantity), slot(source.slot),
      badge_enabled(source.badge_enabled),
      tooltip_active(source.tooltip_active), title_dirty(source.title_dirty),
      quantity(source.quantity), secondary_quantity(source.secondary_quantity),
      title(std::move(source.title)),
      quantity_label(std::move(source.quantity_label)),
      badge_label(std::move(source.badge_label)), motion(source.motion) {}

void PetalCard::set_descriptor(net::TypeRarity value) noexcept {
  if (descriptor.type == value.type && descriptor.rarity == value.rarity) return;
  descriptor = value;
  title_dirty = true;
  if (side != -1.0f) update_quantity_font();
}

void PetalCard::set_side(float value) noexcept {
  if (side == value) return;
  side = value;
  title_dirty = true;
  update_quantity_font();
}

void PetalCard::update_quantity_font() noexcept {
  if (!descriptor.type) return;
  const float font = side * 16.0f / 60.0f;
  if (font == quantity_label.text.font_size()) return;
  quantity_label.text.set_font_size(font);
  quantity_label.draw_cached = false;
}

PetalCardTitlePreparation PetalCard::prepare_title(
    core::LocalizationCatalog& catalog, render::TextMeasurer& measurer,
    const input::Affine& parent, const core::TranslationContext& context) {
  auto result = prepare_petal_card_title(
      title.text, title_dirty, catalog, measurer,
      {.type = descriptor.type, .rarity = descriptor.rarity,
       .show_title = show_title, .side = side,
       .outline_ratio = title.outline_ratio, .parent = parent},
      context);
  if (result.draw_cache_invalidated) title.draw_cached = false;
  return result;
}

}  // namespace florr::client::ui
