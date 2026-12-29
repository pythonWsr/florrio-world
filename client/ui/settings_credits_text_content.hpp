#pragma once

#include "ui/settings_credits.hpp"
#include "ui/settings_credits_links.hpp"
#include "ui/settings_translation_credits.hpp"
#include "ui/wrapped_text.hpp"

#include <array>
#include <string_view>

namespace florr::client::ui {

struct SettingsCreditsLinksRenderer {
  void* context{};
  void (*render)(void*, render::CanvasCommands&, render::TextMeasurer&,
                 const SettingsCreditsLinksMetrics&,
                 const SettingsCreditsLinksView&){};
};

struct SettingsCreditsTextContentView {
  std::uint32_t context{};
  // Use the scroll owner's absolute transform and content-local clip.
  input::Affine transform{1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f};
  CheckboxClip clip{};
  // The caller's placement in the same content-local clipping space.
  input::Point clip_origin{};
  std::optional<input::ScreenClip> input_clip{};
  CheckboxPalette palette{};
  CheckboxCanvasState canvas_state{};
  TextDocumentMeasurementSurface* measurement_surface{};
};

class SettingsCreditsTextContent {
 public:
  SettingsCreditsTextContent();

  void set_text(SettingsCreditsText kind, std::string_view text);
  // Unsupported markup leaves the previous document and visibility unchanged.
  bool set_translators(std::string_view source);
  bool translators_present() const noexcept { return translators_present_; }
  void invalidate_measurements() noexcept;
  SettingsCreditsContentMetrics measure(
      CheckboxConstraints constraints, const render::TextMeasurementHost& host,
      render::TextMeasurer& measurer);

  // A separate stable owner may paint the legal links at their tree position.
  void render_text(render::CanvasCommands& commands,
                   render::TextMeasurer& measurer,
                   const render::TextMeasurementHost& host,
                   const SettingsCreditsContentMetrics& metrics,
                   const SettingsCreditsTextContentView& view,
                   SettingsCreditsLinksRenderer links = {});

 private:
  std::array<WrappedText, 6> wrapped_;
  std::array<render::MeasuredText, 12> special_thanks_;
  TextDocument translators_;
  bool translators_present_{};
};

}  // namespace florr::client::ui
