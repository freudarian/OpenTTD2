// Riverfold: vehicles of all four kinds in one way.
#include "rv/safe.h"
#include "garage.h"
#include <algorithm>

namespace rvui {

using namespace rv;

size_t ModelsOf(Kind kind) { return kind == Kind::Train ? TrainModels().size() : kind == Kind::Road ? RoadModels().size() : kind == Kind::Ship ? ShipModels().size() : kind == Kind::Plane ? PlaneModels().size() : 0; }

template <class M> static Model Common(const M &m)
{
	Model o;
	o.name = m.name; o.about = m.about; o.from = m.from; o.until = m.until; o.life = m.life; o.price = m.price; o.running = m.running;
	o.kmh = m.kmh; o.length = m.length; o.reliability = m.reliability; o.load = m.load; o.room = m.room; o.looks = m.looks;
	return o;
}
Model ModelOf(Kind kind, uint16_t n)
{
	Model o;
	if (n >= ModelsOf(kind)) return o;
	if (kind == Kind::Train) {
		const TrainModel &m = TrainModels()[n];
		o = Common(m);
		o.leads = m.engine; o.power = m.power; o.pull = m.pull; o.tonnes = m.tonnes; o.partner = m.partner; o.needs = m.needs;
		o.what = m.engine ? "engine" : "wagon";
		const Rail like = SpecOf(m.needs).like;
		o.icon = !m.engine ? (m.load == Cargo::People ? "Coach" : "Wagon") : like == Rail::Monorail ? "MonorailTrain" : like == Rail::Maglev ? "MaglevTrain" : like == Rail::Electric ? "Electric" : m.from < 1935 ? "Train" : "Diesel";
	} else if (kind == Kind::Road) {
		const RoadModel &m = RoadModels()[n];
		o = Common(m);
		o.tram = m.tram; o.cab = !m.tram || m.cab; o.power = m.power; o.tonnes = (m.kilograms + 500) / 1000;
		o.what = m.tram ? "tram" : m.load == Cargo::People ? "bus" : "truck";
		o.icon = m.tram ? "Tram" : m.load == Cargo::People ? "Bus" : "Truck";
	} else if (kind == Kind::Ship) {
		const ShipModel &m = ShipModels()[n];
		o = Common(m);
		o.what = m.type; o.icon = "Ship";
	} else {
		const PlaneModel &m = PlaneModels()[n];
		o = Common(m);
		o.what = m.type; o.mail = m.mail; o.runway = m.runway; o.range = m.range;
		o.icon = m.Rises() ? "Helicopter" : "Aircraft";
	}
	return o;
}

const Dispatch &AllOf(const World &w, Kind kind)
{
	switch (kind) {
		case Kind::Road: return *w.Roads();
		case Kind::Ship: return *w.Fleet();
		case Kind::Plane: return *w.Air();
		default: return *w.Rail();
	}
}
template <class M> static const Unit *In(const M &all, uint32_t id) { auto i = all.find(id); return i == all.end() ? nullptr : &i->second; }
const Unit *Find(const World &w, Kind kind, uint32_t id)
{
	switch (kind) {
		case Kind::Train: return In(w.Rail()->trains, id);
		case Kind::Road: return In(w.Roads()->vehicles, id);
		case Kind::Ship: return In(w.Fleet()->ships, id);
		case Kind::Plane: return In(w.Air()->planes, id);
		default: return nullptr;
	}
}
void Each(const World &w, Kind kind, uint8_t company, const rv::SafeFunction<void(Kind, const Unit &)> &visit)
{
	auto go = [&](Kind k, const auto &all) { if (kind == Kind::All || kind == k) for (auto &[id, u] : all) if (u.company == company) visit(k, u); };
	go(Kind::Train, w.Rail()->trains); go(Kind::Road, w.Roads()->vehicles); go(Kind::Ship, w.Fleet()->ships); go(Kind::Plane, w.Air()->planes);
}

static const RealTrain &T(const Unit &u) { return static_cast<const RealTrain &>(u); }
static const RoadVehicle &R(const Unit &u) { return static_cast<const RoadVehicle &>(u); }
static const Ship &S(const Unit &u) { return static_cast<const Ship &>(u); }
static const Plane &P(const Unit &u) { return static_cast<const Plane &>(u); }

/** Why it carries something round and round: no industry on its line has room for that. */
std::string NoRoom(const World &w, Kind kind, const Unit &u, uint32_t *where)
{
	const auto l = AllOf(w, kind).lists.find(u.list);
	if (l == AllOf(w, kind).lists.end()) return "";
	std::set<std::pair<Cargo, uint32_t>> aboard; // And where it was loaded.
	for (const Hold &h : u.holds) for (const Packet &p : h.load.packets) if (p.kind != Cargo::People && p.kind != Cargo::Mail) aboard.insert({p.kind, p.station});
	std::string out;
	for (const auto &[cargo, from] : aboard) for (const Order &o : l->second.orders) if (o.kind == OrderKind::Station && o.target != from) if (const auto s = w.Stops()->all.find(o.target); s != w.Stops()->all.end()) {
		if (s->second.town_takes >> int(cargo) & 1) return "";
		for (uint32_t id : s->second.industries) if (const auto i = w.Money()->industries.find(id); i != w.Money()->industries.end() && i->second.state != WorkState::Building) if (const int k = SlotsOf(i->second.kind).In(cargo); k >= 0) {
			if (i->second.in[size_t(k)] < MostIn(i->second.kind, k)) return "";
			out = i->second.name + " has no room for more " + SpecOf(cargo).name + ". " + w.Money()->StatusOf(i->second);
			if (where) *where = o.target;
		}
	}
	return out;
}

std::string StatusOf(const Eyes &eyes, Kind kind, const Unit &u)
{
	const World &w = eyes.world;
	return kind == Kind::Train ? w.Rail()->StatusOf(T(u), eyes.scene) : kind == Kind::Road ? w.Roads()->StatusOf(R(u), eyes.scene) : kind == Kind::Ship ? w.Fleet()->StatusOf(S(u), eyes.scene) : w.Air()->StatusOf(P(u), eyes.scene);
}
int32_t BuiltOf(Kind kind, const Unit &u)
{
	if (kind != Kind::Train) return kind == Kind::Road ? R(u).built : kind == Kind::Ship ? S(u).built : P(u).built;
	int32_t engine = 1 << 30, any = 1 << 30;
	for (const RailCar &c : T(u).cars) { any = std::min(any, c.built); if (TrainModels()[c.model].engine) engine = std::min(engine, c.built); }
	return engine < 1 << 30 ? engine : any;
}
int32_t LifeOf(Kind kind, const Unit &u)
{
	int32_t life = 99;
	for (uint16_t m : ModelsIn(kind, u)) if (const Model o = ModelOf(kind, m); o.leads) life = std::min(life, o.life);
	return life;
}
int64_t ValueOf(const World &w, Kind kind, const Unit &u) { return kind == Kind::Train ? w.Rail()->ValueOf(T(u)) : kind == Kind::Road ? w.Roads()->ValueOf(R(u)) : kind == Kind::Ship ? w.Fleet()->ValueOf(S(u)) : w.Air()->ValueOf(P(u)); }
Vec2 PlaceOf(const World &w, Kind kind, const Unit &u) { return kind == Kind::Train ? w.Rail()->HeadOf(T(u)).XY() : kind == Kind::Road ? w.Roads()->HeadOf(R(u)).XY() : kind == Kind::Ship ? S(u).p : P(u).p; }
std::vector<uint16_t> ModelsIn(Kind kind, const Unit &u)
{
	std::vector<uint16_t> out;
	if (kind == Kind::Train) for (const RailCar &c : T(u).cars) out.push_back(c.model);
	else out.push_back(kind == Kind::Road ? R(u).model : kind == Kind::Ship ? S(u).model : P(u).model);
	return out;
}
const char *IconOf(Kind kind, const Unit &u)
{
	const char *icon = "";
	if (kind != Kind::Train) return ModelOf(kind, ModelsIn(kind, u)[0]).icon;
	for (const RailCar &c : T(u).cars) { icon = ModelOf(kind, c.model).icon; if (TrainModels()[c.model].engine) break; }
	return *icon ? icon : "Train";
}
Cargo KindOf(const Unit &u)
{
	Cargo best = NOTHING;
	int32_t most = 0;
	for (const Hold &h : u.holds) { int32_t room = 0; for (const Hold &o : u.holds) if (o.kind == h.kind) room += o.room; if (room > most) { most = room; best = h.kind; } }
	return best;
}

int32_t RoomOf(Kind kind, uint16_t n, Cargo cargo)
{
	if (n >= ModelsOf(kind) || !ModelOf(kind, n).Takes(cargo)) return 0;
	return kind == Kind::Train ? RoomFor(TrainModels()[n], cargo) : kind == Kind::Road ? RoomFor(RoadModels()[n], cargo) : kind == Kind::Ship ? RoomFor(ShipModels()[n], cargo) : RoomFor(PlaneModels()[n], cargo);
}
int64_t RenewCost(const World &w, Kind kind, const Unit &u)
{
	const Economy &e = *w.Money();
	const Dispatch &all = AllOf(w, kind);
	const int32_t day = e.clock.day;
	int64_t cost = 0;
	bool any = false;
	const std::vector<uint16_t> models = ModelsIn(kind, u);
	for (size_t i = 0; i < models.size(); i++) {
		const rv::Swap *rule = all.RuleOf(u.company, u.group, models[i]);
		const int32_t built = kind == Kind::Train ? T(u).cars[i].built : BuiltOf(kind, u);
		if (!rule && built == day) continue;
		if (!all.Sells(u.company, rule ? rule->to : models[i], e.Today().year)) continue;
		cost += e.Cost(ModelOf(kind, rule ? rule->to : models[i]).price, Setting::BuildingCosts);
		if (kind == Kind::Train) { RealTrain one; one.day = day; one.cars = {T(u).cars[i]}; cost -= w.Rail()->ValueOf(one); }
		any = true;
	}
	if (any && kind != Kind::Train) cost -= ValueOf(w, kind, u);
	return any ? std::max<int64_t>(cost, 1) : 0;
}

const char *Word(Kind kind, bool many)
{
	static const char *const ONE[] = {"vehicle", "train", "road vehicle", "ship", "aircraft"}, *const MANY[] = {"vehicles", "trains", "road vehicles", "ships", "aircraft"};
	const size_t k = size_t(kind) < 5 ? size_t(kind) : 0;
	return (many ? MANY : ONE)[k];
}
const char *ShedWord(Kind kind) { return kind == Kind::Ship ? "shipyard" : kind == Kind::Plane ? "hangar" : "depot"; }

std::vector<Shed> ShedsOf(const World &w, Kind kind, uint8_t company)
{
	std::vector<Shed> out;
	auto want = [&](Kind k) { return kind == Kind::All || kind == k; };
	if (want(Kind::Train)) for (auto &[id, d] : w.Rail()->Plan()->depots) if (d.company == company) out.push_back({id, Kind::Train, d.company, d.name, d.p.XY(), false});
	if (want(Kind::Road)) for (auto &[id, y] : w.Roads()->Plan()->yards) if (y.company == company) out.push_back({id, Kind::Road, y.company, y.name, y.p.XY(), y.tram});
	if (want(Kind::Ship)) for (auto &[id, y] : w.Fleet()->Harbour()->yards) if (y.company == company) out.push_back({id, Kind::Ship, y.company, y.name, y.p, false});
	if (want(Kind::Plane)) {
		const LayoutPtr plan = w.Stops()->Plan();
		for (auto &[id, s] : plan->slabs) {
			auto o = plan->owners.find(s.station);
			if (!s.field.size || !s.field.hangars || o == plan->owners.end() || o->second != company) continue;
			auto t = w.Stops()->all.find(s.station);
			/* Its own building, not the middle of the runway: there a click opens it. */
			Vec2 door = s.At(s.Length() / 2).XY();
			if (const FieldPtr plan_of = PlanOf(s); plan_of && !plan_of->slots.empty()) door = plan_of->links[plan_of->slots[0]].line.back();
			out.push_back({id, Kind::Plane, company, (t == w.Stops()->all.end() ? std::string("Airport") : t->second.name) + ", hangar", door, false});
		}
	}
	return out;
}
std::string GroupName(const World &w, Kind kind, uint32_t group) { auto &g = AllOf(w, kind).groups; auto i = g.find(group); return i == g.end() ? "" : i->second.name; }
bool Within(const Dispatch &all, uint32_t group, uint32_t in)
{
	for (int k = 0; k < 64 && group; k++) { if (group == in) return true; auto g = all.groups.find(group); group = g == all.groups.end() ? 0 : g->second.parent; }
	return in == 0;
}
std::string Natural(const std::string &name)
{
	std::string out;
	out.reserve(name.size() + 8);
	for (size_t i = 0; i < name.size();) {
		if (name[i] < '0' || name[i] > '9') { const char c = name[i++]; out += c >= 'A' && c <= 'Z' ? char(c + 32) : c; continue; }
		size_t end = i;
		while (end < name.size() && name[end] >= '0' && name[end] <= '9') end++;
		if (end - i < 8) out.append(8 - (end - i), '0');
		out.append(name, i, end - i);
		i = end;
	}
	return out;
}
Ask About(const Ask &from, Window window, Kind kind, uint32_t id) { Ask a; a.window = window; a.company = from.company; a.player = from.player; a.count = from.count; a.eye = from.eye; a.host = from.host; a.taste = from.taste; a.kind = uint8_t(kind); a.about = id; return a; }

} // namespace rvui
