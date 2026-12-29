// Riverfold: chimneys, towers, belts and silos of industries.
#include "kit.h"
#include "rvart/industry.h"

namespace rv::art {

namespace {

using namespace colour;

const Paint Brick = Made(Surface::Brick, 0xFFFFFF, .9, true), Steel = Made(Surface::Metal, 0xFFFFFF, .55, true), Stuff = Made(Surface::Stone, 0xFFFFFF, .85, true), Board = Made(Surface::Wood, 0xFFFFFF, .75, true);
const Paint Concrete = Made(Surface::Plaster, 0xE4DBC9, .9), Rubber = Made(Surface::Plain, 0x3A3633, .85), Rope = Made(Surface::Metal, 0x4A4640, .6);

V3 Round(double t, double r, double z) { return {r * std::cos(t), r * std::sin(t), z}; }

/** Rings of bricks around a chimney, from radius r0 at z0 to r1 at z1. */
void Ringed(Shape &s, double r0, double r1, double z0, double z1, Random &r)
{
	constexpr int AROUND = 34;
	const int rows = static_cast<int>(std::lround((z1 - z0) / .1333));
	s.Lathe({0, 0, 0}, {{r0, z0}, {r1, z1}}, AROUND, Mortar);
	for (int row = 0; row < rows; row++) {
		const double a = z0 + (z1 - z0) * row / rows, b = a + (z1 - z0) / rows - .015, q = r0 + (r1 - r0) * row / rows + .004;
		for (int i = 0; i < AROUND; i++) {
			const double step = 2 * Pi / AROUND, t = (i + (row % 2) * .5) * step, u = t + step * .955, out = q + .028 + r.Around(.005), e = .006;
			const Paint p = Vary(r.Chance(.08) ? Brick.Times(.72) : Brick, r, .11);
			const V3 n0 = Round(t, 1, 0), n1 = Round(u, 1, 0), up{0, 0, .8};
			s.Quad({Round(t + e, out, a + .01), Round(u - e, out, a + .01), Round(u - e, out, b - .01), Round(t + e, out, b - .01)}, {n0, n1, n1, n0}, p);
			s.Quad({Round(t, q, a), Round(u, q, a), Round(u - e, out, a + .01), Round(t + e, out, a + .01)}, {Norm(n0 - up), Norm(n1 - up), n1, n0}, p);
			s.Quad({Round(t + e, out, b - .01), Round(u - e, out, b - .01), Round(u, q, b), Round(t, q, b)}, {n0, n1, Norm(n1 + up), Norm(n0 + up)}, p);
			s.Quad(Round(t, q, a), Round(t + e, out, a + .01), Round(t + e, out, b - .01), Round(t, q, b), p);
			s.Quad(Round(u - e, out, a + .01), Round(u, q, a), Round(u, q, b), Round(u - e, out, b - .01), p);
		}
	}
}

void StackFoot(Shape &s)
{
	/* 4 m high, from a square block to the first ring. */
	Random r(6600);
	s.Box({-2.7, -2.7, -1.6}, {2.7, 2.7, .30}, Rubble, .05);
	s.Box({-2.35, -2.35, .1}, {2.35, 2.35, 2.7}, Mortar, .001);
	for (int side = 0; side < 4; side++) {
		const Placed placed(s, s.at.Turned(side * Pi / 2));
		for (int row = 0; row < 18; row++) for (double y = -2.35 - (row % 2) * .19; y < 2.35; y += .376) {
			const double a = std::max(y, -2.35), b = std::min(y + .361, 2.35), z = .30 + row * .1333;
			if (b - a > .05) s.Box({2.33, a, z}, {2.375 + r.Around(.005), b, z + .118}, Vary(Brick, r, .11), .010);
		}
		for (double k : {-1.0, 1.0}) for (int i = 0; i < 4; i++) { const double w = i % 2 == 0 ? .62 : .42; s.Box({2.30, k * 2.40 - (k > 0 ? w : 0), .32 + i * .6}, {2.41, k * 2.40 + (k > 0 ? 0 : w), .88 + i * .6}, Vary(Limestone, r, .06), .02); }
		s.Box({1.9, side % 2 == 0 ? -2.5 : -1.89, 2.68}, {2.5, side % 2 == 0 ? 2.5 : 1.89, 2.92}, Limestone, .03);
	}
	/* Slope from the square to the round part. */
	constexpr int N = 48;
	auto square = [](double t) { const V3 d = Round(t, 1, 0); return d * (2.42 / std::max(std::abs(d.x), std::abs(d.y))) + V3{0, 0, 2.90}; };
	for (int i = 0; i < N; i++) { const double t = 2 * Pi * i / N, u = 2 * Pi * (i + 1) / N; s.Quad(square(t), square(u), Round(u, STACK_RADIUS + .06, 3.62), Round(t, STACK_RADIUS + .06, 3.62), Limestone); }
	s.Lathe({0, 0, 3.6}, {{STACK_RADIUS + .10, 0}, {STACK_RADIUS + .14, .06}, {STACK_RADIUS + .14, .32}, {STACK_RADIUS + .08, .40}, {STACK_RADIUS - .1, .40}}, 34, Limestone);
	/* Iron door for the soot. */
	s.Box({2.36, -.50, .45}, {2.44, .50, 1.65}, Iron, .02);
	s.Box({2.42, -.40, .55}, {2.48, .40, 1.55}, Iron.Times(1.5), .02);
	s.Bar({2.47, .25, 1.05}, {2.55, .25, 1.05}, .04, .04, 10, Brass);
}

void Stack(Shape &s)
{
	Random r(6610);
	Ringed(s, STACK_RADIUS, STACK_RADIUS * STACK_THIN, 0, STACK_HIGH, r);
	for (double z : {.75, 2.75}) { const double q = STACK_RADIUS * (1 - (1 - STACK_THIN) * z / STACK_HIGH) + .02; s.Lathe({0, 0, z}, {{q, 0}, {q + .055, 0}, {q + .055, .13}, {q, .13}}, 34, Iron); }
	/* Rungs, on the side of x. */
	for (int i = 0; i < 10; i++) { const double z = .2 + i * .4, q = STACK_RADIUS * (1 - (1 - STACK_THIN) * z / STACK_HIGH); const V3 rung[] = {{q, -.22, z}, {q + .14, -.21, z}, {q + .17, -.15, z}, {q + .17, .15, z}, {q + .14, .21, z}, {q, .22, z}}; s.Tube(rung, .016, .016, 6, Iron); }
}

void StackTop(Shape &s)
{
	/* 3 m, on a last ring. */
	Random r(6620);
	const double q = STACK_RADIUS;
	Ringed(s, q, q, 0, 1.2, r);
	const Paint pale = Limestone;
	s.Lathe({0, 0, .30}, {{q, 0}, {q + .08, .04}, {q + .08, .30}, {q, .34}}, 34, pale);
	for (int i = 0; i < 34; i++) { const Placed placed(s, s.at.Turned(i * 2 * Pi / 34)); s.Box({q - .05, -.09, 1.0}, {q + .17, .09, 1.42}, Vary(Brick.Times(.9), r, .08), .015); }
	s.Lathe({0, 0, 1.40}, {{q - .1, 0}, {q + .26, 0}, {q + .30, .06}, {q + .30, .26}, {q + .24, .34}, {q + .16, .40}, {q + .16, 1.0}, {q + .24, 1.06}, {q + .24, 1.24}, {q + .12, 1.32}, {q - .32, 1.32}, {q - .38, 1.20}, {q - .42, -.2}, {q - .42, -1.4}}, 34, pale);
	s.Lathe({0, 0, .05}, {{0, 0}, {q - .40, 0}}, 34, Made(Surface::Plain, 0x1A1715, .95));
	/* The inside of the smoke pipe is black. */
	s.Bar({q * .7, 0, 2.6}, {q * .7, 0, 4.4}, .03, .012, 8, Iron);
}

void Cooler(Shape &s)
{
	/* A waist high up, on crossed legs above a basin. */
	constexpr int N = 96, ROWS = 48;
	auto radius = [](double z) { const double q = (z - 31) / 26.5; return 8.3 * std::sqrt(1 + q * q); };
	const Paint pale = Concrete, band = Made(Surface::Plaster, 0xC9664A, .85);
	s.Lathe({0, 0, 0}, {{14.0, -1.5}, {14.0, .9}, {13.7, 1.0}, {13.4, .9}, {13.4, .35}}, N, Rubble);
	s.Lathe({0, 0, .5}, {{13.45, 0}, {0, .01}}, 48, Made(Surface::Glass, 0x3F7F8C, .1));
	const double z0 = 4.2;
	for (int i = 0; i < 28; i++) for (double k : {-1.0, 1.0}) {
		const double t = 2 * Pi * i / 28, u = t + k * Pi / 28;
		s.Bar(Round(t, 13.65, .6), Round(u, radius(z0) - .1, z0 + .3), .26, .22, 8, pale.Times(.92));
	}
	for (int row = 0; row < ROWS; row++) {
		const double a = z0 + (COOLER_HIGH - z0) * row / ROWS, b = z0 + (COOLER_HIGH - z0) * (row + 1) / ROWS;
		const Paint p = row == 43 || row == 44 || row == 41 ? band : pale;
		for (int i = 0; i < N; i++) {
			/* Ribs all around: each second strip lies a bit deeper. */
			const double t = 2 * Pi * i / N, u = 2 * Pi * (i + 1) / N, in = i % 4 == 0 ? .10 : 0;
			auto at = [&](double w, double z, double off) { return Round(w, radius(z) + off, z); };
			auto out = [&](double w, double z) { const double d = (radius(z + .1) - radius(z - .1)) / .2; return Norm({std::cos(w), std::sin(w), -d}); };
			s.Quad({at(t, a, in), at(u, a, in), at(u, b, in), at(t, b, in)}, {out(t, a), out(u, a), out(u, b), out(t, b)}, p);
			if (i % 4 == 0) { s.Quad(at(t, a, 0), at(t, a, in), at(t, b, in), at(t, b, 0), p); s.Quad(at(u, a, in), at(u, a, 0), at(u, b, 0), at(u, b, in), p); }
			s.Quad({at(u, a, -.35), at(t, a, -.35), at(t, b, -.35), at(u, b, -.35)}, {-out(u, a), -out(t, a), -out(t, b), -out(u, b)}, pale.Times(.62));
		}
	}
	const double top = radius(COOLER_HIGH), low = radius(z0);
	s.Lathe({0, 0, COOLER_HIGH}, {{top + .05, -.5}, {top + .35, -.4}, {top + .35, .05}, {top - .45, .05}, {top - .45, -.4}}, N, pale);
	s.Lathe({0, 0, z0}, {{low - .42, .3}, {low - .42, -.22}, {low + .22, -.22}, {low + .22, .35}, {low, .5}}, N, pale);
	/* Stairs of iron up the side, with landings. */
	for (int i = 0; i < 88; i++) {
		const double z = 1 + i * .45, t = .10 + z * .012, q = z < z0 ? low : radius(z);
		s.Box(Round(t, q + .1, z) - V3{.02, .3, .02}, Round(t, q + .1, z) + V3{.42, .3, .02}, Iron, .005);
	}
}

/** Lattice between two legs: laths across, and crosses. */
void Lattice(Shape &s, V3 a0, V3 a1, V3 b0, V3 b1, int parts, double size)
{
	const V3 out = Norm(Cross(b0 - a0, a1 - a0));
	for (int i = 0; i < parts; i++) {
		const double t = static_cast<double>(i) / parts, u = static_cast<double>(i + 1) / parts;
		const V3 a = Mix(a0, a1, t), b = Mix(b0, b1, t), c = Mix(b0, b1, u), d = Mix(a0, a1, u);
		if (i > 0) s.Beam(a, b, out, size, size, Steel, .01);
		s.Beam(a + out * (size * .3), c + out * (size * .3), out, size * .5, size * .7, Steel, .008);
		s.Beam(b - out * (size * .3), d - out * (size * .3), out, size * .5, size * .7, Steel, .008);
		const V3 m = (a + b + c + d) * .25;
		s.Bar(m - out * (size * .6), m + out * (size * .6), size * .9, size * .9, 8, Steel);
	}
}

/** The same tower with a coat of boards around its lower part. The wheels turn at the same place, above it. */
void CladHead(Shape &s)
{
	Random r(6660);
	constexpr double X0 = -4.3, X1 = 1.1, Y = 2.7, HIGH = 17.6, LEAN = .30;
	const double cx = (X0 + X1) / 2;
	const Paint coat = Made(Surface::Wood, 0xFFFFFF, .8, true), trim = Made(Surface::Wood, 0xF2EAD8, .7);
	auto at = [&](double x, double y, double z) { const double k = 1 - z / HIGH * LEAN; return V3{cx + (x - cx) * k, y * k, z}; };
	s.Box({X0 - .2, -Y - .2, -1.5}, {X1 + .2, Y + .2, .5}, Rubble, .05);
	const V3 low[4] = {{X1, -Y, 0}, {X1, Y, 0}, {X0, Y, 0}, {X0, -Y, 0}};
	for (int side = 0; side < 4; side++) {
		const V3 &c = low[side], &d = low[(side + 1) % 4];
		const V3 out = side == 0 ? V3{1, 0, 0} : side == 1 ? V3{0, 1, 0} : side == 2 ? V3{-1, 0, 0} : V3{0, -1, 0};
		const int count = 18;
		for (int i = 0; i < count; i++) for (int part = 0; part < 3; part++) { // Boards that stand upright, in three lengths.
			const double a = (i + .03) / count, b = (i + .97) / count, z0 = part == 0 ? .5 : HIGH * part / 3, z1 = HIGH * (part + 1) / 3 - .04, q = r.Around(.012);
			auto on = [&](double t, double z) { return at(c.x + (d.x - c.x) * t, c.y + (d.y - c.y) * t, z) + out * q; };
			s.Quad(on(a, z0), on(b, z0), on(b, z1), on(a, z1), Vary(coat, r, .10));
		}
		{ const V3 in = out * -.05; auto on = [&](double t, double z) { return at(c.x + (d.x - c.x) * t, c.y + (d.y - c.y) * t, z) + in; }; s.Quad(on(0, .4), on(1, .4), on(1, HIGH), on(0, HIGH), coat.Times(.45)); }
		for (double z : {HIGH / 3, HIGH * 2 / 3, HIGH - .05}) s.Beam(at(c.x, c.y, z), at(d.x, d.y, z), out, .10, .22, trim, .015);
		s.Beam(at(c.x, c.y, .3), at(c.x, c.y, HIGH), out, .24, .24, trim, .02);
		/* Windows up the tower, and doors below. */
		for (int level = 0; level < 3; level++) {
			const double z = 4.1 + level * 4.6, half = .55 - level * .05;
			const V3 m = at((c.x + d.x) / 2, (c.y + d.y) / 2, z);
			const Placed placed(s, s.at.Moved(m).Turned(side * Pi / 2));
			s.Box({-.05, -half - .10, -.80}, {.10, half + .10, .80}, trim, .015);
			for (int i = 0; i < 2; i++) for (int k = 0; k < 3; k++) s.Quad({.105, -half + i * half, -.7 + k * .467}, {.105, -half + (i + 1) * half - .03, -.7 + k * .467}, {.105, -half + (i + 1) * half - .03, -.7 + k * .467 + .43}, {.105, -half + i * half, -.7 + k * .467 + .43}, Vary(Glass, r, .2));
		}
		if (side == 0) { const Placed placed(s, s.at.Moved({X1, 0, 0})); s.Box({-.3, -1.2, .0}, {.10, 1.2, 2.75}, trim, .02); s.Box({-.2, -1.05, .02}, {.12, 1.05, 2.6}, Made(Surface::Plain, 0x2A2420, .95), .01); }
		if (side == 2) { const Placed placed(s, s.at.Moved({X0, 0, 0}).Turned(Pi)); s.Box({-.3, -1.1, .0}, {.10, 1.1, 2.55}, trim, .02); s.Box({-.2, -.95, .02}, {.12, .95, 2.4}, Made(Surface::Plain, 0x2A2420, .95), .01); }
	}
	/* Deck, a rail, and the stand of the wheels below a small roof. */
	s.Box({cx - 2.6, -2.6, HIGH}, {cx + 2.6, 2.6, HIGH + .18}, Oak, .03);
	for (int side = 0; side < 4; side++) { const Placed placed(s, s.at.Moved({cx, 0, HIGH + .18}).Turned(side * Pi / 2)); for (double z : {.5, 1.0}) s.Box({2.46, -2.5, z}, {2.52, 2.5, z + .06}, Steel, .01); for (int i = 0; i < 5; i++) s.Box({2.45, -2.5 + i * 1.22, 0}, {2.53, -2.42 + i * 1.22, 1.05}, Steel, .01); }
	for (double y : {-1.35, 0.0, 1.35}) for (double k : {-1.0, 1.0}) s.Beam({cx + k * 1.5, y, HIGH + .1}, {cx + k * .12, y, 20.5}, {0, 1, 0}, .16, .20, Steel, .02);
	for (double k : {-1.0, 1.0}) for (double y : {-2.3, 2.3}) s.Beam({cx + k * 2.2, y, HIGH + .1}, {cx + k * 2.2, y, 22.6}, {0, 1, 0}, .14, .14, Oak, .02);
	for (double k : {-1.0, 1.0}) { const V3 a{cx + k * 2.7, k > 0 ? -2.8 : 2.8, 22.5}, b{a.x, -a.y, 22.5}, c{cx, b.y, 24.0}, d{cx, a.y, 24.0}; TilePlane(s, a, b, c, d, Cover::Slate, r); }
	RidgeTiles(s, {cx, -2.8, 24.08}, {cx, 2.8, 24.08}, Cover::Slate, r);
	for (double y : {-2.35, 2.35}) { const V3 tri[] = {{0, -2.3, 22.5}, {0, 2.3, 22.5}, {0, 0, 23.85}}; const Placed placed(s, s.at.Moved({cx, y, 0}).Turned(y > 0 ? Pi / 2 : -Pi / 2)); s.Plate(tri, -.04, .04, coat); }
}

void Headframe(Shape &s)
{
	/* The shaft lies below the tower, at x = -1.6. The wheels turn at z = 20.4. */
	Random r(6640);
	constexpr double X0 = -3.9, X1 = .7, Y = 2.3, DECK = 18.4;
	auto leg = [&](double x, double y, double z) { const double k = 1 - z / DECK * .28, cx = (X0 + X1) / 2; return V3{cx + (x - cx) * k, y * k, z}; };
	const double corner[4][2] = {{X1, -Y}, {X1, Y}, {X0, Y}, {X0, -Y}};
	for (int i = 0; i < 4; i++) {
		const auto &c = corner[i], &d = corner[(i + 1) % 4];
		const V3 a0 = leg(c[0], c[1], 0), a1 = leg(c[0], c[1], DECK), b0 = leg(d[0], d[1], 0), b1 = leg(d[0], d[1], DECK);
		s.Beam(a0 - V3{0, 0, .1}, a1, {1, 0, 0}, .34, .34, Steel, .03);
		s.Box(a0 - V3{.45, .45, 1.5}, a0 + V3{.45, .45, .35}, Rubble, .04);
		Lattice(s, i == 0 ? leg(c[0], c[1], 4.2) : a0, a1, i == 0 ? leg(d[0], d[1], 4.2) : b0, b1, i == 0 ? 4 : 5, .16);
	}
	/* Slanted legs that hold against the pull of the ropes. */
	for (double k : {-1.0, 1.0}) {
		const V3 foot{4.1, k * 2.6, 0}, top = leg(X1, k * Y, DECK - .3);
		s.Beam(foot - V3{0, 0, .1}, top, {0, 1, 0}, .32, .42, Steel, .03);
		s.Box(foot - V3{.6, .5, 1.5}, foot + V3{.4, .5, .55}, Rubble, .04);
		for (double t : {.3, .6}) s.Beam(Mix(foot, top, t), leg(X1, k * Y, DECK * t), {0, 1, 0}, .14, .14, Steel, .01);
	}
	Lattice(s, {4.1, -2.6, .3}, leg(X1, -Y, DECK - .4), {4.1, 2.6, .3}, leg(X1, Y, DECK - .4), 5, .15);
	/* Shed over the shaft. */
	s.Box({X0 + .5, -1.7, 0}, {X1 - .5, 1.7, 3.0}, Board.Times(.8), .02);
	for (int side = 0; side < 4; side++) {
		const double hx = (X1 - X0) / 2 - .5, w = side % 2 == 0 ? 1.7 : hx;
		const Placed placed(s, s.at.Moved({(X0 + X1) / 2, 0, 0}).Turned(side * Pi / 2));
		const double x = side % 2 == 0 ? hx : 1.7;
		for (double y = -w; y < w - .05; y += w / 8) if (side != 0 || std::abs(y + w / 16) > .95) s.Box({x - .02, y + .006, .02}, {x + .05, y + w / 8 - .006, 3.0}, Vary(Board, r, .09), .008);
		if (side == 0) { s.Box({x - .02, -.95, .02}, {x + .02, .95, 2.4}, Rubber, .005); for (double y : {-1.0, 1.0}) s.Box({x - .02, y - .09, 0}, {x + .1, y + .09, 2.5}, Oak, .015); s.Box({x - .02, -1.2, 2.4}, {x + .12, 1.2, 2.62}, Oak, .015); s.Box({x - .02, -.95, 2.6}, {x + .05, .95, 3.0}, Vary(Board, r, .09), .008); }
	}
	s.Box({X0 + .25, -1.95, 3.0}, {X1 - .25, 1.95, 3.16}, Zinc, .03);
	/* Deck with a rail around it. */
	const double cx = (X0 + X1) / 2;
	for (int i = 0; i < 16; i++) s.Box({cx - 2.4 + i * .3 + .006, -2.5, DECK}, {cx - 2.4 + (i + 1) * .3 - .006, 2.5, DECK + .09}, Vary(Oak, r, .10), .01);
	for (double k : {-1.0, 1.0}) { s.Box({cx - 2.4, k * 1.9 - .12, DECK - .3}, {cx + 2.4, k * 1.9 + .12, DECK}, Steel, .02); s.Box({cx - 2.45, k * 2.46 - .05, DECK - .14}, {cx + 2.45, k * 2.46 + .05, DECK + .02}, Steel, .01); }
	for (int side = 0; side < 4; side++) {
		const Placed placed(s, s.at.Moved({cx, 0, DECK + .09}).Turned(side * Pi / 2));
		const double x = side % 2 == 0 ? 2.35 : 2.45, w = side % 2 == 0 ? 2.45 : 2.35;
		for (double z : {.5, 1.0}) s.Bar({x, -w, z}, {x, w, z}, .026, .026, 8, Steel);
		for (int i = 0; i < 4; i++) { const double y = -w + i * w / 2; s.Bar({x, y, 0}, {x, y, 1.02}, .030, .030, 8, Steel); }
	}
	/* Bearings of the wheels, and a small roof. */
	for (double y : {-1.45, -.05, 1.35}) {
		for (double k : {-1.0, 1.0}) s.Beam({cx + k * 1.0, y + .05, DECK + .08}, {cx + k * .12, y + .05, 20.4}, {0, 1, 0}, .15, .18, Steel, .015);
		s.Bar({cx, y - .07, 20.4}, {cx, y + .17, 20.4}, .22, .22, 14, Iron);
	}
	for (double x : {-2.1, 2.1}) for (double y : {-2.2, 2.2}) s.Box({cx + x - .07, y - .07, DECK + .08}, {cx + x + .07, y + .07, 22.75}, Steel, .012);
	for (double k : {-1.0, 1.0}) {
		s.Box({cx - 2.2, k * 2.2 - .08, 22.6}, {cx + 2.2, k * 2.2 + .08, 22.8}, Steel, .015);
		const Placed placed(s, s.at.Moved({cx, 0, 0}).Turned(k > 0 ? Pi / 2 : -Pi / 2));
		TilePlane(s, {2.6, -2.6, 22.62}, {2.6, 2.6, 22.62}, {0, 2.6, 23.75}, {0, -2.6, 23.75}, Cover::Slate, r);
	}
	RidgeTiles(s, {cx - 2.6, 0, 23.84}, {cx + 2.6, 0, 23.84}, Cover::Slate, r);
	for (double k : {-1.0, 1.0}) { const V3 o[] = {{0, -2.3, 22.7}, {0, 2.3, 22.7}, {0, 0, 23.72}}; const Placed placed(s, s.at.Moved({cx + k * 2.42, 0, 0})); s.Plate(o, -.03, .03, Board); }
	/* Ropes: down the shaft, and along the slanted legs to the engine. */
	for (double y : {-.7, .7}) {
		s.Bar({cx - 1.62, y, 20.4}, {cx - 1.62, y, 3.1}, .03, .03, 6, Rope, false);
		s.Bar({cx + .9, y, 21.75}, {3.7, y, .9}, .03, .03, 6, Rope, false);
	}
	s.Box({3.0, -1.5, -1}, {4.3, 1.5, 1.25}, Rubble.Times(.95), .04);
	s.Box({2.9, -1.6, 1.24}, {4.4, 1.6, 1.42}, Zinc, .03);
	/* Ladder. */
	for (int i = 0; i < 44; i++) s.Bar({cx - .22, leg(X0, Y, .5 + i * .4).y + .28, .5 + i * .4}, {cx + .22, leg(X0, Y, .5 + i * .4).y + .28, .5 + i * .4}, .018, .018, 6, Iron);
	for (double k : {-1.0, 1.0}) s.Bar({cx + k * .22, leg(X0, Y, 0).y + .28, 0}, {cx + k * .22, leg(X0, Y, DECK).y + .28, DECK}, .028, .028, 6, Iron);
}

/** Wheel with spokes that turns around x. */
void Wheel(Shape &s, double q, int spokes, const Paint &paint)
{
	const Shape::Ring rim[] = {{q - .16, -.09}, {q - .02, -.13}, {q, -.12}, {q - .06, -.03}, {q - .06, .03}, {q, .12}, {q - .02, .13}, {q - .16, .09}, {q - .16, -.09}};
	const Placed placed(s, [&] { Frame f = s.at; const Frame g = f; f.x = g.y; f.y = g.z; f.z = g.x; return f; }()); // Its axis lies along x.
	s.Lathe({0, 0, 0}, {rim[0], rim[1], rim[2], rim[3], rim[4], rim[5], rim[6], rim[7], rim[8]}, 40, paint);
	s.Lathe({0, 0, 0}, {{0, -.20}, {.24, -.20}, {.26, -.12}, {.26, .12}, {.24, .20}, {0, .20}}, 16, paint);
	for (int i = 0; i < spokes; i++) {
		const double t = 2 * Pi * i / spokes, u = t + .10;
		s.Bar(Round(t, .2, i % 2 == 0 ? .12 : -.12), Round(u, q - .12, 0), .045, .038, 8, paint, false);
	}
}

void Conveyor(Shape &s)
{
	/* 4 m along y, with its belt at z = .9. */
	Random r(6660);
	constexpr double HALF = 2, W = 1.0;
	for (double k : {-1.0, 1.0}) {
		s.Box({k * W - .06, -HALF, -.14}, {k * W + .06, HALF, .08}, Steel, .015);
		s.Box({k * W - .05, -HALF, 1.12}, {k * W + .05, HALF, 1.26}, Steel, .015);
		for (int i = 0; i < 4; i++) {
			const double y = -HALF + i;
			s.Box({k * W - .045, y, .08}, {k * W + .045, y + .09, 1.12}, Steel, .01);
			s.Beam({k * W, y + .09, i % 2 == 0 ? .10 : 1.10}, {k * W, y + 1, i % 2 == 0 ? 1.10 : .10}, {1, 0, 0}, .05, .07, Steel, .008);
		}
	}
	for (int i = 0; i < 10; i++) s.Box({-W + .06, -HALF + i * .4 + .01, -.06}, {W - .06, -HALF + (i + 1) * .4 - .01, .0}, Vary(Oak, r, .1), .008);
	/* The belt lies in a trough on rollers, and comes back below. */
	const double x[] = {-.62, -.34, .34, .62}, z[] = {1.02, .90, .90, 1.02};
	for (int i = 0; i < 3; i++) { const V3 a{x[i], -HALF, z[i]}, b{x[i + 1], -HALF, z[i + 1]}, l{0, 2 * HALF, 0}, d{0, 0, -.03}; s.Quad(a, b, b + l, a + l, Rubber); s.Quad(b + d, a + d, a + d + l, b + d + l, Rubber); }
	s.Box({-.5, -HALF, .30}, {.5, HALF, .33}, Rubber, .005);
	for (int i = 0; i < 4; i++) { const double y = -HALF + .5 + i; s.Bar({-.7, y, .82}, {.7, y, .82}, .055, .055, 10, Zinc); s.Bar({-.8, y, .25}, {.8, y, .25}, .045, .045, 10, Zinc); for (double k : {-1.0, 1.0}) s.Box({k * .78 - .03, y - .04, .1}, {k * .78 + .03, y + .04, .95}, Iron, .006); }
	/* Roof of bent iron that is open on the sides. */
	constexpr int N = 12;
	for (int i = 0; i < 4; i++) for (double k : {-1.0, 1.0}) s.Box({k * W - .035, -HALF + i + .02, 1.25}, {k * W + .035, -HALF + i + .08, 1.95}, Steel, .008);
	for (int row = 0; row < 32; row++) for (int i = 0; i < N; i++) {
		const double y = -HALF + row * .125, q0 = 1.22 + (row % 2) * .035, q1 = 1.22 + ((row + 1) % 2) * .035;
		auto at = [&](int j, double q, double v) { const double t = .22 + (Pi - .44) * j / N; return V3{q * std::cos(t), v, 1.70 + (q - .25) * .62 * std::sin(t)}; };
		const Paint p = Steel.Times(1.02);
		s.Quad(at(i, q0, y), at(i + 1, q0, y), at(i + 1, q1, y + .125), at(i, q1, y + .125), p);
		s.Quad(at(i + 1, q0 - .03, y), at(i, q0 - .03, y), at(i, q1 - .03, y + .125), at(i + 1, q1 - .03, y + .125), p.Times(.6));
	}
}

void Trestle(Shape &s)
{
	/* 3 m high. It carries a belt that runs along y. */
	for (double k : {-1.0, 1.0}) {
		s.Box({k * 1.0 - .11, -.11, 0}, {k * 1.0 + .11, .11, 3}, Steel, .02);
		s.Beam({-k * .9, k * .04, .15}, {k * .9, k * .04, 2.7}, {0, 1, 0}, .07, .11, Steel, .01);
	}
	s.Box({-1.15, -.10, 2.75}, {1.15, .10, 2.95}, Steel, .02);
	s.Bar({0, -.12, 1.42}, {0, .12, 1.42}, .16, .16, 10, Steel);
}

void ConveyorHead(Shape &s)
{
	/* House at the upper end, over y from -1.6 to 1.6. The belt comes in from -y at z = .9. */
	Random r(6670);
	constexpr double W = 1.55, D = 1.6, H = 3.0;
	s.Box({-W, -D, -.25}, {W, D, .0}, Steel, .03);
	for (int side = 0; side < 4; side++) {
		const Placed placed(s, s.at.Turned(side * Pi / 2));
		const double x = side % 2 == 0 ? W : D, w = side % 2 == 0 ? D : W;
		const bool mouth = side == 3;
		for (int i = 0; i < 14; i++) {
			const double a = -w + 2 * w * i / 14, b = -w + 2 * w * (i + 1) / 14, m = (a + b) / 2;
			const Paint p = Vary(Board, r, .08);
			const bool gap = mouth ? std::abs(m) < .95 : std::abs(m) < .62;
			const double z0 = mouth ? 2.1 : 2.15;
			if (!gap || !mouth) s.Box({x - .08, a + .005, 0}, {x, b - .005, gap ? 1.15 : H}, p, .008);
			if (gap) s.Box({x - .08, a + .005, z0}, {x, b - .005, H}, p, .008);
		}
		if (side % 2 == 0) for (double k : {-1.0, 1.0}) s.Box({x - .1, k * w - (k > 0 ? .1 : .03), 0}, {x + .03, k * w + (k > 0 ? .03 : .1), H}, Steel, .01);
		if (!mouth) {
			s.Quad({x - .06, -.62, 1.15}, {x - .06, .62, 1.15}, {x - .06, .62, 2.15}, {x - .06, -.62, 2.15}, Glass);
			for (double y : {-.62, 0.0, .62}) s.Box({x - .06, y - .035, 1.15}, {x + .02, y + .035, 2.15}, White, .008);
			for (double z : {1.15, 1.65, 2.15}) s.Box({x - .06, -.66, z - .035}, {x + .025, .66, z + .035}, White, .008);
		}
	}
	for (double k : {-1.0, 1.0}) TilePlane(s, {k * (W + .25), k * -(D + .2), H - .10}, {k * (W + .25), k * (D + .2), H - .10}, {0, k * (D + .2), H + 1.0}, {0, k * -(D + .2), H + 1.0}, Cover::Slate, r);
	RidgeTiles(s, {0, -D - .2, H + 1.08}, {0, D + .2, H + 1.08}, Cover::Slate, r);
	for (double k : {-1.0, 1.0}) { const V3 o[] = {{0, -W, H - .02}, {0, W, H - .02}, {0, 0, H + .92}}; const Placed placed(s, s.at.Moved({0, k * (D - .05), 0}).Turned(k * Pi / 2)); s.Plate(o, -.04, .04, Board.Times(.95)); }
	/* Pipe that the goods fall through. */
	s.Bar({0, D - .6, -.2}, {0, D - .2, -2.2}, .42, .34, 14, Steel);
	s.Lathe({0, D - .19, -2.5}, {{.36, 0}, {.40, .05}, {.40, .3}, {.34, .36}}, 14, Iron);
}

/** Lump of coal or ore with flat faces. */
void Lump(Shape &s, V3 at, double size, const Paint &paint, Random &r)
{
	V3 p[6];
	const V3 way[] = {{1, 0, 0}, {0, 1, 0}, {-1, 0, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
	const double yaw = r.In(0, Pi / 2), tip = r.Around(.4);
	Frame f;
	f = f.Turned(yaw).Tipped(tip);
	for (int i = 0; i < 6; i++) { const double k = r.In(.75, 1.2); p[i] = at + f.Way(way[i]) * (size * k); }
	for (int i = 0; i < 4; i++) { const Paint q = Vary(paint, r, .16); s.Tri(p[i], p[(i + 1) % 4], p[4], q); s.Tri(p[(i + 1) % 4], p[i], p[5], q); }
}

void BeltGoods(Shape &s)
{
	/* 2 m of goods on a belt. */
	Random r(6680);
	for (int i = 0; i < 150; i++) { const double y = r.Around(1), x = r.Around(.42), z = .93 + (.45 - std::abs(x)) * r.In(.05, .35), size = r.In(.05, .12); Lump(s, {x, y, z}, size, Stuff, r); }
}

void Heap(Shape &s)
{
	/* 18 m wide and deep and 7 m high. */
	Random r(6690);
	constexpr int N = 72, ROWS = 26;
	auto high = [](double x, double y) {
		/* Two cones that ran into each other, with grooves. */
		const double t = std::atan2(y, x), wave = .35 * std::sin(t * 5 + 1) + .2 * std::sin(t * 11 + 2) + .12 * std::sin(t * 23);
		const double a = 7 - std::sqrt(x * x + y * y + .6) * (.82 + .03 * wave), b = 4.6 - std::sqrt((x - 3.6) * (x - 3.6) + (y - 2) * (y - 2) + .4) * .86, h = std::log(std::exp(a * 2.2) + std::exp(b * 2.2)) / 2.2;
		return h + .10 * std::sin(x * 2.1 + y) * std::sin(y * 1.7 - x);
	};
	auto edge = [&](double t) { double q = 4; while (q < 8.95 && high(q * std::cos(t), q * std::sin(t)) > -.05) q += .05; return q; };
	auto at = [&](int row, int i) { const double t = 2 * Pi * i / N, q = edge(t) * row / ROWS, x = q * std::cos(t), y = q * std::sin(t); return V3{x, y, row == ROWS ? -.8 : high(x, y)}; };
	auto out = [&](V3 p) { return Norm({high(p.x - .1, p.y) - high(p.x + .1, p.y), high(p.x, p.y - .1) - high(p.x, p.y + .1), .2}); };
	for (int row = 0; row < ROWS; row++) for (int i = 0; i < N; i++) {
		const V3 a = at(row, i), b = at(row + 1, i), c = at(row + 1, i + 1), d = at(row, i + 1);
		const Paint p = Vary(Stuff.Times(.8), r, .12);
		s.Tri(a, b, c, out(a), out(b), out(c), p);
		if (row > 0) s.Tri(a, c, d, out(a), out(c), out(d), p);
	}
	for (int i = 0; i < 4200; i++) {
		const double t = r.In(0, 2 * Pi), q = std::sqrt(r.Unit()) * edge(t) * .995, x = q * std::cos(t), y = q * std::sin(t), size = r.In(.06, .20) * (r.Chance(.06) ? 1.8 : 1);
		Lump(s, {x, y, high(x, y) + size * .2}, size, Stuff, r);
	}
	for (int i = 0; i < 260; i++) { const double t = r.In(0, 2 * Pi), q = edge(t) * r.In(.98, 1.05), size = r.In(.05, .14); Lump(s, {q * std::cos(t), q * std::sin(t), size * .3}, size, Stuff, r); }
}

void Silo(Shape &s)
{
	/* 3 m of staves, 6 m wide, with hoops. */
	Random r(6700);
	constexpr int N = 48;
	for (int i = 0; i < N; i++) {
		const Placed placed(s, s.at.Turned(2 * Pi * i / N));
		s.Box({2.72, -.19, 0}, {2.90 + r.Around(.006), .19, SILO_HIGH}, Vary(Board, r, .07), .025);
	}
	s.Lathe({0, 0, 0}, {{2.80, 0}, {2.80, SILO_HIGH}}, N, Board.Times(.5));
	for (double z : {.35, 1.35, 2.35}) {
		s.Lathe({0, 0, z}, {{2.88, 0}, {2.95, 0}, {2.95, .09}, {2.88, .09}}, N, Iron);
		const Placed placed(s, s.at.Turned(z * 1.9));
		s.Box({2.93, -.10, z - .04}, {3.04, .10, z + .13}, Iron, .015);
	}
	/* Ladder on the side of x. */
	for (double k : {-1.0, 1.0}) s.Box({3.02, k * .24 - .025, 0}, {3.07, k * .24 + .025, SILO_HIGH}, Iron, .006);
	for (int i = 0; i < 9; i++) s.Bar({3.045, -.23, .17 + i * SILO_HIGH / 9}, {3.045, .23, .17 + i * SILO_HIGH / 9}, .018, .018, 6, Iron);
}

void SiloTop(Shape &s)
{
	/* Roof of iron plates, 2.6 m high. */
	Random r(6710);
	constexpr int N = 24;
	const double q[] = {3.16, 2.86, 2.20, 1.25, .42}, z[] = {-.10, .62, 1.25, 1.75, 1.98};
	for (int i = 0; i < N; i++) {
		const double t = 2 * Pi * i / N, u = 2 * Pi * (i + 1) / N;
		const Paint p = Vary(Zinc.Times(1.25), r, .05);
		for (int k = 0; k < 4; k++) s.Quad(Round(t, q[k], z[k]), Round(u, q[k], z[k]), Round(u, q[k + 1], z[k + 1]), Round(t, q[k + 1], z[k + 1]), p);
		const V3 rib[] = {Round(t, q[0] + .02, z[0] + .02), Round(t, q[1] + .02, z[1] + .02), Round(t, q[2] + .02, z[2] + .03), Round(t, q[3] + .01, z[3] + .03), Round(t, q[4], z[4] + .03)};
		s.Tube(rib, .035, .028, 6, Zinc);
	}
	s.Lathe({0, 0, 0}, {{2.7, -.12}, {3.16, -.12}, {3.18, -.06}, {3.16, .0}}, 48, Zinc);
	s.Lathe({0, 0, 1.95}, {{.40, 0}, {.40, .34}, {.62, .34}, {.60, .42}, {.12, .62}, {.05, .70}, {.05, .92}, {0, .95}}, 20, Steel);
	/* Hatch, above the ladder. */
	const Placed placed(s, s.at.Moved({2.9, 0, .62}).Tipped(-.2));
	s.Box({-.6, -.36, -.35}, {.10, .36, .22}, Steel, .03);
	s.Box({.05, -.28, -.25}, {.14, .28, .15}, Iron, .02);
}

void Hoist(Shape &s)
{
	/* Small house of boards that sticks out of a wall, with a rope below it. */
	Random r(6720);
	constexpr double X = 1.9, W = .95, H = 2.1;
	for (double k : {-1.0, 1.0}) {
		for (int i = 0; i < 8; i++) s.Box({i * X / 8 + .005, k * W - .03, 0}, {(i + 1) * X / 8 - .005, k * W + .03, H}, Vary(Board, r, .07), .008);
		s.Beam({.05, k * (W - .06), -1.4}, {X - .25, k * (W - .06), -.05}, {0, 1, 0}, .13, .16, Oak, .015);
		s.Box({-.05, k * (W - .06) - .08, -.18}, {X + .05, k * (W - .06) + .08, .0}, Oak, .015);
		TilePlane(s, {k > 0 ? X + .3 : 0, k * (W + .25), H - .15}, {k > 0 ? 0 : X + .3, k * (W + .25), H - .15}, {k > 0 ? 0 : X + .3, 0, H + .75}, {k > 0 ? X + .3 : 0, 0, H + .75}, Cover::Pantile, r);
	}
	for (int i = 0; i < 8; i++) { const double y = -W + (i + .5) * W / 4; const bool gap = i >= 2 && i < 6; if (!gap) s.Box({X - .06, y - W / 8 + .005, 0}, {X, y + W / 8 - .005, H + .1}, Vary(Board, r, .07), .008); else s.Box({X - .06, y - W / 8 + .005, 1.6}, {X, y + W / 8 - .005, H + .1}, Vary(Board, r, .07), .008); }
	const V3 o[] = {{0, -W, H - .02}, {0, W, H - .02}, {0, 0, H + .70}};
	{ const Placed placed(s, s.at.Moved({X - .03, 0, 0})); s.Plate(o, -.03, .04, Board); }
	s.Quad({X - .10, -.48, 0}, {X - .10, .48, 0}, {X - .10, .48, 1.6}, {X - .10, -.48, 1.6}, Rubber.Times(.5));
	s.Quad({X, -W, 0}, {0, -W, 0}, {0, W, 0}, {X, W, 0}, Oak.Times(.6));
	RidgeTiles(s, {0, 0, H + .83}, {X + .3, 0, H + .83}, Cover::Pantile, r);
	s.Beam({X - .5, 0, 1.85}, {X + .75, 0, 1.85}, {0, 1, 0}, .14, .18, Oak, .015);
	s.Bar({X + .55, -.05, 1.62}, {X + .55, .05, 1.62}, .13, .13, 16, Iron);
}

void WindPump(Shape &s)
{
	/* Tower of 9 m for a wheel that lifts water. The wheel turns at x = .45, z = 9. */
	constexpr double HIGH = 8.6;
	auto leg = [&](int i, double z) { const double k = 1.25 - z / HIGH * 1.08, t = Pi / 4 + i * Pi / 2; return V3{k * std::cos(t) * 1.3, k * std::sin(t) * 1.3, z}; };
	for (int i = 0; i < 4; i++) {
		s.Beam(leg(i, -.5), leg(i, HIGH), {1, 0, 0}, .10, .10, Steel, .012);
		for (int k = 0; k < 5; k++) {
			const double a = .3 + k * 1.6, b = a + 1.6;
			s.Beam(leg(i, a), leg(i + 1, a), {0, 0, 1}, .06, .05, Steel, .006);
			s.Bar(leg(i, a), leg(i + 1, b), .016, .016, 5, Iron);
			s.Bar(leg(i + 1, a), leg(i, b), .016, .016, 5, Iron);
		}
	}
	s.Box({-.35, -.35, HIGH - .06}, {.35, .35, HIGH + .02}, Oak, .015);
	s.Bar({-.35, 0, 9}, {.42, 0, 9}, .10, .08, 12, Iron);
	s.Box({-.14, -.14, HIGH}, {.14, .14, 9.12}, Iron, .02);
	s.Bar({-.3, 0, 9}, {-1.7, 0, 9.05}, .03, .025, 8, Iron);
	const V3 tail[] = {{0, 1.6, 8.72}, {0, 2.7, 8.45}, {0, 2.55, 9.05}, {0, 2.7, 9.65}, {0, 1.6, 9.38}};
	{ const Placed placed(s, s.at.Turned(Pi / 2)); s.Plate(tail, -.015, .015, Steel); }
	s.Bar({0, 0, 9}, {0, 0, .2}, .022, .022, 6, Iron, false);
	s.Lathe({0, 0, -.4}, {{.42, 0}, {.42, .75}, {.34, .80}, {.10, .82}, {.10, 1.5}, {.13, 1.52}, {0, 1.56}}, 14, Rubble);
	const V3 spout[] = {{.05, 0, .95}, {.30, 0, .98}, {.52, 0, .95}, {.60, 0, .82}};
	s.Tube(spout, .05, .045, 8, Iron);
}

void WindWheel(Shape &s)
{
	const Placed placed(s, [&] { Frame f = s.at; const Frame g = f; f.x = g.y; f.y = g.z; f.z = g.x; return f; }());
	constexpr int N = 18;
	for (int i = 0; i < N; i++) {
		const double t = 2 * Pi * i / N, w = .20;
		const Frame f = s.at.Turned(t);
		const Placed blade(s, f);
		const V3 a{.52, -.055, -.05}, b{.52, .055, .05}, c{1.45, w * .8, .11}, d{1.45, -w * .8, -.11};
		const Paint p = i % 6 == 0 ? Made(Surface::Metal, 0xF3EAD6, .5) : Steel;
		s.Quad(a, d, c, b, p);
		const V3 n = Norm(Cross(c - a, b - d)) * -.012;
		s.Quad(a + n, b + n, c + n, d + n, p.Times(.9));
		if (i % 3 == 0) s.Bar({.06, 0, -.04}, {1.42, 0, -.02}, .016, .014, 6, Iron, false);
	}
	for (double q : {.55, 1.38}) s.Lathe({0, 0, -.045}, {{q - .02, 0}, {q + .01, -.015}, {q + .01, .015}, {q - .02, 0}}, 36, Iron);
	s.Lathe({0, 0, 0}, {{0, -.10}, {.10, -.10}, {.11, .06}, {.06, .12}, {0, .14}}, 14, Iron);
}

} // namespace

void MakeWorksPart(Shape &s, int i)
{
	switch (i) {
		case piece::STACK_FOOT: StackFoot(s); break;
		case piece::STACK: Stack(s); break;
		case piece::STACK_TOP: StackTop(s); break;
		case piece::COOLER: Cooler(s); break;
		case piece::HEADFRAME: Headframe(s); break;
		case piece::HEAD_CLAD: CladHead(s); break;
		case piece::WINDING_WHEEL: Wheel(s, 1.62, 12, Steel); break;
		case piece::CONVEYOR: Conveyor(s); break;
		case piece::TRESTLE: Trestle(s); break;
		case piece::CONVEYOR_HEAD: ConveyorHead(s); break;
		case piece::BELT_GOODS: BeltGoods(s); break;
		case piece::HEAP: Heap(s); break;
		case piece::SILO: Silo(s); break;
		case piece::SILO_TOP: SiloTop(s); break;
		case piece::HOIST: Hoist(s); break;
		case piece::WIND_PUMP: WindPump(s); break;
		default: WindWheel(s); break;
	}
}

} // namespace rv::art
