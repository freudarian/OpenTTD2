// Riverfold: rules for signals, depots, level crossings and bridges.
#include "rvart/leaf.h"
#include "rvart/line.h"
#include "rvart/local.h"
#include "rvart/harbour.h"
#include "rvart/train.h"
#include "rvart/way.h"
#include "rvart/adobe.h"
#include "rvart/safe.h"
#include <algorithm>
#include <map>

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
		{
			/* The shape tells the kind too, for who does not see the colour: a square, a diamond for the entrance, a narrow bar for the exit, and both together. */
			const Frame plate = f.Moved({.10, 0, z - .42});
			const V3 colour = s.kind == SignalArt::Kind::Block ? Rgb(0xF4EAD2) : s.kind == SignalArt::Kind::Entrance ? Rgb(0xE8B93A) : s.kind == SignalArt::Kind::Exit ? Rgb(0xC8372D) : Rgb(0xE07B35);
			if (s.kind == SignalArt::Kind::Entrance || s.kind == SignalArt::Kind::Combined) Add(out, piece::SIGNAL_PLATE, plate.Rolled(Pi / 4), colour);
			else Add(out, piece::SIGNAL_PLATE, plate, colour, {1, s.kind == SignalArt::Kind::Exit ? .5 : 1, 1});
			if (s.kind == SignalArt::Kind::Combined) Add(out, piece::SIGNAL_PLATE, plate.Moved({0, 0, -.45}), colour, {1, .5, 1});
		}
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

std::vector<Placement> BuildGantry(V3 a, V3 b) { return BuildGantry(a, b, std::max(a.z, b.z) + GANTRY_HIGH); }
std::vector<Placement> BuildGantry(V3 a, V3 b, double top)
{
	std::vector<Placement> out;
	const V3 d{b.x - a.x, b.y - a.y, 0};
	const double length = Len(d);
	Frame f;
	f.y = Norm(d);
	f.x = Cross(f.y, f.z);
	for (const V3 &p : {a, b}) { Frame leg = f; leg.o = p; Add(out, piece::GANTRY_LEG, leg, PLAIN, {1, 1, (top - p.z) / GANTRY_HIGH}); }
	const int bays = std::max(1, static_cast<int>(std::lround(length / 2)));
	for (int i = 0; i < bays; i++) { Frame bay = f; bay.o = V3{a.x, a.y, top} + f.y * ((i + .5) * length / bays); Add(out, piece::GANTRY, bay, PLAIN, {1, length / bays / 2, 1}); }
	return out;
}

std::vector<SignalBridge> BridgesOver(std::span<const SignalPlace> posts)
{
	constexpr double CELL = 16;
	auto key = [](double x, double y) { return std::pair{static_cast<int>(std::floor(x / CELL)), static_cast<int>(std::floor(y / CELL))}; };
	std::map<std::pair<int, int>, std::vector<size_t>> cells;
	for (size_t i = 0; i < posts.size(); i++) cells[key(posts[i].track.x, posts[i].track.y)].push_back(i);
	std::vector<bool> used(posts.size());
	std::vector<SignalBridge> out;
	for (size_t i = 0; i < posts.size(); i++) {
		if (used[i]) continue;
		const V3 way = Norm(V3{posts[i].way.x, posts[i].way.y, 0}), across{-way.y, way.x, 0};
		auto beside = [&](size_t k) { return Dot(posts[k].track - posts[i].track, across); };
		std::vector<size_t> all{i}; // The first one says where the bridge stands.
		used[i] = true;
		for (size_t n = 0; n < all.size() && all.size() < 24; n++) {
			const auto [cx, cy] = key(posts[all[n]].track.x, posts[all[n]].track.y);
			for (int x = cx - 1; x <= cx + 1; x++) for (int y = cy - 1; y <= cy + 1; y++) {
				const auto it = cells.find({x, y});
				if (it == cells.end()) continue;
				for (size_t k : it->second) {
					if (used[k] || std::abs(Dot(posts[k].way, way)) < .985 || std::abs(posts[k].track.z - posts[i].track.z) > .7) continue;
					if (std::abs(Dot(posts[k].track - posts[i].track, way)) > 4 || std::abs(beside(k) - beside(all[n])) > BRIDGE_GAP) continue;
					used[k] = true;
					all.push_back(k);
				}
			}
		}
		double low = 0, high = 0;
		for (size_t k : all) { low = std::min(low, beside(k)); high = std::max(high, beside(k)); }
		if (high - low < 3) { for (size_t k : all) if (k != i) used[k] = false; continue; } // One track with a signal for each direction.
		SignalBridge b;
		std::sort(all.begin(), all.end());
		double along = 0;
		for (size_t k : all) { along += Dot(posts[k].track - posts[i].track, way) / static_cast<double>(all.size()); b.ids.push_back(posts[k].id); }
		b.a = posts[i].track + way * along + across * (low - BRIDGE_LEG);
		b.b = posts[i].track + way * along + across * (high + BRIDGE_LEG);
		out.push_back(std::move(b));
	}
	return out;
}

