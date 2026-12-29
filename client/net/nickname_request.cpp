#include "net/nickname_request.hpp"

namespace florr::client::net {

bool write_nickname_request(PacketWriter& writer,
                            std::string_view raw) noexcept {
  if (raw.find('\0') != std::string_view::npos) return false;
  return writer.write_byte(2) && writer.write_cstring(raw);
}

}  // namespace florr::client::net
