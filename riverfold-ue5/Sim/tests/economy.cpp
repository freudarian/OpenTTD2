// Riverfold: checks of industries, cargo and money, with simple stations and trains that exist only here.
// rv_economy PART runs one part. The parts are in main().
#include "rv/economy.h"
#include "rv/traffic.h"
#include "rv/train.h"
#include "rv/tuning.h"
#include "rv/woods.h"
#include "rv/world.h"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <set>

using namespace rv;
static int failures = 0;
static void Check(bool ok, const std::string &what, double value = 0) { std::printf("%s  %s (%.4g)\n", ok ? "ok  " : "FAIL", what.c_str(), value); failures += !ok; }
static double Now() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
static void Serial(int count, const std::function<void(int)> &work) { for (int i = 0; i < count; i++) work(i); }
static constexpr int YEAR = 365 * tune::DAY_TICKS;
static constexpr uint32_t SEED = 20261226;

/** The land of the first region, with some more towns. */
static const World &Region() { static const World w(SEED, Serial); return w; }

struct Town : Outside {
	struct Station { uint32_t id; uint8_t company; int32_t x, y, rating; std::set<uint32_t> industries; Load waiting; };
	std::map<uint32_t, Station> stations;
	std::map<uint8_t, Facts> facts;
	std::vector<TownSpot> towns;
	std::vector<uint8_t> closed;
	uint32_t hungry = 0; ///< A town that cannot grow without food.
	std::vector<Cargo> Lacks(uint32_t town) const override { return town == hungry ? std::vector<Cargo>{Cargo::Food} : std::vector<Cargo>{}; }
	int changed = 0;
	std::shared_ptr<Woods> woods;
	int Fell(Vec2 p, double radius, int most) override { return woods ? woods->Fell(p, radius, most, true) : -1; }
	std::shared_ptr<const MapPlan> map; ///< In place of the first region.
	Network none;
	std::vector<House> no_houses;

	Town()
	{
		towns.push_back({1, "Riverbend", Region().town, 470, 1800});
		const char *names[] = {"Oakford", "Millhaven", "Stonewick", "Larkfield", "Eastmere", "Birchdale"};
		for (int i = 0; i < 6; i++) { double x = -8000 + 3600 * i; towns.push_back({uint32_t(i + 2), names[i], {x, Region().land.RiverY(x) + (i % 2 ? 900 : -900)}, 260, 700 + 300 * i}); }
	}
	Place Here() const override { if (map) return {nullptr, none, no_houses, towns, map.get()}; return {&Region().land, *Region().Net(), *Region().Houses(), towns}; }
	void Claims(const Party &from, Cargo, std::vector<Claim> &out) const override
	{
		for (auto &[id, s] : stations) if (from.type == Party::Type::Industry && s.industries.contains(from.id)) out.push_back({id, s.company, s.rating, s.x, s.y});
	}
	void Arrive(uint32_t station, Packet p) override { stations.at(station).waiting.Add(std::move(p)); }
	Facts FactsOf(uint8_t c) const override { auto f = facts.find(c); return f == facts.end() ? Facts{} : f->second; }
	void Closed(uint8_t c) override { closed.push_back(c); }
	void SiteChanged(const Party &) override { changed++; }
	Station &Add(uint32_t id, uint8_t company, const Industry &i, int32_t rating = 700) { return stations[id] = {id, company, i.site->x, i.site->y, rating, {i.id}, {}}; }
	Drop DropAt(uint32_t station) const { const Station &s = stations.at(station); Drop d; d.company = s.company; d.station = station; d.x = s.x; d.y = s.y; d.industries.assign(s.industries.begin(), s.industries.end()); return d; }
	int64_t Waiting(Cargo c) const { int64_t n = 0; for (auto &[id, s] : stations) n += s.waiting.Amount(c); return n; }
};

/** Puts an industry on any place, for tests that need two at a known distance. */
static uint32_t Put(Economy &e, Works kind, int32_t x, int32_t y)
{
	/* Straight into a save, because the game itself only has real places. */
	uint32_t id = e.industries.empty() ? 1 : e.industries.rbegin()->first + 1;
	Industry i;
	i.id = id; i.kind = kind; i.name = std::string(SpecOf(kind).name) + " " + std::to_string(id); i.state = WorkState::Waiting; i.opens = e.clock.day;
	auto site = std::make_shared<WorksSite>();
	site->id = id; site->kind = kind; site->x = x; site->y = y;
	i.site = site;
	e.industries.emplace(id, i);
	return id;
}
static Settings Quiet(int production = PRODUCTION_FROZEN) { Settings s; s[Setting::Production] = production; s[Setting::Subsidies] = 0; s[Setting::Industries] = 0; return s; }
static bool Balanced(const Economy &e, const Town &t, int64_t travelling[CARGOS])
{
	for (int c = 0; c < CARGOS; c++) {
		int64_t stores = 0;
		for (auto &[id, i] : e.industries) if (int s = SlotsOf(i.kind).Out(Cargo(c)); s >= 0) stores += i.out[s];
		if (e.made[c] != stores + t.Waiting(Cargo(c)) + (travelling ? travelling[c] : 0) + e.delivered[c] + e.lost[c]) return false;
	}
	return true;
}
static bool BooksAgree(const Economy &e)
{
	for (auto &[id, c] : e.companies) {
		int64_t money = c.years.front().start;
		for (const Year &y : c.years) {
			if (y.start != money) return false;
			money += y.Total();
			if (!y.detail.empty()) { std::array<int64_t, ROWS> rows{}; for (auto &[k, v] : y.detail) rows[int(k.row)] += v; if (rows != y.rows) return false; }
		}
		if (money != c.cash) return false;
	}
	return true;
}