Frame OnBridge(const SignalBridge &b, const SignalPlace &p, double side)
{
	const V3 d = Norm(V3{b.b.x - b.a.x, b.b.y - b.a.y, 0});
	const V3 way = Norm(V3{p.way.x, p.way.y, 0});
	Frame f;
	f.x = way * -1.0;
	f.y = Cross(f.z, f.x);
	f.o = V3{b.a.x, b.a.y, std::max(b.a.z, b.b.z) + GANTRY_HIGH} + d * Dot(p.track - b.a, d) + f.y * side;
	return f;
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

DepotLook DepotLookOf(int year, Clime clime, bool dry, uint64_t seed)
{
	Random r(seed * 2 + 811);
	const int modern = 1972 + r.Below(16), bricks = 1912 + r.Below(24);
	if (clime == Clime::Toy) return DepotLook::Toy;
	if (year >= modern + (clime == Clime::Mild ? 0 : 12)) return DepotLook::Steel;
	if (clime == Clime::Cold) return DepotLook::Log;
	if (clime == Clime::Hot) return dry ? DepotLook::Clay : DepotLook::Hut;
	return year < bricks ? DepotLook::Timber : DepotLook::Brick;
}

DepotColours ColoursOf(DepotLook look, Clime clime, bool dry, uint64_t seed)
{
	Random r(seed * 2 + 3);
	auto pick = [&](std::initializer_list<uint32_t> all) { return Rgb(all.begin()[r.Below(static_cast<int>(all.size()))]); };
	switch (look) {
		case DepotLook::Timber: { const V3 wall = pick({0xB98A5E, 0xA8754C, 0x8F9A72, 0xC9A06A}); return {wall, Rgb(0x8A7A6A), pick({0x3E6B5C, 0x7A3E2E, 0x3E5A78})}; }
		case DepotLook::Log: { const V3 wall = pick({0xA06A3E, 0x8C5A38, 0xA0483A, 0x86402F}); return {wall, Rgb(0x6E675F), pick({0xE7DFC9, 0x3E6B5C, 0xD9A441})}; }
		case DepotLook::Clay: { const V3 wall = pick({0xE8C79A, 0xE0AE7C, 0xF0DDBB, 0xD99A6C}); return {wall, wall, pick({0x3E8FA6, 0x2F7F6E, 0x9A5A36})}; }
		case DepotLook::Hut: { const V3 wall = pick({0x5FA89C, 0xDDB05E, 0xD68B74, 0x93B286, 0xEADFC4}); return {wall, Rgb(0xC98A5A), pick({0xF0E2C0, 0x2F6E73, 0xB5482F})}; }
		case DepotLook::Steel: {
			const V3 wall = clime == Clime::Cold ? pick({0xB23A2C, 0x9FB4C0, 0x3F6F78}) : clime == Clime::Hot ? dry ? pick({0xEAD9B5, 0xD9B07C, 0xF1ECDD}) : pick({0x4FA79A, 0xE8B04A, 0xD9E2D0}) : pick({0x9DB4BE, 0x7E9B84, 0xE4DDCB, 0xB9695A});
			return {wall, clime == Clime::Hot ? Rgb(0xEFEAE0) : pick({0x8C979F, 0x6F7F88, 0xA9AFB0}), pick({0x2F6E93, 0xD9A441, 0x4A5A62, 0xC2503A})};
		}
		case DepotLook::Toy: return {pick({0x6EC6F0, 0xFFD166, 0xB79CED, 0x8EDC8A, 0xFF9FB2}), pick({0xF25C54, 0x4CC9C0, 0xF78C40}), pick({0xF25C54, 0x3F8EFC, 0xFFD166})};
		default: return {pick({0xC4694A, 0xCB7A55, 0xD8A878, 0xB55A44}), {1, 1, 1}, Rgb(0x3E6B5C)};
	}
}

namespace {

void DrawTrack(Shape &body, const SafeFunction<Frame(double)> &line, double from, double to, bool bed);
DepotLook LookOf(const DepotArt &d) { return d.varied ? DepotLookOf(d.year, d.clime, d.dry, d.seed) : DepotLook::Brick; }

/** All depots that are not of bricks. The places of its doors, tracks and lamps are the same. */
WorksLook BuildDepotOf(const DepotArt &d, const Frame &f, DepotLook look)
{
	WorksLook out;
	Random r(d.seed * 2 + 17);
	const DepotColours c = ColoursOf(look, d.clime, d.dry, d.seed);
	const bool rails = d.way == Way::Rails, clay = look == DepotLook::Clay, steel = look == DepotLook::Steel, toy = look == DepotLook::Toy, wood = !clay && !steel;
	const int logs = look == DepotLook::Log ? piece::LOG_BLANK - piece::WOOD_BLANK : 0;
	const int tracks = std::clamp(d.tracks, 1, 6), bays = std::max(2, static_cast<int>(std::lround(d.length / (clay ? ADOBE_BAY : BAY_WIDE))));
	const double wide = d.length / bays, half = DEPOT_TRACK / 2, right = -half, left = (tracks - 1) * DEPOT_TRACK + half, rise = steel ? 1.35 : DEPOT_RISE;
	auto lamp = [&](V3 at, double reach) { out.marks.push_back({Mark::Kind::Lamp, f.At(at), reach}); };
	const bool local = d.local && steel && (d.clime == Clime::Cold || d.clime == Clime::Hot);
	if (local) {
		LocalHall h; h.frame = f.Moved({0, (left + right) / 2, 0}); h.width = left - right; h.depth = d.length; h.wall = DEPOT_WALL; h.half = DEPOT_DOOR; h.high = 4.42; h.span = DEPOT_TRACK; h.clime = d.clime; h.dry = d.dry; h.seed = d.seed;
		h.doors.clear(); for (int t = 0; t < tracks; t++) h.doors.push_back((t - (tracks - 1) / 2.0) * DEPOT_TRACK);
		const TownLook look = BuildLocalHall(h); out.still = look.still;
	}
	/** A part of a wall that looks along x, two floors high. */
	auto bay = [&](const Frame &at, double w, bool door) {
		if (local) return;
		if (steel) { Add(out.still, door ? piece::SHED_DOOR : piece::SHED_WALL, at, c.wall, {1, w / BAY_WIDE, 1}); return; }
		if (clay) {
			const V3 s{1, w / ADOBE_BAY, STOREY / ADOBE_FLOOR};
			Add(out.still, piece::ADOBE_FOOT, at, c.wall, {1, w / ADOBE_BAY, 1});
			for (int floor = 0; floor < 2; floor++) Add(out.still, floor == 0 && door ? piece::ADOBE_DOOR : r.Chance(.5) ? floor == 1 && r.Chance(.3) ? piece::ADOBE_SCREEN : piece::ADOBE_WINDOW : piece::ADOBE_BLANK, at.Moved({0, 0, floor * STOREY}), c.wall, s);
			Add(out.still, piece::ADOBE_TOP, at.Moved({0, 0, DEPOT_WALL}), c.wall, {1, w / ADOBE_BAY, 1});
			return;
		}
		Add(out.still, piece::WORKS_FOOT, at, PLAIN, {1, w / BAY_WIDE, 1});
		for (int floor = 0; floor < 2; floor++) Add(out.still, (floor == 0 && door ? piece::WOOD_DOOR : r.Chance(.62) ? piece::WOOD_WINDOW : piece::WOOD_BLANK) + logs, at.Moved({0, 0, floor * STOREY}), c.wall, {1, w / BAY_WIDE, 1});
	};
	for (int k = 0; k < 2; k++) {
		const Frame side = k == 0 ? f.Moved({-d.length / 2, left, 0}).Turned(Pi / 2) : f.Moved({-d.length / 2, right, 0}).Turned(-Pi / 2);
		const int entry = k == 0 ? bays - 2 : 1;
		for (int i = 0; i < bays; i++) {
			const Frame at = side.Moved({0, (i + .5 - bays / 2.0) * wide, 0});
			bay(at, wide, i == entry);
			if (i == entry) { Add(out.still, piece::WALL_LAMP, at.Moved({.14, .75, 2.3})); out.marks.push_back({Mark::Kind::Lamp, at.At({.8, .75, 2.3}), 6}); }
		}
		const int early[] = {piece::BARREL, piece::CRATES, piece::BENCH, piece::LOGS}, late[] = {piece::BARREL, piece::CRATES, piece::TYRE_STACK, piece::PLANKS}, south[] = {piece::CLAY_JARS, piece::CRATES, piece::BENCH, piece::BARREL};
		const int *things = steel ? late : clay ? south : early;
		for (int i = 0; i < bays; i++) { const int which = r.Below(7); if (which < 4 && i != entry) Add(out.still, things[which], side.Moved({things[which] == piece::BENCH ? .6 : 1.05, (i + .5 - bays / 2.0) * wide, 0})); }
	}
	const int front = look == DepotLook::Log ? piece::DEPOT_LOG : clay ? piece::DEPOT_CLAY : steel ? piece::DEPOT_STEEL : toy ? piece::DEPOT_TOY : piece::DEPOT_WOOD;
	for (int t = 0; t < tracks; t++) {
		const double y = t * DEPOT_TRACK;
		if (!local) Add(out.still, front, f.Moved({0, y, 0}), c.wall);
		Add(out.still, piece::DEPOT_SIGN, f.Moved({look == DepotLook::Log ? .22 : .12, y, 5.62}), d.company);
		Add(out.still, piece::WALL_LAMP, f.Moved({.16, y - half + .42, 4.0}), PLAIN, {1, 1, 1}, 1.3);
		lamp({.9, y - half + .42, 4.0}, 9);
		const Frame back = f.Moved({-d.length, y, 0}).Turned(Pi), ridge = f.Moved({-d.length / 2, y, DEPOT_WALL}).Turned(Pi / 2);
		for (int i = 0; i < 2; i++) bay(back.Moved({0, (i - .5) * half, 0}), half, false);
		/* The roof. */
		if (local) {
		} else if (steel) {
			Add(out.still, piece::SHED_BACK, back.Moved({0, 0, DEPOT_WALL}), c.wall);
			const double length = d.length + .1; for (int i = 0; i < bays; i++) Add(out.still, piece::SHED_ROOF, ridge.Moved({0, (i + .5 - bays / 2.0) * length / bays, 0}), c.roof, {1, length / bays / BAY_WIDE, 1});
		} else if (clay) {
			Add(out.still, piece::ADOBE_ROOF, ridge.Moved({0, 0, .1}), c.wall, {(DEPOT_TRACK - .1) / 4, (d.length - .3) / 4, 1});
			Add(out.still, piece::ADOBE_DOME, ridge.Moved({0, (r.Unit() - .5) * d.length * .4, .13}), r.Chance(.5) ? Rgb(0x4F9AA8) : Rgb(0xF4EBD6), PLAIN, 1.3);
		} else {
			Add(out.still, piece::WOOD_GABLE_SMALL + logs, back.Moved({0, 0, DEPOT_WALL}), c.wall, {1, DEPOT_TRACK / SPAN_SMALL, rise / (SPAN_SMALL / 2 * WORKS_PITCH)});
			const int roof = toy ? piece::WORKS_ROOF + static_cast<int>(Cover::Pantile) : look == DepotLook::Hut ? piece::THATCH_SMALL : piece::SHINGLE_SMALL;
			const double length = d.length + .3, part = length / bays;
			for (int i = 0; i < bays; i++) Add(out.still, roof, ridge.Moved({0, (i + .5 - bays / 2.0) * part, 0}), toy ? c.roof : PLAIN, {DEPOT_TRACK / SPAN_SMALL, part / BAY_WIDE, rise / (SPAN_SMALL / 2 * WORKS_PITCH)});
			if (look != DepotLook::Hut) for (int k : {-1, 1}) { Add(out.still, piece::MONITOR, ridge.Moved({0, k * d.length * .22, rise + .1}), PLAIN, {.8, .8, 1}); for (int e : {0, 1}) Add(out.still, piece::MONITOR_END, ridge.Moved({0, k * d.length * .22, 0}).Turned(e * Pi).Moved({0, 1.6, rise + .1}), PLAIN, {.8, 1, 1}); }
		}
		const double height = DEPOT_WALL + (clay ? .6 : rise);
		if (rails && !local && (steel || clay)) Add(out.still, piece::ROOF_VENT, [&] { Frame top = f.Moved({-d.length * .3, y, height + .1}); const V3 x = top.x; top.x = top.z; top.z = x * -1.0; return top; }());
		if (rails) out.marks.push_back({Mark::Kind::Smoke, f.At({-d.length / 2, y, height + 1.7}), .4});
		{ const int floors = std::max(1, static_cast<int>(std::lround((d.length - .6) / 3))); for (int i = 0; i < floors; i++) Add(out.still, piece::WAY_FLOOR, f.Moved({-.3 - (i + .5) * (d.length - .6) / floors, y, rails ? 0 : RAIL_HIGH}), PLAIN, {(d.length - .6) / floors / 3, 1, 1}); }
		for (double x : {.25, .75}) lamp({-d.length * x, y, 5.6}, 10);
	}
	for (int side = 0; side < 4; side++) {
		const Frame at = f.Moved({side == 0 || side == 3 ? 0 : -d.length, side < 2 ? left : right, 0}).Turned(side * Pi / 2);
		if (local) break;
		if (steel) Add(out.still, piece::SHED_CORNER, at, c.wall);
		else if (clay) { Add(out.still, piece::ADOBE_CORNER, at.Moved({0, 0, -1.6}), c.wall, {1, 1, (DEPOT_WALL + 1.6) / ADOBE_FLOOR}); if (side == 1 || side == 2) Add(out.still, piece::ADOBE_POST, at.Moved({0, 0, DEPOT_WALL}), c.wall); }
		else if (wood) for (int floor = 0; floor < 2; floor++) Add(out.still, piece::WOOD_CORNER + logs, at.Moved({0, 0, floor * STOREY}), c.wall);
	}
	const Frame yard = f.Moved({-d.length + 3.2, left + 4.6, 0});
	if (!rails) { Add(out.still, piece::POWER_HUT, yard.Turned(Pi / 2)); return out; }
	/* Water for steam, and later a tank and a pump for diesel. */
	if (steel) {
		Add(out.still, piece::TANK_SMALL, yard.Moved({0, .3, 0}), PLAIN, {1, 1, 1.15}, .5);
		Add(out.still, piece::FUEL_PUMP, f.Moved({6.5, right - .3, 0}).Turned(Pi / 2), d.company, PLAIN, 1.15);
	} else {
		Add(out.still, piece::WATER_TOWER, yard.Turned(-Pi / 2), clay || wood ? Mix(c.wall, Rgb(0xC98A5A), .5) : c.wall);
		Add(out.still, piece::WATER_CRANE, f.Moved({6.5, right + .45, 0}).Turned(Pi / 2), d.company);
	}
	return out;
}

} // namespace

WorksLook BuildDepot(const DepotArt &d, const Frame &f)
{
	if (const DepotLook look = LookOf(d); look != DepotLook::Brick) return BuildDepotOf(d, f, look);
	WorksLook out;
	Random r(d.seed * 2 + 17);
	const bool rails = d.way == Way::Rails;
	const V3 wall = rails ? BricksOf(d.seed) : Mix(BricksOf(d.seed), Rgb(0xF6ECD8), .75);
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
		if (rails) out.marks.push_back({Mark::Kind::Smoke, f.At({-d.length / 2, y, DEPOT_WALL + DEPOT_RISE + 1.7}), .4});
		{ const int floors = std::max(1, static_cast<int>(std::lround((d.length - .6) / 3))); for (int i = 0; i < floors; i++) Add(out.still, piece::WAY_FLOOR, f.Moved({-.3 - (i + .5) * (d.length - .6) / floors, y, rails ? 0 : RAIL_HIGH}), PLAIN, {(d.length - .6) / floors / 3, 1, 1}); }
		for (double x : {.25, .75}) lamp({-d.length * x, y, 5.6}, 10);
	}
	for (int side = 0; side < 4; side++) {
		const bool front = side == 0 || side == 3;
		const V3 at{front ? 0 : -d.length, side < 2 ? left : right, 0};
		for (int floor = 0; floor < 2; floor++) Add(out.still, piece::BRICK_CORNER, f.Moved(at + V3{0, 0, floor * STOREY}).Turned(side * Pi / 2), wall);
	}
	if (!rails) { Add(out.still, piece::POWER_HUT, f.Moved({-d.length + 3.2, left + 4.6, 0}).Turned(Pi / 2)); return out; }
	/* Water and coal for the engines. */
	const Frame tower = f.Moved({-d.length + 3.2, left + 4.6, 0}).Turned(-Pi / 2);
	Add(out.still, piece::WATER_TOWER, tower, wall);
	Add(out.still, piece::WATER_CRANE, f.Moved({6.5, right + .45, 0}).Turned(Pi / 2), d.company);
	return out;
}

