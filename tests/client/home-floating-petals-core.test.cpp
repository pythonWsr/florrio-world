#include "browser/home_floating_petals.hpp"

#include <algorithm>
#include <bit>
#include <cassert>
#include <cstdint>
#include <memory>
#include <vector>

namespace {

using namespace florr::client;

struct Observations {
  unsigned created{};
  unsigned reset{};
  unsigned destroyed{};
  std::vector<browser::HomeFloatingPetalDraw> draws;
};

class Renderer final : public browser::HomeFloatingPetalRenderer {
 public:
  explicit Renderer(Observations& observations) : observations_(observations) {
    ++observations_.created;
  }
  ~Renderer() override { ++observations_.destroyed; }
  void reset(float delta) noexcept override {
    assert(delta == 0.0f);
    ++observations_.reset;
  }
  void draw(render::CanvasCommands&, std::uint32_t surface,
            const browser::HomeFloatingPetalDraw& frame) noexcept override {
    assert(surface == 77);
    observations_.draws.push_back(frame);
  }

 private:
  Observations& observations_;
};

class Factory final : public browser::HomeFloatingPetalRendererFactory {
 public:
  explicit Factory(Observations& observations) : observations_(observations) {}
  bool supports(net::TypeRarity descriptor) const noexcept override {
    return browser::has_basic_home_petal_renderer(descriptor);
  }
  std::unique_ptr<browser::HomeFloatingPetalRenderer> create(
      net::TypeRarity descriptor) override {
    assert(descriptor.type == 1);
    return std::make_unique<Renderer>(observations_);
  }

