#pragma once

#include "net/home_session.hpp"

#include <cstddef>
#include <span>
#include <string_view>

namespace florr::client::core {
class LocalStorage;
}

namespace florr::client::net {

inline constexpr std::string_view home_account_token_key = "cp6_player_id";

struct HomeSocketOpenEffects {
  void* context{};
  // The original owner skips the browser ready-state selector when there is
  // no physical socket handle, but still completes its open-state transition.
  bool (*socket_present)(void*){};
  // Called only when a physical socket exists. A false result skips encoding
  // and sending while preserving the later phase transition.
  bool (*socket_ready)(void*){};
  // The transport owns socket availability, readiness, encoding and sending.
  // A normal failed attempt returns false; an exception interrupts opening.
  bool (*attempt_send)(void*, std::span<const std::byte> hello){};
  void (*notify_opened)(void*){};
};

struct HomeSocketOpenResult {
  bool sent{};
  bool notified{};
};

// The shared storage is read only for a fresh physical Hello. Both the read and
// the complete send attempt precede the phase mutation and consumer callback.
HomeSocketOpenResult dispatch_home_socket_open(
    HomeConnectionPhase& phase, std::string_view connection_token,
    core::LocalStorage& storage, HomeSocketOpenEffects effects);

}  // namespace florr::client::net
