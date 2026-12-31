#pragma once

#include "net/packet_reader.hpp"
#include "render/canvas_commands.hpp"
#include "render/vector_icon_cache.hpp"
#include "ui/checkbox.hpp"

#include <array>
#include <optional>

namespace florr::client::ui {

struct PetalCardBackgroundPaint {
  std::uint32_t canvas{};
  input::Affine local{1, 0, 0, 1, 0, 0};
  input::Affine parent{1, 0, 0, 1, 0, 0};
  input::Affine density_parent{1, 0, 0, 1, 0, 0};
  input::Affine synchronized_transform{1, 0, 0, 1, 0, 0};
  bool compose{};
  bool affine_dirty{};
  bool round_join_cached{};
  bool round_cap_cached{};
  CheckboxColor fill{255, 255, 255};
  CheckboxColor stroke{};
  float line_width{1};
  double alpha{1};
  CheckboxColorTransform color_transform{};
  render::CompositeOperation composite{render::CompositeOperation::source_over};
};

struct PetalCardFrameTransforms {
  input::Affine original{};
  input::Affine centered{};
  input::Affine normalized{};
};

// Shared frame setup. Later title, petal and badge layers retain their
// own placement and restore the original transform when the whole card ends.
[[nodiscard]] PetalCardFrameTransforms begin_petal_card_frame(
    render::CanvasCommands& commands, PetalCardBackgroundPaint& paint,
    float side) noexcept;

// Resolve the current semantic affine without submitting a Canvas command.
[[nodiscard]] input::Affine petal_card_canvas_transform(
    const PetalCardBackgroundPaint& paint) noexcept;

// f533 restores its input affine lazily, retaining the last synchronized
// Canvas transform until the next drawing operation.
void restore_petal_card_frame(PetalCardBackgroundPaint& paint,
                              const PetalCardFrameTransforms& frame) noexcept;

// Colors are already selected and emitted by the caller.
void render_petal_card_background_shape(
    render::CanvasCommands& commands, PetalCardBackgroundPaint& paint,
    float side) noexcept;

struct PetalCardBackgroundStyle {
  std::uint8_t category{};
  CheckboxColor fill{};
  CheckboxColor stroke{};
};

[[nodiscard]] std::optional<PetalCardBackgroundStyle>
petal_card_background_style(net::TypeRarity descriptor, bool grayscale) noexcept;

// One runtime owns the twelve shared categories, not individual card objects.
// The shared surface eviction owner calls invalidate_surface after eviction.
class PetalCardBackgroundRenderer {
 public:
  PetalCardBackgroundRenderer() = default;
  PetalCardBackgroundRenderer(const PetalCardBackgroundRenderer&) = delete;
  PetalCardBackgroundRenderer& operator=(const PetalCardBackgroundRenderer&) = delete;

  [[nodiscard]] render::VectorIconCacheSelection draw(
      render::CanvasCommands& commands, PetalCardBackgroundPaint& paint,
      net::TypeRarity descriptor, bool enabled, bool direct,
      bool renderer_mode = false) noexcept;
  void invalidate_surface(std::uint32_t surface) noexcept;
  void release(render::CanvasCommands& commands) noexcept;
  // Pair with resetting the host allocator, never with live host surfaces.
  void reset() noexcept;
  [[nodiscard]] std::span<const render::VectorIconCacheEntry> entries(
      std::uint8_t category) const noexcept;

 private:
  struct Category {
    std::vector<render::VectorIconCacheEntry> entries{};
    bool renderer_mode{};
  };
  std::array<Category, 12> categories_{};
};

}  // namespace florr::client::ui
