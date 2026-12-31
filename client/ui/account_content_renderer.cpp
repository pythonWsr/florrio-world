#include "ui/account_content_renderer.hpp"

#include <cmath>
#include <utility>

namespace florr::client::ui {
namespace {

std::size_t provider_index(AccountProvider provider) noexcept {
  switch (provider) {
    case AccountProvider::passkey: return 0;
    case AccountProvider::discord: return 1;
    case AccountProvider::apple: return 2;
  }
  __builtin_trap();
}

ButtonColor provider_color(AccountProvider provider) noexcept {
  switch (provider) {
    case AccountProvider::passkey: return {255, 231, 99};
    case AccountProvider::discord: return {88, 101, 242};
    case AccountProvider::apple: return {0, 0, 0};
  }
  __builtin_trap();
}

float aligned(float parent, float child, CheckboxAlignment alignment) noexcept {
  switch (alignment) {
    case CheckboxAlignment::start: return 0.0f;
    case CheckboxAlignment::center: return parent * 0.5f - child * 0.5f;
    case CheckboxAlignment::end: return parent - child;
  }
  __builtin_trap();
}

float constrained(float measured, float allocated) noexcept {
  return measured < allocated ? measured : allocated;
}

bool visible(CheckboxClip clip, input::Point origin,
             CheckboxExtent extent) noexcept {
  return !(clip.left > origin.x + extent.width ||
           origin.x > clip.left + clip.width ||
           clip.top > origin.y + extent.height ||
           origin.y > clip.top + clip.height);
}

input::Affine translated(input::Affine matrix, float x, float y) noexcept {
  const auto [a, b, c, d, left, top] = matrix;
  const float zero_x = left * 0.0f, zero_y = top * 0.0f;
  return {zero_x + a + c * 0.0f, zero_y + b + d * 0.0f,
          zero_x + c + a * 0.0f, zero_y + d + b * 0.0f,
          left + (a * x + y * c), top + (b * x + y * d)};
}

input::Affine untranslated(input::Affine matrix, float x, float y) noexcept {
  const auto [a, b, c, d, left, top] = matrix;
  const float zero_x = left * 0.0f, zero_y = top * 0.0f;
  return {zero_x + a + c * 0.0f, zero_y + b + d * 0.0f,
          zero_x + c + a * 0.0f, zero_y + d + b * 0.0f,
          left + (a * -x - y * c), top + (b * -x - d * y)};
}

input::Affine scaled(input::Affine matrix, float scale) noexcept {
  const auto [a, b, c, d, left, top] = matrix;
  const float zero_x = left * 0.0f, zero_y = top * 0.0f;
  return {zero_x + a * scale + c * 0.0f,
          zero_y + b * scale + d * 0.0f,
          zero_x + a * 0.0f + c * scale,
          zero_y + b * 0.0f + d * scale,
          left + a * 0.0f + c * 0.0f,
          top + b * 0.0f + d * 0.0f};
}

ButtonColor modulate_button(void* context, ButtonColor color) noexcept {
  return static_cast<const CheckboxPalette*>(context)->apply(color);
}

void draw_text(render::CanvasCommands& commands, render::TextMeasurer& measurer,
               render::MeasuredText& text, const input::Affine& transform,
               const AccountContentView& view) noexcept {
  render_measured_checkbox_text(
      commands, view.canvas_state, measurer, text,
      {.context = view.surface, .outline_ratio = 0.12f,
       .palette = view.palette, .pending_transform = transform});
}

input::Affine centered_text(render::TextMeasurer& measurer,
                           render::MeasuredText& text, input::Affine transform,
                           float center_x, float center_y) noexcept {
  const auto extent =
      measure_checkbox_text({measurer.width(text), text.font_size(), 0.12f});
  const float top = static_cast<float>(
      static_cast<double>(center_y) +
      static_cast<double>(static_cast<float>(
          static_cast<double>(text.font_size()) * -1.4)) * 0.5);
  return translated(transform, center_x - extent.width * 0.5f, top);
}

}  // namespace

AccountContentRenderer::AccountContentRenderer(
    core::LocalizationCatalog& catalog, render::TextMeasurer& measurer,
    AccountSupportPinReveal& pin_reveal, float constructed_provider_width,
    AccountContentEffects effects)
    : catalog_(catalog), measurer_(measurer), pin_reveal_(pin_reveal),
      effects_(effects), text_(catalog),
      constructed_provider_width_(constructed_provider_width) {}

AccountContentState AccountContentRenderer::state() const noexcept {
  return effects_.state ? effects_.state(effects_.context) : AccountContentState{};
}

void AccountContentRenderer::set_provider_label(AccountProvider provider,
                                                std::string_view label) {
  providers_[provider_index(provider)].label.set_text(label);
}

void AccountContentRenderer::set_constructed_provider_width(float width) noexcept {
  if (width == constructed_provider_width_) return;
  constructed_provider_width_ = width;
  invalidate_measurements();
}

void AccountContentRenderer::set_sign_out_label(std::string_view label) {
  sign_out_label_.set_text(label);
}

void AccountContentRenderer::set_link_info(TextDocument document) {
  link_info_ = std::move(document);
  linked_extents_.resize(link_info_.lines().size());
}

void AccountContentRenderer::invalidate_measurements() noexcept {
  for (auto& provider : providers_) {
    provider.label.invalidate();
    provider.linked_label.invalidate();
  }
  sign_out_label_.invalidate();
  link_info_.invalidate_measurements();
  text_.invalidate_measurements();
}

ButtonControl& AccountContentRenderer::provider_control(
    AccountProvider provider) noexcept {
  return providers_[provider_index(provider)].control;
}

CheckboxTextMetrics AccountContentRenderer::text_metrics(
    render::MeasuredText& text) noexcept {
  return {measurer_.width(text), text.font_size(), 0.12f};
}

AccountContentLayoutInput AccountContentRenderer::layout_input(
    const AccountContentMeasureInput& input) {
  for (std::size_t index = 0; index < linked_extents_.size(); ++index) {
    const auto extent = link_info_.line(index).measure(measurer_);
    linked_extents_[index] = {extent.width, extent.height};
  }
  const auto metrics = [&](AccountTextKind kind) {
    const auto current = state();
    return text_metrics(text_.update(kind, current.profile,
                                     pin_reveal_.revealed()));
  };
  return {
      .constraints = input.constraints,
      .passkey = {constructed_provider_width_, 35.0f},
      .discord = {constructed_provider_width_, 35.0f},
      .apple = {constructed_provider_width_, 35.0f},
      .passkey_layout_progress = input.passkey_layout_progress,
      .passkey_available = input.passkey_available,
      .linked_account_lines = linked_extents_,
      .provider_button_width = input.provider_button_width,
      .text = {metrics(AccountTextKind::display_name),
               metrics(AccountTextKind::account_id_label),
               metrics(AccountTextKind::account_id),
               metrics(AccountTextKind::support_pin),
               metrics(AccountTextKind::support_pin_instructions1),
               metrics(AccountTextKind::support_pin_instructions2)}};
}

void AccountContentRenderer::draw_provider(
    render::CanvasCommands& commands, input::InputRegistry& registry,
    AccountProvider kind, const input::Affine& transform,
    const AccountContentView& view) {
  auto& provider = providers_[provider_index(kind)];
  const auto current = state();
  const auto presentation = account_provider_presentation(
      kind, provider_color(kind), current.profile ? &current.links : nullptr,
      current.passkey_mode);
  auto palette = view.palette;
  provider.control.target.clip = view.input_clip;
  render_button(commands, registry, &provider.control,
                {.context = view.surface, .transform = transform,
                 .width = constructed_provider_width_, .height = 35.0f,
                 .border_width = 3.0f, .radius = 3.0f,
                 .color = presentation.color,
                 .palette = {&palette, modulate_button},
                 .interactive = view.interactive && presentation.interactive});
  if (effects_.draw_icon) {
    auto icon = translated(transform, 20.5f, 17.5f);
    icon = scaled(icon, static_cast<float>(
        static_cast<double>(constrained(35.0f, constructed_provider_width_)) *
        0.6));
    effects_.draw_icon(effects_.context, commands, view.surface, kind, icon);
  }
  auto& label = presentation.linked_label
      ? provider.linked_label : provider.label;
  if (presentation.linked_label)
    label.set_text(catalog_.translate("UI/Login/Linked").text);
  draw_text(commands, measurer_, label,
            centered_text(measurer_, label, transform,
                          (constructed_provider_width_ + 35.0f) * 0.5f,
                          17.5f), view);
  if (view.interactive &&
      account_provider_released(presentation, provider.control,
                                registry.generation()) &&
      effects_.provider_released)
    effects_.provider_released(effects_.context, kind);
}

void AccountContentRenderer::draw_sign_out(
    render::CanvasCommands& commands, input::InputRegistry& registry,
    const AccountContentCell& cell, const input::Affine& transform,
    input::Point origin, const AccountContentView& view) {
  const float width = view.provider_button_width < 0.0f
      ? cell.constraints.minimum.width : view.provider_button_width;
  if (!visible(view.clip, origin,
               {constrained(width > 0.0f ? width : 0.0f,
                            cell.constraints.minimum.width),
                constrained(30.0f, cell.constraints.minimum.height)}))
    return;
  if (view.interactive &&
      sign_out_.target.pointer.generation == registry.generation() &&
      (sign_out_.target.pointer.primary_released ||
       sign_out_.released_touch_count() != 0) &&
      effects_.sign_out_released)
    effects_.sign_out_released(effects_.context);
  sign_out_.target.clip = view.input_clip;
  sign_out_.target.cursor = input::CursorStyle::pointer;
  sign_out_.interaction_registered = view.interactive;
  if (view.interactive)
    registry.register_target(
        sign_out_.target, input::rectangle(transform, 0.0f, 0.0f, width, 30.0f));
  auto palette = view.palette;
  render_button(commands,
                {.context = view.surface, .transform = transform,
                 .width = width, .height = 30.0f,
                 .border_width = 4.0f, .radius = 4.0f,
                 .color = {218, 114, 114},
                 .palette = {&palette, modulate_button}},
                &sign_out_, registry.generation());
  draw_text(commands, measurer_, sign_out_label_,
            centered_text(measurer_, sign_out_label_, transform,
                          width * 0.5f, 15.0f), view);
}

void AccountContentRenderer::render(
    render::CanvasCommands& commands, input::InputRegistry& registry,
    const AccountOuterMetrics& outer, const AccountContentMetrics& content,
    const AccountContentView& view) {
  const float vertical = aligned(outer.size.minimum.height,
                                 outer.padded.minimum.height,
                                 view.vertical_alignment);
  const input::Point outer_origin{view.clip_origin.x + 0.0f,
                                  view.clip_origin.y + vertical};
  if (!visible(view.clip, outer_origin,
               {constrained(outer.padded.minimum.width,
                            outer.constraints.minimum.width),
                constrained(outer.padded.minimum.height,
                            outer.constraints.minimum.height)}))
    return;
  auto transform = translated(view.transform, 0.0f, vertical);
  transform = translated(transform, 20.0f, 20.0f);
  const input::Point inset{outer_origin.x + 20.0f, outer_origin.y + 20.0f};
  float top = 0.0f;
  for (const auto& cell : content.cells) {
    const float left = aligned(content.size.minimum.width,
                                cell.size.preferred.width,
                                view.horizontal_alignment);
    const input::Point origin{inset.x + left, inset.y + top};
    if (visible(view.clip, origin,
                {constrained(cell.size.preferred.width,
                             cell.constraints.minimum.width),
                 constrained(cell.size.preferred.height,
                             cell.constraints.minimum.height)})) {
      transform = translated(transform, left, top);
      switch (cell.kind) {
        case AccountContentCellKind::passkey:
        case AccountContentCellKind::discord:
        case AccountContentCellKind::apple: {
          if (cell.kind == AccountContentCellKind::passkey &&
              !(static_cast<double>(view.passkey_visual_progress) > 0.0001))
            break;
          auto provider_transform = transform;
          if (cell.kind == AccountContentCellKind::passkey &&
              static_cast<double>(view.passkey_visual_progress) <= 0.9999) {
            const float x = (constructed_provider_width_ + 10.0f) * 0.5f;
            provider_transform = translated(provider_transform, x, 22.5f);
            provider_transform =
                scaled(provider_transform, view.passkey_visual_progress);
            provider_transform = translated(provider_transform, -x, -22.5f);
          }
          provider_transform = translated(provider_transform, 5.0f, 5.0f);
          const auto provider = cell.kind == AccountContentCellKind::passkey
              ? AccountProvider::passkey
              : cell.kind == AccountContentCellKind::discord
                  ? AccountProvider::discord : AccountProvider::apple;
          draw_provider(commands, registry, provider, provider_transform, view);
          break;
        }
        case AccountContentCellKind::linked_accounts:
          render_text_document(
              commands, measurer_, link_info_,
              {.context = view.surface, .transform = transform,
               .palette = view.palette, .canvas_state = view.canvas_state});
          break;
        case AccountContentCellKind::sign_out:
          draw_sign_out(commands, registry, cell, transform, origin, view);
          break;
        case AccountContentCellKind::provider_gap:
        case AccountContentCellKind::sign_out_gap:
        case AccountContentCellKind::profile_gap:
          break;
        default: {
          const auto kind = static_cast<AccountTextKind>(
              static_cast<unsigned>(cell.kind) -
              static_cast<unsigned>(AccountContentCellKind::display_name));
          const auto current = state();
          auto& text = text_.update(kind, current.profile, pin_reveal_.revealed());
          draw_text(commands, measurer_, text, transform, view);
          if (kind == AccountTextKind::support_pin) {
            const auto refreshed = state();
            auto& pin_text =
                text_.update(kind, refreshed.profile, pin_reveal_.revealed());
            const auto size = measure_checkbox_text(text_metrics(pin_text));
            const bool profile_present = state().profile != nullptr;
            pin_.target.clip = view.input_clip;
            pin_.interaction_registered = view.interactive && profile_present;
            if (view.interactive) {
              registry.register_target(
                  pin_.target, input::rectangle(transform, 0.0f, 0.0f,
                                                size.width, size.height));
              pin_reveal_.after_cell_registered(profile_present, pin_,
                                                registry.generation());
            }
          }
          break;
        }
      }
      transform = untranslated(transform, left, top);
    }
    top += cell.size.preferred.height;
  }
}

void AccountContentRenderer::release(input::InputRegistry& registry) noexcept {
  for (auto* control : {&providers_[0].control, &providers_[1].control,
                        &providers_[2].control, &sign_out_, &pin_}) {
    registry.forget_target(control->target);
    control->interaction_registered = false;
  }
}

}  // namespace florr::client::ui
