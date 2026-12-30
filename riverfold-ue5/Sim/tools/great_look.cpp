// Trial only: what towns and companies of a saved world could give for great works. rv_great_look FILE
#include "../tests/common.h"
#include "rv/save.h"
#include "rv/town.h"
#include "rv/route.h"
#include <fstream>
#include <thread>
using namespace rv;
static const Parallel one = [](int n, const std::function<void(int)> &work) { std::vector<std::thread> t; std::atomic<int> k{0}; for (int i = 0; i < 4; i++) t.emplace_back([&] { for (int j; (j = k++) < n;) work(j); }); for (auto &x : t) x.join(); };
/** Places for a level or sloping plot beside a street. */
static int Plots(const World &w, const TownData &t, double wide, double deep, double drop, double reach, double *best)
{
	int found = 0; *best = 1e9;
	const Vec2 c = t.Centre();
	const double r = t.Radius() * reach + 60;
	const auto sites = w.Money()->Sites();
	for (uint32_t id : w.Net()->Near(c.x - r, c.y - r, c.x + r, c.y + r)) {
		const Edge &e = *w.Net()->GetEdge(id);
		if (e.kind != Kind::Road) continue;
		for (double s = wide / 2; s < e.Length() - wide / 2 + 20 && s < e.Length(); s += 15) for (int side = -1; side <= 1; side += 2) {
			const Vec2 p = e.path.At(s), d = e.path.Direction(s), n = d.Left() * side;
			if ((p - c).Length() > r) continue;
			const Vec2 m = p + n * (9 + deep / 2);
			auto in = [&](Vec2 q, double room) { const Vec2 v = q - m; return std::abs(v.Dot(d)) < wide / 2 + room && std::abs(v.Dot(n)) < deep / 2 + room; };
			bool ok = true;
			double low = 1e9, high = -1e9;
			for (int i = 0; i <= 6 && ok; i++) for (int j = 0; j <= 4 && ok; j++) { const Vec2 q = m + d * (wide * (i / 6.0 - 0.5)) + n * (deep * (j / 4.0 - 0.5)); const double h = w.land.Height(q.x, q.y); low = std::min(low, h); high = std::max(high, h); if (high - low > drop || w.land.Water(q.x, q.y) > h) ok = false; }
			if (!ok) continue;
			const double far = std::hypot(wide, deep) / 2;
			for (const BuildingPtr &b : w.Homes()->Near(m - Vec2{far + 40, far + 40}, m + Vec2{far + 40, far + 40})) { for (int i = -1; i <= 1 && ok; i++) for (int j = -1; j <= 1 && ok; j++) { const Vec2 f = b->Front(); if (in(b->p.XY() + f * (j * b->depth / 2) + f.Left() * (i * b->width / 2), 2)) ok = false; } if (!ok) break; }
			if (!ok) continue;
			for (uint32_t o : w.Net()->Near(m.x - far, m.y - far, m.x + far, m.y + far)) { const Edge &x = *w.Net()->GetEdge(o); for (double k = 0; k < x.Length() && ok; k += 6) if (in(x.path.At(k), 4)) ok = false; if (!ok) break; }
			if (!ok) continue;
			for (const SitePtr &i : *sites) if (i->Distance(m) < far) { ok = false; break; }
			if (!ok) continue;
			found++; *best = std::min(*best, (m - c).Length());
		}
	}
	return found;
}
int main(int count, char **args)
{
	std::ifstream in(args[1], std::ios::binary);
	const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), {});
	std::string why;
	const auto w = Unpack(bytes, one, why);
	if (!w) { std::printf("cannot be loaded: %s\n", why.c_str()); return 1; }
	const Economy &e = *w->Money();
	const int32_t day = e.clock.day;
	std::printf("WORLD %d climate %d costs %.3f pay %.3f\n", e.Today().year, e.settings[Setting::Climate], e.costs_index / 1e6, e.pay_index / 1e6);
	for (auto &[id, c] : e.companies) { std::printf("COMPANY %d cash %lldK loan %lldK profits", id, (long long)(c.cash / 100000), (long long)(c.loan / 100000)); for (const Year &y : c.years) std::printf(" %d:%lldK", y.year, (long long)(y.Profit() / 100000)); std::printf("\n"); }
	const Cargo want[] = {Cargo::Stone, Cargo::Planks, Cargo::Steel, Cargo::Goods, Cargo::Wood, Cargo::Copper};
	for (auto &[id, i] : e.industries) { const Slots &s = SlotsOf(i.kind); for (size_t k = 0; k < s.out.size(); k++) { const auto y = i.Sum(12); std::printf("MAKES %s %u could %d made %d taken %d a year\n", SpecOf(s.out[k]).name, id, y.could[k], y.made[k], y.taken[k]); } }
	for (auto &[f, x] : e.flows) std::printf("FLOW %s %d:%u -> %d:%u month %d\n", SpecOf(f.kind).name, int(f.from.type), f.from.id, int(f.to.type), f.to.id, x.month);
	for (auto &[id, t] : w->Cities()->list) {
		int who = 0, opinion = -9999; int good = 0;
		for (auto &[c, o] : t.opinion) { if (o > opinion) { opinion = o; who = c; } good += o >= 120; }
		int32_t left = 0, n = 0; for (size_t k = t.past.size() > 12 ? t.past.size() - 12 : 0; k < t.past.size(); k++) { left += t.past[k].left_people; n++; }
		std::printf("TOWN %u people %d radius %.0f stops %d speed %d opinion %d of %d good %d left %d", id, t.people, t.Radius(), t.GoodStops(day), t.speed, opinion, who, good, left);
		for (Cargo c : want) { double best = 1e9; int made = 0; for (auto &[k, i] : e.industries) if (const int o = SlotsOf(i.kind).Out(c); o >= 0) if (const double d = (i.site->Middle() - t.Centre()).Length(); d < best && i.Sum(12).made[size_t(o)] > 0) { best = d; made = i.Sum(12).made[size_t(o)]; } if (best < 1e9) std::printf(" %s %.1fkm %d", SpecOf(c).name, best / 1000, made); }
		double a, b, c, d;
		const int park = Plots(*w, t, 90, 70, 6, 1.0, &a), hall = Plots(*w, t, 56, 36, 3, 1.0, &b), stage = Plots(*w, t, 44, 58, 3, 1.0, &c), field = Plots(*w, t, 130, 100, 4, 1.15, &d);
		const int hall_small = Plots(*w, t, 45, 29, 3, 1.0, &b), park_small = Plots(*w, t, 72, 56, 6, 1.0, &a), field_small = Plots(*w, t, 104, 80, 4, 1.15, &d);
		std::vector<int> pulls; for (auto &[n, s] : w->Stops()->all) if (s.town == id && s.pull > 0) pulls.push_back(s.pull);
		std::sort(pulls.begin(), pulls.end());
		std::printf(" PULL %zu stations middle %d most %d", pulls.size(), pulls.empty() ? 0 : pulls[pulls.size() / 2], pulls.empty() ? 0 : pulls.back());
		std::printf(" PLOTS park %d %d hall %d %d theatre %d stadium %d %d\n", park, park_small, hall, hall_small, stage, field, field_small);
	}
	return 0;
}
