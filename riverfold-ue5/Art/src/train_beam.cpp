// Riverfold: monorail trains. x points forward, y to the left, and the beam reaches up to z = .40.
#include "sleek.h"

namespace rv::art {

namespace {

using namespace sleek;
constexpr double TRACK = .52;

void Tyre(Shape &s)
{
	/* Two fat tyres on one axle, around y. */
	const Placed placed(s, AlongY(s.at));
	for (double k : {-1.0, 1.0}) {
		const Placed one(s, s.at.Moved({0, 0, k * .165}));
		s.Lathe({0, 0, -.12}, {{.20, 0}, {.34, .005}, {.39, .035}, {.40, .07}, {.40, .17}, {.39, .205}, {.34, .235}, {.20, .24}}, 32, vehicle::Rubber);
		for (double z : {-.125, .10}) { s.Lathe({0, 0, z}, {{0, 0}, {.19, 0}, {.23, .008}, {.23, .017}, {.19, .025}, {0, .025}}, 24, Silver); for (int i = 0; i < 6; i++) { const double t = i * Pi / 3; s.Lathe({.12 * std::cos(t), .12 * std::sin(t), z - .008}, {{0, 0}, {.02, 0}, {.02, .041}, {0, .041}}, 6, Grey); } }
		for (int i = 0; i < 28; i++) { const double t = 2 * Pi * i / 28; s.Bar({.399 * std::cos(t), .399 * std::sin(t), -.09}, {.399 * std::cos(t + .06), .399 * std::sin(t + .06), .09}, .007, .007, 4, Coal, false); }
	}
	s.Bar({0, 0, -.36}, {0, 0, .36}, .06, .06, 12, Grey);
}
void Bogie(Shape &s)
{
	/* Holds the beam between small tyres that lie on their side. */
	for (double k : {-1.0, 1.0}) {
		s.Box({-1.70, std::min(k * .42, k * .54), .72}, {1.70, std::max(k * .42, k * .54), .98}, Coal, .03);
		s.Box({-.45, std::min(k * .40, k * .62), .52}, {.45, std::max(k * .40, k * .62), 1.06}, Coal.Times(1.4), .04);
		for (double x : {-1.35, 1.35}) {
			s.Box({x - .09, std::min(k * .54, k * .70), .28}, {x + .09, std::max(k * .54, k * .70), .92}, Coal.Times(1.4), .02);
			s.Lathe({x, k * .60, .10}, {{0, 0}, {.12, 0}, {.20, .01}, {.24, .04}, {.24, .16}, {.20, .19}, {.12, .20}, {0, .20}}, 26, vehicle::Rubber);
			s.Lathe({x, k * .60, .085}, {{0, 0}, {.12, 0}, {.12, .235}, {0, .235}}, 16, Silver);
		}
		s.Box({-1.0, std::min(k * .42, k * .52), .18}, {-.7, std::max(k * .42, k * .52), .28}, Copper, .01); // Takes the current from the side of the beam.
		s.Beam({-.85, k * .47, .26}, {-.70, k * .48, .74}, {1, 0, 0}, .05, .05, Grey, .008);
		for (double x : {-.6, .6}) s.Lathe({x, k * .48, .98}, {{.13, 0}, {.15, .04}, {.12, .07}, {.15, .10}, {.12, .13}, {0, .13}}, 16, vehicle::Rubber);
	}
	for (double x : {-1.62, 1.62}) s.Box({x - .07, -.50, .86}, {x + .07, .50, 1.0}, Coal, .02);
}

/** What all coaches and engines for the beam share: a dark place for the beam, and flaps before the wheels. */
void Lower(Shape &s, const Fuselage &f, double pivot, const Paint &flap, double front = 0)
{
	const double a0 = f.AngleAt(0, .34), a1 = f.AngleAt(0, 1.0);
	for (double x : {-pivot, front > 0 ? front : pivot}) {
		f.Patch(s, x - 1.75, a0, x + 1.75, a0, x + 1.65, a1, x - 1.65, a1, .008, Coal);
		f.Patch(s, x - 1.70, a0 + .015, x + 1.70, a0 + .015, x + 1.60, a1 - .012, x - 1.60, a1 - .012, .015, flap);
		for (double e : {-1.3, 1.3}) f.Patch(s, x + e - .10, a1 - .10, x + e + .10, a1 - .10, x + e + .10, a1 - .06, x + e - .10, a1 - .06, .024, Silver);
	}
	/* Below the nose it is open for the beam. */
	const double tip = f.length / 2;
	if (f.nose > .1) Strip(s, f, tip - f.nose * .95, tip - .10, -Pi / 2, -Pi / 2 + .36, .006, Night);
}

void Heron(Shape &s)
{
	/* Long beak, a dark line behind the eye, and feathers on its breast. */
	constexpr double L = 18.6;
	const Fuselage f = Smooth(L, .13, 3.84, 1.45, 4.6, .56, .50, 3.4);
	const double line = f.AngleAt(0, 1.72);
	f.Skin(s, {f.AngleAt(0, 1.05), line}, [](int part, double) { return part == 0 ? Livery.Times(.72) : part == 1 ? Livery : Snow; });
	EndWall(s, f, f.from, false, Snow, TRACK);
	Lower(s, f, 6.2, Livery.Times(.62), 5.6);
	Band(s, f, f.from + .02, L / 2 - 1.2, 1.67, 1.75, .012, Brass);
	f.Cockpit(s, L / 2 - 2.35, 1.35, Coal);
	Sweep(s, f, 2.6, 5.1, 2.94, 3.02, 2.60, 2.98, .016, Coal);
	Sweep(s, f, 2.0, 4.6, 3.24, 3.27, 2.86, 2.96, .014, Livery); // Two long feathers.
	Sweep(s, f, 2.75, 4.2, 2.72, 2.75, 2.66, 2.76, .014, Livery);
	NoseLamps(s, f, L / 2 - .95, -.10, .75, .16);
	SideDoor(s, f, 1.95, 1.22, .74, 1.86, Snow);
	for (int i = 0; i < 4; i++) { const double x = -8.1 + i * 2.35; Fence(s, f, x, x + 1.75, 2.10, 2.86, 6, Silver); }
	for (int i = 0; i < 9; i++) { const double a = f.AngleAt(4.4, 1.28) - .02 * (i % 2); f.Patch(s, 4.55 + i * .34, a, 4.67 + i * .34, a + .01, 4.52 + i * .34, a + .15, 4.44 + i * .34, a + .14, .014, Snow); }
	for (double x : {-6.2, -3.2, -.2}) Cooler(s, x, 3.82, 1.15, .70, Snow.Times(.86));
	for (double y : {-.7, .7}) s.Box({-7.8, y - .02, 3.62}, {2.6, y + .02, 3.80}, Silver, .008);
}

void Buffalo(Shape &s)
{
	/* Broad shoulders, two horns and a heavy head. */
	constexpr double END = 9.7, BACK = -9.45;
	Hull b;
	b.levels = {{.14, 8.55, BACK, 1.34, .30}, {.55, 9.05, BACK, 1.44, .36}, {1.55, 9.30, BACK, 1.47, .42}, {2.10, 9.20, BACK, 1.46, .44}, {2.95, 8.35, BACK, 1.42, .50}};
	b.Top(.62, 1.05, 9, 1.0);
	b.Skin(s, [](double z) { return z > 3.0 ? Grey : z < .62 ? Coal : Livery; });
	/* Hump behind the head. */
	Hull h;
	h.levels = {{2.60, 6.9, .6, 1.44, .5}, {3.10, 6.6, .9, 1.38, .5}};
	h.Top(.78, 1.1, 9, 1.0);
	h.Skin(s, [](double z) { return z > 3.55 ? Livery.Times(.8) : Livery; });
	b.Band(s, .60, .68, .014, Ivory); b.Band(s, 1.50, 1.56, .012, Ivory);
	b.End(s, true, -.95, .95, .16, 3.1, .05, .012, Night);
	b.End(s, false, -TRACK, TRACK, .15, .50, .04, .012, Night);
	for (double k : {-1.0, 1.0}) {
		b.EndWindow(s, false, k > 0 ? .05 : -1.20, k > 0 ? 1.20 : -.05, 2.20, 2.86, .12, Coal);
		b.Side(s, k, 6.95, 7.75, .95, 2.95, .10, .012, Coal); b.Side(s, k, 7.0, 7.70, 1.0, 2.90, .08, .020, Livery.Times(.92)); b.Side(s, k, 7.12, 7.58, 2.16, 2.78, .08, .028, Glass);
		b.Window(s, k, 8.05, 8.55, 2.20, 2.78, .10, Coal);
		/* Horns that hold the lamps. */
		const V3 horn[] = {{8.05, k * .95, 3.16}, {8.25, k * 1.22, 3.22}, {8.55, k * 1.30, 3.38}, {8.85, k * 1.20, 3.58}, {9.0, k * 1.02, 3.72}};
		s.Tube(horn, .13, .03, 12, Ivory);
		{ const V3 at = b.P(b.OnEnd(k * .86, 1.86, false), 1.86, k); RoundLamp(s, at + V3{.02, 0, 0}, .17, .16, Chrome, Light); }
		b.End(s, false, k > 0 ? .66 : -1.06, k > 0 ? 1.06 : -.66, 1.18, 1.34, .06, .016, Red);
		b.Side(s, k, -8.9, 6.2, 1.05, 1.40, .04, .010, Livery.Times(.72));
		for (int i = 0; i < 5; i++) { const double x = -8.6 + i * 1.95; b.Side(s, k, x, x + 1.55, 1.78, 2.82, .06, .010, Coal); for (int j = 0; j < 6; j++) b.Side(s, k, x + .06, x + 1.49, 1.85 + j * .16, 1.94 + j * .16, .02, .026, Livery.Times(.88)); }
		for (double x : {-6.5, 6.5}) { b.Side(s, k, x - 1.8, x + 1.8, .16, .52, .05, .010, Coal.Times(1.5)); for (int i = 0; i < 5; i++) s.Bar({x - 1.44 + i * .72, k * 1.38, .34}, {x - 1.44 + i * .72, k * 1.455, .34}, .05, .04, 10, Silver); }
		const V3 grip[] = {{6.80, k * 1.44, 1.2}, {6.80, k * 1.482, 1.25}, {6.80, k * 1.482, 2.6}, {6.80, k * 1.44, 2.65}}; s.Tube(grip, .014, .014, 7, Chrome);
	}
	/* A cow with two calves on both sides, and coolers on the hump. */
	{
		const Painting side = PaintingOn(b, .35);
		side.Bison(s, {4.55, 2.21, 0}, 1.45, Ivory); side.Bison(s, {2.92, 1.99, 0}, .80, Ivory); side.Bison(s, {1.78, 1.93, 0}, .62, Ivory);
		const V3 ground[] = {{1.25, 1.69, .012}, {2.4, 1.67, .022}, {4.6, 1.68, .024}, {6.4, 1.70, .010}}; side.Line(s, ground, Brass);
		for (double k : {-1.0, 1.0}) {
			for (double x : {-6.7, -2.8, 1.12, 6.62}) b.Side(s, k, x - .012, x + .012, .70, 2.9, 0, .009, Livery.Times(.70));
			for (int i = 0; i < 26; i++) { const double x = -9.0 + i * .60; const V3 at = b.P(b.OnSide(x, .82), .82, k); s.Blob(at, {.022, .014, .022}, 6, Silver); }
			for (int j = 0; j < 4; j++) h.Side(s, k, 1.7, 5.9, 2.70 + j * .10, 2.75 + j * .10, .02, .014, Coal);
			const V3 rail[] = {{-8.9, k * .98, 3.42}, {-8.8, k * 1.02, 3.60}, {.1, k * 1.02, 3.60}, {.2, k * .98, 3.42}}; s.Tube(rail, .018, .018, 7, Ivory);
			for (double x : {-6.6, -4.4, -2.2}) s.Bar({x, k * 1.02, 3.40}, {x, k * 1.02, 3.60}, .014, .014, 6, Ivory);
		}
	}
	/* Curls on its forehead, in brass. */
	for (double y : {-.36, 0.0, .36}) { const V3 at = b.P(0, 1.88, 1); std::vector<V3> curl; for (int i = 0; i <= 14; i++) { const double t = i * .45, r = .16 - i * .009; curl.push_back({at.x + .015, y + r * std::cos(t), 1.88 + r * std::sin(t)}); } s.Tube(curl, .016, .012, 6, Brass); }
	for (double x : {-7.6, -5.2, -2.8}) Cooler(s, x, 3.58, 1.0, .82, Grey.Times(1.2));
	s.Box({BACK - .16, -.12, .96}, {BACK + .02, .12, 1.12}, Grey, .02); s.Box({-END, -.20, .92}, {-END + .14, .20, 1.16}, Coal, .03);
	s.Box({9.2, -.14, .70}, {END - .12, .14, .88}, Coal, .03); s.Box({END - .16, -.20, .68}, {END, .20, .92}, Coal, .03);
	for (double y : {-1.0, 1.0}) s.Box({BACK - .025, y - .13, 1.30}, {BACK + .01, y + .13, 1.42}, Red, .01);
}

void Damselfly(Shape &s)
{
	/* Slim, with rings along its tail and wings of glass. */
	constexpr double L = 19.8;
	const Fuselage f = Smooth(L, .13, 3.78, 1.44, 2.6, .46, .35, 3.4);
	f.Skin(s, {f.AngleAt(0, .95), f.AngleAt(0, 1.62), f.AngleAt(0, 3.25)}, [](int part, double) { return part == 0 ? Coal : part == 1 ? Livery : part == 2 ? Snow : Livery; });
	EndWall(s, f, f.from, true, Snow, TRACK);
	Lower(s, f, 6.6, Livery.Times(.6));
	Row(s, f, -8.7, 6.35, 2.02, 2.96, 1.55, .62, Coal, Chrome);
	for (double x : {-5.55, 2.2}) SideDoor(s, f, x, 1.18, 1.20, 1.98, Livery);
	f.Cockpit(s, L / 2 - 1.05, .95, Coal);
	NoseLamps(s, f, L / 2 - .42, -.22, .62, .15);
	Strip(s, f, f.from + .02, L / 2 - .5, f.AngleAt(0, 1.58), f.AngleAt(0, 1.66), .012, Brass);
	for (int i = 0; i < 7; i++) { const double x = -8.9 + i * .62; Band(s, f, x, x + .22 + i * .02, 1.06, 1.50, .012, i % 2 ? Snow : Coal); }
	/* A damselfly: a thin body and four wings. */
	for (double k : {-1.0, 1.0}) {
		const V3 p{k * 5.0, k * (f.P(0, f.AngleAt(0, 1.32)).y + .02), 1.32};
		s.Bar(p + V3{-k * .75, 0, 0}, p + V3{k * .25, 0, 0}, .018, .030, 8, Snow); s.Blob(p + V3{k * .30, 0, 0}, {.07, .02, .07}, 10, Snow);
		for (double u : {-1.0, 1.0}) for (double e : {.0, .22}) s.Beam(p + V3{k * (.12 - e), 0, u * .03}, p + V3{-k * (.12 + e), 0, u * .24}, {1, 0, 0}, .10, .012, Snow, .005);
	}
	for (double x : {-6.0, -1.0, 4.0}) Cooler(s, x, 3.76, 1.2, .72, Snow.Times(.86));
}

void Peregrine(Shape &s)
{
	/* A falcon: dark head with a stripe below the eye, a pale breast with bars, and a nose that dives. */
	constexpr double L = 19.8;
	const Fuselage f = Smooth(L, .13, 3.80, 1.46, 7.4, .62, .82, 3.2);
	f.Skin(s, {f.AngleAt(0, .92), f.AngleAt(0, 1.78)}, [](int part, double) { return part == 0 ? Livery.Times(.65) : part == 1 ? Ivory : Livery; });
	EndWall(s, f, f.from, false, Livery, TRACK);
	Lower(s, f, 6.6, Livery.Times(.52), 5.8);
	Strip(s, f, f.from + .02, L / 2 - .5, f.AngleAt(0, 1.74), f.AngleAt(0, 1.82), .012, Brass);
	Sweep(s, f, 4.9, 7.3, 2.10, 2.60, .95, 1.30, .014, Coal); // The stripe below its eye.
	f.Cockpit(s, L / 2 - 4.0, 1.75, Coal);
	NoseLamps(s, f, L / 2 - 1.25, .04, 1.25, .13);
	for (int i = 0; i < 16; i++) { const double x = -8.6 + i * .78, a = f.AngleAt(0, 1.16 + .16 * (i % 2)); f.Patch(s, x, a, x + .42, a + .008, x + .40, a + .045, x + .04, a + .035, .012, Livery.Times(.7)); }
	SideDoor(s, f, .9, 1.24, .74, 1.84, Livery);
	for (int i = 0; i < 4; i++) { const double x = -8.7 + i * 2.25; Fence(s, f, x, x + 1.7, 2.10, 2.88, 5, Livery.Times(.8)); }
	/* Wings along the roof, folded back. */
	for (double y : {-.86, .86}) { s.Beam({-8.6, y * .92, 3.70}, {1.6, y, 3.58}, {0, 1, 0}, .10, .16, Livery.Times(.75), .03); }
	for (double x : {-6.4, -3.4, -.4}) Cooler(s, x, 3.80, 1.2, .58, Livery.Times(.85));
	s.Beam({3.0, 0, 3.76}, {-.0, 0, 3.98}, {0, 1, 0}, .05, .05, Coal, .01); s.Beam({.0, 0, 3.72}, {.7, 0, 3.92}, {0, 1, 0}, .05, .22, Livery, .01);
}

void Coach(Shape &s)
{
	constexpr double L = 19.8;
	const Fuselage f = Smooth(L, .13, 3.88, 1.45, 0, .5, 0, 3.4);
	f.Skin(s, {f.AngleAt(0, .92), f.AngleAt(0, 1.66), f.AngleAt(0, 3.38)}, [](int part, double) { return part == 0 ? Coal : part == 1 ? Livery : part == 2 ? Ivory : Silver; });
	EndWall(s, f, f.from, true, Livery, TRACK); EndWall(s, f, f.cut, true, Livery, TRACK);
	Lower(s, f, 6.6, Livery.Times(.6));
	Band(s, f, f.from + .02, f.cut - .02, 1.61, 1.69, .012, Brass);
	/* Tall windows for the view over the hedges, and small ones above. */
	Row(s, f, -7.35, 7.35, 1.92, 3.04, 1.63, .68, Livery.Times(.55), Brass);
	for (int i = 0; i < 5; i++) { const double x = -5.8 + i * 2.9, a = f.AngleAt(0, 3.50); f.Patch(s, x - .85, a, x + .85, a, x + .80, a + .15, x - .80, a + .15, .010, Chrome); f.Patch(s, x - .80, a + .015, x + .80, a + .015, x + .76, a + .135, x - .76, a + .135, .018, Glass); }
	for (double x : {-8.35, 8.35}) SideDoor(s, f, x, 1.18, 1.10, 1.98, Livery);
	for (double k : {-1.0, 1.0}) {
		const double y = f.P(0, f.AngleAt(0, 1.30)).y + .015;
		/* A hedge with birds above it. */
		for (int i = 0; i < 26; i++) { const double x = -3.1 + i * .248, h = .10 + .06 * std::sin(i * 1.9) + .04 * std::sin(i * .7); s.Blob({x, k * y, 1.10 + h * .4}, {.17, .012, h}, 8, Made(Surface::Plain, i % 3 ? 0x7FA548 : 0x5E8F35, .6)); }
		for (int i = 0; i < 3; i++) { const V3 p{-1.6 + i * 1.5, k * (y + .008), 1.42 + (i == 1 ? .06 : 0)}; for (double e : {-1.0, 1.0}) s.Bar(p, p + V3{e * .13, 0, .045}, .014, .006, 5, Ivory); }
	}
	for (double x : {-4.4, 4.4}) Cooler(s, x, 3.86, 1.3, .66, Silver.Times(.88));
	Tails(s, L / 2 - .09, .98, 1.42);
}

/** Long frame of a wagon for goods. */
void Base(Shape &s, double end)
{
	const double beam = end - .30;
	s.Box({-beam, -.48, .98}, {beam, .48, 1.20}, Coal, .02);
	for (double k : {-1.0, 1.0}) s.Box({-beam, std::min(k * 1.28, k * 1.42), .94}, {beam, std::max(k * 1.28, k * 1.42), 1.20}, Livery, .02);
	for (double k : {1.0, -1.0}) { const Placed placed(s, k > 0 ? s.at : s.at.Turned(Pi)); s.Box({beam - .12, -1.42, .90}, {beam, 1.42, 1.22}, Livery.Times(.85), .02); for (double y : {-1.12, 1.12}) { s.Box({beam - .02, y - .15, 1.0}, {beam + .02, y + .15, 1.13}, Coal, .012); s.Box({beam + .01, y - .12, 1.03}, {beam + .032, y + .12, 1.10}, Red, .006); } }
	for (double x = -beam + .7; x < beam - .3; x += 1.15) s.Box({x - .05, -1.30, 1.0}, {x + .05, 1.30, 1.14}, Coal, .008);
	Coupler(s, beam, end);
}
/** Curved covers over the wheels, on both sides. */
void Covers(Shape &s, double pivot, const Paint &paint)
{
	for (double x : {-pivot, pivot}) for (double k : {-1.0, 1.0}) {
		s.Box({x - 1.72, std::min(k * 1.20, k * 1.32), .30}, {x + 1.72, std::max(k * 1.20, k * 1.32), .97}, paint, .05);
		for (double e : {-.95, 0.0, .95}) { s.Bar({x + e, k * 1.31, .62}, {x + e, k * 1.335, .62}, .20, .20, 24, Coal); s.Bar({x + e, k * 1.33, .62}, {x + e, k * 1.342, .62}, .15, .13, 24, paint.Times(.8)); }
		s.Box({x - 1.6, std::min(k * 1.31, k * 1.328), .335}, {x + 1.6, std::max(k * 1.31, k * 1.328), .39}, Brass, .004);
	}
}

void Hopper(Shape &s)
{
	/* A tub on each side of the beam, which meet above it. */
	constexpr double END = 7.5, HX = 6.95, HY = 1.40, TOP = 3.12;
	Base(s, END); Covers(s, 5.0, Livery.Times(.8));
	const Paint inside = Made(Surface::Metal, 0x6A5A50, .85), dark = Livery.Times(.78);
	for (double k : {-1.0, 1.0}) {
		auto side = [&](double x0, double x1, double y0, double y1, double z0, double z1, const Paint &p, double bevel) { s.Box({x0, std::min(k * y0, k * y1), z0}, {x1, std::max(k * y0, k * y1), z1}, p, bevel); };
		side(-HX, HX, HY - .06, HY, 1.30, TOP, Livery, .012); side(-HX + .06, HX - .06, HY - .09, HY - .062, 1.80, TOP - .04, inside, .004);
		side(-HX - .03, HX + .03, HY - .10, HY + .07, TOP - .03, TOP + .08, dark, .025);
		/* The part that hangs low. */
		Hull t;
		t.levels = {{.20, 2.30, -2.30, .30, .18}, {.30, 2.45, -2.45, .37, .20}, {1.60, 2.95, -2.95, .40, .16}};
		{ const Placed placed(s, s.at.Moved({0, k * 1.05, 0})); t.Skin(s, [](double z) { return z < .46 ? Coal : Livery.Times(.92); }); t.Band(s, .42, .50, .012, Ivory); for (double x : {-1.5, 0.0, 1.5}) { t.Side(s, k, x - .52, x + .52, .60, .95, .06, .014, dark); s.Bar({x - .4, k * .42, .78}, {x + .4, k * .42, .78}, .02, .02, 8, Signal); } }
		for (int i = 0; i <= 10; i++) { const double x = -HX + .06 + i * (2 * HX - .12) / 10; side(x - .055, x + .055, HY - .01, HY + .085, 1.24, TOP - .02, dark, .018); }
		for (int i = 0; i < 10; i++) { const double x = -HX + .06 + (i + .5) * (2 * HX - .12) / 10; for (double z : {1.55, 2.90}) Rivets(s, {x - .5, k * HY, z}, {x + .5, k * HY, z}, {0, k, 0}, 6, Livery); }
		side(-1.95, .75, HY, HY + .012, 2.10, 2.76, Pale, .004); side(-1.89, .69, HY, HY + .018, 2.16, 2.70, Livery, .004);
		for (int i = 0; i < 3; i++) s.Blob({-1.5 + i * .55, k * (HY + .02), 2.42 - (i == 1 ? 0 : .05)}, {.20, .012, .15 + (i == 1 ? .05 : 0)}, 7, Coal);
		side(-HX + .06, HX - .06, .08, HY - .06, 1.26, 1.32, inside, .004);
	}
	s.Box({-HX + .06, -HY + .06, 1.76}, {HX - .06, HY - .06, 1.82}, inside, .01);
	for (double k : {1.0, -1.0}) {
		const Placed placed(s, k > 0 ? s.at : s.at.Turned(Pi));
		s.Box({HX - .07, -HY + .03, 1.30}, {HX, HY - .03, TOP}, Livery, .012); s.Box({HX - .10, -HY + .10, 1.80}, {HX - .072, HY - .10, TOP - .04}, inside, .004);
		s.Box({HX - .10, -HY - .06, TOP - .031}, {HX + .06, HY + .06, TOP + .078}, dark, .025);
		for (double y : {-.95, -.32, .32, .95}) s.Box({HX - .01, y - .05, 1.24}, {HX + .075, y + .05, TOP - .02}, dark, .016);
	}
}

void Silo(Shape &s)
{
	/* Three round bins with lids, and a funnel on each side of the beam. */
	constexpr double END = 8.0;
	Base(s, END); Covers(s, 5.3, Livery.Times(.8));
	for (int i = -1; i <= 1; i++) {
		const double x = i * 4.95;
		Hull b;
		b.levels = {{1.20, x + 2.0, x - 2.0, 1.16, .9}, {1.55, x + 2.36, x - 2.36, 1.40, 1.1}, {1.70, x + 2.40, x - 2.40, 1.42, 1.15}, {3.20, x + 2.40, x - 2.40, 1.42, 1.15}};
		b.Top(.40, .95, 8, 1);
		b.Skin(s, [](double z) { return z < 1.66 ? Livery : Ivory; });
		b.Band(s, 1.64, 1.72, .014, Brass); b.Band(s, 3.04, 3.20, .014, Livery);
		for (double z : {2.1, 2.55}) b.Band(s, z, z + .04, .010, Ivory.Times(.86));
		s.Lathe({x, 0, 3.58}, {{.62, 0}, {.66, .03}, {.66, .10}, {.58, .14}, {.20, .20}, {0, .20}}, 28, Livery); s.Lathe({x, 0, 3.77}, {{.07, 0}, {.07, .06}, {.11, .08}, {0, .12}}, 12, Brass);
		for (double k : {-1.0, 1.0}) Sign(s, k, {x, k * 1.44, 2.36}, 1, i == 0 ? .52 : .40, Made(Surface::Plain, 0xD79A32, .5));
	}
	for (double x : {-2.47, 2.47}) { s.Box({x - .24, -.9, 1.2}, {x + .24, .9, 3.0}, Grey, .05); for (double k : {-1.0, 1.0}) for (double z = 1.4; z < 3.1; z += .28) s.Bar({x - .14, k * .94, z}, {x + .14, k * .94, z}, .015, .015, 6, Coal); }
	for (double k : {-1.0, 1.0}) for (double x : {-1.9, 0.0, 1.9}) { Hull t; t.levels = {{.30, x + .20, x - .20, .16, .10}, {.95, x + .80, x - .80, .36, .15}}; const Placed placed(s, s.at.Moved({0, k * .98, 0})); t.Skin(s, [](double) { return Livery.Times(.9); }); s.Lathe({x, 0, .20}, {{0, 0}, {.17, 0}, {.17, .14}, {0, .14}}, 16, Coal); s.Bar({x - .16, k * .24, .38}, {x + .16, k * .24, .38}, .02, .02, 7, Signal); }
	s.Box({-6.6, -.26, 3.84}, {6.6, .26, 3.87}, Grey, .008); for (double x = -6.4; x < 6.5; x += 1.6) for (double y : {-.22, .22}) s.Bar({x, y, 3.5}, {x, y, 3.85}, .014, .014, 6, Grey);
}

void Van(Shape &s)
{
	constexpr double END = 8.5, HX = 8.15;
	Base(s, END); Covers(s, 5.6, Livery.Times(.8));
	Hull b;
	b.levels = {Both(1.16, HX, 1.40, .14), Both(1.30, HX, 1.45, .14), Both(3.40, HX, 1.45, .14)};
	b.Top(.42, .60, 8, .15);
	b.Skin(s, [](double z) { return z > 3.44 ? Ivory : z < 1.62 ? Livery.Times(.8) : Livery; });
	b.Band(s, 1.58, 1.66, .012, Ivory); b.Band(s, 3.36, 3.44, .014, Ivory);
	for (double k : {-1.0, 1.0}) {
		/* Shutters that roll up, two on each side. */
		for (double x : {-4.4, 4.4}) {
			b.Side(s, k, x - 1.95, x + 1.95, 1.24, 3.26, .06, .012, Coal);
			for (int i = 0; i < 12; i++) b.Side(s, k, x - 1.86, x + 1.86, 1.29 + i * .158, 1.42 + i * .158, .01, .030, Silver);
			b.Side(s, k, x - .5, x + .5, 1.30, 1.38, .02, .044, Signal); b.Side(s, k, x - 1.95, x + 1.95, 3.20, 3.34, .03, .050, Livery.Times(.75));
			for (double e : {-1.7, 1.7}) b.Side(s, k, x + e - .05, x + e + .05, 1.29, 1.52, .02, .040, Brass);
		}
		b.Side(s, k, -1.65, 1.65, 1.86, 3.12, .16, .012, Ivory); b.Side(s, k, -1.58, 1.58, 1.93, 3.05, .13, .018, Livery.Times(.85));
		Sign(s, k, {0, k * 1.468, 2.47}, 0, .62, Brass);
		for (double x : {-7.3, 7.3}) { b.Side(s, k, x - .42, x + .42, 1.95, 2.95, .08, .012, Ivory); for (int i = 0; i < 6; i++) b.Side(s, k, x - .35, x + .35, 2.04 + i * .145, 2.12 + i * .145, .01, .024, Livery.Times(.7)); }
		/* Cages for tools between the wheels. */
		s.Box({-2.6, k * 1.05 - .28, .30}, {2.6, k * 1.05 + .28, .96}, Grey, .05); for (double x : {-1.7, 0.0, 1.7}) { s.Box({x - .72, std::min(k * 1.32, k * 1.345), .38}, {x + .72, std::max(k * 1.32, k * 1.345), .88}, Livery.Times(.8), .01); s.Box({x - .10, std::min(k * 1.34, k * 1.365), .60}, {x + .10, std::max(k * 1.34, k * 1.365), .66}, Chrome, .008); }
	}
	for (double x : {-6.0, -2.0, 2.0, 6.0}) s.Lathe({x, 0, 3.80}, {{.14, 0}, {.14, .05}, {.23, .06}, {.20, .11}, {0, .13}}, 16, Grey);
}

void Flat(Shape &s)
{
	constexpr double END = 9.0, BEAM = 8.70;
	Base(s, END); Covers(s, 6.0, Livery.Times(.8));
	Random r(9100);
	const Paint wood = Made(Surface::Wood, 0xC48F5A, .75);
	for (int i = 0; i < 48; i++) { const double x = -BEAM + .10 + i * (2 * BEAM - .2) / 48; s.Box({x + .006, -1.40, 1.205}, {x + (2 * BEAM - .2) / 48 - .006, 1.40, 1.30}, Vary(wood, r, .08), .008); }
	for (double k : {-1.0, 1.0}) {
		for (int i = 0; i < 9; i++) { const double x = -8.2 + i * 2.05; s.Box({x - .055, k * 1.45 - .045, 1.0}, {x + .055, k * 1.45 + .045, 2.42}, Livery, .012); s.Box({x - .07, k * 1.44 - .055, 2.40}, {x + .07, k * 1.44 + .055, 2.48}, Ivory, .012); s.Box({x - .10, std::min(k * 1.40, k * 1.49), 1.0}, {x + .10, std::max(k * 1.40, k * 1.49), 1.16}, Coal, .01); }
		/* Baskets with chains and blocks between the wheels. */
		for (double x : {-2.0, 2.0}) { for (double z : {.32, .55, .78}) s.Box({x - 1.6, k * 1.24 - .02, z}, {x + 1.6, k * 1.24 + .02, z + .045}, Livery.Times(.8), .008); for (int i = 0; i < 6; i++) s.Box({x - 1.6 + i * .64 - .02, k * 1.24 - .03, .30}, {x - 1.6 + i * .64 + .02, k * 1.24 + .03, 1.0}, Livery.Times(.8), .008); s.Box({x - 1.6, k * 1.0 - .26, .30}, {x + 1.6, k * 1.0 + .26, .34}, Coal, .008); for (int i = 0; i < 4; i++) s.Box({x - 1.3 + i * .72, k * 1.0 - .16, .34}, {x - .85 + i * .72, k * 1.0 + .16, .34 + r.In(.18, .34)}, i % 2 ? Oak : wood, .02); }
	}
}

void Tank(Shape &s)
{
	/* A long tank above, and one that hangs low on each side of the beam. */
	constexpr double END = 8.0;
	Base(s, END); Covers(s, 5.3, Livery.Times(.8));
	auto barrel = [&](V3 at, double r, double half, const Paint &p, int sides) { const Placed along(s, AlongX(s.at.Moved(at))); s.Lathe({0, 0, -half}, {{0, 0}, {r * .45, .05}, {r * .80, .18}, {r * .97, .40}, {r, .60}, {r, 2 * half - .60}, {r * .97, 2 * half - .40}, {r * .80, 2 * half - .18}, {r * .45, 2 * half - .05}, {0, 2 * half}}, sides, p); };
	barrel({0, 0, 2.44}, 1.24, 7.45, Silver, 44);
	auto ring = [&](V3 at, double r, double x, double wide, const Paint &p) { const Placed along(s, AlongX(s.at.Moved(at))); s.Lathe({0, 0, x - wide / 2}, {{r, 0}, {r + .025, .01}, {r + .025, wide - .01}, {r, wide}}, 44, p); };
	for (double x : {-6.2, -3.1, 3.1, 6.2}) ring({0, 0, 2.44}, 1.24, x, .12, Chrome);
	ring({0, 0, 2.44}, 1.24, 0, 2.5, Livery); for (double x : {-1.35, 1.35}) ring({0, 0, 2.44}, 1.24, x, .07, Brass);
	for (double k : {-1.0, 1.0}) {
		barrel({0, k * 1.0, .66}, .39, 3.05, Silver.Times(.95), 28);
		for (double x : {-1.9, 1.9}) { ring({0, k * 1.0, .66}, .39, x, .10, Livery); const V3 pipe[] = {{x + .5, k * 1.0, .98}, {x + .5, k * 1.10, 1.22}, {x + .5, k * 1.20, 1.55}, {x + .5, k * 1.05, 1.80}}; s.Tube(pipe, .07, .07, 10, Copper); }
		s.Lathe({0, k * 1.0, .16}, {{0, 0}, {.10, 0}, {.10, .10}, {0, .12}}, 12, Brass);
		Sign(s, k, {0, k * 1.275, 2.44}, 2, .50, Ivory);
		for (double x : {-6.2, 6.2}) s.Box({x - .16, k * .80 - .25, 1.18}, {x + .16, k * .80 + .25, 1.62}, Coal, .03);
	}
	for (double x : {-3.6, 3.6}) { s.Lathe({x, 0, 3.64}, {{.36, 0}, {.36, .10}, {.40, .11}, {.40, .16}, {.15, .21}, {0, .21}}, 24, Chrome); }
	s.Box({-3.2, -.24, 3.72}, {3.2, .24, 3.75}, Grey, .008);
	for (double x : {-3.1, 0.0, 3.1}) for (double y : {-.20, .20}) s.Bar({x, y, 3.60}, {x, y, 3.73}, .014, .014, 6, Grey);
}

void Stable(Shape &s)
{
	constexpr double END = 8.5, HX = 8.15, HY = 1.40, FLOOR = 1.24, EAVES = 3.32;
	Base(s, END); Covers(s, 5.6, Livery.Times(.8));
	Random r(9110);
	const Paint wood = Made(Surface::Wood, 0xC48F5A, .75);
	s.Box({-HX, -HY + .02, FLOOR - .05}, {HX, HY - .02, FLOOR}, wood.Times(.8), .008);
	for (int i = 0; i < 280; i++) { const double x = r.Around(HX - .2), y = r.Around(HY - .2), a = r.In(0, Pi); s.Beam({x - .10 * std::cos(a), y - .10 * std::sin(a), FLOOR + .012}, {x + .10 * std::cos(a), y + .10 * std::sin(a), FLOOR + r.In(.015, .05)}, {-std::sin(a), std::cos(a), 0}, .02, .010, Vary(Straw, r, .1), .002); }
	for (double k : {-1.0, 1.0}) {
		auto side = [&](double x0, double x1, double z0, double z1, double in, double out, const Paint &p, double bevel) { s.Box({x0, std::min(k * (HY - in), k * (HY + out)), z0}, {x1, std::max(k * (HY - in), k * (HY + out)), z1}, p, bevel); };
		side(-HX, HX, FLOOR - .08, FLOOR + .62, .06, 0, Livery, .012);
		for (int i = 0; i < 2; i++) side(-HX, HX, FLOOR + .84 + i * .24, FLOOR + .93 + i * .24, .05, -.01, wood, .012);
		side(-HX, HX, EAVES - .40, EAVES + .04, .05, .01, Ivory, .012);
		/* Round tops between the posts, as in a stable. */
		for (int i = 0; i <= 8; i++) { const double x = -HX + .10 + i * (2 * HX - .2) / 8; side(x - .07, x + .07, FLOOR - .06, EAVES, .06, .05, Livery.Times(.85), .015); if (i < 8) {
				const double w = (2 * HX - .2) / 8, a = x + .05, b = x + w - .05, z1 = EAVES - .39, rise = .30, m = (a + b) / 2;
				constexpr int N = 20;
				auto low = [&](int j) { const double u = -1 + 2.0 * j / N; return z1 - rise * (1 - std::sqrt(std::max(0.0, 1 - std::pow(std::abs(u), 2.6)))) ; };
				for (int j = 0; j < N; j++) for (double t : {0.0, .045}) {
					const double y = k * (HY - .01 - t), x0 = a + (b - a) * j / N, x1 = a + (b - a) * (j + 1) / N; const V3 n{0, t > 0 ? -k : k, 0};
					Facing(s, {x0, y, low(j)}, {x1, y, low(j + 1)}, {x1, y, z1 + .02}, {x0, y, z1 + .02}, n, n, n, n, Ivory);
					if (t > 0) { const V3 below = Norm(V3{x0 + x1 < 2 * m ? .4 : -.4, 0, -1}); Facing(s, {x0, y, low(j)}, {x1, y, low(j + 1)}, {x1, y + k * .045, low(j + 1)}, {x0, y + k * .045, low(j)}, below, below, below, below, Ivory); }
				}
			}
		}
		side(-1.05, 1.05, FLOOR - .06, FLOOR + .66, .0, .045, Ivory, .015); side(-.98, .98, FLOOR + .0, FLOOR + .60, .0, .055, Livery.Times(.9), .01);
		Sign(s, k, {0, k * (HY + .06), FLOOR + .31}, 3, .30, Ivory);
		/* Springs, and water for the way. */
		{ const Placed along(s, AlongX(s.at.Moved({-1.9, k * 1.0, .66}))); s.Lathe({0, 0, 0}, {{0, 0}, {.22, .03}, {.29, .12}, {.29, 3.68}, {.22, 3.77}, {0, 3.80}}, 22, Made(Surface::Metal, 0x5B8FB0, .45)); for (double z : {.5, 1.9, 3.3}) s.Lathe({0, 0, z - .04}, {{.29, 0}, {.305, .01}, {.305, .07}, {.29, .08}}, 22, Coal); }
	}
	for (double k : {1.0, -1.0}) { const Placed placed(s, k > 0 ? s.at : s.at.Turned(Pi)); s.Box({HX - .06, -HY + .02, FLOOR - .05}, {HX, HY - .02, EAVES}, Livery, .012); s.Box({HX - .02, -.8, FLOOR + .8}, {HX + .02, .8, EAVES - .3}, Ivory, .012); for (int i = 0; i < 5; i++) s.Box({HX, -.72, FLOOR + .90 + i * .17}, {HX + .035, .72, FLOOR + .99 + i * .17}, wood, .008); std::vector<V3> o{{0, -HY, EAVES}, {0, HY, EAVES}}; for (int i = 1; i < 12; i++) { const double t = Pi * i / 12; o.push_back({0, HY * std::cos(t), EAVES + .46 * std::pow(std::sin(t), .75)}); } const Placed gable(s, s.at.Moved({HX, 0, 0})); s.Plate(o, -.05, 0, Ivory); }
	Sheet(s, Arc(HY + .07, EAVES + .03, .50, 20), -HX - .08, HX + .08, .045, Livery.Times(.9), Ivory);
	for (int i = 0; i < 5; i++) { const double x = -6 + i * 3.0; s.Box({x - .35, -.24, EAVES + .50}, {x + .35, .24, EAVES + .62}, Ivory, .03); for (double k : {-1.0, 1.0}) s.Beam({x - .45, k * .16, EAVES + .66}, {x + .45, k * .16, EAVES + .66}, {0, 1, .0}, .42, .04, Livery.Times(.75), .01); }
}

} // namespace

void MakeBeamTrain(Shape &s, int i)
{
	switch (i) {
		case piece::BEAM_TYRE: Tyre(s); break;
		case piece::BEAM_BOGIE: Bogie(s); break;
		case piece::HERON: Heron(s); break;
		case piece::BUFFALO: Buffalo(s); break;
		case piece::DAMSELFLY: Damselfly(s); break;
		case piece::PEREGRINE: Peregrine(s); break;
		case piece::BEAM_COACH: Coach(s); break;
		case piece::BEAM_HOPPER: Hopper(s); break;
		case piece::BEAM_SILO: Silo(s); break;
		case piece::BEAM_VAN: Van(s); break;
		case piece::BEAM_FLAT: Flat(s); break;
		case piece::BEAM_TANK: Tank(s); break;
		default: Stable(s); break;
	}
}

} // namespace rv::art
