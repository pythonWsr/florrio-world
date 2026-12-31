#include "ui/inventory_page.hpp"

#include "render/canvas_commands.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace florr::client::ui {
namespace {

constexpr float panel_width = 500.0f;
constexpr float panel_height = 450.0f;
constexpr float panel_left = 10.0f;
constexpr float panel_top = 65.0f;
constexpr float closed_offset = -500.0f;
constexpr float content_left = 16.0f;
constexpr float content_top = 66.0f;
constexpr float content_width = 468.0f;
constexpr float content_viewport_height = 362.0f;
constexpr float title_baseline = 35.3f;

input::Affine root_transform(const UiViewport& viewport) noexcept {
  return {viewport.scale, 0.0f, 0.0f, viewport.scale, 0.0f, 0.0f};
}

input::Affine translated(const input::Affine& parent, float x,
                         float y) noexcept {
  return {parent[0], parent[1], parent[2], parent[3],
          parent[4] + parent[0] * x + parent[2] * y,
          parent[5] + parent[1] * x + parent[3] * y};
}

bool finite_point(input::Point point) noexcept {
  return std::isfinite(point.x) && std::isfinite(point.y);
}

bool inside(const CheckboxClip& clip, input::Point point) noexcept {
  return point.x >= clip.left && point.y >= clip.top &&
         point.x <= clip.left + clip.width &&
         point.y <= clip.top + clip.height;
}

std::uint64_t inventory_hash(
    bool profile_present, std::span<const std::uint8_t> sorted_types,
    std::span<const InventoryOwnedQuantities> quantities) noexcept {
  std::uint64_t hash = 1469598103934665603ULL;
  const auto add = [&hash](std::uint64_t value) noexcept {
    hash ^= value;
    hash *= 1099511628211ULL;
  };
  add(profile_present ? 1 : 0);
  for (const auto type : sorted_types) add(type);
  for (const auto& row : quantities)
    for (const auto value : row) add(value);
  return hash;
}

float clamp_scroll(float value, float content_height) noexcept {
  const float maximum =
      std::max(0.0f, content_height - content_viewport_height);
  if (std::isnan(value)) return value;
  return std::clamp(value, 0.0f, maximum);
}

void draw_text(render::CanvasCommands& commands, std::uint32_t surface,
               const input::Affine& transform, std::string_view text,
               float size, float x, float y, render::TextAlign align) noexcept {
  if (text.empty()) return;
  commands.save(surface);
  commands.set_transform(surface, translated(transform, x, y));
  commands.set_font_size(surface, size);
  commands.set_text_align(surface, align);
  commands.set_line_join(surface, render::LineJoin::round);
  commands.set_line_cap(surface, render::LineCap::round);
  commands.set_line_width(surface, size * 0.12f);
  commands.set_stroke_color(surface, 0, 0, 0);
  commands.set_fill_color(surface, 255, 255, 255);
  commands.stroke_text(surface, text, 0.0f, 0.0f);
  commands.fill_text(surface, text, 0.0f, 0.0f);
  commands.restore(surface);
}

}  // namespace

void advance_inventory_panel(InventoryPanelMotion& motion, float elapsed_ms,
                             bool open) noexcept {
  constexpr double rate_per_ms = -0x1.5ea0304af4705p-6;
  const double target = open ? 1.0 : 0.0;
  const double previous = motion.alpha;
  const double raw = std::expm1(static_cast<double>(elapsed_ms) * rate_per_ms);
  const double weight = raw > 0.0 ? 0.0 : std::min(-raw, 1.0);
  double next = previous + (target - previous) * weight;
  if (weight > 0.0 && next == previous)
    next = std::nextafter(previous, target);
  motion.alpha = static_cast<float>(next);
}

bool inventory_panel_visible(InventoryPanelMotion motion) noexcept {
  return motion.alpha > 0.0f;
}

bool inventory_panel_interactive(InventoryPanelMotion motion,
                                 bool open) noexcept {
  return open && !(static_cast<double>(motion.alpha) < 0.9);
}

bool InventoryPage::FilteredSource::matches(net::TypeRarity descriptor) {
  return source_ && source_->matches(descriptor) && search_ && catalog_ &&
         search_->matches(descriptor, *catalog_);
}

bool InventoryPage::FilteredSource::profile_present() {
  return source_ && source_->profile_present();
}

std::uint32_t InventoryPage::FilteredSource::owned(
    net::TypeRarity descriptor) {
  return source_ ? source_->owned(descriptor) : 0;
}

