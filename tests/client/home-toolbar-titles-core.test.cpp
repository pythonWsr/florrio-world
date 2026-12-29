#include "ui/home_toolbar_titles.hpp"

#include "ui/home_toolbar.hpp"

#include <array>
#include <cassert>
#include <cstddef>
#include <string>
#include <string_view>

using florr::client::core::LocalizationCatalog;
using florr::client::core::TranslationContext;
using florr::client::core::TranslationError;
using florr::client::core::TranslationResult;
using florr::client::ui::CraftToolbarTitleStrategy;
using florr::client::ui::HomeToolbarTitles;
using florr::client::ui::home_toolbar_descriptors;
using florr::client::ui::initial_craft_toolbar_title_strategy;
using florr::client::ui::resolve_craft_toolbar_title;

namespace {

constexpr std::array<std::string_view, 12> keys{
    "UI/Craft/Title",        "UI/Talent/Title",       "UI/Inventory/Title",
    "UI/Settings/Title",     "UI/Login/Title",        "UI/Achievements/Title",
    "UI/Guild/Title",        "UI/MobGallery/Title",   "UI/Shop/Title",
    "UI/Changelog/Title",    "UI/Social/Discord",     "UI/Social/QQ",
};

void expect(const TranslationResult* result, std::string_view text) {
  assert(result);
  assert(result->ok());
  assert(result->errors == 0);
  assert(result->text == text);
}

void descriptor_keys_and_localization() {
  LocalizationCatalog catalog;
  const auto loaded =
      catalog.load_resources(florr::client::core::resources());
  assert(loaded.invalid == 0);
  assert(loaded.loaded > 10'000);
  const auto descriptors = home_toolbar_descriptors();
  assert(descriptors.size() == keys.size());
  for (std::size_t slot = 0; slot < keys.size(); ++slot) {
    assert(descriptors[slot].title_key == keys[slot]);
    assert(descriptors[slot].dynamic_title == (slot == 0));
  }
  for (const auto locale : {"en_US", "zh_CN", "ru_RU", "ja_JP"}) {
    assert(catalog.select_locale(locale));
    HomeToolbarTitles titles;
    auto craft = initial_craft_toolbar_title_strategy();
    for (std::size_t slot = 0; slot < keys.size(); ++slot) {
      const auto expected = catalog.translate(keys[slot]);
      assert(expected.ok());
      assert(!expected.text.empty());
      expect(titles.resolve(slot, catalog, craft), expected.text);
    }
    assert(!titles.resolve(keys.size(), catalog, craft));
  }
}

void ordinary_titles_are_lazy_once() {
  LocalizationCatalog catalog;
  catalog.load("en_US", "test.txt",
               "UI/Settings/Title=English\n"
               "UI/Inventory/Title=original inventory\n"
               "UI/Login/Title=first {!input}\n");
  catalog.load("xx", "test.txt", "UI/Settings/Title=Local\n");
  HomeToolbarTitles titles;
  auto craft = initial_craft_toolbar_title_strategy();
  const auto* settings = titles.resolve(3, catalog, craft);
  expect(settings, "English");
  expect(titles.resolve(4, catalog, craft), "first Mouse");
  const auto* inventory = titles.resolve(2, catalog, craft);
  expect(inventory, "original inventory");
  catalog.load("en_US", "changed.txt",
               "UI/Inventory/Title=replaced inventory\n"
               "UI/Login/Title=replaced {!input}\n");
  assert(titles.resolve(2, catalog, craft) == inventory);
  expect(inventory, "original inventory");
  expect(titles.resolve(4, catalog, craft,
                        TranslationContext{.touch_input = true}),
         "first Mouse");
  assert(catalog.select_locale("xx"));
  assert(titles.resolve(3, catalog, craft) == settings);
  expect(settings, "English");
  titles.reset();
  expect(titles.resolve(3, catalog, craft), "Local");
  expect(titles.resolve(2, catalog, craft), "replaced inventory");
  expect(titles.resolve(4, catalog, craft,
                        TranslationContext{.touch_input = true}),
         "replaced Touch");
}

struct StrategyProbe {
  CraftToolbarTitleStrategy* strategy{};
  std::size_t calls{};
  std::string text;
  bool touch_input{};
};

TranslationResult strategy_text(void* context, const LocalizationCatalog&,
                                const TranslationContext& translation) {
  auto& probe = *static_cast<StrategyProbe*>(context);
  assert(!probe.strategy->dirty);
  ++probe.calls;
  probe.touch_input = translation.touch_input;
  return {.text = probe.text};
}

void craft_strategies_keep_their_own_text_and_dirty_flags() {
  LocalizationCatalog catalog;
  catalog.load("en_US", "test.txt", "UI/Craft/Title=Craft\n");
  catalog.load("xx", "test.txt", "UI/Craft/Title=Local craft\n");
  HomeToolbarTitles titles;
  auto initial = initial_craft_toolbar_title_strategy();
  StrategyProbe first_probe{
      .text = "<c val=\"red\">An actual strategy title</c><n/>second line"};
  CraftToolbarTitleStrategy first{.context = &first_probe,
                                 .provider = strategy_text};
  first_probe.strategy = &first;
  StrategyProbe second_probe{.text = "not/a/localization/key"};
  CraftToolbarTitleStrategy second{.context = &second_probe,
                                  .provider = strategy_text};
  second_probe.strategy = &second;
  expect(titles.resolve(0, catalog, initial), "Craft");
  expect(titles.resolve(0, catalog, first), first_probe.text);
  assert(first_probe.calls == 1);
  assert(!first.dirty);
  assert(titles.resolve(0, catalog, first) == &first.cached);
  assert(first_probe.calls == 1);
  expect(titles.resolve(0, catalog, second), second_probe.text);
  assert(second_probe.calls == 1);
  first_probe.text = "changed title";
  expect(titles.resolve(0, catalog, first),
         "<c val=\"red\">An actual strategy title</c><n/>second line");
  first.dirty = true;
  expect(titles.resolve(0, catalog, first,
                        TranslationContext{.touch_input = true}),
         "changed title");
  assert(first_probe.calls == 2);
  assert(first_probe.touch_input);
  assert(catalog.select_locale("xx"));
  expect(titles.resolve(0, catalog, initial), "Craft");
  initial.dirty = true;
  expect(titles.resolve(0, catalog, initial), "Local craft");
  titles.reset();
  expect(titles.resolve(0, catalog, first), "changed title");
  assert(first_probe.calls == 2);
}

void failures_are_not_replaced_with_english_or_keys() {
  LocalizationCatalog catalog;
  catalog.load("en_US", "test.txt", "UI/Craft/Title=Craft\n");
  HomeToolbarTitles titles;
  auto craft = initial_craft_toolbar_title_strategy();
  const auto* failed = titles.resolve(3, catalog, craft);
  assert(failed);
  assert(failed->text.empty());
  assert(failed->error == TranslationError::missing_key);
  catalog.load("en_US", "later.txt", "UI/Settings/Title=Settings\n");
  assert(titles.resolve(3, catalog, craft) == failed);
  assert(failed->error == TranslationError::missing_key);
  titles.reset();
  expect(titles.resolve(3, catalog, craft), "Settings");
  CraftToolbarTitleStrategy unavailable;
  const auto& missing = resolve_craft_toolbar_title(unavailable, catalog);
  assert(missing.error == TranslationError::invalid_argument);
  assert(missing.errors == 1);
  assert(missing.text.empty());
  assert(!unavailable.dirty);
}

}  // namespace

int main() {
  descriptor_keys_and_localization();
  ordinary_titles_are_lazy_once();
  craft_strategies_keep_their_own_text_and_dirty_flags();
  failures_are_not_replaced_with_english_or_keys();
}
