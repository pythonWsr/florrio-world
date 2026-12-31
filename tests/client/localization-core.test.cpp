#include "core/localization.hpp"

#include <array>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

using namespace florr::client::core;
using florr::client::net::TranslationArgument;
using florr::client::net::TranslationEntity;
using Arguments = std::vector<TranslationArgument>;

namespace {

struct RandomProbe {
  std::int32_t minimum{};
  std::int32_t maximum{};
  std::size_t calls{};
};

std::int32_t random_probe(void* context, std::int32_t minimum,
                          std::int32_t maximum) {
  auto& probe = *static_cast<RandomProbe*>(context);
  probe.minimum = minimum;
  probe.maximum = maximum;
  ++probe.calls;
  return -7;
}

void expect(const TranslationResult& result, std::string_view text) {
  assert(result.ok());
  assert(result.errors == 0);
  assert(result.text == text);
}

void catalog_loading() {
  LocalizationCatalog catalog;
  auto report = catalog.load("", "base.txt",
      " # ignored\n\t \nColors/common=#7EEF6D\n"
      "\t Shared \f=  preserved = value  \r\r\n");
  assert(report.loaded == 2 && report.invalid == 0 && report.skipped == 2);
  expect(catalog.translate("Shared"), "  preserved = value  ");
  report = catalog.load("en_US", "ui.txt",
      "Shared=first\nShared=last\nEmpty=\nNo separator\n =bad\n"
      "Broken={0\nEscaped=\\{0}\nVT\v=vertical\n");
  assert(report.loaded == 5 && report.invalid == 3);
  expect(catalog.translate("Shared"), "last");
  expect(catalog.translate("Empty"), "");
  expect(catalog.translate("Escaped"), "{0}");
  expect(catalog.translate("VT\v"), "vertical");
  assert(!catalog.contains("Broken"));
  assert(catalog.key_count("en_US") == 5);
  report = catalog.load("en_US", "changelog.txt", "Ignored=not a key\n");
  assert(report.loaded == 0 && report.skipped == 1);
  assert(!catalog.contains("Ignored"));
  assert(!catalog.select_locale("unknown"));
}

void references_and_mapping() {
  LocalizationCatalog catalog;
  catalog.load("en_US", "test.txt",
      "Shared=English {0}\nOnlyEnglish={#Shared}\n"
      "List={0}/{1}\nChoose/A=selected {1}\n"
      "Cycle={#Cycle}\n");
  catalog.load("xx", "test.txt",
      "Shared=Local {0}\nFallback={#Missing#Shared}\n"
      "ExplicitEnglish={#Missing@OnlyEnglish}\n"
      "Nested={#Choose/{0}}\nChoose/A=selected {1}\n"
      "List={0}/{1}\nSwap={#List:2:0}\n"
      "Range={#List:1-2}\nTail={#List:1-}\n"
      "Constant=ok\nEmptyTail={#Constant:1-}\n"
      "Descending={#Constant:2-1}\nClipped={#List:1-99}\n"
      "EmptySelected=\nFailedSelected={3}\nPartialSelected=local {3}\n");
  catalog.load("en_US", "empty-fallback.txt",
      "EmptySelected=English fallback\nFailedSelected=recovered {0}\n"
      "PartialSelected=English {0}\n");
  assert(catalog.select_locale("xx"));
  const Arguments one{std::string("name")};
  expect(catalog.translate("Shared", one), "Local name");
  expect(catalog.translate("OnlyEnglish", one), "English name");
  expect(catalog.translate("Fallback", one), "Local name");
  expect(catalog.translate("ExplicitEnglish", one), "English name");
  expect(catalog.format("{@Shared}", one), "English name");
  const auto no_implicit_fallback = catalog.format("{#OnlyEnglish}", one);
  assert(no_implicit_fallback.error == TranslationError::missing_key);
  assert(no_implicit_fallback.text.empty());
  const Arguments three{std::string("A"), std::string("B"), std::string("C")};
  expect(catalog.translate("Nested", three), "selected B");
  expect(catalog.translate("Swap", three), "C/A");
  expect(catalog.translate("Range", three), "B/C");
  expect(catalog.translate("Tail", three), "B/C");
  expect(catalog.translate("Clipped", three), "B/C");
  expect(catalog.translate("EmptyTail", one), "ok");
  expect(catalog.translate("Descending", three), "ok");
  expect(catalog.translate("EmptySelected", one), "English fallback");
  const auto failed_selected = catalog.translate("FailedSelected", one);
  assert(failed_selected.text == "recovered name");
  assert(failed_selected.error == TranslationError::invalid_argument);
  assert(failed_selected.errors == 1);
  const auto partial_selected = catalog.translate("PartialSelected", one);
  assert(partial_selected.text == "local ");
  assert(partial_selected.error == TranslationError::invalid_argument);
  assert(catalog.format("{#Constant:9}", three).error ==
         TranslationError::invalid_argument);
  const auto invalid = catalog.format("before {3} after", three);
  assert(invalid.error == TranslationError::invalid_argument);
  assert(invalid.text == "before  after");
  const auto cycle = catalog.translate("Cycle");
  assert(cycle.error == TranslationError::recursion_limit);
}

void formatting_and_selectors() {
  LocalizationCatalog catalog;
  const Arguments arguments{
      std::int32_t(-123), std::uint32_t(0xffffffff), 1.23456789,
      std::string("<one>&\"two\"")};
  expect(catalog.format("{0}|{1}|{2}|{3}", arguments),
         "-123|4294967295|1.23457|&lt;one&gt;&\"two\"");
  expect(catalog.format("<c val=\"red\">{3}</c><n/><s val=\"1\">ok</s>",
                        arguments),
         "<c val=\"red\">&lt;one&gt;&\"two\"</c><n/><s val=\"1\">ok</s>");
  expect(catalog.format("{3:raw}/{3:raw:ignored}", arguments),
         "<one>&\"two\"/<one>&\"two\"");
  assert(catalog.format("{3:is-unique}", arguments).error ==
         TranslationError::invalid_argument);
  assert(catalog.format("{0:short:ignored}", arguments).error ==
         TranslationError::invalid_argument);
  const auto precision = catalog.format("{0:2}/{1:2}/{2:2garbage}", arguments);
  assert(precision.text == "-123/4294967295/1.23");
  assert(precision.error == TranslationError::invalid_argument);
  assert(precision.errors == 3);
  const Arguments zeros{100.0, 0.0, -0.0};
  const auto zero_precision = catalog.format("{0:0}/{1:0}/{2:0}", zeros);
  assert(zero_precision.text == "1//-");
  assert(zero_precision.errors == 3);
  expect(catalog.format("{0:lastDigit}/{0:secondToLastDigit}", arguments), "3/2");
  const Arguments exceptional{std::numeric_limits<double>::infinity()};
  expect(catalog.format("{0:lastDigit}/{0:secondToLastDigit}/{0:1orN}",
                        exceptional), "8/0/N");
  expect(catalog.format("{!input}"), "Mouse");
  expect(catalog.format("{!input}", {}, TranslationContext{true}), "Touch");
  expect(catalog.format("a{!zws}b/a{!zws:ignored}b"), "a\u200Bb/a\u200Bb");
  expect(catalog.format("{!math:7.5:%:2}"), "1.5");
  expect(catalog.format("{!math:3:+:4}/{!math:7:-:4}/{!math:3:*:4}/{!math:7:/:2}"),
         "7/3/12/3.5");
  expect(catalog.format("{!cmp:4:<=:4}/{!cmp:4:>=:4}/{!cmp:4:==:4}/"
                        "{!cmp:4:!=:4}/{!cmp:4:%%:2}"), "1/1/1/0/1");
  expect(catalog.format("{!choose:999:1000:small:large:huge}"), "small");
  expect(catalog.format("{!choose:1000:1000:small:large:huge}"), "large");
  expect(catalog.format("{!choose:1000000000:1000:small:large:huge}"), "huge");
  expect(catalog.format("{!choose:nan:1000:first:middle:last}"), "last");
  expect(catalog.format("{!choose:1:nan:first:middle:last}"), "last");
  expect(catalog.format("{!choose:-inf:1000:first:middle:last}"), "first");
  expect(catalog.format("{!choose:1:0:first:middle:last}"), "last");
  RandomProbe probe;
  const TranslationContext random_context{false, &probe, random_probe};
  expect(catalog.format("{!rand:2:1}", {}, random_context), "-7");
  assert(probe.minimum == 2 && probe.maximum == 1 && probe.calls == 1);
  assert(catalog.format("{!math:1:^:2}").error ==
         TranslationError::invalid_operation);
  assert(catalog.format("{!unknown}").error ==
         TranslationError::unknown_function);
  assert(catalog.format("bad {0").error ==
         TranslationError::invalid_template);
}

void embedded_templates() {
  LocalizationCatalog catalog;
  const auto report = catalog.load_resources(resources());
  assert(report.loaded > 10'000);
  assert(report.invalid == 0);
  const Arguments name{std::string("<A>")};
  expect(catalog.translate("Chat/Revived", name), "You were revived by &lt;A&gt;.");
  const Arguments days{std::uint32_t(2)};
  expect(catalog.translate("UI/Time/Days", days), "2 days");
  const Arguments time{60.01};
  expect(catalog.format("{0:time}", time), "1 minute");
  const Arguments fractional{1.5};
  expect(catalog.format("{0:tooltipTime}", fractional), "1.5 seconds");
  const Arguments large{1250.0};
  expect(catalog.format("{0:short}", large), "1.2k");
  expect(catalog.format("{0:tooltip}", large), "1.2k");
  expect(catalog.format("{0:tooltip}", large,
                        TranslationContext{.alt_pressed = true}),
         "1250");
  const Arguments negative_large{-1250.0};
  expect(catalog.format("{0:tooltip}", negative_large), "-1250");
  expect(catalog.format("{0:perc}", fractional), "150");
  const Arguments percentage{12.50125};
  expect(catalog.format("{0:perc}", percentage), "1250");
  expect(catalog.format("{0:perc}", percentage,
                        TranslationContext{.alt_pressed = true}), "1250.12");
  const Arguments petal{
      TranslationEntity{TranslationEntity::Kind::petal, 4, 2},
      std::string("Player")};
  expect(catalog.translate("Chat/PetalCraftedNamed", petal),
         "A Rare Square has been crafted by Player!");
  const Arguments rose{TranslationEntity{TranslationEntity::Kind::petal, 5, 9}};
  expect(catalog.translate("Chat/PetalCraftedUnnamed", rose),
         "The Unique Rose has been forged!");
  assert(catalog.format("{0:rarity:is-unique}", rose).error ==
         TranslationError::invalid_argument);
  assert(catalog.select_locale("pt_BR"));
  const Arguments fragment{
      TranslationEntity{TranslationEntity::Kind::petal, 94, 0}};
  const auto fragment_name = catalog.translate("UI/Petal/SortName", fragment);
  assert(fragment_name.text == "Fragment");
  assert(fragment_name.error == TranslationError::invalid_argument);
  const Arguments mjolnir{
      TranslationEntity{TranslationEntity::Kind::petal, 94, 9}};
  const auto unique_name = catalog.translate("UI/Petal/SortName", mjolnir);
  assert(unique_name.text == "Mj\u00f6lnir");
  assert(unique_name.error == TranslationError::invalid_argument);
  assert(catalog.select_locale("en_US"));
  const Arguments unknown{
      TranslationEntity{TranslationEntity::Kind::petal, 999, 255}};
  expect(catalog.format("{0:base}/{0:rarity}", unknown), "none/?");
  const Arguments mob{
      TranslationEntity{TranslationEntity::Kind::mob, 1, 7}, std::string("")};
  expect(catalog.translate("Chat/MobSpawnedHere", mob),
         "Something mountain-like appears in the distance...");
  const Arguments summon{
      TranslationEntity{TranslationEntity::Kind::mob, 1, 7},
      std::string("sacrifice")};
  expect(catalog.translate("Chat/MobSpawnedHere", summon),
         "A Super Rock has been summoned!");
  const Arguments achievement{std::string("5"), std::uint32_t(7)};
  expect(catalog.translate("UI/Achievements/Description", achievement),
         "Get to level 7.");

  assert(catalog.select_locale("ru_RU"));
  const Arguments two_minutes{120.0};
  expect(catalog.format("{0:time:nominative}", two_minutes),
         "2 \u043c\u0438\u043d\u0443\u0442\u044b");
  const Arguments eleven_minutes{660.0};
  expect(catalog.format("{0:time:accusative}", eleven_minutes),
         "11 \u043c\u0438\u043d\u0443\u0442");
  const Arguments one_minute{60.0};
  expect(catalog.format("{0:time:accusative}", one_minute),
         "1 \u043c\u0438\u043d\u0443\u0442\u0443");

  assert(catalog.select_locale("zh_CN"));
  expect(catalog.format("{0:time}", one_minute), "1\u5206\u949f");
  expect(catalog.format("{0:time:left}", one_minute), "\u57281\u5206\u949f\u540e");
  const Arguments ten_thousand{10'000.0};
  expect(catalog.format("{0:short}", ten_thousand), "1\u4e07");
  const Arguments chinese_tooltip{1250.125};
  expect(catalog.format("{0:tooltip}", chinese_tooltip), "1250");
  const Arguments now{0.0};
  expect(catalog.format("{0:time}", now), "\u7acb\u5373");
  expect(catalog.format("{0:time:left}", now), "\u7acb\u5373");
}

}  // namespace

int main() {
  catalog_loading();
  references_and_mapping();
  formatting_and_selectors();
  embedded_templates();
}
