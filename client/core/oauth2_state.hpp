#pragma once

#include <cstdint>
#include <string>

namespace florr::client::core {

struct OAuth2StateRandomSource {
  void* context{};
  std::uint32_t (*word)(void* context) noexcept{};
};

// Owns the process-level OAuth state generator. The browser supplies only
// entropy; state shape and generation remain native and typed.
class OAuth2StateGenerator {
 public:
  std::string generate(const OAuth2StateRandomSource& source);
  void reset() noexcept;

 private:
  std::uint32_t engine_state_{1};
  bool initialized_{};
};

}  // namespace florr::client::core
