/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file canal.cpp Canals with locks and aqueducts. Adapted from CmdBuildCanal() and CmdBuildLock() in src/water_cmd.cpp of OpenTTD. */

#include "water.h"
#include "world.h"

#include <algorithm>
#include <limits>
#include <set>

namespace rf {

static constexpr double INFINITE = std::numeric_limits<double>::infinity();

void ForSamplesOf(const World &world, const Canal &canal, double reach, const std::function<void(uint32_t, double, double)> &func)
{
	/* For each sample, only the closest place counts. All in one number, because that sorts much faster. */
	const Terrain &ground = world.Ground();
	const Alignment &line = canal.shape->alignment;
	const size_t steps = static_cast<size_t>(std::ceil(line.HorizontalLength() / 2));
	const double step = line.HorizontalLength() / static_cast<double>(steps);
	std::vector<uint64_t> samples;
	for (size_t i = 0; i <= steps; i++) {
		if (canal.StructureAt(step * static_cast<double>(i)) != StructureType::Earth) continue;
		const Vec2 p = line.AtStation(step * static_cast<double>(i)).pos.Flat();
		const int x1 = std::min(ground.SamplesX() - 1, static_cast<int>((p.x + reach) / Terrain::SPACING)), z1 = std::min(ground.SamplesZ() - 1, static_cast<int>((p.z + reach) / Terrain::SPACING));
		for (int z = std::max(0, static_cast<int>(std::ceil((p.z - reach) / Terrain::SPACING))); z <= z1; z++) {
			for (int x = std::max(0, static_cast<int>(std::ceil((p.x - reach) / Terrain::SPACING))); x <= x1; x++) {
				const double distance = Distance({x * Terrain::SPACING, z * Terrain::SPACING}, p);
				if (distance <= reach) samples.push_back(uint64_t{ground.Index(x, z)} << 32 | static_cast<uint64_t>(distance * 100) << 16 | i);
			}
		}
	}
	std::sort(samples.begin(), samples.end());
	for (size_t i = 0; i < samples.size(); i++) {
		if (i > 0 && samples[i - 1] >> 32 == samples[i] >> 32) continue;
		func(static_cast<uint32_t>(samples[i] >> 32), static_cast<double>(samples[i] >> 16 & 0xFFFF) / 100, step * static_cast<double>(samples[i] & 0xFFFF));
	}
}

/** Collects the parts of the plan for a canal. */
class CanalPlanner {
public:
	CanalPlanner(const World &world, const CanalDraft &draft, CompanyID company) : world(world), ground(world.Ground()), draft(draft), company(company) {}

	CanalPlan Run()
	{
		std::vector<ControlPoint> &points = this->draft.points;
		if (points.size() < 2 || points.size() > 100) return this->Fail({}, "The canal is too short.", "Make it at least 48 m long.");
		for (ControlPoint &p : points) {
			if (!this->ground.Contains(p.pos) || !(p.radius >= 0)) return this->Fail(points[0].pos, "The canal leaves the map.", "Keep it on the map.");
			p.height = 0;
		}
		Canal &canal = this->plan.canal;
		canal.owner = this->company;
		std::optional<double> first = this->Connect(canal.start, points.front()), last = this->Connect(canal.end, points.back());
		if (!this->plan.error.empty()) return std::move(this->plan);
		if (!first && last && this->draft.own_level) first = this->draft.level;
		if (!last && first && this->draft.own_level) last = this->draft.level;

		auto shape = std::make_shared<RoadShape>();
		shape->points = points;
		shape->alignment = Alignment(points);
		const Alignment &line = shape->alignment;
		if (!line.IsValid() || line.HorizontalLength() < rules::LOCK_SPACE) return this->Fail(points[0].pos, "The canal is too short.", "Make it at least 48 m long.");
		if (line.HorizontalLength() > rules::CANAL_MAX_LENGTH) return this->Fail(points[0].pos, "The canal is too long.", "Dig at most 6 km in one go.");
		if (line.Overlaps() || line.TightestRadius() < rules::CANAL_MIN_RADIUS) return this->Fail(points[points.size() / 2].pos, "A bend is too tight for ships.", "Give each bend a radius of at least 60 m.");
		this->count = static_cast<size_t>(std::ceil(line.HorizontalLength() / STEP)) + 1;
		this->step = line.HorizontalLength() / static_cast<double>(this->count - 1);
		if (!this->LookAround(line)) return std::move(this->plan);
		if (!this->ChooseLevels(first, last)) return std::move(this->plan);

		/* Aqueducts and solid ground. */
		for (size_t i = 0; i < this->count; i++) {
			const StructureType type = this->CostOf(i, this->levels[i]).aqueduct ? StructureType::Bridge : StructureType::Earth;
			const double from = i == 0 ? 0 : this->step * (static_cast<double>(i) - 0.5), to = i + 1 == this->count ? line.HorizontalLength() : this->step * (static_cast<double>(i) + 0.5);
			if (shape->spans.empty() || shape->spans.back().type != type) shape->spans.push_back({type, from, to});
			shape->spans.back().to = to;
		}
		canal.level = this->levels[0];
		for (size_t i = 1; i < this->count; i++) {
			if (this->levels[i] != this->levels[i - 1]) canal.locks.push_back({this->step * static_cast<double>(i), this->levels[i - 1], this->levels[i]});
		}
		canal.shape = std::move(shape);
		if (this->ShapeGround()) this->AddCosts();
		return std::move(this->plan);
	}

private:
	static constexpr double STEP = 8;
	static constexpr size_t SPACED = static_cast<size_t>(rules::LOCK_SPACE / STEP); ///< Steps between two locks.

