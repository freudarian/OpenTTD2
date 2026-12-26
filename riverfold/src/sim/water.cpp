/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file water.cpp Where ships can sail, and the way over water. */

#include "water.h"
#include "world.h"

#include <algorithm>
#include <limits>
#include <queue>
#include <unordered_set>

namespace rf {

static constexpr int SIDE = WaterMap::SIDE;
static constexpr double BLOCK = SIDE * rules::WATER_CELL;

double Canal::LevelAt(double at) const
{
	double level = this->level;
	for (const CanalLock &lock : this->locks) {
		if (at >= lock.at) level = lock.after;
	}
	return level;
}

WaterPlace Canal::At(CanalID id, double at) const { return {this->shape->alignment.AtStation(at).pos.Flat(), this->LevelAt(at), id, at}; }

/* ---- Squares. ---- */

void WaterMap::Forget(const World &world, Vec2 pos)
{
	if (this->blocks.empty()) return;
	const int across = static_cast<int>(world.Ground().SizeX() / BLOCK) + 1;
	/* A square looks a bit beyond its edge. */
	for (double dx : {-rules::SHIP_ROOM, rules::SHIP_ROOM}) {
		for (double dz : {-rules::SHIP_ROOM, rules::SHIP_ROOM}) {
			const int bx = static_cast<int>((pos.x + dx) / BLOCK), bz = static_cast<int>((pos.z + dz) / BLOCK);
			this->blocks.erase(static_cast<uint32_t>(std::max(bz, 0)) * static_cast<uint32_t>(across) + static_cast<uint32_t>(std::max(bx, 0)));
		}
	}
}

const WaterMap::Block &WaterMap::GetBlock(const World &world, int bx, int bz) const
{
	const int across = static_cast<int>(world.Ground().SizeX() / BLOCK) + 1;
	std::shared_ptr<const Block> &known = this->blocks[static_cast<uint32_t>(bz) * static_cast<uint32_t>(across) + static_cast<uint32_t>(bx)];
	if (known != nullptr) return *known;

	auto block = std::make_shared<Block>();
	block->patches.fill(0);
	const Land &land = world.GetLand();
	const Terrain &ground = world.Ground();
	auto water_at = [&](Vec2 p) -> std::optional<double> {
		if (p.x < rules::WATER_CELL || p.z < rules::WATER_CELL || p.x > ground.SizeX() - rules::WATER_CELL || p.z > ground.SizeZ() - rules::WATER_CELL) return std::nullopt;
		const std::optional<double> water = land.WaterAt(p);
		if (!water || world.IsLocked(ground.Index(static_cast<int>(std::lround(p.x / Terrain::SPACING)), static_cast<int>(std::lround(p.z / Terrain::SPACING))))) return std::nullopt;
		return water;
	};
	for (int i = 0; i < SIDE * SIDE; i++) {
		block->levels[i] = std::numeric_limits<float>::quiet_NaN();
		const Vec2 p = Middle(bx * SIDE + i % SIDE, bz * SIDE + i / SIDE);
		const std::optional<double> level = water_at(p);
		if (!level) continue;
		const Vec2 around[] = {{rules::SHIP_ROOM, 0}, {-rules::SHIP_ROOM, 0}, {0, rules::SHIP_ROOM}, {0, -rules::SHIP_ROOM}};
		const bool fits = std::all_of(std::begin(around), std::end(around), [&](Vec2 d) {
			const std::optional<double> beside = water_at(p + d);
			return beside && std::abs(*beside - *level) <= rules::WATER_STEP;
		});
		if (fits) block->levels[i] = static_cast<float>(*level);
	}

	/* What belongs together? */
	std::vector<int> open;
	for (int i = 0; i < SIDE * SIDE; i++) {
		if (std::isnan(block->levels[i]) || block->patches[i] != 0 || block->list.size() == 255) continue;
		const uint8_t number = static_cast<uint8_t>(block->list.size() + 1);
		Vec2 sum;
		int count = 0;
		block->patches[i] = number;
		open.assign(1, i);
		while (!open.empty()) {
			const int at = open.back();
			open.pop_back();
			const int x = at % SIDE, z = at / SIDE;
			sum = sum + Middle(bx * SIDE + x, bz * SIDE + z);
			count++;
			for (const auto &[dx, dz] : {std::pair{1, 0}, {-1, 0}, {0, 1}, {0, -1}}) {
				if (x + dx < 0 || z + dz < 0 || x + dx >= SIDE || z + dz >= SIDE) continue;
				const int next = at + dx + dz * SIDE;
				if (std::isnan(block->levels[next]) || block->patches[next] != 0 || std::abs(block->levels[next] - block->levels[at]) > rules::WATER_STEP) continue;
				block->patches[next] = number;
				open.push_back(next);
			}
		}
		block->list.push_back({sum * (1.0 / count), i});
	}
	known = std::move(block);
	return *known;
}

std::optional<double> WaterMap::LevelOf(const World &world, int x, int z) const
{
	if (x < 0 || z < 0 || x * rules::WATER_CELL >= world.Ground().SizeX() || z * rules::WATER_CELL >= world.Ground().SizeZ()) return std::nullopt;
	const float level = this->GetBlock(world, x / SIDE, z / SIDE).levels[z % SIDE * SIDE + x % SIDE];
	return std::isnan(level) ? std::nullopt : std::optional<double>(level);
}

std::optional<WaterPlace> WaterMap::Nearest(const World &world, Vec2 pos, double reach) const
{
	std::optional<WaterPlace> best;
	double nearest = reach;
	for (int z = CellOf(pos.z - reach); z <= CellOf(pos.z + reach); z++) {
		for (int x = CellOf(pos.x - reach); x <= CellOf(pos.x + reach); x++) {
			const Vec2 p = Middle(x, z);
			if (Distance(p, pos) > nearest || (best && Distance(p, pos) == nearest)) continue;
			const std::optional<double> level = this->LevelOf(world, x, z);
			if (!level) continue;
			nearest = Distance(p, pos);
			best = WaterPlace{p, *level};
		}
	}
	return best;
}

std::optional<WaterPlace> NearestInCanal(const World &world, Vec2 pos, double reach)
{
	std::optional<WaterPlace> best;
	double nearest = reach;
	for (const auto &[id, canal] : world.Canals()) {
		const double length = canal.Length();
		for (double at = 0;; at += 4) {
			at = std::min(at, length);
			const Vec2 p = canal.shape->alignment.AtStation(at).pos.Flat();
			const double d = Distance(p, pos);
			if (d < nearest) {
				nearest = d;
				best = canal.At(id, at);
			}
			if (at >= length) break;
			/* Do not look closely at what is far away. */
			if (d > reach + 40) at += std::floor((d - reach) / 8) * 4;
		}
	}
	return best;
}

/* ---- Finding a way. ---- */

/**
 * First it finds a way over patches of water and canals, and then over the squares of those patches. The way over
 * squares is pulled straight, and its corners are rounded.
 */
class WaterSearch {
public:
	WaterSearch(const World &world, const WaterMap &map) : world(world), map(map) {}

