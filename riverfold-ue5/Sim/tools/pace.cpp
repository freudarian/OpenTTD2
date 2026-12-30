// Trial copy only. rv_pace seed=1 climate=0 year=1950 size=16 : years until a line earned its price, as rivals reckon, and what tracks and roads consist of.
#define private public
#include "rv/world.h"
#undef private
#include "../tests/common.h"
#include "rv/rival.h"
#include "rv/route.h"
#include <cstring>
#include <thread>
static int Arg(int c, char **a, const char *n, int o) { size_t l = std::strlen(n); for (int i = 1; i < c; i++) if (!std::strncmp(a[i], n, l) && a[i][l] == '=') return std::atoi(a[i] + l + 1); return o; }
static double Pick(std::vector<double> v, double q) { if (v.empty()) return 0; std::sort(v.begin(), v.end()); return v[size_t(q * double(v.size() - 1))]; }
int main(int count, char **args)
{
	const Parallel one = [](int n, const std::function<void(int)> &work) { for (int i = 0; i < n; i++) work(i); };
	const int seed = Arg(count, args, "seed", 1), year = Arg(count, args, "year", 1950), climate = Arg(count, args, "climate", 0);
	MapChoices c; c.seed = uint32_t(seed); c.width = c.depth = Arg(count, args, "size", 16); c.climate = Climate(climate); c.first_year = year;
	NewGame g; g.map = MapPlan::Make(c, one);
	g.settings[Setting::FirstYear] = year; g.settings[Setting::Rivals] = 1; g.settings[Setting::RivalMonths] = 1; g.settings[Setting::RivalSkill] = 2;
	World w(g, one);
	for (int i = 0; i < World::MONTH * 3 && w.Others().all.empty(); i++) { w.Step(&one); w.changed.clear(); }
	if (w.Others().all.empty()) { std::printf("no rival\n"); return 1; }
	Rival r = w.Others().all.begin()->second; r.lines.clear(); r.avoid.clear();
	std::vector<RivalIdea> ideas;
	w.economy->settings[Setting::Unlimited] = 1;
	w.FindIdea(r, &ideas);
	static const char *kinds[] = {"town", "coach", "truck", "train", "ship", "air", "tram"};
	std::map<std::string, std::vector<double>> pay;
	for (const RivalIdea &i : ideas) { std::string k = kinds[int(i.line.kind)]; if (i.line.kind == RivalLine::Kind::Train || i.line.kind == RivalLine::Kind::Ship) k += i.line.cargo == Cargo::People ? "-people" : i.line.cargo == Cargo::Coal ? "-coal" : i.line.cargo == Cargo::Oil ? "-oil" : "-goods"; if (i.profit > 0) pay[k].push_back(i.cost / i.profit); }
	for (auto &[k, v] : pay) std::printf("PAY s%d c%d y%d %-13s n %3zu best %.1f tenth %.1f middle %.1f\n", seed, climate, year, k.c_str(), v.size(), Pick(v, 0), Pick(v, 0.1), Pick(v, 0.5));
	if (!Arg(count, args, "ways", 0)) return 0;
	/* What a way over the land consists of. */
	const auto around = w.LookAround({std::shared_ptr<void>(), w.woods.get()}, 0);
	std::array<int, 2> done{};
	Random dice; dice.state = 77 + seed;
	for (int t = 0; t < 400 && (done[0] < 12 || done[1] < 12); t++) {
		const RivalIdea &i = ideas[dice.Below(uint32_t(ideas.size()))];
		const bool rail = i.line.kind == RivalLine::Kind::Train;
		if (!rail && i.line.kind != RivalLine::Kind::Truck && i.line.kind != RivalLine::Kind::Coach) continue;
		if (done[rail] >= 12) continue;
		auto Mid = [&](const Party &p) { return p.type == Party::Type::Town ? w.towns->list.at(p.id).Centre() : w.economy->industries.at(p.id).site->Middle(); };
		Vec2 a = Mid(i.line.from), b = Mid(i.line.to); const Vec2 u = (b - a).Unit(); a = a + u * 350; b = b - u * 350; // Outside of the houses.
		if ((b - a).Length() < 1200) continue;
		RouteWish wish; wish.kind = rail ? Kind::Track : Kind::Road; wish.a = a; wish.b = b;
		const Route way = FindRoute(w.land, *w.net, *around, wish);
		if (way.drafts.empty()) continue;
		const std::vector<Plan> plans = MakePlans(w.land, *w.net, {}, way.drafts, around.get());
		double all = 0, length = 0, bridge = 0, tunnel = 0, wood = 0; bool ok = !plans.empty();
		for (const Plan &p : plans) { ok &= p.cost > 0; all += double(p.cost); length += p.length; tunnel += p.tunnel_length; wood += double(p.trees) * TREE_PRICE; int n = 0; for (uint8_t s : p.state) n += s == 1; if (!p.state.empty()) bridge += p.length * n / double(p.state.size()); }
		if (!ok) continue;
		done[rail]++;
		const double base = (length - bridge - tunnel) * double(RulesOf(wish.kind, wish.road).price);
		std::printf("WAY s%d %s %.1f km, straight %.1f, price %.0fK: %.0fK a km, base %.0f%%, trees %.0f%%, bridge %.0f m, tunnel %.0f m, other %.0f%%\n", seed, rail ? "track" : "road", length / 1000, (b - a).Length() / 1000, all / 1e5, all / 1e5 / (length / 1000), 100 * base / all, 100 * wood / all, bridge, tunnel, 100 * (all - base - wood) / all);
	}
	return 0;
}
