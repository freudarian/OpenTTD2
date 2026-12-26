// Riverfold: rules for signals, depots, level crossings and bridges.
#include "rvart/line.h"
#include "rvart/train.h"
#include <algorithm>

namespace rv::art {

namespace {

constexpr V3 PLAIN{1, 1, 1};
const V3 RED = Rgb(0xFF4A38), GREEN = Rgb(0x4CFF9A), OFF = Rgb(0x2B2422);

void Add(std::vector<Placement> &out, int piece, const Frame &f, V3 tint = PLAIN, V3 stretch = {1, 1, 1}, double scale = 1) { out.push_back({piece, f, scale, tint, stretch}); }

/** Side of a line: x outwards, y from left to right seen from outside, between two places. */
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

} // namespace

/* ---- Signals. ---- */

namespace {

struct Arm { int piece; double z; };
std::vector<Arm> ArmsOf(const SignalArt &s)
{
	using Kind = SignalArt::Kind;
	const double top = s.hanging ? 2.55 : 6.05;
	switch (s.kind) {
		case Kind::Block: return {{piece::SIGNAL_ARM_BLOCK, top}};
		case Kind::Entrance: return {{piece::SIGNAL_ARM_ENTRANCE, top}};
		case Kind::Exit: return {{piece::SIGNAL_ARM_EXIT, top}};
		case Kind::Combined: return {{piece::SIGNAL_ARM_EXIT, top}, {piece::SIGNAL_ARM_ENTRANCE, top - 1.10}};
		default: return {{piece::SIGNAL_ARM_PATH, top}};
	}
}
constexpr double HEAD_HIGH = 4.6, HEAD_LOW = 1.6;

} // namespace

void PoseSignal(const SignalArt &s, const Frame &f, std::vector<Placement> &out)
{
	const bool clear = s.clear >= .5;
	if (s.look == SignalArt::Look::Arms) {
		Add(out, s.hanging ? piece::SIGNAL_POST_LOW : piece::SIGNAL_POST, f);
		for (const Arm &arm : ArmsOf(s)) {
			Add(out, piece::SIGNAL_LAMP, f.Moved({0, 0, arm.z}), clear ? GREEN : RED);
			/* Up is free. The arm hangs down a little when it is worn, never when it is new. */
			Add(out, arm.piece, f.Moved({.16, 0, arm.z}).Rolled(std::clamp(s.clear, -.05, 1.05) * Pi / 4));
		}
	} else {
		const double z = s.hanging ? HEAD_LOW : HEAD_HIGH;
		Add(out, s.hanging ? piece::SIGNAL_MAST_LOW : piece::SIGNAL_MAST, f);
		Add(out, piece::SIGNAL_HEAD, f.Moved({0, 0, z}));
		Add(out, piece::SIGNAL_LENS, f.Moved({.10, 0, z + .82}), clear ? GREEN : OFF);
		Add(out, piece::SIGNAL_LENS, f.Moved({.10, 0, z + .36}), clear ? OFF : RED);
		if (s.kind == SignalArt::Kind::Block || s.kind == SignalArt::Kind::Entrance || s.kind == SignalArt::Kind::Exit || s.kind == SignalArt::Kind::Combined)
			Add(out, piece::SIGNAL_PLATE, f.Moved({.10, 0, z - .42}), s.kind == SignalArt::Kind::Block ? Rgb(0xF4EAD2) : s.kind == SignalArt::Kind::Entrance ? Rgb(0xE8B93A) : s.kind == SignalArt::Kind::Exit ? Rgb(0xC8372D) : Rgb(0xE07B35));
	}
	if (s.kind == SignalArt::Kind::OneWay) Add(out, piece::SIGNAL_ARROW, f.Moved({.12, 0, s.look == SignalArt::Look::Lights ? (s.hanging ? HEAD_LOW : HEAD_HIGH) - .45 : s.hanging ? 1.5 : 3.4}));
}

std::vector<SignalLight> LightsOf(const SignalArt &s)
{
	const V3 colour = s.clear >= .5 ? GREEN : RED;
	std::vector<SignalLight> out;
	if (s.look == SignalArt::Look::Lights) out.push_back({{.25, 0, (s.hanging ? HEAD_LOW : HEAD_HIGH) + (s.clear >= .5 ? .82 : .36)}, colour});
	else for (const Arm &arm : ArmsOf(s)) out.push_back({{.25, -.27, arm.z}, colour});
	return out;
}

std::vector<Placement> BuildGantry(V3 a, V3 b)
{
	std::vector<Placement> out;
	const V3 d{b.x - a.x, b.y - a.y, 0};
	const double length = Len(d), top = std::max(a.z, b.z) + GANTRY_HIGH;
	Frame f;
	f.y = Norm(d);
	f.x = Cross(f.y, f.z);
	for (const V3 &p : {a, b}) { Frame leg = f; leg.o = p; Add(out, piece::GANTRY_LEG, leg, PLAIN, {1, 1, (top - p.z) / GANTRY_HIGH}); }
	const int bays = std::max(1, static_cast<int>(std::lround(length / 2)));
	for (int i = 0; i < bays; i++) { Frame bay = f; bay.o = V3{a.x, a.y, top} + f.y * ((i + .5) * length / bays); Add(out, piece::GANTRY, bay, PLAIN, {1, length / bays / 2, 1}); }
	return out;
}

/* ---- Depots. ---- */

namespace {

constexpr double DEPOT_WALL = 2 * STOREY, DEPOT_RISE = 2.35, DEPOT_DOOR = 2.05;
V3 BricksOf(uint64_t seed)
{
	Random r(seed * 2 + 3);
	constexpr uint32_t ALL[] = {0xC4694A, 0xCB7A55, 0xD8A878, 0xB55A44};
	return Rgb(ALL[r.Below(4)]);
}

} // namespace

WorksLook BuildDepot(const DepotArt &d, const Frame &f)
{
	WorksLook out;
	Random r(d.seed * 2 + 17);
	const V3 wall = BricksOf(d.seed);
	const int tracks = std::clamp(d.tracks, 1, 6), bays = std::max(2, static_cast<int>(std::lround(d.length / BAY_WIDE)));
	const double wide = d.length / bays, half = DEPOT_TRACK / 2, right = -half, left = (tracks - 1) * DEPOT_TRACK + half;
	auto lamp = [&](V3 at, double reach) { out.marks.push_back({Mark::Kind::Lamp, f.At(at), reach}); };
	/* The long walls. */
	for (int k = 0; k < 2; k++) {
		const Frame side = k == 0 ? f.Moved({-d.length / 2, left, 0}).Turned(Pi / 2) : f.Moved({-d.length / 2, right, 0}).Turned(-Pi / 2);
		for (int i = 0; i < bays; i++) {
			const Frame bay = side.Moved({0, (i + .5 - bays / 2.0) * wide, 0});
			const bool door = i == (k == 0 ? bays - 2 : 1);
			Add(out.still, piece::WORKS_FOOT, bay, PLAIN, {1, wide / BAY_WIDE, 1});
			if (door) { Add(out.still, piece::BRICK_DOOR, bay, wall, {1, wide / BAY_WIDE, 1}); Add(out.still, piece::BRICK_WINDOW, bay.Moved({0, 0, STOREY}), wall, {1, wide / BAY_WIDE, 1}); Add(out.still, piece::WALL_LAMP, bay.Moved({.1, .45, 2.0})); out.marks.push_back({Mark::Kind::Lamp, bay.At({.8, .45, 2.0}), 6}); }
			else Add(out.still, piece::BRICK_TALL, bay, wall, {1, wide / BAY_WIDE, 1});
			Add(out.still, piece::CORNICE, bay.Moved({0, 0, DEPOT_WALL}), wall, {1, wide / BAY_WIDE, 1});
		}
		const int things[] = {piece::BARREL, piece::CRATES, piece::BENCH, piece::LOGS};
		for (int i = 0; i < bays; i++) { const int pick = r.Below(7); if (pick < 4 && i != (k == 0 ? bays - 2 : 1)) Add(out.still, things[pick], side.Moved({pick == 2 ? .6 : 1.0, (i + .5 - bays / 2.0) * wide, 0})); }
	}
	for (int t = 0; t < tracks; t++) {
		const double y = t * DEPOT_TRACK;
		Add(out.still, piece::DEPOT_FRONT, f.Moved({0, y, 0}), wall);
		Add(out.still, piece::DEPOT_SIGN, f.Moved({.04, y, 5.62}), d.company);
		Add(out.still, piece::WALL_LAMP, f.Moved({.10, y - half + .42, 4.0}), PLAIN, {1, 1, 1}, 1.3);
		lamp({.9, y - half + .42, 4.0}, 9);
		/* Back. */
		const Frame back = f.Moved({-d.length, y, 0}).Turned(Pi);
		for (int i = 0; i < 2; i++) { const Frame bay = back.Moved({0, (i - .5) * half, 0}); Add(out.still, piece::WORKS_FOOT, bay, PLAIN, {1, half / BAY_WIDE, 1}); Add(out.still, piece::BRICK_TALL, bay, wall, {1, half / BAY_WIDE, 1}); }
		Add(out.still, piece::BRICK_GABLE_SMALL, back.Moved({0, 0, DEPOT_WALL}), wall, {1, DEPOT_TRACK / SPAN_SMALL, DEPOT_RISE / (SPAN_SMALL / 2 * WORKS_PITCH)});
		/* Roof, with openings for the smoke. */
		const Frame ridge = f.Moved({-d.length / 2, y, DEPOT_WALL}).Turned(Pi / 2);
		const double length = d.length - .30, part = length / bays;
		for (int i = 0; i < bays; i++) Add(out.still, piece::WORKS_ROOF + static_cast<int>(Cover::Slate), ridge.Moved({0, (i + .5 - bays / 2.0) * part, 0}), PLAIN, {DEPOT_TRACK / SPAN_SMALL, part / BAY_WIDE, DEPOT_RISE / (SPAN_SMALL / 2 * WORKS_PITCH)});
		const int vents = bays - 2;
		for (int i = 0; i < vents; i++) Add(out.still, piece::MONITOR, ridge.Moved({0, (i + .5 - vents / 2.0) * part, DEPOT_RISE + .1}), PLAIN, {.8, part / BAY_WIDE, 1});
		if (vents > 0) for (int e : {0, 1}) Add(out.still, piece::MONITOR_END, ridge.Turned(e * Pi).Moved({0, vents * part / 2, DEPOT_RISE + .1}), PLAIN, {.8, 1, 1});
		out.marks.push_back({Mark::Kind::Smoke, f.At({-d.length / 2, y, DEPOT_WALL + DEPOT_RISE + 1.7}), .4});
		for (double x : {.25, .75}) lamp({-d.length * x, y, 5.6}, 10);
	}
	for (int side = 0; side < 4; side++) {
		const bool front = side == 0 || side == 3;
		const V3 at{front ? 0 : -d.length, side < 2 ? left : right, 0};
		for (int floor = 0; floor < 2; floor++) Add(out.still, piece::BRICK_CORNER, f.Moved(at + V3{0, 0, floor * STOREY}).Turned(side * Pi / 2), wall);
	}
	/* Water and coal for the engines. */
	const Frame tower = f.Moved({-d.length + 3.2, left + 4.6, 0}).Turned(-Pi / 2);
	Add(out.still, piece::WATER_TOWER, tower, wall);
	Add(out.still, piece::WATER_CRANE, f.Moved({6.5, right + .45, 0}).Turned(Pi / 2), d.company);
	return out;
}

void PoseDoors(const DepotArt &, const Frame &f, int track, double open, std::vector<Placement> &out)
{
	const double turn = std::clamp(open, 0.0, 1.0) * Pi * .55, y = track * DEPOT_TRACK;
	/* Each leaf runs along y from its hinge. */
	Add(out, piece::DEPOT_DOOR, f.Moved({.02, y - DEPOT_DOOR, 0}).Turned(-turn), Rgb(0x3E6B5C));
	Add(out, piece::DEPOT_DOOR, f.Moved({.02, y + DEPOT_DOOR, 0}).Turned(Pi + turn), Rgb(0x3E6B5C));
}

/* ---- Level crossings. ---- */

namespace {

constexpr double GATE_SIDE = 6.95, GATE_ROOM = 3.5;

/** Foot of the post for the arm on a side of the road, k = 1 for left, before or behind the track. Its y points to the middle of the road. */
Frame GateOf(const CrossingArt &c, double way, double k)
{
	const double s = std::sin(c.angle), t = std::cos(c.angle);
	/* Free of the track along the whole arm. Distances across the track are x * s - y * t. */
	double far = 0;
	for (double y : c.tracks) far = std::max(far, way * y);
	const double x = (GATE_ROOM + far + std::max(0.0, way * k * GATE_SIDE * t)) / s;
	Frame f = Upright(c.road(way * x)).Moved({0, k * GATE_SIDE, 0});
	return k > 0 ? f.Turned(Pi) : f;
}

} // namespace

std::vector<Placement> BuildCrossing(const CrossingArt &c)
{
	std::vector<Placement> out;
	for (double y : c.tracks) {
		/* At a slant, the planks of a track start and end where the road is wide enough for all of them. */
		const double s = std::sin(c.angle), t = std::cos(c.angle), half = std::max(1.0, 4 / s - 1.42 * std::abs(t) / s);
		const int count = std::max(2, static_cast<int>(std::lround(2 * half)));
		for (int i = 0; i < count; i++) {
			const double v = (i + .5 - count / 2.0) * 2 * half / count, x = y / s + v * t, side = v * s;
			Frame f = c.road(x).Moved({0, side, 0}).Turned(c.angle);
			Add(out, piece::CROSS_PLANKS, f, PLAIN, {2 * half / count, 1, 1});
		}
	}
	for (double way : {1.0, -1.0}) for (double k : {1.0, -1.0}) {
		const Frame f = GateOf(c, way, k);
		Add(out, piece::GATE_POST, f);
		/* Signs only stand on the right side of the road, before the arm, and look at the traffic. */
		const bool right = way * k > 0;
		if (!right) continue;
		const Frame look = Upright(f).Moved({k > 0 ? -way * .9 : way * .9, -.1, 0});
		Add(out, piece::CROSS_SIGN, look.Turned((k > 0 ? -way : way) > 0 ? 0 : Pi));
	}
	return out;
}

void PoseCrossing(const CrossingArt &c, double closed, double time, std::vector<Placement> &out)
{
	const double shut = std::clamp(closed, 0.0, 1.0);
	for (double way : {1.0, -1.0}) for (double k : {1.0, -1.0}) {
		const Frame f = GateOf(c, way, k);
		Add(out, piece::GATE_ARM, f.Moved({0, 0, 1.12}).Rolled((1 - shut) * Pi * .47));
	}
	const bool on = closed > .01, first = std::fmod(time, 1.0) < .5;
	for (double way : {1.0, -1.0}) {
		const double k = way;
		const Frame f = GateOf(c, way, k), look = Upright(f).Moved({k > 0 ? -way * .9 : way * .9, -.1, 0}).Turned((k > 0 ? -way : way) > 0 ? 0 : Pi);
		for (double y : {-.36, .36}) for (double back : {0.0, 1.0}) Add(out, piece::SIGNAL_LENS, look.Turned(back * Pi).Moved({.12, y, 2.35}), on && (y > 0) == first ? RED : OFF);
	}
}

/* ---- Bridges. ---- */

BridgeLook BuildBridge(const BridgeArt &b)
{
	BridgeLook out;
	const double length = b.to - b.from, half = BridgeHalf(b.road), sink = b.road ? 0 : -.10;
	if (length < 1) return out;
	auto ground = [&](V3 p) { return b.ground ? b.ground(p.x, p.y) : -1e9; };
	auto free = [&](double s) { return !b.free || b.free(s); };
	/** Place on a side of the line, k = 1 for left. */
	auto on = [&](double s, double k) { const Frame f = Upright(b.along(s)); return f.At({0, k * half, sink}); };
	auto side = [&](double s0, double s1, double k) { return k > 0 ? Side(on(s1, k), on(s0, k)) : Side(on(s0, k), on(s1, k)); };

	/* Arches only where the line bends and climbs gently, and where nothing is in the way of their pillars. */
	const int spans = std::max(1, static_cast<int>(std::lround(length / ARCH_SPAN)));
	const double span = length / spans;
	double bend = 0, climb = 0, high = 0;
	bool clear = true;
	for (int i = 0; i <= spans; i++) {
		const double s = b.from + i * span;
		const Frame f = b.along(s), g = b.along(std::min(b.to, s + span));
		if (i < spans) {
			const V3 u = Norm({f.x.x, f.x.y, 0}), v = Norm({g.x.x, g.x.y, 0});
			bend = std::max(bend, std::acos(std::clamp(Dot(u, v), -1.0, 1.0)) / span);
			climb = std::max(climb, std::abs(g.o.z - f.o.z) / span);
		}
		if (i > 0 && i < spans) clear &= free(s);
		high = std::max(high, f.o.z - ground(f.o));
	}
	const bool fits = bend < (b.road ? 1 / 70.0 : 1 / 85.0) && climb < .045 && span > ARCH_SPAN * .72 && span < ARCH_SPAN * 1.3;
	out.stone = b.style == BridgeArt::Style::Stone ? fits : b.style == BridgeArt::Style::Best && fits && clear && high > 4;

	const int across = b.road ? 6 : 2;
	const double part = 2 * half / across / PIER_WIDE;
	/** A pillar of stone below the line, up to a height below it. */
	auto pillar = [&](double s, double top, double narrow, bool cap, double back = 0) {
		const Frame f = Upright(b.along(s)).Moved({back, 0, 0});
		double low = 1e9;
		for (double k : {-1.0, 0.0, 1.0}) low = std::min(low, ground(f.At({0, k * half, 0})));
		if (low < -1e8) low = f.o.z - 12;
		const double tall = f.o.z + top - low + 1.5;
		if (tall < 1.7) return;
		const int parts = std::max(1, static_cast<int>(std::lround(tall / PIER_TALL)));
		const double wide = 2 * half * narrow / across;
		for (int k = 0; k < across; k++) {
			const Frame at = f.Turned(Pi / 2).Moved({(k + .5 - across / 2.0) * wide, 0, 0}); // Here x lies across the line.
			for (int i = 0; i < parts; i++) Add(out.still, piece::PIER, at.Moved({0, 0, top - (i + 1) * tall / parts}), PLAIN, {wide / PIER_WIDE, 1, tall / parts / PIER_TALL});
			if (cap) Add(out.still, piece::PIER_CAP, at.Moved({0, 0, top}), PLAIN, {wide / PIER_WIDE, 1, 1});
		}
		out.pillars.push_back(s);
	};
	auto post = [&](double s, bool lamp) {
		for (double k : {1.0, -1.0}) {
			const V3 p = on(s, k);
			Frame f = Upright(b.along(s));
			f = f.Turned(k > 0 ? Pi / 2 : -Pi / 2);
			f.o = p;
			Add(out.still, piece::PARAPET_POST, f);
			if (lamp) { Add(out.still, piece::PARAPET_LAMP, f.Moved({-.17, 0, 1.38})); out.marks.push_back({Mark::Kind::Lamp, f.At({-.3, 0, 3.2}), 12}); }
		}
	};

	if (out.stone) {
		for (int i = 0; i < spans; i++) {
			const double s0 = b.from + i * span, s1 = s0 + span;
			for (double k : {1.0, -1.0}) {
				const Frame f = side(s0, s1, k);
				const double chord = Len(on(s1, k) - on(s0, k));
				Add(out.still, piece::ARCH, f, PLAIN, {1, chord / ARCH_SPAN, 1});
			}
			const V3 a = b.along(s0).o, c = b.along(s1).o;
			const Frame mid = Side(a + V3{0, 0, sink}, c + V3{0, 0, sink});
			for (int k = 0; k < across; k++) Add(out.still, piece::ARCH_VAULT, mid.Moved({(k + .5 - across / 2.0) * 2 * (half - .25) / across, 0, 0}), PLAIN, {part * (half - .25) / half, Len(c - a) / ARCH_SPAN, 1});
			if (i > 0) pillar(s0, sink - ARCH_FOOT, 1, true);
		}
	} else {
		/* A pillar about every 22 m, moved aside where a road or a track runs below. */
		const int count = std::max(1, static_cast<int>(std::lround(length / 22)));
		for (int i = 1; i < count; i++) {
			for (double shift : {0.0, 3.0, -3.0, 6.0, -6.0, 9.0, -9.0}) {
				const double s = b.from + i * length / count + shift;
				if (s < b.from + 3 || s > b.to - 3 || !free(s) || (!out.pillars.empty() && s - out.pillars.back() < 6)) continue;
				pillar(s, sink - GIRDER_DEEP - .02, b.road ? .72 : .95, true);
				break;
			}
		}
	}
	/* Both ends rest on walls of stone. */
	std::vector<double> inner;
	std::swap(inner, out.pillars);
	for (double s : {b.from, b.to}) pillar(s, sink - (out.stone ? ARCH_FOOT : GIRDER_DEEP + .02), 1, true);
	/* Behind the arches at the ends, a wall closes the room below the line. */
	if (out.stone) { pillar(b.from, sink - .26, 1 - .4 / half, false, -.2); pillar(b.to, sink - .26, 1 - .4 / half, false, .2); }
	out.pillars = inner;

	const int floors = std::max(1, static_cast<int>(std::ceil(length / FLOOR_LONG)));
	for (int i = 0; i < floors; i++) {
		const double s0 = b.from + i * length / floors, s1 = s0 + length / floors;
		const V3 a = b.along(s0).o + V3{0, 0, sink}, c = b.along(s1).o + V3{0, 0, sink};
		/* On the outside of a bend it must be longer. */
		const double longest = std::max(Len(on(s1, 1) - on(s0, 1)), Len(on(s1, -1) - on(s0, -1)));
		Add(out.still, piece::BRIDGE_FLOOR, Side(a, c), PLAIN, {(half - .06) / 2.2, longest / FLOOR_LONG, out.stone ? .3 : 1});
		if (out.stone) continue;
		for (double k : {1.0, -1.0}) Add(out.still, piece::GIRDER, side(s0, s1, k), Rgb(0x4F7D70), {1, Len(on(s1, k) - on(s0, k)) / FLOOR_LONG, 1});
	}
	/* Walls or railings of 2 m, with posts above the pillars or at each end. */
	const int rails = std::max(1, static_cast<int>(std::lround(length / RAIL_LONG)));
	for (int i = 0; i < rails; i++) {
		const double s0 = b.from + i * length / rails, s1 = s0 + length / rails;
		for (double k : {1.0, -1.0}) {
			const Frame f = side(s0, s1, k);
			const double chord = Len(on(s1, k) - on(s0, k));
			Add(out.still, out.stone ? piece::PARAPET : piece::RAILING, f, out.stone ? PLAIN : Rgb(0x4F7D70), {1, chord / RAIL_LONG, 1});
			if (!out.stone && i > 0) { Frame p = Upright(f); p.o = on(s0, k); Add(out.still, piece::RAILING_POST, p, Rgb(0x4F7D70)); }
		}
	}
	post(b.from, b.road);
	post(b.to, b.road);
	if (out.stone) { for (int i = 1; i < spans; i++) post(b.from + i * span, b.road && i % 2 == 0); }
	else if (b.road) for (double s : out.pillars) post(s, true);
	return out;
}

/* ---- Samples. ---- */

namespace {

void DrawTrack(Shape &body, const std::function<Frame(double)> &line, double from, double to, bool bed)
{
	const Paint ballast = Made(Surface::Stone, 0x9C9182, .95), sleeper = Made(Surface::Wood, 0x6B5240, .9), steel = Made(Surface::Metal, 0x9A9590, .35);
	for (double s = from; s < to; s += 1) {
		const Frame a = line(s), b = line(std::min(to, s + 1.002));
		const double wide = bed ? 3.0 : 2.1, low = bed ? -.7 : -.12;
		const double y[] = {-wide, -2.1, 2.1, wide}, z[] = {low, -.12, -.12, low};
		for (int i = 0; i < 3; i++) if (bed || i == 1) body.Quad(a.At({0, y[i], z[i]}), b.At({0, y[i], z[i]}), b.At({0, y[i + 1], z[i + 1]}), a.At({0, y[i + 1], z[i + 1]}), ballast);
		for (double k : {-.75, .75}) body.Beam(a.At({0, k, .07}), b.At({0, k, .07}), a.y, .07, .16, steel, .012);
	}
	for (double s = from + .3; s < to; s += .65) { const Frame f = line(s); body.Beam(f.At({0, -1.3, -.08}), f.At({0, 1.3, -.08}), f.x, .26, .13, sleeper, .015); }
}

void DrawRoad(Shape &body, const std::function<Frame(double)> &line, double from, double to)
{
	const Paint road = Made(Surface::Stone, 0x8D867C, .95), pavement = Made(Surface::Stone, 0xCBB896, .92);
	for (double s = from; s < to; s += 1) {
		const Frame a = line(s), b = line(std::min(to, s + 1));
		body.Quad(a.At({0, -4, 0}), b.At({0, -4, 0}), b.At({0, 4, 0}), a.At({0, 4, 0}), road);
		for (double k : {-1.0, 1.0}) {
			const double p = k > 0 ? 4 : -6.4, q = k > 0 ? 6.4 : -4;
			body.Quad(a.At({0, p, .14}), b.At({0, p, .14}), b.At({0, q, .14}), a.At({0, q, .14}), pavement);
			const V3 e0 = a.At({0, k * 4, 0}), e1 = b.At({0, k * 4, 0}), up{0, 0, .14};
			if (k > 0) body.Quad(e0, e0 + up, e1 + up, e1, pavement); else body.Quad(e1, e1 + up, e0 + up, e0, pavement);
		}
	}
}

} // namespace

double SampleValley(double x, double y)
{
	const double d = y - 30 - 6 * std::sin(x * .05), edge = 1 / (1 + std::exp(-(std::abs(d) - 25) * .32));
	return -11.5 + 11 * edge + .4 * std::sin(x * .13) * std::sin(y * .11);
}

std::vector<Placement> SampleBridges(Shape &body)
{
	std::vector<Placement> out;
	/* A track in a bend, and a road that climbs. Both run along y. */
	constexpr double R = 130;
	auto track = [=](double s) { const double a = (s - 30) / R; Frame f; f.o = {-14 + R - R * std::cos(a), 30 + R * std::sin(a), .2}; f.x = {std::sin(a), std::cos(a), 0}; f.y = {-std::cos(a), std::sin(a), 0}; return f; };
	auto road = [=](double s) { Frame f; const double a = -.12 * std::sin((s - 30) * .03); f.o = {22 + 4 * std::cos((s - 30) * .03), s, .3 + (s - 30) * .03}; f.x = Norm({a, 1, .03}); f.y = Norm(Cross({0, 0, 1}, f.x)); f.z = Cross(f.x, f.y); return f; };
	DrawTrack(body, track, -28, 88, false);
	DrawRoad(body, road, -28, 88);
	for (int i = 0; i < 2; i++) {
		BridgeArt b;
		b.road = i == 1;
		b.along = i == 0 ? std::function<Frame(double)>(track) : std::function<Frame(double)>(road);
		b.from = -4; b.to = 64;
		b.style = i == 0 ? BridgeArt::Style::Best : BridgeArt::Style::Steel;
		b.ground = SampleValley;
		const BridgeLook look = BuildBridge(b);
		out.insert(out.end(), look.still.begin(), look.still.end());
	}
	auto put = [&](int piece, double x, double y, double scale) { Frame f; f.o = {x, y, SampleValley(x, y)}; Add(out, piece, f.Turned(x * 3 + y), PLAIN, {1, 1, 1}, scale); };
	Random r(9);
	for (int i = 0; i < 60; i++) { const double x = r.Around(56), y = r.In(-26, 86), size = r.In(.8, 1.2); const int pick = r.Below(6); if (std::abs(x - 24) < 11 || std::abs(x + 11) < 10) continue; constexpr int WHAT[] = {piece::OAK, piece::BIRCH, piece::HAZEL, piece::HAZEL, piece::ROCKS, piece::SPRUCE}; put(WHAT[pick], x, y, size); }
	std::vector<CarArt> train{{Car::Kestrel, Rgb(0xA8342E), {}, 0, false}, {Car::Coach, Rgb(0xA8342E), {}, 0, false}, {Car::Coach, Rgb(0xA8342E), {}, 0, false}};
	double head = 56;
	for (const CarArt &c : train) {
		const CarSize size = SizeOf(c.car);
		auto rail = [&](double s) { Frame f = track(s); f.o.z += .15; return f; };
		PoseCar(c, rail(head - size.length / 2 + size.pivot), rail(head - size.length / 2 - size.pivot), 1.3, out);
		head -= size.length;
	}
	std::erase_if(out, [](const Placement &p) { return p.piece < 0; });
	return out;
}

std::vector<Placement> SampleYard(Shape &body, double closed)
{
	std::vector<Placement> out;
	/* Tracks along y, at z = .55 above the land. The depot stands at the far end, with its doors to -y. */
	auto line = [](double x) { return [=](double s) { Frame f; f.o = {x, s, .55}; f.x = {0, 1, 0}; f.y = {-1, 0, 0}; return f; }; };
	DrawTrack(body, line(0), -28, 62, true);
	DrawTrack(body, line(DEPOT_TRACK), -28, 62, true);
	DepotArt depot;
	depot.tracks = 2;
	depot.seed = 4;
	Frame f;
	f.o = {0, 40, .55};
	f.x = {0, -1, 0}; f.y = {1, 0, 0};
	const WorksLook look = BuildDepot(depot, f);
	out = look.still;
	PoseDoors(depot, f, 0, 1, out);
	PoseDoors(depot, f, 1, .12, out);
	const CarArt engine{Car::Kestrel, Rgb(0x2F6B5E), {}, 0, false};
	Frame back = line(0)(47 - 3.9), front = line(0)(47 - 11.7);
	front.o.z += .15; back.o.z += .15;
	front.x = back.x = {0, -1, 0}; front.y = back.y = {1, 0, 0};
	PoseCar(engine, front, back, .4, out);
	/* Signals for trains that go to the depot, so they look to -y. */
	auto signal = [&](double x, double y, double z, SignalArt art) { Frame s; s.o = {x, y, z}; s.x = {0, -1, 0}; s.y = {1, 0, 0}; PoseSignal(art, s, out); };
	using Kind = SignalArt::Kind;
	using Look = SignalArt::Look;
	signal(DEPOT_TRACK + SIGNAL_BESIDE, 10, .1, {Kind::Path, Look::Arms, 1, false});
	signal(-SIGNAL_BESIDE, 10, .1, {Kind::Combined, Look::Arms, 0, false});
	signal(DEPOT_TRACK + SIGNAL_BESIDE, 20, .1, {Kind::OneWay, Look::Lights, 0, false});
	signal(-SIGNAL_BESIDE, 20, .1, {Kind::Block, Look::Lights, 1, false});
	for (const Placement &p : BuildGantry({-SIGNAL_BESIDE - .6, 27, .1}, {DEPOT_TRACK + SIGNAL_BESIDE + .6, 27, .1})) out.push_back(p);
	signal(1.4, 27, .1 + GANTRY_HIGH, {Kind::Block, Look::Arms, 0, true});
	signal(DEPOT_TRACK + 1.4, 27, .1 + GANTRY_HIGH, {Kind::Exit, Look::Arms, 1, true});
	/* The road crosses at a slant. */
	auto road = [](double s) { Frame g; g.o = {DEPOT_TRACK / 2 + s * std::cos(.25), -6 + s * std::sin(.25), .68 - .5 * std::clamp((std::abs(s) - 9) / 12, 0.0, 1.0)}; g.x = {std::cos(.25), std::sin(.25), 0}; g.y = {-std::sin(.25), std::cos(.25), 0}; return g; };
	DrawRoad(body, road, -60, 58);
	CrossingArt cross;
	cross.road = road;
	cross.angle = Pi / 2 - .25;
	cross.tracks = {-DEPOT_TRACK / 2, DEPOT_TRACK / 2};
	for (const Placement &p : BuildCrossing(cross)) out.push_back(p);
	PoseCrossing(cross, closed, .2, out);
	std::erase_if(out, [](const Placement &p) { return p.piece < 0; });
	return out;
}

} // namespace rv::art
