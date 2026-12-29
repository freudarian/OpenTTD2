// Riverfold: walls and roofs of houses in the north and in the toy world.
#include "side.h"

namespace rv::art {

namespace {

constexpr uint32_t CANDY[] = {0xF28FB0, 0x7FCBE0, 0xF6D35A, 0x9ADB8C, 0xF5A562, 0xB79BE0};
Paint Candy(int i, double rough = .45) { return Made(Surface::Plain, CANDY[i % 6], rough); }

/** Planks around each opening, with a small roof or bow above it. */
void Casings(Shape &s, const Side &w, const Paint &paint, double out, double wide, bool pointed)
{
	for (const Hole &h : w.holes) {
		const bool door = h.z0 < .5;
		for (double k : {-1.0, 1.0}) {
			const double edge = k > 0 ? h.s1 : h.s0;
			s.Box({-.05, std::min(edge, edge + k * wide), h.z0 - (door ? 0 : .06)}, {out, std::max(edge, edge + k * wide), h.z1}, paint, .015);
		}
		if (!door) s.Box({-.05, h.s0 - wide - .05, h.z0 - .16}, {out + .06, h.s1 + wide + .05, h.z0 - .05}, paint, .015);
		s.Box({-.05, h.s0 - wide - .04, h.z1}, {out + .03, h.s1 + wide + .04, h.z1 + wide}, paint, .015);
		if (!pointed) continue;
		const double m = (h.s0 + h.s1) / 2, half = (h.s1 - h.s0) / 2 + wide + .04, z = h.z1 + wide;
		if (z + half * .38 > w.TopAt(m) - .1) continue;
		const V3 head[] = {{0, m - half, z}, {0, m + half, z}, {0, m, z + half * .38}};
		s.Plate(head, -.02, out + .01, paint);
		s.Bar({out, m, z + half * .13}, {out + .02, m, z + half * .13}, .05, .05, 10, paint.Times(.72));
	}
}

} // namespace

void LogWall(Shape &s, const Side &w, Random &r)
{
	const Placed placed(s, w.frame);
	constexpr double THICK_LOG = .25;
	const Paint wood = Made(Surface::Wood, 0xFFFFFF, .8, true);
	/* The logs of the other two sides lie half a log higher, and all of them cross at the corners. */
	const double shift = w.side % 2 == 0 ? 0 : THICK_LOG / 2, first = w.v.z0 < 1 ? .46 : w.v.z0;
	for (double z = first + shift - THICK_LOG / 2; z < w.Top() - .1; z += THICK_LOG) {
		const double middle = z + THICK_LOG / 2;
		if (middle < first) continue;
		for (const Span &span : w.Free(z + .02, z + THICK_LOG - .02)) {
			double a = span.from, b = span.to;
			if (b - a < .12) continue;
			const bool below = z + THICK_LOG < w.v.z1 + .02;
			const Paint p = Vary(wood, r, .10);
			const double ra = .128 + r.Around(.006), rb = .128 + r.Around(.006);
			if (below && a <= -w.half + 1e-6) a -= .24 + r.Around(.03);
			if (below && b >= w.half - 1e-6) b += .24 + r.Around(.03);
			s.Bar({-.015, a, middle}, {-.015, b, middle}, ra, rb, 10, p, false);
			/* Sawn ends are light, with a ring. */
			for (double k : {-1.0, 1.0}) {
				const V3 at{-.015, k < 0 ? a : b, middle};
				s.Bar(at, at + V3{0, k * .012, 0}, k < 0 ? ra : rb, (k < 0 ? ra : rb) * .9, 10, wood.Times(1.22));
				s.Bar(at + V3{0, k * .011, 0}, at + V3{0, k * .017, 0}, .05, .045, 8, wood.Times(.8));
			}
		}
	}
	Casings(s, w, Made(Surface::Plain, 0xF6F1E4, .6), .15, .13, true);
}

void BlockWall(Shape &s, const Side &w, Random &r)
{
	const Placed placed(s, w.frame);
	constexpr double TALL = .44, LONG = .92;
	int row = static_cast<int>(std::ceil((w.v.z0 < 1 ? .46 : w.v.z0) / TALL));
	int last = -1;
	for (double low = w.v.z0 < 1 ? .46 : w.v.z0; low < w.Top() - .12; row++) {
		const double high = std::min({(row + 1) * TALL, w.Top() - .02, low < w.v.z1 - .1 ? w.v.z1 : 1e9});
		if (high - low > .08) for (const Span &span : w.Free(low, high)) {
			double at = span.from;
			bool half = row % 2 != 0;
			while (at < span.to - .02) {
				double end = at + (half ? LONG / 2 : LONG);
				half = false;
				if (span.to - end < .25) end = span.to;
				int c = r.Below(6);
				if (c == last) c = (c + 1) % 6;
				last = c;
				s.Box({-.06, at + .006, low + .006}, {.07, end - .006, high - .006}, Vary(Candy(c), r, .05), .035);
				at = end;
			}
		}
		low = high;
	}
	Casings(s, w, Made(Surface::Plain, 0xFFFBF0, .45), .13, .12, false);
}

void CakeWall(Shape &s, const Side &w, Random &r)
{
	const Placed placed(s, w.frame);
	const Paint icing = Made(Surface::Plaster, 0xFFF8EE, .4);
	const double foot = w.v.z0 < 1 ? .5 : w.v.z0 + .05;
	/* Icing hangs down from the roof in drops, on a level edge and along a gable. */
	auto drops = [&](V3 a, V3 b) {
		const V3 d = b - a;
		const int n = std::max(3, static_cast<int>(Len({0, d.y, d.z}) / .34));
		for (int i = 0; i < n; i++) {
			const V3 p = a + d * ((i + .5) / n);
			const double drop = r.In(.10, .42), wide = Len(d) / n * .56;
			bool blocked = false;
			for (const Hole &h : w.holes) blocked = blocked || (p.y + wide > h.s0 - .14 && p.y - wide < h.s1 + .14 && p.z - drop - wide < h.z1 + .14 && p.z > h.z0);
			s.Box({-.03, p.y - wide, p.z - (blocked ? .04 : .12)}, {.06, p.y + wide, p.z + .12}, icing, .04);
			if (blocked) continue;
			s.Bar({.015, p.y, p.z}, {.015, p.y, p.z - drop}, wide * .74, wide * .62, 10, icing);
			s.Blob({.015, p.y, p.z - drop}, {wide * .62, wide * .62, wide * .72}, 10, icing);
		}
	};
	if (w.pitch > 0) for (double k : {-1.0, 1.0}) drops({0, k * (w.half - .1), w.v.z1 + .02}, {0, k * .12, w.Top() - .22});
	else drops({0, -w.half + .05, w.v.z1 - .16}, {0, w.half - .05, w.v.z1 - .16});
	/* Sweets in a row above the ground, and around the openings. */
	int colour = r.Below(6);
	auto sweet = [&](double y, double z, double size) { s.Blob({.02, y, z}, {.06, size, size}, 12, Candy(colour++, .25)); };
	for (const Span &q : w.Free(foot + .06, foot + .36)) for (double y = q.from + .3; y < q.to - .2; y += .46) sweet(y, foot + .2, .095);
	for (const Hole &h : w.holes) {
		const double top = h.z1 + .28, m = (h.s0 + h.s1) / 2;
		if (top + .1 > w.TopAt(m) - .5) continue;
		const int n = std::max(3, static_cast<int>((h.s1 - h.s0) / .24) + 1);
		for (int i = 0; i < n; i++) { const double t = (i + .5) / n * 2 - 1; sweet(m + t * ((h.s1 - h.s0) / 2 + .1), top + .13 * (1 - t * t), .075); }
	}
	Casings(s, w, icing, .10, .11, false);
	/* A striped stick at the corners. Only two sides have them, so that they are not made twice. */
	if (w.side % 2 == 0) for (double k : {-1.0, 1.0}) {
		constexpr double PART = .2;
		int i = 0;
		for (double z = foot; z < w.v.z1 - .1; z += PART, i++) s.Bar({-.01, k * (w.half - .01), z}, {-.01, k * (w.half - .01), std::min(z + PART, w.v.z1)}, .115, .115, 12, i % 2 == 0 ? Made(Surface::Plain, 0xE0475A, .3) : icing, false);
	}
}

void ClimePlane(Shape &s, V3 a, V3 b, V3 c, V3 d, bool toy, Cover cover, Random &r)
{
	Frame f;
	f.o = a;
	f.y = Norm(b - a);
	f.z = Norm((d - a) - f.y * Dot(d - a, f.y));
	f.x = Cross(f.y, f.z);
	const double width = Len(b - a), high = Dot(d - a, f.z), left = Dot(d - a, f.y), right = Dot(c - a, f.y);
	const Placed placed(s, Frame{s.at.At(f.o), s.at.Way(f.x), s.at.Way(f.y), s.at.Way(f.z)});
	auto from = [&](double z) { return left * std::clamp(z / high, 0.0, 1.0); };
	auto to = [&](double z) { return width + (right - width) * std::clamp(z / high, 0.0, 1.0); };
	const bool turf = !toy && cover == Cover::Pantile, icing = toy && cover == Cover::Slate;
	const Paint board = toy ? Made(Surface::Plain, 0xFFF8EE, .5) : colour::Pine, body = icing ? Made(Surface::Tile, 0xFFFFFF, .35, true) : board;
	const double thick = turf ? .20 : icing ? .17 : .10;
	/* In parts, so that they can sag with the ridge. */
	constexpr int PARTS = 8;
	for (int i = 0; i < PARTS; i++) {
		const double t = static_cast<double>(i) / PARTS, u = static_cast<double>(i + 1) / PARTS;
		const V3 l0{0, width * t, 0}, l1{0, width * u, 0}, h0{0, left + (right - left) * t, high}, h1{0, left + (right - left) * u, high}, up{thick, 0, 0};
		s.Quad(l0 + up, l1 + up, h1 + up, h0 + up, turf ? Made(Surface::Leaf, 0x74903F, .95) : body);
		s.Quad(h0, h1, l1, l0, board);
		s.Quad(l0, l1, l1 + up, l0 + up, body);
		if (i == 0) s.Quad(l0, l0 + up, h0 + up, h0, body);
		if (i == PARTS - 1) s.Quad(l1 + up, l1, h1, h1 + up, body);
	}
	if (turf) {
		/* A log keeps the turf in its place. */
		s.Bar({.17, -.02, -.02}, {.17, width + .02, -.02}, .11, .10, 10, Vary(colour::Oak, r, .1));
		const int count = static_cast<int>(high * width * 26);
		for (int i = 0; i < count; i++) {
			const double z = r.In(.06, high), y = r.In(from(z) + .04, to(z) - .04), a0 = r.In(0, 2 * Pi), tall = r.In(.09, .24);
			const Paint p = Vary(Made(Surface::Leaf, r.Chance(.35) ? 0xB3AE5C : r.Chance(.5) ? 0x8A9E48 : 0x68883C, .85), r, .15);
			Leaf(s, {thick - .01, y, z}, Norm(V3{1, .5 * std::cos(a0), .5 * std::sin(a0) - .35}), {0, std::sin(a0), std::cos(a0)}, tall, .05, p);
			if (r.Chance(.03)) Bloom(s, {thick + tall * .8, y, z}, {1, 0, 0}, .07, Made(Surface::Leaf, r.Chance(.5) ? 0xFFF6E0 : r.Chance(.5) ? 0xF3C843 : 0xC98BD0, .7));
		}
		return;
	}
	if (icing) {
		/* Its lower edge hangs down in drops, and sweets lie on it. */
		const Paint p = body;
		for (double y = .12; y < width - .1;) {
			const double wide = std::min(r.In(.10, .18), (width - y) / 2), drop = r.In(.08, .34);
			s.Bar({thick * .55, y + wide, .06}, {thick * .55, y + wide, -drop}, wide, wide * .8, 10, p);
			s.Blob({thick * .55, y + wide, -drop}, {wide * .8, wide * .8, wide * .9}, 10, p);
			y += wide * 2 + .02;
		}
		int k = r.Below(6);
		for (double z = .55; z < high - .3; z += .72) for (double y = from(z) + .45 + r.Below(2) * .3; y < to(z) - .35; y += .85) {
			s.Blob({thick + .01, y + r.Around(.08), z + r.Around(.08)}, {.085, .125, .125}, 12, Candy(k++, .22));
		}
		return;
	}
	/* Shingles or round scales, in rows. */
	const double wide = toy ? .46 : .20, step = toy ? .34 : .30;
	const int rows = std::max(1, static_cast<int>(std::ceil(high / step)));
	for (int row = 0; row < rows; row++) {
		const double z0 = high * row / rows - (row == 0 ? .06 : 0), z1 = std::min(high + .02, high * (row + 1) / rows + .1), t = std::clamp((z0 + step / 2) / high, 0.0, 1.0), y0 = left * t, y1 = width + (right - width) * t;
		if (toy) {
			const int count = std::max(1, static_cast<int>(std::lround((y1 - y0) / wide)));
			const double w = (y1 - y0) / count;
			for (int i = row % 2 != 0 ? -1 : 0; i < count; i++) {
				const double a0 = std::max(y0, y0 + w * i + (row % 2 != 0 ? w / 2 : 0)), a1 = std::min(y1, y0 + w * (i + 1) + (row % 2 != 0 ? w / 2 : 0)), m = (a0 + a1) / 2, half = (a1 - a0) / 2 - .008;
				if (half < .04) continue;
				const Paint p = Vary(Made(Surface::Tile, row % 3 == 0 ? 0xFFF4F0 : 0xFFFFFF, .4, true), r, .07).Times(row % 3 == 0 ? 1 : .86);
				constexpr int ARC = 6;
				V3 low[ARC + 1];
				for (int k = 0; k <= ARC; k++) { const double q = Pi * k / ARC; low[k] = {.17, m - half * std::cos(q), z0 + half * .75 * (1 - std::sin(q))}; }
				const V3 top{.10, m, z1}, ta{.10, m - half, z1}, tb{.10, m + half, z1};
				for (int k = 0; k < ARC; k++) {
					s.Tri(low[k], low[k + 1], top, p);
					s.Quad(low[k] + V3{-.05, 0, 0}, low[k + 1] + V3{-.05, 0, 0}, low[k + 1], low[k], p.Times(.8));
				}
				s.Tri(ta, low[0], top, p); s.Tri(low[ARC], tb, top, p);
			}
			continue;
		}
		for (double y = y0; y < y1 - .02;) {
			double end = y + wide * r.In(.6, 1.4);
			if (y1 - end < .08) end = y1;
			const double lift = .135 + r.Around(.012), slip = r.Around(.03);
			const Paint p = r.Chance(.04) ? Vary(Made(Surface::Tile, 0x74785A, .95, true), r, .1) : Vary(Made(Surface::Tile, r.Chance(.3) ? 0x7D6654 : 0x61493A, .85, true), r, .14);
			const V3 l0{lift, y + .006, z0 + slip}, l1{lift, end - .006, z0 + slip}, h0{.10, y + .006, z1}, h1{.10, end - .006, z1}, down{-.032, 0, 0};
			s.Quad(l0, l1, h1, h0, p);
			s.Quad(l0 + down, l1 + down, l1, l0, p.Times(.75));
			s.Tri(h0, l0 + down, l0, p.Times(.8)); s.Tri(h1, l1, l1 + down, p.Times(.8));
			y = end;
		}
	}
}

void ClimeRidge(Shape &s, V3 a, V3 b, bool toy, Cover cover, Random &r)
{
	const V3 d = b - a;
	const double length = Len(d);
	if (!toy) { // Two planks for shingles, or a round log over the turf.
		if (cover == Cover::Slate) { const V3 side = Norm(Cross(d, {0, 0, 1})); s.Beam(a + V3{0, 0, .05}, b + V3{0, 0, .05}, side, .30, .07, Vary(colour::Oak, r, .1), .02); }
		else s.Bar(a + V3{0, 0, .14}, b + V3{0, 0, .14}, .14, .13, 10, Made(Surface::Leaf, 0x74903F, .95));
		return;
	}
	const int n = std::max(1, static_cast<int>(length / .36));
	for (int i = 0; i < n; i++) s.Blob(a + d * (static_cast<double>(i) / n) + V3{0, 0, .10}, {.17, .17, .16}, 12, i % 2 == 0 ? Made(Surface::Plain, 0xFFFBF0, .35) : Made(Surface::Plain, 0xE0475A, .3));
}

} // namespace rv::art
