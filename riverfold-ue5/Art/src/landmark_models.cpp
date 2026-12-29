// Riverfold: pieces of lighthouses and transmitters. x points where the door looks, y to the left, and z = 0 is the ground.
#include "hull.h"
#include "rail_kit.h"
#include "rvart/landmark.h"

namespace rv::art {

namespace {

using namespace colour;
const Paint Tint = Made(Surface::Plain, 0xFFFFFF, .5, true), Lime = Made(Surface::Plaster, 0xF7F2E6, .85), Dark = Made(Surface::Metal, 0x343A40, .5), Pane = Made(Surface::Glass, 0x2C4452, .08), Bare = Made(Surface::Metal, 0xA3A7A8, .4), Red = Made(Surface::Plain, 0xC8402F, .5), Block = Made(Surface::Stone, 0xB9AF9F, .92), Prism = Made(Surface::Glass, 0xBFE0DC, .06), Mast = Made(Surface::Metal, 0xFFFFFF, .5, true);

/* ---- Lighthouse. ---- */

constexpr double TOWER = 19;
double Radius(double z) { return 1.72 + 1.05 * std::pow(std::max(0.0, 1 - z / TOWER), 1.45); }
Frame OnTower(const Shape &s, double angle, double z) { return s.at.Turned(angle).Moved({Radius(z), 0, z}); }

void LightTower(Shape &s, int look)
{
	Random r(9200 + look);
	const int sides = look == 2 ? 8 : look == 3 ? 24 : 40, rows = look == 2 ? 62 : look == 3 ? 40 : 45, split = look == 2 ? 5 : 1;
	auto on = [&](double t, double z) {
		double q = Radius(z);
		if (look == 2) { const double a = std::remainder(t, 2 * Pi / sides); q *= std::cos(Pi / sides) / std::cos(a) * 1.03; }
		return V3{q * std::cos(t), q * std::sin(t), z};
	};
	for (int row = 0; row < rows; row++) {
		const double z0 = TOWER * row / rows, z1 = TOWER * (row + 1) / rows;
		for (int i = 0; i < sides * split; i++) {
			const double shift = look == 2 ? Pi / sides : look == 3 ? (row % 2) * Pi / sides : 0, t0 = 2 * Pi * i / (sides * split) + shift, t1 = 2 * Pi * (i + 1) / (sides * split) + shift;
			const V3 p[] = {on(t0, z0), on(t1, z0), on(t1, z1), on(t0, z1)};
			Paint c = Lime;
			if (look == 1) c = (row / 9) % 2 ? Lime : Tint;
			else if (look == 2) c = Vary(RedBrick, r, .12);
			else if (look == 3) c = Vary(row < 14 ? Rubble : Lime, r, row < 14 ? .16 : .02);
			else if (row < 4) c = Tint;
			if (look == 2 || look == 3) s.Quad(p[0], p[1], p[2], p[3], c);
			else { const V3 n0{std::cos(t0), std::sin(t0), .05}, n1{std::cos(t1), std::sin(t1), .05}; s.Quad(p, {Norm(n0), Norm(n1), Norm(n1), Norm(n0)}, c); }
		}
	}
	/* Corners of pale stone on the one of brick, and rings around the others. */
	if (look == 2) for (int k = 0; k < 8; k++) for (int j = 0; j < 38; j++) { const double z = j * .5, t = Pi / 8 + k * Pi / 4; const Placed p(s, s.at.Turned(t).Moved({Radius(z + .25) * 1.03, 0, z})); const double w = j % 2 ? .13 : .21; s.Box({-.22, -w, .01}, {.03, w, .49}, Vary(Limestone, r, .06), .02); }
	auto band = [&](double z, double high, double out, const Paint &c) { s.Lathe({0, 0, z}, {{Radius(z) - .1, 0}, {Radius(z) + out, .02}, {Radius(z) + out, high - .02}, {Radius(z) - .1, high}}, look == 2 ? 24 : 40, c); };
	band(-.4, .95, look == 2 ? .22 : .16, look == 3 ? Rubble : Limestone);
	if (look != 2) for (double z : {6.4, 12.6}) band(z, .22, .07, look == 3 ? Limestone : Lime.Times(.97));
	/* Windows that follow the stairs. */
	for (int i = 0; i < 6; i++) {
		const double z = 4.1 + i * 2.55, angle = look == 2 ? (i * 3 % 8) * Pi / 4 : .5 + i * 1.15;
		const Placed p(s, OnTower(s, angle, z));
		s.Box({-.20, -.42, -.10}, {.09, .42, .02}, Limestone, .02);
		s.Box({-.20, -.36, .0}, {.06, .36, 1.18}, White, .02);
		for (double y : {-.15, .15}) for (double q : {.10, .62}) s.Box({.02, y - .13, q}, {.075, y + .13, q + .46}, Pane, .004);
		s.Box({-.20, -.44, 1.16}, {.13, .44, 1.30}, look == 1 ? White : Limestone, .025);
	}
	/* Door with a porch and steps. */
	{
		const Placed p(s, s.at.Moved({Radius(1.4), 0, 0}));
		s.Box({-.30, -1.02, -.3}, {.62, 1.02, .30}, Limestone, .03); s.Box({.60, -.85, -.3}, {.92, .85, .15}, Limestone, .03);
		for (double k : {-1.0, 1.0}) { s.Box({-.3, k * .76 - .16, .28}, {.42, k * .76 + .16, 2.62}, Limestone, .03); s.Lathe({.70, k * .82, .28}, {{.14, 0}, {.17, .22}, {.18, .23}, {.14, .25}, {0, .22}}, 14, Clay); for (int i = 0; i < 14; i++) { const double a = r.In(0, 2 * Pi), l = r.In(.10, .2); const V3 at{.70 + .06 * std::cos(a), k * .82 + .06 * std::sin(a), .51}; Leaf(s, at, Norm(V3{std::cos(a) * .7, std::sin(a) * .7, 1}), {std::cos(a), std::sin(a), 0}, l, .045, i % 3 ? Green : DeepGreen); if (i % 3 == 0) Bloom(s, at + V3{.07 * std::cos(a), .07 * std::sin(a), l * .8}, Norm(V3{std::cos(a), std::sin(a), 1}), .045, i % 2 ? Red : White); } }
		s.Box({-.3, -1.04, 2.60}, {.55, 1.04, 2.78}, Limestone, .03);
		{ const V3 roof[] = {{0, -1.12, 2.77}, {0, 1.12, 2.77}, {0, 0, 3.30}}; s.Plate(roof, -.3, .58, look == 3 ? Slate : Tint); }
		const Paint door = Made(Surface::Wood, look == 1 ? 0x2F5F73 : 0x3E7468, .5);
		s.Box({-.3, -.60, .28}, {.13, .60, 2.52}, White, .015); s.Box({.0, -.50, .32}, {.17, .50, 2.42}, door, .015);
		for (double z : {.48, 1.14}) for (double y : {-.24, .24}) s.Box({.15, y - .17, z}, {.19, y + .17, z + .5}, door.Times(1.2), .015);
		for (double y : {-.24, .24}) s.Box({.15, y - .17, 1.80}, {.185, y + .17, 2.28}, Pane, .01);
		s.Blob({.21, .40, 1.32}, {.035, .035, .035}, 10, Brass);
		Lantern(s, {.62, 0, 2.62}, .7);
	}
}

void LightRoom(Shape &s)
{
	/* The top of a lighthouse, 5 m high. The lens turns at z = 2, so there is no glass before it. */
	s.Lathe({0, 0, -.55}, {{1.70, 0}, {1.86, .12}, {1.90, .22}, {2.42, .48}, {2.62, .55}, {2.62, .72}, {0, .74}}, 40, Limestone);
	for (int i = 0; i < 16; i++) { const Placed p(s, s.at.Turned(2 * Pi * i / 16)); s.Box({1.70, -.09, -.72}, {2.40, .09, -.10}, Limestone.Times(.95), .03); }
	/* Railing. */
	constexpr int N = 32;
	for (double z : {.32, .72, 1.16}) { std::vector<V3> ring; for (int i = 0; i <= N; i++) { const double t = 2 * Pi * i / N; ring.push_back({2.50 * std::cos(t), 2.50 * std::sin(t), z}); } s.Tube(ring, z > 1 ? .035 : .018, z > 1 ? .035 : .018, 8, z > 1 ? Tint : Dark); }
	for (int i = 0; i < N; i++) { const double t = 2 * Pi * i / N; const V3 p{2.50 * std::cos(t), 2.50 * std::sin(t), 0}; const bool post = i % 4 == 0; s.Bar(p + V3{0, 0, .16}, p + V3{0, 0, post ? 1.24 : 1.14}, post ? .035 : .014, post ? .035 : .014, 8, post ? Tint : Dark); if (post) s.Blob(p + V3{0, 0, 1.28}, {.055, .055, .055}, 10, Brass); }
	/* Wall below the panes, with a small door and round holes for air. */
	s.Lathe({0, 0, .15}, {{1.42, 0}, {1.42, .72}, {1.50, .74}, {1.50, .84}, {0, .85}}, 32, Tint);
	{ const Placed p(s, s.at.Turned(2.4)); s.Box({1.30, -.34, .20}, {1.47, .34, .80}, White, .015); s.Blob({1.48, .22, .52}, {.03, .03, .03}, 8, Brass); }
	for (int i = 0; i < 6; i++) { const Placed p(s, s.at.Turned(i * Pi / 3)); s.Bar({1.38, 0, .55}, {1.45, 0, .55}, .09, .09, 14, Brass); }
	/* Posts and thin bars that cross. */
	constexpr int P = 12;
	auto at = [](double i, double z) { const double t = 2 * Pi * i / P; return V3{1.42 * std::cos(t), 1.42 * std::sin(t), z}; };
	for (int i = 0; i < P; i++) {
		s.Bar(at(i, .98), at(i, 3.20), .035, .035, 8, Dark);
		s.Bar(at(i, 1.72), at(i + 1, 1.72), .014, .014, 6, Dark, false); s.Bar(at(i, 2.46), at(i + 1, 2.46), .014, .014, 6, Dark, false);
	}
	/* Roof. */
	s.Lathe({0, 0, 3.10}, {{1.40, 0}, {1.66, .02}, {1.68, .12}, {1.48, .20}, {1.36, .42}, {1.08, .74}, {.66, 1.02}, {.26, 1.16}, {.20, 1.18}, {.20, 1.30}, {.28, 1.34}, {.28, 1.40}, {.10, 1.48}, {0, 1.50}}, 24, Tint);
	for (int i = 0; i < P; i++) { const double t = 2 * Pi * i / P; const V3 rib[] = {{1.50 * std::cos(t), 1.50 * std::sin(t), 3.30}, {1.38 * std::cos(t), 1.38 * std::sin(t), 3.53}, {1.10 * std::cos(t), 1.10 * std::sin(t), 3.85}, {.68 * std::cos(t), .68 * std::sin(t), 4.13}, {.27 * std::cos(t), .27 * std::sin(t), 4.27}}; s.Tube(rib, .026, .020, 6, Dark); }
	s.Bar({0, 0, 4.58}, {0, 0, 5.0}, .02, .012, 8, Dark); s.Blob({0, 0, 4.70}, {.07, .07, .07}, 12, Brass);
	{ const V3 arrow[] = {{0, .16, 4.80}, {0, .42, 4.90}, {0, .16, 5.0}}; s.Plate(arrow, -.01, .01, Brass); s.Beam({0, -.36, 4.90}, {0, .18, 4.90}, {1, 0, 0}, .018, .03, Brass, .002); s.Box({-.01, -.44, 4.82}, {.01, -.28, 4.98}, Brass, .002); }
}

void LightLens(Shape &s)
{
	/* Two large eyes of glass, along x and -x, around a lamp. z = 0 is their middle. */
	const Paint lamp = Made(Surface::Lamp, 0xFFF3CF, .3); // Not tinted: only then does it glow in the game.
	s.Lathe({0, 0, -1.0}, {{.34, 0}, {.34, .10}, {.62, .14}, {.80, .16}, {.80, .24}, {0, .25}}, 24, Brass);
	s.Lathe({0, 0, .74}, {{0, 0}, {.80, .01}, {.80, .09}, {.50, .14}, {.18, .26}, {0, .28}}, 24, Brass);
	for (int i = 0; i < 4; i++) { const Placed p(s, s.at.Turned(Pi / 4 + i * Pi / 2)); s.Box({.70, -.035, -.78}, {.77, .035, .76}, Brass, .008); }
	s.Lathe({0, 0, -.42}, {{0, 0}, {.14, .02}, {.20, .20}, {.22, .42}, {.20, .64}, {.14, .82}, {0, .84}}, 16, lamp);
	for (double k : {0.0, 1.0}) {
		const Placed p(s, s.at.Turned(k * Pi));
		/* Rings, each a bit further back. */
		s.Bar({.56, 0, 0}, {.80, 0, 0}, .19, .11, 24, lamp);
		for (int i = 0; i < 4; i++) {
			const double q = .27 + i * .12;
			constexpr int N = 28;
			for (int j = 0; j < N; j++) { const double t = 2 * Pi * j / N, u = 2 * Pi * (j + 1) / N; auto at = [&](double a, double w, double x) { return V3{x, w * std::cos(a), w * std::sin(a)}; }; const double front = .74 - i * .035; s.Quad(at(t, q - .045, front), at(u, q - .045, front), at(u, q + .045, front - .07), at(t, q + .045, front - .07), i % 2 ? Prism : Prism.Times(1.15)); s.Quad(at(t, q + .045, front - .07), at(u, q + .045, front - .07), at(u, q + .015, front - .13), at(t, q + .015, front - .13), Prism.Times(.8)); }
		}
	}
	/* Prisms on the sides. */
	for (double k : {-1.0, 1.0}) for (int i = 0; i < 7; i++) s.Beam({-.42, k * (.62 - .015 * std::abs(i - 3)), -.60 + i * .20}, {.42, k * (.62 - .015 * std::abs(i - 3)), -.60 + i * .20}, {0, 1, 0}, .09, .13, Prism, .03);
}

void LightBeam(Shape &s)
{
	/* Light in the air along x, 90 m long: one smooth cone without ends. Its colour fades to black, for a material that adds light. See LANDMARKS.md. */
	constexpr int N = 40, M = 100;
	constexpr double LONG = 90, R0 = .55, OPEN = .036;
	const Paint light = Made(Surface::Lamp, 0xFFE9B0, .6);
	auto far = [](int i) { return .8 + LONG * std::pow(static_cast<double>(i) / M, 1.6); };
	for (int i = 0; i < M; i++) {
		const double x0 = far(i), x1 = far(i + 1), m = (x0 + x1) / 2 / LONG, w0 = R0 + x0 * OPEN, w1 = R0 + x1 * OPEN, fade = std::max(0.0, 1 - m);
		const Paint p = light.Times(fade * fade / (1 + 4 * m));
		for (int k = 0; k < N; k++) {
			auto at = [&](int j, double x, double w) { const double t = 2 * Pi * j / N; return V3{x, w * std::cos(t), w * std::sin(t)}; };
			auto n = [&](int j) { const double t = 2 * Pi * j / N; return Norm({-OPEN, std::cos(t), std::sin(t)}); };
			s.Quad({at(k, x0, w0), at(k + 1, x0, w0), at(k + 1, x1, w1), at(k, x1, w1)}, {n(k), n(k + 1), n(k + 1), n(k)}, p);
		}
	}
}

/** Window in a wall that looks along x. */
void Opening(Shape &s, double wide, double high, const Paint &shutter)
{
	s.Box({-.05, -wide / 2 - .07, -.04}, {.04, wide / 2 + .07, high + .07}, White, .015);
	for (double y : {-1.0, 1.0}) for (int i = 0; i < 2; i++) s.Box({.0, y > 0 ? .02 : -wide / 2 + .02, .03 + i * high / 2}, {.05, y > 0 ? wide / 2 - .02 : -.02, high / 2 - .02 + i * high / 2}, Pane, .003);
	s.Box({-.05, -wide / 2 - .12, -.11}, {.13, wide / 2 + .12, -.03}, White, .015);
	for (double k : {-1.0, 1.0}) { s.Box({.0, k * (wide / 2 + .29) - .20, -.02}, {.05, k * (wide / 2 + .29) + .20, high + .04}, shutter, .012); for (int i = 0; i < 6; i++) s.Box({.03, k * (wide / 2 + .29) - .15, .08 + i * (high - .1) / 6}, {.065, k * (wide / 2 + .29) + .15, .14 + i * (high - .1) / 6}, shutter.Times(1.2), .004); }
}

void LightHome(Shape &s)
{
	/* 6.6 m along x and 4 m deep. The door is in the gable at x = 3.3. */
	Random r(9210);
	const Paint wall = Made(Surface::Plaster, 0xFFFFFF, .88, true), shutter = Made(Surface::Plain, 0x3F7480, .5);
	constexpr double L = 3.1, W = 1.9, H = 2.55, TOP = 4.45;
	s.Box({-L, -W, -.3}, {L, W, H}, wall, .02);
	s.Box({-L - .06, -W - .06, -.35}, {L + .06, W + .06, .28}, Rubble, .03);
	for (double k : {-1.0, 1.0}) { const V3 gable[] = {{0, -W, H - .01}, {0, W, H - .01}, {0, 0, TOP - .12}}; s.Plate(gable, k > 0 ? L - .2 : -L, k > 0 ? L : -L + .2, wall); }
	/* Roof, its boards and the chimney. */
	constexpr double E = W + .32, Z = H - .28, X = L + .28;
	for (double k : {-1.0, 1.0}) {
		const V3 a{0, k * E, Z - .06}, b{0, 0, TOP - .06}, d{X - .03, 0, 0};
		if (k < 0) s.Quad(a - d, a + d, b + d, b - d, Slate.Times(.6)); else s.Quad(a + d, a - d, b - d, b + d, Slate.Times(.6));
		if (k < 0) { s.Quad(b - d - V3{0, 0, .05}, b + d - V3{0, 0, .05}, a + d - V3{0, 0, .05}, a - d - V3{0, 0, .05}, Pine); TilePlane(s, {-X, -E, Z}, {X, -E, Z}, {X, 0, TOP}, {-X, 0, TOP}, Cover::Pantile, r); }
		else { s.Quad(b + d - V3{0, 0, .05}, b - d - V3{0, 0, .05}, a - d - V3{0, 0, .05}, a + d - V3{0, 0, .05}, Pine); TilePlane(s, {X, E, Z}, {-X, E, Z}, {-X, 0, TOP}, {X, 0, TOP}, Cover::Pantile, r); }
		for (double x : {-X, X}) s.Beam({x, k * (E - .02), Z - .10}, {x, k * .04, TOP - .10}, {1, 0, 0}, .05, .20, White, .012);
	}
	RidgeTiles(s, {-X, 0, TOP + .04}, {X, 0, TOP + .04}, Cover::Pantile, r);
	s.Box({-2.3, -.34, 3.6}, {-1.6, .34, 5.25}, RedBrick, .015); s.Box({-2.38, -.42, 5.05}, {-1.52, .42, 5.20}, Limestone, .02); for (double y : {-.16, .16}) s.Lathe({-1.95, y, 5.24}, {{.11, 0}, {.10, .36}, {.13, .38}, {.13, .43}, {.06, .44}, {0, .30}}, 14, Clay);
	/* Door, windows and a small roof above the door. */
	{
		const Placed p(s, s.at.Moved({L, 0, 0}));
		s.Box({-.05, -.58, .1}, {.05, .58, 2.22}, White, .015); s.Box({.0, -.48, .22}, {.09, .48, 2.12}, shutter, .015); s.Box({.07, -.34, 1.35}, {.105, .34, 1.95}, Pane, .01); s.Box({.07, -.34, .36}, {.11, .34, 1.15}, shutter.Times(1.2), .015); s.Blob({.13, .38, 1.18}, {.03, .03, .03}, 8, Brass);
		s.Box({-.02, -.75, -.3}, {.62, .75, .18}, Limestone, .03);
		s.Beam({.40, -.80, 2.42}, {.40, .80, 2.42}, {1, 0, .35}, .86, .06, Tint, .012); for (double k : {-1.0, 1.0}) s.Beam({.04, k * .70, 1.95}, {.62, k * .70, 2.32}, {0, 1, 0}, .06, .06, White, .008);
		Lantern(s, {.30, -.90, 2.25}, .6);
		const Placed q(s, s.at.Moved({0, 0, 2.95})); s.Bar({-.05, 0, .32}, {.04, 0, .32}, .30, .30, 20, White); s.Bar({.03, 0, .32}, {.05, 0, .32}, .23, .23, 20, Pane);
	}
	for (double k : {-1.0, 1.0}) for (double x : {-1.75, 1.35}) { const Placed p(s, s.at.Moved({x, k * W, 1.05}).Turned(k * Pi / 2)); Opening(s, .95, 1.05, shutter); }
	{ const Placed p(s, s.at.Moved({-L, 0, 1.05}).Turned(Pi)); Opening(s, 1.1, 1.05, shutter); }
	/* Rain barrel, and wood for the winter. */
	s.Lathe({-2.75, W + .42, -.02}, {{.24, 0}, {.30, .35}, {.24, .72}, {.20, .72}, {.20, .66}, {0, .66}}, 16, Oak); for (double z : {.12, .56}) s.Lathe({-2.75, W + .42, z}, {{.27, 0}, {.292, .01}, {.292, .05}, {.27, .06}}, 16, Dark);
	for (int row = 0; row < 3; row++) for (int i = 0; i < 6 - row; i++) s.Bar({.1 + (i + row * .5) * .19 - .5, W + .08, .10 + row * .165}, {.1 + (i + row * .5) * .19 - .5, W + .46, .10 + row * .165}, .09, .09, 8, Vary(Bark, r, .15));
}

void Picket(Shape &s, bool gate)
{
	/* 2 m along y, made to fit. x points outwards. */
	const Paint paint = Made(Surface::Wood, 0xFFFFFF, .6, true);
	if (gate) {
		for (double k : {-1.0, 1.0}) { s.Box({-.07, k * .93 - .07, -.3}, {.07, k * .93 + .07, 1.32}, paint, .015); s.Blob({0, k * .93, 1.38}, {.09, .09, .09}, 12, paint); }
		const Placed p(s, s.at.Moved({0, -.85, 0}).Turned(1.45)); // It stands open.
		for (double z : {.32, .82}) s.Box({-.045, 0, z}, {-.012, 1.5, z + .09}, paint, .008);
		for (int i = 0; i < 9; i++) { const double y = .09 + i * .165, top = 1.02 - .12 * std::sin(Pi * i / 8); const V3 o[] = {{0, y - .05, .12}, {0, y + .05, .12}, {0, y + .05, top}, {0, y, top + .07}, {0, y - .05, top}}; s.Plate(o, -.012, .014, paint); }
		return;
	}
	for (double k : {0.0}) s.Box({-.055, k - .055, -.3}, {.055, k + .055, 1.14}, paint, .012);
	for (double z : {.32, .82}) s.Box({-.045, -1, z}, {-.012, 1, z + .09}, paint, .006);
	for (int i = 0; i < 12; i++) { const double y = -.917 + i * .1667; const V3 o[] = {{0, y - .05, .10}, {0, y + .05, .10}, {0, y + .05, 1.02}, {0, y, 1.09}, {0, y - .05, 1.02}}; s.Plate(o, -.012, .014, paint); }
}

void LightPath(Shape &s)
{
	/* 1.7 m of flat stones. */
	Random r(9220);
	for (int i = 0; i < 3; i++) { double y = -.72; const double x = -.56 + i * .567; for (int k = 0; k < 2; k++) { const double wide = k == 0 ? r.In(.6, .85) : .72 - y; s.Box({x - .265 + r.Around(.015), y + .02, -.12}, {x + .265 + r.Around(.015), y + wide - .02, .035 + r.Around(.01)}, Vary(Limestone, r, .09), .03); y += wide; } }
	for (int i = 0; i < 16; i++) { const double x = r.Around(.8), a = r.In(0, 6), l = r.In(.08, .16); Leaf(s, {x, (i % 2 ? 1 : -1) * r.In(.74, .84), 0}, Norm(V3{std::cos(a) * .5, std::sin(a) * .5, 1}), {std::cos(a), std::sin(a), 0}, l, .03, i % 3 ? Green : DeepGreen); }
}

void LightGarden(Shape &s)
{
	/* Beds with vegetables, 5 m along x, and washing in the wind. */
	Random r(9230);
	for (int b = 0; b < 2; b++) {
		const double y = b == 0 ? -.75 : .85;
		s.Box({-2.3, y - .5, -.2}, {2.3, y + .5, .09}, Soil, .03);
		for (double k : {-1.0, 1.0}) s.Box({-2.38, y + k * .53 - .04, -.2}, {2.38, y + k * .53 + .04, .17}, Vary(Oak, r, .1), .012);
		for (double k : {-1.0, 1.0}) s.Box({k * 2.34 - .04, y - .49, -.2}, {k * 2.34 + .04, y + .49, .168}, Vary(Oak, r, .1), .012);
		for (int i = 0; i < 9; i++) for (double q : {-.24, .24}) {
			const V3 at{-2.0 + i * .5 + r.Around(.04), y + q, .08};
			if (b == 0) { for (int n = 0; n < 9; n++) { const double a = 2 * Pi * n / 9 + r.Around(.2); Leaf(s, at, Norm(V3{std::cos(a), std::sin(a), n % 2 ? .5 : 1.1}), {-std::sin(a) * .2, std::cos(a) * .2, 1}, .20, .15, Vary(n % 2 ? Green : Made(Surface::Leaf, 0x9CC06A, .75), r, .1)); } s.Blob(at + V3{0, 0, .09}, {.075, .075, .075}, 10, Made(Surface::Leaf, 0xB4D07E, .7)); }
			else { for (int n = 0; n < 6; n++) { const double a = r.In(0, 6); Leaf(s, at, Norm(V3{std::cos(a) * .5, std::sin(a) * .5, 1}), {std::cos(a), std::sin(a), 0}, r.In(.22, .36), .05, n % 2 ? Green : DeepGreen); } if (i % 2) s.Blob(at + V3{.02, 0, .015}, {.055, .055, .05}, 10, Made(Surface::Plain, 0xE07A2E, .6)); }
		}
	}
	for (double x : {-2.3, 2.3}) { s.Bar({x, 0.05, -.3}, {x, 0.05, 2.05}, .045, .04, 10, Pine); s.Box({x - .03, -.25, 1.93}, {x + .03, .35, 2.0}, Pine, .01); }
	s.Bar({-2.3, .05, 1.96}, {2.3, .05, 1.92}, .008, .008, 5, White, false);
	const uint32_t cloth[] = {0xF6F1E4, 0x7FA9C8, 0xD9584A, 0xF6F1E4, 0xE0B04A};
	for (int i = 0; i < 5; i++) {
		const double x = -1.8 + i * .78, w = i == 0 || i == 3 ? .62 : .42, h = i == 0 || i == 3 ? .85 : .5; const Paint c = Made(Surface::Cloth, cloth[i], .85);
		constexpr int N = 5; auto at = [&](double u, double v, double side) { return V3{x + u * w, .05 + side * .008 + v * v * (.10 + .04 * std::sin(u * 7 + i)), 1.95 - v * h}; };
		for (int k = 0; k < N; k++) for (int j = 0; j < N; j++) { const double u0 = k / double(N), u1 = (k + 1) / double(N), v0 = j / double(N), v1 = (j + 1) / double(N); s.Quad(at(u1, v1, 1), at(u0, v1, 1), at(u0, v0, 1), at(u1, v0, 1), c); s.Quad(at(u0, v1, -1), at(u1, v1, -1), at(u1, v0, -1), at(u0, v0, -1), c); }
	}
}

void LightBoat(Shape &s)
{
	/* A small boat, upside down on two blocks, with oars. x is its length. */
	Random r(9240);
	for (double x : {-.8, .8}) s.Box({x - .08, -.6, -.1}, {x + .08, .6, .16}, Oak, .015);
	constexpr int N = 14, M = 10;
	auto at = [](double u, double v) { const double w = .66 * std::pow(std::max(0.0, 1 - std::pow(std::abs(2 * u - 1), 2.6)), .6), h = .50 + .06 * std::cos((u - .5) * Pi); const double t = Pi * v; return V3{-1.7 + 3.4 * u, w * std::cos(t), .16 + h * std::pow(std::sin(t), .7) * (.55 + .45 * std::min(1.0, w / .4))}; };
	for (int i = 0; i < N; i++) for (int j = 0; j < M; j++) { const double u0 = .02 + .96 * i / N, u1 = .02 + .96 * (i + 1) / N, v0 = double(j) / M, v1 = double(j + 1) / M; const V3 a = at(u0, v0), b = at(u1, v0), c = at(u1, v1), d = at(u0, v1); const bool rim = j == 0 || j == M - 1; const Paint p = rim ? White : Vary(Tint, r, .02); s.Quad(b, c, d, a, p); }
	s.Beam({-1.55, 0, .74}, {1.55, 0, .74}, {0, 1, 0}, .06, .10, Oak, .012);
	for (double k : {-1.0, 1.0}) { s.Bar({-1.1, k * .92, .03}, {1.0, k * .86, .03}, .022, .022, 8, Pine); s.Box({.98, k * .86 - .07, .015}, {1.45, k * .86 + .07, .045}, Pine, .01); }
}

/* ---- Transmitter. ---- */

void MastFoot(Shape &s) { s.Box({-.8, -.8, -1.0}, {.8, .8, .28}, Block, .05); s.Box({-.42, -.42, .27}, {.42, .42, .34}, Bare, .01); for (double x : {-.32, .32}) for (double y : {-.32, .32}) s.Bar({x, y, .33}, {x, y, .46}, .035, .035, 6, Dark); }

void MastPart(Shape &s)
{
	/* 6 m wide below, 4.8 m above, and 19.2 m high. Every part has this shape. */
	constexpr double A = 3, B = 2.4, H = 19.2;
	constexpr int ROWS = 4;
	/* Rows get lower and narrower at the same rate. */
	double z[ROWS + 1], w[ROWS + 1];
	for (int i = 0; i <= ROWS; i++) { w[i] = A * std::pow(B / A, double(i) / ROWS); z[i] = H * (A - w[i]) / (A - B); }
	for (double x : {-1.0, 1.0}) for (double y : {-1.0, 1.0}) { s.Beam({x * A, y * A, 0}, {x * B, y * B, H}, {1, 0, 0}, .24, .24, Mast, .02); s.Box({x * A - .20, y * A - .20, .0}, {x * A + .20, y * A + .20, .10}, Mast.Times(.85), .01); }
	for (int side = 0; side < 4; side++) {
		const Placed p(s, s.at.Turned(side * Pi / 2));
		for (int i = 0; i < ROWS; i++) {
			const double a = w[i], b = w[i + 1], z0 = z[i] + (i == 0 ? .12 : 0), z1 = z[i + 1], share = a / (a + b), mid = z0 + (z1 - z0) * share, m = a + (b - a) * share;
			for (double k : {-1.0, 1.0}) { s.Beam({a + k * .045, k * -a, z0}, {b + k * .045, k * b, z1}, {1, 0, 0}, .07, .13, Mast, .006); s.Beam({(m + b) / 2, k * m * .5, (mid + z1) / 2}, {(m + b) / 2, k * (m + b) / 2, (mid + z1) / 2}, {1, 0, 0}, .06, .09, Mast, .005); s.Beam({(m + a) / 2, k * m * .5, (mid + z0) / 2}, {(m + a) / 2, k * (m + a) / 2, (mid + z0) / 2}, {1, 0, 0}, .06, .09, Mast, .005); }
			s.Beam({b, -b, z1 - .06}, {b, b, z1 - .06}, {1, 0, 0}, .10, .12, Mast, .008);
			s.Box({m - .05, -.17, mid - .17}, {m + .05, .17, mid + .17}, Mast.Times(.9), .008);
		}
	}
	/* Ladder in a cage, and cables, along a leg-side that leans. */
	auto on = [&](double t, double x, double y) { return V3{-(A + (B - A) * t) + x * (1 - .2 * t), y * (1 - .2 * t), H * t}; };
	for (double y : {-.22, .22}) s.Bar(on(0, .35, y), on(1, .35, y), .03, .025, 6, Bare);
	for (int i = 0; i < 48; i++) { const double t = (i + .5) / 48; s.Bar(on(t, .35, -.22), on(t, .35, .22), .015, .015, 5, Bare, false); }
	for (int i = 0; i < 12; i++) { const double t = (i + .5) / 12; std::vector<V3> hoop; for (int k = 0; k <= 8; k++) { const double u = Pi * k / 8; hoop.push_back(on(t, .35 + .62 * std::sin(u), .36 * std::cos(u))); } s.Tube(hoop, .018, .018, 5, Bare); }
	for (int i = 0; i < 4; i++) s.Bar(on(0, .25, .62 + i * .11), on(1, .25, .62 + i * .11), .04, .032, 7, Dark);
}

void MastTop(Shape &s)
{
	/* 15.4 m from the last part up to 95 m, with aerials around a tube. */
	constexpr double TOP = 95 - 96 * (1 - .16777216);
	s.Box({-.72, -.72, -.02}, {.72, .72, .08}, Bare, .01);
	for (int i = 0; i < 4; i++) { const Placed p(s, s.at.Turned(i * Pi / 2)); for (double z : {.55, 1.05}) s.Bar({.69, -.69, z}, {.69, .69, z}, .02, .02, 6, Mast); s.Bar({.69, .69, .05}, {.69, .69, 1.08}, .025, .025, 6, Mast); s.Beam({.62, 0, .08}, {.18, 0, 1.5}, {0, 1, 0}, .08, .08, Mast, .008); }
	s.Bar({0, 0, .05}, {0, 0, 7.6}, .20, .18, 16, Mast); s.Bar({0, 0, 7.55}, {0, 0, TOP - .62}, .13, .09, 14, White);
	for (double z : {1.5, 4.5, 7.5, 10.6}) s.Lathe({0, 0, z}, {{.12, 0}, {.27, .02}, {.27, .09}, {.12, .11}}, 16, Bare);
	for (int row = 0; row < 5; row++) for (int i = 0; i < 4; i++) { const Placed p(s, s.at.Turned(i * Pi / 2 + (row % 2) * Pi / 4).Moved({0, 0, 2.1 + row * 1.12})); s.Bar({.17, 0, .3}, {.72, 0, .3}, .022, .022, 6, Bare); s.Bar({.72, 0, -.12}, {.72, 0, .72}, .026, .026, 8, White); s.Bar({.46, -.24, .3}, {.46, .24, .3}, .016, .016, 6, Bare); }
	for (int row = 0; row < 4; row++) for (double k : {-1.0, 1.0}) { const Placed p(s, s.at.Moved({0, 0, 8.4 + row * 1.45}).Turned(row * Pi / 2)); const V3 ring[] = {{k * .10, 0, 0}, {k * .45, 0, 0}, {k * .62, .14, .10}, {k * .62, .30, .36}, {k * .50, .22, .62}, {k * .42, -.05, .68}}; s.Tube(ring, .02, .02, 6, Bare); }
	s.Box({-.12, -.30, TOP - .66}, {.12, .30, TOP - .58}, Dark, .01);
	s.Bar({0, 0, TOP - .6}, {0, 0, TOP}, .018, .008, 6, Bare);
}

void MastFloor(Shape &s)
{
	/* Around the mast where it is 6 m wide: made smaller with it, but as high as it is. */
	for (int i = 0; i < 4; i++) {
		const Placed p(s, s.at.Turned(i * Pi / 2));
		s.Box({2.75, -3.80, -.04}, {3.80, 2.75, .04}, Bare, .008);
		for (double z : {.55, 1.05}) s.Bar({3.72, -3.72, z}, {3.72, 3.72, z}, .035, .035, 6, Mast);
		for (int k = 0; k < 6; k++) { const double y = -3.72 + k * 1.24; s.Bar({3.72, y, .0}, {3.72, y, 1.08}, .04, .04, 6, Mast); }
		s.Beam({2.9, -2.9, -1.2}, {3.7, -3.7, -.05}, {0, 0, 1}, .1, .1, Mast, .01);
	}
}

void MastDish(Shape &s)
{
	/* 1.7 m wide, and looks along x. x = 0 is the mast. */
	s.Bar({-.10, 0, -.7}, {-.10, 0, .7}, .05, .05, 10, Bare); s.Bar({-.10, 0, 0}, {.26, 0, 0}, .07, .07, 10, Bare); for (double z : {-.5, .5}) s.Bar({-.10, 0, z}, {.24, 0, z * .5}, .025, .025, 6, Bare);
	const Placed p(s, AlongX(s.at.Moved({.20, 0, 0})));
	s.Lathe({0, 0, 0}, {{.10, 0}, {.42, .06}, {.70, .18}, {.85, .32}, {.87, .34}, {.87, .74}, {.84, .75}, {0, .75}}, 28, White);
	s.Lathe({0, 0, .745}, {{.30, 0}, {.30, .012}, {0, .012}}, 24, Red);
}

void MastLamp(Shape &s) { s.Lathe({0, 0, -.12}, {{.09, 0}, {.09, .10}, {.06, .12}}, 14, Dark); s.Lathe({0, 0, -.01}, {{.085, 0}, {.095, .06}, {.08, .18}, {.04, .23}, {0, .24}}, 16, Made(Surface::Lamp, 0xFFFFFF, .25, true)); }

void MastHut(Shape &s)
{
	/* 4 m along x and 2.7 m deep. The door looks along x. */
	const Paint wall = Made(Surface::Plaster, 0xFFFFFF, .88, true), roof = Made(Surface::Metal, 0x6E8389, .45), door = Made(Surface::Metal, 0x3F6F86, .5);
	s.Box({-2.2, -1.5, -.4}, {2.7, 1.5, .12}, Block, .03);
	s.Box({-2.0, -1.3, .10}, {2.0, 1.3, 2.62}, wall, .025);
	for (double k : {-1.0, 1.0}) s.Beam({0, k * .78, 2.81}, {0, k * -.002, 3.06}, {1, 0, 0}, 4.5, .07, roof, .015);
	for (double k : {-1.0, 1.0}) s.Beam({0, k * 1.62, 2.54}, {0, k * .76, 2.815}, {1, 0, 0}, 4.5, .07, roof, .015);
	for (double k : {-1.0, 1.0}) { const V3 g[] = {{0, -1.3, 2.60}, {0, 1.3, 2.60}, {0, 0, 3.0}}; s.Plate(g, k > 0 ? 1.85 : -2.0, k > 0 ? 2.0 : -1.85, wall); }
	s.Box({1.98, -.55, .12}, {2.04, .55, 2.22}, White, .01); s.Box({2.0, -.46, .16}, {2.08, .46, 2.13}, door, .012); s.Bar({2.10, .32, 1.05}, {2.10, .32, 1.30}, .018, .018, 8, Bare);
	{ const V3 tri[] = {{0, -.17, -.12}, {0, .17, -.12}, {0, 0, .18}}; const Placed p(s, s.at.Moved({2.075, 0, 1.68})); s.Plate(tri, 0, .02, Made(Surface::Plain, 0xF2B92E, .6)); s.Beam({.024, .03, .09}, {.024, -.03, 0}, {1, 0, 0}, .01, .03, Dark, .001); s.Beam({.024, .03, -.0}, {.024, -.01, -.09}, {1, 0, 0}, .01, .03, Dark, .001); }
	Lantern(s, {2.20, -.80, 2.50}, .6);
	/* Coolers behind it, and a window. */
	for (double x : {-1.2, .1}) { s.Box({x - .42, 1.29, .60}, {x + .42, 1.66, 1.42}, White, .03); const Placed p(s, s.at.Moved({x, 1.66, 1.01}).Turned(Pi / 2)); s.Bar({-.02, 0, 0}, {.02, 0, 0}, .32, .32, 22, Dark); s.Bar({.01, 0, 0}, {.05, 0, 0}, .07, .07, 12, White); for (int i = 0; i < 5; i++) { const double t = 2 * Pi * i / 5; s.Beam({.03, .06 * std::cos(t), .06 * std::sin(t)}, {.03, .29 * std::cos(t), .29 * std::sin(t)}, {1, 0, 0}, .015, .08, Bare, .003); } }
	{ const Placed p(s, s.at.Moved({.9, 1.30, 1.2}).Turned(Pi / 2)); s.Box({-.04, -.42, 0}, {.03, .42, .9}, White, .012); s.Box({.0, -.35, .07}, {.04, .35, .83}, Pane, .004); for (int i = 0; i < 5; i++) s.Bar({.06, -.28 + i * .14, .02}, {.06, -.28 + i * .14, .88}, .012, .012, 6, Dark); }
}

void MastCable(Shape &s)
{
	/* A tray for cables from the hut at y = 1.05 to the mast at y = -.1. */
	for (double y : {0.1, .9}) { s.Bar({-.35, y, -.3}, {-.35, y, 2.42}, .04, .04, 8, Bare); s.Bar({.35, y, -.3}, {.35, y, 2.42}, .04, .04, 8, Bare); s.Box({-.40, y - .03, 2.38}, {.40, y + .03, 2.44}, Bare, .006); }
	s.Box({-.36, -.5, 2.43}, {.36, 1.1, 2.47}, Bare, .006); for (double x : {-.36, .36}) s.Box({x - .02, -.5, 2.43}, {x + .02, 1.1, 2.56}, Bare, .006);
	for (int i = 0; i < 5; i++) s.Bar({-.24 + i * .12, -.5, 2.51}, {-.24 + i * .12, 1.1, 2.51}, .042, .042, 8, Dark);
}

void MastFence(Shape &s, bool gate)
{
	/* 2 m along y, made to fit: wire between posts. x points outwards. */
	for (double y : {-1.0, 0.0}) if (!gate || y < 0) s.Bar({0, y, -.4}, {0, y, 1.98}, .03, .03, 8, Bare);
	if (gate) s.Bar({0, 1, -.4}, {0, 1, 2.0}, .034, .034, 8, Bare);
	/* Bars that slant both ways, between pipes. */
	auto panel = [&](double half) {
		for (double z : {.08, 1.86}) s.Bar({0, -half, z}, {0, half, z}, .02, .02, 6, Bare);
		const double high = 1.78, step = .16;
		for (double k : {-1.0, 1.0}) for (double c = -half - high; c < half; c += step) { const double a = std::max(-half, c), b = std::min(half, c + high); if (b - a < .03) continue; s.Bar({k * .004, k * a, .08 + a - c}, {k * .004, k * b, .08 + b - c}, .0045, .0045, 4, Bare, false); }
	};
	if (!gate) { panel(1); for (double z : {2.04, 2.14}) s.Bar({z * .25 - .47, -1, z}, {z * .25 - .47, 1, z}, .006, .006, 4, Dark, false); return; }
	/* Two halves, both open. */
	for (double k : {-1.0, 1.0}) {
		const Placed p(s, s.at.Moved({0, k * .95, 0}).Turned(k * -1.48).Moved({0, k * -.93, 0}));
		panel(.90);
		for (double y : {-.90, .90}) s.Bar({0, y, .06}, {0, y, 1.88}, .024, .024, 6, Bare);
		s.Box({.01, -.28, 1.0}, {.03, .28, 1.4}, Made(Surface::Plain, 0xF2B92E, .6), .006); s.Box({.025, -.18, 1.17}, {.036, .18, 1.23}, Dark, .002);
	}
}

} // namespace

void MakeLandmark(Shape &s, int i)
{
	switch (i) {
		case piece::LIGHT_TOWER: case piece::LIGHT_TOWER_BANDS: case piece::LIGHT_TOWER_BRICK: case piece::LIGHT_TOWER_STONE: LightTower(s, i - piece::LIGHT_TOWER); break;
		case piece::LIGHT_ROOM: LightRoom(s); break;
		case piece::LIGHT_LENS: LightLens(s); break;
		case piece::LIGHT_BEAM: LightBeam(s); break;
		case piece::LIGHT_HOME: LightHome(s); break;
		case piece::LIGHT_FENCE: Picket(s, false); break;
		case piece::LIGHT_GATE: Picket(s, true); break;
		case piece::LIGHT_PATH: LightPath(s); break;
		case piece::LIGHT_GARDEN: LightGarden(s); break;
		case piece::LIGHT_BOAT: LightBoat(s); break;
		case piece::MAST_FOOT: MastFoot(s); break;
		case piece::MAST_PART: MastPart(s); break;
		case piece::MAST_TOP: MastTop(s); break;
		case piece::MAST_FLOOR: MastFloor(s); break;
		case piece::MAST_DISH: MastDish(s); break;
		case piece::MAST_LAMP: MastLamp(s); break;
		case piece::MAST_HUT: MastHut(s); break;
		case piece::MAST_CABLE: MastCable(s); break;
		case piece::MAST_FENCE: MastFence(s, false); break;
		default: MastFence(s, true); break;
	}
}

} // namespace rv::art