 private:
  Observations& observations_;
};

constexpr input::Affine identity{1, 0, 0, 1, 0, 0};

void exact_first_spawn_and_draw_context() {
  core::ClientRandom random{{true, 1, true}, {}};
  Observations observations;
  Factory factory{observations};
  browser::HomeFloatingPetals petals{random, factory};
  petals.set_time_origin(1000);
  const auto commands = std::make_unique<render::CanvasCommands>();
  assert(petals.frame(*commands, 77, identity, {1280, 720}, 1000, 0));
  assert(petals.petals().empty() && observations.created == 0);
  assert(petals.frame(*commands, 77, identity, {1280, 720}, 1016, 16));
  assert(petals.petals().size() == 1);
  assert(std::bit_cast<std::uint32_t>(petals.spawn_timer()) == 1139933184u);
  assert(random.state().engine_state == 407355683u);
  const auto& state = petals.petals()[0].state;
  assert(std::bit_cast<std::uint32_t>(state.x) == 3258727828u);
  assert(std::bit_cast<std::uint32_t>(state.base_y) == 1138394006u);
  assert(std::bit_cast<std::uint32_t>(state.scale) == 1072377978u);
  assert(std::bit_cast<std::uint32_t>(state.phase) == 1086496378u);
  assert(std::bit_cast<std::uint32_t>(state.angle) == 1067365274u);
  assert(observations.created == 1 && observations.reset == 1);
  assert(observations.draws.size() == 1);
  const auto& draw = observations.draws[0];
  assert(draw.delta_ms == 16);
  assert(draw.local_position.x == state.x / state.scale);
  assert(draw.local_position.y == state.base_y / state.scale);
  assert(draw.transform[5] != state.base_y);
  assert(petals.frame(*commands, 77, identity, {1280, 720}, 1500, 484));
  assert(petals.spawn_timer() == 0 && observations.created == 1);
  assert(petals.frame(*commands, 77, identity, {1280, 720}, 1500, 0));
  assert(observations.created == 1);
}

void capacity_rng_and_renderer_ownership() {
  core::ClientRandom random{{true, 42, true}, {}};
  Observations observations;
  Factory factory{observations};
  const auto commands = std::make_unique<render::CanvasCommands>();
  {
    browser::HomeFloatingPetals petals{random, factory};
    assert(petals.frame(*commands, 77, identity, {10000000, 720}, 21001, 20001));
    assert(petals.petals().size() == browser::HomeFloatingPetals::capacity);
    assert(observations.created == 40 && observations.reset == 40);
    auto expected = 42u;
    for (unsigned draw = 0; draw < 240; ++draw)
      expected = core::advance_random_state(expected);
    assert(random.state().engine_state == expected);
    const auto state_at_capacity = random.state().engine_state;
    commands->clear();
    assert(petals.frame(*commands, 77, identity, {10000000, 720}, 71001, 50000));
    assert(petals.petals().size() == 40);
    assert(random.state().engine_state == state_at_capacity);
    assert(petals.spawn_timer() == 499);
    commands->clear();
    assert(petals.frame(*commands, 77, identity, {-50, 720}, 71501, 500));
    assert(petals.petals().empty());
    assert(observations.created == 40 && observations.destroyed == 40);
    assert(random.state().engine_state == state_at_capacity);
    commands->clear();
    assert(petals.frame(*commands, 77, identity, {1280, 720}, 72001, 500));
    assert(observations.created == 41);
    petals.reset(80000);
    assert(petals.petals().empty() && petals.spawn_timer() == 0);
    assert(observations.destroyed == 41);
  }
  assert(observations.destroyed == observations.created);
}

void metadata_and_explicit_renderer_boundary() {
  constexpr std::uint8_t excluded[]{
      0, 17, 37, 43, 48, 53, 72, 80, 87, 100, 103, 104, 108, 115, 116, 118, 119};
  for (const auto type : excluded)
    assert(!browser::is_home_floating_petal_type(type));
  assert(browser::is_home_floating_petal_type(1));
  assert(browser::is_home_floating_petal_type(117));
  for (std::uint8_t rarity = 0; rarity < 10; ++rarity)
    assert(browser::make_basic_home_petal_renderer({1, rarity}));
  assert(!browser::make_basic_home_petal_renderer({2, 0}));
  assert(!browser::make_basic_home_petal_renderer({1, 10}));
  for (const std::uint8_t type : {1, 2, 5, 7, 10, 12}) {
    for (std::uint8_t rarity = 0; rarity < 10; ++rarity)
      assert(browser::make_home_circle_petal_renderer({type, rarity}));
  }
  assert(!browser::make_home_circle_petal_renderer({3, 0}));
  assert(!browser::make_home_circle_petal_renderer({5, 10}));
}

void circle_commands() {
  struct Circle {
    std::uint8_t type;
    float radius;
    std::array<std::uint8_t, 3> outer;
    std::array<std::uint8_t, 3> inner;
  };
  constexpr Circle circles[]{
      {1, 10.0f, {207, 207, 207}, {255, 255, 255}},
      {2, 7.0f, {207, 207, 207}, {255, 255, 255}},
      {5, 10.0f, {207, 120, 163}, {255, 148, 201}},
      {7, 6.0f, {167, 96, 177}, {206, 118, 219}},
      {10, 7.0f, {167, 96, 177}, {206, 118, 219}},
      {12, 7.0f, {206, 207, 163}, {254, 255, 201}},
  };
  const auto expected = std::make_unique<render::CanvasCommands>();
  const auto actual = std::make_unique<render::CanvasCommands>();
  for (const auto& circle : circles) {
    expected->clear();
    expected->begin_path(77);
    expected->set_transform(77, identity);
    expected->arc(77, 0, 0, circle.radius + 1.5f, 0, 0x1.921fb6p+2f, false);
    expected->set_fill_color(77, circle.outer[0], circle.outer[1], circle.outer[2]);
    expected->fill(77);
    expected->begin_path(77);
    expected->arc(77, 0, 0, circle.radius - 1.5f, 0, 0x1.921fb6p+2f, false);
    expected->set_fill_color(77, circle.inner[0], circle.inner[1], circle.inner[2]);
    expected->fill(77);
    for (std::uint8_t rarity = 0; rarity < 10; ++rarity) {
      actual->clear();
      auto renderer = browser::make_home_circle_petal_renderer({circle.type, rarity});
      renderer->reset(0);
      renderer->draw(*actual, 77, {.transform = identity});
      assert(std::ranges::equal(actual->command_bytes(), expected->command_bytes()));
    }
  }
}

void incomplete_renderer_coverage_preserves_all_state() {
  core::ClientRandom random{{true, 42, true}, {}};
  browser::HomeCirclePetalRendererFactory factory;
  browser::HomeFloatingPetals petals{random, factory};
  const auto commands = std::make_unique<render::CanvasCommands>();
  browser::HomePetalInventory inventory{};
  inventory[1 * 10 + 9] = 1;
  inventory[17 * 10 + 9] = 0xffffffffu;
  inventory[0 * 10 + 9] = 0xffffffffu;
  inventory[5 * 10 + 0] = 1;
  assert(!petals.missing_renderer(&inventory));
  assert(petals.frame(*commands, 77, identity, {1280, 720}, 1001, 1, &inventory));
  const auto timer = petals.spawn_timer();
  const auto state = random.state();
  const auto count = petals.petals().size();
  const auto angle = petals.petals()[0].state.angle;
  commands->clear();
  inventory[6 * 10 + 3] = 1;
  const auto missing = petals.missing_renderer(&inventory);
  assert(missing && missing->type == 6 && missing->rarity == 3);
  assert(!petals.frame(*commands, 77, identity, {1280, 720}, 1002, 1, &inventory));
  assert(petals.spawn_timer() == timer);
  assert(random.state().engine_state == state.engine_state);
  assert(petals.petals().size() == count && petals.petals()[0].state.angle == angle);
  assert(commands->command_size() == 0);
}

}  // namespace

int main() {
  exact_first_spawn_and_draw_context();
  capacity_rng_and_renderer_ownership();
  metadata_and_explicit_renderer_boundary();
  circle_commands();
  incomplete_renderer_coverage_preserves_all_state();
}
