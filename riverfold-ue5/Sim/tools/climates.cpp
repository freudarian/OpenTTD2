// Riverfold: measures how a game goes in each climate, with companies of the computer as players.
// rv_climates start|play climate=0..3 seeds=3 size=8 years=10 rivals=4 [each]
#include "../tests/common.h"
#include "rv/rival.h"
#include <cstring>

static int Arg(int count, char **args, const char *name, int otherwise)
{
	const size_t n = std::strlen(name);
	for (int i = 1; i < count; i++) if (!std::strncmp(args[i], name, n) && args[i][n] == '=') return std::atoi(args[i] + n + 1);
	return otherwise;
}

static World Begin(Climate climate, uint32_t seed, int size, int rivals)
{
	MapChoices c;
	c.seed = seed; c.width = c.depth = size; c.climate = climate; c.first_year = 1950;
	NewGame g;
	g.map = MapPlan::Make(c, Threads);
	g.settings[Setting::FirstYear] = 1950;
	g.settings[Setting::Rivals] = rivals; g.settings[Setting::RivalMonths] = 1; g.settings[Setting::RivalSkill] = 2;
	return World(g, Threads);
}
static bool Hungry(const World &w, const TownData &t, Climate climate)
{
	const Vec2 c = t.Centre();
	const double z = w.Map()->Height(c.x, c.y);
	return climate == Climate::North ? w.Map()->InSnow(c) : climate == Climate::South && w.Map()->GroundAt(c.x, c.y, z).desert > 0.5;
}

/** What stands on the map, and how far cargo has to go. */
static void Stands(Climate climate, int seeds, int size)
{
	std::map<Works, int> count;
	std::map<std::pair<Works, Cargo>, std::vector<double>> way;
	int towns = 0, hungry = 0, people = 0, towers = 0;
	std::map<Cargo, std::vector<double>> need;
	for (int seed = 1; seed <= seeds; seed++) {
		World w = Begin(climate, uint32_t(seed), size, 0);
		const auto &all = w.Money()->industries;
		for (auto &[id, i] : all) {
			count[i.kind]++;
			for (Cargo k : SlotsOf(i.kind).out) {
				double best = 1e9;
				for (auto &[n, o] : all) if (n != id && SlotsOf(o.kind).In(k) >= 0) best = std::min(best, (Vec2{(o.site->x - i.site->x) / 1000.0, (o.site->y - i.site->y) / 1000.0}).Length());
				if (SpecOf(k).town) for (auto &[n, t] : w.Cities()->list) best = std::min(best, (t.Centre() - Vec2{i.site->x / 1000.0, i.site->y / 1000.0}).Length());
				way[{i.kind, k}].push_back(best);
			}
		}
		for (auto &[id, t] : w.Cities()->list) {
			towns++; people += t.people;
			if (!Hungry(w, t, climate)) continue;
			hungry++;
			for (auto &[n, i] : all) if (i.kind == Works::WaterTower && i.site->Distance(t.Centre()) < t.Radius() + 100) { towers++; break; }
			for (Cargo k : climate == Climate::North ? std::vector<Cargo>{Cargo::Food} : std::vector<Cargo>{Cargo::Food, Cargo::Water}) {
				double best = 1e9;
				for (auto &[n, o] : all) if (SlotsOf(o.kind).Out(k) >= 0) best = std::min(best, (t.Centre() - Vec2{o.site->x / 1000.0, o.site->y / 1000.0}).Length());
				need[k].push_back(best);
			}
		}
	}
	auto show = [](std::vector<double> &d) { std::sort(d.begin(), d.end()); size_t none = 0; for (double x : d) none += x > 1e8; std::printf(" middle %.1f km, most %.1f km, nowhere %zu of %zu\n", d[d.size() / 2] / 1000, d.back() / 1000, none, d.size()); };
	std::printf("climate %d: %d towns (%d water towers in hard towns), %d people, %d in hard land\n", int(climate), towns / seeds, towers, people / seeds, hungry / seeds);
	for (int k = 0; k < WORKS; k++) if (LivesIn(Works(k), climate)) std::printf("  %-16s %.1f%s\n", SpecOf(Works(k)).name, double(count[Works(k)]) / seeds, count[Works(k)] ? "" : "  MISSING");
	for (auto &[k, d] : way) { std::printf("  %s: %s", SpecOf(k.first).name, SpecOf(k.second).name); show(d); }
	for (auto &[k, d] : need) { std::printf("  hard towns to %s:", SpecOf(k).name); show(d); }
}

