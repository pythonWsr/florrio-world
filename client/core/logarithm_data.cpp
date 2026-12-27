#include "core/logarithm_data.hpp"

namespace florr::client::core {

void write_logarithm_data(LinearMemory memory) noexcept {
  memory.store<std::uint64_t>(LogarithmDataLayout::ln2_hi, 0,
                              logarithm_coefficient_bits.ln2_hi);
  memory.store<std::uint64_t>(LogarithmDataLayout::ln2_lo, 0,
                              logarithm_coefficient_bits.ln2_lo);
  for (std::uint32_t i = 0; i < logarithm_coefficient_bits.general_polynomial.size(); ++i) {
    memory.store<std::uint64_t>(
        LogarithmDataLayout::general_polynomial, i * 8u,
        logarithm_coefficient_bits.general_polynomial[i]);
  }
  for (std::uint32_t i = 0; i < logarithm_coefficient_bits.near_one_polynomial.size(); ++i) {
    memory.store<std::uint64_t>(
        LogarithmDataLayout::near_one_polynomial, i * 8u,
        logarithm_coefficient_bits.near_one_polynomial[i]);
  }
  for (std::uint32_t i = 0; i < LogarithmDataLayout::table_entries; ++i) {
    const auto offset = i * LogarithmDataLayout::table_stride;
    const auto& reduction = logarithm_reduction_bits[i];
    memory.store<std::uint64_t>(LogarithmDataLayout::reduction_table, offset,
                                reduction.inv_center);
    memory.store<std::uint64_t>(LogarithmDataLayout::reduction_table, offset + 8u,
                                reduction.log_center);
    const auto& center = logarithm_split_center_bits[i];
    memory.store<std::uint64_t>(LogarithmDataLayout::split_center_table, offset,
                                center.center_hi);
    memory.store<std::uint64_t>(LogarithmDataLayout::split_center_table, offset + 8u,
                                center.center_lo);
  }
}

}  // namespace florr::client::core
