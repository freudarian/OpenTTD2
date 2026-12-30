// Trial only: plays a world on and tells for each year where the money goes. RV_LOAD=file, or a new one: seed=1 size=16 rivals=8 climate=0. years=10
#include "../tests/common.h"
#include "pool.h"
#include "rv/save.h"
#include "rv/town.h"
#include <cstring>
#include <fstream>
static rv::Pool pool;
static void Work(int count, const std::function<void(int)> &work) { pool.Do(count, work); }
static int Arg(int c, char **a, const char *n, int o) { size_t l = std::strlen(n); for (int i = 1; i < c; i++) if (!std::strncmp(a[i], n, l) && a[i][l] == '=') return std::atoi(a[i] + l + 1); return o; }
int main(int count, char **args)
{
	std::setvbuf(stdout, nullptr, _IONBF, 0);
	std::unique_ptr<World> world;
	if (const char *file = std::getenv("RV_LOAD")) {
		std::ifstream in(file, std::ios::binary);
		const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), {});
		std::string why;
		world = Unpack(bytes, Work, why);
		if (!world) { std::printf("cannot be loaded: %s\n", why.c_str()); return 1; }
	} else {
		MapChoices c; c.seed = uint32_t(Arg(count, args, "seed", 1)); c.width = c.depth = Arg(count, args, "size", 16); c.climate = Climate(Arg(count, args, "climate", 0)); c.first_year = Arg(count, args, "from", 1950);
		NewGame g; g.map = MapPlan::Make(c, Work);
		g.settings[Setting::FirstYear] = c.first_year; g.settings[Setting::Rivals] = Arg(count, args, "rivals", 8); g.settings[Setting::RivalMonths] = 1; g.settings[Setting::RivalSkill] = 2; g.settings[Setting::Climate] = Arg(count, args, "climate", 0);
		if (Arg(count, args, "full", 1)) for (Setting x : {Setting::Inflation, Setting::NetworkCosts}) g.settings[x] = 1;
		world = std::make_unique<World>(g, Work);
	}
	World &w = *world;
	const Parallel threads = Work;
	const int years = Arg(count, args, "years", 10);
	for (int y = 0; y < years; y++) {
		const int year = w.Money()->Today().year;
		double slow = 0; int over = 0; const double t0 = Now();
		while (w.Money()->Today().year == year) { const double t = Now(); w.Step(&threads); w.changed.clear(); const double ms = Now() - t; slow = std::max(slow, ms); over += ms > 15; }
		const Economy &e = *w.Money();
		const double now = double(e.costs_index) / 1e6;
		int64_t in = 0, run = 0, build = 0, works = 0, cash = 0, loan = 0, people = 0, left = 0; int debt = 0;
		for (auto &[id, c] : e.companies) {
			cash += c.cash; loan += c.loan; debt += c.cash < 0;
			for (const Year &b : c.years) if (b.year == year) for (int r = 0; r < ROWS; r++) {
				const int64_t v = b.rows[size_t(r)];
				switch (Row(r)) {
					case Row::EarnTrains: case Row::EarnRoad: case Row::EarnShips: case Row::EarnAircraft: case Row::Transfers: case Row::Subsidies: in += v; break;
					case Row::RunTrains: case Row::RunRoad: case Row::RunShips: case Row::RunAircraft: case Row::Stations: case Row::Network: case Row::Interest: run -= v; break;
					case Row::Building: case Row::NewVehicles: case Row::SoldVehicles: case Row::Headquarters: build -= v; break;
					case Row::Towns: works -= v; break;
					default: break;
				}
			}
		}
		int32_t top = 0; int big = 0;
		for (auto &[id, t] : w.Cities()->list) { people += t.people; top = std::max(top, t.people); big += t.people >= 5000; for (size_t k = t.past.size() > 12 ? t.past.size() - 12 : 0; k < t.past.size(); k++) left += t.past[k].left_people; }
		auto k = [&](int64_t v) { return (long long)(double(v) / now / 1e5); };
		std::printf("YEAR %d index %.2f income %lldK costs %lldK building %lldK works %lldK cash %lldK loan %lldK debt %d people %lld largest %d above5000 %d travelled %lld delivered stone %lld planks %lld steel %lld wood %lld trains %zu road %zu | %.0f s, over 15 ms %d, longest %.0f\n", year, now, k(in), k(run), k(build), k(works), k(cash), k(loan), debt, (long long)people, top, big, (long long)left, (long long)e.delivered[int(Cargo::Stone)], (long long)e.delivered[int(Cargo::Planks)], (long long)e.delivered[int(Cargo::Steel)], (long long)e.delivered[int(Cargo::Wood)], w.Rail()->trains.size(), w.Roads()->vehicles.size(), (Now() - t0) / 1000, over, slow);
		if (Arg(count, args, "shops", 0)) for (auto &[key, x] : const_cast<Economy &>(*w.Money()).shops) { std::printf("SHOP %d town %u people %d %s %.0f t fill %.2f paid %lldK lost %lldK\n", year, key.first, const_cast<Economy &>(*w.Money()).eaters[key.first], SpecOf(key.second).name, x.year, w.Money()->ShopFill(key.first, key.second), k(x.paid), k(x.lost)); x.paid = x.lost = 0; }
	}
	return 0;
}
