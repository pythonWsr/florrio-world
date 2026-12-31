#include "core/changelog_read_state.hpp"

#include "core/base64_record.hpp"

#include <span>

namespace florr::client::core {
namespace {

std::string_view take_string(std::string_view& bytes) noexcept {
  const auto end = bytes.find('\0');
  const auto result = bytes.substr(0, end);
  if (end == std::string_view::npos) bytes = {};
  else bytes.remove_prefix(end + 1);
  return result;
}

}  // namespace

ChangelogReadState::ChangelogReadState(
    LocalStorage& storage, std::string_view locale, std::string_view revision)
    : storage_(storage), locale_(locale), revision_(revision) {}

ChangelogReadState::ChangelogReadState(
    LocalStorage& storage, std::string_view locale,
    ChangelogRevisionSource revision)
    : storage_(storage), locale_(locale), revision_source_(revision) {
  if (!revision.read) __builtin_trap();
}

std::string_view ChangelogReadState::revision() {
  if (!revision_) revision_.emplace(revision_source_.read(revision_source_.context));
  return *revision_;
}

bool ChangelogReadState::attention() {
  const auto stored = storage_.read("changelog");
  if (!stored) {
    mark_read();
    return false;
  }
  const auto decoded = decode_base64_record(*stored);
  std::string record;
  record.reserve(decoded.size());
  for (const auto byte : decoded)
    record.push_back(static_cast<char>(std::to_integer<unsigned char>(byte)));
  std::string_view remaining = record;
  if (take_string(remaining) != locale_) return false;
  return take_string(remaining) != revision();
}

void ChangelogReadState::mark_read() {
  if (acknowledged_) return;
  std::string record = locale_.substr(0, locale_.find('\0'));
  record.push_back('\0');
  const auto current = revision();
  record.append(current.substr(0, current.find('\0')));
  record.push_back('\0');
  storage_.write("changelog",
                 encode_base64_record(std::as_bytes(std::span(record))));
  acknowledged_ = true;
}

}  // namespace florr::client::core
