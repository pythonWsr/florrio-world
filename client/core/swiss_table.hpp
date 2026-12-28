#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

namespace florr::client::core {

inline constexpr std::size_t probe_group_width = 8;

enum class ProbeStatus {
  found,
  full,
  invalid,
};

struct ProbeResult {
  ProbeStatus status{ProbeStatus::invalid};
  std::uint32_t slot{};
  std::uint32_t displacement{};

  explicit operator bool() const noexcept { return status == ProbeStatus::found; }
};

class ProbeSequence {
 public:
  ProbeSequence(std::uint32_t mask, std::uint32_t hash) noexcept;

  static bool valid_mask(std::uint32_t mask) noexcept;
  std::uint32_t group() const noexcept { return group_; }
  std::uint32_t displacement() const noexcept { return displacement_; }
  void advance() noexcept;

 private:
  std::uint32_t mask_;
  std::uint32_t group_;
  std::uint32_t displacement_{};
};

// f623's narrow probe helper, not a hash container. Controls include at least
// seven trailing bytes: each group reads eight consecutive bytes, including
// the caller's mirrored tail, even when capacity is below the group width.
// `full`/`invalid` are candidate-side safety boundaries; the recovered valid
// path assumes a usable slot and does not define those outcomes.
ProbeResult find_first_available_slot(
    std::span<const std::uint8_t> controls, std::uint32_t mask,
    std::uint32_t hash) noexcept;

}  // namespace florr::client::core
