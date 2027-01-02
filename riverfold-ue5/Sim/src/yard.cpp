// Riverfold: what the player does with trains: buying, putting together. And their age, service and replacement.
#include "rv/train.h"
#include "rv/tuning.h"
#include "rv/safe.h"
#include <algorithm>

namespace rv {

using namespace tune;

static int32_t LengthOf(const std::vector<RailCar> &cars) { int32_t n = 0; for (const RailCar &c : cars) n += TrainModels()[c.model].length; return n; }
static std::string Tidy(const std::string &name) { return ShortText(name, 40); }
static Answer No(const std::string &why) { return {false, why, 0, 0}; }

/** What a vehicle is worth now: it loses its value evenly until a bit after its expected life. */
static int64_t WorthOf(const RailCar &c, int32_t day)
{
	const int64_t whole = (TrainModels()[c.model].life + 5) * 365ll, left = std::max<int64_t>(whole - (day - c.built), 0);
	return MulDiv(c.value, left, whole);
}
int64_t Railway::ValueOf(const RealTrain &t) const
{
	int64_t sum = 0;
	for (const RailCar &c : t.cars) sum += WorthOf(c, t.day);
	return sum;
}



/** After a change of its cars: room for the cargo, strength, and its line. What a hold carried stays where the car stays. */
void Railway::Fit(RealTrain &t, Scene &scene)
{
	std::vector<Hold> holds;
	std::vector<uint32_t> hold_car;
	for (size_t i = 0; i < t.cars.size(); i++) {
		const TrainModel &m = TrainModels()[t.cars[i].model];
		if (m.room <= 0 || t.cars[i].kind == NOTHING) continue;
		Hold h;
		h.kind = t.cars[i].kind; h.room = RoomFor(m, h.kind); h.speed = m.speed;
		holds.push_back(h); hold_car.push_back(uint32_t(i));
	}
	/* Only at once lost what has no room any more. */
	for (Hold &old : t.holds) for (Packet &p : old.load.packets) {
		for (Hold &h : holds) {
			const int32_t room = h.kind == p.kind ? h.room - h.load.Amount() : 0;
			if (room > 0 && p.amount > 0) h.load.Add(Split(p, std::min(room, p.amount)));
		}
		if (p.amount > 0) scene.economy.Lose(p);
	}
	t.holds = std::move(holds); t.hold_car = std::move(hold_car);
	t.Refresh();
	this->SyncLine(t.list, scene);
}

bool Railway::Fits(const std::vector<RailCar> &cars, const Scene &scene) const { return LengthOf(cars) <= scene.economy.settings[Setting::TrainLength] * 10; }

int Railway::Whole(const RealTrain &t, int from, int count, int &first) const
{
	first = std::clamp(from, 0, int(t.cars.size()));
	int last = first + std::clamp(count, 0, int(t.cars.size()) - first);
	if (count <= 0) { first = 0; last = int(t.cars.size()); }
	while (first > 0 && t.cars[first - 1].tied) first--;
	while (last > first && last < int(t.cars.size()) && t.cars[last - 1].tied) last++;
	return last - first;
}


uint32_t Railway::NewTrain(uint8_t company, uint32_t depot, uint32_t list, Scene &scene)
{
	RealTrain t;
	t.id = this->next++; t.company = company; t.depot = depot; t.name = this->NewName(company);
	t.list = list ? list : this->NewList(company, {});
	t.day = t.serviced = scene.economy.clock.day;
	const uint32_t id = t.id;
	this->trains[id] = std::move(t);
	return id;
}

/** A train disappears, with everything in it. */
void Railway::Remove(uint32_t id, Scene &scene)
{
	auto t = this->trains.find(id);
	if (t == this->trains.end()) return;
	scene.stations.Vanish(t->second.caller, t->second.holds, scene.economy);
	if (!t->second.way.empty()) this->Index(t->second, false);
	const uint32_t list = t->second.list;
	this->trains.erase(t);
	for (auto &[other, o] : this->trains) if (o.blocker == id) o.blocker = 0;
	this->SyncLine(list, scene);
	this->Clean();
}

/* ---------------------------------------------------------------- Buying and selling */

Answer Railway::BuyInto(uint8_t company, uint32_t depot, uint32_t train, const std::vector<uint16_t> &models, const std::vector<Cargo> *kinds, Scene &scene)
{
	Answer a;
	RealTrain *old = nullptr;
	if (train) { old = this->InShed(company, train, a); if (!old) return a; depot = old->depot; }
	auto d = this->rails->depots.find(depot);
	if (d == this->rails->depots.end()) return No("This depot no longer exists.");
	if (d->second.company != company) return No("This depot belongs to another company.");
	if (models.empty() || models.size() > 100) return No("Choose what to buy.");
	if (!old) {
		int32_t count = 0;
		for (auto &[id, t] : this->trains) count += t.company == company;
		if (count >= std::min(this->most_trains, scene.economy.settings[Setting::MostTrains])) return No("You have " + std::to_string(count) + " trains. More are not allowed in this game.");
	}
	const int32_t year = scene.economy.Today().year;
	std::vector<RailCar> cars;
	int64_t cost = 0;
	for (size_t i = 0; i < models.size(); i++) {
		if (models[i] >= TrainModels().size()) return No("This model does not exist.");
		const TrainModel &m = TrainModels()[models[i]];
		if (!this->Sells(company, models[i], year)) return No("The " + this->ModelName(company, models[i]) + " is not for sale now.");
		if (const Node *n = this->tracks->net->GetNode(d->second.node); n && !n->edges.empty() && !Carries(this->tracks->net->GetEdge(n->edges[0])->rail, m.needs)) return No(std::string("The ") + m.name + (m.needs == Rail::Electric && SpecOf(this->tracks->net->GetEdge(n->edges[0])->rail).like == Rail::Plain ? " needs wires above the track of this depot." : std::string(" cannot run on the track of this depot. It is made for: ") + SpecOf(m.needs).name + "."));
		RailCar c;
		c.model = models[i]; c.built = scene.economy.clock.day; c.kind = kinds && i < kinds->size() && m.Takes((*kinds)[i]) ? (*kinds)[i] : m.load;
		c.value = scene.economy.Cost(m.price, Setting::BuildingCosts);
		/* A copy already names both cars of a set. */
		const bool both = m.partner >= 0 && !kinds;
		c.tied = m.partner >= 0 && (both || (i + 1 < models.size() && models[i + 1] == m.partner && !(i > 0 && !cars.empty() && cars.back().tied)));
		cost += c.value;
		cars.push_back(c);
		if (both) { c.model = uint16_t(m.partner); c.tied = false; c.turned = true; cost += c.value; cars.push_back(c); }
		else if (kinds && m.partner >= 0 && !c.tied) cars.back().turned = true;
	}
	std::vector<RailCar> all = old ? old->cars : std::vector<RailCar>{};
	all.insert(all.end(), cars.begin(), cars.end());
	if (!this->Fits(all, scene)) return No("This train would be too long. The longest one is " + std::to_string(scene.economy.settings[Setting::TrainLength]) + " m.");
	if (std::string why = scene.economy.CannotPay(company, cost); !why.empty()) return No(why);
	const uint32_t id = old ? old->id : this->NewTrain(company, depot, 0, scene);
	RealTrain &t = rv::ItemOf(this->trains, id);
	for (RailCar &c : cars) { c.id = this->next++; t.cars.push_back(c); }
	scene.economy.Post(company, Row::NewVehicles, -cost, {Reason::Type::Vehicle, id});
	if (!old) for (const RailCar &c : t.cars) if (TrainModels()[c.model].engine) { t.reliability = AllowedReliability(TrainModels()[c.model], year, 0); break; }
	this->Fit(t, scene);
	return {true, "", cost, id};
}

template <> Answer Railway::Run(uint8_t company, const BuyTrain &c, Scene &scene) { return this->BuyInto(company, c.depot, c.train, c.models, nullptr, scene); }

template <> Answer Railway::Run(uint8_t company, const SellCars &c, Scene &scene)
{
	Answer a;
	RealTrain *t = this->InShed(company, c.train, a);
	if (!t) return a;
	int first;
	const int count = this->Whole(*t, c.from, c.count, first);
	if (count <= 0) return No("There is nothing to sell.");
	int64_t back = 0;
	for (int i = first; i < first + count; i++) back += WorthOf(t->cars[i], scene.economy.clock.day);
	scene.economy.Post(company, Row::SoldVehicles, back, {Reason::Type::Vehicle, c.train});
	t->cars.erase(t->cars.begin() + first, t->cars.begin() + first + count);
	if (t->cars.empty()) this->Remove(c.train, scene); else this->Fit(*t, scene);
	return {true, "", -back, c.train};
}

template <> Answer Railway::Run(uint8_t company, const MoveCars &c, Scene &scene)
{
	Answer a;
	RealTrain *t = this->InShed(company, c.train, a);
	if (!t) return a;
	RealTrain *to = c.to ? this->InShed(company, c.to, a) : nullptr;
	if (c.to && !to) return a;
	if (to && to->depot != t->depot) return No("Both trains must stand in the same depot.");
	int first;
	const int count = this->Whole(*t, c.from, std::max(c.count, 1), first);
	if (count <= 0) return No("There is nothing to move.");
	std::vector<RailCar> moved(t->cars.begin() + first, t->cars.begin() + first + count), rest = t->cars;
	rest.erase(rest.begin() + first, rest.begin() + first + count);
	if (c.turn) {
		std::reverse(moved.begin(), moved.end());
		for (RailCar &x : moved) x.turned = !x.turned;
		/* The mark of a set stays on the car before. */
		for (size_t i = 0; i + 1 < moved.size(); i++) if (moved[i + 1].tied) { moved[i].tied = true; moved[i + 1].tied = false; i++; }
	}
	std::vector<RailCar> target = to == t ? rest : to ? to->cars : std::vector<RailCar>{};
	int place = c.place;
	if (to == t && place > first) place = std::max(first, place - count);
	place = std::clamp(place, 0, int(target.size()));
	while (place > 0 && place < int(target.size()) && target[place - 1].tied) place++;
	target.insert(target.begin() + place, moved.begin(), moved.end());
	if (!this->Fits(target, scene)) return No("This train would be too long. The longest one is " + std::to_string(scene.economy.settings[Setting::TrainLength]) + " m.");
	if (to == t) { t->cars = target; this->Fit(*t, scene); return {true, "", 0, t->id}; }
	const uint32_t id = to ? to->id : this->NewTrain(company, t->depot, 0, scene);
	t = &rv::ItemOf(this->trains, c.train); // A new one does not move the others, but this keeps it clear.
	RealTrain &n = rv::ItemOf(this->trains, id);
	if (!to) n.reliability = t->reliability;
	/* The load goes with the wagons where they have the same kind. */
	for (size_t h = 0; h < t->holds.size(); h++) if (int(t->hold_car[h]) >= first && int(t->hold_car[h]) < first + count) { n.holds.push_back(std::move(t->holds[h])); n.hold_car.push_back(0); t->holds[h].load.packets.clear(); }
	n.cars = target;
	this->Fit(n, scene);
	t->cars = rest;
	if (t->cars.empty()) this->Remove(c.train, scene); else this->Fit(*t, scene);
	return {true, "", 0, id};
}

template <> Answer Railway::Run(uint8_t company, const CopyTrain &c, Scene &scene)
{
	auto t = this->trains.find(c.train);
	if (t == this->trains.end()) return No("This train no longer exists.");
	if (t->second.company != company) return No("This train belongs to another company.");
	std::vector<uint16_t> models;
	std::vector<Cargo> kinds;
	for (const RailCar &x : t->second.cars) { models.push_back(x.model); kinds.push_back(x.kind); }
	uint32_t depot = c.depot ? c.depot : t->second.depot;
	Answer a = this->BuyInto(company, depot, 0, models, &kinds, scene);
	if (!a.ok) return a;
	RealTrain &n = rv::ItemOf(this->trains, a.id);
	const RealTrain &old = rv::ItemOf(this->trains, c.train);
	for (size_t i = 0; i < n.cars.size(); i++) { n.cars[i].turned = old.cars[i].turned; n.cars[i].tied = old.cars[i].tied; }
	n.group = old.group;
	n.service_days = old.service_days;
	const uint32_t empty = n.list;
	if (c.share) n.list = old.list; else rv::ItemOf(this->lists, n.list).orders = rv::ItemOf(this->lists, old.list).orders;
	this->Fit(n, scene);
	if (c.share) { this->Clean(); scene.stations.DropLine(empty); }
	return a;
}

/** Changes wagons for another cargo. A small part of their price. */
bool Railway::ChangeFor(RealTrain &t, Cargo kind, int car, Scene &scene, Answer &a, bool stop)
{
	int64_t cost = 0;
	bool any = false, can = false;
	for (size_t i = 0; i < t.cars.size(); i++) {
		const TrainModel &m = TrainModels()[t.cars[i].model];
		if ((car >= 0 && int(i) != car) || m.room <= 0 || !m.Takes(kind)) continue;
		can = true;
		if (t.cars[i].kind != kind) { any = true; cost += scene.economy.Cost(m.price / (stop ? REFIT_STOP : REFIT_DEPOT), Setting::BuildingCosts); }
	}
	if (!can) { a = No(std::string("These wagons cannot carry ") + (kind == NOTHING ? "this" : SpecOf(kind).name) + "."); return false; }
	if (!any) { a = {true, "", 0, t.id}; return true; }
	if (std::string why = scene.economy.CannotPay(t.company, cost); !why.empty()) { a = No(why); return false; }
	for (size_t i = 0; i < t.cars.size(); i++) if ((car < 0 || int(i) == car) && TrainModels()[t.cars[i].model].room > 0 && TrainModels()[t.cars[i].model].Takes(kind)) t.cars[i].kind = kind;
	scene.economy.Post(t.company, Row::NewVehicles, -cost, {Reason::Type::Vehicle, t.id});
	this->Fit(t, scene);
	a = {true, "", cost, t.id};
	return true;
}
bool Railway::ChangeAny(RealTrain &t, Scene &scene)
{
	std::map<Cargo, int64_t> waits = scene.stations.WaitsFor(t.caller);
	std::vector<bool> full(t.cars.size());
	for (size_t h = 0; h < t.holds.size() && h < t.hold_car.size(); h++) {
		const Hold &hold = t.holds[h];
		if (hold.load.Amount() == 0 || t.hold_car[h] >= full.size()) continue;
		full[t.hold_car[h]] = true;
		if (auto w = waits.find(hold.kind); w != waits.end()) w->second -= hold.room - hold.load.Amount();
	}
	bool any = false;
	for (size_t i = 0; i < t.cars.size(); i++) {
		const TrainModel &m = TrainModels()[t.cars[i].model];
		if (full[i] || m.room <= 0) continue;
		const Cargo now = t.cars[i].kind, kind = Stations::Most(waits, now, [&](Cargo c) { return m.Takes(c); });
		if (kind != now) {
			Answer a;
			if (!this->ChangeFor(t, kind, int(i), scene, a, true)) { t.caller.why = a.message; break; }
			any = true;
		}
		if (auto w = waits.find(kind); w != waits.end()) w->second -= RoomFor(m, kind);
	}
	return any;
}
template <> Answer Railway::Run(uint8_t company, const Refit &c, Scene &scene)
{
	Answer a;
	RealTrain *t = this->InShed(company, c.train, a);
	if (t) this->ChangeFor(*t, c.kind, c.car, scene, a);
	return a;
}

/* ---------------------------------------------------------------- Driving by hand */

template <> Answer Railway::Run(uint8_t company, const TurnTrain &c, Scene &)
{
	Answer a;
	RealTrain *t = this->Mine(company, c.train, a);
	if (!t) return a;
	if (t->state == TrainState::InDepot || t->state == TrainState::AtStation) return No(t->name + " can turn around on the track.");
	if (t->Tail() < 0 || (t->aim == Aim::Depot && t->head > t->claim)) return No(t->name + " is partly in the depot.");
	if (t->state != TrainState::Turning) t->turn_after = !t->turn_after;
	return {true, "", 0, t->id};
}
template <> Answer Railway::Run(uint8_t company, const SolveJam &c, Scene &scene)
{
	Answer a;
	RealTrain *t = this->Mine(company, c.train, a);
	if (!t) return a;
	bool depot = false;
	if (!this->CanBackOut(*t, scene, depot)) return No(t->name + " cannot go back: the track behind it is not free.");
	t->to_depot |= depot;
	this->Turn(*t);
	return {true, "", 0, t->id};
}
template <> Answer Railway::Run(uint8_t company, const PassRed &c, Scene &)
{
	Answer a;
	RealTrain *t = this->Mine(company, c.train, a);
	if (!t) return a;
	if (t->state != TrainState::Driving || !t->blocker) return No(t->name + " does not wait at a red signal.");
	if (t->blocker == BRIDGE) return No("The bridge before " + t->name + " is open for a ship.");
	t->force = !t->force;
	return {true, t->force ? "Slowly now. Nobody watches the track but the driver." : "", 0, t->id};
}
template <> Answer Railway::Run(uint8_t company, const SendToDepot &c, Scene &scene)
{
	Answer a;
	RealTrain *t = this->Mine(company, c.train, a);
	if (!t) return a;
	if (t->state == TrainState::InDepot) return No(t->name + " is in a depot already.");
	if (t->to_depot && t->stay == c.stay) { t->to_depot = t->stay = false; this->Forget(*t); return {true, "", 0, t->id}; }
	if (!t->to_depot && !t->way.empty()) {
		Goal goal;
		goal.what = Goal::AnyShed; goal.company = company;
		Spot e = this->At(*t, t->claim), b = this->At(*t, std::max(0.0, t->Tail()));
		if (!this->Find(*t, {e.edge->id, e.forward}, e.s, goal).found && !this->Find(*t, {b.edge->id, !b.forward}, b.s, goal).found) return No(t->name + " finds no way to a depot.");
	}
	(void)scene;
	t->to_depot = true; t->stay = c.stay;
	this->Forget(*t);
	return {true, "", 0, t->id};
}

/* ---------------------------------------------------------------- Orders */




template <> Answer Railway::Run(uint8_t company, const NameMark &c, Scene &)
{
	const std::string name = Tidy(c.name);
	if (name.empty()) return No("Give it a name.");
	auto now = std::make_shared<Rails>(*this->rails);
	for (auto &[id, d] : now->depots) if (d.name == name) return No("This name is used already.");
	for (auto &[id, w] : now->waypoints) if (w.name == name) return No("This name is used already.");
	if (auto d = now->depots.find(c.id); d != now->depots.end() && d->second.company == company) d->second.name = name;
	else if (auto w = now->waypoints.find(c.id); w != now->waypoints.end() && w->second.company == company) w->second.name = name;
	else return No("This is not yours.");
	/* The signals stay the same, but Tracks points into the old list. */
	this->SetRails(this->tracks->net, now);
	return {true, "", 0, c.id};
}

/* ---------------------------------------------------------------- Groups and rules */

template <> Answer Railway::Run(uint8_t company, const LetIn &c, Scene &scene)
{
	if (c.company == company || !scene.economy.companies.contains(c.company)) return No("Choose another company.");
	std::vector<uint8_t> &g = this->habits[company].guests;
	std::erase(g, c.company);
	if (c.on) g.insert(std::lower_bound(g.begin(), g.end(), c.company), c.company);
	scene.economy.TellOther(company, c.company, c.on ? " lets your trains use its tracks." : " closes its tracks to your trains.");
	/* They look for their way again. Who is on the track of the other one may drive out. */
	for (auto &[id, t] : this->trains) if (t.company == c.company) { t.want.clear(); t.searched = -1000; }
	return {true, "", 0, c.company};
}
template <> Answer Railway::Run(uint8_t company, const KeepPlatform &c, Scene &scene)
{
	const LayoutPtr plan = scene.stations.Plan();
	auto b = plan->berths.find(c.berth);
	if (b == plan->berths.end() || b->second.kind != StopKind::Rail) return No("This platform no longer exists.");
	if (rv::ItemOf(plan->owners, b->second.station) != company) return No("This platform belongs to another company.");
	if (!c.train) { this->kept.erase(c.berth); return {true, "", 0, c.berth}; }
	Answer a;
	RealTrain *t = this->Mine(company, c.train, a);
	if (!t) return a;
	this->kept[c.berth] = t->list;
	return {true, "", 0, c.berth};
}
template <> Answer Railway::Run(uint8_t, const ChooseTurning &c, Scene &) { this->turn_when_stuck = c.on; return {true, "", 0, 0}; }

Answer Railway::ToDepot(uint8_t company, uint32_t unit, bool stay, Scene &scene) { return this->Run(company, SendToDepot{unit, stay}, scene); }

Answer Railway::Do(uint8_t company, const TrainCommand &command, Scene &scene)
{
	this->leaves = scene.leaves;
	this->Heed(scene.economy);
	auto c = scene.economy.companies.find(company);
	if (c == scene.economy.companies.end()) return No("This company no longer exists.");
	if (this->seen != scene.stations.Plan()) this->Watch(scene);
	return std::visit([&](const auto &one) {
		if constexpr (requires { this->Shared(company, one, scene); }) return this->Shared(company, one, scene);
		else return this->Run(company, one, scene);
	}, command);
}

void Railway::Merged(uint8_t from, uint8_t to)
{
	this->ListsMerged(from, to);
	auto now = std::make_shared<Rails>(*this->rails);
	for (auto &[id, s] : now->signals) if (s.company == from) s.company = to;
	for (auto &[id, d] : now->depots) if (d.company == from) d.company = to;
	for (auto &[id, w] : now->waypoints) if (w.company == from) w.company = to;
	for (auto &[id, x] : now->shuts) if (x.company == from) x.company = to;
	this->SetRails(this->tracks->net, now);
}
void Railway::Closed(uint8_t company, Scene &scene)
{
	std::vector<uint32_t> gone;
	for (auto &[id, t] : this->trains) if (t.company == company) gone.push_back(id);
	for (uint32_t id : gone) this->Remove(id, scene);
	this->ListsClosed(company);
	auto now = std::make_shared<Rails>(*this->rails);
	std::erase_if(now->signals, [&](auto &s) { return s.second.company == company; });
	std::erase_if(now->depots, [&](auto &d) { return d.second.company == company; });
	std::erase_if(now->waypoints, [&](auto &w) { return w.second.company == company; });
	std::erase_if(now->shuts, [&](auto &x) { return x.second.company == company; });
	this->SetRails(this->tracks->net, now);
}

/* ---------------------------------------------------------------- Age, service, replacement */

static uint32_t EngineOf(const RealTrain &t) { for (size_t i = 0; i < t.cars.size(); i++) if (TrainModels()[t.cars[i].model].engine) return uint32_t(i); return 0; }

int32_t Railway::BestOf(const Unit &unit, int32_t year, int32_t day) const
{
	int32_t best = 1000000;
	for (const RailCar &c : static_cast<const RealTrain &>(unit).cars) if (TrainModels()[c.model].engine) best = std::min(best, AllowedReliability(TrainModels()[c.model], year, (day - c.built) / 365));
	return best;
}
int32_t Railway::BuiltOf(const Unit &unit) const
{
	int32_t built = 1 << 30;
	for (const RailCar &c : static_cast<const RealTrain &>(unit).cars) built = std::min(built, c.built);
	return built;
}
bool Railway::Stale(const Unit &unit, const Economy &economy) const
{
	const std::vector<RailCar> &cars = static_cast<const RealTrain &>(unit).cars;
	return std::any_of(cars.begin(), cars.end(), [&](const RailCar &c) { return this->Renews(unit, c.model, c.built, TrainModels()[c.model].life, economy); });
}
uint64_t Railway::CanCarry(const Unit &unit) const { uint64_t out = 0; for (const RailCar &c : static_cast<const RealTrain &>(unit).cars) out |= KindsFor(TrainModels()[c.model]); return out; }
int32_t Railway::LifeOf(const Unit &unit) const
{
	int32_t life = 99;
	for (const RailCar &c : static_cast<const RealTrain &>(unit).cars) if (TrainModels()[c.model].engine) life = std::min<int32_t>(life, TrainModels()[c.model].life);
	return life;
}
Dispatch::Mark Railway::MarkOf(OrderKind kind, uint32_t id) const
{
	if (kind == OrderKind::Waypoint) if (auto w = this->rails->waypoints.find(id); w != this->rails->waypoints.end()) return {true, w->second.company, w->second.name};
	if (kind == OrderKind::Depot) if (auto d = this->rails->depots.find(id); d != this->rails->depots.end()) return {true, d->second.company, d->second.name};
	return {};
}
std::string Railway::BadSwap(uint16_t from, uint16_t to) const
{
	if (from >= TrainModels().size() || to >= TrainModels().size()) return "This model does not exist.";
	const TrainModel &a = TrainModels()[from], &b = TrainModels()[to];
	if (a.engine != b.engine) return "An engine can only be replaced by an engine, and a wagon by a wagon.";
	if (!Carries(a.needs, b.needs) && !Carries(b.needs, a.needs)) return std::string("The ") + a.name + " runs on another kind of track than the " + b.name + ".";
	return (a.partner >= 0) != (b.partner >= 0) ? "A fixed set can only be replaced by a fixed set." : "";
}

void Railway::Day(RealTrain &t, Scene &scene)
{
	Economy &e = scene.economy;
	const int32_t day = e.clock.day;
	t.day = day;
	if (t.state == TrainState::Crashed || t.cars.empty()) return;
	const RailCar &engine = t.cars[EngineOf(t)];
	const TrainModel &m = TrainModels()[engine.model];
	if (day - engine.built == m.life * 365) this->Tell(t, NewsKind::TrainOld, 1, t.name + " is getting old. It will break down more and more.", scene);
	if (t.state == TrainState::InDepot && t.stopped) return;

	int64_t yearly = 0;
	for (const RailCar &c : t.cars) yearly += TrainModels()[c.model].running;
	const int64_t cost = t.running.Run(e.Cost(yearly, Setting::RunningCosts), DAY_TICKS);
	e.Post(t.company, Row::RunTrains, -cost, {Reason::Type::Vehicle, t.id});
	t.cost += cost;
	/* On the track of another company: a share for its owner. */
	if (const Front f = this->Where(t); f.edge) if (const uint8_t owner = this->tracks->net->GetEdge(f.edge)->owner; owner && owner != t.company && e.companies.contains(owner)) {
		const int64_t fee = cost * GUEST_FEE / 100;
		e.Post(t.company, Row::Network, -fee, {Reason::Type::Vehicle, t.id});
		e.Post(owner, Row::Network, fee, {Reason::Type::Vehicle, t.id});
		t.cost += fee;
	}

	if (this->Wear(t, t.state == TrainState::Driving && t.speed >= 1, this->random, scene)) { t.state = TrainState::Broken; t.timer = BROKEN_TICKS; t.breakdowns++; }
}

/** New vehicles in the place of old ones, by rule or because of their age. */
std::string Railway::Replace(RealTrain &t, Scene &scene, bool now)
{
	Economy &e = scene.economy;
	const int32_t year = e.Today().year, day = e.clock.day;
	const Habits &habit = this->HabitsOf(t.company);
	const int32_t before = LengthOf(t.cars);
	bool shorten = false, changed = false;
	std::string why;
	for (size_t i = 0; i < t.cars.size(); i++) {
		RailCar &c = t.cars[i];
		const TrainModel &m = TrainModels()[c.model];
		const bool old = now || habit.Old(day - c.built, m.life);
		Swap *rule = this->RuleFor(t, c.model, old);
		if (!rule && !now && !(habit.renew && old)) continue;
		if (!rule && now && c.built == day) { if (why.empty()) why = t.name + " is new already."; continue; }
		uint16_t to = rule ? rule->to : c.model;
		auto tell = [&](const std::string &text) {
			why = text;
			if (now) return;
			if (rule && day - rule->told < 365) return;
			if (rule) rule->told = day; else if (day - t.told_day < 365) return;
			t.told_day = day;
			this->Tell(t, NewsKind::TrainReplace, 1, text, scene);
		};
		const TrainModel &n = TrainModels()[to];
		if (!this->Sells(t.company, to, year)) { tell("The " + this->ModelName(t.company, to) + " is not for sale any more, so the old ones go on."); continue; }
		if (const Node *node = this->tracks->net->GetNode(rv::ItemOf(this->rails->depots, t.depot).node); node && !node->edges.empty() && !Carries(this->tracks->net->GetEdge(node->edges[0])->rail, n.needs)) { tell(std::string("The ") + n.name + (n.needs == Rail::Electric ? " needs wires above the track of its depot, so the old ones go on." : " cannot run on the track of its depot, so the old ones go on.")); continue; }
		const int64_t price = e.Cost(n.price, Setting::BuildingCosts), cost = price - WorthOf(c, day);
		const Company &company = rv::ItemOf(e.companies, t.company);
		if (!e.CannotPay(t.company, cost).empty() || (!rule && !now && !e.settings[Setting::Unlimited] && company.cash - cost < habit.keep)) { tell("There is not enough money to replace old vehicles, so they go on."); continue; }
		e.Post(t.company, Row::NewVehicles, -price, {Reason::Type::Vehicle, t.id});
		e.Post(t.company, Row::SoldVehicles, price - cost, {Reason::Type::Vehicle, t.id});
		c.model = to; c.built = day; c.value = price;
		if (!n.Takes(c.kind)) c.kind = n.load;
		if (rule) shorten |= rule->shorten;
		changed = true;
	}
	if (!changed) return why;
	/* It must still fit its platforms: the last wagons go. A train that was too long already does not get longer. */
	double room = 1e9;
	if (auto l = this->lists.find(t.list); shorten && l != this->lists.end()) for (const Order &o : l->second.orders) {
		if (o.kind != OrderKind::Station || o.pass) continue;
		double longest = 0;
		for (auto &[id, b] : scene.stations.Plan()->berths) if (b.station == o.target && b.kind == StopKind::Rail && (!o.berth || o.berth == id)) longest = std::max(longest, b.to - b.from);
		if (longest > 0) room = std::min(room, longest);
	}
	while (shorten && LengthOf(t.cars) > before && LengthOf(t.cars) / 10.0 > room && t.cars.size() > 1) {
		size_t last = t.cars.size();
		for (size_t i = t.cars.size(); i-- > 0;) if (!TrainModels()[t.cars[i].model].engine && !t.cars[i].tied && !(i > 0 && t.cars[i - 1].tied)) { last = i; break; }
		if (last == t.cars.size()) break;
		e.Post(t.company, Row::SoldVehicles, WorthOf(t.cars[last], day), {Reason::Type::Vehicle, t.id});
		t.cars.erase(t.cars.begin() + last);
	}
	this->Fit(t, scene);
	return "";
}

void Railway::InsideDepot(RealTrain &t, Scene &scene)
{
	Cargo refit = NOTHING;
	const bool stay = this->CameInside(t, refit);
	this->Replace(t, scene);
	if (refit != NOTHING) { Answer a; this->ChangeFor(t, refit, -1, scene, a); }
	this->Serviced(t, stay, scene);
}


/* ---------------------------------------------------------------- Numbers */

double Railway::LongestOf(uint8_t company) const { double best = 0; for (auto &[id, t] : this->trains) if (t.company == company) best = std::max(best, t.made.length); return best; }

Facts Railway::FactsOf(uint8_t company, int32_t day) const
{
	Facts f;
	bool first = true;
	for (auto &[id, t] : this->trains) {
		if (t.company != company) continue;
		f.vehicles++;
		const int64_t before = t.earned_before - t.cost_before;
		f.earning += t.whole_year && before > 0;
		f.losing += t.losing;
		int32_t built = day;
		for (const RailCar &c : t.cars) { built = std::min(built, c.built); f.property += WorthOf(c, day); }
		if (day - built >= 730) { f.old_vehicles++; if (first || before < f.worst) f.worst = before; first = false; }
	}
	for (auto &[id, s] : this->rails->signals) f.signals += s.company == company;
	for (auto &[id, d] : this->rails->depots) if (d.company == company) f.property += DEPOT_PRICE / 2;
	return f;
}

} // namespace rv
