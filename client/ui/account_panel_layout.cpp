#include "ui/account_panel_layout.hpp"

namespace florr::client::ui {
namespace {

CheckboxExtent capture_header(AccountHeader& header,
                              bool touch_layout) noexcept {
  header.invalidate_measurement();
  const CheckboxConstraints initial{{500.0f, 500.0f}, {500.0f, 500.0f}};
  return {0.0f, header.measure(initial, touch_layout).size.minimum.height};
}

}  // namespace

AccountPanelLayoutOwner::AccountPanelLayoutOwner(
    AccountHeader& header, core::ScalarClock clock,
    bool initial_touch_layout) noexcept
    : header_(header),
      reserved_header_(capture_header(header, initial_touch_layout)),
      content_(clock) {}

AccountPanelLayoutOwner::Wrapper& AccountPanelLayoutOwner::wrapper(
    bool touch_layout) noexcept {
  auto& result = touch_layout ? touch_ : desktop_;
  if (!result) result.emplace(Wrapper{reserved_header_, std::nullopt});
  return *result;
}

const std::optional<AccountPanelLayoutOwner::Wrapper>&
AccountPanelLayoutOwner::selected(bool touch_layout) const noexcept {
  return touch_layout ? touch_ : desktop_;
}

void AccountPanelLayoutOwner::update(bool touch_layout,
                                     bool passkey_available) noexcept {
  auto& current = wrapper(touch_layout);
  header_.invalidate_measurement();
  current.metrics.reset();
  content_.update(passkey_available);
}

const AccountPanelMetrics& AccountPanelLayoutOwner::measure(
    const AccountContentLayoutInput& input, bool touch_layout) noexcept {
  auto& current = wrapper(touch_layout);
  if (!current.metrics) {
    auto child = input;
    child.constraints = account_panel_content_constraints(
        input.constraints, current.reserved_header);
    const auto& content = content_.measure_outer(child);
    current.metrics = measure_account_panel(
        input.constraints, current.reserved_header, content.size, touch_layout);
  }
  return *current.metrics;
}

bool AccountPanelLayoutOwner::wrapper_initialized(bool touch_layout) const noexcept {
  return selected(touch_layout).has_value();
}

bool AccountPanelLayoutOwner::wrapper_measured(bool touch_layout) const noexcept {
  const auto& current = selected(touch_layout);
  return current && current->metrics.has_value();
}

}  // namespace florr::client::ui