	WaterPath Run(const WaterPlace &from, const std::vector<WaterPlace> &goals)
	{
		WaterPath path;
		const std::optional<uint64_t> start = this->NodeOf(from);
		if (!start) return path;
		this->FindLinks();
		for (size_t i = 0; i < goals.size(); i++) {
			if (const std::optional<uint64_t> node = this->NodeOf(goals[i])) this->goals.emplace(*node, i);
		}
		if (this->goals.empty()) return path;
		if (!this->Search(*start, from, goals, path.target)) return path;

		path.found = true;
		const WaterPlace &goal = goals[path.target];
		path.points.push_back(from);
		/* Canals in between, with the places where the way enters and leaves them. */
		for (size_t i = 0; i < this->way.size(); i++) {
			const Step &step = this->way[i];
			const bool last = i + 1 == this->way.size();
			if (IsCanal(step.node)) {
				this->Along(path.points, CanalOf(step.node), i == 0 ? from.at : step.enter.at, last ? goal.at : this->way[i + 1].leave.at);
				continue;
			}
			size_t end = i;
			while (end + 1 < this->way.size() && !IsCanal(this->way[end + 1].node)) end++;
			const WaterPlace &to = end + 1 == this->way.size() ? goal : this->way[end + 1].leave;
			if (!this->Sail(path.points, i, end, to)) return {};
			i = end;
		}
		for (size_t i = 1; i < path.points.size(); i++) path.length += Distance(path.points[i - 1].pos, path.points[i].pos);
		return path;
	}

private:
	/** Connection between a canal and other water. */
	struct Link {
		uint64_t node;    ///< Where it leads to.
		WaterPlace leave; ///< Here.
		WaterPlace enter; ///< There.
	};
	struct Step {
		uint64_t node;
		WaterPlace leave; ///< Place in the step before, where it goes over to this one.
		WaterPlace enter;
	};
	struct Visit {
		double cost;
		uint64_t parent;
		WaterPlace leave, enter;
		bool done = false;
	};
	struct Entry {
		double cost;
		uint64_t node;
		bool operator<(const Entry &other) const { return this->cost != other.cost ? this->cost > other.cost : this->node > other.node; }
	};

