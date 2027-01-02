// Riverfold: what a computer rival does. It only gives commands, as a player would, and pays for them.
#include "rv/route.h"
#include "rv/walk.h"
#include "rv/tuning.h"
#include "rv/world.h"
#include "rv/safe.h"
#include <algorithm>
#include <set>

namespace rv {

namespace {

constexpr int64_t K = 100000;              // A thousand, in cents.
constexpr int TURN = 10;                   // Steps between two actions of any rival.
constexpr int CARE = 5;                    // And between two looks at a line that is there.
constexpr int64_t PACE[3] = {120, 60, 30}; // Steps between two actions of one rival, for each skill.
constexpr int64_t IDLE = 3000, IDLE_LARGE = 12000; // Steps. Two months of waiting for a load, or behind others who do, is more than a line needs. Trains, ships and aircraft need more, and block nobody.
constexpr uint32_t WAYS_EACH = 40;         // Ways for a railway that it looks at in one step: about 5 ms.
constexpr int64_t QUEUED = 200;            // Behind others in a street. Whenever one is full, they move up.
constexpr int64_t PATIENCE = 6000;         // Steps, four months, for a full ship or train.
constexpr double WET_METRE = 1.3 * K;  ///< What a metre over water adds to a road or a track: a bridge, or a way around.
constexpr double QUAY_TRIPS = 0.05; ///< Journeys in a month for each inhabitant near a dock, seen in long games.
constexpr uint32_t SHORE = 1000, WAY = 100; // What Rival::part counts while it looks for docks, or for a way for a railway.
constexpr size_t LINES[3] = {8, 20, 50};
constexpr int32_t YEAR = 365;
constexpr double PLATFORM = 140;           // Metres.
/* Where a line leaves a platform the first bend decides which valley it finds, so it tries that nearer and farther away. */
constexpr double LEADS[] = {1, 2.5, 5};
constexpr uint32_t WAYS = 3;               // So many ways between two platforms, and then other platforms. Rival::tries counts them.
constexpr double SPUR = 90;                // Of the track to the depot.
constexpr double HARD_METRE = 1.2 * K;        // About what a metre of railway costs more on a bridge or in a tunnel.
constexpr int64_t DREAM = 9;              // So many times what a year brings may a railway cost, for who loves trains. It begins with one train, and more follow on the same track.
constexpr int DOCK = 2;                    // The size of its docks.

int32_t Mm(double v) { return int32_t(std::llround(v * 1000)); }

/** Its place in the list of plans that did not work. */
uint64_t KeyOf(const RivalLine &l)
{
	return (uint64_t(l.kind) << 60) ^ (uint64_t(l.cargo) << 52) ^ (uint64_t(l.from.type) << 50) ^ (uint64_t(l.to.type) << 48) ^ (uint64_t(l.from.id) << 24) ^ uint64_t(l.to.id);
}

/** People and letters go both ways. Everything else comes from one end, and waits until the vehicle is full. */
bool BothWays(Cargo cargo) { return SpecOf(cargo).group == CargoGroup::People; }
constexpr size_t FULL_LINE = 8; ///< So many buses, before a company thinks of trams.
int32_t YearOf(const Economy &e) { return e.clock.calendar ? DateOf(e.clock.calendar).year : 1925; }
/** Whether anybody can buy it now in this world. */
template <class M> bool ForSale(const M &m, const Economy &e) { return OnSale(m, YearOf(e), e.settings[Setting::Climate]); }
/** The best model on sale for this cargo, or -1. Of the trams only those with two cabs, because they need no loop at the ends. */
int BestRoad(Cargo cargo, const Economy &e, bool tram = false)
{
	int best = -1;
	double most = 0;
	for (size_t i = 0; i < RoadModels().size(); i++) {
		const RoadModel &m = RoadModels()[i];
		if (m.tram != tram || (tram && !m.cab) || !ForSale(m, e)) continue;
		/* What it can carry for what it costs in a year. Its place on the road and at the stop counts as 30,000, so that it is not the smallest one. */
		const double worth = double(RoomFor(m, cargo)) * (m.kmh + 20) / (double(m.price) / m.life + double(m.running) + 30 * K);
		if (worth > most) { most = worth; best = int(i); }
	}
	return best;
}
/** An engine and its wagons for a cargo on this kind of track, as long as the platform. */
std::vector<uint16_t> BestTrain(Cargo cargo, const Economy &e, Rail track)
{
	const int32_t units = cargo == Cargo::People ? 180 : 160;
	int wagon = -1;
	double best = 0;
	for (size_t i = 0; i < TrainModels().size(); i++) {
		const TrainModel &m = TrainModels()[i];
		if (m.engine || m.partner >= 0 || !Carries(track, m.needs) || !ForSale(m, e) || RoomFor(m, cargo) <= 0) continue;
		if (const double worth = double(RoomFor(m, cargo)) / m.length * (m.kmh + 60); worth > best) { best = worth; wagon = int(i); }
	}
	if (wagon < 0) return {};
	const TrainModel &w = TrainModels()[size_t(wagon)];
	const int wanted = std::clamp(units / std::max(1, RoomFor(w, cargo)), 2, 12);
	std::vector<uint16_t> out;
	best = 0;
	for (size_t i = 0; i < TrainModels().size(); i++) {
		const TrainModel &m = TrainModels()[i];
		if (!m.engine || m.partner >= 0 || m.needs != track || !ForSale(m, e) || m.kmh < 1 || m.power < 1) continue;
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

/** Ships for a cargo that float in so many decimetres of water, the best one first. */
std::vector<int> BestShips(Cargo cargo, const Economy &e, int32_t depth)
{
	std::vector<std::pair<double, int>> good;
	for (size_t i = 0; i < ShipModels().size(); i++) {
		const ShipModel &m = ShipModels()[i];
		if (!ForSale(m, e) || m.size.draught + 4 > depth || RoomFor(m, cargo) <= 0) continue;
		good.push_back({-double(RoomFor(m, cargo)) * (m.kmh + 10) / double(m.price + 8 * m.running + 400 * K), int(i)});
	}
	std::sort(good.begin(), good.end());
	std::vector<int> out;
	for (auto &[worth, i] : good) out.push_back(i);
	return out;
}
constexpr int32_t PAD = 6; // The field for helicopters with a hangar.
bool ForRotors(int32_t size) { return FieldOf(size).length <= 0; }
/** The best aircraft that can use this size of airport and fly so far, or -1. Mail and valuables go in the one for people, because a company replaces a model by one other everywhere. @param spare Airports lie farther apart than the middles of their towns. When they are built there is nothing more to add. */
int BestPlane(const Economy &e, int32_t size, double far, Cargo cargo, double spare = 1.3)
{
	if (Known(cargo) && (SpecOf(cargo).look == CargoLook::Bags || SpecOf(cargo).look == CargoLook::Safe)) cargo = Cargo::People;
	const FieldSpec &f = FieldOf(size);
	int best = -1;
	double most = 0;
	for (size_t i = 0; i < PlaneModels().size(); i++) {
		const PlaneModel &m = PlaneModels()[i];
		if (!ForSale(m, e) || m.Rises() != ForRotors(size) || m.runway > f.length || !Fits(f, m.span / 10.0, m.length / 10.0) || m.range < far * spare || RoomFor(m, cargo) <= 0) continue;
		if (const double worth = double(RoomFor(m, cargo)) * (m.kmh + 100) / double(m.price + 8 * m.running + 600 * K); worth > most) { most = worth; best = int(i); }
	}
	return best;
}
constexpr int32_t FIELDS_OF_RIVALS[] = {3, 2, 7, 1}; // From the largest to the smallest. The two largest cost more than a rival earns with them.
/** The largest airport that it can pay twice, with aircraft for it. For cargo the smallest one, because a few aircraft carry all that there is. 0: none. */
int32_t BestField(const Economy &e, double far, int64_t funds, Cargo cargo)
{
	const int32_t year = YearOf(e);
	int32_t best = 0;
	for (const int32_t size : FIELDS_OF_RIVALS) if (const FieldSpec &f = FieldOf(size); year >= f.from && year <= f.until && f.price * 6 < funds && BestPlane(e, size, far, cargo) >= 0) { best = size; if (cargo == Cargo::People) break; }
	return best;
}
/** So many looks at a town for each size of airport. Who has nothing yet does not look for a year. */
uint32_t FieldTries(const Rival &r) { return r.lines.empty() ? 8 : 24; }

/** What a line would bring in a year, in the prices of the first year, and with how many vehicles. */
struct Outlook { double profit = 0, count = 1; };
Outlook OutlookOf(RivalLine::Kind kind, Cargo cargo, double units, double metres, double room, double kmh, double running, double pay, double trains = 1)
{
	const bool people = cargo == Cargo::People, rail = kind == RivalLine::Kind::Train, ship = kind == RivalLine::Kind::Ship, air = kind == RivalLine::Kind::Air;
	/* In a town there is traffic, and there are crossings. */
	const bool town = kind == RivalLine::Kind::Town || kind == RivalLine::Kind::Tram;
	if (kind == RivalLine::Kind::Truck || kind == RivalLine::Kind::Coach) kmh = std::min(kmh, double(SpecOf(RoadKind::Country).kmh)); // The roads that rivals build.
	const double year_seconds = World::MONTH * 12 / 20.0;
	const double seconds = metres * (ship ? 1.4 : 1.15) / (kmh / 3.6 * (town ? 0.5 : ship || air ? 0.9 : 0.75)) + (air ? 150 : ship ? 90 : rail ? 70 : town ? 60 : 35);
	const double trips = year_seconds / (2 * seconds);
	const double load = trips * room * (people ? rail ? 0.7 : 1.1 : 0.9); // People travel in both directions, but it is never full.
	Outlook out;
	out.count = std::clamp(std::ceil(units * 12 / load), 1.0, kind == RivalLine::Kind::Truck ? 12.0 : rail ? trains : air ? 4.0 : ship ? 5.0 : 7.0);
	out.profit = std::min(units * 12, load * out.count) * double(UnitPay(cargo, town ? StreetFare(cargo, int32_t(metres)) : int32_t(metres), int64_t(seconds * 20))) * pay - out.count * running;
	return out;
}
/** Journeys in a month between two stops in a town, seen in played games. */
double TownRiders(const TownData &t) { return std::min(75.0, t.people * 0.0125); }
/** A works that others must supply stands still now and then: in played games a line with its products got less than half of what a good month promises. */
double Steady(const Slots &s) { return s.in.empty() ? 1 : 0.4; }
/** Journeys in a month on a railway, from the people and jobs near both stations. Of 40 railways in played games those with few of them on both sides earned hardly anything, and above that much more with each one. */
double RailRiders(double a, double b) { return std::max(0.0, std::sqrt(a * b) - 1200) * 0.065; }
/** The train that it would buy, as a whole. Without room: there is none for this kind of track. */
struct Trainful {
	double room = 0, kmh = 1000, running = 0, price = 0;
	Trainful() = default;
	Trainful(Cargo cargo, const Economy &e, Rail track) { for (uint16_t m : BestTrain(cargo, e, track)) { const TrainModel &t = TrainModels()[m]; this->room += RoomFor(t, cargo); this->kmh = std::min(this->kmh, double(t.kmh)); this->running += double(t.running); this->price += double(t.price); } }
};
using Trainfuls = std::array<Trainful, size_t(Rail::COUNT)>;
Trainfuls TrainsFor(Cargo cargo, const Economy &e)
{
	Trainfuls out;
	for (size_t i = 0; i < out.size(); i++) if (SpecOf(Rail(i)).from && YearOf(e) >= SpecOf(Rail(i)).from) out[i] = Trainful(cargo, e, Rail(i));
	return out;
}
/** What a line pays for each metre of this kind of track, above plain track that lies there already. */
double DearerMetre(Rail track) { return track == Rail::Plain ? 0 : double(SpecOf(track).extra + 5000); }
/** The kind of track that leaves most after some years. @param metres Between the ends. @param track Metres of track. @param now What a line has. Its trains count as well: what they are still worth comes back when they are sold, and the rest of their price is due soon. COUNT: nothing yet. @param budget For another kind of track and its trains. */
Rail BestRail(const Trainfuls &trains, Cargo cargo, double units, double metres, double pay, double many, double track, double budget, Rail now = Rail::COUNT)
{
	constexpr double YEARS = 12;
	Rail best = now == Rail::COUNT ? Rail::Plain : now;
	double most = -1e18;
	for (size_t i = now == Rail::COUNT ? 0 : size_t(now); i < trains.size(); i++) {
		const Trainful &t = trains[i];
		if (t.room <= 0) continue;
		const Outlook o = OutlookOf(RivalLine::Kind::Train, cargo, units, metres, t.room, t.kmh, t.running, pay, many);
		const double lay = Rail(i) == now ? 0 : track * DearerMetre(Rail(i)), left = o.profit * YEARS - o.count * t.price - lay;
		if (left > most && (lay <= 0 || lay + o.count * t.price < budget)) { most = left; best = Rail(i); }
	}
	return best;
}
/** A railway begins with one train, and passing loops let more follow when many wait. */
constexpr double MORE_TRAINS = 3, LOOP_PRICE = 120 * K, LONGER = 1.15; // And its track is so much longer than a straight line.
/** The highest price that is wise for a railway, in the prices of the first year. @param train The price of one. @param loves Somebody who loves trains waits longer for the money to come back. */
double WiseFor(Cargo cargo, double units, double metres, double room, double kmh, double running, double pay, double train, bool loves)
{
	const Outlook one = OutlookOf(RivalLine::Kind::Train, cargo, units, metres, room, kmh, running, pay), all = OutlookOf(RivalLine::Kind::Train, cargo, units, metres, room, kmh, running, pay, MORE_TRAINS);
	return std::max(one.profit * (loves ? DREAM : 7), all.profit * (loves ? DREAM : 7) - (all.count - 1) * (train + LOOP_PRICE));
}
/** What is left of the price of a journey when costs rise faster than payments. Rivals reckon in the prices of the first year, as the models have them. */
double PayOf(const Economy &e) { return double(e.pay_index) / double(e.costs_index); }
int64_t AtFirst(const Economy &e, int64_t cents) { return MulDiv(cents, 1000000, e.costs_index); }
/** Money in the bank brings nothing. So who has much of it, and no loan, also builds what earns its price back slowly. */
bool RichOf(const Economy &e, const Company &c) { return !c.loan && AtFirst(e, c.cash) > 20000 * K; }

} // namespace

bool IsNew(const Network &before, const Edge &e) { return !before.GetEdge(e.id) && !before.Nearest(e.path.At(e.Length() / 2), 0.5, e.kind).edge; }

const char *NameOf(Nature n)
{
	static const char *names[int(Nature::COUNT)] = {"loves buses in busy streets", "brings villages together", "never drives home empty", "dreams of trains", "listens to the tide", "looks up at the sky"};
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

/** The same command goes to trains, road vehicles, ships or aircraft. */
template <class T> Result World::Tell(const Rival &r, RivalLine::Kind kind, T &&what)
{
	switch (kind) {
		case RivalLine::Kind::Train: return this->Act(r, TrainCommand{std::forward<T>(what)});
		case RivalLine::Kind::Ship: return this->Act(r, ShipCommand{std::forward<T>(what)});
		case RivalLine::Kind::Air: return this->Act(r, PlaneCommand{std::forward<T>(what)});
		default: return this->Act(r, TrafficCommand{std::forward<T>(what)});
	}
}
/** One of its vehicles. Null: it is gone. */
const Unit *World::UnitOf(const Rival &r, RivalLine::Kind kind, uint32_t id) const
{
	auto find = [&](const auto &all) -> const Unit * { auto v = all.find(id); return v == all.end() || v->second.company != r.company ? nullptr : &v->second; };
	switch (kind) {
		case RivalLine::Kind::Train: return find(this->railway->trains);
		case RivalLine::Kind::Ship: return find(this->ships->ships);
		case RivalLine::Kind::Air: return find(this->planes->planes);
		default: return find(this->traffic->vehicles);
	}
}

/** What it could spend, with everything that the bank still lends. */
int64_t World::FundsOf(const Rival &r) const
{
	const Company &me = rv::ItemOf(this->economy->companies, r.company);
	if (this->economy->settings[Setting::Unlimited] || this->Creative()) return 1000000 * K;
	/* A rival whose thoughts a player wrote decides itself how much it dares. */
	bool story = false;
	for (auto &[id, s] : this->scripts.all) story |= s.company == r.company && !s.off;
	if (story) return me.cash + std::max<int64_t>(0, this->economy->MostLoan() - me.loan);
	return me.cash - me.loan * this->economy->settings[Setting::Interest] / 20000 - MulDiv(200 * K, this->economy->costs_index, 1000000) + std::max<int64_t>(0, this->BearsLoan(r) - me.loan); // Half a year of interest stays in the bank.
}

/** The highest loan that its lines can bear. First it borrows for something to live from, and then only what the last year has shown to be wise. */
int64_t World::BearsLoan(const Rival &r) const
{
	const Economy &e = *this->economy;
	const Company &me = rv::ItemOf(e.companies, r.company);
	const int64_t most = e.MostLoan();
	if (r.lines.empty()) return most * (r.nature == Nature::Railwayman ? 65 : 50) / 100;
	/* What this year and the last one brought, without building and without the bank. */
	const Date today = e.MoneyDate();
	int64_t won = 0;
	for (const Year &y : me.years) if (y.year >= today.year - 1) for (int i = int(Row::RunTrains); i <= int(Row::Subsidies); i++) won += y.rows[size_t(i)];
	const int32_t days = std::min(e.clock.day - me.founded, YEAR + today.day_of_year);
	if (days < YEAR || e.clock.day - r.lines[0].begun < YEAR / 2) return most / 2;
	won = std::max<int64_t>(0, won / days * YEAR);
	/* A line of its own ends at a works that is full, and is paid nothing until somebody takes away what that makes. Then it borrows for a line that does. */
	for (const RivalLine &l : r.lines) if (l.to.type == Party::Type::Industry && !l.closing) if (auto i = e.industries.find(l.to.id); i != e.industries.end() && i->second.state == WorkState::Full) return most * 9 / 10;
	/* Half of it for the bank at most, and paid back in ten years. */
	const int64_t interest = std::max(e.settings[Setting::Interest], 500);
	return std::min(won * 5000 / interest, most * 9 / 10);
}

/** This plan does not work. What is there already goes away again. */
void World::GiveUp(Rival &r, int32_t days)
{
	r.avoid[KeyOf(r.plan)] = this->economy->clock.day + days;
	if (r.avoid.size() > 400) std::erase_if(r.avoid, [&](const auto &a) { return a.second < this->economy->clock.day; });
	if (Script *s = this->scripts.Of(r.company)) s->Happens(Event::GaveUp);
	const bool built = r.plan.stops[0] || r.plan.stops[1] || r.plan.yard || !r.plan.track.empty();
	r.drafts.clear();
	r.part = r.tries = 0;
	r.stage = built ? Rival::Stage::Tears : Rival::Stage::Rests;
	if (!built) r.plan = {};
}

/* ---------------------------------------------------------------- An idea */

/** How much of a product there is in a month. A works whose store is full makes nothing now, but it will when somebody takes its products. */
static double MakesOf(const Industry &i, size_t slot)
{
	double most = i.now.could[slot];
	for (size_t m = i.past.size() - std::min<size_t>(i.past.size(), 6); m < i.past.size(); m++) most = std::max(most, double(i.past[m].could[slot]));
	if (most >= 10 || !i.blocked) return most;
	double sum = 0;
	int months = 0;
	for (const Industry::Month &m : i.past) if (m.could[slot] > 0) { sum += m.could[slot]; months++; }
	return months ? sum / months : i.out[slot] / 6.0; // Or after years, what lies there.
}

/** Where somebody would be glad with a stop, and how many. */
/** @return -1: this cargo alone keeps a recipe going. 1: it needs something else too, and somebody brings that. 0: nobody does. */
static int NeedsWith(const Industry &i, Cargo cargo)
{
	const Slots &slots = SlotsOf(i.kind);
	int out = 0;
	for (const Recipe &r : SpecOf(i.kind).recipes) {
		bool mine = false, all = true;
		int others = 0;
		for (const Recipe::Flow &f : r.in) if (f.kind == cargo) mine = true; else if (f.kind != NOTHING && f.amount > 0) {
			others++;
			const int slot = slots.In(f.kind);
			int64_t got = slot < 0 ? 0 : i.now.got[size_t(slot)];
			if (slot >= 0) for (size_t m = i.past.size() - std::min<size_t>(i.past.size(), 6); m < i.past.size(); m++) got += i.past[m].got[size_t(slot)];
			all &= got > 0;
		}
		if (!mine) continue;
		if (!others) return -1;
		if (all) out = 1;
	}
	return out;
}

double World::CatchAt(const Rival &r, Vec2 p) const
{
	double sum = 0;
	for (const BuildingPtr &b : this->towns->buildings.Near(p - Vec2{170, 170}, p + Vec2{170, 170})) if (b->Distance(p) < 170) sum += b->Homes() + b->Jobs();
	const Layout &all = *this->stations->Plan();
	for (auto &[id, b] : all.berths) if (b.kind == StopKind::Bus && !b.line.empty() && (b.line.front() - p).Length() < 262 + b.Length()) if (const double far = b.Distance(p); far < 260) sum *= rv::ItemOf(all.owners, b.station) == r.company ? 0.15 : 0.55;
	return sum;
}

/** So many metres of bridge, tunnel or deep cutting would a railway need, about. The best of a straight way and two around. */
double World::HardWay(Vec2 a, Vec2 b) const
{
	constexpr double EACH = 110, CLIMB = EACH * 0.028;
	const Vec2 along = b - a, aside = along.Left();
	const int n = int(along.Length() / EACH) + 1;
	/* All companies ask about the same places again and again. The answer stays true until the land there changes. */
	const std::array<double, 4> key{a.x, a.y, b.x, b.y};
	if (auto k = this->hard_ways.find(key); k != this->hard_ways.end()) {
		if (std::all_of(k->second.tiles.begin(), k->second.tiles.end(), [&](int32_t t) { return this->land.ChangeOf(t) <= k->second.change; })) return k->second.metres;
		this->hard_ways.erase(k);
	}
	KnownWay now;
	now.change = this->land.Changes();
	auto on = [&](Vec2 p) {
		const int x = int(std::floor(p.x)), y = int(std::floor(p.y));
		for (int dy = 0; dy <= 1; dy++) for (int dx = 0; dx <= 1; dx++) { // All four corners that its height comes from.
			const int tx = (x + dx + REGION_HALF) >> 6, ty = (y + dy + REGION_HALF) >> 6;
			if (tx < 0 || ty < 0 || tx >= TILE_COUNT || ty >= TILE_COUNT) continue;
			if (const int32_t t = ty * TILE_COUNT + tx; now.tiles.empty() || now.tiles.back() != t) now.tiles.push_back(t);
		}
	};
	double best = 1e18;
	std::array<std::vector<double>, 3> grounds;
	auto place = [&](int way, int i) { const double s = double(i) / n, bend = way == 0 ? 0.0 : way == 1 ? 0.22 : -0.22; return a + along * s + aside * (bend * 4 * s * (1 - s)); };
	for (int way = 0; way < 3; way++) { grounds[size_t(way)].resize(size_t(n) + 1); for (int i = 0; i <= n; i++) on(place(way, i)); }
	const auto look = [&](int part) { // The heights take nearly all of the time.
		std::vector<double> &ground = grounds[size_t(part / 3)];
		for (int i = part % 3; i <= n; i += 3) {
			const Vec2 p = place(part / 3, i);
			const double z = this->land.Height(p.x, p.y), water = this->land.Water(p.x, p.y, z);
			ground[size_t(i)] = water == Terrain::NO_WATER ? z : water + 12;
		}
	};
	if (this->workers) (*this->workers)(9, look); else for (int part = 0; part < 9; part++) look(part);
	std::vector<double> low, high;
	for (const std::vector<double> &ground : grounds) {
		/* A track between the hills that it has to climb and the valleys that it has to reach. */
		low = high = ground;
		for (int i = 1; i <= n; i++) { high[size_t(i)] = std::max(high[size_t(i)], high[size_t(i - 1)] - CLIMB); low[size_t(i)] = std::min(low[size_t(i)], low[size_t(i - 1)] + CLIMB); }
		for (int i = n - 1; i >= 0; i--) { high[size_t(i)] = std::max(high[size_t(i)], high[size_t(i + 1)] - CLIMB); low[size_t(i)] = std::min(low[size_t(i)], low[size_t(i + 1)] + CLIMB); }
		double hard = 0;
		for (int i = 0; i <= n; i++) if (std::abs((low[size_t(i)] + high[size_t(i)]) / 2 - ground[size_t(i)]) > 9) hard += EACH;
		best = std::min(best, hard);
	}
	if (this->hard_ways.size() > 6000) this->hard_ways.clear(); // Some megabytes at most.
	now.metres = best;
	this->hard_ways[key] = std::move(now);
	return best;
}

/** What the settings allow companies of the computer. */
static bool MayBuild(const Settings &s, RivalLine::Kind kind)
{
	switch (kind) {
		case RivalLine::Kind::Train: return s[Setting::RivalTrains] != 0;
		case RivalLine::Kind::Ship: return s[Setting::RivalShips] != 0;
		case RivalLine::Kind::Air: return s[Setting::RivalAircraft] != 0;
		default: return s[Setting::RivalRoads] != 0;
	}
}
static bool MayBuild(const Settings &s, Nature nature)
{
	return MayBuild(s, nature == Nature::Railwayman ? RivalLine::Kind::Train : nature == Nature::Skipper ? RivalLine::Kind::Ship : nature > Nature::Skipper ? RivalLine::Kind::Air : RivalLine::Kind::Coach);
}

bool World::FindIdea(Rival &r, std::vector<RivalIdea> *all)
{
	const Economy &e = *this->economy;
	const int64_t funds = AtFirst(e, this->FundsOf(r));
	const double pay = PayOf(e);
	RivalLine best;
	double most = 0;
	/* The land on the way of hundreds of railways is too much for one step. So it stops after some of them, and the next time it begins again and knows those. It counts what it asks, not what is new, because a guest who joins now knows none of them. */
	const Random before = r.random;
	uint32_t asked = 0;
	bool stop = false;
	std::array<Trainfuls, size_t(MOST_CARGOS)> trains;
	for (int c = 0; c < CargosEnd(); c++) trains[size_t(c)] = TrainsFor(Cargo(c), *this->economy);
	/* Looking for the shore everywhere takes time, so the others think of ships less often. */
	const bool sails = this->ships && (all || e.settings[Setting::RivalShips]) && (all || r.nature == Nature::Skipper || r.random.Below(2) == 0);
	std::array<int, size_t(MOST_CARGOS)> boats{};
	if (sails) for (int c = 0; c < CargosEnd(); c++) { const std::vector<int> best_ones = BestShips(Cargo(c), *this->economy, DockOf(DOCK).depth); boats[size_t(c)] = best_ones.empty() ? -1 : best_ones[0]; }
	/* Industries beside water where a coaster can sail, and which water that is. */
	std::map<uint32_t, int> shore;
	if (sails) if (const int m = boats[size_t(Cargo::Coal)]; m >= 0) if (const SeaPtr sea = this->ships->SeaFor(ShipModels()[size_t(m)].size)) for (auto &[id, i] : e.industries) {
		const int at = sea->Nearest(i.site->Middle(), std::max(SpecOf(i.kind).half_width, SpecOf(i.kind).half_depth) + DockOf(DOCK).reach * 0.8);
		if (at >= 0) shore[id] = sea->part[size_t(at)];
	}
	/* And towns where a ferry finds enough people near the water. */
	struct Quayside { int part = 0; double people = 0; };
	std::map<uint32_t, Quayside> quay;
	if (sails) if (const int m = boats[size_t(Cargo::People)]; m >= 0) if (const SeaPtr sea = this->ships->SeaFor(ShipModels()[size_t(m)].size)) for (auto &[id, t] : this->towns->list) if (t.people >= 600) {
		/* Only those who live near the dock come, so it looks along the whole shore of the town. */
		std::set<int> seen;
		for (int k = 0; k < 9; k++) {
			const Vec2 from = t.Centre() + (k ? Vec2{Cos(k * PI / 4), Sin(k * PI / 4)} * (t.Radius() * 0.5) : Vec2{});
			const int at = sea->Nearest(from, t.Radius() * 0.6 + DockOf(DOCK).reach * 0.5);
			if (at < 0 || !seen.insert(at).second) continue;
			const Vec2 p = sea->chart->PointOf(at);
			const double reach = DockOf(DOCK).reach * 0.8;
			double homes = 0;
			for (const BuildingPtr &b : this->towns->buildings.Near(p - Vec2{reach, reach}, p + Vec2{reach, reach})) if (b->Distance(p) < reach) homes += b->Homes();
			if (homes > 250 && homes > quay[id].people) quay[id] = {sea->part[size_t(at)], homes};
		}
		if (quay[id].people <= 0) quay.erase(id);
	}
	/* What a year brings, compared with what it costs, and what this company likes. */
	/* When docks or airports found no place again and again, there is something else to do than the next one of them. */
	std::array<int, 16> failed{};
	for (auto &[key, until] : r.avoid) if (until > e.clock.day) failed[size_t(key >> 60)]++;
	/* What its own lines taught it: those that bring less than it thought make it careful with the next one of that kind. */
	std::array<double, size_t(RivalLine::Kind::COUNT)> hoped{}, learned{};
	for (const RivalLine &l : r.lines) if (!l.vehicles.empty() && l.income > 0) {
		double got = 0;
		int years = 0;
		for (uint32_t id : l.vehicles) if (const Unit *u = this->UnitOf(r, l.kind, id); u && u->whole_year) { got += double(AtFirst(e, u->earned_before - u->cost_before)); years++; }
		if (!years) continue;
		hoped[size_t(l.kind)] += double(l.income) * std::min(1.0, double(years) / std::max<uint32_t>(l.wanted, 1));
		learned[size_t(l.kind)] += got;
	}
	/* Whoever has much debt, and lines that hardly pay for it, only takes what is sure to help. */
	double earns = 0;
	for (double got : learned) earns += got;
	const Company &me = rv::ItemOf(e.companies, r.company);
	const bool careful = !e.settings[Setting::Unlimited] && !this->Creative() && r.lines.size() > 1 && me.loan > e.MostLoan() / 2 && earns < double(AtFirst(e, me.loan)) * 0.06;
	for (size_t k = 0; k < learned.size(); k++) learned[k] = hoped[k] > 0 ? std::clamp(learned[k] / hoped[k], 0.2, 1.0) : 1;
	const double least = RichOf(e, me) ? 0.07 : 0.14;
	int railways = 0;
	for (const RivalLine &l : r.lines) railways += l.kind == RivalLine::Kind::Train && !l.closing;
	auto Middle = [&](const Party &p) { return p.type == Party::Type::Town ? rv::ItemOf(this->towns->list, p.id).Centre() : rv::ItemOf(e.industries, p.id).site->Middle(); };
	/* How many lines of others there already are between two places, in either direction. */
	auto Between = [](const RivalLine &l) { uint64_t p = uint64_t(l.from.type) << 32 | l.from.id, q = uint64_t(l.to.type) << 32 | l.to.id; if (q < p) std::swap(p, q); return std::array<uint64_t, 3>{p, q, uint64_t(l.cargo)}; };
	std::map<std::array<uint64_t, 3>, int> theirs;
	for (auto &[id, o] : this->rivals.all) if (id != r.company) {
		for (const RivalLine &l : o.lines) if (!l.closing) theirs[Between(l)]++;
		if (o.stage >= Rival::Stage::Checks && o.stage <= Rival::Stage::Buys) theirs[Between(o.plan)]++; // It is being built right now.
	}
	auto offer = [&](const RivalLine &line, Nature nature, double units, double metres, int64_t build, double worth = 1) {
		if (stop || (!all && !MayBuild(e.settings, line.kind))) return;
		if (auto a = r.avoid.find(KeyOf(line)); a != r.avoid.end() && a->second > e.clock.day) return;
		for (const RivalLine &l : r.lines) if (l.kind == line.kind && l.cargo == line.cargo && l.from == line.from && l.to == line.to) return;
		/* Who comes second gets less, and the third hardly anything. */
		if (auto t = theirs.find(Between(line)); t != theirs.end()) for (int n = 0; n < t->second; n++) units *= 0.4;
		const bool rail = line.kind == RivalLine::Kind::Train;
		double room = 0, kmh = 0, price = 0, running = 0;
		rv::Rail track = rv::Rail::Plain;
		const bool ship = line.kind == RivalLine::Kind::Ship, air = line.kind == RivalLine::Kind::Air;
		if (ship) {
			const ShipModel &m = ShipModels()[size_t(boats[size_t(line.cargo)])];
			room = RoomFor(m, line.cargo); kmh = m.kmh; price = double(m.price); running = double(m.running);
		} else if (air) {
			const PlaneModel &m = PlaneModels()[size_t(BestPlane(*this->economy, line.size, metres, line.cargo))];
			room = RoomFor(m, line.cargo); kmh = WorldSpeed(m.kmh, e.settings[Setting::AirPace]); price = double(m.price); running = double(m.running);
		} else if (rail) {
			if (!all) track = BestRail(trains[size_t(line.cargo)], line.cargo, units, metres, pay, MORE_TRAINS, metres * LONGER, double(funds - build - 600 * K)); // Advice for a player is about plain track.
			const Trainful &t = trains[size_t(line.cargo)][size_t(track)];
			if (t.room <= 0) return;
			room = t.room; kmh = t.kmh; price = t.price; running = t.running;
			build += int64_t(metres * LONGER * DearerMetre(track));
		} else {
			const RoadModel &m = RoadModels()[size_t(BestRoad(line.cargo, *this->economy, line.kind == RivalLine::Kind::Tram))];
			room = RoomFor(m, line.cargo); kmh = m.kmh; price = double(m.price); running = double(m.running);
		}
		auto [profit, count] = OutlookOf(line.kind, line.cargo, units, metres, room, kmh, running, pay);
		if (!all && profit > 0) profit *= learned[size_t(line.kind)];
		double cost = double(build) + count * price;
		/* Hills make a railway dear. It looks at the land only when the rest is good enough. */
		/* A railway is judged as it will be when more trains follow, because its track is most of the price. */
		const Outlook full = rail && !all ? OutlookOf(line.kind, line.cargo, units, metres, room, kmh, running, pay, MORE_TRAINS) : Outlook{};
		auto gain = [&] { return std::max(profit / (cost + 600.0 * K), full.profit * learned[size_t(line.kind)] / (cost + (full.count - 1) * (price + LOOP_PRICE) + 600.0 * K)); };
		const double wish = std::any_of(e.subsidies.begin(), e.subsidies.end(), [&](const auto &s) { return !s.second.winner && s.second.kind == line.cargo && ((s.second.from == line.from && s.second.to == line.to) || (line.cargo == Cargo::People && s.second.from == line.to && s.second.to == line.from)); }) ? 1.5 : 1; // Somebody asks for it, and pays more. People ride both ways.
		auto scored = [&] { return gain() * (nature != r.nature ? 1 : nature >= Nature::Skipper ? 10 : !rail ? 4 : railways ? 8 : 16) * worth * wish; };
		if (rail && !all) {
			if (profit <= 0 || cost > double(funds - 600 * K) || scored() * 1.9 < most) return;
			if (stop = ++asked > (r.part + 1) * WAYS_EACH; stop) return;
			cost += this->HardWay(Middle(line.from), Middle(line.to)) * HARD_METRE;
		}
		const bool wise = rail && !all && cost <= WiseFor(line.cargo, units, metres, room, kmh, running, pay * learned[size_t(line.kind)], price, nature == r.nature) * (least < 0.14 ? 2 : 1);
		if (all) {
			if (cost > double(funds) || profit <= 0) return;
			const double dearer = double(e.costs_index) / 1000000.0;
			all->push_back({line, cost * dearer, profit * dearer, metres}); // In the money of today.
			all->back().line.wanted = uint32_t(count); all->back().line.income = int64_t(profit);
			return;
		}
		if (careful && (profit < cost * 0.14 || cost > double(funds) * 0.7)) return;
		if (cost > double(funds - 600 * K) || (!wise && profit < cost * (worth > 10 ? 0.03 : nature == r.nature && r.nature > Nature::Railwayman ? std::min(least, 0.065) : least))) return;
		double score = scored();
		if ((ship || air) && (nature != r.nature || r.lines.size() < 3)) score /= 1 + 2 * failed[size_t(line.kind)];
		else if (ship || air) score /= 1 + 1.5 * failed[size_t(line.kind)]; // Who loves them goes on looking, but between that it builds something else.
		else if (rail && nature == r.nature) score /= 1 + failed[size_t(line.kind)] / 20.0;
		else if (rail && least < 0.14) score /= 1 + failed[size_t(line.kind)] / 2.0; // In a land full of roads and towns hardly any railway finds a way.
		if ((ship || air) && r.lines.empty() && failed[size_t(line.kind)]) score /= 10; // After one failure anything else comes first.
		const uint32_t mood = r.skill == 0 ? 900 : r.skill == 1 ? 500 : 200;
		score *= 1 + r.random.Below(mood) / 1000.0;
		if (score > most) { most = score; best = line; best.wanted = uint32_t(count); best.income = int64_t(profit); best.rail = track; }
	};
	auto open = [](const Industry &i) { return !i.gone && i.state != WorkState::Building; };

	std::vector<const TownData *> cities;
	for (auto &[id, t] : this->towns->list) if (t.people >= 250) cities.push_back(&t);
	if (BestRoad(Cargo::People, *this->economy) >= 0) for (const TownData *t : cities) {
		int mine = 0;
		for (const RivalLine &l : r.lines) mine += (l.kind == RivalLine::Kind::Town || l.kind == RivalLine::Kind::Tram) && l.cargo == Cargo::People && l.from.id == t->id;
		if (t->people < 500 || mine > t->people / 2500) continue;
		RivalLine l;
		l.kind = RivalLine::Kind::Town; l.from = l.to = {Party::Type::Town, t->id};
		offer(l, Nature::Conductor, TownRiders(*t) / (1 + mine + int(t->stops.size()) / 3), std::clamp(t->Radius() * 1.2, 300.0, 1200.0), 60 * K);
	}
	/* Where its buses are always full, trams take their place, at the same stops. */
	if (BestRoad(Cargo::People, *this->economy, true) >= 0) for (const RivalLine &bus : r.lines) if (bus.kind == RivalLine::Kind::Town && bus.cargo == Cargo::People && !bus.closing && bus.vehicles.size() >= FULL_LINE) {
		const auto t = this->towns->list.find(bus.from.id);
		if (t == this->towns->list.end() || t->second.OpinionOf(r.company) < 0) continue;
		RivalLine l;
		l.kind = RivalLine::Kind::Tram; l.from = bus.from; l.to = bus.to;
		l.stops[0] = bus.stops[0]; l.stops[1] = bus.stops[1]; l.at[0] = bus.at[0]; l.at[1] = bus.at[1]; l.shed = bus.shed;
		const double far = (l.at[0] - l.at[1]).Length();
		offer(l, Nature::Conductor, std::min(400.0, t->second.people * 0.035), far, int64_t(far * 2) * TRAM_PRICE + 100 * K);
	}
	for (size_t i = 0; i < cities.size(); i++) for (size_t j = i + 1; j < cities.size(); j++) {
		const TownData &a = *cities[i], &b = *cities[j];
		const double far = (a.Centre() - b.Centre()).Length();
		if (this->planes && far > 4000 && std::min(a.people, b.people) > 900) {
			RivalLine l;
			l.kind = RivalLine::Kind::Air; l.from = {Party::Type::Town, a.id}; l.to = {Party::Type::Town, b.id};
			l.size = BestField(*this->economy, far, funds, Cargo::People);
			if (l.size) offer(l, Nature::Pilot, std::min(400.0, std::min(a.people, b.people) * 0.1), far, FieldOf(l.size).price * (5 - 2 * !!this->OwnStop(r, l.from, l.kind).first - 2 * !!this->OwnStop(r, l.to, l.kind).first) / 2);
		}
		if (far > 14000) continue;
		auto others = [&](const TownData &t) { int n = 0; for (auto &[id, s] : t.served) n += id != r.company; return n; };
		const double units = std::min(a.people, b.people) * 0.14 / (1 + 0.35 * std::min(others(a), others(b)));
		RivalLine l;
		l.from = {Party::Type::Town, a.id}; l.to = {Party::Type::Town, b.id};
		double water = 0; // Metres.
		if (auto p = quay.find(a.id), q = quay.find(b.id); p != quay.end() && q != quay.end() && p->second.part == q->second.part && far > 2000) {
			/* Where water lies between them a road or a track needs long bridges or a way around, and a ship goes straight. */
			for (double s = 50; s < far; s += 100) { const Vec2 on = a.Centre() + (b.Centre() - a.Centre()) * (s / far); water += this->land.Water(on.x, on.y) != Terrain::NO_WATER ? 100 : 0; }
			const auto has = this->OwnStop(r, l.from, RivalLine::Kind::Ship), had = this->OwnStop(r, l.to, RivalLine::Kind::Ship);
			l.kind = RivalLine::Kind::Ship;
			offer(l, Nature::Skipper, std::min(p->second.people, q->second.people) * QUAY_TRIPS, far, (!has.first + !had.first) * DockOf(DOCK).price + (has.first || had.first ? 0 : 400 * K), 1 + 3 * std::min(water / far, 0.7));
		}
		if (far > 9000) continue;
		l.kind = RivalLine::Kind::Coach;
		if (far > 1000 && far < 4500) offer(l, Nature::Coachman, std::min(units, 300.0), far, int64_t(far * 0.2 * K + 60 * K + water * WET_METRE));
		l.kind = RivalLine::Kind::Train;
		if (far > 2200 && std::min(a.people, b.people) > 600) offer(l, Nature::Railwayman, RailRiders(std::min(a.people, 5000), std::min(b.people, 5000)) / (1 + 0.35 * std::min(others(a), others(b))), far, int64_t(far * 0.25 * K + 380 * K + water * WET_METRE));
	}
	/* The people of an oil rig fly to a town and back. */
	if (this->planes && BestPlane(*this->economy, PAD, 0, Cargo::People) >= 0) for (auto &[id, rig] : e.industries) if (open(rig) && this->RigStop({Party::Type::Industry, id})) for (const TownData *t : cities) {
		const double far = (rig.site->Middle() - t->Centre()).Length();
		if (far < 1000 || BestPlane(*this->economy, PAD, far, Cargo::People) < 0) continue;
		RivalLine l;
		l.kind = RivalLine::Kind::Air; l.size = PAD; l.from = {Party::Type::Town, t->id}; l.to = {Party::Type::Industry, id};
		offer(l, Nature::Pilot, tune::RIG_CREW * 0.6, far, FieldOf(PAD).price);
	}
	/* What a works makes can go on by truck. So whoever wakes it up gets a second line out of it, and towns get their food and goods. */
	auto takes = [](const TownData &t, Cargo c) { return t.people > 700 && (TownTakes(c) || t.takes >> int(c) & 1); };
	std::map<uint32_t, bool> known;
	auto onward = [&](const Industry &works) {
		const auto [at, fresh] = known.try_emplace(works.id, false);
		if (!fresh) return at->second;
		const Vec2 here = works.site->Middle();
		auto beside = [&](Vec2 p) { const double far = (p - here).Length(); return far > 700 && far < 4000; };
		for (const Cargo out : SlotsOf(works.kind).out) {
			for (const TownData *t : cities) at->second |= takes(*t, out) && beside(t->Centre());
			for (auto &[id, i] : e.industries) at->second |= open(i) && i.state != WorkState::Full && SlotsOf(i.kind).In(out) >= 0 && beside(i.site->Middle());
		}
		return at->second;
	};
	const bool stocks = e.settings[Setting::RealStocks]; // Otherwise every works takes and pays whatever comes.
	for (auto &[id, from] : e.industries) {
		if (!open(from)) continue;
		const Slots &slots = SlotsOf(from.kind);
		for (size_t k = 0; k < slots.out.size(); k++) {
			const Cargo cargo = slots.out[k];
			if (cargo == Cargo::People) continue;
			const bool rig = SpecOf(from.kind).siting == Siting::Offshore, boat = shore.contains(id) && boats[size_t(cargo)] >= 0;
			const double makes = MakesOf(from, k);
			if (makes < 10) continue;
			/* With real stocks a factory stands still when nobody takes its products. Whoever supplies it should do that too. */
			double worth = 1;
			if (stocks) for (const RivalLine &l : r.lines) if (l.to == Party{Party::Type::Industry, id} && !l.closing) worth = from.state == WorkState::Full ? 30 : 3; // Its own line there brings in nothing before that.
			const double left = makes * (worth > 10 || from.companies.empty() ? 0.65 : 0.3) * Steady(slots);
			const bool road = BestRoad(cargo, *this->economy) >= 0;
			if (!rig) for (const TownData *t : cities) if (takes(*t, cargo)) {
				/* A great work waits for this. Its sponsor wants to see it open. */
				double asked = 1;
				if (const GreatWork &g = t->great; g.state == GreatWork::State::Building) for (size_t n = 0; n < g.kind.size(); n++) if (g.kind[n] == cargo && g.got[n] < g.need[n]) asked = g.patron == r.company ? 3 : 1.5;
				/* Shops that would have more than they can sell pay less, and empty ones let the town grow. */
				double sells = left;
				if (this->towns->rules.shops && ShopSells(cargo)) { sells *= ShopPay(this->towns->ShopFull(*t, cargo, int32_t(left * 12))) / 1000.0; if (this->towns->ShopFull(*t, cargo) < 300) asked *= 1.3; }
				const double far = (from.site->Middle() - t->Centre()).Length();
				RivalLine l;
				l.cargo = cargo; l.from = {Party::Type::Industry, id}; l.to = {Party::Type::Town, t->id};
				l.kind = RivalLine::Kind::Truck;
				if (road && far > 500 && far < 4500) offer(l, Nature::Haulier, sells, far, int64_t(far * 0.2 * K + 80 * K), worth * asked);
				l.kind = RivalLine::Kind::Train;
				if (far > 2200 && far < 10000) offer(l, Nature::Railwayman, sells, far, int64_t(far * 0.25 * K + 380 * K), worth * asked);
				l.kind = RivalLine::Kind::Air; l.size = this->planes && far > 4000 ? BestField(*this->economy, far, funds, cargo) : 0;
				if (l.size) offer(l, Nature::Pilot, sells, far, FieldOf(l.size).price * 5 / 2, worth * asked);
				l.size = 0;
				/* A works on an island, or behind a bay. */
				l.kind = RivalLine::Kind::Ship;
				if (auto q = quay.find(t->id); boat && q != quay.end() && q->second.part == rv::ItemOf(shore, id) && far > 1500 && far < 14000) offer(l, Nature::Skipper, sells, far, 2 * DockOf(DOCK).price + 400 * K, worth * asked);
			}
			for (auto &[other, to] : e.industries) {
				if (!open(to) || SlotsOf(to.kind).In(cargo) < 0 || SpecOf(to.kind).siting == Siting::Offshore) continue;
				const double far = (from.site->Middle() - to.site->Middle()).Length();
				if (other == id) continue;
				/* Its store is full, or it soon will be. Who loves trains, ships or aircraft keeps the money for those, and wakes up no works. */
				double sells = to.state == WorkState::Full ? 0.05 : SpecOf(to.kind).type == WorksClass::User || e.clock.day - to.last_taken < 60 ? 1 : r.nature <= Nature::Haulier && onward(to) ? 2 : stocks ? 0.35 : 1;
				/* A works that needs two things stands still with one of them. So the second one is worth more, and the first one little. */
				if (const int with = stocks ? NeedsWith(to, cargo) : -1; with >= 0) sells *= with ? 1.5 : 0.2;
				RivalLine l;
				l.cargo = cargo; l.from = {Party::Type::Industry, id}; l.to = {Party::Type::Industry, other};
				if (auto s = shore.find(other); boat && s != shore.end() && s->second == rv::ItemOf(shore, id) && far > 1500 && far < 14000) { l.kind = RivalLine::Kind::Ship; offer(l, Nature::Skipper, left, far, (rig ? 600 : 1000) * K, worth * sells); }
				if (rig) continue;
				l.kind = RivalLine::Kind::Air; l.size = this->planes && far > 4000 ? BestField(*this->economy, far, funds, cargo) : 0;
				if (l.size) offer(l, Nature::Pilot, left, far, FieldOf(l.size).price * 5 / 2, worth * sells);
				l.size = 0;
				l.kind = RivalLine::Kind::Truck;
				if (road && far > 700 && far < 4000) offer(l, Nature::Haulier, left, far, int64_t(far * 0.2 * K + 80 * K), worth * sells);
				l.kind = RivalLine::Kind::Train;
				if (far > 1800 && far < 10000) offer(l, Nature::Railwayman, left, far, int64_t(far * 0.25 * K + 380 * K), worth * sells);
			}
		}
	}
	if (stop) { r.random = before; r.part++; return false; }
	if (!all) r.part = 0;
	if (most <= 0) return false;
	r.plan = best;
	r.drafts.clear();
	r.tries = 0;
	r.price = 0;
	return true;
}

/* ---------------------------------------------------------------- Where exactly */

/** The best streets for a stop in a town, with their middles. */
std::vector<Vec2> World::StopsIn(const Rival &r, const TownData &t, Vec2 other, double least, double farthest) const
{
	std::vector<std::pair<double, uint32_t>> good;
	const double wide = t.Radius() * 1.1;
	struct Spot { Vec2 p; uint32_t id; double catches; };
	std::vector<Spot> spots;
	for (uint32_t id : this->net->Near(t.Centre().x - wide - 5, t.Centre().y - wide - 5, t.Centre().x + wide + 5, t.Centre().y + wide + 5)) {
		const Edge &e = *this->net->GetEdge(id);
		if (e.kind != Kind::Road || e.owner || e.one_way || !HasDoors(e.road) || e.Length() < 44) continue;
		const Vec2 p = e.path.At(e.Length() / 2);
		if ((p - t.Centre()).Length() > wide) continue;
		if (const double far = (p - other).Length(); far < least || far > farthest) continue;
		if (OnGround(e, 0, e.Length())) spots.push_back({p, id, 0});
	}
	/* A large city has hundreds of streets, and who lives near each of them takes the most time. */
	const int parts = int(spots.size() + 15) / 16;
	const SafeFunction<void(int)> look = [&](int part) { for (size_t i = size_t(part) * 16; i < std::min(spots.size(), size_t(part + 1) * 16); i++) spots[i].catches = this->CatchAt(r, spots[i].p); };
	if (this->workers && parts > 1) (*this->workers)(parts, look); else for (int part = 0; part < parts; part++) look(part);
	for (const Spot &s : spots) if (s.catches > 20) good.push_back({-s.catches * (least > 0 ? std::min((s.p - other).Length(), 1000.0) : 1.0), s.id}); // Inside a town a longer ride brings more.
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
bool World::BesideWorks(const Rival &r, const Industry &i, Vec2 towards, uint32_t turn, Vec2 &out) const
{
	const Vec2 middle = i.site->Middle();
	if (turn == 0) if (const auto places = this->SpotsOnRoad(*this->net, r, middle, 0, 190, false, &i); !places.empty()) {
		const Edge &e = *this->net->GetEdge(places[0].edge);
		out = e.path.At(e.Length() * (places[0].part + 0.5) / std::max(1, int(e.Length() / 30)));
		return true;
	}
	static constexpr double TURNS[] = {0, 0.5, -0.5, 1.0, -1.0, 1.5, -1.5, 2.2, -2.2};
	const auto around = this->LookAround({std::shared_ptr<void>(), this->woods.get()}, 0);
	const Vec2 way = (towards - middle).Unit();
	const double room = std::max(SpecOf(i.kind).half_width, SpecOf(i.kind).half_depth);
	uint32_t found = 0;
	/* Mines and quarries lie in the hills: when nothing around one is nearly flat, the least steep places will do. */
	for (double rise : {3.5, 6.0}) for (double more : {45.0, 80.0}) for (double angle : TURNS) {
		const Vec2 p = middle + (way * Cos(angle) + way.Left() * Sin(angle)) * (room + more);
		const Vec2 most = this->land.Reach();
		if (std::abs(p.x) > most.x - 120 || std::abs(p.y) > most.y - 120) continue;
		const double z = this->land.Height(p.x, p.y);
		if (this->land.Water(p.x, p.y, z) != Terrain::NO_WATER || around->InTheWay({p.x, p.y, z}, 14) || around->OnStation({p.x, p.y, z}, 14)) continue;
		/* The road of another company is no place for a stop, and neither is a steep slope. */
		if (const Hit h = this->net->Nearest(p, 40, Kind::Road); h.edge && this->net->GetEdge(h.edge)->owner && this->net->GetEdge(h.edge)->owner != r.company) continue;
		double climbs = 0;
		for (const Vec2 &q : {way, way.Left()}) climbs = std::max(climbs, std::abs(this->land.Height(p.x + q.x * 25, p.y + q.y * 25) - this->land.Height(p.x - q.x * 25, p.y - q.y * 25)));
		if (climbs > rise || (rise > 3.5 && climbs <= 3.5)) continue;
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

/** Where a new road from a place meets one that leads to the goal already: then only the piece up to there is missing. On a bridge too, where no arch or cables stand beside it. @param most Metres for the whole ride; the piece along the roads is taken off. @param turn The nearest place first, then others. */
bool World::RoadTowards(Vec2 from, Vec2 goal, double &most, uint32_t turn, Vec2 &out) const
{
	const Hit h = this->net->Nearest(goal, 10, Kind::Road);
	if (!h.edge) return false;
	struct Join { double air; Vec2 p; double along; };
	std::vector<Join> all;
	std::set<uint32_t> known, seen; // Crossings and roads.
	std::set<std::pair<double, uint32_t>> open; // Metres from the goal to a crossing.
	const Edge &first = *this->net->GetEdge(h.edge);
	open.insert({h.s, first.a}); open.insert({first.Length() - h.s, first.b});
	const double direct = (goal - from).Length();
	while (!open.empty()) {
		const auto [far, node] = *open.begin();
		open.erase(open.begin());
		if (!known.insert(node).second) continue;
		for (uint32_t id : this->net->GetNode(node)->edges) {
			const Edge &e = *this->net->GetEdge(id);
			if (e.kind != Kind::Road || e.one_way) continue;
			const double next = far + e.Length();
			if (next < most) open.insert({next, e.a == node ? e.b : e.a});
			if (!HasDoors(e.road) || e.Length() < 80 || !seen.insert(id).second) continue;
			if ((this->net->GetNode(node)->p.XY() - from).Length() - e.Length() > direct * 0.8) continue;
			const Hit close = NearestOf(e, from, false);
			const double s = std::clamp(close.s, 40.0, e.Length() - 40), air = (e.path.At(s) - from).Length(), along = far + (e.a == node ? s : e.Length() - s);
			if ((e.On(s) == Bed::Ground || (e.On(s) == Bed::Bridge && SpecOf(e.bridge_kind).room <= 0)) && air > 60 && air < direct * 0.8 && along + air * 1.2 < most) all.push_back({air, e.path.At(s), along});
		}
	}
	std::sort(all.begin(), all.end(), [](const Join &x, const Join &y) { return x.air != y.air ? x.air < y.air : x.p.x != y.p.x ? x.p.x < y.p.x : x.p.y < y.p.y; });
	std::vector<Vec2> chosen;
	for (const Join &j : all) {
		if (std::any_of(chosen.begin(), chosen.end(), [&](Vec2 q) { return (j.p - q).Length() < 150; })) continue;
		chosen.push_back(j.p);
		if (chosen.size() > turn) { out = j.p; most -= j.along; return true; }
	}
	return false;
}

/** Whether a depot can stand at the end of a planned track: not on a slope. */
static bool HoldsDepot(const Plan &spur)
{
	if (!spur.ok || spur.line.size() < 3) return false;
	const Vec3 &a = spur.line[spur.line.size() - 3], &b = spur.line.back();
	return std::abs(b.z - a.z) < 0.017 * (b.XY() - a.XY()).Length() && spur.state.back() == 0;
}

/** A place for the platforms at one end. */
bool World::PlatformAt(const Rival &r, const Party &party, Vec2 &way, uint32_t turn, bool first, Vec2 &out, double &z, double &slope) const
{
	/* In hills a platform lies along the slope, and the line bends away from there. */
	static constexpr double TURNS[] = {0, 0.35, -0.35, 0.7, -0.7, 1.05, -1.05};
	const Vec2 ahead = way;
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
	const bool town = party.type == Party::Type::Town;
	struct Place { double homes; int number; Vec2 a, way; };
	std::vector<Place> places;
	int number = 0;
	for (double side : {60.0, -60.0, 110.0, -110.0, 170.0, -170.0, 240.0, -240.0, 310.0, -310.0, 0.0}) for (double on : {0.0, 90.0, 180.0, -90.0, -200.0, -320.0}) for (double angle : TURNS) {
		if (wide > 0 && side == 0 && on < 180) continue;
		if (!town && on < -200) continue; // Further into a town, where more people live.
		const Vec2 middle = base + ahead.Left() * (side + (side > 0 ? wide : side < 0 ? -wide : 0)) + ahead * (first ? on : -on);
		const Vec2 turned = ahead * Cos(angle) + ahead.Left() * Sin(angle), a = middle - turned * (PLATFORM / 2);
		const Vec2 end = a + turned * PLATFORM;
		bool free = std::max({std::abs(a.x), std::abs(a.y) + most.x - most.y, std::abs(end.x), std::abs(end.y) + most.x - most.y}) < most.x - 260;
		if (!free) continue;
		/* First the land alone: that is quick, and in hills it says no most of the time. */
		const double begins = first ? -SPUR - 25 : -60;
		double low = 1e9, high = -1e9;
		for (double s = begins; s <= PLATFORM + 60 && high - low <= 6; s += 25) { const Vec2 p = a + turned * s; const double here = this->land.Height(p.x, p.y); low = std::min(low, here); high = std::max(high, here); }
		if (high - low > 6) continue;
		for (double s = begins; free && s <= PLATFORM + 60; s += 25) {
			const Vec2 p = a + turned * s;
			const double here = this->land.Height(p.x, p.y);
			if (this->land.Water(p.x, p.y, here) != Terrain::NO_WATER || around->InTheWay({p.x, p.y, here}, 13) || around->OnStation({p.x, p.y, here}, 13) || around->ForeignLand(p, 13)) free = false;
			if (free) for (uint32_t id : this->net->Near(p.x - 16, p.y - 16, p.x + 16, p.y + 16)) if (NearestOf(*this->net->GetEdge(id), p).distance < 16) { free = false; break; }
		}
		if (!free) continue;
		/* As level as a station needs it, across as well: only the first few places are planned. */
		double rise = 0;
		const Vec2 aside = turned.Left() * 12;
		for (double s : {0.0, 0.5, 1.0}) { const Vec2 p = a + turned * (PLATFORM * s); rise += (this->land.Height(p.x + aside.x, p.y + aside.y) - this->land.Height(p.x - aside.x, p.y - aside.y)) / 72; }
		if (Vec2{rise, (this->land.Height(end.x, end.y) - this->land.Height(a.x, a.y)) / PLATFORM}.Length() > tune::STATION_SLOPE) continue;
		const double homes = town ? this->PeopleNear(middle) : 0;
		if (town && homes < 250) continue;
		places.push_back({homes, number++, a, turned});
		if (!town && places.size() > turn + 8) break;
	}
	/* In a town where most people live and work. */
	if (town) std::sort(places.begin(), places.end(), [](const Place &p, const Place &q) { return p.homes != q.homes ? p.homes > q.homes : p.number < q.number; });
	uint32_t good = 0;
	for (size_t n = town ? 0 : turn; n < places.size() && good < (town ? turn : 0) + 8; n++) {
		/* The other side of a river is of no use to people without a bridge. */
		if (town && this->PeopleNear(places[n].a + places[n].way * (PLATFORM / 2), true) < std::max(250.0, places[n].homes * 0.6)) continue;
		if (good++ < (town ? turn : 0)) continue;
		const Vec2 a = places[n].a, turned = places[n].way, end = a + turned * PLATFORM;
		const StationPlan plan = PlanStation(this->Here(), this->stations->Plan(), r.company, this->PlatformDraft(a, turned), {-most.x, -most.y, most.x, most.y}, around.get());
		if (!plan.ok) continue;
		/* The height of the track where the line begins or ends. */
		const Vec2 gate = first ? end : a;
		const Hit h = plan.after ? plan.after->Nearest(gate, 6, Kind::Track) : Hit{};
		if (!h.edge) continue;
		/* The track to the depot has to fit as well. */
		if (first && !HoldsDepot(MakePlan(this->land, *plan.after, *this->houses, this->SpurDraft(*plan.after, a, turned), around.get()))) continue;
		const Edge &track = *plan.after->GetEdge(h.edge);
		z = track.Z(h.s);
		slope = (track.Z(track.Length()) - track.Z(0)) / track.Length() * (track.path.Direction(h.s).Dot(turned) > 0 ? 1 : -1);
		out = a; way = turned;
		return true;
	}
	return false;
}
/** Who lives and works so near that they would walk to a train. */
/** @param dry Only those who get there without crossing water. */
double World::PeopleNear(Vec2 p, bool dry) const
{
	const Chart *chart = dry && this->economy->settings[Setting::Walking] ? this->Here().chart : nullptr;
	auto wet = [&](Vec2 from) {
		const int steps = int((from - p).Length() / 20);
		for (int i = 1; i < steps; i++) if (chart->Depth(p + (from - p) * (double(i) / steps)) > 0) return true;
		return false;
	};
	constexpr double FAR = tune::REACH_RAIL * 0.85; // As they walk, it is further.
	double sum = 0;
	for (const BuildingPtr &b : this->towns->buildings.Near(p - Vec2{FAR, FAR}, p + Vec2{FAR, FAR})) if (b->Distance(p) < FAR && !(chart && wet(b->p.XY()))) sum += b->Homes() + b->Jobs();
	return sum;
}

StationDraft World::PlatformDraft(Vec2 a, Vec2 way) const
{
	StationDraft d;
	d.ax = Mm(a.x); d.ay = Mm(a.y); d.bx = Mm(a.x + way.x * PLATFORM); d.by = Mm(a.y + way.y * PLATFORM);
	d.tracks = 1; d.join = JOIN_NONE;
	return d;
}

/** What this line of a plan could carry in a month. Its places are known. */
double World::RailUnits(const Rival &r, const RivalLine &l) const
{
	if (l.cargo == Cargo::People) return RailRiders(this->PeopleNear(l.at[0] + r.ways[0] * (PLATFORM / 2), true), this->PeopleNear(l.at[1] + r.ways[1] * (PLATFORM / 2), true));
	const auto i = this->economy->industries.find(l.from.id);
	if (i == this->economy->industries.end()) return 0;
	const Slots &slots = SlotsOf(i->second.kind);
	double units = 0;
	for (size_t k = 0; k < slots.out.size(); k++) if (slots.out[k] == l.cargo) units += MakesOf(i->second, k) * (i->second.companies.empty() ? 0.65 : 0.3) * Steady(slots);
	return units;
}
int64_t World::RailWorth(const Rival &r, const RivalLine &l) const
{
	const Trainful t(l.cargo, *this->economy, l.rail);
	return std::max<int64_t>(0, std::llround(WiseFor(l.cargo, this->RailUnits(r, l), (l.at[0] - l.at[1]).Length(), t.room, t.kmh, t.running, PayOf(*this->economy), t.price, r.nature == Nature::Railwayman) * (RichOf(*this->economy, rv::ItemOf(this->economy->companies, r.company)) ? 2 : 1)));
}

/** The track behind the first platform. @param a Where the platform begins. */
Draft World::SpurDraft(const Network &net, Vec2 a, Vec2 way) const
{
	Draft d;
	const Vec2 end = a - way * SPUR;
	/* As level as the platform where some earth is enough for that, because a depot needs level track. */
	if (const Hit h = net.Nearest(a, 12, Kind::Track); h.edge) {
		const double up = net.GetEdge(h.edge)->Z(h.s) - RulesOf(Kind::Track).drop - this->land.Height(end.x, end.y);
		if (std::abs(up) < 4) d.b_up = Mm(up);
	}
	d.kind = Kind::Track; d.ax = Mm(a.x); d.ay = Mm(a.y); d.bx = Mm(end.x); d.by = Mm(end.y);
	return d;
}

/** The dock or the airport at one end of a line. */
StationDraft World::EndDraft(const RivalLine &l, Vec2 at, Vec2 way) const
{
	if (l.kind == RivalLine::Kind::Train) return this->PlatformDraft(at, way);
	StationDraft d;
	const bool ship = l.kind == RivalLine::Kind::Ship;
	d.kind = ship ? StopKind::Dock : StopKind::Air;
	d.ax = Mm(at.x); d.ay = Mm(at.y); d.dx = Mm(at.x + way.x * 100); d.dy = Mm(at.y + way.y * 100);
	d.has_dir = true; d.join = JOIN_NONE;
	d.bays = uint8_t(ship ? DOCK : l.size);
	return d;
}
/** Works out some tiles of land below something large that comes next, so that building it takes no long step. False: there was still something to do. */
bool World::ReadyLand(Vec2 middle, Vec2 way, Vec2 size, int most)
{
	constexpr double BESIDE = 34 + TILE * 0.71; // The banks, and half a tile.
	const Vec2 along = way.Unit(), aside = along.Left();
	const double far = size.Length() / 2 + BESIDE;
	auto of = [](double v) { return std::clamp(int(std::floor((v + REGION_HALF) / TILE)), 0, TILE_COUNT - 1); };
	int done = 0;
	for (int ty = of(middle.y - far); ty <= of(middle.y + far); ty++) for (int tx = of(middle.x - far); tx <= of(middle.x + far); tx++) {
		const Vec2 off = Vec2{(tx + 0.5) * TILE - REGION_HALF, (ty + 0.5) * TILE - REGION_HALF} - middle;
		if (std::abs(off.Dot(along)) > size.x / 2 + BESIDE || std::abs(off.Dot(aside)) > size.y / 2 + BESIDE) continue;
		if (this->land.Prepare(ty * TILE_COUNT + tx) && ++done >= most) return false;
	}
	return done == 0;
}
/** The station that an oil rig has by itself, or 0. */
uint32_t World::RigStop(const Party &party) const
{
	if (party.type == Party::Type::Industry) for (auto &[id, s] : this->stations->Plan()->slabs) if (s.rig == party.id) return s.station;
	return 0;
}
/** A second line may use a dock or an airport that is there: that saves the price and the place, and people can change from one to the other. */
std::pair<const RivalLine *, int> World::OwnStop(const Rival &r, const Party &party, RivalLine::Kind kind) const
{
	if (party.type != Party::Type::Town) return {nullptr, 0};
	const bool air = kind == RivalLine::Kind::Air;
	if (air && !RichOf(*this->economy, rv::ItemOf(this->economy->companies, r.company))) return {nullptr, 0}; // Else airlines would grow faster than a beginner.
	for (const RivalLine &l : r.lines) for (int n = 0; n < 2; n++) {
		if (l.kind != kind || l.cargo != Cargo::People || l.closing || !((n == 0 ? l.from : l.to) == party) || !this->stations->all.contains(l.stops[n])) continue;
		if (std::count_if(r.lines.begin(), r.lines.end(), [&](const RivalLine &o) { return o.stops[0] == l.stops[n] || o.stops[1] == l.stops[n]; }) < (air ? 1 + FieldOf(l.size).stands / 2 : 3)) return {&l, n}; // More would wait for each other.
	}
	return {nullptr, 0};
}
/** A dock near a town or an industry. @param turn So many good places it leaves out. @param place Where it goes on, because it looks at a few places each time. Afterwards 0: that was the last one. */
bool World::DockAt(const Rival &r, const Party &party, uint32_t turn, uint32_t &place, Vec2 &at, Vec2 &out, int32_t &depth) const
{
	const DockSpec &spec = DockOf(DOCK);
	const Industry *works = nullptr;
	Vec2 base;
	if (party.type == Party::Type::Town) base = rv::ItemOf(this->towns->list, party.id).Centre();
	else { works = &rv::ItemOf(this->economy->industries, party.id); base = works->site->Middle(); }
	const Place here = this->Here();
	const auto around = this->LookAround({std::shared_ptr<void>(), this->woods.get()}, r.company);
	const Vec2 most = this->land.Reach();
	const double last = works ? spec.reach + 100 : rv::ItemOf(this->towns->list, party.id).Radius() + spec.reach / 2;
	const double reach = spec.reach * 0.8;
	const auto people = [&](Vec2 p) {
		double homes = 0;
		for (const BuildingPtr &b : this->towns->buildings.Near(p - Vec2{reach, reach}, p + Vec2{reach, reach})) if (b->Distance(p) < reach) homes += b->Homes() + b->Jobs();
		return homes;
	};
	/* From the middle outward in all directions, until the water begins. */
	std::vector<std::tuple<double, int, Vec2>> good;
	for (int k = 0; k < 32; k++) {
		const Vec2 way{Cos(k * PI / 16), Sin(k * PI / 16)};
		for (double far = 30; far < last; far += 15) {
			const Vec2 p = base + way * far;
			if (std::max(std::abs(p.x) - most.x, std::abs(p.y) - most.y) > -80) break;
			if (!here.Wet(p)) continue;
			double deep = 0;
			for (double more = 15; more < 80; more += 15) deep = std::max(deep, here.chart->Depth(p + way * more));
			if (deep < 2) { if (deep < 0.1) continue; break; }
			if (works) { if (const double from = works->site->Distance(p); from < spec.reach - 50) good.push_back({from, k, p}); break; }
			if (const double homes = people(p); homes > 500) good.push_back({-homes, k, p});
			break;
		}
	}
	std::sort(good.begin(), good.end(), [](const auto &a, const auto &b) { return std::get<0>(a) != std::get<0>(b) ? std::get<0>(a) < std::get<0>(b) : std::get<1>(a) < std::get<1>(b); }); // throws: no, because it is a tuple.
	if (good.size() > (works ? 12 : 8)) good.resize(works ? 12 : 8);
	/* A works at the shore is in its own way there, a street runs along the water, or others have built. Then further along the shore. */
	{
		std::vector<std::tuple<double, int, Vec2>> along;
		constexpr double STEP = 50;
		const int wide = int((works ? spec.reach * 2 : last) / STEP);
		for (int k = 0; k < (2 * wide + 1) * (2 * wide + 1); k++) {
			const Vec2 p = base + Vec2{double(k % (2 * wide + 1) - wide), double(k / (2 * wide + 1) - wide)} * STEP;
			double from = works ? works->site->Distance(p) : 0;
			if ((works && (from < 60 || from > spec.reach - 50)) || std::max(std::abs(p.x) - most.x, std::abs(p.y) - most.y) > -80 || !here.Wet(p)) continue;
			/* The land is not far, but no further from the works than ships may load. */
			if (![&] { for (int n = 0; n < 8; n++) if (!here.Wet(p + Vec2{Cos(n * PI / 4), Sin(n * PI / 4)} * STEP)) return true; return false; }()) continue;
			if (!works && (from = -people(p)) > -500) continue;
			along.push_back({from, k, p});
		}
		std::sort(along.begin(), along.end(), [](const auto &a, const auto &b) { return std::get<0>(a) != std::get<0>(b) ? std::get<0>(a) < std::get<0>(b) : std::get<1>(a) < std::get<1>(b); }); // throws: no, because it is a tuple.
		if (works && along.size() > 24) along.resize(24);
		/* In a town two places next to each other mostly fail for the same reason. */
		for (const auto &one : along) {
			if (good.size() >= (works ? 36 : 18)) break;
			if (works || std::none_of(good.begin(), good.end(), [&](const auto &o) { return (std::get<2>(o) - std::get<2>(one)).Length() < 90; })) good.push_back(one); // throws: no, because these are tuples.
		}
	}
	constexpr uint32_t EACH = 6;
	uint32_t found = place / 100;
	const uint32_t first = place % 100;
	RivalLine l;
	l.kind = RivalLine::Kind::Ship;
	for (size_t i = first; i < good.size(); i++) {
		if (i == first + EACH) { place = found * 100 + uint32_t(i); return false; }
		const Vec2 p = std::get<2>(good[i]); // throws: no, because it is a tuple.
		const Quay q = FindQuay(here, p, {}, spec.length, spec.yard, spec.depth);
		if (!q.ok || q.depth < 20) continue;
		if (!PlanStation(here, this->stations->Plan(), r.company, this->EndDraft(l, p, q.out), {-most.x, -most.y, most.x, most.y}, around.get()).ok) continue;
		if (found++ < turn) continue;
		at = p; out = q.out; depth = q.depth;
		return true;
	}
	place = 0;
	return false;
}
/** An airport beside a town: near enough for its people, with the terminal on their side. */
bool World::FieldAt(const Rival &r, const Party &party, uint32_t turn, int32_t size, Vec2 &at, Vec2 &way) const
{
	const bool town = party.type == Party::Type::Town;
	Vec2 centre;
	if (!this->MiddleOfParty(party, centre)) return false;
	const double radius = town ? rv::ItemOf(this->towns->list, party.id).Radius() : 250, people = town ? rv::ItemOf(this->towns->list, party.id).people : 0;
	const FieldSpec &f = FieldOf(size);
	const auto around = this->LookAround({std::shared_ptr<void>(), this->woods.get()}, r.company);
	const Vec2 most = this->land.Reach();
	RivalLine l;
	l.kind = RivalLine::Kind::Air; l.size = size;
	/* A few places each time, because one that fits needs a long look. */
	static constexpr double FAR[] = {0.3, 0.5, 0.7, 0.9, 1.1, 1.3, 1.6};
	constexpr int ANGLES = 24, ALL = int(std::size(FAR)) * ANGLES * 2;
	const int here = ALL / int(FieldTries(r)); // So that all places have had their turn at the end.
	const double off = f.body * 2.5 + f.span;
	int plans = 0;
	for (int k = 0; k < here && plans < 1; k++) {
		const int place = (int(turn % FieldTries(r)) * here + k) * 131 % ALL; // Not all on one side after each other.
		const double a = place % ANGLES * 2 * PI / ANGLES;
		const bool turned = place / ANGLES % 2;
		const Vec2 u{Cos(a), Sin(a)}, p = centre + u * (radius * FAR[place / (ANGLES * 2)] + (turned ? f.length / 2 : off) + 60);
		if (std::max(std::abs(p.x) - most.x, std::abs(p.y) - most.y) > -f.length / 2 - 60) continue;
		/* Only where the ground is nearly level and dry, and where it is not too loud. */
		const Vec2 along = turned ? u : u.Left();
		Airport field;
		field.size = uint8_t(size);
		if (!MayLie(this->Here(), *this->stations->Plan(), {p, along, field})) continue;
		double homes = 0;
		const double reach = f.reach * 0.9;
		for (const BuildingPtr &b : this->towns->buildings.Near(p - Vec2{reach, reach}, p + Vec2{reach, reach})) if (b->Distance(p) < reach) homes += b->Homes();
		if (town ? homes < std::min(people * 0.15, ForRotors(size) ? 150.0 : 1e9) : (p - centre).Length() > reach) continue;
		/* A railway or a road through the middle never works. */
		bool crossed = false;
		for (int i = -3; i <= 3; i++) crossed |= this->net->Nearest(p + along * (f.length / 2 * i / 3.0), 45, Kind::Track).edge || this->net->Nearest(p + along * (f.length / 2 * i / 3.0), 30, Kind::Road).edge;
		if (crossed) continue;
		plans++;
		const StationPlan plan = PlanStation(this->Here(), this->stations->Plan(), r.company, this->EndDraft(l, p, along), {-most.x, -most.y, most.x, most.y}, around.get());
		if (!plan.ok) continue;
		at = p; way = along;
		return true;
	}
	return false;
}
/** The best ship that can sail between these docks, or -1. */
/** The plan was made from the middle of a town or industry, with the largest ship. Now that the docks have their places: which ship suits best, how far does it sail around the land, and what does it bring? */
bool World::SuitShip(RivalLine &l) const
{
	const double year_seconds = World::MONTH * 12 / 20.0, metres = (l.at[0] - l.at[1]).Length();
	const bool people = l.cargo == Cargo::People;
	/* How much there is to carry in a year. Only those who live near the dock come. */
	double units = people ? 1e9 : 0;
	if (auto from = this->economy->industries.find(l.from.id); !people && from != this->economy->industries.end()) {
		const Industry &i = from->second;
		const Slots &slots = SlotsOf(i.kind);
		for (size_t k = 0; k < slots.out.size(); k++) if (slots.out[k] == l.cargo) {
			units = MakesOf(i, k) * 12 * (i.companies.empty() ? 0.65 : 0.3);
		}
	}
	if (people) for (Vec2 p : l.at) {
		const double reach = DockOf(DOCK).reach * 0.8;
		double homes = 0;
		for (const BuildingPtr &b : this->towns->buildings.Near(p - Vec2{reach, reach}, p + Vec2{reach, reach})) if (b->Distance(p) < reach) homes += b->Homes();
		units = std::min(units, homes * QUAY_TRIPS * 12);
	}
	int64_t most = 0;
	const int32_t depth = l.size;
	int looked = 0;
	for (int i : BestShips(l.cargo, *this->economy, depth)) {
		if (++looked > 4) break;
		const ShipModel &m = ShipModels()[size_t(i)];
		/* The first one that ShipFor finds for this depth is the one that will be bought. */
		if (this->ShipFor(l.cargo, m.size.draught + 4, l.at[0], l.at[1]) != i) continue;
		const SeaWay way = FindWay(*this->ships->SeaFor(m.size), l.at[0], l.at[1], 120);
		if (!way.ok) continue;
		const double seconds = way.length / (m.kmh / 3.6 * 0.95) + 90, trips = year_seconds / (2 * seconds), room = RoomFor(m, l.cargo);
		const double load = trips * room * (people ? 1.1 : 0.9);
		const double count = std::clamp(std::ceil(units / load), 1.0, 5.0);
		const int64_t profit = int64_t(std::min(units, load * count) * double(UnitPay(l.cargo, int32_t(metres), int64_t(seconds * 20))) * PayOf(*this->economy) - count * double(m.running));
		if (profit - int64_t(count) * m.price / 16 <= most) continue; // The dearer one must bring that much more.
		most = profit - int64_t(count) * m.price / 16;
		l.income = profit; l.wanted = uint32_t(count); l.size = m.size.draught + 4;
	}
	return most > 0;
}

int World::ShipFor(Cargo cargo, int32_t depth, Vec2 a, Vec2 b) const
{
	if (!this->ships) return -1;
	int looked = 0;
	for (int i : BestShips(cargo, *this->economy, depth)) {
		if (++looked > 4) break;
		const SeaPtr sea = this->ships->SeaFor(ShipModels()[size_t(i)].size);
		if (!sea) return -1;
		const int p = sea->Nearest(a, 120), q = sea->Nearest(b, 120);
		if (p >= 0 && q >= 0 && sea->part[size_t(p)] == sea->part[size_t(q)]) return i;
	}
	return -1;
}
/** A shipyard on the shore not far from the first dock. */
Result World::YardFor(const Rival &r, const RivalLine &l, uint32_t turn, Vec2 &at, bool look)
{
	Result out;
	out.message = "There is no place for a shipyard.";
	const Place place = this->Here();
	const double far = 140 + 90 * (turn / 2);
	const Vec2 base = this->RigStop(l.from) ? l.at[1] : l.at[0]; // Not at an oil rig.
	const auto around = this->LookAround({std::shared_ptr<void>(), this->woods.get()}, r.company);
	int plans = 0;
	for (int k = int(turn % 2); k < 24; k += 2) {
		const Vec2 p = base + Vec2{Cos(k * PI / 12), Sin(k * PI / 12)} * far;
		bool wet = false, dry = false;
		for (int i = 0; i < 8; i++) { const Vec2 q = p + Vec2{Cos(i * PI / 4), Sin(i * PI / 4)} * 45; (place.Wet(q) ? wet : dry) = true; }
		if (!wet || !dry) continue;
		const HarbourDraft d{HarbourTool::Shipyard, Mm(p.x), Mm(p.y)};
		if (look && ++plans > 3) break;
		const HarbourPlan plan = PlanHarbours(place, this->ships->Harbour(), r.company, d, around.get());
		if (!plan.ok || this->ShipFor(l.cargo, std::min(l.size, plan.depth), rv::ItemOf(plan.harbours->yards, plan.fresh).Gate(), l.at[0]) < 0) continue;
		if (look) { out.ok = true; return out; }
		out = this->Act(r, BuildHarbour{d});
		if (out.ok) { at = rv::ItemOf(this->ships->Harbour()->yards, out.id).p; return out; }
	}
	return out;
}

/** Works out the places and the way between them. False: this does not go. */
/** Rails in the streets between both stops, and to the place of the depot. */
std::array<ChangeRoad, 2> World::RailsFor(const RivalLine &l) const
{
	std::array<ChangeRoad, 2> out;
	for (int i = 0; i < 2; i++) {
		const Vec2 to = i ? l.shed : l.at[1];
		out[size_t(i)] = {Mm(l.at[0].x), Mm(l.at[0].y), Mm(to.x), Mm(to.y), ChangeRoad::What::Tram, 1, false};
	}
	return out;
}

/** The middle of a town or an industry. */
bool World::MiddleOfParty(const Party &p, Vec2 &out) const
{
	if (p.type == Party::Type::Town) { auto t = this->towns->list.find(p.id); if (t == this->towns->list.end()) return false; out = t->second.Centre(); return true; }
	auto i = this->economy->industries.find(p.id);
	if (i == this->economy->industries.end() || i->second.gone) return false;
	out = i->second.site->Middle();
	return true;
}
/** The first platform of a railway, at another place each time. */
bool World::FirstEnd(Rival &r, double &z, double &slope)
{
	Vec2 a, b;
	if (!this->MiddleOfParty(r.plan.from, a) || !this->MiddleOfParty(r.plan.to, b)) return false;
	r.ways[0] = (b - a).Unit();
	return this->PlatformAt(r, r.plan.from, r.ways[0], 3 * (r.tries / WAYS), true, r.plan.at[0], z, slope);
}

bool World::Prepare(Rival &r)
{
	RivalLine &l = r.plan;
	const uint32_t turn = l.kind == RivalLine::Kind::Train ? r.tries / WAYS : r.tries;
	Vec2 a, b;
	if (!this->MiddleOfParty(l.from, a) || !this->MiddleOfParty(l.to, b)) { r.part = 0; return false; }
	const auto around = this->LookAround({std::shared_ptr<void>(), this->woods.get()}, r.company);
	RouteWish wish;
	r.drafts.clear();
	r.price = 0;
	if (l.kind == RivalLine::Kind::Air) {
		/* Where there is no room for a large one, a small one will do. */
		const int32_t year = YearOf(*this->economy);
		const uint32_t each = FieldTries(r);
		if (turn == each || turn == 2 * each) {
			int32_t size = 0;
			bool smaller = false;
			for (const int32_t s : FIELDS_OF_RIVALS) {
				if (smaller && !size && year >= FieldOf(s).from && year <= FieldOf(s).until && BestPlane(*this->economy, s, (a - b).Length(), l.cargo) >= 0) size = s;
				smaller |= s == l.size;
			}
			if (!size) { r.tries = 100; return false; }
			l.size = size;
			if (!l.stops[0]) l.at[0] = {};
		}
		/* An oil rig has its landing already. */
		if (const uint32_t rig = this->RigStop(l.to)) for (auto &[id, slab] : this->stations->Plan()->slabs) if (slab.station == rig) { l.stops[1] = rig; l.at[1] = slab.At(slab.Length() / 2).XY(); }
		/* An airport of another line of its own needs no place and no price. */
		for (int n = 0; n < 2 && turn % each == 0; n++) if (const auto [own, side] = this->OwnStop(r, n ? l.to : l.from, l.kind); own && !l.stops[n]) {
			if (FieldOf(own->size).length < FieldOf(l.size).length && BestPlane(*this->economy, own->size, (a - b).Length(), l.cargo) < 0) continue;
			if (FieldOf(own->size).length < FieldOf(l.size).length) l.size = own->size;
			l.stops[n] = own->stops[side]; l.at[n] = own->at[side];
		}
		if (l.stops[0] && l.stops[1]) return true;
		if (l.stops[1]) return this->FieldAt(r, l.from, turn, l.size, l.at[0], r.ways[0]);
		/* One end after the other: a place for the first one is kept. */
		if (l.at[0].Length() < 1) { if (this->FieldAt(r, l.from, turn, l.size, l.at[0], r.ways[0])) r.tries = turn - turn % each; else l.at[0] = {}; return false; } // The other end may look everywhere as well.
		return this->FieldAt(r, l.to, turn, l.size, l.at[1], r.ways[1]);
	}
	if (l.kind == RivalLine::Kind::Ship) {
		if (turn > 2) return false;
		/* A few places at the shore each time, for one end after the other, and at last the ships. All at once would be too long a step. */
		const int n = int(r.part / SHORE);
		auto nothing = [&] { l.stops[0] = l.stops[1] = l.yard = 0; r.part = 0; return false; };
		if (r.part == 0) nothing();
		if (n < 2) {
			const Party &end = n == 0 ? l.from : l.to;
			int32_t depth = DockOf(DOCK).depth;
			if ((l.stops[n] = this->RigStop(end))) { for (auto &[id, berth] : this->stations->Plan()->berths) if (berth.station == l.stops[n] && berth.kind == StopKind::Dock) l.at[n] = berth.line[0]; }
			else if (const auto [own, side] = this->OwnStop(r, end, RivalLine::Kind::Ship); own && l.cargo == Cargo::People) {
				l.stops[n] = own->stops[side]; l.at[n] = own->at[side]; depth = own->size;
				if (own->yard && this->ships->Harbour()->yards.contains(own->yard)) { l.yard = own->yard; l.shed = own->shed; }
			} else {
				uint32_t place = r.part % SHORE;
				const bool found = this->DockAt(r, end, turn, place, l.at[n], r.ways[n], depth);
				if (!found && !place) return nothing();
				if (!found) { r.part = uint32_t(n) * SHORE + place; return false; }
			}
			(n == 0 ? r.end.x : r.end.y) = depth;
			r.part = uint32_t(n + 1) * SHORE;
			return false;
		}
		l.size = int32_t(std::min(r.end.x, r.end.y));
		if (!this->SuitShip(l)) return nothing();
		r.part = 0;
		return true;
	}
	if (l.kind == RivalLine::Kind::Tram) {
		if (turn > 0) return false;
		bool shed = false; // Rails without a place for a depot are lost money.
		for (const ChangeRoad &c : this->RailsFor(l)) {
			const RoadChange plan = PlanRoadChange(*this->net, *this->houses, c, around.get());
			if (!plan.ok && !plan.edges.empty()) return false;
			r.price += plan.cost;
			shed = shed || !this->SpotsOnRoad(plan.after ? *plan.after : *this->net, r, l.at[0], 40, 1000, true, nullptr).empty();
		}
		return shed;
	}
	if (l.kind == RivalLine::Kind::Town || l.kind == RivalLine::Kind::Coach) {
		const TownData &s = rv::ItemOf(this->towns->list, l.from.id), &t = rv::ItemOf(this->towns->list, l.to.id);
		const std::vector<Vec2> one = this->StopsIn(r, s, {1e7, 0}, 0, 1e9);
		if (turn >= std::min<size_t>(one.size(), 4)) return false;
		l.at[0] = one[turn];
		const bool inside = l.kind == RivalLine::Kind::Town;
		const std::vector<Vec2> two = this->StopsIn(r, t, l.at[0], inside ? std::clamp(t.Radius() * 0.9, 280.0, 450.0) : 0, inside ? 1600 : 1e9);
		if (two.empty()) return false;
		l.at[1] = two[0];
		auto linked = [&](Vec2 p, Vec2 q, double most) { return !WayAlong(*this->net, this->net->Nearest(p, 10, Kind::Road), this->net->Nearest(q, 10, Kind::Road), Kind::Road, most, false).empty(); };
		if (inside) {
			/* A longer ride brings more, so of two good places the further one. */
			double best = 0;
			for (Vec2 q : two) if (const double far = (q - l.at[0]).Length(), worth = this->CatchAt(r, q) * std::min(far, 1000.0); worth > best && linked(l.at[0], q, far * 2.2 + 200)) { best = worth; l.at[1] = q; }
			if (best <= 0) return false;
			best = 0;
			for (Vec2 p : one) if (const double far = (p - l.at[1]).Length(), worth = this->CatchAt(r, p) * std::min(far, 1000.0); worth > best && linked(p, l.at[1], far * 2.2 + 200)) { best = worth; l.at[0] = p; }
			return true;
		}
		if (linked(l.at[0], l.at[1], (l.at[1] - l.at[0]).Length() * 1.8 + 400)) return true;
		if (!this->GateOf(s, b, turn, wish.a) || !this->GateOf(t, a, turn, wish.b)) return false;
		if (!linked(l.at[0], wish.a, 4000) || !linked(l.at[1], wish.b, 4000)) return false;
	} else if (l.kind == RivalLine::Kind::Truck) {
		if (!this->BesideWorks(r, rv::ItemOf(this->economy->industries, l.from.id), b, turn, wish.a)) return false;
		if (l.to.type == Party::Type::Town) {
			const Hit h = this->net->Nearest(b, 250, Kind::Road);
			if (!h.edge) return false;
			l.at[1] = this->net->GetEdge(h.edge)->path.At(h.s);
			const Hit k = this->net->Nearest(wish.a, 5, Kind::Road);
			if (k.edge && !WayAlong(*this->net, k, h, Kind::Road, (wish.a - l.at[1]).Length() * 1.8 + 400, false).empty()) { l.at[0] = wish.a; return true; }
			if (!this->GateOf(rv::ItemOf(this->towns->list, l.to.id), a, turn, wish.b)) return false;
		} else {
			if (!this->BesideWorks(r, rv::ItemOf(this->economy->industries, l.to.id), a, turn, wish.b)) return false;
			l.at[1] = wish.b;
		}
		l.at[0] = wish.a;
		const Hit h = this->net->Nearest(wish.a, 5, Kind::Road), k = this->net->Nearest(wish.b, 5, Kind::Road);
		if (h.edge && k.edge && !WayAlong(*this->net, h, k, Kind::Road, (wish.a - wish.b).Length() * 1.8 + 400, false).empty()) return true;
	} else {
		wish.a_z = r.end.x; wish.a_slope = r.end.y; // From FirstEnd().
		/* The other platform first, and the next times one way after the other between them. */
		if (r.part < WAY) {
			double z = 0, slope = 0;
			r.part = 0;
			r.ways[1] = (b - a).Unit();
			if (!this->PlatformAt(r, l.to, r.ways[1], 3 * turn, false, l.at[1], z, slope)) {
				r.tries += turn == 0 ? 100 : WAYS - 1; // At first: there is no place at all.
				return false;
			}
			l.shed = {z, slope}; // Until there is a depot.
			r.part = WAY;
			return false;
		}
		wish.b_z = l.shed.x; wish.b_slope = l.shed.y;
		wish.lead = LEADS[r.tries % WAYS];
		wish.manner = int(r.part - WAY); // One in each step, because all of them are too long a step.
		/* Now it knows who lives near them. */
		if (l.cargo == Cargo::People) {
			const Trainful t(l.cargo, *this->economy, l.rail);
			const Outlook real = OutlookOf(l.kind, l.cargo, this->RailUnits(r, l), (l.at[0] - l.at[1]).Length(), t.room, t.kmh, t.running, PayOf(*this->economy));
			l.income = std::min(l.income, int64_t(std::max(real.profit, 1.0)));
		}
		wish.kind = Kind::Track;
		wish.a = l.at[0] + r.ways[0] * PLATFORM; wish.b = l.at[1];
		wish.level = true;
		wish.leave = r.ways[0]; wish.arrive = r.ways[1];
	}
	/* Only what is missing: up to a road that leads to the other end, and from there on the same at this end. Not while it is small, else rivals would grow faster than a beginner. */
	if (wish.kind == Kind::Road && RichOf(*this->economy, rv::ItemOf(this->economy->companies, r.company))) {
		double most = (l.at[0] - l.at[1]).Length() * 1.8 + 400;
		if (Vec2 p; this->RoadTowards(wish.a, l.at[1], most, turn, p)) wish.b = p;
		if (Vec2 p; this->RoadTowards(wish.b, l.at[0], most, 0, p)) wish.a = p;
	}
	const Route route = FindRoute(this->land, *this->net, *around, wish);
	r.drafts = route.drafts;
	if (l.kind != RivalLine::Kind::Train) return !r.drafts.empty() && r.drafts.size() < 60;
	/* Planning each part takes long, so a way with many bridges is left at once. */
	if (!r.drafts.empty() && r.drafts.size() < 60 && route.cost + route.cost / 8 + 380 * K <= this->RailWorth(r, l)) return true;
	if (route.more) r.part++;
	else if ((r.tries + 1) % WAYS) { r.tries++; r.part = WAY; }
	else r.part = 0;
	return false;
}

/** Another way from where its road or track ends now to where it was going: something came in between since it was planned. */
bool World::GoOnFrom(Rival &r)
{
	const bool rail = r.plan.kind == RivalLine::Kind::Train;
	const Hit h = this->net->Nearest(r.end, 2, rail ? Kind::Track : Kind::Road);
	if (!h.edge) return false;
	const Edge &e = *this->net->GetEdge(h.edge);
	const bool front = h.s > e.Length() / 2;
	RouteWish wish;
	wish.kind = rail ? Kind::Track : Kind::Road;
	wish.a = r.end; wish.b = {r.drafts.back().bx / 1000.0, r.drafts.back().by / 1000.0};
	wish.leave = e.Away(front ? e.b : e.a) * -1;
	if (rail) {
		wish.level = true;
		wish.arrive = r.ways[1];
		wish.a_z = e.Z(h.s); wish.a_slope = e.Slope(h.s) * (front ? 1 : -1);
		wish.b_z = r.plan.shed.x; wish.b_slope = r.plan.shed.y;
		wish.manner = int(r.tries) - 1; // One each time, because all of them are too long a step.
	}
	const Route route = FindRoute(this->land, *this->net, *this->LookAround({std::shared_ptr<void>(), this->woods.get()}, r.company), wish);
	if (route.drafts.empty()) return route.more;
	r.drafts = route.drafts;
	r.part = 0;
	return true;
}

/* ---------------------------------------------------------------- One small thing at a time */

/** Where a stop or a depot could be along the roads near a place, the nearest first. @param works The industry that must be in reach, or null. */
std::vector<RoadSpot> World::SpotsOnRoad(const Network &roads, const Rival &r, Vec2 p, double least, double most, bool shed, const Industry *works) const
{
	const bool tram = shed && r.plan.kind == RivalLine::Kind::Tram;
	std::vector<RoadSpot> places;
	for (uint32_t id : roads.Near(p.x - most, p.y - most, p.x + most, p.y + most)) {
		const Edge &e = *roads.GetEdge(id);
		if (e.kind != Kind::Road || e.one_way || !HasDoors(e.road) || (e.owner && e.owner != r.company) || e.Length() < 30) continue;
		if (tram && !e.tram) continue;
		const int parts = std::max(1, int(e.Length() / 30));
		for (int k = 0; k < parts; k++) {
			const double s = e.Length() * (k + 0.5) / parts;
			const double far = (e.path.At(s) - p).Length();
			if (const double slope = (e.Z(std::min(e.Length(), s + 10)) - e.Z(std::max(0.0, s - 10))) / 20; std::abs(slope) > 0.04 || (works && works->site->Distance(e.path.At(s)) > tune::REACH_TRUCK - 30)) continue;
			/* Where vehicles stop on both sides already, perhaps those of somebody else, no stop fits any more. */
			if (!shed) { int taken = 0; for (auto &[no, b] : this->stations->Plan()->berths) if (b.edge == id && b.side && b.from < s + 12 && b.to > s - 12) taken |= b.side > 0 ? 1 : 2; if (taken == 3) continue; }
			if (far < least || far > most || !OnGround(e, std::max(0.0, s - 12), std::min(e.Length(), s + 12))) continue;
			/* In the middle of a large town there are houses along nearly every street. */
			if (const Vec2 side = e.path.Direction(s).Left() * 18; shed && this->towns->buildings.At(e.path.At(s) + side, 7) && this->towns->buildings.At(e.path.At(s) - side, 7)) continue;
			places.push_back({far, id, k});
		}
	}
	std::sort(places.begin(), places.end());
	return places;
}

/** A stop or a depot beside a road, near a place. */
Result World::NearRoad(const Rival &r, Vec2 p, double least, double most, uint32_t turn, bool shed, Vec2 &at)
{
	/* The industry must be in reach. */
	const Industry *works = nullptr;
	if (!shed && r.plan.kind == RivalLine::Kind::Truck && (r.stage != Rival::Stage::Second || r.plan.to.type == Party::Type::Industry)) { auto i = this->economy->industries.find(r.stage == Rival::Stage::Second ? r.plan.to.id : r.plan.from.id); if (i != this->economy->industries.end()) works = &i->second; }
	const bool tram = shed && r.plan.kind == RivalLine::Kind::Tram;
	const std::vector<RoadSpot> places = this->SpotsOnRoad(*this->net, r, p, least, most, shed, works);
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
			out = this->Act(r, BuildRoads{{tram ? RoadTool::TramYard : RoadTool::Yard, Mm(q.x), Mm(q.y), Rule::Auto}});
			if (out.ok) { at = rv::ItemOf(this->traffic->Plan()->yards, out.id).p.XY() + rv::ItemOf(this->traffic->Plan()->yards, out.id).in * 8; break; }
		}
		if (out.ok) return out;
	}
	return out;
}

/** One more vehicle for a line. 0: it does not go now. */
uint32_t World::BuyFor(const Rival &r, RivalLine &l)
{
	std::vector<Order> orders(2);
	const bool freight = !BothWays(l.cargo);
	for (int i = 0; i < 2; i++) orders[size_t(i)].target = l.stops[i];
	if (freight) orders[0].load = Loading::FullAny;
	if (freight) orders[1].load = Loading::Nothing;
	uint32_t id = 0;
	if (l.kind == RivalLine::Kind::Train) {
		const std::vector<uint16_t> models = BestTrain(l.cargo, *this->economy, l.rail);
		if (models.empty()) return 0;
		const Result bought = this->Act(r, TrainCommand{BuyTrain{l.yard, models, 0}});
		if (!bought.ok) return 0;
		id = bought.id;
		if (freight) this->Act(r, TrainCommand{Refit{id, l.cargo, -1}});
		this->Act(r, TrainCommand{SetOrders{id, orders}});
		this->Act(r, TrainCommand{RunTrain{id, true}});
	} else if (l.kind == RivalLine::Kind::Ship || l.kind == RivalLine::Kind::Air) {
		const bool ship = l.kind == RivalLine::Kind::Ship;
		const int model = ship ? this->ShipFor(l.cargo, l.size, l.at[0], l.at[1]) : BestPlane(*this->economy, l.size, (l.at[0] - l.at[1]).Length(), l.cargo, 1.02);
		if (model < 0) return 0;
		const Result bought = ship ? this->Act(r, ShipCommand{BuyShip{l.yard, uint16_t(model), l.cargo}}) : this->Act(r, PlaneCommand{BuyPlane{l.yard, uint16_t(model), l.cargo == Cargo::People ? NOTHING : l.cargo}});
		if (!bought.ok) return 0;
		id = bought.id;
		if (l.vehicles.empty()) this->Tell(r, l.kind, SetOrders{id, orders});
		else this->Tell(r, l.kind, UseOrders{id, l.vehicles[0], true});
		this->Tell(r, l.kind, RunTrain{id, true});
	} else {
		const int model = BestRoad(l.cargo, *this->economy, l.kind == RivalLine::Kind::Tram);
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

/** The first place where trains pass each other lies halfway, the next two between that and the ends. */
static constexpr double LOOPS_AT[] = {0.5, 0.25, 0.75};

/** A second track, with a signal for one direction on each, so that trains can pass each other. One try each time. */
bool World::PassingLoop(const Rival &r, RivalLine &l)
{
	constexpr double LONG = 400, SIGNAL = 105; // Metres: the whole loop, and from its switch to the signal.
	if (l.loops >= std::size(LOOPS_AT)) { l.loop = 2; return false; }
	std::vector<std::pair<double, uint32_t>> places;
	std::set<uint32_t> seen;
	for (Vec2 p : l.track) if (const Hit h = this->net->Nearest(p, 5, Kind::Track); h.edge && seen.insert(h.edge).second) {
		const Edge &e = *this->net->GetEdge(h.edge);
		const Vec2 m = e.path.At(e.Length() / 2);
		const double a = (m - l.at[0]).Length(), b = (m - l.at[1]).Length(), off = std::abs(a / std::max(a + b, 1.0) - LOOPS_AT[l.loops]);
		if (e.owner != r.company || e.Length() <= LONG + 30 || !OnGround(e, 0, e.Length()) || (l.loops && off > 0.14)) continue;
		/* Not beside a loop that is there already. */
		if (l.loops) if (const Hit other = this->net->Nearest(m + e.path.Direction(e.Length() / 2).Left() * (TRACK_APART / 1000.0), 1, Kind::Track); other.edge) continue;
		if (l.loops) if (const Hit other = this->net->Nearest(m - e.path.Direction(e.Length() / 2).Left() * (TRACK_APART / 1000.0), 1, Kind::Track); other.edge) continue;
		places.push_back({off, h.edge});
	}
	std::sort(places.begin(), places.end());
	const size_t n = l.looked++;
	if (n / 2 >= std::min<size_t>(places.size(), 6)) { l.loop = 2; return false; }
	const EdgePtr e = this->net->edges[places[n / 2].second];
	const double from = (e->Length() - LONG) / 2;
	const Vec2 a = e->path.At(from), b = e->path.At(from + LONG), middle = e->path.At(e->Length() / 2), along = e->path.Direction(e->Length() / 2);
	Draft d;
	d.kind = Kind::Track; d.rail = e->rail; d.beside = Draft::Beside::Loop;
	d.apart = n % 2 ? -TRACK_APART : TRACK_APART;
	d.ax = Mm(a.x); d.ay = Mm(a.y); d.bx = Mm(b.x); d.by = Mm(b.y);
	const NetworkPtr before = this->net;
	if (!this->Act(r, Build{d}).ok) return false;
	for (const EdgePtr &x : this->net->edges) if (x && x->owner == r.company && IsNew(*before, *x)) l.track.push_back(x->path.At(x->Length() / 2));
	/* One track for each direction. The signal stands in front of the switch where the tracks come together. */
	bool good = true;
	for (int way : {1, -1}) {
		const Hit h = this->net->Nearest(way > 0 ? middle : middle + along.Left() * (d.apart / 1000.0), 3, Kind::Track);
		if (!h.edge) { good = false; continue; }
		const Edge &track = *this->net->GetEdge(h.edge);
		const int run = track.path.Direction(h.s).Dot(along * way) > 0 ? 1 : -1;
		const double s = h.s + run * (LONG / 2 - SIGNAL);
		if (s < 5 || s > track.Length() - 5) { good = false; continue; }
		const Vec2 mouse = track.path.At(s) + track.path.Direction(s).Left() * (1.5 * run);
		RailDraft g;
		g.tool = RailTool::Signal; g.ax = Mm(mouse.x); g.ay = Mm(mouse.y); g.kind = SignalKind::Path; g.one_way = true;
		good &= this->Act(r, BuildRails{g}).ok;
	}
	l.loop = good ? 1 : 2;
	if (good) { l.loops++; l.looked = 0; }
	return good;
}

/** Every piece of its own track that hangs together with the depot of a line. None: another line of its own has its trains there as well. */
std::vector<uint32_t> World::TrackOf(const Rival &r, const RivalLine &l) const
{
	std::vector<uint32_t> out;
	const auto depot = this->railway->Plan()->depots.find(l.yard);
	const Node *first = depot == this->railway->Plan()->depots.end() ? nullptr : this->net->GetNode(depot->second.node);
	if (!first) return out;
	std::set<uint32_t> seen;
	auto take = [&](const Node &n) { for (uint32_t id : n.edges) if (const Edge &e = *this->net->GetEdge(id); e.kind == Kind::Track && e.owner == r.company && seen.insert(id).second) out.push_back(id); };
	take(*first);
	for (size_t i = 0; i < out.size(); i++) { const Edge &e = *this->net->GetEdge(out[i]); take(*this->net->GetNode(e.a)); take(*this->net->GetNode(e.b)); }
	for (const RivalLine &other : r.lines) if (const auto d = this->railway->Plan()->depots.find(other.yard); other.kind == l.kind && other.id != l.id && d != this->railway->Plan()->depots.end()) for (uint32_t id : this->net->GetNode(d->second.node)->edges) if (seen.contains(id)) return {};
	return out;
}

/** Changes the track of a line where no train of it is under way. All of it, or nothing. */
bool World::Relay(const Rival &r, const RivalLine &l, rv::Rail kind)
{
	const std::vector<uint32_t> track = this->TrackOf(r, l);
	std::vector<std::pair<Vec2, rv::Rail>> done;
	for (uint32_t id : track) {
		const Edge &e = *this->net->GetEdge(id);
		if (e.rail == kind) continue;
		const Vec2 p = e.path.At(e.Length() / 2);
		const rv::Rail was = e.rail;
		if (!this->Act(r, ChangeRail{Mm(p.x), Mm(p.y), Mm(p.x), Mm(p.y), kind}).ok) { for (auto &[q, old] : done) this->Act(r, ChangeRail{Mm(q.x), Mm(q.y), Mm(q.x), Mm(q.y), old}); return false; }
		done.push_back({p, was});
	}
	return !track.empty();
}

/** Once a year it looks whether wires, a monorail or a maglev would pay. Then its trains go home and are sold, the track changes, and as many new ones leave. @return It is busy with that. */
bool World::Renews(const Rival &r, RivalLine &l)
{
	const std::vector<uint32_t> track = this->TrackOf(r, l);
	if (track.empty()) return false;
	if (this->net->GetEdge(track[0])->rail == l.rail) {
		const int32_t day = this->economy->clock.day;
		if (day - l.begun < 2 * YEAR || (day / 28 + int32_t(l.id)) % 13 > 2 || rv::ItemOf(this->economy->companies, r.company).cash < 0) return false;
		double comes = 0, metres = 0;
		for (int i = 0; i < (BothWays(l.cargo) ? 2 : 1); i++) if (auto s = this->stations->all.find(this->stations->PartFor(l.stops[i], r.company)); s != this->stations->all.end()) if (auto k = s->second.rated.find(l.cargo); k != s->second.rated.end()) comes += double(k->second.in_month);
		for (uint32_t id : track) metres += this->net->GetEdge(id)->Length();
		const Trainfuls trains = TrainsFor(l.cargo, *this->economy);
		const rv::Rail best = BestRail(trains, l.cargo, comes, (l.at[0] - l.at[1]).Length(), PayOf(*this->economy), double(l.vehicles.size()), metres, double(AtFirst(*this->economy, rv::ItemOf(this->economy->companies, r.company).cash)) - 600.0 * K, l.rail); // From its own money, with something left: a loan for what runs already would only make it poorer.
		if (best == l.rail) return false;
		l.rail = best;
	}
	size_t home = 0;
	for (uint32_t id : l.vehicles) { const Unit &u = *this->UnitOf(r, l.kind, id); if (u.state == TrainState::InDepot && u.stopped) home++; else if (u.state == TrainState::InDepot) this->Tell(r, l.kind, RunTrain{id, false}); else if (!u.to_depot || !u.stay) this->Tell(r, l.kind, SendToDepot{id, true}); } // One that is about to leave stays, or it would drive to the other end and back first.
	if (home < l.vehicles.size()) return true;
	const rv::Rail was = this->net->GetEdge(track[0])->rail;
	/* First sold, because trains that stand in the depot could never leave it on a beam, and then the track may not change. */
	const std::vector<uint32_t> old = std::exchange(l.vehicles, {});
	for (uint32_t id : old) this->Act(r, TrainCommand{SellCars{id, 0, 0}});
	if (!this->Relay(r, l, l.rail)) l.rail = was;
	for (size_t i = 0; i < old.size(); i++) this->BuyFor(r, l);
	return true;
}

/** Looks after one of its lines: more vehicles where many wait, better models, and an end to what loses money. */
void World::LookAfter(Rival &r, RivalLine &l)
{
	const int32_t day = this->economy->clock.day;
	const bool rail = l.kind == RivalLine::Kind::Train;
	const bool ship = l.kind == RivalLine::Kind::Ship, air = l.kind == RivalLine::Kind::Air;
	auto unit = [&](uint32_t id) { return this->UnitOf(r, l.kind, id); };
	std::erase_if(l.vehicles, [&](uint32_t id) { return !unit(id); });
	if (l.closing) {
		if (l.vehicles.empty()) return;
		std::vector<uint32_t> home;
		bool lost = true; // All that are left can't come home any more, because somebody took a road away.
		for (uint32_t id : l.vehicles) { const Unit &u = *unit(id); if (u.state == TrainState::InDepot && u.stopped) home.push_back(id); lost &= u.state != TrainState::InDepot && u.trouble == Unit::Trouble::NoWay && int64_t(this->tick) - u.trouble_since > World::MONTH * 2; }
		for (uint32_t id : home) {
			if (rail) this->Act(r, TrainCommand{SellCars{id, 0, 0}});
			else if (ship) this->Act(r, ShipCommand{SellShip{id}});
			else if (air) this->Act(r, PlaneCommand{SellPlane{id}});
			else this->Act(r, TrafficCommand{SellRoad{id}});
		}
		std::erase_if(l.vehicles, [&](uint32_t id) { return !unit(id); });
		if (l.vehicles.empty()) return;
		if (lost && !rail && !ship && !air && l.kind != RivalLine::Kind::Tram) { // A depot where the first one drives.
			const Vec2 p = this->traffic->HeadOf(rv::ItemOf(this->traffic->vehicles, l.vehicles[0])).XY();
			Vec2 at;
			if (const Result done = this->NearRoad(r, p, 0, 1000, uint32_t(day / 28) % 5, true, at); done.ok) {
				if (l.yard && std::none_of(r.lines.begin(), r.lines.end(), [&](const RivalLine &o) { return &o != &l && o.yard == l.yard; })) this->Act(r, Remove{Mm(l.shed.x), Mm(l.shed.y)});
				l.yard = done.id; l.shed = at;
			}
		}
		for (uint32_t id : l.vehicles) if (const Unit *v = unit(id); v && !(v->to_depot && v->stay) && v->state != TrainState::InDepot) this->Tell(r, l.kind, SendToDepot{id, true});
		else if (v && v->state == TrainState::InDepot && !v->stopped) this->Tell(r, l.kind, RunTrain{id, false});
		return;
	}
	auto close = [&] { l.closing = true; r.avoid[KeyOf(l)] = day + 6 * YEAR; };
	if (!this->stations->all.contains(l.stops[0]) || !this->stations->all.contains(l.stops[1])) { close(); return; }
	/* A mine that is gone, or a works that nobody needs any more. */
	for (const Party &p : {l.from, l.to}) if (p.type == Party::Type::Industry && !this->economy->industries.contains(p.id)) { close(); return; }
	if (l.vehicles.empty()) { if (!this->BuyFor(r, l) && day - l.bought > YEAR) close(); return; }
	int64_t won = 0, room = 0, paid_in = 0; // And what it won in the prices of the first year, as the models have them.
	const int64_t cash = AtFirst(*this->economy, rv::ItemOf(this->economy->companies, r.company).cash);
	int stuck = 0, whole = 0;
	bool lost = true; // A ship is often paid once in one or two years, so only its two years together count.
	bool brings = false; // A ship or a train on its way with cargo: its money comes at the end of a long journey, so the line is not judged before.
	for (uint32_t id : l.vehicles) {
		const Unit &u = *unit(id);
		won += u.earned - u.cost + u.earned_before - u.cost_before;
		whole += u.whole_year;
		lost &= !ship || u.losing;
		paid_in += u.earned + u.earned_before;
		stuck += u.trouble == Unit::Trouble::NoWay && int64_t(this->tick) - u.trouble_since > World::MONTH * 3;
		int64_t has = 0;
		for (const Hold &h : u.holds) { room += h.room; has += h.load.Amount(); }
		brings |= (ship || rail) && has > 0 && u.state == TrainState::Driving;
	}
	if (stuck > 0 && stuck == int(l.vehicles.size())) { close(); return; }
	if (rail && this->Renews(r, l)) return;
	if (day - l.begun > 2 * YEAR && whole == int(l.vehicles.size()) && paid_in == 0 && lost && (!brings || day - l.begun > 3 * YEAR)) { close(); return; } // Nothing at all in two years, and a ship not in the year before either: from a far rig it is paid once in three. A ship that is under way after three brings its load to a works that is full, and back again.
	/* All are worn out, and nothing that is sold now can use these places: an airfield that is too short, water that is too shallow. It begins again with larger ones. */
	if (ship || air) {
		bool worn = true;
		for (uint32_t id : l.vehicles) {
			if (ship) { const Ship &v = *static_cast<const Ship *>(unit(id)); worn &= day - v.built > (v.Model().life + 2) * YEAR && !ForSale(v.Model(), *this->economy); }
			else { const Plane &v = *static_cast<const Plane *>(unit(id)); worn &= day - v.built > (v.Model().life + 2) * YEAR && !ForSale(v.Model(), *this->economy); }
		}
		if (worn && (ship ? this->ShipFor(l.cargo, l.size, l.at[0], l.at[1]) : BestPlane(*this->economy, l.size, (l.at[0] - l.at[1]).Length(), l.cargo, 1.02)) < 0) { close(); return; }
	}
	/* Those that were sent away below. */
	size_t left = l.vehicles.size();
	for (uint32_t id : l.vehicles) if (const Unit &u = *unit(id); left > 1 && u.state == TrainState::InDepot && u.stopped) {
		if (rail) this->Act(r, TrainCommand{SellCars{id, 0, 0}}); else if (ship) this->Act(r, ShipCommand{SellShip{id}}); else if (air) this->Act(r, PlaneCommand{SellPlane{id}}); else this->Act(r, TrafficCommand{SellRoad{id}});
		left--;
	}
	if (left < l.vehicles.size()) return;
	/* A large ship or a train at a small works would wait for years until it is full. After four months it goes with what it has. */
	if (l.cargo != Cargo::People && (ship || rail)) for (uint32_t id : l.vehicles) {
		const Unit &u = *unit(id);
		int64_t has = 0, fits = 0;
		for (const Hold &h : u.holds) { has += h.load.Amount(); fits += h.room; }
		if (u.state == TrainState::AtStation && u.order == 0 && !u.to_depot && has * 12 > fits && int64_t(this->tick) - u.caller.since > PATIENCE) { this->Tell(r, l.kind, SkipTo{id, 1}); return; }
	}
	/* Too many for what there is: one waits long for its load, and the others behind it. The first one goes, so that the road is free again. */
	const int64_t most_idle = rail || ship || air ? IDLE_LARGE : l.kind == RivalLine::Kind::Truck ? IDLE * 3 / 2 : IDLE; // A large truck needs longer until it is full.
	uint32_t first = 0;
	int idle = 0;
	std::vector<std::pair<int64_t, uint32_t>> behind; // How long each stands there.
	for (uint32_t id : l.vehicles) {
		const Unit &u = *unit(id);
		if (u.to_depot && u.stay) continue; // Maybe behind the next one that has to go.
		const bool here = u.state == TrainState::AtStation, loads = here && int64_t(this->tick) - u.caller.since > most_idle;
		if (here && u.order == 0 && (!first || u.caller.since < unit(first)->caller.since)) first = id;
		const RoadVehicle *v = rail || ship || air ? nullptr : static_cast<const RoadVehicle *>(&u);
		const int64_t stands = v && u.state == TrainState::Driving && v->waiting >= 0 ? int64_t(this->tick) - v->waiting : 0;
		idle += loads || stands > most_idle;
		if (u.order == 0 && stands > QUEUED) behind.push_back({-stands, id});
	}
	/* On a road two that stand behind it are too many already, however large the fleet is: they are in the way of everybody else. */
	if (first && l.vehicles.size() > 1 && ((idle * 2 >= int(l.vehicles.size()) && int64_t(this->tick) - unit(first)->caller.since > most_idle) || (behind.size() >= 2 && !BothWays(l.cargo)))) {
		int64_t has = 0, fits = 0;
		for (const Hold &h : unit(first)->holds) { has += h.load.Amount(); fits += h.room; }
		if (has * 2 > fits) this->Tell(r, l.kind, SkipTo{first, 1}); else this->Tell(r, l.kind, SendToDepot{first, true}); // What it waited for so long is still paid.
		/* One at a time, a long queue would eat up all that the line ever won. So a quarter of it goes too, from the front. */
		std::sort(behind.begin(), behind.end());
		if (!BothWays(l.cargo)) for (size_t i = 0; i < behind.size() / 4; i++) this->Tell(r, l.kind, SendToDepot{behind[i].second, true});
		return;
	}
	if (day - l.begun > 3 * YEAR && whole == int(l.vehicles.size()) && won < 0 && lost && (!brings || (rail && paid_in > 0))) { // Of a few trains one always brings something.
		if (!rail) { close(); return; }
		/* The track is most of the price of a railway. So first it tries with one train less, and gives that two years. */
		if (day - l.bought < 2 * YEAR) return;
		if (l.vehicles.size() == 1) { close(); return; }
		if (this->Tell(r, l.kind, SendToDepot{l.vehicles.back(), true}).ok) l.bought = day; // Not while it is in the depot for its service: then next month.
		return;
	}
	won = AtFirst(*this->economy, won);
	/* More vehicles, while each of them is busy. */
	const size_t most = rail ? 1 + std::size(LOOPS_AT) : ship || air ? 6 : l.kind == RivalLine::Kind::Truck ? 14 : l.cargo == Cargo::Mail ? 2 : l.kind == RivalLine::Kind::Tram ? 5 : 8; // More than two mail vans take little more and stand in the way of the buses.
	const int64_t each = std::max<int64_t>(1, room / int64_t(l.vehicles.size()));
	if (l.vehicles.size() >= most || day - l.bought < (r.skill == 2 ? 20 : r.skill == 1 ? 40 : 120)) return;
	int64_t waiting = 0;
	for (int i = 0; i < (BothWays(l.cargo) ? 2 : 1); i++) if (auto s = this->stations->all.find(this->stations->PartFor(l.stops[i], r.company)); s != this->stations->all.end()) for (const Packet &p : s->second.waiting.packets) if (p.kind == l.cargo) waiting += p.amount;
	int64_t price = 60 * K;
	if (ship) price = ShipModels()[static_cast<const Ship *>(unit(l.vehicles[0]))->model].price;
	else if (air) price = PlaneModels()[static_cast<const Plane *>(unit(l.vehicles[0]))->model].price;
	else if (const int m = rail ? -1 : BestRoad(l.cargo, *this->economy, l.kind == RivalLine::Kind::Tram); m >= 0) price = RoadModels()[size_t(m)].price;
	if (rail) {
		if (day - l.begun < YEAR || won <= 0) return;
		/* Another one when so much comes in each month that the trains of now cannot carry it, and it would earn its price. That many wait says nothing: at a busy station somebody always does. */
		int64_t comes = 0;
		for (int i = 0; i < (l.cargo == Cargo::People ? 2 : 1); i++) if (auto s = this->stations->all.find(this->stations->PartFor(l.stops[i], r.company)); s != this->stations->all.end()) if (auto k = s->second.rated.find(l.cargo); k != s->second.rated.end()) comes += k->second.in_month;
		const Trainful t(l.cargo, *this->economy, l.rail);
		const double metres = (l.at[0] - l.at[1]).Length(), have = double(l.vehicles.size());
		const Outlook now = OutlookOf(l.kind, l.cargo, double(comes), metres, t.room, t.kmh, t.running, PayOf(*this->economy), have), then = OutlookOf(l.kind, l.cargo, double(comes), metres, t.room, t.kmh, t.running, PayOf(*this->economy), have + 1);
		if (then.count <= now.count || then.profit - now.profit < (t.price + LOOP_PRICE) / 5) return;
		if (double(won) < t.price * have / 5) return; // And only where those of now are worth their price.
		/* What came in lately is no promise: a works that others supply stands still for months. So those of now must have won most of what that much cargo would bring. */
		if (double(won) < now.profit * std::min(YEAR + DateOf(day).day_of_year, day - l.begun) / double(YEAR) * 0.6) return;
		/* More trains on a track that is there already are the best use of borrowed money. */
		if (cash < 1000 * K) { if (AtFirst(*this->economy, this->FundsOf(r)) > 1300 * K) this->Act(r, EconomyCommand{Borrow{4 * tune::LOAN_STEP}}); return; }
		/* An older game can have a place where both tracks go both ways: only for two trains. */
		const size_t room_for = l.loops ? l.loops + 1 : l.loop == 1 ? 2 : 1;
		if (l.vehicles.size() < room_for) { this->BuyFor(r, l); return; }
		if (l.loop == 2 || (l.loop == 1 && !l.loops)) return;
		if (this->PassingLoop(r, l) && l.vehicles.size() < l.loops + 1) this->BuyFor(r, l);
		return;
	}
	if (waiting > each * 3 / 2 && !idle && behind.empty() && (won > price * int64_t(l.vehicles.size()) / (ship || air ? 9 : 5) || (day - l.begun < YEAR && l.vehicles.size() < l.wanted)) && cash > 150 * K) this->BuyFor(r, l);
}

/** Money, new models and the headquarters. */
void World::KeepHouse(Rival &r)
{
	const Company &me = rv::ItemOf(this->economy->companies, r.company);
	auto now = [&](int64_t cents) { return MulDiv(cents, this->economy->costs_index, 1000000); };
	if (me.loan > 0 && me.cash > (this->scripts.Of(r.company) ? me.loan / 3 : 0) + now(2500 * K)) this->Act(r, EconomyCommand{Repay{std::min(me.loan, (me.cash - now(2000 * K)) / tune::LOAN_STEP * tune::LOAN_STEP)}});
	if (me.cash < 0) this->Act(r, EconomyCommand{Borrow{(-me.cash / tune::LOAN_STEP + 2) * tune::LOAN_STEP}}); // Not everything that the bank gives.
	if (!me.head.built && !r.lines.empty() && me.cash > now(1500 * K)) {
		const Vec2 near = r.lines[0].at[0];
		for (int i = 0; i < 4; i++) {
			const double turn = r.random.Below(6283) / 1000.0;
			const double far = 60 + r.random.Below(220);
			if (this->Act(r, EconomyCommand{PlaceHead{Mm(near.x + Cos(turn) * far), Mm(near.y + Sin(turn) * far), int32_t(r.random.Below(360000))}}).ok) break;
		}
	}
	/* The best model on sale takes the place of an old vehicle, one by one as they grow old. What is not old stays, also when there is something better. */
	const auto better = [](uint16_t old, int now) { return now >= 0 && now != old; };
	const auto change = [](uint16_t old, int now) { return ReplaceModel{0, old, uint16_t(now), false, true, true}; };
	std::set<std::pair<uint16_t, Cargo>> have;
	for (auto &[id, v] : this->traffic->vehicles) if (v.company == r.company) have.insert({v.model, v.kind});
	for (auto [model, cargo] : have) if (const int now = BestRoad(cargo == NOTHING ? RoadModels()[model].load : cargo, *this->economy, RoadModels()[model].tram); better(model, now)) this->Act(r, TrafficCommand{change(model, now)});
	std::set<uint16_t> done;
	for (const RivalLine &l : r.lines) {
		const Unit *u = l.vehicles.empty() || l.closing ? nullptr : this->UnitOf(r, l.kind, l.vehicles[0]);
		if (u && l.kind == RivalLine::Kind::Ship) {
			const uint16_t old = static_cast<const Ship *>(u)->model;
			if (const int now = this->ShipFor(l.cargo, l.size, l.at[0], l.at[1]); better(old, now)) this->Act(r, ShipCommand{change(old, now)});
		} else if (u && l.kind == RivalLine::Kind::Air) {
			const uint16_t old = static_cast<const Plane *>(u)->model;
			if (const int now = BestPlane(*this->economy, l.size, (l.at[0] - l.at[1]).Length(), l.cargo, 1.02); better(old, now)) this->Act(r, PlaneCommand{change(old, now)});
		} else if (u && l.kind == RivalLine::Kind::Train) {
			const std::vector<uint16_t> best = BestTrain(l.cargo, *this->economy, l.rail);
			if (best.empty()) continue;
			for (const RailCar &c : static_cast<const RealTrain *>(u)->cars) if (const int now = TrainModels()[c.model].engine ? best.front() : best.back(); better(c.model, now) && done.insert(c.model).second) this->Act(r, TrainCommand{change(c.model, now)});
		}
	}
	/* Where its buses or aircraft have run for a year, letters wait too. A van or an aircraft takes them as a line of its own, with the same stops and depot. One new line each month. */
	if (!this->scripts.Of(r.company) && me.cash > now(150 * K)) for (const RivalLine &bus : r.lines) {
		const int32_t day = this->economy->clock.day;
		if (!MayBuild(this->economy->settings, bus.kind) || (bus.kind != RivalLine::Kind::Town && bus.kind != RivalLine::Kind::Coach && bus.kind != RivalLine::Kind::Air) || bus.cargo != Cargo::People || bus.closing || bus.vehicles.empty() || day - bus.begun < YEAR) continue;
		if (std::any_of(r.lines.begin(), r.lines.end(), [&](const RivalLine &o) { return o.cargo == Cargo::Mail && o.stops[0] == bus.stops[0] && o.stops[1] == bus.stops[1]; })) continue;
		RivalLine l = bus;
		l.cargo = Cargo::Mail; l.vehicles.clear(); l.wanted = 1; l.income = 0; l.begun = day;
		if (const auto a = r.avoid.find(KeyOf(l)); (a != r.avoid.end() && a->second > day) || !this->BuyFor(r, l)) continue;
		l.id = r.next_line++;
		r.lines.push_back(std::move(l));
		break;
	}
	this->TakeOver(r);
	this->Invest(r);
}

/** What a rich company doesn't need goes to the places that it serves: they send more, to everybody who stops there. That costs no time in each step, as hundreds of vehicles more would, and leaves places free for others. */
void World::Invest(Rival &r)
{
	constexpr uint32_t GIVES[3] = {10, 30, 100}; // How often, for each skill: in so many of a hundred months.
	const Economy &e = *this->economy;
	const Company &me = rv::ItemOf(e.companies, r.company);
	for (int64_t n = AtFirst(e, me.cash) / (40000 * K); n > 0 && !me.loan && !r.lines.empty(); n--) { // Twice what makes it rich, so that it stays that.
		if (r.random.Below(100) >= GIVES[r.skill]) continue;
		const RivalLine &l = r.lines[r.random.Below(uint32_t(r.lines.size()))];
		const auto from = e.industries.find(l.from.id), to = e.industries.find(l.to.id);
		if (l.to.type == Party::Type::Town) {
			if (!this->Act(r, TownCommand{AskTown{l.to.id, Favour::Statue}}).ok) if (auto t = this->towns->list.find(l.to.id); t != this->towns->list.end() && t->second.new_buildings_until <= e.clock.day) this->Act(r, TownCommand{AskTown{l.to.id, Favour::NewBuildings}});
		} else if (l.from.type == Party::Type::Industry && from != e.industries.end() && to != e.industries.end() && int(e.industries.size()) < e.Target() * 5 / 4) {
			/* A second one that sends the same, not far from where it is needed. */
			const Works kind = from->second.kind;
			const Vec2 middle = to->second.site->Middle();
			for (int tries = 0; tries < 6; tries++) {
				const double turn = r.random.Below(6283) / 1000.0, far = 900 + r.random.Below(2000);
				if (this->Act(r, EconomyCommand{FoundIndustry{kind, Mm(middle.x + Cos(turn) * far), Mm(middle.y + Sin(turn) * far)}}).ok) break;
			}
		}
	}
}

/** Buys another company of the computer that cannot go on, with its lines. Never one of a player. */
void World::TakeOver(Rival &r)
{
	using Stage = Rival::Stage;
	const Company &me = rv::ItemOf(this->economy->companies, r.company);
	for (auto &[id, o] : this->rivals.all) {
		auto c = this->economy->companies.find(id);
		if (id == r.company || c == this->economy->companies.end() || !c->second.for_sale || !c->second.computer) continue;
		/* Not while it builds or clears something, or the half of that would stay behind. */
		if (o.stage != Stage::Rests && o.stage != Stage::Looks && o.stage != Stage::Checks && o.stage != Stage::Saves) continue;
		const int64_t all = this->economy->PriceOf(id, *this) + std::max<int64_t>(-c->second.cash, 0);
		if (o.lines.empty() || me.cash < all + MulDiv(1000 * K, this->economy->costs_index, 1000000) + c->second.loan / 4) continue;
		const std::vector<RivalLine> lines = o.lines;
		if (!this->Act(r, EconomyCommand{BuyCompany{id}}).ok) continue;
		for (RivalLine l : lines) { l.id = r.next_line++; r.lines.push_back(std::move(l)); }
		this->rivals.all.erase(id);
		return;
	}
}

/** The middle of each track of a company that leads to no platform of it. */
std::vector<Vec2> World::LooseTrack(uint8_t company) const
{
	std::vector<uint8_t> seen(this->net->edges.size(), 0);
	std::vector<uint32_t> mine, look;
	for (const EdgePtr &e : this->net->edges) if (e && e->kind == Kind::Track && e->owner == company) { mine.push_back(e->id); if (HoldsStop(*this->stations->Plan(), e->id)) { seen[e->id] = 1; look.push_back(e->id); } }
	while (!look.empty()) {
		const Edge &e = *this->net->GetEdge(look.back());
		look.pop_back();
		for (uint32_t node : {e.a, e.b}) for (uint32_t id : this->net->GetNode(node)->edges) if (const Edge &o = *this->net->GetEdge(id); !seen[id] && o.kind == Kind::Track && o.owner == company) { seen[id] = 1; look.push_back(id); }
	}
	std::vector<Vec2> out;
	for (uint32_t id : mine) if (!seen[id]) { const Edge &e = *this->net->GetEdge(id); out.push_back(e.path.At(e.Length() / 2)); }
	return out;
}

void World::Think(Rival &r)
{
	using Stage = Rival::Stage;
	const int32_t day = this->economy->clock.day;
	const bool rail = r.plan.kind == RivalLine::Kind::Train, ship = r.plan.kind == RivalLine::Kind::Ship, air = r.plan.kind == RivalLine::Kind::Air;
	const bool whole = rail || ship || air; // Its places were planned to the metre.
	RivalLine &l = r.plan;
	r.next = int64_t(this->tick) + PACE[r.skill];
	/* To find the way for a railway can take a year. Its lines are looked after every month all the same, or its trains would stand in the depot for that long. Not while it plans a tram: a new depot for buses would get rails. After the last one 28 days are for the plan, or a company with many lines would never build again. */
	if ((r.stage == Stage::Looks || r.stage == Stage::Checks || r.stage == Stage::Saves) && l.kind != RivalLine::Kind::Tram) {
		if (r.turn < r.lines.size()) { RivalLine &line = r.lines[r.turn++]; if (r.turn == r.lines.size()) r.looked = day; this->LookAfter(r, line); return; }
		if (day - r.looked >= 28) { r.looked = day; r.turn = 0; this->KeepHouse(r); return; }
	}
	/* Half a line is worth nothing, so it waits for the money. */
	auto wait = [&](int64_t cost, uint32_t &times) {
		const Company &me = rv::ItemOf(this->economy->companies, r.company);
		const int64_t need = (cost - me.cash + tune::LOAN_STEP - 1) / tune::LOAN_STEP * tune::LOAN_STEP;
		this->Act(r, EconomyCommand{Borrow{std::min(need, (this->economy->MostLoan() - me.loan) / tune::LOAN_STEP * tune::LOAN_STEP)}});
		r.next += 300;
		if (++times > 30) this->GiveUp(r, YEAR);
	};
	switch (r.stage) {
		case Stage::Rests: {
			/* What a closed line leaves behind goes before anything new. Its last vehicle may have gone while the company planned. */
			if (const auto gone = std::find_if(r.lines.begin(), r.lines.end(), [](const RivalLine &o) { return o.closing && o.vehicles.empty(); }); gone != r.lines.end()) {
				if (Script *s = this->scripts.Of(r.company)) s->Happens(Event::Closed, {gone->id});
				r.turn -= gone - r.lines.begin() < int64_t(r.turn);
				r.plan = *gone; r.lines.erase(gone);
				r.stage = Stage::Tears; r.part = r.tries = 0;
				return;
			}
			/* Its lines first, one each time, and all of them about once a month. */
			if (r.turn < r.lines.size()) { this->LookAfter(r, r.lines[r.turn++]); return; }
			/* After its lines always a look for a new one, also when the month is over by then. Else a company with many lines would never build again. */
			const bool first = r.turn == r.lines.size();
			if (first) r.turn++;
			else if (day - r.looked >= 28) { r.looked = day; r.turn = 0; this->KeepHouse(r); return; }
			if (Script *s = this->scripts.Of(r.company); s && !s->off && s->Hears(Event::Think)) {
				std::vector<RivalIdea> ideas;
				if (r.lines.size() < 100) this->LetHear(*s, &r, Event::Think, {}, ideas);
				if (r.stage == Stage::Rests) r.next += 400;
				return;
			}
			if (size_t(std::count_if(r.lines.begin(), r.lines.end(), [](const RivalLine &o) { return o.cargo != Cargo::Mail; })) >= LINES[r.skill] || AtFirst(*this->economy, this->FundsOf(r)) < 1200 * K) { r.part = 0; r.next += 400; return; }
			if (!this->FindIdea(r)) { r.next = int64_t(this->tick) + (r.part ? 1 : PACE[r.skill] + 400); return; }
			r.stage = Stage::Looks;
			r.joined = false;
			return;
		}
		case Stage::Looks:
			if (rail && !r.joined) {
				/* One end first, and the other end with the way between them the next time: together that is too long a step. */
				double z = 0, slope = 0;
				if (this->FirstEnd(r, z, slope)) { r.joined = true; r.end = {z, slope}; return; }
				r.tries += r.tries == 0 ? 100 : WAYS - 1; // At first: there is no place at all.
			} else {
				if (!rail && !ship) r.part = 0;
				if (this->Prepare(r)) { r.stage = Stage::Checks; r.part = 0; r.joined = false; return; }
				if (r.part) { r.next = int64_t(this->tick) + 1; return; } // It goes on at once.
				r.joined = false;
			}
			if (++r.tries < (rail ? 5 * WAYS : !air ? 5u : 3 * FieldTries(r))) return;
			this->GiveUp(r, air && r.lines.empty() ? YEAR / 3 : 2 * YEAR); // It looks again, and better, when it has something to live from.
			return;
		case Stage::Checks: {
			/* Something doesn't fit: the next way, or for a railway other platforms. */
			auto other = [&](bool places) {
				r.stage = Stage::Looks; r.part = 0;
				if (rail && places) r.tries += WAYS - 1 - r.tries % WAYS;
				if (++r.tries >= (rail ? 5 * WAYS : 5u)) { this->GiveUp(r, 2 * YEAR); return; }
				if (rail && r.tries % WAYS) { r.joined = true; r.part = WAY; }
			};
			/* A road without a level place for a stop beside the works is lost money. */
			auto stops = [&](const Network &roads, int n) {
				const Party &end = n ? l.to : l.from;
				if (l.kind != RivalLine::Kind::Truck || end.type != Party::Type::Industry) return true;
				const auto i = this->economy->industries.find(end.id);
				return i != this->economy->industries.end() && !this->SpotsOnRoad(roads, r, l.at[n], 0, 190, false, &i->second).empty();
			};
			if (r.drafts.empty() && (!stops(*this->net, 0) || !stops(*this->net, 1))) { other(false); return; }
			if (r.part < r.drafts.size()) {
				/* On top of the part before it, as it will be built. */
				const auto around = this->LookAround({std::shared_ptr<void>(), this->woods.get()}, r.company);
				Draft &d = r.drafts[r.part];
				Plan last;
				NetworkPtr base = this->net;
				if (rail) for (int n = 0; n < 2; n++) if (n == 0 ? r.part == 0 : r.part + 1 == r.drafts.size()) {
					const Vec2 most = this->land.Reach();
					const StationPlan there = PlanStation({&this->land, *base, *this->houses, this->spots, this->map.get(), &this->towns->buildings, this->stations->Plan().get()}, this->stations->Plan(), r.company, this->PlatformDraft(l.at[n], r.ways[n]), {-most.x, -most.y, most.x, most.y}, around.get());
					if (!there.ok || !there.after) { other(true); return; }
					base = there.after;
					/* The track to the depot as well. */
					if (n == 0) if (!HoldsDepot(MakePlan(this->land, *base, *this->houses, this->SpurDraft(*base, l.at[0], r.ways[0]), around.get()))) { other(true); return; }
				}
				if (r.part > 0) {
					last = MakePlan(this->land, *base, *this->houses, r.drafts[r.part - 1], around.get());
					if (last.ok) { d.ax = Mm(last.line.back().x); d.ay = Mm(last.line.back().y); }
				}
				const Plan plan = MakePlan(this->land, last.ok ? *last.after : *base, *this->houses, d, around.get());
				if (plan.ok && !this->ShipsCutOff(*plan.after).empty()) { other(false); return; } // Its own ferries count too.
				if (!plan.ok || (r.part == 0 && !stops(*plan.after, 0)) || (r.part + 1 == r.drafts.size() && !stops(*plan.after, 1))) { other(false); return; }
				r.price += plan.cost;
				/* The next piece goes on in this direction, as it will when this one is built. Otherwise it is checked with another bend. */
				if (++r.part < r.drafts.size()) {
					Draft &next = r.drafts[r.part];
					const Vec2 end = plan.line.back().XY(), on = end + (end - plan.line[plan.line.size() - 2].XY()).Unit() * 100;
					next.has_dir = true; next.dx = Mm(on.x); next.dy = Mm(on.y);
				}
				return;
			}
			/* First see that a shipyard fits, one part of the shore each time: two docks without one are lost money. */
			if (ship && !l.yard && r.part < 8) {
				Vec2 yard;
				if (this->YardFor(r, l, r.part, yard, true).ok) r.part = 8;
				else if (++r.part == 8) { this->GiveUp(r, 2 * YEAR); return; }
				return;
			}
			if (rail) r.price += int64_t(Trainful(l.cargo, *this->economy, l.rail).price + (l.at[0] - l.at[1]).Length() * LONGER * DearerMetre(l.rail));
			else if (ship) { r.price += (!l.stops[0] + !l.stops[1]) * DockOf(DOCK).price + (l.yard ? 0 : 400 * K); if (const int m = this->ShipFor(l.cargo, l.size, l.at[0], l.at[1]); m >= 0) r.price += ShipModels()[size_t(m)].price * std::clamp<uint32_t>(l.wanted / 2, 1, 2); }
			else if (air) { r.price += FieldOf(l.size).price * (!l.stops[0] + !l.stops[1]) * 5 / 4; if (const int m = BestPlane(*this->economy, l.size, (l.at[0] - l.at[1]).Length(), l.cargo, 1.02); m >= 0) r.price += PlaneModels()[size_t(m)].price * std::clamp<uint32_t>(l.wanted / 2, 1, 2); }
			else if (const int m = BestRoad(l.cargo, *this->economy, l.kind == RivalLine::Kind::Tram); m >= 0) r.price += RoadModels()[size_t(m)].price * std::clamp<uint32_t>(l.wanted / 2, 2, 4);
			r.price += r.price / 8 + (rail ? 380 : 150) * K; // Stops and a depot. And banks are a little dearer when one part follows the other.
			r.part = 0;
			/* The best places for its stops are often nearer to each other than it thought. */
			if (l.kind == RivalLine::Kind::Town) if (const int m = BestRoad(l.cargo, *this->economy); m >= 0) {
				const RoadModel &bus = RoadModels()[size_t(m)];
				const double people = this->towns->list.contains(l.from.id) ? TownRiders(rv::ItemOf(this->towns->list, l.from.id)) : 0;
				const Outlook real = OutlookOf(l.kind, l.cargo, people, (l.at[0] - l.at[1]).Length(), RoomFor(bus, l.cargo), bus.kmh, double(bus.running), PayOf(*this->economy));
				l.income = std::min(l.income, int64_t(std::max(real.profit, 0.0)));
			}
			/* Not when it would hardly ever earn that back. A little more for a works that is full, where another line of its own brings something in vain. */
			bool rescue = false;
			if (auto i = this->economy->industries.find(l.from.id); l.from.type == Party::Type::Industry && i != this->economy->industries.end() && i->second.state == WorkState::Full) for (const RivalLine &o : r.lines) rescue |= o.to == l.from && !o.closing;
			if (r.price > AtFirst(*this->economy, this->FundsOf(r)) * 9 / 10 || r.price > std::max(rail ? this->RailWorth(r, l) : 0, l.income * (rescue ? 20 : ship || air ? 16 : 7) * (RichOf(*this->economy, rv::ItemOf(this->economy->companies, r.company)) ? 2 : 1))) {
				/* Another way or other platforms can make it much cheaper. */
				if (rail) { other(false); return; }
				this->GiveUp(r, 2 * YEAR);
				return;
			}
			r.tries = 0;
			r.price = MulDiv(r.price, this->economy->costs_index, 1000000); // In the money of today.
			r.stage = Stage::Saves;
			return;
		}
		case Stage::Saves: {
			const Company &me = rv::ItemOf(this->economy->companies, r.company);
			if (me.cash < r.price && !this->economy->settings[Setting::Unlimited] && !this->Creative()) {
				const int64_t need = (r.price - me.cash + tune::LOAN_STEP - 1) / tune::LOAN_STEP * tune::LOAN_STEP;
				if (!this->Act(r, EconomyCommand{Borrow{std::min(need, (this->economy->MostLoan() - me.loan) / tune::LOAN_STEP * tune::LOAN_STEP)}}).ok || me.cash < r.price) { if (++r.tries > 30) this->GiveUp(r, YEAR / 2); r.next += 300; return; }
			}
			/* While it waited, somebody else may have built there. */
			if (r.tries) { r.tries = 0; r.price = 0; r.stage = Stage::Checks; return; }
			r.joined = false;
			r.stage = whole || r.drafts.empty() ? Stage::First : Stage::Lays;
			return;
		}
		case Stage::First: case Stage::Second: {
			const int n = r.stage == Stage::Second;
			Result done;
			if (l.kind == RivalLine::Kind::Tram && n == 0) {
				const ChangeRoad rails = this->RailsFor(l)[r.tries];
				/* Where there are rails already, nothing changes, and that is fine. */
				const RoadChange plan = PlanRoadChange(*this->net, *this->houses, rails, this->LookAround({std::shared_ptr<void>(), this->woods.get()}, r.company).get());
				if (!this->Act(r, rails).ok && !plan.edges.empty()) { this->GiveUp(r, 3 * YEAR); return; }
				if (++r.tries < 2) return;
				r.tries = 0;
			}
			if (l.stops[n]) { r.stage = n == 0 ? Stage::Second : Stage::Shed; return; } // An oil rig has its own landing, and trams take over the stops of the buses.
			if (l.kind == RivalLine::Kind::Air && !this->ReadyLand(l.at[n], r.ways[n], FieldSize(l.size), 6)) { r.next = int64_t(this->tick) + 1; return; }
			if (whole) done = this->Act(r, BuildStation{this->EndDraft(l, l.at[n], r.ways[n])});
			else {
				Vec2 at = l.at[n];
				done = this->NearRoad(r, l.at[n], 0, l.kind == RivalLine::Kind::Truck ? 190 : 120, r.tries, false, at);
				if (done.ok) l.at[n] = at;
			}
			if (!done.ok) {
				int64_t cost = MulDiv(2 * tune::STOP_PRICE, this->economy->costs_index, 1000000);
				if (whole) {
					const Vec2 most = this->land.Reach();
					const StationPlan plan = PlanStation(this->Here(), this->stations->Plan(), r.company, this->EndDraft(l, l.at[n], r.ways[n]), {-most.x, -most.y, most.x, most.y}, this->LookAround({std::shared_ptr<void>(), this->woods.get()}, r.company).get());
					cost = plan.ok ? plan.cost : 0;
				}
				if (!this->economy->CannotPay(r.company, cost).empty()) { wait(cost, r.part); return; }
				if (whole || ++r.tries > 3) this->GiveUp(r, YEAR);
				return;
			}
			r.part = 0;
			l.stops[n] = done.id;
			if (n == 1 && l.cargo != Cargo::People) if (const Station &s = rv::ItemOf(this->stations->all, done.id); s.looked && !(s.accepts >> int(l.cargo) & 1)) { this->GiveUp(r, 3 * YEAR); return; }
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
			if (!done.ok) {
				const Plan plan = MakePlan(this->land, *this->net, *this->houses, d, this->LookAround({std::shared_ptr<void>(), this->woods.get()}, r.company).get());
				if (plan.ok && !this->economy->CannotPay(r.company, plan.cost).empty()) {
					wait(plan.cost, r.tries);
					return;
				}
				if (!r.joined || ++r.tries > 3 || !this->GoOnFrom(r)) this->GiveUp(r, YEAR);
				return;
			}
			for (const EdgePtr &e : this->net->edges) if (e && e->owner == r.company && IsNew(*before, *e)) l.track.push_back(e->path.At(e->Length() / 2));
			r.joined = true;
			r.end = done.end.XY();
			r.part++;
			r.tries = 0;
			return;
		}
		case Stage::Shed: {
			Result done;
			if (rail) {
				const Vec2 a = l.at[0] - r.ways[0] * (PLATFORM / 2), end = a - r.ways[0] * SPUR;
				if (r.part == 0) {
					done = this->Act(r, Build{this->SpurDraft(*this->net, a, r.ways[0])});
					if (done.ok) { l.track.push_back((a + end) * 0.5); r.end = done.end.XY(); r.part = 1; return; }
				} else {
					RailDraft d;
					d.tool = RailTool::Depot; d.ax = Mm(r.end.x); d.ay = Mm(r.end.y);
					done = this->Act(r, BuildRails{d});
					if (done.ok) for (auto &[id, depot] : this->railway->Plan()->depots) if ((depot.p.XY() - r.end).Length() < 12) { l.yard = id; l.shed = depot.p.XY() + depot.in * 8; }
				}
				if (!done.ok || !l.yard) { this->GiveUp(r, YEAR); return; }
			} else if (air) {
				for (auto &[id, slab] : this->stations->Plan()->slabs) if (slab.station == l.stops[0]) l.yard = id;
				if (!l.yard) { this->GiveUp(r, YEAR); return; }
			} else if (ship && l.yard) {
				done.ok = true; // That of another line.
			} else if (ship) {
				Vec2 at;
				done = this->YardFor(r, l, r.tries, at);
				if (!done.ok) { if (++r.tries > 7) this->GiveUp(r, YEAR); return; }
				l.yard = done.id; l.shed = at;
			} else {
				Vec2 at;
				done = this->NearRoad(r, l.at[0], 40, 1000, r.tries, true, at);
				if (!done.ok) { if (++r.tries > 8) this->GiveUp(r, YEAR); return; }
				l.yard = done.id; l.shed = at;
			}
			r.stage = Stage::Buys;
			r.part = r.tries = 0;
			return;
		}
		case Stage::Buys: {
			if (rail && !this->Relay(r, l, l.rail)) l.rail = rv::Rail::Plain;
			const uint32_t wanted = rail ? 1 : whole ? std::clamp<uint32_t>(l.wanted / 2, 1, 2) : std::clamp<uint32_t>(l.wanted / 2, 2, 4);
			if (this->BuyFor(r, l)) { if (++r.part < wanted) { r.next += 200; return; } }
			else if (r.part == 0) {
				/* So close to the first journey it rather waits for money. */
				this->Act(r, EconomyCommand{Borrow{2 * tune::LOAN_STEP}});
				r.next += 400;
				if (++r.tries > 40) this->GiveUp(r, YEAR);
				return;
			}
			l.id = r.next_line++;
			l.begun = day;
			if (!rail) l.track.clear(); // Roads are of use to everybody, so they stay.
			if (r.lines.empty()) { this->Act(r, TrafficCommand{Renewal{true, 500 * K}}); this->Act(r, TrainCommand{Renewal{true, 1000 * K}}); if (this->ships) this->Act(r, ShipCommand{Renewal{true, 1000 * K}}); if (this->planes) this->Act(r, PlaneCommand{Renewal{true, 2000 * K}}); }
			if (l.kind == RivalLine::Kind::Tram) for (RivalLine &bus : r.lines) if (bus.kind == RivalLine::Kind::Town && bus.cargo == Cargo::People && bus.stops[0] == l.stops[0] && bus.stops[1] == l.stops[1]) bus.closing = true;
			r.lines.push_back(l);
			if (Script *s = this->scripts.Of(r.company)) s->Happens(Event::Built, {l.id});
			l = {};
			r.drafts.clear();
			r.stage = Stage::Rests;
			r.part = 0;
			return;
		}
		case Stage::Tears: {
			/* Vehicles of a plan that failed halfway. */
			if (!l.vehicles.empty()) { l.closing = true; this->LookAfter(r, l); if (!l.vehicles.empty()) return; }
			if (rv::ItemOf(this->economy->companies, r.company).cash < 100 * K && this->FundsOf(r) < 1000000 * K) { this->Act(r, EconomyCommand{Borrow{tune::LOAN_STEP}}); if (++r.part < 40) { r.next += 400; return; } }
			auto away = [&](Vec2 p) { return this->Act(r, Remove{Mm(p.x), Mm(p.y)}).ok; };
			auto mine = [&](Vec2 p) { const Target t = FindTarget(*this->net, *this->houses, p, this->LookAround({std::shared_ptr<void>(), this->woods.get()}, r.company).get()); return !t.building && t.house < 0 && this->OwnerOf(t) == r.company; };
			/* After some tries it leaves something that cannot go, and does the rest. */
			auto later = [&] { if (++r.tries > 6) { r.tries = 0; return false; } r.next += 100; return true; };
			if (l.yard) {
				if (air || std::any_of(r.lines.begin(), r.lines.end(), [&](const RivalLine &o) { return o.kind == l.kind && o.yard == l.yard; })) { l.yard = 0; return; } // It goes with the airport, or another line needs it.
				const bool there = ship ? this->ships->Harbour()->yards.contains(l.yard) : rail ? this->railway->Plan()->depots.contains(l.yard) : this->traffic->Plan()->yards.contains(l.yard);
				if (there && !(mine(l.shed) && away(l.shed)) && later()) return;
				l.yard = 0;
				return;
			}
			for (uint32_t &stop : l.stops) if (stop) {
				/* Another line still needs it. */
				if (std::any_of(r.lines.begin(), r.lines.end(), [&](const RivalLine &o) { return o.stops[0] == stop || o.stops[1] == stop; })) { stop = 0; return; }
				/* One part after another. */
				const Layout &plan = *this->stations->Plan();
				if (auto o = plan.owners.find(stop); o == plan.owners.end() || o->second != r.company) { stop = 0; return; }
				Vec2 at;
				bool found = false;
				for (auto &[id, slab] : plan.slabs) if (!found && slab.station == stop) { at = slab.At(slab.Length() / 2).XY(); found = true; }
				for (auto &[id, berth] : plan.berths) if (!found && berth.station == stop && berth.side) { at = berth.line[berth.line.size() / 2]; found = true; }
				if (found && (away(at) || later())) return;
				stop = 0;
				return;
			}
			if (!l.track.empty()) { if (mine(l.track.back()) && !away(l.track.back()) && later()) return; l.track.pop_back(); r.tries = 0; return; }
			/* A depot that it had to leave, because a train of another line stood in it. Nobody needs it now. */
			if (rail) for (auto &[id, d] : this->railway->Plan()->depots) if (d.company == r.company && std::none_of(r.lines.begin(), r.lines.end(), [&](const RivalLine &o) { return o.kind == l.kind && o.yard == id; })) { if (away(d.p.XY())) return; break; } // Or after the next line.
			/* What lay below its platforms, and pieces that others were joined to: every track of its own from where no platform can be reached. */
			if (rail) if (const std::vector<Vec2> left = this->LooseTrack(r.company); !left.empty() && (away(left[r.tries % left.size()]) || later())) return;
			l = {};
			r.stage = Stage::Rests;
			r.tries = r.part = 0;
			return;
		}
		default: r.stage = Stage::Rests; return;
	}
}

/* ---------------------------------------------------------------- Written by a player: see script.h */

static const char *const KINDS[] = {"town", "coach", "truck", "train", "ship", "air", "tram"}; // As in RivalLine::Kind.
static_assert(std::size(KINDS) == size_t(RivalLine::Kind::COUNT));

bool World::AskedByRival(Rival &r, std::vector<RivalIdea> &ideas, Word word, const std::vector<Value> &given, Value &out, std::string &why)
{
	auto place = [](const Party &p) { return Value(NumberOf(p)); };
	auto number = [&](size_t i) { return given[i].one.number; };
	auto key = [](Cargo cargo) { return Value(Goods().from[size_t(Good::Cargo)][size_t(cargo)].key); };
	if (word >= Word::IdeaKind && word <= Word::Choose) {
		if (ideas.empty()) { why = "Ask for ideas() first. That works only in \"on think\"."; return false; }
		if (number(0) < 1 || number(0) > int64_t(ideas.size())) { why = "There is no idea " + std::to_string(number(0)) + "."; return false; }
		const RivalIdea &idea = ideas[size_t(number(0) - 1)];
		switch (word) {
			case Word::IdeaKind: out = Value(std::string(KINDS[size_t(idea.line.kind)])); return true;
			case Word::IdeaCargo: out = key(idea.line.cargo); return true;
			case Word::IdeaFrom: out = place(idea.line.from); return true;
			case Word::IdeaTo: out = place(idea.line.to); return true;
			case Word::IdeaLength: out = Value(int64_t(idea.metres)); return true;
			case Word::IdeaCost: out = Value(int64_t(idea.cost / 100)); return true;
			case Word::IdeaProfit: out = Value(int64_t(idea.profit / 100)); return true;
			default: break;
		}
		if (r.stage != Rival::Stage::Rests) { why = "It can choose only one thing each time."; return false; }
		r.plan = idea.line;
		r.drafts.clear();
		r.part = r.tries = 0;
		r.price = 0;
		r.stage = Rival::Stage::Looks; r.joined = false;
		return true;
	}
	if (word >= Word::LineKind && word <= Word::CloseLine) {
		auto found = std::find_if(r.lines.begin(), r.lines.end(), [&](const RivalLine &l) { return l.id == number(0) && !l.closing; });
		if (found == r.lines.end()) { why = "There is no line " + std::to_string(number(0)) + "."; return false; }
		RivalLine &l = *found;
		switch (word) {
			case Word::LineKind: out = Value(std::string(KINDS[size_t(l.kind)])); break;
			case Word::LineCargo: out = key(l.cargo); break;
			case Word::LineFrom: out = place(l.from); break;
			case Word::LineTo: out = place(l.to); break;
			case Word::LineVehicles: { int64_t n = 0; for (uint32_t id : l.vehicles) n += this->UnitOf(r, l.kind, id) != nullptr; out = Value(n); break; }
			case Word::LineProfit: { int64_t won = 0; for (uint32_t id : l.vehicles) if (const Unit *u = this->UnitOf(r, l.kind, id)) won += u->earned - u->cost + u->earned_before - u->cost_before; out = Value(won / 100); break; }
			case Word::BuyFor: {
				/* The same limits as for others: two trains on one track would wait for each other for ever. */
				const size_t most = l.kind == RivalLine::Kind::Train ? size_t(l.loops) + 1 : l.kind == RivalLine::Kind::Tram ? 5 : 14;
				out = Value(int64_t(l.vehicles.size() < most && this->BuyFor(r, l) != 0));
				break;
			}
			default: l.closing = true; r.avoid[KeyOf(l)] = this->economy->clock.day + YEAR; break;
		}
		return true;
	}
	switch (word) {
		case Word::Me: out = Value(int64_t(r.company)); return true;
		case Word::CallMe: out = Value(int64_t(this->Act(r, EconomyCommand{NameCompany{given[0].one.words, ""}}).ok)); return true;
		case Word::CanSpend: out = Value(this->FundsOf(r) / 100); return true;
		case Word::Borrow: case Word::Repay: {
			if (number(0) < 1 || number(0) > 1000000000) { why = "Choose an amount."; return false; }
			const int64_t steps = (number(0) * 100 + (word == Word::Borrow ? tune::LOAN_STEP - 1 : 0)) / tune::LOAN_STEP;
			out = Value(int64_t(steps > 0 && (word == Word::Borrow ? this->Act(r, EconomyCommand{Borrow{steps * tune::LOAN_STEP}}) : this->Act(r, EconomyCommand{Repay{steps * tune::LOAN_STEP}})).ok));
			return true;
		}
		case Word::Lines: { std::vector<Atom> all; for (const RivalLine &l : r.lines) if (!l.closing) all.push_back({false, int64_t(l.id), {}}); out = Value(std::move(all)); return true; }
		default: break;
	}
	/* Ideas. */
	int kind = -1;
	if (const std::string &k = given[0].one.words; !k.empty()) {
		for (size_t i = 0; i < std::size(KINDS); i++) if (k == KINDS[i]) kind = int(i);
		if (kind < 0) { why = "There is no kind \"" + k + "\"."; return false; }
	}
	int cargo = -1;
	if (const std::string &k = given[1].one.words; !k.empty()) if (cargo = Goods().Find(Good::Cargo, k); cargo < 0) { why = "There is no cargo \"" + k + "\"."; return false; }
	/* Looking around takes time, so only once each time that it thinks. The number of an idea is its place in the whole list. */
	if (ideas.empty()) {
		this->FindIdea(r, &ideas);
		std::stable_sort(ideas.begin(), ideas.end(), [](const RivalIdea &a, const RivalIdea &b) { return a.profit / a.cost > b.profit / b.cost; });
	}
	std::vector<Atom> numbers;
	for (size_t n = 0; n < ideas.size() && int64_t(numbers.size()) < std::clamp<int64_t>(number(4), 1, 200); n++) {
		const RivalLine &l = ideas[n].line;
		if ((kind >= 0 && int(l.kind) != kind) || (cargo >= 0 && int(l.cargo) != cargo)) continue;
		if ((number(2) && l.from != this->PlaceOf(number(2))) || (number(3) && l.to != this->PlaceOf(number(3)))) continue;
		numbers.push_back({false, int64_t(n) + 1, {}});
	}
	out = Value(std::move(numbers));
	return true;
}

/* ---------------------------------------------------------------- Who plays */

void World::StepRivals()
{
	Rivals &all = this->rivals;
	/* Who is in the middle of a search goes on in steps of its own. So the others need not wait for it, and there are never two long looks in one step. */
	auto searches = [](const Rival &r) { return r.stage == Rival::Stage::Looks && r.part > 0 && (r.plan.kind == RivalLine::Kind::Train || r.plan.kind == RivalLine::Kind::Ship); };
	/* To look after a line is little work, so that has steps of its own too. With many rivals, or many lines, there would be no time left to build. */
	auto waits = [&](const Rival &r) { const auto c = this->economy->companies.find(r.company); return c != this->economy->companies.end() && c->second.by_hand; };
	auto cares = [](const Rival &r) { return (r.stage == Rival::Stage::Rests || (r.stage >= Rival::Stage::Looks && r.stage <= Rival::Stage::Saves && r.plan.kind != RivalLine::Kind::Tram)) && r.turn < r.lines.size(); };
	auto next = [&](bool search) {
		Rival *one = nullptr;
		for (auto &[id, r] : all.all) if (searches(r) == search && !cares(r) && !waits(r) && r.next <= int64_t(this->tick) && (!one || r.next < one->next)) one = &r;
		return one;
	};
	if (this->tick % CARE == 4) {
		Rival *one = nullptr;
		for (auto &[id, r] : all.all) if (cares(r) && !waits(r) && r.next <= int64_t(this->tick) && (!one || r.next < one->next)) one = &r;
		if (one) if (auto c = this->economy->companies.find(one->company); c != this->economy->companies.end() && c->second.computer) this->Think(*one);
		return;
	}
	if (this->tick % TURN == 2) {
		if (Rival *one = next(true)) if (auto c = this->economy->companies.find(one->company); c != this->economy->companies.end() && c->second.computer) this->Think(*one); // Below it is noticed that somebody bought it.
		return;
	}
	if (this->tick % TURN != 7) return;
	const Settings &settings = this->economy->settings;
	std::erase_if(all.all, [&](const auto &one) { auto c = this->economy->companies.find(one.first); return c == this->economy->companies.end() || !c->second.computer; });
	for (auto &[id, s] : this->scripts.all) if (s.company && !all.all.contains(s.company)) { s.Restart(); s.company = 0; }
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
			for (size_t n = 0; n < have.size(); n++) if (!MayBuild(settings, Nature(n))) have[n] += 1000;
			const uint32_t first = all.random.Below(uint32_t(Nature::COUNT));
			r.nature = Nature(first);
			for (uint32_t k = 0; k < uint32_t(Nature::COUNT); k++) if (const Nature n = Nature((first + k) % uint32_t(Nature::COUNT)); have[size_t(n)] < have[size_t(r.nature)]) r.nature = n;
		}
		static const char *names[] = {" City Buses", " Coaches", " Haulage", " Railway", " Shipping", " Airways"};
		const std::string last = rv::Cut(c.manager, c.manager.rfind(' ') + 1);
		this->Act(r, EconomyCommand{NameCompany{last + names[size_t(r.nature)], ""}});
		all.all[id] = r;
		/* One that a player wrote, and that has no company yet. */
		for (auto &[n, s] : this->scripts.all) if (s.program->kind == ScriptKind::Rival && !s.company && !s.off) { s.Restart(); s.company = id; s.Happens(Event::Start); break; }
		break; // One each time, because the list of companies was used.
	}
	if (Rival *one = next(false)) { this->Think(*one); return; }
	/* Where ships can go takes long to work out on a big map. So that is done here, one size each time, before a company asks for it. It changes nothing in the game. */
	if (all.all.empty() || !this->ships) return;
	for (Cargo c : {Cargo::Coal, Cargo::People}) if (const std::vector<int> best = BestShips(c, *this->economy, DockOf(DOCK).depth); !best.empty()) {
		const ShipSize &size = ShipModels()[size_t(best[0])].size;
		if (this->ships->HasSea(size)) continue;
		this->ships->SeaFor(size);
		return;
	}
}

} // namespace rv