std::uint32_t InventoryPage::FilteredSource::used(
    net::TypeRarity descriptor) {
  return source_ ? source_->used(descriptor) : 0;
}

InventoryPage::InventoryPage(core::LocalizationCatalog& catalog,
                             core::ScalarClock clock, bool initial_touch_layout,
                             InventoryPageCallbacks callbacks) noexcept
    : catalog_(catalog),
      clock_(clock),
      callbacks_(callbacks),
      last_touch_layout_(initial_touch_layout) {
  close_.target.id = close_target_id;
  close_.target.cursor = input::CursorStyle::pointer;
  scroll_target_.id = scroll_target_id;
  scroll_target_.gesture_target = true;
  scroll_target_.accepts_wheel = true;
  scroll_target_.cursor = input::CursorStyle::default_cursor;
  for (auto& card : card_targets_) {
    card.control.target.gesture_target = false;
    card.control.target.cursor = input::CursorStyle::pointer;
  }
}

void InventoryPage::invalidate_layout() noexcept {
  layout_dirty_ = true;
  rarity_layout_.invalidate();
  type_layout_.invalidate();
  scroll_y_ = 0.0f;
}

void InventoryPage::set_query(std::string_view query) {
  const auto before = search_.query();
  search_.set_query(query);
  if (before != search_.query()) invalidate_layout();
}

void InventoryPage::clear_query() { set_query({}); }

void InventoryPage::update_content(
    InventoryCellSource& source, std::span<const std::uint8_t> sorted_types,
    std::span<const InventoryOwnedQuantities> quantities) {
  filtered_source_.bind(&source, &search_, &catalog_);
  const bool profile = filtered_source_.profile_present();
  const auto hash = inventory_hash(profile, sorted_types, quantities);
  if (last_source_ == &source && last_sorted_size_ == sorted_types.size() &&
      last_inventory_hash_ == hash && last_profile_present_ == profile)
    return;
  content_.update(profile, sorted_types, quantities);
  last_source_ = &source;
  last_sorted_size_ = sorted_types.size();
  last_inventory_hash_ = hash;
  last_profile_present_ = profile;
  rarity_layout_.invalidate();
  type_layout_.invalidate();
  layout_dirty_ = false;
}

void InventoryPage::advance_scroll(
    const UiViewport& viewport, input::InputRegistry& registry,
    const input::PointerFrame& pointer, input::Point wheel, double delta_ms,
    bool interactive, input::Point panel_origin, float content_height) noexcept {
  (void)delta_ms;
  if (!interactive) return;
  const auto root = root_transform(viewport);
  const CheckboxClip clip{panel_origin.x + content_left,
                          panel_origin.y + content_top, content_width,
                          content_viewport_height};
  if (finite_point(pointer.position)) {
    const input::Point logical{
        viewport.scale > 0.0f ? pointer.position.x / viewport.scale : 0.0f,
        viewport.scale > 0.0f ? pointer.position.y / viewport.scale : 0.0f};
    if (registry.wheel_target() == &scroll_target_ && inside(clip, logical))
      scroll_y_ = clamp_scroll(scroll_y_ + wheel.y * 50.0f, content_height);
  }

  for (const auto& contact : registry.touch_contacts()) {
    if (contact.gesture_target != &scroll_target_) continue;
    if (!finite_point(contact.point.position) ||
        !finite_point(contact.point.previous))
      continue;
    const float dy = (contact.point.previous.y - contact.point.position.y) /
                     (viewport.scale > 0.0f ? viewport.scale : 1.0f);
    scroll_y_ = clamp_scroll(scroll_y_ + dy, content_height);
  }
  scroll_target_.clip = {
      clip.left * viewport.scale, clip.top * viewport.scale,
      (clip.left + clip.width) * viewport.scale,
      (clip.top + clip.height) * viewport.scale};
  registry.register_target(scroll_target_,
                           input::rectangle(root, clip.left, clip.top,
                                            clip.width, clip.height));
}

