// Riverfold: rules for signs, tolls, roundabouts, second entrances and halls over yards.
#include "rvart/place.h"
#include "rvart/harbour.h"
#include "rvart/life.h"
#include "rvart/puff.h"
#include "rvart/road.h"
#include "rvart/roadside.h"
#include "rvart/safe.h"
#include <algorithm>
#include <array>
#include <cstdlib>
#include <set>

namespace rv::art {

namespace {

constexpr V3 PLAIN{1, 1, 1};
constexpr double LANDING = STAIRS_LENGTH - .9, SHAFT = 5.6, APRON = 1.2, RIM = .25;

void Add(std::vector<Placement> &out, int piece, const Frame &f, V3 tint = PLAIN, V3 stretch = {1, 1, 1}, double scale = 1) { out.push_back({piece, f, scale, tint, stretch}); }

/** Stairs that go up towards y so that they end at `at`, or the other way when there is no room for that. */
bool GoesUpAlong(const PlatformSite &site, double at)
{
	const double from = at - LANDING;
	if (from < 1 && at + LANDING <= site.length - 1) return false;
	const bool taken = std::any_of(site.stairs.begin(), site.stairs.end(), [&](double s) { return std::abs(s - from) > .01 && s < at + 1.5 && s + STAIRS_LENGTH > from - .5; });
	return !taken || at + LANDING > site.length - 1;
}

} // namespace

/* ---- Signs. ---- */

Placement PutRoadSign(RoadSign sign, const Frame &edge, double kerb, bool left_hand)
{
	const int piece = sign == RoadSign::Ring && left_hand ? piece::SIGN_RING_LEFT : piece::SIGN_GIVE + std::min(static_cast<int>(sign), static_cast<int>(RoadSign::End) - 1);
	return {piece, edge.Moved({0, left_hand ? -.55 : .55, kerb}), 1, PLAIN};
}
Placement PutWordSign(V3 at, double yaw, V3 company) { Frame f; f.o = at; return {piece::WORD_SIGN, f.Turned(yaw), 1, company}; }
Placement PutClosedBoard(const Frame &track) { return {piece::TRACK_CLOSED, track, 1, PLAIN}; }

std::vector<Placement> BuildLandPosts(const std::vector<std::pair<int, int>> &squares, double size, V3 origin, V3 company, const SafeFunction<double(double, double)> &ground)
{
	std::vector<Placement> out;
	const std::set<std::pair<int, int>> mine(squares.begin(), squares.end());
	std::set<std::pair<int, int>> corners;
	for (const auto &[x, y] : mine) for (int i : {0, 1}) for (int k : {0, 1}) corners.insert({x + i, y + k});
	for (const auto &[x, y] : corners) {
		/* A post where the border comes by. It looks out of the land. */
		double ox = 0, oy = 0;
		int count = 0;
		for (int i : {0, 1}) for (int k : {0, 1}) if (mine.contains({x - i, y - k})) { count++; ox += i ? 1 : -1; oy += k ? 1 : -1; }
		if (count == 4) continue;
		Frame f; f.o = {origin.x + x * size, origin.y + y * size, 0};
		f.o.z = ground ? ground(f.o.x, f.o.y) : origin.z;
		out.push_back({piece::LAND_POST, f.Turned(ox == 0 && oy == 0 ? 0 : std::atan2(oy, ox)), 1, company});
	}
	return out;
}

/* ---- Tolls. ---- */

namespace {
Frame TollGate(const TollArt &a) { const double k = a.left_hand ? -1 : 1; return a.edge.Moved({-1.6, k * .75, 0}).Turned(k > 0 ? Pi : 0); } ///< Its y goes over the road.
}

WorksLook BuildToll(const TollArt &a)
{
	WorksLook out;
	const double k = a.left_hand ? -1 : 1;
	/* The window looks at the road. */
	const Frame house = a.edge.Moved({.6, k * 2.35, a.kerb}).Turned(-k * Pi / 2);
	Add(out.still, piece::TOLL_HOUSE, house, a.company);
	out.marks.push_back({Mark::Kind::Lamp, house.At({1.25, 0, 2.62}), 6});
	Add(out.still, piece::GATE_POST, TollGate(a));
	out.still.push_back(PutRoadSign(RoadSign::Toll, a.edge.Moved({9, 0, 0}), a.kerb, a.left_hand));
	return out;
}

void PoseTollArm(const TollArt &a, double open, std::vector<Placement> &out)
{
	Add(out, piece::GATE_ARM, TollGate(a).Moved({0, 0, 1.12}).Rolled(std::clamp(open, 0.0, 1.0) * Pi * .47), PLAIN, {1, (a.width + .5) / 6.7, 1});
}

/* ---- Roundabouts. ---- */

double RingHeight(const RingArt &a, double x, double y)
{
	const double r = std::hypot(x, y), lawn = a.inner - APRON - RIM, base = a.ground ? a.ground(x, y) : 0;
	if (r >= a.inner) return base;
	if (r > lawn + RIM) return base + .05 + .05 * (a.inner - r) / APRON;
	if (r > lawn) return base + .22;
	const double q = r / lawn, high = std::clamp(a.inner * .055, .5, 1.5);
	return base + .19 + high * (1 - q * q) * (1 - q * q);
}

Shape PaveRingIsland(const RingArt &a)
{
	Shape s;
	const Paint stone = Made(Surface::Stone, 0xE9DCC3, .88), setts = Made(Surface::Stone, 0xA89C8C, .92), grass{LawnColour(a.clime, a.dry), .95, Surface::Plain};
	const int n = std::clamp(static_cast<int>(a.inner * 5), 48, 160);
	const double lawn = a.inner - APRON - RIM;
	auto base = [&](double x, double y) { return a.ground ? a.ground(x, y) : 0; };
	auto on = [&](double r, int i, double z) { const double t = 2 * Pi * i / n, x = r * std::cos(t), y = r * std::sin(t); return a.frame.At({x, y, base(x, y) + z}); };
	auto top = [&](double r, int i) { const double t = 2 * Pi * i / n, x = r * std::cos(t), y = r * std::sin(t); return a.frame.At({x, y, RingHeight(a, x, y)}); };
	auto ring = [&](double r0, double z0, double r1, double z1, const Paint &p, const Paint &q) { for (int i = 0; i < n; i++) s.Quad(on(r0, i, z0), on(r0, i + 1, z0), on(r1, i + 1, z1), on(r1, i, z1), i % 2 ? p : q); };
	ring(a.inner, -.30, a.inner, .05, stone, stone.Times(.95));
	for (int k = 0; k < 3; k++) { const double r0 = a.inner - APRON * k / 3, r1 = a.inner - APRON * (k + 1) / 3; ring(r0, .05 + .05 * k / 3, r1, .05 + .05 * (k + 1) / 3, setts.Times(k % 2 ? 1.05 : .95), setts.Times(k % 2 ? .92 : 1.08)); }
	ring(lawn + RIM, .10, lawn + RIM - .03, .22, stone, stone.Times(.94));
	ring(lawn + RIM - .03, .22, lawn, .22, stone, stone.Times(.94));
	/* The lawn, mown in rings. */
	const int rings = std::max(5, static_cast<int>(lawn / 1.4));
	auto smooth = [&](double r, int i) { if (r < .01) return a.frame.z; const V3 out = top(std::min(r + .1, lawn - .001), i) - top(std::max(r - .1, .001), i), side = top(r, i + 1) - top(r, i - 1); return Norm(Cross(out, side)); };
	for (int k = 0; k < rings; k++) {
		const double r0 = (lawn - .001) * k / rings, r1 = (lawn - .001) * (k + 1) / rings;
		const Paint p = k % 2 == 0 && a.clime == Clime::Toy ? Made(Surface::Plain, 0xFFF6E4, .9) : grass.Times(k % 2 ? 1.0 : .90);
		for (int i = 0; i < n; i++) {
			if (k == 0) s.Tri(top(0, 0), top(r1, i), top(r1, i + 1), smooth(0, i), smooth(r1, i), smooth(r1, i + 1), p);
			else s.Quad({top(r0, i), top(r1, i), top(r1, i + 1), top(r0, i + 1)}, {smooth(r0, i), smooth(r1, i), smooth(r1, i + 1), smooth(r0, i + 1)}, p);
		}
	}
	return s;
}

TownLook BuildRingIsland(const RingArt &a)
{
	TownLook out;
	Random r(a.seed * 2 + 77);
	const double lawn = a.inner - APRON - RIM;
	auto at = [&](double x, double y, double yaw) { return a.frame.Moved({x, y, RingHeight(a, x, y) - .02}).Turned(yaw); };
	auto put = [&](int piece, double radius, double way, double yaw, V3 tint = PLAIN, double scale = 1) { Add(out.still, piece, at(radius * std::cos(way), radius * std::sin(way), yaw), tint, {1, 1, 1}, scale); };
	const int world = PortLook(a.clime, a.dry) + 1;
	constexpr int GREEN[5][3] = {{piece::FLOWERS, piece::FLOWERS, piece::BUSH}, {piece::FLOWERS, piece::FERN, piece::BUSH}, {piece::DUNE_GRASS, piece::DUNE_GRASS, piece::CLAY_JARS}, {piece::FERN, piece::FLOWERS, piece::FERN}, {piece::FLOWERS, piece::FLOWERS, piece::BUSH}};
	const int (&petals)[3] = GREEN[world];
	auto bed = [&](double radius, double gap, double size) { const int n = std::max(6, static_cast<int>(2 * Pi * radius / gap)); for (int i = 0; i < n; i++) { const double turn = r.In(0, 2 * Pi), grow = r.In(.85, 1.15) * size; const int what = r.Below(3); put(petals[what], radius, 2 * Pi * i / n, turn, PLAIN, grow); } };

	/* Boards with arrows, opposite each road that comes in, and lamps between them. */
	for (double way : a.arms) put(a.left_hand ? piece::SIGN_BEND_LEFT : piece::SIGN_BEND, lawn - .7, way, way);
	auto clear = [&](double way) { return std::none_of(a.arms.begin(), a.arms.end(), [&](double w) { return std::cos(w - way) > std::cos(.28); }); };

	/* What stands in the middle. */
	const double turn = a.arms.empty() ? 0 : a.arms.front();
	const int what = r.Below(3);
	double busy = 2.2; // Radius that is taken.
	if (lawn > 7.5 && what == 0) {
		put(piece::FOUNTAIN, 0, 0, turn); busy = 4.4;
		Frame f = at(0, 0, 0); out.moving.push_back({Mover::Way::Lift, {piece::SPOUT, f.Moved({0, 0, 2.55}), 1, PLAIN, PLAIN}, .35, .12, 0, 0});
	} else if (what <= 1) put(piece::RING_WHEEL, 0, 0, turn + Pi / 2, a.accent, lawn > 11 ? 1.25 : 1);
	else put(OfWorld(piece::STATUE, a.clime, a.dry), 0, 0, turn, PLAIN, lawn > 11 ? 1.3 : 1);
	bed(busy + .5, .85, .9);
	if (lawn > 6) bed(busy + 1.35, 1.0, .75);
	/* Trees. They stand back from the road, so that people see who comes. */
	if (lawn > 9) {
		const int kind = RoadTree(a.clime, a.dry, r.Below(3)), n = std::max(3, static_cast<int>(lawn / 4));
		const double begin = r.In(0, 2 * Pi), radius = std::max(busy + 4, lawn * .60);
		for (int i = 0; i < n; i++) { double way = begin + 2 * Pi * i / n; for (int k = 0; k < 20 && !clear(way); k++) way += .1; const double yaw = r.In(0, 2 * Pi), size = r.In(.55, .75) * (lawn > 20 ? 1.2 : 1); put(kind, radius, way, yaw, PLAIN, size); }
		if (lawn > 16) for (int i = 0; i < n * 2; i++) { const double way = r.In(0, 2 * Pi), q = r.In(lawn * .70, lawn * .82), yaw = r.In(0, 2 * Pi); const int rock = r.Below(4); if (clear(way)) put(rock == 0 ? piece::BOULDER : rock == 1 && world != 2 ? piece::MEADOW : petals[2], q, way, yaw, PLAIN, .8); }
	}
	const int lamps = lawn > 14 ? 4 : lawn > 9 ? 3 : 0;
	for (int i = 0; i < lamps; i++) {
		double way = turn + Pi / 4 + 2 * Pi * i / lamps;
		for (int k = 0; k < 20 && !clear(way); k++) way += .1;
		const double q = lawn - 1.2;
		put(a.clime == Clime::Toy ? piece::LAMP_TOY : piece::STREET_LAMP, q, way, way + (a.clime == Clime::Toy ? Pi : 0));
		out.marks.push_back({Mark::Kind::Lamp, at(q * std::cos(way), q * std::sin(way), way).At({0, 0, 3.4}), 11});
	}
	return out;
}

/* ---- A second entrance. ---- */

void AddDoorStairs(PlatformSite &site, double at)
{
	if (GoesUpAlong(site, at)) site.stairs.push_back(at - LANDING); else site.stairs_back.push_back(at + LANDING);
}

WorksLook BuildDoor(const PlatformSite &site, double at, double way, const SafeFunction<double(double, double)> &ground)
{
	WorksLook out;
	/* The landing at the end of the stairs, on the platform. */
	const bool along = GoesUpAlong(site, at);
	const Frame foot = along ? site.along(at - LANDING) : site.along(at + LANDING).Turned(Pi), here = site.along(at);
	const V3 landing = foot.At({0, LANDING, BRIDGE_HEIGHT});
	V3 q = here.At({-way, 0, 0});
	const double land = ground ? ground(q.x, q.y) : q.z;
	Frame tower;
	tower.o = {q.x, q.y, land};
	tower.x = Norm({q.x - landing.x, q.y - landing.y, 0}); tower.y = Cross({0, 0, 1}, tower.x);
	const V3 end{q.x, q.y, landing.z}, go = Norm(end - landing);
	/* The walk, from the edge of the landing to just inside the wall of the tower. */
	const double from = .9, to = Len(end - landing) - 1.95;
	const int parts = std::max(1, static_cast<int>(std::ceil((to - from) / 2)));
	for (int i = 0; i < parts; i++) {
		Frame f; f.y = go; f.x = Norm(Cross(go, {0, 0, 1})); f.z = Cross(f.x, f.y);
		f.o = landing + go * (from + (to - from) * (i + .5) / parts) + V3{0, 0, i % 2 * .004};
		Add(out.still, site.varied ? OfWorld(piece::FOOTBRIDGE, site.clime, site.dry) : piece::FOOTBRIDGE, f, site.accent, {1, (to - from) / parts / 2, 1});
	}
	Add(out.still, piece::DOOR_SHAFT, tower, site.accent, {1, 1, std::max(3.2, landing.z - land) / SHAFT});
	Frame top = tower; top.o.z = std::max(landing.z, land + 3.2);
	Add(out.still, piece::DOOR_TOP, top, site.accent);
	Add(out.still, piece::NAME_SIGN, top.Moved({2.22, 0, .02}), site.accent, {1, 1, 1}, .95);
	out.marks.push_back({Mark::Kind::Lamp, tower.At({2.5, 0, 2.9}), 6});
	out.marks.push_back({Mark::Kind::Lamp, top.At({0, 0, 2.3}), 5});
	return out;
}

/* ---- A hall over a yard with bays. ---- */

WorksLook BuildHall(const HallArt &a)
{
	WorksLook out;
	const int bays = std::max(1, a.bays), parts = std::max(1, static_cast<int>(std::lround(a.depth / 3.8)));
	const double pitch = a.length / bays, part = a.depth / parts, spring = a.height + .35;
	for (int i = 0; i <= bays; i++) {
		const double y = i * pitch - a.length / 2;
		for (double d : {-.4, 0.0, .4}) Add(out.still, piece::HALL_COLUMN, a.frame.Moved({d * a.depth, y, 0}), a.company, {1, 1, a.height / 5.4});
		for (int k = 0; k < parts; k++) {
			const double x = (k + .5) * part - a.depth / 2;
			Add(out.still, piece::HALL_BEAM, a.frame.Moved({x, y, a.height}), a.company, {part / 3.8, 1, 1});
			if (k % 2 == 1) out.marks.push_back({Mark::Kind::Lamp, a.frame.At({x, y, a.height - .55}), 7});
		}
		if (i == bays) break;
		for (int k = 0; k < parts; k++) Add(out.still, piece::HALL_VAULT, a.frame.Moved({(k + .5) * part - a.depth / 2, y + pitch / 2, spring}), a.company, {part / 3.8, pitch / 5, 1});
		for (double k : {1.0, -1.0}) Add(out.still, piece::HALL_END, a.frame.Moved({k * a.depth / 2, y + pitch / 2, spring}).Turned(k > 0 ? 0 : Pi), a.company, {1, pitch / 5, 1});
	}
	/* The name of the station, above the middle of the front. */
	Add(out.still, piece::NAME_SIGN, a.frame.Moved({a.depth / 2 + .16, bays % 2 ? 0 : pitch / 2, a.height - .03}), a.company, {1, 1, 1}, .95);
	return out;
}

/* ---- Samples. ---- */

/* ---- A lookout. ---- */

double ViewFrom(const ViewAsk &a, double &turn)
{
	double best = 0;
	if (!a.ground || !a.water) return 0;
	const double land = a.ground(a.from.x, a.from.y), eye = land + 1.7;
	for (int k = 0; k < 5; k++) {
		const double way = a.out + (k % 2 ? -1 : 1) * ((k + 1) / 2) * .42; // Straight on first: when all are equal, that one stays.
		double steepest = -9, wet = 0, low = land; bool shut = false;
		for (double d : {8.0, 15.0, 28.0, 45.0, 70.0, 100.0, 140.0, 190.0, 245.0, 300.0}) {
			const double x = a.from.x + d * std::cos(way), y = a.from.y + d * std::sin(way), z = a.ground(x, y), slope = (z - eye) / d;
			if (d < 80 && z > land + .6) { shut = true; break; }
			const bool seen = slope >= steepest;
			steepest = std::max(steepest, slope);
			if (!seen) continue;
			low = std::min(low, z);
			if (d > 10 && wet == 0 && a.water(x, y)) wet = 1.05 - d / 500;
		}
		if (shut) continue;
		const double good = std::min(1.0, wet * .85 + std::clamp((land - low - 8) / 45, 0.0, .6)) - k * .02;
		if (good > best) { best = good; turn = way; }
	}
	return best;
}

ViewLook BuildView(const ViewArt &a)
{
	ViewLook out;
	Random r(a.seed * 5 + 77);
	const int world = a.clime == Clime::Cold ? 1 : a.clime == Clime::Hot ? (a.dry ? 2 : 3) : a.clime == Clime::Toy ? 4 : 0;
	const auto land = [&](double x, double y) { const V3 p = a.frame.At({x, y, 0}); return a.ground ? a.ground(p.x, p.y) - a.frame.o.z : 0; };
	constexpr int BAYS = 3; constexpr double BAY = 2.5, HALF = BAYS * BAY / 2;
	double high = -1e9, low = 1e9;
	for (int i = 0; i <= 3; i++) for (int k = 0; k <= 6; k++) { const double z = land(i * VIEW_DEEP / 3, (k / 3.0 - 1) * HALF); high = std::max(high, z); low = std::min(low, z); }
	const double back = std::min({land(0, -HALF), land(0, 0), land(0, HALF)}), top = high + .10;
	if (top - back > .75 || top - low > 4) return out;
	constexpr uint32_t WOOD[] = {0xB98B5E, 0x9A5B40, 0xD8BC92, 0xC9A860, 0xF7C7D8}, PAINT[] = {0x2F6B5E, 0x2F5E8C, 0x2F7F9A, 0xB5533A, 0x5B8BD9}, CLOTH[] = {0xD9483B, 0xE0A030, 0x2F7F8A, 0xF2E3B8, 0x4CB08A};
	const V3 wood = Rgb(WOOD[world]), paint = Rgb(PAINT[world]), cloth = Rgb(CLOTH[world]);
	const auto at = [&](double x, double y, double yaw = 0) { return a.frame.Moved({x, y, top}).Turned(yaw); };
	const auto on = [&](double x, double y, double yaw = 0) { return a.frame.Moved({x, y, land(x, y) - .02}).Turned(yaw); };
	for (int i = 0; i < BAYS; i++) { const double y = (i + .5) * BAY - HALF; Add(out.still, piece::VIEW_DECK, at(VIEW_DEEP / 2, y), wood); Add(out.still, piece::VIEW_RAIL, at(VIEW_DEEP - .06, y), wood); }
	for (double k : {-1.0, 1.0}) Add(out.still, piece::VIEW_RAIL, at(VIEW_DEEP / 2, k * (HALF - .06), k * Pi / 2), wood, {1, VIEW_DEEP / BAY, 1});
	/* Posts where the land falls away. */
	for (double x : {.25, VIEW_DEEP - .2}) for (int i = 0; i <= BAYS; i++) { const double y = std::clamp(i * BAY - HALF, .12 - HALF, HALF - .12), down = top - land(x, y); if (down > .3) Add(out.still, piece::POST_WOOD, at(x, y).Moved({0, 0, -down - .3}), wood, {1.4, 1.4, down + .15}); }
	if (top - back > .28) Add(out.still, piece::STEP, at(0, 0, Pi).Moved({0, 0, -(top - back) / 2 - .02}));
	/* On it. */
	const double side = r.Chance(.5) ? 1 : -1;
	Add(out.still, piece::VIEW_SCOPE, at(VIEW_DEEP - .55, side * 1.1, r.Around(.3)), paint);
	Add(out.still, piece::VIEW_BOARD, at(VIEW_DEEP - .62, -side * 1.3), wood);
	const int benches = r.Chance(.6) ? 2 : 1;
	for (int i = 0; i < benches; i++) {
		const Frame f = at(.62, side * (i ? -2.4 : 2.4), r.Around(.05)); Add(out.still, piece::BENCH, f, paint);
		const double from = r.Chance(.5) ? .3 : -.3; if (i == 0 || r.Chance(.6)) out.seats.push_back(f.Moved({.02, from, .45})); if (r.Chance(.45)) out.seats.push_back(f.Moved({.02, -from, .45}));
	}
	if (world >= 2 || r.Chance(.35)) Add(out.still, piece::PARASOL, at(1.0, 0), cloth);
	Add(out.still, piece::BIN, on(-.55, -side * 1.9));
	for (double k : {-1.0, 1.0}) Add(out.still, world == 2 ? piece::CLAY_JARS : piece::TUB, on(-.7, k * (HALF - .35)), PLAIN, PLAIN, .85);
	const auto who = [&](const Frame &f, Doing doing) { out.crew.push_back({f, doing}); };
	who(at(VIEW_DEEP - .95, side * 1.1), Doing::Point);
	/* Somebody paints it. Later people only point. */
	if (r.Chance(a.year < 1960 ? .7 : .3)) { Add(out.still, piece::EASEL, at(VIEW_DEEP - .75, -side * 2.95, r.Around(.2)), wood); who(at(VIEW_DEEP - 1.45, -side * 2.95), Doing::Point); }
	else who(at(VIEW_DEEP - .5, -side * 2.9), Doing::Look);
	/* Children wave at whoever drives past. */
	for (int i = 0; i < 1 + r.Below(3); i++) who(on(-1.3 - .3 * (i % 2), -side * (.4 + i * .75), Pi + r.Around(.3)), Doing::Wave);
	for (int i = 0; i < 1 + r.Below(3); i++) Add(out.still, piece::BICYCLE, on(-1.0, side * (1.6 + i * .7), Pi / 2 + r.Around(.15)), Rgb(PAINT[r.Below(5)]));
	/* A meal in the grass. */
	if (world != 1 && r.Chance(.6)) {
		const double y = HALF + 2.2, x = 1.4, dx = land(x + .8, y) - land(x - .8, y), dy = land(x, y + .8) - land(x, y - .8);
		if (std::abs(dx) < .5 && std::abs(dy) < .5) { const Frame f = on(x, y).Moved({0, 0, .03}).Tipped(-std::atan2(dx, 1.6)).Rolled(std::atan2(dy, 1.6)); Add(out.still, piece::PICNIC, f, cloth); out.seats.push_back(on(x - .75, y + .25).Moved({0, 0, .09})); }
	}
	return out;
}

std::vector<Placement> SamplePlace(int which, Shape &body)
{
	std::vector<Placement> out;
	const Paint asphalt = Made(Surface::Stone, 0x625F63, .92), paving = Made(Surface::Stone, 0xBDB6A8, .9), grass = Made(Surface::Plain, 0x9DBB5E, .95), white = Made(Surface::Plain, 0xF6F1E4, .7);
	const V3 green = Rgb(0x2F6B5E), red = Rgb(0xC23B2C), blue = Rgb(0x2E5E93);
	auto flat = [&](double x0, double x1, double y0, double y1, double z, const Paint &p) { body.Quad({x0, y0, z}, {x1, y0, z}, {x1, y1, z}, {x0, y1, z}, p); };
	auto join = [&](const Shape &s) { body.triangles.insert(body.triangles.end(), s.triangles.begin(), s.triangles.end()); };
	auto keep = [&](const auto &l) { out.insert(out.end(), l.still.begin(), l.still.end()); for (const Mover &m : l.moving) { Placement p = m.part; p.frame = MovedAt(m, 3); out.push_back(p); } };
	auto drive = [&](Road road, V3 company, V3 front, V3 way) { RoadArt v; v.road = road; v.company = company; std::vector<V3> holds; for (double h : HoldsOf(road)) holds.push_back(front - way * h); PoseRoad(v, holds, 0, out); };
	flat(-90, 90, -90, 90, -.03, grass);
	if (which <= 2) {
		RingArt a; a.left_hand = which == 2; a.seed = which == 0 ? 3 : which == 1 ? 5 : 4; a.accent = green; if (const char *clime = std::getenv("CLIME")) { a.clime = static_cast<Clime>(std::atoi(clime)); a.dry = std::getenv("WET") == nullptr; }
		const double radius = which == 0 ? 16 : which == 1 ? 28 : 20, half = 4;
		a.inner = radius - half; a.arms = {0, Pi / 2, Pi, 1.5 * Pi};
		if (which == 2) a.arms = {.3, 2.4, 4.4};
		constexpr int N = 120;
		auto on = [](double r, int i, double z) { const double t = 2 * Pi * i / N; return V3{r * std::cos(t), r * std::sin(t), z}; };
		for (int i = 0; i < N; i++) { body.Quad(on(radius - half, i, .0), on(radius + half, i, .0), on(radius + half, i + 1, .0), on(radius - half, i + 1, .0), asphalt); const double t = 2 * Pi * (i + .5) / N; if (std::none_of(a.arms.begin(), a.arms.end(), [&](double w) { return std::cos(w - t) > std::cos(5.5 / radius); })) body.Quad(on(radius + half, i, .14), on(radius + half + 2.4, i, .14), on(radius + half + 2.4, i + 1, .14), on(radius + half, i + 1, .14), paving); }
		for (double way : a.arms) {
			const Frame f = Frame{}.Turned(way);
			auto lie = [&](double x0, double x1, double y0, double y1, double z, const Paint &p) { body.Quad(f.At({x0, y0, z}), f.At({x1, y0, z}), f.At({x1, y1, z}), f.At({x0, y1, z}), p); };
			lie(radius + 3.4, 90, -4, 4, .006, asphalt); for (double k : {-1.0, 1.0}) lie(radius + 5.4, 90, k > 0 ? 4 : -6.4, k > 0 ? 6.4 : -4, .14, paving);
			for (double x = radius + 12; x < 88; x += 4) lie(x, x + 1.8, -.06, .06, .012, white);
			const double k = a.left_hand ? -1 : 1;
			for (int i = 0; i < 6; i++) { const double y = k > 0 ? .25 + i * .65 : -3.85 + i * .65; lie(radius + half + .7, radius + half + 1.1, y, y + .4, .012, white); }
			const Frame edge = f.Moved({radius + half + 2.4, k * 4, 0});
			out.push_back(PutRoadSign(RoadSign::GiveWay, edge, .14, a.left_hand)); out.push_back(PutRoadSign(RoadSign::Ring, edge.Moved({14, 0, 0}), .14, a.left_hand));
		}
		join(PaveRingIsland(a)); keep(BuildRingIsland(a));
		const double k = a.left_hand ? -1 : 1;
		drive(Road::Firefly, blue, {radius + 9, k * 2, 0}, {-1, 0, 0});
	} else if (which == 3) {
		const double edge = EdgeDistance(1e9), gap = 4.5;
		auto line = [](double x) { return [x](double s) { Frame f; f.o = {x, s - 40, .96}; return f; }; };
		PlatformSite a, b; a.length = b.length = 80; a.width = 4; a.left = false; a.right = true; a.along = line(-2); a.seed = 3; a.accent = b.accent = green;
		b.width = 7; b.left = b.right = true; b.along = line(2 * edge + 3.5); b.seed = 4; b.canopy = .3;
		if (const char *clime = std::getenv("CLIME")) { b.varied = true; b.clime = static_cast<Clime>(std::atoi(clime)); b.dry = std::getenv("WET") == nullptr; }
		AddDoorStairs(b, 26);
		for (const PlatformSite &p : {a, b}) { join(PlatformBody(p)); const auto l = BuildPlatform(p); out.insert(out.end(), l.begin(), l.end()); }
		const double far = 3.5 + 2 * edge + gap;
		keep(BuildDoor(b, 26, -(far + 1.5), [](double, double) { return .0; }));
		const Paint ballast = Made(Surface::Stone, 0x8E8376, .95), sleeper = Made(Surface::Wood, 0x5B4636, .9), steel = Made(Surface::Metal, 0x9A9590, .35);
		for (double x : {edge, 3 * edge + 7, 3 * edge + 7 + gap}) { flat(x - 1.5, x + 1.5, -70, 70, .04, ballast); for (double k : {-.75, .75}) body.Beam({x + k, -70, .20}, {x + k, 70, .20}, {1, 0, 0}, .07, .14, steel, .01); for (double y = -70; y < 70; y += .62) body.Beam({x - 1.25, y, .08}, {x + 1.25, y, .08}, {0, 1, 0}, .25, .13, sleeper, .015); }
		out.push_back(PutClosedBoard([&] { Frame f; f.o = {3 * edge + 7 + gap, -20, .27}; return f.Turned(-Pi / 2); }()));
		flat(2 * edge + 3.5 + far + 3.6, 60, -20, -8, .0, paving);
	} else if (which == 8) {
		body = Shape();
		const auto ground = [](double x, double) { return x < 3 ? .02 * std::sin(x) : x < 26 ? -(x - 3) * .16 : -3.68; };
		LifeView v; v.far = 1e9; v.seconds = 3.1;
		for (int i = 0; i < 5; i++) {
			ViewArt a; a.frame.o = {0, i * 17.0 - 34, 0}; a.clime = std::array{Clime::Mild, Clime::Cold, Clime::Hot, Clime::Hot, Clime::Toy}[i]; a.dry = i == 2; a.seed = 3 + i; a.ground = ground;
			const ViewLook l = BuildView(a); keep(l); PoseCrew(l.crew, false, i, v, out); int n = 0; for (const Frame &f : l.seats) PoseSitter(f, i * 9 + n++, v, out);
			const Paint soil = Made(Surface::Plain, std::array{0x8FB55A, 0x7F9E62, 0xDDBB82, 0x5F9A48, 0xA8DE8C}[i], .95);
			for (int x = -30; x < 40; x++) body.Quad({x * 1.0, i * 17.0 - 42.5, ground(x, 0)}, {x + 1.0, i * 17.0 - 42.5, ground(x + 1, 0)}, {x + 1.0, i * 17.0 - 25.5, ground(x + 1, 0)}, {x * 1.0, i * 17.0 - 25.5, ground(x, 0)}, soil);
		}
		flat(18, 300, -200, 200, -3.0, Made(Surface::Glass, 0x4F8FA8, .15));
	} else if (which <= 5) {
		const bool tram = which == 5;
		out = SampleRoadside(tram ? 6 : 3, body);
		std::erase_if(out, [](const Placement &p) { return p.piece == piece::BAY_ROOF; }); // As BayYardArt::hall does.
		HallArt h; h.bays = 5; h.length = 25; h.depth = tram ? 28.5 : 19; h.company = green;
		const double long_ = BayYardLong(5, tram), first = tram ? 30 : 21, nose = tram ? 19 : 9.5;
		h.frame.o = {long_ / 2 - (first + 10), 6.4 + nose + h.depth / 2, .14}; h.frame.x = {0, -1, 0}; h.frame.y = {1, 0, 0};
		keep(BuildHall(h));
	} else if (which == 6) {
		flat(-60, 60, -4, 4, 0, asphalt); for (double k : {-1.0, 1.0}) flat(-60, 60, k > 0 ? 4 : -6.4, k > 0 ? 6.4 : -4, .14, paving);
		for (double x = -60; x < 60; x += 4) flat(x, x + 1.8, -.06, .06, .008, white);
		for (int i = 0; i < 6; i++) out.push_back(PutRoadSign(static_cast<RoadSign>(i), Frame{}.Moved({-16.0 + i * 2.6, 4, 0})));
		TollArt t; t.edge.o = {6, 4, 0}; t.company = red; keep(BuildToll(t)); PoseTollArm(t, .55, out);
		out.push_back(PutWordSign({-9, 9.5, -.03}, .2, blue)); out.push_back(PutWordSign({-4, 10.5, -.03}, -.25, red));
		const auto posts = BuildLandPosts({{0, 0}, {1, 0}, {0, 1}}, 8, {-14, 12, -.03}, red, {});
		out.insert(out.end(), posts.begin(), posts.end());
		out.push_back(PutClosedBoard(Frame{}.Moved({3, 10, .1})));
	} else {
		std::vector<Puff> all;
		const Path fly = [](double ago) { return V3{30 - ago * 8, 0, 20}; };
		PoseTrail(fly, 12, 0, 1, all);
		PoseSmoke(SmokeKind::ShipCoal, [](double ago) { return V3{10 - ago * 5, 12, 4}; }, .8, .9, {0, .4, 0}, 40, 3, all);
		PoseSmoke(SmokeKind::Diesel, [](double ago) { return V3{10 - ago * 9, -8, 3}; }, .3, .9, {0, .4, 0}, 40, 3, all);
		for (int i = 0; i < 5; i++) PoseSparks({-20.0 + i * 5, -14, 3}, {0, -1, .4}, 1, 3 + i * .13, 4 + i, all);
		for (const Puff &p : all) { Frame f; f.o = p.at; f.x = Norm(p.way); f.y = Norm(Cross(std::abs(f.x.z) > .9 ? V3{0, 1, 0} : V3{0, 0, 1}, f.x)); f.z = Cross(f.x, f.y); const Frame was = body.at; body.at = f; Paint c = Made(Surface::Plain, 0xFFFFFF, .9); c.rgb = p.colour; body.Blob({0, 0, 0}, p.size * (.5 * std::sqrt(std::min(1.0, p.thick * 2.2))), 14, c); body.at = was; }
		PlaneArt plane; plane.plane = Plane::Wren; plane.gear = 0; plane.ground = 0; Frame f; f.o = {30, 0, 18}; PosePlane(plane, f, out); PosePlaneLamps(Plane::Wren, Stance(plane, f), true, .05, 0, out);
	}
	return out;
}

} // namespace rv::art