	static constexpr uint64_t CANAL = uint64_t{1} << 63;

	const World &world;
	const WaterMap &map;
	std::map<uint64_t, size_t> goals;
	std::unordered_map<uint64_t, std::vector<Link>> links;
	std::vector<Step> way;

	static bool IsCanal(uint64_t node) { return (node & CANAL) != 0; }
	static CanalID CanalOf(uint64_t node) { return static_cast<CanalID>(node & ~CANAL); }
	static uint64_t Node(int bx, int bz, uint8_t patch) { return static_cast<uint64_t>(bz) << 32 | static_cast<uint64_t>(bx) << 8 | patch; }
	static int BlockX(uint64_t node) { return static_cast<int>(node >> 8 & 0xFFFFFF); }
	static int BlockZ(uint64_t node) { return static_cast<int>(node >> 32 & 0xFFFFFF); }

	std::optional<uint64_t> NodeOf(const WaterPlace &p) const
	{
		if (p.canal != INVALID_ID) return this->world.Canals().contains(p.canal) ? std::optional(CANAL | p.canal) : std::nullopt;
		if (!this->map.LevelAt(this->world, p.pos)) return std::nullopt;
		const int x = WaterMap::CellOf(p.pos.x), z = WaterMap::CellOf(p.pos.z);
		return Node(x / SIDE, z / SIDE, this->map.GetBlock(this->world, x / SIDE, z / SIDE).patches[z % SIDE * SIDE + x % SIDE]);
	}

	void FindLinks()
	{
		for (const auto &[id, canal] : this->world.Canals()) {
			for (const auto &[end, at] : {std::pair(canal.start, 0.0), std::pair(canal.end, canal.Length())}) {
				const WaterPlace here = canal.At(id, at);
				WaterPlace there;
				if (end.canal != INVALID_ID) {
					there = this->world.Canals().at(end.canal).At(end.canal, end.at);
				} else if (end.water) {
					there = {here.pos, here.level};
				} else {
					continue;
				}
				const std::optional<uint64_t> node = this->NodeOf(there);
				if (!node) continue;
				this->links[CANAL | id].push_back({*node, here, there});
				this->links[*node].push_back({CANAL | id, there, here});
			}
		}
	}

	bool Search(uint64_t start, const WaterPlace &from, const std::vector<WaterPlace> &places, size_t &target)
	{
		std::unordered_map<uint64_t, Visit> visits;
		std::priority_queue<Entry> open;
		auto rest = [&](Vec2 p) {
			double least = 1e18;
			for (const auto &[node, i] : this->goals) least = std::min(least, Distance(p, places[i].pos));
			return least;
		};
		/* All goals in one patch or canal end in the same way, so the closest one wins. */
		constexpr uint64_t FINISH = CANAL - 1;
		auto reach = [&](uint64_t node, uint64_t parent, double cost, const WaterPlace &leave, const WaterPlace &enter) {
			auto [it, is_new] = visits.try_emplace(node, Visit{cost, parent, leave, enter});
			if (!is_new) {
				if (it->second.done || it->second.cost <= cost) return;
				it->second = {cost, parent, leave, enter};
			}
			open.push({cost + (node == FINISH ? 0 : rest(enter.pos)), node});
		};
		reach(start, start, 0, from, from);
		while (!open.empty()) {
			const uint64_t node = open.top().node;
			open.pop();
			Visit &visit = visits.at(node);
			if (visit.done) continue;
			visit.done = true;
			const Visit now = visit;
			if (node == FINISH) {
				double least = 1e18;
				for (auto [it, end] = this->goals.equal_range(now.parent); it != end; ++it) least = 0;
				if (least > 0) return false;
				const Vec2 near = visits.at(now.parent).enter.pos;
				least = 1e18;
				for (size_t i = 0; i < places.size(); i++) {
					if (this->NodeOf(places[i]) != now.parent || Distance(places[i].pos, near) >= least) continue;
					least = Distance(places[i].pos, near);
					target = i;
				}
				for (uint64_t at = now.parent;; at = visits.at(at).parent) {
					this->way.push_back({at, visits.at(at).leave, visits.at(at).enter});
					if (at == start) break;
				}
				std::reverse(this->way.begin(), this->way.end());
				return true;
			}
			if (this->goals.contains(node)) {
				double least = 1e18;
				for (const WaterPlace &p : places) {
					if (this->NodeOf(p) == node) least = std::min(least, Distance(p.pos, now.enter.pos));
				}
				reach(FINISH, node, now.cost + least, now.enter, now.enter);
			}
			if (auto it = this->links.find(node); it != this->links.end()) {
				for (const Link &link : it->second) {
					const double far = IsCanal(node) ? std::abs(link.leave.at - now.enter.at) : Distance(now.enter.pos, link.leave.pos);
					reach(link.node, node, now.cost + far + 1, link.leave, link.enter);
				}
			}
			if (IsCanal(node)) continue;

			/* The patches of the four blocks around this one. */
			const int bx = BlockX(node), bz = BlockZ(node);
			const uint8_t patch = static_cast<uint8_t>(node & 0xFF);
			const WaterMap::Block &here = this->map.GetBlock(this->world, bx, bz);
			for (const auto &[dx, dz] : {std::pair{1, 0}, {-1, 0}, {0, 1}, {0, -1}}) {
				uint8_t before = 0;
				for (int i = 0; i < SIDE; i++) {
					const int x = dx == 0 ? i : dx > 0 ? SIDE - 1 : 0, z = dz == 0 ? i : dz > 0 ? SIDE - 1 : 0;
					if (here.patches[z * SIDE + x] != patch) continue;
					const int nx = bx * SIDE + x + dx, nz = bz * SIDE + z + dz;
					const std::optional<double> level = this->map.LevelOf(this->world, nx, nz);
					if (!level || std::abs(*level - here.levels[z * SIDE + x]) > rules::WATER_STEP) continue;
					const WaterMap::Block &there = this->map.GetBlock(this->world, bx + dx, bz + dz);
					const uint8_t other = there.patches[nz % SIDE * SIDE + nx % SIDE];
					if (other == before || other == 0) continue;
					before = other;
					const WaterPlace enter{there.list[other - 1u].middle, *level};
					reach(Node(bx + dx, bz + dz, other), node, now.cost + Distance(now.enter.pos, enter.pos), now.enter, enter);
				}
			}
		}
		return false;
	}

