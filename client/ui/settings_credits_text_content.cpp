#include "ui/settings_credits_text_content.hpp"

#include <utility>

namespace florr::client::ui {
namespace {

std::size_t text_index(SettingsCreditsText kind) noexcept {
  const auto index = static_cast<std::size_t>(kind);
  if (index >= 6) __builtin_trap();
  return index;
}

input::Affine translated(input::Affine matrix, float x, float y) noexcept {
  const auto [a, b, c, d, left, top] = matrix;
  const float zero_x = left * 0.0f, zero_y = top * 0.0f;
  return {zero_x + a + c * 0.0f, zero_y + b + d * 0.0f,
          zero_x + c + a * 0.0f, zero_y + d + b * 0.0f,
          left + a * x + y * c, top + b * x + y * d};
}

bool visible(CheckboxClip clip, input::Point origin,
             CheckboxExtent extent) noexcept {
  return !(clip.left > origin.x + extent.width ||
           clip.left + clip.width < origin.x ||
           clip.top > origin.y + extent.height ||
           clip.top + clip.height < origin.y);
}

CheckboxExtent clipped_extent(const SettingsCreditsCell& cell) noexcept {
  return {cell.size.minimum.width < cell.constraints.minimum.width
              ? cell.size.minimum.width
              : cell.constraints.minimum.width,
          cell.size.minimum.height < cell.constraints.minimum.height
              ? cell.size.minimum.height
              : cell.constraints.minimum.height};
}

}  // namespace

SettingsCreditsTextContent::SettingsCreditsTextContent() {
  for (std::size_t index = 0; index < wrapped_.size(); ++index)
    wrapped_[index].set_font_size(
        settings_credits_text(static_cast<SettingsCreditsText>(index)).font_size);
  const auto names = settings_credits_special_thanks();
  for (std::size_t index = 0; index < names.size(); ++index)
    special_thanks_[index] = render::MeasuredText(names[index], 16.0f);
}

void SettingsCreditsTextContent::set_text(SettingsCreditsText kind,
                                         std::string_view text) {
  wrapped_[text_index(kind)].set_text(text);
}

bool SettingsCreditsTextContent::set_translators(std::string_view source) {
  auto parsed = make_settings_translation_credits(
      source, {.horizontal = TextHorizontalAlignment::center});
  if (!parsed) return false;
  translators_ = std::move(*parsed);
  translators_present_ =
      source.find_first_not_of("\t\n\f\r ") != std::string_view::npos;
  return true;
}

void SettingsCreditsTextContent::invalidate_measurements() noexcept {
  for (auto& text : wrapped_) text.invalidate_measurements();
  for (auto& text : special_thanks_) text.invalidate();
  translators_.invalidate_measurements();
}

SettingsCreditsContentMetrics SettingsCreditsTextContent::measure(
    CheckboxConstraints constraints, const render::TextMeasurementHost& host,
    render::TextMeasurer& measurer) {
  struct Measurement {
    SettingsCreditsTextContent& owner;
    const render::TextMeasurementHost& host;
    render::TextMeasurer& measurer;
  } context{*this, host, measurer};
  return measure_settings_credits_content(
      constraints,
      {.context = &context,
       .wrapped_text =
           [](void* opaque, const SettingsCreditsTextDescriptor& descriptor,
              float width) noexcept {
             auto& context = *static_cast<Measurement*>(opaque);
             auto& text = context.owner.wrapped_[text_index(descriptor.kind)];
             text.layout(width, context.host);
             const auto extent = text.measure(context.measurer);
             return CheckboxExtent{extent.width, extent.height};
           },
       .special_thanks_name =
           [](void* opaque, std::string_view name) noexcept {
             auto& context = *static_cast<Measurement*>(opaque);
             const auto names = settings_credits_special_thanks();
             for (std::size_t index = 0; index < names.size(); ++index)
               if (name == names[index])
                 return CheckboxTextMetrics{
                     context.measurer.width(context.owner.special_thanks_[index]),
                     16.0f, 0.12f};
             __builtin_trap();
           },
       .translator_names =
           [](void* opaque) noexcept {
             auto& context = *static_cast<Measurement*>(opaque);
             const auto extent =
                 context.owner.translators_.measure(context.measurer);
             return CheckboxExtent{extent.width, extent.height};
           },
       .translators_present = translators_present_});
}

void SettingsCreditsTextContent::render_text(
    render::CanvasCommands& commands, render::TextMeasurer& measurer,
    const render::TextMeasurementHost& host,
    const SettingsCreditsContentMetrics& metrics,
    const SettingsCreditsTextContentView& view,
    SettingsCreditsLinksRenderer links) {
  const auto render_stack = [&](auto&& self,
                                const SettingsCreditsStackMetrics& stack,
                                input::Affine& transform,
                                input::Point origin) -> void {
    for (const auto& cell : stack.content()) {
      const input::Point placed{cell.origin.x + origin.x,
                                 origin.y + cell.origin.y};
      const auto allocated = clipped_extent(cell);
      if (!visible(view.clip, placed, allocated)) continue;
      transform = translated(transform, cell.origin.x, cell.origin.y);
      const auto placed_transform = transform;
      switch (cell.kind) {
        case SettingsCreditsCellKind::wrapped_text:
          render_wrapped_text(
              commands, measurer, wrapped_[cell.index],
              cell.constraints.minimum.width, host,
              {.context = view.context,
               .transform = transform,
               .clip = view.clip,
               .clip_origin = placed,
               .allocated = {allocated.width, allocated.height},
               .palette = view.palette,
               .canvas_state = view.canvas_state});
          break;
        case SettingsCreditsCellKind::name:
          render_measured_checkbox_text(
              commands, view.canvas_state, measurer, special_thanks_[cell.index],
              {.context = view.context,
               .outline_ratio = 0.12f,
               .palette = view.palette,
               .pending_transform = transform});
          break;
        case SettingsCreditsCellKind::special_thanks:
          self(self, metrics.special_thanks, transform, placed);
          transform = placed_transform;
          break;
        case SettingsCreditsCellKind::translators:
          self(self, metrics.translators, transform, placed);
          transform = placed_transform;
          break;
        case SettingsCreditsCellKind::translator_names:
          render_text_document(commands, measurer, translators_,
                                {.context = view.context,
                                 .transform = transform,
                                 .palette = view.palette,
                                 .canvas_state = view.canvas_state,
                                 .measurement_surface = view.measurement_surface});
          break;
        case SettingsCreditsCellKind::links:
          if (links.render)
            links.render(links.context, commands, measurer, metrics.links,
                         {.context = view.context,
                          .transform = transform,
                          .clip = view.clip,
                          .clip_origin = placed,
                          .allocated = allocated,
                          .input_clip = view.input_clip,
                          .palette = view.palette,
                          .canvas_state = view.canvas_state});
          break;
        default: break;
      }
      transform = translated(transform, -cell.origin.x, -cell.origin.y);
    }
  };
  auto transform = view.transform;
  render_stack(render_stack, metrics.content, transform, view.clip_origin);
}

}  // namespace florr::client::ui
