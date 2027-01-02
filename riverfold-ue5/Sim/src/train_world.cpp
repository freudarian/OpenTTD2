// Riverfold: trains, signals, depots and waypoints in the world.
#include "rv/tuning.h"
#include "rv/world.h"
#include "rv/safe.h"

namespace rv {

void FitLand(Terrain &land, const Network &net, const std::vector<uint32_t> &edges, const std::vector<uint32_t> &nodes, const Parallel &parallel, std::vector<LandChange> &log, const std::vector<Corridor> &pads = {}); // world.cpp

/** Every change of roads and tracks goes through here, so that trains and road vehicles follow. @param rails Null: signals, depots and waypoints stay as they are. @param streets The same for those beside roads. */
void World::SetNet(NetworkPtr now, RailsPtr rails, const std::map<uint32_t, std::vector<uint32_t>> &split, StreetsPtr streets, const std::map<uint32_t, MovedTo> &joined)
{
	this->net = now;
	if (this->railway) this->railway->SetRails(now, rails ? std::move(rails) : this->railway->Plan(), split, joined);
	if (this->traffic) this->traffic->SetStreets(std::move(now), streets ? std::move(streets) : this->traffic->Plan(), split, joined);
}

/** Why the track cannot go or change now, for the player. Empty when it can. @param gone It goes, so whatever stands on it matters too. */
std::string World::InUse(const Edge &e, bool gone) const
{
	if (e.kind == Kind::Canal) {
		if (gone) for (const Lock &l : e.locks) if (this->locks.Busy(l.id)) return "A ship is in a lock of this canal. Try again when it has passed.";
		if (gone && this->ships) for (auto &[id, s] : this->ships->ships) if (this->ships->Afloat(s) && NearestOf(e, s.p, false).distance < CANAL_HALF) return s.name + " is on this canal. Try again when it has passed.";
		return "";
	}
	if (e.kind != Kind::Track) {
		if (!gone || !this->traffic) return "";
		if (HoldsStreets(*this->traffic->Plan(), e.id)) return "There is a depot or a waypoint here. Remove that first.";
		return this->traffic->Holds(e.id) ? "A vehicle is on this road. Try again when it has passed." : "";
	}
	if (gone && this->railway && HoldsRails(*this->railway->Plan(), *this->net, e.id)) return "There is a depot or a waypoint here. Remove that first.";
	if (this->railway) if (const uint32_t id = this->railway->Holder(e.id)) return rv::ItemOf(this->railway->trains, id).name + " is on this track, or on its way there. Try again when the train has passed.";
	return this->TrainOn(e.id) ? "A train is on this track, or on its way there. Try again when it has passed." : "";
}

/** Brushes and trees may come back where this ground was, except beside what is still there. */
void World::FreeGround(const std::vector<Corridor> &gone, std::vector<LandChange> &log)
{
	std::vector<int> tiles;
	Vec2 low = rv::ItemOf(rv::ItemOf(gone, 0).line, 0).XY(), high = low;
	for (const Corridor &c : gone) {
		for (int tile : Terrain::TilesAround(c)) tiles.push_back(tile);
		for (Vec3 q : c.line) { low = {std::min(low.x, q.x), std::min(low.y, q.y)}; high = {std::max(high.x, q.x), std::max(high.y, q.y)}; }
	}
	std::sort(tiles.begin(), tiles.end());
	tiles.erase(std::unique(tiles.begin(), tiles.end()), tiles.end());
	const Vec2 far{200, 200};
	std::vector<Corridor> beside;
	for (uint32_t id : this->net->Near(low.x - far.x, low.y - far.y, high.x + far.x, high.y + far.y)) { beside.push_back(CorridorOf(*this->net->GetEdge(id))); beside.back().old = true; }
	for (Corridor &c : this->PadsNear(low - far, high + far)) beside.push_back(std::move(c));
	this->land.Release(tiles, beside, log);
	this->KeepPads(tiles, log);
}

/** Fells the trees where a depot comes or goes, and leaves bare ground. */
void World::Bare(Past &p, const std::vector<Corridor> &pads, bool trees)
{
	this->woods->Log(&p.woods);
	this->scars.Log(&p.scars);
	for (const Corridor &pad : pads) {
		std::vector<Vec2> line;
		for (Vec3 q : pad.line) line.push_back(q.XY());
		if (trees) { this->Displease(p, rv::ItemOf(line, 0), -this->woods->CountAlong(line, pad.half_width + 3), 150); this->woods->ClearAlong(line, pad.half_width + 3); }
		this->scars.MarkAlong(line, pad.half_width + 4, this->woods->month);
	}
	this->woods->Log(nullptr);
	this->scars.Log(nullptr);
	this->woods_copy = nullptr;
}

/** Whether the ground of a depot that was removed is still empty. */
bool World::FreeForDepot(const Depot &d) const
{
	const auto around = this->LookAround({std::shared_ptr<void>(), this->woods.get()}, this->payer);
	for (double at = 1; at < tune::SHED; at += 2) {
		const Vec2 p = d.p.XY() + d.in * at;
		const Vec3 q{p.x, p.y, d.p.z};
		if (around->InTheWay(q, tune::SHED_HALF) || around->OnStation(q, tune::SHED_HALF)) return false;
		for (uint32_t id : this->net->Near(p.x - 20, p.y - 20, p.x + 20, p.y + 20)) {
			const Edge &e = *this->net->GetEdge(id);
			if (e.a != d.node && e.b != d.node && NearestOf(e, p, false).distance <= tune::SHED_HALF + RulesOf(e).side) return false;
		}
	}
	return true;
}

Result World::Run(uint8_t player, const BuildRails &c, const Parallel &parallel)
{
	Result r;
	if (!this->railway) { r.message = "There are no signals and depots here."; return r; }
	const RailDraft &d = c.draft;
	const Vec2 half = this->land.Reach(), at{d.ax / 1000.0, d.ay / 1000.0};
	if (std::abs(at.x) > half.x || std::abs(at.y) > half.y || d.kind >= SignalKind::COUNT || d.look >= SignalLook::COUNT) return r;
	auto around = this->LookAround({std::shared_ptr<void>(), this->woods.get()}, this->payer);
	const Place place = this->Here();
	RailPlan plan = PlanRails(place, this->railway->Map(), this->stations->Plan(), this->payer, d, this->railway->LongestOf(this->payer), around.get());
	if (!plan.ok) { r.message = plan.problem; return r; }
	if (r.message = this->railway->Danger(plan.rails); !r.message.empty()) return r;
	if (r.message = this->CannotPay(plan.cost); !r.message.empty()) return r;
	Past p;
	const RailsPtr before = this->railway->Plan();
	p.rails_before = before;
	p.rails_after = plan.rails;
	this->SetNet(this->net, plan.rails);
	r.end = {at.x, at.y, this->land.Height(at.x, at.y)};
	r.id = plan.fresh.empty() ? 0 : plan.fresh.front();
	this->Pay(plan.cost, p, r);
	if (!plan.pads.empty()) {
		FitLand(this->land, *this->net, {}, {}, parallel, p.land, plan.pads);
		this->Bare(p, plan.pads, true);
	}
	for (auto &[id, depot] : before->depots) if (!plan.rails->depots.contains(id)) {
		this->FreeGround(PadsOf(depot), p.land);
		this->Bare(p, PadsOf(depot), false);
	}
	for (const LandChange &change : p.land) r.tiles.push_back(change.tile);
	this->Remember(player, std::move(p));
	r.ok = true;
	return r;
}

Result World::Run(uint8_t, const TrainCommand &c, const Parallel &)
{
	Result r;
	if (!this->railway) { r.message = "There are no depots here."; return r; }
	const Place place = this->Here();
	Railway::Scene scene{*this->economy, *this->stations, place, &this->locks, &this->leaves};
	Answer a = this->railway->Do(this->payer, c, scene);
	r.ok = a.ok; r.message = a.message; r.cost = a.cost; r.id = a.id;
	return r;
}

void World::StepTrains()
{
	const StreetsPtr streets = this->traffic->Plan(); // Road works can end during the step.
	const Place place = this->Here();
	this->leaves.Follow(this->net);
	Railway::Scene scene{*this->economy, *this->stations, place, &this->locks, &this->leaves};
	scene.no_crashes = this->story.no_crashes;
	scene.woods = this->woods.get();
	const auto around = this->LookAround({std::shared_ptr<void>(), this->woods.get()}, 0);
	scene.around = around.get();
	this->railway->Step(scene);
	this->traffic->Step(scene, [&](uint32_t edge, double s, double seconds) { return this->railway->Coming(edge, s, seconds); });
	this->ships->Step(scene);
	this->leaves.Step([&](const LeafSite &x) {
		const double from = x.s - x.half - 1, to = x.s + x.half + 1;
		return !this->traffic->Upon(x.edge, from, to) && !this->railway->Claimed(x.edge, from, to);
	});
	this->planes->Step(scene);
}

} // namespace rv
