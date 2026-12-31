#pragma once

#include "core/scalar_animation.hpp"
#include "ui/checkbox.hpp"
#include "ui/row_transition.hpp"

#include <array>
#include <optional>
#include <span>

namespace florr::client::ui {

struct AccountContentTextMetrics {
  CheckboxTextMetrics display_name;
  CheckboxTextMetrics account_id_label;
  CheckboxTextMetrics account_id;
  CheckboxTextMetrics support_pin;
  CheckboxTextMetrics support_pin_instructions1;
  CheckboxTextMetrics support_pin_instructions2;
};

struct AccountContentLayoutInput {
  CheckboxConstraints constraints;
  CheckboxExtent passkey;
  CheckboxExtent discord;
  CheckboxExtent apple;
  float passkey_layout_progress{};
  bool passkey_available{};
  std::span<const CheckboxExtent> linked_account_lines;
  // A negative native button width selects the available min/max width.
  float provider_button_width{};
  AccountContentTextMetrics text;
};

enum class AccountContentCellKind {
  passkey,
  discord,
  apple,
  provider_gap,
  linked_accounts,
  sign_out_gap,
  sign_out,
  profile_gap,
  display_name,
  account_id_label,
  account_id,
  support_pin,
  support_pin_instructions1,
  support_pin_instructions2,
};

struct AccountContentCell {
  AccountContentCellKind kind{};
  CheckboxConstraints constraints;
  CheckboxSizeRange size;
};

struct AccountContentMetrics {
  CheckboxSizeRange size;
  std::array<AccountContentCell, 14> cells;
};

// Measures the content stack only. The page shell owns its 20px outer inset,
// visibility transitions, provider measurements and text refresh lifetimes.
AccountContentMetrics measure_account_content(
    const AccountContentLayoutInput& input) noexcept;

struct AccountOuterMetrics {
  CheckboxConstraints constraints;
  CheckboxConstraints content_constraints;
  CheckboxSizeRange padded;
  CheckboxSizeRange size;
};

// Both measurements retain their first result until update(), even if a later
// caller supplies different constraints or child metrics in the same frame.
class AccountContentLayoutOwner {
 public:
  explicit AccountContentLayoutOwner(core::ScalarClock clock) noexcept;

  void update(bool passkey_available) noexcept;
  const AccountContentMetrics& measure_content(
      const AccountContentLayoutInput& input) noexcept;
  const AccountOuterMetrics& measure_outer(
      const AccountContentLayoutInput& input) noexcept;

  const RowTransition& passkey_transition() const noexcept { return passkey_; }
  double last_updated_at() const noexcept { return last_updated_at_; }
  bool content_measured() const noexcept { return content_.has_value(); }
  bool outer_measured() const noexcept { return outer_.has_value(); }

 private:
  core::ScalarClock clock_;
  double last_updated_at_{};
  RowTransition passkey_{};
  bool passkey_available_{};
  std::optional<AccountContentMetrics> content_;
  std::optional<AccountOuterMetrics> outer_;
};

}  // namespace florr::client::ui
