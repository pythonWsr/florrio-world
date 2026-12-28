#pragma once

#include <cstdint>

namespace florr::client::core {

// Angle and scale operations use the Emscripten C++ math runtime. These
// wrappers intentionally carry values, not Wasm addresses or scratch frames.
double scale_binary(double value, std::int32_t exponent) noexcept;
double sine(double angle) noexcept;
double cosine(double angle) noexcept;
float sine_float(float angle) noexcept;
float cosine_float(float angle) noexcept;
float atan_float(float value) noexcept;
double atan_double(double value) noexcept;
float atan2_float(float y, float x) noexcept;

// Compatibility helpers for reduced-angle callers.
double kernel_cosine(double angle, double tail = 0.0) noexcept;
double kernel_sine(double angle, double tail = 0.0,
                   std::uint32_t has_tail = 0) noexcept;
float kernel_cosine_float(double angle) noexcept;
float kernel_sine_float(double angle) noexcept;

// Standard math functions do not require client-owned coefficient tables.
void initialize_trigonometry_data() noexcept;

}  // namespace florr::client::core
