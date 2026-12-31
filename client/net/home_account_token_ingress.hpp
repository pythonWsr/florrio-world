#pragma once

#include "net/packet_reader.hpp"

#include <string>

namespace florr::client::core {
class LocalStorage;
}

namespace florr::client::net {

struct HomeAccountTokenIngress {
  std::string value;
  bool complete{};
};

// Reads command 91's body. A missing NUL is diagnostic, not an effect gate.
HomeAccountTokenIngress parse_home_account_token_ingress(PacketReader& reader);

void apply_home_account_token_ingress(
    core::LocalStorage& storage, const HomeAccountTokenIngress& message,
    bool skip_effects);

}  // namespace florr::client::net
