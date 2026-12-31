#include "core/oauth2_state.hpp"

#include "core/random.hpp"

#include <array>

namespace florr::client::core {
namespace {

constexpr std::string_view alphabet =
    "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
constexpr std::uint32_t minstd_modulus = 2147483647u;

}  // namespace

std::string OAuth2StateGenerator::generate(
    const OAuth2StateRandomSource& source) {
  if (!initialized_) {
    if (!source.word) return {};
    engine_state_ = source.word(source.context) % minstd_modulus;
    if (engine_state_ == 0) engine_state_ = 1;
    initialized_ = true;
  }

  std::string result;
  result.reserve(32);
  for (unsigned index = 0; index != 32; ++index) {
    const auto value = random_integer(engine_state_, 0, 61);
    result.push_back(alphabet[value]);
  }
  return result;
}

void OAuth2StateGenerator::reset() noexcept {
  engine_state_ = 1;
  initialized_ = false;
}

}  // namespace florr::client::core
