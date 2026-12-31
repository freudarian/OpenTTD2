// Riverfold: docks, shipyards and buoys.
#include "rv/around.h"
#include "rv/bays.h"
#include "rv/harbour.h"
#include "rv/tuning.h"
#include <algorithm>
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
	Quay best;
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
				best.ok = true; best.problem.clear();
				best.out = out; best.shore = yard; best.level = level; best.depth = least;
				best.front = edge + out * far; best.back = back;
			}
			if (least >= depth) break;
		}
		if (!best.ok) best.problem = "The water is not deep enough here for ships.";
	}
	return best;
}

double DockLength(const Berth &b) { return (b.line.back() - b.line.front()).Length(); }
Mooring MooringAt(const Berth &b, double middle, double beam, double body)
{
	const Vec2 along = (b.line.back() - b.line.front()).Unit(), out = along.Left() * b.side, at = b.line.front() + along * middle;
	return {at + out * (beam / 2 + 1.5), at + out * (beam / 2 + std::max(MOOR_ASIDE, body / 2 + MOOR_TURN)), along};
}
bool DockFits(const Sea &sea, const Berth &b, double body)
{
	const double length = DockLength(b), beam = sea.size.beam / 10.0;
	const int deep = sea.size.draught + KEEL_ROOM;
	for (double s = 0; s <= length + 0.1; s += std::min(length / 4, 15.0)) {
		const Mooring m = MooringAt(b, s, beam);
		const int i = sea.chart->IndexOf(m.at + (m.before - m.at).Unit() * 6);
		if (i < 0 || sea.chart->depth[size_t(i)] < deep) return false;
	}
	for (double s : {body / 2, length / 2, length - body / 2}) {
		const Mooring m = MooringAt(b, s, beam, body);
		if (!sea.Straight(m.before, m.at + (m.before - m.at).Unit() * (Chart::CELL + beam / 2))) return false;
	}
	return true;
}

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

std::string Blocked(const Place &place, const Surroundings *around, Vec2 back, Vec2 out, double length, double deep, Vec2 &where)
{
	const Vec2 along = out.Left(), middle = back + out * (deep / 2);
	auto inside = [&](Vec2 q, double room) { const Vec2 to = q - middle; return std::abs(to.Dot(out)) < deep / 2 + room && std::abs(to.Dot(along)) < length / 2 + room; };
	const double far = (length + deep) / 2 + 12;
	for (const House &h : place.houses) if (inside(h.p.XY(), 1 + 6 * h.size)) { where = h.p.XY(); return "A house is in the way. Choose another place, or remove the house first."; }
	for (uint32_t id : place.net.Near(middle.x - far, middle.y - far, middle.x + far, middle.y + far)) {
		const Edge &e = *place.net.GetEdge(id);
		const double side = e.kind == Kind::Road ? SpecOf(e.road).half + SpecOf(e.road).side + 0.5 : 2.6;
		for (Vec2 q : e.line) if (inside(q, side)) { where = q; return e.kind == Kind::Road ? "A road is in the way." : "A track is in the way."; }
	}
	/* Of the platforms only what is near: a large airport asks about ten thousand places. */
	Layout beside;
	if (place.layout) for (auto &[id, s] : place.layout->slabs) if ((s.line.front() - middle).Length() < far + PLATFORM_MOST + 60 + s.width + (s.line.back() - s.line.front()).Length()) beside.slabs.emplace_hint(beside.slabs.end(), id, s);
	/* Each row is looked at alone, and the first row with something in it counts. */
	struct Row { std::string why; Vec2 where; };
	std::vector<Row> rows(size_t(deep / 6) + 1);
	auto look = [&](int i) {
		for (double w = -length / 2; w <= length / 2 + 0.1; w += 6) {
			const Vec2 q = back + out * (i * 6.0) + along * w;
			Row &row = rows[size_t(i)];
			row.where = q;
			if (OnPlatform(beside, q, 1)) row.why = "Another part of a station is in the way.";
			else if (around && around->ForeignLand(q)) row.why = "This land belongs to another company.";
			else if (const char *what = around ? around->InTheWay({q.x, q.y, place.Height(q)}, 2) : nullptr) row.why = std::string(what) + " is in the way. Choose another place.";
			if (!row.why.empty()) return;
		}
	};
	if (around && around->workers) (*around->workers)(int(rows.size()), look); else for (int i = 0; i < int(rows.size()); i++) look(i);
	for (const Row &row : rows) if (!row.why.empty()) { where = row.where; return row.why; }
	return "";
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
	HarbourPlan plan;
	std::shared_ptr<Harbours> now;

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
		if (!q.ok) return this->Fail(mouse, q.problem);
		Shipyard y;
		y.id = this->now->next++; y.company = this->company; y.out = q.out; y.z = q.level + 1.2;
		/* The hall stands on land, and the gate lies where the water is deep. */
		y.p = q.back + q.out * Shipyard::BACK;
		y.slip = (q.front - y.p).Length() + 24;
		for (auto &[id, o] : this->old.yards) if ((o.p - y.p).Length() < 110) return this->Fail(y.p, "There is another shipyard here.");
		if (this->place.layout) for (auto &[id, b] : this->place.layout->berths) if (b.kind == StopKind::Dock && b.Distance(y.Gate()) < 90) return this->Fail(y.p, "Too close to a dock: ships need room to turn.");
		if (LeafWithin(this->place.net, y.Gate(), LEAF_DOCK)) return this->Fail(y.p, "This is too close to a bridge that opens for ships. They need room to wait before it.");
		Vec2 where;
		if (std::string why = Blocked(this->place, this->around, y.p - y.out * Shipyard::BACK, y.out, Shipyard::HALF * 2, Shipyard::BACK + y.slip - 12, where); !why.empty()) return this->Fail(where, why);
		y.name = this->NameFor(y.p, "Shipyard");
		this->now->yards[y.id] = y;
		this->plan.fresh = y.id; this->plan.depth = q.depth;
		this->plan.where = {y.p.x, y.p.y, y.z};
		this->plan.pads = PadsOf(y);
		this->plan.cost = SHIPYARD_PRICE;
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

HarbourPlan PlanHarbours(const Place &place, const HarboursPtr &harbours, uint8_t company, const HarbourDraft &draft, const Surroundings *around)
{
	HarbourBuilder b{place, *harbours, company, draft, around, {}, std::make_shared<Harbours>(*harbours)};
	const Vec2 mouse{draft.x / 1000.0, draft.y / 1000.0};
	b.plan.ok = draft.tool == HarbourTool::Shipyard ? b.Yard(mouse) : draft.tool == HarbourTool::Buoy ? b.PutBuoy(mouse) : b.Remove(mouse);
	if (b.plan.ok) b.plan.harbours = b.now;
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
