// Riverfold: stores, offices and small airports of the north, the south, the rainforest and the toy world. Those of the mild world are in harbour_models.cpp and airport_models.cpp, and the places of doors and lamps are the same.
#include "ship_kit.h"
#include "side.h"
#include "rvart/airport.h"
#include "rvart/harbour.h"

namespace rv::art {

namespace {

using colour::Glass, colour::Iron, colour::Limestone, colour::Pine, colour::Rubble, colour::Oak;
enum Look { Log, Clay, Hut, Toy };
const Paint Trim = Made(Surface::Plain, 0xF6F1E4, .55), Flat = Made(Surface::Plain, 0xFFFFFF, .55, true), Beams = Made(Surface::Wood, 0x6B4A33, .85), Tin = Made(Surface::Plaster, 0xF1D9AC, .92);

/** What the walls are made of. Those of a store have the colour of its placement. */
Paint WallOf(Look look, bool tinted)
{
	const Surface kind = look == Clay ? Surface::Plaster : look == Toy ? Surface::Plain : Surface::Wood;
	if (tinted) return Made(kind, 0xFFFFFF, .85, true);
	return look == Log ? Made(kind, 0xA8703F, .85) : look == Clay ? Tin : look == Hut ? Made(kind, 0x9FD0C2, .8) : Made(kind, 0xFFF6E4, .45);
}

/** A wall that looks along x, from -half to half and z0 to eaves, and up to a point at `ridge` when that is higher. */
void Skin(Shape &s, Look look, double x, double half, double z0, double eaves, double ridge, const Paint &wall, bool cross, Random &r)
{
	const bool gable = ridge > eaves + .01;
	const Placed p(s, s.at.Moved({x, 0, 0}));
	{ std::vector<V3> o{{0, -half, z0}, {0, half, z0}, {0, half, eaves}}; if (gable) o.push_back({0, 0, ridge}); o.push_back({0, -half, eaves}); s.Plate(o, -.25, look == Clay ? .06 : -.03, look == Clay ? wall : wall.Times(.7)); }
	if (look == Clay) return;
	const double tall = look == Log ? .25 : look == Hut ? .21 : .45;
	const int rows = static_cast<int>(((gable ? ridge : eaves) - z0) / tall);
	for (int i = 0; i < rows; i++) {
		const double z = z0 + (i + (cross ? 1.0 : .5)) * tall, up = z + tall / 2;
		if (!gable && up > eaves + .02) break;
		const double reach = up <= eaves ? half : half * (ridge - up) / std::max(.01, ridge - eaves);
		if (reach < .15) break;
		if (look == Log) { const double out = up <= eaves ? .11 + r.Around(.02) : 0; s.Bar({-.02, -reach - out, z}, {-.02, reach + out, z}, .127, .127, 9, Vary(wall, r, .10)); }
		else if (look == Hut) s.Beam({0, -reach, z}, {0, reach, z}, Norm({1, 0, .1}), .05, tall + .01, Vary(wall, r, .05), .008);
		else {
			/* Toy blocks: most in the colour of the wall, some in others. */
			const int n = std::max(1, static_cast<int>(std::lround(2 * reach / .92))); const double w = 2 * reach / n, shift = i % 2 ? w / 2 : 0;
			for (int k = 0; k <= n; k++) { const double a = std::max(-reach, -reach + k * w - shift), b = std::min(reach, -reach + (k + 1) * w - shift); if (b - a > .1) s.Box({-.05, a + .008, z - tall / 2 + .008}, {.06, b - .008, up - .008}, r.Chance(.24) ? ToyPaint(r.Below(8)) : Vary(wall, r, .04), .03); }
		}
	}
}

/** Window or door in a wall: `at` is the middle of its lower edge, just before the wall. */
void Opening(Shape &s, Look look, V3 at, double wide, double high, bool door, const Paint &accent)
{
	const Placed p(s, s.at.Moved(at));
	const Paint frame = look == Log ? Trim : look == Clay ? Beams : look == Hut ? Trim : Made(Surface::Plain, 0xFFD166, .4);
	s.Box({-.12, -wide / 2 - .13, -.10}, {.06, wide / 2 + .13, high + .13}, frame, look == Toy ? .05 : .02);
	if (door && wide > 2) { for (double k : {-1.0, 1.0}) { s.Box({.03, k * wide / 4 - wide / 4 + .02, 0}, {.11, k * wide / 4 + wide / 4 - .02, high}, accent, .015); for (double z : {.35, high - .5}) s.Box({.10, k * wide / 4 - wide / 4 + .08, z}, {.13, k * wide / 4 + wide / 4 - .08, z + .12}, look == Toy ? Trim : Iron, .008); } }
	else {
		s.Box({.04, -wide / 2, 0}, {.08, wide / 2, high}, door ? accent : Glass, .006);
		if (door) { s.Box({.07, -wide / 2 + .12, high * .42}, {.095, wide / 2 - .12, high - .14}, Glass, .006); s.Box({.07, -.04, 0}, {.11, .04, high}, frame, .008); }
		else for (int i = 1; i <= (wide > 1.4 ? 2 : 1); i++) { const double y = -wide / 2 + wide * i / (wide > 1.4 ? 3 : 2); s.Box({.07, y - .025, 0}, {.10, y + .025, high}, frame, .005); }
	}
	/* Above it: a small roof of boards, tiles, a cloth, or a row of studs. */
	if (look == Log) { const V3 o[] = {{0, -wide / 2 - .15, high + .10}, {0, wide / 2 + .15, high + .10}, {0, 0, high + .10 + wide * .16}}; s.Plate(o, -.05, .10, Trim); }
	else if (look == Clay) for (int i = 0, n = std::max(3, static_cast<int>(wide / .28)); i < n; i++) s.Box({.0, -wide / 2 + wide * i / n + .01, high + .15}, {.09, -wide / 2 + wide * (i + 1) / n - .01, high + .38}, Made(Surface::Tile, i % 2 ? 0x2F7F92 : 0xF1E3C2, .4), .01);
	else if (look == Hut) { if (!door) for (double k : {-1.0, 1.0}) s.Box({.02, k * (wide / 2 + .33) - .20, 0}, {.09, k * (wide / 2 + .33) + .20, high}, accent, .015); }
	else for (int i = 0, n = std::max(2, static_cast<int>(wide / .45)); i < n; i++) s.Blob({.02, -wide / 2 + wide * (i + .5) / n, high + .20}, {.10, .13, .13}, 10, ToyPaint(i + 1));
}

/** Both halves of a roof whose ridge goes along x, from x0 back to x1. Clay has a flat one with a parapet. */
void RoofOver(Shape &s, Look look, double x0, double x1, double half, double eaves, double ridge, Random &r, double over = .55)
{
	const double slope = (ridge - eaves) / half, low = eaves - over * slope + .12;
	for (double k : {1.0, -1.0}) {
		const V3 a{k > 0 ? x0 : x1, k * (half + over), low}, b{k > 0 ? x1 : x0, a.y, low}, c{b.x, 0, ridge + .12}, d{a.x, 0, ridge + .12};
		s.Beam({(x0 + x1) / 2, k * (half + over - .06), low - .03}, {(x0 + x1) / 2, k * .02, ridge + .02}, {1, 0, 0}, x0 - x1 - .06, .07, look == Toy ? Trim : Pine, .01);
		if (look == Hut) Thatch(s, a, b, d, r); else ClimePlane(s, a, b, c, d, look == Toy, Cover::Slate, r);
	}
	if (look == Hut) s.Bar({x1, 0, ridge + .22}, {x0, 0, ridge + .22}, .26, .26, 14, Made(Surface::Cloth, 0xB8924F, .95), true);
	else ClimeRidge(s, {x1, 0, ridge + .12}, {x0, 0, ridge + .12}, look == Toy, Cover::Slate, r);
}
void Barge(Shape &s, Look look, double x, double half, double eaves, double ridge, const Paint &accent, double over = .55) ///< Boards along the edge of a gable.
{
	const double slope = (ridge - eaves) / half;
	for (double k : {1.0, -1.0}) s.Beam({x, k * (half + over), eaves - over * slope + .02}, {x, 0, ridge + .06}, {1, 0, 0}, .08, .30, accent, .015);
	if (look == Log) s.Beam({x, 0, ridge - .5}, {x, 0, ridge + .75}, {1, 0, 0}, .09, .12, accent, .015);
	if (look == Toy) s.Blob({x, 0, ridge + .42}, {.30, .30, .30}, 18, Made(Surface::Plain, 0xF25C54, .35));
}
/** A flat roof behind a wall with rounded corners, with ends of beams that come through. */
void FlatRoof(Shape &s, double hx, double hy, double top, const Paint &wall, Random &r)
{
	s.Box({-hx, -hy, top - .1}, {hx, hy, top + .08}, Made(Surface::Stone, 0xD8C29A, .95), .01);
	for (double k : {1.0, -1.0}) { s.Box({k > 0 ? hx - .3 : -hx - .07, -hy - .07, top - .15}, {k > 0 ? hx + .07 : -hx + .3, hy + .07, top + .55}, wall, .09); s.Box({-hx - .06, k > 0 ? hy - .3 : -hy - .065, top - .15}, {hx + .06, k > 0 ? hy + .065 : -hy + .3, top + .54}, wall, .09); }
	for (double x : {-1.0, 1.0}) for (double y : {-1.0, 1.0}) s.Lathe({x * (hx - .12), y * (hy - .12), top + .5}, {{.27, 0}, {.27, .1}, {.14, .2}, {.2, .42}, {.08, .62}, {0, .68}}, 14, wall);
	for (int side = 0; side < 4; side++) { const Placed p(s, s.at.Turned(side * Pi / 2)); const double x = side % 2 ? hy : hx, y = side % 2 ? hx : hy; const int n = static_cast<int>(y * 2 / .9); for (int i = 0; i < n; i++) s.Bar({x - .1, -y + (i + .5) * 2 * y / n, top - .34}, {x + .30 + r.Around(.05), -y + (i + .5) * 2 * y / n, top - .34}, .075, .07, 8, Vary(Beams, r, .1)); }
}
void SmallDome(Shape &s, V3 at, double q, const Paint &p)
{
	s.Lathe(at, {{q, 0}, {q, .4 * q}, {0.985 * q, 0.582 * q}, {0.940 * q, 0.759 * q}, {0.866 * q, 0.925 * q}, {0.766 * q, 1.075 * q}, {0.643 * q, 1.204 * q}, {0.500 * q, 1.309 * q}, {0.342 * q, 1.387 * q}, {0.174 * q, 1.434 * q}, {0, 1.45 * q}}, 28, p);
	s.Lathe(at + V3{0, 0, 1.42 * q}, {{.09, 0}, {.05, .08}, {.09, .2}, {.02, .45}, {0, .47}}, 10, colour::Brass);
}

/** Walls and roof of a house around the origin, with its ridge along x and its gables at x = hx and -hx. `over` is how far the roof comes out at the sides. */
void House(Shape &s, Look look, double hx, double hy, double z0, double eaves, double ridge, const Paint &wall, const Paint &accent, Random &r, double over = .55)
{
	const bool flat = look == Clay;
	for (int side = 0; side < 4; side++) { const Placed p(s, s.at.Turned(side * Pi / 2)); Skin(s, look, side % 2 ? hy : hx, side % 2 ? hx : hy, z0, eaves, side % 2 || flat ? 0 : ridge, wall, side % 2 != 0, r); }
	if (look == Hut || look == Toy) for (double x : {-1.0, 1.0}) for (double y : {-1.0, 1.0}) s.Box({x * hx - .10, y * hy - .10, z0}, {x * hx + .10, y * hy + .10, eaves}, look == Toy ? Made(Surface::Plain, 0xF25C54, .4) : accent, .02);
	if (flat) { FlatRoof(s, hx, hy, eaves, wall, r); return; }
	RoofOver(s, look, hx + .5, -hx - .5, hy, eaves, ridge, r, over);
	for (double x : {hx + .52, -hx - .52}) Barge(s, look, x, hy, eaves, ridge, look == Toy ? Made(Surface::Plain, 0xFFFBF0, .45) : look == Log ? Trim : accent, over);
}
void Foot(Shape &s, Look look, double hx, double hy, double high)
{
	if (look == Hut) { for (double x = -hx + .2; x <= hx; x += (2 * hx - .4) / 4) for (double y = -hy + .2; y <= hy; y += (2 * hy - .4) / 3) s.Bar({x, y, -.2}, {x, y, high}, .13, .11, 9, Beams); s.Box({-hx - .1, -hy - .0, high - .12}, {hx + .1, hy + .0, high}, Pine, .015); }
	else s.Box({-hx - .08, -hy, -.4}, {hx + .08, hy, high}, look == Clay ? Limestone : look == Toy ? Made(Surface::Plain, 0x5A8FE0, .45) : Rubble, .03);
}

/** Store with its front to the water: 8 m along y and 12 m deep, as HARBOUR_SHED. */
void WorldStore(Shape &s, Look look)
{
	Random r(9800 + look);
	constexpr double HX = 6, HY = 3.86, EAVES = 4.4, RIDGE = 7.3;
	const Paint wall = WallOf(look, true), door = look == Log ? Made(Surface::Wood, 0xB23A2E, .7) : look == Clay ? Made(Surface::Wood, 0x2F7F92, .7) : look == Hut ? Made(Surface::Wood, 0xE0752F, .7) : Made(Surface::Plain, 0x4FB3A6, .45);
	Foot(s, look, HX, HY + .1, .45); House(s, look, HX, HY, .45, EAVES, RIDGE, wall, Trim, r, .12); // Stores stand side by side.
	for (double k : {1.0, -1.0}) {
		const Placed p(s, k > 0 ? s.at : s.at.Turned(Pi));
		Opening(s, look, {HX + .12, 0, .46}, 2.7, 2.75, true, door);
		for (double y : {-2.75, 2.75}) Opening(s, look, {HX + .12, y, 1.5}, .9, 1.25, false, door);
		if (look != Clay) Opening(s, look, {HX + .12, 0, 4.3}, 1.5, 1.35, false, door);
		else { SmallDome(s, {-HX / 2, 0, EAVES + .05}, 1.7, Made(Surface::Plaster, 0xF7EEDC, .85)); std::vector<V3> o{{0, -1.7, EAVES + .4}, {0, 1.7, EAVES + .4}}; for (int i = 0; i <= 10; i++) { const double a = Pi * i / 10; o.push_back({0, 1.7 * std::cos(a), EAVES + .5 + 1.0 * std::sin(a)}); } s.Plate(o, HX - .25, HX + .10, wall); for (double y : {-.8, 0.0, .8}) s.Box({HX + .08, y - .24, EAVES + .55}, {HX + .115, y + .24, EAVES + .55 + (y == 0 ? .7 : .45)}, Made(Surface::Tile, 0x2F7F92, .4), .01); }
	}
	/* The lamp, at the place where the game lights it, and something that shows whose world this is. */
	s.Bar({HX + .05, 0, 3.80}, {HX + .6, 0, 3.72}, .025, .025, 7, Iron); s.Lathe({HX + .6, 0, 3.55}, {{.06, .05}, {.20, -.05}, {.20, -.09}, {.05, -.03}}, 14, Iron); s.Blob({HX + .6, 0, 3.47}, {.07, .07, .08}, 10, colour::Light);
	if (look == Log || look == Hut) { s.Beam({HX - .5, 0, 6.35}, {HX + 1.6, 0, 6.35}, {0, 1, 0}, .18, .22, Oak, .02); s.Bar({HX + 1.45, 0, 6.25}, {HX + 1.45, 0, 4.4}, .02, .02, 6, ship::Rope, false); s.Blob({HX + 1.45, 0, 6.2}, {.13, .07, .16}, 12, Iron); }
	if (look == Log) for (double k : {-1.0, 1.0}) for (int i = 0; i < 6; i++) for (int q = 0; q < 6 - i; q++) { const double y = k * 3.55 - k * (q + i * .5) * .22 * .9; s.Bar({HX + .22, y, .56 + i * .17}, {HX + .82, y, .56 + i * .17}, .09, .09, 8, Vary(Pine, r, .15)); } // Firewood beside the door.
	if (look == Clay) { for (double y : {-1.7, 1.7}) s.Lathe({HX + .55, y * 1.05, 0}, {{.16, 0}, {.32, .22}, {.36, .48}, {.24, .78}, {.14, .88}, {.19, .98}, {0, .96}}, 16, colour::Clay); }
	if (look == Hut) { s.Box({HX + .05, -HY, .33}, {HX + 1.2, HY, .45}, Pine, .015); for (double y : {-3.6, -1.7, 1.7, 3.6}) s.Bar({HX + 1.1, y, -.1}, {HX + 1.1, y, 1.3}, .07, .06, 9, Beams); for (double k : {-1.0, 1.0}) s.Bar({HX + 1.1, k * 3.6, 1.2}, {HX + 1.1, k * 1.7, 1.2}, .045, .045, 8, Beams); }
	if (look == Toy) { ToyButton(s, FaceForward(s.at.Moved({HX + .14, 0, 6.45})), .42, ToyPaint(1), 20); for (double k : {-1.0, 1.0}) s.Bar({HX + .5, k * 1.75, 0}, {HX + .5, k * 1.75, 1.3}, .16, .16, 14, ToyPaint(k > 0 ? 0 : 3)); }
}

/** House of the harbour master, 7 x 9 m, with a room on its roof to look over the water: as HARBOUR_HOUSE. */
void WorldOffice(Shape &s, Look look)
{
	Random r(9810 + look);
	constexpr double HX = 3.2, HY = 4.4, EAVES = 3.3, RIDGE = 5.5;
	const Paint wall = WallOf(look, false);
	Foot(s, look, HX, HY, .30);
	{ const Placed p(s, s.at.Turned(Pi / 2)); House(s, look, HY, HX, .30, EAVES, RIDGE, wall, Flat, r); }
	for (double y : {-3.0, 3.0}) Opening(s, look, {HX + .12, y, 1.15}, 1.1, 1.3, false, Flat);
	Opening(s, look, {HX + .12, 0, .32}, 1.6, 2.2, true, Flat);
	{ const Placed b(s, s.at.Turned(Pi)); for (double y : {-2.6, 0.0, 2.6}) Opening(s, look, {HX + .12, y, 1.15}, 1.0, 1.3, false, Flat); }
	for (int side : {1, 3}) { const Placed p(s, s.at.Turned(side * Pi / 2)); for (double y : {-1.5, 1.5}) Opening(s, look, {HY + .12, y, 1.15}, .95, 1.3, false, Flat); LifeRing(s, {HY + .14, 0, 1.75}, 0, .28); }
	s.Box({HX, -1.2, -.05}, {HX + 1.0, 1.2, .14}, look == Hut ? Pine : Limestone, .03); s.Beam({HX, 0, 2.98}, {HX + 1.25, 0, 2.78}, {0, 1, 0}, 2.7, .10, Flat, .02); for (double k : {-1.0, 1.0}) s.Bar({HX + 1.1, k * 1.2, .1}, {HX + 1.1, k * 1.2, 2.8}, .06, .05, 10, look == Toy ? ToyPaint(1) : Trim);
	/* The room on the roof. */
	{
		const double base = look == Clay ? EAVES : RIDGE - .9; const Placed p(s, s.at.Moved({0, 0, base}));
		House(s, look, 1.25, 1.25, 0, look == Clay ? 2.1 : 2.5, look == Clay ? 0 : 3.5, wall, Flat, r);
		for (int side = 0; side < 4; side++) { const Placed q(s, s.at.Turned(side * Pi / 2)); Opening(s, look, {1.25 + .12, 0, look == Clay ? 1.0 : 1.5}, 1.5, .75, false, Flat); }
		if (look == Clay) SmallDome(s, {0, 0, 2.15}, .95, Made(Surface::Plaster, 0xF7EEDC, .85));
		s.Bar({0, 0, 3.3}, {0, 0, 5.6}, .05, .03, 8, Trim); ShipFlag(s, {0, 0, 4.3}, 1.5, 1.2);
	}
}

/** The only house of a grass airfield, 12 m along y and 8 m deep: as AIR_HUT. */
void WorldLodge(Shape &s, Look look)
{
	Random r(9820 + look);
	constexpr double HX = 3.0, HY = 5.6, EAVES = 2.8, RIDGE = 5.1, FRONT = 4.1;
	Foot(s, look, HX, HY, .30);
	{ const Placed p(s, s.at.Turned(Pi / 2)); House(s, look, HY, HX, .30, EAVES, RIDGE, WallOf(look, false), Flat, r); }
	Opening(s, look, {HX + .12, 0, .32}, 1.4, 2.1, true, Flat); for (double y : {-4.0, -2.1, 2.1, 4.0}) Opening(s, look, {HX + .12, y, 1.1}, 1.0, 1.15, false, Flat);
	{ const Placed b(s, s.at.Turned(Pi)); for (double y : {-3.6, 0.0, 3.6}) Opening(s, look, {HX + .12, y, 1.1}, 1.2, 1.15, false, Flat); }
	for (int side : {1, 3}) { const Placed p(s, s.at.Turned(side * Pi / 2)); Opening(s, look, {HY + .12, 0, 1.1}, 1.3, 1.15, false, Flat); }
	s.Box({HX, -HY, 0}, {FRONT, HY, .22}, look == Clay ? Limestone : Pine, .02); s.Beam({HX + .2, 0, 2.72}, {FRONT + .1, 0, 2.50}, {0, 1, 0}, 2 * HY, .08, look == Clay || look == Hut ? Made(Surface::Cloth, 0xF1E2BE, .9) : Flat, .02);
	for (int i = 0; i < 5; i++) { const double y = -HY + .15 + i * (2 * HY - .3) / 4; if (look == Log || look == Hut) s.Bar({FRONT - .1, y, .2}, {FRONT - .1, y, 2.5}, .09, .08, 9, Beams); else s.Box({FRONT - .2, y - .08, .2}, {FRONT - .04, y + .08, 2.5}, look == Toy ? ToyPaint(i) : Tin, .02); }
	for (double y : {-3.0, 3.0}) { s.Box({HX + .22, y - .8, .55}, {HX + .60, y + .8, .62}, Pine, .015); for (double q : {-.6, .6}) s.Box({HX + .26, y + q - .04, .2}, {HX + .56, y + q + .04, .56}, Iron, .01); }
	if (look == Log) { s.Box({-1.9, 3.1, RIDGE - 1.8}, {-1.2, 3.8, RIDGE + .9}, Rubble, .04); }
	if (look == Clay) SmallDome(s, {0, -3.4, EAVES + .05}, 1.5, Made(Surface::Plaster, 0xF7EEDC, .85));
}

/* ---- The terminal of a small airport, in bays as TERMINAL_TOWN. ---- */

constexpr double HIGH = 4.9, RIDGE = 8.3;
void Long(Shape &s, const SafeFunction<void(bool air)> &make) { make(true); const Placed p(s, s.at.Moved({-TERMINAL_DEEP, 0, 0}).Turned(Pi)); make(false); }

void WorldBay(Shape &s, Look look)
{
	Random r(9830 + look);
	const Paint wall = WallOf(look, false), foot = look == Clay ? Limestone : look == Toy ? Made(Surface::Plain, 0x5A8FE0, .45) : Rubble;
	Long(s, [&](bool air) {
		s.Box({-.3, -6, 0}, {.10, 6, .55}, foot, .02); Skin(s, look, -.12, 6, .55, HIGH, 0, wall, false, r);
		for (double y : {-4.0, 0.0, 4.0}) { const bool door = air && y == 0; Opening(s, look, {.06, y, door ? .10 : 1.15}, 1.9, door ? 2.75 : 2.0, door, Flat); if (!door) s.Box({.0, y - 1.2, .92}, {.24, y + 1.2, 1.04}, look == Toy ? ToyPaint(1) : Trim, .02); }
		for (double y : {-2.0, 2.0}) { if (look == Log || look == Hut) s.Bar({.18, y, 0}, {.18, y, HIGH}, .13, .11, 10, Beams); else s.Box({-.1, y - .24, 0}, {.16, y + .24, HIGH - .1}, look == Toy ? ToyPaint(y > 0 ? 0 : 6) : wall.Times(1.05), .05); }
		s.Box({-.2, -6, HIGH - .42}, {.13, 6, HIGH - .16}, Flat, .01);
		for (double y : {-5.88, 2.0}) { s.Bar({.18, y, 4.15}, {.42, y, 4.22}, .02, .02, 8, Iron); Lantern(s, {.42, y, 4.22}, .32); }
		if (look == Clay) { s.Box({-.3, -6, HIGH - .1}, {.12, 6, HIGH + .75}, wall, .015); for (int i = 0; i < 12; i++) s.Bar({-.1, -5.5 + i, HIGH - .02}, {.42 + r.Around(.05), -5.5 + i, HIGH - .02}, .09, .08, 9, Vary(Beams, r, .1)); for (int i = 0; i < 24; i++) s.Box({.10, -6 + i * .5 + .012, HIGH + .35}, {.145, -5.5 + i * .5 - .012, HIGH + .60}, Made(Surface::Tile, i % 2 ? 0x2F7F92 : 0xF1E3C2, .4), .01); }
	});
	if (look == Clay) { s.Box({-19.8, -6, HIGH - .1}, {-.2, 6, HIGH + .12}, Made(Surface::Stone, 0xD8C29A, .95), .01); SmallDome(s, {-10, 0, HIGH + .1}, 1.9, Made(Surface::Plaster, 0xF7EEDC, .85)); return; }
	const Placed p(s, s.at.Moved({-10, 0, 0}).Turned(Pi / 2)); RoofOver(s, look, 6, -6, 10, HIGH, RIDGE, r);
}
void WorldEnd(Shape &s, Look look)
{
	Random r(9840 + look);
	const Placed p(s, s.at.Moved({-10, 0, 0}).Turned(Pi / 2)); const Paint wall = WallOf(look, false);
	s.Box({.0, -10.1, 0}, {.42, 10.1, .55}, look == Clay ? Limestone : look == Toy ? Made(Surface::Plain, 0x5A8FE0, .45) : Rubble, .02);
	Skin(s, look, .26, 10, .55, look == Clay ? HIGH + .75 : HIGH, look == Clay ? 0 : RIDGE, wall, false, r);
	for (double y : {-6.7, 0.0, 6.7}) Opening(s, look, {.42, y, 1.15}, 3.0, 2.2, false, Flat);
	if (look == Clay) { for (double y : {-9.9, 9.9}) s.Lathe({.1, y, HIGH + .7}, {{.32, 0}, {.32, .10}, {.17, .20}, {.27, .48}, {.13, .74}, {0, .82}}, 18, wall); return; }
	Barge(s, look, .42, 10, HIGH, RIDGE, look == Toy ? Made(Surface::Plain, 0xFFFBF0, .45) : look == Log ? Trim : Flat);
	Opening(s, look, {.42, 0, 5.2}, 2.4, 1.3, false, Flat);
}
/** A cross roof over a bay with the name on a board. In the south a gate with a dome. */
void WorldGable(Shape &s, Look look)
{
	Random r(9850 + look);
	constexpr double HALF = 3.4, LOW = HIGH + .1, TOP = 7.9;
	const Paint wall = WallOf(look, false);
	if (look == Clay) {
		std::vector<V3> o{{0, -HALF, 3.75}, {0, HALF, 3.75}, {0, HALF, 6.0}}; for (int i = 0; i <= 14; i++) { const double a = Pi * i / 14; o.push_back({0, 2.6 * std::cos(a), 6.2 + 1.7 * std::sin(a)}); } o.push_back({0, -HALF, 6.0}); s.Plate(o, -.5, .36, wall);
		SmallDome(s, {-2.6, 0, HIGH + .1}, 2.0, Made(Surface::Plaster, 0xF7EEDC, .85));
	} else {
		{ const Placed p(s, s.at.Moved({.22, 0, 0})); std::vector<V3> o{{0, -HALF, LOW - .7}, {0, HALF, LOW - .7}, {0, HALF, LOW + .3}, {0, 0, TOP}, {0, -HALF, LOW + .3}}; s.Plate(o, -.5, .02, wall.Times(.8)); Skin(s, look, .08, HALF, LOW - .7, LOW + .3, TOP, wall, false, r); }
		RoofOver(s, look, .75, -8.4, HALF, LOW + .3, TOP, r); Barge(s, look, .78, HALF, LOW + .3, TOP, look == Toy ? Made(Surface::Plain, 0xFFFBF0, .45) : look == Log ? Trim : Flat);
	}
	{ const Placed c(s, FaceForward(s.at.Moved({.40, 0, 6.65}))); s.Lathe({0, 0, 0}, {{.62, -.05}, {.62, .10}, {.50, .12}, {.48, .06}, {0, .06}}, 28, look == Toy ? ToyPaint(1) : Trim); s.Lathe({0, 0, .055}, {{.47, 0}, {.47, .02}, {0, .02}}, 28, Glass); }
	s.Box({.25, -2.5, 4.95}, {.50, 2.5, 5.65}, Flat, .03); for (int i = 0; i < 9; i++) s.Box({.49, -2.0 + i * .45, 5.12}, {.525, -1.72 + i * .45, i % 3 == 1 ? 5.40 : 5.48}, Trim, .006);
}

} // namespace

void MakePortWorld(Shape &s, int i)
{
	const int n = i - piece::PORT_STORE_LOG; const Look look = static_cast<Look>(n % 4);
	switch (n / 4) {
		case 0: WorldStore(s, look); break;
		case 1: WorldOffice(s, look); break;
		case 2: WorldLodge(s, look); break;
		case 3: WorldBay(s, look); break;
		case 4: WorldEnd(s, look); break;
		default: WorldGable(s, look); break;
	}
}

} // namespace rv::art
