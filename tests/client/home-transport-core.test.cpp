#include "net/home_transport.hpp"
#include "net/packet_reader.hpp"
#include "net/packet_writer.hpp"
#include "net/wire/reliable.hpp"

#include <array>
#include <cassert>
#include <cstdint>
#include <span>
#include <vector>

using namespace florr::client::net;
using Bytes = HomeTransport::Bytes;

namespace {

Bytes reliable(std::uint32_t epoch, std::span<const std::uint8_t> body) {
  Bytes encoded(body.begin(), body.end());
  florr::wire::transform_reliable_body(encoded);
  std::array<std::uint8_t, 6> header{};
  PacketWriter writer(std::as_writable_bytes(std::span(header)));
  assert(writer.write_byte(5) && writer.write_varuint32(epoch));
  Bytes result(header.begin(), header.begin() + writer.size());
  result.insert(result.end(), encoded.begin(), encoded.end());
  return result;
}

PacketReader packet(const Bytes& bytes) {
  return PacketReader(std::as_bytes(std::span(bytes)));
}

void hello_and_resume() {
  HomeTransport home;
  florr::wire::Codec server;
  home.begin("account");
  const auto hello = home.opened();
  assert(hello && home.phase() == HomeConnectionPhase::open);
  assert(hello->front() == 48);
  auto decoded = server.try_decode_client(*hello);
  assert(decoded);
  auto reader = packet(*decoded);
  assert(reader.read_byte() == 48);
  assert(reader.read_cstring() == "52618caec8c835bda88ce34c17aa6214ef3f7f84");
  assert(reader.read_cstring() == "account");
  assert(reader.read_cstring() == "52618caec8c835bda88ce34c17aa6214ef3f7f84");
  assert(!reader.failed() && !reader.remaining());
  home.begin("account", "connection");
  server.reset();
  const auto resume = home.opened();
  assert(resume);
  decoded = server.try_decode_client(*resume);
  assert(decoded);
  reader = packet(*decoded);
  assert(reader.read_byte() == 49);
  assert(reader.read_cstring() == "connection");
  assert(!reader.failed() && !reader.remaining());
}

void native_command_boundaries_and_receipts() {
  HomeTransport home;
  florr::wire::Codec server;
  home.begin("");
  assert(home.opened());
  constexpr std::array command{std::byte{27}};
  assert(home.enqueue(command) == 1);
  assert(home.take_outgoing().empty());
  constexpr std::array<std::uint8_t, 14> commands{
      1, 91, 'a', 0, 2, 72, 2, 12, 0, 3, 90, 0, 4, 43};
  auto body = Bytes(commands.begin(), commands.end());
  body.push_back(0);
  const auto logical = reliable(7, body);
  const auto encoded = server.try_encode_server(logical);
  assert(encoded);
  assert(home.receive(*encoded) == HomeReceiveStatus::accepted);
  assert(home.epoch_changed() && home.epoch() == 7);
  const auto messages = home.take_messages();
  assert(messages.size() == 4);
  assert(messages[0].kind == HomeMessageKind::identity && messages[0].text == "a");
  assert(messages[1].kind == HomeMessageKind::profile);
  assert(messages[1].payload == std::vector<std::byte>({std::byte{12}, std::byte{0}}));
  assert(messages[2].kind == HomeMessageKind::initialize &&
         messages[2].payload.empty());
  assert(messages[3].kind == HomeMessageKind::settings);
  for (const auto& message : messages) assert(message.effects);
  const auto outgoing = home.take_outgoing();
  assert(outgoing.size() == 2);
  auto receipt = server.try_decode_client(outgoing[0]);
  assert(receipt);
  auto received = packet(*receipt);
  assert(received.read_byte() == 4 && received.read_varuint32() == 7);
  const Bytes ciphertext_bytes(logical.begin() + 2, logical.end());
  auto ciphertext = packet(ciphertext_bytes);
  assert(received.read_varuint32() == ciphertext.read_varuint32());
  auto request = server.try_decode_client(outgoing[1]);
  assert(request);
  received = packet(*request);
  assert(received.read_byte() == 1 && received.read_varuint32() == 7);
  auto requests = Bytes(request->begin() + received.cursor(), request->end());
  florr::wire::transform_reliable_body(requests);
  received = packet(requests);
  assert(received.read_varuint32() == 1 && received.read_varuint32() == 27);
  assert(!received.remaining());

  const auto duplicate = server.try_encode_server(logical);
  assert(duplicate && home.receive(*duplicate) == HomeReceiveStatus::accepted);
  for (const auto& message : home.take_messages()) assert(!message.effects);
  assert(home.take_outgoing().size() == 1);
}

void snapshot_ack_and_unknown_tail() {
  HomeTransport home;
  florr::wire::Codec server;
  home.begin("");
  assert(home.opened());
  constexpr std::array command{std::byte{27}};
  assert(home.enqueue(command));
  const Bytes snapshot{1, 3, 9, 1, 7, 0, 0, 0, 0, 0, 0, 0,
                       0, 0, 0, 0, 0, 0};
  auto encoded = server.try_encode_server(snapshot);
  assert(encoded && home.receive(*encoded) == HomeReceiveStatus::accepted);
  assert(home.tick() == 9 && home.request_ack() == 1 && home.pending_count() == 0);
  auto messages = home.take_messages();
  assert(messages.size() == 1 && messages[0].kind == HomeMessageKind::snapshot);
  auto outgoing = home.take_outgoing();
  assert(outgoing.size() == 1);
  auto receipt = server.try_decode_client(outgoing.front());
  assert(receipt);
  auto received = packet(*receipt);
  assert(received.read_byte() == 2);
  assert(received.read_varuint32() == 3 && received.read_varuint32() == 9);
  const std::array<std::uint8_t, 8> unknown{1, 91, 'b', 0, 2, 99, 3, 72};
  encoded = server.try_encode_server(reliable(3, unknown));
  assert(encoded && home.receive(*encoded) == HomeReceiveStatus::unsupported);
  assert(home.unsupported_command() == 99);
  messages = home.take_messages();
  assert(messages.size() == 1 && messages[0].kind == HomeMessageKind::identity);
  encoded = server.try_encode_server(reliable(2, unknown));
  assert(encoded && home.receive(*encoded) == HomeReceiveStatus::stale_epoch);
  assert(home.take_messages().empty());
}

void bounded_failures_and_tokens() {
  HomeTransport home;
  florr::wire::Codec server;
  home.begin("");
  assert(home.opened());
  const Bytes token{3, 'c', 'o', 'n', 'n'};
  auto encoded = server.try_encode_server(token);
  assert(encoded && home.receive(*encoded) == HomeReceiveStatus::accepted);
  assert(home.connection_token() == "conn" && !home.has_epoch());
  encoded = server.try_encode_server(reliable(1, Bytes{1, 72, 5, 12, 0}));
  assert(encoded && home.receive(*encoded) == HomeReceiveStatus::malformed);
  assert(home.take_messages().empty());
  assert(home.receive({}) == HomeReceiveStatus::malformed);
  encoded = server.try_encode_server(Bytes{0, 4});
  assert(encoded && home.receive(*encoded) == HomeReceiveStatus::disconnected);
  assert(home.disconnect_reason() == 4 && home.phase() == HomeConnectionPhase::inactive);
  florr::wire::Codec codec;
  const auto tx = codec.client_tx_state();
  const auto rx = codec.client_rx_state();
  assert(!codec.try_encode_client({}) && !codec.try_decode_server(Bytes{100}));
  assert(codec.client_tx_state() == tx && codec.client_rx_state() == rx);
}

void reconnect_and_epoch_lifecycle() {
  HomeTransport home;
  florr::wire::Codec server;
  constexpr std::array command{std::byte{27}};

  home.reconnect();
  assert(home.phase() == HomeConnectionPhase::inactive);

  // Explicit intent may arrive before asynchronous session discovery finishes.
  assert(home.enqueue(command) == 1);
  home.begin("");
  assert(home.opened());
  auto encoded = server.try_encode_server(reliable(7, Bytes{0, 10}));
  assert(encoded && home.receive(*encoded) == HomeReceiveStatus::accepted);
  auto outgoing = home.take_outgoing();
  assert(outgoing.size() == 2);
  assert(home.pending_count() == 1);
  (void)home.take_messages();

  // A newer logical epoch destroys the old owner state; pending requests and
  // request numbering start over rather than being replayed into the new owner.
  encoded = server.try_encode_server(reliable(8, Bytes{0, 10}));
  assert(encoded && home.receive(*encoded) == HomeReceiveStatus::accepted);
  assert(home.epoch_changed() && home.epoch() == 8 && home.pending_count() == 0);
  assert(home.take_outgoing().size() == 1);
  assert(home.enqueue(command) == 1);
  assert(home.take_outgoing().size() == 1);
  (void)home.take_messages();

  // A physical reconnect keeps the logical owner and its request numbering.
  encoded = server.try_encode_server(Bytes{3, 'c', 0});
  assert(encoded && home.receive(*encoded) == HomeReceiveStatus::accepted);
  home.closed();
  home.reconnect();
  assert(home.phase() == HomeConnectionPhase::connecting);
  assert(home.has_epoch() && home.epoch() == 8 && !home.epoch_changed());
  server.reset();
  const auto hello = home.opened();
  assert(hello);
  auto decoded = server.try_decode_client(*hello);
  assert(decoded);
  auto received = packet(*decoded);
  assert(received.read_byte() == 49 && received.read_cstring() == "c");
  assert(!received.failed() && !received.remaining());
  encoded = server.try_encode_server(reliable(8, Bytes{0, 10}));
  assert(encoded && home.receive(*encoded) == HomeReceiveStatus::accepted);
  assert(!home.epoch_changed() && home.pending_count() == 1);
  outgoing = home.take_outgoing();
  assert(outgoing.size() == 2);
  assert(server.try_decode_client(outgoing.front()));
  decoded = server.try_decode_client(outgoing.back());
  assert(decoded);
  received = packet(*decoded);
  assert(received.read_byte() == 1 && received.read_varuint32() == 8);
  Bytes requests(decoded->begin() + received.cursor(), decoded->end());
  florr::wire::transform_reliable_body(requests);
  received = packet(requests);
  assert(received.read_varuint32() == 1 && received.read_varuint32() == 27);
  assert(!received.failed() && !received.remaining());
  assert(home.enqueue(command) == 2);
  assert(home.pending_count() == 2);

  // A fresh begin creates a new logical owner and clears prior epoch/request
  // state, including the old connection's pending commands.
  home.begin("new-account");
  assert(!home.has_epoch() && home.epoch() == 0 && home.pending_count() == 0);
  assert(home.connection_token().empty() && home.take_outgoing().empty());
  assert(home.enqueue(command) == 1);
  server.reset();
  assert(home.opened());
  encoded = server.try_encode_server(reliable(1, Bytes{0, 10}));
  assert(encoded && home.receive(*encoded) == HomeReceiveStatus::accepted);
  assert(home.epoch_changed() && home.epoch() == 1 && home.pending_count() == 1);
  assert(home.take_outgoing().size() == 2);
}

void same_epoch_resume_keeps_confirmed_progress() {
  HomeTransport home;
  florr::wire::Codec server;
  constexpr std::array command{std::byte{27}};
  home.begin("");
  assert(home.opened());
  assert(home.enqueue(command) == 1);
  assert(home.enqueue(command) == 2);
  auto encoded = server.try_encode_server(reliable(7, Bytes{5, 91, 'a', 0}));
  assert(encoded && home.receive(*encoded) == HomeReceiveStatus::accepted);
  assert(home.has_epoch() && home.epoch_changed() && home.reliable_sequence() == 5);
  const auto initial = home.take_messages();
  assert(initial.size() == 1 && initial.front().effects);
  (void)home.take_outgoing();
  encoded = server.try_encode_server(Bytes{1, 7, 11, 1, 0});
  assert(encoded && home.receive(*encoded) == HomeReceiveStatus::accepted);
  assert(home.tick() == 11 && home.request_ack() == 1 && home.pending_count() == 1);
  (void)home.take_messages();
  (void)home.take_outgoing();
  encoded = server.try_encode_server(Bytes{3, 'c', 0});
  assert(encoded && home.receive(*encoded) == HomeReceiveStatus::accepted);

  home.closed();
  home.reconnect();
  assert(home.has_epoch() && home.epoch() == 7 && !home.epoch_changed());
  assert(home.tick() == 11 && home.reliable_sequence() == 5);
  assert(home.request_ack() == 1 && home.pending_count() == 1);
  server.reset();
  const auto hello = home.opened();
  assert(hello);
  auto decoded = server.try_decode_client(*hello);
  assert(decoded);
  auto received = packet(*decoded);
  assert(received.read_byte() == 49 && received.read_cstring() == "c");
  assert(!received.failed() && !received.remaining());

  encoded = server.try_encode_server(reliable(7, Bytes{5, 91, 'b', 0}));
  assert(encoded && home.receive(*encoded) == HomeReceiveStatus::accepted);
  assert(!home.epoch_changed() && home.reliable_sequence() == 5);
  const auto duplicate = home.take_messages();
  assert(duplicate.size() == 1 && !duplicate.front().effects);
  auto outgoing = home.take_outgoing();
  assert(outgoing.size() == 2);
  assert(server.try_decode_client(outgoing.front()));
  decoded = server.try_decode_client(outgoing.back());
  assert(decoded);
  received = packet(*decoded);
  assert(received.read_byte() == 1 && received.read_varuint32() == 7);
  Bytes requests(decoded->begin() + received.cursor(), decoded->end());
  florr::wire::transform_reliable_body(requests);
  received = packet(requests);
  assert(received.read_varuint32() == 2 && received.read_varuint32() == 27);
  assert(!received.failed() && !received.remaining());
  assert(home.enqueue(command) == 3);
  assert(home.pending_count() == 2 && home.request_ack() == 1);
  outgoing = home.take_outgoing();
  assert(outgoing.size() == 1);
  assert(server.try_decode_client(outgoing.front()));

  encoded = server.try_encode_server(Bytes{1, 7, 10, 0, 0});
  assert(encoded && home.receive(*encoded) == HomeReceiveStatus::accepted);
  assert(home.tick() == 11 && home.reliable_sequence() == 5);
  assert(home.request_ack() == 1 && home.pending_count() == 2);
  (void)home.take_messages();
  (void)home.take_outgoing();
  encoded = server.try_encode_server(reliable(7, Bytes{6, 91, 'c', 0}));
  assert(encoded && home.receive(*encoded) == HomeReceiveStatus::accepted);
  const auto fresh = home.take_messages();
  assert(fresh.size() == 1 && fresh.front().effects);
  assert(home.reliable_sequence() == 6 && !home.epoch_changed());
}

void new_epoch_restarts_confirmed_progress() {
  HomeTransport home;
  florr::wire::Codec server;
  constexpr std::array command{std::byte{27}};
  home.begin("");
  assert(home.opened());
  assert(home.enqueue(command) == 1);
  auto encoded = server.try_encode_server(reliable(7, Bytes{5, 91, 'a', 0}));
  assert(encoded && home.receive(*encoded) == HomeReceiveStatus::accepted);
  (void)home.take_messages();
  (void)home.take_outgoing();
  encoded = server.try_encode_server(Bytes{1, 7, 11, 1, 0});
  assert(encoded && home.receive(*encoded) == HomeReceiveStatus::accepted);
  assert(home.tick() == 11 && home.request_ack() == 1 && home.pending_count() == 0);
  assert(home.enqueue(command) == 2);
  (void)home.take_messages();
  (void)home.take_outgoing();

  encoded = server.try_encode_server(reliable(8, Bytes{1, 91, 'b', 0}));
  assert(encoded && home.receive(*encoded) == HomeReceiveStatus::accepted);
  assert(home.epoch_changed() && home.epoch() == 8);
  assert(home.tick() == 0 && home.request_ack() == 0 && home.pending_count() == 0);
  assert(home.reliable_sequence() == 1);
  const auto messages = home.take_messages();
  assert(messages.size() == 1 && messages.front().effects);
  assert(home.take_outgoing().size() == 1);
  assert(home.enqueue(command) == 1);

  home.begin("new-account");
  assert(!home.has_epoch() && !home.epoch_changed());
  assert(home.tick() == 0 && home.reliable_sequence() == 0);
  assert(home.request_ack() == 0 && home.pending_count() == 0);
  assert(home.enqueue(command) == 1);
}

void malformed_payload_preserves_original_sequence_advance() {
  HomeTransport home;
  florr::wire::Codec server;
  home.begin("");
  assert(home.opened());
  auto encoded = server.try_encode_server(reliable(1, Bytes{1, 72, 5, 12, 0}));
  assert(encoded && home.receive(*encoded) == HomeReceiveStatus::malformed);
  assert(home.reliable_sequence() == 1 && home.take_messages().empty());
  (void)home.take_outgoing();

  // The original dispatcher advances the reliable sequence before entering the
  // command payload reader, so a repaired duplicate remains skip-effects.
  encoded = server.try_encode_server(reliable(1, Bytes{1, 72, 2, 12, 0}));
  assert(encoded && home.receive(*encoded) == HomeReceiveStatus::accepted);
  const auto messages = home.take_messages();
  assert(messages.size() == 1 && !messages.front().effects);
  encoded = server.try_encode_server(reliable(1, Bytes{2, 0x80}));
  assert(encoded && home.receive(*encoded) == HomeReceiveStatus::malformed);
  assert(home.reliable_sequence() == 2 && home.take_messages().empty());
}

void nickname_errors_keep_argument_and_record_boundaries() {
  HomeTransport home;
  florr::wire::Codec server;
  home.begin("");
  assert(home.opened());
  const Bytes body{1, 39, 0xd2, 0x09, 2, 7, 3, 11, 't', 'a', 'k', 'e', 'n', 0,
                   2, 78, 'n', 0, 255, 102, 102};
  const auto deliver = [&](const Bytes& value) {
    const auto encoded = server.try_encode_server(reliable(1, value));
    assert(encoded);
    return home.receive(*encoded);
  };
  assert(deliver(body) == HomeReceiveStatus::accepted);
  auto messages = home.take_messages();
  assert(messages.size() == 2);
  const auto& error = messages.front();
  assert(error.kind == HomeMessageKind::nickname_error && error.effects);
  assert(error.localized && error.localized->key == 1234);
  assert(error.localized->arguments.size() == 2);
  assert(std::get<std::uint32_t>(error.localized->arguments[0]) == 3);
  assert(std::get<std::string>(error.localized->arguments[1]) == "taken");
  assert(messages[1].kind == HomeMessageKind::notice && messages[1].text == "n");

  assert(deliver(body) == HomeReceiveStatus::accepted);
  messages = home.take_messages();
  assert(messages.size() == 2 && !messages[0].effects && !messages[1].effects);
  assert(std::get<std::string>(messages[0].localized->arguments[1]) == "taken");

  assert(deliver(Bytes{3, 39, 1, 1, 11, 'x'}) == HomeReceiveStatus::malformed);
  assert(home.reliable_sequence() == 3 && home.take_messages().empty());
  assert(deliver(Bytes{4, 39, 1, 1, 99}) == HomeReceiveStatus::malformed);
  assert(home.reliable_sequence() == 4 && home.take_messages().empty());
  assert(deliver(Bytes{5, 39, 1, 0, 6, 10}) == HomeReceiveStatus::accepted);
  messages = home.take_messages();
  assert(messages.size() == 2 && messages[0].localized->arguments.empty());
  assert(messages[1].kind == HomeMessageKind::warp_start);
}

void passkey_responses_keep_payload_and_record_boundaries() {
  HomeTransport home;
  florr::wire::Codec server;
  home.begin("");
  assert(home.opened());
  const auto deliver = [&](const Bytes& value) {
    const auto encoded = server.try_encode_server(reliable(1, value));
    assert(encoded);
    return home.receive(*encoded);
  };
  const Bytes body{1, 96, 4, 0, 127, 128, 255,
                   2, 3, 3, 2, 3, 4,
                   3, 82,
                   4, 78, 'n', 0, 255, 102, 102};
  assert(deliver(body) == HomeReceiveStatus::accepted);
  auto messages = home.take_messages();
  assert(messages.size() == 4);
  assert(messages[0].kind == HomeMessageKind::passkey_challenge);
  assert(messages[0].payload == std::vector<std::byte>({
      std::byte{0}, std::byte{127}, std::byte{128}, std::byte{255}}));
  assert(messages[1].kind == HomeMessageKind::passkey_unknown_credential);
  assert(messages[1].payload ==
         std::vector<std::byte>({std::byte{2}, std::byte{3}, std::byte{4}}));
  assert(messages[2].kind == HomeMessageKind::authorization_reset);
  assert(messages[2].payload.empty());
  assert(messages[3].kind == HomeMessageKind::notice && messages[3].text == "n");
  for (const auto& message : messages) assert(message.effects);
  assert(deliver(body) == HomeReceiveStatus::accepted);
  messages = home.take_messages();
  assert(messages.size() == 4);
  for (const auto& message : messages) assert(!message.effects);

  for (const auto command : {std::uint8_t{3}, std::uint8_t{96}}) {
    const auto sequence = static_cast<std::uint8_t>(command == 3 ? 5 : 6);
    assert(deliver(Bytes{sequence, command, 5, 1, 2}) == HomeReceiveStatus::malformed);
    assert(home.reliable_sequence() == sequence && home.take_messages().empty());
  }
  assert(deliver(Bytes{7, 96, 0, 8, 3, 0, 9, 82}) == HomeReceiveStatus::accepted);
  messages = home.take_messages();
  assert(messages.size() == 3);
  assert(messages[0].payload.empty() && messages[1].payload.empty());
  assert(messages[2].kind == HomeMessageKind::authorization_reset);
}

}  // namespace

int main() {
  hello_and_resume();
  native_command_boundaries_and_receipts();
  snapshot_ack_and_unknown_tail();
  bounded_failures_and_tokens();
  reconnect_and_epoch_lifecycle();
  same_epoch_resume_keeps_confirmed_progress();
  new_epoch_restarts_confirmed_progress();
  malformed_payload_preserves_original_sequence_advance();
  nickname_errors_keep_argument_and_record_boundaries();
  passkey_responses_keep_payload_and_record_boundaries();
}
