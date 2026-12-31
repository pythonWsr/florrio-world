#include "ui/tooltip_quantity.hpp"

#include <array>
#include <cassert>
#include <cstdint>
#include <limits>
#include <string>
#include <utility>

using florr::client::core::LocalizationCatalog;
using florr::client::ui::TooltipQuantityFormatter;

namespace {

void ordinary() {
  LocalizationCatalog catalog;
  catalog.load_resources(florr::client::core::resources());
  TooltipQuantityFormatter owner(catalog);
  const std::array<std::pair<std::int32_t, const char*>, 12> cases{{
      {std::numeric_limits<std::int32_t>::min(), "-2147483648"},
      {-1, "-1"}, {0, "0"}, {999, "999"}, {1000, "1k"},
      {1001, "1.0k"}, {1050, "1.1k"}, {9999, "10.0k"},
      {10000, "10k"}, {999999, "999k"}, {1000000, "1m"},
      {std::numeric_limits<std::int32_t>::max(), "2147m"},
  }};
  for (const auto& [value, expected] : cases) assert(owner.format(value) == expected);
}

void cached_grouping() {
  LocalizationCatalog catalog;
  catalog.load("en_US", "test.txt",
      "UI/Tooltip/Grouping=10\nUI/Tooltip/Group0=A{0}\n"
      "UI/Tooltip/Group1=B{0}\nUI/Tooltip/Group2=C{0}\n");
  catalog.load("xx", "test.txt",
      "UI/Tooltip/Grouping=100\nUI/Tooltip/Group0=X{0}\n"
      "UI/Tooltip/Group1=Y{0}\nUI/Tooltip/Group2=Z{0}\n");
  TooltipQuantityFormatter first(catalog);
  assert(first.format(12) == "B1.2");
  assert(catalog.select_locale("xx"));
  assert(first.format(12) == "Y1.2");
  TooltipQuantityFormatter second(catalog);
  assert(second.format(12) == "X12");
  catalog.load("xx", "changed.txt", "UI/Tooltip/Grouping=2\nUI/Tooltip/Group1=T{0}\n");
  assert(first.format(12) == "T1.2");
  assert(second.format(12) == "X12");
}

void parsing_and_wrapping() {
  for (const auto source : {"", "+10", "-10", " 10", "4294967296"}) {
    LocalizationCatalog catalog;
    catalog.load("en_US", "test.txt", std::string("UI/Tooltip/Grouping=") +
        source + "\nUI/Tooltip/Group0={0}\nUI/Tooltip/Group1={0}k\n"
        "UI/Tooltip/Group2={0}m\n");
    TooltipQuantityFormatter owner(catalog);
    assert(owner.format(1001) == "1.0k");
  }
  for (const auto source : {"00010tail", "10\ttail"}) {
    LocalizationCatalog catalog;
    catalog.load("en_US", "test.txt", std::string("UI/Tooltip/Grouping=") +
        source + "\nUI/Tooltip/Group0={0}\nUI/Tooltip/Group1={0}k\n"
        "UI/Tooltip/Group2={0}m\n");
    TooltipQuantityFormatter owner(catalog);
    assert(owner.format(15) == "1.5k");
  }
  LocalizationCatalog catalog;
  catalog.load("en_US", "test.txt",
      "UI/Tooltip/Grouping=4294967295\nUI/Tooltip/Group0={0}\n"
      "UI/Tooltip/Group1={0}k\nUI/Tooltip/Group2={0}m\n");
  TooltipQuantityFormatter owner(catalog);
  assert(owner.format(0) == "0k");
  assert(owner.format(1001) == "1001m");
}

void bounded_bytes() {
  LocalizationCatalog catalog;
  catalog.load("en_US", "test.txt",
      "UI/Tooltip/Grouping=1000\nUI/Tooltip/Group0=" +
      std::string(30, 'x') + "\xc3\xa9{0}\n");
  TooltipQuantityFormatter owner(catalog);
  assert(owner.format(1) == std::string(30, 'x') + "\xc3");
  std::string source = "UI/Tooltip/Group0=before";
  source.push_back('\0');
  source += "after{0}\n";
  catalog.load("en_US", "nul.txt", source);
  assert(owner.format(1) == std::string("before\0after1", 13));
}

}  // namespace

int main() {
  ordinary();
  cached_grouping();
  parsing_and_wrapping();
  bounded_bytes();
}