Shape PaveDepot(const DepotArt &d, const Frame &f)
{
	Shape out;
	const Paint stone = Made(Surface::Stone, 0xA89F90, .95);
	for (int t = 0; t < std::clamp(d.tracks, 1, 6); t++) {
		const double y = t * DEPOT_TRACK;
		if (d.way == Way::Rails) DrawTrack(out, [&](double s) { return f.Moved({s, y, 0}); }, -d.length + .8, 0, false);
		/* The line lies on a bank that ends here, so without these the front stands above the land. */
		for (double k : {-1.0, 1.0}) out.Beam(f.At({-.13, y + k * 2.65, -1.4}), f.At({-.13, y + k * 2.65, .01}), f.x, .34, 1.2, stone, .02);
	}
	return out;
}

void PoseDoors(const DepotArt &d, const Frame &f, int track, double open, std::vector<Placement> &out)
{
	const double turn = std::clamp(open, 0.0, 1.0) * Pi * .55, y = track * DEPOT_TRACK;
	/* Each leaf runs along y from its hinge. */
	const DepotLook look = LookOf(d);
	const V3 tint = ColoursOf(look, d.clime, d.dry, d.seed).door;
	const int leaf = look == DepotLook::Steel ? piece::SHED_LEAF : piece::DEPOT_DOOR;
	Add(out, leaf, f.Moved({.02, y - DEPOT_DOOR, 0}).Turned(-turn), tint);
	Add(out, leaf, f.Moved({.02, y + DEPOT_DOOR, 0}).Turned(Pi + turn), tint);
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
bool HasGates(const CrossingArt &c) { return c.year < CROSSING_ARMS && c.way == Way::Rails && !c.toy; }

} // namespace

std::vector<Placement> BuildCrossing(const CrossingArt &c)
{
	std::vector<Placement> out;
	if (c.way != Way::Rails) for (double y : c.tracks) {
		/* Level pieces of steel on both sides of what lies in the road. */
		const double s = std::sin(c.angle), t = std::cos(c.angle), half = c.way == Way::Beam ? RoadReach(c) : std::max(1.0, 6.4 / s - 1.64 * std::abs(t) / s);
		const int count = std::max(2, static_cast<int>(std::lround(2 * half)));
		for (int i = 0; i < count; i++) {
			const double v = (i + .5 - count / 2.0) * 2 * half / count, x = y / s + v * t, side = v * s;
			Add(out, c.way == Way::Beam ? piece::BEAM_SLOT : piece::GLIDE_EDGE, c.road(x).Moved({0, side, c.way == Way::Beam ? .012 : .02}).Turned(c.angle), PLAIN, {2 * half / count, 1, 1});
		}
	} else for (double y : c.tracks) {
		/* At a slant, the planks of a track start and end where the road is wide enough for all of them. */
		const double s = std::sin(c.angle), t = std::cos(c.angle), half = std::max(1.0, 4 / s - 1.42 * std::abs(t) / s);
		const int count = std::max(2, static_cast<int>(std::lround(2 * half)));
		for (int i = 0; i < count; i++) {
			const double v = (i + .5 - count / 2.0) * 2 * half / count, x = y / s + v * t, side = v * s;
			Frame f = c.road(x).Moved({0, side, 0}).Turned(c.angle);
			Add(out, piece::CROSS_PLANKS, f, PLAIN, {2 * half / count, 1, 1});
		}
	}
	if (HasGates(c)) return out;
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
	if (HasGates(c)) {
		/* They turn away from the track, and then stand beside the road. */
		const double open = 1 - shut * shut * (3 - 2 * shut);
		for (double way : {1.0, -1.0}) for (double k : {1.0, -1.0}) Add(out, piece::GATE_WING, GateOf(c, way, k).Turned(way * k * open * Pi / 2));
		return;
	}
	for (double way : {1.0, -1.0}) for (double k : {1.0, -1.0}) {
		const Frame f = GateOf(c, way, k);
		Add(out, c.toy ? piece::GATE_CANE : piece::GATE_ARM, f.Moved({0, 0, 1.12}).Rolled((1 - shut) * Pi * .47));
	}
	const bool on = closed > .01, first = std::fmod(time, 1.0) < .5;
	for (double way : {1.0, -1.0}) {
		const double k = way;
		const Frame f = GateOf(c, way, k), look = Upright(f).Moved({k > 0 ? -way * .9 : way * .9, -.1, 0}).Turned((k > 0 ? -way : way) > 0 ? 0 : Pi);
		for (double y : {-.36, .36}) for (double back : {0.0, 1.0}) Add(out, piece::SIGNAL_LENS, look.Turned(back * Pi).Moved({.12, y, 2.35}), on && (y > 0) == first ? RED : OFF);
	}
	if (c.way == Way::Beam) {
		/* The beam comes up when the arms are almost down, and goes before they open. */
		const double u = std::clamp((shut - .55) / .45, 0.0, 1.0), up = u * u * (3 - 2 * u), half = RoadReach(c), s = std::sin(c.angle);
		for (double y : c.tracks) {
			Frame f = c.road(y / s).Turned(c.angle);
			Add(out, piece::LIFT_BEAM, f.Moved({0, 0, .02 - .408 * (1 - up)}), PLAIN, {2 * half, 1, 1});
		}
	}
}