bool InventoryPage::draw_cell(
    render::CanvasCommands& commands, input::InputRegistry& registry,
    InventoryCellState& cell, input::Affine transform, InventoryCellSource& source,
    double delta_ms, std::uint32_t surface, bool interactive,
    std::size_t& registered_cells) {
  const auto step = update_inventory_cell_scale(cell, source, delta_ms);
  if (!step.eligible || !step.draw_content) return false;
  ++metrics_.visible_cells;
  if (!callbacks_.draw_card) return false;

  const float center = 35.0f;
  transform[0] *= static_cast<float>(cell.scale);
  transform[1] *= static_cast<float>(cell.scale);
  transform[2] *= static_cast<float>(cell.scale);
  transform[3] *= static_cast<float>(cell.scale);
  transform[4] += 35.0f * (1.0f - static_cast<float>(cell.scale));
  transform[5] += 35.0f * (1.0f - static_cast<float>(cell.scale));

  if (registered_cells < card_targets_.size()) {
    auto& target = card_targets_[registered_cells++];
    target.descriptor = cell.descriptor;
    target.control.target.id = {
        0x49500000u + static_cast<std::uint32_t>(registered_cells)};
    target.control.target.cursor = input::CursorStyle::pointer;
    if (interactive) {
      register_button(
          registry, target.control,
          {.context = surface,
           .transform = transform,
           .x = 0.0f,
           .y = 0.0f,
           .width = 70.0f,
           .height = 70.0f,
           .border_width = 0.0f,
           .radius = 0.0f,
           .color = {0, 0, 0},
           .interactive = true});
    }
    const auto& pointer = target.control.target.pointer;
    if (interactive && pointer.primary_released &&
        pointer.generation == registry.generation() && callbacks_.card_released)
      callbacks_.card_released(callbacks_.context, cell.descriptor);
  }

  (void)center;
  return callbacks_.draw_card(callbacks_.context, commands, cell, transform,
                              delta_ms, surface);
}

void InventoryPage::render_rarity_groups(
    render::CanvasCommands& commands, input::InputRegistry& registry,
    const InventoryRarityStoreMetrics& metrics, const input::Affine& transform,
    const CheckboxClip& clip, InventoryCellSource& source, double delta_ms,
    std::uint32_t surface, bool interactive) {
  float y{};
  std::size_t registered{};
  for (std::size_t group_index = 0; group_index < metrics.count; ++group_index) {
    const auto& group = content_.rarity_groups()[group_index];
    const float header_height =
        rarity_layout_.group_layout(group_index).metrics().header.size.minimum.height;
    y += header_height;
    const auto& grid = rarity_layout_.group_layout(group_index).grid_metrics();
    for (const auto& row : grid.rows) {
      float x{};
      for (std::size_t index = row.first; index < row.end; ++index) {
        const auto& cell = *group.cells[index];
        const auto& measured = grid.cells[index].size.minimum;
        if (measured.width <= 0.0f) {
          x += measured.width;
          continue;
        }
        const auto cell_transform =
            translated(transform, x + (measured.width - 70.0f) * 0.5f, y);
        if (cell_transform[4] + 70.0f >= clip.left &&
            cell_transform[5] + 70.0f >= clip.top &&
            cell_transform[4] <= clip.left + clip.width &&
            cell_transform[5] <= clip.top + clip.height)
          (void)draw_cell(commands, registry,
                          const_cast<InventoryCellState&>(cell), cell_transform,
                          source, delta_ms, surface, interactive, registered);
        x += measured.width;
      }
      y += row.extent.height;
    }
  }
  metrics_.registered_cells += registered;
}

void InventoryPage::render_type_groups(
    render::CanvasCommands& commands, input::InputRegistry& registry,
    const InventoryGridMetrics& metrics, const input::Affine& transform,
    const CheckboxClip& clip, InventoryCellSource& source, double delta_ms,
    std::uint32_t surface, bool interactive) {
  std::size_t registered{};
  float y{};
  for (const auto& row : metrics.rows) {
    float x{};
    for (std::size_t index = row.first; index < row.end; ++index) {
      const auto group_index = index;
      const auto& group = *content_.type_groups()[group_index];
      const auto extent = metrics.cells[index].size.minimum.width;
      const auto group_transform = translated(transform, x, y);
      for (const auto& cell : group.cells) {
        const auto cell_transform = translated(group_transform, 0.0f, 0.0f);
        if (cell_transform[4] + 70.0f >= clip.left &&
            cell_transform[5] + 70.0f >= clip.top &&
            cell_transform[4] <= clip.left + clip.width &&
            cell_transform[5] <= clip.top + clip.height)
          (void)draw_cell(commands, registry,
                          const_cast<InventoryCellState&>(cell), cell_transform,
                          source, delta_ms, surface, interactive, registered);
      }
      x += extent;
    }
    y += row.extent.height;
  }
  metrics_.registered_cells += registered;
}

