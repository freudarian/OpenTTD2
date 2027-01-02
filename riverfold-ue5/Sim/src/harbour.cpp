// Riverfold: docks, shipyards and buoys.
#include "rv/around.h"
#include "rv/bays.h"
#include "rv/canal.h"
#include "rv/harbour.h"
#include "rv/hinder.h"
#include "rv/tuning.h"
#include <algorithm>
#include <cstdio>
#include <set>

namespace rv {

using namespace tune;

const DockSpec &DockOf(int size)
{
	static const DockSpec all[DOCKS] = {
		{"Landing", 60, 14, 40, 9000000 * tune::SHIP_PRICES / 100, 450, 0, false},
		{"Quay", 130, 22, 70, 22000000 * tune::SHIP_PRICES / 100, 500, 0, false},
		{"Harbour with cranes", 240, 34, 95, 52000000 * tune::SHIP_PRICES / 100, 550, 1905, true},
	};
	return all[std::clamp(size, 1, DOCKS) - 1];
}

/* ---------------------------------------------------------------- A place at the shore */

Quay FindQuay(const Place &place, Vec2 p, Vec2 want, double length, double yard, int32_t depth)
{
	Quay best, near; ///< Near: the nearest place where only the water is too shallow.
	double nearest = 1e9;
	best.problem = "Put this at the shore.";
	if (!place.chart) return best;
	const Chart &chart = *place.chart;
	double lowest = 1e9;
	constexpr double STEP = 4;
	for (int turn = 0; turn < 36; turn++) {
		const Vec2 out{Cos(turn * PI / 18), Sin(turn * PI / 18)}, along = out.Left();
		if (want.Length() > 0.5 && out.Dot(want.Unit()) < 0.5) continue;
		/* The shore in this direction, not far from the point. */
		double shore = -1;
		Vec2 edge;
		if (place.Wet(p)) { for (double s = -STEP; s > -80 && shore < -0.5; s -= STEP) if (!place.Wet(p + out * s)) { shore = 0; edge = p + out * s; } }
		else for (double s = STEP; s < 80 && shore < -0.5; s += STEP) if (place.Wet(p + out * s)) { shore = 0; edge = p + out * (s - STEP); }
		if (shore < 0) continue;
		const Vec2 back = edge - out * yard;
		/* Land behind it, level enough. */
		double low = 1e9, high = -1e9;
		bool good = true;
		for (int i = -2; i <= 2 && good; i++) for (double s : {0.0, yard / 2, yard - STEP}) {
			const Vec2 q = back + out * s + along * (length / 2 * i / 2.0);
			const double h = place.Height(q);
			low = std::min(low, h); high = std::max(high, h);
			if (s < yard / 2 + 1 && place.Wet(q)) good = false;
		}
		if (!good) continue;
		const Vec2 wet = edge + out * (2 * STEP);
		const double ground = place.Height(wet), level = place.land ? place.land->Water(wet.x, wet.y, ground) : place.map->Water(wet.x, wet.y, ground);
		if (level == Terrain::NO_WATER || high - level > DOCK_HILL) continue;
		const double shallow = (edge - p).Length() * 0.5 + (high - level) * 3;
		if (shallow < nearest) {
			const Vec2 front = edge + out * (5 * STEP); // Room to dig below the deck.
			int32_t least = 255;
			bool open = true;
			for (double side : {-length / 2, 0.0, length / 2}) for (double s : {7.0, 19.0, 38.0}) {
				const int i = chart.IndexOf(front + out * s + along * side);
				open &= i >= 0 && chart.head[size_t(i)] == Chart::OPEN;
				least = std::min(least, i < 0 ? 0 : int32_t(chart.depth[size_t(i)]));
			}
			if (open && place.Wet(front + out * 7) && place.Wet(front + out * 19)) {
				nearest = shallow;
				near.known = true; near.out = out; near.shore = yard; near.level = level; near.depth = least; near.front = front; near.back = back;
			}
		}
		/* Out until the water is deep enough for its whole length. */
		for (double far = 2 * STEP; far <= DOCK_FAR; far += STEP) {
			int32_t least = 255;
			for (double side = -length / 2 - 8; side <= length / 2 + 8.1 && least > SHALLOWEST; side += 4) for (double s : {7.0, 13.0, 19.0, 28.0, 38.0}) {
				const int i = chart.IndexOf(edge + out * (far + s) + along * side);
				least = std::min(least, i < 0 ? 0 : int32_t(chart.depth[size_t(i)]));
				if (s > 30 && i >= 0 && chart.head[size_t(i)] != Chart::OPEN) least = 0;
			}
			if (least <= SHALLOWEST) continue;
			const double cost = far + std::max(0, depth - least) * 4 + (edge - p).Length() * 0.5 + (high - level) * 3;
			if (cost < lowest) {
				lowest = cost;
				best.ok = best.known = true; best.problem.clear();
				best.out = out; best.shore = yard; best.level = level; best.depth = least;
				best.front = edge + out * far; best.back = back;
			}
			if (least >= depth) break;
		}
		if (!best.ok) best.problem = "The water is not deep enough here for ships.";
	}
	if (!best.ok && near.known) {
		char text[120];
		std::snprintf(text, sizeof text, "The water is %.1f m deep here, and ships need at least %.1f m.", near.depth / 10.0, (SHALLOWEST + 1) / 10.0);
		near.problem = text;
		return near;
	}
	return best;
}

double DockLength(const Berth &b) { return (b.line.back() - b.line.front()).Length(); }
Mooring MooringAt(const Berth &b, double middle, double beam, double body)
{
	const Vec2 along = (b.line.back() - b.line.front()).Unit(), out = along.Left() * b.side, at = b.line.front() + along * middle;
	return {at + out * (beam / 2 + 1.5), at + out * (beam / 2 + std::max(MOOR_ASIDE, body / 2 + MOOR_TURN)), along};
}
int32_t NeedOf(const ShipSize &size) { return size.draught + KEEL_ROOM; }
int32_t DepthAt(const Chart &chart, const Berth &b, double beam)
{
	const double length = DockLength(b);
	int32_t least = 255;
	for (double s = 0; s <= length + 0.1; s += std::min(length / 4, 15.0)) {
		const Mooring m = MooringAt(b, s, beam);
		const int i = chart.IndexOf(m.at + (m.before - m.at).Unit() * 6);
		least = std::min(least, i < 0 ? 0 : int32_t(chart.depth[size_t(i)]));
	}
	return least;
}
bool DockFits(const Sea &sea, const Berth &b, double body)
{
	const double length = DockLength(b), beam = sea.size.beam / 10.0;
	if (DepthAt(*sea.chart, b, beam) < NeedOf(sea.size)) return false;
	for (double s : {body / 2, length / 2, length - body / 2}) {
		const Mooring m = MooringAt(b, s, beam, body);
		if (!sea.Straight(m.before, m.at + (m.before - m.at).Unit() * (Chart::CELL + beam / 2))) return false;
	}
	return true;
}

/** From the quay so far out that ships can turn away from it. */
static std::vector<Vec2> WaterBefore(Vec2 quay, Vec2 out, double wide)
{
	const Vec2 along = out.Left() * (wide / 2), far = out * DOCK_WATER;
	return {quay - along, quay + along, quay + along + far, quay - along + far};
}
std::vector<Vec2> WaterOf(const Slab &dock)
{
	const Vec2 out = dock.Direction(0).Left();
	return WaterBefore(dock.At(dock.Length() / 2).XY() + out * (dock.width / 2), out, DockOf(dock.dock).length + 16);
}
std::vector<Vec2> WaterOf(const Shipyard &yard) { return WaterBefore(yard.Gate() - yard.out * 24, yard.out, 2 * Shipyard::HALF + 16); }

LayoutPtr WithRigs(const LayoutPtr &layout, const std::vector<SitePtr> &sites)
{
	std::map<uint32_t, SitePtr> rigs;
	for (const SitePtr &s : sites) if (SpecOf(s->kind).siting == Siting::Offshore) rigs[s->id] = s;
	std::set<uint32_t> gone;
	for (auto &[id, s] : layout->slabs) if (s.rig) if (!rigs.erase(s.rig)) gone.insert(s.station);
	if (gone.empty() && rigs.empty()) return layout;
	auto now = std::make_shared<Layout>(*layout);
	std::erase_if(now->berths, [&](const auto &b) { return gone.contains(b.second.station); });
	std::erase_if(now->slabs, [&](const auto &s) { return gone.contains(s.second.station); });
	std::erase_if(now->owners, [&](const auto &o) { return gone.contains(o.first); });
	for (auto &[id, site] : rigs) {
		const WorksSpec &spec = SpecOf(site->kind);
		const Vec2 p = site->Middle(), along{Cos(site->turn), Sin(site->turn)}, out = along.Left();
		Slab s;
		s.id = now->next++; s.station = now->next_station++; s.width = spec.half_depth * 2.0; s.bays = 3; s.dock = 1; s.rig = id;
		s.z = site->parts.empty() ? RIG_DECK : site->parts.front().p.z;
		for (int i = -spec.half_width; i <= spec.half_width; i += 2) s.line.push_back(p + along * double(i));
		for (double side : {1.0, -1.0}) {
			Berth b;
			b.id = now->next++; b.station = s.station; b.kind = StopKind::Dock; b.to = RIG_LANDING; b.side = 1; b.yard = s.id;
			for (int i = 0; i <= 4; i++) b.line.push_back(p + out * (side * (spec.half_depth + 6.0)) + along * (side * RIG_LANDING * (i / 4.0 - 0.5)));
			now->berths[b.id] = b;
		}
		/* The landing for helicopters, on the end away from the flame. */
		Berth pad;
		pad.id = now->next++; pad.station = s.station; pad.kind = StopKind::Air; pad.to = AIR_REACH; pad.yard = s.id;
		double way = 1;
		for (const WorksSite::Part &part : site->parts) if (part.kind == PartKind::Chimney && (part.p.XY() - p).Dot(along) > 0) way = -1;
		pad.line = {p + along * (way * RIG_PAD_OUT), p + along * (way * (RIG_PAD_OUT + 10))};
		now->berths[pad.id] = pad;
		now->owners[s.station] = 0;
		now->slabs[s.id] = s;
	}
	return now;
}

/* ---------------------------------------------------------------- What stands in the way */

std::string Blocked(const Place &place, const Surroundings *around, Vec2 back, Vec2 out, double length, double deep, Vec2 &where, Reds *reds)
{
	const bool show = reds && reds->on;
	std::string first;
	auto fail = [&](Vec2 p, const std::string &why) { if (first.empty()) { first = why; where = p; } };
	const Vec2 along = out.Left(), middle = back + out * (deep / 2);
	auto inside = [&](Vec2 q, double room) { const Vec2 to = q - middle; return std::abs(to.Dot(out)) < deep / 2 + room && std::abs(to.Dot(along)) < length / 2 + room; };
	const double far = (length + deep) / 2 + 12;
	for (const House &h : place.houses) if (inside(h.p.XY(), 1 + 6 * h.size)) { fail(h.p.XY(), "A house is in the way. Choose another place, or remove the house first."); if (!show) return first; reds->House(h); }
	for (uint32_t id : place.net.Near(middle.x - far, middle.y - far, middle.x + far, middle.y + far)) {
		const Edge &e = *place.net.GetEdge(id);
		const double side = e.kind == Kind::Road ? SpecOf(e.road).half + SpecOf(e.road).side + 0.5 : 2.6;
		for (size_t i = 0; i < e.line.size(); i++) if (inside(e.line[i], side)) { fail(e.line[i], e.kind == Kind::Road ? "A road is in the way." : "A track is in the way."); if (!show) return first; reds->Line(e, i); }
	}
	/* Of the platforms only what is near: a large airport asks about ten thousand places. */
	Layout beside;
	if (place.layout) for (auto &[id, s] : place.layout->slabs) if ((s.line.front() - middle).Length() < far + PLATFORM_MOST + 60 + s.width + (s.line.back() - s.line.front()).Length()) beside.slabs.emplace_hint(beside.slabs.end(), id, s);
	/* Each row is looked at alone, and the first row with something in it counts. */
	struct Row { std::string why; Vec2 where; std::vector<std::pair<Vec2, Hindrance::Why>> all; };
	std::vector<Row> rows(size_t(deep / 6) + 1);
	auto look = [&](int i) {
		for (double w = -length / 2; w <= length / 2 + 0.1; w += 6) {
			const Vec2 q = back + out * (i * 6.0) + along * w;
			Row &row = rows[size_t(i)];
			if (row.why.empty()) row.where = q;
			auto found = [&](Hindrance::Why why, const std::string &text) { if (row.why.empty()) row.why = text; if (show) row.all.push_back({q, why}); };
			if (OnPlatform(beside, q, 1)) found(Hindrance::Why::Station, "Another part of a station is in the way.");
			else if (around && around->ForeignLand(q)) found(Hindrance::Why::Foreign, "This land belongs to another company.");
			else if (const char *what = around ? around->InTheWay({q.x, q.y, place.Height(q)}, 2) : nullptr) found(Hindrance::Why::House, std::string(what) + " is in the way. Choose another place.");
			if (!row.why.empty() && !show) return;
		}
	};
	if (around && around->workers) (*around->workers)(int(rows.size()), look); else for (int i = 0; i < int(rows.size()); i++) look(i);
	for (const Row &row : rows) if (!row.why.empty()) { fail(row.where, row.why); break; }
	if (show) for (const Row &row : rows) for (auto &[q, why] : row.all) {
		const Vec3 p{q.x, q.y, place.Height(q)};
		if (why == Hindrance::Why::House) reds->Thing(*around, p, 2, out, 6, 6); else reds->Spot(p, out, 6, 6, why);
	}
	return first;
}

void Shallows(const Place &place, const std::vector<Vec2> &water, Reds &reds)
{
	if (!reds.on || !place.chart || water.size() < 4) return;
	const Vec2 side = water[1] - water[0], along = side.Unit(), out = along.Left() * -1, quay = (water[0] + water[1]) * 0.5;
	for (double d = 4; d < DOCK_WATER; d += 8) for (double w = 4 - side.Length() / 2; w < side.Length() / 2; w += 8) {
		const Vec2 p = quay + along * w + out * d;
		const int i = place.chart->IndexOf(p);
		if (!place.Wet(p)) reds.Spot({p.x, p.y, place.Height(p)}, out, 8, 8, Hindrance::Why::Land);
		else if (i < 0 || place.chart->depth[size_t(i)] <= SHALLOWEST) reds.Spot({p.x, p.y, 0}, out, 8, 8, Hindrance::Why::Water);
	}
}

/* ---------------------------------------------------------------- Deeper water */

/** Whether water of this depth goes on from a basin to far away. The first version only looked at the basin itself, and sold a harbour of 9 m at a brook of 3 m (first pictures of 49). */
static bool LeadsAway(const Chart &chart, Vec2 quay, Vec2 along, Vec2 out, double half, double far, int32_t depth)
{
	constexpr double CELL = Chart::CELL;
	std::vector<Vec2> open;
	std::set<int> seen;
	const auto look = [&](Vec2 p) { const int i = chart.IndexOf(p); if (i >= 0 && chart.depth[size_t(i)] >= depth && seen.insert(i).second) open.push_back(chart.PointOf(i)); };
	/* A chart tells the least depth around each of its points, so deep water begins up to two of them away from the edge. */
	for (double rim : {0.0, CELL, 2 * CELL}) {
		for (double w = -half - rim; w <= half + rim; w += CELL / 2) look(quay + along * w + out * (far + rim));
		for (double d = CELL; d <= far + rim; d += CELL / 2) for (double side : {-1.0, 1.0}) look(quay + along * (side * (half + rim)) + out * d);
	}
	while (!open.empty()) {
		const Vec2 p = open.back();
		open.pop_back();
		if ((p - quay).Length() > tune::DIG_REACH + half) return true;
		for (const Vec2 step : {Vec2{CELL, 0}, Vec2{-CELL, 0}, Vec2{0, CELL}, Vec2{0, -CELL}}) look(p + step);
	}
	return false;
}

DeepenPlan DigBefore(const Place &place, const Surroundings *around, const std::vector<Vec2> &water, double deck, double level, int32_t depth, Reds *reds)
{
	DeepenPlan plan;
	const bool show = reds && reds->on; // Then it goes on after the first answer.
	const Vec2 side = water[1] - water[0], along = side.Unit(), out = along.Left() * -1, quay = (water[0] + water[1]) * 0.5;
	const double half = side.Length() / 2, bed = level - depth / 10.0 - 0.3;
	auto fail = [&](Vec2 p, const std::string &why) { if (plan.problem.empty()) { plan.problem = why; plan.where = {p.x, p.y, level}; } return plan; };
	const auto shallow = [&](double from) {
		fail(quay + out * from, "The water stays too shallow further out. Make a way to deep water first.");
		if (show) for (double d = from + 4; d < from + 16; d += 8) for (double w = 4 - half; w < half; w += 8) {
			const Vec2 p = quay + along * w + out * d; // Further out can also be the other bank.
			const int i = place.chart->IndexOf(p);
			if (!place.Wet(p)) reds->Spot({p.x, p.y, place.Height(p)}, out, 8, 8, Hindrance::Why::Land);
			else if (i < 0 || place.chart->depth[size_t(i)] < depth) reds->Spot({p.x, p.y, level}, out, 8, 8, Hindrance::Why::Water);
		}
	};
	if (!place.chart) return fail(quay, "There is no water here.");
	if (depth <= SHALLOWEST || depth > RIVER_DEEPEST) return fail(quay, "Water can be made " + std::to_string(SHALLOWEST / 10 + 1) + " to " + std::to_string(RIVER_DEEPEST / 10) + " m deep.");
	/* As far out as it is too shallow, or to the other bank. */
	double far = DOCK_WATER;
	for (;; far += Chart::CELL) {
		if (far > DIG_FAR) { shallow(DIG_FAR); if (!show) return plan; break; }
		int deep = 0, all = 0;
		bool land = false;
		for (double w = -half; w <= half + 0.1; w += half / 4) {
			const Vec2 p = quay + along * w + out * far;
			const int i = place.chart->IndexOf(p);
			all++; deep += i >= 0 && place.chart->depth[size_t(i)] >= depth;
			land |= !place.Wet(p);
		}
		if (deep == all || land) break;
	}
	int dry = 0, all = 0;
	for (double d = 2; d < DOCK_WATER; d += 4) for (double w = 2 - half; w < half; w += 4) { all++; dry += !place.Wet(quay + along * w + out * d); }
	if (dry > all * tune::DIG_LAND) {
		fail(quay + out * (DOCK_WATER / 2), "There is land where the ship must lie. Choose a place with wider water.");
		if (show) for (double d = 2; d < DOCK_WATER; d += 4) for (double w = 2 - half; w < half; w += 4) if (const Vec2 p = quay + along * w + out * d; !place.Wet(p)) reds->Spot({p.x, p.y, place.Height(p)}, out, 4, 4, Hindrance::Why::Land);
	}
	if (plan.problem.empty() && !LeadsAway(*place.chart, quay, along, out, half, far, depth)) shallow(far);
	if (!plan.problem.empty()) return plan;
	/* Everything in squares of 4 m: how much earth, and what is in the way. */
	double earth = 0;
	for (double d = 2; d < far; d += 4) for (double w = 2 - half; w < half; w += 4) {
		const Vec2 p = quay + along * w + out * d;
		const double ground = place.Height(p);
		if (ground <= bed + 0.05) continue;
		earth += (ground - bed) * 16;
		if (!around) continue;
		if (around->ForeignLand(p)) {
			fail(p, "This land belongs to another company.");
			if (!show) return plan;
			reds->Spot({p.x, p.y, std::max(ground, level)}, out, 4, 4, Hindrance::Why::Foreign);
		}
		if (const char *what = around->InTheWay({p.x, p.y, level}, 2); what && !OnHarbour(*around->harbours, p, 2)) {
			fail(p, std::string(what) + " is in the way.");
			if (!show) return plan;
			reds->Thing(*around, {p.x, p.y, level}, 2, out, 4, 4);
		}
	}
	const Vec2 middle = quay + out * (far / 2);
	const double round = half + far / 2 + 12;
	for (uint32_t id : place.net.Near(middle.x - round, middle.y - round, middle.x + round, middle.y + round)) {
		const Edge &e = *place.net.GetEdge(id);
		for (size_t i = 0; i < e.line.size(); i++) {
			const Vec2 to = e.line[i] - quay;
			if (!e.bridge[i] && to.Dot(out) > -4 && to.Dot(out) < far + 8 && std::abs(to.Dot(along)) < half + 8) {
				fail(e.line[i], e.kind == Kind::Road ? "A road is in the way." : e.kind == Kind::Canal ? "A canal is in the way." : "A track is in the way.");
				if (!show) return plan;
				reds->Line(e, i);
			}
		}
	}
	if (!plan.problem.empty()) return plan;
	plan.ok = true;
	if (earth < 1) return plan;
	/* The chart asks for the least depth around each of its points, so the flat bed goes a little further. */
	const double back = std::clamp(deck - 5, 0.0, 12.0), wide = (back + far + Chart::CELL) / 2 + 4, line = half + 4; // Below the deck too, but not below its yard.
	Channel c;
	const int steps = std::max(1, int(std::ceil(line)));
	for (int i = 0; i <= steps; i++) c.points.push_back({quay + out * (wide - 4 - back) + along * (line * (2.0 * i / steps - 1)), level, bed, wide, true, false, level, 0.5});
	plan.channels.push_back(std::move(c));
	plan.dug.push_back({water[0], water[1], water[1] + out * far, water[0] + out * far});
	plan.cost = std::llround(earth * EARTH_PRICE * RIVER_EARTH);
	return plan;
}

DeepenPlan PlanDeepen(const Place &place, const Harbours &harbours, uint8_t company, const Deepen &what, const Surroundings *around)
{
	DeepenPlan plan;
	plan.problem = what.yard ? "This shipyard no longer exists." : "This station has no dock.";
	auto add = [&](const std::vector<Vec2> &water, double deck, double level) {
		DeepenPlan one = DigBefore(place, around, water, deck, level, what.depth);
		if (!one.ok) { if (plan.ok || plan.dug.empty()) plan = std::move(one); return false; }
		plan.ok = true; plan.problem.clear();
		plan.where = {water[0].x, water[0].y, level};
		plan.cost += one.cost;
		plan.dug.insert(plan.dug.end(), one.dug.begin(), one.dug.end());
		plan.channels.insert(plan.channels.end(), one.channels.begin(), one.channels.end());
		return true;
	};
	if (const auto y = harbours.yards.find(what.yard); what.yard && y != harbours.yards.end()) {
		if (y->second.company != company) { plan.problem = "This shipyard belongs to another company."; return plan; }
		if (!add(WaterOf(y->second), y->second.slip - 24, y->second.z - YARD_TOP)) return plan;
	} else if (!what.yard && place.layout) {
		if (const auto o = place.layout->owners.find(what.station); o != place.layout->owners.end() && o->second != company) { plan.problem = "That station belongs to another company."; return plan; }
		for (auto &[id, s] : place.layout->slabs) if (s.station == what.station && s.dock && !s.rig && !add(WaterOf(s), s.width - s.shore, s.z - DOCK_TOP)) return plan;
	}
	if (plan.ok && plan.channels.empty()) { plan.ok = false; plan.problem = "The water is that deep already."; }
	if (around) plan.cost = plan.cost / 1000 * around->rate / 1000;
	return plan;
}

/* ---------------------------------------------------------------- Shipyards and buoys */

std::vector<Corridor> PadsOf(const Shipyard &y)
{
	Corridor c{{}, {}, Shipyard::BACK / 2, 0.3};
	const Vec2 along = y.out.Left();
	for (double a = -Shipyard::HALF; a <= Shipyard::HALF + 0.01; a += 2) { const Vec2 p = y.p - y.out * (Shipyard::BACK / 2) + along * a; c.line.push_back({p.x, p.y, y.z}); c.bridge.push_back(0); }
	/* In front of the hall the slipway lies on ground that goes down into the water. Its end is on piles. */
	Corridor ramp{{}, {}, 12, 0.3};
	for (double s = 2; s <= 28.01; s += 2) { const Vec2 p = y.p + y.out * s; ramp.line.push_back({p.x, p.y, y.z - 0.16 * s}); ramp.bridge.push_back(0); }
	return {c, ramp};
}
bool OnHarbour(const Harbours &harbours, Vec2 p, double room)
{
	for (auto &[id, y] : harbours.yards) { const Vec2 to = p - y.p; if (to.Dot(y.out) > -Shipyard::BACK - room && to.Dot(y.out) < y.slip - 12 + room && std::abs(to.Cross(y.out)) < Shipyard::HALF + room) return true; }
	return false;
}

struct HarbourBuilder {
	const Place &place;
	const Harbours &old;
	uint8_t company;
	const HarbourDraft &draft;
	const Surroundings *around;
	bool show;
	HarbourPlan plan;
	std::shared_ptr<Harbours> now;
	Reds reds{show};

