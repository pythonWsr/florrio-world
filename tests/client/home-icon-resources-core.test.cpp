#include "ui/home_icon_resources.hpp"

#include <array>
#include <cassert>
#include <cstddef>

using namespace florr::client::ui;

int main() {
  constexpr std::array<std::size_t, 10> lengths{
      593, 996, 2092, 335, 639, 205, 62, 410, 1848, 522};
  const auto resources = home_icon_resources();
  assert(resources.size() == lengths.size());
  for (std::size_t index = 0; index < resources.size(); ++index) {
    const auto& resource = resources[index];
    assert(static_cast<std::size_t>(resource.id) == index);
    assert(resource.text.size() == lengths[index]);
    assert(home_icon_resource(resource.id).data() == resource.text.data());
    assert(resource.text.find('\0') == std::string_view::npos);
    for (const auto character : resource.text) {
      assert(character >= 32 && character <= 126);
    }
  }
  assert(home_icon_resource(static_cast<HomeIconResource>(10)).empty());
  assert(home_icon_resource(static_cast<HomeIconResource>(255)).empty());
  assert(home_icon_resources().data() == resources.data());
}
