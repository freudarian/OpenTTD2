// Riverfold: what a computer rival does. It only gives commands, as a player would, and pays for them.
#include "rv/route.h"
#include "rv/walk.h"
#include "rv/tuning.h"
#include "rv/world.h"
#include <algorithm>
#include <set>

namespace rv {

namespace {

constexpr int64_t K = 100000;              // A thousand, in cents.
constexpr int TURN = 20;                   // Steps between two actions of any rival.
constexpr int64_t PACE[3] = {120, 60, 30}; // Steps between two actions of one rival, for each skill.
constexpr size_t LINES[3] = {8, 20, 50};
constexpr int32_t YEAR = 365;
constexpr double PLATFORM = 140;           // Metres.
constexpr double SPUR = 90;                // Of the track to the depot.

int32_t Mm(double v) { return int32_t(std::llround(v * 1000)); }

/** Its place in the list of plans that did not work. */
uint64_t KeyOf(const RivalLine &l)
{
	return (uint64_t(l.kind) << 60) ^ (uint64_t(l.cargo) << 52) ^ (uint64_t(l.from.type) << 50) ^ (uint64_t(l.to.type) << 48) ^ (uint64_t(l.from.id) << 24) ^ uint64_t(l.to.id);
}

/** The best model on sale for this cargo, or -1. */
int BestRoad(Cargo cargo, int32_t year)
{
	int best = -1;
	int64_t most = 0;
	for (size_t i = 0; i < RoadModels().size(); i++) {
		const RoadModel &m = RoadModels()[i];
		if (m.tram || !OnSale(m, year)) continue;
		const int64_t worth = int64_t(RoomFor(m, cargo)) * (m.kmh + 20);
		if (worth > most) { most = worth; best = int(i); }
	}
	return best;
}
/** An engine and its wagons for a cargo, as long as the platform. */
std::vector<uint16_t> BestTrain(Cargo cargo, int32_t year, int32_t units)
{
	int wagon = -1;
	double best = 0;
	for (size_t i = 0; i < TrainModels().size(); i++) {
		const TrainModel &m = TrainModels()[i];
		if (m.engine || m.partner >= 0 || m.needs != Rail::Plain || !OnSale(m, year) || RoomFor(m, cargo) <= 0) continue;
		if (const double worth = double(RoomFor(m, cargo)) / m.length * (m.kmh + 60); worth > best) { best = worth; wagon = int(i); }
	}
	if (wagon < 0) return {};
	const TrainModel &w = TrainModels()[size_t(wagon)];
	const int wanted = std::clamp(units / std::max(1, RoomFor(w, cargo)), 2, 12);
	std::vector<uint16_t> out;
	best = 0;
	for (size_t i = 0; i < TrainModels().size(); i++) {
		const TrainModel &m = TrainModels()[i];
		if (!m.engine || m.partner >= 0 || m.needs != Rail::Plain || !OnSale(m, year) || m.kmh < 1 || m.power < 1) continue;
		const double full = w.tonnes + RoomFor(w, cargo) * SpecOf(cargo).kilograms / 1000.0;
		int cars = std::min(wanted, int((PLATFORM * 10 - 20 - m.length) / (w.length + 10)));
		cars = std::min(cars, int((m.power / 1.6 - m.tonnes) / full)); // Enough power for hills.
		if (cars < 1) continue;
		const double worth = double(cars) * RoomFor(w, cargo) * (std::min(m.kmh, w.kmh) + 30) / double(m.running + cars * w.running + 40 * K);
		if (worth <= best) continue;
		best = worth;
		out.assign(1, uint16_t(i));
		out.insert(out.end(), size_t(cars), uint16_t(wagon));
	}
	return out;
}

} // namespace

const char *NameOf(Nature n)
{
	static const char *names[int(Nature::COUNT)] = {"loves buses in busy streets", "brings villages together", "never drives home empty", "dreams of trains"};
	return names[std::min(int(n), int(Nature::COUNT) - 1)];
}

/* ---------------------------------------------------------------- Commands */

/** A command of a rival. It cannot be undone: nobody would ask for it. */
template <class T> Result World::Act(const Rival &r, T &&what)
{
	const Parallel *mine = this->workers;
	Command c;
	c.player = 0;
	c.company = r.company;
	c.what = std::forward<T>(what);
	const Result out = this->Do(c, this->Workers());
	this->workers = mine;
	this->past.erase(0);
	this->again.erase(0);
	this->changed.insert(this->changed.end(), out.tiles.begin(), out.tiles.end());
	return out;
}

/** What it could spend, with everything that the bank still lends. */
int64_t World::FundsOf(const Rival &r) const
{
	const Company &me = this->economy->companies.at(r.company);
	if (this->economy->settings[Setting::Unlimited] || this->Creative()) return 1000000 * K;
	return me.cash + std::max<int64_t>(0, this->economy->MostLoan() - me.loan);
}

/** This plan does not work. What is there already goes away again. */
void World::GiveUp(Rival &r, int32_t days)
{
	r.avoid[KeyOf(r.plan)] = this->economy->clock.day + days;
	if (r.avoid.size() > 400) std::erase_if(r.avoid, [&](const auto &a) { return a.second < this->economy->clock.day; });
	const bool built = r.plan.stops[0] || r.plan.stops[1] || r.plan.yard || !r.plan.track.empty();
	r.drafts.clear();
	r.part = r.tries = 0;
	r.stage = built ? Rival::Stage::Tears : Rival::Stage::Rests;
	if (!built) r.plan = {};
}

/* ---------------------------------------------------------------- An idea */

/** Where somebody would be glad with a stop, and how many. */
double World::CatchAt(const Rival &r, Vec2 p) const
{
	double sum = 0;
	for (const BuildingPtr &b : this->towns->buildings.Near(p - Vec2{170, 170}, p + Vec2{170, 170})) if (b->Distance(p) < 170) sum += b->Homes() + b->Jobs();
	const Layout &all = *this->stations->Plan();
	for (auto &[id, b] : all.berths) if (b.kind == StopKind::Bus) if (const double far = b.Distance(p); far < 260) sum *= all.owners.at(b.station) == r.company ? 0.15 : 0.55;
	return sum;
}

bool World::FindIdea(Rival &r)
{
	const Economy &e = *this->economy;
	const int32_t year = e.clock.calendar ? DateOf(e.clock.calendar).year : 1925;
	const int64_t funds = this->FundsOf(r);
	RivalLine best;
	double most = 0;
	std::array<std::vector<uint16_t>, size_t(CARGOS)> trains;
	for (int c = 0; c < CARGOS; c++) trains[size_t(c)] = BestTrain(Cargo(c), year, c == int(Cargo::People) ? 180 : 160);
	/* What a year brings, compared with what it costs, and what this company likes. */
	const double year_seconds = MONTH * 12 / 20.0;
	auto offer = [&](const RivalLine &line, Nature nature, double units, double metres, int64_t build, double worth = 1) {
		if (auto a = r.avoid.find(KeyOf(line)); a != r.avoid.end() && a->second > e.clock.day) return;
		for (const RivalLine &l : r.lines) if (l.kind == line.kind && l.cargo == line.cargo && l.from == line.from && l.to == line.to) return;
		/* Who comes second gets less, and the third hardly anything. */
		for (auto &[id, o] : this->rivals.all) if (id != r.company) for (const RivalLine &l : o.lines) if (l.cargo == line.cargo && !l.closing && ((l.from == line.from && l.to == line.to) || (l.from == line.to && l.to == line.from))) units *= 0.4;
		const bool people = line.cargo == Cargo::People, rail = line.kind == RivalLine::Kind::Train;
		double room = 0, kmh = 0, price = 0, running = 0;
		if (rail) {
			const std::vector<uint16_t> &cars = trains[size_t(line.cargo)];
			if (cars.empty()) return;
			kmh = 1000;
			for (uint16_t m : cars) { const TrainModel &t = TrainModels()[m]; room += RoomFor(t, line.cargo); kmh = std::min(kmh, double(t.kmh)); price += double(t.price); running += double(t.running); }
		} else {
			const RoadModel &m = RoadModels()[size_t(BestRoad(line.cargo, year))];
			room = RoomFor(m, line.cargo); kmh = m.kmh; price = double(m.price); running = double(m.running);
		}
		/* In a town there is traffic, and there are crossings. */
		const bool town = line.kind == RivalLine::Kind::Town;
		const double seconds = metres * 1.15 / (kmh / 3.6 * (town ? 0.5 : 0.75)) + (rail ? 70 : town ? 60 : 35);
		const double trips = year_seconds / (2 * seconds);
		const double load = trips * room * (people ? 1.1 : 0.9); // People travel in both directions, but it is never full.
		const double count = std::clamp(std::ceil(units * 12 / load), 1.0, line.kind == RivalLine::Kind::Truck ? 12.0 : rail ? 1.0 : 7.0);
		const double carried = std::min(units * 12, load * count);
		const double profit = carried * double(UnitPay(line.cargo, int32_t(metres), int64_t(seconds * 20))) - count * running;
		const double cost = double(build) + count * price;
		if (cost > double(funds - 600 * K) || profit < cost * (rail && r.nature == Nature::Railwayman ? 0.065 : 0.09)) return;
		double score = profit / (cost + 600.0 * K) * (nature == r.nature ? 4 : 1) * worth;
		const uint32_t mood = r.skill == 0 ? 900 : r.skill == 1 ? 500 : 200;
		score *= 1 + r.random.Below(mood) / 1000.0;
		if (score > most) { most = score; best = line; best.wanted = uint32_t(count); best.income = int64_t(profit); }
	};
	auto open = [](const Industry &i) { return !i.gone && i.state != WorkState::Building; };

	std::vector<const TownData *> cities;
	for (auto &[id, t] : this->towns->list) if (t.people >= 250) cities.push_back(&t);
	if (BestRoad(Cargo::People, year) >= 0) for (const TownData *t : cities) {
		int mine = 0;
		for (const RivalLine &l : r.lines) mine += l.kind == RivalLine::Kind::Town && l.from.id == t->id;
		if (t->people < 500 || mine > t->people / 2500) continue;
		RivalLine l;
		l.kind = RivalLine::Kind::Town; l.from = l.to = {Party::Type::Town, t->id};
		offer(l, Nature::Conductor, std::min(250.0, t->people * 0.05) / (1 + mine + int(t->stops.size()) / 3), std::clamp(t->Radius() * 1.6, 500.0, 1200.0), 60 * K);
	}
	for (size_t i = 0; i < cities.size(); i++) for (size_t j = i + 1; j < cities.size(); j++) {
		const TownData &a = *cities[i], &b = *cities[j];
		const double far = (a.Centre() - b.Centre()).Length();
		if (far > 9000) continue;
		auto others = [&](const TownData &t) { int n = 0; for (auto &[id, s] : t.served) n += id != r.company; return n; };
		const double units = std::min(a.people, b.people) * 0.14 / (1 + 0.35 * std::min(others(a), others(b)));
		RivalLine l;
		l.from = {Party::Type::Town, a.id}; l.to = {Party::Type::Town, b.id};
		l.kind = RivalLine::Kind::Coach;
		if (far > 1000 && far < 4500) offer(l, Nature::Coachman, std::min(units, 300.0), far, int64_t(far * 0.75 * K + 60 * K));
		l.kind = RivalLine::Kind::Train;
		if (far > 2200 && std::min(a.people, b.people) > 600) offer(l, Nature::Railwayman, units * 1.3, far, int64_t(far * 1.1 * K + 600 * K));
	}
	for (auto &[id, from] : e.industries) {
		if (!open(from)) continue;
		const Slots &slots = SlotsOf(from.kind);
		for (size_t k = 0; k < slots.out.size(); k++) {
			const Cargo cargo = slots.out[k];
			if (cargo == Cargo::People || SpecOf(from.kind).siting == Siting::Offshore) continue;
			double makes = from.now.could[k];
			for (size_t m = from.past.size() - std::min<size_t>(from.past.size(), 6); m < from.past.size(); m++) makes = std::max(makes, double(from.past[m].could[k]));
			if (makes < 10) continue;
			const double left = makes * (from.companies.empty() ? 0.65 : 0.3);
			const bool road = BestRoad(cargo, year) >= 0;
			/* A factory stands still when nobody takes its products. Whoever supplies it should do that too. */
			double worth = 1;
			for (const RivalLine &l : r.lines) if (l.to == Party{Party::Type::Industry, id}) worth = 3;
			if (TownTakes(cargo)) for (const TownData *t : cities) if (t->people > 700) {
				const double far = (from.site->Middle() - t->Centre()).Length();
				RivalLine l;
				l.cargo = cargo; l.from = {Party::Type::Industry, id}; l.to = {Party::Type::Town, t->id};
				l.kind = RivalLine::Kind::Truck;
				if (road && far > 500 && far < 4500) offer(l, Nature::Haulier, left, far, int64_t(far * 0.75 * K + 80 * K), worth);
				l.kind = RivalLine::Kind::Train;
				if (far > 2200 && far < 10000) offer(l, Nature::Railwayman, left, far, int64_t(far * 1.1 * K + 600 * K), worth);
			}
			for (auto &[other, to] : e.industries) {
				if (!open(to) || SlotsOf(to.kind).In(cargo) < 0 || SpecOf(to.kind).siting == Siting::Offshore) continue;
				const double far = (from.site->Middle() - to.site->Middle()).Length();
				if (other == id) continue;
				/* Its store is full, or it soon will be. */
				const double sells = SpecOf(to.kind).type == WorksClass::User || e.clock.day - to.last_taken < 60 ? 1 : 0.6;
				RivalLine l;
				l.cargo = cargo; l.from = {Party::Type::Industry, id}; l.to = {Party::Type::Industry, other};
				l.kind = RivalLine::Kind::Truck;
				if (road && far > 700 && far < 4000) offer(l, Nature::Haulier, left, far, int64_t(far * 0.75 * K + 80 * K), worth * sells);
				l.kind = RivalLine::Kind::Train;
				if (far > 1800 && far < 10000) offer(l, Nature::Railwayman, left, far, int64_t(far * 1.1 * K + 600 * K), worth * sells);
			}
		}
	}
	if (most <= 0) return false;
	r.plan = best;
	r.drafts.clear();
	r.part = r.tries = 0;
	r.price = 0;
	return true;
}

/* ---------------------------------------------------------------- Where exactly */

/** The best streets for a stop in a town, with their middles. */
std::vector<Vec2> World::StopsIn(const Rival &r, const TownData &t, Vec2 other, double least, double farthest) const
{
	std::vector<std::pair<double, uint32_t>> good;
	for (const EdgePtr &e : this->net->edges) {
		if (!e || e->kind != Kind::Road || e->owner || e->one_way || !HasDoors(e->road) || e->Length() < 44 || !OnGround(*e, 0, e->Length())) continue;
		const Vec2 p = e->path.At(e->Length() / 2);
		if ((p - t.Centre()).Length() > t.Radius() * 1.1) continue;
		if (const double far = (p - other).Length(); far < least || far > farthest) continue;
		if (const double c = this->CatchAt(r, p); c > 20) good.push_back({-c, e->id});
	}
	std::sort(good.begin(), good.end());
	if (good.size() > 12) good.resize(12);
	/* Of the best ones it looks who can really walk there, around the water. */
	const Barrier barrier = Barrier(this->economy->settings[Setting::Walking]);
	const Place place = this->Here();
	if (barrier != Barrier::None) for (auto &[catches, id] : good) {
		const Edge &e = *this->net->GetEdge(id);
		Berth stop;
		stop.kind = StopKind::Bus; stop.edge = id;
		const Vec2 p = e.path.At(e.Length() / 2);
		stop.line = {p, p + e.path.Direction(e.Length() / 2)};
		const Walk walk(place, *this->stations->Plan(), {&stop}, barrier);
		if (walk.Open()) continue;
		double all = 0, near = 0;
		for (const BuildingPtr &b : this->towns->buildings.Near(p - Vec2{170, 170}, p + Vec2{170, 170})) if (b->Distance(p) < 170) { const double n = b->Homes() + b->Jobs(); all += n; if (walk.Reaches(b->p.XY(), Cargo::People)) near += n; }
		if (all > 0) catches *= near / all;
	}
	std::sort(good.begin(), good.end());
	std::vector<Vec2> out;
	for (size_t i = 0; i < good.size(); i++) { const Edge &e = *this->net->GetEdge(good[i].second); out.push_back(e.path.At(e.Length() / 2)); }
	return out;
}

/** A place beside an industry where a road can begin. */
bool World::BesideWorks(const Industry &i, Vec2 towards, uint32_t turn, Vec2 &out) const
{
	const Vec2 middle = i.site->Middle();
	if (turn == 0) if (const Hit h = this->net->Nearest(middle, 190, Kind::Road); h.edge && i.site->Distance(this->net->GetEdge(h.edge)->path.At(h.s)) < 120) { out = this->net->GetEdge(h.edge)->path.At(h.s); return true; }
	static constexpr double TURNS[] = {0, 0.5, -0.5, 1.0, -1.0, 1.5, -1.5, 2.2, -2.2};
	const auto around = this->LookAround({std::shared_ptr<void>(), this->woods.get()}, 0);
	const Vec2 way = (towards - middle).Unit();
	const double room = std::max(SpecOf(i.kind).half_width, SpecOf(i.kind).half_depth);
	uint32_t found = 0;
	for (double more : {45.0, 80.0}) for (double angle : TURNS) {
		const Vec2 p = middle + (way * Cos(angle) + way.Left() * Sin(angle)) * (room + more);
		const Vec2 most = this->land.Reach();
		if (std::abs(p.x) > most.x - 120 || std::abs(p.y) > most.y - 120) continue;
		const double z = this->land.Height(p.x, p.y);
		if (this->land.Water(p.x, p.y, z) != Terrain::NO_WATER || around->InTheWay({p.x, p.y, z}, 14) || around->OnStation({p.x, p.y, z}, 14)) continue;
		if (i.site->Distance(p) > 130 || found++ < turn) continue;
		out = p;
		return true;
	}
	return false;
}

/** The street from which a road to another place can leave the town. */
bool World::GateOf(const TownData &t, Vec2 towards, uint32_t turn, Vec2 &out) const
{
	const Vec2 way = (towards - t.Centre()).Unit();
	std::vector<std::pair<double, uint32_t>> all;
	for (const NodePtr &n : this->net->nodes) {
		if (!n || n->edges.empty() || n->edges.size() > 3) continue;
		const Edge &e = *this->net->GetEdge(n->edges[0]);
		if (e.kind != Kind::Road || (n->p.XY() - t.Centre()).Length() > t.Radius() * 1.4) continue;
		if (n->edges.size() == 2) continue; // A bend. Ends and side streets look better.
		double worth = (n->p.XY() - t.Centre()).Dot(way) - std::abs((n->p.XY() - t.Centre()).Cross(way)) * 0.5;
		if (n->edges.size() == 1) { if (e.Away(n->id).Dot(way) > 0.2) continue; worth += 60; }
		else for (uint32_t id : n->edges) if (this->net->GetEdge(id)->Away(n->id).Dot(way) > 0.6) worth -= 500; // A street goes there already.
		all.push_back({-worth, n->id});
	}
	std::sort(all.begin(), all.end());
	if (turn >= all.size() || all[turn].first > 300) return false;
	out = this->net->GetNode(all[turn].second)->p.XY();
	return true;
}

/** A place for the platforms at one end. */
bool World::PlatformAt(const Rival &r, const Party &party, Vec2 way, uint32_t turn, bool first, Vec2 &out, double &z, double &slope) const
{
	Vec2 base;
	double wide = 0;
	if (party.type == Party::Type::Town) {
		auto t = this->towns->list.find(party.id);
		if (t == this->towns->list.end()) return false;
		base = t->second.Centre() + way * (t->second.Radius() * (first ? 0.7 : -0.7));
	} else {
		auto i = this->economy->industries.find(party.id);
		if (i == this->economy->industries.end()) return false;
		base = i->second.site->Middle();
		wide = std::max(SpecOf(i->second.kind).half_width, SpecOf(i->second.kind).half_depth);
	}
	const auto around = this->LookAround({std::shared_ptr<void>(), this->woods.get()}, r.company);
	const Vec2 most = this->land.Reach();
	uint32_t found = 0;
	int plans = 0;
	for (double side : {60.0, -60.0, 110.0, -110.0, 170.0, -170.0, 240.0, -240.0, 310.0, -310.0, 0.0}) for (double on : {0.0, 90.0, 180.0, -90.0}) {
		if (wide > 0 && side == 0 && on < 180) continue;
		const Vec2 a = base + way.Left() * (side + (side > 0 ? wide : side < 0 ? -wide : 0)) + way * ((first ? on : -on) - PLATFORM / 2);
		const Vec2 end = a + way * PLATFORM;
		bool free = std::max({std::abs(a.x), std::abs(a.y) + most.x - most.y, std::abs(end.x), std::abs(end.y) + most.x - most.y}) < most.x - 260;
		double low = 1e9, high = -1e9;
		for (double s = first ? -SPUR - 25 : -60; free && s <= PLATFORM + 60; s += 25) {
			const Vec2 p = a + way * s;
			const double here = this->land.Height(p.x, p.y);
			if (this->land.Water(p.x, p.y, here) != Terrain::NO_WATER || around->InTheWay({p.x, p.y, here}, 13) || around->OnStation({p.x, p.y, here}, 13) || around->ForeignLand(p, 13)) free = false;
			if (free) for (uint32_t id : this->net->Near(p.x - 16, p.y - 16, p.x + 16, p.y + 16)) if (NearestOf(*this->net->GetEdge(id), p).distance < 16) { free = false; break; }
			low = std::min(low, here); high = std::max(high, here);
		}
		if (!free || high - low > 6) continue;
		if (party.type == Party::Type::Town) {
			double homes = 0;
			for (const BuildingPtr &b : this->towns->buildings.Near(a - Vec2{350, 350}, end + Vec2{350, 350})) homes += b->Homes();
			if (homes < 80) continue;
		}
		if (found++ < turn) continue;
		if (++plans > 6) return false;
		const StationDraft d = this->PlatformDraft(a, way);
		const StationPlan plan = PlanStation(this->Here(), this->stations->Plan(), r.company, d, {-most.x, -most.y, most.x, most.y}, around.get());
		if (!plan.ok) continue;
		/* The height of the track where the line begins or ends. */
		const Vec2 gate = first ? end : a;
		const Hit h = plan.after ? plan.after->Nearest(gate, 6, Kind::Track) : Hit{};
		if (!h.edge) continue;
		const Edge &track = *plan.after->GetEdge(h.edge);
		z = track.Z(h.s);
		slope = (track.Z(track.Length()) - track.Z(0)) / track.Length() * (track.path.Direction(h.s).Dot(way) > 0 ? 1 : -1);
		out = a;
		return true;
	}
	return false;
}

StationDraft World::PlatformDraft(Vec2 a, Vec2 way) const
{
	StationDraft d;
	d.ax = Mm(a.x); d.ay = Mm(a.y); d.bx = Mm(a.x + way.x * PLATFORM); d.by = Mm(a.y + way.y * PLATFORM);
	d.tracks = 1; d.join = JOIN_NONE;
	return d;
}

/** The track behind the first platform. @param a Where the platform begins. */
Draft World::SpurDraft(Vec2 a, Vec2 way) const
{
	Draft d;
	const Vec2 end = a - way * SPUR;
	d.kind = Kind::Track; d.ax = Mm(a.x); d.ay = Mm(a.y); d.bx = Mm(end.x); d.by = Mm(end.y);
	return d;
}

/** Works out the places and the way between them. False: this does not go. */
bool World::Prepare(Rival &r)
{
	RivalLine &l = r.plan;
	const uint32_t turn = r.tries;
	auto middle = [&](const Party &p, Vec2 &out) {
		if (p.type == Party::Type::Town) { auto t = this->towns->list.find(p.id); if (t == this->towns->list.end()) return false; out = t->second.Centre(); return true; }
		auto i = this->economy->industries.find(p.id);
		if (i == this->economy->industries.end() || i->second.gone) return false;
		out = i->second.site->Middle();
		return true;
	};
	Vec2 a, b;
	if (!middle(l.from, a) || !middle(l.to, b)) return false;
	const auto around = this->LookAround({std::shared_ptr<void>(), this->woods.get()}, r.company);
	RouteWish wish;
	r.drafts.clear();
	r.price = 0;
	if (l.kind == RivalLine::Kind::Town || l.kind == RivalLine::Kind::Coach) {
		const TownData &s = this->towns->list.at(l.from.id), &t = this->towns->list.at(l.to.id);
		const std::vector<Vec2> one = this->StopsIn(r, s, {1e7, 0}, 0, 1e9);
		if (turn >= std::min<size_t>(one.size(), 4)) return false;
		l.at[0] = one[turn];
		const bool inside = l.kind == RivalLine::Kind::Town;
		const std::vector<Vec2> two = this->StopsIn(r, t, l.at[0], inside ? 450 : 0, inside ? 1600 : 1e9);
		if (two.empty()) return false;
		l.at[1] = two[0];
		auto linked = [&](Vec2 p, Vec2 q, double most) { return !WayAlong(*this->net, this->net->Nearest(p, 10, Kind::Road), this->net->Nearest(q, 10, Kind::Road), Kind::Road, most, false).empty(); };
		if (inside) {
			/* A longer ride brings more, so of two good places the further one. */
			double best = 0;
			for (Vec2 q : two) if (const double far = (q - l.at[0]).Length(), worth = this->CatchAt(r, q) * std::min(far, 1000.0); worth > best && linked(l.at[0], q, far * 2.2 + 200)) { best = worth; l.at[1] = q; }
			return best > 0;
		}
		if (linked(l.at[0], l.at[1], (l.at[1] - l.at[0]).Length() * 1.8 + 400)) return true;
		if (!this->GateOf(s, b, turn, wish.a) || !this->GateOf(t, a, turn, wish.b)) return false;
		if (!linked(l.at[0], wish.a, 4000) || !linked(l.at[1], wish.b, 4000)) return false;
	} else if (l.kind == RivalLine::Kind::Truck) {
		if (!this->BesideWorks(this->economy->industries.at(l.from.id), b, turn, wish.a)) return false;
		if (l.to.type == Party::Type::Town) {
			const Hit h = this->net->Nearest(b, 250, Kind::Road);
			if (!h.edge) return false;
			l.at[1] = this->net->GetEdge(h.edge)->path.At(h.s);
			const Hit k = this->net->Nearest(wish.a, 5, Kind::Road);
			if (k.edge && !WayAlong(*this->net, k, h, Kind::Road, (wish.a - l.at[1]).Length() * 1.8 + 400, false).empty()) { l.at[0] = wish.a; return true; }
			if (!this->GateOf(this->towns->list.at(l.to.id), a, turn, wish.b)) return false;
		} else {
			if (!this->BesideWorks(this->economy->industries.at(l.to.id), a, turn, wish.b)) return false;
			l.at[1] = wish.b;
		}
		l.at[0] = wish.a;
		const Hit h = this->net->Nearest(wish.a, 5, Kind::Road), k = this->net->Nearest(wish.b, 5, Kind::Road);
		if (h.edge && k.edge && !WayAlong(*this->net, h, k, Kind::Road, (wish.a - wish.b).Length() * 1.8 + 400, false).empty()) return true;
	} else {
		const Vec2 way = (b - a).Unit();
		/* A little turned, when it does not go straight. */
		static constexpr double TURNS[] = {0, 0, 0.35, -0.35, 0.7};
		if (turn >= 5) return false;
		const double angle = TURNS[turn];
		r.ways[0] = way * Cos(angle) + way.Left() * Sin(angle);
		r.ways[1] = way * Cos(angle) - way.Left() * Sin(angle);
		const bool other = turn == 1; // Another place for the platforms.
		if (!this->PlatformAt(r, l.from, r.ways[0], other, true, l.at[0], wish.a_z, wish.a_slope) || !this->PlatformAt(r, l.to, r.ways[1], other, false, l.at[1], wish.b_z, wish.b_slope)) return false;
		wish.kind = Kind::Track;
		wish.a = l.at[0] + r.ways[0] * PLATFORM; wish.b = l.at[1];
		wish.level = true;
		wish.leave = r.ways[0]; wish.arrive = r.ways[1];
	}
	const Route route = FindRoute(this->land, *this->net, *around, wish);
	if (route.drafts.empty()) return false;
	r.drafts = route.drafts;
	return r.drafts.size() < 60;
}

/* ---------------------------------------------------------------- One small thing at a time */

/** A stop or a depot beside a road, near a place. */
Result World::NearRoad(const Rival &r, Vec2 p, double least, double most, uint32_t turn, bool shed, Vec2 &at)
{
	/* The industry must be in reach. */
	const Industry *works = nullptr;
	if (!shed && r.plan.kind == RivalLine::Kind::Truck && (r.stage != Rival::Stage::Second || r.plan.to.type == Party::Type::Industry)) { auto i = this->economy->industries.find(r.stage == Rival::Stage::Second ? r.plan.to.id : r.plan.from.id); if (i != this->economy->industries.end()) works = &i->second; }
	std::vector<std::tuple<double, uint32_t, int>> places;
	for (uint32_t id : this->net->Near(p.x - most, p.y - most, p.x + most, p.y + most)) {
		const Edge &e = *this->net->GetEdge(id);
		if (e.kind != Kind::Road || e.one_way || !HasDoors(e.road) || (e.owner && e.owner != r.company) || e.Length() < 30) continue;
		const int parts = std::max(1, int(e.Length() / 30));
		for (int k = 0; k < parts; k++) {
			const double s = e.Length() * (k + 0.5) / parts;
			const double far = (e.path.At(s) - p).Length();
			if (const double slope = (e.Z(std::min(e.Length(), s + 10)) - e.Z(std::max(0.0, s - 10))) / 20; std::abs(slope) > 0.04 || (works && works->site->Distance(e.path.At(s)) > tune::REACH_TRUCK - 30)) continue;
			if (far >= least && far <= most && OnGround(e, std::max(0.0, s - 12), std::min(e.Length(), s + 12))) places.push_back({far, id, k});
		}
	}
	std::sort(places.begin(), places.end());
	Result out;
	out.message = "There is no road here.";
	const size_t each = shed ? 6 : 6;
	for (size_t n = turn * each; n < std::min(places.size(), (turn + 1) * each); n++) {
		const auto [far, id, k] = places[n];
		const EdgePtr e = this->net->edges[id];
		if (!e) continue;
		const double s = e->Length() * (k + 0.5) / std::max(1, int(e->Length() / 30));
		at = e->path.At(s);
		if (!shed) {
			StationDraft d;
			d.kind = r.plan.kind == RivalLine::Kind::Truck ? StopKind::Truck : StopKind::Bus;
			d.ax = Mm(at.x); d.ay = Mm(at.y); d.join = JOIN_NONE;
			out = this->Act(r, BuildStation{d});
		} else for (double side : {6.0, -6.0}) {
			const Vec2 q = at + e->path.Direction(s).Left() * side;
			if (const Vec2 middle = at + (q - at) * 3; this->towns->buildings.At(middle, 7)) continue;
			out = this->Act(r, BuildRoads{{RoadTool::Yard, Mm(q.x), Mm(q.y), Rule::Auto}});
			if (out.ok) { at = this->traffic->Plan()->yards.at(out.id).p.XY() + this->traffic->Plan()->yards.at(out.id).in * 8; break; }
		}
		if (out.ok) return out;
	}
	return out;
}

/** One more vehicle for a line. 0: it does not go now. */
uint32_t World::BuyFor(const Rival &r, RivalLine &l)
{
	const int32_t year = DateOf(this->economy->clock.calendar).year;
	std::vector<Order> orders(2);
	const bool freight = l.cargo != Cargo::People;
	for (int i = 0; i < 2; i++) orders[size_t(i)].target = l.stops[i];
	if (freight) orders[0].load = Loading::FullAny;
	if (freight) orders[1].load = Loading::Nothing;
	uint32_t id = 0;
	if (l.kind == RivalLine::Kind::Train) {
		const std::vector<uint16_t> models = BestTrain(l.cargo, year, freight ? 160 : 180);
		if (models.empty()) return 0;
		const Result bought = this->Act(r, TrainCommand{BuyTrain{l.yard, models, 0}});
		if (!bought.ok) return 0;
		id = bought.id;
		if (freight) this->Act(r, TrainCommand{Refit{id, l.cargo, -1}});
		this->Act(r, TrainCommand{SetOrders{id, orders}});
		this->Act(r, TrainCommand{RunTrain{id, true}});
	} else {
		const int model = BestRoad(l.cargo, year);
		if (model < 0) return 0;
		const Result bought = this->Act(r, TrafficCommand{BuyRoad{l.yard, uint16_t(model), l.cargo}});
		if (!bought.ok) return 0;
		id = bought.id;
		if (l.vehicles.empty()) this->Act(r, TrafficCommand{SetOrders{id, orders}});
		else this->Act(r, TrafficCommand{UseOrders{id, l.vehicles[0], true}});
		this->Act(r, TrafficCommand{RunTrain{id, true}});
	}
	l.vehicles.push_back(id);
	l.bought = this->economy->clock.day;
	return id;
}

/** Looks after one of its lines: more vehicles where many wait, better models, and an end to what loses money. */
void World::LookAfter(Rival &r, RivalLine &l)
{
	const int32_t day = this->economy->clock.day;
	const bool rail = l.kind == RivalLine::Kind::Train;
	auto unit = [&](uint32_t id) -> const Unit * {
		if (rail) { auto t = this->railway->trains.find(id); return t == this->railway->trains.end() || t->second.company != r.company ? nullptr : &t->second; }
		auto v = this->traffic->vehicles.find(id);
		return v == this->traffic->vehicles.end() || v->second.company != r.company ? nullptr : &v->second;
	};
	std::erase_if(l.vehicles, [&](uint32_t id) { return !unit(id); });
	if (l.closing) {
		if (l.vehicles.empty()) return;
		const Unit &u = *unit(l.vehicles[0]);
		if (u.state == TrainState::InDepot && u.stopped) { if (rail) this->Act(r, TrainCommand{SellCars{u.id, 0, 0}}); else this->Act(r, TrafficCommand{SellRoad{u.id}}); }
		for (uint32_t id : l.vehicles) if (const Unit *v = unit(id); v && !(v->to_depot && v->stay) && v->state != TrainState::InDepot) { if (rail) this->Act(r, TrainCommand{SendToDepot{id, true}}); else this->Act(r, TrafficCommand{SendToDepot{id, true}}); }
		else if (v && v->state == TrainState::InDepot && !v->stopped) { if (rail) this->Act(r, TrainCommand{RunTrain{id, false}}); else this->Act(r, TrafficCommand{RunTrain{id, false}}); }
		return;
	}
	auto close = [&] { l.closing = true; r.avoid[KeyOf(l)] = day + 6 * YEAR; };
	if (!this->stations->all.contains(l.stops[0]) || !this->stations->all.contains(l.stops[1])) { close(); return; }
	if (l.vehicles.empty()) { if (!this->BuyFor(r, l) && day - l.bought > YEAR) close(); return; }
	int64_t won = 0, room = 0;
	int stuck = 0, whole = 0;
	for (uint32_t id : l.vehicles) {
		const Unit &u = *unit(id);
		won += u.earned - u.cost + u.earned_before - u.cost_before;
		whole += u.whole_year;
		stuck += u.trouble == Unit::Trouble::NoWay && int64_t(this->tick) - u.trouble_since > World::MONTH * 3;
		for (const Hold &h : u.holds) room += h.room;
	}
	if (stuck > 0 && stuck == int(l.vehicles.size())) { close(); return; }
	if (day - l.begun > 3 * YEAR && whole == int(l.vehicles.size()) && won < 0) { close(); return; }
	/* More vehicles, while each of them is busy. */
	const size_t most = rail ? 1 : l.kind == RivalLine::Kind::Truck ? 14 : 8;
	const int64_t each = std::max<int64_t>(1, room / int64_t(l.vehicles.size()));
	if (l.vehicles.size() >= most || day - l.bought < (r.skill == 2 ? 20 : r.skill == 1 ? 40 : 120)) return;
	int64_t waiting = 0;
	for (int i = 0; i < (l.cargo == Cargo::People ? 2 : 1); i++) for (const Packet &p : this->stations->all.at(l.stops[i]).waiting.packets) if (p.kind == l.cargo) waiting += p.amount;
	int64_t price = 60 * K;
	if (const int m = rail ? -1 : BestRoad(l.cargo, DateOf(this->economy->clock.calendar).year); m >= 0) price = RoadModels()[size_t(m)].price;
	if (waiting > each * 3 / 2 && (won > price * int64_t(l.vehicles.size()) / 9 || (day - l.begun < YEAR && l.vehicles.size() < l.wanted)) && this->economy->companies.at(r.company).cash > 150 * K) this->BuyFor(r, l);
}

/** Money, new models and the headquarters. */
void World::KeepHouse(Rival &r)
{
	const Company &me = this->economy->companies.at(r.company);
	if (me.loan > 0 && me.cash > me.loan / 3 + 2500 * K) this->Act(r, EconomyCommand{Repay{std::min(me.loan, (me.cash - 2000 * K) / tune::LOAN_STEP * tune::LOAN_STEP)}});
	if (me.cash < 0) this->Act(r, EconomyCommand{Borrow{0}});
	if (!me.head.built && !r.lines.empty() && me.cash > 1500 * K) {
		const Vec2 near = r.lines[0].at[0];
		for (int i = 0; i < 4; i++) {
			const double turn = r.random.Below(6283) / 1000.0;
			const double far = 60 + r.random.Below(220);
			if (this->Act(r, EconomyCommand{PlaceHead{Mm(near.x + Cos(turn) * far), Mm(near.y + Sin(turn) * far), int32_t(r.random.Below(360000))}}).ok) break;
		}
	}
	/* A better model takes the place of an old one when that has to go. */
	const int32_t year = DateOf(this->economy->clock.calendar).year;
	std::set<std::pair<uint16_t, Cargo>> have;
	for (auto &[id, v] : this->traffic->vehicles) if (v.company == r.company) have.insert({v.model, v.kind});
	for (auto [model, cargo] : have) if (!OnSale(RoadModels()[model], year)) if (const int now = BestRoad(cargo == NOTHING ? RoadModels()[model].load : cargo, year); now >= 0 && now != model) this->Act(r, TrafficCommand{ReplaceModel{0, model, uint16_t(now), false, true}});
}

void World::Think(Rival &r)
{
	using Stage = Rival::Stage;
	const int32_t day = this->economy->clock.day;
	const bool rail = r.plan.kind == RivalLine::Kind::Train;
	RivalLine &l = r.plan;
	r.next = int64_t(this->tick) + PACE[r.skill];
	switch (r.stage) {
		case Stage::Rests: {
			/* Its lines first, one each time, and all of them about once a month. */
			if (r.turn < r.lines.size()) {
				RivalLine &line = r.lines[r.turn];
				this->LookAfter(r, line);
				if (line.closing && line.vehicles.empty()) { r.plan = line; r.lines.erase(r.lines.begin() + r.turn); r.stage = Stage::Tears; r.part = r.tries = 0; return; }
				r.turn++;
				return;
			}
			if (day - r.looked >= 28) { r.looked = day; r.turn = 0; this->KeepHouse(r); return; }
			if (r.lines.size() >= LINES[r.skill] || this->FundsOf(r) < 1200 * K || !this->FindIdea(r)) { r.next += 400; return; }
			r.stage = Stage::Looks;
			return;
		}
		case Stage::Looks:
			if (this->Prepare(r)) { r.stage = Stage::Checks; r.part = 0; return; }
			if (++r.tries < 5) return;
			this->GiveUp(r, 2 * YEAR);
			return;
		case Stage::Checks: {
			if (r.part < r.drafts.size()) {
				/* On top of the part before it, as it will be built. */
				const auto around = this->LookAround({std::shared_ptr<void>(), this->woods.get()}, r.company);
				Draft &d = r.drafts[r.part];
				Plan last;
				NetworkPtr base = this->net;
				if (rail) for (int n = 0; n < 2; n++) if (n == 0 ? r.part == 0 : r.part + 1 == r.drafts.size()) {
					const Vec2 most = this->land.Reach();
					const StationPlan there = PlanStation({&this->land, *base, *this->houses, this->spots, this->map.get(), &this->towns->buildings, this->stations->Plan().get()}, this->stations->Plan(), r.company, this->PlatformDraft(l.at[n], r.ways[n]), {-most.x, -most.y, most.x, most.y}, around.get());
					if (!there.ok || !there.after) { r.stage = Stage::Looks; if (++r.tries >= 5) this->GiveUp(r, 2 * YEAR); return; }
					base = there.after;
					/* The track to the depot as well. */
					if (n == 0) if (const Plan spur = MakePlan(this->land, *base, *this->houses, this->SpurDraft(l.at[0], r.ways[0]), around.get()); !spur.ok) { r.stage = Stage::Looks; if (++r.tries >= 5) this->GiveUp(r, 2 * YEAR); return; }
				}
				if (r.part > 0) {
					last = MakePlan(this->land, *base, *this->houses, r.drafts[r.part - 1], around.get());
					if (last.ok) { d.ax = Mm(last.line.back().x); d.ay = Mm(last.line.back().y); }
				}
				const Plan plan = MakePlan(this->land, last.ok ? *last.after : *base, *this->houses, d, around.get());
				if (!plan.ok) { r.stage = Stage::Looks; if (++r.tries >= 5) this->GiveUp(r, 2 * YEAR); return; }
				r.price += plan.cost;
				r.part++;
				return;
			}
			if (rail) for (uint16_t m : BestTrain(l.cargo, DateOf(this->economy->clock.calendar).year, l.cargo == Cargo::People ? 180 : 160)) r.price += TrainModels()[m].price;
			else if (const int m = BestRoad(l.cargo, DateOf(this->economy->clock.calendar).year); m >= 0) r.price += RoadModels()[size_t(m)].price * std::clamp<uint32_t>(l.wanted / 2, 2, 4);
			r.price += r.price / 8 + (rail ? 700 : 150) * K; // Stops and a depot. And banks are a little dearer when one part follows the other.
			r.part = r.tries = 0;
			/* Not when it would hardly ever earn that back. */
			if (r.price > this->FundsOf(r) * 9 / 10 || r.price > l.income * (rail && r.nature == Nature::Railwayman ? 16 : 12)) { this->GiveUp(r, 2 * YEAR); return; }
			r.stage = Stage::Saves;
			return;
		}
		case Stage::Saves: {
			const Company &me = this->economy->companies.at(r.company);
			if (me.cash < r.price && !this->economy->settings[Setting::Unlimited] && !this->Creative()) {
				const int64_t need = (r.price - me.cash + tune::LOAN_STEP - 1) / tune::LOAN_STEP * tune::LOAN_STEP;
				if (!this->Act(r, EconomyCommand{Borrow{std::min(need, (this->economy->MostLoan() - me.loan) / tune::LOAN_STEP * tune::LOAN_STEP)}}).ok || me.cash < r.price) { if (++r.tries > 30) this->GiveUp(r, YEAR / 2); r.next += 300; return; }
			}
			r.tries = 0;
			r.joined = false;
			r.stage = rail || r.drafts.empty() ? Stage::First : Stage::Lays;
			return;
		}
		case Stage::First: case Stage::Second: {
			const int n = r.stage == Stage::Second;
			Result done;
			if (rail) done = this->Act(r, BuildStation{this->PlatformDraft(l.at[n], r.ways[n])});
			else {
				Vec2 at = l.at[n];
				done = this->NearRoad(r, l.at[n], 0, l.kind == RivalLine::Kind::Truck ? 190 : 120, r.tries, false, at);
				if (done.ok) l.at[n] = at;
			}
			if (!done.ok) { if (rail || ++r.tries > 3) this->GiveUp(r, YEAR); return; }
			l.stops[n] = done.id;
			if (n == 1 && l.cargo != Cargo::People) if (const Station &s = this->stations->all.at(done.id); s.looked && !(s.accepts >> int(l.cargo) & 1)) { this->GiveUp(r, 3 * YEAR); return; }
			r.tries = 0;
			if (rail) l.at[n] = l.at[n] + r.ways[n] * (PLATFORM / 2);
			r.stage = n == 0 ? Stage::Second : rail ? Stage::Lays : Stage::Shed;
			return;
		}
		case Stage::Lays: {
			if (r.part >= r.drafts.size()) {
				r.part = 0;
				r.stage = rail ? Stage::Shed : Stage::First;
				if (!rail && WayAlong(*this->net, this->net->Nearest(l.at[0], 30, Kind::Road), this->net->Nearest(l.at[1], 30, Kind::Road), Kind::Road, 20000, false).empty()) this->GiveUp(r, YEAR);
				return;
			}
			Draft d = r.drafts[r.part];
			if (r.joined) { d.ax = Mm(r.end.x); d.ay = Mm(r.end.y); }
			const NetworkPtr before = this->net;
			const Result done = this->Act(r, Build{d});
			if (!done.ok) { this->GiveUp(r, YEAR); return; }
			for (const EdgePtr &e : this->net->edges) if (e && e->owner == r.company && !before->GetEdge(e->id)) l.track.push_back(e->path.At(e->Length() / 2));
			r.joined = true;
			r.end = done.end.XY();
			r.part++;
			return;
		}
		case Stage::Shed: {
			Result done;
			if (rail) {
				const Vec2 a = l.at[0] - r.ways[0] * (PLATFORM / 2), end = a - r.ways[0] * SPUR;
				if (r.part == 0) {
					done = this->Act(r, Build{this->SpurDraft(a, r.ways[0])});
					if (done.ok) { l.track.push_back((a + end) * 0.5); r.end = done.end.XY(); r.part = 1; return; }
				} else {
					RailDraft d;
					d.tool = RailTool::Depot; d.ax = Mm(r.end.x); d.ay = Mm(r.end.y);
					done = this->Act(r, BuildRails{d});
					if (done.ok) for (auto &[id, depot] : this->railway->Plan()->depots) if ((depot.p.XY() - r.end).Length() < 12) { l.yard = id; l.shed = depot.p.XY() + depot.in * 8; }
				}
				if (!done.ok || !l.yard) { this->GiveUp(r, YEAR); return; }
			} else {
				Vec2 at;
				done = this->NearRoad(r, l.at[0], 40, 700, r.tries, true, at);
				if (!done.ok) { if (++r.tries > 8) this->GiveUp(r, YEAR); return; }
				l.yard = done.id; l.shed = at;
			}
			r.stage = Stage::Buys;
			r.part = r.tries = 0;
			return;
		}
		case Stage::Buys: {
			const uint32_t wanted = rail ? 1 : std::clamp<uint32_t>(l.wanted / 2, 2, 4);
			if (this->BuyFor(r, l)) { if (++r.part < wanted) { r.next += 200; return; } }
			else if (r.part == 0) {
				/* So close to the first journey it rather waits for money. */
				this->Act(r, EconomyCommand{Borrow{0}});
				r.next += 400;
				if (++r.tries > 40) this->GiveUp(r, YEAR);
				return;
			}
			l.id = r.next_line++;
			l.begun = day;
			if (!rail) l.track.clear(); // Roads are of use to everybody, so they stay.
			if (r.lines.empty()) { this->Act(r, TrafficCommand{Renewal{true, 500 * K}}); this->Act(r, TrainCommand{Renewal{true, 1000 * K}}); }
			r.lines.push_back(l);
			l = {};
			r.drafts.clear();
			r.stage = Stage::Rests;
			r.part = 0;
			return;
		}
		case Stage::Tears: {
			/* Vehicles of a plan that failed halfway. */
			if (!l.vehicles.empty()) { l.closing = true; this->LookAfter(r, l); if (!l.vehicles.empty()) return; }
			if (this->economy->companies.at(r.company).cash < 100 * K && this->FundsOf(r) < 1000000 * K) { this->Act(r, EconomyCommand{Borrow{tune::LOAN_STEP}}); if (++r.part < 40) { r.next += 400; return; } }
			auto away = [&](Vec2 p) { return this->Act(r, Remove{Mm(p.x), Mm(p.y)}).ok; };
			auto mine = [&](Vec2 p) { const Target t = FindTarget(*this->net, *this->houses, p, this->LookAround({std::shared_ptr<void>(), this->woods.get()}, r.company).get()); return !t.building && t.house < 0 && this->OwnerOf(t) == r.company; };
			/* After some tries it leaves something that cannot go, and does the rest. */
			auto later = [&] { if (++r.tries > 6) { r.tries = 0; return false; } r.next += 100; return true; };
			if (l.yard) {
				const bool there = rail ? this->railway->Plan()->depots.contains(l.yard) : this->traffic->Plan()->yards.contains(l.yard);
				if (there && !(mine(l.shed) && away(l.shed)) && later()) return;
				l.yard = 0;
				return;
			}
			for (uint32_t &stop : l.stops) if (stop) {
				/* One part after another. */
				const Layout &plan = *this->stations->Plan();
				Vec2 at;
				bool found = false;
				for (auto &[id, slab] : plan.slabs) if (!found && slab.station == stop) { at = slab.At(slab.Length() / 2).XY(); found = true; }
				for (auto &[id, berth] : plan.berths) if (!found && berth.station == stop && berth.side) { at = berth.line[berth.line.size() / 2]; found = true; }
				if (found && (away(at) || later())) return;
				stop = 0;
				return;
			}
			if (!l.track.empty()) { if (mine(l.track.back()) && !away(l.track.back()) && later()) return; l.track.pop_back(); r.tries = 0; return; }
			l = {};
			r.stage = Stage::Rests;
			r.tries = r.part = 0;
			return;
		}
		default: r.stage = Stage::Rests; return;
	}
}

/* ---------------------------------------------------------------- Who plays */

void World::StepRivals()
{
	if (this->tick % TURN != 7) return;
	Rivals &all = this->rivals;
	const Settings &settings = this->economy->settings;
	std::erase_if(all.all, [&](const auto &one) { auto c = this->economy->companies.find(one.first); return c == this->economy->companies.end() || !c->second.computer; });
	if (this->tick / MONTH != (this->tick - TURN) / MONTH && this->tick > uint64_t(TURN)) {
		int now = 0;
		for (auto &[id, c] : this->economy->companies) now += c.computer;
		if (now < settings[Setting::Rivals] && ++all.months >= settings[Setting::RivalMonths]) {
			all.months = 0;
			this->economy->Do(0, StartCompany{true}, *this);
		}
	}
	for (auto &[id, c] : this->economy->companies) {
		if (!c.computer || all.all.contains(id)) continue;
		Rival r;
		r.company = id;
		r.skill = uint8_t(std::clamp(settings[Setting::RivalSkill], 0, 2));
		r.random.state = all.random.Next();
		r.next = int64_t(this->tick) + 200;
		if (const int32_t wish = settings[Setting::RivalNature]; wish > 0) r.nature = Nature(std::min(wish, int32_t(Nature::COUNT)) - 1);
		else {
			/* The one that the fewest have. */
			std::array<int, size_t(Nature::COUNT)> have{};
			for (auto &[n, o] : all.all) have[size_t(o.nature)]++;
			const uint32_t first = all.random.Below(uint32_t(Nature::COUNT));
			r.nature = Nature(first);
			for (uint32_t k = 0; k < uint32_t(Nature::COUNT); k++) if (const Nature n = Nature((first + k) % uint32_t(Nature::COUNT)); have[size_t(n)] < have[size_t(r.nature)]) r.nature = n;
		}
		static const char *names[] = {" City Buses", " Coaches", " Haulage", " Railway"};
		const std::string last = c.manager.substr(c.manager.rfind(' ') + 1);
		this->Act(r, EconomyCommand{NameCompany{last + names[size_t(r.nature)], ""}});
		all.all[id] = r;
		break; // One each time, because the list of companies was used.
	}
	Rival *one = nullptr;
	for (auto &[id, r] : all.all) if (r.next <= int64_t(this->tick) && (!one || r.next < one->next)) one = &r;
	if (one) this->Think(*one);
}

} // namespace rv
