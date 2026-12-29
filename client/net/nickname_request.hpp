#pragma once

#include "net/packet_writer.hpp"

#include <string_view>

namespace florr::client::net {

// The caller validates the raw nickname. Embedded NUL is refused here so the
// packet boundary cannot silently shorten it through write_cstring.
[[nodiscard]] bool write_nickname_request(PacketWriter& writer,
                                         std::string_view raw) noexcept;

}  // namespace florr::client::net
