#include "ui/inventory_type_order.hpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <numeric>
#include <string>

using namespace florr::client;

int main() {
  assert(ui::inventory_sort_key_less("a", "aa"));
  assert(!ui::inventory_sort_key_less("aa", "a"));
  assert(!ui::inventory_sort_key_less("a", "a"));
  assert(ui::inventory_sort_key_less("z", "\xc3\xa9"));
  assert(ui::inventory_sort_key_less("\xc3\xa9", "\xe4\xb8\xad"));
  assert(ui::inventory_sort_key_less(std::string("a\0a", 3),
                                     std::string("a\0b", 3)));
  core::LocalizationCatalog catalog;
  catalog.load_resources(core::resources());
  assert(catalog.select_locale("pt_BR"));
  assert(ui::inventory_type_sort_key(catalog, 94) == "fragment");
  assert(catalog.select_locale("en_US"));
  ui::InventoryTypeOrder cache;
  assert(cache.dirty());
  const auto ordered = cache.types(catalog);
  assert(!cache.dirty());
  std::array<std::uint8_t, 118> saved;
  std::copy(ordered.begin(), ordered.end(), saved.begin());
  for (std::size_t index = 1; index < ordered.size(); ++index) {
    assert(!ui::inventory_sort_key_less(
        ui::inventory_type_sort_key(catalog, ordered[index]),
        ui::inventory_type_sort_key(catalog, ordered[index - 1])));
  }
  catalog.load("en_US", "sort-test.txt", "UI/Petal/SortName=same\n");
  assert(std::equal(cache.types(catalog).begin(), cache.types(catalog).end(),
                    saved.begin()));
  cache.invalidate();
  assert(cache.dirty());
  const auto equal = cache.types(catalog);
  for (std::size_t index = 0; index < equal.size(); ++index)
    assert(equal[index] == index + 1);
  catalog.load("en_US", "sort-invalid.txt",
               std::string("UI/Petal/SortName=") + char(0xff) + "\n");
  cache.invalidate();
  assert(ui::inventory_type_sort_key(catalog, 1).empty());
  const auto invalid = cache.types(catalog);
  for (std::size_t index = 0; index < invalid.size(); ++index)
    assert(invalid[index] == index + 1);
}
