// Riverfold: models of buses, wheels and doors. x = 0 is the nose, the vehicle lies behind it, y to the left, z = 0 is the road.
#include "hull.h"

namespace rv::art {

namespace {

using namespace colour;

const Paint Livery = Made(Surface::Metal, 0xFFFFFF, .34, true), Ivory = Made(Surface::Metal, 0xF7EDD6, .36), Black = Made(Surface::Metal, 0x26272B, .5), Rubber = Made(Surface::Plain, 0x232122, .9), Chrome = Made(Surface::Metal, 0xDDE0E0, .16), Night = Made(Surface::Plain, 0x241E1A, .95), Red = Made(Surface::Lamp, 0xE8402E, .3), Amber = Made(Surface::Lamp, 0xF6A02C, .3), Seat = Made(Surface::Cloth, 0x9A5B3A, .85), Floor = Made(Surface::Wood, 0xA8784C, .8), Silver = Made(Surface::Metal, 0xB9BEC2, .35);

/** Round thing with its axis along y. */
Frame AlongY(const Frame &g) { Frame f = g; f.x = g.z; f.y = g.x; f.z = g.y; return f; }

/* ---------------------------------------------------------------- Wheels: 1 m high, and .24 m wide */

void Tyre(Shape &s, double inner, bool fat)
{
	const Placed placed(s, AlongY(s.at));
	const double e = fat ? .035 : .015;
	s.Lathe({0, 0, 0}, {{inner, -.09}, {inner + .03, -.115}, {.5 - e * 1.6, -.12}, {.5 - e * .3, -.10}, {.5, -.07}, {.5, .07}, {.5 - e * .3, .10}, {.5 - e * 1.6, .12}, {inner + .03, .115}, {inner, .09}}, 40, Rubber);
	if (!fat) return;
	for (int i = 0; i < 40; i++) { const double a = 2 * Pi * i / 40; const Placed t(s, s.at.Turned(a)); s.Box({.485, -.012, -.09}, {.508, .012, -.012}, Rubber.Times(.8), .003); s.Box({.485, .010, .012}, {.508, .034, .09}, Rubber.Times(.8), .003); }
}

void WheelSpokes(Shape &s)
{
	Tyre(s, .43, false);
	const Placed placed(s, AlongY(s.at));
	s.Lathe({0, 0, 0}, {{.36, -.05}, {.43, -.06}, {.435, .0}, {.43, .06}, {.36, .05}, {.355, 0}, {.36, -.05}}, 40, Livery);
	for (int i = 0; i < 12; i++) { const double a = 2 * Pi * i / 12; s.Bar({.07 * std::cos(a), .07 * std::sin(a), 0}, {.37 * std::cos(a), .37 * std::sin(a), 0}, .032, .022, 8, Livery); }
	s.Lathe({0, 0, -.13}, {{0, 0}, {.05, 0}, {.06, .03}, {.10, .06}, {.10, .20}, {.06, .23}, {.05, .26}, {0, .26}}, 20, Brass);
}

void WheelDisc(Shape &s)
{
	Tyre(s, .31, true);
	const Placed placed(s, AlongY(s.at));
	s.Lathe({0, 0, 0}, {{0, -.08}, {.10, -.08}, {.14, -.10}, {.24, -.10}, {.28, -.085}, {.31, -.11}, {.325, -.11}, {.325, .11}, {.31, .11}, {.28, .085}, {.24, .10}, {.14, .10}, {.10, .08}, {0, .08}}, 40, Ivory);
	for (double k : {1.0, -1.0}) {
		s.Lathe({0, 0, k > 0 ? .08 : -.135}, {{k > 0 ? .115 : 0, 0}, {k > 0 ? .11 : .07, .03}, {k > 0 ? .07 : .11, k > 0 ? .055 : .025}, {k > 0 ? 0 : .115, .055}}, 20, Chrome);
		for (int i = 0; i < 6; i++) { const double a = 2 * Pi * i / 6; s.Bar({.19 * std::cos(a), .19 * std::sin(a), k * .09}, {.19 * std::cos(a), .19 * std::sin(a), k * .112}, .016, .012, 6, Chrome); }
	}
}

void WheelTruck(Shape &s)
{
	Tyre(s, .30, true);
	const Placed placed(s, AlongY(s.at));
	s.Lathe({0, 0, 0}, {{0, -.10}, {.10, -.10}, {.235, -.098}, {.265, -.085}, {.30, -.112}, {.315, -.112}, {.315, .112}, {.30, .112}, {.265, .085}, {.235, .098}, {.10, .10}, {0, .10}}, 40, Silver);
	for (double k : {1.0, -1.0}) {
		if (k > 0) s.Lathe({0, 0, .095}, {{.10, 0}, {.095, .02}, {.06, .03}, {0, .031}}, 20, Black);
		else s.Lathe({0, 0, -.126}, {{0, 0}, {.06, .001}, {.095, .011}, {.10, .031}}, 20, Black);
		for (int i = 0; i < 10; i++) { const double a = 2 * Pi * i / 10; s.Bar({.145 * std::cos(a), .145 * std::sin(a), k * .09}, {.145 * std::cos(a), .145 * std::sin(a), k * .114}, .014, .012, 6, Chrome); }
		for (int i = 0; i < 8; i++) { const double a = 2 * Pi * (i + .5) / 8; s.Bar({.205 * std::cos(a), .205 * std::sin(a), k * .09}, {.205 * std::cos(a), .205 * std::sin(a), k * .102}, .026, .026, 12, Night); }
	}
}

/** Leaf of a door, 1 m wide and 2 m high, .04 m deep. It gets its real size by stretching. */
void DoorLeaf(Shape &s)
{
	for (double x : {-.44, .44}) s.Box({x - .055, -.02, 0}, {x + .055, .02, 2}, Livery, .006);
	for (double z : {.06, .72, 1.94}) s.Box({-.39, -.019, z - .06}, {.39, .019, z + .06}, Livery, .006);
	s.Box({-.40, -.010, .10}, {.40, .010, 1.90}, Glass, .003);
	for (double k : {-1.0, 1.0}) { s.Bar({-.40, k * .045, .95}, {-.40, k * .045, 1.45}, .014, .014, 8, Chrome); for (double z : {.97, 1.43}) s.Bar({-.40, k * .015, z}, {-.40, k * .05, z}, .012, .012, 6, Chrome); }
}

/* ---------------------------------------------------------------- Parts of buses */

/** Dark opening behind a door, with a step. `k` as in Hull. */
void Doorway(Shape &s, const Hull &h, double k, double x, double wide, double low, double high)
{
	h.Side(s, k, x - wide / 2 - .05, x + wide / 2 + .05, low - .04, high + .06, .03, .024, Black);
	h.Side(s, k, x - wide / 2, x + wide / 2, low, high, .0, .028, Night);
	const double y = h.At(low).half;
	s.Box({x - wide / 2 + .02, std::min(k * (y - .1), k * (y + .035)), low - .05}, {x + wide / 2 - .02, std::max(k * (y - .1), k * (y + .035)), low + .02}, Silver, .006);
	for (int i = 1; i < 3; i++) h.Side(s, k, x - wide / 2 + .04, x + wide / 2 - .04, low + i * .17, low + i * .17 + .025, 0, .034, Silver);
	h.Side(s, k, x - .012, x + .012, low + .6, high - .3, 0, .034, Brass);
}

/** Board above the windscreen that says where the bus goes. Its letters are only shapes, so that it fits every language. */
void Board(Shape &s, const Hull &h, bool back, double half, double z0, double z1, const Paint &letters, const Paint &frame)
{
	h.End(s, back, -half - .03, half + .03, z0 - .03, z1 + .03, .03, .024, frame);
	h.End(s, back, -half, half, z0, z1, .01, .030, Night);
	const double high = z1 - z0, a = z0 + high * .24, b = z1 - high * .24;
	double u = half * .86;
	const double w[] = {.11, .07, .09, .0, .08, .10, .05, .09, .07, .10};
	int i = 0;
	while (u > -half * .8 && i < 10) { const double wide = w[i] * high / .16; if (wide > 0) h.End(s, back, u - wide, u, a, i % 3 == 1 ? b - high * .12 : b, .0, .036, letters); u -= wide + .028 * high / .16 + (wide > 0 ? 0 : .06); i++; }
}

void Wiper(Shape &s, const Hull &h, double u, double z, double lean)
{
	const double z1 = z + .42, u1 = u + lean;
	const V3 a = h.P(h.OnEnd(u, z, false), z, u >= 0 ? 1 : -1) + V3{.045, 0, 0}, b = h.P(h.OnEnd(u1, z1, false), z1, u1 >= 0 ? 1 : -1) + V3{.045, 0, 0};
	s.Bar(a, b, .010, .008, 6, Black); s.Bar(Mix(a, b, .35) - V3{.015, 0, 0}, b + (b - a) * .25 - V3{.015, 0, 0}, .012, .010, 6, Rubber);
	s.Bar(a - V3{.05, 0, 0}, a + V3{.01, 0, 0}, .02, .02, 8, Black);
}

void Mirror(Shape &s, V3 at, double k, double size)
{
	/* `at` is on the body, and the arm goes forward and out. */
	const V3 arm[] = {at, at + V3{.10, k * .12, .08}, at + V3{.22, k * .20, .04}, at + V3{.25, k * .22, -.10}};
	s.Tube(arm, .016, .014, 8, Black);
	s.Box(at + V3{.20, std::min(k * .13, k * .33), -.10 - size}, at + V3{.27, std::max(k * .13, k * .33), -.08}, Black, .03);
	s.Box(at + V3{.192, std::min(k * .15, k * .31), -.08 - size}, at + V3{.202, std::max(k * .15, k * .31), -.10}, Chrome, .002);
}

/** Person that sits, with the seat at the origin, looking along x. */
void Person(Shape &s, V3 at, const Paint &coat, const Paint &hat, bool cap)
{
	const Placed placed(s, s.at.Moved(at));
	const Paint skin = Made(Surface::Plain, 0xE8B48C, .7), trousers = Made(Surface::Cloth, 0x4B4A55, .9);
	for (double k : {-1.0, 1.0}) { s.Bar({.0, k * .09, .07}, {.36, k * .10, .10}, .085, .065, 10, trousers); s.Bar({.36, k * .10, .09}, {.40, k * .10, -.28}, .06, .05, 10, trousers); s.Blob({.44, k * .10, -.31}, {.11, .05, .045}, 10, Black); }
	s.Lathe({0, 0, .02}, {{.13, 0}, {.17, .10}, {.17, .30}, {.18, .42}, {.10, .53}, {.05, .55}}, 16, coat);
	for (double k : {-1.0, 1.0}) { const V3 arm[] = {{0, k * .17, .46}, {.06, k * .22, .30}, {.22, k * .19, .24}, {.36, k * .13, .30}}; s.Tube(arm, .05, .04, 10, coat); s.Blob({.38, k * .12, .31}, {.045, .04, .045}, 8, skin); }
	s.Bar({0, 0, .54}, {.01, 0, .62}, .05, .05, 10, skin);
	s.Blob({.02, 0, .71}, {.105, .10, .125}, 16, skin);
	s.Blob({.125, 0, .70}, {.03, .02, .02}, 8, skin);
	if (cap) { s.Lathe({.01, 0, .76}, {{.11, 0}, {.115, .03}, {.14, .07}, {.12, .10}, {0, .11}}, 16, hat); s.Box({.08, -.07, .755}, {.19, .07, .775}, Black, .006); }
	else s.Lathe({.01, 0, .77}, {{.17, 0}, {.17, .015}, {.105, .02}, {.10, .11}, {0, .12}}, 18, hat);
}

/** Bench along y, for two or more. It looks along x when `way` is 1. */
void Bench(Shape &s, V3 at, double half, double way)
{
	s.Box(at + V3{-.21, -half, .36}, at + V3{.21, half, .43}, Floor, .015);
	for (int i = 0; i < 3; i++) s.Box(at + V3{-way * .22 - .015, -half, .54 + i * .13}, at + V3{-way * .22 + .015, half, .63 + i * .13}, Floor, .008);
	for (double k : {-1.0, 1.0}) { s.Box(at + V3{-way * .22 - .03, k * (half - .06) - .02, 0}, at + V3{-way * .22 + .02, k * (half - .06) + .02, .90}, Black, .006); s.Box(at + V3{way * .15 - .02, k * (half - .06) - .02, 0}, at + V3{way * .15 + .02, k * (half - .06) + .02, .37}, Black, .006); }
}

/* ---------------------------------------------------------------- The buses */

void Cricket(Shape &s)
{
	/* Bus of 1904, with an open deck on top. 6.8 m. */
	Random r(15000);
	/* Frame. */
	for (double y : {-.42, .42}) s.Box({-6.3, y - .05, .55}, {-.35, y + .05, .70}, Black, .012);
	for (double x : {-1.15, -4.75}) {
		s.Bar({x, -.86, x > -2 ? .45 : .52}, {x, .86, x > -2 ? .45 : .52}, .045, .045, 10, Black);
		for (double k : {-1.0, 1.0}) for (int i = 0; i < 4; i++) { const double half = .48 - i * .10, z = .52 - i * .025 + (x > -2 ? 0 : .06); const V3 leaf[] = {{x - half, k * .56, z + .08}, {x - half * .4, k * .56, z + .01}, {x + half * .4, k * .56, z + .01}, {x + half, k * .56, z + .08}}; s.Tube(leaf, .02, .02, 6, Black); }
	}
	/* Bonnet with a radiator of brass. */
	Hull hood;
	hood.levels = {{.70, -.42, -1.62, .36, .05}, {.98, -.42, -1.62, .37, .05}};
	hood.Top(.26, .26, 6, .02);
	hood.Skin(s, [&](double) { return Livery; });
	for (double k : {1.0, -1.0}) for (int i = 0; i < 6; i++) hood.Side(s, k, -.72 - i * .13, -.66 - i * .13, .78, .96, .02, .014, Black);
	for (double x : {-.60, -1.50}) { std::vector<V3> strap; for (int i = 0; i <= 10; i++) { const double a = Pi * i / 10; strap.push_back({x, .385 * std::cos(a), .97 + .29 * std::sin(a)}); } s.Tube(strap, .014, .014, 6, Brass); }
	s.Box({-.42, -.36, .62}, {-.27, .36, 1.20}, Brass, .05);
	s.Box({-.275, -.29, .70}, {-.262, .29, 1.10}, Night, .01);
	for (int i = 0; i < 11; i++) s.Box({-.264, -.27 + i * .054 - .008, .71}, {-.252, -.27 + i * .054 + .008, 1.09}, Brass, .003);
	s.Lathe({-.345, 0, 1.20}, {{.07, 0}, {.07, .05}, {.045, .06}, {.05, .10}, {0, .12}}, 14, Brass);
	const V3 crank[] = {{-.27, 0, .60}, {-.17, 0, .60}, {-.16, 0, .48}, {-.08, 0, .47}}; s.Tube(crank, .016, .016, 8, Black);
	for (double k : {-1.0, 1.0}) {
		s.Bar({-.45, k * .40, .78}, {-.45, k * .62, .90}, .018, .018, 6, Black);
		RoundLamp(s, {-.32, k * .62, 1.0}, .125, .20, Brass, Light);
		s.Lathe({-.42, k * .62, 1.11}, {{.045, 0}, {.04, .05}, {.055, .06}, {0, .10}}, 10, Brass);
		Fender(s, {-1.15, k * .88, .45}, .54, .28, .35, Pi - .15, Black);
		Fender(s, {-4.75, k * .90, .52}, .60, .34, .3, Pi - .2, Black);
		s.Box({-3.95, k * .88 - .15, .36}, {-1.75, k * .88 + .15, .40}, Floor, .012);
		for (double x : {-2.1, -3.6}) s.Bar({x, k * .45, .56}, {x, k * .85, .38}, .018, .018, 6, Black);
	}
	/* Seat of the driver, behind a board and a wheel. */
	s.Box({-1.70, -.80, .68}, {-1.62, .80, 1.42}, Livery, .02);
	s.Box({-2.55, -.95, .66}, {-1.65, .95, .72}, Floor, .01);
	s.Box({-2.55, -.86, .72}, {-2.10, .86, 1.08}, Livery, .02);
	s.Box({-2.53, -.84, 1.08}, {-2.08, .84, 1.18}, Seat, .04);
	s.Bar({-1.70, -.34, 1.10}, {-1.93, -.34, 1.42}, .02, .02, 8, Brass);
	{ const V3 axis = Norm({-.23, 0, .32}); std::vector<V3> ring; const V3 u{0, 1, 0}, v = Cross(axis, u); for (int i = 0; i <= 20; i++) { const double a = 2 * Pi * i / 20; ring.push_back(V3{-1.93, -.34, 1.42} + u * (.19 * std::cos(a)) + v * (.19 * std::sin(a))); } s.Tube(ring, .016, .016, 8, Oak); for (int i = 0; i < 4; i++) s.Bar(Mix({-1.93, -.34, 1.42}, ring[i * 5], .1), ring[i * 5], .010, .010, 6, Brass); }
	Person(s, {-2.30, -.34, 1.18}, Made(Surface::Cloth, 0x3E5A78, .9), Made(Surface::Cloth, 0x2B3A50, .9), true);
	{ const V3 horn[] = {{-1.66, -.88, 1.2}, {-1.5, -.90, 1.22}, {-1.38, -.90, 1.22}}; s.Tube(horn, .018, .025, 8, Brass); const Placed p(s, FaceForward(s.at.Moved({-1.38, -.90, 1.22}))); s.Lathe({0, 0, 0}, {{.025, 0}, {.04, .05}, {.09, .10}, {.08, .10}, {.03, .06}, {0, .05}}, 16, Brass); }
	/* The room for passengers. */
	Hull room;
	room.levels = {{.62, -2.55, -5.85, .92, .05}, {1.02, -2.55, -5.85, 1.02, .05}, {2.42, -2.55, -5.85, 1.04, .05}};
	room.Skin(s, [&](double z) { return z < 1.3 ? Livery : Ivory; });
	room.Band(s, 1.02, 1.36, .012, Livery);
	room.Band(s, 1.36, 1.40, .030, Brass);
	room.Band(s, 1.00, 1.03, .022, Brass);
	for (double k : {1.0, -1.0}) {
		for (int i = 0; i < 4; i++) {
			const double x = -3.00 - i * .80;
			room.Window(s, k, x - .31, x + .31, 1.52, 2.18, .10, Oak);
			room.Side(s, k, x - .31, x + .31, 1.92, 1.95, 0, .035, Oak);
			room.Side(s, k, x - .30, x - .20, 1.55, 1.90, .0, .024, Made(Surface::Cloth, 0xB8473A, .9)); room.Side(s, k, x + .20, x + .30, 1.55, 1.90, .0, .024, Made(Surface::Cloth, 0xB8473A, .9));
		}
		room.Side(s, k, -5.5, -2.9, 1.10, 1.28, .03, .020, Ivory);
		for (int i = 0; i < 9; i++) room.Side(s, k, -5.25 + i * .25, -5.25 + i * .25 + (i % 3 == 0 ? .19 : .14), 1.14, i % 4 == 1 ? 1.21 : 1.24, .0, .026, i % 2 == 0 ? Livery : Livery.Times(.8));
	}
	room.EndWindow(s, false, -.75, -.05, 1.66, 2.18, .05, Oak); room.EndWindow(s, false, .05, .75, 1.66, 2.18, .05, Oak);
	room.End(s, true, -.38, .38, .74, 2.24, .05, .016, Oak); room.End(s, true, -.32, .32, 1.40, 2.16, .03, .022, Glass);
	/* Platform at the back, and stairs that bend up to the deck. */
	s.Box({-6.72, -.98, .50}, {-5.85, .98, .57}, Floor, .012);
	s.Box({-6.75, .10, .38}, {-6.70, .98, .60}, Black, .01);
	s.Bar({-6.66, .92, .57}, {-6.66, .92, 2.44}, .02, .02, 8, Brass); s.Bar({-6.66, -.92, .57}, {-6.66, -.92, 2.44}, .02, .02, 8, Brass);
	for (int i = 0; i < 9; i++) { const double t = i / 8.0, a = Pi * (.95 - .72 * t), z = .72 + i * .205, x = -6.02 + .0, y = -.05; const V3 c{x + .72 * std::cos(a) + .0, y + .74 * std::sin(a), z}; const Placed p(s, s.at.Moved(c).Turned(a)); s.Box({-.20, -.15, -.02}, {.16, .15, .02}, Floor, .006); s.Box({-.19, -.14, -.17}, {.15, -.12, -.02}, Livery, .004); }
	{ std::vector<V3> rail, low; for (int i = 0; i <= 12; i++) { const double t = i / 12.0, a = Pi * (.98 - .75 * t), z = .72 + 1.64 * t; rail.push_back({-6.02 + .92 * std::cos(a), -.05 + .94 * std::sin(a), z + .85}); low.push_back({-6.02 + .92 * std::cos(a), -.05 + .94 * std::sin(a), z + .02}); if (i % 2 == 0) s.Bar(low.back(), rail.back(), .012, .012, 6, Black); } s.Tube(rail, .020, .020, 8, Brass); s.Tube(low, .03, .03, 8, Livery); }
	/* The deck, with benches and boards. */
	s.Box({-6.05, -1.12, 2.42}, {-1.62, 1.12, 2.50}, Ivory, .025);
	for (double k : {-1.0, 1.0}) s.Bar({-1.72, k * .92, .70}, {-1.72, k * .92, 2.42}, .025, .025, 10, Brass);
	for (double k : {-1.0, 1.0}) {
		s.Box({-5.95, k * 1.06 - .02, 2.50}, {-1.70, k * 1.06 + .02, 2.92}, Livery, .012);
		for (int i = 0; i < 3; i++) { const double x = -5.75 + i * 1.40; const uint32_t c[] = {0xF6D36B, 0xF3EAD6, 0x9CCBC0}; const double y = k * 1.08; s.Box({x, y - .012, 2.56}, {x + 1.22, y + .012, 2.86}, Made(Surface::Plain, c[(i + (k > 0)) % 3], .6), .006); for (int n = 0; n < 5; n++) { const double a = x + .12 + n * .21; s.Box({a, y - .017, 2.64}, {a + .14, y + .017, n % 2 == 0 ? 2.79 : 2.75}, n < 2 ? Made(Surface::Plain, 0xB8372C, .6) : Black, .003); } }
		s.Bar({-5.95, k * 1.06, 3.12}, {-1.70, k * 1.06, 3.12}, .018, .018, 8, Brass);
		for (int i = 0; i < 7; i++) s.Bar({-5.90 + i * .69, k * 1.06, 2.90}, {-5.90 + i * .69, k * 1.06, 3.12}, .012, .012, 6, Brass);
	}
	s.Box({-1.74, -1.06, 2.50}, {-1.70, 1.06, 2.92}, Livery, .012);
	s.Box({-1.705, -.85, 2.56}, {-1.685, .85, 2.86}, Night, .006);
	for (int i = 0; i < 6; i++) s.Box({-1.69, .62 - i * .26 - .15, 2.63}, {-1.675, .62 - i * .26, i % 3 == 1 ? 2.76 : 2.80}, Ivory, .003);
	s.Bar({-1.72, -1.06, 3.12}, {-1.72, 1.06, 3.12}, .018, .018, 8, Brass);
	for (int i = 0; i < 5; i++) for (double k : {-1.0, 1.0}) if (i < 4 || k < 0) Bench(s, {-2.35 - i * .78, k * .58, 2.50}, .38, 1);
	Person(s, {-2.35, .62, 2.93}, Made(Surface::Cloth, 0xB8473A, .9), Made(Surface::Cloth, 0xE8D9B0, .9), false);
	Person(s, {-3.91, -.60, 2.93}, Made(Surface::Cloth, 0x6A8F5A, .9), Made(Surface::Cloth, 0x3A3A44, .9), true);
	Person(s, {-3.91, .45, 2.93}, Made(Surface::Cloth, 0xD9A441, .9), Made(Surface::Cloth, 0x8A3B52, .9), false);
	for (double k : {-1.0, 1.0}) { RoundLamp(s, {-6.02, k * .85, .92}, .05, .08, Brass, Red, true); }
	PlateNumber(s, {-6.77, -.45, .52}, true);
	s.Bar({-3.2, .3, .50}, {-6.5, .5, .45}, .03, .03, 8, Black);
}

void Ladybird(Shape &s)
{
	/* Bus of 1928, round all over. 8.8 m. */
	Hull b;
	b.levels = {{.40, -1.95, -8.62, 1.10, .34}, {.50, -1.92, -8.74, 1.17, .40}, {1.20, -1.90, -8.78, 1.20, .45}, {1.30, -1.90, -8.78, 1.20, .45}, {2.38, -2.12, -8.60, 1.14, .50}};
	b.Top(.42, .62, 8, 1.1);
	b.Skin(s, [&](double z) { return z > 2.4 ? Ivory : Livery; });
	b.Band(s, 1.24, 1.32, .016, Ivory); b.Band(s, 2.36, 2.42, .030, Ivory); b.Band(s, .52, .56, .016, Black);
	/* Bonnet. */
	Hull hood;
	hood.levels = {{.55, -.42, -2.1, .46, .20}, {1.10, -.40, -2.1, .52, .22}};
	hood.Top(.34, .36, 8, .25);
	hood.Skin(s, [&](double) { return Livery; });
	for (double k : {1.0, -1.0}) { for (int i = 0; i < 9; i++) hood.Side(s, k, -1.78 + i * .10, -1.73 + i * .10, .82, 1.08, .02, .012, Black); hood.Side(s, k, -1.88, -.66, 1.14, 1.17, 0, .014, Chrome); }
	s.Box({-1.9, -.012, 1.40}, {-.62, .012, 1.452}, Chrome, .006);
	/* Radiator with a round top. */
	{ std::vector<V3> shell, grill; for (int i = 0; i <= 12; i++) { const double a = Pi * i / 12; shell.push_back({0, .40 * std::cos(a), 1.14 + .24 * std::sin(a)}); grill.push_back({0, .32 * std::cos(a), 1.12 + .18 * std::sin(a)}); } for (double y : {-.36, .36}) shell.push_back({0, y, .58}); for (double y : {-.29, .29}) grill.push_back({0, y, .65}); s.Plate(shell, -.44, -.30, Chrome); s.Plate(grill, -.34, -.285, Night); for (int i = 0; i < 11; i++) { const double y = -.275 + i * .055; s.Box({-.29, y - .009, .66}, {-.272, y + .009, 1.13 + .17 * std::sqrt(std::max(0.0, 1 - y * y / .1024))}, Chrome, .003); } }
	s.Lathe({-.37, 0, 1.37}, {{.05, 0}, {.05, .03}, {.03, .04}, {.03, .06}, {0, .065}}, 12, Chrome);
	s.Blob({-.34, 0, 1.47}, {.09, .055, .05}, 14, Livery); for (double k : {-1.0, 1.0}) s.Blob({-.35, k * .03, 1.505}, {.02, .016, .014}, 8, Black); s.Blob({-.255, 0, 1.465}, {.03, .035, .032}, 10, Black); // A ladybird on top.
	for (double k : {-1.0, 1.0}) {
		Fender(s, {-1.40, k * .97, .46}, .56, .46, .02, Pi - .02, Livery.Times(.92));
		s.Box({-3.4, k * 1.02 - .17, .36}, {-1.92, k * 1.02 + .14, .41}, Black, .015);
		RoundLamp(s, {-.42, k * .66, 1.10}, .155, .26, Chrome, Light); s.Bar({-.55, k * .52, .98}, {-.52, k * .66, .98}, .022, .022, 8, Chrome);
		RoundLamp(s, {-.86, k * .98, 1.17}, .05, .08, Chrome, Amber);
		b.Arch(s, k, -6.55, .46, .56, Livery.Times(.92));
		/* Windows, the last one round. */
		const int first = k > 0 ? 0 : 1;
		for (int i = first; i < 6; i++) { const double x = -2.98 - i * .92; b.Window(s, k, x - .36, x + .36, 1.46, 2.20, .16, Chrome); b.Side(s, k, x - .36, x + .36, 1.95, 1.975, 0, .028, Chrome); }
		{ const double x = -8.27; b.Window(s, k, x - .19, x + .19, 1.62, 2.00, .19, Chrome); }
		b.Side(s, k, -2.44, -2.10, 1.50, 2.18, .08, .014, Chrome); b.Side(s, k, -2.41, -2.13, 1.53, 2.15, .06, .020, Glass);
		/* Two rows of dots, as on its name. */
		for (int i = 0; i < 9; i++) { const double x = -3.55 - i * .58, z = i % 2 == 0 ? .98 : .78; if (std::abs(x + 6.55) < .72 && z < 1.1) continue; b.Side(s, k, x - .085, x + .085, z - .085, z + .085, .085, .010, Black); }
		RoundLamp(s, {-8.77, k * .78, .92}, .06, .06, Chrome, Red, true); RoundLamp(s, {-8.77, k * .92, 1.10}, .045, .05, Chrome, Amber, true);
		Mirror(s, {-2.0, k * 1.12, 1.95}, k, .16);
	}
	Doorway(s, b, -1, -2.98, .80, .52, 2.36);
	b.EndWindow(s, false, -.92, -.05, 1.50, 2.12, .12, Chrome); b.EndWindow(s, false, .05, .92, 1.50, 2.12, .12, Chrome);
	Wiper(s, b, -.75, 1.50, .22); Wiper(s, b, .18, 1.50, .22);
	Board(s, b, false, .46, 2.24, 2.36, Ivory, Chrome);
	b.EndWindow(s, true, -.70, -.05, 1.52, 2.10, .16, Chrome); b.EndWindow(s, true, .05, .70, 1.52, 2.10, .16, Chrome);
	b.End(s, true, -.50, .50, .66, 1.14, .08, .012, Livery.Times(.9)); b.End(s, true, -.06, .06, .92, .95, .0, .024, Chrome);
	for (double k : {-1.0, 1.0}) { s.Bar({k > 0 ? -.10 : -8.95 + .15, -.95, .58}, {k > 0 ? -.10 : -8.95 + .15, .95, .58}, .045, .045, 12, Chrome); for (double y : {-.45, .45}) s.Box({k > 0 ? -.44 : -8.80, y - .03, .54}, {k > 0 ? -.10 : -8.60, y + .03, .62}, Black, .008); }
	s.Bar({-.35, -.4, .58}, {-1.9, -.4, .55}, .05, .05, 8, Black); s.Bar({-.35, .4, .58}, {-1.9, .4, .55}, .05, .05, 8, Black);
	PlateNumber(s, {-.045, 0, .60}, false); PlateNumber(s, {-8.80, .0, 1.22}, true);
	/* Rack on the roof with trunks, and a ladder. */
	for (double k : {-1.0, 1.0}) { s.Bar({-4.2, k * .62, 2.94}, {-7.8, k * .62, 2.94}, .016, .016, 8, Chrome); for (int i = 0; i < 5; i++) s.Bar({-4.25 - i * .87, k * .62, 2.70}, {-4.25 - i * .87, k * .62, 2.94}, .012, .012, 6, Chrome); }
	for (int i = 0; i < 5; i++) s.Bar({-4.25 - i * .87, -.62, 2.82}, {-4.25 - i * .87, .62, 2.82}, .012, .012, 6, Chrome);
	const uint32_t trunk[] = {0x9A5B3A, 0x5E7A8C, 0xC79A5B, 0x7A8F5A};
	for (int i = 0; i < 4; i++) { const double x = -4.75 - i * .78, y = i % 2 == 0 ? .12 : -.14, w = .24 + .03 * (i % 3), l = .30, h = .24 + .04 * (i % 2); s.Box({x - l, y - w, 2.83}, {x + l, y + w, 2.83 + h}, Made(Surface::Cloth, trunk[i], .8), .03); for (double u : {-.16, .16}) s.Box({x + u - .02, y - w - .006, 2.826}, {x + u + .02, y + w + .006, 2.836 + h}, Oak, .004); s.Box({x + l - .01, y - .06, 2.83 + h * .5}, {x + l + .02, y + .06, 2.86 + h * .5}, Brass, .005); }
	for (double y : {-1.0, -.72}) { const V3 side[] = {{-8.82, y, 1.30}, {-8.80, y, 2.2}, {-8.50, y, 2.72}, {-8.2, y, 2.86}}; s.Tube(side, .014, .014, 6, Chrome); }
	for (int i = 0; i < 5; i++) s.Bar({-8.815 + i * .012, -1.0, 1.40 + i * .24}, {-8.815 + i * .012, -.72, 1.40 + i * .24}, .011, .011, 6, Chrome);
}

void Dragonfly(Shape &s)
{
	/* Bus of 1955 with large windows, also in the edge of its roof. 11 m. */
	Hull b;
	b.levels = {{.34, -.16, -10.86, 1.16, .20}, {.46, -.05, -10.95, 1.23, .26}, {1.15, -.02, -10.98, 1.25, .30}, {1.35, -.05, -10.97, 1.25, .30}, {2.48, -.38, -10.80, 1.19, .34}};
	b.Top(.52, .60, 9, .9);
	b.Skin(s, [&](double z) { return z > 2.5 ? Ivory : z > 1.3 ? Ivory : Livery; });
	b.Band(s, 1.20, 1.25, .018, Chrome); b.Band(s, .60, .64, .018, Chrome);
	/* A wave of the light colour runs down on the front. */
	for (double k : {1.0, -1.0}) for (int i = 0; i < 12; i++) { const double u0 = i * .085, u1 = u0 + .085, d = .46 * std::pow(1 - i / 12.0, 1.6); if (i > 0 || k > 0) b.End(s, false, k > 0 && i > 0 ? u0 : -u1, k > 0 ? u1 : -u0, 1.24 - d, 1.21, 0, .007, Ivory); }
	{ const V3 at = b.P(0, .98, 1); const Placed p(s, FaceForward(s.at.Moved(at + V3{.01, 0, 0}))); s.Lathe({0, 0, 0}, {{.13, 0}, {.13, .025}, {.10, .035}, {.095, .025}, {0, .03}}, 24, Chrome); }
	{ const double x = b.P(0, .98, 1).x + .045; s.Bar({x, 0, .90}, {x, 0, 1.06}, .012, .008, 6, Livery); for (double k : {-1.0, 1.0}) for (double z : {1.02, .98}) s.Blob({x, k * .045, z}, {.006, .045, .014}, 8, Livery); }
	b.EndWindow(s, false, -1.12, -.03, 1.42, 2.34, .14, Rubber); b.EndWindow(s, false, .03, 1.12, 1.42, 2.34, .14, Rubber);
	Wiper(s, b, -.80, 1.42, .30); Wiper(s, b, .28, 1.42, .30);
	Board(s, b, false, .55, 2.44, 2.62, Ivory, Chrome);
	for (double k : {-1.0, 1.0}) {
		{ const double z = .92, u = k * .86; const V3 at = b.P(b.OnEnd(u, z, false), z, k); RoundLamp(s, at + V3{.02, 0, 0}, .125, .10, Chrome, Light); RoundLamp(s, b.P(b.OnEnd(k * .56, z - .05, false), z - .05, k) + V3{.02, 0, 0}, .075, .08, Chrome, Light); }
		b.End(s, false, k > 0 ? 1.10 : -1.24, k > 0 ? 1.24 : -1.10, .98, 1.08, .03, .02, Amber);
		b.Arch(s, k, -2.55, .50, .60, Livery.Times(.9)); b.Arch(s, k, -8.10, .50, .60, Livery.Times(.9));
		/* Large windows, and small ones in the bend of the roof. */
		for (int i = 0; i < 8; i++) {
			const double mid = -1.25 - i * 1.18;
			const bool door = k < 0 && (i == 0 || std::abs(mid + 5.35) < .6);
			const double a = mid - .53, c = mid + .53;
			if (c > -.45) continue;
			if (!door) { b.Window(s, k, a, c, 1.46, 2.36, .10, Rubber); b.Side(s, k, a + .02, c - .02, 2.08, 2.105, 0, .028, Chrome); }
			b.Side(s, k, a + .10 - .02, c - .10 + .02, 2.60, 2.84, .08, .010, Chrome); b.Side(s, k, a + .10, c - .10, 2.62, 2.82, .06, .016, Glass);
		}
		b.Side(s, k, -10.62, -10.24, 1.50, 2.32, .10, .014, Rubber); b.Side(s, k, -10.585, -10.275, 1.535, 2.285, .07, .02, Glass);
		for (int i = 0; i < 7; i++) b.Side(s, k, -10.62, -9.85, .74 + i * .055, .77 + i * .055, .0, .012, Black);
		for (double x : {-4.2, -5.35, -6.6}) if (k > 0) b.Side(s, k, x - .42, x + .42, .68, 1.12, .03, .008, Livery.Times(.93));
		{ const double z = .95; b.End(s, true, k > 0 ? .86 : -1.0, k > 0 ? 1.0 : -.86, z - .13, z + .02, .06, .02, Red); b.End(s, true, k > 0 ? .86 : -1.0, k > 0 ? 1.0 : -.86, z + .05, z + .14, .04, .02, Amber); }
		Mirror(s, {-.42, k * 1.18, 2.25}, k, .22);
	}
	Doorway(s, b, -1, -1.25, .95, .50, 2.44); Doorway(s, b, -1, -5.35, 1.15, .50, 2.44);
	b.EndWindow(s, true, -1.02, 1.02, 1.52, 2.30, .16, Rubber);
	Board(s, b, true, .30, 2.40, 2.56, Ivory, Chrome);
	for (int i = 0; i < 6; i++) b.End(s, true, -.62, .62, .74 + i * .065, .775 + i * .065, .01, .014, Black);
	for (bool back : {false, true}) b.End(s, back, -1.32, 1.32, .38, .52, .05, .055, Chrome);
	PlateNumber(s, {.055, 0, .62}, false); PlateNumber(s, {-11.03, 0, .62}, true);
	/* Roof: hatches and a rail. */
	for (double x : {-3.2, -7.4}) { s.Box({x - .42, -.38, 2.96}, {x + .42, .38, 3.06}, Ivory, .03); s.Box({x - .36, -.32, 3.05}, {x + .36, .32, 3.075}, Glass, .008); }
	s.Lathe({-9.6, 0, 2.97}, {{.16, 0}, {.16, .06}, {.22, .08}, {.18, .13}, {0, .15}}, 20, Silver);
}

/** Box with straight sides, for the bus with a joint. */
void Swallow(Shape &s, bool back)
{
	Hull b;
	const double x0 = back ? -11.25 : 0, x1 = back ? -17.8 : -10.35;
	const double rf = back ? .05 : .16;
	b.levels = {{.32, x0 - (back ? 0 : .10), x1 + (back ? .10 : 0), 1.20, rf}, {.42, x0 - (back ? 0 : .02), x1 + (back ? .02 : 0), 1.25, rf}, {1.20, x0, x1, 1.25, rf}, {2.62, x0 - (back ? 0 : .10), x1 + (back ? .04 : 0), 1.23, rf}};
	b.Top(.36, .30, 7, .5);
	b.Skin(s, [&](double z) { return z > 2.7 ? Ivory : Livery; });
	/* A light band with a swallow's tail. */
	for (double k : {1.0, -1.0}) {
		b.Side(s, k, x1 + .06, x0 - (back ? .04 : .20), .96, 1.12, 0, .010, Ivory);
		if (back) for (int i = 0; i < 10; i++) { const double t = i / 10.0, x = -16.0 - i * .16; b.Side(s, k, x - .16, x, 1.12 + t * .9, 1.12 + t * .9 + .15 * (1 - t) + .03, 0, .009, Ivory); b.Side(s, k, x - .16, x, .96 - t * .42 - .15 * (1 - t), .96 - t * .42, 0, .009, Ivory); }
		b.Side(s, k, x1 + .02, x0 - .02, .50, .53, 0, .014, Black);
		b.Arch(s, k, back ? -15.10 : -2.70, .50, .60, Black); if (!back) b.Arch(s, k, -8.60, .50, .60, Black);
		/* Windows in one dark band. */
		const double low = 1.28, high = 2.42;
		const double a = back ? -17.62 : -10.25, c = back ? -11.36 : -.32;
		b.Side(s, k, a, c, low, high, .08, .010, Rubber);
		const int n = back ? 5 : 8;
		const double wide = (c - a) / n;
		for (int i = 0; i < n; i++) {
			const double w0 = a + i * wide + .035, w1 = a + (i + 1) * wide - .035;
			b.Side(s, k, w0, w1, low + .04, high - .04, .06, .018, Glass);
			if (i % 2 == 1) b.Side(s, k, w0 + .02, w1 - .02, 2.10, 2.12, 0, .026, Silver);
		}
		if (back) { for (int i = 0; i < 8; i++) b.Side(s, k, -17.6, -16.6, .60 + i * .04, .62 + i * .04, 0, .013, Black); }
	}
	if (!back) {
		b.EndWindow(s, false, -1.16, 1.16, 1.18, 2.36, .10, Rubber);
		b.End(s, false, -.015, .015, 1.20, 2.34, 0, .026, Rubber);
		Wiper(s, b, -.85, 1.20, .35); Wiper(s, b, .10, 1.20, .35);
		b.End(s, false, -1.18, 1.18, 2.42, 2.68, .05, .012, Rubber);
		Board(s, b, false, .92, 2.46, 2.64, Amber, Rubber);
		b.End(s, false, -1.10, 1.10, .68, .92, .05, .014, Black);
		for (double k : {-1.0, 1.0}) { for (double u : {.92, .68}) { const double z = .80; RoundLamp(s, b.P(b.OnEnd(k * u, z, false), z, k) + V3{.022, 0, 0}, .092, .06, Black, Light); } b.End(s, false, k > 0 ? 1.06 : -1.20, k > 0 ? 1.20 : -1.06, .74, .86, .02, .022, Amber); Mirror(s, {-.12, k * 1.22, 2.45}, k, .26); }
		{ const double z = .80, x = b.P(0, z, 1).x + .02; for (double k : {-1.0, 1.0}) { const V3 wing[] = {{x, 0, z - .03}, {x, k * .10, z + .03}, {x, k * .24, z + .065}}; s.Tube(wing, .022, .004, 8, Chrome); const V3 tail[] = {{x, 0, z - .02}, {x, k * .02, z - .06}, {x, k * .055, z - .10}}; s.Tube(tail, .012, .003, 6, Chrome); } }
		b.End(s, false, -1.22, 1.22, .36, .56, .04, .05, Black);
		PlateNumber(s, {.055, 0, .46}, false);
		Doorway(s, b, -1, -1.30, 1.15, .45, 2.42); Doorway(s, b, -1, -5.80, 1.25, .45, 2.42);
	} else {
		b.EndWindow(s, true, -1.02, 1.02, 1.45, 2.36, .10, Rubber);
		b.End(s, true, -.72, .72, .66, 1.26, .05, .014, Black); for (int i = 0; i < 9; i++) b.End(s, true, -.68, .68, .70 + i * .06, .73 + i * .06, 0, .024, Silver);
		b.End(s, true, -1.22, 1.22, .36, .54, .04, .05, Black);
		for (double k : {-1.0, 1.0}) { b.End(s, true, k > 0 ? .90 : -1.10, k > 0 ? 1.10 : -.90, .86, 1.04, .03, .02, Red); b.End(s, true, k > 0 ? .90 : -1.10, k > 0 ? 1.10 : -.90, 1.07, 1.18, .03, .02, Amber); }
		PlateNumber(s, {-17.87, 0, .46}, true);
		Doorway(s, b, -1, -13.0, 1.25, .45, 2.42);
	}
	for (double x : back ? std::vector<double>{-13.2, -15.8} : std::vector<double>{-2.6, -5.6, -8.6}) { s.Box({x - .45, -.42, 2.94}, {x + .45, .42, 3.05}, Ivory, .03); s.Box({x - .30, -.28, 3.04}, {x + .30, .28, 3.09}, Silver, .015); }
}

void Joint(Shape &s)
{
	/* Bellows. The middle is at the origin, and it is 1.1 m long. */
	const Paint cloth = Made(Surface::Cloth, 0x3A3B40, .9);
	for (int i = 0; i < 12; i++) {
		const double x = -.55 + i * 1.1 / 12, in = i % 2 == 0 ? 0 : .06;
		Hull rib;
		rib.levels = {{.42 + in, x + 1.1 / 12, x, 1.17 - in, .01}, {2.55, x + 1.1 / 12, x, 1.17 - in, .01}};
		rib.Top(.32 - in, .26, 5, 0);
		rib.Skin(s, [&](double) { return i % 2 == 0 ? cloth : cloth.Times(.55); });
	}
	s.Lathe({0, 0, .30}, {{.95, 0}, {.95, .08}, {0, .081}}, 24, Black);
}

void Firefly(Shape &s)
{
	/* Low bus of 1996, quiet and light. 12 m. */
	Hull b;
	b.levels = {{.24, -.22, -11.86, 1.18, .28}, {.34, -.08, -11.96, 1.25, .34}, {.95, -.02, -12.0, 1.27, .36}, {1.15, -.05, -12.0, 1.27, .36}, {2.62, -.42, -11.92, 1.23, .34}};
	b.Top(.34, .36, 8, .8);
	b.Skin(s, [&](double z) { return z > 2.68 ? Ivory : Livery; });
	for (double k : {1.0, -1.0}) {
		b.Arch(s, k, -2.65, .48, .57, Livery.Times(.85)); b.Arch(s, k, -8.70, .48, .57, Livery.Times(.85));
		/* Glass that goes low between the wheels. */
		b.Side(s, k, -11.55, -.50, 1.12, 2.50, .14, .010, Rubber);
		for (int i = 0; i < 8; i++) { const double x1 = -.58 - i * 1.363, x0 = x1 - 1.31; b.Side(s, k, x0, x1, 1.17, 2.45, .10, .018, Glass); if (i % 3 == 2) b.Side(s, k, x0 + .03, x1 - .03, 2.12, 2.135, 0, .026, Silver); }
		b.Side(s, k, -7.75, -3.55, .46, 1.02, .10, .010, Rubber); for (int i = 0; i < 3; i++) if (k > 0 || i != 1) b.Side(s, k, -4.92 - i * 1.38, -3.62 - i * 1.38, .51, .97, .07, .018, Glass);
		/* Dots of light that grow to the back. */
		const Paint glow = Made(Surface::Plain, 0xF6E27A, .4);
		Random r(15400);
		for (int i = 0; i < 26; i++) { const double t = i / 25.0, x = -9.45 - t * 2.1 + r.Around(.1), z = .62 + r.In(0, .42), q = .018 + .035 * r.Unit() * (.4 + t); if (std::abs(x + 8.7) > .68) b.Side(s, k, x - q, x + q, z - q, z + q, q, .008 + .0004 * i, glow); }
		/* Lamps like drops. */
		b.End(s, false, k > 0 ? .72 : -1.36, k > 0 ? 1.36 : -.72, .66, .90, .11, .014, Black); for (double u : {.86, 1.06}) { const double z = .78; const double t = b.OnEnd(k * u, z, false); const V3 at = b.P(t, z, k); RoundLamp(s, at + V3{.02, 0, 0}, .075, .05, Silver, Light); } b.End(s, false, k > 0 ? 1.18 : -1.32, k > 0 ? 1.32 : -1.18, .73, .83, .04, .024, Amber);
		b.End(s, true, k > 0 ? 1.06 : -1.18, k > 0 ? 1.18 : -1.06, .95, 1.75, .05, .02, Red); b.End(s, true, k > 0 ? 1.06 : -1.18, k > 0 ? 1.18 : -1.06, 1.80, 1.95, .04, .02, Amber);
		Mirror(s, {-.50, k * 1.20, 2.55}, k, .28);
	}
	Doorway(s, b, -1, -1.25, 1.20, .33, 2.42); Doorway(s, b, -1, -5.65, 1.30, .33, 2.42);
	/* One pane in front, up to the board. */
	b.End(s, false, -1.40, 1.40, 1.02, 2.70, .22, .012, Rubber); b.End(s, false, -1.36, 1.36, 1.06, 2.30, .18, .020, Glass);
	Board(s, b, false, .95, 2.38, 2.60, Amber, Rubber);
	Wiper(s, b, -.75, 1.08, .55); Wiper(s, b, .20, 1.08, .55);
	b.EndWindow(s, true, -.92, .92, 1.55, 2.42, .12, Rubber); Board(s, b, true, .32, 2.20, 2.36, Amber, Rubber);
	b.End(s, true, -.85, .85, .62, 1.40, .07, .012, Livery.Times(.88)); for (int i = 0; i < 6; i++) b.End(s, true, -.60, .60, .72 + i * .07, .75 + i * .07, .01, .022, Black);
	b.End(s, true, -1.30, 1.30, .30, .50, .05, .03, Black);
	b.End(s, false, -.45, .45, .44, .58, .05, .012, Black);
	/* A firefly on the nose. */
	{ const double z = .84, x = b.P(0, z, 1).x + .02; s.Blob({x, 0, z}, {.02, .035, .07}, 12, Chrome); s.Blob({x + .006, 0, z - .055}, {.02, .03, .04}, 12, Light); for (double k : {-1.0, 1.0}) s.Blob({x, k * .075, z + .035}, {.008, .06, .028}, 10, Silver); }
	PlateNumber(s, {-.02, 0, .40}, false); PlateNumber(s, {-12.03, 0, .56}, true);
	/* Batteries and cooling under round covers. */
	for (double x : {-3.3, -6.1}) { Hull pod; pod.levels = {{2.90, x + 1.15, x - 1.15, .86, .22}, {3.06, x + 1.12, x - 1.12, .84, .22}}; pod.Top(.10, .16, 4); pod.Skin(s, [&](double) { return Ivory; }); for (int i = 0; i < 6; i++) s.Box({x - .8 + i * .28, -.55, 3.155}, {x - .66 + i * .28, .55, 3.17}, Silver, .004); }
	{ Hull pod; pod.levels = {{2.90, -8.2, -10.6, .90, .22}, {3.10, -8.25, -10.55, .88, .22}}; pod.Top(.08, .12, 4); pod.Skin(s, [&](double) { return Silver; }); for (double x : {-8.8, -9.4, -10.0}) { s.Lathe({x, 0, 3.175}, {{.24, 0}, {.24, .03}, {.20, .035}, {.20, .01}, {0, .012}}, 24, Black); for (int i = 0; i < 5; i++) { const double a = 2 * Pi * i / 5; const Placed p(s, s.at.Moved({x, 0, 3.192}).Turned(a)); s.Box({.02, -.03, 0}, {.19, .03, .008}, Silver, .002); } } }
}

} // namespace

void MakeRoadPart(Shape &s, int i)
{
	switch (i) {
		case piece::WHEEL_SPOKES: WheelSpokes(s); break;
		case piece::WHEEL_DISC: WheelDisc(s); break;
		case piece::WHEEL_TRUCK: WheelTruck(s); break;
		case piece::BUS_DOOR: DoorLeaf(s); break;
		case piece::CRICKET: Cricket(s); break;
		case piece::LADYBIRD: Ladybird(s); break;
		case piece::DRAGONFLY: Dragonfly(s); break;
		case piece::SWALLOWTAIL: Swallow(s, false); break;
		case piece::SWALLOWTAIL_BACK: Swallow(s, true); break;
		case piece::BUS_JOINT: Joint(s); break;
		default: Firefly(s); break;
	}
}

} // namespace rv::art
