#pragma once

#include "core/stored_account.hpp"
#include "net/packet_reader.hpp"

namespace florr::client::net {

struct StoredAccountIngress {
  core::StoredAccountFields fields;
  bool complete{};
};

// Reads the body after command 28. Diagnostics do not suppress its effects.
StoredAccountIngress parse_stored_account_ingress(PacketReader& reader);

}  // namespace florr::client::net
