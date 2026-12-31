#pragma once

#include "net/packet_reader.hpp"
#include "render/text_measurement.hpp"
#include "ui/petal_card_motion.hpp"
#include "ui/petal_card_title.hpp"

#include <cstddef>
#include <list>

namespace florr::client::ui {

class PetalCard;

// Runtime membership is independent of card ownership. Clearing a runtime
// detaches surviving cards without destroying or resetting their state.
class PetalCardRegistry {
 public:
  PetalCardRegistry() = default;
  ~PetalCardRegistry();
  PetalCardRegistry(const PetalCardRegistry&) = delete;
  PetalCardRegistry& operator=(const PetalCardRegistry&) = delete;
  PetalCardRegistry(PetalCardRegistry&&) = delete;
  PetalCardRegistry& operator=(PetalCardRegistry&&) = delete;

  void clear() noexcept;
  [[nodiscard]] std::size_t size() const noexcept { return cards_.size(); }
  [[nodiscard]] const std::list<PetalCard*>& cards() const noexcept {
    return cards_;
  }

 private:
  friend class PetalCard;
  std::list<PetalCard*> cards_;
};

struct PetalCardText {
  explicit PetalCardText(std::string_view initial = {})
      : text(initial, 16.0f) {}

  render::MeasuredText text;
  float outline_ratio{0.12f};
  bool draw_cached{};
};

// Shared card state and runtime lifetime. Raster, petal and tooltip resources
// remain separate recovery boundaries; this owner does not substitute for them.
class PetalCard {
 private:
  friend class PetalCardRegistry;
  struct Registration {
    Registration(PetalCardRegistry& registry, PetalCard& card);
    Registration(Registration&& source, PetalCard& card) noexcept;
    ~Registration();
    PetalCardRegistry* registry{};
    std::list<PetalCard*>::iterator position{};
  };
  // Declared first so membership is released after the owned card text.
  Registration registration_;

 public:
  PetalCard(PetalCardRegistry& registry, float side);
  ~PetalCard();
  PetalCard(const PetalCard&) = delete;
  PetalCard& operator=(const PetalCard&) = delete;
  PetalCard(PetalCard&& source) noexcept;
  PetalCard& operator=(PetalCard&&) = delete;

  [[nodiscard]] bool registered() const noexcept {
    return registration_.registry != nullptr;
  }
  void set_descriptor(net::TypeRarity value) noexcept;
  void set_side(float value) noexcept;
  [[nodiscard]] PetalCardTitlePreparation prepare_title(
      core::LocalizationCatalog& catalog, render::TextMeasurer& measurer,
      const input::Affine& parent,
      const core::TranslationContext& context = {});

  bool show_title{true};
  bool show_background{true};
  net::TypeRarity descriptor{};
  net::TypeRarity alternate_descriptor{};
  float side{-1.0f};
  std::uint32_t badge_quantity{};
  std::int32_t slot{-1};
  bool badge_enabled{};
  bool tooltip_active{};
  bool title_dirty{true};
  std::int32_t quantity{1};
  std::int32_t secondary_quantity{};
  PetalCardText title{};
  PetalCardText quantity_label{"2x"};
  PetalCardText badge_label{};
  PetalCardMotion motion{};

 private:
  void update_quantity_font() noexcept;
};

}  // namespace florr::client::ui
