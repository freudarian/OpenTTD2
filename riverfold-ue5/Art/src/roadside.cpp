// Riverfold: rules for depots, stops and yards beside roads.
#include "rvart/roadside.h"
#include "rvart/road.h"
#include "rvart/harbour.h"
#include "rvart/line.h"
#include "rvart/local.h"
#include "rvart/wait.h"
#include <algorithm>
#include <array>

namespace rv::art {

namespace {

constexpr V3 PLAIN{1, 1, 1};
const Paint Asphalt = Made(Surface::Stone, 0x625F63, .92), Paving = Made(Surface::Stone, 0xBDB6A8, .9), Kerb = Made(Surface::Stone, 0xE9DCC3, .88), Mown = Made(Surface::Plain, 0x9DBB5E, .95), White = Made(Surface::Plain, 0xF6F1E4, .7), Yellow = Made(Surface::Plain, 0xF2B92E, .7);

void Add(std::vector<Placement> &out, int piece, const Frame &f, V3 tint = PLAIN, V3 stretch = {1, 1, 1}, double scale = 1) { out.push_back({piece, f, scale, tint, stretch}); }
V3 BricksOf(uint64_t seed) { Random r(seed * 2 + 3); constexpr uint32_t ALL[] = {0xC4694A, 0xCB7A55, 0xD8A878, 0xB55A44, 0xE3C08C}; return Rgb(ALL[r.Below(5)]); }
V3 CoatOf(Random &r) { constexpr uint32_t ALL[] = {0xD9583A, 0x2E6E93, 0xE0A02E, 0x3F8A6A, 0xB04A6E, 0x6B7C93, 0x8A6B4A, 0xF0E4CC}; return Rgb(ALL[r.Below(8)]); }
int DiscOf(StopFor what) { return piece::DISC_BUS + static_cast<int>(what); }

} // namespace

int RoadTree(Clime clime, bool dry, int pick)
{
	constexpr int ALL[5][3] = {{piece::OAK, piece::BIRCH, piece::APPLE}, {piece::SPRUCE, piece::BIRCH, piece::PINE}, {piece::PALM, piece::CACTUS, piece::ACACIA}, {piece::PALM, piece::JUNGLE, piece::PALM}, {piece::LOLLY, piece::LOLLY, piece::LOLLY}};
	return ALL[PortLook(clime, dry) + 1][pick % 3];
}
int PlantOf(int piece, Clime clime, bool dry)
{
	struct Row { int mild, kinds[4]; }; // Cold, desert, rainforest, toys.
	constexpr Row ALL[] = {
		{piece::OAK, {piece::BIRCH, piece::PALM, piece::JUNGLE, piece::LOLLY}}, {piece::BEECH, {piece::SPRUCE, piece::ACACIA, piece::PALM, piece::CONE}}, {piece::BIRCH, {piece::SPRUCE, piece::PALM, piece::PALM, piece::LOLLY}},
		{piece::APPLE, {piece::APPLE, piece::CITRUS, piece::CITRUS, piece::LOLLY}}, {piece::WILLOW, {piece::WILLOW, piece::PALM, piece::JUNGLE, piece::CONE}}, {piece::PINE, {piece::PINE, piece::ACACIA, piece::PALM, piece::CONE}},
		{piece::BUSH, {piece::BUSH, piece::GORSE, piece::FERN, piece::BUSH}}, {piece::HAZEL, {piece::HAZEL, piece::GORSE, piece::FERN, piece::HAZEL}}, {piece::FERN, {piece::FERN, piece::DUNE_GRASS, piece::FERN, piece::FERN}}, {piece::HEDGE, {piece::HEDGE, piece::DUNE_GRASS, piece::HEDGE, piece::HEDGE}},
	};
	const int world = PortLook(clime, dry);
	if (world >= 0) for (const Row &row : ALL) if (row.mild == piece) return row.kinds[world];
	return piece;
}
V3 LawnColour(Clime clime, bool dry) { constexpr uint32_t ALL[] = {0x9DBB5E, 0x86A565, 0xE0BF88, 0x7DAE52, 0xF7C9D8}; return Rgb(ALL[PortLook(clime, dry) + 1]); }

/* ---- Depots. ---- */

WorksLook BuildRoadDepot(const RoadDepotArt &d, const Frame &gate)
{
	WorksLook out;
	Random r(d.seed * 2 + 41);
	const V3 wall = BricksOf(d.seed);
	const Frame f = gate.Moved({ROAD_DEPOT_WALL, 0, 0}).Turned(Pi); // x now points out of the door.
	Add(out.still, d.tram ? piece::TRAM_DEPOT_GROUND : piece::ROAD_DEPOT_GROUND, f);
	const DepotLook look = d.varied ? DepotLookOf(d.year, d.clime, d.dry, d.seed) : DepotLook::Brick;
	if (look == DepotLook::Brick) {
		Add(out.still, piece::ROAD_DEPOT_HALL, f, wall);
		Add(out.still, d.tram ? piece::TRAM_DEPOT_FRONT : piece::ROAD_DEPOT_FRONT, f, wall);
	} else if (d.local && look == DepotLook::Steel && (d.clime == Clime::Cold || d.clime == Clime::Hot)) {
		LocalHall h; h.frame = f; h.width = 17.2; h.depth = 13.6; h.half = ROAD_DEPOT_DOOR / 2; h.clime = d.clime; h.dry = d.dry; h.seed = d.seed;
		const TownLook hall = BuildLocalHall(h); out.still.insert(out.still.end(), hall.still.begin(), hall.still.end());
	} else {
		const DepotColours c = ColoursOf(look, d.clime, d.dry, d.seed);
		const int coat = look == DepotLook::Log ? 1 : look == DepotLook::Clay ? 2 : look == DepotLook::Steel ? 3 : look == DepotLook::Toy ? 4 : 0;
		Add(out.still, piece::ROAD_HALL_WOOD + coat, f, c.wall);
		Add(out.still, piece::ROAD_FRONT_WOOD + coat, f, c.wall);
		if (coat != 2) Add(out.still, coat >= 3 ? piece::ROAD_ROOF_ARCH : look == DepotLook::Hut ? piece::ROAD_ROOF_THATCH : piece::ROAD_ROOF_SHINGLE, f, coat >= 3 ? c.roof : PLAIN);
	}
	const bool low = d.local && look == DepotLook::Steel && d.clime == Clime::Hot && !d.dry; // A roof that floats leaves no wall for a large sign.
	Add(out.still, DiscOf(d.tram ? StopFor::Tram : StopFor::Bus), f.Moved({look == DepotLook::Brick ? .10 : .24, 0, low ? 6.05 : 7.55}), d.company, {1, 1, 1}, low ? 1.3 : 2.9);
	for (double k : {1.0, -1.0}) { Add(out.still, piece::WALL_LAMP, f.Moved({.18, k * (ROAD_DEPOT_DOOR / 2 + .25), 4.35}), PLAIN, {1, 1, 1}, 1.3); out.marks.push_back({Mark::Kind::Lamp, f.At({.8, k * (ROAD_DEPOT_DOOR / 2 + .25), 4.3}), 10}); }
	for (double x : {-3.65, -6.95, -10.25}) out.marks.push_back({Mark::Kind::Lamp, f.At({x, 0, 5.3}), 9});
	/* What stands beside the door. */
	if (!d.tram) Add(out.still, piece::FUEL_PUMP, f.Moved({1.35, -7.3, .02}), d.company);
	else Add(out.still, piece::BENCH, f.Moved({.55, -7.2, .02}));
	const int thing = r.Below(3);
	Add(out.still, thing == 0 ? piece::TYRE_STACK : thing == 1 ? piece::BARREL : piece::TUB, f.Moved({.85, 8.25, .02}).Turned(r.In(-1, 1)));
	if (r.Chance(.6)) Add(out.still, piece::FLAG_POLE, f.Moved({1.6, 8.5, 0}), PLAIN, {1, 1, 1}, .8);
	return out;
}

void PoseRoadDepotDoor(const RoadDepotArt &d, const Frame &gate, double open, std::vector<Placement> &out)
{
	const Frame f = gate.Moved({ROAD_DEPOT_WALL, 0, 0}).Turned(Pi);
	const double u = std::clamp(open, 0.0, 1.0), slide = u * u * (3 - 2 * u) * 3.36;
	for (double k : {1.0, -1.0}) Add(out, piece::ROAD_DEPOT_LEAF, f.Moved({-.56, k * (1.78 + slide), 0}), d.company);
}

/* ---- Stops. ---- */

namespace {

/** Something on the pavement: `x` metres from the edge of the road, and it looks at the road when `yaw` is 0. */
Frame OnPavement(const StopArt &t, double s, double x, double yaw = 0)
{
	Frame f = t.along(s);
	f.z = {0, 0, 1}; f.x = Norm({f.x.x, f.x.y, 0}); f.y = Cross(f.z, f.x);
	return f.Moved({x, 0, t.kerb}).Turned(Pi + yaw);
}
struct StopPlan { bool shelter; double deep, at, front; };
StopPlan PlanStop(const StopArt &t)
{
	const double wide = t.pavement + t.room, way = t.forward ? 1 : -1;
	StopPlan p;
	p.shelter = wide >= 2.2;
	p.deep = std::min(wide - .82, 2.0);          // Middle of the shelter.
	p.front = way * (t.length / 2 - 1.2);         // Where the front of a vehicle stops.
	p.at = way * (t.length / 2 - 5.0);
	return p;
}

} // namespace

StopLoad NextLoad(StopLoad was, int leader, double most, double own, int day)
{
	if (leader < 0) return was;
	if (was.kind < 0) return {leader, day, day};
	if (leader == was.kind || most < own * 1.5) was.held = day;
	return day - was.held >= 90 && day - was.chosen >= 365 ? StopLoad{leader, day, day} : was;
}

int LoadStopOf(Goods goods)
{
	switch (goods) {
		case Goods::Heap: return piece::LOAD_BUNKER;
		case Goods::Logs: case Goods::Stack: return piece::LOAD_RACK;
		case Goods::Tank: return piece::LOAD_TANK;
		case Goods::Animals: return piece::LOAD_CORRAL;
		case Goods::Safe: return piece::LOAD_VAULT;
		default: return piece::LOAD_SHED;
	}
}
namespace {
/** Its colour is that of the company, or of the heap in it. */
void AddLoadStop(std::vector<Placement> &out, Goods goods, V3 load, const Frame &f, V3 company) { Add(out, LoadStopOf(goods), f, goods == Goods::Heap ? load : company); }
}

int ShelterOf(int year, Clime clime, bool dry)
{
	const int world = PortLook(clime, dry);
	if (world >= 0 && (year < 1995 || clime == Clime::Toy)) return piece::SHELTER_LOG + world;
	return year >= 2008 ? piece::SHELTER_SLIM : year >= 1965 ? piece::STOP_SHELTER_GLASS : piece::STOP_SHELTER;
}

WorksLook BuildStop(const StopArt &t)
{
	WorksLook out;
	Random r(t.seed * 2 + 71);
	const StopPlan p = PlanStop(t);
	const double way = t.forward ? 1 : -1, narrow = std::min(.45, t.pavement * .4);
	/* The list of times looks away from the road, at who waits. */
	const Frame pole = OnPavement(t, p.front, narrow, Pi);
	Add(out.still, piece::STOP_POLE, pole, t.company);
	Add(out.still, DiscOf(t.what), pole.Moved({0, 0, 2.75}).Turned(Pi / 2), t.company);
	if (p.shelter) {
		const Frame f = OnPavement(t, p.at, p.deep);
		if (t.what == StopFor::Truck) AddLoadStop(out.still, t.goods, t.load, f, t.company); else Add(out.still, ShelterOf(t.year, t.clime, t.dry), f, t.company);
		out.marks.push_back({Mark::Kind::Lamp, f.At({.2, 0, 2.1}), 5});
	} else if (t.what != StopFor::Truck) Add(out.still, piece::BENCH, OnPavement(t, p.at, t.pavement - .35));
	const double back = p.at - way * 3.1, end = t.pavement + (p.shelter ? t.room : 0);
	if (t.what == StopFor::Truck) {
		Add(out.still, piece::LOAD_SCALE, OnPavement(t, back - way * .2, std::max(.65, end - .75)), t.company);
		Add(out.still, piece::HAND_TRUCK, OnPavement(t, back - way * 1.5, std::max(.5, end - .6), r.In(-.6, .6)));
		const int more = r.Below(t.pavement < 1.5 ? 2 : 3);
		Add(out.still, more == 0 ? piece::BARREL : more == 1 ? piece::CRATES : piece::SACK_LOAD, OnPavement(t, back - way * 2.7, std::max(.5, end - .55), r.Around(.3)), more == 2 ? Rgb(0xD9C08E) : PLAIN);
	} else {
		Add(out.still, piece::STOP_BIN, OnPavement(t, back + way * .3, std::max(.35, end - .45)), t.company);
		if (p.shelter && r.Chance(.5)) Add(out.still, piece::BENCH, OnPavement(t, back - way * 1.4, end - .42));
		if (p.shelter && r.Chance(.5)) Add(out.still, piece::TUB, OnPavement(t, back - way * 2.8, end - .5));
	}
	return out;
}

namespace {

/** One of the 12 things at a truck stop, in piles along the kerb. Every thing keeps its place when more come. */
void WaitingLoad(const StopArt &t, int i, bool there, Placement &out)
{
	/* How many lie on each other, how far apart the piles are along the kerb, and how a part of a wagon load becomes one that lies there. */
	struct Pile { int piece, high; double step, up; V3 stretch; };
	const Pile p = t.goods == Goods::Heap ? Pile{piece::HEAP_LOAD, 1, .72, 0, {.49, .24, .50}} : t.goods == Goods::Logs ? Pile{piece::LOG_LOAD, 4, 2.3, .32, {.55, .32, 1}} : t.goods == Goods::Stack ? Pile{piece::STACK_LOAD, 3, 1.35, .40, {.54, .36, 1}} : t.goods == Goods::Rolls ? Pile{piece::ROLL_LOAD, 1, .62, 0, {.50, .36, .55}} : t.goods == Goods::Tank ? Pile{piece::BARREL, 1, .62, 0, {.85, .85, .85}} : t.goods == Goods::Animals ? Pile{piece::LOAD_PIG, 1, .62, 0, {.75, .75, .75}} : t.goods == Goods::Safe ? Pile{piece::STRONG_BOX, 2, .80, .44, {.95, .95, .95}} : Pile{piece::SACK_LOAD, 3, .80, .28, {.56, .32, 1}};
	/* A pig is as long as three barrels. */
	if (!there || (t.goods == Goods::Animals && i % 3 != 0)) return;
	Random r(t.seed * 2 + 79 + static_cast<uint64_t>(i) * 131);
	const double way = t.forward ? 1 : -1, from = std::max(p.step / 2, t.goods == Goods::Animals ? .9 : 0.0);
	const double s = -way * (t.length / 2 - .3) + way * (from + i / p.high * p.step);
	/* x along the kerb. The upper ones lie a little askew. */
	const Frame f = OnPavement(t, s, std::clamp(t.pavement * .3, .40, .62));
	out.frame = f.Moved({0, 0, i % p.high * p.up}).Turned(Pi / 2 + (p.piece == piece::LOAD_PIG ? r.Below(2) * Pi + r.Around(.12) : r.Around(.03)));
	out.piece = p.piece; out.stretch = p.stretch;
	out.tint = t.goods == Goods::Tank || t.goods == Goods::Logs || t.goods == Goods::Animals ? PLAIN : t.load;
}

} // namespace

void PoseWaiting(const StopArt &t, int waiting, std::vector<Placement> &out)
{
	Random r(t.seed * 2 + 73);
	const StopPlan p = PlanStop(t);
	const double way = t.forward ? 1 : -1;
	std::vector<V3> used;
	for (int i = 0; i < STOP_WAITING; i++) {
		/* First below the roof, and then in a row along the kerb. */
		const bool inside = p.shelter && i < 4;
		const double s = inside ? p.at + (i - 1.5) * .85 + r.Around(.12) : p.at + way * (1.9 - (i - (p.shelter ? 4 : 0)) * .78) + r.Around(.15);
		const double x = inside ? p.deep - .22 + r.Around(.08) : std::min(.62, t.pavement * .5) + r.Around(.1), yaw = r.Around(.6);
		const int who = r.Below(4), box = r.Below(3);
		const V3 coat = CoatOf(r);
		const bool there = i < waiting;
		if (t.what == StopFor::Truck) {
			/* Boxes and barrels in the same places, on the free part of the pavement. */
			const bool narrow = t.pavement < 1.8; // Then all in one row.
			const double q = -way * (t.length / 2 - .8) + way * (narrow ? i : i % 6) * .62;
			if (t.goods != Goods::Crates && t.goods != Goods::Containers) {
				Add(out, -1, OnPavement(t, q, .5)); WaitingLoad(t, i, there, out.back());
				if (t.goods == Goods::Heap) { const Placement heap = out.back(); Add(out, there ? static_cast<int>(piece::LOAD_BOX) : -1, heap.frame, PLAIN, {.5, .5, .5}); } // A heap lies in a box.
				continue;
			}
			Add(out, there ? (box == 0 ? piece::BARREL : piece::CRATE_LOAD) : -1, OnPavement(t, q, i < 6 || narrow ? .5 : 1.15), box == 1 ? Rgb(0xD9B27C) : box == 2 ? Rgb(0xB98452) : PLAIN);
		} else { Add(out, there ? piece::WAITER_A + who : -1, OnPavement(t, s, x, yaw), coat); used.push_back({s, x, 0}); }
	}
	if (t.what == StopFor::Truck) return;
	/* Then all over the pavement, ever further from the roof. */
	used.push_back({p.front, std::min(.45, t.pavement * .4), 0}); // The pole.
	const WorksLook stop = BuildStop(t);
	const auto blocked = [&](V3 q) { return std::ranges::any_of(stop.still, [&](const Placement &o) { const V3 v = o.frame.o - q; return (o.piece == piece::BENCH || o.piece == piece::TUB || o.piece == piece::STOP_BIN) && std::hypot(v.x, v.y) < (o.piece == piece::BENCH ? 1.15 : .85); }); };
	const double reach = t.length / 2 + 8;
	for (int tries = 0, i = STOP_WAITING; i < waiting && tries < 4000; tries++) {
		const double s = p.at + r.Around(2.5 + tries * .04), x = r.In(.4, std::max(.5, t.pavement - .3)), yaw = r.Around(.9); const int who = r.Below(4); const V3 coat = CoatOf(r);
		if (std::abs(s) > reach || (std::abs(s - p.at) < 2.6 && x > p.deep - 1.2) || std::ranges::any_of(used, [&](const V3 &q) { return std::abs(q.x - s) < .5 && std::abs(q.y - x) < .45; })) continue;
		if (Len(t.along(s).o - t.along(s * .9).o) < std::abs(s) * .05) continue; // The road ends before that.
		if (blocked(OnPavement(t, s, x).o)) continue;
		used.push_back({s, x, 0}); Add(out, piece::WAITER_A + who, OnPavement(t, s, x, yaw), coat); i++;
	}
}

Shape PaintStop(const StopArt &t)
{
	Shape out;
	/* x is less than 0 on the road. */
	auto at = [&](double s, double x, double z) { const Frame f = t.along(s); return f.At({-x, 0, z}); };
	auto strip = [&](double s0, double s1, double x0, double x1, const Paint &p) {
		const int n = std::max(1, static_cast<int>(std::ceil((s1 - s0) / 2)));
		for (int i = 0; i < n; i++) { const double a = s0 + (s1 - s0) * i / n, b = s0 + (s1 - s0) * (i + 1) / n; out.Quad(at(a, x1, .012), at(a, x0, .012), at(b, x0, .012), at(b, x1, .012), p); }
	};
	const double h = t.length / 2;
	const Paint &p = t.what == StopFor::Truck ? White : Yellow;
	if (t.what == StopFor::Tram) { strip(-h, h, .12, .30, p); return out; } // Rails lie where the rest would be.
	strip(-h, h, 2.50, 2.62, p);
	for (double k : {-1.0, 1.0}) strip(k > 0 ? h - .12 : -h, k > 0 ? h : -h + .12, .15, 2.499, p);
	/* Zigzag along the kerb. */
	const int n = static_cast<int>(t.length / .9);
	for (int i = 0; i < n; i++) {
		const double a = -h + .3 + i * (t.length - .6) / n, b = a + (t.length - .6) / n, x0 = i % 2 ? .95 : .25, x1 = i % 2 ? .25 : .95;
		out.Quad(at(a, x0 + .12, .012), at(a, x0, .012), at(b, x1, .012), at(b, x1 + .12, .012), p);
	}
	return out;
}

/* ---- Yards with bays. ---- */

namespace {

constexpr double PITCH = 5;

struct YardPlan {
	const BayYardArt &a;
	int bays;
	/* As rv::ShapeOf: the bend, the lane along the front, both ends of the bays, and the lane at the back. */
	double bend, front, nose, tail, back, deep, first, length, last;
	explicit YardPlan(const BayYardArt &a) : a(a), bays(std::clamp(a.bays, 2, 10)), bend(a.tram ? 10 : 7), front(a.tram ? 9 : 2.5), nose(front + bend), tail(nose + (a.tram ? 28.5 : 19)), back(tail + bend), deep(back + 2.5), first(3 * bend), length(BayYardLong(bays, a.tram)), last(first + PITCH * (bays - 1)) {}
	/** `d` metres from the pavement and `u` along the road. It looks at the road, turned by `yaw` to the way out. */
	Frame At(double d, double u, double z = 0, double yaw = 0) const
	{
		Frame f;
		f.o = this->Point(d, u, z);
		f.x = this->a.corner.x * -1; f.z = {0, 0, 1}; f.y = Cross(f.z, f.x);
		const double side = Dot(f.y, this->a.corner.y) > 0 ? 1 : -1;
		return f.Turned(yaw * side);
	}
	V3 Point(double d, double u, double z) const { return this->a.corner.o + this->a.corner.x * d + this->a.corner.y * u + V3{0, 0, z}; }
};

} // namespace

WorksLook BuildBayYard(const BayYardArt &a)
{
	WorksLook out;
	const YardPlan p(a);
	Random r(a.seed * 2 + 91);
	const V3 wall = BricksOf(a.seed);
	const int world = PortLook(a.clime, a.dry);
	auto lamp = [&](const Frame &f, V3 at, double reach) { out.marks.push_back({Mark::Kind::Lamp, f.At(at), reach}); };
	const double shift = p.nose - 9.5; // Of the house and all around it, against a yard for buses.
	const std::vector<double> along_bay = a.tram ? std::vector<double>{-7.1, 7.1} : std::vector<double>{0};
	/* Islands on both sides of each bay. */
	for (int i = 0; i <= p.bays; i++) {
		const double u = p.first + (i - .5) * PITCH;
		const Frame f = p.At((p.nose + p.tail) / 2, u);
		for (double x : along_bay) Add(out.still, piece::BAY_ISLAND, f.Moved({x, 0, 0}));
		if (i < p.bays) {
			/* The sign of the bay to its left, for who comes in, stands at the head. */
			const Frame pole = p.At(p.nose + 1.6, u, .15, Pi / 2);
			Add(out.still, piece::STOP_POLE, pole, a.company);
			Add(out.still, DiscOf(a.truck ? StopFor::Truck : a.tram ? StopFor::Tram : StopFor::Bus), pole.Moved({0, 0, 2.75}).Turned(Pi / 2), a.company);
		}
		if (!a.truck) {
			if (!a.hall) for (double x : along_bay) { Add(out.still, piece::BAY_ROOF, f.Moved({x, 0, 0}), a.company); lamp(f, {x - 2.1, 0, 2.8}, 7); lamp(f, {x + 2.1, 0, 2.8}, 7); }
			if (a.tram) for (double x : {-9.9, 4.4}) if (r.Chance(.7)) Add(out.still, piece::BAY_BENCH, f.Moved({x, 0, .15}));
			for (double x : {-3.0, 2.2}) if (r.Chance(.75)) Add(out.still, piece::BAY_BENCH, f.Moved({x, 0, .15}));
			if (r.Chance(.6)) Add(out.still, piece::STOP_BIN, f.Moved({a.tram ? 12.6 : 5.4, .2, .15}), a.company);
			if (r.Chance(.5)) Add(out.still, piece::TUB, f.Moved({a.tram ? -13.6 : -6.6, 0, .15}));
		} else {
			if (i % 2 == 0) { Add(out.still, piece::STREET_LAMP, f.Moved({0, 0, .15}).Turned(Pi / 2)); lamp(f, {0, 0, 3.4}, 11); }
			for (double x : {-5.8, -3.6, 2.4, 4.6}) { const int what = r.Below(6); const double turn = r.Around(.3); if (what < 4) Add(out.still, what == 0 ? piece::CRATES : what == 1 ? piece::BARREL : what == 2 ? piece::HAND_TRUCK : piece::LOAD_SCALE, f.Moved({x, 0, .15}).Turned(turn), what == 3 ? a.company : PLAIN); }
		}
	}
	/* The house stands behind the bays, where nobody drives. */
	const double middle = p.last + 13.2;
	if (a.truck) {
		const Frame house = p.At(18, p.last + 12.5);
		if (world >= 0) {
			/* The store of its world is narrow and deep, so a shed for parcels stands beside it. */
			constexpr uint32_t WALLS[4][3] = {{0xA8703F, 0x9C3F30, 0xB98352}, {0xF1D9AC, 0xE8C48E, 0xF3E6C8}, {0x9FD0C2, 0xE8C36A, 0xE59A84}, {0xFFF6E4, 0xF7C9D8, 0xBFE3F2}};
			Add(out.still, piece::PORT_STORE_LOG + world, house.Moved({-6.0, 2.6, 0}), Rgb(WALLS[world][a.seed % 3])); lamp(house, {.6, 2.6, 3.5}, 7);
			AddLoadStop(out.still, a.goods, a.load, house.Moved({.4, -4.6, .1}), a.company); lamp(house, {.7, -4.6, 2.3}, 5);
			Add(out.still, piece::LOAD_SCALE, house.Moved({1.0, -1.9, .02}), a.company);
		} else {
		Add(out.still, piece::YARD_STORE, house, wall);
		for (double y : {-4.4, 0.0, 4.4}) lamp(house, {.9, y + 1.95, 3.7}, 7);
		for (int i = 0; i < 4; i++) { const double y = -6.2 + i * 3.9 + r.Around(.4), x = r.In(.5, 1.0); const int what = r.Below(3); Add(out.still, what == 0 ? piece::CRATES : what == 1 ? piece::BARREL : piece::HAND_TRUCK, house.Moved({x, y, .97})); }
		}
		Add(out.still, piece::CARGO, p.At(31.5, middle - 3));
	} else {
		const Frame house = p.At(15 + shift, middle);
		if (world >= 0) Add(out.still, piece::AIR_LODGE_LOG + world, house.Moved({-4.1, 0, 0}), a.company); else Add(out.still, piece::YARD_HOUSE, house, wall);
		lamp(house, {.6, -1.55, 2.8}, 6); lamp(house, {.6, 1.55, 2.8}, 6);
		for (double k : {-1.0, 1.0}) Add(out.still, piece::BENCH, house.Moved({.75, k * 3.7, .12}));
		Add(out.still, piece::KIOSK, p.At(14 + shift, p.last + 5.2, .12), a.company);
		Add(out.still, piece::FLAG_POLE, p.At(11.5 + shift, middle + 5.2, .1));
	}
	/* Trees and flowers behind the house. */
	for (int i = 0; i < 3; i++) { const double d = 32.5 + shift + r.Around(1.0) - (a.truck ? 0 : 3) + (i == 1 ? 1 : 0), u = p.last + 8.5 + i * 5 + (a.truck && i == 0 ? 1.5 : 0); const double turn = r.In(0, 6), size = r.In(.75, 1); Add(out.still, RoadTree(a.clime, a.dry, world < 0 ? 1 - i % 2 : i), p.At(d, u, .1, turn), PLAIN, {1, 1, 1}, size); }
	for (int i = 0; i < 7; i++) { const double d = r.In(25, 36.5) + shift, u = p.last + r.In(5.5, 20.5), turn = r.In(0, 6); const int what = r.Below(3); if (a.truck && d < (world >= 0 ? 31 : 28)) continue; Add(out.still, world == 1 ? (what == 0 ? piece::CLAY_JARS : piece::DUNE_GRASS) : what == 0 ? piece::BUSH : piece::FLOWERS, p.At(d, u, .1, turn)); }
	/* A hedge around it, and bollards beside the road between the way in and the way out. */
	const double from = 3.6, to = p.length - 3.6;
	const int along = static_cast<int>((to - from) / 1.6), deep = static_cast<int>((p.deep - 1.0) / 1.6);
	for (int i = 0; i < along; i++) Add(out.still, piece::HEDGE, p.At(p.deep - .45, from + (i + .5) * (to - from) / along, 0, Pi));
	for (int i = 0; i < deep; i++) for (double u : {from, to}) { const double d = 1.0 + (i + .5) * (p.deep - 2) / deep; if (u == from || d > p.nose - 3) Add(out.still, piece::HEDGE, p.At(d, u, 0, Pi / 2)); }
	const double b0 = 2 * p.bend, b1 = a.tram ? p.last + 13 : p.length - 24;
	for (double u = b0; u <= b1; u += 2.2) Add(out.still, piece::GUARD_POST, p.At(.35, u, 0));
	for (bool in : {true, false}) { const double u = in ? p.bend + 5.5 : p.last + 4.2; const Frame f = p.At(in ? 20.0 : 10.5 + shift, u, in ? 0 : .1, Pi / 2); Add(out.still, piece::STREET_LAMP, f); lamp(f, {0, 0, 3.4}, 11); }
	if (a.tram) {
		/* Posts at both ends of the bays carry wires across them, and those hold the wires of all bays. */
		for (double d : {p.nose + .75, p.tail - .75}) for (int i = 0; i < p.bays;) {
			const int n = std::min(p.bays - i, p.bays == 5 ? 5 : 4) - (p.bays - i == 5 ? 1 : 0), j = i + n; // Bays below one wire.
			const double u0 = p.first + (i - .5) * PITCH, u1 = p.first + (j - .5) * PITCH, wide = u1 - u0 - .36;
			const Frame mid = p.At(d, (u0 + u1) / 2);
			if (i == 0) Add(out.still, piece::TRAM_POST, p.At(d, u0, .1, Pi), a.company);
			Add(out.still, piece::TRAM_POST, p.At(d, u1, .1), a.company);
			Add(out.still, piece::TRAM_SPAN, mid, PLAIN, {1, wide, 1});
			for (int k = 0; k < n; k++) { const double y = (k + .5) * PITCH - (u1 - u0) / 2, q = y / wide, z = 5.62 + .73 * 4 * q * q; Add(out.still, piece::TRAM_HOLD, p.At(d, (u0 + u1) / 2 + y, TRAM_WIRE), PLAIN, {1, 1, z - TRAM_WIRE}); }
			i = j;
		}
		/* Something green between the road and the lane along the front. */
		for (int i = 0; i < 2 + p.bays; i++) { const double u = 23 + (i + .5) * (p.last - 11.5) / (2 + p.bays) , d = 4.3 + r.Around(.9), turn = r.In(0, 6); const int what = r.Below(3); if (u < p.last + 12) Add(out.still, world == 1 ? (what == 0 ? piece::CLAY_JARS : piece::DUNE_GRASS) : what == 0 ? piece::BUSH : piece::FLOWERS, p.At(d, u, .1, turn)); }
	}
	return out;
}

std::vector<WaitArt> WaitOnBays(const BayYardArt &a)
{
	const YardPlan p(a);
	const WorksLook yard = BuildBayYard(a);
	const double half = a.tram ? 13 : 6.6;
	std::vector<WaitArt> out;
	for (int i = 0; i < p.bays; i++) {
		/* Doors are on the right of a bus, so it is served from the island on that side. x towards the bay. */
		Frame f = p.At((p.nose + p.tail) / 2, p.first + (i + .5) * PITCH, .155);
		f.x = a.corner.y * -1; f.y = Cross(f.z, f.x);
		struct Thing { double s, half, wide; };
		std::vector<Thing> things;
		auto put = [&](double s, double half, double wide) { things.push_back({s, half, wide}); };
		for (const Placement &q : yard.still) {
			const V3 d = q.frame.o - f.o; const double s = Dot(d, f.y);
			if (q.piece == piece::BAY_ISLAND || std::abs(Dot(d, f.x)) > .8 || std::abs(s) > half + 2) continue;
			if (q.piece == piece::BAY_ROOF) { for (double x : {-4.2, 0.0, 4.2}) put(s + x, .15, .15); continue; }
			put(s, q.piece == piece::BAY_BENCH ? 1.0 : q.piece == piece::CRATES || q.piece == piece::HAND_TRUCK || q.piece == piece::LOAD_SCALE ? .6 : .35, .62);
		}
		/* The columns of a hall, see BuildHall. Its depth is that of the islands. */
		if (a.hall) for (double k : {-.4, 0.0, .4}) put(k * (p.tail - p.nose), .35, .4);
		WaitArt w;
		w.along = [f](double s) { return f.Moved({0, s, 0}); };
		w.from = -half; w.to = half; w.seed = a.seed * 16 + i;
		/* Who gets off walks .56 m from the bus, so nobody waits there. */
		w.goods = 0; w.stand0 = .02; w.stand1 = .3;
		w.taken = [things = std::move(things)](double s, double x, double room) { return std::ranges::any_of(things, [&](const Thing &t) { return std::abs(s - t.s) < t.half + room && std::abs(x) < t.wide + room; }); };
		out.push_back(std::move(w));
	}
	return out;
}

Shape PaveBayYard(const BayYardArt &a)
{
	Shape s;
	Paint lawn = Mown; lawn.rgb = LawnColour(a.clime, a.dry);
	const YardPlan p(a);
	auto rect = [&](double d0, double d1, double u0, double u1, double z, const Paint &c) {
		/* Upwards for both sides of the road. */
		const V3 q[] = {p.Point(d0, u0, z), p.Point(d1, u0, z), p.Point(d1, u1, z), p.Point(d0, u1, z)};
		if (Cross(q[1] - q[0], q[2] - q[0]).z > 0) s.Quad(q[0], q[1], q[2], q[3], c); else s.Quad(q[3], q[2], q[1], q[0], c);
	};
	auto face = [&](V3 q0, V3 q1, V3 q2, V3 q3, const Paint &c) { if (Cross(q1 - q0, q2 - q0).z > 0) s.Quad(q0, q1, q2, q3, c); else s.Quad(q3, q2, q1, q0, c); };
	const double u0 = 3, u1 = p.length - 3;
	/* The first metre follows the road. */
	const int n = static_cast<int>(std::ceil((u1 - u0) / 2));
	auto edge = [&](int i) { return u0 + (u1 - u0) * i / n; };
	auto high = [&](double u) { return a.road ? a.road(u) : 0.0; };
	for (int i = 0; i < n; i++) face(p.Point(0, edge(i), high(edge(i)) + .01), p.Point(1, edge(i), .01), p.Point(1, edge(i + 1), .01), p.Point(0, edge(i + 1), high(edge(i + 1)) + .01), Asphalt);
	rect(1, p.deep, u0, u1, .01, Asphalt);
	/* Lawn beside the way in and behind the last bay, with a kerb. */
	auto raised = [&](double d0, double d1, double v0, double v1, const Paint &c) {
		rect(d0 + .15, d1 - .15, v0 + .15, v1 - .15, .10, c);
		rect(d0, d0 + .15, v0, v1, .12, Kerb); rect(d1 - .15, d1, v0, v1, .12, Kerb); rect(d0 + .15, d1 - .15, v0, v0 + .15, .12, Kerb); rect(d0 + .15, d1 - .15, v1 - .15, v1, .12, Kerb);
		const V3 c0[] = {p.Point(d0, v0, .12), p.Point(d1, v0, .12), p.Point(d1, v1, .12), p.Point(d0, v1, .12)};
		const V3 mid = (c0[0] + c0[2]) * .5;
		for (int i = 0; i < 4; i++) { V3 x = c0[i], y = c0[(i + 1) % 4]; const V3 down{0, 0, -.13}; if (Dot(Cross(y - x, V3{0, 0, 1}), (x + y) * .5 - mid) < 0) std::swap(x, y); s.Quad(x + down, y + down, y, x, Kerb); }
	};
	raised((a.truck ? 28.5 : 23.2) + p.nose - 9.5, p.deep - .1, p.last + 4.6, u1 - .1, lawn);
	if (!a.truck) raised(p.nose - 1, p.nose + 13.5, p.last + 4.2, u1 - .1, Paving);
	/* Lines: one on each side of a bay, where its front stops, and arrows. */
	for (int i = 0; i < p.bays; i++) {
		const double u = p.first + i * PITCH;
		if (!a.tram) for (double k : {-1.0, 1.0}) rect(p.nose - .4, p.tail, u + k * 1.52 - .05, u + k * 1.52 + .05, .02, White);
		rect(p.nose - .7, p.nose - .4, u - 1.57, u + 1.57, .02, Yellow);
	}
	auto arrow = [&](double d, double u, double dd, double du) {
		auto q = [&](double f, double side) { return p.Point(d + dd * f - du * side, u + du * f + dd * side, .021); };
		face(q(-1.2, -.09), q(.2, -.09), q(.2, .09), q(-1.2, .09), White);
		const V3 t0 = q(.2, -.35), t1 = q(1.1, 0), t2 = q(.2, .35); if (Cross(t1 - t0, t2 - t0).z > 0) s.Tri(t0, t1, t2, White); else s.Tri(t2, t1, t0, White);
	};
	if (a.tram) { raised(1.4, 7.1, 21, p.last + 13, lawn); return s; }
	arrow(12, 7, 1, 0); arrow(26, 7, 1, 0); arrow(p.back, 15, 0, 1);
	for (int i = 0; i < p.bays; i++) arrow(p.nose - 3.2, p.first + i * PITCH, -1, 0);
	arrow(p.front, p.last + 9, 0, 1);
	return s;
}

/* ---- One bay beside the lane. ---- */

double LayEdge(const LayArt &a, double u)
{
	/* A vehicle is 1.3 m to the side of its way, and its corners swing out a bit in the bends. */
	const double slope = (a.half + LAY_DEEP / 2 - a.lane) / 12, start = a.lane + LAY_DEEP / 2 - a.half;
	auto line = [&](double v) { v = std::min(v, LAY_LONG - v); return std::clamp(start + (v - 2.5) * slope, 0.0, LAY_DEEP); };
	double all = 0;
	for (int i = -4; i <= 4; i++) all += line(u + i * .25);
	return all / 9;
}
StopArt StopOf(const LayArt &a)
{
	StopArt t;
	t.what = a.truck ? StopFor::Truck : StopFor::Bus;
	const double way = a.forward ? 1 : -1, middle = way * (LAY_STAND - 9.5 - LAY_LONG / 2);
	t.along = [along = a.along, middle](double s) { return along(middle + s).Moved({LAY_DEEP, 0, 0}); };
	t.length = 19; t.pavement = a.side; t.kerb = .14; t.forward = a.forward; t.year = a.year; t.clime = a.clime; t.dry = a.dry; t.company = a.company; t.seed = a.seed; t.goods = a.goods; t.load = a.load;
	return t;
}
Shape PaveLay(const LayArt &a)
{
	Shape s;
	const double way = a.forward ? 1 : -1, all = a.side + LAY_DEEP;
	auto at = [&](double u, double x, double z) { return a.along(way * (u - LAY_LONG / 2)).At({x, 0, z}); };
	auto face = [&](V3 q0, V3 q1, V3 q2, V3 q3, const Paint &c) { if (a.forward) s.Quad(q0, q1, q2, q3, c); else s.Quad(q3, q2, q1, q0, c); };
	/* Where people get in there is a kerb, also beside a road without one. */
	auto high = [&](double u) { const double t = std::clamp(LayEdge(a, u) / LAY_DEEP * 1.25, 0.0, 1.0); return a.kerb + (std::max(a.kerb, .14) - a.kerb) * t * t * (3 - 2 * t); };
	std::vector<double> cuts;
	for (double u = 0; u < LAY_LONG - .5; u += (u < 17.9 || u > LAY_LONG - 18.2) ? 1 : 2) cuts.push_back(u);
	cuts.push_back(LAY_LONG);
	for (size_t i = 0; i + 1 < cuts.size(); i++) {
		const double u = cuts[i], v = cuts[i + 1], d = LayEdge(a, u), e = LayEdge(a, v), h = high(u), g = high(v), rim = std::min(.15, a.side * .2);
		if (d > 1e-6 || e > 1e-6) face(at(u, 0, 0), at(u, d, 0), at(v, e, 0), at(v, 0, 0), Asphalt);
		face(at(u, d, 0), at(u, d, h), at(v, e, g), at(v, e, 0), Kerb);
		face(at(u, d, h), at(u, d + rim, h), at(v, e + rim, g), at(v, e, g), Kerb);
		face(at(u, d + rim, h), at(u, d + a.side, h), at(v, e + a.side, g), at(v, e + rim, g), Paving);
		if (d < LAY_DEEP - 1e-6 || e < LAY_DEEP - 1e-6) face(at(u, d + a.side, h), at(u, all, h), at(v, all, g), at(v, e + a.side, g), Mown);
		face(at(u, all, h), at(u, all, -.5), at(v, all, -.5), at(v, all, g), Kerb.Times(.85));
	}
	/* Broken line between the bay and the lane. */
	for (double u = 7; u < LAY_LONG - 7.5; u += 2) face(at(u, -.05, .012), at(u, .07, .012), at(u + 1, .07, .012), at(u + 1, -.05, .012), White);
	const Shape paint = PaintStop(StopOf(a));
	s.triangles.insert(s.triangles.end(), paint.triangles.begin(), paint.triangles.end());
	return s;
}
WorksLook BuildLay(const LayArt &a)
{
	const StopArt t = StopOf(a);
	WorksLook out = BuildStop(t);
	Random r(a.seed * 2 + 95);
	const double way = a.forward ? 1 : -1;
	/** `u` metres from the way in, and `x` from the edge of the road. */
	auto place = [&](double u, double x, double yaw = 0) { Frame f = a.along(way * (u - LAY_LONG / 2)); f.z = {0, 0, 1}; f.x = Norm({f.x.x, f.x.y, 0}); f.y = Cross(f.z, f.x); const double d = LayEdge(a, u) / LAY_DEEP; return f.Moved({x, 0, a.kerb + (std::max(a.kerb, .14) - a.kerb) * std::min(1.0, d * 1.25)}).Turned(Pi + yaw); };
	const double all = a.side + LAY_DEEP;
	if (a.side < 2.2) {
		/* No room for a shelter behind the bay, but there is where it gets narrow again, a few steps from the door. */
		const Frame f = place(LAY_STAND + 9.2, all - .95);
		if (a.truck) AddLoadStop(out.still, a.goods, a.load, f, a.company); else Add(out.still, ShelterOf(a.year, a.clime, a.dry), f, a.company);
		out.marks.push_back({Mark::Kind::Lamp, f.At({.2, 0, 2.1}), 5});
	}
	/* A lamp behind the bay, and something green beside both ends. */
	const Frame lamp = place(19.4, all - .25);
	if (a.side >= 2.2) { Add(out.still, piece::STREET_LAMP, lamp); out.marks.push_back({Mark::Kind::Lamp, lamp.At({0, 0, 3.4}), 11}); }
	for (double u : {4.3, 6.4, 8.6, LAY_LONG - 7.4, LAY_LONG - 5.3, LAY_LONG - 3.2}) { const double room = LAY_DEEP - LayEdge(a, u), size = r.In(.65, .85), turn = r.In(0, 6); const int what = r.Below(3); if (room > 1.9 && (a.side >= 2.2 || u < 20 || u > LAY_LONG - 5)) Add(out.still, what == 0 ? piece::BUSH : piece::FLOWERS, place(u, all - 1.05, turn), PLAIN, {1, 1, 1}, size); }
	return out;
}

/* ---- Traffic lights. ---- */

RoadLightArt::Show ShowOf(bool green, double seconds)
{
	const bool moment = seconds < 1.3;
	return green ? (moment ? RoadLightArt::Show::RedAmber : RoadLightArt::Show::Green) : moment ? RoadLightArt::Show::Amber : RoadLightArt::Show::Red;
}

namespace {

const V3 LENS_ON[] = {Rgb(0x4CFF9A), Rgb(0xFFB43A), Rgb(0xFF4A38)}, LENS_OFF[] = {Rgb(0x1E4A34), Rgb(0x57431C), Rgb(0x55201B)};
/** Whether green, amber and red are on, from low to high. */
bool Lit(RoadLightArt::Show show, int lens)
{
	using Show = RoadLightArt::Show;
	return lens == 0 ? show == Show::Green : lens == 1 ? show == Show::Amber || show == Show::RedAmber : show == Show::Red || show == Show::RedAmber;
}
/** Heads of a light: beside the road, and above it. */
std::vector<Frame> Heads(const RoadLightArt &a, const Frame &f)
{
	const double k = a.left_hand ? -1 : 1;
	std::vector<Frame> out{f.Moved({.09, k * .55, a.kerb + 2.55})};
	if (a.wide) out.push_back(f.Moved({.10, k * (.55 - 4.6), a.kerb + 4.85}));
	return out;
}

} // namespace

void PoseRoadLight(const RoadLightArt &a, const Frame &f, std::vector<Placement> &out)
{
	const double k = a.left_hand ? -1 : 1;
	const Frame foot = f.Moved({0, k * .55, a.kerb});
	/* Three looks follow in the same order: pole, arm and head. */
	const int look = a.toy ? piece::ROAD_LIGHT_POLE_TOY : a.year < 1960 ? piece::ROAD_LIGHT_POLE_OLD : a.year >= 2005 ? piece::ROAD_LIGHT_POLE_SLIM : piece::ROAD_LIGHT_POLE;
	Add(out, look, foot);
	if (a.wide) {
		/* The arm goes to -y. For the other side it is turned around, and it looks the same from both sides. */
		Add(out, look + 1, a.left_hand ? foot.Turned(Pi) : foot);
	}
	for (const Frame &h : Heads(a, f)) {
		Add(out, look + 2, h);
		for (int i = 0; i < 3; i++) Add(out, piece::ROAD_LENS, h.Moved({.165, 0, .15 + i * .30}), Lit(a.show, i) ? LENS_ON[i] : LENS_OFF[i]);
	}
}

std::vector<Mark> MarksOf(const RoadLightArt &a, const Frame &f)
{
	std::vector<Mark> out;
	for (const Frame &h : Heads(a, f)) for (int i = 0; i < 3; i++) if (Lit(a.show, i)) out.push_back({Mark::Kind::Lamp, h.At({.35, 0, .15 + i * .30}), 4});
	return out;
}

void PaintWait(const RoadLightArt &a, const Frame &f, double width, Shape &out)
{
	const double k = a.left_hand ? -1 : 1, y0 = std::min(-k * .15, -k * (width - .15)), y1 = std::max(-k * .15, -k * (width - .15));
	out.Quad(f.At({.05, y0, .012}), f.At({.45, y0, .012}), f.At({.45, y1, .012}), f.At({.05, y1, .012}), White);
}

/* ---- Trams. ---- */

void PaveTramRails(std::span<const V3> line, TramBed bed, Shape &out)
{
	static const Paint steel = Made(Surface::Metal, 0xA9A6A0, .3), groove = Made(Surface::Plain, 0x23252A, .9), stone = Made(Surface::Stone, 0x8D8078, .9), stone2 = Made(Surface::Stone, 0x867A72, .9);
	std::vector<V3> p;
	for (const V3 &q : line) if (p.empty() || Len(q - p.back()) > .02) p.push_back(q);
	if (p.size() < 2) return;
	std::vector<V3> side(p.size());
	for (size_t i = 0; i < p.size(); i++) {
		V3 d{};
		if (i > 0) d = d + Norm(p[i] - p[i - 1]);
		if (i + 1 < p.size()) d = d + Norm(p[i + 1] - p[i]);
		side[i] = Norm(Cross({0, 0, 1}, d));
	}
	double at = 0;
	auto strip = [&](size_t i, double y0, double y1, double z, const Paint &paint, double t0 = 0, double t1 = 1) {
		auto q = [&](double t, double y) { return Mix(p[i] + side[i] * y, p[i + 1] + side[i + 1] * y, t) + V3{0, 0, z}; };
		out.Quad(q(t0, y0), q(t1, y0), q(t1, y1), q(t0, y1), paint);
	};
	for (size_t i = 0; i + 1 < p.size(); i++) {
		for (double k : {1.0, -1.0}) {
			/* The rail, and the groove for the edge of the wheel on its inner side. Rails lie higher, so that they look whole where they cross. */
			strip(i, k > 0 ? .735 : -.805, k > 0 ? .805 : -.735, .018, steel);
			strip(i, k > 0 ? .690 : -.735, k > 0 ? .735 : -.690, .014, groove);
		}
		if (bed == TramBed::Setts) {
			/* Bands of stones. */
			const double l = Len(p[i + 1] - p[i]);
			const int n = std::max(1, static_cast<int>(std::lround(l / .5)));
			for (int j = 0; j < n; j++) strip(i, -1.15, 1.15, .007, (static_cast<int>(at / .5) + j) % 2 ? stone : stone2, static_cast<double>(j) / n, static_cast<double>(j + 1) / n);
			at += l;
		}
	}
}

void HangTramWire(std::span<const V3> line, std::vector<Placement> &out)
{
	const V3 up{0, 0, TRAM_WIRE};
	for (size_t i = 0; i + 1 < line.size();) {
		/* As far as it stays within 3 cm of the line. */
		size_t j = i + 1;
		while (j + 1 < line.size() && Len(line[j + 1] - line[i]) < 14) {
			const V3 d = Norm(line[j + 1] - line[i]);
			bool near = true;
			for (size_t m = i + 1; m <= j && near; m++) near = Len(Cross(line[m] - line[i], d)) < .03;
			if (!near) break;
			j++;
		}
		const double l = Len(line[j] - line[i]);
		if (l > .01) {
			Frame f; f.o = line[i] + up; f.x = (line[j] - line[i]) * (1 / l); f.y = Norm(Cross({0, 0, 1}, f.x)); f.z = Cross(f.x, f.y);
			Add(out, piece::TRAM_LINE, f, PLAIN, {l, 1, 1});
		}
		i = j;
	}
}

std::vector<Placement> BuildTramPosts(const TramPostArt &a)
{
	std::vector<Placement> out;
	const double length = a.to - a.from, reach = a.half + .5;
	if (length < 2) return out;
	const int n = std::max(1, static_cast<int>(std::ceil(length / 28)));
	for (int i = 0; i < n; i++) {
		/* The best free place near where it should be. */
		const double middle = a.from + (i + .5) * length / n;
		double s = middle;
		bool ok = !a.free || a.free(s);
		for (double off = 1; !ok && off < length / n / 2; off += 1) for (double k : {1.0, -1.0}) if (!ok && a.free(middle + k * off)) { s = middle + k * off; ok = true; }
		if (!ok) continue;
		Frame f = a.along(s);
		f.z = {0, 0, 1}; f.y = Norm(Cross(f.z, f.x)); f.x = Cross(f.y, f.z);
		for (double k : {1.0, -1.0}) Add(out, piece::TRAM_POST, f.Moved({0, k * reach, 0}).Turned(k > 0 ? Pi : 0), a.colour);
		const double wide = 2 * (reach - .18);
		Add(out, piece::TRAM_SPAN, f, PLAIN, {1, wide, 1});
		for (double y : a.tracks) { const double u = y / wide, z = 5.62 + .73 * 4 * u * u; Add(out, piece::TRAM_HOLD, f.Moved({0, y, TRAM_WIRE}), PLAIN, {1, 1, z - TRAM_WIRE}); }
	}
	return out;
}

std::vector<V3> TramDepotLine(V3 on, V3 way, const Frame &gate, double pavement)
{
	way.z = 0; way = Norm(way);
	const V3 end = gate.At({3, 0, .02}), flat{end.x - on.x, end.y - on.y, 0};
	const double pull = Len(flat) * .45;
	const V3 p1 = on + way * pull, p2 = end - gate.x * pull;
	std::vector<V3> out;
	for (int i = 0; i <= 28; i++) {
		const double u = i / 28.0, v = 1 - u;
		V3 p = on * (v * v * v) + p1 * (3 * v * v * u) + p2 * (3 * v * u * u) + end * (u * u * u);
		/* Up at the kerb, not slowly before it. */
		const double deep = Dot(p - gate.o, gate.x), share = std::clamp((deep + pavement + 1) / .5, 0.0, 1.0);
		p.z = on.z + (end.z - on.z) * share;
		out.push_back(p);
	}
	return out;
}

/* ---- To look at. ---- */

std::vector<Placement> SampleRoadside(int which, Shape &body)
{
	std::vector<Placement> out;
	/* A street along x with its middle at y = 0, and pavements. */
	const Paint line = White;
	const double L = which >= 3 ? 60 : 45;
	auto flat = [&](double x0, double x1, double y0, double y1, double z, const Paint &p) { body.Quad({x0, y0, z}, {x1, y0, z}, {x1, y1, z}, {x0, y1, z}, p); };
	flat(-L, L, -4, 4, 0, Asphalt);
	for (double k : {1.0, -1.0}) { flat(-L, L, k > 0 ? 4.15 : -6.4, k > 0 ? 6.4 : -4.15, .14, Paving); flat(-L, L, k > 0 ? 4 : -4.15, k > 0 ? 4.15 : -4, .14, Kerb); if (k > 0) body.Quad({-L, 4, 0}, {-L, 4, .14}, {L, 4, .14}, {L, 4, 0}, Kerb); else body.Quad({-L, -4, 0}, {L, -4, 0}, {L, -4, .14}, {-L, -4, .14}, Kerb); }
	for (double x = -L; x < L; x += 4) flat(x, x + 1.8, -.06, .06, .008, line);
	const V3 green = Rgb(0x2F6B5E), red = Rgb(0xC23B2C), blue = Rgb(0x2E5E93), gold = Rgb(0xE0A02E);
	auto keep = [&](const WorksLook &l) { out.insert(out.end(), l.still.begin(), l.still.end()); };
	auto drive = [&](Road road, V3 company, V3 front, V3 way, double doors = 0) { RoadArt v; v.road = road; v.company = company; v.doors = doors; std::vector<V3> holds; for (double h : HoldsOf(road)) holds.push_back(front - way * h); PoseRoad(v, holds, 1, out); };
	Frame up; up.x = {0, 1, 0}; up.y = {-1, 0, 0}; // Into the ground on the side of +y.
	auto wait = [&](const BayYardArt &a) {
		const Waiting all[] = {a.truck ? Waiting{Goods::Crates, Rgb(0xD9B27C), 4} : Waiting{Goods::People, {1, 1, 1}, 4}, a.truck ? Waiting{Goods::Sacks, Rgb(0xE6D9B8), 3} : Waiting{Goods::People, {1, 1, 1}, 0}};
		for (const WaitArt &w : WaitOnBays(a)) for (const Placement &p : BuildWaiting(w, all)) out.push_back(p);
	};
	if (which == 10) {
		/* The shelter of each world and of our time, with its lamp. */
		for (int i = 0; i < 5; i++) {
			StopArt t; t.year = i == 4 ? 2015 : 1930; t.clime = std::array{Clime::Cold, Clime::Hot, Clime::Hot, Clime::Toy, Clime::Mild}[i]; t.dry = i == 1; t.company = std::array{green, red, blue, gold, green}[i]; t.seed = 11 + i;
			const double at = -24 + i * 12.0; t.along = [at](double s) { Frame f; f.o = {at - s, 4, 0}; f.x = {0, 1, 0}; f.y = {-1, 0, 0}; return f; };
			keep(BuildStop(t)); PoseWaiting(t, 4, out);
			Add(out, LampOf(t.year, t.clime), up.Moved({4.6, -at + 6.6, .14}));
		}
	} else if (which == 11) {
		/* Cars since the year 2000, and those of the toy world. */
		for (int i = 0; i < 8; i++) {
			const bool toy = i > 4; const double x = -14 + (i % 4) * 7.5 + (i > 3 ? 2 : 0), y = i > 3 ? 2 : -2, way = i > 3 ? -1 : 1; std::vector<V3> holds; for (double h : CAR_HOLDS) holds.push_back({x + way * (2.2 - h), y, 0});
			/* In 2040 there are these five beside each other: round, tall, small, parcels and by itself. */
			PoseCar(static_cast<uint8_t>(toy ? std::array{0, 25, 5}[i - 5] : std::array{15, 1, 42, 38, 9}[i]), 2040, holds, .3, out, toy);
		}
	} else if (which >= 12 && which <= 19) {
		/* Yards of the other worlds: four for buses and four for trucks. */
		BayYardArt a; a.truck = which >= 16; a.bays = 4; a.company = a.truck ? gold : green; a.seed = 3; const int world = (which - 12) % 4;
		a.clime = std::array{Clime::Cold, Clime::Hot, Clime::Hot, Clime::Toy}[world]; a.dry = world == 1;
		a.corner = up; a.corner.o = {BayYardLong(4) / 2, 6.4, .14}; keep(BuildBayYard(a)); wait(a); const Shape ground = PaveBayYard(a); body.triangles.insert(body.triangles.end(), ground.triangles.begin(), ground.triangles.end());
	} else if (which >= 20 && which <= 22) {
		/* Crossings: gates that are open, gates that are shut, and those of the toy world. */
		body.triangles.clear(); flat(-L, L, -4, 4, 0, Asphalt); for (double k : {-1.0, 1.0}) flat(-L, L, k > 0 ? 4 : -6.4, k > 0 ? 6.4 : -4, .10, Paving);
		CrossingArt c; c.road = [](double s) { Frame f; f.o = {s, 0, 0}; return f; }; c.tracks = {-2.25, 2.25}; c.year = which == 22 ? 1950 : 1910; c.toy = which == 22;
		for (double x : c.tracks) { flat(x - 1.6, x + 1.6, -60, -6.4, -.05, Asphalt); flat(x - 1.6, x + 1.6, 6.4, 60, -.05, Asphalt); for (double k : {-.75, .75}) body.Beam({x + k, -60, -.02}, {x + k, 60, -.02}, {1, 0, 0}, .07, .1, Made(Surface::Metal, 0x9A9590, .35)); }
		for (const Placement &p : BuildCrossing(c)) out.push_back(p);
		PoseCrossing(c, which == 20 ? 0 : 1, .2, out);
	} else if (which == 23) {
		/* Truck stops for all kinds of cargo. */
		constexpr struct { Goods goods; uint32_t load; } ALL[] = {{Goods::Heap, 0x35353A}, {Goods::Logs, 0xFFFFFF}, {Goods::Stack, 0xE0B47A}, {Goods::Tank, 0xFFFFFF}, {Goods::Animals, 0xFFFFFF}, {Goods::Safe, 0xE0B040}, {Goods::Sacks, 0xE6D9B8}};
		for (int i = 0; i < 7; i++) {
			StopArt t; t.what = StopFor::Truck; t.goods = ALL[i].goods; t.load = Rgb(ALL[i].load); t.company = std::array{green, red, blue, gold}[i % 4]; t.seed = 21 + i;
			const double at = -48 + i * 16.0; t.along = [at](double s) { Frame f; f.o = {at - s, 4, 0}; f.x = {0, 1, 0}; f.y = {-1, 0, 0}; return f; };
			keep(BuildStop(t)); PoseWaiting(t, 9, out);
		}
	} else if (which == 24) {
		/* Traffic lights of each time and of the toy world. */
		for (int i = 0; i < 4; i++) for (bool wide : {false, true}) { RoadLightArt t; t.year = std::array{1930, 1980, 2010, 1950}[i]; t.toy = i == 3; t.wide = wide; t.show = wide ? RoadLightArt::Show::Green : RoadLightArt::Show::Red; Frame f; f.o = {-12.0 + i * 6 + (wide ? 30 : 0), 4, 0}; f.x = {-1, 0, 0}; f.y = {0, -1, 0}; t.left_hand = true; PoseRoadLight(t, f, out); }
	} else if (which <= 1) {
		int i = 0;
		for (double x : {-13.0, 13.0}) {
			RoadDepotArt d; d.tram = which == 1; d.company = i ? red : green; d.seed = i ? 5 : 2; if (d.tram) { Frame g = up; g.o = {x, 6.4, .14}; const std::vector<V3> l = TramDepotLine({x + 9, 2, 0}, {-1, 0, 0}, g, 2.4); PaveTramRails(l, TramBed::None, body); HangTramWire(l, out); std::vector<V3> along; for (int j = -10; j <= 10; j++) along.push_back({x + j * 1.3, 2, 0}); PaveTramRails(along, TramBed::None, body); HangTramWire(along, out); }
			Frame gate = up; gate.o = {x, 6.4, .14};
			keep(BuildRoadDepot(d, gate)); PoseRoadDepotDoor(d, gate, i ? .35 : 1, out);
			i++;
		}
		drive(which ? Road::Linden : Road::Dragonfly, green, {-13, 8.0, .14}, {0, 1, 0});
	} else if (which == 2) {
		int i = 0;
		for (const auto &[what, x, year] : {std::tuple{StopFor::Bus, -18.0, 1930}, {StopFor::Bus, 0.0, 1990}, {StopFor::Truck, 18.0, 1950}}) {
			StopArt t; t.what = what; t.year = year; t.company = i == 0 ? green : i == 1 ? blue : gold; t.seed = 4 + i;
			const double at = x; t.along = [at](double s) { Frame f; f.o = {at - s, 4, 0}; f.x = {0, 1, 0}; f.y = {-1, 0, 0}; return f; };
			keep(BuildStop(t)); PoseWaiting(t, i == 0 ? 6 : i == 1 ? 10 : 5, out);
			const Shape paint = PaintStop(t); body.triangles.insert(body.triangles.end(), paint.triangles.begin(), paint.triangles.end());
			i++;
		}
	} else if (which == 5) {
		/* A street crosses it at x = 0. Trams go along both, and round the corner. */
		for (double k : {1.0, -1.0}) { const double y0 = k > 0 ? 6.4 : -L, y1 = k > 0 ? L : -6.4; flat(-4, 4, y0, y1, 0, Asphalt); for (double q : {1.0, -1.0}) flat(q > 0 ? 4 : -6.4, q > 0 ? 6.4 : -4, y0, y1, .14, Paving); flat(-4, 4, k > 0 ? 4 : -6.4, k > 0 ? 6.4 : -4, .145, Asphalt); }
		auto rails = [&](std::vector<V3> l, TramBed bed) { PaveTramRails(l, bed, body); HangTramWire(l, out); };
		auto straight = [](V3 a, V3 b) { std::vector<V3> l; const int n = static_cast<int>(Len(b - a) / 2); for (int i = 0; i <= n; i++) l.push_back(Mix(a, b, i / double(n))); return l; };
		const double Z = .0;
		for (double k : {1.0, -1.0}) { rails(straight({-L, k * 2, Z}, {-7, k * 2, Z}), TramBed::Setts); rails(straight({-7, k * 2, Z}, {7, k * 2, Z}), TramBed::None); rails(straight({7, k * 2, Z}, {L, k * 2, Z}), TramBed::Setts); rails(straight({k * 2, -L, Z}, {k * 2, -7, Z}), TramBed::Setts); }
		for (double r : {5.0, 9.0}) { std::vector<V3> l; for (int i = 0; i <= 16; i++) { const double t = Pi / 2 * i / 16; l.push_back({7 - r * std::cos(t), -7 + r * std::sin(t), Z}); } rails(l, TramBed::None); }
		for (double x : {-1.0, 1.0}) { TramPostArt t; const double side = x; t.along = [side](double s) { Frame f; f.o = {side * s, 0, 0}; return f; }; t.from = 8; t.to = L; const std::vector<Placement> p = BuildTramPosts(t); out.insert(out.end(), p.begin(), p.end()); }
		for (int i = 0; i < 4; i++) { RoadLightArt t; t.wide = i == 2; t.show = i % 2 ? RoadLightArt::Show::Red : i == 0 ? RoadLightArt::Show::Green : RoadLightArt::Show::Amber; Frame f = Frame{}.Turned(i * Pi / 2).Moved({7.2, 4, 0}); PoseRoadLight(t, f, out); PaintWait(t, f, 4, body); }
		drive(Road::Linden, red, {22, 2, 0}, {-1, 0, 0}); drive(Road::SilverBirch, green, {-12, -2, 0}, {1, 0, 0}); drive(Road::Firefly, blue, {-2, 26, 0}, {0, -1, 0});
	} else if (which >= 7 && which <= 9) {
		/* The road is drawn again, as wide as it is. */
		body.triangles.clear();
		LayArt a; a.seed = which; a.company = which == 8 ? red : green; a.year = which == 9 ? 1990 : 1950;
		if (which == 8) { a.half = 3.6; a.side = 1.2; a.kerb = .02; a.lane = 1.75; } else if (which == 9) { a.half = 7; a.side = 3; a.lane = 5.25; }
		const Paint &beside = which == 8 ? Mown : Paving;
		flat(-L, L, -a.half, a.half, 0, Asphalt);
		if (which == 9) { for (double y : {-.14, .14}) flat(-L, L, y - .05, y + .05, .008, line); }
		for (double x = -L; x < L; x += 4) for (double y : which == 9 ? std::vector<double>{-3.5, 3.5} : std::vector<double>{0}) flat(x, x + 1.8, y - .06, y + .06, .008, line);
		flat(-L, L, -a.half - a.side, -a.half, a.kerb, beside);
		for (double k : {-1.0, 1.0}) flat(k > 0 ? LAY_LONG / 2 : -L, k > 0 ? L : -LAY_LONG / 2, a.half, a.half + a.side, a.kerb, beside);
		a.along = [half = a.half](double s) { Frame f; f.o = {-s, half, 0}; f.x = {0, 1, 0}; f.y = {-1, 0, 0}; return f; };
		keep(BuildLay(a)); PoseWaiting(StopOf(a), 7, out);
		const Shape ground = PaveLay(a); body.triangles.insert(body.triangles.end(), ground.triangles.begin(), ground.triangles.end());
		drive(which == 8 ? Road::Dragonfly : Road::Swallowtail, a.company, {LAY_LONG / 2 - LAY_STAND, a.half + LAY_DEEP / 2, 0}, {-1, 0, 0}, 1);
		drive(Road::Firefly, blue, {-6, a.lane, 0}, {-1, 0, 0});
	} else {
		BayYardArt a; a.truck = which == 4; a.tram = which == 6; a.bays = which == 4 ? 4 : 5; a.company = which == 4 ? gold : green; a.seed = 3;
		const double long_ = BayYardLong(a.bays, a.tram);
		a.corner = up; a.corner.o = {long_ / 2, 6.4, .14};
		keep(BuildBayYard(a)); wait(a); const Shape ground = PaveBayYard(a); body.triangles.insert(body.triangles.end(), ground.triangles.begin(), ground.triangles.end());
		if (a.tram) {
			/* The ways of rv::BayLine. */
			auto at = [&](double d, double u) { return V3{long_ / 2 - u, 6.4 + d, .15}; };
			const double R = 10, last = 30 + 5.0 * (a.bays - 1);
			auto way = [&](std::vector<std::pair<double, double>> c, double bend) { // Corners in d and u, with round bends.
				std::vector<V3> l; V3 from = at(c[0].first, c[0].second);
				auto line = [&](V3 to) { const int n = std::max(1, static_cast<int>(Len(to - from) / 2)); for (int i = 0; i <= n; i++) l.push_back(Mix(from, to, i / static_cast<double>(n))); from = to; };
				for (size_t i = 1; i + 1 < c.size(); i++) { const V3 q = at(c[i].first, c[i].second), x = Norm(q - at(c[i - 1].first, c[i - 1].second)), y = Norm(at(c[i + 1].first, c[i + 1].second) - q); const double turn = std::acos(std::clamp(Dot(x, y), -1.0, 1.0)), cut = bend * std::tan(turn / 2); line(q - x * cut); const V3 side = Norm(y - x * Dot(x, y)), middle = q - x * cut + side * bend; for (int k = 1; k <= 12; k++) { const double t = turn * k / 12; l.push_back(middle - side * (bend * std::cos(t)) + x * (bend * std::sin(t))); } from = l.back(); }
				line(at(c.back().first, c.back().second)); PaveTramRails(l, TramBed::None, body); HangTramWire(l, out);
			};
			const double lane = -4.4;
			for (int i = 0; i < a.bays; i++) { const double u = 30 + 5.0 * i; way({{lane, 0}, {lane, R}, {57.5, R}, {57.5, u}, {19, u}}, R); way({{47.5, u}, {9, u}, {9, last + 10}}, R); }
			way({{9, last + 10}, {9, last + 15}, {lane, last + 39}, {lane, long_}}, 15);
		}
		const Road buses[] = {Road::Dragonfly, Road::Swallowtail, Road::Firefly, Road::Ladybird}, trams[] = {Road::Linden, Road::SilverBirch, Road::Linden}, trucks[] = {Road::Bison, Road::Mammoth, Road::Ox, Road::Donkey};
		for (int i = 0; i < 3; i++) drive(a.truck ? trucks[i] : a.tram ? trams[i] : buses[i], i == 1 ? red : a.company, {long_ / 2 - (a.tram ? 30 : 21) - PITCH * (i + (i > 1)), 6.4 + (a.tram ? 19 : 9.5), .15}, {0, -1, 0}, 1);
	}
	return out;
}

std::vector<Placement> SampleDepots(int which, Shape &body)
{
	struct Case { int year; Clime clime; bool dry; };
	constexpr Case ALL[] = {{1950, Clime::Mild, true}, {1900, Clime::Mild, true}, {1950, Clime::Cold, true}, {1950, Clime::Hot, true}, {1950, Clime::Hot, false}, {2010, Clime::Mild, true}, {1950, Clime::Toy, true}};
	std::vector<Placement> out;
	const Paint land = Made(Surface::Plain, 0xA9B878, .95);
	body.Quad({-150, -80, -.05}, {150, -80, -.05}, {150, 90, -.05}, {-150, 90, -.05}, land);
	const V3 company[] = {Rgb(0x2F6B5E), Rgb(0xC23B2C), Rgb(0x2E5E93), Rgb(0xE0A02E)};
	int n = 0;
	for (int i = 0; i < 7; i++) {
		if (which >= 0 && i != which) continue;
		const double x = which >= 0 ? 0 : (n++ - 3) * 34.0;
		const Case &c = ALL[i];
		Frame f; f.x = {0, -1, 0}; f.y = {1, 0, 0};
		DepotArt d; d.year = c.year; d.clime = c.clime; d.dry = c.dry; d.varied = true; d.seed = 3 + i; d.company = company[i % 4];
		f.o = {x + 10, 0, 0};
		const WorksLook a = BuildDepot(d, f); out.insert(out.end(), a.still.begin(), a.still.end()); PoseDoors(d, f, 0, i % 2 ? .1 : 1, out);
		for (double k : {-.75, .75}) body.Box({x + 10 + k - .04, -14, .0}, {x + 10 + k + .04, 22, .15}, Made(Surface::Metal, 0x9A9590, .35), .01);
		RoadDepotArt b; b.year = c.year; b.clime = c.clime; b.dry = c.dry; b.varied = true; b.seed = 13 + i; b.tram = i % 2 != 0; b.company = company[(i + 1) % 4];
		Frame g; g.o = {x - 8, -2.2, 0}; g.x = {0, 1, 0}; g.y = {-1, 0, 0};
		const WorksLook e = BuildRoadDepot(b, g); out.insert(out.end(), e.still.begin(), e.still.end()); PoseRoadDepotDoor(b, g, i % 2 ? 1 : .3, out);
	}
	return out;
}

} // namespace rv::art
