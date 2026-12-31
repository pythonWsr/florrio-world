#include "net/stored_account_ingress.hpp"

#include <string>

namespace florr::client::net {

StoredAccountIngress parse_stored_account_ingress(PacketReader& reader) {
  StoredAccountIngress result;
  result.fields.provider = std::string(reader.read_cstring());
  result.fields.credential = std::string(reader.read_cstring());
  result.fields.additional_credential = std::string(reader.read_cstring());
  result.fields.retained_value =
      core::normalize_stored_account_scalar(reader.read_float64());
  result.fields.auxiliary = std::string(reader.read_cstring());
  result.fields.resource_source = std::string(reader.read_cstring());
  result.complete = !reader.failed();
  return result;
}

}  // namespace florr::client::net
