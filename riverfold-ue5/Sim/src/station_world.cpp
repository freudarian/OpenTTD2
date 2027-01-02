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

/** The largest square, up to @p most, that fits before the building of a station. */
uint8_t World::SquareFor(const Slab &slab, uint8_t most) const
{
	const Vec2 front = slab.HallFront(), left = front.Left(), middle = slab.HallAt().XY();
	const std::shared_ptr<Surroundings> around = this->LookAround({std::shared_ptr<void>(), this->woods.get()}, rv::ItemOf(this->stations->Plan()->owners, slab.station));
	const Vec2 far{SQUARES[most].out + SQUARES[most].half, SQUARES[most].out + SQUARES[most].half};
	const std::vector<uint32_t> roads = this->net->Near(middle.x - far.x, middle.y - far.y, middle.x + far.x, middle.y + far.y);
	for (; most > 0; most--) {
		/* With a metre of plants around it. The paving follows the land, so that must be nearly flat. */
		const SquareSize &size = SQUARES[most];
		const int deep = int(std::ceil((size.out + 1 - SQUARE_IN) / 2)), wide = int(std::ceil(size.half + 1));
		double low = 1e9, high = -1e9;
		bool free = true;
		std::vector<double> z(size_t((deep + 1) * (wide + 1)));
		for (int j = 0; j <= deep && free; j++) for (int i = 0; i <= wide && free; i++) {
			const Vec2 p = middle + front * (SQUARE_IN + (size.out + 1 - SQUARE_IN) * j / deep) + left * ((size.half + 1) * (2.0 * i / wide - 1));
			const double h = z[size_t(j * (wide + 1) + i)] = this->land.Height(p.x, p.y);
			low = std::min(low, h); high = std::max(high, h);
			free = high - low < 1.3 && h > 0.8 && this->land.Water(p.x, p.y, h) == Terrain::NO_WATER && this->map->Inside(p.x, p.y, 10);
			/* Two steps are four metres. */
			if (most == 3 && free) free = (i < 2 || std::abs(h - z[size_t(j * (wide + 1) + i - 2)]) < 0.25) && (j < 2 || std::abs(h - z[size_t((j - 2) * (wide + 1) + i)]) < 0.25);
			if (free) free = !around->ForeignLand(p) && !around->InTheWay({p.x, p.y, h}, 0.3) && !around->OnStation({p.x, p.y, h}, 0.3);
			for (size_t k = 0; k < roads.size() && free; k++) if (const Edge &e = *this->net->GetEdge(roads[k]); NearestOf(e, p, false).distance < RulesOf(e).side + 0.3) free = false;
			if (free) for (auto &[id, o] : this->stations->Plan()->slabs) if (id != slab.id && o.OnSquare(p, 0)) { free = false; break; }
		}
		if (free) return most;
	}
	return 0;
}

void World::SetSlab(const Slab &slab)
{
	auto now = std::make_shared<Layout>(*this->stations->Plan());
	rv::ItemOf(now->slabs, slab.id) = slab;
	this->Platforms(now);
}

/** A station gets its square soon. Once a year it may grow with the station and its town. After many years the square and a busy station are renewed, which costs nothing. */
void World::MonthOfSquare(const Station &station)
{
	const int32_t year = this->economy->Today().year;
	const bool look = (this->tick / MONTH + station.id) % 12 == 0;
	const auto town = this->towns->list.find(station.town);
	const auto people = station.rated.find(Cargo::People);
	const int32_t live = town == this->towns->list.end() ? 0 : town->second.people, come = people == station.rated.end() ? 0 : people->second.in_month;
	std::vector<Slab> mine;
	for (auto &[id, s] : this->stations->Plan()->slabs) if (s.station == station.id && !s.bays && !s.dock && (look || (s.hall >= 0 && !s.square && s.year == year))) mine.push_back(s);
	for (const Slab &old : mine) {
		Slab now = old;
		if (come >= STATION_BUSY && year - std::max(old.year, old.renewed) >= STATION_YEARS + int32_t(station.id % 8)) now.renewed = year;
		if (old.hall >= 0) {
			uint8_t most = std::max<uint8_t>(1, old.square);
			while (most < 3 && come >= SQUARES[most + 1].people && live >= SQUARES[most + 1].town) most++;
			now.square = this->SquareFor(old, most);
			if (now.square > old.square || year - old.square_year >= SQUARE_YEARS) now.square_year = year;
		}
		if (!(now == old)) this->SetSlab(now);
		if (!now.square) continue;
		const Vec2 middle = now.HallAt().XY(), far{60, 60};
		this->woods->Clear(middle - far, middle + far, [&](Vec2 p) { return now.OnSquare(p, 1); });
		this->woods_copy = nullptr; // Also when no tree fell: the empty spots are noted, and a save needs them.
	}
}

