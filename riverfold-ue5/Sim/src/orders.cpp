// Riverfold: orders and timetables, for vehicles of every kind.
#include "rv/dispatch.h"
#include "rv/tuning.h"
#include "rv/safe.h"
#include <algorithm>
#include <cstdio>

namespace rv {

using namespace tune;

template <class... T> static std::string Text(const char *format, T... values) { char out[256]; std::snprintf(out, sizeof out, format, values...); return out; }

/* ---------------------------------------------------------------- The list */

uint32_t Dispatch::NewList(uint8_t company, std::vector<Order> orders)
{
	OrderList l;
	l.id = this->next++; l.company = company; l.orders = std::move(orders);
	const uint32_t id = l.id;
	this->lists[id] = std::move(l);
	return id;
}

void Dispatch::Clean()
{
	std::map<uint32_t, int> used;
	this->Each([&](Unit &t) { used[t.list]++; });
	std::erase_if(this->lists, [&](auto &l) { return !used.contains(l.first); });
}

int Dispatch::StopOf(const OrderList &list, int order) const
{
	int n = 0;
	for (int i = 0; i < order; i++) n += list.orders[i].kind == OrderKind::Station && !list.orders[i].pass;
	return n;
}

/** Tells the stations which line this is, so that travellers know where it goes. */
void Dispatch::SyncLine(uint32_t list, Scene &scene, const Roll *roll)
{
	auto l = this->lists.find(list);
	int vehicles = 0, kmh = 9999;
	if (roll) { if (auto r = roll->lists.find(list); r != roll->lists.end()) { vehicles = r->second.vehicles; kmh = r->second.kmh; } }
	else this->Each([&](Unit &t) { if (t.list == list) { vehicles++; kmh = std::min(kmh, t.kmh); } });
	if (l == this->lists.end() || !vehicles) { scene.stations.DropLine(list); return; }
	std::vector<uint32_t> stops;
	for (const Order &o : l->second.orders) if (o.kind == OrderKind::Station && !o.pass) stops.push_back(o.target);
	scene.stations.SetLine(list, l->second.company, stops, vehicles, kmh);
}

void Dispatch::Opens(const Unit &unit, Scene &scene) const { if (!unit.stopped) scene.stations.Opens(unit.list, Stations::Kinds(unit.holds), unit.kmh, scene.economy); }

Dispatch::Roll Dispatch::Call(const Scene &scene) const
{
	Roll out;
	this->Each([&](const Unit &t) {
		Roll::List &l = out.lists[t.list];
		if (!l.first) l.first = &t;
		l.vehicles++; l.kmh = std::min(l.kmh, t.kmh);
		for (const Hold &h : t.holds) if (h.room > 0) l.carries |= 1ull << int(h.kind);
	});
	for (auto &[id, b] : scene.stations.Plan()->berths) out.kinds[b.station] |= uint8_t(1u << int(b.kind));
	return out;
}
void Dispatch::StationsJoined(const std::map<uint32_t, uint32_t> &moved)
{
	auto follow = [&](uint32_t &id) { if (const auto m = moved.find(id); m != moved.end()) id = m->second; };
	std::set<uint32_t> changed;
	for (auto &[id, l] : this->lists) for (Order &o : l.orders) if (o.kind == OrderKind::Station && moved.contains(o.target)) { follow(o.target); changed.insert(id); }
	this->Each([&](Unit &u) {
		follow(u.calls_at); follow(u.visited); follow(u.caller.station); follow(u.caller.last_station);
		for (Hold &h : u.holds) for (Packet &p : h.load.packets) { follow(p.goal); follow(p.station); }
		if (changed.contains(u.list)) this->Forget(u);
	});
}

void Dispatch::SyncAll(Scene &scene)
{
	const Roll roll = this->Call(scene);
	for (auto &[id, l] : this->lists) { this->SyncLine(id, scene, &roll); this->TellOrders(l, scene, &roll); }
}

bool Dispatch::Due(const Unit &t, const Economy &economy, int32_t times) const
{
	/* Without breakdowns a depot is only needed for something new. */
	if (economy.settings[Setting::Breakdowns] == 0 && !this->Stale(t, economy)) return false;
	int32_t days = DAYS_SERVICE;
	if (auto h = this->habits.find(t.company); h != this->habits.end()) days = h->second.service;
	if (t.service_days) days = t.service_days;
	return economy.clock.day - t.serviced >= int64_t(days) * times;
}

bool Dispatch::Decide(const Unit &t, int32_t &order, const Scene &scene, Unit::Trouble &trouble) const
{
	trouble = Unit::Trouble::NoOrders;
	auto l = this->lists.find(t.list);
	if (l == this->lists.end() || l->second.orders.empty()) return false;
	const std::vector<Order> &all = l->second.orders;
	const int n = int(all.size());
	if (order < 0 || order >= n) order = 0;
	bool asked = false;
	for (int k = 0; k < 2 * n + 2; k++) {
		const Order &o = all[order];
		const int32_t on = (order + 1) % n;
		switch (o.kind) {
			case OrderKind::If: {
				int64_t have = 0;
				const int32_t age = (scene.economy.clock.day - std::min(this->BuiltOf(t), scene.economy.clock.day)) / 365;
				bool yes = false;
				switch (o.ask) {
					case Ask::Full: have = Stations::FullOf(t.holds); break;
					case Ask::Reliability: have = t.reliability / 10000; break;
					case Ask::Speed: have = t.kmh; break;
					case Ask::Age: have = age; break;
					case Ask::YearsLeft: have = std::max(0, this->LifeOf(t) - age); break;
					case Ask::BestReliability: have = this->BestOf(t, scene.economy.Today().year, scene.economy.clock.day) / 10000; break;
					case Ask::ServiceDue: yes = this->Due(t, scene.economy) != o.less; break;
					default: yes = true; break;
				}
				if (o.ask <= Ask::YearsLeft || o.ask == Ask::BestReliability) yes = o.less ? have < o.value : have >= o.value;
				order = yes && o.jump >= 0 && o.jump < n ? o.jump : on;
				asked = true;
				continue;
			}
			case OrderKind::Station:
				if (scene.stations.all.contains(o.target)) return true;
				break;
			case OrderKind::Waypoint:
				if (this->MarkOf(o.kind, o.target).there) return true;
				break;
			case OrderKind::Depot:
				if (this->MarkOf(o.kind, o.target).there && !(o.only_due && !this->Due(t, scene.economy))) return true;
				break;
			default:
				if (!(o.only_due && !this->Due(t, scene.economy))) return true;
				break;
		}
		order = on;
	}
	if (asked) trouble = Unit::Trouble::Endless;
	return false;
}

const Order *Dispatch::OrderOf(const Unit &t) const
{
	auto l = this->lists.find(t.list);
	return l != this->lists.end() && t.order < int(l->second.orders.size()) ? &l->second.orders[t.order] : nullptr;
}
bool Dispatch::PlansDepot(const Unit &t) const
{
	if (auto l = this->lists.find(t.list); l != this->lists.end()) for (const Order &o : l->second.orders) if (o.kind == OrderKind::Depot || o.kind == OrderKind::NearestDepot) return true;
	return false;
}

void Dispatch::NextOrder(Unit &t)
{
	auto l = this->lists.find(t.list);
	const int n = l == this->lists.end() ? 0 : int(l->second.orders.size());
	t.order = n ? (t.order + 1) % n : 0;
	t.visited = 0;
}

std::vector<std::string> Dispatch::OddOf(const OrderList &list, const Scene &scene, const Roll *roll) const
{
	static_assert(int(StopKind::COUNT) <= 8);
	std::array<int8_t, size_t(StopKind::COUNT)> stops_at;
	stops_at.fill(-1); // Not asked yet.
	auto suits = [&](int kind) { int8_t &s = stops_at[size_t(kind)]; if (s < 0) s = this->Stops(StopKind(kind), list); return s > 0; };
	std::vector<std::string> out;
	int stops = 0;
	uint32_t before = 0, first = 0;
	bool any_question = false;
	for (const Order &o : list.orders) {
		any_question |= o.kind == OrderKind::If;
		if (o.kind == OrderKind::Waypoint && !this->MarkOf(o.kind, o.target).there) out.push_back("A waypoint in the orders no longer exists.");
		if (o.kind == OrderKind::Depot && !this->MarkOf(o.kind, o.target).there) out.push_back("A depot in the orders no longer exists.");
		if (o.kind != OrderKind::Station) continue;
		auto s = scene.stations.all.find(o.target);
		if (s == scene.stations.all.end()) { out.push_back("A station in the orders no longer exists."); continue; }
		bool can = false;
		if (roll) { if (auto k = roll->kinds.find(o.target); k != roll->kinds.end()) for (int kind = 0; kind < int(StopKind::COUNT) && !can; kind++) can = (k->second >> kind & 1) && suits(kind); }
		else for (auto &[id, b] : scene.stations.Plan()->berths) if (b.station == o.target && suits(int(b.kind))) { can = true; break; }
		if (!can) out.push_back(this->NoStop(s->second.name));
		if (o.pass) continue;
		if (o.target == before) out.push_back(s->second.name + " comes twice after each other.");
		if (!first) first = o.target;
		before = o.target;
		stops++;
	}
	if (stops == 1) out.push_back("There is only one stop.");
	else if (stops == 0) out.push_back(list.orders.empty() ? "There are no orders." : "There is no stop.");
	if (stops > 2 && first == before) out.push_back("The first and the last stop are the same.");
	if (any_question) {
		/* Orders that only point at each other. From each one, both answers. */
		const int n = int(list.orders.size());
		std::vector<uint8_t> seen_order(n);
		std::vector<int> open{0};
		bool arrives = false;
		while (!open.empty() && !arrives) {
			int i = open.back(); open.pop_back();
			if (seen_order[i]) continue;
			seen_order[i] = 1;
			const Order &o = list.orders[i];
			if (o.kind != OrderKind::If) { arrives = true; break; }
			if (o.jump >= 0 && o.jump < n) open.push_back(o.jump);
			if (o.ask != Ask::Always) open.push_back((i + 1) % n);
		}
		if (!arrives) out.push_back("These orders never arrive anywhere: the questions point at each other.");
	}
	/* Something to load for it somewhere. */
	uint64_t carries = 0;
	if (roll) { if (auto r = roll->lists.find(list.id); r != roll->lists.end()) carries = r->second.carries; }
	else this->Each([&](const Unit &t) { if (t.list == list.id) for (const Hold &h : t.holds) if (h.room > 0) carries |= 1ull << int(h.kind); });
	if (carries) for (const Order &o : list.orders) {
		if (o.refit != NOTHING) carries |= 1ull << int(o.refit);
		if (o.any) this->Each([&](const Unit &t) { if (t.list == list.id) carries |= this->CanCarry(t); });
	}
	if (carries && stops > 1) {
		bool loads = false, known = false;
		for (const Order &o : list.orders) if (o.kind == OrderKind::Station && !o.pass && o.load != Loading::Nothing) if (auto s = scene.stations.all.find(o.target); s != scene.stations.all.end()) {
			known |= s->second.looked;
			if (s->second.homes > 0 && (carries & 3)) loads = true;
			for (int c = 0; c < CargosEnd(); c++) if ((carries >> c & 1) && s->second.waiting.Amount(Cargo(c)) > 0) loads = true;
			for (uint32_t i : s->second.industries) if (auto w = scene.economy.industries.find(i); w != scene.economy.industries.end()) for (int c = 0; c < CargosEnd(); c++) if ((carries >> c & 1) && SlotsOf(w->second.kind).Out(Cargo(c)) >= 0) loads = true;
		}
		if (known && !loads) out.push_back(std::string("There is nothing to load for this ") + this->Word() + " at any of its stops.");
	}
	this->MoreOdd(list, out, scene);
	return out;
}

void Dispatch::TellOrders(OrderList &list, Scene &scene, const Roll *roll)
{
	std::vector<std::string> odd = this->OddOf(list, scene, roll);
	if (odd.empty()) { list.told = 0; return; }
	Hasher h;
	for (const std::string &s : odd) for (char c : s) h.Add(uint8_t(c));
	const uint8_t code = uint8_t(h.hash % 255 + 1);
	if (list.told == code || list.orders.empty()) return;
	list.told = code;
	const Unit *first = nullptr;
	if (roll) { if (auto r = roll->lists.find(list.id); r != roll->lists.end()) first = r->second.first; }
	else this->Each([&](Unit &t) { if (t.list == list.id && !first) first = &t; });
	if (first) this->Tell(*first, NewsKind::TrainOrders, 1, "The orders of " + first->name + " look odd. " + odd[0], scene);
}

/* ---------------------------------------------------------------- Timetables */

void Dispatch::CameTo(Unit &t, Scene &scene)
{
	const int64_t tick = scene.economy.clock.tick;
	OrderList &l = rv::ItemOf(this->lists, t.list);
	Order &o = l.orders[t.order];
	const int64_t took = tick - t.left;
	if (t.fill && t.fill_from >= 0) {
		if (t.left > 0) o.travel = int32_t(std::min<int64_t>((took + 9) / 10 * 10, 2000000));
	} else if (o.travel > 0 && t.left > 0) t.late = int32_t(std::clamp<int64_t>(t.late + took - o.travel, -200000, 200000));
	t.arrived = tick;
	/* The first stop also measures the round. */
	int first = -1;
	for (size_t i = 0; i < l.orders.size() && first < 0; i++) if (l.orders[i].kind == OrderKind::Station && !l.orders[i].pass) first = int(i);
	if (t.order == first) {
		if (t.round_from >= 0) l.round = l.round ? (l.round * 3 + tick - t.round_from) / 4 : tick - t.round_from;
		t.round_from = tick;
	}
}

/** Asked in each tick while everything else is ready. True only once: then it leaves. */
bool Dispatch::MayGo(Unit &t, Scene &scene)
{
	const int64_t tick = scene.economy.clock.tick;
	auto found = this->lists.find(t.list);
	if (found == this->lists.end() || t.order >= int(found->second.orders.size())) return true;
	OrderList &l = found->second;
	Order &o = l.orders[t.order];
	auto gap = [&] { int64_t vehicles = 0; this->Each([&](Unit &x) { vehicles += x.list == t.list && !x.stopped; }); return l.round / std::max<int64_t>(1, vehicles); };
	if (t.state == TrainState::InDepot) {
		if (!t.spread || l.round <= 0) return true;
		if (l.depot_left >= 0 && tick < l.depot_left + gap()) return false;
		l.depot_left = tick;
		t.spread = false;
		return true;
	}
	const int64_t stood = tick - t.arrived;
	int first = -1;
	for (size_t i = 0; i < l.orders.size() && first < 0; i++) if (l.orders[i].kind == OrderKind::Station && !l.orders[i].pass) first = int(i);
	if (l.every > 0 && t.order == first && !t.fill) {
		/* Slots at even times. Each is used once. */
		int64_t slot = l.start;
		if (l.last_left >= l.start) slot = l.last_left + l.every;
		if (slot < tick - l.every / 2) slot += (tick - l.every / 2 - slot + l.every - 1) / l.every * l.every; // Those that nobody took are gone.
		if (tick < slot) return false;
		l.last_left = slot;
		t.late = int32_t(tick - slot);
		return true;
	}
	if (o.even && l.round > 0) {
		if (l.last_left >= 0 && tick < l.last_left + gap() && stood < 2 * gap()) return false;
		l.last_left = tick;
		return true;
	}
	if (t.fill) {
		if (l.only_rides && stood < o.stand) return false;
		if (t.fill_from < 0) t.fill_from = t.order;
		else if (t.fill_from == t.order) { t.fill = false; t.fill_from = -1; t.late = 0; } // The round is complete.
		if (l.only_rides) return true;
		if (t.fill) o.stand = int32_t(std::min<int64_t>((stood + 9) / 10 * 10, 2000000));
		else if (o.stand == 0) o.stand = int32_t((stood + 9) / 10 * 10);
		return true;
	}
	if (o.travel > 0 || o.stand > 0) {
		if (stood < o.stand - t.late) return false; // Early trains wait, late ones make up for it.
		t.late = int32_t(std::clamp<int64_t>(t.late + stood - o.stand, -200000, 200000));
	}
	return true;
}

std::vector<Dispatch::Board> Dispatch::BoardOf(uint32_t station, const Scene &scene, int most) const
{
	std::vector<Board> out;
	const int64_t tick = scene.economy.clock.tick;
	this->Each([&](const Unit &t) {
		const uint32_t id = t.id;
		auto l = this->lists.find(t.list);
		if (l == this->lists.end() || l->second.orders.empty() || t.stopped || t.state == TrainState::Crashed) return;
		const std::vector<Order> &all = l->second.orders;
		auto line = scene.stations.lines.find(t.list);
		const int n = int(all.size());
		auto next_stop = [&](int i) { for (int k = 1; k <= n; k++) { const Order &o = all[(i + k) % n]; if (o.kind == OrderKind::Station && !o.pass) return o.target; } return 0u; };
		int64_t at = t.state == TrainState::AtStation ? t.arrived : t.left;
		const bool here = t.state == TrainState::AtStation;
		for (int k = 0; k < n; k++) {
			const int i = (t.order + k) % n;
			const Order &o = all[i];
			if (o.kind != OrderKind::Station || o.pass) continue;
			if (!(k == 0 && here)) {
				/* The timetable, or what the stations have learned about the ride. */
				int64_t ride = o.travel;
				if (!ride && line != scene.stations.lines.end()) { const Service &s = line->second; const int c = int(s.stops.size()), stop = this->StopOf(l->second, i); if (c) ride = s.ride[(stop + c - 1) % c]; }
				at += std::max<int64_t>(ride, 1);
			}
			const bool timed = o.travel > 0 || o.stand > 0;
			if (o.target == station && !(k == 0 && here)) out.push_back({id, std::max(at, tick), timed ? t.late : 0, false, next_stop(i)});
			at += o.stand > 0 ? o.stand : 400;
			if (o.target == station) out.push_back({id, std::max(at, tick), timed ? t.late : 0, true, next_stop(i)});
		}
	});
	std::sort(out.begin(), out.end(), [](const Board &a, const Board &b) { return a.tick != b.tick ? a.tick < b.tick : a.train != b.train ? a.train < b.train : a.leaves < b.leaves; });
	if (int(out.size()) > most) out.resize(most);
	return out;
}

std::vector<int64_t> Dispatch::Expected(const Unit &t, const Scene &scene) const
{
	std::vector<int64_t> out;
	auto l = this->lists.find(t.list);
	if (l == this->lists.end()) return out;
	const std::vector<Order> &all = l->second.orders;
	const int n = int(all.size());
	out.assign(size_t(n), -1);
	if (!n || t.stopped || t.state == TrainState::Crashed || t.order >= n) return out;
	const int64_t tick = scene.economy.clock.tick;
	auto line = scene.stations.lines.find(t.list);
	const bool here = t.state == TrainState::AtStation;
	int64_t at = here ? t.arrived : t.left;
	for (int k = 0; k < n; k++) {
		const int i = (t.order + k) % n;
		const Order &o = all[size_t(i)];
		if (o.kind != OrderKind::Station || o.pass) continue;
		if (k || !here) {
			int64_t ride = o.travel;
			if (!ride && line != scene.stations.lines.end()) { const Service &s = line->second; const int c = int(s.stops.size()), stop = this->StopOf(l->second, i); if (c) ride = s.ride[size_t((stop + c - 1) % c)]; }
			if (ride <= 0) break; // From here on nothing is known.
			at += ride;
			out[size_t(i)] = std::max(at, tick);
		}
		at = std::max(at, tick) + (o.stand > 0 ? o.stand : 400);
	}
	return out;
}

/* ---------------------------------------------------------------- Words */

std::string Dispatch::NameOf(const Order &o, const Scene &scene) const
{
	auto station = scene.stations.all.find(o.target);
	const Mark mark = this->MarkOf(o.kind, o.target);
	switch (o.kind) {
		case OrderKind::Station: return station == scene.stations.all.end() ? "a station that is gone" : station->second.name;
		case OrderKind::Waypoint: return mark.there ? mark.name : "a waypoint that is gone";
		case OrderKind::Depot: return mark.there ? mark.name : "a depot that is gone";
		case OrderKind::NearestDepot: return std::string("the nearest ") + this->Shed();
		default: break;
	}
	static const char *what[] = {"the load is", "the reliability is", "the top speed is", "the age is", "the years left are", "", "", "the best reliability is"};
	static_assert(std::size(what) == size_t(Ask::COUNT));
	static const char *unit[] = {"%", "%", " km/h", " years", "", "", "", "%"};
	const std::string then = ", go on with order " + std::to_string(o.jump + 1);
	if (o.ask == Ask::Always) return "Go on with order " + std::to_string(o.jump + 1);
	if (o.ask == Ask::ServiceDue) return std::string(o.less ? "If no service is due" : "If a service is due") + then;
	return std::string("If ") + what[int(o.ask)] + (o.less ? " less than " : " at least ") + std::to_string(o.value) + unit[int(o.ask)] + then;
}

std::string Dispatch::GoalText(const Unit &t, const Scene &scene) const
{
	if (t.to_depot) return std::string("the nearest ") + this->Shed();
	const Order *o = this->OrderOf(t);
	return o ? this->NameOf(*o, scene) : "its goal";
}

std::string Dispatch::AtStopText(const Unit &t, const Scene &scene) const
{
	std::string name = "a station";
	if (auto s = scene.stations.all.find(t.caller.station); s != scene.stations.all.end()) name = s->second.name;
	if (t.stopped && t.caller.phase == Caller::Phase::Done) return "Stopped at " + name + ".";
	if (t.caller.phase == Caller::Phase::Unloading && !t.caller.idle) return "Unloading at " + name + ".";
	if (t.caller.phase == Caller::Phase::Done) return t.late < 0 ? Text("Waiting at %s until it is time, in %d seconds.", name.c_str(), std::max(1, -t.late / 20)) : "Waiting at " + name + " until it is time.";
	int32_t have = 0, room = 0;
	Cargo kind = NOTHING;
	for (const Hold &h : t.holds) { have += h.load.Amount(); room += h.room; if (h.room > 0) kind = h.kind; }
	return kind == NOTHING ? "Standing at " + name + "." : Text("Loading at %s, %d of %d %s%s%s.", name.c_str(), have, room, SpecOf(kind).unit, *SpecOf(kind).unit ? " " : "", SpecOf(kind).name);
}

} // namespace rv
