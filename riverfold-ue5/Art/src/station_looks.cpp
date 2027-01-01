// Riverfold: pieces for station buildings: the wooden halt and the glass hall. The other looks come from the kits of houses and of towns.
#include "kit.h"
#include "rvart/station.h"
#include "rvart/safe.h"

namespace rv::art {

namespace {

using namespace colour;

const Paint Boards = Made(Surface::Wood, 0xFFFFFF, .8, true), Trim = Made(Surface::Wood, 0xF8F1DF, .65), Deck = Made(Surface::Wood, 0xA9825A, .85), Tar = Made(Surface::Plain, 0x3A3530, .95);
const Paint Pale = Made(Surface::Metal, 0xEDE9DF, .4), Steel = Made(Surface::Metal, 0xAAB4B8, .35), Larch = Made(Surface::Wood, 0xCF9C62, .65), Edge = Made(Surface::Metal, 0xFFFFFF, .45, true);
const Paint Clear = Made(Surface::Glass, 0x557F8E, .08), Sky = Made(Surface::Glass, 0x6F9EAA, .09);
constexpr double FLOOR = .15; ///< A bit above the platform, which has .12.

struct Gap { double from, to, z0, z1; };

/** Wall of upright boards that looks along x, from y0 to y1. Battens cover the joints. Its top follows `top`. */
void BoardWall(Shape &s, double y0, double y1, const SafeFunction<double(double)> &top, const std::vector<Gap> &gaps, Random &r)
{
	const int count = std::max(1, static_cast<int>(std::lround((y1 - y0) / .30)));
	const double w = (y1 - y0) / count;
	auto plank = [&](double a, double b, double z0, double za, double zb, double x0, double x1, const Paint &p) {
		if (std::min(za, zb) - z0 < .02) return;
		const V3 q[] = {{0, a, z0}, {0, b, z0}, {0, b, zb}, {0, a, za}};
		s.Plate(q, x0, x1, p);
	};
	for (int i = 0; i < count; i++) {
		const Paint p = Vary(Boards, r, .07);
		/* Boards are cut at the sides of a gap. */
		std::vector<double> cuts{y0 + i * w, y0 + (i + 1) * w};
		for (const Gap &q : gaps) for (double y : {q.from, q.to}) if (y > cuts.front() + .002 && y < y0 + (i + 1) * w - .002) cuts.push_back(y);
		std::sort(cuts.begin(), cuts.end());
		for (size_t c = 0; c + 1 < cuts.size(); c++) {
			const double a = cuts[c], b = cuts[c + 1], m = (a + b) / 2;
			const Gap *g = nullptr;
			for (const Gap &q : gaps) if (m > q.from && m < q.to) g = &q;
			if (g == nullptr) plank(a, b, FLOOR, top(a), top(b), -.10, 0, p);
			else { if (g->z0 > FLOOR) plank(a, b, FLOOR, g->z0, g->z0, -.10, 0, p); plank(a, b, g->z1, top(a), top(b), -.10, 0, p); }
		}
	}
	for (int i = 0; i <= count; i++) {
		const double y = std::clamp(y0 + i * w, y0 + .025, y1 - .025);
		const Gap *g = nullptr;
		for (const Gap &q : gaps) if (y > q.from - .01 && y < q.to + .01) g = &q;
		const double z = std::min(top(y - .02), top(y + .02)) - .01;
		if (g == nullptr) plank(y - .025, y + .025, FLOOR + .20, z, z, -.005, .022, Boards.Times(.94));
		else { if (g->z0 > FLOOR + .22) plank(y - .025, y + .025, FLOOR + .20, g->z0, g->z0, -.005, .022, Boards.Times(.94)); plank(y - .025, y + .025, g->z1, z, z, -.005, .022, Boards.Times(.94)); }
	}
	for (double k = y0; k < y1 - .01;) { // A board along the foot, open at doors.
		double to = y1, next = y1;
		for (const Gap &q : gaps) if (q.z0 <= FLOOR && q.from >= k - .01 && q.from < to) { to = q.from; next = q.to; }
		if (to - k > .03) s.Box({-.02, k + .002, FLOOR}, {.035, to - .002, FLOOR + .20}, Trim, .008);
		k = next;
	}
}

/** Window with six panes in a gap of a wall, with a sill and a small roof. */
void SmallWindow(Shape &s, const Gap &g, Random &r)
{
	const double w = g.to - g.from, h = g.z1 - g.z0;
	for (int i = 0; i < 2; i++) for (int k = 0; k < 3; k++) {
		const double a = g.from + w * i / 2, b = a + w / 2, z = g.z0 + h * k / 3, t = r.Around(.006);
		s.Quad({-.06 + t, a, z}, {-.06 - t, b, z}, {-.06 - t, b, z + h / 3}, {-.06 + t, a, z + h / 3}, Vary(Glass, r, .22));
	}
	const Paint cloth = Made(Surface::Glass, 0xC9B79A, .3);
	for (double k : {-1.0, 1.0}) for (int i = 0; i < 5; i++) {
		const double z0 = g.z0 + h * i / 5, z1 = g.z0 + h * (i + 1) / 5, w0 = w * (.12 + .012 * i * i), w1 = w * (.12 + .012 * (i + 1) * (i + 1)), y = k < 0 ? g.from : g.to;
		if (k < 0) s.Quad({-.05, y, z0}, {-.05, y + w0, z0}, {-.05, y + w1, z1}, {-.05, y, z1}, cloth); else s.Quad({-.05, y - w0, z0}, {-.05, y, z0}, {-.05, y, z1}, {-.05, y - w1, z1}, cloth);
	}
	s.Box({-.07, g.from + w / 2 - .02, g.z0}, {-.025, g.from + w / 2 + .02, g.z1}, White, .006);
	for (int k = 1; k < 3; k++) s.Box({-.07, g.from, g.z0 + h * k / 3 - .017}, {-.03, g.to, g.z0 + h * k / 3 + .017}, White, .006);
	for (double y : {g.from, g.to}) s.Box({-.08, y - .06, g.z0 - .02}, {.05, y + .06, g.z1 + .02}, Trim, .01);
	s.Box({-.08, g.from - .10, g.z1}, {.06, g.to + .10, g.z1 + .13}, Trim, .01);
	s.Box({-.06, g.from - .14, g.z1 + .13}, {.12, g.to + .14, g.z1 + .17}, Trim, .01);
	s.Box({-.08, g.from - .11, g.z0 - .08}, {.12, g.to + .11, g.z0}, Trim, .012);
}

/** Curved wooden arm in the corner between a post and a beam. The frame looks along the beam with x. */
void Arm(Shape &s, V3 corner, V3 along, double size)
{
	std::vector<V3> bend;
	for (int i = 0; i <= 8; i++) { const double t = Pi / 2 * i / 8; bend.push_back(corner + along * (size * (1 - std::cos(t))) + V3{0, 0, -size * (1 - std::sin(t))}); }
	for (size_t i = 0; i + 1 < bend.size(); i++) s.Beam(bend[i], bend[i + 1] + (bend[i + 1] - bend[i]) * .12, Cross(along, {0, 0, 1}), .07, .08, Trim, .01);
}

/** Board with a cut pattern along the edge of a gable, from a to b. */
void Lace(Shape &s, V3 a, V3 b, V3 out)
{
	s.Beam(a, b, out, .05, .20, Trim, .01);
	const int count = static_cast<int>(Len(b - a) / .17);
	for (int i = 0; i < count; i++) { const V3 p = Mix(a, b, (i + .5) / count) + V3{0, 0, -.13}; s.Bar(p - out * .018, p + out * .018, .06, .06, 12, Trim); }
}

/**
 * Wooden halt: two small rooms with a covered passage between them, where people wait. The platform lies on the side of -x, the street on that of x.
 */
void Halt(Shape &s)
{
	Random r(15001);
	constexpr double X0 = -3.7, X1 = -.7, MID = (X0 + X1) / 2, WIDE = 4.5, IN = 2.05, RIDGE = 4.95, SLOPE = .78, LOW0 = -4.75, LOW1 = .10, ENDS = 4.95;
	auto roof = [&](double x) { return RIDGE - std::abs(x - MID) * SLOPE; };
	const double wall = roof(X1) - .04;
	/* Floor of boards on a dark foot. */
	s.Box({X0 - .75, -WIDE - .25, -.9}, {X1 + .45, WIDE + .25, FLOOR - .07}, Tar, .02);
	for (int i = 0; i < 26; i++) { const double y0 = -WIDE - .30 + i * (2 * WIDE + .6) / 26; s.Box({X0 - .82, y0 + .006, FLOOR - .07}, {X1 + .52, y0 + (2 * WIDE + .6) / 26 - .006, FLOOR}, Vary(Deck, r, .12), .008); }
	/* Rooms. */
	for (double k : {-1.0, 1.0}) {
		const double y0 = k < 0 ? -WIDE : IN, y1 = k < 0 ? -IN : WIDE, m = (y0 + y1) / 2;
		{ const Placed p(s, s.at.Moved({X1, 0, 0})); const Gap g{m - .45, m + .45, 1.10, 2.35}; BoardWall(s, y0, y1, [&](double) { return wall; }, {g}, r); SmallWindow(s, g, r); }
		{ const Placed p(s, s.at.Moved({X0, 0, 0}).Turned(Pi)); const Gap g{-m - .45, -m + .45, 1.10, 2.35}; BoardWall(s, -y1, -y0, [&](double) { return wall; }, {g}, r); SmallWindow(s, g, r); }
		/* The end of the house, up to the roof, with a window and a round one above it. */
		{ const Placed p(s, s.at.Moved({MID, k * WIDE, 0}).Turned(k * Pi / 2)); const Gap g{-.45, .45, 1.10, 2.35}; BoardWall(s, X0 - MID, X1 - MID, [&](double y) { return RIDGE - .05 - std::abs(y) * SLOPE; }, {g}, r); SmallWindow(s, g, r);
			s.Bar({-.02, 0, 3.55}, {.05, 0, 3.55}, .36, .34, 24, Trim); s.Bar({.04, 0, 3.55}, {.058, 0, 3.55}, .25, .25, 24, Glass); for (int i = 0; i < 2; i++) s.Beam({.062, i ? -.25 : 0, i ? 3.55 : 3.30}, {.062, i ? .25 : 0, i ? 3.55 : 3.80}, {1, 0, 0}, .02, .035, White, .004); }
		/* The wall beside the passage: a door to the room, and on the other side a hatch where tickets are sold. */
		{
			const Placed p(s, s.at.Moved({MID, k * IN, 0}).Turned(-k * Pi / 2));
			const Gap g = k < 0 ? Gap{-.50, .50, 1.05, 2.15} : Gap{-.45, .45, FLOOR, 2.25};
			BoardWall(s, X0 - MID, X1 - MID, [&](double) { return 3.35; }, {g}, r);
			for (double y : {g.from, g.to}) s.Box({-.08, y - .06, g.z0}, {.05, y + .06, g.z1 + .02}, Trim, .01);
			s.Box({-.08, g.from - .10, g.z1}, {.07, g.to + .10, g.z1 + .14}, Trim, .01);
			if (k < 0) {
				s.Box({-.09, g.from + .06, g.z0}, {-.06, g.to - .06, g.z1}, Glass, .002);
				for (int i = 1; i < 6; i++) s.Bar({-.03, g.from + i * (g.to - g.from) / 6, g.z0 + .22}, {-.03, g.from + i * (g.to - g.from) / 6, g.z1}, .010, .010, 8, Brass);
				s.Box({-.10, g.from - .12, g.z0 - .06}, {.28, g.to + .12, g.z0}, Pine, .02);
				s.Bar({.10, .3, g.z0}, {.10, .3, g.z0 + .03}, .05, .05, 12, Brass); s.Blob({.10, .3, g.z0 + .05}, {.04, .04, .035}, 10, Brass);
			} else {
				for (int i = 0; i < 5; i++) s.Box({-.07, g.from + .06 + i * .156, FLOOR + .02}, {-.03, g.from + .06 + i * .156 + .15, g.z1}, Vary(Pine, r, .08), .01);
				for (double z : {.5, 1.85}) s.Box({-.035, g.from + .08, z}, {-.01, g.to - .08, z + .12}, Pine.Times(.85), .01);
				s.Blob({.0, .30, 1.15}, {.035, .035, .035}, 10, Brass);
			}
			/* A bench along the wall, beside the door or below the hatch. */
			const double at = k < 0 ? 0 : -.98, half = k < 0 ? 1.15 : .42;
			for (int i = 0; i < 3; i++) s.Box({.06 + i * .13, at - half, .54}, {.06 + i * .13 + .115, at + half, .575}, Vary(Pine, r, .08), .008);
			for (double y : {at - half + .1, at + half - .1}) s.Box({.08, y - .03, FLOOR}, {.42, y + .03, .54}, Trim, .01);
		}
	}
	/* Posts and beams of the passage, and of the roof before the building. */
	for (double x : {X0, X1}) {
		const double k = x < MID ? -1 : 1;
		s.Box({x - .07, -IN, 2.86}, {x + .07, IN, 3.02}, Trim, .012);
		for (double q : {-1.0, 1.0}) { s.Box({x - .08 + k * .03, q * IN - .08, FLOOR}, {x + .08 + k * .03, q * IN + .08, wall}, Trim, .015); Arm(s, {x, q * (IN - .08), 2.88}, {0, -q, 0}, .55); }
	}
	for (double x : {X0, X1}) for (double y : {-WIDE, WIDE}) s.Box({x - .08, y - .08, FLOOR}, {x + .08, y + .08, wall + .03}, Trim, .015);
	for (double y : {-WIDE + .1, -IN - .02, IN + .02, WIDE - .1}) { s.Beam({X0, y, 3.02}, {LOW0 + .12, y, 2.80}, {0, 1, 0}, .08, .10, Trim, .01); Arm(s, {X0 - .04, y, 2.92}, {-1, 0, 0}, .66); }
	for (int i = 0; i < 9; i++) s.Box({X0 + .10, -IN + i * 2 * IN / 9 + .005, 3.03}, {X1 - .10, -IN + (i + 1) * 2 * IN / 9 - .005, 3.06}, Vary(Larch, r, .07), .005); // Ceiling of the passage.
	/* The roof, with a gable over each end of the passage. */
	const double z0 = roof(LOW0), z1 = roof(LOW1);
	constexpr double HALF = 2.15, S = .92, TOP = RIDGE + .32; // Of the gables in the middle.
	auto part = [&](double y0, double y1, double x) { // Both sides of the roof, from a distance x below the ridge.
		const double a = std::min(x, LOW1 - MID), b = std::min(x, MID - LOW0);
		TilePlane(s, {MID + a, y0, RIDGE - a * SLOPE}, {MID + a, y1, RIDGE - a * SLOPE}, {MID, y1, RIDGE}, {MID, y0, RIDGE}, Cover::Pantile, r);
		TilePlane(s, {MID - b, y1, RIDGE - b * SLOPE}, {MID - b, y0, RIDGE - b * SLOPE}, {MID, y0, RIDGE}, {MID, y1, RIDGE}, Cover::Pantile, r);
	};
	part(-ENDS, -2.08, 9);
	part(2.08, ENDS, 9);
	for (int i = 0; i < 5; i++) for (double k : {-1.0, 1.0}) { // Below the gables only as far as it can be seen.
		const double in = .40 + i * .336, out = in + .336;
		part(std::min(k * in, k * out), std::max(k * in, k * out), (out * S - (TOP - RIDGE)) / SLOPE + .10);
	}
	RidgeTiles(s, {MID, -ENDS, RIDGE + .06}, {MID, ENDS, RIDGE + .06}, Cover::Pantile, r);
	for (double y : {-ENDS, ENDS}) { const V3 out{0, y < 0 ? -1.0 : 1.0, 0}, o = out * .03; Lace(s, V3{LOW0 - .03, y, z0 + .0} + o, V3{MID, y, RIDGE + .02} + o, out); Lace(s, V3{LOW1 + .03, y, z1 + .0} + o, V3{MID, y, RIDGE + .02} + o, out); s.Lathe(V3{MID, y, RIDGE + .06} + o, {{.05, -.4}, {.05, .10}, {.10, .20}, {.04, .32}, {.02, .55}, {0, .56}}, 12, Trim); }
	for (double k : {-1.0, 1.0}) {
		const double low = TOP - HALF * S, end = k < 0 ? MID - 2.85 : MID + 2.60, meet = MID + k * std::max(0.0, (RIDGE - low) / SLOPE), high = MID;
		auto at = [&](double x, double y, double z) { return V3{x, y, z}; };
		if (k < 0) {
			TilePlane(s, at(meet, HALF, low), at(end, HALF, low), at(end, 0, TOP), at(high, 0, TOP), Cover::Pantile, r);
			TilePlane(s, at(end, -HALF, low), at(meet, -HALF, low), at(high, 0, TOP), at(end, 0, TOP), Cover::Pantile, r);
		} else {
			TilePlane(s, at(end, HALF, low), at(meet, HALF, low), at(high, 0, TOP), at(end, 0, TOP), Cover::Pantile, r);
			TilePlane(s, at(meet, -HALF, low), at(end, -HALF, low), at(end, 0, TOP), at(high, 0, TOP), Cover::Pantile, r);
		}
		RidgeTiles(s, {MID, 0, TOP + .06}, {end, 0, TOP + .06}, Cover::Pantile, r);
		/* Boards that fill the gable, for the clock. */
		const double face = end - k * .32, base = 3.02;
		{
			const Placed p(s, s.at.Moved({face, 0, 0}).Turned(k > 0 ? 0 : Pi));
			for (int i = 0; i < 14; i++) {
				const double a = -HALF + .1 + i * (2 * HALF - .2) / 14, b = a + (2 * HALF - .2) / 14 - .006;
				auto up = [&](double y) { return TOP - .04 - std::abs(y) * S; };
				if (std::min(up(a), up(b)) < base + .03) continue;
				if (a < -.01 && b > .01) continue;
				const V3 q[] = {{0, a, base}, {0, b, base}, {0, b, up(b)}, {0, a, up(a)}};
				s.Plate(q, -.06, .0, Vary(Boards, r, .07));
			}
			s.Box({-.08, -HALF + .12, base - .14}, {.05, HALF - .12, base + .02}, Trim, .012);
		}
		const V3 out{k, 0, 0};
		for (double q : {-1.0, 1.0}) Lace(s, V3{end + k * .03, q * (HALF + .03), low}, V3{end + k * .03, 0, TOP + .02}, out);
		s.Lathe({end + k * .03, 0, TOP + .06}, {{.05, -.4}, {.05, .10}, {.10, .20}, {.04, .32}, {.02, .55}, {0, .56}}, 12, Trim);
	}
	/* A small chimney of bricks. */
	{
		const Placed p(s, s.at.Moved({MID + .45, -3.3, 0}));
		for (int row = 0; row < 13; row++) for (int k = 0; k < 4; k++) { const Placed q(s, s.at.Turned(k * Pi / 2)); const double z = 4.2 + row * .105; s.Box({.02, row % 2 ? -.23 : -.17, z + .006}, {.23, row % 2 ? .17 : .23, z + .099}, Vary(RedBrick, r, .12), .01); }
		s.Box({-.28, -.28, 5.56}, {.28, .28, 5.65}, Limestone, .02);
		s.Lathe({0, 0, 5.65}, {{.12, 0}, {.11, .28}, {.14, .30}, {.14, .35}, {.09, .35}, {.09, .2}, {0, .2}}, 16, Clay);
	}
}

/** The curve of the glass hall, from the street over the top to the platform. */
V3 HallAt(double t)
{
	constexpr double TURN = .60;
	if (t <= TURN) { const double a = Pi / 2 * t / TURN; return {-1 + 4.4 * std::cos(a), 0, .55 + 7.15 * std::sin(a)}; }
	const double b = (t - TURN) / (1 - TURN) * 1.15;
	return {-1 - 5.0 * std::sin(b), 0, 7.7 - 1.25 * (1 - std::cos(b))};
}
V3 HallOut(double t) { const V3 d = HallAt(std::min(1.0, t + 1e-4)) - HallAt(std::max(0.0, t - 1e-4)); return Norm(V3{d.z, 0, -d.x}); }

/** Hall of glass and light steel: its roof rises from the street in one curve and reaches out over the platform. */
void GlassHall(Shape &s)
{
	Random r(15101);
	constexpr double HALF = 11.5, BACK = -3.6;
	constexpr int BAYS = 10, PARTS = 14, FINE = 3;
	const double bay = 2 * HALF / BAYS;
	auto pt = [](double t, double y, double up) { const V3 p = HallAt(t) + HallOut(t) * up; return V3{p.x, y, p.z}; };
	auto strip = [&](double t0, double t1, double y0, double y1, double up, const Paint &p) { // A bent sheet, seen from outside.
		const V3 n0 = HallOut(t0), n1 = HallOut(t1);
		s.Quad({pt(t0, y0, up), pt(t0, y1, up), pt(t1, y1, up), pt(t1, y0, up)}, {n0, n0, n1, n1}, p);
	};
	/* Which panes fall behind the doors: they stay out. */
	auto door = [](double y0, double y1, double t) { return y1 > -2.2 && y0 < 2.2 && HallAt(t).z < 4.2 && HallAt(t).x > 0; };
	for (int i = 0; i < BAYS; i++) for (int half = 0; half < 2; half++) {
		const double y0 = -HALF + (i + half * .5) * bay, y1 = y0 + bay / 2;
		for (int k = 0; k < PARTS; k++) {
			const double t0 = static_cast<double>(k) / PARTS, t1 = (k + 1.0) / PARTS;
			if (door(y0 + .01, y1 - .01, (t0 + t1) / 2)) continue;
			/* Sheets of the roof change: glass, and warm wood that gives shade above. */
			const bool shade = k >= 6 && (k + i) % 3 != 0;
			/* A wave of coloured glass runs through the front, in the colour of the station and in amber. */
			const double wave = 2.4 + 1.5 * std::sin((i * 2 + half) * .66);
			const int over = k - static_cast<int>(std::floor(wave));
			const Paint stained = Made(Surface::Glass, 0xFFFFFF, .12, true), amber = Made(Surface::Glass, 0xE9B45C, .12), rose = Made(Surface::Glass, 0xDDA58E, .12);
			const Paint p = shade ? Vary(Larch, r, .06) : over == 0 ? stained.Times(1 + r.Around(.12)) : over == 1 ? Vary(amber, r, .10) : over == 2 && (i + half) % 2 ? Vary(rose, r, .10) : Vary((i * 7 + half * 3 + k * 5) % 9 < 2 ? Sky : Clear, r, .13);
			for (int f = 0; f < FINE; f++) strip(t0 + (t1 - t0) * f / FINE, t0 + (t1 - t0) * (f + 1) / FINE, y0, y1, shade ? .02 : 0, p);
			if (shade) for (int b = 0; b < 4; b++) { const double w = (y1 - y0 - .1) / 4, a = y0 + .05 + b * w; for (int f = 0; f < FINE; f++) strip(t0 + (t1 - t0) * (f + .05) / FINE, t0 + (t1 - t0) * (f + 1) / FINE, a + .015, a + w - .015, .05, Vary(Larch, r, .08)); }
		}
	}
	/* The inside of the roof, seen from the platform: boards. */
	double t_back = .6; // Where the wall to the platform meets the curve.
	while (HallAt(t_back).x > BACK) t_back += .002;
	for (int i = 0; i < 46; i++) { const double y0 = -HALF + i * 2 * HALF / 46, y1 = y0 + 2 * HALF / 46 - .012; const Paint p = Vary(Larch, r, .07); for (int f = 0; f < 5; f++) { const double a = t_back + (1 - t_back) * f / 5, b = t_back + (1 - t_back) * (f + 1) / 5; s.Quad(pt(a, y1, -.10), pt(a, y0, -.10), pt(b, y0, -.10), pt(b, y1, -.10), p); } }
	/* Ribs outside, and thin bars across. */
	for (int i = 0; i <= BAYS; i++) {
		const double y = std::clamp(-HALF + i * bay, -HALF + .07, HALF - .07), wide = i == 0 || i == BAYS ? .09 : .06;
		for (int k = 0; k < PARTS * 2; k++) {
			const double t0 = k / (2.0 * PARTS), t1 = (k + 1.0) / (2 * PARTS);
			if (std::abs(y) < 2.2 && HallAt(t0).z < 4.3 && HallAt(t0).x > 0) continue;
			const V3 n0 = HallOut(t0), n1 = HallOut(t1), l{0, -1, 0}, h{0, 1, 0};
			s.Quad({pt(t0, y - wide, .20), pt(t0, y + wide, .20), pt(t1, y + wide, .20), pt(t1, y - wide, .20)}, {n0, n0, n1, n1}, Pale);
			s.Quad({pt(t0, y + wide, -.14), pt(t1, y + wide, -.14), pt(t1, y + wide, .20), pt(t0, y + wide, .20)}, {h, h, h, h}, Pale);
			s.Quad({pt(t0, y - wide, .20), pt(t1, y - wide, .20), pt(t1, y - wide, -.14), pt(t0, y - wide, -.14)}, {l, l, l, l}, Pale);
			s.Quad({pt(t0, y + wide, -.14), pt(t0, y - wide, -.14), pt(t1, y - wide, -.14), pt(t1, y + wide, -.14)}, {-n0, -n0, -n1, -n1}, Pale);
		}
	}
	for (int k = 1; k < PARTS; k++) { const double t = static_cast<double>(k) / PARTS; const V3 n = HallOut(t); if (HallAt(t).z < 4.3 && HallAt(t).x > 0) { for (double q : {-1.0, 1.0}) s.Beam(V3{pt(t, 0, .03).x, q * (HALF - .03), pt(t, 0, .03).z}, V3{pt(t, 0, .03).x, q * 2.35, pt(t, 0, .03).z}, n, .10, .05, Pale, .008); } else s.Beam(pt(t, -HALF + .03, .04), pt(t, HALF - .03, .04), n, .10, .05, Pale, .008); }
	/* The edge over the platform, in the colour of the station, with lamps below it. */
	{ const V3 e = HallAt(1); s.Beam({e.x - .04, -HALF, e.z + .03}, {e.x - .04, HALF, e.z + .03}, {1, 0, 0}, .16, .36, Edge, .03); }
	for (int i = 0; i < BAYS; i++) { const V3 p = pt(.93, -HALF + (i + .5) * bay, -.10); s.Bar(p + V3{0, 0, .02}, p + V3{0, 0, -.05}, .10, .10, 14, Pale, true); s.Bar(p + V3{0, 0, -.05}, p + V3{0, 0, -.065}, .08, .08, 14, Light); }
	/* A low wall of stone along the street, with a strip in the colour of the station. */
	for (double k : {-1.0, 1.0}) {
		const int n = 9; const double a = k < 0 ? -HALF : 2.15, w = (HALF - 2.15) / n;
		for (int i = 0; i < n; i++) s.Box({2.95, a + i * w + .006, -.9}, {3.62, a + (i + 1) * w - .006, .52}, Vary(Limestone, r, .04), .03);
		s.Box({2.93, a + .01, .52}, {3.66, a + HALF - 2.16, .60}, Edge, .02);
	}
	/* Ends: glass below the curve, set back a bit. */
	for (double k : {-1.0, 1.0}) {
		const Placed p(s, s.at.Moved({0, k * (HALF - .30), 0}).Turned(k * Pi / 2)); // x goes out; y = -k * x of the hall.
		auto top = [](double x) { const double q = (x + 1) / (x > -1 ? 4.4 : 5.0), c = std::sqrt(std::max(0.0, 1 - q * q)); return (x > -1 ? .55 + 7.15 * c : 7.7 - 1.25 * (1 - c)) - .10; };
		const int n = 7;
		const double x0 = BACK, x1 = 3.3;
		for (int i = 0; i < n; i++) {
			const double a = x0 + (x1 - x0) * i / n, b = x0 + (x1 - x0) * (i + 1) / n;
			double z = .55;
			auto reach = [&](double level) { double in = a, out = b; if (top(b) >= level) return b; for (int c = 0; c < 30; c++) { const double m = (in + out) / 2; (top(m) >= level ? in : out) = m; } return in; }; // Where the curve comes down to a height.
			for (int row = 0; row < 4; row++) {
				const double to = row == 3 ? 99 : .55 + (row + 1) * 1.8, ta = std::min(to, top(a)), tb = std::min(to, top(b)), t = r.Around(.01);
				if (std::max(ta, tb) - z < .05) break;
				const Paint g = Vary(Glass, r, .22);
				const V3 q0{t, -k * a, z}, q1{-t, -k * reach(z), z}, q2{-t, -k * reach(z), std::max(z, std::min(to, top(reach(z))))}, q3{t, -k * a, std::max(z, ta)};
				if (-k * b > -k * a) s.Quad(q0, q1, q2, q3, g); else s.Quad(q1, q0, q3, q2, g);
				z = to;
			}
			if (i > 0) s.Box({-.05, -k * a - .04, .55}, {.10, -k * a + .04, top(a)}, Pale, .01);
			s.Box({-.35, std::min(-k * a, -k * b) + .005, -.9}, {.14, std::max(-k * a, -k * b) - .005, .55}, Vary(Limestone, r, .04), .03);
		}
		for (int row = 0; row < 3; row++) { const double z = .55 + (row + 1) * 1.8; double far = x1; while (far > x0 && top(far) < z + .05) far -= .05; if (far > x0 + .3) s.Box({-.05, std::min(-k * x0, -k * far), z - .035}, {.09, std::max(-k * x0, -k * far), z + .035}, Pale, .008); }
	}
	/* The wall to the platform: tall glass with doors in the middle. */
	{
		const Placed p(s, s.at.Moved({BACK, 0, 0}).Turned(Pi));
		const double top = HallAt(t_back).z - .10;
		constexpr int N = 14;
		const double w = 2 * (HALF - .3) / N;
		for (int i = 0; i < N; i++) {
			const double a = -HALF + .3 + i * w, b = a + w;
			const bool open = i == N / 2 - 1 || i == N / 2;
			for (int row = 0; row < 3; row++) { const double z0 = row == 0 ? (open ? FLOOR : .55) : row == 1 ? 2.75 : 4.9, z1 = row == 0 ? 2.75 : row == 1 ? 4.9 : top, t = r.Around(.012); s.Quad({t, a, z0}, {-t, b, z0}, {-t, b, z1}, {t, a, z1}, Vary(Glass, r, .22)); }
			if (!open) s.Box({-.30, a + .005, -.9}, {.12, b - .005, .55}, Vary(Limestone, r, .04), .03);
			s.Box({-.06, a - .045, open || i == N / 2 + 1 ? FLOOR : .55}, {.13, a + .045, top}, Pale, .012);
		}
		s.Box({-.06, HALF - .3 - .045, .55}, {.13, HALF - .3 + .045, top}, Pale, .012);
		for (double z : {2.75, 4.9}) s.Box({-.05, -HALF + .3, z - .05}, {.11, HALF - .3, z + .05}, Pale, .01);
		/* Doors that slide, in a frame of wood. */
		for (double k : {-1.0, 1.0}) { s.Box({-.05, k * (w + .02) - .10, FLOOR}, {.42, k * (w + .02) + .10, 2.87}, Larch, .02); s.Bar({.06, k * .12, .9}, {.06, k * .12, 1.7}, .02, .02, 10, Steel); s.Box({-.02, k * .035 - .03, FLOOR}, {.05, k * .035 + .03, 2.70}, Steel, .008); }
		s.Box({-.05, -w - .12, 2.86}, {.42, w + .12, 3.05}, Larch, .02);
		s.Box({-.3, -w - .2, -.9}, {.45, w + .2, FLOOR}, Limestone.Times(.95), .02);
	}
	/* The entrance from the street: a frame of warm wood that comes out of the glass. */
	{
		constexpr double W = 2.1, OUT = 3.95, UP = 4.05;
		for (double k : {-1.0, 1.0}) s.Box({.6, k * W - .14, -.6}, {OUT, k * W + .14, UP}, Larch, .03);
		s.Box({.6, -W - .14, UP}, {OUT + .12, W + .14, UP + .28}, Larch, .03);
		for (int i = 0; i < 13; i++) s.Box({1.0, -W + .16 + i * .3, UP - .06}, {OUT - .05, -W + .16 + i * .3 + .16, UP}, Vary(Larch, r, .08), .008); // Slats below its roof.
		s.Box({.6, -W, -.6}, {OUT + .35, W, FLOOR}, Limestone.Times(.95), .02);
		const double x = 2.55;
		for (int i = 0; i < 4; i++) { const double a = -W + .14 + i * (W - .14) / 2, b = a + (W - .14) / 2, t = r.Around(.01); s.Quad({x + t, a, FLOOR}, {x - t, b, FLOOR}, {x - t, b, 2.75}, {x + t, a, 2.75}, Vary(Glass, r, .22)); s.Quad({x - t, a, 2.75}, {x + t, b, 2.75}, {x + t, b, UP}, {x - t, a, UP}, Vary(Glass, r, .22)); s.Box({x - .05, a - .035, FLOOR}, {x + .06, a + .035, UP}, Pale, .01); }
		s.Box({x - .06, -W + .14, 2.68}, {x + .10, W - .14, 2.82}, Pale, .012);
		for (double k : {-1.0, 1.0}) s.Bar({x + .10, k * .12, .9}, {x + .10, k * .12, 1.7}, .02, .02, 10, Steel);
		for (double y : {-1.1, 0.0, 1.1}) { s.Bar({3.3, y, UP - .05}, {3.3, y, UP - .11}, .10, .10, 14, Pale); s.Bar({3.3, y, UP - .11}, {3.3, y, UP - .125}, .08, .08, 14, Light); }
		/* Plants on its roof. */
		for (int i = 0; i < 90; i++) { const double y = r.In(-W, W), px = r.In(OUT - .55, OUT + .02), lean = r.In(0, 6.28), up = r.In(.8, 1.6), len = r.In(.18, .42); const V3 way = Norm({std::cos(lean) * .6, std::sin(lean) * .6, up}); Leaf(s, {px, y, UP + .26}, way, {0, 0, 1}, len, .045, Vary(i % 3 ? Green : DeepGreen, r, .2)); }
	}
}

/**
 * Hall below a white roof like a wave, with wood below it, on columns that branch like trees. The whole one rises from the ground at one end; the part, which
 * stands between other buildings or against an old one, rises to both of its ends.
 */
void WaveHall(Shape &s, bool part)
{
	Random r(part ? 15107 : 15103);
	const double half = part ? 4.1 : 11.5, turn = 3.6;
	constexpr double FRONT = 2.3, BACK = -3.7, THICK = .15;
	const Paint shell = Made(Surface::Metal, 0xF6F4EE, .45), slat = Larch;
	/* The middle of the roof. `u` goes along it: first the curl from the ground, then the wave. */
	const double curl = part ? 0 : .24;
	const auto along = [&](double u) { if (u < curl) { const double a = Pi / 2 * u / curl; return -half + turn * (1 - std::cos(a)); } return (part ? -half - .5 : -half + turn) + (u - curl) / (1 - curl) * (part ? 2 * half + 1 : 2 * half - turn + .8); };
	const auto high = [&](double y) {
		if (part) { const double q = y / half; return 7.3 + 1.1 * q * q; }
		if (y < -half + turn) { const double q = std::min(1.0, (-half + turn - y) / turn); return 5.9 * std::sqrt(std::max(0.0, 1 - q * q)); }
		return 5.9 + 3.3 * std::pow((y + half - turn) / (2 * half - turn), 1.7);
	};
	const auto wide = [&](double u) { if (part || u > curl * 1.5) return 1.0; const double q = u / (curl * 1.5); return q * q * (3 - 2 * q); };
	const auto at = [&](double u, double v) { // v from the platform (0) to the street (1).
		const double w = wide(u), x = (-3.9 - .9 * w) + v * (3.5 + 3.9 + 3.2 * w), y = along(u), lift = x > 0 ? 1.1 * (x / 6) * (x / 6) : .5 * (x / 4.5) * (x / 4.5);
		return V3{x, y, (u < curl ? 5.9 * std::sin(Pi / 2 * u / curl) : high(y)) + lift * w};
	};
	const auto out = [&](double u, double v) { return Norm(Cross(at(u, std::min(1.0, v + .01)) - at(u, std::max(0.0, v - .01)), at(std::min(1.0, u + .002), v) - at(std::max(0.0, u - .002), v))); };
	const int nu = part ? 14 : 44, nv = 12;
	for (int i = 0; i < nu; i++) for (int k = 0; k < nv; k++) {
		const double u0 = static_cast<double>(i) / nu, u1 = (i + 1.0) / nu, v0 = static_cast<double>(k) / nv, v1 = (k + 1.0) / nv;
		const V3 p[4] = {at(u0, v0), at(u0, v1), at(u1, v1), at(u1, v0)}, n[4] = {out(u0, v0), out(u0, v1), out(u1, v1), out(u1, v0)};
		/* A lens of glass along the crest lets the light in. */
		const double um = (u0 + u1) / 2, lens = part ? 1 - std::abs(um - .5) * 2.6 : 1 - std::abs(um - .62) * 3.2;
		const bool pane = lens > 0 && std::abs((v0 + v1) / 2 - .42) < .05 + .20 * lens;
		s.Quad({p[0] + n[0] * THICK, p[1] + n[1] * THICK, p[2] + n[2] * THICK, p[3] + n[3] * THICK}, n, pane ? Vary(Sky, r, .12) : shell);
		if (pane) { s.Beam(p[0] + n[0] * THICK, p[1] + n[1] * THICK, p[3] - p[0], .07, .08, shell, 0); s.Beam(p[0] + n[0] * THICK, p[3] + n[3] * THICK, p[1] - p[0], .05, .08, shell, 0); }
		/* Slats below. */
		for (int b = 0; b < 2; b++) {
			const double a = v0 + (v1 - v0) * b / 2 + .004, c = v0 + (v1 - v0) * (b + 1) / 2 - .004;
			const V3 na = out(u0, a), nb = out(u1, a);
			s.Quad({at(u0, c) - na * THICK, at(u0, a) - na * THICK, at(u1, a) - nb * THICK, at(u1, c) - nb * THICK}, {-na, -na, -nb, -nb}, Vary(slat, r, .07));
		}
	}
	/* Its rim. */
	const auto rim = [&](double u0, double v0, double u1, double v1) {
		const V3 a = at(u0, v0), b = at(u1, v1), na = out(u0, v0) * (THICK + .03), nb = out(u1, v1) * (THICK + .03);
		s.Quad(a - na, b - nb, b + nb, a + na, shell); s.Quad(a + na, b + nb, b - nb, a - na, shell);
	};
	for (int i = 0; i < nu; i++) { rim(static_cast<double>(i) / nu, 1, (i + 1.0) / nu, 1); rim((i + 1.0) / nu, 0, static_cast<double>(i) / nu, 0); }
	for (int k = 0; k < nv; k++) { rim(1, (k + 1.0) / nv, 1, static_cast<double>(k) / nv); if (part) rim(0, static_cast<double>(k) / nv, 0, (k + 1.0) / nv); }
	/* Glass up to the roof, between fins of wood. */
	const auto under = [&](double x, double y) { return high(y) + (x > 0 ? 1.1 * (x / 6) * (x / 6) : .5 * (x / 4.5) * (x / 4.5)); };
	const double y0 = part ? -half + .1 : -half + .75, y1 = half - (part ? .1 : .5);
	const int bays = part ? 5 : 15, door = bays / 2;
	const double bay = (y1 - y0) / bays;
	for (int side = 0; side < 2; side++) {
		const double x = side ? BACK : FRONT, k = side ? -1 : 1;
		for (int i = 0; i < bays; i++) {
			const double a = y0 + i * bay, b = a + bay, foot = i == door ? FLOOR : .5;
			const double low = std::min(under(x, a), under(x, b));
			for (int row = 0; row < 3; row++) {
				const double z0 = row == 0 ? foot : row == 1 ? 3.0 : 5.2, z1 = row == 0 ? 3.0 : 5.2, t = r.Around(.012);
				if (row > 0 && low < z0 + .1) break;
				const bool last = row == 2 || low < z1 + .1;
				const double ta = last ? under(x, a) : z1, tb = last ? under(x, b) : z1;
				const V3 q[4] = {{x + t, a, z0}, {x - t, b, z0}, {x - t, b, tb}, {x + t, a, ta}};
				const Paint g = Vary(i % 4 == 1 && row == 1 ? Sky : Glass, r, .2);
				if (side) s.Quad(q[1], q[0], q[3], q[2], g); else s.Quad(q[0], q[1], q[2], q[3], g);
				if (last) break;
			}
			if (i != door) s.Box({x - .25, a + .004, -.9}, {x + .25, b - .004, .5}, Vary(Limestone, r, .03), .02);
			if (i > 0) s.Box({std::min(x - k * .05, x + k * .34), a - .045, i == door || i == door + 1 ? FLOOR : .5}, {std::max(x - k * .05, x + k * .34), a + .045, under(x, a)}, slat, .012);
		}
		if (under(x, y0 + bay) > 3.1) s.Box({x - .05, part ? y0 : y0 + bay * .6, 2.95}, {x + .05, y1, 3.05}, Pale, 0);
	}
	/* Its ends. The whole one has none where the roof comes down. */
	for (double k : {-1.0, 1.0}) {
		if (!part && k < 0) continue;
		const double y = k > 0 ? y1 : y0;
		constexpr int N = 4;
		for (int i = 0; i < N; i++) {
			const double a = BACK + (FRONT - BACK) * i / N, b = BACK + (FRONT - BACK) * (i + 1) / N;
			for (int row = 0; row < 2; row++) { const double z0 = row ? 3.0 : .5, ta = row ? under(a, y) : 3.0, tb = row ? under(b, y) : 3.0; const V3 q[4] = {{a, y, z0}, {b, y, z0}, {b, y, tb}, {a, y, ta}}; const Paint g = Vary(Glass, r, .2); if (k > 0) s.Quad(q[1], q[0], q[3], q[2], g); else s.Quad(q[0], q[1], q[2], q[3], g); }
			s.Box({a - .05, y - .06, .5}, {a + .05, y + .06, under(a, y)}, Pale, .01);
		}
		s.Box({BACK, y - .2, -.9}, {FRONT, y + .2, .5}, Limestone, .02);
	}
	/* Columns along the street that branch like trees. */
	for (double y : part ? std::vector<double>{-2.7, 2.7} : std::vector<double>{-4.6, 3.3, 8.3}) {
		const V3 foot{4.1, y, -.6}, fork{4.1, y, 3.3};
		s.Bar(foot, fork, .17, .13, 12, slat); s.Bar({4.1, y, -.6}, {4.1, y, .32}, .24, .24, 14, Limestone);
		for (const auto &[dx, dy] : {std::pair{-1.4, -1.5}, {-1.4, 1.5}, {1.1, -1.5}, {1.1, 1.5}}) { const double ty = std::min(y + dy, half + .2); s.Bar(fork - V3{0, 0, .1}, {4.1 + dx, ty, under(4.1 + dx, ty) - .1}, .10, .06, 9, slat); }
	}
	/* The entrance: a frame in the colour of the station. */
	const double da = y0 + door * bay, db = da + bay;
	for (double y : {da, db}) s.Box({FRONT - .1, y - .10, -.6}, {FRONT + 1.15, y + .10, 3.0}, Edge, .02);
	s.Box({FRONT - .1, da - .10, 3.0}, {FRONT + 1.3, db + .10, 3.2}, Edge, .02);
	s.Box({BACK - .5, da - .2, -.9}, {FRONT + 1.5, db + .2, FLOOR}, Limestone.Times(.95), .02);
	for (double k : {-1.0, 1.0}) s.Bar({FRONT + .10, (da + db) / 2 + k * .1, .9}, {FRONT + .10, (da + db) / 2 + k * .1, 1.7}, .02, .02, 8, Steel);
	s.Box({FRONT - .04, (da + db) / 2 - .03, FLOOR}, {FRONT + .06, (da + db) / 2 + .03, 3.0}, Steel, 0);
}

} // namespace

void MakeStationLook(Shape &s, int i) { if (i == piece::STATION_HALT) Halt(s); else if (i == piece::STATION_GLASS) GlassHall(s); else WaveHall(s, i == piece::STATION_WAVE_PART); }

} // namespace rv::art