/* ---- Bridges. ---- */

static int OwnFields(const BridgeArt &b) { return std::max(1, static_cast<int>(std::lround((b.to - b.from) / b.own.length))); }

/** Whether the straight sides of an add-on can follow the line, and what hangs deep below has room there. */
static bool OwnFits(const BridgeArt &b)
{
	if (b.own.piece <= 0 || b.own.length < .5) return false;
	const int count = OwnFields(b);
	const double step = (b.to - b.from) / count, part = step / b.own.length;
	if (part < .6 || part > 1.6) return false;
	for (int i = 0; i < count; i++) {
		const double s = b.from + i * step;
		if (Len(b.along(s + step / 2).o - (b.along(s).o + b.along(s + step).o) * .5) > .35) return false;
	}
	if (b.own.low < -2 && b.free) for (double s = b.from; s < b.to; s += 1) if (!b.free(s)) return false;
	return true;
}

/** Bridges of timber, steel lattice, concrete, steel arches, hanging, with cables, and in a tube. */
/** Whether another line lies on the same deck somewhere between two places, on the left for k = 1. */
static bool Shared(const BridgeArt &b, double s0, double s1, double k)
{
	if (b.open) for (double t : {0.0, .5, 1.0}) if (b.open(s0 + (s1 - s0) * t, k > 0)) return true;
	return false;
}

