// Riverfold: compares kinds of new worlds: how far towns and industries lie from each other, and how long a world takes.
// rv_worlds NAME [seeds=4] [full=1: the whole world with streets and real industries] [picture=FILE.ppm] and the choices as in rv_map.
#include "../tests/common.h"
#include <cstring>

int main(int argc, char **argv)
{
	MapChoices c;
	int seeds = 4, full = 0, first = 1;
	for (int i = 2; i < argc; i++) {
		char *is = std::strchr(argv[i], '=');
		if (!is) continue;
		const std::string key(argv[i], is);
		const int v = std::atoi(is + 1);
		if (key == "seeds") seeds = v; else if (key == "first") first = v; else if (key == "full") full = v; else if (key == "size") c.width = c.depth = v; else if (key == "relief") c.relief = Relief(v); else if (key == "climate") c.climate = Climate(v);
		else if (key == "sea") c.sea = uint8_t(v); else if (key == "sides") c.sea_sides = uint8_t(v); else if (key == "rough") c.roughness = uint8_t(v); else if (key == "variety") c.variety = uint8_t(v); else if (key == "lakes") c.lakes = Amount(v);
		else if (key == "rivers") c.rivers = Amount(v); else if (key == "wetlands") c.wetlands = Amount(v); else if (key == "towns") c.towns = Amount(v); else if (key == "industries") c.industries = Amount(v); else if (key == "trees") c.trees = Amount(v);
		else if (key == "cities") c.cities = uint8_t(v); else if (key == "snow") c.snow = uint8_t(v); else if (key == "desert") c.desert = uint8_t(v); else if (key == "spread") c.spread = Spread(v); else if (key == "number") c.town_number = uint16_t(v); else if (key == "works") c.site_number = uint16_t(v);
	}
	std::vector<double> nearest, large, ways;
	int towns = 0, near3 = 0, lone = 0, others = 0, made = 0, producers = 0, reached = 0, none = 0, nowhere = 0;
	std::map<std::string, int> missing;
	double plan_ms = 0, world_ms = 0;
	for (int s = first; s < first + seeds; s++) {
		c.seed = uint32_t(s);
		double t = Now();
		auto m = MapPlan::Make(c, Threads);
		plan_ms += Now() - t;
		/* Pieces of land, on a grid of 64 m. A river is no border: a bridge crosses it, also where its bed lies below the sea. */
		const Vec2 half = m->Half();
		const int w = int(half.x * 2 / 64), h = int(half.y * 2 / 64);
		std::vector<int> land(size_t(w) * h, -1), todo;
		for (int k = 0; k < w * h; k++) if (const Vec2 p{(k % w + .5) * 64 - half.x, (k / w + .5) * 64 - half.y}; m->Height(p.x, p.y) >= 0 || m->RiverDistance(p.x, p.y) < 130) land[size_t(k)] = -2;
		int pieces = 0;
		for (int from = 0; from < w * h; from++) if (land[size_t(from)] == -2) {
			land[size_t(from)] = pieces; todo.push_back(from);
			while (!todo.empty()) { const int at = todo.back(); todo.pop_back(); const int x = at % w, y = at / w; for (auto [a, b] : {std::pair{x - 1, y}, {x + 1, y}, {x, y - 1}, {x, y + 1}}) if (a >= 0 && b >= 0 && a < w && b < h && land[size_t(b) * w + a] == -2) { land[size_t(b) * w + a] = pieces; todo.push_back(b * w + a); } }
			pieces++;
		}
		auto on = [&](Vec2 p) { return land[size_t(std::clamp(int((p.y + half.y) / 64), 0, h - 1)) * w + std::clamp(int((p.x + half.x) / 64), 0, w - 1)]; };
		for (const TownPlace &a : m->Towns()) {
			double best = 1e9, good = 1e9;
			for (const TownPlace &b : m->Towns()) if (&a != &b && on(a.p) == on(b.p)) { const double d = (a.p - b.p).Length(); best = std::min(best, d); if (b.people >= 800) good = std::min(good, d); others += d < 5000; }
			nearest.push_back(best); if (a.people >= 800) large.push_back(good); towns++; near3 += best < 3000; lone += best > 5000;
		}
		made += int(m->Sites().size());
		if (!full) continue;
		t = Now();
		NewGame g;
		g.map = m; g.settings[Setting::FirstYear] = 1950; g.settings[Setting::Rivals] = 0;
		World world(g, Threads);
		world_ms += Now() - t;
		const auto &all = world.Money()->industries;
		for (auto &[id, i] : all) for (Cargo k : SlotsOf(i.kind).out) {
			double best = 1e9;
			const Vec2 p = i.site->Middle();
			const bool sea = UseOf(i.kind) == Use::Offshore; // By ship.
			for (auto &[n, o] : all) if (n != id && SlotsOf(o.kind).In(k) >= 0 && (sea || on(p) == on(o.site->Middle()))) best = std::min(best, (o.site->Middle() - p).Length());
			if (SpecOf(k).town) for (auto &[n, q] : world.Cities()->list) if (sea || on(p) == on(q.Centre())) best = std::min(best, (q.Centre() - p).Length());
			none += best > 1e8; if (best > 1e8) { bool sea_only = false; for (auto &[n, o] : all) sea_only |= n != id && SlotsOf(o.kind).In(k) >= 0; nowhere += !sea_only && !SpecOf(k).town; } if (best > 1e8) missing[std::string(SpecOf(i.kind).name) + ":" + SpecOf(k).name]++; producers++; reached += best < 15000; ways.push_back(best);
		}
	}
	auto part = [](std::vector<double> &v, double q) { if (v.empty()) return 0.0; std::sort(v.begin(), v.end()); return v[std::min(v.size() - 1, size_t(q * double(v.size())))] / 1000; };
	std::printf("%-22s towns %5.1f  next town km: half %4.1f  9 of 10 %6.1f  within 3 km %3d%%  between towns over 800: %4.1f, %4.1f  lone %4.1f%%  others within 5 km %4.1f  places %5.1f  map %5.0f ms", argv[1], double(towns) / seeds, part(nearest, .5), part(nearest, .9), 100 * near3 / std::max(1, towns), part(large, .5), part(large, .9), 100.0 * lone / std::max(1, towns), double(others) / std::max(1, towns), double(made) / seeds, plan_ms / seeds);
	if (full) std::printf("  cargo to a buyer km: half %4.1f  9 of 10 %6.1f  within 15 km %3d%%  world %6.0f ms", part(ways, .5), part(ways, .9), 100 * reached / std::max(1, producers), world_ms / seeds);
	if (full) { std::printf("  over water only %4.1f%%, nowhere %4.1f%%", 100.0 * (none - nowhere) / std::max(1, producers), 100.0 * nowhere / std::max(1, producers)); for (auto &[what, n] : missing) std::printf(" %s %d", what.c_str(), n); }
	std::printf("\n");
	return 0;
}
