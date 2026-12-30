// Riverfold: a long game with many vehicles. Measures how long the steps take, and looks for vehicles that stand still or lose money.
// rv_long seed=1 size=16 years=20 crowd=1 from=1950 rivals=14 nature=0
// RV_SAVE=file keeps the game as it is at the end, and with keep=10 every ten years, as file-1960 and so on. RV_LOAD=file begins with such a game: then only years, crowd, keep and player count.
// player=1: every three years company 1 buys the largest other one, so that a player owns hundreds of vehicles.
// full=1: all rules on: own money, inflation, recessions, disasters, network costs, many breakdowns, strict councils, accidents in the air, old wagons.
// Each year: whether the world is sound and the same after loading, memory, the saved game and its largest parts, money, towns and cars.
// Crowd: each line of a company of the computer gets so many times the vehicles that it would buy itself.
#include "../tests/common.h"
#include "pool.h"
#include "rv/gauge.h"
#include "rv/rival.h"
#include "rv/save.h"
#include <cstring>
#include <fstream>

static rv::Pool pool; ///< As a game has it. New threads for each step would be measured too.
static void Work(int count, const std::function<void(int)> &work) { pool.Do(count, work); }

static int Arg(int count, char **args, const char *name, int otherwise)
{
	const size_t n = std::strlen(name);
	for (int i = 1; i < count; i++) if (!std::strncmp(args[i], name, n) && args[i][n] == '=') return std::atoi(args[i] + n + 1);
	return otherwise;
}
static const char *const KINDS[] = {"town", "coach", "truck", "train", "ship", "air", "tram"};
static const char *const STATES[] = {"in a depot", "driving", "at a station", "turning", "broken", "crashed", "6", "7", "8", "9"};

/** Everything on wheels, keels and wings, with its kind: 0 trains, 1 road, 2 ships, 3 aircraft. */
template <class F> static void Everybody(const World &w, F &&f)
{
	for (auto &[id, v] : w.Rail()->trains) f(0, v, w.Rail()->HeadOf(v).XY());
	for (auto &[id, v] : w.Roads()->vehicles) f(1, v, w.Roads()->HeadOf(v).XY());
	for (auto &[id, v] : w.Fleet()->ships) f(2, v, v.p);
	for (auto &[id, v] : w.Air()->planes) f(3, v, v.p);
}

