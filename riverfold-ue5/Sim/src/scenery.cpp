// Riverfold: trees and bushes. They follow from the land and the network, so they are never saved.
#include "rv/world.h"

namespace rv {

std::vector<Plant> PlantsIn(const Terrain &land, const Network &net, int x0, int y0, int size)
{
	std::vector<Plant> out;
	constexpr int STEP = 9;
	/* Whole steps from the corner of the region, so neighbouring squares fit together. */
	auto first = [](int v) { int n = v + REGION_HALF; return (n + STEP - 1) / STEP; };
	constexpr double CROWN = 14; // Below a bridge that is lower than this there is no room for a tree.
	std::vector<const Edge *> roads;
	struct Deck { Vec3 p; double room; };
	std::vector<Deck> decks;
	for (uint32_t id : net.Near(x0 - 40, y0 - 40, x0 + size + 40, y0 + size + 40)) {
		const Edge &e = *net.GetEdge(id);
		if (e.kind == Kind::Road) roads.push_back(&e);
		for (size_t k = 0; k < e.line.size(); k++) if (e.bridge[k] == uint8_t(Bed::Bridge)) decks.push_back({{e.line[k].x, e.line[k].y, e.z[k]}, TreeRoom(e.kind)});
	}
	for (int j = first(y0); j < first(y0 + size); j++) {
		for (int i = first(x0); i < first(x0 + size); i++) {
			double x = (i + 0.1 + 0.8 * Hash01(i, j, 101)) * STEP - REGION_HALF, y = (j + 0.1 + 0.8 * Hash01(i, j, 102)) * STEP - REGION_HALF;
			double ground = land.Generated(x, y);
			if (ground < 1.5) continue;
			Cover c = land.CoverAt(x, y, ground);
			double chance = c.forest * 0.9 + 0.012 + 0.05 * c.town;
			if (land.RiverDistance(x, y) < 120) chance += 0.10;
			if (Hash01(i, j, 103) > chance || land.Kept(int(std::floor(x)), int(std::floor(y))) > 20) continue;
			bool free = true;
			if (c.town > 0.3) for (const Edge *e : roads) for (size_t k = 0; k < e->line.size() && free; k += 4) free = (e->line[k] - Vec2{x, y}).Length() > 34;
			double z = land.Height(x, y);
			for (const Deck &d : decks) if (d.p.z < z + CROWN && std::abs(d.p.x - x) < d.room && std::abs(d.p.y - y) < d.room && (d.p.XY() - Vec2{x, y}).Length() < d.room) free = false;
			if (!free || z < 1.2) continue;
			double pine = SmoothStep(90, 230, z) + 0.12, pick = Hash01(i, j, 104);
			uint8_t kind = pick < pine ? 2 : Hash01(i, j, 105) < 0.18 ? 3 : Hash01(i, j, 106) < 0.55 ? 0 : 1;
			out.push_back({{x, y, z - 0.15}, float(Hash01(i, j, 107) * 2 * PI), float(0.75 + 0.6 * Hash01(i, j, 108)), kind});
		}
	}
	return out;
}

std::vector<GrownPlant> PlantsIn(const Terrain &land, const Woods &woods, int x0, int y0, int size)
{
	std::vector<GrownPlant> out;
	for (const Tree &t : woods.In({double(x0), double(y0)}, {double(x0 + size), double(y0 + size)})) {
		double z = land.Height(t.p.x, t.p.y);
		/* Somebody may have dug here since the tree came. */
		if (land.Water(t.p.x, t.p.y, z) == Terrain::NO_WATER) out.push_back({{t.p.x, t.p.y, z - 0.15}, t.turn, t.size, t.kind, t.dying});
	}
	return out;
}

uint8_t SimpleShape(TreeKind kind)
{
	switch (kind) {
		case TreeKind::Tall: case TreeKind::Birch: case TreeKind::Palm: case TreeKind::Jungle: return 1;
		case TreeKind::Pine: case TreeKind::Spruce: case TreeKind::Cone: return 2;
		case TreeKind::Bush: case TreeKind::Cactus: return 3;
		default: return 0;
	}
}

} // namespace rv
