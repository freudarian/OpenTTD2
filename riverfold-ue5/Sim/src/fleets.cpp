// Riverfold: what the player does with aircraft, their age and service, and saving. How they move: planes.cpp and flights.cpp.
#include "rv/planes.h"
#include "rv/tuning.h"
#include "rv/safe.h"
#include <algorithm>
#include <cstdio>

namespace rv {

using namespace tune;
using Phase = Plane::Phase;

template <class... T> static std::string Text(const char *format, T... values) { char out[256]; std::snprintf(out, sizeof out, format, values...); return out; }
static Answer No(const std::string &why) { return {false, why, 0, 0}; }

Planes::Planes(uint64_t seed) { this->random.state = seed; this->next = 3u << 28; }

/* ---------------------------------------------------------------- Age, service, replacement */

static int64_t WorthOf(const Plane &v, int32_t day)
{
	const int64_t whole = (v.Model().life + 3) * 365ll, left = std::max<int64_t>(whole - (day - v.built), 0);
	return MulDiv(v.value, left, whole);
}
int64_t Planes::ValueOf(const Plane &v) const { return WorthOf(v, v.day); }
int32_t Planes::BestOf(const Unit &unit, int32_t year, int32_t day) const { const Plane &v = static_cast<const Plane &>(unit); return AllowedReliability(v.Model(), year, (day - v.built) / 365); }

void Planes::Refresh(Plane &v) const { v.kmh = WorldSpeed(v.Model().kmh, this->divide); }
/** How fast they go in the world is a setting. Lines and ratings count with that speed too. */
void Planes::Pace(Scene &scene)
{
	const int32_t now = scene.economy.settings[Setting::AirPace];
	if (now == this->divide) return;
	this->divide = now;
	for (auto &[id, s] : this->planes) this->Refresh(s);
	for (auto &[id, l] : this->lists) this->SyncLine(id, scene);
}

void Planes::Fit(Plane &v, Scene &scene)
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

void Planes::Day(Plane &v, Scene &scene)
{
	Economy &e = scene.economy;
	const int32_t day = e.clock.day;
	v.day = day;
	const PlaneModel &m = v.Model();
	if (day - v.built == m.life * 365) this->Tell(v, NewsKind::TrainOld, 1, v.name + " is getting old. It will break down more and more.", scene);
	if (v.state == TrainState::InDepot && v.stopped) return;
	const int64_t cost = v.running.Run(e.Cost(m.running, Setting::RunningCosts), DAY_TICKS);
	e.Post(v.company, Row::RunAircraft, -cost, {Reason::Type::Vehicle, v.id});
	v.cost += cost;
	/* A defect: it doesn't fall, but it flies on slowly. */
	if (this->Wear(v, v.phase == Phase::Flying && !v.over, this->random, scene)) { v.limp = LIMP_TICKS; v.breakdowns++; }
}

std::string Planes::Replace(Plane &v, Scene &scene, bool now)
{
	Economy &e = scene.economy;
	const int32_t year = e.Today().year, day = e.clock.day;
	const Habits habit = this->habits.contains(v.company) ? rv::ItemOf(this->habits, v.company) : Habits{};
	const bool old = now || habit.Old(day - v.built, v.Model().life);
	Swap *rule = this->RuleFor(v, v.model, old);
	if (!rule && !now && !(habit.renew && old)) return "";
	if (!rule && now && v.built == day) return v.name + " is new already.";
	const uint16_t to = rule ? rule->to : v.model;
	const PlaneModel &n = PlaneModels()[to];
	auto tell = [&](const std::string &text) {
		if (now) return text;
		int32_t &told = rule ? rule->told : v.told_day;
		if (day - told < 365) return text;
		told = day;
		this->Tell(v, NewsKind::TrainReplace, 1, text, scene);
		return text;
	};
	if (!this->Sells(v.company, to, year)) return tell("The " + this->ModelName(v.company, to) + " is not for sale any more, so the old ones go on.");
	/* Never one that could not land where its orders go. */
	if (auto list = this->lists.find(v.list); to != v.model && list != this->lists.end()) for (const Warning &w : this->WarningsOf(n, list->second.orders, scene)) if (w.refuse) return tell(w.text + " The old ones go on.");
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

void Planes::Remove(uint32_t id, Scene &scene)
{
	auto v = this->planes.find(id);
	if (v == this->planes.end()) return;
	scene.stations.Vanish(v->second.caller, v->second.holds, scene.economy);
	std::erase(this->aloft, &v->second);
	const uint32_t list = v->second.list;
	this->planes.erase(v);
	this->SyncLine(list, scene);
	this->Clean();
}

Answer Planes::Buy(uint8_t company, uint32_t field, uint16_t model, Cargo kind, Scene &scene)
{
	const Base *b = this->BaseOf(field);
	if (!b) return No("This airport no longer exists.");
	if (b->company != company) return No("This airport belongs to another company.");
	if (!b->plan || !b->plan->field.hangars) return No("This airport has no hangar. Aircraft are bought in a hangar.");
	if (model >= PlaneModels().size()) return No("This model does not exist.");
	const PlaneModel &m = PlaneModels()[model];
	if (!this->Sells(company, model, scene.economy.Today().year)) return No("The " + this->ModelName(company, model) + " is not for sale now.");
	if (kind != NOTHING && !m.Takes(kind)) return No(std::string("The ") + m.name + " cannot carry " + SpecOf(kind).name + ".");
	if (!m.Rises() && !b->plan->field.runways) return No("Only helicopters can use this field.");
	if (!Fits(b->plan->spec, m.span / 10.0, m.length / 10.0)) return No(std::string("The ") + m.name + " is too large for the stands of this airport.");
	int32_t count = 0;
	for (auto &[id, v] : this->planes) count += v.company == company;
	if (count >= scene.economy.settings[Setting::MostAircraft]) return No("You have " + std::to_string(count) + " aircraft. More are not allowed in this game.");
	const int64_t cost = scene.economy.Cost(m.price, Setting::BuildingCosts);
	if (std::string why = scene.economy.CannotPay(company, cost); !why.empty()) return No(why);
	Plane v;
	v.id = this->next++; v.company = company; v.name = this->NewName(company); v.depot = field;
	v.model = model; v.built = v.day = v.serviced = scene.economy.clock.day; v.value = cost; v.kind = kind == NOTHING ? m.load : kind;
	v.list = this->NewList(company, {});
	v.reliability = AllowedReliability(m, scene.economy.Today().year, 0);
	const uint32_t id = v.id;
	this->planes[id] = std::move(v);
	scene.economy.Post(company, Row::NewVehicles, -cost, {Reason::Type::Vehicle, id});
	this->Fit(rv::ItemOf(this->planes, id), scene);
	return {true, "", cost, id};
}

template <> Answer Planes::Run(uint8_t company, const BuyPlane &c, Scene &scene) { return this->Buy(company, c.field, c.model, c.kind, scene); }
template <> Answer Planes::Run(uint8_t company, const SellPlane &c, Scene &scene)
{
	Answer a;
	const Plane *v = static_cast<Plane *>(this->InShed(company, c.plane, a));
	if (!v) return a;
	const int64_t back = WorthOf(*v, scene.economy.clock.day);
	scene.economy.Post(company, Row::SoldVehicles, back, {Reason::Type::Vehicle, c.plane});
	this->Remove(c.plane, scene);
	return {true, "", -back, c.plane};
}
template <> Answer Planes::Run(uint8_t company, const CopyPlane &c, Scene &scene)
{
	Answer a;
	if (!this->Mine(company, c.plane, a)) return a;
	{ const Plane &old = rv::ItemOf(this->planes, c.plane); a = this->Buy(company, c.field ? c.field : this->BaseOf(old.depot) ? old.depot : this->HangarFor(old), old.model, old.kind, scene); }
	if (!a.ok) return a;
	Plane &n = rv::ItemOf(this->planes, a.id);
	const Plane &old = rv::ItemOf(this->planes, c.plane);
	n.group = old.group; n.service_days = old.service_days;
	const uint32_t empty = n.list;
	if (c.share) n.list = old.list; else rv::ItemOf(this->lists, n.list).orders = rv::ItemOf(this->lists, old.list).orders;
	this->Fit(n, scene);
	if (c.share) { this->Clean(); scene.stations.DropLine(empty); }
	return a;
}
bool Planes::ChangeFor(Plane &v, Cargo kind, Scene &scene, Answer &a, bool stop)
{
	const PlaneModel &m = v.Model();
	if (!m.Takes(kind)) { a = No(std::string("The ") + m.name + " cannot carry " + (kind == NOTHING ? "this" : SpecOf(kind).name) + "."); return false; }
	a = {true, "", 0, v.id};
	if (v.kind == kind) return true;
	const int64_t cost = scene.economy.Cost(m.price / (stop ? REFIT_STOP : REFIT_PLANE), Setting::BuildingCosts);
	if (std::string why = scene.economy.CannotPay(v.company, cost); !why.empty()) { a = No(why); return false; }
	scene.economy.Post(v.company, Row::NewVehicles, -cost, {Reason::Type::Vehicle, v.id});
	v.kind = kind; a.cost = cost;
	this->Fit(v, scene);
	return true;
}
template <> Answer Planes::Run(uint8_t company, const RefitPlane &c, Scene &scene)
{
	Answer a;
	if (Unit *v = this->InShed(company, c.plane, a)) this->ChangeFor(static_cast<Plane &>(*v), c.kind, scene, a);
	return a;
}
template <> Answer Planes::Run(uint8_t company, const SendToDepot &c, Scene &)
{
	Answer a;
	Unit *u = this->Mine(company, c.train, a);
	if (!u) return a;
	Plane &s = static_cast<Plane &>(*u);
	if (s.state == TrainState::InDepot) return No(s.name + " is in a hangar already.");
	if (s.to_depot && s.stay == c.stay) { s.to_depot = s.stay = false; this->Forget(s); return {true, "", 0, s.id}; }
	if (!this->HangarFor(s)) return No(s.name + " finds no hangar that is open and large enough.");
	s.to_depot = true; s.stay = c.stay;
	this->Forget(s);
	return {true, "", 0, s.id};
}
template <> Answer Planes::Run(uint8_t company, const CloseAirport &c, Scene &)
{
	const Base *b = this->BaseOf(c.field);
	if (!b || !b->plan) return No("This airport no longer exists.");
	if (b->company != company) return No("This airport belongs to another company.");
	if (this->closed.contains(c.field) == c.closed) return No(c.closed ? "It is closed already." : "It is open already.");
	if (c.closed) this->closed[c.field] = 1; else this->closed.erase(c.field);
	/* Those who were coming look for something else, but whoever is above the runway comes down. */
	for (auto &[id, s] : this->planes) if ((s.goal == c.field || !s.goal) && (s.Aloft() || s.phase == Phase::Parked)) this->Forget(s);
	return {true, "", 0, c.field};
}
template <> Answer Planes::Run(uint8_t company, const PutPoint &c, Scene &scene)
{
	const Vec2 p{c.x / 1000.0, c.y / 1000.0};
	if (scene.place.map ? !scene.place.map->Inside(p.x, p.y) : p.Length() > 1e5) return No("This is outside the map.");
	int mine = 0;
	std::set<std::string> used;
	for (auto &[id, x] : this->points) {
		used.insert(x.name);
		if (x.company != company) continue;
		mine++;
		if ((x.At() - p).Length() < POINT_APART) return No("There is a point here already: " + x.name + ".");
	}
	if (mine >= POINTS_MOST) return No("You have " + std::to_string(POINTS_MOST) + " points, which is the most.");
	const TownSpot *town = nullptr;
	for (const TownSpot &t : scene.place.towns) if (!town || (t.centre - p).Length() < (town->centre - p).Length()) town = &t;
	const std::string name = town ? "Over " + town->name : "Sky point";
	AirPoint x;
	x.id = this->next++; x.company = company; x.x = c.x; x.y = c.y; x.name = name;
	for (int n = 2; used.contains(x.name); n++) x.name = name + " " + std::to_string(n);
	this->points[x.id] = x;
	return {true, "", 0, x.id};
}
template <> Answer Planes::Run(uint8_t company, const DropPoint &c, Scene &)
{
	auto p = this->points.find(c.point);
	if (p == this->points.end()) return No("This point no longer exists.");
	if (p->second.company != company) return No(p->second.name + " belongs to another company.");
	this->points.erase(p);
	for (auto &[id, s] : this->planes) if (s.via == c.point || s.phase == Phase::Parked) this->Forget(s);
	return {true, "", 0, c.point};
}
template <> Answer Planes::Run(uint8_t company, const NameMark &c, Scene &)
{
	const std::string name = ShortText(c.name, 40);
	if (name.empty()) return No("Give it a name.");
	auto p = this->points.find(c.id);
	if (p == this->points.end() || p->second.company != company) return No("This is not yours.");
	for (auto &[id, x] : this->points) if (id != c.id && x.name == name) return No("This name is used already.");
	p->second.name = name;
	return {true, "", 0, c.id};
}
Answer Planes::ToDepot(uint8_t company, uint32_t unit, bool stay, Scene &scene) { return this->Run(company, SendToDepot{unit, stay}, scene); }

Answer Planes::Do(uint8_t company, const PlaneCommand &command, Scene &scene)
{
	if (!scene.economy.companies.contains(company)) return No("This company no longer exists.");
	this->keeps = scene.economy.settings[Setting::OldModels];
	if (this->seen != scene.stations.Plan()) this->Watch(scene);
	this->Pace(scene);
	return std::visit([&](const auto &one) {
		if constexpr (requires { this->Shared(company, one, scene); }) return this->Shared(company, one, scene);
		else return this->Run(company, one, scene);
	}, command);
}

std::string Planes::BadSwap(uint16_t from, uint16_t to) const
{
	if (from >= PlaneModels().size() || to >= PlaneModels().size()) return "This model does not exist.";
	const PlaneModel &a = PlaneModels()[from], &b = PlaneModels()[to];
	return a.load != b.load ? "The new model must carry the same." : "";
}

Dispatch::Mark Planes::MarkOf(OrderKind kind, uint32_t id) const
{
	if (kind == OrderKind::Depot) if (const Base *b = this->BaseOf(id); b && b->plan && b->plan->field.hangars) return {true, b->company, "the hangar"};
	if (kind == OrderKind::Waypoint) if (auto p = this->points.find(id); p != this->points.end()) return {true, p->second.company, p->second.name};
	return {};
}
Vec3 Planes::PlaceOf(const Unit &unit) const
{
	const Plane &s = static_cast<const Plane &>(unit);
	if (s.state != TrainState::InDepot) return {s.p.x, s.p.y, s.z};
	const Base *b = this->BaseOf(s.depot);
	return b ? Vec3{b->middle.x, b->middle.y, b->z} : Vec3{};
}

/* ---------------------------------------------------------------- Range and runways */

std::vector<Planes::Warning> Planes::WarningsOf(const PlaneModel &m, const std::vector<Order> &orders, const Scene &scene) const
{
	std::vector<Warning> out;
	auto say = [&](bool refuse, const std::string &text) { for (const Warning &w : out) if (w.text == text) return; out.push_back({refuse, text}); };
	std::vector<const Base *> stops;
	std::vector<std::vector<Vec2>> over(1); // The points before each stop, and at last those behind all of them.
	std::vector<std::string> names;
	const Layout &layout = *scene.stations.Plan();
	auto name = [&](const Base &b) { auto s = scene.stations.all.find(b.station); return s == scene.stations.all.end() ? std::string("this place") : s->second.name; };
	auto good = [&](const Base &b) { return b.plan ? Fits(b.plan->spec, m.span / 10.0, m.length / 10.0) && (m.Rises() || b.plan->field.runways) : m.Rises(); };
	for (const Order &o : orders) {
		if (o.kind == OrderKind::Waypoint) if (auto p = this->points.find(o.target); p != this->points.end()) over.back().push_back(p->second.At());
		if (o.kind != OrderKind::Station && o.kind != OrderKind::Depot) continue;
		const Base *best = nullptr;
		bool any = false;
		for (auto &[id, b] : this->bases) {
			if (o.kind == OrderKind::Station ? b.station != o.target || !layout.owners.contains(o.target) : id != o.target) continue;
			any = true;
			if (good(b) && (!best || (b.plan && best->plan && b.plan->field.length > best->plan->field.length))) best = &b;
		}
		if (any && !best) {
			for (auto &[id, b] : this->bases) if (o.kind == OrderKind::Station ? b.station == o.target : id == o.target) { say(true, !b.plan || !b.plan->field.runways ? "Only helicopters can land at " + name(b) + "." : std::string("The ") + m.name + " is too large for the stands of " + name(b) + "."); break; }
			continue;
		}
		if (!best) continue;
		stops.push_back(best); over.emplace_back();
		if (!m.Rises() && best->plan->field.length < m.runway) say(false, Text("The runway of %s is %d m long, but the %s needs %d m. It can crash there.", name(*best).c_str(), int(best->plan->field.length), m.name, int(m.runway)));
	}
	if (scene.economy.settings[Setting::AirRange]) for (size_t i = 0; i < stops.size(); i++) {
		const Base &a = *stops[i], &b = *stops[(i + 1) % stops.size()];
		std::vector<Vec2> way = over[i + 1];
		if (i + 1 == stops.size()) way.insert(way.end(), over[0].begin(), over[0].end());
		if (stops.size() == 1 && way.empty()) break;
		double far = 0;
		Vec2 at = a.middle;
		for (Vec2 p : way) { far += (p - at).Length(); at = p; }
		far += (b.middle - at).Length();
		if (far > m.range) say(true, Text(way.empty() ? "%s and %s are %.1f km apart, and the %s flies %.1f km at most." : "From %s to %s it is %.1f km over the points, and the %s flies %.1f km at most.", name(a).c_str(), name(b).c_str(), far / 1000, m.name, m.range / 1000.0));
	}
	return out;
}
std::string Planes::Refuses(const Unit &unit, const std::vector<Order> &orders, const Scene &scene) const
{
	for (const Warning &w : this->WarningsOf(static_cast<const Plane &>(unit).Model(), orders, scene)) if (w.refuse) return w.text;
	return "";
}
void Planes::MoreOdd(const OrderList &list, std::vector<std::string> &out, const Scene &scene) const
{
	std::set<uint16_t> models;
	for (auto &[id, s] : this->planes) if (s.list == list.id && models.insert(s.model).second) for (const Warning &w : this->WarningsOf(s.Model(), list.orders, scene)) out.push_back(w.text);
	for (const Order &o : list.orders) if (o.kind == OrderKind::Station) for (auto &[id, b] : this->bases) if (b.station == o.target && this->closed.contains(id)) { out.push_back(rv::ItemOf(scene.stations.all, o.target).name + " is closed for landings."); break; }
}

void Planes::Closed(uint8_t company, Scene &scene)
{
	std::vector<uint32_t> gone;
	for (auto &[id, s] : this->planes) if (s.company == company) gone.push_back(id);
	for (uint32_t id : gone) this->Remove(id, scene);
	std::erase_if(this->points, [&](auto &p) { return p.second.company == company; });
	this->ListsClosed(company);
}

/* ---------------------------------------------------------------- Asking */

std::string Planes::StatusOf(const Plane &s, const Scene &scene) const
{
	const std::string goal = this->GoalText(s, scene);
	const int64_t waits = s.asked >= 0 ? scene.economy.clock.tick - s.asked : 0;
	if (s.state == TrainState::Crashed) return "Crashed.";
	if (s.state == TrainState::AtStation) return this->AtStopText(s, scene);
	if (s.state == TrainState::InDepot && s.stopped) return "Stopped in a hangar.";
	if (s.state == TrainState::InDepot && s.timer > 0) return "Being serviced.";
	if (s.phase == Phase::Parked && s.stopped) return "Stopped at a stand.";
	if (s.trouble == Unit::Trouble::NoWay) return s.Aloft() ? "Circles, because no airport in its orders is open and large enough." : "No airport in its orders is open, near enough and large enough.";
	if (s.trouble == Unit::Trouble::NoOrders) return s.Aloft() ? "Circles, because it has no orders." : "No orders.";
	if (s.trouble == Unit::Trouble::Endless) return "Its orders never arrive anywhere.";
	switch (s.phase) {
		case Phase::Parked: return waits > 60 ? "Waits until the lane behind it is free." : s.state == TrainState::InDepot ? "Leaves the hangar." : "Leaves the stand.";
		case Phase::Pushing: return "Is pushed back.";
		case Phase::Rolling: {
			const Base *b = this->BaseOf(s.field);
			if (!b || !b->plan || s.route.empty()) return "Rolls.";
			const FieldPlan::Way now = b->plan->links[size_t(s.route[size_t(s.leg)])].way;
			if (now == FieldPlan::Way::TakeOff || now == FieldPlan::Way::LineUp) return "Takes off for " + goal + ".";
			if (now == FieldPlan::Way::Run) return "Has landed.";
			if (waits > 60) return now == FieldPlan::Way::Hold ? "Waits before the runway." : "Waits for another aircraft on the lane.";
			return s.place >= 0 ? "Rolls to its place." : "Rolls to the runway.";
		}
		case Phase::Circling: {
			int before = 0;
			for (auto &[id, o] : this->planes) before += id != s.id && o.goal == s.goal && o.phase == Phase::Circling && o.queued < s.queued;
			return before ? Text("Circles above %s, %d before it.", goal.c_str(), before) : "Circles above " + goal + ".";
		}
		case Phase::Landing: case Phase::Sinking: return "Lands at " + goal + ".";
		case Phase::Rising: return "Takes off for " + goal + ".";
		default: break;
	}
	return Text(s.limp > 0 ? "On the way to %s, slowly because of a defect, %d km/h." : "On the way to %s, %d km/h.", goal.c_str(), int(std::lround(s.speed * 3.6)));
}

Planes::Report Planes::ReportOf(uint32_t field, const Scene &) const
{
	Report r;
	const Base *b = this->BaseOf(field);
	if (!b) return r;
	r.closed = this->closed.contains(field);
	r.stands = int(b->stands.size());
	const int hangars = b->plan ? b->plan->field.hangars : 0;
	int queue = 0; // For a stand, while all are in use.
	std::set<int> used;
	for (auto &[id, s] : this->planes) {
		if (s.state == TrainState::InDepot) { r.hangars += s.depot == field; continue; }
		if (s.goal == field && s.phase == Phase::Circling) { r.above++; queue += !this->ToHangar(s); }
		if (s.field != field) continue;
		if (s.place >= hangars) used.insert(s.place);
		if (s.phase == Phase::Pushing && s.from >= hangars) used.insert(s.from);
		if (s.phase == Phase::Rolling && s.place < 0) r.starting++;
		else if (s.phase == Phase::Rolling || s.phase == Phase::Pushing) r.rolling++;
	}
	r.used = int(used.size());
	if (auto x = this->busy.find(field); x != this->busy.end()) r.runway = x->second / 1000;
	bool wreck = false;
	for (const AirWreck &w : this->wrecks) wreck |= w.field == field;
	if (wreck) r.text = "A wreck is on the runway.";
	else if (r.closed) r.text = "Closed for landings.";
	else if (queue && r.used >= r.stands) r.text = Text(queue == 1 ? "Too few gates: %d aircraft circles above it." : "Too few gates: %d aircraft circle above it.", queue);
	else if (r.above > 1 || r.runway > 800 || r.starting > 3) r.text = "The runway is the narrowest part. A second one helps, if there is room.";
	else if (r.used >= r.stands) r.text = "All gates are in use.";
	else r.text = "There is room for more aircraft.";
	return r;
}

Facts Planes::FactsOf(uint8_t company, int32_t day) const
{
	Facts f;
	bool first = true;
	for (auto &[id, s] : this->planes) {
		if (s.company != company) continue;
		f.vehicles++;
		const int64_t before = s.earned_before - s.cost_before;
		f.earning += s.whole_year && before > 0;
		f.losing += s.whole_year && before < 0;
		f.property += WorthOf(s, day);
		if (day - s.built >= 730) { f.old_vehicles++; if (first || before < f.worst) f.worst = before; first = false; }
	}
	return f;
}

/* ---------------------------------------------------------------- Saving */

uint64_t Planes::Digest() const { Hasher h; h(*this); return h.hash; }
std::shared_ptr<const Planes> Planes::Copy() const
{
	auto to = std::make_shared<Planes>(0);
	to->planes = this->planes; to->wrecks = this->wrecks; to->closed = this->closed; to->friends = this->friends; to->points = this->points;
	to->lists = this->lists; to->groups = this->groups; to->swaps = this->swaps; to->habits = this->habits; to->offers = this->offers;
	to->random = this->random; to->next = this->next; to->year = this->year; to->model_year = this->model_year; to->busy = this->busy; to->divide = this->divide;
	return to;
}
std::vector<uint8_t> Planes::Save() const { Saver s; s(*this); return Sealed(std::move(s)); }

bool Planes::Healthy(const Layout &) const
{
	auto good = [](double v, double most) { return std::isfinite(v) && std::abs(v) < most; };
	auto fine = [&](Vec2 p) { return good(p.x, 1e6) && good(p.y, 1e6); };
	for (auto &[id, x] : this->lists) if (x.id != id) return false;
	for (auto &[id, p] : this->points) if (p.id != id) return false;
	for (const AirWreck &w : this->wrecks) if (w.model >= PlaneModels().size() || !fine({w.p.x, w.p.y})) return false;
	for (auto &[id, s] : this->planes) {
		if (s.id != id || s.model >= PlaneModels().size() || !this->lists.contains(s.list) || !fine(s.p) || !fine(s.dir) || std::abs(s.dir.Length() - 1) > 0.01) return false;
		for (double v : {s.z, s.on, s.along, s.speed, s.level, s.dodge_z, s.sink}) if (!good(v, 1e7)) return false;
		double sum = 0;
		for (const Arc &a : s.way.arcs) { if (!fine(a.start) || !fine(a.dir) || !good(a.curve, 1) || !good(a.length, 1e7) || a.length < 0) return false; sum += a.length; }
		if (std::abs(sum - s.way.length) > 1) return false;
		if (const int n = int(rv::ItemOf(this->lists, s.list).orders.size()); s.order < 0 || (n ? s.order >= n : s.order != 0)) return false;
		if (s.state == TrainState::InDepot) continue;
		if ((s.state == TrainState::AtStation && s.phase != Phase::Parked) || (s.phase == Phase::Circling && (s.way.arcs.empty() || s.way.length < 1))) return false;
		if (s.goal && !this->BaseOf(s.goal)) return false;
		/* Its place on the ground. */
		if (!s.field) { if (s.phase != Phase::Flying && s.phase != Phase::Circling) return false; continue; }
		const Base *b = this->BaseOf(s.field);
		if (!b) return false;
		const int slots = b->plan ? int(b->plan->slots.size()) : 1, links = b->plan ? int(b->plan->links.size()) : 0, runways = b->plan ? b->plan->field.runways : 0;
		if (s.place >= slots || s.from >= slots || s.behind >= links || s.strip < 0 || (s.strip && s.strip >= runways)) return false;
		for (int32_t l : s.route) if (l < 0 || l >= links) return false;
		if (s.leg < 0 || s.taken < 0 || s.taken > int(s.route.size()) || (s.leg && s.leg >= s.taken)) return false;
		if ((s.phase == Phase::Rolling || s.phase == Phase::Pushing) && (s.route.empty() || !s.taken)) return false;
		if (s.phase == Phase::Pushing && s.from < 0) return false;
		if ((s.phase == Phase::Parked || s.phase == Phase::Landing || s.phase == Phase::Sinking) && s.place < 0) return false;
		if (s.phase == Phase::Landing && s.way.arcs.empty()) return false;
	}
	return true;
}

bool Planes::Loaded(const LayoutPtr &layout)
{
	this->seen = layout;
	this->Survey(layout);
	for (auto &[id, s] : this->planes) if (s.model >= PlaneModels().size()) return false; else this->Refresh(s);
	return this->Healthy(*layout);
}

bool Planes::Restore(const std::vector<uint8_t> &bytes, const LayoutPtr &layout)
{
	std::vector<uint8_t> inside;
	if (!Unseal(bytes, inside)) return false;
	Planes copy(0);
	Loader l(inside);
	l(copy);
	if (!l.Good() || !l.AtEnd() || !copy.Loaded(layout)) return false;
	*this = std::move(copy);
	return true;
}

} // namespace rv
