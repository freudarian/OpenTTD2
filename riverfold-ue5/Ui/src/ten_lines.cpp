#include "rvui/ten_lines.h"
#include <algorithm>
#include <cmath>

namespace rvui {

using namespace rv;

std::vector<TenLine> TenLines(const Terrain &land, const Network &net, const Surroundings &around, Vec2 town)
{
	std::vector<TenLine> found;
	const auto middle = [](const TenLine &l) { return Vec2{(l.draft.ax + l.draft.bx) / 2000.0, (l.draft.ay + l.draft.by) / 2000.0}; };
	int need[2][2] = {{3, 3}, {2, 2}}; // Of roads and tracks: beside houses, through woods.
	for (double far = 150; far < 2500 && found.size() < 10; far += 60) for (int k = 0; k < 48 && found.size() < 10; k++)
	{
		const double turn = k * 6.283185307 / 48, way = turn + (k % 4) * 0.785398163; // Out of the town, past it and between.
		const Vec2 at = town + Vec2{std::cos(turn), std::sin(turn)} * far;
		if (std::any_of(found.begin(), found.end(), [&](const TenLine &l) { return (middle(l) - at).Length() < 200; })) continue;
		for (const Kind kind : {Kind::Track, Kind::Road})
		{
			int(&open)[2] = need[kind == Kind::Track];
			if (!open[0] && !open[1]) continue;
			const Vec2 half = Vec2{std::cos(way), std::sin(way)} * (kind == Kind::Track ? 80 : 55);
			TenLine line;
			line.draft.kind = kind;
			line.draft.ax = int32_t((at.x - half.x) * 1000); line.draft.ay = int32_t((at.y - half.y) * 1000); line.draft.bx = int32_t((at.x + half.x) * 1000); line.draft.by = int32_t((at.y + half.y) * 1000);
			const Vec2 reach{40, 40};
			if (around.buildings) around.buildings->Any(at - reach, at + reach, [&](const Building &) { line.houses++; return false; });
			if (!(open[0] && line.houses >= 3) && !open[1]) continue;
			const Plan plan = MakePlan(land, net, {}, line.draft, &around);
			line.trees = plan.trees;
			const int sort = open[1] && line.trees >= 10 ? 1 : 0;
			if (!plan.ok || plan.bridge_length > 0 || !open[sort] || (sort == 0 && line.houses < 3)) continue;
			open[sort]--;
			found.push_back(line);
			break;
		}
	}
	std::sort(found.begin(), found.end(), [&](const TenLine &a, const TenLine &b) { const Vec2 p = middle(a) - town, q = middle(b) - town; return std::atan2(p.y, p.x) < std::atan2(q.y, q.x); });
	return found;
}

} // namespace rvui