static void TestCargo()
{
	/* Dates. */
	bool dates = true;
	for (int32_t d = DayOf(1850, 1, 1); d < DayOf(2150, 1, 1); d++) { Date a = DateOf(d); dates &= DayOf(a.year, a.month, a.day) == d; }
	Check(dates && TextOf(DateOf(DayOf(2000, 2, 29))) == "29 February 2000", "each day has its date");
	Check(DateOf(DayOf(2026, 12, 26)).day_of_year == 359, "day of the year");

	/* Dividing and joining. */
	Random r{5};
	Load a;
	int64_t amount = 0, credits = 0;
	for (int i = 0; i < 40; i++) {
		Packet p;
		p.kind = Cargo::Grain; p.amount = 1 + r.Below(90); p.from = {Party::Type::Industry, 1 + r.Below(3)}; p.left = 200 * r.Below(3); p.credits = {{uint8_t(1 + r.Below(2)), int64_t(r.Below(100000)) - 20000}};
		amount += p.amount; credits += p.Credited();
		a.Add(p);
	}
	std::vector<Load> loads{a};
	for (int i = 0; i < 2000; i++) {
		size_t from = r.Below(uint32_t(loads.size()));
		int32_t part = 1 + r.Below(60);
		Load b = loads[from].Take(Cargo::Grain, part);
		if (r.Below(2) && loads.size() < 20) loads.push_back(b); else { size_t to = r.Below(uint32_t(loads.size())); for (const Packet &p : b.packets) loads[to].Add(p); }
	}
	int64_t amount2 = 0, credits2 = 0;
	size_t most = 0;
	for (const Load &l : loads) { amount2 += l.Amount(); most = std::max(most, l.packets.size()); for (const Packet &p : l.packets) credits2 += p.Credited(); }
	Check(amount == amount2 && credits == credits2, "2,000 times divided and joined, nothing is lost", double(amount2));
	Check(most <= 18, "loads with the same past join again", double(most));

	/* Prices. Income for each second of a round trip, with 60 s at each station. */
	auto rate = [](Cargo c, double kmh, int metres) { double s = metres * 3.6 / kmh; return UnitPay(c, metres, int64_t(s * 20)) / (2 * s + 120); };
	auto best = [&](Cargo c, double kmh) { int at = 0; for (int m = 200; m <= 32000; m += 200) if (at == 0 || rate(c, kmh, m) > rate(c, kmh, at)) at = m; return at; };
	std::printf("best length: coal at 40, 60, 100, 160 km/h: %d %d %d %d m, passengers: %d %d %d %d m\n", best(Cargo::Coal, 40), best(Cargo::Coal, 60), best(Cargo::Coal, 100), best(Cargo::Coal, 160), best(Cargo::People, 40), best(Cargo::People, 60), best(Cargo::People, 100), best(Cargo::People, 160));
	Check(best(Cargo::People, 50) >= 2000 && best(Cargo::People, 50) <= 9000, "with an early train the best trips are some kilometres long", best(Cargo::People, 50));
	Check(best(Cargo::Coal, 45) >= 4000 && best(Cargo::Coal, 45) <= 20000, "coal bears a longer trip", best(Cargo::Coal, 45));
	Check(best(Cargo::People, 200) == 32000 && best(Cargo::Coal, 140) == 32000, "with a fast train the longest line is the best");
	bool falls = true, positive = true;
	for (int c = 0; c < CARGOS; c++) for (int m : {500, 5000, 32000}) {
		int64_t before = UnitPay(Cargo(c), m, 0);
		for (int64_t t = 0; t < 400000; t += 500) { int64_t now = UnitPay(Cargo(c), m, t); falls &= now <= before; positive &= now > 0; before = now; }
	}
	Check(falls && positive, "the price only falls with time, and never to nothing");
	Check(UnitPay(Cargo::Coal, 5000, 6000) >= UnitPay(Cargo::Coal, 5000, 9000) && UnitPay(Cargo::Coal, 0, 0) == 0, "a detour never earns more, and going nowhere earns nothing");
	Check(StreetFare(Cargo::People, 200) == 400 && StreetFare(Cargo::People, 500) == 800 && StreetFare(Cargo::People, 3000) == 3000 && StreetFare(Cargo::People, 0) == 0 && StreetFare(Cargo::Mail, 200) == 200, "people in a bus pay for twice the metres, up to 800, so stops close together are no trick");
	Check(rate(Cargo::Coal, 60, 400) < rate(Cargo::Coal, 60, 5000) / 2.5, "very short trips hardly pay", rate(Cargo::Coal, 60, 400) / rate(Cargo::Coal, 60, 5000));

	/* What counts is a full vehicle. Trucks of the toy world come in other years than elsewhere, so theirs count together. */
	double trucks = 0;
	for (int year : {1925, 1960, 2000}) {
		double truck[4] = {}, wagon[4] = {};
		for (int c : {0, 3}) {
			std::set<Cargo> kinds;
			for (int i = 0; i < WORKS; i++) if (LivesIn(Works(i), Climate(c))) for (Cargo k : SlotsOf(Works(i)).out) if (SpecOf(k).group == CargoGroup::Raw || SpecOf(k).group == CargoGroup::Product) kinds.insert(k);
			for (Cargo k : kinds) {
				double best = 0, longest = 0;
				for (const RoadModel &m : RoadModels()) if (!m.tram && OnSale(m, year, c)) best = std::max(best, double(RoomFor(m, k)) * SpecOf(k).price);
				for (const TrainModel &m : TrainModels()) if (!m.engine && OnSale(m, year, c)) longest = std::max(longest, double(RoomFor(m, k)) * SpecOf(k).price / m.length);
				truck[c] += best / double(kinds.size()); wagon[c] += longest / double(kinds.size());
			}
		}
		trucks += truck[3] / truck[0] / 3;
		Check(std::abs(wagon[3] / wagon[0] - 1) < 0.15, "a full wagon of " + std::to_string(year) + " earns the same in the toy world", wagon[3] / wagon[0]);
	}
	Check(std::abs(trucks - 1) < 0.15, "and a full truck too, over the years", trucks);

	{
		/* The first vehicle of a chain gets less, and the last one the rest. */
		int64_t first[2], last[2], total[2];
		for (int i = 0; i < 2; i++) {
			Town t;
			Settings s = Quiet();
			if (i) s[Setting::FirstShare] = 50;
			Economy e(3, s, {});
			const uint8_t me = uint8_t(e.Do(0, StartCompany{}, t).id);
			const uint32_t mine = Put(e, Works::CoalMine, 0, 0), power = Put(e, Works::PowerStation, 9000000, 0);
			Packet p = e.Make(Cargo::Coal, 100, {Party::Type::Industry, mine});
			e.Leave(p);
			e.clock.tick += 3000;
			first[i] = e.Transfer(me, Fleet::Trains, 5000000, 0, p);
			e.clock.tick += 3000;
			Drop d; d.company = me; d.x = 9000000; d.industries = {power};
			const Paid paid = e.Deliver(d, p);
			last[i] = paid.vehicle; total[i] = paid.total;
		}
		Check(first[0] > 0 && first[1] == first[0] / 2 && total[0] == total[1] && first[1] + last[1] == total[1], "with a smaller share for the first vehicle, the last one gets the rest", double(first[1]) / double(first[0]));
	}

	/* Two companies and three vehicles on one trip. */
	Town t;
	Economy e(3, Quiet(), {});
	uint8_t me = uint8_t(e.Do(0, StartCompany{}, t).id), other = uint8_t(e.Do(0, StartCompany{}, t).id);
	uint32_t mine = Put(e, Works::CoalMine, 0, 0), power = Put(e, Works::PowerStation, 9000000, 0);
	for (int slow = 0; slow < 2; slow++) {
		int64_t cash = e.companies.at(me).cash, cash2 = e.companies.at(other).cash;
		Packet p = e.Make(Cargo::Coal, 100, {Party::Type::Industry, mine});
		e.Leave(p);
		e.clock.tick += 3000;
		int64_t sum = e.Transfer(me, Fleet::Trains, 2000000, 1000000, p);
		e.clock.tick += 3000;
		sum += e.Transfer(other, Fleet::Trains, 5000000, 0, p);
		int64_t theirs = p.credits[1].cents;
		e.clock.tick += slow ? 60000 : 3000;
		Drop d; d.company = me; d.x = 9000000; d.industries = {power};
		Paid paid = e.Deliver(d, p);
		Check(paid.amount == 100 && sum + paid.vehicle == paid.total && paid.total == UnitPay(Cargo::Coal, 9000, slow ? 66000 : 9000) * 100, slow ? "after a slow end the shares still add up" : "all shares of a chain are exactly the payment", double(paid.vehicle));
		Check((e.companies.at(me).cash - cash) + (e.companies.at(other).cash - cash2) == paid.total && e.companies.at(me).cash >= cash, "both companies together get exactly this");
		Check(slow || e.companies.at(other).cash - cash2 == theirs, "the other company gets its share");
		if (slow) Check(paid.vehicle < 0, "a slow last vehicle shows a loss", double(paid.vehicle));
	}
	/* A short ride: only a bus gets the higher fare, or a railway of 200 m within a town would be the best line of the game. */
	int64_t ride[int(Fleet::COUNT)];
	for (int f = 0; f < int(Fleet::COUNT); f++) {
		Packet p = e.Make(Cargo::People, 10, {Party::Type::Town, 1});
		Drop d; d.company = me; d.fleet = Fleet(f); d.x = 300000; d.town = 2;
		ride[f] = e.Deliver(d, p).total;
	}
	Check(ride[0] == UnitPay(Cargo::People, 300, 0) * 10 && ride[int(Fleet::Road)] == UnitPay(Cargo::People, 600, 0) * 10 && ride[int(Fleet::Ships)] == ride[0], "only buses and trams get more for a short ride", double(ride[int(Fleet::Road)]) / double(ride[0]));
	Packet back = e.Make(Cargo::Coal, 5, {Party::Type::Industry, mine});
	Drop home; home.company = me; home.industries = {mine};
	Check(e.Deliver(home, back).amount == 0 && back.amount == 5, "nobody takes its own coal back: " + e.Deliver(home, back).why);
	std::vector<Works> chain = ChainOf(Works::Steelworks, Climate::Mild);
	Check(chain.size() == 6 && chain[0] == Works::CoalMine, "the chain of steel", double(chain.size()));
}

