// Riverfold: what the player does with trains: buying, putting together, orders, groups. And their age, service and replacement.
#include "rv/train.h"
#include "rv/tuning.h"
#include <algorithm>
#include <set>

namespace rv {

using namespace tune;

static int32_t LengthOf(const std::vector<RailCar> &cars) { int32_t n = 0; for (const RailCar &c : cars) n += TrainModels()[c.model].length; return n; }
static std::string Tidy(const std::string &name) { std::string s = name.substr(0, 40); std::erase_if(s, [](char c) { return uint8_t(c) < 32; }); return s; }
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

std::string Railway::NewName(uint8_t company) const
{
	std::set<std::string> used;
	for (auto &[id, t] : this->trains) if (t.company == company) used.insert(t.name);
	for (int n = 1;; n++) if (std::string s = "Train " + std::to_string(n); !used.contains(s)) return s;
}

bool Railway::InGroup(uint32_t group, uint32_t in) const
{
	for (int k = 0; k < 64 && group; k++) { if (group == in) return true; auto g = this->groups.find(group); group = g == this->groups.end() ? 0 : g->second.parent; }
	return in == 0;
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

bool Railway::Fits(const std::vector<RailCar> &cars) const { return LengthOf(cars) <= int32_t(TRAIN_LONGEST * 10); }

int Railway::Whole(const RealTrain &t, int from, int count, int &first) const
{
	first = std::clamp(from, 0, int(t.cars.size()));
	int last = std::min(first + std::max(count, 0), int(t.cars.size()));
	if (count <= 0) { first = 0; last = int(t.cars.size()); }
	while (first > 0 && t.cars[first - 1].tied) first--;
	while (last > first && last < int(t.cars.size()) && t.cars[last - 1].tied) last++;
	return last - first;
}

RealTrain *Railway::Mine(uint8_t company, uint32_t train, Answer &a)
{
	auto t = this->trains.find(train);
	if (t == this->trains.end()) { a = No("This train no longer exists."); return nullptr; }
	if (t->second.company != company) { a = No("This train belongs to another company."); return nullptr; }
	if (t->second.state == TrainState::Crashed) { a = No("This train is wrecked."); return nullptr; }
	return &t->second;
}
RealTrain *Railway::InShed(uint8_t company, uint32_t train, Answer &a)
{
	RealTrain *t = this->Mine(company, train, a);
	if (t && (t->state != TrainState::InDepot || !t->stopped)) { a = No(t->name + " must stand still in a depot first."); return nullptr; }
	return t;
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
		if (count >= this->most_trains) return No("You have " + std::to_string(count) + " trains. More are not allowed in this game.");
	}
	const int32_t year = scene.economy.Today().year;
	std::vector<RailCar> cars;
	int64_t cost = 0;
	for (size_t i = 0; i < models.size(); i++) {
		if (models[i] >= TrainModels().size()) return No("This model does not exist.");
		const TrainModel &m = TrainModels()[models[i]];
		if (!OnSale(m, year)) return No(std::string("The ") + m.name + " is not for sale now.");
		if (const Node *n = this->tracks->net->GetNode(d->second.node); n && !n->edges.empty() && this->tracks->net->GetEdge(n->edges[0])->rail < m.needs) return No(std::string("The ") + m.name + " needs wires above the track of this depot.");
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
	if (!this->Fits(all)) return No("This train would be too long. The longest one is " + std::to_string(int(TRAIN_LONGEST)) + " m.");
	if (std::string why = scene.economy.CannotPay(company, cost); !why.empty()) return No(why);
	const uint32_t id = old ? old->id : this->NewTrain(company, depot, 0, scene);
	RealTrain &t = this->trains.at(id);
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
	if (!this->Fits(target)) return No("This train would be too long. The longest one is " + std::to_string(int(TRAIN_LONGEST)) + " m.");
	if (to == t) { t->cars = target; this->Fit(*t, scene); return {true, "", 0, t->id}; }
	const uint32_t id = to ? to->id : this->NewTrain(company, t->depot, 0, scene);
	t = &this->trains.at(c.train); // A new one does not move the others, but this keeps it clear.
	RealTrain &n = this->trains.at(id);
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
	RealTrain &n = this->trains.at(a.id);
	const RealTrain &old = this->trains.at(c.train);
	for (size_t i = 0; i < n.cars.size(); i++) { n.cars[i].turned = old.cars[i].turned; n.cars[i].tied = old.cars[i].tied; }
	n.group = old.group;
	n.service_days = old.service_days;
	const uint32_t empty = n.list;
	if (c.share) n.list = old.list; else this->lists.at(n.list).orders = this->lists.at(old.list).orders;
	this->Fit(n, scene);
	if (c.share) { this->Clean(); scene.stations.DropLine(empty); }
	return a;
}

/** Changes wagons for another cargo. A small part of their price. */
bool Railway::ChangeFor(RealTrain &t, Cargo kind, int car, Scene &scene, Answer &a)
{
	int64_t cost = 0;
	bool any = false, can = false;
	for (size_t i = 0; i < t.cars.size(); i++) {
		const TrainModel &m = TrainModels()[t.cars[i].model];
		if ((car >= 0 && int(i) != car) || m.room <= 0 || !m.Takes(kind)) continue;
		can = true;
		if (t.cars[i].kind != kind) { any = true; cost += scene.economy.Cost(m.price / 12, Setting::BuildingCosts); }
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
template <> Answer Railway::Run(uint8_t company, const Refit &c, Scene &scene)
{
	Answer a;
	RealTrain *t = this->InShed(company, c.train, a);
	if (t) this->ChangeFor(*t, c.kind, c.car, scene, a);
	return a;
}

/* ---------------------------------------------------------------- Driving by hand */

template <> Answer Railway::Run(uint8_t company, const RunTrain &c, Scene &)
{
	Answer a;
	RealTrain *t = this->Mine(company, c.train, a);
	if (!t) return a;
	if (c.run) if (std::string why = t->WhyNot(); !why.empty()) return No(why);
	t->stopped = !c.run;
	if (c.run) { t->stay = false; t->want.clear(); t->waiting_since = -1; t->searched = -1000; }
	return {true, "", 0, t->id};
}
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

template <> Answer Railway::Run(uint8_t company, const SkipTo &c, Scene &)
{
	Answer a;
	RealTrain *t = this->Mine(company, c.train, a);
	if (!t) return a;
	const int n = int(this->lists.at(t->list).orders.size());
	if (!n) return No("This train has no orders.");
	if (c.order >= n) return No("This order no longer exists.");
	/* While it still loads, the current one ends now. */
	const int32_t to = c.order < 0 ? (t->order + 1) % n : c.order;
	if (t->state == TrainState::AtStation) { t->caller.phase = Caller::Phase::Done; if (!t->calls_at) t->order = (to + n - 1) % n; t->arrived = -1000000000; }
	else t->order = to;
	t->visited = 0;
	this->Forget(*t);
	return {true, "", 0, t->id};
}

template <> Answer Railway::Run(uint8_t company, const SetOrders &c, Scene &scene)
{
	Answer a;
	RealTrain *t = this->Mine(company, c.train, a);
	if (!t) return a;
	if (c.orders.size() > 200) return No("A list can have at most 200 orders.");
	for (const Order &o : c.orders) {
		if (o.kind >= OrderKind::COUNT || o.load >= Loading::COUNT || o.unload >= Unloading::COUNT || o.turn >= Side::COUNT || o.ask >= Ask::COUNT || int(o.refit) > int(NOTHING) || o.travel < 0 || o.stand < 0 || o.most_kmh < 0) return No("This order is not possible.");
		if (o.kind == OrderKind::Station) {
			auto s = scene.stations.all.find(o.target);
			if (s == scene.stations.all.end()) continue; // It may be gone. That is told, not refused.
			if (s->second.company != company) return No(s->second.name + " belongs to another company.");
		}
		if (o.kind == OrderKind::Waypoint) if (auto w = this->rails->waypoints.find(o.target); w != this->rails->waypoints.end() && w->second.company != company) return No(w->second.name + " belongs to another company.");
		if (o.kind == OrderKind::Depot) if (auto d = this->rails->depots.find(o.target); d != this->rails->depots.end() && d->second.company != company) return No(d->second.name + " belongs to another company.");
	}
	OrderList &l = this->lists.at(t->list);
	const std::vector<Order> old = l.orders;
	l.orders = c.orders;
	const int n = int(l.orders.size());
	for (auto &[id, x] : this->trains) {
		if (x.list != l.id) continue;
		/* Each one goes on with the order that it was busy with, wherever that is now. */
		int now = -1;
		if (x.order < int(old.size())) {
			const Order &was = old[x.order];
			for (int i = 0; i < n; i++) if (l.orders[i].kind == was.kind && l.orders[i].target == was.target && (now < 0 || std::abs(i - x.order) < std::abs(now - x.order))) now = i;
		}
		const bool same = now >= 0 && l.orders[now] == old[x.order];
		x.order = now >= 0 ? now : n ? std::min<int>(x.order, n - 1) : 0;
		if (x.fill_from >= n) { x.fill = false; x.fill_from = -1; }
		if (!same) {
			if (x.state == TrainState::AtStation && now < 0 && !x.calls_at) { x.caller.phase = Caller::Phase::Done; x.order = n ? (x.order + n - 1) % n : 0; }
			else if (x.state == TrainState::AtStation && now >= 0 && !x.calls_at) { x.caller.load = l.orders[now].load; x.caller.unload = l.orders[now].unload; }
			else this->Forget(x);
		}
	}
	l.told = 0;
	this->SyncLine(l.id, scene);
	a = {true, "", 0, t->id};
	if (std::vector<std::string> odd = this->OddOf(l, scene); !odd.empty()) a.message = odd[0];
	return a;
}

template <> Answer Railway::Run(uint8_t company, const UseOrders &c, Scene &scene)
{
	Answer a;
	RealTrain *t = this->Mine(company, c.train, a);
	if (!t) return a;
	const uint32_t old = t->list;
	if (c.from == 0) {
		t->list = this->NewList(company, this->lists.at(old).orders);
	} else {
		auto f = this->trains.find(c.from);
		if (f == this->trains.end()) return No("That train no longer exists.");
		if (f->second.company != company) return No("That train belongs to another company.");
		if (f->second.list == old) return No("They share their orders already.");
		t->list = c.share ? f->second.list : this->NewList(company, this->lists.at(f->second.list).orders);
		if (t->state == TrainState::AtStation) t->caller.phase = Caller::Phase::Done;
		t->order = 0; t->fill = false; t->fill_from = -1; t->round_from = -1;
		this->Forget(*t);
	}
	const uint32_t now = t->list;
	this->SyncLine(old, scene); this->SyncLine(now, scene);
	this->Clean();
	return {true, "", 0, t->id};
}

template <> Answer Railway::Run(uint8_t company, const NameTrain &c, Scene &)
{
	Answer a;
	RealTrain *t = this->Mine(company, c.train, a);
	if (!t) return a;
	const std::string name = Tidy(c.name);
	for (auto &[id, x] : this->trains) if (id != c.train && x.company == company && x.name == name && !name.empty()) return No("Another train has this name.");
	t->name = name.empty() ? this->NewName(company) : name;
	return {true, "", 0, t->id};
}
template <> Answer Railway::Run(uint8_t company, const NameOrders &c, Scene &)
{
	Answer a;
	RealTrain *t = this->Mine(company, c.train, a);
	if (!t) return a;
	this->lists.at(t->list).name = Tidy(c.name);
	return {true, "", 0, t->id};
}
template <> Answer Railway::Run(uint8_t company, const FillTimes &c, Scene &)
{
	Answer a;
	RealTrain *t = this->Mine(company, c.train, a);
	if (!t) return a;
	for (auto &[id, x] : this->trains) if (x.list == t->list) { x.fill = false; x.fill_from = -1; }
	t->fill = c.fill;
	return {true, "", 0, t->id};
}
template <> Answer Railway::Run(uint8_t company, const Spacing &c, Scene &scene)
{
	Answer a;
	RealTrain *t = this->Mine(company, c.train, a);
	if (!t) return a;
	if (c.every < 0 || c.every > 2000000 || std::abs(c.start) > 2000000) return No("This distance is not possible.");
	OrderList &l = this->lists.at(t->list);
	l.every = c.every; l.start = scene.economy.clock.tick + c.start; l.last_left = -1;
	return {true, "", 0, t->id};
}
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

template <> Answer Railway::Run(uint8_t company, const MakeGroup &c, Scene &)
{
	if (c.parent) if (auto p = this->groups.find(c.parent); p == this->groups.end() || p->second.company != company) return No("This group no longer exists.");
	Group g;
	g.id = this->next++; g.company = company; g.parent = c.parent;
	g.name = Tidy(c.name).empty() ? "Group " + std::to_string(g.id) : Tidy(c.name);
	this->groups[g.id] = g;
	return {true, "", 0, g.id};
}
template <> Answer Railway::Run(uint8_t company, const ChangeGroup &c, Scene &)
{
	auto g = this->groups.find(c.group);
	if (g == this->groups.end() || g->second.company != company) return No("This group no longer exists.");
	if (c.remove) {
		const uint32_t parent = g->second.parent;
		for (auto &[id, t] : this->trains) if (t.group == c.group) t.group = parent;
		for (auto &[id, o] : this->groups) if (o.parent == c.group) o.parent = parent;
		std::erase_if(this->swaps, [&](const Swap &s) { return s.group == c.group; });
		this->groups.erase(g);
		return {true, "", 0, c.group};
	}
	if (std::string name = Tidy(c.name); !name.empty()) g->second.name = name;
	g->second.colour = std::clamp(c.colour, -1, COLOURS - 1);
	return {true, "", 0, c.group};
}
template <> Answer Railway::Run(uint8_t company, const JoinGroup &c, Scene &)
{
	Answer a;
	RealTrain *t = this->Mine(company, c.train, a);
	if (!t) return a;
	if (c.group) if (auto g = this->groups.find(c.group); g == this->groups.end() || g->second.company != company) return No("This group no longer exists.");
	t->group = c.group;
	return {true, "", 0, c.train};
}
template <> Answer Railway::Run(uint8_t company, const GroupRun &c, Scene &scene)
{
	if (c.group) if (auto g = this->groups.find(c.group); g == this->groups.end() || g->second.company != company) return No("This group no longer exists.");
	if (c.what >= GroupRun::COUNT) return No("This is not possible.");
	for (auto &[id, t] : this->trains) {
		if (t.company != company || !this->InGroup(t.group, c.group) || t.state == TrainState::Crashed) continue;
		if (c.what == GroupRun::Service) { if (!t.to_depot && t.state != TrainState::InDepot) this->Run(company, SendToDepot{id, false}, scene); }
		else this->Run(company, RunTrain{id, c.what == GroupRun::Start}, scene);
	}
	return {true, "", 0, c.group};
}
template <> Answer Railway::Run(uint8_t company, const ReplaceModel &c, Scene &)
{
	if (c.group) if (auto g = this->groups.find(c.group); g == this->groups.end() || g->second.company != company) return No("This group no longer exists.");
	if (c.from >= TrainModels().size() || c.to >= TrainModels().size()) return No("This model does not exist.");
	const TrainModel &from = TrainModels()[c.from], &to = TrainModels()[c.to];
	std::erase_if(this->swaps, [&](const Swap &s) { return s.company == company && s.group == c.group && s.from == c.from; });
	if (c.stop) return {true, "", 0, 0};
	if (c.from == c.to) return No("Choose another model.");
	if (from.engine != to.engine) return No("An engine can only be replaced by an engine, and a wagon by a wagon.");
	if (from.partner >= 0 || to.partner >= 0) { if ((from.partner >= 0) != (to.partner >= 0)) return No("A fixed set can only be replaced by a fixed set."); }
	Swap s;
	s.company = company; s.group = c.group; s.from = c.from; s.to = c.to; s.shorten = c.shorten;
	this->swaps.push_back(s);
	return {true, "", 0, 0};
}
template <> Answer Railway::Run(uint8_t company, const Renewal &c, Scene &) { Habits &h = this->habits[company]; h.renew = c.on; h.keep = std::max<int64_t>(c.keep, 0); return {true, "", 0, 0}; }
template <> Answer Railway::Run(uint8_t company, const ServiceEvery &c, Scene &)
{
	if (c.days < 0 || c.days > 3650 || (!c.train && c.days < 10)) return No("Choose between 10 and 3,650 days.");
	if (!c.train) { this->habits[company].service = c.days; return {true, "", 0, 0}; }
	Answer a;
	RealTrain *t = this->Mine(company, c.train, a);
	if (!t) return a;
	t->service_days = c.days;
	return {true, "", 0, c.train};
}
template <> Answer Railway::Run(uint8_t, const ChooseTurning &c, Scene &) { this->turn_when_stuck = c.on; return {true, "", 0, 0}; }

Answer Railway::Do(uint8_t company, const TrainCommand &command, Scene &scene)
{
	auto c = scene.economy.companies.find(company);
	if (c == scene.economy.companies.end()) return No("This company no longer exists.");
	if (this->seen != scene.stations.Plan()) this->Watch(scene);
	return std::visit([&](const auto &one) { return this->Run(company, one, scene); }, command);
}

void Railway::Merged(uint8_t from, uint8_t to)
{
	for (auto &[id, t] : this->trains) if (t.company == from) t.company = to;
	for (auto &[id, l] : this->lists) if (l.company == from) l.company = to;
	for (auto &[id, g] : this->groups) if (g.company == from) g.company = to;
	std::erase_if(this->swaps, [&](const Swap &s) { return s.company == from; });
	this->habits.erase(from);
	auto now = std::make_shared<Rails>(*this->rails);
	for (auto &[id, s] : now->signals) if (s.company == from) s.company = to;
	for (auto &[id, d] : now->depots) if (d.company == from) d.company = to;
	for (auto &[id, w] : now->waypoints) if (w.company == from) w.company = to;
	this->SetRails(this->tracks->net, now);
}
void Railway::Closed(uint8_t company, Scene &scene)
{
	std::vector<uint32_t> gone;
	for (auto &[id, t] : this->trains) if (t.company == company) gone.push_back(id);
	for (uint32_t id : gone) this->Remove(id, scene);
	std::erase_if(this->groups, [&](auto &g) { return g.second.company == company; });
	std::erase_if(this->swaps, [&](const Swap &s) { return s.company == company; });
	this->habits.erase(company);
	auto now = std::make_shared<Rails>(*this->rails);
	std::erase_if(now->signals, [&](auto &s) { return s.second.company == company; });
	std::erase_if(now->depots, [&](auto &d) { return d.second.company == company; });
	std::erase_if(now->waypoints, [&](auto &w) { return w.second.company == company; });
	this->SetRails(this->tracks->net, now);
}

/* ---------------------------------------------------------------- Age, service, replacement */

static uint32_t EngineOf(const RealTrain &t) { for (size_t i = 0; i < t.cars.size(); i++) if (TrainModels()[t.cars[i].model].engine) return uint32_t(i); return 0; }

/** The weakest engine counts. */
static int32_t BestOf(const RealTrain &t, int32_t year, int32_t day)
{
	int32_t best = 1000000;
	for (const RailCar &c : t.cars) if (TrainModels()[c.model].engine) best = std::min(best, AllowedReliability(TrainModels()[c.model], year, (day - c.built) / 365));
	return best;
}

void Railway::Day(RealTrain &t, Scene &scene)
{
	Economy &e = scene.economy;
	const int32_t day = e.clock.day;
	t.day = day;
	if (t.state == TrainState::Crashed || t.cars.empty()) return;
	const RailCar &engine = t.cars[EngineOf(t)];
	const TrainModel &m = TrainModels()[engine.model];
	Vec3 p;
	auto tell = [&](NewsKind kind, const std::string &text) { p = this->HeadOf(t); e.Tell(kind, 1, t.company, {}, int32_t(std::lround(p.x * 1000)), int32_t(std::lround(p.y * 1000)), t.name + text, t.name, t.company, int32_t(t.id)); };
	if (day - engine.built == m.life * 365) tell(NewsKind::TrainOld, " is getting old. It will break down more and more.");
	if (t.state == TrainState::InDepot && t.stopped) return;

	int64_t yearly = 0;
	for (const RailCar &c : t.cars) yearly += TrainModels()[c.model].running;
	const int64_t cost = t.running.Run(e.Cost(yearly, Setting::RunningCosts), DAY_TICKS);
	e.Post(t.company, Row::RunTrains, -cost, {Reason::Type::Vehicle, t.id});
	t.cost += cost;

	const int32_t best = BestOf(t, e.Today().year, day);
	t.reliability = std::min(t.reliability, best);
	if (t.state == TrainState::InDepot) return;
	t.reliability = std::max<int32_t>(t.reliability - int32_t(int64_t(best) * WEAR / 1000000), int32_t(int64_t(best) * WORN / 1000));
	const int32_t how = e.settings[Setting::Breakdowns];
	if (how == 0 || t.state != TrainState::Driving || t.speed < 1) return;
	const uint32_t luck = this->random.Below(uint32_t(how == 1 ? BREAK_FEW : BREAK_MANY) * 1000);
	if (int32_t(luck) < 1000 - t.reliability / 1000) { t.state = TrainState::Broken; t.timer = BROKEN_TICKS; t.breakdowns++; }
}

/** New vehicles in the place of old ones, by rule or because of their age. */
void Railway::Replace(RealTrain &t, Scene &scene)
{
	Economy &e = scene.economy;
	const int32_t year = e.Today().year, day = e.clock.day;
	const Habits habit = this->habits.contains(t.company) ? this->habits.at(t.company) : Habits{};
	const int32_t before = LengthOf(t.cars);
	bool shorten = false, changed = false;
	for (size_t i = 0; i < t.cars.size(); i++) {
		RailCar &c = t.cars[i];
		const TrainModel &m = TrainModels()[c.model];
		/* The rule of the innermost group counts. */
		Swap *rule = nullptr;
		for (uint32_t g = t.group;; ) {
			for (Swap &s : this->swaps) if (s.company == t.company && s.group == g && s.from == c.model) rule = &s;
			if (rule || !g) break;
			auto up = this->groups.find(g);
			g = up == this->groups.end() ? 0 : up->second.parent;
		}
		const bool old = habit.renew && day - c.built >= m.life * 365;
		if (!rule && !old) continue;
		uint16_t to = rule ? rule->to : c.model;
		auto tell = [&](const std::string &text) {
			if (rule && day - rule->told < 365) return;
			if (rule) rule->told = day; else if (day - t.told_day < 365) return;
			t.told_day = day;
			Vec3 p = this->HeadOf(t);
			e.Tell(NewsKind::TrainReplace, 1, t.company, {}, int32_t(std::lround(p.x * 1000)), int32_t(std::lround(p.y * 1000)), text, t.name, t.company, int32_t(t.id));
		};
		const TrainModel &n = TrainModels()[to];
		if (!OnSale(n, year)) { tell(std::string("The ") + n.name + " is not for sale any more, so the old ones go on."); continue; }
		if (const Node *node = this->tracks->net->GetNode(this->rails->depots.at(t.depot).node); node && !node->edges.empty() && this->tracks->net->GetEdge(node->edges[0])->rail < n.needs) { tell(std::string("The ") + n.name + " needs wires above the track, so the old ones go on."); continue; }
		const int64_t price = e.Cost(n.price, Setting::BuildingCosts), cost = price - WorthOf(c, day);
		const Company &company = e.companies.at(t.company);
		if (!e.CannotPay(t.company, cost).empty() || (!rule && !e.settings[Setting::Unlimited] && company.cash - cost < habit.keep)) { tell("There is not enough money to replace old vehicles, so they go on."); continue; }
		e.Post(t.company, Row::NewVehicles, -price, {Reason::Type::Vehicle, t.id});
		e.Post(t.company, Row::SoldVehicles, price - cost, {Reason::Type::Vehicle, t.id});
		c.model = to; c.built = day; c.value = price;
		if (!n.Takes(c.kind)) c.kind = n.load;
		if (rule) shorten |= rule->shorten;
		changed = true;
	}
	if (!changed) return;
	/* It must still fit its platforms: the last wagons go. */
	while (shorten && LengthOf(t.cars) > before && t.cars.size() > 1) {
		size_t last = t.cars.size();
		for (size_t i = t.cars.size(); i-- > 0;) if (!TrainModels()[t.cars[i].model].engine && !t.cars[i].tied && !(i > 0 && t.cars[i - 1].tied)) { last = i; break; }
		if (last == t.cars.size()) break;
		e.Post(t.company, Row::SoldVehicles, WorthOf(t.cars[last], day), {Reason::Type::Vehicle, t.id});
		t.cars.erase(t.cars.begin() + last);
	}
	this->Fit(t, scene);
}

void Railway::InsideDepot(RealTrain &t, Scene &scene)
{
	const bool sent = t.to_depot;
	bool stay = t.to_depot && t.stay;
	t.to_depot = t.stay = false;
	auto l = this->lists.find(t.list);
	Cargo refit = NOTHING;
	if (!sent && l != this->lists.end() && t.order < int(l->second.orders.size())) {
		const Order &o = l->second.orders[t.order];
		if ((o.kind == OrderKind::Depot && o.target == t.depot) || o.kind == OrderKind::NearestDepot) {
			stay = o.stay; refit = o.refit; t.spread = o.even;
			this->NextOrder(t);
		}
	}
	this->Replace(t, scene);
	if (refit != NOTHING) { Answer a; this->ChangeFor(t, refit, -1, scene, a); }
	t.reliability = BestOf(t, scene.economy.Today().year, scene.economy.clock.day);
	t.serviced = scene.economy.clock.day;
	t.breakdowns = 0;
	if (!stay) return;
	t.stopped = true;
	Vec3 p = this->HeadOf(t);
	scene.economy.Tell(NewsKind::TrainWaits, 1, t.company, {}, int32_t(std::lround(p.x * 1000)), int32_t(std::lround(p.y * 1000)), t.name + " waits in " + this->rails->depots.at(t.depot).name + ".", t.name, t.company, int32_t(t.id));
}

void Railway::NewYear(Scene &scene)
{
	for (auto &[id, t] : this->trains) {
		t.earned_before = t.earned; t.cost_before = t.cost;
		t.earned = t.cost = 0;
		int32_t built = scene.economy.clock.day;
		for (const RailCar &c : t.cars) built = std::min(built, c.built);
		t.whole_year = scene.economy.clock.day - built >= 365;
		if (t.whole_year && t.earned_before < t.cost_before && !(t.stopped && t.state == TrainState::InDepot)) {
			Vec3 p = this->HeadOf(t);
			scene.economy.Tell(NewsKind::TrainLoss, 0, t.company, {}, int32_t(std::lround(p.x * 1000)), int32_t(std::lround(p.y * 1000)), t.name + " lost " + MoneyText(t.cost_before - t.earned_before) + " last year.", t.name, t.company, int32_t(id));
		}
	}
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
		f.losing += t.whole_year && before < 0;
		int32_t built = day;
		for (const RailCar &c : t.cars) { built = std::min(built, c.built); f.property += WorthOf(c, day); }
		if (day - built >= 730) { f.old_vehicles++; if (first || before < f.worst) f.worst = before; first = false; }
	}
	for (auto &[id, s] : this->rails->signals) f.signals += s.company == company;
	for (auto &[id, d] : this->rails->depots) if (d.company == company) f.property += DEPOT_PRICE / 2;
	return f;
}

} // namespace rv