static std::map<std::string, int> refused;
/** More of the same on each line, and away with them when the line goes. */
struct Copies { std::vector<uint32_t> vehicles; RivalLine::Kind kind = RivalLine::Kind::Town; };
static int Crowd(World &w, int crowd, std::map<std::pair<uint8_t, uint32_t>, Copies> &extra)
{
	using Kind = RivalLine::Kind;
	int bought = 0;
	auto tell = [&](uint8_t id, Kind kind, auto c) { return kind == Kind::Ship ? w.Do({id, ShipCommand{c}, id}, Work) : kind == Kind::Air ? w.Do({id, PlaneCommand{c}, id}, Work) : w.Do({id, TrafficCommand{c}, id}, Work); };
	auto unit = [&](Kind kind, uint32_t v) -> const Unit * {
		auto get = [&](const auto &all) -> const Unit * { auto i = all.find(v); return i == all.end() ? nullptr : &i->second; };
		return kind == Kind::Ship ? get(w.Fleet()->ships) : kind == Kind::Air ? get(w.Air()->planes) : get(w.Roads()->vehicles);
	};
	std::map<std::pair<uint8_t, uint32_t>, RivalLine> lines;
	for (auto &[id, r] : w.Others().all) for (const RivalLine &l : r.lines) if (!l.closing && !l.vehicles.empty() && l.kind != Kind::Train) lines[{id, l.id}] = l;
	for (auto &[key, l] : lines) {
		Copies &have = extra[key];
		have.kind = l.kind;
		if (have.vehicles.size() >= l.vehicles.size() * size_t(crowd - 1)) continue;
		if (const auto c = w.Money()->companies.find(key.first); !w.Money()->settings[Setting::Unlimited] && (c == w.Money()->companies.end() || c->second.cash < 100000000)) continue; // Only who has a million left.
		const uint32_t like = l.vehicles[0];
		const Result done = l.kind == Kind::Ship ? w.Do({key.first, ShipCommand{CopyShip{like, l.yard, true}}, key.first}, Work) : l.kind == Kind::Air ? w.Do({key.first, PlaneCommand{CopyPlane{like, l.yard, true}}, key.first}, Work) : w.Do({key.first, TrafficCommand{CopyRoad{like, l.yard, true}}, key.first}, Work);
		if (!done.ok) { refused[done.message.starts_with("This costs") ? "no money" : done.message]++; continue; }
		tell(key.first, l.kind, RunTrain{done.id, true});
		have.vehicles.push_back(done.id); bought++;
	}
	for (auto &[key, have] : extra) {
		if (lines.contains(key)) continue;
		std::erase_if(have.vehicles, [&](uint32_t v) { return !unit(have.kind, v); });
		for (uint32_t v : have.vehicles) {
			const Unit &u = *unit(have.kind, v);
			if (u.state != TrainState::InDepot) { if (!(u.to_depot && u.stay)) tell(key.first, have.kind, SendToDepot{v, true}); }
			else if (!u.stopped) tell(key.first, have.kind, RunTrain{v, false});
			else if (have.kind == Kind::Ship) w.Do({key.first, ShipCommand{SellShip{v}}, key.first}, Work);
			else if (have.kind == Kind::Air) w.Do({key.first, PlaneCommand{SellPlane{v}}, key.first}, Work);
			else w.Do({key.first, TrafficCommand{SellRoad{v}}, key.first}, Work);
		}
	}
	return bought;
}

/** Company 1 takes over the one with the most vehicles. */
static void TakeOver(World &w)
{
	std::map<uint8_t, int> many;
	Everybody(w, [&](int, const Unit &v, Vec2) { many[v.company]++; });
	uint8_t best = 0;
	for (auto &[id, n] : many) if (id != 1 && w.Money()->companies.contains(id) && (!best || n > many[best])) best = id;
	if (!best) return;
	const int before = many[1], count = many[best];
	const Result r = w.Do({1, EconomyCommand{BuyCompany{best}}}, Work);
	std::printf("  company 1 with %d vehicles buys company %d with %d: %s\n", before, best, count, r.ok ? "done" : r.message.c_str());
}
static void Save(const World &w, const std::string &file) { const std::vector<uint8_t> bytes = Pack(*w.Freeze(), {}, 1, Work); std::ofstream(file, std::ios::binary).write(reinterpret_cast<const char *>(bytes.data()), std::streamsize(bytes.size())); }