static void TestPlaces()
{
	/* Each chain has a beginning and an end. */
	for (int c = 0; c < 4; c++) for (int k = 0; k < WORKS; k++) if (LivesIn(Works(k), Climate(c))) {
		if (SpecOf(Works(k)).type != WorksClass::Producer && NeedsOf(Works(k), Climate(c)).empty()) Check(false, std::string("no supplies in climate ") + std::to_string(c) + " for the " + SpecOf(Works(k)).name);
		if (Works(k) == Works::Steelworks || Works(k) == Works::KiteWorks || Works(k) == Works::PlushWorks) Check(NeedsOf(Works(k), Climate(c)).size() == 2, "both supplies exist");
		for (Cargo out : SlotsOf(Works(k)).out) if (TakersOf(out, Climate(c)).empty() && !TownTakes(out)) Check(false, std::string("nobody takes ") + SpecOf(out).name + " in climate " + std::to_string(c));
	}
	for (int c = 0; c < 4; c++) {
		Settings s;
		s[Setting::Climate] = c;
		Town t;
		Economy e(7 + c, s, {});
		double start = Now();
		e.Populate(t);
		double ms = Now() - start;
		std::map<Works, int> have;
		size_t parts = 0, wanted = 0;
		int fields = 0, farms = 0;
		for (auto &[id, i] : e.industries) {
			have[i.kind]++;
			parts += i.site->parts.size();
			for (const PartSpec &p : SpecOf(i.kind).parts) wanted += p.count;
			if (SpecOf(i.kind).fields) { farms++; fields += int(FieldsOf(*i.site, t.Here()).size()); }
		}
		int kinds = 0;
		std::string missing;
		for (int k = 0; k < WORKS; k++) if (LivesIn(Works(k), Climate(c)) && Works(k) != Works::Bank && InTime(Works(k), 1925) /* Rigs come later, and need a sea. */) { kinds++; /* Only one town here has streets, so a bank does not always fit. */ if (!have.contains(Works(k))) missing += std::string(" ") + SpecOf(Works(k)).name + ","; }
		std::printf("climate %d: %zu industries in %.0f ms, %zu of %zu parts, %d fields at %d farms\n  ", c, e.industries.size(), ms, parts, wanted, fields, farms);
		for (auto &[k, n] : have) std::printf("%d %s, ", n, SpecOf(k).name);
		std::printf("\n");
		Check(missing.empty(), "every kind has a place" + missing, kinds);
		Check(e.industries.size() > 240, "the region is full", double(e.industries.size()));
		Check(parts * 100 > wanted * 90, "nearly all buildings fit on their sites", double(parts) / wanted);
		if (farms) Check(fields > farms * 6, "farms have fields", double(fields) / farms);
		bool pads = true;
		for (auto &[id, i] : e.industries) for (const Corridor &p : PadsOf(*i.site)) pads &= p.line.size() >= 2 && (p.line[1].XY() - p.line[0].XY()).Length() <= 2.001;
		Check(pads, "the ground under each building can be shaped");
		Town t2;
		Economy again(7 + c, s, {});
		again.Populate(t2);
		Check(again.Digest() == e.Digest(), "the same number gives the same industries");
	}
	for (double half : {1000.0, 2000.0, 4000.0}) {
		Town t;
		Economy e(11, Settings(), {-half, -half, half, half});
		e.Populate(t);
		int complete = 0;
		for (auto &[id, i] : e.industries) for (Cargo c : SlotsOf(i.kind).out) { bool taken = TownTakes(c); for (auto &[id2, j] : e.industries) taken |= SlotsOf(j.kind).In(c) >= 0; complete += taken; }
		Check(e.industries.size() >= 4 && complete >= 2, "a map of " + std::to_string(int(half / 500)) + " km has chains", double(e.industries.size()));
	}
	/* The land under the buildings, as the world will shape it. */
	{
		World w(SEED, Serial);
		Town t;
		Economy e(7, Settings(), {});
		e.Populate(t);
		double off = 0, steep = 0;
		std::vector<LandChange> log;
		int n = 0;
		for (auto &[id, i] : e.industries) { if (++n > 40) break; w.land.Shape(PadsOf(*i.site), Serial, log); }
		n = 0;
		for (auto &[id, i] : e.industries) {
			if (++n > 40) break;
			for (const WorksSite::Part &p : i.site->parts) for (double dx : {-0.4, 0.0, 0.4}) for (double dy : {-0.4, 0.0, 0.4}) {
				Vec2 q = p.p.XY() + Vec2{Cos(p.turn), Sin(p.turn)} * (p.width * dx) + Vec2{-Sin(p.turn), Cos(p.turn)} * (p.depth * dy);
				off = std::max(off, std::abs(w.land.Height(q.x, q.y) - p.p.z));
			}
			for (int y = -60; y <= 60; y += 2) for (int x = -60; x <= 60; x += 2) { int px = int(i.site->Middle().x) + x, py = int(i.site->Middle().y) + y; steep = std::max(steep, double(std::abs(w.land.Sample(px + 1, py) - w.land.Sample(px, py)))); }
		}
		Check(off < 0.6, "the land under each building is flat", off);
		Check(steep < 2.5, "without cliffs between them", steep);
	}
	/* New maps. */
	for (int size : {2, 4, 8, 16, 32}) for (int c = 0; c < (size == 8 ? 4 : 1); c++) {
		MapChoices choices;
		choices.seed = 40 + size + c; choices.width = choices.depth = size; choices.climate = Climate(c);
		Town t;
		t.map = MapPlan::Make(choices, Serial);
		t.towns = TownsOf(*t.map);
		Settings s;
		s[Setting::Climate] = c;
		Economy e(size + c, s, {-t.map->Half().x, -t.map->Half().y, t.map->Half().x, t.map->Half().y});
		double start = Now();
		e.Populate(t);
		int links = 0;
		std::map<Works, int> have;
		for (auto &[id, i] : e.industries) { have[i.kind]++; for (Cargo o : SlotsOf(i.kind).out) { bool taken = TownTakes(o); for (auto &[id2, j] : e.industries) taken |= SlotsOf(j.kind).In(o) >= 0; links += taken; } }
		std::printf("map of %d km, climate %d: %zu industries for %zu places in %.0f ms: ", size, c, e.industries.size(), t.map->Sites().size(), Now() - start);
		for (auto &[k, n] : have) std::printf("%d %s, ", n, SpecOf(k).name);
		std::printf("\n");
		std::string alone;
		for (int o = 0; o < CARGOS; o++) { bool made = false, taken = TownTakes(Cargo(o)); for (auto &[id, i] : e.industries) { made |= SlotsOf(i.kind).Out(Cargo(o)) >= 0; taken |= SlotsOf(i.kind).In(Cargo(o)) >= 0; } if (made && !taken) alone += std::string(" ") + SpecOf(Cargo(o)).name; }
		Check(alone.empty(), "somebody takes everything that is made" + alone);
		Check(e.industries.size() * 10 >= t.map->Sites().size() * 8 && links >= 2, "a new map has industries with chains", links);
	}
	{
		/* The first map teaches grain from the farm to the mill. */
		FirstMap first = TheRiverBend();
		Town t;
		t.map = MapPlan::Make(first.choices, Serial);
		t.towns = TownsOf(*t.map);
		Economy e(1, Settings(), {-16000, -16000, 16000, 16000});
		uint32_t farm = e.Begin(Works::Farm, first.farm, t), mill = e.Begin(Works::Mill, first.mill, t), port = e.Begin(Works::ExportPort, first.port, t);
		Check(farm && mill && port, "The River Bend has its farm, mill and port", farm * 100 + mill * 10 + port);
		e.Populate(t);
		if (farm && mill) Check((e.industries.at(farm).site->Middle() - first.farm).Length() < 200 && (e.industries.at(mill).site->Middle() - first.mill).Length() < 200, "close to where the map wants them: " + e.industries.at(farm).name + ", " + e.industries.at(mill).name);
	}
	{
		/* A lumber works in the south uses the real trees, and new trees keep it going. */
		MapChoices choices;
		choices.seed = 50; choices.climate = Climate::South;
		Town t;
		t.map = MapPlan::Make(choices, Serial);
		t.towns = TownsOf(*t.map);
		t.woods = std::make_shared<Woods>(t.map);
		Settings s = Quiet();
		s[Setting::Climate] = int(Climate::South); s[Setting::Industries] = 100;
		Economy e(10, s, {-4000, -4000, 4000, 4000});
		e.Populate(t);
		auto works = std::find_if(e.industries.begin(), e.industries.end(), [](const auto &i) { return i.second.kind == Works::LumberWorks; });
		Check(works != e.industries.end(), "a lumber works in the south");
		if (works != e.industries.end()) {
			const Industry &i = works->second;
			Vec2 p = i.site->Middle();
			t.stations[1] = {1, 1, 0, 0, 1000, {i.id}, {}};
			int before = t.woods->Count(p, tune::TREES_AROUND, true), made = 0;
			for (int n = 0; n < YEAR; n++) e.Step(t);
			for (const Industry::Month &m : i.past) made += m.made[0]; // There can be others, so not the sum of all.
			made += i.now.made[0];
			int after = t.woods->Count(p, tune::TREES_AROUND, true);
			Check(before - after == made * tune::TREES_EACH && made > 100, "it fells the trees around it", before - after);
			t.woods->Fell(p, 400);
			for (int n = 0; n < 5000; n++) e.Step(t);
			Check(i.state == WorkState::Waiting && e.StatusOf(i).find("no trees") != std::string::npos, e.StatusOf(i));
			t.woods->Plant(p, 300, TreeKind::Mix, 100, [](Vec2) { return true; });
			t.woods->month += Woods::GROWN + 1;
			for (int n = 0; n < 2000; n++) e.Step(t);
			Check(i.state == WorkState::Working, "after planting and waiting it works again");
		}
	}
	/* A company chooses a place. */
	Town t;
	Economy e(5, Settings(), {});
	uint8_t me = uint8_t(e.Do(0, StartCompany{}, t).id);
	auto refuse = [&](const char *name, Works kind, Vec2 p, const char *part) {
		uint64_t before = e.Digest();
		Answer a = e.Do(me, FoundIndustry{kind, int32_t(p.x * 1000), int32_t(p.y * 1000)}, t);
		Check(!a.ok && a.message.find(part) != std::string::npos && e.Digest() == before, std::string(name) + ": " + a.message);
	};
	Vec2 town = Region().town;
	refuse("a mine on flat land", Works::CoalMine, {900, Region().land.RiverY(900) - 150}, "too flat");
	refuse("a power station in the town", Works::PowerStation, town, "250 m");
	refuse("a mill in the river", Works::Mill, {900, Region().land.RiverY(900)}, "dry");
	refuse("a factory in the north", Works::PaperWorks, {900, 900}, "climate");
	refuse("outside the map", Works::Factory, {15990, 0}, "edge");
	/* Find a good place, without the money for it. */
	SitePlan plan;
	for (int n = 0; n < 4000 && !plan.ok; n++) { Vec2 p{-6000.0 + n * 37 % 12000, -6000.0 + n * 91 % 12000}; plan = e.Plan(Works::CoalMine, int32_t(p.x) * 1000, int32_t(p.y) * 1000, t.Here()); }
	refuse("without enough money", Works::CoalMine, plan.site.Middle(), "This costs $ 26,000,000");
	e.companies.at(me).Post(Row::Other, 50 * 100000000ll);
	int64_t cash = e.companies.at(me).cash;
	Answer a = e.Do(me, FoundIndustry{Works::CoalMine, plan.site.x, plan.site.y}, t);
	Check(a.ok && cash - e.companies.at(me).cash == plan.cost && a.cost == plan.cost, "a company pays for a mine: exactly the price of the plan", double(a.cost));
	const Industry &mine = e.industries.at(a.id);
	std::printf("  %s: %s\n", mine.name.c_str(), e.StatusOf(mine).c_str());
	for (int i = 0; i < 200 * tune::DAY_TICKS; i++) e.Step(t);
	Check(e.made[int(Cargo::Coal)] == 0 && mine.state == WorkState::Building, "nothing is made while it is built");
	for (int i = 0; i < 60 * tune::DAY_TICKS; i++) e.Step(t);
	Check(e.made[int(Cargo::Coal)] > 0 && mine.state == WorkState::Working, "then it opens", double(e.made[int(Cargo::Coal)]));
	int found = 0;
	for (int i = 0; i < 40; i++) { e.companies.at(me).Post(Row::Other, 7 * 100000000ll); found += e.Do(me, SearchIndustry{Works::CoalMine}, t).id != 0; }
	Check(found > 10 && found < 32, "some searches succeed", found);
	Check(BooksAgree(e), "the books agree");
}

