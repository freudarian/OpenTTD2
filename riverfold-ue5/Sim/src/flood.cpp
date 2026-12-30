// Riverfold: shores that move, and floods.
#include "rv/flood.h"
#include "rv/safe.h"
#include <algorithm>
#include <map>
#include <set>
#include <unordered_map>

namespace rv {

static constexpr int SIDE[4][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
static int TileAt(int metre) { return (metre + REGION_HALF) >> 6; }
static size_t CellAt(int x, int y) { return size_t(((y + REGION_HALF) & (TILE - 1)) * TILE + ((x + REGION_HALF) & (TILE - 1))); }

/* ---------------------------------------------------------------- After a brush */

void Terrain::Shore(const Parallel &parallel, std::vector<FloodFront> &fronts, std::vector<LandChange> &log)
{
	/* Tiles where water can matter: somewhere below the sea, or with rivers, lakes or canals around. */
	std::vector<LandChange> here;
	for (const LandChange &c : log) {
		const LandRect r = TileRect(c.tile);
		bool near = std::any_of(c.after->height.begin(), c.after->height.end(), [](float z) { return z < 0; }) || (this->map && this->map->MayBeWet(r.x0 - 1, r.y0 - 1, TILE + 2));
		for (int dy = -1; dy <= 1 && !near; dy++) for (int dx = -1; dx <= 1 && !near; dx++) if (const TilePtr t = this->Find(c.tile % TILE_COUNT + dx, c.tile / TILE_COUNT + dy)) near = t->water != nullptr;
		if (near) here.push_back(c);
	}
	if (here.empty()) return;
	/* A hole that was dug below the level of water far away stays dry. */
	std::vector<std::shared_ptr<LandTile>> made(here.size());
	parallel(int(here.size()), [&](int n) {
		const LandChange &c = here[size_t(n)];
		const LandRect r = TileRect(c.tile);
		std::shared_ptr<LandTile::Levels> water;
		for (int i = 0; i < TILE * TILE; i++) {
			const float now = c.after->height[size_t(i)];
			const float level = c.after->water ? (*c.after->water)[size_t(i)] : LandTile::BY_MAP;
			/* Land that comes up out of a flood is dry from then on, also when it is dug again. */
			if (level != LandTile::BY_MAP && level != LandTile::DRY && c.before && c.before->height[size_t(i)] < level && now >= level) {
				if (!water) water = std::make_shared<LandTile::Levels>(*c.after->water);
				(*water)[size_t(i)] = LandTile::DRY;
				continue;
			}
			if (level != LandTile::BY_MAP || (c.before && c.before->height[size_t(i)] <= now)) continue;
			const double x = r.x0 + i % TILE, y = r.y0 + i / TILE;
			const auto natural = [&](double ground) { return this->map ? this->map->Water(x, y, ground) != NO_WATER : ground < 0; };
			if (!natural(now)) continue;
			const double old = c.before ? c.before->height[size_t(i)] : this->Generated(x, y);
			if (old <= now || natural(old)) continue;
			if (!water) { water = std::make_shared<LandTile::Levels>(); if (c.after->water) *water = *c.after->water; else water->fill(LandTile::BY_MAP); }
			(*water)[size_t(i)] = LandTile::DRY;
		}
		if (!water) return;
		made[size_t(n)] = std::make_shared<LandTile>(*c.after);
		made[size_t(n)]->water = water;
	});
	for (size_t n = 0; n < here.size(); n++) if (made[n]) this->Put(here[n].tile, made[n], log);

	/* Low land right beside water. */
	std::vector<std::vector<FloodFront>> found(here.size());
	parallel(int(here.size()), [&](int n) {
		const LandChange &c = here[size_t(n)];
		const LandRect r = TileRect(c.tile);
		for (int i = 0; i < TILE * TILE; i++) {
			const float now = c.after->height[size_t(i)];
			if (c.before && c.before->height[size_t(i)] <= now) continue;
			const int x = r.x0 + i % TILE, y = r.y0 + i / TILE;
			if (this->Water(x, y, now) != NO_WATER) continue;
			double level = NO_WATER;
			for (auto [dx, dy] : SIDE) if (const double w = this->Water(x + dx, y + dy, this->Sample(x + dx, y + dy)); w > now + FLOOD_DEPTH) level = std::max(level, w);
			if (level == NO_WATER) continue;
			const FloodFront f{int32_t((y + REGION_HALF) / FLOOD_BLOCK * FLOOD_BLOCKS + (x + REGION_HALF) / FLOOD_BLOCK), float(level)};
			if (found[size_t(n)].empty() || found[size_t(n)].back() != f) found[size_t(n)].push_back(f);
		}
	});
	for (const auto &list : found) fronts.insert(fronts.end(), list.begin(), list.end());
	std::sort(fronts.begin(), fronts.end());
	fronts.erase(std::unique(fronts.begin(), fronts.end()), fronts.end());
}

void Terrain::Refill(const std::vector<int> &tiles, std::vector<FloodFront> &fronts) const
{
	auto placed = [&](int x, int y) {
		if (std::abs(x) >= this->half.x || std::abs(y) >= this->half.y) return NO_WATER;
		const TilePtr t = this->Find(TileAt(x), TileAt(y));
		const float level = t && t->water ? (*t->water)[CellAt(x, y)] : LandTile::DRY;
		return level == LandTile::BY_MAP || level == LandTile::DRY || level <= t->height[CellAt(x, y)] ? NO_WATER : double(level);
	};
	for (int number : tiles) {
		const LandRect r = TileRect(number);
		/* Only at the edges: inside, the whole tile came back as it was. */
		for (int i = 0; i < 4 * TILE; i++) {
			const int side = i / TILE, k = i % TILE;
			const int x = r.x0 + (side == 0 ? 0 : side == 1 ? TILE - 1 : k), y = r.y0 + (side == 2 ? 0 : side == 3 ? TILE - 1 : k);
			const double level = placed(x + SIDE[side][0], y + SIDE[side][1]), z = this->Sample(x, y);
			if (level > z + FLOOD_DEPTH && this->Water(x, y, z) == NO_WATER) fronts.push_back({int32_t((y + REGION_HALF) / FLOOD_BLOCK * FLOOD_BLOCKS + (x + REGION_HALF) / FLOOD_BLOCK), float(level)});
		}
	}
	std::sort(fronts.begin(), fronts.end());
	fronts.erase(std::unique(fronts.begin(), fronts.end()), fronts.end());
}

float Terrain::Falls(int32_t block, float level) const
{
	const Vec2 p = MiddleOf(block);
	for (int y = -FLOOD_BLOCK; y <= FLOOD_BLOCK; y += FLOOD_BLOCK) for (int x = -FLOOD_BLOCK; x <= FLOOD_BLOCK; x += FLOOD_BLOCK) {
		if (std::abs(p.x + x) >= this->half.x || std::abs(p.y + y) >= this->half.y) continue;
		if (const double w = this->Water(p.x + x, p.y + y); w != NO_WATER) level = std::min(level, float(w));
	}
	return level;
}

/* ---------------------------------------------------------------- Water runs on */

std::vector<FloodFront> Terrain::Spread(const std::vector<FloodFront> &fronts, int32_t &left, std::vector<LandChange> &log)
{
	struct Open { TilePtr old; std::shared_ptr<LandTile> now; std::shared_ptr<LandTile::Levels> water; };
	std::map<int, Open> open;
	auto tile = [&](int x, int y) -> Open & {
		const int number = TileAt(y) * TILE_COUNT + TileAt(x);
		auto [at, fresh] = open.try_emplace(number);
		if (fresh) at->second.old = this->Find(TileAt(x), TileAt(y));
		return at->second;
	};
	auto inside = [&](int x, int y) { return std::abs(x) < this->half.x - 2 && std::abs(y) < this->half.y - 2; };
	auto ground = [&](int x, int y) { const Open &o = tile(x, y); return o.old ? double(o.old->height[CellAt(x, y)]) : this->Generated(x, y); };
	auto water = [&](int x, int y, double z) {
		const Open &o = tile(x, y);
		if (const LandTile::Levels *w = o.water ? o.water.get() : o.old ? o.old->water.get() : nullptr) if (const float level = (*w)[CellAt(x, y)]; level != LandTile::BY_MAP) return level > z ? double(level) : NO_WATER;
		return this->map ? this->map->Water(x, y, z) : z < 0 ? 0 : NO_WATER;
	};
	std::set<FloodFront> next;
	std::set<FloodFront> looked;
	for (const FloodFront &f : fronts) for (int side = -1; side < 4; side++) {
		const int bx = f.block % FLOOD_BLOCKS + (side < 0 ? 0 : SIDE[side][0]), by = f.block / FLOOD_BLOCKS + (side < 0 ? 0 : SIDE[side][1]);
		if (bx < 0 || by < 0 || bx >= FLOOD_BLOCKS || by >= FLOOD_BLOCKS || (left <= 0 && f.level > FLOOD_DEPTH)) continue;
		const FloodFront here{by * FLOOD_BLOCKS + bx, this->Falls(by * FLOOD_BLOCKS + bx, f.level)};
		if (!looked.insert(here).second) continue;
		const int x0 = bx * FLOOD_BLOCK - REGION_HALF, y0 = by * FLOOD_BLOCK - REGION_HALF;
		/* Which metres of this block can be reached from water beside them. */
		std::array<bool, FLOOD_BLOCK * FLOOD_BLOCK> low{}, wet{};
		bool any = false;
		for (int i = 0; i < FLOOD_BLOCK * FLOOD_BLOCK; i++) {
			const int x = x0 + i % FLOOD_BLOCK, y = y0 + i / FLOOD_BLOCK;
			if (!inside(x, y)) continue;
			const double z = ground(x, y);
			low[size_t(i)] = z < here.level - FLOOD_DEPTH && water(x, y, z) == NO_WATER;
			any |= low[size_t(i)];
		}
		if (!any) continue;
		std::vector<int> list;
		for (int i = 0; i < FLOOD_BLOCK * FLOOD_BLOCK; i++) if (low[size_t(i)]) for (auto [dx, dy] : SIDE) {
			const int x = x0 + i % FLOOD_BLOCK + dx, y = y0 + i / FLOOD_BLOCK + dy;
			if (wet[size_t(i)] || !inside(x, y) || water(x, y, ground(x, y)) < here.level - 0.01) continue;
			wet[size_t(i)] = true;
			list.push_back(i);
		}
		if (list.empty()) continue;
		for (size_t k = 0; k < list.size(); k++) for (auto [dx, dy] : SIDE) {
			const int x = list[k] % FLOOD_BLOCK + dx, y = list[k] / FLOOD_BLOCK + dy, i = y * FLOOD_BLOCK + x;
			if (x < 0 || y < 0 || x >= FLOOD_BLOCK || y >= FLOOD_BLOCK || !low[size_t(i)] || wet[size_t(i)]) continue;
			wet[size_t(i)] = true;
			list.push_back(i);
		}
		Open &o = tile(x0, y0); // Blocks never lie across two tiles.
		if (!o.water) { o.water = std::make_shared<LandTile::Levels>(); if (o.old && o.old->water) *o.water = *o.old->water; else o.water->fill(LandTile::BY_MAP); }
		for (int i : list) (*o.water)[CellAt(x0 + i % FLOOD_BLOCK, y0 + i / FLOOD_BLOCK)] = here.level;
		if (here.level > FLOOD_DEPTH) left--;
		next.insert(here);
	}
	for (auto &[number, o] : open) if (o.water) {
		auto now = this->CopyOrGenerate(number % TILE_COUNT, number / TILE_COUNT);
		now->water = o.water;
		this->Put(number, now, log);
	}
	return {next.begin(), next.end()};
}

/* ---------------------------------------------------------------- Where it goes */

/** Looks at a few points of each block, which is quick enough for a preview. @param pit Land that counts as low. */
static FloodPlan Follow(const Terrain &land, const std::vector<FloodFront> &seeds, const SafeFunction<bool(Vec2)> &pit)
{
	FloodPlan plan;
	/* One bit for each block, in squares of 16 x 16 blocks. Only asked, never gone through, so its order does not matter. */
	std::unordered_map<int32_t, std::array<uint16_t, 16>> squares;
	auto fresh = [&](int bx, int by) { uint16_t &row = squares[by / 16 * (FLOOD_BLOCKS / 16) + bx / 16][size_t(by % 16)]; const uint16_t bit = uint16_t(1 << (bx % 16)); const bool is = !(row & bit); row |= bit; return is; };
	const Vec2 half = land.Reach() - Vec2{4, 4};
	std::vector<float> levels;
	int high = 0;
	for (const FloodFront &f : seeds) {
		if (!fresh(f.block % FLOOD_BLOCKS, f.block / FLOOD_BLOCKS)) continue;
		size_t k = plan.blocks.size();
		plan.blocks.push_back(f.block); levels.push_back(f.level);
		plan.level = std::max(plan.level, double(f.level));
		for (; k < plan.blocks.size() && k <= size_t(4 * FLOOD_MOST); k++) {
			if (levels[k] > FLOOD_DEPTH && ++high > FLOOD_MOST) { plan.away = plan.wet = true; return plan; }
			for (auto [dx, dy] : SIDE) {
				const int bx = plan.blocks[k] % FLOOD_BLOCKS + dx, by = plan.blocks[k] / FLOOD_BLOCKS + dy;
				if (bx < 0 || by < 0 || bx >= FLOOD_BLOCKS || by >= FLOOD_BLOCKS) continue;
				const Vec2 p = MiddleOf(by * FLOOD_BLOCKS + bx);
				if (std::abs(p.x) > half.x || std::abs(p.y) > half.y) continue;
				double z = 1e9;
				for (int c = 0; c < 4; c++) z = std::min(z, double(land.Sample(int(p.x) - 1 + 2 * (c & 1), int(p.y) - 1 + (c & 2))));
				const bool dug = pit && pit(p);
				if (!dug && z >= levels[k] - FLOOD_DEPTH) continue;
				if (!dug && land.Water(p.x, p.y) != Terrain::NO_WATER) continue;
				const float level = land.Falls(by * FLOOD_BLOCKS + bx, levels[k]);
				if (!dug && z >= level - FLOOD_DEPTH) continue;
				if (!fresh(bx, by)) continue;
				plan.blocks.push_back(by * FLOOD_BLOCKS + bx);
				levels.push_back(level);
			}
		}
	}
	plan.wet = !plan.blocks.empty();
	return plan;
}

static std::vector<FloodFront> ByLevel(std::vector<FloodFront> list)
{
	std::sort(list.begin(), list.end(), [](const FloodFront &a, const FloodFront &b) { return a.level != b.level ? a.level > b.level : a.block < b.block; });
	return list;
}

FloodPlan FloodAhead(const Terrain &land, const Flood &flood) { return Follow(land, ByLevel(flood.fronts), {}); }

FloodPlan FloodIf(const Terrain &land, Vec2 p, double radius)
{
	/* The highest water in or beside the circle comes in. */
	radius = std::clamp(radius, 1.0, 400.0);
	const int step = std::max(2, int(radius / 30));
	double level = Terrain::NO_WATER;
	Vec2 from;
	for (double y = -radius - 4; y <= radius + 4; y += step) for (double x = -radius - 4; x <= radius + 4; x += step) {
		if (x * x + y * y > (radius + 4) * (radius + 4)) continue;
		const Vec2 q = p + Vec2{x, y};
		if (std::abs(q.x) > land.Reach().x - 4 || std::abs(q.y) > land.Reach().y - 4) continue;
		if (const double w = land.Water(q.x, q.y); w > level) { level = w; from = q; }
	}
	if (level == Terrain::NO_WATER) return {};
	auto cell = [](double v) { return std::clamp((int(std::floor(v)) + REGION_HALF) / FLOOD_BLOCK, 0, FLOOD_BLOCKS - 1); };
	return Follow(land, {{cell(from.y) * FLOOD_BLOCKS + cell(from.x), float(level)}}, [&](Vec2 q) { return (q - p).Length() < radius && land.Water(q.x, q.y) == Terrain::NO_WATER; });
}

/* ---------------------------------------------------------------- For the picture */

WaterShape WaterMesh(const Terrain &land, int number)
{
	WaterShape out;
	const TilePtr tile = land.At(number);
	if (!tile || !tile->water) return out;
	const LandRect r = TileRect(number);
	const LandTile::Levels &water = *tile->water;
	auto level = [&](int i, int j) { const float v = water[size_t(j * TILE + i)]; return v == LandTile::BY_MAP || v == LandTile::DRY ? LandTile::DRY : v; };
	auto shows = [&](int i, int j) {
		/* One metre beyond the shore too, so that the land cuts the water in a smooth line. */
		const float w = level(i, j);
		if (w == LandTile::DRY) return false;
		for (int y = std::max(0, j - 1); y <= std::min(TILE - 1, j + 1); y++) for (int x = std::max(0, i - 1); x <= std::min(TILE - 1, i + 1); x++) if (tile->height[size_t(y * TILE + x)] < w) return true;
		return false;
	};
	for (int j = 0; j < TILE; j++) for (int i = 0; i < TILE;) {
		if (!shows(i, j)) { i++; continue; }
		const float z = level(i, j);
		int end = i + 1;
		while (end < TILE && shows(end, j) && std::abs(level(end, j) - z) < 0.01f) end++;
		const uint32_t first = uint32_t(out.points.size());
		for (int k = 0; k < 4; k++) { out.points.push_back({r.x0 + (k & 1 ? end : i) - 0.5, r.y0 + j + (k >> 1) - 0.5, z}); out.flow.push_back({}); }
		for (uint32_t k : {0u, 1u, 2u, 2u, 1u, 3u}) out.indices.push_back(first + k);
		i = end;
	}
	return out;
}

} // namespace rv
