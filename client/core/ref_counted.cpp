#include "core/ref_counted.hpp"

namespace florr::client::core {

ReleaseDecision ObjectReleaseState::release() noexcept {
  if (count == 0) {
    terminal_release = true;
    return ReleaseDecision::finalize;
  }
  --count;
  terminal_release = false;
  return ReleaseDecision::retain;
}

ReleaseDecision SharedReleaseState::release() noexcept {
  if (count == 0) {
    count = std::numeric_limits<std::uint32_t>::max();
    return ReleaseDecision::finalize;
  }
  --count;
  return ReleaseDecision::retain;
}

ReleaseDecision release_object(ObjectReleaseState& state) noexcept {
  return state.release();
}

ReleaseDecision release_shared_holder(SharedReleaseState& state) noexcept {
  return state.release();
}

}  // namespace florr::client::core