/** Years with companies. */
static void Play(Climate climate, int seeds, int size, int years, int rivals, bool each)
{
	static const char *kinds[] = {"town", "coach", "truck", "train", "ship", "air", "tram"};
	const Parallel one = [](int n, const std::function<void(int)> &work) { for (int i = 0; i < n; i++) work(i); };
	struct Sum { int lines = 0, vehicles = 0; int64_t won = 0; };
	std::map<std::pair<int, Cargo>, Sum> sums;
	int64_t cash = 0, runs = 0;
	int companies = 0, before = 0, after = 0, hard_before = 0, hard_after = 0, works_before = 0, works_after = 0, busy = 0, closed = 0, factories = 0, supplied = 0, lines = 0;
	for (int seed = 1; seed <= seeds; seed++) {
		World w = Begin(climate, uint32_t(seed), size, rivals);
		std::set<uint32_t> old;
		for (auto &[id, t] : w.Cities()->list) (Hungry(w, t, climate) ? hard_before : before) += t.people;
		for (auto &[id, i] : w.Money()->industries) old.insert(id);
		works_before += int(old.size());
		for (int i = 0; i < World::MONTH * 12 * years; i++) { w.Step(&one); w.changed.clear(); }
		for (auto &[id, t] : w.Cities()->list) (Hungry(w, t, climate) ? hard_after : after) += t.people;
		for (uint32_t id : old) closed += !w.Money()->industries.contains(id);
		works_after += int(w.Money()->industries.size());
		for (auto &[id, i] : w.Money()->industries) {
			busy += w.Money()->LifeOf(i) > 20;
			if (SpecOf(i.kind).type == WorksClass::Factory) { factories++; int32_t made = 0; for (auto &m : i.past) for (int32_t u : m.used) made += u; supplied += made > 0; }
		}
		for (auto &[id, r] : w.Others().all) {
			const Company &c = w.Money()->companies.at(id);
			companies++; cash += c.cash - c.loan;
			const Year &last = c.years[c.years.size() - 2];
			const int64_t run = last.Profit() - last.rows[int(Row::Building)] - last.rows[int(Row::NewVehicles)];
			runs += run; lines += int(r.lines.size());
			if (each) std::printf("  seed %d %s: %lldK, runs %lldK a year, %zu lines\n", seed, NameOf(r.nature), (long long)((c.cash - c.loan) / 100000), (long long)(run / 100000), r.lines.size());
			for (const RivalLine &l : r.lines) {
				Sum &s = sums[{int(l.kind), l.cargo}];
				auto add = [&](const auto &all) { for (uint32_t v : l.vehicles) if (auto t = all.find(v); t != all.end()) { s.won += t->second.earned_before - t->second.cost_before; s.vehicles++; } };
				s.lines++;
				if (l.kind == RivalLine::Kind::Train) add(w.Rail()->trains); else if (l.kind == RivalLine::Kind::Ship) add(w.Fleet()->ships); else if (l.kind == RivalLine::Kind::Air) add(w.Air()->planes); else add(w.Roads()->vehicles);
			}
		}
	}
	std::printf("climate %d after %d years: %d companies with %d lines, own money %lldK and %lldK from running each; people %d > %d, in hard land %d > %d; industries %d > %d, %d of the first closed, %d busy, %d of %d factories supplied\n", int(climate), years, companies, lines,
		(long long)(cash / 100000 / std::max(1, companies)), (long long)(runs / 100000 / std::max(1, companies)), before / seeds, after / seeds, hard_before / seeds, hard_after / seeds, works_before / seeds, works_after / seeds, closed / seeds, busy / seeds, supplied, factories);
	for (auto &[k, s] : sums) std::printf("  %-5s %-14s %2d lines, %3d vehicles, %lldK a year each\n", kinds[k.first], SpecOf(k.second).name, s.lines, s.vehicles, (long long)(s.won / 100000 / std::max(1, s.vehicles)));
}

int main(int count, char **args)
{
	std::setvbuf(stdout, nullptr, _IONBF, 0); // Not _IOLBF: with size 0 Windows ends the program.
	const Climate climate = Climate(std::clamp(Arg(count, args, "climate", 0), 0, 3));
	const int seeds = Arg(count, args, "seeds", 3), size = Arg(count, args, "size", 8);
	if (count > 1 && !std::strcmp(args[1], "start")) Stands(climate, seeds, size);
	else Play(climate, seeds, size, Arg(count, args, "years", 10), Arg(count, args, "rivals", 4), !std::strcmp(args[count - 1], "each"));
	return 0;
}
