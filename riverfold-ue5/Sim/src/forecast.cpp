// Riverfold: how long a ride takes, before a line is built and after.
#include "rv/forecast.h"
#include "rv/tuning.h"
#include <algorithm>
#include <queue>

namespace rv {

using namespace tune;
static constexpr int SECOND = 20; ///< Steps.

static double LimitOf(const Edge &e, double curve, double s)
{
	const double own = e.kind == Kind::Track ? TrackSpeed(e.rail, curve) : e.kind == Kind::Road ? std::min(SpecOf(e.road).kmh / 3.6, std::abs(curve) > 1e-9 ? std::sqrt(ROAD_PULL / std::abs(curve)) : NO_LIMIT) : NO_LIMIT;
	return std::min({NO_LIMIT, own, e.BedSpeed(s)});
}
double LimitAt(const Edge &e, double s) { return LimitOf(e, e.path.Curve(s), s); }

std::vector<LimitPiece> LimitsOn(const Edge &e)
{
	std::vector<LimitPiece> out;
	const double step = e.Spacing();
	for (size_t i = 0; i + 1 < e.line.size(); i++) {
		const double from = double(i) * step, to = double(i + 1) * step, most = LimitAt(e, from + step / 2);
		const int32_t kmh = most >= NO_LIMIT - 1e-9 ? 0 : int32_t(std::floor(most * 3.6 + 1e-6));
		if (!out.empty() && out.back().kmh == kmh) out.back().to = to; else out.push_back({from, to, kmh});
	}
	return out;
}

/* ---------------------------------------------------------------- Vehicles */

static double Missing(const std::vector<Hold> &holds)
{
	double more = 0;
	for (const Hold &h : holds) if (h.kind != NOTHING) {
		int64_t left = h.room;
		for (const Packet &p : h.load.packets) left -= p.amount;
		if (left > 0) more += double(left * SpecOf(h.kind).kilograms);
	}
	return more;
}

static Rider TrainRider(const World &world, const RealTrain &t, double more)
{
	Rider r;
	const double mass = (t.made.mass + more) * (world.Money() ? world.Money()->settings[Setting::TrainWeight] : 100) / 100;
	if (mass <= 0) return r;
	const Ride &ride = RideOf(t.made.needs);
	r.top = std::min(t.made.kmh / 3.6, NO_LIMIT); r.length = t.made.length;
	r.pull = t.made.pull * 1000.0 / mass; r.power = t.made.power * 1000.0 * DRIVE / mass;
	r.rolling = 9.81 * ride.rolling; r.air = tune::AIR / mass;
	r.hills = 9.81 * (world.Money() ? world.Money()->settings[Setting::TrainHills] : 100) / 100;
	r.inertia = INERTIA; r.quickest = ride.quickest; r.braking = ride.braking; r.creep = CREEP;
	return r;
}
static Rider RoadRider(const RoadModel &m, double load)
{
	Rider r;
	r.top = m.kmh / 3.6; r.length = m.length / 10.0;
	r.pull = 1e9; r.power = m.power * 1000.0 * DRIVE / std::max(1.0, m.kilograms + load);
	r.rolling = 9.81 * ROAD_ROLLING; r.air = ROAD_AIR / 8000;
	r.quickest = ROAD_QUICKEST; r.braking = ROAD_EASE; r.creep = ROAD_CREEP;
	return r;
}
Rider RiderOf(const World &world, const RealTrain &t) { return TrainRider(world, t, Missing(t.holds)); }
Rider RiderOf(const World &, const RoadVehicle &v)
{
	double load = Missing(v.holds);
	for (const Hold &h : v.holds) for (const Packet &p : h.load.packets) load += double(int64_t(p.amount) * SpecOf(p.kind).kilograms);
	return RoadRider(v.Model(), load);
}

Rider UsualRider(const World &world, uint8_t company, Kind kind, Rail rail, std::string &name)
{
	const int32_t year = world.Money() ? world.Money()->Today().year : 1960;
	const int climate = world.Money() ? world.Money()->settings[Setting::Climate] : 0;
	if (kind == Kind::Track) {
		if (world.Rail()) for (auto t = world.Rail()->trains.rbegin(); t != world.Rail()->trains.rend(); ++t) if (t->second.company == company && t->second.made.power > 0 && Carries(rail, t->second.made.needs)) { name = t->second.name; return RiderOf(world, t->second); }
		/* The strongest engine on sale for this track, with five of the wagons that carry most. */
		const std::vector<TrainModel> &all = TrainModels();
		int engine = -1, wagon = -1;
		for (int i = 0; i < int(all.size()); i++) {
			if (!OnSale(all[size_t(i)], year, climate) || !Carries(rail, all[size_t(i)].needs) || all[size_t(i)].partner >= 0) continue;
			int &best = all[size_t(i)].engine ? engine : wagon;
			if (all[size_t(i)].engine ? best < 0 || all[size_t(i)].power > all[size_t(best)].power : all[size_t(i)].load != NOTHING && (best < 0 || all[size_t(i)].room > all[size_t(best)].room)) best = i;
		}
		if (engine < 0) return {};
		RealTrain t;
		t.cars.resize(wagon < 0 ? 1 : 6);
		t.cars[0].model = uint16_t(engine);
		for (size_t i = 1; i < t.cars.size(); i++) t.cars[i].model = uint16_t(wagon);
		t.Refresh();
		name = std::string(all[size_t(engine)].name) + (wagon < 0 ? "" : " with five wagons");
		return TrainRider(world, t, wagon < 0 ? 0 : 5.0 * all[size_t(wagon)].room * SpecOf(all[size_t(wagon)].load).kilograms);
	}
	if (kind != Kind::Road) return {};
	if (world.Roads()) for (auto v = world.Roads()->vehicles.rbegin(); v != world.Roads()->vehicles.rend(); ++v) if (v->second.company == company) { name = v->second.name; return RiderOf(world, v->second); }
	const RoadModel *best = nullptr;
	for (const RoadModel &m : RoadModels()) if (OnSale(m, year, climate) && !m.tram && (!best || m.kmh > best->kmh)) best = &m;
	if (!best) return {};
	name = best->name;
	return RoadRider(*best, double(best->room) * SpecOf(best->load).kilograms);
}

/* ---------------------------------------------------------------- Ways */

void Course::Add(const Course &next)
{
	if (this->at.empty()) { *this = next; return; }
	for (size_t i = 1; i < next.at.size(); i++) { this->z.push_back(next.z[i]); this->limit.push_back(next.limit[i]); this->at.push_back(next.at[i]); }
}

Course CourseOf(const Plan &plan)
{
	Course c;
	if (plan.line.size() < 2 || plan.path.length <= 0) return c;
	c.step = plan.path.length / double(plan.line.size() - 1);
	const Draft &d = plan.draft;
	const double bed = plan.bridge != BridgeKind::Auto && SpecOf(plan.bridge).speed > 0 ? SpecOf(plan.bridge).speed / 3.6 : NO_LIMIT;
	for (size_t i = 0; i < plan.line.size(); i++) {
		const double curve = std::abs(plan.path.Curve(std::min(plan.path.length, double(i) * c.step)));
		double most = d.kind == Kind::Track ? TrackSpeed(d.rail, curve) : d.kind == Kind::Road ? std::min(SpecOf(d.road).kmh / 3.6, curve > 1e-9 ? std::sqrt(ROAD_PULL / curve) : NO_LIMIT) : NO_LIMIT;
		if (i < plan.state.size() && plan.state[i] == 1) most = std::min(most, bed);
		c.z.push_back(plan.line[i].z); c.limit.push_back(most); c.at.push_back(plan.line[i].XY());
	}
	return c;
}

using Steps = std::vector<std::pair<uint32_t, bool>>;
static Steps StepsOf(const Network &net, const Hit &from, const Hit &to, Kind kind) { return WayAlong(net, from, to, kind, 100000, kind == Kind::Track); }
static Course WayCourse(const Network &net, const Hit &from, const Hit &to, const Steps &way)
{
	Course c;
	double left = 0; // Until the next point.
	for (size_t i = 0; i < way.size(); i++) {
		const Edge &e = *net.GetEdge(way[i].first);
		const bool on = way[i].second;
		const double a = i ? on ? 0 : e.Length() : from.s, b = i + 1 < way.size() ? on ? e.Length() : 0 : to.s, whole = std::abs(b - a);
		double s = left;
		for (; s <= whole; s += c.step) {
			const double at = std::clamp(on ? a + s : a - s, 0.0, e.Length());
			c.z.push_back(e.Z(at)); c.limit.push_back(LimitAt(e, at)); c.at.push_back(e.path.At(at));
		}
		left = s - whole;
	}
	return c;
}
Course CourseOf(const Network &net, Vec2 a, Vec2 b, Kind kind) { const Hit from = net.Nearest(a, 40, kind, true), to = net.Nearest(b, 40, kind, true); return WayCourse(net, from, to, StepsOf(net, from, to, kind)); }

Journey JourneyOver(const Course &c, const Rider &r)
{
	Journey j;
	const int n = int(c.at.size());
	if (n < 2 || !r.Good() || c.step <= 0) return j;
	j.metres = (n - 1) * c.step;
	/* A limit holds until the last wagon has passed. */
	const int behind = int(std::ceil(r.length / c.step));
	std::vector<double> most(c.limit.size());
	std::vector<int> least; // Places with a rising limit: the first one is the lowest within the vehicle.
	size_t first = 0;
	for (int i = 0; i < n; i++) {
		while (least.size() > first && c.limit[size_t(least.back())] >= c.limit[size_t(i)]) least.pop_back();
		least.push_back(i);
		if (least[first] < i - behind) first++;
		most[size_t(i)] = std::min(r.top, c.limit[size_t(least[first])]);
	}
	/* It brakes in time. */
	std::vector<double> able = most;
	able.back() = 0;
	for (int i = n - 2; i >= 0; i--) able[size_t(i)] = std::min(able[size_t(i)], std::sqrt(able[size_t(i + 1)] * able[size_t(i + 1)] + 2 * r.braking * c.step));
	double v = 0;
	j.slowest = 1e9;
	bool started = false;
	for (int i = 1; i < n; i++) {
		const int tail = std::max(0, i - std::max(1, behind));
		const double slope = (c.z[size_t(i)] - c.z[size_t(tail)]) / (std::max(1, behind) * c.step), w = std::max(v, 1.0);
		const double gain = std::min(r.quickest, (std::min(r.pull, r.power / w) - r.rolling - r.air * v * v - r.hills * slope) / r.inertia);
		const double can = std::sqrt(std::max(0.0, v * v + 2 * gain * c.step)), next = std::min(able[size_t(i)], std::max(can, std::min(r.creep, able[size_t(i)])));
		j.seconds += 2 * c.step / std::max(v + next, 0.5);
		if (gain <= 0 && can < r.creep && able[size_t(i)] >= r.creep) j.heavy = true;
		/* Where it is slow because of the way, and not because it has just left or will soon stop. */
		started |= next >= most[size_t(i)] * 0.98;
		const bool stops = able[size_t(i)] < most[size_t(i)] * 0.98 && (n - 1 - i) * c.step <= able[size_t(i)] * able[size_t(i)] / (2 * r.braking) + c.step;
		if (started && !stops && next < j.slowest) { j.slowest = next; j.where = c.at[size_t(i)]; }
		v = next;
	}
	if (j.slowest > 1e8) { j.slowest = 0; for (double x : able) j.slowest = std::max(j.slowest, x); j.where = c.at[c.at.size() / 2]; }
	j.ok = true;
	return j;
}

/* ---------------------------------------------------------------- Lines */

/** Where vehicles stop: all places of that station that fit. */
static std::vector<Hit> PlacesOf(const World &world, uint32_t station, Kind kind, bool tram)
{
	std::vector<Hit> all;
	auto at = world.Stops()->all.find(station);
	if (at != world.Stops()->all.end() && at->second.part_of) station = at->second.part_of;
	for (auto &[id, b] : world.Stops()->Plan()->berths) if (b.station == station && b.edge && (b.kind == StopKind::Rail) == (kind == Kind::Track) && b.kind != StopKind::Dock && b.kind != StopKind::Air && (!b.yard || b.rails == tram)) all.push_back(Hit{b.edge, (b.from + b.to) / 2, 0});
	return all;
}

/** Tries ways from one station to the next until `good` takes one. Not every place can be reached from every other one, such as the platforms on both sides of a station. A few tries are enough: each one that finds nothing has looked at all roads that hang together. */
static void Between(const World &world, uint32_t from, uint32_t to, Kind kind, bool tram, const SafeFunction<bool(const Hit &, const Hit &, const Steps &)> &good)
{
	const std::vector<Hit> a = PlacesOf(world, from, kind, tram), b = PlacesOf(world, to, kind, tram);
	int tries = 0;
	for (size_t sum = 0; sum + 1 < a.size() + b.size(); sum++) for (size_t i = 0; i <= sum; i++) if (i < a.size() && sum - i < b.size() && tries++ < (kind == Kind::Track ? 16 : 4)) {
		const Steps way = StepsOf(*world.Net(), a[i], b[sum - i], kind);
		if (!way.empty() && good(a[i], b[sum - i], way)) return;
	}
}

/** How far a bus or truck really drives from one station to the next: a stop is on one side of the road, and it turns round only where there is room. @param side Where it stands: the direction of that road. After it: where it arrives. Edge 0: on any side. @return 0: not known. */
static double Driven(const World &world, uint32_t from, uint32_t to, StopKind kind, Way &side)
{
	const LanesPtr lanes = world.Roads()->Map();
	const Lanes &l = *lanes;
	struct Open { double far; uint32_t state; bool operator>(const Open &o) const { return this->far != o.far ? this->far > o.far : this->state > o.state; } };
	std::priority_queue<Open, std::vector<Open>, std::greater<>> open;
	std::map<uint32_t, double> best, goal; // By direction of a road: how far, and how far on it the stop is.
	double found = 1e18;
	const Way begin = side;
	auto arrive = [&](Way w, double far) { if (far < found) { found = far; side = w; } };
	auto put = [&](Way w, double far) { const uint32_t state = w.edge * 2 + w.forward; if (const auto [i, fresh] = best.try_emplace(state, far); !fresh) { if (i->second <= far) return; i->second = far; } open.push({far, state}); };
	auto each = [&](uint32_t station, const auto &go) {
		for (auto &[id, b] : world.Stops()->Plan()->berths) if (b.station == station && b.kind == kind && !(b.yard && b.rails) && l.Of(b.edge)) for (bool f : {true, false}) {
			const Way w{b.edge, f};
			const double length = l.Of(b.edge)->length, middle = (b.from + b.to) / 2;
			if (l.LanesOf(w) && (b.yard || l.Serves(w, b))) go(w, f ? middle : length - middle, length);
		}
	};
	each(to, [&](Way w, double on, double) { const auto i = goal.try_emplace(w.edge * 2 + w.forward, on).first; i->second = std::min(i->second, on); });
	each(from, [&](Way w, double on, double length) {
		if (begin.edge && !(w == begin)) return;
		if (const auto g = goal.find(w.edge * 2 + w.forward); g != goal.end() && g->second > on) arrive(w, g->second - on);
		put(w, length - on);
	});
	/* `far` counts until the end of that road. */
	while (!open.empty() && open.top().far < found) {
		const Open o = open.top();
		open.pop();
		if (rv::ItemOf(best, o.state) < o.far) continue;
		const Way w{o.state / 2, (o.state & 1) != 0};
		if (const Crossing *c = l.At(l.EndOf(w))) for (const Turn &t : c->turns) if (static_cast<const Way &>(t.from) == w && !t.rails && l.Of(t.to.edge)->cars) {
			if (const auto g = goal.find(t.to.edge * 2 + t.to.forward); g != goal.end()) arrive(t.to, o.far + g->second);
			put(t.to, o.far + l.Of(t.to.edge)->length);
		}
	}
	return found < 1e18 ? found : 0;
}

LineLook LookAtLine(const World &world, Kind kind, uint32_t list)
{
	LineLook out;
	if (!world.Stops() || !world.Money() || (kind == Kind::Track ? !world.Rail() : kind == Kind::Canal ? !world.Fleet() : !world.Roads())) return out;
	const Dispatch &all = kind == Kind::Track ? static_cast<const Dispatch &>(*world.Rail()) : kind == Kind::Canal ? static_cast<const Dispatch &>(*world.Fleet()) : static_cast<const Dispatch &>(*world.Roads());
	const auto l = all.lists.find(list);
	const auto line = world.Stops()->lines.find(list);
	if (l == all.lists.end() || line == world.Stops()->lines.end() || line->second.stops.size() < 2) return out;
	const Service &s = line->second;
	out.name = l->second.name;
	Rider rider;
	bool tram = false;
	StopKind stop = StopKind::Bus;
	int64_t room = 0;
	uint64_t goods = 0; // One bit for each kind that they carry, without people and mail.
	auto count = [&](const Unit &u) {
		out.vehicles++;
		out.earned += u.earned + u.earned_before; out.cost += u.cost + u.cost_before;
		for (const Hold &h : u.holds) { room += h.room; if (SpecOf(h.kind).group != CargoGroup::People) goods |= uint64_t(1) << int(h.kind); }
	};
	if (kind == Kind::Track) { for (auto &[id, t] : world.Rail()->trains) if (t.list == list) { count(t); if (!rider.Good()) rider = RiderOf(world, t); } }
	else if (kind == Kind::Canal) { for (auto &[id, v] : world.Fleet()->ships) if (v.list == list) count(v); }
	else for (auto &[id, v] : world.Roads()->vehicles) if (v.list == list) { count(v); if (!rider.Good()) { rider = RiderOf(world, v); tram = v.Model().tram; stop = KerbFor(v.Model().load); } }
	if (!out.vehicles) return out;

	auto ride = [&](uint32_t from, uint32_t to) {
		Journey j;
		Between(world, from, to, kind, tram, [&](const Hit &a, const Hit &b, const Steps &way) { j = JourneyOver(WayCourse(*world.Net(), a, b, way), rider); return j.ok; });
		return j;
	};
	const size_t n = s.stops.size();
	bool known = true;
	int worst = -1, gap = -1;
	Journey slow;
	for (size_t i = 0; i < n; i++) {
		LineLook::Leg leg;
		leg.from = s.stops[i]; leg.to = s.stops[(i + 1) % n];
		leg.real = int32_t(s.ride[i] / SECOND);
		leg.full = s.full[i] / 10;
		const Journey j = kind == Kind::Canal ? Journey{} : ride(leg.from, leg.to);
		if (j.ok) { leg.expected = std::max(1, int32_t(std::lround(j.seconds))); leg.metres = j.metres; } else { known = false; if (gap < 0 && kind == Kind::Road && !PlacesOf(world, leg.from, kind, tram).empty() && !PlacesOf(world, leg.to, kind, tram).empty()) gap = int(i); }
		out.real += leg.real + STAY_TICKS / SECOND; out.expected += leg.expected + STAY_TICKS / SECOND;
		if (j.ok && leg.real > leg.expected * 3 / 2 + 20 && (worst < 0 || leg.real - leg.expected > out.legs[size_t(worst)].real - out.legs[size_t(worst)].expected)) worst = int(i);
		if (j.ok && (!slow.ok || j.slowest < slow.slowest)) slow = j;
		out.legs.push_back(leg);
	}
	if (!known) out.expected = 0;
	out.room = out.real > 0 ? room * (World::MONTH / SECOND) / out.real : 0;
	auto name = [&](uint32_t id) { auto at = world.Stops()->all.find(id); return at == world.Stops()->all.end() ? std::string("the next stop") : at->second.name; };
	if (gap >= 0) out.advice = "No road leads from " + name(out.legs[size_t(gap)].from) + " to " + name(out.legs[size_t(gap)].to) + " any more.";
	else if (worst >= 0) {
		const LineLook::Leg &leg = out.legs[size_t(worst)];
		out.advice = "From " + name(leg.from) + " to " + name(leg.to) + " takes " + std::to_string(leg.real) + " seconds, and " + std::to_string(leg.expected) + " would be possible. " + (kind == Kind::Track ? "Other trains hold it up: too few signals, or too few platforms at a station." : "Others hold it up: full streets, or too many vehicles for one stop.");
		double far = 0;
		if (Way side; kind == Kind::Road && !tram && Driven(world, out.legs[(size_t(worst) + n - 1) % n].from, leg.from, stop, side) > 0) far = Driven(world, leg.from, leg.to, stop, side);
		if (far > leg.metres * 1.5) out.advice = "From " + name(leg.from) + " to " + name(leg.to) + " it drives " + std::to_string(int(std::lround(far / 10)) * 10) + " m instead of " + std::to_string(int(std::lround(leg.metres / 10)) * 10) + ", because it finds no place to turn round before. At a stop with bays it turns at once.";
	} else if (slow.ok && slow.heavy) out.advice = "A hill on this line is too steep for a full vehicle.";
	else if (slow.ok && slow.slowest < rider.top * 0.45) out.advice = "One place holds up everybody: only " + std::to_string(int(slow.slowest * 3.6)) + " km/h, where " + std::to_string(int(rider.top * 3.6 + 0.5)) + " would be possible.";
	/* A large ship takes what lies there and sails with a tenth of its load for half a year. */
	else if (goods && kind != Kind::Road && std::none_of(l->second.orders.begin(), l->second.orders.end(), [](const Order &o) { return o.load == Loading::FullAll || o.load == Loading::FullAny; })) {
		const LineLook::Leg &best = *std::max_element(out.legs.begin(), out.legs.end(), [](const LineLook::Leg &a, const LineLook::Leg &b) { return a.full < b.full; });
		const bool went = std::all_of(s.left.begin(), s.left.end(), [](int64_t t) { return t >= 0; });
		/* A works brings nothing to a stop before somebody was there, so the first trip is empty, and that of a ship takes a year. */
		auto sends = [&](const LineLook::Leg &leg) {
			const auto at = world.Stops()->all.find(leg.from);
			if (at != world.Stops()->all.end()) for (uint32_t id : at->second.industries) if (auto i = world.Money()->industries.find(id); i != world.Money()->industries.end()) for (Cargo c : SlotsOf(i->second.kind).out) if (goods >> int(c) & 1) return true;
			return false;
		};
		if (const auto from = std::find_if(out.legs.begin(), out.legs.end(), sends); best.full < 1 && from != out.legs.end()) out.advice = "At " + name(from->from) + " its cargo only begins to wait when it comes there, so it would go on empty. Choose that order and let it wait until all is full.";
		else if (!went) {}
		else if (best.full < 1) out.advice = "It goes empty: nothing that it carries waits at its stops.";
		else if (best.full < 35) out.advice = "It leaves " + name(best.from) + " only " + std::to_string(best.full) + "% full. Choose that order and let it wait until all is full, or use a smaller model.";
	}
	out.ok = true;
	return out;
}

Earnings EarningsOf(const World &world, uint8_t company)
{
	Earnings out;
	if (!world.Stops() || !world.Money() || !world.Net()) return out;
	auto place = [&](uint32_t id) { auto s = world.Stops()->all.find(id); return s == world.Stops()->all.end() ? Vec2{} : Vec2{s->second.x / 1000.0, s->second.y / 1000.0}; };
	struct Sum { int64_t earned = 0, cost = 0; bool year = false, tram = false; const Ship *ship = nullptr; };
	auto look = [&](const Dispatch *all, Fleet fleet) {
		if (!all) return;
		std::map<uint32_t, Sum> sums;
		all->LookAll([&](const Unit &u, Vec3) {
			if (u.company != company) return;
			Sum &s = sums[u.list];
			s.earned += u.earned + u.earned_before; s.cost += u.cost + u.cost_before; s.year |= u.whole_year;
			if (fleet == Fleet::Road) s.tram = static_cast<const RoadVehicle &>(u).Model().tram;
			if (fleet == Fleet::Ships) s.ship = static_cast<const Ship *>(&u);
		});
		for (auto &[list, s] : sums) {
			const auto line = world.Stops()->lines.find(list);
			if (line == world.Stops()->lines.end() || line->second.stops.size() < 2) continue;
			const Earnings::Pay pay = !s.earned && !s.year ? Earnings::Pay::New : s.earned < s.cost ? Earnings::Pay::Loses : s.earned < 2 * s.cost ? Earnings::Pay::Little : Earnings::Pay::Well;
			const std::vector<uint32_t> &stops = line->second.stops;
			for (size_t i = 0; i < stops.size(); i++) {
				const uint32_t from = stops[i], to = stops[(i + 1) % stops.size()];
				if (from == to) continue;
				if (fleet == Fleet::Trains || fleet == Fleet::Road) {
					// shortcut: each way is searched again each time, 0.1 to 0.5 ms a line, and up to 20 ms for a ship across the largest map. Keep the ways when a player has some hundred lines.
					Between(world, from, to, fleet == Fleet::Trains ? Kind::Track : Kind::Road, s.tram, [&](const Hit &, const Hit &, const Steps &way) {
						double far = 0;
						for (auto &[edge, on] : way) {
							Earnings::Bit &b = out.edges[edge];
							if (!b.pays || (pay == Earnings::Pay::Loses && !(b.pays >> int(pay) & 1))) { b.from = far; b.forward = on; }
							b.pays |= uint8_t(1 << int(pay));
							far += world.Net()->GetEdge(edge)->Length();
						}
						return true;
					});
					continue;
				}
				if (stops.size() == 2 && i) continue; // The same way back.
				Earnings::Way way{pay, {place(from), place(to)}};
				if (s.ship) if (const SeaPtr sea = world.Fleet()->SeaFor(s.ship->Model().size)) if (SeaWay found = FindWay(*sea, way.line[0], way.line[1], 300); found.ok) way.line = std::move(found.points);
				out.ways.push_back(std::move(way));
			}
		}
	};
	look(world.Rail(), Fleet::Trains); look(world.Roads(), Fleet::Road); look(world.Fleet(), Fleet::Ships); look(world.Air(), Fleet::Aircraft);
	return out;
}

void EachPiece(const Earnings::Bit &bit, double length, double dash, const SafeFunction<void(double, double, Earnings::Pay)> &piece)
{
	using Pay = Earnings::Pay;
	Pay best = Pay::COUNT;
	for (Pay p : {Pay::New, Pay::Little, Pay::Well}) if (bit.pays >> int(p) & 1) best = p;
	if (!(bit.pays >> int(Pay::Loses) & 1)) { if (best != Pay::COUNT) piece(0, length, best); return; }
	for (int64_t k = int64_t(std::floor(bit.from / dash)); k * dash < bit.from + length; k++) {
		const double a = std::max(0.0, k * dash - bit.from), b = std::min(length, (k + 1) * dash - bit.from);
		const Pay pay = k % 2 ? best : Pay::Loses;
		if (b > a && pay != Pay::COUNT) piece(bit.forward ? a : length - b, bit.forward ? b : length - a, pay);
	}
}

} // namespace rv
