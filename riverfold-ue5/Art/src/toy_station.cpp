// Riverfold: stations of the toy world: a castle of building blocks, and three glass globes. They stand where the town station and the glass hall stand elsewhere.
#include "hull.h"
#include "kit.h"
#include "rvart/station.h"

namespace rv::art {

namespace {

using colour::Brass, colour::Light;
const Paint Cream = Made(Surface::Plain, 0xFFFBF0, .4), Own = Made(Surface::Plain, 0xFFFFFF, .4, true), Dark = Made(Surface::Plain, 0x5A4632, .7), Clear = Made(Surface::Glass, 0x8FC7D8, .08);
constexpr double FLOOR = .15, DOWN = -.9;
/** Bright colours, so that those beside each other differ much. */
const Paint &Mixed(int i) { static const Paint all[] = {ToyPaint(0), ToyPaint(3), ToyPaint(1), ToyPaint(5), ToyPaint(2), ToyPaint(6), ToyPaint(4)}; return all[((i % 7) + 7) % 7]; }

/** Cone with a line of cream that winds around it, and a ball on top. */
void Hat(Shape &s, V3 at, double r, double high, const Paint &p, const Paint &ball)
{
	s.Lathe(at, {{r, -.10}, {r * 1.03, 0}, {r * .98, .08}, {.05, high}, {0, high + .01}}, 32, p);
	std::vector<V3> line;
	for (int i = 0; i <= 110; i++) { const double u = i / 110.0, a = u * 7 * Pi, q = r * .98 + (.05 - r * .98) * u; line.push_back(at + V3{q * std::cos(a), q * std::sin(a), .08 + (high - .08) * u}); }
	s.Tube(line, .085, .035, 7, Cream);
	s.Blob(at + V3{0, 0, high + .16}, {.24, .24, .24}, 18, ball);
}

/** Flag of the station on a stick. */
void Pennon(Shape &s, V3 at, double yaw)
{
	const Placed p(s, s.at.Moved(at).Turned(yaw));
	s.Bar({0, 0, 0}, {0, 0, 1.5}, .035, .03, 9, Cream);
	const V3 flag[] = {{0, .02, .75}, {0, .95, 1.1}, {0, .02, 1.45}};
	s.Plate(flag, -.012, .012, Own);
}

struct Gap { double y0, y1, z0, z1; };
/** Wall of blocks that looks along x, between y0 and y1. No block stands in a gap. */
void Blocks(Shape &s, double y0, double y1, double z0, int rows, double high, const std::vector<Gap> &gaps, int first, Random &r)
{
	const int count = std::max(1, static_cast<int>(std::lround((y1 - y0) / (high * 1.25))));
	const double w = (y1 - y0) / count;
	for (int k = 0; k < rows; k++) for (int i = 0; i < count; i++) {
		const double a = y0 + i * w, z = z0 + k * high;
		std::vector<std::pair<double, double>> parts{{a, a + w}};
		for (const Gap &g : gaps) if (z + high / 2 > g.z0 && z + high / 2 < g.z1) {
			std::vector<std::pair<double, double>> left;
			for (const auto &[p, q] : parts) { if (g.y0 <= p && g.y1 >= q) continue; if (g.y1 <= p || g.y0 >= q) { left.push_back({p, q}); continue; } if (g.y0 > p) left.push_back({p, g.y0}); if (g.y1 < q) left.push_back({g.y1, q}); }
			parts = left;
		}
		const int n = first + i + k * 3;
		for (const auto &[p, q] : parts) if (q - p > .04) s.Box({-.42, p + .006, z + .004}, {0, q - .006, z + high - .004}, Vary((i + k) % 4 == 3 ? Cream : Mixed(n), r, .03), .045);
		if (parts.size() == 1 && parts[0].second - parts[0].first > .7 && (i * 3 + k * 5 + first) % 4 == 0) ToyButton(s, FaceForward(Frame{}.Moved({.0, (parts[0].first + parts[0].second) / 2, z + high / 2})), high * .27, (i + k) % 4 == 3 ? Mixed(n + 2) : Cream, 18);
	}
}
/** Half a ring of wedges around an opening, as the bridge in a box of blocks. */
void Arch(Shape &s, double y, double z, double r, double thick, int parts, int first)
{
	for (int i = 0; i < parts; i++) {
		const double a = Pi * i / parts + .012, b = Pi * (i + 1) / parts - .012;
		const V3 o[] = {{0, y + r * std::cos(a), z + r * std::sin(a)}, {0, y + (r + thick) * std::cos(a), z + (r + thick) * std::sin(a)}, {0, y + (r + thick) * std::cos(b), z + (r + thick) * std::sin(b)}, {0, y + r * std::cos(b), z + r * std::sin(b)}};
		s.Plate(o, -.46, .07, i % 2 ? Cream : Mixed(first));
	}
}
/** What closes the corners between a round arch and the blocks beside it. */
void Corners(Shape &s, double y, double z, double r, double top, const Paint &p)
{
	constexpr int N = 10;
	for (int i = 0; i < N; i++) { const double a = Pi * i / N, b = Pi * (i + 1) / N; const V3 o[] = {{0, y + r * std::cos(b), z + r * std::sin(b)}, {0, y + r * std::cos(a), z + r * std::sin(a)}, {0, y + r * std::cos(a), top}, {0, y + r * std::cos(b), top}}; s.Plate(o, -.40, -.02, p); }
}
/** Window with a round top in a gap of blocks. */
void RoundWindow(Shape &s, double y, double z, double r, double high, int first)
{
	std::vector<V3> o{{0, y - r, z}, {0, y + r, z}};
	for (int i = 0; i <= 12; i++) o.push_back({0, y + r * std::cos(Pi * i / 12), z + high + r * std::sin(Pi * i / 12)});
	s.Plate(o, -.30, -.18, Clear);
	s.Box({-.24, y - .04, z}, {-.10, y + .04, z + high + r - .02}, Cream, .012); s.Box({-.24, y - r, z + high - .04}, {-.10, y + r, z + high + .04}, Cream, .012);
	Arch(s, y, z + high, r, .22, 7, first);
	for (double k : {-1.0, 1.0}) s.Box({-.44, y + k * (r + .11) - .11, z}, {.06, y + k * (r + .11) + .11, z + high}, Mixed(first), .03);
	s.Box({-.44, y - r - .30, z - .16}, {.16, y + r + .30, z}, Cream, .04);
}

/**
 * Castle of blocks: a gate with a clock in the middle, a hall on each side below a round roof, and two round towers. The platform lies on the side of -x.
 */
void BlockCastle(Shape &s)
{
	Random r(15201);
	constexpr double BACK = -3.7, FRONT = 2.5, MID = (BACK + FRONT) / 2, GATE = 3.3, WING = 8.1, B = .90;
	s.Box({BACK - .35, -11.45, DOWN}, {FRONT + .55, 11.45, FLOOR - .06}, Made(Surface::Plain, 0x5A8FE0, .45), .05);
	for (int i = 0; i < 18; i++) for (int k = 0; k < 5; k++) s.Box({BACK - .33 + k * 1.41, -11.43 + i * 1.27, FLOOR - .08}, {BACK - .33 + (k + 1) * 1.41 - .01, -11.43 + (i + 1) * 1.27 - .01, FLOOR}, (i + k) % 2 ? Cream : Made(Surface::Plain, 0xF9D8E2, .45), .01);

	/* The gate, with a way through it. */
	for (double k : {-1.0, 1.0}) {
		const Placed p(s, s.at.Moved({k > 0 ? FRONT : BACK, 0, 0}).Turned(k > 0 ? 0 : Pi));
		constexpr double ARCH = 1.50, RISE = 1.95; // Half its width, and where the round part begins.
		Blocks(s, -GATE, GATE, FLOOR, 7, B, {{-ARCH - .30, ARCH + .30, 0, FLOOR + 4 * B}}, k > 0 ? 0 : 4, r);
		for (double q : {-1.0, 1.0}) for (int i = 0; i < 3; i++) s.Box({-.46, q * (ARCH + .17) - .17, FLOOR + i * (RISE - FLOOR) / 3 + .004}, {.07, q * (ARCH + .17) + .17, FLOOR + (i + 1) * (RISE - FLOOR) / 3 - .004}, i % 2 ? Cream : Mixed(0), .03);
		Arch(s, 0, RISE, ARCH, .34, 11, 0); Corners(s, 0, RISE, ARCH + .30, FLOOR + 4 * B, Mixed(1));
		/* A wall of glass with doors, a little inside. */
		for (int i = 0; i < 4; i++) { const double y = -1.48 + i * .74; s.Box({-.90, y, FLOOR}, {-.86, y + .74, RISE + ((i == 0 || i == 3) ? .75 : 1.40)}, Clear, .002); s.Box({-.95, y - .04, FLOOR}, {-.80, y + .04, RISE + (i == 0 ? .1 : i == 2 ? 1.45 : 1.20)}, Mixed(3), .015); }
		s.Box({-.95, -1.5, RISE - .10}, {-.79, 1.5, RISE + .04}, Mixed(3), .015); for (double q : {-1.0, 1.0}) s.Blob({-.80, q * .14, 1.15}, {.05, .05, .05}, 10, Brass);
		/* A ledge with teeth, and a triangle on top of it as a roof. */
		const double top = FLOOR + 7 * B;
		s.Box({-.46, -GATE - .12, top}, {.14, GATE + .12, top + .28}, Cream, .05);
		const V3 roof[] = {{0, -GATE - .05, top + .28}, {0, GATE + .05, top + .28}, {0, 0, top + 2.75}};
		s.Plate(roof, -.45, .06, Own);
		for (double q : {-1.0, 1.0}) s.Beam({-.18, q * (GATE + .22), top + .22}, {-.18, 0, top + 2.88}, {1, 0, 0}, .62, .16, Cream, .04);
		ToyButton(s, FaceForward(Frame{}.Moved({.08, 0, top + 1.15})), .52, Mixed(2), 30);
	}
	for (double q : {-1.0, 1.0}) { const Placed p(s, s.at.Moved({MID, q * GATE, 0}).Turned(q * Pi / 2)); Blocks(s, -(FRONT - BACK) / 2 + .40, (FRONT - BACK) / 2 - .40, FLOOR + 3 * B, 4, B, {}, 2, r); s.Box({-.40, -(FRONT - BACK) / 2, FLOOR + 7 * B}, {.12, (FRONT - BACK) / 2, FLOOR + 7 * B + .28}, Cream, .05); }
	{ /* Its roof, of long planks in two colours. */
		const double top = FLOOR + 7 * B + .30; constexpr int N = 9;
		for (double q : {-1.0, 1.0}) for (int i = 0; i < N; i++) { const V3 a{MID, q * (GATE + .20) * (1 - static_cast<double>(i) / N), top + 2.5 * i / N}, b{MID, q * (GATE + .20) * (1 - (i + 1.0) / N), top + 2.5 * (i + 1) / N}; s.Beam(a + V3{0, 0, .04}, b + V3{0, 0, .10}, {1, 0, 0}, FRONT - BACK - .7, .10, i % 2 ? Cream : Mixed(0), .025); }
		s.Bar({BACK - .1, 0, top + 2.60}, {FRONT + .1, 0, top + 2.60}, .17, .17, 16, Mixed(2));
		for (double x : {BACK - .1, FRONT + .1}) s.Blob({x, 0, top + 2.60}, {.26, .26, .26}, 18, Mixed(1));
		/* The key that winds up the whole station. */
		const Placed p(s, s.at.Moved({MID, 0, top + 2.70})); s.Bar({0, 0, 0}, {0, 0, .85}, .10, .10, 14, Brass); s.Bar({0, 0, .15}, {0, 0, .30}, .19, .19, 18, Brass);
		for (double q : {-1.0, 1.0}) { std::vector<V3> ring; for (int i = 0; i <= 28; i++) { const double t = 2 * Pi * i / 28; ring.push_back({0, q * .52 + .42 * std::cos(t), 1.18 + .36 * std::sin(t)}); } s.Tube(ring, .10, .10, 10, Brass); } s.Blob({0, 0, .98}, {.16, .22, .20}, 14, Brass);
	}

	/* Halls on both sides, below half a barrel. */
	for (double q : {-1.0, 1.0}) {
		const double y0 = q > 0 ? GATE : -WING, y1 = q > 0 ? WING : -GATE;
		constexpr double X0 = BACK + .30, X1 = FRONT - .45, MIDDLE = (X0 + X1) / 2, HALF = (X1 - X0) / 2;
		for (double k : {-1.0, 1.0}) {
			const Placed p(s, s.at.Moved({k > 0 ? X1 : X0, 0, 0}).Turned(k > 0 ? 0 : Pi));
			const double a = k > 0 ? y0 : -y1, b = k > 0 ? y1 : -y0;
			std::vector<Gap> gaps; for (double u : {.27, .73}) { const double y = a + (b - a) * u; gaps.push_back({y - .72, y + .72, FLOOR + B, FLOOR + 4 * B}); }
			Blocks(s, a, b, FLOOR, 4, B, gaps, q > 0 ? 1 : 5, r);
			for (double u : {.27, .73}) { const double y = a + (b - a) * u; RoundWindow(s, y, FLOOR + B, .52, 1.10, u < .5 ? 2 : 4); Corners(s, y, FLOOR + B + 1.10, .70, FLOOR + 4 * B, Cream); }
			/* Drops of icing hang from the edge. */
			for (int i = 0; i < 9; i++) { const double y = a + (i + .5) * (b - a) / 9; s.Blob({.10, y, FLOOR + 4 * B - .02}, {.16, (b - a) / 18 * .98, .17 + .10 * (i % 2)}, 12, Cream); }
			s.Box({-.42, a, FLOOR + 4 * B}, {.20, b, FLOOR + 4 * B + .22}, Cream, .06);
		}
		const double top = FLOOR + 4 * B + .16; constexpr int STRIPS = 6, N = 12;
		auto at = [&](double t, double y, double up) { return V3{MIDDLE + (HALF + .12 + up) * std::cos(t), y, top + (1.9 + up) * std::sin(t)}; };
		for (int i = 0; i < STRIPS; i++) for (int k = 0; k < N; k++) { const double a = Pi * k / N, b = Pi * (k + 1) / N, y = y0 + (i + .5) * (y1 - y0) / STRIPS; s.Beam(at(a, y, 0), at(b, y, 0), {0, 1, 0}, (y1 - y0) / STRIPS - .01, .14, i % 2 ? Cream : Own, .02); }
		/* Round windows in the roof. */
		for (double u : {.25, .75}) for (double t : {.95, Pi - .95}) { const V3 c = at(t, y0 + (y1 - y0) * u, .10), out = Norm(V3{std::cos(t) / HALF, 0, std::sin(t) / 1.9}); s.Bar(c - out * .15, c + out * .10, .46, .42, 24, Mixed(2)); s.Bar(c + out * .08, c + out * .13, .32, .32, 24, Clear); s.Beam(c + out * .135 - V3{0, .32, 0}, c + out * .135 + V3{0, .32, 0}, out, .02, .05, Cream, .004); }
	}

	/* Towers of drums. */
	for (double q : {-1.0, 1.0}) {
		const V3 c{MID + .1, q * 9.65, FLOOR}; constexpr double R = 1.78, D = 1.12; constexpr int DRUMS = 6;
		for (int i = 0; i < DRUMS; i++) {
			s.Lathe(c + V3{0, 0, i * D}, {{0, 0}, {R - .06, 0}, {R, .06}, {R, D - .07}, {R - .06, D - .01}, {0, D - .01}}, 36, i % 2 ? Cream : Mixed(q > 0 ? i + 1 : i + 4));
			if (i % 2) for (int k = 0; k < 10; k++) { const double a = 2 * Pi * k / 10 + .3; ToyButton(s, FaceForward(Frame{}.Moved(c + V3{R * std::cos(a), R * std::sin(a), (i + .5) * D}).Turned(a)), .22, Mixed(k + i), 16); }
			else if (i > 0) for (int k = 0; k < 4; k++) { const Placed p(s, s.at.Moved(c + V3{0, 0, (i + .5) * D}).Turned(k * Pi / 2)); s.Bar({R - .12, 0, 0}, {R + .06, 0, 0}, .44, .40, 26, Cream); s.Bar({R + .04, 0, 0}, {R + .08, 0, 0}, .31, .31, 26, Clear); for (int m = 0; m < 2; m++) s.Beam({R + .085, m ? -.31 : 0, m ? 0 : -.31}, {R + .085, m ? .31 : 0, m ? 0 : .31}, {1, 0, 0}, .02, .05, Cream, .004); }
		}
		for (int k = 0; k < 10; k++) { const double a = 2 * Pi * (k + .5) / 10; const Placed p(s, s.at.Moved(c + V3{0, 0, DRUMS * D}).Turned(a)); s.Box({R - .30, -.30, 0}, {R + .10, .30, .50}, k % 2 ? Cream : Mixed(q > 0 ? 0 : 1), .05); }
		Hat(s, c + V3{0, 0, DRUMS * D + .12}, R - .26, 2.9, q > 0 ? Mixed(1) : Mixed(3), Mixed(2)); Pennon(s, c + V3{0, 0, DRUMS * D + 3.25}, q * .4);
	}
}

/** Dome of panes on a drum. `tall` is its height above the drum. */
void Globe(Shape &s, V3 c, double R, double tall, int first, Random &r)
{
	constexpr int SIDES = 16, ROWS = 7, FINE = 3;
	auto at = [&](double t, double u, double up) { const double a = 2 * Pi * t / SIDES, e = -.22 + (Pi / 2 + .22) * u; return c + V3{(R + up) * std::cos(e) * std::cos(a), (R + up) * std::cos(e) * std::sin(a), (tall + up) * (std::sin(e) + .218) / 1.218}; };
	auto out = [&](double t, double u) { const V3 x = at(t + .01, u, 0) - at(t - .01, u, 0), z = at(t, std::min(.995, u + .005), 0) - at(t, std::min(.985, u - .005), 0); return Norm(Cross(x, z)); };
	constexpr uint32_t GLASS[] = {0x8FC7D8, 0xA9D6DC, 0xF2A9C4, 0xF8D886, 0xA9DDB6, 0xC3B2EC};
	for (int i = 0; i < SIDES; i++) for (int k = 0; k < ROWS; k++) {
		/* A wave of sweet colours runs around the lower part. */
		const int wave = 1 + static_cast<int>(std::lround(1.1 + std::sin(i * Pi / 4)));
		const Paint p = Vary(Made(Surface::Glass, k == wave ? GLASS[2 + (i / 2 + first) % 4] : GLASS[(i * 3 + k) % 5 < 2 ? 1 : 0], .09), r, .08);
		for (int f = 0; f < FINE; f++) for (int g = 0; g < 2; g++) {
			const double t0 = i + f / static_cast<double>(FINE), t1 = i + (f + 1.0) / FINE, u0 = (k + g * .5) / ROWS, u1 = (k + .5 + g * .5) / ROWS;
			if (u1 > .999) s.Tri(at(t0, u0, 0), at(t1, u0, 0), at(0, 1, 0), out(t0, u0), out(t1, u0), {0, 0, 1}, p);
			else s.Quad({at(t0, u0, 0), at(t1, u0, 0), at(t1, u1, 0), at(t0, u1, 0)}, {out(t0, u0), out(t1, u0), out(t1, u1), out(t0, u1)}, p);
		}
	}
	for (int i = 0; i < SIDES; i++) { std::vector<V3> rib; for (int k = 0; k <= 16; k++) rib.push_back(at(i, k / 16.0 * .97, .01)); s.Tube(rib, .075, .04, 7, i % 4 == 0 ? Mixed(first) : Cream); }
	for (int k = 1; k < ROWS - 1; k++) { std::vector<V3> ring; for (int i = 0; i <= SIDES * 2; i++) ring.push_back(at(i * .5, static_cast<double>(k) / ROWS, .01)); s.Tube(ring, .035, .035, 6, Cream); }
	/* Sugar on its head, and a cherry. */
	s.Lathe(c + V3{0, 0, tall - .16}, {{0, 0}, {R * .30, -.04}, {R * .33, .06}, {R * .26, .20}, {R * .10, .32}, {0, .34}}, 28, Cream);
	for (int i = 0; i < 9; i++) { const double a = 2 * Pi * i / 9; s.Blob(c + V3{R * .29 * std::cos(a), R * .29 * std::sin(a), tall - .16 - .06 * (i % 2)}, {.24, .24, .16 + .07 * (i % 2)}, 12, Cream); }
	s.Blob(c + V3{0, 0, tall + .42}, {.32, .32, .31}, 20, ToyPaint(0, .15)); const V3 stalk[] = {c + V3{0, 0, tall + .70}, c + V3{.05, .06, tall + .95}, c + V3{.20, .14, tall + 1.15}}; s.Tube(stalk, .03, .025, 7, Dark);
}

/** Three globes of glass on rings of candy: one to wait in, and a smaller one on each side. */
void GlobeHall(Shape &s)
{
	Random r(15301);
	constexpr double X = -.15, BIG = 3.85, SMALL = 3.05, Y = 7.55;
	s.Box({X - 3.85, -11.45, DOWN}, {X + 3.9, 11.45, FLOOR - .02}, Made(Surface::Plain, 0xF6D3DE, .5), .05);
	auto drum = [&](V3 c, double R, double high, int first) {
		s.Lathe({c.x, c.y, FLOOR - .10}, {{R + .10, 0}, {R + .10, .22}, {R, .28}, {R, high - .30}, {R + .12, high - .24}, {R + .12, high - .04}, {R - .10, high}, {0, high}}, 48, Cream);
		const int n = static_cast<int>(R * 6) * 2;
		for (int i = 0; i < n; i++) { const double a = 2 * Pi * i / n; const Placed p(s, s.at.Moved({c.x, c.y, 0}).Turned(a)); if (i % 2 == 0) s.Beam({R + .005, -.13, FLOOR + .20}, {R + .005, .13, FLOOR + high - .42}, {1, 0, 0}, .05, .27, Mixed(first), .012); }
	};
	for (double q : {-1.0, 1.0}) { drum({X, q * Y, 0}, SMALL, 1.25, q > 0 ? 2 : 3); Globe(s, {X, q * Y, FLOOR + 1.12}, SMALL, 4.2, q > 0 ? 2 : 3, r); }
	drum({X, 0, 0}, BIG - .10, 1.45, 0); Globe(s, {X, 0, FLOOR + 1.32}, BIG - .10, 6.0, 0, r);
	/* Tunnels between them, as sticks of rock. */
	for (double q : {-1.0, 1.0}) for (int i = 0; i < 5; i++) { const double y = q * (3.35 + i * .32); for (int k = 0; k < 9; k++) { const double a = Pi * k / 9, b = Pi * (k + 1) / 9; s.Beam({X + 1.55 * std::cos(a), y, FLOOR + 1.35 + 1.35 * std::sin(a)}, {X + 1.55 * std::cos(b), y, FLOOR + 1.35 + 1.35 * std::sin(b)}, {0, 1, 0}, .31, .16, i % 2 ? Cream : Mixed(0), .02); } for (double k : {-1.0, 1.0}) s.Box({X + k * 1.55 - .08, y - .155, FLOOR}, {X + k * 1.55 + .08, y + .155, FLOOR + 1.36}, i % 2 ? Cream : Mixed(0), .02); }
	/* A porch to the street and one to the platform: two canes, a round arch and a cloth of drops. */
	for (double k : {-1.0, 1.0}) {
		const Placed p(s, s.at.Moved({k > 0 ? X + 4.05 : X - 4.05, 0, 0}).Turned(k > 0 ? 0 : Pi));
		constexpr double W = 1.75, UP = 2.70;
		s.Box({-1.5, -W - .25, DOWN}, {.42, W + .25, FLOOR}, Made(Surface::Plain, 0x5A8FE0, .45), .04);
		for (double q : {-1.0, 1.0}) {
			s.Bar({.10, q * W, FLOOR}, {.10, q * W, UP}, .15, .15, 18, Cream);
			std::vector<V3> line; for (int i = 0; i <= 60; i++) { const double a = i * .36 * q; line.push_back({.10 + .11 * std::cos(a), q * W + .11 * std::sin(a), FLOOR + .06 + i * (UP - FLOOR - .1) / 60}); } s.Tube(line, .075, .075, 7, Mixed(0));
			s.Box({-1.3, q * W - .10, FLOOR}, {-.05, q * W + .10, UP}, Mixed(5), .03);
		}
		std::vector<V3> bow, wind; for (int i = 0; i <= 20; i++) { const double t = Pi * i / 20; bow.push_back({.10, W * std::cos(t), UP + 1.15 * std::sin(t)}); } s.Tube(bow, .15, .15, 14, Cream);
		for (int i = 0; i <= 80; i++) { const double t = Pi * i / 80, a = i * .36; const V3 n{0, std::cos(t), std::sin(t)}; wind.push_back(V3{.10, W * std::cos(t), UP + 1.15 * std::sin(t)} + V3{.11 * std::cos(a), 0, 0} + n * (.11 * std::sin(a))); } s.Tube(wind, .075, .075, 7, Mixed(0));
		constexpr int N = 12; for (int i = 0; i < N; i++) { const double a = Pi * i / N, b = Pi * (i + 1) / N; s.Beam({-.65, (W + .05) * std::cos(a), UP + 1.22 * std::sin(a)}, {-.65, (W + .05) * std::cos(b), UP + 1.22 * std::sin(b)}, {1, 0, 0}, 1.35, .12, i % 2 ? Cream : Own, .02); }
		/* Doors of glass, and a round window above them. */
		std::vector<V3> pane{{0, -W + .1, UP}, {0, W - .1, UP}}; for (int i = 0; i <= 14; i++) pane.push_back({0, (W - .1) * std::cos(Pi * i / 14), UP + 1.05 * std::sin(Pi * i / 14)}); s.Plate(pane, -.20, -.14, Made(Surface::Glass, 0xF8D886, .1));
		for (int i = 0; i < 4; i++) { const double y = -W + .1 + i * (W - .1) / 2; s.Box({-.20, y, FLOOR}, {-.15, y + (W - .1) / 2, UP}, Clear, .002); s.Box({-.24, y - .04, FLOOR}, {-.08, y + .04, UP}, Mixed(1), .015); } s.Box({-.24, -W, UP - .08}, {-.06, W, UP + .08}, Mixed(1), .02);
		for (double q : {-1.0, 1.0}) s.Blob({-.06, q * .15, 1.15}, {.06, .06, .06}, 10, Brass);
	}
	/* Gumdrops along the edge of the floor. */
	for (double q : {-1.0, 1.0}) for (double y : {4.0, 5.2, 9.9, 11.0}) for (double x : {X - 3.45, X + 3.45}) s.Lathe({x, q * y, FLOOR - .04}, {{.30, 0}, {.30, .10}, {.24, .30}, {.10, .42}, {0, .44}}, 18, Mixed(static_cast<int>(y * 3) + (x > 0)));
}

} // namespace

void MakeToyStation(Shape &s, int i) { if (i == piece::STATION_BLOCKS) BlockCastle(s); else GlobeHall(s); }

} // namespace rv::art