	/** Follow a canal, with a stop in each lock. */
	void Along(std::vector<WaterPlace> &points, CanalID id, double from, double to) const
	{
		const Canal &canal = this->world.Canals().at(id);
		const double dir = to < from ? -1 : 1;
		std::vector<double> stops;
		for (double at = from; (to - at) * dir > 12; at += 8 * dir) stops.push_back(at);
		stops.push_back(to);
		double last = from;
		auto add = [&](double at) {
			for (size_t i = 0; i < canal.locks.size(); i++) {
				const CanalLock &lock = canal.locks[dir > 0 ? i : canal.locks.size() - 1 - i];
				if ((lock.at - last) * dir <= 0 || (at - lock.at) * dir < 0) continue;
				WaterPlace p = canal.At(id, lock.at);
				p.level = dir > 0 ? lock.before : lock.after;
				points.push_back(p);
				p.level = dir > 0 ? lock.after : lock.before;
				points.push_back(p);
			}
			last = at;
			points.push_back(canal.At(id, at));
		};
		for (double at : stops) add(at);
	}

	bool IsClear(Vec2 a, Vec2 b) const
	{
		const double length = Distance(a, b);
		const int steps = static_cast<int>(length / 4) + 1;
		std::optional<double> before = this->map.LevelAt(this->world, a);
		for (int i = 1; i <= steps && before; i++) {
			const std::optional<double> level = this->map.LevelAt(this->world, a + (b - a) * (static_cast<double>(i) / steps));
			if (!level || std::abs(*level - *before) > 0.05) return false;
			before = level;
		}
		return before.has_value();
	}

