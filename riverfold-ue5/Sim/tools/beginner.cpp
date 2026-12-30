// Riverfold: one careful company alone in the world, with normal money, for many years.
// rv_beginner climate=0..3 nature=1..6 seed=1 size=8 years=30
#include "../tests/common.h"
#include "rv/rival.h"
#include <chrono>
#include <cstring>
static int Arg(int count, char **args, const char *name, int otherwise)
{
	const size_t n = std::strlen(name);
	for (int i = 1; i < count; i++) if (!std::strncmp(args[i], name, n) && args[i][n] == '=') return std::atoi(args[i] + n + 1);
	return otherwise;
}
int main(int count, char **args)
{
	static const char *kinds[] = {"town", "coach", "truck", "train", "ship", "air", "tram"};
	const Parallel one = [](int n, const std::function<void(int)> &work) { for (int i = 0; i < n; i++) work(i); };
	const int climate = Arg(count, args, "climate", 0), nature = Arg(count, args, "nature", 1), seed = Arg(count, args, "seed", 1), years = Arg(count, args, "years", 30);
	MapChoices c; c.seed = uint32_t(seed); c.width = c.depth = Arg(count, args, "size", 8); c.climate = Climate(climate); c.first_year = 1950;
	NewGame g; g.map = MapPlan::Make(c, one);
	g.settings[Setting::FirstYear] = 1950; g.settings[Setting::Rivals] = 1; g.settings[Setting::RivalMonths] = 1; g.settings[Setting::RivalSkill] = 2; g.settings[Setting::RivalNature] = nature;
	World w(g, one);
	struct Line { int kind; Cargo cargo; double metres; int64_t price, won = 0, last = 0; int from, years = 0, most = 0; bool gone = false; };
	std::map<uint32_t, Line> lines;
	int first = -1, pays = -1, free = -1, own = -1, months = 0; int64_t deep = 0, price = 0;
	const auto t0 = std::chrono::steady_clock::now();
	std::string row;
	for (int64_t i = 1; i <= int64_t(World::MONTH) * 12 * years; i++) {
		w.Step(&one); w.changed.clear();
		if (w.Others().all.empty()) continue;
		const Rival &r = w.Others().all.begin()->second;
		if (r.price) price = r.price;
		for (const RivalLine &l : r.lines) if (!lines.contains(l.id)) { lines[l.id] = Line{int(l.kind), l.cargo, (l.at[0] - l.at[1]).Length(), price, 0, 0, months}; if (first < 0) first = months; }
		if (i % World::MONTH) continue;
		months++;
		const auto it = w.Money()->companies.find(r.company);
		if (it == w.Money()->companies.end()) { std::printf("  BROKE after %d months\n", months); break; }
		const Company &co = it->second;
		if (months == 24 || months == 60 || months == 120 || months == 240 || months == 360) row += " worth" + std::to_string(ValueOf(co, w.FactsOf(r.company)) / 100000) + "K";
		deep = std::min(deep, co.cash - co.loan);
		if (first >= 0 && !co.loan) { if (free < 0) free = months; }
		if (first >= 0 && co.cash > co.loan) { if (own < 0) own = months; } else own = -1;
		if (months % 12) continue;
		int64_t year_won = 0;
		for (auto &[id, l] : lines) {
			const RivalLine *now = nullptr; for (const RivalLine &x : r.lines) if (x.id == id) now = &x;
			if (!now) { l.gone = true; continue; }
			int64_t won = 0;
			auto add = [&](const auto &all) { for (uint32_t v : now->vehicles) if (auto t = all.find(v); t != all.end()) won += t->second.earned_before - t->second.cost_before; };
			if (now->kind == RivalLine::Kind::Train) add(w.Rail()->trains); else if (now->kind == RivalLine::Kind::Ship) add(w.Fleet()->ships); else if (now->kind == RivalLine::Kind::Air) add(w.Air()->planes); else add(w.Roads()->vehicles);
			l.kind = int(now->kind); l.won += won; l.last = won; l.years++; l.most = std::max(l.most, int(now->vehicles.size())); year_won += won;
		}
		if (pays < 0 && year_won > 0) pays = months;
		if (months == 24 || months == 60 || months == 120 || months == 240 || months == 360) row += " y" + std::to_string(months / 12) + ":" + std::to_string((co.cash - co.loan) / 100000) + "K(+" + std::to_string(year_won / 100000) + ")";
	}
	const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
	std::printf("RUN c%d n%d s%d first %d pays %d loanback %d own %d deepest %lldK lines %zu%s | %.0f s, prices x%.2f pay x%.2f\n", climate, nature, seed, first, pays, free, own, (long long)(deep / 100000), lines.size(), row.c_str(), s, w.Money()->costs_index / 1e6, w.Money()->pay_index / 1e6);
	for (auto &[id, l] : lines) std::printf("LINE c%d n%d s%d %s %s %.1fkm price %lldK from %d years %d most %d won %lldK last %lldK%s\n", climate, nature, seed, kinds[l.kind], SpecOf(l.cargo).name, l.metres / 1000, (long long)(l.price / 100000), l.from / 12 + 1950, l.years, l.most, (long long)(l.won / 100000), (long long)(l.last / 100000), l.gone ? " CLOSED" : "");
	return 0;
}
