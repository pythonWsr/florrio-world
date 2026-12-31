#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace florr::client::net {

struct ServerDescriptor {
  std::string id;
  std::string ipv4;
  std::string ipv6;
  std::string region;

  bool operator==(const ServerDescriptor&) const = default;
};

enum class DiscoveryPhase : std::uint8_t {
  endpoint,
  latency_catalog,
  probing,
  complete,
};

class HomeDiscovery {
 public:
  void endpoint_response(
      std::optional<std::vector<ServerDescriptor>> servers);
  void server_response(std::optional<ServerDescriptor> server);
  void latency_response(
      std::optional<std::vector<ServerDescriptor>> servers);

  bool probe_opened(std::size_t index) const noexcept;
  // True requests an echo of the complete received payload.
  bool probe_message(std::size_t index,
                     std::span<const std::uint8_t> payload);
  void probe_closed(std::size_t index) noexcept;

  DiscoveryPhase phase() const noexcept { return phase_; }
  const std::vector<ServerDescriptor>& rows() const noexcept { return rows_; }
  // Indices remain stable until this owner is destroyed.
  const std::vector<ServerDescriptor>& probes() const noexcept { return probes_; }
  const std::optional<ServerDescriptor>& selected() const noexcept {
    return selected_;
  }
  bool probe_active(std::size_t index) const noexcept;
  std::uint32_t probe_received(std::size_t index) const noexcept;

 private:
  struct ProbeProgress {
    bool active{true};
    std::uint32_t received{};
  };

  void complete(std::optional<ServerDescriptor> selected);

  DiscoveryPhase phase_{DiscoveryPhase::endpoint};
  std::vector<ServerDescriptor> rows_;
  std::vector<ServerDescriptor> probes_;
  std::vector<ProbeProgress> progress_;
  std::optional<ServerDescriptor> selected_;
};

}  // namespace florr::client::net
