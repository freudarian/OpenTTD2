// Riverfold: walls, cornices and roofs of larger town buildings. They come in bays, so that buildings of any width and any number of floors can be put together.
#include "kit.h"
#include "rvart/town.h"

namespace rv::art {

namespace {

using namespace colour;

constexpr double HALF = CITY_BAY / 2, THICK = .3, DEEP = -.20;
const Paint Plain = Made(Surface::Plaster, 0xFFFFFF, .9, true), Brick = Made(Surface::Brick, 0xFFFFFF, .9, true), Block = Made(Surface::Stone, 0xFFFFFF, .88, true), Trim = Made(Surface::Plaster, 0xF7F0E0, .85), Lead = Made(Surface::Metal, 0x6E7C84, .5), Dark = Made(Surface::Plain, 0x2A2420, .95), Gilt = Made(Surface::Metal, 0xE0AC45, .3);

/** Hole in a wall. */
struct Hole { double l, h, z0, z1; };

/** The wall around a hole, closed at the back. */
void Skin(Shape &s, double high, const Hole *o, const Paint &p, double x = 0)
{
	s.Quad({-THICK, HALF, 0}, {-THICK, -HALF, 0}, {-THICK, -HALF, high}, {-THICK, HALF, high}, Dark);
	if (o == nullptr) { s.Quad({x, -HALF, 0}, {x, HALF, 0}, {x, HALF, high}, {x, -HALF, high}, p); return; }
	s.Quad({x, -HALF, 0}, {x, o->l, 0}, {x, o->l, high}, {x, -HALF, high}, p);
	s.Quad({x, o->h, 0}, {x, HALF, 0}, {x, HALF, high}, {x, o->h, high}, p);
	if (o->z0 > 0) { s.Quad({x, o->l, 0}, {x, o->h, 0}, {x, o->h, o->z0}, {x, o->l, o->z0}, p); s.Quad({DEEP, o->l, o->z0}, {x, o->l, o->z0}, {x, o->h, o->z0}, {DEEP, o->h, o->z0}, p); }
	s.Quad({x, o->l, o->z1}, {x, o->h, o->z1}, {x, o->h, high}, {x, o->l, high}, p);
	s.Quad({x, o->l, o->z1}, {DEEP, o->l, o->z1}, {DEEP, o->h, o->z1}, {x, o->h, o->z1}, p.Times(.9));
	s.Quad({DEEP, o->l, o->z0}, {DEEP, o->l, o->z1}, {x, o->l, o->z1}, {x, o->l, o->z0}, p);
	s.Quad({x, o->h, o->z0}, {x, o->h, o->z1}, {DEEP, o->h, o->z1}, {DEEP, o->h, o->z0}, p);
}

/** Bricks or blocks in rows. */
void Rows(Shape &s, double z0, double z1, double like, double lengths, const Hole *o, const Paint &paint, double out, double edge, double vary, Random &r)
{
	const int rows = static_cast<int>(std::lround((z1 - z0) / like));
	const double tall = (z1 - z0) / rows, gap = edge * 1.1;
	for (int row = 0; row < rows; row++) {
		const double z = z0 + row * tall, top = z + tall - gap;
		const bool cut = o != nullptr && top > o->z0 + .01 && z < o->z1 - .01;
		auto lay = [&](double from, double to) {
			for (double at = from - (row % 2 != 0 ? lengths / 2 : 0); at < to - .01; at += lengths) {
				const double a = std::max(at, from) + gap / 2, b = std::min(at + lengths, to) - gap / 2;
				if (b - a < edge * 2 + .012) continue;
				const double x = out + r.Around(out * .22), e = edge;
				const Paint p = Vary(paint, r, vary);
				const V3 q[] = {{x, a + e, z + e}, {x, b - e, z + e}, {x, b - e, top - e}, {x, a + e, top - e}}, f[] = {{0, a, z}, {0, b, z}, {0, b, top}, {0, a, top}}, n[] = {{.6, 0, -.8}, {.6, .8, 0}, {.6, 0, .8}, {.6, -.8, 0}}, ahead{1, 0, 0};
				s.Quad({q[0], q[1], q[2], q[3]}, {ahead, ahead, ahead, ahead}, p);
				for (int k = 0; k < 4; k++) s.Quad({f[k], f[(k + 1) % 4], q[(k + 1) % 4], q[k]}, {n[k], n[k], ahead, ahead}, p);
			}
		};
		if (cut) { lay(-HALF, o->l); lay(o->h, HALF); } else lay(-HALF, HALF);
	}
}

/** Window or glazed door in a hole: a frame, bars, panes that each lie a bit different, and curtains. */
void Sash(Shape &s, const Hole &o, int across, double bar, Random &r, const Paint &frame = White, bool curtains = true)
{
	const double x = DEEP + .03, w = o.h - o.l;
	const int rows = 2;
	const double cut = o.z0 + (o.z1 - o.z0) * bar;
	for (int i = 0; i < across; i++) for (int k = 0; k < rows; k++) {
		const double a = o.l + w * i / across, b = o.l + w * (i + 1) / across, z0 = k == 0 ? o.z0 : cut, z1 = k == 0 ? cut : o.z1, t = r.Around(.008);
		const Paint glass = Vary(Glass, r, .22);
		s.Quad({x + t, a, z0}, {x - t, b, z0}, {x - t, b, z1}, {x + t, a, z1}, glass);
	}
	if (curtains) {
		/* Drawn on the glass, because nobody can look behind it. */
		const Paint cloth = Made(Surface::Glass, 0xB9B09C, .3);
		for (double k : {-1.0, 1.0}) {
			const double y = k < 0 ? o.l : o.h, g = x + .012;
			for (int i = 0; i < 6; i++) {
				const double z0 = o.z0 + (o.z1 - o.z0) * i / 6, z1 = o.z0 + (o.z1 - o.z0) * (i + 1) / 6, w0 = w * (.12 + .10 * std::pow(i / 6.0, 2)), w1 = w * (.12 + .10 * std::pow((i + 1) / 6.0, 2));
				if (k < 0) s.Quad({g, y, z0}, {g, y + w0, z0}, {g, y + w1, z1}, {g, y, z1}, cloth); else s.Quad({g, y - w0, z0}, {g, y, z0}, {g, y, z1}, {g, y - w1, z1}, cloth);
			}
		}
	}
	for (double y : {o.l + .035, o.h - .035}) s.Box({DEEP, y - .035, o.z0}, {DEEP + .10, y + .035, o.z1}, frame, .008);
	for (double z : {o.z0 + .035, o.z1 - .035}) s.Box({DEEP, o.l + .07, z - .035}, {DEEP + .098, o.h - .07, z + .035}, frame, .008);
	s.Box({DEEP, o.l + .07, cut - .035}, {DEEP + .11, o.h - .07, cut + .035}, frame, .008);
	for (int i = 1; i < across; i++) { const double y = o.l + w * i / across; s.Box({DEEP, y - .028, o.z0 + .07}, {DEEP + .085, y + .028, o.z1 - .07}, frame, .008); }
}

/** Shape with the same section all along y. The section runs from low to high, as x and z. */
void Molding(Shape &s, std::initializer_list<V3> section, double y0, double y1, const Paint &p, bool ends = false)
{
	for (const V3 *q = section.begin(); q + 1 != section.end(); q++) s.Quad({q[0].x, y0, q[0].z}, {q[0].x, y1, q[0].z}, {q[1].x, y1, q[1].z}, {q[1].x, y0, q[1].z}, p);
	if (!ends) return;
	for (const V3 *q = section.begin(); q + 1 != section.end(); q++) {
		if (q[0].x < 1e-6 && q[1].x < 1e-6) continue;
		s.Quad({q[0].x, y1, q[0].z}, {0, y1, q[0].z}, {0, y1, q[1].z}, {q[1].x, y1, q[1].z}, p);
		s.Quad({0, y0, q[0].z}, {q[0].x, y0, q[0].z}, {q[1].x, y0, q[1].z}, {0, y0, q[1].z}, p);
	}
}
/** The same around an outer corner at 0, 0. */
void Mitre(Shape &s, std::initializer_list<V3> section, const Paint &p)
{
	for (const V3 *q = section.begin(); q + 1 != section.end(); q++) {
		const double a = q[0].x, b = q[1].x, z = q[0].z, u = q[1].z;
		if (a < 1e-6 && b < 1e-6) continue;
		if (b < 0) { s.Quad({0, 0, z}, {a, 0, z}, {a, a, z}, {0, a, z}, p); continue; }
		s.Quad({a, 0, z}, {a, a, z}, {b, b, u}, {b, 0, u}, p);
		s.Quad({a, a, z}, {0, a, z}, {0, b, u}, {b, b, u}, p);
	}
}

const std::initializer_list<V3> BAND{{0, 0, -.02}, {.05, 0, .02}, {.05, 0, .10}, {.11, 0, .14}, {.11, 0, .20}, {0, 0, .23}};
const std::initializer_list<V3> CORNICE{{0, 0, -.55}, {.06, 0, -.52}, {.06, 0, -.30}, {.16, 0, -.24}, {.16, 0, -.18}, {.42, 0, -.14}, {.46, 0, -.02}, {.54, 0, .04}, {.54, 0, .11}, {-.35, 0, .16}};

/** Curls between two posts of a railing. */
void Curl(Shape &s, V3 c, double size, double turn, const Paint &p)
{
	std::vector<V3> line;
	for (int i = 0; i <= 12; i++) { const double t = i / 12.0 * 4.6, q = size * (1 - i / 17.0); line.push_back(c + V3{0, turn * q * std::cos(t), q * std::sin(t)}); }
	s.Tube(line, .009, .009, 5, p);
}

void Railing(Shape &s, double out, double half, double z, double high)
{
	auto run = [&](V3 a, V3 b, bool last) {
		const int count = std::max(2, static_cast<int>(Len(b - a) / .135));
		for (double h : {.10, high}) s.Beam(a + V3{0, 0, h}, b + V3{0, 0, h}, Norm(Cross(b - a, {0, 0, 1})), h > .5 ? .05 : .03, .03, Iron, .006);
		for (int i = 0; i < count + last; i++) { const V3 p = Mix(a, b, static_cast<double>(i) / count); s.Bar(p + V3{0, 0, i % 6 == 0 ? 0 : .10}, p + V3{0, 0, high}, .010, .010, 5, Iron, false); }
	};
	run({out, -half, z}, {out, half, z}, true);
	run({.02, -half, z}, {out, -half, z}, false);
	run({.02, half, z}, {out, half, z}, false);
	for (int i = 0; i < 6; i++) { const double y = -half + half * 2 * (i + .5) / 6; Curl(s, {out + .012, y, z + high * .55}, .10, i % 2 == 0 ? 1 : -1, Iron); }
	for (double k : {-1.0, 1.0}) s.Blob({out, k * half, z + high + .05}, {.035, .035, .04}, 8, Gilt);
}

/** A pot with flowers. */
void Potted(Shape &s, V3 at, uint32_t petals, Random &r)
{
	s.Lathe(at, {{.08, 0}, {.12, .19}, {.13, .20}, {.13, .235}, {0, .235}}, 12, Made(Surface::Tile, 0xC86B48, .85));
	for (int i = 0; i < 26; i++) { const double t = r.In(0, 6.28), up = r.In(.2, 1); const V3 way = Norm({std::cos(t), std::sin(t), up}); Leaf(s, at + V3{0, 0, .22} + way * r.In(.03, .14), way, {0, 0, 1}, .13, .05, Vary(Green, r, .18)); }
	for (int i = 0; i < 7; i++) { const double t = r.In(0, 6.28), up = r.In(.4, 1); const V3 way = Norm({std::cos(t), std::sin(t), up}); Bloom(s, at + V3{0, 0, .22} + way * .24, way, .06, Made(Surface::Leaf, petals, .7)); }
}

/** Upper floors: 0 plaster, 1 brick, 2 stone; and blank, window, tall or balcony. */
void Upper(Shape &s, int finish, int kind)
{
	Random r(11000 + finish * 10 + kind);
	const double w = finish == 2 ? .78 : .60;
	Hole o{-w, w, .85, 2.75};
	if (kind == 2) o = {-w - .06, w + .06, .55, 2.80};
	if (kind == 3) o = {-.70, .70, .10, 2.70};
	const Hole *hole = kind == 0 ? nullptr : &o;
	const Paint wall = finish == 0 ? Plain : finish == 1 ? Mortar : Block.Times(.80);
	Skin(s, CITY_FLOOR, hole, wall);
	if (finish == 1) Rows(s, .13, CITY_FLOOR, .132, .375, hole, Brick, .020, .012, .11, r);
	if (finish == 2) Rows(s, .23, CITY_FLOOR, .44, .80, hole, Block, .035, .022, .045, r);
	if (finish == 0) {
		/* A frame in the plaster, and a few places where the paint is a bit older. */
		if (kind == 0) for (double k : {-1.0, 1.0}) { s.Box({-.01, k * 1.1 - .03, .55}, {.025, k * 1.1 + .03, 2.95}, Plain.Times(.93), .01); }
		if (kind == 0) for (double z : {.55, 2.95}) s.Box({-.01, -1.13, z - .03}, {.028, 1.13, z + .03}, Plain.Times(.93), .01);
	}
	Molding(s, BAND, -HALF, HALF, finish == 2 ? Block : Trim);
	if (finish == 2) for (double k : {-1.0, 1.0}) {
		/* Flat columns between the windows. */
		const double a = k < 0 ? -HALF : HALF - .27, b = a + .27;
		s.Box({-.01, a, .23}, {.12, b, CITY_FLOOR}, Vary(Block, r, .04), .02);
		s.Box({-.01, a - (k > 0 ? .04 : 0), 3.05}, {.17, b + (k < 0 ? .04 : 0), 3.16}, Block, .015);
	}
	if (hole == nullptr) {
		if (finish == 1) for (int i = 0; i < 5; i++) for (double k : {-1.0, 1.0}) { const double y = -.9 + i * .45; s.Beam({.03, y - .225, 1.45 + (k > 0 ? 0 : .45)}, {.03, y + .225, 1.45 + (k > 0 ? .45 : 0)}, {1, 0, 0}, .04, .085, Trim.Times(.92), .01); }
		return;
	}
	const Paint trim = finish == 2 ? Block.Times(1.04) : Trim;
	for (double y : {o.l - .08, o.h + .08}) s.Box({-.02, y - .08, o.z0 - (kind == 3 ? 0 : .02)}, {.06, y + .08, o.z1 + .02}, trim, .015);
	if (kind != 3) {
		s.Box({DEEP, o.l - .20, o.z0 - .13}, {.16, o.h + .20, o.z0 + .005}, trim, .02);
		for (double y : {o.l - .06, o.h + .06}) s.Box({-.02, y - .06, o.z0 - .34}, {.10, y + .06, o.z0 - .13}, trim, .03);
	}
	if (kind == 2) {
		/* A small roof over it, straight for stone and round for the others. */
		s.Box({-.02, o.l - .20, o.z1}, {.12, o.h + .20, o.z1 + .15}, trim, .015);
		const double wide = o.h + .28, up = o.z1 + .15;
		if (finish == 2) { const V3 cap[] = {{0, -wide, up}, {0, wide, up}, {0, 0, up + .32}}; s.Plate(cap, -.02, .20, trim); }
		else {
			std::vector<V3> cap;
			for (int i = 0; i <= 12; i++) { const double t = Pi * i / 12; cap.push_back({0, wide * std::cos(t), up + .27 * std::sin(t)}); }
			s.Plate(cap, -.02, .20, trim);
			s.Blob({.20, 0, up + .12}, {.05, .16, .08}, 12, trim);
		}
	} else {
		s.Box({-.02, o.l - .22, o.z1}, {.09, o.h + .22, o.z1 + .16}, trim, .015);
		s.Box({-.02, o.l - .26, o.z1 + .16}, {.14, o.h + .26, o.z1 + .22}, trim, .015);
		const V3 key[] = {{0, -.09, o.z1 - .05}, {0, .09, o.z1 - .05}, {0, .13, o.z1 + .24}, {0, -.13, o.z1 + .24}};
		s.Plate(key, .0, .17, trim);
	}
	Sash(s, o, finish == 2 ? 3 : 2, kind == 3 ? .74 : .68, r);
	if (kind != 3) return;
	/* Balcony. */
	constexpr double OUT = .95, WIDE = 1.25;
	s.Box({-.02, -WIDE, -.12}, {OUT, WIDE, .06}, trim, .025);
	s.Box({-.02, -WIDE + .06, -.19}, {OUT - .07, WIDE - .06, -.12}, trim, .02);
	for (double k : {-1.0, 1.0}) {
		std::vector<V3> outline{{0, 0, -.75}, {0, .10, -.70}, {0, .18, -.50}, {0, .46, -.32}, {0, .70, -.19}, {0, 0, -.19}};
		Frame f;
		f.o = {0, k * .85, 0}; f.x = {0, -1, 0}; f.y = {1, 0, 0};
		const Placed placed(s, Frame{s.at.At(f.o), s.at.Way(f.x), s.at.Way(f.y), s.at.Way(f.z)});
		s.Plate(outline, -.08, .08, trim);
	}
	Railing(s, OUT - .06, WIDE - .06, .06, .92);
	for (double k : {-1.0, 1.0}) Potted(s, {OUT - .24, k * (WIDE - .25), .06}, k < 0 ? 0xE2574C : 0xF2C6D8, r);
}

/** Half round arch over an opening, with wedge stones. */
void Vault(Shape &s, double half, double spring, double wide, const Paint &p, Random &r, double out = .10)
{
	const int count = 11;
	for (int i = 0; i < count; i++) {
		const double t0 = Pi * (i + .03) / count, t1 = Pi * (i + .97) / count, g = i == count / 2 ? wide * 1.35 : wide;
		const V3 q[] = {{0, half * std::cos(t0), spring + half * std::sin(t0)}, {0, (half + g) * std::cos(t0), spring + (half + g) * std::sin(t0)}, {0, (half + g) * std::cos(t1), spring + (half + g) * std::sin(t1)}, {0, half * std::cos(t1), spring + half * std::sin(t1)}};
		s.Plate(q, -.02, i == count / 2 ? out + .05 : out, Vary(p, r, .05));
	}
}
/** Fills the corners of a square hole above a round arch, and gives the arch its depth. */
void Spandrel(Shape &s, double half, double spring, double top, const Paint &p)
{
	constexpr int N = 16;
	for (int i = 0; i < N; i++) {
		const double a = Pi * i / N, b = Pi * (i + 1) / N;
		const V3 u{0, half * std::cos(a), spring + half * std::sin(a)}, v{0, half * std::cos(b), spring + half * std::sin(b)}, d{DEEP, 0, 0};
		s.Quad(V3{0, v.y, v.z}, V3{0, u.y, u.z}, V3{0, u.y, top}, V3{0, v.y, top}, p);
		s.Quad(u, v, v + d, u + d, p.Times(.85));
	}
}

/** Ground floor of large blocks: blank, window, door, shop or gate. */
void Base(Shape &s, int kind)
{
	Random r(11100 + kind);
	Hole o{-.72, .72, 1.0, 3.12};
	if (kind == 2) o = {-.95, .95, 0, 3.35};
	if (kind == 3) o = {-1.36, 1.36, .0, 3.10};
	if (kind == 4) o = {-1.38, 1.38, 0, 3.40};
	const Hole *hole = kind == 0 ? nullptr : &o;
	Skin(s, CITY_BASE, hole, Limestone.Times(.72));
	const Paint stone = Limestone;
	/* Blocks with deep joints. */
	Rows(s, .50, kind == 3 ? 3.12 : 3.62, .39, 1.05, hole, stone, .075, .045, .05, r);
	auto low = [&](double a, double b) { for (double y = a; y < b - .02;) { double to = std::min(b, y + .8); if (b - to < .15) to = b; s.Box({-.02, y + .003, 0}, {.13, to - .003, .48}, Vary(stone.Times(.9), r, .05), .025); y = to; } };
	if (kind == 2 || kind == 4) { low(-HALF, o.l - .02); low(o.h + .02, HALF); } else if (kind != 3) low(-HALF, HALF);
	Molding(s, {{0, 0, 3.62}, {.09, 0, 3.66}, {.09, 0, 3.78}, {.20, 0, 3.86}, {.20, 0, 3.94}, {0, 0, 4.0}}, -HALF, HALF, stone);
	if (kind == 0) return;
	if (kind == 1) {
		const double spring = o.z1 - o.h;
		Spandrel(s, o.h, spring, o.z1, stone);
		Vault(s, o.h, spring, .34, stone, r, .11);
		s.Box({DEEP, o.l - .15, .86}, {.17, o.h + .15, 1.005}, stone, .025);
		Sash(s, o, 3, (spring - o.z0) / (o.z1 - o.z0), r);
	} else if (kind == 2) {
		/* Double door with a round light above it, a step and two lanterns. */
		const double spring = o.z1 - o.h;
		Spandrel(s, o.h, spring, o.z1, stone);
		Vault(s, o.h, spring, .38, stone, r, .13);
		Hole fan{o.l, o.h, spring + .06, o.z1};
		Sash(s, fan, 4, .5, r, White, false);
		s.Box({DEEP, o.l, spring - .08}, {-.03, o.h, spring + .08}, Trim, .02);
		const Paint wood = Joinery;
		s.Quad({DEEP - .02, o.l, 0}, {DEEP - .02, o.h, 0}, {DEEP - .02, o.h, spring}, {DEEP - .02, o.l, spring}, wood.Times(.5));
		for (double k : {-1.0, 1.0}) {
			const double a = k < 0 ? o.l + .03 : .01, b = k < 0 ? -.01 : o.h - .03;
			s.Box({DEEP, a, .05}, {DEEP + .06, b, spring - .08}, wood, .015);
			s.Box({DEEP + .05, a + .13, .22}, {DEEP + .085, b - .13, .85}, wood.Times(1.12), .03);
			s.Box({DEEP + .05, a + .13, 1.0}, {DEEP + .075, b - .13, spring - .25}, wood.Times(1.12), .02);
			s.Box({DEEP + .06, a + .19, 1.08}, {DEEP + .08, b - .19, spring - .33}, Glass, .004);
			s.Bar({DEEP + .10, k * .10, .95}, {DEEP + .10, k * .10, 1.35}, .018, .018, 8, Gilt);
			Lantern(s, {.33, k * 1.33, 2.85}, .9);
			s.Bar({.05, k * 1.33, 2.87}, {.33, k * 1.33, 2.87}, .018, .018, 6, Iron);
		}
		s.Box({-.25, -1.25, -.25}, {.55, 1.25, .02}, Limestone.Times(.95), .03);
		s.Box({.0, -1.55, -.50}, {.95, 1.55, -.13}, Limestone.Times(.95), .03);
	} else if (kind == 3) {
		/* Shop: iron and glass between two flat columns, with a board for the name. */
		const Paint wood = Joinery;
		s.Box({DEEP, o.l, -.02}, {-.02, o.h, .52}, wood, .02);
		for (int i = 0; i < 3; i++) { const double a = o.l + .12 + i * .85; s.Box({-.03, a + .05, .10}, {.0, a + .73, .42}, wood.Times(1.15), .02); }
		Hole g{o.l, o.h, .55, o.z1};
		Sash(s, g, 3, .76, r, wood, false);
		/* Things in the window. */
		for (int i = 0; i < 9; i++) { const double y = -1.1 + i * .27; s.Lathe({-.15, y, .55}, {{.05, 0}, {.07, .08}, {.04, .2 + .05 * (i % 3)}, {0, .22 + .05 * (i % 3)}}, 10, Made(Surface::Plain, i % 3 == 0 ? 0xE2574C : i % 3 == 1 ? 0xF2C14E : 0x5AA6A0, .5)); }
		for (double k : {-1.0, 1.0}) { const double a = k < 0 ? -HALF : HALF - .24, b = a + .24; s.Box({-.02, a, 0}, {.12, b, 3.12}, wood.Times(1.08), .02); s.Box({.10, a + .05, .55}, {.135, b - .05, 2.85}, wood.Times(.9), .02); }
		s.Box({-.02, -HALF, 3.12}, {.17, HALF, 3.60}, wood, .02);
		s.Box({.15, -HALF + .12, 3.20}, {.19, HALF - .12, 3.50}, wood.Times(.72), .012);
		for (int i = 0; i < 9; i++) { const double y = -.96 + i * .24; if (i == 3) continue; s.Box({.185, y - .07, 3.27}, {.21, y + .07, i % 2 == 0 ? 3.44 : 3.40}, Gilt, .02); }
	} else {
		/* Wide gate with windows in it. */
		const Paint wood = Joinery;
		s.Box({-.02, o.l - .02, o.z1 - .02}, {.12, o.h + .02, o.z1 + .22}, stone, .02);
		for (double k : {-1.0, 1.0}) for (int half = 0; half < 2; half++) {
			const double u = (half == 0 ? .01 : .70), v = half == 0 ? .68 : 1.37, a = k < 0 ? -v : u, b = k < 0 ? -u : v;
			s.Box({DEEP, a, .06}, {DEEP + .07, b, o.z1 - .02}, wood, .015);
			for (int i = 0; i < 2; i++) s.Box({DEEP + .06, a + .09, .22 + i * .80}, {DEEP + .095, b - .09, .90 + i * .80}, wood.Times(1.15), .03);
			s.Box({DEEP + .06, a + .08, 1.95}, {DEEP + .10, b - .08, 3.18}, White, .012);
			for (int i = 0; i < 2; i++) s.Box({DEEP + .09, a + .13, 2.01 + i * .58}, {DEEP + .105, b - .13, 2.55 + i * .58}, Vary(Glass, r, .2), .004);
			for (double z : {.55, 2.6}) s.Box({DEEP + .06, k > 0 ? a : b - .5, z - .03}, {DEEP + .11, k > 0 ? a + .5 : b, z + .03}, Iron, .006);
		}
		for (double k : {-1.0, 1.0}) s.Bar({.16, k * (o.h + .06), -.2}, {.16, k * (o.h + .06), .75}, .09, .07, 12, Iron);
	}
}

/** Corner of a floor. x and y point out of the two walls. */
void Corner(Shape &s, int finish)
{
	Random r(11200 + finish);
	const bool base = finish == 3;
	const double high = base ? CITY_BASE : CITY_FLOOR, one = base ? .39 : .44, from = base ? .48 : .23, to = base ? 3.62 : CITY_FLOOR;
	const Paint p = base ? Limestone : finish == 2 ? Block : Trim;
	const int count = static_cast<int>(std::lround((to - from) / one));
	const double tall = (to - from) / count;
	for (int i = 0; i < count; i++) {
		const double a = i % 2 == 0 ? .52 : .34, b = i % 2 == 0 ? .34 : .52, z = from + i * tall, out = base ? .115 : .085;
		s.Box({-a, -b, z + .006}, {out, out, z + tall - .006}, Vary(p, r, .05), .025);
	}
	if (base) {
		s.Box({-.45, -.45, 0}, {.16, .16, .48}, Limestone.Times(.9), .03);
		s.Box({-.40, -.40, 3.62}, {.115, .115, 3.78}, Limestone, .01);
		Mitre(s, {{0, 0, 3.62}, {.09, 0, 3.66}, {.09, 0, 3.78}, {.20, 0, 3.86}, {.20, 0, 3.94}, {0, 0, 4.0}}, Limestone);
	} else Mitre(s, BAND, p);
	s.Box({-.28, -.28, from}, {.02, .02, high}, p.Times(.8), .001);
}

void Cornice(Shape &s, bool corner)
{
	const Paint p = Trim;
	if (corner) {
		Mitre(s, CORNICE, p);
		s.Box({-.30, -.30, -.52}, {.085, .085, -.27}, p, .02);
		s.Box({.17, .17, -.24}, {.33, .33, -.145}, p, .01);
		return;
	}
	Molding(s, CORNICE, -HALF, HALF, p);
	for (int i = 0; i < 8; i++) { const double y = -HALF + CITY_BAY * (i + .5) / 8; s.Box({.12, y - .085, -.25}, {.36, y + .085, -.145}, p, .012); }
	for (int i = 0; i < 4; i++) { const double y = -HALF + CITY_BAY * (i + .5) / 4; s.Box({.05, y - .24, -.48}, {.085, y + .24, -.34}, p.Times(1.02), .015); }
}

constexpr double LEAN = 1.0; ///< How far a steep roof goes back over its height.

/** Steep roof of slates. A side of -1 or 1 ends at a corner of the building. */
void Mansard(Shape &s, bool dormer, int side)
{
	Random r(11300 + dormer + side * 3);
	const double x0 = .12, x1 = x0 - LEAN, z0 = .10, z1 = CITY_ROOF - .12;
	const double cut = LEAN - .12, l = side < 0 ? cut : 0, h = side > 0 ? cut : 0;
	const double sl = side < 0 ? -.12 : 0, sh = side > 0 ? .12 : 0;
	TilePlane(s, {x0, -HALF + sl, z0}, {x0, HALF + sh, z0}, {x1, HALF - h, z1}, {x1, -HALF + l, z1}, Cover::Slate, r);
	/* Lead along the top, and along the edge between two sides. */
	s.Box({x1 - .16, -HALF + l, z1 - .02}, {x1 + .20, HALF - h, z1 + .13}, Lead, .03);
	if (side != 0) s.Bar({x0 + .08, side * (HALF + .12 + .08), z0 + .05}, {x1 + .08, side * (HALF - cut + .08), z1 + .10}, .085, .085, 10, Lead);
	if (side != 0) s.Lathe({x1 + .04, side * (HALF - cut + .04), z1 + .10}, {{.13, 0}, {.13, .10}, {.06, .16}, {.13, .30}, {.06, .44}, {.02, .85}, {0, .87}}, 12, Lead);
	/* Gutter. */
	Molding(s, {{.24, 0, .02}, {.36, 0, .05}, {.38, 0, .16}, {.34, 0, .16}, {.32, 0, .08}, {.10, 0, .08}}, -HALF, HALF, Lead);
	if (!dormer) return;
	/* A dormer with a round top. */
	const Hole o{-.52, .52, .55, 1.95};
	const double face = .02;
	{
		const Placed placed(s, s.at.Moved({face, 0, 0}));
		for (double k : {-1.0, 1.0}) s.Box({-1.0, k * .68 - .15, .32}, {.02, k * .68 + .15, 2.02}, Trim, .02);
		s.Box({-.6, -.54, .32}, {.03, .54, .55}, Trim, .02);
		s.Box({.0, -.88, .30}, {.13, .88, .42}, Trim, .02);
		Sash(s, o, 2, .68, r);
		std::vector<V3> cap;
		for (int i = 0; i <= 14; i++) { const double t = Pi * i / 14; cap.push_back({0, .95 * std::cos(t), 2.10 + .52 * std::sin(t)}); }
		s.Plate(cap, -.45, .03, Trim);
		s.Box({-.45, -.98, 1.97}, {.11, .98, 2.10}, Trim, .02);
		s.Blob({.03, 0, 2.30}, {.05, .17, .17}, 14, Trim);
		for (int i = 0; i < 14; i++) {
			const double a = Pi * i / 14, b = Pi * (i + 1) / 14;
			auto on = [&](double t, double x, double g) { return V3{x, (.95 + g) * std::cos(t), 2.10 + (.52 + g) * std::sin(t)}; };
			s.Quad(on(a, -1.35, .07), on(a, .14, .07), on(b, .14, .07), on(b, -1.35, .07), Lead);
			s.Quad(on(a, .14, .07), on(a, .14, -.02), on(b, .14, -.02), on(b, .14, .07), Lead);
		}
	}
}

void Balustrade(Shape &s, bool post)
{
	const Paint p = Trim;
	if (post) {
		s.Box({-.42, -.42, .08}, {.06, .06, 1.10}, p, .025);
		s.Box({-.48, -.48, 1.10}, {.12, .12, 1.24}, p, .03);
		s.Lathe({-.18, -.18, 1.24}, {{.16, 0}, {.10, .06}, {.24, .26}, {.27, .44}, {.20, .54}, {.06, .60}, {.08, .68}, {0, .76}}, 16, p);
		return;
	}
	s.Box({-.36, -HALF, .10}, {.0, HALF, .30}, p, .02);
	s.Box({-.38, -HALF, .90}, {.02, HALF, 1.05}, p, .025);
	s.Box({-.36, -.17, .28}, {.0, .17, .92}, p, .02);
	for (int i = 0; i < 12; i++) { const double y = -HALF + CITY_BAY * (i + .5) / 12; if (std::abs(y) < .25) continue; s.Lathe({-.18, y, .29}, {{.075, 0}, {.05, .06}, {.085, .20}, {.075, .30}, {.04, .46}, {.07, .56}, {.07, .62}}, 10, p); }
}

/** Flat roof of 4 x 4 m, with its middle in the middle. */
void FlatRoof(Shape &s)
{
	Random r(11400);
	const Paint gravel = Made(Surface::Plaster, 0xA39A8B, .95);
	for (int i = 0; i < 2; i++) for (int k = 0; k < 4; k++) s.Box({-2 + i * 2.0, -2 + k * 1.0, -.12}, {-2 + i * 2.0 + 2, -2 + k * 1.0 + 1, 0}, Vary(gravel, r, .06), .008);
	for (int i = 0; i < 26; i++) { const double x = r.Around(1.8), y = r.Around(1.8), q = r.In(.02, .05); s.Blob({x, y, .0}, {q, q, q * .7}, 6, Vary(gravel, r, .2)); }
}

/** Stones on top of a side wall between two houses: 3.2 m along y, with x out of the wall. */
void Coping(Shape &s)
{
	Random r(11410);
	for (int i = 0; i < 4; i++) { const double a = -HALF + i * .8; s.Box({-.42, a + .004, -.02}, {.09, a + .796, .13}, Vary(Limestone, r, .06), .03); }
}

/** The wall below the ground, 2 m deep. */
void Foot(Shape &s)
{
	Random r(11420);
	s.Quad({.02, -HALF, -2}, {.02, HALF, -2}, {.02, HALF, 0}, {.02, -HALF, 0}, Rubble.Times(.7));
	for (int row = 0; row < 4; row++) for (int i = 0; i < 4; i++) { const double a = std::max(-HALF, -HALF + (i - (row % 2) * .5) * .8), b = std::min(HALF, -HALF + (i + 1 - (row % 2) * .5) * .8), z = -(row + 1) * .5; s.Box({-.1, a + .005, z + .005}, {.09, b - .005, z + .495}, Vary(Rubble, r, .10), .03); }
	s.Box({-.1, HALF - .4 + .005, -.995}, {.09, HALF - .005, -.505}, Rubble, .03);
	s.Box({-.1, HALF - .4 + .005, -1.995}, {.09, HALF - .005, -1.505}, Rubble, .03);
}

/** Round tower on a corner, 1.7 m wide in radius: its foot below the first floor, a floor, and its roof. */
void Turret(Shape &s, int part)
{
	Random r(11500 + part);
	constexpr double Q = 1.62;
	constexpr int N = 8;
	if (part == 0) {
		s.Lathe({0, 0, -1.55}, {{0, 0}, {.16, .04}, {.20, .16}, {.12, .26}, {.35, .55}, {.45, .60}, {.85, .92}, {.95, .98}, {1.45, 1.32}, {1.62, 1.38}, {1.70, 1.46}, {1.70, 1.55}, {1.5, 1.55}}, 36, Trim);
		return;
	}
	if (part == 1) {
		s.Lathe({0, 0, 0}, {{Q, 0}, {Q + .10, .04}, {Q + .10, .16}, {Q, .22}, {Q, .85}, {Q + .10, .85}, {Q + .12, .95}, {Q, .98}}, 40, Trim);
		for (int i = 0; i < N; i++) {
			const double t = 2 * Pi * i / N, step = Pi / N;
			const Placed placed(s, s.at.Turned(t));
			/* Flat window in each side, and wall between them. */
			const double flat = Q * std::cos(step), w = Q * std::sin(step);
			const Placed moved(s, s.at.Moved({flat + .02, 0, 0}));
			const Hole o{-w + .16, w - .16, .98, 2.72};
			s.Quad({0, -w, .2}, {0, w, .2}, {0, w, .98}, {0, -w, .98}, Plain);
			s.Quad({0, -w, 2.72}, {0, w, 2.72}, {0, w, CITY_FLOOR}, {0, -w, CITY_FLOOR}, Plain);
			for (double k : {-1.0, 1.0}) s.Box({-.24, k < 0 ? -w - .02 : w - .16, .98}, {.03, k < 0 ? -w + .16 : w + .02, 2.72}, Plain, .015);
			Sash(s, o, 1, .68, r);
			s.Box({.0, -w + .12, .40}, {.045, w - .12, .80}, Trim, .03);
		}
		s.Lathe({0, 0, 2.72}, {{Q - .1, 0}, {Q + .08, 0}, {Q + .12, .12}, {Q, .16}}, 40, Trim);
		return;
	}
	/* Roof like a bell. */
	s.Lathe({0, 0, -.55}, {{Q, 0}, {Q + .08, .04}, {Q + .08, .24}, {Q + .30, .42}, {Q + .36, .58}, {Q + .36, .66}, {Q - .1, .72}}, 40, Trim);
	constexpr int ROWS = 15, AROUND = 34;
	auto wide = [](double t) { return (Q + .30) * (1 - t) * (1 - t) * .55 + (Q + .30) * (1 - t) * .45 + .06; };
	for (int k = 0; k < ROWS; k++) for (int i = 0; i < AROUND; i++) {
		const double t0 = static_cast<double>(k) / ROWS, t1 = (k + 1.25) / ROWS, a = 2 * Pi * (i + (k % 2) * .5) / AROUND, b = a + 2 * Pi / AROUND * .97, z0 = .12 + t0 * 4.1, z1 = .12 + std::min(1.0, t1) * 4.1, q0 = wide(t0) + .035, q1 = wide(std::min(1.0, t1));
		const Paint p = Vary(Slate, r, .14);
		s.Quad({q0 * std::cos(a), q0 * std::sin(a), z0}, {q0 * std::cos(b), q0 * std::sin(b), z0}, {q1 * std::cos(b), q1 * std::sin(b), z1}, {q1 * std::cos(a), q1 * std::sin(a), z1}, p);
	}
	s.Lathe({0, 0, 4.12}, {{.16, 0}, {.17, .10}, {.07, .18}, {.18, .36}, {.18, .46}, {.06, .62}, {.025, 1.2}, {0, 1.22}}, 14, Gilt);
}

/** Steep roof for a square tower of 3.6 m, with a small open room for a bell on top. */
void TowerRoof(Shape &s)
{
	Random r(11600);
	constexpr double OUT = 2.0, IN = .72, HIGH = 2.6;
	for (int side = 0; side < 4; side++) {
		const Placed placed(s, s.at.Turned(side * Pi / 2));
		TilePlane(s, {OUT, -OUT, .10}, {OUT, OUT, .10}, {IN, IN, HIGH}, {IN, -IN, HIGH}, Cover::Slate, r);
		s.Bar({OUT + .06, OUT + .06, .16}, {IN + .08, IN + .08, HIGH + .06}, .08, .08, 10, Lead);
		s.Bar({IN - .12, IN - .12, HIGH}, {IN - .12, IN - .12, 4.0}, .09, .09, 10, Trim);
		TilePlane(s, {.98, -.98, 4.0}, {.98, .98, 4.0}, {.02, .02, 6.1}, {.02, -.02, 6.1}, Cover::Slate, r);
	}
	s.Box({-IN - .1, -IN - .1, HIGH - .05}, {IN + .1, IN + .1, HIGH + .12}, Lead, .03);
	s.Box({-.86, -.86, 3.88}, {.86, .86, 4.02}, Trim, .03);
	s.Lathe({0, 0, 3.05}, {{.36, 0}, {.35, .05}, {.26, .2}, {.21, .48}, {.12, .6}, {.03, .64}}, 20, Gilt);
	s.Bar({0, 0, 3.66}, {0, 0, 3.92}, .03, .03, 6, Iron);
	s.Blob({0, 0, 6.2}, {.14, .14, .14}, 12, Gilt);
	s.Bar({0, 0, 6.3}, {0, 0, 7.0}, .02, .015, 6, Gilt);
}

} // namespace

void MakeCityWall(Shape &s, int i)
{
	if (i >= piece::CITY_WALL && i < piece::CITY_WALL + 12) { Upper(s, (i - piece::CITY_WALL) / 4, (i - piece::CITY_WALL) % 4); return; }
	if (i >= piece::BASE_BLANK && i < piece::BASE_BLANK + 5) { Base(s, i - piece::BASE_BLANK); return; }
	if (i >= piece::CITY_CORNER && i < piece::CITY_CORNER + 4) { Corner(s, i - piece::CITY_CORNER); return; }
	switch (i) {
		case piece::CITY_FOOT: Foot(s); break;
		case piece::CITY_CORNICE: Cornice(s, false); break;
		case piece::CITY_CORNICE_CORNER: Cornice(s, true); break;
		case piece::MANSARD: Mansard(s, false, 0); break;
		case piece::MANSARD_DORMER: Mansard(s, true, 0); break;
		case piece::MANSARD_LOW: Mansard(s, false, -1); break;
		case piece::MANSARD_HIGH: Mansard(s, false, 1); break;
		case piece::BALUSTRADE: Balustrade(s, false); break;
		case piece::BALUSTRADE_POST: Balustrade(s, true); break;
		case piece::FLAT_ROOF: FlatRoof(s); break;
		case piece::COPING: Coping(s); break;
		case piece::TURRET_FOOT: Turret(s, 0); break;
		case piece::TURRET: Turret(s, 1); break;
		case piece::TURRET_TOP: Turret(s, 2); break;
		default: TowerRoof(s); break;
	}
}

} // namespace rv::art