	/** What there is around one place of the canal. */
	struct Around {
		Vec2 pos;
		double ground = 0;
		bool wet = false;
		double low_water = 0, high_water = 0;
		bool blocked = false;            ///< By a building.
		std::vector<std::pair<double, double>> taken; ///< The water cannot be between these heights.
		double over = -INFINITE;         ///< Below this height there is a way on the ground, so the canal needs an aqueduct.
	};
	struct Cost {
		double cost = INFINITE;
		bool aqueduct = false;
	};

	const World &world;
	const Terrain &ground;
	CanalDraft draft;
	CompanyID company;
	CanalPlan plan;
	size_t count = 0;
	double step = STEP;
	std::vector<Around> around;
	std::vector<double> levels;

	CanalPlan Fail(Vec2 where, std::string error, std::string fix)
	{
		this->plan.where = where;
		this->plan.error = std::move(error);
		this->plan.fix = std::move(fix);
		return std::move(this->plan);
	}

	bool Problem(Vec2 where, std::string error, std::string fix)
	{
		this->plan.where = where;
		this->plan.error = std::move(error);
		this->plan.fix = std::move(fix);
		return false;
	}

	/** Move an end to the water or canal close to it. @return The level there. */
	std::optional<double> Connect(CanalEnd &end, ControlPoint &point)
	{
		if (const std::optional<WaterPlace> canal = NearestInCanal(this->world, point.pos, 24)) {
			const Canal &other = this->world.Canals().at(canal->canal);
			if (other.StructureAt(canal->at) != StructureType::Earth || std::any_of(other.locks.begin(), other.locks.end(), [&canal](const CanalLock &l) { return std::abs(l.at - canal->at) < 24; })) {
				this->Problem(point.pos, "A canal cannot start at a lock or aqueduct.", "Connect it at least 24 m further on.");
				return std::nullopt;
			}
			end.canal = canal->canal;
			end.at = canal->at;
			point.pos = canal->pos;
			return canal->level;
		}
		if (const std::optional<WaterPlace> water = this->world.Water().Nearest(this->world, point.pos, 40)) {
			end.water = true;
			point.pos = water->pos;
			return water->level;
		}
		return std::nullopt;
	}

