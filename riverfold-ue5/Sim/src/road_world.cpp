// Riverfold: buses, trucks, trams, their depots, and roundabouts in the world.
#include "rv/tuning.h"
#include "rv/world.h"

namespace rv {

void FitLand(Terrain &land, const Network &net, const std::vector<uint32_t> &edges, const std::vector<uint32_t> &nodes, const Parallel &parallel, std::vector<LandChange> &log, const std::vector<Corridor> &pads = {}); // world.cpp

/** Whether the ground of a depot that was removed is still empty. */
bool World::FreeForYard(const Yard &y) const
{
	const auto around = this->LookAround({std::shared_ptr<void>(), this->woods.get()}, this->payer);
	const Vec2 along = y.in.Left();
	for (double deep = 2; deep < tune::YARD_DEEP; deep += 3) for (double a = 2 - tune::YARD_WIDE / 2; a < tune::YARD_WIDE / 2; a += 3.5) {
		const Vec2 p = y.p.XY() + y.in * deep + along * a;
		const Vec3 q{p.x, p.y, y.p.z};
		if (around->InTheWay(q, 2) || around->OnStation(q, 2)) return false;
		for (uint32_t id : this->net->Near(p.x - 25, p.y - 25, p.x + 25, p.y + 25)) {
			const Edge &e = *this->net->GetEdge(id);
			const Hit h = NearestOf(e, p, false);
			if (h.distance < 0.4 + RulesOf(e).side && (!e.OnBridge(h.s) || e.Z(h.s) < y.p.z + 9)) return false;
		}
	}
	return true;
}

Result World::Run(uint8_t player, const BuildRoads &c, const Parallel &parallel)
{
	Result r;
	if (!this->traffic) { r.message = "There are no depots here."; return r; }
	const RoadDraft &d = c.draft;
	const Vec2 half = this->land.Reach(), at{d.x / 1000.0, d.y / 1000.0};
	if (std::abs(at.x) > half.x || std::abs(at.y) > half.y || d.tool >= RoadTool::COUNT || d.rule >= Rule::COUNT) { r.message = "This is not possible."; return r; }
	const auto around = this->LookAround({std::shared_ptr<void>(), this->woods.get()}, this->payer);
	const RoadPlan plan = PlanStreets(this->Here(), this->traffic->Map(), this->stations->Plan(), this->payer, d, around.get());
	if (!plan.ok) { r.message = plan.problem; return r; }
	if (!plan.houses.empty()) if (r.message = this->Council(at, "demolishing"); !r.message.empty()) return r;
	if (r.message = this->traffic->Danger(plan.streets); !r.message.empty()) return r;
	if (r.message = this->CannotPay(plan.cost); !r.message.empty()) return r;
	const int64_t cost = plan.cost - this->PullAll(player, plan.houses, r);
	Past p;
	const StreetsPtr before = this->traffic->Plan();
	p.streets_before = before;
	p.streets_after = plan.streets;
	this->SetNet(this->net, nullptr, {}, plan.streets);
	r.end = {at.x, at.y, this->land.Height(at.x, at.y)};
	r.id = plan.fresh;
	this->Pay(cost, p, r);
	r.cost = plan.cost;
	if (!plan.pads.empty()) {
		FitLand(this->land, *this->net, {}, {}, parallel, p.land, plan.pads);
		this->Bare(p, plan.pads, true);
	}
	for (auto &[id, yard] : before->yards) if (!plan.streets->yards.contains(id)) {
		this->FreeGround(PadsOf(yard), p.land);
		this->Bare(p, PadsOf(yard), false);
	}
	for (const LandChange &change : p.land) r.tiles.push_back(change.tile);
	this->Remember(player, std::move(p));
	if (!plan.houses.empty()) this->past[player].back().tied = true;
	r.ok = true;
	return r;
}

Result World::Run(uint8_t player, const BuildRing &c, const Parallel &parallel)
{
	Result r;
	if (!this->traffic) { r.message = "There is no traffic here."; return r; }
	const Vec2 half = this->land.Reach(), at{c.draft.x / 1000.0, c.draft.y / 1000.0};
	if (std::abs(at.x) > half.x || std::abs(at.y) > half.y || c.draft.radius < 0) return r;
	const auto around = this->LookAround({std::shared_ptr<void>(), this->woods.get()}, this->payer);
	const RingPlan plan = PlanRing(this->Here(), this->traffic->Map(), this->stations->Plan(), this->payer, c.draft, around.get());
	if (!plan.ok) { r.message = plan.problem; return r; }
	bool town = false;
	for (auto &[id, parts] : plan.split) town |= this->net->GetEdge(id)->owner == 0;
	if (town || !plan.houses.empty()) if (r.message = this->Council(at, plan.houses.empty() ? "road works" : "demolishing"); !r.message.empty()) return r;
	if (r.message = this->traffic->Danger(plan); !r.message.empty()) return r;
	if (r.message = this->CannotPay(plan.cost); !r.message.empty()) return r;
	const int64_t cost = plan.cost - this->PullAll(player, plan.houses, r);
	Past p;
	p.net_before = this->net;
	p.net_after = plan.after;
	if (plan.streets != this->traffic->Plan()) { p.streets_before = this->traffic->Plan(); p.streets_after = plan.streets; }
	/* First the roads are cut where the ring will be, so that everybody on them stays where they are. */
	std::vector<EdgePtr> gone;
	for (uint32_t id : plan.gone) gone.push_back(plan.divided->edges[id]);
	p.Cut(plan.split, *plan.divided);
	this->SetNet(plan.divided, nullptr, plan.split, plan.streets);
	this->SetNet(plan.after, nullptr, {}, plan.streets);
	if (plan.layout && plan.layout != this->stations->Plan()) { p.layout_before = this->stations->Plan(); p.layout_after = plan.layout; this->Platforms(plan.layout); }
	r.end = {at.x, at.y, this->land.Height(at.x, at.y)};
	this->Pay(cost, p, r);
	r.cost = plan.cost;
	if (!gone.empty()) this->FreeLand(gone, p.land);
	FitLand(this->land, *this->net, plan.fresh, plan.touched, parallel, p.land);
	this->woods->Log(&p.woods);
	this->scars.Log(&p.scars);
	for (uint32_t id : plan.fresh) {
		const Edge &e = *this->net->GetEdge(id);
		this->woods->ClearAlong(e.Open(), TreeRoom(e));
		this->scars.MarkAlong(e.Open(), RulesOf(e).flat + 7, this->woods->month);
	}
	for (const EdgePtr &e : gone) this->scars.MarkAlong(e->Open(), RulesOf(*e).flat + 3, this->woods->month);
	this->woods->Log(nullptr);
	this->scars.Log(nullptr);
	this->woods_copy = nullptr;
	for (const LandChange &change : p.land) r.tiles.push_back(change.tile);
	this->Remember(player, std::move(p));
	if (!plan.houses.empty()) this->past[player].back().tied = true;
	r.ok = true;
	return r;
}

Result World::Run(uint8_t, const DriveSide &c, const Parallel &)
{
	Result r;
	if (!this->traffic) { r.message = "There is no traffic here."; return r; }
	auto now = std::make_shared<Streets>(*this->traffic->Plan());
	if (now->left_hand == c.left) { r.message = c.left ? "Traffic drives on the left already." : "Traffic drives on the right already."; return r; }
	now->left_hand = c.left;
	if (r.message = this->traffic->Danger(now); !r.message.empty()) return r;
	this->SetNet(this->net, nullptr, {}, now);
	r.ok = true;
	return r;
}

Result World::Run(uint8_t, const TrafficCommand &c, const Parallel &)
{
	Result r;
	if (!this->traffic) { r.message = "There are no depots here."; return r; }
	const Place place = this->Here();
	Traffic::Scene scene{*this->economy, *this->stations, place};
	const Answer a = this->traffic->Do(this->payer, c, scene);
	r.ok = a.ok; r.message = a.message; r.cost = a.cost; r.id = a.id;
	return r;
}

} // namespace rv
