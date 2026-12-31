#pragma once

#include "ui/account_content_layout.hpp"
#include "ui/account_header.hpp"

namespace florr::client::ui {

// One page lifetime captures the initial header height. Each input-mode wrapper
// is constructed on demand and retains its own measurement until reached again.
class AccountPanelLayoutOwner {
 public:
  AccountPanelLayoutOwner(AccountHeader& header,
                          core::ScalarClock clock,
                          bool initial_touch_layout) noexcept;
  AccountPanelLayoutOwner(const AccountPanelLayoutOwner&) = delete;
  AccountPanelLayoutOwner& operator=(const AccountPanelLayoutOwner&) = delete;

  void update(bool touch_layout, bool passkey_available) noexcept;
  const AccountPanelMetrics& measure(
      const AccountContentLayoutInput& input, bool touch_layout) noexcept;

  CheckboxExtent reserved_header() const noexcept { return reserved_header_; }
  bool wrapper_initialized(bool touch_layout) const noexcept;
  bool wrapper_measured(bool touch_layout) const noexcept;
  AccountContentLayoutOwner& content_layout() noexcept { return content_; }
  const AccountContentLayoutOwner& content_layout() const noexcept {
    return content_;
  }

 private:
  struct Wrapper {
    CheckboxExtent reserved_header;
    std::optional<AccountPanelMetrics> metrics;
  };

  Wrapper& wrapper(bool touch_layout) noexcept;
  const std::optional<Wrapper>& selected(bool touch_layout) const noexcept;

  AccountHeader& header_;
  CheckboxExtent reserved_header_;
  AccountContentLayoutOwner content_;
  std::optional<Wrapper> desktop_;
  std::optional<Wrapper> touch_;
};

}  // namespace florr::client::ui