static void TestWork()
{
	Town t;
	Settings real = Quiet();
	real[Setting::RealStocks] = 1;
	Economy e(1, real, {});
	uint8_t me = uint8_t(e.Do(0, StartCompany{}, t).id), rival = uint8_t(e.Do(0, StartCompany{}, t).id);
	uint32_t farm = Put(e, Works::Farm, 0, 0), mill = Put(e, Works::Mill, 4000000, 0), steel = Put(e, Works::Steelworks, 0, 5000000);
	auto run = [&](int days) { for (int i = 0; i < days * tune::DAY_TICKS; i++) e.Step(t); };
	run(400);
	const Industry &f = e.industries.at(farm), &m = e.industries.at(mill), &s = e.industries.at(steel);
	Check(f.state == WorkState::Resting && f.out[0] == MostOut(Works::Farm, 0) && e.LifeOf(f) == 0, "a farm without a station fills its store and rests: " + e.StatusOf(f));
	Check(m.state == WorkState::Waiting && e.StatusOf(m) == "Waits for grain.", e.StatusOf(m));
	t.Add(1, me, f, 800);
	t.stations[2] = {2, me, m.site->x, m.site->y, 700, {mill}, {}};
	run(60);
	Check(t.Waiting(Cargo::Grain) > 0 && e.LifeOf(f) > 20, "with a station it wakes up", e.LifeOf(f));
	run(400);
	Check(f.Carried(6) > 75 && f.Carried(6) <= 95, "the share that is carried follows the rating", f.Carried(6));

	/* Fill the mill to the brim. */
	Load train;
	e.PutInto(train, t.stations[1].waiting.Take(Cargo::Grain, 100000));
	std::string why;
	int32_t had = train.Amount(Cargo::Grain), given = 0;
	for (Packet &p : train.packets) { Paid paid = e.Deliver(t.DropAt(2), p); given += paid.amount; if (p.amount) why = paid.why; }
	std::erase_if(train.packets, [](const Packet &p) { return p.amount == 0; });
	Check(given == MostIn(Works::Mill, 0) && train.Amount() == had - given && why.find("full") != std::string::npos, "a full mill takes no more: " + why, given);
	run(20);
	Check(m.state == WorkState::Working && m.in[0] < given && e.made[int(Cargo::Food)] > 0, "the mill goes on without a train");
	run(200);
	Check(m.in[0] < 5 && e.StatusOf(m) == "Waits for grain.", "until its stock is used", m.in[0]);
	int64_t moving[CARGOS] = {};
	moving[int(Cargo::Grain)] = train.Amount(Cargo::Grain);
	Check(Balanced(e, t, moving), "all cargo is somewhere");
	for (Packet &p : train.packets) e.Lose(p);
	Check(Balanced(e, t, nullptr), "or counted as lost");

	/* Two things are needed. */
	Drop d; d.company = me; d.industries = {steel};
	Packet ore = e.Make(Cargo::IronOre, 60, {});
	e.Deliver(d, ore);
	run(4);
	Check(e.StatusOf(s) == "Has iron ore, waits for coal.", e.StatusOf(s));
	Packet coal = e.Make(Cargo::Coal, 60, {});
	e.Deliver(d, coal);
	run(30);
	Check(e.made[int(Cargo::Steel)] == 60 && s.in[SlotsOf(Works::Steelworks).In(Cargo::Coal)] == 20, "steel from both", double(e.made[int(Cargo::Steel)]));

	/* Two companies at one mine. */
	uint32_t mine = Put(e, Works::CoalMine, 9000000, 0);
	t.Add(11, me, e.industries.at(mine), 800);
	t.Add(12, rival, e.industries.at(mine), 200);
	run(700);
	double a = t.stations[11].waiting.Amount(Cargo::Coal), b = t.stations[12].waiting.Amount(Cargo::Coal);
	Check(a > 3 * b && b > a / 8, "the better station gets more, and the other one still something", b / (a + b));
	e.recession = 4;
	run(65);
	int half = e.industries.at(mine).past.back().could[0];
	Check(half > 40 && half < 62, "half in a recession", half);

	/* Two products of one works, and nobody wants the second one. */
	e.recession = 0;
	const uint32_t id = Put(e, Works::Refinery, 9000000, 9000000);
	Industry &r = e.industries.at(id);
	Drop oil; oil.company = me; oil.industries = {id};
	int64_t fuel = 0;
	auto month = [&](bool collected) {
		for (int day = 0; day < 30; day++) {
			Packet p = e.Make(Cargo::Oil, 14, {});
			e.Deliver(oil, p);
			e.Lose(p);
			run(1);
			if (collected) { fuel += r.out[0]; e.lost[int(Cargo::Fuel)] += r.out[0]; r.out[0] = 0; }
		}
	};
	for (int n = 0; n < 12; n++) month(true);
	const int64_t before = fuel;
	for (int n = 0; n < 6; n++) month(true);
	Check(r.out[1] == MostOut(Works::Refinery, 1) && fuel - before > 1000 && r.state == WorkState::Working, "a refinery goes on making fuel when nobody takes the chemicals: " + e.StatusOf(r), double(fuel - before));
	Check(e.StatusOf(r).find("chemicals") != std::string::npos, "and says what is lost");
	for (int n = 0; n < 6; n++) month(false);
	Check(r.state == WorkState::Full && r.out[0] == MostOut(Works::Refinery, 0), "when nobody takes the fuel either, it stands still: " + e.StatusOf(r));
	std::vector<std::string> told;
	for (const News &n : e.news) if (n.text.find("has hardly any room for more") != std::string::npos) told.push_back(n.text);
	const int slot = SlotsOf(Works::Refinery).In(Cargo::Oil), most = MostIn(Works::Refinery, slot);
	const int64_t brought = e.delivered[int(Cargo::Oil)], fueled = e.made[int(Cargo::Fuel)];
	for (int n = 0; n < 6; n++) month(false);
	const int64_t took = e.delivered[int(Cargo::Oil)] - brought;
	Check(took > 0 && took < 14 * 30 * 6 / 2 && e.made[int(Cargo::Fuel)] == fueled, "its oil slowly runs down, so ships still get rid of a part", double(took) / (14 * 30 * 6));
	run(720);
	Check(r.in[size_t(slot)] == most * 3 / 4, "but three quarters stay, for when it works again", double(r.in[size_t(slot)]) / most);
	told.clear();
	for (const News &n : e.news) if (n.text.find("has hardly any room for more") != std::string::npos) told.push_back(n.text);
	Check(told.size() == 1 && told[0].find("oil") != std::string::npos && told[0].find("fuel") != std::string::npos, "and who brings the oil hears it, once: " + (told.empty() ? "" : told[0]), double(told.size()));
	/* And a works that needs two things, and only one comes. */
	const uint32_t lone = Put(e, Works::Steelworks, 18000000, 18000000);
	Drop alone; alone.company = me; alone.industries = {lone};
	told.clear();
	for (int day = 0; day < 540; day++) {
		Packet p = e.Make(Cargo::IronOre, 10, {});
		e.Deliver(alone, p);
		e.Lose(p);
		run(1);
	}
	for (const News &n : e.news) if (n.text.find("because it waits for") != std::string::npos) told.push_back(n.text);
	Check(e.industries.at(lone).state == WorkState::Waiting && told.size() == 1 && told[0].find("iron ore") != std::string::npos && told[0].find("coal") != std::string::npos, "who brings only one of two things hears it, once: " + (told.empty() ? "" : told[0]), double(told.size()));
	Check(Balanced(e, t, nullptr), "and all of it is counted");
}