	/** Find the ground, water, buildings and ways along the line. */
	bool LookAround(const Alignment &line)
	{
		constexpr double MARGIN = 60;
		for (size_t i = 0; i < this->count; i++) {
			Around a;
			a.pos = line.AtStation(this->step * static_cast<double>(i)).pos.Flat();
			if (!(a.pos.x >= MARGIN && a.pos.z >= MARGIN && a.pos.x <= this->ground.SizeX() - MARGIN && a.pos.z <= this->ground.SizeZ() - MARGIN)) return this->Problem(a.pos, "The canal gets too close to the edge of the map.", "Keep it at least 60 m away.");
			a.ground = this->ground.HeightAt(a.pos);
			this->around.push_back(std::move(a));
		}
		for (size_t i = 0; i < this->count; i++) {
			for (size_t j = i + static_cast<size_t>(80 / STEP); j < this->count; j++) {
				if (Distance(this->around[i].pos, this->around[j].pos) < 30) return this->Problem(this->around[i].pos, "The canal meets itself.", "Dig it in two parts, and let one end in the other.");
			}
		}

		/* Tracks, roads and aqueducts that cross it or come close. */
		Vec2 low = this->around[0].pos, high = low;
		for (const Around &a : this->around) {
			low = {std::min(low.x, a.pos.x), std::min(low.z, a.pos.z)};
			high = {std::max(high.x, a.pos.x), std::max(high.z, a.pos.z)};
		}
		constexpr double REACH = 28;
		low = low - Vec2{REACH, REACH};
		high = high + Vec2{REACH, REACH};
		std::vector<uint8_t> has_way(this->count, 0);
		auto way = [&](Vec3 p, StructureType type, double clearance) {
			if (p.x < low.x || p.z < low.z || p.x > high.x || p.z > high.z) return;
			for (size_t i = 0; i < this->count; i++) {
				Around &a = this->around[i];
				const double distance = Distance(a.pos, p.Flat());
				if (distance > REACH) continue;
				if (type == StructureType::Earth) has_way[i] = 1;
				if (type == StructureType::Tunnel) {
					a.taken.emplace_back(p.y - 1, p.y + clearance + rules::CANAL_DEPTH);
				} else if (type == StructureType::Bridge) {
					if (distance < 16) a.taken.emplace_back(p.y - rules::WATER_CLEARANCE, p.y + clearance + rules::AQUEDUCT_DEPTH);
				} else {
					a.over = std::max(a.over, p.y + clearance + rules::AQUEDUCT_DEPTH);
				}
			}
		};
		for (SectionID id : this->world.SectionsNear(low, high)) {
			const TrackSection &s = *this->world.GetSection(id);
			const double length = s.alignment.HorizontalLength();
			for (double at = 0; at < length + 6; at += 6) way(s.alignment.AtStation(std::min(at, length)).pos, StructureAt(s.spans, std::min(at, length)), rules::TRACK_CLEARANCE);
		}
		for (RoadID id : this->world.Roads().Near(low, high)) {
			const Road &r = *this->world.Roads().Get(id);
			for (double at = 0; at < r.Length() + 6; at += 6) way(r.At(std::min(at, r.Length())).pos, r.StructureAt(std::min(at, r.Length())), rules::ROAD_CLEARANCE);
		}
		for (const auto &[id, c] : this->world.Canals()) {
			for (double at = 0; at < c.Length(); at += 6) {
				const WaterPlace p = c.At(id, at);
				if (c.StructureAt(at) == StructureType::Bridge) way({p.pos.x, p.level, p.pos.z}, StructureType::Bridge, rules::WATER_CLEARANCE);
			}
		}

		for (size_t i = 0; i < this->count; i++) {
			Around &a = this->around[i];
			constexpr int CELLS = static_cast<int>(rules::CANAL_BANK / Terrain::SPACING);
			const int cx = static_cast<int>(std::lround(a.pos.x / Terrain::SPACING)), cz = static_cast<int>(std::lround(a.pos.z / Terrain::SPACING));
			a.low_water = INFINITE;
			a.high_water = -INFINITE;
			for (int z = -CELLS; z <= CELLS; z++) {
				for (int x = -CELLS; x <= CELLS; x++) {
					const uint32_t index = this->ground.Index(cx + x, cz + z);
					if (this->world.IsRiver(index)) {
						const double level = this->world.WaterHeight(this->ground.SamplePos(index));
						a.wet = true;
						a.low_water = std::min(a.low_water, level);
						a.high_water = std::max(a.high_water, level);
					} else if (this->world.IsLocked(index) && has_way[i] == 0 && x * x + z * z <= 6 * 6) {
						a.blocked = true;
					}
				}
			}
			const CompanyID owner = this->world.LandOwnerNear(a.pos, rules::CANAL_BANK, this->company);
			if (owner != 0) return this->Problem(a.pos, this->world.LandProblem(owner), "Lead the canal around it.");
		}
		return true;
	}

