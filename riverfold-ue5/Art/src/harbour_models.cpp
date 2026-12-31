// Riverfold: models of docks, shipyards and buoys.
#include "ship_kit.h"

namespace rv::art {

namespace {

using colour::Limestone, colour::Rubble, colour::Oak, colour::Pine, colour::Iron, colour::Glass, colour::Clay, colour::Brass;
const Paint Wall = Made(Surface::Brick, 0xFFFFFF, .9, true), Boards = Made(Surface::Wood, 0xFFFFFF, .8, true), Trim = Made(Surface::Plain, 0xF6F1E4, .55), Steel = Made(Surface::Metal, 0xFFFFFF, .5, true), Pile = Made(Surface::Wood, 0x6B4E3A, .9), Tint = Made(Surface::Plain, 0xFFFFFF, .5, true);

/* ---- The deck: 10 x 10 m, with its top at z = 0, on piles. ---- */

Paint Tinted(Paint p) { p.tinted = true; return p; } ///< The streets of a harbour are darker than its yards.

void Deck(Shape &s, bool wood)
{
	Random r(wood ? 9701 : 9702);
	if (wood) for (int i = 0; i < 40; i++) { double y = -5; while (y < 4.99) { double e = y + r.In(3, 5); if (5 - e < 1.5) e = 5; s.Box({-5 + i * .25 + .006, y + .006, -.09}, {-4.75 + i * .25 - .006, e - .006, r.In(-.008, .0)}, Vary(Pine.Times(.92), r, .13), .008); y = e; } }
	else {
		s.Box({-5, -5, -.5}, {5, 5, -.10}, Rubble.Times(.7), .01);
		for (int i = 0; i < 10; i++) { double y = -5 - (i % 2 ? .0 : .0); int k = 0; while (y < 4.99) { double e = y + (k++ == 0 && i % 2 ? .75 : 1.4286); if (5 - e < .4) e = 5; s.Box({-5 + i + .008, y + .008, -.14}, {-4 + i - .008, e - .008, r.In(-.012, 0)}, Tinted(Vary(i == 0 || i == 9 ? Made(Surface::Stone, 0xC79A72, .9) : i == 4 || i == 5 ? Made(Surface::Stone, 0xD8BE98, .9) : Limestone.Times(.74), r, .09)), .025); y = e; } }
	}
	for (double x : {-2.5, 2.5}) s.Box({x - .16, -5, wood ? -.46 : -.95}, {x + .16, 5, wood ? -.08 : -.49}, wood ? Pile.Times(1.1) : Limestone.Times(.75), .01);
	for (double x : {-2.5, 2.5}) for (double y : {-2.5, 2.5}) {
		s.Bar({x, y, -7.5}, {x, y, wood ? -.44 : -.93}, wood ? .19 : .34, wood ? .17 : .34, 12, wood ? Vary(Pile, r, .1) : Limestone.Times(.8), false);
		if (wood && y < 0) { s.Beam({x, y, -1.9}, {x, y + 5, -.6}, {1, 0, 0}, .07, .20, Pile, .01); }
	}
}

/** 5 m of the side for ships: x = 0 is its outside, and z = 0 its top. */
void Quay(Shape &s, bool wood)
{
	Random r(wood ? 9711 : 9712);
	if (wood) {
		s.Box({-.34, -2.5, -.02}, {-.06, 2.5, .22}, Oak, .03);
		for (int i = 0; i < 3; i++) s.Box({-.14, -2.5, -.62 - i * .55}, {-.05, 2.5, -.30 - i * .55}, Vary(Pile, r, .1), .015);
		for (double y : {-1.9, -.6, .7, 2.0}) { s.Bar({-.17, y, -5}, {-.17, y, .55}, .17, .15, 12, Vary(Pile.Times(1.15), r, .1)); s.Lathe({-.17, y, .54}, {{.165, 0}, {.165, .05}, {0, .09}}, 12, Trim); }
	} else {
		for (int i = 0; i < 4; i++) s.Box({-.75, -2.5 + i * 1.25 + .008, -.45}, {0, -1.25 + i * 1.25 - .008, .02}, Vary(Limestone, r, .05), .06);
		for (int row = 0; row < 7; row++) for (int i = 0; i < 4; i++) s.Box({-.6, -2.5 + i * 1.25 + (row % 2 ? 0 : 0) + .008, -.45 - (row + 1) * .5 + .008}, {-.08, -1.25 + i * 1.25 - .008, -.45 - row * .5 - .008}, Vary(Rubble.Times(row > 2 ? .7 : 1), r, .1), .03);
		s.Box({-5, -2.5, -4}, {-.12, 2.5, -.44}, Rubble.Times(.6), .01);
	}
	const Placed p(s, AlongY(s.at.Moved({.06 - .10, 0, -1.05})));
	s.Lathe({0, 0, -.13}, {{.20, .02}, {.34, 0}, {.42, .06}, {.42, .20}, {.34, .26}, {.20, .24}, {.20, .02}}, 20, vehicle::Rubber);
	s.Bar({.38, 0, 0}, {1.03, 0, -.12}, .02, .02, 6, Iron, false);
}

void QuayRail(Shape &s)
{
	/* 5 m, with x outwards. */
	for (double y : {-1.9, .6}) { s.Box({-.08, y - .08, -.4}, {.08, y + .08, 1.08}, Tint, .02); s.Box({-.10, y - .10, 1.06}, {.10, y + .10, 1.13}, Trim, .02); }
	for (double z : {.38, .72}) s.Box({-.035, -2.5, z - .05}, {.035, 2.5, z + .05}, Tint, .012);
	s.Box({-.07, -2.5, .98}, {.07, 2.5, 1.05}, Tint, .015);
}

void RingPost(Shape &s) { s.Box({-.06, -.06, -.1}, {.06, .06, 1.55}, Trim, .015); s.Box({-.02, -.42, .72}, {.03, .42, 1.52}, Made(Surface::Plain, 0xD0402F, .5), .02); LifeRing(s, {.03, 0, 1.14}, 0, .27); }

void HarbourLight(Shape &s)
{
	s.Lathe({0, 0, -.1}, {{1.35, 0}, {1.35, .35}, {1.25, .42}, {1.05, .44}}, 28, Limestone);
	const double z[] = {.3, 1.7, 3.1, 4.5, 5.9};
	for (int i = 0; i < 4; i++) { const double a = 1.0 - i * .11, b = 1.0 - (i + 1) * .11; s.Lathe({0, 0, z[i]}, {{a, 0}, {b, 1.4}}, 30, i % 2 ? Trim : Tint); }
	s.Lathe({0, 0, 5.88}, {{.56, 0}, {1.05, .12}, {1.10, .16}, {1.10, .26}, {0, .27}}, 28, Trim);
	std::vector<V3> ring; for (int i = 0; i <= 12; i++) ring.push_back({1.02 * std::cos(2 * Pi * i / 12), 1.02 * std::sin(2 * Pi * i / 12), 6.14}); Railing(s, std::span(ring).first(12), .8, ship::Black); s.Bar(ring[11] + V3{0, 0, .8}, ring[0] + V3{0, 0, .8}, .032, .032, 6, Oak, false);
	s.Lathe({0, 0, 6.14}, {{.46, 0}, {.46, .30}, {.42, .32}}, 20, Tint);
	s.Lathe({0, 0, 6.44}, {{.40, 0}, {.40, 1.1}}, 16, Glass); s.Blob({0, 0, 7.0}, {.44, .44, .30}, 18, colour::Light);
	for (int i = 0; i < 8; i++) { const double a = Pi / 4 * i; s.Bar({.43 * std::cos(a), .43 * std::sin(a), 6.44}, {.43 * std::cos(a), .43 * std::sin(a), 7.55}, .025, .025, 6, ship::Black, false); }
	s.Lathe({0, 0, 7.52}, {{.62, 0}, {.60, .08}, {.34, .42}, {.10, .60}, {.06, .75}, {0, .76}}, 24, Tint); s.Blob({0, 0, 8.33}, {.09, .09, .09}, 10, Brass);
	s.Box({.85, -.36, .32}, {1.03, .36, 2.0}, Oak, .03); s.Box({.70, -.46, .30}, {1.0, .46, 2.12}, Trim, .03);
	for (double h : {3.6}) for (int i = 0; i < 3; i++) { const double a = 2 * Pi / 3 * i + .4; const Placed p(s, s.at.Turned(a)); s.Box({.60, -.17, h}, {.80, .17, h + .55}, Glass, .03); s.Box({.62, -.24, h - .07}, {.785, .24, h + .62}, Trim, .03); }
}

/** Boards on a wall that looks along x. */
void Clad(Shape &s, double x, double y0, double y1, double z0, double z1, const Paint &p) { const int n = std::max(1, static_cast<int>(std::lround((z1 - z0) / .22))); const double h = (z1 - z0) / n; for (int i = 0; i < n; i++) s.Beam({x, y0, z0 + (i + .5) * h}, {x, y1, z0 + (i + .5) * h}, Norm({1, 0, .10}), .05, h * 1.04, p, .008); }
void Window(Shape &s, V3 at, double wide, double high, const Paint &frame, int bars = 1)
{
	/* `at` is the middle of its lower edge, on a wall that looks along x. */
	const Placed p(s, s.at.Moved(at));
	s.Box({-.05, -wide / 2 - .09, -.09}, {.07, wide / 2 + .09, high + .09}, frame, .02); s.Box({.06, -wide / 2, 0}, {.082, wide / 2, high}, Glass, .006);
	for (int i = 1; i <= bars; i++) s.Box({.07, -wide / 2 + wide * i / (bars + 1) - .02, 0}, {.095, -wide / 2 + wide * i / (bars + 1) + .02, high}, frame, .004);
	s.Box({.07, -wide / 2, high * .5 - .02}, {.093, wide / 2, high * .5 + .02}, frame, .004); s.Box({-.02, -wide / 2 - .14, -.15}, {.15, wide / 2 + .14, -.08}, frame, .015);
}

void Office(Shape &s)
{
	/* House of the harbour master: 7 x 9 m, front at x = 3.5, with a small tower to look over the water. */
	Random r(9720);
	constexpr double HX = 3.2, HY = 4.4, EAVES = 3.3, RIDGE = 5.7;
	s.Box({-HX - .1, -HY - .1, -.3}, {HX + .1, HY + .1, .30}, Rubble, .05);
	const Paint pale = Made(Surface::Wood, 0xF3EBDA, .8);
	s.Box({-HX + .03, -HY + .03, .28}, {HX - .03, HY - .03, EAVES}, pale.Times(.8), .01);
	for (double a : {1.0, -1.0}) for (double b : {1.0, -1.0}) s.Box({a * HX - .10, b * HY - .10, .28}, {a * HX + .10, b * HY + .10, EAVES}, Tint, .015);
	for (int side = 0; side < 4; side++) {
		const Placed p(s, s.at.Turned(side * Pi / 2)); const double x = side % 2 ? HY : HX, y = side % 2 ? HX : HY;
		Clad(s, x, -y, y, .30, EAVES, pale);
		if (side % 2) { for (double u : {-1.5, 1.5}) Window(s, {x + .03, u, 1.15}, 1.0, 1.35, Trim); const V3 o[] = {{0, -y, EAVES - .02}, {0, y, EAVES - .02}, {0, 0, RIDGE}}; s.Plate(o, x - .12, x + .02, Tint); const Placed c(s, FaceForward(s.at.Moved({x + .02, 0, EAVES + .85}))); s.Lathe({0, 0, 0}, {{.36, 0}, {.36, .06}, {.28, .08}, {0, .08}}, 22, Trim); }
	}
	for (double u : {-3.1, 3.1}) Window(s, {HX + .03, u, 1.15}, 1.2, 1.4, Trim);
	for (double u : {-2.6, 0.0, 2.6}) { const Placed b(s, s.at.Turned(Pi)); Window(s, {HX + .03, u, 1.15}, 1.1, 1.35, Trim); }
	/* Doors below a roof with a clock. */
	s.Box({HX, -.95, .28}, {HX + .10, .95, 2.65}, Trim, .02); for (double k : {-1.0, 1.0}) { s.Box({HX + .08, k * .43 - .40, .32}, {HX + .14, k * .43 + .40, 2.5}, Tint, .012); s.Box({HX + .13, k * .43 - .26, 1.3}, {HX + .155, k * .43 + .26, 2.3}, Glass, .01); }
	s.Box({HX, -1.2, -.05}, {HX + 1.0, 1.2, .14}, Limestone, .03); s.Beam({HX, 0, 2.95}, {HX + 1.25, 0, 2.70}, {0, 1, 0}, 2.7, .10, Tint, .02); for (double k : {-1.0, 1.0}) s.Bar({HX + 1.1, k * 1.2, .1}, {HX + 1.1, k * 1.2, 2.72}, .06, .05, 10, Trim);
	const double e = .5, rise = (RIDGE - EAVES) / HX;
	TilePlane(s, {HX + e, -HY - .35, EAVES - e * rise + .05}, {HX + e, HY + .35, EAVES - e * rise + .05}, {0, HY + .35, RIDGE + .05}, {0, -HY - .35, RIDGE + .05}, Cover::Slate, r);
	TilePlane(s, {-HX - e, HY + .35, EAVES - e * rise + .05}, {-HX - e, -HY - .35, EAVES - e * rise + .05}, {0, -HY - .35, RIDGE + .05}, {0, HY + .35, RIDGE + .05}, Cover::Slate, r);
	for (double k : {-1.0, 1.0}) for (double x : {-1.0, 1.0}) s.Beam({x * (HX + e), k * (HY + .33), EAVES - e * rise - .02}, {0, k * (HY + .33), RIDGE - .02}, {0, 1, 0}, .07, .24, Trim, .012);
	RidgeTiles(s, {0, -HY - .35, RIDGE + .10}, {0, HY + .35, RIDGE + .10}, Cover::Slate, r);
	/* The tower on its roof. */
	s.Box({-1.1, -1.1, 4.4}, {1.1, 1.1, 6.6}, Tint, .03);
	for (int side = 0; side < 4; side++) { const Placed p(s, s.at.Turned(side * Pi / 2)); Window(s, {1.1, 0, 5.75 + .15}, 1.7, .62, Trim, 2); s.Box({1.0, -1.25, 6.62}, {1.3, 1.25, 6.78}, Trim, .02); const V3 q[] = {{1.42, -1.42, 6.76}, {1.42, 1.42, 6.76}, {0, 0, 7.9}}; s.Tri(q[0], q[1], q[2], Made(Surface::Tile, 0x5E7186, .62)); }
	s.Quad({-1.42, 1.42, 6.76}, {1.42, 1.42, 6.76}, {1.42, -1.42, 6.76}, {-1.42, -1.42, 6.76}, Trim);
	s.Bar({0, 0, 7.8}, {0, 0, 10.4}, .05, .03, 8, Trim); s.Blob({0, 0, 10.42}, {.08, .08, .08}, 8, Brass); ShipFlag(s, {0, 0, 8.6}, 1.7, 1.5);
	s.Box({-1.9, 2.1, 4.2}, {-1.3, 2.7, 7.3}, colour::RedBrick, .02); s.Box({-1.98, 2.02, 7.25}, {-1.22, 2.78, 7.4}, Limestone, .02);
	for (double k : {-1.0, 1.0}) Pots(s, {HX + .5, k * 1.75, 0}, 2, .5, r);
	Bench(s, {HX + .45, 3.1, 0}, .8, 1); LifeRing(s, {HX + .1, -1.55, 1.75}, 0, .28);
}

/** Store with its gable to the water: 8 m along y and 12 m deep. */
void Store(Shape &s, bool high)
{
	Random r(high ? 9731 : 9730);
	constexpr double HX = 6, HY = 4;
	const double eaves = high ? 7.6 : 4.4, top = eaves + 3.7;
	s.Box({-HX - .06, -HY, -.4}, {HX + .06, HY, .45}, Rubble, .03);
	s.Box({-HX, -HY, .42}, {HX, HY, eaves}, Wall, .02);
	for (double k : {1.0, -1.0}) {
		const Placed p(s, k > 0 ? s.at : s.at.Turned(Pi));
		/* Gable with steps, and stones on each. */
		const int n = 5;
		std::vector<V3> o{{0, -HY, eaves - .02}, {0, HY, eaves - .02}};
		for (int i = 0; i < n; i++) { const double y = HY - i * HY / (n + .35), z = eaves + (i + .55) * (top - eaves) / n; o.push_back({0, y, z}); o.push_back({0, HY - (i + 1) * HY / (n + .35), z}); }
		for (int i = n - 1; i >= 0; i--) { const double y = HY - i * HY / (n + .35), z = eaves + (i + .55) * (top - eaves) / n; o.push_back({0, -(HY - (i + 1) * HY / (n + .35)), z}); o.push_back({0, -y, z}); }
		{ std::vector<V3> clean; for (const V3 &v : o) if (clean.empty() || Len(v - clean.back()) > 1e-6) clean.push_back(v); for (int i = 0; i < n; i++) { const double y0 = HY - i * HY / (n + .35), y1 = HY - (i + 1) * HY / (n + .35), z0 = i == 0 ? eaves - .02 : eaves + (i - 1 + .55) * (top - eaves) / n, z = eaves + (i + .55) * (top - eaves) / n; s.Box({HX - .34, -y0, z0 - .01}, {HX, y0, z}, Wall, .012); for (double q : {1.0, -1.0}) s.Box({HX - .40, std::min(q * y0, q * y1) - .04, z - .01}, {HX + .05, std::max(q * y0, q * y1) + .04, z + .13}, Limestone, .02); } }
		s.Box({HX - .40, -.75, top - .30}, {HX + .05, .75, top - .08}, Limestone, .03);
		for (double z = high ? 3.95 : 4.3; z < eaves + .3; z += 3.5) s.Box({HX - .02, -HY, z - .08}, {HX + .06, HY, z + .08}, Limestone, .02);
		for (double e : {1.0, -1.0}) for (int i = 0; i < static_cast<int>(eaves / .6); i++) s.Box({HX - .1, e * (HY + .015) - (e > 0 ? (i % 2 ? .3 : .45) : .0) , .46 + i * .6}, {HX + .035, e * (HY + .015) + (e > 0 ? 0 : (i % 2 ? .3 : .45)), .46 + i * .6 + .56}, Vary(Limestone, r, .06), .02);
		/* Large doors, one above the other, with a beam that lifts goods. */
		for (double z = .45; z < eaves + .5; z += 3.55) {
			const bool ground = z < 1; const double w = ground ? 1.35 : .95, h = ground ? 2.75 : 2.0;
			if (!ground && !high && z > eaves) break;
			s.Box({HX - .02, -w - .22, z - .02}, {HX + .07, w + .22, z + h + .25}, Limestone, .025);
			for (double q : {1.0, -1.0}) { s.Box({HX + .05, q * w / 2 - w / 2 + .02, z}, {HX + .12, q * w / 2 + w / 2 - .02, z + h}, Made(Surface::Wood, 0x3F7B6A, .7), .012); for (double zz : {.35, h - .4}) s.Box({HX + .115, q * w / 2 - w / 2 + .06, z + zz}, {HX + .14, q * w / 2 + w / 2 - .06, z + zz + .10}, Iron, .006); }
		}
		for (double z = .45 + (high ? 0 : 0); z < eaves - 1; z += 3.55) for (double e : {1.0, -1.0}) Window(s, {HX + .02, e * 2.75, z + 1.05}, .95, 1.35, Trim);
		const double zz = eaves + 1.0;
		{ std::vector<V3> disc; const Placed c(s, FaceForward(s.at.Moved({HX, 0, zz + (high ? .9 : .6)}))); s.Lathe({0, 0, 0}, {{.52, -.02}, {.52, .07}, {.38, .09}}, 24, Limestone); s.Lathe({0, 0, 0}, {{.38, .06}, {0, .06}}, 24, Glass); for (double a : {0.0, Pi / 2}) { const V3 d{.38 * std::cos(a), .38 * std::sin(a), .07}; s.Bar(V3{-d.x, -d.y, .07}, d, .02, .02, 6, Trim); } }
		if (k > 0) { s.Beam({HX - .5, 0, top - .85}, {HX + 1.5, 0, top - .85}, {0, 1, 0}, .20, .26, Oak, .02); s.Bar({HX + 1.3, 0, top - .98}, {HX + 1.3, 0, top - 3.4}, .02, .02, 6, ship::Rope, false); s.Blob({HX + 1.3, 0, top - 1.1}, {.14, .07, .17}, 12, Iron); const V3 hook[] = {{HX + 1.3, 0, top - 3.4}, {HX + 1.42, 0, top - 3.55}, {HX + 1.3, 0, top - 3.7}, {HX + 1.18, 0, top - 3.6}}; s.Tube(hook, .03, .02, 7, Iron); }
	}
	/* Its roof lies between the gables. Both sides stand against neighbours. */
	const double e = .06, rise = (top - .55 - eaves) / HY;
	TilePlane(s, {HX - .42, HY - e, eaves + .02}, {-HX + .42, HY - e, eaves + .02}, {-HX + .42, 0, eaves + rise * HY}, {HX - .42, 0, eaves + rise * HY}, Cover::Pantile, r);
	TilePlane(s, {-HX + .42, -HY + e, eaves + .02}, {HX - .42, -HY + e, eaves + .02}, {HX - .42, 0, eaves + rise * HY}, {-HX + .42, 0, eaves + rise * HY}, Cover::Pantile, r);
	RidgeTiles(s, {-HX + .4, 0, eaves + rise * HY + .06}, {HX - .4, 0, eaves + rise * HY + .06}, Cover::Pantile, r);
	s.Lathe({HX + .3, .0, 3.55}, {{.06, .05}, {.20, -.05}, {.20, -.09}, {.05, -.03}}, 14, Iron); s.Bar({HX, 0, 3.75}, {HX + .3, 0, 3.6}, .025, .025, 7, Iron); s.Blob({HX + .3, 0, 3.48}, {.07, .07, .08}, 10, colour::Light);
}

/** The free side of a store: windows, an old painted sign, a plant that climbs, and what leans against it. x = 0 is the wall, and y goes from -6 to 6. */
void StoreSide(Shape &s, bool high)
{
	Random r(high ? 9735 : 9734);
	const double eaves = high ? 7.6 : 4.4;
	s.Box({0, -5.9, eaves - .34}, {.10, 5.9, eaves - .12}, Limestone, .02);
	for (double z = 1.35; z < eaves - 1; z += 3.5) for (double y : {-4.1, 4.1, -1.4, 1.4}) {
		if (std::abs(y) < 2 && (high ? z > 3 : true)) continue; // The sign.
		Window(s, {.02, y, z}, 1.0, 1.35, Trim, 2); s.Box({0, y - .72, z - .20}, {.16, y + .72, z - .08}, Limestone, .02); s.Box({0, y - .70, z + 1.44}, {.10, y + .70, z + 1.64}, Limestone, .02);
		for (double k : {-1.0, 1.0}) { s.Box({.02, y + k * .85 - .23, z - .04}, {.09, y + k * .85 + .23, z + 1.38}, Made(Surface::Wood, 0x3F7B6A, .7), .012); for (int i = 0; i < 5; i++) s.Box({.085, y + k * .85 - .17, z + .08 + i * .26}, {.105, y + k * .85 + .17, z + .24 + i * .26}, Made(Surface::Wood, 0x4E8E7B, .7), .006); }
	}
	/* Painted on the wall long ago: an anchor between two waves. */
	{
		const double z = high ? 5.75 : 2.75, w = 1.9, h = high ? 1.35 : 1.15;
		const Paint pale = Made(Surface::Plaster, 0xEFE3C6, .95), blue = Made(Surface::Plaster, 0x4E7391, .95);
		s.Box({0, -w, z - h}, {.022, w, z + h}, blue, .004); s.Box({0, -w + .12, z - h + .12}, {.030, w - .12, z + h - .12}, pale, .004);
		s.Box({.02, -.05, z - .62}, {.040, .05, z + .50}, blue, .003); s.Box({.02, -.32, z + .28}, {.042, .32, z + .38}, blue, .003);
		{ const Placed c(s, FaceForward(s.at.Moved({.028, 0, z + .62}))); s.Lathe({0, 0, 0}, {{.16, -.005}, {.16, .012}, {.09, .012}, {.09, -.005}}, 18, blue); }
		for (int i = 0; i < 10; i++) { const double a = Pi * (1.08 + .84 * i / 10), b = Pi * (1.08 + .84 * (i + 1) / 10); s.Beam({.034, .62 * std::cos(a), z - .05 + .58 * std::sin(a)}, {.034, .62 * std::cos(b), z - .05 + .58 * std::sin(b)}, {1, 0, 0}, .014, .10, blue, .002); }
		for (double k : {-1.0, 1.0}) for (int i = 0; i < 3; i++) s.Box({.02, k * 1.22 - .34 + i * .05, z - .5 + i * .42}, {.038, k * 1.22 + .24 + i * .05, z - .38 + i * .42}, blue, .003);
	}
	/* Pipe for the rain, with its barrel. */
	s.Bar({.14, 5.55, .9}, {.14, 5.55, eaves - .05}, .055, .055, 10, Made(Surface::Metal, 0x7F8D8F, .45)); for (double z = 1.6; z < eaves; z += 1.5) s.Box({0, 5.47, z}, {.22, 5.63, z + .06}, Iron, .006);
	s.Lathe({.48, 5.55, 0}, {{.30, 0}, {.37, .25}, {.39, .45}, {.37, .68}, {.31, .92}, {.27, .92}, {.27, .84}, {0, .84}}, 18, Oak); for (double z : {.18, .70}) s.Lathe({.48, 5.55, z}, {{.36, 0}, {.385, .01}, {.392, .06}, {.37, .07}}, 18, Iron);
	/* What climbs up at the other corner. */
	for (int i = 0; i < (high ? 170 : 120); i++) { const double t = r.Unit(), up = t * (eaves - .7), wide = (1 - t) * .55 + .2, q = r.In(.08, .16); s.Blob({.05 + r.Unit() * .08, -5.25 + r.Around(wide) + .5 * std::sin(up * 1.3), .1 + up}, {q * .55, q, q}, 9, Vary(i % 4 ? colour::DeepGreen : colour::Green, r, .16)); }
	/* A bench, oars, a ladder that hangs there, and buoys. */
	const auto bench = [&](double y) { s.Box({.12, y - .85, .42}, {.55, y + .85, .49}, Pine, .015); for (double k : {-1.0, 1.0}) s.Box({.16, y + k * .7 - .05, 0}, {.50, y + k * .7 + .05, .43}, Oak, .01); };
	bench(0);
	for (double y : {2.35, 2.62}) { s.Bar({.42, y, .02}, {.09, y + .1, 2.7}, .028, .024, 8, Pine); s.Beam({.42, y, .02}, {.34, y + .02, .66}, {1, 0, 0}, .03, .16, Trim, .008); }
	{ const double z = high ? 3.55 : 1.02; for (double k : {0.0, .42}) s.Beam({.10, -2.4, z + k}, {.10, 2.0, z + k}, {1, 0, 0}, .05, .07, Pine.Times(.85), .008); for (int i = 0; i < 12; i++) s.Bar({.10, -2.2 + i * .36, z}, {.10, -2.2 + i * .36, z + .42}, .016, .016, 6, Pine.Times(.85)); }
	for (int i = 0; i < 3; i++) { const double y = -2.75 - i * .28, z = 1.55 - (i % 2) * .22; s.Bar({.04, y, z + .5}, {.14, y, z + .5}, .012, .012, 6, Iron); s.Bar({.12, y, z + .48}, {.12, y, z + .16}, .008, .008, 5, ship::Rope, false); s.Blob({.14, y, z}, {.12, .12, .17}, 12, Made(Surface::Plain, i == 1 ? 0xF2EBDC : 0xD0402F, .5)); }
}

void DockShelter(Shape &s)
{
	/* 8 m along y, open to the water. */
	Random r(9740);
	s.Box({-1.6, -4.1, -.05}, {1.7, 4.1, .12}, Limestone, .03);
	for (double y : {-3.8, -1.27, 1.27, 3.8}) { s.Bar({1.3, y, .1}, {1.3, y, 2.55}, .06, .05, 10, Tint); s.Box({-1.4, y - .06, .1}, {-1.28, y + .06, 2.75}, Tint, .015); for (double k : {-1.0, 1.0}) if (std::abs(y + k * .5) < 3.9) { const V3 bow[] = {{1.3, y, 2.0}, {1.3, y + k * .22, 2.36}, {1.3, y + k * .60, 2.52}}; s.Tube(bow, .03, .03, 7, Tint); } }
	for (int i = 0; i < 3; i++) { const double y = -2.535 + i * 2.535; s.Box({-1.37, y - 1.18, .3}, {-1.31, y + 1.18, 1.0}, Pine, .012); s.Box({-1.355, y - 1.18, 1.08}, {-1.325, y + 1.18, 2.4}, Glass, .006); }
	for (double k : {-1.0, 1.0}) s.Box({-1.28, k * 3.8 - .02, .3}, {.2, k * 3.8 + .02, 2.3}, Glass, .006);
	s.Beam({-1.55, 0, 2.92}, {1.85, 0, 2.60}, {0, 1, 0}, 8.5, .10, Tint, .02); s.Box({1.75, -4.3, 2.42}, {1.86, 4.3, 2.70}, Trim, .02);
	for (int i = 0; i < 21; i++) { const double y = -4.2 + i * .42; s.Box({1.76, y + .03, 2.30}, {1.85, y + .39, 2.44}, i % 2 ? Tint : Trim, .03); }
	SeatedRow(s, {-.9, -2.4, .12}, 1.3, 1, r, .7); SeatedRow(s, {-.9, .9, .12}, 1.3, 1, r, .6);
	s.Box({-1.28, 2.4, 1.0}, {-1.2, 3.5, 2.1}, Tint, .015); s.Box({-1.21, 2.5, 1.1}, {-1.18, 3.4, 2.0}, Trim, .006); for (int i = 0; i < 6; i++) s.Box({-1.185, 2.6, 1.2 + i * .12}, {-1.172, 3.0 + (i % 3) * .12, 1.24 + i * .12}, Iron, .002);
}

void CraneRail(Shape &s) { s.Box({-.35, -5, -.05}, {.35, 5, .015}, Rubble.Times(.8), .01); for (double x : {-.075, .075}) s.Box({x - .05, -5, .01}, {x + .05, 5, .075}, Made(Surface::Metal, 0x9A9590, .35), .01); }

/** Beam of steel made of four bars with a zigzag between them. */
void CraneFoot(Shape &s)
{
	/* A gate over the tracks: legs at x = -5 and 5. Its top is at z = 8.6. */
	const Paint p = Steel;
	for (double x : {-5.0, 5.0}) {
		for (double y : {-1.0, 1.0}) Lattice(s, {x, y * 3.2, .9}, {x * .46, y * 1.7, 7.2}, {0, 1, 0}, .95, .7, .16, p);
		s.Box({x - .35, -4.2, .45}, {x + .35, 4.2, 1.0}, p, .05);
		for (double y : {-3.6, -2.6, 2.6, 3.6}) { const Placed w(s, FaceForward(s.at.Moved({x, y, .38}))); s.Lathe({0, 0, -.12}, {{.0, 0}, {.32, 0}, {.32, .24}, {0, .24}}, 18, Iron); }
		for (double y : {-4.35, 4.35}) s.Box({x - .25, y - .18, .5}, {x + .25, y + .18, .9}, Made(Surface::Plain, 0xF2C230, .5), .04);
		Lattice(s, {x * .73, -2.4, 4.1}, {x * .73, 2.4, 4.1}, {1, 0, 0}, .5, .5, .10, p);
	}
	s.Box({-3.0, -2.6, 7.0}, {3.0, 2.6, 7.55}, p, .06); s.Lathe({0, 0, 7.5}, {{2.0, 0}, {2.0, .5}, {1.8, .6}, {1.8, 1.1}, {0, 1.1}}, 32, ship::Grey);
	std::vector<V3> rail; for (int i = 0; i < 5; i++) rail.push_back({-2.9 + i * 1.45, 2.5, 7.55}); Railing(s, rail, 1.0, ship::White, 2); for (V3 &v : rail) v.y = -v.y; Railing(s, rail, 1.0, ship::White, 2);
	DeckStairs(s, {4.4, -4.6, .0}, {2.0, -3.1, 7.3}, .7, ship::White);
}
void CraneTop(Shape &s)
{
	/* Turns around z. Its arm goes to (20.5, 0, 14). */
	const Paint p = Steel;
	Hull c; c.levels = {{.05, 2.0, -4.2, 1.7, .12}, {2.5, 2.0, -4.2, 1.7, .12}, {2.9, 1.8, -4.0, 1.5, .12}}; c.Skin(s, [&](double z) { return z > 2.5 ? ship::Grey : p; });
	for (double k : {1.0, -1.0}) for (int i = 0; i < 3; i++) c.Window(s, k, -3.7 + i * 1.3, -2.9 + i * 1.3, 1.2, 1.95, .05, ship::White);
	/* The driver sits in front, on the side. */
	Hull d; d.levels = {{.3, 3.6, 1.7, .75, .12}, {1.2, 3.8, 1.7, .75, .12}, {2.5, 3.6, 1.7, .75, .12}}; { const Placed q(s, s.at.Moved({0, 1.25, 0})); d.Skin(s, [&](double) { return ship::White; }); d.EndWindow(s, false, -.55, .55, .75, 2.2, .06, ship::White); for (double k : {1.0, -1.0}) d.Window(s, k, 2.2, 3.3, 1.1, 2.2, .06, ship::White); }
	s.Box({-5.3, -1.5, .3}, {-4.1, 1.5, 2.3}, Rubble.Times(.9), .08);
	Lattice(s, {1.4, 0, 1.2}, {20.5, 0, 13.9}, {0, 1, 0}, 1.5, .5, .15, p);
	for (double k : {1.0, -1.0}) { s.Beam({-1.4, k * 1.1, 2.6}, {-.6, k * .35, 8.6}, {0, 1, 0}, .22, .22, p, .02); s.Beam({1.2, k * 1.1, 2.6}, {-.6, k * .35, 8.6}, {0, 1, 0}, .22, .22, p, .02); s.Bar({-.6, k * .3, 8.6}, {20.3, k * .2, 14.1}, .03, .03, 6, Iron, false); s.Bar({-.6, k * .3, 8.6}, {-4.0, k * .9, 2.6}, .04, .04, 6, Iron, false); }
	const Placed w(s, AlongY(s.at.Moved({20.5, 0, 14.0}))); s.Lathe({0, 0, -.16}, {{0, 0}, {.42, 0}, {.42, .06}, {.34, .10}, {.34, .22}, {.42, .26}, {.42, .32}, {0, .32}}, 22, Made(Surface::Plain, 0xF2C230, .5));
}
void CraneRope(Shape &s) { for (double y : {-.1, .1}) s.Bar({0, y, -1}, {0, y, 0}, .025, .025, 6, Iron, false); s.Bar({.05, 0, -1}, {.05, 0, 0}, .015, .015, 6, Iron, false); }
void CraneHook(Shape &s) { s.Box({-.22, -.28, -.7}, {.22, .28, .05}, Made(Surface::Plain, 0xF2C230, .5), .06); for (int i = 0; i < 2; i++) s.Box({-.23, -.285 + i * .0, -.5 + i * .3}, {.23, .285, -.4 + i * .3}, Iron, .01); const V3 hook[] = {{0, 0, -.7}, {0, 0, -1.0}, {.2, 0, -1.2}, {.12, 0, -1.5}, {-.12, 0, -1.5}, {-.22, 0, -1.28}}; s.Tube(hook, .08, .04, 10, Iron); }

void RopeCoil(Shape &s) { std::vector<V3> p; for (int i = 0; i <= 150; i++) { const double t = i * Pi / 9, q = .50 - .06 * (i / 18 % 3) - .02 * std::fmod(i / 18.0, 1); p.push_back({q * std::cos(t), q * std::sin(t), .05 + .008 * i / 3}); } s.Tube(p, .042, .042, 7, ship::Rope); }

void Gull(Shape &s)
{
	/* It stands, and looks along x. */
	const Paint white = Made(Surface::Plain, 0xF8F5EC, .7), grey = Made(Surface::Plain, 0x9AA6AE, .7), legs = Made(Surface::Plain, 0xE8A93A, .5);
	for (double k : {1.0, -1.0}) { s.Bar({0, k * .035, 0}, {.0, k * .035, .13}, .008, .008, 6, legs); s.Box({-.02, k * .035 - .025, 0}, {.06, k * .035 + .025, .008}, legs, .002); s.Blob({-.05, k * .055, .20}, {.16, .035, .055}, 12, grey); }
	s.Blob({0, 0, .19}, {.15, .075, .075}, 14, white); s.Bar({-.12, 0, .18}, {-.28, 0, .16}, .035, .008, 8, Made(Surface::Plain, 0x2B2C31, .7));
	s.Bar({.09, 0, .21}, {.13, 0, .31}, .045, .038, 10, white); s.Blob({.145, 0, .33}, {.052, .042, .042}, 12, white);
	s.Beam({.18, 0, .325}, {.26, 0, .312}, {0, 1, 0}, .02, .022, legs, .005); for (double k : {1.0, -1.0}) s.Blob({.165, k * .036, .343}, {.007, .006, .007}, 6, Iron);
}

void Gangway(Shape &s)
{
	/* 6 m along x. */
	for (int i = 0; i < 20; i++) s.Box({-3 + i * .3 + .01, -.55, -.03}, {-2.7 + i * .3 - .01, .55, .02}, Pine, .006);
	for (double k : {1.0, -1.0}) { s.Box({-3, k * .55 - .04, -.12}, {3, k * .55 + .04, .06}, ship::White, .01); std::vector<V3> rail; for (int i = 0; i < 6; i++) rail.push_back({-2.9 + i * 1.16, k * .55, .05}); Railing(s, rail, .95, ship::White, 2); }
	const Placed w(s, AlongY(s.at.Moved({-2.9, 0, -.10}))); s.Lathe({0, 0, -.5}, {{0, 0}, {.10, 0}, {.10, 1.0}, {0, 1.0}}, 12, Iron);
}

/* ---- The shipyard. ---- */

void ShipHall(Shape &s)
{
	/* 25 m deep along x and 28 m wide, open to the water at x = 12.5, with a round roof. */
	Random r(9750);
	constexpr double HX = 12, HY = 13.4, WALL = 6.5, RISE = 5.6;
	constexpr int N = 24;
	auto arch = [&](double t, double grow) { const double a = Pi * t; return V3{0, (HY + grow) * std::cos(a), WALL + (RISE + grow) * std::sin(a)}; };
	for (double k : {1.0, -1.0}) {
		s.Box({-HX, std::min(k * (HY - .35), k * HY), -.4}, {HX, std::max(k * (HY - .35), k * HY), WALL}, Wall, .02);
		s.Box({-HX - .05, std::min(k * (HY - .5), k * (HY + .15)), -.4}, {HX + .05, std::max(k * (HY - .5), k * (HY + .15)), .7}, Rubble, .03);
		const Placed p(s, s.at.Turned(k * Pi / 2));
		for (int i = 0; i < 6; i++) { const double y = -HX + 2 + i * 4; Window(s, {HY + .02, y, 2.0}, 2.2, 3.1, Trim, 2); s.Box({HY - .05, y - 1.45, 5.25}, {HY + .07, y + 1.45, 5.45}, Limestone, .02); if (i > 0) s.Box({HY - .1, y - 2.25, -.3}, {HY + .16, y - 1.75, WALL - .1}, Wall.Times(.95), .02); }
	}
	/* Roof of sheets, on arches of steel that show at the front. */
	for (int i = 0; i < N; i++) {
		const double t0 = i / double(N), t1 = (i + 1) / double(N); const V3 a = arch(t0, .25), b = arch(t1, .25), c = arch(t0, .10), d = arch(t1, .10);
		auto n = [&](double t) { return Norm({0, std::cos(Pi * t) / HY, std::sin(Pi * t) / RISE}); };
		const V3 x0{-HX - .5, 0, 0}, x1{HX + .7, 0, 0}, na = n(t0), nb = n(t1);
		const bool light = i == 7 || i == 8 || i == 15 || i == 16;
		Facing(s, a + x0, b + x0, b + x1, a + x1, na, nb, nb, na, light ? Glass : ship::Grey); Facing(s, c + x0, d + x0, d + x1, c + x1, -na, -nb, -nb, -na, Trim.Times(.85));
		for (double e : {1.0, -1.0}) { const V3 o = e > 0 ? x1 : x0, m{e, 0, 0}; Facing(s, a + o, b + o, d + o, c + o, m, m, m, m, Tint); }
		for (int j = 0; j < 9; j++) { const V3 x{-HX - .3 + j * 3.1, 0, 0}; s.Beam(a + x + na * .03, b + x + nb * .03, {1, 0, 0}, .08, .10, light ? Trim : ship::Grey.Times(1.08), .01); }
	}
	for (double x : {-HX + .3, -4.0, 4.0, HX - .1}) { for (int i = 0; i < N; i++) s.Beam(arch(i / double(N), -.35) + V3{x, 0, 0}, arch((i + 1) / double(N), -.35) + V3{x, 0, 0}, {1, 0, 0}, .16, .34, Tint, .01); s.Bar({x, -HY + .4, WALL + .1}, {x, HY - .4, WALL + .1}, .05, .05, 8, Tint, false); for (int i = -2; i <= 2; i++) s.Bar({x, i * 4.4, WALL + .1}, {x, i * 4.4, WALL + (RISE - .5) * std::sqrt(1 - std::pow(i * 4.4 / HY, 2))}, .035, .035, 6, Tint, false); }
	/* The back wall has a round window. */
	{ std::vector<V3> o{{0, -HY + .1, -.4}, {0, HY - .1, -.4}}; for (int i = 0; i <= 24; i++) o.push_back(arch(i / 24.0, -.02)); const Placed p(s, s.at.Turned(Pi)); s.Plate(o, HX - .35, HX - .02, Wall); const Placed c(s, FaceForward(s.at.Moved({HX - .02, 0, WALL + 1.4}))); s.Lathe({0, 0, 0}, {{2.5, -.02}, {2.5, .14}, {2.1, .16}}, 36, Limestone); s.Lathe({0, 0, 0}, {{2.1, .06}, {0, .06}}, 36, Glass); for (int i = 0; i < 4; i++) { const double a = Pi / 4 * i; s.Bar({-2.1 * std::cos(a), -2.1 * std::sin(a), .08}, {2.1 * std::cos(a), 2.1 * std::sin(a), .08}, .05, .05, 6, Trim); } }
	/* A board with an anchor over the opening. */
	s.Box({HX + .55, -4.2, WALL + 2.9}, {HX + .80, 4.2, WALL + 4.6}, Tint, .05); s.Box({HX + .79, -4.0, WALL + 3.05}, {HX + .83, 4.0, WALL + 4.45}, Trim, .02);
	{ const double x = HX + .86, z = WALL + 3.75; s.Bar({x, 0, z - .5}, {x, 0, z + .4}, .07, .07, 9, Iron); s.Bar({x, -.28, z + .22}, {x, .28, z + .22}, .06, .06, 9, Iron); const V3 arm[] = {{x, -.5, z - .10}, {x, -.36, z - .42}, {x, 0, z - .56}, {x, .36, z - .42}, {x, .5, z - .10}}; s.Tube(arm, .07, .07, 9, Iron); for (double e : {-1.0, 1.0}) for (int i = 0; i < 4; i++) s.Box({HX + .82, e * (1.2 + i * .62) - .2, z - .32}, {HX + .86, e * (1.2 + i * .62) + .2, z + .32 - (i % 2) * .16}, Iron, .008); }
}

/** What is in every shipyard, whatever its hall looks like. */
void ShipShop(Shape &s)
{
	constexpr double HX = 12, HY = 13.4, WALL = 6.5;
	/* A crane that runs below the roof, and a floor of dark stone. */
	for (double k : {1.0, -1.0}) s.Box({-HX + .4, k * (HY - .95) - .18, WALL - .75}, {HX - .2, k * (HY - .95) + .18, WALL - .4}, Tint, .02);
	s.Box({-3.4, -HY + .8, WALL - .4}, {-2.2, HY - .8, WALL + .02}, Made(Surface::Plain, 0xF2C230, .5), .04); s.Box({-3.6, 1.5, WALL - 1.1}, {-2.0, 3.5, WALL - .38}, ship::Grey, .05); s.Bar({-2.8, 2.5, WALL - 1.0}, {-2.8, 2.5, 3.4}, .03, .03, 6, Iron, false);
	/* A hull on its blocks, just begun, waits inside. */
	{ const Placed p(s, s.at.Moved({-2.2, 0, 2.9})); const Keel k{.length = 17, .beam = 5.4, .draught = 1.6, .edge = 1.5, .bow = .7, .stern = .3, .rake = 1, .over = 1, .fore = 6, .aft = 4, .closed = 1, .wall = .5, .full = .2}; k.Skin(s, {.line = Made(Surface::Metal, 0xB9BEC2, .6), .body = Made(Surface::Metal, 0xC47A4A, .7), .top = Made(Surface::Metal, 0xC47A4A, .7), .deck = Pine, .boot = .1, .line_high = .1, .top_high = .3}); }
	for (int i = 0; i < 5; i++) s.Box({-8.8 + i * 3.1, -.7, 0}, {-8.0 + i * 3.1, .7, 1.32}, Oak, .04);
	for (double k : {1.0, -1.0}) { for (double x : {-8.0, -4.0, 0.0, 4.0}) for (double y : {3.5, 4.7}) s.Bar({x, k * y, 0}, {x, k * y, 5.0}, .05, .05, 7, Pine); for (double z : {1.9, 3.7}) { s.Box({-8.3, k * 4.1 - .65, z}, {4.3, k * 4.1 + .65, z + .08}, Pine, .01); s.Bar({-8.2, k * 4.7, z + .95}, {4.2, k * 4.7, z + .95}, .04, .04, 7, Pine); } }
}

void Slipway(Shape &s)
{
	/* 10 m along x, with rails and sleepers on a bed of stone. */
	Random r(9760);
	s.Box({-5, -6.4, -.9}, {5, 6.4, -.22}, Rubble.Times(.85), .02);
	for (int i = 0; i < 10; i++) s.Box({-4.75 + i, -5.6, -.24}, {-4.35 + i, 5.6, -.02}, Vary(Pile, r, .12), .02);
	for (double y : {-3.2, -2.9, 2.9, 3.2}) s.Box({-5, y - .05, -.04}, {5, y + .05, .14}, Made(Surface::Metal, 0x9A9590, .35), .012);
	for (double k : {1.0, -1.0}) s.Box({-5, k * 6.3 - .3, -.9}, {5, k * 6.3 + .3, .18}, Limestone.Times(.9), .05);
	const Placed w(s, AlongY(s.at)); (void)w;
	for (int i = 0; i < 25; i++) s.Bar({-.0, -4.9 + i * .4, 0}, {0, -4.6 + i * .4, 0}, .045, .045, 6, Iron);
}

void BoatRibs(Shape &s)
{
	/* A wooden boat of 15 m, of which only ribs and the first planks are there. x is its length. */
	Random r(9770);
	const Placed p(s, s.at.Moved({0, 0, 2.2}));
	const Keel k{.length = 15, .beam = 4.4, .draught = 1.4, .edge = 1.3, .bow = .8, .stern = .5, .rake = 1.2, .over = 1.2, .fore = 6, .aft = 4.5, .closed = 1, .wall = .3, .full = .2};
	s.Box({-6.2, -.14, -1.75}, {6.2, .14, -1.35}, Oak, .03);
	{ const V3 bow[] = {{6.1, 0, -1.55}, {6.6, 0, -.9}, {7.1, 0, .3}, {7.45, 0, 2.2}}; s.Tube(bow, .15, .13, 9, Oak); const V3 stern[] = {{-6.1, 0, -1.55}, {-6.6, 0, -.6}, {-7.2, 0, .7}, {-7.45, 0, 1.9}}; s.Tube(stern, .15, .13, 9, Oak); }
	for (int i = 0; i < 17; i++) { const double x = -5.9 + i * .74; for (double e : {1.0, -1.0}) { std::vector<V3> rib{{x, 0, -1.40}}; for (int j = 0; j <= 8; j++) { const double z = -1.38 + (k.Edge(x) + .15 + 1.38) * j / 8; rib.push_back({x, e * std::max(.02, k.Half(x, z) - .10), z}); } s.Tube(rib, .075, .06, 8, Vary(Pine, r, .1)); } }
	for (int row = 0; row < 4; row++) for (double e : {1.0, -1.0}) for (int i = 0; i < 24; i++) { const double a = -6.0 + i * 12.2 / 24, b = a + 12.2 / 24, z0 = -1.25 + row * .3, z1 = z0 + .28; auto on = [&](double x, double z, double lift = .01) { return k.On(x, z, e, lift); }; Facing(s, on(a, z0), on(b, z0), on(b, z1), on(a, z1), k.Out(a, z0, e), k.Out(b, z0, e), k.Out(b, z1, e), k.Out(a, z1, e), Vary(Pine.Times(1.08), r, .06)); Facing(s, on(a, z0, -.03), on(b, z0, -.03), on(b, z1, -.03), on(a, z1, -.03), -k.Out(a, z0, e), -k.Out(b, z0, e), -k.Out(b, z1, e), -k.Out(a, z1, e), Pine.Times(.8)); }
	for (double x : {-4.5, -1.5, 1.5, 4.5}) { s.Box({x - .25, -.5, -2.2}, {x + .25, .5, -1.74}, Oak, .03); for (double e : {1.0, -1.0}) s.Bar({x, e * 2.9, -2.15}, {x, e * (k.Half(x, .1) - .02), .1}, .07, .07, 8, Pine); }
	DeckStairs(s, {-1.2, -3.2, -2.2}, {-1.2, -2.1, 1.1}, .6, Pine);
}

void Buoy(Shape &s)
{
	/* 1.6 m wide. z = 0 is the water. */
	s.Lathe({0, 0, -.7}, {{.3, 0}, {.72, .25}, {.80, .55}, {.80, .85}, {.70, 1.05}}, 30, Tint);
	s.Lathe({0, 0, .34}, {{.70, .01}, {.50, .06}, {0, .07}}, 30, Trim);
	s.Lathe({0, 0, -.08}, {{.805, 0}, {.86, .04}, {.86, .14}, {.805, .18}}, 30, vehicle::Rubber);
	for (int i = 0; i < 4; i++) { const double a = Pi / 4 + Pi / 2 * i, b = a + Pi / 2; const V3 p{.55 * std::cos(a), .55 * std::sin(a), .38}, q{.20 * std::cos(a), .20 * std::sin(a), 2.05}, p2{.55 * std::cos(b), .55 * std::sin(b), .38}, q2{.20 * std::cos(b), .20 * std::sin(b), 2.05}; s.Bar(p, q, .035, .03, 8, Tint); s.Bar(Mix(p, q, .5), Mix(p2, q2, .5), .022, .022, 6, Tint); s.Bar(Mix(p, q, .05), Mix(p2, q2, .48), .018, .018, 6, Trim); }
	s.Lathe({0, 0, 2.03}, {{.28, 0}, {.28, .06}, {.14, .08}, {.14, .34}, {.17, .36}, {.17, .40}, {0, .46}}, 18, Tint); s.Lathe({0, 0, 2.12}, {{.145, 0}, {.16, .04}, {.16, .18}, {.145, .22}}, 16, colour::Light);
	s.Lathe({0, 0, 1.35}, {{.21, 0}, {.17, .06}, {.13, .22}, {.06, .28}, {0, .29}}, 18, Brass); s.Bar({0, 0, 1.6}, {0, 0, 2.05}, .015, .015, 6, Iron); s.Blob({0, 0, 1.33}, {.05, .05, .06}, 8, Iron);
	s.Box({.42, -.30, .75}, {.45, .30, 1.2}, Trim, .01); for (int i = 0; i < 2; i++) s.Box({.445, -.2 + i * .22, .83}, {.455, -.04 + i * .22, 1.12}, Iron, .003);
	{ const Placed p(s, s.at.Moved({-.32, .1, .40}).Turned(2.6)); Gull(s); }
}

} // namespace

void Lattice(Shape &s, V3 a, V3 b, V3 side, double w0, double w1, double bar, const Paint &p)
{
	const V3 way = Norm(b - a), up = Norm(Cross(side, way)); side = Cross(way, up);
	const double length = Len(b - a); const int n = std::max(2, static_cast<int>(std::lround(length / ((w0 + w1) * .55))));
	auto at = [&](double t, double i, double j) { const double w = (w0 + (w1 - w0) * t) / 2; return a + way * (length * t) + side * (i * w) + up * (j * w); };
	for (double i : {-1.0, 1.0}) for (double j : {-1.0, 1.0}) s.Beam(at(0, i, j), at(1, i, j), side, bar, bar, p, bar * .1);
	for (int q = 0; q < n; q++) { const double t0 = q / double(n), t1 = (q + 1) / double(n), k = q % 2 ? 1 : -1; for (double e : {-1.0, 1.0}) { s.Bar(at(t0, e, k), at(t1, e, -k), bar * .32, bar * .32, 6, p, false); s.Bar(at(t0, k, e), at(t1, -k, e), bar * .32, bar * .32, 6, p, false); } }
}

void MakeHarbour(Shape &s, int i)
{
	switch (i) {
		case piece::DOCK_WOOD: Deck(s, true); break;
		case piece::DOCK_STONE: Deck(s, false); break;
		case piece::QUAY_WOOD: Quay(s, true); break;
		case piece::QUAY_STONE: Quay(s, false); break;
		case piece::QUAY_RAIL: QuayRail(s); break;
		case piece::RING_POST: RingPost(s); break;
		case piece::HARBOUR_LIGHT: HarbourLight(s); break;
		case piece::HARBOUR_HOUSE: Office(s); break;
		case piece::HARBOUR_SHED: Store(s, false); break;
		case piece::HARBOUR_STORE: Store(s, true); break;
		case piece::HARBOUR_SIDE: StoreSide(s, false); break;
		case piece::HARBOUR_SIDE_HIGH: StoreSide(s, true); break;
		case piece::DOCK_SHELTER: DockShelter(s); break;
		case piece::CRANE_RAIL: CraneRail(s); break;
		case piece::QUAY_CRANE_FOOT: CraneFoot(s); break;
		case piece::QUAY_CRANE_TOP: CraneTop(s); break;
		case piece::CRANE_ROPE: CraneRope(s); break;
		case piece::CRANE_HOOK: CraneHook(s); break;
		case piece::ROPE_COIL: RopeCoil(s); break;
		case piece::GULL: Gull(s); break;
		case piece::GANGWAY: Gangway(s); break;
		case piece::SHIP_HALL: ShipHall(s); break;
		case piece::SHIP_SHOP: ShipShop(s); break;
		case piece::SLIPWAY: Slipway(s); break;
		case piece::BOAT_RIBS: BoatRibs(s); break;
		default: Buoy(s); break;
	}
}

} // namespace rv::art
