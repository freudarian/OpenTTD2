// Riverfold: draws a town from above, to look at streets and houses without the game.
// rv_town FILE.ppm seed=7 size=8 town=1 years=0 stops=0 metres=900 pixels=1200 pattern=0 climate=0 year=1925
#include "rv/world.h"
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <thread>

using namespace rv;

static void Threads(int count, const std::function<void(int)> &work)
{
	std::atomic<int> next = 0;
	std::vector<std::thread> pool;
	for (int t = 0; t < 4; t++) pool.emplace_back([&] { for (int i; (i = next++) < count;) work(i); });
	for (std::thread &t : pool) t.join();
}
static double Now() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

int main(int count, char **words)
{
	std::map<std::string, int> v{{"seed", 7}, {"size", 8}, {"town", 1}, {"years", 0}, {"stops", 0}, {"metres", 900}, {"pixels", 1200}, {"pattern", 0}, {"climate", 0}, {"year", 1925}};
	for (int i = 2; i < count; i++) if (char *is = std::strchr(words[i], '=')) v[std::string(words[i], is)] = std::atoi(is + 1);
	if (count < 2) return 1;
	NewGame game;
	MapChoices c;
	c.seed = uint32_t(v["seed"]); c.width = c.depth = v["size"]; c.climate = Climate(v["climate"]);
	double t = Now();
	game.map = MapPlan::Make(c, Threads);
	double made = Now();
	game.towns.pattern = Pattern(v["pattern"]);
	game.settings[Setting::FirstYear] = v["year"];
	World w(game, Threads);
	std::printf("map %.0f ms, world %.0f ms, %zu towns, %zu buildings, %zu streets, %zu tiles of land\n", made - t, Now() - made, w.Cities()->list.size(), w.Cities()->buildings.Count(), w.Net()->edges.size(), w.land.EditedTiles());
	for (const auto &[id, town] : w.Cities()->list) if (id < 12) std::printf("  %2u %-20s wished %6d, people %6d, jobs %5d, %4d buildings\n", id, town.name.c_str(), game.map->Towns()[id - 1].people, town.people, town.jobs, town.buildings);
	auto found = w.Cities()->list.find(uint32_t(v["town"]));
	if (found == w.Cities()->list.end()) return 1;
	const TownData &town = found->second;
	t = Now();
	double worst = 0;
	for (int i = 0; i < v["years"] * 12 * World::MONTH; i++) {
		if (i % 300 == 0) for (int k = 0; k < v["stops"]; k++) { double a = k * 2.4; w.Service()->Visit(town.id, uint32_t(k + 1), 1, int32_t(town.x + 1000 * Cos(a) * k * 90), int32_t(town.y + 1000 * Sin(a) * k * 90), w.Money()->clock.day); }
		double one = Now();
		w.Step();
		worst = std::max(worst, Now() - one);
		w.changed.clear();
	}
	if (v["years"]) std::printf("%d years in %.0f ms, longest step %.1f ms: people %d, jobs %d, %d buildings\n%s\n", v["years"], Now() - t, worst, town.people, town.jobs, town.buildings, w.Cities()->StateOf(town, *w.Map(), w.Money()->clock.day).c_str());

	const int size = v["pixels"];
	const double metre = double(v["metres"]) / size;
	const Vec2 low = town.Centre() - Vec2{v["metres"] / 2.0, v["metres"] / 2.0};
	std::vector<uint8_t> out(size_t(size) * size * 3);
	auto trees = w.Trees();
	NetworkPtr net = w.Net();
	Threads(size, [&](int row) {
		const double y = low.y + (size - 1 - row) * metre;
		auto roads = net->Near(low.x - 20, y - 20, low.x + size * metre + 20, y + 20);
		auto near = w.Cities()->buildings.Near({low.x - 60, y - 60}, {low.x + size * metre + 60, y + 60});
		for (int col = 0; col < size; col++) {
			const Vec2 p{low.x + col * metre, y};
			const double z = w.land.Height(p.x, p.y), east = w.land.Height(p.x + 3, p.y), north = w.land.Height(p.x, p.y + 3);
			const Cover g = w.land.CoverAt(p.x, p.y, z);
			double rgb[3] = {128 + 60.0 * g.farm + 60 * g.sand, 160 + 14.0 * g.farm - 20 * g.forest, 92 + 30.0 * g.sand};
			const double light = std::clamp(1 + (z - east + z - north) * 0.10, 0.6, 1.35);
			for (double &q : rgb) q *= light;
			if (double water = w.land.Water(p.x, p.y, z); water != Terrain::NO_WATER) { rgb[0] = 84; rgb[1] = 134; rgb[2] = 170; }
			for (uint32_t id : roads) {
				const Edge &e = *net->GetEdge(id);
				double d = 1e9;
				for (size_t k = 0; k < e.line.size(); k++) if (std::abs(e.line[k].y - p.y) < 11) d = std::min(d, (e.line[k] - p).Length());
				if (d < SpecOf(e.road).half) { rgb[0] = 92; rgb[1] = 90; rgb[2] = 92; } else if (d < RulesOf(e).side && rgb[0] != 92) { rgb[0] = rgb[1] = 196; rgb[2] = 188; }
			}
			for (const BuildingPtr &b : near) {
				if (b->Distance(p) > 0) continue;
				static const double looks[5][3] = {{196, 92, 66}, {214, 130, 72}, {150, 70, 60}, {110, 118, 140}, {232, 196, 92}};
				const BuildingSpec &s = SpecOf(b->kind);
				const double *look = b->kind == BuildingKind::Square || b->kind == BuildingKind::Park ? nullptr : s.once ? looks[4] : b->floors >= 4 && s.homes ? looks[2] : s.homes == 0 ? looks[3] : s.jobs ? looks[1] : looks[0];
				double side = (p - b->p.XY()).Dot(b->Front());
				double shade = (side > 0 ? 1.08 : 0.84) * (0.92 + 0.16 * Hash01(int32_t(b->id), 1, 1));
				if (b->empty) shade *= 0.6;
				for (int k = 0; k < 3; k++) rgb[k] = look ? look[k] * shade : (b->kind == BuildingKind::Park ? (k == 1 ? 180 : 96) : 214 - 12 * k);
			}
			for (int k = 0; k < 3; k++) out[(size_t(row) * size + col) * 3 + size_t(k)] = uint8_t(std::clamp(rgb[k], 0.0, 255.0));
		}
	});
	for (const Tree &tree : trees->In(low, low + Vec2{size * metre, size * metre})) {
		int r = int(3 * tree.size / metre), x = int((tree.p.x - low.x) / metre), y = size - 1 - int((tree.p.y - low.y) / metre);
		for (int j = -r; j <= r; j++) for (int i = -r; i <= r; i++) if (i * i + j * j <= r * r && x + i >= 0 && y + j >= 0 && x + i < size && y + j < size) { uint8_t *q = &out[(size_t(y + j) * size + (x + i)) * 3]; bool lit = i - j > 0; q[0] = lit ? 74 : 58; q[1] = lit ? 122 : 98; q[2] = lit ? 62 : 52; }
	}
	FILE *f = std::fopen(words[1], "wb");
	if (!f) return 1;
	std::fprintf(f, "P6\n%d %d\n255\n", size, size);
	std::fwrite(out.data(), 1, out.size(), f);
	std::fclose(f);
	return 0;
}
