// Riverfold: how the mouse moves the camera.
#include "rvui/mouse.h"
#include <algorithm>
#include <cmath>

namespace rvui {

Pull PullOf(const Steering &s, MouseButton button) { return (button == MouseButton::Middle) == s.middle ? Pull::Turn : Pull::Move; }

Speeds SpeedsOf(const Steering &s)
{
	auto part = [](int32_t v) { return std::clamp(v, Steering::SLOWEST, Steering::FASTEST) / 100.0; };
	Speeds out{part(s.move), part(s.turn), part(s.turn), part(s.wheel)};
	if (s.tilt_back) out.tilt = -out.tilt;
	if (s.wheel_back) out.wheel = -out.wheel;
	return out;
}

Vec2 EdgeScroll::Step(double seconds, const Steering &s, double x, double y, double width, double height, bool full, bool busy)
{
	constexpr double WAIT = 0.12, GROWS = 0.25; // Seconds: who only passes the edge on the way to a button sees nothing move.
	const double band = std::max(2.0, height * 0.008);
	/* On one screen the mouse stops at the last point. In a window it can leave: then nothing moves. */
	const bool on = s.edge == Steering::Edge::Always || (s.edge == Steering::Edge::Full && full);
	if (!on || busy || width < 1 || height < 1 || !(x >= 0 && y >= 0 && x <= width && y <= height)) { this->waited = 0; return {}; }
	Vec2 push{x <= band ? -1.0 : x >= width - 1 - band ? 1.0 : 0.0, y <= band ? 1.0 : y >= height - 1 - band ? -1.0 : 0.0};
	if (push.x == 0 && push.y == 0) { this->waited = 0; return {}; }
	/* Near a corner: at a slant, so that it is easy to find. */
	const double corner = height * 0.06;
	if (push.x != 0 && push.y == 0) push.y = y < corner ? 1 : y > height - corner ? -1 : 0;
	else if (push.y != 0 && push.x == 0) push.x = x < corner ? -1 : x > width - corner ? 1 : 0;
	if (push.x != 0 && push.y != 0) push = push * std::sqrt(0.5);
	this->waited += std::clamp(seconds, 0.0, 0.1);
	return push * std::clamp((this->waited - WAIT) / GROWS, 0.0, 1.0);
}

} // namespace rvui
