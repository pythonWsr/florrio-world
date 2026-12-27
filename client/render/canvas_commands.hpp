#pragma once

#include "core/linear_memory.hpp"

#include <array>
#include <cstdint>
#include <string_view>

namespace florr::client::render {

// The native client records drawing through this compact command stream; the
// JavaScript host interprets it as CanvasRenderingContext2D operations.  This
// class exposes those operations by their Canvas meaning.  The encoded byte
// stream and the runtime object layout remain implementation details.
struct CanvasMemoryCalls {
  void* user;
  std::uint32_t (*allocate)(void* user, std::uint32_t bytes) noexcept;  // f369
  std::uint32_t (*copy)(void* user, std::uint32_t destination,
                        std::uint32_t source, std::uint32_t bytes) noexcept;  // f365
  void (*release)(void* user, std::uint32_t allocation) noexcept;  // f362
};

struct CanvasCommandAddresses {
  std::uint32_t command_buffer = 4648940;  // pending, size, capacity, bytes
  std::uint32_t next_surface_id = 4648956;
  std::uint32_t free_surfaces = 4648960;  // size, capacity, ids
  std::uint32_t next_gradient_id = 4648972;
  std::uint32_t free_gradients = 4648976;
  std::uint32_t next_image_id = 4649004;
  std::uint32_t free_images = 4649008;
  std::uint32_t next_path_id = 4649020;
  std::uint32_t free_paths = 4649024;
};

enum class FillRule : std::uint8_t {
  nonzero = 0,
  even_odd = 1,
};

enum class TextAlign : std::uint8_t {
  left = 0,
  center = 1,
  right = 2,
};

enum class LineCap : std::uint8_t {
  butt = 0,
  round = 1,
  square = 2,
};

enum class LineJoin : std::uint8_t {
  miter = 0,
  round = 1,
  bevel = 2,
};

// Matches CanvasRenderingContext2D.globalCompositeOperation's numeric order
// in the original host bridge.
enum class CompositeOperation : std::uint8_t {
  source_over = 0,
  source_in = 1,
  source_atop = 2,
  destination_over = 3,
  destination_in = 4,
  destination_out = 5,
  screen = 6,
  copy = 7,
  difference = 8,
  lighter = 9,
  multiply = 10,
  saturation = 11,
  hue = 12,
  overlay = 13,
  darken = 14,
  hard_light = 15,
  soft_light = 16,
};

class CanvasCommands {
 public:
  CanvasCommands(core::LinearMemory memory, CanvasMemoryCalls calls,
                 CanvasCommandAddresses addresses = {}) noexcept
      : memory_(memory), calls_(calls), addresses_(addresses) {}

  // Composition and the current path.
  void save(std::uint32_t context) const noexcept;                 // f408
  void restore(std::uint32_t context) const noexcept;              // f406
  void reset_transform(std::uint32_t context) const noexcept;
  void fill(std::uint32_t context) const noexcept;                 // f391
  void stroke(std::uint32_t context) const noexcept;               // f414
  void clip(std::uint32_t context) const noexcept;                 // f513
  void begin_path(std::uint32_t context) const noexcept;           // f376
  void close_path(std::uint32_t context) const noexcept;           // f489
  void clear_canvas(std::uint32_t context) const noexcept;
  void begin_layer(std::uint32_t context) const noexcept;
  void end_layer(std::uint32_t context) const noexcept;

  // Context properties.
  void set_transform(std::uint32_t context,
                     std::array<float, 6> matrix) const noexcept;  // f517
  void resize_canvas(std::uint32_t context, std::uint32_t width,
                     std::uint32_t height) const noexcept;         // f909
  void set_direction(std::uint32_t context,
                     bool left_to_right) const noexcept;
  void set_global_alpha(std::uint32_t context, float alpha) const noexcept;  // f390
  void set_line_width(std::uint32_t context, float width) const noexcept;    // f411
  void set_font_size(std::uint32_t context, float pixels) const noexcept;    // f804
  void set_text_align(std::uint32_t context, TextAlign align) const noexcept;
  void set_line_cap(std::uint32_t context, LineCap cap) const noexcept;      // f441
  void set_line_join(std::uint32_t context, LineJoin join) const noexcept;   // f428
  void set_miter_limit(std::uint32_t context, float limit) const noexcept;
  void set_line_dash(std::uint32_t context, float first,
                     float second) const noexcept;
  void reset_line_dash(std::uint32_t context) const noexcept;
  void set_line_dash_offset(std::uint32_t context, float offset) const noexcept;
  void set_composite_operation(std::uint32_t context,
                               CompositeOperation operation) const noexcept;  // f431
  void set_image_smoothing(std::uint32_t context,
                           bool enabled) const noexcept;                      // f1300

