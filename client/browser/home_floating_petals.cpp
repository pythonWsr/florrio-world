#include "browser/home_floating_petals.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <utility>

namespace florr::client::browser {
namespace {

constexpr float full_turn = 0x1.921fb6p+2f;

struct HomeCircleStyle {
  std::uint8_t type;
  float radius;
  std::array<std::uint8_t, 3> color;
};

constexpr std::array home_circle_styles{
    HomeCircleStyle{1, 10.0f, {255, 255, 255}},
    HomeCircleStyle{2, 7.0f, {255, 255, 255}},
    HomeCircleStyle{5, 10.0f, {255, 148, 201}},
    HomeCircleStyle{7, 6.0f, {206, 118, 219}},
    HomeCircleStyle{10, 7.0f, {206, 118, 219}},
    HomeCircleStyle{12, 7.0f, {254, 255, 201}},
};

const HomeCircleStyle* home_circle_style(net::TypeRarity descriptor) noexcept {
  if (descriptor.rarity >= 10) return nullptr;
  for (const auto& style : home_circle_styles) {
    if (descriptor.type == style.type) return &style;
  }
  return nullptr;
}

input::Affine translated(const input::Affine& matrix, float x, float y) noexcept {
  const auto [a, b, c, d, left, top] = matrix;
  const float zero_x = left * 0.0f;
  const float zero_y = top * 0.0f;
  return {zero_x + (a + c * 0.0f), zero_y + (b + d * 0.0f),
          zero_x + (a * 0.0f + c), zero_y + (b * 0.0f + d),
          left + (a * x + c * y), top + (b * x + d * y)};
}

input::Affine scaled(const input::Affine& matrix, float scale) noexcept {
  const auto [a, b, c, d, left, top] = matrix;
  return {left * 0.0f + (a * scale + c * 0.0f),
          top * 0.0f + (b * scale + d * 0.0f),
          left * 0.0f + (a * 0.0f + c * scale),
          top * 0.0f + (b * 0.0f + d * scale),
          left + (a * 0.0f + c * 0.0f),
          top + (b * 0.0f + d * 0.0f)};
}

input::Affine rotated(const input::Affine& matrix, float angle) noexcept {
  const auto [a, b, c, d, left, top] = matrix;
  const float cosine = static_cast<float>(std::cos(static_cast<double>(angle)));
  const float sine = static_cast<float>(std::sin(static_cast<double>(angle)));
  return {left * 0.0f + (a * cosine + c * sine),
          top * 0.0f + (b * cosine + d * sine),
          left * 0.0f + (c * cosine - a * sine),
          top * 0.0f + (d * cosine - b * sine),
          left + (a * 0.0f + c * 0.0f),
          top + (b * 0.0f + d * 0.0f)};
}

std::int32_t dimension_plus(std::int32_t dimension,
                            std::uint32_t margin) noexcept {
  return std::bit_cast<std::int32_t>(
      static_cast<std::uint32_t>(dimension) + margin);
}

class HomeCirclePetalRenderer final : public HomeFloatingPetalRenderer {
 public:
  explicit HomeCirclePetalRenderer(const HomeCircleStyle& style) noexcept
      : radius_(style.radius) {
    const auto& color = style.color;
    for (std::size_t index = 0; index < color.size(); ++index) {
      const float channel = static_cast<float>(
          static_cast<double>(color[index]) / 255.0);
      inner_[index] = static_cast<std::uint8_t>(
          static_cast<std::uint32_t>((1.0f * channel + 0.0f) * 255.0f));
      const double dark = std::sqrt(static_cast<double>(inner_[index]) / 255.0) *
          0x1.cccccccp-1;
      outer_[index] = static_cast<std::uint8_t>(
          static_cast<std::uint32_t>(std::round(dark * dark * 255.0)));
    }
  }

  void reset(float) noexcept override {}

