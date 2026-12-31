// Riverfold: models of private cars. All are 4.5 m long, with wheels at .85 and 3.55 m behind the nose. All shapes are our own.
#include "hull.h"

namespace rv::art {

namespace {

using namespace colour;
using namespace vehicle;

const Paint Coat = Made(Surface::Metal, 0xFFFFFF, .28, true), Pale = Made(Surface::Metal, 0xF7EDD6, .30), Leather = Made(Surface::Cloth, 0x7A3F2A, .7), Hood = Made(Surface::Cloth, 0x3B332C, .9);
constexpr double FRONT = -.85, BACK = -3.55, R = .33;

/** Lamps, plates and arches that most cars have. */
void Common(Shape &s, const Hull &b, double lamp_u, double lamp_z, double lamp, double rear_u, double rear_z, const Paint &lip)
{
	for (double k : {1.0, -1.0}) {
		for (double x : {FRONT, BACK}) b.Arch(s, k, x, R, R + .07, lip);
		RoundLamp(s, b.P(b.OnEnd(k * lamp_u, lamp_z, false), lamp_z, k) + V3{.015, 0, 0}, lamp, .09, Chrome, Light);
		RoundLamp(s, b.P(b.OnEnd(k * rear_u, rear_z, true), rear_z, k) - V3{.01, 0, 0}, lamp * .6, .06, Chrome, Red, true);
	}
}

/** Door lines and handles between two places. */
void Doors(Shape &s, const Hull &b, std::initializer_list<double> lines, double z0, double z1, double handle)
{
	for (double k : {1.0, -1.0}) for (double x : lines) { b.Side(s, k, x - .006, x + .006, z0, z1, 0, .003, Night); if (x != *lines.begin()) b.Side(s, k, x + .05, x + .20, handle, handle + .022, .008, .024, Chrome); }
}

void Tourer(Shape &s)
{
	/* About 1908: open, with brass and a folded hood. */
	for (double y : {-.36, .36}) s.Box({-4.1, y - .035, .42}, {-.30, y + .035, .52}, Black, .01);
	for (double x : {FRONT, BACK}) s.Bar({x, -.62, .38}, {x, .62, .38}, .03, .03, 8, Black);
	Hull hood; hood.levels = {{.52, -.42, -1.45, .29, .04}, {.82, -.42, -1.45, .31, .04}}; hood.Top(.18, .22, 6, .02); hood.Skin(s, [](double) { return Coat; });
	for (double k : {1.0, -1.0}) for (int i = 0; i < 5; i++) hood.Side(s, k, -.72 - i * .12, -.67 - i * .12, .62, .80, .015, .012, Black);
	s.Box({-.42, -.31, .46}, {-.31, .31, 1.04}, Brass, .04); s.Box({-.315, -.25, .52}, {-.302, .25, .96}, Night, .01); for (int i = 0; i < 9; i++) s.Box({-.304, -.23 + i * .0575 - .007, .53}, {-.293, -.23 + i * .0575 + .007, .95}, Brass, .003);
	s.Lathe({-.365, 0, 1.04}, {{.05, 0}, {.05, .03}, {.03, .04}, {.035, .08}, {0, .09}}, 12, Brass);
	/* Tub with two benches. */
	Hull tub; tub.levels = {{.50, -1.45, -4.0, .56, .06}, {.62, -1.45, -4.08, .66, .10}, {1.02, -1.45, -4.12, .70, .14}}; tub.Skin(s, [](double) { return Coat; });
	tub.Band(s, .98, 1.02, .016, Brass);
	for (double k : {1.0, -1.0}) { tub.Side(s, k, -2.42, -1.66, .60, .92, .05, .010, Coat.Times(.9)); tub.Side(s, k, -3.45, -2.72, .60, .92, .05, .010, Coat.Times(.9)); }
	for (double x : {-2.05, -3.12}) { s.Box({x - .26, -.60, 1.02}, {x + .24, .60, 1.12}, Leather, .04); s.Box({x - .42, -.62, 1.02}, {x - .28, .62, 1.52}, Leather, .05); for (int i = 0; i < 5; i++) s.Box({x - .285, -.50 + i * .22, 1.14}, {x - .265, -.38 + i * .22, 1.46}, Leather.Times(1.2), .008); }
	s.Box({-1.52, -.64, .98}, {-1.46, .64, 1.24}, Oak, .012); s.Beam({-1.50, 0, 1.24}, {-1.56, 0, 1.64}, {0, 1, 0}, 1.18, .012, Glass, .002); for (double k : {-1.0, 1.0}) s.Bar({-1.49, k * .60, 1.20}, {-1.56, k * .60, 1.66}, .012, .012, 6, Brass); s.Bar({-1.56, -.60, 1.66}, {-1.56, .60, 1.66}, .012, .012, 6, Brass);
	{ const V3 at{-1.74, .28, 1.34}, axis = Norm({-.5, 0, .7}), u{0, 1, 0}, v = Cross(axis, u); std::vector<V3> ring; for (int i = 0; i <= 18; i++) { const double a = 2 * Pi * i / 18; ring.push_back(at + u * (.17 * std::cos(a)) + v * (.17 * std::sin(a))); } s.Tube(ring, .014, .014, 6, Oak); s.Bar(at, at - axis * .4, .014, .014, 6, Brass); s.Bar(ring[0] - u * .01, ring[9] + u * .01, .009, .009, 6, Brass); }
	Person(s, {-2.05, .28, 1.12}, Made(Surface::Cloth, 0x8A6B4A, .9), Made(Surface::Cloth, 0x5C4632, .9), true); Person(s, {-2.05, -.28, 1.12}, Made(Surface::Cloth, 0xC24E5E, .9), Made(Surface::Cloth, 0xF1E3C4, .9), false);
	/* The hood, folded behind the seats. */
	for (int i = 0; i < 4; i++) s.Box({-4.05 + i * .02 - .20, -.70, 1.06 + i * .075}, {-3.62 + i * .04 - .10, .70, 1.13 + i * .075}, Hood, .03);
	for (double k : {-1.0, 1.0}) {
		Fender(s, {FRONT, k * .72, .38}, .44, .22, .35, Pi - .1, Black); Fender(s, {BACK, k * .74, .38}, .44, .24, .3, Pi - .5, Black);
		s.Box({-3.05, k * .73 - .12, .34}, {-1.32, k * .73 + .12, .37}, Oak, .01);
		RoundLamp(s, {-.30, k * .46, .80}, .115, .17, Brass, Light); s.Bar({-.40, k * .30, .58}, {-.38, k * .46, .69}, .014, .014, 6, Black);
		RoundLamp(s, {-1.38, k * .70, 1.14}, .05, .08, Brass, Amber); RoundLamp(s, {-4.14, k * .52, .74}, .04, .05, Brass, Red, true);
	}
	/* Spare wheel, and a basket for a picnic. */
	s.Box({-4.46, -.36, .52}, {-4.14, .36, .56}, Black, .008); s.Box({-4.44, -.32, .56}, {-4.16, .32, .84}, Made(Surface::Cloth, 0xC79A5B, .9), .03); for (double y : {-.18, .18}) s.Box({-4.448, y - .02, .555}, {-4.155, y + .02, .846}, Leather, .004); s.Box({-4.456, -.05, .70}, {-4.44, .05, .75}, Brass, .003);
	PlateNumber(s, {-4.16, 0, .46}, true);
	s.Bar({-.08, -.30, .46}, {-.08, .30, .46}, .02, .02, 8, Brass); for (double y : {-.25, .25}) s.Bar({-.30, y, .46}, {-.08, y, .46}, .02, .02, 8, Black);
}

void Saloon(Shape &s)
{
	/* About 1926: high and upright, with a trunk at the back. */
	Hull hood; hood.levels = {{.44, -.32, -1.50, .33, .05}, {.92, -.30, -1.50, .36, .06}}; hood.Top(.16, .24, 6, .04); hood.Skin(s, [](double) { return Coat; });
	for (double k : {1.0, -1.0}) { for (int i = 0; i < 9; i++) hood.Side(s, k, -.60 - i * .085, -.56 - i * .085, .62, .86, .01, .012, Black); hood.Side(s, k, -1.48, -.36, .94, .96, 0, .012, Chrome); }
	s.Box({-.31, -.36, .44}, {-.20, .36, 1.10}, Chrome, .05); s.Box({-.205, -.29, .50}, {-.190, .29, 1.03}, Night, .02); for (int i = 0; i < 11; i++) s.Box({-.192, -.27 + i * .054 - .006, .52}, {-.182, -.27 + i * .054 + .006, 1.02}, Chrome, .002);
	s.Lathe({-.25, 0, 1.10}, {{.045, 0}, {.045, .025}, {.02, .035}, {.03, .07}, {0, .085}}, 12, Chrome);
	Hull b; b.levels = {{.42, -1.45, -3.95, .64, .08}, {.52, -1.42, -4.02, .72, .10}, {1.06, -1.42, -4.02, .74, .12}, {1.70, -1.50, -3.98, .71, .14}}; b.Top(.12, .22, 5, .8);
	b.Skin(s, [](double z) { return z > 1.05 ? Black : Coat; }); b.Band(s, 1.03, 1.07, .018, Pale);
	for (double k : {1.0, -1.0}) {
		b.Window(s, k, -2.38, -1.66, 1.16, 1.62, .04, Chrome); b.Window(s, k, -3.20, -2.52, 1.16, 1.62, .04, Chrome); b.Window(s, k, -3.74, -3.36, 1.20, 1.58, .16, Chrome);
		Fender(s, {FRONT, k * .72, .36}, .43, .30, .15, Pi - .1, Black); Fender(s, {BACK, k * .74, .36}, .43, .28, .15, Pi - .3, Black);
		s.Box({-3.12, k * .78 - .13, .30}, {-1.28, k * .78 + .10, .34}, Black, .01);
		RoundLamp(s, {-.24, k * .50, .84}, .125, .20, Chrome, Light); s.Bar({-.34, k * .36, .74}, {-.32, k * .50, .74}, .018, .018, 6, Chrome);
		RoundLamp(s, {-4.06, k * .62, .70}, .045, .06, Chrome, Red, true);
	}
	Doors(s, b, {-1.60, -2.45, -3.26}, .52, 1.02, .92);
	b.EndWindow(s, false, -.60, .60, 1.16, 1.64, .04, Chrome); b.EndWindow(s, true, -.34, .34, 1.24, 1.56, .08, Chrome); Wiper(s, b, .20, 1.18, .05, .26);
	s.Beam({-1.55, 0, 1.70}, {-1.28, 0, 1.63}, {0, 1, 0}, 1.30, .02, Black, .006);
	s.Box({-4.36, -.42, .52}, {-4.06, .42, .98}, Leather, .04); for (double y : {-.26, .26}) s.Box({-4.366, y - .025, .516}, {-4.05, y + .025, .986}, Oak, .005);
	for (double x : {-.06, -4.44}) { s.Bar({x, -.66, .44}, {x, .66, .44}, .026, .026, 10, Chrome); for (double y : {-.3, .3}) s.Box({x > -1 ? -.34 : -4.44, y - .02, .41}, {x > -1 ? -.06 : -4.0, y + .02, .47}, Black, .005); }
	s.Box({-3.95, -.5, .34}, {-.34, .5, .46}, Black, .02);
	PlateNumber(s, {-.03, 0, .46}, false); PlateNumber(s, {-4.38, 0, .72}, true);
}

void Round(Shape &s)
{
	/* About 1938: soft shapes and wide wings. */
	Hull b; b.levels = {{.28, -.85, -4.28, .66, .30}, {.40, -.70, -4.40, .74, .36}, {.80, -1.0, -4.36, .78, .44}, {1.04, -1.42, -4.02, .74, .46}}; b.Top(.52, .46, 9, 2.0);
	b.Skin(s, [](double) { return Coat; });
	Hull hood; hood.levels = {{.40, -.24, -1.7, .30, .18}, {.78, -.24, -1.7, .36, .22}}; hood.Top(.30, .28, 7, 1.1); hood.Skin(s, [](double) { return Coat; });
	for (int i = 0; i < 9; i++) hood.End(s, false, -.17, .17, .46 + i * .045, .468 + i * .045, 0, .014, Chrome);
	s.Bar({-.30, 0, 1.02}, {-.62, 0, 1.11}, .018, .010, 8, Chrome); s.Blob({-.28, 0, 1.01}, {.05, .025, .025}, 10, Chrome);
	for (double k : {1.0, -1.0}) {
		Fender(s, {FRONT, k * .70, R}, .43, .42, -.15, Pi - .25, Coat); Fender(s, {BACK, k * .74, R}, .43, .34, .2, Pi + .1, Coat);
		RoundLamp(s, {-.42, k * .60, .72}, .105, .16, Coat, Light); RoundLamp(s, {-4.40, k * .60, .66}, .045, .05, Chrome, Red, true);
		b.Window(s, k, -2.42, -1.86, 1.10, 1.36, .08, Chrome); b.Window(s, k, -3.10, -2.54, 1.10, 1.36, .10, Chrome);
		s.Box({-3.1, k * .76 - .10, .27}, {-1.3, k * .76 + .08, .31}, Black, .012); b.Side(s, k, -3.2, -1.5, .84, .858, 0, .014, Chrome);
	}
	Doors(s, b, {-1.70, -2.48, -3.18}, .36, 1.02, .90);
	b.EndWindow(s, false, -.52, -.045, 1.12, 1.38, .07, Chrome); b.EndWindow(s, false, .045, .52, 1.12, 1.38, .07, Chrome); b.EndWindow(s, true, -.36, -.045, 1.14, 1.34, .08, Chrome); b.EndWindow(s, true, .045, .36, 1.14, 1.34, .08, Chrome);
	for (double x : {-.05, -4.45}) { const double e = x > -1 ? 1 : -1; const V3 bar[] = {{x - e * .26, -.80, .40}, {x - e * .06, -.68, .40}, {x, -.30, .40}, {x, .30, .40}, {x - e * .06, .68, .40}, {x - e * .26, .80, .40}}; s.Tube(bar, .036, .036, 10, Chrome); for (double y : {-.32, .32}) { s.Box({x - .03, y - .025, .30}, {x + .035, y + .025, .52}, Chrome, .015); s.Box({x > -1 ? -.60 : x, y - .02, .36}, {x > -1 ? x : -4.25, y + .02, .43}, Black, .005); } }
	PlateNumber(s, {.0, 0, .42}, false); PlateNumber(s, {-4.44, 0, .60}, true);
}

void Wagon(Shape &s)
{
	/* About 1951: a car for families, with wood on its sides. */
	Hull b; b.levels = {{.26, -.24, -4.32, .74, .20}, {.36, -.10, -4.42, .82, .26}, {.72, -.10, -4.42, .84, .30}, {.84, -.26, -4.38, .83, .32}}; b.Top(.10, .30, 5, .5); b.Skin(s, [](double) { return Coat; });
	Hull c; c.levels = {{.86, -1.28, -4.30, .76, .18}, {1.40, -1.66, -4.22, .69, .18}}; c.Top(.13, .24, 6, .8); c.Skin(s, [](double) { return Pale; });
	const Paint frame = Made(Surface::Wood, 0xD9A866, .7), panel = Made(Surface::Wood, 0x9A6238, .7);
	for (double k : {1.0, -1.0}) {
		b.Side(s, k, -4.05, -1.55, .46, .84, .06, .010, frame);
		for (int i = 0; i < 2; i++) b.Side(s, k, -2.30 - i * .72, -1.64 - i * .72, .52, .78, .03, .016, panel);
		c.Window(s, k, -2.28, -1.72, .98, 1.36, .05, Chrome); c.Window(s, k, -2.98, -2.42, .98, 1.36, .05, Chrome); c.Window(s, k, -4.02, -3.12, .98, 1.36, .05, frame);
		b.Side(s, k, -1.45, -.35, .68, .70, 0, .014, Chrome);
		s.Bar({-1.9, k * .52, 1.60}, {-4.0, k * .52, 1.60}, .012, .012, 6, Chrome); for (double x : {-2.0, -3.0, -3.9}) s.Bar({x, k * .52, 1.50}, {x, k * .52, 1.60}, .010, .010, 6, Chrome);
	}
	Common(s, b, .62, .64, .10, .66, .62, Coat.Times(.9)); Doors(s, b, {-1.50, -2.33, -3.05}, .34, .86, .86);
	b.End(s, false, -.42, .42, .42, .60, .07, .014, Chrome); b.End(s, false, -.37, .37, .45, .57, .05, .020, Night); for (int i = 0; i < 3; i++) b.End(s, false, -.37, .37, .47 + i * .035, .48 + i * .035, 0, .026, Chrome);
	c.EndWindow(s, false, -.62, .62, .98, 1.38, .08, Chrome); c.EndWindow(s, true, -.55, .55, .98, 1.34, .06, frame); b.End(s, true, -.60, .60, .46, .82, .05, .012, frame); b.End(s, true, -.54, .54, .52, .76, .03, .018, panel);
	for (bool back : {false, true}) b.End(s, back, -.92, .92, .30, .40, .04, .05, Chrome);
	PlateNumber(s, {-.03, 0, .35}, false); PlateNumber(s, {-4.49, 0, .35}, true);
	/* A boat on the roof, for a day at the lake. */
	{ Hull boat; boat.levels = {{1.64, -2.15, -3.75, .10, .08}, {1.74, -1.75, -4.05, .30, .28}, {1.86, -1.55, -4.15, .36, .34}}; boat.Skin(s, [](double z) { return z > 1.74 ? Made(Surface::Plain, 0xD9483B, .4) : Pale; }); boat.Band(s, 1.83, 1.87, .015, Oak); for (double x : {-2.2, -3.5}) { s.Box({x - .03, -.56, 1.60}, {x + .03, .56, 1.64}, Oak, .006); } }
}

void Fins(Shape &s)
{
	/* About 1959: two colours, chrome and wings at the back. */
	Hull b; b.levels = {{.24, -.18, -4.36, .76, .12}, {.32, -.06, -4.46, .84, .16}, {.60, -.04, -4.46, .87, .16}, {.80, -.10, -4.42, .85, .16}}; b.Top(.06, .10, 3, .5);
	b.Skin(s, [](double) { return Coat; });
	Hull c; c.levels = {{.84, -1.35, -3.62, .74, .14}, {1.22, -1.72, -3.30, .66, .16}}; c.Top(.10, .22, 5, .9); c.Skin(s, [](double) { return Pale; });
	for (double k : {1.0, -1.0}) {
		b.Side(s, k, -4.36, -2.05, .56, .74, .02, .008, Pale); b.Side(s, k, -4.38, -.22, .75, .765, 0, .018, Chrome); b.Side(s, k, -4.38, -2.0, .54, .555, 0, .018, Chrome);
		c.Window(s, k, -2.42, -1.80, .94, 1.20, .04, Chrome); c.Window(s, k, -3.14, -2.50, .94, 1.20, .05, Chrome);
		/* The wing. */
		{ const double y0 = k * .84, y1 = k * .74; const V3 a{-2.7, y0, .82}, d{-4.46, y0, .80}, e{-4.60 + .12, y0, 1.12}, f{-2.7, y1, .84}, g{-4.46, y1, .80}, h{-4.48, y1 + k * .05, 1.12}; const V3 out = Norm({0, k, .1}), in = Norm({0, -k, .4}), back{-1, 0, 0}, up = Norm({.15, 0, 1}); Facing(s, a, d, e, a, out, out, out, out, Coat); Facing(s, f, g, h, f, in, in, in, in, Coat); Facing(s, a, e, h, f, up, up, up, up, Coat); Facing(s, d, e, h, g, back, back, back, back, Coat); }
		for (double z : {.72, .90}) RoundLamp(s, {-4.47, k * .775, z}, .05, .05, Chrome, Red, true);
		for (double u : {.70, .48}) RoundLamp(s, b.P(b.OnEnd(k * u, .60, false), .60, k) + V3{.02, 0, 0}, .085, .07, Chrome, Light);
		for (double x : {FRONT, BACK}) b.Arch(s, k, x, R, R + .06, Coat.Times(.9));
		{ const V3 arm[] = {{-1.42, k * .80, .84}, {-1.44, k * .86, .92}}; s.Tube(arm, .010, .010, 6, Chrome); RoundLamp(s, {-1.47, k * .90, .96}, .055, .05, Chrome, Chrome, true); }
	}
	Doors(s, b, {-1.62, -2.60}, .32, .84, .80);
	b.End(s, false, -.40, .40, .50, .70, .03, .014, Night); for (int i = 0; i < 13; i++) b.End(s, false, -.38 + i * .062, -.36 + i * .062, .50, .70, 0, .024, Chrome); b.End(s, true, -.60, .60, .52, .70, .03, .014, Chrome);
	c.EndWindow(s, false, -.68, .68, .92, 1.22, .06, Chrome); c.EndWindow(s, true, -.62, .62, .92, 1.20, .07, Chrome); Wiper(s, c, -.45, .92, .1, .26);
	for (bool back : {false, true}) { b.End(s, back, -.96, .96, .28, .42, .05, .05, Chrome); for (double u : {-.42, .42}) { const V3 at = b.P(b.OnEnd(u, .36, back), .36, u > 0 ? 1 : -1); s.Blob(at + V3{back ? -.06 : .06, 0, 0}, {.05, .05, .07}, 12, Chrome); } }
	PlateNumber(s, {.02, 0, .35}, false); PlateNumber(s, {-4.52, 0, .35}, true);
	{ const V3 ornament[] = {{-.35, 0, .88}, {-.22, 0, .93}, {-.14, 0, .94}}; s.Tube(ornament, .014, .004, 6, Chrome); }
	s.Bar({-1.05, -.62, .84}, {-1.18, -.64, 1.40}, .005, .003, 5, Chrome);
}

void Boxy(Shape &s)
{
	/* About 1978: straight lines and a large door at the back. */
	Hull b; b.levels = {{.24, -.16, -4.40, .76, .06}, {.34, -.05, -4.46, .81, .08}, {.62, -.02, -4.46, .83, .08}, {.86, -.16, -4.42, .81, .08}, {.90, -.42, -4.36, .79, .08}}; b.Skin(s, [](double) { return Coat; });
	Hull c; c.levels = {{.88, -1.30, -4.36, .77, .08}, {1.38, -1.92, -3.98, .66, .08}, {1.43, -2.02, -3.90, .62, .08}}; c.Skin(s, [](double) { return Coat; });
	for (double k : {1.0, -1.0}) {
		b.Side(s, k, -4.38, -.10, .52, .60, .01, .018, Black); b.Side(s, k, -4.38, -.10, .60, .612, 0, .022, Made(Surface::Plain, 0xF08A2C, .4));
		c.Window(s, k, -2.50, -1.82, .94, 1.31, .03, Rubber); c.Window(s, k, -3.26, -2.60, .94, 1.31, .03, Rubber); c.Window(s, k, -3.86, -3.40, .96, 1.24, .03, Rubber);
		for (double x : {FRONT, BACK}) b.Arch(s, k, x, R, R + .06, Black);
		b.End(s, false, k > 0 ? .46 : -.80, k > 0 ? .80 : -.46, .62, .80, .02, .012, Chrome); b.End(s, false, k > 0 ? .49 : -.77, k > 0 ? .77 : -.49, .64, .78, .02, .020, Light); b.End(s, false, k > 0 ? .62 : -.92, k > 0 ? .92 : -.62, .50, .57, .01, .020, Amber);
		b.End(s, true, k > 0 ? .50 : -.80, k > 0 ? .80 : -.50, .60, .82, .02, .018, Red); b.End(s, true, k > 0 ? .78 : -.86, k > 0 ? .86 : -.78, .60, .82, .01, .022, Amber);
		Mirror(s, {-1.62, k * .74, .98}, k, .06);
	}
	Doors(s, b, {-1.52, -2.55, -3.32}, .34, .86, .76);
	b.End(s, false, -.43, .43, .62, .80, .01, .012, Black); for (int i = 0; i < 4; i++) b.End(s, false, -.42, .42, .645 + i * .04, .655 + i * .04, 0, .018, Silver);
	c.EndWindow(s, false, -.62, .62, .94, 1.33, .03, Rubber); c.EndWindow(s, true, -.58, .58, .96, 1.32, .03, Rubber); Wiper(s, c, -.50, .94, .1, .26); Wiper(s, c, .0, .94, .1, .26);
	for (bool back : {false, true}) b.End(s, back, -.92, .92, .28, .44, .02, .05, Black);
	PlateNumber(s, {.02, 0, .36}, false); PlateNumber(s, {-4.47, 0, .70}, true);
	/* A rack with a suitcase and skis. */
	for (double x : {-2.3, -3.5}) s.Box({x - .02, -.62, 1.50}, {x + .02, .62, 1.53}, Black, .004);
	for (double x : {-2.3, -3.5}) for (double k : {-1.0, 1.0}) s.Box({x - .02, k * .60 - .02, 1.40}, {x + .02, k * .60 + .02, 1.52}, Black, .004);
	for (double y : {.30, .42}) s.Beam({-1.9, y, 1.545}, {-3.9, y, 1.545}, {0, 1, 0}, .08, .02, Made(Surface::Plain, y > .4 ? 0xE8503C : 0xF2C23A, .4), .006);
	s.Box({-3.3, -.50, 1.53}, {-2.55, .10, 1.74}, Leather, .03);
}

void Van(Shape &s)
{
	/* A round van for travelling, from about 1962. */
	Hull b; b.levels = {{.26, -.14, -4.38, .74, .22}, {.36, -.04, -4.46, .82, .26}, {.98, -.04, -4.46, .84, .30}, {1.04, -.06, -4.45, .84, .30}, {1.62, -.34, -4.30, .76, .30}}; b.Top(.26, .36, 7, .9);
	b.Skin(s, [](double z) { return z > 1.0 ? Pale : Coat; }); b.Band(s, .99, 1.02, .018, Chrome);
	for (double k : {1.0, -1.0}) {
		for (int i = 0; i < 4; i++) { const double x = -.98 - i * .92; b.Window(s, k, x - .36, x + .36, 1.12, 1.56, .10, Rubber); for (double e : {-1.0, 1.0}) if (i > 0) b.Side(s, k, x + e * .28 - .06, x + e * .28 + .06, 1.14, 1.54, .02, .024, Made(Surface::Cloth, i % 2 == 0 ? 0xF2A63A : 0xD9483B, .9)); }
		/* A flower on the door. */
		{ const V3 m = b.P(b.OnSide(-2.15, .72), .72, k) + V3{0, k * .008, 0}; for (int i = 0; i < 6; i++) { const double a = 2 * Pi * i / 6; s.Blob(m + V3{.10 * std::cos(a), 0, .10 * std::sin(a)}, {.052, .010, .052}, 10, Pale); } s.Blob(m, {.05, .018, .05}, 10, Made(Surface::Plain, 0xF2B632, .5)); }
	}
	for (int i = 0; i < 9; i++) { const double u = i * .07, d = .34 * std::pow(1 - i / 9.0, 1.4); b.End(s, false, i == 0 ? -.07 : u, u + .07, .98 - d, .985, 0, .009, Pale); if (i > 0) b.End(s, false, -u - .07, -u, .98 - d, .985, 0, .009, Pale); }
	b.End(s, false, -.60, .60, .985, 1.0, 0, .02, Chrome);
	Common(s, b, .58, .66, .11, .70, .72, Coat.Times(.9)); Doors(s, b, {-.48, -1.42, -2.34}, .36, 1.0, .86);
	b.EndWindow(s, false, -.70, -.045, 1.14, 1.58, .10, Rubber); b.EndWindow(s, false, .045, .70, 1.14, 1.58, .10, Rubber); b.EndWindow(s, true, -.50, .50, 1.16, 1.56, .10, Rubber);
	for (bool back : {false, true}) b.End(s, back, -.90, .90, .28, .40, .05, .05, Chrome);
	PlateNumber(s, {.02, 0, .34}, false); PlateNumber(s, {-4.47, 0, .60}, true);
	/* Things for the beach. */
	for (double x : {-1.2, -3.4}) { s.Box({x - .02, -.60, 1.93}, {x + .02, .60, 1.96}, Chrome, .004); for (double k : {-1.0, 1.0}) s.Bar({x, k * .55, 1.78}, {x, k * .55, 1.94}, .012, .012, 6, Chrome); }
	const uint32_t board[] = {0xF5C842, 0x4FB3C8}; for (int i = 0; i < 2; i++) { const double y = -.26 + i * .50; Hull w; w.levels = {{1.97, -.75, -3.85, .17, .165}, {2.00, -.72, -3.88, .20, .195}, {2.03, -.75, -3.85, .17, .165}}; const Placed p(s, s.at.Moved({0, y, 0})); w.Skin(s, [&](double) { return Made(Surface::Plain, board[i], .3); }); s.Box({-3.7, -.012, 2.02}, {-.9, .012, 2.034}, Pale, .002); }
}

void Modern(Shape &s)
{
	/* From about 2005: round, with a roof of glass. */
	Hull b; b.levels = {{.20, -.22, -4.32, .78, .26}, {.32, -.05, -4.45, .86, .34}, {.62, -.03, -4.46, .89, .36}, {.80, -.18, -4.42, .88, .36}, {.92, -.55, -4.34, .84, .34}, {.98, -.95, -4.26, .78, .32}}; b.Skin(s, [](double) { return Coat; });
	Hull c; c.levels = {{.92, -1.05, -4.30, .80, .26}, {1.30, -1.72, -4.02, .70, .28}, {1.44, -2.02, -3.86, .64, .28}}; c.Top(.10, .24, 5, 1.2); c.Skin(s, [](double z) { return z > 1.43 ? Black : Coat; });
	for (double k : {1.0, -1.0}) {
		c.Side(s, k, -4.0, -1.48, .98, 1.38, .12, .010, Rubber); for (int i = 0; i < 3; i++) c.Side(s, k, -2.42 - i * .74, -1.76 - i * .74, 1.0, 1.36, .08, .018, Glass);
		for (double x : {FRONT, BACK}) b.Arch(s, k, x, R, R + .06, Black);
		b.Side(s, k, -3.0, -1.35, .30, .38, .03, .012, Black); b.Side(s, k, -3.9, -1.1, .74, .75, 0, .006, Coat.Times(.7));
		b.End(s, false, k > 0 ? .52 : -1.05, k > 0 ? 1.05 : -.52, .62, .76, .06, .012, Black); b.End(s, false, k > 0 ? .56 : -1.0, k > 0 ? 1.0 : -.56, .66, .73, .03, .020, Light);
		b.End(s, true, k > 0 ? .50 : -1.05, k > 0 ? 1.05 : -.50, .74, .83, .04, .016, Red); b.End(s, false, k > 0 ? .55 : -.80, k > 0 ? .80 : -.55, .36, .44, .03, .02, Light);
		Mirror(s, {-1.50, k * .80, 1.0}, k, .05);
	}
	Doors(s, b, {-1.45, -2.38, -3.20}, .34, .90, .82);
	b.End(s, false, -.46, .46, .32, .50, .07, .014, Black); for (int i = 0; i < 3; i++) b.End(s, false, -.42, .42, .36 + i * .045, .368 + i * .045, 0, .022, Silver);
	c.EndWindow(s, false, -.80, .80, 1.0, 1.42, .10, Rubber); c.EndWindow(s, true, -.62, .62, 1.04, 1.38, .10, Rubber); Wiper(s, c, -.55, 1.0, .1, .26);
	b.End(s, true, -.80, .80, .24, .42, .06, .02, Black); PlateNumber(s, {-.02, 0, .54}, false); PlateNumber(s, {-4.47, 0, .58}, true);
	{ const V3 fin[] = {{-3.72, 0, 1.52}, {-3.84, 0, 1.60}}; s.Beam(fin[0], fin[1], {0, 1, 0}, .03, .05, Black, .01); }
	s.Blob({b.P(0, .62, 1).x + .012, 0, .62}, {.012, .06, .045}, 14, Chrome);
}

/** Lights, plates and arches of cars since the year 2000. */
void Recent(Shape &s, const Hull &b, double z, bool bar)
{
	for (double k : {1.0, -1.0}) {
		for (double x : {FRONT, BACK}) b.Arch(s, k, x, R, R + .06, Black);
		b.Side(s, k, -3.05, -1.35, .28, .36, .03, .012, Black);
		b.End(s, false, k > 0 ? .50 : -.98, k > 0 ? .98 : -.50, z, z + .10, .04, .012, Black); b.End(s, false, k > 0 ? .54 : -.94, k > 0 ? .94 : -.54, z + .025, z + .075, .02, .020, Light);
		b.End(s, true, k > 0 ? .52 : -1.0, k > 0 ? 1.0 : -.52, z + .08, z + .18, .03, .016, Red);
	}
	if (bar) b.End(s, true, -.52, .52, z + .12, z + .145, .01, .016, Red);
	PlateNumber(s, {-.02, 0, .44}, false); PlateNumber(s, {-4.47, 0, .52}, true);
}

void Tall(Shape &s)
{
	/* From about 2003: high, for families who live at the end of a sand road, with bicycles on its roof. */
	Hull b; b.levels = {{.27, -.20, -4.34, .78, .18}, {.38, -.05, -4.46, .86, .24}, {.80, -.03, -4.46, .89, .26}, {1.00, -.16, -4.43, .88, .26}, {1.08, -.50, -4.40, .85, .24}}; b.Skin(s, [](double z) { return z < .40 ? Black : Coat; });
	Hull c; c.levels = {{1.02, -1.10, -4.38, .82, .18}, {1.46, -1.72, -4.22, .73, .20}, {1.58, -1.95, -4.14, .69, .20}}; c.Top(.08, .20, 5, 1.0); c.Skin(s, [](double) { return Coat; });
	Recent(s, b, .72, false);
	for (double k : {1.0, -1.0}) {
		c.Side(s, k, -4.12, -1.58, 1.08, 1.50, .08, .010, Rubber); for (int i = 0; i < 3; i++) c.Side(s, k, -2.50 - i * .74, -1.86 - i * .74, 1.11, 1.47, .06, .018, Glass);
		s.Bar({-2.05, k * .62, 1.72}, {-4.0, k * .62, 1.72}, .018, .018, 8, Silver); for (double x : {-2.1, -3.0, -3.95}) s.Bar({x, k * .62, 1.60}, {x, k * .62, 1.72}, .014, .014, 6, Silver);
		b.Side(s, k, -4.2, -.5, .60, .612, 0, .010, Coat.Times(.7)); Mirror(s, {-1.58, k * .79, 1.12}, k, .06);
		b.End(s, false, k > 0 ? .56 : -.82, k > 0 ? .82 : -.56, .42, .50, .03, .02, Light);
	}
	Doors(s, b, {-1.50, -2.45, -3.30}, .40, 1.00, .92);
	b.End(s, false, -.44, .44, .58, .84, .05, .014, Black); for (int i = 0; i < 4; i++) b.End(s, false, -.40, .40, .62 + i * .05, .632 + i * .05, 0, .022, Silver);
	c.EndWindow(s, false, -.78, .78, 1.10, 1.52, .06, Rubber); c.EndWindow(s, true, -.64, .64, 1.12, 1.50, .06, Rubber); Wiper(s, c, -.55, 1.10, .1, .26);
	b.End(s, true, -.60, .60, .29, .42, .04, .03, Silver);
	/* Two bicycles. */
	for (double x : {-2.4, -3.6}) s.Box({x - .025, -.66, 1.72}, {x + .025, .66, 1.75}, Black, .005);
	const uint32_t frames[] = {0xE8503C, 0x3FA9A0};
	for (int i = 0; i < 2; i++) { const double y = i ? .26 : -.26; const Paint p = Made(Surface::Metal, frames[i], .35); for (double x : {-2.45, -3.45}) { std::vector<V3> ring; for (int k = 0; k <= 22; k++) { const double a = 2 * Pi * k / 22; ring.push_back({x + .30 * std::cos(a), y, 2.07 + .30 * std::sin(a)}); } s.Tube(ring, .018, .018, 6, Rubber); } const V3 crank{-2.98, y, 2.03}, seat{-3.12, y, 2.45}, head{-2.60, y, 2.47}; for (const auto &[u, v] : {std::pair{crank, seat}, {crank, head}, {seat, head}, {crank, V3{-3.45, y, 2.07}}, {seat, V3{-3.45, y, 2.07}}, {head, V3{-2.45, y, 2.07}}}) s.Bar(u, v, .016, .016, 7, p); s.Box({-3.22, y - .05, 2.46}, {-3.02, y + .05, 2.50}, Leather, .015); s.Bar({-2.60, y - .20, 2.52}, {-2.60, y + .20, 2.52}, .012, .012, 6, Black); }
}

void ParcelCar(Shape &s)
{
	/* From about 2012: a high van without an engine, that brings parcels. */
	Hull b; b.levels = {{.24, -.18, -4.40, .78, .14}, {.36, -.05, -4.46, .87, .18}, {.90, -.10, -4.46, .89, .18}, {1.10, -.42, -4.46, .88, .16}, {1.75, -1.02, -4.44, .84, .14}, {1.92, -1.22, -4.42, .80, .14}}; b.Top(.06, .12, 4, .8);
	b.Skin(s, [](double z) { return z < .34 ? Black : Coat; });
	Recent(s, b, .66, false);
	for (double k : {1.0, -1.0}) {
		b.Window(s, k, -2.02, -1.36, 1.14, 1.62, .08, Rubber); Mirror(s, {-1.18, k * .79, 1.16}, k, .08);
		/* A large parcel with a bow, painted on the side. */
		b.Side(s, k, -4.05, -2.55, .62, 1.62, .06, .008, Pale); b.Side(s, k, -3.72, -2.88, .74, 1.36, .02, .014, Made(Surface::Plain, 0xD9A866, .6)); b.Side(s, k, -3.36, -3.24, .74, 1.36, 0, .020, Made(Surface::Plain, 0xD9483B, .5)); b.Side(s, k, -3.72, -2.88, 1.02, 1.10, 0, .021, Made(Surface::Plain, 0xD9483B, .5));
	}
	{ const Painting p = PaintingOn(b); for (double e : {-1.0, 1.0}) p.Spot(s, {-3.30 + e * .11, 1.43, 0}, .11, .055, Made(Surface::Plain, 0xD9483B, .5), e * .5); }
	Doors(s, b, {-1.22, -2.14}, .38, 1.70, .98); for (double k : {1.0, -1.0}) b.Side(s, k, -4.30, -2.25, 1.70, 1.725, 0, .014, Black);
	b.EndWindow(s, false, -.76, .76, 1.14, 1.72, .08, Rubber); Wiper(s, b, -.4, 1.16, .15, .34);
	b.End(s, true, -.006, .006, .44, 1.84, 0, .008, Night); for (double k : {1.0, -1.0}) b.End(s, true, k > 0 ? .16 : -.62, k > 0 ? .62 : -.16, 1.18, 1.66, .05, .014, Rubber); s.Box({-4.52, -.12, .95}, {-4.45, .12, .99}, Chrome, .008);
	b.End(s, false, -.40, .40, .84, .92, .03, .010, Pale); // No grille: only a badge.
}

void City(Shape &s)
{
	/* From about 2011: small and round, on current, in two colours. */
	Hull b; b.levels = {{.20, -.24, -4.28, .76, .28}, {.32, -.07, -4.42, .84, .36}, {.64, -.05, -4.44, .87, .38}, {.88, -.22, -4.42, .86, .38}, {.98, -.55, -4.36, .82, .34}}; b.Skin(s, [](double) { return Coat; });
	Hull c; c.levels = {{.94, -.92, -4.34, .80, .26}, {1.36, -1.52, -4.16, .70, .28}, {1.50, -1.80, -4.04, .64, .28}}; c.Top(.10, .22, 5, 1.1); c.Skin(s, [](double z) { return z > 1.38 ? Pale : Coat; });
	for (double k : {1.0, -1.0}) {
		for (double x : {FRONT, BACK}) b.Arch(s, k, x, R, R + .06, Black);
		RoundLamp(s, b.P(b.OnEnd(k * .66, .68, false), .68, k) + V3{.0, 0, 0}, .115, .07, Black, Light); RoundLamp(s, b.P(b.OnEnd(k * .68, .74, true), .74, k), .085, .05, Black, Red, true);
		c.Side(s, k, -4.05, -1.36, 1.00, 1.40, .14, .010, Rubber); for (int i = 0; i < 2; i++) c.Side(s, k, -2.58 - i * 1.02, -1.66 - i * 1.02, 1.03, 1.37, .10, .018, Glass);
		b.Side(s, k, -3.0, -1.4, .27, .34, .03, .012, Pale); Mirror(s, {-1.36, k * .82, 1.02}, k, .055);
	}
	Doors(s, b, {-1.36, -2.62}, .34, .94, .84);
	b.End(s, false, -.30, .30, .34, .44, .05, .014, Black); b.End(s, false, -.09, .09, .70, .78, .03, .016, Chrome); PlateNumber(s, {-.02, 0, .52}, false); PlateNumber(s, {-4.45, 0, .50}, true);
	c.EndWindow(s, false, -.80, .80, 1.02, 1.45, .12, Rubber); c.EndWindow(s, true, -.62, .62, 1.06, 1.42, .12, Rubber); Wiper(s, c, -.5, 1.02, .1, .26);
	/* The plug on its flank, with a leaf. */
	{ const Painting p = PaintingOn(b); const Paint leaf = Made(Surface::Plain, 0x6FB04E, .5); p.Spot(s, {-3.98, .74, 0}, .12, .055, leaf, .6); p.Spot(s, {-3.82, .70, 0}, .10, .045, leaf, -.5); }
	/* A board for the waves, on two bars. */
	for (double x : {-2.2, -3.4}) s.Box({x - .02, -.52, 1.62}, {x + .02, .52, 1.66}, Black, .005);
	{ Hull w; w.levels = {{1.67, -1.60, -3.95, .19, .18}, {1.70, -1.55, -4.00, .23, .22}, {1.73, -1.60, -3.95, .19, .18}}; const Placed p(s, s.at.Moved({0, .18, 0})); w.Skin(s, [](double) { return Made(Surface::Plain, 0xF6E3B4, .4); }); }
}

void Pod(Shape &s)
{
	/* From about 2034: drives by itself, with four seats that look at each other below a dome of glass. */
	Hull b; b.levels = {{.20, -.34, -4.16, .74, .36}, {.34, -.10, -4.40, .86, .50}, {.66, -.05, -4.45, .89, .55}, {.90, -.14, -4.36, .87, .54}}; b.Skin(s, [](double z) { return z < .34 ? Night : Coat; });
	Hull g; g.levels = {{.88, -.20, -4.30, .85, .52}, {1.20, -.42, -4.08, .80, .52}, {1.45, -.78, -3.72, .70, .50}}; g.Top(.28, .56, 7, 1.4); g.Skin(s, [](double z) { return z > 1.58 ? Pale : Glass; });
	for (double k : {1.0, -1.0}) {
		for (double x : {FRONT, BACK}) { b.Arch(s, k, x, R, R + .05, Pale); }
		for (double x : {-1.45, -3.05}) { const V3 foot = g.P(g.OnSide(x, .92), .92, k), mid = g.P(g.OnSide(x, 1.22), 1.22, k), top = g.P(g.OnSide(x, 1.60), 1.60, k); const V3 rib[] = {foot, mid, top}; s.Tube(rib, .028, .024, 9, Pale); }
		b.Side(s, k, -2.9, -1.6, .44, .84, .06, .008, Coat.Times(.88)); b.Side(s, k, -2.32, -2.18, .70, .74, .02, .016, Light);
	}
	b.Band(s, .86, .90, .016, Pale); b.End(s, false, -.92, .92, .66, .70, .02, .016, Light); b.End(s, true, -.92, .92, .66, .70, .02, .016, Red);
	/* A ring on the roof that sees all around. */
	s.Lathe({-2.25, 0, 1.70}, {{.16, 0}, {.16, .06}, {.20, .07}, {.20, .13}, {.15, .16}, {0, .17}}, 24, Black); s.Lathe({-2.25, 0, 1.79}, {{.202, 0}, {.206, .01}, {.202, .02}}, 24, Light);
	PlateNumber(s, {-.05, 0, .46}, false); PlateNumber(s, {-4.44, 0, .46}, true);
}

/* ---- The toy world. ---- */

void Tin(Shape &s)
{
	/* A ladybird of tin with a key in its back. */
	const Paint milk = Made(Surface::Metal, 0xFBF3E2, .3), gold = Made(Surface::Metal, 0xE9B44A, .28);
	Hull b; b.levels = {{.26, -.70, -4.20, .60, .45}, {.42, -.42, -4.42, .80, .62}, {.74, -.46, -4.44, .84, .66}, {1.02, -.72, -4.26, .78, .62}}; b.Top(.58, .60, 10, 1.6); b.Skin(s, [&](double z) { return z < .42 ? Black : Coat; });
	/* The head, with eyes for lamps and feelers. */
	s.Blob({-.55, 0, .74}, {.46, .56, .44}, 24, Black); for (double k : {1.0, -1.0}) { s.Blob({-.20, k * .28, .86}, {.12, .17, .17}, 18, milk); RoundLamp(s, {-.09, k * .28, .80}, .09, .05, Black, Light); const V3 feeler[] = {{-.48, k * .20, 1.10}, {-.34, k * .30, 1.38}, {-.14, k * .38, 1.46}}; s.Tube(feeler, .022, .016, 7, Black); s.Blob({-.12, k * .385, 1.47}, {.055, .055, .055}, 12, gold); }
	const Painting p = PaintingOn(b); for (const V3 &d : {V3{-1.75, .72, .15}, V3{-2.55, .92, .19}, V3{-3.30, .66, .16}, V3{-3.72, 1.00, .13}}) p.Spot(s, {d.x, d.y, 0}, d.z, d.z, Black);
	for (double k : {1.0, -1.0}) { b.Window(s, k, -2.30, -1.55, 1.10, 1.36, .10, Chrome); b.Window(s, k, -3.10, -2.42, 1.10, 1.36, .10, Chrome); for (double x : {FRONT, BACK}) Fender(s, {x, k * .74, R}, .43, .26, .10, Pi - .10, Black); RoundLamp(s, {-4.36, k * .52, .66}, .06, .06, gold, Red, true); }
	b.Band(s, .425, .46, .014, gold); s.Box({-3.5, -.012, 1.56}, {-1.5, .012, 1.612}, Black, .0);
	b.EndWindow(s, false, -.46, .46, 1.12, 1.40, .09, Chrome); b.EndWindow(s, true, -.38, .38, 1.12, 1.36, .09, Chrome);
	/* The key. */
	s.Bar({-3.05, 0, 1.52}, {-3.05, 0, 1.92}, .05, .05, 14, gold); for (double k : {1.0, -1.0}) { std::vector<V3> ring; for (int i = 0; i <= 24; i++) { const double a = 2 * Pi * i / 24; ring.push_back({-3.05, k * .20 + .17 * std::cos(a), 2.06 + .15 * std::sin(a)}); } s.Tube(ring, .038, .038, 9, gold); }
}

void Bricks(Shape &s)
{
	/* A lorry of building bricks, with a load of its own. */
	auto brick = [&](V3 a, V3 q, const Paint &p) { s.Box(a, q, p, .02); const int nx = std::max(1, static_cast<int>(std::lround((q.x - a.x) / .32))), ny = std::max(1, static_cast<int>(std::lround((q.y - a.y) / .32))); for (int i = 0; i < nx; i++) for (int k = 0; k < ny; k++) { const V3 foot{a.x + (i + .5) * (q.x - a.x) / nx, a.y + (k + .5) * (q.y - a.y) / ny, q.z - .005}; s.Lathe(foot, {{.095, 0}, {.095, .06}, {.085, .07}, {0, .07}}, 16, p); } };
	const Paint grey = Made(Surface::Plain, 0x8E979E, .4), white = Made(Surface::Plain, 0xFBF8F0, .4);
	s.Box({-4.46, -.62, .30}, {-.08, .62, .50}, grey, .02);
	brick({-.86 + .02, -.80, .50}, {-.04, .80, .92}, Coat); brick({-2.02, -.80, .50}, {-.86, .80, .92}, Coat.Times(.92));
	for (double k : {1.0, -1.0}) { for (double x : {-.96, -1.94}) s.Box({x - .06, k * .74 - .06, .92}, {x + .06, k * .74 + .06, 1.50}, white, .015); s.Box({-1.88, k * .74 - .02, .94}, {-1.02, k * .74 + .02, 1.48}, Glass, .004); RoundLamp(s, {-.05, k * .60, .68}, .12, .05, white, Light); RoundLamp(s, {-4.45, k * .62, .66}, .07, .04, white, Red, true); }
	s.Box({-.94, -.68, .94}, {-.90, .68, 1.48}, Glass, .004); s.Box({-2.0, -.68, .94}, {-1.96, .68, 1.48}, Glass, .004); brick({-2.06, -.82, 1.50}, {-.82, .82, 1.70}, white);
	Person(s, {-1.55, .30, .78}, ToyPaint(1), ToyPaint(3), true);
	s.Box({-.045, -.34, .56}, {-.01, .34, .80}, grey.Times(.6), .01); for (int i = 0; i < 4; i++) s.Box({-.012, -.30 + i * .17, .59}, {.0, -.21 + i * .17, .77}, white, .003);
	brick({-4.46, -.80, .50}, {-2.12, .80, .74}, ToyPaint(6)); for (double k : {1.0, -1.0}) s.Box({-4.46, k * .80 - (k > 0 ? .08 : 0), .74}, {-2.12, k * .80 + (k > 0 ? 0 : .08), .94}, Coat, .015);
	brick({-2.80, -.64, .82}, {-2.20, .0, 1.20}, ToyPaint(1)); brick({-2.80, .06, .82}, {-2.20, .66, 1.20}, ToyPaint(3)); brick({-3.55, -.40, .82}, {-2.90, .40, 1.20}, ToyPaint(0)); brick({-4.28, -.66, .82}, {-3.66, .0, 1.20}, ToyPaint(4)); brick({-4.28, .06, .82}, {-3.66, .66, 1.20}, ToyPaint(5)); brick({-2.90, -.34, 1.28}, {-2.28, .34, 1.66}, ToyPaint(2));
	PlateNumber(s, {.0, 0, .40}, false); PlateNumber(s, {-4.47, 0, .42}, true);
}

void Bubble(Shape &s)
{
	/* A sweet on wheels: its wrapper is twisted at the back, and the driver sits below glass. */
	const Paint milk = Made(Surface::Plain, 0xFFFBF0, .4);
	Loft(s, {{-3.80, .78, .20, .18, .18}, {-3.55, .78, .52, .38, .34}, {-2.90, .80, .80, .52, .48}, {-1.90, .80, .86, .54, .50}, {-.85, .78, .80, .50, .46}, {-.30, .74, .52, .36, .34}, {-.08, .72, .16, .14, .14}}, 32, [&](V3 at) { return static_cast<int>(std::floor((std::atan2((at.z - .78) * 1.6, at.y) / Pi + 1) * 8)) % 2 ? milk : Coat; });
	/* The end of the wrapper. */
	constexpr int FOLDS = 16; for (int i = 0; i < FOLDS; i++) { const double a = 2 * Pi * i / FOLDS, b = 2 * Pi * (i + 1) / FOLDS, m = (a + b) / 2; auto on = [&](double t, double x, double q) { return V3{x, q * std::cos(t), .78 + q * .92 * std::sin(t)}; }; const V3 p0 = on(a, -3.74, .17), p1 = on(b, -3.74, .17), q0 = on(a, -4.44, .56), q1 = on(b, -4.44, .56), q = on(m, -4.30, .46); const Paint &p = i % 2 ? milk : Coat; for (const auto &[u, v, w] : {std::tuple{p0, p1, q}, {p0, q, q0}, {p1, q1, q}}) { s.Tri(u, v, w, p); const V3 in{.006, 0, 0}; s.Tri(u + in, w + in, v + in, p); } }
	s.Lathe({-1.85, 0, 1.22}, {{.66, 0}, {.68, .05}, {.64, .08}}, 30, Chrome); s.Lathe({-1.85, 0, 1.28}, {{.62, 0}, {.60, .20}, {.50, .40}, {.32, .54}, {.12, .60}, {0, .61}}, 30, Glass);
	s.Blob({-1.85, 0, 1.95}, {.07, .07, .07}, 14, ToyPaint(0));
	for (double k : {1.0, -1.0}) { RoundLamp(s, {-.26, k * .40, .86}, .13, .16, Chrome, Light); RoundLamp(s, {-3.52, k * .40, .92}, .07, .08, Chrome, Red, true); for (double x : {FRONT, BACK + .02}) { Fender(s, {x, k * .74, R}, .42, .22, .05, Pi - .05, Coat.Times(.85)); s.Bar({x, k * .40, R}, {x, k * .74, R}, .05, .05, 10, Chrome); } ToyButton(s, AlongY(s.at.Moved({-1.85, k * .885, .82})), .15, ToyPaint(k > 0 ? 3 : 3), 18); }
	const V3 bar[] = {{-.12, -.62, .40}, {.0, -.30, .40}, {.0, .30, .40}, {-.12, .62, .40}}; s.Tube(bar, .035, .035, 10, Chrome); PlateNumber(s, {.03, 0, .40}, false);
}

/** Wheel of a car, as the others 1 m high and .24 m wide. */
void WheelCar(Shape &s)
{
	const Placed placed(s, AlongY(s.at));
	s.Lathe({0, 0, 0}, {{.36, -.10}, {.38, -.118}, {.46, -.12}, {.49, -.10}, {.5, -.07}, {.5, .07}, {.49, .10}, {.46, .12}, {.38, .118}, {.36, .10}, {.355, .0}, {.36, -.10}}, 40, Rubber);
	s.Lathe({0, 0, 0}, {{0, -.03}, {.35, -.03}, {.35, .03}, {0, .03}}, 32, Night);
	for (double k : {1.0, -1.0}) {
		s.Lathe({0, 0, k > 0 ? .085 : -.112}, {{.33, 0}, {.375, .0}, {.375, .027}, {.33, .027}, {.33, 0}}, 36, Silver);
		for (int i = 0; i < 5; i++) for (double e : {-.13, .13}) { const double a = 2 * Pi * i / 5 + e; s.Beam({.06 * std::cos(a), .06 * std::sin(a), k * .095}, {.35 * std::cos(a + e * .3), .35 * std::sin(a + e * .3), k * .100}, {0, 0, 1}, .028, .045, Silver, .008); }
		s.Bar({0, 0, k * .07}, {0, 0, k * .112}, .085, .075, 18, Silver); s.Bar({0, 0, k * .11}, {0, 0, k * .118}, .035, .03, 12, Chrome);
	}
}

} // namespace

void MakeRoadCar(Shape &s, int i)
{
	switch (i) {
		case piece::WHEEL_CAR: WheelCar(s); break;
		case piece::CAR_TOURER: Tourer(s); break;
		case piece::CAR_SALOON: Saloon(s); break;
		case piece::CAR_ROUND: Round(s); break;
		case piece::CAR_WAGON: Wagon(s); break;
		case piece::CAR_FINS: Fins(s); break;
		case piece::CAR_VAN: Van(s); break;
		case piece::CAR_BOXY: Boxy(s); break;
		case piece::CAR_TALL: Tall(s); break;
		case piece::CAR_PARCEL: ParcelCar(s); break;
		case piece::CAR_CITY: City(s); break;
		case piece::CAR_POD: Pod(s); break;
		case piece::CAR_TIN: Tin(s); break;
		case piece::CAR_BRICKS: Bricks(s); break;
		case piece::CAR_BUBBLE: Bubble(s); break;
		default: Modern(s); break;
	}
}

} // namespace rv::art
