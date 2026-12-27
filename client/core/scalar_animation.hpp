#pragma once

#include "core/linear_memory.hpp"

#include <cstdint>

namespace florr::client::core {

struct ScalarClock {
  void* context;
  double (*read)(void* context) noexcept;

  double now() const noexcept { return read(context); }
};

// f453: floating remainder, with the dividend's sign on a zero result.
double scalar_remainder(double dividend, double divisor) noexcept;

// Inlined in f2547: previous +0, target +8, timestamp +16, active u8 +24.
double interpolate_scalar(LinearMemory memory, std::uint32_t scalar,
                          ScalarClock clock) noexcept;
double interpolate_scalar_at(LinearMemory memory, std::uint32_t address,
                             std::uint32_t offset, ScalarClock clock) noexcept;

// Inlined in f855/f2408: target +0, previous +4, timestamp f64 +8, active u8 +16.
float interpolate_float_scalar(LinearMemory memory, std::uint32_t scalar,
                               ScalarClock clock) noexcept;

// f994: interpolate along the nearest angular interval.
double interpolate_angle(LinearMemory memory, std::uint32_t scalar,
                         ScalarClock clock) noexcept;

// f2547: consume queued transform coordinates/angle, then snap their starts.
void snap_pending_transform(LinearMemory memory, std::uint32_t transform,
                            ScalarClock clock) noexcept;

}  // namespace florr::client::core