/** Memory of this program, in megabytes. 0: not known here. */
static double Memory()
{
	std::ifstream in("/proc/self/status");
	for (std::string line; std::getline(in, line);) if (line.starts_with("VmRSS:")) return std::atof(line.c_str() + 6) / 1024;
	return 0;
}
/** The world as a whole, once in a year. */
static void Report(World &w, std::map<uint32_t, Vec2> &cars)
{
	std::string why;
	if (!Healthy(w, why)) std::printf("  FAULT: not sound: %s\n", why.c_str());
	double t = Now();
	const auto frozen = w.Freeze();
	const double freeze = Now() - t;
	t = Now();
	const std::vector<uint8_t> bytes = Pack(*frozen, {}, 1, Work);
	const double pack = Now() - t;
	t = Now();
	const auto copy = Unpack(bytes, Work, why, {}, w.Map());
	const double load = Now() - t;
	if (!copy) std::printf("  FAULT: can't be loaded: %s\n", why.c_str());
	else if (copy->Digest() != w.Digest()) std::printf("  FAULT: another world after loading\n");
	std::printf("  memory %.0f MB; save %.1f MB, freeze %.1f ms, write %.0f ms, load %.0f ms, land %zu tiles, %zu edges;", Memory(), double(bytes.size()) / 1e6, freeze, pack, load, frozen->tiles.size(), w.Net()->edges.size());
	/* The parts of the file: a name of four letters, its size and its seal. */
	std::map<std::string, size_t> parts;
	for (size_t at = 12; at + 20 <= bytes.size();) { uint64_t n = 0; for (int i = 0; i < 8; i++) n |= uint64_t(bytes[at + 4 + size_t(i)]) << (8 * i); parts[std::string(bytes.begin() + long(at), bytes.begin() + long(at) + 4)] += size_t(n); at += 20 + size_t(n); }
	for (auto &[name, n] : parts) if (n > 200000) std::printf(" %s %.1f", name.c_str(), double(n) / 1e6);
	std::printf("\n");
	const Economy &e = *w.Money();
	int64_t least = INT64_MAX, most = INT64_MIN, all = 0, loans = 0;
	int broke = 0;
	for (auto &[id, c] : e.companies) { least = std::min(least, c.cash); most = std::max(most, c.cash); all += c.cash; loans += c.loan; broke += c.debt_months > 0; }
	std::printf("  %zu companies, cash %lld to %lldK, together %lldK, loans %lldK, %d in debt; %zu industries", e.companies.size(), (long long)(least / 100000), (long long)(most / 100000), (long long)(all / 100000), (long long)(loans / 100000), broke, e.industries.size());
	int64_t people = 0, homes = 0;
	int32_t top = 0;
	int stuck = 0;
	for (auto &[id, t] : w.Cities()->list) { people += t.people; homes += t.homes; top = std::max(top, t.people); stuck += t.failed > 20; }
	std::printf("; %zu towns, %lld people in room for %lld, largest %d, %d find no place to build\n", w.Cities()->list.size(), (long long)people, (long long)homes, top, stuck);
	std::map<uint32_t, Vec2> now;
	int still = 0, slow = 0;
	for (auto &[id, c] : w.Roads()->cars) { Vec3 at; w.Roads()->Point(c, 0, at); const Vec2 p = at.XY(); now[id] = p; slow += c.speed < 1; if (auto was = cars.find(id); was != cars.end() && (was->second - p).Length() < 1) still++; }
	cars = std::move(now);
	std::printf("  cars: %d of %zu wait now, %d stand where they stood a year ago\n", slow, cars.size(), still);
}

