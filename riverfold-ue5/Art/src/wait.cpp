// Riverfold: rules for people and goods that wait. See wait.h.
#include "rvart/wait.h"
#include <algorithm>

namespace rv::art {

namespace {
constexpr V3 PLAIN{1, 1, 1};
Random Dice(uint64_t a, uint64_t b) { Random r(a * 0x9E3779B97F4A7C15ull ^ (b + 1) * 0xC2B2AE3D27D4EB4Full); r.Bits(); return r; }
constexpr double SLOT = 1.35;

/** What fills one slot of the lane: a part of a heap, two layers of sacks and so on. Its frame has x along the lane and y across. */
int Slots(Goods g) { return g == Goods::Logs || g == Goods::Containers || g == Goods::Animals ? 2 : 1; }
void Stack(const Waiting &w, const Frame &f, int n, Random &r, std::vector<Placement> &out)
{
	auto add = [&](int piece, V3 at, V3 tint, V3 stretch, double yaw = 0, double scale = 1) { out.push_back({piece, f.Moved(at).Turned(yaw), scale, tint, stretch}); };
	switch (w.look) {
		case Goods::Heap: add(piece::LOAD_BOX, {}, PLAIN, PLAIN); add(piece::HEAP_LOAD, {0, 0, -.02}, w.colour, {.98, .48, 1.0 + .12 * (n % 2)}); break;
		case Goods::Logs: for (int i = 0; i < 3; i++) add(piece::LOG_LOAD, {0, 0, .02 + i * .33}, w.colour, {.62, .5 - .06 * i, 1}); break;
		case Goods::Stack: for (int i = 0; i < 2 + n % 2; i++) add(piece::STACK_LOAD, {0, 0, i * .41}, w.colour, {.52, .52, 1}, r.Around(.03)); break;
		case Goods::Rolls: add(piece::ROLL_LOAD, {0, 0, .01}, w.colour, {.95, .58, .95}); break;
		case Goods::Bags: case Goods::Sacks: for (int i = 0; i < 2 + n % 2; i++) add(piece::SACK_LOAD, {r.Around(.03), 0, i * .27}, w.colour, {.92 - .06 * i, .50 - .05 * i, 1}, r.Around(.04)); break;
		case Goods::Animals: add(piece::LOAD_PEN, {}, PLAIN, PLAIN); for (int i = 0; i < 2; i++) { const V3 coat = (n + i) % 3 == 0 ? PLAIN : (n + i) % 3 == 1 ? Rgb(0xD9A878) : Rgb(0x8C8480); const Frame cow = f.Moved({i ? .12 : -.10, i ? .27 : -.27, 0}).Turned(i ? Pi : 0); out.push_back({piece::COW, cow, .72, coat, PLAIN}); out.push_back({piece::COW_HEAD, cow.Moved({.84 * .72, 0, 1.06 * .72}).Tipped(-.35), .72, coat, PLAIN}); } break;
		case Goods::Tank: for (double x : {-.32, .32}) for (double y : {-.31, .31}) if (n % 3 != 2 || x + y > -.5) add(piece::BARREL, {x + r.Around(.03), y, 0}, PLAIN, PLAIN, r.In(0, 6), .86); break;
		case Goods::Containers: add(piece::CARGO, {0, 0, 0}, n % 3 == 0 ? w.colour : n % 3 == 1 ? Rgb(0x5F8A6A) : Rgb(0x5F7FA0), {1, .82, 1}, r.Around(.03), .5); break;
		case Goods::Safe: add(piece::STRONG_BOX, {-.28, r.Around(.1), 0}, w.colour, PLAIN, r.Around(.1)); if (n % 2 == 0) add(piece::STRONG_BOX, {.32, r.Around(.1), 0}, w.colour, PLAIN, r.Around(.1), .85); break;
		default: for (int i = 0; i < 2 + (n % 3 == 0); i++) add(piece::CRATE_LOAD, {r.Around(.02), 0, i * .43}, w.colour, {.95, .5, 1}, r.Around(.03)); break;
	}
}
} // namespace

int CrowdOf(int64_t waiting) { return static_cast<int>(waiting <= 0 ? 0 : waiting <= 100 ? waiting : std::min<int64_t>(CROWD_MOST, 100 + (waiting - 100) / 10)); }

double RoomOf(int p)
{
	switch (p) {
		case piece::CRATES: case piece::CRAB_POTS: case piece::WALL_GEAR: case piece::SACKS: return 1.6;
		case piece::FISH_BOXES: return 1.9;
		case piece::NET_RACK: case piece::TERMINAL_PARASOL: return 1.5;
		case piece::BARREL: case piece::TUB: case piece::EXTINGUISHER: case piece::PLATFORM_LAMP: case piece::RAMP_MAST: case piece::WINDSOCK_POLE: return .5;
		case piece::BENCH: case piece::PLANTER: case piece::BICYCLE: case piece::FLOWERS: case piece::LUGGAGE: return 1.0;
		case piece::ROPE_COIL: return .6;
		case piece::CARGO: case piece::PICKETS: return 2.2;
		case piece::BOAT: case piece::STEEL_STACK: case piece::CONTAINER: return 3.2;
		case piece::HELI_HUT: return 5.5;
		default: return 0;
	}
}

namespace {
Placement Waiter(const Frame &at, Random &r)
{
	constexpr uint32_t COATS[] = {0xB8473A, 0x3F6F9E, 0x4E7F5A, 0xD9A441, 0x7A5AA0, 0x2F4858, 0xC98A5B, 0xE3D6BE, 0x8C3F55, 0x5D8C8A};
	const int who = piece::WAITER_A + r.Below(4); const double size = r.In(.95, 1.04);
	return {who, at, size, Rgb(COATS[r.Below(10)]), PLAIN};
}

/** Alone and in groups of two to five, and first with much room between them: only when there is no more of that the others stand closer. `middle`: a place to try, for so many who stand there and so many tries without luck. `thin`: too narrow for groups, so there are only pairs along y. */
std::vector<Placement> InGroups(int most, bool thin, Random &r, const SafeFunction<V3(size_t there, int missed)> &middle, const SafeFunction<bool(const V3 &at, double room)> &free, const SafeFunction<Frame(const V3 &at, bool alone)> &place)
{
	constexpr double GAPS[] = {2.2, 1.5, 1.0, .62}, RINGS[] = {0, .36, .46, .55, .65};
	std::vector<Placement> out;
	std::vector<V3> used; // z: of a group, from its middle to who stands in it.
	size_t gap = 0;
	for (int tries = 0, missed = 0; out.size() < static_cast<size_t>(most) && tries < 20000; tries++) {
		if (missed > 300 && gap + 1 < std::size(GAPS)) { gap++; missed = 0; }
		const V3 at = middle(out.size(), missed);
		const int pick = r.Below(100), group = pick < 30 ? 1 : thin || pick < 62 ? 2 : pick < 82 ? 3 : pick < 94 ? 4 : 5;
		const double ring = RINGS[group - 1], to = thin ? Pi / 2 + r.Around(.05) : r.In(0, 2 * Pi);
		if (std::ranges::any_of(used, [&](const V3 &q) { return std::hypot(q.x - at.x, q.y - at.y) < GAPS[gap] + ring + q.z; }) || !free(at, .28 + ring)) { missed++; continue; }
		used.push_back({at.x, at.y, ring});
		missed = 0;
		for (int i = 0; i < group && out.size() < static_cast<size_t>(most); i++) {
			/* Not a perfect circle, and they look at each other. Who is alone looks ahead, and some look around. */
			const double a = to + 2 * Pi * i / group + (group > 2 ? r.Around(.12) : 0), far = group > 2 ? ring + r.Around(.05) : ring;
			const V3 v{at.x + far * std::cos(a), at.y + far * std::sin(a), at.z};
			out.push_back(Waiter(place(v, group == 1).Turned(group > 1 ? a + Pi + r.Around(.25) : r.Around(r.Chance(.3) ? Pi : .8)), r));
		}
	}
	return out;
}
} // namespace

std::vector<Placement> CrowdOn(const Frame &f, std::span<const V3> middles, double reach, const SafeFunction<bool(double, double, double)> &free, uint64_t seed)
{
	if (middles.empty()) return {};
	Random r = Dice(seed, 19);
	size_t turn = 0;
	return InGroups(CROWD_MOST, false, r, [&](size_t there, int missed) {
		const V3 &m = middles[turn++ % middles.size()];
		const double away = std::min(reach, 3 + std::sqrt(5.0 * static_cast<double>(there) / static_cast<double>(middles.size())) + missed * .08) * r.Unit(), way = r.In(0, 2 * Pi);
		return V3{m.x + away * std::cos(way), m.y + away * std::sin(way), m.z};
	}, [&](const V3 &at, double room) { return free(at.x, at.y, room); }, [&](const V3 &at, bool) { return f.Moved({at.x, at.y, at.z + .01}); });
}

std::vector<Placement> InTurn(std::span<const std::vector<Placement>> all)
{
	std::vector<Placement> out;
	size_t most = 0; for (const auto &a : all) most = std::max(most, a.size());
	for (size_t i = 0; i < most; i++) for (const auto &a : all) if (i < a.size()) out.push_back(a[i]);
	return out;
}

int UnitsOf(int64_t amount) { return amount <= 0 ? 0 : std::clamp(static_cast<int>(std::lround(std::sqrt(static_cast<double>(amount)) * .62)), 1, 14); }

WaitArt WaitOn(const PlatformSite &site)
{
	struct Thing { double s, half, wide, x = 0; };
	std::vector<Thing> things;
	const double half = site.width / 2; const int n = std::max(2, static_cast<int>(site.length * 2));
	std::vector<Frame> line(n + 1); for (int i = 0; i <= n; i++) line[i] = site.along(site.length * i / n);
	for (const Placement &p : BuildPlatform(site)) {
		if (p.piece == piece::EDGE || p.piece == piece::HAND_HOUR || p.piece == piece::HAND_MINUTE || (p.piece >= piece::CANOPY_TILE && p.piece <= piece::CANOPY_SLIM_CLOTH) || p.piece == piece::CANOPY || p.piece == piece::CANOPY_SLIM || p.piece == piece::CANOPY_END || p.piece == piece::CANOPY_SLIM_END) continue;
		int best = 0; double least = 1e18; for (int i = 0; i <= n; i++) { const V3 d = p.frame.o - line[i].o; if (const double q = Dot(d, d); q < least) { least = q; best = i; } }
		const double s = site.length * best / n;
		if (IsStairs(p.piece)) { const bool back = Dot(p.frame.y, line[best].y) < 0; things.push_back({s + (back ? -1 : 1) * STAIRS_LENGTH / 2, STAIRS_LENGTH / 2 + .4, 1.1}); continue; }
		if (p.piece == piece::CANOPY_POSTS) { things.push_back({s, .2, 1.6}); continue; } if (p.piece == piece::CANOPY_SLIM_POSTS) { things.push_back({s, .2, .3}); continue; }
		const bool large = p.piece == piece::KIOSK || p.piece == piece::STOP_SHELTER || p.piece == piece::ROUND_BENCH || p.piece == piece::PALM || p.piece == piece::LOLLY;
		things.push_back({s, large ? 2.3 : 1.25, large ? 1.6 : p.piece == piece::PLATFORM_LAMP || p.piece == piece::CLOCK ? .3 : p.piece == piece::NAME_BOARD ? half : .62, Dot(p.frame.o - line[best].o, line[best].x)});
	}
	WaitArt a;
	a.along = site.along; a.from = 7; a.to = site.length - 7; a.seed = site.seed;
	const double side = site.right ? 1 : -1;
	const bool island = site.left && site.right;
	/* Beside one track the goods stand at the back. Between two tracks they stand in the middle parts that are free. */
	a.goods = island ? std::min(1.35, half - 1.4) : -side * (half - .68); if (island && half > 2.9) a.goods2 = -a.goods;
	a.stand0 = side * (half - 1.25); a.stand1 = side * (half - .80); a.both = island;
	a.taken = [things = std::move(things)](double s, double x, double room) { return std::ranges::any_of(things, [&](const Thing &t) { return std::abs(s - t.s) < t.half + room && (std::abs(x) < t.wide + room || std::abs(x - t.x) < .62 + room); }); };
	return a;
}

std::vector<Placement> BuildWaiting(const WaitArt &a, std::span<const Waiting> all)
{
	std::vector<Placement> out;
	if (!a.along || a.to - a.from < 3) return out;
	/* The lane for goods: slots from one end, and each kind keeps some room to grow. */
	std::vector<std::pair<double, double>> slots; // s and x.
	const int many = static_cast<int>((a.to - a.from) / SLOT);
	for (double x : {a.goods, a.goods2}) if (!std::isnan(x)) for (int i = 0; i < many; i++) { const double s = a.start ? a.from + (i + .5) * SLOT : a.to - (i + .5) * SLOT; slots.push_back({s, x}); }
	size_t at = 0; int kind = 0;
	auto free = [&](size_t i) { return i < slots.size() && (!a.taken || !a.taken(slots[i].first, slots[i].second, .60)); };
	for (const Waiting &w : all) {
		kind++;
		if (w.look == Goods::People || w.units <= 0) continue;
		Random r = Dice(a.seed, kind * 131); const int size = Slots(w.look);
		int left = std::max(1, (w.units + size - 1) / size);
		const size_t began = at;
		int n = 0;
		while (left > 0 && at < slots.size()) {
			bool room = true; for (int k = 0; k < size; k++) room = room && free(at + k) && slots[at + k].second == slots[at].second;
			if (!room) { at++; continue; }
			const double s = (slots[at].first + slots[at + size - 1].first) / 2;
			Stack(w, a.along(s).Moved({slots[at].second, 0, .01}).Turned(Pi / 2), n++, r, out);
			at += size; left--;
		}
		at = n ? at + 1 : began; // A lane between two kinds. What is too large for the free places leaves them to the next kind.
	}
	/* People: the first ones near the middle, then further away. */
	int people = 0; for (const Waiting &w : all) if (w.look == Goods::People) people += w.units;
	people = std::min(people, CROWD_MOST);
	const double middle = (a.from + a.to) / 2;
	/* From the edge up to the goods. */
	const double front = std::max(a.stand0, a.stand1), back = std::min(a.stand0, a.stand1), goods = a.both ? std::abs(a.goods) : a.goods;
	const double deep0 = goods < back ? std::min(back, goods + .9) : back, deep1 = goods > front ? std::max(front, goods - .9) : front;
	Random r = Dice(a.seed + 7, 0);
	const bool thin = deep1 - deep0 < 1;
	/* x and the way along. */
	const std::vector<Placement> who = InGroups(people, thin, r, [&](size_t there, int missed) {
		const double s = middle + r.Around(std::min((a.to - a.from) / 2 - .5, 5.0 + static_cast<double>(there) * .9 + missed * .1)), side = a.both && r.Chance(.5) ? -1 : 1;
		return V3{side * r.In(deep0, deep1), s, 0};
	}, [&](const V3 &at, double room) { const double x = a.both ? std::abs(at.x) : at.x, in = thin ? 0 : room - .28; return x >= deep0 + in && x <= deep1 - in && !(a.taken && a.taken(at.y, at.x, room)); },
	[&](const V3 &at, bool alone) { return a.along(at.y).Moved({at.x, 0, .01}).Turned(alone && at.x < 0 ? Pi : 0); });
	out.insert(out.end(), who.begin(), who.end());
	return out;
}

std::vector<Placement> SampleWaiting(Shape &body)
{
	std::vector<Placement> out = SampleStation(body);
	/* The same platforms as in SampleStation. */
	constexpr double RADIUS = 300, LENGTH = 110, TRACKS = 4.2, RAIL = .30;
	auto line = [](double x, double z) { return [x, z](double s) { const double a = (s - LENGTH / 2) / RADIUS; Frame f; f.o = {(RADIUS + x) * std::cos(a) - RADIUS, (RADIUS + x) * std::sin(a) + LENGTH / 2, z}; return f.Turned(a); }; };
	const double edge = EdgeDistance(RADIUS), top = RAIL + PLATFORM_HEIGHT;
	PlatformSite side, island; side.length = island.length = LENGTH; side.width = 4; island.width = 7; side.along = line(-TRACKS / 2 - edge - 2, top); island.along = line(TRACKS / 2 + edge + 3.5, top); island.left = true; side.canopy = .3; island.canopy = .6; side.seed = 5; island.seed = 6; side.stairs = island.stairs = {80};
	const Waiting first[] = {{Goods::People, PLAIN, 10}, {Goods::Bags, Rgb(0xE6D9B8), 4}, {Goods::Animals, PLAIN, 6}, {Goods::Crates, Rgb(0xD9B27C), 5}, {Goods::Safe, Rgb(0xE0B040), 2}}, second[] = {{Goods::People, PLAIN, 8}, {Goods::Heap, Rgb(0x3A3A40), 7}, {Goods::Logs, PLAIN, 6}, {Goods::Tank, PLAIN, 5}, {Goods::Stack, Rgb(0xE0B47A), 4}, {Goods::Rolls, Rgb(0xF4EEE0), 4}, {Goods::Containers, Rgb(0xB8473A), 6}, {Goods::Heap, Rgb(0xE0B84A), 5}};
	for (const Placement &p : BuildWaiting(WaitOn(side), first)) out.push_back(p);
	for (const Placement &p : BuildWaiting(WaitOn(island), second)) out.push_back(p);
	return out;
}

} // namespace rv::art
