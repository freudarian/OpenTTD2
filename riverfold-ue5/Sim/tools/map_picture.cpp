// Draws a new map: rv_map FILE.ppm [seed=1] [size=8] [depth=8] [relief=1] [climate=0] [sea=25] [sides=16] [rough=50] [variety=60] [lakes=2] [rivers=2]
// [spread=0] [number=0: of towns] [dots=1] [list=FILE: towns and places] [wetlands=2] [towns=2] [trees=2] [cities=255] [pixels=1024] [names=0] [at=X,Y,METRES: a part from near by]
#include "rv/map.h"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <thread>

using namespace rv;

static void Threads(int count, const std::function<void(int)> &work)
{
	std::atomic<int> next = 0;
	std::vector<std::thread> pool;
	for (unsigned t = 0; t < std::max(1u, std::thread::hardware_concurrency()); t++) pool.emplace_back([&] { for (int i; (i = next++) < count;) work(i); });
	for (std::thread &t : pool) t.join();
}
static double Now() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

int main(int argc, char **argv)
{
	if (argc < 2) return 1;
	MapChoices c;
	int pixels = 1024;
	bool deep = false, part = false, dots = true;
	const char *list = nullptr;
	double px = 0, py = 0, metres = 0;
	for (int i = 2; i < argc; i++) {
		char *is = std::strchr(argv[i], '=');
		if (!is) continue;
		std::string key(argv[i], is);
		int v = std::atoi(is + 1);
		if (key == "seed") c.seed = uint32_t(v); else if (key == "size") { c.width = v; if (!deep) c.depth = v; } else if (key == "depth") { c.depth = v; deep = true; }
		else if (key == "relief") c.relief = Relief(v); else if (key == "climate") c.climate = Climate(v); else if (key == "sea") c.sea = uint8_t(v); else if (key == "sides") c.sea_sides = uint8_t(v);
		else if (key == "rough") c.roughness = uint8_t(v); else if (key == "variety") c.variety = uint8_t(v); else if (key == "lakes") c.lakes = Amount(v); else if (key == "rivers") c.rivers = Amount(v);
		else if (key == "wetlands") c.wetlands = Amount(v); else if (key == "towns") c.towns = Amount(v); else if (key == "trees") c.trees = Amount(v); else if (key == "cities") c.cities = uint8_t(v);
		else if (key == "pixels") pixels = v; else if (key == "at") part = std::sscanf(is + 1, "%lf,%lf,%lf", &px, &py, &metres) == 3; else if (key == "names") c.names = NameStyle(v); else if (key == "dots") dots = v; else if (key == "list") list = is + 1; else if (key == "spread") c.spread = Spread(v); else if (key == "number") c.town_number = uint16_t(v); else if (key == "snow") c.snow = uint8_t(v); else if (key == "desert") c.desert = uint8_t(v);
	}
	if (std::string why = c.Problem(); !why.empty()) { std::puts(why.c_str()); return 1; }
	double start = Now(), last = start;
	auto plan = MapPlan::Make(c, Threads, [&](const char *step, double done) { std::printf("%5.0f ms  %3.0f%%  %s\n", Now() - last, done * 100, step); last = Now(); return true; });
	double made = Now() - start, length = 0;
	int kinds[4] = {}, uses[int(Use::COUNT)] = {};
	for (const River &r : plan->Rivers()) for (size_t i = 1; i < r.points.size(); i++) length += (r.points[i].p.XY() - r.points[i - 1].p.XY()).Length();
	for (const TownPlace &t : plan->Towns()) kinds[int(t.size)]++;
	for (const Site &s : plan->Sites()) uses[int(s.use)]++;
	std::printf("%.0f ms, highest %.0f m, %zu rivers of %.0f km, %zu lakes, towns %d hamlets %d villages %d towns %d cities, digest %016llx\nplaces:", made, plan->Highest(), plan->Rivers().size(), length / 1000, plan->Lakes().size(), kinds[0], kinds[1], kinds[2], kinds[3], (unsigned long long)plan->Digest());
	for (int u : uses) std::printf(" %d", u);
	std::printf("\n");
	for (size_t i = 0; i < std::min<size_t>(plan->Towns().size(), 8); i++) std::printf("%s (%d)  ", plan->Towns()[i].name.c_str(), plan->Towns()[i].people);
	if (std::FILE *f = list ? std::fopen(list, "w") : nullptr) {
		std::fprintf(f, "# towns with river and sea, then industries\n");
		for (const TownPlace &t : plan->Towns()) std::fprintf(f, "%s, %.0f, %.0f, %d, %d, %d\n", t.name.c_str(), t.p.x, t.p.y, t.people, t.river, t.coast);
		for (const Site &s : plan->Sites()) std::fprintf(f, "site, %.0f, %.0f, %d\n", s.p.x, s.p.y, int(s.use));
		std::fclose(f);
	}
	int high = part ? pixels : pixels * c.depth / c.width;
	start = Now();
	std::vector<uint8_t> rgb = part ? plan->Picture({px - metres / 2, py - metres / 2}, {px + metres / 2, py + metres / 2}, pixels, high, Threads, false) : plan->Picture(pixels, high, Threads, dots);
	std::printf("\npicture %.0f ms\n", Now() - start);
	if (std::FILE *f = std::fopen(argv[1], "wb")) { std::fprintf(f, "P6\n%d %d\n255\n", pixels, high); std::fwrite(rgb.data(), 1, rgb.size(), f); std::fclose(f); }
	return 0;
}
