#pragma once

namespace florr::client::core {

// Elementary numeric operations are delegated to the Emscripten C++ runtime.
double next_after(double value, double toward) noexcept;
double exponential_minus_one(double value) noexcept;
double natural_logarithm(double value) noexcept;

}  // namespace florr::client::core
