// Riverfold: walls, gables and roofs of industries. They come in bays of 4 m, so that halls of any size can be put together.
#include "side.h"
#include "rvart/industry.h"
#include "rvart/safe.h"
#include <array>

namespace rv::art {

namespace {

using namespace colour;

constexpr double HALF = BAY_WIDE / 2, THICK = .3;
const Paint Brick = Made(Surface::Brick, 0xFFFFFF, .9, true), Board = Made(Surface::Wood, 0xFFFFFF, .75, true);
const Paint GateGreen = Made(Surface::Wood, 0x3E6B5C, .7), Frames = Made(Surface::Metal, 0xEFE8D6, .5), Dark = Made(Surface::Plain, 0x2A2420, .95);

/** Opening with a flat bow on top, around y = `mid`. */
struct Bow {
	double mid, w, z0, spring, rise; ///< w is half of its width.
	double Radius() const { return (this->w * this->w + this->rise * this->rise) / (2 * this->rise); }
	double Top(double y) const { const double q = this->Radius(), u = std::min(std::abs(y - this->mid), this->w); return this->spring + this->rise - q + std::sqrt(q * q - u * u); }
	/** Half of its width at a height, or less than 0. */
	double Wide(double z) const
	{
		if (z < this->z0 || z >= this->spring + this->rise) return -1;
		if (z <= this->spring) return this->w;
		const double q = this->Radius(), u = q - (this->spring + this->rise - z);
		return std::sqrt(std::max(0.0, q * q - u * u));
	}
};

/** Bricks on a flat face at x. `reach` gives the half width of the face at a height, `bow` an opening in it. */
template <class Reach> void Bricks(Shape &s, double x, double y0, double y1, double z0, double z1, Reach reach, const Bow *bow, Random &r)
{
	constexpr double LONG = .36, TALL = .1333, GAP = .015, E = .012;
	const int rows = static_cast<int>(std::lround((z1 - z0) / TALL));
	const double tall = (z1 - z0) / rows;
	for (int row = 0; row < rows; row++) {
		const double z = z0 + row * tall, top = z + tall - GAP, limit = reach(top);
		const double low = std::max(y0, -limit), high = std::min(y1, limit), hole = bow == nullptr ? -1 : std::max(bow->Wide(z), bow->Wide(top));
		auto lay = [&](double from, double to) {
			for (double at = from - (row % 2 != 0 ? (LONG + GAP) / 2 : 0); at < to; at += LONG + GAP) {
				const double a = std::max(at, from) + GAP / 2, b = std::min(at + LONG, to - GAP / 2);
				if (b - a < .04) continue;
				const double out = x + .02 + r.Around(.005);
				const Paint p = Vary(r.Chance(.07) ? Brick.Times(.74) : Brick, r, .11);
				const V3 q[] = {{out, a + E, z + E}, {out, b - E, z + E}, {out, b - E, top - E}, {out, a + E, top - E}}, f[] = {{x, a, z}, {x, b, z}, {x, b, top}, {x, a, top}}, n[] = {{1, 0, 0}, {.6, 0, -.8}, {.6, .8, 0}, {.6, 0, .8}, {.6, -.8, 0}};
				s.Quad({q[0], q[1], q[2], q[3]}, {n[0], n[0], n[0], n[0]}, p);
				for (int k = 0; k < 4; k++) s.Quad({f[k], f[(k + 1) % 4], q[(k + 1) % 4], q[k]}, {n[k + 1], n[k + 1], n[0], n[0]}, p);
			}
		};
		if (hole > 0) { lay(low, bow->mid - hole); lay(bow->mid + hole, high); } else lay(low, high);
	}
}

/** The wall behind the bricks, closed on both sides. */
void Skin(Shape &s, double high, const Bow *bow, const Paint &paint)
{
	std::vector<double> cuts{-HALF, HALF};
	if (bow != nullptr) for (int i = 0; i <= 12; i++) cuts.push_back(bow->mid + bow->w * (i / 6.0 - 1));
	std::sort(cuts.begin(), cuts.end());
	auto wall = [&](double a, double b, double za0, double zb0, double za1, double zb1) {
		s.Quad({0, a, za0}, {0, b, zb0}, {0, b, zb1}, {0, a, za1}, paint);
		s.Quad({-THICK, b, zb0}, {-THICK, a, za0}, {-THICK, a, za1}, {-THICK, b, zb1}, Dark);
	};
	for (size_t i = 0; i + 1 < cuts.size(); i++) {
		const double a = cuts[i], b = cuts[i + 1], m = (a + b) / 2;
		if (bow == nullptr || std::abs(m - bow->mid) > bow->w) { wall(a, b, 0, 0, high, high); continue; }
		if (bow->z0 > 0) wall(a, b, 0, 0, bow->z0, bow->z0);
		wall(a, b, bow->Top(a), bow->Top(b), high, high);
		s.Quad({-THICK, a, bow->Top(a)}, {-THICK, b, bow->Top(b)}, {0, b, bow->Top(b)}, {0, a, bow->Top(a)}, paint);
	}
	if (bow == nullptr) return;
	const double l = bow->mid - bow->w, h = bow->mid + bow->w;
	s.Quad({-THICK, l, bow->z0}, {-THICK, l, bow->spring}, {0, l, bow->spring}, {0, l, bow->z0}, paint);
	s.Quad({0, h, bow->z0}, {0, h, bow->spring}, {-THICK, h, bow->spring}, {-THICK, h, bow->z0}, paint);
}

/** Bricks on their side over an opening, with a stone in the middle. */
void Arch(Shape &s, const Bow &b, Random &r)
{
	const double q = b.Radius(), end = std::asin(b.w / q), length = 2 * end * q;
	const int count = std::max(5, static_cast<int>(length / .125) | 1);
	for (int i = 0; i < count; i++) {
		const double t = -end + 2 * end * (i + .5) / count, wide = length / count / 2 - .006;
		const bool key = i == count / 2;
		const Placed placed(s, s.at.Moved({0, b.mid + q * std::sin(t), b.spring + b.rise - q + q * std::cos(t)}).Rolled(-t));
		s.Box({-.02, -wide * (key ? 1.25 : 1), 0}, {key ? .085 : .055, wide * (key ? 1.25 : 1), key ? .36 : .29}, key ? Vary(Limestone, r, .04) : Vary(Brick.Times(.84), r, .08), .008);
	}
}

/** Window with iron bars, filled up to its bow. */
void Panes(Shape &s, const Bow &b, int across, double tall, Random &r)
{
	const double x = -.17, step = 2 * b.w / across;
	const int rows = std::max(1, static_cast<int>(std::lround((b.spring - b.z0) / tall)));
	const double high = (b.spring - b.z0) / rows;
	for (int i = 0; i < across; i++) {
		const double l = b.mid - b.w + i * step, h = l + step;
		for (int k = 0; k <= rows; k++) {
			const double z = b.z0 + k * high, tilt = r.Around(.006);
			const Paint glass = Vary(Glass, r, .22);
			if (k < rows) s.Quad({x + tilt, l, z}, {x - tilt, h, z}, {x - tilt, h, z + high}, {x + tilt, l, z + high}, glass);
			else s.Quad({x, l, z}, {x, h, z}, {x, h, b.Top(h) + .01}, {x, l, b.Top(l) + .01}, glass);
		}
		s.Quad({x - .02, h, b.z0}, {x - .02, l, b.z0}, {x - .02, l, b.Top(l) + .01}, {x - .02, h, b.Top(h) + .01}, Glass); // Seen from inside, through an open door.
		if (i > 0) s.Box({x - .01, l - .022, b.z0}, {x + .035, l + .022, b.Top(l)}, Frames, .006);
	}
	for (int k = 1; k <= rows; k++) s.Box({x - .01, b.mid - b.w, b.z0 + k * high - .022}, {x + .040, b.mid + b.w, b.z0 + k * high + .022}, Frames, .006);
	/* A part that opens, and the frame around it all. */
	if (across >= 3 && rows >= 3) {
		const double l = b.mid - step / 2, z = b.z0 + (rows - 1) * high;
		for (double y : {l, l + step}) s.Box({x, y - .035, z - high}, {x + .055, y + .035, z}, Frames, .008);
		for (double q : {z - high, z}) s.Box({x, l - .035, q - .035}, {x + .058, l + step + .035, q + .035}, Frames, .008);
	}
	for (double k : {-1.0, 1.0}) s.Box({x - .02, b.mid + k * b.w - .04, b.z0}, {x + .06, b.mid + k * b.w + .04, b.spring + .02}, Frames, .008);
	for (int i = 0; i < 8; i++) { const double u = b.mid + b.w * (i / 4.0 - 1), v = b.mid + b.w * ((i + 1) / 4.0 - 1); s.Beam({x + .02, u, b.Top(u) - .02}, {x + .02, v, b.Top(v) - .02}, {1, 0, 0}, .08, .06, Frames, .008); }
}

/** A leaf of a gate: planks, a frame and a cross. */
void GateLeaf(Shape &s, double y0, double y1, double z0, double z1, const Paint &paint, bool swap, Random &r)
{
	const int count = std::max(3, static_cast<int>((y1 - y0) / .19));
	for (int i = 0; i < count; i++) { const double a = y0 + (y1 - y0) * i / count, b = y0 + (y1 - y0) * (i + 1) / count; s.Box({-.13, a + .004, z0}, {-.085 + r.Around(.004), b - .004, z1}, Vary(paint, r, .08), .008); }
	const double middle = z0 + (z1 - z0) * .5;
	for (double z : {z0 + .14, middle, z1 - .12}) s.Box({-.09, y0 + .02, z - .085}, {-.035, y1 - .02, z + .085}, paint.Times(1.18), .012);
	for (int k = 0; k < 2; k++) { const double a = k == 0 ? z0 + .22 : middle + .09, b = k == 0 ? middle - .09 : z1 - .2; s.Beam({-.065, swap ? y1 - .1 : y0 + .1, a}, {-.065, swap ? y0 + .1 : y1 - .1, b}, {1, 0, 0}, .045, .15, paint.Times(1.10), .01); }
	for (double z : {z0 + .14, z1 - .12}) s.Box({-.04, swap ? y1 - .75 : y0 + .02, z - .035}, {-.024, swap ? y1 - .02 : y0 + .75, z + .035}, Iron, .004);
}

/** Pillars at both ends of a bay. */
void Pillars(Shape &s, double high, double wide, Random &r)
{
	auto always = [](double) { return 1e9; };
	for (double k : {-1.0, 1.0}) {
		const double a = k < 0 ? -HALF : HALF - wide, b = a + wide, out = .10, in = k < 0 ? b : a;
		s.Quad({out, a, 0}, {out, b, 0}, {out, b, high}, {out, a, high}, Mortar);
		if (k < 0) s.Quad({out, in, 0}, {0, in, 0}, {0, in, high}, {out, in, high}, Brick.Times(.9)); else s.Quad({0, in, 0}, {out, in, 0}, {out, in, high}, {0, in, high}, Brick.Times(.9));
		Bricks(s, out, a, b, .17, high, always, nullptr, r);
	}
}

void BrickBay(Shape &s, int kind)
{
	Random r(6100 + kind);
	const double high = kind == piece::BRICK_TALL || kind == piece::BRICK_GATE ? 2 * STOREY : STOREY;
	Bow bow{};
	switch (kind) {
		case piece::BRICK_WINDOW: bow = {0, .72, .95, 2.30, .20}; break;
		case piece::BRICK_DOOR: bow = {-.45, .58, 0, 2.25, .18}; break;
		case piece::BRICK_TALL: bow = {0, 1.02, 1.05, 4.75, .48}; break;
		case piece::BRICK_GATE: bow = {0, 1.45, 0, 4.35, .55}; break;
		default: break;
	}
	const bool open = bow.w > 0, ground = open && bow.z0 == 0;
	Skin(s, high, open ? &bow : nullptr, Mortar);
	Bricks(s, 0, -HALF + .30, HALF - .30, .1333 * 1.25, high, [](double) { return 1e9; }, open ? &bow : nullptr, r);
	Pillars(s, high, .30, r);
	/* A band of stone at each floor. */
	auto band = [&](double a, double b) { for (int i = 0; i < 4; i++) { const double u = std::max(a, -HALF + i), v = std::min(b, -HALF + i + 1.0); if (v - u > .05) s.Box({-.02, u + .003, 0}, {.14, v - .003, .165}, Vary(Limestone, r, .05), .015); } };
	if (ground) { band(-HALF, bow.mid - bow.w); band(bow.mid + bow.w, HALF); } else band(-HALF, HALF);
	if (!open) {
		/* A field of bricks that lies deeper would be hidden, so a blank bay gets a pattern and an iron anchor. */
		for (int i = 0; i < 7; i++) for (double k : {-1.0, 1.0}) { const double y = -1.2 + i * .4; s.Beam({.03, y - .2, 1.65 + (k > 0 ? 0 : .40)}, {.03, y + .2, 1.65 + (k > 0 ? .40 : 0)}, {1, 0, 0}, .05, .09, PaleBrick, .01); }
		return;
	}
	Arch(s, bow, r);
	if (!ground) {
		s.Box({-.20, bow.mid - bow.w - .10, bow.z0 - .13}, {.12, bow.mid + bow.w + .10, bow.z0 + .01}, Vary(Limestone, r, .04), .018);
		if (kind == piece::BRICK_TALL) Panes(s, bow, 4, .62, r); else Panes(s, bow, 3, .45, r);
		return;
	}
	s.Box({-.30, bow.mid - bow.w, -.06}, {.12, bow.mid + bow.w, .045}, Rubble, .015); // Threshold.
	Bow light = bow;
	light.z0 = kind == piece::BRICK_GATE ? 3.35 : 2.02;
	light.spring = bow.spring;
	s.Box({-.20, bow.mid - bow.w, light.z0 - .16}, {-.03, bow.mid + bow.w, light.z0}, GateGreen.Times(1.2), .015);
	Panes(s, light, kind == piece::BRICK_GATE ? 6 : 3, .5, r);
	if (kind == piece::BRICK_GATE) {
		GateLeaf(s, -bow.w, -.01, .05, light.z0 - .15, GateGreen, false, r);
		GateLeaf(s, .01, bow.w, .05, light.z0 - .15, GateGreen, true, r);
		for (double k : {-1.0, 1.0}) { s.Bar({-.05, k * .12, 1.35}, {.03, k * .12, 1.35}, .018, .018, 8, Iron); s.Bar({.02, k * .12, 1.2}, {.02, k * .12, 1.5}, .018, .018, 8, Iron); s.Lathe({.10, k * (bow.w + .02), .0}, {{.15, 0}, {.13, .35}, {.07, .55}, {0, .60}}, 12, Rubble); } // Stones that keep carts off the wall.
	} else {
		GateLeaf(s, bow.mid - bow.w, bow.mid + bow.w, .05, light.z0 - .15, GateGreen, false, r);
		s.Bar({-.05, bow.mid + .45, 1.05}, {.02, bow.mid + .45, 1.05}, .03, .035, 10, Brass);
	}
}

void BrickCorner(Shape &s)
{
	/* The corner of the building lies at 0, 0; x and y point out of its two walls. */
	Random r(6120);
	constexpr double WIDE = .46, OUT = .13;
	s.Box({-WIDE, -WIDE, 0}, {OUT, OUT, STOREY}, Mortar, .001);
	auto always = [](double) { return 1e9; };
	const double c = (OUT - WIDE) / 2, h = (OUT + WIDE) / 2;
	{ const Placed placed(s, s.at.Moved({0, c, 0})); Bricks(s, OUT, -h, h, .17, STOREY, always, nullptr, r); }
	{ const Placed placed(s, s.at.Moved({c, 0, 0}).Turned(Pi / 2)); Bricks(s, OUT, -h, h, .17, STOREY, always, nullptr, r); }
	s.Box({-WIDE - .03, -WIDE - .03, 0}, {OUT + .05, OUT + .05, .167}, Limestone, .015);
	for (int i = 0; i < 3; i++) { const double z = .78 + i * .92; s.Box({-WIDE - .02, -WIDE - .02, z}, {OUT + .045, OUT + .045, z + .26}, Vary(Limestone, r, .06), .02); }
}

/** Boards that stand upright, each a bit different, with laths over the joints. */
void Planks(Shape &s, double y0, double y1, double z0, const SafeFunction<double(double)> &top, const Bow *bow, Random &r)
{
	const int count = static_cast<int>(std::lround((y1 - y0) / .235));
	for (int i = 0; i < count; i++) {
		const double a = y0 + (y1 - y0) * i / count, b = y0 + (y1 - y0) * (i + 1) / count, m = (a + b) / 2;
		const Paint p = Vary(Board, r, .10);
		auto board = [&](double low, double high0, double high1) {
			if (std::min(high0, high1) - low < .03) return;
			const double x = .035 + r.Around(.006), g = .008;
			const V3 q[] = {{x, a + g, low}, {x, b - g, low}, {x, b - g, high1}, {x, a + g, high0}};
			s.Quad(q[0], q[1], q[2], q[3], p);
			s.Quad({0, a + g, low}, q[0], q[3], {0, a + g, high0}, p.Times(.8));
			s.Quad(q[1], {0, b - g, low}, {0, b - g, high1}, q[2], p.Times(.8));
			s.Quad({0, a + g, low}, {0, b - g, low}, q[1], q[0], p.Times(.7));
			if (i > 0) s.Beam({.045, a, low + .01}, {.045, a, high0 - .01}, {0, 1, 0}, .055, .03, p.Times(1.05), .006);
		};
		if (bow != nullptr && std::abs(m - bow->mid) < bow->w) { board(z0, bow->z0, bow->z0); board(bow->spring + bow->rise, top(a), top(b)); } else board(z0, top(a), top(b));
	}
}

/** Round logs, one above the other, with an opening. `reach` is how far they go at a height. */
template <class Reach> void Logs(Shape &s, double z0, double z1, Reach reach, const Bow *bow, Random &r)
{
	const int rows = std::max(1, static_cast<int>(std::lround((z1 - z0) / .24)));
	const double tall = (z1 - z0) / rows;
	for (int row = 0; row < rows; row++) {
		const double z = z0 + (row + .5) * tall, end = reach(z + tall * .3);
		auto log = [&](double a, double b) { if (b - a > .1) s.Bar({.0, a, z}, {.0, b, z}, tall * .52, tall * .52, 10, Vary(Board, r, .12), false); };
		if (end < .1) continue;
		if (bow != nullptr && z + tall * .4 > bow->z0 && z - tall * .4 < bow->spring + bow->rise) { log(-end, std::max(-end, bow->mid - bow->w)); log(std::min(end, bow->mid + bow->w), end); } else log(-end, end);
	}
}

void WoodBay(Shape &s, int kind, bool logs = false)
{
	Random r(6200 + kind + logs * 50);
	Bow bow{};
	switch (kind) {
		case piece::WOOD_WINDOW: bow = {0, .60, 1.15, 2.15, .001}; break;
		case piece::WOOD_DOOR: bow = {-.5, .55, 0, 2.15, .001}; break;
		case piece::WOOD_GATE: bow = {0, 1.55, 0, 2.90, .001}; break;
		default: break;
	}
	const bool open = bow.w > 0, ground = open && bow.z0 == 0;
	Skin(s, STOREY, open ? &bow : nullptr, Board.Times(.6));
	if (logs) Logs(s, .53, STOREY, [](double) { return HALF; }, open ? &bow : nullptr, r); else Planks(s, -HALF, HALF, .5, [](double) { return STOREY; }, open ? &bow : nullptr, r);
	/* Low wall of field stones. */
	auto stones = [&](double a, double b) {
		for (int row = 0; row < 2; row++) for (double y = a; y < b - .02;) {
			double to = y + r.In(.28, .56);
			if (b - to < .2) to = b;
			const double deep = .07 + r.In(0, .035);
			s.Box({-.05, y + .008, row * .25 + .004}, {deep, to - .008, row * .25 + .246}, Vary(Rubble, r, .14), .035);
			y = to;
		}
		s.Box({-.04, a, .485}, {.115, b, .535}, Vary(Oak, r, .05), .012);
	};
	if (ground) { stones(-HALF, bow.mid - bow.w); stones(bow.mid + bow.w, HALF); } else stones(-HALF, HALF);
	/* Posts at the ends of the bay, with struts. */
	if (!logs) { for (double k : {-1.0, 1.0}) s.Box({.0, k > 0 ? HALF - .09 : -HALF, .53}, {.085, k > 0 ? HALF : -HALF + .09, STOREY}, Oak, .012); s.Box({.0, -HALF, STOREY - .16}, {.095, HALF, STOREY - .005}, Vary(Oak, r, .05), .014); }
	if (!open && logs) return;
	if (!open) { for (double k : {-1.0, 1.0}) s.Beam({.062, k * (HALF - .1), 1.5}, {.062, k * .35, STOREY - .16}, {1, 0, 0}, .05, .13, Oak, .012); return; }
	const Paint trim = Made(Surface::Wood, 0xF2EAD8, .7);
	const double l = bow.mid - bow.w, h = bow.mid + bow.w, x1 = logs ? .16 : .10;
	for (double y : {l - .055, h + .055}) s.Box({-.20, y - .065, bow.z0 == 0 ? .0 : bow.z0 - .06}, {x1, y + .065, bow.spring + .10}, trim, .012);
	s.Box({-.20, l - .16, bow.spring}, {x1 + .015, h + .16, bow.spring + .14}, trim, .012);
	if (!ground) {
		s.Box({-.20, l - .16, bow.z0 - .10}, {x1 + .04, h + .16, bow.z0 + .005}, trim, .012);
		for (int i = 0; i < 2; i++) for (int k = 0; k < 2; k++) { const double y = l + i * bow.w, z = bow.z0 + k * .5; s.Quad({-.12, y, z}, {-.12, y + bow.w, z}, {-.12, y + bow.w, z + .5}, {-.12, y, z + .5}, Vary(Glass, r, .2)); }
		s.Box({-.13, bow.mid - .03, bow.z0}, {-.07, bow.mid + .03, bow.spring}, trim, .008);
		s.Box({-.13, l, bow.z0 + .47}, {-.065, h, bow.z0 + .53}, trim, .008);
		return;
	}
	if (kind == piece::WOOD_GATE) {
		GateLeaf(s, l, -.01, .05, bow.spring - .02, Oak.Times(1.35), false, r);
		GateLeaf(s, .01, h, .05, bow.spring - .02, Oak.Times(1.35), true, r);
	} else {
		/* The upper half stands open. */
		GateLeaf(s, l, h, .05, 1.15, Oak.Times(1.35), false, r);
		s.Quad({-.25, l, 1.0}, {-.25, h, 1.0}, {-.25, h, bow.spring}, {-.25, l, bow.spring}, Dark);
		const Placed placed(s, s.at.Moved({.07, h + .10, 1.2}).Turned(.25));
		s.Box({0, 0, 0}, {.05, 1.05, .92}, Vary(Oak.Times(1.35), r, .05), .012);
		for (double z : {.14, .78}) s.Box({.045, .03, z - .05}, {.075, 1.02, z + .05}, Oak.Times(1.5), .01);
	}
}

void WoodCorner(Shape &s, bool logs = false)
{
	Random r(6231);
	if (!logs) s.Box({-.24, -.24, .51}, {.10, .10, STOREY}, Oak, .02);
	else for (int i = 0; i < 11; i++) { // The logs of both walls cross, and their sawn ends are light.
		constexpr double TALL = (STOREY - .53) / 11;
		const double z = .53 + (i + .5) * TALL, end = .30 + r.Around(.03);
		const bool x = i % 2 == 0;
		const V3 a = x ? V3{-.2, 0, z} : V3{0, -.2, z}, b = x ? V3{end, 0, z} : V3{0, end, z}, way = x ? V3{1, 0, 0} : V3{0, 1, 0};
		s.Bar(a, b, TALL * .53, TALL * .53, 10, Vary(Board, r, .10)); s.Bar(b, b + way * .008, TALL * .45, TALL * .44, 10, Made(Surface::Wood, 0xE2BE8C, .8)); s.Bar(b, b + way * .014, .035, .03, 8, Oak);
	}
	for (int i = 0; i < 2; i++) s.Box({-.36 + i * .05, -.31 - i * .05, i * .26}, {.13, .13, i * .26 + .25}, Vary(Rubble, r, .1), .035);
}

/** Triangle on the end of a hall. y runs from -span / 2 to span / 2, and z from the top of the wall. */
void Gable(Shape &s, double span, bool brick, bool logs = false)
{
	Random r(6300 + static_cast<int>(span) * 2 + brick);
	const double half = span / 2, rise = half * WORKS_PITCH, wide = span > 10 ? 1 : .75;
	const Bow bow{0, .5 * wide, rise * .20, rise * .20 + (brick ? 1.25 : 1.3) * wide, brick ? .49 * wide : .001};
	auto top = [&](double y) { return std::max(0.0, half - std::abs(y)) * WORKS_PITCH; };
	/* Wall, in strips around the opening. */
	std::vector<double> cuts{-half, 0, half};
	for (int i = 0; i <= 12; i++) if (i != 6) cuts.push_back(bow.w * (i / 6.0 - 1));
	std::sort(cuts.begin(), cuts.end());
	const Paint back = brick ? Mortar : Board.Times(.6);
	for (size_t i = 0; i + 1 < cuts.size(); i++) {
		const double a = cuts[i], b = cuts[i + 1], m = (a + b) / 2;
		auto wall = [&](double a0, double b0, double a1, double b1) {
			s.Quad({0, a, a0}, {0, b, b0}, {0, b, b1}, {0, a, a1}, back);
			s.Quad({-THICK, b, b0}, {-THICK, a, a0}, {-THICK, a, a1}, {-THICK, b, b1}, Dark);
		};
		if (std::abs(m) > bow.w) { wall(0, 0, top(a), top(b)); continue; }
		wall(0, 0, bow.z0, bow.z0);
		wall(bow.Top(a), bow.Top(b), top(a), top(b));
		s.Quad({-THICK, a, bow.Top(a)}, {-THICK, b, bow.Top(b)}, {0, b, bow.Top(b)}, {0, a, bow.Top(a)}, back);
	}
	for (double k : {-1.0, 1.0}) { const double y = k * bow.w; if (k < 0) s.Quad({-THICK, y, bow.z0}, {-THICK, y, bow.spring}, {0, y, bow.spring}, {0, y, bow.z0}, back); else s.Quad({0, y, bow.z0}, {0, y, bow.spring}, {-THICK, y, bow.spring}, {-THICK, y, bow.z0}, back); }
	if (brick) {
		Bricks(s, 0, -half, half, .17, rise, [&](double z) { return half - z / WORKS_PITCH; }, &bow, r);
		s.Box({-.02, -half, 0}, {.14, half, .165}, Limestone, .015);
		Arch(s, bow, r);
		s.Box({-.20, -bow.w - .1, bow.z0 - .13}, {.12, bow.w + .1, bow.z0 + .01}, Limestone, .015);
		Panes(s, bow, 4, .4, r);
		/* Stones on the slopes, with feet and a ball at the top. */
		for (double k : {-1.0, 1.0}) {
			const int count = static_cast<int>(half / .8);
			const V3 a{0, k * (half + .10), .26}, b{0, 0, rise + .36};
			for (int i = 0; i < count; i++) s.Beam(Mix(a, b, (i + .01) / count) + V3{-.11, 0, 0}, Mix(a, b, (i + .99) / count) + V3{-.11, 0, 0}, {1, 0, 0}, .52, .24, Vary(Limestone, r, .05), .02);
			s.Box({-.38, k * (half - .06) - .28, -.12}, {.17, k * (half - .06) + .28, .52}, Limestone, .025);
		}
		s.Box({-.36, -.24, rise + .1}, {.15, .24, rise + .70}, Limestone, .025);
		s.Lathe({-.10, 0, rise + .69}, {{.13, 0}, {.08, .07}, {.17, .22}, {.17, .30}, {.08, .43}, {0, .46}}, 14, Limestone);
	} else {
		if (logs) Logs(s, 0, rise, [&](double z) { return half - z / WORKS_PITCH; }, &bow, r); else { Planks(s, -half, half, 0, [&](double y) { return top(y) - .04; }, &bow, r); s.Box({0, -half, -.10}, {.12, half, .12}, Oak, .015); }
		/* Door of the hay loft, with a beam and a rope above it. */
		GateLeaf(s, -bow.w, bow.w, bow.z0 + .01, bow.spring, Oak.Times(1.35), false, r);
		for (double k : {-1.0, 1.0}) s.Box({-.15, k * (bow.w + .05) - .06, bow.z0 - .08}, {.09, k * (bow.w + .05) + .06, bow.spring + .1}, Made(Surface::Wood, 0xF2EAD8, .7), .012);
		for (double z : {bow.z0 - .06, bow.spring + .05}) s.Box({-.15, -bow.w - .14, z - .06}, {.105, bow.w + .14, z + .06}, Made(Surface::Wood, 0xF2EAD8, .7), .012);
		s.Beam({-.1, 0, rise - .55}, {1.15, 0, rise - .55}, {0, 1, 0}, .14, .18, Oak, .015);
		s.Beam({0, 0, rise - 1.05}, {.75, 0, rise - .62}, {0, 1, 0}, .09, .10, Oak, .012);
		s.Bar({1.0, -.05, rise - .75}, {1.0, .05, rise - .75}, .11, .11, 14, Iron);
		s.Bar({1.0, .10, rise - .74}, {1.0, .10, bow.z0 + .3}, .016, .016, 6, Pine, false);
		for (double k : {-1.0, 1.0}) s.Beam({.24, k * (half + .30), -.13}, {.24, 0, rise + .06}, {1, 0, 0}, .06, .26, Made(Surface::Wood, 0xF2EAD8, .7), .012);
	}
}

} // namespace

/** Dry grass in thick layers. The corners are those of TilePlane. */
void Thatch(Shape &s, V3 a, V3 b, V3 d, Random &r)
{
	Frame f; f.o = a; f.y = Norm(b - a); f.z = Norm(d - a); f.x = Cross(f.y, f.z);
	const double wide = Len(b - a), high = Len(d - a);
	const Placed placed(s, Frame{s.at.At(f.o), s.at.Way(f.x), s.at.Way(f.y), s.at.Way(f.z)});
	const Paint straw = Made(Surface::Leaf, 0xC9A25C, .95), old = Made(Surface::Leaf, 0x9A7A48, .95), fresh = Made(Surface::Leaf, 0xDDBB72, .95);
	const int rows = std::max(2, static_cast<int>(std::lround(high / .75)));
	/* A closed body below the loose straw, without a gap at any place. From far away the straw is left out, and then this is the roof.
	 * It is not of Surface::Leaf: leaves share no points in the game, so far away they would come apart. */
	const Paint body = Made(Surface::Cloth, 0xBF9956, .95), below = Made(Surface::Cloth, 0x93744A, .95);
	constexpr double OUT = .27, BACK = .02;
	auto low = [&](int row) { return high * row / rows - (row == 0 ? .10 : .06); };
	auto under = [&](int row) { return row == 0 ? .05 : .205; };
	for (int row = 0; row < rows; row++) {
		const double z0 = low(row), z1 = row + 1 < rows ? low(row + 1) : high + .06, at = row + 1 < rows ? under(row + 1) : .19;
		const Paint p = Vary(body, r, .05);
		s.Quad({OUT, 0, z0}, {OUT, wide, z0}, {at, wide, z1}, {at, 0, z1}, p);
		s.Quad({under(row), 0, z0}, {under(row), wide, z0}, {OUT, wide, z0}, {OUT, 0, z0}, below);
		if (row == 0) s.Quad({BACK, 0, z0}, {BACK, wide, z0}, {under(0), wide, z0}, {under(0), 0, z0}, below);
		s.Quad({BACK, 0, z0}, {BACK, 0, z1}, {BACK, wide, z1}, {BACK, wide, z0}, Pine.Times(.7));
		for (double y : {0.0, wide}) {
			const V3 k{BACK, y, z0}, u{under(row), y, z0}, o{OUT, y, z0}, t{at, y, z1}, e{BACK, y, z1};
			for (const auto &[i, j, l] : {std::array{k, u, t}, std::array{u, o, t}, std::array{k, t, e}}) if (y == 0) s.Tri(i, j, l, below); else s.Tri(i, l, j, below);
		}
		if (row + 1 == rows) s.Quad({at, 0, z1}, {at, wide, z1}, {BACK, wide, z1}, {BACK, 0, z1}, below);
	}
	for (int row = 0; row < rows; row++) {
		/* Each layer lies over the one below it, and its edge hangs down. */
		const double z0 = low(row), z1 = high * (row + 1) / rows, out = OUT;
		const int count = static_cast<int>(wide * 34);
		for (int i = 0; i < count; i++) {
			const double y = r.In(.03, wide - .03), z = r.Chance(.45) ? z0 + r.In(0, .10) : r.In(z0, z1), lean = r.Around(.16);
			Leaf(s, {.20 + (out - .20) * (1 - (z - z0) / (z1 - z0)), y, z + .12}, Norm({.10, lean, -1}), {1, 0, 0}, r.In(.24, .42), .045, Vary(r.Chance(.3) ? old : r.Chance(.5) ? fresh : straw, r, .12));
		}
	}
}

namespace {

/** Way of covering a roof beyond tiles and slates. */
enum class Skins : uint8_t { Tiles, Shingles, Thatch };

/** 4 m of a roof along y, for a hall of `span` wide in x. z = 0 is the top of the walls. */
void Roof(Shape &s, double span, Cover cover, Skins skin = Skins::Tiles)
{
	Random r(6400 + static_cast<int>(span) * 2 + static_cast<int>(cover) + static_cast<int>(skin) * 7);
	const double half = span / 2, over = .38, lift = .10, low = lift - over * WORKS_PITCH, top = lift + half * WORKS_PITCH;
	for (double k : {-1.0, 1.0}) {
		const double x = k * (half + over);
		const V3 a{x, k > 0 ? -HALF : HALF, low}, b{x, -a.y, low}, c{0, b.y, top}, d{0, a.y, top};
		if (skin == Skins::Shingles) ClimePlane(s, a, b, c, d, false, Cover::Slate, r); else if (skin == Skins::Thatch) Thatch(s, a, b, d, r); else TilePlane(s, a, b, c, d, cover, r);
		/* Feet of the rafters, and a gutter. */
		for (int i = 0; i < 5; i++) { const double y = -HALF + .4 + i * .8; s.Beam({k * (half - .1), y, .0}, {k * (half + over - .03), y, low - .06}, {0, 1, 0}, .09, .13, Oak, .012); }
		if (skin != Skins::Tiles) continue;
		const double g = k * (half + over + .09);
		for (int i = 0; i < 7; i++) { // Half of a tube, seen from both sides.
			const double t = -Pi * i / 7, u = -Pi * (i + 1) / 7, q = .085;
			const V3 p0{g + q * std::cos(t), 0, low + q * std::sin(t)}, p1{g + q * std::cos(u), 0, low + q * std::sin(u)}, y{0, HALF, 0};
			s.Quad(p0 + y, p0 - y, p1 - y, p1 + y, Zinc);
			const V3 n = Norm(p0 + p1 - V3{2 * g, 0, 2 * low}) * -.012;
			s.Quad(p0 - y + n, p0 + y + n, p1 + y + n, p1 - y + n, Zinc.Times(.8));
		}
	}
	if (skin == Skins::Shingles) ClimeRidge(s, {0, -HALF, top}, {0, HALF, top}, false, Cover::Slate, r);
	else if (skin == Skins::Tiles) {
		RidgeTiles(s, {0, -HALF, top + .08}, {0, HALF, top + .08}, cover, r);
		for (Triangle &t : s.triangles) if (t.paint.surface == Surface::Tile) t.paint.tinted = true; // RoofTint.
	}
	else { // A thick roll, held by crossed sticks.
		s.Bar({0, -HALF, top + .20}, {0, HALF, top + .20}, .26, .26, 12, Made(Surface::Cloth, 0xB8924F, .95), true);
		for (int i = 0; i < 5; i++) for (double k : {-1.0, 1.0}) { const double y = -HALF + .4 + i * .8; s.Beam({k * -.18, y + k * .05, top + .62}, {k * .62, y + k * .05, top - .05}, {0, 1, 0}, .06, .06, Oak, .01); }
		for (int i = 0; i < 160; i++) { const double y = r.In(-HALF + .02, HALF - .02), t = r.In(.3, Pi - .3); Leaf(s, {.25 * std::cos(t), y, top + .2 + .25 * std::sin(t)}, Norm({std::cos(t) * 1.2, r.Around(.3), -.9}), {std::cos(t), 0, std::sin(t)}, r.In(.2, .38), .045, Vary(Made(Surface::Leaf, r.Chance(.5) ? 0xC9A25C : 0x9A7A48, .95), r, .12)); }
	}
}

/** Row of teeth below a roof. */
void Cornice(Shape &s)
{
	Random r(6500);
	for (int i = 0; i < 14; i++) { const double y = -HALF + (i + .5) * BAY_WIDE / 14; s.Box({-.02, y - .075, -.36}, {.14, y + .075, -.16}, Vary(Brick.Times(.92), r, .08), .012); }
	for (int i = 0; i < 4; i++) s.Box({-.05, -HALF + i + .003, -.17}, {.19, -HALF + i + .997, -.01}, Vary(Limestone, r, .05), .02);
}

/** Small roof with windows along a ridge, 4 m long. z = 0 is the ridge below it. */
void Monitor(Shape &s, bool end)
{
	Random r(6510 + end);
	constexpr double WIDE = 1.15, HIGH = .75, DEEP = -1.0;
	const Paint trim = Made(Surface::Wood, 0xEFE8D6, .7);
	if (end) { // Closes one end, and looks along y.
		const V3 o[] = {{0, -WIDE, DEEP}, {0, WIDE, DEEP}, {0, WIDE, HIGH}, {0, 0, HIGH + .72}, {0, -WIDE, HIGH}};
		const Placed placed(s, s.at.Turned(Pi / 2));
		s.Plate(o, -.06, .02, trim.Times(.92));
		for (int i = 0; i < 6; i++) s.Beam({.05, -.42, .12 + i * .13}, {.05, .42, .12 + i * .13}, {1, 0, .7}, .10, .025, trim, .006);
		for (double k : {-1.0, 1.0}) s.Beam({.05, k * (WIDE + .22), HIGH - .10}, {.05, 0, HIGH + .80}, {1, 0, 0}, .10, .18, trim, .012);
		return;
	}
	for (double k : {-1.0, 1.0}) {
		const Placed placed(s, s.at.Turned(k > 0 ? 0 : Pi));
		s.Box({WIDE - .10, -HALF, DEEP}, {WIDE, HALF, .0}, trim.Times(.9), .012);
		s.Box({WIDE - .12, -HALF, HIGH - .12}, {WIDE + .03, HALF, HIGH + .02}, trim, .012);
		for (int i = 0; i <= 5; i++) s.Box({WIDE - .10, std::max(-HALF, -HALF + i * .8 - .04), .0}, {WIDE + .02, std::min(HALF, -HALF + i * .8 + .04), HIGH - .11}, trim, .010);
		for (int i = 0; i < 5; i++) s.Quad({WIDE - .06, -HALF + i * .8, 0}, {WIDE - .06, -HALF + i * .8 + .8, 0}, {WIDE - .06, -HALF + i * .8 + .8, HIGH}, {WIDE - .06, -HALF + i * .8, HIGH}, Vary(Glass, r, .2));
		TilePlane(s, {WIDE + .25, -HALF, HIGH - .10}, {WIDE + .25, HALF, HIGH - .10}, {0, HALF, HIGH + .76}, {0, -HALF, HIGH + .76}, Cover::Slate, r);
	}
	RidgeTiles(s, {0, -HALF, HIGH + .84}, {0, HALF, HIGH + .84}, Cover::Slate, r);
}

void Foot(Shape &s)
{
	/* 4 m of stones below a wall. */
	Random r(6520);
	for (int row = 0; row < 4; row++) for (double y = -HALF; y < HALF - .02;) {
		double to = y + r.In(.45, .95);
		if (HALF - to < .3) to = HALF;
		s.Box({-.30, y + .006, -1.8 + row * .45}, {.155 + r.In(0, .03), to - .006, -1.8 + (row + 1) * .45 - .008}, Vary(Rubble, r, .12), .03);
		y = to;
	}
}

/** Front of a depot for one track, 6.5 m wide, with a gable and a large opening. */
void DepotFront(Shape &s)
{
	Random r(7110);
	constexpr double WIDE = 3.25, WALL = 2 * STOREY, RISE = 2.35;
	const Bow bow{0, 2.05, 0, 4.35, .72};
	auto top = [&](double y) { return WALL + (1 - std::abs(y) / WIDE) * RISE; };
	std::vector<double> cuts{-WIDE, WIDE};
	for (int i = 0; i <= 16; i++) cuts.push_back(bow.w * (i / 8.0 - 1));
	std::sort(cuts.begin(), cuts.end());
	for (size_t i = 0; i + 1 < cuts.size(); i++) {
		const double a = cuts[i], b = cuts[i + 1];
		const bool gap = std::abs((a + b) / 2) < bow.w;
		const double za = gap ? bow.Top(a) : 0, zb = gap ? bow.Top(b) : 0;
		s.Quad({0, a, za}, {0, b, zb}, {0, b, top(b)}, {0, a, top(a)}, Mortar);
		s.Quad({-THICK, b, zb}, {-THICK, a, za}, {-THICK, a, top(a)}, {-THICK, b, top(b)}, Dark);
		if (gap) s.Quad({-THICK, a, za}, {-THICK, b, zb}, {0, b, zb}, {0, a, za}, Brick.Times(.8));
	}
	s.Quad({-THICK, -bow.w, 0}, {-THICK, -bow.w, bow.spring}, {0, -bow.w, bow.spring}, {0, -bow.w, 0}, Brick.Times(.8));
	s.Quad({0, bow.w, 0}, {0, bow.w, bow.spring}, {-THICK, bow.w, bow.spring}, {-THICK, bow.w, 0}, Brick.Times(.8));
	Bricks(s, 0, -WIDE, WIDE, 0, WALL, [](double) { return 1e9; }, &bow, r);
	Bricks(s, 0, -WIDE, WIDE, WALL + .17, WALL + RISE, [&](double z) { return WIDE * (1 - (z - WALL) / RISE); }, nullptr, r);
	for (double k : {-1.0, 1.0}) {
		s.Box({-.02, k > 0 ? 2.72 : -WIDE, 0}, {.11, k > 0 ? WIDE : -2.72, WALL}, Vary(Brick.Times(.92), r, .02), .015);
		for (int i = 0; i < 9; i++) s.Box({-.02, k * 2.23 - (i % 2 == 0 ? .19 : .12), .02 + i * .48}, {.085, k * 2.23 + (i % 2 == 0 ? .19 : .12), .47 + i * .48}, Vary(Limestone, r, .06), .02);
		s.Lathe({.16, k * 2.12, 0}, {{.17, 0}, {.15, .5}, {.08, .75}, {0, .8}}, 12, Rubble);
	}
	Arch(s, bow, r);
	for (int i = 0; i < 7; i++) s.Box({-.02, -WIDE + i * 2 * WIDE / 7 + .003, WALL}, {.15, -WIDE + (i + 1) * 2 * WIDE / 7 - .003, WALL + .165}, Vary(Limestone, r, .05), .015);
	Bow light = bow;
	light.z0 = 4.33; light.spring = 4.35;
	Panes(s, light, 8, .5, r);
	s.Box({-.25, -bow.w, 4.22}, {-.02, bow.w, 4.36}, GateGreen.Times(1.2), .015);
	s.Bar({-.02, 0, WALL + .95}, {.08, 0, WALL + .95}, .52, .52, 28, Limestone);
	s.Bar({.07, 0, WALL + .95}, {.10, 0, WALL + .95}, .40, .40, 28, Glass);
	for (int i = 0; i < 4; i++) { const double t = i * Pi / 4; s.Beam({.105, -.4 * std::cos(t), WALL + .95 - .4 * std::sin(t)}, {.105, .4 * std::cos(t), WALL + .95 + .4 * std::sin(t)}, {1, 0, 0}, .03, .045, Frames, .005); }
	const V3 peak{-.11, 0, WALL + RISE + .26};
	for (double k : {-1.0, 1.0}) {
		const V3 foot{-.11, k * WIDE, WALL + .16};
		for (int i = 0; i < 4; i++) s.Beam(Mix(foot, peak, (i + .01) / 4), Mix(foot, peak, (i + .99) / 4), {1, 0, 0}, .52, .24, Vary(Limestone, r, .05), .02);
	}
	s.Box({-.36, -.24, WALL + RISE + .1}, {.15, .24, WALL + RISE + .70}, Limestone, .025);
	s.Lathe({-.10, 0, WALL + RISE + .69}, {{.13, 0}, {.08, .07}, {.17, .22}, {.17, .30}, {.08, .43}, {0, .46}}, 14, Limestone);
}

/** Leaf of the door of a depot, along y from its hinge. It looks the same from both sides. */
void DepotDoor(Shape &s)
{
	Random r(7120);
	constexpr double W = 2.035, H = 4.20;
	const Paint green = Made(Surface::Wood, 0xFFFFFF, .65, true);
	for (int i = 0; i < 9; i++) { const double a = .01 + i * (W - .01) / 9; s.Box({-.03, a + .004, .06}, {.03 + r.Around(.003), a + (W - .01) / 9 - .004, H}, Vary(green, r, .07), .008); }
	for (double k : {-1.0, 1.0}) {
		auto x = [&](double a, double b) { return V3{std::min(k * a, k * b), 0, std::max(k * a, k * b)}; };
		const V3 f = x(.025, .075), iron = x(.07, .088);
		for (double z : {.24, 2.1, H - .16}) s.Box({f.x, .03, z - .11}, {f.z, W - .03, z + .11}, green.Times(1.15), .014);
		for (double y : {.13, W - .13}) s.Box({f.x + .002, y - .10, .07}, {f.z - .002, y + .10, H - .01}, green.Times(1.15), .014);
		for (int i = 0; i < 2; i++) s.Beam({k * .048, .22, i == 0 ? .36 : 2.24}, {k * .048, W - .22, i == 0 ? 1.98 : H - .28}, {1, 0, 0}, .045, .17, green.Times(1.08), .012);
		for (double z : {.24, 2.1, H - .16}) s.Box({iron.x, .0, z - .04}, {iron.z, 1.25, z + .04}, Iron, .005);
		s.Bar({k * .08, W - .13, 1.2}, {k * .13, W - .13, 1.2}, .02, .02, 8, Iron);
		s.Bar({k * .13, W - .13, 1.02}, {k * .13, W - .13, 1.38}, .02, .02, 8, Iron);
	}
	for (double z : {.24, 2.1, H - .16}) s.Bar({0, 0, z - .13}, {0, 0, z + .13}, .05, .05, 12, Iron);
}

/* ---- Depots of other times and worlds. Each front is 6.5 m wide and has the same opening as DepotFront. ---- */

constexpr double FRONT = 3.25, TALL = 2 * STOREY, SHED_RISE = 1.35;
const Paint Sheet = Made(Surface::Metal, 0xFFFFFF, .5, true), Trim = Made(Surface::Wood, 0xF2EAD8, .7), Pale = Made(Surface::Metal, 0xF3EFE4, .5), Concrete = Made(Surface::Stone, 0xC9C2B4, .9);

/** The wall of a front with its opening, closed on both sides. `top` is its upper edge. */
template <class F> void FrontSkin(Shape &s, const Bow &bow, F top, const Paint &paint, const Paint &jamb, double deep = THICK)
{
	std::vector<double> cuts;
	for (int i = 0; i <= 26; i++) cuts.push_back(-FRONT + FRONT * i / 13.0);
	for (int i = 0; i <= 16; i++) cuts.push_back(bow.w * (i / 8.0 - 1));
	std::sort(cuts.begin(), cuts.end());
	for (size_t i = 0; i + 1 < cuts.size(); i++) {
		const double a = cuts[i], b = cuts[i + 1];
		if (b - a < 1e-6) continue;
		const bool gap = std::abs((a + b) / 2) < bow.w;
		const double za = gap ? bow.Top(a) : 0, zb = gap ? bow.Top(b) : 0;
		s.Quad({0, a, za}, {0, b, zb}, {0, b, top(b)}, {0, a, top(a)}, paint);
		s.Quad({-deep, b, zb}, {-deep, a, za}, {-deep, a, top(a)}, {-deep, b, top(b)}, Dark);
		s.Quad({0, a, top(a)}, {0, b, top(b)}, {-deep, b, top(b)}, {-deep, a, top(a)}, jamb);
		if (gap) s.Quad({-deep, a, za}, {-deep, b, zb}, {0, b, zb}, {0, a, za}, jamb);
	}
	s.Quad({-deep, -bow.w, 0}, {-deep, -bow.w, bow.spring}, {0, -bow.w, bow.spring}, {0, -bow.w, 0}, jamb);
	s.Quad({0, bow.w, 0}, {0, bow.w, bow.spring}, {-deep, bow.w, bow.spring}, {-deep, bow.w, 0}, jamb);
	for (double k : {-1.0, 1.0}) { const double z = top(k * FRONT); if (k < 0) s.Quad({-deep, -FRONT, 0}, {0, -FRONT, 0}, {0, -FRONT, z}, {-deep, -FRONT, z}, jamb); else s.Quad({0, FRONT, 0}, {-deep, FRONT, 0}, {-deep, FRONT, z}, {0, FRONT, z}, jamb); }
}

/** Boards or logs, with a carved gable. */
void DepotTimber(Shape &s, bool logs)
{
	Random r(7130 + logs);
	const Bow bow{0, 2.05, 0, 4.42, .001};
	auto top = [&](double y) { return TALL + (1 - std::abs(y) / FRONT) * 2.35; };
	FrontSkin(s, bow, top, Board.Times(.6), Board.Times(.7));
	if (logs) Logs(s, .5, TALL + 2.35, [&](double z) { return z < TALL ? FRONT : FRONT * (1 - (z - TALL) / 2.35); }, &bow, r);
	else { Planks(s, -FRONT, FRONT, .45, [&](double y) { return std::min(TALL - .02, top(y)); }, &bow, r); Planks(s, -FRONT, FRONT, TALL + .1, [&](double y) { return top(y) - .03; }, nullptr, r); }
	const double x = logs ? .17 : .10;
	/* Foot of field stones, posts beside the door and a heavy beam above it. */
	for (double k : {-1.0, 1.0}) {
		for (int row = 0; row < 2; row++) for (int i = 0; i < 3; i++) { const double a = 2.06 + i * .397, b = a + .39; s.Box({-.05, k > 0 ? a : -b, row * .25 + .004}, {x + r.In(0, .03), k > 0 ? b : -a, row * .25 + .246}, Vary(Rubble, r, .14), .03); }
		s.Box({-.2, k > 0 ? 2.06 : -2.36, .02}, {x + .05, k > 0 ? 2.36 : -2.06, 4.44}, Oak, .025);
		s.Beam({x, k * 3.0, 3.2}, {x, k * 2.3, 4.42}, {1, 0, 0}, .10, .20, Oak, .015);
		if (!logs) s.Box({.0, k > 0 ? FRONT - .16 : -FRONT, .5}, {.10, k > 0 ? FRONT : -FRONT + .16, TALL}, Oak, .015);
	}
	s.Box({-.2, -2.75, 4.42}, {x + .08, 2.75, 4.80}, Oak, .025);
	if (!logs) s.Box({.0, -FRONT, TALL - .12}, {.13, FRONT, TALL + .12}, Oak, .015);
	/* Window of the loft, with a cross. */
	s.Box({-.02, -.62, TALL + .42}, {x + .03, .62, TALL + 1.36}, Trim, .02);
	for (double k : {-1.0, 1.0}) for (int i = 0; i < 2; i++) s.Box({x, k > 0 ? .03 : -.52, TALL + .52 + i * .39}, {x + .04, k > 0 ? .52 : -.03, TALL + .85 + i * .39}, Glass, .004);
	/* Boards along the roof, cut in waves. */
	for (double k : {-1.0, 1.0}) {
		const V3 a{.26, k * (FRONT + .02), TALL + .06}, b{.26, 0, TALL + 2.46};
		s.Beam(a, b, {1, 0, 0}, .07, .30, Trim, .012);
		for (int i = 0; i < 9; i++) { const V3 at = Mix(a, b, (i + .5) / 9); s.Bar({.235, at.y, at.z - .20}, {.285, at.y, at.z - .20}, .13, .13, 12, Trim); }
		s.Beam({.0, k * 2.4, TALL + .62}, {.24, k * 2.4, TALL + .62}, {0, 1, 0}, .10, .14, Oak, .01);
	}
	s.Bar({.26, 0, TALL + 2.2}, {.26, 0, TALL + 3.05}, .05, .025, 10, Trim);
	s.Lathe({.26, 0, TALL + 2.95}, {{.0, 0}, {.08, .06}, {.08, .14}, {0, .2}}, 12, Trim);
}

/** Plastered clay with a round gable and a band of tiles around the door. */
void DepotClay(Shape &s)
{
	Random r(7132);
	const Bow bow{0, 2.05, 0, 4.35, .72};
	const Paint mud = Made(Surface::Plaster, 0xFFFFFF, .95, true);
	auto top = [&](double y) { const double u = std::abs(y); return u > 2.75 ? TALL + .95 : TALL + .75 + .95 * std::pow(std::cos(std::min(1.0, u / 2.75) * Pi / 2), .7); };
	FrontSkin(s, bow, top, mud, mud.Times(.92), .45);
	const double q = bow.Radius(), end = std::asin(bow.w / q);
	const uint32_t tiles[] = {0x2F7F92, 0xF1E3C2, 0x3FA08C, 0xD98A3D};
	for (int i = 0; i < 21; i++) { const double t = -end + 2 * end * (i + .5) / 21; const Placed p(s, s.at.Moved({0, q * std::sin(t), bow.spring + bow.rise - q + q * std::cos(t)}).Rolled(-t)); s.Box({-.02, -.098, .02}, {.05, .098, .32}, Vary(Made(Surface::Tile, tiles[i % 4], .4), r, .08), .01); }
	for (double k : {-1.0, 1.0}) {
		for (int i = 0; i < 16; i++) s.Box({-.02, k > 0 ? 2.08 : -2.38, .62 + i * .235}, {.045, k > 0 ? 2.38 : -2.08, .845 + i * .235}, Vary(Made(Surface::Tile, tiles[(i + 1) % 4], .4), r, .08), .008);
		s.Box({-.05, k > 0 ? 2.05 : -FRONT, 0}, {.12, k > 0 ? FRONT : -2.05, .58}, mud.Times(.82), .05);
		s.Lathe({-.22, k * (FRONT - .24), TALL + .92}, {{.24, 0}, {.24, .08}, {.13, .16}, {.20, .36}, {.10, .56}, {0, .62}}, 16, mud.Times(1.04));
	}
	for (int i = 0; i < 9; i++) { const double y = -2.8 + i * .7; s.Bar({-.1, y, TALL - .12}, {.34 + r.Around(.05), y, TALL - .12}, .075, .065, 10, Vary(Oak, r, .1)); }
	/* A round opening with a star. */
	s.Bar({-.02, 0, TALL + .92}, {.05, 0, TALL + .92}, .46, .46, 28, Made(Surface::Tile, 0x2F7F92, .4)); s.Bar({.04, 0, TALL + .92}, {.07, 0, TALL + .92}, .35, .35, 24, Glass);
	for (int i = 0; i < 4; i++) { const double t = i * Pi / 4; s.Beam({.075, -.36 * std::cos(t), TALL + .92 - .36 * std::sin(t)}, {.075, .36 * std::cos(t), TALL + .92 + .36 * std::sin(t)}, {1, 0, 0}, .03, .04, Trim, .004); }
	Bow light = bow; light.z0 = 4.33; light.spring = 4.35;
	Panes(s, light, 8, .5, r);
	s.Box({-.25, -bow.w, 4.22}, {-.02, bow.w, 4.36}, Made(Surface::Wood, 0x3E8FA6, .65), .015);
}

/** Steel sheets, a low gable and a band of glass. */
void DepotSteel(Shape &s)
{
	const Bow bow{0, 2.05, 0, 4.42, .001};
	auto top = [&](double y) { return TALL + (1 - std::abs(y) / FRONT) * SHED_RISE; };
	FrontSkin(s, bow, top, Sheet.Times(.85), Sheet.Times(.7));
	for (double k : {-1.0, 1.0}) {
		Ribs(s, k > 0 ? 2.3 : -FRONT, k > 0 ? FRONT : -2.3, .6, [](double) { return 4.42; }, Sheet);
		s.Box({-.05, k > 0 ? 2.05 : -FRONT, 0}, {.09, k > 0 ? FRONT : -2.05, .62}, Concrete, .02);
		s.Box({-.31, k > 0 ? 2.05 : -2.32, .02}, {.10, k > 0 ? 2.32 : -2.05, 4.44}, Pale, .012);
		for (int i = 0; i < 6; i++) s.Box({.09, k > 0 ? 2.07 : -2.30, .15 + i * .24}, {.112, k > 0 ? 2.30 : -2.07, .27 + i * .24}, i % 2 ? Made(Surface::Plain, 0x2B2C31, .6) : Made(Surface::Plain, 0xF2B92E, .6), .004);
		s.Beam({.03, k * (FRONT + .02), TALL + .08}, {.03, 0, TALL + SHED_RISE + .10}, {1, 0, 0}, .20, .24, Pale, .012);
	}
	Ribs(s, -FRONT, FRONT, 4.42, [&](double y) { return top(y); }, Sheet);
	s.Box({-.31, -2.32, 4.42}, {.11, 2.32, 4.70}, Pale, .012);
	/* Glass under the roof. */
	for (int i = 0; i < 6; i++) { const double a = -1.95 + i * .65; s.Box({.0, a + .02, 6.28}, {.085, a + .63, 6.96 - std::max(0.0, std::abs(a + .325) - 1.0) * .30}, Glass, .006); }
	s.Box({.0, -2.0, 6.18}, {.11, 2.0, 6.28}, Pale, .01);
	/* The rail and motor of the doors, and a lamp that turns. */
	s.Box({.10, -.35, 4.72}, {.32, .35, 4.98}, Iron, .02);
	s.Lathe({.22, 0, 4.98}, {{.10, 0}, {.10, .05}, {.075, .06}, {.075, .18}, {.04, .23}, {0, .24}}, 14, Made(Surface::Lamp, 0xFFB03A, .4));
}

/** Like a box of blocks: stripes around a round door, dots, and balls on top. */
void DepotToy(Shape &s)
{
	Random r(7134);
	const Bow bow{0, 2.05, 0, 4.35, .72};
	auto top = [&](double y) { return TALL + (1 - std::abs(y) / FRONT) * 2.35; };
	FrontSkin(s, bow, top, Board, Board.Times(.8));
	const uint32_t bright[] = {0xF25C54, 0xFFD166, 0x4CC9C0, 0xF7F3E8, 0x8E7CC3};
	/* Large blocks. */
	for (int row = 0; row < 8; row++) for (int i = 0; i < 6; i++) {
		const double z = row * .8, w = 2 * FRONT / 6, a = -FRONT + i * w;
		if (a < 2.40 && a + w > -2.40 && z < 5.4) continue;
		s.Box({-.02, a + .01, z + .01}, {.07, a + w - .01, z + .79}, Vary(Board.Times((row + i) % 2 ? 1.0 : .86), r, .04), .03);
	}
	const double q = bow.Radius(), end = std::asin(bow.w / q);
	for (int i = 0; i < 9; i++) { const double t = -end + 2 * end * (i + .5) / 9; const Placed p(s, s.at.Moved({0, q * std::sin(t), bow.spring + bow.rise - q + q * std::cos(t)}).Rolled(-t)); s.Box({-.02, -.24, .0}, {.13, .24, .42}, Made(Surface::Plain, i % 2 ? 0xF7F3E8 : 0xF25C54, .4), .03); }
	for (double k : {-1.0, 1.0}) {
		for (int i = 0; i < 9; i++) s.Box({-.02, k > 0 ? 2.06 : -2.42, i * .484 + .01}, {.13, k > 0 ? 2.42 : -2.06, i * .484 + .476}, Made(Surface::Plain, i % 2 ? 0xF25C54 : 0xF7F3E8, .4), .03);
		s.Beam({-.05, k * (FRONT + .04), TALL + .12}, {-.05, 0, TALL + 2.52}, {1, 0, 0}, .46, .26, Made(Surface::Plain, 0xF7F3E8, .4), .05);
		s.Blob({-.05, k * (FRONT - .08), TALL + .42}, {.30, .30, .30}, 18, Made(Surface::Plain, bright[k > 0 ? 1 : 2], .35));
	}
	s.Blob({-.05, 0, TALL + 2.86}, {.42, .42, .42}, 22, Made(Surface::Plain, 0xF25C54, .35));
	for (int i = 0; i < 3; i++) s.Bar({.0, (i - 1) * 1.15, TALL + .62 + (i == 1 ? .42 : 0)}, {.10, (i - 1) * 1.15, TALL + .62 + (i == 1 ? .42 : 0)}, i == 1 ? .46 : .30, i == 1 ? .43 : .27, 24, Made(Surface::Plain, bright[i == 1 ? 1 : 4], .35));
	Bow light = bow; light.z0 = 4.33; light.spring = 4.35;
	Panes(s, light, 6, .5, r);
	s.Box({-.25, -bow.w, 4.22}, {-.02, bow.w, 4.36}, Made(Surface::Plain, 0xFFD166, .4), .02);
}

/** A bay of steel sheets, two floors high, with a band of windows. */
void ShedWall(Shape &s, bool door)
{
	Skin(s, TALL, nullptr, Sheet.Times(.85));
	s.Box({-.05, -HALF, 0}, {.09, HALF, .62}, Concrete, .015);
	Ribs(s, -HALF, HALF, .62, [](double) { return 4.18; }, Sheet); Ribs(s, -HALF, HALF, 5.34, [](double) { return TALL; }, Sheet);
	s.Box({-.02, -HALF, 4.18}, {.10, HALF, 4.27}, Pale, .01); s.Box({-.02, -HALF, 5.26}, {.10, HALF, 5.35}, Pale, .01);
	s.Quad({.03, -HALF, 4.2}, {.03, HALF, 4.2}, {.03, HALF, 5.3}, {.03, -HALF, 5.3}, Glass);
	for (int i = 0; i <= 4; i++) { const double y = -HALF + i; s.Box({.0, std::max(-HALF, y - .035), 4.2}, {.085, std::min(HALF, y + .035), 5.3}, Pale, .008); }
	s.Box({-.05, -HALF, TALL - .14}, {.20, HALF, TALL}, Pale, .02); // Gutter.
	s.Bar({.14, HALF - .3, .1}, {.14, HALF - .3, TALL - .1}, .06, .06, 10, Pale);
	if (!door) return;
	s.Box({-.02, -1.05, .02}, {.12, .05, 2.42}, Pale, .012); s.Box({.05, -.96, .06}, {.14, -.04, 2.32}, Sheet.Times(.55), .012);
	s.Box({.13, -.80, 1.35}, {.146, -.20, 2.12}, Glass, .004); s.Bar({.14, -.16, 1.02}, {.20, -.16, 1.02}, .02, .02, 8, Iron);
	s.Beam({.0, -.5, 2.68}, {.95, -.5, 2.60}, {0, 1, 0}, 1.5, .06, Pale, .01);
	s.Box({-.02, .55, 1.2}, {.24, 1.05, 1.95}, Made(Surface::Metal, 0x8C979F, .5), .02); s.Box({.235, .62, 1.62}, {.25, .82, 1.82}, Made(Surface::Plain, 0xF2B92E, .5), .003); // Switches.
}
void ShedCorner(Shape &s) { s.Box({-.12, -.12, .0}, {.10, .10, .62}, Concrete, .01); s.Box({-.12, -.12, .60}, {.09, .09, TALL}, Pale, .012); }

/** 4 m of a low roof along y over 6.5 m, with a strip that lets light in. z = 0 is the top of the walls. */
void ShedRoof(Shape &s)
{
	constexpr double OVER = .28, W = .25, H = .055;
	const double fall = SHED_RISE / FRONT;
	const Paint clear = Made(Surface::Glass, 0xC9DAD8, .3);
	auto z = [&](double x) { return .10 + SHED_RISE - std::abs(x) * fall; };
	for (double k : {-1.0, 1.0}) {
		const int n = static_cast<int>(std::lround(BAY_WIDE / W));
		for (int i = 0; i < n; i++) {
			const double y = -HALF + i * W;
			const double at[] = {y, y + .13, y + .16, y + .22, y + W}, up[] = {0, 0, H, H, 0};
			for (int q = 0; q < 4; q++) {
				auto part = [&](double x0, double x1, const Paint &p) { const V3 a{k * x1, at[q], z(x1) + up[q]}, b{k * x1, at[q + 1], z(x1) + up[q + 1]}, c{k * x0, at[q + 1], z(x0) + up[q + 1]}, d{k * x0, at[q], z(x0) + up[q]}; if (k > 0) s.Quad(a, b, c, d, p); else s.Quad(b, a, d, c, p); };
				const bool light = i >= 6 && i < 10;
				part(0, .9, Sheet); part(.9, 2.6, light ? clear : Sheet); part(2.6, FRONT + OVER, Sheet);
			}
		}
		const V3 a{k * (FRONT + OVER), 0, z(FRONT + OVER) - .02}, b{0, 0, z(0) - .02}, y{0, HALF, 0};
		if (k > 0) s.Quad(a + y, a - y, b - y, b + y, Pale.Times(.8)); else s.Quad(a - y, a + y, b + y, b - y, Pale.Times(.8));
	}
	s.Beam({0, -HALF, z(0) + .07}, {0, HALF, z(0) + .07}, {1, 0, 0}, .5, .07, Pale, .02);
}
/** The end of it, which looks along x. */
void ShedBack(Shape &s)
{
	const V3 o[] = {{0, -FRONT, 0}, {0, FRONT, 0}, {0, 0, SHED_RISE}};
	s.Plate(o, -.28, 0, Sheet.Times(.85));
	Ribs(s, -FRONT, FRONT, 0, [](double y) { return (1 - std::abs(y) / FRONT) * SHED_RISE; }, Sheet);
	for (double k : {-1.0, 1.0}) s.Beam({.03, k * (FRONT + .02), .08}, {.03, 0, SHED_RISE + .10}, {1, 0, 0}, .20, .24, Pale, .012);
}
/** A leaf of steel, with the size of DepotDoor. */
void ShedLeaf(Shape &s)
{
	constexpr double W = 2.035, H = 4.20;
	s.Box({-.04, .01, .06}, {.04, W, H}, Sheet, .01);
	for (double k : {-1.0, 1.0}) {
		auto box = [&](double a, double b, double y0, double y1, double z0, double z1, const Paint &p) { s.Box({std::min(k * a, k * b), y0, z0}, {std::max(k * a, k * b), y1, z1}, p, .006); };
		for (double z : {.10, .85, 1.6, H - .14}) box(.03, .065, .03, W - .02, z, z + .10, Sheet.Times(.85));
		for (double y : {.05, W - .14}) box(.03, .066, y, y + .10, .08, H - .02, Sheet.Times(.85));
		for (int i = 0; i < 3; i++) box(.03, .058, .24 + i * .55, .70 + i * .55, 2.15, 3.55, Glass);
		for (int i = 0; i < 7; i++) box(.03, .052, .20 + i * .24, .32 + i * .24, .30, .75, i % 2 ? Made(Surface::Plain, 0x2B2C31, .6) : Made(Surface::Plain, 0xF2B92E, .6));
		s.Bar({k * .11, W - .09, 1.0}, {k * .11, W - .09, 1.5}, .02, .02, 8, Pale);
	}
	for (double z : {.24, 2.1, H - .16}) s.Bar({0, 0, z - .13}, {0, 0, z + .13}, .05, .05, 12, Iron);
}

} // namespace

void Ribs(Shape &s, double y0, double y1, double z0, const SafeFunction<double(double)> &top, const Paint &paint)
{
	const int n = std::max(1, static_cast<int>(std::lround((y1 - y0) / .2)));
	const double w = (y1 - y0) / n;
	for (int i = 0; i < n; i++) {
		const double at[] = {0, .35, .5, .85, 1}, out[] = {.015, .015, .055, .055, .015};
		for (int q = 0; q < 4; q++) {
			const double a = y0 + (i + at[q]) * w, b = y0 + (i + at[q + 1]) * w, za = top(a), zb = top(b);
			if (std::max(za, zb) <= z0) continue;
			s.Quad({out[q], a, z0}, {out[q + 1], b, z0}, {out[q + 1], b, std::max(z0, zb)}, {out[q], a, std::max(z0, za)}, paint);
		}
	}
}

void MakeWorksWall(Shape &s, int i)
{
	switch (i) {
		case piece::BRICK_BLANK: case piece::BRICK_WINDOW: case piece::BRICK_DOOR: case piece::BRICK_TALL: case piece::BRICK_GATE: BrickBay(s, i); break;
		case piece::DEPOT_FRONT: DepotFront(s); break;
		case piece::DEPOT_DOOR: DepotDoor(s); break;
		case piece::DEPOT_WOOD: DepotTimber(s, false); break;
		case piece::DEPOT_LOG: DepotTimber(s, true); break;
		case piece::DEPOT_CLAY: DepotClay(s); break;
		case piece::DEPOT_STEEL: DepotSteel(s); break;
		case piece::DEPOT_TOY: DepotToy(s); break;
		case piece::SHED_WALL: ShedWall(s, false); break;
		case piece::SHED_DOOR: ShedWall(s, true); break;
		case piece::SHED_CORNER: ShedCorner(s); break;
		case piece::SHED_ROOF: ShedRoof(s); break;
		case piece::SHED_BACK: ShedBack(s); break;
		case piece::SHED_LEAF: ShedLeaf(s); break;
		case piece::BRICK_CORNER: BrickCorner(s); break;
		case piece::BRICK_GABLE_SMALL: Gable(s, SPAN_SMALL, true); break;
		case piece::BRICK_GABLE_LARGE: Gable(s, SPAN_LARGE, true); break;
		case piece::WOOD_BLANK: case piece::WOOD_WINDOW: case piece::WOOD_DOOR: case piece::WOOD_GATE: WoodBay(s, i); break;
		case piece::WOOD_CORNER: WoodCorner(s); break;
		case piece::WOOD_GABLE_SMALL: Gable(s, SPAN_SMALL, false); break;
		case piece::WOOD_GABLE_LARGE: Gable(s, SPAN_LARGE, false); break;
		case piece::WORKS_ROOF: case piece::WORKS_ROOF + 1: Roof(s, SPAN_SMALL, static_cast<Cover>(i - piece::WORKS_ROOF)); break;
		case piece::WORKS_ROOF + 2: case piece::WORKS_ROOF + 3: Roof(s, SPAN_LARGE, static_cast<Cover>(i - piece::WORKS_ROOF - 2)); break;
		case piece::LOG_BLANK: case piece::LOG_WINDOW: case piece::LOG_DOOR: case piece::LOG_GATE: WoodBay(s, i - piece::LOG_BLANK + piece::WOOD_BLANK, true); break;
		case piece::LOG_CORNER: WoodCorner(s, true); break;
		case piece::LOG_GABLE_SMALL: Gable(s, SPAN_SMALL, false, true); break;
		case piece::LOG_GABLE_LARGE: Gable(s, SPAN_LARGE, false, true); break;
		case piece::SHINGLE_SMALL: case piece::SHINGLE_LARGE: Roof(s, i == piece::SHINGLE_SMALL ? SPAN_SMALL : SPAN_LARGE, Cover::Pantile, Skins::Shingles); break;
		case piece::THATCH_SMALL: case piece::THATCH_LARGE: Roof(s, i == piece::THATCH_SMALL ? SPAN_SMALL : SPAN_LARGE, Cover::Pantile, Skins::Thatch); break;
		case piece::CORNICE: Cornice(s); break;
		case piece::MONITOR: Monitor(s, false); break;
		case piece::MONITOR_END: Monitor(s, true); break;
		default: Foot(s); break;
	}
}

} // namespace rv::art
