// Riverfold: models of mail vans, trucks, their bodies and loads. Vehicles as in road_buses.cpp. Bodies are 1.2 m of length each, with the deck at z = 0.
#include "hull.h"

namespace rv::art {

namespace {

using namespace colour;
using namespace vehicle;

constexpr double PART = 1.2;
const Paint Load = Made(Surface::Stone, 0xFFFFFF, .85, true), Pipe = Made(Surface::Metal, 0x7D8084, .4);

} // namespace

/* Parts that road_new.cpp uses too. */

/** Letter with a small seal, the sign of all mail vans. */
void Letter(Shape &s, const Hull &h, double k, double x, double z, double size)
{
	const double w = .30 * size, t = .20 * size;
	h.Side(s, k, x - w, x + w, z - t, z + t, .02, .014, White);
	for (double e : {-1.0, 1.0}) {
		auto at = [&](double px, double pz) { const V3 p = h.P(h.OnSide(px, pz), pz, k); return p + V3{0, k * .019, 0}; };
		const V3 a = at(x + e * w * .94, z + t * .90), b = at(x, z - t * .05), c = at(x + e * w * .94, z + t * .72), d = at(x, z - t * .26), out{0, k, 0};
		Facing(s, a, b, d, c, out, out, out, out, Livery);
	}
	h.Side(s, k, x - .05 * size, x + .05 * size, z - .13 * size, z - .03 * size, .05 * size, .026, Made(Surface::Plain, 0xD9A441, .4));
}

/** Two doors at the back, with hinges and a handle. */
void BackDoors(Shape &s, const Hull &h, double half, double z0, double z1, const Paint &paint, bool windows)
{
	for (double k : {-1.0, 1.0}) {
		h.End(s, true, k > 0 ? .012 : -half, k > 0 ? half : -.012, z0, z1, .03, .014, paint);
		for (double z : {z0 + .18, z1 - .22}) h.End(s, true, k > 0 ? half - .20 : -half - .03, k > 0 ? half + .03 : -half + .20, z, z + .045, .015, .026, Black);
		if (windows) h.EndWindow(s, true, k > 0 ? .10 : -half + .10, k > 0 ? half - .10 : -.10, z1 - .52, z1 - .14, .06, Rubber);
	}
	h.End(s, true, .05, .09, (z0 + z1) / 2 - .16, (z0 + z1) / 2 + .10, .01, .035, Chrome);
}

void Radiator(Shape &s, double x, double half, double z0, double z1, const Paint &shell)
{
	std::vector<V3> outer, inner;
	for (int i = 0; i <= 10; i++) { const double a = Pi * i / 10; outer.push_back({0, half * std::cos(a), z1 - .14 + .14 * std::sin(a)}); inner.push_back({0, (half - .07) * std::cos(a), z1 - .16 + .10 * std::sin(a)}); }
	for (double y : {-half, half}) outer.push_back({0, y, z0});
	for (double y : {-half + .07, half - .07}) inner.push_back({0, y, z0 + .07});
	s.Plate(outer, x - .14, x, shell);
	s.Plate(inner, x - .02, x + .012, Night);
	const int n = static_cast<int>(half * 2 / .06);
	for (int i = 1; i < n; i++) { const double y = -half + i * 2 * half / n; if (std::abs(y) < half - .085) s.Box({x + .010, y - .009, z0 + .08}, {x + .026, y + .009, z1 - .16 + .095 * std::sqrt(std::max(0.0, 1 - y * y / ((half - .07) * (half - .07))))}, shell, .003); }
}

namespace {

void SteeringWheel(Shape &s, V3 at, double r)
{
	const V3 axis = Norm({-.45, 0, .75}), u{0, 1, 0}, v = Cross(axis, u);
	std::vector<V3> ring;
	for (int i = 0; i <= 20; i++) { const double a = 2 * Pi * i / 20; ring.push_back(at + u * (r * std::cos(a)) + v * (r * std::sin(a))); }
	s.Tube(ring, .017, .017, 8, Oak);
	for (int i = 0; i < 4; i++) s.Bar(Mix(at, ring[i * 5], .1), ring[i * 5], .010, .010, 6, Brass);
	s.Bar(at + axis * .02, at - axis * .55, .02, .02, 8, Black);
}

} // namespace

/** Two beams under a vehicle, with an axle at each place, springs, a tank and a box for tools. */
void Chassis(Shape &s, double x0, double x1, double z, double half, std::initializer_list<double> axles, double wheel)
{
	for (double y : {-half, half}) s.Box({x1, y - .05, z - .11}, {x0, y + .05, z + .11}, Black, .012);
	for (double x = x0 - .5; x > x1 + .3; x -= 1.3) s.Box({x - .05, -half + .05, z - .08}, {x + .05, half - .05, z + .08}, Black, .01);
	for (double x : axles) {
		s.Bar({x, -.95, wheel}, {x, .95, wheel}, .06, .06, 12, Black); s.Blob({x, 0, wheel}, {.20, .17, .20}, 14, Black);
		for (double k : {-1.0, 1.0}) for (int i = 0; i < 4; i++) { const double h = .55 - i * .11, d = wheel + .13 - i * .028; const V3 leaf[] = {{x - h, k * (half + .13), d + .08}, {x - h * .4, k * (half + .13), d}, {x + h * .4, k * (half + .13), d}, {x + h, k * (half + .13), d + .08}}; s.Tube(leaf, .02, .02, 6, Black); }
	}
}

namespace {

/* ---------------------------------------------------------------- Mail vans */

void Magpie(Shape &s)
{
	/* Of 1905: a coach body on a frame, black and white with some colour. 5.8 m. */
	Chassis(s, -.35, -5.6, .62, .40, {-1.05, -4.25}, .45);
	Hull hood;
	hood.levels = {{.72, -.42, -1.52, .34, .05}, {.98, -.42, -1.52, .35, .05}};
	hood.Top(.24, .24, 6, .02);
	hood.Skin(s, [](double) { return Livery; });
	for (double k : {1.0, -1.0}) for (int i = 0; i < 5; i++) hood.Side(s, k, -.74 - i * .13, -.68 - i * .13, .80, .96, .02, .014, Black);
	Radiator(s, -.30, .36, .62, 1.22, Brass);
	for (double k : {-1.0, 1.0}) {
		RoundLamp(s, {-.36, k * .60, 1.0}, .12, .19, Brass, Light); s.Bar({-.46, k * .38, .80}, {-.46, k * .60, .90}, .018, .018, 6, Black);
		Fender(s, {-1.05, k * .87, .45}, .54, .28, .3, Pi - .2, Black); Fender(s, {-4.25, k * .89, .45}, .54, .32, .25, Pi - .25, Black);
		s.Box({-3.55, k * .86 - .14, .38}, {-1.62, k * .86 + .14, .42}, Floor, .012);
	}
	/* Seat, open at the sides. */
	s.Box({-1.60, -.82, .72}, {-1.52, .82, 1.36}, Livery, .02);
	s.Box({-2.45, -.90, .70}, {-1.55, .90, .76}, Floor, .01);
	s.Box({-2.45, -.82, .76}, {-2.02, .82, 1.10}, Livery, .02); s.Box({-2.43, -.80, 1.10}, {-2.0, .80, 1.20}, Seat, .04);
	SteeringWheel(s, {-1.86, -.34, 1.44}, .19);
	Person(s, {-2.22, -.34, 1.20}, Made(Surface::Cloth, 0x35506E, .9), Made(Surface::Cloth, 0x26364C, .9), true);
	for (double k : {-1.0, 1.0}) s.Bar({-1.58, k * .80, 1.36}, {-1.58, k * .84, 2.40}, .022, .022, 8, Brass);
	/* The body. */
	Hull b;
	b.levels = {{.78, -2.45, -5.66, .84, .06}, {1.10, -2.45, -5.72, .98, .06}, {2.36, -2.45, -5.72, 1.0, .06}};
	b.Skin(s, [](double z) { return z < 1.2 ? Livery : Ivory; });
	b.Band(s, 1.10, 1.20, .014, Livery); b.Band(s, 1.20, 1.235, .028, Brass); b.Band(s, 2.28, 2.36, .02, Livery);
	for (double k : {-1.0, 1.0}) {
		for (double x : {-2.62, -3.32, -4.84, -5.54}) b.Side(s, k, x - .035, x + .035, 1.24, 2.28, 0, .020, Livery);
		Letter(s, b, k, -4.08, 1.78, 1.25);
		for (double x : {-2.97, -5.19}) { b.Side(s, k, x - .20, x + .20, 1.44, 2.10, .19, .016, Oak); b.Side(s, k, x - .17, x + .17, 1.47, 2.07, .165, .022, Glass); b.Side(s, k, x - .012, x + .012, 1.49, 2.05, 0, .030, Oak); }
	}
	BackDoors(s, b, .80, .96, 2.24, Livery, true);
	/* A round roof that reaches over the seat. */
	Hull roof;
	roof.levels = {{2.36, -1.48, -5.86, 1.08, .10}, {2.42, -1.44, -5.90, 1.12, .12}};
	roof.Top(.24, .55, 7, .15);
	roof.Skin(s, [](double) { return Ivory; });
	for (double k : {-1.0, 1.0}) { RoundLamp(s, {-5.74, k * .88, 1.02}, .045, .07, Brass, Red, true); Lantern(s, {-1.66, k * .92, 2.30}, .8); }
	PlateNumber(s, {-5.80, 0, .72}, true);
	const V3 horn[] = {{-1.5, .90, 1.24}, {-1.36, .92, 1.26}, {-1.24, .92, 1.26}}; s.Tube(horn, .018, .025, 8, Brass);
	{ const Placed p(s, FaceForward(s.at.Moved({-1.24, .92, 1.26}))); s.Lathe({0, 0, 0}, {{.025, 0}, {.04, .05}, {.09, .10}, {.08, .10}, {.03, .06}, {0, .05}}, 16, Brass); }
}

/** Front of a van or truck with a bonnet, as in the thirties. */
void Bonnet(Shape &s, double x0, double x1, double half, double z0, double z1)
{
	Hull hood;
	hood.levels = {{z0, x0, x1, half * .92, .20}, {z1 - .30, x0 + .02, x1, half, .22}};
	hood.Top(.30, half * .7, 8, .25);
	hood.Skin(s, [](double) { return Livery; });
	const double mid = (x0 + x1) / 2;
	for (double k : {1.0, -1.0}) { for (int i = 0; i < 7; i++) hood.Side(s, k, mid - .40 + i * .10, mid - .35 + i * .10, z0 + .26, z1 - .36, .02, .012, Black); hood.Side(s, k, x1 + .1, x0 - .24, z1 - .27, z1 - .24, 0, .014, Chrome); }
	s.Box({x1, -.012, z1 - .01}, {x0 - .20, .012, z1 + .025}, Chrome, .006);
}

void Wagtail(Shape &s)
{
	/* Of 1938: round, with a tail that slopes down. 6.4 m. */
	Hull b;
	b.levels = {{.36, -1.75, -6.28, .98, .30}, {.46, -1.72, -6.36, 1.05, .36}, {1.15, -1.72, -6.34, 1.08, .42}, {1.70, -1.90, -6.12, 1.04, .44}, {2.02, -2.02, -5.90, .98, .46}};
	b.Top(.38, .60, 8, 1.35);
	b.Skin(s, [](double z) { return z > 2.06 ? Ivory : Livery; });
	b.Band(s, 1.12, 1.18, .016, Ivory);
	Bonnet(s, -.34, -1.95, .50, .52, 1.36);
	Radiator(s, -.27, .33, .58, 1.26, Chrome);
	for (double k : {-1.0, 1.0}) {
		Fender(s, {-1.20, k * .90, .42}, .50, .42, .0, Pi - .05, Livery.Times(.92));
		b.Arch(s, k, -4.85, .42, .52, Livery.Times(.92));
		RoundLamp(s, {-.42, k * .60, 1.0}, .14, .24, Chrome, Light); s.Bar({-.54, k * .46, .88}, {-.52, k * .60, .90}, .02, .02, 8, Chrome);
		s.Box({-3.6, k * .96 - .16, .34}, {-1.68, k * .96 + .12, .39}, Black, .015);
		b.Side(s, k, -3.10, -2.14, .50, 2.06, .10, .008, Livery.Times(.94)); b.Window(s, k, -2.98, -2.26, 1.36, 1.96, .12, Chrome); b.Side(s, k, -3.02, -2.84, 1.20, 1.235, .015, .03, Chrome);
		Letter(s, b, k, -4.75, 1.52, 1.35);
		for (int i = 0; i < 3; i++) b.Side(s, k, -6.05 + i * .06, -5.45 + i * .10, .72 + i * .09, .75 + i * .09, .0, .014, Ivory);
		RoundLamp(s, {-6.36, k * .80, .84}, .05, .05, Chrome, Red, true);
		Mirror(s, {-1.95, k * 1.0, 1.72}, k, .12);
	}
	b.EndWindow(s, false, -.80, -.04, 1.40, 1.96, .12, Chrome); b.EndWindow(s, false, .04, .80, 1.40, 1.96, .12, Chrome);
	Wiper(s, b, -.62, 1.40, .16); Wiper(s, b, .16, 1.40, .16);
	BackDoors(s, b, .62, .60, 1.96, Livery.Times(.94), true);
	for (double x : {-.07, -6.42}) { s.Bar({x, -.85, .52}, {x, .85, .52}, .042, .042, 12, Chrome); for (double y : {-.4, .4}) s.Box({x > -1 ? -.40 : -6.42, y - .03, .48}, {x > -1 ? -.07 : -6.30, y + .03, .56}, Black, .008); }
	s.Box({-1.8, -.45, .46}, {-.38, .45, .60}, Black, .02);
	PlateNumber(s, {-.022, 0, .54}, false); PlateNumber(s, {-6.40, 0, .74}, true);
	{
		/* The bird of its name, a bright line below, and parcels on the roof. */
		const Painting side = PaintingOn(b, .2);
		side.Wagtail(s, {-3.66, 1.50, 0}, .66, Ivory, Livery);
		const V3 spear[] = {{-1.95, .92, .006}, {-2.3, .92, .022}, {-3.9, .92, .016}, {-4.24, .92, .002}}; side.Line(s, spear, Chrome);
		side.Spot(s, {-5.62, 1.32, 0}, .065, .065, Chrome); side.Spot(s, {-5.62, 1.32, 0}, .02, .02, Black, 0, 8);
		for (double k : {-1.0, 1.0}) {
			for (double x : {-3.13, -4.30}) b.Side(s, k, x - .008, x + .008, .50, 2.0, 0, .009, Livery.Times(.70));
			for (double z : {.70, 1.78}) b.Side(s, k, -3.17, -3.09, z - .05, z + .05, .015, .024, Chrome);
			const V3 rail[] = {{-3.20, k * .55, 2.36}, {-3.22, k * .55, 2.56}, {-5.10, k * .55, 2.53}, {-5.12, k * .55, 2.30}}; s.Tube(rail, .014, .014, 7, Chrome);
			for (double x : {-3.85, -4.5}) s.Bar({x, k * .55, 2.32}, {x, k * .55, 2.55}, .010, .010, 6, Chrome);
			s.Blob({-2.12, k * .62, 2.32}, {.06, .035, .035}, 10, Amber);
		}
		for (double x : {-3.22, -5.10}) s.Bar({x, -.55, 2.54}, {x, .55, 2.54}, .012, .012, 6, Chrome);
		const struct { double x, y, lx, ly, high; uint32_t rgb; } parcels[] = {{-3.52, .20, .22, .26, .26, 0xC79A62}, {-3.50, -.26, .20, .17, .18, 0xD8B57C}, {-4.08, -.10, .26, .36, .20, 0xB9824E}, {-4.70, .14, .24, .32, .30, 0xC79A62}, {-4.12, -.08, .17, .20, .38, 0xDCC394}};
		for (const auto &p : parcels) {
			const double z = 2.40, low = p.high > .35 ? z + .20 : z;
			s.Box({p.x - p.lx, p.y - p.ly, low}, {p.x + p.lx, p.y + p.ly, z + p.high}, Made(Surface::Plain, p.rgb, .9), .02);
			const Paint cord = Made(Surface::Cloth, 0x8E3B2E, .8);
			s.Box({p.x - .012, p.y - p.ly - .006, low + .01}, {p.x + .012, p.y + p.ly + .006, z + p.high + .006}, cord, .003); s.Box({p.x - p.lx - .006, p.y - .012, low + .01}, {p.x + p.lx + .006, p.y + .012, z + p.high + .008}, cord, .003);
		}
	}
	{ const V3 tail[] = {{-2.3, 0, 2.38}, {-2.5, 0, 2.52}, {-2.75, 0, 2.60}, {-3.0, 0, 2.58}}; s.Tube(tail, .03, .008, 8, Chrome); s.Blob({-2.22, 0, 2.42}, {.10, .05, .05}, 12, Chrome); s.Bar({-2.12, 0, 2.43}, {-2.04, 0, 2.43}, .014, .002, 6, Brass); } // A small bird on the roof.
}

void Swift(Shape &s)
{
	/* Of 1974: a high van with a short nose. 7.8 m. */
	Hull b;
	b.levels = {{.32, -.16, -7.72, 1.05, .16}, {.44, -.06, -7.78, 1.11, .20}, {.95, -.05, -7.8, 1.13, .20}, {1.18, -.22, -7.8, 1.13, .20}, {1.24, -.52, -7.8, 1.13, .20}, {2.12, -1.15, -7.78, 1.10, .20}, {2.55, -1.75, -7.75, 1.08, .18}};
	b.Top(.24, .30, 7, .8);
	b.Skin(s, [](double z) { return z > 2.6 ? Ivory : Livery; });
	for (double k : {1.0, -1.0}) {
		b.Arch(s, k, -1.30, .42, .51, Black); b.Arch(s, k, -5.75, .42, .51, Black);
		/* Two bent stripes, fast as its name. */
		for (int i = 0; i < 96; i++) { const double x = -7.7 + i * .0708, u = i / 95.0, z = 1.30 + .62 * (1 - u) * (1 - u); if (std::abs(x + 5.75) < .60 && z < 1.3) continue; b.Side(s, k, x, x + .0735, z - .30, z - .16, 0, .021, Ivory); b.Side(s, k, x, x + .0735, z - .12, z - .07, 0, .021, Amber); }
		b.Side(s, k, -2.45, -1.0, .52, 2.10, .08, .006, Livery.Times(.95)); b.Window(s, k, -2.30, -1.42, 1.32, 2.04, .10, Rubber); b.Side(s, k, -2.38, -2.18, 1.14, 1.19, .02, .03, Black);
		b.Side(s, k, -3.86, -2.62, .50, 2.40, .05, .012, Livery.Times(.95)); b.Side(s, k, -7.4, -2.65, 1.98, 2.02, 0, .022, Silver); b.Side(s, k, -3.80, -3.74, 1.05, 1.30, .02, .034, Black);
		Letter(s, b, k, -5.55, 2.06, 1.5);
		b.End(s, false, k > 0 ? .64 : -1.0, k > 0 ? 1.0 : -.64, .70, .92, .04, .012, Black); b.End(s, false, k > 0 ? .67 : -.92, k > 0 ? .92 : -.67, .72, .90, .05, .022, Light); b.End(s, false, k > 0 ? .94 : -1.12, k > 0 ? 1.12 : -.94, .72, .90, .03, .022, Amber);
		b.End(s, true, k > 0 ? .94 : -1.08, k > 0 ? 1.08 : -.94, .80, 1.10, .03, .02, Red); b.End(s, true, k > 0 ? .94 : -1.08, k > 0 ? 1.08 : -.94, 1.12, 1.24, .03, .02, Amber);
		Mirror(s, {-1.05, k * 1.10, 1.62}, k, .20);
	}
	b.End(s, false, -.60, .60, .66, .92, .04, .012, Black); for (int i = 0; i < 4; i++) b.End(s, false, -.56, .56, .69 + i * .055, .71 + i * .055, 0, .020, Silver);
	b.End(s, false, -1.02, 1.02, 1.28, 2.06, .12, .012, Rubber); b.End(s, false, -.98, .98, 1.32, 2.02, .09, .02, Glass);
	Wiper(s, b, -.70, 1.32, .30); Wiper(s, b, .08, 1.32, .30);
	for (bool back : {false, true}) b.End(s, back, -1.16, 1.16, .34, .54, .04, .05, Black);
	BackDoors(s, b, .86, .62, 2.46, Livery.Times(.95), true);
	PlateNumber(s, {-.03, 0, .46}, false); PlateNumber(s, {-7.85, 0, .46}, true);
	for (double y : {-.78, .78}) { s.Bar({-2.4, y, 2.92}, {-7.3, y, 2.92}, .02, .02, 8, Silver); for (double x = -2.5; x > -7.3; x -= 1.18) s.Bar({x, y, 2.70}, {x, y, 2.92}, .014, .014, 6, Silver); }
	for (int i = 0; i < 5; i++) s.Bar({-2.5 - i * 1.18, -.78, 2.90}, {-2.5 - i * 1.18, .78, 2.90}, .016, .016, 6, Silver);
	{
		/* Three swifts that climb along the stripes, pressed panels, lamps and guards along its sides. */
		const Painting side = PaintingOn(b, .2);
		side.Swift(s, {-4.62, 1.72, 0}, .62, .25, Ivory); side.Swift(s, {-3.98, 2.20, 0}, .40, .35, Ivory); side.Swift(s, {-6.78, 2.26, 0}, .36, .30, Ivory);
		for (double k : {-1.0, 1.0}) {
			for (double x : {-2.55, -3.95, -5.05, -6.45, -7.35}) b.Side(s, k, x - .010, x + .010, .56, 2.5, 0, .009, Livery.Times(.70));
			for (double x : {-4.95, -4.40, -3.62, -3.05}) b.Side(s, k, x, x + .40, .66, .94, .05, .013, Livery.Times(.88));
			b.Side(s, k, -5.08, -1.98, .47, .58, .03, .030, Black); b.Side(s, k, -7.62, -6.42, .47, .58, .03, .030, Black);
			for (double x : {-2.2, -4.25, -6.7}) b.Side(s, k, x - .06, x + .06, .60, .645, .015, .026, Amber);
			b.Side(s, k, -6.90, -6.68, 1.02, 1.24, .05, .018, Livery.Times(.80)); b.Side(s, k, -6.75, -6.71, 1.10, 1.16, .01, .028, Black);
		}
		const struct { double x, y, lx, ly, high; uint32_t rgb; } load[] = {{-3.2, .28, .42, .40, .34, 0xC79A62}, {-3.3, -.42, .34, .26, .26, 0x5F93A6}, {-4.5, -.05, .50, .62, .30, 0xD8B57C}, {-6.3, .10, .55, .55, .22, 0xB9824E}};
		for (const auto &p : load) { s.Box({p.x - p.lx, p.y - p.ly, 2.92}, {p.x + p.lx, p.y + p.ly, 2.92 + p.high}, Made(Surface::Plain, p.rgb, .9), .025); for (double e : {-.5, .5}) s.Box({p.x + e * p.lx - .02, p.y - p.ly - .006, 2.93}, {p.x + e * p.lx + .02, p.y + p.ly + .006, 2.926 + p.high}, Black, .003); }
		for (double y : {.50, .84}) s.Bar({-7.90, y, .72}, {-7.84, y, 2.90}, .014, .014, 6, Silver);
		for (int i = 0; i < 8; i++) s.Bar({-7.895 + i * .007, .50, .85 + i * .27}, {-7.895 + i * .007, .84, .85 + i * .27}, .011, .011, 6, Silver);
	}
}

/* ---------------------------------------------------------------- Trucks: everything but the body */

void Donkey(Shape &s)
{
	/* Of 1906, with solid tyres. The body goes from 2.45 m to 6.05 m, .92 m high. */
	Chassis(s, -.30, -6.05, .70, .42, {-1.10, -4.70}, .45);
	Hull hood;
	hood.levels = {{.76, -.40, -1.50, .38, .06}, {1.06, -.40, -1.50, .39, .06}};
	hood.Top(.20, .26, 6, .02);
	hood.Skin(s, [](double) { return Livery; });
	for (double k : {1.0, -1.0}) for (int i = 0; i < 5; i++) hood.Side(s, k, -.72 - i * .13, -.66 - i * .13, .84, 1.02, .02, .014, Black);
	Radiator(s, -.27, .41, .62, 1.30, Brass);
	const V3 crank[] = {{-.25, 0, .58}, {-.15, 0, .58}, {-.14, 0, .46}, {-.06, 0, .45}}; s.Tube(crank, .016, .016, 8, Black);
	for (double k : {-1.0, 1.0}) {
		RoundLamp(s, {-.40, k * .64, 1.02}, .12, .19, Brass, Light); s.Bar({-.50, k * .44, .82}, {-.50, k * .64, .92}, .018, .018, 6, Black);
		Fender(s, {-1.10, k * .88, .45}, .54, .28, .3, Pi - .2, Black);
		s.Box({-2.35, k * .84 - .16, .42}, {-1.68, k * .84 + .16, .46}, Floor, .012);
	}
	s.Box({-1.58, -.86, .80}, {-1.50, .86, 1.46}, Livery, .02);
	s.Box({-2.36, -.92, .78}, {-1.54, .92, .84}, Floor, .01);
	s.Box({-2.36, -.86, .84}, {-1.96, .86, 1.16}, Livery, .02); s.Box({-2.34, -.84, 1.16}, {-1.94, .84, 1.26}, Seat, .04); s.Box({-2.38, -.86, 1.26}, {-2.30, .86, 1.72}, Livery, .02);
	SteeringWheel(s, {-1.80, -.36, 1.50}, .20);
	Person(s, {-2.14, -.36, 1.26}, Made(Surface::Cloth, 0x7A5A3A, .9), Made(Surface::Cloth, 0x5A4A3A, .9), true);
	/* Roof of cloth on four posts, with donkey's ears of brass. */
	for (double k : {-1.0, 1.0}) for (double x : {-1.54, -2.34}) s.Bar({x, k * .82, 1.40}, {x, k * .82, 2.44}, .02, .02, 8, Brass);
	{ Hull roof; roof.levels = {{2.40, -1.36, -2.44, .92, .10}, {2.46, -1.34, -2.46, .94, .12}}; roof.Top(.12, .40, 5, .4); roof.Skin(s, [](double) { return Second(Made(Surface::Cloth, 0xE6D8B8, .9)); }); }
	for (double k : {-1.0, 1.0}) s.Lathe({-.34, k * .10, 1.30}, {{.02, 0}, {.035, .05}, {.03, .11}, {0, .17}}, 10, Brass);
	for (double k : {-1.0, 1.0}) RoundLamp(s, {-6.08, k * .40, .72}, .05, .08, Brass, Red, true);
	PlateNumber(s, {-6.07, 0, .72}, true);
}

/** Cab with doors and a windscreen in two parts. */
Hull Cab(double x0, double x1, double z0, double belt, double top, double half, double round, double rake)
{
	Hull b;
	b.levels = {{z0, x0, x1, half * .95, round * .8}, {z0 + .10, x0, x1, half, round}, {belt, x0, x1, half, round}, {top, x0 - rake, x1 + rake * .3, half * .95, round}};
	return b;
}

void Ox(Shape &s)
{
	/* Of 1930. The body goes from 3.0 m to 7.7 m, 1.02 m high. */
	Chassis(s, -.35, -7.72, .74, .44, {-1.45, -5.95}, .48);
	Hull b = Cab(-1.92, -2.90, .62, 1.55, 2.24, 1.02, .22, .10);
	b.Top(.22, .34, 7, .9);
	b.Skin(s, [](double z) { return z > 2.26 ? Ivory : Livery; });
	b.Band(s, 1.44, 1.49, .014, Ivory);
	Bonnet(s, -.38, -2.05, .50, .66, 1.58);
	Radiator(s, -.30, .42, .66, 1.50, Chrome);
	/* Horns of an ox above the radiator. */
	for (double k : {-1.0, 1.0}) { const V3 horn[] = {{-.36, k * .05, 1.54}, {-.35, k * .16, 1.56}, {-.34, k * .24, 1.63}, {-.34, k * .25, 1.73}}; s.Tube(horn, .030, .006, 8, Made(Surface::Plain, 0xF3E6C8, .4)); }
	for (double k : {-1.0, 1.0}) {
		Fender(s, {-1.45, k * .94, .48}, .57, .42, .15, Pi - .1, Black);
		RoundLamp(s, {-.42, k * .68, 1.14}, .145, .24, Chrome, Light); s.Bar({-.54, k * .48, 1.0}, {-.52, k * .68, 1.02}, .022, .022, 8, Chrome);
		s.Box({-2.95, k * .92 - .20, .44}, {-1.95, k * .92 + .14, .49}, Black, .015);
		b.Side(s, k, -2.72, -2.06, .72, 2.18, .06, .008, Livery.Times(.94)); b.Window(s, k, -2.64, -2.14, 1.62, 2.10, .08, Chrome); b.Side(s, k, -2.68, -2.52, 1.34, 1.38, .015, .03, Chrome);
		Mirror(s, {-1.98, k * .98, 1.98}, k, .14);
		RoundLamp(s, {-7.75, k * .44, .76}, .05, .08, Chrome, Red, true);
	}
	b.EndWindow(s, false, -.82, -.04, 1.64, 2.14, .06, Chrome); b.EndWindow(s, false, .04, .82, 1.64, 2.14, .06, Chrome);
	b.EndWindow(s, true, -.42, .42, 1.66, 2.08, .08, Chrome);
	Wiper(s, b, -.60, 1.64, .12); Wiper(s, b, .20, 1.64, .12);
	{ const V3 a{-2.0, 0, 2.26}, c{-1.72, 0, 2.16}; s.Beam(a, c, {0, 1, 0}, 1.5, .03, Livery, .01); }
	s.Bar({-.12, -.92, .60}, {-.12, .92, .60}, .05, .05, 12, Black); for (double y : {-.44, .44}) s.Box({-.42, y - .04, .54}, {-.12, y + .04, .68}, Black, .008);
	PlateNumber(s, {-.05, 0, .60}, false); PlateNumber(s, {-7.74, 0, .74}, true);
	s.Bar({-3.4, .80, .66}, {-4.5, .80, .66}, .20, .20, 18, Livery.Times(.8)); s.Box({-4.4, -.98, .48}, {-3.5, -.62, .82}, Black, .03);
}

void Bison(Shape &s)
{
	/* Of 1957, with three axles. The body goes from 3.3 m to 9.5 m, 1.10 m high. */
	Chassis(s, -.35, -9.52, .82, .46, {-1.50, -6.45, -7.60}, .50);
	Hull b = Cab(-1.70, -3.12, .68, 1.75, 2.52, 1.14, .30, .14);
	b.Top(.28, .46, 8, .9);
	b.Skin(s, [](double z) { return z > 2.55 ? Ivory : Livery; });
	b.Band(s, 1.62, 1.68, .016, Ivory);
	/* A wide nose, with the wheels under it. */
	Hull nose;
	nose.levels = {{.62, -.28, -2.0, 1.02, .34}, {.74, -.20, -2.0, 1.10, .40}, {1.20, -.22, -2.0, 1.10, .42}};
	nose.Top(.10, .34, 5, .3); nose.levels.push_back({1.36, -.34, -2.0, .60, .30}); nose.levels.push_back({1.62, -.42, -2.0, .56, .28}); nose.Top(.16, .34, 6, .6);
	nose.Skin(s, [](double) { return Livery; });
	for (double k : {1.0, -1.0}) {
		nose.Arch(s, k, -1.50, .50, .58, Livery.Times(.9));
		const V3 at = nose.P(nose.OnEnd(k * .76, 1.0, false), 1.0, k); RoundLamp(s, at + V3{.05, 0, 0}, .15, .16, Chrome, Light);
		nose.End(s, false, k > 0 ? 1.02 : -1.18, k > 0 ? 1.18 : -1.02, 1.0, 1.08, .03, .02, Amber);
		b.Side(s, k, -2.82, -2.0, .76, 2.46, .10, .008, Livery.Times(.94)); b.Window(s, k, -2.72, -2.10, 1.84, 2.38, .12, Chrome); b.Side(s, k, -2.76, -2.56, 1.50, 1.55, .015, .03, Chrome);
		for (int i = 0; i < 2; i++) s.Box({-2.75, k * 1.06 - .12, .44 + i * .22}, {-2.05, k * 1.06 + .08, .47 + i * .22}, Black, .01);
		Mirror(s, {-1.82, k * 1.10, 2.20}, k, .20);
		RoundLamp(s, {-9.56, k * .46, .84}, .06, .08, Chrome, Red, true);
	}
	nose.End(s, false, -.50, .50, .80, 1.50, .16, .03, Chrome); nose.End(s, false, -.43, .43, .86, 1.44, .12, .036, Night); for (int i = 0; i < 6; i++) nose.End(s, false, -.43, .43, .90 + i * .09, .93 + i * .09, 0, .046, Chrome);
	{ s.Blob({-.32, 0, 1.68}, {.12, .11, .09}, 14, Chrome); for (double k : {-1.0, 1.0}) { const V3 horn[] = {{-.32, k * .09, 1.70}, {-.31, k * .17, 1.71}, {-.30, k * .20, 1.79}}; s.Tube(horn, .022, .005, 8, Chrome); } }
	b.EndWindow(s, false, -.94, -.03, 1.84, 2.42, .12, Rubber); b.EndWindow(s, false, .03, .94, 1.84, 2.42, .12, Rubber); b.EndWindow(s, true, -.55, .55, 1.86, 2.32, .10, Rubber);
	Wiper(s, b, -.68, 1.84, .18); Wiper(s, b, .24, 1.84, .18);
	s.Box({-.24, -1.18, .46}, {-.02, 1.18, .68}, Chrome, .05); PlateNumber(s, {-.005, 0, .57}, false); PlateNumber(s, {-9.54, 0, .84}, true);
	/* Pipe that stands up behind the cab, a tank and a spare wheel. */
	s.Bar({-3.20, .92, .80}, {-3.20, .92, 1.7}, .05, .05, 12, Pipe); s.Bar({-3.20, .92, 1.7}, {-3.20, .92, 2.5}, .085, .085, 16, Chrome); { const V3 end[] = {{-3.20, .92, 2.5}, {-3.20, .92, 2.86}, {-3.24, .92, 2.98}, {-3.34, .92, 3.06}}; s.Tube(end, .05, .05, 12, Chrome); }
	s.Bar({-3.5, -.86, .72}, {-4.9, -.86, .72}, .24, .24, 20, Silver); for (double x : {-3.8, -4.6}) s.Bar({x - .03, -.86, .72}, {x + .03, -.86, .72}, .25, .25, 20, Black);
	s.Box({-4.8, .64, .50}, {-3.6, 1.05, .92}, Livery.Times(.8), .03);
	for (int i = 0; i < 5; i++) s.Blob({-1.95, -.66 + i * .33, 2.80}, {.07, .06, .04}, 10, Amber);
}

void Mammoth(Shape &s)
{
	/* Tractor of 1972. It turns at 4.8 m, 1.12 m high. */
	Chassis(s, -.35, -6.15, .80, .46, {-1.45, -4.25, -5.50}, .50);
	Hull b;
	b.levels = {{.52, -.14, -2.45, 1.16, .16}, {.64, -.04, -2.45, 1.23, .20}, {1.70, -.02, -2.45, 1.24, .20}, {2.72, -.20, -2.42, 1.20, .20}};
	b.Top(.24, .30, 7, .9);
	b.Skin(s, [](double z) { return z > 2.76 ? Ivory : Livery; });
	for (double k : {1.0, -1.0}) {
		b.Arch(s, k, -1.45, .50, .60, Black);
		b.Side(s, k, -2.40, -.10, 1.44, 1.56, 0, .010, Ivory); b.Side(s, k, -2.40, -.10, 1.38, 1.41, 0, .010, Ivory);
		b.Side(s, k, -1.62, -.42, 1.62, 2.66, .08, .006, Livery.Times(.95)); b.Window(s, k, -1.52, -.52, 1.78, 2.52, .10, Rubber); b.Side(s, k, -1.56, -1.36, 1.64, 1.69, .02, .03, Black);
		b.Side(s, k, -2.28, -1.80, 1.90, 2.40, .08, .012, Rubber); b.Side(s, k, -2.25, -1.83, 1.93, 2.37, .06, .02, Glass);
		for (double z : {.60, .92}) s.Box({-.82, k * 1.18 - .08, z}, {-.40, k * 1.18 + .08, z + .03}, Silver, .008);
		s.Bar({-1.66, k * 1.27, 1.2}, {-1.66, k * 1.27, 1.9}, .016, .016, 8, Chrome);
		b.End(s, false, k > 0 ? .66 : -1.16, k > 0 ? 1.16 : -.66, .74, .98, .05, .014, Black); for (double u : {.78, .98}) { const double z = .86; RoundLamp(s, b.P(b.OnEnd(k * u, z, false), z, k) + V3{.022, 0, 0}, .092, .06, Chrome, Light); } b.End(s, false, k > 0 ? 1.18 : -1.32, k > 0 ? 1.32 : -1.18, .78, .94, .03, .022, Amber);
		Mirror(s, {-.22, k * 1.18, 2.50}, k, .34);
		/* Tusks. */
		const V3 tusk[] = {{-.02, k * .46, .72}, {.02, k * .54, .62}, {.05, k * .66, .56}, {.05, k * .80, .58}, {.04, k * .88, .68}}; s.Tube(tusk, .055, .012, 12, Made(Surface::Plain, 0xF5EBD0, .35));
		/* Mudguards over the wheels at the back, a tank and air. */
		for (double x : {-4.25, -5.50}) Fender(s, {x, k * .98, .50}, .56, .50, .5, Pi - .5, Black);
		s.Bar({-2.62, k * .92, .74}, {-3.62, k * .92, .74}, .27, .27, 22, k > 0 ? Silver : Livery.Times(.85)); for (double x : {-2.85, -3.4}) s.Bar({x - .03, k * .92, .74}, {x + .03, k * .92, .74}, .28, .28, 22, Black);
		RoundLamp(s, {-6.18, k * .70, .84}, .07, .08, Black, Red, true); s.Box({-6.18, std::min(k * .4, k * .8), .76}, {-6.12, std::max(k * .4, k * .8), .92}, Black, .01);
	}
	b.EndWindow(s, false, -1.08, 1.08, 1.74, 2.54, .12, Rubber); b.End(s, false, -.014, .014, 1.76, 2.52, 0, .026, Rubber);
	for (double u : {-.85, -.10, .60}) Wiper(s, b, u, 1.74, .22);
	b.End(s, false, -.92, .92, 1.08, 1.46, .05, .014, Black); for (int i = 0; i < 5; i++) b.End(s, false, -.88, .88, 1.12 + i * .065, 1.145 + i * .065, 0, .024, Chrome);
	b.End(s, false, -1.18, 1.18, .54, .70, .04, .06, Silver); PlateNumber(s, {.03, 0, .62}, false);
	s.Beam({-.24, 0, 2.72}, {.10, 0, 2.62}, {0, 1, 0}, 2.2, .035, Livery, .012);
	for (int i = 0; i < 5; i++) s.Blob({-.42, -.88 + i * .44, 3.0}, {.07, .06, .04}, 10, Amber);
	/* Shield on the roof for the wind, horns, and the plate where the trailer turns. */
	{ Hull w; w.levels = {{2.92, -.75, -2.25, 1.02, .25}, {3.45, -1.55, -2.2, .96, .25}}; w.Top(.14, .25, 5, .8); w.Skin(s, [](double) { return Livery; }); w.End(s, false, -.6, .6, 3.06, 3.30, .06, .012, Ivory); }
	for (double y : {-.95, .95}) { const Placed p(s, FaceForward(s.at.Moved({-.85, y * 1.16, 2.98}))); s.Lathe({0, 0, 0}, {{.03, -.35}, {.028, 0}, {.04, .12}, {.085, .24}, {.075, .24}, {.03, .14}, {0, .13}}, 14, Chrome); }
	s.Bar({-2.58, .70, .8}, {-2.58, .70, 3.25}, .07, .07, 14, Chrome); s.Bar({-2.58, -.70, .8}, {-2.58, -.70, 3.25}, .07, .07, 14, Chrome);
	s.Lathe({-4.8, 0, .98}, {{.50, 0}, {.50, .09}, {.10, .11}, {0, .11}}, 28, Silver); for (double y : {-.4, .4}) s.Box({-5.1, y - .06, .88}, {-4.5, y + .06, 1.02}, Black, .01);
	{ std::vector<V3> hose; for (int i = 0; i <= 40; i++) { const double t = i / 40.0, a = t * 14 * Pi; hose.push_back({-2.55 - t * 1.15, .15 + .07 * std::cos(a), 1.65 - .35 * std::sin(Pi * t) + .07 * std::sin(a)}); } s.Tube(hose, .012, .012, 6, Made(Surface::Plain, 0xD9483B, .4)); }
	PlateNumber(s, {-6.17, 0, .82}, true);
}

void Trailer(Shape &s)
{
	/* What lies under the body behind the Mammoth: 3.75 m to 16.15 m. The deck is 1.25 m high. */
	for (double y : {-.5, .5}) { s.Box({-16.1, y - .06, .86}, {-5.9, y + .06, 1.10}, Black, .012); s.Beam({-5.9, y, 1.02}, {-5.3, y, 1.09}, {0, 1, 0}, .12, .12, Black, .01); s.Box({-5.35, y - .06, 1.03}, {-3.75, y + .06, 1.12}, Black, .01); }
	for (double x = -6.4; x > -16; x -= 1.4) s.Box({x - .05, -.44, .92}, {x + .05, .44, 1.06}, Black, .01);
	for (double x : {-12.45, -13.60, -14.75}) { s.Bar({x, -.95, .50}, {x, .95, .50}, .07, .07, 12, Black); for (double k : {-1.0, 1.0}) { s.Box({x - .42, k * .52 - .05, .60}, {x + .42, k * .52 + .05, .68}, Black, .02); s.Box({x - .05, k * .52 - .05, .5}, {x + .05, k * .52 + .05, .90}, Black, .01); } }
	for (double k : {-1.0, 1.0}) {
		/* Legs to stand on, with a crank, and guards along the side. */
		s.Box({-6.95, k * .72 - .06, .42}, {-6.80, k * .72 + .06, 1.10}, Silver, .012); s.Box({-7.05, k * .72 - .12, .38}, {-6.70, k * .72 + .12, .42}, Black, .01); s.Beam({-6.88, k * .72, .60}, {-7.7, k * .55, .95}, {0, 1, 0}, .05, .05, Black, .006);
		for (double z : {.56, .78}) s.Box({-11.7, k * 1.17 - .02, z}, {-7.6, k * 1.17 + .02, z + .10}, Silver, .008);
		for (double x : {-7.9, -9.6, -11.4}) s.Beam({x, k * 1.15, .55}, {x, k * .56, 1.05}, {1, 0, 0}, .06, .05, Black, .006);
		for (int i = 0; i < 6; i++) RoundLamp(s, {-16.17, k * (.62 + .11 * (i % 3)), .76 + .13 * (i / 3)}, .045, .05, Black, i % 3 == 2 ? Amber : Red, true);
		s.Box({-15.55, std::min(k * .72, k * 1.2), .25}, {-15.51, std::max(k * .72, k * 1.2), 1.02}, Rubber, .01);
	}
	s.Box({-16.18, -1.18, .66}, {-16.10, 1.18, .98}, Black, .015); PlateNumber(s, {-16.19, 0, .82}, true);
	for (double y : {-.35, .35}) s.Box({-9.9, y * 1.0 - .28, .50}, {-9.1, y + .28, .84}, Livery.Times(.8), .03);
	s.Bar({-4.8, 0, 1.0}, {-4.8, 0, 1.10}, .06, .06, 12, Silver);
}

/* ---------------------------------------------------------------- Bodies: 1.2 m each, 2.4 m wide */

constexpr double Q = PART / 2, W = 1.2;

void BedFloor(Shape &s)
{
	Random r(16000);
	for (int i = 0; i < 8; i++) { const double y = -W + .03 + i * .2925; s.Box({-Q, y, -.045}, {Q, y + .28, 0}, Vary(Floor, r, .10), .006); }
	for (double k : {-1.0, 1.0}) s.Box({-Q, k * (W - .02) - .03, -.12}, {Q, k * (W - .02) + .03, .012}, Black, .006);
	s.Box({-.05, -W + .05, -.13}, {.05, W - .05, -.045}, Black, .008);
	for (double k : {-1.0, 1.0}) { std::vector<V3> hook; for (int i = 0; i <= 8; i++) { const double a = Pi * i / 8; hook.push_back({.05 * std::cos(a), k * (W + .02), -.12 - .05 * std::sin(a)}); } s.Tube(hook, .010, .010, 6, Black); }
}

void TipSide(Shape &s)
{
	for (double k : {-1.0, 1.0}) {
		s.Box({-Q, k * (W - .03) - .02, .0}, {Q, k * (W - .03) + .02, .80}, Livery, .004);
		s.Box({-Q, k * (W - .02) - .045, .78}, {Q, k * (W - .02) + .045, .86}, Livery, .012);
		for (double x : {-.3, .3}) s.Box({x - .045, k * W - .03, .0}, {x + .045, k * W + .03, .79}, Livery.Times(.92), .012);
	}
}
void TipEnd(Shape &s, double high)
{
	/* Stands at x = 0 and closes the front. Behind it is x < 0. */
	s.Box({-.05, -W + .01, 0}, {-.01, W - .01, high}, Livery, .004);
	s.Box({-.07, -W - .04, high - .04}, {.02, W + .04, high + .04}, Livery, .012);
	for (int i = 0; i < 5; i++) { const double y = -.96 + i * .48; s.Box({-.015, y - .04, .02}, {.035, y + .04, high - .04}, Livery.Times(.92), .01); }
	for (double k : {-1.0, 1.0}) { s.Box({-.06, k * W - .04, 0}, {.03, k * W + .04, high}, Livery.Times(.92), .01); s.Bar({.01, k * (W + .02), high - .1}, {.01, k * (W + .07), high - .1}, .03, .03, 10, Black); }
}

void StakeSide(Shape &s)
{
	for (double k : {-1.0, 1.0}) {
		s.Box({-.05, k * (W - .05) - .045, -.10}, {.05, k * (W - .05) + .045, 1.45}, Livery, .012);
		s.Box({-.055, k * (W - .05) - .05, 1.32}, {.055, k * (W - .05) + .05, 1.40}, Ivory, .008);
		s.Box({-.07, k * W - .02, -.12}, {.07, k * W + .05, .04}, Black, .01);
	}
	s.Box({-.05, -W + .1, .0}, {.05, W - .1, .07}, Black, .012);
}
void StakeEnd(Shape &s)
{
	for (double y : {-1.12, -.56, 0.0, .56, 1.12}) s.Box({-.06, y - .045, -.02}, {.03, y + .045, 1.5}, Livery, .012);
	for (double z : {.15, .65, 1.15, 1.5}) s.Box({-.05, -W + .03, z - .05}, {.02, W - .03, z + .05}, Livery.Times(.92), .01);
}

void LowSide(Shape &s)
{
	for (double k : {-1.0, 1.0}) {
		for (int i = 0; i < 2; i++) s.Box({-Q + .01, k * (W - .02) - .02, .015 + i * .20}, {Q - .01, k * (W - .02) + .02, .205 + i * .20}, i == 1 ? Livery : Livery.Times(.93), .008);
		for (double x : {-.42, .42}) { s.Box({x - .035, k * W - .005, .0}, {x + .035, k * W + .020, .40}, Black, .005); s.Bar({x - .05, k * (W + .015), .01}, {x + .05, k * (W + .015), .01}, .018, .018, 8, Black); }
	}
}
void LowEnd(Shape &s, double high)
{
	const int n = static_cast<int>(high / .2);
	for (int i = 0; i < n; i++) s.Box({-.045, -W + .02, .015 + i * .20}, {-.005, W - .02, .205 + i * .20}, i == n - 1 ? Livery : Livery.Times(.93), .008);
	for (double y : {-1.16, -.4, .4, 1.16}) s.Box({-.05, y - .035, 0}, {.02, y + .035, n * .2 + .02}, Black, .006);
}

void PenSide(Shape &s)
{
	Random r(16030);
	for (double k : {-1.0, 1.0}) {
		for (int i = 0; i < 6; i++) if (i != 4) s.Box({-Q, k * (W - .04) - .018, .03 + i * .27}, {Q, k * (W - .04) + .018, .22 + i * .27}, i == 5 ? Livery : Vary(Floor, r, .10), .008);
		for (double x : {-.45, .15}) s.Box({x - .04, k * W - .025, 0}, {x + .04, k * W + .02, 1.60}, Livery, .008);
	}
	for (int i = 0; i < 40; i++) { const V3 p{r.Around(.58), r.Around(1.1), .012 + .02 * r.Unit()}; const double a = r.In(0, Pi); s.Bar(p, p + V3{.14 * std::cos(a), .14 * std::sin(a), .012}, .007, .005, 4, Made(Surface::Cloth, 0xE6C266, .9)); }
}
void PenEnd(Shape &s)
{
	Random r(16031);
	for (int i = 0; i < 6; i++) s.Box({-.05, -W + .03, .03 + i * .27}, {-.01, W - .03, .22 + i * .27}, i == 5 ? Livery : Vary(Floor, r, .10), .008);
	for (double y : {-1.16, -.4, .4, 1.16}) s.Box({-.055, y - .045, 0}, {.02, y + .045, 1.60}, Livery, .008);
	s.Beam({.03, -.36, .1}, {.03, .36, 1.4}, {1, 0, 0}, .02, .09, Livery, .006);
}

/** Round tank along x, with its middle at z = .92. */
void TankPart(Shape &s)
{
	constexpr int N = 36;
	constexpr double RY = 1.08, RZ = .82, Z = .92;
	auto at = [](double x, double a, double more) { return V3{x, (RY + more) * std::cos(a), Z + (RZ + more) * std::sin(a)}; };
	auto n = [](double a) { return Norm({0, std::cos(a) / RY, std::sin(a) / RZ}); };
	const struct { double x0, x1, more; Paint p; } rings[] = {{-Q, Q, 0, Ivory}, {-.05, .05, .015, Silver}};
	for (const auto &g : rings) for (int i = 0; i < N; i++) {
		const double a = 2 * Pi * i / N, b = 2 * Pi * (i + 1) / N, mid = std::sin((a + b) / 2);
		const Paint p = g.more == 0 && std::abs(mid) < .30 ? Livery : g.p;
		Facing(s, at(g.x0, a, g.more), at(g.x1, a, g.more), at(g.x1, b, g.more), at(g.x0, b, g.more), n(a), n(a), n(b), n(b), p);
		if (g.more > 0) for (double x : {g.x0, g.x1}) { const V3 out{x > 0 ? 1.0 : -1.0, 0, 0}; Facing(s, at(x, a, g.more), at(x, b, g.more), at(x, b, -.01), at(x, a, -.01), out, out, out, out, g.p); }
	}
	for (double k : {-1.0, 1.0}) s.Beam({0, k * .50, 0}, {0, k * .78, .40}, {1, 0, 0}, .12, .10, Black, .01);
	s.Box({-.06, -.7, .0}, {.06, .7, .10}, Black, .01);
	/* A hatch, and a walk along the top. */
	s.Lathe({0, 0, 1.70}, {{.24, 0}, {.24, .10}, {.28, .11}, {.28, .15}, {.18, .20}, {0, .21}}, 24, Silver); s.Bar({-.22, 0, 1.92}, {.22, 0, 1.92}, .014, .014, 6, Black);
	for (int i = 0; i < 4; i++) s.Box({-Q, .34 + i * .08, 1.70}, {Q, .39 + i * .08, 1.725}, Silver, .004);
	for (double k : {-1.0, 1.0}) s.Box({-Q, k * (W - .06) - .05, .0}, {Q, k * (W - .06) + .05, .035}, Silver, .006);
}
void TankEnd(Shape &s)
{
	/* Round lid that goes to +x. */
	{ const Placed p(s, FaceForward(s.at.Moved({0, 0, .92}))); Shape lid; lid.Lathe({0, 0, 0}, {{1, 0}, {.97, .06}, {.86, .14}, {.6, .21}, {.3, .24}, {0, .25}}, 36, Ivory); for (const Triangle &t : lid.triangles) { auto q = [](V3 v) { return V3{v.x * 1.08, v.y * .82, v.z}; }; auto m = [](V3 v) { return Norm({v.x / 1.08, v.y / .82, v.z}); }; s.Tri(q(t.p[0]), q(t.p[1]), q(t.p[2]), m(t.n[0]), m(t.n[1]), m(t.n[2]), t.paint); } }
	for (double y : {-.17, .17}) s.Bar({.30, y, .15}, {.24, y, 1.72}, .014, .014, 6, Silver);
	for (int i = 0; i < 6; i++) s.Bar({.295 - i * .008, -.17, .28 + i * .24}, {.295 - i * .008, .17, .28 + i * .24}, .012, .012, 6, Silver);
	for (double y : {-.6, .6}) { const Placed p(s, FaceForward(s.at.Moved({.02, y, .10}))); s.Lathe({0, 0, 0}, {{.07, 0}, {.07, .16}, {.10, .17}, {.10, .22}, {0, .221}}, 16, Brass); }
}

void BoxPart(Shape &s)
{
	/* Closed body, 2.2 m high. */
	for (double k : {-1.0, 1.0}) {
		s.Box({-Q, k * (W - .03) - .02, .0}, {Q, k * (W - .03) + .02, 2.16}, Ivory, .003);
		s.Box({-Q, k * (W - .008) - .012, .45}, {Q, k * (W - .008) + .012, .82}, Livery, .003); s.Box({-Q, k * (W - .008) - .012, .87}, {Q, k * (W - .008) + .012, .92}, Livery, .003);
		for (double x : {-.4, 0.0, .4}) s.Box({x - .03, k * W - .02, .04}, {x + .03, k * W + .022, 2.10}, Ivory.Times(.93), .008);
		s.Box({-Q, k * W - .05, 2.10}, {Q, k * W + .03, 2.24}, Livery, .012); s.Box({-Q, k * W - .05, -.02}, {Q, k * W + .03, .08}, Livery, .012);
	}
	s.Box({-Q, -W + .04, 2.16}, {Q, W - .04, 2.21}, Ivory, .003);
	for (double x : {-.3, .3}) s.Box({x - .03, -W + .05, 2.20}, {x + .03, W - .05, 2.235}, Ivory.Times(.93), .006);
}
void BoxEnd(Shape &s)
{
	s.Box({-.05, -W + .02, .02}, {-.005, W - .02, 2.20}, Ivory, .004);
	for (double k : {-1.0, 1.0}) {
		s.Box({-.02, std::min(k * .015, k * 1.12), .08}, {.02, std::max(k * .015, k * 1.12), 2.12}, Ivory.Times(.96), .008);
		for (double y : {.30, .80}) { s.Bar({.045, k * y, .10}, {.045, k * y, 2.10}, .016, .016, 8, Silver); for (double z : {.2, 1.1, 2.0}) s.Box({.015, k * y - .04, z - .03}, {.065, k * y + .04, z + .03}, Black, .006); s.Beam({.07, k * y, .95}, {.07, k * (y - .20), .90}, {1, 0, 0}, .02, .035, Black, .004); }
		for (double z : {.35, 1.1, 1.85}) s.Box({.0, k * 1.13 - .06, z - .04}, {.035, k * 1.13 + .06, z + .04}, Black, .006);
		s.Box({-.055, k * W - .06, -.02}, {.03, k * W + .035, 2.24}, Livery, .012);
	}
	for (double z : {.03, 2.17}) s.Box({-.055, -W, z - .06}, {.03, W, z + .07}, Livery, .012);
}

void SafePart(Shape &s)
{
	/* Thick steel with rivets, 1.8 m high. */
	const Paint plate = Made(Surface::Metal, 0x5F6A70, .45);
	for (double k : {-1.0, 1.0}) {
		s.Box({-Q + .01, k * (W - .06) - .05, .0}, {Q - .01, k * (W - .06) + .05, 1.78}, plate, .03);
		s.Box({-Q, k * (W - .01) - .02, .55}, {Q, k * (W - .01) + .012, .80}, Livery, .006);
		s.Box({-.26, k * (W - .01) - .02, 1.12}, {.26, k * (W - .01) + .014, 1.48}, Black, .02); s.Box({-.20, k * (W - .01) - .02, 1.17}, {.20, k * (W - .01) + .018, 1.43}, Glass, .01); for (double x : {-.1, 0.0, .1}) s.Bar({x, k * (W + .018), 1.14}, {x, k * (W + .018), 1.46}, .012, .012, 6, Silver);
		for (int i = 0; i < 7; i++) for (double x : {-.53, .53}) s.Blob({x, k * (W - .01), .14 + i * .25}, {.022, .02, .022}, 6, Silver);
	}
	s.Box({-Q + .01, -W + .06, 1.70}, {Q - .01, W - .06, 1.84}, plate, .03);
	s.Lathe({0, 0, 1.84}, {{.12, 0}, {.12, .06}, {.17, .07}, {.12, .13}, {0, .14}}, 16, Silver);
}
void SafeEnd(Shape &s)
{
	const Paint plate = Made(Surface::Metal, 0x5F6A70, .45);
	s.Box({-.08, -W + .06, .0}, {.0, W - .06, 1.80}, plate, .03);
	/* A round door as in a bank. */
	const Placed p(s, FaceForward(s.at.Moved({-.01, 0, .92})));
	s.Lathe({0, 0, 0}, {{.66, 0}, {.66, .05}, {.58, .07}, {.56, .05}, {.46, .05}, {.44, .09}, {0, .09}}, 36, Silver);
	for (int i = 0; i < 12; i++) { const double a = 2 * Pi * i / 12; s.Bar({.62 * std::cos(a), .62 * std::sin(a), .04}, {.62 * std::cos(a), .62 * std::sin(a), .075}, .025, .02, 8, Brass); }
	s.Lathe({0, 0, .09}, {{.10, 0}, {.10, .05}, {0, .07}}, 16, Brass);
	for (int i = 0; i < 5; i++) { const double a = 2 * Pi * i / 5; s.Bar({.08 * std::cos(a), .08 * std::sin(a), .12}, {.28 * std::cos(a), .28 * std::sin(a), .12}, .018, .018, 8, Brass); s.Blob({.29 * std::cos(a), .29 * std::sin(a), .12}, {.03, .03, .03}, 8, Brass); }
}

/* ---------------------------------------------------------------- Loads. They stand on the deck */

void HeapLoad(Shape &s)
{
	/* 1.2 m of a heap, 2.3 m wide, that fits to the next one. */
	Random r(16100);
	constexpr int NX = 8, NY = 18;
	double more[NX + 1][NY + 1];
	for (auto &row : more) for (double &m : row) m = r.Around(.05);
	for (int k = 0; k <= NY; k++) more[NX][k] = more[0][k];
	auto at = [&](int i, int k) { const double x = -Q + PART * i / NX, v = -1 + 2.0 * k / NY; return V3{x, v * 1.14, .12 + .62 * (1 - std::pow(std::abs(v), 2.2)) + (k == 0 || k == NY ? 0 : more[i][k])}; };
	for (int i = 0; i < NX; i++) for (int k = 0; k < NY; k++) { const Paint p = Load.Times(r.In(.82, 1.1)); s.Tri(at(i, k), at(i + 1, k), at(i + 1, k + 1), p); s.Tri(at(i, k), at(i + 1, k + 1), at(i, k + 1), p); }
	for (int i = 0; i < 90; i++) {
		const double v = r.Around(.92), x = r.Around(Q - .04), z = .12 + .62 * (1 - std::pow(std::abs(v), 2.2)), size = r.In(.04, .10), a = r.In(0, 6), b = r.In(0, 6);
		const Placed p(s, s.at.Moved({x, v * 1.12, z + size * .2}).Turned(a).Tipped(b).Rolled(a * 2));
		s.Box({-size, -size * .8, -size * .7}, {size, size * .8, size * .7}, Load.Times(r.In(.8, 1.2)), size * .35);
	}
}

void LogLoad(Shape &s)
{
	/* A layer of trunks, 4 m long. */
	Random r(16110);
	for (int i = 0; i < 6; i++) {
		const double y = -.92 + i * .368, q = r.In(.155, .180), l = 1.92 + r.Around(.06), sag = r.Around(.02);
		const V3 path[] = {{-l, y, .18}, {-.6, y + sag, .18}, {.7, y - sag, .18}, {l, y, .18}};
		s.Tube(path, q, q * r.In(.86, .97), 14, Vary(Bark, r, .16));
		for (double k : {-1.0, 1.0}) { const Placed p(s, FaceForward(k > 0 ? s.at.Moved({l, y, .18}) : s.at.Moved({-l, y, .18}).Turned(Pi))); const double e = q * .86; s.Lathe({0, 0, 0}, {{e, -.01}, {e, .006}, {e * .75, .010}, {0, .011}}, 14, Vary(Made(Surface::Wood, 0xE8BD84, .85), r, .06)); s.Lathe({0, 0, .010}, {{e * .5, 0}, {e * .45, .003}, {0, .0035}}, 12, Made(Surface::Wood, 0xCB9358, .85)); }
	}
}

void StackLoad(Shape &s)
{
	/* A layer of boards or bars, 2.4 m long, on two pieces of wood, with straps. */
	Random r(16120);
	const Paint stuff = Made(Surface::Wood, 0xFFFFFF, .6, true);
	for (double x : {-.8, .8}) s.Box({x - .05, -1.0, 0}, {x + .05, 1.0, .06}, Pine, .008);
	for (int k = 0; k < 2; k++) for (int row = 0; row < 4; row++) for (int i = 0; i < 4; i++) { const double y = (k == 0 ? -1.0 : .04) + i * .24, x = r.Around(.02); s.Box({-1.16 + x, y, .062 + row * .085}, {1.16 + x, y + .232, .062 + row * .085 + .080}, stuff.Times(r.In(.86, 1.1)), .008); }
	for (double x : {-.62, .62}) for (int k = 0; k < 2; k++) { const double y0 = k == 0 ? -1.006 : .034, y1 = y0 + .968; s.Box({x - .02, y0, .058}, {x + .02, y1, .408}, Black, .004); }
}

void SackLoad(Shape &s)
{
	/* A layer of sacks, 1.2 m long. */
	Random r(16130);
	for (int i = 0; i < 2; i++) for (int k = 0; k < 4; k++) {
		const Placed p(s, s.at.Moved({-.30 + i * .60, -.825 + k * .55, .15}).Turned(r.Around(.10)));
		const Paint cloth = Vary(Made(Surface::Cloth, 0xDCC394, .95), r, .10);
		s.Blob({0, 0, 0}, {.31, .275, .15}, 16, cloth);
		s.Blob({-.28, 0, .02}, {.07, .20, .09}, 10, cloth.Times(.94)); s.Blob({.28, 0, .02}, {.07, .20, .09}, 10, cloth.Times(.94));
		s.Box({-.12, -.11, .125}, {.12, .11, .152}, Made(Surface::Cloth, 0xFFFFFF, .95, true), .01);
	}
}

void CrateLoad(Shape &s)
{
	/* A layer of open crates, 1.2 m long, with something round in them. */
	Random r(16140);
	for (int i = 0; i < 2; i++) for (int k = 0; k < 3; k++) {
		const Placed p(s, s.at.Moved({-.30 + i * .60, -.76 + k * .76, 0}).Turned(r.Around(.02)));
		const double x = .27, y = .35;
		s.Box({-x + .01, -y + .01, .01}, {x - .01, y - .01, .05}, Pine, .004);
		for (int e = 0; e < 3; e++) { const double z = .03 + e * .135; for (double q : {-1.0, 1.0}) { s.Box({-x, q * y - .012, z}, {x, q * y + .012, z + .11}, Vary(Pine, r, .12), .005); s.Box({q * x - .012, -y + .013, z}, {q * x + .012, y - .013, z + .11}, Vary(Pine, r, .12), .005); } }
		for (double a : {-1.0, 1.0}) for (double b : {-1.0, 1.0}) s.Box({a * (x - .03) - .02, b * (y - .03) - .02, .02}, {a * (x - .03) + .02, b * (y - .03) + .02, .42}, Pine, .004);
		for (int n = 0; n < 20; n++) s.Blob({-.19 + (n % 4) * .125 + r.Around(.02), -.27 + (n / 4) * .135 + r.Around(.02), .35 + r.Around(.02)}, {.068, .068, .062}, 8, Made(Surface::Plain, 0xFFFFFF, .5, true).Times(r.In(.8, 1.1)));
	}
}

void RollLoad(Shape &s)
{
	/* One large roll across the deck, 1.15 m high. */
	{ const Placed p(s, AlongY(s.at.Moved({0, 0, .575})));
	const Paint stuff = Made(Surface::Cloth, 0xFFFFFF, .85, true);
	s.Lathe({0, 0, -.95}, {{.11, .10}, {.12, .0}, {.545, .0}, {.575, .03}, {.575, 1.87}, {.545, 1.90}, {.12, 1.90}, {.11, 1.80}}, 40, stuff);
	for (double k : {-1.0, 1.0}) { for (double q : {.22, .32, .42, .50}) { const double z = k > 0 ? .950 : -.950; s.Lathe({0, 0, z}, {{k > 0 ? q + .012 : q, k > 0 ? 0 : -.004}, {k > 0 ? q : q + .012, k > 0 ? .004 : 0}}, 36, stuff.Times(.7)); } s.Bar({0, 0, k * .83}, {0, 0, k * .835}, .115, .115, 20, Night); }
	for (double z : {-.5, .5}) s.Lathe({0, 0, z - .03}, {{.574, 0}, {.582, .004}, {.582, .056}, {.574, .06}}, 40, Black); }
	for (double k : {-1.0, 1.0}) for (double y : {-.6, .6}) s.Box({k * .40 - .08, y - .06, 0}, {k * .40 + .08, y + .06, .10}, Pine, .02);
}

} // namespace

void MakeRoadTruck(Shape &s, int i)
{
	switch (i) {
		case piece::MAGPIE: Magpie(s); break;
		case piece::WAGTAIL: Wagtail(s); break;
		case piece::SWIFT: Swift(s); break;
		case piece::DONKEY: Donkey(s); break;
		case piece::OX: Ox(s); break;
		case piece::BISON: Bison(s); break;
		case piece::MAMMOTH: Mammoth(s); break;
		case piece::TRAILER: Trailer(s); break;
		case piece::BED_FLOOR: BedFloor(s); break;
		case piece::BED_TIP: TipSide(s); break;
		case piece::BED_TIP_END: TipEnd(s, .82); break;
		case piece::BED_STAKE: StakeSide(s); break;
		case piece::BED_STAKE_END: StakeEnd(s); break;
		case piece::BED_LOW: LowSide(s); break;
		case piece::BED_LOW_END: LowEnd(s, .4); break;
		case piece::BED_HEAD: LowEnd(s, 1.2); break;
		case piece::BED_PEN: PenSide(s); break;
		case piece::BED_PEN_END: PenEnd(s); break;
		case piece::BED_TANK: TankPart(s); break;
		case piece::BED_TANK_END: TankEnd(s); break;
		case piece::BED_BOX: BoxPart(s); break;
		case piece::BED_BOX_END: BoxEnd(s); break;
		case piece::BED_SAFE: SafePart(s); break;
		case piece::BED_SAFE_END: SafeEnd(s); break;
		case piece::HEAP_LOAD: HeapLoad(s); break;
		case piece::LOG_LOAD: LogLoad(s); break;
		case piece::STACK_LOAD: StackLoad(s); break;
		case piece::SACK_LOAD: SackLoad(s); break;
		case piece::CRATE_LOAD: CrateLoad(s); break;
		default: RollLoad(s); break;
	}
}

} // namespace rv::art