  // Colors and paint resources.
  void set_fill_color(std::uint32_t context, std::uint32_t red,
                      std::uint32_t green, std::uint32_t blue) const noexcept;  // f1253
  void set_stroke_color(std::uint32_t context, std::uint32_t red,
                        std::uint32_t green, std::uint32_t blue) const noexcept;  // f1305
  void set_fill_gradient(std::uint32_t context,
                         std::uint32_t gradient) const noexcept;  // f2406
  void set_stroke_gradient(std::uint32_t context,
                           std::uint32_t gradient) const noexcept;

  // Shapes on the current path.
  void move_to(std::uint32_t context, float x, float y) const noexcept;    // f422
  void line_to(std::uint32_t context, float x, float y) const noexcept;    // f427
  void quadratic_to(std::uint32_t context,
                    std::array<float, 4> points) const noexcept;  // f454
  void bezier_to(std::uint32_t context,
                 std::array<float, 6> points) const noexcept;     // f911
  void rect(std::uint32_t context,
            std::array<float, 4> bounds) const noexcept;          // f449
  void clear_rect(std::uint32_t context,
                  std::array<float, 4> bounds) const noexcept;    // f1552
  void fill_rect(std::uint32_t context,
                 std::array<float, 4> bounds) const noexcept;     // f430
  void stroke_rect(std::uint32_t context,
                   std::array<float, 4> bounds) const noexcept;   // f549
  void rounded_rect(std::uint32_t context,
                    std::array<float, 8> values) const noexcept;  // f548
  void arc(std::uint32_t context, float x, float y, float radius,
           float start, float end, bool anticlockwise) const noexcept;  // f404
  void ellipse(std::uint32_t context, float x, float y, float radius_x,
               float radius_y, float rotation) const noexcept;  // f609

  // Reusable Path2D objects.
  void fill_path(std::uint32_t context, std::uint32_t path,
                 FillRule rule) const noexcept;  // f385
  void stroke_path(std::uint32_t context, std::uint32_t path) const noexcept;  // f1108
  void quadratic_to_path(std::uint32_t context,
                         std::array<float, 4> points) const noexcept;  // f2413
  std::uint32_t create_path() const noexcept;
  void release_path(std::uint32_t path) const noexcept;  // f372
  void path_move_to(std::uint32_t path, float x, float y) const noexcept;
  void path_line_to(std::uint32_t path, float x, float y) const noexcept;
  void path_rect(std::uint32_t path,
                 std::array<float, 4> bounds) const noexcept;
  void path_arc(std::uint32_t path, float x, float y, float radius,
                float start, float end, bool anticlockwise) const noexcept;
  void path_ellipse(std::uint32_t path, float x, float y, float radius_x,
                    float radius_y, float rotation, float start, float end,
                    bool anticlockwise) const noexcept;
  void path_quadratic_to(std::uint32_t path,
                         std::array<float, 4> points) const noexcept;
  void path_bezier_to(std::uint32_t path,
                      std::array<float, 6> points) const noexcept;
  void path_close(std::uint32_t path) const noexcept;

  // Image and canvas drawing.
  void draw_canvas(std::uint32_t context, std::uint32_t canvas, float x,
                   float y) const noexcept;  // f508
  void draw_canvas(std::uint32_t context, std::uint32_t canvas,
                   std::array<float, 4> bounds) const noexcept;  // f1220
  void draw_canvas(std::uint32_t context, std::uint32_t canvas,
                   std::array<float, 8> source_and_destination) const noexcept;  // f455
  void draw_image(std::uint32_t context, std::uint32_t image) const noexcept;
  void draw_image(std::uint32_t context, std::uint32_t image,
                  std::array<float, 4> destination) const noexcept;
  void draw_image(std::uint32_t context, std::uint32_t image,
                  std::array<float, 8> source_and_destination) const noexcept;
  void release_image(std::uint32_t image) const noexcept;  // f2494

