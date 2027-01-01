// Riverfold: models for airports.
#include "ship_kit.h"
#include "rvart/airport.h"
#include "rvart/safe.h"

namespace rv::art {

namespace {

using colour::Glass, colour::Iron, colour::Limestone, colour::Clay, colour::Pine;
const Paint Tint = Made(Surface::Metal, 0xFFFFFF, .45, true), Flat = Made(Surface::Plain, 0xFFFFFF, .55, true), White = Made(Surface::Metal, 0xF8F3E6, .45), Wall = Made(Surface::Plaster, 0xF7EFDD, .9), Grey = Made(Surface::Metal, 0x8E979C, .5), Silver = Made(Surface::Metal, 0xC3C8CB, .3), Black = Made(Surface::Metal, 0x2B2C31, .5), Yellow = Made(Surface::Metal, 0xF0B32C, .45), Orange = Made(Surface::Plain, 0xF07A2C, .5), Brick = Made(Surface::Brick, 0xC4694A, .9), Floor = Made(Surface::Stone, 0xBDB6A8, .9), Concrete = Made(Surface::Stone, 0xE4DDCD, .85), Dark = Made(Surface::Plain, 0x23252A, .9), Rubber = Made(Surface::Plain, 0x232122, .9), Red = Made(Surface::Metal, 0xD0402F, .45);

/** Window in a wall that looks along x: `at` is the middle of its lower edge. */
void Pane(Shape &s, V3 at, double wide, double high, const Paint &frame, int bars = 1, bool cross = true)
{
	const Placed p(s, s.at.Moved(at));
	s.Box({-.06, -wide / 2 - .10, -.10}, {.07, wide / 2 + .10, high + .10}, frame, .02); s.Box({.05, -wide / 2, 0}, {.085, wide / 2, high}, Glass, .006);
	for (int i = 1; i <= bars; i++) s.Box({.07, -wide / 2 + wide * i / (bars + 1) - .03, .004}, {.105, -wide / 2 + wide * i / (bars + 1) + .03, high - .004}, frame, .006);
	if (cross) s.Box({.07, -wide / 2 + .004, high * .66 - .03}, {.10, wide / 2 - .004, high * .66 + .03}, frame, .006);
}
void Doors(Shape &s, V3 at, double wide, double high, const Paint &frame) { Pane(s, at, wide, high, frame, 1, false); const Placed p(s, s.at.Moved(at)); for (double k : {-1.0, 1.0}) s.Bar({.14, k * .14, high * .36}, {.14, k * .14, high * .60}, .025, .025, 8, colour::Brass); }
void Tyre(Shape &s, V3 at, double r, double w)
{
	const Placed p(s, AlongY(s.at.Moved(at)));
	s.Lathe({0, 0, 0}, {{r * .56, -w * .42}, {r * .9, -w * .5}, {r, -w * .3}, {r, w * .3}, {r * .9, w * .5}, {r * .56, w * .42}}, 24, Rubber);
	s.Lathe({0, 0, 0}, {{0, -w * .3}, {r * .3, -w * .32}, {r * .56, -w * .42}}, 20, Silver); s.Lathe({0, 0, 0}, {{r * .56, w * .42}, {r * .3, w * .32}, {0, w * .3}}, 20, Silver);
}
void Wheels(Shape &s, std::initializer_list<double> xs, double half, double r, double w) { for (double x : xs) { for (double k : {1.0, -1.0}) Tyre(s, {x, k * half, r}, r, w); s.Bar({x, -half, r}, {x, half, r}, .06, .06, 10, Black); } }
void Beacon(Shape &s, V3 at) { s.Lathe(at, {{.10, 0}, {.10, .05}}, 14, Black); s.Blob(at + V3{0, 0, .11}, {.085, .085, .09}, 14, Made(Surface::Lamp, 0xF6A02C, .3)); }

/* ---------------------------------------------------------------- Terminals: bays of 12 m along y, from x = -20 to 0 */

/** Both long sides. `make` works in a frame where x = 0 is the outside of the wall. */
void Sides(Shape &s, const SafeFunction<void(bool air)> &make) { make(true); const Placed p(s, s.at.Moved({-TERMINAL_DEEP, 0, 0}).Turned(Pi)); make(false); }

constexpr double TOWN_WALL = 4.9, TOWN_RIDGE = 8.3;
void TownBay(Shape &s)
{
	Random r(9951);
	Sides(s, [&](bool air) {
		s.Box({-.40, -6, 0}, {0, 6, TOWN_WALL}, Wall, .005); s.Box({-.3, -6, 0}, {.06, 6, .75}, Brick, .01); s.Box({-.3, -6, .75}, {.10, 6, .87}, Limestone, .015); s.Box({-.3, -6, TOWN_WALL - .42}, {.07, 6, TOWN_WALL - .20}, Flat, .01);
		for (double y : {-2.0, 2.0}) { s.Box({-.2, y - .24, .0}, {.13, y + .24, TOWN_WALL - .43}, Brick, .02); s.Box({-.2, y - .30, TOWN_WALL - .60}, {.17, y + .30, TOWN_WALL - .425}, Limestone, .02); }
		for (double k : {-1.0, 1.0}) s.Box({-.2, k > 0 ? 5.76 : -6, .0}, {.13, k > 0 ? 6 : -5.76, TOWN_WALL - .43}, Brick, .01);
		for (double y : {-4.0, 0.0, 4.0}) {
			const bool door = air ? y == 0 : false;
			if (door) Doors(s, {0, y, .12}, 1.9, 2.75, White); else { Pane(s, {0, y, 1.15}, 1.9, 1.9, White, 3); s.Box({-.1, y - 1.2, .92}, {.20, y + 1.2, 1.04}, Limestone, .02); }
			/* Round top over each. */
			std::vector<V3> arc; for (int i = 0; i <= 14; i++) { const double a = Pi * i / 14; arc.push_back({0, y + 1.05 * std::cos(a), 3.12 + .78 * std::sin(a)}); }
			s.Plate(arc, -.05, .075, Glass); for (int i = 0; i < 14; i++) s.Beam(V3{.02, arc[i].y, arc[i].z}, V3{.02, arc[i + 1].y, arc[i + 1].z}, {1, 0, 0}, .20, .11, White, .01); for (int i : {4, 7, 10}) s.Beam({.075, y, 3.12}, {.075, arc[i].y, arc[i].z}, {1, 0, 0}, .05, .05, White, .005);
			if (!door) { s.Box({.02, y - 1.0, .62}, {.36, y + 1.0, .92}, Pine.Times(.8), .02); for (int i = 0; i < 9; i++) { const double q = y - .88 + i * .22; s.Blob({.20, q, .98}, {.13, .13, .12}, 8, Vary(colour::Green, r, .2)); s.Blob({.24, q + .05, 1.08}, {.055, .055, .05}, 8, Made(Surface::Leaf, i % 3 ? 0xE2553F : 0xF6D36A, .7)); } }
		}
		for (double y : {-5.88 + .0, 2.0}) { s.Bar({.18, y, 4.15}, {.42, y, 4.22}, .02, .02, 8, Black); Lantern(s, {.42, y, 4.22}, .32); }
		/* Boards under the edge of the roof. */
		s.Box({-.4, -6, TOWN_WALL}, {.80, 6, TOWN_WALL + .10}, White, .02); for (int i = 0; i < 12; i++) s.Box({.1, -5.6 + i * 1.02, TOWN_WALL - .18}, {.72, -5.46 + i * 1.02, TOWN_WALL + .01}, White, .015);
		s.Bar({.92, -6, TOWN_WALL + .06}, {.92, 6, TOWN_WALL + .06}, .10, .10, 12, Made(Surface::Metal, 0x7F8D8F, .45), false);
	});
	for (double k : {1.0, -1.0}) {
		const Placed p(s, k > 0 ? s.at : s.at.Moved({-TERMINAL_DEEP, 0, 0}).Turned(Pi));
		TilePlane(s, {.95, -6, TOWN_WALL + .12}, {.95, 6, TOWN_WALL + .12}, {-10, 6, TOWN_RIDGE}, {-10, -6, TOWN_RIDGE}, Cover::Pantile, r);
	}
	s.Beam({-20.9, 0, TOWN_WALL}, {-10, 0, TOWN_RIDGE - .14}, {0, 1, 0}, 11.98, .08, Pine, .01); s.Beam({.9, 0, TOWN_WALL}, {-10, 0, TOWN_RIDGE - .14}, {0, 1, 0}, 11.98, .08, Pine, .01);
	RidgeTiles(s, {-10, -6, TOWN_RIDGE + .04}, {-10, 6, TOWN_RIDGE + .04}, Cover::Pantile, r);
}
void TownEnd(Shape &s)
{
	/* Closes a side at y = 0, looking along y. The same from both ends. */
	const Placed p(s, s.at.Moved({-10, 0, 0}).Turned(Pi / 2)); // x is now outwards, and y goes from 10 to -10.
	const V3 o[] = {{0, -10, 0}, {0, 10, 0}, {0, 10, TOWN_WALL}, {0, 0, TOWN_RIDGE - .1}, {0, -10, TOWN_WALL}};
	s.Plate(o, -.05, .30, Wall); s.Box({.0, -10.05, 0}, {.37, 10.05, .75}, Brick, .01); s.Box({.0, -10.08, .75}, {.41, 10.08, .87}, Limestone, .015);
	for (double y : {-10.0, -3.4, 3.4, 10.0}) s.Box({.05, y - .26, 0}, {.43, y + .26, TOWN_WALL - .1}, Brick, .02);
	for (double y : {-6.7, 0.0, 6.7}) { Pane(s, {.30, y, 1.15}, 3.0, 2.3, White, 3); s.Box({.2, y - 1.7, .92}, {.52, y + 1.7, 1.04}, Limestone, .02); }
	for (double k : {1.0, -1.0}) s.Beam({.30, k * 11.1, TOWN_WALL - .27}, {.30, 0, TOWN_RIDGE + .02}, {1, 0, 0}, .36, .34, White, .02);
	{ const Placed c(s, FaceForward(s.at.Moved({.30, 0, 6.1}))); s.Lathe({0, 0, 0}, {{1.05, 0}, {1.05, .10}, {.90, .14}, {.88, .08}, {0, .08}}, 36, Flat); s.Lathe({0, 0, .078}, {{.86, 0}, {.86, .02}, {0, .02}}, 36, White); }
	for (int i = 0; i < 12; i++) { const double a = Pi / 6 * i; s.Beam({.405, .66 * std::cos(a), 6.1 + .66 * std::sin(a)}, {.405, .80 * std::cos(a), 6.1 + .80 * std::sin(a)}, {1, 0, 0}, .02, .05, Black, .003); }
	s.Beam({.415, 0, 6.1}, {.415, .30, 6.42}, {1, 0, 0}, .02, .08, Black, .004); s.Beam({.425, 0, 6.1}, {.425, -.18, 6.72}, {1, 0, 0}, .02, .05, Black, .004);
}

constexpr double CITY_HIGH = 9.0;
void CityBay(Shape &s)
{
	Sides(s, [&](bool air) {
		s.Box({-.4, -6, 0}, {0, 6, CITY_HIGH}, Wall, .004);
		/* Below: glass between thin posts. Above: one long window. */
		s.Box({-.2, -6, 0}, {.07, 6, .45}, Made(Surface::Stone, 0x8C6B55, .8), .01); s.Box({-.05, -6, .45}, {.045, 6, 3.75}, Glass, .003);
		for (int i = 0; i < 6; i++) { const double y = -5 + i * 2; s.Box({-.05, y - .06, .45}, {.12, y + .06, 3.75}, White, .015); }
		s.Box({-.05, -6, 2.75}, {.09, 6, 2.86}, White, .01); if (air) Doors(s, {.06, 0, .06}, 1.7, 2.6, White);
		s.Box({-.1, -6, 3.75}, {.09, 6, 4.05}, Flat, .01); s.Box({-.2, -6, 4.05}, {air ? 2.4 : 1.4, 6, 4.27}, Concrete, .03); s.Box({air ? 2.36 : 1.36, -6, 4.03}, {air ? 2.44 : 1.44, 6, 4.29}, Flat, .01);
		for (double y : {-3.0, 3.0}) { s.Box({1.0, y - .4, 4.0}, {1.3, y + .4, 4.055}, colour::Light, .01); if (air) s.Bar({2.1, y, 0}, {1.9, y, 4.05}, .08, .08, 14, White); }
		s.Box({-.05, -6, 5.35}, {.045, 6, 7.55}, Glass, .003); s.Box({-.1, -6, 5.22}, {.16, 6, 5.35}, White, .02); s.Box({-.1, -6, 7.55}, {.16, 6, 7.68}, White, .02);
		for (int i = 0; i < 8; i++) { const double y = -5.25 + i * 1.5; s.Box({-.05, y - .05, 5.35}, {.30, y + .05, 7.55}, i % 4 == 1 ? Flat : White, .015); }
		s.Box({-1.0, -6, CITY_HIGH}, {1.1, 6, CITY_HIGH + .28}, Concrete, .04); s.Box({1.05, -6, CITY_HIGH - .03}, {1.13, 6, CITY_HIGH + .31}, Flat, .01);
	});
	s.Box({-19.01, -6, CITY_HIGH + .02}, {-.99, 6, CITY_HIGH + .22}, Made(Surface::Wood, 0xB98A5C, .85), .01);
	/* A garden on the roof along the road: beds between a path of pale stone. */
	{
		Random r(9961);
		const Paint stone = Made(Surface::Stone, 0xEFE4CB, .9), soil = Made(Surface::Plain, 0x6A4A34, .95);
		for (int i = 0; i < 12; i++) for (int j = 0; j < 2; j++) s.Box({-10.7 + j * .9 + .02, -6 + i + .02, CITY_HIGH + .2}, {-9.8 + j * .9 - .02, -5 + i - .02, CITY_HIGH + .245}, Vary(stone, r, .06), .006);
		for (double y : {-3.0, 3.0}) {
			s.Box({-17.6, y - 2.5, CITY_HIGH + .1}, {-14.0, y + 2.5, CITY_HIGH + .62}, Made(Surface::Wood, 0xD6B27A, .8), .03);
			s.Box({-17.45, y - 2.35, CITY_HIGH + .6}, {-14.15, y + 2.35, CITY_HIGH + .66}, soil, .01);
			for (int i = 0; i < 26; i++) { const double q = r.In(.22, .55); s.Blob({r.In(-17.1, -14.5), y + r.In(-2.0, 2.0), CITY_HIGH + .66 + q * .35}, {q, q, q * .8}, 9, Vary(Made(Surface::Plain, i % 5 == 0 ? 0xE58AA0 : i % 5 == 1 ? 0xF2C24E : i % 2 ? 0x6E9B4B : 0x89AE58, .95), r, .10)); }
		}
	}
	/* People look at the aircraft from the roof. */
	{ const V3 v[] = {{.85, -6, CITY_HIGH + .28}, {.85, -4, CITY_HIGH + .28}, {.85, -2, CITY_HIGH + .28}, {.85, 0, CITY_HIGH + .28}, {.85, 2, CITY_HIGH + .28}, {.85, 4, CITY_HIGH + .28}, {.85, 6, CITY_HIGH + .28}}; Railing(s, v, 1.05, White, 3, false); }
	s.Box({-19.8, -6, CITY_HIGH + .2}, {-19.5, 6, CITY_HIGH + .8}, Wall, .02);
	for (double y : {-1.2}) { s.Box({-13.5, y, CITY_HIGH + .2}, {-11.0, y + 2.4, CITY_HIGH + 1.7}, Grey, .05); for (double q : {.6, 1.8}) s.Lathe({-12.9 + q * .9, y + 1.2, CITY_HIGH + 1.69}, {{.48, 0}, {.48, .1}, {.4, .1}, {0, .06}}, 20, Black); }
}
void Folk(Shape &s)
{
	/* Three people at a rail, who look along x. */
	Random r(9955);
	const uint32_t coats[] = {0xD9583A, 0x2E6E93, 0xE0A02E, 0x3F8A6A, 0xB04A6E};
	for (int i = 0; i < 3; i++) { const double y = -.9 + i * .85 + r.Around(.15); const Paint c = Made(Surface::Cloth, coats[(i * 2) % 5], .9); const V3 at{0, y, 0}; s.Bar(at, at + V3{0, 0, .8}, .13, .15, 12, Made(Surface::Cloth, 0x3C4450, .9)); s.Blob(at + V3{0, 0, 1.12}, {.17, .23, .38}, 16, c); s.Blob(at + V3{.02, 0, 1.62}, {.12, .115, .14}, 14, Made(Surface::Plain, 0xE8B48E, .8)); s.Blob(at + V3{-.02, 0, 1.70}, {.135, .13, .11}, 14, Made(Surface::Plain, i % 2 ? 0x5A3B26 : 0x2F2723, .9)); if (i % 2) { s.Bar(at + V3{0, .2, 1.32}, at + V3{.12, .36, 1.85}, .05, .04, 8, c); s.Blob(at + V3{.12, .37, 1.88}, {.05, .05, .05}, 8, Made(Surface::Plain, 0xE8B48E, .8)); } else s.Bar(at + V3{0, -.2, 1.35}, at + V3{.42, -.10, 1.2}, .05, .04, 8, c); }
}
void Parasol(Shape &s)
{
	/* A table with a sunshade and three stools. */
	const V3 at{0, 0, 0}; const double y = 1; s.Lathe(at, {{.35, 0}, {.35, .05}, {.04, .07}, {.04, .72}, {.55, .74}, {.55, .78}, {0, .78}}, 20, White); s.Bar(at + V3{0, 0, .7}, at + V3{0, 0, 2.5}, .03, .03, 8, White); s.Lathe(at + V3{0, 0, 2.05}, {{1.5, 0}, {1.48, .03}, {.8, .32}, {0, .5}}, 16, Flat); for (int i = 0; i < 3; i++) { const double a = 2.1 * i + y; s.Lathe(at + V3{1.0 * std::cos(a), 1.0 * std::sin(a), 0}, {{.20, 0}, {.05, .04}, {.05, .42}, {.22, .44}, {.22, .50}, {0, .50}}, 14, Pine); }
}
void TownGable(Shape &s)
{
	/* A cross roof over a bay: its front looks along x at x = 0.3, and it ends in the great roof. */
	Random r(9956);
	constexpr double HALF = 3.4, LOW = TOWN_WALL + .1, HIGH = 8.0;
	const V3 o[] = {{0, -HALF, LOW - .6}, {0, HALF, LOW - .6}, {0, HALF, LOW + .4}, {0, 0, HIGH - .1}, {0, -HALF, LOW + .4}};
	s.Plate(o, -.6, .30, Wall); s.Box({-9.0, -HALF + .1, LOW - .6}, {-.3, HALF - .1, LOW + .4}, Wall, .02);
	for (double k : {1.0, -1.0}) s.Beam({.36, k * (HALF + .55), LOW - .02}, {.36, 0, HIGH + .12}, {1, 0, 0}, .34, .34, White, .02);
	TilePlane(s, {-8.6, -HALF - .5, LOW + .02}, {.5, -HALF - .5, LOW + .02}, {.5, 0, HIGH + .1}, {-8.6, 0, HIGH + .1}, Cover::Pantile, r); TilePlane(s, {.5, HALF + .5, LOW + .02}, {-8.6, HALF + .5, LOW + .02}, {-8.6, 0, HIGH + .1}, {.5, 0, HIGH + .1}, Cover::Pantile, r);
	RidgeTiles(s, {-8.6, 0, HIGH + .14}, {.5, 0, HIGH + .14}, Cover::Pantile, r);
	/* A round window like a sun, and the name on a board. */
	const double z = 6.15; std::vector<V3> arc; for (int i = 0; i <= 18; i++) { const double a = Pi * i / 18; arc.push_back({0, 1.15 * std::cos(a), z + 1.1 * std::sin(a)}); }
	s.Plate(arc, .2, .33, Glass); for (int i = 0; i < 18; i++) s.Beam({.32, arc[i].y, arc[i].z}, {.32, arc[i + 1].y, arc[i + 1].z}, {1, 0, 0}, .16, .12, White, .01); for (int i : {3, 6, 9, 12, 15}) s.Beam({.34, 0, z}, {.34, arc[i].y, arc[i].z}, {1, 0, 0}, .05, .05, White, .006); s.Box({.2, -1.35, z - .12}, {.46, 1.35, z}, White, .02);
	s.Box({.25, -2.6, 5.05}, {.42, 2.6, 5.75}, Flat, .03); for (int i = 0; i < 9; i++) s.Box({.41, -2.1 + i * .47, 5.22}, {.445, -1.8 + i * .47, i % 3 == 1 ? 5.50 : 5.58}, White, .006);
}

void CityEnd(Shape &s)
{
	const Placed p(s, s.at.Moved({-10, 0, 0}).Turned(Pi / 2));
	s.Box({-.02, -10.02, 0}, {.38, 10.02, CITY_HIGH}, Wall, .02); s.Box({0, -10.05, 0}, {.45, 10.05, .45}, Made(Surface::Stone, 0x8C6B55, .8), .02);
	/* A wall of stone that is higher than the roof, and round windows. */
	s.Box({.1, -3.6, 0}, {.85, 3.6, CITY_HIGH + 2.2}, Made(Surface::Stone, 0xC98F62, .85), .05); { Random r(9954); for (int i = 0; i < 16; i++) for (int j = 0; j < 5; j++) s.Box({.8, -3.5 + j * 1.4 + .02, .1 + i * .69 + .02}, {.90 + r.Unit() * .03, -2.1 + j * 1.4 - .02, .1 + (i + 1) * .69 - .02}, Vary(Made(Surface::Stone, 0xC98F62, .85), r, .10), .03); }
	{ const Placed c(s, FaceForward(s.at.Moved({.90, 0, 8.6}))); s.Lathe({0, 0, 0}, {{1.35, 0}, {1.35, .14}, {1.18, .18}, {1.16, .12}, {0, .12}}, 40, White); s.Lathe({0, 0, .11}, {{1.1, 0}, {1.1, .04}, {0, .04}}, 40, Flat); }
	{ const double z = 8.6, x = 1.06; auto tri = [&](V3 a, V3 b, V3 c) { if (Cross(b - a, c - a).x > 0) s.Tri(a, b, c, White); else s.Tri(a, c, b, White); }; tri({x + .005, .0, z + .85}, {x + .005, .13, z - .55}, {x + .005, -.13, z - .55}); tri({x + .01, 0, z + .35}, {x + .01, .85, z - .28}, {x + .01, -.85, z - .28}); tri({x + .012, 0, z - .30}, {x + .012, .36, z - .68}, {x + .012, -.36, z - .68}); }
	for (double y : {-8.0, -5.4, 5.4, 8.0}) for (double z : {1.9, 6.3}) { const Placed c(s, FaceForward(s.at.Moved({.38, y, z}))); s.Lathe({0, 0, 0}, {{.72, 0}, {.72, .10}, {.60, .12}, {.58, .05}, {0, .05}}, 28, White); s.Lathe({0, 0, .045}, {{.575, 0}, {.575, .02}, {0, .02}}, 28, Glass); }
	s.Box({-.2, -11.1, CITY_HIGH}, {.95, -3.62, CITY_HIGH + .28}, Concrete, .04); s.Box({-.2, 3.62, CITY_HIGH}, {.95, 11.1, CITY_HIGH + .28}, Concrete, .04);
}

/** Height of the great roof at x. */
double Vault(double x) { const double u = (x + 10) / 14.5; return 11.6 + 5.2 * (1 - u * u * u * u) - .9 * u * u; }
void LargeBay(Shape &s)
{
	Sides(s, [&](bool air) {
		s.Box({-.5, -6, 0}, {.12, 6, .7}, Limestone, .02);
		const double top = Vault(0) - .35;
		s.Box({-.25, -6, .7}, {.0, 6, top}, Glass, .003);
		for (int i = 0; i < 6; i++) s.Box({-.1, -5 + i * 2 - .05, .7}, {.12, -5 + i * 2 + .05, top}, White, .01);
		for (double z : {2.9, 5.1, 7.3, 9.5}) s.Box({-.1, -6, z - .045}, {.09, 6, z + .045}, White, .01);
		s.Box({-.3, -6, 4.0}, {.28, 6, 4.75}, Flat, .02); if (air) for (double y : {-3.0, 3.0}) Doors(s, {.05, y, .12}, 1.8, 2.6, White);
		/* Large ribs carry the roof. */
		const V3 rib[] = {{1.6, 0, 0}, {1.35, 0, 4.4}, {1.75, 0, 8.4}, {3.0, 0, Vault(3.0) - .5}}; for (int i = 0; i < 3; i++) s.Beam(rib[i], rib[i + 1], {0, 1, 0}, .28, .55 - i * .08, White, .05); s.Lathe({1.6, 0, 0}, {{.5, 0}, {.45, .25}, {.3, .3}}, 20, Concrete);
		s.Beam({.0, 0, 4.4}, {1.4, 0, 4.4}, {0, 1, 0}, .2, .3, White, .03); s.Beam({.0, 0, 9.0}, {1.95, 0, 9.0}, {0, 1, 0}, .2, .3, White, .03);
	});
	/* The roof: a shell with a thin edge, and a strip of glass in its middle. */
	constexpr int N = 36; const double x0 = -24.2, x1 = 4.2;
	auto at = [&](int i, double y, double down) { const double x = x0 + (x1 - x0) * i / N; return V3{x, y, Vault(x) - down}; };
	auto n = [&](int i, double k) { const double x = x0 + (x1 - x0) * i / N, d = (Vault(x + .01) - Vault(x - .01)) / .02; return Norm({-d, 0, 1}) * k; };
	for (int i = 0; i < N; i++) {
		const bool glass = i >= 16 && i < 20;
		Facing(s, at(i, -6, 0), at(i + 1, -6, 0), at(i + 1, 6, 0), at(i, 6, 0), n(i, 1), n(i + 1, 1), n(i + 1, 1), n(i, 1), glass ? Glass : White); Facing(s, at(i, -6, .35), at(i + 1, -6, .35), at(i + 1, 6, .35), at(i, 6, .35), n(i, -1), n(i + 1, -1), n(i + 1, -1), n(i, -1), Pine);
		if (glass) for (int j = 0; j < 6; j++) s.Beam(at(i, -5 + j * 2, 0), at(i + 1, -5 + j * 2, 0), {0, 1, 0}, .08, .12, White, .01);
	}
	for (int i : {16, 18, 20}) s.Beam(at(i, -6, 0), at(i, 6, 0), {1, 0, 0}, .14, .12, White, .01);
	for (int i : {4, 8, 12, 24, 28, 32}) s.Beam(at(i, -6, -.02), at(i, 6, -.02), {1, 0, 0}, .10, .07, Silver, .01);
	for (int i : {0, N}) s.Box({at(i, 0, 0).x - .10, -6, at(i, 0, 0).z - .42}, {at(i, 0, 0).x + .10, 6, at(i, 0, 0).z + .06}, Flat, .03);
}
void LargeEnd(Shape &s)
{
	/* Glass under the vault, with ribs. */
	const Placed p(s, s.at.Moved({-10, 0, 0}).Turned(Pi / 2));
	s.Box({-.1, -10.1, 0}, {.42, 10.1, .7}, Limestone, .02);
	std::vector<V3> o{{0, -10, .7}, {0, 10, .7}}; for (int i = 0; i <= 16; i++) { const double y = 10 - i * 1.25; o.push_back({0, y, Vault(-10 + y) - .3}); }
	s.Plate(o, -.05, .20, Glass);
	for (int i = -5; i <= 5; i++) s.Box({.1, i * 2.0 - .07, .7}, {.40, i * 2.0 + .07, Vault(-10 + i * 2.0) - .33}, White, .02);
	for (double z : {2.9, 5.1, 7.3, 9.5}) s.Box({.1, -10, z - .05}, {.34, 10, z + .05}, White, .01);
	s.Box({.0, -10.1, 4.0}, {.46, 10.1, 4.75}, Flat, .02);
	/* The roof goes on a bit. */
	constexpr int N = 30; for (int i = 0; i < N; i++) { const double a = -14.2 + 28.4 * i / N, b = -14.2 + 28.4 * (i + 1) / N; s.Beam({.8, a, Vault(-10 + a) - .17}, {.8, b, Vault(-10 + b) - .17}, {1, 0, 0}, 1.7, .42, White, .02); }
}
void Porch(Shape &s)
{
	/* The way in from the road, looking along x. */
	for (double y : {-1.6, 1.6}) Doors(s, {.10, y, .10}, 2.2, 2.55, White);
	s.Box({-.1, -4, 3.15}, {3.9, 4, 3.38}, White, .05); s.Box({3.82, -4.05, 3.05}, {4.0, 4.05, 3.62}, Tint, .03); for (double k : {1.0, -1.0}) { s.Box({.0, k * 4 - .08, 3.05}, {3.9, k * 4 + .08, 3.60}, Tint, .03); s.Bar({3.4, k * 3.5, 0}, {3.4, k * 3.5, 3.18}, .10, .10, 16, White); s.Lathe({3.4, k * 3.5, 0}, {{.24, 0}, {.22, .2}, {.1, .24}}, 16, Limestone); }
	for (double y : {-2.4, 0.0, 2.4}) s.Box({1.6, y - .5, 3.10}, {2.0, y + .5, 3.155}, colour::Light, .01);
	s.Box({0, -3.2, 0}, {3.0, 3.2, .06}, Made(Surface::Cloth, 0x9A3B32, .95), .01);
	for (double k : {1.0, -1.0}) { s.Lathe({.75, k * 3.45, 0}, {{.30, 0}, {.38, .5}, {.40, .55}, {.34, .55}, {.33, .48}, {0, .48}}, 18, Clay); Random r(k > 0 ? 3 : 4); for (int i = 0; i < 26; i++) { const double a = r.Around(Pi), q = r.Unit() * .34; s.Blob({.75 + q * std::cos(a), k * 3.45 + q * std::sin(a), .62 + r.Unit() * .55 * (1 - q)}, {.11, .11, .10}, 8, Vary(colour::Green, r, .2)); } }
	/* A small train of luggage carts. */
	for (int i = 0; i < 4; i++) { const Placed c(s, s.at.Moved({.55 + i * .26, 5.2, 0})); s.Bar({0, -.28, .12}, {0, -.28, 1.0}, .02, .02, 8, Silver); s.Bar({0, .28, .12}, {0, .28, 1.0}, .02, .02, 8, Silver); s.Bar({0, -.28, 1.0}, {0, .28, 1.0}, .024, .024, 8, Orange); s.Box({0, -.28, .12}, {.75, .28, .15}, Silver, .008); }
}
void Sign(Shape &s)
{
	/* An aircraft in a ring, on two posts, to be seen from both sides. */
	for (double y : {-.9, .9}) s.Box({-.08, y - .08, -.4}, {.08, y + .08, .95}, White, .02);
	const Placed p(s, FaceForward(s.at.Moved({0, 0, 2.2}))); s.Lathe({0, 0, -.12}, {{0, 0}, {1.35, 0}, {1.42, .04}, {1.42, .20}, {1.35, .24}, {0, .24}}, 48, Tint);
	for (double k : {1.0, -1.0}) { const double z = k * .13; auto tri = [&](V3 a, V3 b, V3 c) { if (Cross(b - a, c - a).z * k > 0) s.Tri(a, b, c, White); else s.Tri(a, c, b, White); }; auto quad = [&](V3 a, V3 b, V3 c, V3 d) { tri(a, b, c); tri(a, c, d); }; const V3 u = {-.70, .70, 0}, v = {.70, .70, 0}; auto q = [&](double a, double b, double e) { V3 w = u * a + v * b; w.z = z + k * e; return w; }; quad(q(1.05, 0, 0), q(.8, .12, 0), q(-.95, .08, 0), q(-.95, -.08, 0)); tri(q(1.05, 0, 0), q(-.95, -.08, 0), q(.8, -.12, 0)); tri(q(.35, 0, .004), q(-.35, 1.0, .004), q(-.12, 0, .004)); tri(q(.35, 0, .004), q(-.35, -1.0, .004), q(-.12, 0, .004)); tri(q(-.55, 0, .004), q(-.95, .42, .004), q(-.85, 0, .004)); tri(q(-.55, 0, .004), q(-.95, -.42, .004), q(-.85, 0, .004)); }
}

/* ---------------------------------------------------------------- Towers */

/** The room with the view: eight panes that lean out, from z, with a roof. */
void Cab(Shape &s, double z, double r, double high, const Paint &roof)
{
	constexpr int N = 8;
	auto at = [&](double q, int i, double h) { const double a = 2 * Pi * (i + .5) / N; return V3{q * std::cos(a), q * std::sin(a), h}; };
	const double out = r + high * .22;
	s.Lathe({0, 0, z - .25}, {{0, 0}, {r + .9, 0}, {r + .95, .05}, {r + .95, .22}, {0, .25}}, 40, Concrete);
	std::vector<V3> rail; for (int i = 0; i <= 16; i++) { const double a = 2 * Pi * i / 16; rail.push_back({(r + .85) * std::cos(a), (r + .85) * std::sin(a), z}); } Railing(s, rail, 1.0, White, 2, false);
	for (int i = 0; i < N; i++) {
		const V3 a = at(r, i, z), b = at(r, i + 1, z), c = at(out, i + 1, z + high), d = at(out, i, z + high), low0 = a + (d - a) * .26, low1 = b + (c - b) * .26;
		s.Quad(a, b, low1, low0, White); s.Quad(low0, low1, c, d, Glass); s.Beam(a, d, Norm({a.x, a.y, 0}), .14, .14, White, .02); s.Beam(low0, low1, {0, 0, 1}, .10, .12, White, .015);
	}
	s.Lathe({0, 0, z + high}, {{0, -.02}, {out + .5, -.02}, {out + .62, .08}, {out + .62, .30}, {out + .3, .42}, {0, .80}}, 40, roof);
	s.Lathe({0, 0, z + high + .6}, {{.55, 0}, {.5, .5}, {0, .55}}, 20, White); s.Bar({0, 0, z + high + 1.1}, {0, 0, z + high + 3.2}, .06, .03, 10, White); s.Blob({0, 0, z + high + 3.25}, {.13, .13, .15}, 14, Made(Surface::Lamp, 0xE8402E, .3));
	for (int i = 0; i < 4; i++) { const double a = Pi / 2 * i + .4; const V3 q{1.7 * std::cos(a), 1.7 * std::sin(a), z + high + .55}; s.Bar(q, q + V3{0, 0, 1.5 + .3 * (i % 2)}, .025, .012, 8, White); }
}
void TowerSmall(Shape &s)
{
	/* 10 m: a white house of boards with the room on top. */
	constexpr double H = 3.0;
	s.Box({-H - .15, -H - .15, 0}, {H + .15, H + .15, .5}, Brick, .03);
	for (int q = 0; q < 4; q++) { const Placed t(s, s.at.Turned(q * Pi / 2)); const int n = 24; for (int i = 0; i < n; i++) s.Beam({H, -H, .5 + (i + .5) * .215}, {H, H, .5 + (i + .5) * .215}, Norm({1, 0, .1}), .05, .225, White, .008); s.Box({H - .1, H - .1, .45}, {H + .06, H + .06, 5.7}, Tint, .02); for (double z : {1.4, 3.7}) if (q || z > 2) for (double y : {-1.4, 1.4}) Pane(s, {H + .03, y, z}, 1.1, 1.2, Tint, 1); if (!q) { Doors(s, {H + .03, 0, .5}, 1.2, 2.1, Tint); s.Box({H, -1.0, 0}, {H + .9, 1.0, .25}, Limestone, .03); s.Box({H, -.8, .2}, {H + .45, .8, .48}, Limestone, .03); s.Beam({H, 0, 3.05}, {H + 1.1, 0, 2.85}, {0, 1, 0}, 2.0, .08, Tint, .02); } }
	Cab(s, 5.9, 2.5, 2.1, Tint);
	DeckStairs(s, {-H - .75, H, .1}, {-H - .75, -1.6, 5.7}, .8, White);
}
void TowerMiddle(Shape &s)
{
	/* 18 m, of brick with a white frame. */
	constexpr double H = 2.8;
	s.Box({-5, -5, 0}, {5, 5, 3.6}, Wall, .05); s.Box({-5.06, -5.06, 0}, {5.06, 5.06, .5}, Brick, .02); s.Box({-5.3, -5.3, 3.6}, {5.3, 5.3, 3.85}, Tint, .04);
	for (int q = 0; q < 4; q++) {
		const Placed t(s, s.at.Turned(q * Pi / 2));
		for (double y : {-3.0, 0.0, 3.0}) if (q || y != 0) Pane(s, {5.0, y, 1.2}, 1.8, 1.6, White, 2); else Doors(s, {5.02, 0, .1}, 1.8, 2.4, White);
		s.Box({H - .4, -H + .02, 3.8}, {H, H - .02, 13.0}, Brick, .01); for (double y : {-H + .25, H - .25}) s.Box({H - .1, y - .28, 3.8}, {H + .10, y + .28, 13.0}, Wall, .02);
		s.Box({H - .05, -.62, 5.0}, {H + .05, .62, 12.2}, Glass, .01); for (int i = 0; i <= 6; i++) s.Box({H - .02, -.7, 5.0 + i * 1.2 - .06}, {H + .11, .7, 5.0 + i * 1.2 + .06}, White, .015); for (double k : {1.0, -1.0}) s.Box({H - .02, k * .7 - .07, 4.94}, {H + .12, k * .7 + .07, 12.26}, White, .015);
	}
	s.Lathe({0, 0, 12.9}, {{3.4, 0}, {3.6, .15}, {3.6, .5}, {4.0, .75}, {0, .8}}, 40, Tint);
	Cab(s, 13.9, 3.1, 2.7, Tint);
}
void TowerFoot(Shape &s)
{
	/* 12 x 12 m, 5 m high, with a round part. */
	s.Box({-6, -6, 0}, {6, 6, 4.4}, Wall, .06); s.Box({-6.05, -6.05, 0}, {6.05, 6.05, .5}, Limestone, .02); s.Box({-6.3, -6.3, 4.4}, {6.3, 6.3, 4.75}, Tint, .05);
	for (int q = 0; q < 4; q++) { const Placed t(s, s.at.Turned(q * Pi / 2)); s.Box({5.95, -5.2, 1.3}, {6.05, 5.2, 3.3}, Glass, .01); for (int i = 0; i <= 8; i++) if (q || std::abs(i - 4) > 1) s.Box({5.97, -5.2 + i * 1.3 - .06, 1.24}, {6.13, -5.2 + i * 1.3 + .06, 3.36}, White, .015); for (double z : {1.24, 3.36}) s.Box({5.97, -5.26, z - .06}, {6.15, 5.26, z + .06}, White, .015); if (!q) { Doors(s, {6.05, 0, .06}, 1.9, 2.6, White); s.Box({6, -1.6, 2.95}, {7.6, 1.6, 3.1}, Tint, .03); } }
	for (double y : {-3.6, 3.6}) { s.Box({-4.8, y - .9, 4.7}, {-3.0, y + .9, 5.7}, Grey, .05); s.Lathe({-3.9, y, 5.69}, {{.6, 0}, {.6, .08}, {.5, .08}, {0, .05}}, 20, Black); }
	s.Lathe({0, 0, 4.7}, {{3.1, 0}, {3.0, .2}, {2.35, .3}}, 36, Concrete);
}
void TowerShaft(Shape &s)
{
	/* 6 m of it. */
	s.Lathe({0, 0, 0}, {{2.2, 0}, {2.2, 6}}, 40, Concrete); s.Lathe({0, 0, 5.82}, {{2.2, 0}, {2.26, .03}, {2.26, .15}, {2.2, .18}}, 40, Concrete.Times(.85));
	for (int q = 0; q < 3; q++) { const Placed t(s, s.at.Turned(q * 2 * Pi / 3 + .6)); s.Box({2.05, -.22, 0}, {2.55, .22, 6}, Tint, .01); }
	{ const Placed t(s, s.at.Turned(-.45)); s.Box({2.0, -.35, .5}, {2.25, .35, 5.4}, Glass, .01); for (int i = 0; i <= 4; i++) s.Box({2.0, -.42, .5 + i * 1.225 - .05}, {2.30, .42, .5 + i * 1.225 + .05}, White, .01); }
}
void TowerCab(Shape &s)
{
	s.Lathe({0, 0, 0}, {{2.2, 0}, {2.4, .5}, {4.2, 2.6}, {4.5, 3.0}, {4.5, 3.4}, {4.1, 3.5}}, 48, Concrete); s.Lathe({0, 0, 3.0}, {{4.505, 0}, {4.56, .03}, {4.56, .35}, {4.505, .38}}, 48, Tint);
	s.Lathe({0, 0, 3.45}, {{4.1, 0}, {4.1, 1.1}}, 48, Glass); for (int i = 0; i < 16; i++) { const double a = Pi / 8 * i; s.Box({4.12 * std::cos(a) - .06, 4.12 * std::sin(a) - .06, 3.45}, {4.12 * std::cos(a) + .06, 4.12 * std::sin(a) + .06, 4.55}, White, .01); } s.Lathe({0, 0, 4.5}, {{4.1, 0}, {4.3, .05}, {4.3, .25}, {0, .3}}, 48, White);
	Cab(s, 5.0, 3.9, 3.1, Tint);
	const Placed p(s, s.at.Moved({1.9, -1.2, 8.7})); s.Blob({0, 0, .7}, {.7, .7, .7}, 24, White);
}

/* ---------------------------------------------------------------- Halls of later times */

/** Roof of a Commuter field: a sheet of concrete in folds, 3 m each. */
constexpr double FOLD_LOW = 4.15, FOLD_HIGH = 5.25;
double Fold(double y) { const double t = std::abs(std::fmod(y + 60, 3.0) - 1.5) / 1.5; return FOLD_LOW + (FOLD_HIGH - FOLD_LOW) * (1 - t); }
void FoldBay(Shape &s)
{
	Sides(s, [&](bool air) {
		s.Box({-.25, -6, 0}, {.05, 6, .5}, Brick, .01); s.Box({-.05, -6, .5}, {.03, 6, 3.5}, Glass, .003); s.Box({-.3, -6, 3.5}, {.10, 6, 4.0}, White, .01);
		for (int i = 0; i < 8; i++) s.Box({-.08, -5.25 + i * 1.5 - .045, .5}, {.10, -5.25 + i * 1.5 + .045, 3.5}, i % 4 == 2 ? Flat : White, .012);
		s.Box({-.06, -6, 2.62}, {.08, 6, 2.72}, White, .01); if (air) Doors(s, {.05, 0, .06}, 1.7, 2.5, White);
		/* Above the wall the glass follows the folds. */
		for (int i = 0; i < 8; i++) { const double a = -6 + i * 1.5, b = a + 1.5; const V3 g[] = {{.0, a, 3.98}, {.0, b, 3.98}, {.0, b, Fold(b) - .08}, {.0, a, Fold(a) - .08}}; s.Quad(g[0], g[1], g[2], g[3], Glass); }
		for (double y : {-4.5, -1.5, 1.5, 4.5}) { s.Beam({1.9, y - 1.5, 0}, {1.7, y, 4.2}, {1, 0, 0}, .20, .16, White, .03); s.Beam({1.9, y + 1.5, 0}, {1.7, y, 4.2}, {1, 0, 0}, .20, .16, White, .03); }
	});
	const double x0 = -22.8, x1 = 2.8;
	for (int i = 0; i < 8; i++) {
		const double a = -6 + i * 1.5, b = a + 1.5, za = Fold(a), zb = Fold(b); const V3 n = Norm({0, za - zb, b - a});
		s.Quad({x0, a, za}, {x1, a, za}, {x1, b, zb}, {x0, b, zb}, White); s.Quad({x0, b, zb - .16}, {x1, b, zb - .16}, {x1, a, za - .16}, {x0, a, za - .16}, Pine);
		for (double k : {1.0, -1.0}) { const double x = k > 0 ? x1 : x0; s.Beam({x, a, za - .08}, {x, b, zb - .08}, n, .24, .12, Flat, .01); }
	}
}
void FoldEnd(Shape &s)
{
	/* A wall of brick with small squares of coloured glass. */
	const Placed p(s, s.at.Moved({-10, 0, 0}).Turned(Pi / 2));
	s.Box({-.05, -10, 0}, {.32, 10, 4.3}, Brick, .02); s.Box({-.1, -12.8, 4.1}, {.55, 12.8, 4.42}, White, .04); s.Box({.5, -12.8, 4.05}, {.6, 12.8, 4.47}, Flat, .01);
	Random r(7719); const uint32_t glow[] = {0xF2C24E, 0x6FB3C8, 0xE0795A, 0x9CC08A};
	for (int i = 0; i < 9; i++) for (int j = 0; j < 3; j++) if (r.Chance(.72)) { const V3 m{.33, -6.4 + i * 1.6 + r.Around(.25), 1.1 + j * .95 + r.Around(.12)}; const double h = r.In(.22, .36); s.Box({.25, m.y - h - .06, m.z - h - .06}, {.36, m.y + h + .06, m.z + h + .06}, White, .01); s.Box({.3, m.y - h, m.z - h}, {.375, m.y + h, m.z + h}, Made(Surface::Glass, glow[r.Below(4)], .15), .005); }
}
void TowerRoof(Shape &s)
{
	/* It begins inside the hall, and its room is 9 to 12 m high. */
	s.Box({-1.5, -1.5, 0}, {1.5, 1.5, 8.2}, Brick, .04);
	for (double k : {1.0, -1.0}) { s.Box({k * 1.52 - .04, -.34, 5.4}, {k * 1.52 + .04, .34, 7.7}, Glass, .006); for (int i = 0; i < 4; i++) s.Box({k * 1.52 - .07, -.40, 5.4 + i * .76 - .03}, {k * 1.52 + .07, .40, 5.4 + i * .76 + .03}, White, .01); s.Box({-.9, k * 1.52 - .05, 6.5}, {.9, k * 1.52 + .05, 6.9}, Tint, .02); }
	s.Lathe({0, 0, 8.1}, {{1.7, 0}, {2.5, .55}, {2.5, .7}, {0, .72}}, 32, White);
	Cab(s, 9.0, 2.2, 2.2, Tint);
}

/** Roof of a Hub: one long wave over the hall, which ripples a little along its edges. */
double Wave(double x, double y) { const double e = std::max(0.0, std::abs(x + 9.5) - 10) / 7; return 12.6 + 4.1 * std::sin((x + 10) * 2 * Pi / 34) + .09 * (x + 10) + .55 * e * std::cos(2 * Pi * y / 12); }
void WaveBay(Shape &s)
{
	for (bool air : {true, false}) {
		const double foot = air ? 0 : -TERMINAL_DEEP, k = air ? 1 : -1;
		const Placed p(s, air ? s.at : s.at.Moved({foot, 0, 0}).Turned(Pi));
		const double top = Wave(foot, 0) - .25;
		s.Box({-.4, -6, 0}, {.10, 6, .6}, Limestone, .02); s.Box({-.05, -6, .6}, {.0, 6, top}, Glass, .003);
		for (int i = 0; i < 4; i++) s.Box({-.12, -4.5 + i * 3 - .05, .6}, {.16, -4.5 + i * 3 + .05, top}, White, .012);
		for (double z = 3.1; z < top - .5; z += 2.5) s.Box({-.08, -6, z - .035}, {.10, 6, z + .035}, White, .008);
		s.Box({-.2, -6, 4.3}, {.24, 6, 4.9}, Flat, .02); if (air) for (double y : {-3.0, 3.0}) Doors(s, {.05, y, .10}, 1.9, 2.6, White);
		/* A tree of steel holds the edge. */
		const double x = air ? 2.6 : 2.0; const V3 fork{x, 0, top * .52};
		s.Lathe({x, 0, 0}, {{.42, 0}, {.36, .3}, {.24, .4}, {.20, fork.z}}, 18, White);
		for (double q : {-3.9, 0.0, 3.9}) for (double far : {-1.6, 2.2}) { const double wx = foot + k * (x + far); s.Bar(fork, {x + far, q, Wave(wx, q * k) - .28}, .17, .09, 12, White); }
	}
	constexpr int N = 44, M = 10; const double x0 = -27, x1 = 7.5;
	auto at = [&](int i, int j, double down) { const double x = x0 + (x1 - x0) * i / N, y = -6 + 12.0 * j / M; return V3{x, y, Wave(x, y) - down}; };
	auto n = [&](int i, int j, double k) { const V3 v = at(i, j, 0); return Norm({-(Wave(v.x + .01, v.y) - Wave(v.x - .01, v.y)) / .02, -(Wave(v.x, v.y + .01) - Wave(v.x, v.y - .01)) / .02, 1}) * k; };
	for (int i = 0; i < N; i++) for (int j = 0; j < M; j++) {
		/* A lens of glass in the crest of each bay. */
		const double u = (i + .5 - 32) / 4.2, v = (j + .5 - M / 2.0) / 3.6; const bool glass = u * u + v * v < 1;
		Facing(s, at(i, j, 0), at(i + 1, j, 0), at(i + 1, j + 1, 0), at(i, j + 1, 0), n(i, j, 1), n(i + 1, j, 1), n(i + 1, j + 1, 1), n(i, j + 1, 1), glass ? Glass : White);
		Facing(s, at(i, j, .30), at(i + 1, j, .30), at(i + 1, j + 1, .30), at(i, j + 1, .30), n(i, j, -1), n(i + 1, j, -1), n(i + 1, j + 1, -1), n(i, j + 1, -1), (i + j) % 2 ? Pine : Pine.Times(.92));
		if (glass) { s.Beam(at(i, j, 0), at(i + 1, j, 0), {0, 1, 0}, .07, .09, White, 0); s.Beam(at(i, j, 0), at(i, j + 1, 0), {1, 0, 0}, .07, .09, White, 0); }
	}
	for (int i : {0, N}) for (int j = 0; j < M; j++) s.Beam(at(i, j, .15), at(i, j + 1, .15), {1, 0, 0}, .22, .42, Flat, .02);
}
void WaveEnd(Shape &s)
{
	const Placed p(s, s.at.Moved({-10, 0, 0}).Turned(Pi / 2)); // y = 10 is the side of the road.
	auto top = [](double y) { return Wave(-10 - y, 6) - .25; };
	s.Box({-.1, -10.1, 0}, {.42, 10.1, .6}, Limestone, .02);
	std::vector<V3> o{{0, -10, .6}, {0, 10, .6}}; for (int i = 0; i <= 20; i++) { const double y = 10 - i; o.push_back({0, y, top(y)}); }
	s.Plate(o, -.05, .10, Glass);
	for (int i = -4; i <= 4; i++) s.Box({.0, i * 2.4 - .06, .6}, {.32, i * 2.4 + .06, top(i * 2.4) - .02}, White, .02);
	for (double z : {3.1, 5.6}) s.Box({.0, -10, z - .04}, {.24, 10, z + .04}, White, .01);
	s.Box({-.05, -10.1, 4.3}, {.40, 10.1, 4.9}, Flat, .02);
	for (int i = 0; i < 46; i++) { const double a = -17.5 + 34.5 * i / 46, b = -17.5 + 34.5 * (i + 1) / 46; s.Beam({.9, a, top(a) + .10}, {.9, b, top(b) + .10}, {1, 0, 0}, 1.9, .34, White, .01); }
}

/* ---------------------------------------------------------------- Hangars. The door is at x = 0. */

void Hangar(Shape &s, int size)
{
	const HangarSize z = SizeOfHangar(size);
	const double W = z.wide / 2, D = z.deep, eave = z.door + .7, rise = z.high - eave;
	constexpr int N = 32;
	auto arch = [&](int i, double x, double in) { const double a = Pi * i / N; return V3{x, (W - in) * std::cos(a), eave + (rise - in) * std::sin(a)}; };
	auto out = [&](int i, double k) { const double a = Pi * i / N; return Norm({0, std::cos(a) / W, std::sin(a) / rise}) * k; };
	/* The roof with ridges across, and ribs inside. */
	const int parts = std::max(4, static_cast<int>(std::lround(D / 6)));
	for (int i = 0; i < N; i++) {
		Facing(s, arch(i, .5, 0), arch(i + 1, .5, 0), arch(i + 1, -D - .3, 0), arch(i, -D - .3, 0), out(i, 1), out(i + 1, 1), out(i + 1, 1), out(i, 1), i == N / 2 - 1 || i == N / 2 ? Tint : i == 8 || i == 23 ? Made(Surface::Glass, 0x9CC3CC, .15) : i == 9 || i == 22 || i == 7 || i == 24 ? White : Silver);
		Facing(s, arch(i, .5, .25), arch(i + 1, .5, .25), arch(i + 1, -D - .3, .25), arch(i, -D - .3, .25), out(i, -1), out(i + 1, -1), out(i + 1, -1), out(i, -1), Made(Surface::Metal, 0xDAD3BF, .6));
		for (double x : {.5, -D - .3}) { const V3 n{x > 0 ? 1.0 : -1.0, 0, 0}; Facing(s, arch(i, x, 0), arch(i + 1, x, 0), arch(i + 1, x, .25), arch(i, x, .25), n, n, n, n, Tint); }
	}
	for (int k = 0; k <= parts; k++) { const double x = -.1 - (D - .2) * k / parts; for (int i = 0; i < N; i++) s.Beam(arch(i, x, -.03), arch(i + 1, x, -.03), {1, 0, 0}, .30, .12, White, .02); if (k > 0 && k < parts) for (int i = 0; i < N; i += 2) s.Beam(arch(i, x, .55), arch(i + 2, x, .55), {1, 0, 0}, .20, .5, Tint, .02); }
	/* Side walls of ribbed metal on a foot of brick, with a row of windows. */
	for (double k : {1.0, -1.0}) {
		const Placed p(s, s.at.Moved({-D / 2, k * W, 0}).Turned(k * Pi / 2)); // x outwards, y along
		s.Box({-.35, -D / 2, 0}, {0, D / 2, eave}, Made(Surface::Metal, 0xE9DFC8, .6), .01); s.Box({-.2, -D / 2, 0}, {.08, D / 2, 1.3}, Brick, .02); s.Box({-.2, -D / 2, 1.3}, {.12, D / 2, 1.42}, Limestone, .02); s.Box({-.2, -D / 2, eave - .5}, {.14, D / 2, eave - .02}, Tint, .03);
		const int n = static_cast<int>(D / .55); for (int i = 0; i < n; i++) { const double y = -D / 2 + (i + .5) * D / n; s.Box({-.05, y - .09, 1.42}, {.05, y + .09, eave - .5}, Made(Surface::Metal, 0xE9DFC8, .6), .02); }
		for (int i = 0; i < parts; i++) { const double y = -D / 2 + (i + .5) * D / parts; Pane(s, {.03, y, eave * .52}, D / parts * .62, eave * .26, White, 3); }
	}
	/* Back wall. */
	{ std::vector<V3> o{{0, -W + .1, 0}, {0, W - .1, 0}}; for (int i = 0; i <= N; i++) { const V3 v = arch(i, 0, .2); o.push_back({0, v.y, v.z}); } s.Plate(o, -D, -D + .3, Made(Surface::Metal, 0xE9DFC8, .6)); const Placed p(s, s.at.Moved({-D, 0, 0}).Turned(Pi)); s.Box({-.1, -W, 0}, {.08, W, 1.3}, Brick, .02); for (int i = -2; i <= 2; i++) Pane(s, {.0, i * W * .36, eave * .5}, W * .24, eave * .32, White, 3); }
	/* A sun rises on the back wall, above the windows. */
	{
		const Placed p(s, s.at.Moved({-D, 0, 0}).Turned(Pi));
		const double base = eave * .87, q0 = rise * .34;
		const Paint gold = Made(Surface::Metal, 0xF0B34A, .5), pale = Made(Surface::Metal, 0xF8EBD0, .55);
		auto edge = [&](double a) { double q = 0; while (q < W + rise) { const double y = (q + .1) * std::cos(a), z = base + (q + .1) * std::sin(a); if (std::abs(y) > W - 1.0 || z > eave + (rise - .9) * std::sqrt(std::max(0.0, 1 - y * y / (W * W)))) break; q += .1; } return q; };
		for (int i = 0; i < 18; i++) {
			const double a = Pi * (i + .06) / 18, b = Pi * (i + .94) / 18, qa = edge(a), qb = edge(b);
			s.Quad({.03, q0 * 1.15 * std::cos(a), base + q0 * 1.15 * std::sin(a)}, {.03, qa * std::cos(a), base + qa * std::sin(a)}, {.03, qb * std::cos(b), base + qb * std::sin(b)}, {.03, q0 * 1.15 * std::cos(b), base + q0 * 1.15 * std::sin(b)}, i % 2 ? Tint : pale);
			s.Tri({.03, 0, base}, {.03, q0 * std::cos(a), base + q0 * std::sin(a)}, {.03, q0 * std::cos(Pi * (i + 1) / 18), base + q0 * std::sin(Pi * (i + 1) / 18)}, gold);
		}
		s.Box({-.02, -W + .5, base - .16}, {.10, W - .5, base}, White, .02);
	}
	/* Front: posts beside the door, and the shield above it with the sign of the company. */
	for (double k : {1.0, -1.0}) { s.Box({-.35, k > 0 ? W - 1.55 : -W, 0}, {.12, k > 0 ? W : -W + 1.55, z.door + .1}, White, .03); s.Box({-.05, k > 0 ? W - 1.6 : -W - .02, 0}, {.17, k > 0 ? W + .02 : -W + 1.6, 1.3}, Brick, .02); }
	{ std::vector<V3> o{{0, -W + .05, z.door}, {0, W - .05, z.door}}; for (int i = 0; i <= N; i++) { const V3 v = arch(i, 0, .15); o.push_back({0, v.y, v.z}); } s.Plate(o, -.25, .12, White); }
	s.Box({-.3, -W, z.door - .02}, {.34, W, z.door + .55}, Tint, .04);
	{ const double q = std::min(rise * .38, 2.2), h = z.door + .7 + rise * .42; const Placed c(s, FaceForward(s.at.Moved({.12, 0, h}))); s.Lathe({0, 0, 0}, {{q, 0}, {q, .12}, {q * .9, .16}, {q * .88, .10}, {0, .10}}, 40, Tint); s.Lathe({0, 0, .095}, {{q * .86, 0}, {q * .86, .03}, {0, .03}}, 40, White); for (double k : {1.0, -1.0}) { const V3 a{-q * .5, 0, .135}, b{q * .55, k * q * .15, .135}, d{q * .1, k * q * .68, .135}, e{q * .05, 0, .135}; if (k > 0) s.Tri(a, e, d, Tint); else s.Tri(a, d, e, Tint); (void)b; } }
	for (double k : {-1.0, 1.0}) for (int i = 0; i < 5; i++) s.Box({.10, k * (W * .30 + i * W * .075) - W * .024, z.door + 1.0}, {.17, k * (W * .30 + i * W * .075) + W * .024, z.door + 1.0 + rise * (i % 2 ? .16 : .22)}, Tint, .02);
	for (double k : {-1.0, 0.0, 1.0}) { const V3 v[] = {{.1, k * W * .64, z.door + .8}, {.9, k * W * .64, z.door + 1.15}, {1.2, k * W * .64, z.door + 1.0}}; s.Tube(v, .05, .05, 10, Black); s.Lathe({1.2, k * W * .64, z.door + .72}, {{.36, 0}, {.30, .08}, {.08, .28}, {0, .3}}, 20, Tint); s.Blob({1.2, k * W * .64, z.door + .74}, {.14, .14, .1}, 14, colour::Light); }
	/* Inside: a clean floor, lamps, a work bench and steps. */
	s.Quad({-D + .3, -W + .4, .11}, {-.05, -W + .4, .11}, {-.05, W - .4, .11}, {-D + .3, W - .4, .11}, Made(Surface::Stone, 0xA9B3AE, .5));
	for (double u : {.25, .5, .75}) for (double y : {-.5, 0.0, .5}) { const V3 v{-D * u, y * W, eave + rise * std::sqrt(1 - y * y) - 1.0}; s.Lathe(v, {{.7, 0}, {.6, .15}, {.12, .4}, {0, .42}}, 20, White); s.Lathe(v + V3{0, 0, .02}, {{0, 0}, {.55, 0.0}, {.55, .02}}, 20, colour::Light); }
	for (double k : {1.0, -1.0}) { s.Box({-D * .7, k * (W - 1.2) - .5, .1}, {-D * .7 + 4, k * (W - 1.2) + .5, 1.0}, Pine, .03); for (int i = 0; i < 4; i++) s.Box({-D * .7 + .3 + i * .9, k * (W - 1.2) - .3, 1.0}, {-D * .7 + .8 + i * .9, k * (W - 1.2) + .2, 1.25 + .1 * i}, i % 2 ? Red : Grey, .03); }
}
void HangarDoor(Shape &s)
{
	/* 6 x 10 m, stretched to fit. */
	s.Box({-.10, -3, .08}, {.10, 3, 10}, Tint, .02); for (int i = 0; i < 10; i++) s.Box({-.05, -2.7 + i * .6 - .06, .3}, {.14, -2.7 + i * .6 + .06, 6.6}, Tint, .02);
	for (double z : {.1, 3.3, 6.6, 9.75}) s.Box({-.05, -2.98, z}, {.16, 2.98, z + .24}, White, .02);
	for (double y : {-2.98, 2.74}) s.Box({-.05, y, .12}, {.165, y + .24, 9.98}, White, .02);
	for (double y : {-1.8, 0.0, 1.8}) { s.Box({.06, y - .78, 7.1}, {.13, y + .78, 9.4}, White, .02); s.Box({.08, y - .68, 7.2}, {.15, y + .68, 9.3}, Glass, .01); s.Box({.1, y - .03, 7.2}, {.165, y + .03, 9.3}, White, .008); s.Box({.1, y - .68, 8.22}, {.163, y + .68, 8.28}, White, .008); }
}

/** Along the side wall of a hangar, 14 m along x and at most 2.4 m deep: an engine on its stand, a wing on trestles, a cupboard and steps. y = 0 is the wall, and what stands there comes towards +y. */
void HangarWork(Shape &s)
{
	/* A round engine with nine cylinders, taken out of its aircraft. */
	{
		const Placed p(s, s.at.Moved({-4.8, 1.35, 1.25}));
		for (double k : {-1.0, 1.0}) { s.Beam({k * .5, -.55, -1.15}, {k * .2, -.2, -.2}, {0, 1, 0}, .08, .08, Yellow, .01); s.Beam({k * .5, .55, -1.15}, {k * .2, .2, -.2}, {0, 1, 0}, .08, .08, Yellow, .01); s.Box({k * .5 - .05, -.65, -1.25}, {k * .5 + .05, .65, -1.13}, Yellow, .01); }
		const Placed c(s, AlongY(s.at)); s.Lathe({0, 0, 0}, {{0, -.32}, {.24, -.32}, {.27, -.2}, {.27, .2}, {.16, .34}, {.06, .36}, {.06, .55}, {0, .56}}, 20, Grey);
		for (int i = 0; i < 9; i++) { const double a = 2 * Pi * i / 9; const V3 d{std::cos(a), std::sin(a), 0}; s.Bar(d * .24, d * .62, .10, .09, 10, Silver); for (int q = 0; q < 4; q++) s.Bar(d * (.32 + q * .075), d * (.345 + q * .075), .125, .125, 10, Black); }
	}
	/* A wing without its cloth: one sees its ribs. */
	for (double x : {-2.4, 1.2}) { for (double y : {.5, 1.9}) { s.Beam({x - .25, y, 0}, {x, y, .82}, {0, 1, 0}, .06, .06, Pine, .008); s.Beam({x + .25, y, 0}, {x, y, .82}, {0, 1, 0}, .06, .06, Pine, .008); } s.Box({x - .06, .3, .80}, {x + .06, 2.1, .90}, Pine, .012); }
	for (double y : {.62, 1.55}) s.Beam({-3.6, y, .98}, {2.4, y, .98}, {0, 1, 0}, .05, .14, Pine.Times(1.08), .006);
	for (int i = 0; i < 13; i++) { const double x = -3.5 + i * .48; const V3 o[] = {{0, .35, .97}, {0, .7, .90}, {0, 1.6, .91}, {0, 2.2, .96}, {0, 1.6, 1.04}, {0, .75, 1.10}}; const Placed p(s, s.at.Moved({x, 0, 0})); s.Plate(o, -.012, .012, Pine.Times(1.15)); }
	s.Box({.6, .36, .895}, {2.42, 2.18, 1.105}, Tint, .04);
	/* Tools on a board above a red cupboard with drawers. */
	s.Box({3.0, 0, 1.25}, {5.4, .06, 2.45}, Pine, .01); for (int i = 0; i < 9; i++) s.Box({3.2 + i * .24, .05, 1.55 + (i % 3) * .1}, {3.26 + i * .24, .085, 2.25 - (i % 2) * .15}, i % 4 == 1 ? Red : Grey, .006);
	s.Box({3.1, .08, .12}, {5.3, .72, 1.08}, Red, .03); for (int k = 0; k < 3; k++) for (int i = 0; i < 4; i++) { s.Box({3.16 + k * .72, .71, .20 + i * .21}, {3.82 + k * .72, .745, .37 + i * .21}, Red.Times(1.12), .008); s.Box({3.38 + k * .72, .74, .28 + i * .21}, {3.60 + k * .72, .765, .30 + i * .21}, Silver, .003); }
	s.Box({3.05, .05, 1.08}, {5.35, .78, 1.14}, Grey, .012); s.Lathe({3.5, .4, 1.14}, {{.11, 0}, {.11, .24}, {.03, .30}, {.03, .34}, {0, .34}}, 14, Orange); s.Box({4.3, .25, 1.14}, {4.7, .55, 1.34}, Grey, .03);
	/* Steps on wheels, and two barrels of oil. */
	for (int i = 0; i < 6; i++) s.Box({6.0, 1.9 - i * .28, .28 + i * .28}, {6.8, 2.2 - i * .28, .33 + i * .28}, Silver, .008);
	for (double x : {6.0, 6.8}) { s.Beam({x, 2.15, .14}, {x, .45, 1.84}, {1, 0, 0}, .05, .14, Yellow, .01); s.Beam({x, .45, 1.8}, {x, .45, .1}, {1, 0, 0}, .05, .07, Yellow, .01); s.Beam({x, 2.1, 1.1}, {x, .5, 2.75}, {1, 0, 0}, .04, .04, Yellow, .008); s.Bar({x, .5, 1.8}, {x, .5, 2.75}, .02, .02, 6, Yellow); }
	for (double x : {-6.5, -5.9}) { s.Lathe({x, .45, 0}, {{.29, 0}, {.29, .30}, {.305, .31}, {.29, .32}, {.29, .60}, {.305, .61}, {.29, .62}, {.29, .92}, {.27, .90}, {0, .90}}, 18, x < -6.2 ? Tint : Red); }
}

/** At the wall of a terminal, 2 m along y and at most .8 deep: blocks for wheels, cones, a bin, a box with a hose and a broom. */
void WallGear(Shape &s)
{
	s.Box({.0, -.95, .7}, {.26, -.30, 1.45}, Red, .03); { const Placed c(s, FaceForward(s.at.Moved({.26, -.625, 1.08}))); s.Lathe({0, 0, 0}, {{.24, 0}, {.24, .03}, {.18, .04}, {.17, .015}, {0, .015}}, 20, White); }
	s.Bar({.13, -.625, 0}, {.13, -.625, .71}, .04, .04, 8, Black);
	for (int i = 0; i < 4; i++) { s.Lathe({.42, 0, i * .10}, {{.15, .03}, {.035, .60}, {0, .62}}, 16, Orange); s.Lathe({.42, 0, i * .10 + .24}, {{.110, 0}, {.113, .005}, {.092, .10}, {.088, .105}}, 16, White); } s.Box({.22, -.2, 0}, {.62, .2, .035}, Black, .01);
	for (int i = 0; i < 3; i++) for (int k = 0; k < 2 - i / 2; k++) s.Box({.12 + k * .26, .34 + (i % 2) * .05, i * .16}, {.34 + k * .26, .74 + (i % 2) * .05, .15 + i * .16}, i % 2 ? Orange : Yellow, .03);
	s.Lathe({.40, .98, 0}, {{.20, 0}, {.22, .75}, {.24, .77}, {.22, .86}, {.08, .94}, {0, .95}}, 18, Tint);
	s.Bar({.30, -1.05, .05}, {.06, -1.0, 1.5}, .016, .016, 7, Pine); s.Box({.20, -1.28, 0}, {.40, -.98, .12}, Pine.Times(1.1), .02);
}

/** On the ridge of a small terminal: a turret with a clock on four sides, and a cock for the wind. */
void TerminalClock(Shape &s)
{
	s.Box({-1.5, -1.5, -1.7}, {1.5, 1.5, .55}, Wall, .02); s.Box({-1.62, -1.62, .55}, {1.62, 1.62, .75}, White, .03);
	s.Box({-1.25, -1.25, .75}, {1.25, 1.25, 2.95}, Wall, .02); s.Box({-1.55, -1.55, 2.95}, {1.55, 1.55, 3.15}, White, .03);
	for (int i = 0; i < 4; i++) {
		const Placed p(s, s.at.Turned(i * Pi / 2));
		for (double k : {-1.0, 1.0}) s.Box({1.20, k * 1.14 - .14, .75}, {1.32, k * 1.14 + .14, 2.95}, Flat, .015);
		{ const Placed c(s, FaceForward(s.at.Moved({1.25, 0, 1.86}))); s.Lathe({0, 0, 0}, {{.86, 0}, {.86, .10}, {.75, .13}, {.74, .06}, {0, .06}}, 36, Flat); s.Lathe({0, 0, .058}, {{.735, 0}, {.735, .02}, {0, .02}}, 36, White); }
		for (int h = 0; h < 12; h++) { const double a = Pi / 6 * h; s.Beam({1.335, .56 * std::sin(a), 1.86 + .56 * std::cos(a)}, {1.335, .67 * std::sin(a), 1.86 + .67 * std::cos(a)}, {1, 0, 0}, .02, h % 3 ? .035 : .07, Black, .003); }
		s.Beam({1.350, 0, 1.86}, {1.350, -.36, 2.06}, {1, 0, 0}, .02, .075, Black, .004); s.Beam({1.365, 0, 1.80}, {1.365, .16, 2.40}, {1, 0, 0}, .016, .055, Black, .004);
		const V3 a{1.62, -1.62, 3.15}, b{1.62, 1.62, 3.15}, top{0, 0, 5.0}, mid0{.8, -.8, 3.75}, mid1{.8, .8, 3.75}; // A roof that bends outwards.
		s.Quad(a, b, mid1, mid0, Clay); s.Tri(mid0, mid1, top, Clay);
	}
	s.Bar({0, 0, 4.9}, {0, 0, 6.1}, .05, .03, 8, Iron); s.Blob({0, 0, 5.15}, {.13, .13, .13}, 12, Orange); s.Beam({-.55, 0, 5.75}, {.55, 0, 5.75}, {0, 1, 0}, .03, .05, Iron, .005);
	{ const V3 tail[] = {{-.62, 0, 5.62}, {-.30, 0, 5.72}, {-.30, 0, 5.80}, {-.62, 0, 5.92}}; for (double k : {-1.0, 1.0}) { if (k < 0) s.Quad(tail[0] + V3{0, -.012, 0}, tail[1] + V3{0, -.012, 0}, tail[2] + V3{0, -.012, 0}, tail[3] + V3{0, -.012, 0}, Orange); else s.Quad(tail[3] + V3{0, .012, 0}, tail[2] + V3{0, .012, 0}, tail[1] + V3{0, .012, 0}, tail[0] + V3{0, .012, 0}, Orange); } }
}

/* ---------------------------------------------------------------- Lamps and signs */

void StripLamp(Shape &s, uint32_t rgb, double size) { s.Lathe({0, 0, 0}, {{.20 * size, 0}, {.19 * size, .05}, {.06, .07}, {.05, .26}, {.11 * size, .28}, {.11 * size, .32}}, 16, Yellow); s.Blob({0, 0, .40}, {.11 * size, .11 * size, .12 * size}, 14, Made(Surface::Lamp, rgb, .3)); }
void StripLampEnd(Shape &s)
{
	StripLamp(s, 0x57D98A, 1.4); s.Blob({.10, 0, .40}, {.07, .12, .12}, 12, Made(Surface::Lamp, 0xE8402E, .3)); // Red for those who come from the other side.
}
void StripBoard(Shape &s) { s.Beam({-1.1, 0, .22}, {1.1, 0, .22}, {0, 1, 0}, .5, .05, White, .01); for (double x : {-.8, 0.0, .8}) { s.Beam({x - .16, 0, .249}, {x + .16, 0, .249}, {0, 1, 0}, .5, .01, Orange, .003); s.Box({x - .03, -.2, 0}, {x + .03, .2, .2}, Black, .01); } }
void Approach(Shape &s)
{
	s.Bar({0, -4.2, 1.1}, {0, 4.2, 1.1}, .05, .05, 10, Yellow); for (double y : {-3.0, 0.0, 3.0}) { s.Bar({0, y, 0}, {0, y, 1.1}, .05, .05, 10, Yellow); s.Lathe({0, y, 0}, {{.25, 0}, {.22, .1}, {.05, .13}}, 14, Floor); }
	for (int i = -4; i <= 4; i++) { const Placed p(s, FaceForward(s.at.Moved({0, i * 1.0, 1.22}))); s.Lathe({0, 0, -.12}, {{0, 0}, {.10, .0}, {.13, .04}, {.10, .2}, {0, .2}}, 14, Black); s.Lathe({0, 0, -.135}, {{0, 0}, {.095, 0}, {.095, .03}}, 14, colour::Light); }
}
void Glide(Shape &s) { s.Box({-.35, -.5, .22}, {.35, .5, .62}, Orange, .04); for (double y : {-.3, .3}) s.Bar({0, y, 0}, {0, y, .23}, .04, .04, 8, Black); for (double y : {-.24, .24}) { s.Box({-.37, y - .16, .32}, {-.33, y + .16, .54}, Black, .01); s.Box({-.38, y - .12, .35}, {-.36, y + .12, .51}, Made(Surface::Lamp, y < 0 ? 0xE8402E : 0xFFF4DC, .3), .006); } }
void Aerial(Shape &s)
{
	/* A row of aerials that leads aircraft down, 20 m wide. */
	s.Bar({0, -10, 2.0}, {0, 10, 2.0}, .06, .06, 10, Orange); s.Bar({0, -10, 2.8}, {0, 10, 2.8}, .05, .05, 10, Orange);
	for (int i = -5; i <= 5; i++) { const double y = i * 2.0; s.Bar({0, y, 0}, {0, y, 3.3}, .05, .04, 10, i % 2 ? White : Orange); for (double z : {2.0, 2.8}) { s.Bar({.0, y, z}, {.9, y, z}, .025, .02, 8, White); for (double x : {.35, .65, .9}) s.Bar({x, y - .45 + x * .2, z}, {x, y + .45 - x * .2, z}, .015, .015, 6, White); } }
	s.Box({-1.8, -1.2, 0}, {-.6, 1.2, 1.5}, White, .04); s.Box({-1.85, -1.25, 1.48}, {-.55, 1.25, 1.6}, Orange, .02);
}
void TaxiSign(Shape &s)
{
	/* Looks along x, to those who come to the runway. */
	s.Box({-.14, -1.1, .35}, {.14, 1.1, 1.15}, Black, .03); s.Box({.13, -1.02, .42}, {.155, 1.02, 1.08}, Made(Surface::Lamp, 0xD8452F, .5), .006); for (double y : {-.8, .8}) s.Bar({0, y, 0}, {0, y, .36}, .04, .04, 8, Black);
	for (double y : {-.55, -.2, .35, .65}) s.Box({.15, y - .08, .55}, {.168, y + .08, .95}, White, .004);
	s.Box({.15, .05, .72}, {.168, .18, .78}, White, .004);
}
void RampMast(Shape &s)
{
	/* 14 m, with lamps that look along x. */
	s.Box({-.5, -.5, 0}, {.5, .5, .5}, Floor, .04); s.Bar({0, 0, .4}, {0, 0, 14}, .20, .11, 16, White); s.Box({-.2, -1.6, 13.5}, {.0, 1.6, 13.65}, White, .02); s.Box({-.2, -1.6, 14.0}, {.0, 1.6, 14.15}, White, .02);
	for (double y : {-1.25, -.45, .45, 1.25}) for (double z : {13.45, 14.1}) { const Placed p(s, s.at.Moved({.1, y, z}).Tipped(.75)); s.Box({-.05, -.30, -.18}, {.28, .30, .18}, Black, .03); s.Box({.27, -.25, -.14}, {.295, .25, .14}, colour::Light, .008); }
	for (int i = 0; i < 38; i++) s.Bar({-.18, -.13, .8 + i * .33}, {-.18, .13, .8 + i * .33}, .014, .014, 5, White);
	for (int k = 0; k < 2; k++) s.Box({-.24, -.24, 1.0 + k * .5}, {.24, .24, 1.25 + k * .5}, k ? Black : Yellow, .02);
}
void RadarMast(Shape &s)
{
	s.Box({-3, -2, 0}, {-.4 + 3.2, 2, 3.0}, Wall, .05); s.Box({-3.2, -2.2, 3.0}, {3.0, 2.2, 3.2}, Tint, .04); { const Placed p(s, s.at.Moved({2.8, 0, 0})); Doors(s, {0, -.9, .05}, 1.0, 2.2, Tint); Pane(s, {0, 1.0, 1.1}, 1.0, 1.1, Tint, 1); }
	for (double k : {1.0, -1.0}) { const Placed p(s, s.at.Moved({0, k * 2, 0}).Turned(k * Pi / 2)); for (double y : {-1.6, 1.4}) Pane(s, {0, y, 1.1}, 1.0, 1.1, Tint, 1); }
	Lattice(s, {0, 0, 3.1}, {0, 0, 9.2}, {0, 1, 0}, 2.8, 1.7, .16, Tint); s.Box({-1.4, -1.4, 9.1}, {1.4, 1.4, 9.3}, Grey, .03); std::vector<V3> v{{1.3, -1.3, 9.3}, {1.3, 1.3, 9.3}, {-1.3, 1.3, 9.3}, {-1.3, -1.3, 9.3}, {1.3, -1.3, 9.3}}; Railing(s, v, .9, White, 2, false); s.Lathe({0, 0, 9.3}, {{.5, 0}, {.45, .8}, {.3, 1.0}, {0, 1.0}}, 20, White);
}
void RadarDish(Shape &s)
{
	/* It turns around x of its frame, which points up. Here z is up again. */
	const Placed p(s, s.at.Tipped(Pi / 2));
	s.Lathe({0, 0, 0}, {{.35, 0}, {.35, .3}, {0, .35}}, 20, Tint); constexpr int N = 20;
	auto at = [&](double u, double z) { return V3{-.9 + .16 * u * u + .25 * (z - 1.6) * (z - 1.6), u, z}; };
	for (int i = 0; i <= N; i++) { const double u = -3.2 + 6.4 * i / N; s.Bar(at(u, .75), at(u, 2.45), .03, .03, 6, White); }
	for (int j = 0; j <= 8; j++) for (int i = 0; i < 10; i++) s.Bar(at(-3.2 + .64 * i, .75 + j * .2125), at(-2.56 + .64 * i, .75 + j * .2125), j % 8 ? .02 : .05, j % 8 ? .02 : .05, 6, j % 8 ? White : Tint);
	for (double y : {-1.4, 1.4}) s.Beam({0, 0, .2}, at(y, 1.2), {0, 0, 1}, .10, .10, Tint, .01);
	s.Bar({0, 0, .25}, {1.3, 0, 1.4}, .05, .04, 8, Tint); s.Box({1.1, -.35, 1.3}, {1.4, .35, 1.6}, Black, .03);
}

/* ---------------------------------------------------------------- Small houses, and the round field */

void Hut(Shape &s, bool large)
{
	/* `large`: 12 m along y and 8 m deep. Otherwise 7 x 4.6 m. Its front looks along x. */
	Random r(large ? 9961 : 9962);
	const double hx = large ? 3.0 : 2.1, hy = large ? 5.6 : 3.3, eave = 2.7, ridge = large ? 5.2 : 4.3, front = large ? 4.0 : 2.3;
	const Paint boards = large ? Made(Surface::Wood, 0xD9C9A6, .85) : White;
	s.Box({-hx - .1, -hy - .1, 0}, {hx + .1, hy + .1, .3}, Brick, .02);
	auto clad = [&](double x, double y0, double y1) { for (int i = 0; i < 11; i++) s.Beam({x, y0, .3 + (i + .5) * .22}, {x, y1, .3 + (i + .5) * .22}, Norm({1, 0, .1}), .05, .23, Vary(boards, r, .05), .008); };
	for (int side = 0; side < 4; side++) {
		const Placed p(s, s.at.Turned(side * Pi / 2));
		const double x = side % 2 ? hy : hx, y = side % 2 ? hx : hy;
		clad(x, -y, y); s.Box({x - .1, y - .1, .3}, {x + .06, y + .06, eave}, Tint, .02);
		if (side % 2) { const V3 o[] = {{0, -y, eave - .02}, {0, y, eave - .02}, {0, 0, ridge - .1}}; s.Plate(o, x - .1, x + .02, boards); Pane(s, {x + .03, 0, 1.1}, 1.3, 1.15, Tint, 1); const Placed c(s, FaceForward(s.at.Moved({x + .02, 0, eave + (ridge - eave) * .36}))); s.Lathe({0, 0, 0}, {{.42, 0}, {.42, .07}, {.33, .09}, {.32, .04}, {0, .04}}, 24, White); s.Lathe({0, 0, .035}, {{.315, 0}, {.315, .015}, {0, .015}}, 24, Glass); }
		else for (double u = -y + 1.4; u < y - 1; u += (2 * y - 2.8) / (large ? 4 : 2)) { if (side == 0 && std::abs(u) < .6) Doors(s, {x + .03, u, .32}, 1.3, 2.1, Tint); else Pane(s, {x + .03, u, 1.1}, 1.2, 1.15, Tint, 1); }
	}
	/* The roof goes on over a porch at the front. */
	const double slope = (ridge - eave) / hx, xf = front + .15, zf = std::max(2.35, ridge - slope * xf);
	const double edge = hx + .45, ze = ridge - slope * edge;
	TilePlane(s, {edge, -hy - .4, ze + .08}, {edge, hy + .4, ze + .08}, {0, hy + .4, ridge + .08}, {0, -hy - .4, ridge + .08}, Cover::Pantile, r); TilePlane(s, {-edge, hy + .4, ze + .08}, {-edge, -hy - .4, ze + .08}, {0, -hy - .4, ridge + .08}, {0, hy + .4, ridge + .08}, Cover::Pantile, r);
	for (double k : {1.0, -1.0}) { s.Beam({k * edge, 0, ze}, {0, 0, ridge}, {0, 1, 0}, 2 * hy + .8, .06, Pine, .01); for (double q : {1.0, -1.0}) s.Beam({k * edge, q * (hy + .40), ze + .02}, {0, q * (hy + .40), ridge + .02}, {0, 1, 0}, .08, .24, Tint, .012); }
	RidgeTiles(s, {0, -hy - .4, ridge + .12}, {0, hy + .4, ridge + .12}, Cover::Pantile, r);
	if (large) {
		s.Beam({hx, 0, 2.62}, {xf, 0, 2.42}, {0, 1, 0}, 2 * hy, .08, Tint, .02); (void)zf; s.Box({hx, -hy, 0}, {xf - .1, hy, .22}, Pine, .02);
		for (int i = 0; i < 5; i++) { const double y = -hy + .15 + i * (2 * hy - .3) / 4; s.Box({xf - .3, y - .06, .2}, {xf - .18, y + .06, 2.42}, White, .02); }
		for (double y : {-3.4, 3.4}) { s.Box({hx + .15, y - .8, .55}, {hx + .55, y + .8, .62}, Pine, .015); for (double q : {-.6, .6}) s.Box({hx + .2, y + q - .04, .2}, {hx + .5, y + q + .04, .56}, Black, .01); }
		s.Box({-1.9, 3.1, ridge - 1.6}, {-1.2, 3.8, ridge + .8}, Brick, .02); s.Box({-1.97, 3.03, ridge + .75}, {-1.13, 3.87, ridge + .88}, Limestone, .02);
	}
	/* A pole with a flag. */
	s.Bar({front - .2, hy + .6, 0}, {front - .2, hy + .6, 5.6}, .05, .035, 12, White); s.Blob({front - .2, hy + .6, 5.65}, {.07, .07, .07}, 10, colour::Brass);
	{ constexpr int N = 10; auto at = [&](int i, double z) { const double u = i / double(N); return V3{front - .2 - .04 - u * 1.5, hy + .6 + .10 * std::sin(u * 7), z - .12 * u}; }; for (int i = 0; i < N; i++) for (double k : {1.0, -1.0}) { const V3 a = at(i, 4.6), b = at(i + 1, 4.6), n = Norm(Cross(b - a, V3{0, 0, 1})) * k; const V3 off = n * .008; Facing(s, a + off, b + off, at(i + 1, 5.5) + off, at(i, 5.5) + off, n, n, n, n, Made(Surface::Cloth, 0xFFFFFF, .8, true)); } }
}
void PadGround(Shape &s)
{
	/* 30 x 30 m: slabs, a green circle of 24 m, and lamps. */
	constexpr int N = 72;
	Random r(9970);
	const Paint green = Made(Surface::Plain, 0x3E7A5C, .85), white = Made(Surface::Plain, 0xF6F1E4, .7), yellow = Made(Surface::Plain, 0xF2C230, .6);
	for (int i = 0; i < 6; i++) for (int j = 0; j < 6; j++) s.Box({-15 + i * 5 + .02, -15 + j * 5 + .02, -.1}, {-10 + i * 5 - .02, -10 + j * 5 - .02, .06}, Vary(Floor, r, .05), .02);
	/* Warm slabs in the corners, and a dashed edge in red and white. */
	for (double kx : {1.0, -1.0}) for (double ky : {1.0, -1.0}) for (int i = 0; i < 4; i++) for (int j = 0; j + i < 4; j++) { const double x = kx * (14.0 - i * 1.5), y = ky * (14.0 - j * 1.5); s.Box({x - .72, y - .72, .05}, {x + .72, y + .72, .075}, Vary(Made(Surface::Stone, (i + j) % 2 ? 0xE9DCC3 : 0xC98F62, .9), r, .06), .006); }
	for (int side = 0; side < 4; side++) { const Placed p(s, s.at.Turned(side * Pi / 2)); for (int i = 0; i < 12; i++) s.Box({14.80, -14.75 + i * 2.458, .05}, {14.97, -14.75 + (i + 1) * 2.458 - .03, .09}, i % 2 ? white : Made(Surface::Plain, 0xD0402F, .6), .006); }
	auto at = [](double q, int i, double z) { const double a = 2 * Pi * i / N; return V3{q * std::cos(a), q * std::sin(a), z}; };
	const struct { double r0, r1; const Paint *p; } rings[] = {{0, 5.4, &green}, {5.4, 6.0, &yellow}, {6.0, 11.2, &green}, {11.2, 12.0, &white}};
	for (const auto &q : rings) for (int i = 0; i < N; i++) { if (q.r0 == 0) s.Tri({0, 0, .08}, at(q.r1, i, .08), at(q.r1, i + 1, .08), *q.p); else s.Quad(at(q.r0, i, .08), at(q.r1, i, .08), at(q.r1, i + 1, .08), at(q.r0, i + 1, .08), *q.p); }
	for (double y : {-1.5, 1.5}) s.Quad({-2.3, y - .32, .095}, {2.3, y - .32, .095}, {2.3, y + .32, .095}, {-2.3, y + .32, .095}, white);
	s.Quad(
	{-.32, -1.18, .095}, {.32, -1.18, .095}, {.32, 1.18, .095}, {-.32, 1.18, .095}, white);
	for (int i = 0; i < 12; i++) { const V3 p = at(12.35, i * 6 + 3, .05); s.Lathe(p, {{.16, 0}, {.15, .05}, {.09, .08}}, 12, Black); s.Blob(p + V3{0, 0, .10}, {.09, .09, .08}, 10, Made(Surface::Lamp, 0x57D98A, .3)); }
}
void Extinguisher(Shape &s)
{
	/* On two wheels, against fire. */
	s.Bar({0, 0, .35}, {0, 0, 1.15}, .24, .24, 20, Red); s.Blob({0, 0, 1.15}, {.24, .24, .16}, 20, Red); s.Blob({0, 0, .35}, {.24, .24, .12}, 20, Red); s.Bar({0, 0, 1.28}, {0, 0, 1.42}, .05, .04, 10, Black);
	for (double k : {1.0, -1.0}) { Tyre(s, {-.12, k * .34, .24}, .24, .09); s.Bar({-.24, k * .2, .4}, {-.42, k * .2, 1.25}, .02, .02, 8, Black); } s.Bar({-.42, -.2, 1.25}, {-.42, .2, 1.25}, .025, .025, 8, Black); const V3 hose[] = {{.05, 0, 1.4}, {.32, .1, 1.3}, {.36, .12, .9}, {.30, .1, .55}}; s.Tube(hose, .03, .03, 8, Black); s.Box({.22, -.12, .6}, {.255, .12, .95}, White, .006);
}

/* ---------------------------------------------------------------- Around the stands. Vehicles look along x. */

/** Low truck: a frame, a cab at the front and four wheels. */
void Truck(Shape &s, double front, double back, double half, double floor, double cab_deep, double cab_high, const Paint &body, double r, std::initializer_list<double> axles)
{
	s.Box({back, -half + .08, r * .7}, {front - .1, half - .08, floor}, Black, .04); Wheels(s, axles, half - .16, r, .30);
	Hull c; const double z = floor - .35; c.levels = {{z, front, front - cab_deep, half, .14}, {z + (cab_high - z) * .45, front + .05, front - cab_deep, half, .14}, {cab_high - .1, front - .22, front - cab_deep, half - .08, .14}}; c.step = .3; c.Top(.10, .14, 4);
	c.Skin(s, [&](double q) { return q < floor - .1 ? Black : body; });
	const double low = z + (cab_high - z) * .50, high = cab_high - .18; c.EndWindow(s, false, -half + .22, half - .22, low, high, .08, Black); for (double k : {1.0, -1.0}) { c.Window(s, k, front - cab_deep + .2, front - .32, low, high, .07, Black); RoundLamp(s, {front + .02, k * (half - .28), z + .32}, .10, .06, Silver, colour::Light); s.Bar({front - .3, k * half, low + .1}, {front - .2, k * (half + .16), low + .15}, .015, .015, 6, Black); s.Box({front - .26, k * (half + .20) - .07, low}, {front - .22, k * (half + .20) + .07, low + .34}, Black, .015); }
	Beacon(s, {front - cab_deep * .55, 0, cab_high + .0});
}
void FuelTruck(Shape &s)
{
	Truck(s, 4.4, -4.4, 1.22, 1.05, 2.0, 2.55, Tint, .48, {3.3, -1.9, -3.1});
	{ const Placed p(s, FaceForward(s.at.Moved({-1.1, 0, 1.98}))); s.Lathe({0, 0, -3.2}, {{0, 0}, {.8, .02}, {1.0, .12}, {1.03, .3}, {1.03, 5.9}, {1.0, 6.08}, {.8, 6.18}, {0, 6.2}}, 36, White); for (double z : {-2.6, -.9, .8, 2.4}) s.Lathe({0, 0, z}, {{1.03, 0}, {1.06, .02}, {1.06, .10}, {1.03, .12}}, 36, Silver); s.Lathe({0, 0, -.55}, {{1.035, 0}, {1.045, .02}, {1.045, 1.0}, {1.035, 1.02}}, 36, Tint); }
	s.Box({-4.0, -.5, 2.98}, {1.6, .5, 3.04}, Grey, .01); for (double x : {-3.2, -1.1, 1.0}) s.Lathe({x, 0, 3.0}, {{.30, 0}, {.30, .14}, {.24, .18}, {0, .18}}, 18, Silver);
	for (double k : {1.0, -1.0}) { s.Box({-1.4, k * 1.05 - .16, .62}, {.6, k * 1.05 + .16, 1.05}, Tint, .03); const Placed p(s, AlongY(s.at.Moved({1.45, k * 1.12, 1.32}))); s.Lathe({0, 0, -.10}, {{0, 0}, {.30, 0}, {.30, .04}, {.2, .05}, {.2, .15}, {.30, .16}, {.30, .20}, {0, .20}}, 20, Black); }
	s.Box({-4.5, -1.1, .55}, {-4.35, 1.1, .8}, Yellow, .02); for (double k : {1.0, -1.0}) s.Box({-4.46, k * .95 - .1, .9}, {-4.40, k * .95 + .1, 1.05}, vehicle::Red, .01);
}
void Seat(Shape &s, V3 at, uint32_t coat)
{
	Person(s, at, Made(Surface::Cloth, coat, .9), Made(Surface::Cloth, 0x2E5E93, .9), true);
}
void Tug(Shape &s)
{
	/* A small open tractor. */
	s.Box({-1.25, -.62, .28}, {1.25, .62, .55}, Black, .05); s.Box({.25, -.60, .5}, {1.35, .60, 1.05}, Tint, .10); s.Box({-1.3, -.62, .5}, {-.55, .62, .88}, Tint, .08); Wheels(s, {.8, -.8}, .56, .30, .20);
	Seat(s, {-.55, 0, .82}, 0xF07A2C); s.Bar({.35, 0, 1.0}, {.10, 0, 1.28}, .025, .025, 8, Black); { const Placed p(s, s.at.Moved({.08, 0, 1.30}).Tipped(-.6)); for (int i = 0; i < 12; i++) { const double a = Pi / 6 * i, b = a + Pi / 6; s.Bar({.17 * std::cos(a), .17 * std::sin(a), 0}, {.17 * std::cos(b), .17 * std::sin(b), 0}, .02, .02, 8, Black, false); } }
	for (double k : {1.0, -1.0}) { s.Bar({-1.15, k * .52, .85}, {-1.0, k * .52, 1.98}, .03, .03, 8, Black); s.Bar({.55, k * .52, 1.0}, {.42, k * .52, 1.98}, .03, .03, 8, Black); RoundLamp(s, {1.34, k * .40, .85}, .08, .05, Silver, colour::Light); } s.Box({-1.2, -.66, 1.96}, {.65, .66, 2.04}, White, .03); Beacon(s, {-.3, 0, 2.04}); s.Bar({-1.25, 0, .42}, {-1.55, 0, .42}, .04, .04, 8, Black);
}
void Cart(Shape &s)
{
	Random r(9981);
	s.Box({-1.1, -.68, .42}, {1.1, .68, .52}, Tint, .02); Wheels(s, {.72, -.72}, .55, .21, .13); s.Bar({1.1, 0, .42}, {1.62, 0, .42}, .035, .035, 8, Black);
	for (double x : {-1.05, 1.05}) for (double k : {1.0, -1.0}) s.Bar({x, k * .62, .5}, {x, k * .62, 1.6}, .025, .025, 8, Silver);
	s.Box({-1.15, -.72, 1.58}, {1.15, .72, 1.65}, Tint, .03);
	const uint32_t cases[] = {0xA8452F, 0x2E6E93, 0x7A5236, 0xD9A441, 0x3F6F5A, 0x55423A};
	for (int layer = 0; layer < 2; layer++) for (int i = 0; i < 4; i++) for (int j = 0; j < 2; j++) { if (layer && r.Chance(.35)) continue; const double x = -.82 + i * .54, y = -.33 + j * .66, h = r.In(.24, .36), z = .525 + layer * .40; const Paint c = Made(Surface::Cloth, cases[r.Below(6)], .8); s.Box({x - .23, y - .27, z}, {x + .23, y + .27, z + h}, c, .04); s.Box({x - .235, y - .05, z + .02}, {x + .235, y + .05, z + h + .006}, Made(Surface::Wood, 0x4E3627, .7), .008); }
}
void PushTruck(Shape &s)
{
	/* Heavy and low, with a bar to the nose wheel at x = 4.4. */
	s.Box({-2.3, -1.2, .35}, {2.3, 1.2, 1.12}, Tint, .12); s.Box({-2.35, -1.22, .55}, {2.35, 1.22, .70}, Black, .03); Wheels(s, {1.45, -1.45}, 1.02, .52, .38);
	Hull c; c.levels = {{1.1, -.5, -2.0, .85, .12}, {1.9, -.45, -2.0, .85, .12}, {2.1, -.55, -1.95, .8, .12}}; c.step = .3; c.Skin(s, [&](double z) { return z > 1.92 ? White : Tint; }); c.EndWindow(s, false, -.65, .65, 1.3, 1.85, .06, Black); for (double k : {1.0, -1.0}) { c.Window(s, k, -1.8, -.7, 1.3, 1.85, .06, Black); RoundLamp(s, {2.31, k * .85, .92}, .10, .05, Silver, colour::Light); }
	Beacon(s, {-1.2, 0, 2.1}); s.Bar({2.3, 0, .55}, {4.35, 0, .45}, .07, .07, 12, Yellow); s.Box({4.2, -.3, .36}, {4.42, .3, .54}, Yellow, .03); for (int i = 0; i < 6; i++) s.Box({2.28, -1.0 + i * .36, .74}, {2.33, -.84 + i * .36, .92}, i % 2 ? Black : Yellow, .006);
}
void StairTruck(Shape &s)
{
	/* The origin is under the sill of the door, and x points to it. */
	s.Box({-6.2, -.95, .42}, {-.5, .95, .74}, Tint, .06); Wheels(s, {-1.5, -4.6}, .82, .34, .24); Hull c; c.levels = {{.5, -.35, -1.5, .95, .12}, {1.15, -.35, -1.5, .95, .12}, {1.62, -.5, -1.5, .88, .12}}; c.step = .3; c.Skin(s, [&](double z) { return z > 1.55 ? White : Tint; }); c.EndWindow(s, false, -.7, .7, 1.0, 1.5, .06, Black); for (double k : {1.0, -1.0}) { c.Window(s, k, -1.35, -.6, 1.0, 1.5, .05, Black); RoundLamp(s, {-.33, k * .7, .72}, .08, .04, Silver, colour::Light); }
	Beacon(s, {-5.9, .7, .74});
}
void StairRise(Shape &s)
{
	/* From the door at (0, 0, 3) down to (-4.05, 0, 0). */
	s.Box({-1.0, -.72, 2.88}, {.02, .72, 3.0}, Grey, .015); s.Box({-.02, -.70, 2.84}, {.10, .70, 3.03}, Rubber, .02);
	constexpr int N = 14; const V3 a{-4.05, 0, 0}, b{-1.0, 0, 3.0};
	for (int i = 1; i < N; i++) { const V3 p = a + (b - a) * (i / double(N)); s.Box({p.x - .02, -.66, p.z - .04}, {p.x + .26, .66, p.z}, Grey, .008); s.Box({p.x - .022, -.66, p.z - .042}, {p.x + .02, .66, p.z + .004}, Yellow, .004); }
	for (double k : {1.0, -1.0}) { const V3 o{0, k * .72, 0}, up{0, 0, 1.0}; s.Beam(a + o, b + o, {0, 1, 0}, .07, .34, Tint, .015); s.Beam(a + o + up * .55, b + o + up * .55, {0, 1, 0}, .03, .62, White, .01); s.Bar(a + o + up, b + o + up, .035, .035, 10, Tint); s.Bar(b + o + up, V3{0, k * .72, 4.0}, .035, .035, 10, Tint); s.Box({-1.0, k * .72 - .015, 3.05}, {-.02, k * .72 + .015, 3.86}, White, .006); for (int i = 0; i <= 4; i++) { const V3 p = a + (b - a) * (i / 4.0) + o; s.Bar(p, p + up, .025, .025, 8, Tint); } s.Bar({0, k * .72, 2.95}, {0, k * .72, 4.0}, .03, .03, 8, Tint); }
	for (double k : {1.0, -1.0}) { s.Bar({-1.8, k * .5, .6}, {-.8, k * .5, 2.88}, .05, .05, 10, Silver); s.Bar({-3.0, k * .5, .6}, {-1.9, k * .5, 2.05}, .05, .05, 10, Silver); }
}
void DoorStep(Shape &s) { for (int i = 0; i < 5; i++) s.Box({.05 + i * .24, -.4, 0}, {.29 + i * .24, .4, 1.5 - i * .3 - .02}, Pine, .015); for (double k : {1.0, -1.0}) { s.Bar({.1, k * .4, 1.4}, {.1, k * .4, 2.2}, .02, .02, 8, White); s.Bar({1.2, k * .4, .2}, {1.2, k * .4, 1.0}, .02, .02, 8, White); s.Bar({.1, k * .4, 2.2}, {1.2, k * .4, 1.0}, .025, .025, 8, White); } }

/** A closed way for people: `half` wide, floor at z = 0, from x0 to x1. */
void Tunnel(Shape &s, double x0, double x1, double half, double high, bool band)
{
	s.Box({x0, -half, -.18}, {x1, half, high}, White, .05); s.Box({x0 + .001, -half - .03, .95}, {x1 - .001, half + .03, 1.85}, Glass, .01);
	const int n = std::max(1, static_cast<int>(std::lround((x1 - x0) / .9))); for (int i = 0; i <= n; i++) { const double x = x0 + .06 + (x1 - x0 - .12) * i / n; s.Box({x - .05, -half - .06, -.2}, {x + .05, half + .06, high + .05}, White, .015); }
	if (band) s.Box({x0 + .002, -half - .045, .18}, {x1 - .002, half + .045, .72}, Tint, .01);
	for (double x : {x0, x1}) s.Box({x - .08, -half - .09, -.24}, {x + .08, half + .09, high + .09}, band ? Tint : Grey, .02);
}
void BridgeRoom(Shape &s)
{
	/* A round room with its floor at 4.7 m, on a column. */
	s.Lathe({0, 0, 0}, {{.9, 0}, {.9, .3}, {.5, .5}, {.45, 3.9}, {1.0, 4.35}}, 28, White); s.Lathe({0, 0, 4.35}, {{0, 0}, {1.85, 0}, {1.9, .06}, {1.9, 1.2}}, 36, White); s.Lathe({0, 0, 5.55}, {{1.87, 0}, {1.87, .95}}, 36, Glass); s.Lathe({0, 0, 6.5}, {{1.9, 0}, {1.9, .75}, {1.95, .78}, {1.95, .92}, {1.6, 1.05}, {0, 1.15}}, 36, White); s.Lathe({0, 0, 4.8}, {{1.905, 0}, {1.93, .02}, {1.93, .5}, {1.905, .52}}, 36, Tint);
	for (int i = 0; i < 14; i++) { const double a = 2 * Pi * i / 14; s.Bar({1.89 * std::cos(a), 1.89 * std::sin(a), 5.5}, {1.89 * std::cos(a), 1.89 * std::sin(a), 6.55}, .04, .04, 8, White, false); }
}
void BridgeCab(Shape &s)
{
	/* x points to the aircraft, whose door is at x = 1.75. */
	s.Lathe({0, 0, -.2}, {{0, 0}, {1.55, 0}, {1.6, .05}, {1.6, 1.15}}, 32, White); s.Lathe({0, 0, .95}, {{1.57, 0}, {1.57, .9}}, 32, Glass); s.Lathe({0, 0, 1.85}, {{1.6, 0}, {1.6, .8}, {1.3, .95}, {0, 1.0}}, 32, Tint);
	/* Soft folds that touch the skin. */
	for (int i = 0; i < 4; i++) { const double x = 1.05 + i * .17, g = i % 2 ? .06 : 0; s.Box({x, -1.15 - g, -.12}, {x + .165, -.98, 2.55 + g}, Black, .02); s.Box({x, .98, -.12}, {x + .165, 1.15 + g, 2.55 + g}, Black, .02); s.Box({x, -.98, 2.38}, {x + .165, .98, 2.56 + g}, Black, .02); }
	s.Box({.8, -1.0, -.12}, {1.72, 1.0, -.01}, Grey, .01); s.Box({.86, -.97, .0}, {.90, .97, 2.36}, Made(Surface::Lamp, 0xFFE2A6, .5), .005); Beacon(s, {0, 0, 2.85});
}
void BridgeLeg(Shape &s)
{
	/* Two posts with wheels; 4 m high, stretched to the tunnel. */
	for (double k : {1.0, -1.0}) { s.Box({-.22, k * 1.65 - .22, .9}, {.22, k * 1.65 + .22, 4.05}, White, .03); s.Box({-.26, k * 1.65 - .26, 1.6}, {.26, k * 1.65 + .26, 2.0}, Yellow, .02); s.Box({-.7, k * 1.65 - .14, .5}, {.7, k * 1.65 + .14, .95}, Yellow, .04); for (double x : {-.42, .42}) for (double q : {-.27, .27}) Tyre(s, {x, k * 1.65 + q, .38}, .38, .22); }
	s.Box({-.2, -1.9, 3.72}, {.2, 1.9, 4.05}, White, .03); s.Box({-.16, -1.5, .62}, {.16, 1.5, .84}, White, .03);
}
void Cone(Shape &s) { s.Box({-.2, -.2, 0}, {.2, .2, .04}, Black, .01); s.Lathe({0, 0, .035}, {{.15, 0}, {.035, .62}, {0, .64}}, 18, Orange); s.Lathe({0, 0, .26}, {{.1085, 0}, {.1125, .005}, {.088, .14}, {.084, .145}}, 18, White); }
void Marshal(Shape &s)
{
	const Paint coat = Made(Surface::Cloth, 0xF6C22E, .9), legs = Made(Surface::Cloth, 0x33506B, .9), skin = Made(Surface::Plain, 0xE8B48E, .8);
	for (double k : {1.0, -1.0}) { s.Bar({0, k * .10, .05}, {0, k * .09, .86}, .075, .09, 12, legs); s.Blob({.05, k * .10, .05}, {.14, .07, .06}, 12, Black); const V3 arm[] = {{0, k * .22, 1.40}, {.06, k * .46, 1.52}, {.08, k * .52, 1.86}}; s.Tube(arm, .06, .045, 10, coat); s.Blob({.08, k * .52, 1.90}, {.05, .05, .055}, 10, skin); s.Bar({.08, k * .52, 1.92}, {.08, k * .54, 2.10}, .018, .018, 8, Black); s.Box({.065, k * .54 - .11, 2.08}, {.095, k * .54 + .11, 2.36}, Orange, .01); s.Blob({.0, k * .125, 1.72}, {.055, .035, .06}, 10, Red); }
	s.Blob({0, 0, 1.18}, {.17, .24, .38}, 18, coat); s.Box({-.176, -.2, 1.10}, {.176, .2, 1.16}, White, .01); s.Blob({.01, 0, 1.70}, {.12, .115, .145}, 16, skin); s.Blob({-.01, 0, 1.79}, {.13, .125, .09}, 16, Made(Surface::Cloth, 0x2E5E93, .9)); s.Beam({.08, 0, 1.785}, {.21, 0, 1.765}, {0, 1, 0}, .17, .015, Made(Surface::Cloth, 0x2E5E93, .9), .005);
}

} // namespace

void MakeAirport(Shape &s, int index)
{
	switch (index) {
		case piece::STRIP_LAMP: StripLamp(s, 0xFFF4DC, 1.2); break;
		case piece::STRIP_LAMP_END: StripLampEnd(s); break;
		case piece::STRIP_BOARD: StripBoard(s); break;
		case piece::TAXI_LAMP: StripLamp(s, 0x4C8DFF, 1); break;
		case piece::TAXI_SIGN: TaxiSign(s); break;
		case piece::APPROACH_LAMPS: Approach(s); break;
		case piece::GLIDE_LAMP: Glide(s); break;
		case piece::GLIDE_AERIAL: Aerial(s); break;
		case piece::RAMP_MAST: RampMast(s); break;
		case piece::RADAR_MAST: RadarMast(s); break;
		case piece::RADAR_DISH: RadarDish(s); break;
		case piece::AIR_HUT: Hut(s, true); break;
		case piece::HELI_HUT: Hut(s, false); break;
		case piece::HELIPAD_GROUND: PadGround(s); break;
		case piece::EXTINGUISHER: Extinguisher(s); break;
		case piece::TERMINAL_FOLD: FoldBay(s); break;
		case piece::TERMINAL_FOLD_END: FoldEnd(s); break;
		case piece::TOWER_ON_ROOF: TowerRoof(s); break;
		case piece::TERMINAL_WAVE: WaveBay(s); break;
		case piece::TERMINAL_WAVE_END: WaveEnd(s); break;
		case piece::TERMINAL_TOWN: TownBay(s); break;
		case piece::TERMINAL_TOWN_END: TownEnd(s); break;
		case piece::TERMINAL_CITY: CityBay(s); break;
		case piece::TERMINAL_CITY_END: CityEnd(s); break;
		case piece::TERMINAL_LARGE: LargeBay(s); break;
		case piece::TERMINAL_LARGE_END: LargeEnd(s); break;
		case piece::TERMINAL_FOLK: Folk(s); break;
		case piece::TERMINAL_PARASOL: Parasol(s); break;
		case piece::TERMINAL_GABLE: TownGable(s); break;
		case piece::TERMINAL_PORCH: Porch(s); break;
		case piece::TERMINAL_SIGN: Sign(s); break;
		case piece::TOWER_SMALL: TowerSmall(s); break;
		case piece::TOWER_MIDDLE: TowerMiddle(s); break;
		case piece::TOWER_FOOT: TowerFoot(s); break;
		case piece::TOWER_SHAFT: TowerShaft(s); break;
		case piece::TOWER_CAB: TowerCab(s); break;
		case piece::HANGAR_SMALL: case piece::HANGAR_MIDDLE: case piece::HANGAR_LARGE: Hangar(s, index - piece::HANGAR_SMALL); break;
		case piece::HANGAR_DOOR: HangarDoor(s); break;
		case piece::BRIDGE_ROOM: BridgeRoom(s); break;
		case piece::BRIDGE_TUNNEL: Tunnel(s, -5, 5, 1.3, 2.75, true); break;
		case piece::BRIDGE_TUNNEL_IN: Tunnel(s, -5, 5, 1.12, 2.55, false); break;
		case piece::BRIDGE_CAB: BridgeCab(s); break;
		case piece::BRIDGE_LEG: BridgeLeg(s); break;
		case piece::STAIR_TRUCK: StairTruck(s); break;
		case piece::STAIR_RISE: StairRise(s); break;
		case piece::DOOR_STEP: DoorStep(s); break;
		case piece::FUEL_TRUCK: FuelTruck(s); break;
		case piece::LUGGAGE_TUG: Tug(s); break;
		case piece::LUGGAGE_CART: Cart(s); break;
		case piece::PUSH_TRUCK: PushTruck(s); break;
		case piece::HANGAR_WORK: HangarWork(s); break;
		case piece::WALL_GEAR: WallGear(s); break;
		case piece::TERMINAL_CLOCK: TerminalClock(s); break;
		case piece::AIR_CONE: Cone(s); break;
		case piece::MARSHAL: Marshal(s); break;
		default: break;
	}
}

} // namespace rv::art
