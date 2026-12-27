#pragma once

#include "core/linear_memory.hpp"

#include <cstdint>

namespace florr::client::core {

struct TrigonometryDataLayout {
  static constexpr std::uint32_t atan_high = 4593440;
  static constexpr std::uint32_t atan_low = 4593472;
  static constexpr std::uint32_t precision_terms = 4593744;
  static constexpr std::uint32_t two_over_pi = 4593760;
  static constexpr std::uint32_t half_pi_terms = 4596528;
  static constexpr std::uint32_t end = 4596592;
};

// Restores the original data-segment bytes, including the alignment padding.
void initialize_trigonometry_data(LinearMemory memory) noexcept;

// f799.
double scale_binary(double value, std::int32_t exponent) noexcept;

// f1005/f1006: reduced-angle cosine/sine, including the low remainder term.
double kernel_cosine(double angle, double tail) noexcept;
double kernel_sine(double angle, double tail, std::uint32_t has_tail) noexcept;

// f1744. frame is the base of the original 560-byte temporary stack frame.
// The tables above must already be present in the supplied linear memory.
std::int32_t reduce_large_half_pi(
    LinearMemory memory, std::uint32_t chunks, std::uint32_t result,
    std::int32_t binary_exponent, std::int32_t chunk_count,
    std::uint32_t precision, std::uint32_t frame) noexcept;

// f1743. frame is the base of the original 48-byte temporary stack frame.
std::int32_t reduce_half_pi(LinearMemory memory, double angle,
                            std::uint32_t result, std::uint32_t frame) noexcept;

// f400/f405. frame is the base of the entry's original 16-byte stack frame.
double sine(LinearMemory memory, double angle, std::uint32_t frame) noexcept;
double cosine(LinearMemory memory, double angle, std::uint32_t frame) noexcept;

// f711/f712: float wrappers around the reduced-angle polynomial kernels.
float kernel_cosine_float(double angle) noexcept;
float kernel_sine_float(double angle) noexcept;

// f1331. output is the caller-provided two-double result area; frame is a
// separate 16-byte temporary area used by the reduction helper.
std::int32_t reduce_float_argument(LinearMemory memory, float angle,
                                   std::uint32_t output,
                                   std::uint32_t frame) noexcept;

// f416/f417. The two frame arguments are respectively the wrapper's 16-byte
// stack area and the nested f1331 temporary area.
// f416 is cosine and f417 is sine in the frozen module.
float cosine_float(LinearMemory memory, float angle, std::uint32_t frame,
                   std::uint32_t reduction_frame) noexcept;
float sine_float(LinearMemory memory, float angle, std::uint32_t frame,
                 std::uint32_t reduction_frame) noexcept;

// f1758/f1759/f651.
float atan_float(float value) noexcept;
double atan_double(double value) noexcept;
float atan2_float(float y, float x) noexcept;

}  // namespace florr::client::core
