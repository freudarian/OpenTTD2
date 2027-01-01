// Riverfold: the aircraft behind the toys, from the Sparrow to the Snowy owl. Most are lines of one table, see plane_liner.h.
#include "plane_liner.h"
#include <algorithm>

namespace rv::art {

using namespace air;

namespace {

constexpr double DOVE_CUT = DOVE_HINGE.x, PELICAN_CUT = PELICAN_HINGE.x;
Fuselage PelicanBody()
{
	Fuselage f; f.length = 20.8; f.wide = 1.78; f.tall = 1.80; f.z = 2.66; f.nose = 3.0; f.tail = 8.6; f.droop = .12; f.lift = .62; f.blunt = .40; f.end = .12; f.square = 3.4; f.hump0 = -2.5; f.hump1 = 9.2; f.hump = .42;
	return f;
}

/* ---- Parts that many of them have. ---- */

void Put(Shape &s, const Fuselage &f, const Stripe &q)
{
	const int n = std::max(3, static_cast<int>(std::max(std::abs(q.x0 - q.x1), std::abs(q.x3 - q.x2)) / .4)), m = std::max(2, static_cast<int>(std::max(std::abs(q.a3 - q.a0), std::abs(q.a2 - q.a1)) / .1));
	for (int side = 0; side < 2; side++) {
		auto on = [&](int i, int j, V3 *o) {
			const double u = i / double(n), v = j / double(m), x = (q.x0 * (1 - u) + q.x1 * u) * (1 - v) + (q.x3 * (1 - u) + q.x2 * u) * v + q.bow * 4 * v * (1 - v);
			double a = std::clamp((q.a0 * (1 - u) + q.a1 * u) * (1 - v) + (q.a3 * (1 - u) + q.a2 * u) * v + q.curl * 4 * u * (1 - u), -Pi / 2, Pi / 2);
			if (side) a = Pi - a;
			const double at = std::clamp(x, std::max(f.from, -f.length / 2) + .01, std::min(f.cut, f.length / 2) - .01);
			*o = f.Out(at, a); return f.P(at, a) + *o * .008;
		};
		for (int i = 0; i < n; i++) for (int j = 0; j < m; j++) { V3 o[4]; const V3 a = on(i, j, o), b = on(i + 1, j, o + 1), c = on(i + 1, j + 1, o + 2), d = on(i, j + 1, o + 3); Facing(s, a, b, c, d, o[0], o[1], o[2], o[3], *q.paint); }
	}
}
/** Fin in bands from below to above: each with its share of the height and its paint. */
struct Part { double to; Paint paint; };
void Fin(Shape &s, V3 foot, double c0, V3 head, double c1, double thick, std::initializer_list<Part> parts)
{
	double from = 0;
	for (const Part &p : parts) {
		auto at = [&](double t) { return Slice{foot + (head - foot) * t, c0 + (c1 - c0) * t, thick * (1 - .55 * t)}; };
		const Slice v[] = {at(from), at(p.to)};
		Wing(s, v, {0, 1, 0}, p.paint, p.paint, p.paint, p.paint);
		from = p.to;
	}
}
void Lamps(Shape &s, const PlanePlan &p, double r)
{
	Lamp(s, p.tip, r, 0xE8402E); Lamp(s, {p.tip.x, -p.tip.y, p.tip.z}, r, 0x3FBF62); Lamp(s, p.tail, r * .9, 0xFFF2D0);
	s.Blob({0, 0, p.beacon}, {r * 1.4, r * 1.2, r * 1.5}, 12, Made(Surface::Lamp, 0xE8402E, .3));
}
void Aerial(Shape &s, V3 at, double high) { s.Beam(at, at + V3{-high * .5, 0, high}, {1, 0, 0}, .22, .025, White, .004); }
void Strut(Shape &s, V3 a, V3 b, double wide, const Paint &p) { s.Beam(a, b, {1, 0, 0}, wide, wide * .34, p, wide * .12); }
/** An engine on a short arm beside the tail. */
void TailArm(Shape &s, const Jet &j, double inside)
{
	for (double k : {1.0, -1.0}) { const Slice v[] = {{{j.at.x - j.length * .18, k * inside, j.at.z}, j.length * .55, j.r * .34}, {{j.at.x - j.length * .22, k * (std::abs(j.at.y) - j.r * .8), j.at.z}, j.length * .50, j.r * .30}}; Wing(s, v, {0, 0, 1}, Trim, Trim, Silver, Trim); }
}
void TailWheel(Shape &s, double x, double top, double foot)
{
	s.Bar({x + .25, 0, top}, {x, 0, foot + .2}, .055, .05, 10, Black);
	const Placed w(s, AlongY(s.at.Moved({x, 0, foot + .2}))); s.Lathe({0, 0, -.07}, {{0, 0}, {.13, 0}, {.20, .03}, {.20, .11}, {.13, .14}, {0, .14}}, 20, Rubber);
}
/** A hold with goods, open at the front. */
void Hold(Shape &s, V3 a, V3 b)
{
	const Paint wall = Made(Surface::Metal, 0xDAD3BF, .6), floor = Made(Surface::Metal, 0x8C9296, .5);
	s.Quad({a.x, a.y, a.z}, {b.x, a.y, a.z}, {b.x, b.y, a.z}, {a.x, b.y, a.z}, floor); s.Quad({a.x, a.y, b.z}, {a.x, b.y, b.z}, {b.x, b.y, b.z}, {b.x, a.y, b.z}, wall);
	s.Quad({a.x, a.y, a.z}, {a.x, a.y, b.z}, {b.x, a.y, b.z}, {b.x, a.y, a.z}, wall); s.Quad({a.x, b.y, a.z}, {b.x, b.y, a.z}, {b.x, b.y, b.z}, {a.x, b.y, b.z}, wall); s.Quad({a.x, a.y, a.z}, {a.x, b.y, a.z}, {a.x, b.y, b.z}, {a.x, a.y, b.z}, wall);
	const Paint box[] = {Made(Surface::Wood, 0xC08D58, .8), Made(Surface::Metal, 0x5E93A8, .5), Made(Surface::Metal, 0xD9A441, .5)};
	int i = 0;
	for (double x = b.x - 2.2; x > a.x; x -= 2.0, i++) s.Box({x, a.y * .72, a.z + .06}, {x + 1.7, b.y * .72, a.z + (b.z - a.z) * (i % 2 ? .62 : .74)}, box[i % 3], .05);
	for (double y : {a.y + .05, b.y - .05}) s.Box({a.x + .1, y - .04, b.z - .12}, {b.x - .1, y + .04, b.z - .04}, colour::Light, .01);
}
/** The edge around an opening in the body, between the skin and a hold of this size. */
void Rim(Shape &s, const Fuselage &f, double x, V3 low, V3 high, const Paint &paint)
{
	constexpr int N = 64;
	auto in = [&](V3 p) { const double y = (low.y + high.y) / 2, z = (low.z + high.z) / 2, k = std::min((high.y - low.y) / 2 / std::max(1e-9, std::abs(p.y - y)), (high.z - low.z) / 2 / std::max(1e-9, std::abs(p.z - z))); return V3{x, y + (p.y - y) * std::min(1.0, k), z + (p.z - z) * std::min(1.0, k)}; };
	for (int i = 0; i < N; i++) { const V3 a = f.P(x, 2 * Pi * i / N), b = f.P(x, 2 * Pi * (i + 1) / N), n{1, 0, 0}; Facing(s, a, b, in(b), in(a), n, n, n, n, paint); }
}

void WingTips(Shape &s, const Liner &l, V3 end, double chord)
{
	const double half = l.size.span / 2;
	for (double k : {1.0, -1.0}) {
		auto at = [&](double back, double y, double up, double c, double t) { return Slice{{end.x - back, k * y, end.z + up}, c, t}; };
		switch (l.tips) {
			case Tips::Round: { const Slice v[] = {at(0, end.y, 0, chord, chord * .11), at(chord * .14, half - .16, .03, chord * .70, chord * .07), at(chord * .32, half - .02, .05, chord * .36, chord * .03)}; Wing(s, v, {0, 0, 1}, Livery, Livery, Livery, Livery); break; }
			case Tips::Winglet: { const double h = l.size.span * .034 + .3; const Slice v[] = {at(0, end.y, 0, chord, chord * .11), at(chord * .25, half - .20, h * .22, chord * .84, chord * .09), at(chord * .75, half - .08, h * .7, chord * .55, chord * .05), at(chord * 1.02, half - .03, h, chord * .32, chord * .025)}; Wing(s, v, Norm({0, -k, .35}), Livery, Livery, Livery, Livery); break; }
			case Tips::Tall: { const Slice v[] = {at(0, end.y, 0, chord, chord * .11), at(.25, half - .42, .16, chord * .94, chord * .10), at(.62, half - .17, .62, chord * .80, chord * .08), at(1.25, half - .07, 1.5, chord * .56, chord * .05), at(1.80, half - .03, 2.35, chord * .30, chord * .025)}; Wing(s, v, Norm({0, -k, .45}), Livery, Livery, Livery, Livery); break; }
			case Tips::Raked: { const double d = half - end.y, up = l.wing.rise * .05 * l.wing.bend; const Slice v[] = {at(0, end.y, 0, chord, chord * .11), at(d * .75, half - d * .45, up, chord * .66, chord * .065), at(d * 1.55, half - d * .08, up * 2.1, chord * .30, chord * .025), at(d * 1.8, half - .02, up * 2.3, chord * .14, chord * .01)}; Wing(s, v, {0, 0, 1}, Livery, Livery, Livery, Livery); break; }
			case Tips::Tanks: { const Placed p(s, FaceForward(s.at.Moved({end.x + .55, k * (half - .24), end.z + .02}))); s.Lathe({0, 0, 0}, {{.02, -chord - 1.55}, {.13, -chord - 1.1}, {.215, -chord * .7 - .3}, {.235, -1.0}, {.20, -.45}, {.11, -.10}, {0, 0}}, 24, Livery); break; }
		}
	}
}

/** All of a Liner that its table says. */
void MakeLiner(Shape &s, const Liner &l)
{
	const PlanePlan &p = PlanOf(l.plane);
	const double L = l.size.length, half = l.size.span / 2, bold = std::clamp(L / 38, .45, 1.5);
	Fuselage f = BodyOf(l);
	if (l.plane == Plane::Dove) f.cut = DOVE_CUT;
	f.Skin(s, {l.belly_to}, [&](int part, double) { return part == 0 ? *l.belly : *l.skin; });
	for (const Stripe &q : l.stripes) Put(s, f, q);
	if (l.windows.step > 0) f.Windows(s, l.windows.x0, l.windows.x1, l.windows.step, .30, l.windows.wide, l.windows.high, Silver);
	/* Doors: at the left for people, at the right for bags and food. */
	const double tall = std::clamp(l.tall * 1.1, 1.15, 2.0), wide = std::clamp(l.tall * .5, .70, 1.05);
	const bool cargo = l.plane == Plane::Toucan || l.plane == Plane::Condor || l.plane == Plane::Dove || l.plane == Plane::Partridge;
	f.Door(s, l.door_x, l.door_z, wide, tall, White, 1);
	if (l.plane == Plane::Partridge) f.Door(s, 7.0, 2.62, 2.9, 1.75, Silver, 1);
	if (l.wide > 1 && l.plane != Plane::Dove) f.Door(s, l.door_x, l.door_z, wide * .9, tall * .85, White, -1);
	if (l.wide > 1.4 && !cargo) { const double back = l.door_x > 0 ? l.windows.x0 - wide * 1.1 : l.windows.x1 + wide * 1.1; if (back > -L / 2 + l.tail * .35) { f.Door(s, back, l.door_z + .05, wide * .9, tall * .92, White, 1); f.Door(s, back, l.door_z + .05, wide * .9, tall * .85, White, -1); } }
	if (l.wide > 1.4 && l.plane != Plane::Dove) for (double x : {L * .21, -L * .20}) f.Door(s, x, l.z - l.tall * .78, l.tall * .8, l.tall * .48, l.belly_to > -.3 ? *l.belly : Silver, -1);
	if (l.plane != Plane::Dove) f.Cockpit(s, L / 2 - l.nose * (l.blunt > .6 ? .30 : .20), std::min(1.7, l.tall * .68), l.plane == Plane::Starling || l.plane == Plane::Crane ? Silver : White);

	/* Wing: straight inside up to its kink, and then to the end. */
	const auto &w = l.wing;
	const double end = l.tips == Tips::Winglet ? half - .55 : l.tips == Tips::Tall ? half - .85 : l.tips == Tips::Raked ? half * .90 : l.tips == Tips::Tanks ? half - .30 : half - w.tip_chord * .35;
	std::vector<Slice> v{{{w.x, .05, w.z}, w.chord, w.chord * w.thick}, {{WingX(l, w.kink), w.kink, WingZ(l, w.kink)}, w.kink_chord, w.kink_chord * w.thick}};
	for (double t : {.34, .67, 1.0}) { const double y = w.kink + (end - w.kink) * t, c = w.kink_chord + (w.tip_chord - w.kink_chord) * t; v.push_back({{WingX(l, y), y, WingZ(l, y)}, c, c * (w.thick - .02 * t)}); }
	BothWings(s, v, Silver, Belly, Silver, Silver);
	WingTips(s, l, v.back().at, w.tip_chord);
	const bool high = w.z > l.z;
	if (high) s.Blob({w.x - w.chord * .5, 0, w.z - .12}, {w.chord * .95, l.wide * .74, std::max(.32, l.tall * .30)}, 28, Trim);
	else s.Blob({w.x - w.chord * .55, 0, w.z + .12}, {w.chord * .68, l.wide * 1.07, l.tall * .42}, 32, l.belly_to > -.3 ? *l.belly : Trim);
	if (!l.jets.empty()) for (double t : {.24, .50, .76}) { const double y = half * t, c = w.kink_chord + (w.tip_chord - w.kink_chord) * std::clamp((y - w.kink) / (end - w.kink), 0.0, 1.0); for (double k : {1.0, -1.0}) s.Blob({WingX(l, y) - c * .92, k * y, WingZ(l, y) - c * .07}, {c * .34, .05 + c * .020, .07 + c * .028}, 12, Trim); }

	/* Engines. The jets themselves are pieces of their own. */
	for (const PropRow &q : l.props) for (double k : {1.0, -1.0}) {
		const V3 at{WingX(l, q.y) + q.ahead - .1, k * q.y, WingZ(l, q.y) + q.up};
		Nacelle(s, at, q.r, q.length, *l.engine, q.radial);
		const Placed c(s, FaceForward(s.at.Moved(at)));
		if (q.radial) s.Lathe({0, 0, 0}, {{q.r * 1.07, -q.r * .72}, {q.r * 1.08, -q.r * .68}, {q.r * 1.07, -q.r * .36}, {q.r * 1.05, -q.r * .32}}, 32, Livery);
		else { s.Lathe({0, 0, 0}, {{q.r * 1.0, -q.length * .30}, {q.r * 1.02, -q.length * .29}, {q.r * 1.02, -q.length * .20}, {q.r * 1.0, -q.length * .19}}, 28, l.engine == &Livery ? Trim : Livery); s.Blob({0, -q.r * .62, -.30}, {q.r * .58, q.r * .28, .28}, 16, Dark); if (l.plane != Plane::Goldcrest && l.plane != Plane::Kingfisher) s.Bar({q.r * .5, -q.r * .3, -q.length * .62}, {q.r * .85, -q.r * .42, -q.length * .78}, q.r * .24, q.r * .26, 12, Black); }
	}
	for (const Jet &j : p.jets) if (j.at.y != 0 && !high && !l.jets.empty()) Pylon(s, j, WingZ(l, std::abs(j.at.y)) - .05, j.at.x - WingX(l, std::abs(j.at.y)) + j.length * .12, Trim);

	/* Tail. */
	const double top = l.size.high - (l.stab.tee ? .12 : 0) + l.gear.sit * 4; // Its tail is lower on the ground.
	if (l.fin.chord > 0) {
		const V3 foot{l.fin.x, 0, f.P(l.fin.x - l.fin.chord * .6, Pi / 2).z - .12}, head{l.fin.x - l.fin.sweep * (top - foot.z), 0, top};
		const Paint &fin = l.plane == Plane::Merlin ? Trim : Livery, &band = l.plane == Plane::Merlin ? Livery : Trim;
		const double thick = l.fin.chord * .075;
		if (l.plane == Plane::Lark || l.plane == Plane::Sandpiper || l.plane == Plane::Bustard) Fin(s, foot, l.fin.chord, head, l.fin.tip_chord, thick, {{.16, fin}, {.24, band}, {.32, fin}, {.40, band}, {.90, fin}, {1, band}});
		else Fin(s, foot, l.fin.chord, head, l.fin.tip_chord, thick, {{.88, fin}, {1, band}});
		if (l.fin.sweep > .6) { const Slice root[] = {{{l.fin.x + l.fin.chord * .62, 0, f.P(l.fin.x + l.fin.chord * .62, Pi / 2).z - .10}, l.fin.chord * 1.2, thick * .5}, {{l.fin.x - l.fin.sweep * (top - foot.z) * .22, 0, foot.z + (top - foot.z) * .22}, l.fin.chord * .5, thick * .4}}; Wing(s, root, {0, 1, 0}, fin, fin, fin, fin); }
		const double t = .62; const V3 m = foot + (head - foot) * t; const double c = l.fin.chord + (l.fin.tip_chord - l.fin.chord) * t;
		Emblem(s, {m.x - c * .45, 0, m.z}, std::min(c * .30, (top - foot.z) * .17), thick * .42);
		const double z = l.stab.tee ? top : f.z + l.tall * (l.lift * .55 + .12), sx = l.stab.x, hy = l.stab.half;
		BothWings(s, {{{sx, .05, z}, l.stab.chord, l.stab.chord * .10}, {{sx - l.stab.sweep * hy * .92, hy * .92, z + (l.stab.tee ? 0 : hy * .07)}, l.stab.tip_chord * 1.1, l.stab.tip_chord * .11}, {{sx - l.stab.sweep * hy - l.stab.tip_chord * .25, hy, z + (l.stab.tee ? 0 : hy * .075)}, l.stab.tip_chord * .6, .05}}, Trim, Trim, Silver, Livery);
		if (l.stab.tee) s.Blob({sx - l.stab.chord * .42, 0, z}, {l.stab.chord * .72, l.fin.chord * .07, l.fin.chord * .06}, 20, Livery);
	}
	Aerial(s, {L * .16, 0, p.beacon - .06}, .5 * bold); if (L > 25) Aerial(s, {-L * .10, 0, f.P(-L * .10, Pi / 2).z - .04}, .5 * bold);
	Lamps(s, p, .05 + .06 * std::min(1.5, bold));

	/* What only one of them has. */
	switch (l.plane) {
		case Plane::Starling: TailWheel(s, -7.5, 2.3, .12 * 10.2); break;
		case Plane::Jackdaw: TailArm(s, p.jets[0], .55); break;
		case Plane::Martlet: TailArm(s, p.jets[0], .9); break;
		case Plane::Plover: case Plane::Goldcrest:
			for (double k : {1.0, -1.0}) { const double y = l.plane == Plane::Plover ? 4.0 : 5.3; Strut(s, {w.x - w.chord * .35, k * l.wide * .86, l.z - l.tall * .55}, {WingX(l, y) - w.chord * .35, k * y, WingZ(l, y) - .08}, .24, Livery); }
			if (l.plane == Plane::Plover) { for (double k : {1.0, -1.0}) Strut(s, {-.3, k * .7, 1.25}, {-.5, k * 1.55, .55}, .26, Livery); Strut(s, {5.25, 0, 1.7}, {5.2, 0, .5}, .18, Silver); }
			else for (double k : {1.0, -1.0}) { std::vector<V3> line; for (int i = 0; i <= 26; i++) { const double x = 9.9 - i * .74, a = k > 0 ? -.03 : Pi + .03; line.push_back(f.P(x, a) + f.Out(x, a) * .012); } s.Tube(line, .035, .035, 8, Made(Surface::Lamp, 0xBFF2D8, .3)); }
			break;
		case Plane::Bustard: {
			/* The third engine lies in the middle of the fin, on a foot of its own. */
			const V3 at = p.jets.back().at; const double r = p.jets.back().r;
			JetEngine(s, p.jets.back(), Trim, Silver);
			const Slice v0[] = {{{at.x - 1.0, 0, f.P(at.x - 4, Pi / 2).z - .5}, 9.5, 1.3}, {{at.x - 1.2, 0, at.z - r * .6}, 9.3, 1.3}}; Wing(s, v0, {0, 1, 0}, Livery, Livery, Livery, Livery);
			break;
		}
		case Plane::Dove: {
			/* No pilot: a dark band of sensors on the nose piece, a tail like a V, and propellers that push. */
			const V3 low{-4.6, -1.02, f.P(0, -Pi / 2).z + .22}, hi{DOVE_CUT - .02, 1.02, 3.14};
			Hold(s, low, hi); Rim(s, f, DOVE_CUT - .01, low, hi, Livery);
			for (double k : {1.0, -1.0}) {
				const V3 up = Norm({0, -k * .72, .69}); const Slice t[] = {{{-6.6, k * .35, 3.0}, 3.1, .34}, {{-8.3, k * 3.0, 6.1}, 1.75, .18}, {{-8.9, k * 3.55, 6.9}, .9, .06}}; Wing(s, t, up, Livery, Livery, Livery, Trim);
				const double y = 3.5, z = WingZ(l, y) + .02; { Shape n; Nacelle(n, {0, 0, 0}, .46, 4.0, Livery, false); Frame turned = Frame{}.Moved({-2.35, k * y, z}).Turned(Pi); const Placed c(s, s.at.Moved({-2.35, k * y, z}).Turned(Pi)); Nacelle(s, {0, 0, 0}, .46, 4.6, Livery, false); (void)turned; }
				s.Blob({2.1, k * y, z - .05}, {.3, .26, .22}, 16, Dark);
			}
			break;
		}
		default: break;
	}
	/* Pods for the wheels beside the body, below a high wing. */
	if (high && !l.gear.fixed) for (double k : {1.0, -1.0}) s.Blob({l.gear.x - .1, k * (l.wide * .93), l.z - l.tall * .66}, {l.tall * 2.1, l.wide * .52, l.tall * .40}, 28, *l.belly);
}

/* ---- Those with a shape of their own. ---- */

void Sparrow(Shape &s)
{
	const PlanePlan &p = PlanOf(Plane::Sparrow);
	Fuselage f; f.length = 9.6; f.wide = .62; f.tall = .80; f.z = 1.98; f.nose = 2.2; f.tail = 6.6; f.droop = 0; f.lift = .25; f.blunt = .38; f.end = .12; f.square = 2.8; f.cut = 3.75; f.closed = true;
	f.Skin(s, {-.30}, [](int part, double x) { return part == 0 ? Livery : x > 1.2 ? Livery : Trim; });
	Put(s, f, {1.2, -.30, -4.2, .20, -4.2, .50, 1.2, .02, &Livery});
	Nacelle(s, {4.72, 0, 1.95}, .70, 1.5, Silver, true);
	for (int i = 0; i < 5; i++) { const double a = Pi / 2 + (i - 2) * .62; s.Tube(std::vector<V3>{{4.0, .58 * std::cos(a), 1.95 + .58 * std::sin(a)}, {3.5, .72 * std::cos(a), 1.95 + .74 * std::sin(a)}, {3.1, .74 * std::cos(a), 1.95 + .76 * std::sin(a)}}, .05, .05, 8, Made(Surface::Metal, 0x7A5A48, .5)); }
	f.Door(s, 1.6, 1.55, .8, .85, Trim, 1); f.Window(s, .3, .35, .22, .18, Silver);
	/* Bags of mail look out of the hatch, and the pilot sits behind the wings. */
	const Paint bag = Made(Surface::Cloth, 0xD9C08C, .9);
	s.Blob({2.3, .22, 2.84}, {.34, .26, .22}, 16, bag); s.Blob({1.9, -.18, 2.86}, {.32, .28, .22}, 16, bag); s.Bar({2.3, .22, 3.0}, {2.33, .23, 3.14}, .05, .08, 8, bag);
	{
		const Placed c(s, s.at.Moved({-1.75, 0, f.P(-1.75, Pi / 2).z - .02}));
		s.Lathe({0, 0, 0}, {{.40, -.04}, {.46, .02}, {.42, .08}, {.34, .06}, {.33, -.02}}, 24, Made(Surface::Cloth, 0x6E4630, .8)); s.Lathe({0, 0, 0}, {{.34, .012}, {0, .012}}, 24, Dark);
		s.Blob({-.02, 0, .10}, {.20, .26, .22}, 16, Made(Surface::Cloth, 0x7A5236, .85)); s.Blob({0, 0, .42}, {.155, .145, .18}, 16, Made(Surface::Plain, 0xE8B48E, .8)); s.Blob({-.03, 0, .47}, {.17, .16, .17}, 16, Made(Surface::Cloth, 0x5A3826, .8));
		for (double k : {1.0, -1.0}) s.Blob({.125, k * .065, .45}, {.04, .05, .045}, 10, colour::Glass);
		s.Beam({.40, 0, .02}, {.52, 0, .32}, {0, 1, 0}, .48, .02, colour::Glass, .006); s.Blob({-.62, 0, .0}, {.50, .16, .17}, 16, Livery);
	}
	const double low = 1.30, high = 3.42;
	const Paint cloth = Second(Cloth);
	BothWings(s, {{{2.35, .05, low}, 1.75, .22}, {{2.35, 5.5, low + .18}, 1.72, .20}, {{2.2, 6.35, low + .21}, 1.3, .13}, {{1.9, 6.65, low + .22}, .6, .06}}, cloth, cloth, Livery, Livery);
	BothWings(s, {{{2.95, .05, high}, 1.75, .22}, {{2.95, 5.5, high + .05}, 1.72, .20}, {{2.8, 6.4, high + .06}, 1.3, .13}, {{2.5, 6.72, high + .06}, .6, .06}}, cloth, cloth, Livery, Livery);
	for (double k : {1.0, -1.0}) {
		for (double y : {2.3, 4.9}) { const double a = low + .03 * y + .08, b = high - .08; Strut(s, {2.0, k * y, a}, {2.6, k * y, b}, .15, Livery); Strut(s, {1.1, k * y, a}, {1.7, k * y, b}, .15, Livery); }
		for (double x : {1.9, 1.1}) { s.Bar({x, k * .6, low + .1}, {x + .6, k * 2.3, high}, .011, .011, 6, Black, false); s.Bar({x + .6, k * .5, high}, {x, k * 2.3, low + .15}, .011, .011, 6, Black, false); s.Bar({x, k * 2.3, low + .15}, {x + .6, k * 4.9, high}, .011, .011, 6, Black, false); s.Bar({x + .6, k * 2.3, high}, {x, k * 4.9, low + .22}, .011, .011, 6, Black, false); }
		Strut(s, {2.3, k * .5, 2.6}, {2.6, k * .6, high - .06}, .12, Livery); Strut(s, {1.4, k * .5, 2.6}, {1.7, k * .6, high - .06}, .12, Livery);
		s.Bar({2.9, k * .5, 1.35}, {2.4, k * 1.15, .42}, .05, .05, 10, Livery); s.Bar({1.6, k * .5, 1.35}, {2.4, k * 1.15, .42}, .05, .05, 10, Livery);
		s.Blob({2.32, k * 3.5, low + .11}, {.16, .14, .14}, 14, Silver); s.Blob({2.42, k * 3.5, low + .11}, {.08, .115, .115}, 14, colour::Light);
	}
	BothWings(s, {{{-3.3, .05, 2.30}, 1.35, .11}, {{-3.5, 1.75, 2.30}, 1.1, .09}, {{-3.7, 2.15, 2.30}, .6, .05}}, cloth, cloth, Livery, Livery);
	Fin(s, {-3.2, 0, 2.25}, 1.5, {-3.85, 0, 3.72}, .9, .12, {{.72, Livery}, {1, cloth}}); Emblem(s, {-4.0, 0, 2.95}, .30, .07);
	TailWheel(s, -4.3, 2.0, .13 * 6.7);
	Lamps(s, p, .05);
}

/** Nose doors of the Pelican, closed: 0 none of them, 1 the left one and -1 the right one. */
void PelicanNose(Shape &s, int side)
{
	Fuselage f = PelicanBody(); f.from = PELICAN_CUT;
	const Placed at(s, s.at.Moved({-PELICAN_CUT, -side * PELICAN_HINGE.y, 0}));
	Shape whole; f.Skin(whole, {-.5, .45}, [](int part, double) { return part == 1 ? Livery : Trim; });
	for (const Triangle &t : whole.triangles) if ((t.p[0].y + t.p[1].y + t.p[2].y) * side > 0) { Triangle q = t; for (int i = 0; i < 3; i++) { q.p[i] = s.at.At(t.p[i]); q.n[i] = s.at.Way(t.n[i]); } s.triangles.push_back(q); }
	/* Its inside, a bit smaller. */
	for (double a = -Pi / 2; a < Pi / 2 - .01; a += Pi / 16) for (double x = PELICAN_CUT; x < 10.3; x += .4) {
		auto in = [&](double x1, double a1) { const V3 v = f.P(std::min(x1, 10.38), side > 0 ? a1 : Pi - a1); return V3{v.x - .07, v.y * .95, f.z + (v.z - f.z) * .95}; };
		const V3 n = f.Out(x + .2, side > 0 ? a + .1 : Pi - a - .1) * -1; Facing(s, in(x, a), in(x + .4, a), in(x + .4, a + Pi / 16), in(x, a + Pi / 16), n, n, n, n, Made(Surface::Metal, 0xDAD3BF, .6));
	}
}
void Pelican(Shape &s)
{
	const PlanePlan &p = PlanOf(Plane::Pelican);
	Fuselage f = PelicanBody(); f.cut = PELICAN_CUT;
	f.Skin(s, {-.5, .45}, [](int part, double) { return part == 0 ? Silver : part == 1 ? Livery : Trim; });
	const V3 low{-5.2, -1.42, 1.06}, hi{PELICAN_CUT - .02, 1.42, 3.95};
	Hold(s, low, hi); Rim(s, f, PELICAN_CUT - .01, low, hi, Silver);
	for (double x : {-4.6, -2.6, -.6, 1.4}) f.Window(s, x, .16, .26, .26, Silver);
	f.Door(s, -6.2, 1.65, .9, 1.7, White, 1);
	/* The crew sits above the doors, in a small house of glass. */
	const V3 house{6.5, 0, 5.0}, size{1.75, 1.02, .92};
	s.Blob(house, size, 40, Trim);
	for (int i = -3; i < 3; i++) for (int j = 0; j < 4; j++) for (int q = 0; q < 4; q++) {
		auto at = [&](int c, int r, V3 *n) { const double a = (i + .06 + c * .22) * .46, h = .30 + r * .115, w = std::cos(h); *n = Norm({std::cos(a) * w / size.x, std::sin(a) * w / size.y, std::sin(h) / size.z}); return house + V3{size.x * std::cos(a) * w, size.y * std::sin(a) * w, size.z * std::sin(h)} + *n * .012; };
		V3 n[4]; const V3 a = at(j, q, n), b = at(j + 1, q, n + 1), c = at(j + 1, q + 1, n + 2), d = at(j, q + 1, n + 3); Facing(s, a, b, c, d, n[0], n[1], n[2], n[3], colour::Glass);
	}
	for (double x : {5.2, 2.2, -2.0, -4.4}) for (double a : {-.48, .43}) Put(s, f, {x + .02, a, x - .02, a, x - .02, a + .5, x + .02, a + .5, &Silver});
	const double z = 4.72;
	BothWings(s, {{{2.9, .05, z}, 4.1, .62}, {{2.8, 4.2, z + .05}, 4.0, .58}, {{1.9, 14.6, z + .25}, 2.2, .26}, {{1.6, 16.0, z + .28}, 1.4, .14}, {{1.2, 16.4, z + .29}, .7, .06}}, Silver, Silver, Silver, Livery);
	for (double k : {1.0, -1.0}) {
		Nacelle(s, {4.55, k * 4.2, z - .15}, .80, 4.6, Silver, true);
		{ const Placed c(s, FaceForward(s.at.Moved({4.55, k * 4.2, z - .15}))); s.Lathe({0, 0, 0}, {{.856, -.58}, {.866, -.54}, {.856, -.28}, {.84, -.25}}, 32, Livery); }
		/* Long legs, with struts to the body. */
		Strut(s, {2.5, k * 4.2, z - .5}, {2.5, k * 3.6, .75}, .34, Livery); Strut(s, {1.3, k * 4.2, z - .4}, {2.3, k * 3.6, .8}, .18, Silver); Strut(s, {2.5, k * 3.5, .85}, {2.3, k * 1.6, 1.5}, .22, Silver);
	}
	Fin(s, {-6.2, 0, 4.2}, 3.9, {-7.7, 0, 6.9}, 2.3, .34, {{.86, Livery}, {1, Trim}}); Emblem(s, {-8.5, 0, 5.75}, .58, .17);
	BothWings(s, {{{-7.0, .05, 4.15}, 2.7, .28}, {{-7.4, 5.0, 4.2}, 1.8, .18}, {{-7.8, 5.5, 4.2}, .9, .06}}, Silver, Silver, Silver, Livery);
	TailWheel(s, -7.4, 2.2, .09 * 9.9);
	Aerial(s, {1.5, 0, 4.95}, .4);
	Lamps(s, p, .08);
}

void Mayfly(Shape &s)
{
	const PlanePlan &p = PlanOf(Plane::Mayfly);
	Fuselage f; f.length = 15.4; f.wide = 1.16; f.tall = 1.18; f.z = 2.36; f.nose = 2.6; f.tail = 7.2; f.droop = .22; f.lift = .95; f.blunt = .46; f.end = .20; f.square = 2.6;
	{
		const Placed m(s, s.at.Moved({.6, 0, 0}));
		f.Skin(s, {-.20, .02}, [](int part, double) { return part == 0 ? Livery : Trim; });
		Put(s, f, {4.9, .78, -5.2, .78, -7.2, 1.5708, 4.4, 1.5708, &Livery});
		f.Windows(s, -2.4, 4.0, 1.05, .28, .30, .28, Black); f.Door(s, 4.9, 1.75, .9, 1.35, White, 1); f.Door(s, -3.4, 1.70, 1.3, 1.45, White, -1);
		f.Cockpit(s, 7.15, 1.0, Trim);
		/* The keel of a boat, with an edge that keeps the water down. */
		constexpr int N = 18;
		for (double k : {1.0, -1.0}) for (int i = 0; i < N; i++) {
			auto at = [&](int q, int row) { const double u = q / double(N), x = 7.2 - u * 11.2, w = std::pow(std::sin(Pi / 2 * std::min(1.0, u * 3.2 + .04)), .7) * (u > .7 ? 1 - (u - .7) * 1.7 : 1), up = std::pow(std::max(0.0, 1 - u * 3.4), 2) * .8 + (u > .7 ? (u - .7) * 1.9 : 0); return row == 0 ? V3{x, 0, .78 + up} : row == 1 ? V3{x, k * .98 * w, 1.10 + up * .7} : V3{x, k * 1.10 * w, 1.72 + up * .25}; };
			for (int row = 0; row < 2; row++) { const V3 n = Norm(row == 0 ? V3{.1, k * .35, -.9} : V3{.1, k * .97, -.2}); Facing(s, at(i, row), at(i + 1, row), at(i + 1, row + 1), at(i, row + 1), n, n, n, n, Livery); }
			s.Bar(at(i, 1), at(i + 1, 1), .03, .03, 6, Silver, false);
		}
	}
	/* A float on each side holds a wheel. */
	for (double k : {1.0, -1.0}) {
		s.Blob({1.1, k * 2.15, 1.18}, {1.75, .44, .50}, 30, Livery); s.Blob({1.1, k * 2.15, 1.36}, {1.55, .36, .38}, 26, Trim);
		const Slice v[] = {{{1.9, k * .9, 1.95}, 1.5, .22}, {{1.8, k * 2.1, 1.48}, 1.3, .18}}; Wing(s, v, {0, 0, 1}, Livery, Livery, Livery, Livery);
		const Placed c(s, FaceForward(s.at.Moved({3.9, k * .46, 3.82}))); s.Lathe({0, 0, 0}, {{.24, -3.0}, {.36, -2.4}, {.38, -.5}, {.33, 0}, {.25, -.03}, {.25, -.3}}, 22, Silver); s.Lathe({0, 0, 0}, {{.25, -.22}, {0, -.22}}, 20, Dark);
	}
	s.Blob({1.0, 0, 3.75}, {3.3, .74, .55}, 32, Livery);
	s.Lathe({1.3, 0, 4.1}, {{.40, 0}, {.26, .28}, {.18, .36}, {.16, .78}}, 20, Black);
	/* The tail bends up and carries the small rotor. */
	Fin(s, {-6.1, 0, 3.4}, 2.1, {-7.9, 0, 5.15}, 1.1, .26, {{.80, Livery}, {1, Trim}}); Emblem(s, {-7.75, 0, 4.15}, .38, .10);
	s.Bar({-8.0, 0, 4.75}, {-8.0, -.45, 4.75}, .09, .06, 12, Silver);
	{ const Slice v[] = {{{-7.1, -.05, 4.0}, 1.0, .10}, {{-7.3, -1.9, 4.0}, .7, .07}, {{-7.45, -2.1, 4.0}, .4, .04}}; Wing(s, v, {0, 0, 1}, Trim, Trim, Livery, Livery); }
	s.Bar({2.9, .9, 3.45}, {2.9, 1.75, 3.55}, .06, .05, 10, Black); s.Blob({2.9, 1.6, 3.48}, {.18, .14, .14}, 14, Made(Surface::Metal, 0xE8B23A, .5));
	TailWheel(s, -3.6, 1.9, 0);
	Lamps(s, p, .07);
}

void Hawkmoth(Shape &s)
{
	const PlanePlan &p = PlanOf(Plane::Hawkmoth);
	/* A cabin like a drop, and a thin arm for the tail. */
	Fuselage f; f.length = 9.4; f.wide = 1.16; f.tall = 1.16; f.z = 1.92; f.nose = 4.0; f.tail = 4.4; f.droop = .62; f.lift = .60; f.blunt = .78; f.end = .20; f.square = 2.3;
	{
		const Placed m(s, s.at.Moved({3.0, 0, 0}));
		f.Skin(s, {-.40}, [](int, double) { return Livery; });
		Put(s, f, {3.9, -1.3, -1.0, -1.3, -3.6, -.1, 3.2, -.42, &Trim}); Put(s, f, {-1.0, -.42, -2.0, -.42, -4.0, 1.3, -3.2, 1.3, &Trim});
		/* Large panes: one sheet of glass around the front, and two wide windows in each side. */
		for (double k : {.0, .5}) { f.Patch(s, 3.55 - k * 1.9, .46 - k * .1, 1.95 - k * 1.3, .50 - k * .2, 1.5 - k * 1.2, 1.15 - k * .5, 3.05 - k * 2.2, 1.45 - k * .7, .016, colour::Glass); }
		f.Patch(s, 3.60, .52, 2.9, .60, 2.2, 1.52, 2.95, 1.54, .022, colour::Glass);
		for (double x : {1.0, -.55}) { f.Patch(s, x + .72, .02, x - .72, .02, x - .72, .68, x + .66, .68, .012, Black); f.Patch(s, x + .62, .07, x - .62, .07, x - .62, .63, x + .56, .63, .020, colour::Glass); }
		f.Window(s, 3.35, -.35, .26, .13, Black);
	}
	s.Lathe({0, 0, 0}, {{0, 0}}, 3, Livery);
	s.Bar({-.9, 0, 2.55}, {-7.2, 0, 3.02}, .46, .20, 24, Livery);
	s.Blob({1.6, 0, 3.12}, {2.9, .80, .50}, 32, Livery);
	for (double k : {1.0, -1.0}) { const Placed c(s, FaceForward(s.at.Moved({2.9, k * .62, 3.10}))); s.Lathe({0, 0, 0}, {{.20, -.5}, {.26, 0}, {.18, -.02}, {0, -.2}}, 18, Dark); s.Bar({.0, .0, -3.2}, {.1, k * .14, -3.9}, .17, .19, 14, Black); }
	s.Lathe({1.55, 0, 3.5}, {{.32, 0}, {.20, .30}, {.14, .42}, {.12, .95}}, 20, Black);
	Fin(s, {-6.4, 0, 2.85}, 1.5, {-7.8, 0, 4.75}, .8, .20, {{.80, Livery}, {1, Trim}}); Emblem(s, {-7.65, 0, 3.85}, .30, .08);
	s.Bar({-7.75, 0, 4.25}, {-7.75, -.40, 4.25}, .07, .05, 12, Silver);
	BothWings(s, {{{-5.6, .05, 2.95}, .8, .09}, {{-5.8, 1.55, 2.95}, .6, .06}}, Trim, Trim, Livery, Livery);
	for (double k : {1.0, -1.0}) Fin(s, {-5.7, k * 1.55, 2.65}, .7, {-6.0, k * 1.55, 3.45}, .45, .05, {{1, Livery}});
	for (double k : {1.0, -1.0}) s.Blob({.6, k * 1.12, 1.30}, {1.35, .30, .30}, 24, Livery);
	Lamps(s, p, .06);
}

void Hummingbird(Shape &s)
{
	const PlanePlan &p = PlanOf(Plane::Hummingbird);
	Fuselage f; f.length = 17.4; f.wide = 1.18; f.tall = 1.22; f.z = 1.95; f.nose = 4.6; f.tail = 7.0; f.droop = .58; f.lift = .85; f.blunt = .74; f.end = .10; f.square = 2.3;
	f.Skin(s, {-.35}, [](int part, double) { return part == 0 ? Livery : Trim; });
	Put(s, f, {1.8, -.35, -8.2, -.35, -8.2, 1.5708, -5.4, 1.5708, &Livery, -1.5});
	f.Windows(s, -1.6, 3.8, 1.08, .30, .32, .29, Black); f.Door(s, 4.8, 1.2, .9, 1.45, White, 1); f.Cockpit(s, 7.3, 1.15, Trim);
	s.Blob({.5, 0, 3.15}, {2.6, .86, .40}, 28, Trim);
	BothWings(s, {{{1.7, .05, 3.35}, 2.3, .46}, {{1.5, 7.4, 3.55}, 1.9, .36}}, Silver, Silver, Silver, Livery);
	/* Tail with two fins. */
	BothWings(s, {{{-6.4, .05, 3.35}, 2.0, .22}, {{-6.9, 2.9, 3.5}, 1.5, .16}}, Trim, Trim, Silver, Livery);
	for (double k : {1.0, -1.0}) { Fin(s, {-6.5, k * 2.9, 3.2}, 1.9, {-7.6, k * 3.05, 5.7}, 1.0, .18, {{.84, Livery}, {1, Trim}}); Fin(s, {-6.8, k * 2.9, 3.55}, 1.6, {-7.2, k * 2.9, 2.7}, .9, .16, {{1, Livery}}); Emblem(s, {-7.75, k * 2.96, 4.5}, .36, .15); s.Blob({-.6, k * 1.10, 1.25}, {1.9, .42, .42}, 26, Livery); }
	Lamps(s, p, .07);
}
/** Engine at the tip of its wing. It looks forward, and turns around the wing. */
void TiltEngine(Shape &s)
{
	const Placed p(s, FaceForward(s.at));
	s.Lathe({0, 0, 0}, {{.20, -2.0}, {.42, -1.5}, {.56, -.6}, {.58, .5}, {.50, 1.5}, {.36, 1.85}, {.32, 1.9}, {0, 1.9}}, 30, Livery);
	s.Lathe({0, 0, 0}, {{.582, .52}, {.592, .56}, {.572, .95}, {.560, .99}}, 30, Trim);
	s.Lathe({0, 0, 0}, {{0, -1.85}, {.20, -2.0}}, 24, Dark);
	for (double k : {1.0, -1.0}) s.Blob({0, k * .50, 1.15}, {.20, .14, .34}, 16, Dark);
}

void Falcon(Shape &s)
{
	const PlanePlan &p = PlanOf(Plane::Falcon);
	Fuselage f; f.length = 61; f.wide = 1.55; f.tall = 1.70; f.z = 4.95; f.nose = 17; f.tail = 21; f.droop = .50; f.lift = .30; f.blunt = .86; f.end = .03; f.waist = .16; f.waist_x = -5;
	f.Skin(s, {-.35}, [](int, double x) { return x > 29.2 ? Black : Trim; });
	Put(s, f, {23.0, -1.5707, -16, -1.5707, -24, -.1, 12.0, -.35, &Livery}); Put(s, f, {-10, -.1, -29, .2, -29, 1.5708, -19, 1.5708, &Livery, 1.5});
	f.Windows(s, -9.5, 13.4, .96, .32, .15, .20, Silver); f.Door(s, 15.0, 4.25, .85, 1.7, White, 1); f.Door(s, 15.0, 4.25, .8, 1.5, White, -1); f.Door(s, -11.2, 4.6, .8, 1.5, White, 1);
	f.Cockpit(s, 22.4, 1.9, White);
	/* A wing like a gull's: steep at the body, and less steep outside. */
	const double z = 3.95;
	BothWings(s, {{{13.5, .05, z}, 32.0, 1.05}, {{10.2, 1.6, z}, 28.4, 1.0}, {{1.6, 4.0, z + .05}, 19.2, .80}, {{-3.4, 6.4, z + .15}, 13.4, .58}, {{-9.6, 11.4, z + .45}, 6.8, .34}, {{-14.6, 15.1, z + .75}, 2.6, .14}, {{-15.9, 15.9, z + .82}, 1.1, .05}}, Trim, Trim, Silver, Livery);
	for (const Jet &j : p.jets) { const double y = std::abs(j.at.y); Pylon(s, j, z + (y > 6 ? .25 : .05), 2.0, Trim); }
	Fin(s, {-15.0, 0, 5.9}, 10.5, {-23.6, 0, 11.0}, 3.0, .48, {{.80, Livery}, {1, Trim}}); Emblem(s, {-21.9, 0, 8.3}, .95, .22);
	BothWings(s, {{{-22.4, .05, 5.4}, 5.2, .36}, {{-26.4, 4.6, 5.4}, 1.8, .13}, {{-27.1, 5.0, 5.4}, .9, .05}}, Trim, Trim, Silver, Livery);
	s.Bar({29.9, 0, 4.1}, {30.45, 0, 4.1}, .04, .02, 8, Silver);
	Lamps(s, p, .11);
}

/* The Snowy owl is one wing. These are its cuts, from the middle to the tip. */
constexpr struct { double x, y, z, chord, thick; } OWL[] = {{20.6, 0, 5.1, 39.0, 5.9}, {20.0, 1.8, 5.1, 38.0, 5.8}, {17.2, 4.6, 5.1, 34.2, 5.1}, {12.0, 7.6, 5.0, 27.6, 3.9}, {5.6, 10.6, 4.9, 19.0, 2.4}, {.4, 14.0, 5.1, 12.6, 1.35}, {-6.6, 21.0, 5.9, 7.6, .75}, {-13.6, 28.2, 7.0, 3.6, .34}};
void SnowyOwl(Shape &s)
{
	const PlanePlan &p = PlanOf(Plane::SnowyOwl);
	std::vector<Slice> v; for (const auto &c : OWL) v.push_back({{c.x, c.y, c.z}, c.chord, c.thick});
	BothWings(s, v, Trim, Trim, Trim, Trim);
	/* A point on its back or belly: the same curve as Wing(). `y` from -28 to 28, and `u` how far behind the front edge, 0 to 1. */
	auto on = [&](double y, double u, double side, double lift) {
		const double a = std::abs(y); size_t i = 0; while (i + 2 < std::size(OWL) && OWL[i + 1].y < a) i++;
		const double t = (a - OWL[i].y) / (OWL[i + 1].y - OWL[i].y); auto mix = [&](double m, double n) { return m + (n - m) * t; };
		const double c = mix(OWL[i].chord, OWL[i + 1].chord), h = mix(OWL[i].thick, OWL[i + 1].thick), q = 2.969 * std::sqrt(u) - 1.26 * u - 3.516 * u * u + 2.843 * u * u * u - 1.015 * u * u * u * u;
		return V3{mix(OWL[i].x, OWL[i + 1].x) - u * c, y, mix(OWL[i].z, OWL[i + 1].z) + side * (q * h / 2 * (side > 0 ? 1.15 : .85) + lift)};
	};
	auto sheet = [&](double y0, double y1, double a0, double a1, double b0, double b1, double side, double lift, const Paint &paint) { // From u a0 to a1 at y0, and b0 to b1 at y1.
		/* The rows lie where Wing() has its own, so that nothing dips below the skin. */
		std::vector<double> cut{0, .05, .12, .25, .42, .60, .74, 1}; const int n = std::max(2, static_cast<int>(std::abs(y1 - y0) / .6));
		for (int i = 0; i < n; i++) { const double t0 = i / double(n), t1 = (i + 1) / double(n), m0 = (a0 + b0) / 2, m1 = (a1 + b1) / 2;
			for (int j = 0; j < 12; j++) { const double w0 = j / 12.0, w1 = (j + 1) / 12.0; auto at = [&](double t, double w) { const double lo = a0 + (b0 - a0) * t, hi = a1 + (b1 - a1) * t; return on(y0 + (y1 - y0) * t, lo + (hi - lo) * w, side, lift); };
				const V3 a = at(t0, w0), b = at(t1, w0), c = at(t1, w1), d = at(t0, w1); V3 o = Cross(c - a, d - b); if (Len(o) < 1e-12) continue; o = Norm(o); if (o.z * side < 0) o = -o; Facing(s, a, b, c, d, o, o, o, o, paint); (void)m0; (void)m1; }
		}
	};
	for (double k : {1.0, -1.0}) {
		/* Windshield, windows in the front edge, and the colour over the back and the outer wings. */
		sheet(k * .06, k * .92, .022, .058, .024, .060, 1, .05, colour::Glass); sheet(k * 1.0, k * 1.75, .026, .060, .034, .062, 1, .05, colour::Glass);
		for (int i = 0; i < 9; i++) { const double y = 2.4 + i * .56; sheet(k * y, k * (y + .36), .022, .036, .022, .036, 1, .05, colour::Glass); }
		sheet(k * .0, k * 10.6, .62, .97, .44, .97, 1, .06, Livery); sheet(k * .0, k * 10.6, .56, .59, .36, .40, 1, .06, Livery);
		sheet(k * 21, k * 28.1, .02, .97, .02, .97, 1, .03, Livery); sheet(k * 19.4, k * 20.3, .02, .97, .02, .97, 1, .03, Livery); sheet(k * 21, k * 28.1, .02, .97, .02, .97, -1, .03, Livery);
		/* Two fins on the back, and the tips of the wings. */
		const V3 foot = on(k * 8.6, .70, 1, -.3); Fin(s, foot, 6.6, {foot.x - 5.0, k * 9.7, 12.6}, 2.8, .46, {{.84, Livery}, {1, Trim}}); Emblem(s, {foot.x - 6.4, k * 9.25, 10.2}, .95, .32);
		const Slice t[] = {{{-13.6, k * 28.2, 7.0}, 3.6, .34}, {{-14.6, k * 29.3, 7.5}, 2.7, .24}, {{-16.2, k * 29.8, 8.9}, 1.6, .12}, {{-17.0, k * 29.95, 9.9}, .8, .04}}; Wing(s, t, Norm({0, -k, .6}), Livery, Livery, Livery, Livery);
		s.Beam({-12.6, k * 4.2, 6.6}, {-12.9, k * 4.2, 8.1}, {1, 0, 0}, 4.2, .42, Trim, .1); // Feet of the engines.
	}
	/* Its door, as a frame on the left shoulder. */
	{ const V3 d = p.door; s.Box({d.x - .55, d.y - .5, d.z}, {d.x + .55, d.y - .02, d.z + 2.0}, White, .08); s.Box({d.x - .16, d.y - .03, d.z + 1.35}, {d.x + .16, d.y, d.z + 1.68}, colour::Glass, .04); }
	Lamps(s, p, .13);
}

void WideWindows(Shape &s)
{
	const Liner &l = *LinerOf(Plane::Condor); const Fuselage f = BodyOf(l);
	f.Windows(s, -18.0, 21.6, .84, .30, .18, .26, Silver);
	for (double x : {7.0, -6.6, -19.2}) { f.Door(s, x, 5.15, 1.05, 2.0, White, 1); f.Door(s, x, 5.15, 1.05, 1.9, White, -1); }
}
void CargoDoor(Shape &s)
{
	const Liner &l = *LinerOf(Plane::Condor); const Fuselage f = BodyOf(l);
	f.Door(s, -12.5, 5.0, 3.9, 3.1, Trim, 1);
	/* A large mark of freight: three boxes that fly. */
	for (int i = 0; i < 3; i++) Put(s, f, {16.5 - i * 4.4, .02, 13.4 - i * 4.4, .02, 12.5 - i * 4.4, .62 - i * .08, 15.6 - i * 4.4, .62 - i * .08, &Livery});
}
void DoveNose(Shape &s)
{
	/* Its hinge is at the top of the cut. */
	const Liner &l = *LinerOf(Plane::Dove); Fuselage f = BodyOf(l); f.from = DOVE_CUT;
	const Placed at(s, s.at.Moved({-DOVE_CUT, 0, -DOVE_HINGE.z}));
	f.Skin(s, {-.85}, [](int part, double) { return part == 0 ? Livery : Trim; });
	Put(s, f, {9.7, .18, 8.1, .30, 7.9, .62, 9.5, .52, &Black}); Put(s, f, {9.72, .20, 9.3, .22, 9.2, 1.5708, 9.55, 1.5708, &Black});
	for (double k : {1.0, -1.0}) s.Blob({9.55, k * .62, 1.72}, {.16, .15, .10}, 14, colour::Light);
	const V3 n{-1, 0, 0}, m{DOVE_CUT, 0, 2.25}; for (int i = 0; i < 64; i++) Facing(s, f.P(DOVE_CUT, 2 * Pi * i / 64), f.P(DOVE_CUT, 2 * Pi * (i + 1) / 64), m, m, n, n, n, n, Made(Surface::Metal, 0xDAD3BF, .6));
}

/** Of 1 m from the middle to its shell, with its front at the origin. */
void Engine(Shape &s, int piece)
{
	const Jet j{{0, 0, 0}, 1, LengthOf(piece)};
	if (piece != piece::JET_THIN) JetEngine(s, j, Livery, Silver);
	else {
		const Placed p(s, FaceForward(s.at));
		s.Lathe({0, 0, 0}, {{.60, -6.6}, {.74, -6.2}, {.84, -5.2}, {.98, -4.2}, {1.0, -3.0}, {1.0, -1.2}, {.96, -.25}}, 32, Livery);
		s.Lathe({0, 0, 0}, {{.96, -.25}, {.90, -.02}, {.82, .03}, {.76, -.02}, {.74, -.3}, {.74, -.55}}, 32, Silver); s.Lathe({0, 0, 0}, {{.74, -.55}, {0, -.55}}, 28, Dark);
		for (int i = 0; i < 14; i++) { const double a = 2 * Pi * i / 14; s.Beam({.2 * std::cos(a), .2 * std::sin(a), -.5}, {.73 * std::cos(a), .73 * std::sin(a), -.5}, Norm({-std::sin(a), std::cos(a), .9}), .18, .02, Silver, .002); }
		s.Lathe({0, 0, 0}, {{.24, -.5}, {.18, -.25}, {.08, -.12}, {0, -.1}}, 18, Silver); s.Lathe({0, 0, 0}, {{0, -6.4}, {.60, -6.6}}, 28, Dark);
		for (double z : {-1.3, -4.2}) s.Lathe({0, 0, 0}, {{1.0, z - .06}, {1.014, z - .04}, {1.014, z + .04}, {1.0, z + .06}}, 32, Silver);
		s.Lathe({0, 0, 0}, {{1.0, -2.5}, {1.016, -2.46}, {1.016, -1.9}, {1.0, -1.86}}, 32, Trim);
	}
	if (piece == piece::JET_TEETH) {
		/* Teeth along the back of the shell, which make the jet less loud. */
		const double r = .745, x = -LengthOf(piece) * .80;
		for (int i = 0; i < 14; i++) { const double a = 2 * Pi * i / 14, b = a + 2 * Pi / 14, m = (a + b) / 2; auto q = [&](double t, double rr, double xx) { return V3{xx, rr * std::cos(t), rr * std::sin(t)}; }; const V3 o = Norm({-.2, std::cos(m), std::sin(m)}); Facing(s, q(a, r, x), q(b, r, x), q(m, r * .95, x - .30), q(m, r * .95, x - .30), o, o, o, o, Livery); Facing(s, q(a, r - .01, x), q(b, r - .01, x), q(m, r * .95 - .01, x - .30), q(m, r * .95 - .01, x - .30), -o, -o, -o, -o, Dark); }
	}
}

} // namespace

void MakePlaneNew(Shape &s, int index)
{
	switch (index) {
		case piece::SPARROW: Sparrow(s); break;
		case piece::PELICAN: Pelican(s); break;
		case piece::MAYFLY: Mayfly(s); break;
		case piece::HAWKMOTH: Hawkmoth(s); break;
		case piece::FALCON: Falcon(s); break;
		case piece::HUMMINGBIRD: Hummingbird(s); break;
		case piece::SNOWY_OWL: SnowyOwl(s); break;
		case piece::WIDE_WINDOWS: WideWindows(s); break;
		case piece::CARGO_DOOR: CargoDoor(s); break;
		case piece::PELICAN_LEFT: PelicanNose(s, 1); break;
		case piece::PELICAN_RIGHT: PelicanNose(s, -1); break;
		case piece::DOVE_NOSE: DoveNose(s); break;
		case piece::TILT_ENGINE: TiltEngine(s); break;
		case piece::JET_ROUND: case piece::JET_THIN: case piece::JET_TEETH: Engine(s, index); break;
		case piece::PROP_SIX: case piece::PROP_EIGHT: case piece::ROTOR_FIVE: case piece::GEAR_SIX: MakePlane(s, index); break;
		default: for (const Liner &l : Liners()) if (BodyPiece(l.plane) == index) MakeLiner(s, l); break;
	}
}

} // namespace rv::art