  void draw(render::CanvasCommands& commands, std::uint32_t surface,
            const HomeFloatingPetalDraw& frame) noexcept override {
    commands.begin_path(surface);
    commands.set_transform(surface, frame.transform);
    commands.arc(surface, 0.0f, 0.0f, radius_ + 1.5f, 0.0f, full_turn, false);
    commands.set_fill_color(surface, outer_[0], outer_[1], outer_[2]);
    commands.fill(surface);
    commands.begin_path(surface);
    commands.arc(surface, 0.0f, 0.0f, radius_ + -1.5f, 0.0f, full_turn, false);
    commands.set_fill_color(surface, inner_[0], inner_[1], inner_[2]);
    commands.fill(surface);
  }

 private:
  float radius_;
  std::array<std::uint8_t, 3> inner_{};
  std::array<std::uint8_t, 3> outer_{};
};

}  // namespace

bool has_basic_home_petal_renderer(net::TypeRarity descriptor) noexcept {
  return descriptor.type == 1 && descriptor.rarity < 10;
}

std::unique_ptr<HomeFloatingPetalRenderer> make_basic_home_petal_renderer(
    net::TypeRarity descriptor) {
  if (!has_basic_home_petal_renderer(descriptor)) return {};
  return make_home_circle_petal_renderer(descriptor);
}

bool has_home_circle_petal_renderer(net::TypeRarity descriptor) noexcept {
  return home_circle_style(descriptor) != nullptr;
}

std::unique_ptr<HomeFloatingPetalRenderer> make_home_circle_petal_renderer(
    net::TypeRarity descriptor) {
  const auto* style = home_circle_style(descriptor);
  if (!style) return {};
  return std::make_unique<HomeCirclePetalRenderer>(*style);
}

bool BasicHomeFloatingPetalRendererFactory::supports(
    net::TypeRarity descriptor) const noexcept {
  return has_basic_home_petal_renderer(descriptor);
}

std::unique_ptr<HomeFloatingPetalRenderer>
BasicHomeFloatingPetalRendererFactory::create(net::TypeRarity descriptor) {
  return make_basic_home_petal_renderer(descriptor);
}

bool HomeCirclePetalRendererFactory::supports(
    net::TypeRarity descriptor) const noexcept {
  return has_home_circle_petal_renderer(descriptor);
}

std::unique_ptr<HomeFloatingPetalRenderer>
HomeCirclePetalRendererFactory::create(net::TypeRarity descriptor) {
  return make_home_circle_petal_renderer(descriptor);
}

bool is_home_floating_petal_type(std::uint8_t type) noexcept {
  if (type == 0 || type >= 119) return false;
  switch (type) {
    case 17:
    case 37:
    case 43:
    case 48:
    case 53:
    case 72:
    case 80:
    case 87:
    case 100:
    case 103:
    case 104:
    case 108:
    case 115:
    case 116:
    case 118:
      return false;
    default:
      return true;
  }
}

HomeFloatingPetals::HomeFloatingPetals(
    core::ClientRandom& random, HomeFloatingPetalRendererFactory& renderers)
    : random_(random), renderers_(renderers) {
  petals_.reserve(capacity);
}

void HomeFloatingPetals::reset(double origin_ms) noexcept {
  petals_.clear();
  spawn_timer_ms_ = 0.0f;
  origin_ms_ = origin_ms;
}

std::optional<net::TypeRarity> HomeFloatingPetals::missing_renderer(
    const HomePetalInventory* inventory) const noexcept {
  if (!renderers_.supports({1, 0})) return net::TypeRarity{1, 0};
  if (inventory) {
    for (std::uint8_t type = 1; type < 119; ++type) {
      if (!is_home_floating_petal_type(type)) continue;
      for (std::uint8_t rarity = 0; rarity < 10; ++rarity) {
        if ((*inventory)[type * 10 + rarity] != 0 &&
            !renderers_.supports({type, rarity})) {
          return net::TypeRarity{type, rarity};
        }
      }
    }
  }
  return {};
}

void HomeFloatingPetals::spawn(ui::PixelExtent extent,
                               const HomePetalInventory* inventory) {
  std::array<WeightedPetal, 1181> choices;
  choices[0] = {{1, 0}, 5.0f};
  std::size_t choice_count = 1;
  double total = 5.0;
  if (inventory) {
    for (std::uint8_t type = 1; type < 119; ++type) {
      for (std::uint8_t rarity = 0; rarity < 10; ++rarity) {
        const auto count = (*inventory)[type * 10 + rarity];
        if (count == 0 || !is_home_floating_petal_type(type)) continue;
        choices[choice_count++] = {{type, rarity}, static_cast<float>(count)};
        total += static_cast<double>(count);
      }
    }
  }

  while (petals_.size() < capacity && spawn_timer_ms_ < 0.0f) {
    spawn_timer_ms_ += 500.0f;
    auto descriptor = net::TypeRarity{1, 0};
    double sample = random_.uniform_double(0.0, total);
    for (const auto& choice : std::span(choices.data(), choice_count)) {
      const double weight = choice.weight;
      if (weight > sample) {
        descriptor = choice.descriptor;
        break;
      }
      sample -= weight;
    }
    HomeFloatingPetalState state{
        .descriptor = descriptor,
        .x = -50.0f,
        .base_y = random_.uniform_float(
            -20.0f, static_cast<float>(dimension_plus(extent.height, 20))),
        .scale = random_.uniform_float(0.5f, 2.0f),
        .phase = random_.uniform_float(0.0f, full_turn),
        .angle = random_.uniform_float(0.0f, full_turn)};
    auto renderer = renderers_.create(descriptor);
    if (!renderer) __builtin_trap();
    petals_.push_back({state, std::move(renderer)});
    petals_.back().renderer->reset(0.0f);
  }
  while (spawn_timer_ms_ < 0.0f) spawn_timer_ms_ += 500.0f;
}

bool HomeFloatingPetals::frame(
    render::CanvasCommands& commands, std::uint32_t surface,
    const input::Affine& parent, ui::PixelExtent extent, double now_ms,
    float delta_ms, const HomePetalInventory* inventory) {
  if (missing_renderer(inventory)) return false;
  spawn_timer_ms_ -= delta_ms;
  if (spawn_timer_ms_ < 0.0f) spawn(extent, inventory);
  std::stable_sort(petals_.begin(), petals_.end(),
                   [](const HomeFloatingPetal& left,
                      const HomeFloatingPetal& right) noexcept {
    if (left.state.scale == right.state.scale)
      return left.state.x < right.state.x;
    return left.state.scale < right.state.scale;
  });

  for (auto& petal : petals_) {
    auto& state = petal.state;
    state.x = static_cast<float>(
        static_cast<double>(state.scale * 100.0f * delta_ms) / 1000.0 +
        static_cast<double>(state.x));
  }
  const float right_edge =
      static_cast<float>(dimension_plus(extent.width, 50));
  std::erase_if(petals_, [right_edge](const HomeFloatingPetal& petal) noexcept {
    return petal.state.x >= right_edge;
  });

  const double seconds = (now_ms - origin_ms_) * 0.001;
  const double rotation_delta = static_cast<double>(delta_ms) * 0.003;
  for (auto& petal : petals_) {
    auto& state = petal.state;
    commands.save(surface);
    const float y = state.base_y + static_cast<float>(
        std::sin(seconds + static_cast<double>(state.phase)) * 20.0);
    const auto matrix =
        rotated(scaled(translated(parent, state.x, y), state.scale), state.angle);
    state.angle = static_cast<float>(
        rotation_delta + static_cast<double>(state.angle));
    petal.renderer->draw(
        commands, surface,
        {.transform = matrix,
         .delta_ms = delta_ms,
         .local_position = {state.x / state.scale, state.base_y / state.scale}});
    commands.begin_path(surface);
    commands.restore(surface);
  }
  return true;
}

}  // namespace florr::client::browser
