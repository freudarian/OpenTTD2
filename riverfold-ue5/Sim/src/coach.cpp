// Riverfold: the way from a street to the coach house or garage beside a house.
#include "rv/coach.h"
#include "rv/harbour.h"
#include "rv/streets.h"

namespace rv {

constexpr double GAP = 0.3, FREE_ROAD = 8, STEEP = 0.15, UNEVEN = 1.2, TURNED = 0.985, BEHIND[] = {1, 5, 10}; ///< To other buildings; along the road to each side; of the way; of the ground below the house, in metres; cosine of the angle between house and street; where the door may stand, in metres behind the front of the house.

/** Where its way would lie, by the house and its street alone. @param hand 1: on the right side of the house, seen from the street. -1: on its left. Its door is at the front of the house: Back() moves it. */
static CoachYard Wished(const Place &place, const Building &b, int hand)
{
	CoachYard y;
	if (b.touches & (hand > 0 ? 2 : 1) || b.empty || b.great != GreatStep::None || b.seed % 8 == 0) return y; // Not every house has one.
	const BuildingSpec &spec = SpecOf(b.kind);
	if (!spec.homes || spec.homes > 8 || spec.jobs > 7) return y; // Flats have none.
	const Vec2 front = b.Front(), beside = b.p.XY() + front.Left() * (hand * (b.width / 2 + GAP + CoachYard::WIDE / 2));
	const Hit h = place.net.Nearest(beside + front * (b.depth / 2), 28, Kind::Road);
	if (!h.edge) return y;
	const Edge &e = *place.net.GetEdge(h.edge);
	const RoadSpec &road = SpecOf(e.road);
	if (!road.cars || road.path || e.road == RoadKind::Avenue || !HasDoors(e.road)) return y;
	if (h.s < e.cut_a + FREE_ROAD || h.s > e.Length() - e.cut_b - FREE_ROAD) return y;
	const Vec2 from = e.path.At(h.s), way = e.path.Direction(h.s);
	y.side = way.Cross(beside - from) > 0 ? 1 : -1;
	y.in = way.Left() * y.side;
	if (-y.in.Dot(front) < TURNED) return y;
	y.edge = h.edge; y.s = h.s; y.from = from;
	y.kerb = road.half + road.side;
	y.door = (b.p.XY() - from).Dot(y.in) - b.depth / 2;
	y.building = b.id;
	return y;
}
/** With its door so many metres behind the front of the house, and never so close to the street that a carriage blocks the pavement. */
static CoachYard Back(CoachYard y, double metres)
{
	y.door = std::max(y.door + metres, y.kerb + 2.5);
	y.back = y.door + CoachYard::WALL + CoachYard::INSIDE;
	return y;
}
/** Whether the ground of two would touch. */
static bool Touch(const CoachYard &a, const CoachYard &b)
{
	for (const CoachYard *y : {&a, &b}) for (double d = y->kerb; d < y->back + CoachYard::WALL + 1; d += 1) for (double w : {-0.5, 0.0, 0.5}) {
		const Vec2 p = y->from + y->in * std::min(d, y->back + CoachYard::WALL) + y->in.Left() * (w * CoachYard::WIDE);
		if ((y == &a ? b : a).Covers(p, GAP)) return true;
	}
	return false;
}

/** One that is wished, when nothing is in its way. */
static CoachYard Free(const Place &place, const Surroundings &around, const std::vector<BuildingPtr> &near, const Building &b, CoachYard y)
{
	/* The quick questions first: most gaps between houses are too narrow. */
	auto spots = [&](const auto &wrong) {
		for (double d = y.kerb + 0.5; d < y.back + CoachYard::WALL + 1; d += 1) for (double w : {-0.5, 0.5, 0.0}) {
			const double far = std::min(d, y.back + CoachYard::WALL);
			if (wrong(y.from + y.in * far + y.in.Left() * (w * (far > y.door ? CoachYard::WIDE : CoachYard::WAY)), far)) return true;
		}
		return false;
	};
	if (spots([&](Vec2 p, double) { for (const BuildingPtr &o : near) if (o->Closer(p, o->id == b.id ? 0.1 : GAP)) return true; return false; })) return {};
	const Edge &e = *place.net.GetEdge(y.edge);
	/* The road: on the ground, without anything that stops there. */
	for (double d : {-FREE_ROAD, 0.0, FREE_ROAD}) if (e.On(y.s + d) != Bed::Ground) return {};
	for (double c : e.crossings) if (std::abs(c - y.s) < FREE_ROAD + 4) return {};
	if (around.layout) for (auto &[id, o] : around.layout->berths) if (o.edge == y.edge && o.kind != StopKind::Rail && o.from < y.s + FREE_ROAD && o.to > y.s - FREE_ROAD) return {};
	if (around.streets) for (auto &[id, o] : around.streets->yards) if (o.edge == y.edge && std::abs(o.s - y.s) < FREE_ROAD + 6) return {};
	/* The ground. */
	const double rise = STEEP * (y.door - y.kerb);
	double top = -1e9; // The floor lies on the highest ground below it, so that no wheel and no floor is in the earth.
	for (double d = y.door; d <= y.back; d += 1) for (double w : {-1.5, 0.0, 1.5}) { const Vec2 p = y.from + y.in * d + y.in.Left() * w; top = std::max(top, place.Height(p)); }
	y.low = e.Z(y.s); y.high = std::clamp(top, y.low - rise, y.low + rise);
	if (top > y.high + 0.3) return {};
	const Vec2 middle = y.from + y.in * ((y.kerb + y.back) / 2);
	std::vector<uint32_t> ways = place.net.Near(middle.x - 50, middle.y - 50, middle.x + 50, middle.y + 50);
	if (spots([&](Vec2 p, double far) {
		const double z = place.Height(p);
		if (std::abs(z - y.At(far).z) > UNEVEN || place.Wet(p) || around.InTheWay({p.x, p.y, z}, 0)) return true;
		if (around.layout && OnPlatform(*around.layout, p, 0.5)) return true;
		for (uint32_t id : ways) if (id != y.edge) {
			const Edge &o = *place.net.GetEdge(id);
			for (Vec2 q : o.line) if ((q - p).Length() < RulesOf(o).side + 1) return true;
		}
		return false;
	})) return {};
	/* Of two that could touch, the one of the older house goes first. */
	for (const BuildingPtr &o : near) if (o->id < b.id && (o->p.XY() - b.p.XY()).Length() < 70) for (int hand : {1, -1}) if (const CoachYard other = Wished(place, *o, hand)) for (double behind : BEHIND) if (Touch(y, Back(other, behind))) return {};
	return y;
}

CoachYard CoachYardOf(const Place &place, const Surroundings &around, const Building &b)
{
	if (!around.buildings) return {};
	std::vector<BuildingPtr> near; ///< Only asked when the street suits.
	const int first = b.seed / 8 % 2 ? 1 : -1;
	const CoachYard wishes[2] = {Wished(place, b, first), Wished(place, b, -first)};
	for (double behind : BEHIND) for (const CoachYard &wish : wishes) {
		if (!wish) continue;
		if (near.empty()) { near = around.buildings->Near(b.p.XY() - Vec2{70 + LONGEST, 70 + LONGEST}, b.p.XY() + Vec2{70 + LONGEST, 70 + LONGEST}); std::erase_if(near, [&](const BuildingPtr &o) { return !o->Closer(b.p.XY(), 70); }); }
		if (const CoachYard y = Free(place, around, near, b, Back(wish, behind))) return y;
	}
	return {};
}

} // namespace rv
