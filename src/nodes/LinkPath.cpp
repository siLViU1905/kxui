#include "LinkPath.h"

#include <algorithm>
#include <cmath>

namespace kxui::details
{
    float get_line_distance(Vec2 point, Vec2 from, Vec2 to)
    {
        const Vec2  delta{to - from};
        const Vec2  offset{point - from};
        const float squared{delta.x * delta.x + delta.y * delta.y};
        const float progress{squared > 0.f ? std::clamp((offset.x * delta.x + offset.y * delta.y) / squared, 0.f, 1.f) : 0.f};
        const Vec2  rest{offset - delta * progress};
        return std::hypot(rest.x, rest.y);
    }

    std::vector<Curve> make_link_path(Vec2 from, std::span<const Vec2> points, Vec2 to)
    {
        constexpr float kMaxReach{160.f};

        std::vector<Vec2> stops{from};
        stops.insert(stops.end(), points.begin(), points.end());
        stops.push_back(to);

        const auto isEnd{[&stops](size_t stop) { return stop == 0 || stop + 1 == stops.size(); }};
        // Leaves the output to the right and arrives at the input from the left, even when the input is further left. In
        // between, the link passes each point in the direction from the previous stop to the next one.
        const auto getDirection{[&](size_t stop)
        {
            if (isEnd(stop))
                return Vec2{1.f, 0.f};
            const Vec2  delta{stops[stop + 1] - stops[stop - 1]};
            const float length{std::hypot(delta.x, delta.y)};
            return length > 0.f ? delta * (1.f / length) : Vec2{1.f, 0.f};
        }};

        std::vector<Curve> path;
        for (size_t i{}; i + 1 < stops.size(); ++i)
        {
            const Vec2  delta{stops[i + 1] - stops[i]};
            const float distance{std::hypot(delta.x, delta.y)};
            const auto  getReach{[&](size_t stop) { return std::min(distance / (isEnd(stop) ? 2.f : 3.f), kMaxReach); }};
            path.push_back({
                stops[i], stops[i] + getDirection(i) * getReach(i), stops[i + 1] - getDirection(i + 1) * getReach(i + 1), stops[i + 1]
            });
        }
        return path;
    }

    std::optional<size_t> find_curve_at(std::span<const Curve> path, Vec2 position, float distance)
    {
        constexpr size_t kSamples{32};

        for (size_t i{}; i < path.size(); ++i)
        {
            const auto& curve{path[i]};
            Vec2        previous{curve[0]};
            for (size_t sample{1}; sample <= kSamples; ++sample)
            {
                const float progress{static_cast<float>(sample) / static_cast<float>(kSamples)};
                const Vec2  next{bezier_point(curve[0], curve[1], curve[2], curve[3], progress)};
                if (get_line_distance(position, previous, next) <= distance)
                    return i;
                previous = next;
            }
        }
        return std::nullopt;
    }
}
