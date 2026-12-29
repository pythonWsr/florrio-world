#include "ui/nickname_submission.hpp"

#include <utility>

namespace florr::client::ui {

bool NicknameSubmission::begin(double now_ms) noexcept {
  if (pending_ && now_ms - started_ms_ < nickname_retry_delay_ms) return false;
  started_ms_ = now_ms;
  pending_ = true;
  return true;
}

void NicknameSubmission::receive_error(std::string text, double now_ms,
                                       bool apply_effects) {
  if (!apply_effects) return;
  pending_ = false;
  error_ = NicknameError{std::move(text), now_ms};
}

std::string_view NicknameSubmission::error_text(double now_ms) const noexcept {
  if (error_ && !(now_ms - error_->recorded_ms > nickname_error_duration_ms))
    return error_->text;
  return {};
}

}  // namespace florr::client::ui
