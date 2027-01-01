// Riverfold: models of the later buses, vans, trucks and trams, from the Stag beetle to the Ginkgo. Axes as in road_buses.cpp.
#include "hull.h"

namespace rv::art {

namespace {

using namespace colour;
using namespace vehicle;

const Paint Grey = Made(Surface::Metal, 0x6E7479, .5), Glow = Made(Surface::Lamp, 0xFFF3D0, .3);

/** Windows side by side in one dark band. */
void Band(Shape &s, const Hull &b, double k, double a, double c, double low, double high, int n, double corner = .07)
{
	b.Side(s, k, a, c, low, high, corner, .010, Rubber);
	for (int i = 0; i < n; i++) { const double w = (c - a) / n; b.Side(s, k, a + i * w + .03, a + (i + 1) * w - .03, low + .04, high - .04, corner * .7, .018, Glass); }
}
/** One pane across an end, in a dark frame. */
void Pane(Shape &s, const Hull &b, bool back, double half, double low, double high, double corner, double glass_to = 0)
{
	b.End(s, back, -half, half, low, high, corner, .012, Rubber); b.End(s, back, -half + .05, half - .05, low + .05, (glass_to > 0 ? glass_to : high) - .05, corner * .8, .020, Glass);
}
/** Flat lamps on both sides of an end: `u` is the middle of each. */
void Lamps(Shape &s, const Hull &b, bool back, double u, double half, double z, double high, const Paint &light)
{
	for (double k : {-1.0, 1.0}) { b.End(s, back, k * u - half - .03, k * u + half + .03, z - high - .03, z + high + .03, .05, .014, Black); b.End(s, back, k * u - half, k * u + half, z - high, z + high, .04, .024, light); }
}
void Rear(Shape &s, const Hull &b, double u, double z, double tall = .14) { Lamps(s, b, true, u, .07, z, tall, Red); Lamps(s, b, true, u, .07, z + tall + .14, .06, Amber); }
void Skirts(Shape &s, const Hull &b, bool back = true) { b.End(s, false, -1.15, 1.15, b.levels[0].z + .03, b.levels[0].z + .19, .04, .04, Black); if (back) b.End(s, true, -1.15, 1.15, b.levels[0].z + .03, b.levels[0].z + .19, .04, .04, Black); }
void Arches(Shape &s, const Hull &b, std::initializer_list<double> xs, double r, const Paint &lip = Black) { for (double x : xs) for (double k : {-1.0, 1.0}) b.Arch(s, k, x, r, r + .09, lip); }
/** Low smooth box on a roof. */
void Pod(Shape &s, double x0, double x1, double half, double z0, double z1, const Paint &paint, double round = .2)
{
	Hull p; p.levels = {{z0, x0, x1, half, round}, {z1 - .08, x0 - .04, x1 + .04, half - .02, round}}; p.Top(.08, .14, 4); p.Skin(s, [&](double) { return paint; });
}

/* ---------------------------------------------------------------- Buses */

void StagBeetle(Shape &s)
{
	/* Of 1956, with two floors, half a cab beside the bonnet and an open platform at the back. 9.2 m. */
	Hull low; low.levels = {{.42, -2.05, -7.92, 1.17, .10}, {.52, -2.05, -7.92, 1.22, .12}, {1.15, -2.05, -7.92, 1.24, .12}, {2.44, -2.05, -7.92, 1.24, .12}};
	low.Skin(s, [](double) { return Livery; });
	Hull up; up.levels = {{2.40, -1.02, -9.08, 1.20, .22}, {2.50, -.94, -9.14, 1.24, .26}, {3.05, -.90, -9.16, 1.25, .28}, {3.92, -1.06, -9.08, 1.21, .30}};
	up.Top(.38, .46, 8, .9); up.Skin(s, [](double z) { return z > 4.0 ? Ivory : Livery; });
	up.Band(s, 2.44, 2.60, .016, Ivory); up.Band(s, 3.94, 4.0, .02, Ivory);
	/* The cab stands on the left, and the bonnet beside it. */
	Hull cab; cab.levels = {{.46, -.50, -2.1, .52, .12}, {.60, -.40, -2.1, .58, .16}, {1.35, -.38, -2.1, .59, .16}, {2.46, -.62, -2.1, .58, .14}};
	Hull hood; hood.levels = {{.56, -.18, -2.1, .46, .14}, {1.12, -.16, -2.1, .50, .18}}; hood.Top(.30, .34, 7, .3);
	{
		const Placed p(s, s.at.Moved({0, .64, 0})); cab.Skin(s, [](double) { return Livery; });
		cab.EndWindow(s, false, -.42, .42, 1.50, 2.20, .10, Chrome); Wiper(s, cab, -.10, 1.50, .25); cab.Window(s, 1, -1.58, -.72, 1.50, 2.20, .10, Chrome); cab.Side(s, 1, -1.62, -.70, .62, 1.42, .06, .010, Livery.Times(.93)); cab.Side(s, 1, -1.55, -1.40, 1.30, 1.34, .01, .03, Chrome);
		cab.EndWindow(s, true, -.40, .40, 1.55, 2.15, .06, Chrome);
		RoundLamp(s, {-.36, .30, .98}, .135, .14, Chrome, Light);
	}
	{
		const Placed p(s, s.at.Moved({0, -.60, 0})); hood.Skin(s, [](double) { return Livery; });
		hood.End(s, false, -.34, .34, .66, 1.30, .14, .02, Chrome); hood.End(s, false, -.29, .29, .71, 1.25, .11, .026, Night); for (int i = 0; i < 9; i++) hood.End(s, false, -.248 + i * .062 - .010, -.248 + i * .062 + .010, .73, 1.22, 0, .036, Chrome);
		for (int i = 0; i < 8; i++) hood.Side(s, -1, -1.72 + i * .11, -1.66 + i * .11, .80, 1.06, .02, .012, Black);
		/* Two jaws of a stag beetle on the radiator. */
		for (double k : {-1.0, 1.0}) { const V3 jaw[] = {{-.14, k * .03, 1.30}, {-.12, k * .12, 1.35}, {-.11, k * .14, 1.45}, {-.11, k * .06, 1.52}}; s.Tube(jaw, .022, .008, 8, Chrome); }
		RoundLamp(s, {-.34, -.36, .98}, .135, .22, Chrome, Light);
	}
	for (double k : {-1.0, 1.0}) Fender(s, {-1.35, k * 1.0, .50}, .59, .38, .1, Pi - .05, Livery.Times(.92));
	s.Box({-.20, -1.16, .46}, {-.08, 1.16, .60}, Chrome, .03); PlateNumber(s, {-.06, .60, .76}, false);
	Arches(s, low, {-6.45}, .50, Livery.Times(.92));
	for (double k : {1.0, -1.0}) {
		for (int i = 0; i < 5; i++) { const double x = -2.68 - i * 1.10; low.Window(s, k, x - .47, x + .47, 1.42, 2.18, .10, Chrome); low.Side(s, k, x - .45, x + .45, 1.94, 1.96, 0, .028, Chrome); }
		for (int i = 0; i < 7; i++) { const double x = -1.66 - i * 1.10; up.Window(s, k, x - .47, x + .47, 2.98, 3.70, .10, Chrome); up.Side(s, k, x - .45, x + .45, 3.46, 3.48, 0, .028, Chrome); }
		low.Side(s, k, -7.9, -2.08, 1.24, 1.30, 0, .012, Ivory);
		/* A long board with a picture between both floors. */
		const uint32_t c[] = {0xF6D36B, 0x9CCBC0}; up.Side(s, k, -6.6, -3.2, 2.64, 2.90, .01, .014, Made(Surface::Plain, c[k > 0], .6)); for (int n = 0; n < 9; n++) up.Side(s, k, -6.2 + n * .32, -6.0 + n * .32, 2.70, n % 3 ? 2.82 : 2.85, 0, .022, n < 3 ? Made(Surface::Plain, 0xB8372C, .6) : Black);
	}
	for (double e : {-.60, .60}) { up.EndWindow(s, false, e - .48, e + .48, 2.98, 3.72, .12, Chrome); }
	Board(s, up, false, .60, 2.64, 2.90, Ivory, Chrome);
	up.EndWindow(s, true, -.62, .62, 3.0, 3.66, .12, Chrome);
	/* Platform with a pole, the corner behind it, and stairs that one sees from outside. */
	s.Box({-9.12, -1.20, .40}, {-7.90, 1.20, .48}, Floor, .012); s.Box({-9.14, -1.21, .32}, {-7.90, -1.16, .47}, Black, .01);
	s.Box({-9.14, .0, .42}, {-9.08, 1.22, 2.46}, Livery, .02); s.Box({-9.12, 1.18, .42}, {-7.9, 1.235, 2.46}, Livery, .02);
	s.Box({-9.150, .22, 1.46}, {-9.09, .92, 2.16}, Chrome, .03); s.Box({-9.157, .26, 1.50}, {-9.09, .88, 2.12}, Glass, .03);
	s.Bar({-9.06, -1.14, .48}, {-9.06, -1.14, 2.44}, .022, .022, 10, Ivory); s.Bar({-7.98, -1.14, .48}, {-7.98, -1.14, 2.44}, .018, .018, 10, Ivory);
	for (int i = 0; i < 7; i++) s.Box({-8.05 - i * .13, .25, .70 + i * .25}, {-7.93 - i * .13 + .1, 1.16, .75 + i * .25}, Floor, .006);
	RoundLamp(s, {-9.15, .78, .86}, .06, .06, Chrome, Red, true); RoundLamp(s, {-9.15, 1.0, .86}, .05, .05, Chrome, Amber, true); PlateNumber(s, {-9.15, .42, .76}, true);
	s.Bar({-2.0, .3, .46}, {-7.7, .3, .46}, .05, .05, 8, Black);
	Mirror(s, {-.55, 1.22, 2.0}, 1, .16); Mirror(s, {-2.0, -1.20, 1.9}, -1, .16);
}

void Grasshopper(Shape &s)
{
	/* Coach of 1984: a high floor over its luggage, and one large pane in front. 12.2 m. */
	Hull b; b.levels = {{.34, -.28, -11.98, 1.18, .24}, {.48, -.10, -12.10, 1.25, .28}, {1.10, .0, -12.18, 1.27, .30}, {1.45, -.06, -12.18, 1.27, .30}, {3.10, -.92, -12.04, 1.23, .30}};
	b.Top(.32, .44, 8, .9); b.Skin(s, [](double z) { return z > 1.30 ? Ivory : Livery; });
	Arches(s, b, {-2.75, -8.85}, .50, Livery.Times(.85));
	const Painting side = PaintingOn(b, .25);
	/* It jumps: slanted stripes that get longer to the back. */
	for (int i = 0; i < 4; i++) { const double x = -6.5 - i * 1.0, w = .22 + i * .12; const V3 q[] = {{x, 1.28, 0}, {x - w, 1.28, 0}, {x - w - 1.02, 3.18, 0}, {x - 1.02, 3.18, 0}}; side.Patch(s, {x - w / 2 - .5, 2.23, 0}, q, Livery); }
	b.Band(s, 1.24, 1.30, .014, Black);
	for (double k : {1.0, -1.0}) {
		Band(s, b, k, -11.75, -1.05 - (k < 0 ? .75 : 0), 2.02, 2.98, 7, .12);
		for (int i = 0; i < 3; i++) { const double x = -4.45 - i * 1.32; b.Side(s, k, x - .62, x + .62, .58, 1.16, .05, .012, Livery.Times(.90)); b.Side(s, k, x - .10, x + .10, .66, .70, .015, .026, Chrome); }
		for (int i = 0; i < 8; i++) b.Side(s, k, -11.9, -10.2, .66 + i * .06, .69 + i * .06, 0, .012, Black);
		for (double x : {-3.9, -6.5, -9.7}) b.Side(s, k, x - .06, x + .06, .50, .545, .015, .026, Amber);
		const V3 arm[] = {{-.75, k * .98, 3.12}, {-.30, k * 1.16, 3.05}, {-.16, k * 1.24, 2.78}}; s.Tube(arm, .025, .02, 8, Black); s.Box({-.24, k * 1.24 - .12, 2.32}, {-.14, k * 1.24 + .12, 2.78}, Black, .04);
	}
	Doorway(s, b, -1, -1.35, .90, .50, 2.55);
	Pane(s, b, false, 1.24, 1.42, 3.06, .18); b.End(s, false, -.014, .014, 1.45, 3.0, 0, .026, Rubber); Wiper(s, b, -.95, 1.46, .30, .7); Wiper(s, b, .12, 1.46, .30, .7);
	Board(s, b, false, .55, 1.18, 1.34, Amber, Rubber);
	Lamps(s, b, false, .88, .24, .82, .10, Light); b.End(s, false, -.50, .50, .70, .94, .04, .014, Black); for (int i = 0; i < 3; i++) b.End(s, false, -.47, .47, .74 + i * .065, .765 + i * .065, 0, .024, Chrome);
	for (double k : {-1.0, 1.0}) b.End(s, false, k > 0 ? 1.20 : -1.34, k > 0 ? 1.34 : -1.20, .74, .90, .03, .022, Amber);
	Pane(s, b, true, .98, 2.05, 2.92, .14); Rear(s, b, 1.04, .90); b.End(s, true, -.78, .78, .62, 1.16, .06, .012, Livery.Times(.88)); for (int i = 0; i < 6; i++) b.End(s, true, -.66, .66, .70 + i * .07, .73 + i * .07, 0, .022, Black);
	/* A grasshopper of chrome on its back. */
	{ const double x = b.P(5, 1.62, 1).x - .02; s.Blob({x, 0, 1.64}, {.02, .17, .04}, 12, Chrome); const V3 leg[] = {{x, -.02, 1.64}, {x, .12, 1.80}, {x, .22, 1.55}}; s.Tube(leg, .014, .010, 6, Chrome); }
	Skirts(s, b); PlateNumber(s, {.03, 0, .46}, false); PlateNumber(s, {-12.16, 0, .46}, true);
	Pod(s, -3.0, -5.2, .80, 3.36, 3.60, Ivory); Pod(s, -7.6, -8.7, .45, 3.36, 3.50, Silver);
}

/** Electric bus, whole (0) or the two halves of a long one (1 and 2). */
void Worm(Shape &s, int part)
{
	const double x0 = part == 2 ? -11.35 : 0, x1 = part == 1 ? -10.25 : part == 2 ? -17.8 : -12.0, rf = part > 0 ? .04 : .22;
	const double f = part == 2 ? 0 : 1, r = part == 1 ? 0 : 1;
	Hull b; const double round = part == 0 ? .22 : std::max(rf, .05);
	b.levels = {{.22, x0 - .14 * f, x1 + .12 * r, 1.20, round}, {.36, x0 - .04 * f, x1 + .03 * r, 1.265, round}, {1.0, x0, x1, 1.275, round}, {2.74, x0 - .12 * f, x1 + .05 * r, 1.25, round}};
	b.Top(.20, .22, 6, part == 0 ? .8 : 0); b.Skin(s, [](double z) { return z > 2.66 ? Ivory : Livery; });
	const double a = x1 + (part == 1 ? .05 : .30), c = x0 - (part == 2 ? .05 : .30);
	for (double k : {1.0, -1.0}) {
		Band(s, b, k, a, c, 1.02, 2.60, part == 0 ? 8 : part == 1 ? 7 : 5);
		if (part != 2) b.Arch(s, k, -2.70, .48, .57, Black); if (part == 1) b.Arch(s, k, -8.60, .48, .57, Black); if (part == 0) b.Arch(s, k, -8.95, .48, .57, Black); if (part == 2) b.Arch(s, k, -15.10, .48, .57, Black);
		b.Side(s, k, a, c, .34, .40, 0, .012, Ivory);
		if (part != 2) { const double y = k * 1.25; s.Bar({-.20, y - k * .05, 2.66}, {-.02, y + k * .12, 2.60}, .022, .018, 8, Black); s.Box({-.07, y + k * .12 - .05, 2.42}, {.0, y + k * .12 + .05, 2.62}, Black, .02); }
	}
	const Painting side = PaintingOn(b, .22);
	if (part == 0) { Random r2(15500); for (int i = 0; i < 16; i++) { const double x = -3.9 - i * .28, q = .020 + .030 * r2.Unit(); side.Spot(s, {x, .66 + r2.Around(.18), 0}, q, q, Glow, 0, 10); } }
	else { std::vector<V3> thread; for (double x = c; x > a; x -= .16) thread.push_back({x, .70 + .15 * std::sin(x * 1.45), .022}); side.Line(s, thread, Ivory); }
	if (part != 2) {
		Pane(s, b, false, 1.18, .98, 2.70, .12, 2.34); Board(s, b, false, .92, 2.38, 2.62, Amber, Rubber); Wiper(s, b, -.80, 1.02, .40, .6); Wiper(s, b, .12, 1.02, .40, .6);
		/* A strip of light around the pane, like an eye that is open. */
		b.End(s, false, -1.30, 1.30, .86, .91, .02, .022, Glow); for (double k : {-1.0, 1.0}) b.End(s, false, k > 0 ? 1.245 : -1.295, k > 0 ? 1.295 : -1.245, .86, 2.30, .02, .022, Glow);
		Lamps(s, b, false, .92, .16, .66, .05, Light); b.End(s, false, -.10, .10, .60, .72, .06, .020, Chrome);
		Doorway(s, b, -1, -1.32, 1.20, .33, 2.44); Doorway(s, b, -1, part == 0 ? -5.85 : -5.60, 1.30, .33, 2.44); PlateNumber(s, {.01, 0, .44}, false);
	}
	if (part != 1) {
		Pane(s, b, true, 1.05, 1.25, 2.56, .12); Rear(s, b, 1.08, .74, .16); b.End(s, true, -.80, .80, .52, 1.10, .06, .014, Ivory); b.End(s, true, -.30, .30, .74, .90, .04, .022, Livery); PlateNumber(s, {x1 - .03, 0, .44}, true);
		if (part == 2) Doorway(s, b, -1, -13.0, 1.30, .33, 2.44);
	}
	/* Batteries over the whole roof, under one smooth cover. */
	Pod(s, x0 - (part == 2 ? .15 : .70), x1 + (part == 1 ? .15 : .45), 1.06, 2.90, 3.24, Ivory, part == 0 ? .3 : .15);
	for (double x = x0 - 1.9; x > x1 + 1.2; x -= 1.55) s.Box({x - .03, -.90, 3.225}, {x + .03, .90, 3.248}, Livery, .006);
}

void Ant(Shape &s)
{
	/* Small, without a driver, and the same at both ends. 5.6 m. */
	Hull b; b.step = .08; b.levels = {{.20, -.22, -5.38, .94, .46}, {.34, -.06, -5.54, 1.03, .56}, {.95, .0, -5.60, 1.06, .60}, {2.30, -.14, -5.46, 1.02, .58}};
	b.Top(.38, .44, 9, 1); b.Skin(s, [](double z) { return z > 2.36 || z < .5 ? Ivory : Livery; });
	for (bool back : {false, true}) {
		b.End(s, back, -2.02, 2.02, 1.0, 2.32, .16, .010, Rubber); b.End(s, back, -.96, .96, 1.06, 2.24, .12, .018, Glass); for (double k : {-1.0, 1.0}) b.End(s, back, k > 0 ? 1.02 : -1.94, k > 0 ? 1.94 : -1.02, 1.06, 2.24, .12, .018, Glass);
		b.End(s, back, -.62, .62, .72, .76, .02, .018, back ? Red : Glow); for (double k : {-1.0, 1.0}) { const V3 eye = b.P(b.OnEnd(k * .76, .74, back), .74, k); RoundLamp(s, eye + V3{back ? -.01 : .01, 0, 0}, .095, .05, Black, back ? Red : Light, back); }
		/* Feelers of an ant, that look around. */
		const double e = back ? -1 : 1, x = back ? -5.6 : 0; for (double k : {-1.0, 1.0}) { const V3 f[] = {{x - e * .62, k * .22, 2.66}, {x - e * .40, k * .34, 2.86}, {x - e * .24, k * .40, 2.78}}; s.Tube(f, .020, .014, 8, Black); s.Blob(f[2], {.05, .05, .05}, 10, Black); }
	}
	Arches(s, b, {-1.05, -4.55}, .36, Black);
	for (double k : {-1.0, 1.0}) { b.Side(s, k, -3.75, -1.85, 1.0, 2.32, .05, .010, Rubber); if (k > 0) for (double x : {-2.33, -3.27}) b.Side(s, k, x - .44, x + .44, 1.06, 2.24, .08, .018, Glass); }
	Doorway(s, b, -1, -2.80, 1.50, .32, 2.30);
	Pod(s, -1.5, -4.1, .62, 2.64, 2.80, Silver, .25); s.Lathe({-2.8, 0, 2.80}, {{.13, 0}, {.13, .09}, {.10, .11}, {0, .12}}, 20, Black);
}

void Butterfly(Shape &s)
{
	/* A rounded glass body without a cab. Its wheels are behind its skirts. 12.5 m. */
	Hull b; b.levels = {{.15, -.85, -11.75, 1.12, .55}, {.35, -.45, -12.15, 1.24, .72}, {.80, -.10, -12.42, 1.30, .86}, {1.25, .0, -12.50, 1.31, .92}, {2.0, -.22, -12.28, 1.25, .92}};
	b.Top(.95, 1.10, 14, 1.8); b.Skin(s, [](double z) { return z > 2.62 ? Ivory : z > .86 ? Glass : Livery; });
	b.Band(s, .82, .90, .012, Chrome);
	for (double k : {1.0, -1.0}) for (int i = 0; i < 9; i++) { const double x = -1.85 - i * 1.10; if (k > 0) b.Side(s, k, x - .025, x + .025, .9, 2.66, 0, .012, Silver); }
	/* Wings of a butterfly over each half of the roof, and eyes on them. */
	Painting side = PaintingOn(b, .18); side.lift = .028;
	for (double m : {-3.5, -9.0}) for (double e : {1.0, -1.0}) {
		const V3 wing[] = {{m, 2.44, 0}, {m + e * .55, 2.16, 0}, {m + e * 1.35, 2.20, 0}, {m + e * 1.80, 2.48, 0}, {m + e * 1.66, 2.74, 0}, {m + e * .90, 2.84, 0}, {m, 2.82, 0}}; side.Patch(s, {m + e * .85, 2.52, 0}, wing, Livery);
		Painting over = PaintingOn(b, .18); over.lift = .036; over.Spot(s, {m + e * 1.22, 2.49, 0}, .22, .13, Ivory); over.lift = .044; over.Spot(s, {m + e * 1.22, 2.49, 0}, .11, .065, Black);
	}
	for (bool back : {false, true}) { b.End(s, back, -1.25, 1.25, .60, .64, .02, .016, back ? Red : Glow); b.End(s, back, -.55, .55, 2.30, 2.48, .05, .016, Black); for (int i = 0; i < 4; i++) b.End(s, back, -.42 + i * .22, -.28 + i * .22, 2.35, i % 2 ? 2.43 : 2.41, 0, .024, Amber); }
	for (double x : {-3.55, -6.25, -8.95}) Doorway(s, b, -1, x, 1.70, .30, 2.36);
	for (double x : {-2.0, -10.5}) Pod(s, x + .7, x - .7, .40, 2.94, 3.04, Silver, .3);
}

/* ---------------------------------------------------------------- Mail vans */

void Chiffchaff(Shape &s)
{
	/* Of 1995: high, with a short sloping bonnet and a door that slides. 7 m. */
	Hull b; b.levels = {{.34, -.18, -6.92, .93, .20}, {.48, -.04, -6.98, .99, .24}, {.92, -.02, -7.0, 1.01, .26}, {1.10, -.12, -7.0, 1.01, .26}, {1.34, -.92, -7.0, 1.0, .22}, {2.24, -1.66, -6.97, .96, .20}, {2.60, -2.15, -6.95, .94, .20}};
	b.Top(.14, .22, 5, .9); b.Skin(s, [](double) { return Livery; });
	Arches(s, b, {-1.20, -5.35}, .40, Black);
	for (double k : {1.0, -1.0}) {
		b.Side(s, k, -6.95, -2.95, 1.30, 1.72, .02, .008, Ivory); b.Side(s, k, -6.95, -2.95, 1.78, 1.84, 0, .008, Ivory);
		b.Side(s, k, -2.72, -1.72, .55, 2.20, .08, .006, Livery.Times(.95)); b.Side(s, k, -2.66, -1.66, 1.42, 2.14, .10, .012, Rubber); b.Side(s, k, -2.62, -1.76, 1.46, 2.10, .08, .020, Glass); b.Side(s, k, -2.64, -2.46, 1.22, 1.27, .02, .028, Black);
		if (k < 0) { b.Side(s, k, -4.25, -2.90, .56, 2.50, .06, .012, Livery.Times(.93)); b.Side(s, k, -6.2, -3.0, 1.10, 1.15, .01, .024, Black); b.Side(s, k, -3.14, -3.06, 1.22, 1.44, .02, .035, Black); }
		Letter(s, b, k, -5.05, 2.18, 1.0); b.Side(s, k, -4.85, -1.70, .44, .58, .03, .026, Black); b.Side(s, k, -6.9, -5.85, .44, .58, .03, .026, Black);
		Mirror(s, {-1.48, k * 1.02, 1.72}, k, .24);
		b.End(s, false, k > 0 ? .56 : -1.02, k > 0 ? 1.02 : -.56, .80, 1.02, .08, .014, Black); b.End(s, false, k > 0 ? .60 : -.98, k > 0 ? .98 : -.60, .83, .99, .06, .022, Light); b.End(s, false, k > 0 ? 1.0 : -1.12, k > 0 ? 1.12 : -1.0, .84, .98, .03, .026, Amber);
	}
	b.End(s, false, -.92, .92, 1.40, 2.22, .12, .012, Rubber); b.End(s, false, -.88, .88, 1.44, 2.18, .10, .020, Glass); Wiper(s, b, -.70, 1.44, .35); Wiper(s, b, .05, 1.44, .35);
	b.End(s, false, -.48, .48, .74, 1.02, .06, .014, Black); for (int i = 0; i < 3; i++) b.End(s, false, -.44, .44, .78 + i * .08, .81 + i * .08, 0, .024, Silver);
	BackDoors(s, b, .88, .58, 2.52, Livery.Times(.95), true); Rear(s, b, .93, .98, .12); Skirts(s, b); PlateNumber(s, {-.01, 0, .46}, false); PlateNumber(s, {-7.03, 0, .46}, true);
}

void Redstart(Shape &s)
{
	/* Of 2015, electric: a plain box behind a small cab. 6 m. */
	Hull c; c.levels = {{.34, -.10, -1.86, .90, .24}, {.48, -.02, -1.86, .96, .28}, {1.05, .0, -1.86, .97, .30}, {2.05, -.62, -1.86, .92, .24}}; c.Top(.16, .30, 6, .9); c.Skin(s, [](double) { return Livery; });
	Hull b; b.levels = {{.44, -1.84, -5.96, 1.06, .10}, {.54, -1.82, -5.98, 1.09, .12}, {2.66, -1.82, -5.98, 1.09, .12}}; b.Top(.12, .12, 5, .8); b.Skin(s, [](double z) { return z < .9 ? Livery : Ivory; });
	Arches(s, c, {-1.05}, .36, Black); Arches(s, b, {-4.72}, .36, Black);
	for (double k : {1.0, -1.0}) {
		c.Side(s, k, -1.74, -.66, 1.16, 1.98, .12, .012, Rubber); c.Side(s, k, -1.69, -.72, 1.21, 1.93, .10, .020, Glass); c.Side(s, k, -1.72, -1.52, .98, 1.03, .02, .028, Black); Mirror(s, {-.46, k * .96, 1.52}, k, .20);
		/* A tail of warm red, as of the bird, and a letter. */
		const Painting side = PaintingOn(b, .3); const V3 tail[] = {{-3.8, .9, 0}, {-5.80, .9, 0}, {-5.80, 2.62, 0}, {-5.2, 2.62, 0}}; if (k > 0) side.Patch(s, {-5.2, 1.5, 0}, tail, Livery);
		Letter(s, b, k, -2.95, 1.90, 1.35); for (double x : {-1.95, -5.86}) b.Side(s, k, x - .03, x + .03, .56, 2.64, 0, .014, Silver);
		c.End(s, false, k > 0 ? .50 : -.96, k > 0 ? .96 : -.50, .78, .90, .06, .014, Black); c.End(s, false, k > 0 ? .53 : -.93, k > 0 ? .93 : -.53, .81, .87, .03, .022, Light);
	}
	Pane(s, c, false, .88, 1.16, 2.06, .14); Wiper(s, c, -.50, 1.18, .40, .5); c.End(s, false, -.40, .40, .50, .62, .05, .014, Black);
	BackDoors(s, b, .96, .62, 2.56, Ivory.Times(.97), false); Rear(s, b, 1.02, .64, .07); b.End(s, true, -.95, .95, .46, .58, .03, .05, Black); PlateNumber(s, {.02, 0, .44}, false); PlateNumber(s, {-6.04, 0, .52}, true);
	for (int i = 0; i < 4; i++) s.Box({-3.08 - i * .9, -.80, 2.775}, {-2.3 - i * .9, .80, 2.80}, Made(Surface::Glass, 0x27405E, .15), .006);
}

void Robin(Shape &s)
{
	/* A box that drives alone, with a row of small doors for parcels. 6.6 m. */
	Hull b; b.levels = {{.28, -.24, -6.38, 1.0, .34}, {.42, -.06, -6.54, 1.08, .42}, {1.0, .0, -6.60, 1.10, .44}, {2.30, -.10, -6.50, 1.08, .42}}; b.Top(.30, .36, 8, .9);
	b.Skin(s, [](double z) { return z > 2.40 ? Ivory : Livery; });
	Arches(s, b, {-1.15, -5.45}, .40, Black);
	for (double k : {1.0, -1.0}) {
		for (int i = 0; i < 6; i++) for (int j = 0; j < 3; j++) { const double x = -1.20 - i * .84, z = 1.02 + j * .44; b.Side(s, k, x - .395, x + .395, z, z + .41, .05, .010, (i * 2 + j * 3 + (k > 0)) % 7 == 0 ? Livery.Times(.90) : Ivory); b.Side(s, k, x + .20, x + .30, z + .17, z + .22, .015, .022, Black); b.Side(s, k, x - .30, x - .22, z + .30, z + .33, 0, .020, Made(Surface::Lamp, 0x7BE0A0, .3)); }
		b.Side(s, k, -4.9, -1.7, .46, .52, 0, .014, Glow);
	}
	for (bool back : {false, true}) {
		b.End(s, back, -1.08, 1.08, 1.30, 2.16, .18, .012, Rubber); b.End(s, back, -1.16, 1.16, .78, .83, .02, .018, back ? Red : Glow);
		for (double k : {-1.0, 1.0}) { const V3 eye = b.P(b.OnEnd(k * .44, 1.74, back), 1.74, k); if (!back) RoundLamp(s, eye + V3{.012, 0, 0}, .15, .03, Black, Glow); else b.End(s, true, k > 0 ? .10 : -.95, k > 0 ? .95 : -.10, 1.38, 2.08, .10, .020, Ivory); }
	}
	/* Its breast. */
	b.End(s, false, -.62, .62, .36, .74, .16, .014, Ivory); PlateNumber(s, {-6.60, 0, .50}, true);
	Pod(s, -.9, -2.0, .50, 2.56, 2.70, Black, .2); Pod(s, -2.6, -5.9, .80, 2.56, 2.66, Made(Surface::Glass, 0x27405E, .15), .1);
}

/* ---------------------------------------------------------------- Trucks: everything but the body */

/** Cab over the front wheels. `steep`: how far the pane goes back. */
Hull Front(double back, double half, double low, double belt, double top, double round, double steep)
{
	Hull b; b.levels = {{low, -.14, back, half * .95, round * .8}, {low + .14, -.03, back, half, round}, {belt, .0, back, half, round}, {top, -steep, back + .03, half * .96, round}}; return b;
}
void CabDoor(Shape &s, const Hull &b, double k, double x0, double x1, double z0, double belt, double top)
{
	b.Side(s, k, x0, x1, z0, top + .08, .08, .006, Livery.Times(.95)); b.Side(s, k, x0 + .08, x1 - .06, belt, top, .10, .012, Rubber); b.Side(s, k, x0 + .12, x1 - .10, belt + .04, top - .04, .08, .020, Glass); b.Side(s, k, x0 + .06, x0 + .26, belt - .16, belt - .11, .02, .03, Black);
}
void BackLamps(Shape &s, double x, double z) { for (double k : {-1.0, 1.0}) { s.Box({x - .03, k * .70 - .22, z - .07}, {x + .05, k * .70 + .22, z + .07}, Black, .015); for (int i = 0; i < 3; i++) s.Box({x - .045, k * (.56 + i * .14) - .055, z - .045}, {x, k * (.56 + i * .14) + .055, z + .045}, i == 1 ? Amber : Red, .01); } PlateNumber(s, {x - .05, 0, z}, true); }

void Pony(Shape &s)
{
	/* Light truck of 1965. The body goes from 1.9 m to 6.1 m, .92 m high. */
	Chassis(s, -.3, -6.12, .68, .42, {-1.10, -4.55}, .42);
	Hull b = Front(-1.72, 1.02, .48, 1.30, 2.06, .30, .20); b.Top(.24, .42, 8, .9); b.Skin(s, [](double z) { return z > 2.10 ? Ivory : Livery; });
	Arches(s, b, {-1.10}, .42, Livery.Times(.9));
	for (double k : {1.0, -1.0}) { CabDoor(s, b, k, -1.58, -.42, .88, 1.36, 2.0); Mirror(s, {-.28, k * 1.04, 1.78}, k, .16); const V3 at = b.P(b.OnEnd(k * .70, .92, false), .92, k); RoundLamp(s, at + V3{.02, 0, 0}, .13, .10, Chrome, Light); b.End(s, false, k > 0 ? .92 : -1.08, k > 0 ? 1.08 : -.92, .68, .76, .03, .02, Amber); }
	b.End(s, false, -.50, .50, .76, 1.08, .14, .016, Ivory); b.End(s, false, -.44, .44, .81, 1.03, .10, .022, Black); for (int i = 0; i < 3; i++) b.End(s, false, -.42, .42, .85 + i * .06, .87 + i * .06, 0, .032, Chrome);
	b.End(s, false, -.92, .92, 1.38, 2.02, .16, .012, Rubber); b.End(s, false, -.88, .88, 1.42, 1.98, .13, .020, Glass); Wiper(s, b, -.60, 1.42, .25, .35); Wiper(s, b, .10, 1.42, .25, .35);
	s.Box({-.14, -1.02, .44}, {.03, 1.02, .58}, Chrome, .03); PlateNumber(s, {.05, 0, .51}, false); BackLamps(s, -6.14, .66);
	s.Box({-3.3, .55, .42}, {-2.5, .96, .74}, Livery.Times(.8), .03); s.Bar({-2.4, -.76, .58}, {-3.3, -.76, .58}, .17, .17, 18, Silver);
}

void Yak(Shape &s)
{
	/* Of 1986, with two axles in front and two behind. The body goes from 2.5 m to 9.1 m, 1.12 m high. */
	Chassis(s, -.3, -9.12, .84, .46, {-1.35, -3.10, -6.65, -7.95}, .50);
	Hull b = Front(-2.18, 1.22, .50, 1.56, 2.62, .16, .16); b.Top(.18, .26, 6, .9); b.Skin(s, [](double) { return Livery; });
	Arches(s, b, {-1.35}, .50, Black); b.Band(s, 1.34, 1.46, .012, Ivory);
	for (double k : {1.0, -1.0}) {
		CabDoor(s, b, k, -1.95, -.62, 1.14, 1.64, 2.52); Mirror(s, {-.12, k * 1.20, 2.40}, k, .30);
		for (double z : {.62, .90}) b.Side(s, k, -.72, -.14, z, z + .05, .02, .05, Silver);
		Fender(s, {-3.10, k * 1.0, .50}, .57, .46, .1, Pi - .1, Black); for (double x : {-6.65, -7.95}) Fender(s, {x, k * 1.0, .50}, .57, .46, .5, Pi - .5, Black);
		/* The thick hair of a yak hangs from its face: a wide brush under the lamps. */
		for (int i = 0; i < 9; i++) b.End(s, false, k * (.12 + i * .11) - .04, k * (.12 + i * .11) + .04, .56, .70 - .02 * (i % 3), .01, .03, Black);
	}
	b.End(s, false, -.78, .78, 1.02, 1.30, .04, .014, Black); for (int i = 0; i < 4; i++) b.End(s, false, -.74, .74, 1.05 + i * .062, 1.08 + i * .062, 0, .024, Silver);
	Lamps(s, b, false, .88, .20, .86, .09, Light); Pane(s, b, false, 1.08, 1.60, 2.54, .10); b.End(s, false, -.014, .014, 1.64, 2.50, 0, .03, Rubber); for (double u : {-.86, -.10, .58}) Wiper(s, b, u, 1.64, .22);
	s.Beam({-.18, 0, 2.66}, {.10, 0, 2.54}, {0, 1, 0}, 2.1, .03, Ivory, .01); for (int i = 0; i < 2; i++) s.Lathe({-1.0, i ? .7 : -.7, 2.80}, {{.10, 0}, {.10, .10}, {.07, .15}, {0, .16}}, 16, Amber);
	b.End(s, false, -1.14, 1.14, .50, .60, .03, .06, Silver); PlateNumber(s, {.05, 0, .66}, false); BackLamps(s, -9.14, .84);
	s.Bar({-4.0, -.86, .74}, {-5.6, -.86, .74}, .26, .26, 22, Silver); for (double x : {-4.3, -5.3}) s.Bar({x - .03, -.86, .74}, {x + .03, -.86, .74}, .27, .27, 22, Black); s.Box({-5.7, .60, .48}, {-4.0, 1.10, .96}, Livery.Times(.8), .03);
	s.Bar({-2.34, .90, .8}, {-2.34, .90, 2.95}, .07, .07, 14, Chrome);
}

void Coupling(Shape &s, double x, double back)
{
	s.Lathe({x, 0, .98}, {{.50, 0}, {.50, .09}, {.10, .11}, {0, .11}}, 28, Silver); for (double y : {-.4, .4}) s.Box({x - .30, y - .06, .88}, {x + .30, y + .06, 1.02}, Black, .01);
	BackLamps(s, back, .80);
}

void MuskOx(Shape &s)
{
	/* Tractor of 1997 with a high cab for sleeping. It turns at 4.4 m. */
	Chassis(s, -.35, -5.60, .80, .46, {-1.40, -4.90}, .50);
	Hull b = Front(-2.32, 1.23, .42, 1.70, 2.95, .24, .30); b.levels.push_back({3.30, -.72, -2.28, 1.16, .26}); b.Top(.34, .40, 8, 1.2); b.Skin(s, [](double z) { return z > 2.98 ? Ivory : Livery; });
	Arches(s, b, {-1.40}, .50, Black); b.Band(s, 2.96, 3.02, .014, Livery);
	for (double k : {1.0, -1.0}) {
		CabDoor(s, b, k, -1.52, -.34, 1.18, 1.80, 2.72); b.Side(s, k, -2.22, -1.66, .52, 2.90, .06, .008, Livery.Times(.90)); for (double z : {.52, .84}) b.Side(s, k, -.80, -.16, z, z + .06, .02, .05, Silver); Mirror(s, {-.16, k * 1.20, 2.62}, k, .36);
		/* Plates beside the gap, for the wind. */
		s.Box({-2.82, k * 1.20 - .02, .62}, {-2.30, k * 1.20 + .02, 3.45}, Livery, .01);
		/* Horns that bend down and up again, in chrome around the grille. */
		const V3 horn[] = {{.02, k * .10, 1.48}, {.03, k * .38, 1.44}, {.03, k * .62, 1.22}, {.04, k * .74, 1.10}, {.05, k * .86, 1.20}}; s.Tube(horn, .060, .014, 12, Chrome);
		Fender(s, {-4.90, k * 1.0, .50}, .57, .50, .3, Pi - .3, Black); s.Bar({-2.95, k * .88, .72}, {-4.05, k * .88, .72}, .27, .27, 22, Silver);
	}
	Pane(s, b, false, 1.10, 1.74, 2.82, .14); for (double u : {-.86, -.10, .58}) Wiper(s, b, u, 1.78, .22);
	b.End(s, false, -.60, .60, .78, 1.40, .08, .012, Black); for (int i = 0; i < 6; i++) b.End(s, false, -.56, .56, .82 + i * .095, .86 + i * .095, .01, .022, Chrome);
	Lamps(s, b, false, .90, .20, .74, .11, Light); b.End(s, false, -1.10, 1.10, .44, .54, .03, .05, Black); PlateNumber(s, {.04, 0, .62}, false);
	s.Beam({-.34, 0, 3.02}, {.02, 0, 2.88}, {0, 1, 0}, 2.1, .03, Black, .01); for (int i = 0; i < 4; i++) { const V3 at{-.62, -.72 + i * .48, 3.42}; RoundLamp(s, at, .09, .10, Chrome, Light); }
	Coupling(s, -4.4, -5.62);
}

void Ibex(Shape &s)
{
	/* Electric tractor of 2024: round, without a grille, and its battery behind the cab. */
	Chassis(s, -.35, -5.60, .80, .46, {-1.40, -4.90}, .50);
	Hull b; b.levels = {{.30, -.20, -2.30, 1.14, .36}, {.50, -.04, -2.30, 1.22, .44}, {1.20, .02, -2.30, 1.24, .50}, {2.0, -.10, -2.30, 1.24, .50}, {3.05, -.55, -2.28, 1.20, .46}}; b.Top(.66, .62, 11, .9); b.Skin(s, [](double z) { return z > 1.25 ? Ivory : Livery; });
	Arches(s, b, {-1.40}, .50, Black);
	for (double k : {1.0, -1.0}) {
		b.Side(s, k, -1.62, -.52, .78, 2.82, .12, .006, Ivory.Times(.96)); b.Side(s, k, -1.56, -.40, 1.70, 2.72, .16, .012, Rubber); b.Side(s, k, -1.52, -.58, 1.74, 2.68, .14, .020, Glass); b.Side(s, k, -1.58, -1.38, 1.48, 1.52, .015, .02, Black);
		/* Small arms with a camera in the place of mirrors, and two long horns of an ibex on the side. */
		const V3 arm[] = {{-1.0, k * 1.16, 2.90}, {-.70, k * 1.34, 2.90}, {-.46, k * 1.38, 2.84}}; s.Tube(arm, .03, .035, 8, Black);
		const Painting side = PaintingOn(b, .15); if (k > 0) for (double e : {0.0, .26}) { std::vector<V3> horn; for (int i = 0; i <= 12; i++) { const double t = i / 12.0; horn.push_back({-1.70 - .46 * std::sin(t * 1.9) - e * .2, 1.60 + 1.35 * t - e, .055 * (1 - t) + .010}); } side.Line(s, horn, Livery); }
		s.Box({-2.96, k * 1.19 - .03, .42}, {-2.36, k * 1.19 + .03, 3.20}, Livery, .02);
		s.Box({-4.10, k * 1.05 - .16, .34}, {-2.98, k * 1.05 + .16, 1.02}, Livery, .06); s.Box({-4.0, k * 1.21 - .014, .52}, {-3.08, k * 1.21 + .014, .84}, Made(Surface::Lamp, 0x7BE0A0, .3).Times(.8), .01); s.Box({-3.97, k * 1.21 - .018, .55}, {-3.11, k * 1.21 + .018, .81}, Livery, .01);
		Fender(s, {-4.90, k * 1.0, .50}, .57, .50, .05, Pi - .05, Livery.Times(.9));
	}
	s.Box({-2.94, -1.12, .9}, {-2.36, 1.12, 3.15}, Grey, .04); for (int i = 0; i < 6; i++) s.Box({-2.96, -.9, 1.2 + i * .3}, {-2.92, .9, 1.32 + i * .3}, Black, .01);
	Pane(s, b, false, 1.30, 1.62, 2.98, .24); Wiper(s, b, -.80, 1.66, .35, .6); Wiper(s, b, .10, 1.66, .35, .6);
	b.End(s, false, -1.28, 1.28, 1.10, 1.14, .02, .018, Glow); Lamps(s, b, false, .96, .18, .84, .07, Light); b.End(s, false, -.70, .70, .44, .66, .08, .014, Black); PlateNumber(s, {.05, 0, .55}, false);
	Coupling(s, -4.4, -5.62);
}

void Reindeer(Shape &s)
{
	/* No cab at all: a flat front with lamps and eyes at its corners. It turns at 4 m. */
	Chassis(s, -.35, -5.20, .76, .46, {-1.20, -4.50}, .50);
	Hull b; b.levels = {{.28, -.28, -2.95, 1.12, .34}, {.48, -.08, -2.95, 1.22, .42}, {.95, .0, -2.95, 1.24, .46}, {1.45, -.40, -2.95, 1.22, .44}}; b.Top(.34, .44, 8, 2.6); b.Skin(s, [](double z) { return z > 1.16 ? Ivory : Livery; });
	Arches(s, b, {-1.20}, .50, Black); b.Band(s, 1.12, 1.17, .012, Black);
	b.End(s, false, -1.24, 1.24, .80, 1.06, .10, .014, Black); b.End(s, false, -1.14, 1.14, .90, .945, .02, .024, Glow); for (double k : {-1.0, 1.0}) { const V3 at = b.P(b.OnEnd(k * .92, .66, false), .66, k); RoundLamp(s, at + V3{.015, 0, 0}, .10, .06, Black, Light); b.End(s, false, k > 0 ? 1.10 : -1.24, k > 0 ? 1.24 : -1.10, .60, .72, .04, .02, Amber); }
	for (double k : {1.0, -1.0}) {
		/* Antlers that carry what it sees with. */
		const V3 stem[] = {{-2.35, k * .74, 1.70}, {-2.20, k * .92, 2.15}, {-2.30, k * 1.08, 2.62}, {-2.10, k * 1.16, 2.96}}; s.Tube(stem, .050, .026, 10, Livery);
		for (const auto &q : {std::pair<V3, V3>{{-2.21, k * .90, 2.10}, {-1.74, k * .98, 2.34}}, {{-2.29, k * 1.06, 2.58}, {-1.84, k * 1.06, 2.82}}}) { s.Bar(q.first, q.second, .030, .020, 8, Livery); s.Blob(q.second, {.06, .05, .05}, 10, Black); } s.Lathe({-2.10, k * 1.16, 2.95}, {{.06, 0}, {.06, .07}, {0, .09}}, 14, Black);
		b.Side(s, k, -2.85, -1.95, .55, 1.0, .06, .012, Grey); for (int i = 0; i < 4; i++) b.Side(s, k, -2.78, -2.02, .61 + i * .09, .65 + i * .09, 0, .02, Black);
		s.Box({-3.85, k * 1.05 - .16, .34}, {-2.98, k * 1.05 + .16, .96}, Livery, .06); Fender(s, {-4.50, k * 1.0, .50}, .57, .50, .05, Pi - .05, Livery.Times(.9));
	}
	PlateNumber(s, {.02, 0, .46}, false); Coupling(s, -4.0, -5.22);
}

void SmoothTrailer(Shape &s)
{
	/* Trailer for the last three tractors. x = 0 is where it turns, and the deck is 1.25 m high, from .9 m before that to 12 m behind. */
	for (double y : {-.5, .5}) { s.Box({-11.95, y - .06, .86}, {-1.5, y + .06, 1.10}, Black, .012); s.Box({-1.55, y - .06, 1.03}, {.88, y + .06, 1.12}, Black, .01); }
	for (double x = -2.0; x > -11.8; x -= 1.4) s.Box({x - .05, -1.1, .98}, {x + .05, 1.1, 1.12}, Black, .01);
	for (double x : {-8.20, -9.50, -10.80}) { s.Bar({x, -.95, .50}, {x, .95, .50}, .07, .07, 12, Black); for (double k : {-1.0, 1.0}) s.Box({x - .40, k * .52 - .05, .58}, {x + .40, k * .52 + .05, .92}, Black, .03); }
	for (double k : {-1.0, 1.0}) {
		/* A closed skirt against the wind, from the legs to the wheels. */
		s.Box({-7.55, k * 1.20 - .02, .36}, {-2.55, k * 1.20 + .02, 1.12}, Livery, .015); s.Box({-7.45, k * 1.20 - .024, .52}, {-2.65, k * 1.20 + .024, .60}, Ivory, .006); for (double x : {-3.9, -5.2, -6.4}) s.Box({x - .012, k * 1.20 - .023, .40}, {x + .012, k * 1.20 + .023, 1.10}, Black, .003);
		s.Box({-2.45, k * .78 - .06, .42}, {-2.30, k * .78 + .06, 1.10}, Silver, .012); s.Box({-2.55, k * .78 - .12, .38}, {-2.20, k * .78 + .12, .42}, Black, .01);
		for (double x : {-8.20, -9.50, -10.80}) Fender(s, {x, k * 1.02, .50}, .57, .42, .55, Pi - .55, Black);
		for (double x : {-3.2, -5.6, -7.9, -11.5}) s.Box({x - .05, k * 1.21 - .015, 1.14}, {x + .05, k * 1.21 + .025, 1.18}, Amber, .006);
	}
	s.Box({-12.0, -1.18, .58}, {-11.92, 1.18, .74}, Silver, .02); BackLamps(s, -11.98, .96);
	s.Bar({0, 0, 1.0}, {0, 0, 1.10}, .06, .06, 12, Silver);
}

/* ---------------------------------------------------------------- Trams: one half, and the other one is the same turned around */

void Larch(Shape &s)
{
	/* For goods, of 2001: plain sides with shutters. 13 m. */
	Hull b; b.levels = {{.22, -.42, -12.62, 1.10, .28}, {.36, -.22, -12.62, 1.19, .34}, {.95, -.06, -12.62, 1.21, .36}, {1.25, -.10, -12.62, 1.21, .36}, {2.85, -.70, -12.62, 1.18, .34}}; b.Top(.22, .30, 6, .9);
	b.Skin(s, [](double z) { return z > 2.9 ? Grey : Livery; });
	for (double k : {1.0, -1.0}) {
		b.Side(s, k, -4.35, -1.65, .21, .58, .12, .005, Night);
		b.Side(s, k, -2.02, -.95, 1.26, 2.46, .14, .012, Rubber); b.Side(s, k, -1.97, -1.0, 1.31, 2.41, .12, .020, Glass); b.Side(s, k, -2.72, -2.10, .44, 2.60, .06, .010, Livery.Times(.92)); b.Side(s, k, -2.62, -2.54, 1.28, 1.48, .02, .03, Chrome);
		/* Shutters that roll up. */
		for (int i = 0; i < 4; i++) { const double x = -4.05 - i * 2.28; b.Side(s, k, x - 1.05, x + 1.05, .70, 2.72, .05, .012, Ivory); for (int j = 0; j < 12; j++) b.Side(s, k, x - .99, x + .99, .76 + j * .16, .785 + j * .16, 0, .020, Ivory.Times(.82)); b.Side(s, k, x - .14, x + .14, .80, .85, .01, .034, Black); }
	}
	Lamps(s, b, false, .84, .16, .84, .06, Light);
	for (double u : {-1.06, 1.06}) b.End(s, false, u - .05, u + .05, .98, 1.10, .03, .02, Red);
	Pane(s, b, false, 1.14, 1.24, 2.84, .24, 2.50); Board(s, b, false, .50, 2.54, 2.74, Amber, Rubber); Wiper(s, b, -.10, 1.28, .42, .7);
	b.End(s, false, -.90, .90, .34, .60, .08, .02, Black);
	/* A larch: needles in small stars along the edge below the roof. */
	const Painting side = PaintingOn(b, .2); for (int i = 0; i < 9; i++) for (int j = 0; j < 3; j++) { const double a = j * Pi / 3; const V3 at{-3.0 - i * 1.14, 2.84, 0}, d{.13 * std::cos(a), .055 * std::sin(a), 0}; const V3 line[] = {{at.x - d.x, at.y - d.y, .010}, {at.x + d.x, at.y + d.y, .010}}; side.Line(s, line, Ivory); }
	Pod(s, -7.2, -9.4, .70, 3.02, 3.26, Silver); Pod(s, -10.2, -11.8, .70, 3.02, 3.20, Silver);
}

/** The low trams: the Rowan (0), the Willow (1) and the Ginkgo (2). 13.5 m. */
void LowTram(Shape &s, int kind)
{
	Hull b; const double e = -13.10;
	if (kind == 0) b.levels = {{.16, -.60, e, 1.08, .30}, {.30, -.34, e, 1.18, .38}, {.85, -.06, e, 1.21, .44}, {1.10, -.06, e, 1.21, .44}, {2.72, -.62, e, 1.18, .40}};
	else if (kind == 1) b.levels = {{.16, -.34, e, 1.10, .20}, {.30, -.16, e, 1.19, .24}, {1.0, -.02, e, 1.21, .26}, {2.10, -.16, e, 1.21, .26}, {2.76, -.44, e, 1.18, .26}};
	else b.levels = {{.16, -1.15, e, 1.06, .55}, {.34, -.70, e, 1.18, .74}, {.80, -.18, e, 1.22, .88}, {1.25, .0, e, 1.22, .94}, {1.90, -.24, e, 1.21, .94}, {2.60, -1.05, e, 1.18, .90}};
	b.Top(kind == 2 ? .40 : .26, kind == 2 ? .60 : .34, 8, kind == 2 ? 2.4 : .9);
	b.Skin(s, [&](double z) { return kind == 0 ? (z > 2.74 ? Ivory : Livery) : kind == 1 ? (z > 2.78 || z < 1.0 ? Livery : Ivory) : z > 2.64 ? Ivory : Livery; });
	const double c = kind == 2 ? -2.3 : -1.05, high = kind == 1 ? 2.62 : 2.54;
	for (double k : {1.0, -1.0}) {
		b.Side(s, k, -4.50, -1.90, .15, .56, .12, .005, Night);
		Band(s, b, k, -13.02, c, 1.10, high, 8);
		b.Side(s, k, -13.05, c, .36, .42, 0, .014, Ivory);
		for (double x : {-5.65, -10.3}) { b.Side(s, k, x - .78, x + .78, .30, high + .04, .06, .021, kind == 0 ? Ivory : Livery); Doorway(s, b, k, x, 1.35, .34, 2.52); }
		/* A fold in the middle of each half, so that one sees more short parts. */
		for (int i = 0; i < 5; i++) b.Side(s, k, -8.30 + i * .12, -8.24 + i * .12, .32, 2.74, 0, .030, i % 2 ? Black : Grey);
	}
	const Painting side = PaintingOn(b, .2);
	if (kind == 0) { /* Berries of a rowan. */ Random r(16500); for (double x : {-3.4, -7.2, -11.9}) for (int i = 0; i < 7; i++) { const double q = .035 + .02 * r.Unit(); side.Spot(s, {x + r.Around(.32), .74 + r.Around(.16), 0}, q, q, Ivory, 0, 10); } }
	else if (kind == 1) for (int i = 0; i < 26; i++) { /* Long leaves of a willow hang from the roof. */ const double x = -2.0 - i * .43; if (std::abs(x + 8.06) < .35) continue; const double l = .16 + .10 * std::abs(std::sin(i * 1.7)); side.Spot(s, {x, .94 - l * .5, 0}, .035, l * .5 + .04, Ivory, .18, 10); }
	else for (double x : {-3.6, -7.3, -12.1}) { /* A fan, the leaf of a ginkgo. */ std::vector<V3> fan{{x, .48, 0}}; for (int i = 0; i <= 10; i++) { const double a = .45 + (Pi - .9) * i / 10, q = i == 5 ? .26 : .36; fan.push_back({x + q * std::cos(a), .58 + q * std::sin(a), 0}); } side.Patch(s, {x, .62, 0}, fan, Ivory); }
	if (kind == 2) {
		/* All glass, as there is no driver. */
		b.End(s, false, -2.10, 2.10, 1.02, 2.58, .40, .012, Rubber); b.End(s, false, -2.02, 2.02, 1.10, 2.50, .34, .020, Glass); for (double u : {-.70, .70}) b.End(s, false, u - .02, u + .02, 1.10, 2.50, 0, .026, Silver);
		b.End(s, false, -1.60, 1.60, .84, .89, .02, .018, Glow); b.End(s, false, -.42, .42, 2.28, 2.44, .04, .028, Black); for (int i = 0; i < 3; i++) b.End(s, false, -.32 + i * .22, -.18 + i * .22, 2.32, i % 2 ? 2.40 : 2.38, 0, .036, Amber);
	} else {
		Pane(s, b, false, kind == 0 ? 1.22 : 1.14, kind == 0 ? .98 : 1.16, 2.70, kind == 0 ? .26 : .12, 2.40); Board(s, b, false, .62, 2.44, 2.62, Amber, Rubber); Wiper(s, b, -.10, kind == 0 ? 1.02 : 1.20, .42, .7);
		if (kind == 0) Lamps(s, b, false, .88, .15, .76, .08, Light); else for (double k : {-1.0, 1.0}) { b.End(s, false, k * .98 - .05, k * .98 + .05, .62, 1.06, .04, .016, Black); b.End(s, false, k * .98 - .03, k * .98 + .03, .66, 1.02, .02, .024, Light); }
		for (double k : {-1.0, 1.0}) b.End(s, false, k > 0 ? 1.12 : -1.24, k > 0 ? 1.24 : -1.12, .58, .66, .02, .022, Red);
	}
	b.End(s, false, -.95, .95, .24, .46, .08, .02, Black);
	if (kind == 1) { Pod(s, -1.5, -7.9, .98, 2.98, 3.42, Ivory, .3); Pod(s, -8.2, -12.9, .98, 2.98, 3.42, Ivory, .3); for (double k : {-1.0, 1.0}) for (int i = 0; i < 9; i++) s.Box({-2.6 - i * .55, k * .965 - .02, 3.08}, {-2.6 - i * .55 + .34, k * .965 + .025, 3.26}, Black, .01); }
	else for (double x : {-3.9, -10.2}) Pod(s, x + 1.5, x - 1.5, .84, 2.94, 3.20, kind == 0 ? Silver : Ivory, .2);
}

} // namespace

void MakeRoadNew(Shape &s, int i)
{
	switch (i) {
		case piece::STAG_BEETLE: StagBeetle(s); break;
		case piece::GRASSHOPPER: Grasshopper(s); break;
		case piece::GLOWWORM: Worm(s, 0); break;
		case piece::SILKWORM: Worm(s, 1); break;
		case piece::SILKWORM_BACK: Worm(s, 2); break;
		case piece::ANT_BUS: Ant(s); break;
		case piece::BUTTERFLY_BUS: Butterfly(s); break;
		case piece::CHIFFCHAFF: Chiffchaff(s); break;
		case piece::REDSTART: Redstart(s); break;
		case piece::ROBIN_VAN: Robin(s); break;
		case piece::PONY: Pony(s); break;
		case piece::YAK: Yak(s); break;
		case piece::MUSK_OX: MuskOx(s); break;
		case piece::IBEX: Ibex(s); break;
		case piece::REINDEER: Reindeer(s); break;
		case piece::SMOOTH_TRAILER: SmoothTrailer(s); break;
		case piece::LARCH_TRAM: Larch(s); break;
		default: LowTram(s, i - piece::ROWAN_TRAM); break;
	}
}

} // namespace rv::art
