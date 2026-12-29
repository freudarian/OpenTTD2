// Riverfold: walls, roofs and feet of houses. Bricks, beams, stones and tiles are all there as shapes.
#include "kit.h"

namespace rv::art {

namespace {

constexpr double THICK = .3; ///< Of walls. Thinner ones would let light through.

struct Hole { double s0, s1, z0, z1; };
struct Span { double from, to; };

/** One side of a volume, seen from outside. s runs from left to right and z up, from the ground floor. */
class Side {
public:
	Side(const Plan &plan, int volume, int side) : v(plan.volumes[volume]), side(side)
	{
		const V3 mid{(v.x0 + v.x1) / 2, (v.y0 + v.y1) / 2, 0};
		const V3 at[] = {{v.x1, mid.y, 0}, {mid.x, v.y1, 0}, {v.x0, mid.y, 0}, {mid.x, v.y0, 0}};
		this->frame.o = at[side];
		this->frame = this->frame.Turned(side * Pi / 2);
		this->half = (side % 2 == 0 ? v.y1 - v.y0 : v.x1 - v.x0) / 2;
		const bool gable = (side % 2 == 0 && v.roof == Volume::Roof::AlongX) || (side % 2 == 1 && v.roof == Volume::Roof::AlongY);
		this->pitch = gable ? v.pitch : 0;
		for (const Slot &slot : plan.slots) {
			const V3 size = OpeningSize(slot.kind);
			/* A passage for coaches also goes through the walls behind it. */
			if ((slot.volume != volume && slot.kind != Slot::Kind::CoachGate) || slot.side != side || size.z == 0) continue;
			const double s = Dot(slot.at - this->frame.o, this->frame.y);
			this->holes.push_back({s - size.y / 2, s + size.y / 2, slot.at.z, slot.at.z + size.z});
		}
		std::sort(this->holes.begin(), this->holes.end(), [](const Hole &a, const Hole &b) { return a.s0 < b.s0; });
	}

	const Volume &v;
	const int side;
	Frame frame;
	double half, pitch;
	std::vector<Hole> holes;

	double Top() const { return this->v.z1 + this->half * this->pitch; }
	double TopAt(double s) const { return this->v.z1 + std::max(0.0, this->half - std::abs(s)) * this->pitch; }

