// Trial only: how far towns lie apart, what a track between them costs, and how many a new company can join. rv_town_gaps seed=1 size=32 climate=0 towns=2 least=200 money=20000
#define private public
#include "../src/rival_world.cpp"
#undef private
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <thread>
#include <atomic>
using namespace rv;
static int Arg(int c, char **a, const char *n, int o) { size_t l = std::strlen(n); for (int i = 1; i < c; i++) if (!std::strncmp(a[i], n, l) && a[i][l] == '=') return std::atoi(a[i] + l + 1); return o; }
int main(int count, char **args)
{
	const Parallel one = [](int n, const std::function<void(int)> &work) { for (int i = 0; i < n; i++) work(i); };
	const int seed = Arg(count, args, "seed", 1), size = Arg(count, args, "size", 32), climate = Arg(count, args, "climate", 0), least = Arg(count, args, "least", 200);
	const double fixed = Arg(count, args, "fixed", 1200) * 1000.0, money = Arg(count, args, "money", 20000) * 1000.0;
	MapChoices c; c.seed = uint32_t(seed); c.width = c.depth = size; c.climate = Climate(climate); c.first_year = 1950; c.towns = Amount(Arg(count, args, "towns", 2));
	NewGame g; g.map = MapPlan::Make(c, one);
	g.settings[Setting::FirstYear] = 1950; g.settings[Setting::Rivals] = 0;
	World w(g, one);
	w.economy->settings[Setting::Unlimited] = 1;
	const auto around = w.LookAround(w.Trees(), 0);
	std::vector<const TownData *> t; for (auto &[id, x] : w.towns->list) if (x.people >= least) t.push_back(&x);
	const int n = int(t.size());
	std::vector<std::vector<std::pair<double, int>>> near(static_cast<size_t>(n));
	std::set<std::pair<int, int>> pairs;
	for (int i = 0; i < n; i++) {
		for (int j = 0; j < n; j++) if (j != i) near[size_t(i)].push_back({(t[size_t(i)]->Centre() - t[size_t(j)]->Centre()).Length(), j});
		std::sort(near[size_t(i)].begin(), near[size_t(i)].end());
		for (int k = 0; k < Arg(count, args, "each", 3) && k < n - 1; k++) { const int j = near[size_t(i)][size_t(k)].second; pairs.insert({std::min(i, j), std::max(i, j)}); }
	}
	struct Way { double cost = 1e18, length = 0; };
	std::map<std::pair<int, int>, Way> ways; const std::vector<std::pair<int, int>> list(pairs.begin(), pairs.end()); std::vector<Way> found(list.size());
	std::atomic<size_t> next{0};
	auto work = [&] { for (size_t at; (at = next++) < list.size();) {
		const auto [i, j] = list[at]; const TownData &p = *t[size_t(i)], &q = *t[size_t(j)];
		Vec2 a = p.Centre(), b = q.Centre(); const Vec2 u = (b - a).Unit(); a = a + u * p.Radius() * 0.8; b = b - u * q.Radius() * 0.8;
		if ((b - a).Length() < 300) { found[at] = {300 * 80000.0, 300}; continue; }
		RouteWish wish; wish.kind = Kind::Track; wish.a = a; wish.b = b;
		for (int manner = 0; manner < 3; manner++) {
			wish.manner = manner;
			const Route way = FindRoute(w.land, *w.net, *around, wish);
			if (way.drafts.empty()) continue;
			NetworkPtr base = w.net; double sum = 0, length = 0; bool ok = true; Plan last;
			for (size_t k = 0; k < way.drafts.size() && ok; k++) {
				Draft d = way.drafts[k];
				if (k) { d.ax = Mm(last.line.back().x); d.ay = Mm(last.line.back().y); }
				last = MakePlan(w.land, *base, {}, d, around.get());
				ok = last.ok; sum += double(last.cost); length += last.length; if (ok) base = last.after;
			}
			if (ok && sum < found[at].cost) found[at] = {sum, length};
		}
	} };
	{ std::vector<std::thread> all; for (int k = 0; k < Arg(count, args, "threads", 2); k++) all.emplace_back(work); for (auto &x : all) x.join(); }
	for (size_t k = 0; k < list.size(); k++) { ways[list[k]] = found[k]; std::printf("WAY %.0f %.0f %.0f\n", (t[size_t(list[k].first)]->Centre() - t[size_t(list[k].second)]->Centre()).Length(), found[k].length, found[k].cost > 1e17 ? -1 : found[k].cost / 100); }
	for (int i = 0; i < n; i++) std::printf("TOWN people %d first %.0f second %.0f\n", t[size_t(i)]->people, near[size_t(i)][0].first, near[size_t(i)][1].first);
	/* From each town: always the cheapest next town, until the money is gone. */
	std::vector<int> joined;
	for (int start = 0; start < n; start++) {
		std::set<int> in{start}; double left = money;
		for (;;) {
			double best = 1e17; int to = -1;
			for (auto &[pq, way] : ways) if (in.contains(pq.first) != in.contains(pq.second) && way.cost / 100 + fixed < best) { best = way.cost / 100 + fixed; to = in.contains(pq.first) ? pq.second : pq.first; }
			if (to < 0 || best > left) break;
			left -= best; in.insert(to);
		}
		joined.push_back(int(in.size()));
	}
	std::sort(joined.begin(), joined.end());
	std::printf("JOIN size %d seed %d climate %d towns %d of %zu least %d; joined: worst %d middle %d best %d; alone %d\n", size, seed, climate, n, w.towns->list.size(), least, joined.front(), joined[size_t(n / 2)], joined.back(), int(std::count(joined.begin(), joined.end(), 1)));
	return 0;
}