static BridgeLook BuildSpans(const BridgeArt &b, bool first, bool last, bool own)
{
	using Style = BridgeArt::Style;
	BridgeLook out;
	const double length = b.to - b.from, half = b.half > 0 ? b.half : BridgeHalf(b.road), sink = b.road ? 0 : -.10;
	auto ground = [&](V3 p) { return b.ground ? b.ground(p.x, p.y) : -1e9; };
	auto free = [&](double s) { return !b.free || b.free(s); };
	auto up = [&](double s) { return Upright(b.along(s)); };
	auto on = [&](double s, double y, double z) { return up(s).At({0, y, sink + z}); };
	/** Side of the line between two places: x outwards. */
	auto side = [&](double s0, double s1, double k, double y, double z) { return k > 0 ? Side(on(s1, k * y, z), on(s0, k * y, z)) : Side(on(s0, k * y, z), on(s1, k * y, z)); };
	auto lowest = [&](double s, double y) { double low = 1e9; for (double k : {-1.0, 0.0, 1.0}) low = std::min(low, ground(up(s).At({0, k * y, 0}))); return low < -1e8 ? b.along(s).o.z - 12 : low; };
	/** Pieces of a length along the line, for both sides or for the middle. */
	auto edges = [&](int piece, double unit, double y, double z, V3 tint) {
		const int count = std::max(1, static_cast<int>(std::lround(length / unit)));
		for (int i = 0; i < count; i++) for (double k : {1.0, -1.0}) { const double s0 = b.from + i * length / count, s1 = s0 + length / count; if (piece == piece::GIRDER || !Shared(b, s0, s1, k)) Add(out.still, piece, side(s0, s1, k, y, z), tint, {1, Len(on(s1, k * y, z) - on(s0, k * y, z)) / unit, 1}); }
	};
	auto middle = [&](int piece, double unit, double wide, double z, V3 tint) {
		const int count = std::max(1, static_cast<int>(std::ceil(length / unit)));
		for (int i = 0; i < count; i++) {
			const double s0 = b.from + i * length / count, s1 = s0 + length / count;
			Add(out.still, piece, Side(on(s0, 0, z), on(s1, 0, z)), tint, {wide, std::max(Len(on(s1, half, z) - on(s0, half, z)), Len(on(s1, -half, z) - on(s0, -half, z))) / unit, 1});
		}
	};
	auto lamp = [&](double s, double k, double z) { out.marks.push_back({Mark::Kind::Lamp, on(s, k * (half - .4), z), 12}); };
	/** Places about every `apart` metres where a pillar can stand. Near an end there is none. */
	auto places = [&](double apart, double shift, double room) {
		std::vector<double> all;
		const int count = std::max(1, static_cast<int>(std::lround(length / apart)));
		for (int i = 1; i < count; i++) for (double d = 0;; d = d > 0 ? -d : -d + 1.5) {
			if (std::abs(d) > shift) break;
			const double s = b.from + i * length / count + d;
			if (s < b.from + room || s > b.to - room || !free(s) || (!all.empty() && s - all.back() < room)) continue;
			all.push_back(s);
			break;
		}
		return all;
	};
	/** Walls of stone at both ends. */
	auto ends = [&](double top) {
		const int across = std::max(1, static_cast<int>(std::lround(2 * half / 2.4)));
		const double wide = 2 * half / across;
		for (double s : {b.from, b.to}) {
			if (!(s == b.from ? first : last)) continue;
			const double tall = b.along(s).o.z + sink - top - lowest(s, half) + 1.5;
			const int parts = std::max(1, static_cast<int>(std::lround(tall / PIER_TALL)));
			if (tall > 1.7) for (int k = 0; k < across; k++) {
				const Frame at = up(s).Turned(Pi / 2).Moved({(k + .5 - across / 2.0) * wide, 0, sink - top});
				for (int i = 0; i < parts; i++) Add(out.still, piece::PIER, at.Moved({0, 0, -(i + 1) * tall / parts}), PLAIN, {wide / PIER_WIDE, 1, tall / parts / PIER_TALL});
				Add(out.still, piece::PIER_CAP, at, PLAIN, {wide / PIER_WIDE, 1, 1});
			}
			for (double k : {1.0, -1.0}) { if (Shared(b, s, s, k)) continue; Frame f = up(s).Turned(k > 0 ? Pi / 2 : -Pi / 2); f.o = on(s, k * half, 0); Add(out.still, piece::PARAPET_POST, f); if (b.road) { Add(out.still, piece::PARAPET_LAMP, f.Moved({-.17, 0, 1.38})); lamp(s, k, 3.2); } }
		}
	};
	/** Pillar of concrete, with a head that carries the deck. */
	auto pillar = [&](double s, double top, V3 tint) {
		const double wide = std::clamp(half / 4.24, .7, 2.2), tall = b.along(s).o.z + sink - top - lowest(s, 1.5) + 1.5;
		if (tall < 1.2) return;
		const Frame at = up(s).Turned(Pi / 2).Moved({0, 0, sink - top});
		const int parts = std::max(1, static_cast<int>(std::lround(tall / PIER_TALL)));
		for (int i = 0; i < parts; i++) Add(out.still, piece::CONCRETE_PIER, at.Moved({0, 0, -(i + 1) * tall / parts}), tint, {wide, wide, tall / parts / PIER_TALL});
		Add(out.still, piece::CONCRETE_HEAD, at, tint, {(half - .5) / 2, wide, 1});
		out.pillars.push_back(s);
	};
	/** Straight thing between two places, from a piece of 1 m. */
	auto bar = [&](int piece, V3 a, V3 c, double thick, V3 tint) { Frame f = Side(a, c); if (std::abs(f.y.z) > .999) return; Add(out.still, piece, f, tint, {thick, Len(c - a), thick}); };

	if (own) {
		middle(piece::BRIDGE_FLOOR, FLOOR_LONG, (half - .06) / 2.2, 0, PLAIN);
		edges(b.own.piece, b.own.length, half, 0, b.own.tint);
		/* Pillars only where two fields meet. When one cannot stand there, the next place is tried. */
		const int count = OwnFields(b), each = std::max(1, static_cast<int>(std::lround(b.apart * count / length)));
		for (int i = each, before = 0; i < count; i += each) for (int d = 0; std::abs(d) <= each / 2; d = d > 0 ? -d : 1 - d) {
			const double s = b.from + (i + d) * length / count;
			if (i + d <= before || i + d >= count || !free(s)) continue;
			pillar(s, GIRDER_DEEP + .02, PLAIN);
			before = i + d;
			break;
		}
		ends(GIRDER_DEEP + .02);
		return out;
	}
	switch (b.style) {
		case Style::Timber: {
			middle(piece::TIMBER_DECK, 4, half / 2.2, 0, PLAIN);
			edges(piece::RAIL_TIMBER, 2, half, 0, PLAIN);
			for (double s : places(8, 3, 2.5)) {
				const double low = lowest(s, half), tall = b.along(s).o.z + sink - .72 - low + .6;
				if (tall < .8) continue;
				const int parts = std::max(1, static_cast<int>(std::lround(tall / 4)));
				const Frame at = up(s).Turned(Pi / 2).Moved({0, 0, sink - .72});
				/* Lower ones are a bit wider, as such frames stand on spread legs. */
				for (int i = 0; i < parts; i++) Add(out.still, piece::BENT, at.Moved({0, 0, -(i + 1) * tall / parts}), PLAIN, {(half - .25) * (1 + .08 * i), 1, tall / parts / 4});
				out.pillars.push_back(s);
			}
			ends(.74);
			break;
		}
		case Style::Steel: {
			const V3 paint = Rgb(0x9C4A3A);
			middle(piece::BRIDGE_FLOOR, FLOOR_LONG, (half - .06) / 2.2, 0, PLAIN);
			edges(piece::TRUSS, 5, half + .12, 0, paint);
			const int count = std::max(1, static_cast<int>(std::lround(length / 5)));
			for (int i = 0; i < count; i++) { const double s0 = b.from + i * length / count, s1 = s0 + length / count; Add(out.still, piece::TRUSS_TOP, Side(on(s0, 0, 0), on(s1, 0, 0)), paint, {half + .12, Len(on(s1, 0, 0) - on(s0, 0, 0)) / 5, 1}); }
			for (double s : {b.from, b.to}) Add(out.still, piece::PORTAL, up(s).Turned(s == b.from ? Pi / 2 : -Pi / 2).Moved({0, 0, sink}), paint, {half + .12, 1, 1});
			for (double s : places(40, 12, 8)) pillar(s, 1.36, Rgb(0xD9CDB8));
			ends(1.38);
			out.roof = true;
			break;
		}
		case Style::Concrete:
			middle(piece::CONCRETE_DECK, 4, half / 2.2, 0, Rgb(0xE8DECB));
			edges(piece::RAIL_PLAIN, 2, half, 0, PLAIN);
			for (double s : places(25, 9, 5)) pillar(s, 1.92, Rgb(0xE8DECB));
			ends(1.94);
			/* Struts lean out from the pillars below the deck, and boxes with flowers hang on the rail of a road. */
			for (double s : places(25, 9, 5)) {
				if (b.along(s).o.z + sink - 1.92 - lowest(s, 1.5) < 5.5) continue;
				for (double way : {-1.0, 1.0}) for (double k : {-1.0, 1.0}) { const V3 p = on(s + way * .3, k * half * .42, -5.6), q = on(s + way * 4.6, k * half * .42, -2.05); Add(out.still, piece::RIB, Side(p, q), Rgb(0xE8DECB), {.8, Len(q - p) / 5, .8}); }
			}
			if (b.road) for (double s = b.from + 5; s < b.to - 4; s += 5) for (double k : {1.0, -1.0}) { Frame f = up(s).Turned(k > 0 ? Pi / 2 : -Pi / 2); f.o = on(s, k * half, 0); Add(out.still, piece::FLOWER_BOX, f.Moved({-.13, 0, 1.0}), Rgb(static_cast<int>(s / 5) % 2 ? 0x3E7F95 : 0xD9774E), {1, 1.25, 1}); }
			if (b.road) for (double s = b.from + 15; s < b.to - 10; s += 30) for (double k : {1.0, -1.0}) { Frame f = up(s).Turned(k > 0 ? Pi / 2 : -Pi / 2); f.o = on(s, k * half, 0); Add(out.still, piece::PARAPET_LAMP, f.Moved({-.17, 0, 1.0})); lamp(s, k, 2.8); }
			break;
		case Style::SteelArch: {
			const V3 paint = Rgb(0x5F93A6);
			middle(piece::BRIDGE_FLOOR, FLOOR_LONG, (half - .06) / 2.2, 0, PLAIN);
			edges(piece::GIRDER, FLOOR_LONG, half, 0, paint);
			edges(piece::RAILING, RAIL_LONG, half, 0, paint);
			std::vector<double> feet = places(120, 24, 20);
			for (double s : feet) pillar(s, GIRDER_DEEP + .02, Rgb(0xD9CDB8));
			feet.insert(feet.begin(), b.from);
			feet.push_back(b.to);
			const double y = half + .55;
			for (size_t i = 0; i + 1 < feet.size(); i++) {
				const double s0 = feet[i] + .3, span = feet[i + 1] - feet[i] - .6, rise = std::clamp(span * .2, 4.0, 26.0);
				const int parts = 2 * std::max(4, static_cast<int>(std::lround(span / 12)));
				auto high = [&](double t) { return -.9 + (rise + .9) * 4 * t * (1 - t); };
				for (int k = 0; k < parts; k++) {
					const double t = static_cast<double>(k) / parts, u = static_cast<double>(k + 1) / parts, a = s0 + span * t, c = s0 + span * u;
					for (double way : {1.0, -1.0}) {
						const V3 p = on(a, way * y, high(t)), q = on(c, way * y, high(u));
						Add(out.still, piece::RIB, Side(p, q), paint, {1, Len(q - p) / 5, 1});
						if (k > 0 && high(t) > 1.5) { Frame f = up(a); f.o = on(a, way * y, -.6); Add(out.still, piece::HANGER, f, paint, {1, 1, high(t) + .6}); }
					}
					/* Bars between both sides, where nothing can touch them. */
					if (k > 0 && high(t) > (b.road ? 6.6 : 7.4)) Add(out.still, piece::BRACE, up(a).Turned(Pi / 2).Moved({0, 0, sink + high(t)}), paint, {y, 1, 1});
				}
			}
			ends(GIRDER_DEEP + .02);
			break;
		}
		case Style::Hanging: case Style::Cables: {
			const bool hanging = b.style == Style::Hanging;
			const V3 paint = hanging ? Rgb(0xC75A41) : Rgb(0xF1EDE3), trim = hanging ? paint : Rgb(0x2F7F8A), rope = hanging ? Rgb(0xC75A41) : Rgb(0xF7F5EF);
			middle(hanging ? piece::BRIDGE_FLOOR : piece::CONCRETE_DECK, 4, hanging ? (half - .06) / 2.2 : half / 2.2, 0, hanging ? PLAIN : Rgb(0xEDE7DA));
			if (hanging) { edges(piece::GIRDER, FLOOR_LONG, half, 0, paint); edges(piece::RAILING, RAIL_LONG, half, 0, paint); } else edges(piece::RAIL_PLAIN, 2, half, 0, PLAIN);
			const double deep = hanging ? GIRDER_DEEP + .02 : 1.94, y = half + 1.0;
			/* In a bend, straight cables would cross the line, so the towers stand closer. */
			double apart = hanging ? 400 : 250;
			if (!hanging) {
				double bend = 1e-9;
				for (double s = b.from; s + 4 < b.to; s += 4) { const V3 u = up(s).x, v = up(s + 4).x; bend = std::max(bend, std::acos(std::clamp(Dot(u, v), -1.0, 1.0)) / 4); }
				apart = std::clamp(2 * std::sqrt(2 * .8 / bend), 24.0, 250.0);
			}
			const int count = std::max(hanging ? 2 : 1, static_cast<int>(std::lround(length / apart)));
			const double gap = length / count, high = hanging ? std::clamp(gap * .115, 8.5, 48.0) : std::clamp(gap * .27, 9.0, 62.0);
			std::vector<double> towers;
			for (int i = 0; i < count; i++) {
				double at = b.from + (i + .5) * gap;
				for (double d = 0; std::abs(d) < gap * .3; d = d > 0 ? -d : -d + 2) if (free(at + d)) { at += d; break; }
				towers.push_back(at);
			}
			out.pillars = towers;
			for (double s : towers) {
				const double top = b.along(s).o.z + sink + high;
				for (double k : {1.0, -1.0}) {
					const Frame at = up(s).Moved({0, k * y, 0});
					const double foot = std::min(ground(at.o) > -1e8 ? ground(at.o) : at.o.z - 12, at.o.z - 2) - 1.5, tall = top - foot;
					const int parts = std::max(1, static_cast<int>(std::lround(tall / 6)));
					Frame leg = at;
					for (int i = 0; i < parts; i++) { leg.o.z = foot + i * tall / parts; Add(out.still, piece::TOWER_LEG, leg, paint, {1, 1, tall / parts / 6}); }
					leg.o.z = top;
					Add(out.still, piece::TOWER_TOP, leg, trim);
				}
				/* Beams between the legs: below the deck, above the traffic, and near the top. */
				Frame across = up(s).Turned(Pi / 2);
				const double over = b.road ? 6.4 : 7.0;
				for (double z : {-deep - .9, over + 1.3, high - .8}) if (z < 0 || (z >= over + 1.2 && z < high + .1 && (z < over + 2 || z > over + 5))) Add(out.still, piece::TOWER_BEAM, across.Moved({0, 0, sink + z}), trim, {y - .6, 1, 1});
			}
			if (!hanging && b.road) for (double s = b.from + 15; s < b.to - 10; s += 30) for (double k : {1.0, -1.0}) { Frame f = up(s).Turned(k > 0 ? Pi / 2 : -Pi / 2); f.o = on(s, k * half, 0); Add(out.still, piece::PARAPET_LAMP, f.Moved({-.17, 0, 1.0})); lamp(s, k, 2.8); }
			for (size_t i = 0; i <= towers.size(); i++) {
				const bool starts = i == 0, closes = i == towers.size();
				const double s0 = starts ? b.from : towers[i - 1], s1 = closes ? b.to : towers[i];
				if (!hanging) {
					/* A fan of cables on each side of a tower, up to the middle between two. */
					for (int end = 0; end < 2; end++) {
						if (end == 0 ? starts : closes) continue;
						const double from = end == 0 ? s0 : s1, way = end == 0 ? 1 : -1, reach = (s1 - s0) * (starts || closes ? .96 : .48);
						const int ropes = std::clamp(static_cast<int>(reach / 9), 3, 14);
						for (int n = 1; n <= ropes; n++) for (double k : {1.0, -1.0}) bar(piece::CABLE, on(from + way * reach * n / ropes, k * (half + .12), -.1), on(from, k * (y - .1), high * (.52 + .44 * n / ropes)), .45, Mix(Rgb(0xE0702E), Rgb(0xF6CF6A), static_cast<double>(n - 1) / (ropes - 1))); // From sunset to gold.
					}
					continue;
				}
				const double lowest_at = starts ? s0 : closes ? s1 : (s0 + s1) / 2, reach = std::max(lowest_at - s0, s1 - lowest_at);
				auto rise = [&](double s) { const double t = (s - lowest_at) / reach, low = starts || closes ? .5 : 1.7; return low + (high + .35 - low) * t * t; };
				const int parts = std::max(2, 2 * static_cast<int>(std::lround((s1 - s0) / 10)));
				if (starts || closes) for (double k : {1.0, -1.0}) { // A block of stone that holds the cable.
					Frame block = up(lowest_at).Moved({0, k * y, sink + 1.1});
					const double tall = std::max(3.0, block.o.z - (ground(block.o) > -1e8 ? ground(block.o) : block.o.z - 12) + 1.5);
					Add(out.still, piece::PIER_CAP, block, PLAIN, {.75, 1.1, 1});
					const int layers = std::max(1, static_cast<int>(std::lround(tall / PIER_TALL)));
					for (int n = 0; n < layers; n++) Add(out.still, piece::PIER, block.Moved({0, 0, -(n + 1) * tall / layers}), PLAIN, {.75, 1.1, tall / layers / PIER_TALL});
				}
				for (int n = 0; n < parts; n++) for (double k : {1.0, -1.0}) {
					const double a = s0 + (s1 - s0) * n / parts, c = s0 + (s1 - s0) * (n + 1) / parts;
					bar(piece::CABLE, on(a, k * y, rise(a)), on(c, k * y, rise(c)), 1, rope);
					if (n > 0) { Frame f = up(a); f.o = on(a, k * y, -.5); Add(out.still, piece::HANGER, f, rope, {.6, .6, rise(a) + .5}); }
				}
			}
			ends(deep);
			break;
		}
		default: // A tube.
			middle(b.road ? piece::TUBE_ROAD : piece::TUBE_TRACK, 5, half / BridgeHalf(b.road), 0, PLAIN);
			for (double s : places(60, 15, 10)) pillar(s, 1.92, Rgb(0xF1EDE3));
			ends(1.94);
			out.roof = true;
			break;
	}
	return out;
}

