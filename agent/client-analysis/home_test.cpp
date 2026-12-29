// Snapshot regression only. No browser, socket, or reference client.
#include "core/frame_lifecycle.hpp"
#include "net/home_session.hpp"
#include "net/packet_writer.hpp"
#include <array>
#include <cassert>
#include <string>
#include <vector>
using namespace florr::client::core;
using namespace florr::client::net;

static std::string logbook;
template<char C> void record(void*, const FrameTiming&) noexcept { logbook += C; }

int main() {
  FrameLifecycle loop;
  FrameHooks hooks{nullptr, record<'S'>, record<'I'>, record<'R'>, record<'F'>};
  MainLoopInstaller timer{nullptr, [](void*) noexcept { logbook += 'T'; }};
  assert(loop.start(0, 1, hooks, timer) == FrameStatus::completed);
  assert(loop.start(0, 1, hooks, timer) == FrameStatus::already_scheduled);
  assert(loop.frame(2, hooks) == FrameStatus::completed);
  assert(logbook == "SIRFTSIRF");

  for (HomeHelloCredentials c : {HomeHelloCredentials{"", "test"}, HomeHelloCredentials{"resume", ""}}) {
    auto n = home_hello_size(c);
    assert(n && *n);
    std::vector<std::byte> buf(*n);
    PacketWriter full(buf), small(std::span{buf}.first(*n - 1));
    assert(write_home_hello(full, c) && full.size() == *n);
    assert(!write_home_hello(small, c) && small.failed());
  }
  std::array empty_update{std::byte{3}, std::byte{0}};
  assert(!read_home_connection_token({}));
  auto value = read_home_connection_token(empty_update);
  assert(value && value->empty());
  auto phase = HomeConnectionPhase::connecting;
  assert(complete_home_socket_open(phase) && !complete_home_socket_open(phase));
}
