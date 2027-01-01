// Riverfold: rules for light at night.
#include "rvart/night.h"
#include <algorithm>
#include <array>
#include <map>

namespace rv::art {

namespace {

constexpr V3 PLAIN{1, 1, 1}, WARM{1, .78, .5}, HEAD{1, .88, .68}, FIRE{1, .42, .12};
constexpr double AHEAD_SIDE = .24, AHEAD_HIGH = .13; ///< Tangents where a headlight has lost most of its strength.

struct Bulb { int piece; V3 at; double reach; V3 colour = WARM; };
/** Lamps in the models, at the glass. Two arms of one lamp count once. Small lamps that only show a place, such as along a runway, are not here. */
constexpr Bulb BULBS[] = {
	{piece::STREET_LAMP, {0, 0, 2.95}, 11}, {piece::TALL_LAMP, {-1.7, 0, 7.9}, 18}, {piece::LAMP_OIL, {0, 0, 2.35}, 7}, {piece::LAMP_TOY, {-.62, 0, 3.0}, 12}, {piece::LAMP_SWAN, {-1.0, 0, 4.55}, 13}, {piece::LAMP_SLIM, {-.95, 0, 4.95}, 14}, {piece::LAMP_FLAT, {-.85, 0, 5.1}, 14, {1, .93, .82}}, {piece::WALL_LAMP, {.40, 0, -.18}, 6}, {piece::PLATFORM_LAMP, {0, 0, 3.0}, 11}, {piece::PARAPET_LAMP, {0, 0, 1.55}, 11},
	{piece::CANOPY, {0, 2.5, 2.70}, 7}, {piece::CANOPY_SLIM, {0, 2.5, 2.65}, 7}, {piece::STAIRS, {0, 12.16, 8.2}, 6}, {piece::STAIRS_COLD, {0, 11.3, 7.5}, 6}, {piece::STAIRS_DESERT, {0, 12.16, 8.2}, 6}, {piece::STAIRS_RAIN, {0, 11.3, 7.5}, 6}, {piece::STAIRS_TOY, {0, 12.16, 8.2}, 6}, {piece::SHOP_WINDOW, {.9, 0, 1.3}, 5}, {piece::SHOP_FLOWERS, {.9, 0, 1.3}, 5}, {piece::SHOP_HATS, {.9, 0, 1.3}, 5}, {piece::SHOP_BOOKS, {.9, 0, 1.3}, 5}, {piece::SHOP_TOYS, {.9, 0, 1.3}, 5},
	{piece::MOUTH_ROAD, {.9, -8.7, 4.2}, 8}, {piece::MOUTH_ROAD, {.9, 8.7, 4.2}, 8}, {piece::LINING_TRACK, {0, 0, 6.6}, 10}, {piece::LINING_ROAD, {0, 0, 6.4}, 10}, {piece::LINING_DOUBLE, {0, 0, 7.0}, 11},
	{piece::COACH_GATE, {-.55, 0, 2.2}, 5}, {piece::CRANE_TOP, {.74, 0, 2.1}, 8}, {piece::FURNACE, {0, 5.4, .8}, 15, FIRE}, {piece::PORT_LEGS, {0, 0, 7.7}, 15}, {piece::BANK_FRONT, {3.0, -6.15, 2.7}, 6}, {piece::BANK_FRONT, {3.0, 6.15, 2.7}, 6},
	{piece::WATCHTOWER, {0, 0, 9.0}, 11}, {piece::BASE_DOOR, {.7, 0, 2.45}, 5}, {piece::STONE_PORCH, {1.5, 0, 3.0}, 7}, {piece::PORTICO, {2.0, 0, 5.6}, 11}, {piece::MODERN_BASE + 2, {.9, 0, 3.2}, 6},
	{piece::LIGHT_MAST, {.7, 0, 16}, 45}, {piece::BANDSTAND, {0, 0, 4.7}, 9}, {piece::AD_COLUMN, {0, 0, 2.94}, 5},
	{piece::HARBOUR_LIGHT, {0, 0, 7.0}, 30}, {piece::HARBOUR_SHED, {6.5, 0, 3.4}, 7}, {piece::HARBOUR_STORE, {6.5, 0, 3.4}, 7},
	{piece::PORT_STORE_LOG, {6.6, 0, 3.4}, 7}, {piece::PORT_STORE_CLAY, {6.6, 0, 3.4}, 7}, {piece::PORT_STORE_HUT, {6.6, 0, 3.4}, 7}, {piece::PORT_STORE_TOY, {6.6, 0, 3.4}, 7},
	{piece::FIELD_BAY_LOG, {.8, -2, 4.0}, 9}, {piece::FIELD_BAY_LOG, {-20.8, 2, 4.0}, 9}, {piece::FIELD_BAY_CLAY, {.8, -2, 4.0}, 9}, {piece::FIELD_BAY_CLAY, {-20.8, 2, 4.0}, 9}, {piece::FIELD_BAY_HUT, {.8, -2, 4.0}, 9}, {piece::FIELD_BAY_HUT, {-20.8, 2, 4.0}, 9}, {piece::FIELD_BAY_TOY, {.8, -2, 4.0}, 9}, {piece::FIELD_BAY_TOY, {-20.8, 2, 4.0}, 9},
	{piece::RIG_LAMP, {-1.2, 0, 4.6}, 11}, {piece::RIG_HOUSE, {9.5, 0, 2.6}, 7}, {piece::RAMP_MAST, {.8, 0, 13.7}, 40},
	{piece::TERMINAL_TOWN, {.8, -2, 4.0}, 9}, {piece::TERMINAL_TOWN, {-20.8, 2, 4.0}, 9}, {piece::TERMINAL_CITY, {1.4, 0, 3.9}, 10}, {piece::TERMINAL_CITY, {-21.4, 0, 3.9}, 10}, {piece::TERMINAL_PORCH, {1.8, 0, 3.0}, 8},
	{piece::HANGAR_SMALL, {1.4, 0, 10.6}, 25}, {piece::HANGAR_MIDDLE, {1.4, 0, 15.1}, 32}, {piece::HANGAR_LARGE, {1.4, 0, 20.6}, 40},
	{piece::ROAD_DEPOT_HALL, {-6.95, 0, 5.4}, 12}, {piece::ROAD_HALL_WOOD, {-6.95, 0, 5.4}, 12}, {piece::ROAD_HALL_LOG, {-6.95, 0, 5.4}, 12}, {piece::ROAD_HALL_CLAY, {-6.95, 0, 5.4}, 12}, {piece::ROAD_HALL_STEEL, {-6.95, 0, 5.4}, 12}, {piece::ROAD_HALL_TOY, {-6.95, 0, 5.4}, 12}, {piece::FUEL_PUMP, {0, 0, 1.96}, 4}, {piece::STOP_SHELTER, {.3, 0, 2.2}, 5}, {piece::STOP_SHELTER_GLASS, {.3, 0, 2.4}, 5}, {piece::LOAD_SHED, {.4, 0, 2.3}, 6}, {piece::LOAD_RACK, {.3, -.9, 2.3}, 6}, {piece::LOAD_TANK, {-.14, 1.78, 2.3}, 6}, {piece::LOAD_CORRAL, {.1, -1.1, 2.1}, 6}, {piece::LOAD_VAULT, {.74, -1.3, 1.7}, 6},
	{piece::STATION_BLOCKS, {2.9, 0, 3.4}, 9}, {piece::STATION_BLOCKS, {-4.1, 0, 3.4}, 9}, {piece::STATION_GLOBES, {4.4, 0, 2.9}, 8}, {piece::STATION_GLOBES, {-4.7, 0, 2.9}, 8},
	{piece::BAY_ROOF, {0, 0, 2.85}, 7}, {piece::YARD_HOUSE, {.8, 0, 3.0}, 7}, {piece::YARD_STORE, {.7, -2.45, 3.8}, 7}, {piece::YARD_STORE, {.7, 4.2, 3.8}, 7}, {piece::POWER_HUT, {1.4, -1.30, 2.2}, 5},
	{piece::LEAF_HOUSE, {1.8, -.98, 2.2}, 6}, {piece::LEAF_HOUSE_WOOD, {1.8, -.98, 2.2}, 6}, {piece::LIGHT_TOWER, {3.5, 0, 2.3}, 6}, {piece::LIGHT_TOWER_BANDS, {3.5, 0, 2.3}, 6}, {piece::LIGHT_TOWER_BRICK, {3.5, 0, 2.3}, 6}, {piece::LIGHT_TOWER_STONE, {3.5, 0, 2.3}, 6},
	{piece::LIGHT_HOME, {3.6, -.9, 2.0}, 5}, {piece::MAST_HUT, {2.4, -.8, 2.2}, 5}, {piece::STATION_GLASS, {-5, -5.75, 6.9}, 12}, {piece::STATION_GLASS, {-5, 5.75, 6.9}, 12}, {piece::TOLL_HOUSE, {1.4, .95, 2.0}, 5}, {piece::DOOR_SHAFT, {2.7, 0, 2.7}, 6}, {piece::HALL_BEAM, {0, 0, -.6}, 9},
};
/** Large panes at the street, and how high above the origin the light comes out. A shop window has a lamp of its own already. */
constexpr struct { int piece; double high; } PANES[] = {{piece::BASE_SHOP, 1.6}, {piece::MODERN_BASE + 3, 1.6}, {piece::GLASS_BASE, 1.8}, {piece::GLASS_DOOR, 1.8}, {piece::WIDE_WINDOW, 1.0}};

float OrderOf(V3 at)
{
	uint64_t seed = 0;
	for (double v : {at.x, at.y, at.z}) seed = seed * 0x100000001B3ull ^ static_cast<uint64_t>(std::llround(v * 10));
	return static_cast<float>(Random(seed).Unit());
}
double Soft(double a, double b, double x) { const double t = std::clamp((x - a) / (b - a), 0.0, 1.0); return t * t * (3 - 2 * t); }
/** Axes with x along `way`. */
Frame Along(V3 at, V3 way) { Frame f; f.o = at; f.x = Norm(way); f.y = Norm(std::abs(f.x.z) > .99 ? Cross({0, 1, 0}, f.x) : Cross({0, 0, 1}, f.x)); f.z = Cross(f.x, f.y); return f; }
V3 Spot(const Placement &p, V3 at) { return p.frame.At({at.x * p.stretch.x * p.scale, at.y * p.stretch.y * p.scale, at.z * p.stretch.z * p.scale}); }

void Glow(NightPose &out, int piece, const Frame &f, V3 at, double size) { out.parts.push_back({piece, f.Moved(at), size, PLAIN}); }
/** Light in the air and on the ground before a vehicle. `down`: metres that the beam falls for each metre. */
void Ahead(NightPose &out, V3 at, V3 way, double reach, double down, double thick)
{
	const Frame f = Along(at, V3{way.x, way.y, way.z} + V3{0, 0, -down});
	out.parts.push_back({piece::HEAD_BEAM, f, 1, PLAIN, {reach * .55, thick, thick}});
	NightLight l;
	l.kind = NightLight::Kind::Always; l.ahead = true; l.at = at; l.way = f.x; l.colour = HEAD; l.reach = reach; l.order = 0;
	out.lights.push_back(l);
}

} // namespace

double CandelaOf(const NightLight &light) { return LAMP_CANDELA * light.reach * light.reach / (LAMP_REACH * LAMP_REACH); }
double RadiusOf(const NightLight &light) { return light.ahead ? light.reach : light.reach * 1.6; }

void LampsOf(std::span<const Placement> still, std::span<const Mark> marks, std::vector<NightLight> &out, double share)
{
	static const std::multimap<int, const Bulb *> bulbs = [] { std::multimap<int, const Bulb *> all; for (const Bulb &b : BULBS) all.insert({b.piece, &b}); return all; }();
	const size_t before = out.size();
	auto add = [&](V3 at, double reach, V3 colour, NightLight::Kind kind) {
		NightLight l;
		l.at = at; l.reach = reach; l.colour = colour; l.kind = kind; l.order = OrderOf(at);
		out.push_back(l);
	};
	for (const Placement &p : still) {
		if (p.piece < 0) continue;
		const auto [from, to] = bulbs.equal_range(p.piece);
		for (auto i = from; i != to; ++i) {
			const Bulb &b = *i->second;
			add(Spot(p, b.at), b.reach, b.colour, b.piece == piece::FURNACE ? NightLight::Kind::Always : NightLight::Kind::Lamp);
		}
	}
	const size_t pieces = out.size();
	for (const Mark &m : marks) {
		if (m.kind == Mark::Kind::Flame) { add(m.at, 12 + 8 * m.size, FIRE, NightLight::Kind::Always); continue; }
		if (m.kind != Mark::Kind::Lamp || m.size < 3.5) continue; // Smaller ones only show where something is.
		bool there = false;
		for (size_t i = before; i < pieces && !there; i++) there = Len(out[i].at - m.at) < std::max(2.0, .3 * m.size);
		if (!there) add(m.at, m.size, WARM, NightLight::Kind::Lamp);
	}
	if (share < 1) out.erase(std::remove_if(out.begin() + static_cast<std::ptrdiff_t>(before), out.end(), [&](const NightLight &l) { return l.kind == NightLight::Kind::Always || std::fmod(l.order * 7.31, 1.0) >= share; }), out.end());
}

void SpillOf(std::span<const Placement> still, std::vector<NightLight> &out)
{
	struct Stretch { V3 sum, way; int count; };
	std::vector<Stretch> all;
	for (const Placement &p : still) for (const auto &pane : PANES) {
		if (p.piece != pane.piece) continue;
		const V3 at = p.frame.o + V3{0, 0, pane.high};
		Stretch *near = nullptr;
		for (Stretch &s : all) if (Dot(s.way, p.frame.x) > .9 && Len(s.sum * (1.0 / s.count) - at) < 3.6) { near = &s; break; }
		if (near == nullptr) all.push_back({at, p.frame.x, 1});
		else { near->sum = near->sum + at; near->count++; }
	}
	for (const Stretch &s : all) {
		NightLight l;
		l.kind = NightLight::Kind::Window; l.at = s.sum * (1.0 / s.count) + s.way * 1.1; l.way = s.way; l.colour = {1, .72, .40}; l.reach = 4.5 + .5 * std::min(s.count, 4); l.order = OrderOf(l.at);
		out.push_back(l);
	}
}

/* ---- Vehicles. ---- */

void LightCar(Car car, const Frame &body, V3 ahead, bool first, bool last, NightPose &out)
{
	V3 sum;
	int count = 0;
	for (const CarMark &m : MarksOf(car)) {
		const bool front = Dot(body.Way(m.way), ahead) > 0;
		if (m.kind == CarMark::Kind::Front) { if (front) { Glow(out, first ? piece::GLOW_WHITE : -1, body, m.at, m.size * 1.2); sum = sum + m.at; count++; } }
		if (m.kind == CarMark::Kind::Rear) { if (!front) Glow(out, last ? piece::GLOW_RED : -1, body, m.at, m.size * 1.2); }
	}
	if (count == 0) return;
	const size_t lights = out.lights.size();
	Ahead(out, body.At(sum * (1.0 / count)), ahead, 45, .035, 1);
	if (!first) { out.parts.back().piece = -1; out.lights.resize(lights); }
}

void LightRoad(const RoadArt &art, std::span<const V3> holds, bool backwards, NightPose &out)
{
	const RoadFrames frames = FramesOf(art, holds);
	const V3 ahead = backwards ? -frames.part[0].x : frames.part[0].x;
	V3 sum;
	int count = 0;
	for (const RoadMark &m : MarksOf(art)) {
		if (m.kind != RoadMark::Kind::Front) continue;
		const Frame &f = frames.part[m.part];
		if (Dot(f.Way(m.way), ahead) <= 0) continue;
		sum = sum + f.At(m.at); count++;
	}
	if (count > 0) Ahead(out, sum * (1.0 / count), ahead, 28, .05, .8);
}

void LightCar(std::span<const V3> holds, NightPose &out)
{
	const Frame f = CarFrame(holds);
	Ahead(out, f.At({-.08, 0, .68}), f.x, 24, .045, .65);
}

void LightBoat(Boat boat, const Frame &frame, NightPose &out)
{
	for (const BoatMark &m : MarksOf(boat)) {
		using K = BoatMark::Kind;
		if (m.kind == K::Mast || m.kind == K::Left || m.kind == K::Right) Glow(out, m.kind == K::Mast ? piece::GLOW_WHITE : m.kind == K::Left ? piece::GLOW_RED : piece::GLOW_GREEN, frame, m.at, std::clamp(m.size, .12, .4));
		if (m.kind != K::Inside) continue;
		/* The light of its windows on deck and on the water beside it. */
		NightLight l;
		l.kind = NightLight::Kind::Always; l.at = frame.At(m.at + V3{0, 0, 1}); l.colour = {1, .72, .40}; l.reach = std::clamp(m.size * 1.5, 4.0, 14.0);
		out.lights.push_back(l);
	}
}

void LightPlane(Plane plane, const Frame &frame, bool landing, NightPose &out)
{
	V3 sum;
	int count = 0;
	for (const PlaneMark &m : MarksOf(plane)) if (m.kind == PlaneMark::Kind::Landing) { sum = sum + m.at; count++; }
	if (count == 0) return;
	const size_t lights = out.lights.size();
	Ahead(out, frame.At(sum * (1.0 / count)), frame.x, 80, .06, 1.4);
	if (!landing) { out.parts.back().piece = -1; out.lights.resize(lights); }
}

/* ---- What to draw. ---- */

bool IsLit(const NightLight &light, const NightNow &now)
{
	return light.kind == NightLight::Kind::Always ? now.lamps > 0 : light.order * .98 + .01 < (light.kind == NightLight::Kind::Window ? now.windows : now.lamps);
}

Placement PoolOf(const NightLight &light, double share)
{
	Placement p;
	p.piece = light.ahead ? piece::LIGHT_AHEAD : piece::LIGHT_POOL;
	if (light.ahead) p.frame = Along(light.at, light.way);
	else p.frame.o = light.at;
	p.scale = RadiusOf(light);
	p.tint = light.colour * share;
	return p;
}

V3 PoolAt(const Placement &pool, V3 at, V3 normal)
{
	/* Keep this the same as M_Pool in NIGHT.md. */
	const V3 d = at - pool.frame.o;
	const V3 p = V3{Dot(d, pool.frame.x), Dot(d, pool.frame.y), Dot(d, pool.frame.z)} * (1 / pool.scale);
	const double d2 = Dot(p, p), n = std::clamp(-Dot(Norm(d), normal), 0.0, 1.0);
	double w = std::clamp(1 - d2 * d2, 0.0, 1.0);
	w *= w;
	if (pool.piece == piece::LIGHT_POOL) return pool.tint * (29 * w * n * Soft(.5, .12, p.z) / (d2 + .0008));
	if (p.x <= 0) return {};
	const double y = p.y / p.x / AHEAD_SIDE, z = p.z / p.x / AHEAD_HIGH;
	return pool.tint * (220 * w * (.3 + .7 * n) * std::exp(-y * y - z * z) / (d2 + .02));
}

NightPlan PlanNight(std::span<const NightLight> lights, V3 eye, const NightNow &now, const NightBudget &budget)
{
	NightPlan plan;
	struct Near { double d; int i; };
	std::vector<Near> round, all;
	for (int i = 0; i < static_cast<int>(lights.size()); i++) {
		const NightLight &l = lights[i];
		if (!IsLit(l, now)) continue;
		const double d = Len(l.at - eye), end = budget.far * std::clamp(l.reach / LAMP_REACH, .35, 2.5);
		if (d >= end) continue;
		/* A large lamp counts as nearer. */
		const Near n{d / std::clamp(l.reach / LAMP_REACH, .5, 3.0), i};
		all.push_back(n);
		if (!l.ahead) round.push_back(n);
	}
	auto nearer = [](const Near &a, const Near &b) { return a.d < b.d || (a.d == b.d && a.i < b.i); };
	const size_t real = std::min<size_t>(static_cast<size_t>(std::max(0, budget.real)), round.size());
	/* Where the real lights end. There they have given everything to their pools, so nothing jumps when another one gets its turn. */
	double edge = 1e9;
	if (round.size() > real) { std::nth_element(round.begin(), round.begin() + static_cast<std::ptrdiff_t>(real), round.end(), nearer); edge = round[real].d; }
	std::vector<double> given(lights.size(), 0);
	std::sort(round.begin(), round.begin() + static_cast<std::ptrdiff_t>(real), nearer);
	for (size_t k = 0; k < real; k++) {
		const double share = edge > 1e8 ? 1 : 1 - Soft(.6 * edge, .97 * edge, round[k].d);
		if (share <= 0) continue;
		given[round[k].i] = share;
		plan.real.push_back({round[k].i, share});
	}
	const size_t most = static_cast<size_t>(std::max(0, budget.pools));
	double last = 1e9;
	if (all.size() > most) { std::nth_element(all.begin(), all.begin() + static_cast<std::ptrdiff_t>(most), all.end(), nearer); last = all[most].d; all.resize(most); }
	for (const Near &n : all) {
		const NightLight &l = lights[n.i];
		const double end = budget.far * std::clamp(l.reach / LAMP_REACH, .35, 2.5);
		const double share = (1 - given[n.i]) * (1 - Soft(.7 * end, end, Len(l.at - eye))) * (last > 1e8 ? 1 : 1 - Soft(.8 * last, last, n.d));
		if (share > .004) plan.pools.push_back(PoolOf(l, share));
	}
	return plan;
}

bool LitAllNight(int i)
{
	auto in = [i](int a, int b) { return i >= a && i <= b; };
	return in(piece::KESTREL, piece::GRAIN_WAGON) || in(piece::CRICKET, piece::TRAILER) || in(piece::HAZEL_TRAM, piece::OAK_TRAM) || in(piece::MOLEHILL, piece::LARKSPUR) || in(piece::VAN_WAGON, piece::SWIFT_COACH) || in(piece::OTTER, piece::STURGEON) || in(piece::DANDELION, piece::HOVERFLY) || in(piece::SPARROW, piece::DOVE_NOSE) || in(piece::STAG_BEETLE, piece::MARLIN) || in(piece::HERON, piece::BEAM_STABLE) || in(piece::MOONBEAM, piece::GLIDE_STABLE) || in(piece::TOY_AXLE, piece::WHIRLIGIG) || in(piece::TOY_BUTTONS, piece::TOY_METEOR) || i == piece::AIRSHIP || i == piece::SUBMARINE;
}

/* ---- The models. ---- */

namespace {

/** Hides everything where the light can come, seen from inside: it draws also when the camera stands in it. */
void Inwards(Shape &s, const Paint &p, std::span<const std::array<double, 2>> rings, int sides, bool along)
{
	auto at = [&](size_t i, int k) { const double a = 2 * Pi * k / sides, r = rings[i][0], h = rings[i][1]; return along ? V3{h, r * std::cos(a), r * .72 * std::sin(a)} : V3{r * std::cos(a), r * std::sin(a), h}; };
	for (size_t i = 0; i + 1 < rings.size(); i++) for (int k = 0; k < sides; k++) {
		const V3 a = at(i, k), b = at(i, k + 1), c = at(i + 1, k + 1), d = at(i + 1, k);
		if (rings[i][0] > 0) s.Tri(a, d, b, p);
		if (rings[i + 1][0] > 0) s.Tri(b, d, c, p);
	}
}

} // namespace

void MakeNight(Shape &s, int index)
{
	if (index == piece::LIGHT_POOL) {
		/* A ball of radius 1 without its top, where the light has faded. A street lamp stands .2 above the ground in it. */
		constexpr std::array<double, 2> rings[] = {{0, -1.03}, {.56, -.94}, {.92, -.62}, {1.05, -.26}, {1.05, .22}, {.94, .5}, {0, .5}};
		Inwards(s, Made(Surface::Lamp, 0xFFFFFF, .9), rings, 12, false);
	} else if (index == piece::LIGHT_AHEAD) {
		constexpr std::array<double, 2> rings[] = {{0, 0}, {.24, .45}, {.40, .80}, {.36, 1.0}, {0, 1.0}};
		Inwards(s, Made(Surface::Lamp, 0xFFF4DC, .9), rings, 12, true);
	} else if (index == piece::HEAD_BEAM) {
		/* Light in the air, 1 m long and thin: stretch it. Much fainter than the beam of a lighthouse. */
		constexpr int N = 24, M = 24;
		constexpr double R0 = .16, R1 = 1.5;
		const Paint light = Made(Surface::Lamp, 0xFFEBC4, .6);
		for (int i = 0; i < M; i++) {
			const double u = static_cast<double>(i) / M, v = static_cast<double>(i + 1) / M, x0 = u * u, x1 = v * v, m = (x0 + x1) / 2, w0 = R0 + x0 * (R1 - R0), w1 = R0 + x1 * (R1 - R0);
			const Paint p = light.Times(.9 * (1 - m) * (1 - m) / (1 + 2 * m));
			for (int k = 0; k < N; k++) {
				auto at = [&](int j, double x, double w) { const double t = 2 * Pi * j / N; return V3{x, w * std::cos(t), w * std::sin(t)}; };
				auto n = [&](int j) { const double t = 2 * Pi * j / N; return V3{0, std::cos(t), std::sin(t)}; };
				s.Quad({at(k, x0, w0), at(k + 1, x0, w0), at(k + 1, x1, w1), at(k, x1, w1)}, {n(k), n(k + 1), n(k + 1), n(k)}, p);
			}
		}
	}
}

/* ---- Samples. ---- */

std::vector<Placement> SampleNight(int which, std::vector<NightLight> &lights, Shape &body)
{
	std::vector<Placement> out;
	NightPose night;
	if (which == 0) {
		out = SampleStreet(5, 7);
		SpillOf(out, lights);
		/* Traffic on both sides of the street, which runs along y. */
		auto drive = [&](double x, double y, double way, std::span<const double> holds, auto &&put) {
			std::vector<V3> at;
			for (double h : holds) { const double q = y - way * h; at.push_back({x, q, SampleGround(x, q) + .03}); }
			put(at);
		};
		RoadArt bus; bus.road = Road::Ladybird;
		drive(1.5, 14, 1, HoldsOf(bus.road), [&](const std::vector<V3> &at) { PoseRoad(bus, at, 3, out); LightRoad(bus, at, false, night); });
		int look = 3;
		for (auto [x, y, way] : {std::array<double, 3>{-1.5, 22, -1}, {-1.5, 41, -1}, {1.5, 36, 1}}) drive(x, y, way, CAR_HOLDS, [&](const std::vector<V3> &at) { PoseCar(static_cast<uint8_t>(look), 1955, at, 2, out); look += 5; LightCar(at, night); });
	} else {
		/* Two trains that pass each other on straight tracks. */
		const Paint ground = Made(Surface::Plain, 0x7C9A4C, .95), stones = Made(Surface::Stone, 0x8D8276, .95), steel = Made(Surface::Metal, 0x9A8F86, .4), wood = Made(Surface::Wood, 0x6A5240, .9);
		body.Quad({-160, -120, -.45}, {200, -120, -.45}, {200, 120, -.45}, {-160, 120, -.45}, ground);
		for (double y : {0.0, 5.5}) {
			body.Box({-160, y - 1.7, -.6}, {200, y + 1.7, -.17}, stones, .1);
			for (double k : {-.75, .75}) body.Box({-160, y + k - .035, -.14}, {200, y + k + .035, 0}, steel, .01);
			for (double x = -159; x < 200; x += .65) body.Box({x - .12, y - 1.25, -.25}, {x + .12, y + 1.25, -.12}, wood, .01);
		}
		const V3 green = Rgb(0x2F6B5E), red = Rgb(0xA8342E);
		for (int line = 0; line < 2; line++) {
			const double way = line == 0 ? 1 : -1;
			std::vector<CarArt> train{{line == 0 ? Car::Kestrel : Car::Juniper, line == 0 ? green : red}};
			for (int i = 0; i < 4; i++) train.push_back({line == 0 ? Car::Coach : Car::Grain, line == 0 ? green : red});
			double head = line == 0 ? 20 : -34;
			for (size_t i = 0; i < train.size(); i++) {
				const CarSize size = SizeOf(train[i].car);
				const double middle = head - way * size.length / 2;
				head -= way * size.length;
				Frame f; f.x = {way, 0, 0}; f.y = {0, way, 0};
				Frame front = f, back = f;
				front.o = {middle + way * size.pivot, line * 5.5, 0}; back.o = {middle - way * size.pivot, line * 5.5, 0};
				PoseCar(train[i], front, back, 4, out);
				LightCar(train[i].car, BodyOf(train[i], front, back), f.x, i == 0, i + 1 == train.size(), night);
			}
		}
	}
	LampsOf(out, {}, lights);
	out.insert(out.end(), night.parts.begin(), night.parts.end());
	lights.insert(lights.end(), night.lights.begin(), night.lights.end());
	std::erase_if(out, [](const Placement &p) { return p.piece < 0; });
	return out;
}

} // namespace rv::art
