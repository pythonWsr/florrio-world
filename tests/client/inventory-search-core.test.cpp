#include "ui/inventory_search.hpp"

#include <cassert>
#include <string>

using namespace florr::client;

int main() {
  assert(ui::normalize_inventory_search_text(" \t\n\f\rA \v B") == "a\vb");
  assert(ui::normalize_inventory_search_text("Cr\u00e8me \uff21\u00df") == "cremeass");
  assert(ui::normalize_inventory_search_text(std::string("A\0B", 3)) ==
         std::string("a\0b", 3));
  assert(ui::normalize_inventory_search_text("\xff").empty());
  core::LocalizationCatalog catalog;
  catalog.load_resources(core::resources());
  ui::InventorySearch search;
  assert(search.query().empty());
  assert(search.matches({5, 9}, catalog));
  search.set_query("MJ\u00d6LNIR");
  assert(search.query() == "mjolnir");
  assert(search.matches({94, 9}, catalog));
  assert(!search.matches({94, 0}, catalog));
  search.set_query(" \t\r\n\f");
  assert(search.query().empty());
  assert(search.matches({255, 255}, catalog));

  core::LocalizationCatalog synthetic;
  synthetic.load("en_US", "search-test.txt",
      "UI/Petal/Name=Alpha\nUI/Petal/FullName=Beta\nUI/Petal/SortName=Gamma\n");
  ui::InventorySearch persistent;
  persistent.set_query(" \uff21L PH\u00c1B\u00c9TA ");
  assert(!persistent.matches({1, 0}, synthetic));
  persistent.set_query("ALPHA");
  assert(persistent.matches({1, 0}, synthetic));
  assert(persistent.search_text({1, 0}, synthetic) ==
         std::string("alpha\0beta\0gamma", 16));
  persistent.set_query(std::string("ha\0be", 5));
  assert(persistent.matches({1, 0}, synthetic));
  synthetic.load("en_US", "search-test.txt", "UI/Petal/Name=Changed\n");
  persistent.set_query("alpha");
  assert(persistent.matches({1, 0}, synthetic));
  assert(!persistent.matches({2, 0}, synthetic));
  persistent.set_query(std::string("a\0z", 3));
  assert(!persistent.matches({1, 0}, synthetic));
  persistent.set_query("a\vb");
  assert(!persistent.matches({1, 0}, synthetic));

  core::LocalizationCatalog empty;
  empty.load("en_US", "empty.txt",
      std::string("UI/Petal/Name=") + char(0xff) +
          "\nUI/Petal/FullName=\nUI/Petal/SortName=\n");
  ui::InventorySearch rebuild_empty;
  rebuild_empty.set_query("new");
  assert(!rebuild_empty.matches({1, 0}, empty));
  empty.load("en_US", "new.txt", "UI/Petal/Name=New\n");
  assert(rebuild_empty.matches({1, 0}, empty));
}
