#include "world/world_state.hpp"

#include <cassert>

using florr::client::world::EntityHandle;
using florr::client::world::WorldMutation;
using florr::client::world::WorldState;

int main() {
  WorldState world;
  const EntityHandle first{32769};
  const EntityHandle second{32770};
  const EntityHandle third{32771};

  assert(world.install(first) == WorldMutation::installed);
  assert(world.install(second) == WorldMutation::installed);
  assert(world.install(third) == WorldMutation::installed);

  world.begin_web_update();
  assert(world.install_web(first, 1) == WorldMutation::installed);
  assert(world.install_web(second, 2) == WorldMutation::installed);
  assert(world.install_web(third, 3) == WorldMutation::installed);
  assert(world.web_count() == 3);
  assert(world.web_handle(0) == first);
  assert(world.web_handle(1) == second);
  assert(world.web_handle(2) == third);

  const auto first_tick = world.web(first)->attached_tick;
  assert(first_tick != 0);
  assert(world.web(second)->attached_tick == first_tick);
  world.web(second)->animation.progress = 0.25f;
  world.web(second)->animation.phase_ms = 13.0f;
  assert(world.set_web_value(second, 255) == WorldMutation::updated);
  assert(world.web_value(second) == 255);
  assert(world.web(second)->animation.progress == 0.25f);
  assert(world.web(second)->animation.phase_ms == 13.0f);
  assert(world.web(second)->attached_tick == first_tick);

  assert(world.remove_web(second) == WorldMutation::removed);
  assert(!world.has_web(second));
  assert(world.web_count() == 2);
  assert(world.web_handle(0) == first);
  assert(world.web_handle(1) == third);
  assert(world.web(third)->pool_index == 1);
  assert(world.remove_web(second) == WorldMutation::ignored);
  assert(world.remove_web(EntityHandle{2}) == WorldMutation::rejected);

  const EntityHandle replacement{65538};
  assert(world.install(replacement) == WorldMutation::installed);
  world.begin_web_update();
  assert(world.install_web(replacement, 7) == WorldMutation::installed);
  assert(world.web(replacement)->animation.progress == 0.0f);
  assert(world.web(replacement)->animation.phase_ms == 0.0f);
  assert(world.web(replacement)->attached_tick != first_tick);
  assert(world.web_count() == 3);
  assert(world.web_handle(2) == replacement);
  assert(world.web_for_draw(second) == world.web(replacement));
  assert(world.remove_web(second) == WorldMutation::ignored);

  assert(world.install(EntityHandle{98306}) == WorldMutation::installed);
  assert(world.web_count() == 2);
  assert(!world.has_web(EntityHandle{98306}));
  assert(!world.has_web(replacement));

  world.reset();
  assert(world.web_count() == 0);
  return 0;
}
