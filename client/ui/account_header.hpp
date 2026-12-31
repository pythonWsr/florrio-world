#pragma once

#include "render/close_icon.hpp"
#include "render/text_measurement.hpp"
#include "ui/account_panel.hpp"
#include "ui/button.hpp"

namespace florr::client::ui {

struct AccountHeaderView {
  std::uint32_t surface{};
  input::Affine transform{1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f};
  CheckboxConstraints constraints{};
  bool touch_layout{};
  bool interactive{};
};

// The page owns its close target and invalidates this measurement per update.
class AccountHeader {
 public:
  AccountHeader(render::TextMeasurer& measurer, ButtonControl& close,
                std::string_view title);
  AccountHeader(const AccountHeader&) = delete;
  AccountHeader& operator=(const AccountHeader&) = delete;
  AccountHeader(AccountHeader&&) = delete;
  AccountHeader& operator=(AccountHeader&&) = delete;

  const AccountHeaderMetrics& measure(CheckboxConstraints constraints,
                                      bool touch_layout) noexcept;
  void set_title(std::string_view title) {
    if (title_.text() == title) return;
    title_.set_text(title);
    metrics_.reset();
  }
  void invalidate_measurement() noexcept { metrics_.reset(); }
  void render(render::CanvasCommands& commands, input::InputRegistry& registry,
              const AccountHeaderView& view, std::uint32_t& current_page);
  void release(render::CanvasCommands& commands,
               input::InputRegistry& registry) noexcept;

 private:
  CheckboxTextMetrics text_metrics() noexcept;

  render::TextMeasurer& measurer_;
  ButtonControl& close_;
  render::MeasuredText title_;
  std::optional<AccountHeaderMetrics> metrics_;
  render::CloseIcon close_icon_;
};

}  // namespace florr::client::ui
