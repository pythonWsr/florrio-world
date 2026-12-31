#include "world/map_resource.hpp"

#include <cassert>
#include <cstdint>
#include <memory>

namespace {

using namespace florr::client::world;

void catalog_retains_original_metadata() {
  for (std::uint16_t kind = 0; kind < map_resource_kind_count; ++kind) {
    const auto definition = map_resource_definition(kind);
    assert(definition && !definition->name.empty());
    assert(definition->columns && definition->rows);
    assert(definition->tile_width == 512 && definition->tile_height == 512);
  }
  assert(!map_resource_definition(absent_map_resource));
  assert(!map_resource_definition(map_resource_kind_count));
  const auto training = *map_resource_definition(0);
  assert(training.name == "training_grounds" && training.columns == 30);
  assert(training.rows == 45 && training.repeat_border);
  const auto garden = *map_resource_definition(1);
  assert(garden.name == "garden" && garden.columns == 121 && garden.rows == 121);
  assert(!garden.repeat_border);
  const auto pyramid = *map_resource_definition(20);
  const auto battle_pyramid = *map_resource_definition(28);
  assert(pyramid.name == "pyramid" && pyramid.columns == 63 && pyramid.rows == 63);
  assert(battle_pyramid.name == "br/pyramid");
  assert(battle_pyramid.columns == 23 && battle_pyramid.rows == 23);
}

void camera_adapter_uses_named_dimensions_and_repeat_border() {
  const auto finite = camera_map_resource(*map_resource_definition(1));
  assert(finite.extents.extent_x_a == 121 && finite.extents.extent_x_b == 512);
  assert(finite.extents.extent_y_a == 121 && finite.extents.extent_y_b == 512);
  assert(!finite.bounds_disabled);
  const auto repeating = camera_map_resource(*map_resource_definition(0));
  assert(repeating.bounds_disabled);
  const auto asymmetric = camera_map_resource({"test", 1, 2, 3, 4, true});
  assert(asymmetric.extents.extent_x_a == 1 && asymmetric.extents.extent_x_b == 3);
  assert(asymmetric.extents.extent_y_a == 2 && asymmetric.extents.extent_y_b == 4);
}

void component_resolution_is_lazy_and_locally_retained() {
  MapResourceDescriptorCache cache;
  MapResourceDescriptorOwner owner;
  assert(!owner.resolved() && !owner.resolve(cache));
  owner.replace({1, 123});
  assert(!owner.resolved());
  const auto first = owner.resolve(cache);
  assert(first && (first->key == MapResourceKey{1, 123}));
  assert(owner.resolve(cache) == first);
  owner.replace({absent_map_resource, 456});
  assert(!owner.resolved() && !owner.resolve(cache));
}

void cache_shares_only_the_latest_seed_for_each_kind() {
  MapResourceDescriptorCache cache;
  const auto first = cache.resolve({1, 0});
  const auto same = cache.resolve({1, 0});
  assert(first && same == first);
  const auto next_seed = cache.resolve({1, 1});
  assert(next_seed && next_seed != first);
  const auto switched_back = cache.resolve({1, 0});
  assert(switched_back != first && switched_back != next_seed);
  assert(switched_back->definition == first->definition);
  const auto other_kind = cache.resolve({2, 1});
  assert(other_kind && other_kind != next_seed);
  assert(cache.resolve({1, 0}) == switched_back);
  assert(cache.resolve({2, 1}) == other_kind);
  assert(!cache.resolve({absent_map_resource, 0}));
  assert(!cache.resolve({30, 0}));
}

void weak_cache_does_not_extend_resource_lifetime() {
  MapResourceDescriptorCache cache;
  std::weak_ptr<const MapResourceDescriptor> lifetime;
  {
    MapResourceDescriptorOwner owner;
    owner.replace({1, 42});
    const auto resolved = owner.resolve(cache);
    auto shared = cache.resolve({1, 42});
    assert(shared.get() == resolved);
    lifetime = shared;
    shared.reset();
    assert(!lifetime.expired());
    owner.replace({1, 42});
    assert(lifetime.expired());
    assert(owner.resolve(cache));
  }
  const auto fresh = cache.resolve({1, 42});
  lifetime = fresh;
  assert(!lifetime.expired());
}

void component_pool_retains_dense_order_and_exact_identity() {
  MapResourcePool pool;
  const MapIdentity first{32774}, middle{32770}, last{32775}, next{65542};
  assert(!pool.install({0}) && !pool.install({32767}));
  assert(pool.install(first) && pool.install(middle) && pool.install(last));
  assert(pool.install(middle) && pool.identities().size() == 3);
  assert(pool.first_identity() == first);
  assert(!pool.install(next) && !pool.remove(next));
  assert(pool.remove(middle));
  assert(pool.identities()[0] == first && pool.identities()[1] == last);
  assert(pool.remove(first) && pool.first_identity() == last);
  assert(pool.install(next));
  assert(pool.identities()[1] == next);
  assert((pool.key(next) == MapResourceKey{absent_map_resource, 0}));
  pool.reset();
  assert(pool.identities().empty() && !pool.first_identity());
}

void component_pool_update_is_lazy_and_does_not_select_a_later_resource() {
  MapResourceDescriptorCache cache;
  MapResourcePool pool;
  const MapIdentity first{32769}, second{32770};
  assert(pool.install(first) && pool.replace(second, {1, 42}));
  assert(pool.first_identity() == first);
  assert(!pool.resolve(*pool.first_identity(), cache));
  assert(!pool.resolved(second));
  assert(pool.replace(first, {1, 42}));
  const auto resource = pool.resolve(first, cache);
  assert(resource && pool.resolve(second, cache) == resource);
  assert(pool.install(first) && pool.resolved(first) == resource);
  assert(pool.replace(first, {1, 42}) && !pool.resolved(first));
  assert(pool.resolve(first, cache) == resource);
  assert(pool.replace(first, {1, 43}) && !pool.resolved(first));
  assert(pool.resolve(first, cache) != resource);
  assert(!pool.replace({65537}, {1, 42}));
  assert(pool.remove(first));
  assert(pool.first_identity() == second && pool.resolved(second) == resource);
}

}  // namespace

int main() {
  catalog_retains_original_metadata();
  camera_adapter_uses_named_dimensions_and_repeat_border();
  component_resolution_is_lazy_and_locally_retained();
  cache_shares_only_the_latest_seed_for_each_kind();
  weak_cache_does_not_extend_resource_lifetime();
  component_pool_retains_dense_order_and_exact_identity();
  component_pool_update_is_lazy_and_does_not_select_a_later_resource();
}
