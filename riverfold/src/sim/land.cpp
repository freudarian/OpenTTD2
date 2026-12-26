/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */


/** @file land.cpp Implementation of the shape of the land. */

#include "land.h"

#include "dice.h"
#include "map_plan.h"

#include <algorithm>
#include <set>

namespace rf {

static constexpr int HOME_CELLS = 1024; ///< The River Bend is 2048 m wide.
static constexpr int HOME_BLOCKS = HOME_CELLS / LandBlock::CELLS;
static constexpr double RIVER_SPACING = 4096;
static constexpr double PLACE_SPACING = 2048;

bool IsValid(MapSize size)
{
	auto good = [](int side) { return side == 64 || std::find(MAP_SIZES.begin(), MAP_SIZES.end(), side) != MAP_SIZES.end(); };
	return good(size.width) && good(size.height);
}

double InterpolateHeight(double h00, double h10, double h01, double h11, double fx, double fz)
{
	return fx >= fz ? h00 + (h10 - h00) * fx + (h11 - h10) * fz : h00 + (h01 - h00) * fz + (h11 - h01) * fx;
}

double ValueNoise(Vec2 p, uint32_t seed)
{
	auto lattice = [seed](int x, int z) {
		uint32_t h = seed ^ (static_cast<uint32_t>(x) * 0x9E3779B1u) ^ (static_cast<uint32_t>(z) * 0x85EBCA77u);
		h = (h ^ (h >> 15)) * 0x2C1B3C6Du;
		h = (h ^ (h >> 12)) * 0x297A2D39u;
		h ^= h >> 15;
		return h / 2147483647.5 - 1;
	};
	const double x = std::floor(p.x);
	const double z = std::floor(p.z);
	auto ease = [](double t) { return t * t * t * (t * (t * 6 - 15) + 10); };
	const double fx = ease(p.x - x);
	const double fz = ease(p.z - z);
	const int ix = static_cast<int>(x);
	const int iz = static_cast<int>(z);
	const double low = lattice(ix, iz) * (1 - fx) + lattice(ix + 1, iz) * fx;
	const double high = lattice(ix, iz + 1) * (1 - fx) + lattice(ix + 1, iz + 1) * fx;
	return low * (1 - fz) + high * fz;
}

static int FloorDivide(int a, int b) { return a >= 0 ? a / b : -((b - 1 - a) / b); }

/* ---- Rivers. ---- */

double Land::HomeRiverCentre(double x)
{
	return 930 + 250 * Sin((x - 420) / 420) + 40 * Sin(x / 150);
}

double Land::Centre(const River &r, double x)
{
	return r.base + r.amplitude * Sin((x - r.phase) / r.length) + r.small_amplitude * Sin((x - r.small_phase) / r.small_length);
}

double Land::RiverCentre(int river, double x) const
{
	return Centre(this->rivers.at(static_cast<size_t>(river - this->first_river)), x - this->home.x) + this->home.z;
}

int Land::NearestRiver(Vec2 p, double &distance) const
{
	int nearest = this->first_river;
	distance = INFINITY;
	const int guess = static_cast<int>(std::lround((p.z - this->home.z - 930) / RIVER_SPACING));
	for (int k = std::max(guess - 1, this->FirstRiver()); k <= std::min(guess + 1, this->LastRiver()); k++) {
		const double d = std::abs(p.z - this->RiverCentre(k, p.x));
		if (d >= distance) continue;
		distance = d;
		nearest = k;
	}
	return nearest;
}

/** Number in the list of the last river that is south of a place, all in home coordinates. */
int Land::RiverSouthOf(double z, int column) const
{
	int r = std::clamp(static_cast<int>(std::floor((z - 930) / RIVER_SPACING)) - this->first_river + 1, 0, static_cast<int>(this->rivers.size()) - 2);
	while (r > 0 && this->rivers[r].centres[column] >= z) r--;
	return r;
}

double Land::AwayFromRiver(const River &river, Vec2 p, double direct) const
{
	/* Far away the exact distance makes no difference. Rivers are never steeper than 0.9. */
	if (direct > 1450) return direct;

	/* The closest point of the river is never much further than straight north or south. */
	double nearest = direct;
	const int middle = static_cast<int>(std::floor(p.x / 8));
	const int range = std::min(static_cast<int>(direct / 8) + 1, 45);
	const int first = this->first_column / 4;
	const int last = first + (static_cast<int>(river.centres.size()) - 1) / 4;
	for (int i = std::max(first, middle - range); i < last && i <= middle + range; i++) {
		const Vec2 a{i * 8.0, river.centres[(i - first) * 4]};
		const Vec2 d = Vec2{(i + 1) * 8.0, river.centres[(i + 1 - first) * 4]} - a;
		const double t = std::clamp(Dot(p - a, d) / Dot(d, d), 0.0, 1.0);
		nearest = std::min(nearest, Distance(p, a + d * t));
	}
	return nearest;
}

/* ---- Heights. ---- */

/** Height on one side of a river, without buildings. */
double Land::Height(Vec2, Bank bank, double noise) const
{
	const double nearest = bank.away;
	const bool north = bank.north;
	if (nearest < RIVER_HALF_WIDTH) {
		const double t = nearest / RIVER_HALF_WIDTH;
		return WATER_LEVEL - 3.2 * (1 - t * t * t) - 0.2;
	}
	const double away = nearest - RIVER_HALF_WIDTH;
	double height = WATER_LEVEL - 0.2 + 3.4 * Smooth(0, 16, away);
	height += Smooth(30, 220, away) * (1.5 + noise * 1.6);
	height += Smooth(north ? 230 : 300, north ? 900 : 1000, away) * ((north ? 62 : 40) + noise * 22);
	height += Smooth(60, 500, away) * noise * 2;
	return std::max(height, WATER_LEVEL + 0.4 * std::min(1.0, away / 4));
}

/** Distance from a sample to the closest river, in home coordinates. */
double Land::AwayFromWater(int column, int row) const
{
	const Vec2 p{column * SPACING, row * SPACING};
	const int c = column - this->first_column;
	const int south = this->RiverSouthOf(p.z, c);
	double nearest = INFINITY;
	for (int r : {south, south + 1}) nearest = std::min(nearest, this->AwayFromRiver(this->rivers[r], p, std::abs(p.z - this->rivers[r].centres[c])));
	return nearest;
}

/** Without the level ground for buildings. */
Land::Sample Land::NaturalAt(int x, int z) const
{
	if (this->plan != nullptr) {
		const MapPlan::Ground here = this->plan->At({x * SPACING, z * SPACING});
		return {static_cast<int32_t>(std::lround(here.height * 1000)), here.IsWet()};
	}
	const int column = std::clamp(x - static_cast<int>(this->home.x / SPACING), this->first_column, this->first_column + static_cast<int>(this->rivers[0].centres.size()) - 1);
	const int row = z - static_cast<int>(this->home.z / SPACING);
	const Vec2 p{column * SPACING, row * SPACING};
	const int c = column - this->first_column;
	const int south = this->RiverSouthOf(p.z, c);
	const River &low = this->rivers[south], &high = this->rivers[south + 1];
	const double from_low = std::abs(p.z - low.centres[c]), from_high = std::abs(high.centres[c] - p.z);
	const double share = from_low / (from_low + from_high);

	const double noise = ValueNoise(p * (1 / 310.0), this->seed) + 0.45 * ValueNoise(p * (1 / 120.0), this->seed + 1) + 0.12 * ValueNoise(p * (1 / 37.0), this->seed + 2);
	double nearest = INFINITY;
	double height = 0;
	if (share < 0.62) {
		nearest = this->AwayFromRiver(low, p, from_low);
		height = this->Height(p, {nearest, true}, noise);
	}
	if (share > 0.38) {
		const double away = this->AwayFromRiver(high, p, from_high);
		const double other = this->Height(p, {away, false}, noise);
		nearest = std::min(nearest, away);
		height = share < 0.62 ? height + (other - height) * Smooth(0.38, 0.62, share) : other;
		/* Higher hills halfway between two rivers. */
		const double ridge = Smooth(0.38, 0.5, std::min(share, 1 - share));
		if (ridge > 0) height += ridge * (22 + 30 * ValueNoise(p * (1 / 1400.0), this->seed + 3));
	}
	return {static_cast<int32_t>(std::lround(height * 1000)), nearest < RIVER_HALF_WIDTH + 1};
}

Land::Sample Land::At(int x, int z, uint32_t before) const
{
	Sample sample = this->NaturalAt(x, z);
	if (sample.river || x < 0 || z < 0 || x > this->CellsX() || z > this->CellsZ()) return sample;

	/* Level the ground under each building. */
	auto near_block = this->buildings_near.find(this->BlockKey(x / LandBlock::CELLS, z / LandBlock::CELLS));
	if (near_block == this->buildings_near.end()) return sample;
	for (uint32_t i : near_block->second) {
		if (i >= before) break;
		const Building &b = this->buildings[i];
		const double inner = Length(b.half_size) + 3;
		const double t = 1 - Smooth(inner, inner + 14, Distance({x * SPACING, z * SPACING}, b.pos));
		const double now = sample.height / 1000.0;
		sample.height = static_cast<int32_t>(std::lround((now + (this->grounds[i] - now) * t) * 1000));
	}
	return sample;
}

std::optional<double> Land::WaterAt(int x, int z) const
{
	if (this->plan == nullptr) return this->NaturalAt(x, z).river ? std::optional(WATER_LEVEL) : std::nullopt;
	const MapPlan::Ground here = this->plan->At({x * SPACING, z * SPACING});
	return here.IsWet() ? std::optional(here.water) : std::nullopt;
}

double Land::HeightAt(Vec2 p, uint32_t before) const
{
	const int x = static_cast<int>(std::floor(p.x / SPACING)), z = static_cast<int>(std::floor(p.z / SPACING));
	auto at = [&](int dx, int dz) { return this->At(x + dx, z + dz, before).height / 1000.0; };
	return InterpolateHeight(at(0, 0), at(1, 0), at(0, 1), at(1, 1), p.x / SPACING - x, p.z / SPACING - z);
}

std::shared_ptr<LandBlock> Land::MakeBlock(int bx, int bz) const
{
	auto block = std::make_shared<LandBlock>();
	constexpr int N = LandBlock::CELLS;
	for (int z = 0; z < N; z++) {
		for (int x = 0; x < N; x++) {
			const Sample s = this->At(bx * N + x, bz * N + z);
			block->heights[z * N + x] = s.height;
			block->river[z * N + x] = s.river;
		}
	}
	if (bx + 1 < this->BlocksX() && bz + 1 < this->BlocksZ()) block->trees = this->TreesIn(bx, bz);
	return block;
}

/* ---- Trees. ---- */

double Land::Wood(Vec2 p) const
{
	if (this->plan != nullptr) return this->plan->Wood(p);
	p = p - this->home;
	return ValueNoise(p * (1 / 170.0), this->seed + 7) + 0.4 * ValueNoise(p * (1 / 60.0), this->seed + 8);
}

/** Willows on the banks, woods on the hills, and a few trees between the fields. */
bool Land::PlantTree(Vec2 p, double away, double chance, double tree_size, double pick, std::vector<Tree> &trees) const
{
	if (away < 3) return false;
	double density = 0.004;
	if (away < 14) density = 0.10;
	if (chance > 0.75 || (chance > density && (away <= 220 || this->Wood(p) <= 0.25))) return false;
	const int x = static_cast<int>(std::floor(p.x / SPACING)), z = static_cast<int>(std::floor(p.z / SPACING));
	if (x >= 0 && z >= 0 && x < this->CellsX() && z < this->CellsZ()) {
		auto near_block = this->buildings_near.find(this->BlockKey(x / LandBlock::CELLS, z / LandBlock::CELLS));
		if (near_block != this->buildings_near.end()) {
			for (uint32_t i : near_block->second) {
				if (Distance(this->buildings[i].pos, p) < Length(this->buildings[i].half_size) + 7) return false;
			}
		}
	}
	const uint8_t kind = away < 14 ? 0 : (pick < 0.86 ? 1 : 2);
	trees.push_back({p, static_cast<float>(tree_size), kind});
	return true;
}

/** Number of a block in the River Bend, or -1. */
int Land::HomeBlock(int bx, int bz) const
{
	if (this->home_blocks.empty()) return -1;
	const int x = bx - static_cast<int>(this->home.x / SPACING) / LandBlock::CELLS, z = bz - static_cast<int>(this->home.z / SPACING) / LandBlock::CELLS;
	return x >= 0 && z >= 0 && x < HOME_BLOCKS && z < HOME_BLOCKS ? z * HOME_BLOCKS + x : -1;
}

/** The River Bend has its trees in one list, as in the first version. */
void Land::PlantHome()
{
	constexpr double SIZE = HOME_CELLS * SPACING;
	const int home_x = static_cast<int>(this->home.x / SPACING), home_z = static_cast<int>(this->home.z / SPACING);
	this->home_blocks.resize(HOME_BLOCKS * HOME_BLOCKS);
	Dice dice(0x9E3779B97F4A7C15ull ^ this->seed);
	std::vector<Tree> all;
	for (int attempt = 0; attempt < 60000 && all.size() < 4200; attempt++) {
		const double px = 8 + dice.Next() * (SIZE - 16);
		const Vec2 p{px, 8 + dice.Next() * (SIZE - 16)};
		const double chance = dice.Next();
		const double tree_size = 0.75 + dice.Next() * 0.55;
		const double pick = dice.Next();
		if (chance > 0.75) continue;
		const int x = static_cast<int>(p.x / SPACING), z = static_cast<int>(p.z / SPACING);
		if (!this->PlantTree(p + this->home, this->AwayFromWater(x, z) - RIVER_HALF_WIDTH, chance, tree_size, pick, all)) continue;
		const int bx = (x + home_x) / LandBlock::CELLS, bz = (z + home_z) / LandBlock::CELLS;
		std::vector<Tree> &block = this->home_blocks[static_cast<size_t>(this->HomeBlock(bx, bz))];
		this->home_trees.push_back(this->BlockKey(bx, bz) * 256 + static_cast<uint32_t>(block.size()));
		block.push_back(all.back());
	}
}

std::vector<Tree> Land::TreesIn(int bx, int bz) const
{
	if (this->plan != nullptr) return this->plan->TreesIn(bx, bz);
	if (const int home_block = this->HomeBlock(bx, bz); home_block >= 0) return this->home_blocks[static_cast<size_t>(home_block)];
	constexpr double SIZE = LandBlock::CELLS * SPACING;
	const int column = bx * LandBlock::CELLS - static_cast<int>(this->home.x / SPACING), row = bz * LandBlock::CELLS - static_cast<int>(this->home.z / SPACING);
	std::vector<Tree> trees;
	Dice dice(this->seed, FloorDivide(column, LandBlock::CELLS), FloorDivide(row, LandBlock::CELLS), 1);
	for (int attempt = 0; attempt < 234; attempt++) {
		const double x = dice.Next() * SIZE;
		const double z = dice.Next() * SIZE;
		const double chance = dice.Next();
		const double tree_size = 0.75 + dice.Next() * 0.55;
		const double pick = dice.Next();
		if (chance > 0.75) continue;
		const double away = this->AwayFromWater(column + static_cast<int>(x / SPACING), row + static_cast<int>(z / SPACING)) - RIVER_HALF_WIDTH;
		this->PlantTree(Vec2{bx * SIZE + x, bz * SIZE + z}, away, chance, tree_size, pick, trees);
	}
	return trees;
}

/* ---- New maps. ---- */

const MapSettings *Land::Settings() const { return this->plan != nullptr ? &this->plan->Settings() : nullptr; }
uint32_t Land::RulesVersion() const { return this->plan != nullptr ? this->plan->Settings().rules : VERSION; }

const std::vector<TownSite> &Land::Towns() const
{
	static const std::vector<TownSite> NOTHING;
	return this->plan != nullptr ? this->plan->Towns() : NOTHING;
}

const std::vector<IndustrySite> &Land::Industries() const
{
	static const std::vector<IndustrySite> NOTHING;
	return this->plan != nullptr ? this->plan->Industries() : NOTHING;
}

const std::vector<Field> &Land::Fields() const
{
	static const std::vector<Field> NOTHING;
	return this->plan != nullptr ? this->plan->Fields() : NOTHING;
}

Climate Land::GetClimate() const { return this->plan != nullptr ? this->plan->Settings().climate : Climate::Temperate; }
double Land::SnowLine() const { return this->plan != nullptr ? this->plan->SnowLine() : std::numeric_limits<double>::infinity(); }

LandZone Land::ZoneAt(Vec2 p) const { return this->plan != nullptr ? this->plan->ZoneAt(p) : LandZone::Normal; }
double Land::DesertAt(Vec2 p) const { return this->plan != nullptr ? this->plan->DesertAt(p) : 0; }

double Land::SnowAt(Vec2 p, double height) const
{
	/* From one level below the line to two levels above it, as the four steps in TileLoopClearAlps() of OpenTTD. */
	const double above = (height - this->SnowLine()) / MapPlan::LEVEL;
	if (above < -1.5) return 0;
	return std::clamp((above + 0.6 * GradientNoise(p * (1 / 47.0), this->seed + 91) + 0.3 * GradientNoise(p * (1 / 13.0), this->seed + 92) + 1) / 3, 0.0, 1.0);
}

GroundCover Land::CoverAt(Vec2 p) const
{
	if (this->plan != nullptr) return this->plan->CoverAt(p);
	if (this->WaterAt(p)) return GroundCover::Water;
	return this->Wood(p) > 0.25 ? GroundCover::Wood : GroundCover::Grass;
}

/* ---- Places. ---- */

/** The buildings of the River Bend stand on the inside of the big bend, close to the river. */
void Land::AddHome()
{
	auto on_bank = [this](double x, double away) { return Vec2{x, HomeRiverCentre(x) + away} + this->home; };
	const double mill_x = 1070;
	auto bank_heading = [](double x) { return Atan2(HomeRiverCentre(x + 1) - HomeRiverCentre(x - 1), 2.0); };
	this->buildings = {
		{BuildingKind::Mill, "The old mill", "Old Mill", on_bank(mill_x, 58), bank_heading(mill_x), {17, 9}, 17},
		{BuildingKind::Warehouse, "The brick warehouse", "Old Mill", on_bank(mill_x + 62, 62), bank_heading(mill_x + 62), {14, 8}, 8},
		{BuildingKind::Barn, "Hill Farm barn", "Hill Farm", this->home + Vec2{520, 1560}, 0.35, {14, 7}, 6},
		{BuildingKind::House, "Hill Farm house", "Hill Farm", this->home + Vec2{556, 1590}, 0.35, {6, 4.5}, 5.5},
		{BuildingKind::Silo, "Hill Farm silo", "Hill Farm", this->home + Vec2{496, 1540}, 0, {3.5, 3.5}, 13},
	};
	for (int i = 0; i < 7; i++) {
		const double x = 1190 + i * 27;
		this->buildings.push_back({BuildingKind::House, "Mill Lane " + std::to_string(i + 1), "Mill Lane", on_bank(x, 120 + (i % 3) * 5), bank_heading(x) + (i % 2 == 0 ? 0.05 : -0.08), {5.5, 4.5}, 5.5});
	}
}

/** Villages with a mill along the rivers, and farms around them. */
void Land::AddPlaces()
{
	static const char *const FIRST[] = {"Ash", "Alder", "Apple", "Barley", "Beck", "Birch", "Black", "Bram", "Bright", "Broad", "Clay", "Cold", "Crow", "Dun", "Elm", "Fair", "Fern", "Fox", "Gold", "Green", "Hart", "Hazel", "Heron", "Holly", "Kings", "Lark", "Long", "Marsh", "Mead", "Nether", "North", "Oak", "Otter", "Pen", "Raven", "Red", "Rye", "Sedge", "Stone", "Swan", "Thorn", "Wether", "White", "Willow", "Winter", "Wood"};
	static const char *const LAST[] = {"bridge", "brook", "bury", "combe", "dale", "field", "ford", "ham", "hurst", "leigh", "ley", "mere", "stead", "stoke", "ton", "wick", "worth"};
	std::set<std::string> names;
	auto name = [&names](Dice &dice) {
		static const char *const EXTRA[] = {"Great ", "Little ", "Upper ", "Lower ", "Old ", "New ", "East ", "West "};
		for (int attempt = 0;; attempt++) {
			/* A large map needs more names than there are simple ones. */
			std::string n = attempt < 8 ? "" : EXTRA[dice.Pick(std::size(EXTRA))];
			n += FIRST[dice.Pick(std::size(FIRST))];
			n += LAST[dice.Pick(std::size(LAST))];
			if (names.insert(n).second) return n;
		}
	};
	auto inside = [this](Vec2 p) { return p.x > 300 && p.z > 300 && p.x < this->CellsX() * SPACING - 300 && p.z < this->CellsZ() * SPACING - 300; };
	auto add_farm = [&](Dice &dice, Vec2 p) {
		if (!inside(p)) return;
		const std::string n = name(dice) + " Farm";
		const double heading = dice.Between(-0.8, 0.8);
		const Vec2 along = FromHeading(heading), left = LeftOf(along);
		this->buildings.push_back({BuildingKind::Barn, n + " barn", n, p, heading, {14, 7}, 6});
		this->buildings.push_back({BuildingKind::House, n + " house", n, p + along * 44 + left * 16, heading, {6, 4.5}, 5.5});
		this->buildings.push_back({BuildingKind::Silo, n + " silo", n, p - along * 29 - left * 10, 0, {3.5, 3.5}, 13});
	};

	const int first_x = FloorDivide(static_cast<int>(-this->home.x), static_cast<int>(PLACE_SPACING)), last_x = -first_x;
	for (int k = this->first_river; k <= this->LastRiver(); k++) {
		const River &river = this->rivers[static_cast<size_t>(k - this->first_river)];
		for (int i = first_x; i <= last_x; i++) {
			Dice dice(this->seed, i, k, 2);
			const double left = i * PLACE_SPACING;
			if (i != 0 || k != 0) {
				/* A village on one bank, with the farm on either side of the valley. */
				const double side = dice.Next() < 0.5 ? 1 : -1;
				const double x = left + dice.Between(350, 1300);
				auto on_bank = [&](double at, double away) { return Vec2{at, Centre(river, at) + side * away} + this->home; };
				auto heading = [&](double at) { return Atan2(Centre(river, at + 1) - Centre(river, at - 1), 2.0) + (side < 0 ? PI : 0); };
				if (inside(on_bank(x, 60)) && inside(on_bank(x + 330, 130))) {
					const std::string n = name(dice);
					this->buildings.push_back({BuildingKind::Mill, n + " Mill", n + " Mill", on_bank(x, 58), heading(x), {17, 9}, 17});
					this->buildings.push_back({BuildingKind::Warehouse, n + " warehouse", n + " Mill", on_bank(x + 62, 62), heading(x + 62), {14, 8}, 8});
					const int houses = 4 + static_cast<int>(dice.Pick(6));
					for (int h = 0; h < houses; h++) {
						const double at = x + 120 + h * 27;
						this->buildings.push_back({BuildingKind::House, n + ", house " + std::to_string(h + 1), n, on_bank(at, 116 + dice.Next() * 14), heading(at) + dice.Between(-0.1, 0.1), {5.5, 4.5}, 5.5});
					}
				}
				const double farm_side = dice.Next() < 0.6 ? 1 : -1;
				const double farm_x = left + dice.Between(200, 1850);
				add_farm(dice, Vec2{farm_x, Centre(river, farm_x) + farm_side * dice.Between(480, 900)} + this->home);
			}
			/* Some farms are on the hills between two rivers. */
			if (dice.Next() < 0.6) {
				const double x = left + dice.Between(200, 1850);
				add_farm(dice, Vec2{x, river.base + RIVER_SPACING * dice.Between(0.46, 0.54)} + this->home);
			}
		}
	}
}

Land::Land(uint32_t seed, MapSize size) : seed(seed), size(size), home{(size.width - 2) * 512.0, (size.height - 2) * 512.0}
{
	/* The lists of the rivers start at a whole number of steps of 8 m. */
	const int beyond = static_cast<int>((BEYOND + 2048) / SPACING);
	this->first_column = -static_cast<int>(this->home.x / SPACING) - beyond;
	const int columns = this->CellsX() + 2 * beyond + 1;
	this->first_river = static_cast<int>(std::floor((-this->home.z - BEYOND - 930) / RIVER_SPACING)) - 1;
	const int last_river = static_cast<int>(std::ceil((this->CellsZ() * SPACING - this->home.z + BEYOND - 930) / RIVER_SPACING)) + 1;
	for (int k = this->first_river; k <= last_river; k++) {
		River r{930, 250, 420, 420, 40, 150, 0, {}};
		if (k != 0) {
			Dice dice(seed, 0, k, 3);
			r.base += k * RIVER_SPACING;
			r.length = dice.Between(380, 560);
			r.amplitude = r.length * dice.Between(0.35, 0.6);
			r.phase = dice.Between(0, 4000);
			r.small_length = dice.Between(130, 190);
			r.small_amplitude = r.small_length * dice.Between(0.12, 0.26);
			r.small_phase = dice.Between(0, 1000);
		}
		r.centres.reserve(static_cast<size_t>(columns));
		for (int c = 0; c < columns; c++) r.centres.push_back(Centre(r, (this->first_column + c) * SPACING));
		this->rivers.push_back(std::move(r));
	}

	this->AddHome();
	this->AddPlaces();
	this->PrepareBuildings();
	this->PlantHome();
	this->MakeChecksum();
}

Land::Land(uint32_t seed, MapSize size, const MapSettings &settings) : plan(std::make_unique<const MapPlan>(seed, size, settings)), seed(seed), size(size)
{
	/* A new game shows this part of the River Bend first. */
	this->home = this->plan->Start() - Vec2{900, 1000};
	this->buildings = this->plan->Buildings();
	this->PrepareBuildings();
	this->MakeChecksum();
}

Land::~Land() = default;

/** Give every building level ground. */
void Land::PrepareBuildings()
{
	for (uint32_t i = 0; i < this->buildings.size(); i++) {
		const Building &b = this->buildings[i];
		const double reach = Length(b.half_size) + 3 + 14 + SPACING;
		constexpr double SIZE = LandBlock::CELLS * SPACING;
		for (int bz = static_cast<int>((b.pos.z - reach) / SIZE); bz <= static_cast<int>((b.pos.z + reach) / SIZE); bz++) {
			for (int bx = static_cast<int>((b.pos.x - reach) / SIZE); bx <= static_cast<int>((b.pos.x + reach) / SIZE); bx++) this->buildings_near[this->BlockKey(bx, bz)].push_back(i);
		}
	}
	/* Later buildings stand on ground that earlier ones have changed. */
	for (uint32_t i = 0; i < this->buildings.size(); i++) this->grounds.push_back(this->HeightAt(this->buildings[i].pos, i));
}

void Land::MakeChecksum()
{
	this->checksum = 0xCBF29CE484222325ull;
	for (int i = 0; i < 64 * 64; i++) {
		const int32_t h = this->At(this->CellsX() * (i % 64) / 63, this->CellsZ() * (i / 64) / 63).height;
		this->checksum = (this->checksum ^ static_cast<uint32_t>(h)) * 0x100000001B3ull;
	}
}

} // namespace rf