	bool Fail(Vec2 p, const std::string &text) { this->plan.problem = text; this->plan.where = {p.x, p.y, this->place.Height(p)}; return false; }
	std::string NameFor(Vec2 p, const char *what) const
	{
		std::set<std::string> used;
		for (auto &[id, y] : this->old.yards) used.insert(y.name);
		for (auto &[id, b] : this->old.buoys) used.insert(b.name);
		const TownSpot *near = nullptr;
		double best = 1e18;
		for (const TownSpot &t : this->place.towns) if (double d = (t.centre - p).Length(); d < best) { best = d; near = &t; }
		const std::string base = near ? near->name + " " + what : what;
		if (!used.contains(base)) return base;
		for (int n = 2;; n++) if (std::string s = base + " " + std::to_string(n); !used.contains(s)) return s;
	}
	bool Yard(Vec2 mouse)
	{
		const Quay q = FindQuay(this->place, mouse, {}, Shipyard::HALF * 2, Shipyard::BACK, 95);
		if (!q.known) return this->Fail(mouse, q.problem);
		Shipyard y;
		y.id = this->now->next++; y.company = this->company; y.out = q.out; y.z = q.level + YARD_TOP;
		/* The hall stands on land, and the gate lies where the water is deep. */
		y.p = q.back + q.out * Shipyard::BACK;
		y.slip = (q.front - y.p).Length() + 24;
		const double deep = y.slip - 12 + Shipyard::BACK; // With the slipway.
		this->plan.outline = Outline::Of(y.p + y.out * (deep / 2 - Shipyard::BACK), y.out, Shipyard::HALF * 2, deep, y.z);
		this->plan.outline.water = WaterOf(y);
		this->plan.fresh = y.id; this->plan.depth = q.depth;
		this->plan.cost = SHIPYARD_PRICE;
		if (this->show) this->now->yards[y.id] = y;
		Vec2 where;
		const auto ground = [&] { return Blocked(this->place, this->around, y.p - y.out * Shipyard::BACK, y.out, Shipyard::HALF * 2, Shipyard::BACK + y.slip - 12, where, &this->reds); };
		if (!q.ok && !this->draft.deepen) { Shallows(this->place, this->plan.outline.water, this->reds); if (this->reds.on) ground(); return this->Fail(q.front, q.problem); }
		if (this->draft.deepen > q.depth) {
			DeepenPlan dug = DigBefore(this->place, this->around, this->plan.outline.water, y.slip - 24, q.level, this->draft.deepen, &this->reds);
			if (!dug.ok && this->reds.on) ground();
			if (!dug.ok) return this->Fail(dug.where.XY(), dug.problem);
			this->plan.dig = std::move(dug.channels); this->plan.cost += dug.cost; this->plan.depth = this->draft.deepen;
		}
		for (auto &[id, o] : this->old.yards) if ((o.p - y.p).Length() < 110) return this->Fail(y.p, "There is another shipyard here.");
		if (this->place.layout) for (auto &[id, b] : this->place.layout->berths) if (b.kind == StopKind::Dock && b.Distance(y.Gate()) < 90) return this->Fail(y.p, "Too close to a dock: ships need room to turn.");
		if (LeafWithin(this->place.net, y.Gate(), LEAF_DOCK)) return this->Fail(y.p, "This is too close to a bridge that opens for ships. They need room to wait before it.");
		if (std::string why = ground(); !why.empty()) return this->Fail(where, why);
		y.name = this->NameFor(y.p, "Shipyard");
		this->now->yards[y.id] = y;
		this->plan.where = {y.p.x, y.p.y, y.z};
		this->plan.pads = PadsOf(y);
		return true;
	}
	bool PutBuoy(Vec2 mouse)
	{
		const Chart *chart = this->place.chart;
		const int i = chart ? chart->IndexOf(mouse) : -1;
		if (i < 0 || chart->depth[size_t(i)] <= SHALLOWEST) return this->Fail(mouse, "Put a buoy on deep water.");
		for (auto &[id, b] : this->old.buoys) if ((b.p - mouse).Length() < 80) return this->Fail(mouse, "There is a buoy here already.");
		if (this->place.layout) for (auto &[id, b] : this->place.layout->berths) if (b.kind == StopKind::Dock && b.Distance(mouse) < 90) return this->Fail(mouse, "Too close to a dock.");
		Buoy b;
		b.id = this->now->next++; b.p = mouse; b.name = this->NameFor(mouse, "Buoy");
		this->now->buoys[b.id] = b;
		this->plan.fresh = b.id;
		this->plan.where = {mouse.x, mouse.y, 0};
		this->plan.cost = BUOY_PRICE;
		return true;
	}
	bool Remove(Vec2 mouse)
	{
		for (auto &[id, b] : this->old.buoys) if ((b.p - mouse).Length() < 20) { this->now->buoys.erase(id); this->plan.cost = BUOY_PRICE / 4; this->plan.fresh = id; return true; }
		for (auto &[id, y] : this->old.yards) {
			Harbours one;
			one.yards[id] = y;
			if (!OnHarbour(one, mouse, 3)) continue;
			if (y.company != this->company) return this->Fail(mouse, "This shipyard belongs to another company.");
			this->now->yards.erase(id); this->plan.cost = SHIPYARD_PRICE / 10; this->plan.fresh = id;
			return true;
		}
		return this->Fail(mouse, "There is no shipyard or buoy here.");
	}
};

HarbourPlan PlanHarbours(const Place &place, const HarboursPtr &harbours, uint8_t company, const HarbourDraft &draft, const Surroundings *around, bool show)
{
	HarbourBuilder b{place, *harbours, company, draft, around, show, {}, std::make_shared<Harbours>(*harbours)};
	const Vec2 mouse{draft.x / 1000.0, draft.y / 1000.0};
	b.plan.ok = draft.tool == HarbourTool::Shipyard ? b.Yard(mouse) : draft.tool == HarbourTool::Buoy ? b.PutBuoy(mouse) : b.Remove(mouse);
	if (b.plan.ok || show) b.plan.harbours = b.now;
	if (show && !b.plan.ok && draft.tool == HarbourTool::Shipyard) b.plan.outline.blocked = b.reds.Take(b.plan.where, mouse);
	if (around) b.plan.cost = b.plan.cost / 1000 * around->rate / 1000;
	return b.plan;
}

HarboursPtr HarboursWithout(const HarboursPtr &now, const Harbours &before, const Harbours &after)
{
	auto out = std::make_shared<Harbours>(*now);
	bool possible = true;
	auto print = [](const auto &x) { Hasher h; h(x); return h.hash; };
	auto undo = [&](auto &have, const auto &was, const auto &became) {
		for (auto &[id, x] : was) if (!became.contains(id)) { possible &= !have.contains(id); have.insert_or_assign(id, x); }
		for (auto &[id, x] : became) if (!was.contains(id)) { auto h = have.find(id); possible &= h != have.end() && print(h->second) == print(x); have.erase(id); }
	};
	undo(out->yards, before.yards, after.yards);
	undo(out->buoys, before.buoys, after.buoys);
	return possible ? HarboursPtr(out) : nullptr;
}

} // namespace rv