	/** What it costs to have the water at a height at one place. */
	Cost CostOf(size_t i, double level) const
	{
		const Around &a = this->around[i];
		if (a.blocked) return {};
		if (std::any_of(a.taken.begin(), a.taken.end(), [level](const auto &t) { return level > t.first && level < t.second; })) return {};
		const double fill = level + rules::CANAL_FREEBOARD - a.ground;
		bool aqueduct = fill > rules::CANAL_MAX_FILL || a.over > -INFINITE;
		if (a.over > level) return {};
		if (a.wet) {
			const bool same = std::abs(a.low_water - level) <= rules::WATER_STEP && std::abs(a.high_water - level) <= rules::WATER_STEP;
			if (same && a.over == -INFINITE) return {this->step * static_cast<double>(rules::CANAL_PER_METRE), false};
			if (level < a.high_water + rules::WATER_CLEARANCE + rules::AQUEDUCT_DEPTH) return {};
			aqueduct = true;
		}
		if (aqueduct) {
			/* The ends lie in the ground. */
			if (i < 3 || i + 3 >= this->count || fill < 1) return {};
			return {this->step * (static_cast<double>(rules::AQUEDUCT_PER_METRE) + rules::BRIDGE_PER_METRE_HEIGHT * std::max(0.0, fill)), true};
		}
		if (-fill > rules::CANAL_MAX_CUT) return {};
		/* The cutting with its slopes, or the banks. */
		const double cut = std::max(0.0, rules::CANAL_DEPTH + rules::CANAL_FREEBOARD - fill) * 2 * rules::CANAL_HALF_WIDTH + std::max(0.0, -fill) * (8 - fill);
		const double banks = std::max(0.0, fill) * (10 + rules::FILL_SLOPE * fill);
		return {this->step * (static_cast<double>(rules::CANAL_PER_METRE) + (cut + banks) * static_cast<double>(rules::EARTH_PER_CUBIC_METRE)), false};
	}

	/**
	 * Choose the height of the water in each place so that the whole canal costs as little as possible.
	 * A state is a level, and how many steps ago the last lock was. Before the first lock, it counts from the start.
	 */
	bool ChooseLevels(std::optional<double> first, std::optional<double> last)
	{
		double low = INFINITE, high = -INFINITE;
		for (const Around &a : this->around) {
			low = std::min(low, a.ground - rules::CANAL_FREEBOARD);
			high = std::max(high, a.ground);
			if (a.over > -INFINITE) high = std::max(high, a.over + 1);
			if (a.wet) high = std::max(high, a.high_water + rules::WATER_CLEARANCE + rules::AQUEDUCT_DEPTH + 1);
		}
		for (const std::optional<double> &end : {first, last}) {
			if (!end) continue;
			if (!(std::abs(*end) < 1000)) return this->Problem(this->around[0].pos, "This height is not possible.", "Choose the height of the ground.");
			low = std::min(low, *end);
			high = std::max(high, *end);
		}
		std::vector<double> heights;
		const double start = first.value_or(this->around.front().ground - rules::CANAL_FREEBOARD);
		for (double base : {start, last.value_or(start)}) {
			for (double h = base - std::floor(base - low); h <= std::min(high, base + 150); h += 1) {
				if (h >= base - 150) heights.push_back(h);
			}
		}
		std::sort(heights.begin(), heights.end());
		/* The heights of the ends must stay exactly as they are. */
		auto is_end = [&](double h) { return (first && h == *first) || (last && h == *last); };
		std::vector<double> kept;
		for (double h : heights) {
			if (!kept.empty() && h - kept.back() < 0.05) {
				if (is_end(h)) kept.back() = h;
				continue;
			}
			kept.push_back(h);
		}
		heights = std::move(kept);

		constexpr size_t AGES = SPACED + 1, STATES = 2 * AGES; // The second half is without a lock so far.
		const size_t rows = heights.size();
		const double lock_cost = static_cast<double>(rules::LOCK_PRICE);
		std::vector<double> now(rows * STATES, INFINITE), next;
		std::vector<std::vector<Cost>> costs(this->count, std::vector<Cost>(rows));
		for (size_t i = 0; i < this->count; i++) {
			for (size_t h = 0; h < rows; h++) costs[i][h] = this->CostOf(i, heights[h]);
		}
		std::vector<std::vector<uint32_t>> came(this->count, std::vector<uint32_t>(rows * STATES, UINT32_MAX));
		for (size_t h = 0; h < rows; h++) {
			if (!first || heights[h] == *first) now[h * STATES + AGES] = costs[0][h].cost;
		}
		for (size_t i = 1; i < this->count; i++) {
			next.assign(rows * STATES, INFINITE);
			for (size_t h = 0; h < rows; h++) {
				for (size_t s = 0; s < STATES; s++) {
					const double before = now[h * STATES + s];
					if (before == INFINITE) continue;
					const size_t age = s % AGES;
					auto reach = [&](size_t to_h, size_t to_s, double extra) {
						const double cost = before + extra + costs[i][to_h].cost;
						if (cost >= next[to_h * STATES + to_s]) return;
						next[to_h * STATES + to_s] = cost;
						came[i][to_h * STATES + to_s] = static_cast<uint32_t>(h * STATES + s);
					};
					reach(h, s - age + std::min(age + 1, SPACED), 0);
					if (age < SPACED || i + SPACED >= this->count) continue;
					for (int dir : {-1, 1}) {
						for (size_t to = h + static_cast<size_t>(dir); to < rows && std::abs(heights[to] - heights[h]) <= rules::LOCK_RISE; to += static_cast<size_t>(dir)) {
							/* A lock stands on solid ground, outside other water. */
							bool solid = true;
							for (size_t k = i - 2; k <= i + 2 && solid; k++) solid = !this->around[k].wet && costs[k][h].cost < INFINITE && costs[k][to].cost < INFINITE && !costs[k][h].aqueduct && !costs[k][to].aqueduct;
							if (solid) reach(to, 0, lock_cost);
						}
					}
				}
			}
			std::swap(now, next);
		}
		size_t best = SIZE_MAX;
		for (size_t h = 0; h < rows; h++) {
			if (last && heights[h] != *last) continue;
			for (size_t s = 0; s < STATES; s++) {
				if (now[h * STATES + s] < (best == SIZE_MAX ? INFINITE : now[best])) best = h * STATES + s;
			}
		}
		if (best == SIZE_MAX) {
			for (size_t i = 0; i < this->count; i++) {
				if (std::none_of(costs[i].begin(), costs[i].end(), [](const Cost &c) { return c.cost < INFINITE; })) return this->Problem(this->around[i].pos, "Something is in the way of the canal here.", "Lead the canal around it.");
			}
			for (const Around &a : this->around) {
				if (a.over > -INFINITE) return this->Problem(a.pos, "A road or track is in the way.", "Dig the canal up to it, and lead the road or track over the canal on a bridge. An aqueduct over it needs higher land on both sides.");
			}
			return this->Problem(this->around[this->count / 2].pos, "There is no room for the locks.", "Make the canal longer or lead it over lower ground. A lock lifts ships by up to 8 m, and there must be 48 m between two locks.");
		}
		this->levels.resize(this->count);
		for (size_t i = this->count; i-- > 0;) {
			this->levels[i] = heights[best / STATES];
			if (i > 0) best = came[i][best];
		}
		return true;
	}

