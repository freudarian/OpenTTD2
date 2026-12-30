// Trial only: how beautiful are the lines that companies really built, and what the straight way beside it would give. rv_scenic file
#include "../tests/common.h"
#include "pool.h"
#include "rv/save.h"
#include "rv/town.h"
#include "rv/rival.h"
#include "rv/woods.h"
#include <fstream>
static rv::Pool pool;
static void Work(int count, const std::function<void(int)> &work) { pool.Do(count, work); }
int main(int count, char **args)
{
	if (count < 2) return 1;
	std::ifstream in(args[1], std::ios::binary);
	const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), {});
	std::string why;
	auto world = Unpack(bytes, Work, why);
	if (!world) { std::printf("cannot be loaded: %s\n", why.c_str()); return 1; }
	const World &w = *world;
	const MapPlan &m = *w.Map();
	const auto woods = w.Trees();
	/* Water, wood and hills, each 0 to 1, seen from one place. Not in a tunnel. */
	auto look = [&](Vec2 p, double *part) {
		double wet = 0; int trees = woods ? woods->Count(p, 100) : 0; double low = 1e9, high = -1e9;
		for (int k = 0; k < 16; k++) for (double r : {60.0, 150.0, 300.0}) {
			const Vec2 q = p + Vec2{std::cos(k * M_PI / 8), std::sin(k * M_PI / 8)} * r;
			const double h = m.Height(q.x, q.y); low = std::min(low, h); high = std::max(high, h);
			if (m.Water(q.x, q.y) > h + 0.2) wet += r < 100 ? 0.2 : r < 200 ? 0.12 : 0.06;
		}
		part[0] = std::min(1.0, wet); part[1] = std::min(1.0, trees / 60.0); part[2] = std::clamp((high - low - 15) / 60, 0.0, 1.0);
	};
	std::map<uint32_t, bool> none;
	for (auto &[id, r] : w.Others().all) for (const RivalLine &l : r.lines) {
		if (l.cargo != Cargo::People || (l.kind != RivalLine::Kind::Train && l.kind != RivalLine::Kind::Coach)) continue;
		const double far = (l.at[0] - l.at[1]).Length();
		if (far < 1000) continue;
		double sum[3]{}, part[3], all = 0, score = 0; int n = 0;
		std::vector<Vec2> way = l.track;
		if (way.size() < 3) { way.clear(); for (int k = 0; k <= int(far / 100); k++) way.push_back(l.at[0] + (l.at[1] - l.at[0]) * (k * 100 / far)); }
		for (Vec2 p : way) { look(p, part); for (int k = 0; k < 3; k++) sum[k] += part[k]; score += std::min(1.0, part[0] + part[1] * 0.6 + part[2] * 0.6); n++; }
		std::printf("LINE %s %.1fkm points %d%s water %.2f wood %.2f hills %.2f score %.2f\n", l.kind == RivalLine::Kind::Train ? "train" : "coach", far / 1000, n, l.track.size() < 3 ? " straight" : "", sum[0] / n, sum[1] / n, sum[2] / n, score / n);
		(void)all;
	}
	return 0;
}
