// Riverfold: models of trams. x = 0 is the front, z = 0 the top of the rails, which lie as deep as the road.
#include "hull.h"

namespace rv::art {

namespace {

using namespace colour;
using namespace vehicle;

const Paint Roof = Made(Surface::Metal, 0xC9C4B4, .55), Curtain = Made(Surface::Cloth, 0xC2553E, .9), Copper = Made(Surface::Metal, 0xC97B4A, .3), Signal = Made(Surface::Plain, 0xB8372C, .5);

/** Bars in front of the wheels that catch what lies on the track. */
void Catcher(Shape &s, double x, double half)
{
	for (int i = 0; i < 9; i++) { const double y = -half + i * half / 4; s.Beam({x, y, .34}, {x + .16, y, .12}, {0, 1, 0}, .035, .02, Black, .004); }
	for (double z : {.12, .34}) s.Bar({x + (z < .2 ? .16 : 0), -half, z}, {x + (z < .2 ? .16 : 0), half, z}, .018, .018, 8, Black);
}

void Hazel(Shape &s)
{
	/* Of 1892: a room between two open ends. 9.2 m, the same on both sides. */
	const double mid = -4.6;
	s.Box({-9.0, -.60, .42}, {-.2, .60, .60}, Black, .02);
	s.Box({-9.05, -1.02, .62}, {-.15, 1.02, .70}, Floor, .015);
	Hull b;
	b.levels = {{.66, -1.75, -7.45, .94, .05}, {.95, -1.75, -7.45, 1.05, .05}, {1.20, -1.75, -7.45, 1.09, .05}, {2.52, -1.75, -7.45, 1.09, .05}};
	b.Skin(s, [](double z) { return z < 1.3 ? Livery : Ivory; });
	b.Band(s, 1.20, 1.48, .012, Livery); b.Band(s, 1.48, 1.52, .030, Brass); b.Band(s, 1.18, 1.21, .024, Brass);
	for (double k : {1.0, -1.0}) {
		for (int i = 0; i < 6; i++) {
			const double x = -2.24 - i * .944;
			b.Window(s, k, x - .36, x + .36, 1.62, 2.22, .06, Oak);
			b.Side(s, k, x - .36, x + .36, 2.28, 2.42, .07, .014, Oak); b.Side(s, k, x - .33, x + .33, 2.305, 2.395, .045, .020, i % 2 == 0 ? Made(Surface::Glass, 0xC98A3A, .15) : Made(Surface::Glass, 0x5A8F6A, .15));
			for (double e : {-1.0, 1.0}) b.Side(s, k, x + e * .29 - .06, x + e * .29 + .06, 1.65, 2.10, 0, .024, Curtain);
		}
		/* A number in a wreath of hazel leaves. */
		b.Side(s, k, mid - .17, mid + .17, .84, 1.12, .13, .02, Ivory); b.Side(s, k, mid - .05, mid + .01, .90, 1.06, .02, .028, Livery); b.Side(s, k, mid + .03, mid + .08, .90, 1.06, .02, .028, Livery);
		for (double e : {-1.0, 1.0}) for (int i = 0; i < 5; i++) { const double a = -.9 + i * .45; const V3 at = b.P(2.5, .98, k) + V3{0, k * .03, 0}; const V3 p{mid + e * (.24 + .03 * std::cos(a)), at.y, .98 + .14 * a}; s.Blob(p, {.035, .012, .05}, 8, Brass); }
		for (double e : {-1.0, 1.0}) b.Side(s, k, mid + e * 1.7 - 1.0, mid + e * 1.7 + 1.0, .92, .94, 0, .014, Brass);
	}
	/* Both ends. */
	for (double e : {1.0, -1.0}) {
		const Placed placed(s, e > 0 ? s.at : s.at.Moved({2 * mid, 0, 0}).Turned(Pi));
		b.EndWindow(s, false, -.92, -.42, 1.62, 2.30, .05, Oak); b.EndWindow(s, false, .42, .92, 1.62, 2.30, .05, Oak);
		b.End(s, false, -.34, .34, .74, 2.40, .04, .014, Oak); b.End(s, false, -.27, .27, 1.50, 2.30, .03, .020, Glass); b.End(s, false, .20, .24, 1.20, 1.40, .01, .03, Brass);
		/* Round board in front, with the lamp, and a place to sit for nobody. */
		{
			Hull d; d.levels = {{.70, -.12, -1.02, 1.0, .72}, {1.66, -.12, -1.02, 1.0, .72}};
			constexpr int N = 24;
			for (int i = 0; i < N; i++) {
				const double u0 = -1.32 + i * 2.64 / N, u1 = u0 + 2.64 / N;
				auto at = [&](double u, double z, double in, V3 *n) { const double t = d.OnEnd(u, z, false), k = u >= 0 ? 1 : -1; *n = d.Out(t, z, k); return d.P(t, z, k) - *n * in; };
				V3 n[4];
				for (int face = 0; face < 2; face++) { const double in = face * .03; const V3 p[] = {at(u0, .72, in, n), at(u1, .72, in, n + 1), at(u1, 1.62, in, n + 2), at(u0, 1.62, in, n + 3)}; const double f = face == 0 ? 1 : -1; Facing(s, p[0], p[1], p[2], p[3], n[0] * f, n[1] * f, n[2] * f, n[3] * f, face == 0 ? Livery : Ivory); }
				V3 m; s.Beam(at(u0, 1.63, .015, &m), at(u1, 1.63, .015, &m), {0, 0, 1}, .03, .06, Brass, .004); s.Beam(at(u0, .80, .0, &m), at(u1, .80, .0, &m), {0, 0, 1}, .03, .035, Brass, .004);
			}
		}
		RoundLamp(s, {-.10, 0, 1.28}, .14, .12, Brass, Light);
		s.Lathe({-.50, .34, .70}, {{.10, 0}, {.10, .82}, {.13, .84}, {.13, .92}, {0, .94}}, 18, Brass); s.Bar({-.50, .34, 1.66}, {-.66, .24, 1.68}, .016, .016, 8, Black); s.Bar({-.66, .24, 1.62}, {-.66, .24, 1.78}, .02, .016, 8, Oak);
		s.Bar({-.62, -.36, .70}, {-.62, -.36, 1.45}, .022, .022, 8, Black); { std::vector<V3> ring; for (int i = 0; i <= 20; i++) { const double a = 2 * Pi * i / 20; ring.push_back({-.62 + .15 * std::cos(a), -.36 + .15 * std::sin(a), 1.47}); } s.Tube(ring, .014, .014, 6, Brass); s.Bar({-.76, -.36, 1.47}, {-.48, -.36, 1.47}, .010, .010, 6, Brass); }
		for (double k : {-1.0, 1.0}) {
			s.Bar({-.62, k * .98, .72}, {-.62, k * .98, 2.62}, .022, .022, 8, Brass); s.Bar({-1.66, k * 1.0, .72}, {-1.66, k * 1.0, 2.62}, .018, .018, 8, Brass);
			s.Box({-1.55, k * .98 - .14, .32}, {-.72, k * .98 + .14, .36}, Floor, .01); for (double x : {-1.45, -.82}) s.Box({x - .015, k * .92 - .02, .34}, {x + .015, k * .92 + .02, .66}, Black, .004);
			RoundLamp(s, {-.36, k * .72, .92}, .045, .05, Brass, Red);
		}
		s.Bar({-.95, -.20, 2.60}, {-.95, -.20, 2.44}, .008, .008, 6, Brass); s.Lathe({-.95, -.20, 2.34}, {{.09, 0}, {.07, .03}, {.045, .09}, {.02, .12}, {0, .13}}, 16, Brass); // The bell.
		Catcher(s, -.42, .80);
	}
	/* Long roof with a raised part and small panes. */
	Hull roof;
	roof.levels = {{2.52, -.12, -9.08, 1.10, .62}, {2.60, -.06, -9.14, 1.15, .66}};
	roof.Top(.20, .62, 6, .6);
	roof.Skin(s, [](double) { return Roof; });
	roof.Band(s, 2.52, 2.60, .012, Livery);
	Hull top;
	top.levels = {{2.72, -1.5, -7.7, .56, .12}, {3.02, -1.5, -7.7, .56, .12}};
	top.Skin(s, [](double) { return Oak; });
	for (double k : {-1.0, 1.0}) for (int i = 0; i < 9; i++) top.Side(s, k, -2.05 - i * .64 - .22, -2.05 - i * .64 + .22, 2.82, 2.98, .03, .012, i % 2 == 0 ? Glass : Made(Surface::Glass, 0xC98A3A, .15));
	Hull cap; cap.levels = {{3.02, -1.38, -7.82, .66, .16}, {3.06, -1.36, -7.84, .68, .16}}; cap.Top(.12, .42, 5, .5); cap.Skin(s, [](double) { return Roof; });
	for (double e : {1.0, -1.0}) { const Placed p(s, e > 0 ? s.at : s.at.Moved({2 * mid, 0, 0}).Turned(Pi)); s.Box({-.42, -.62, 2.82}, {-.36, .62, 3.08}, Oak, .012); s.Box({-.365, -.57, 2.86}, {-.35, .57, 3.04}, Night, .004); for (int i = 0; i < 5; i++) s.Box({-.355, .46 - i * .21 - .13, 2.90}, {-.342, .46 - i * .21, i % 2 == 0 ? 3.0 : 2.97}, Ivory, .003); }
	Person(s, {-.98, -.20, 1.20}, Made(Surface::Cloth, 0x35506E, .9), Made(Surface::Cloth, 0x26364C, .9), true);
	s.Box({-1.12, -.32, .70}, {-.84, -.08, 1.20}, Oak, .02);
	s.Lathe({mid, 0, 3.16}, {{.16, 0}, {.16, .05}, {.07, .08}, {.07, .16}, {0, .17}}, 16, Black);
}

/** Frame with springs around two axles, .95 m before and behind its middle. */
void TramBogie(Shape &s)
{
	for (double k : {-1.0, 1.0}) {
		s.Box({-1.30, k * .98 - .04, .30}, {1.30, k * .98 + .04, .46}, Black, .02);
		for (double x : {-.95, .95}) { s.Box({x - .14, k * .98 - .06, .20}, {x + .14, k * .98 + .07, .50}, Black, .03); s.Bar({x, std::min(k * 1.04, k * 1.07), .36}, {x, std::max(k * 1.04, k * 1.07), .36}, .07, .07, 14, Silver); }
		for (double x : {-.16, .16}) for (int i = 0; i < 6; i++) s.Lathe({x, k * .98, .46 + i * .035}, {{.05, 0}, {.075, .010}, {.075, .020}, {.05, .030}}, 12, Silver);
		s.Beam({-.55, k * .98, .13}, {.55, k * .98, .13}, {0, 1, 0}, .07, .06, Black, .01); for (double x : {-.4, .4}) s.Bar({x, k * .98, .14}, {x, k * .98, .32}, .02, .02, 8, Black);
	}
	for (double x : {-1.27, 0.0, 1.27}) s.Box({x - .05, -.96, .32}, {x + .05, .96, .44}, Black, .015);
}

/** Arms that press a bar against the wire. z = 0 is the roof, and the bar is 1.9 m higher. */
void Pantograph(Shape &s)
{
	for (double x : {-.62, .62}) s.Box({x - .03, -.62, .04}, {x + .03, .62, .09}, Black, .008);
	for (double k : {-1.0, 1.0}) {
		s.Box({-.66, k * .58 - .03, .05}, {.66, k * .58 + .03, .10}, Black, .008); for (double x : {-.5, .5}) s.Lathe({x, k * .58, -.06}, {{.05, 0}, {.07, .02}, {.04, .035}, {.07, .05}, {.04, .065}, {.05, .11}}, 12, Made(Surface::Plain, 0x9C4B2E, .3));
		const Paint red = Made(Surface::Metal, 0xC23B2C, .4);
		s.Bar({-.55, k * .52, .12}, {.62, k * .30, 1.02}, .028, .022, 8, red); s.Bar({.62, k * .30, 1.02}, {.0, k * .22, 1.80}, .022, .018, 8, red);
		s.Bar({-.55, k * .40, .20}, {.60, k * .24, .92}, .010, .010, 6, Black);
	}
	s.Bar({.62, -.34, 1.02}, {.62, .34, 1.02}, .024, .024, 8, Black); s.Bar({-.55, -.56, .12}, {-.55, .56, .12}, .035, .035, 10, Black);
	for (double x : {-.12, .12}) { const V3 bow[] = {{x, -.88, 1.70}, {x, -.70, 1.84}, {x, -.50, 1.88}, {x, .50, 1.88}, {x, .70, 1.84}, {x, .88, 1.70}}; s.Tube(bow, .018, .018, 8, Black); s.Box({x - .02, -.48, 1.885}, {x + .02, .48, 1.905}, Copper, .004); }
	for (double y : {-.24, .24}) s.Bar({-.12, y, 1.86}, {.12, y, 1.86}, .014, .014, 6, Black);
	s.Bar({0, -.30, 1.80}, {0, .30, 1.80}, .018, .018, 8, Black);
}

/** Pole with a small wheel. It leans to -x. z = 0 is the roof, and the wheel is 1.95 m higher. */
void TrolleyPole(Shape &s)
{
	s.Lathe({0, 0, 0}, {{.12, 0}, {.12, .06}, {.06, .09}, {.06, .2}, {0, .21}}, 16, Black);
	s.Bar({.35, 0, .16}, {-3.2, 0, 1.86}, .028, .016, 10, Black); for (double y : {-.05, .05}) s.Bar({.35, y, .12}, {-.5, y * .5, .55}, .012, .012, 6, Silver);
	{ const Placed p(s, AlongY(s.at.Moved({-3.24, 0, 1.90}))); s.Lathe({0, 0, -.02}, {{0, 0}, {.06, 0}, {.045, .02}, {.06, .04}, {0, .04}}, 16, Brass); }
	const V3 rope[] = {{-3.1, .03, 1.80}, {-3.5, .05, 1.0}, {-3.9, .06, .0}, {-4.05, .06, -.6}}; s.Tube(rope, .007, .007, 5, Made(Surface::Cloth, 0xC9B48A, .9));
}

/** Rubber lip, lamps and a coupling at the end of a tram. */
void Nose(Shape &s, const Hull &h, bool back, double z, double u, bool red_only)
{
	for (double k : {-1.0, 1.0}) {
		const double t = h.OnEnd(k * u, z, back); const V3 at = h.P(t, z, k);
		if (!red_only) RoundLamp(s, at + V3{back ? -.02 : .02, 0, 0}, .10, .09, Chrome, Light, back);
		const double v = u + .24; RoundLamp(s, h.P(h.OnEnd(k * v, z, back), z, k), .055, .06, Chrome, Red, back);
	}
}

void Linden(Shape &s)
{
	/* Of 1926, with sliding doors. 14 m, the same on both ends. */
	Hull b;
	b.levels = {{.30, -.20, -13.80, .98, .55}, {.42, -.10, -13.90, 1.08, .62}, {1.22, -.06, -13.94, 1.14, .66}, {1.34, -.08, -13.92, 1.14, .66}, {2.60, -.30, -13.70, 1.11, .66}};
	b.Top(.34, .60, 8, 1.1);
	b.Skin(s, [](double z) { return z > 2.62 ? Roof : z > 1.3 ? Ivory : Livery; });
	b.Band(s, 1.26, 1.31, .024, Brass); b.Band(s, .52, .55, .014, Ivory); b.Band(s, 2.55, 2.62, .026, Livery);
	for (double k : {1.0, -1.0}) {
		for (double x : {-3.4, -10.6}) b.Side(s, k, x - 1.35, x + 1.35, .29, .62, .10, .004, Night);
		for (int i = 0; i < 9; i++) {
			const double x = -1.60 - i * 1.35;
			if (i == 2 || i == 6) continue;
			b.Window(s, k, x - .52, x + .52, 1.52, 2.38, .10, Oak); b.Side(s, k, x - .52, x + .52, 2.12, 2.145, 0, .028, Oak);
		}
		for (double x : {-4.30, -9.70}) Doorway(s, b, k, x, 1.15, .42, 2.44);
		/* Leaves of a lime tree along the side. */
		for (int i = 0; i < 7; i++) { const double x = -5.8 - i * .4; const V3 p = b.P(b.OnSide(x, .92), .92, k) + V3{0, k * .012, 0}; const double e = i % 2 == 0 ? 1 : -1; s.Blob(p + V3{0, 0, e * .07}, {.055, .008, .075}, 10, Ivory); if (i == 3) s.Bar(p + V3{-1.4, 0, 0}, p + V3{1.4, 0, 0}, .010, .010, 6, Ivory); }
	}
	for (bool back : {false, true}) {
		b.EndWindow(s, back, -.34, .34, 1.50, 2.36, .08, Oak); for (double k : {-1.0, 1.0}) b.EndWindow(s, back, k > 0 ? .42 : -1.02, k > 0 ? 1.02 : -.42, 1.50, 2.36, .08, Oak);
		{ const V3 at = b.P(back ? 5 : 0, 1.02, 1); RoundLamp(s, at + V3{back ? -.03 : .03, 0, 0}, .17, .14, Brass, Light, back); }
		for (double k : {-1.0, 1.0}) { const double v = .62; RoundLamp(s, b.P(b.OnEnd(k * v, .80, back), .80, k), .06, .06, Brass, Red, back); }
		{ const Placed p(s, back ? s.at.Moved({-14, 0, 0}).Turned(Pi) : s.at); s.Box({-.62, -.52, 2.86}, {-.52, .52, 3.16}, Livery, .02); s.Box({-.525, -.47, 2.90}, {-.508, .47, 3.12}, Night, .005); for (int i = 0; i < 5; i++) s.Box({-.512, .38 - i * .18 - .12, 2.95}, {-.500, .38 - i * .18, i % 2 == 0 ? 3.07 : 3.03}, Ivory, .003); Catcher(s, -.42, .72); s.Bar({-.20, 0, .40}, {.0, 0, .40}, .06, .06, 12, Black); s.Box({-.06, -.12, .33}, {.0, .12, .47}, Black, .02); }
	}
	Hull top; top.levels = {{2.86, -3.0, -11.0, .50, .14}, {3.02, -3.0, -11.0, .50, .14}}; top.Top(.08, .20, 4, .8); top.Skin(s, [](double) { return Roof; });
	for (double k : {-1.0, 1.0}) for (int i = 0; i < 10; i++) top.Side(s, k, -3.6 - i * .75 - .2, -3.6 - i * .75 + .2, 2.90, 2.99, .02, .012, Black);
}

/** Half of a tram with a joint. `back` is the half behind it. */
void Maple(Shape &s, bool back)
{
	const double x0 = back ? -10.15 : -.06, x1 = back ? -19.54 : -9.45;
	auto level = [&](double z, double half, double in, double round) { return Level{z, back ? x0 : x0 - in, back ? x1 + in : x1, half, round}; };
	Hull b;
	/* Only its free end is round: the other one goes far into the joint. */
	const double r = .42;
	b.levels = {level(.28, 1.02, .16, r), level(.40, 1.12, .05, r), level(1.10, 1.16, .0, r), level(1.28, 1.16, .02, r), level(2.60, 1.12, .30, r)};
	b.Top(.32, .46, 8, .8);
	b.Skin(s, [](double z) { return z > 2.66 ? Roof : z > 1.2 ? Ivory : Livery; });
	b.Band(s, 1.16, 1.22, .016, Chrome);
	for (double k : {1.0, -1.0}) {
		const double bogie = back ? -16.7 : -2.9; b.Side(s, k, bogie - 1.35, bogie + 1.35, .27, .62, .12, .004, Night);
		b.Side(s, k, x1 + (back ? 1.0 : .5), x0 - (back ? .5 : 1.0), .78, .90, .05, .010, Ivory);
		const double a = back ? -18.95 : -9.0, c = back ? -10.62 : -.75; const int n = 7; const double wide = (c - a) / n;
		for (int i = 0; i < n; i++) { const double w0 = a + i * wide + .05, w1 = a + (i + 1) * wide - .05; b.Window(s, k, w0, w1, 1.42, 2.38, .12, Rubber); if (i % 2 == 0) b.Side(s, k, w0 + .02, w1 - .02, 2.10, 2.12, 0, .028, Chrome); }
		/* A leaf of a maple tree. */
		{ const double x = back ? -12.2 : -7.2; const V3 p = b.P(b.OnSide(x, .82), .82, k); const V3 out{0, k, 0}; const Paint leaf = Made(Surface::Plain, 0xE2702E, .5); std::vector<V3> ring; const double q[] = {.20, .09, .17, .08, .13, .05, .13, .08, .17, .09}; for (int i = 0; i < 10; i++) { const double t = Pi / 2 + 2 * Pi * i / 10; ring.push_back(p + V3{q[i] * std::cos(t), k * .022, q[i] * std::sin(t) + .02}); } const V3 m = p + V3{0, k * .022, 0}; for (int i = 0; i < 10; i++) { const V3 u = ring[i], v = ring[(i + 1) % 10]; if (Dot(Cross(u - m, v - m), out) > 0) s.Tri(m, u, v, leaf); else s.Tri(m, v, u, leaf); } }
	}
	if (back) { Doorway(s, b, -1, -13.0, 1.25, .40, 2.44); Doorway(s, b, -1, -18.1, 1.0, .40, 2.44); }
	else { Doorway(s, b, -1, -1.35, 1.0, .40, 2.44); Doorway(s, b, -1, -6.2, 1.25, .40, 2.44); }
	if (!back) {
		b.EndWindow(s, false, -1.06, 1.06, 1.38, 2.42, .20, Rubber); Wiper(s, b, -.30, 1.38, .30);
		Board(s, b, false, .46, 2.52, 2.68, Ivory, Chrome); Nose(s, b, false, .86, .62, false);
		RoundLamp(s, b.P(0, 1.02, 1) + V3{.02, 0, 0}, .13, .10, Chrome, Light);
		for (double k : {-1.0, 1.0}) Mirror(s, {-.38, k * 1.10, 2.10}, k, .18);
		Catcher(s, -.40, .8);
	} else {
		b.EndWindow(s, true, -.95, .95, 1.42, 2.36, .20, Rubber); Nose(s, b, true, .86, .50, true); Board(s, b, true, .26, 2.44, 2.58, Ivory, Chrome);
	}
	s.Box({back ? -19.6 : -.35, -.10, .36}, {back ? -19.35 : 0, .10, .50}, Black, .02);
	for (double x : back ? std::vector<double>{-12.6, -15.4} : std::vector<double>{-3.2, -7.6}) { s.Box({x - .55, -.40, 2.94}, {x + .55, .40, 3.10}, Roof, .04); for (int i = 0; i < 5; i++) s.Box({x - .45 + i * .20, -.41, 2.98}, {x - .35 + i * .20, .41, 3.06}, Black, .004); }
}

void TramJoint(Shape &s)
{
	const Paint cloth = Made(Surface::Cloth, 0x3A3B40, .9);
	for (int i = 0; i < 12; i++) {
		const double x = -.46 + i * .92 / 12, in = i % 2 == 0 ? 0 : .06;
		Hull rib; rib.levels = {{.34 + in, x + .92 / 12, x, 1.06 - in, .01}, {2.50, x + .92 / 12, x, 1.06 - in, .01}}; rib.Top(.30 - in, .30, 5, 0);
		rib.Skin(s, [&](double) { return i % 2 == 0 ? cloth : cloth.Times(.55); });
	}
}

void SilverBirch(Shape &s)
{
	/* One half, 13.5 m. The other one is the same, turned around. */
	Hull b;
	b.levels = {{.16, -.55, -13.10, 1.08, .34}, {.30, -.30, -13.10, 1.17, .42}, {.80, -.08, -13.10, 1.20, .48}, {1.05, -.06, -13.10, 1.20, .50}, {1.40, -.24, -13.10, 1.20, .50}, {2.60, -1.10, -13.10, 1.17, .50}, {2.86, -1.42, -13.10, 1.14, .48}};
	b.Top(.24, .34, 7, .9);
	b.Skin(s, [](double z) { return z > 2.9 ? Ivory : z < .42 ? Livery : Ivory; });
	for (double k : {1.0, -1.0}) {
		b.Side(s, k, -4.55, -1.85, .15, .58, .12, .005, Night);
		/* One dark band of glass, that runs into the pane in front. */
		b.Side(s, k, -13.02, -1.05, 1.12, 2.62, .08, .010, Rubber);
		for (int i = 0; i < 8; i++) { const double w1 = -1.95 - i * 1.36, w0 = w1 - 1.29; b.Side(s, k, w0, w1, 1.17, 2.57, .08, .018, Glass); if (i % 3 == 1) b.Side(s, k, w0 + .03, w1 - .03, 2.22, 2.235, 0, .026, Silver); }
		b.Side(s, k, -1.88, -1.12, 1.20, 2.10, .08, .018, Glass);
		/* Lines like the bark of a birch. */
		Random r(16400);
		for (int i = 0; i < 30; i++) { const double x = -5.0 - r.Unit() * 7.9, z = .50 + r.Unit() * .50, l = r.In(.08, .30); b.Side(s, k, x - l / 2, x + l / 2, z, z + r.In(.012, .03), .005, .008 + i * .0001, Made(Surface::Plain, 0x55575A, .6)); }
		b.Side(s, k, -13.05, -.9, .36, .42, 0, .014, Livery);
		for (double x : {-5.65, -10.3}) { b.Side(s, k, x - .78, x + .78, .30, 2.66, .06, .021, Livery); Doorway(s, b, k, x, 1.35, .34, 2.52); }
		b.End(s, false, k > 0 ? .56 : -1.10, k > 0 ? 1.10 : -.56, .72, .90, .08, .012, Black); for (double u : {.70, .92}) RoundLamp(s, b.P(b.OnEnd(k * u, .81, false), .81, k) + V3{.02, 0, 0}, .07, .05, Silver, Light); b.End(s, false, k > 0 ? 1.0 : -1.22, k > 0 ? 1.22 : -1.0, .60, .67, .02, .022, Red);
	}
	b.End(s, false, -1.30, 1.30, 1.14, 2.84, .26, .012, Rubber); b.End(s, false, -1.24, 1.24, 1.20, 2.48, .20, .020, Glass);
	Board(s, b, false, .62, 2.56, 2.74, Amber, Rubber); Wiper(s, b, -.10, 1.20, .42);
	b.End(s, false, -.95, .95, .28, .50, .08, .02, Black);
	/* Boxes with machines under the edge of the roof. */
	for (double x : {-4.2, -9.8}) { Hull p; p.levels = {{3.02, x + 1.5, x - 1.5, .86, .2}, {3.26, x + 1.42, x - 1.42, .84, .2}}; p.Top(.07, .14, 4); p.Skin(s, [](double) { return Silver; }); for (double k : {-1.0, 1.0}) for (int i = 0; i < 7; i++) p.Side(s, k, x - 1.05 + i * .32 - .10, x - 1.05 + i * .32 + .10, 3.06, 3.22, .02, .012, Black); }
}

void GoodsTram(Shape &s)
{
	/* Goods tram of 1900 with a cab at both ends. 13 m, with the deck from 2.6 m to 10.4 m, 1.0 m high. */
	for (double y : {-.55, .55}) s.Box({-12.8, y - .07, .68}, {-.2, y + .07, .94}, Black, .012);
	for (double x = -1.2; x > -12.5; x -= 1.18) s.Box({x - .05, -.5, .70}, {x + .05, .5, .88}, Black, .01);
	for (double k : {-1.0, 1.0}) { s.Bar({-4.9, k * .55, .68}, {-6.0, k * .55, .46}, .02, .02, 6, Black); s.Bar({-6.0, k * .55, .46}, {-7.0, k * .55, .46}, .02, .02, 6, Black); s.Bar({-7.0, k * .55, .46}, {-8.1, k * .55, .68}, .02, .02, 6, Black); }
	for (bool back : {false, true}) {
		const Placed p(s, back ? s.at.Moved({-13, 0, 0}).Turned(Pi) : s.at);
		Hull b;
		b.levels = {{.40, -.16, -2.50, 1.02, .22}, {.55, -.08, -2.50, 1.12, .26}, {1.50, -.08, -2.50, 1.14, .26}, {2.66, -.10, -2.50, 1.14, .26}};
		b.Skin(s, [](double z) { return z > 1.55 ? Ivory : Livery; });
		b.Band(s, 1.50, 1.56, .022, Brass); b.Band(s, .66, .69, .014, Ivory);
		Hull roof; roof.levels = {{2.66, .02, -2.60, 1.22, .34}, {2.72, .06, -2.64, 1.26, .36}}; roof.Top(.24, .60, 6, .5); roof.Skin(s, [](double) { return Roof; });
		b.EndWindow(s, false, -.30, .30, 1.70, 2.46, .06, Oak); for (double k : {-1.0, 1.0}) b.EndWindow(s, false, k > 0 ? .38 : -.96, k > 0 ? .96 : -.38, 1.70, 2.46, .06, Oak);
		b.EndWindow(s, true, -.60, .60, 1.80, 2.40, .05, Oak);
		for (double k : {-1.0, 1.0}) {
			b.Side(s, k, -2.36, -1.62, .56, 2.56, .04, .012, Livery.Times(.93)); b.Window(s, k, -2.26, -1.72, 1.72, 2.44, .05, Oak); b.Side(s, k, -1.72, -1.68, 1.30, 1.44, .01, .034, Brass); b.Window(s, k, -1.40, -.60, 1.72, 2.44, .06, Oak);
			s.Box({-2.30, k * 1.12 - .10, .28}, {-1.68, k * 1.12 + .12, .32}, Floor, .008); for (double x : {-2.42, -1.56}) s.Bar({x, k * 1.17, .9}, {x, k * 1.17, 1.8}, .014, .014, 8, Brass);
			RoundLamp(s, b.P(b.OnEnd(k * .84, .92, false), .92, k), .055, .06, Brass, Red);
		}
		RoundLamp(s, {-.05, 0, 1.12}, .16, .13, Brass, Light);
		s.Box({-.14, -1.05, .44}, {-.02, 1.05, .62}, Signal, .02); s.Bar({-.05, 0, .52}, {.0, 0, .52}, .06, .06, 12, Black);
		Catcher(s, -.42, .8);
	}
	/* A frame over the front cab carries the pantograph. */
	for (double x : {-.9, -2.1}) s.Box({x - .04, -.66, 2.92}, {x + .04, .66, 3.0}, Black, .01);
}

} // namespace

void MakeRoadTram(Shape &s, int i)
{
	switch (i) {
		case piece::HAZEL_TRAM: Hazel(s); break;
		case piece::LINDEN_TRAM: Linden(s); break;
		case piece::MAPLE_TRAM: Maple(s, false); break;
		case piece::MAPLE_TRAM_BACK: Maple(s, true); break;
		case piece::BIRCH_TRAM: SilverBirch(s); break;
		case piece::OAK_TRAM: GoodsTram(s); break;
		case piece::TRAM_JOINT: TramJoint(s); break;
		case piece::TRAM_BOGIE: TramBogie(s); break;
		case piece::PANTOGRAPH: Pantograph(s); break;
		default: TrolleyPole(s); break;
	}
}

} // namespace rv::art