std::vector<Placement> BuildTies(const SafeFunction<Frame(double)> &along, double from, double to, int piece, double length, V3 tint, const SafeFunction<bool(double)> &free)
{
	std::vector<Placement> out;
	if (piece <= 0 || length < .1 || to - from < .1) return out;
	const int count = std::max(1, static_cast<int>(std::lround((to - from) / length)));
	const double step = (to - from) / count;
	for (int i = 0; i < count; i++) {
		const double s = from + i * step;
		if (free && !free(s + step / 2)) continue;
		const V3 a = along(s).o, b = along(s + step).o;
		Frame f = Upright(along(s + step / 2));
		f.o = (a + b) * .5; f.x = Norm(b - a); f.z = Cross(f.x, f.y);
		Add(out, piece, f, tint, {Len(b - a) / length, 1, 1});
	}
	return out;
}

/* ---- Tunnels. ---- */

WorksLook BuildTunnel(const TunnelArt &t)
{
	WorksLook out;
	const double length = t.to - t.from;
	if (length < 1) return out;
	const bool road = t.kind == TunnelArt::Kind::Road, twin = t.kind == TunnelArt::Kind::Double;
	const int mouth = road ? piece::MOUTH_ROAD : twin ? piece::MOUTH_DOUBLE : piece::MOUTH_TRACK, lining = road ? piece::LINING_ROAD : twin ? piece::LINING_DOUBLE : piece::LINING_TRACK;
	const double wide = twin ? (TunnelHalf(t.kind) + (t.between - 5) / 2) / TunnelHalf(t.kind) : 1;
	auto up = [&](double s) { return Upright(t.along(s)); };
	if (t.first) Add(out.still, mouth, up(t.from).Turned(Pi), PLAIN, {1, wide, 1});
	if (t.last) Add(out.still, mouth, up(t.to), PLAIN, {1, wide, 1});
	/* The wall of a mouth is 1.2 m thick. */
	const double from = t.from + (t.first ? 1.2 : 0), inner = t.to - (t.last ? 1.2 : 0) - from;
	if (inner < .5) return out;
	const int count = std::max(1, static_cast<int>(std::ceil(inner / 4)));
	for (int i = 0; i < count; i++) {
		const double a = from + i * inner / count, b = a + inner / count;
		if ((!t.first || a - t.from > TUNNEL_SEEN) && (!t.last || t.to - b > TUNNEL_SEEN)) continue;
		const Frame f = Side(t.along(a).o, t.along(b).o);
		const double half = TunnelHalf(t.kind) * wide, longest = std::max(Len(up(b).At({0, half, 0}) - up(a).At({0, half, 0})), Len(up(b).At({0, -half, 0}) - up(a).At({0, -half, 0})));
		Add(out.still, lining, f, PLAIN, {wide, longest / 4, 1});
		if (i % 3 == 1) out.marks.push_back({Mark::Kind::Lamp, f.At({0, 0, TunnelHigh(t.kind) - .7}), 9});
	}
	return out;
}

/* ---- Overhead wire. ---- */

