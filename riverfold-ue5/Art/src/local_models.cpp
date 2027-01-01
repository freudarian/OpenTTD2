// Riverfold: parts that tell a cold, a dry and a wet hot region apart by their shape alone. See local.h.
#include "kit.h"
#include "rvart/local.h"

namespace rv::art {

namespace {

using namespace colour;

const Paint Wall = Made(Surface::Plaster, 0xFFFFFF, .9, true), Boards = Made(Surface::Wood, 0xFFFFFF, .8, true), Dark = Made(Surface::Plain, 0x2A2320, .95), Carving = Made(Surface::Wood, 0xF2E8D2, .7), Old = Made(Surface::Wood, 0x8A6242, .85), Shingle = Made(Surface::Wood, 0x6B5644, .9);

/** A window before a wall at x = 0, with a frame. Small panes. */
void Small(Shape &s, double y, double z, double w, double h, int panes)
{
	s.Quad({.045, y - w / 2, z}, {.045, y + w / 2, z}, {.045, y + w / 2, z + h}, {.045, y - w / 2, z + h}, Glass);
	for (double k : {-1.0, 1.0}) s.Box({0, y + k * w / 2 - .05, z - .05}, {.11, y + k * w / 2 + .05, z + h + .05}, Carving, .008);
	s.Box({0, y - w / 2 - .12, z - .10}, {.16, y + w / 2 + .12, z}, Carving, .01);
	s.Box({0, y - w / 2 - .12, z + h}, {.16, y + w / 2 + .12, z + h + .12}, Carving, .01);
	for (int i = 1; i < panes; i++) { const double at = y - w / 2 + w * i / panes; s.Box({.03, at - .025, z}, {.085, at + .025, z + h}, Carving, 0); }
	s.Box({.03, y - w / 2, z + h * .55}, {.08, y + w / 2, z + h * .55 + .04}, Carving, 0);
}

/** Steep end of a roof, 8 m wide and 6 m high. */
void Gable(Shape &s, bool glass)
{
	constexpr double W = LOCAL_SPAN / 2, H = LOCAL_RISE;
	const auto top = [](double y) { return H * (1 - std::abs(y) / W); };
	Random r(glass ? 7103 : 7101);
	constexpr int N = 40;
	if (glass) {
		s.Tri({.02, -W, 0}, {.02, W, 0}, {.02, 0, H}, Glass);
		for (double y : {-2.7, -1.35, 0.0, 1.35, 2.7}) s.Box({0, y - .05, 0}, {.14, y + .05, top(y) - .05}, Boards.Times(.8), .008);
		for (double z : {.06, 2.1, 4.1}) s.Box({0, -(1 - z / H) * W, z - .05}, {.12, (1 - z / H) * W, z + .05}, Boards.Times(.8), .008);
	} else {
		for (int i = 0; i < N; i++) {
			const double a = -W + 2 * W * i / N, b = a + 2 * W / N, x = i % 2 ? .035 : 0;
			const Paint p = Vary(Boards, r, .07);
			s.Quad({x, a, 0}, {x, b, 0}, {x, b, std::max(0.0, top(b))}, {x, a, std::max(0.0, top(a))}, p);
		}
		for (double y : {-.62, .62}) Small(s, y, .85, .8, 1.15, 2);
		Small(s, 0, 3.05, .62, .8, 2);
		s.Box({0, -W, -.08}, {.14, W, .12}, Carving, .01);
	}
	/* Carved boards along the edge of the roof, that cross at the top. */
	const double out = .34;
	for (double k : {-1.0, 1.0}) {
		s.Beam({out, k * (W + .32), -.30 * H / W}, {out, -k * .26, H + .22}, {1, 0, 0}, .08, glass ? .22 : .30, glass ? Boards.Times(.6) : Carving, .01);
		if (!glass) for (int i = 1; i < 12; i++) { const double u = i / 12.0; s.Blob({out, k * W * (1 - u), H * u - .24}, {.035, .10, .10}, 6, Carving); }
	}
}

/** A gallery of wood on the ends of logs, 3 m wide and 1.25 m deep. */
void Gallery(Shape &s)
{
	constexpr double W = LOCAL_BAY / 2, D = 1.25, H = 2.85;
	Random r(7109);
	for (double y : {-.9, .9}) for (int i = 0; i < 3; i++) s.Bar({-.1, y, -.22 - i * .2}, {D - .1 - i * .36, y, -.22 - i * .2}, .10, .10, 8, Vary(Old, r, .08), true);
	s.Box({0, -W, -.12}, {D, W, .02}, Old, .01);
	for (int i = 0; i < 12; i++) { const double y = -W + (i + .5) * 2 * W / 12; s.Box({D - .07, y - .11, .06}, {D - .03, y + .11, .96}, Vary(Carving, r, .05), .006); s.Blob({D - .025, y + .125, .55}, {.012, .045, .07}, 6, Dark); }
	s.Box({D - .12, -W, .94}, {D + .02, W, 1.04}, Carving, .01);
	s.Box({D - .10, -W, .0}, {D + .0, W, .09}, Carving, .008);
	for (double k : {-1.0, 1.0}) {
		s.Box({D - .14, k > 0 ? W - .07 : -W, 0}, {D, k > 0 ? W : -W + .07, H}, Carving, 0);
		s.Beam({D - .07, k * W, H - .85}, {D - .07, k * (W - .62), H - .12}, {1, 0, 0}, .10, .10, Carving, .008);
	}
	s.Box({D - .16, -W, H - .18}, {D + .02, W, H}, Carving, .01);
	for (int i = 0; i < 10; i++) s.Blob({D - .07, -W + (i + .5) * .3, H - .24}, {.03, .11, .10}, 6, Carving);
}

/** A porch with a steep roof, steps and two benches: the cold stays outside. 2.8 m wide, 2 m deep, its floor at 0. */
void Porch(Shape &s)
{
	constexpr double W = 1.4, D = 2.0, H = 2.35, TOP = 4.35;
	Random r(7121);
	s.Box({0, -W, -.9}, {D, W, 0}, Rubble, .02);
	for (int i = 0; i < 4; i++) s.Box({D + i * .30, -.85, -.9}, {D + .30 + i * .30, .85, -.18 - i * .18}, Limestone, .015);
	for (double k : {-1.0, 1.0}) {
		s.Bar({D - .16, k * (W - .14), 0}, {D - .16, k * (W - .14), H}, .12, .10, 10, Old, true);
		s.Blob({D - .16, k * (W - .14), .95}, {.16, .16, .11}, 10, Carving);
		s.Box({.05, k > 0 ? W - .18 : -W + .10, .12}, {D - .2, k > 0 ? W - .10 : -W + .18, .92}, Carving, .008);
		s.Beam({0, k * (W - .14), H}, {D, k * (W - .14), H}, {0, 1, 0}, .16, .18, Old, .01);
		for (int i = 0; i < 7; i++) { // Rows of shingles.
			const double a = i / 7.0, b = (i + 1.25) / 7.0, y0 = k * (W + .35) * (1 - a), y1 = k * (W + .35) * std::max(0.0, 1 - b), z0 = H - .45 + (TOP + .45 - H) * a, z1 = std::min(TOP + .02, H - .45 + (TOP + .45 - H) * b);
			const Paint p = Vary(Shingle, r, .08);
			if (k > 0) s.Quad({D + .3, y0, z0 + .10}, {D + .3, y1, z1}, {-.05, y1, z1}, {-.05, y0, z0 + .10}, p); else s.Quad({-.05, y0, z0 + .10}, {-.05, y1, z1}, {D + .3, y1, z1}, {D + .3, y0, z0 + .10}, p);
			if (k > 0) s.Quad({-.05, y0, z0 + .04}, {-.05, y1, z1 - .06}, {D + .3, y1, z1 - .06}, {D + .3, y0, z0 + .04}, p.Times(.5)); else s.Quad({D + .3, y0, z0 + .04}, {D + .3, y1, z1 - .06}, {-.05, y1, z1 - .06}, {-.05, y0, z0 + .04}, p.Times(.5));
		}
		s.Beam({D + .30, k * (W + .38), H - .42}, {D + .30, -k * .16, TOP + .22}, {1, 0, 0}, .07, .20, Carving, .008);
	}
	s.Box({D - .22, -W, H - .05}, {D - .08, W, H + .14}, Carving, .01);
	for (int i = 0; i < 9; i++) { const double y = -W + .28 + i * .28, top = H + (TOP - H) * (1 - std::abs(y) / (W + .2)); if (top > H + .25) s.Box({D - .18, y - .05, H + .1}, {D - .13, y + .05, top - .2}, Carving, .005); }
	Lantern(s, {D - .3, 0, H - .05}, 1);
}

/** Pointed roof over a square of 1 m, 1 m high, with a ball on top. */
void Spire(Shape &s)
{
	constexpr int ROWS = 14;
	Random r(7129);
	for (int side = 0; side < 4; side++) {
		const Placed turned(s, s.at.Turned(side * Pi / 2));
		for (int i = 0; i < ROWS; i++) { // The foot is wider, and each row lies on the one below it.
			const auto half = [](double t) { return .5 * (1 - t) + .09 * std::pow(1 - t, 6); };
			const double a = half(static_cast<double>(i) / ROWS) + .012, b = half((i + 1.0) / ROWS), z0 = static_cast<double>(i) / ROWS - .01, z1 = (i + 1.0) / ROWS;
			s.Quad({a, -a, z0}, {a, a, z0}, {b, b, z1}, {b, -b, z1}, Vary(Boards, r, .09));
		}
	}
	s.Blob({0, 0, 1.0}, {.035, .035, .012}, 8, Brass);
}

/** Pointed arch between two half pillars, 3 m wide, with a roof 2.6 m deep: shade along a street. */
void Arcade(Shape &s)
{
	constexpr double W = LOCAL_BAY / 2, D = LOCAL_SHADE, H = 3.1, T = .46, HALF = 1.12, SPRING = 1.55, RISE = 1.1;
	const auto top = [](double y) { const double u = std::min(1.0, std::abs(y) / HALF); return SPRING + RISE * std::pow(1 - u * u, .55) * (1 - .08 * u); };
	constexpr int N = 14;
	for (const double side : {1.0, -1.0}) {
		const double x = side > 0 ? D : D - T;
		const auto front = [&](double a, double b, double la, double lb) { if (side > 0) s.Quad({x, a, la}, {x, b, lb}, {x, b, H}, {x, a, H}, Wall); else s.Quad({x, b, lb}, {x, a, la}, {x, a, H}, {x, b, H}, Wall.Times(.9)); };
		front(-W, -HALF, 0, 0); front(HALF, W, 0, 0);
		for (int i = 0; i < N; i++) { const double a = -HALF + 2 * HALF * i / N, b = a + 2 * HALF / N; front(a, b, top(a), top(b)); }
	}
	for (int i = 0; i < N; i++) { const double a = -HALF + 2 * HALF * i / N, b = a + 2 * HALF / N; s.Quad({D - T, a, top(a)}, {D - T, b, top(b)}, {D, b, top(b)}, {D, a, top(a)}, Wall.Times(.8)); }
	s.Quad({D, -HALF, 0}, {D - T, -HALF, 0}, {D - T, -HALF, SPRING}, {D, -HALF, SPRING}, Wall.Times(.9));
	s.Quad({D - T, HALF, 0}, {D, HALF, 0}, {D, HALF, SPRING}, {D - T, HALF, SPRING}, Wall.Times(.9));
	s.Box({-.05, -W, H - .02}, {D - .02, W, H + .12}, Wall, 0);
	s.Box({D - .24, -W, H}, {D + .05, W, H + .46}, Wall, .03);
	s.Box({0, -W, -.5}, {D + .1, W, .03}, Limestone, 0);
	for (double k : {-1.0, 1.0}) s.Box({D - T - .03, k > 0 ? HALF - .02 : -W, SPRING - .1}, {D + .05, k > 0 ? W : -HALF + .02, SPRING + .02}, Wall.Times(.93), .01);
}

/** A cloth for shade over a lane, on ropes between four poles at the walls. 4.5 m stay free below it, for buses and trucks. */
void LaneCloth(Shape &s)
{
	constexpr double SIDE = LANE_WIDE / 2 - .12, IN = LANE_WIDE / 2 - .55, HALF = 1.55, HIGH = 5.55;
	const Paint cloth = Made(Surface::Cloth, 0xFFFFFF, .85, true), pale = Made(Surface::Cloth, 0xF6E9CE, .9), pole = Made(Surface::Wood, 0x8A6546, .8), rope = Made(Surface::Plain, 0xC9B48A, .9);
	constexpr int N = 14, M = 8;
	const auto at = [](int i, int k) {
		const double u = 2.0 * i / N - 1, v = 2.0 * k / M - 1, sag = (1 - u * u) * .62 + (1 - v * v) * .10;
		return V3{v * HALF * (1 - .10 * (1 - u * u)), u * IN, HIGH - .06 - sag + .10 * u * v};
	};
	for (int i = 0; i < N; i++) for (int k = 0; k < M; k++) {
		const Paint &p = k % 2 ? pale : cloth;
		const V3 a = at(i, k), b = at(i, k + 1), c = at(i + 1, k + 1), d = at(i + 1, k), low{0, 0, -.015};
		s.Quad(b, c, d, a, p); s.Quad(d + low, c + low, b + low, a + low, p.Times(.75));
	}
	for (double x : {-1.0, 1.0}) for (double y : {-1.0, 1.0}) {
		s.Bar({x * (HALF + .1), y * SIDE, -.1}, {x * (HALF + .1), y * SIDE, HIGH + .22}, .055, .045, 8, pole);
		s.Blob({x * (HALF + .1), y * SIDE, HIGH + .25}, {.07, .07, .07}, 8, pole);
		s.Bar({x * (HALF + .1), y * SIDE, HIGH + .05}, at(y > 0 ? N : 0, x > 0 ? M : 0), .014, .014, 5, rope, false);
	}
}

/** An arch of clay that holds two houses apart, as over the lanes of old towns in the desert. */
void LaneArch(Shape &s)
{
	constexpr double W = LANE_WIDE / 2, T = .55, HALF = 3.66, SPRING = 3.35, RISE = 2.2, TOP = 6.15;
	constexpr int N = 28;
	const auto low = [](double y) { const double u = std::min(1.0, std::abs(y) / HALF); return SPRING + RISE * std::sqrt(1 - u * u); };
	const auto high = [](double y) { return TOP + .55 * std::pow(std::max(0.0, std::cos(y / W * Pi / 2)), 1.5); };
	for (double side : {1.0, -1.0}) {
		const double x = side * T;
		const auto front = [&](double a, double b, double la, double lb) { if (side > 0) s.Quad({x, a, la}, {x, b, lb}, {x, b, high(b)}, {x, a, high(a)}, Wall); else s.Quad({x, b, lb}, {x, a, la}, {x, a, high(a)}, {x, b, high(b)}, Wall.Times(.96)); };
		front(-W, -HALF, -.5, -.5); front(HALF, W, -.5, -.5);
		for (int i = 0; i < N; i++) { const double a = -HALF + 2 * HALF * i / N, b = a + 2 * HALF / N; front(a, b, low(a), low(b)); }
		/* A raised edge around the opening, and two round holes that take weight off the arch. */
		for (int i = 0; i < N; i++) { const double a = Pi * i / N, b = Pi * (i + 1) / N; const auto p = [&](double t, double q) { return V3{x + side * .05, (HALF + q) * std::cos(t), SPRING + (RISE + q) * std::sin(t)}; }; if (side > 0) s.Quad(p(a, 0), p(a, .26), p(b, .26), p(b, 0), Limestone.Times(.95)); else s.Quad(p(b, 0), p(b, .26), p(a, .26), p(a, 0), Limestone.Times(.92)); }
		for (double k : {-1.0, 1.0}) s.Box({side > 0 ? x - .01 : x - .06, k > 0 ? HALF - .02 : -W, SPRING - .14}, {side > 0 ? x + .06 : x + .01, k > 0 ? W : -HALF + .02, SPRING + .02}, Limestone, .01);
	}
	for (int i = 0; i < N; i++) {
		const double a = -HALF + 2 * HALF * i / N, b = a + 2 * HALF / N, c = -W + 2 * W * i / N, d = c + 2 * W / N;
		s.Quad({-T, a, low(a)}, {-T, b, low(b)}, {T, b, low(b)}, {T, a, low(a)}, Wall.Times(.82));
		s.Quad({T + .08, c, high(c)}, {T + .08, d, high(d)}, {-T - .08, d, high(d)}, {-T - .08, c, high(c)}, Limestone);
		for (double side : {1.0, -1.0}) { const double x = side * (T + .08); if (side > 0) s.Quad({x, c, high(c) - .16}, {x, d, high(d) - .16}, {x, d, high(d)}, {x, c, high(c)}, Limestone); else s.Quad({x, d, high(d) - .16}, {x, c, high(c) - .16}, {x, c, high(c)}, {x, d, high(d)}, Limestone); }
	}
	s.Quad({T, -HALF, -.5}, {-T, -HALF, -.5}, {-T, -HALF, SPRING}, {T, -HALF, SPRING}, Wall.Times(.9));
	s.Quad({-T, HALF, -.5}, {T, HALF, -.5}, {T, HALF, SPRING}, {-T, HALF, SPRING}, Wall.Times(.9));
}

/** A tower that catches the wind above the roofs and leads it down into the rooms. 2.6 m wide, 6.4 m high. */
void WindTower(Shape &s)
{
	constexpr double W = 1.3, LOW = 2.3, HIGH = 5.5, TOP = 6.4;
	s.Box({-W, -W, -.3}, {W, W, LOW}, Wall, .05);
	s.Box({-W + .42, -W + .42, LOW}, {W - .42, W - .42, HIGH}, Dark, 0);
	s.Box({-W - .05, -W - .05, LOW - .1}, {W + .05, W + .05, LOW + .12}, Wall.Times(.95), .03);
	for (int side = 0; side < 4; side++) {
		const Placed turned(s, s.at.Turned(side * Pi / 2));
		s.Box({W - .7, W - .7, LOW}, {W, W, HIGH}, Wall, .02);
		for (double y : {-.32, .32}) s.Box({W - .45, y - .11, LOW}, {W, y + .11, HIGH}, Wall, .02);
		for (double y : {-.55, 0.0, .55}) for (int i = 0; i < 5; i++) { const double a = -.16 + i * .064; s.Box({W - .40, y + a, HIGH - .02 - .22 * std::pow(std::abs(a + .032) / .16, 2)}, {W - .03, y + a + .064, HIGH + .02}, Wall, 0); }
		for (double z : {LOW + .9, LOW + 2.2}) for (double y : {-.32, .32}) s.Bar({W - .2, y, z}, {W + .42, y, z}, .045, .04, 7, Old, true);
	}
	s.Box({-W, -W, HIGH}, {W, W, TOP - .25}, Wall, .03);
	s.Box({-W - .09, -W - .09, TOP - .3}, {W + .09, W + .09, TOP}, Wall, .04);
	for (int i = 0; i < 4; i++) { const Placed turned(s, s.at.Turned(i * Pi / 2)); s.Box({W - .25, W - .25, TOP}, {W + .07, W + .07, TOP + .35}, Wall, .05); }
}

/** Boxes of concrete before a wall of glass: the high sun does not reach it. 3 m wide, 3.1 m high. */
void SunGrid(Shape &s)
{
	constexpr double W = LOCAL_BAY / 2, H = 3.1, D = .75;
	s.Quad({.02, -W, 0}, {.02, W, 0}, {.02, W, H}, {.02, -W, H}, Glass);
	for (double z : {0.0, H / 2}) s.Box({-.05, -W, z}, {D, W, z + .13}, Wall, 0);
	s.Box({-.05, -W, H - .02}, {D, W, H}, Wall, 0);
	for (int i = 0; i < 3; i++) { const double y = -W + .5 + i; s.Box({-.05, y - .055, 0}, {D - .01, y + .055, H}, Wall.Times(.97), 0); }
	for (int i = 0; i < 3; i++) s.Box({.0, -W + .56 + i, .13}, {.06, std::min(W, -W + 1.44 + i), .62}, Made(Surface::Tile, i % 2 ? 0x5FA3A6 : 0xD98F5E, .5), 0);
}

/** A wall of holes in a pattern, before a deep window. 3 m wide, 3.1 m high. */
void Claustra(Shape &s)
{
	constexpr double W = LOCAL_BAY / 2, H = 3.1, Y = 1.2, LOW = .35, HIGH = 2.75, CELL = .4;
	s.Box({-.3, -W, 0}, {0, -Y, H}, Wall, 0); s.Box({-.3, Y, 0}, {0, W, H}, Wall, 0);
	s.Box({-.3, -Y, 0}, {0, Y, LOW}, Wall, 0); s.Box({-.3, -Y, HIGH}, {0, Y, H}, Wall, 0);
	s.Quad({-.28, -Y, LOW}, {-.28, Y, LOW}, {-.28, Y, HIGH}, {-.28, -Y, HIGH}, Glass);
	for (int i = 0; i < 6; i++) for (int k = 0; k < 6; k++) {
		const V3 c{-.06, -Y + (i + .5) * CELL, LOW + (k + .5) * CELL};
		const double h = CELL / 2;
		const V3 all[] = {{0, h, 0}, {0, 0, h}, {0, -h, 0}, {0, 0, -h}};
		for (int n = 0; n < 4; n++) s.Beam(c + all[n], c + all[(n + 1) % 4], {1, 0, 0}, .12, .05, Wall, 0);
		if ((i + k) % 2) { s.Beam(c + all[0], c + all[2], {1, 0, 0}, .10, .04, Wall, 0); s.Beam(c + all[1], c + all[3], {1, 0, 0}, .10, .04, Wall, 0); }
	}
}

/** Four shutters with slats over the whole width, one of them open. 2.4 m wide, 2.75 m high. */
void Louvres(Shape &s)
{
	constexpr double W = 1.2, H = 2.75, LOW = .16, HIGH = 2.28;
	const Paint frame = Carving;
	s.Quad({-.10, -W, 0}, {-.10, W, 0}, {-.10, W, H}, {-.10, -W, H}, Dark);
	s.Box({-.10, -W, 0}, {.04, W, LOW}, frame, 0); s.Box({-.10, -W, HIGH}, {.04, W, HIGH + .1}, frame, 0);
	for (int i = 0; i < 12; i++) s.Box({-.05, -W + i * .2 + .03, HIGH + .1}, {0, -W + i * .2 + .11, H - .05}, frame, 0); // Air also goes above them.
	s.Box({-.1, -W, H - .07}, {.04, W, H}, frame, 0);
	for (int i = 0; i < 4; i++) {
		const double y = -W + i * .6;
		const bool open = i == 2;
		const Placed placed(s, open ? s.at.Moved({.04, y, 0}).Turned(-1.15) : s.at.Moved({0, y, 0}));
		for (double k : {.0, .52}) s.Box({-.02, k + .005, LOW}, {.04, k + .075, HIGH}, Boards, 0);
		for (double z : {LOW, 1.25, HIGH - .08}) s.Box({-.02, .05, z}, {.04, .55, z + .08}, Boards, 0);
		for (int n = 0; n < 15; n++) { const double z = LOW + .11 + n * .134; if (std::abs(z - 1.27) < .06) continue; s.Quad({.035, .07, z}, {.035, .53, z}, {-.02, .53, z + .12}, {-.02, .07, z + .12}, Boards.Times(.9)); }
	}
}

/** Upright blades of concrete above blocks with holes, below a slab that gives shade. 2.4 m wide, 2.75 m high. */
void Fins(Shape &s)
{
	constexpr double W = 1.2, H = 2.75, D = 1.15;
	s.Quad({.02, -W, 0}, {.02, W, 0}, {.02, W, H}, {.02, -W, H}, Glass);
	s.Box({-.05, -W, -.12}, {D, W, .08}, Wall, 0);
	for (int i = 0; i < 4; i++) { const double y = -W + .3 + i * .6; s.Box({.0, y - .045, 1.0}, {D - .25, y + .045, H - .1}, Wall.Times(.96), 0); }
	for (int i = 0; i < 8; i++) for (int k = 0; k < 3; k++) { // Blocks with a hole.
		const double y = -W + i * .3, z = .08 + k * .3;
		s.Box({.72, y, z}, {.86, y + .3, z + .045}, Wall, 0); s.Box({.72, y, z}, {.86, y + .045, z + .3}, Wall, 0);
		s.Bar({.73, y + .1, z + .1}, {.73, y + .25, z + .25}, .022, .022, 4, Wall, false);
	}
	s.Box({.70, -W, .96}, {.90, W, 1.04}, Wall, 0);
}

/** A trough along the edge of a floor, with plants that hang down. 2.4 m wide. */
void GreenEdge(Shape &s)
{
	constexpr double W = 1.2;
	Random r(7127);
	s.Box({-.55, -W, 0}, {0, W, .5}, Wall, .02);
	s.Box({-.5, -W, .44}, {-.05, W, .52}, Soil, 0);
	constexpr uint32_t LEAVES[] = {0x4F8A3A, 0x6BA046, 0x3E7434, 0x86B04E};
	for (int i = 0; i < 90; i++) {
		const double y = r.In(-W, W), down = i % 3 == 0 ? r.In(.1, .9) * (.5 + .5 * std::sin(y * 5 + 1)) : 0;
		const V3 at{down > 0 ? .05 + r.In(0, .06) : r.In(-.45, .0), y, down > 0 ? .5 - down : r.In(.5, .75)}, way = down > 0 ? V3{.35, r.Around(.4), -.9} : V3{r.Around(.7), r.Around(.7), .8};
		Leaf(s, at, Norm(way), {1, 0, .3}, r.In(.26, .46), r.In(.12, .2), Vary(Made(Surface::Leaf, LEAVES[r.Below(4)], .75), r, .1));
	}
	for (int i = 0; i < 4; i++) Bloom(s, {r.In(-.4, .05), r.In(-W, W), r.In(.68, .9)}, {.4, 0, .9}, .09, Made(Surface::Leaf, i % 2 ? 0xE8587A : 0xF2A03C, .7));
}

/** Upright boards, 3 m wide and 3.1 m high, and perhaps a window in them. */
void Planks(Shape &s, bool window)
{
	constexpr double W = LOCAL_BAY / 2, H = 3.1, A = .75, LOW = .8, HIGH = 2.35;
	constexpr int N = 16;
	Random r(window ? 7137 : 7136);
	for (int i = 0; i < N; i++) {
		const double a = -W + 2 * W * i / N, b = a + 2 * W / N, x = i % 2 ? .035 : 0;
		const Paint p = Vary(Boards, r, .07);
		const auto board = [&](double low, double high) { s.Quad({x, a, low}, {x, b, low}, {x, b, high}, {x, a, high}, p); if (i % 2) for (double k : {a, b}) s.Box({0, k - .004, low}, {.035, k + .004, high}, p.Times(.75), 0); };
		if (window && b > -A + .01 && a < A - .01) { board(0, LOW); board(HIGH, H); } else board(0, H);
	}
	if (window) Small(s, 0, LOW, 2 * A, HIGH - LOW, 3);
}


/* ---- Statues on squares: an animal of each world. ---- */

/** Looks along x. 0 a reindeer, 1 a camel, 3 a horse of wood that rocks. */
void Beast(Shape &s, int world)
{
	const bool camel = world == 1, toy = world == 3;
	const Paint hide = toy ? Made(Surface::Plain, 0xFFF3DE, .4) : Made(Surface::Metal, 0x7A5B3A, .45), dark = toy ? ToyPaint(0) : hide.Times(.75), gilt = Made(Surface::Metal, 0xE0AC45, .3);
	const double back = camel ? 1.22 : toy ? 1.10 : 1.05;
	s.Blob({0, 0, back}, {.66, .25, camel ? .27 : .28}, 22, hide); s.Blob({.40, 0, back + .05}, {.30, .235, .29}, 16, hide); s.Blob({-.42, 0, back + .03}, {.28, .24, .27}, 16, hide);
	if (camel) { s.Blob({-.05, 0, back + .30}, {.34, .17, .27}, 16, hide); s.Blob({.02, 0, back + .17}, {.30, .275, .17}, 16, Made(Surface::Tile, 0x2F86A8, .4)); for (double k : {-1.0, 1.0}) for (int i = 0; i < 5; i++) s.Bar({-.22 + i * .12, k * .27, back + .12}, {-.22 + i * .12, k * .29, back - .12}, .02, .03, 6, gilt); }
	/* Legs: the front one on the left is lifted a bit. */
	for (double x : {.46, -.46}) for (double k : {-1.0, 1.0}) {
		const bool up = x > 0 && k > 0 && !toy; const double fx = toy ? x * 1.45 : x + (up ? .22 : k * .06), fz = up ? .30 : toy ? .24 : .03;
		const V3 leg[] = {{x, k * .14, back - .05}, {x + (x > 0 ? .05 : -.05) + (up ? .16 : 0), k * .15, back * .5 + (up ? .12 : .02)}, {fx, k * .15, fz + .06}};
		s.Tube(leg, .105, .05, 10, hide); s.Blob({fx + .02, k * .15, fz + .03}, {.075, .055, .055}, 8, dark);
	}
	/* Neck and head. */
	const V3 head = camel ? V3{1.02, 0, 1.92} : V3{.98, 0, 1.78};
	if (camel) { const V3 neck[] = {{.50, 0, back + .05}, {.78, 0, back + .08}, {.90, 0, back + .36}, {.92, 0, 1.90}}; s.Tube(neck, .17, .095, 14, hide); }
	else { const V3 neck[] = {{.45, 0, back + .08}, {.68, 0, back + .38}, {.86, 0, 1.78}}; s.Tube(neck, .20, .11, 14, hide); }
	s.Blob(head, {.20, .105, .12}, 16, hide); s.Blob(head + V3{.18, 0, -.05}, {.13, .08, .085}, 14, toy ? hide : hide.Times(.9));
	for (double k : {-1.0, 1.0}) { s.Blob(head + V3{-.12, k * .12, .09}, {.05, .07, .035}, 8, hide); s.Blob(head + V3{.08, k * .095, .04}, {.02, .015, .02}, 8, Made(Surface::Plain, 0x2A2320, .3)); }
	if (world == 0) {
		for (double k : {-1.0, 1.0}) {
			const V3 a[] = {head + V3{-.05, k * .05, .10}, head + V3{-.28, k * .24, .38}, head + V3{-.20, k * .42, .72}, head + V3{.06, k * .42, .94}}; s.Tube(a, .034, .016, 8, hide.Times(1.15));
			for (int i = 0; i < 4; i++) { const V3 from = i < 2 ? Mix(a[1], a[2], i * .6) : Mix(a[2], a[3], (i - 2) * .55); s.Bar(from, from + V3{.17 - .02 * i, k * .03, .14 + .02 * i}, .022, .010, 6, hide.Times(1.15)); }
			const V3 brow[] = {head + V3{-.05, k * .05, .10}, head + V3{.12, k * .09, .24}, head + V3{.25, k * .04, .30}}; s.Tube(brow, .026, .014, 7, hide.Times(1.15));
		}
		s.Blob({.66, 0, back + .10}, {.13, .13, .24}, 12, hide.Times(1.1)); s.Blob({-.70, 0, back + .12}, {.09, .06, .09}, 8, hide.Times(1.1));
	} else if (camel) { const V3 tail[] = {{-.66, 0, back + .05}, {-.76, 0, back - .15}, {-.74, 0, back - .42}}; s.Tube(tail, .03, .018, 7, hide); s.Blob({-.74, 0, back - .46}, {.04, .04, .08}, 8, dark); }
	else {
		for (int i = 0; i < 8; i++) s.Blob(Mix({.50, 0, back + .36}, {.84, 0, 1.94}, i / 7.0) + V3{-.07, 0, .02}, {.10, .05, .10}, 10, ToyPaint(1)); // Mane.
		const V3 tail[] = {{-.66, 0, back + .10}, {-.86, 0, back + .05}, {-.92, 0, back - .30}}; s.Tube(tail, .06, .09, 10, ToyPaint(1));
		s.Blob({-.02, 0, back + .18}, {.30, .265, .17}, 16, ToyPaint(4)); s.Blob({-.26, 0, back + .34}, {.07, .20, .09}, 12, ToyPaint(4));
		for (double k : {-1.0, 1.0}) { V3 rock[9]; for (int i = 0; i < 9; i++) { const double a = (i - 4) * .20; rock[i] = {1.45 * std::sin(a), k * .17, .06 + 1.45 * (1 - std::cos(a))}; } s.Tube(rock, .06, .06, 8, ToyPaint(0)); for (int i = 0; i < 3; i++) s.Blob({.02 - .30 + i * .28, k * .245, back - .06 + .03 * (i % 2)}, {.05, .03, .05}, 8, ToyPaint(2 + i)); }
		for (double x : {-.8, .8}) s.Bar({x, -.17, .28}, {x, .17, .28}, .045, .045, 8, ToyPaint(2));
	}
}

/** A large bird of the forest on a stump, with its wings half open. */
void ForestBird(Shape &s)
{
	const Paint bronze = Made(Surface::Metal, 0x7A5B3A, .45), gilt = Made(Surface::Metal, 0xE0AC45, .3), green = Made(Surface::Metal, 0x4E8A74, .5);
	const V3 stump[] = {{0, 0, -.02}, {.04, .02, .35}, {-.02, 0, .62}}; s.Tube(stump, .30, .20, 12, Old); const V3 twig[] = {{0, .1, .42}, {.05, .40, .60}, {.15, .56, .84}}; s.Tube(twig, .07, .03, 8, Old);
	Random r(9311); for (int i = 0; i < 5; i++) Leaf(s, {.15, .56, .80}, Norm({r.Around(1), r.Around(1), .5}), {0, 0, 1}, .26, .12, Vary(green, r, .1));
	s.Blob({0, 0, 1.06}, {.25, .22, .40}, 20, bronze); s.Blob({.10, 0, 1.02}, {.19, .17, .30}, 16, gilt); s.Blob({.10, 0, 1.52}, {.19, .16, .19}, 18, bronze); s.Blob({.20, 0, 1.47}, {.12, .12, .12}, 12, gilt);
	/* A long bill, bent down. */
	const V3 bill[] = {{.22, 0, 1.56}, {.45, 0, 1.60}, {.64, 0, 1.53}, {.74, 0, 1.40}}; s.Tube(bill, .095, .03, 12, gilt); const V3 below[] = {{.24, 0, 1.47}, {.44, 0, 1.49}, {.63, 0, 1.43}}; s.Tube(below, .06, .025, 10, bronze.Times(.8));
	for (double k : {-1.0, 1.0}) {
		s.Blob({.21, k * .125, 1.57}, {.035, .025, .035}, 8, green); s.Bar({.06, k * .09, .58}, {.05, k * .09, .78}, .035, .05, 8, gilt); for (int i = -1; i <= 1; i++) s.Bar({.06, k * .09, .62}, {.20, k * .09 + i * .05, .60}, .02, .014, 6, gilt);
		for (int i = 0; i < 8; i++) { const double t = i / 7.0; const V3 from = V3{-.02 - .04 * t, k * (.20 + .42 * t), 1.26 + .26 * t}, way = Norm({-.30, k * (.25 + .75 * t), -1.05 + .75 * t}); Leaf(s, from, way, {1, 0, .2}, .62 + .18 * t, .17, i % 3 == 2 ? gilt : i % 2 ? green : bronze); Leaf(s, from + way * .6 + V3{.0, 0, .01}, -way, {-1, 0, -.2}, .58, .15, bronze.Times(.9)); }
		const V3 arm[] = {{.0, k * .16, 1.24}, {-.02, k * .40, 1.44}, {-.06, k * .66, 1.55}}; s.Tube(arm, .075, .03, 8, bronze);
	}
	for (int i = 0; i < 5; i++) { const V3 way = Norm({-.75, (i - 2) * .14, -.80}); Leaf(s, {-.14, 0, .84}, way, {-.8, 0, .7}, .82, .17, i % 2 ? green : bronze); }
}

} // namespace

void WorldPlinth(Shape &s, int world)
{
	Random r(9300 + world);
	if (world == 0) {
		/* A rock with a cut front, and low plants of the north around it. */
		const Paint rock = Made(Surface::Stone, 0x8D9096, .9), moss = Made(Surface::Leaf, 0x7C8A4A, .9);
		{ const Placed turned(s, s.at.Turned(Pi / 7)); // A flat side to the front.
		s.Lathe({0, 0, -.4}, {{1.30, 0}, {1.24, .55}, {1.02, .90}, {.96, 1.6}, {.90, 2.1}, {.78, 2.46}, {.66, 2.50}, {0, 2.50}}, 7, rock); }
		for (int i = 0; i < 11; i++) { const double a = i * 2 * Pi / 11 + r.Around(.2), q = r.In(.20, .42), d = 1.32 - q * .3; s.Blob({d * std::cos(a), d * std::sin(a), q * .35}, {q, q * .8, q * .8}, 7, Vary(rock, r, .1)); }
		for (int i = 0; i < 40; i++) { const double a = r.In(0, 2 * Pi), d = r.In(1.35, 1.75); Leaf(s, {d * std::cos(a), d * std::sin(a), -.02}, Norm({r.Around(.5), r.Around(.5), 1}), {std::cos(a), std::sin(a), 0}, r.In(.14, .28), .05, Vary(i % 3 ? moss : Made(Surface::Leaf, 0xA85C8C, .85), r, .15)); }
	} else if (world == 1) {
		/* Steps of clay with a band of tiles. */
		const Paint clay = Made(Surface::Plaster, 0xEBD2A6, .92), stone = Made(Surface::Stone, 0xD9B98A, .85);
		s.Box({-1.40, -1.40, -.4}, {1.40, 1.40, .22}, stone, .03); s.Box({-1.08, -1.08, .22}, {1.08, 1.08, .46}, stone, .03); s.Box({-.72, -.72, .46}, {.72, .72, 1.92}, clay, .04); s.Box({-.84, -.84, 1.92}, {.84, .84, 2.10}, stone, .03); s.Box({-.80, -.80, .46}, {.80, .80, .62}, clay, .03);
		for (int k = 0; k < 4; k++) { const Placed p(s, s.at.Turned(k * Pi / 2)); for (int i = 0; i < 6; i++) { const double y = -.55 + i * .22; const V3 c[] = {{0, y - .11, 1.68}, {0, y, 1.55}, {0, y + .11, 1.68}, {0, y, 1.81}}; s.Plate(c, .71, .735, Made(Surface::Tile, i % 2 ? 0x2F86A8 : 0xF3EAD6, .35)); } }
	} else if (world == 2) {
		/* A drum of dark stone with moss, and ferns around it. */
		const Paint stone = Made(Surface::Stone, 0x7E7C6C, .9), moss = Made(Surface::Leaf, 0x6C8C3A, .95);
		s.Lathe({0, 0, -.4}, {{1.25, 0}, {1.25, .62}, {1.18, .68}, {.86, .70}, {.80, .78}, {.76, 2.18}, {.90, 2.28}, {.90, 2.46}, {.84, 2.50}, {0, 2.50}}, 14, stone); s.Lathe({0, 0, 1.58}, {{.772, 0}, {.84, .03}, {.84, .15}, {.765, .18}}, 14, Made(Surface::Stone, 0xA6A08A, .9));
		for (int i = 0; i < 16; i++) { const double a = r.In(0, 2 * Pi), z = i % 2 ? .27 : 1.94, d = i % 2 ? 1.12 : .86, q = r.In(.10, .20); s.Blob({d * std::cos(a), d * std::sin(a), z}, {q, q, q * .45}, 7, Vary(moss, r, .15)); }
		for (int i = 0; i < 12; i++) { const double a = i * Pi / 6 + r.Around(.15); const V3 at{1.34 * std::cos(a), 1.34 * std::sin(a), -.05}; for (int k = 0; k < 7; k++) { const double b = a + (k - 3) * .5; Leaf(s, at, Norm({std::cos(b), std::sin(b), r.In(.9, 1.7)}), {0, 0, 1}, r.In(.42, .68), .13, Vary(Made(Surface::Leaf, k % 3 ? 0x3F8A3A : 0x6BAA48, .75), r, .12)); } }
	} else {
		/* Blocks from a box of toys. */
		s.Lathe({0, 0, -.4}, {{1.40, 0}, {1.40, .60}, {1.34, .66}, {0, .66}}, 28, ToyPaint(4)); for (int i = 0; i < 14; i++) { const double a = i * Pi / 7; s.Blob({1.39 * std::cos(a), 1.39 * std::sin(a), .06}, {.11, .11, .11}, 10, i % 2 ? Made(Surface::Plain, 0xFFF8EA, .4) : ToyPaint(2)); }
		for (int i = 0; i < 2; i++) { const Placed p(s, s.at.Moved({0, 0, .26 + i * .92}).Turned(i ? .32 : -.08)); const double h = .78 - i * .06; s.Box({-h, -h, 0}, {h, h, .92}, ToyPaint(i ? 1 : 0), .07); for (int k = 0; k < 4; k++) { const Placed q(s, s.at.Turned(k * Pi / 2)); s.Box({h - .01, -h * .68, .15}, {h + .03, h * .68, .77}, Made(Surface::Plain, 0xFFF8EA, .45), .02); ToyButton(s, Frame{}.Moved({h + .03, 0, .46}).Tipped(Pi / 2), .20, ToyPaint(k + 2 + i), 10); } }
	}
}

void MakeLocal(Shape &s, int index)
{
	switch (index) {
		case piece::NORTH_GABLE: Gable(s, false); break;
		case piece::NORTH_GABLE_GLASS: Gable(s, true); break;
		case piece::NORTH_GALLERY: Gallery(s); break;
		case piece::NORTH_PORCH: Porch(s); break;
		case piece::NORTH_SPIRE: Spire(s); break;
		case piece::ARCADE: Arcade(s); break;
		case piece::LANE_CLOTH: LaneCloth(s); break;
		case piece::LANE_ARCH: LaneArch(s); break;
		case piece::WIND_TOWER: WindTower(s); break;
		case piece::STATUE_COLD: case piece::STATUE_DESERT: case piece::STATUE_RAIN: case piece::STATUE_TOY: {
			WorldPlinth(s, index - piece::STATUE_COLD);
			const Placed up(s, s.at.Moved({0, 0, 2.10})); index == piece::STATUE_RAIN ? ForestBird(s) : Beast(s, index - piece::STATUE_COLD);
			break;
		}
		case piece::SUN_GRID: SunGrid(s); break;
		case piece::CLAUSTRA: Claustra(s); break;
		case piece::LOUVRES: Louvres(s); break;
		case piece::SUN_FINS: Fins(s); break;
		case piece::GREEN_EDGE: GreenEdge(s); break;
		case piece::PLAIN_BLOCK: s.Box({-.5, -.5, 0}, {.5, .5, 1}, Wall, 0); break;
		case piece::NORTH_BOARDS: case piece::NORTH_PANE: Planks(s, index == piece::NORTH_PANE); break;
		default: break;
	}
}

} // namespace rv::art
