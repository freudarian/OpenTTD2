// Riverfold: trains after those of the first lists, from the Primrose to the Quick stable. x points forward, y to the left, and z = 0 is the top of the rails.
#include "sleek.h"

namespace rv::art {

namespace {

using namespace sleek;
using namespace railyard;
const Paint Boxes = Grey.Times(.8), Tin = Made(Surface::Metal, 0xC4C9CC, .30), Safe = Made(Surface::Plain, 0xE8802E, .5), Leaf = Made(Surface::Plain, 0x6E9A4A, .5), Gold = Made(Surface::Plain, 0xF2C230, .5);

/** Buffers at the back only, for what has a nose in front. */
void BackEnds(Shape &s, double end, double beam)
{
	Shape both; Ends(both, end, beam, false);
	for (Triangle t : both.triangles) if (t.p[0].x < 0) { for (int i = 0; i < 3; i++) { t.p[i] = s.at.At(t.p[i]); t.n[i] = s.at.Way(t.n[i]); } s.triangles.push_back(t); }
}
/** Flower that looks at you from a side, with round petals. */
void Flower(Shape &s, Painting side, double x, double z, double r, int petals, double slim, const Paint &paint, const Paint &heart)
{
	for (int i = 0; i < petals; i++) { const double t = Pi / 2 + 2 * Pi * i / petals; side.Spot(s, {x + r * .56 * std::cos(t), z + r * .56 * std::sin(t), 0}, r * .46, r * .46 * slim, paint, t, 14); }
	side.lift += .006; side.Spot(s, {x, z, 0}, r * .24, r * .24, heart, 0, 12);
}
/** Places on a round body, for painting. */
Painting PaintingOver(const Fuselage &f)
{
	Painting p; p.step = .25; p.lift = .014;
	p.on = [&f](double x, double z, double k, V3 *out) { const double a = f.AngleAt(x, z), b = k > 0 ? a : Pi - a; *out = f.Out(x, b); return f.P(x, b); };
	return p;
}
/** Two panes of a windscreen with a dark band around them, or one. */
void Screen(Shape &s, const Hull &b, bool back, double half, double z0, double z1, bool two)
{
	b.End(s, back, -half, half, z0, z1, .14, .012, Coal);
	if (two) for (double k : {-1.0, 1.0}) b.End(s, back, k > 0 ? .04 : -half + .09, k > 0 ? half - .09 : -.04, z0 + .09, z1 - .09, .08, .022, Glass);
	else b.End(s, back, -half + .09, half - .09, z0 + .09, z1 - .09, .10, .022, Glass);
}
/** Flat lamps, white outside and red inside. */
void FlatLamps(Shape &s, const Hull &b, bool back, double u0, double u1, double z0, double z1)
{
	const double m = u0 + (u1 - u0) * .42, e = .03;
	for (double k : {-1.0, 1.0}) {
		auto end = [&](double a, double c, double lo, double hi, double lift, const Paint &p) { b.End(s, back, k > 0 ? a : -c, k > 0 ? c : -a, lo, hi, .03, lift, p); };
		end(u0, u1, z0, z1, .014, Coal); end(m + e, u1 - e, z0 + e, z1 - e, .024, Light); end(u0 + e, m - e * .3, z0 + e, z1 - e, .024, Red);
	}
}
/** Double door of a coach in the side of a hull. */
void Leaves(Shape &s, const Hull &b, double k, double x, double wide, double low, double high, const Paint &paint)
{
	const double h = wide / 2;
	b.Side(s, k, x - h - .05, x + h + .05, low - .03, low + high + .05, .06, .010, Night);
	for (double e : {-1.0, 1.0}) { const double c = x + e * h / 2; b.Side(s, k, c - h / 2 + .015, c + h / 2 - .015, low, low + high, .05, .022, paint); b.Side(s, k, c - h / 2 + .12, c + h / 2 - .12, low + high * .44, low + high * .92, .08, .029, Glass); }
	b.Side(s, k, x + h + .10, x + h + .20, low + .74, low + .84, .048, .024, Light);
	s.Box({x - h, k * 1.24 - .14, .80}, {x + h, k * 1.24 + .14, .84}, Grey, .01);
}
/** Boxes with machines below a coach. */
void Machines(Shape &s, std::initializer_list<double> xs) { for (double k : {-1.0, 1.0}) for (double x : xs) { s.Box({x - .85, k * .86 - .36, .42}, {x + .85, k * .86 + .36, .94}, Boxes, .04); for (int i = 0; i < 7; i++) s.Box({x - .7 + i * .2, k * 1.225 - .01, .50}, {x - .6 + i * .2, k * 1.225 + .01, .84}, Coal, .003); } }
/** Passage and red lamps at the back of a coach with a cab. */
void CoachBack(Shape &s, double x, const Paint &door) { const Placed turned(s, s.at.Turned(Pi)); Passage(s, x, door); for (double y : {-1.04, 1.04}) RoundLamp(s, {x + .05, y, 1.45}, .08, .10, Chrome, Red); }

void Primrose(Shape &s)
{
	/* Coach of the eighties with a flat face in the second colour. Two of them are a train. */
	constexpr double BEAM = 9.47, LOW = .98;
	Below(s, 9.3, 1.12, 0, 0, Black); Ends(s, 9.9, BEAM, false);
	Hull b; b.levels = {{LOW, 9.28, -9.42, 1.38, .22}, {1.12, 9.38, -9.42, 1.44, .22}, {2.14, 9.40, -9.42, 1.45, .22}, {3.26, 9.10, -9.42, 1.42, .22}}; b.Top(.44, .74, 8, .5);
	b.Skin(s, [](double z) { return z > 3.30 ? Silver : z < 1.14 ? Boxes : Livery; });
	for (double k : {-1.0, 1.0}) {
		b.Side(s, k, -9.2, 9.15, 1.22, 1.34, .01, .008, Ivory); b.Side(s, k, -9.2, 9.0, 3.06, 3.18, .01, .008, Ivory);
		/* Windows in groups, each with a pane that opens. */
		for (double x0 : {-7.05, 0.0, 7.05}) { const int n = x0 == 0 ? 5 : 2; const double w = 1.50, m = x0 > 0 ? x0 - .15 : x0; for (int i = 0; i < n; i++) { const double x = m + (i - (n - 1) / 2.0) * w; b.Window(s, k, x - .64, x + .64, 2.06, 2.92, .12, Chrome); b.Side(s, k, x - .62, x + .62, 2.64, 2.67, 0, .034, Chrome); } }
		for (double x : {-4.45, 4.45}) Leaves(s, b, k, x, 1.20, 1.18, 1.86, Ivory);
		CabDoor(s, b, k, 8.62, 1.24, 3.06, Ivory, Coal);
		if (k < 0) continue; // Paint is on both sides at once.
		Painting side = PaintingOn(b); side.lift = .012; for (int i = 0; i < 5; i++) Flower(s, side, -2.4 + i * 1.2, 1.66 + (i % 2 ? .05 : -.04), .22 - (i % 2) * .05, 5, .95, Ivory, Gold);
	}
	b.End(s, false, -1.40, 1.40, 1.16, 3.24, .06, .008, Ivory);
	Screen(s, b, false, 1.28, 2.18, 3.02, true); Board(s, b, false, .50, 3.06, 3.20, Amber, Coal); FlatLamps(s, b, false, .66, 1.24, 1.42, 1.66);
	b.End(s, false, -1.36, 1.36, 1.86, 1.96, .01, .014, Livery);
	Wiper(s, b, .30, 2.24, .30, .46); Wiper(s, b, -.66, 2.24, .30, .46); Plough(s, 9.52, Coal); CoachBack(s, 9.42, Livery.Times(.9));
	RoofLine(s, -2.0, 1.2, 3.66); for (double x : {-6.8, 3.6, 6.6}) Cooler(s, x, 3.72, 1.1, .56, Silver.Times(.88)); Horns(s, {8.1, .3, 3.80}); Machines(s, {-3.0, 0.0, 3.0});
}

void Foxglove(Shape &s)
{
	/* Smooth sides with fine ribs, and a front that leans back above a belt. */
	constexpr double BEAM = 9.17, LOW = .96;
	Below(s, BEAM - .1, 1.12, 2.7, .42, Boxes); Ends(s, 9.6, BEAM, false); Plough(s, 9.22, Coal);
	Hull b; b.levels = {Both(LOW, 9.02, 1.40, .30), Both(1.14, 9.10, 1.45, .32), Both(1.95, 9.10, 1.45, .34), Both(2.12, 9.00, 1.45, .34), Both(3.28, 8.22, 1.42, .34)}; b.Top(.38, .58, 7, 1.2);
	b.Skin(s, [](double z) { return z > 3.32 ? Silver : z < 1.16 ? Boxes : Livery; });
	for (double k : {-1.0, 1.0}) {
		for (int i = 0; i < 9; i++) b.Side(s, k, -6.3, 6.3, 2.30 + i * .105, 2.345 + i * .105, .01, .022, Livery.Times(i % 2 ? .82 : 1.12));
		b.Side(s, k, -8.9, 8.9, 1.22, 1.44, .02, .010, Ivory); b.Side(s, k, -6.3, 6.3, 3.24, 3.28, .01, .014, Ivory);
		for (double x : {-7.35, 7.35}) { CabDoor(s, b, k, x, 1.24, 3.14, Livery, Coal); const double w = x + (x > 0 ? .68 : -.68); b.Side(s, k, w - .26, w + .24, 2.38, 3.00, .10, .014, Coal); b.Side(s, k, w - .22, w + .20, 2.42, 2.96, .07, .022, Glass); }
		/* A stem of foxglove that lies along the side, with its bells below it. */
		if (k < 0) continue;
		Painting side = PaintingOn(b); side.lift = .014; const V3 stem[] = {{5.6, 1.60, .018}, {2.5, 1.98, .024}, {-1.6, 2.16, .016}, {-4.9, 2.12, .006}}; side.Line(s, stem, Leaf);
		for (int i = 0; i < 9; i++) { const double x = 4.3 - i * .95, z = i < 2 ? 1.72 + i * .12 : 1.93 + std::min(i - 2, 3) * .06, q = .40 - i * .026; const V3 bell[] = {{x, z - .02, q * .10}, {x - q * .25, z - q * .42, q * .26}, {x - q * .42, z - q * .85, q * .30}, {x - q * .50, z - q * 1.05, q * .42}}; if (z - q * 1.05 > 1.46) side.Line(s, bell, Ivory); }
		const V3 leaf[] = {{5.9, 1.56, .01}, {5.3, 1.60, .10}, {4.7, 1.56, .01}}; side.Line(s, leaf, Leaf);
	}
	for (bool back : {false, true}) { b.End(s, back, -1.40, 1.40, 1.18, 1.96, .05, .009, Ivory); Screen(s, b, back, 1.30, 2.14, 3.16, false); FlatLamps(s, b, back, .60, 1.26, 1.40, 1.62); b.End(s, back, -.36, .36, 1.40, 1.64, .04, .016, Livery); }
	Wiper(s, b, .15, 2.20, .34, .56); { const Placed turned(s, s.at.Turned(Pi)); Wiper(s, b, .15, 2.20, .34, .56); Horns(s, {7.2, .5, 3.68}); } Horns(s, {7.2, .5, 3.68});
	RoofLine(s, -4.0, 4.0, 3.62); for (double x : {-2.7, 0.0, 2.7}) for (double y : {-.72, .72}) { s.Box({x - 1.0, y - .34, 3.54}, {x + 1.0, y + .34, 3.74}, Silver.Times(.85), .05); Fan(s, x, y, 3.74, .24); }
}

/** What the Gentian and its coaches share: dark below, a skirt between the wheels, one long band of glass. */
Fuselage Arrow(double nose) { return Smooth(19.8, .52, 3.86, 1.455, nose, .60, .62, 3.0); }
void ArrowSide(Shape &s, const Fuselage &f, double x0, double x1)
{
	for (double x : {-6.6, 6.6}) { const double a0 = f.AngleAt(0, .62), a1 = f.AngleAt(0, 1.06); f.Patch(s, x - 1.7, a0, x + 1.7, a0, x + 1.55, a1, x - 1.55, a1, .010, Night); }
	sleek::Band(s, f, f.from + .02, x1 + .6, 1.22, 1.50, .010, Livery); sleek::Band(s, f, f.from + .02, x1 + .6, 1.58, 1.64, .010, Livery);
	Row(s, f, x0, x1, 2.06, 2.84, 1.32, .50, Coal, Coal.Times(1.6));
}

void Gentian(Shape &s)
{
	const Fuselage f = Arrow(6.2);
	f.Skin(s, {f.AngleAt(0, 1.04), f.AngleAt(0, 3.30)}, [](int part, double) { return part == 0 ? Boxes : part == 1 ? Ivory : Livery; });
	EndWall(s, f, f.from, true, Livery, 0); BackEnds(s, 9.9, 9.47);
	ArrowSide(s, f, -7.5, 2.9); Sweep(s, f, 3.5, 7.0, 1.22, 1.50, 1.30, 1.95, .011, Livery); Sweep(s, f, 2.9, 5.1, 2.06, 2.84, 2.36, 2.66, .009, Coal);
	f.Cockpit(s, 5.9, 1.75, Coal); NoseLamps(s, f, 8.55, -.02, .95, .12); SideDoor(s, f, 3.55, 1.20, .72, 1.86, Ivory); SideDoor(s, f, -8.45, 1.20, .90, 1.90, Ivory);
	const Painting side = PaintingOver(f); for (int i = 0; i < 3; i++) Flower(s, side, 1.2 - i * 1.15, 1.84 - (i % 2) * .02, .17 - i * .015, 5, .80, Livery, Gold);
	RoofLine(s, -4.2, -.6, 3.82); for (double x : {1.4}) Cooler(s, x, 3.82, 1.3, .62, Livery.Times(.85));
	{ Hull plate; plate.levels = {{.30, 8.6, 7.4, .78, .55}, {.66, 8.9, 7.4, .86, .60}}; plate.Top(.05, .05, 2); plate.Skin(s, [](double) { return Coal; }); }
}

void ArrowCoach(Shape &s)
{
	const Fuselage f = Arrow(0);
	f.Skin(s, {f.AngleAt(0, 1.04), f.AngleAt(0, 3.30)}, [](int part, double) { return part == 0 ? Boxes : part == 1 ? Ivory : Livery; });
	EndWall(s, f, f.from, true, Livery, 0); EndWall(s, f, f.cut, true, Livery, 0); Ends(s, 9.9, 9.47, false);
	ArrowSide(s, f, -7.5, 7.5); for (double x : {-8.4, 8.4}) SideDoor(s, f, x, 1.20, 1.0, 1.90, Ivory);
	for (double x : {-5.6, 5.6}) Cooler(s, x, 3.82, 1.5, .62, Livery.Times(.85)); Tails(s, 9.81, .98, 1.40);
}

void Edelweiss(Shape &s)
{
	/* Tall and square, on twelve wheels. */
	constexpr double BEAM = 9.57, LOW = .98;
	Below(s, BEAM - .1, 1.14, 2.9, .38, Coal); Ends(s, 10.0, BEAM, true); Plough(s, 9.62, Signal);
	Hull b; b.levels = {Both(LOW, 9.46, 1.42, .12), Both(1.10, 9.50, 1.45, .12), Both(2.24, 9.50, 1.45, .12), Both(3.52, 9.14, 1.44, .12)}; b.Top(.30, .34, 5, .9);
	b.Skin(s, [](double z) { return z > 3.56 ? Grey.Times(1.15) : z < 1.12 ? Coal : Livery; });
	for (double k : {-1.0, 1.0}) {
		/* Mountains along the foot, and large openings for air above. */
		if (k > 0) for (int i = 0; i < 11; i++) { const double x = -6.6 + i * 1.32, h = .42 + .22 * std::sin(i * 2.1); Painting side = PaintingOn(b); side.lift = .010; const V3 top[] = {{x - .80, 1.16, 0}, {x + .80, 1.16, 0}, {x + .06, 1.16 + h, 0}}; side.Patch(s, {x, 1.16 + h * .3, 0}, top, Ivory); }
		for (int i = 0; i < 4; i++) { const double x = -4.95 + i * 3.3; Vent(s, b, k, x - 1.35, x + 1.35, 2.36, 3.34, Silver); }
		for (double x : {-3.3, 0.0, 3.3}) b.Side(s, k, x - .10, x + .10, 2.30, 3.40, .02, .020, Livery.Times(.85));
		for (double x : {-7.55, 7.55}) CabDoor(s, b, k, x, 1.24, 3.30, Livery, Coal);
		for (double x : {-8.55, 8.55}) { b.Side(s, k, x - .38, x + .38, 2.44, 3.22, .06, .014, Coal); b.Side(s, k, x - .33, x + .33, 2.49, 3.17, .04, .022, Glass); }
		if (k < 0) continue;
		Painting side = PaintingOn(b); side.lift = .020; for (double x : {-3.3, 0.0, 3.3}) { Flower(s, side, x, 1.98, x == 0 ? .30 : .22, 8, .42, Ivory, Gold); }
	}
	for (bool back : {false, true}) { b.End(s, back, -1.34, 1.34, 1.18, 2.20, .03, .009, Ivory); b.End(s, back, -1.34, 1.34, 1.70, 1.84, .01, .014, Livery); Screen(s, b, back, 1.34, 2.30, 3.38, true); FlatLamps(s, b, back, .62, 1.28, 1.40, 1.66); { const V3 at = b.P(back ? 5 : 0, 3.62, 1); for (double y : {-.14, .14}) RoundLamp(s, at + V3{back ? -.10 : .10, y, .10}, .10, .22, Coal, Light, back); } }
	for (double e : {0.0, Pi}) { const Placed turned(s, s.at.Turned(e)); Wiper(s, b, .25, 2.38, .32, .56); Wiper(s, b, -.80, 2.38, .32, .56); Horns(s, {7.9, .55, 3.92}); }
	RoofLine(s, -4.9, 4.9, 3.82); RoofPath(s, 4.6, 1.02, 3.84); for (double x : {-3.4, -1.1, 1.1, 3.4}) Fan(s, x, .52, 3.86, .28);
}

void Clover(Shape &s)
{
	/* Two of them are a train. Its hydrogen lies on the roof, and bubbles rise along its side. */
	constexpr double BEAM = 9.47, LOW = .94;
	Below(s, 9.3, 1.12, 0, 0, Black); Ends(s, 9.9, BEAM, false);
	Hull b; b.levels = {{LOW, 9.10, -9.40, 1.38, .46}, {1.10, 9.30, -9.42, 1.44, .52}, {1.80, 9.42, -9.42, 1.45, .56}, {2.10, 9.36, -9.42, 1.45, .58}, {3.20, 8.52, -9.42, 1.42, .58}}; b.Top(.40, .74, 8, 1.1);
	b.Skin(s, [](double z) { return z > 3.24 ? Silver : z < 1.12 ? Boxes : Ivory; });
	Random r(9768);
	for (double k : {-1.0, 1.0}) {
		b.Side(s, k, -8.1, 8.0, 2.10, 2.98, .18, .010, Coal);
		for (int i = 0; i < 10; i++) { const double x = -7.2 + i * 1.6; if (std::abs(std::abs(x) - 3.0) < 1.0) continue; b.Side(s, k, x - .70, x + .70, 2.17, 2.91, .12, .018, Glass); }
		for (double x : {-3.0, 3.0}) Leaves(s, b, k, x, 1.30, 1.17, 1.88, Livery);
		b.Side(s, k, -9.2, 8.6, 1.16, 1.24, .01, .010, Livery);
	}
	{ /* The same bubbles on both sides, many behind and few in front. */ Painting side = PaintingOn(b); side.lift = .012; for (int i = 0; i < 46; i++) { const double t = r.Unit(), x = -8.9 + 16.6 * t * t, q = r.In(.03, .15) * (1.1 - t * .6), z = r.In(1.28 + q, 2.02 - q); if (std::abs(std::abs(x) - 3.0) < .72 + q + .2) continue; side.lift = .011 + i * .0006; side.Spot(s, {x, z, 0}, q, q, i % 4 == 0 ? Livery.Times(.8) : Livery, 0, 16); }
		side.lift = .044; const V3 stem[] = {{6.0, 1.30, .012}, {6.05, 1.45, .014}, {6.0, 1.62, .016}}; side.Line(s, stem, Leaf); for (int i = 0; i < 4; i++) { const double t = Pi / 4 + i * Pi / 2; for (double e : {-.32, .32}) side.Spot(s, {6.0 + .155 * std::cos(t + e), 1.70 + .155 * std::sin(t + e), 0}, .085, .085, Leaf, 0, 14); } }
	b.End(s, false, -1.38, 1.38, 1.14, 1.98, .06, .009, Livery); Screen(s, b, false, 1.32, 2.06, 3.08, false); Board(s, b, false, .46, 3.10, 3.24, Amber, Coal); FlatLamps(s, b, false, .62, 1.24, 1.42, 1.62); Wiper(s, b, .10, 2.12, .34, .55); CoachBack(s, 9.42, Livery.Times(.9));
	for (double y : {-.46, .46}) for (double x : {-6.9, -2.9, 1.1}) { const Placed along(s, AlongX(s.at.Moved({x, y, 3.90}))); s.Lathe({0, 0, 0}, {{0, 0}, {.20, .04}, {.34, .18}, {.38, .36}, {.38, 3.24}, {.34, 3.42}, {.20, 3.56}, {0, 3.60}}, 24, White); for (double z : {.7, 2.8}) s.Lathe({0, 0, z}, {{.379, 0}, {.395, .01}, {.395, .11}, {.379, .12}}, 24, Livery); }
	for (double y : {-.90, .90}) s.Box({-7.1, y - .03, 3.52}, {4.9, y + .03, 3.98}, Silver, .02); Cooler(s, 6.3, 3.66, 1.0, .60, Silver.Times(.88)); Machines(s, {-3.0, 0.0, 3.0});
}

void Aspen(Shape &s)
{
	/* A cab at each end, an engine room in the middle, and round tanks that show between them. */
	constexpr double BEAM = 9.57, LOW = .98;
	Below(s, BEAM - .1, 1.14, 2.8, .40, Coal); Ends(s, 10.0, BEAM, false); Plough(s, 9.62, Coal);
	s.Box({-9.2, -1.40, 1.10}, {9.2, 1.40, 1.32}, Livery.Times(.85), .03); for (double k : {-1.0, 1.0}) s.Box({-6.3, std::min(k * 1.39, k * 1.43), 1.14}, {6.3, std::max(k * 1.39, k * 1.43), 1.28}, Ivory, .006);
	Hull m; m.levels = {Both(1.30, 1.55, 1.44, .14), Both(3.30, 1.55, 1.42, .14)}; m.Top(.34, .50, 7, .2); m.Skin(s, [](double z) { return z > 3.34 ? Silver : Livery; });
	for (double k : {-1.0, 1.0}) { Vent(s, m, k, -1.25, 1.25, 2.52, 3.16, Silver); if (k < 0) continue; Painting side = PaintingOn(m); side.lift = .014; /* Leaves of an aspen that tremble in the wind. */ for (int i = 0; i < 5; i++) { const double x = -1.05 + i * .52, z = 1.80 + (i % 2 ? .28 : 0); side.lift = .014 + i * .001; side.Spot(s, {x, z, 0}, .17, .15, i % 2 ? Gold : Ivory, .3 * i, 14); const V3 stalk[] = {{x, z - .12, .010}, {x + .07, z - .32, .006}}; side.Line(s, stalk, Ivory); } }
	for (double e : {0.0, Pi}) {
		const Placed q(s, s.at.Turned(e));
		Hull c; c.levels = {{LOW, 9.38, 6.20, 1.42, .30}, {1.12, 9.48, 6.20, 1.45, .32}, {1.90, 9.48, 6.20, 1.45, .34}, {2.14, 9.36, 6.20, 1.45, .34}, {3.34, 8.58, 6.20, 1.42, .34}}; c.Top(.34, .54, 7, .9); c.Skin(s, [](double z) { return z > 3.38 ? Silver : z < 1.14 ? Boxes : Livery; });
		for (double k : {-1.0, 1.0}) { CabDoor(s, c, k, 7.05, 1.24, 3.16, Livery, Coal); c.Side(s, k, 7.55, 8.35, 2.38, 3.06, .10, .014, Coal); c.Side(s, k, 7.60, 8.28, 2.43, 3.01, .07, .022, Glass); c.Side(s, k, 6.25, 9.0, 1.18, 1.24, .01, .012, Ivory); }
		c.End(s, false, -1.40, 1.40, 1.18, 1.96, .05, .009, Ivory); Screen(s, c, false, 1.30, 2.16, 3.22, false); FlatLamps(s, c, false, .58, 1.26, 1.42, 1.64); Wiper(s, c, .15, 2.22, .34, .56); Horns(s, {7.4, .4, 3.72});
		/* Two large tanks beside each other, and two above them. */
		for (double y : {-.72, .72}) for (double z : {1.98, 3.06}) { const double r0 = z < 2.5 ? .66 : .46, yy = z < 2.5 ? y : y * .66; const Placed along(s, AlongX(s.at.Moved({1.66, yy, z}))); s.Lathe({0, 0, 0}, {{0, 0}, {r0 * .5, .06}, {r0 * .86, .22}, {r0, .46}, {r0, 3.94}, {r0 * .86, 4.18}, {r0 * .5, 4.34}, {0, 4.40}}, 32, White); for (double u : {.95, 3.3}) s.Lathe({0, 0, u}, {{r0 - .001, 0}, {r0 + .018, .01}, {r0 + .018, .15}, {r0 - .001, .16}}, 32, Livery); }
		for (double x : {2.62, 5.0}) { s.Box({x - .05, -1.36, 1.30}, {x + .05, 1.36, 1.50}, Coal, .015); for (double k : {-1.0, 1.0}) s.Bar({x, k * 1.40, 1.30}, {x, k * .95, 3.56}, .045, .040, 10, Silver); s.Bar({x, -.95, 3.56}, {x, .95, 3.56}, .040, .040, 10, Silver); }
		s.Bar({1.5, 0, 2.55}, {6.25, 0, 2.55}, .05, .05, 10, Copper);
	}
	for (double k : {-1.0, 1.0}) s.Bar({-6.2, k * .95, 3.58}, {6.2, k * .95, 3.58}, .03, .03, 8, Silver); for (double x : {-.7, .7}) Fan(s, x, 0, 3.66, .42);
}

/* ---- Wagons. ---- */

/** Plate on a side, from `in` inside of y to `out` outside. */
void Plate(Shape &s, double k, double y, double x0, double x1, double z0, double z1, double in, double out, const Paint &p, double bevel = .012) { s.Box({x0, std::min(k * (y - in), k * (y + out)), z0}, {x1, std::max(k * (y - in), k * (y + out)), z1}, p, bevel); }
/** Short frames above the wheels, for a body that carries itself. */
void Stubs(Shape &s, double pivot, double beam)
{
	for (double e : {-1.0, 1.0}) { const double a = e * (pivot - 1.5), b = e * (beam - .06); for (double k : {-1.0, 1.0}) s.Box({std::min(a, b), k * 1.0 - .09, 1.0}, {std::max(a, b), k * 1.0 + .09, 1.24}, Coal, .02); s.Box({e * pivot - .30, -1.12, .98}, {e * pivot + .30, 1.12, 1.20}, Coal, .02); s.Box({std::min(e * (beam - .2), b), -1.25, .98}, {std::max(e * (beam - .2), b), 1.25, 1.22}, Coal, .02); }
}
/** Mouth below a hopper, with a wheel that opens it. */
void Chute(Shape &s, double x, double wide, double top, const Paint &paint)
{
	Hull m; m.levels = {{.50, x + .34, x - .34, .44, .05}, {.62, x + .38, x - .38, .50, .05}, {top, x + wide, x - wide, 1.22, .08}}; m.Skin(s, [&](double) { return paint; }); s.Box({x - .42, -.52, .40}, {x + .42, .52, .54}, Coal, .02);
	for (double k : {-1.0, 1.0}) { const Placed w(s, AlongY(s.at.Moved({x, k * .60, .50}))); s.Lathe({0, 0, 0}, {{.09, -.015}, {.12, -.015}, {.12, .015}, {.09, .015}, {.09, -.015}}, 16, Safe); }
}

void QuickHopper(Shape &s)
{
	/* High, open above, and it opens below while it drives. */
	constexpr double END = 7.5, BEAM = 7.07, HX = 7.0, HY = 1.38, LOW = 2.24, TOP = 3.46;
	Ends(s, END, BEAM, false); Stubs(s, 5.0, BEAM); const Paint inside = Made(Surface::Metal, 0x75706A, .8), edge = Livery.Times(.82);
	s.Box({-HX + .05, -HY + .05, LOW - .06}, {HX - .05, HY - .05, LOW}, inside, .01);
	for (double k : {-1.0, 1.0}) {
		Plate(s, k, HY, -HX, HX, LOW - .08, TOP, .05, 0, Livery); Plate(s, k, HY, -HX + .05, HX - .05, LOW, TOP - .04, .080, -.052, inside, .004); Plate(s, k, HY, -HX - .03, HX + .03, TOP - .02, TOP + .09, .09, .05, Ivory, .03);
		/* Slanted lines, as of sand that slides, and a bow along the foot. */
		for (int i = 0; i < 9; i++) { const double x = -6.2 + i * 1.4; s.Beam({x, k * (HY + .002), LOW}, {x + .95, k * (HY + .002), TOP - .06}, {0, 1, 0}, .016, .30, i % 3 == 1 ? Livery.Times(.8) : Ivory, .003); }
		for (double x : {-HX + .05, HX - .05}) Plate(s, k, HY, x - .05, x + .05, LOW - .10, TOP, .02, .05, edge, .015);
		const V3 low[] = {{-5.0, k * 1.30, 1.34}, {5.0, k * 1.30, 1.34}}; s.Bar(low[0], low[1], .05, .05, 10, edge); Plate(s, k, 1.30, -5.0, 5.0, 1.34, LOW - .06, .05, 0, Livery.Times(.9));
		for (double e : {-1.0, 1.0}) s.Beam({e * 4.95, k * 1.275, 1.36}, {e * 6.9, k * 1.275, LOW - .10}, {0, 1, 0}, .05, .10, edge, .012);
	}
	for (double x : {-3.3, 0.0, 3.3}) Chute(s, x, 1.55, 1.36, Livery.Times(.75));
	for (double e : {0.0, Pi}) { const Placed q(s, s.at.Turned(e)); s.Box({HX - .05, -HY + .03, LOW - .08}, {HX, HY - .03, TOP}, Livery, .012); s.Box({HX - .075, -HY + .09, LOW}, {HX - .052, HY - .09, TOP - .04}, inside, .004); s.Box({HX - .08, -HY - .04, TOP - .021}, {HX + .05, HY + .04, TOP + .088}, Ivory, .03); s.Beam({5.0, 0, 1.36}, {6.95, 0, LOW - .10}, {0, 1, 0}, 2.5, .05, Livery.Times(.9), .008); Ladder(s, HX + .07, .62, 1.06, 1.3, TOP); Corner(s, BEAM); }
}

void QuickSilo(Shape &s)
{
	/* Smooth as a loaf of bread, with an ear of grain along its side. */
	constexpr double END = 8.0, BEAM = 7.57;
	Ends(s, END, BEAM, false); Stubs(s, 5.3, BEAM);
	Hull b; b.levels = {Both(1.52, 6.0, 1.20, .40), Both(1.90, 6.9, 1.40, .55), Both(2.30, 7.25, 1.46, .60), Both(2.60, 7.30, 1.46, .60)}; b.Top(1.18, 1.10, 14, 1.0); b.Skin(s, [](double z) { return z > 2.58 ? Ivory : Livery; }); b.Band(s, 2.54, 2.62, .016, Straw);
	Painting side = PaintingOn(b); side.lift = .016; const V3 stem[] = {{-5.6, 1.94, .018}, {-1.0, 2.12, .020}, {3.0, 2.18, .016}, {5.2, 2.16, .008}}; side.Line(s, stem, Straw);
	for (int i = 0; i < 13; i++) { const double x = .1 + i * .42, z = 2.15 + .02 * std::sin(i * .4); for (double e : {-1.0, 1.0}) side.Spot(s, {x + (e > 0 ? .12 : 0), z + e * .10, 0}, .20, .072, i % 2 ? Straw : Straw.Times(.88), e * .5, 12); } for (double e : {-1.0, 0.0, 1.0}) { const V3 beard[] = {{5.3, 2.16 + e * .05, .012}, {6.3, 2.18 + e * .16, .003}}; side.Line(s, beard, Straw); }
	for (double x : {-3.9, 0.0, 3.9}) Chute(s, x, 1.75, 1.56, Livery.Times(.8));
	s.Box({-6.0, -.28, 3.70}, {6.0, .28, 3.80}, Silver, .02); for (int i = 0; i < 5; i++) { const double x = -4.6 + i * 2.3; s.Lathe({x, 0, 3.80}, {{.42, 0}, {.42, .05}, {.30, .11}, {0, .13}}, 24, Tin); s.Box({x - .46, -.05, 3.86}, {x + .46, .05, 3.95}, Grey, .01); }
	for (double e : {0.0, Pi}) { const Placed q(s, s.at.Turned(e)); for (double y : {-1.0, 1.0}) s.Beam({BEAM - .12, y, 1.22}, {6.95, y, 2.1}, {0, 1, 0}, .07, .09, Livery.Times(.8), .012); s.Box({6.2, -1.1, 1.22}, {BEAM - .05, 1.1, 1.27}, Grey, .008); Ladder(s, 7.40, .42, .84, 1.3, 3.0); Corner(s, BEAM); }
}

void QuickVan(Shape &s)
{
	/* Smooth high walls of metal. Both sides open as one piece, so no door shows. */
	constexpr double END = 9.0, BEAM = 8.57, HX = 8.44, LOW = 1.10;
	Under(s, BEAM, 6.0); Ends(s, END, BEAM, false); Tanks(s);
	Hull b; b.levels = {Both(LOW, HX, 1.41, .06), Both(1.30, HX, 1.44, .06), Both(3.44, HX, 1.44, .06)}; b.Top(.34, .44, 6, .05); b.Skin(s, [](double z) { return z > 3.48 ? Ivory : z < 1.28 ? Livery.Times(.8) : Tin; });
	b.Band(s, 3.38, 3.50, .020, Livery);
	for (double k : {-1.0, 1.0}) {
		b.Side(s, k, -.02, .02, 1.34, 3.36, 0, .010, Grey); for (double x : {-HX + .10, HX - .10}) b.Side(s, k, x - .08, x + .08, 1.30, 3.38, .01, .022, Livery);
		for (double x : {-6.3, -2.1, 2.1, 6.3}) { b.Side(s, k, x - .05, x + .05, 1.18, 1.44, .02, .030, Coal); b.Side(s, k, x - .03, x + .03, 1.22, 1.34, .01, .040, Safe); }
	}
	/* A wide wind in the two colours of the company. */
	Painting side = PaintingOn(b, .8); side.lift = .014; auto wave = [&](double z0, double z1, double wide, const Paint &p) { std::vector<V3> v; for (int i = 0; i <= 20; i++) { const double t = i / 20.0, u = t * t * (3 - 2 * t); v.push_back({-7.9 + 15.8 * t, z0 + (z1 - z0) * u, wide * (.35 + .65 * std::sin(Pi * (.12 + t * .80)))}); } side.Line(s, v, p); };
	wave(1.72, 2.86, .30, Livery); side.lift = .020; wave(1.48, 2.42, .09, Ivory); wave(2.14, 3.20, .05, Livery);
	for (double e : {0.0, Pi}) { const Placed q(s, s.at.Turned(e)); for (double y : {-1.1, 0.0, 1.1}) s.Box({HX - .02, y - .05, 1.20}, {HX + .05, y + .05, 3.44}, Livery.Times(.8), .014); Ladder(s, HX + .07, .40, .84, 1.2, 3.5); Corner(s, BEAM); }
}

void QuickFlat(Shape &s)
{
	/* Little more than a thin frame with locks for containers. */
	constexpr double END = 9.8, BEAM = 9.37, HX = 9.30, TOP = 1.20;
	Ends(s, END, BEAM, false); for (double x : {-6.5, 6.5}) s.Box({x - .30, -1.10, .98}, {x + .30, 1.10, 1.14}, Coal, .02);
	for (double k : {-1.0, 1.0}) {
		s.Box({-HX, k * 1.30 - .08, TOP - .20}, {HX, k * 1.30 + .08, TOP}, Livery, .02); s.Box({-HX, k * .30 - .05, TOP - .18}, {HX, k * .30 + .05, TOP - .02}, Livery.Times(.75), .012);
		/* Deeper in the middle, as a bow. */
		for (int i = 0; i < 12; i++) { const double a = -4.5 + i * .75, b = a + .75, za = .62 + .36 * std::pow(a / 4.5, 2), zb = .62 + .36 * std::pow(b / 4.5, 2); s.Beam({a, k * 1.30, za}, {b, k * 1.30, zb}, {0, 1, 0}, .12, .09, Livery.Times(.85), .01); if (i % 2 && i < 11) s.Bar({b, k * 1.30, zb}, {b, k * 1.30, TOP - .19}, .03, .03, 8, Livery.Times(.85)); }
		for (int i = 0; i < 8; i++) { const double x = -8.75 + i * 2.5; s.Box({x - .12, k * 1.25 - .09, TOP - .02}, {x + .12, k * 1.25 + .09, TOP + .05}, Safe, .012); s.Box({x + .30, k * 1.42 - .035, TOP - .22}, {x + .40, k * 1.42 + .035, 2.50}, Ivory, .012); }
		s.Box({-1.1, std::min(k * 1.37, k * 1.395), TOP - .17}, {1.1, std::max(k * 1.37, k * 1.395), TOP - .03}, Ivory, .004);
	}
	for (int i = 0; i < 15; i++) { const double x = -8.9 + i * 1.2714; s.Box({x - .10, -1.24, TOP - .14}, {x + .10, 1.24, TOP - .01}, Livery.Times(.8), .012); }
	{ const Placed along(s, AlongX(s.at.Moved({-1.0, .55, .72}))); s.Lathe({0, 0, 0}, {{0, 0}, {.16, .02}, {.20, .08}, {.20, 1.12}, {.16, 1.18}, {0, 1.20}}, 18, Coal); }
	for (double e : {0.0, Pi}) { const Placed q(s, s.at.Turned(e)); Corner(s, BEAM); s.Box({HX - .06, -1.24, TOP - .02}, {HX, 1.24, TOP + .12}, Livery, .014); }
}

void QuickTank(Shape &s)
{
	/* Its tank carries itself, and hangs a little lower in the middle. */
	constexpr double END = 8.25, BEAM = 7.82, HX = 7.55, R = 1.40, Z = 2.50;
	Ends(s, END, BEAM, false); Stubs(s, 5.5, BEAM);
	for (double x : {-5.5, 5.5}) for (double e : {-.8, .8}) { Hull saddle; saddle.levels = {{1.18, x + e + .09, x + e - .09, .95, .03}, {1.75, x + e + .09, x + e - .09, 1.22, .03}}; saddle.Skin(s, [](double) { return Coal; }); }
	{ const Placed along(s, AlongX(s.at.Moved({0, 0, Z}))); s.Lathe({0, 0, 0}, {{R * 0, -HX + 0}, {R * 0.259, -HX + 0.0256}, {R * 0.5, -HX + 0.1005}, {R * 0.707, -HX + 0.2196}, {R * 0.866, -HX + 0.375}, {R * 0.966, -HX + 0.556}, {R * 1, -HX + 0.75}, {R * 1, HX - 0.75}, {R * 0.966, HX - 0.556}, {R * 0.866, HX - 0.375}, {R * 0.707, HX - 0.2196}, {R * 0.5, HX - 0.1005}, {R * 0.259, HX - 0.0256}, {R * 0, HX - 0}}, 60, Ivory);
		for (double e : {-1.0, 1.0}) for (int j = 0; j < 2; j++) { const double a = e * (5.9 - j * .75), b = e * (6.45 - j * .62); s.Lathe({0, 0, 0}, {{R - .001, std::min(a, b)}, {R + .014, std::min(a, b)}, {R + .014, std::max(a, b)}, {R - .001, std::max(a, b)}}, 60, j ? Livery.Times(.85) : Livery); } }
	/* Drops that join to a river. */
	Painting side; side.step = .25; side.lift = .03; side.on = [=](double, double z, double k, V3 *out) { const double v = std::clamp((z - Z) / R, -.98, .98), c = std::sqrt(1 - v * v); *out = {0, k * c, v}; return V3{0, k * R * c, Z + R * v}; };
	side.on = [on = side.on](double x, double z, double k, V3 *out) { V3 p = on(x, z, k, out); p.x = x; return p; };
	std::vector<V3> river; for (int i = 0; i <= 24; i++) { const double t = i / 24.0; river.push_back({-4.6 + 7.2 * t, 2.42 + .14 * std::sin(t * 11), .30 * (1 - t * .75)}); } side.Line(s, river, Livery); for (int i = 0; i < 4; i++) side.Spot(s, {3.0 + i * .52, 2.48 + .05 * std::sin(i * 2.0), 0}, .17 - i * .03, .13 - i * .02, Livery, 0, 16);
	s.Box({-2.0, -.55, Z + R + .02}, {2.0, .55, Z + R + .06}, Grey, .01); for (double x : {-.9, .9}) s.Lathe({x, 0, Z + R - .02}, {{.34, 0}, {.32, .14}, {.36, .15}, {.36, .20}, {0, .25}}, 26, Steel);
	for (double k : {-1.0, 1.0}) { s.Bar({-2.0, k * .55, Z + R + .34}, {2.0, k * .55, Z + R + .34}, .014, .014, 6, Safe); for (double x : {-2.0, 0.0, 2.0}) s.Bar({x, k * .55, Z + R}, {x, k * .55, Z + R + .34}, .014, .014, 6, Safe); s.Bar({.0, k * .28, .66}, {.0, k * 1.20, .66}, .065, .065, 12, Steel); s.Bar({.0, k * 1.18, .66}, {.0, k * 1.30, .66}, .10, .10, 16, Safe); }
	s.Bar({0, 0, 1.15}, {0, 0, .60}, .10, .10, 14, Steel); Ladder(s, HX + .06, .35, .80, 1.2, 3.5); s.Beam({HX - .25, .58, 3.52}, {HX + .06, .58, 3.44}, {0, 1, 0}, .45, .03, Grey, .006);
	for (double e : {0.0, Pi}) { const Placed q(s, s.at.Turned(e)); Corner(s, BEAM); }
}

void QuickStable(Shape &s)
{
	/* Two floors for animals, with fans that bring fresh air. */
	constexpr double END = 8.5, BEAM = 8.07, HX = 7.95, HY = 1.39, FLOOR = 1.20, EAVES = 3.72;
	Under(s, BEAM, 5.6); Ends(s, END, BEAM, false); Tanks(s); Pen(s, HX, HY, FLOOR, EAVES, 8, .95, Ivory, Livery, {FLOOR, 2.46}, 9776);
	Hull roof; roof.levels = {Both(EAVES + .03, HX + .06, 1.46, .20), Both(EAVES + .10, HX + .06, 1.46, .20)}; roof.Top(.22, .50, 6, .8); roof.Skin(s, [](double) { return Livery; });
	for (int i = 0; i < 5; i++) Fan(s, -5.6 + i * 2.8, 0, EAVES + .34, .42);
	for (double k : {-1.0, 1.0}) { Plate(s, k, HY, -6.2, -3.6, FLOOR - .06, FLOOR + .26, 0, .064, Livery, .006); for (int i = 0; i < 3; i++) { const V3 p{-5.7 + i * .80, k * (HY + .068), FLOOR + .12}; s.Blob(p, {.17, .010, .085}, 10, Ivory); s.Blob(p + V3{.19, 0, .05}, {.06, .010, .05}, 8, Ivory); } for (double x : {-3.6, 3.2}) s.Box({x - .9, k * .84 - .34, .44}, {x + .9, k * .84 + .34, .94}, Boxes, .04); }
	for (double e : {0.0, Pi}) { const Placed q(s, s.at.Turned(e)); Ladder(s, HX + .07, .62, 1.06, 1.2, 3.7); Corner(s, BEAM); }
}

} // namespace

void MakeTrainNew(Shape &s, int i)
{
	switch (i) {
		case piece::PRIMROSE: Primrose(s); break;
		case piece::FOXGLOVE: Foxglove(s); break;
		case piece::GENTIAN: Gentian(s); break;
		case piece::EDELWEISS: Edelweiss(s); break;
		case piece::CLOVER: Clover(s); break;
		case piece::ASPEN: Aspen(s); break;
		case piece::ARROW_COACH: ArrowCoach(s); break;
		case piece::QUICK_HOPPER: QuickHopper(s); break;
		case piece::QUICK_SILO: QuickSilo(s); break;
		case piece::QUICK_VAN: QuickVan(s); break;
		case piece::QUICK_FLAT: QuickFlat(s); break;
		case piece::QUICK_TANK: QuickTank(s); break;
		default: QuickStable(s); break;
	}
}

} // namespace rv::art
