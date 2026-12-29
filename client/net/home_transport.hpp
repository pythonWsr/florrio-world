#pragma once

#include "net/home_session.hpp"
#include "net/localized_arguments.hpp"
#include "net/wire/codec.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace florr::client::net {

enum class HomeMessageKind : std::uint8_t {
  identity,
  profile,
  initialize,
  settings,
  passkey_challenge,
  passkey_unknown_credential,
  authorization_reset,
  notice,
  warp_start,
  warp_end,
  snapshot,
  nickname_error,
};

struct HomeLocalizedText {
  std::uint32_t key{};
  std::vector<TranslationArgument> arguments;
};

struct HomeMessage {
  HomeMessageKind kind{};
  std::uint32_t sequence{};
  bool effects{};
  std::string text;
  std::vector<std::byte> payload;
  std::array<std::uint8_t, 3> color{};
  std::optional<HomeLocalizedText> localized;
};

enum class HomeReceiveStatus : std::uint8_t {
  accepted,
  stale_epoch,
  malformed,
  unsupported,
  disconnected,
};

// Owns physical codec state, the logical request queue and bounded wire events.
// Applying profile/settings and browser effects belongs to their typed owners.
class HomeTransport {
 public:
  using Bytes = wire::Codec::Bytes;

  void begin(std::string account_token, std::string connection_token = {});
  void reconnect();
  std::optional<Bytes> opened();
  void closed() noexcept;
  HomeReceiveStatus receive(std::span<const std::uint8_t> bytes);
  std::optional<std::uint32_t> enqueue(std::span<const std::byte> command);
  std::vector<Bytes> take_outgoing();
  std::vector<HomeMessage> take_messages();

  HomeConnectionPhase phase() const noexcept { return phase_; }
  bool has_epoch() const noexcept { return has_epoch_; }
  std::uint32_t epoch() const noexcept { return epoch_; }
  std::uint32_t tick() const noexcept { return tick_; }
  std::uint32_t reliable_sequence() const noexcept { return reliable_sequence_; }
  std::uint32_t request_ack() const noexcept { return request_ack_; }
  std::uint32_t disconnect_reason() const noexcept { return disconnect_reason_; }
  std::uint32_t unsupported_command() const noexcept { return unsupported_command_; }
  std::size_t pending_count() const noexcept { return requests_.size(); }
  bool epoch_changed() const noexcept { return epoch_changed_; }
  const std::string& connection_token() const noexcept { return connection_token_; }

 private:
  struct Request {
    std::uint32_t sequence{};
    std::vector<std::byte> command;
    bool sent{};
  };
  bool send_receipt(std::uint8_t opcode, std::uint32_t value);
  bool flush_requests();
  void reset_physical_connection() noexcept;
  void reset_logical_session() noexcept;
  HomeReceiveStatus reliable(std::span<const std::uint8_t> frame,
                             std::size_t header_bytes);
  HomeReceiveStatus snapshot(std::span<const std::uint8_t> frame,
                             std::size_t header_bytes);

  wire::Codec codec_{};
  HomeConnectionPhase phase_{};
  std::string account_token_;
  std::string connection_token_;
  std::deque<Request> requests_;
  std::vector<Bytes> outgoing_;
  std::vector<HomeMessage> messages_;
  std::uint32_t epoch_{};
  std::uint32_t tick_{};
  std::uint32_t reliable_sequence_{};
  std::uint32_t request_ack_{};
  std::uint32_t next_request_{1};
  std::uint32_t disconnect_reason_{};
  std::uint32_t unsupported_command_{};
  bool has_epoch_{};
  bool epoch_changed_{};
  bool session_started_{};
};

}  // namespace florr::client::net
