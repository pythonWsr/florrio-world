#include "net/home_discovery.hpp"

#include <emscripten/bind.h>
#include <emscripten/val.h>

#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace florr::client::browser {
namespace {

bool object(const emscripten::val& value) {
  return !value.isNull() && !value.isUndefined() &&
      value.typeOf().as<std::string>() == "object" &&
      !emscripten::val::global("Array").call<bool>("isArray", value);
}

bool owns(const emscripten::val& value, const std::string& key) {
  return emscripten::val::global("Object").call<bool>("hasOwn", value, key);
}

std::string cstring(std::string value) {
  value.resize(value.find('\0') == std::string::npos
                   ? value.size() : value.find('\0'));
  return value;
}

std::optional<net::ServerDescriptor> server(const emscripten::val& value,
                                            std::string region = {}) {
  if (!object(value)) return std::nullopt;
  for (const auto* key : {"id", "ipv4"}) {
    if (!owns(value, key) ||
        value[key].typeOf().as<std::string>() != "string") return std::nullopt;
  }
  net::ServerDescriptor result{
      cstring(value["id"].as<std::string>()),
      cstring(value["ipv4"].as<std::string>()), {}, cstring(std::move(region))};
  if (owns(value, "ipv6") &&
      value["ipv6"].typeOf().as<std::string>() == "string")
    result.ipv6 = cstring(value["ipv6"].as<std::string>());
  return result;
}

std::optional<std::vector<net::ServerDescriptor>> catalog(
    const emscripten::val& value) {
  if (!object(value) || !owns(value, "servers") || !object(value["servers"]))
    return std::nullopt;
  std::vector<net::ServerDescriptor> result;
  const auto rows = value["servers"];
  const auto keys = emscripten::val::global("Object")
                        .call<emscripten::val>("keys", rows);
  const auto count = keys["length"].as<unsigned>();
  result.reserve(count);
  for (unsigned index = 0; index < count; ++index) {
    auto region = keys[index].as<std::string>();
    if (auto row = server(rows[region], region))
      result.push_back(std::move(*row));
  }
  return result;
}

emscripten::val descriptor(const net::ServerDescriptor& row) {
  auto result = emscripten::val::object();
  result.set("id", row.id);
  result.set("ipv4", row.ipv4);
  result.set("ipv6", row.ipv6);
  result.set("region", row.region);
  return result;
}

emscripten::val descriptors(const std::vector<net::ServerDescriptor>& rows) {
  auto result = emscripten::val::array();
  for (const auto& row : rows) result.call<void>("push", descriptor(row));
  return result;
}

class HomeDiscoveryHost {
 public:
  void endpoint_response(const emscripten::val& value) {
    discovery_.endpoint_response(catalog(value));
  }
  void latency_response(const emscripten::val& value) {
    discovery_.latency_response(catalog(value));
  }
  void server_response(const emscripten::val& value) {
    discovery_.server_response(server(value));
  }
  std::string phase() const {
    switch (discovery_.phase()) {
      case net::DiscoveryPhase::endpoint: return "endpoint";
      case net::DiscoveryPhase::latency_catalog: return "latency";
      case net::DiscoveryPhase::probing: return "probing";
      case net::DiscoveryPhase::complete: return "complete";
    }
    __builtin_trap();
  }
  emscripten::val probes() const {
    return descriptors(discovery_.probes());
  }
  emscripten::val probe_opened(unsigned index) {
    if (!discovery_.probe_opened(index)) return emscripten::val::null();
    auto result = emscripten::val::array();
    result.call<void>("push", 0);
    return result;
  }
  emscripten::val probe_message(unsigned index, const emscripten::val& value) {
    const auto bytes =
        emscripten::convertJSArrayToNumberVector<std::uint8_t>(value);
    if (!discovery_.probe_message(index, bytes)) return emscripten::val::null();
    auto result = emscripten::val::array();
    for (const auto byte : bytes) result.call<void>("push", byte);
    return result;
  }
  void probe_closed(unsigned index) { discovery_.probe_closed(index); }
  emscripten::val result() const {
    if (!discovery_.selected()) return emscripten::val::null();
    auto result = emscripten::val::object();
    result.set("server", descriptor(*discovery_.selected()));
    result.set("region", discovery_.selected()->region);
    result.set("rows", descriptors(discovery_.rows()));
    return result;
  }

 private:
  net::HomeDiscovery discovery_;
};

}  // namespace
}  // namespace florr::client::browser

EMSCRIPTEN_BINDINGS(home_discovery) {
  using florr::client::browser::HomeDiscoveryHost;
  emscripten::class_<HomeDiscoveryHost>("HomeDiscovery")
      .constructor<>()
      .function("endpointResponse", &HomeDiscoveryHost::endpoint_response)
      .function("latencyResponse", &HomeDiscoveryHost::latency_response)
      .function("serverResponse", &HomeDiscoveryHost::server_response)
      .function("phase", &HomeDiscoveryHost::phase)
      .function("probes", &HomeDiscoveryHost::probes)
      .function("probeOpened", &HomeDiscoveryHost::probe_opened)
      .function("probeMessage", &HomeDiscoveryHost::probe_message)
      .function("probeClosed", &HomeDiscoveryHost::probe_closed)
      .function("result", &HomeDiscoveryHost::result);
}
