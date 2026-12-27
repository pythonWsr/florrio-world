#pragma once

#include "core/linear_memory.hpp"

#include <array>
#include <cstdint>

namespace florr::client::render {

struct CanvasMemoryCalls {
  void* user;
  std::uint32_t (*allocate)(void* user, std::uint32_t bytes) noexcept;  // f369
  std::uint32_t (*copy)(void* user, std::uint32_t destination,
                        std::uint32_t source, std::uint32_t bytes) noexcept;  // f365
  void (*release)(void* user, std::uint32_t allocation) noexcept;  // f362
};

struct CanvasCommandAddresses {
  std::uint32_t buffer = 4648940;  // pending, size, capacity, bytes
  std::uint32_t surface_next = 4648956;
  std::uint32_t surface_free = 4648960;  // size, capacity, ids
  std::uint32_t resource57_next = 4648972;
  std::uint32_t resource57_free = 4648976;
  std::uint32_t resource72_free = 4649008;
  std::uint32_t resource62_free = 4649024;
};

// Enum entries bind original functions with identical payload layouts. Numeric
// names retain operations whose host-side Canvas meaning is not known from WAT.
enum class ContextCommand : std::uint8_t {
  save = 3,          // f408
  restore = 4,       // f406
  op8 = 8,          // f391
  begin_path = 9,    // f414
  op12 = 12,        // f513
  close_path = 14,   // f376
  fill = 15,        // f489
};

enum class ScalarCommand : std::uint8_t {
  alpha = 25,  // f390
  op33 = 33,   // f411
  op42 = 42,   // f804
};

enum class PointCommand : std::uint8_t {
  move_to = 26,  // f422
  line_to = 27,  // f427
};

enum class FourScalarCommand : std::uint8_t {
  op16 = 16,                // f449
  op18 = 18,                // f1552
  op19 = 19,                // f430
  op20 = 20,                // f549
  quadratic_to = 28,        // f454
  path_quadratic_to = 68,   // f2413
};

enum class SixScalarCommand : std::uint8_t {
  set_transform = 6,  // f517
  cubic_to = 29,      // f911
};

enum class ByteCommand : std::uint8_t {
  op44 = 44,  // f441
  op45 = 45,  // f428
  op50 = 50,  // f431
  op52 = 52,  // f1300
};

enum class WordCommand : std::uint8_t {
  op11 = 11,  // f1108
  op23 = 23,  // f2406
};

enum class ColorCommand : std::uint8_t {
  fill = 21,    // f1253
  stroke = 22,  // f1305
};

enum class TextCommand : std::uint8_t {
  fill = 40,    // f1638
  stroke = 41,  // f1639
};

class CanvasCommands {
 public:
  CanvasCommands(core::LinearMemory memory, CanvasMemoryCalls calls,
                 CanvasCommandAddresses addresses = {}) noexcept
      : memory_(memory), calls_(calls), addresses_(addresses) {}

  void emit(ContextCommand command, std::uint32_t context) const noexcept;
  void emit(ScalarCommand command, std::uint32_t context, float value) const noexcept;
  void emit(PointCommand command, std::uint32_t context, float x, float y) const noexcept;
  void emit(FourScalarCommand command, std::uint32_t context,
            std::array<float, 4> values) const noexcept;
  void emit(SixScalarCommand command, std::uint32_t context,
            std::array<float, 6> values) const noexcept;
  void emit(ByteCommand command, std::uint32_t context, std::uint32_t value) const noexcept;
  void emit(WordCommand command, std::uint32_t context, std::uint32_t value) const noexcept;
  void emit(ColorCommand command, std::uint32_t context,
            std::uint32_t red, std::uint32_t green, std::uint32_t blue) const noexcept;

  void path_fill(std::uint32_t context, std::uint32_t path,
                 std::uint32_t rule) const noexcept;  // f385
  void arc(std::uint32_t context, float x, float y, float radius,
           float start, float end, std::uint32_t anticlockwise) const noexcept;  // f404
  void eight_scalars(std::uint32_t context, std::array<float, 8> values) const noexcept;  // f548
  void ellipse(std::uint32_t context, float x, float y, float radius_x,
               float radius_y, float rotation) const noexcept;  // f609
  void three_words(std::uint32_t context, std::uint32_t first,
                   std::uint32_t second) const noexcept;  // f909
  void draw_image(std::uint32_t context, std::uint32_t image) const noexcept;  // f508
  void draw_image(std::uint32_t context, std::uint32_t image,
                  std::array<float, 4> destination) const noexcept;  // f1220
  void draw_image(std::uint32_t context, std::uint32_t image,
                  std::array<float, 8> source_and_destination) const noexcept;  // f455
  void color_stop(std::uint32_t resource, float offset,
                  std::uint32_t red, std::uint32_t green,
                  std::uint32_t blue, std::uint32_t alpha) const noexcept;  // f1246
  void text(TextCommand command, std::uint32_t context, std::uint64_t text,
            float x, float y) const noexcept;  // f1638/f1639; packed address/length

  std::uint32_t create_surface(std::uint32_t flags, std::uint32_t option,
                               std::uint32_t width, std::uint32_t height) const noexcept;  // f1301
  std::uint32_t create_resource57(std::uint32_t source, float value) const noexcept;  // f2402
  void release_surface(std::uint32_t surface) const noexcept;  // f409
  void release_resource57(std::uint32_t resource) const noexcept;  // f1553
  void release_resource62(std::uint32_t resource) const noexcept;  // f372
  void release_resource72(std::uint32_t resource) const noexcept;  // f2494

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

  template <class T>
  std::uint32_t append(std::uint32_t offset, T value) const noexcept {
    const auto buffer = addresses_.buffer;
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
