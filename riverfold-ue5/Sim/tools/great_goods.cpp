// Trial only: for how many towns of a new map something raw and something made comes from within 12 km. climate=0 size=16
#include "../tests/common.h"
#include "rv/town.h"
#include <cstring>
static int Arg(int c, char **a, const char *n, int o) { size_t l = std::strlen(n); for (int i = 1; i < c; i++) if (!std::strncmp(a[i], n, l) && a[i][l] == '=') return std::atoi(a[i] + l + 1); return o; }
int main(int count, char **args)
{
	const Parallel one = [](int n, const std::function<void(int)> &work) { for (int i = 0; i < n; i++) work(i); };
	const int climate = Arg(count, args, "climate", 0), size = Arg(count, args, "size", 16);
	static const std::vector<Cargo> raw[4] = {{Cargo::Stone, Cargo::Wood}, {Cargo::Stone, Cargo::Wood}, {Cargo::Planks}, {Cargo::Buttons}}, fine[4] = {{Cargo::Planks, Cargo::Steel}, {Cargo::Goods, Cargo::Paper}, {Cargo::Copper}, {Cargo::Kites}};
	for (int seed = 1; seed <= 4; seed++) {
		MapChoices c; c.seed = uint32_t(seed); c.width = c.depth = size; c.climate = Climate(climate);
		NewGame g; g.map = MapPlan::Make(c, one); g.settings[Setting::Climate] = climate; g.settings[Setting::Rivals] = 0;
		World w(g, one);
		int towns = 0, near6 = 0, near8 = 0, have[2]{}; std::vector<double> far[2]; std::map<std::string, int> names;
		for (auto &[id, t] : w.Cities()->list) if (t.people >= 800) {
			towns++;
			double quarry = 1e9; for (auto &[n, i] : w.Money()->industries) if (SlotsOf(i.kind).Out(Cargo::Stone) >= 0) quarry = std::min(quarry, (i.site->Middle() - t.Centre()).Length());
			near6 += quarry < 3000; near8 += quarry < 4000;
			for (int k = 0; k < 2; k++) { double best = 12000; Cargo what = NOTHING; for (Cargo x : (k ? fine : raw)[climate]) for (auto &[n, i] : w.Money()->industries) if (SlotsOf(i.kind).Out(x) >= 0) if (const double d = (i.site->Middle() - t.Centre()).Length(); d < best) { best = d; what = x; } if (what != NOTHING) { have[k]++; far[k].push_back(best); names[SpecOf(what).name]++; } }
		}
		std::printf("climate %d size %d seed %d towns of 800 %d, raw %d, made %d; middle distance", climate, size, seed, towns, have[0], have[1]);
		for (auto &f : far) { std::sort(f.begin(), f.end()); std::printf(" %.1f km", f.empty() ? 0 : f[f.size() / 2] / 1000); }
		for (auto &[n, k] : names) std::printf(", %s %d", n.c_str(), k);
		std::printf("; a quarry within 3 km %d, 4 km %d\n", near6, near8);
	}
}
