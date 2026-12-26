/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file map_plan.cpp Hills, sea, lakes and rivers of new maps. */

#include "map_plan.h"
#include "parallel.h"

#include "dice.h"
#include "town_names.h"

#include <cassert>
#include <queue>

namespace rf {

static constexpr double WATER = Land::WATER_LEVEL;
static constexpr int MARGIN = 32;       ///< Points of the plan outside the map, on each side.
static constexpr int FADE = 12;         ///< Over so many points, the plan changes into the land further out.
static constexpr int DOMAIN_EDGE = 14;  ///< Rivers stay so many points away from the edge of the plan.
static constexpr double RIVER_REACH = 100; ///< A river shapes the land up to here, from its bank.
static constexpr double SEA_DEPTH = 14;
static constexpr double MOUND_BUCKET = 512; ///< Side of the squares with lists of mounds, in metres.
static constexpr uint32_t NONE = UINT32_MAX;

bool MapSettings::IsValid() const
{
	return this->terrain < TerrainType::End && this->highest_level >= 2 && this->highest_level <= 100 && this->roughness < Roughness::End && this->shape < LandShape::End && this->variety <= 5
		&& this->sea < SeaLevel::End && this->sea_percent >= 2 && this->sea_percent <= 90 && this->sea_sides <= SIDES_RANDOM && this->rivers < RiverAmount::End && this->river_length >= 2 && this->river_bends >= 1
		&& this->towns < TownAmount::End && this->town_number >= 1 && this->town_number <= 5000 && this->city_size >= 1 && this->city_size <= 10
		&& this->town_distance >= 10 && this->town_distance <= 200 && this->town_names < CountTownNameStyles()
		&& this->industries < IndustryAmount::End && this->industry_number >= 1 && this->industry_number <= 10000 && this->trees < TreeAmount::End
		&& this->climate < Climate::End && (this->climate != Climate::Toyland || this->rules >= 1005) && this->snow_percent <= 100 && this->desert_percent <= 100
		&& this->land < LandMaker::End && this->flat_level >= 1 && this->flat_level <= 15 && this->refinery_distance >= 12 && this->refinery_distance <= 128 && this->town_list.size() <= MOST_LISTED_TOWNS
		&& std::all_of(this->town_list.begin(), this->town_list.end(), [](const ListedTown &t) { return !t.name.empty() && t.name.size() <= MAX_TOWN_NAME && t.x >= 0 && t.x <= 1e6 && t.z >= 0 && t.z <= 1e6; });
}

/* ---- Noise. ---- */

double GradientNoise(Vec2 p, uint32_t seed)
{
	static constexpr double A = 0.92387953251128674, B = 0.38268343236508977, C = 0.70710678118654752;
	static constexpr Vec2 DIRECTIONS[16] = {{1, 0}, {A, B}, {C, C}, {B, A}, {0, 1}, {-B, A}, {-C, C}, {-A, B}, {-1, 0}, {-A, -B}, {-C, -C}, {-B, -A}, {0, -1}, {B, -A}, {C, -C}, {A, -B}};
	const double x = std::floor(p.x), z = std::floor(p.z);
	const int ix = static_cast<int>(x), iz = static_cast<int>(z);
	const double fx = p.x - x, fz = p.z - z;
	auto corner = [&](int dx, int dz) {
		uint32_t h = seed ^ (static_cast<uint32_t>(ix + dx) * 0x9E3779B1u) ^ (static_cast<uint32_t>(iz + dz) * 0x85EBCA77u);
		h = (h ^ (h >> 15)) * 0x2C1B3C6Du;
		h = (h ^ (h >> 12)) * 0x297A2D39u;
		const Vec2 g = DIRECTIONS[(h ^ (h >> 15)) >> 28];
		return g.x * (fx - dx) + g.z * (fz - dz);
	};
	auto ease = [](double t) { return t * t * t * (t * (t * 6 - 15) + 10); };
	const double u = ease(fx), v = ease(fz);
	const double low = corner(0, 0) * (1 - u) + corner(1, 0) * u;
	const double high = corner(0, 1) * (1 - u) + corner(1, 1) * u;
	return (low * (1 - v) + high * v) * 1.5;
}

/** Repeatable number from 0 to 1 for a place on a lattice. */
static double LatticeValue(int x, int z, uint32_t seed) { return Dice(seed, x, z, 11).Next(); }

double Blob::Reach(Vec2 p) const
{
	const Vec2 d = p - this->centre;
	const double length = Length(d);
	if (length >= this->radius) return INFINITY;
	if (length < 0.01) return 0;
	/* Waves around the circle, from the sums of angles, so that no arctangent is needed. */
	const double c = d.x / length, s = d.z / length;
	double ck = c, sk = s, edge = 0.5;
	for (size_t k = 0; k < this->cosines.size(); k++) {
		edge += this->cosines[k] * ck + this->sines[k] * sk;
		const double next = ck * c - sk * s;
		sk = sk * c + ck * s;
		ck = next;
	}
	return length / (this->radius * std::clamp(edge, 0.12, 1.0));
}

/* ---- Hills and sea. After src/tgp.cpp. ---- */

/** Highest level for a terrain type and size, from TGPGetMaxHeight(). */
static double HighestLevel(TerrainType type, MapSize size)
{
	static constexpr int LEVELS[5][6] = {
		/* 2 km, 4, 8, 16, 32, 64 */
		{ 3,  3,  3,  4,  5,  7},
		{ 7,  8,  9, 14, 19, 31},
		{ 9, 10, 15, 23, 37, 61},
		{11, 17, 19, 49, 63, 73},
		{19, 25, 31, 67, 75, 87},
	};
	int bucket = 0;
	for (int side = std::min(size.width, size.height); side > 2; side /= 2) bucket++;
	return LEVELS[static_cast<size_t>(type)][bucket];
}

/** Sizes of the hills, from GetAmplitude(). */
void MapPlan::MakeHills()
{
	/* From hills of 64 tiles to bumps of 2 tiles. Smaller ones would be lost between the points of the plan. */
	static constexpr double AMPLITUDES[4][6] = {
		{16000,  5600,  1968,   688,  240,  16},
		{24000, 12800,  6400,  2700, 1024, 128},
		{32000, 19200, 12800,  8000, 3200, 256},
		{48000, 24000, 19200, 16000, 8000, 512},
	};
	static constexpr double LARGER[4] = {3.3, 2.8, 2.3, 1.8};
	const size_t roughness = static_cast<size_t>(this->settings.roughness);
	this->highest = this->settings.terrain == TerrainType::Custom ? this->settings.highest_level : HighestLevel(this->settings.terrain, this->size);
	Dice dice(this->seed, 0, 0, 20);
	auto add = [&](double amplitude, double tiles) {
		const double angle = dice.Between(0, 2 * PI);
		const Vec2 along = FromHeading(angle) * (1 / (tiles * TILE));
		const double x = dice.Between(-500, 500);
		this->octaves.push_back({amplitude / 1024, tiles * TILE, along, {x, dice.Between(-500, 500)}, static_cast<uint32_t>(dice.Next() * 4294967295.0)});
	};
	const int side = std::min(this->size.width, this->size.height);
	/* Regions of high and low land, which OpenTTD does not have. They make a large map less even. */
	if (this->settings.variety > 0 && side >= 8) add(AMPLITUDES[roughness][0] * 0.22 * this->settings.variety, side >= 16 ? 384 : 224);
	/* High mountains need more room. */
	if (this->highest >= 64 && side >= 4) add(AMPLITUDES[roughness][0] * LARGER[roughness], 128);
	for (int i = 0; i < 6; i++) add(AMPLITUDES[roughness][i], 64 >> i);

	/* The sea covers a part of the map, from HeightMapAdjustWaterLevel(). */
	static constexpr double SEA[4] = {70 / 1024.0, 170 / 1024.0, 270 / 1024.0, 420 / 1024.0};
	const double sea = this->settings.sea == SeaLevel::Custom ? this->settings.sea_percent / 100.0 : SEA[static_cast<size_t>(this->settings.sea)];
	const size_t count = static_cast<size_t>(this->nodes_x) * static_cast<size_t>(this->nodes_z);
	std::vector<float> noise(count);
	const size_t rows = static_cast<size_t>(this->nodes_z);
	ForAll(rows, 64, [&](size_t row) {
		const int z = static_cast<int>(row);
		for (int x = 0; x < this->nodes_x; x++) noise[this->Node(x, z)] = static_cast<float>(this->Noise(this->NodePos(x, z)));
	});
	std::vector<float> inside;
	inside.reserve(count);
	for (int z = MARGIN; z < this->nodes_z - MARGIN; z++) inside.insert(inside.end(), noise.begin() + static_cast<ptrdiff_t>(this->Node(MARGIN, z)), noise.begin() + static_cast<ptrdiff_t>(this->Node(this->nodes_x - MARGIN, z)));
	const auto coast = inside.begin() + static_cast<ptrdiff_t>(sea * static_cast<double>(inside.size() - 1));
	std::nth_element(inside.begin(), coast, inside.end());
	this->water_noise = *coast;
	const double top = *std::max_element(inside.begin(), inside.end());
	this->noise_to_level = this->highest / std::max(0.01, top - this->water_noise);

	this->sea_sides = this->settings.sea_sides == SIDES_RANDOM ? static_cast<uint8_t>(dice.Pick(16)) : this->settings.sea_sides;

	this->control.resize(count);
	ForAll(rows, 64, [&](size_t row) {
		const int z = static_cast<int>(row);
		for (int x = 0; x < this->nodes_x; x++) this->control[this->Node(x, z)] = static_cast<float>(this->RawHeight(this->NodePos(x, z), noise[this->Node(x, z)]));
	});
	this->LimitSlopes();
	this->MakeGround();
}

/** Heights at the points themselves, for the rules that look at the whole map. */
void MapPlan::MakeGround()
{
	this->ground.resize(this->control.size());
	ForAll(static_cast<size_t>(this->nodes_z), 64, [this](size_t row) {
		const int z = static_cast<int>(row);
		for (int x = 0; x < this->nodes_x; x++) this->ground[this->Node(x, z)] = static_cast<float>(this->Surface(this->NodePos(x, z)));
	});
}

double MapPlan::Noise(Vec2 p) const
{
	/* Bend the lines a little, so that no straight valleys appear. */
	const Vec2 q = p + Vec2{GradientNoise(p * (1 / 900.0), this->seed + 31), GradientNoise(p * (1 / 900.0), this->seed + 32)} * 110;
	double sum = 0;
	for (const Octave &o : this->octaves) sum += o.amplitude * GradientNoise(Vec2{Dot(q, o.along), Cross(o.along, q)} + o.offset, o.seed);
	return sum;
}

/** More low or more high land, from the sine transforms of HeightMapSineTransform(). Takes and gives a part from 0 to 1. */
double MapPlan::Shape(double h) const
{
	LandShape shape = this->settings.shape;
	if (shape == LandShape::Auto) shape = this->settings.climate == Climate::Arctic ? LandShape::Plateaus : this->settings.climate == Climate::Tropic ? LandShape::Lowlands : LandShape::Normal;
	switch (shape) {
		case LandShape::Lowlands: {
			if (h <= 0.5) return h / 2;
			constexpr double M = 0.25;
			return 0.5 * ((1 - M) * Sin((2 * ((h - 0.5) / 0.5) - 1) * (PI / 2)) + (1 + M));
		}
		case LandShape::Plateaus: {
			if (h >= 0.75) return 1 - (1 - h) / 2;
			constexpr double M = 1 - 0.25 / 2;
			return 0.5 * (Sin((2 * h / 0.75 - 1) * (PI / 2)) + 1) * M;
		}
		default: return 0.5 * (Sin((2 * h - 1) * (PI / 2)) + 1);
	}
}

/** Regions with lakes, lowland, hills or mountains, from HeightMapCurves(). Takes and gives a part from 0 to 1. */
double MapPlan::Region(double h, Vec2 p) const
{
	if (this->settings.variety == 0) return h;
	struct Point { double x, y; };
	static constexpr Point CURVES[4][5] = {
		{{0, 0}, {0.8, 0.13}, {1, 0.4}, {2, 0.4}, {3, 0.4}},
		{{0, 0}, {0.53, 0.13}, {0.8, 0.27}, {1, 0.6}, {2, 0.6}},
		{{0, 0}, {0.53, 0.27}, {0.8, 0.57}, {1, 0.8}, {2, 0.8}},
		{{0, 0}, {0.4, 0.3}, {0.7, 0.8}, {0.92, 0.99}, {1, 0.99}},
	};
	auto apply = [h](size_t curve) {
		const Point *c = CURVES[curve];
		int i = 0;
		while (i < 3 && h >= c[i + 1].x) i++;
		const double t = std::clamp((h - c[i].x) / (c[i + 1].x - c[i].x), 0.0, 1.0);
		return c[i].y + (c[i + 1].y - c[i].y) * t;
	};
	/* The regions have no straight borders. */
	const double region = std::min(this->width, this->depth) / (1 << this->settings.variety);
	const Vec2 q = (p + Vec2{GradientNoise(p * (0.8 / region), this->seed + 33), GradientNoise(p * (0.8 / region), this->seed + 34)} * (region * 0.45)) * (1 / region);
	const double x = std::floor(q.x), z = std::floor(q.z);
	auto ease = [](double t) { return 0.5 * (Sin(Sin((2 * t - 1) * (PI / 2)) * (PI / 2)) + 1); };
	const double fx = ease(q.x - x), fz = ease(q.z - z);
	auto corner = [&](int dx, int dz) { return apply(std::min<size_t>(3, static_cast<size_t>(LatticeValue(static_cast<int>(x) + dx, static_cast<int>(z) + dz, this->seed) * 4))); };
	return (corner(0, 0) * (1 - fx) + corner(1, 0) * fx) * (1 - fz) + (corner(0, 1) * (1 - fx) + corner(1, 1) * fx) * fz;
}

/** Metres from the coast that borders the map, on the land side. Negative in the sea. From HeightMapCoastLines(). */
double MapPlan::InsideCoast(Vec2 p) const
{
	if (this->sea_sides == 0) return INFINITY;
	const double tiles = std::min(this->width, this->depth) / TILE;
	const double jagged = std::min(12 + tiles * tiles / 4096 + std::min(std::max(this->width, this->depth) / std::min(this->width, this->depth), 16.0), 64.0);
	const double smooth = std::min(tiles / 32, 32.0);
	auto layers = [&](double x, double persistence, uint32_t number) {
		double total = 0, most = 0, amplitude = 1, scale = 1 / 64.0;
		for (int i = 0; i < 6; i++) {
			total += ValueNoise({x * scale + i * 0.37, number * 7.37}, this->seed + 40 + number) * amplitude;
			most += amplitude;
			scale *= 2;
			amplitude *= persistence;
		}
		return total / most;
	};
	auto size_of = [](double value) { return std::sqrt(value * value + 0.012); }; // Without points, where the value changes its sign.
	auto width_of_sea = [&](double along, uint32_t side) {
		const double x = along / TILE;
		return TILE * (2 + smooth * (1 + layers(x, 0.2, side * 3)) + jagged * size_of(layers(x, 0.5, side * 3 + 1)) * 1.4 + 8 * size_of(layers(x, 0.8, side * 3 + 2)));
	};
	double inside = INFINITY;
	/* Only look at a coast that can be close. */
	const double far_away = TILE * (2 + 2 * smooth + 1.5 * jagged + 10) + 1200;
	if ((this->sea_sides & SIDE_WEST) != 0 && p.x < far_away) inside = std::min(inside, p.x - width_of_sea(p.z, 0));
	if ((this->sea_sides & SIDE_EAST) != 0 && this->width - p.x < far_away) inside = std::min(inside, this->width - p.x - width_of_sea(p.z, 1));
	if ((this->sea_sides & SIDE_SOUTH) != 0 && p.z < far_away) inside = std::min(inside, p.z - width_of_sea(p.x, 2));
	if ((this->sea_sides & SIDE_NORTH) != 0 && this->depth - p.z < far_away) inside = std::min(inside, this->depth - p.z - width_of_sea(p.x, 3));
	return inside;
}

/** Height from the picture. Outside the map, the land goes on like its edge and slowly gets lower. */
double MapPlan::PictureHeight(Vec2 p) const
{
	const double gx = std::clamp(p.x / CELL, 0.0, this->picture_x - 1.001), gz = std::clamp(p.z / CELL, 0.0, this->picture_z - 1.001);
	const int x = static_cast<int>(gx), z = static_cast<int>(gz);
	double land = 0, height = 0;
	for (int k = 0; k < 4; k++) {
		const uint16_t value = this->settings.picture[static_cast<size_t>(z + k / 2) * static_cast<size_t>(this->picture_x) + static_cast<size_t>(x + k % 2)];
		if (value == 0) continue;
		const double part = (k % 2 != 0 ? gx - x : 1 - gx + x) * (k / 2 != 0 ? gz - z : 1 - gz + z);
		land += part;
		height += part * value;
	}
	if (land <= 0.5) return WATER - SEA_DEPTH;
	const double outside = Distance(p, {std::clamp(p.x, 0.0, this->width), std::clamp(p.z, 0.0, this->depth)});
	return WATER + 1.6 + LEVEL * this->highest * (height / land / 65535) * (1 - 0.95 * Smooth(0, 6000, outside));
}

/**
 * Many single hills on a flat sea, and the highest one counts where they meet. After GenerateTerrain() and GenerateLandscape()
 * in src/landscape.cpp, with the same numbers of hills. OpenTTD takes their shapes from its graphics, and here they are drawn by dice.
 */
void MapPlan::DrawMounds()
{
	/* Kinds of hills: four for the terrain types, and the high ones of the arctic climate. */
	static constexpr int LOWEST[5] = {1, 1, 1, 1, 6}, TALLEST[5] = {3, 5, 7, 9, 12};
	Dice dice(this->seed, 0, 0, 34);
	/* Also outside the map, up to the edge of the plan. */
	const Vec2 low = this->origin, high{this->width - this->origin.x, this->depth - this->origin.z};
	const double blocks = (high.x - low.x) * (high.z - low.z) / (4096.0 * 4096.0);
	this->mounds_x = static_cast<int>((high.x - low.x) / MOUND_BUCKET) + 1;
	this->mounds_z = static_cast<int>((high.z - low.z) / MOUND_BUCKET) + 1;
	this->mound_buckets.resize(static_cast<size_t>(this->mounds_x) * static_cast<size_t>(this->mounds_z));

	/* The part is a triangle between two corners of the map, or -1 for the whole map. */
	auto draw = [&](size_t kind, int number, int part) {
		for (int64_t left = std::lround(number * blocks); left > 0; left--) {
			Mound m;
			m.top = LOWEST[kind] + static_cast<int>(dice.Pick(static_cast<size_t>(TALLEST[kind] - LOWEST[kind] + 1)));
			/* One draw on each line: compilers choose the order inside an expression themselves. */
			const double slope = dice.Between(1.7, 2.9), extra = dice.Between(0, 8);
			const double radius = (9 + m.top * slope + extra) * TILE;
			Vec2 p{dice.Between(low.x, high.x), 0};
			p.z = dice.Between(low.z, high.z);
			const double x = p.x / this->width, z = p.z / this->depth;
			constexpr double GAP = 0.125;
			const bool elsewhere = (part == 0 && x + z > 1 - GAP) || (part == 1 && z < x + GAP) || (part == 2 && x + z < 1 + GAP) || (part == 3 && x < z + GAP);
			m.shape = MakeBlob(dice, p, radius);
			m.steepness = dice.Between(1.1, 1.8);
			if (elsewhere) continue;
			const uint32_t number_of = static_cast<uint32_t>(this->mounds.size());
			this->mounds.push_back(m);
			auto bucket = [](double v, int most) { return std::clamp(static_cast<int>(v / MOUND_BUCKET), 0, most - 1); };
			for (int bz = bucket(p.z - radius - low.z, this->mounds_z); bz <= bucket(p.z + radius - low.z, this->mounds_z); bz++) {
				for (int bx = bucket(p.x - radius - low.x, this->mounds_x); bx <= bucket(p.x + radius - low.x, this->mounds_x); bx++) {
					this->mound_buckets[static_cast<size_t>(bz) * static_cast<size_t>(this->mounds_x) + static_cast<size_t>(bx)].push_back(number_of);
				}
			}
		}
	};
	const int more = static_cast<int>(dice.Pick(128)), part = static_cast<int>(dice.Pick(4));
	if (this->settings.climate == Climate::Arctic) {
		this->highest = TALLEST[4];
		draw(2, 950 + more, -1);
		draw(4, 450 + static_cast<int>(dice.Pick(128)), part);
	} else if (this->settings.climate == Climate::Tropic) {
		this->highest = TALLEST[3];
		draw(0, 170 + more, -1);
		draw(0, 1700 + static_cast<int>(dice.Pick(256)), part);
		draw(3, 410 + static_cast<int>(dice.Pick(128)), part ^ 2);
	} else {
		const size_t kind = std::min<size_t>(static_cast<size_t>(this->settings.terrain), 3);
		const int sea = this->settings.sea == SeaLevel::Custom ? (this->settings.sea_percent < 12 ? 0 : this->settings.sea_percent < 22 ? 1 : this->settings.sea_percent < 34 ? 2 : 3) : static_cast<int>(this->settings.sea);
		this->highest = TALLEST[kind];
		draw(kind, (3 - sea) * 256 + 100 + more, -1);
	}
}

/** Height of the original or flat land. Outside the plan, it goes on like its edge. */
double MapPlan::SimpleHeight(Vec2 p) const
{
	double level = this->settings.flat_level;
	if (this->settings.land == LandMaker::Original) {
		const Vec2 q{std::clamp(p.x, this->origin.x, this->width - this->origin.x), std::clamp(p.z, this->origin.z, this->depth - this->origin.z)};
		const size_t bx = static_cast<size_t>((q.x - this->origin.x) / MOUND_BUCKET), bz = static_cast<size_t>((q.z - this->origin.z) / MOUND_BUCKET);
		level = 0;
		for (uint32_t i : this->mound_buckets[bz * static_cast<size_t>(this->mounds_x) + bx]) {
			const Mound &m = this->mounds[i];
			const double reach = m.shape.Reach(q);
			if (reach < 1) level = std::max(level, m.top * std::min(1.0, (1 - reach) * m.steepness));
		}
	}
	const double tiles = this->InsideCoast(p) / TILE;
	if (level <= 0 || tiles <= 0) return WATER - SEA_DEPTH;
	return WATER + 1.6 + LEVEL * std::min(level, (4 * tiles + tiles * tiles / 2) / 16);
}

/** Hills from a picture, after GreyscaleToMapHeights() in src/heightmap.cpp, and original or flat land. */
void MapPlan::MakeGivenHills()
{
	this->picture_x = this->size.width * MapSettings::PICTURE_POINTS + 1;
	this->picture_z = this->size.height * MapSettings::PICTURE_POINTS + 1;
	if (!this->settings.picture.empty()) {
		this->highest = this->settings.terrain == TerrainType::Custom ? this->settings.highest_level : HighestLevel(this->settings.terrain, this->size);
	} else {
		Dice dice(this->seed, 0, 0, 35);
		this->sea_sides = this->settings.sea_sides == SIDES_RANDOM ? static_cast<uint8_t>(dice.Pick(16)) : this->settings.sea_sides;
		this->highest = this->settings.flat_level;
		if (this->settings.land == LandMaker::Original) this->DrawMounds();
	}
	this->control.resize(static_cast<size_t>(this->nodes_x) * static_cast<size_t>(this->nodes_z));
	ForAll(static_cast<size_t>(this->nodes_z), 64, [this](size_t row) {
		const int z = static_cast<int>(row);
		for (int x = 0; x < this->nodes_x; x++) this->control[this->Node(x, z)] = static_cast<float>(this->RawHeight(this->NodePos(x, z), 0));
	});
	/* The sea gets deeper away from the coast. */
	std::vector<float> &h = this->control;
	constexpr float DEEPER = 3, FIRST = 1;
	auto look = [&](int x, int z, int dx, int dz) {
		float &here = h[this->Node(x, z)];
		if (here >= WATER || x + dx < 0 || z + dz < 0 || x + dx >= this->nodes_x || z + dz >= this->nodes_z) return;
		const float beside = h[this->Node(x + dx, z + dz)];
		here = std::max(here, beside >= WATER ? static_cast<float>(WATER) - FIRST : beside - DEEPER);
	};
	for (int z = 0; z < this->nodes_z; z++) {
		for (int x = 0; x < this->nodes_x; x++) {
			for (int k = 0; k < 4; k++) look(x, z, k == 3 ? 1 : k == 0 ? 0 : -1, k == 1 ? 0 : -1);
		}
	}
	for (int z = this->nodes_z - 1; z >= 0; z--) {
		for (int x = this->nodes_x - 1; x >= 0; x--) {
			for (int k = 0; k < 4; k++) look(x, z, k == 3 ? -1 : k == 0 ? 0 : 1, k == 1 ? 0 : 1);
		}
	}
	this->LimitSlopes();
	this->MakeGround();
}

/** Height before slopes are limited. */
double MapPlan::RawHeight(Vec2 p, double noise) const
{
	if (!this->settings.picture.empty()) return this->PictureHeight(p);
	if (this->settings.land != LandMaker::Regions) return this->SimpleHeight(p);
	double level = (noise - this->water_noise) * this->noise_to_level; // Above the sea.
	const double coast = this->InsideCoast(p);
	if (coast < 1200) {
		/* Rise slowly from the coast, from HeightMapSmoothCoastInDirection(). */
		const double tiles = coast / TILE;
		level = std::min(level, tiles <= 0 ? tiles * 0.12 : (4 * tiles + tiles * tiles / 2) / 16);
	}
	if (level <= 0) return WATER - std::min(SEA_DEPTH, 0.3 - level * LEVEL * 1.2);
	/* A narrow beach, because the curves below are flat at the bottom. */
	const double beach = 1.9 * Smooth(0, 0.5, level) - 0.3;
	const double part = std::min(level / this->highest, 0.999);
	return WATER + beach + LEVEL * this->highest * this->Region(this->Shape(part), p);
}

/** From HeightMapSmoothSlopes(): no point may be much higher than one beside it. */
void MapPlan::LimitSlopes()
{
	/* FixSlopes() allows one level for each tile in a picture. */
	const double straight = (this->settings.picture.empty() ? 7 + 3.0 * static_cast<int>(this->settings.roughness) : 16.0) / 16 * LEVEL * (CELL / TILE) * 0.8;
	const float side = static_cast<float>(straight), diagonal = static_cast<float>(straight * 1.41421356);
	std::vector<float> &h = this->control;
	const int w = this->nodes_x, d = this->nodes_z;
	for (int z = 0; z < d; z++) {
		for (int x = 0; x < w; x++) {
			float &here = h[this->Node(x, z)];
			if (x > 0) here = std::min(here, h[this->Node(x - 1, z)] + side);
			if (z > 0) here = std::min(here, h[this->Node(x, z - 1)] + side);
			if (x > 0 && z > 0) here = std::min(here, h[this->Node(x - 1, z - 1)] + diagonal);
			if (x + 1 < w && z > 0) here = std::min(here, h[this->Node(x + 1, z - 1)] + diagonal);
		}
	}
	for (int z = d - 1; z >= 0; z--) {
		for (int x = w - 1; x >= 0; x--) {
			float &here = h[this->Node(x, z)];
			if (x + 1 < w) here = std::min(here, h[this->Node(x + 1, z)] + side);
			if (z + 1 < d) here = std::min(here, h[this->Node(x, z + 1)] + side);
			if (x + 1 < w && z + 1 < d) here = std::min(here, h[this->Node(x + 1, z + 1)] + diagonal);
			if (x > 0 && z + 1 < d) here = std::min(here, h[this->Node(x - 1, z + 1)] + diagonal);
		}
	}
}

/** Snow covers the chosen part of the land, from CalculateCoverageLine() in src/landscape.cpp. */
void MapPlan::FindSnowLine()
{
	if (this->settings.climate != Climate::Arctic) return;
	std::vector<float> land;
	for (int z = MARGIN; z < this->nodes_z - MARGIN; z++) {
		for (int x = MARGIN; x < this->nodes_x - MARGIN; x++) {
			if (const float h = this->ground[this->Node(x, z)]; h >= WATER) land.push_back(h);
		}
	}
	/* Never on the coast. */
	this->snow_line = WATER + 2 * LEVEL;
	if (land.empty()) return;
	const auto line = land.begin() + static_cast<ptrdiff_t>((100 - this->settings.snow_percent) / 100.0 * static_cast<double>(land.size() - 1));
	std::nth_element(land.begin(), line, land.end());
	const double top = *std::max_element(land.begin(), land.end());
	this->snow_line = std::max(this->snow_line, *line + (this->settings.snow_percent == 0 ? 4 * LEVEL : 0));
	/* OpenTTD keeps two levels between the snow and forests or farms. Low land has less room for that. */
	this->forest_line = this->snow_line + std::clamp((top - this->snow_line) / 4, 0.0, 2 * LEVEL);
	this->farm_line = this->snow_line - std::min((this->snow_line - WATER) / 4, 2 * LEVEL);
}

/** Smooth surface through the points of the plan. Far outside the map, every place is worked out by itself. */
double MapPlan::Surface(Vec2 p) const
{
	const double gx = (p.x - this->origin.x) / CELL, gz = (p.z - this->origin.z) / CELL;
	const double edge = std::min({gx, gz, this->nodes_x - 1 - gx, this->nodes_z - 1 - gz});
	double height = 0;
	const double share = Smooth(2, FADE, edge);
	if (share > 0) {
		const int x = static_cast<int>(std::floor(gx)), z = static_cast<int>(std::floor(gz));
		auto weights = [](double t, double *w) {
			const double s = 1 - t;
			w[0] = s * s * s / 6;
			w[1] = (3 * t * t * t - 6 * t * t + 4) / 6;
			w[2] = (3 * s * s * s - 6 * s * s + 4) / 6;
			w[3] = t * t * t / 6;
		};
		double wx[4], wz[4];
		weights(gx - x, wx);
		weights(gz - z, wz);
		for (int j = 0; j < 4; j++) {
			const float *row = &this->control[this->Node(x - 1, z - 1 + j)];
			height += wz[j] * (wx[0] * row[0] + wx[1] * row[1] + wx[2] * row[2] + wx[3] * row[3]);
		}
	}
	if (share < 1) height = height * share + this->RawHeight(p, this->Noise(p)) * (1 - share);
	return height;
}

size_t MapPlan::NodeNear(Vec2 p) const
{
	const int x = static_cast<int>(std::floor((p.x - this->origin.x) / CELL + 0.5)), z = static_cast<int>(std::floor((p.z - this->origin.z) / CELL + 0.5));
	return this->Node(std::clamp(x, 1, this->nodes_x - 2), std::clamp(z, 1, this->nodes_z - 2));
}

/* ---- Rivers and lakes. After CreateRivers() in src/landscape.cpp. ---- */

/**
 * OpenTTD lets each river search its way down, and makes a lake where it gets stuck. Here the way down is
 * worked out for the whole map at once: water rises from the sea, and every point learns where it would flow.
 */
void MapPlan::MakeRivers()
{
	const size_t count = this->ground.size();
	this->lake_of.assign(count, 0);
	/* Water would not know its way on flat land. */
	if (this->settings.rivers == RiverAmount::None || (this->settings.picture.empty() && this->settings.land == LandMaker::Flat)) return;

	const int w = this->nodes_x;
	const int around[8] = {-1, 1, -w, w, -w - 1, -w + 1, w - 1, w + 1};
	auto in_domain = [&](size_t node) {
		const int x = static_cast<int>(node % static_cast<size_t>(w)), z = static_cast<int>(node / static_cast<size_t>(w));
		return x >= DOMAIN_EDGE && z >= DOMAIN_EDGE && x < this->nodes_x - DOMAIN_EDGE && z < this->nodes_z - DOMAIN_EDGE;
	};
	auto is_sea = [this](size_t node) { return this->ground[node] < WATER; };
	/* The lowest point comes first, and the lowest number when they are equal, on every computer. */
	using Entry = std::pair<float, uint32_t>;
	using Queue = std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>>;

	constexpr float UNSEEN = -1000;
	std::vector<float> filled(count, UNSEEN);
	std::vector<uint32_t> down(count, NONE);
	std::vector<uint8_t> domain(count, 0);
	Queue queue;
	for (size_t i = 0; i < count; i++) domain[i] = in_domain(i);
	auto start_at = [&](size_t i) {
		filled[i] = this->ground[i];
		queue.push({filled[i], static_cast<uint32_t>(i)});
	};
	for (size_t i = 0; i < count; i++) {
		if (domain[i] && is_sea(i)) start_at(i);
	}
	if (queue.empty()) {
		for (size_t i = 0; i < count; i++) {
			if (domain[i] && std::any_of(std::begin(around), std::end(around), [&](int a) { return !domain[i + a]; })) start_at(i);
		}
	}
	while (!queue.empty()) {
		const auto [height, node] = queue.top();
		queue.pop();
		for (int a : around) {
			const size_t next = node + a;
			if (!domain[next] || filled[next] != UNSEEN) continue;
			filled[next] = std::max(this->ground[next], height);
			down[next] = node;
			queue.push({filled[next], static_cast<uint32_t>(next)});
		}
	}

	/* Large hollows become lakes without a way out. Smaller ones wait for a river. */
	constexpr size_t MOST_POINTS = 700; // About 0.7 square kilometres.
	constexpr double SHALLOW = 1.5;
	Dice dice(this->seed, 0, 0, 21);
	std::vector<uint32_t> basin_of(count, 0);
	std::vector<std::vector<uint32_t>> basins(1);
	auto add_lake = [&](const std::vector<uint32_t> &points, double level) {
		const uint32_t number = static_cast<uint32_t>(this->lakes.size());
		Lake lake{level, LakeKind::Open, this->NodePos(this->nodes_x, this->nodes_z), this->origin};
		/* As in TryMakeRiverTerminus(): one in three is a lake, one a wetland with trees, and one a wetland with grass. */
		constexpr size_t SMALLEST_WETLAND = 30;
		if (this->settings.wetlands && points.size() >= SMALLEST_WETLAND) lake.kind = static_cast<LakeKind>(Dice(this->seed, static_cast<int>(number), 0, 27).Pick(3));
		for (uint32_t p : points) {
			this->lake_of[p] = number * 2 + 2;
			const Vec2 pos = this->NodePos(static_cast<int>(p % static_cast<uint32_t>(w)), static_cast<int>(p / static_cast<uint32_t>(w)));
			lake.low = {std::min(lake.low.x, pos.x - CELL), std::min(lake.low.z, pos.z - CELL)};
			lake.high = {std::max(lake.high.x, pos.x + CELL), std::max(lake.high.z, pos.z + CELL)};
		}
		for (uint32_t p : points) {
			for (int a : around) {
				if (this->lake_of[p + a] == 0) this->lake_of[p + a] = number * 2 + 3;
			}
		}
		this->lakes.push_back(lake);
	};
	auto is_lake = [this](size_t node) { return this->lake_of[node] != 0 && this->lake_of[node] % 2 == 0; };
	/** Points that fill up first, from the lowest point of a hollow. */
	auto fill = [&](const std::vector<uint32_t> &basin, size_t most, double highest_level, bool lead) {
		const uint32_t number = basin_of[basin[0]];
		const uint32_t lowest = *std::min_element(basin.begin(), basin.end(), [this](uint32_t a, uint32_t b) { return std::pair(this->ground[a], a) < std::pair(this->ground[b], b); });
		std::vector<uint32_t> points;
		std::vector<uint8_t> &seen = domain; // 2 means that it is in the queue.
		Queue rising;
		rising.push({this->ground[lowest], lowest});
		seen[lowest] = 2;
		double level = this->ground[lowest];
		std::vector<uint32_t> all;
		if (lead) down[lowest] = NONE;
		while (!rising.empty()) {
			const auto [height, node] = rising.top();
			rising.pop();
			all.push_back(node);
			if (height < highest_level && points.size() < most) {
				if (points.size() == all.size() - 1) {
					points.push_back(node);
					level = std::max<double>(level, height);
				}
			} else if (!lead) {
				break;
			}
			for (int a : around) {
				const uint32_t next = node + static_cast<uint32_t>(a);
				if (basin_of[next] != number || seen[next] == 2) continue;
				seen[next] = 2;
				if (lead) down[next] = node;
				rising.push({std::max(this->ground[next], height), next});
			}
		}
		for (uint32_t p : basin) seen[p] = 1;
		return std::pair(points, level);
	};
	for (size_t i = 0; i < count; i++) {
		if (!domain[i] || basin_of[i] != 0 || filled[i] <= this->ground[i]) continue;
		const uint32_t number = static_cast<uint32_t>(basins.size());
		std::vector<uint32_t> basin{static_cast<uint32_t>(i)};
		basin_of[i] = number;
		for (size_t at = 0; at < basin.size(); at++) {
			for (int a : around) {
				const size_t next = basin[at] + a;
				if (!domain[next] || basin_of[next] != 0 || filled[next] != filled[i] || filled[next] <= this->ground[next]) continue;
				basin_of[next] = number;
				basin.push_back(static_cast<uint32_t>(next));
			}
		}
		basins.push_back(std::move(basin));
		const std::vector<uint32_t> &b = basins.back();
		if (b.size() <= MOST_POINTS) continue;
		double lowest = INFINITY;
		for (uint32_t p : b) lowest = std::min<double>(lowest, this->ground[p]);
		if (filled[i] - lowest <= SHALLOW * 2) continue;
		const size_t wanted = 60 + dice.Pick(MOST_POINTS - 60);
		const auto [points, level] = fill(b, wanted, filled[i] - 1.0, true);
		add_lake(points, level);
	}

	/* How much land drains through each point? */
	std::vector<uint8_t> inflows(count, 0);
	std::vector<uint32_t> area(count, 1), ready;
	for (size_t i = 0; i < count; i++) {
		if (down[i] != NONE) inflows[down[i]]++;
	}
	for (size_t i = 0; i < count; i++) {
		if (domain[i] && inflows[i] == 0) ready.push_back(static_cast<uint32_t>(i));
	}
	for (size_t at = 0; at < ready.size(); at++) {
		const uint32_t to = down[ready[at]];
		if (to == NONE) continue;
		area[to] += area[ready[at]];
		if (--inflows[to] == 0) ready.push_back(to);
	}

	/* Rivers. A point of an earlier river is the end of a later one. */
	std::vector<uint32_t> river_at(count, NONE);
	std::vector<RiverPoint> river_points;
	auto pos_of = [&](uint32_t p) { return this->NodePos(static_cast<int>(p % static_cast<uint32_t>(w)), static_cast<int>(p / static_cast<uint32_t>(w))); };
	constexpr uint32_t SPRING_AREA = 24;
	constexpr double WIDENS = 0.8, WIDE = 3; ///< Square kilometres of land that a river drains, where it gets much wider.
	const bool widens = this->settings.rules >= 1006 && (this->settings.land != LandMaker::Original || !this->settings.picture.empty());
	constexpr double SHIP_WIDTH = 30, HIGHEST_FALL = 2.5;
	constexpr int MOST_BENDS = 12; // Further away from its valley, a river would cut through hills.
	auto try_river = [&](double shortest) {
		const Vec2 place{dice.Between(100, this->width - 100), dice.Between(100, this->depth - 100)};
		uint32_t node = static_cast<uint32_t>(this->NodeNear(place));
		if (!domain[node] || is_sea(node)) return false;
		while (area[node] < SPRING_AREA) {
			if (down[node] == NONE) return false;
			node = down[node];
		}
		std::vector<uint32_t> path;
		for (uint32_t at = node; at != NONE; at = down[at]) {
			path.push_back(at);
			if (is_sea(at) || river_at[at] != NONE || (is_lake(at) && down[at] == NONE)) break;
			if (path.size() > count) return false;
		}
		/* The last lake without a way out counts from its shore. */
		if (path.size() < 3 || river_at[node] != NONE || is_sea(node) || is_lake(node)) return false;
		if (Distance(pos_of(node), pos_of(path.back())) < shortest) return false;
		if (is_sea(node) || this->ground[node] < WATER + 1) return false;

		/* Lakes in the hollows on the way. */
		uint32_t last_basin = 0;
		for (uint32_t p : path) {
			const uint32_t number = basin_of[p];
			if (number == 0 || number == last_basin || is_lake(p) || down[p] == NONE) continue;
			last_basin = number;
			const std::vector<uint32_t> &b = basins[number];
			if (b.size() > MOST_POINTS || std::any_of(b.begin(), b.end(), [&](uint32_t q) { return is_lake(q) || river_at[q] != NONE; })) continue;
			double lowest = INFINITY;
			for (uint32_t q : b) lowest = std::min<double>(lowest, this->ground[q]);
			if (filled[p] - lowest <= SHALLOW) continue;
			const double level = filled[p] - 1.0;
			const auto points = fill(b, MOST_POINTS, level, false).first;
			if (points.size() >= 3) add_lake(points, level);
		}

		/* Height of the water, never up. It may not be lower than what comes further on. */
		const size_t n = path.size();
		std::vector<double> lowest(n);
		const uint32_t last = path[n - 1];
		lowest[n - 1] = river_at[last] != NONE ? river_points[river_at[last]].surface : is_lake(last) ? this->lakes[this->lake_of[last] / 2 - 1].level : is_sea(last) ? WATER : std::max<double>(WATER, this->ground[last] - 0.8);
		for (size_t i = n - 1; i-- > 0;) {
			lowest[i] = lowest[i + 1];
			/* Beside a lake, a lower river would let it run empty. */
			const uint32_t lake = this->lake_of[path[i]];
			if (lake != 0) lowest[i] = std::max(lowest[i], this->lakes[lake / 2 - 1].level - (is_lake(path[i]) ? 0 : 0.1));
		}
		std::vector<RiverPoint> points(n);
		double along = 0;
		const double long_length = 4 * this->settings.river_length * TILE;
		for (size_t i = 0; i < n; i++) {
			const Vec2 pos = pos_of(path[i]);
			points[i].pos = pos + Vec2{GradientNoise(pos * (1 / 170.0), this->seed + 51), GradientNoise(pos * (1 / 170.0), this->seed + 52)} * (4.0 * std::min<int>(this->settings.river_bends, MOST_BENDS));
			points[i].half_width = std::clamp(1.6 + 4.6 * std::sqrt(area[path[i]] * CELL * CELL / 1e6), 2.4, 26.0);
			/* From YapfBuildRiver(): a river to the sea gets wider with its length. Here one that drains much land does so too. */
			if (widens) {
				if (i > 0) along += Distance(pos, pos_of(path[i - 1]));
				const double wide = Smooth(WIDENS, WIDE, area[path[i]] * CELL * CELL / 1e6), main = is_sea(last) ? Smooth(long_length / 4, long_length, along) : 0;
				points[i].half_width = std::min(points[i].half_width + 17 * std::max(wide, main), 32.0);
			}
			double surface = std::max(lowest[i], this->ground[path[i]] - 0.9);
			if (i > 0) surface = std::min(surface, points[i - 1].surface);
			points[i].surface = std::max(surface, lowest[i]);
		}
		/* No waterfall where it ends. */
		for (size_t i = n - 1; i-- > 0;) {
			for (size_t ahead = 1; ahead <= 4 && i + ahead < n; ahead++) {
				if (i + ahead == n - 1 || is_lake(path[i + ahead])) points[i].surface = std::max(lowest[i], std::min(points[i].surface, lowest[i + ahead] + 0.12 * static_cast<double>((ahead - 1) * ahead)));
			}
		}
		for (size_t i = 1; i < n; i++) points[i].surface = std::max(lowest[i], std::min(points[i].surface, points[i - 1].surface));
		if (river_at[last] != NONE) {
			points[n - 1] = river_points[river_at[last]];
			points[n - 1].half_width = std::min(points[n - 1].half_width, points[n - 2].half_width);
		}
		/* Round the corners of the path. */
		for (int pass = 0; pass < 10; pass++) {
			std::vector<RiverPoint> before = points;
			for (size_t i = 1; i + 1 < n; i++) {
				points[i].pos = before[i - 1].pos * 0.25 + before[i].pos * 0.5 + before[i + 1].pos * 0.25;
				points[i].half_width = before[i - 1].half_width * 0.25 + before[i].half_width * 0.5 + before[i + 1].half_width * 0.25;
				if (pass < 4 && !is_lake(path[i]) && !is_lake(path[i - 1]) && !is_lake(path[i + 1])) points[i].surface = before[i - 1].surface * 0.25 + before[i].surface * 0.5 + before[i + 1].surface * 0.25;
			}
		}
		if (widens) {
			/* A wide river is level between short falls, as in OpenTTD, so that ships can use it. A level stretch is as high as its lower end. */
			double level = points[n - 1].surface;
			for (size_t i = n - 1; i-- > 0;) {
				RiverPoint &p = points[i];
				if (is_lake(path[i]) || p.half_width < SHIP_WIDTH / 2 || p.surface - level > HIGHEST_FALL || lowest[i] > level || p.surface < level) level = p.surface;
				p.surface = level;
			}
		}
		for (size_t i = 0; i + 1 < n; i++) {
			river_at[path[i]] = static_cast<uint32_t>(river_points.size());
			river_points.push_back(points[i]);
		}
		/* A curve through the points, with one more between each two. */
		River river;
		for (size_t i = 0; i + 1 < n; i++) {
			const RiverPoint &a = points[i], &b = points[i + 1];
			const Vec2 before = points[i > 0 ? i - 1 : 0].pos, after = points[std::min(i + 2, n - 1)].pos;
			river.points.push_back(a);
			river.points.push_back({(a.pos + b.pos) * 0.5625 - (before + after) * 0.0625, (a.surface + b.surface) / 2, (a.half_width + b.half_width) / 2});
		}
		river.points.push_back(points[n - 1]);
		this->rivers.push_back(std::move(river));
		return true;
	};
	const int wells = std::max(1, static_cast<int>(std::ceil((4 << static_cast<int>(this->settings.rivers)) * this->PerBlock4km())));
	const int long_rivers = std::max(1, wells / 10);
	for (int i = 0; i < wells; i++) {
		const double shortest = (i < long_rivers ? 4 : 1) * this->settings.river_length * TILE;
		for (int tries = i < long_rivers ? 512 : 128; tries > 0 && !try_river(shortest); tries--) {}
	}

	std::vector<std::pair<uint32_t, uint32_t>> pairs;
	for (const River &r : this->rivers) {
		for (size_t i = 0; i + 1 < r.points.size(); i++) {
			const RiverPoint &a = r.points[i], &b = r.points[i + 1];
			const double reach = RIVER_REACH + std::max(a.half_width, b.half_width);
			this->AddToBlocks(pairs, {std::min(a.pos.x, b.pos.x) - reach, std::min(a.pos.z, b.pos.z) - reach}, {std::max(a.pos.x, b.pos.x) + reach, std::max(a.pos.z, b.pos.z) + reach}, static_cast<uint32_t>(this->segments.size()));
			this->segments.push_back({a.pos, b.pos, a.surface, b.surface, a.half_width, b.half_width});
		}
	}
	this->block_segments.Fill(*this, pairs);
}

/** Distance of each point to the closest water. */
void MapPlan::MeasureWater()
{
	this->to_water.assign(this->ground.size(), 1e6f);
	for (size_t i = 0; i < this->ground.size(); i++) {
		if (this->ground[i] < WATER || (this->lake_of[i] != 0 && this->lake_of[i] % 2 == 0)) this->to_water[i] = 0;
	}
	for (const Segment &s : this->segments) {
		const int reach = 2;
		const size_t node = this->NodeNear(s.from);
		const int x = static_cast<int>(node % static_cast<size_t>(this->nodes_x)), z = static_cast<int>(node / static_cast<size_t>(this->nodes_x));
		for (int dz = -reach; dz <= reach; dz++) {
			for (int dx = -reach; dx <= reach; dx++) {
				float &d = this->to_water[this->Node(x + dx, z + dz)];
				d = std::min(d, static_cast<float>(std::max(0.0, Distance(this->NodePos(x + dx, z + dz), s.from) - s.from_width)));
			}
		}
	}
	constexpr float SIDE = static_cast<float>(CELL), DIAGONAL = static_cast<float>(CELL * 1.41421356);
	std::vector<float> &h = this->to_water;
	for (int z = 1; z < this->nodes_z; z++) {
		for (int x = 1; x + 1 < this->nodes_x; x++) {
			float &here = h[this->Node(x, z)];
			here = std::min({here, h[this->Node(x - 1, z)] + SIDE, h[this->Node(x, z - 1)] + SIDE, h[this->Node(x - 1, z - 1)] + DIAGONAL, h[this->Node(x + 1, z - 1)] + DIAGONAL});
		}
	}
	for (int z = this->nodes_z - 2; z >= 0; z--) {
		for (int x = this->nodes_x - 2; x > 0; x--) {
			float &here = h[this->Node(x, z)];
			here = std::min({here, h[this->Node(x + 1, z)] + SIDE, h[this->Node(x, z + 1)] + SIDE, h[this->Node(x + 1, z + 1)] + DIAGONAL, h[this->Node(x - 1, z + 1)] + DIAGONAL});
		}
	}
}

/**
 * Deserts are low, and away from water. Everything that is far enough from them is rainforest.
 * After CreateDesertOrRainForest() and CalculateDesertLine() in src/landscape.cpp.
 */
void MapPlan::FindDeserts()
{
	if (this->settings.climate != Climate::Tropic) return;
	constexpr int REACH = 3; // About six tiles.
	constexpr double RIVER_GREEN = 5 * TILE;
	const int w = this->nodes_x, d = this->nodes_z;
	/* The largest value in a square around each point. First along x, then along z. */
	auto spread = [w, d](std::vector<float> &values) {
		std::vector<float> rows(values.size());
		const size_t row = static_cast<size_t>(w);
		for (int z = 0; z < d; z++) {
			const float *from = &values[static_cast<size_t>(z) * row];
			for (int x = 0; x < w; x++) rows[static_cast<size_t>(z) * row + static_cast<size_t>(x)] = *std::max_element(from + std::max(0, x - REACH), from + std::min(w, x + REACH + 1));
		}
		for (int z = 0; z < d; z++) {
			for (size_t x = 0; x < row; x++) {
				float most = rows[static_cast<size_t>(z) * row + x];
				for (int other = std::max(0, z - REACH); other <= std::min(d - 1, z + REACH); other++) most = std::max(most, rows[static_cast<size_t>(other) * row + x]);
				values[static_cast<size_t>(z) * row + x] = most;
			}
		}
	};
	constexpr float NEVER = 1e6f;
	std::vector<float> high(this->ground);
	for (size_t i = 0; i < high.size(); i++) {
		if (this->IsWetNode(i)) high[i] = NEVER;
	}
	spread(high);

	/* Take the lowest line that gives enough desert. */
	std::vector<float> can_be;
	size_t land = 0;
	for (int z = MARGIN; z < d - MARGIN; z++) {
		for (int x = MARGIN; x < w - MARGIN; x++) {
			const size_t node = this->Node(x, z);
			if (this->IsWetNode(node)) continue;
			land++;
			if (high[node] < NEVER) can_be.push_back(high[node]);
		}
	}
	float line = 0;
	const size_t wanted = land * this->settings.desert_percent / 100;
	if (wanted >= can_be.size()) {
		line = NEVER;
	} else if (wanted > 0) {
		std::nth_element(can_be.begin(), can_be.begin() + static_cast<ptrdiff_t>(wanted), can_be.end());
		line = can_be[wanted];
	}

	std::vector<float> desert(high.size());
	for (size_t i = 0; i < high.size(); i++) desert[i] = high[i] < line ? 1.0f : 0.0f;
	std::vector<float> near = desert;
	spread(near);
	this->zones.assign(high.size(), LandZone::Normal);
	for (size_t i = 0; i < high.size(); i++) {
		if (this->IsWetNode(i)) continue;
		if (near[i] == 0) {
			this->zones[i] = LandZone::Rainforest;
		} else if (desert[i] != 0 && this->to_water[i] > RIVER_GREEN) {
			this->zones[i] = LandZone::Desert;
		}
	}
}

double MapPlan::ZoneShare(Vec2 p, LandZone zone) const
{
	if (this->zones.empty()) return 0;
	const double gx = std::clamp((p.x - this->origin.x) / CELL, 0.0, this->nodes_x - 1.001), gz = std::clamp((p.z - this->origin.z) / CELL, 0.0, this->nodes_z - 1.001);
	const int x = static_cast<int>(gx), z = static_cast<int>(gz);
	auto part = [&](int dx, int dz) { return this->zones[this->Node(x + dx, z + dz)] == zone ? 1.0 : 0.0; };
	const double inside = (part(0, 0) * (1 - gx + x) + part(1, 0) * (gx - x)) * (1 - gz + z) + (part(0, 1) * (1 - gx + x) + part(1, 1) * (gx - x)) * (gz - z);
	if (inside == 0 || inside == 1) return inside;
	return std::clamp(inside * 1.6 - 0.3 + 0.35 * GradientNoise(p * (1 / 23.0), this->seed + 93), 0.0, 1.0);
}

double MapPlan::ToWater(Vec2 p) const
{
	const double gx = std::clamp((p.x - this->origin.x) / CELL, 0.0, this->nodes_x - 1.001), gz = std::clamp((p.z - this->origin.z) / CELL, 0.0, this->nodes_z - 1.001);
	const int x = static_cast<int>(gx), z = static_cast<int>(gz);
	const float *low = &this->to_water[this->Node(x, z)], *high = &this->to_water[this->Node(x, z + 1)];
	return (low[0] * (1 - gx + x) + low[1] * (gx - x)) * (1 - gz + z) + (high[0] * (1 - gx + x) + high[1] * (gx - x)) * (gz - z);
}

/* ---- Lists for each block. ---- */

static constexpr int PLAN_BORDER = 8; ///< Blocks of the plan outside the map, on each side.

uint32_t MapPlan::PlanBlock(int bx, int bz) const
{
	const int w = this->BlocksX() + 2 * PLAN_BORDER, d = this->BlocksZ() + 2 * PLAN_BORDER;
	bx += PLAN_BORDER;
	bz += PLAN_BORDER;
	return bx < 0 || bz < 0 || bx >= w || bz >= d ? NONE : static_cast<uint32_t>(bz) * static_cast<uint32_t>(w) + static_cast<uint32_t>(bx);
}

uint32_t MapPlan::CountPlanBlocks() const { return static_cast<uint32_t>(this->BlocksX() + 2 * PLAN_BORDER) * static_cast<uint32_t>(this->BlocksZ() + 2 * PLAN_BORDER); }

static int BlockAt(double at) { return static_cast<int>(std::floor(at / (LandBlock::CELLS * Land::SPACING))); }

void MapPlan::AddToBlocks(std::vector<std::pair<uint32_t, uint32_t>> &pairs, Vec2 low, Vec2 high, uint32_t item) const
{
	for (int bz = BlockAt(low.z); bz <= BlockAt(high.z); bz++) {
		for (int bx = BlockAt(low.x); bx <= BlockAt(high.x); bx++) {
			if (const uint32_t block = this->PlanBlock(bx, bz); block != NONE) pairs.emplace_back(block, item);
		}
	}
}

void MapPlan::BlockLists::Fill(const MapPlan &plan, std::vector<std::pair<uint32_t, uint32_t>> &pairs)
{
	std::sort(pairs.begin(), pairs.end());
	this->starts.assign(plan.CountPlanBlocks() + 1, 0);
	this->items.clear();
	this->items.reserve(pairs.size());
	for (const auto &[block, item] : pairs) {
		this->starts[block + 1]++;
		this->items.push_back(item);
	}
	for (size_t i = 1; i < this->starts.size(); i++) this->starts[i] += this->starts[i - 1];
}

std::pair<const uint32_t *, const uint32_t *> MapPlan::ItemsAt(const BlockLists &lists, Vec2 p) const
{
	const uint32_t block = lists.starts.empty() ? NONE : this->PlanBlock(BlockAt(p.x), BlockAt(p.z));
	if (block == NONE) return {nullptr, nullptr};
	return {lists.items.data() + lists.starts[block], lists.items.data() + lists.starts[block + 1]};
}

/* ---- One place. ---- */

const Lake *MapPlan::WetlandAt(Vec2 p) const
{
	const uint32_t lake = this->lake_of[this->NodeNear(p)];
	if (lake == 0 || lake % 2 != 0) return nullptr;
	const Lake &l = this->lakes[lake / 2 - 1];
	return l.kind == LakeKind::Open ? nullptr : &l;
}

MapPlan::Ground MapPlan::At(Vec2 p) const
{
	double height = this->Surface(p);
	double water = DRY;

	/* Small bumps, which stay away from the coast. */
	static constexpr double BUMPS[4] = {0.25, 0.5, 0.9, 1.5};
	const double above = Smooth(0.5, 9, height - WATER);
	if (above > 0) height += above * BUMPS[static_cast<size_t>(this->settings.roughness)] * (GradientNoise(p * (1 / 83.0), this->seed + 61) + 0.3 * GradientNoise(p * (1 / 29.0), this->seed + 62));
	if (height < WATER) water = WATER;

	double shore_height = -INFINITY;
	const double gx = (p.x - this->origin.x) / CELL, gz = (p.z - this->origin.z) / CELL;
	if (gx >= 1 && gz >= 1 && gx < this->nodes_x - 2 && gz < this->nodes_z - 2) {
		const int x = static_cast<int>(gx), z = static_cast<int>(gz);
		const double fx = gx - x, fz = gz - z;
		const uint32_t corners[4] = {this->lake_of[this->Node(x, z)], this->lake_of[this->Node(x + 1, z)], this->lake_of[this->Node(x, z + 1)], this->lake_of[this->Node(x + 1, z + 1)]};
		const double weights[4] = {(1 - fx) * (1 - fz), fx * (1 - fz), (1 - fx) * fz, fx * fz};
		uint32_t lake = 0;
		double shore = 0;
		for (int i = 0; i < 4; i++) {
			if (corners[i] != 0 && corners[i] % 2 == 0) lake = corners[i];
			if (corners[i] != 0) shore += weights[i];
		}
		if (lake != 0) {
			const double level = this->lakes[lake / 2 - 1].level;
			/* A third of a wetland is water. The rest is just above it. */
			if (this->lakes[lake / 2 - 1].kind != LakeKind::Open) height = std::max(height, level + std::clamp(2.2 * (GradientNoise(p * (1 / 47.0), this->seed + 53) + 0.4 * GradientNoise(p * (1 / 21.0), this->seed + 54)) + 0.3, -1.3, 0.6));
			if (height < level) water = level;
		} else if (shore > 0) {
			/* The shore holds the water, also where a bump would let it out. */
			for (uint32_t c : corners) {
				if (c != 0) shore_height = std::max(shore_height, this->lakes[c / 2 - 1].level + 0.15 - 9 * (1 - shore) * (1 - shore));
			}
			height = std::max(height, shore_height);
		}
	}

	const auto [first, last] = this->ItemsAt(this->block_segments, p);
	if (first == last) return {height, water};
	/* The closest part of a river counts most, and the parts beside it make the changes even. */
	double nearest = INFINITY, half_here = 0, weights = 0, top = 0;
	for (const uint32_t *i = first; i != last; i++) {
		const Segment &s = this->segments[*i];
		const Vec2 d = s.to - s.from;
		const double t = std::clamp(Dot(p - s.from, d) / std::max(0.01, Dot(d, d)), 0.0, 1.0);
		const Vec2 off = p - (s.from + d * t);
		const double half = s.from_width + (s.to_width - s.from_width) * t;
		const double square = Dot(off, off);
		if (square > (RIVER_REACH + half) * (RIVER_REACH + half)) continue;
		const double away = std::sqrt(square) - half;
		const double weight = (RIVER_REACH - away) / ((square + 2) * (square + 2));
		weights += weight;
		top += weight * (s.from_surface + (s.to_surface - s.from_surface) * t);
		if (away >= nearest) continue;
		nearest = away;
		half_here = half;
	}
	if (weights == 0) return {height, water};
	top /= weights;
	if (nearest < 0) {
		const double r = 1 + nearest / half_here;
		const double bed = top - 0.15 - (0.7 + half_here * 0.11) * (1 - r * r * r);
		/* In a lake or the sea, the river only makes the bottom deeper. */
		if (water >= top - 0.3) return {std::min(height, bed), water};
		return {bed, top};
	}
	/* A valley around it, and a bank that keeps the water in. */
	const double high = top + 0.25 + nearest * 0.2 + nearest * nearest * 0.0085;
	const double low = top + std::min(0.8, 0.1 + nearest * 0.2) - 60 * Smooth(14, RIVER_REACH, nearest);
	if (water != DRY) return {std::min(height, high), water};
	return {std::max({std::min(height, high), low, shore_height}), DRY};
}

MapPlan::MapPlan(uint32_t seed, MapSize size, const MapSettings &settings) :
	seed(seed), size(size), settings(settings), width(size.width * 1024.0), depth(size.height * 1024.0),
	nodes_x(size.width * 32 + 1 + 2 * MARGIN), nodes_z(size.height * 32 + 1 + 2 * MARGIN), origin{-MARGIN * CELL, -MARGIN * CELL}
{
	if (this->settings.picture.empty() && this->settings.land == LandMaker::Regions) {
		this->MakeHills();
	} else {
		this->MakeGivenHills();
	}
	this->FindSnowLine();
	this->MakeRivers();
	this->MeasureWater();
	this->FindDeserts();
	this->buckets_x = size.width * 2 + 1;
	this->buckets_z = size.height * 2 + 1;
	for (auto *buckets : {&this->town_buckets, &this->claim_buckets, &this->industry_buckets}) buckets->resize(static_cast<size_t>(this->buckets_x) * static_cast<size_t>(this->buckets_z));
	this->PlaceTowns();
	this->PlaceIndustries();
	this->PlaceFields();
	this->PlaceLandmarks();
	this->PlaceWoods();
}

} // namespace rf