/** Without real stocks a works takes everything, and makes something of each supply by itself. */
static void TestOpen()
{
	Town t;
	Economy e(1, Quiet(), {});
	const uint8_t me = uint8_t(e.Do(0, StartCompany{}, t).id);
	const uint32_t steel = e.Insert(Works::Steelworks, 5000000, 0), power = e.Insert(Works::PowerStation, 0, 5000000), refinery = e.Insert(Works::Refinery, 9000000, 0), mine = e.Insert(Works::CoalMine, 0, 0);
	const Industry &s = e.industries.at(steel), &r = e.industries.at(refinery);
	auto run = [&](int days) { for (int i = 0; i < days * tune::DAY_TICKS; i++) e.Step(t); };
	auto bring = [&](uint32_t to, Cargo c, int32_t amount) { Drop d; d.company = me; d.x = 5000000; d.industries = {to}; Packet p = e.Make(c, amount, {}); const Paid paid = e.Deliver(d, p); return p.amount == 0 && paid.amount == amount && paid.total > 0; };
	run(4);
	Check(s.state == WorkState::Waiting && e.StatusOf(s) == "Nobody has brought anything lately. It takes iron ore and coal.", e.StatusOf(s));
	Check(bring(steel, Cargo::IronOre, 50000) && bring(steel, Cargo::IronOre, 50000), "it takes and pays far more than a store holds");
	run(4);
	Check(e.made[int(Cargo::Steel)] == 60000 && s.state == WorkState::Working && e.StatusOf(s) == "It works.", "steel from ore alone: " + e.StatusOf(s), double(e.made[int(Cargo::Steel)]));
	bring(steel, Cargo::Coal, 200); bring(steel, Cargo::IronOre, 300);
	run(4);
	Check(e.made[int(Cargo::Steel)] == 60300, "both together give what the recipe says", double(e.made[int(Cargo::Steel)]));
	bring(refinery, Cargo::Oil, 100);
	run(4);
	Check(e.made[int(Cargo::Fuel)] == 60 && e.made[int(Cargo::Chemicals)] == 30, "a refinery makes both of its products", double(e.made[int(Cargo::Fuel)]));
	/* What no station takes is gone, and stops nobody. */
	Check(e.lost[int(Cargo::Steel)] == 60300 && Balanced(e, t, nullptr), "steel that nobody collects is lost, and counted");
	t.Add(1, me, s, 600);
	const int64_t before = e.made[int(Cargo::Steel)];
	for (int n = 0; n < 200; n++) { bring(steel, Cargo::IronOre, 37); run(1); }
	Check(std::abs(double(t.Waiting(Cargo::Steel)) / double(e.made[int(Cargo::Steel)] - before) - 0.6) < 0.02 && s.Carried(3) > 55 && s.Carried(3) < 65, "a station gets its share by its rating", double(t.Waiting(Cargo::Steel)));
	Check(Balanced(e, t, nullptr) && bring(power, Cargo::Coal, 90000), "a power station takes everything too");
	run(tune::AWAKE_DAYS * 3);
	Check(s.state == WorkState::Waiting && e.LifeOf(s) == 0 && e.StatusOf(e.industries.at(mine)).find("full") == std::string::npos, "without supplies it falls silent, and a mine that rests is not full: " + e.StatusOf(e.industries.at(mine)));
	Check(std::none_of(e.news.begin(), e.news.end(), [](const News &n) { return n.text.find("room for more") != std::string::npos; }), "nobody hears that something is full");
	Economy again(9, Settings(), {});
	bring(steel, Cargo::Coal, 90000);
	Check(again.Restore(e.Save()) && again.Digest() == e.Digest(), "saved with more than a store holds");
	Check(!e.Do(0, ChangeSetting{Setting::RealStocks, 1}, t).ok, "a game keeps its choice");
}

static void TestGrowth()
{
	double served = 0, alone = 0;
	int better = 0, closed = 0, saved = 0, warned = 0, unfair = 0;
	constexpr int WORLDS = 60;
	for (int n = 0; n < WORLDS; n++) {
		Town t;
		Economy e(1000 + n, Quiet(PRODUCTION_SMOOTH), {});
		uint8_t me = uint8_t(e.Do(0, StartCompany{}, t).id);
		uint32_t a = Put(e, Works::CoalMine, 0, 0), b = Put(e, Works::CoalMine, 5000000, 0);
		t.Add(1, me, e.industries.at(a), 750);
		int day_warned = 0;
		for (int i = 0; i < 25 * YEAR; i++) {
			e.Step(t);
			if (!day_warned) for (const News &q : e.news) if (q.kind == NewsKind::IndustryWarning) { day_warned = e.clock.day; break; }
			if (i == 12 * YEAR || (i < 12 * YEAR && !e.industries.contains(b))) {
				int la = e.industries.at(a).level, lb = e.industries.contains(b) ? e.industries.at(b).level : 0;
				served += la; alone += lb; better += la > lb;
			}
			if (i % 5000 == 0) t.stations[1].waiting = {};
			if (!e.industries.contains(b)) break;
		}
		if (!e.industries.contains(b)) { closed++; warned += day_warned > 0 && e.clock.day - day_warned > 330; }
		saved += e.industries.contains(a);
		unfair += e.industries.contains(a) && e.industries.at(a).level < tune::SAFE_LEVEL;
	}
	std::printf("after 12 years: served %.0f%%, alone %.0f%%. After 25 years %d of %d lonely mines are closed\n", served / WORLDS / 10, alone / WORLDS / 10, closed, WORLDS);
	Check(better > WORLDS * 9 / 10, "the served mine does better in most games", better);
	Check(served / WORLDS > 1500 && alone / WORLDS < 700, "it grows, and the other one shrinks");
	Check(saved == WORLDS && unfair == 0, "a mine with good service never closes", saved);
	Check(closed > WORLDS / 6 && closed < WORLDS * 2 / 3 && warned == closed, "a lonely one closes, a year after a warning", warned);

	/* A whole region for 40 years: the total stays about the same. */
	Town t;
	Economy e(9, Settings(), {});
	e.Populate(t);
	size_t start = e.industries.size(), least = start, most = start;
	double begin = Now();
	int opened = 0;
	for (int i = 0; i < 40 * YEAR; i++) { size_t had = e.industries.rbegin()->first; e.Step(t); opened += e.industries.rbegin()->first != had; least = std::min(least, e.industries.size()); most = std::max(most, e.industries.size()); }
	std::printf("40 years with %zu industries in %.0f ms, %d opened, from %zu to %zu\n", start, Now() - begin, opened, least, most);
	Check(least > start * 80 / 100 && most <= start && opened > 20, "the number of industries stays about the same", double(least));
	Check(Balanced(e, t, nullptr), "all cargo is somewhere, also after closing");
}