int main(int count, char **args)
{
	std::setvbuf(stdout, nullptr, _IONBF, 0); // Not _IOLBF: with size 0 Windows ends the program.
	const int seed = Arg(count, args, "seed", 1), size = Arg(count, args, "size", 16), years = Arg(count, args, "years", 20), crowd = Arg(count, args, "crowd", 1), from = Arg(count, args, "from", 1950);
	const bool names = Arg(count, args, "names", 0);
	auto fresh = [&] {
		MapChoices c;
		c.seed = uint32_t(seed); c.width = c.depth = size; c.first_year = from;
		NewGame g;
		g.map = MapPlan::Make(c, Work);
		g.settings[Setting::FirstYear] = from;
		g.settings[Setting::Rivals] = Arg(count, args, "rivals", 14); g.settings[Setting::RivalMonths] = 1; g.settings[Setting::RivalSkill] = 2; g.settings[Setting::RivalNature] = Arg(count, args, "nature", 0);
		g.settings[Setting::Unlimited] = Arg(count, args, "rich", 1);
		if (Arg(count, args, "player", 0)) g.settings[Setting::BuyHealthy] = 1;
		if (Arg(count, args, "full", 0)) {
			for (Setting x : {Setting::Inflation, Setting::Recessions, Setting::NetworkCosts, Setting::Disasters, Setting::SlowWagons, Setting::AirRange, Setting::Flooding, Setting::Subsidies}) g.settings[x] = 1;
			for (Setting x : {Setting::Breakdowns, Setting::Councils, Setting::AirAccidents, Setting::Walking}) g.settings[x] = 2;
			g.settings[Setting::Unlimited] = 0;
		}
		return std::make_unique<World>(g, Work);
	};
	std::unique_ptr<World> world;
	if (const char *file = std::getenv("RV_LOAD")) {
		std::ifstream in(file, std::ios::binary);
		const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), {});
		std::string why;
		world = Unpack(bytes, Work, why);
		if (!world) { std::printf("cannot be loaded: %s\n", why.c_str()); return 1; }
	} else world = fresh();
	World &w = *world;
	const int begin = w.Money()->Today().year, keep = Arg(count, args, "keep", 0);
	const int months = Arg(count, args, "months", 12); ///< Less than a year: only to see where the time goes.
	const bool player = Arg(count, args, "player", 0);
	const char *const target = std::getenv("RV_SAVE");
	const Parallel threads = Work;
	std::map<std::pair<uint8_t, uint32_t>, Copies> extra;
	struct Seen { Vec2 p; int still = 0; int longest = 0; };
	std::map<std::pair<int, uint32_t>, Seen> seen;
	std::map<uint32_t, Vec2> seen_cars;
	struct Model { int64_t won = 0, price = 0; int count = 0; };
	for (int year = 0; year < years; year++) {
		Gauge gauge;
		gauge.clock = Now;
		w.gauge = &gauge;
		std::vector<std::pair<double, uint64_t>> slow;
		std::vector<double> all;
		std::map<uint64_t, std::array<double, size_t(Gauge::Part::COUNT)>> parts;
		std::map<std::pair<int, int>, std::pair<int, double>> busy;
		int bought = 0;
		size_t jams = 0;
		for (int i = 0; i < World::MONTH * months; i++) {
			/* What the companies of the computer are doing, for the slow steps. */
			std::map<uint8_t, std::pair<int, int>> doing;
			if (w.tick % 5 == 1) for (auto &[id, r] : w.Others().all) if (r.next <= int64_t(w.tick) + 1) doing[id] = {int(r.stage), int(r.plan.kind)};
			w.Step(&threads); w.changed.clear();
			if (gauge.parts[size_t(Gauge::Part::Rivals)].last > 5) for (auto &[id, d] : doing) if (auto r = w.Others().all.find(id); r != w.Others().all.end() && r->second.next > int64_t(w.tick)) { auto &x = busy[d]; x.first++; x.second = std::max(x.second, gauge.parts[size_t(Gauge::Part::Rivals)].last); }
			all.push_back(gauge.whole.last);
			if (gauge.whole.last > 15) { slow.push_back({gauge.whole.last, w.tick}); for (size_t p = 0; p < parts[w.tick].size(); p++) parts[w.tick][p] = gauge.parts[p].last; }
			if (crowd > 1 && i % 100 == 50) bought += Crowd(w, crowd, extra);
			if (i % 400 == 0) {
				jams = std::max(jams, w.Rail()->jams.size());
				Everybody(w, [&](int kind, const Unit &v, Vec2 p) {
					Seen &s = seen[{kind, v.id}];
					if (v.state == TrainState::InDepot || (s.p - p).Length() > 1) s.still = 0; else s.longest = std::max(s.longest, ++s.still);
					s.p = p;
				});
			}
		}
		w.gauge = nullptr;
		for (auto &[text, n] : refused) std::printf("  %d times: %s\n", n, text.c_str());
		refused.clear();
		std::sort(all.begin(), all.end());
		size_t cars = w.Roads()->cars.size();
		std::printf("%d: %zu trains, %zu on roads, %zu ships, %zu aircraft, %zu cars, bought %d, jams %zu; step mean %.2f, 99%% %.2f, most %.1f ms; over 15 ms: %zu\n", begin + year, w.Rail()->trains.size(), w.Roads()->vehicles.size(), w.Fleet()->ships.size(), w.Air()->planes.size(), cars, bought, jams, gauge.whole.sum / double(gauge.steps), all[all.size() * 99 / 100], all.back(), slow.size());
		for (size_t p = 0; p < gauge.parts.size(); p++) std::printf("  %s %.2f/%.1f", NameOf(Gauge::Part(p)), gauge.parts[p].sum / double(gauge.steps), gauge.parts[p].most);
		std::printf("\n");
		std::sort(slow.rbegin(), slow.rend());
		std::map<size_t, int> why;
		for (auto &[ms, tick] : slow) { const auto &p = parts[tick]; why[size_t(std::max_element(p.begin(), p.end()) - p.begin())]++; }
		for (auto &[p, n] : why) std::printf("  slow by %s: %d", NameOf(Gauge::Part(p)), n);
		if (!why.empty()) std::printf("\n");
		static const char *const STAGES[] = {"rests", "looks", "checks", "saves", "first", "lays", "second", "shed", "buys", "tears"};
		for (auto &[d, x] : busy) std::printf("  over 5 ms: %s %s %d times, most %.1f\n", KINDS[d.second], STAGES[d.first], x.first, x.second);
		std::array<int, 4> stuck{}, trouble{}, in{};
		Everybody(w, [&](int kind, const Unit &v, Vec2 p) {
			const Seen &s = seen[{kind, v.id}];
			trouble[size_t(kind)] += v.trouble != Unit::Trouble::None; in[size_t(kind)] += v.state == TrainState::InDepot;
			if (s.still < 8) return;
			stuck[size_t(kind)]++;
			if (names || year == years - 1) std::printf("    %s of company %d stands for %d steps: %s, trouble %d, order %d, at %.0f %.0f\n", v.name.c_str(), v.company, s.still * 400, STATES[std::min(int(v.state), 9)], int(v.trouble), v.order, p.x, p.y);
		});
		std::printf("  stand still for 3200 steps: %d trains, %d on roads, %d ships, %d aircraft; in trouble %d %d %d %d; in depots %d %d %d %d\n", stuck[0], stuck[1], stuck[2], stuck[3], trouble[0], trouble[1], trouble[2], trouble[3], in[0], in[1], in[2], in[3]);
		Report(w, seen_cars);
		std::printf("  index of costs %lld, of payments %lld; the world is %016llx\n", (long long)w.Money()->costs_index, (long long)w.Money()->pay_index, (unsigned long long)w.Digest());
		if (player && (begin + year) % 3 == 0) TakeOver(w);
		if (target && keep && (begin + year + 1) % keep == 0) Save(w, std::string(target) + "-" + std::to_string(begin + year + 1));
	}
	/* What each kind earned in the last year, against its price. */
	std::map<std::string, Model> models;
	auto add = [&](const std::string &name, const Unit &v, int64_t price) { if (!v.whole_year) return; Model &m = models[name]; m.won += v.earned_before - v.cost_before; m.price += price; m.count++; };
	for (auto &[id, v] : w.Rail()->trains) { int64_t p = 0; for (const auto &car : v.cars) p += TrainModels()[car.model].price; add(std::string("train ") + TrainModels()[v.cars[0].model].name, v, p); }
	for (auto &[id, v] : w.Roads()->vehicles) add(std::string("road ") + v.Model().name, v, v.Model().price);
	for (auto &[id, v] : w.Fleet()->ships) add(std::string("ship ") + v.Model().name, v, v.Model().price);
	for (auto &[id, v] : w.Air()->planes) add(std::string("air ") + v.Model().name, v, v.Model().price);
	for (auto &[name, m] : models) std::printf("  %-28s %4d, %6lldK a year, costs %6lldK, back in %.1f years\n", name.c_str(), m.count, (long long)(m.won / m.count / 100000), (long long)(m.price / m.count / 100000), m.won > 0 ? double(m.price) / double(m.won) : 999.0);
	if (target) Save(w, target);
	return 0;
}
