// Riverfold: parts of the great works that towns ask for: market hall, theatre, stadium and park. Each part exists once for each world. See great.h.
#include "kit.h"
#include "rvart/great.h"

namespace rv::art {

namespace {

using namespace colour;

enum World : int { Mild, North, Dry, Wet, Toy }; ///< As WorldOf.

/** What a world builds with. */
struct Manner {
	int world;
	/* The walls take the colour of the instance, so that each work has its own. */
	Paint wall, second, trim, base, roof, ridge, accent, frame;
};
Manner MannerOf(int world)
{
	const Paint granite = Made(Surface::Stone, 0x9B968E, .9);
	switch (world) {
		case North: return {North, Made(Surface::Wood, 0xFFFFFF, .85, true), Made(Surface::Wood, 0xE6DEDA, .85, true), Made(Surface::Plain, 0xF6F0E2, .6), granite, Made(Surface::Wood, 0x6A6E70, .85), Made(Surface::Metal, 0x3E5C58, .5), Made(Surface::Plain, 0x2F5F73, .5), Made(Surface::Wood, 0xC08D58, .8)};
		case Dry: return {Dry, Made(Surface::Plaster, 0xFFFFFF, .95, true), Made(Surface::Plaster, 0xF1E6DA, .95, true), Made(Surface::Plaster, 0xF8EFDC, .9), Made(Surface::Stone, 0xC9A474, .92), Made(Surface::Tile, 0x3C98A6, .45), Made(Surface::Metal, 0xE0AC45, .3), Made(Surface::Tile, 0x2C6F9E, .45), Made(Surface::Wood, 0x7A5236, .8)};
		case Wet: return {Wet, Made(Surface::Wood, 0xFFFFFF, .85, true), Made(Surface::Wood, 0xEDEAE4, .85, true), Made(Surface::Wood, 0xF5EBD2, .75), Made(Surface::Stone, 0x8E8676, .92), Made(Surface::Wood, 0xB08F55, .97), Made(Surface::Wood, 0x7E6138, .95), Made(Surface::Plain, 0xD8703F, .6), Made(Surface::Wood, 0x7A5236, .8)};
		case Toy: return {Toy, Made(Surface::Plain, 0xF7B9CB, .42), Made(Surface::Plain, 0xFBE3C0, .42), Made(Surface::Plain, 0xFFFDF6, .4), Made(Surface::Plain, 0x7CC6D6, .42), Made(Surface::Plain, 0xE9536F, .42), Made(Surface::Plain, 0xF7C948, .4), Made(Surface::Plain, 0x4CB08A, .42), Made(Surface::Plain, 0x5B8BD9, .42)};
		default: return {Mild, Made(Surface::Brick, 0xFFFFFF, .9, true), PaleBrick, Limestone, Made(Surface::Stone, 0xD3C4AA, .9), Slate, Made(Surface::Metal, 0x5FA593, .5), Made(Surface::Metal, 0x2F6B5E, .5), Made(Surface::Metal, 0x2F5A52, .5)};
	}
}
const Paint Dark = Made(Surface::Plain, 0x2A2420, .95), Pane = Made(Surface::Glass, 0x35525F, .08), Glow = Light;
Paint Sweet(int i) { constexpr uint32_t ALL[] = {0xF7B9CB, 0xFBE3C0, 0x9ED8C6, 0xF9D77E, 0xB7C8F2, 0xF4A48C}; return Made(Surface::Plain, ALL[(i % 6 + 6) % 6], .42); }

using Height = SafeFunction<double(double)>;

/** A wall before x = 0, up to `top`. */
void Skin(Shape &s, const Manner &m, double y0, double y1, double z0, const Height &top, Random &r)
{
	/* Closed behind, in strips, so that a gable may have any line. */
	const int strips = std::max(1, static_cast<int>(std::ceil((y1 - y0) / .5)));
	for (int i = 0; i < strips; i++) {
		const double a = y0 + (y1 - y0) * i / strips, b = y0 + (y1 - y0) * (i + 1) / strips;
		s.Quad({0, a, z0}, {0, b, z0}, {0, b, top(b)}, {0, a, top(a)}, m.wall.Times(.82));
		s.Quad({-.4, b, z0}, {-.4, a, z0}, {-.4, a, top(a)}, {-.4, b, top(b)}, Dark);
	}
	if (m.world == North) { // Boards that stand, with a lath over each joint.
		const int n = std::max(1, static_cast<int>(std::lround((y1 - y0) / .32))); const double w = (y1 - y0) / n;
		for (int i = 0; i < n; i++) {
			const double a = y0 + i * w, b = a + w, high = std::min(top(a), top(b));
			if (high - z0 < .1) continue;
			s.Box({-.02, a + .005, z0}, {.03, b - .005, high}, Vary(i % 2 == 0 ? m.wall : m.second, r, .06), .006);
			s.Box({.0, b - .03, z0}, {.06, b + .03, std::max(z0 + .05, high - .02)}, Vary(m.wall, r, .05), .006);
		}
		return;
	}
	/* Everything else lies in rows. */
	const double tall = m.world == Wet ? .24 : m.world == Toy ? 1.0 : m.world == Dry ? 1.6 : .25, wide = m.world == Wet ? 6 : m.world == Toy ? 1.5 : m.world == Dry ? 3 : .6, thick = m.world == Toy ? .10 : m.world == Dry ? .012 : .035;
	for (int row = 0;; row++) {
		const double z = z0 + row * tall; bool any = false;
		for (double y = y0 - (row % 2) * wide / 2; y < y1 - .01; y += wide) {
			double a = std::max(y, y0), b = std::min(y + wide, y1);
			while (b - a > .1 && top(a) < z + .12) a += .08;
			while (b - a > .1 && top(b) < z + .12) b -= .08;
			if (b - a < .1) continue;
			any = true;
			const double high = std::min({z + tall, top(a), top(b)}) - z;
			if (high < .06) continue;
			const int cell = static_cast<int>(std::floor((y - y0) / wide + .5));
			const Paint p = m.world == Toy ? Sweet(cell * 2 + row * 3) : m.world == Mild ? (row % 12 == 11 ? m.second : m.wall) : row % 2 ? m.wall : m.second.Times(m.world == Dry ? 1.05 : 1);
			const Paint q = Vary(p, r, m.world == Toy ? .02 : m.world == Dry ? .03 : .08);
			if (m.world != Mild) { s.Box({-.03, a + .006, z + .005}, {thick, b - .006, z + high - .005}, q, m.world == Toy ? .06 : .01); continue; }
			/* Bricks are many: only the faces that can be seen. */
			const double e = thick, l = a + .006, u = b - .006, d = z + .005, h = z + high - .005;
			s.Quad({e, l, d}, {e, u, d}, {e, u, h}, {e, l, h}, q); s.Quad({0, l, h}, {e, l, h}, {e, u, h}, {0, u, h}, q); s.Quad({0, u, d}, {e, u, d}, {e, l, d}, {0, l, d}, q); s.Quad({e, u, d}, {0, u, d}, {0, u, h}, {e, u, h}, q); s.Quad({0, l, d}, {e, l, d}, {e, l, h}, {0, l, h}, q);
		}
		if (!any) break;
	}
}

/** Height of the arch above its spring, for a hole that is 2 wide, at u from -1 to 1. */
double Bow(int world, double u)
{
	u = std::min(1.0, std::abs(u));
	switch (world) {
		case North: return .42 * (1 - u);
		case Dry: return 1.22 * std::pow(1 - std::pow(u, 1.55), .62);
		case Wet: return .30 * std::sqrt(1 - u * u);
		default: return std::sqrt(1 - u * u);
	}
}

/** Window or hole with an arch, before the wall. `spring` is where its arch begins. `x` is the face of the wall. */
void Opening(Shape &s, const Manner &m, double y, double z0, double half, double spring, int bars, const Paint &inside, double x = .04, bool sill = true)
{
	const auto top = [&](double u) { return spring + half * Bow(m.world, u); };
	constexpr int N = 16;
	const double deep = m.world == Toy ? .10 : .05, rim = std::clamp(half * .13, .09, .34);
	for (int i = 0; i < N; i++) { const double a = -1 + 2.0 * i / N, b = -1 + 2.0 * (i + 1) / N; s.Quad({x + deep, y + a * half, z0}, {x + deep, y + b * half, z0}, {x + deep, y + b * half, top(b)}, {x + deep, y + a * half, top(a)}, inside); }
	/* Its frame of stone, wood or blocks. */
	const V3 up{1, 0, 0};
	for (double k : {-1.0, 1.0}) s.Box({x - .02, y + k * (half + rim / 2) - rim / 2, z0}, {x + deep + .10, y + k * (half + rim / 2) + rim / 2, spring}, m.trim, .02);
	for (int i = 0; i < N; i++) {
		const double a = -1 + 2.0 * i / N, b = -1 + 2.0 * (i + 1) / N;
		const V3 p{x + deep + .02, y + a * (half + rim / 2), top(a) + rim / 2 * (1 - std::abs(a))}, q{x + deep + .02, y + b * (half + rim / 2), top(b) + rim / 2 * (1 - std::abs(b))};
		s.Beam(p, q, up, .16, rim, m.world == Toy ? Sweet(i) : m.world == Mild && i % 2 ? m.second : m.trim, .012);
	}
	if (m.world != North && m.world != Wet) s.Box({x, y - rim * .55, top(0) - rim * .3}, {x + deep + .16, y + rim * .55, top(0) + rim * 1.25}, m.world == Dry ? m.accent : m.trim, .02);
	if (sill) s.Box({x - .02, y - half - rim * 1.4, z0 - .14}, {x + deep + .20, y + half + rim * 1.4, z0}, m.trim, .02);
	/* Bars. */
	const Paint bar = m.world == Mild ? m.frame : m.trim;
	const double thin = std::clamp(half * .03, .022, .06);
	for (int i = 1; i < bars; i++) { const double u = -1 + 2.0 * i / bars; s.Box({x + deep - .01, y + u * half - thin, z0}, {x + deep + .04, y + u * half + thin, top(u) - .02}, bar, .006); }
	const int rows = std::max(1, static_cast<int>(std::lround((spring - z0) / (2 * half / bars) / 1.3)));
	for (int i = 1; i <= rows; i++) { const double z = z0 + (spring - z0) * i / rows; s.Box({x + deep - .01, y - half, z - thin}, {x + deep + .035, y + half, z + thin}, bar, .006); }
}

/** A band along the wall, with what the world likes on it. */
void Band(Shape &s, const Manner &m, double y0, double y1, double z, double high, double out)
{
	s.Box({-.3, y0, z}, {out, y1, z + high}, m.trim, .02);
	const double step = m.world == Dry ? .5 : m.world == Toy ? .75 : m.world == Mild ? .5 : 1.0;
	const int n = std::max(1, static_cast<int>(std::lround((y1 - y0) / step))); const double w = (y1 - y0) / n;
	for (int i = 0; i < n; i++) {
		const double y = y0 + (i + .5) * w, mid = z + high / 2;
		switch (m.world) {
			case Mild: s.Box({out - .02, y - w * .22, z - .16}, {out - .02 + .0 + .02, y + w * .22, z + .02}, m.trim.Times(.94), .008); break;
			case North: s.Tri({out + .015, y - w * .4, z}, {out + .015, y, z - .26}, {out + .015, y + w * .4, z}, m.trim); s.Tri({out + .010, y + w * .4, z}, {out + .010, y, z - .26}, {out + .010, y - w * .4, z}, m.trim); break;
			case Dry: { const Placed turned(s, s.at.Moved({out, y, mid}).Rolled(Pi / 4)); const double q = std::min(high, w) * .32; s.Box({-.02, -q, -q}, {.025, q, q}, i % 2 ? m.accent : m.roof, .008); break; }
			case Wet: s.Bar({out - .01, y, mid}, {out + .03, y, mid}, high * .28, high * .28, 10, m.accent); break;
			default: s.Bar({out - .02, y, mid}, {out + .10, y, mid}, high * .30, high * .26, 14, Sweet(i)); break;
		}
	}
}

/** Lamp on a wall. */
void WallLight(Shape &s, const Manner &m, double y, double z)
{
	s.Bar({.0, y, z}, {.5, y, z + .1}, .025, .025, 6, m.world == Toy ? m.ridge : Iron);
	s.Lathe({.5, y, z - .42}, {{0, 0}, {.10, .04}, {.15, .34}}, 10, Glow);
	s.Lathe({.5, y, z - .10}, {{.19, 0}, {.12, .10}, {.03, .20}, {0, .24}}, 10, m.world == Toy ? m.ridge : Iron);
}

constexpr double HALF = GREAT_BAY_WIDE / 2, HIGH = GREAT_WALL;

/** 6 m of a wall of 8 m high, with a large opening below and small windows above. */
void Bay(Shape &s, const Manner &m, bool door)
{
	Random r(16000 + m.world);
	Skin(s, m, -HALF, HALF, .7, [](double) { return HIGH - .3; }, r);
	s.Box({-.4, -HALF, -.1}, {.16, HALF, .7}, m.base, .03);
	const double spring = m.world == North || m.world == Wet ? 4.2 : 3.35, half = 1.75;
	Opening(s, m, 0, door ? .05 : 1.0, half, spring, door ? 2 : 4, door ? Pane.Times(1.1) : Pane, .04, !door);
	if (door) {
		/* Two leaves with panels, and the light above them. */
		for (int k = 0; k < 2; k++) {
			const double a = k ? .03 : -half + .06, b = k ? half - .06 : -.03;
			s.Box({.06, a, .06}, {.16, b, 2.75}, m.accent, .02);
			for (double z : {.3, 1.55}) s.Box({.15, a + .2, z}, {.19, b - .2, z + (z < 1 ? .95 : .98)}, z < 1 ? m.accent.Times(1.15) : Pane, .02);
			s.Bar({.22, k ? a + .1 : b - .1, 1.1}, {.22, k ? a + .1 : b - .1, 1.6}, .02, .02, 8, Brass);
		}
		s.Box({.0, -half, 2.75}, {.24, half, 2.95}, m.trim, .02);
		s.Box({.0, -half - .5, -.1}, {1.1, half + .5, .06}, m.base.Times(1.08), .02);
		for (double k : {-1.0, 1.0}) WallLight(s, m, k * 2.45, 3.0);
	}
	/* Three small windows, or shutters. */
	Band(s, m, -HALF, HALF, 5.45, .26, .17);
	for (int i = 0; i < 3; i++) {
		const double y = (i - 1) * 1.6;
		if (m.world == Wet) { s.Box({.0, y - .52, 6.0}, {.08, y + .52, 7.35}, m.trim, .015); for (int k = 0; k < 9; k++) s.Beam({.10, y - .42, 6.12 + k * .135}, {.10, y + .42, 6.12 + k * .135}, {1, 0, .7}, .11, .02, m.accent, .004); }
		else Opening(s, m, y, 6.05, .46, 6.75, 2, Pane);
	}
	/* Half a pillar at each end; the next bay has the other half. */
	for (double k : {-1.0, 1.0}) {
		const double a = k > 0 ? HALF - .24 : -HALF, b = k > 0 ? HALF : -HALF + .24;
		s.Box({-.05, a, .0}, {.24, b, HIGH - .1}, m.world == Mild ? m.wall.Times(.92) : m.world == Toy ? m.frame : m.world == Wet ? m.frame : m.trim, .02);
		if (m.world == Mild) for (int i = 0; i < 6; i++) s.Box({-.04, a, .9 + i * 1.2}, {.27, b, 1.1 + i * 1.2}, m.trim, .015);
		s.Box({-.06, a - (k > 0 ? .05 : 0), -.02}, {.30, b + (k > 0 ? 0 : .05), .85}, m.base, .02);
	}
	Band(s, m, -HALF, HALF, HIGH - .36, .36, .34);
}

/** Pillar on a corner, with something on top. */
void Corner(Shape &s, const Manner &m)
{
	const Paint body = m.world == Mild ? m.trim : m.world == Toy ? m.frame : m.world == Wet ? m.frame : m.trim;
	s.Box({-.55, -.55, -.1}, {.42, .42, .9}, m.base, .04);
	s.Box({-.5, -.5, .9}, {.34, .34, HIGH}, body, .04);
	if (m.world == Mild || m.world == Dry) for (int i = 0; i < 6; i++) s.Box({-.5, -.5, 1.2 + i * 1.1}, {.39, .39, 1.75 + i * 1.1}, body.Times(1.05), .04);
	s.Box({-.6, -.6, HIGH - .4}, {.5, .5, HIGH + .1}, m.trim, .04);
	const V3 on{-.05, -.05, HIGH + .1};
	switch (m.world) {
		case North: s.Lathe(on, {{.35, 0}, {.30, .15}, {.10, .4}, {.16, .7}, {.05, 1.1}, {0, 1.5}}, 12, m.trim); break;
		case Dry: s.Lathe(on, {{.45, 0}, {.48, .2}, {.40, .55}, {.18, .85}, {.04, 1.05}, {0, 1.3}}, 18, m.roof); break;
		case Wet: s.Lathe(on, {{.30, 0}, {.12, .2}, {.28, .5}, {.10, .85}, {0, 1.1}}, 10, m.accent); break;
		case Toy: s.Blob(on + V3{0, 0, .5}, {.55, .55, .55}, 20, m.ridge); break;
		default: s.Lathe(on, {{.40, 0}, {.40, .2}, {.18, .35}, {.36, .7}, {.36, .9}, {.12, 1.25}, {0, 1.35}}, 18, m.trim); break;
	}
}

/** 6 m of the wall below the floor, 2 m high. z = 0 is its upper edge. */
void Foot(Shape &s, const Manner &m)
{
	Random r(16100 + m.world);
	s.Box({-.5, -HALF, -2}, {.10, HALF, 0}, m.base.Times(.8), .001);
	for (int row = 0; row < 4; row++) for (int i = 0; i < 6; i++) {
		const double a = std::max(-HALF, -HALF + (i - (row % 2) * .5) * 1.2), b = std::min(HALF, -HALF + (i + 1 - (row % 2) * .5) * 1.2);
		if (b - a > .1) s.Box({.0, a + .015, -2 + row * .5 + .015}, {.16, b - .015, -1.5 + row * .5 - .015}, m.world == Toy ? Sweet(i + row * 2) : Vary(m.base, r, .10), m.world == Toy ? .06 : .03);
	}
}

/* ---- Roofs. ---- */

/** Height of a roof over 16 m at x, above the wall. */
double Rise(int world, double x)
{
	const double u = std::min(1.0, std::abs(x) / GREAT_SPAN_HALF);
	switch (world) {
		case North: return 9.0 * (1 - u);
		case Dry: return 5.4 * std::sqrt(1 - u * u);
		case Wet: return 7.6 * std::pow(1 - u, 1.18);
		default: return 6.4 * std::sqrt(1 - u * u);
	}
}

/** 6 m of a roof, with its ridge along y. */
void Roof(Shape &s, const Manner &m)
{
	Random r(16200 + m.world);
	const double over = m.world == North ? .9 : m.world == Wet ? 1.5 : 0;
	const int N = m.world == Wet ? 9 : m.world == North ? 16 : 14;
	/* Places on one side, from the edge to the ridge. */
	std::vector<V3> line;
	if (over > 0) line.push_back({GREAT_SPAN_HALF + over, 0, -(m.world == North ? 1.0 : .75)});
	for (int i = 0; i <= N; i++) { const double t = static_cast<double>(i) / N, x = m.world == North || m.world == Wet ? GREAT_SPAN_HALF * (1 - t) : GREAT_SPAN_HALF * std::cos(t * Pi / 2); line.push_back({x, 0, Rise(m.world, x)}); }
	const int rows = static_cast<int>(line.size()) - 1, cols = m.world == North ? 15 : m.world == Wet ? 6 : m.world == Toy ? 4 : 10;
	for (double side : {-1.0, 1.0}) for (int i = 0; i < rows; i++) {
		const V3 a = line[i], b = line[i + 1], d = Norm(b - a), n = Norm(V3{-d.z, 0, d.x} * -1.0);
		const double thick = m.world == Wet ? .38 : m.world == North ? .10 : m.world == Toy ? .16 : .07;
		/* Glass over the middle in the mild world. */
		const bool glass = m.world == Mild && i >= 5;
		const V3 low = a + n * thick, high = b + n * (glass ? thick : .02);
		auto at = [&](V3 p, double y) { return V3{p.x * side, y, p.z}; };
		auto quad = [&](V3 p, V3 q, double y0, double y1, const Paint &c) { if (side > 0) s.Quad(at(p, y0), at(p, y1), at(q, y1), at(q, y0), c); else s.Quad(at(p, y1), at(p, y0), at(q, y0), at(q, y1), c); };
		for (int k = 0; k < cols; k++) {
			const double w = 2 * HALF / cols, y0 = -HALF + k * w, y1 = y0 + w;
			Paint p = m.roof;
			if (glass) p = Vary(Made(Surface::Glass, 0x7FA8B4, .1), r, .12);
			else if (m.world == Toy) p = k % 2 ? m.trim : m.roof;
			else if (m.world == Dry) p = i % 6 == 5 ? m.accent : Vary(m.trim, r, .03);
			else p = Vary(m.roof, r, m.world == Wet ? .10 : .13);
			quad(low, high, y0, y1, p);
			if (!glass) quad(a, low, y0, y1, p.Times(.75)); // The lower edge of the row.
		}
		quad(b, a, -HALF, HALF, Dark); // From below.
		if (glass) { for (int k = 0; k <= 6; k++) { const double y = -HALF + k * 1.0; s.Beam(at(low, std::clamp(y, -HALF + .03, HALF - .03)), at(high, std::clamp(y, -HALF + .03, HALF - .03)), {0, 1, 0}, .06, .10, m.frame, .008); } s.Beam(at(low, -HALF), at(low, HALF), {1, 0, 0}, .07, .10, m.frame, .008); }
		if (m.world == Toy && i % 3 == 1) for (int k = 0; k < 4; k++) { const V3 p = (a + b) * .5 + n * .1; s.Blob(at(p, -HALF + .75 + k * 1.5), {.26, .26, .26}, 12, k % 2 ? m.roof : m.ridge); }
		if (m.world == Dry && i % 3 == 0 && i > 0) s.Beam(at(a + n * .06, -HALF), at(a + n * .06, HALF), {1, 0, 0}, .16, .12, m.trim, .02);
	}
	/* Ribs, gutters and the ridge. */
	const double top = Rise(m.world, 0);
	if (m.world == Mild) {
		for (double y : {-HALF + .08, 0.0, HALF - .08}) { std::vector<V3> bow; for (int i = 0; i <= 32; i++) { const double t = Pi * i / 32; bow.push_back({(GREAT_SPAN_HALF + .1) * std::cos(t), y, 6.5 * std::sin(t)}); } s.Tube(bow, .10, .10, 8, m.frame); }
		s.Box({-1.1, -HALF, top + .02}, {1.1, HALF, top + .5}, m.frame, .03); s.Quad({-1.25, -HALF, top + .52}, {1.25, -HALF, top + .52}, {1.25, HALF, top + .52}, {-1.25, HALF, top + .52}, m.ridge);
		for (int i = 0; i < 8; i++) for (double k : {-1.0, 1.0}) s.Box({k * 1.08 - .04, -HALF + .12 + i * .75, top + .12}, {k * 1.08 + .05, -HALF + .63 + i * .75, top + .42}, Pane, .01);
		for (double k : {-1.0, 1.0}) s.Box({k * 8.1 - .16, -HALF, -.1}, {k * 8.1 + .16, HALF, .22}, m.ridge, .04);
	} else if (m.world == Wet) for (int i = 0; i < 6; i++) { const double y = -HALF + .5 + i; s.Beam({-.9, y, top - .4}, {.0, y, top + .5}, {0, 1, 0}, .14, .14, m.ridge, .02); s.Beam({.9, y, top - .4}, {.0, y, top + .5}, {0, 1, 0}, .14, .14, m.ridge, .02); }
	else if (m.world == North) {
		s.Beam({0, -HALF, top + .12}, {0, HALF, top + .12}, {1, 0, 0}, .4, .2, m.ridge, .03);
		/* One dormer on each side. */
		for (double k : {-1.0, 1.0}) {
			const Placed turned(s, s.at.Moved({k * 4.6, 0, Rise(North, 4.6) - .2}).Turned(k > 0 ? 0 : Pi));
			s.Box({-1.6, -1.0, -1.2}, {.6, 1.0, 1.5}, m.wall, .02); s.Box({.58, -.7, .1}, {.68, .7, 1.35}, m.trim, .02); s.Box({.66, -.55, .22}, {.70, .55, 1.22}, Pane, .01); s.Box({.68, -.04, .2}, {.73, .04, 1.25}, m.trim, .005);
			const V3 gable[] = {{0, -1.0, 1.5}, {0, 1.0, 1.5}, {0, 0, 2.5}}; s.Plate(gable, .4, .62, m.trim);
			for (double q : {-1.0, 1.0}) s.Beam({-2.2, q * .62, 2.02}, {.85, q * .62, 2.02}, {0, 1, -q * .85}, 1.75, .10, m.roof, .02);
		}
	} else if (m.world == Toy) for (int i = 0; i < 4; i++) s.Blob({0, -HALF + .75 + i * 1.5, top + .35}, {.45, .45, .45}, 14, m.ridge);
	else { // Dry: a small dome over each bay.
		s.Lathe({0, 0, top - .5}, {{2.1, 0}, {2.1, .9}, {2.25, .95}, {2.25, 1.1}}, 24, m.trim);
		s.Lathe({0, 0, top + .6}, {{2.05, 0}, {2.1, .3}, {1.95, .9}, {1.5, 1.6}, {.8, 2.15}, {.2, 2.4}, {.05, 2.6}, {.14, 2.8}, {0, 3.2}}, 24, m.roof);
		for (int i = 0; i < 12; i++) { const double t = Pi * (i + .5) / 6; s.Beam({2.12 * std::cos(t), 2.12 * std::sin(t), top - .1}, {2.12 * std::cos(t), 2.12 * std::sin(t), top + .3}, {-std::sin(t), std::cos(t), 0}, .30, .06, Dark, .01); }
	}
}

/** The great face at the end of a roof, 16 m wide. */
void Front(Shape &s, const Manner &m)
{
	Random r(16300 + m.world);
	const double W = GREAT_SPAN_HALF;
	const Height top = [&](double y) { return HIGH + Rise(m.world, y); };
	Skin(s, m, -W, W, .7, top, r);
	s.Box({-.4, -W, -.1}, {.2, W, .7}, m.base, .03);
	/* A fan of glass in the middle, over three doors. */
	const double half = m.world == Wet ? 4.6 : 4.7, spring = m.world == Dry ? 6.2 : m.world == North ? 9.4 : m.world == Wet ? 7.6 : 7.4;
	Opening(s, m, 0, 4.4, half, spring, 8, Pane, .05, false);
	for (int d = 0; d < 3; d++) {
		const double y = (d - 1) * 3.3;
		Opening(s, m, y, .05, 1.15, m.world == North || m.world == Wet ? 2.95 : 2.4, 2, Pane.Times(1.2), .05, false);
		for (int k = 0; k < 2; k++) { const double a = y + (k ? .03 : -1.1), b = y + (k ? 1.1 : -.03); s.Box({.07, a, .06}, {.17, b, 2.3}, m.accent, .02); s.Box({.16, a + .16, 1.1}, {.20, b - .16, 2.1}, Pane, .02); s.Bar({.23, k ? a + .08 : b - .08, .95}, {.23, k ? a + .08 : b - .08, 1.4}, .02, .02, 8, Brass); }
	}
	s.Box({.0, -5.4, -.1}, {1.4, 5.4, .06}, m.base.Times(1.08), .02);
	/* A canopy over the doors, and lamps. */
	const Paint hood = m.world == Mild ? m.frame : m.world == Dry ? m.accent : m.world == Toy ? m.ridge : m.roof;
	for (int i = 0; i < 12; i++) { const double y = -5.2 + i * 10.4 / 12; s.Beam({.05, y + .43, 4.35}, {2.0, y + .43, 3.95}, {0, 1, 0}, .85, .08, m.world == Toy && i % 2 ? m.trim : m.world == Mild ? (i % 2 ? hood : Made(Surface::Glass, 0x8FB4BC, .1)) : hood, .012); }
	s.Box({1.95, -5.25, 3.82}, {2.08, 5.25, 4.06}, m.trim, .02);
	for (double k : {-5.0, -1.7, 1.7, 5.0}) { s.Bar({1.9, k, 3.95}, {.1, k, 5.1}, .03, .03, 6, m.frame); s.Bar({1.9, k, .0}, {1.9, k, 3.9}, .09, .07, 12, m.frame); }
	/* Tall narrow windows at both sides. */
	for (double k : {-1.0, 1.0}) { Opening(s, m, k * 6.6, 1.4, .55, 3.9, 2, Pane); Opening(s, m, k * 6.6, 5.6, .5, 6.7, 2, Pane); WallLight(s, m, k * 5.55, 3.4); }
	/* The edge of the roof, thick, with an ornament on top. */
	constexpr int N = 28; const double grow = m.world == Wet || m.world == North ? 1.07 : 1.0;
	for (int i = 0; i < N; i++) {
		auto at = [&](int n) { const double y = m.world == North || m.world == Wet ? W * (-1 + 2.0 * n / N) : -W * std::cos(Pi * n / N); return V3{.14, y * grow, top(y) - (grow > 1.01 ? .55 * std::abs(y) / W : 0)}; };
		const Paint p = m.world == Toy ? Sweet(i) : m.world == Wet ? m.roof : m.trim;
		s.Beam(at(i), at(i + 1), {1, 0, 0}, .62, m.world == Wet ? .5 : .36, p, .02);
	}
	for (double k : {-1.0, 1.0}) s.Box({-.4, k > 0 ? W - .5 : -W, -.1}, {.4, k > 0 ? W : -W + .5, HIGH}, m.world == Toy ? m.frame : m.world == Wet ? m.frame : m.trim, .04);
	const double peak = top(0);
	switch (m.world) {
		case Mild: s.Lathe({.1, 0, peak + .1}, {{.7, 0}, {.7, .3}, {.35, .5}, {.55, 1.1}, {.55, 1.3}, {.15, 1.7}, {.05, 2.6}, {0, 3}}, 18, m.ridge); break;
		case North: for (double k : {-1.0, 1.0}) { s.Beam({.2, k * -.5, peak - .5}, {.2, k * 1.1, peak + 1.4}, {1, 0, 0}, .14, .30, m.trim, .02); s.Blob({.2, k * 1.15, peak + 1.5}, {.12, .26, .26}, 12, m.accent); } break;
		case Dry: s.Lathe({.1, 0, peak + .1}, {{.8, 0}, {.85, .3}, {.7, .9}, {.3, 1.4}, {.06, 1.7}, {0, 2.4}}, 20, m.roof); break;
		case Wet: s.Beam({.3, 0, peak - .8}, {1.2, 0, peak + 1.6}, {0, 1, 0}, .3, .3, m.accent, .04); s.Blob({1.25, 0, peak + 1.7}, {.3, .3, .3}, 12, m.trim); break;
		default: s.Bar({.1, 0, peak}, {.1, 0, peak + 2.0}, .10, .10, 12, m.trim); for (int i = 0; i < 5; i++) { const double t = Pi / 2 + 2 * Pi * i / 5; s.Blob({.1, .5 * std::cos(t), peak + 2.2 + .5 * std::sin(t)}, {.2, .42, .42}, 12, m.ridge); } break;
	}
	/* A board with the name. */
	s.Box({.0, -2.9, 4.45}, {.32, 2.9, 5.35}, m.accent, .04);
	s.Box({.30, -2.75, 4.58}, {.34, 2.75, 5.22}, m.accent.Times(.75), .02);
	for (int i = 0; i < 11; i++) { const double y = -2.35 + i * .47; if (i != 5) s.Box({.33, y - .13, 4.70}, {.38, y + .13, i % 3 ? 5.08 : 5.12}, Brass, .02); }
}

/** A tower of 5 x 5 m and 26 m high. Clocks go on it at GREAT_CLOCK. */
void Tower(Shape &s, const Manner &m)
{
	constexpr double Q = 2.5, SHAFT = 17.5, ROOM = 21;
	for (int side = 0; side < 4; side++) {
		Random r(16400 + m.world * 8 + side);
		const Placed placed(s, s.at.Turned(side * Pi / 2).Moved({Q, 0, 0}));
		Skin(s, m, -Q, Q, .7, [](double) { return SHAFT; }, r);
		s.Box({-.4, -Q + .4, -.1}, {.2, Q + .2, .8}, m.base, .03);
		for (double z : {2.0, 6.0, 10.0}) Opening(s, m, 0, z, .55, z + 2.0, 2, Pane);
		for (double z : {5.0, 9.4, 13.4}) Band(s, m, -Q, Q, z, .24, .18);
		s.Box({-.3, Q - .5, .8}, {.22, Q + .22, SHAFT}, m.world == Toy ? m.frame : m.world == Wet ? m.frame : m.trim, .04);
		s.Bar({.0, 0, GREAT_CLOCK}, {.14, 0, GREAT_CLOCK}, 1.35, 1.35, 28, m.trim);
		s.Box({-.6, -Q + .6, SHAFT}, {.55, Q + .55, SHAFT + .4}, m.trim, .05);
		/* The room of the bells is open. */
		s.Box({-.7, Q - .7, SHAFT + .4}, {.0, Q, ROOM}, m.world == Mild ? m.wall : m.world == North ? m.wall : m.world == Toy ? Sweet(side) : m.trim, .04);
		Opening(s, m, 0, SHAFT + .6, 1.35, m.world == Dry ? 19.0 : 19.2, 1, Dark, -.25, false);
		s.Box({-.3, -Q + .3, ROOM - .35}, {.35, Q + .35, ROOM + .05}, m.trim, .04);
		for (int i = 0; i < 6; i++) s.Bar({.35, -2.4 + i * .96, SHAFT + .4}, {.35, -2.4 + i * .96, SHAFT + 1.2}, .05, .05, 6, m.frame);
		s.Box({.29, -Q - .29, SHAFT + 1.16}, {.41, Q + .41, SHAFT + 1.27}, m.frame, .02);
	}
	/* Its roof. */
	auto cone = [&](double z, double w0, double w1, double high, int rows, const Paint &p) {
		Random r(16450 + m.world);
		for (int side = 0; side < 4; side++) { const Placed placed(s, s.at.Turned(side * Pi / 2)); for (int i = 0; i < rows; i++) { const double t0 = static_cast<double>(i) / rows, t1 = static_cast<double>(i + 1) / rows, a = w0 + (w1 - w0) * t0 + .07, b = w0 + (w1 - w0) * t1; s.Quad({a, -a, z + high * t0}, {a, a, z + high * t0}, {b, b, z + high * t1}, {b, -b, z + high * t1}, m.world == Toy && i % 2 ? m.trim : Vary(p, r, .06)); s.Quad({a - .07, -a + .07, z + high * t0}, {a - .07, a - .07, z + high * t0}, {a, a, z + high * t0}, {a, -a, z + high * t0}, p.Times(.7)); } }
	};
	s.Box({-Q, -Q, ROOM - .1}, {Q, Q, ROOM + .02}, m.trim, .01);
	switch (m.world) {
		case North: cone(ROOM, 3.1, 1.5, 1.6, 6, m.roof); s.Box({-1.3, -1.3, ROOM + 1.5}, {1.3, 1.3, ROOM + 2.9}, m.wall, .03); cone(ROOM + 2.9, 1.8, .06, 5.0, 14, m.roof); s.Bar({0, 0, ROOM + 7.7}, {0, 0, ROOM + 9.2}, .05, .03, 8, Brass); break;
		case Dry: s.Lathe({0, 0, ROOM}, {{2.5, 0}, {2.5, .7}, {2.65, .8}, {2.65, 1.0}}, 24, m.trim); s.Lathe({0, 0, ROOM + .95}, {{2.4, 0}, {2.5, .5}, {2.3, 1.3}, {1.7, 2.3}, {.9, 3.0}, {.25, 3.4}, {.06, 3.7}, {.2, 4.0}, {.05, 4.3}, {0, 5.0}}, 28, m.roof); break;
		case Wet: cone(ROOM, 3.7, 1.7, 1.9, 4, m.roof); s.Box({-1.4, -1.4, ROOM + 1.6}, {1.4, 1.4, ROOM + 2.8}, m.trim, .03); cone(ROOM + 2.7, 2.5, .15, 3.1, 5, m.roof); s.Lathe({0, 0, ROOM + 5.7}, {{.3, 0}, {.1, .3}, {.25, .6}, {0, 1.3}}, 10, m.accent); break;
		case Toy: cone(ROOM, 3.1, .15, 5.6, 7, m.roof); s.Blob({0, 0, ROOM + 6.0}, {.65, .65, .65}, 18, m.ridge); break;
		default: cone(ROOM, 2.9, 1.5, 1.7, 6, m.ridge); s.Lathe({0, 0, ROOM + 1.6}, {{1.35, 0}, {1.35, 1.6}, {1.6, 1.7}, {1.6, 1.85}}, 8, m.trim); cone(ROOM + 3.4, 1.3, .05, 3.6, 8, m.ridge); s.Bar({0, 0, ROOM + 6.9}, {0, 0, ROOM + 8.6}, .05, .03, 8, Brass); s.Blob({0, 0, ROOM + 7.6}, {.2, .2, .2}, 12, Brass); break;
	}
}

/** A round roof in rows and sectors. */
struct Cut { double r, z; };
void Round(Shape &s, const Manner &m, std::span<const Cut> cut, int sectors, const SafeFunction<Paint(int row, int sector)> &paint, V3 mid = {})
{
	auto at = [&](const Cut &c, int k) { const double t = 2 * Pi * k / sectors; return mid + V3{c.r * std::cos(t), c.r * std::sin(t), c.z}; };
	for (size_t i = 0; i + 1 < cut.size(); i++) for (int k = 0; k < sectors; k++) {
		const Paint p = paint(static_cast<int>(i), k);
		const V3 a = at(cut[i], k), b = at(cut[i], k + 1), c = at(cut[i + 1], k + 1), d = at(cut[i + 1], k);
		if (cut[i + 1].r < 1e-6) s.Tri(a, b, d, p); else s.Quad(a, b, c, d, p);
	}
	(void)m;
}
std::vector<Cut> DomeOf(int world, double R)
{
	switch (world) {
		case North: return {{R * 1.12, -.3}, {R * .95, .25 * R}, {R * .55, .72 * R}, {R * .5, .74 * R}, {R * .5, .98 * R}, {R * .64, .95 * R}, {R * .32, 1.4 * R}, {0, 2.0 * R}};
		case Wet: return {{R * 1.25, -.7}, {R * .95, .22 * R}, {R * .60, .55 * R}, {R * .55, .56 * R}, {R * .55, .72 * R}, {R * .74, .66 * R}, {R * .40, .95 * R}, {R * .12, 1.35 * R}, {0, 1.45 * R}};
		case Toy: return {{R * 1.10, -.35}, {R * 1.02, .15 * R}, {R * .72, .45 * R}, {R * .45, .75 * R}, {R * .22, 1.12 * R}, {R * .05, 1.5 * R}, {0, 1.52 * R}};
		case Dry: { std::vector<Cut> out; for (int i = 0; i <= 11; i++) { const double t = i / 11.0; out.push_back({R * std::pow(std::cos(t * Pi / 2), .72) * (1 + .06 * std::sin(t * Pi)), R * (1.12 * std::sin(t * Pi / 2))}); } out.back().r = 0; return out; }
		default: { std::vector<Cut> out; for (int i = 0; i <= 10; i++) { const double t = i / 10.0; out.push_back({R * std::cos(t * Pi / 2 * .93), R * .92 * std::sin(t * Pi / 2 * .93)}); } return out; }
	}
}
void DomeRoof(Shape &s, const Manner &m, double R, double z, int sectors, double flat = 1)
{
	Random r(16500 + m.world);
	std::vector<Cut> cut = DomeOf(m.world, R);
	for (Cut &c : cut) c.z *= flat;
	const V3 mid{0, 0, z};
	Round(s, m, cut, sectors, [&](int row, int k) -> Paint {
		if (m.world == Toy) return k % 4 < 2 ? m.roof : m.trim;
		if (m.world == Dry) return row == 0 ? m.accent : row == 1 ? m.trim : (k + row) % 6 == 0 ? Vary(m.accent, r, .04) : Vary(m.roof, r, .06);
		if (m.world == Mild) return k % 4 == 1 && row > 1 && row < 8 ? Made(Surface::Glass, 0x5E8C99, .1) : Vary(m.ridge, r, .04);
		if (row == 3) return m.trim;
		return Vary(m.roof, r, .10);
	}, mid);
	/* Closed from below where it hangs over. */
	for (int k = 0; k < sectors; k++) { const double a = 2 * Pi * k / sectors, b = 2 * Pi * (k + 1) / sectors; s.Tri(mid + V3{0, 0, cut[0].z + .3}, mid + V3{cut[0].r * std::cos(b), cut[0].r * std::sin(b), cut[0].z}, mid + V3{cut[0].r * std::cos(a), cut[0].r * std::sin(a), cut[0].z}, m.frame.Times(.6)); }
	/* Ribs. */
	if (m.world != Wet) for (int k = 0; k < 8; k++) {
		const double t = 2 * Pi * k * (sectors / 8) / sectors; std::vector<V3> bow;
		for (const Cut &c : cut) if (c.r > R * .04) bow.push_back(mid + V3{(c.r + .03) * std::cos(t), (c.r + .03) * std::sin(t), c.z + .03});
		const Paint rib = m.world == Dry ? m.trim : m.world == Mild ? m.ridge.Times(1.15) : m.ridge;
		if (m.world == North) for (size_t i = 0; i + 1 < bow.size(); i++) s.Bar(bow[i], bow[i + 1], R * .018 + .02, R * .018 + .02, 8, rib); else s.Tube(bow, R * .018 + .02, R * .012 + .02, 8, rib); // Its line has sharp corners.
	}
	const double top = z + cut.back().z;
	switch (m.world) {
		case Mild: s.Lathe({0, 0, top - .1}, {{R * .15, 0}, {R * .15, R * .16}, {R * .18, R * .18}, {R * .10, R * .27}, {R * .02, R * .34}, {0, R * .55}}, 16, Brass); break;
		case Dry: s.Lathe({0, 0, top - .1}, {{R * .05, 0}, {R * .02, R * .08}, {R * .05, R * .14}, {R * .015, R * .2}, {0, R * .34}}, 14, Brass); break;
		case Toy: s.Bar({0, 0, top - .2}, {0, 0, top + R * .4}, .08, .06, 8, m.trim); { const V3 flag[] = {{0, 0, top + R * .4}, {0, R * .3, top + R * .3}, {0, 0, top + R * .2}}; s.Plate(flag, -.03, .03, m.ridge); } break;
		default: s.Lathe({0, 0, top - .3}, {{R * .04 + .05, 0}, {R * .015, .5}, {R * .05, .9}, {0, 1.5}}, 10, m.world == Wet ? m.accent : Brass); break;
	}
}

/** The crown of a hall: a ring of windows of 3 m high and 8 m radius, with a dome on it. */
void Crown(Shape &s, const Manner &m)
{
	const double R = GREAT_CROWN - .3;
	constexpr int N = 16;
	for (int i = 0; i < N; i++) {
		Random r(16550 + m.world);
		const double t = 2 * Pi * (i + .5) / N, in = R * std::cos(Pi / N), half = R * std::sin(Pi / N);
		const Placed placed(s, s.at.Turned(t).Moved({in, 0, 0}));
		Skin(s, m, -half, half, -1.2, [](double) { return 2.9; }, r);
		Opening(s, m, 0, .6, half * .55, 1.65, 2, i % 2 ? Pane : Pane.Times(1.2), .05);
		s.Box({-.2, half - .16, -1.2}, {.16, half + .1, 3}, m.world == Toy ? m.frame : m.trim, .02);
		s.Box({-.3, -half - .06, 2.75}, {.34, half + .06, 3.05}, m.trim, .03);
	}
	DomeRoof(s, m, R + .1, 3.05, 32);
}

/** A pavilion in a park, on eight posts. Its floor is 7 m wide on each side of its middle. */
void Pavilion(Shape &s, const Manner &m)
{
	constexpr double R = 6.4, FLOOR = .75, TOP = 4.6;
	const double a8 = Pi / 4;
	s.Lathe({0, 0, -.8}, {{7.0, 0}, {7.0, .8 + FLOOR - .15}, {7.15, .8 + FLOOR - .12}, {7.15, .8 + FLOOR}, {0, .8 + FLOOR + .01}}, 32, m.base);
	for (int i = 0; i < 8; i++) {
		const double t = a8 * i; const V3 p{R * std::cos(t), R * std::sin(t), FLOOR};
		const Paint post = m.world == Toy ? (i % 2 ? m.roof : m.trim) : m.world == Mild || m.world == Wet ? m.frame : m.trim;
		if (m.world == Dry) s.Lathe(p, {{.42, 0}, {.42, .3}, {.26, .45}, {.24, TOP - FLOOR - .7}, {.45, TOP - FLOOR - .3}, {.45, TOP - FLOOR}}, 16, post);
		else { s.Lathe(p, {{.30, 0}, {.30, .4}, {.16, .55}, {.14, TOP - FLOOR - .4}, {.28, TOP - FLOOR}}, 12, post); }
		const Placed side(s, s.at.Turned(t + a8 / 2).Moved({R * std::cos(a8 / 2), 0, 0})); const double half = R * std::sin(a8 / 2);
		s.Box({-.18, -half, TOP - .1}, {.22, half, TOP + .35}, m.trim, .03);
		/* Between the posts an arch, and a railing, open at the front and at the back. */
		for (int k = 0; k < 10; k++) { const double u = -1 + .2 * k, v = u + .2; s.Beam({0, u * half, TOP - .1 - .9 * u * u}, {0, v * half, TOP - .1 - .9 * v * v}, {1, 0, 0}, .10, .14, m.world == Mild ? m.frame : m.accent, .01); }
		if (i % 4 != 3) { s.Box({-.05, -half, FLOOR + .9}, {.05, half, FLOOR + 1.0}, m.trim, .02); for (int k = 0; k < 9; k++) s.Bar({0, -half + (k + .5) * 2 * half / 9, FLOOR}, {0, -half + (k + .5) * 2 * half / 9, FLOOR + .92}, .03, .03, 6, m.trim); }
		else for (int k = 0; k < 3; k++) s.Box({.6 + k * .35, -1.6, -.6}, {1.0 + k * .35, 1.6, FLOOR - .2 - k * .25}, m.base.Times(1.06), .02);
		for (int k = 0; k < 2; k++) if (m.world == Toy) s.Blob({.15, (k - .5) * half, TOP + .12}, {.14, .2, .2}, 10, Glow);
	}
	DomeRoof(s, m, 6.9, TOP + .35, 32, .62);
	if (m.world == Toy) { // A roundabout: a middle pole and eight animals.
		s.Lathe({0, 0, FLOOR}, {{1.3, 0}, {1.3, .4}, {.8, .6}, {.8, 3.2}, {1.5, TOP - FLOOR}}, 20, m.ridge);
		for (int i = 0; i < 8; i++) {
			const Placed horse(s, s.at.Turned(a8 * (i + .5)).Moved({4.1, 0, FLOOR + 1.0 + .3 * (i % 2)}).Turned(Pi / 2)); const Paint p = Sweet(i);
			s.Bar({0, 0, -1.3}, {0, 0, 2.6}, .04, .04, 8, Brass); s.Blob({0, 0, .1}, {.72, .30, .34}, 14, p); s.Blob({.72, 0, .62}, {.26, .15, .20}, 10, p); s.Bar({.5, 0, .2}, {.7, 0, .7}, .2, .14, 10, p);
			for (double a : {-.45, .45}) for (double b : {-.15, .15}) s.Bar({a, b, -.05}, {a * 1.35, b, -.62}, .08, .06, 8, p);
			s.Box({-.22, -.32, .30}, {.22, .32, .46}, m.roof, .05); s.Blob({-.78, 0, .2}, {.2, .08, .28}, 8, m.ridge);
		}
	}
}

/** The gate of a park, 10 m wide with an opening of 5 m. Looks along x. */
void ParkGate(Shape &s, const Manner &m)
{
	for (double k : {-1.0, 1.0}) {
		for (double y : {3.0, 4.75}) {
			const double high = y < 4 ? 4.2 : 2.8, w = y < 4 ? .45 : .32;
			s.Box({-w, k * y - w, -.8}, {w, k * y + w, .5}, m.base, .04); s.Box({-w * .85, k * y - w * .85, .5}, {w * .85, k * y + w * .85, high}, m.world == Toy ? Sweet(y < 4 ? 0 : 3) : m.world == Dry ? m.wall : m.world == Wet ? m.frame : m.world == North ? m.wall : m.trim, .04);
			s.Box({-w * 1.1, k * y - w * 1.1, high}, {w * 1.1, k * y + w * 1.1, high + .22}, m.trim, .04);
			if (y < 4) { s.Lathe({0, k * y, high + .22}, {{.12, 0}, {.10, .2}, {.26, .3}, {.30, .75}}, 12, Glow); s.Lathe({0, k * y, high + .95}, {{.38, 0}, {.2, .22}, {.04, .4}, {0, .6}}, 12, m.world == Mild ? Iron : m.ridge); }
			else s.Blob({0, k * y, high + .5}, {.28, .28, .28}, 14, m.world == Dry ? m.roof : m.world == Toy ? m.ridge : m.trim);
		}
		/* A leaf that stands open, and bars beside it. */
		const Paint iron = m.world == Mild ? Iron : m.world == Toy ? m.frame : m.accent;
		for (int i = 0; i < 9; i++) { const double x = -.25 - i * .28, high = 2.3 + .5 * std::sin(i / 8.0 * Pi); s.Bar({x, k * 2.5, .12}, {x, k * 2.5, high}, .022, .022, 6, iron); s.Lathe({x, k * 2.5, high}, {{.05, 0}, {0, .18}}, 6, Brass); }
		for (double z : {.2, 1.1, 2.0}) s.Box({-2.55, k * 2.5 - .025, z}, {-.2, k * 2.5 + .025, z + .06}, iron, .006);
		for (int i = 0; i < 4; i++) s.Bar({0, k * (3.55 + i * .28), .1}, {0, k * (3.55 + i * .28), 2.5}, .022, .022, 6, iron);
		for (double z : {.3, 2.1}) s.Box({-.025, k > 0 ? 3.4 : -4.45, z}, {.025, k > 0 ? 4.45 : -3.4, z + .06}, iron, .006);
	}
	/* The bow above, with a wreath. */
	const double bow = m.world == North ? .9 : 1.5;
	auto at = [&](double u, double up) { return V3{0, 3.0 * u, 4.15 + up + bow * (m.world == North ? 1 - std::abs(u) : m.world == Wet ? 0.45 * (1 - u * u) : 1 - u * u)}; };
	const Paint over = m.world == Mild ? Iron : m.world == Toy ? m.roof : m.world == North ? m.trim : m.accent;
	for (int i = 0; i < 12; i++) { const double u = -1 + i / 6.0, v = u + 1 / 6.0; for (double up : {0.0, .7}) s.Beam(at(u, up), at(v, up), {1, 0, 0}, m.world == Mild ? .06 : .16, m.world == Mild ? .06 : .16, m.world == Toy && i % 2 ? m.trim : over, .01); s.Bar(at((u + v) / 2, 0), at((u + v) / 2, .7), .025, .025, 6, over); }
	s.Bar(V3{-.08, 0, 0} + at(0, .35), V3{.10, 0, 0} + at(0, .35), .55, .55, 24, m.accent); s.Bar(V3{.08, 0, 0} + at(0, .35), V3{.13, 0, 0} + at(0, .35), .42, .42, 24, m.trim);
	for (int i = 0; i < 7; i++) { const double t = 2 * Pi * i / 7; Leaf(s, at(0, .35) + V3{.15, .05 * std::cos(t), .05 * std::sin(t)}, {0, std::cos(t), std::sin(t)}, {1, 0, 0}, .34, .14, Green); }
}

/** 10 x 10 m of ground around a great work. */
void Ground(Shape &s, const Manner &m)
{
	Random r(16700 + m.world);
	constexpr int N = 10;
	s.Quad({-5, -5, .0}, {5, -5, .0}, {5, 5, .0}, {-5, 5, .0}, m.base.Times(.75));
	for (int i = 0; i < N; i++) for (int k = 0; k < N; k++) {
		const double x = -5 + i, y = -5 + k, gap = m.world == Wet && k % 2 ? .012 : .018;
		Paint p = m.world == Toy ? Sweet(i / 2 * 2 + k / 2 * 3 + 1) : (i % 5 == 0 || k % 5 == 0) ? m.trim.Times(m.world == North ? .72 : .85) : m.base;
		if (m.world == Wet) p = Made(Surface::Wood, 0x9E7B4F, .9);
		if (m.world == North && !(i % 5 == 0 || k % 5 == 0)) p = Made(Surface::Stone, 0xA9A59C, .92);
		if (m.world == Dry && i % 5 == 2 && k % 5 == 2) p = m.roof;
		if (m.world == Mild && !(i % 5 == 0 || k % 5 == 0)) p = Made(Surface::Stone, 0xC8A183, .92);
		s.Box({x + gap, y + gap, -.04}, {x + 1 - gap, y + 1 - gap, .035}, Vary(p, r, m.world == Toy ? .02 : .07), .01);
	}
}

/* ---- The stadium. ---- */

/** 6 m of a stand, or 15 degrees of its round corner. x = 0 is its edge at the field and it goes back to -GREAT_STAND. The middle of the corner lies at x = GREAT_TURN. */
void Stand(Shape &s, const Manner &m, bool round)
{
	Random r(16800 + m.world * 2 + (round ? 1 : 0));
	const double wedge = Pi / 24;
	auto at = [&](double back, double u, double z) { if (!round) return V3{-back, u * HALF, z}; const double R = GREAT_TURN + back; return V3{GREAT_TURN - R * std::cos(u * wedge), R * std::sin(u * wedge), z}; };
	auto wide = [&](double back) { return round ? (GREAT_TURN + back) * 2 * wedge : 2 * HALF; };
	/* A solid part between two depths and heights, over the whole width. */
	auto slab = [&](double b0, double b1, double z0, double z1, const Paint &p, double u0 = -1, double u1 = 1) {
		const V3 a = at(b0, u0, 0), b = at(b0, u1, 0), c = at(b1, u1, 0), d = at(b1, u0, 0), l{0, 0, z0}, h{0, 0, z1};
		s.Quad(a + h, b + h, c + h, d + h, p); s.Quad(a + l, b + l, b + h, a + h, p); s.Quad(c + l, d + l, d + h, c + h, p); s.Quad(d + l, a + l, a + h, d + h, p.Times(.9)); s.Quad(b + l, c + l, c + h, b + h, p.Times(.9)); s.Quad(d + l, c + l, b + l, a + l, p.Times(.6));
	};
	const Paint seat = Made(Surface::Plain, 0xFFFFFF, .5, true), step = m.world == North || m.world == Wet ? Made(Surface::Wood, 0xB98F62, .85) : Made(Surface::Stone, 0xD9D0C0, .9);
	/* Low wall with boards at the field. */
	slab(0, .25, -.1, .95, White);
	for (int i = 0; i < 2; i++) { const V3 a = at(-.02, i - .97, .12), b = at(-.02, i - .03, .12), up{0, 0, .7}; s.Quad(a, b, b + up, a + up, i == 0 ? seat : Made(Surface::Plain, m.world == Toy ? 0xF7C948 : 0xF6D36B, .5)); }
	/* Two tiers with a walkway between them. */
	constexpr int ROWS = 19; double back = 1.4, z = .55;
	for (int i = 0; i < ROWS; i++) {
		if (i == 10) { slab(back, back + 1.4, z - .5, z, step.Times(.8)); back += 1.4; z += 1.1; slab(back - .12, back, z - 1.6, z + .5, m.trim); }
		slab(back, back + .82, std::max(-.1, z - 1.2), z, step.Times(.85 + .06 * (i % 2)));
		const double w = wide(back + .4); const int n = std::max(1, static_cast<int>(w / .56)); const bool stairs = !round && n > 6;
		for (int k = 0; k < n; k++) {
			const double u = -1 + (k + .5) * 2 / n;
			if (stairs && k == n / 2) { slab(back, back + .41, z, z + .24, step, u - .8 / n, u + .8 / n); continue; }
			const Paint p = r.Chance(.10) ? seat.Times(.84) : i % 7 == 3 ? Made(Surface::Plain, 0xF4EFE2, .5) : seat;
			const V3 f = at(back + .30, u, z + .38), x = Norm(at(0, u, 0) - at(1, u, 0)), y{-x.y, x.x, 0}; const Placed one(s, [&] { Frame q; q.o = s.at.At(f); q.x = s.at.Way(x); q.y = s.at.Way(y); q.z = s.at.z; return q; }());
			s.Box({-.24, -.21, 0}, {.20, .21, .05}, p, .015); s.Box({-.28, -.21, .02}, {-.22, .21, .44}, p, .015);
		}
		back += .82; z += .47;
	}
	const double top = z, end = GREAT_STAND;
	slab(back, end, top - .5, top - .3, step.Times(.9)); // The walk along the back.
	slab(end - .3, end, -.1, top + .8, m.trim.Times(.8));
	/* The roof: on posts at the back, far over the seats. */
	const double z0 = top + 4.0, z1 = top + 5.6, b0 = end + .9, b1 = 4.2;
	for (double u : {-1.0, 1.0}) {
		if (round && u > 0) continue;
		const double e = u * .985;
		s.Bar(at(end - .4, e, top - .5), at(end - .4, e, z0), .16, .13, 10, m.frame); s.Bar(at(back - 3.2, e, top - 2.6), at(back - 3.2, e, z0 + .4), .13, .11, 10, m.frame);
		s.Beam(at(b0 - .3, e, z0), at(b1, e, z1 - .12), at(0, 1, 0) - at(0, -1, 0), .18, .40, m.frame, .02); s.Bar(at(back - 3.2, e, top + 1.4), at(b1 + 4, e, z1 - .6), .08, .08, 8, m.frame);
		if (m.world == Mild || m.world == Toy) { s.Bar(at(end - .4, e, z0), at(end - .4, e, z0 + 4.2), .12, .08, 10, m.world == Toy ? m.ridge : m.trim); for (double to : {b1 + 1.0, b1 + 6.0}) s.Bar(at(end - .4, e, z0 + 4.0), at(to, e, z1 - .1), .03, .03, 6, m.trim); s.Blob(at(end - .4, e, z0 + 4.4), {.22, .22, .22}, 10, m.ridge); }
	}
	const int cols = m.world == Wet ? 3 : m.world == Dry ? 2 : 10, rows = m.world == Wet ? 6 : m.world == North ? 12 : m.world == Dry ? 6 : 1;
	for (int i = 0; i < rows; i++) for (int k = 0; k < cols; k++) {
		const double t0 = static_cast<double>(i) / rows, t1 = static_cast<double>(i + 1) / rows, u0 = -1 + 2.0 * k / cols, u1 = u0 + 2.0 / cols, lift = m.world == Wet ? .32 : m.world == North ? .09 : .06;
		/* Cloth hangs through between its ropes. */
		auto sag = [&](double t) { return m.world == Dry ? -1.1 * std::sin(t * Pi) : 0; };
		auto p = [&](double t, double u, double up) { return at(b0 + (b1 - b0) * t, u, z0 + (z1 - z0) * t + sag(t) + up); };
		const Paint c = m.world == Dry ? Made(Surface::Cloth, k ? 0xF7EBD2 : 0xE39A5B, .9) : m.world == Toy ? (k % 2 ? m.trim : m.roof) : m.world == Mild ? (k % 2 ? m.trim : seat) : Vary(m.roof, r, .1);
		s.Quad(p(t0, u0, lift), p(t0, u1, lift), p(t1, u1, .03), p(t1, u0, .03), c); s.Quad(p(t0, u1, 0), p(t0, u0, 0), p(t1, u0, 0), p(t1, u1, 0), c.Times(.7)); s.Quad(p(t0, u0, 0), p(t0, u1, 0), p(t0, u1, lift), p(t0, u0, lift), c.Times(.7));
	}
	/* The edge over the field, with points of cloth or wood, and lamps. */
	slab(b1 - .12, b1 + .02, z1 - .35, z1 + .25, m.world == Mild ? seat : m.trim);
	const int points = std::max(2, static_cast<int>(wide(b1) / .5));
	for (int k = 0; k < points; k++) { const double u0 = -1 + 2.0 * k / points, u1 = u0 + 2.0 / points; const V3 a = at(b1 - .13, u0, z1 - .35), b = at(b1 - .13, u1, z1 - .35), c = at(b1 - .13, (u0 + u1) / 2, z1 - .72); const Paint p = m.world == Toy ? Sweet(k) : m.world == Mild ? White : m.accent; const V3 off = Norm(at(0, 0, 0) - at(1, 0, 0)) * .006; s.Tri(a, c, b, p); s.Tri(a + off, b + off, c + off, p); }
	for (double u : round ? std::vector<double>{0} : std::vector<double>{-.5, .5}) { const V3 p = at(b1 + .5, u, z1 - .45); s.Box(p - V3{.2, .3, .1}, p + V3{.2, .3, .1}, Iron, .02); s.Box(p - V3{.16, .26, .13}, p + V3{.16, .26, -.09}, Glow, .01); }
}

/* ---- The park. ---- */

/** A lake of 30 x 20 m with a bank that rises .25 m. */
double Shoreline(double t) { return 1 + .10 * std::sin(2 * t + .7) + .07 * std::sin(3 * t + 2.1) + .03 * std::sin(7 * t); }
void Lake(Shape &s)
{
	Random r(16900);
	constexpr int N = 72;
	auto at = [](double t, double k, double z) { const double q = Shoreline(t) * k; return V3{9.2 * q * std::cos(t), 13.8 * q * std::sin(t), z}; };
	const Paint water = Made(Surface::Glass, 0x4F9FB2, .06), deep = Made(Surface::Glass, 0x35798F, .06), sand = Made(Surface::Plain, 0xCDB88A, .95), grass = Made(Surface::Leaf, 0x7DA64B, .9);
	for (int i = 0; i < N; i++) {
		const double a = 2 * Pi * i / N, b = 2 * Pi * (i + 1) / N;
		s.Tri({0, 0, .06}, at(a, .6, .06), at(b, .6, .06), deep); s.Quad(at(a, .6, .06), at(a, .94, .06), at(b, .94, .06), at(b, .6, .06), water);
		s.Quad(at(a, .94, .05), at(a, 1.0, .20), at(b, 1.0, .20), at(b, .94, .05), sand); s.Quad(at(a, 1.0, .20), at(a, 1.07, .26), at(b, 1.07, .26), at(b, 1.0, .20), grass); s.Quad(at(a, 1.07, .26), at(a, 1.17, -.5), at(b, 1.17, -.5), at(b, 1.07, .26), grass.Times(.9));
	}
	for (int i = 0; i < 46; i++) { const double t = r.In(0, 2 * Pi), size = r.In(.16, .5); const V3 p = at(t, r.In(.93, 1.02), .12); s.Blob(p, {size, size * r.In(.7, 1), size * .55}, 8, Vary(Made(Surface::Stone, 0xA8A090, .92), r, .15)); }
	for (int i = 0; i < 34; i++) { const double t = 2 * Pi * (i % 5) / 5 + r.Around(.16); const V3 p = at(t, r.In(.90, .99), .05); for (int k = 0; k < 9; k++) Leaf(s, p + V3{r.Around(.2), r.Around(.2), 0}, Norm({r.Around(.25), r.Around(.25), 1}), {r.Around(1), 1, 0}, r.In(.7, 1.4), .06, Vary(Green, r, .2)); }
	for (int i = 0; i < 26; i++) { const V3 p = at(r.In(3.4, 5.4), r.In(.55, .86), .075); const double q = r.In(.18, .34); s.Bar(p, p + V3{0, 0, .012}, q, q, 12, Vary(Green, r, .15)); if (i % 4 == 0) Bloom(s, p + V3{0, 0, .05}, {0, 0, 1}, .26, Made(Surface::Leaf, i % 8 ? 0xF3A8C0 : 0xFFF6E6, .7)); }
}

/** A bow of 14 m over the water along y, 2.6 m wide. */
void Bridge(Shape &s)
{
	const Paint paint = Made(Surface::Plain, 0xFFFFFF, .55, true), board = Made(Surface::Wood, 0xB08457, .85);
	auto z = [](double y) { return 1.7 * (1 - (y / 7) * (y / 7)); };
	for (int i = 0; i < 46; i++) { const double a = -7 + i * 14.0 / 46, b = a + .28; s.Beam({0, a, z(a) + .2}, {0, b, z(b) + .2}, {1, 0, 0}, 2.5, .08, board.Times(i % 3 ? 1 : .93), .008); }
	for (double x : {-1.25, 1.25}) {
		std::vector<V3> low, rail; for (int i = 0; i <= 24; i++) { const double y = -7 + i * 14.0 / 24; low.push_back({x, y, z(y) * .92 + .02}); rail.push_back({x, y, z(y) + 1.2}); }
		s.Tube(low, .14, .14, 8, paint); s.Tube(rail, .06, .06, 8, paint);
		for (int i = 0; i <= 14; i++) { const double y = -7 + i; s.Bar({x, y, z(y) + .1}, {x, y, z(y) + 1.2}, i % 7 ? .035 : .09, i % 7 ? .035 : .09, 8, paint); if (i < 14) s.Bar({x, y, z(y) + .3}, {x, y + 1, z(y + 1) + 1.1}, .022, .022, 6, paint); if (i % 7 == 0) s.Blob({x, y, z(y) + 1.3}, {.14, .14, .14}, 12, paint); }
	}
	for (double k : {-1.0, 1.0}) s.Box({-1.5, k * 7 - .5, -.8}, {1.5, k * 7 + .5, .24}, Limestone, .04);
}

} // namespace

void MakeGreat(Shape &s, int index)
{
	if (index == piece::GREAT_LAKE) return Lake(s);
	if (index == piece::GREAT_BRIDGE) return Bridge(s);
	const int at = index - piece::GREAT_BAY; const Manner m = MannerOf(at % GREAT_WORLDS);
	switch (piece::GREAT_BAY + at / GREAT_WORLDS * GREAT_WORLDS) {
		case piece::GREAT_BAY: Bay(s, m, false); break;
		case piece::GREAT_ENTRY: Bay(s, m, true); break;
		case piece::GREAT_PILLAR: Corner(s, m); break;
		case piece::GREAT_FOOT: Foot(s, m); break;
		case piece::GREAT_ROOF: Roof(s, m); break;
		case piece::GREAT_FACE: Front(s, m); break;
		case piece::GREAT_TOWER: Tower(s, m); break;
		case piece::GREAT_DOME: Crown(s, m); break;
		case piece::GREAT_SEATS: Stand(s, m, false); break;
		case piece::GREAT_SEATS_ROUND: Stand(s, m, true); break;
		case piece::GREAT_GATE: ParkGate(s, m); break;
		case piece::GREAT_PAVILION: Pavilion(s, m); break;
		default: Ground(s, m); break;
	}
}

} // namespace rv::art