	/** Go over natural water, from the last point to a place, through some steps of the way. */
	bool Sail(std::vector<WaterPlace> &points, size_t first, size_t last, const WaterPlace &to) const
	{
		const WaterPlace from = points.back();
		std::unordered_set<uint64_t> allowed;
		for (size_t i = first; i <= last; i++) {
			const uint64_t node = this->way[i].node;
			for (int dz = -1; dz <= 1; dz++) {
				for (int dx = -1; dx <= 1; dx++) allowed.insert(Node(std::max(0, BlockX(node) + dx), std::max(0, BlockZ(node) + dz), 0));
			}
		}
		struct Cell {
			double cost;
			uint32_t parent;
			bool done;
		};
		auto key = [](int x, int z) { return static_cast<uint32_t>(z) << 16 | static_cast<uint32_t>(x); };
		const int gx = WaterMap::CellOf(to.pos.x), gz = WaterMap::CellOf(to.pos.z);
		auto rest = [&](int x, int z) {
			const int dx = std::abs(x - gx), dz = std::abs(z - gz);
			return std::max(dx, dz) + 0.41421356 * std::min(dx, dz);
		};
		std::unordered_map<uint32_t, Cell> cells;
		std::priority_queue<Entry> open;
		const uint32_t start = key(WaterMap::CellOf(from.pos.x), WaterMap::CellOf(from.pos.z)), goal = key(gx, gz);
		cells.emplace(start, Cell{0, start, false});
		open.push({0, start});
		while (!open.empty()) {
			const uint32_t at = static_cast<uint32_t>(open.top().node);
			open.pop();
			Cell &cell = cells.at(at);
			if (cell.done) continue;
			cell.done = true;
			if (at == goal) break;
			const double cost = cell.cost;
			const int x = static_cast<int>(at & 0xFFFF), z = static_cast<int>(at >> 16);
			const std::optional<double> level = this->map.LevelOf(this->world, x, z);
			auto can_go = [&](int dx, int dz) {
				if (x + dx < 0 || z + dz < 0 || !allowed.contains(Node((x + dx) / SIDE, (z + dz) / SIDE, 0))) return false;
				const std::optional<double> next = this->map.LevelOf(this->world, x + dx, z + dz);
				return next && level && std::abs(*next - *level) <= rules::WATER_STEP;
			};
			for (int dz = -1; dz <= 1; dz++) {
				for (int dx = -1; dx <= 1; dx++) {
					if ((dx == 0 && dz == 0) || !can_go(dx, dz) || (dx != 0 && dz != 0 && (!can_go(dx, 0) || !can_go(0, dz)))) continue;
					const double after = cost + (dx != 0 && dz != 0 ? 1.41421356 : 1);
					auto [it, is_new] = cells.try_emplace(key(x + dx, z + dz), Cell{after, at, false});
					if (!is_new) {
						if (it->second.done || it->second.cost <= after) continue;
						it->second = {after, at, false};
					}
					open.push({after + rest(x + dx, z + dz), it->first});
				}
			}
		}
		if (auto it = cells.find(goal); it == cells.end() || !it->second.done) return false;

		std::vector<Vec2> line{to.pos};
		for (uint32_t at = cells.at(goal).parent; at != start && goal != start; at = cells.at(at).parent) line.push_back(WaterMap::Middle(static_cast<int>(at & 0xFFFF), static_cast<int>(at >> 16)));
		line.push_back(from.pos);
		std::reverse(line.begin(), line.end());

		/* Pull it straight: go on to the last point in sight. Look twice as far each time, and then back. */
		std::vector<Vec2> corners{line[0]};
		for (size_t i = 0; i + 1 < line.size();) {
			size_t good = i + 1, bad = line.size();
			for (size_t far = 2; i + far < line.size(); far *= 2) {
				if (!this->IsClear(line[i], line[i + far])) {
					bad = i + far;
					break;
				}
				good = i + far;
			}
			while (bad - good > 1) {
				const size_t middle = (good + bad) / 2;
				(this->IsClear(line[i], line[middle]) ? good : bad) = middle;
			}
			corners.push_back(line[good]);
			i = good;
		}

		auto add = [&](Vec2 p) {
			const std::optional<double> level = this->map.LevelAt(this->world, p);
			points.push_back({p, level.value_or(points.back().level)});
		};
		for (size_t i = 1; i + 1 < corners.size(); i++) {
			const Vec2 before = corners[i - 1] - corners[i], after = corners[i + 1] - corners[i];
			const double cut = std::min({24.0, Length(before) / 2, Length(after) / 2});
			const Vec2 a = corners[i] + before * (cut / Length(before)), b = corners[i] + after * (cut / Length(after));
			for (int k = 0; k <= 4; k++) {
				const double t = k / 4.0;
				add(a * ((1 - t) * (1 - t)) + corners[i] * (2 * t * (1 - t)) + b * (t * t));
			}
		}
		points.push_back(to);
		return true;
	}
};

WaterPath WaterMap::FindPath(const World &world, const WaterPlace &from, const std::vector<WaterPlace> &goals) const
{
	WaterPlace start = from;
	/* Something may have been built where the ship is. */
	if (start.canal == INVALID_ID && !this->LevelAt(world, start.pos)) {
		const std::optional<WaterPlace> near = this->Nearest(world, start.pos, 64);
		if (!near) return {};
		start = *near;
	}
	return WaterSearch(world, *this).Run(start, goals);
}

} // namespace rf
