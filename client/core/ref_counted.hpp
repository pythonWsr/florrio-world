#pragma once

#include <cstdint>
#include <limits>
#include <memory>

namespace florr::client::core {

// The ABI observed two distinct release protocols. Object releases treat a
// zero count as the terminal decision and leave that value unchanged; shared
// holder releases underflow zero to UINT32_MAX and then drive a holder
// finalizer before the owner destructor.
enum class ReleaseDecision : std::uint8_t {
  retain,
  finalize,
};

struct ObjectReleaseState {
  std::uint32_t count{};
  bool terminal_release{};

  [[nodiscard]] ReleaseDecision release() noexcept;
  [[nodiscard]] bool terminal() const noexcept { return terminal_release; }
};

struct SharedReleaseState {
  std::uint32_t count{};

  [[nodiscard]] ReleaseDecision release() noexcept;
  [[nodiscard]] bool terminal() const noexcept {
    return count == std::numeric_limits<std::uint32_t>::max();
  }
};

[[nodiscard]] ReleaseDecision release_object(
    ObjectReleaseState& state) noexcept;
[[nodiscard]] ReleaseDecision release_shared_holder(
    SharedReleaseState& state) noexcept;

// Candidate-facing objects use the standard library's ownership semantics.
// This alias is deliberately only a spelling for std::shared_ptr; the
// recovered Wasm count values above are not a replacement shared-pointer
// implementation.
template <class T>
using CandidateOwner = std::shared_ptr<T>;

}  // namespace florr::client::core
