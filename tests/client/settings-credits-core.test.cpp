#include "ui/settings_credits.hpp"

#include <array>
#include <cassert>
#include <cmath>
#include <limits>
#include <string_view>

namespace ui = florr::client::ui;

namespace {

struct Fixture {
  std::array<ui::CheckboxExtent, 6> wrapped{{
      {233.0f, 25.200000762939453f},
      {246.0f, 22.399999618530273f},
      {286.0f, 22.399999618530273f},
      {206.0f, 22.399999618530273f},
      {134.0f, 25.200000762939453f},
      {107.0f, 25.200000762939453f},
  }};
  ui::CheckboxExtent translator_names{80.0f, 44.79999923706055f};
  float expected_width{640.0f};
  std::size_t wrapped_calls{};
  std::size_t name_calls{};
  std::size_t translator_calls{};

  static ui::CheckboxExtent text(void* context, const ui::SettingsCreditsTextDescriptor& descriptor,
                                 float width) noexcept {
    auto& self = *static_cast<Fixture*>(context);
    assert(width == self.expected_width);
    ++self.wrapped_calls;
    return self.wrapped[static_cast<std::size_t>(descriptor.kind)];
  }

  static ui::CheckboxTextMetrics name(void* context, std::string_view text) noexcept {
    ++static_cast<Fixture*>(context)->name_calls;
    return {static_cast<float>(text.size()) * 8.0f, 16.0f, 0.12f};
  }

  static ui::CheckboxExtent translators(void* context) noexcept {
    auto& self = *static_cast<Fixture*>(context);
    ++self.translator_calls;
    return self.translator_names;
  }

  ui::SettingsCreditsMeasurers callbacks(bool present = false) noexcept {
    return {this, text, name, translators, present};
  }
};

void inventory() {
  const auto rows = ui::settings_credits_attributions();
  assert(rows.size() == 4);
  assert(rows[0].kind == ui::SettingsCreditsText::made_by);
  assert(rows[0].translation_key == "UI/Credits/MadeBy");
  assert(rows[0].argument == "Matheus Valadares");
  assert(rows[0].font_size == 18.0f);
  assert(rows[1].argument == "game-icons.net");
  assert(rows[2].argument == "twemoji.twitter.com");
  assert(rows[3].argument == "kenney.nl");
  const auto names = ui::settings_credits_special_thanks();
  assert(names.size() == 12);
  assert(names.front() == "Furaken" && names.back() == "-Sam8375");
  assert(ui::settings_credits_text(ui::SettingsCreditsText::special_thanks).translation_key ==
         "UI/Credits/SpecialThanks");
  assert(ui::settings_credits_text(ui::SettingsCreditsText::translators).translation_key ==
         "UI/Credits/Translators");
  const auto& privacy = ui::settings_credits_link(ui::SettingsCreditsLink::privacy_policy);
  const auto& terms = ui::settings_credits_link(ui::SettingsCreditsLink::terms_of_service);
  assert(privacy.translation_key == "UI/Settings/PrivacyPolicy");
  assert(privacy.url == "pp.txt");
  assert(terms.translation_key == "UI/Settings/TermsOfService");
  assert(terms.url == "tos.txt");
}

void english_stack() {
  Fixture fixture;
  const auto result = ui::measure_settings_credits_content({{640.0f, 608.0f}, {640.0f, 608.0f}},
                                                           fixture.callbacks());
  assert(fixture.wrapped_calls == 5 && fixture.name_calls == 12);
  assert(fixture.translator_calls == 0);
  assert(result.content.count == 11 && result.special_thanks.count == 14);
  assert(result.translators.count == 0);
  assert(result.content.size.minimum.width == 300.0f);
  assert(std::abs(result.content.size.minimum.height - 546.4f) < 0.0001f);
  assert(result.content.size.minimum == result.content.size.preferred);
  assert(result.content.size.minimum == result.content.size.maximum);
  assert(result.special_thanks.size.minimum.width == 134.0f);
  assert(std::abs(result.special_thanks.size.minimum.height - 304.0f) < 0.0001f);
  assert(result.content.cells[0].kind == ui::SettingsCreditsCellKind::wrapped_text);
  assert(result.content.cells[0].origin.x == 33.5f);
  assert(result.content.cells[1].size.minimum.height == 20.0f);
  assert(result.content.cells[8].kind == ui::SettingsCreditsCellKind::special_thanks);
  assert(result.content.cells[9].kind == ui::SettingsCreditsCellKind::translators);
  assert(result.content.cells[9].size.minimum == (ui::CheckboxExtent{}));
  assert(result.content.cells[10].kind == ui::SettingsCreditsCellKind::links);
  assert(result.links.content.count == 4);
  assert(result.links.content.cells[1].origin.x == 0.0f);
  assert(result.links.content.cells[1].origin.y == 20.0f);
  assert(result.links.content.cells[3].origin.y == 60.0f);
}

void translator_stack() {
  Fixture fixture;
  fixture.expected_width = 250.0f;
  const auto result = ui::measure_settings_credits_content({{250.0f, 500.0f}, {800.0f, 1000.0f}},
                                                           fixture.callbacks(true));
  assert(fixture.wrapped_calls == 6 && fixture.translator_calls == 1);
  assert(result.translators.count == 4);
  assert(result.translators.cells[0].size.minimum.height == 10.0f);
  assert(result.translators.cells[1].index ==
         static_cast<std::size_t>(ui::SettingsCreditsText::translators));
  assert(result.translators.cells[3].kind == ui::SettingsCreditsCellKind::translator_names);
  assert(result.translators.size.minimum.width == 107.0f);
  assert(std::abs(result.translators.size.minimum.height - 90.0f) < 0.0001f);
  assert(result.content.remaining_constraints.minimum.height == 0.0f);
  assert(result.content.remaining_constraints.maximum.height > 0.0f);
}

void link_constraints() {
  for (const auto limits : {
           ui::CheckboxConstraints{{0.0f, 0.0f}, {100.0f, 20.0f}},
           ui::CheckboxConstraints{{1000.0f, 500.0f}, {1200.0f, 1000.0f}},
           ui::CheckboxConstraints{{-10.0f, -0.0f}, {5.0f, -1.0f}},
       }) {
    const auto result = ui::measure_settings_credits_links(limits);
    assert(result.size.minimum == (ui::CheckboxExtent{300.0f, 100.0f}));
    assert(result.content.size.minimum == (ui::CheckboxExtent{290.0f, 90.0f}));
    assert(result.content_constraints.minimum.width == 290.0f);
    assert(result.content_constraints.maximum.width == 290.0f);
    for (const auto& cell : result.content.content()) {
      assert(cell.constraints.minimum.width == 290.0f);
    }
  }
  const float nan = std::numeric_limits<float>::quiet_NaN();
  const auto result = ui::measure_settings_credits_links({{nan, nan}, {nan, nan}});
  assert(result.size.minimum == (ui::CheckboxExtent{300.0f, 100.0f}));
  assert(std::isnan(result.content_constraints.minimum.height));
  assert(std::isnan(result.content.remaining_constraints.maximum.height));
}

}  // namespace

int main() {
  inventory();
  english_stack();
  translator_stack();
  link_constraints();
}
