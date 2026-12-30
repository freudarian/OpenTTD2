// Riverfold: what lies in the yards of industries, animals, and crops on the fields.
#include "kit.h"
#include "rvart/industry.h"
#include "rvart/safe.h"

namespace rv::art {

void Loft(Shape &s, const std::vector<LoftCut> &cut, int sides, const SafeFunction<Paint(V3)> &paint)
{
	constexpr int STEPS = 9;
	const int n = static_cast<int>(cut.size()), rows = (n - 1) * STEPS;
	auto slice = [&](double t) { // A smooth curve through the slices.
		const int i = std::clamp(static_cast<int>(t), 0, n - 2);
		const double f = t - i;
		auto way = [&](auto get) {
			const double p0 = get(cut[std::max(i - 1, 0)]), p1 = get(cut[i]), p2 = get(cut[i + 1]), p3 = get(cut[std::min(i + 2, n - 1)]);
			return p1 + .5 * f * (p2 - p0 + f * (2 * p0 - 5 * p1 + 4 * p2 - p3 + f * (3 * (p1 - p2) + p3 - p0)));
		};
		return LoftCut{way([](const LoftCut &q) { return q.x; }), way([](const LoftCut &q) { return q.z; }), std::max(.004, way([](const LoftCut &q) { return q.wide; })), std::max(.004, way([](const LoftCut &q) { return q.up; })), std::max(.004, way([](const LoftCut &q) { return q.down; }))};
	};
	auto at = [&](double row, double i) { const LoftCut q = slice(row / STEPS); const double a = 2 * Pi * i / sides, c = std::cos(a), d = std::sin(a); return V3{q.x, q.wide * c, q.z + (d > 0 ? q.up : q.down) * d}; };
	auto out = [&](double row, double i) {
		const double a = std::max(row - .5, 0.0), b = std::min(row + .5, static_cast<double>(rows));
		return Norm(Cross(at(row, i + .5) - at(row, i - .5), at(b, i) - at(a, i)) * -1.0);
	};
	const double turn = Dot(out(rows * .5, 0), {0, 1, 0}) > 0 ? 1 : -1;
	for (int row = 0; row < rows; row++) for (int i = 0; i < sides; i++) {
		const V3 p[] = {at(row, i), at(row, i + 1), at(row + 1, i + 1), at(row + 1, i)}, m[] = {out(row, i) * turn, out(row, i + 1) * turn, out(row + 1, i + 1) * turn, out(row + 1, i) * turn};
		s.Quad({p[0], p[1], p[2], p[3]}, {m[0], m[1], m[2], m[3]}, paint((p[0] + p[2]) * .5));
	}
	for (double end : {0.0, static_cast<double>(rows)}) {
		const V3 mid{slice(end / STEPS).x, 0, slice(end / STEPS).z}, n0{end == 0 ? -1.0 : 1.0, 0, 0};
		for (int i = 0; i < sides; i++) { const V3 a = at(end, i), b = at(end, i + 1); if (end == 0) s.Tri(mid, b, a, n0, n0, n0, paint(mid)); else s.Tri(mid, a, b, n0, n0, n0, paint(mid)); }
	}
}

namespace {

using namespace colour;

const Paint Stuff = Made(Surface::Stone, 0xFFFFFF, .85, true), Straw = Made(Surface::Leaf, 0xE2B658, .85), Linen = Made(Surface::Cloth, 0xDCC79C, .9), Earth = Made(Surface::Plain, 0x7A573C, .95);

const Paint Coat = Made(Surface::Cloth, 0xFFFFFF, .85, true), Pale = Made(Surface::Cloth, 0xF7F0E2, .85), Pink = Made(Surface::Cloth, 0xE8B6A2, .7), Hoof = Made(Surface::Plain, 0x3B322C, .6);

/** Patches on a cow. */
Paint Patch(V3 p, double shift)
{
	const double v = std::sin(p.x * 3.1 + shift) + std::sin(p.y * 4.3 + p.x * 1.7 + shift * 2) + std::sin(p.z * 4.1 - p.x * 1.3 + shift);
	return v > .15 && p.z > .62 ? Coat : Pale;
}

void Cow(Shape &s, bool lying)
{
	/* 2.2 m long, with its head to x. The head and the tail are pieces of their own. */
	const double drop = lying ? -.62 : 0;
	Loft(s, {{-1.02, 1.12 + drop, .10, .14, .16}, {-.95, 1.10 + drop, .27, .28, .30}, {-.62, 1.08 + drop, .37, .34, .36}, {-.1, 1.05 + drop, .41, .33, .42}, {.38, 1.07 + drop, .36, .32, .39}, {.72, 1.10 + drop, .28, .32, .36}, {.92, 1.18 + drop, .16, .24, .28}}, 48, [&](V3 p) { p.z -= drop; return Patch(p, 1.3); });
	if (lying) {
		for (double k : {-1.0, 1.0}) {
			const V3 front[] = {{.45, k * .20, .28}, {.70, k * .25, .22}, {.92, k * .28, .13}, {1.12, k * .29, .07}}, back[] = {{-.75, k * .26, .26}, {-.52, k * .38, .20}, {-.28, k * .46, .12}, {-.05, k * .50, .07}};
			s.Tube(front, .11, .06, 10, Pale);
			s.Tube(back, .13, .06, 10, Pale);
		}
		return;
	}
	for (double x : {-.74, .60}) for (double k : {-1.0, 1.0}) {
		const bool back = x < 0;
		const V3 leg[] = {{x, k * .21, 1.0}, {x + (back ? .05 : .01), k * .22, .72}, {x + (back ? -.06 : .0), k * .21, .47}, {x + (back ? -.03 : 0), k * .21, .24}, {x, k * .21, .10}};
		s.Tube(leg, back ? .15 : .12, .055, 12, Pale);
		s.Lathe({x + .01, k * .21, 0}, {{0, 0}, {.085, 0}, {.078, .06}, {.062, .12}, {0, .12}}, 12, Hoof);
		s.Blob({x + (back ? -.06 : 0), k * .21, .46}, {.075, .072, .08}, 10, Pale);
	}
	s.Blob({-.42, 0, .66}, {.19, .16, .13}, 14, Pink);
	for (double x : {-.48, -.36}) for (double y : {-.07, .07}) s.Bar({x, y, .56}, {x, y, .49}, .022, .016, 7, Pink);
}

void CowHead(Shape &s)
{
	/* Neck and head. It turns around the y axis at the shoulder, so that the cow can graze. */
	auto skin = [](V3 p) { return std::abs(p.y) < .055 && p.x > .35 ? Pale : p.x > .68 ? Pink : Coat; };
	Loft(s, {{-.16, -.02, .15, .20, .24}, {.05, .06, .15, .19, .21}, {.26, .17, .13, .15, .16}, {.40, .25, .14, .12, .15}, {.54, .20, .13, .11, .13}, {.68, .10, .095, .09, .10}, {.78, .05, .10, .08, .09}, {.84, .03, .06, .05, .05}}, 22, skin);
	for (double k : {-1.0, 1.0}) {
		const V3 horn[] = {{.36, k * .09, .35}, {.36, k * .17, .40}, {.39, k * .20, .48}, {.42, k * .19, .54}};
		s.Tube(horn, .030, .010, 8, Made(Surface::Plain, 0xE9DDC0, .5));
		s.Blob({.34, k * .22, .27}, {.045, .12, .06}, 10, Coat);
		s.Blob({.51, k * .125, .25}, {.026, .018, .028}, 8, Made(Surface::Glass, 0x15100D, .1));
		s.Blob({.84, k * .045, .06}, {.014, .016, .014}, 6, Hoof);
	}
	/* Bell on a strap. */
	s.Lathe({.16, 0, -.18}, {{.055, 0}, {.05, .03}, {.035, .08}, {0, .09}}, 10, Brass);
	std::vector<V3> strap;
	for (int i = 0; i <= 16; i++) { const double t = 2 * Pi * i / 16; strap.push_back({.15 - .06 * std::sin(t), .160 * std::cos(t), .115 + .20 * std::sin(t)}); }
	s.Tube(strap, .014, .014, 6, Made(Surface::Cloth, 0xA8402F, .7));
}

void CowTail(Shape &s)
{
	/* Hangs from its root. Here y points to the back of the cow, so that the tail sways to both sides around y. */
	const V3 tail[] = {{0, 0, 0}, {0, .07, -.02}, {0, .10, -.14}, {0, .10, -.40}, {0, .09, -.60}};
	s.Tube(tail, .032, .018, 8, Pale);
	s.Blob({0, .09, -.68}, {.045, .045, .11}, 10, Coat);
}

/** A sheep 1.3 m long, without its head. The head turns around the y axis at the neck. */
void Sheep(Shape &s)
{
	Random r(6840);
	const Paint wool = Made(Surface::Cloth, 0xFFFFFF, .95, true), leg = Made(Surface::Cloth, 0x3A3230, .9);
	s.Blob({0, 0, .66}, {.58, .30, .30}, 18, wool);
	for (int i = 0; i < 70; i++) { const double t = i * 2.4, q = -1 + 2 * (i + .5) / 70, w = std::sqrt(1 - q * q); const V3 n{q, w * std::cos(t), w * std::sin(t)}; if (n.z < -.8) continue; const double k = r.In(.085, .125); s.Blob({n.x * .56, n.y * .29, .66 + n.z * .29}, {k, k, k}, 7, Vary(wool, r, .05)); }
	for (double x : {-.34, .34}) for (double k : {-1.0, 1.0}) { s.Bar({x, k * .15, .50}, {x, k * .15, .05}, .05, .035, 8, leg); s.Bar({x + .01, k * .15, .06}, {x + .01, k * .15, 0}, .035, .045, 8, Made(Surface::Plain, 0x231F1D, .7)); }
	s.Blob({-.60, 0, .66}, {.07, .06, .12}, 8, wool);
}
void SheepHead(Shape &s)
{
	const Paint wool = Made(Surface::Cloth, 0xFFFFFF, .95, true), face = Made(Surface::Cloth, 0x3A3230, .9);
	s.Blob({.06, 0, .06}, {.16, .13, .16}, 12, wool); s.Blob({.20, 0, .17}, {.12, .10, .11}, 12, wool);
	Loft(s, {{.16, .15, .07, .08, .08}, {.26, .13, .075, .08, .08}, {.38, .06, .055, .06, .06}, {.46, .02, .045, .045, .045}, {.48, .01, .02, .02, .02}}, 14, [=](V3) { return face; });
	for (double k : {-1.0, 1.0}) { s.Blob({.21, k * .14, .15}, {.035, .075, .03}, 8, face); s.Blob({.31, k * .066, .16}, {.018, .012, .018}, 6, Made(Surface::Plain, 0xF2E6C8, .4)); s.Blob({.316, k * .073, .16}, {.009, .007, .012}, 6, Made(Surface::Plain, 0x141210, .3)); }
}
void Pig(Shape &s)
{
	const Paint skin = Made(Surface::Cloth, 0xFFFFFF, .8, true), nose = Made(Surface::Cloth, 0xD98A80, .7);
	Loft(s, {{-.66, .55, .04, .07, .06}, {-.60, .54, .17, .19, .18}, {-.40, .52, .25, .25, .26}, {-.05, .50, .27, .25, .28}, {.28, .52, .24, .23, .25}, {.46, .52, .18, .20, .20}, {.60, .47, .13, .15, .14}, {.72, .41, .085, .09, .08}, {.80, .39, .075, .075, .07}}, 20, [=](V3) { return skin; });
	s.Bar({.79, 0, .385}, {.82, 0, .38}, .075, .072, 14, nose); for (double k : {-1.0, 1.0}) { s.Bar({.815, k * .028, .385}, {.824, k * .028, .385}, .014, .014, 8, Made(Surface::Plain, 0x5A2F2A, .7)); const V3 ear[] = {{0, k > 0 ? .04 : -.16, 0}, {0, k > 0 ? .16 : -.04, 0}, {0, k * .13, -.17}}; const Placed p(s, s.at.Moved({.52, 0, .72}).Tipped(-.5)); std::vector<V3> o(ear, ear + 3); std::reverse(o.begin(), o.end()); s.Plate(o, -.01, .01, nose); }
	for (double k : {-1.0, 1.0}) s.Blob({.66, k * .10, .53}, {.014, .012, .016}, 6, Made(Surface::Plain, 0x141210, .3));
	for (double x : {-.42, .36}) for (double k : {-1.0, 1.0}) { s.Bar({x, k * .14, .36}, {x, k * .14, .06}, .075, .045, 9, skin); s.Bar({x, k * .14, .07}, {x + .01, k * .14, 0}, .045, .05, 9, Made(Surface::Plain, 0x6A4A42, .7)); }
	std::vector<V3> tail; for (int i = 0; i <= 14; i++) tail.push_back({-.66 - i * .009, .045 * std::cos(i * .9), .60 + .045 * std::sin(i * .9)}); s.Tube(tail, .016, .008, 6, skin);
}

void Hen(Shape &s)
{
	Random r(6800);
	Loft(s, {{-.24, .34, .02, .05, .02}, {-.17, .28, .06, .08, .06}, {-.02, .23, .10, .09, .10}, {.09, .26, .08, .09, .09}, {.15, .35, .045, .07, .06}, {.18, .42, .035, .035, .04}, {.215, .42, .008, .01, .01}}, 16, [](V3 p) { return p.x > .2 ? Brass : Coat; });
	for (int i = 0; i < 3; i++) s.Blob({.13 + i * .022, 0, .462 - i * .006}, {.014, .008, .022}, 6, Made(Surface::Cloth, 0xC8372D, .6));
	for (double k : {-1.0, 1.0}) { s.Bar({.0, k * .04, 0}, {-.01, k * .04, .16}, .008, .010, 5, Made(Surface::Plain, 0xE59A3A, .6)); s.Box({-.02, k * .04 - .025, 0}, {.05, k * .04 + .025, .012}, Made(Surface::Plain, 0xE59A3A, .6), .004); s.Blob({.185, k * .030, .435}, {.007, .005, .007}, 5, Hoof); }
}

void Paving(Shape &s)
{
	/* 2 m by 2 m of worn stones. Each side fits to the next one. */
	Random r(6810);
	constexpr int ROWS = 12;
	s.Quad({-1, -1, .0}, {1, -1, .0}, {1, 1, .0}, {-1, 1, .0}, Earth.Times(1.1));
	for (int row = 0; row < ROWS; row++) {
		const double x = -1 + row * 2.0 / ROWS;
		for (int i = 0; i < 8; i++) {
			const double y = -1 + (i + (row % 2) * .5) * .25, deep = r.In(.012, .04);
			if (y + .25 > 1.001) { s.Box({x + .006, y + .006, -.05}, {x + .16, 1 - .001, deep}, Vary(Rubble, r, .12), .02); s.Box({x + .006, -1 + .001, -.05}, {x + .16, -1 + .119, deep}, Vary(Rubble, r, .12), .02); }
			else s.Box({x + .006, y + .006, -.05}, {x + .16, y + .244, deep}, Vary(Rubble, r, .12), .02);
		}
	}
	for (int i = 0; i < 26; i++) { const double x = r.Around(.95), y = r.Around(.95), u = r.Around(.5), v = r.Around(.5); Leaf(s, {x, y, .01}, Norm({u, v, 1}), Norm({v, 1, 0}), r.In(.05, .11), .018, Green); }
}

void Rails(Shape &s)
{
	/* 2 m of a narrow track along y, .6 m wide. */
	Random r(6820);
	for (int i = 0; i < 3; i++) { const double y = -.67 + i * .67; s.Box({-.48 + r.Around(.03), y - .08, -.03}, {.48 + r.Around(.03), y + .08, .065}, Vary(Oak, r, .12), .015); }
	for (double k : {-1.0, 1.0}) { s.Box({k * .30 - .035, -1, .06}, {k * .30 + .035, 1, .075}, Iron, .003); s.Box({k * .30 - .012, -1, .07}, {k * .30 + .012, 1, .13}, Iron, .003); s.Box({k * .30 - .022, -1, .125}, {k * .30 + .022, 1, .15}, Zinc, .006); }
}

void Tub(Shape &s)
{
	/* Small wagon full of goods. It rolls along y. */
	Random r(6830);
	const V3 side[] = {{0, -.40, .38}, {0, .40, .38}, {0, .62, 1.05}, {0, -.62, 1.05}};
	const Paint steel = Made(Surface::Metal, 0x6E4A3A, .7);
	s.Plate(side, -.46, .46, steel);
	s.Box({-.50, -.67, 1.0}, {.50, .67, 1.08}, steel.Times(1.3), .02);
	for (double y : {-.25, .25}) for (double k : {-1.0, 1.0}) s.Beam({k * .47, y, .40}, {k * .47, y * 1.5, 1.02}, {0, 1, 0}, .07, .03, steel.Times(1.3), .008);
	s.Box({-.30, -.62, .26}, {.30, .62, .38}, Iron, .02);
	for (double y : {-.32, .32}) {
		s.Bar({-.36, y, .29}, {.36, y, .29}, .025, .025, 8, Iron);
		for (double k : {-1.0, 1.0}) s.Bar({k * .30 - .03, y, .29}, {k * .30 + .03, y, .29}, .14, .14, 18, Iron);
	}
	for (double k : {-1.0, 1.0}) s.Bar({0, k * .62, .32}, {0, k * .76, .32}, .05, .06, 10, Iron);
	for (int i = 0; i < 170; i++) {
		const double x = r.Around(.42), y = r.Around(.58), z = 1.06 + .20 * (1 - std::abs(x) / .45) * (1 - std::abs(y) / .62), size = r.In(.05, .10);
		V3 p[4];
		for (int k = 0; k < 4; k++) { const double t = k * Pi / 2 + i, u = r.In(.8, 1.2); p[k] = V3{x, y, z} + V3{std::cos(t), std::sin(t), 0} * (size * u); }
		const V3 top = V3{x, y, z + size};
		for (int k = 0; k < 4; k++) s.Tri(p[k], p[(k + 1) % 4], top, Vary(Stuff, r, .15));
	}
}

/** A full sack that stands at a place. */
void OneSack(Shape &s, V3 at, double yaw, double lean, Random &r)
{
	const Placed placed(s, s.at.Moved(at).Turned(yaw).Tipped(lean));
	const Paint p = Vary(Linen, r, .07);
	const double q[] = {.0, .20, .27, .28, .26, .22, .10, .07, .13, .0}, z[] = {.0, .0, .10, .30, .52, .66, .76, .80, .90, .86};
	auto on = [&](int k, double t) { const double wide = 1 + .06 * std::sin(t * 3 + k); return V3{q[k] * std::cos(t) * .78 * wide, q[k] * std::sin(t) * wide, z[k] + .02 * std::sin(t * 2 + k)}; };
	for (int k = 0; k < 9; k++) for (int i = 0; i < 16; i++) { const double t = 2 * Pi * i / 16, u = 2 * Pi * (i + 1) / 16; s.Quad(on(k, t), on(k, u), on(k + 1, u), on(k + 1, t), p); }
	s.Lathe({0, 0, .775}, {{.075, 0}, {.095, .0}, {.095, .03}, {.075, .03}}, 12, Made(Surface::Cloth, 0xA8402F, .8));
	s.Box({.19, -.09, .24}, {.232, .09, .42}, Made(Surface::Cloth, 0x3F6E7A, .8), .01);
}

void Hay(Shape &s)
{
	/* Bales in a stack, of 2.4 m by 1.8 m. */
	Random r(6840);
	auto bale = [&](V3 at, double yaw) {
		const Placed placed(s, s.at.Moved(at).Turned(yaw));
		const Paint p = Vary(Straw, r, .08);
		s.Box({-.28, -.58, 0}, {.28, .58, .46}, p.Times(.85), .05);
		for (double y : {-.28, .28}) s.Box({-.292, y - .012, -.004}, {.292, y + .012, .472}, Made(Surface::Cloth, 0xA8402F, .8), .004);
		for (int i = 0; i < 230; i++) { // Straws that stick out.
			const double u = r.Around(1), v = r.In(0, 1), a = r.Around(.8), b = r.Around(.8);
			const int side = r.Below(5);
			const V3 n = side == 0 ? V3{1, 0, 0} : side == 1 ? V3{-1, 0, 0} : side == 2 ? V3{0, 1, 0} : side == 3 ? V3{0, -1, 0} : V3{0, 0, 1};
			const V3 q = side < 2 ? V3{n.x * .275, u * .55, v * .45} : side < 4 ? V3{u * .26, n.y * .575, v * .45} : V3{u * .26, (v * 2 - 1) * .55, .455};
			Leaf(s, q, Norm(n * .5 + V3{a, b, a * b}), Norm(n + V3{.01, .02, .03}), r.In(.08, .17), .016, Vary(Straw, r, .15));
		}
	};
	for (int i = 0; i < 4; i++) bale({-.90 + i * .60, 0, 0}, r.Around(.05));
	for (int i = 0; i < 3; i++) bale({-.60 + i * .60, .03, .46}, r.Around(.09));
	bale({-.25, 0, .92}, .12);
	bale({1.0, 1.05, 0}, 1.1);
}

void Trough(Shape &s)
{
	Random r(6850);
	for (double k : {-1.0, 1.0}) s.Box({k * .28 - .05, -1.1, .12}, {k * .28 + .05, 1.1, .55}, Vary(Pine, r, .08), .02);
	for (double k : {-1.0, 1.0}) s.Box({-.34, k * 1.05 - .05, .10}, {.34, k * 1.05 + .05, .60}, Vary(Oak, r, .08), .02);
	s.Box({-.28, -1.05, .10}, {.28, 1.05, .20}, Oak, .01);
	s.Quad({-.24, -1, .46}, {.24, -1, .46}, {.24, 1, .46}, {-.24, 1, .46}, Made(Surface::Glass, 0x4E95A8, .06));
	for (double y : {-.7, .7}) s.Box({-.30, y - .07, 0}, {.30, y + .07, .12}, Oak, .015);
	const V3 pipe[] = {{0, 1.25, 0}, {0, 1.25, .75}, {0, 1.21, .86}, {0, 1.10, .90}, {0, 1.0, .88}, {0, .95, .80}};
	s.Tube(pipe, .03, .025, 8, Iron);
}

void Fence(Shape &s)
{
	/* 3 m along y, with a post at each end that the next one shares. */
	Random r(6860);
	for (double y : {-1.5, 0.0}) { s.Box({-.07, y - .07, -.5}, {.07, y + .07, 1.18 + r.Around(.03)}, Vary(Oak.Times(1.3), r, .1), .02); }
	for (double z : {.36, .70, 1.03}) for (int i = 0; i < 2; i++) { const double tilt = r.Around(.025), more = r.Around(.02); s.Beam({.09, -1.55 + i * 1.5, z + tilt}, {.09, -1.55 + (i + 1) * 1.5 + .06, z + more}, {1, 0, 0}, .045 + i * .004, .12, Vary(Pine.Times(1.05), r, .1), .012); }
}

void CartWheel(Shape &s, V3 at, double q)
{
	std::vector<V3> rim;
	for (int i = 0; i <= 28; i++) { const double t = 2 * Pi * i / 28; rim.push_back(at + V3{0, q * std::cos(t), q * std::sin(t)}); }
	s.Tube(rim, .045, .045, 8, Made(Surface::Wood, 0xA8402F, .7));
	for (int i = 0; i < 10; i++) { const double t = 2 * Pi * i / 10; s.Bar(at, at + V3{0, q * std::cos(t), q * std::sin(t)}, .028, .022, 7, Made(Surface::Wood, 0xA8402F, .7), false); }
	s.Bar(at - V3{.12, 0, 0}, at + V3{.12, 0, 0}, .085, .07, 14, Oak);
}

void Cart(Shape &s)
{
	/* Farm cart, 3 m long along y, with its shafts on the ground. */
	Random r(6870);
	const Paint blue = Made(Surface::Wood, 0x4F7F92, .7);
	for (double k : {-1.0, 1.0}) { CartWheel(s, {k * .86, 0, .62}, .57); s.Beam({k * .38, -1.3, .80}, {k * .34, 2.75, .05}, {1, 0, 0}, .08, .10, Oak, .015); }
	s.Bar({-.86, 0, .62}, {.86, 0, .62}, .045, .045, 8, Iron);
	const Placed placed(s, s.at.Moved({0, 0, .74}).Rolled(-.165));
	for (int i = 0; i < 6; i++) s.Box({-.62 + i * .207, -1.35, .05}, {-.62 + (i + 1) * .207 - .008, 1.25, .10}, Vary(Oak.Times(1.3), r, .1), .008);
	for (double k : {-1.0, 1.0}) {
		for (int i = 0; i < 2; i++) s.Box({k * .66 - .025, -1.38, .10 + i * .24}, {k * .66 + .025, 1.28, .32 + i * .24}, Vary(blue, r, .06), .01);
		for (double y : {-1.25, -.4, .4, 1.15}) s.Box({k * .70 - .03, y - .035, .04}, {k * .70 + .03, y + .035, .66}, Oak, .01);
	}
	for (double y : {-1.36, 1.26}) for (int i = 0; i < 2; i++) s.Box({-.64, y - .025, .10 + i * .24}, {.64, y + .025, .32 + i * .24}, Vary(blue, r, .06), .01);
	for (int i = 0; i < 1300; i++) { const double x = r.Around(.6), y = r.Around(1.22), h = .55 * (1 - x * x / .5) * (1 - y * y / 2.2), u = r.Around(1), v = r.Around(1); Leaf(s, {x, y, .45 + h * r.In(.75, 1.05)}, Norm({x + u, y * .5 + v, .55}), Norm({x * .8, y * .4, 1.2}), r.In(.16, .32), .035, Vary(Straw, r, .16)); }
	for (int i = 0; i < 8; i++) s.Blob({(i % 2 - .5) * .5, -.95 + (i / 2) * .6, .36}, {.40, .42, .34}, 10, Straw.Times(.7));
}

/** Stems in rows on 4 m by 4 m. */
void Grain(Shape &s, bool ripe)
{
	Random r(ripe ? 6890 : 6880);
	constexpr int ROWS = 12;
	const Paint ear = ripe ? Made(Surface::Leaf, 0xE8B64A, .8) : Made(Surface::Leaf, 0x8FB04A, .8), stem = ripe ? Made(Surface::Leaf, 0xC79A44, .85) : Made(Surface::Leaf, 0x5F9438, .8);
	for (int row = 0; row < ROWS; row++) {
		const double x = -2 + (row + .5) * 4 / ROWS;
		s.Quad({x - .167, -2, .005}, {x + .167, -2, .005}, {x + .167, 2, .005}, {x - .167, 2, .005}, Vary(ripe ? Earth.Times(1.15) : Earth.Times(.9), r, .05));
		for (int i = 0; i < 30; i++) for (int k = 0; k < (ripe ? 5 : 4); k++) {
			const double px = x + r.Around(.10), y = -2 + (i + r.Unit()) * 4 / 30, high = (ripe ? .82 : .62) * r.In(.82, 1.12), a = r.In(0, 2 * Pi), lean = r.In(.05, .22) + (ripe ? .10 : 0);
			const V3 foot{px, y, 0}, way = Norm({std::cos(a) * lean + .05, std::sin(a) * lean, 1}), tip = foot + way * high;
			const V3 across = Norm(Cross(way, {std::sin(a * 3), std::cos(a * 3), 0})) * .012, front = Norm(Cross(across, way));
			const Paint p = Vary(stem, r, .10);
			s.Tri(foot - across, foot + across, tip, front, front, front, p);
			if (!ripe) { for (int l = 0; l < 2; l++) { const double t = a + l * 2.6; Leaf(s, foot + way * (high * (.35 + l * .25)), Norm({std::cos(t), std::sin(t), .9}), Norm({-std::cos(t), -std::sin(t), .9}), .26, .030, Vary(stem.Times(1.12), r, .10)); } if (k > 1) continue; }
			/* The ear nods a little. */
			const V3 nod = Norm(way + V3{std::cos(a) * .7, std::sin(a) * .7, -.15});
			s.Bar(tip - nod * .02, tip + nod * (ripe ? .11 : .08), .022, .010, 4, Vary(ear, r, .12), false);
			if (ripe) Leaf(s, tip + nod * .05, nod, Norm({-std::cos(a), -std::sin(a), 1}), .15, .030, Vary(ear.Times(1.08), r, .12));
		}
	}
}

void Furrows(Shape &s, bool stubble)
{
	/* 4 m by 4 m of ridges, or what is left after the harvest. */
	Random r(stubble ? 6900 : 6910);
	const int rows = stubble ? 12 : 9, parts = 16;
	const double step = 4.0 / rows, high = stubble ? .03 : .13;
	const Paint soil = stubble ? Made(Surface::Plain, 0xB08B54, .95) : Made(Surface::Plain, 0x74502F, .95);
	auto top = [&](int i) { return high * (1 + .18 * std::sin(i * 2 * Pi / parts * 3) + .12 * std::sin(i * 2 * Pi / parts * 5)); };
	for (int row = 0; row < rows; row++) for (int i = 0; i < parts; i++) {
		const double x = -2 + row * step, a = -2 + i * 4.0 / parts, b = a + 4.0 / parts, za = top(i), zb = top((i + 1) % parts);
		s.Quad({x, a, .01}, {x + step * .5, a, za}, {x + step * .5, b, zb}, {x, b, .01}, Vary(soil.Times(.86), r, .08));
		s.Quad({x + step * .5, a, za}, {x + step, a, .01}, {x + step, b, .01}, {x + step * .5, b, zb}, Vary(soil, r, .08));
	}
	if (!stubble) { for (int i = 0; i < 150; i++) { const double x = r.Around(1.95), y = r.Around(1.95), q = r.In(.03, .075); s.Blob({x, y, .05}, {q, q * 1.2, q}, 6, Vary(soil, r, .12)); } return; }
	for (int row = 0; row < rows; row++) for (int i = 0; i < 90; i++) {
		const double x = -2 + (row + .5) * step + r.Around(.07), y = r.Around(2), u = r.Around(.25), v = r.Around(.25), h = r.In(.09, .19);
		const V3 foot{x, y, 0}, tip = foot + V3{u * h, v * h, h}, w{.010, .006 * (i % 2 * 2 - 1), 0};
		const V3 n = Norm(Cross(w, tip - foot));
		s.Quad({foot - w, foot + w, tip + w, tip - w}, {n, n, n, n}, Vary(Straw, r, .14));
	}
	for (int i = 0; i < 260; i++) { const double x = r.Around(1.9), y = r.Around(1.9), a = r.In(0, 2 * Pi); Leaf(s, {x, y, .06}, {std::cos(a), std::sin(a), 0}, {0, 0, 1}, r.In(.12, .28), .016, Vary(Straw, r, .16)); }
}

void Stook(Shape &s)
{
	/* Sheaves that stand against each other. */
	Random r(6920);
	for (int i = 0; i < 7; i++) {
		const double t = i * 2 * Pi / 7;
		const V3 foot{.42 * std::cos(t), .42 * std::sin(t), 0}, top{.08 * std::cos(t), .08 * std::sin(t), 1.15};
		s.Bar(foot, Mix(foot, top, .62), .17, .10, 10, Straw.Times(.72));
		s.Bar(Mix(foot, top, .56), Mix(foot, top, .62), .125, .12, 10, Made(Surface::Cloth, 0xB98A3E, .9));
		for (int k = 0; k < 110; k++) {
			const double a = r.In(0, 2 * Pi), q = std::sqrt(r.Unit());
			const V3 off{std::cos(a) * q, std::sin(a) * q, 0};
			const V3 low = foot + off * .19, mid = Mix(foot, top, .6) + off * .10, high = Mix(foot, top, 1.05) + off * .26;
			const V3 n = Norm(off + V3{std::cos(t), std::sin(t), .2}), w = Norm(Cross(mid - low, n)) * .013;
			s.Quad({low - w, low + w, mid + w, mid - w}, {n, n, n, n}, Vary(Straw, r, .14));
			Leaf(s, mid, Norm(high - mid), Norm(n + V3{0, 0, .01}), Len(high - mid), .036, Vary(Straw.Times(1.08), r, .14));
		}
	}
}

void Scarecrow(Shape &s)
{
	Random r(6930);
	s.Bar({0, 0, -.3}, {0, 0, 1.75}, .035, .03, 8, Oak);
	s.Bar({0, -.75, 1.35}, {0, .75, 1.38}, .028, .028, 8, Oak);
	const Paint coat = Made(Surface::Cloth, 0x3F6E7A, .9), trousers = Made(Surface::Cloth, 0x8A5A3C, .9);
	s.Lathe({0, 0, .70}, {{.24, 0}, {.21, .25}, {.20, .5}, {.15, .70}, {.05, .76}}, 14, coat);
	for (double k : {-1.0, 1.0}) { const V3 arm[] = {{0, k * .10, 1.36}, {0, k * .35, 1.38}, {.01, k * .60, 1.36}}; s.Tube(arm, .09, .10, 10, coat); const V3 leg[] = {{0, k * .09, .80}, {.02, k * .12, .50}, {.03, k * .13, .22}}; s.Tube(leg, .10, .09, 10, trousers); }
	for (int i = 0; i < 90; i++) { const double k = i % 2 == 0 ? 1 : -1, u = r.Around(.7), v = r.Around(.7); const V3 at = i % 3 == 0 ? V3{.03, k * .13, .22} : V3{.01, k * .60, 1.36}; const V3 way = i % 3 == 0 ? V3{u, v, -1} : V3{u, k, v}; Leaf(s, at, Norm(way), Norm(Cross(way, {.3, .2, .9})), r.In(.12, .24), .02, Vary(Straw, r, .14)); }
	s.Blob({0, 0, 1.63}, {.15, .14, .17}, 16, Linen);
	s.Lathe({0, 0, 1.72}, {{.0, 0}, {.32, -.02}, {.33, .01}, {.17, .04}, {.14, .20}, {.08, .25}, {0, .26}}, 18, Straw.Times(.85));
	s.Lathe({0, 0, 1.755}, {{.172, 0}, {.180, .0}, {.165, .05}, {.155, .05}}, 18, Made(Surface::Cloth, 0xA8402F, .8));
	for (double y : {-.055, .055}) s.Bar({.13, y, 1.66}, {.152, y, 1.66}, .018, .018, 8, Iron);
	s.Bar({.12, 0, 1.61}, {.24, 0, 1.60}, .022, .004, 8, Made(Surface::Plain, 0xE07B35, .7));
	s.Lathe({0, 0, 1.44}, {{.10, 0}, {.15, .02}, {.13, .06}, {.09, .07}}, 14, Made(Surface::Cloth, 0xC8372D, .8));
}

} // namespace

void MakeWorksYard(Shape &s, int i)
{
	Random r(6780);
	switch (i) {
		case piece::PAVING: Paving(s); break;
		case piece::RAILS: Rails(s); break;
		case piece::TUB_COAL: Tub(s); break;
		case piece::SACKS:
			for (int k = 0; k < 4; k++) OneSack(s, {r.Around(.04), -.85 + k * .56, 0}, r.Around(.5), r.Around(.08), r);
			for (int k = 0; k < 2; k++) OneSack(s, {.55 + r.Around(.04), -.5 + k * .62, 0}, r.Around(.5), r.Around(.10), r);
			OneSack(s, {.05, -.28, .72}, .4, .12, r);
			{ const Placed placed(s, s.at.Moved({.95, .95, .24}).Turned(.5).Tipped(Pi / 2)); OneSack(s, {0, 0, 0}, 0, 0, r); }
			break;
		case piece::SACK: OneSack(s, {0, 0, -.88}, 0, 0, r); s.Bar({0, 0, -.06}, {0, 0, .25}, .014, .014, 6, Pine); break;
		case piece::HAY: Hay(s); break;
		case piece::TROUGH: Trough(s); break;
		case piece::FENCE: Fence(s); break;
		case piece::CART: Cart(s); break;
		case piece::COW: Cow(s, false); break;
		case piece::COW_LYING: Cow(s, true); break;
		case piece::COW_HEAD: CowHead(s); break;
		case piece::COW_TAIL: CowTail(s); break;
		case piece::HEN: Hen(s); break;
		case piece::SHEEP: Sheep(s); break;
		case piece::SHEEP_HEAD: SheepHead(s); break;
		case piece::PIG: Pig(s); break;
		case piece::CROP_GREEN: Grain(s, false); break;
		case piece::CROP_RIPE: Grain(s, true); break;
		case piece::STUBBLE: Furrows(s, true); break;
		case piece::FURROWS: Furrows(s, false); break;
		case piece::STOOK: Stook(s); break;
		default: Scarecrow(s); break;
	}
}

} // namespace rv::art