std::vector<Placement> BuildWires(const WireArt &w)
{
	std::vector<Placement> out;
	const double length = w.to - w.from;
	if (length < 1) return out;
	auto up = [&](double s) { return Upright(w.along(s)); };
	auto roof = [&](double s) { return w.roof && w.roof(s); };
	/* In a bend the masts stand closer, so that the wire stays above the train. */
	std::vector<double> at{w.from};
	while (at.back() < w.to - 1e-6) {
		const double s = at.back(), left = w.to - s;
		double step = std::min(roof(s) || roof(std::min(w.to, s + 8)) ? 20.0 : 48.0, left);
		for (; step > 8; step *= .85) {
			const V3 a = up(s).o, b = up(s + step).o, d = Norm(b - a), flat = Norm(V3{b.x - a.x, b.y - a.y, 0});
			double off = 0;
			for (int i = 1; i < 6; i++) { const V3 p = up(s + step * i / 6).o - a; off = std::max({off, std::abs(p.x * flat.y - p.y * flat.x), 1.3 * std::abs(p.z - d.z * Len(b - a) * i / 6)}); } // Also over the top of a hill, where a long wire would come too low.
			if (off < .32) break;
		}
		if (left - step > .5 && left - step < 8) step = left / 2;
		double next = s + step;
		if (next < w.to - 1e-6 && w.free) for (double d = 0; d < step * .6; d += 1.5) if (w.free(next - d)) { next -= d; break; }
		at.push_back(next);
	}
	auto place = [&](size_t i) { // A bit to the left and to the right, so that it wears evenly.
		const bool end = i == 0 || i + 1 == at.size();
		return up(at[i]).At({0, end ? 0 : i % 2 == 0 ? .18 : -.18, WIRE_HIGH});
	};
	for (size_t i = 0; i < at.size(); i++) {
		const Frame f = up(at[i]).Moved({0, w.side * MAST_BESIDE, 0}).Turned(w.side > 0 ? -Pi / 2 : Pi / 2); // x to the track.
		const bool blocked = w.free && !w.free(at[i]);
		if (roof(at[i])) Add(out, piece::MAST_DROP, up(at[i]).Moved({0, 0, WIRE_HIGH}));
		else if (!blocked) { Add(out, piece::MAST, f); Add(out, piece::MAST_ARM, f.Moved({0, 0, WIRE_HIGH})); }
		if (i + 1 == at.size()) break;
		const V3 a = place(i), b = place(i + 1);
		Add(out, piece::WIRE, Side(a, b), PLAIN, {1, Len(b - a), 1});
	}
	return out;
}

/** `first` and `last`: whether it has a wall and posts at its ends, or meets a pier there. */
static BridgeLook BuildPart(const BridgeArt &b, bool first, bool last)
{
	BridgeLook out;
	const double length = b.to - b.from, half = b.half > 0 ? b.half : BridgeHalf(b.road), sink = b.road ? 0 : -.10;
	if (length < 1) return out;
	auto ground = [&](V3 p) { return b.ground ? b.ground(p.x, p.y) : -1e9; };
	auto free = [&](double s) { return !b.free || b.free(s); };
	/** Place on a side of the line, k = 1 for left. */
	auto on = [&](double s, double k) { const Frame f = Upright(b.along(s)); return f.At({0, k * half, sink}); };
	auto side = [&](double s0, double s1, double k) { return k > 0 ? Side(on(s1, k), on(s0, k)) : Side(on(s0, k), on(s1, k)); };

	const bool own = OwnFits(b);
	if (own || b.style > BridgeArt::Style::Iron || b.style == BridgeArt::Style::Timber) return BuildSpans(b, first, last, own);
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
	out.stone = b.style == BridgeArt::Style::Stone ? fits : b.style == BridgeArt::Style::Auto && fits && clear && high > 4;

	const int across = std::max(1, static_cast<int>(std::lround(2 * half / 2.4)));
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
			if (Shared(b, s, s, k)) continue;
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
	for (double s : {b.from, b.to}) if (s == b.from ? first : last) pillar(s, sink - (out.stone ? ARCH_FOOT : GIRDER_DEEP + .02), 1, true);
	/* Behind the arches at the ends, a wall closes the room below the line. */
	if (out.stone && first) pillar(b.from, sink - .26, 1 - .4 / half, false, -.2);
	if (out.stone && last) pillar(b.to, sink - .26, 1 - .4 / half, false, .2);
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
			if (Shared(b, s0, s1, k)) continue;
			const Frame f = side(s0, s1, k);
			const double chord = Len(on(s1, k) - on(s0, k));
			Add(out.still, out.stone ? piece::PARAPET : piece::RAILING, f, out.stone ? PLAIN : Rgb(0x4F7D70), {1, chord / RAIL_LONG, 1});
			if (!out.stone && i > 0) { Frame p = Upright(f); p.o = on(s0, k); Add(out.still, piece::RAILING_POST, p, Rgb(0x4F7D70)); }
		}
	}
	if (first) post(b.from, b.road);
	if (last) post(b.to, b.road);
	if (out.stone) { for (int i = 1; i < spans; i++) post(b.from + i * span, b.road && i % 2 == 0); }
	else if (b.road) for (double s : out.pillars) post(s, true);
	return out;
}

/** The stone in the bank on which an end of a bridge rests. */
static void AddHeads(const BridgeArt &b, BridgeLook &out)
{
	constexpr double UNDER = .5, HIGH = 2.2, MOST = 14;
	const double half = b.half > 0 ? b.half : BridgeHalf(b.road), mid = (b.from + b.to) / 2;
	const V3 white{1, 1, 1};
	for (double way : {1.0, -1.0}) {
		const double s0 = way > 0 ? b.from : b.to, most = std::min(MOST, std::abs(mid - s0) - 2);
		auto level = [&](double s) { Frame f = b.along(s); f.x = Norm({f.x.x * way, f.x.y * way, 0}); f.z = {0, 0, 1}; f.y = Cross(f.z, f.x); return f; };
		auto gap = [&](const Frame &f) { return f.o.z - b.ground(f.o.x, f.o.y); };
		/* How far it goes in: to where the land lies low enough. */
		double run = 0;
		while (run < most && gap(level(s0 + way * run)) < HIGH) run += .5;
		if (run >= most || run < .5 || (b.free && !b.free(s0 + way * run))) continue;
		Random r(static_cast<uint64_t>(std::abs(std::lround(level(s0).o.x * 7) + std::lround(level(s0).o.y * 13))) + 5);
		auto wall = [&](Frame f, double wide) {
			double low = 1e9;
			for (double y : {-.5, 0.0, .5}) { const V3 q = f.At({.2, y * wide, 0}); low = std::min(low, b.ground(q.x, q.y)); }
			const double down = f.o.z - low + .5;
			if (down > .65 && down < 9) out.still.push_back({piece::FootOf(down - .5), f, 1, white, {1, wide / CITY_BAY, down / 2}});
		};
		const Frame front = level(s0 + way * run).Moved({0, 0, -UNDER});
		const int across = std::max(1, static_cast<int>(std::lround(half * 2 / 3.0)));
		const double one = (half * 2 - .3) / across;
		for (int i = 0; i < across; i++) wall(front.Moved({0, (i - (across - 1) / 2.0) * one, 0}), one);
		const int long_ = std::max(1, static_cast<int>(std::lround(run / 2.4)));
		for (int i = 0; i < long_; i++) for (double k : {-1.0, 1.0}) wall(level(s0 + way * run * (i + .5) / long_).Moved({0, k * (half - .16), -UNDER}).Turned(k * Pi / 2), run / long_ * 1.04);
		/* Boulders at its foot, and what grows between them where the sun comes. */
		for (int i = 0; i < 5; i++) {
			const double y = r.In(-1, 1) * (half + 1.4);
			Frame f = front.Moved({r.In(.5, 1.7), y, 0}).Turned(r.In(0, 2 * Pi));
			const double z = b.ground(f.o.x, f.o.y);
			if (front.o.z - z > 4) continue;
			f.o.z = z - .05;
			out.still.push_back({std::abs(y) > half - .6 ? (r.Chance(.5) ? piece::FERN : piece::BUSH) : piece::ROCKS, f, std::abs(y) > half - .6 ? r.In(.6, 1.1) : r.In(.35, .7), white, white});
		}
		for (double k : {-1.0, 1.0}) if (r.Chance(.75)) {
			Frame f = level(s0 + way * run * r.In(.35, .8)).Moved({0, k * (half + r.In(.6, 1.1)), 0}).Turned(r.In(0, 6));
			f.o.z = b.ground(f.o.x, f.o.y) - .05;
			out.still.push_back({r.Chance(.5) ? piece::BUSH : piece::FERN, f, r.In(.7, 1.1), white, white});
		}
	}
}

