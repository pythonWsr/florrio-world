#pragma once

#include "core/random.hpp"
#include "input/rectangle.hpp"
#include "net/packet_reader.hpp"
#include "render/canvas_commands.hpp"
#include "ui/viewport.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>

namespace florr::client::browser {

using HomePetalInventory = std::array<std::uint32_t, 1190>;

struct HomeFloatingPetalState {
  net::TypeRarity descriptor{};
  float x{};
  float base_y{};
  float scale{};
  float phase{};
  float angle{};
};

struct HomeFloatingPetalDraw {
  input::Affine transform{};
  float delta_ms{};
  input::Point local_position{};
};

class HomeFloatingPetalRenderer {
 public:
  virtual ~HomeFloatingPetalRenderer() = default;
  virtual void reset(float delta_ms) noexcept = 0;
  virtual void draw(render::CanvasCommands& commands, std::uint32_t surface,
                    const HomeFloatingPetalDraw& frame) noexcept = 0;
};

class HomeFloatingPetalRendererFactory {
 public:
  virtual ~HomeFloatingPetalRendererFactory() = default;
  virtual bool supports(net::TypeRarity descriptor) const noexcept = 0;
  // A supported descriptor must return its recovered, non-null renderer.
  virtual std::unique_ptr<HomeFloatingPetalRenderer> create(
      net::TypeRarity descriptor) = 0;
};

// Recovered circle paths only; support is independent of inventory eligibility.
bool has_basic_home_petal_renderer(net::TypeRarity descriptor) noexcept;
std::unique_ptr<HomeFloatingPetalRenderer> make_basic_home_petal_renderer(
    net::TypeRarity descriptor);
bool has_home_circle_petal_renderer(net::TypeRarity descriptor) noexcept;
std::unique_ptr<HomeFloatingPetalRenderer> make_home_circle_petal_renderer(
    net::TypeRarity descriptor);
bool is_home_floating_petal_type(std::uint8_t type) noexcept;

class BasicHomeFloatingPetalRendererFactory final
    : public HomeFloatingPetalRendererFactory {
 public:
  bool supports(net::TypeRarity descriptor) const noexcept override;
  std::unique_ptr<HomeFloatingPetalRenderer> create(
      net::TypeRarity descriptor) override;
};

class HomeCirclePetalRendererFactory final
    : public HomeFloatingPetalRendererFactory {
 public:
  bool supports(net::TypeRarity descriptor) const noexcept override;
  std::unique_ptr<HomeFloatingPetalRenderer> create(
      net::TypeRarity descriptor) override;
};

struct HomeFloatingPetal {
  HomeFloatingPetalState state;
  std::unique_ptr<HomeFloatingPetalRenderer> renderer;
};

class HomeFloatingPetals {
 public:
  static constexpr std::size_t capacity = 40;

  HomeFloatingPetals(core::ClientRandom& random,
                     HomeFloatingPetalRendererFactory& renderers);
  HomeFloatingPetals(const HomeFloatingPetals&) = delete;
  HomeFloatingPetals& operator=(const HomeFloatingPetals&) = delete;

  void set_time_origin(double origin_ms) noexcept { origin_ms_ = origin_ms; }
  void reset(double origin_ms = 0.0) noexcept;
  [[nodiscard]] std::optional<net::TypeRarity> missing_renderer(
      const HomePetalInventory* inventory = nullptr) const noexcept;
  // False is an explicit unsupported boundary before any frame mutation.
  [[nodiscard]] bool frame(
      render::CanvasCommands& commands, std::uint32_t surface,
      const input::Affine& parent, ui::PixelExtent extent,
      double now_ms, float delta_ms,
      const HomePetalInventory* inventory = nullptr);

  [[nodiscard]] float spawn_timer() const noexcept { return spawn_timer_ms_; }
  [[nodiscard]] std::span<const HomeFloatingPetal> petals() const noexcept {
    return petals_;
  }

 private:
  struct WeightedPetal {
    net::TypeRarity descriptor;
    float weight;
  };

  void spawn(ui::PixelExtent extent, const HomePetalInventory* inventory);

  core::ClientRandom& random_;
  HomeFloatingPetalRendererFactory& renderers_;
  std::vector<HomeFloatingPetal> petals_;
  float spawn_timer_ms_{};
  double origin_ms_{};
};

}  // namespace florr::client::browser
