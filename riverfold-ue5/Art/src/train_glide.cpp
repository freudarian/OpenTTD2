// Riverfold: maglev trains. x points forward and y to the left. They float .10 m above their guideway, whose top is z = 0.
#include "sleek.h"

namespace rv::art {

namespace {

using namespace sleek;
constexpr double LOW = .30;

void Ski(Shape &s)
{
	/* Magnets below both sides, which follow the track. Light shines from between them and the guideway. */
	for (double k : {-1.0, 1.0}) {
		const double y = k * .79;
		s.Box({-1.9, y - .30, .13}, {1.9, y + .30, .44}, Coal, .05);
		for (double e : {-1.0, 1.0}) s.Beam({e * 1.86, y, .29}, {e * 2.25, y, .40}, {0, 1, 0}, .52, .22, Coal, .04);
		for (int i = 0; i < 7; i++) { const double x = -1.56 + i * .52; s.Box({x - .20, y - .24, .10}, {x + .20, y + .24, .16}, Copper, .02); }
		for (double e : {-1.0, 1.0}) s.Box({-1.82, y + e * .30 - .012, .17}, {1.82, y + e * .30 + .012, .20}, Glow, .003);
	}
	for (double x : {-1.5, 0.0, 1.5}) s.Box({x - .15, -.55, .24}, {x + .15, .55, .40}, Grey, .03);
}

void Lower(Shape &s, const Fuselage &f, double front)
{
	/* A line of light along the lower edge. */
	Strip(s, f, f.from + .02, front, f.AngleAt(0, .56), f.AngleAt(0, .61), .012, Glow);
}

void Moonbeam(Shape &s)
{
	/* White, with a night sky that begins behind its head and a moon on it. */
	constexpr double L = 19.6;
	const Fuselage f = Smooth(L, LOW, 3.78, 1.46, 6.6, .60, .72, 3.0);
	f.Skin(s, {f.AngleAt(0, .80)}, [](int part, double) { return part == 0 ? Livery.Times(.6) : Snow; });
	EndWall(s, f, f.from, false, Livery, 0);
	Lower(s, f, L / 2 - 1.0);
	Sweep(s, f, f.from + .02, 3.0, .84, 3.44, .84, .98, .010, Livery);
	Strip(s, f, 3.0, L / 2 - 1.2, f.AngleAt(0, .84), f.AngleAt(0, .98), .010, Livery);
	for (double k : {-1.0, 1.0}) { auto on = [&](double x, double z) { const double a = f.AngleAt(0, z); V3 p = f.P(x, a); p.y = k * (p.y + .012); return p; }; Sign(s, k, on(-4.6, 2.1), 4, .95, Ivory); Random r(9200); for (int i = 0; i < 26; i++) { const double x = r.In(-8.8, -.9), z = r.In(1.2, 2.5 - std::max(0.0, x + 4) * .28); const double q = r.In(.02, .05); if (std::hypot(x + 4.6, z - 2.1) < .95) continue; s.Blob(on(x, z), {q, .012, q}, 8, Ivory); } }
	f.Cockpit(s, L / 2 - 3.5, 1.7, Coal);
	NoseLamps(s, f, L / 2 - 1.15, .02, 1.2, .12);
	SideDoor(s, f, 1.9, 1.12, .74, 1.86, Snow);
	for (double x : {-6.3, -2.9}) { s.Box({x - 1.3, -.60, 3.70}, {x + 1.3, .60, 3.86}, Livery.Times(.7), .07); for (int i = 0; i < 7; i++) s.Box({x - 1.1 + i * .34, -.48, 3.855}, {x - .92 + i * .34, .48, 3.875}, Snow, .006); }
}

void Whisper(Shape &s)
{
	/* Round and quiet as an owl: two large eyes, soft colours and feathers along its side. */
	constexpr double L = 19.8;
	const Fuselage f = Smooth(L, LOW, 3.80, 1.46, 3.6, .50, .30, 2.7);
	f.Skin(s, {f.AngleAt(0, 1.20)}, [](int part, double) { return part == 0 ? Livery : Ivory; });
	EndWall(s, f, f.from, true, Livery, 0);
	Lower(s, f, L / 2 - .9);
	Row(s, f, -8.6, 5.7, 1.96, 2.92, 1.50, .52, Livery.Times(.5), Ivory);
	SideDoor(s, f, 1.6, 1.12, 1.24, 2.0, Livery);
	f.Cockpit(s, L / 2 - 1.55, 1.35, Coal);
	{ const double a = f.AngleAt(0, 1.75); for (double k : {-1.0, 1.0}) { const double x = L / 2 - .45; V3 p = f.P(x, a); p.y *= k * 1.0; const Placed look(s, FaceForward(s.at.Moved(p).Turned(k * .30))); s.Lathe({0, 0, -.10}, {{.30, 0}, {.33, .06}, {.33, .15}, {.28, .18}, {.26, .155}}, 30, Livery); s.Lathe({0, 0, .02}, {{.27, 0}, {.27, .02}, {.10, .055}, {0, .06}}, 28, Light); } }
	f.Patch(s, L / 2 - .30, -.42, L / 2 - .80, -.40, L / 2 - .80, -.28, L / 2 - .30, -.30, .014, Red);
	for (int row = 0; row < 2; row++) for (int i = 0; i < 24; i++) { const double x = -8.9 + i * .60 + row * .30, a = f.AngleAt(0, 1.42 + row * .20); f.Patch(s, x, a, x + .50, a - .014, x + .50, a + .065, x, a + .05, .010 + row * .004, row ? Livery.Times(1.25) : Livery.Times(.8)); }
	for (double x : {-6.0, -1.6, 2.8}) { s.Box({x - 1.2, -.52, 3.70}, {x + 1.2, .52, 3.88}, Ivory.Times(.86), .08); s.Box({x - .9, -.30, 3.87}, {x + .9, .30, 3.89}, Grey, .006); }
}

void Glacier(Shape &s)
{
	/* Blocks of ice behind each other, with sharp edges. */
	constexpr double BACK = -9.70;
	const Paint ice = Made(Surface::Metal, 0xCFE8EC, .22), deep = Made(Surface::Metal, 0x8FC4CF, .25);
	Hull b;
	b.levels = {{LOW, 8.3, BACK, 1.34, .06}, {.80, 9.35, BACK, 1.46, .06}, {1.25, 9.65, BACK, 1.47, .06}, {2.05, 8.70, BACK, 1.44, .06}, {3.10, 7.35, BACK, 1.36, .06}, {3.66, 5.9, BACK + .2, 1.10, .06}, {3.72, 5.7, BACK + .3, .9, .06}};
	b.Skin(s, [&](double z) { return z < .82 ? Coal : z < 1.27 ? Livery : z > 3.12 ? ice : Snow; });
	b.Band(s, .80, .86, .012, Glow); b.Band(s, 1.24, 1.32, .014, Livery.Times(.7));
	b.End(s, true, -1.0, 1.0, .9, 3.0, .04, .012, Night);
	for (double k : {-1.0, 1.0}) {
		b.EndWindow(s, false, k > 0 ? .05 : -1.18, k > 0 ? 1.18 : -.05, 2.22, 2.96, .05, Coal);
		b.Side(s, k, 6.2, 6.95, .95, 2.90, .04, .012, Coal); b.Side(s, k, 6.25, 6.90, 1.36, 2.85, .03, .020, Livery); b.Side(s, k, 6.36, 6.79, 2.14, 2.74, .04, .028, Glass);
		b.Window(s, k, 7.25, 7.85, 2.16, 2.70, .05, Coal);
		b.End(s, false, k > 0 ? .30 : -1.22, k > 0 ? 1.22 : -.30, 1.42, 1.66, .02, .014, Coal); b.End(s, false, k > 0 ? .36 : -1.16, k > 0 ? 1.16 : -.36, 1.50, 1.62, .02, .024, Light); b.End(s, false, k > 0 ? .36 : -1.16, k > 0 ? 1.16 : -.36, 1.44, 1.475, .01, .024, Red);
		/* Broken ice along the side: flat pieces that catch the light in their own way. */
		Random r(9210);
		for (int i = 0; i < 9; i++) {
			const double x = -9.3 + i * 1.66, w = 1.52;
			const V3 c0 = b.P(b.OnSide(x, 1.42), 1.42, k), c1 = b.P(b.OnSide(x + w, 1.42), 1.42, k), c2 = b.P(b.OnSide(x + w, 3.0), 3.0, k), c3 = b.P(b.OnSide(x, 3.0), 3.0, k);
			const double u = r.In(.25, .75), v = r.In(.3, .7), out = r.In(.035, .06);
			V3 m = Mix(Mix(c0, c1, u), Mix(c3, c2, u), v); m.y = k * 1.44 - (m.z - 2.0) * k * .055 + k * out;
			const V3 c[] = {c0, c1, c2, c3};
			for (int j = 0; j < 4; j++) { const V3 p = c[j] + V3{0, k * .006, 0}, q = c[(j + 1) % 4] + V3{0, k * .006, 0}; V3 n = Norm(Cross(q - p, m - p)); if (n.y * k < 0) n = -n; Facing(s, p, q, m, m, n, n, n, n, (i + j) % 3 == 0 ? deep : (i + j) % 3 == 1 ? ice : Snow); }
		}
	}
	/* Icicles below its roof, and fields of ice on top that cool the magnets. */
	for (double x : {-7.6, -4.6, -1.6, 1.4}) { s.Box({x - 1.25, -.78, 3.68}, {x + 1.25, .78, 3.86}, deep, .02); for (int i = 0; i < 9; i++) s.Box({x - 1.1 + i * .27, -.70, 3.85}, {x - .98 + i * .27, .70, 3.89}, ice, .006); }
	s.Box({9.45, -.20, .92}, {9.90, .20, 1.14}, Coal, .03); s.Box({-9.90, -.20, .92}, {BACK + .02, .20, 1.14}, Coal, .03);
	for (double y : {-1.0, 1.0}) s.Box({BACK - .025, y - .15, 1.45}, {BACK + .01, y + .15, 1.57}, Red, .01);
}

void Meteor(Shape &s)
{
	/* A nose of eight metres, and a tail of fire along its side. */
	constexpr double L = 19.8;
	const Fuselage f = Smooth(L, LOW, 3.66, 1.46, 9.0, .66, .86, 2.8);
	f.Skin(s, {f.AngleAt(0, .84)}, [](int part, double) { return part == 0 ? Coal : Livery; });
	EndWall(s, f, f.from, false, Livery, 0);
	Lower(s, f, L / 2 - 1.4);
	const Paint fire = Made(Surface::Metal, 0xF2B23C, .3), hot = Second(Made(Surface::Metal, 0xFFF0C4, .3));
	/* Flames begin at the head of the meteor on the nose, and split. */
	for (int i = 0; i < 4; i++) { const double z = 1.14 + i * .52, x0 = -8.6 + (i % 2) * 2.2 + i * .5; Sweep(s, f, x0, 5.6, z + .06, z + .30, 1.41 + i * .14, 1.55 + i * .14, .010, i % 2 ? hot : fire); }
	f.Cockpit(s, L / 2 - 5.0, 2.0, Coal);
	NoseLamps(s, f, L / 2 - 1.8, .04, 1.7, .10);
	SideDoor(s, f, -.6, 1.12, .74, 1.80, Livery);
	for (double k : {-1.0, 1.0}) { const double a = f.AngleAt(0, 1.62); for (int i = 0; i < 9; i++) { V3 p = f.P(5.9 - i * .12, a + (i % 3 - 1) * .05); p.y *= k; const double q = .17 - i * .010; s.Blob(p, {q, .02, q * .9}, 10, i < 3 ? hot : fire); } }
	/* Two low fins, and openings between them. */
	for (double y : {-.72, .72}) s.Beam({-9.2, y * 1.05, 3.50}, {-2.6, y, 3.52}, {0, 1, 0}, .09, .52, Livery.Times(.8), .03);
	for (double x : {-7.8, -5.6, -3.4}) { s.Box({x - .85, -.46, 3.60}, {x + .85, .46, 3.71}, Coal, .03); for (int i = 0; i < 6; i++) s.Box({x - .72 + i * .27, -.40, 3.70}, {x - .60 + i * .27, .40, 3.735}, Silver, .005); }
}

void Coach(Shape &s)
{
	constexpr double L = 19.8;
	const Fuselage f = Smooth(L, LOW, 3.76, 1.46, 0, .5, 0, 3.0);
	f.Skin(s, {f.AngleAt(0, .80), f.AngleAt(0, 1.10)}, [](int part, double) { return part == 0 ? Livery.Times(.6) : part == 1 ? Livery : Snow; });
	EndWall(s, f, f.from, true, Livery, 0); EndWall(s, f, f.cut, true, Livery, 0);
	Lower(s, f, f.cut - .02);
	/* One long window from door to door, with round light between the seats. */
	Row(s, f, -7.3, 7.3, 1.86, 2.90, 1.44, .60, Coal, Coal.Times(1.6));
	Band(s, f, -7.3, 7.3, 1.62, 1.72, .010, Livery); Band(s, f, f.from + .02, f.cut - .02, 3.06, 3.12, .010, Livery);
	for (double x : {-8.4, 8.4}) SideDoor(s, f, x, 1.12, 1.16, 2.0, Livery);
	/* A coin that stands on its edge. */
	for (double k : {-1.0, 1.0}) { const double y = f.P(0, f.AngleAt(0, 1.36)).y; const V3 p{k * 6.4, k * (y + .004), 1.37}; s.Bar(p, p + V3{0, k * .02, 0}, .17, .165, 26, Brass); s.Bar(p + V3{0, k * .019, 0}, p + V3{0, k * .026, 0}, .125, .12, 22, Brass.Times(1.25)); s.Bar(p + V3{-.5, k * .008, -.18}, p + V3{.5, k * .008, -.18}, .012, .012, 6, Brass); }
	for (int i = 0; i < 5; i++) { const double x = -6 + i * 3.0; s.Box({x - 1.1, -.50, 3.69}, {x + 1.1, .50, 3.82}, Snow.Times(.86), .06); s.Box({x - .8, -.28, 3.815}, {x + .8, .28, 3.83}, Glass, .005); }
	Tails(s, L / 2 - .09, .98, 1.40);
}

/** Smooth sled that carries goods. Its top is flat at 1.16. */
void Sled(Shape &s, double end)
{
	const double beam = end - .26;
	Hull b;
	b.levels = {Both(LOW, beam - .10, 1.30, .22), Both(.55, beam, 1.43, .24), Both(1.0, beam, 1.45, .24), Both(1.14, beam - .04, 1.41, .24)};
	b.Skin(s, [](double z) { return z < .60 ? Coal : Livery; });
	b.Band(s, .60, .655, .012, Glow); b.Band(s, .96, 1.01, .010, Ivory);
	s.Box({-beam + .06, -1.38, 1.08}, {beam - .06, 1.38, 1.16}, Coal, .012);
	Coupler(s, beam - .02, end);
	for (double k : {-1.0, 1.0}) { b.End(s, k < 0, -1.2, -.80, .72, .86, .03, .014, Red); b.End(s, k < 0, .80, 1.2, .72, .86, .03, .014, Red); for (double x : {-beam * .62, 0.0, beam * .62}) for (int i = 0; i < 3; i++) b.Side(s, k, x - .5, x + .5, .70 + i * .075, .74 + i * .075, .012, .012, Coal); }
}

void Hopper(Shape &s)
{
	/* Two shells close over the load. */
	constexpr double END = 8.0;
	Sled(s, END);
	Hull b;
	b.levels = {Both(1.16, 5.9, 1.12, .3), Both(1.70, 7.3, 1.40, .34), Both(1.80, 7.4, 1.44, .34), Both(2.74, 7.4, 1.44, .34)};
	b.Top(.86, 1.25, 12, .55);
	b.Skin(s, [](double z) { return z > 2.78 ? Silver : z < 1.75 ? Ivory : Livery; });
	/* Feet that carry it over the sled. */
	for (double x : {-6.7, -6.0, 6.0, 6.7}) for (double k : {-1.0, 1.0}) s.Beam({x, k * .95, 1.08}, {x - (x > 0 ? .25 : -.25), k * 1.10, 1.74}, {1, 0, 0}, .22, .10, Copper, .02);
	b.Band(s, 2.70, 2.80, .020, Ivory); b.Band(s, 1.74, 1.82, .014, Ivory);
	for (int i = 0; i <= 8; i++) { const double x = -6.6 + i * 1.65; std::vector<V3> rib = Arc(1.45, 2.78, .86, 18); for (V3 &p : rib) { p.x = x; } if (std::abs(x) < 6.8) s.Tube(rib, .028, .028, 7, Silver.Times(.75)); for (double k : {-1.0, 1.0}) b.Side(s, k, x - .04, x + .04, 1.84, 2.68, .0, .030, Livery.Times(.75)); }
	s.Box({-6.3, -.05, 3.58}, {6.3, .05, 3.66}, Coal, .012);
	/* Hills in copper and ivory between the ribs, and round windows above them. */
	for (double k : {-1.0, 1.0}) for (int i = 0; i < 8; i++) {
		const double x = -5.775 + i * 1.65;
		if (i == 3 || i == 4) continue;
		for (int n = 0; n < 12; n++) { const double u = (n + .5) / 12, h = .10 + .34 * std::sin(Pi * u) * (i % 2 ? 1 : .7); b.Side(s, k, x - .74 + n * 1.48 / 12, x - .742 + (n + 1) * 1.48 / 12, 1.86, 1.86 + h, .0, .012, i % 2 ? Copper : Ivory); }
		s.Bar({x, k * 1.43, 2.48}, {x, k * 1.475, 2.48}, .16, .16, 20, Chrome); s.Bar({x, k * 1.46, 2.48}, {x, k * 1.482, 2.48}, .12, .12, 20, Coal);
	}
	for (double k : {-1.0, 1.0}) {
		for (double x : {-4.1, 0.0, 4.1}) { s.Bar({x, k * .28, 3.60}, {x, k * .72, 3.50}, .035, .035, 8, Chrome); b.Side(s, k, x - .55, x + .55, 1.28, 1.62, .06, .014, Coal); for (int i = 0; i < 4; i++) b.Side(s, k, x - .45 + i * .24, x - .30 + i * .24, 1.33, 1.57, .02, .026, Copper); }
		b.Side(s, k, -1.2, 1.2, 2.04, 2.52, .10, .034, Pale); b.Side(s, k, -1.14, 1.14, 2.09, 2.47, .08, .040, Livery.Times(.9)); for (int i = 0; i < 3; i++) s.Blob({-.55 + i * .55, k * 1.485, 2.27 - (i == 1 ? 0 : .04)}, {.20, .012, .13 + (i == 1 ? .05 : 0)}, 7, Coal);
	}
	Tails(s, 7.45, .9, 2.2);
}

void Silo(Shape &s)
{
	/* Four smooth pods, as clean as a kitchen. */
	constexpr double END = 8.5;
	Sled(s, END);
	for (int i = 0; i < 4; i++) {
		const double x = (i - 1.5) * 3.92;
		s.Lathe({x, 0, 1.16}, {{1.30, 0}, {1.36, .05}, {1.38, .15}}, 48, Livery);
		s.Lathe({x, 0, 1.31}, {{1.37, 0}, {1.42, .20}, {1.44, .55}, {1.44, 1.35}, {1.39, 1.75}, {1.22, 2.08}, {.95, 2.28}, {.58, 2.40}, {.50, 2.41}}, 48, Snow);
		for (double z : {1.86, 2.66}) s.Lathe({x, 0, z - .03}, {{1.44, 0}, {1.458, .01}, {1.458, .05}, {1.44, .06}}, 48, Livery);
		s.Lathe({x, 0, 3.71}, {{.52, 0}, {.54, .02}, {.54, .08}, {.44, .13}, {0, .15}}, 28, Chrome);
		for (double k : {-1.0, 1.0}) { s.Bar({x + .72, k * 1.18, 1.9}, {x + .72, k * 1.26, 1.9}, .15, .15, 18, Chrome); s.Bar({x + .72, k * 1.24, 1.9}, {x + .72, k * 1.27, 1.9}, .11, .11, 18, Glass); Sign(s, k, {x - .1, k * 1.462, 2.28}, 1, .30, Made(Surface::Plain, 0xD79A32, .5)); }
	}
	for (int i = 0; i < 3; i++) { const double x = (i - 1) * 3.92; const V3 pipe[] = {{x - .7, 0, 3.60}, {x - .35, 0, 3.78}, {x + .35, 0, 3.78}, {x + .7, 0, 3.60}}; s.Tube(pipe, .09, .09, 12, Chrome); for (double k : {-1.0, 1.0}) s.Lathe({x, k * 1.12, 1.14}, {{.16, 0}, {.16, .55}, {.10, .66}, {0, .68}}, 14, Copper); }
}

void Van(Shape &s)
{
	constexpr double END = 9.0;
	Sled(s, END);
	Hull b;
	b.levels = {Both(1.16, 8.55, 1.42, .45), Both(1.40, 8.62, 1.46, .48), Both(2.90, 8.56, 1.45, .48)};
	b.Top(.82, 1.05, 12, .6);
	b.Skin(s, [](double z) { return z > 2.94 ? Snow : Livery; });
	b.Band(s, 2.88, 2.96, .014, Ivory);
	for (double k : {-1.0, 1.0}) {
		/* Doors that slide along the whole side, and a wide sash of ivory. */
		for (double x : {-4.55, 4.55}) { b.Side(s, k, x - 1.75, x + 1.75, 1.32, 2.80, .20, .012, Coal); b.Side(s, k, x - 1.70, x + 1.70, 1.37, 2.75, .18, .022, Livery.Times(1.12)); b.Side(s, k, x - 1.55, x + 1.55, 2.18, 2.26, .02, .030, Ivory); for (double e : {-.55, .55}) b.Side(s, k, x + e - .26, x + e + .26, 2.36, 2.62, .12, .030, Glass); b.Side(s, k, x - .30, x + .30, 1.92, 1.98, .02, .040, Chrome); }
		b.Side(s, k, -1.75, 1.75, 1.36, 2.76, .30, .012, Ivory); Sign(s, k, {0, k * 1.465, 2.06}, 0, .68, Livery.Times(.8));
		for (double x : {-7.5, 7.5}) for (int i = 0; i < 5; i++) b.Side(s, k, x - .38, x + .38, 1.75 + i * .15, 1.83 + i * .15, .02, .012, Coal);
		b.Side(s, k, -8.0, 8.0, 1.22, 1.27, .01, .012, Glow);
	}
	for (double x : {-5.4, -1.8, 1.8, 5.4}) { s.Box({x - 1.2, -.48, 3.66}, {x + 1.2, .48, 3.80}, Livery.Times(.8), .06); s.Box({x - .9, -.30, 3.79}, {x + .9, .30, 3.81}, Grey, .005); }
	Tails(s, 8.66, .7, 1.9);
}

void Flat(Shape &s)
{
	/* A hood of hoops with a long glass roof. */
	constexpr double END = 9.5, HX = 8.95;
	Sled(s, END);
	Random r(9220);
	const Paint wood = Made(Surface::Wood, 0xC9A06A, .7);
	for (int i = 0; i < 40; i++) { const double x = -HX + i * 2 * HX / 40; s.Box({x + .006, -1.24, 1.155}, {x + 2 * HX / 40 - .006, 1.24, 1.22}, Vary(wood, r, .07), .008); }
	for (int i = 0; i <= 6; i++) {
		const double x = -HX + .10 + i * (2 * HX - .2) / 6;
		std::vector<V3> hoop; const std::vector<V3> arc = Arc(1.42, 3.15, .72, 22);
		hoop.push_back({x, -1.40, 1.12}); for (const V3 &p : arc) hoop.push_back({x, p.y, p.z}); hoop.push_back({x, 1.40, 1.12});
		s.Tube(hoop, .062, .062, 10, Livery);
		for (double k : {-1.0, 1.0}) s.Box({x - .14, k * 1.38 - .07, 1.10}, {x + .14, k * 1.38 + .07, 1.30}, Livery.Times(.8), .025);
	}
	/* Its roof: glass in the middle, and light metal beside it. */
	std::vector<V3> all = Arc(1.42, 3.18, .72, 24), glass(all.begin() + 9, all.begin() + 16), right(all.begin() + 3, all.begin() + 10), left(all.begin() + 15, all.begin() + 22);
	Sheet(s, glass, -HX, HX, .03, Glass, Glass); Sheet(s, right, -HX, HX, .04, Snow, Snow.Times(.8)); Sheet(s, left, -HX, HX, .04, Snow, Snow.Times(.8));
	for (double k : {-1.0, 1.0}) { const V3 a = k < 0 ? right.front() : left.back(); s.Bar({-HX, a.y, a.z}, {HX, a.y, a.z}, .045, .045, 8, Livery); s.Box({-HX, k * 1.38 - .04, 1.12}, {HX, k * 1.38 + .04, 1.34}, Livery, .015); }
	Tails(s, 9.26, 1.0, 1.05);
}

void Tank(Shape &s)
{
	/* A drop that lies on its side. */
	constexpr double END = 8.5;
	Sled(s, END);
	const Paint shiny = Made(Surface::Metal, 0xD9DEDF, .12);
	/* Radius along the drop: round before, and slowly thinner behind. */
	auto radius = [](double x) { const double front = 8.05, back = -8.05, fat = 4.6; if (x >= fat) { const double u = (x - fat) / (front - fat); return 1.33 * std::sqrt(std::max(0.0, 1 - u * u)); } const double u = (fat - x) / (fat - back); return 1.33 * std::pow(std::max(0.0, 1 - std::pow(u, 2.2)), .62); };
	constexpr int N = 64, M = 44;
	auto at = [&](int i, int j, V3 *n) { const double t = Pi * i / N, x = -8.05 * std::cos(t), q = radius(x), a = 2 * Pi * j / M, e = -8.05 * std::cos(Pi * std::clamp(i, 1, N - 1) / N), d = (radius(e + .005) - radius(e - .005)) / .01; *n = Norm(V3{-d, std::cos(a), std::sin(a)}); return V3{x, q * std::cos(a), 1.33 + 1.16 + q * std::sin(a) - (1.33 - q) * .55}; };
	for (int i = 0; i < N; i++) for (int j = 0; j < M; j++) { V3 n[4]; const V3 p = at(i, j, n), q = at(i + 1, j, n + 1), u = at(i + 1, j + 1, n + 2), v = at(i, j + 1, n + 3); const double x = (p.x + q.x) / 2; Facing(s, p, q, u, v, n[0], n[1], n[2], n[3], x > 2.1 && x < 3.5 ? Livery : (x > 1.85 && x < 2.1) || (x > 3.5 && x < 3.75) ? Brass : shiny); }
	for (double x : {-3.6, .6, 5.2}) for (double k : {-1.0, 1.0}) { s.Box({x - .22, k * .85 - .22, 1.10}, {x + .22, k * .85 + .22, 1.50}, Livery.Times(.8), .04); }
	for (double k : {-1.0, 1.0}) { Sign(s, k, {.1, k * (radius(.1) + .012), 2.40}, 2, .62, Livery); const V3 pipe[] = {{-5.0, k * .72, 1.5}, {-5.0, k * 1.05, 1.42}, {-5.0, k * 1.22, 1.30}, {-5.0, k * 1.24, 1.10}}; s.Tube(pipe, .07, .07, 10, Copper); const V3 grip[] = {{-7.6, k * 1.28, 1.12}, {-7.6, k * 1.28, 1.50}, {-7.56, k * 1.28, 1.58}, {-7.48, k * 1.28, 1.62}, {7.48, k * 1.28, 1.62}, {7.56, k * 1.28, 1.58}, {7.6, k * 1.28, 1.50}, {7.6, k * 1.28, 1.12}}; s.Tube(grip, .022, .022, 7, Chrome); }
	s.Lathe({2.8, 0, 3.78}, {{.36, 0}, {.36, .06}, {.28, .10}, {0, .11}}, 24, Chrome);
	Tails(s, 8.24, 1.0, 1.05);
}

void Stable(Shape &s)
{
	/* A stable with round windows without glass, warm wood and a soft roof. */
	constexpr double END = 9.0, HX = 8.60, HY = 1.40, FLOOR = 1.17, EAVES = 2.95;
	Sled(s, END);
	Random r(9230);
	const Paint wood = Made(Surface::Wood, 0xC9A06A, .7);
	s.Box({-HX, -HY + .06, FLOOR - .03}, {HX, HY - .06, FLOOR + .01}, wood.Times(.8), .006);
	for (int i = 0; i < 300; i++) { const double x = r.Around(HX - .2), y = r.Around(HY - .2), a = r.In(0, Pi); s.Beam({x - .10 * std::cos(a), y - .10 * std::sin(a), FLOOR + .022}, {x + .10 * std::cos(a), y + .10 * std::sin(a), FLOOR + r.In(.025, .06)}, {-std::sin(a), std::cos(a), 0}, .02, .010, Vary(Straw, r, .1), .002); }
	for (double k : {-1.0, 1.0}) {
		auto side = [&](double x0, double x1, double z0, double z1, double in, double out, const Paint &p, double bevel) { s.Box({x0, std::min(k * (HY - in), k * (HY + out)), z0}, {x1, std::max(k * (HY - in), k * (HY + out)), z1}, p, bevel); };
		side(-HX, HX, FLOOR - .02, FLOOR + .58, .06, 0, Livery, .012); side(-HX, HX, EAVES - .16, EAVES + .06, .06, .01, Livery, .012);
		constexpr int BAYS = 7;
		const double w = 2 * HX / BAYS, half = w / 2 - .16, mid = (FLOOR + .56 + EAVES - .14) / 2, high = (EAVES - .14 - FLOOR - .56) / 2;
		for (int i = 0; i < BAYS; i++) {
			const double x = -HX + (i + .5) * w;
			/* Wall around an oval opening. */
			constexpr int N = 32;
			auto rim = [&](int j) { const double t = 2 * Pi * j / N, c = std::cos(t), q = std::sin(t); return V3{x + half * std::copysign(std::pow(std::abs(c), .6), c), 0, mid + (high - .03) * std::copysign(std::pow(std::abs(q), .6), q)}; };
			auto edge = [&](int j) { const double t = 2 * Pi * j / N, c = std::cos(t), q = std::sin(t), m = std::max(std::abs(c), std::abs(q)); return V3{x + w / 2 * c / m, 0, mid + (high + .02) * q / m}; };
			const V3 out{0, k, 0};
			for (int j = 0; j < N; j++) { auto on = [&](V3 p, double y) { p.y = k * y; return p; }; Facing(s, on(rim(j), HY - .01), on(rim(j + 1), HY - .01), on(edge(j + 1), HY - .01), on(edge(j), HY - .01), out, out, out, out, Snow); Facing(s, on(rim(j), HY - .06), on(rim(j + 1), HY - .06), on(edge(j + 1), HY - .06), on(edge(j), HY - .06), -out, -out, -out, -out, Snow.Times(.8)); }
			std::vector<V3> ring; for (int j = 0; j <= N; j++) { V3 p = rim(j); p.y = k * (HY - .02); ring.push_back(p); } s.Tube(ring, .045, .045, 8, Livery);
			for (double z : {-.10, .16}) s.Bar({x - half + .02, k * (HY - .04), mid + z}, {x + half - .02, k * (HY - .04), mid + z}, .035, .035, 8, wood);
		}
		Sign(s, k, {0, k * (HY + .015), FLOOR + .29}, 3, .30, Ivory);
	}
	for (double k : {1.0, -1.0}) { const Placed placed(s, k > 0 ? s.at : s.at.Turned(Pi)); std::vector<V3> o{{0, -HY, FLOOR - .02}, {0, HY, FLOOR - .02}, {0, HY, EAVES}}; for (int i = 1; i < 14; i++) { const double t = Pi * i / 14; o.push_back({0, HY * std::cos(t), EAVES + .74 * std::pow(std::sin(t), .75)}); } o.push_back({0, -HY, EAVES}); { const Placed wall(s, s.at.Moved({HX, 0, 0})); s.Plate(o, -.06, 0, Livery); } s.Box({HX - .01, -.62, FLOOR + .1}, {HX + .03, .62, EAVES - .1}, Snow, .015); for (int i = 0; i < 4; i++) s.Box({HX + .02, -.50, FLOOR + .55 + i * .22}, {HX + .045, .50, FLOOR + .67 + i * .22}, Coal, .008); }
	Sheet(s, Arc(HY + .06, EAVES + .04, .78, 22), -HX - .06, HX + .06, .05, Snow, wood);
	for (int i = 0; i < 6; i++) { const double x = -7 + i * 2.8; s.Lathe({x, 0, EAVES + .80}, {{.18, 0}, {.18, .04}, {.27, .05}, {.22, .10}, {0, .12}}, 18, Livery); }
	Tails(s, HX + .02, 1.05, 1.5);
}

} // namespace

void MakeGlideTrain(Shape &s, int i)
{
	switch (i) {
		case piece::GLIDE_SKI: Ski(s); break;
		case piece::MOONBEAM: Moonbeam(s); break;
		case piece::WHISPER: Whisper(s); break;
		case piece::GLACIER: Glacier(s); break;
		case piece::METEOR: Meteor(s); break;
		case piece::GLIDE_COACH: Coach(s); break;
		case piece::GLIDE_HOPPER: Hopper(s); break;
		case piece::GLIDE_SILO: Silo(s); break;
		case piece::GLIDE_VAN: Van(s); break;
		case piece::GLIDE_FLAT: Flat(s); break;
		case piece::GLIDE_TANK: Tank(s); break;
		default: Stable(s); break;
	}
}

} // namespace rv::art