void DressStone(std::vector<Placement> &all, Clime clime, bool dry)
{
	if (clime == Clime::Mild) return;
	constexpr uint32_t BLOCKS[] = {0xF28FB0, 0x7FCBE0, 0xF6D35A, 0x9ADB8C, 0xC3A6E8};
	const V3 stone = Rgb(0xBCAF9B); // Rubble, which the colour multiplies.
	constexpr int OFFICE = piece::PORT_OFFICE_LOG;
	int block = 0;
	for (Placement &p : all) {
		if (p.piece == piece::LOCK_HOUSE) { p.piece = OFFICE + PortLook(clime, dry); p.frame = p.frame.Moved({-.4, 0, 0}); p.scale = .74; continue; } // The keeper lives as the people of the harbour work.
		if (p.piece == piece::CANAL_EDGE || p.piece == piece::CANAL_EDGE_OLD || p.piece == piece::CANAL_STEPS || (p.piece >= piece::LOCK_WALL && p.piece <= piece::LOCK_FLOOR && p.piece != piece::LOCK_LADDER) || p.piece == piece::AQUEDUCT_STONE || p.piece == piece::AQUEDUCT_ARCH || p.piece == piece::AQUEDUCT_PIER || p.piece == piece::AQUEDUCT_PIER_CAP || p.piece == piece::AQUEDUCT_END) {
			const V3 c = clime == Clime::Toy ? Rgb(BLOCKS[block++ % 5]) : clime == Clime::Cold ? V3{.62, .68, .76} : dry ? V3{1.02, .74, .48} : V3{.66, .72, .54};
			p.tint = {p.tint.x * c.x, p.tint.y * c.y, p.tint.z * c.z}; continue;
		}
		if (clime == Clime::Toy && p.piece >= piece::AQUEDUCT_IRON && p.piece <= piece::AQUEDUCT_SHAFT_HEAD) { p.tint = Rgb(BLOCKS[p.piece <= piece::AQUEDUCT_FLOOR ? 1 : 2]); continue; } // Its iron, steel and concrete are painted: a blue trough on yellow legs.
		const bool wall = p.piece == piece::ARCH || p.piece == piece::ARCH_VAULT || p.piece == piece::PIER || p.piece == piece::PIER_CAP || p.piece == piece::PARAPET;
		if (!wall && p.piece != piece::MOUTH_TRACK && p.piece != piece::MOUTH_ROAD && p.piece != piece::MOUTH_DOUBLE) continue;
		if (clime == Clime::Toy) { const V3 c = Rgb(BLOCKS[block++ % 5]); p.tint = {c.x / stone.x, c.y / stone.y, c.z / stone.z}; }
		else p.tint = clime == Clime::Cold ? V3{.50, .56, .66} : dry ? V3{1.30, .86, .52} : V3{.52, .60, .44};
	}
}

BridgeLook BuildBridge(const BridgeArt &b)
{
	using Style = BridgeArt::Style;
	/* Only bridges on pillars can have a gap. */
	BridgeLook out;
	if (b.heads && b.ground) AddHeads(b, out);
	if (b.gaps.empty() || b.style > Style::Concrete) {
		BridgeLook look = BuildPart(b, true, true);
		look.still.insert(look.still.end(), out.still.begin(), out.still.end());
		return look;
	}
	double from = b.from;
	for (size_t i = 0; i <= b.gaps.size(); i++) {
		const bool last = i == b.gaps.size();
		BridgeArt part = b;
		part.gaps.clear();
		part.from = from;
		part.to = last ? b.to : b.gaps[i].s - b.gaps[i].half - LEAF_BACK;
		if (!last) from = b.gaps[i].s + b.gaps[i].half + LEAF_BACK;
		/* A short rest is simple. */
		if (part.to - part.from < (b.style == Style::Stone || b.style == Style::Auto ? 1 : 3)) part.style = Style::Iron;
		const BridgeLook look = BuildPart(part, i == 0, last);
		out.still.insert(out.still.end(), look.still.begin(), look.still.end());
		out.marks.insert(out.marks.end(), look.marks.begin(), look.marks.end());
		out.pillars.insert(out.pillars.end(), look.pillars.begin(), look.pillars.end());
		out.stone |= look.stone; out.roof |= look.roof;
	}
	return out;
}

/* ---- Samples. ---- */

namespace {

void DrawTrack(Shape &body, const SafeFunction<Frame(double)> &line, double from, double to, bool bed)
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

void DrawRoad(Shape &body, const SafeFunction<Frame(double)> &line, double from, double to)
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
		b.along = i == 0 ? SafeFunction<Frame(double)>(track) : SafeFunction<Frame(double)>(road);
		b.from = -4; b.to = 64;
		b.style = i == 0 ? BridgeArt::Style::Auto : BridgeArt::Style::Iron;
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

std::vector<Placement> SampleKinds(Shape &body, bool far)
{
	std::vector<Placement> out;
	using Style = BridgeArt::Style;
	const Style near[] = {Style::Timber, Style::Steel, Style::Concrete, Style::Iron, Style::Stone}, large[] = {Style::SteelArch, Style::Cables, Style::Hanging, Style::Tube, Style::SteelArch};
	const bool road_near[] = {false, true, true, false, false}, road_large[] = {true, true, false, false, false};
	double x = -40;
	for (int i = 0; i < (far ? 4 : 3); i++) {
		const bool road = far ? road_large[i] : road_near[i];
		auto line = [=](double s) { Frame f; f.o = {x, s, .25}; f.x = {0, 1, 0}; f.y = {-1, 0, 0}; return f; };
		if (road) DrawRoad(body, line, -28, 88); else DrawTrack(body, line, -28, 88, false);
		BridgeArt b;
		b.road = road;
		b.along = line;
		b.from = -6; b.to = 66;
		b.style = far ? large[i] : near[i];
		b.ground = SampleValley;
		const BridgeLook look = BuildBridge(b);
		out.insert(out.end(), look.still.begin(), look.still.end());
		if (!road) { WireArt w; w.along = line; w.from = -28; w.to = 88; w.roof = [&](double s) { return look.roof && s > b.from && s < b.to; }; if (b.style != Style::Timber) for (const Placement &p : BuildWires(w)) out.push_back(p); }
		x += road ? 26 : 20;
	}
	return out;
}

double SampleHill(double x, double y)
{
	if (y > 21 && y < 28 && (std::abs(x + 14) < TunnelHalf(TunnelArt::Kind::Double) + .3 || std::abs(x - 14) < TunnelHalf(TunnelArt::Kind::Road) + .3)) return -1000; // A hole behind the mouth.
	const double t = std::clamp((y - 24) / 3.0, 0.0, 1.0), hill = 9 * t + 7 * std::clamp((y - 24) / 40, 0.0, 1.0) + .5 * std::sin(x * .15);
	/* Outside the cutting the hill comes further. */
	const double beside = std::max(std::abs(x + 14) - 9.5, 0.0) , other = std::max(std::abs(x - 14) - 11.5, 0.0), out = std::min(beside, other), before = std::clamp((y - 6) / 24, 0.0, 1.0) * std::clamp(out / 6, 0.0, 1.0);
	return std::max(hill * t, 9 * before) - .3;
}

std::vector<Placement> SampleTunnels(Shape &body)
{
	std::vector<Placement> out;
	auto line = [](double x) { return [=](double s) { Frame f; f.o = {x, s, .25}; f.x = {0, 1, 0}; f.y = {-1, 0, 0}; return f; }; };
	for (double x : {-16.5, -11.5}) DrawTrack(body, line(x), -28, 60, true);
	DrawRoad(body, line(14), -28, 60);
	for (bool road : {false, true}) {
		TunnelArt t;
		t.kind = road ? TunnelArt::Kind::Road : TunnelArt::Kind::Double;
		t.along = line(road ? 14 : -14);
		t.from = 21.5; t.to = 60;
		t.last = false;
		for (const Placement &p : BuildTunnel(t).still) out.push_back(p);
	}
	for (double x : {-16.5, -11.5}) {
		WireArt w;
		w.along = line(x);
		w.side = x < -14 ? 1 : -1;
		w.from = -28; w.to = 60;
		w.roof = [](double s) { return s > 21; };
		for (const Placement &p : BuildWires(w)) out.push_back(p);
	}
	auto rail = [&](double s) { Frame f = line(-11.5)(s); f.o.z += .15; f.x = -f.x; f.y = -f.y; return f; };
	PoseCar({Car::Kestrel, Rgb(0xA8342E), {}, 0, false}, rail(8), rail(16), 1.3, out);
	PoseCar({Car::Coach, Rgb(0xA8342E), {}, 0, false}, rail(21), rail(33.2), 1.3, out);
	std::erase_if(out, [](const Placement &p) { return p.piece < 0; });
	return out;
}

std::vector<Placement> SampleYard(Shape &body, double closed)
{
	std::vector<Placement> out;
	/* Tracks along y, at z = .55 above the land. The depot stands at the far end, with its doors to -y. */
	auto line = [](double x) { return [=](double s) { Frame f; f.o = {x, s, .55}; f.x = {0, 1, 0}; f.y = {-1, 0, 0}; return f; }; };
	DrawTrack(body, line(0), -28, 40, true);
	DrawTrack(body, line(DEPOT_TRACK), -28, 40, true);
	DepotArt depot;
	depot.tracks = 2;
	depot.seed = 4;
	Frame f;
	f.o = {0, 40, .55};
	f.x = {0, -1, 0}; f.y = {1, 0, 0};
	const WorksLook look = BuildDepot(depot, f);
	out = look.still;
	for (const Triangle &t : PaveDepot(depot, f).triangles) body.triangles.push_back(t);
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
