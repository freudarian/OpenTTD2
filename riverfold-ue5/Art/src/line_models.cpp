// Riverfold: models of signals, water for engines, level crossings and bridges.
#include "kit.h"
#include "rvart/line.h"

namespace rv::art {

namespace {

using namespace colour;

const Paint Red = Made(Surface::Metal, 0xD23A2C, .45), Pale = Made(Surface::Metal, 0xF6F0E2, .5), Yellow = Made(Surface::Metal, 0xF0B83A, .45), Post = Made(Surface::Wood, 0xF3EBDA, .65), Black = Made(Surface::Metal, 0x2B2C2F, .5), Steel = Made(Surface::Metal, 0xFFFFFF, .5, true), Glow = Made(Surface::Lamp, 0xFFFFFF, .3, true), Brick = Made(Surface::Brick, 0xFFFFFF, .9, true), Wet = Made(Surface::Glass, 0x2F6470, .1);

Frame AlongX(const Frame &g) { Frame f = g; f.x = g.y; f.y = g.z; f.z = g.x; return f; }

/* ---- Signals. ---- */

void SignalPost(Shape &s, double top)
{
	/* A post of wood that gets thinner, with a ladder behind it. */
	const bool tall = top > 4;
	if (tall) { s.Box({-.35, -.35, -.8}, {.35, .35, .10}, Rubble, .04); s.Box({-.19, -.19, .05}, {.19, .19, .9}, Black, .03); }
	else s.Box({-.24, -.24, 0}, {.24, .24, .08}, Black, .015);
	const double z0 = tall ? .85 : .06, w0 = tall ? .13 : .10;
	for (int side = 0; side < 4; side++) {
		const Placed placed(s, s.at.Turned(side * Pi / 2));
		s.Quad({w0, -w0, z0}, {w0, w0, z0}, {.085, .085, top + .45}, {.085, -.085, top + .45}, Post);
	}
	for (double z : {tall ? 1.6 : .7, top - .55, top + .32}) s.Box({-.145, -.145, z}, {.145, .145, z + .06}, Black, .01);
	s.Lathe({0, 0, top + .45}, {{.15, 0}, {.16, .04}, {.06, .10}, {.05, .16}, {.10, .24}, {.10, .29}, {.05, .36}, {.02, .56}, {0, .58}}, 14, Red);
	/* Ladder with a small place to stand. */
	const double foot = tall ? -1.05 : -.55;
	for (double y : {-.17, .17}) s.Bar({foot, y, 0}, {-.24, y, top - .5}, .018, .018, 6, Black);
	const int rungs = static_cast<int>((top - .5) / .3);
	for (int i = 1; i < rungs; i++) { const double t = static_cast<double>(i) / rungs, x = foot + (-.24 - foot) * t; s.Bar({x, -.17, t * (top - .5)}, {x, .17, t * (top - .5)}, .013, .013, 6, Black); }
	s.Box({-.62, -.30, top - .56}, {-.10, .30, top - .51}, Oak, .01);
	const V3 rail[] = {{-.12, -.30, top + .35}, {-.45, -.30, top + .38}, {-.60, -.18, top + .38}, {-.60, .18, top + .38}, {-.45, .30, top + .38}, {-.12, .30, top + .35}};
	s.Tube(rail, .014, .014, 6, Black);
	for (double y : {-.18, .18}) s.Bar({-.60, y, top - .52}, {-.60, y, top + .38}, .013, .013, 6, Black);
	/* Rod down to the wire, with a weight on a lever. */
	if (tall) {
		s.Bar({.17, -.09, 1.35}, {.17, -.09, top - .08}, .012, .012, 6, Black);
		s.Beam({.16, -.35, 1.28}, {.16, .28, 1.36}, {1, 0, 0}, .03, .06, Black, .008);
		s.Bar({.10, .24, 1.35}, {.22, .24, 1.35}, .11, .11, 16, Red);
	}
}

void SignalLamp(Shape &s)
{
	/* Lamp behind the coloured glass of the arm, beside the post. The front is tinted with the colour that it shows. */
	s.Box({-.16, -.36, -.13}, {.04, -.17, .13}, Black, .02);
	s.Lathe({-.06, -.265, .12}, {{.09, 0}, {.07, .06}, {.09, .07}, {.03, .12}, {0, .13}}, 12, Black);
	s.Bar({.03, -.265, 0}, {.07, -.265, 0}, .085, .078, 18, Glow);
	s.Box({-.10, -.18, -.16}, {-.02, -.06, -.12}, Black, .006);
}

/** Arm that points to y and turns around x. It carries two glasses on its short end. */
void SignalArm(Shape &s, int kind)
{
	const Paint paint = kind == piece::SIGNAL_ARM_ENTRANCE ? Yellow : Red, band = kind == piece::SIGNAL_ARM_ENTRANCE ? Black : Pale;
	const bool notch = kind == piece::SIGNAL_ARM_BLOCK || kind == piece::SIGNAL_ARM_ENTRANCE;
	constexpr double Y0 = .02, Y1 = 1.28, H0 = .115, H1 = .145;
	auto high = [&](double y) { return H0 + (H1 - H0) * (y - Y0) / (Y1 - Y0); };
	auto part = [&](double a, double b, double x0, double x1, const Paint &p) { const V3 o[] = {{0, a, -high(a)}, {0, b, -high(b)}, {0, b, high(b)}, {0, a, high(a)}}; s.Plate(o, x0, x1, p); };
	const double end = notch ? Y1 - .14 : Y1;
	part(Y0, end, -.012, .012, paint);
	if (notch) for (double k : {-1.0, 1.0}) { const V3 a{0, end, 0}, b{0, end, k * high(end)}, c{0, Y1, k * high(Y1)}; if (k > 0) s.Plate(std::vector<V3>{a, c, b}, -.012, .012, paint); else s.Plate(std::vector<V3>{a, b, c}, -.012, .012, paint); }
	part(.86, .99, -.016, .016, band);
	for (double k : {-1.0, 1.0}) s.Beam({0, Y0, k * (high(Y0) - .01)}, {0, end, k * (high(end) - .01)}, {1, 0, 0}, .05, .02, paint.Times(.8), .004);
	if (kind == piece::SIGNAL_ARM_EXIT) { std::vector<V3> ring; for (int i = 0; i <= 24; i++) { const double t = 2 * Pi * i / 24; ring.push_back({.035, .52 + .19 * std::cos(t), .19 * std::sin(t)}); } s.Tube(ring, .024, .024, 8, Pale); }
	/* Iron plate with the glasses: red in front of the lamp when the arm lies flat, green when it is up. */
	s.Bar({-.05, 0, 0}, {.05, 0, 0}, .085, .085, 18, Black);
	auto glass = [&](double turn, uint32_t rgb) {
		const V3 c{0, -.27 * std::cos(turn), -.27 * std::sin(turn)};
		s.Bar(c - V3{.004, 0, 0}, c + V3{.004, 0, 0}, .085, .085, 18, Made(Surface::Glass, rgb, .15));
		std::vector<V3> rim;
		for (int i = 0; i <= 18; i++) { const double t = 2 * Pi * i / 18; rim.push_back(c + V3{0, .092 * std::cos(t), .092 * std::sin(t)}); }
		s.Tube(rim, .014, .014, 6, Black);
		s.Beam({0, 0, 0}, c * .66, {1, 0, 0}, .02, .07, Black, .005);
	};
	glass(0, 0xC8281E);
	glass(-Pi / 4, 0x2A9A66);
}

void SignalMast(Shape &s)
{
	s.Box({-.30, -.30, -.8}, {.30, .30, .12}, Rubble, .04);
	s.Lathe({0, 0, .1}, {{.14, 0}, {.14, .08}, {.075, .12}, {.065, 4.55}, {0, 4.56}}, 18, Zinc);
	s.Box({-.26, -.24, .55}, {-.05, .24, 1.35}, Zinc.Times(.85), .02); // Box for the cables.
	s.Box({-.275, -.16, .9}, {-.255, -.12, 1.0}, Black, .005);
	for (double y : {-.17, .17}) s.Bar({-.42, y, 1.4}, {-.16, y, 4.4}, .014, .014, 6, Black);
	for (int i = 0; i < 10; i++) { const double t = (i + .5) / 10, x = -.42 + .26 * t; s.Bar({x, -.17, 1.4 + 3 * t}, {x, .17, 1.4 + 3 * t}, .011, .011, 6, Black); }
}

void SignalHead(Shape &s)
{
	/* Board with round ends and two hoods. */
	std::vector<V3> o;
	for (int i = 0; i <= 12; i++) { const double t = Pi * i / 12; o.push_back({0, .30 * std::cos(t), .88 + .30 * std::sin(t)}); }
	for (int i = 0; i <= 12; i++) { const double t = Pi + Pi * i / 12; o.push_back({0, .30 * std::cos(t), .30 + .30 * std::sin(t)}); }
	s.Plate(o, .02, .05, Black);
	for (V3 &p : o) p = {0, p.y * 1.10, .59 + (p.z - .59) * 1.06};
	s.Plate(o, .0, .021, Pale);
	s.Box({-.16, -.17, .08}, {.01, .17, 1.10}, Black, .03);
	for (double z : {.36, .82}) for (int i = 0; i < 12; i++) { // Hoods keep the sun off the glass.
		const double t = -.25 + (Pi + .5) * i / 12, u = -.25 + (Pi + .5) * (i + 1) / 12, q = .125;
		const V3 a{.05, q * std::cos(t), z + q * std::sin(t)}, b{.05, q * std::cos(u), z + q * std::sin(u)}, lt{.10 + .16 * std::max(0.0, std::sin(t)), 0, -.02}, lu{.10 + .16 * std::max(0.0, std::sin(u)), 0, -.02};
		s.Quad(b, b + lu, a + lt, a, Black);
		s.Quad(a * .999 + V3{0, 0, z * .001}, a * .999 + lt + V3{0, 0, z * .001}, b * .999 + lu + V3{0, 0, z * .001}, b * .999 + V3{0, 0, z * .001}, Black.Times(.7));
	}
}

void Lens(Shape &s)
{
	const Placed placed(s, AlongX(s.at.Moved({-.055, 0, 0})));
	s.Lathe({0, 0, 0}, {{.10, 0}, {.10, .012}, {.075, .030}, {.04, .040}, {0, .043}}, 22, Glow);
}

void Gantry(Shape &s, bool leg)
{
	if (leg) { // GANTRY_HIGH tall.
		s.Box({-.45, -.45, -.8}, {.45, .45, .15}, Rubble, .04);
		for (double x : {-.28, .28}) for (double y : {-.28, .28}) s.Box({x - .05, y - .05, .1}, {x + .05, y + .05, GANTRY_HIGH + .05}, Black.Times(1.8), .01);
		for (int side = 0; side < 4; side++) { const Placed placed(s, s.at.Turned(side * Pi / 2)); for (int i = 0; i < 8; i++) { const double z = .15 + i * .8; s.Beam({.28, i % 2 == 0 ? -.28 : .28, z}, {.28, i % 2 == 0 ? .28 : -.28, z + .8}, {1, 0, 0}, .03, .05, Black.Times(1.8), .006); } }
		return;
	}
	for (double x : {-.42, .42}) {
		for (double z : {-.75, -.06}) s.Box({x - .045, -1, z - .045}, {x + .045, 1, z + .045}, Black.Times(1.8), .01);
		for (int i = 0; i < 2; i++) { s.Beam({x, -1.0 + i, -.75}, {x, -.5 + i, -.06}, {1, 0, 0}, .03, .06, Black.Times(1.8), .006); s.Beam({x, -.5 + i, -.06}, {x, 0.0 + i, -.75}, {1, 0, 0}, .03, .06, Black.Times(1.8), .006); }
		for (double z : {.55, 1.05}) s.Bar({x, -1, z}, {x, 1, z}, .018, .018, 6, Pale);
		s.Bar({x, 0, 0}, {x, 0, 1.05}, .02, .02, 6, Pale);
	}
	Random r(7205);
	for (int i = 0; i < 4; i++) s.Box({-.44 + i * .22 + .005, -1, -.035}, {-.44 + (i + 1) * .22 - .005, 1, 0}, Vary(Oak, r, .1), .008);
}

/* ---- Water for engines. ---- */

void WaterTower(Shape &s)
{
	Random r(7210);
	constexpr double W = 1.9, H = 4.4;
	s.Box({-W - .12, -W - .12, -1.5}, {W + .12, W + .12, .30}, Rubble, .04);
	for (int side = 0; side < 4; side++) {
		const Placed placed(s, s.at.Turned(side * Pi / 2));
		s.Quad({W, -W, .2}, {W, W, .2}, {W, W, H}, {W, -W, H}, Mortar);
		for (int row = 0; row < 30; row++) for (double y = -W - (row % 2) * .19; y < W; y += .376) {
			const double a = std::max(y, -W), b = std::min(y + .361, W), z = .31 + row * .1333;
			if (b - a < .05 || (side == 0 && std::abs((a + b) / 2) < .62 && z < 2.35)) continue;
			s.Box({W - .02, a, z}, {W + .024 + r.Around(.004), b, z + .118}, Vary(Brick, r, .11), .009);
		}
		if (side % 2 == 0) for (double k : {-1.0, 1.0}) s.Box({W - .3, k * W - (k > 0 ? .34 : .06), .30}, {W + .06, k * W + (k > 0 ? .06 : .34), H}, Vary(Brick.Times(.9), r, .03), .015);
		if (side == 0) { // Door.
			s.Box({W - .02, -.52, .30}, {W + .04, .52, 2.25}, Made(Surface::Wood, 0x3E6B5C, .7), .015);
			for (double z : {.6, 1.95}) s.Box({W + .03, -.50, z - .04}, {W + .055, .3, z + .04}, Iron, .004);
			s.Box({W - .02, -.68, 2.24}, {W + .08, .68, 2.46}, Limestone, .02);
			for (double k : {-1.0, 1.0}) s.Box({W - .02, k * .60 - .08, .30}, {W + .07, k * .60 + .08, 2.25}, Limestone, .015);
		} else { s.Box({W - .02, -.42, 1.9}, {W + .03, .42, 3.0}, Glass, .005); for (double y : {-.42, 0.0, .42}) s.Box({W, y - .03, 1.9}, {W + .05, y + .03, 3.0}, White, .006); for (double z : {1.9, 2.45, 3.0}) s.Box({W, -.45, z - .03}, {W + .055, .45, z + .03}, White, .006); s.Box({W - .02, -.55, 1.72}, {W + .12, .55, 1.86}, Limestone, .015); }
		s.Box({side % 2 == 0 ? 0 : W - .1, side % 2 == 0 ? -W - .14 : -W + .11, H}, {W + .14, side % 2 == 0 ? W + .14 : W - .11, H + .22}, Limestone, .025);
	}
	/* Tank of iron plates, with a lid. */
	for (int i = 0; i < 5; i++) s.Box({-W - .2, -1.6 + i * .8 - .07, H + .20}, {W + .2, -1.6 + i * .8 + .07, H + .42}, Black, .015);
	constexpr double T = 2.05, B = H + .42, U = B + 2.0;
	const Paint tank = Made(Surface::Metal, 0x4F7D70, .5);
	s.Box({-T, -T, B}, {T, T, U}, tank, .03);
	for (int side = 0; side < 4; side++) {
		const Placed placed(s, s.at.Turned(side * Pi / 2));
		for (int i = 0; i <= 4; i++) { const double y = -T + .06 + i * (2 * T - .12) / 4; if (side % 2 == 0 || (i > 0 && i < 4)) s.Box({T - .02, y - .05, B}, {T + .06, y + .05, U}, tank.Times(.85), .012); }
		for (double z : {B + .06, B + 1.0, U - .06}) s.Box({T - .02, -T + .02, z - .05}, {T + .045, T - .02, z + .05}, tank.Times(.85), .012);
		for (int i = 0; i < 4; i++) for (int k = 0; k < 2; k++) { const double y = -T + .55 + i * 1.0, z = B + .53 + k * .94; s.Beam({T, y - .32, z - .32}, {T, y + .32, z + .32}, {1, 0, 0}, .03, .035, tank.Times(.9), .005); s.Beam({T + .002, y - .32, z + .32}, {T + .002, y + .32, z - .32}, {1, 0, 0}, .03, .035, tank.Times(.9), .005); }
	}
	for (double k : {0.0, 1.0}) { const Placed placed(s, s.at.Turned(k * Pi)); TilePlane(s, {T + .3, -T - .3, U - .05}, {T + .3, T + .3, U - .05}, {0, T + .3, U + 1.25}, {0, -T - .3, U + 1.25}, Cover::Slate, r); }
	for (double k : {-1.0, 1.0}) { const V3 o[] = {{0, -T, U}, {0, T, U}, {0, 0, U + 1.12}}; const Placed placed(s, s.at.Moved({0, k * T, 0}).Turned(k * Pi / 2)); s.Plate(o, -.05, .03, Made(Surface::Wood, 0xF2EAD8, .7)); }
	RidgeTiles(s, {0, -T - .3, U + 1.33}, {0, T + .3, U + 1.33}, Cover::Slate, r);
	const V3 pipe[] = {{-1.2, W + .1, B + .1}, {-1.2, W + .28, B - .1}, {-1.2, W + .28, 3.5}, {-1.2, W + .28, .1}};
	s.Tube(pipe, .07, .07, 10, Black);
}

void WaterCrane(Shape &s)
{
	/* Stands beside a track. Its arm rests along y, away from the trains. */
	s.Box({-.4, -.4, -.8}, {.4, .4, .06}, Rubble, .04);
	s.Lathe({0, 0, .05}, {{.30, 0}, {.30, .08}, {.20, .16}, {.17, .9}, {.21, .94}, {.21, 1.0}, {.13, 1.05}, {.115, 2.9}, {.17, 2.95}, {.17, 3.1}, {.10, 3.16}, {.06, 3.45}, {0, 3.5}}, 20, Steel);
	const V3 arm[] = {{0, 0, 2.95}, {0, .35, 3.12}, {0, 1.0, 3.18}, {0, 1.7, 3.12}, {0, 1.95, 2.95}, {0, 2.0, 2.7}};
	s.Tube(arm, .095, .085, 14, Steel);
	const V3 hose[] = {{0, 2.0, 2.75}, {0, 2.01, 2.3}, {.01, 1.99, 1.85}, {.0, 2.0, 1.45}};
	s.Tube(hose, .10, .12, 12, Made(Surface::Cloth, 0x3B332C, .9));
	for (double z : {1.55, 2.05, 2.55}) s.Lathe({0, 2.0, z}, {{.10, -.02}, {.128, -.02}, {.128, .02}, {.10, .02}}, 14, Brass);
	s.Bar({0, 0, 3.45}, {0, 1.6, 3.15}, .014, .014, 6, Black);
	{ const Placed placed(s, AlongX(s.at.Moved({.22, 0, 1.25}))); s.Lathe({0, 0, 0}, {{.16, -.015}, {.19, -.015}, {.19, .015}, {.16, .015}, {.16, -.015}}, 20, Red); for (int i = 0; i < 3; i++) { const double t = i * Pi / 3; s.Bar({-.17 * std::cos(t), -.17 * std::sin(t), 0}, {.17 * std::cos(t), .17 * std::sin(t), 0}, .012, .012, 6, Red, false); } }
	s.Bar({.1, 0, 1.25}, {.24, 0, 1.25}, .03, .03, 10, Black);
	s.Quad({-.3, 1.7, .012}, {.3, 1.7, .012}, {.3, 2.3, .012}, {-.3, 2.3, .012}, Wet);
	for (int i = 0; i < 6; i++) s.Box({-.32, 1.68 + i * .11, .01}, {.32, 1.72 + i * .11, .05}, Black, .006);
}

void DepotSign(Shape &s)
{
	/* The game writes the name of the company or of the depot on it. */
	s.Box({0, -1.45, -.20}, {.05, 1.45, .20}, Made(Surface::Plain, 0xFFFFFF, .5, true), .012);
	for (double z : {-.17, .17}) s.Box({.04, -1.42, z - .015}, {.062, 1.42, z + .015}, Made(Surface::Plain, 0xF0D9A0, .5), .004);
	for (double y : {-1.41, 1.41}) s.Box({.04, y - .015, -.155}, {.062, y + .015, .155}, Made(Surface::Plain, 0xF0D9A0, .5), .004);
}

/* ---- Level crossings. ---- */

void GatePost(Shape &s)
{
	s.Box({-.35, -.45, -.8}, {.35, .35, .06}, Rubble, .03);
	s.Box({-.20, -.30, .05}, {.20, .16, 1.30}, Pale, .04);
	s.Box({-.21, -.31, .30}, {.21, .17, .52}, Red, .03);
	s.Box({-.23, -.33, 1.28}, {.23, .19, 1.36}, Black, .02);
	s.Box({-.13, -.312, .62}, {.13, -.295, 1.15}, Pale.Times(.85), .006);
	s.Bar({.06, -.31, .85}, {.06, -.335, .85}, .02, .02, 8, Black);
	s.Bar({-.30, 0, 1.12}, {.30, 0, 1.12}, .055, .055, 14, Black);
	/* Bell. */
	s.Bar({0, -.1, 1.36}, {0, -.1, 1.55}, .025, .025, 8, Black);
	s.Lathe({0, -.1, 1.50}, {{.13, 0}, {.12, .03}, {.09, .10}, {.03, .15}, {0, .155}}, 16, Brass);
}

void GateArm(Shape &s)
{
	/* Points to y, 6.7 m long: over the pavement and half of the road. It turns around x. */
	constexpr double LONG = 6.7;
	for (int i = 0; i < 10; i++) {
		const double a = .25 + i * (LONG - .25) / 10, b = .25 + (i + 1) * (LONG - .25) / 10, za = .075 - .03 * a / LONG, zb = .075 - .03 * b / LONG;
		const Paint p = i % 2 == 0 ? Red : Pale;
		const V3 o[] = {{0, a, -za}, {0, b, -zb}, {0, b, zb}, {0, a, za}};
		s.Plate(o, -.025, .025, p);
	}
	for (double x : {-.24, .24}) { s.Beam({x, -.75, 0}, {x, .35, 0}, {1, 0, 0}, .035, .13, Black, .01); s.Beam({x, .33, 0}, {x * .1, .95, 0}, {0, 0, 1}, .10, .03, Black, .008); }
	s.Box({-.26, -1.05, -.17}, {.26, -.70, .17}, Black, .03); // Weight.
	/* Rods that hang below it, so that nobody slips through. */
	for (int i = 0; i < 12; i++) { const double y = 1.0 + i * .46; s.Bar({0, y, -.05}, {0, y, -.62}, .011, .011, 6, i % 2 == 0 ? Pale : Red); }
	s.Bar({0, .95, -.62}, {0, 6.1, -.62}, .013, .013, 6, Pale);
	for (double y : {2.6, 4.6, 6.5}) for (double k : {-1.0, 1.0}) s.Bar({k * .022, y, 0}, {k * .05, y, 0}, .05, .045, 14, Made(Surface::Plain, 0xE8402E, .25));
	s.Box({-.03, LONG - .01, -.045}, {.03, LONG + .05, .045}, Black, .01);
}

void CrossSign(Shape &s)
{
	/* Post with a cross and two lamps, that looks the same from both sides. The lamps are pieces of their own. */
	s.Box({-.25, -.25, -.8}, {.25, .25, .06}, Rubble, .03);
	for (int i = 0; i < 8; i++) s.Bar({0, 0, .05 + i * .42}, {0, 0, .05 + (i + 1) * .42}, .05, .05, 14, i % 2 == 0 ? Red : Pale, i == 7);
	for (double k : {-1.0, 1.0}) {
		const Placed placed(s, s.at.Moved({k * .055, 0, 3.05}).Rolled(k * .62).Turned(k > 0 ? 0 : Pi));
		s.Box({-.012, -.68, -.085}, {.018, .68, .085}, Pale, .006);
		for (int side = 0; side < 2; side++) {
			const Placed face(s, side == 0 ? s.at : s.at.Moved({.006, 0, 0}).Turned(Pi));
			for (double y : {-.60, .60}) s.Box({.015, y - .07, -.075}, {.024, y + .07, .075}, Red, .003);
			s.Box({.015, -.52, -.012}, {.022, .52, .012}, Red, .002);
		}
	}
	s.Box({-.03, -.52, 2.30}, {.03, .52, 2.40}, Black, .01);
	for (double y : {-.36, .36}) {
		s.Bar({-.06, y, 2.35}, {.06, y, 2.35}, .20, .20, 24, Black);
		for (double k : {-1.0, 1.0}) for (int i = 0; i < 10; i++) {
			const double t = Pi * i / 10, u = Pi * (i + 1) / 10, q = .125;
			const V3 a{k * .06, y + q * std::cos(t), 2.35 + q * std::sin(t)}, b{k * .06, y + q * std::cos(u), 2.35 + q * std::sin(u)}, l{k * .16, 0, -.01};
			if (k > 0) { s.Quad(a, a + l, b + l, b, Black); } else { s.Quad(b, b + l, a + l, a, Black); }
		}
	}
}

void Planks(Shape &s)
{
	/* 1 m along x, between and beside the rails. The top is .01 m above the road and .01 m below the rails. */
	Random r(7260);
	const double from[] = {-1.42, -1.13, -.66, -.40, -.13, .14, .41, .83, 1.14}, to[] = {-1.14, -.83, -.41, -.14, .13, .40, .66, 1.13, 1.42};
	for (int i = 0; i < 9; i++) {
		s.Box({-.5, from[i] + .006, -.10}, {.5, to[i] - .006, .01}, Vary(Oak.Times(.8), r, .12), .008);
		for (double x : {-.4, .4}) s.Bar({x, (from[i] + to[i]) / 2, .005}, {x, (from[i] + to[i]) / 2, .015}, .02, .015, 6, Iron);
	}
}

/* ---- Bridges. ---- */

constexpr double RADIUS = 5.2; ///< Of an arch. The middle of its circle lies ARCH_FOOT below the line.

void ArchFace(Shape &s)
{
	/* 12 m of the side, with half a pillar at both ends. x = 0 is the outside. */
	Random r(7300);
	constexpr double HALF = ARCH_SPAN / 2, IN = .5;
	auto arc = [](double y) { return -ARCH_FOOT + std::sqrt(std::max(0.0, RADIUS * RADIUS - y * y)); };
	std::vector<double> cuts{-HALF, HALF};
	for (int i = 0; i <= 28; i++) cuts.push_back(-RADIUS * std::cos(Pi * i / 28));
	std::sort(cuts.begin(), cuts.end());
	for (size_t i = 0; i + 1 < cuts.size(); i++) {
		const double a = cuts[i], b = cuts[i + 1];
		const bool gap = std::abs((a + b) / 2) < RADIUS;
		const double za = gap ? arc(a) : -ARCH_FOOT, zb = gap ? arc(b) : -ARCH_FOOT;
		s.Quad({0, a, za}, {0, b, zb}, {0, b, 0}, {0, a, 0}, Dyed(Mortar));
		s.Quad({-IN, b, zb}, {-IN, a, za}, {-IN, a, 0}, {-IN, b, 0}, Dyed(Rubble).Times(.8));
		if (gap) s.Quad({0, a, za}, {0, b, zb}, {-IN, b, zb}, {-IN, a, za}, Dyed(Rubble).Times(.9));
	}
	/* Rows of stones that end at the arch. */
	constexpr double TALL = .41, RING = .56;
	for (int row = 0; row < 15; row++) {
		const double z0 = -ARCH_FOOT + row * TALL, z1 = z0 + TALL - .018, out = RADIUS + RING * .6, u = z0 + ARCH_FOOT;
		const double hole = u < out ? std::sqrt(out * out - u * u) : 0;
		auto lay = [&](double from, double to) {
			double y = from;
			while (y < to - .03) {
				double end = y + r.In(.45, .95);
				if (to - end < .25) end = to;
				s.Box({-.06, y + .009, z0}, {.025 + r.In(0, .035), end - .009, z1}, Vary(Dyed(r.Chance(.12) ? Limestone : Rubble), r, .13), .03);
				y = end;
			}
		};
		if (hole > 0) { lay(-HALF, -hole); lay(hole, HALF); } else lay(-HALF, HALF);
	}
	constexpr int STONES = 31;
	for (int i = 0; i < STONES; i++) {
		const double t = Pi * (i + .5) / STONES, wide = Pi * RADIUS / STONES / 2 - .008;
		const bool key = i == STONES / 2;
		const Placed placed(s, s.at.Moved({0, 0, -ARCH_FOOT}).Rolled(t - Pi / 2).Moved({0, 0, RADIUS}));
		s.Box({-.10, -wide * (key ? 1.35 : 1), -.012}, {key ? .19 : .105 + (i % 2) * .02, wide * (key ? 1.35 : 1), key ? RING + .20 : RING}, Vary(Limestone, r, .07), .03);
	}
	for (int i = 0; i < 12; i++) s.Box({-.35, -HALF + i + .005, -.34}, {.20, -HALF + i + .995, -.06}, Vary(Limestone, r, .06), .03);
	for (int i = 0; i < 16; i++) { const double y = -HALF + (i + .5) * .75; s.Box({-.02, y - .13, -.56}, {.14, y + .13, -.33}, Vary(Limestone, r, .08), .025); }
	/* A flat pillar above each foot, and some ivy. */
	for (double k : {-1.0, 1.0}) for (int row = 0; row < 14; row++) { const double w = row % 2 == 0 ? .52 : .42, y = k * HALF, z = -ARCH_FOOT + row * TALL; s.Box({-.02, k > 0 ? y - w : y + .002, z}, {.13, k > 0 ? y - .002 : y + w, z + TALL - .014}, Vary(Limestone.Times(.95), r, .07), .025); }
}

void Vault(Shape &s)
{
	/* Below the arch: 12 m along y, and PIER_WIDE across. */
	Random r(7310);
	constexpr int AROUND = 30, ACROSS = 3;
	constexpr double W = PIER_WIDE;
	for (int i = 0; i < AROUND; i++) for (int k = 0; k < ACROSS; k++) {
		const double t = Pi * i / AROUND, u = Pi * (i + 1) / AROUND, shift = (i % 2) * .4, a = k == 0 ? -W / 2 : -W / 2 + (k - .0) * W / ACROSS - shift, b = k == ACROSS - 1 ? W / 2 : -W / 2 + (k + 1) * W / ACROSS - shift;
		const V3 p0{0, -RADIUS * std::cos(t), -ARCH_FOOT + RADIUS * std::sin(t)}, p1{0, -RADIUS * std::cos(u), -ARCH_FOOT + RADIUS * std::sin(u)}, n0 = Norm({0, std::cos(t), -std::sin(t)}), n1 = Norm({0, std::cos(u), -std::sin(u)});
		s.Quad({p0 + V3{a, 0, 0}, p1 + V3{a, 0, 0}, p1 + V3{b, 0, 0}, p0 + V3{b, 0, 0}}, {n0, n1, n1, n0}, Vary(Dyed(Rubble).Times(.95), r, .11));
	}
}

void Pier(Shape &s, bool cap)
{
	/* x across the line. A part of the pillar, 1.6 m thick along the line. */
	Random r(cap ? 7330 : 7320);
	constexpr double W = PIER_WIDE / 2, T = .80;
	if (cap) { s.Box({-W - .001, -T - .16, -.02}, {W + .001, T + .16, .26}, Limestone, .001); for (int i = 0; i < 2; i++) for (double k : {-1.0, 1.0}) s.Box({-W + i * W + .006, k > 0 ? T - .1 : -T - .22, -.22}, {-W + (i + 1) * W - .006, k > 0 ? T + .22 : -T + .1, .10}, Vary(Limestone, r, .06), .03); for (double k : {-1.0, 1.0}) s.Box({k * W - .06, -T - .10, -.22}, {k * W + .06, T + .10, .10}, Vary(Limestone, r, .06), .03); return; }
	s.Box({-W, -T, 0}, {W, T, PIER_TALL}, Dyed(Mortar), .001);
	constexpr int ROWS = 7;
	for (int row = 0; row < ROWS; row++) {
		const double z0 = row * PIER_TALL / ROWS, z1 = z0 + PIER_TALL / ROWS - .016;
		for (double k : {-1.0, 1.0}) {
			double x = -W;
			while (x < W - .02) { double end = x + r.In(.45, .9); if (W - end < .3) end = W; const double out = T + .03 + r.In(0, .03); s.Box({x + .008, std::min(k * (T - .05), k * out), z0}, {end - .008, std::max(k * (T - .05), k * out), z1}, Vary(Dyed(Rubble), r, .13), .03); x = end; }
			double y = -T;
			while (y < T - .02) { double end = y + r.In(.45, .8); if (T - end < .3) end = T; const double out = W + .03 + r.In(0, .03); s.Box({std::min(k * (W - .05), k * out), y + .008, z0}, {std::max(k * (W - .05), k * out), end - .008, z1}, Vary(Dyed(row % 2 == 0 ? Limestone.Times(.95) : Rubble), r, .10), .03); y = end; }
		}
	}
}

void Parapet(Shape &s)
{
	/* 2 m of wall on the edge. Its outside is x = 0, and the line lies at z = 0. */
	Random r(7340);
	s.Box({-.34, -1, -.08}, {-.02, 1, .90}, Dyed(Mortar), .001);
	for (int row = 0; row < 3; row++) for (double k : {0.0, 1.0}) for (double y = -1; y < .98;) {
		double end = y + r.In(.35, .7);
		if (1 - end < .22) end = 1;
		s.Box({k > 0 ? -.05 : -.37, y + .007, -.06 + row * .32}, {k > 0 ? .0 + r.In(0, .02) : -.31, end - .007, .25 + row * .32}, Vary(Dyed(Rubble), r, .12), .025);
		y = end;
	}
	for (int i = 0; i < 2; i++) s.Box({-.44, -1 + i + .005, .89}, {.07, i - .005, 1.07}, Vary(Limestone, r, .06), .035);
}

void ParapetPost(Shape &s)
{
	Random r(7350);
	for (int i = 0; i < 4; i++) s.Box({-.48, -.33, -.10 + i * .32}, {.12, .33, .21 + i * .32}, Vary(Limestone, r, .06), .03);
	s.Box({-.55, -.40, 1.17}, {.19, .40, 1.32}, Limestone, .03);
	for (int side = 0; side < 4; side++) { const Placed placed(s, s.at.Moved({-.18, 0, 1.31}).Turned(side * Pi / 2)); s.Tri({.30, -.30, 0}, {.30, .30, 0}, {0, 0, .16}, Limestone); }
}

void ParapetLamp(Shape &s)
{
	s.Lathe({0, 0, 0}, {{.13, 0}, {.13, .06}, {.07, .12}, {.05, .3}, {.045, 1.2}, {.07, 1.23}, {.07, 1.28}, {.04, 1.32}, {.04, 1.42}}, 14, Made(Surface::Metal, 0x2F4B45, .5));
	Lantern(s, {0, 0, 2.02}, 1.35);
	s.Lathe({0, 0, 1.36}, {{.04, 0}, {.10, .02}, {.06, .05}, {0, .06}}, 12, Made(Surface::Metal, 0x2F4B45, .5));
}

void Girder(Shape &s)
{
	/* 4 m of a steel beam on the side, 1.5 m deep. x = 0 is its outside. */
	constexpr double H = GIRDER_DEEP;
	s.Box({-.14, -2, -H}, {-.10, 2, 0}, Steel, .001);
	for (double z : {-H + .035, -.035}) s.Box({-.30, -2, z - .035}, {.02, 2, z + .035}, Steel, .01);
	for (double z : {-H + .14, -.14}) s.Box({-.11, -2, z - .07}, {-.075, 2, z + .07}, Steel.Times(.95), .006);
	for (int i = 0; i < 4; i++) {
		const double y = -1.5 + i;
		s.Box({-.11, y - .05, -H + .07}, {-.01, y + .05, -.07}, Steel, .01);
		for (double k : {-1.0, 1.0}) for (int j = 0; j < 8; j++) { const double z = -H + .22 + j * .15; s.Bar({-.10, y + k * .10, z}, {-.085, y + k * .10, z}, .018, .012, 6, Steel); }
	}
	for (int i = 0; i < 26; i++) for (double z : {-H + .14, -.14}) { const double y = -2 + (i + .5) * 4 / 26; s.Bar({-.08, y, z}, {-.062, y, z}, .018, .012, 6, Steel); }
}

void Floor(Shape &s)
{
	/* 4 m along y and 4.4 m across, up to z = -.03. Beams below it carry the line. */
	s.Box({-2.2, -2, -.24}, {2.2, 2, -.03}, Rubble.Times(.9), .001);
	for (int i = 0; i < 2; i++) { const double y = -1 + i * 2; s.Box({-2.15, y - .03, -1.05}, {2.15, y + .03, -.24}, Steel.Times(.42), .005); s.Box({-2.15, y - .14, -1.09}, {2.15, y + .14, -1.03}, Steel.Times(.42), .008); }
	for (double x : {-1.1, 0.0, 1.1}) s.Box({x - .02, -2, -.75}, {x + .02, 2, -.24}, Steel.Times(.40), .001);
}

void Railing(Shape &s, bool post)
{
	/* Stands 17 cm inside the edge. */
	if (post) {
		s.Box({-.24, -.07, -.06}, {-.10, .07, 1.12}, Steel, .015);
		s.Box({-.29, -.12, -.06}, {-.05, .12, .05}, Steel, .015);
		s.Lathe({-.17, 0, 1.11}, {{.10, 0}, {.10, .03}, {.05, .06}, {.09, .13}, {.05, .20}, {0, .22}}, 14, Steel);
		return;
	}
	const double x = -.17;
	s.Box({x - .045, -1, .99}, {x + .045, 1, 1.05}, Steel, .015);
	s.Box({x - .025, -1, .80}, {x + .025, 1, .84}, Steel, .008);
	s.Box({x - .025, -1, .06}, {x + .025, 1, .10}, Steel, .008);
	for (int i = 0; i < 12; i++) { const double y = -1 + (i + .5) / 6; s.Bar({x, y, .09}, {x, y, .81}, .012, .012, 6, Steel, false); }
	for (int i = 0; i < 12; i++) { std::vector<V3> ring; const double y = -1 + (i + .5) / 6; for (int j = 0; j <= 12; j++) { const double t = 2 * Pi * j / 12; ring.push_back({x, y + .062 * std::cos(t), .915 + .062 * std::sin(t)}); } s.Tube(ring, .010, .010, 5, Steel); }
	{ const V3 o[] = {{0, 0, .25}, {0, .13, .45}, {0, 0, .65}, {0, -.13, .45}}; const Placed placed(s, s.at.Moved({x, 0, 0})); s.Plate(o, -.022, .022, Steel); s.Bar({-.03, 0, .45}, {.03, 0, .45}, .05, .05, 12, Brass); }
}

} // namespace

void MakeLine(Shape &s, int i)
{
	switch (i) {
		case piece::SIGNAL_POST: SignalPost(s, 6.05); break;
		case piece::SIGNAL_POST_LOW: SignalPost(s, 2.55); break;
		case piece::SIGNAL_LAMP: SignalLamp(s); break;
		case piece::SIGNAL_ARM_PATH: case piece::SIGNAL_ARM_BLOCK: case piece::SIGNAL_ARM_ENTRANCE: case piece::SIGNAL_ARM_EXIT: SignalArm(s, i); break;
		case piece::SIGNAL_MAST: SignalMast(s); break;
		case piece::SIGNAL_MAST_LOW:
			s.Box({-.22, -.22, 0}, {.22, .22, .05}, Black, .015);
			s.Lathe({0, 0, .04}, {{.12, 0}, {.12, .06}, {.075, .10}, {.065, 1.61}, {0, 1.62}}, 18, Zinc);
			s.Box({-.20, -.12, .3}, {-.05, .12, .75}, Zinc.Times(.85), .015);
			break;
		case piece::SIGNAL_HEAD: SignalHead(s); break;
		case piece::SIGNAL_LENS: Lens(s); break;
		case piece::SIGNAL_PLATE: s.Box({-.015, -.17, -.17}, {.0, .17, .17}, Black, .005); s.Box({-.005, -.145, -.145}, {.012, .145, .145}, Made(Surface::Plain, 0xFFFFFF, .5, true), .005); break;
		case piece::SIGNAL_ARROW: {
			s.Box({-.02, -.26, -.26}, {.0, .26, .26}, Made(Surface::Metal, 0x2F6C9C, .5), .008);
			s.Box({-.005, -.045, -.19}, {.010, .045, .06}, Pale, .003);
			const V3 tip[] = {{0, -.14, .04}, {0, .14, .04}, {0, 0, .20}};
			s.Plate(tip, -.004, .011, Pale);
			break;
		}
		case piece::GANTRY: Gantry(s, false); break;
		case piece::GANTRY_LEG: Gantry(s, true); break;
		case piece::DEPOT_SIGN: DepotSign(s); break;
		case piece::WATER_TOWER: WaterTower(s); break;
		case piece::WATER_CRANE: WaterCrane(s); break;
		case piece::GATE_POST: GatePost(s); break;
		case piece::GATE_ARM: GateArm(s); break;
		case piece::CROSS_SIGN: CrossSign(s); break;
		case piece::CROSS_PLANKS: Planks(s); break;
		case piece::ARCH: ArchFace(s); break;
		case piece::ARCH_VAULT: Vault(s); break;
		case piece::PIER: Pier(s, false); break;
		case piece::PIER_CAP: Pier(s, true); break;
		case piece::PARAPET: Parapet(s); break;
		case piece::PARAPET_POST: ParapetPost(s); break;
		case piece::PARAPET_LAMP: ParapetLamp(s); break;
		case piece::GIRDER: Girder(s); break;
		case piece::BRIDGE_FLOOR: Floor(s); break;
		case piece::RAILING: Railing(s, false); break;
		default: Railing(s, true); break;
	}
}

} // namespace rv::art
