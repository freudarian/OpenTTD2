// Riverfold: bays for modern flats, glass towers and the supermarket, and what stands on their roofs.
#include "kit.h"
#include "rvart/town.h"

namespace rv::art {

namespace {

using namespace colour;

constexpr double HALF = CITY_BAY / 2, THICK = .3, DEEP = -.16;
const Paint Plain = Made(Surface::Plaster, 0xFFFFFF, .85, true), Tinted = Made(Surface::Plain, 0xFFFFFF, .5, true), Warm = Made(Surface::Wood, 0xC79158, .7), Dark = Made(Surface::Plain, 0x2A2420, .95), Bronze = Made(Surface::Metal, 0x5A5149, .45), Pale = Made(Surface::Metal, 0xE8E4DA, .4), Steel = Made(Surface::Metal, 0xAAB4B8, .35);

struct Hole { double l, h, z0, z1; };

void Skin(Shape &s, double high, const Hole *o)
{
	s.Quad({-THICK, HALF, 0}, {-THICK, -HALF, 0}, {-THICK, -HALF, high}, {-THICK, HALF, high}, Dark);
	if (o == nullptr) { s.Quad({0, -HALF, 0}, {0, HALF, 0}, {0, HALF, high}, {0, -HALF, high}, Plain); return; }
	if (o->l > -HALF) s.Quad({0, -HALF, 0}, {0, o->l, 0}, {0, o->l, high}, {0, -HALF, high}, Plain);
	if (o->h < HALF) s.Quad({0, o->h, 0}, {0, HALF, 0}, {0, HALF, high}, {0, o->h, high}, Plain);
	if (o->z0 > 0) s.Quad({0, o->l, 0}, {0, o->h, 0}, {0, o->h, o->z0}, {0, o->l, o->z0}, Plain);
	s.Quad({0, o->l, o->z1}, {0, o->h, o->z1}, {0, o->h, high}, {0, o->l, high}, Plain);
	const Paint in = Plain.Times(.9);
	s.Quad({DEEP, o->l, o->z0}, {0, o->l, o->z0}, {0, o->h, o->z0}, {DEEP, o->h, o->z0}, in);
	s.Quad({0, o->l, o->z1}, {DEEP, o->l, o->z1}, {DEEP, o->h, o->z1}, {0, o->h, o->z1}, in);
	s.Quad({DEEP, o->l, o->z0}, {DEEP, o->l, o->z1}, {0, o->l, o->z1}, {0, o->l, o->z0}, in);
	s.Quad({0, o->h, o->z0}, {0, o->h, o->z1}, {DEEP, o->h, o->z1}, {DEEP, o->h, o->z0}, in);
}

/** Large panes in a thin frame. `cuts` are the places of the bars, from 0 to 1. */
void Panes(Shape &s, const Hole &o, std::initializer_list<double> cuts, Random &r, const Paint &frame, bool blinds = true)
{
	const double x = DEEP + .02, w = o.h - o.l;
	double from = 0;
	auto pane = [&](double to) {
		const double a = o.l + w * from, b = o.l + w * to, t = r.Around(.008);
		s.Quad({x + t, a, o.z0}, {x - t, b, o.z0}, {x - t, b, o.z1}, {x + t, a, o.z1}, Vary(Glass, r, .2));
		/* A blind behind some of them, drawn on the glass. */
		if (blinds && r.Chance(.45)) { const double z = o.z1 - (o.z1 - o.z0) * r.In(.18, .5); s.Quad({x + .012, a, z}, {x + .012, b, z}, {x + .012, b, o.z1}, {x + .012, a, o.z1}, Made(Surface::Glass, 0xC9BFA8, .35)); }
		from = to;
	};
	for (double c : cuts) { pane(c); const double y = o.l + w * c; s.Box({DEEP, y - .025, o.z0 + .05}, {DEEP + .08, y + .025, o.z1 - .05}, frame, .006); }
	pane(1);
	for (double y : {o.l + .025, o.h - .025}) s.Box({DEEP, y - .025, o.z0}, {DEEP + .09, y + .025, o.z1}, frame, .006);
	for (double z : {o.z0 + .025, o.z1 - .025}) s.Box({DEEP, o.l + .05, z - .025}, {DEEP + .088, o.h - .05, z + .025}, frame, .006);
}

/** Leaves that hang over an edge along y. */
void Hanging(Shape &s, double x, double y0, double y1, double z, int count, double fall, Random &r)
{
	for (int i = 0; i < count; i++) {
		const double y = r.In(y0, y1), low = z - r.In(-.18, fall), t = r.Around(.9);
		Leaf(s, {x + r.In(-.08, .05), y, low}, Norm({r.In(.2, .8), std::sin(t), r.In(-.9, .5)}), {1, 0, .4}, r.In(.13, .20), .07, Vary(i % 4 == 0 ? DeepGreen : Green, r, .18));
	}
	for (int i = 0; i < count / 14; i++) Bloom(s, {x + .08, r.In(y0, y1), z - r.In(-.16, fall * .6)}, {.8, 0, .5}, .07, Made(Surface::Leaf, i % 2 == 0 ? 0xE9566A : 0xF6D36B, .7));
}

void Upper(Shape &s, int kind)
{
	Random r(13000 + kind);
	Hole o{-.95, .95, .80, 2.65};
	if (kind == 2) o = {-1.38, 1.38, .32, 2.75};
	if (kind == 3) o = {-1.36, 1.36, .10, 2.75};
	Skin(s, CITY_FLOOR, kind == 0 ? nullptr : &o);
	/* A joint at each floor. */
	s.Box({-.01, -HALF, .0}, {.035, HALF, .12}, Plain.Times(.92), .012);
	if (kind == 0) { for (int i = 0; i < 6; i++) s.Box({-.01, -.62 + i * .25, .5}, {.06, -.62 + i * .25 + .14, 2.8}, Vary(Warm, r, .08), .012); return; }
	if (kind == 1) {
		s.Box({-.02, o.l - .10, o.z0 - .10}, {.13, o.h + .10, o.z0}, Pale, .015);
		Panes(s, o, {.62}, r, Bronze);
		for (int i = 0; i < 4; i++) s.Box({-.01, o.h + .13 + i * .11, o.z0 - .1}, {.045, o.h + .13 + i * .11 + .075, o.z1}, Vary(Warm, r, .08), .01);
		return;
	}
	if (kind == 2) {
		for (double y : {o.l - .05, o.h + .05}) s.Box({-.02, y - .05, o.z0 - .1}, {.16, y + .05, o.z1 + .1}, Pale, .012);
		for (double z : {o.z0 - .05, o.z1 + .05}) s.Box({-.02, o.l, z - .05}, {.158, o.h, z + .05}, Pale, .012);
		Panes(s, o, {.25, .75}, r, Bronze);
		return;
	}
	/* Deep balcony with round corners, wood below its edge, plants, and a sunshade. */
	Panes(s, o, {.33, .66}, r, Bronze);
	constexpr double OUT = 1.5, WIDE = 1.5, Q = .42;
	std::vector<V3> edge;
	edge.push_back({-.02, -WIDE, 0});
	for (int i = 0; i <= 8; i++) { const double t = -Pi / 2 + Pi / 2 * i / 8; edge.push_back({OUT - Q + Q * std::cos(t), -WIDE + Q + Q * std::sin(t), 0}); }
	for (int i = 0; i <= 8; i++) { const double t = Pi / 2 * i / 8; edge.push_back({OUT - Q + Q * std::cos(t), WIDE - Q + Q * std::sin(t), 0}); }
	edge.push_back({-.02, WIDE, 0});
	const V3 mid{.6, 0, 0};
	auto up = [](V3 p, double z) { return V3{p.x, p.y, z}; };
	for (size_t i = 0; i + 1 < edge.size(); i++) {
		const V3 a = edge[i], b = edge[i + 1];
		s.Tri(up(mid, .06), up(a, .06), up(b, .06), Warm);
		s.Tri(up(mid, -.14), up(b, -.14), up(a, -.14), Plain);
		s.Quad(up(a, -.14), up(b, -.14), up(b, .06), up(a, .06), Plain);
	}
	/* Railing of bars of wood, and a rail on top. */
	std::vector<V3> rail;
	for (const V3 &p : edge) rail.push_back({p.x, p.y, 1.05});
	s.Tube(rail, .035, .035, 8, Bronze);
	for (size_t i = 0; i + 1 < edge.size(); i++) {
		const double length = Len(edge[i + 1] - edge[i]);
		const int count = std::max(1, static_cast<int>(length / .125));
		for (int k = 0; k < count; k++) { const V3 p = Mix(edge[i], edge[i + 1], (k + .5) / count), way = Norm(edge[i + 1] - edge[i]); s.Beam(up(p, .08) , up(p, 1.03), way, .085, .025, Vary(Warm, r, .09), .006); }
	}
	s.Box({OUT - .46, -1.02, .06}, {OUT - .12, 1.02, .42}, Pale, .03);
	Hanging(s, OUT - .02, -1.05, 1.05, .98, 230, .62, r);
	for (int i = 0; i < 90; i++) { const double y = r.Around(1.0); Leaf(s, {OUT - .30 + r.Around(.12), y, .42 + r.In(0, .5)}, Norm({r.Around(.5), r.Around(.5), 1}), {1, 0, 0}, .24, .06, Vary(Green, r, .2)); }
	/* Chair and small table. */
	s.Lathe({.62, -.55, .06}, {{.16, 0}, {.03, .02}, {.03, .52}, {.27, .54}, {.27, .57}, {0, .57}}, 16, Pale);
	s.Box({.40, .15, .44}, {.84, .60, .49}, Warm, .02);
	s.Box({.40, .56, .49}, {.84, .61, .95}, Warm, .02);
	for (double x : {.43, .81}) for (double y : {.18, .57}) s.Bar({x, y, .06}, {x, y, .45}, .015, .015, 6, Bronze);
}

void Base(Shape &s, int kind)
{
	Random r(13100 + kind);
	Hole o{-1.0, 1.0, 1.0, 3.0};
	if (kind == 2) o = {-1.42, 1.42, 0, 3.35};
	if (kind == 3) o = {-1.5, 1.5, .28, 3.35};
	if (kind == 4) o = {-1.35, 1.35, 0, 2.75};
	Skin(s, CITY_BASE, kind == 0 ? nullptr : &o);
	auto foot = [&](double a, double b) { s.Box({-.02, a, 0}, {.06, b, .27}, Limestone, .015); };
	if (kind == 2 || kind == 4) { foot(-HALF, o.l); foot(o.h, HALF); } else foot(-HALF, HALF);
	s.Box({-.02, -HALF, 3.72}, {.10, HALF, 3.98}, Plain.Times(.95), .02);
	if (kind == 0) { for (int i = 0; i < 9; i++) s.Box({-.01, -1.18 + i * .27, .5}, {.055, -1.18 + i * .27 + .18, 3.3}, Vary(Warm, r, .08), .012); return; }
	if (kind == 1) { Panes(s, o, {.5}, r, Bronze); s.Box({-.02, o.l - .1, .9}, {.13, o.h + .1, 1.0}, Pale, .015); return; }
	if (kind == 4) {
		for (int i = 0; i < 9; i++) s.Box({DEEP, o.l + .01, .03 + i * .302}, {DEEP + .07, o.h - .01, .03 + i * .302 + .29}, Vary(Tinted, r, .03), .02);
		for (int i = 0; i < 4; i++) s.Box({DEEP + .06, o.l + .18 + i * .62, 2.15}, {DEEP + .085, o.l + .18 + i * .62 + .48, 2.38}, Glass, .01);
		return;
	}
	if (kind == 3) {
		Panes(s, o, {.34, .67}, r, Bronze, false);
		s.Box({-.02, -HALF, 3.35}, {.09, HALF, 3.72}, Tinted, .02);
		for (int i = 0; i < 7; i++) { const double y = -1.2 + i * .4; const double h = .22 + .09 * (i % 3); s.Box({DEEP + .035, y - .12, .30}, {DEEP + .10, y + .12, .30 + h}, Made(Surface::Plain, i % 3 == 0 ? 0xE9566A : i % 3 == 1 ? 0xF5B93A : 0x4FB3A6, .5), .02); }
		return;
	}
	/* Doors that slide, below a thin roof. */
	Panes(s, o, {.25, .5, .75}, r, Bronze, false);
	for (double k : {-1.0, 1.0}) s.Bar({DEEP + .12, k * .10, .8}, {DEEP + .12, k * .10, 1.6}, .018, .018, 8, Steel);
	s.Box({-.02, -1.56, 3.36}, {1.55, 1.56, 3.54}, Tinted, .04);
	for (double k : {-1.0, 1.0}) s.Bar({1.35, k * 1.36, -.2}, {1.35, k * 1.36, 3.37}, .05, .05, 12, Bronze);
	for (int i = 0; i < 3; i++) s.Blob({.8, -.9 + i * .9, 3.35}, {.10, .10, .04}, 12, Light);
	s.Box({-.2, -1.5, -.25}, {1.6, 1.5, .02}, Limestone.Times(.95), .02);
}

void Corner(Shape &s)
{
	s.Box({-.26, -.26, 0}, {.045, .045, CITY_FLOOR}, Plain, .03);
}

void Edge(Shape &s, bool corner)
{
	if (corner) { s.Box({-.24, -.24, .0}, {.07, .07, .92}, Plain, .02); s.Box({-.28, -.28, .92}, {.11, .11, 1.0}, Pale, .015); return; }
	s.Box({-.22, -HALF, .0}, {.05, HALF, .92}, Plain, .012);
	s.Box({-.26, -HALF, .92}, {.09, HALF, .995}, Pale, .012);
}

/* Glass tower: a floor is a band of glass between thin fins. */
void GlassBay(Shape &s, int kind)
{
	Random r(13200 + kind);
	const double high = kind == 2 ? CITY_FLOOR : CITY_BASE;
	s.Quad({-THICK, HALF, 0}, {-THICK, -HALF, 0}, {-THICK, -HALF, high}, {-THICK, HALF, high}, Dark);
	constexpr int N = 2;
	for (int i = 0; i < N; i++) {
		const double a = -HALF + CITY_BAY * i / N, b = a + CITY_BAY / N, t = r.Around(.012);
		if (kind == 2) {
			s.Quad({-.05 + t, a, .55}, {-.05 - t, b, .55}, {-.05 - t, b, high}, {-.05 + t, a, high}, Vary(Glass, r, .18));
			s.Box({-.08, a + .03, .06}, {.0, b - .03, .56}, Tinted, .02);
			if (i == 0) s.Quad({-.03, a, 2.35}, {-.03, b, 2.35}, {-.03, b, 3.2}, {-.03, a, 3.2}, Made(Surface::Glass, 0xC9BFA8, .35));
		} else s.Quad({-.05 + t, a, 0}, {-.05 - t, b, 0}, {-.05 - t, b, high}, {-.05 + t, a, high}, Vary(Glass, r, .18));
		s.Box({-.08, a - (i == 0 ? 0 : .03), 0}, {.14, a + .03, high}, Pale, .012);
	}
	s.Box({-.08, HALF - .03, 0}, {.138, HALF, high}, Pale, .012);
	s.Box({-.08, -HALF + .03, high - .10}, {.10, HALF - .03, high + .04}, Pale, .012);
	if (kind == 2) return;
	s.Box({-.08, -HALF + .03, 2.75}, {.05, HALF - .03, 2.85}, Pale, .01);
	if (kind == 0) { s.Box({-.08, -HALF + .03, 0}, {.12, HALF - .03, .32}, Limestone, .02); return; }
	/* Round door that turns, and a roof of glass. */
	s.Lathe({.35, 0, 0}, {{1.12, 0}, {1.12, .08}, {1.05, .10}}, 36, Steel);
	s.Lathe({.35, 0, .08}, {{1.03, 0}, {1.03, 2.5}}, 36, Glass);
	s.Lathe({.35, 0, 2.55}, {{1.03, 0}, {1.2, .03}, {1.2, .28}, {0, .32}}, 36, Pale);
	for (int i = 0; i < 8; i++) { const double t = Pi * 2 * i / 8 + .2; s.Bar({.35 + 1.05 * std::cos(t), 1.05 * std::sin(t), .06}, {.35 + 1.05 * std::cos(t), 1.05 * std::sin(t), 2.58}, .03, .03, 8, Steel); }
	s.Box({.0, -2.4, 3.05}, {2.6, 2.4, 3.13}, Made(Surface::Glass, 0x9CC4C8, .1), .02);
	for (double y : {-2.3, -.8, .8, 2.3}) s.Beam({.0, y, 3.02}, {2.55, y, 3.02}, {0, 1, 0}, .06, .12, Pale, .01);
	for (double y : {-2.3, 2.3}) s.Bar({.0, y, 3.9}, {2.3, y, 3.12}, .022, .022, 8, Steel);
	s.Box({.0, -1.6, -.25}, {2.6, 1.6, .02}, Limestone, .02);
}

/** Round corner. The wall before it ends at 0, 0 with x outwards, and the next one starts at -Q, Q. */
void GlassCorner(Shape &s, int kind)
{
	Random r(13220 + kind);
	constexpr double Q = GLASS_ROUND;
	constexpr int N = 4, M = 3;
	const double high = kind == 0 ? CITY_BASE : CITY_FLOOR;
	auto at = [](double t, double grow, double z) { const double a = Pi / 2 * t; return V3{-Q + (Q + grow) * std::cos(a), (Q + grow) * std::sin(a), z}; };
	auto strip = [&](double grow, double z0, double z1, const Paint &p, bool vary = false) {
		for (int i = 0; i < N * M; i++) {
			const double t = static_cast<double>(i) / (N * M), u = (i + 1.0) / (N * M);
			auto n = [](double w) { const double a = Pi / 2 * w; return V3{std::cos(a), std::sin(a), 0}; };
			Random same(i / M * 7 + 5);
			s.Quad({at(t, grow, z0), at(u, grow, z0), at(u, grow, z1), at(t, grow, z1)}, {n(t), n(u), n(u), n(t)}, vary ? Vary(p, same, .18) : p);
		}
	};
	auto lid = [&](double in, double out, double z, bool up, const Paint &p) { for (int i = 0; i < N * M; i++) { const double t = static_cast<double>(i) / (N * M), u = (i + 1.0) / (N * M); if (up) s.Quad(at(t, in, z), at(t, out, z), at(u, out, z), at(u, in, z), p); else s.Quad(at(u, in, z), at(u, out, z), at(t, out, z), at(t, in, z), p); } };
	auto ring = [&](double out, double z0, double z1, const Paint &p) { strip(out, z0, z1, p); lid(-.1, out, z1, true, p); lid(-.1, out, z0, false, p); };
	if (kind == 3) { strip(.05, -2, 0, Rubble); return; }
	if (kind == 2) { ring(.05, 0, .92, Plain); for (int i = 0; i < N * M; i++) { const double t = static_cast<double>(i) / (N * M), u = (i + 1.0) / (N * M); s.Quad(at(u, -.22, 0), at(t, -.22, 0), at(t, -.22, .92), at(u, -.22, .92), Plain); } lid(-.26, .09, .995, true, Pale); strip(.09, .92, .995, Pale); lid(0, .09, .92, false, Pale); return; }
	if (kind == 0) { strip(-.05, .30, high, Glass, true); ring(.12, 0, .32, Limestone); ring(.05, 2.75, 2.85, Pale); }
	else { strip(-.05, .55, high, Glass, true); ring(0, .06, .56, Tinted); }
	ring(.10, high - .10, high + .04, Pale);
	for (int i = 1; i < N; i++) { const double t = static_cast<double>(i) / N; Frame f; f.o = at(t, 0, 0); f = f.Turned(Pi / 2 * t); const Placed placed(s, Frame{s.at.At(f.o), s.at.Way(f.x), s.at.Way(f.y), s.at.Way(f.z)}); s.Box({-.08, -.03, 0}, {.14, .03, high}, Pale, .012); }
}

void LiftRail(Shape &s)
{
	/* 4 m of a frame for a lift, on a wall. */
	for (double k : {-1.0, 1.0}) { s.Box({.0, k * 1.15 - .08, 0}, {.22, k * 1.15 + .08, 4}, Steel, .012); s.Bar({1.75, k * 1.15, 0}, {1.75, k * 1.15, 4}, .06, .06, 10, Steel, false); }
	s.Box({.0, -1.07, .02}, {.12, 1.07, .16}, Steel, .01);
	for (double k : {-1.0, 1.0}) { s.Bar({.12, k * 1.15, .09}, {1.75, k * 1.15, .09}, .04, .04, 8, Steel); s.Bar({.12, k * 1.15, .1}, {1.75, k * 1.15, 3.9}, .022, .022, 6, Steel); }
	s.Bar({1.75, -1.15, .09}, {1.75, 1.15, .09}, .04, .04, 8, Steel);
}

void LiftCar(Shape &s)
{
	s.Lathe({.92, 0, 0}, {{0, 0}, {.5, .02}, {.74, .18}, {.74, .32}}, 32, Pale);
	s.Lathe({.92, 0, .32}, {{.72, 0}, {.72, 2.0}}, 32, Made(Surface::Glass, 0x9CC4C8, .1));
	s.Lathe({.92, 0, 2.32}, {{.74, 0}, {.74, .12}, {.55, .3}, {.2, .42}, {0, .44}}, 32, Made(Surface::Plain, 0xE9566A, .4));
	for (int i = 0; i < 8; i++) { const double t = 2 * Pi * i / 8; s.Bar({.92 + .735 * std::cos(t), .735 * std::sin(t), .3}, {.92 + .735 * std::cos(t), .735 * std::sin(t), 2.34}, .022, .022, 6, Pale); }
	s.Lathe({.92, 0, 2.18}, {{.735, 0}, {.745, .02}, {.745, .12}, {.735, .13}}, 32, Light);
}

void Planter(Shape &s)
{
	/* Box of 1.9 m with bushes, tall grass and flowers. */
	Random r(13300);
	s.Box({-.42, -.95, 0}, {.42, .95, .50}, Warm, .02);
	for (int i = 0; i < 3; i++) for (double x : {-.43, .43}) s.Box({x - .02, -.96, .04 + i * .16}, {x + .02, .96, .04 + i * .16 + .13}, Vary(Warm, r, .1), .01);
	s.Box({-.36, -.89, .44}, {.36, .89, .515}, Soil, .01);
	const std::vector<Lobe> lobes{{{0, -.55, .82}, {.34, .36, .34}}, {{.05, .12, .74}, {.30, .32, .27}}};
	std::vector<V3> forks;
	for (const Lobe &l : lobes) { const V3 to = l.c - V3{0, 0, l.r.z * .3}; Branch(s, {0, l.c.y, .4}, to, .03, .015, .05, 6, Bark, r); forks.push_back(to); }
	Foliage(s, lobes, forks, {Made(Surface::Leaf, 0x3F6F33, .75), Made(Surface::Leaf, 0x5E8F35, .75), Made(Surface::Leaf, 0x9CB84E, .7), .5, 1.2, .11, .07, .24, 14}, Bark, r);
	for (int i = 0; i < 46; i++) { const double t = r.In(0, 6.28); Leaf(s, {r.Around(.15), .66 + r.Around(.16), .5}, Norm({std::cos(t) * .35, std::sin(t) * .35, 1}), {std::cos(t), std::sin(t), 0}, r.In(.5, .95), .035, Vary(Made(Surface::Leaf, 0xA9B65A, .8), r, .15)); }
	for (int i = 0; i < 12; i++) Bloom(s, {r.Around(.3), .12 + r.Around(.3), 1.0 + r.Around(.05)}, {r.Around(.3), 0, 1}, .09, Made(Surface::Leaf, i % 2 == 0 ? 0xF29AC0 : 0xF6D36B, .7));
}

void Parasol(Shape &s)
{
	const Paint cloth = Made(Surface::Cloth, 0xFFFFFF, .85, true), light = Made(Surface::Cloth, 0xFBF3E2, .85);
	s.Lathe({0, 0, 0}, {{.3, 0}, {.28, .08}, {.05, .12}}, 18, Iron);
	s.Bar({0, 0, .1}, {0, 0, 2.55}, .025, .025, 8, Warm);
	constexpr int N = 16;
	for (int i = 0; i < N; i++) {
		const double a = 2 * Pi * i / N, b = 2 * Pi * (i + 1) / N;
		const V3 top{0, 0, 2.55}, p{1.35 * std::cos(a), 1.35 * std::sin(a), 2.0}, q{1.35 * std::cos(b), 1.35 * std::sin(b), 2.0}, d{0, 0, -.15}, in{0, 0, -.012};
		const Paint c = i % 2 == 0 ? cloth : light;
		s.Tri(top, p, q, c); s.Tri(q + in, p + in, top + in, c.Times(.8)); s.Quad(p + d, q + d, q, p, c);
	}
	s.Lathe({0, 0, 0}, {{.52, .70}, {.55, .72}, {.55, .75}, {0, .76}}, 28, White);
	for (int i = 0; i < 3; i++) {
		const Placed placed(s, s.at.Turned(i * 2 * Pi / 3 + .4));
		s.Lathe({.85, 0, .43}, {{.21, 0}, {.21, .04}, {0, .045}}, 18, Warm);
		for (int k = 0; k < 4; k++) { const double t = Pi / 4 + k * Pi / 2; s.Bar({.85 + .19 * std::cos(t), .19 * std::sin(t), 0}, {.85 + .15 * std::cos(t), .15 * std::sin(t), .44}, .014, .014, 6, Iron); }
	}
	for (int i = 0; i < 2; i++) s.Lathe({.18 - i * .4, .15 * (i * 2 - 1), .755}, {{.035, 0}, {.045, .09}, {.04, .10}, {0, .08}}, 10, i == 0 ? White : Made(Surface::Plain, 0xE9566A, .4));
}

void SunPanels(Shape &s)
{
	/* Two panels of 2 m that look along x. */
	const Placed placed(s, s.at.Moved({0, 0, .55}).Tipped(-(Pi / 2 - .55)));
	s.Box({-.03, -1.0, -.55}, {.02, 1.0, .55}, Pale, .01);
	for (int i = 0; i < 2; i++) for (int a = 0; a < 5; a++) for (int b = 0; b < 5; b++) { const double y = -.96 + i * .98 + a * .188, z = -.50 + b * .20; s.Box({.018, y, z}, {.028, y + .178, z + .19}, Made(Surface::Glass, 0x1E3558, .12), .003); }
	for (double y : {-.8, .8}) s.Bar({-.02, y, .35}, {-.75, y, -.10}, .02, .02, 6, Steel);
}

void MarketSign(Shape &s)
{
	/* A large basket with fruit on two posts, on the edge of a roof. */
	Random r(13320);
	for (double y : {-1.3, 1.3}) s.Box({-.5, y - .08, 0}, {-.34, y + .08, 1.6}, Steel, .015);
	std::vector<V3> disc;
	for (int i = 0; i < 40; i++) { const double t = 2 * Pi * i / 40; disc.push_back({0, 1.75 * std::cos(t), 2.1 + 1.75 * std::sin(t)}); }
	s.Plate(disc, -.36, -.05, Tinted);
	for (int i = 0; i < 40; i++) { const V3 a = disc[i], b = disc[(i + 1) % 40]; s.Beam({-.03, a.y * .97, 2.1 + (a.z - 2.1) * .97}, {-.03, b.y * .97, 2.1 + (b.z - 2.1) * .97}, {1, 0, 0}, .12, .10, White, .02); }
	const V3 basket[] = {{0, -.68, .95}, {0, .68, .95}, {0, 1.0, 1.85}, {0, -1.0, 1.85}};
	s.Plate(basket, -.05, .22, Made(Surface::Wood, 0xE8B96B, .7));
	for (int i = 0; i < 3; i++) s.Box({.20, -.70 - i * .11, 1.12 + i * .25}, {.27, .70 + i * .11, 1.22 + i * .25}, Made(Surface::Wood, 0xC98F45, .7), .03);
	s.Box({-.02, -1.08, 1.83}, {.30, 1.08, 1.99}, Made(Surface::Wood, 0xC98F45, .7), .04);
	const uint32_t fruit[] = {0xE0452F, 0xF6B53A, 0x7DB548, 0x9A4FA0, 0xF08A3C};
	for (int i = 0; i < 5; i++) s.Blob({.12, -.72 + i * .36, 2.12 + (i % 2) * .14}, {.18, .25, .25}, 18, Made(Surface::Plain, fruit[i], .4));
	for (int i = 0; i < 3; i++) Leaf(s, {.2, -.5 + i * .45, 2.4}, Norm({.2, i - 1.0, 1.4}), {1, 0, 0}, .55, .20, Green);
	std::vector<V3> grip;
	for (int i = 0; i <= 20; i++) { const double t = Pi * i / 20; grip.push_back({.02, .98 * std::cos(t), 1.95 + 1.25 * std::sin(t)}); }
	s.Tube(grip, .06, .06, 10, Made(Surface::Wood, 0xC98F45, .7));
}

void Trolleys(Shape &s)
{
	/* A row of six below a small round roof. y runs along the row. */
	for (int n = 0; n < 6; n++) {
		const double y = -.95 + n * .32;
		for (int i = 0; i <= 5; i++) { const double x = -.24 + i * .096; s.Bar({x, y, .5}, {x, y + .75, .58}, .006, .006, 4, Steel, false); s.Bar({x, y - .04, .92}, {x, y, .5}, .006, .006, 4, Steel, false); }
		for (double x : {-.26, .26}) { s.Bar({x, y - .06, .94}, {x, y + .82, .86}, .011, .011, 6, Steel); s.Bar({x, y, .5}, {x, y + .75, .58}, .009, .009, 6, Steel); s.Bar({x, y - .02, .15}, {x, y + .05, .5}, .011, .011, 6, Steel); s.Bar({x, y - .02, .15}, {x, y + .7, .13}, .011, .011, 6, Steel); for (double k : {.0, .66}) s.Bar({x - .015, y + k, .06}, {x + .015, y + k, .06}, .055, .055, 12, Dark); }
		s.Bar({-.28, y - .10, 1.0}, {.28, y - .10, 1.0}, .02, .02, 8, Made(Surface::Plain, 0xE9566A, .4));
	}
	for (double x : {-.7, .7}) for (double y : {-1.35, 1.75}) s.Bar({x, y, -.1}, {x, y, 1.95}, .035, .035, 10, Bronze);
	constexpr int N = 12;
	for (int i = 0; i < N; i++) { const double a = Pi * i / N, b = Pi * (i + 1) / N; auto at = [](double t, double q, double y) { return V3{q * .78 * std::cos(t), y, 1.95 + q * .5 * std::sin(t)}; }; const Paint g = Made(Surface::Glass, 0x9CC4C8, .1); s.Quad(at(a, 1, 1.85), at(a, 1, -1.45), at(b, 1, -1.45), at(b, 1, 1.85), g); s.Quad(at(b, .97, 1.85), at(b, .97, -1.45), at(a, .97, -1.45), at(a, .97, 1.85), g); }
	for (double y : {-1.45, .2, 1.85}) { std::vector<V3> bow; for (int i = 0; i <= 14; i++) { const double t = Pi * i / 14; bow.push_back({.78 * std::cos(t), y, 1.95 + .5 * std::sin(t)}); } s.Tube(bow, .025, .025, 6, Bronze); }
}

void ParkLine(Shape &s) { s.Box({-2.2, -.05, -.01}, {2.2, .05, .012}, White, .004); }

} // namespace

void MakeCityModern(Shape &s, int i)
{
	if (i < piece::MODERN_WALL) { Base(s, i - piece::MODERN_BASE); return; }
	if (i < piece::MODERN_CORNER) { Upper(s, i - piece::MODERN_WALL); return; }
	switch (i) {
		case piece::MODERN_CORNER: Corner(s); break;
		case piece::MODERN_EDGE: Edge(s, false); break;
		case piece::MODERN_EDGE_CORNER: Edge(s, true); break;
		case piece::GLASS_BASE: GlassBay(s, 0); break;
		case piece::GLASS_DOOR: GlassBay(s, 1); break;
		case piece::GLASS_WALL: GlassBay(s, 2); break;
		case piece::GLASS_CORNER_BASE: GlassCorner(s, 0); break;
		case piece::GLASS_CORNER: GlassCorner(s, 1); break;
		case piece::GLASS_EDGE_CORNER: GlassCorner(s, 2); break;
		case piece::GLASS_FOOT: GlassCorner(s, 3); break;
		case piece::LIFT_RAIL: LiftRail(s); break;
		case piece::LIFT_CAR: LiftCar(s); break;
		case piece::PLANTER: Planter(s); break;
		case piece::PARASOL: Parasol(s); break;
		case piece::SUN_PANELS: SunPanels(s); break;
		case piece::MARKET_SIGN: MarketSign(s); break;
		case piece::TROLLEYS: Trolleys(s); break;
		default: ParkLine(s); break;
	}
}

} // namespace rv::art