	/** Dig the canal, and put up its banks. */
	bool ShapeGround()
	{
		const Canal &canal = this->plan.canal;
		double worst = 0.5;
		Vec2 worst_pos;
		ForSamplesOf(this->world, canal, rules::CANAL_BANK + 2 + rules::FILL_SLOPE * rules::CANAL_MAX_CUT, [&](uint32_t index, double distance, double at) {
			if (this->world.IsRiver(index)) return;
			const double level = canal.LevelAt(at), bank = level + rules::CANAL_FREEBOARD, out = std::max(0.0, distance - rules::CANAL_BANK);
			const int32_t before = this->ground.RawHeight(index);
			const double height = distance <= rules::CANAL_HALF_WIDTH ? level - rules::CANAL_DEPTH : out == 0 ? bank : std::clamp(before / 1000.0, bank - out / rules::FILL_SLOPE, bank + out / rules::CUT_SLOPE);
			const int32_t after = static_cast<int32_t>(std::lround(height * 1000));
			if (after == before) return;
			if (this->world.IsLocked(index)) {
				const double off = std::abs(after - before) / 1000.0;
				if (off > worst) {
					worst = off;
					worst_pos = this->ground.SamplePos(index);
				}
				return;
			}
			this->plan.terrain.push_back({index, before, after});
		});
		if (worst > 0.5) return this->Problem(worst_pos, "The canal would move ground under a building, road or track.", "Keep the canal further away from it.");

		std::set<uint32_t> trees;
		for (const Around &a : this->around) {
			for (uint32_t tree : TreesNear(this->world, a.pos, 0, {rules::CANAL_BANK / 2, rules::CANAL_BANK / 2}, rules::CANAL_BANK / 2 + 1)) trees.insert(tree);
		}
		for (const TerrainChange &c : this->plan.terrain) {
			if (std::abs(c.after - c.before) > 250) this->changed.insert(c.index);
		}
		std::set<uint32_t> blocks;
		for (const Around &a : this->around) {
			for (int dz = -1; dz <= 1; dz++) {
				for (int dx = -1; dx <= 1; dx++) blocks.insert(this->ground.BlockOf(static_cast<int>((a.pos.x + dx * 50) / Terrain::SPACING), static_cast<int>((a.pos.z + dz * 50) / Terrain::SPACING)));
			}
		}
		for (uint32_t block : blocks) {
			this->world.ForTreesIn(block, [&](TreeID id, const Tree &tree) {
				if (this->changed.contains(this->ground.Index(static_cast<int>(std::lround(tree.pos.x / Terrain::SPACING)), static_cast<int>(std::lround(tree.pos.z / Terrain::SPACING))))) trees.insert(id);
			});
		}
		this->plan.trees.assign(trees.begin(), trees.end());
		return true;
	}

