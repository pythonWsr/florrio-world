#pragma once

#include "input/rectangle.hpp"
#include "render/canvas_commands.hpp"
#include "render/vector_icon_cache.hpp"
#include "render/vector_icon_path.hpp"

#include <array>
#include <cstdint>

namespace florr::client::render {

struct VectorIconDrawContext {
  std::uint32_t surface{};
  input::Affine local{1, 0, 0, 1, 0, 0};
  input::Affine parent{1, 0, 0, 1, 0, 0};
  input::Affine density_parent{1, 0, 0, 1, 0, 0};
  input::Affine cached_matrix{1, 0, 0, 1, 0, 0};
  bool compose{};
  bool matrix_dirty{};
  bool grayscale{};
  std::array<std::uint8_t, 3> tint{};
  std::uint8_t tint_strength{};
  CompositeOperation composite{CompositeOperation::source_over};
};

// Geometry is immutable and must outlive the renderer, like the embedded icons.
class VectorIconRenderer {
 public:
  explicit VectorIconRenderer(
      VectorIconPathData geometry,
      std::array<std::uint8_t, 3> color = {255, 255, 255}) noexcept
      : geometry_(geometry), color_(color) {}

  VectorIconRenderer(const VectorIconRenderer&) = delete;
  VectorIconRenderer& operator=(const VectorIconRenderer&) = delete;

  VectorIconCacheSelection draw(
      CanvasCommands& commands, VectorIconDrawContext& context,
      bool renderer_mode = false) noexcept;
  void release(CanvasCommands& commands) noexcept;
  void invalidate_surface(std::uint32_t surface) noexcept;

  // Pair with CanvasCommands::reset, never with a live host resource pool.
  void reset() noexcept;

  std::span<const VectorIconCacheEntry> entries() const noexcept {
    return cache_.entries();
  }

 private:
  void rasterize(CanvasCommands& commands,
                 const VectorIconCacheSelection& selection,
                 bool grayscale) noexcept;

  VectorIconPathData geometry_{};
  std::array<std::uint8_t, 3> color_{};
  VectorIconCache cache_{};
  std::uint32_t path_{};
  bool path_emitted_{};
};

}  // namespace florr::client::render
