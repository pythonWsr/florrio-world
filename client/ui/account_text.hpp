#pragma once

#include "core/localization.hpp"
#include "net/home_profile.hpp"
#include "render/text_measurement.hpp"

#include <array>
#include <cstddef>

namespace florr::client::ui {

enum class AccountTextKind {
  display_name,
  account_id_label,
  account_id,
  support_pin,
  support_pin_instructions1,
  support_pin_instructions2,
};

// Each provider is refreshed only when its measurement/drawing branch runs.
// Profile absence does not itself change the separately owned PIN reveal state.
class AccountText {
 public:
  explicit AccountText(core::LocalizationCatalog& catalog);

  render::MeasuredText& update(AccountTextKind kind,
                               const net::HomeProfileHeader* profile,
                               bool support_pin_revealed);
  const render::MeasuredText& text(AccountTextKind kind) const noexcept;
  void invalidate_measurements() noexcept;

 private:
  core::LocalizationCatalog& catalog_;
  std::array<render::MeasuredText, 6> texts_;
};

}  // namespace florr::client::ui
