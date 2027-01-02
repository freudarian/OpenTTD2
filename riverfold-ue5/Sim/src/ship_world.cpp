// Riverfold: ships, shipyards and buoys in the world, and the chart that follows the land.
#include "rv/tuning.h"
#include "rv/world.h"

namespace rv {

void FitLand(Terrain &land, const Network &net, const std::vector<uint32_t> &edges, const std::vector<uint32_t> &nodes, const Parallel &parallel, std::vector<LandChange> &log, const std::vector<Corridor> &pads = {}); // world.cpp

/** The chart after a change of land or of the network. Null: nothing changed for ships. */
ChartPtr World::ChartFor(const std::vector<int> &tiles, const Network &net) const
{
	const ChartPtr old = this->ships->Water();
	const Place here = this->Here();
	const Place place{here.land, net, here.houses, here.towns, here.map, here.buildings, here.layout, here.rails, here.streets, here.lands, here.chart};
	std::vector<int> list = tiles;
	std::sort(list.begin(), list.end());
	list.erase(std::unique(list.begin(), list.end()), list.end());
	std::vector<Chart::Area> areas;
	/* Most work is on dry land. Then there is nothing to do. */
	for (int tile : list) {
		const LandRect r = TileRect(tile);
		bool wet = false;
		for (int y = r.y0 - Chart::CELL / 2; y < r.y1 + Chart::CELL && !wet; y += Chart::CELL) for (int x = r.x0 - Chart::CELL / 2; x < r.x1 + Chart::CELL && !wet; x += Chart::CELL) {
			const int i = old->IndexOf({double(x), double(y)});
			wet = i >= 0 && (old->depth[size_t(i)] || place.Wet(old->PointOf(i)));
		}
		if (wet) areas.push_back({{double(r.x0), double(r.y0)}, {double(r.x1), double(r.y1)}});
	}
	if (this->charted.get() != &net) {
		auto along = [&](const Edge &e) {
			for (size_t i = 0; i < e.line.size(); i += 8) {
				bool over = e.kind == Kind::Canal;
				Vec2 low = e.line[i], high = low;
				for (size_t k = i; k < std::min(i + 9, e.line.size()); k++) { over |= e.bridge[k] == uint8_t(Bed::Bridge); low = {std::min(low.x, e.line[k].x), std::min(low.y, e.line[k].y)}; high = {std::max(high.x, e.line[k].x), std::max(high.y, e.line[k].y)}; }
				if (!over) continue;
				const double side = RulesOf(e).side + Chart::CELL;
				areas.push_back({low - Vec2{side, side}, high + Vec2{side, side}});
			}
		};
		const auto &was = this->charted->edges, &now = net.edges;
		for (size_t i = 0; i < std::max(was.size(), now.size()); i++) {
			const Edge *a = i < was.size() ? was[i].get() : nullptr, *b = i < now.size() ? now[i].get() : nullptr;
			if (a == b) continue;
			if (a) along(*a);
			if (b) along(*b);
		}
	}
	if (this->charted_layout != this->stations->Plan()) {
		const auto &was = this->charted_layout->slabs, &now = this->stations->Plan()->slabs;
		auto beside = [&](const auto &all, const auto &other) {
			for (auto &[id, s] : all) if (s.rig && !other.contains(id)) for (Vec2 q : s.line) areas.push_back({q - Vec2{s.width + 40, s.width + 40}, q + Vec2{s.width + 40, s.width + 40}});
		};
		beside(was, now);
		beside(now, was);
	}
	return areas.empty() ? nullptr : old->Changed(place, areas, &this->Workers());
}

/** Every command and every step ends here, so that ships always know the water as it is. */
void World::FollowWater(const std::vector<int> &tiles)
{
	if (!this->ships || (tiles.empty() && this->charted == this->net && this->charted_layout == this->stations->Plan())) return;
	ChartPtr now = this->ChartFor(tiles, *this->net);
	bool canals = false;
	if (this->charted != this->net) {
		const auto &was = this->charted->edges, &is = this->net->edges;
		for (size_t i = 0; i < std::max(was.size(), is.size()) && !canals; i++) {
			const Edge *a = i < was.size() ? was[i].get() : nullptr, *b = i < is.size() ? is[i].get() : nullptr;
			canals = a != b && ((a && a->kind == Kind::Canal) || (b && b->kind == Kind::Canal));
		}
	}
	if (canals) this->ships->SetCanals(*this->net);
	if (now || canals) this->ships->SetWater(now ? std::move(now) : this->ships->Water());
	this->charted = this->net;
	this->charted_layout = this->stations->Plan();
}

std::string World::LocksIn(const ChartPtr &now) const
{
	if (!now || std::none_of(this->ships->ships.begin(), this->ships->ships.end(), [&](const auto &s) { return s.second.company != this->payer; })) return "";
	const std::vector<std::string> cut = this->ships->CutOff(now, *this->stations->Plan(), nullptr, this->payer);
	return cut.empty() ? "" : cut.front() + " of another company could not reach its harbour any more. Leave a way for ships: 8 m of air, or a bridge that opens.";
}

std::vector<std::string> World::ShipsCutOff(const Network &after) const
{
	if (!this->ships || this->ships->ships.empty()) return {};
	const ChartPtr now = this->ChartFor({}, after);
	return now ? this->ships->CutOff(now, *this->stations->Plan()) : std::vector<std::string>{};
}

/** Whether a ship would lie on land now, or one of somebody else would be locked in. Empty when all is well. */
std::string World::Stranded(const std::vector<LandChange> &log, const Network *net) const
{
	if (!this->ships || this->ships->ships.empty()) return "";
	std::vector<int> tiles;
	for (const LandChange &c : log) tiles.push_back(c.tile);
	const ChartPtr now = this->ChartFor(tiles, net ? *net : *this->net);
	if (!now) return "";
	const std::string danger = this->ships->Danger(*now);
	return danger.empty() ? this->LocksIn(now) : danger;
}

void World::SetHarbours(HarboursPtr now) { this->ships->SetHarbours(std::move(now)); }

bool World::FreeForShipyard(const Shipyard &y) const
{
	const auto around = this->LookAround({std::shared_ptr<void>(), this->woods.get()}, this->payer);
	Vec2 where;
	return Blocked(this->Here(), around.get(), y.p - y.out * Shipyard::BACK, y.out, Shipyard::HALF * 2, Shipyard::BACK + y.slip - 12, where).empty();
}

Result World::Run(uint8_t player, const Deepen &c, const Parallel &parallel)
{
	Result r;
	if (!this->ships) { r.message = "There are no ships here."; return r; }
	const DeepenPlan plan = PlanDeepen(this->Here(), *this->ships->Harbour(), this->payer, c, this->LookAround({std::shared_ptr<void>(), this->woods.get()}, this->payer).get());
	if (!plan.ok) { r.message = plan.problem; return r; }
	if (r.message = this->Council(plan.where.XY(), "digging"); !r.message.empty()) return r;
	if (r.message = this->CannotPay(plan.cost); !r.message.empty()) return r;
	Past p;
	r.end = plan.where;
	this->Pay(plan.cost, p, r);
	this->land.Dig(plan.channels, parallel, p.land);
	for (const LandChange &change : p.land) r.tiles.push_back(change.tile);
	this->Remember(player, std::move(p));
	r.ok = true;
	return r;
}

Result World::Run(uint8_t player, const BuildHarbour &c, const Parallel &parallel)
{
	Result r;
	if (!this->ships) { r.message = "There are no ships here."; return r; }
	const Vec2 half = this->land.Reach(), at{c.draft.x / 1000.0, c.draft.y / 1000.0};
	if (std::abs(at.x) > half.x || std::abs(at.y) > half.y || c.draft.tool >= HarbourTool::COUNT) { r.message = "This is not possible."; return r; }
	const auto around = this->LookAround({std::shared_ptr<void>(), this->woods.get()}, this->payer);
	const HarboursPtr before = this->ships->Harbour();
	const HarbourPlan plan = PlanHarbours(this->Here(), before, this->payer, c.draft, around.get());
	if (!plan.ok) { r.message = plan.problem; return r; }
	if (r.message = this->ships->Danger(*plan.harbours); !r.message.empty()) return r;
	if (r.message = this->CannotPay(plan.cost); !r.message.empty()) return r;
	Past p;
	p.harbours_before = before;
	p.harbours_after = plan.harbours;
	this->SetHarbours(plan.harbours);
	r.end = plan.where;
	r.id = plan.fresh;
	this->Pay(plan.cost, p, r);
	if (!plan.pads.empty()) {
		FitLand(this->land, *this->net, {}, {}, parallel, p.land, plan.pads);
		this->Bare(p, plan.pads, true);
	}
	if (!plan.dig.empty()) this->land.Dig(plan.dig, parallel, p.land);
	for (auto &[id, yard] : before->yards) if (!plan.harbours->yards.contains(id)) {
		this->FreeGround(PadsOf(yard), p.land);
		this->Bare(p, PadsOf(yard), false);
	}
	for (const LandChange &change : p.land) r.tiles.push_back(change.tile);
	this->Remember(player, std::move(p));
	r.ok = true;
	return r;
}

Result World::Run(uint8_t, const ShipCommand &c, const Parallel &)
{
	Result r;
	if (!this->ships) { r.message = "There are no ships here."; return r; }
	const Place place = this->Here();
	Ships::Scene scene{*this->economy, *this->stations, place, &this->locks, &this->leaves};
	const Answer a = this->ships->Do(this->payer, c, scene);
	r.ok = a.ok; r.message = a.message; r.cost = a.cost; r.id = a.id;
	return r;
}

/* Airports are stations, so BuildStation makes them. */
Result World::Run(uint8_t, const PlaneCommand &c, const Parallel &)
{
	Result r;
	if (!this->planes) { r.message = "There are no aircraft here."; return r; }
	const Place place = this->Here();
	Planes::Scene scene{*this->economy, *this->stations, place};
	const Answer a = this->planes->Do(this->payer, c, scene);
	r.ok = a.ok; r.message = a.message; r.cost = a.cost; r.id = a.id;
	return r;
}

} // namespace rv