  // Paint servers and text.
  std::uint32_t create_linear_gradient(
      std::uint32_t context, float x0, float y0, float x1,
      float y1) const noexcept;
  std::uint32_t create_radial_gradient(std::uint32_t context,
                                       float radius) const noexcept;  // f2402
  std::uint32_t create_radial_gradient(
      std::uint32_t context, float x0, float y0, float radius0, float x1,
      float y1, float radius1) const noexcept;
  std::uint32_t create_conic_gradient(std::uint32_t context, float start,
                                      float x, float y) const noexcept;
  void add_gradient_color_stop(std::uint32_t gradient, float offset,
                               std::uint32_t red, std::uint32_t green,
                               std::uint32_t blue,
                               std::uint32_t alpha) const noexcept;  // f1246
  void release_gradient(std::uint32_t gradient) const noexcept;    // f1553
  void fill_text(std::uint32_t context, std::string_view text, float x,
                 float y) const noexcept;  // f1638
  void stroke_text(std::uint32_t context, std::string_view text, float x,
                   float y) const noexcept;  // f1639

  // Drawing surfaces.
  std::uint32_t create_surface(std::uint32_t flags, std::uint32_t option,
                               std::uint32_t width,
                               std::uint32_t height) const noexcept;  // f1301
  void release_surface(std::uint32_t surface) const noexcept;  // f409

  // f544 accepts any native byte-buffer object, not just the global command one.
  void append_text(std::uint32_t buffer, std::uint32_t source,
                   std::uint32_t maximum_length) const noexcept;

 private:
  struct Allocation {
    std::uint32_t write_base;
    std::uint32_t stored_base;
  };

  void clear_pending(std::uint32_t buffer) const noexcept;
  Allocation ensure(std::uint32_t buffer, std::uint32_t capacity,
                     std::uint32_t required, std::uint32_t preserved) const noexcept;
  std::uint32_t begin(std::uint8_t opcode) const noexcept;
  std::uint32_t take_id(std::uint32_t counter, std::uint32_t free_list) const noexcept;
  void return_id(std::uint32_t free_list, std::uint32_t id) const noexcept;

  void context(std::uint8_t opcode, std::uint32_t context) const noexcept;
  void scalar(std::uint8_t opcode, std::uint32_t context,
              float value) const noexcept;
  void point(std::uint8_t opcode, std::uint32_t context, float x,
             float y) const noexcept;
  void four_scalars(std::uint8_t opcode, std::uint32_t context,
                    std::array<float, 4> values) const noexcept;
  void six_scalars(std::uint8_t opcode, std::uint32_t context,
                   std::array<float, 6> values) const noexcept;
  void byte(std::uint8_t opcode, std::uint32_t context,
            std::uint8_t value) const noexcept;
  void word(std::uint8_t opcode, std::uint32_t context,
            std::uint32_t value) const noexcept;
  void color(std::uint8_t opcode, std::uint32_t context,
             std::uint32_t red, std::uint32_t green,
             std::uint32_t blue) const noexcept;
  void append_text_bytes(std::uint32_t buffer,
                         std::string_view text) const noexcept;

  template <class T>
  std::uint32_t append(std::uint32_t offset, T value) const noexcept {
    const auto buffer = addresses_.command_buffer;
    clear_pending(buffer);
    const auto capacity = memory_.load<std::uint32_t>(buffer, 8);
    const auto next = offset + static_cast<std::uint32_t>(sizeof(T));
    const auto allocation = ensure(buffer, capacity, next, offset);
    memory_.store<T>(allocation.write_base + offset, 0, value);
    memory_.store<std::uint32_t>(buffer, 4, next);
    return next;
  }

  template <class... Fields>
  void record(std::uint8_t opcode, Fields... fields) const noexcept {
    auto offset = begin(opcode);
    ((offset = append(offset, fields)), ...);
  }

  core::LinearMemory memory_;
  CanvasMemoryCalls calls_;
  CanvasCommandAddresses addresses_;
};

}  // namespace florr::client::render
