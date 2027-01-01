// Riverfold: diesel and electric locomotives, and trains without one. x points forward, y to the left, and z = 0 is the top of the rails.
#include "hull.h"
#include "rail_kit.h"

namespace rv::art {

using namespace railyard;

namespace {

using namespace colour;
using rail::Livery, rail::Black, rail::Lining, rail::Signal, rail::Copper, rail::Steel, rail::Pale, rail::Roofing;
using vehicle::Ivory, vehicle::Chrome, vehicle::Silver, vehicle::Night, vehicle::Red, vehicle::Rubber;

const Paint Grey = Made(Surface::Metal, 0x6E767B, .5), Warm = Made(Surface::Metal, 0xCFC8B8, .5);

/** The same on both ends. */
Level Both(double z, double end, double half, double round) { return {z, end, -end, half, round}; }

/** Frame for wheels at `xs`, with a box and a spring for each. */
void Wheels(Shape &s, std::initializer_list<double> xs, double r, double half, const Paint &spring)
{
	const double low = r - .10, high = r + .24;
	for (double k : {-1.0, 1.0}) {
		s.Box({-half, k * 1.02 - .045, high - .10}, {half, k * 1.02 + .045, high + .06}, Black.Times(1.15), .02);
		for (double x : xs) {
			s.Box({x - .15, k * 1.03 - .10, low - .08}, {x + .15, k * 1.03 + .10, low + .22}, Black.Times(1.35), .035);
			s.Lathe({x, k * 1.0, 0}, {{0, low + .22}, {.05, low + .22}, {.05, high - .08}, {0, high - .08}}, 10, Black);
			{ const Placed cap(s, AlongY(s.at.Moved({x, k * 1.13, r}))); s.Lathe({0, 0, 0}, {{0, k > 0 ? 0 : -.05}, {k > 0 ? .10 : .07, k > 0 ? 0 : -.05}, {k > 0 ? .07 : .10, k > 0 ? .05 : 0}, {0, k > 0 ? .05 : 0}}, 14, Steel.Times(.8)); }
			for (double e : {-1.0, 1.0}) {
				std::vector<V3> coil;
				for (int i = 0; i <= 32; i++) { const double t = i * Pi / 4; coil.push_back({x + e * .27 + .07 * std::cos(t), k * 1.02 + .07 * std::sin(t), low + .02 + (high - .12 - low) * i / 32}); }
				s.Tube(coil, .017, .017, 5, spring);
				s.Box({x + e * .27 - .10, k * 1.02 - .10, low - .02}, {x + e * .27 + .10, k * 1.02 + .10, low + .02}, Black, .008);
			}
			s.Box({x + (x < 0 ? 1 : -1) * (r + .06) - .035, k * .75 - .05, r - .22}, {x + (x < 0 ? 1 : -1) * (r + .06) + .035, k * .75 + .05, r + .16}, Black.Times(1.3), .012); // Brake.
		}
		s.Bar({-half + .3, k * 1.10, high - .02}, {-.15, k * 1.12, low + .20}, .032, .032, 8, Steel); // Damper.
	}
	for (double x : {-half + .04, half - .04}) s.Box({x - .04, -1.0, high - .08}, {x + .04, 1.0, high + .04}, Black, .015);
	s.Box({-.28, -1.0, high - .02}, {.28, 1.0, high + .10}, Black, .02);
	s.Lathe({0, 0, high + .09}, {{.30, 0}, {.30, .05}, {.18, .10}, {0, .10}}, 20, Steel);
}

} // namespace
namespace railyard {
/** Beams and floor below a body, and a box or a tank in the middle. */
void Below(Shape &s, double beam, double floor, double tank, double low, const Paint &paint)
{
	for (double k : {-1.0, 1.0}) s.Box({-beam + .1, k * .85 - .10, floor - .24}, {beam - .1, k * .85 + .10, floor - .03}, Black, .02);
	s.Box({-beam + .06, -1.24, floor - .06}, {beam - .06, 1.24, floor + .06}, Black, .015);
	if (tank <= 0) return;
	Hull t;
	t.levels = {Both(low, tank - .10, 1.10, .10), Both(low + .10, tank, 1.26, .10), Both(floor - .08, tank, 1.30, .10)};
	t.Skin(s, [&](double) { return paint; });
	s.Box({-tank + .2, -1.0, low + .001}, {tank - .2, 1.0, low + .05}, paint.Times(.7), .01);
	for (double k : {-1.0, 1.0}) { for (double x : {-tank * .5, 0.0, tank * .5}) t.Side(s, k, x - .02, x + .02, low + .12, floor - .10, 0, .02, paint.Times(.7)); t.Side(s, k, tank * .62, tank * .62 + .22, floor - .34, floor - .16, .05, .03, Signal); }
}
}
namespace {

} // namespace
namespace railyard {
/** Slats that let the air through. */
void Vent(Shape &s, const Hull &h, double k, double x0, double x1, double z0, double z1, const Paint &slat)
{
	h.Side(s, k, x0 - .03, x1 + .03, z0 - .03, z1 + .03, .03, .012, slat.Times(.75));
	h.Side(s, k, x0, x1, z0, z1, 0, .017, Night);
	const int n = std::max(2, static_cast<int>((z1 - z0) / .085));
	for (int i = 0; i < n; i++) { const double z = z0 + (i + .5) * (z1 - z0) / n; h.Side(s, k, x0 + .01, x1 - .01, z - .020, z + .020, 0, .032, slat); }
}
}
namespace {
void Porthole(Shape &s, const Hull &h, double k, double x, double z, double r, const Paint &rim) { h.Side(s, k, x - r - .045, x + r + .045, z - r - .045, z + r + .045, r * .94 + .04, .018, rim); h.Side(s, k, x - r, x + r, z - r, z + r, r * .93, .026, Glass); }

} // namespace
namespace railyard {
/** Door of a cab with a window, bars to hold, and steps. */
void CabDoor(Shape &s, const Hull &h, double k, double x, double low, double high, const Paint &paint, const Paint &rim, double foot)
{
	h.Side(s, k, x - .33, x + .33, low, high, .06, .010, Night);
	h.Side(s, k, x - .31, x + .31, low + .02, high - .02, .05, .016, paint);
	h.Side(s, k, x - .20, x + .20, high - .72, high - .14, .06, .022, rim);
	h.Side(s, k, x - .17, x + .17, high - .69, high - .17, .04, .028, Glass);
	h.Side(s, k, x + .18, x + .27, (low + high) / 2 - .02, (low + high) / 2 + .02, .01, .045, Chrome);
	for (double e : {-.42, .42}) {
		const double z0 = low + .12, z1 = high - .55;
		const V3 a = h.P(h.OnSide(x + e, z0), z0, k), b = h.P(h.OnSide(x + e, z1), z1, k), off{0, k * .034, 0};
		const V3 bar[] = {a, a + off + V3{0, 0, .03}, b + off - V3{0, 0, .03}, b};
		s.Tube(bar, .014, .014, 7, Chrome);
	}
	const double y = k * 1.28;
	for (double z = foot; z < low - .12; z += .30) s.Box({x - .24, y - .11, z}, {x + .24, y + .11, z + .03}, Grey, .008);
	for (double e : {-.24, .24}) s.Box({x + e - .015, y - .03, foot}, {x + e + .015, y + .03, low - .02}, Black, .005);
}
}
namespace {

} // namespace
namespace railyard {
void Horns(Shape &s, V3 at) { for (double y : {-.10, .10}) { const Placed p(s, FaceForward(s.at.Moved(at + V3{0, y, 0}))); s.Lathe({0, 0, 0}, {{0, 0}, {.03, .01}, {.025, .16}, {.04, .26 + y * .4}, {.075, .33 + y * .4}, {.05, .33 + y * .4}, {0, .24 + y * .4}}, 14, Brass); } s.Box(at + V3{.02, -.14, -.10}, at + V3{.10, .14, -.02}, Black, .01); }
}
namespace {

} // namespace
namespace railyard {
/** Fan below a grille, on a flat place of a roof. */
void Fan(Shape &s, double x, double y, double z, double r)
{
	s.Lathe({x, y, z}, {{r + .05, -.10}, {r + .05, .05}, {r, .06}, {r, -.02}, {0, -.02}}, 32, Grey);
	for (int i = 0; i < 7; i++) { const double t = 2 * Pi * i / 7; s.Beam({x + .08 * std::cos(t), y + .08 * std::sin(t), z + .012}, {x + (r - .03) * std::cos(t), y + (r - .03) * std::sin(t), z + .012}, {-std::sin(t), std::cos(t), .35}, .16, .014, Black.Times(1.5), .003); }
	s.Lathe({x, y, z - .02}, {{.10, 0}, {.10, .05}, {0, .06}}, 16, Grey);
	for (double q : {.35, .7}) { std::vector<V3> ring; for (int i = 0; i <= 28; i++) { const double t = 2 * Pi * i / 28; ring.push_back({x + r * q * std::cos(t), y + r * q * std::sin(t), z + .062}); } s.Tube(ring, .008, .008, 5, Silver); }
	for (int i = 0; i < 3; i++) { const double t = Pi * i / 3; s.Bar({x - r * std::cos(t), y - r * std::sin(t), z + .056}, {x + r * std::cos(t), y + r * std::sin(t), z + .056}, .010, .010, 5, Silver, false); }
}
}
namespace {
void Exhaust(Shape &s, double x, double z, double wide) { for (double y : {-.14, .14}) { s.Box({x - wide, y - .09, z - .10}, {x + wide, y + .09, z + .10}, Black.Times(1.2), .03); s.Box({x - wide + .04, y - .05, z + .098}, {x + wide - .04, y + .05, z + .106}, Night, .002); } }

} // namespace
namespace railyard {
/** Lamps, buffers and a plough, at both ends. `u` and `z` are their place on the end. */
void Lights(Shape &s, const Hull &h, bool back, double u, double z, double r, const Paint &shell, bool pairs)
{
	for (double k : {-1.0, 1.0}) {
		const V3 at = h.P(h.OnEnd(u, z, back), z, k);
		RoundLamp(s, at + V3{back ? -.02 : .02, 0, 0}, r, .16, shell, Light, back);
		if (pairs) { const V3 at2 = h.P(h.OnEnd(u - r * 2.3, z, back), z, k); RoundLamp(s, at2 + V3{back ? -.02 : .02, 0, 0}, r * .75, .14, shell, Red, back); }
	}
}
}
namespace {
} // namespace
namespace railyard {
void Plough(Shape &s, double x, const Paint &paint)
{
	for (double e : {1.0, -1.0}) {
		const Placed p(s, e > 0 ? s.at : s.at.Turned(Pi));
		for (double k : {-1.0, 1.0}) {
			const V3 a{x, 0, .16}, b{x - .40, k * 1.20, .16}, c{x - .50, k * 1.22, .72}, d{x - .14, 0, .72};
			if (k > 0) { s.Quad(a, b, c, d, paint); s.Quad(a - V3{.03, 0, 0}, d - V3{.03, 0, 0}, c - V3{.03, 0, 0}, b - V3{.03, 0, 0}, paint.Times(.6)); }
			else { s.Quad(b, a, d, c, paint); s.Quad(a - V3{.03, 0, 0}, b - V3{.03, 0, 0}, c - V3{.03, 0, 0}, d - V3{.03, 0, 0}, paint.Times(.6)); }
			s.Box({x - .60, k * .62 - .03, .55}, {x - .30, k * .62 + .03, 1.02}, Black, .01);
		}
	}
}
}
namespace {

void Lantern(Shape &s)
{
	/* Smooth railcar with a lamp on each forehead. */
	constexpr double END = 9.5, BEAM = 9.07, LOW = .92;
	Below(s, 8.6, 1.10, 0, 0, Black);
	Ends(s, END, BEAM, false);
	Hull b;
	b.levels = {Both(LOW, 8.98, 1.34, 1.05), Both(LOW + .10, 9.04, 1.40, 1.10), Both(1.60, 9.08, 1.43, 1.12), Both(2.10, 9.02, 1.43, 1.12), Both(3.02, 8.62, 1.38, 1.10)};
	b.Top(.62, .92, 10, 1.25);
	b.Skin(s, [](double z) { return z > 3.05 ? Silver : z > 1.98 ? Ivory : Livery; });
	b.Band(s, 1.95, 2.01, .014, Brass);
	b.Band(s, 1.42, 1.46, .010, Ivory); b.Band(s, 1.32, 1.36, .010, Ivory); b.Band(s, 1.22, 1.26, .010, Ivory);
	b.Band(s, 3.00, 3.06, .022, Livery);
	b.Band(s, LOW + .02, LOW + .07, .012, Black);
	for (double k : {-1.0, 1.0}) {
		for (double x : {-6.5, 6.5}) b.Side(s, k, x - 1.65, x + 1.65, LOW, 1.13, .10, .008, Night);
		for (int i = 0; i < 9; i++) { const double x = -4.80 + i * 1.20; b.Window(s, k, x - .47, x + .47, 2.14, 2.88, .14, Oak); b.Side(s, k, x - .47, x + .47, 2.62, 2.645, 0, .030, Oak); for (double e : {-1.0, 1.0}) b.Side(s, k, std::min(x + e * .46, x + e * .34), std::max(x + e * .46, x + e * .34), 2.18, 2.60, .02, .024, Made(Surface::Cloth, 0xC2503F, .9)); }
		for (double x : {-6.35, 6.35}) {
			b.Side(s, k, x - 0.555, x + 0.555, 1.13, 2.95, .06, .010, Night);
			for (double e : {-1.0, 1.0}) { const double c = x + e * .265; b.Side(s, k, c - .245, c + .245, 1.18, 2.88, .04, .020, Livery); b.Side(s, k, c - .16, c + .16, 2.10, 2.76, .06, .026, Glass); b.Side(s, k, x + e * .05 - .015, x + e * .05 + .015, 1.75, 1.95, .01, .040, Brass); }
			for (double z : {.50, .80}) s.Box({x - .46, k * 1.28 - .13, z}, {x + .46, k * 1.28 + .13, z + .035}, Oak, .01);
			for (double e : {-.40, .40}) s.Box({x + e - .015, k * 1.24 - .02, .50}, {x + e + .015, k * 1.24 + .02, 1.0}, Black, .005);
			b.Window(s, k, x + (x > 0 ? 1 : -1) * 1.20 - .34, x + (x > 0 ? 1 : -1) * 1.20 + .34, 2.14, 2.84, .12, Oak);
		}
		b.Side(s, k, -.8, .8, 1.55, 1.78, .04, .014, Brass); b.Side(s, k, -.76, .76, 1.575, 1.755, .03, .021, Signal);
		Vent(s, b, k, 3.6, 4.6, 1.52, 1.85, Livery.Times(.9)); Vent(s, b, k, -4.6, -3.6, 1.52, 1.85, Livery.Times(.9));
	}
	for (bool back : {false, true}) {
		for (double k : {-1.0, 1.0}) { b.EndWindow(s, back, k > 0 ? .05 : -.62, k > 0 ? .62 : -.05, 2.16, 2.84, .10, Brass); b.EndWindow(s, back, k > 0 ? .74 : -1.36, k > 0 ? 1.36 : -.74, 2.18, 2.82, .12, Brass); }
		Lights(s, b, back, .72, 1.68, .15, Brass, false);
		{ const V3 at = b.P(back ? 5 : 0, 3.36, 1); RoundLamp(s, at + V3{back ? -.05 : .05, 0, .02}, .17, .24, Brass, Light, back); }
		b.End(s, back, -.42, .42, 1.52, 1.84, .06, .014, Night);
		for (int i = 0; i < 6; i++) b.End(s, back, -.38 + i * .152 - .012, -.38 + i * .152 + .012, 1.54, 1.82, 0, .030, Chrome);
	}
	/* On the roof: covers, an exhaust and a horn. */
	for (double x : {-4.2, -2.1, 2.1, 4.2}) s.Lathe({x, 0, 3.60}, {{.13, 0}, {.13, .07}, {.21, .08}, {.18, .13}, {0, .16}}, 16, Silver.Times(.85));
	Exhaust(s, 0, 3.70, .42);
	for (double y : {-.62, .62}) for (int i = 0; i < 3; i++) s.Box({-1.1 + i * .8 - .34, y - .20, 3.50}, {-1.1 + i * .8 + .34, y + .20, 3.60}, Silver.Times(.8), .03);
	Horns(s, {7.4, .35, 3.62});
	for (double k : {-1.0, 1.0}) { s.Box({-2.4, k * .92 - .30, .46}, {-.6, k * .92 + .30, .96}, Black.Times(1.3), .05); s.Box({.5, k * .92 - .30, .50}, {2.5, k * .92 + .30, .96}, Black.Times(1.5), .10); }
}

void Juniper(Shape &s)
{
	/* A round nose and a cab at both ends. */
	constexpr double END = 7.6, BEAM = 7.17, LOW = 1.02;
	Below(s, BEAM - .1, 1.12, 1.55, .42, Black.Times(1.3));
	Ends(s, END, BEAM, true);
	Hull b;
	b.levels = {Both(LOW, 6.98, 1.40, 1.00), Both(1.20, 7.08, 1.45, 1.05), Both(1.99, 7.04, 1.45, 1.05), Both(2.20, 6.92, 1.45, 1.05), Both(2.36, 6.66, 1.45, 1.05), Both(2.46, 6.26, 1.45, 1.00), Both(2.56, 6.08, 1.45, .95), Both(3.26, 5.78, 1.40, .90)};
	b.Top(.52, .82, 9, 1.0);
	b.Skin(s, [](double z) { return z > 3.30 ? Warm : Livery; });
	b.Band(s, 1.62, 1.92, .010, Ivory);
	b.Band(s, 1.56, 1.59, .012, Brass); b.Band(s, 1.95, 1.98, .012, Brass);
	b.Band(s, LOW + .01, LOW + .08, .012, Black);
	b.Band(s, 3.28, 3.33, .020, Ivory);
	for (double k : {-1.0, 1.0}) {
		for (double x : {-4.55, 4.55}) { CabDoor(s, b, k, x, 1.16, 2.98, Livery, Chrome); const double w = x + (x > 0 ? .72 : -.72); b.Window(s, k, w - .27, w + .27, 2.62, 3.10, .10, Chrome); }
		for (double x : {-2.9, -1.0, 1.0, 2.9}) Porthole(s, b, k, x, 2.52, .21, Chrome);
		Vent(s, b, k, -2.35, -1.55, 2.24, 3.02, Livery.Times(.9)); Vent(s, b, k, 1.55, 2.35, 2.24, 3.02, Livery.Times(.9));
		Vent(s, b, k, -.42, .42, 2.24, 3.02, Livery.Times(.9));
		/* A twig of juniper with blue berries. */
		for (int i = 0; i < 9; i++) { const double x = -.64 + i * .16; const V3 p = b.P(b.OnSide(x, 1.77), 1.77, k) + V3{0, k * .022, 0}; for (double e : {-1.0, 1.0}) s.Bar(p, p + V3{.10, 0, e * .085}, .012, .004, 6, Livery); if (i % 3 == 1) s.Blob(p + V3{.06, 0, .03}, {.036, .014, .036}, 10, Made(Surface::Plain, 0x3E5FA8, .4)); }
		for (double x : {-3.4, 3.4}) b.Side(s, k, x - .36, x + .36, 1.67, 1.87, .03, .020, Brass);
	}
	for (bool back : {false, true}) {
		for (double k : {-1.0, 1.0}) { b.EndWindow(s, back, k > 0 ? .05 : -.86, k > 0 ? .86 : -.05, 2.64, 3.16, .10, Chrome); b.EndWindow(s, back, k > 0 ? .98 : -1.42, k > 0 ? 1.42 : -.98, 2.66, 3.14, .10, Chrome); }
		Lights(s, b, back, .78, 1.42, .15, Chrome, true);
		{ const V3 at = b.P(back ? 5 : 0, 2.10, 1); RoundLamp(s, at + V3{back ? -.06 : .06, 0, 0}, .18, .22, Chrome, Light, back); }
		/* Bars on the nose, that shine. */
		for (int i = 0; i < 4; i++) b.End(s, back, -.55 + i * .06, .55 - i * .06, 1.24 + i * .075, 1.265 + i * .075, .01, .030, Chrome);
	}
	for (double x : {-3.0, 3.0}) Fan(s, x, 0, 3.84, .44);
	Exhaust(s, .0, 3.84, .55);
	Horns(s, {4.9, .30, 3.86});
	{ const Placed turned(s, s.at.Turned(Pi)); Horns(s, {4.9, .30, 3.86}); }
	for (double y : {-.42, .42}) s.Box({-1.9, y - .06, 3.78}, {1.9, y + .06, 3.815}, Grey, .01); // Boards to walk on.
}

void Granite(Shape &s)
{
	/* A long hood between two cabs, with a path on both sides. */
	constexpr double END = 9.9, BEAM = 9.47, DECK = 1.52;
	Below(s, BEAM - .05, 1.20, 2.75, .40, Black.Times(1.35));
	Ends(s, END, BEAM, true);
	Plough(s, 9.62, Signal);
	s.Box({-9.40, -1.44, 1.24}, {9.40, 1.44, DECK}, Livery.Times(.9), .03);
	for (double k : {-1.0, 1.0}) {
		s.Box({-9.38, std::min(k * 1.43, k * 1.455), 1.34}, {9.38, std::max(k * 1.43, k * 1.455), 1.42}, Ivory, .004);
		/* Fence along the path. */
		for (int i = 0; i <= 8; i++) { const double x = -5.2 + i * 1.3; s.Bar({x, k * 1.38, DECK - .02}, {x, k * 1.38, DECK + 1.02}, .018, .016, 7, Ivory); }
		for (double z : {.52, 1.02}) s.Bar({-5.2, k * 1.38, DECK + z}, {5.2, k * 1.38, DECK + z}, .016, .016, 7, Ivory);
		for (double x : {-8.95, 8.95}) { for (double z : {.48, .78, 1.08}) s.Box({x - .26, k * 1.30 - .13, z}, {x + .26, k * 1.30 + .13, z + .035}, Grey, .008); for (double e : {-.27, .27}) s.Box({x + e - .015, k * 1.30 - .13, .48}, {x + e + .015, k * 1.30 + .13, 1.25}, Black, .005); s.Bar({x + .3, k * 1.39, DECK}, {x + .3, k * 1.39, DECK + .85}, .018, .018, 7, Ivory); s.Bar({x - .3, k * 1.39, DECK}, {x - .3, k * 1.39, DECK + .85}, .018, .018, 7, Ivory); }
	}
	Hull hood;
	hood.levels = {Both(DECK - .01, 5.55, .96, .08), Both(3.30, 5.55, .96, .08)};
	hood.Top(.24, .26, 5, .0);
	hood.Skin(s, [](double) { return Livery; });
	for (double k : {-1.0, 1.0}) {
		for (int i = 0; i < 12; i++) { const double x = -4.95 + i * .9; if (i >= 4 && i <= 7) { Vent(s, hood, k, x - .38, x + .38, 1.72, 2.50, Livery.Times(.88)); } else { hood.Side(s, k, x - .40, x + .40, 1.64, 2.58, .03, .010, Livery.Times(.94)); hood.Side(s, k, x + .26, x + .32, 2.02, 2.20, .01, .026, Black); for (double z : {1.78, 2.44}) hood.Side(s, k, x - .40, x - .30, z - .02, z + .02, 0, .022, Black); } }
		Vent(s, hood, k, 2.6, 5.1, 2.74, 3.22, Grey); Vent(s, hood, k, -5.1, -3.4, 2.74, 3.22, Grey);
		hood.Side(s, k, -2.9, 2.1, 2.78, 3.16, .04, .010, Ivory);
		hood.Side(s, k, -1.5, .7, 2.86, 3.08, .02, .018, Signal); // The game writes the name of the company here.
	}
	for (double x : {2.6, 3.75, 4.9}) Fan(s, x, 0, 3.58, .46);
	for (double x : {-1.6, -.2}) Exhaust(s, x, 3.60, .30);
	s.Box({-4.9, -.45, 3.48}, {-3.1, .45, 3.68}, Grey, .04); // Filters for the air.
	for (double e : {1.0, -1.0}) {
		const Placed placed(s, e > 0 ? s.at : s.at.Turned(Pi));
		Hull cab;
		cab.levels = {{DECK - .005, 7.92, 5.50, 1.40, .10}, {2.62, 7.92, 5.50, 1.42, .10}, {3.42, 7.72, 5.50, 1.38, .10}};
		cab.Top(.40, 1.0, 9, .15);
		cab.Skin(s, [](double z) { return z > 3.45 ? Warm : Livery; });
		cab.Band(s, 1.90, 2.20, .010, Ivory);
		cab.Band(s, 3.42, 3.47, .022, Ivory);
		Hull nose;
		nose.levels = {{DECK - .005, 9.16, 7.70, 1.02, .20}, {2.20, 9.14, 7.70, 1.02, .20}};
		nose.Top(.34, .40, 6, .9);
		nose.Skin(s, [](double) { return Livery; });
		nose.Band(s, 1.90, 2.20, .011, Ivory);
		for (double k : {-1.0, 1.0}) {
			cab.EndWindow(s, false, k > 0 ? .07 : -.92, k > 0 ? .92 : -.07, 2.70, 3.32, .08, Black);
			cab.EndWindow(s, false, k > 0 ? 1.04 : -1.29, k > 0 ? 1.29 : -1.04, 2.20, 3.30, .06, Black);
			cab.Window(s, k, 6.75, 7.55, 2.62, 3.26, .08, Black);
			cab.Side(s, k, 5.75, 6.45, 1.60, 3.30, .05, .008, Night); cab.Side(s, k, 5.77, 6.43, 1.62, 3.28, .05, .016, Livery); cab.Side(s, k, 5.90, 6.30, 2.62, 3.14, .06, .024, Glass);
			cab.Side(s, k, 6.85, 7.45, 1.95, 2.15, .02, .020, Brass);
			for (double x : {5.66, 6.54}) s.Bar({x, k * 1.455, 1.75}, {x, k * 1.455, 2.60}, .016, .016, 7, Ivory);
			{ const V3 at = nose.P(nose.OnEnd(.56, 1.76, false), 1.76, k); RoundLamp(s, at + V3{.02, 0, 0}, .12, .14, Chrome, Light); }
			{ const V3 at = nose.P(nose.OnEnd(.26, 1.76, false), 1.76, k); RoundLamp(s, at + V3{.02, 0, 0}, .075, .10, Chrome, Red); }
			/* Bar around the front of the path. */
			const V3 bar[] = {{8.4, k * 1.38, DECK + .85}, {9.30, k * 1.38, DECK + .85}, {9.36, k * 1.30, DECK + .85}, {9.36, k * .30, DECK + .85}, {9.36, k * .26, DECK - .02}};
			s.Tube(bar, .018, .018, 7, Ivory);
			s.Bar({9.36, k * 1.30, DECK - .02}, {9.36, k * 1.30, DECK + .85}, .016, .016, 7, Ivory);
		}
		Wiper(s, cab, .30, 2.72, .22); Wiper(s, cab, -.62, 2.72, .22);
		{ const V3 at = cab.P(0, 3.56, 1); for (double y : {-.12, .12}) RoundLamp(s, at + V3{.10, y, .04}, .10, .22, Black, Light); }
		nose.End(s, false, -.42, .42, 2.24, 2.40, .02, .014, Black);
		Horns(s, {6.7, .5, 3.82});
	}
}

void Comet(Shape &s)
{
	/* A long, low nose, and a tail of stripes along its side. */
	constexpr double END = 8.9, BEAM = 8.47, LOW = .98;
	Below(s, BEAM - .1, 1.12, 2.1, .42, Black.Times(1.3));
	Ends(s, END, BEAM, false);
	Hull b;
	b.levels = {Both(LOW, 8.30, 1.34, .62), Both(1.16, 8.38, 1.42, .66), Both(1.55, 8.36, 1.45, .68), Both(1.92, 8.16, 1.45, .70), Both(2.26, 7.72, 1.45, .72), Both(2.48, 7.28, 1.45, .72), Both(3.24, 6.42, 1.40, .70)};
	b.Top(.42, .80, 9, 1.3);
	b.Skin(s, [](double z) { return z > 3.27 ? Warm : z < 1.18 ? Grey : Livery; });
	b.Band(s, 1.16, 1.22, .012, Ivory);
	for (double k : {-1.0, 1.0}) {
		/* The comet: a star in front, and a tail that becomes wider to the back. */
		for (int i = 0; i < 5; i++) { const double z = 1.66 + i * .13; b.Side(s, k, -6.4 + std::abs(i - 2) * .55, 3.3 - std::abs(i - 2) * .45, z, z + .062, .02, .011, i == 2 ? Brass : Ivory); }
		{ const V3 p = b.P(b.OnSide(3.75, 1.96), 1.96, k) + V3{0, k * .012, 0}; for (int i = 0; i < 8; i++) { const double t = Pi * i / 4, r = i % 2 == 0 ? .40 : .22; s.Bar(p, p + V3{r * std::cos(t), 0, r * std::sin(t)}, .034, .004, 6, Brass, false); } s.Blob(p, {.10, .03, .10}, 14, Brass); }
		for (double x : {-5.55, 5.55}) { CabDoor(s, b, k, x, 1.22, 3.02, Livery, Black); const double w = x + (x > 0 ? .76 : -.76); b.Side(s, k, w - .30, w + .30, 2.56, 3.10, .10, .014, Black); b.Side(s, k, w - .26, w + .26, 2.60, 3.06, .07, .022, Glass); }
		for (int i = 0; i < 4; i++) { const double x = -3.45 + i * 2.3; Vent(s, b, k, x - .80, x + .80, 2.52, 3.08, Grey); }
	}
	for (bool back : {false, true}) {
		b.End(s, back, -1.34, 1.34, 2.54, 3.20, .16, .012, Black);
		for (double k : {-1.0, 1.0}) b.End(s, back, k > 0 ? .04 : -1.22, k > 0 ? 1.22 : -.04, 2.60, 3.14, .10, .022, Glass);
		b.End(s, back, -1.02, 1.02, 1.30, 1.66, .16, .012, Black);
		Lights(s, b, back, .80, 1.48, .14, Black, true);
		b.End(s, back, -.26, .26, 1.38, 1.58, .03, .024, Brass);
		b.End(s, back, -1.0, 1.0, 1.78, 1.84, .02, .012, Ivory); b.End(s, back, -1.0, 1.0, 1.92, 1.98, .02, .012, Ivory);
	}
	{
		/* Small stars around the tail, seams, lids for the fuel, and steps below the doors. */
		const Painting side = PaintingOn(b);
		const V3 stars[] = {{-5.9, 2.36, .05}, {-4.55, 2.33, .035}, {-3.5, 2.40, .06}, {-2.1, 2.34, .04}, {-1.0, 2.41, .05}, {.35, 2.34, .035}, {1.5, 2.40, .055}, {2.7, 2.35, .04}, {-6.0, 1.42, .05}, {-4.7, 1.50, .035}, {-3.3, 1.40, .05}, {-1.9, 1.52, .04}, {2.55, 1.46, .05}, {3.35, 1.38, .035}, {4.5, 2.28, .06}, {4.35, 1.62, .04}, {4.7, 1.40, .05}};
		for (const V3 &a : stars) {
			std::vector<V3> star;
			for (int i = 0; i < 8; i++) { const double t = Pi * i / 4, r = a.z * (i % 2 ? .75 : 2.0); star.push_back({a.x + r * std::cos(t), a.y + r * std::sin(t), 0}); }
			side.Patch(s, a, star, a.z > .045 ? Ivory : Brass);
		}
		for (double k : {-1.0, 1.0}) {
			for (double x : {-4.62, -2.30, 0.0, 2.30, 4.62}) b.Side(s, k, x - .011, x + .011, 1.24, 3.20, 0, .009, Livery.Times(.68));
			for (double x : {-.62, 1.0}) { b.Side(s, k, x - .32, x + .32, 1.28, 1.56, .05, .013, Livery.Times(.82)); b.Side(s, k, x + .16, x + .25, 1.38, 1.46, .02, .026, Chrome); }
			for (int i = 0; i < 40; i++) { const double x = -7.0 + i * .359; s.Blob(b.P(b.OnSide(x, 1.09), 1.09, k), {.018, .012, .018}, 6, Grey.Times(1.3)); }
			for (double x : {-5.55, 5.55}) { s.Box({x - .30, k * 1.36 - .14, .60}, {x + .30, k * 1.36 + .10, .64}, Grey, .01); for (double e : {-.26, .26}) s.Bar({x + e, k * 1.34, .62}, {x + e, k * 1.34, 1.02}, .018, .018, 6, Grey); }
		}
	}
	Plough(s, 8.42, Grey);
	for (double x : {-3.6, 3.6}) Fan(s, x, 0, 3.70, .48);
	Exhaust(s, -.9, 3.72, .34); Exhaust(s, .9, 3.72, .34);
	for (double y : {-.55, .55}) s.Box({-2.4, y - .10, 3.62}, {2.4, y + .10, 3.70}, Warm.Times(.85), .02);
	Horns(s, {5.3, .30, 3.72});
	{ const Placed turned(s, s.at.Turned(Pi)); Horns(s, {5.3, .30, 3.72}); }
}

/** Star of snow with six arms, on a side. */
void Snow(Shape &s, const Hull &h, double k, double x, double z, double r, const Paint &paint)
{
	for (int i = 0; i < 6; i++) {
		const double t = Pi / 6 + i * Pi / 3;
		auto at = [&](double q, double a) { const double px = x + q * std::cos(t) + a * -std::sin(t), pz = z + q * std::sin(t) + a * std::cos(t); return h.P(h.OnSide(px, pz), pz, k) + V3{0, k * .012, 0}; };
		s.Bar(at(.02, 0), at(r, 0), .022, .018, 6, paint);
		for (double q : {.5, .75}) for (double e : {-1.0, 1.0}) s.Bar(at(r * q, 0), at(r * (q + .2), e * r * .2), .015, .012, 6, paint);
	}
}

void Tundra(Shape &s)
{
	/* Straight edges, a dark face and quiet fans. */
	constexpr double END = 10.0, BEAM = 9.57, LOW = .96;
	Below(s, BEAM - .1, 1.12, 2.7, .40, Grey.Times(.8));
	Ends(s, END, BEAM, false);
	Plough(s, 9.62, Black.Times(1.4));
	Hull b;
	b.levels = {Both(LOW, 9.42, 1.42, .26), Both(1.12, 9.48, 1.445, .28), Both(1.88, 9.46, 1.45, .30), Both(2.20, 9.24, 1.45, .32), Both(3.42, 8.52, 1.42, .34)};
	b.Top(.36, .56, 7, 1.2);
	b.Skin(s, [](double z) { return z > 3.44 ? Grey.Times(1.2) : z < 1.14 ? Grey.Times(.8) : Livery; });
	b.Band(s, 1.14, 1.20, .010, Ivory);
	for (double k : {-1.0, 1.0}) {
		for (double x : {-7.55, 7.55}) CabDoor(s, b, k, x, 1.24, 3.16, Livery, Black);
		for (double x : {-8.38, 8.38}) { b.Side(s, k, x - .32, x + .32, 2.42, 3.10, .08, .014, Black); b.Side(s, k, x - .27, x + .27, 2.47, 3.05, .06, .022, Glass); }
		/* Panels, and vents behind bars. */
		for (int i = 0; i < 5; i++) { const double x = -5.2 + i * 2.6; if (i % 2 == 0) Vent(s, b, k, x - 1.0, x + 1.0, 2.44, 3.24, Grey); else b.Side(s, k, x - 1.05, x + 1.05, 2.40, 3.28, .05, .008, Livery.Times(.92)); }
		for (double x : {-3.9, -1.3, 1.3, 3.9}) b.Side(s, k, x - .010, x + .010, 1.24, 2.32, 0, .006, Livery.Times(.7));
		/* Hills of snow along the lower half. */
		for (int i = 0; i < 23; i++) { const double x0 = -6.6 + i * .574, h = .20 + .30 * std::pow(std::sin(i * .52 + .4), 2) + .10 * std::sin(i * 1.3); b.Side(s, k, x0, x0 + .566, 1.21, 1.21 + h, 0, .009, Ivory); }
		Snow(s, b, k, -3.0 * k + .4, 2.02, .27, Ivory); Snow(s, b, k, -4.1 * k + .4, 2.08, .16, Ivory); Snow(s, b, k, 3.1 * k + .4, 2.04, .20, Ivory);
	}
	for (bool back : {false, true}) {
		b.End(s, back, -1.36, 1.36, 2.26, 3.36, .12, .012, Black);
		b.End(s, back, -1.24, 1.24, 2.42, 3.16, .10, .022, Glass);
		b.End(s, back, -.012, .012, 2.42, 3.16, 0, .028, Black);
		for (double k : {-1.0, 1.0}) {
			b.End(s, back, k > 0 ? .62 : -1.30, k > 0 ? 1.30 : -.62, 1.56, 1.82, .06, .014, Black);
			b.End(s, back, k > 0 ? .92 : -1.24, k > 0 ? 1.24 : -.92, 1.61, 1.77, .05, .024, Light);
			b.End(s, back, k > 0 ? .68 : -.86, k > 0 ? .86 : -.68, 1.63, 1.75, .03, .024, Red);
		}
		b.End(s, back, -.30, .30, 3.22, 3.31, .03, .024, Light);
		b.End(s, back, -.34, .34, 1.52, 1.84, .04, .016, Brass);
		for (int i = 0; i < 4; i++) b.End(s, back, -.9, .9, 1.24 + i * .06, 1.27 + i * .06, .01, .014, Black);
	}
	Wiper(s, b, .60, 2.40, .30, .55); Wiper(s, b, -.50, 2.40, .30, .55);
	for (double x : {-4.4, -3.2, 3.2, 4.4}) Fan(s, x, 0, 3.80, .50);
	Exhaust(s, 0, 3.82, .45);
	for (double y : {-.62, .62}) s.Box({-2.3, y - .16, 3.70}, {2.3, y + .16, 3.80}, Grey, .03);
	Horns(s, {7.4, .45, 3.84});
	{ const Placed turned(s, s.at.Turned(Pi)); Horns(s, {7.4, .45, 3.84}); }
}

void Breeze(Shape &s)
{
	/* A cab in front, and folds to the next coach at the back. */
	constexpr double END = 9.9, BEAM = 9.47, LOW = .94;
	Below(s, 9.3, 1.12, 0, 0, Black);
	Ends(s, END, BEAM, false);
	Hull b;
	b.levels = {{LOW, 9.28, -9.40, 1.38, .30}, {1.10, 9.36, -9.42, 1.44, .34}, {1.92, 9.38, -9.42, 1.45, .36}, {2.16, 9.26, -9.42, 1.45, .38}, {3.30, 8.72, -9.42, 1.41, .40}};
	b.Top(.46, .78, 8, .9);
	b.Skin(s, [](double z) { return z > 3.32 ? Silver : z < 1.12 ? vehicle::Silver.Times(.7) : Ivory; });
	const Paint paint = Livery;
	/* A gust of wind: waves in the colour of the company, higher to the front. */
	for (double k : {-1.0, 1.0}) {
		constexpr int N = 60;
		for (int i = 0; i < N; i++) {
			const double x0 = -9.0 + i * 17.8 / N, x1 = x0 + 17.8 / N, t = (i + .5) / N, h = 1.36 + .52 * t * t + .10 * std::sin(t * 17);
			b.Side(s, k, x0, x1 - .002, 1.14, h, 0, .008, paint);
			b.Side(s, k, x0, x1 - .002, h + .05, h + .05 + .07 * (.4 + t), 0, .008, paint.Times(.85));
		}
		b.Side(s, k, -8.05, 7.55, 2.18, 3.02, .14, .010, Black);
		for (int i = 0; i < 10; i++) { const double x = -7.25 + i * 1.56; if (i == 3 || i == 7) continue; b.Side(s, k, x - .70, x + .70, 2.24, 2.96, .10, .018, Glass); b.Side(s, k, x - .70, x + .70, 2.74, 2.76, 0, .024, Black); }
		for (double x : {-7.25 + 3 * 1.56, -7.25 + 7 * 1.56}) {
			b.Side(s, k, x - 0.710, x + 0.710, 1.14, 3.07, .06, .010, Night);
			for (double e : {-1.0, 1.0}) { const double c = x + e * .335; b.Side(s, k, c - .315, c + .315, 1.17, 3.02, .05, .022, paint); b.Side(s, k, c - .20, c + .20, 2.00, 2.90, .08, .029, Glass); b.Side(s, k, x + e * .07 - .016, x + e * .07 + .016, 1.60, 2.05, .01, .048, Chrome); }
			b.Side(s, k, x + .80, x + .92, 1.90, 2.02, .05, .030, Light);
			s.Box({x - .66, k * 1.24 - .14, .82}, {x + .66, k * 1.24 + .14, .86}, Grey, .01);
		}
		b.Side(s, k, 7.95, 8.55, 2.42, 3.02, .10, .012, Black); b.Side(s, k, 8.0, 8.50, 2.47, 2.97, .08, .020, Glass);
		b.EndWindow(s, true, k > 0 ? .62 : -1.08, k > 0 ? 1.08 : -.62, 2.2, 2.9, .08, Black);
		s.Box({-9.66, k * .50 - .07, 1.12}, {-9.40, k * .50 + .07, 3.12}, Night.Times(1.6), .02);
		{ const V3 at = b.P(b.OnEnd(1.02, 1.45, true), 1.45, k); RoundLamp(s, at + V3{-.02, 0, 0}, .08, .10, Chrome, Red, true); }
	}
	s.Box({-9.66, -.57, 3.0}, {-9.40, .57, 3.16}, Night.Times(1.6), .02);
	b.End(s, true, -.42, .42, 1.16, 3.0, .03, .02, Livery.Times(.9)); b.End(s, true, -.24, .24, 2.1, 2.84, .06, .028, Glass);
	/* The face. */
	b.End(s, false, -1.40, 1.40, 1.14, 1.90, .04, .009, paint);
	b.End(s, false, -1.34, 1.34, 2.20, 3.26, .16, .012, Black);
	b.End(s, false, -1.22, 1.22, 2.34, 3.02, .12, .022, Glass);
	Board(s, b, false, .52, 3.07, 3.21, vehicle::Amber, Black);
	for (double k : {-1.0, 1.0}) {
		b.End(s, false, k > 0 ? .66 : -1.26, k > 0 ? 1.26 : -.66, 1.50, 1.76, .10, .016, Black);
		b.End(s, false, k > 0 ? .98 : -1.20, k > 0 ? 1.20 : -.98, 1.54, 1.72, .08, .026, Light);
		b.End(s, false, k > 0 ? .72 : -.88, k > 0 ? .88 : -.72, 1.56, 1.70, .06, .026, Red);
	}
	Wiper(s, b, .10, 2.32, .34, .50);
	for (double x : {-6.0, -1.8, 2.4, 6.4}) { s.Box({x - .95, -.58, 3.70}, {x + .95, .58, 3.90}, Silver.Times(.85), .06); for (double y : {-.26, .26}) Fan(s, x + y * 1.6, 0, 3.90, .24); }
	Horns(s, {7.9, .3, 3.80});
	for (double k : {-1.0, 1.0}) for (double x : {-2.9, 0.2, 2.7}) { s.Box({x - .85, k * .86 - .36, .42}, {x + .85, k * .86 + .36, .94}, Grey.Times(.8), .04); for (int i = 0; i < 7; i++) s.Box({x - .7 + i * .2, k * 1.225 - .01, .50}, {x - .6 + i * .2, k * 1.225 + .01, .84}, Black, .003); }
}

/** Glass-like foot that keeps the current away from a roof. */
void Insulator(Shape &s, V3 at, double high) { const Paint pot = Made(Surface::Plain, 0x9C4B2E, .3); for (int i = 0; i < 3; i++) { const double z = at.z + high * i / 3, h = high / 3; s.Lathe({at.x, at.y, z}, {{.035, 0}, {.07, h * .35}, {.075, h * .5}, {.035, h * .85}, {.035, h}}, 12, pot); } }
} // namespace
namespace railyard {
/** Copper bar along a roof, and what belongs to it. */
void RoofLine(Shape &s, double x0, double x1, double z)
{
	const int n = std::max(1, static_cast<int>((x1 - x0) / 1.5));
	for (int i = 0; i <= n; i++) Insulator(s, {x0 + (x1 - x0) * i / n, .0, z}, .22);
	s.Bar({x0 - .1, 0, z + .235}, {x1 + .1, 0, z + .235}, .020, .020, 8, Copper);
}
}
namespace {
} // namespace
namespace railyard {
/** Boards to walk on, along both sides of a roof. */
void RoofPath(Shape &s, double x, double y, double z) { for (double k : {-1.0, 1.0}) { s.Box({-x, k * y - .13, z}, {x, k * y + .13, z + .035}, Oak, .008); for (int i = 0; i < 5; i++) { const double a = -x + .2 + i * (2 * x - .4) / 4; s.Box({a - .03, k * y - .10, z - .14}, {a + .03, k * y + .10, z}, Black, .006); } } }
}
namespace {

/** Small bell of a flower that hangs down, on a side. */
void Bell(Shape &s, V3 at, double k, double size, const Paint &paint) { s.Bar(at, at + V3{size * .15, 0, -size}, size * .22, size * .48, 10, paint); s.Bar(at + V3{size * .15, 0, -size}, at + V3{size * .17, 0, -size * 1.12}, size * .48, size * .60, 10, paint.Times(1.15)); s.Bar(at + V3{-size * .7, k * -.004, size * .7}, at, .008, .010, 5, Made(Surface::Plain, 0x5E8F35, .6)); }

void Bluebell(Shape &s)
{
	/* The cab in the middle. Its noses are pieces of their own. */
	constexpr double LOW = 1.40;
	for (double k : {-1.0, 1.0}) { s.Box({-4.6, k * .36 - .09, .98}, {4.6, k * .36 + .09, 1.26}, Black, .02); s.Box({-2.5, k * .90 - .32, .50}, {2.5, k * .90 + .32, 1.05}, Black.Times(1.3), .05); for (int i = 0; i < 4; i++) s.Box({-1.98 + i * 1.12, std::min(k * 1.21, k * 1.235), .60}, {-1.38 + i * 1.12, std::max(k * 1.21, k * 1.235), .94}, Black.Times(1.6), .01); }
	s.Box({-2.72, -1.34, 1.18}, {2.72, 1.34, LOW + .04}, Black, .02);
	Hull b;
	b.levels = {Both(LOW, 2.76, 1.42, .16), Both(3.18, 2.76, 1.43, .16)};
	b.Skin(s, [](double) { return Livery; });
	for (double z : {LOW + .02, 2.24, 3.08}) b.Band(s, z, z + .05, .014, z < 2 ? Black : Brass);
	for (double k : {-1.0, 1.0}) {
		for (double x : {-1.0, 0.0, 1.0}) { b.Window(s, k, x - .36, x + .36, 2.40, 3.00, .06, Oak); Lined(s, k, 1.425, x - .40, x + .40, 1.56, 2.14); }
		for (double x : {-2.10, 2.10}) CabDoor(s, b, k, x, 1.48, 3.05, Livery, Oak);
		b.Side(s, k, -.36, .36, 1.88, 2.06, .02, .02, Brass);
		for (double x : {-.20, 0.0, .20}) Bell(s, {x, k * 1.424, 1.80 - (x == 0 ? .0 : .04)}, k, .12, Made(Surface::Plain, 0x9FB4F0, .4));
	}
	for (bool back : {false, true}) for (double k : {-1.0, 1.0}) b.EndWindow(s, back, k > 0 ? .62 : -1.22, k > 0 ? 1.22 : -.62, 2.62, 3.04, .06, Brass);
	Sheet(s, Arc(1.45, 3.17, .42, 20), -3.05, 3.05, .05, Roofing, Pale);
	for (double x : {-2.73, 2.73}) { std::vector<V3> o = Arc(1.42, 3.17, .40, 16); std::reverse(o.begin(), o.end()); std::vector<V3> p(o.rbegin(), o.rend()); const Placed at(s, s.at.Moved({x, 0, 0})); s.Plate(p, -.025, .025, Livery.Times(.92)); }
	for (double x : {-3.0, 3.0}) { std::vector<V3> rib = Arc(1.45, 3.19, .43, 14); for (V3 &p : rib) p.x = x; s.Tube(rib, .02, .02, 6, Roofing.Times(.8)); }
	for (double x : {-2.2, 2.2}) Insulator(s, {x, .45, 3.52}, .2);
	s.Bar({-2.3, .45, 3.735}, {2.3, .45, 3.735}, .018, .018, 8, Copper);
	RoofPath(s, 2.6, .95, 3.56);
	for (double x : {-2.55, 2.55}) { const double e = x > 0 ? 1 : -1; const V3 pipe[] = {{x, .45, 3.735}, {x + e * .38, .45, 3.60}, {x + e * .42, .45, 3.1}, {x + e * .42, .45, 2.75}}; s.Tube(pipe, .016, .016, 7, Copper); }
}

void BluebellNose(Shape &s)
{
	/* Its frame carries the wheels, and turns around x = 0. */
	constexpr double DECK = 1.40, BEAM = 2.37;
	for (double k : {-1.0, 1.0}) {
		s.Box({-2.05, k * .60 - .03, .52}, {2.33, k * .60 + .03, DECK - .05}, Black, .01);
		for (double x : {-1.45, 0.0, 1.45}) s.Box({x - .17, k * .60 - .05, .42}, {x + .17, k * .60 + .05, .88}, Black.Times(1.3), .015);
		for (double x : {-.725, .725}) for (int i = 0; i < 4; i++) s.Box({x - .40 + i * .07, k * .56 - .03, .96 + i * .035}, {x + .40 - i * .07, k * .56 + .03, .99 + i * .035}, Black.Times(1.5), .004);
		s.Box({-1.55, k * 1.02 - .36, DECK - .055}, {2.36, k * 1.02 + .36, DECK}, Livery.Times(.85), .012);
		s.Box({-1.55, k * 1.37 - .018, DECK - .15}, {2.36, k * 1.37 + .018, DECK + .005}, Signal, .01);
		for (double z : {.50, .92}) s.Box({1.95, k * 1.27 - .12, z}, {2.33, k * 1.27 + .12, z + .03}, Oak, .008);
		for (double x : {1.97, 2.31}) s.Box({x - .015, k * 1.30 - .02, .50}, {x + .015, k * 1.30 + .02, DECK - .04}, Black, .006);
		s.Box({-1.1, k * 1.18 - .15, DECK}, {.7, k * 1.18 + .15, DECK + .34}, Grey, .03);
	}
	s.Box({-2.0, -.60, 1.30}, {2.33, .60, DECK - .01}, Black.Times(.8), .02);
	{ Shape both; Ends(both, 22.80, 20 + BEAM, true); for (const Triangle &t : both.triangles) if (t.p[0].x > 0) { Triangle u = t; for (int i = 0; i < 3; i++) { u.p[i] = s.at.At(t.p[i] - V3{20, 0, 0}); u.n[i] = s.at.Way(t.n[i]); } s.triangles.push_back(u); } }
	Hull n;
	n.levels = {{DECK - .005, 2.02, -1.58, .98, .30}, {2.10, 1.98, -1.58, .98, .30}, {2.30, 1.88, -1.58, .96, .30}};
	n.Top(.34, .60, 8, .9);
	n.Skin(s, [](double) { return Livery; });
	n.Band(s, 1.44, 1.49, .012, Black); n.Band(s, 2.12, 2.17, .012, Brass);
	for (double k : {-1.0, 1.0}) for (int i = 0; i < 3; i++) Vent(s, n, k, -1.35 + i * 1.0, -.60 + i * 1.0, 1.58, 2.02, Livery.Times(.9));
	{ const V3 at = n.P(0, 1.95, 1); RoundLamp(s, at + V3{.03, 0, 0}, .17, .20, Brass, Light); }
	for (double y : {-.95, .95}) { HeadLamp(s, {2.20, y, 1.50}, 1); s.Bar({2.30, y * 1.36, DECK - .02}, {2.30, y * 1.36, DECK + .75}, .016, .016, 7, Brass); }
	for (double y : {-.35, .35}) s.Lathe({.9, y, 2.60}, {{.10, 0}, {.10, .06}, {.15, .07}, {.13, .12}, {0, .14}}, 14, Brass);
	{ const V3 grip[] = {{-1.4, 0, 2.62}, {-1.35, 0, 2.74}, {.4, 0, 2.74}, {.45, 0, 2.62}}; s.Tube(grip, .016, .016, 7, Brass); }
}

void Thistle(Shape &s)
{
	/* Strong and calm, with a row of round windows. */
	constexpr double END = 9.2, BEAM = 8.77, LOW = 1.0;
	Below(s, BEAM - .1, 1.14, 2.3, .44, Black.Times(1.3));
	Ends(s, END, BEAM, true);
	Hull b;
	b.levels = {Both(LOW, 8.58, 1.40, .50), Both(1.20, 8.66, 1.45, .54), Both(2.20, 8.62, 1.45, .56), Both(3.12, 8.28, 1.42, .58)};
	b.Top(.46, .80, 9, .9);
	b.Skin(s, [](double z) { return z > 3.15 ? Grey : Livery; });
	b.Band(s, 1.26, 1.31, .012, Ivory); b.Band(s, 2.12, 2.18, .016, Brass); b.Band(s, 3.11, 3.17, .020, Ivory);
	for (double k : {-1.0, 1.0}) {
		for (double x : {-6.95, 6.95}) { CabDoor(s, b, k, x, 1.36, 3.06, Livery, Brass); const double w = x + (x > 0 ? .72 : -.72); b.Window(s, k, w - .26, w + .26, 2.36, 2.96, .08, Brass); }
		for (int i = 0; i < 8; i++) { const double x = -5.25 + i * 1.5; Porthole(s, b, k, x, 2.64, .24, Brass); if (i % 2 == 1) Vent(s, b, k, x - .55, x + .55, 1.50, 1.98, Livery.Times(.9)); }
		b.Side(s, k, -1.1, .3, 1.50, 1.76, .04, .016, Brass); b.Side(s, k, -1.06, .26, 1.53, 1.73, .03, .024, Signal);
		/* A thistle in brass and purple. */
		for (double x : {-5.25 + 2 * 1.5 - .0, -5.25 + 6 * 1.5}) {
			const V3 p = b.P(b.OnSide(x, 1.72), 1.72, k) + V3{0, k * .008, 0};
			s.Blob(p, {.10, .025, .09}, 12, Made(Surface::Plain, 0x6E9A4A, .5));
			for (int i = 0; i < 7; i++) { const double t = Pi / 2 + (i - 3) * .24; s.Bar(p + V3{.05 * std::cos(t), 0, .05}, p + V3{.24 * std::cos(t), 0, .24 * std::sin(t)}, .020, .008, 5, Made(Surface::Plain, 0xB58BE0, .5)); }
			s.Bar(p - V3{0, 0, .07}, p - V3{0, 0, .30}, .014, .012, 6, Made(Surface::Plain, 0x6E9A4A, .5));
		}
	}
	for (bool back : {false, true}) {
		for (double k : {-1.0, 1.0}) { b.EndWindow(s, back, k > 0 ? .06 : -.66, k > 0 ? .66 : -.06, 2.38, 2.98, .08, Brass); b.EndWindow(s, back, k > 0 ? .80 : -1.30, k > 0 ? 1.30 : -.80, 2.38, 2.96, .08, Brass); }
		Lights(s, b, back, .92, 1.62, .15, Brass, true);
		{ const V3 at = b.P(back ? 5 : 0, 3.20, 1); RoundLamp(s, at + V3{back ? -.03 : .03, 0, .06}, .15, .20, Brass, Light, back); }
		b.End(s, back, -.26, .26, 1.50, 1.74, .03, .016, Brass);
		const double e = back ? -1 : 1;
		for (double k : {-1.0, 1.0}) { const V3 grip[] = {{e * 8.60, k * .35, 1.92}, {e * 8.70, k * .37, 1.94}, {e * 8.68, k * 1.0, 1.94}, {e * 8.55, k * 1.02, 1.92}}; s.Tube(grip, .014, .014, 7, Chrome); }
	}
	Plough(s, 8.82, Black.Times(1.3));
	RoofLine(s, -3.4, 3.4, 3.56);
	RoofPath(s, 6.4, .74, 3.60);
	for (double x : {-1.6, 1.6}) { s.Box({x - .55, .22, 3.52}, {x + .55, .52, 3.78}, Grey.Times(1.2), .03); s.Box({x - .45, -.52, 3.52}, {x + .45, -.22, 3.70}, Grey.Times(.8), .03); }
	Horns(s, {7.3, .35, 3.60});
	{ const Placed turned(s, s.at.Turned(Pi)); Horns(s, {7.3, .35, 3.60}); }
}

void Larkspur(Shape &s)
{
	/* Its windscreen leans forward, out of the sun. */
	constexpr double END = 9.0, BEAM = 8.57, LOW = .98;
	Below(s, BEAM - .1, 1.12, 2.4, .42, Grey.Times(.8));
	Ends(s, END, BEAM, false);
	Plough(s, 8.62, Grey);
	Hull b;
	b.levels = {Both(LOW, 8.42, 1.38, .22), Both(1.14, 8.50, 1.44, .22), Both(1.62, 8.50, 1.45, .22), Both(2.30, 8.02, 1.45, .22), Both(3.26, 8.40, 1.42, .22)};
	b.Top(.40, .52, 7, .8);
	b.Skin(s, [](double z) { return z > 3.30 ? Grey : z < 1.16 ? Grey.Times(.8) : Ivory; });
	const Paint paint = Livery;
	for (double k : {-1.0, 1.0}) {
		/* A wide band that rises to the front, and a thin one above it. */
		b.Side(s, k, -7.6, 7.6, 1.20, 1.62, .02, .008, paint);
		b.Side(s, k, -7.4, 7.4, 1.69, 1.76, .01, .008, paint); b.Side(s, k, -7.3, 7.3, 1.82, 1.86, .01, .008, Brass);
		for (double x : {-6.75, 6.75}) { CabDoor(s, b, k, x, 1.24, 3.12, Ivory, Black); const double w = x + (x > 0 ? .72 : -.72); b.Side(s, k, w - .28, w + .28, 2.40, 3.06, .08, .012, Black); b.Side(s, k, w - .24, w + .24, 2.44, 3.02, .06, .020, Glass); }
		for (int i = 0; i < 5; i++) { const double x = -4.8 + i * 2.4; if (i % 2 == 0) Vent(s, b, k, x - .95, x + .95, 2.30, 3.02, Silver); else { for (double e : {-.5, .5}) { b.Side(s, k, x + e - .38, x + e + .38, 2.44, 2.92, .10, .012, Black); b.Side(s, k, x + e - .34, x + e + .34, 2.48, 2.88, .08, .020, Glass); } } }
		/* A stem with blue flowers. */
		const V3 foot = b.P(b.OnSide(1.6 * k + .8, 1.24), 1.24, k) + V3{0, k * .018, 0};
		s.Bar(foot, foot + V3{.42, 0, .98}, .016, .008, 6, Made(Surface::Plain, 0x5E8F35, .6));
		for (int i = 0; i < 7; i++) { const V3 p = foot + V3{.12 + i * .045, k * .006, .26 + i * .11}; const double q = .085 - i * .007; for (int j = 0; j < 5; j++) { const double t = 2 * Pi * j / 5 + i; s.Blob(p + V3{q * std::cos(t), 0, q * std::sin(t)}, {q * .62, .014, q * .62}, 8, Made(Surface::Plain, 0x5B62D6, .5)); } s.Blob(p, {q * .4, .024, q * .4}, 8, Ivory); }
	}
	for (bool back : {false, true}) {
		b.End(s, back, -1.36, 1.36, 1.20, 1.62, .02, .009, paint);
		b.End(s, back, -1.32, 1.32, 2.36, 3.20, .10, .012, Black);
		for (double k : {-1.0, 1.0}) {
			b.End(s, back, k > 0 ? .05 : -1.22, k > 0 ? 1.22 : -.05, 2.46, 3.10, .08, .022, Glass);
			b.End(s, back, k > 0 ? .58 : -1.22, k > 0 ? 1.22 : -.58, 1.30, 1.54, .10, .016, Black);
		}
		Lights(s, b, back, 1.06, 1.42, .10, Chrome, true);
		b.End(s, back, -.32, .32, 1.32, 1.52, .03, .018, Brass);
	}
	RoofLine(s, -3.6, 3.6, 3.64);
	for (double x : {-2.4, 0.0, 2.4}) { s.Box({x - .8, .30, 3.60}, {x + .8, .84, 3.80}, Grey.Times(1.15), .04); s.Box({x - .8, -.84, 3.60}, {x + .8, -.30, 3.80}, Grey.Times(1.15), .04); }
	Horns(s, {7.4, .35, 3.68});
	{ const Placed turned(s, s.at.Turned(Pi)); Horns(s, {7.4, .35, 3.68}); }
}

} // namespace

void MakePower(Shape &s, int i)
{
	switch (i) {
		case piece::MOTOR_BOGIE: Wheels(s, {-1.35, 1.35}, .50, 1.85, Signal); break;
		case piece::MOTOR_BOGIE_SIX: Wheels(s, {-1.75, 0, 1.75}, .50, 2.25, Signal); break;
		case piece::MODERN_BOGIE: Wheels(s, {-1.25, 1.25}, .46, 1.70, Silver); break;
		case piece::DISC_AXLE: Axle(s, .50, 0, 0, Grey); break;
		case piece::LANTERN: Lantern(s); break;
		case piece::JUNIPER: Juniper(s); break;
		case piece::GRANITE: Granite(s); break;
		case piece::COMET: Comet(s); break;
		case piece::TUNDRA: Tundra(s); break;
		case piece::BREEZE: Breeze(s); break;
		case piece::BLUEBELL: Bluebell(s); break;
		case piece::BLUEBELL_NOSE: BluebellNose(s); break;
		case piece::THISTLE: Thistle(s); break;
		default: Larkspur(s); break;
	}
}

} // namespace rv::art
