// Riverfold: towns in the world. Here their plans become streets, houses and money.
#include "rv/addon.h"
#include "rv/tuning.h"
#include "rv/world.h"
#include "rv/safe.h"
#include <set>

namespace rv {

/** In the south a town follows its own ground: the rainforest or the desert. */
static TownLay LayAt(const MapPlan &map, const Terrain &land, Vec2 p)
{
	switch (map.Choices().climate) {
		case Climate::North: return TownLay::Cold;
		case Climate::Toy: return TownLay::Toy;
		case Climate::South: { const Cover g = land.CoverAt(p.x, p.y, land.Height(p.x, p.y)); return g.jungle > g.desert ? TownLay::Rainforest : TownLay::Desert; }
		default: return TownLay::Mild;
	}
}

void FitLand(Terrain &land, const Network &net, const std::vector<uint32_t> &edges, const std::vector<uint32_t> &nodes, const Parallel &parallel, std::vector<LandChange> &log, const std::vector<Corridor> &pads = {}); // world.cpp

static constexpr int TURN = 50;                    ///< Each town gets a turn once in so many steps.
static constexpr int64_t BUILDING = 100ll * 365 * tune::DAY_TICKS; ///< Speed is in buildings in 100 years, so this is one building.

Pad PadOf(const Building &b) { return {b.p.XY(), b.turn, b.width / 2 + 0.4, b.depth / 2 + 0.4, b.p.z - 0.15}; }

const Parallel &World::Workers() const
{
	static const Parallel serial = [](int count, const SafeFunction<void(int)> &work) { for (int i = 0; i < count; i++) work(i); };
	return this->workers ? *this->workers : serial;
}

std::shared_ptr<const Buildings> World::Homes() const
{
	if (this->towns && !this->homes_copy) this->homes_copy = std::make_shared<const Buildings>(this->towns->buildings);
	return this->homes_copy;
}

TownLand World::LandFor(const Surroundings *around) const
{
	return {this->land, *this->net, this->towns->buildings, *this->economy->Sites(), this->towns->districts, around, this->towns->rules, this->economy->clock.day, this->economy->Today().year};
}

/* ---------------------------------------------------------------- A new map */

void World::MakeTowns(const NewGame &game, const Parallel &parallel)
{
	this->towns = std::make_unique<Towns>();
	this->towns->rules = game.towns;
	const std::vector<TownPlace> &places = this->map->Towns();
	const int32_t day = this->economy->clock.day, year = this->economy->Today().year;
	std::vector<NewTown> made(places.size());
	const uint32_t seed = this->map->Choices().seed;
	auto each = [&](const SafeFunction<void(NewTown &, const TownPlace &)> &work) {
		/* The largest take most of the time, so they come first. The order changes nothing in the result. */
		std::vector<int> order;
		for (size_t i = 0; i < places.size(); i++) order.push_back(int(i));
		std::sort(order.begin(), order.end(), [&](int a, int b) { return places[a].people != places[b].people ? places[a].people > places[b].people : a < b; });
		parallel(int(order.size()), [&](int k) { work(made[order[k]], places[order[k]]); });
	};
	for (size_t i = 0; i < places.size(); i++) {
		TownData &t = made[i].town;
		t.id = uint32_t(i + 1);
		t.name = places[i].name;
		t.x = int32_t(std::lround(places[i].p.x * 1000)); t.y = int32_t(std::lround(places[i].p.y * 1000));
		t.people = places[i].people;
		t.lay = LayAt(*this->map, this->land, places[i].p); t.roomy = false;
		t.random.state = uint64_t(Hash(int32_t(i), 1, seed + 401)) << 32 | Hash(int32_t(i), 2, seed + 402);
		/* Towns differ a little from the pattern of the map. */
		int pattern = int(game.towns.pattern);
		if (t.random.Below(4) == 0) pattern += pattern == 0 ? 1 : pattern == int(Pattern::COUNT) - 1 ? -1 : t.random.Below(2) ? 1 : -1;
		t.pattern = Pattern(pattern);
	}
	auto join = [&] {
		auto all = std::make_shared<Network>();
		for (const NewTown &t : made) all->Append(t.net);
		this->net = all;
	};
	each([&](NewTown &t, const TownPlace &p) { MakeStreets(this->land, game.towns, t, p.people, year); });
	join();
	for (const NewTown &t : made) this->spots.push_back({t.town.id, t.town.name, t.town.Centre(), t.town.Radius(), t.town.people});

	/* Industries want to stand beside streets, before houses take all the room. */
	for (auto &[kind, p] : game.first) this->economy->Begin(kind, p, *this);
	this->economy->Populate(*this);
	const std::vector<SitePtr> &sites = *this->economy->Sites();
	each([&](NewTown &t, const TownPlace &p) { MakeHouses(this->land, game.towns, sites, t, p.people, day, year); });
	join();

	std::vector<Pad> pads;
	for (NewTown &t : made) {
		if (t.town.buildings == 0) continue; // No room for anything.
		for (auto &[cell, list] : t.buildings.Cells()) for (const BuildingPtr &b : *list) {
			auto copy = std::make_shared<Building>(*b);
			copy->id += this->towns->next_building - 1;
			copy->touches = TouchesOf(t.buildings, *b);
			pads.push_back(PadOf(*copy));
			this->woods->Clear(copy->p.XY() - Vec2{LONGEST, LONGEST}, copy->p.XY() + Vec2{LONGEST, LONGEST}, [&](Vec2 p) { return copy->Distance(p) < 2; });
			this->towns->buildings.Add(copy);
		}
		this->towns->next_building += t.next - 1;
		t.town.largest = t.town.homes;
		this->towns->list.emplace(t.town.id, t.town);
		this->towns->Count(t.town.id, day);
	}
	this->towns->next_town = uint32_t(places.size() + 1);

	std::vector<uint32_t> edges, nodes;
	for (const EdgePtr &e : this->net->edges) if (e) { edges.push_back(e->id); this->woods->ClearAlong(e->Open(), TreeRoom(*e)); }
	for (const NodePtr &n : this->net->nodes) if (n) nodes.push_back(n->id);
	std::vector<LandChange> log;
	FitLand(this->land, *this->net, edges, nodes, parallel, log);
	this->land.Level(pads, false, parallel, log);
	this->RefreshSpots();
	for (auto &[id, t] : this->towns->list) t.speed = this->towns->SpeedOf(t, *this->map, day);
}

void World::RefreshSpots()
{
	this->spots.clear();
	for (const auto &[id, t] : this->towns->list) this->spots.push_back({id, t.name, t.Centre(), t.Radius(), t.people, t.takes});
}

/** What the shops of a town pay for, as the stations need it. */
void World::RefreshPay(TownData &t)
{
	std::map<Cargo, int32_t> less;
	for (const auto &[kind, much] : t.shops) if (const int32_t pay = ShopPay(this->towns->ShopFull(t, kind)); pay < 1000) less[kind] = pay;
	if (less.empty()) { this->stations->pays.erase(t.id); return; }
	this->stations->pays[t.id] = less;
	if (t.overfull) return;
	t.overfull = 1;
	this->economy->Tell(NewsKind::ShopsFull, 1, 0, {Party::Type::Town, t.id}, t.x, t.y, "The shops of " + t.name + " have more " + SpecOf(less.begin()->first).name + " than they can sell. The town pays less until less of it comes.", t.name);
}

/* ---------------------------------------------------------------- Building */

void World::BuildStreet(const Plan &plan)
{
	this->SetNet(plan.after, plan.rails, plan.split, plan.streets);
	if (plan.layout && plan.layout != this->stations->Plan()) this->Platforms(plan.layout);
	std::vector<LandChange> log;
	FitLand(this->land, *this->net, plan.fresh, plan.touched, this->Workers(), log);
	for (const LandChange &c : log) this->changed.push_back(c.tile);
	for (uint32_t id : plan.fresh) {
		const Edge &e = *this->net->GetEdge(id);
		this->woods->ClearAlong(e.Open(), TreeRoom(e));
		this->scars.MarkAlong(e.Open(), RulesOf(e).flat + 7, this->woods->month);
	}
	this->woods_copy = nullptr;
}

/** Works out again which houses touch each other. */
void World::Touch(Vec2 p)
{
	Buildings &all = this->towns->buildings;
	for (const BuildingPtr &b : all.Near(p - Vec2{LONGEST, LONGEST}, p + Vec2{LONGEST, LONGEST})) if (uint8_t now = TouchesOf(all, *b); now != b->touches) {
		auto copy = std::make_shared<Building>(*b);
		copy->touches = now;
		all.Add(copy);
	}
}

void World::Raise(Building b)
{
	if (b.id == 0) b.id = this->towns->next_building++;
	const Vec2 p = b.p.XY(), wide{LONGEST + 4, LONGEST + 4};
	std::vector<LandChange> log;
	this->land.Level({PadOf(b)}, false, this->Workers(), log);
	for (const LandChange &c : log) this->changed.push_back(c.tile);
	auto inside = [&](Vec2 q) { return b.Distance(q) < 2; };
	this->woods->Clear(p - wide, p + wide, inside);
	this->scars.Mark(p - wide, p + wide, this->woods->month, [&](Vec2 q) { return b.Distance(q) < 4; });
	this->Stand(b);
}

/** A building on ground that is ready for it. */
void World::Stand(const Building &b)
{
	TownData &t = rv::ItemOf(this->towns->list, b.town);
	t.begun += b.Homes(); t.buildings++; t.have[size_t(LikeOf(b.kind))] += Counted(b.kind);
	this->towns->buildings.Add(std::make_shared<Building>(b));
	this->Touch(b.p.XY());
	this->homes_copy = nullptr; this->woods_copy = nullptr;
}

void World::Demolish(const Building &b)
{
	const Vec2 p = b.p.XY(), wide{LONGEST + 4, LONGEST + 4};
	this->towns->buildings.Remove(b);
	this->scars.Mark(p - wide, p + wide, this->woods->month, [&](Vec2 q) { return b.Distance(q) < 3; });
	this->Touch(p);
	this->homes_copy = nullptr;
}

/** After a road is gone: brushes still may not dig below the houses. */
void World::KeepPads(const std::vector<int> &tiles, std::vector<LandChange> &log)
{
	if (!this->towns) return;
	std::map<uint32_t, Pad> pads;
	for (int tile : tiles) {
		LandRect r = TileRect(tile);
		for (const BuildingPtr &b : this->towns->buildings.Near({r.x0 - LONGEST, r.y0 - LONGEST}, {r.x1 + LONGEST, r.y1 + LONGEST})) pads.emplace(b->id, PadOf(*b));
	}
	std::vector<Pad> list;
	for (auto &[id, pad] : pads) list.push_back(pad);
	this->land.Level(list, true, this->Workers(), log);
}

/** One building, or one street. False when there is no place for anything. @param at_once: otherwise a street comes some steps later. */
bool World::TownBuilds(TownData &t, bool at_once)
{
	auto around = this->LookAround({std::shared_ptr<void>(), this->woods.get()}, 0);
	const TownLand w = this->LandFor(around.get());
	Building b;
	std::vector<BuildingPtr> old;
	if (BuildingKind kind = Missing(t, w.year, 0, &w.buildings); kind != BuildingKind::COUNT && t.random.Below(6) == 0 && PlanSpecial(w, t, kind, b)) {
		this->Raise(b);
		this->economy->Tell(NewsKind::TownBuilding, 1, 0, {Party::Type::Town, t.id}, int32_t(std::lround(b.p.x * 1000)), int32_t(std::lround(b.p.y * 1000)), t.name + " builds a " + SpecOf(kind).name + ".", t.name);
		return true;
	}
	const bool larger_first = t.random.Below(100) < (t.people > 1000 ? 40u : 12u);
	auto larger = [&] {
		if (!PlanLarger(w, t, b, old)) return false;
		for (const BuildingPtr &o : old) this->Demolish(*o);
		this->Raise(b);
		return true;
	};
	if (larger_first && larger()) return true;
	if (PlanPlot(w, t, b)) { this->Raise(b); return true; }
	auto street = [&](Plan &plan) {
		if (!this->towns->rules.streets) return false;
		/* Few towns lie at a hill, so they look for a tunnel often and seldom find one. */
		if (t.people >= 800 && t.random.Below(3) == 0 && PlanTunnel(w, t, t.Radius() * 1.08, plan)) return true;
		return PlanStreet(w, t, t.Radius() * 1.08, plan);
	};
	if (Plan plan; street(plan)) {
		if (at_once) { this->BuildStreet(plan); return true; }
		std::set<int32_t> tiles;
		for (uint32_t id : plan.fresh) for (int tile : Terrain::TilesAround(CorridorOf(*plan.after->GetEdge(id)))) tiles.insert(tile);
		t.prepare.assign(tiles.begin(), tiles.end());
		t.street = plan.draft;
		t.wants_street = 1;
		return true;
	}
	return !larger_first && larger();
}

/** The land of a new street costs the most time, so each step does a small part. */
void World::NextStreet(TownData &t)
{
	while (!t.prepare.empty()) {
		const int32_t tile = t.prepare.back();
		t.prepare.pop_back();
		if (this->land.Prepare(tile)) return;
	}
	t.wants_street = 0;
	auto around = this->LookAround({std::shared_ptr<void>(), this->woods.get()}, 0);
	if (Plan plan; !t.frozen && PlanAgain(this->LandFor(around.get()), t.street, plan) && this->ShipsCutOff(*plan.after).empty()) this->BuildStreet(plan);
}

void World::StepTowns()
{
	Towns &all = *this->towns;
	/* One street at a time. */
	for (auto &[id, t] : all.list) if (t.wants_street) { this->NextStreet(t); break; }
	for (auto &[id, t] : all.list) {
		if (id % TURN != this->tick % TURN) continue;
		this->RefreshRights(t);
		t.meter += int64_t(t.speed) * TURN;
		if (t.meter < BUILDING) continue;
		if (t.wants_street) continue;
		if (this->TownBuilds(t, false)) { t.meter -= BUILDING; t.failed = 0; } else { t.meter = BUILDING * 3 / 4; t.failed++; }
	}
	/* The month of each town falls on another step, so that none takes long. */
	for (auto &[id, t] : all.list) if (id * 17 % MONTH == this->tick % MONTH) this->TownMonth(t);
}

void World::TownMonth(TownData &t)
{
	Towns &all = *this->towns;
	const int32_t day = this->economy->clock.day;
	/* Work in busy industries near by, and water from their towers. */
	t.work_near = 0;
	for (const auto &[number, i] : this->economy->industries) {
		const double far = (t.Centre() - i.site->Middle()).Length() - t.Radius();
		if (far < 900) t.work_near += this->economy->LifeOf(i) * 6 / 10;
		if (far < 0 && LikeOf(i.kind) == Works::WaterTower && day - i.last_got < 45) all.Got(t.id, 0, Cargo::Water, 1, day);
	}
	all.Month(t.id, day);
	this->ForgetPlots(t.id);
	this->MonthOfGreat(t);
	t.speed = all.SpeedOf(t, *this->map, day);
	static constexpr int32_t STEPS[] = {500, 1000, 2000, 5000, 10000, 20000, 50000, 100000};
	for (int32_t step : STEPS) if (t.people >= step && t.largest < step && t.past.size() > 1) this->economy->Tell(NewsKind::TownGrows, 1, 0, {Party::Type::Town, t.id}, t.x, t.y, t.name + " now has more than " + std::to_string(step) + " people.", t.name);
	/* And who carries its people or mail shares in it. Ten steps for each town. */
	for (int32_t i = 3; i < int32_t(std::size(STEPS)); i++) if (t.people >= STEPS[i] && t.largest < STEPS[i] && t.past.size() > 1 && t.id < 200000) for (const auto &[company, s] : t.served) if (s.people_month + s.mail_month > 0 && this->economy->companies.contains(company))
		this->economy->Reach(company, int32_t(Feat::Town) + int32_t(t.id) * 10 + i, 0, " has helped " + t.name + " grow to more than " + std::to_string(STEPS[i]) + " people.", 0, {Party::Type::Town, t.id}, t.x, t.y);
	t.largest = std::max(t.largest, t.people);
	for (TownSpot &s : this->spots) if (s.id == t.id) { s.people = t.people; s.radius = t.Radius(); }
	this->RefreshPay(t);

	this->homes_copy = nullptr;
}

/* ---------------------------------------------------------------- The council */

std::string World::Council(Vec2 p, const char *what) const
{
	if (!this->towns || this->Creative() || this->story.remove_all) return "";
	const TownData *t = this->towns->At(p, 60);
	return t ? this->towns->Refuses(t->id, this->payer, what, this->economy->settings[Setting::Councils]) : "";
}

void World::Displease(Past &past, Vec2 p, int32_t change, double beyond)
{
	if (!this->towns || change == 0) return;
	const TownData *t = this->towns->At(p, beyond);
	if (!t) return;
	const int32_t before = t->OpinionOf(this->payer);
	this->towns->Judge(t->id, this->payer, change, true);
	past.opinions.push_back({t->id, t->OpinionOf(this->payer) - before});
}

/* ---------------------------------------------------------------- Commands */

Result World::Run(uint8_t player, const TownCommand &c, const Parallel &)
{
	if (!this->towns) { Result r; r.message = "There are no living towns here."; return r; }
	return std::visit([&](const auto &one) { return this->Run(player, one); }, c);
}

static Result No(std::string why) { Result r; r.message = std::move(why); return r; }
static Result Yes() { Result r; r.ok = true; return r; }
static const char *ONLY_CREATIVE = "This is only possible in Creative.";

Result World::Run(uint8_t, const FoundTown &c) { return this->Found(c, true); }

TownPlan PlanTown(const TownLand &w, const MapPlan &map, const std::vector<TownSpot> &towns, const FoundTown &c, uint32_t id, bool free)
{
	TownPlan plan;
	auto no = [&](std::string why) { plan.problem = std::move(why); return plan; };
	const Vec2 p{c.x / 1000.0, c.y / 1000.0};
	TownData &t = plan.town;
	t.id = id; t.x = c.x; t.y = c.y; t.people = c.people; t.pattern = c.pattern;
	t.lay = LayAt(map, w.land, p); t.roomy = false;
	if (!w.rules.founding && !free) return no("Companies cannot found towns in this game.");
	if (c.pattern >= Pattern::COUNT || c.people < 40 || c.people > (free ? 3000 : 600)) return no("This is not a possible size for a new town.");
	plan.cost = TownPrice(c.people);
	if (!map.Inside(p.x, p.y, t.Radius() + 100)) return no("This is too close to the edge of the map.");
	const double z = w.land.Height(p.x, p.y);
	if (z < 2 || w.land.Water(p.x, p.y, z) != Terrain::NO_WATER) return no("A town needs dry ground.");
	for (const TownSpot &o : towns) {
		if ((o.centre - p).Length() < o.radius + t.Radius() + 350) return no("This is too close to " + o.name + ".");
		if (o.name == c.name) return no("There is already a town with this name.");
	}
	if (c.name.size() > 40 || !IsText(c.name)) return no("This name is not possible.");
	t.random.state = uint64_t(Hash(c.x, c.y, map.Choices().seed + 403)) << 32 | uint64_t(id);
	if (!PlanMainStreet(w, t, 110, plan.street)) return no("There is no room for a street here. Try a flatter place.");
	plan.ok = true;
	return plan;
}

Result World::Found(const FoundTown &c, bool tell)
{
	Towns &all = *this->towns;
	auto around = this->LookAround({std::shared_ptr<void>(), this->woods.get()}, 0);
	std::vector<TownSpot> now_there; // As large as they are at this moment: World::spots is a little older, and a refusal changes nothing.
	for (const auto &[id, o] : all.list) now_there.push_back({id, o.name, o.Centre(), o.Radius(), o.people});
	TownPlan plan = PlanTown(this->LandFor(around.get()), *this->map, now_there, c, all.next_town, this->Creative());
	if (!plan.ok) return No(plan.problem);
	const int64_t cost = this->economy->Cost(plan.cost);
	if (std::string no = this->CannotPay(cost); !no.empty()) return No(no);
	TownData &t = plan.town;
	const Vec2 p = t.Centre();
	t.founder = this->payer;
	t.name = c.name;
	std::vector<std::string> used;
	for (const auto &[id, o] : all.list) used.push_back(o.name);
	if (t.name.empty()) t.name = TownName(this->map->Choices().names, this->map->RiverDistance(p.x, p.y) < 300, false, this->land.Height(p.x, p.y) > 150, false, t.random, used);
	all.next_town++;
	t.largest = c.people;
	TownData &now = all.list.emplace(t.id, t).first->second;
	this->BuildStreet(plan.street);
	for (int n = 0, failed = 0; now.begun < c.people && failed < 12 && n < 900; n++) if (!this->TownBuilds(now)) failed++; else failed = 0;
	all.Count(now.id, this->economy->clock.day);
	all.Judge(now.id, this->payer, 200);
	this->RefreshSpots();
	Result r = Yes();
	r.id = now.id;
	Past unused;
	this->Pay(cost, unused, r, Row::Towns);
	if (tell) this->economy->Tell(NewsKind::TownNew, 2, 0, {Party::Type::Town, now.id}, now.x, now.y, "A new town is founded: " + now.name + ".", now.name, this->payer);
	return r;
}

Result World::Run(uint8_t, const AskTown &c)
{
	auto found = this->towns->list.find(c.town);
	if (found == this->towns->list.end() || c.favour >= Favour::COUNT) return No("This town does not exist.");
	TownData &t = found->second;
	const FavourSpec &spec = SpecOf(c.favour);
	const int32_t day = this->economy->clock.day;
	const uint8_t me = this->payer;
	if (!this->economy->companies.contains(me)) return No("This company does not exist.");
	const int strict = this->economy->settings[Setting::Councils];
	if (const std::string no = Forbidden(this->economy->settings, c.favour); !no.empty()) return No(no);
	if (auto until = t.refused_until.find(me); until != t.refused_until.end() && until->second > day) return No("The council of " + t.name + " has not forgotten your bribe.");
	if (strict > 0 && t.OpinionOf(me) < spec.opinion) return No("The council of " + t.name + " doesn't agree to " + spec.name + ", because your name is only " + OpinionWord(t.OpinionOf(me)) + ". Give the town good service, or plant trees near it.");
	if (c.favour == Favour::Statue && std::find(t.statues.begin(), t.statues.end(), me) != t.statues.end()) return No("Your statue stands here already.");
	if (c.favour == Favour::Exclusive && t.exclusive && t.exclusive != me && t.exclusive_until > day) return No("Another company has these rights now.");
	if (c.favour == Favour::RoadWorks && t.works_until > day) return No("There are road works already.");
	const int64_t cost = this->economy->Cost(spec.price);
	if (std::string no = this->CannotPay(cost); !no.empty()) return No(no);
	const std::string name = rv::ItemOf(this->economy->companies, me).name;
	Result r = Yes();
	Past unused;
	switch (c.favour) {
		case Favour::SmallAdverts: case Favour::Adverts: case Favour::LargeAdverts: this->Advertise(t, spec); break;
		case Favour::RoadWorks:
			t.works_until = day + spec.days;
			this->SetNet(this->net, nullptr, {}, this->traffic->DigUp({t.x / 1000.0, t.y / 1000.0}, 400, this->economy->clock.tick + int64_t(spec.days) * tune::DAY_TICKS, uint64_t(this->tick) * 1000003 + t.id));
			this->economy->Tell(NewsKind::TownWorks, 1, 0, {Party::Type::Town, t.id}, t.x, t.y, "Road works in " + t.name + ". " + name + " pays for them.", t.name, me);
			break;
		case Favour::Statue: t.statues.push_back(me); this->towns->Judge(t.id, me, 60); this->RefreshRights(t); break;
		case Favour::NewBuildings: t.new_buildings_until = day + spec.days; t.speed = this->towns->SpeedOf(t, *this->map, day); break;
		case Favour::Exclusive:
			t.exclusive = me; t.exclusive_until = day + spec.days;
			this->RefreshRights(t);
			this->economy->Tell(NewsKind::RightsGiven, 2, 0, {Party::Type::Town, t.id}, t.x, t.y, "Only " + name + " may take new passengers and mail from " + t.name + " for a year.", name, me);
			break;
		default:
			if (t.random.Below(5) == 0) {
				t.opinion[me] = std::min(t.OpinionOf(me), -700);
				std::erase(t.friends, me);
				t.refused_until[me] = day + 700;
				/* People hear about it too. Good service wins them back in the end. */
				for (auto &[id, s] : this->stations->all) if (s.town == t.id && s.company == me) for (auto &[kind, rated] : s.rated) rated.rating = rated.rating * 3 / 5;
				r.message = "Somebody has found out about the bribe.";
				this->economy->Tell(NewsKind::TownBribe, 2, 0, {Party::Type::Town, t.id}, t.x, t.y, name + " tried to bribe the council of " + t.name + ".", t.name, me);
			} else this->towns->Judge(t.id, me, 260);
			break;
	}
	this->Pay(cost, unused, r, Row::Towns);
	return r;
}

/** Why these rows of plots are never possible, whatever the line, or nothing. */
std::string World::WrongPlots(const std::vector<PlotRow> &rows) const
{
	if (rows.empty()) return "";
	if (!this->towns) return "There are no living towns here.";
	if (rows.size() > 24) return "A line can have at most 12 layers on each side.";
	for (const PlotRow &r : rows) if (std::abs(int64_t(r.apart)) > MOST_BESIDE || r.wide < MIN_PLOTS || r.wide > MOST_BESIDE || r.wish >= uint8_t(Wish::COUNT) || r.dense > 2 || r.cut_a < 0 || r.cut_b < 0) return "This layer has a wrong size.";
	return "";
}

std::vector<District> World::PlotsFor(const Plan &line, const std::vector<PlotRow> &rows, std::string &problem) const
{
	std::vector<District> out;
	if (std::string wrong = this->WrongPlots(rows); !wrong.empty()) { problem = std::move(wrong); return out; }
	size_t have = 0;
	for (const District &d : this->towns->districts) have += d.plots != 0;
	const TownData *near = this->towns->At(line.path.At(line.path.length / 2), 400);
	for (double s : {0.0, line.path.length}) if (!near) near = this->towns->At(line.path.At(s), 400);
	if (!near) { problem = "No town is close enough to build here. Building plots must lie within 400 m of a town."; return out; }
	for (const PlotRow &r : rows) {
		const double a = r.cut_a / 1000.0, b = line.path.length - r.cut_b / 1000.0, middle = r.apart / 1000.0, half = r.wide / 2000.0;
		if (b - a < 10) { problem = "This line is too short for building plots."; return {}; }
		const int pieces = int((b - a) / 300) + 1;
		for (int k = 0; k < pieces; k++) {
			District d;
			d.wish = Wish(r.wish); d.floors = r.floors; d.dense = r.dense; d.plots = near->id;
			const double from = a + (b - a) * k / pieces, to = a + (b - a) * (k + 1) / pieces;
			const int n = std::max(1, int((to - from) / 12));
			for (int back = 0; back < 2; back++) for (int i = 0; i <= n; i++) {
				const double s = from + (to - from) * (back ? n - i : i) / n;
				const Vec2 q = line.path.At(s) + line.path.Direction(s).Left() * (middle + (back == (middle > 0) ? half : -half));
				d.corners.push_back(int32_t(std::llround(q.x * 1000)));
				d.corners.push_back(int32_t(std::llround(q.y * 1000)));
			}
			out.push_back(std::move(d));
		}
	}
	if (have + out.size() > 2000) { problem = "There are too many building plots on this map."; return {}; }
	return out;
}

Result World::PutPlots(uint8_t player, const Plan &line, const std::vector<PlotRow> &rows)
{
	Result r;
	Past p;
	for (District &d : this->PlotsFor(line, rows, r.message)) {
		d.id = this->towns->next_district++;
		p.plots.push_back(d.id);
		this->towns->districts.push_back(std::move(d));
	}
	if (!r.message.empty()) return r;
	this->Pay(0, p, r);
	this->Remember(player, std::move(p));
	r.ok = true;
	return r;
}

/** Plots whose road is gone are ordinary land again. */
void World::ForgetPlots(uint32_t town)
{
	std::erase_if(this->towns->districts, [&](const District &d) {
		if (d.plots != town) return false;
		const size_t front = d.corners.size() / 4;
		for (size_t i = 0; i < front; i++) {
			const Vec2 q{d.corners[2 * i] / 1000.0, d.corners[2 * i + 1] / 1000.0};
			if (this->net->NearestDoor(q, 60).edge) return false;
		}
		return true;
	});
}

Result World::Run(uint8_t, const DrawDistrict &c)
{
	auto &list = this->towns->districts;
	auto old = std::find_if(list.begin(), list.end(), [&](const District &d) { return d.id == c.district.id; });
	if (c.district.id != 0 && old == list.end()) return No("This district does not exist.");
	const District &d = c.remove ? *old : c.district;
	if (c.remove && c.district.id == 0) return No("This district does not exist.");
	if (d.corners.size() < 6 || d.corners.size() > 128 || d.corners.size() % 2 || d.wish >= Wish::COUNT || d.dense > 2 || (d.road && !HasDoors(RoadKind(d.road - 1))) || std::count_if(list.begin(), list.end(), [](const District &o) { return o.plots == 0; }) > 500) return No("This area is not possible.");
	/* The council of the town in the middle of the area decides. */
	int64_t x = 0, y = 0;
	for (size_t i = 0; i < d.corners.size(); i += 2) { x += d.corners[i]; y += d.corners[i + 1]; }
	const int64_t n = int64_t(d.corners.size() / 2);
	const uint32_t plots = c.district.id && !c.remove && old->corners == d.corners ? old->plots : 0; // Plots with other corners are an ordinary district.
	const TownData *t = this->towns->At({double(x / n) / 1000, double(y / n) / 1000}, 400);
	if (!t) return No("There is no town near this area.");
	if (!this->Creative() && this->economy->settings[Setting::Councils] > 0 && t->OpinionOf(this->payer) < 200) return No("The council of " + t->name + " only listens to companies with a good name. Yours is " + OpinionWord(t->OpinionOf(this->payer)) + ".");
	Result r = Yes();
	if (c.remove) { list.erase(old); return r; }
	if (c.district.id) { *old = d; old->plots = plots; r.id = d.id; return r; }
	list.push_back(d);
	list.back().plots = 0;
	list.back().id = r.id = this->towns->next_district++;
	return r;
}

Result World::Run(uint8_t, const Protect &c)
{
	BuildingPtr b = this->towns->buildings.Find(c.building, {c.x / 1000.0, c.y / 1000.0});
	if (!b) return No("There is no building here.");
	if (b->great != GreatStep::None) return No("Nobody can change a great work.");
	if (!this->Creative()) {
		if (b->kept && b->kept != this->payer && this->economy->companies.contains(b->kept)) return No(rv::ItemOf(this->economy->companies, b->kept).name + " protects this building.");
		if (auto t = this->towns->list.find(b->town); t != this->towns->list.end() && this->economy->settings[Setting::Councils] > 0 && t->second.OpinionOf(this->payer) < 0) return No("The council of " + t->second.name + " doesn't listen to you, because your name is " + OpinionWord(t->second.OpinionOf(this->payer)) + ".");
	}
	auto now = std::make_shared<Building>(*b);
	now->kept = c.on ? std::max<uint8_t>(this->payer, 1) : 0;
	this->towns->buildings.Add(now);
	this->homes_copy = nullptr;
	return Yes();
}

Result World::Run(uint8_t, const ChangePlot &c)
{
	const BuildingPtr old = this->towns->buildings.Find(c.building, {c.x / 1000.0, c.y / 1000.0});
	if (!old) return No("There is no building here.");
	if (old->great != GreatStep::None) return No("Nobody can change a great work.");
	const TownData &t = rv::ItemOf(this->towns->list, old->town);
	const BuildingKind kind = c.kind == BuildingKind::COUNT ? old->kind : c.kind;
	if (!Known(kind) || c.back < -1 || c.back > 40000 || c.turn < -45000 || c.turn > 45000 || c.floors < 0 || c.floors > 100) return No("This is not possible.");
	if (!this->Creative()) {
		if (old->kept && old->kept != this->payer && this->economy->companies.contains(old->kept)) return No(rv::ItemOf(this->economy->companies, old->kept).name + " protects this building.");
		if (kind != old->kind) return No("Only in Creative you choose what stands here. In this game the town decides it.");
		if (this->economy->settings[Setting::Councils] > 0 && t.OpinionOf(this->payer) < 200) return No("The council of " + t.name + " only listens to companies with a good name. Yours is " + OpinionWord(t.OpinionOf(this->payer)) + ".");
	}
	/* Its street is in front of the door. */
	const Vec2 p = old->p.XY();
	Hit h = this->net->Nearest(p + old->Front() * (old->depth / 2 + 4), 60, Kind::Road);
	if (h.edge == 0) return No("A building needs a street.");
	const Edge &e = *this->net->GetEdge(h.edge);
	h = NearestOf(e, p);
	const Frontage at{e.id, (p - e.path.At(h.s)).Dot(e.path.Direction(h.s).Left()) > 0 ? 1 : -1, h.s};
	ByHand hand;
	hand.garden = c.back >= 0 ? c.back / 1000.0 : std::max(0.3, (p - e.path.At(h.s)).Length() - RulesOf(e).side - old->depth / 2);
	hand.turn = c.turn / 1000.0 * PI / 180;
	hand.floors = c.floors ? c.floors : old->floors;
	const auto around = this->LookAround({std::shared_ptr<void>(), this->woods.get()}, 0);
	Building b;
	if (!Fit(this->LandFor(around.get()), t, kind, at, old->seed, b, old->id, &hand)) return No("It doesn't fit here.");
	const int64_t cost = this->Creative() ? 0 : this->economy->Cost(int64_t(b.width * b.depth) * b.floors * tune::PLOT_METRE);
	if (std::string no = this->CannotPay(cost); !no.empty()) return No(no);
	b.id = old->id; b.started = old->started; b.year = old->year; b.empty = old->empty;
	b.reason = 5; b.kept = std::max<uint8_t>(this->payer, 1);
	this->Demolish(*old);
	this->Raise(b);
	this->towns->Count(b.town, this->economy->clock.day);
	Result r = Yes();
	r.id = b.id;
	Past unused;
	this->Pay(cost, unused, r, Row::Towns);
	return r;
}

Result World::Run(uint8_t, const FreezeTown &c)
{
	auto t = this->towns->list.find(c.town);
	if (t == this->towns->list.end()) return No("This town does not exist.");
	if (!this->Creative() && this->economy->settings[Setting::Councils] > 0 && t->second.OpinionOf(this->payer) < 200) return No("The council of " + t->second.name + " only listens to companies with a good name.");
	t->second.frozen = c.on;
	t->second.speed = this->towns->SpeedOf(t->second, *this->map, this->economy->clock.day);
	return Yes();
}

std::optional<Building> World::Try(const PutBuilding &c, std::string &why, std::vector<BuildingPtr> *goes) const
{
	why = ONLY_CREATIVE;
	if (!this->Creative()) return {};
	const Vec2 p{c.x / 1000.0, c.y / 1000.0};
	const TownData *t = this->towns->At(p, 300);
	why = "There is no town here.";
	if (!t || !Known(c.kind)) return {};
	Hit h = this->net->Nearest(p, 60, Kind::Road);
	why = "A building needs a street.";
	if (h.edge == 0) return {};
	const Edge &e = *this->net->GetEdge(h.edge);
	const Frontage at{h.edge, (p - e.path.At(h.s)).Dot(e.path.Direction(h.s).Left()) > 0 ? 1 : -1, h.s};
	auto around = this->LookAround({std::shared_ptr<void>(), this->woods.get()}, 0);
	/* Whatever stands here goes. */
	Buildings left = this->towns->buildings;
	const double wide = SpecOf(c.kind).width / 2.0 + 3;
	const Vec2 way = e.path.Direction(h.s), out = way.Left() * at.side;
	for (double s = -wide; s <= wide; s += 2) for (double d = 9; d < 12.0 + SpecOf(c.kind).depth; d += 2) if (BuildingPtr b = left.At(e.path.At(h.s) + way * s + out * d); b && b->great == GreatStep::None) { if (goes) goes->push_back(b); left.Remove(*b); }
	TownLand w = this->LandFor(around.get());
	const TownLand then{w.land, w.net, left, w.sites, w.districts, w.around, w.rules, w.day, w.year};
	Building b;
	why = "";
	/* The same place always gives the same house, so that the preview shows what will come. */
	for (int k = 0; k < 20; k++) { Frontage near = at; near.s += (k % 2 ? 1 : -1) * ((k + 1) / 2); if (Fit(then, *t, c.kind, near, Hash(c.x, c.y, uint32_t(k)), b)) return b; }
	why = "It doesn't fit here.";
	return {};
}

Result World::Run(uint8_t, const PutBuilding &c)
{
	std::string why;
	std::vector<BuildingPtr> gone;
	std::optional<Building> b = this->Try(c, why, &gone);
	if (!b) return No(why);
	for (const BuildingPtr &o : gone) this->Demolish(*o);
	b->reason = 5; b->kept = std::max<uint8_t>(this->payer, 1);
	const uint32_t town = b->town;
	this->Raise(*b);
	this->towns->Count(town, this->economy->clock.day);
	return Yes();
}

Result World::Run(uint8_t, const RenameTown &c)
{
	auto t = this->towns->list.find(c.town);
	if (t == this->towns->list.end()) return No("This town does not exist.");
	if (!this->Creative()) return No(ONLY_CREATIVE);
	if (c.name.empty() || c.name.size() > 40 || !IsText(c.name)) return No("This name is not possible.");
	for (const auto &[id, o] : this->towns->list) if (o.name == c.name && id != c.town) return No("There is already a town with this name.");
	t->second.name = c.name;
	this->RefreshSpots();
	return Yes();
}

Result World::Run(uint8_t, const GrowTown &c)
{
	auto t = this->towns->list.find(c.town);
	if (t == this->towns->list.end()) return No("This town does not exist.");
	if (!this->Creative()) return No(ONLY_CREATIVE);
	int built = 0;
	for (int n = 0; n < std::clamp(c.buildings, 1, 200); n++) built += this->TownBuilds(t->second);
	this->towns->Count(c.town, this->economy->clock.day);
	this->RefreshSpots();
	return built ? Yes() : No("There is no room for more.");
}

Result World::Run(uint8_t, const RemoveTown &c)
{
	auto t = this->towns->list.find(c.town);
	if (t == this->towns->list.end()) return No("This town does not exist.");
	if (!this->Creative()) return No(ONLY_CREATIVE);
	this->DropTown(c.town);
	return Yes();
}

void World::DropTown(uint32_t id)
{
	const TownData &t = rv::ItemOf(this->towns->list, id);
	const double r = t.Radius() * 1.6 + 200;
	const Vec2 p = t.Centre();
	for (const BuildingPtr &b : this->towns->buildings.Near(p - Vec2{r, r}, p + Vec2{r, r})) if (b->town == id) this->Demolish(*b);
	this->towns->list.erase(id);
	std::erase_if(this->towns->districts, [&](const District &d) { return d.plots == id; });
	this->stations->rights.erase(id);
	this->stations->pays.erase(id);
	this->RefreshSpots();
}

/* ---------------------------------------------------------------- Filling a map */

Result World::Run(uint8_t player, const FillMap &c, const Parallel &)
{
	if (!this->map || !this->Creative()) return No(ONLY_CREATIVE);
	if (c.count < 1 || c.count > 50) return No("Fill a map with 1 to 50 at a time.");
	Past p;
	p.first_street = uint32_t(this->net->edges.size());
	Random random{uint64_t(c.seed) << 32 | uint64_t(this->map->Choices().seed)};
	const Vec2 half = this->map->Half();
	if (c.towns) {
		/* Most are small. Each gets some tries, and then the map is full. */
		for (int n = 0, failed = 0; n < c.count && failed < 150;) {
			const double luck = random.Below(1000) / 1000.0;
			FoundTown f;
			f.people = 120 + int32_t(luck * luck * luck * 2800);
			f.x = int32_t((random.Below(20001) / 10000.0 - 1) * half.x * 1000);
			f.y = int32_t((random.Below(20001) / 10000.0 - 1) * half.y * 1000);
			f.pattern = Pattern(random.Below(uint32_t(Pattern::COUNT)));
			const Vec2 q{f.x / 1000.0, f.y / 1000.0};
			if (this->map->Slope(q.x, q.y) > 0.08) { failed++; continue; }
			const Result made = this->Found(f, false);
			if (!made.ok) { failed++; continue; }
			p.towns.push_back(made.id); n++; failed = 0;
			/* It has been here for long, so its houses are ready and not all of one year. */
			const TownData &t = rv::ItemOf(this->towns->list, made.id);
			const double r = t.Radius() * 1.6 + 200;
			const int32_t day = this->economy->clock.day, year = this->economy->Today().year;
			for (const BuildingPtr &b : this->towns->buildings.Near(t.Centre() - Vec2{r, r}, t.Centre() + Vec2{r, r})) if (b->town == made.id) {
				auto old = std::make_shared<Building>(*b);
				old->year = std::max<int32_t>(year - 15 - int32_t(random.Below(55)), SpecOf(b->kind).from);
				old->started = day - std::max(BUILD_DAYS, 365 * (year - old->year));
				this->towns->buildings.Add(old);
			}
			this->homes_copy = nullptr;
			this->towns->Count(made.id, day);
		}
	} else {
		std::vector<bool> skip(size_t(WorksEnd()), false);
		while (int(p.works.size()) < c.count) {
			const Works kind = this->economy->NextKind(skip);
			if (kind == Works::COUNT) break;
			if (const uint32_t id = this->economy->OpenAnywhere(kind, *this, 300, 0)) p.works.push_back(id); else skip[size_t(kind)] = true;
		}
	}
	this->RefreshSpots();
	const size_t made = p.towns.size() + p.works.size();
	if (!made) return No(c.towns ? "There is no place left for another town." : "There is no place left for another industry.");
	Result r = Yes();
	r.message = std::to_string(made) + (c.towns ? made == 1 ? " new town" : " new towns" : made == 1 ? " new industry" : " new industries") + (int(made) < c.count ? ". There is no room for more." : ".");
	this->Remember(player, std::move(p));
	return r;
}

/** What FillMap made goes again. Roads stay where somebody drives now. The land below it stays level. */
void World::Unfill(const Past &p, std::vector<int> &tiles)
{
	for (const uint32_t id : p.works) if (this->economy->industries.contains(id)) this->economy->Close(id, *this, "");
	std::vector<LandChange> log;
	auto now = std::make_shared<Network>(*this->net);
	std::vector<uint32_t> touched;
	std::vector<EdgePtr> dropped;
	for (const uint32_t id : p.towns) {
		const auto t = this->towns->list.find(id);
		if (t == this->towns->list.end()) continue;
		const double r = t->second.Radius() * 1.6 + 200;
		const Vec2 m = t->second.Centre();
		this->DropTown(id);
		for (const uint32_t edge : now->Near(m.x - r, m.y - r, m.x + r, m.y + r)) {
			const EdgePtr e = edge >= p.first_street ? now->edges[edge] : nullptr;
			if (!e || e->kind != Kind::Road || e->owner || !this->InUse(*e, true).empty()) continue;
			this->DropEdge(*now, *e, touched);
			dropped.push_back(e);
		}
	}
	if (dropped.empty()) return;
	this->SetNet(now);
	this->FreeLand(dropped, log);
	for (const LandChange &c : log) tiles.push_back(c.tile);
}

Result World::Run(uint8_t, const ChangeTownRules &c)
{
	const TownRules &r = c.rules;
	if (r.growth < 0 || r.growth > 4 || r.pattern >= Pattern::COUNT) return No("This setting is not possible.");
	this->towns->rules = r;
	for (auto &[id, t] : this->towns->list) { t.speed = this->towns->SpeedOf(t, *this->map, this->economy->clock.day); this->RefreshPay(t); }
	return Yes();
}

} // namespace rv