static void TestCompany()
{
	Town t;
	Settings s = Quiet();
	Economy e(4, s, {});
	uint8_t me = uint8_t(e.Do(0, StartCompany{}, t).id);
	auto run = [&](int days) { for (int i = 0; i < days * tune::DAY_TICKS; i++) e.Step(t); };
	auto refuse = [&](const EconomyCommand &c, const char *part) { uint64_t before = e.Digest(); Answer a = e.Do(me, c, t); Check(!a.ok && a.message.find(part) != std::string::npos && e.Digest() == before, "refused: " + a.message); };
	const Company &c = e.companies.at(me);
	Check(c.cash == 9000 * 100000ll && c.loan == c.cash, "a company starts with borrowed money", double(c.cash));
	Check(e.Do(me, Borrow{}, t).ok && c.loan == e.MostLoan(), "as much as possible at once");
	refuse(Borrow{}, "as high as possible");
	refuse(Repay{123}, "steps");
	Check(e.Do(me, Repay{}, t).ok && c.loan == 0 && c.cash == 0, "and all back");
	refuse(Repay{}, "no loan");
	e.Do(me, Borrow{4 * tune::LOAN_STEP}, t);
	run(365);
	Check(c.years.size() == 2 && c.years[0].rows[int(Row::Interest)] == -12 * (4 * tune::LOAN_STEP * 350 / 120000), "a year of interest", double(c.years[0].rows[int(Row::Interest)]));
	Check(BooksAgree(e), "all rows together are the change in money");
	e.Settle(me, "Riverbend");
	Check(c.name == "Riverbend Transport", c.name);
	uint8_t two = uint8_t(e.Do(0, StartCompany{true}, t).id);
	Check(e.companies.at(two).colours[0] != c.colours[0], "rivals differ in colour");
	refuse(Paint{e.companies.at(two).colours[0], 3, Livery::COUNT, false}, "already has this colour");
	refuse(NameCompany{e.companies.at(two).name, ""}, "Another company");
	refuse(GiveMoney{two, 100}, "no money of your own");
	{
		/* Many gifts of a month are one line in the news. */
		Economy rich = e;
		rich.companies.at(me).cash = rich.companies.at(me).loan + 100000000;
		rich.settings[Setting::Gifts] = 0;
		Check(!rich.Do(me, GiveMoney{two, 100}, t).ok, "no gifts when the host forbids them");
		rich.settings[Setting::Gifts] = 1;
		const size_t had = rich.news.size();
		for (int i = 1; i <= 500; i++) rich.Do(me, GiveMoney{two, 100 * i}, t);
		Check(rich.news.size() == had + 1 && rich.news.back().number == 125250 && rich.news.back().text.find("125,250") != std::string::npos, rich.news.back().text, double(rich.news.size()) - double(had));
	}
	refuse(BuyCompany{two}, "not for sale");
	refuse(PlaceHead{int32_t(Region().town.x * 1000), int32_t(Region().town.y * 1000), 0}, "way");
	{
		Economy idle = e;
		for (int i = 0; i < YEAR; i++) idle.Step(t);
		std::string text;
		for (const News &n : idle.news) if (n.kind == NewsKind::YearEnds && n.company == me) text = n.text;
		Check(text.find("The largest cost: Interest") != std::string::npos && text.find("Pay back") != std::string::npos, "a year without work: " + text);
	}
	{
		/* A small line can live: its stops cost less in a year than a tenth of their price. When stops become cheaper to build, look at this again. */
		Economy small = e;
		t.facts[me].stations = 4;
		for (int i = 0; i < YEAR; i++) small.Step(t);
		int64_t paid = 0;
		for (const Year &b : small.companies.at(me).years) paid -= b.rows[int(Row::Stations)];
		Check(paid > 0 && paid <= 4 * tune::STOP_PRICE / 10, "the stops of a bus line cost a little in a year", double(paid));
		t.facts[me].stations = 0;
	}
	/* The headquarters. */
	Vec2 p{0, 0};
	for (int n = 0; n < 3000; n++) { p = {double(n * 53 % 3000), Region().town.y + n * 17 % 900}; if (e.PlanHead(me, int32_t(p.x * 1000), int32_t(p.y * 1000), t).ok) break; }
	Check(e.Do(me, PlaceHead{int32_t(p.x * 1000), int32_t(p.y * 1000), 0}, t).ok && c.head.size == 0, "a small office");
	t.facts[me] = {120, 110, 90, 30000000, 0, 90, 70, 9000000000, 60000, 5000, 0, 40, 0};
	e.companies.at(me).Post(Row::EarnTrains, 60 * 100000000ll);
	run(100);
	Check(c.head.size > 0 && c.quarters.back().rating > 400, "it grows with the performance", c.quarters.back().rating);
	{
		/* Its history: each step once, the highest that it passed, and nothing of it is in the book of another. */
		auto told = [&](const Economy &w, int32_t feat) { int n = 0; if (const auto h = w.history.find(me); h != w.history.end()) for (const News &i : h->second) n += i.kind == NewsKind::Milestone && i.number == feat; return n; };
		const int32_t hundred = int32_t(Feat::Vehicles) + 3;
		Check(told(e, int32_t(Feat::Headquarters)) == 1 && told(e, hundred) + told(e, hundred + 1) == 1, "the office and the vehicles are in its history", t.facts[me].vehicles);
		Economy on = e;
		const size_t had = on.history.at(me).size();
		on.Do(me, PlaceHead{int32_t(p.x * 1000) + 60000, int32_t(p.y * 1000), 0}, t);
		t.facts[me].vehicles = 5;
		for (int i = 0; i < 70 * tune::DAY_TICKS; i++) on.Step(t);
		t.facts[me].vehicles = 120;
		for (int i = 0; i < 70 * tune::DAY_TICKS; i++) on.Step(t);
		Check(told(on, int32_t(Feat::Headquarters)) == 1 && told(on, hundred) + told(on, hundred + 1) == 1 && on.history.at(me).size() >= had, "and come only once", double(on.history.at(me).size()));
		for (const auto &[id, h] : on.history) for (const News &n : h) Check(n.actor == id && ForBook(n), "each in its own book: " + n.text);
		for (int i = 0; i < 2000; i++) on.Tell(NewsKind::SubsidyWon, 0, me, {}, 0, 0, std::to_string(i), "", me);
		Check(on.history.at(me).size() <= 1500 && on.history.at(me).front().text == e.history.at(me).front().text && on.history.at(me).back().text == "1999", "a long book keeps its beginning and its end", double(on.history.at(me).size()));
	}
	int64_t cost = e.PlanHead(me, int32_t(p.x * 1000) + 60000, int32_t(p.y * 1000), t).cost;
	Check(cost > tune::HEAD_COST && cost < ValueOf(c, t.facts[me]) / 50, "moving costs a small part of the value", double(cost));
	Rating r = RatingOf(c, t.facts[me], 1000000);
	int32_t most = 0;
	for (const Rating::Line &l : r.parts) { most += l.most; std::printf("  %-45s %d of %d\n", l.name, l.points, l.most); }
	Check(most == 1000 && r.total < 700, "one thing alone does not give the maximum", r.total);
	/* The headquarters of a neighbour also stops an industry. */
	SitePlan plan = e.Plan(Works::Factory, c.head.x, c.head.y, t.Here());
	Check(!plan.ok, "an industry does not come through the office: " + plan.problem);

	/* Trouble. */
	Company &bad = e.companies.at(two);
	bad.Post(Row::Building, -bad.cash - 5000000);
	t.facts[two] = {6, 0, 6, -900000, 4, 3, 1, 300000000, 4000, 0, 0, 0, 0};
	e.Do(two, Borrow{}, t);
	bad.Post(Row::Building, -bad.cash - 5000000);
	run(32 * 9);
	std::vector<std::string> told;
	for (const News &n : e.news) if (n.kind == NewsKind::CompanyWarning) { told.push_back(n.text); std::printf("  %s: %s\n", TextOf(DateOf(n.day)).c_str(), n.text.c_str()); }
	Check(told.size() == 3 && !bad.for_sale, "three warnings", double(told.size()));
	Economy other = e;
	run(100);
	Check(e.companies.at(two).for_sale, "then it is for sale", double(e.PriceOf(two, t)));
	int64_t cash = c.cash, loan = c.loan, all = c.cash + e.companies.at(two).cash - e.PriceOf(two, t), loans = loan + e.companies.at(two).loan;
	Answer bought = e.Do(me, BuyCompany{two}, t);
	Check(bought.ok && c.cash == all && c.loan == loans && c.cash < cash && !e.companies.contains(two), "a rival buys it with its debts " + bought.message);
	Check(BooksAgree(e), "the books still agree");
	Town t2;
	for (int i = 0; i < 200 * tune::DAY_TICKS; i++) other.Step(t2);
	Check(!other.companies.contains(two) && t2.closed.size() == 1, "without a buyer it closes");

	/* Subsidies. */
	Town t3;
	Settings with = Quiet();
	with[Setting::Subsidies] = 1;
	Economy g(21, with, {});
	uint8_t first = uint8_t(g.Do(0, StartCompany{}, t3).id), second = uint8_t(g.Do(0, StartCompany{}, t3).id);
	uint32_t mine = Put(g, Works::CoalMine, 0, 0), power = Put(g, Works::PowerStation, 6000000, 0);
	const Subsidy *offer = nullptr;
	for (int i = 0; i < 20 * YEAR && !offer; i++) { g.Step(t3); for (auto &[id, q] : g.subsidies) if (q.kind == Cargo::Coal) offer = &q; }
	Check(offer && offer->from.id == mine && offer->to.id == power, "a subsidy is offered: " + (g.news.empty() ? std::string() : g.news.back().text));
	if (offer) Check(offer->want == Want::Works && g.WhyOf(*offer, t3.Here()).find("brings coal") != std::string::npos, "because the power station waits: " + g.WhyOf(*offer, t3.Here()));
	Check(offer && g.StatusOf(g.industries.at(power)) == "Nobody has brought anything lately. It takes coal.", "and says so itself: " + g.StatusOf(g.industries.at(power)));
	if (offer) {
		auto bring = [&](uint8_t company) { Packet q = g.Make(Cargo::Coal, 10, {Party::Type::Industry, mine}); Drop d; d.company = company; d.x = 6000000; d.industries = {power}; return g.Deliver(d, q); };
		int64_t usual = UnitPay(Cargo::Coal, 6000, 0) * 10;
		Check(bring(first).total == 3 * usual && offer->winner == first, "the first one wins three times the payment");
		Check(bring(second).total == usual && bring(first).total == 3 * usual, "the second one gets the normal payment");
		for (int i = 0; i < 400 * tune::DAY_TICKS; i++) g.Step(t3);
		Check(bring(first).total == usual, "after a year it is over");
		Check(BooksAgree(g), "subsidies are in the books");
	}

	/* The calendar can stand still while money goes on. */
	int32_t day = e.clock.calendar, money = e.clock.day;
	e.Do(me, ChangeSetting{Setting::DayLength, 0}, t);
	run(50);
	Check(e.clock.calendar == day && e.clock.day == money + 50, "a calendar that stands still");
	refuse(ChangeSetting{Setting::Climate, 2}, "before the game starts");
	Meter meter;
	int64_t sum = 0;
	for (int i = 0; i < YEAR; i++) sum += meter.Run(1234567, 1);
	Check(sum == 1234567, "small costs add up to the last cent", double(sum));

	/* A century of rising prices. */
	Settings rising = Quiet();
	rising[Setting::Inflation] = 1;
	Economy h(1, rising, {});
	Town t4;
	for (int i = 0; i < 110 * YEAR; i++) h.Step(t4);
	Check(h.costs_index > 9000000 && h.costs_index < 13000000 && h.pay_index < h.costs_index * 6 / 10, "costs rise faster than payments, until it ends", h.costs_index / 1e6);
	Check(h.news.size() == 1 && h.news[0].kind == NewsKind::PricesStop, "the news says when prices stop", double(h.news.size()));
}

