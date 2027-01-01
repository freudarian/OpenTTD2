// Riverfold: the aircraft and their parts.
#include "plane_kit.h"

namespace rv::art {

using namespace air;

namespace {

/** Upright fin. `foot` and `head` are its front edges. */
void Fin(Shape &s, V3 foot, double chord0, V3 head, double chord1, double thick, const Paint &paint, const Paint &front, const Paint &tip)
{
	const V3 near = foot + (head - foot) * .90;
	const Slice v[] = {{foot, chord0, thick}, {near, chord0 + (chord1 - chord0) * .90, thick * .6}, {head, chord1, thick * .45}};
	Wing(s, v, {0, 1, 0}, paint, paint, front, tip);
}
void Aerial(Shape &s, V3 at, double high) { s.Beam(at, at + V3{-high * .5, 0, high}, {1, 0, 0}, .22, .025, White, .004); }
void Wire(Shape &s, V3 a, V3 b, double r = .012) { s.Bar(a, b, r, r, 6, Black, false); }
/** Strut with a shape for the wind. */
void Strut(Shape &s, V3 a, V3 b, double wide, const Paint &p) { s.Beam(a, b, {1, 0, 0}, wide, wide * .34, p, wide * .12); }
/** Straps where the flaps slide out below a wing. */
void FlapRails(Shape &s, V3 at, double length, const Paint &p) { for (double k : {1.0, -1.0}) s.Blob({at.x, k * at.y, at.z}, {length / 2, length * .055, length * .075}, 12, p); }
/** Letters and numbers, only as shapes, on the skin. */
void Marks(Shape &s, const Fuselage &f, double x, double a, double size)
{
	const double turn = size / f.tall;
	for (int i = 0; i < 5; i++) {
		const double x0 = x - i * size * .95, w = size * .30;
		if (i == 1) { f.Patch(s, x0 - w, a - turn * .06, x0 + w, a - turn * .06, x0 + w, a + turn * .06, x0 - w, a + turn * .06, .014, Black); continue; }
		f.Patch(s, x0 - w, a - turn * .5, x0 - w * .4, a - turn * .5, x0 - w * .4, a + turn * .5, x0 - w, a + turn * .5, .014, Black);
		if (i != 3) f.Patch(s, x0 + w * .4, a - turn * .5, x0 + w, a - turn * .5, x0 + w, a + turn * .5, x0 + w * .4, a + turn * .5, .014, Black);
		if (i != 0) f.Patch(s, x0 - w * .4, a + turn * .30, x0 + w * .4, a + turn * .30, x0 + w * .4, a + turn * .5, x0 - w * .4, a + turn * .5, .014, Black);
		if (i != 4) f.Patch(s, x0 - w * .4, a - turn * .5, x0 + w * .4, a - turn * .5, x0 + w * .4, a - turn * .30, x0 - w * .4, a - turn * .30, .014, Black);
	}
}
void TipLamps(Shape &s, const PlanePlan &p, double r = .09)
{
	Lamp(s, p.tip, r, 0xE8402E); Lamp(s, {p.tip.x, -p.tip.y, p.tip.z}, r, 0x3FBF62); Lamp(s, p.tail, r * .9, 0xFFF2D0);
	s.Blob({0, 0, p.beacon}, {r * 1.4, r * 1.2, r * 1.5}, 12, Made(Surface::Lamp, 0xE8402E, .3));
}
/** A room inside, open at the front or below. */
void Room(Shape &s, V3 low, V3 high, bool front, double open_to)
{
	const Paint wall = Made(Surface::Metal, 0xDAD3BF, .6), floor = Made(Surface::Metal, 0x8C9296, .5);
	const V3 a = low, b = high;
	const double f = open_to;
	s.Quad({f, a.y, a.z}, {b.x, a.y, a.z}, {b.x, b.y, a.z}, {f, b.y, a.z}, floor);
	s.Quad({a.x, a.y, b.z}, {a.x, b.y, b.z}, {b.x, b.y, b.z}, {b.x, a.y, b.z}, wall);
	s.Quad({a.x, a.y, a.z}, {a.x, a.y, b.z}, {b.x, a.y, b.z}, {b.x, a.y, a.z}, wall);
	s.Quad({a.x, b.y, a.z}, {b.x, b.y, a.z}, {b.x, b.y, b.z}, {a.x, b.y, b.z}, wall);
	s.Quad({a.x, a.y, a.z}, {a.x, b.y, a.z}, {a.x, b.y, b.z}, {a.x, a.y, b.z}, wall);
	if (!front) s.Quad({b.x, a.y, a.z}, {b.x, a.y, b.z}, {b.x, b.y, b.z}, {b.x, b.y, a.z}, wall);
	for (double x = a.x + 1; x < b.x - .2; x += 1.6) { for (double y : {a.y + .05, b.y - .05}) s.Box({x - .06, y - .05, a.z}, {x + .06, y + .05, b.z}, White, .01); s.Box({x + .5, -.35, b.z - .09}, {x + 1.1, .35, b.z - .02}, colour::Light, .01); }
	/* Goods on rollers. */
	const Paint box[] = {Made(Surface::Wood, 0xC08D58, .8), Made(Surface::Metal, 0x5E93A8, .5), Made(Surface::Metal, 0xD9A441, .5)};
	int i = 0;
	const double half = (b.y - a.y) * .36, tall = std::min(2.6, (b.z - a.z) * .68);
	for (double x = f + (front ? 1.0 : .6); x + 2.2 < b.x - (front ? 1.2 : .3); x += 2.7, i++) { s.Box({x, -half, a.z + .14}, {x + 2.3, half, a.z + tall * (i % 2 ? .82 : 1)}, box[i % 3], .05); s.Box({x - .05, -half - .06, a.z + .04}, {x + 2.35, half + .06, a.z + .13}, Silver, .01); for (double q : {.65, 1.65}) s.Box({x + q - .05, -half - .02, a.z + .13}, {x + q + .05, half + .02, a.z + tall * (i % 2 ? .82 : 1) + .02}, Black, .008); }
}

void Dandelion(Shape &s)
{
	const PlanePlan &p = PlanOf(Plane::Dandelion);
	Fuselage f; f.length = 11.6; f.wide = .74; f.tall = .86; f.z = 2.28; f.nose = 3.0; f.tail = 7.8; f.droop = 0; f.lift = .30; f.blunt = .40; f.end = .12; f.cut = 4.55; f.closed = true;
	f.Skin(s, {-.42, -.22}, [](int part, double) { return part == 1 ? Second(Cream) : Livery; });
	Nacelle(s, {5.62, 0, 2.25}, .80, 1.6, Livery, true);
	for (double k : {1.0, -1.0}) { const V3 v[] = {{5.0, k * .45, 1.62}, {4.4, k * .62, 1.45}, {3.2, k * .66, 1.38}}; s.Tube(v, .07, .07, 10, Made(Surface::Metal, 0x7A5A48, .5)); }
	f.Windows(s, .3, 2.6, .85, .42, .25, .24, Cream); f.Door(s, -1.2, 1.78, .72, 1.05, Cream, 1);
	/* The pilot sits behind, in the open. */
	const V3 seat = f.P(-2.55, Pi / 2);
	{ const Placed c(s, s.at.Moved({-2.55, 0, seat.z - .02}).Tipped(-.05)); s.Lathe({0, 0, 0}, {{.44, -.04}, {.50, .02}, {.46, .08}, {.38, .06}, {.36, -.02}}, 24, Made(Surface::Cloth, 0x6E4630, .8)); s.Lathe({0, 0, 0}, {{.37, .012}, {0, .012}}, 24, Dark); s.Blob({-.02, 0, .10}, {.20, .27, .22}, 16, Made(Surface::Cloth, 0x7A5236, .85)); s.Blob({0, 0, .42}, {.155, .145, .18}, 16, Made(Surface::Plain, 0xE8B48E, .8)); s.Blob({-.03, 0, .47}, {.17, .16, .17}, 16, Made(Surface::Cloth, 0x5A3826, .8)); for (double k : {1.0, -1.0}) s.Blob({.125, k * .065, .45}, {.04, .05, .045}, 10, colour::Glass); const V3 scarf[] = {{-.08, 0, .28}, {-.40, .08, .33}, {-.75, .02, .26}, {-1.05, .10, .32}}; s.Tube(scarf, .07, .03, 8, Made(Surface::Cloth, 0xF6E9C9, .9)); s.Beam({.42, 0, .02}, {.56, 0, .34}, {0, 1, 0}, .52, .02, colour::Glass, .006); }
	/* Two wings, one above the other. */
	const double low = 1.62, high = 3.78;
	BothWings(s, {{{2.1, .05, low}, 1.7, .22}, {{2.0, 5.4, low + .22}, 1.62, .20}, {{1.8, 6.1, low + .25}, 1.25, .14}, {{1.45, 6.4, low + .26}, .7, .08}}, Cloth, Cloth, Livery, Livery);
	BothWings(s, {{{2.7, .05, high}, 1.8, .22}, {{2.6, 6.3, high + .16}, 1.72, .20}, {{2.4, 7.1, high + .18}, 1.35, .14}, {{2.0, 7.42, high + .19}, .75, .08}}, Cloth, Cloth, Livery, Livery);
	for (double k : {1.0, -1.0}) {
		for (double y : {2.7, 5.2}) { const double zl = low + .04 * y + .08, zh = high + .025 * y - .08; Strut(s, {1.75, k * y, zl}, {2.35, k * y, zh}, .16, Livery); Strut(s, {.85, k * y, zl}, {1.45, k * y, zh}, .16, Livery); }
		for (double x : {1.7, .9}) { Wire(s, {x, k * .7, low + .1}, {x + .6, k * 2.7, high - .02}); Wire(s, {x + .5, k * .5, high - .05}, {x, k * 2.7, low + .2}); Wire(s, {x, k * 2.7, low + .2}, {x + .6, k * 5.2, high + .05}); Wire(s, {x + .6, k * 2.7, high}, {x, k * 5.2, low + .3}); }
		Strut(s, {2.0, k * .55, 2.95}, {2.35, k * .75, high - .06}, .12, Livery); Strut(s, {1.1, k * .55, 2.95}, {1.45, k * .75, high - .06}, .12, Livery);
		/* Legs, with a line between the wheels. */
		s.Bar({2.6, k * .55, 1.62}, {1.9, k * 1.25, .42}, .055, .05, 10, Livery); s.Bar({1.2, k * .55, 1.62}, {1.9, k * 1.25, .42}, .055, .05, 10, Livery);
		s.Blob({2.62, k * 2.7, high + .0}, {.10, .13, .13}, 12, Silver);
	}
	s.Bar({1.9, -1.25, .42}, {1.9, 1.25, .42}, .05, .05, 10, Black);
	/* Tail. */
	BothWings(s, {{{-4.05, .05, 2.62}, 1.55, .12}, {{-4.25, 1.9, 2.62}, 1.25, .10}, {{-4.45, 2.35, 2.62}, .8, .06}}, Cloth, Cloth, Livery, Livery);
	Fin(s, {-4.1, 0, 2.55}, 1.65, {-4.75, 0, 3.98}, .95, .13, Livery, Livery, Cream);
	for (double k : {1.0, -1.0}) Wire(s, {-4.9, 0, 3.7}, {-4.8, k * 1.9, 2.66});
	Emblem(s, {-4.95, 0, 3.30}, .34, .055);
	s.Bar({-5.0, 0, 2.3}, {-5.35, 0, 1.36}, .05, .045, 10, Black); { const Placed w(s, AlongY(s.at.Moved({-5.38, 0, 1.23}))); s.Lathe({0, 0, -.06}, {{0, 0}, {.12, 0}, {.17, .03}, {.17, .09}, {.12, .12}, {0, .12}}, 18, Rubber); }
	TipLamps(s, p, .06);
}

void Lapwing(Shape &s)
{
	const PlanePlan &p = PlanOf(Plane::Lapwing);
	Fuselage f; f.length = 18.6; f.wide = 1.12; f.tall = 1.36; f.z = 2.75; f.nose = 2.6; f.tail = 9.6; f.droop = .35; f.lift = .42; f.blunt = .55; f.end = .10; f.cut = 8.35; f.closed = true;
	f.Skin(s, {-.16, .02}, [](int part, double) { return part == 1 ? Livery : Silver; });
	/* Ridges in the metal, all along. */
	for (double a : {-1.15, -.95, -.75, -.55, -.35, .88, 1.06, 1.24, 1.42}) for (double k : {1.0, -1.0}) { std::vector<V3> v; const double b = k > 0 ? a : Pi - a; for (int i = 0; i <= 12; i++) { const double x = -7.6 + i * 1.22; v.push_back(f.P(x, b) + f.Out(x, b) * .004); } s.Tube(v, .022, .022, 6, Silver); }
	Nacelle(s, {9.2, 0, 2.55}, .86, 1.8, Livery, true);
	f.Windows(s, -2.6, 4.4, 1.12, .34, .36, .30, White); f.Door(s, -3.6, 1.60, .85, 1.65, Livery, 1);
	f.Cockpit(s, 7.55, 1.05, White);
	Marks(s, f, -5.0, .12, .46);
	const double z = 4.16;
	BothWings(s, {{{4.4, .05, z}, 3.7, .52}, {{4.2, 3.9, z + .06}, 3.5, .48}, {{3.3, 10.9, z + .16}, 2.3, .28}, {{2.9, 12.1, z + .19}, 1.4, .16}, {{2.55, 12.42, z + .2}, .8, .08}}, Silver, Silver, Silver, Livery);
	for (double k : {1.0, -1.0}) {
		Nacelle(s, {5.1, k * 3.9, 2.35}, .84, 3.2, Silver, true);
		for (double x : {4.1, 2.9}) { Strut(s, {x, k * 3.9, 2.9}, {x - .2, k * 3.9, z - .08}, .16, Silver); Strut(s, {x, k * 3.55, 2.6}, {x - .5, k * 1.0, 3.55}, .14, Silver); }
		Strut(s, {3.3, k * 1.05, 2.0}, {2.7, k * 7.4, z - .10}, .20, Silver);
		s.Bar({3.2, k * 3.9, 2.0}, {3.2, k * 3.9, .62}, .09, .08, 12, Black); s.Bar({3.2, k * 3.9, .75}, {2.3, k * 1.0, 1.75}, .06, .06, 10, Silver);
		const V3 pipe[] = {{4.5, k * 4.4, 2.0}, {3.4, k * 4.55, 1.85}, {2.2, k * 4.4, 1.85}}; s.Tube(pipe, .08, .08, 10, Made(Surface::Metal, 0x7A5A48, .5));
	}
	BothWings(s, {{{-6.5, .05, 3.62}, 2.1, .22}, {{-7.1, 3.6, 3.66}, 1.5, .15}, {{-7.5, 4.2, 3.67}, .8, .08}}, Silver, Silver, Silver, Livery);
	Fin(s, {-5.7, 0, 3.55}, 3.1, {-7.7, 0, 5.72}, 1.45, .22, Livery, Livery, Trim);
	Emblem(s, {-7.75, 0, 4.72}, .46, .09);
	s.Bar({-8.0, 0, 2.7}, {-8.4, 0, 1.45}, .07, .06, 10, Black); { const Placed w(s, AlongY(s.at.Moved({-8.42, 0, 1.31}))); s.Lathe({0, 0, -.08}, {{0, 0}, {.15, 0}, {.21, .04}, {.21, .12}, {.15, .16}, {0, .16}}, 18, Rubber); }
	Wire(s, {5.6, 0, 4.9}, {-7.4, 0, 5.7}); s.Bar({5.6, 0, 3.9}, {5.6, 0, 4.92}, .03, .02, 8, Black);
	TipLamps(s, p, .07);
}

void Curlew(Shape &s)
{
	const PlanePlan &p = PlanOf(Plane::Curlew);
	Fuselage f; f.length = 24; f.wide = 1.42; f.tall = 1.52; f.z = 3.12; f.nose = 3.6; f.tail = 11; f.droop = .30; f.lift = .50; f.blunt = .47; f.end = .07;
	f.Skin(s, {-.12, .05, .62}, [](int part, double x) { return part == 1 ? Livery : part == 3 ? Trim : part == 0 && x > 11.0 ? Black : Silver; });
	f.Windows(s, -4.9, 6.0, 1.36, .34, .38, .34, White); f.Door(s, -6.4, 2.22, .95, 1.75, White, 1); f.Door(s, -6.4, 2.22, .9, 1.6, Silver, -1);
	f.Cockpit(s, 10.65, 1.1, Silver);
	Marks(s, f, -7.6, .20, .42);
	BothWings(s, {{{4.3, .05, 2.25}, 5.0, .72}, {{4.0, 4.6, 2.55}, 4.4, .60}, {{1.9, 13.6, 3.42}, 2.1, .26}, {{1.5, 14.6, 3.52}, 1.3, .15}, {{1.1, 14.92, 3.55}, .7, .07}}, Silver, Silver, Silver, Livery);
	for (double k : {1.0, -1.0}) {
		Nacelle(s, {6.5, k * 4.6, 3.0}, .92, 6.6, Silver, true);
		{ const Placed c(s, FaceForward(s.at.Moved({6.5, k * 4.6, 3.0}))); s.Lathe({0, 0, 0}, {{.985, -.62}, {.995, -.60}, {.985, -.35}, {.965, -.30}}, 32, Livery); }
		for (double y : {.5, -.5}) s.Bar({4.6, k * 4.6 + y, 2.30}, {3.7, k * 4.6 + y * 1.1, 2.18}, .09, .10, 12, Made(Surface::Metal, 0x7A5A48, .5));
		/* A fin on each end of the tail. */
		const V3 foot{-9.6, k * 4.45, 3.35}, head{-10.5, k * 4.45, 5.7};
		Fin(s, foot, 2.15, head, 1.15, .20, Livery, Livery, Trim); Fin(s, foot, 2.15, {-10.2, k * 4.45, 2.65}, 1.3, .20, Livery, Livery, Trim);
		Emblem(s, {-10.95, k * 4.45, 4.45}, .44, .085);
	}
	BothWings(s, {{{-9.0, .05, 3.95}, 2.7, .28}, {{-9.6, 4.5, 3.95}, 2.0, .20}}, Silver, Silver, Silver, Silver);
	Fin(s, {-7.6, 0, 4.2}, 4.0, {-10.0, 0, 7.6}, 1.7, .30, Livery, Livery, Trim); Emblem(s, {-10.0, 0, 5.9}, .60, .12);
	Aerial(s, {4.0, 0, 4.60}, .45); Aerial(s, {-1.5, 0, 4.60}, .35);
	TipLamps(s, p, .08);
}

/** Paint on the body of an aircraft. */
Painting OnBody(const Fuselage &f, double step)
{
	Painting p; p.step = step; p.lift = .013;
	p.on = [&f](double x, double z, double k, V3 *out) { double a = f.AngleAt(x, z); if (k < 0) a = Pi - a; *out = f.Out(x, a); return f.P(x, a); };
	return p;
}
/** Seam between two plates of the skin, from one angle to another. */
void Seam(Shape &s, const Fuselage &f, double x, double a0, double a1, double half, const Paint &paint, double lift = .008)
{
	const int n = std::max(1, static_cast<int>((a1 - a0) / .6));
	for (int i = 0; i < n; i++) { const double p = a0 + (a1 - a0) * i / n, q = a0 + (a1 - a0) * (i + 1) / n; f.Patch(s, x + half, p, x - half, p, x - half, q, x + half, q, lift, paint); }
}

void Stork(Shape &s)
{
	const PlanePlan &p = PlanOf(Plane::Stork);
	Fuselage f; f.length = 32; f.wide = 1.98; f.tall = 2.06; f.z = 3.68; f.nose = 3.5; f.tail = 10.6; f.droop = .34; f.lift = .80; f.blunt = .44; f.end = .10;
	const double edge = -Pi / 2 + .66;
	f.hole = [](int part, double x) { return part == 0 && x < -5.4 && x > -12.83; };
	const Paint bill = Made(Surface::Metal, 0xE8963A, .4);
	f.Skin(s, {edge, -.30, -.10, .55}, [&](int part, double x) { return x > 15.05 ? bill : part <= 1 ? Belly : part == 2 ? Livery : Trim; }); // A nose like its bill.
	/* The hold. Its walls go down to the edges of the gap. */
	const double y = f.P(0, edge).y - .02, floor = f.P(0, edge).z + .02, top = 4.6;
	Room(s, {-5.4, -y, floor}, {8.0, y, top}, false, -5.4);
	const Paint wall = Made(Surface::Metal, 0xDAD3BF, .6);
	for (int i = 0; i < 14; i++) { const double x0 = -5.4 - i * .53, x1 = x0 - .53; const V3 a = f.P(x0, edge), b = f.P(x1, edge); const double t = std::max(top, 0.0);
		s.Quad(a, {a.x, y, t}, {b.x, y, t}, b, wall); s.Quad({a.x, -a.y, a.z}, {b.x, -b.y, b.z}, {b.x, -y, t}, {a.x, -y, t}, wall); s.Quad({a.x, -y, t}, {b.x, -y, t}, {b.x, y, t}, {a.x, y, t}, wall); }
	{ const V3 e = f.P(-12.82, edge); s.Quad({e.x, -e.y, e.z}, {e.x, e.y, e.z}, {e.x, y, top}, {e.x, -y, top}, wall); }
	f.Windows(s, 2.5, 8.0, 1.7, .22, .30, .30, White); f.Door(s, 9.4, 2.35, .95, 1.75, White, 1);
	f.Cockpit(s, 14.65, 1.3, White); f.Window(s, 13.6, -.35, .45, .22, White);
	Marks(s, f, -2.5, .26, .62);
	{
		/* A stork with a parcel, seams, a red line beside the propellers, and small doors. */
		const Painting side = OnBody(f, .35);
		side.Stork(s, {-8.2, 4.35, 0}, 2.5, Livery, bill, Black);
		for (double x : {12.3, 10.4, 3.6, .6, -2.0}) Seam(s, f, x, -.95, 1.2, .012, White.Times(.72));
		for (double x : {-6.0, -10.4, -12.4}) Seam(s, f, x, -.25, 1.2, .012, White.Times(.72));
		Seam(s, f, 6.55, -.95, .9, .055, Made(Surface::Metal, 0xC23B2C, .5), .011);
		const V3 thin[] = {{13.2, 3.05, .01}, {10, 3.00, .035}, {0, 3.00, .035}, {-5.0, 3.05, .035}, {-9.0, 3.75, .02}, {-12, 4.45, .004}}; side.Line(s, thin, Livery);
		for (double x : {11.4, 8.2}) { const V3 lid[] = {{x - .32, 2.62, .16}, {x + .32, 2.62, .16}}; side.Line(s, lid, Belly.Times(.82)); side.Spot(s, {x + .2, 2.62, 0}, .035, .035, Dark, 0, 8); }
	}
	/* The wing lies on its back, with a fairing. */
	s.Blob({1.2, 0, 5.55}, {5.6, 1.35, .62}, 28, White);
	BothWings(s, {{{4.6, .05, 5.86}, 5.2, .74}, {{4.4, 6.0, 5.88}, 4.9, .68}, {{3.0, 18.6, 5.9}, 2.5, .30}, {{2.7, 19.5, 5.9}, 1.7, .18}, {{2.2, 19.9, 5.9}, .9, .08}}, White, Belly, Silver, Livery);
	for (double k : {1.0, -1.0}) for (double u : {5.4, 10.6}) {
		const double x = u < 8 ? 7.2 : 6.6;
		Nacelle(s, {x, k * u, 5.3}, .66, 5.6, White, false);
		{ const Placed c(s, FaceForward(s.at.Moved({x, k * u, 5.3}))); s.Lathe({0, 0, 0}, {{.668, -1.55}, {.678, -1.5}, {.678, -1.05}, {.660, -1.0}}, 28, Livery); }
		s.Blob({x - .30, k * u, 4.80}, {.42, .27, .20}, 16, Dark); s.Bar({x - 4.6, k * u + k * .32, 5.1}, {x - 5.4, k * u + k * .42, 5.06}, .16, .17, 12, Black);
	}
	/* Pods for the wheels. */
	for (double k : {1.0, -1.0}) { s.Blob({1.4, k * 1.98, 2.30}, {4.1, .82, .86}, 28, Belly); s.Blob({5.2, k * 2.05, 2.30}, {.30, .25, .25}, 14, colour::Light); }
	Fin(s, {-9.4, 0, 5.4}, 6.2, {-13.0, 0, 10.7}, 2.6, .42, Livery, Livery, Trim); Fin(s, {-5.6, 0, 5.35}, 4.2, {-10.2, 0, 6.8}, 1.0, .20, Livery, Livery, Livery);
	Emblem(s, {-13.3, 0, 8.3}, .95, .19);
	BothWings(s, {{{-11.9, .05, 5.65}, 3.5, .36}, {{-12.9, 6.9, 5.75}, 2.0, .20}, {{-13.3, 7.5, 5.76}, 1.0, .10}}, White, Belly, Silver, Livery);
	Aerial(s, {8.2, 0, 5.68}, .5); Aerial(s, {-3.6, 0, 5.70}, .4);
	TipLamps(s, p, .10);
}
void StorkRamp(Shape &s)
{
	/* The same piece of the skin that is open in the body, seen from its hinge. */
	const V3 hinge{-5.4, 0, 1.62};
	Fuselage f; f.length = 32; f.wide = 1.98; f.tall = 2.06; f.z = 3.68; f.nose = 3.5; f.tail = 10.6; f.droop = .34; f.lift = .80; f.blunt = .44; f.end = .10;
	constexpr int N = 28, M = 8;
	const Placed at(s, s.at.Moved(-hinge));
	auto on = [&](int i, int j, V3 *n) { const double x = -5.42 - 7.38 * i / N, a = -Pi / 2 + .65 * (2.0 * j / M - 1); *n = f.Out(x, a); return f.P(x, a) - V3{0, 0, .005}; };
	for (int i = 0; i < N; i++) for (int j = 0; j < M; j++) { V3 n[4]; const V3 a = on(i, j, n), b = on(i + 1, j, n + 1), c = on(i + 1, j + 1, n + 2), d = on(i, j + 1, n + 3); Facing(s, a, b, c, d, n[0], n[1], n[2], n[3], Belly); }
	/* Floor on top, and its edges. */
	auto up = [&](int i, int k) { V3 n; const V3 v = on(i, k > 0 ? M : 0, &n); return V3{v.x, v.y, v.z + .06}; };
	const Paint floor = Made(Surface::Metal, 0x8C9296, .5);
	for (int i = 0; i < N; i++) {
		V3 n; const V3 z{0, 0, 1};
		Facing(s, up(i, -1), up(i + 1, -1), up(i + 1, 1), up(i, 1), z, z, z, z, floor);
		for (int k : {-1, 1}) { const V3 o{0, double(k), 0}; Facing(s, on(i, k > 0 ? M : 0, &n), on(i + 1, k > 0 ? M : 0, &n), up(i + 1, k), up(i, k), o, o, o, o, Livery); }
	}
	for (int i = 1; i < N; i += 2) { const V3 a = up(i, -1), b = up(i, 1); s.Beam(a + V3{0, .1, .0}, b + V3{0, -.1, .0}, {1, 0, 0}, .07, .05, Black, .008); }
}

void Goldfinch(Shape &s)
{
	const PlanePlan &p = PlanOf(Plane::Goldfinch);
	Fuselage f; f.length = 30; f.wide = 1.42; f.tall = 1.48; f.z = 3.08; f.nose = 3.5; f.tail = 10; f.droop = .32; f.lift = .55; f.blunt = .47; f.end = .07;
	f.Skin(s, {-.42, .04, .20, .62}, [](int part, double) { return part == 0 ? Belly : part == 2 || part == 4 ? Livery : Trim; });
	f.Windows(s, -4.4, 8.6, 1.02, .40, .25, .25, Silver); f.Door(s, 10.0, 2.42, .85, 1.75, White, 1); f.Door(s, 10.0, 2.42, .75, 1.4, White, -1);
	f.Cockpit(s, 13.7, 1.0, White);
	Marks(s, f, -7.2, -.15, .42);
	BothWings(s, {{{3.6, .05, 2.05}, 6.8, .78}, {{1.9, 3.6, 2.28}, 5.0, .55}, {{-3.9, 12.6, 2.98}, 2.2, .24}, {{-4.6, 13.2, 3.03}, 1.4, .13}, {{-5.1, 13.42, 3.05}, .8, .06}}, Silver, Belly, Silver, Livery);
	FlapRails(s, {-2.8, 5.0, 2.22}, 1.9, White); FlapRails(s, {-4.0, 8.2, 2.50}, 1.5, White);
	for (const Jet &j : p.jets) { JetEngine(s, j, White, Silver); const double k = j.at.y > 0 ? 1 : -1; const Slice v[] = {{{j.at.x - .7, k * 1.0, j.at.z - .1}, 2.8, .32}, {{j.at.x - .7, k * 2.0, j.at.z}, 2.8, .32}}; Wing(s, v, {0, 0, 1}, White, White, Silver, White); }
	Fin(s, {-8.6, 0, 4.2}, 5.2, {-12.0, 0, 8.55}, 2.9, .34, Livery, Livery, Livery); Emblem(s, {-12.0, 0, 6.6}, .80, .16);
	BothWings(s, {{{-11.6, .05, 8.62}, 2.9, .26}, {{-13.0, 4.5, 8.72}, 1.5, .15}, {{-13.4, 4.9, 8.73}, .8, .07}}, White, White, Silver, Livery); s.Blob({-12.9, 0, 8.62}, {1.8, .20, .22}, 16, White);
	Aerial(s, {4.0, 0, 4.52}, .4);
	TipLamps(s, p, .09);
}

void Swan(Shape &s)
{
	const PlanePlan &p = PlanOf(Plane::Swan);
	Fuselage f; f.length = 46; f.wide = 1.85; f.tall = 1.94; f.z = 4.02; f.nose = 4.6; f.tail = 14; f.droop = .32; f.lift = .58; f.blunt = .48; f.end = .06;
	f.Skin(s, {-.36, -.02, .12, .30, .50}, [](int part, double x) { return part == 0 ? Silver : part == 2 || part == 4 ? Livery : x > 21.9 ? Black : Trim; });
	f.Windows(s, -13.6, 15.4, .92, .40, .20, .24, Silver); f.Door(s, 17.0, 3.55, .95, 1.85, White, 1); f.Door(s, -14.6, 3.6, .85, 1.7, White, 1); f.Door(s, 17.0, 3.55, .8, 1.5, White, -1); f.Door(s, -14.6, 3.6, .8, 1.5, White, -1);
	f.Cockpit(s, 21.15, 1.2, White);
	Marks(s, f, -16.2, .16, .46);
	BothWings(s, {{{9.6, .05, 2.75}, 12.0, 1.25}, {{4.9, 6.4, 3.25}, 7.0, .80}, {{-7.0, 20.3, 4.75}, 2.7, .30}, {{-7.9, 21.1, 4.84}, 1.8, .16}, {{-8.7, 21.42, 4.88}, 1.0, .07}}, Silver, Belly, Silver, Livery);
	s.Blob({2.6, 0, 2.62}, {8.0, 2.05, .95}, 28, Silver);
	for (double u : {4.2, 10.0, 15.6}) FlapRails(s, {(u < 6 ? -2.2 : -2.9) - (u > 6 ? (u - 6.4) * .52 : 0), u, 2.72 + u * .095}, 2.6, Belly);
	for (const Jet &j : p.jets) { JetEngine(s, j, Silver, White); Pylon(s, j, std::abs(j.at.y) < 10 ? 3.45 : 4.0, 2.7, White); }
	Fin(s, {-13.6, 0, 5.6}, 7.6, {-19.8, 0, 12.6}, 2.7, .46, Livery, Livery, Trim); Emblem(s, {-18.4, 0, 9.1}, 1.15, .23);
	s.Bar({-20.6, 0, 12.45}, {-18.9, 0, 12.5}, .07, .02, 10, Silver);
	BothWings(s, {{{-16.4, .05, 5.0}, 4.9, .44}, {{-20.0, 7.3, 5.7}, 1.9, .20}, {{-20.6, 7.8, 5.75}, 1.1, .08}}, Silver, Belly, Silver, Livery);
	Aerial(s, {7.0, 0, 5.94}, .5); Aerial(s, {-4.0, 0, 5.94}, .5);
	TipLamps(s, p, .11);
}

void Arrowtail(Shape &s)
{
	const PlanePlan &p = PlanOf(Plane::Arrowtail);
	Fuselage f; f.length = 60; f.wide = 1.42; f.tall = 1.56; f.z = 5.0; f.nose = 13; f.tail = 17; f.droop = .55; f.lift = .25; f.blunt = .80; f.end = .03;
	f.Skin(s, {-.12, .04}, [](int part, double x) { return x > 28.4 ? Black : part == 1 ? Livery : Trim; });
	f.Windows(s, -14.0, 15.4, .84, .30, .14, .17, Silver); f.Door(s, 17.4, 4.45, .8, 1.6, White, 1); f.Door(s, -4.0, 4.7, .8, 1.35, White, 1); f.Door(s, 17.4, 4.45, .8, 1.45, White, -1);
	f.Cockpit(s, 22.6, 1.7, White);
	/* One long wing that bends like the edge of a bell. */
	const double z = 4.15;
	BothWings(s, {{{15.6, .05, z + .1}, 38.0, 1.0}, {{12.4, 1.5, z + .1}, 34.8, .95}, {{5.4, 2.6, z + .08}, 27.6, .85}, {{-2.8, 4.6, z + .05}, 19.2, .66}, {{-9.8, 7.8, z}, 12.0, .46}, {{-15.6, 10.8, z - .03}, 6.0, .28}, {{-18.6, 12.4, z - .04}, 3.0, .16}, {{-20.0, 12.9, z - .04}, 1.5, .07}}, White, White, White, Livery);
	for (double k : {1.0, -1.0}) {
		const Slice c[] = {{{21.8, k * .9, 5.55}, 2.7, .20}, {{19.9, k * 3.4, 5.75}, 1.3, .12}, {{19.4, k * 3.8, 5.78}, .7, .05}}; Wing(s, c, {0, 0, 1}, White, White, Livery, Livery);
		s.Box({-18.4, k * 5.35 - 1.72, z - .62}, {-10.6, k * 5.35 + 1.72, z - .10}, White, .10);
	}
	for (const Jet &j : p.jets) JetEngine(s, j, White, Black);
	Fin(s, {-12.6, 0, 6.2}, 13.4, {-24.0, 0, 11.9}, 3.4, .52, Livery, Livery, Trim); Emblem(s, {-21.5, 0, 8.5}, 1.05, .25);
	Aerial(s, {8.0, 0, 6.55}, .4);
	TipLamps(s, p, .11);
	s.Bar({29.9, 0, 4.16}, {30.0 - .02, 0, 4.16}, .03, .02, 6, Silver);
}

void Wren(Shape &s)
{
	const PlanePlan &p = PlanOf(Plane::Wren);
	Fuselage f; f.length = 38; f.wide = 1.92; f.tall = 2.02; f.z = 3.84; f.nose = 4.6; f.tail = 12.5; f.droop = .30; f.lift = .62; f.blunt = .5; f.end = .07;
	/* Its tail is painted with a slope. */
	f.Skin(s, {-.62, -.30, 0, .25, .55, .85}, [](int part, double x) { return x < -9.2 - part * .55 ? Livery : part == 0 ? Livery : Trim; });
	f.Windows(s, -9.0, 11.6, .80, .30, .17, .23, Silver); f.Door(s, 13.2, 3.25, .95, 1.9, White, 1); f.Door(s, -10.6, 3.3, .85, 1.75, White, 1); f.Door(s, 13.2, 3.25, .85, 1.6, White, -1); f.Door(s, -10.6, 3.3, .85, 1.6, White, -1);
	f.Cockpit(s, 17.1, 1.3, White);
	Marks(s, f, -5.6, -.22, .5);
	BothWings(s, {{{8.0, .05, 2.45}, 9.6, 1.15}, {{4.2, 5.6, 2.95}, 5.2, .66}, {{-4.0, 16.2, 3.95}, 1.9, .24}}, Silver, Belly, Silver, Silver);
	for (double k : {1.0, -1.0}) { const Slice v[] = {{{-4.0, k * 16.18, 3.95}, 1.9, .22}, {{-4.5, k * 16.45, 4.25}, 1.6, .17}, {{-5.3, k * 16.68, 5.2}, 1.0, .10}, {{-5.9, k * 16.8, 5.9}, .5, .05}}; Wing(s, v, Norm({0, -k, .35}), Livery, Livery, Livery, Livery); }
	s.Blob({3.0, 0, 2.55}, {6.2, 2.1, 1.0}, 28, White);
	for (double u : {3.6, 8.2, 11.6}) FlapRails(s, {(u < 5 ? -1.6 : -1.7 - (u - 5.6) * .42), u, 2.50 + u * .088}, 2.1, White);
	for (const Jet &j : p.jets) { JetEngine(s, j, Livery, Silver); Pylon(s, j, 2.95, 2.6, White); }
	Fin(s, {-10.6, 0, 5.4}, 7.0, {-16.4, 0, 11.6}, 2.4, .42, Livery, Livery, Trim); Emblem(s, {-15.1, 0, 8.4}, 1.05, .20);
	BothWings(s, {{{-13.6, .05, 5.0}, 4.0, .38}, {{-16.4, 6.0, 5.45}, 1.6, .17}, {{-16.9, 6.4, 5.48}, .9, .07}}, White, White, Silver, Livery);
	Aerial(s, {6.0, 0, 5.84}, .45); s.Blob({-2.6, 0, 5.86}, {1.5, .40, .28}, 18, White);
	TipLamps(s, p, .11);
}

void Oriole(Shape &s)
{
	const PlanePlan &p = PlanOf(Plane::Oriole);
	Fuselage f; f.length = 62; f.wide = 2.92; f.tall = 3.02; f.z = 5.56; f.nose = 7.2; f.tail = 21; f.droop = .32; f.lift = .52; f.blunt = .5; f.end = .06;
	f.Skin(s, {-.42, -.06, .10, .17, .42}, [](int part, double x) { return part == 0 ? Silver : part == 2 || part == 4 ? Livery : x < -20 ? Livery : Trim; });
	f.Windows(s, -16.6, 20.0, .82, .30, .18, .25, Silver);
	for (double x : {21.8, 7.6, -5.4, -17.8}) { f.Door(s, x, 4.95, 1.05, 2.0, White, 1); f.Door(s, x, 4.95, 1.05, 2.0, White, -1); }
	f.Door(s, 14.0, 2.95, 2.4, 1.5, Silver, -1); f.Door(s, -12.0, 3.1, 2.2, 1.4, Silver, -1);
	f.Cockpit(s, 28.2, 1.7, White);
	Marks(s, f, 3.4, -.24, .85);
	BothWings(s, {{{15.0, .05, 3.55}, 18.0, 1.95}, {{8.2, 9.0, 4.35}, 10.0, 1.15}, {{-8.2, 27.4, 6.5}, 3.6, .40}, {{-9.2, 28.4, 6.6}, 2.4, .22}, {{-10.2, 28.85, 6.65}, 1.3, .09}}, Silver, Belly, Silver, Livery);
	s.Blob({4.6, 0, 3.45}, {11.5, 3.2, 1.35}, 32, White);
	for (double u : {6.0, 13.0, 18.0, 23.0}) FlapRails(s, {(u < 9 ? -1.9 : -2.2 - (u - 9) * .53), u, 3.55 + u * .102}, 3.4, White);
	for (const Jet &j : p.jets) { JetEngine(s, j, j.at.y == 0 ? White : Livery, Silver); if (j.at.y != 0) Pylon(s, j, 4.55, 4.0, White); }
	/* The third engine lies on the back, below the fin. */
	{ const Slice v[] = {{{-16.2, 0, 7.4}, 12.5, 1.7}, {{-17.6, 0, 8.8}, 10.5, 1.5}}; Wing(s, v, {0, 1, 0}, White, White, White, White); }
	Fin(s, {-17.8, 0, 10.7}, 8.6, {-25.0, 0, 16.6}, 3.7, .60, Livery, Livery, Trim); Emblem(s, {-23.2, 0, 13.4}, 1.35, .30);
	BothWings(s, {{{-20.4, .05, 6.6}, 6.6, .70}, {{-25.4, 10.2, 7.6}, 2.7, .28}, {{-26.2, 10.8, 7.66}, 1.6, .11}}, White, White, Silver, Livery);
	Aerial(s, {10.0, 0, 8.55}, .6); Aerial(s, {-7.0, 0, 8.55}, .6);
	TipLamps(s, p, .14);
}

Fuselage MastodonBody()
{
	Fuselage f; f.length = 66; f.wide = 3.12; f.tall = 3.22; f.z = 5.22; f.nose = 8.4; f.tail = 21; f.droop = .24; f.lift = .52; f.blunt = .45; f.end = .06;
	f.hump0 = 1; f.hump1 = 23.2; f.hump = .52;
	return f;
}
Paint MastodonPaint(int part, double) { return part == 0 ? Silver : part == 2 ? Livery : Trim; }
void Mastodon(Shape &s)
{
	const PlanePlan &p = PlanOf(Plane::Mastodon);
	Fuselage f = MastodonBody(); f.cut = 24;
	f.Skin(s, {-.40, -.22, .02}, MastodonPaint);
	/* An open front with a hold behind it. */
	const V3 low{4.0, -2.05, 3.35}, high{24.0, 2.05, 7.1};
	Room(s, low, high, true, 4.0);
	{ constexpr int N = 64; auto in = [&](double a) { const double c = std::cos(a), q = std::sin(a), k = 1 / std::max(std::abs(c) / 2.05, std::abs(q) / 1.875); return V3{24, c * k, 5.225 + q * k}; }; auto dir = [&](int i) { return std::atan2(std::sin(2 * Pi * i / N + .001) * 1.875, std::cos(2 * Pi * i / N + .001) * 2.05); };
		for (int i = 0; i < N; i++) { const double a = dir(i), b = dir(i + 1); const V3 n{1, 0, 0}; Facing(s, f.P(24 - 1e-6, a), f.P(24 - 1e-6, b), in(b), in(a), n, n, n, n, Made(Surface::Metal, 0xE8B23A, .5)); } }
	/* Upper floor. */
	{ std::vector<double> xs; for (int i = 0; i < 8; i++) xs.push_back(6.6 + i * 1.15); for (double x : xs) f.Window(s, x, f.AngleAt(x, 8.9), .18, .24, Silver); }
	f.Cockpit(s, 21.7, 1.35, White);
	f.Door(s, 17.5, 4.95, 1.05, 2.0, White, 1); f.Door(s, -20.0, 5.0, 1.0, 1.9, White, 1); f.Door(s, -12.0, 4.3, 3.6, 2.9, White, 1); f.Door(s, 17.5, 4.95, 1.05, 2.0, White, -1); f.Door(s, 9.0, 2.9, 2.4, 1.5, Silver, -1);
	Marks(s, f, 1.0, .32, 1.3);
	{
		/* Two tusks along its cheeks with an eye above them, seams, and red lines beside the engines. */
		const Painting side = OnBody(f, .5);
		const Paint gold = Made(Surface::Metal, 0xE8B23A, .4), ivory = Made(Surface::Metal, 0xF3E3BE, .4);
		std::vector<V3> edge, tusk;
		for (int i = 0; i <= 20; i++) { const double t = i / 20.0, x = 16.8 + 6.7 * t, z = 3.36 + 4.4 * (t - .56) * (t - .56), half = .30 * std::pow(1 - t, .7); if (t < .97) tusk.push_back({x + .08, z, half + .004}); edge.push_back({x, z, half + .09 * (1 - .8 * t)}); }
		side.Line(s, edge, gold);
		Painting over = side; over.lift = .022; over.Line(s, tusk, ivory);
		for (double x : {16.0, 11.6, 5.2, -3.4, -8.6, -15.4, -23.0}) Seam(s, f, x, -1.0, 1.35, .018, White.Times(.72));
		for (double x : {7.9, .6}) Seam(s, f, x, -.7, .30, .075, Made(Surface::Metal, 0xC23B2C, .5), .012);
		const V3 thin[] = {{12.2, 4.30, .05}, {4, 4.30, .055}, {-10, 4.30, .055}, {-14, 4.34, .05}, {-24, 5.35, .02}}; side.Line(s, thin, gold);
		for (double x : {-5.6, -6.7, -16.8, -17.9}) f.Window(s, x, f.AngleAt(x, 6.0), .18, .24, Silver);
	}
	BothWings(s, {{{16.0, .05, 3.55}, 19.5, 2.1}, {{8.8, 9.2, 4.45}, 11.0, 1.25}, {{-10.4, 28.2, 6.95}, 3.8, .42}, {{-11.6, 29.3, 7.08}, 2.6, .24}, {{-12.7, 29.85, 7.14}, 1.4, .10}}, Silver, Belly, Silver, Livery);
	s.Blob({4.2, 0, 3.15}, {12.5, 3.5, 1.30}, 32, Silver);
	for (double u : {6.4, 14.6, 17.4, 24.0}) FlapRails(s, {(u < 9 ? -2.3 : -2.7 - (u - 9) * .56), u, 3.60 + u * .11}, 3.6, White);
	for (const Jet &j : p.jets) { JetEngine(s, j, White, Silver); Pylon(s, j, std::abs(j.at.y) < 15 ? 4.75 : 5.95, 4.2, White); }
	Fin(s, {-17.6, 0, 7.8}, 11.4, {-27.4, 0, 17.6}, 4.1, .68, Livery, Livery, Trim); Emblem(s, {-25.0, 0, 12.6}, 1.75, .34);
	BothWings(s, {{{-21.6, .05, 6.4}, 7.0, .74}, {{-27.2, 10.8, 7.7}, 2.8, .30}, {{-28.0, 11.4, 7.76}, 1.7, .11}}, White, White, Silver, Livery);
	TipLamps(s, p, .15);
}
void MastodonNose(Shape &s)
{
	const Placed at(s, s.at.Moved({-24.0, 0, -8.6}));
	Fuselage f = MastodonBody(); f.from = 24.0;
	f.Skin(s, {-.40, -.22, .02}, [](int part, double x) { return x > 32.0 ? Black : MastodonPaint(part, x); });
	/* Inside, a dish with ribs that one sees when it is open. */
	constexpr int N = 48, M = 6;
	const Paint inside = Made(Surface::Metal, 0xDAD3BF, .6), rim = Made(Surface::Metal, 0xE8B23A, .5);
	const V3 m = {24, 0, f.P(24, 0).z};
	auto on = [&](int i, int j) { const double a = 2 * Pi * i / N, u = j / double(M); const V3 v = f.P(24.0, a); const double k = .90 * std::cos(u * Pi / 2); return V3{24.0 + 5.2 * std::sin(u * Pi / 2), (v.y - m.y) * k, m.z + (v.z - m.z) * k}; };
	for (int i = 0; i < N; i++) {
		const V3 n{-1, 0, 0};
		Facing(s, f.P(24.0, 2 * Pi * i / N), f.P(24.0, 2 * Pi * (i + 1) / N), on(i + 1, 0), on(i, 0), n, n, n, n, rim);
		for (int j = 0; j < M; j++) { auto in = [&](int a, int b) { const V3 v = on(a, b) - m; return Norm({-v.x * .4 - .05, -v.y, -v.z}); }; Facing(s, on(i, j), on(i + 1, j), on(i + 1, j + 1), on(i, j + 1), in(i, j), in(i + 1, j), in(i + 1, j + 1), in(i, j + 1), inside); }
	}
}

void Bumblebee(Shape &s)
{
	const PlanePlan &p = PlanOf(Plane::Bumblebee);
	/* A round window with a frame, a tank behind it, and a tail of thin bars. */
	s.Blob({1.35, 0, 1.62}, {1.18, .86, .92}, 40, Made(Surface::Glass, 0x55727C, .08));
	for (double k : {-1.0, 0.0, 1.0}) { std::vector<V3> v; for (int i = 0; i <= 20; i++) { const double a = -1.0 + 3.5 * i / 20, w = std::cos(k * .62); v.push_back({1.35 + 1.20 * w * std::cos(a), k * .52, 1.62 + .945 * w * std::sin(a)}); } s.Tube(v, .032, .032, 8, Livery); }
	s.Box({.25, -.78, .74}, {2.0, .78, .98}, Livery, .06); s.Blob({.25, 0, 1.35}, {.60, .74, .62}, 28, Livery);
	for (double k : {1.0, -1.0}) { s.Bar({-.35, k * .62, 2.30}, {-1.15, k * .62, 2.30}, .30, .30, 20, Livery); for (double x : {-.35, -1.15}) s.Blob({x, k * .62, 2.30}, {.14, .30, .30}, 20, Livery); s.Bar({-.70, k * .62, 2.30}, {-.80, k * .62, 2.30}, .312, .312, 20, White, false); }
	s.Box({-1.15, -.42, 1.10}, {-.15, .42, 1.75}, Black, .06); for (int i = 0; i < 5; i++) for (double k : {1.0, -1.0}) s.Box({-1.05 + i * .19, k * .42 - .05, 1.18}, {-.96 + i * .19, k * .42 + .05, 1.68}, Silver, .008);
	s.Bar({.5, 0, 1.9}, {.5, 0, 3.46}, .075, .06, 14, Silver); s.Lathe({.5, 0, 2.55}, {{.0, 0}, {.24, .04}, {.24, .14}, {.0, .20}}, 20, Black);
	/* Tail, with three long bars. */
	auto beam = [&](int i, double t) { const double w = 1 - t * .72; const V3 c{-.9 - t * 4.15, 0, 1.70 + t * .62}; return c + (i == 0 ? V3{0, 0, .42 * w} : V3{0, (i == 1 ? .40 : -.40) * w, -.32 * w}); };
	for (int i = 0; i < 3; i++) s.Bar(beam(i, 0), beam(i, 1), .040, .032, 10, Livery);
	for (int q = 0; q < 8; q++) for (int i = 0; i < 3; i++) { const int j = (i + 1) % 3; s.Bar(beam(i, q / 8.0), beam(j, (q + 1) / 8.0), .018, .018, 6, Livery, false); s.Bar(beam(i, (q + 1) / 8.0), beam(j, (q + 1) / 8.0), .018, .018, 6, Livery, false); }
	s.Blob({-5.0, 0, 2.40}, {.22, .13, .15}, 16, Black); s.Bar({-4.95, 0, 2.4}, {-4.95, -.32, 2.4}, .05, .04, 10, Silver);
	Fin(s, {-4.0, 0, 1.96}, .75, {-4.35, 0, 1.40}, .45, .05, Livery, Livery, Trim); BothWings(s, {{{-3.3, .05, 2.05}, .55, .05}, {{-3.35, .85, 2.05}, .42, .04}}, Livery, Livery, White, White);
	/* Skids. */
	for (double k : {1.0, -1.0}) {
		const V3 skid[] = {{2.55, k * 1.05, .40}, {2.30, k * 1.05, .13}, {1.9, k * 1.05, .05}, {-1.3, k * 1.05, .05}}; s.Tube(skid, .05, .05, 10, Silver);
		for (double x : {1.75, -.35}) { const V3 leg[] = {{x, 0, .86}, {x, k * .55, .74}, {x, k * .95, .30}, {x, k * 1.05, .06}}; s.Tube(leg, .045, .045, 10, Silver); }
	}
	Lamp(s, {2.1, 0, .70}, .09, 0xFFF2D0); TipLamps(s, p, .05);
}

void Hoverfly(Shape &s)
{
	const PlanePlan &p = PlanOf(Plane::Hoverfly);
	const V3 shift{-1.6, 0, 0};
	Fuselage f; f.length = 14.4; f.wide = 1.28; f.tall = 1.38; f.z = 2.12; f.nose = 3.0; f.tail = 7.4; f.droop = .28; f.lift = .85; f.blunt = .55; f.end = .16;
	{
		const Placed m(s, s.at.Moved(shift));
		f.Skin(s, {-.55, -.12, .02, .16}, [](int part, double) { return part == 0 ? Belly : part == 2 || part == 4 ? Livery : Trim; });
		f.Windows(s, .3, 3.0, .95, .38, .32, .28, Black); f.Door(s, 4.2, 1.15, .95, 1.45, White, 1); f.Door(s, 4.2, 1.15, .95, 1.45, White, -1);
		f.Cockpit(s, 6.55, 1.0, White); f.Window(s, 6.6, -.55, .28, .16, Black);
	}
	/* Engines on its back. */
	s.Blob({.3, 0, 3.62}, {2.9, .82, .62}, 32, Livery);
	for (double k : {1.0, -1.0}) { const Placed c(s, FaceForward(s.at.Moved({2.5, k * .42, 3.62}))); s.Lathe({0, 0, 0}, {{.30, -.8}, {.33, -.2}, {.30, 0}, {.23, -.02}, {.23, -.2}}, 20, Silver); s.Lathe({0, 0, 0}, {{.23, -.15}, {0, -.15}}, 20, Dark); }
	for (double k : {1.0, -1.0}) s.Bar({-1.6, k * .52, 3.72}, {-2.3, k * .82, 3.80}, .20, .21, 16, Black);
	s.Lathe({1.0, 0, 4.0}, {{.34, 0}, {.22, .30}, {.16, .40}, {.14, .68}}, 20, Black);
	/* Tail, with a fin that leans back. */
	Fin(s, {-7.0, 0, 3.0}, 1.75, {-8.05, 0, 4.95}, .95, .22, Livery, Livery, Trim); Emblem(s, {-7.9, 0, 3.75}, .36, .09);
	s.Bar({-8.15, 0, 4.4}, {-8.15, -.50, 4.4}, .09, .06, 12, Silver);
	BothWings(s, {{{-6.0, .05, 3.0}, 1.0, .10}, {{-6.2, 1.7, 3.0}, .7, .07}, {{-6.35, 1.95, 3.0}, .4, .04}}, White, White, Livery, Livery);
	/* Small wings for the wheels. */
	for (double k : {1.0, -1.0}) { const Slice v[] = {{{.2, k * 1.0, 1.75}, 1.9, .30}, {{-.3, k * 1.62, 1.62}, 1.2, .20}}; Wing(s, v, {0, 0, 1}, Livery, Livery, Livery, Livery); }
	/* Winch over the door. */
	s.Bar({2.5, .9, 3.35}, {2.5, 1.75, 3.45}, .06, .05, 10, Black); s.Blob({2.5, 1.6, 3.38}, {.18, .14, .14}, 14, Made(Surface::Metal, 0xE8B23A, .5));
	TipLamps(s, p, .07);
}

void Prop(Shape &s, int blades)
{
	/* One metre from its middle to the tips. */
	const Paint blade = blades == 2 ? Made(Surface::Wood, 0x9A5F34, .5) : Black, tip = Made(Surface::Metal, 0xF2C230, .5);
	for (int i = 0; i < blades; i++) Blade(s, 2 * Pi * i / blades + .3, .06, 1, blades == 4 ? .19 : blades > 4 ? .15 : .17, .035, 1.15, .30, blade, tip);
	const Placed p(s, FaceForward(s.at)); s.Lathe({0, 0, 0}, {{0, -.10}, {.13, -.10}, {.14, -.02}, {.12, .08}, {.07, .16}, {0, .20}}, 24, blades == 2 ? Silver : Livery);
}
void Rotor(Shape &s, int blades)
{
	/* The same around z. It hangs a little. */
	const Placed p(s, s.at.Tipped(-Pi / 2));
	for (int i = 0; i < blades; i++) { Blade(s, 2 * Pi * i / blades, .05, 1, blades == 2 ? .058 : .052, .009, .10, .05, Black, Made(Surface::Metal, 0xF2C230, .5)); const double a = 2 * Pi * i / blades; const V3 d{0, std::cos(a), std::sin(a)}; s.Bar(d * .01, d * .13, .014, .011, 10, Silver); }
	s.Bar({-.012, 0, 0}, {.018, 0, 0}, .030, .022, 18, Black);
}

void Wheel(Shape &s, V3 at, double r, double w)
{
	const Placed p(s, AlongY(s.at.Moved(at)));
	s.Lathe({0, 0, 0}, {{r * .56, -w * .42}, {r * .86, -w * .5}, {r * .97, -w * .36}, {r, -w * .15}, {r, w * .15}, {r * .97, w * .36}, {r * .86, w * .5}, {r * .56, w * .42}}, 28, Rubber);
	s.Lathe({0, 0, 0}, {{0, -w * .30}, {r * .20, -w * .34}, {r * .34, -w * .24}, {r * .56, -w * .42}}, 24, Silver);
	s.Lathe({0, 0, 0}, {{r * .56, w * .42}, {r * .34, w * .24}, {r * .20, w * .34}, {0, w * .30}}, 24, Silver);
}
void Gear(Shape &s, int wheels, bool low)
{
	/* From the ground to its hinge at z = 2.6, or 2.05 where it ends inside a low wing. */
	const double r = .50;
	const bool large = wheels > 2; const double far = wheels == 6 ? 1.08 : .56;
	for (double x : wheels == 6 ? std::vector<double>{far, 0, -far} : large ? std::vector<double>{far, -far} : std::vector<double>{0}) { for (double y : {.30, -.30}) Wheel(s, {x, y, r}, r, .32); s.Bar({x, -.36, r}, {x, .36, r}, .07, .07, 12, Silver); }
	if (large) s.Bar({-far - .1, 0, r}, {far + .1, 0, r}, .09, .09, 12, Silver);
	s.Bar({0, 0, r}, {0, 0, 1.55}, .07, .07, 14, Made(Surface::Metal, 0xE4E7E8, .15)); s.Bar({0, 0, low ? 1.15 : 1.35}, {0, 0, low ? 2.05 : 2.62}, .115, .125, 16, White);
	s.Beam({.10, 0, .62}, {.36, 0, 1.0}, {0, 1, 0}, .12, .04, Silver, .008); s.Beam({.36, 0, 1.0}, {.10, 0, 1.46}, {0, 1, 0}, .12, .04, Silver, .008);
	if (low) s.Bar({0, 0, 1.45}, {.5, 0, 1.96}, .05, .05, 10, White); else s.Bar({0, 0, 1.7}, {-.75, 0, 2.55}, .05, .05, 10, White);
}

} // namespace

void MakePlane(Shape &s, int index)
{
	switch (index) {
		case piece::DANDELION: Dandelion(s); break;
		case piece::LAPWING: Lapwing(s); break;
		case piece::CURLEW: Curlew(s); break;
		case piece::STORK: Stork(s); break;
		case piece::GOLDFINCH: Goldfinch(s); break;
		case piece::SWAN: Swan(s); break;
		case piece::ARROWTAIL: Arrowtail(s); break;
		case piece::WREN: Wren(s); break;
		case piece::ORIOLE: Oriole(s); break;
		case piece::MASTODON: Mastodon(s); break;
		case piece::BUMBLEBEE: Bumblebee(s); break;
		case piece::HOVERFLY: Hoverfly(s); break;
		case piece::PROP_TWO: Prop(s, 2); break;
		case piece::PROP_THREE: Prop(s, 3); break;
		case piece::PROP_FOUR: Prop(s, 4); break;
		case piece::ROTOR_TWO: Rotor(s, 2); break;
		case piece::ROTOR_FOUR: Rotor(s, 4); break;
		case piece::GEAR_TWO: Gear(s, 2, false); break;
		case piece::GEAR_FOUR: Gear(s, 4, false); break;
		case piece::GEAR_TWO_LOW: Gear(s, 2, true); break;
		case piece::GEAR_FOUR_LOW: Gear(s, 4, true); break;
		case piece::GEAR_SIX: Gear(s, 6, true); break;
		case piece::PROP_SIX: Prop(s, 6); break;
		case piece::PROP_EIGHT: Prop(s, 8); break;
		case piece::ROTOR_FIVE: Rotor(s, 5); break;
		case piece::STORK_RAMP: StorkRamp(s); break;
		case piece::MASTODON_NOSE: MastodonNose(s); break;
		default: MakePlaneNew(s, index); break;
	}
}

} // namespace rv::art
