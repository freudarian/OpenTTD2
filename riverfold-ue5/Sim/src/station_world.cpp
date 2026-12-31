// Riverfold: stations in the world: building and removing them, and what vehicles do for the towns.
#include "rv/tuning.h"
#include "rv/world.h"
#include "rv/safe.h"

namespace rv {

void FitLand(Terrain &land, const Network &net, const std::vector<uint32_t> &edges, const std::vector<uint32_t> &nodes, const Parallel &parallel, std::vector<LandChange> &log, const std::vector<Corridor> &pads = {}); // world.cpp

/* ---------------------------------------------------------------- What the economy asks */

void World::Claims(const Party &party, Cargo kind, std::vector<Claim> &out) const { if (this->stations) this->stations->Claims(party, kind, out); }
void World::Arrive(uint32_t station, Packet packet) { this->stations->Arrive(station, std::move(packet), *this->economy); }

std::vector<Cargo> World::Lacks(uint32_t town) const
{
	auto t = this->towns->list.find(town);
	return t == this->towns->list.end() ? std::vector<Cargo>{} : this->towns->Lacks(t->second, *this->map, this->economy->clock.day);
}

Want World::Draws(uint32_t town) const
{
	auto t = this->towns->list.find(town);
	if (t == this->towns->list.end()) return Want::Travel;
	Want why = t->second.jobs > t->second.people ? Want::Jobs : Want::Travel;
	/* What companies built there gives people a reason to come. */
	if (this->stations) for (auto &[id, slab] : this->stations->Plan()->slabs) if (slab.dock || slab.field.size) {
		auto s = this->stations->all.find(slab.station);
		if (s == this->stations->all.end() || s->second.town != town) continue;
		if (slab.dock) return Want::Harbour;
		why = Want::Airport;
	}
	return why;
}

Facts World::FactsOf(uint8_t company) const
{
	Facts facts;
	if (!this->stations) return facts;
	facts.stations = this->stations->Parts(company);
	facts.served = this->stations->Served(company, this->economy->clock.tick);
	double track = 0, road = 0, canal = 0;
	for (const EdgePtr &e : this->net->edges) if (e && e->owner == company) (e->kind == Kind::Track ? track : e->kind == Kind::Canal ? canal : road) += e->Length() * (e->kind == Kind::Track ? SpecOf(e->rail).keep / 1000.0 : 1);
	facts.track = std::llround(track); facts.road = std::llround(road); facts.canal = std::llround(canal);
	const Facts trains = this->railway->FactsOf(company, this->economy->clock.day);
	facts.vehicles = trains.vehicles; facts.earning = trains.earning; facts.losing = trains.losing;
	facts.old_vehicles = trains.old_vehicles; facts.worst = trains.worst;
	const Facts roads = this->traffic->FactsOf(company, this->economy->clock.day);
	facts.worst = !roads.old_vehicles ? facts.worst : !facts.old_vehicles ? roads.worst : std::min(facts.worst, roads.worst);
	facts.vehicles += roads.vehicles; facts.earning += roads.earning; facts.losing += roads.losing; facts.old_vehicles += roads.old_vehicles;
	const Facts sails = this->ships->FactsOf(company, this->economy->clock.day);
	facts.worst = !sails.old_vehicles ? facts.worst : !facts.old_vehicles ? sails.worst : std::min(facts.worst, sails.worst);
	facts.vehicles += sails.vehicles; facts.earning += sails.earning; facts.losing += sails.losing; facts.old_vehicles += sails.old_vehicles;
	const Facts flies = this->planes->FactsOf(company, this->economy->clock.day);
	facts.worst = !flies.old_vehicles ? facts.worst : !facts.old_vehicles ? flies.worst : std::min(facts.worst, flies.worst);
	facts.vehicles += flies.vehicles; facts.earning += flies.earning; facts.losing += flies.losing; facts.old_vehicles += flies.old_vehicles;
	int64_t squares = 0;
	for (auto &[at, owner] : this->lands->owner) squares += owner == company;
	facts.property = trains.property + roads.property + sails.property + flies.property + this->economy->Cost(squares * LAND_PRICE / 2); facts.signals = trains.signals;
	return facts;
}

void World::Merged(uint8_t from, uint8_t to)
{
	this->railway->Merged(from, to);
	this->traffic->Merged(from, to);
	this->ships->Merged(from, to);
	this->planes->Merged(from, to);
	this->PassProperty(from, to);
	this->stations->Merged(from, to);
	this->towns->Merged(from, to); this->homes_copy = nullptr;
	auto now = std::make_shared<Network>(*this->net);
	for (const EdgePtr &e : this->net->edges) if (e && e->owner == from) { auto copy = std::make_shared<Edge>(*e); copy->owner = to; now->Replace(copy); }
	this->SetNet(now);
	this->again.clear();
	this->past.clear(); // What was built by the old company cannot be undone for the new one.
}

void World::Closed(uint8_t company)
{
	this->PassProperty(company, 0);
	this->stations->Leaves(company, 0);
	std::vector<Corridor> sheds;
	for (auto &[id, d] : this->railway->Plan()->depots) if (d.company == company) for (Corridor &c : PadsOf(d)) sheds.push_back(std::move(c));
	for (auto &[id, y] : this->traffic->Plan()->yards) if (y.company == company) for (Corridor &c : PadsOf(y)) sheds.push_back(std::move(c));
	for (auto &[id, y] : this->ships->Harbour()->yards) if (y.company == company) for (Corridor &c : PadsOf(y)) sheds.push_back(std::move(c));
	{
		const Place place = this->Here();
		Railway::Scene scene{*this->economy, *this->stations, place};
		this->railway->Closed(company, scene);
		this->traffic->Closed(company, scene);
		this->ships->Closed(company, scene);
		this->planes->Closed(company, scene);
	}
	auto now = std::make_shared<Layout>(*this->stations->Plan());
	auto gone = [&](uint32_t station) { return rv::ItemOf(now->owners, station) == company; };
	std::erase_if(now->berths, [&](const auto &b) { return gone(b.second.station); });
	std::erase_if(now->slabs, [&](const auto &s) { return gone(s.second.station); });
	std::erase_if(now->owners, [&](const auto &o) { return o.second == company; });
	this->Platforms(now);
	this->towns->Merged(company, 0); this->homes_copy = nullptr;
	/* Its tracks go, and its roads and canals are for everybody from now on. */
	auto net = std::make_shared<Network>(*this->net);
	std::vector<EdgePtr> tracks;
	std::vector<uint32_t> touched;
	for (const EdgePtr &e : this->net->edges) {
		if (!e || e->owner != company) continue;
		if (e->kind == Kind::Track && this->InUse(*e, true).empty()) { tracks.push_back(e); this->DropEdge(*net, *e, touched); continue; }
		auto copy = std::make_shared<Edge>(*net->GetEdge(e->id));
		copy->owner = 0; copy->toll = 0;
		net->Replace(copy);
	}
	RailsPtr rails = this->railway->Plan();
	for (const EdgePtr &e : tracks) rails = WithoutEdge(rails, e->id);
	this->SetNet(net, rails);
	std::vector<LandChange> log;
	this->FreeLand(tracks, log);
	for (const Corridor &c : sheds) this->FreeGround({c}, log);
	for (const LandChange &c : log) this->changed.push_back(c.tile);
	for (const EdgePtr &e : tracks) this->scars.MarkAlong(e->line, RulesOf(*e).flat + 3, this->woods->month);
	this->again.clear();
	this->past.clear();
}

/* ---------------------------------------------------------------- Building */

/** Puts platforms and stops into the world. */
void World::Platforms(LayoutPtr now, StationStyle style)
{
	const LayoutPtr old = this->stations->Plan();
	for (auto &[id, company] : old->owners) if (!now->owners.contains(id)) this->towns->Forget(id);
	this->stations->SetLayout(std::move(now), *this->economy, this->Here(), style);
	for (const auto &[id, t] : this->towns->list) if (!t.statues.empty()) this->RefreshRights(t);
}

/** Airports are planned with the stations alone, so the rule for them stands there as well. */
void World::FollowSettings()
{
	const uint8_t rule = uint8_t(this->economy->settings[Setting::AirportRule]), most = uint8_t(this->economy->settings[Setting::AirportsPerTown]);
	if (this->stations->Plan()->airport_rule == rule && this->stations->Plan()->airports_most == most) return;
	auto now = std::make_shared<Layout>(*this->stations->Plan());
	now->airport_rule = rule; now->airports_most = most;
	this->Platforms(now);
}

/** Whether each platform and stop still has its track or road. */
bool World::Holds(const Layout &layout, const Network &net) const
{
	for (auto &[id, b] : layout.berths) {
		if (b.kind == StopKind::Dock || b.kind == StopKind::Air) continue;
		const Edge *e = net.GetEdge(b.edge);
		if (!e || b.to > e->Length() + 0.1 || (e->path.At(b.from) - b.line.front()).Length() > 0.5) return false;
	}
	return true;
}

Result World::Run(uint8_t player, const BuildStation &c, const Parallel &parallel)
{
	Result r;
	if (!this->stations) { r.message = "There are no stations here."; return r; }
	const Vec2 half = this->land.Reach();
	const StationDraft &d = c.draft;
	if (d.kind >= StopKind::COUNT || !Known(d.style) || d.tracks < 1 || d.tracks > 12) return r;
	if (this->economy->Today().year < SpecOf(d.style).from) { r.message = "This kind of station does not exist yet."; return r; }
	if (r.message = this->Council({d.ax / 1000.0, d.ay / 1000.0}, "a new station"); !r.message.empty()) return r;
	auto around = this->LookAround({std::shared_ptr<void>(), this->woods.get()}, this->payer);
	StationPlan plan = PlanStation(this->Here(), this->stations->Plan(), this->payer, d, {-half.x, -half.y, half.x, half.y}, around.get());
	if (!plan.ok) { r.message = plan.problem; return r; }
	if (r.message = this->planes->Danger(*plan.layout); !r.message.empty()) return r;
	if (r.message = this->CannotPay(plan.cost); !r.message.empty()) return r;
	Past p;
	if (plan.after) {
		p.net_before = this->net; p.net_after = plan.after;
		if (plan.rails && this->railway && plan.rails != this->railway->Plan()) { p.rails_before = this->railway->Plan(); p.rails_after = plan.rails; }
		this->SetNet(plan.after, plan.rails, {}, nullptr, plan.joined);
	}
	p.layout_before = this->stations->Plan();
	p.layout_after = plan.layout;
	this->Platforms(plan.layout, plan.style);
	r.end = plan.area[plan.area.size() / 2];
	r.id = plan.station;
	this->Pay(plan.cost, p, r);
	if (!plan.fresh.empty() || !plan.pads.empty()) FitLand(this->land, *this->net, plan.fresh, plan.touched, parallel, p.land, plan.pads);
	if (plan.trees > 0) this->Displease(p, r.end.XY(), -plan.trees, 150);
	this->woods->Log(&p.woods);
	this->scars.Log(&p.scars);
	for (const std::vector<Vec2> &line : plan.felling) { this->woods->ClearAlong(line, plan.clear); this->scars.MarkAlong(line, plan.clear + 3, this->woods->month); }
	this->woods->Log(nullptr);
	this->scars.Log(nullptr);
	this->woods_copy = nullptr;
	for (const LandChange &change : p.land) r.tiles.push_back(change.tile);
	this->Remember(player, std::move(p));
	r.ok = true;
	return r;
}

Result World::RemovePlatform(uint8_t player, uint32_t part, Vec2 at)
{
	Result r;
	const LayoutPtr old = this->stations->Plan();
	StationPlan plan = PlanRemoval(old, this->payer, at, this->economy->Cost(1000000));
	if (!plan.ok) { r.message = plan.problem; return r; }
	for (auto &[id, b] : old->berths) if (!plan.layout->berths.contains(id) && this->stations->Busy(id)) { r.message = "A vehicle stands here. Try again when it has left."; return r; }
	if (r.message = this->traffic->Danger(*plan.layout); !r.message.empty()) return r;
	if (r.message = this->ships->Danger(*plan.layout); !r.message.empty()) return r;
	if (r.message = this->planes->Danger(*plan.layout); !r.message.empty()) return r;
	if (r.message = this->CannotPay(plan.cost); !r.message.empty()) return r;
	Past p;
	p.layout_before = old;
	p.layout_after = plan.layout;
	this->Platforms(plan.layout);
	this->Pay(plan.cost, p, r);
	/* Brushes may work here again, except beside what is still there. */
	if (auto slab = old->slabs.find(part); slab != old->slabs.end()) {
		this->FreeGround(PadsOf(slab->second), p.land);
		this->scars.Log(&p.scars);
		this->scars.MarkAlong(slab->second.line, slab->second.width / 2 + 1, this->woods->month);
		this->scars.Log(nullptr);
	}
	for (const LandChange &change : p.land) r.tiles.push_back(change.tile);
	this->Remember(player, std::move(p));
	r.ok = true;
	return r;
}

Result World::Run(uint8_t, const StationCommand &c, const Parallel &)
{
	Result r;
	if (!this->stations) { r.message = "There are no stations here."; return r; }
	Answer a = this->stations->Do(this->payer, c, *this->economy);
	if (const auto *share = std::get_if<ShareStations>(&c); share && a.ok) this->economy->TellOther(this->payer, share->company, share->on ? " lets your vehicles stop at its stations." : " closes its stations to your vehicles.");
	r.ok = a.ok; r.message = a.message; r.cost = a.cost; r.id = a.id;
	return r;
}

/* ---------------------------------------------------------------- Stations and towns */

/** What vehicles did in this step. */
void World::TellTowns()
{
	const int32_t day = this->economy->clock.day;
	for (const Heard &h : this->stations->heard) {
		const auto s = this->stations->all.find(h.station);
		if (s == this->stations->all.end()) continue;
		switch (h.type) {
			case Heard::Type::Visit: {
				/* Only a stop that serves houses counts for the town. */
				if (s->second.pull > 0 || s->second.town_takes) this->towns->Visit(h.town, h.station, h.company, s->second.x, s->second.y, day);
				break;
			}
			case Heard::Type::Left: this->towns->Left(h.town, h.company, h.kind, h.amount); break;
			case Heard::Type::Got: this->towns->Got(h.town, h.company, h.kind, h.amount, day); break;
		}
	}
	this->stations->heard.clear();
}

/** Exclusive rights and statues, as the stations need them. */
void World::RefreshRights(const TownData &t)
{
	if (t.exclusive && t.exclusive_until > this->economy->clock.day) this->stations->rights[t.id] = t.exclusive; else this->stations->rights.erase(t.id);
	if (!t.statues.empty()) for (auto &[id, s] : this->stations->all) if (s.town == t.id) s.statue = std::find(t.statues.begin(), t.statues.end(), s.company) != t.statues.end();
}

void World::Advertise(const TownData &t, const FavourSpec &spec)
{
	const int64_t until = this->economy->clock.tick + int64_t(spec.days) * tune::DAY_TICKS;
	for (auto &[id, s] : this->stations->all) {
		if (s.company != this->payer || (Vec2{s.x / 1000.0, s.y / 1000.0} - t.Centre()).Length() > t.Radius() + spec.reach) continue;
		/* A smaller campaign does not end a larger one. */
		if (this->economy->clock.tick < s.boost_until && s.boost > spec.points) continue;
		s.boost = spec.points;
		s.boost_until = until;
	}
}

} // namespace rv
