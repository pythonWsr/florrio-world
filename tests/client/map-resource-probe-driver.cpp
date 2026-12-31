#include "world/map_resource.hpp"

#include <cstdint>
#include <iostream>
#include <vector>

int main() {
  using namespace florr::client::world;
  MapResourceDescriptorCache cache;
  std::vector<MapResourceDescriptorOwner> owners;
  std::uint32_t kind{}, seed{};
  while (std::cin >> kind >> seed) {
    owners.emplace_back();
    owners.back().replace({static_cast<std::uint16_t>(kind), seed});
    const auto resource = owners.back().resolve(cache);
    const auto same = resource && resource == owners.back().resolve(cache);
    std::size_t group{};
    if (resource) {
      for (; group + 1 < owners.size(); ++group) {
        if (owners[group].resolved() == resource) {
          break;
        }
      }
      const auto& definition = resource->definition;
      const auto camera = camera_map_resource(definition);
      std::cout << "1 " << definition.name << ' ' << definition.columns << ' ' << definition.rows
                << ' ' << definition.tile_width << ' ' << definition.tile_height << ' '
                << definition.repeat_border << ' ' << camera.extents.extent_x_a << ' '
                << camera.extents.extent_x_b << ' ' << camera.extents.extent_y_a << ' '
                << camera.extents.extent_y_b << ' ' << camera.bounds_disabled;
    } else {
      std::cout << "0 - 0 0 0 0 0 0 0 0 0 0";
    }
    std::cout << ' ' << same << ' ' << group << '\n';
  }
}