/** One line of coal, 5 km, trains at 60 km/h that carry 180 tonnes: the sum in tuning.h. */
static void TestFirstLine()
{
	auto play = [&](int metres, int trains, double kmh, bool print) {
		Town t;
		Settings s = Quiet();
		Economy e(2, s, {});
		uint8_t me = uint8_t(e.Do(0, StartCompany{}, t).id);
		uint32_t mine = Put(e, Works::CoalMine, 0, 0), power = Put(e, Works::PowerStation, metres * 1000, 0);
		t.Add(1, me, e.industries.at(mine), 700);
		t.stations[2] = {2, me, metres * 1000, 0, 700, {power}, {}};
		t.facts[me].stations = 2;
		int64_t build = metres * int64_t(RulesOf(Kind::Track).price) * 11 / 10 + trains * 60000000ll + 2 * 15000000ll;
		if (print) std::printf("%d m costs %s\n", metres, MoneyText(build).c_str());
		e.Post(me, Row::Building, -build);
		struct Train { int at; bool full; Load load; };
		std::vector<Train> list(trains);
		int trip = int(metres * 72 / kmh), stop = 1200;
		for (int i = 0; i < trains; i++) list[i] = {(trip + stop) * 2 * i / trains, false, {}};
		std::vector<Meter> meters(trains);
		int paid_back = 0;
		for (int tick = 0; tick < 12 * YEAR && !paid_back; tick++) {
			e.Step(t);
			for (int i = 0; i < trains; i++) {
				Train &q = list[i];
				if (tick % 50 == 0) e.Post(me, Row::RunTrains, -meters[i].Run(8000000, 50), {Reason::Type::Vehicle, uint32_t(i + 1)});
				if (q.at-- > 0) continue;
				q.at = trip + stop;
				if (q.full) for (Packet &p : q.load.packets) { Drop d = t.DropAt(2); d.vehicle = {Reason::Type::Vehicle, uint32_t(i + 1)}; e.Deliver(d, p); }
				else { q.load = {}; e.PutInto(q.load, t.stations[1].waiting.Take(Cargo::Coal, 180)); }
				q.full = !q.full;
			}
			if (tick % YEAR == YEAR - 1) {
				if (print) std::printf("  year %d: income %s, profit %s, money %s, coal carried %d%%\n", tick / YEAR + 1, MoneyText(e.companies.at(me).years[e.companies.at(me).years.size() - 1].rows[int(Row::EarnTrains)]).c_str(), MoneyText(e.companies.at(me).years.back().Profit()).c_str(), MoneyText(e.companies.at(me).cash).c_str(), e.industries.at(mine).Carried(12));
				if (e.companies.at(me).cash > e.companies.at(me).loan) paid_back = tick / YEAR + 1;
			}
		}
		Check(BooksAgree(e), "the books of the line agree");
		return paid_back;
	};
	int good = play(5000, 3, 60, true);
	Check(good >= 2 && good <= 4, "a good first line pays back its loan in a few years", good);
	int silly = play(700, 3, 60, true);
	Check(silly == 0 || silly > good, "a very short one does worse", silly);
}

/** Many companies that do anything, with trains that bring anything anywhere. */
struct Chaos {
	Town t;
	Economy e;
	Random r;
	struct Train { Load load; uint32_t to; int at; };
	std::vector<Train> trains;
	int refused = 0, done = 0;
	bool exact = true, clean = true;

