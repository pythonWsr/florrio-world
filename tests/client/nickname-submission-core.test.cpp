#include "net/nickname_request.hpp"
#include "ui/nickname_submission.hpp"

#include <array>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <limits>
#include <string>
#include <string_view>

namespace {

using florr::client::ui::NicknameSubmission;

void pending_retry_boundary() {
  NicknameSubmission submission;
  assert(!submission.pending());
  assert(!submission.stored_error());
  assert(submission.begin(100.0));
  assert(submission.pending() && submission.started_ms() == 100.0);
  assert(!submission.begin(2099.999));
  assert(submission.started_ms() == 100.0);
  assert(!submission.begin(99.0));
  assert(submission.begin(2100.0));
  assert(submission.pending() && submission.started_ms() == 2100.0);
  assert(submission.error_text(100000.0).empty());
  assert(submission.pending());
  assert(submission.begin(4100.001));
}

void response_ownership_and_duplicate_suppression() {
  NicknameSubmission submission;
  assert(submission.begin(100.0));
  submission.receive_error("ignored", 500.0, false);
  assert(submission.pending() && submission.started_ms() == 100.0);
  assert(!submission.stored_error());

  std::string text = "Nickname already taken.";
  submission.receive_error(text, 900.0, true);
  text.assign("changed outside owner");
  assert(!submission.pending() && submission.started_ms() == 100.0);
  assert(submission.stored_error()->text == "Nickname already taken.");
  assert(submission.stored_error()->recorded_ms == 900.0);
  assert(submission.error_text(899.0) == "Nickname already taken.");
  assert(submission.error_text(900.0) == "Nickname already taken.");
  assert(submission.error_text(10900.0) == "Nickname already taken.");
  assert(submission.error_text(10900.001).empty());
  assert(submission.stored_error()->text == "Nickname already taken.");
  assert(submission.stored_error()->recorded_ms == 900.0);

  assert(submission.begin(950.0));
  assert(submission.error_text(950.0) == "Nickname already taken.");
  submission.receive_error("still ignored", 1000.0, false);
  assert(submission.pending());
  assert(submission.stored_error()->text == "Nickname already taken.");
  assert(submission.stored_error()->recorded_ms == 900.0);
  submission.receive_error("", 1100.0, true);
  assert(!submission.pending());
  assert(submission.stored_error());
  assert(submission.stored_error()->text.empty());
  assert(submission.stored_error()->recorded_ms == 1100.0);
}

void nonfinite_clocks() {
  const auto nan = std::numeric_limits<double>::quiet_NaN();
  const auto infinity = std::numeric_limits<double>::infinity();
  NicknameSubmission submission;
  assert(submission.begin(nan));
  assert(std::isnan(submission.started_ms()));
  assert(submission.begin(0.0));
  assert(submission.started_ms() == 0.0);
  assert(submission.begin(nan));
  assert(std::isnan(submission.started_ms()));
  submission.receive_error("clock", nan, true);
  assert(submission.error_text(0.0) == "clock");
  assert(submission.error_text(nan) == "clock");
  assert(std::isnan(submission.stored_error()->recorded_ms));

  assert(submission.begin(infinity));
  assert(!submission.begin(0.0));
  assert(submission.begin(infinity));
  submission.receive_error("clock", 0.0, true);
  assert(submission.error_text(-infinity) == "clock");
  assert(submission.error_text(infinity).empty());
  assert(submission.error_text(nan) == "clock");
  submission.receive_error("clock", infinity, true);
  assert(submission.error_text(0.0) == "clock");
  assert(submission.error_text(infinity) == "clock");
}

void raw_request_bytes() {
  using florr::client::net::PacketWriter;
  using florr::client::net::write_nickname_request;
  for (const auto raw : {std::string_view("AbC_123"),
                         std::string_view("-AbC_"),
                         std::string_view("1234567890123")}) {
    std::array<std::byte, 32> storage{};
    PacketWriter writer(storage);
    assert(write_nickname_request(writer, raw));
    assert(!writer.failed());
    assert(writer.size() == raw.size() + 2);
    const auto bytes = writer.bytes();
    assert(bytes[0] == std::byte{2});
    for (std::size_t index = 0; index < raw.size(); ++index)
      assert(bytes[index + 1] == static_cast<std::byte>(raw[index]));
    assert(bytes.back() == std::byte{});
  }

  std::array<std::byte, 8> storage{};
  PacketWriter guarded(storage);
  assert(guarded.write_byte(77));
  assert(!write_nickname_request(guarded, std::string_view("abc\0def", 7)));
  assert(guarded.size() == 1 && guarded.bytes()[0] == std::byte{77});
  assert(!guarded.failed());

  for (std::size_t capacity = 0; capacity < 5; ++capacity) {
    PacketWriter writer(std::span(storage).first(capacity));
    assert(!write_nickname_request(writer, "abc"));
    assert(writer.failed());
    assert(writer.size() <= capacity);
  }
  PacketWriter exact(std::span(storage).first(5));
  assert(write_nickname_request(exact, "abc"));
  assert(exact.remaining() == 0);
  assert(!write_nickname_request(exact, "abc"));
  assert(exact.failed());
}

}  // namespace

int main() {
  pending_retry_boundary();
  response_ownership_and_duplicate_suppression();
  nonfinite_clocks();
  raw_request_bytes();
}
