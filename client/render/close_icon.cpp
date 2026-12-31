#include "render/close_icon.hpp"

#include "render/vector_icon_path.hpp"

namespace florr::client::render {
namespace {

// Immutable original path geometry. Canvas supplies the path rasterizer.
constexpr std::array<VectorIconPathCommand, 12> geometry{{
    {VectorIconPathVerb::move,
     {-0.3939339816570282f, -0.6060659885406494f}},
    {VectorIconPathVerb::line,
     {0.6060659885406494f, 0.3939339816570282f}},
    {VectorIconPathVerb::quadratic,
     {0.6499999165534973f, 0.4378679394721985f,
      0.6499999165534973f, 0.4999999403953552f}},
    {VectorIconPathVerb::quadratic,
     {0.6499999165534973f, 0.562131941318512f,
      0.6060659885406494f, 0.6060659885406494f}},
    {VectorIconPathVerb::quadratic,
     {0.562131941318512f, 0.6499999165534973f,
      0.4999999403953552f, 0.6499999165534973f}},
    {VectorIconPathVerb::quadratic,
     {0.4378679394721985f, 0.6499999165534973f,
      0.3939339816570282f, 0.6060659885406494f}},
    {VectorIconPathVerb::line,
     {-0.6060659885406494f, -0.3939339816570282f}},
    {VectorIconPathVerb::quadratic,
     {-0.6499999165534973f, -0.4378679394721985f,
      -0.6499999165534973f, -0.4999999403953552f}},
    {VectorIconPathVerb::quadratic,
     {-0.6499999165534973f, -0.562131941318512f,
      -0.6060659885406494f, -0.6060659885406494f}},
    {VectorIconPathVerb::quadratic,
     {-0.562131941318512f, -0.6499999165534973f,
      -0.4999999403953552f, -0.6499999165534973f}},
    {VectorIconPathVerb::quadratic,
     {-0.4378679394721985f, -0.6499999165534973f,
      -0.3939339816570282f, -0.6060659885406494f}},
    {VectorIconPathVerb::close, {}},
}};

}  // namespace

void CloseIcon::draw(CanvasCommands& commands, std::uint32_t surface,
                     input::Affine transform, float side) noexcept {
  if (!path_) {
    path_ = commands.create_path();
    append_vector_icon_path(commands, *path_, geometry);
  }
  transform[4] += transform[0] * (side * 0.5f) +
                  transform[2] * (side * 0.5f);
  transform[5] += transform[1] * (side * 0.5f) +
                  transform[3] * (side * 0.5f);
  for (std::size_t index = 0; index < 4; ++index)
    transform[index] *= side * 0.5f;
  commands.set_fill_color(surface, 204, 204, 204);
  commands.set_transform(surface, transform);
  commands.fill_path(surface, *path_, FillRule::nonzero);
  transform[0] = 0.0f - transform[0];
  transform[1] = 0.0f - transform[1];
  commands.set_transform(surface, transform);
  commands.fill_path(surface, *path_, FillRule::nonzero);
}

void CloseIcon::release(CanvasCommands& commands) noexcept {
  if (path_) commands.release_path(*path_);
  path_.reset();
}

}  // namespace florr::client::render