	Chaos(uint64_t seed) : e(seed, Hard(int(seed % 4)), {-12000, -12000, 12000, 12000}), r{seed * 7 + 1}
	{
		e.Populate(t);
		for (int i = 0; i < 4; i++) e.Do(0, StartCompany{i > 1}, t);
	}
	static Settings Hard(int climate) { Settings s(2); s[Setting::Climate] = climate; s[Setting::Production] = PRODUCTION_LIVELY; s[Setting::BuyHealthy] = 1; s[Setting::RealStocks] = climate % 2; return s; }
	void Tick()
	{
		e.Step(t);
		if (r.Below(400) == 0 && !e.industries.empty()) {
			/* A station at some industry, or gone again. */
			auto i = std::next(e.industries.begin(), r.Below(uint32_t(e.industries.size())));
			uint32_t id = 1 + r.Below(120);
			if (auto old = t.stations.find(id); old != t.stations.end()) for (Packet &p : old->second.waiting.packets) e.Lose(p);
			uint8_t owner = uint8_t(1 + r.Below(5));
			int32_t rating = int32_t(r.Below(1000));
			t.Add(id, owner, i->second, rating);
		}
		if (r.Below(60) == 0 && !t.stations.empty()) {
			auto a = std::next(t.stations.begin(), r.Below(uint32_t(t.stations.size())));
			auto b = std::next(t.stations.begin(), r.Below(uint32_t(t.stations.size())));
			if (!a->second.waiting.packets.empty()) {
				Train q;
				e.PutInto(q.load, a->second.waiting.Take(a->second.waiting.packets[0].kind, 1 + int32_t(r.Below(200))));
				q.to = b->first;
				q.at = int(r.Below(9000));
				trains.push_back(std::move(q));
			}
		}
		for (Train &q : trains) if (q.at-- == 0) {
			Drop d = t.DropAt(q.to);
			if (r.Below(2)) d.town = 1 + r.Below(7);
			for (Packet &p : q.load.packets) {
				e.Deliver(d, p);
				if (p.amount && r.Below(3)) { e.Transfer(d.company, d.fleet, d.x, d.y, p); t.stations.at(q.to).waiting.Add(p); }
				else if (p.amount) e.Lose(p);
			}
			q.load = {};
		}
		std::erase_if(trains, [](const Train &q) { return q.at < 0; });
		if (r.Below(200) == 0) {
			uint32_t what = r.Below(14);
			uint8_t who = uint8_t(1 + r.Below(6));
			int32_t x = int32_t(r.Below(24000000)) - 12000000;
			int32_t y = int32_t(r.Below(24000000)) - 12000000;
			Works kind = Works(r.Below(WORKS));
			uint8_t other = uint8_t(1 + r.Below(6));
			int64_t cents = int64_t(r.Below(40)) * tune::LOAN_STEP;
			EconomyCommand c;
			switch (what) {
				case 0: case 1: c = Borrow{cents}; break;
				case 2: case 3: c = Repay{cents}; break;
				case 4: c = NameCompany{"Name " + std::to_string(other), ""}; break;
				case 5: c = Paint{other, who, Livery(kind == Works::Farm ? 1 : int(Livery::COUNT)), false}; break;
				case 6: c = SetFace{{}, true}; break;
				case 7: c = PlaceHead{x, y, x}; break;
				case 8: c = BuyCompany{other}; break;
				case 9: c = GiveMoney{other, cents / 7}; break;
				case 10: c = FoundIndustry{kind, x, y}; break;
				case 11: c = SearchIndustry{kind}; break;
				case 12: c = ChangeSetting{Setting::Industries, int32_t(r.Below(150))}; break;
				default: c = StartCompany{true}; break;
			}
			uint64_t before = e.Digest();
			Answer a = e.Do(who, c, t);
			if (a.ok) done++; else { refused++; clean &= !a.message.empty(); exact &= e.Digest() == before; }
			/* Some earn a lot, and some lose everything. */
			Row row = r.Below(3) ? Row::EarnShips : Row::Building;
			int64_t sum = (int64_t(r.Below(1000)) - 480) * 3000000;
			e.Post(who, row, sum);
		}
	}
	bool Balance() { int64_t moving[CARGOS] = {}; for (const Train &q : trains) for (const Packet &p : q.load.packets) moving[int(p.kind)] += p.amount; return Balanced(e, t, moving); }
};

static void TestWild()
{
	for (uint64_t seed = 1; seed <= 4; seed++) {
		Chaos c(seed);
		bool balance = true, books = true;
		for (int i = 0; i < 12 * YEAR; i++) { c.Tick(); if (i % 9973 == 0) { balance &= c.Balance(); books &= BooksAgree(c.e); } }
		balance &= c.Balance(); books &= BooksAgree(c.e);
		Check(balance, "12 wild years: no cargo appears or disappears", double(c.e.made[int(Cargo::Coal)]));
		Check(books, "all books agree to the last cent", double(c.e.companies.size()));
		Check(c.exact && c.clean && c.refused > 20 && c.done > 20, "a refused command changes nothing and says why", c.refused);

		/* Save, load, and go on in both. */
		std::vector<uint8_t> bytes = c.e.Save();
		Chaos d = c;
		Economy fresh(99, Settings(), {});
		Check(fresh.Restore(bytes) && fresh.Digest() == c.e.Digest() && fresh.Save() == bytes, "a saved economy is the same after loading", double(bytes.size()));
		d.e = fresh;
		for (int i = 0; i < YEAR; i++) { c.Tick(); d.Tick(); }
		Check(c.e.Digest() == d.e.Digest(), "and goes on in the same way");
		/* Damage. */
		Random r{seed};
		int taken = 0;
		uint64_t before = fresh.Digest();
		for (int i = 0; i < 300; i++) {
			std::vector<uint8_t> bad = bytes;
			if (i % 3 == 0) bad.resize(r.Below(uint32_t(bad.size()))); else for (int k = 0; k < 3; k++) { uint32_t at = r.Below(uint32_t(bad.size())); bad[at] = uint8_t(r.Next()); }
			Economy q = fresh;
			taken += q.Restore(bad) && bad != bytes;
			if (q.Digest() != before) Check(false, "a damaged save changed something");
		}
		Check(taken == 0, "300 damaged saves are noticed", taken);
	}
}

/** The same on every computer, see TestSame in test.cpp. */
static void TestSame()
{
	constexpr uint64_t EXPECTED = 0xbd40704ceb81a2cd;
	Chaos c(12);
	for (int i = 0; i < 8 * YEAR; i++) c.Tick();
	std::printf("digest: 0x%016llx\n", static_cast<unsigned long long>(c.e.Digest()));
	Check(c.e.Digest() == EXPECTED, "the economy is the same as on the other computers. After a change of the rules, put the new number in TestSame");
}

/** Nobody asks for something without a reason. A power station that gets coal does not ask for it, a hungry town does. */
static void TestWishes()
{
	Settings with = Quiet();
	with[Setting::Subsidies] = 1;
	Town t4;
	t4.hungry = 3;
	Economy h(22, with, {});
	const uint32_t dig = Put(h, Works::CoalMine, 0, 0), burn = Put(h, Works::PowerStation, 6000000, 0), cook = Put(h, Works::FoodWorks, 3000000, 3000000);
	std::map<uint32_t, Subsidy> all;
	const uint8_t carrier = uint8_t(h.Do(0, StartCompany{}, t4).id);
	bool once = true;
	for (int i = 0; i < 12 * YEAR; i++) {
		if (i % (20 * tune::DAY_TICKS) == 0) {
			Drop d; d.company = carrier; d.x = 6000000; d.industries = {cook};
			Packet meat = h.Make(Cargo::Animals, 100, {});
			h.Deliver(d, meat);
			d.industries = {burn};
			Packet p = h.Make(Cargo::Coal, 1, {Party::Type::Industry, dig});
			h.Deliver(d, p);
		}
		h.Step(t4);
		for (auto &[id, q] : h.subsidies) { all.emplace(id, q); once &= !h.WhyOf(q, t4.Here()).empty(); }
	}
	std::map<Want, int> count;
	for (auto &[id, q] : all) { count[q.want]++; if (q.want == Want::Grow) once &= q.kind == Cargo::Food && q.from.id == cook && q.to == Party{Party::Type::Town, 3}; if (q.want == Want::Works) once &= q.to.id != burn; }
	Check(once && count[Want::Grow] > 0 && count[Want::Travel] > 0 && count[Want::Shops] > 0, "each wish has its reason", double(all.size()));
}

int main(int count, char **words)
{
	struct Part { const char *name; void (*run)(); } parts[] = {{"cargo", TestCargo}, {"places", TestPlaces}, {"work", TestWork}, {"open", TestOpen}, {"growth", TestGrowth}, {"company", TestCompany}, {"wishes", TestWishes}, {"firstline", TestFirstLine}, {"wild", TestWild}, {"same", TestSame}};
	for (const Part &p : parts) if (count < 2 || !std::strcmp(words[1], p.name)) p.run();
	std::printf("%d failed\n", failures);
	return failures != 0;
}