	std::set<uint32_t> changed;

	void AddCosts()
	{
		auto add = [this](const char *name, double quantity, const char *unit, double cost) {
			if (quantity <= 0) return;
			this->plan.costs.push_back({name, quantity, unit, this->world.ConstructionPrice(static_cast<Money>(std::llround(cost)))});
			this->plan.total += this->plan.costs.back().cost;
		};
		double aqueduct = 0, aqueduct_cost = 0, dug = 0, fields = 0, earth = 0;
		for (size_t i = 0; i + 1 < this->count; i++) {
			const Cost cost = this->CostOf(i, this->levels[i]);
			if (cost.aqueduct) {
				aqueduct += this->step;
				aqueduct_cost += cost.cost;
			} else if (!this->world.IsRiver(this->around[i].pos)) {
				dug += this->step;
				if (this->world.FieldAt(this->around[i].pos) != nullptr) fields += this->step;
			}
		}
		for (const TerrainChange &c : this->plan.terrain) earth += std::abs(c.after - c.before) / 1000.0 * Terrain::SPACING * Terrain::SPACING;
		const double locks = static_cast<double>(this->plan.canal.locks.size()), trees = static_cast<double>(this->plan.trees.size());
		add("Canal", dug, "m", dug * static_cast<double>(rules::CANAL_PER_METRE));
		add("Aqueducts", aqueduct, "m", aqueduct_cost);
		add("Locks", locks, "", locks * static_cast<double>(rules::LOCK_PRICE));
		add("Earth moved", earth, "m3", earth * static_cast<double>(rules::EARTH_PER_CUBIC_METRE));
		add("Clearing trees", trees, "", trees * static_cast<double>(rules::PER_TREE));
		add("Clearing fields", fields, "m", fields * static_cast<double>(rules::FIELD_PER_METRE));
		if (!this->world.CanPay(this->company, this->plan.total)) this->Problem(this->around[0].pos, "There is not enough money for this.", "Dig a shorter canal, or lead it over lower ground.");
	}
};

CanalPlan PlanCanal(const World &world, const CanalDraft &draft, CompanyID company) { return CanalPlanner(world, draft, company).Run(); }

std::optional<double> HitsAqueduct(const World &world, const Alignment &way, double height)
{
	const double length = way.HorizontalLength();
	for (const auto &[id, canal] : world.Canals()) {
		for (const StructureSpan &span : canal.shape->spans) {
			if (span.type != StructureType::Bridge) continue;
			for (double at = span.from; at < span.to; at += 6) {
				const WaterPlace p = canal.At(id, at);
				for (double station = 0; station < length;) {
					const Vec3 q = way.AtStation(station).pos;
					const double distance = Distance(q.Flat(), p.pos);
					if (distance < 14 && q.y > p.level - rules::AQUEDUCT_DEPTH - height && q.y < p.level + rules::WATER_CLEARANCE) return station;
					station += std::max(4.0, distance - 14);
				}
			}
		}
	}
	return std::nullopt;
}

/* ---- Canals in the world. ---- */

double World::WaterHeight(Vec2 pos) const
{
	if (!this->canal_water.empty() && this->terrain.Contains(pos)) {
		auto it = this->canal_water.find(this->terrain.Index(static_cast<int>(std::lround(pos.x / Terrain::SPACING)), static_cast<int>(std::lround(pos.z / Terrain::SPACING))));
		if (it != this->canal_water.end()) return it->second;
	}
	return this->land->WaterAt(pos).value_or(WATER_LEVEL);
}

/** Note the water of a canal, apart from what is in natural water already. */
void World::FillCanalWater(const Canal &canal)
{
	ForSamplesOf(*this, canal, rules::CANAL_HALF_WIDTH, [&](uint32_t index, double, double at) {
		if (!this->terrain.IsRiver(index)) this->canal_water.emplace(index, static_cast<float>(canal.LevelAt(at)));
	});
}

void World::AddCanal(CanalID id, const Canal &canal)
{
	this->canals.emplace(id, canal);
	this->FillCanalWater(canal);
	ForSamplesOf(*this, canal, rules::CANAL_HALF_WIDTH, [this](uint32_t index, double, double) {
		if (!this->terrain.IsRiver(index)) this->ChangeLock(this->terrain.ColumnOf(index), this->terrain.RowOf(index), 1);
	});
}

void World::RemoveCanal(CanalID id)
{
	const Canal canal = this->canals.at(id);
	this->canals.erase(id);
	ForSamplesOf(*this, canal, rules::CANAL_HALF_WIDTH, [this](uint32_t index, double, double) {
		if (this->terrain.IsRiver(index)) return;
		this->ChangeLock(this->terrain.ColumnOf(index), this->terrain.RowOf(index), -1);
		this->canal_water.erase(index);
	});
	/* Where it met another canal, there is still water. */
	for (CanalID other : {canal.start.canal, canal.end.canal}) {
		if (auto it = this->canals.find(other); it != this->canals.end()) this->FillCanalWater(it->second);
	}
	for (auto &[ship_id, s] : this->ships) {
		if (std::none_of(s.path.begin(), s.path.end(), [id](const WaterPlace &p) { return p.canal == id; })) continue;
		s.path.clear();
		s.target = INVALID_ID;
	}
}

CommandResult World::Run(const BuildCanal &command, CompanyID company)
{
	CanalPlan plan = PlanCanal(*this, command.draft, company);
	if (!plan.error.empty()) return {plan.error + " " + plan.fix};
	const CanalID id = this->next_id++;
	Edit edit;
	edit.company = company;
	edit.terrain = std::move(plan.terrain);
	edit.trees = std::move(plan.trees);
	edit.added_canals.emplace(id, std::move(plan.canal));
	edit.cost = this->mode == GameMode::Creative ? 0 : plan.total;
	const Money cost = edit.cost;
	this->Commit(std::move(edit));
	return {{}, cost, id};
}

/** The canal is filled up with earth. */
CommandResult World::Run(const DemolishCanal &command, CompanyID company)
{
	auto it = this->canals.find(command.canal);
	if (it == this->canals.end()) return {"There is no canal here."};
	const Canal &canal = it->second;
	if (canal.owner != 0 && canal.owner != company) return {"This canal belongs to another company."};
	for (const auto &[id, f] : this->facilities) {
		if (f.berth.canal == command.canal) return {f.name + " is in this canal. Remove it first."};
	}
	for (const auto &[id, other] : this->canals) {
		if (other.start.canal == command.canal || other.end.canal == command.canal) return {"Another canal ends in this one. Remove that one first."};
	}
	Edit edit;
	edit.company = company;
	edit.removed_canals.emplace(command.canal, canal);
	if (this->Blocked(edit, true)) return {"A ship is in this canal."};
	ForSamplesOf(*this, canal, rules::CANAL_HALF_WIDTH, [&](uint32_t index, double, double at) {
		if (this->terrain.IsRiver(index) || this->LocksOn(index) > 1) return;
		const int32_t before = this->terrain.RawHeight(index), after = static_cast<int32_t>(std::lround((canal.LevelAt(at) + rules::CANAL_FREEBOARD) * 1000));
		if (after != before) edit.terrain.push_back({index, before, after});
	});
	const Money cost = this->mode == GameMode::Creative ? 0 : this->ConstructionPrice(static_cast<Money>(std::llround(canal.Length() * static_cast<double>(rules::CANAL_DEMOLITION_PER_METRE))));
	if (!this->CanPay(company, cost)) return {"There is not enough money for this."};
	edit.cost = cost;
	this->Commit(std::move(edit));
	return {{}, cost};
}

} // namespace rf
