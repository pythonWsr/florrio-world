#include "ui/grouped_quantity.hpp"

#include <array>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <limits>
#include <string>
#include <utility>

using florr::client::core::LocalizationCatalog;
using florr::client::ui::GroupedQuantityFormatter;

namespace {

void load(LocalizationCatalog& catalog, std::string grouping) {
  catalog.load("en_US", "grouped-quantity.txt",
      "UI/Tooltip/Grouping=" + grouping +
      "\nUI/Tooltip/Group0={0}\nUI/Tooltip/Group1={0}k\n"
      "UI/Tooltip/Group2={0}m\nUI/Tooltip/Group3={0}b\n");
}

void ordinary() {
  LocalizationCatalog catalog;
  load(catalog, "1000");
  GroupedQuantityFormatter formatter(catalog);
  const std::array<std::pair<double, const char*>, 15> cases{{
      {-0.0, "-0"}, {0, "0"}, {999, "999"}, {1000, "1k"},
      {1001, "1.0k"}, {1050, "1.1k"}, {99999, "100.0k"},
      {100001, "100k"}, {1000001, "1.0m"}, {9999999, "10.0m"},
      {10000001, "10m"}, {1000000001, "1.0b"},
      {10000000001, "10b"}, {4294967295.0, "4.3b"}, {-1001, "-1.0k"},
  }};
  for (const auto& [quantity, expected] : cases)
    assert(formatter.format(quantity) == expected);
}

void initialization_and_capacity() {
  LocalizationCatalog catalog;
  load(catalog, "10");
  GroupedQuantityFormatter formatter(catalog);
  assert(formatter.format(12, 0).empty());
  assert(formatter.format(12, 1).empty());
  assert(formatter.format(-12, 2) == "-");
  load(catalog, "100");
  assert(formatter.format(12) == "12");
  load(catalog, "10");
  assert(formatter.format(12) == "12");
  assert(formatter.format(-1234, 2) == "-");
  assert(formatter.format(-1234, 3) == "-1");
  assert(formatter.format(-1234, 4) == "-12");
}

void parsing_and_wrapping() {
  for (const auto grouping : {"", "+10", "-10", " 10",
                              "18446744073709551616"}) {
    LocalizationCatalog catalog;
    load(catalog, grouping);
    GroupedQuantityFormatter formatter(catalog);
    assert(formatter.format(1001) == "1.0k");
  }
  LocalizationCatalog catalog;
  load(catalog, "00010tail");
  GroupedQuantityFormatter parsed(catalog);
  assert(parsed.format(15) == "2k");
  load(catalog, "4294967296");
  GroupedQuantityFormatter wrapped(catalog);
  assert(wrapped.format(4294967296.0) == "infb");
  load(catalog, "0");
  GroupedQuantityFormatter zero(catalog);
  assert(zero.format(1) == "infb");
}

void bounded_bytes() {
  LocalizationCatalog catalog;
  load(catalog, "1000");
  catalog.load("en_US", "long.txt",
      "UI/Tooltip/Group0=" + std::string(62, 'x') + "\xc3\xa9{0}\n");
  GroupedQuantityFormatter formatter(catalog);
  assert(formatter.format(1) == std::string(62, 'x') + "\xc3");
  std::string source = "UI/Tooltip/Group0=before";
  source.push_back('\0');
  source += "after{0}\n";
  catalog.load("en_US", "nul.txt", source);
  assert(formatter.format(1) == std::string("before\0after1", 13));
}

}  // namespace

int main() {
  ordinary();
  initialization_and_capacity();
  parsing_and_wrapping();
  bounded_bytes();
}
