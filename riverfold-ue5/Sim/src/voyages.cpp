// Riverfold: what the player does with ships, their age and service, and saving. How they sail is in ships.cpp.
#include "rv/ships.h"
#include "rv/tuning.h"
#include "rv/safe.h"
#include <algorithm>
#include <cstdio>

namespace rv {

using namespace tune;

template <class... T> static std::string Text(const char *format, T... values) { char out[256]; std::snprintf(out, sizeof out, format, values...); return out; }
static Answer No(const std::string &why) { return {false, why, 0, 0}; }

Ships::Ships(uint64_t seed) { this->random.state = seed; this->next = 1u << 29; }

/* ---------------------------------------------------------------- Age, service, replacement */

static int64_t WorthOf(const Ship &v, int32_t day)
{
	const int64_t whole = (v.Model().life + 3) * 365ll, left = std::max<int64_t>(whole - (day - v.built), 0);
	return MulDiv(v.value, left, whole);
}
int64_t Ships::ValueOf(const Ship &v) const { return WorthOf(v, v.day); }
int32_t Ships::BestOf(const Unit &unit, int32_t year, int32_t day) const { const Ship &v = static_cast<const Ship &>(unit); return AllowedReliability(v.Model(), year, (day - v.built) / 365); }

void Ships::Refresh(Ship &v) const { v.kmh = v.Model().kmh; }

void Ships::Fit(Ship &v, Scene &scene)
{
	Hold h;
	h.kind = v.kind; h.room = RoomFor(v.Model(), v.kind); h.speed = v.Model().speed;
	for (Hold &old : v.holds) for (Packet &p : old.load.packets) {
		const int32_t room = h.kind == p.kind ? h.room - h.load.Amount() : 0;
		if (room > 0 && p.amount > 0) h.load.Add(Split(p, std::min(room, p.amount)));
		if (p.amount > 0) scene.economy.Lose(p);
	}
	v.holds.assign(1, h);
	this->Refresh(v);
	this->SyncLine(v.list, scene);
}

const Ship *Ships::Keeper(const Ship &s, const Scene &scene) const
{
	const Order *want = this->OrderOf(s);
	if (!want || want->kind != OrderKind::Station) return nullptr;
	const Layout &layout = *scene.stations.Plan();
	for (auto &[id, o] : this->ships) if (o.berth && o.phase == Ship::Phase::Moored && o.caller.phase == Caller::Phase::Loading && (o.caller.load == Loading::FullAll || o.caller.load == Loading::FullAny))
		if (auto b = layout.berths.find(o.berth); b != layout.berths.end() && b->second.station == want->target) return &o;
	return nullptr;
}

void Ships::Day(Ship &v, Scene &scene)
{
	Economy &e = scene.economy;
	const int32_t day = e.clock.day;
	v.day = day;
	const ShipModel &m = v.Model();
	if (day - v.built == m.life * 365) this->Tell(v, NewsKind::TrainOld, 1, v.name + " is getting old. It will break down more and more.", scene);
	if (v.state == TrainState::InDepot && v.stopped) return;
	const int64_t cost = v.running.Run(e.Cost(m.running, Setting::RunningCosts), DAY_TICKS);
	e.Post(v.company, Row::RunShips, -cost, {Reason::Type::Vehicle, v.id});
	v.cost += cost;
	/* Once in each wait. The ship at the dock may wait for goods that are made from what this one brings: then it never ends. */
	if (const int64_t left = e.clock.tick - v.queued - 90 * DAY_TICKS; v.queued >= 0 && !v.berth && !v.stopped && left >= 0 && left < DAY_TICKS) if (const Ship *o = this->Keeper(v, scene))
		this->Tell(v, NewsKind::TrainJam, 1, v.name + " has waited three months for a dock, because " + o->name + " lies there until it is full. A second dock helps, or an order that does not wait for a full load.", scene);
	const bool moving = v.state == TrainState::Driving && v.phase == Ship::Phase::Sailing && v.speed > 1 && v.marks.size() > 1 && v.marks.back() - v.along > SHIP_RESERVE;
	if (this->Wear(v, moving, this->random, scene)) { v.state = TrainState::Broken; v.timer = BROKEN_TICKS * 2; v.breakdowns++; }
}

std::string Ships::Replace(Ship &v, Scene &scene, bool now)
{
	Economy &e = scene.economy;
	const int32_t year = e.Today().year, day = e.clock.day;
	const Habits &habit = this->HabitsOf(v.company);
	const bool old = now || habit.Old(day - v.built, v.Model().life);
	Swap *rule = this->RuleFor(v, v.model, old);
	if (!rule && !now && !(habit.renew && old)) return "";
	if (!rule && now && v.built == day) return v.name + " is new already.";
	const uint16_t to = rule ? rule->to : v.model;
	const ShipModel &n = ShipModels()[to];
	auto tell = [&](const std::string &text) {
		if (now) return text;
		int32_t &told = rule ? rule->told : v.told_day;
		if (day - told < 365) return text;
		told = day;
		this->Tell(v, NewsKind::TrainReplace, 1, text, scene);
		return text;
	};
	if (!this->Sells(v.company, to, year)) return tell("The " + this->ModelName(v.company, to) + " is not for sale any more, so the old ones go on.");
	const int64_t price = e.Cost(n.price, Setting::BuildingCosts), cost = price - WorthOf(v, day);
	if (!e.CannotPay(v.company, cost).empty() || (!rule && !now && !e.settings[Setting::Unlimited] && rv::ItemOf(e.companies, v.company).cash - cost < habit.keep)) return tell("There is not enough money to replace old vehicles, so they go on.");
	e.Post(v.company, Row::NewVehicles, -price, {Reason::Type::Vehicle, v.id});
	e.Post(v.company, Row::SoldVehicles, price - cost, {Reason::Type::Vehicle, v.id});
	v.model = to; v.built = day; v.value = price;
	if (!n.Takes(v.kind)) v.kind = n.load;
	this->Fit(v, scene);
	return "";
}

/* ---------------------------------------------------------------- Commands */

void Ships::Remove(uint32_t id, Scene &scene)
{
	auto v = this->ships.find(id);
	if (v == this->ships.end()) return;
	scene.stations.Vanish(v->second.caller, v->second.holds, scene.economy);
	std::erase(this->afloat, &v->second);
	const uint32_t list = v->second.list;
	this->ships.erase(v);
	this->SyncLine(list, scene);
	this->Clean();
}

Answer Ships::Buy(uint8_t company, uint32_t yard, uint16_t model, Cargo kind, Scene &scene)
{
	auto y = this->harbours->yards.find(yard);
	if (y == this->harbours->yards.end()) return No("This shipyard no longer exists.");
	if (y->second.company != company) return No("This shipyard belongs to another company.");
	if (model >= ShipModels().size()) return No("This model does not exist.");
	const ShipModel &m = ShipModels()[model];
	if (!this->Sells(company, model, scene.economy.Today().year)) return No("The " + this->ModelName(company, model) + " is not for sale now.");
	if (kind != NOTHING && !Known(kind)) return No("This cargo does not exist.");
	if (kind != NOTHING && !m.Takes(kind)) return No(std::string("The ") + m.name + " cannot carry " + SpecOf(kind).name + ".");
	const Sea *sea = this->SeaOf(m.size);
	if (!sea || sea->Nearest(y->second.Gate(), 40) < 0) return No(std::string("The water at this shipyard is too shallow or too narrow for a ") + m.name + ".");
	int32_t count = 0;
	for (auto &[id, v] : this->ships) count += v.company == company;
	if (count >= std::min(this->most_ships, scene.economy.settings[Setting::MostShips])) return No("You have " + std::to_string(count) + " ships. More are not allowed in this game.");
	const int64_t cost = scene.economy.Cost(m.price, Setting::BuildingCosts);
	if (std::string why = scene.economy.CannotPay(company, cost); !why.empty()) return No(why);
	Ship v;
	v.id = this->next++; v.company = company; v.name = this->NewName(company); v.depot = yard;
	v.model = model; v.built = v.day = v.serviced = scene.economy.clock.day; v.value = cost; v.kind = kind == NOTHING ? m.load : kind;
	v.list = this->NewList(company, {});
	v.reliability = AllowedReliability(m, scene.economy.Today().year, 0);
	const uint32_t id = v.id;
	this->ships[id] = std::move(v);
	scene.economy.Post(company, Row::NewVehicles, -cost, {Reason::Type::Vehicle, id});
	this->Fit(rv::ItemOf(this->ships, id), scene);
	return {true, "", cost, id};
}

template <> Answer Ships::Run(uint8_t company, const BuyShip &c, Scene &scene) { return this->Buy(company, c.yard, c.model, c.kind, scene); }
template <> Answer Ships::Run(uint8_t company, const SellShip &c, Scene &scene)
{
	Answer a;
	const Ship *v = static_cast<Ship *>(this->InShed(company, c.ship, a));
	if (!v) return a;
	const int64_t back = WorthOf(*v, scene.economy.clock.day);
	scene.economy.Post(company, Row::SoldVehicles, back, {Reason::Type::Vehicle, c.ship});
	this->Remove(c.ship, scene);
	return {true, "", -back, c.ship};
}
template <> Answer Ships::Run(uint8_t company, const CopyShip &c, Scene &scene)
{
	Answer a;
	if (!this->Mine(company, c.ship, a)) return a;
	{ const Ship &old = rv::ItemOf(this->ships, c.ship); a = this->Buy(company, c.yard ? c.yard : old.depot, old.model, old.kind, scene); }
	if (!a.ok) return a;
	Ship &n = rv::ItemOf(this->ships, a.id);
	const Ship &old = rv::ItemOf(this->ships, c.ship);
	n.group = old.group; n.service_days = old.service_days;
	const uint32_t empty = n.list;
	if (c.share) n.list = old.list; else rv::ItemOf(this->lists, n.list).orders = rv::ItemOf(this->lists, old.list).orders;
	this->Fit(n, scene);
	if (c.share) { this->Clean(); scene.stations.DropLine(empty); }
	return a;
}
bool Ships::ChangeFor(Ship &v, Cargo kind, Scene &scene, Answer &a, bool stop)
{
	const ShipModel &m = v.Model();
	if (!m.Takes(kind)) { a = No(std::string("The ") + m.name + " cannot carry " + (kind == NOTHING ? "this" : SpecOf(kind).name) + "."); return false; }
	a = {true, "", 0, v.id};
	if (v.kind == kind) return true;
	const int64_t cost = scene.economy.Cost(m.price / (stop ? REFIT_STOP : REFIT_DEPOT), Setting::BuildingCosts);
	if (std::string why = scene.economy.CannotPay(v.company, cost); !why.empty()) { a = No(why); return false; }
	scene.economy.Post(v.company, Row::NewVehicles, -cost, {Reason::Type::Vehicle, v.id});
	v.kind = kind; a.cost = cost;
	this->Fit(v, scene);
	return true;
}
template <> Answer Ships::Run(uint8_t company, const RefitShip &c, Scene &scene)
{
	Answer a;
	if (Unit *v = this->InShed(company, c.ship, a)) this->ChangeFor(static_cast<Ship &>(*v), c.kind, scene, a);
	return a;
}
template <> Answer Ships::Run(uint8_t company, const SendToDepot &c, Scene &)
{
	Answer a;
	Unit *u = this->Mine(company, c.train, a);
	if (!u) return a;
	Ship &s = static_cast<Ship &>(*u);
	if (s.state == TrainState::InDepot) return No(s.name + " is in a shipyard already.");
	if (s.to_depot && s.stay == c.stay) { s.to_depot = s.stay = false; this->Forget(s); return {true, "", 0, s.id}; }
	if (!this->YardFor(s, s.p)) return No(s.name + " finds no way to a shipyard.");
	s.to_depot = true; s.stay = c.stay;
	this->Forget(s);
	return {true, "", 0, s.id};
}
template <> Answer Ships::Run(uint8_t company, const NameMark &c, Scene &)
{
	const std::string name = ShortText(c.name, 40);
	if (name.empty()) return No("Give it a name.");
	auto now = std::make_shared<Harbours>(*this->harbours);
	for (auto &[id, y] : now->yards) if (y.name == name) return No("This name is used already.");
	for (auto &[id, b] : now->buoys) if (b.name == name) return No("This name is used already.");
	if (auto b = now->buoys.find(c.id); b != now->buoys.end()) b->second.name = name; // Buoys belong to nobody.
	else if (auto y = now->yards.find(c.id); y != now->yards.end() && y->second.company == company) y->second.name = name;
	else return No("This is not yours.");
	this->SetHarbours(now);
	return {true, "", 0, c.id};
}
Answer Ships::ToDepot(uint8_t company, uint32_t unit, bool stay, Scene &scene) { return this->Run(company, SendToDepot{unit, stay}, scene); }

Answer Ships::Do(uint8_t company, const ShipCommand &command, Scene &scene)
{
	if (!scene.economy.companies.contains(company)) return No("This company no longer exists.");
	this->Heed(scene.economy);
	if (this->seen != scene.stations.Plan()) this->Watch(scene);
	return std::visit([&](const auto &one) {
		if constexpr (requires { this->Shared(company, one, scene); }) return this->Shared(company, one, scene);
		else return this->Run(company, one, scene);
	}, command);
}

std::string Ships::BadSwap(uint16_t from, uint16_t to) const
{
	if (from >= ShipModels().size() || to >= ShipModels().size()) return "This model does not exist.";
	const ShipModel &a = ShipModels()[from], &b = ShipModels()[to];
	return a.load != b.load ? "The new model must carry the same." : "";
}

Dispatch::Mark Ships::MarkOf(OrderKind kind, uint32_t id) const
{
	if (kind == OrderKind::Waypoint) if (auto b = this->harbours->buoys.find(id); b != this->harbours->buoys.end()) return {true, 0, b->second.name};
	if (kind == OrderKind::Depot) if (auto y = this->harbours->yards.find(id); y != this->harbours->yards.end()) return {true, y->second.company, y->second.name};
	return {};
}
Vec3 Ships::PlaceOf(const Unit &unit) const
{
	const Ship &s = static_cast<const Ship &>(unit);
	if (this->Afloat(s)) return {s.p.x, s.p.y, 0};
	auto y = this->harbours->yards.find(s.depot);
	return y == this->harbours->yards.end() ? Vec3{} : Vec3{y->second.p.x, y->second.p.y, y->second.z};
}

void Ships::Merged(uint8_t from, uint8_t to)
{
	this->ListsMerged(from, to);
	auto now = std::make_shared<Harbours>(*this->harbours);
	for (auto &[id, y] : now->yards) if (y.company == from) y.company = to;
	this->SetHarbours(now);
}
void Ships::Closed(uint8_t company, Scene &scene)
{
	std::vector<uint32_t> gone;
	for (auto &[id, s] : this->ships) if (s.company == company) gone.push_back(id);
	for (uint32_t id : gone) this->Remove(id, scene);
	this->ListsClosed(company);
	auto now = std::make_shared<Harbours>(*this->harbours);
	std::erase_if(now->yards, [&](auto &y) { return y.second.company == company; });
	this->SetHarbours(now);
}

/* ---------------------------------------------------------------- Asking */

std::string Ships::StatusOf(const Ship &s, const Scene &scene) const
{
	const std::string goal = this->GoalText(s, scene);
	if (s.state == TrainState::Broken) return "Broken down.";
	if (s.state == TrainState::AtStation) return this->AtStopText(s, scene);
	if (s.state == TrainState::InDepot) {
		if (s.stopped) return "Stopped in a shipyard.";
		if (s.timer > 0) return "Being serviced.";
	}
	if (s.stopped) return s.speed > 0 ? "Stopping." : "Stopped.";
	if (s.phase == Ship::Phase::Mooring) return "Mooring at " + goal + ".";
	if (s.phase == Ship::Phase::Leaving) return "Leaving the quay.";
	if (s.trouble == Unit::Trouble::NoWay) {
		/* The most common reason, so that the player knows what to do. */
		if (const Order *o = this->OrderOf(s); o && !s.to_depot) if (std::string why = this->NoPort(s, {*o}, scene, false); !why.empty()) return why;
		return "No way by water to " + goal + ".";
	}
	if (s.trouble == Unit::Trouble::NoOrders) return "No orders.";
	if (s.trouble == Unit::Trouble::Endless) return "Its orders never arrive anywhere.";
	if (s.state == TrainState::InDepot) return "Waiting until the water before the shipyard is free.";
	if (s.queued >= 0 && !s.berth) {
		int before = 0;
		for (auto &[id, o] : this->ships) if (id != s.id && o.queued >= 0 && !o.berth && (o.queued < s.queued || (o.queued == s.queued && id < s.id))) if (const Order *a = this->OrderOf(o), *b = this->OrderOf(s); a && b && a->target == b->target) before++;
		const Ship *o = this->Keeper(s, scene);
		return (before ? Text("Waits at anchor for a free dock, %d before it.", before) : std::string("Waits at anchor for a free dock.")) + (o ? " " + o->name + " lies there until it is full." : "");
	}
	if (s.door_since >= 0) return "Waits at anchor before a full canal.";
	if (this->NarrowOf(s) && s.speed < 0.3 && !s.gates.empty() && !s.gates.front().taken && s.follow > s.along + 5) return s.gates.front().lock ? "Waits for its turn at a lock." : "Waits for its turn where canals meet.";
	if (this->NarrowOf(s) && !s.gates.empty() && s.gates.front().lock && std::abs(s.gates.front().at - s.along) < 0.2) return "In a lock.";
	if (s.speed < 0.3 && !s.stopped && this->Leaves(s, scene, false) < 3) return "Waits for a bridge to open.";
	if (s.waiting >= 0 && scene.economy.clock.tick - s.waiting > 60) return "Gives way to another ship.";
	return Text("On the way to %s, %d km/h.", goal.c_str(), int(std::lround(s.speed * 3.6)));
}

Facts Ships::FactsOf(uint8_t company, int32_t day) const
{
	Facts f;
	bool first = true;
	for (auto &[id, s] : this->ships) {
		if (s.company != company) continue;
		f.vehicles++;
		const int64_t before = s.earned_before - s.cost_before;
		f.earning += s.whole_year && before > 0;
		f.losing += s.losing;
		f.property += WorthOf(s, day);
		if (day - s.built >= 730) { f.old_vehicles++; if (first || before < f.worst) f.worst = before; first = false; }
	}
	for (auto &[id, y] : this->harbours->yards) if (y.company == company) f.property += SHIPYARD_PRICE / 2;
	return f;
}

/* ---------------------------------------------------------------- Saving */

uint64_t Ships::Digest() const { Hasher h; h(*this); return h.hash; }
std::shared_ptr<const Ships> Ships::Copy() const
{
	auto to = std::make_shared<Ships>(0);
	to->ships = this->ships; to->lists = this->lists; to->groups = this->groups; to->swaps = this->swaps; to->habits = this->habits; to->offers = this->offers;
	to->random = this->random; to->harbours = this->harbours; to->most_ships = this->most_ships;
	to->next = this->next; to->year = this->year; to->model_year = this->model_year;
	return to;
}
std::vector<uint8_t> Ships::Save() const { Saver s; s(*this); return Sealed(std::move(s)); }

bool Ships::Healthy() const
{
	if (!this->harbours) return false;
	auto fine = [](Vec2 p) { return std::isfinite(p.x) && std::isfinite(p.y) && std::abs(p.x) < 1e6 && std::abs(p.y) < 1e6; };
	for (auto &[id, y] : this->harbours->yards) if (y.id != id || !fine(y.p) || !fine(y.out)) return false;
	for (auto &[id, b] : this->harbours->buoys) if (b.id != id || !fine(b.p)) return false;
	for (auto &[id, x] : this->lists) if (x.id != id) return false;
	for (auto &[id, s] : this->ships) {
		if (s.id != id || s.model >= ShipModels().size() || !this->lists.contains(s.list) || !fine(s.p) || !fine(s.dir) || std::abs(s.dir.Length() - 1) > 0.01) return false;
		for (Vec2 p : s.way) if (!fine(p)) return false;
		for (const Ship::Narrow &n : s.narrows) for (double v : {n.from, n.a, n.b, n.to}) if (!std::isfinite(v) || std::abs(v) > 1e7) return false;
		for (const Passage &g : s.gates) if (!std::isfinite(g.at) || std::abs(g.at) > 1e7) return false;
		for (double v : {s.along, s.aside, s.lean, s.limit, s.speed, s.slot, s.follow / 1e3}) if (!std::isfinite(v) || std::abs(v) > 1e7) return false;
		if ((s.aim != Ship::Aim::None && s.phase == Ship::Phase::Sailing && s.way.empty()) || (s.state == TrainState::InDepot && !this->harbours->yards.contains(s.depot))) return false;
		if ((s.state == TrainState::AtStation) != (s.phase == Ship::Phase::Moored)) return false;
		if (const int n = int(rv::ItemOf(this->lists, s.list).orders.size()); s.order < 0 || (n ? s.order >= n : s.order != 0)) return false;
	}
	return true;
}

bool Ships::Restore(const std::vector<uint8_t> &bytes, ChartPtr water)
{
	std::vector<uint8_t> inside;
	if (!Unseal(bytes, inside)) return false;
	Ships copy(0);
	Loader l(inside);
	l(copy);
	if (!l.Good() || !l.AtEnd() || !copy.Loaded(std::move(water))) return false;
	*this = std::move(copy);
	return true;
}

} // namespace rv
