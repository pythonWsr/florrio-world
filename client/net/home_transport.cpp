#include "net/home_transport.hpp"

#include "core/local_storage.hpp"
#include "net/home_account_token_ingress.hpp"
#include "net/home_socket_open.hpp"
#include "net/packet_reader.hpp"
#include "net/packet_writer.hpp"
#include "net/wire/reliable.hpp"

#include <algorithm>
#include <limits>
#include <utility>

namespace florr::client::net {

namespace {

constexpr std::size_t maximum_frame_bytes = 16 * 1024 * 1024;
constexpr std::size_t maximum_pending_requests = 1024;

PacketReader reader(std::span<const std::uint8_t> bytes) noexcept {
  return PacketReader(std::as_bytes(bytes));
}

struct SocketOpenContext {
  wire::Codec* codec{};
  HomeSocketTransportEffects effects{};
};

bool encode_and_send_hello(void* raw, std::span<const std::byte> logical) {
  auto& context = *static_cast<SocketOpenContext*>(raw);
  HomeTransport::Bytes bytes;
  bytes.reserve(logical.size());
  for (const auto byte : logical)
    bytes.push_back(std::to_integer<std::uint8_t>(byte));
  const auto encoded = context.codec->try_encode_client(bytes);
  if (!encoded) return false;
  return context.effects.send(context.effects.context, *encoded);
}

}  // namespace

void HomeTransport::begin(std::string connection_token) {
  if (session_started_) reset_logical_session();
  connection_token_ = std::move(connection_token);
  reset_physical_connection();
  phase_ = HomeConnectionPhase::connecting;
  session_started_ = true;
}

void HomeTransport::reconnect() {
  if (!session_started_) return;
  reset_physical_connection();
  phase_ = HomeConnectionPhase::connecting;
}

void HomeTransport::reset_physical_connection() noexcept {
  codec_.reset();
  phase_ = HomeConnectionPhase::inactive;
  disconnect_reason_ = 0;
  outgoing_.clear();
  messages_.clear();
  epoch_changed_ = false;
  for (auto& request : requests_) request.sent = false;
}

void HomeTransport::reset_logical_session() noexcept {
  requests_.clear();
  epoch_ = 0;
  tick_ = 0;
  reliable_sequence_ = 0;
  request_ack_ = 0;
  next_request_ = 1;
  unsupported_command_ = 0;
  has_epoch_ = false;
  epoch_changed_ = false;
}

bool HomeTransport::opened(core::LocalStorage& storage,
                           HomeSocketTransportEffects effects) {
  if (!effects.present || !effects.ready || !effects.send) __builtin_trap();
  SocketOpenContext context{&codec_, effects};
  const auto result = dispatch_home_socket_open(
      phase_, connection_token_, storage,
      {&context,
       [](void* raw) {
         auto& current = *static_cast<SocketOpenContext*>(raw);
         return current.effects.present(current.effects.context);
       },
       [](void* raw) {
         auto& current = *static_cast<SocketOpenContext*>(raw);
         return current.effects.ready(current.effects.context);
       },
       &encode_and_send_hello, nullptr});
  return result.sent;
}

void HomeTransport::closed() noexcept {
  phase_ = HomeConnectionPhase::inactive;
}

std::optional<std::uint32_t> HomeTransport::enqueue(
    std::span<const std::byte> command) {
  if (command.empty() || command.size() > maximum_frame_bytes ||
      requests_.size() >= maximum_pending_requests ||
      next_request_ == std::numeric_limits<std::uint32_t>::max()) {
    return std::nullopt;
  }
  const auto sequence = next_request_++;
  requests_.push_back({sequence, {command.begin(), command.end()}, false});
  return sequence;
}

bool HomeTransport::send_receipt(std::uint8_t opcode, std::uint32_t epoch,
                                 std::uint32_t value,
                                 HomeReceiveObserver observer) {
  std::array<std::uint8_t, 11> bytes{};
  PacketWriter writer(std::as_writable_bytes(std::span(bytes)));
  if (!writer.write_byte(opcode) || !writer.write_varuint32(epoch) ||
      !writer.write_varuint32(value)) return false;
  auto encoded = codec_.try_encode_client(
      std::span(bytes).first(writer.size()));
  if (!encoded) return false;
  if (observer.receipt_ready)
    observer.receipt_ready(observer.context, *encoded);
  else
    outgoing_.push_back(std::move(*encoded));
  return true;
}

bool HomeTransport::flush_requests() {
  std::size_t length = 0;
  for (const auto& request : requests_) {
    if (!request.sent) {
      if (length > maximum_frame_bytes - 5 ||
          request.command.size() > maximum_frame_bytes - length - 5) return false;
      length += request.command.size() + 5;
    }
  }
  if (!length) return true;
  Bytes body(length);
  PacketWriter writer(std::as_writable_bytes(std::span(body)));
  for (const auto& request : requests_) {
    if (request.sent) continue;
    if (!writer.write_varuint32(request.sequence)) return false;
    for (const auto byte : request.command) {
      if (!writer.write_byte(std::to_integer<std::uint8_t>(byte))) return false;
    }
  }
  body.resize(writer.size());
  wire::transform_reliable_body(body);
  Bytes frame(body.size() + 6);
  PacketWriter envelope(std::as_writable_bytes(std::span(frame)));
  if (!envelope.write_byte(1) || !envelope.write_varuint32(epoch_)) return false;
  frame.resize(envelope.size());
  frame.insert(frame.end(), body.begin(), body.end());
  auto encoded = codec_.try_encode_client(frame);
  if (!encoded) return false;
  outgoing_.push_back(std::move(*encoded));
  for (auto& request : requests_) request.sent = true;
  return true;
}

HomeReceiveStatus HomeTransport::receive(std::span<const std::uint8_t> bytes,
                                         HomeReceiveObserver observer) {
  epoch_changed_ = false;
  if (bytes.size() > maximum_frame_bytes) return HomeReceiveStatus::malformed;
  auto decoded = codec_.try_decode_server(bytes);
  if (!decoded) return HomeReceiveStatus::malformed;
  auto packet = reader(*decoded);
  const auto opcode = packet.read_byte();
  if (opcode == 1 || opcode == 5) {
    auto receipt = packet;
    const auto epoch = receipt.read_varuint32();
    const auto value = receipt.read_varuint32();
    if (receipt.failed()) return HomeReceiveStatus::malformed;
    if ((opcode == 1 || value != 0) &&
        !send_receipt(opcode == 1 ? 2 : 4, epoch, value, observer))
      return HomeReceiveStatus::malformed;
  }
  if (!decoded->empty() && observer.before_message)
    observer.before_message(observer.context);
  if (opcode == 3) {
    const auto token = read_home_connection_token(std::as_bytes(std::span(*decoded)));
    if (token) connection_token_ = *token;
    return HomeReceiveStatus::accepted;
  }
  if (opcode == 0) {
    disconnect_reason_ = packet.read_varuint32();
    closed();
    return HomeReceiveStatus::disconnected;
  }
  if (opcode != 1 && opcode != 5) return HomeReceiveStatus::unsupported;
  const auto epoch = packet.read_varuint32();
  if (packet.failed()) return HomeReceiveStatus::malformed;
  if (has_epoch_ && epoch < epoch_) return HomeReceiveStatus::stale_epoch;
  if (!has_epoch_) {
    epoch_changed_ = true;
    epoch_ = epoch;
    has_epoch_ = true;
    tick_ = reliable_sequence_ = request_ack_ = 0;
  } else if (epoch > epoch_) {
    reset_logical_session();
    epoch_changed_ = true;
    epoch_ = epoch;
    has_epoch_ = true;
  }
  return opcode == 5
      ? reliable(*decoded, packet.cursor())
      : snapshot(*decoded);
}

HomeReceiveStatus HomeTransport::reliable(
    std::span<const std::uint8_t> frame, std::size_t header_bytes) {
  const auto body = frame.subspan(header_bytes);
  Bytes plaintext(body.begin(), body.end());
  wire::transform_reliable_body(plaintext);
  auto packet = reader(plaintext);
  while (packet.remaining() && !packet.failed()) {
    const auto sequence = packet.read_varuint32();
    if (packet.failed()) return HomeReceiveStatus::malformed;
    HomeMessage message{};
    message.sequence = sequence;
    message.effects = sequence == 0 || sequence > reliable_sequence_;
    // Delivery is committed before the application command reader runs.
    if (message.effects && sequence) reliable_sequence_ = sequence;
    const auto command = packet.read_varuint32();
    if (packet.failed()) return HomeReceiveStatus::malformed;
    switch (command) {
      case 91:
        message.kind = HomeMessageKind::identity;
        message.text = parse_home_account_token_ingress(packet).value;
        break;
      case 72:
      case 90:
      case 43:
      case 96:
      case 3: {
        message.kind = command == 72 ? HomeMessageKind::profile
            : command == 90 ? HomeMessageKind::initialize
            : command == 43 ? HomeMessageKind::settings
            : command == 96 ? HomeMessageKind::passkey_challenge
                            : HomeMessageKind::passkey_unknown_credential;
        const auto length = packet.read_varuint32();
        const auto payload = packet.read_bytes(length);
        message.payload.assign(payload.begin(), payload.end());
        break;
      }
      case 82:
        message.kind = HomeMessageKind::authorization_reset;
        break;
      case 78:
        message.kind = HomeMessageKind::notice;
        message.text = packet.read_cstring();
        for (auto& color : message.color) color = packet.read_byte();
        break;
      case 39: {
        const auto key = packet.read_varuint32();
        auto arguments = decode_localized_arguments(packet);
        if (!arguments.ok()) return HomeReceiveStatus::malformed;
        message.kind = HomeMessageKind::nickname_error;
        message.localized.emplace(
            HomeLocalizedText{key, std::move(arguments.arguments)});
        break;
      }
      case 10:
        message.kind = HomeMessageKind::warp_start;
        break;
      case 6:
        message.kind = HomeMessageKind::warp_end;
        break;
      default:
        unsupported_command_ = command;
        return HomeReceiveStatus::unsupported;
    }
    if (packet.failed()) return HomeReceiveStatus::malformed;
    messages_.push_back(std::move(message));
  }
  return packet.failed() ? HomeReceiveStatus::malformed
                         : HomeReceiveStatus::accepted;
}

HomeReceiveStatus HomeTransport::snapshot(std::span<const std::uint8_t> frame) {
  HomeMessage message{};
  message.kind = HomeMessageKind::snapshot;
  message.effects = true;
  message.payload.assign(std::as_bytes(frame).begin(), std::as_bytes(frame).end());
  messages_.push_back(std::move(message));
  return HomeReceiveStatus::accepted;
}

void HomeTransport::consume_snapshot_header(std::uint32_t tick,
                                            std::uint32_t ack) {
  tick_ = tick;
  request_ack_ = ack;
  while (!requests_.empty() && requests_.front().sequence <= request_ack_) {
    requests_.pop_front();
  }
}

std::vector<HomeTransport::Bytes> HomeTransport::take_outgoing() {
  if (has_epoch_ && phase_ == HomeConnectionPhase::open) (void)flush_requests();
  return std::exchange(outgoing_, {});
}

std::vector<HomeMessage> HomeTransport::take_messages() {
  return std::exchange(messages_, {});
}

}  // namespace florr::client::net
