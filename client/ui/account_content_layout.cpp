#include "ui/account_content_layout.hpp"

#include <cmath>
#include <utility>

namespace florr::client::ui {
namespace {

float nonnegative(float value) noexcept {
  if (std::isnan(value)) return value;
  return value > 0.0f ? value : 0.0f;
}

CheckboxSizeRange fixed(CheckboxExtent extent) noexcept {
  return {extent, extent, extent};
}

CheckboxExtent combine(CheckboxExtent stack, CheckboxExtent next) noexcept {
  return {stack.width < next.width ? next.width : stack.width,
          stack.height + next.height};
}

}  // namespace

AccountContentMetrics measure_account_content(
    const AccountContentLayoutInput& input) noexcept {
  AccountContentMetrics result;
  auto remaining = input.constraints;
  std::size_t index = 0;
  const auto append = [&](AccountContentCellKind kind, CheckboxSizeRange size) {
    result.cells[index++] = {kind, remaining, size};
    result.size.minimum = combine(result.size.minimum, size.minimum);
    result.size.preferred = combine(result.size.preferred, size.preferred);
    result.size.maximum = combine(result.size.maximum, size.maximum);
    remaining.minimum.height =
        nonnegative(remaining.minimum.height - size.minimum.height);
    remaining.maximum.height =
        nonnegative(remaining.maximum.height - size.maximum.height);
  };

  CheckboxSizeRange passkey;
  if (!(static_cast<double>(input.passkey_layout_progress) < 0.0001)) {
    const CheckboxExtent padded{
        input.passkey.width + 10.0f, input.passkey.height + 10.0f};
    passkey.minimum = {input.passkey_layout_progress * padded.width,
                       input.passkey_layout_progress * padded.height};
    passkey.preferred = passkey.minimum;
    if (input.passkey_available) passkey.maximum = padded;
  }
  append(AccountContentCellKind::passkey, passkey);
  append(AccountContentCellKind::discord,
         fixed({input.discord.width + 10.0f, input.discord.height + 10.0f}));
  append(AccountContentCellKind::apple,
         fixed({input.apple.width + 10.0f, input.apple.height + 10.0f}));
  append(AccountContentCellKind::provider_gap, fixed({0.0f, 20.0f}));

  CheckboxExtent linked;
  for (const auto line : input.linked_account_lines) {
    if (line.width > linked.width) linked.width = line.width;
    linked.height = linked.height + line.height;
  }
  append(AccountContentCellKind::linked_accounts, fixed(linked));
  append(AccountContentCellKind::sign_out_gap, fixed({0.0f, 20.0f}));
  const float minimum_button = input.provider_button_width < 0.0f
      ? remaining.minimum.width : input.provider_button_width;
  const float maximum_button = input.provider_button_width < 0.0f
      ? remaining.maximum.width : input.provider_button_width;
  const CheckboxExtent button_minimum{
      minimum_button > 0.0f ? minimum_button : 0.0f, 40.0f};
  const CheckboxExtent button_maximum{
      maximum_button > 0.0f ? maximum_button : 0.0f, 40.0f};
  append(AccountContentCellKind::sign_out,
         {button_minimum, button_minimum, button_maximum});
  append(AccountContentCellKind::profile_gap, fixed({0.0f, 10.0f}));

  for (const auto& [kind, text] : std::array{
      std::pair{AccountContentCellKind::display_name, input.text.display_name},
      std::pair{AccountContentCellKind::account_id_label, input.text.account_id_label},
      std::pair{AccountContentCellKind::account_id, input.text.account_id},
      std::pair{AccountContentCellKind::support_pin, input.text.support_pin},
      std::pair{AccountContentCellKind::support_pin_instructions1,
                input.text.support_pin_instructions1},
      std::pair{AccountContentCellKind::support_pin_instructions2,
                input.text.support_pin_instructions2}}) {
    append(kind, fixed(measure_checkbox_text(text)));
  }
  return result;
}

AccountContentLayoutOwner::AccountContentLayoutOwner(
    core::ScalarClock clock) noexcept
    : clock_(clock), last_updated_at_(clock.now()) {}

void AccountContentLayoutOwner::update(bool passkey_available) noexcept {
  outer_.reset();
  content_.reset();
  passkey_available_ = passkey_available;
  const double previous = last_updated_at_;
  last_updated_at_ = clock_.now();
  passkey_.update(passkey_available, last_updated_at_ - previous);
}

const AccountContentMetrics& AccountContentLayoutOwner::measure_content(
    const AccountContentLayoutInput& input) noexcept {
  if (!content_) {
    auto current = input;
    current.passkey_layout_progress = passkey_.layout;
    current.passkey_available = passkey_available_;
    content_ = measure_account_content(current);
  }
  return *content_;
}

const AccountOuterMetrics& AccountContentLayoutOwner::measure_outer(
    const AccountContentLayoutInput& input) noexcept {
  if (outer_) return *outer_;
  AccountOuterMetrics result;
  result.constraints = input.constraints;
  auto child = input;
  child.constraints = {
      {nonnegative(input.constraints.minimum.width + -40.0f),
       nonnegative(input.constraints.minimum.height + -40.0f)},
      {nonnegative(input.constraints.maximum.width + -40.0f),
       nonnegative(input.constraints.maximum.height + -40.0f)}};
  result.content_constraints = child.constraints;
  const auto& content = measure_content(child).size;
  const auto pad = [](CheckboxExtent extent) noexcept {
    return CheckboxExtent{extent.width + 40.0f, extent.height + 40.0f};
  };
  result.padded = {pad(content.minimum), pad(content.preferred),
                   pad(content.maximum)};
  const auto adapt = [](CheckboxExtent extent) noexcept {
    return CheckboxExtent{extent.width + 0.0f,
                          extent.height > 0.0f ? extent.height : 0.0f};
  };
  result.size = {adapt(result.padded.minimum), adapt(result.padded.preferred),
                adapt(result.padded.maximum)};
  outer_ = result;
  return *outer_;
}

}  // namespace florr::client::ui