void InventoryPage::frame(
    render::CanvasCommands& commands, input::InputRegistry& registry,
    PageSelection& selection, const UiViewport& viewport, double delta_ms,
    const input::PointerFrame& pointer, input::Point wheel, UiDevice device,
    std::uint32_t surface) {
  const bool touch_layout = device != UiDevice::desktop;
  if (touch_layout != last_touch_layout_) {
    last_touch_layout_ = touch_layout;
    invalidate_layout();
  }
  const bool open = selection.current == inventory_page_id;
  auto* source = callbacks_.source ? callbacks_.source(callbacks_.context)
                                   : nullptr;
  const auto sorted =
      callbacks_.sorted_types ? callbacks_.sorted_types(callbacks_.context)
                              : type_order_.types(catalog_);
  const auto quantities =
      callbacks_.quantities ? callbacks_.quantities(callbacks_.context)
                            : std::span<const InventoryOwnedQuantities>{};
  if (source) {
    update_content(*source, sorted, quantities);
    filtered_source_.bind(source, &search_, &catalog_);
  }

  advance_inventory_panel(motion_, static_cast<float>(delta_ms), open);
  if (!inventory_panel_visible(motion_)) {
    rendered_ = false;
    return;
  }
  if (open) registry.clear_registrations();
  const bool interactive = inventory_panel_interactive(motion_, open);
  const float alpha = std::clamp(motion_.alpha, 0.0f, 1.0f);
  const input::Point panel_origin{
      panel_left + closed_offset * (1.0f - alpha), panel_top};
  const auto root = root_transform(viewport);
  const auto panel = translated(root, panel_origin.x, panel_origin.y);
  const auto content_transform =
      translated(panel, content_left, content_top - scroll_y_);

  metrics_ = {};
  metrics_.supported = callbacks_.draw_card != nullptr;
  commands.save(surface);
  if (alpha != 1.0f) commands.set_global_alpha(surface, alpha);
  commands.set_transform(surface, panel);
  commands.set_fill_color(surface, 170, 170, 170);
  commands.set_stroke_color(surface, 138, 138, 138);
  commands.set_line_width(surface, 7.0f);
  commands.set_line_join(surface, render::LineJoin::round);
  commands.begin_path(surface);
  commands.rect(surface, {0.0f, 0.0f, panel_width, panel_height});
  commands.fill(surface);
  commands.stroke(surface);
  const auto title = catalog_.translate("UI/Inventory/Title").text;
  draw_text(commands, surface, panel, title, 24.0f, panel_width * 0.5f,
            title_baseline, render::TextAlign::center);

  const auto close_view = ButtonView{
      .context = surface,
      .transform = panel,
      .x = 461.07f,
      .y = 13.1f,
      .width = 25.0f,
      .height = 25.0f,
      .border_width = 4.0f,
      .radius = 8.0f,
      .color = {187, 85, 85},
      .interactive = interactive};
  render_button(commands, registry, interactive ? &close_ : nullptr,
                close_view);
  if (interactive && close_.target.pointer.primary_released &&
      close_.target.pointer.generation == registry.generation())
    (void)dismiss_page(selection, inventory_page_id);

  if (source) {
    const CheckboxConstraints constraints{
        {content_width, content_viewport_height},
        {content_width, std::numeric_limits<float>::infinity()}};
    const auto rarity = rarity_layout_.measure(
        content_.rarity_groups(), sorted, constraints, filtered_source_);
    const auto types =
        type_layout_.measure(content_.type_groups(), constraints,
                             filtered_source_);
    // The original page keeps the rarity store as its primary view. The type
    // grid remains measured and available for a future view switch.
    metrics_.content = rarity.size;
    content_height_ = rarity.size.minimum.height;
    if (content_height_ <= 0.0f) content_height_ = types.size.minimum.height;
    if (interactive) {
      advance_scroll(viewport, registry, pointer, wheel, delta_ms, true,
                     panel_origin, content_height_);
    }

    const CheckboxClip clip{0.0f, 0.0f, content_width,
                            content_viewport_height};
    commands.set_transform(surface, panel);
    commands.begin_path(surface);
    commands.rect(surface, {content_left, content_top, content_width,
                            content_viewport_height});
    commands.clip(surface);
    metrics_.visible_cells = 0;
    render_rarity_groups(commands, registry, rarity, content_transform, clip,
                         filtered_source_, delta_ms, surface, interactive);
  }
  // The page shell and semantic layout are always drawn. Card pixels are
  // delegated; absent dependencies intentionally leave this frame unsupported.
  commands.restore(surface);
  rendered_ = true;
}

void InventoryPage::release(render::CanvasCommands& commands,
                            input::InputRegistry& registry) noexcept {
  (void)commands;
  registry.forget_target(close_.target);
  registry.forget_target(scroll_target_);
  for (auto& card : card_targets_) registry.forget_target(card.control.target);
  rendered_ = false;
}

}  // namespace florr::client::ui
