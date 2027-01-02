// Riverfold: rules for canals, locks and aqueducts.
#include "rvart/canal.h"
#include "rvart/safe.h"
#include "kit.h"
#include <algorithm>
#include <array>

namespace rv::art {

namespace {

constexpr V3 PLAIN{1, 1, 1};

void Add(std::vector<Placement> &out, int piece, const Frame &f, V3 tint = PLAIN, V3 stretch = {1, 1, 1}, double scale = 1) { out.push_back({piece, f, scale, tint, stretch}); }

/** x to the outside, y from left to right seen from outside, between two places. */
Frame Side(V3 a, V3 b)
{
	Frame f;
	f.o = (a + b) * .5;
	f.y = Norm(b - a);
	f.x = Norm(Cross(f.y, {0, 0, 1}));
	f.z = Cross(f.x, f.y);
	return f;
}

/** The same place, but upright. */
Frame Upright(const Frame &f)
{
	Frame g;
	g.o = f.o;
	g.x = Norm({f.x.x, f.x.y, 0});
	g.y = {-g.x.y, g.x.x, 0};
	return g;
}

/** Edge of a line at `off` from its middle, `k` 1 on the left and -1 on the right. x points away from the middle. */
Frame Bank(const SafeFunction<Frame(double)> &along, double s0, double s1, double off, double k)
{
	const V3 a = along(s0).At({0, k * off, 0}), b = along(s1).At({0, k * off, 0});
	return k > 0 ? Side(b, a) : Side(a, b);
}

} // namespace

/* ---- Canals. ---- */

CanalLook BuildCanal(const CanalArt &c)
{
	CanalLook out;
	const double length = c.to - c.from;
	if (length < 1) return out;
	const int parts = std::max(1, static_cast<int>(std::lround(length / 4)));
	const double step = length / parts;
	for (double k : {-1.0, 1.0}) {
		Random r(c.seed * 2 + (k > 0 ? 71 : 37));
		/* Old and new parts come in runs, not at random for each. */
		int run = 0;
		bool old = false;
		for (int i = 0; i < parts; i++) {
			if (run-- <= 0) { old = r.Chance(.45 - .25 * c.busy); run = 3 + r.Below(6); }
			const double s0 = c.from + i * step, s1 = s0 + step, mid = (s0 + s1) / 2;
			const Frame f = Bank(c.along, s0, s1, CANAL_HALF, k);
			/* In a bend the far side of the path is longer, or shorter. */
			auto reach = [&](double off) { return Len(c.along(s1).At({0, k * off, 0}) - c.along(s0).At({0, k * off, 0})); };
			const double wide = std::max(reach(CANAL_HALF), reach(CANAL_HALF + 3.4)) / 4;
			const bool steps = !old && i > 0 && i < parts - 1 && r.Chance(.05);
			Add(out.still, steps ? piece::CANAL_STEPS : old ? piece::CANAL_EDGE_OLD : piece::CANAL_EDGE, f, PLAIN, {1, wide, 1});
			const Frame up = Upright(f);
			auto on = [&](double x, double y, double z) { return up.Moved({x, y, z}); };
			/* Every part has its own chances, so that nothing moves when the line gets longer. */
			const int pick = r.Below(100);
			const double y = r.Around(1.2), turn = r.In(0, 2 * Pi), size = r.In(.85, 1.15);
			const int s = static_cast<int>(std::floor(mid));
			if (!steps && s / 24 != (s + 4) / 24) Add(out.still, piece::CANAL_POST, on(.95, 1.4, CANAL_BANK + .02));
			if (k > 0 && s / 100 != (s + 4) / 100) Add(out.still, piece::MILESTONE, on(3.3, 0, CANAL_BANK - .05).Turned(Pi));
			if (s / 32 != (s + 4) / 32 && c.busy > .4) { Add(out.still, piece::PLATFORM_LAMP, on(3.15, -1.2, CANAL_BANK - .02), Rgb(0x2F6B5E)); out.marks.push_back({Mark::Kind::Lamp, on(3.15, -1.2, CANAL_BANK + 3.2).o, 8}); }
			else if (pick < 4 + 8 * c.busy) Add(out.still, piece::BENCH, on(3.2, y, CANAL_BANK - .02).Turned(Pi));
			else if (pick >= 20 && pick < 27) Add(out.still, piece::HAZEL, on(4.3, y, CANAL_BANK - .1).Turned(turn), PLAIN, {1, 1, 1}, size * .75);
			else if (pick >= 27 && pick < 34) Add(out.still, piece::FERN, on(3.8, y, CANAL_BANK - .05).Turned(turn), PLAIN, {1, 1, 1}, size);
			else if (pick >= 34 && pick < 46) Add(out.still, piece::MEADOW, on(4.0, y, CANAL_BANK - .05).Turned(turn), PLAIN, {1, 1, 1}, size);
			if (old && pick >= 50) for (int j = 0; j < 2; j++) Add(out.still, piece::REEDS, on(-.55 - r.In(0, .5), y + j * 1.5 - .7, -.25).Turned(turn + j), PLAIN, {1, 1, 1}, size * .8);
			if (pick >= 88 && !steps) Add(out.still, piece::LILIES, on(-1.8 - .4 * size, y, .015).Turned(r.Around(.3)));
			if (pick >= 46 && pick < 50) { /* A family of ducks. */
				const int many = 2 + r.Below(5);
				const Frame lead = on(-2.4, y, 0).Turned(turn);
				for (int j = 0; j < many; j++) { const double back = r.In(.35, .5), aside = r.Around(.2), way = r.Around(.4); const bool parent = j < 2; Add(out.still, piece::DUCK, lead.Moved({-j * back - (parent ? 0 : .3), parent ? j * .5 : aside, -.005}).Turned(way), Rgb(j == 0 ? 0x2F7A55 : parent ? 0x8C6E52 : 0xD9B65A), {1, 1, 1}, parent ? 1.15 : .55); }
			}
			if (c.ground && pick >= 60 && pick < 72) {
				Frame t = on(5.2 + 3.5 * (size - .85), y, 0);
				t.o.z = c.ground(t.o.x, t.o.y) - .1;
				Add(out.still, pick < 63 ? piece::WILLOW : pick < 69 ? piece::POPLAR : piece::BIRCH, t.Turned(turn), PLAIN, {1, 1, 1}, size);
			}
		}
	}
	return out;
}

/* ---- Locks. ---- */

namespace {

constexpr double LEAF_LONG = 6.677, HINGE_HALF = 6.274, MITRE = 20 * Pi / 180, RECESS = .55, HEAD = 52;

struct LockPlan {
	Frame f;       ///< x goes up the water, and z = 0 is the lower water.
	double rise;
	double ground; ///< Beside the lock.
};
LockPlan PlanOf(const LockArt &l)
{
	LockPlan p;
	p.f = Upright(l.middle);
	if (l.after < l.before) p.f = p.f.Turned(Pi);
	p.f.o.z = std::min(l.before, l.after);
	p.rise = std::abs(l.after - l.before);
	p.ground = p.rise + CANAL_BANK;
	return p;
}

/** The steps beside the canal below a lock. */
struct Wings { int many; double tread, drop; };
Wings WingsOf(const LockPlan &p)
{
	if (p.rise < .3) return {0, 1, 0};
	/* Each at least 1 m long: the land follows points that are 2 m apart, so it can be 1 m behind. */
	const int down = std::max(1, static_cast<int>(std::floor(p.rise * 3 + .05)));
	return {down + 1, p.rise * 3 / down, p.rise / down};
}

} // namespace

double LockReach(const LockArt &l, bool after)
{
	const Wings w = WingsOf(PlanOf(l));
	return LOCK_LONG / 2 + (after == (l.after < l.before) ? w.many * w.tread : 0);
}

CanalLook BuildLock(const LockArt &l)
{
	CanalLook out;
	const LockPlan p = PlanOf(l);
	const Frame &f = p.f;
	Random r(l.seed * 2 + 5);
	constexpr uint32_t STONES[] = {0xD8C7A6, 0xCDB391, 0xC98A68, 0xD3C6B4};
	const V3 stone = Rgb(STONES[r.Below(4)]);
	/** Wall from a to b, seen from its open side from left to right, down to `low`. `coping`: how much higher its paving lies. */
	auto wall = [&](V3 a, V3 b, double low, double back, double coping) {
		const int parts = std::max(1, static_cast<int>(std::ceil(Len(b - a) / 5 - .15)));
		for (int i = 0; i < parts; i++) {
			const V3 c = Mix(a, b, static_cast<double>(i) / parts), d = Mix(a, b, (i + 1.0) / parts);
			/* Pieces look with x to the land here, as at a canal. */
			const Frame w = Side(f.At({d.x, d.y, 0}), f.At({c.x, c.y, 0}));
			const double wide = Len(d - c) / 5;
			for (double top = p.ground - .4; top > low; top -= 2) Add(out.still, piece::LOCK_WALL, w.Moved({back, 0, top - 2}), stone, {1, wide, 1});
			Add(out.still, piece::LOCK_COPING, w.Moved({back, 0, p.ground + coping}), PLAIN, {1, wide, 1});
		}
	};
	auto quoin = [&](double x, double k, double low) {
		const Frame w = f.Moved({x, k * LOCK_HALF, 0}).Turned(k * Pi / 2);
		for (double top = p.ground - .4; top > low; top -= 1) Add(out.still, piece::LOCK_QUOIN, w.Moved({0, 0, top - 1}));
	};
	const double deep = -CANAL_DEEP, sill = p.rise - CANAL_DEEP;
	for (double k : {-1.0, 1.0}) {
		struct Part { double x0, x1, low, back; };
		const Part parts[] = {{-HEAD, -45.3, deep, 0}, {-45.3, -38, deep, RECESS}, {-38, LOCK_SILL, deep, 0}, {LOCK_SILL, 44.7, sill, 0}, {44.7, HEAD, sill, RECESS}};
		for (const Part &q : parts) wall({k > 0 ? q.x0 : q.x1, k * LOCK_HALF, 0}, {k > 0 ? q.x1 : q.x0, k * LOCK_HALF, 0}, q.low, q.back, 0);
		for (double x : {-45.78, -37.52}) quoin(x, k, deep);
		for (double x : {44.22, HEAD + .25}) quoin(x, k, sill);
		quoin(-HEAD - .1, k, deep);
		/* It gets wider at both ends. */
		const V3 a{-LOCK_LONG / 2, k * CANAL_HALF, 0}, b{-HEAD, k * LOCK_HALF, 0}, c{HEAD, k * LOCK_HALF, 0}, d{LOCK_LONG / 2, k * CANAL_HALF, 0};
		wall(k > 0 ? a : b, k > 0 ? b : a, deep, 0, .07); // Higher, because the paving of both walls meets, and to lie above the land.
		wall(k > 0 ? c : d, k > 0 ? d : c, sill, 0, .07);
		/* Paving in the corner between these walls and the paths beyond them. */
		for (double e : {-1.0, 1.0}) Add(out.still, piece::LOCK_COPING, f.Moved({e * LOCK_LONG / 2, k * 11.9, p.ground + .045}).Turned(e > 0 ? Pi : 0), PLAIN, {1, .72, 1});
		/* At the lower end the land comes down by 1 m in 3. Walls with broad steps on top hold it. */
		const Wings w = WingsOf(p);
		if (w.many) for (double top = p.ground - .4; top > -1.4; top -= 1) Add(out.still, piece::LOCK_QUOIN, f.Moved({-LOCK_LONG / 2 - .35, k * CANAL_HALF, top - 1}).Turned(k * Pi / 2));
		for (int i = 0; i < w.many; i++) {
			const double x = -LOCK_LONG / 2 - i * w.tread, top = p.ground - std::max(0, i - 1) * w.drop + .05;
			const Frame at = Side(f.At({k > 0 ? x : x - w.tread, k * CANAL_HALF, 0}), f.At({k > 0 ? x - w.tread : x, k * CANAL_HALF, 0}));
			Add(out.still, piece::LOCK_STAIR, at.Moved({0, 0, top}), PLAIN, {1, w.tread, 1});
			if (i % 4) continue;
			const int last = std::min(i + 4, w.many);
			const V3 a{-LOCK_LONG / 2 - last * w.tread, k * CANAL_HALF, 0}, b{x, k * CANAL_HALF, 0};
			const Frame face = Side(f.At(k > 0 ? b : a), f.At(k > 0 ? a : b));
			for (double z = p.ground - std::max(0, last - 2) * w.drop - .6; z > -1.4; z -= 2) Add(out.still, piece::LOCK_WALL, face.Moved({.02, 0, z - 2}), stone, {1, Len(b - a) / 5, 1});
		}
		/* Ladders, posts and lamps. */
		for (double x : {-24.0, 12.0}) for (double z = p.ground - .15; z > -1; z -= 1) Add(out.still, piece::LOCK_LADDER, f.Moved({x, k * LOCK_HALF, z - 1}).Turned(k * Pi / 2));
		for (double x = -30; x < 42; x += 14) Add(out.still, piece::CANAL_POST, f.Moved({x, k * 7.4, p.ground - .02}).Turned(k * Pi / 2));
		for (double x : {-51.0, -20.0, 20.0, 51.0}) { if (std::abs(x) > 50 && k * x > 0) continue; const Frame lamp = f.Moved({x, k * 8.6, p.ground - .02}).Turned(k * Pi / 2); Add(out.still, piece::PLATFORM_LAMP, lamp, Rgb(0x2F6B5E)); out.marks.push_back({Mark::Kind::Lamp, lamp.At({0, 0, 3.2}), 10}); }
		const Frame mast = f.Moved({k * 51, k * 7.2, p.ground - .02}).Turned(k > 0 ? 0 : Pi);
		Add(out.still, piece::LOCK_LAMP, mast);
	}
	auto floor = [&](double x0, double x1, double half, double z) {
		const int parts = std::max(1, static_cast<int>(std::lround((x1 - x0) / 5)));
		const double wide = (x1 - x0) / parts;
		for (int i = 0; i < parts; i++) Add(out.still, piece::LOCK_FLOOR, f.Moved({x0 + (i + .5) * wide, 0, z}).Turned(Pi / 2), PLAIN, {half, wide / 5, 1});
	};
	floor(-LOCK_LONG / 2, -HEAD, 10.6, deep);
	floor(-HEAD, LOCK_SILL, 6.7, deep);
	floor(LOCK_SILL, HEAD, 6.7, sill);
	floor(HEAD, LOCK_LONG / 2, 10.6, sill);
	for (int i = 0; i < 3; i++) for (double top = sill - .05; top > deep; top -= 2) Add(out.still, piece::LOCK_WALL, f.Moved({LOCK_SILL + .02, (i - 1) * 4.4, top - 2}), stone, {1, 4.4 / 5, 1});
	/* The keeper lives on one side, and has a garden. */
	const double k = r.Chance(.5) ? 1 : -1, x = r.In(-14, 6);
	const Frame home = f.Moved({x, k * 12.0, p.ground - .02}).Turned(-k * Pi / 2);
	Add(out.still, piece::LOCK_HOUSE, home);
	out.marks.push_back({Mark::Kind::Smoke, home.At({-.70, 1.48, 5.15}), .12});
	out.marks.push_back({Mark::Kind::Lamp, home.At({2.2, 0, 2.3}), 5});
	for (double e : {-1.0, 1.0}) { Add(out.still, piece::FLOWERS, home.Moved({1.3, e * 4.3, 0})); Add(out.still, piece::BUSH, home.Moved({-.9, e * 4.9, 0}).Turned(e), PLAIN, {1, 1, 1}, .8); }
	Add(out.still, piece::POTS, home.Moved({2.35, 1.0, 0}));
	Add(out.still, piece::BENCH, f.Moved({x + 13, k * 9.9, p.ground - .02}).Turned(-k * Pi / 2));
	Add(out.still, piece::APPLE, home.Moved({-.4, 8.2, -.1}), PLAIN, {1, 1, 1}, .8);
	for (int i = 0; i < 7; i++) { const double px = -36 + i * 12 + r.Around(3), size = r.In(.8, 1.05), turn = r.In(0, 2 * Pi); const int pick = r.Below(4); Add(out.still, pick == 0 ? piece::POPLAR : pick == 1 ? piece::BIRCH : pick == 2 ? piece::HAZEL : piece::MEADOW, f.Moved({px, -k * 12.6, p.ground - .08}).Turned(turn), PLAIN, {1, 1, 1}, size); }
	return out;
}

void PoseLock(const LockArt &l, double lower, double upper, std::vector<Placement> &out)
{
	const LockPlan p = PlanOf(l);
	for (int g = 0; g < 2; g++) {
		const double open = std::clamp(g == 0 ? lower : upper, 0.0, 1.0), low = g == 0 ? -CANAL_DEEP : p.rise - CANAL_DEEP;
		for (double k : {-1.0, 1.0}) {
			const Frame leaf = p.f.Moved({g == 0 ? -LOCK_GATE_AT : LOCK_GATE_AT, k * HINGE_HALF, p.ground}).Turned(-k * (Pi / 2 - MITRE) * (1 - open));
			Add(out, k > 0 ? piece::LOCK_GATE_TOP : piece::LOCK_GATE_TOP_RIGHT, leaf);
			for (double top = p.ground - .45; top > low; top -= 2) Add(out, piece::LOCK_GATE, leaf.Moved({0, 0, top - 2 - p.ground}));
		}
		/* Lamps of the mast at this end: red, or green when a ship may come in. */
		const double k = g == 0 ? -1 : 1;
		const Frame mast = p.f.Moved({k * 51, k * 7.2, p.ground - .02}).Turned(k > 0 ? 0 : Pi);
		Add(out, piece::SIGNAL_LENS, mast.Moved({.14, 0, 2.82}), open < .99 ? Rgb(0xFF4A38) : Rgb(0x2B2422), {1, 1, 1}, 1.3);
		Add(out, piece::SIGNAL_LENS, mast.Moved({.14, 0, 2.42}), open < .99 ? Rgb(0x2B2422) : Rgb(0x4CFF9A), {1, 1, 1}, 1.3);
	}
}

std::array<WaterPatch, 8> LockWater(const LockArt &l, double level)
{
	const LockPlan p = PlanOf(l);
	const double in = level - p.f.o.z, half = LOCK_HALF + RECESS + .1, tip = LEAF_LONG * std::sin(MITRE), low = -LOCK_GATE_AT, high = LOCK_GATE_AT;
	auto patch = [&](double ax, double ay, double bx, double by, double cx, double cy, double dx, double dy, double z) { return WaterPatch{{p.f.At({ax, ay, z}), p.f.At({bx, by, z}), p.f.At({cx, cy, z}), p.f.At({dx, dy, z})}}; };
	const double end = LOCK_LONG / 2;
	return {{
		patch(low, -half, high, -half, high + tip, 0, low + tip, 0, in),
		patch(low + tip, 0, high + tip, 0, high, half, low, half, in),
		patch(-end, -CANAL_HALF - .3, -HEAD, -half, -HEAD, half, -end, CANAL_HALF + .3, 0),
		patch(-HEAD, -half, low, -half, low + tip, 0, -HEAD, 0, 0),
		patch(-HEAD, 0, low + tip, 0, low, half, -HEAD, half, 0),
		patch(high, -half, HEAD, -half, HEAD, 0, high + tip, 0, p.rise),
		patch(high + tip, 0, HEAD, 0, HEAD, half, high, half, p.rise),
		patch(HEAD, -half, end, -CANAL_HALF - .3, end, CANAL_HALF + .3, HEAD, half, p.rise),
	}};
}

/* ---- Aqueducts. ---- */

BridgeLook BuildAqueduct(const AqueductArt &a)
{
	BridgeLook out;
	using Style = AqueductArt::Style;
	const double length = a.to - a.from;
	if (length < 4) return out;
	const Style style = a.style == Style::End ? Style::Stone : a.style;
	const double span = style == Style::Stone ? 16 : style == Style::Iron ? 20 : style == Style::Steel ? 40 : 25;
	constexpr int SIDES[] = {piece::AQUEDUCT_STONE, piece::AQUEDUCT_IRON, piece::AQUEDUCT_STEEL, piece::AQUEDUCT_CONCRETE};
	const V3 paint = style == Style::Iron ? Rgb(0x4F8F86) : style == Style::Steel ? Rgb(0x5B7FA6) : Rgb(0xE4DCCB);
	const int piece = SIDES[static_cast<int>(style)];
	/* The trough. */
	const int parts = std::max(1, static_cast<int>(std::lround(length / 4)));
	const double step = length / parts;
	for (int i = 0; i < parts; i++) {
		const double s0 = a.from + i * step, s1 = s0 + step;
		for (double k : {-1.0, 1.0}) {
			const Frame f = Bank(a.along, s0, s1, AQUEDUCT_HALF, k);
			Add(out.still, piece, f, style == Style::Stone ? PLAIN : paint, {1, Len(a.along(s1).At({0, k * AQUEDUCT_HALF, 0}) - a.along(s0).At({0, k * AQUEDUCT_HALF, 0})) / 4, 1});
			if (i % 8 == 4) { const Frame lamp = Upright(f).Moved({-.75, 0, .55}); Add(out.still, piece::PLATFORM_LAMP, lamp, Rgb(0x2F6B5E)); out.marks.push_back({Mark::Kind::Lamp, lamp.At({0, 0, 3.2}), 8}); }
		}
		const Frame f = Bank(a.along, s0, s1, 0, -1);
		Add(out.still, piece::AQUEDUCT_FLOOR, f, paint, {10.3, step / 4 * 1.004, 1});
	}
	/* What carries it. A pillar that is in the way moves to a free place, and then no arch leans on it. */
	const int spans = std::max(1, static_cast<int>(std::ceil(length / span - .1)));
	const double each = length / spans;
	std::vector<bool> own(spans + 1, true);
	for (int i = 0; i <= spans; i++) {
		double s = a.from + i * each;
		const bool end = i == 0 || i == spans;
		if (!end && a.free && !a.free(s)) {
			own[i] = false;
			bool found = false;
			for (double d = 1; d < each * .5 && !found; d += 1) for (double e : {-1.0, 1.0}) if (!found && a.free(s + e * d)) { s += e * d; found = true; }
			if (!found) continue;
		}
		const Frame f = Upright(a.along(s)).Turned(-Pi / 2); // x across, y along.
		const double ground = std::min({a.ground(f.o.x, f.o.y), a.ground(f.At({11, 0, 0}).x, f.At({11, 0, 0}).y), a.ground(f.At({-11, 0, 0}).x, f.At({-11, 0, 0}).y)}) - 1 - f.o.z;
		if (end) {
			/* A wall of stone holds the land at the end. */
			const double k = i == 0 ? -1 : 1;
			const Frame w = f.Turned(k > 0 ? -Pi / 2 : Pi / 2);
			for (int j = 0; j < 5; j++) for (double top = -AQUEDUCT_DEEP + 1.0; top > ground; top -= 2) Add(out.still, piece::LOCK_WALL, w.Moved({-.3, (j - 2) * 4.7, top - 2}), Rgb(0xDCCDB0), {1, 4.7 / 5, 1});
			for (double e : {-1.0, 1.0}) Add(out.still, piece::AQUEDUCT_END, f.Moved({e * (AQUEDUCT_HALF + .25), k * .4, .55}).Turned(e > 0 ? 0 : Pi));
			continue;
		}
		out.pillars.push_back(s);
		double top = -AQUEDUCT_DEEP;
		int head = piece::AQUEDUCT_PIER_CAP, part = piece::AQUEDUCT_PIER;
		double cap = .60, tall = 3;
		if (style == Style::Iron || style == Style::Steel) { head = piece::AQUEDUCT_COLUMNS_HEAD; part = piece::AQUEDUCT_COLUMNS; tall = 4; }
		if (style == Style::Concrete) { head = piece::AQUEDUCT_SHAFT_HEAD; part = piece::AQUEDUCT_SHAFT; cap = 1.8; }
		if (style == Style::Stone && own[i]) top -= 6.1;
		if (style == Style::Iron && own[i]) top -= 5.4;
		if (top <= ground) continue;
		Add(out.still, head, f.Moved({0, 0, top}), style == Style::Stone ? PLAIN : paint);
		for (double z = top - cap; z > ground; z -= tall) Add(out.still, part, f.Moved({0, 0, z - tall}), style == Style::Stone ? PLAIN : paint);
	}
	if (style == Style::Stone || style == Style::Iron) for (int i = 0; i < spans; i++) {
		if (!own[i] || !own[i + 1]) continue;
		Frame f = Bank(a.along, a.from + i * each, a.from + (i + 1) * each, 0, -1);
		f = f.Moved({0, 0, -AQUEDUCT_DEEP});
		if (style == Style::Stone) Add(out.still, piece::AQUEDUCT_ARCH, f, PLAIN, {1, each / 16, 1});
		else for (int j = -2; j <= 2; j++) Add(out.still, piece::AQUEDUCT_RIB, f.Moved({j * 5.45, 0, 0}), paint, {1, each / 20, 1});
	}
	out.stone = style == Style::Stone;
	return out;
}

/* ---- Samples. ---- */

namespace {

const Paint LAND = Made(Surface::Plain, 0x86A552, .95), WATER = Made(Surface::Glass, 0x35737A, .06);

/** Land with holes where `height` is below -900. */
void DrawLand(Shape &body, const SafeFunction<double(double, double)> &height, double x0, double x1, double y0, double y1, double cell)
{
	Random r(3);
	for (double x = x0; x < x1 - .01; x += cell) for (double y = y0; y < y1 - .01; y += cell) {
		const V3 p[] = {{x, y, height(x, y)}, {x + cell, y, height(x + cell, y)}, {x + cell, y + cell, height(x + cell, y + cell)}, {x, y + cell, height(x, y + cell)}};
		const double shade = r.In(.94, 1.04);
		if (std::min({p[0].z, p[1].z, p[2].z, p[3].z}) > -900) body.Quad(p[0], p[1], p[2], p[3], LAND.Times(shade));
	}
}
double Smooth(double t) { t = std::clamp(t, 0.0, 1.0); return t * t * (3 - 2 * t); }

std::vector<Placement> SampleLock(Shape &body)
{
	std::vector<Placement> out;
	constexpr double RISE = 4;
	auto line = [](double z) { return [z](double s) { Frame f; f.o = {0, s, z}; f.x = {0, 1, 0}; f.y = {-1, 0, 0}; return f; }; };
	auto land = [](double x, double y) {
		const double d = std::abs(x), side = 3 * Smooth((d - 30) / 60);
		if (d < (y > -52.4 && y < 52.4 ? 7.4 : y > -55.01 ? 9.9 : y > -74 ? 10.9 : 9.9)) return -1000.0;
		if (y < -54.9) return std::max(.55, .55 + RISE + (y + 55) / 3) + side;
		return .55 + RISE + side;
	};
	/* The cells end where the lock does. */
	for (double k : {-1.0, 1.0}) { DrawLand(body, [&](double x, double y) { return land(x, y >= -55.01 ? -55.02 : y); }, k > 0 ? 10 : -80, k > 0 ? 80 : -10, -135, -55, .5); DrawLand(body, [&](double x, double y) { return land(x, std::max(y, -54.0)); }, k > 0 ? 7.5 : -80, k > 0 ? 80 : -7.5, -55, 140, .5); }
	LockArt l;
	l.middle.o = {0, 0, 0}; l.middle.x = {0, 1, 0}; l.middle.y = {-1, 0, 0};
	l.after = RISE; l.seed = 4;
	for (int i = 0; i < 2; i++) {
		CanalArt c;
		c.along = line(i * RISE); c.from = i == 0 ? -135 : 55; c.to = i == 0 ? -LockReach(l, false) : 140; c.seed = 11 + i;
		c.ground = land;
		for (const Placement &p : BuildCanal(c).still) out.push_back(p);
		const double end = i == 0 ? -55 : c.to;
		body.Quad({-10.2, c.from, i * RISE}, {10.2, c.from, i * RISE}, {10.2, end, i * RISE}, {-10.2, end, i * RISE}, WATER);
	}
	for (const Placement &p : BuildLock(l).still) out.push_back(p);
	PoseLock(l, 1, 0, out);
	for (const WaterPatch &w : LockWater(l, 0)) body.Quad(w.corner[0], w.corner[1], w.corner[2], w.corner[3], WATER);
	return out;
}

} // namespace

std::vector<Placement> SampleCanal(int look, Shape &body)
{
	if (look <= 0) return SampleLock(body);
	std::vector<Placement> out;
	const double from = -50, to = look == 3 ? 70 : 50;
	/* A river in a valley, and a canal that crosses it. The canal goes along y. */
	auto line = [](double s) { Frame f; f.o = {0, s, 0}; f.x = {0, 1, 0}; f.y = {-1, 0, 0}; return f; };
	auto valley = [=](double x, double y) { const double m = (from + to) / 2 + 9 * std::sin(x * .03), d = std::abs(y - m), half = (to - from) / 2; return .5 - 24 * (1 - Smooth((d - 14) / (half - 12))) + .5 * std::sin(x * .13) * std::sin(y * .11); };
	auto land = [=](double x, double y) { if (std::abs(x) < 9.9 && (y < from - .1 || y > to + .1)) return -1000.0; const double v = valley(x, y); if (std::abs(x) < 9.9 || (std::abs(x) < 12.1 && y > from + 1 && y < to - 1)) return std::min(v, -4.5); return std::abs(x) < 14 && v > -.5 ? std::min(.55, v + 2) : v; };
	DrawLand(body, land, -130, 90, -130, 130, 2);
	body.Quad({-130, -80, -22.2}, {90, -80, -22.2}, {90, 80, -22.2}, {-130, 80, -22.2}, WATER);
	for (int i = 0; i < 2; i++) {
		CanalArt c;
		c.along = line; c.from = i == 0 ? -130 : to; c.to = i == 0 ? from : 130; c.seed = 21 + i; c.ground = land;
		for (const Placement &p : BuildCanal(c).still) out.push_back(p);
	}
	body.Quad({-10.05, -130, 0}, {10.05, -130, 0}, {10.05, 130, 0}, {-10.05, 130, 0}, WATER);
	AqueductArt a;
	a.style = static_cast<AqueductArt::Style>(std::min(look, 4) - 1);
	a.along = line; a.from = from; a.to = to; a.ground = land;
	for (const Placement &p : BuildAqueduct(a).still) out.push_back(p);
	Random r(8);
	constexpr int WHAT[] = {piece::OAK, piece::BIRCH, piece::HAZEL, piece::WILLOW, piece::SPRUCE, piece::ROCKS};
	for (int i = 0; i < 120; i++) { const double x = r.In(-125, 85), y = r.In(-125, 125), size = r.In(.8, 1.2); const int pick = r.Below(6); if (std::abs(x) < 20 || land(x, y) < -21.8) continue; Frame f; f.o = {x, y, land(x, y) - .1}; Add(out, WHAT[pick], f.Turned(x), PLAIN, {1, 1, 1}, size); }
	return out;
}

} // namespace rv::art
