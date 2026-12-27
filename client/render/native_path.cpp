#include "render/native_path.hpp"

#include <array>
#include <cmath>
#include <cstdint>

namespace florr::client::render {
namespace {

using Point = NativePoint;
Point add(Point a, Point b) noexcept { return {a.x + b.x, a.y + b.y}; }
Point subtract(Point a, Point b) noexcept { return {a.x - b.x, a.y - b.y}; }
Point multiply(Point point, float scale) noexcept { return {point.x * scale, point.y * scale}; }
Point negate(Point point) noexcept { return {-point.x, -point.y}; }
float dot(Point a, Point b) noexcept { return a.x * b.x + a.y * b.y; }
float cross(Point a, Point b) noexcept { return a.x * b.y - a.y * b.x; }

Point normalized(Point direction, float magnitude = 1.0f) noexcept {
  const double x = direction.x, y = direction.y;
  const double scale = static_cast<double>(magnitude) / std::sqrt(x * x + y * y);
  const Point result{static_cast<float>(scale * x), static_cast<float>(scale * y)};
  if (!std::isfinite(result.x) || !std::isfinite(result.y) || (result.x == 0.0f && result.y == 0.0f)) {
    return {0.0f, magnitude};
  }
  return result;
}

Point normal(Point direction, float magnitude = 1.0f) noexcept {
  const auto unit = normalized(direction, magnitude);
  return {unit.y, -unit.x};
}

struct Segment {
  std::uint8_t verb;
  Point start;
  Point control;
  Point end;
};

bool quadratic_near_line(const Segment& curve) noexcept {
  const Point points[]{curve.start, curve.control, curve.end};
  const auto span = [](Point first, Point last) {
    const auto delta = subtract(last, first);
    const float x = std::abs(delta.x), y = std::abs(delta.y);
    return y > x ? y : x;
  };
  unsigned first = 0, last = 1;
  float longest = span(points[0], points[1]);
  const float start_end = span(points[0], points[2]);
  if (longest < start_end) {
    last = 2;
    longest = start_end;
  }
  const float control_end = span(points[1], points[2]);
  if (longest < control_end) {
    first = 1;
    last = 2;
    longest = control_end;
  }
  const auto other = points[first ^ last ^ 3];
  const auto direction = subtract(points[last], points[first]);
  auto delta = subtract(other, points[first]);
  const float projection = dot(direction, delta) / dot(direction, direction);
  if (projection >= 0.0f && projection <= 1.0f) {
    // f1917 uses endpoint interpolation, whose f32 rounding differs from origin + direction * t.
    delta = subtract(add(multiply(points[last], projection),
                         multiply(points[first], 1.0f - projection)), other);
  }
  return dot(delta, delta) <= (longest * longest) * 0x1.4f8b58p-18f;
}

void move(NativePath& path, Point point) noexcept {
  path.points.append(point);
  path.verbs.append(0);
}
void line(NativePath& path, Point point) noexcept {
  path.points.append(point);
  path.verbs.append(1);
}
void quadratic(NativePath& path, Point control, Point end) noexcept {
  path.points.append(control);
  path.points.append(end);
  path.verbs.append(2);
}
void conic(NativePath& path, Point control, Point end, float weight) noexcept {
  path.points.append(control);
  path.points.append(end);
  path.verbs.append(3);
  path.conic_weights.append(weight);
}
void close(NativePath& path) noexcept { path.verbs.append(5); }

Point evaluate(const Segment& curve, float t) noexcept {
  const auto coordinate = [t](float first, float middle, float last) {
    const float linear = middle - first;
    const float quadratic_term = (last - (middle + middle)) + first;
    return first + ((linear + linear) + quadratic_term * t) * t;
  };
  return {coordinate(curve.start.x, curve.control.x, curve.end.x),
          coordinate(curve.start.y, curve.control.y, curve.end.y)};
}

Point tangent(const Segment& curve, float t) noexcept {
  if (t == 0.0f && curve.start.x == curve.control.x && curve.start.y == curve.control.y) {
    return subtract(curve.end, curve.start);
  }
  if (t == 1.0f && curve.control.x == curve.end.x && curve.control.y == curve.end.y) {
    return subtract(curve.end, curve.start);
  }
  const Point first = subtract(curve.control, curve.start);
  const Point last = subtract(curve.end, curve.control);
  return multiply(add(first, multiply(subtract(last, first), t)), 2.0f);
}

struct Offset {
  Point start;
  Point control;
  Point end;
  Point start_tangent;
  Point end_tangent;
};

bool unit_divide(float numerator, float denominator, float& result) noexcept {
  if (numerator < 0.0f) { numerator = -numerator; denominator = -denominator; }
  if (numerator == 0.0f || denominator == 0.0f || numerator >= denominator) return false;
  result = numerator / denominator;
  return result > 0.0f || result < 0.0f;
}

struct UnitRoots {
  float values[2]{};
  int count{};
};

UnitRoots quadratic_unit_roots(float a, float b, float c) noexcept {
  UnitRoots roots;
  if (a == 0.0f) {
    if (unit_divide(-c, b, roots.values[0])) roots.count = 1;
    return roots;
  }
  const double discriminant = static_cast<double>(b) * b - 4.0 * static_cast<double>(a) * c;
  if (discriminant < 0.0) return roots;
  const float square_root = static_cast<float>(std::sqrt(discriminant));
  if (!std::isfinite(square_root)) return roots;
  const float q = ((b < 0.0f ? -square_root : square_root) + b) * -0.5f;
  if (unit_divide(q, a, roots.values[roots.count])) ++roots.count;
  if (unit_divide(c, q, roots.values[roots.count])) ++roots.count;
  if (roots.count == 2) {
    if (roots.values[0] > roots.values[1]) std::swap(roots.values[0], roots.values[1]);
    else if (roots.values[0] == roots.values[1]) --roots.count;
  }
  return roots;
}

float segment_distance_squared(Point point, Point origin, Point direction) noexcept {
  const auto relative = subtract(point, origin);
  const float projection = dot(direction, relative) / dot(direction, direction);
  const auto delta = projection >= 0.0f && projection <= 1.0f
      ? subtract(add(origin, multiply(direction, projection)), point) : relative;
  return dot(delta, delta);
}

int offset_intersection(Offset& offset, float tolerance_squared) noexcept {
  const auto a = offset.start_tangent, b = offset.end_tangent;
  const float determinant = cross(a, b);
  if (determinant != 0.0f && std::isfinite(determinant)) {
    const auto delta = subtract(offset.start, offset.end);
    const float numerator = b.x * delta.y - delta.x * b.y;
    if (!(numerator >= 0.0f) != (a.x * delta.y + delta.x * -a.y >= 0.0f)) {
      const float distance_a = segment_distance_squared(offset.start, offset.end, b);
      const float distance_b = segment_distance_squared(offset.end, offset.start, a);
      return (distance_a > distance_b ? distance_a : distance_b) <= tolerance_squared;
    }
    const float scale = numerator / determinant;
    if (scale > scale - 1.0f) {
      offset.control = add(offset.start, multiply(a, scale));
      return 2;
    }
  }
  return 1;
}

int offset_orientation(const Offset& offset) noexcept {
  const auto first = subtract(offset.control, offset.start);
  const auto last = subtract(offset.control, offset.end);
  const float first_squared = dot(first, first), last_squared = dot(last, last);
  const bool last_longer = !(first_squared > last_squared);
  const auto shorter = last_longer ? first : last;
  const auto longer = last_longer ? last : first;
  const double x = shorter.x, y = shorter.y;
  const double scale = static_cast<double>(last_longer ? last_squared : first_squared) /
      std::sqrt(x * x + y * y);
  const Point scaled{static_cast<float>(scale * x), static_cast<float>(scale * y)};
  if (!std::isfinite(scaled.x) || !std::isfinite(scaled.y) ||
      (scaled.x == 0.0f && scaled.y == 0.0f)) return 2;
  return dot(scaled, longer) > 0.0f ? 0 : 2;
}

int validate_offset(const Offset& offset, Point actual, Point center, float tolerance) noexcept {
  const Segment candidate{2, offset.start, offset.control, offset.end};
  const auto delta = subtract(actual, evaluate(candidate, 0.5f));
  if (dot(delta, delta) <= tolerance * tolerance) return offset_orientation(offset);
  const float min_x = std::fmin(offset.end.x, std::fmin(offset.control.x, offset.start.x));
  const float max_x = std::fmax(offset.end.x, std::fmax(offset.control.x, offset.start.x));
  const float min_y = std::fmin(offset.end.y, std::fmin(offset.control.y, offset.start.y));
  const float max_y = std::fmax(offset.end.y, std::fmax(offset.control.y, offset.start.y));
  if (actual.x + tolerance < min_x || actual.x - tolerance > max_x ||
      actual.y + tolerance < min_y || actual.y - tolerance > max_y) return 0;
  const auto direction = subtract(center, actual);
  const float first = cross(direction, subtract(offset.start, actual));
  const float middle = cross(direction, subtract(offset.control, actual));
  const float last = cross(direction, subtract(offset.end, actual));
  const auto roots = quadratic_unit_roots((last - (middle + middle)) + first,
      (middle - first) + (middle - first), first);
  if (roots.count != 1) return 0;
  const float root = roots.values[0];
  const auto error = subtract(actual, evaluate(candidate, root));
  const float distance = std::abs(root + -0.5f);
  const float allowed = (1.0f - (distance + distance)) * tolerance;
  if (!(dot(error, error) <= allowed * allowed)) return 0;
  return offset_orientation(offset);
}

Offset offset_curve(const Segment& curve, float first, float last, float radius) noexcept {
  const auto start_tangent = normalized(tangent(curve, first), radius);
  const auto end_tangent = normalized(tangent(curve, last), radius);
  const auto start = add(evaluate(curve, first), {start_tangent.y, -start_tangent.x});
  const auto end = add(evaluate(curve, last), {end_tangent.y, -end_tangent.x});
  const float determinant = cross(start_tangent, end_tangent);
  const Point delta = subtract(start, end);
  const float numerator = end_tangent.x * delta.y - delta.x * end_tangent.y;
  const float distance = numerator / determinant;
  return {start, add(start, multiply(start_tangent, distance)), end, start_tangent, end_tangent};
}

void append_offset(NativePath& path, const Segment& curve, float first, float last,
                   float radius, int depth = 0) noexcept {
  auto offset = offset_curve(curve, first, last, radius);
  const float middle = (first + last) * 0.5f;
  int result = offset_intersection(offset, 0.0625f);
  if (result == 2) {
    const auto center = evaluate(curve, middle);
    const auto actual = add(center, normal(tangent(curve, middle), radius));
    result = validate_offset(offset, actual, center, 0.25f);
  }
  if (result == 2) {
    quadratic(path, offset.control, offset.end);
  } else if (result == 1 || depth >= 16 || !(first < middle && middle < last)) {
    line(path, offset.end);
  } else {
    append_offset(path, curve, first, middle, radius, depth + 1);
    append_offset(path, curve, middle, last, radius, depth + 1);
  }
}

void round_arc(NativePath& path, Point pivot, Point first, Point last, float radius) noexcept {
  const float cosine = dot(first, last);
  const float sine = cross(first, last);
  const float sign = sine <= 0.0f ? -1.0f : 1.0f;
  const float positive_sine = std::abs(sine);
  const int quarters = cosine < 0.0f ? 1 : 0;
  constexpr float quarter_weight = 0x1.6a09e6p-1f;
  const auto map = [pivot, first, radius, sign](Point point) {
    const float xx = radius * first.x, xy = radius * (-first.y * sign);
    const float yx = radius * first.y, yy = radius * (first.x * sign);
    return Point{(xx * point.x + xy * point.y) + pivot.x,
                 (yx * point.x + yy * point.y) + pivot.y};
  };
  Point start{1.0f, 0.0f};
  if (quarters) {
    conic(path, map({1.0f, 1.0f}), map({0.0f, 1.0f}), quarter_weight);
    start = {0.0f, 1.0f};
  }
  const Point end{cosine, positive_sine};
  const float partial_cosine = dot(start, end);
  if (partial_cosine < 1.0f) {
    const float weight = std::sqrt((partial_cosine + 1.0f) * 0.5f);
    const auto control = normalized(add(start, end), 1.0f / weight);
    conic(path, map(control), map(end), weight);
  }
}

void join(NativePath& outer, NativePath& inner, Point pivot, Point previous,
          Point next, float radius) noexcept {
  const float cosine = dot(previous, next);
  if (cosine >= 0.0f && std::abs(1.0f - cosine) <= 0x1p-12f) return;
  if (cross(previous, next) > 0.0f) {
    round_arc(outer, pivot, previous, next, radius);
    line(inner, pivot);
    line(inner, subtract(pivot, multiply(next, radius)));
  } else {
    round_arc(inner, pivot, negate(previous), negate(next), radius);
    line(outer, pivot);
    line(outer, add(pivot, multiply(next, radius)));
  }
}

void round_cap(NativePath& path, Point pivot, Point radius_normal, Point end) noexcept {
  constexpr float weight = 0x1.6a09e6p-1f;
  const Point first{radius_normal.x + (pivot.x - radius_normal.y),
                    radius_normal.y + (radius_normal.x + pivot.y)};
  const Point middle{pivot.x - radius_normal.y, radius_normal.x + pivot.y};
  conic(path, first, middle, weight);
  conic(path, {middle.x - radius_normal.x, middle.y - radius_normal.y}, end, weight);
}

void append_path(NativePath& destination, const NativePath& source) noexcept {
  for (std::size_t index = 0; index < source.points.size(); ++index) destination.points.append(source.points[index]);
  for (std::size_t index = 0; index < source.verbs.size(); ++index) destination.verbs.append(source.verbs[index]);
  for (std::size_t index = 0; index < source.conic_weights.size(); ++index) destination.conic_weights.append(source.conic_weights[index]);
}

void split_conic(NativePath& destination, Point start, Point control, Point end,
                 float weight) noexcept {
  if (!(weight > 0.0f) || !std::isfinite(weight)) weight = 1.0f;
  const float scale = 1.0f / (weight + 1.0f);
  const float weighted_scale = weight * scale;
  const auto first = multiply(start, scale);
  const auto middle = multiply(control, weighted_scale);
  const auto last = multiply(end, scale);
  auto left_control = add(first, middle);
  auto right_control = add(middle, last);
  auto midpoint = add(add(multiply(first, 0.5f), middle), multiply(last, 0.5f));
  if ((end.y - control.y) * (start.y - control.y) <= 0.0f) {
    if (!((start.y - midpoint.y) * (end.y - midpoint.y) <= 0.0f)) {
      midpoint.y = std::abs(midpoint.y - start.y) < std::abs(midpoint.y - end.y) ? start.y : end.y;
    }
    if (!((start.y - left_control.y) * (midpoint.y - left_control.y) <= 0.0f)) {
      left_control.y = start.y;
    }
    if (!((midpoint.y - right_control.y) * (end.y - right_control.y) <= 0.0f)) {
      right_control.y = end.y;
    }
  }
  quadratic(destination, left_control, midpoint);
  quadratic(destination, right_control, end);
}

void reverse_path(NativePath& destination, const NativePath& source, bool new_contour) noexcept {
  if (!source.verbs.size()) return;
  std::size_t point = source.points.size() - 1, weight = source.conic_weights.size();
  if (new_contour) move(destination, source.points[point]);
  for (std::size_t index = source.verbs.size(); index-- > 1;) {
    const auto verb = source.verbs[index];
    if (verb == 1) {
      line(destination, source.points[--point]);
    } else if (verb == 2) {
      const auto control = source.points[point - 1];
      point -= 2;
      quadratic(destination, control, source.points[point]);
    } else if (verb == 3) {
      const auto control = source.points[point - 1];
      point -= 2;
      conic(destination, control, source.points[point], source.conic_weights[--weight]);
    } else {
      __builtin_trap();
    }
  }
}

void stroke_contour(NativePath& output, const PathBuffer<Segment>& segments,
                    bool closed, float radius) noexcept {
  if (!segments.size()) return;
  NativePath outer, inner;
  Point first_normal{}, previous_normal{};
  for (std::size_t index = 0; index < segments.size(); ++index) {
    const auto& segment = segments[index];
    const Point initial_direction = segment.verb == 1 ? subtract(segment.end, segment.start) : tangent(segment, 0.0f);
    const Point final_direction = segment.verb == 1 ? initial_direction : tangent(segment, 1.0f);
    const Point initial_normal = normal(initial_direction), final_normal = normal(final_direction);
    if (index == 0) {
      first_normal = initial_normal;
      move(outer, add(segment.start, multiply(initial_normal, radius)));
      move(inner, subtract(segment.start, multiply(initial_normal, radius)));
    } else {
      join(outer, inner, segment.start, previous_normal, initial_normal, radius);
    }
    if (segment.verb == 1) {
      line(outer, add(segment.end, multiply(final_normal, radius)));
      line(inner, subtract(segment.end, multiply(final_normal, radius)));
    } else {
      append_offset(outer, segment, 0.0f, 1.0f, radius);
      append_offset(inner, segment, 0.0f, 1.0f, -radius);
    }
    previous_normal = final_normal;
  }
  if (closed) {
    join(outer, inner, segments[segments.size() - 1].end, previous_normal, first_normal, radius);
    close(outer);
    append_path(output, outer);
    reverse_path(output, inner, true);
    close(output);
  } else {
    const auto& last = segments[segments.size() - 1];
    round_cap(outer, last.end, multiply(previous_normal, radius), inner.points[inner.points.size() - 1]);
    reverse_path(outer, inner, false);
    round_cap(outer, segments[0].start, multiply(first_normal, -radius), outer.points[0]);
    close(outer);
    append_path(output, outer);
  }
}

}  // namespace

NativePath stroke_path_round(NativePathView source, float width) noexcept {
  NativePath output;
  for (std::size_t index = 0; index < source.point_count; ++index) {
    if (!std::isfinite(source.points[index].x) || !std::isfinite(source.points[index].y)) return output;
  }
  if (!(width > 0.0f)) {
    for (std::size_t index = 0; index < source.point_count; ++index) output.points.append(source.points[index]);
    for (std::size_t index = 0; index < source.verb_count; ++index) output.verbs.append(source.verbs[index]);
    return output;
  }
  const float radius = width * 0.5f;
  if (!std::isfinite(width) || !(radius > 0.0f)) return output;
  PathBuffer<Segment> segments;
  Point position{}, contour_start{};
  std::size_t point = 0;
  bool has_contour = false;
  bool has_segment = false;
  const auto same_point = [](Point first, Point last) {
    return first.x == last.x && first.y == last.y;
  };
  const auto finish = [&](bool closed) {
    if (!segments.size() && (has_segment || closed)) {
      segments.append({1, contour_start, {}, contour_start});
      stroke_contour(output, segments, false, radius);
    } else {
      stroke_contour(output, segments, closed, radius);
    }
  };
  const auto take = [&]() {
    if (point >= source.point_count) __builtin_trap();
    return source.points[point++];
  };
  for (std::size_t index = 0; index < source.verb_count; ++index) {
    switch (source.verbs[index]) {
      case 0:
        if (has_contour) finish(false);
        segments.clear();
        position = contour_start = take();
        has_contour = true;
        has_segment = false;
        break;
      case 1: {
        if (!has_contour) __builtin_trap();
        const auto end = take();
        if (!same_point(position, end)) segments.append({1, position, {}, end});
        position = end;
        has_segment = true;
        break;
      }
      case 2: {
        if (!has_contour) __builtin_trap();
        const auto control = take(), end = take();
        const auto first = subtract(control, position);
        const bool first_zero = same_point(position, control);
        const bool last_zero = same_point(control, end);
        if (!(first_zero && last_zero)) {
          const Segment curve{2, position, control, end};
          if (first_zero || last_zero || quadratic_near_line(curve)) {
            const auto acceleration = add(subtract(subtract(position, control), control), end);
            const float numerator = dot(first, acceleration);
            const float denominator = dot(acceleration, acceleration);
            const float t = -numerator / denominator;
            if (numerator < 0.0f && denominator > -numerator && t != 0.0f && t != 1.0f) {
              const auto extremum = evaluate(curve, t);
              segments.append({1, position, {}, extremum});
              segments.append({1, extremum, {}, end});
            } else {
              segments.append({1, position, {}, end});
            }
          } else {
            segments.append(curve);
          }
        }
        position = end;
        has_segment = true;
        break;
      }
      case 5:
        if (!has_contour) __builtin_trap();
        if (std::abs(position.x - contour_start.x) > 0x1p-14f ||
            std::abs(position.y - contour_start.y) > 0x1p-14f) {
          segments.append({1, position, {}, contour_start});
        }
        finish(true);
        segments.clear();
        has_contour = false;
        break;
      default: __builtin_trap();
    }
  }
  if (has_contour) finish(false);
  if (point != source.point_count) __builtin_trap();
  return output;
}

NativePath flatten_path_quadratics(const NativePath& source) noexcept {
  NativePath output;
  Point position{};
  std::size_t point = 0, weight = 0;
  const auto take = [&]() {
    if (point >= source.points.size()) __builtin_trap();
    return source.points[point++];
  };
  for (std::size_t index = 0; index < source.verbs.size(); ++index) {
    switch (source.verbs[index]) {
      case 0:
        position = take();
        move(output, position);
        break;
      case 1:
        position = take();
        line(output, position);
        break;
      case 2: {
        const auto control = take(), end = take();
        quadratic(output, control, end);
        position = end;
        break;
      }
      case 3: {
        const auto control = take(), end = take();
        if (weight >= source.conic_weights.size()) __builtin_trap();
        split_conic(output, position, control, end, source.conic_weights[weight++]);
        position = end;
        break;
      }
      case 5:
        close(output);
        break;
      default:
        __builtin_trap();
    }
  }
  if (point != source.points.size() || weight != source.conic_weights.size()) __builtin_trap();
  return output;
}

}  // namespace florr::client::render

