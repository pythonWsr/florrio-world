#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace florr::client::ui {

inline constexpr double nickname_retry_delay_ms = 2000.0;
inline constexpr double nickname_error_duration_ms = 10000.0;

struct NicknameError {
  std::string text;
  double recorded_ms{};
};

class NicknameSubmission {
 public:
  // Call only after validation and the caller's activation gates pass.
  [[nodiscard]] bool begin(double now_ms) noexcept;
  void receive_error(std::string text, double now_ms, bool apply_effects);

  [[nodiscard]] bool pending() const noexcept { return pending_; }
  [[nodiscard]] double started_ms() const noexcept { return started_ms_; }
  [[nodiscard]] const std::optional<NicknameError>& stored_error() const noexcept {
    return error_;
  }
  [[nodiscard]] std::string_view error_text(double now_ms) const noexcept;

 private:
  double started_ms_{};
  bool pending_{};
  std::optional<NicknameError> error_;
};

}  // namespace florr::client::ui