/** Somebody built near by: what stands on a square makes it smaller. */
void World::SquaresNear(const std::vector<int> &tiles)
{
	if (!this->stations || !this->economy) return;
	std::vector<Slab> near;
	for (auto &[id, s] : this->stations->Plan()->slabs) if (s.square) {
		const Vec2 p = s.HallAt().XY();
		if (std::any_of(tiles.begin(), tiles.end(), [&](int tile) { const LandRect r = TileRect(tile); return p.x > r.x0 - 40 && p.y > r.y0 - 40 && p.x < r.x1 + 40 && p.y < r.y1 + 40; })) near.push_back(s);
	}
	for (const Slab &s : near) if (const uint8_t size = this->SquareFor(s, s.square); size != s.square) { Slab now = s; now.square = size; this->SetSlab(now); }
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
	if (!plan.dig.empty()) this->land.Dig(plan.dig, parallel, p.land);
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

std::string World::CannotJoin(uint8_t company, uint32_t into, uint32_t from) const
{
	if (!this->stations) return "There are no stations here.";
	if (std::string why = rv::CannotJoin(*this->stations->Plan(), company, into, from); !why.empty()) return why;
	const Dispatch *all[] = {this->railway.get(), this->traffic.get(), this->ships.get(), this->planes.get()};
	for (const Dispatch *d : all) if (d) for (auto &[id, l] : d->lists) {
		bool a = false, b = false;
		for (const Order &o : l.orders) if (o.kind == OrderKind::Station) { a |= o.target == into; b |= o.target == from; }
		if (a && b) return "A line goes from one of them to the other. Take one of both out of its orders first.";
	}
	return "";
}
Result World::Join(const JoinStations &c)
{
	Result r;
	if (r.message = this->CannotJoin(this->payer, c.into, c.from); !r.message.empty()) return r;
	auto now = std::make_shared<Layout>(*this->stations->Plan());
	for (auto &[id, b] : now->berths) if (b.station == c.from) b.station = c.into;
	for (auto &[id, s] : now->slabs) if (s.station == c.from) s.station = c.into;
	now->owners.erase(c.from);
	const std::map<uint32_t, uint32_t> moved = this->stations->Join(c.into, c.from, *this->economy);
	Dispatch *all[] = {this->railway.get(), this->traffic.get(), this->ships.get(), this->planes.get()};
	for (Dispatch *d : all) if (d) d->StationsJoined(moved);
	for (auto &[company, x] : this->rivals.all) {
		auto follow = [&](RivalLine &l) { for (uint32_t &stop : l.stops) if (stop == c.from) stop = c.into; };
		follow(x.plan);
		for (RivalLine &l : x.lines) follow(l);
	}
	this->towns->StopsJoined(c.into, c.from);
	this->Platforms(now);
	const Station &s = rv::ItemOf(this->stations->all, c.into);
	r.end = {s.x / 1000.0, s.y / 1000.0, 0};
	r.id = c.into; r.ok = true;
	return r;
}

Result World::Run(uint8_t, const StationCommand &c, const Parallel &)
{
	Result r;
	if (!this->stations) { r.message = "There are no stations here."; return r; }
	if (const auto *join = std::get_if<JoinStations>(&c)) return this->Join(*join);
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