	/** Parts of the wall without openings, everywhere between two heights. */
	std::vector<Span> Free(double z0, double z1, double margin = 0) const
	{
		const double reach = this->pitch > 0 && z1 > this->v.z1 ? this->half - (z1 - this->v.z1) / this->pitch : z1 > this->v.z1 + 1e-6 ? -1 : this->half;
		std::vector<Span> out;
		double from = -reach;
		for (const Hole &h : this->holes) {
			if (h.z1 + margin <= z0 || h.z0 - margin >= z1) continue;
			if (h.s0 - margin > from) out.push_back({from, std::min(reach, h.s0 - margin)});
			from = std::max(from, h.s1 + margin);
		}
		if (reach > from) out.push_back({from, reach});
		return out;
	}
};

/** The wall itself: flat, closed on both sides, with holes. */
void Skin(Shape &s, const Side &w, const Paint &paint, const Paint &inside)
{
	const Placed placed(s, w.frame);
	std::vector<double> cuts{-w.half, 0, w.half};
	for (const Hole &h : w.holes) cuts.insert(cuts.end(), {h.s0, h.s1});
	std::sort(cuts.begin(), cuts.end());
	for (size_t i = 0; i + 1 < cuts.size(); i++) {
		const double a = cuts[i], b = cuts[i + 1], m = (a + b) / 2;
		if (b - a < 1e-6) continue;
		std::vector<Hole> above;
		for (const Hole &h : w.holes) if (h.s0 < m && h.s1 > m) above.push_back(h);
		std::sort(above.begin(), above.end(), [](const Hole &p, const Hole &q) { return p.z0 < q.z0; });
		double from = w.v.z0;
		for (size_t k = 0; k <= above.size(); k++) {
			const double top0 = k < above.size() ? above[k].z0 : w.TopAt(a), top1 = k < above.size() ? above[k].z0 : w.TopAt(b);
			s.Quad({0, a, from}, {0, b, from}, {0, b, top1}, {0, a, top0}, paint);
			s.Quad({-THICK, b, from}, {-THICK, a, from}, {-THICK, a, top0}, {-THICK, b, top1}, inside);
			if (k < above.size()) from = above[k].z1;
		}
	}
	for (const Hole &h : w.holes) {
		s.Quad({-THICK, h.s0, h.z0}, {-THICK, h.s0, h.z1}, {0, h.s0, h.z1}, {0, h.s0, h.z0}, paint);
		s.Quad({0, h.s1, h.z0}, {0, h.s1, h.z1}, {-THICK, h.s1, h.z1}, {-THICK, h.s1, h.z0}, paint);
		s.Quad({-THICK, h.s0, h.z1}, {-THICK, h.s1, h.z1}, {0, h.s1, h.z1}, {0, h.s0, h.z1}, paint);
		s.Quad({0, h.s0, h.z0}, {0, h.s1, h.z0}, {-THICK, h.s1, h.z0}, {-THICK, h.s0, h.z0}, paint);
	}
}

void Bricks(Shape &s, const Side &w, double low, double high, const Paint &paint, Random &r)
{
	const Placed placed(s, w.frame);
	constexpr double LONG = .34, TALL = .115, GAP = .014;
	const double top = std::min(high, w.Top());
	const int first = static_cast<int>(std::ceil(low / (TALL + GAP) - 1e-6));
	for (int row = first; row * (TALL + GAP) + TALL < top; row++) {
		const double z = row * (TALL + GAP);
		for (const Span &span : w.Free(z, z + TALL)) {
			double at = span.from - (row % 2 != 0 ? (LONG + GAP) / 2 : 0);
			for (; at < span.to; at += LONG + GAP) {
				const double a = std::max(at, span.from), b = std::min(at + LONG, span.to);
				if (b - a < .05) continue;
				const double out = .022 + r.Around(.005);
				const Paint p = Vary(r.Chance(.08) ? paint.Times(.72) : paint, r, .13);
				/* The back of a brick is never seen. */
				const double e = .012;
				const V3 q[] = {{out, a + e, z + e}, {out, b - e, z + e}, {out, b - e, z + TALL - e}, {out, a + e, z + TALL - e}}, f[] = {{0, a, z}, {0, b, z}, {0, b, z + TALL}, {0, a, z + TALL}}, n[] = {{1, 0, 0}, {.6, 0, -.8}, {.6, .8, 0}, {.6, 0, .8}, {.6, -.8, 0}};
				s.Quad({q[0], q[1], q[2], q[3]}, {n[0], n[0], n[0], n[0]}, p);
				for (int k = 0; k < 4; k++) s.Quad({f[k], f[(k + 1) % 4], q[(k + 1) % 4], q[k]}, {n[k + 1], n[k + 1], n[0], n[0]}, p);
			}
		}
	}
}

/** Rows of stones from the field, in many sizes and shades. */
void Stones(Shape &s, const Side &w, double low, double high, Random &r)
{
	const Placed placed(s, w.frame);
	const double top = std::min(high, w.Top());
	for (double z = low; z + .1 < top;) {
		const double tall = std::min(r.In(.20, .36), top - z);
		for (const Span &span : w.Free(z, z + tall)) {
			for (double at = span.from; at < span.to - .01;) {
				double end = at + r.In(.28, .72);
				if (span.to - end < .2) end = span.to;
				const double out = r.In(.018, .05), e = .022, g = .008;
				const Paint p = Vary(r.Chance(.15) ? colour::Limestone.Times(.92) : r.Chance(.12) ? colour::Rubble.Times(.75) : colour::Rubble.Times(1.12), r, .13);
				if (end - at > .1) {
					const double a = at + g, b = end - g, c = z + g, d = z + tall - g;
					const V3 q[] = {{out, a + e, c + e}, {out, b - e, c + e}, {out, b - e, d - e}, {out, a + e, d - e}}, f[] = {{0, a, c}, {0, b, c}, {0, b, d}, {0, a, d}}, n[] = {{1, 0, 0}, {.6, 0, -.8}, {.6, .8, 0}, {.6, 0, .8}, {.6, -.8, 0}};
					s.Quad({q[0], q[1], q[2], q[3]}, {n[0], n[0], n[0], n[0]}, p);
					for (int k = 0; k < 4; k++) s.Quad({f[k], f[(k + 1) % 4], q[(k + 1) % 4], q[k]}, {n[k + 1], n[k + 1], n[0], n[0]}, p);
				}
				at = end;
			}
		}
		z += tall;
	}
}

/** A gable that rises a bit above the roof, with stones on top and a ball. Houses of a row stand with these against each other. */
void Coping(Shape &s, const Side &w, bool row, const Paint &wall, Random &r)
{
	const Placed placed(s, w.frame);
	const double out = row ? 0 : .07;
	const V3 peak{-.17, 0, w.Top()};
	for (double k : {-1.0, 1.0}) {
		const V3 foot{-.17, k * w.half, w.v.z1}, d = Norm(peak - foot), up = Cross({1, 0, 0}, d), rise = up.z > 0 ? up : -up;
		const double length = Len(peak - foot);
		s.Beam(foot - d * .1 + rise * .06, peak + rise * .06, {1, 0, 0}, .338, .62, wall, .01);
		const int count = std::max(2, static_cast<int>(length / .8));
		const V3 shift{(out - .04) / 2 + (row ? .02 : 0), 0, 0};
		for (int i = 0; i < count; i++) s.Beam(foot + rise * .42 + shift + d * (length * (i + .01) / count - .1), foot + rise * .42 + shift + d * (length * (i + .985) / count), {1, 0, 0}, .38 + out, .12, Vary(colour::Limestone, r, .06), .022);
		/* A stone at the foot of the slope. */
		s.Box({-.36, k * w.half - (k > 0 ? .30 : .12), w.v.z1 - .30}, {row ? -.002 : .06, k * w.half + (k > 0 ? .12 : .30), w.v.z1 + .32}, Vary(colour::Limestone, r, .05), .03);
	}
	s.Box({-.38, -.22, peak.z + .20}, {row ? -.001 : .085, .22, peak.z + .78}, colour::Limestone, .03);
	if (row) return;
	s.Lathe({-.16, 0, peak.z + .77}, {{.12, 0}, {.08, .06}, {.15, .19}, {.15, .25}, {.07, .36}, {0, .39}}, 14, colour::Limestone);
}

void Boards(Shape &s, const Side &w, double low, double high, Random &r)
{
	const Placed placed(s, w.frame);
	constexpr double TALL = .19;
	const double top = std::min(high, w.Top());
	for (double z = low; z + .04 < top; z += TALL) {
		const double z1 = std::min(z + TALL + .02, top);
		for (const Span &span : w.Free(z, std::min(z + TALL, top))) {
			double from = span.from;
			while (from < span.to - .01) { // Boards have an end now and then.
				double to = from + r.In(1.6, 3.4);
				if (to > span.to - .5) to = span.to;
				const Paint p = Vary(Made(Surface::Wood, 0xFFFFFF, .7, true), r, .06);
				s.Quad({.045, from + .004, z}, {.045, to - .004, z}, {.012, to - .004, z1}, {.012, from + .004, z1}, p);
				s.Quad({0, from, z}, {0, to, z}, {.045, to - .004, z}, {.045, from + .004, z}, p.Times(.7));
				s.Quad({0, from, z}, {.045, from + .004, z}, {.012, from + .004, z1}, {0, from, z1}, p.Times(.8));
				s.Quad({.045, to - .004, z}, {0, to, z}, {0, to, z1}, {.012, to - .004, z1}, p.Times(.8));
				from = to;
			}
		}
	}
	/* Corner posts cover the ends. */
	const Paint post = Made(Surface::Wood, 0xF6F1E4, .7);
	if (std::min(high, w.v.z1) > low + .1) for (double k : {-1.0, 1.0}) s.Box({-.02, k * w.half - (k > 0 ? .13 : .05), low}, {.07, k * w.half + (k > 0 ? .05 : .13), std::min(high, w.v.z1)}, post);
}

/** Beams with plaster between them. They are a bit crooked, as the carpenter left them. */
void Beams(Shape &s, const Side &w, double low, double high, Random &r)
{
	const Placed placed(s, w.frame);
	const double eaves = std::min(high, w.v.z1);
	auto beam = [&](double s0, double z0, double s1, double z1, double wide) {
		const double lean0 = r.Around(.02), lean1 = r.Around(.02), out = r.In(.045, .065);
		const Paint p = Vary(colour::Oak, r, .16);
		s.Beam({out / 2 - .02, s0 + lean0, z0}, {out / 2 - .02, s1 + lean1, z1}, {1, 0, 0}, out + .04, wide, p, .016);
	};
	auto across = [&](double z, double wide) { for (const Span &q : w.Free(z - wide / 2, z + wide / 2)) if (q.to - q.from > .25) beam(q.from, z, q.to, z, wide); };
	across(low + .10, .22);
	if (w.pitch > 0 || eaves > low + 1) across(eaves - .10, .20);
	/* Posts at the corners, beside each opening, and in wide panels. */
	std::vector<double> posts{-w.half + .10, w.half - .10};
	for (const Hole &h : w.holes) {
		if (h.z0 < low || h.z0 > eaves) continue;
		posts.push_back(h.s0 - .09);
		posts.push_back(h.s1 + .09);
	}
	std::sort(posts.begin(), posts.end());
	const std::vector<double> known = posts;
	for (size_t i = 0; i + 1 < known.size(); i++) {
		const double gap = known[i + 1] - known[i];
		for (int k = 1; k < static_cast<int>(gap / 1.0 + .5); k++) posts.push_back(known[i] + gap * k / static_cast<int>(gap / 1.0 + .5));
	}
	std::sort(posts.begin(), posts.end());
	for (size_t i = 0; i < posts.size(); i++) {
		if (i > 0 && posts[i] - posts[i - 1] < .16) continue;
		const double p = posts[i];
		bool blocked = false;
		for (const Hole &h : w.holes) blocked |= h.s0 < p && h.s1 > p && h.z0 < eaves && h.z1 > low;
		if (blocked) {
			for (const Hole &h : w.holes) if (h.s0 < p && h.s1 > p && h.z0 < eaves && h.z1 > low) {
				beam(p, low + .2, p, h.z0 - .05, .14);
				if (eaves - .2 > h.z1 + .1) beam(p, h.z1, p, eaves - .2, .14);
			}
			continue;
		}
		beam(p, low + .1, p, eaves - .1, i == 0 || i + 1 == posts.size() ? .22 : .15);
	}
	/* Beams below and above each opening. */
	for (const Hole &h : w.holes) {
		if (h.z0 < low || h.z0 > eaves) continue;
		beam(h.s0 - .12, h.z0 - .07, h.s1 + .12, h.z0 - .07, .13);
		if (eaves - h.z1 > .3) beam(h.s0 - .12, h.z1 + .07, h.s1 + .12, h.z1 + .07, .13);
	}
	/* Slanting beams in free panels. */
	for (size_t i = 0; i + 1 < posts.size(); i++) {
		const double a = posts[i], b = posts[i + 1];
		if (b - a < .45) continue;
		bool open = true;
		for (const Hole &h : w.holes) open &= h.s1 < a || h.s0 > b || h.z0 > eaves || h.z1 < low;
		if (!open) {
			continue;
		}
		if (i % 2 == 0) beam(a + .05, low + .2, b - .05, eaves - .2, .12); else beam(b - .05, low + .2, a + .05, eaves - .2, .12);
	}
	if (w.pitch <= 0 || high <= w.v.z1) return;
	/* The gable. */
	const double top = w.Top();
	for (double k : {-1.0, 1.0}) beam(k * (w.half - .05), w.v.z1 + .03, k * .05, top - .12, .18);
	for (double z = w.v.z1 + 1.25; z < top - .7; z += 1.15) across(z, .16);
	for (double p : {-.5, .5}) {
		const double at = p * w.half * 1.05;
		beam(at, w.v.z1, at, w.TopAt(at) - .1, .14);
	}
	const bool window = std::any_of(w.holes.begin(), w.holes.end(), [&](const Hole &h) { return h.z0 > w.v.z1; });
	if (!window) beam(0, w.v.z1, 0, top - .1, .15);
}

void Quoins(Shape &s, const Side &w, double low, double high, Random &r)
{
	const Placed placed(s, w.frame);
	for (double k : {-1.0, 1.0}) {
		int i = w.side % 2;
		for (double z = low; z + .2 < high; z += .33, i++) {
			const double deep = i % 2 == 0 ? .42 : .26, a = k * (w.side % 2 == 0 ? w.half + .035 : w.half - .005), b = k * (w.half - deep);
			s.Box({-.05, std::min(a, b), z + .01}, {(w.side % 2 == 0 ? .035 : .027) + r.Around(.004), std::max(a, b), std::min(high, z + .32)}, Vary(colour::Limestone, r, .07), .022);
		}
	}
}

/** Band of stone along the wall, with a small edge above. */
void Band(Shape &s, const Side &w, double z, const Paint &paint)
{
	const Placed placed(s, w.frame);
	for (const Span &q : w.Free(z, z + .2)) {
		/* At a corner of the house, only one of the two sides goes around it. */
		const double turn = w.side % 2 == 0 ? .085 : -.05, a = q.from <= -w.half + 1e-6 ? q.from - turn : q.from, b = q.to >= w.half - 1e-6 ? q.to + turn : q.to;
		s.Box({-.05, a, z}, {.06, b, z + .15}, paint, .015);
		s.Box({-.05, a, z + .14}, {.085, b, z + .2}, paint, .015);
	}
}

/** Places where the plaster has come off, and bricks show. */
void Patches(Shape &s, const Side &w, double low, double high, Random &r)
{
	const Placed placed(s, w.frame);
	for (int tries = 0, made = 0; tries < 60 && made < 2; tries++) {
		const double wide = r.In(.30, .62), tall = r.In(.45, .85), middle = r.Around(w.half - wide - .5), z0 = r.In(low, high - tall);
		/* Only where a whole patch fits, and never over an earlier one. */
		if (made > 0 && middle < 0) continue;
		if (made == 0 && middle > -wide - .3) continue;
		bool fits = false;
		for (const Span &q : w.Free(z0, z0 + tall, .16)) fits |= q.from < middle - wide - .2 && q.to > middle + wide + .2;
		if (!fits) continue;
		made++;
		const int rows = static_cast<int>(tall / .125);
		for (int row = 0; row < rows; row++) {
			const double z = z0 + row * .125, reach = wide * std::sin(Pi * (row + .8) / (rows + .6)) + r.Around(.08), shift = row % 2 * .14;
			for (double at = -reach; at < reach - .05; at += .29) {
				const double a = middle + at + shift - .14;
				s.Box({-.03, a, z}, {.014 + r.Around(.004), a + .275, z + .11}, Vary(colour::RedBrick, r, .14), .012);
			}
		}
	}
}

/** Parapet that climbs in steps along a gable. */
void Steps(Shape &s, const Side &w, const Paint &wall, Random &r)
{
	const Placed placed(s, w.frame);
	constexpr int COUNT = 5;
	const double wide = w.half / (COUNT + .5);
	for (int i = 0; i <= COUNT; i++) {
		const double outer = i == COUNT ? wide / 2 : w.half - wide * i, inner = outer - wide, top = w.v.z1 + (w.half - outer) * w.pitch + wide * w.pitch + .42;
		for (double k : {-1.0, 1.0}) {
			if (i == COUNT && k > 0) continue;
			const double a = i == COUNT ? -outer : std::min(k * outer, k * inner), b = i == COUNT ? outer : std::max(k * outer, k * inner);
			s.Box({-.34, a, w.v.z1 - .1 + (w.half - outer) * w.pitch - .3}, {.004, b, top}, wall, .01);
			s.Box({-.42, a - .05, top}, {.08, b + .05, top + .10}, Vary(colour::Limestone, r, .05), .025);
		}
	}
	const double top = w.Top() + wide * w.pitch * .5 + .5;
	s.Lathe({-.16, 0, top + .1}, {{.14, 0}, {.14, .06}, {.07, .12}, {.17, .28}, {.17, .36}, {.08, .5}, {0, .54}}, 14, colour::Limestone);
}

/** Small blocks below the eaves. */
void Dentils(Shape &s, const Side &w, const Paint &paint)
{
	if (w.pitch > 0) return;
	const Placed placed(s, w.frame);
	for (double at = -w.half + .1; at < w.half - .1; at += .26) s.Box({-.02, at, w.v.z1 - .30}, {.10, at + .13, w.v.z1 - .14}, paint, .01);
	const double end = w.half + (w.side % 2 == 0 ? .14 : -.02);
	s.Box({-.02, -end, w.v.z1 - .15}, {.14, end, w.v.z1 - .05}, paint, .01);
}

double FloorLine(Body body)
{
	constexpr double LINES[] = {2.95, 0, 3.45, 3.35, 3.05, 3.55, 2.95, 3.2, 3.35, .95, 10.6, 3.45};
	return LINES[static_cast<int>(body)];
}

} // namespace

void MakeWalls(Shape &s, Body body, Finish finish)
{
	const Plan &plan = PlanOf(body);
	Random r(1000 + static_cast<int>(body) * 10 + static_cast<int>(finish));
	const double line = FloorLine(body);
	const Paint inside = Made(Surface::Plaster, 0x6A5A4A, .95);
	for (int i = 0; i < static_cast<int>(plan.volumes.size()); i++) for (int side = 0; side < 4; side++) {
		const Side w(plan, i, side);
		const double z0 = w.v.z0, z1 = w.v.z1, full = w.Top();
		const bool tower = z0 > 6; // It stands on the roof.
		if (w.v.coped && w.pitch > 0) Coping(s, w, body == Body::Row, finish == Finish::Brick ? colour::RedBrick : finish == Finish::Stone ? colour::Rubble : finish == Finish::Boards && z0 < line && z1 < line + 1 ? colour::PaleBrick : colour::Cream, r);
		switch (finish) {
			case Finish::Brick:
				Skin(s, w, colour::Mortar, inside);
				Bricks(s, w, z0, full, colour::RedBrick, r);
				if (line > z0 && line < z1 - .5) Band(s, w, line, colour::Limestone);
				Dentils(s, w, colour::PaleBrick);
				if (w.v.stepped && side % 2 == 0) Steps(s, w, colour::RedBrick, r);
				break;
			case Finish::Timber:
				Skin(s, w, colour::Cream, inside);
				if (z0 < line) {
					Quoins(s, w, z0 + .45, std::min(line, z1), r);
					if (z1 > line + .5) Band(s, w, line - .1, colour::Oak);
				}
				if (full > line + .1) Beams(s, w, std::max(z0, line + (z0 < line ? .1 : 0)), full, r);
				if (w.v.stepped && side % 2 == 0) Steps(s, w, colour::Cream, r);
				break;
			case Finish::Boards:
				Skin(s, w, z0 < line ? colour::Mortar : Made(Surface::Wood, 0xD8D0C0, .8, true), inside);
				if (z0 < line) Bricks(s, w, z0, std::min(line, z1), colour::PaleBrick, r);
				if (full > line + .1) Boards(s, w, std::max(z0, line), full, r);
				if (w.v.stepped && side % 2 == 0) Steps(s, w, colour::PaleBrick, r);
				break;
			case Finish::Stone:
				Skin(s, w, colour::Mortar, inside);
				Stones(s, w, z0, full, r);
				Quoins(s, w, z0 + (z0 < 1 ? .45 : .05), z1 - .15, r);
				if (line > z0 && line < z1 - .5) Band(s, w, line, colour::Limestone);
				Dentils(s, w, colour::Limestone);
				break;
			default:
				Skin(s, w, colour::Cream, inside);
				Quoins(s, w, z0 + (z0 < 1 ? .45 : .05), z1 - .15, r);
				if (line > z0 && line < z1 - .5) Band(s, w, line, colour::Limestone);
				if (!tower) Patches(s, w, z0 + .6, std::min(z1, 9.0), r);
				Dentils(s, w, colour::Limestone);
				if (w.v.stepped && side % 2 == 0) Steps(s, w, colour::Cream, r);
				break;
		}
		if (z0 < 1 || tower) continue;
		/* An upper floor that sticks out rests on the ends of its beams. */
		if (side != 0) continue;
		const Placed placed(s, w.frame);
		s.Box({-1.0, -w.half, z0 - .02}, {.02, w.half, z0 + .02}, colour::Oak);
		for (double at = -w.half + .2; at <= w.half - .1; at += .56) {
			s.Box({-.6, at - .08, z0 - .20}, {.07, at + .08, z0}, Vary(colour::DarkOak, r, .15), .03);
			s.Beam({-.38, at, z0 - .55}, {-.06, at, z0 - .16}, {0, 1, 0}, .10, .10, Vary(colour::DarkOak, r, .15), .015);
		}
	}
}

/* ---- Roofs. ---- */

void TilePlane(Shape &s, V3 a, V3 b, V3 c, V3 d, Cover cover, Random &r)
{
	Frame f;
	f.o = a;
	f.y = Norm(b - a);
	f.z = Norm((d - a) - f.y * Dot(d - a, f.y));
	f.x = Cross(f.y, f.z);
	const double width = Len(b - a), high = Dot(d - a, f.z), left = Dot(d - a, f.y), right = Dot(c - a, f.y);
	const Frame whole{s.at.At(f.o), s.at.Way(f.x), s.at.Way(f.y), s.at.Way(f.z)};
	const Placed placed(s, whole);
	/* Boards below the tiles, in parts, so that they can sag with the ridge. */
	constexpr int PARTS = 8;
	for (int i = 0; i < PARTS; i++) {
		const double t = static_cast<double>(i) / PARTS, u = static_cast<double>(i + 1) / PARTS;
		const V3 l0{0, width * t, 0}, l1{0, width * u, 0}, h0{0, left + (right - left) * t, high}, h1{0, left + (right - left) * u, high}, up{.09, 0, 0};
		s.Quad(l0 + up, l1 + up, h1 + up, h0 + up, colour::Pine);
		s.Quad(h0, h1, l1, l0, colour::Pine);
		s.Quad(l0, l1, l1 + up, l0 + up, colour::Pine);
		if (i == 0) s.Quad(l0, l0 + up, h0 + up, h0, colour::Pine);
		if (i == PARTS - 1) s.Quad(l1 + up, l1, h1, h1 + up, colour::Pine);
	}

	const bool slate = cover == Cover::Slate;
	const double wide = slate ? .30 : .27, step = slate ? .235 : .33, base = .10;
	const int rows = std::max(1, static_cast<int>(std::ceil(high / step)));
	for (int row = 0; row < rows; row++) {
		const double z0 = high * row / rows - (row == 0 ? .05 : 0), z1 = std::min(high + .02, high * (row + 1) / rows + .09), t = std::clamp((z0 + step / 2) / high, 0.0, 1.0);
		const double from = left * t, to = width + (right - width) * t, shift = slate && row % 2 != 0 ? wide / 2 : 0;
		const int count = std::max(1, static_cast<int>(std::lround((to - from) / wide)));
		const double w = (to - from) / count;
		for (int i = shift > 0 ? -1 : 0; i < count; i++) {
			double y0 = from + w * i + (shift > 0 ? w / 2 : 0), y1 = y0 + w;
			y0 = std::max(y0, from);
			y1 = std::min(y1, to);
			if (y1 - y0 < .06) continue;
			const double lift = base + .022 + r.Around(.006), slip = r.Around(.012);
			const bool moss = r.Chance(row < 3 ? .06 : .012);
			const Paint p = moss ? Vary(Made(Surface::Tile, slate ? 0x75836A : 0xA9764A, .95), r, .1) : Vary(slate ? colour::Slate : colour::Clay, r, .15);
			if (slate) {
				/* Cut corners at the lower end. */
				const double e = (y1 - y0) * .27, g = .004, q = z0 + slip;
				const V3 top[] = {{lift, y0 + g, q + e * .7}, {lift + .004, y0 + e, q}, {lift + .004, y1 - e, q}, {lift, y1 - g, q + e * .7}, {base, y1 - g, z1}, {base, y0 + g, z1}};
				for (int k = 1; k < 5; k++) s.Tri(top[0], top[k], top[k + 1], p);
				for (int k = 5; k != 4; k = (k + 1) % 6) {
					const V3 u = top[k], v = top[(k + 1) % 6], down{-.022, 0, 0};
					s.Quad(u + down, v + down, v, u, p.Times(.8));
				}
				continue;
			}
			/* A pantile: a round roll beside a hollow. */
			constexpr double AT[] = {0, .10, .24, .38, .50, .75, 1}, UP[] = {.012, .050, .066, .050, .010, 0, .012};
			V3 low[7], up[7], n[7];
			for (int k = 0; k < 7; k++) {
				low[k] = {lift + UP[k], y0 + (y1 - y0) * AT[k], z0 + slip};
				up[k] = {base + UP[k], low[k].y, z1};
			}
			for (int k = 0; k < 7; k++) {
				const V3 along = low[std::min(k + 1, 6)] - low[std::max(k - 1, 0)];
				n[k] = Norm(Cross(along, up[k] - low[k]));
			}
			for (int k = 0; k < 6; k++) {
				s.Quad({low[k], low[k + 1], up[k + 1], up[k]}, {n[k], n[k + 1], n[k + 1], n[k]}, p);
				const V3 down{-.028, 0, 0};
				s.Quad(low[k] + down, low[k + 1] + down, low[k + 1], low[k], p.Times(.78));
			}
		}
	}
}

void RidgeTiles(Shape &s, V3 a, V3 b, Cover cover, Random &r)
{
	const V3 d = b - a;
	const int count = std::max(1, static_cast<int>(Len(d) / .42));
	const double size = cover == Cover::Slate ? .10 : .13;
	for (int i = 0; i < count; i++) {
		const V3 p = a + d * (static_cast<double>(i) / count), q = a + d * ((i + 1.12) / count), up{0, 0, .06 + r.Around(.006)};
		s.Bar(p + up, (i + 1 == count ? b : q) + up, size * 1.12, size, 12, Vary(cover == Cover::Slate ? colour::Zinc : colour::Clay, r, .10));
	}
}

void MakeRoof(Shape &s, Body body, Cover cover)
{
	const Plan &plan = PlanOf(body);
	Random r(2000 + static_cast<int>(body) * 10 + static_cast<int>(cover));
	constexpr double VERGE = .36;
	for (const Volume &v : plan.volumes) {
		const double eaves = v.eaves;
		if (v.roof == Volume::Roof::None) continue;
		const double drop = eaves * v.pitch, low = v.z1 - drop, high = v.z1 + v.Rise();
		auto edge = [&](V3 a, V3 b, V3 out) { // Rafters, gutter and pipe along a lower edge.
			const V3 d = Norm(b - a);
			const double length = Len(b - a);
			for (double t = .25; t < length - .1; t += .62) {
				const V3 p = a + d * t + V3{0, 0, .0};
				s.Beam(p - out * .02 + V3{0, 0, -.05}, p - out * (eaves + .1) + V3{0, 0, drop + .1 * v.pitch - .05}, d, .09, .11, Vary(colour::DarkOak, r, .12), .012);
			}
			const V3 g = out * .09 + V3{0, 0, .02};
			s.Bar(a + g, b + g, .068, .068, 10, colour::Zinc);
			for (double t = .4; t < length; t += 1.1) s.Bar(a + d * t + g, a + d * (t + .035) + g, .08, .08, 10, colour::Iron);
			if (v.z0 > 6) return; // A tower on the roof has no pipe.
			const V3 top = b - d * (VERGE + .16) + g, elbow = top - out * (eaves + .02) - V3{0, 0, .32}, foot{elbow.x, elbow.y, .25};
			const V3 pipe[] = {top, top - V3{0, 0, .12}, elbow, elbow - V3{0, 0, .2}, foot, foot + out * .12 - V3{0, 0, .08}};
			s.Tube(pipe, .045, .045, 8, colour::Zinc);
			for (double z = 1.2; z < elbow.z; z += 2) s.Bar({foot.x, foot.y, z}, {foot.x, foot.y, z + .05}, .065, .065, 8, colour::Iron);
		};
		if (v.roof == Volume::Roof::Hipped) {
			const double x0 = v.x0 - eaves, x1 = v.x1 + eaves, y0 = v.y0 - eaves, y1 = v.y1 + eaves, half = std::min(x1 - x0, y1 - y0) / 2, top = low + half * v.pitch;
			const bool wide = y1 - y0 > x1 - x0;
			const V3 p = wide ? V3{(x0 + x1) / 2, y0 + half, top} : V3{x0 + half, (y0 + y1) / 2, top}, q = wide ? V3{p.x, y1 - half, top} : V3{x1 - half, p.y, top};
			const V3 a{x1, y0, low}, b{x1, y1, low}, c{x0, y1, low}, d{x0, y0, low};
			TilePlane(s, a, b, q, wide ? p : q, cover, r);
			TilePlane(s, b, c, wide ? q : p, q, cover, r);
			TilePlane(s, c, d, p, wide ? q : p, cover, r);
			TilePlane(s, d, a, wide ? p : q, p, cover, r);
			if (Len(q - p) > .1) RidgeTiles(s, p + V3{0, 0, .1}, q + V3{0, 0, .1}, cover, r);
			RidgeTiles(s, a + V3{0, 0, .1}, (wide ? p : q) + V3{0, 0, .1}, cover, r);
			RidgeTiles(s, b + V3{0, 0, .1}, q + V3{0, 0, .1}, cover, r);
			RidgeTiles(s, c + V3{0, 0, .1}, (wide ? q : p) + V3{0, 0, .1}, cover, r);
			RidgeTiles(s, d + V3{0, 0, .1}, p + V3{0, 0, .1}, cover, r);
			edge(a, b, {1, 0, 0}); edge(b, c, {0, 1, 0}); edge(c, d, {-1, 0, 0}); edge(d, a, {0, -1, 0});
			for (int i = 0; i < (Len(q - p) > .1 ? 2 : 1); i++) s.Lathe((i == 0 ? p : q) + V3{0, 0, .1}, {{.09, 0}, {.09, .12}, {.05, .16}, {.11, .28}, {.05, .4}, {.02, .72}, {0, .74}}, 12, colour::Zinc);
			continue;
		}
		const bool along_x = v.roof == Volume::Roof::AlongX;
		/* Work in axes where the ridge runs along y. */
		const V3 mid{(v.x0 + v.x1) / 2, (v.y0 + v.y1) / 2, 0};
		const double half = (along_x ? v.y1 - v.y0 : v.x1 - v.x0) / 2, length = (along_x ? v.x1 - v.x0 : v.y1 - v.y0) / 2, reach = v.stepped || v.coped ? length - .32 : length + VERGE;
		Frame f;
		f.o = mid;
		if (along_x) f = f.Turned(-Pi / 2); // y becomes x of the house.
		auto at = [&](double across, double along, double z) { return f.At({across, along, z}); };
		const double back = v.join_low > 0 ? -length : -reach, ahead = v.join_high > 0 ? length : reach;
		s.warp = [=](V3 p) { // An old ridge hangs a bit in the middle.
			const V3 q = p - f.o;
			const double t = std::clamp((Dot(q, f.y) + length) / (2 * length), 0.0, 1.0), h = std::clamp((p.z - low) / (high - low), 0.0, 1.0);
			p.z -= .075 * std::sin(Pi * t) * h;
			return p;
		};
		const double wide = half + eaves;
		TilePlane(s, at(wide, back, low), at(wide, ahead, low), at(0, ahead, high), at(0, back, high), cover, r);
		TilePlane(s, at(-wide, ahead, low), at(-wide, back, low), at(0, back, high), at(0, ahead, high), cover, r);
		RidgeTiles(s, at(0, back, high + .1), at(0, ahead, high + .1), cover, r);
		for (double e : {back, ahead}) {
			if (v.stepped || v.coped || (e < 0 ? v.join_low : v.join_high) > 0) continue;
			const double out = e > 0 ? .03 : -.03;
			for (double k : {-1.0, 1.0}) {
				/* Board along the edge, with a smaller one on it. */
				const V3 a = at(k * wide, e + out, low + .03), b = at(0, e + out, high + .03);
				s.Beam(a, b, f.y, .05, .26, colour::White, .012);
				s.Beam(a + f.y * out + V3{0, 0, .1}, b + f.y * out + V3{0, 0, .1}, f.y, .05, .07, colour::White, .012);
			}
			s.Beam(at(0, e + out * 2, high - .75), at(0, e + out * 2, high + .62), f.x, .09, .07, colour::White, .015);
			s.Beam(at(-.55, e + out, high - .60 * v.pitch), at(.55, e + out, high - .60 * v.pitch), f.y, .06, .10, colour::White, .012);
			s.Blob(at(0, e + out * 2, high + .68), {.075, .075, .09}, 10, colour::White);
		}
		s.warp = nullptr;
		/* Gutters begin where the roof comes out of a higher part. */
		const double first = back + (v.join_low > 0 ? v.join_low + .1 : 0), last = ahead - (v.join_high > 0 ? v.join_high + .1 : 0);
		edge(at(wide, first, low), at(wide, last, low), f.x);
		edge(at(-wide, last, low), at(-wide, first, low), -f.x);
	}
	for (Triangle &t : s.triangles) if (t.paint.surface == Surface::Tile && t.paint.rough < .9) t.paint.tinted = true; // Each house has its own colour: RoofTint.
}

/* ---- Feet. ---- */

void MakeFoot(Shape &s, Body body)
{
	/* Deep enough for a steep slope. What is below the ground costs little. */
	constexpr double DEEP = -3.0, HIGH = .46;
	const Plan &plan = PlanOf(body);
	Random r(3000 + static_cast<int>(body));
	for (int i = 0; i < static_cast<int>(plan.volumes.size()); i++) {
		const Volume &v = plan.volumes[i];
		if (v.z0 > 0) continue;
		s.Box({v.x0 - .03, v.y0 - .03, DEEP}, {v.x1 + .03, v.y1 + .03, .11}, colour::Mortar);
		for (int side = 0; side < 4; side++) {
			const Side w(plan, i, side);
			const Placed placed(s, w.frame);
			double z = HIGH;
			while (z > DEEP + .1) {
				const double tall = r.In(.24, .36) * (z < -1 ? 1.5 : 1), low = std::max(DEEP, z - tall);
				for (const Span &span : w.Free(std::max(low, .0) + .001, std::max(z, .01), z > .12 ? .02 : -9)) {
					double from = span.from <= -w.half + 1e-6 ? -w.half - .06 : span.from;
					const double end = span.to >= w.half - 1e-6 ? w.half + .06 : span.to;
					while (from < end - .02) {
						double to = from + r.In(.32, .78) * (z < -1 ? 1.5 : 1);
						if (to > end - .25) to = end;
						s.Box({-.08, from + .008, low + .008}, {.075 + r.Around(.014), to - .008, z - .008}, Vary(colour::Rubble, r, .12), .038);
						from = to;
					}
				}
				z = low;
			}
		}
	}
}

} // namespace rv::art
