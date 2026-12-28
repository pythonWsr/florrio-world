#pragma once

#include <optional>

namespace florr::client::core {

struct ScalarClock {
  void* context{};
  double (*read)(void* context) noexcept{};

  double now() const noexcept { return read(context); }
};

struct ScalarAnimation {
  double previous{};
  double target{};
  double timestamp{};
  bool active{};
};

struct FloatScalarAnimation {
  float previous{};
  float target{};
  double timestamp{};
  bool active{};
};

struct TransformAnimation {
  ScalarAnimation x{};
  ScalarAnimation y{};
  ScalarAnimation angle{};
  std::optional<double> pending_x{};
  std::optional<double> pending_y{};
  std::optional<double> pending_angle{};
};

// f453 delegates floating remainder to the Emscripten standard library.
double scalar_remainder(double dividend, double divisor) noexcept;

double interpolate_scalar(const ScalarAnimation& scalar,
                          ScalarClock clock) noexcept;
float interpolate_float_scalar(const FloatScalarAnimation& scalar,
                               ScalarClock clock) noexcept;

// f994: interpolate along the nearest angular interval.
double interpolate_angle(const ScalarAnimation& scalar,
                         ScalarClock clock) noexcept;

// f2547: consume queued transform coordinates/angle, then snap their starts.
void snap_pending_transform(TransformAnimation& transform,
                            ScalarClock clock) noexcept;

}  // namespace florr::client::core
