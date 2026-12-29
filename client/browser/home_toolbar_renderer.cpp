#include "browser/home_toolbar_renderer.hpp"

#include "ui/home_icon_paths.hpp"
#include "ui/login_icon_paths.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <numbers>
#include <utility>

namespace florr::client::browser {
namespace {

using Verb = render::VectorIconPathVerb;
using PathCommand = render::VectorIconPathCommand;

constexpr std::array<PathCommand, 23> kGalleryStripes{{
    {Verb::move, {-0x1.400000p+4f, 0x1.dd0720p+3f}},
    {Verb::quadratic, {-0x1.8c5b2ap+4f, 0x1.81f7c8p+3f, -0x1.b62d94p+4f, 0x1.054768p+3f}},
    {Verb::quadratic, {-0x1.e00000p+4f, 0x1.112e0cp+2f, -0x1.e00000p+4f, 0.0f}},
    {Verb::quadratic, {-0x1.e00000p+4f, -0x1.112e0cp+2f, -0x1.b62d96p+4f, -0x1.054768p+3f}},
    {Verb::quadratic, {-0x1.8c5b2ap+4f, -0x1.81f7c8p+3f, -0x1.400000p+4f, -0x1.dd0720p+3f}},
    {Verb::line, {-0x1.400000p+4f, 0x1.dd0720p+3f}},
    {Verb::close, {}},
    {Verb::move, {0x1.400000p+4f, 0x1.dd0720p+3f}},
    {Verb::quadratic, {0x1.1d0428p+4f, 0x1.035fcap+4f, 0x1.e94482p+3f, 0x1.13524cp+4f}},
    {Verb::quadratic, {0x1.9880b0p+3f, 0x1.2344ccp+4f, 0x1.400000p+3f, 0x1.2db2eap+4f}},
    {Verb::line, {0x1.400000p+3f, -0x1.2db2eap+4f}},
    {Verb::quadratic, {0x1.9880b0p+3f, -0x1.2344ccp+4f, 0x1.e94480p+3f, -0x1.13524cp+4f}},
    {Verb::quadratic, {0x1.1d0428p+4f, -0x1.035fcap+4f, 0x1.400000p+4f, -0x1.dd0720p+3f}},
    {Verb::line, {0x1.400000p+4f, 0x1.dd0720p+3f}},
    {Verb::close, {}},
    {Verb::move, {-0x1.400000p+3f, -0x1.2db2eap+4f}},
    {Verb::quadratic, {-0x1.e5d614p+2f, -0x1.36c878p+4f, -0x1.44ad00p+2f, -0x1.3b643cp+4f}},
    {Verb::quadratic, {-0x1.4707dap+1f, -0x1.400000p+4f, 0.0f, -0x1.400000p+4f}},
    {Verb::line, {0.0f, 0x1.400000p+4f}},
    {Verb::quadratic, {-0x1.4707dap+1f, 0x1.400000p+4f, -0x1.44ad00p+2f, 0x1.3b643cp+4f}},
    {Verb::quadratic, {-0x1.e5d614p+2f, 0x1.36c878p+4f, -0x1.400000p+3f, 0x1.2db2eap+4f}},
    {Verb::line, {-0x1.400000p+3f, -0x1.2db2eap+4f}},
    {Verb::close, {}},
}};

input::Affine scaled(const input::Affine& matrix, float scale) noexcept {
  const auto [a, b, c, d, x, y] = matrix;
  const float zero_x = x * 0.0f;
  const float zero_y = y * 0.0f;
  return {zero_x + a * scale + c * 0.0f, zero_y + b * scale + d * 0.0f,
          zero_x + a * 0.0f + c * scale, zero_y + b * 0.0f + d * scale,
          x + a * 0.0f + c * 0.0f,       y + b * 0.0f + d * 0.0f};
}

input::Affine translated(const input::Affine& matrix, float x, float y) noexcept {
  const auto [a, b, c, d, left, top] = matrix;
  const float zero_x = left * 0.0f;
  const float zero_y = top * 0.0f;
  return {zero_x + a + c * 0.0f, zero_y + b + d * 0.0f, zero_x + a * 0.0f + c,
          zero_y + b * 0.0f + d, left + a * x + c * y,  top + b * x + d * y};
}

input::Affine rotated(const input::Affine& matrix, float angle) noexcept {
  const auto [a, b, c, d, x, y] = matrix;
  const float cosine = static_cast<float>(std::cos(static_cast<double>(angle)));
  const float sine = static_cast<float>(std::sin(static_cast<double>(angle)));
  const float zero_x = x * 0.0f;
  const float zero_y = y * 0.0f;
  return {zero_x + a * cosine + c * sine,
          zero_y + b * cosine + d * sine,
          zero_x - a * sine + c * cosine,
          zero_y - b * sine + d * cosine,
          x,
          y};
}

input::Affine centered_vector(const input::Affine& matrix, float scale) noexcept {
  return translated(scaled(scaled(matrix, scale), 1.0f / 512.0f), -256.0f, -256.0f);
}

input::Affine composition_transform(const input::Affine& matrix) noexcept {
  const auto [a, b, c, d, x, y] = matrix;
  const float translated_x = x + (a * 0.0f + c * 0.0f);
  const float translated_y = y + (b * 0.0f + d * 0.0f);
  const float scaled_a = x * 0.0f + (a + c * 0.0f);
  const float scaled_b = y * 0.0f + (b + d * 0.0f);
  const float scaled_c = x * 0.0f + (a * 0.0f + c);
  const float scaled_d = y * 0.0f + (b * 0.0f + d);
  const float zero_x = translated_x * 0.0f;
  const float zero_y = translated_y * 0.0f;
  return {zero_x + (scaled_a + scaled_c * 0.0f),
          zero_y + (scaled_b + scaled_d * 0.0f),
          zero_x + (scaled_a * -0.0f + scaled_c),
          zero_y + (scaled_b * -0.0f + scaled_d),
          translated_x + (scaled_a * 0.0f + scaled_c * 0.0f),
          translated_y + (scaled_b * 0.0f + scaled_d * 0.0f)};
}

input::Affine gallery_raster_transform(float density) noexcept {
  const input::Affine identity{1, 0, 0, 1, 0, 0};
  const auto matrix = translated(translated(scaled(identity, density), 50.0f, 50.0f), 0.0f, 0.0f);
  const auto [a, b, c, d, x, y] = matrix;
  const float zero_x = x * 0.0f;
  const float zero_y = y * 0.0f;
  constexpr float diagonal = 0x1.6a09e6p-1f;
  const input::Affine rotated{zero_x + a * diagonal + c * -diagonal,
                              zero_y + b * diagonal + d * -diagonal,
                              zero_x + a * diagonal + c * diagonal,
                              zero_y + b * diagonal + d * diagonal,
                              x,
                              y};
  return translated(rotated, -4.0f, 0.0f);
}

std::uint32_t gallery_dimension(float density) noexcept {
  const float rounded = std::ceil(100.0f * density);
  const auto dimension = std::abs(rounded) < 0x1p31f ? static_cast<std::int32_t>(rounded)
                                                     : std::numeric_limits<std::int32_t>::min();
  return static_cast<std::uint32_t>(std::max(dimension, 1));
}

std::uint32_t create_surface(render::CanvasCommands& commands, std::uint32_t width,
                             std::uint32_t height, bool discardable) noexcept {
  const auto surface = commands.create_surface(discardable, 1, width, height);
  commands.set_direction(surface, true);
  commands.set_global_alpha(surface, 1.0f);
  commands.set_line_width(surface, 1.0f);
  commands.set_miter_limit(surface, 10.0f);
  commands.set_font_size(surface, 10.0f);
  commands.set_image_smoothing(surface, true);
  return surface;
}

input::Point root_local(const input::Affine& matrix, input::Point point) noexcept {
  const auto [a, b, c, d, x, y] = matrix;
  const float reciprocal =
      1.0f / (x * (b * 0.0f + d * -0.0f) + a * (d + y * -0.0f) - c * (b + y * -0.0f));
  const float negative_b = (b + y * -0.0f) * reciprocal;
  const float inverse_a = (a + x * -0.0f) * reciprocal;
  const float subtract_x = point.y * reciprocal * (c + x * -0.0f);
  const float positive_x = (d + y * -0.0f) * reciprocal * point.x;
  const float translated_x = (c * y - d * x) * reciprocal;
  return {translated_x + (positive_x - subtract_x),
          point.y * inverse_a - negative_b * point.x - (a * y - b * x) * reciprocal};
}

float bounded_alpha(double value) noexcept {
  return static_cast<float>(value < 0.0 ? 0.0 : std::min(value, 1.0));
}

}  // namespace

HomeToolbarRenderer::HomeToolbarRenderer(render::TextMeasurer& measurer,
                                         const core::LocalizationCatalog& catalog) noexcept
    : measurer_(measurer), catalog_(catalog),
      vectors_{render::VectorIconRenderer{ui::home_icon_path(ui::HomeIconResource::craft)},
               render::VectorIconRenderer{ui::home_icon_path(ui::HomeIconResource::talent)},
               render::VectorIconRenderer{ui::home_icon_path(ui::HomeIconResource::inventory)},
               render::VectorIconRenderer{ui::home_icon_path(ui::HomeIconResource::account)},
               render::VectorIconRenderer{ui::home_icon_path(ui::HomeIconResource::achievements)},
               render::VectorIconRenderer{ui::home_icon_path(ui::HomeIconResource::guild)},
               render::VectorIconRenderer{ui::home_icon_path(ui::HomeIconResource::changelog)}} {}

void HomeToolbarRenderer::draw_direct(render::CanvasCommands& commands, DirectPath& path,
                                      render::VectorIconPathData geometry,
                                      const HomeToolbarIconInput& input,
                                      const input::Affine& transform) noexcept {
  const auto surface = input.button.context;
  const auto color = ui::toolbar_icon_white_color(color_);
  commands.set_fill_color(surface, color[0], color[1], color[2]);
  if (!path.emitted) {
    path.id = commands.create_path();
    render::append_vector_icon_path(commands, path.id, geometry.commands);
    path.emitted = true;
  }
  commands.set_transform(surface, transform);
  commands.fill_path(surface, path.id, geometry.fill_rule);
}

void HomeToolbarRenderer::rasterize_gallery(render::CanvasCommands& commands,
                                            const render::VectorIconCacheEntry& entry) noexcept {
  const auto surface = entry.surface;
  commands.clear_canvas(surface);
  commands.save(surface);
  commands.set_line_width(surface, 5.0f);
  commands.set_line_join(surface, render::LineJoin::round);
  commands.set_line_cap(surface, render::LineCap::round);
  const auto color = ui::toolbar_icon_white_color({.grayscale = entry.grayscale});
  commands.set_stroke_color(surface, color[0], color[1], color[2]);
  commands.set_fill_color(surface, color[0], color[1], color[2]);
  commands.begin_path(surface);
  commands.set_transform(surface, gallery_raster_transform(entry.raster.density));
  commands.move_to(surface, -37.0f, 0.0f);
  commands.line_to(surface, -25.0f, -9.0f);
  commands.line_to(surface, -25.0f, 9.0f);
  commands.close_path(surface);
  commands.fill(surface);
  commands.stroke(surface);
  if (!gallery_stripes_.emitted) {
    gallery_stripes_.id = commands.create_path();
    render::append_vector_icon_path(commands, gallery_stripes_.id, kGalleryStripes);
    gallery_stripes_.emitted = true;
  }
  commands.fill_path(surface, gallery_stripes_.id, render::FillRule::even_odd);
  commands.begin_path(surface);
  commands.ellipse(surface, 0.0f, 0.0f, 30.0f, 20.0f, 0.0f);
  commands.stroke(surface);
  commands.set_line_width(surface, 3.0f);
  commands.begin_path(surface);
  commands.move_to(surface, 25.0f, -5.0f);
  commands.quadratic_to(surface, {35.0f, -5.0f, 40.0f, -15.0f});
  commands.stroke(surface);
  commands.begin_path(surface);
  commands.arc(surface, 40.0f, -15.0f, 5.0f, 0.0f, 0x1.921fb6p+2f, false);
  commands.fill(surface);
  commands.begin_path(surface);
  commands.move_to(surface, 25.0f, 5.0f);
  commands.quadratic_to(surface, {35.0f, 5.0f, 40.0f, 15.0f});
  commands.stroke(surface);
  commands.begin_path(surface);
  commands.arc(surface, 40.0f, 15.0f, 5.0f, 0.0f, 0x1.921fb6p+2f, false);
  commands.fill(surface);
  commands.begin_path(surface);
  commands.restore(surface);
}

void HomeToolbarRenderer::draw_gallery(render::CanvasCommands& commands,
                                       const HomeToolbarIconInput& input) noexcept {
  const auto local =
      scaled(input.button.transform,
             static_cast<float>(static_cast<double>(input.button.width) * 0.5 / 55.0));
  constexpr input::Affine identity{1, 0, 0, 1, 0, 0};
  const float density = render::vector_icon_density(local, identity, false);
  if (100.0f * density < 0.5f) {
    return;
  }
  std::erase_if(gallery_cache_, [](const auto& entry) { return !entry.valid; });
  auto chosen = render::select_vector_icon_cache_entry(gallery_cache_, density, color_.grayscale);
  if (!chosen) {
    const float raster_density = static_cast<float>(static_cast<double>(density) * 1.1);
    const auto dimension = gallery_dimension(raster_density);
    const float extent = 100.0f * raster_density;
    gallery_cache_.push_back({create_surface(commands, dimension, dimension, true),
                              {raster_density, dimension, dimension, extent, extent},
                              color_.grayscale,
                              true});
    chosen = gallery_cache_.size() - 1;
    rasterize_gallery(commands, gallery_cache_[*chosen]);
  }
  const auto& entry = gallery_cache_[*chosen];
  auto source = entry.surface;
  const auto tint = render::vector_icon_tint(color_.tint, color_.tint_strength);
  if (tint) {
    source = create_surface(commands, entry.raster.width, entry.raster.height, false);
    commands.clear_canvas(source);
    commands.draw_canvas(source, entry.surface, 0.0f, 0.0f);
    commands.set_composite_operation(source, render::CompositeOperation::source_atop);
    if (color_.tint_strength != 255) {
      commands.set_global_alpha(source, tint->alpha);
    }
    commands.set_fill_color(source, tint->color[0], tint->color[1], tint->color[2]);
    commands.fill_rect(source, {0.0f, 0.0f, static_cast<float>(entry.raster.width),
                                static_cast<float>(entry.raster.height)});
  }
  commands.set_transform(input.button.context, composition_transform(local));
  commands.draw_canvas(input.button.context, source,
                       {0.0f, 0.0f, entry.raster.source_width, entry.raster.source_height, -50.0f,
                        -50.0f, 100.0f, 100.0f});
  if (tint) {
    commands.release_surface(source);
  }
}

void HomeToolbarRenderer::draw_account_reminder(
    render::CanvasCommands& commands, const HomeToolbarIconInput& input) noexcept {
  if (!account_reminder_) return;
  const auto& state = *account_reminder_;
  if (state.current_scene_flag || state.tutorial_active ||
      state.oauth2_data_available) {
    return;
  }

  const bool red = state.profile_level && *state.profile_level >= 26;
  if (!account_reminder_document_ || !account_reminder_red_ ||
      *account_reminder_red_ != red) {
    account_reminder_document_.reset();
    account_reminder_title_.reset();
    auto title = catalog_.translate("UI/Login/Reminder", {}, translation_);
    if (!title.ok()) return;
    account_reminder_title_ = std::move(title);
    const ui::TextStyle style{
        .font_size = 16.0f,
        .fill = red ? ui::CheckboxColor{255, 51, 51}
                    : ui::CheckboxColor{255, 255, 255},
        .outline_ratio = 0.12f,
        .stroke = {0, 0, 0}};
    const std::array atoms{
        ui::TextAtom{account_reminder_title_->text, style}};
    account_reminder_document_ = ui::make_single_line_text_document(atoms);
    account_reminder_red_ = red;
  }
  if (!account_reminder_document_) return;

  if (!account_reminder_reset_ms_) {
    account_reminder_reset_ms_ = state.now_ms;
  } else if (state.now_ms - *account_reminder_reset_ms_ > 4000.0) {
    account_reminder_phase_ = 0.0;
    account_reminder_reset_ms_ = state.now_ms;
  }
  account_reminder_phase_ =
      std::min(account_reminder_phase_ + state.delta_ms / 500.0, 1.0);

  const auto extent = account_reminder_document_->measure(measurer_);
  const float center_x = input.button.x + input.button.width * 0.5f;
  const float center_y = input.button.y + input.button.height + 20.0f;
  const float rotation = static_cast<float>(
      std::cos(account_reminder_phase_ * 8.0 * std::numbers::pi_v<double>) *
      0.05);
  const auto transform =
      rotated(translated(input.button.transform, center_x, center_y), rotation);
  ui::render_text_document(
      commands, measurer_, *account_reminder_document_,
      {.context = input.button.context,
       .transform = transform,
       .origin = {-extent.width * 0.5f, -extent.height * 0.5f}});
}

bool HomeToolbarRenderer::draw_icon(render::CanvasCommands& commands,
                                    const HomeToolbarIconInput& input) noexcept {
  const auto slot = input.descriptor.slot;
  const auto& matrix = input.button.transform;
  const float size = input.button.width;
  std::size_t vector{};
  float scale{};
  switch (slot) {
    case 0:
    case 1:
    case 2:
      vector = slot;
      scale = 40.0f;
      break;
    case 3: {
      ui::ToolbarIconContext context{.id = input.button.context,
                                     .local_matrix = matrix,
                                     .matrix_dirty = true,
                                     .color = color_};
      ui::render_settings_toolbar_icon(
          commands, context, settings_,
          {.size = size, .delta_ms = input.delta_ms, .hovered = input.hovered});
      return true;
    }
    case 4:
      vector = 3;
      scale = size * 50.0f / 60.0f;
      break;
    case 5:
      vector = 4;
      scale = static_cast<float>(static_cast<double>(size) * 1.4);
      break;
    case 6:
      vector = 5;
      scale = static_cast<float>(static_cast<double>(size) * 0.85);
      break;
    case 7:
      draw_gallery(commands, input);
      return true;
    case 8:
      draw_direct(commands, shop_, ui::home_icon_path(ui::HomeIconResource::shop), input,
                  translated(scaled(scaled(matrix, size * 22.0f / 60.0f), 1.0f / 256.0f), -256.0f,
                             -256.0f));
      return true;
    case 9:
      vector = 6;
      scale = size * 40.0f / 60.0f;
      break;
    case 10:
      draw_direct(
          commands, discord_, ui::login_icon_path(ui::LoginIconPath::discord), input,
          translated(scaled(scaled(matrix, static_cast<float>(static_cast<double>(size) * 0.6)),
                            0x1.cd8568p-7f),
                     -35.5f, -27.5f));
      return true;
    case 11:
      draw_direct(commands, qq_, ui::home_icon_path(ui::HomeIconResource::qq), input,
                  translated(scaled(scaled(matrix, size * 40.0f / 60.0f), 0x1.a73494p-12f),
                             -0x1.05dp+10f, -0x1.35b666p+10f));
      return true;
    default:
      return false;
  }
  render::VectorIconDrawContext context{.surface = input.button.context,
                                        .local = centered_vector(matrix, scale),
                                        .matrix_dirty = true,
                                        .grayscale = color_.grayscale,
                                        .tint = color_.tint,
                                        .tint_strength = color_.tint_strength};
  vectors_[vector].draw(commands, context);
  if (slot == 4) draw_account_reminder(commands, input);
  return true;
}

const ui::TextDocument* HomeToolbarRenderer::title_document(std::size_t slot) noexcept {
  if (slot >= documents_.size()) {
    return nullptr;
  }
  const bool rebuild = slot == 0 && craft_title_.dirty;
  const auto* title = titles_.resolve(slot, catalog_, craft_title_, translation_);
  auto& document = documents_[slot];
  if (rebuild) {
    document.reset();
  }
  if (!title || !title->ok()) {
    return nullptr;
  }
  if (!document) {
    const std::array atoms{ui::TextAtom{title->text}};
    document = ui::make_single_line_text_document(atoms);
  }
  return &*document;
}

void HomeToolbarRenderer::queue_tooltip(const HomeToolbarIconInput& input, input::Point offset,
                                        float alpha) noexcept {
  const auto* document = title_document(input.descriptor.slot);
  if (!document || static_cast<double>(alpha) < 0.0001 || tooltip_count_ == tooltips_.size()) {
    return;
  }
  const auto& matrix = input.button.transform;
  tooltips_[tooltip_count_++] = {
      .document = document,
      .anchor = {matrix[4] + matrix[0] * offset.x + matrix[2] * offset.y,
                 matrix[5] + matrix[1] * offset.x + matrix[3] * offset.y},
      .alpha = alpha,
      .surface = input.button.context,
      .group = input.descriptor.group};
}

void HomeToolbarRenderer::flush_tooltips(render::CanvasCommands& commands,
                                         const ui::UiViewport& viewport) noexcept {
  const input::Affine root{viewport.scale, 0.0f, 0.0f, viewport.scale, 0.0f, 0.0f};
  for (std::size_t index = 0; index < tooltip_count_; ++index) {
    const auto& tooltip = tooltips_[index];
    auto origin = root_local(root, tooltip.anchor);
    const auto extent = tooltip.document->measure(measurer_);
    if (tooltip.group == ui::ToolbarGroup::group_one) {
      origin.y += extent.height * -0.5f;
    } else {
      origin.x += extent.width * -0.5f;
    }
    origin.x = origin.x < 12.0f ? 12.0f : origin.x;
    const float right_limit = static_cast<float>(viewport.logical.width) - 2.0f;
    if (extent.width + origin.x > right_limit) {
      origin.x = right_limit - extent.width;
    }
    origin.y = origin.y < 12.0f ? 12.0f : origin.y;
    const float bottom_limit = static_cast<float>(viewport.logical.height) + 1.0f;
    if (extent.height + origin.y > bottom_limit) {
      origin.y = bottom_limit - extent.height;
    }

    const auto surface = tooltip.surface;
    commands.save(surface);
    commands.set_transform(surface, root);
    commands.set_global_alpha(surface, bounded_alpha(static_cast<double>(tooltip.alpha) * 0.5));
    commands.set_fill_color(surface, 0, 0, 0);
    commands.begin_path(surface);
    commands.rounded_rect(surface, {origin.x - 7.0f, origin.y - 7.0f, extent.width + 14.0f,
                                    extent.height + 11.0f, 5.0f, 5.0f, 5.0f, 5.0f});
    commands.fill(surface);
    commands.set_global_alpha(surface, bounded_alpha(tooltip.alpha));
    ui::render_text_document(
        commands, measurer_, *tooltip.document,
        {.context = surface, .transform = root, .origin = {origin.x, origin.y - 2.0f}});
    commands.restore(surface);
  }
  tooltip_count_ = 0;
}

void HomeToolbarRenderer::release(render::CanvasCommands& commands) noexcept {
  for (auto& vector : vectors_) {
    vector.release(commands);
  }
  ui::release_settings_toolbar_icon(commands, settings_);
  for (auto* path : {&shop_, &discord_, &qq_}) {
    if (path->emitted) {
      commands.release_path(path->id);
    }
    *path = {};
  }
  for (const auto& entry : gallery_cache_) {
    if (entry.valid) {
      commands.release_surface(entry.surface);
    }
  }
  gallery_cache_.clear();
  if (gallery_stripes_.emitted) {
    commands.release_path(gallery_stripes_.id);
  }
  gallery_stripes_ = {};
  tooltip_count_ = 0;
}

void HomeToolbarRenderer::invalidate_surface(std::uint32_t surface) noexcept {
  for (auto& vector : vectors_) {
    vector.invalidate_surface(surface);
  }
  for (auto& entry : gallery_cache_) {
    if (entry.surface == surface) {
      entry.valid = false;
    }
  }
}

void HomeToolbarRenderer::reset() noexcept {
  for (auto& vector : vectors_) {
    vector.reset();
  }
  settings_.reset();
  shop_ = {};
  discord_ = {};
  qq_ = {};
  gallery_stripes_ = {};
  std::vector<render::VectorIconCacheEntry>{}.swap(gallery_cache_);
  titles_.reset();
  craft_title_.dirty = true;
  craft_title_.cached = {};
  for (auto& document : documents_) {
    document.reset();
  }
  account_reminder_title_.reset();
  account_reminder_red_.reset();
  account_reminder_reset_ms_.reset();
  account_reminder_phase_ = 0.0;
  account_reminder_document_.reset();
  tooltip_count_ = 0;
}

}  // namespace florr::client::browser