namespace {
std::array<std::uint32_t, 6> result_view;
const std::uint32_t* publish_path(florr::client::render::NativePath result) noexcept {
  for (std::size_t index = 3; index < result_view.size(); ++index) {
    std::free(reinterpret_cast<void*>(result_view[index]));
  }
  result_view = {static_cast<std::uint32_t>(result.points.size()),
    static_cast<std::uint32_t>(result.verbs.size()), static_cast<std::uint32_t>(result.conic_weights.size()),
    reinterpret_cast<std::uint32_t>(result.points.release()), reinterpret_cast<std::uint32_t>(result.verbs.release()),
    reinterpret_cast<std::uint32_t>(result.conic_weights.release())};
  return result_view.data();
}
}

extern "C" __attribute__((export_name("native_path_stroke_round")))
const std::uint32_t* native_path_stroke_round(const florr::client::render::NativePoint* points,
    std::uint32_t point_count, const std::uint8_t* verbs, std::uint32_t verb_count, float width) {
  return publish_path(florr::client::render::stroke_path_round(
      {points, point_count, verbs, verb_count}, width));
}

extern "C" __attribute__((export_name("native_path_stroke_round_flattened")))
const std::uint32_t* native_path_stroke_round_flattened(const florr::client::render::NativePoint* points,
    std::uint32_t point_count, const std::uint8_t* verbs, std::uint32_t verb_count, float width) {
  const auto stroke = florr::client::render::stroke_path_round({points, point_count, verbs, verb_count}, width);
  return publish_path(florr::client::render::flatten_path_quadratics(stroke));
}
