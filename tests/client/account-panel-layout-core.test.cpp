#include "ui/account_panel_layout.hpp"

#include <cassert>

namespace {
using namespace florr::client;

void lifetime(bool initial_touch) {
  unsigned measurements = 0;
  render::TextMeasurer measurer({
      &measurements,
      [](void* context, std::string_view text, float size) noexcept {
        ++*static_cast<unsigned*>(context);
        return text.size() * size * 0.5;
      }, nullptr, nullptr, false, true});
  ui::ButtonControl close;
  ui::AccountHeader header(measurer, close, "Account");
  const ui::CheckboxConstraints small{{0, 0}, {100, 20}};
  header.measure(small, !initial_touch);

  double time = 1000;
  struct Clock {
    double& time;
    ui::AccountHeader& header;
    bool initial_touch;
    unsigned calls{};
  } clock{time, header, initial_touch};
  ui::AccountPanelLayoutOwner owner(
      header,
      {&clock, [](void* context) noexcept {
         auto& clock = *static_cast<Clock*>(context);
         if (clock.calls++ == 0) {
           const auto& captured = clock.header.measure(
               {{31, 17}, {301, 81}}, !clock.initial_touch);
           assert(captured.size.minimum.width == 500);
           assert(captured.size.minimum.height ==
                  (clock.initial_touch ? 70.0f : 53.599998474121094f));
         }
         return clock.time;
       }},
      initial_touch);
  auto& content = owner.content_layout();
  assert(clock.calls == 1);
  const float captured = initial_touch ? 70.0f : 53.599998474121094f;
  assert(owner.reserved_header() == (ui::CheckboxExtent{0, captured}));
  assert(header.measure(small, !initial_touch).size.minimum.width == 500);
  assert(!owner.wrapper_initialized(false));
  assert(!owner.wrapper_initialized(true));

  ui::AccountContentLayoutInput input;
  input.constraints = {{640, 608}, {800, 900}};
  input.provider_button_width = -1;
  time += 16;
  owner.update(false, true);
  assert(owner.wrapper_initialized(false));
  assert(!owner.wrapper_initialized(true));
  assert(!owner.wrapper_measured(false));
  assert(!content.outer_measured());
  const auto first = owner.measure(input, false);
  assert(owner.wrapper_measured(false));
  assert(content.content_measured() && content.outer_measured());
  assert(first.header.minimum.height == captured);
  input.constraints = {{20, 10}, {100, 20}};
  assert(owner.measure(input, false).size.minimum == first.size.minimum);
  assert(header.measure(small, true).size.minimum.height == 70);

  // Reaching touch clears the common header/content but retains desktop's cache.
  time += 16;
  owner.update(true, false);
  assert(owner.wrapper_measured(false));
  assert(!owner.wrapper_measured(true));
  assert(!content.outer_measured());
  assert(owner.measure(input, false).size.minimum == first.size.minimum);
  assert(!content.outer_measured());
  const auto touch = owner.measure(input, true);
  assert(touch.header.minimum.height == captured);
  assert(touch.constraints.minimum.width == 20);
  assert(owner.wrapper_measured(true));
  assert(header.measure(small, false).size.minimum.height ==
         53.599998474121094f);

  time += 16;
  owner.update(false, false);
  assert(!owner.wrapper_measured(false));
  assert(owner.wrapper_measured(true));
  assert(!content.outer_measured());
  assert(owner.measure(input, true).size.minimum == touch.size.minimum);
  assert(!content.outer_measured());
  const auto refreshed = owner.measure(input, false);
  assert(refreshed.constraints.minimum.width == 20);
  assert(refreshed.header.minimum.height == captured);
  assert(measurements == 1);
  assert(clock.calls == 4);
}
}  // namespace

int main() {
  lifetime(false);
  lifetime(true);
}
