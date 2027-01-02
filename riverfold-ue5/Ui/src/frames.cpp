// Riverfold: windows that open where the player left them.
#include "rvui/frames.h"
#include "rvui/follow.h"
#include "rv/safe.h"
#include <algorithm>
#include <cmath>
#include <sstream>

namespace rvui {

static constexpr double STEP = 32, LEAST_WIDE = 160, LEAST_HIGH = 80, FARTHEST = 20000;
/** The place of the window that follows the player, whatever it shows. */
static constexpr uint32_t FOLLOWS = 65535;
/** And that of the build bars, whichever is open. */
static constexpr uint32_t BARS = 65534;
static uint32_t KeyOf(const Ask &a) { return a.window >= Window::RailBar && a.window <= Window::LandBar ? BARS : uint32_t(a.window); }

Box Inside(Box b, const Screen &s)
{
	const double high = std::max(1.0, s.high - s.top - s.bottom), wide = std::max(1.0, s.wide);
	b.wide = std::clamp(std::isfinite(b.wide) ? b.wide : wide, std::min(LEAST_WIDE, wide), wide); b.high = std::clamp(std::isfinite(b.high) ? b.high : high, std::min(LEAST_HIGH, high), high);
	b.x = std::clamp(std::isfinite(b.x) ? b.x : 0, 0.0, wide - b.wide); b.y = std::clamp(std::isfinite(b.y) ? b.y : 0, s.top, s.top + high - b.high);
	return b;
}

Box Cling(Box b, const Screen &s, const std::vector<Box> &open, double near)
{
	/* The smallest step that puts one of its edges on another one. */
	auto best = [&](double from, double size, const std::vector<double> &lines) {
		double step = near + 1e-9;
		for (const double line : lines) for (const double off : {line - from, line - from - size}) if (std::abs(off) < std::abs(step)) step = off;
		return std::abs(step) <= near ? step : 0.0;
	};
	std::vector<double> across{0, s.wide}, down{s.top, s.high - s.bottom};
	for (const Box &o : open) {
		if (b.y < o.y + o.high + near && o.y < b.y + b.high + near) for (const double x : {o.x, o.x + o.wide, o.x - 8, o.x + o.wide + 8}) across.push_back(x);
		if (b.x < o.x + o.wide + near && o.x < b.x + b.wide + near) for (const double y : {o.y, o.y + o.high, o.y - 8, o.y + o.high + 8}) down.push_back(y);
	}
	b.x += best(b.x, b.wide, across); b.y += best(b.y, b.high, down);
	return b;
}
static bool Free(const Box &t, const std::vector<Box> &open) { return std::none_of(open.begin(), open.end(), [&](const Box &o) { return t.x < o.x + o.wide && o.x < t.x + t.wide && t.y < o.y + o.high && o.y < t.y + t.high; }); }
std::optional<Box> Beside(const Box &best, const Screen &s, const std::vector<Box> &open, double apart)
{
	if (Free(best, open)) return best;
	std::vector<double> across{best.x}, down{best.y};
	for (const Box &o : open) for (const double side : {-1.0, 1.0}) {
		across.push_back(side < 0 ? o.x - best.wide - apart : o.x + o.wide + apart);
		down.push_back(side < 0 ? o.y - best.high - apart : o.y + o.high + apart);
	}
	std::optional<Box> found;
	double near = 0;
	for (const double x : across) for (const double y : down) {
		const Box t{x, y, best.wide, best.high};
		const double far = std::hypot(x - best.x, y - best.y);
		if (x < 0 || x + t.wide > s.wide || y < s.top || y + t.high > s.high - s.bottom || (found && far >= near) || !Free(t, open)) continue;
		found = t; near = far;
	}
	return found;
}
/** How much of a box an area covers: the area is cut off at its four sides. */
static double Covered(const Box &b, std::vector<rv::Vec2> area)
{
	for (int side = 0; side < 4; side++) {
		const auto in = [&](rv::Vec2 p) { return side == 0 ? p.x - b.x : side == 1 ? b.x + b.wide - p.x : side == 2 ? p.y - b.y : b.y + b.high - p.y; };
		std::vector<rv::Vec2> left;
		for (size_t i = 0; i < area.size(); i++) {
			const rv::Vec2 p = area[i], q = area[(i + 1) % area.size()];
			const double a = in(p), c = in(q);
			if (a >= 0) left.push_back(p);
			if ((a >= 0) != (c >= 0)) left.push_back(p + (q - p) * (a / (a - c)));
		}
		area = std::move(left);
		if (area.size() < 3) return 0;
	}
	double twice = 0;
	for (size_t i = 0; i < area.size(); i++) twice += area[i].Cross(area[(i + 1) % area.size()]);
	return std::abs(twice) / 2;
}
Box BesideGround(Size words, rv::Vec2 mouse, const Screen &s, const std::vector<std::vector<rv::Vec2>> &grounds, const std::vector<Box> &taken, double apart)
{
	const double w = words.wide, h = words.high, low = s.high - s.bottom;
	if (!std::isfinite(mouse.x) || !std::isfinite(mouse.y)) mouse = {s.wide / 2, s.high / 2};
	/* Places that move along with the mouse, as the building does. Else the words would jump from place to place. */
	std::vector<double> across{mouse.x + apart * 2, mouse.x - w - apart * 2, apart, s.wide - w - apart}, down{mouse.y + apart * 2, mouse.y - h - apart * 2, s.top + apart, low - h - apart};
	for (int i = -6; i <= 6; i++) { across.push_back(mouse.x - w / 2 + i * s.wide / 12); down.push_back(mouse.y - h / 2 + i * s.high / 12); }
	for (const auto &g : grounds) {
		if (g.empty()) continue;
		const auto [left, right] = std::minmax_element(g.begin(), g.end(), [](rv::Vec2 a, rv::Vec2 b) { return a.x < b.x; });
		const auto [up, under] = std::minmax_element(g.begin(), g.end(), [](rv::Vec2 a, rv::Vec2 b) { return a.y < b.y; });
		across.insert(across.end(), {left->x - w - apart, right->x + apart}); down.insert(down.end(), {up->y - h - apart, under->y + apart});
	}
	for (const Box &o : taken) { across.insert(across.end(), {o.x - w - apart, o.x + o.wide + apart}); down.insert(down.end(), {o.y - h - apart, o.y + o.high + apart}); }
	const double diagonal = std::max(1.0, std::hypot(s.wide, s.high)), area = std::max(1.0, w * h);
	Box best{std::clamp(mouse.x + apart * 2, 0.0, std::max(0.0, s.wide - w)), std::clamp(mouse.y + apart * 2, s.top, std::max(s.top, low - h)), w, h};
	double least = 1e18;
	for (const double x : across) for (const double y : down) {
		const Box t{x, y, w, h};
		if (!(x >= 0 && x + w <= s.wide && y >= s.top && y + h <= low)) continue;
		double bad = std::hypot(mouse.x - std::clamp(mouse.x, x, x + w), mouse.y - std::clamp(mouse.y, y, y + h)) / diagonal;
		if (mouse.x > x - apart && mouse.x < x + w + apart && mouse.y > y - apart && mouse.y < y + h + apart) bad += 1; // Not under the mouse itself.
		if (bad >= least || !Free(t, taken)) continue;
		for (const auto &g : grounds) bad += 10 * Covered(t, g) / area;
		if (bad < least) { least = bad; best = t; }
	}
	return best;
}
Size Fitting(Size w, double usual, const Screen &s)
{
	const double wide = std::max(1.0, s.wide), high = std::max(1.0, s.high - s.top - s.bottom);
	return {std::clamp(std::isfinite(w.wide) ? w.wide : usual, std::min(std::max(300.0, usual * .62), wide), std::max(std::min(300.0, wide), std::min(usual * 1.8, wide))), std::clamp(std::isfinite(w.high) ? w.high : high, std::min(200.0, high), high)};
}

void Frames::Resize(const Ask &ask, Size size)
{
	const auto known = this->kept.find(KeyOf(ask));
	if (known != this->kept.end() && size.wide >= 1 && size.high >= 1 && size.wide <= FARTHEST && size.high <= FARTHEST) { known->second.wide = size.wide; known->second.high = size.high; }
}
bool Frames::Knows(const Ask &ask) const { return this->kept.contains(KeyOf(ask)) && (!ask.taste || ask.taste->frames); }
std::optional<Size> Frames::SizeOf(const Ask &ask) const
{
	if (!this->Knows(ask)) return {};
	const Spot &k = rv::ItemOf(this->kept, KeyOf(ask));
	return k.wide > 0 ? std::optional<Size>({k.wide, k.high}) : std::nullopt;
}

Box Frames::Where(const Ask &ask, Size usual, const Screen &s, const std::vector<Box> &open, bool is) const
{
	Box b{0, 0, usual.wide, usual.high};
	const bool follows = !Stands(ask.window);
	const auto known = this->kept.find(follows ? FOLLOWS : KeyOf(ask));
	const bool own = known != this->kept.end() && (!ask.taste || ask.taste->frames);
	const double low = s.top, middle = (s.top + s.high - s.bottom) / 2, bottom = s.high - s.bottom;
	if (own) {
		const Spot &k = known->second;
		if (const auto size = is ? std::nullopt : this->SizeOf(ask)) { b.wide = size->wide; b.high = size->high; }
		b.x = k.across < 0 ? k.x : k.across > 0 ? s.wide - b.wide - k.x : s.wide / 2 - b.wide / 2 + k.x;
		b.y = k.down < 0 ? low + k.y : k.down > 0 ? bottom - b.high - k.y : middle - b.high / 2 + k.y;
	} else { b.x = 24; b.y = low + 24; }
	b = Inside(b, s);
	/* Beside the others, where there is room: from the left to the right, in rows. Also when one that is pinned has the place of the window that follows. */
	if ((!own || follows) && !Free(b, open)) {
		std::vector<double> across{b.x}, down{b.y};
		for (const Box &o : open) { across.push_back(o.x + o.wide + 8); down.push_back(o.y + o.high + 8); }
		std::sort(across.begin(), across.end()); std::sort(down.begin(), down.end());
		for (double y : down) for (double x : across) {
			const Box t{x, y, b.wide, b.high};
			if (x + b.wide <= s.wide && y + b.high <= bottom && y >= low && Free(t, open)) return t;
		}
	}
	/* A second window of the same sort may not lie exactly on the first one. */
	auto covered = [&](const Box &t) { return std::any_of(open.begin(), open.end(), [&](const Box &o) { return std::abs(o.x - t.x) < STEP / 2 && std::abs(o.y - t.y) < STEP / 2; }); };
	const Box first = b;
	for (int i = 1; i < 60 && covered(b); i++) {
		b = Inside({first.x + STEP * (i % 12), first.y + STEP * (i % 12) - STEP * 3 * (i / 12), b.wide, b.high}, s);
		if (covered(b)) b = Inside({first.x - STEP * (i % 12), first.y - STEP * (i % 12) + STEP * 3 * (i / 12), b.wide, b.high}, s);
	}
	return b;
}

void Frames::Put(const Ask &ask, const Box &box, const Screen &s, bool sized)
{
	if (ask.window == Window::None || !std::isfinite(box.x + box.y + box.wide + box.high) || s.wide < 1 || s.high < 1) return;
	const Box b = Inside(box, s);
	Spot &k = this->kept[KeyOf(ask)];
	const double wide = k.wide, high = k.high;
	k = {};
	/* The nearest of the three: a window in the middle stays there. */
	auto side = [](double before, double after, int8_t &which, double &much) {
		const double off = (before - after) / 2;
		if (std::abs(off) <= std::min(before, after)) { which = 0; much = off; } else if (before < after) { which = -1; much = before; } else { which = 1; much = after; }
	};
	side(b.x, s.wide - b.x - b.wide, k.across, k.x);
	side(b.y - s.top, s.high - s.bottom - b.y - b.high, k.down, k.y);
	if (!Stands(ask.window)) this->kept[FOLLOWS] = k;
	if (sized) { k.wide = b.wide; k.high = b.high; } else { k.wide = wide; k.high = high; }
}

std::string Frames::Text() const
{
	std::string out;
	for (auto &[key, k] : this->kept) {
		out += "window " + std::to_string(key) + " " + std::to_string(k.across) + " " + std::to_string(k.down);
		for (double v : {k.x, k.y, k.wide, k.high}) out += " " + std::to_string(std::llround(v));
		out += "\n";
	}
	return out;
}
void Frames::Read(const std::string &text)
{
	this->kept.clear();
	std::istringstream all(text);
	for (std::string line; std::getline(all, line) && this->kept.size() < 1000;) {
		std::istringstream in(line);
		std::string word;
		long key = 0, across = 0, down = 0, v[4] = {};
		if (!(in >> word >> key >> across >> down >> v[0] >> v[1] >> v[2] >> v[3]) || word != "window" || key < 1 || key > 65535 || across < -1 || across > 1 || down < -1 || down > 1) continue;
		if (std::any_of(std::begin(v), std::end(v), [](long x) { return std::abs(double(x)) > FARTHEST; }) || (v[2] != 0) != (v[3] != 0) || v[2] < 0 || v[3] < 0) continue;
		this->kept[uint32_t(key)] = {int8_t(across), int8_t(down), double(v[0]), double(v[1]), double(v[2]), double(v[3])};
	}
}

} // namespace rvui
