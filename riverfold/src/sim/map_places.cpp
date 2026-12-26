/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file map_places.cpp Towns, industries, fields and woods of new maps. */

#include "map_plan.h"

#include "industry_sites.h"
#include "town_names.h"

#include <array>
#include <iterator>
#include <set>

namespace rf {

static constexpr double WATER = Land::WATER_LEVEL;
static constexpr double BLOCK = LandBlock::CELLS * Land::SPACING;
static constexpr double BUCKET = 512;
static constexpr double EDGE = 12 * MapPlan::TILE; ///< Towns stay so far from the edge, as in OpenTTD.

/* ---- What is where? ---- */

size_t MapPlan::Bucket(Vec2 p) const
{
	const int x = std::clamp(static_cast<int>(p.x / BUCKET), 0, this->buckets_x - 1), z = std::clamp(static_cast<int>(p.z / BUCKET), 0, this->buckets_z - 1);
	return static_cast<size_t>(z) * static_cast<size_t>(this->buckets_x) + static_cast<size_t>(x);
}

template <typename Tfunc>
void MapPlan::ForNear(const std::vector<std::vector<uint32_t>> &buckets, Vec2 p, double radius, Tfunc func) const
{
	const int x0 = std::max(0, static_cast<int>(std::floor((p.x - radius) / BUCKET))), x1 = std::min(this->buckets_x - 1, static_cast<int>(std::floor((p.x + radius) / BUCKET)));
	const int z0 = std::max(0, static_cast<int>(std::floor((p.z - radius) / BUCKET))), z1 = std::min(this->buckets_z - 1, static_cast<int>(std::floor((p.z + radius) / BUCKET)));
	for (int z = z0; z <= z1; z++) {
		for (int x = x0; x <= x1; x++) {
			for (uint32_t i : buckets[static_cast<size_t>(z) * static_cast<size_t>(this->buckets_x) + static_cast<size_t>(x)]) func(i);
		}
	}
}

void MapPlan::AddClaim(Vec2 p, double radius, uint32_t number)
{
	this->claim_buckets[this->Bucket(p)].push_back(static_cast<uint32_t>(this->claims.size()));
	this->claims.push_back({p, radius, number});
	this->widest_claim = std::max(this->widest_claim, radius);
}

bool MapPlan::IsClaimed(Vec2 p, double radius, uint32_t except) const
{
	bool claimed = false;
	this->ForNear(this->claim_buckets, p, radius + this->widest_claim, [&](uint32_t i) {
		const Claim &c = this->claims[i];
		if ((c.number == UINT32_MAX || c.number != except) && Distance(c.pos, p) < c.radius + radius) claimed = true;
	});
	return claimed;
}

uint32_t MapPlan::TownNear(Vec2 p) const
{
	uint32_t nearest = 0;
	double distance = INFINITY;
	for (double radius = 1024; ; radius *= 2) {
		this->ForNear(this->town_buckets, p, radius, [&](uint32_t i) {
			const double d = Distance(this->towns[i].centre, p);
			if (d > distance || (d == distance && i > nearest)) return;
			distance = d;
			nearest = i;
		});
		if (distance <= radius || radius > this->width + this->depth) return nearest;
	}
}

double MapPlan::Slope(size_t node) const
{
	const size_t w = static_cast<size_t>(this->nodes_x);
	return Length(Vec2{this->ground[node + 1] - this->ground[node - 1], this->ground[node + w] - this->ground[node - w]}) / (2 * CELL);
}

/** Which part of the surroundings is dry, and not much higher or lower? */
double MapPlan::FlatShare(Vec2 p, double radius, double tolerance) const
{
	const size_t middle = this->NodeNear(p);
	const int reach = std::max(1, static_cast<int>(radius / CELL + 0.5));
	int all = 0, good = 0;
	for (int dz = -reach; dz <= reach; dz++) {
		for (int dx = -reach; dx <= reach; dx++) {
			if (dx * dx + dz * dz > reach * reach + 1) continue;
			const size_t node = middle + static_cast<size_t>(static_cast<ptrdiff_t>(dz) * this->nodes_x + dx);
			all++;
			if (this->to_water[node] > 12 && std::abs(this->ground[node] - this->ground[middle]) <= tolerance) good++;
		}
	}
	return static_cast<double>(good) / all;
}

bool MapPlan::IsNearSea(Vec2 p, double radius) const
{
	for (int ring = 1; ring <= 4; ring++) {
		for (int i = 0; i < 16; i++) {
			const Vec2 q = p + FromHeading(i * PI / 8) * (radius * ring / 4);
			if (this->ground[this->NodeNear(q)] < WATER - 1) return true;
		}
	}
	return false;
}

/* ---- Towns. After GenerateTowns() in src/town_cmd.cpp. ---- */

/** Does a name fit the place? Nobody would call a town in the hills "Clacton-on-sea". */
static bool NameFits(const std::string &name, bool sea, bool water)
{
	auto ends = [&name](const char *end) { return name.ends_with(end); };
	if (!sea && (ends("-on-sea") || ends(" Bay"))) return false;
	return water || !(ends(" Bridge") || ends(" Rivers") || ends(" Falls"));
}

/** Towns that the player listed. After LoadTownData() in src/genworld.cpp and TryGenerateNamedTownAroundTile() in src/town_cmd.cpp. */
void MapPlan::PlaceListedTowns()
{
	static constexpr double APART = 20 * TILE; ///< Between the middles of two towns.
	static constexpr int REACH = 16;           ///< Look so many tiles around the place.
	std::vector<Vec2> steps;
	for (int z = -REACH; z <= REACH; z++) {
		for (int x = -REACH; x <= REACH; x++) steps.push_back({x * TILE, z * TILE});
	}
	std::stable_sort(steps.begin(), steps.end(), [](Vec2 a, Vec2 b) { return Dot(a, a) < Dot(b, b); });
	std::set<std::string> names;
	for (const ListedTown &wish : this->settings.town_list) {
		const auto place = !names.insert(wish.name).second ? steps.end() : std::find_if(steps.begin(), steps.end(), [&](Vec2 step) {
			const Vec2 p = Vec2{wish.x, wish.z} + step;
			if (!this->IsInside(p, EDGE) || this->to_water[this->NodeNear(p)] < 30 || this->FlatShare(p, 40, LEVEL) < 0.5 || this->At(p).IsWet()) return false;
			bool free = true;
			this->ForNear(this->town_buckets, p, APART, [&](uint32_t i) { free = free && Distance(this->towns[i].centre, p) >= APART; });
			return free;
		});
		if (place == steps.end()) {
			this->missed_towns.push_back(wish);
			continue;
		}
		/* About so many houses hold these people. */
		int houses = 3;
		while (houses < 5000 && houses * std::min(85, 35 + 2 * houses) < static_cast<int64_t>(wish.people)) houses++;
		TownSite town{wish.name, Vec2{wish.x, wish.z} + *place, 3, wish.city, std::sqrt(houses * 256 * 2 / PI) + 40, wish.people};
		this->town_buckets[this->Bucket(town.centre)].push_back(static_cast<uint32_t>(this->towns.size()));
		this->AddClaim(town.centre, town.radius, UINT32_MAX);
		this->towns.push_back(std::move(town));
	}
}

void MapPlan::PlaceTowns()
{
	if (!this->settings.town_list.empty()) {
		this->PlaceListedTowns();
		/* A map without towns is no game, so then there are others. */
		if (!this->towns.empty()) return;
	}
	Dice dice(this->seed, 0, 0, 22);
	size_t land = 0, all = 0;
	for (int z = 32; z < this->nodes_z - 32; z++) {
		for (int x = 32; x < this->nodes_x - 32; x++) {
			all++;
			if (!this->IsWetNode(this->Node(x, z))) land++;
		}
	}
	/* Counting some more, as Map::ScaleByLandProportion() does. */
	const double land_share = std::min(1.0, static_cast<double>(land) / static_cast<double>(all) * 1.08);
	static constexpr int PER_MAP[4] = {5, 11, 23, 46};
	const int number = this->settings.towns == TownAmount::Custom ? this->settings.town_number
		: std::max(1, static_cast<int>(std::lround((PER_MAP[static_cast<size_t>(this->settings.towns)] + static_cast<int>(dice.Pick(8))) * this->PerBlock4km() * land_share)));

	/* OpenTTD draws all sizes from 8 to 23. Here there are hamlets too, and a few cities that are much larger than the others. */
	struct Wish { int size; bool city; };
	std::vector<Wish> wishes;
	const int share = this->settings.city_share;
	const int city_offset = share == 0 ? 0 : static_cast<int>(dice.Pick(static_cast<size_t>(share)));
	const double largest = std::clamp(0.9 + 0.75 * std::sqrt(std::sqrt(this->width * this->depth) / 1024 / 2), 1.0, 5.0);
	int cities = 0;
	for (int i = 0; i < number; i++) {
		if (share != 0 && (i + city_offset) % share == 0) {
			const double factor = std::max(1.0, largest / std::sqrt(1.0 + cities));
			cities++;
			wishes.push_back({static_cast<int>(std::lround(dice.Between(11, 23) * factor * this->settings.city_size / 2)), true});
		} else if (dice.Next() < 0.35) {
			wishes.push_back({3 + static_cast<int>(dice.Pick(5)), false});
		} else {
			wishes.push_back({8 + static_cast<int>(dice.Pick(16)), false});
		}
	}
	std::stable_sort(wishes.begin(), wishes.end(), [](const Wish &a, const Wish &b) { return a.size * (a.city ? 2 : 1) > b.size * (b.city ? 2 : 1); });

	std::set<std::string> names;
	const double distance = this->settings.town_distance * TILE;
	double largest_radius = 0;
	for (const Wish &wish : wishes) {
		const int houses = wish.size * (wish.city ? 2 : 1);
		const double radius = std::sqrt(houses * 256 * 2 / PI) + 40;
		const bool large = houses >= 34;
		const int wanted = large ? 24 : houses >= 16 ? 8 : 3;
		std::optional<Vec2> best;
		double best_score = -INFINITY;
		const int most_tries = this->towns.empty() ? 5000 : 40 * wanted;
		for (int tries = 0, found = 0; tries < most_tries && found < wanted; tries++) {
			const double edge = EDGE + radius * 0.5;
			const double px = dice.Between(edge, this->width - edge);
			const Vec2 p{px, dice.Between(edge, this->depth - edge)};
			const size_t node = this->NodeNear(p);
			if (this->to_water[node] < 30 || this->FlatShare(p, 40, LEVEL) < 0.5) continue;
			bool free = true;
			double nearest_large = 1e9;
			this->ForNear(this->town_buckets, p, std::max({distance, radius + largest_radius + 80, large ? 6000.0 : 0.0}), [&](uint32_t i) {
				const TownSite &t = this->towns[i];
				const double d = Distance(t.centre, p);
				if (d < std::max(distance, t.radius + radius + 80)) free = false;
				if (t.size * (t.city ? 2 : 1) >= 34) nearest_large = std::min(nearest_large, d);
			});
			if (!free || this->At(p).IsWet()) continue;
			found++;
			const double water = this->to_water[node];
			double score = 2.5 * this->FlatShare(p, std::max(64.0, radius), LEVEL) - Smooth(30, 160, this->ground[node] - WATER) - 4 * this->Slope(node) + dice.Next() * 0.8;
			score += 0.6 * Smooth(radius + 1200, radius + 100, water);
			if (large) score += 1.6 * Smooth(0, 6000, nearest_large);
			if (score <= best_score) continue;
			best_score = score;
			best = p;
		}
		if (!best) continue;

		TownSite town{"", *best, wish.size, wish.city, radius, static_cast<uint32_t>(houses * std::min(85, 35 + 2 * houses))};
		const bool sea = this->IsNearSea(*best, 900 + radius), water = this->to_water[this->NodeNear(*best)] < radius + 250;
		for (int tries = 0; tries < 2000; tries++) {
			town.name = MakeTownName(this->settings.town_names, static_cast<uint32_t>(dice.Next() * 4294967295.0));
			if ((tries < 200 && !NameFits(town.name, sea, water)) || town.name.empty()) continue;
			if (names.insert(town.name).second) break;
			town.name.clear();
		}
		if (town.name.empty()) continue;
		this->town_buckets[this->Bucket(*best)].push_back(static_cast<uint32_t>(this->towns.size()));
		this->AddClaim(*best, radius, UINT32_MAX);
		largest_radius = std::max(largest_radius, radius);
		this->towns.push_back(std::move(town));
	}
}

/* ---- Industries. After GenerateIndustries() in src/industry_cmd.cpp and src/table/build_industry.h. ---- */

/** Ground that an industry needs in metres. */
static double SiteRadius(IndustryKind kind)
{
	return IndustryRadius(kind) + 6;
}

bool MapPlan::Suits(IndustryKind kind, Vec2 p, double height) const
{
	switch (kind) {
		case IndustryKind::Forest: return height >= this->forest_line;
		case IndustryKind::Farm: return height < this->farm_line;
		case IndustryKind::TropicFarm:
		case IndustryKind::FruitPlantation:
		case IndustryKind::RubberPlantation:
		case IndustryKind::TropicFactory: return this->ZoneAt(p) != LandZone::Desert;
		case IndustryKind::WaterSupply:
		case IndustryKind::WaterTower: return this->ZoneAt(p) == LandZone::Desert;
		case IndustryKind::LumberMill: return this->ZoneAt(p) == LandZone::Rainforest;
		case IndustryKind::BubbleGenerator: return height <= WATER + placement::HIGHEST_BUBBLES;
		default: return true;
	}
}

std::optional<double> MapPlan::SiteScore(IndustryKind kind, Vec2 p) const
{
	const IndustryPlacement &rules = GetIndustryPlacement(kind);
	const double radius = SiteRadius(kind);
	if (rules.IsInTown() || !this->IsInside(p, radius + 40)) return std::nullopt;
	const size_t node = this->NodeNear(p);
	if (!this->Suits(kind, p, this->ground[node])) return std::nullopt;
	if (rules.ground == IndustryGround::MapEdge || rules.ground == IndustryGround::Sea) {
		const double x = this->RefineryStrip(this->width), z = this->RefineryStrip(this->depth);
		if (p.x > x && p.x < this->width - x && p.z > z && p.z < this->depth - z) return std::nullopt;
	}
	if (rules.ground == IndustryGround::NearTown) {
		if (this->towns.empty()) return std::nullopt;
		const TownSite &near = this->towns[this->TownNear(p)];
		if (Distance(p, near.centre) > near.radius + radius + 90) return std::nullopt;
	}
	if (this->IsClaimed(p, radius + 20)) return std::nullopt;
	bool conflict = false;
	this->ForNear(this->industry_buckets, p, placement::CONFLICT_DISTANCE, [&](uint32_t i) {
		const IndustrySite &other = this->industries[i];
		const Vec2 d = other.pos - p;
		if (std::find(rules.conflicts.begin(), rules.conflicts.end(), other.kind) != rules.conflicts.end() && std::max(std::abs(d.x), std::abs(d.z)) <= placement::CONFLICT_DISTANCE) conflict = true;
	});
	if (conflict) return std::nullopt;

	/* Leave a farm its land. */
	this->ForNear(this->industry_buckets, p, 420, [&](uint32_t i) {
		const IndustrySite &other = this->industries[i];
		if (other.kind == IndustryKind::Farm && Distance(other.pos, p) < (kind == IndustryKind::Farm ? 420 : 200 + radius)) conflict = true;
	});
	if (conflict) return std::nullopt;

	const double above = this->ground[node] - WATER;
	if (rules.ground == IndustryGround::Sea) {
		/* In the open sea. */
		if (above > -5 || this->ground[node] >= WATER) return std::nullopt;
		for (int i = 0; i < 8; i++) {
			if (this->ground[this->NodeNear(p + FromHeading(i * PI / 4) * 90)] > WATER - 2) return std::nullopt;
		}
		return -above / 14;
	}
	const double water = this->to_water[node];
	const bool hilly = kind == IndustryKind::CoalMine || kind == IndustryKind::IronOreMine || kind == IndustryKind::GoldMine || kind == IndustryKind::CopperMine || kind == IndustryKind::DiamondMine || kind == IndustryKind::SugarMine || kind == IndustryKind::ToffeeQuarry;
	const bool rural = hilly || IsPlantation(kind) || kind == IndustryKind::LumberMill || kind == IndustryKind::OilWells || kind == IndustryKind::ColaWells;
	const double slope = this->Slope(node);
	if (water < radius + 8 || slope > (rural ? 0.2 : 0.13)) return std::nullopt;
	const double flat = this->FlatShare(p, radius, rural ? LEVEL * 1.3 : LEVEL * 0.8);
	if (flat < 0.8) return std::nullopt;

	/* The plan is too coarse for small rivers and the edge of lakes. */
	for (int i = 0; i < 24; i++) {
		if (this->At(p + FromHeading(i * PI / 6) * (i < 12 ? radius : radius * 0.55)).IsWet()) return std::nullopt;
	}

	/* From here on, what makes a place better. OpenTTD takes any place. */
	const double town = this->towns.empty() ? 1e9 : Distance(p, this->towns[this->TownNear(p)].centre);
	double score = flat;
	switch (kind) {
		case IndustryKind::CoalMine:
		case IndustryKind::IronOreMine:
		case IndustryKind::GoldMine:
		case IndustryKind::CopperMine:
		case IndustryKind::DiamondMine:
		case IndustryKind::SugarMine:
		case IndustryKind::ToffeeQuarry: {
			/* At the foot of a hill, and high up. */
			double highest_near = 0;
			for (int i = 0; i < 12; i++) highest_near = std::max<double>(highest_near, this->ground[this->NodeNear(p + FromHeading(i * PI / 6) * 260)]);
			score += 1.6 * Smooth(5, 50, highest_near - this->ground[node]) + 0.8 * Smooth(5, 0.45 * LEVEL * this->highest, above);
			break;
		}
		case IndustryKind::PowerStation: score += 1.2 * Smooth(900, 80, water) + 0.3 * Smooth(3000, 500, town); break;
		case IndustryKind::OilRefinery: score += 1.5 * (this->IsNearSea(p, 500) ? 1 : 0) + Smooth(900, 80, water); break;
		case IndustryKind::Factory:
		case IndustryKind::FoodPlant:
		case IndustryKind::TropicFactory:
		case IndustryKind::TropicFoodPlant:
		case IndustryKind::PrintingWorks:
		case IndustryKind::SweetFactory:
		case IndustryKind::ToyFactory:
		case IndustryKind::FizzyDrinkFactory:
		case IndustryKind::SteelMill: score += Smooth(2500, 400, town) + 0.6 * Smooth(1200, 100, water) + this->FlatShare(p, 160, LEVEL * 0.8); break;
		case IndustryKind::Farm:
		case IndustryKind::TropicFarm: {
			const double fields = this->FlatShare(p, 230, LEVEL * 1.8);
			int free = 0;
			for (int i = 0; i < 12; i++) free += !this->IsClaimed(p + FromHeading(i * PI / 6) * 170, 40);
			if (fields < 0.65 || free < 8) return std::nullopt;
			if (this->settings.climate != Climate::Temperate) {
				/* The fields must also stay away from the snow and the desert, and out of the water. */
				int low = 0;
				for (int i = 0; i < 24; i++) {
					const Vec2 field = p + FromHeading(i * PI / 12) * (i % 2 == 0 ? 220 : 380);
					if (!this->IsInside(field, 70)) continue;
					const size_t at = this->NodeNear(field);
					low += this->SuitsField(at) && this->to_water[at] > 30 && this->Slope(at) < 0.22 && !this->IsClaimed(field, 45);
				}
				if (low < 14) return std::nullopt;
				score += 0.08 * low;
				for (const IndustrySite &other : this->industries) {
					if (HasFields(other.kind)) score -= 2 * (1 - Smooth(500, 1100, Distance(other.pos, p)));
				}
			}
			score += 3 * fields - Smooth(30, 120, above) + 0.5 * Smooth(250, 700, town);
			break;
		}
		case IndustryKind::FruitPlantation:
		case IndustryKind::RubberPlantation:
		case IndustryKind::CandyflossForest:
			if (this->FlatShare(p, 180, LEVEL * 3) < 0.75) return std::nullopt;
			for (int i = 0; i < 8; i++) score += this->ZoneAt(p + FromHeading(i * PI / 4) * 220) == LandZone::Desert ? -0.15 : 0;
			score += Smooth(200, 900, town);
			break;
		case IndustryKind::WaterSupply: score += Smooth(300, 900, town) * Smooth(6000, 2000, town); break;
		case IndustryKind::Forest: {
			if (this->FlatShare(p, 200, LEVEL * 5) < 0.75) return std::nullopt;
			score += Smooth(8, 60, above) + Smooth(300, 1200, town) + 0.6 * this->WoodNoise(p);
			break;
		}
		case IndustryKind::Sawmill:
		case IndustryKind::PaperMill: {
			/* Not beside a forest, but not too far either. */
			double forest = 1e9;
			this->ForNear(this->industry_buckets, p, 4000, [&](uint32_t i) {
				if (this->industries[i].kind == IndustryKind::Forest) forest = std::min(forest, Distance(this->industries[i].pos, p));
			});
			score += Smooth(700, 1500, forest) * Smooth(5000, 3000, forest) + 0.5 * Smooth(1200, 60, water);
			break;
		}
		default: break;
	}
	return score;
}

/** As PlaceInitialIndustry(), but out of a few good places it takes the best. */
bool MapPlan::PlaceIndustry(IndustryKind kind, Dice &dice, bool try_hard, std::vector<std::vector<uint32_t>> &towns_with)
{
	std::vector<uint32_t> &used = towns_with[static_cast<size_t>(kind)]; // One of each in the surroundings of a town.
	if (used.empty()) used.assign(this->towns.size(), 0);
	const IndustryPlacement &rules = GetIndustryPlacement(kind);
	IndustrySite site;
	site.kind = kind;
	site.radius = SiteRadius(kind);
	double best_score = -INFINITY;
	const double strip = this->RefineryStrip(std::min(this->width, this->depth));
	const int most_tries = try_hard ? 4000 : 250;
	for (int tries = 0, found = 0; tries < most_tries && found < 6; tries++) {
		Vec2 p{dice.Between(0, this->width), 0};
		p.z = dice.Between(0, this->depth);
		if (rules.ground == IndustryGround::MapEdge || rules.ground == IndustryGround::Sea) {
			/* Look where it can be. */
			const double in = dice.Between(0, strip);
			switch (dice.Pick(4)) {
				case 0: p.x = in; break;
				case 1: p.x = this->width - in; break;
				case 2: p.z = in; break;
				default: p.z = this->depth - in; break;
			}
		} else if (rules.ground == IndustryGround::NearTown) {
			const TownSite &town = this->towns[dice.Pick(this->towns.size())];
			const double angle = dice.Between(-PI, PI);
			p = town.centre + FromHeading(angle) * (town.radius + site.radius + dice.Between(20, 90));
		}
		const std::optional<double> score = this->SiteScore(kind, p);
		if (!score) continue;
		const uint32_t town = this->TownNear(p);
		if (used[town] != 0) continue;
		found++;
		if (*score + dice.Next() * 0.5 <= best_score) continue;
		best_score = *score;
		site.pos = p;
		site.town = town;
	}
	if (best_score == -INFINITY) return false;
	/* Along the slope, or with some variation on flat land. */
	const size_t node = this->NodeNear(site.pos), w = static_cast<size_t>(this->nodes_x);
	const Vec2 up{this->ground[node + 1] - this->ground[node - 1], this->ground[node + w] - this->ground[node - w]};
	site.heading = Length(up) > 1.5 ? Atan2(up.x, -up.z) + dice.Between(-0.15, 0.15) : dice.Between(-PI, PI);
	used[site.town] = 1;
	site.name = IndustrySiteName(kind, this->towns[site.town].name);
	site.first_building = static_cast<uint32_t>(this->buildings.size());
	std::vector<Building> parts = IndustryBuildings(kind, site.name, site.name, site.pos, site.heading);
	site.buildings = static_cast<uint32_t>(parts.size());
	std::move(parts.begin(), parts.end(), std::back_inserter(this->buildings));
	const uint32_t number = static_cast<uint32_t>(this->industries.size());
	this->industry_buckets[this->Bucket(site.pos)].push_back(number);
	this->AddClaim(site.pos, site.radius, number);
	this->industries.push_back(std::move(site));
	return true;
}

void MapPlan::PlaceIndustries()
{
	if (this->settings.industries == IndustryAmount::None || this->towns.empty()) return;
	Dice dice(this->seed, 0, 0, 23);
	static constexpr int PER_MAP[6] = {0, 0, 10, 25, 55, 80};
	const bool custom = this->settings.industries == IndustryAmount::Custom;
	const double number = custom ? this->settings.industry_number : PER_MAP[static_cast<size_t>(this->settings.industries)] * this->PerBlock4km();
	/* The coast grows slower than the land. */
	const double coast = (this->width + this->depth) / 8192;
	std::array<double, INDUSTRY_KINDS> chances{};
	double all_chances = 0;
	for (size_t i = 0; i < INDUSTRY_KINDS; i++) {
		const IndustryPlacement &rules = GetIndustryPlacement(static_cast<IndustryKind>(i));
		chances[i] = rules.map_chance[static_cast<size_t>(this->settings.climate)] * (rules.ground == IndustryGround::MapEdge ? coast : this->PerBlock4km());
		all_chances += chances[i];
	}
	size_t dry = 0;
	for (size_t i = 0; i < this->ground.size(); i++) dry += !this->IsWetNode(i);
	const double land_share = custom ? 1 : std::min(1.0, static_cast<double>(dry) / static_cast<double>(this->ground.size()) * 1.08);

	/* Temperate rigs and banks only open during the game, and those in towns when these are built. So everything stands on land. */
	std::vector<std::vector<uint32_t>> towns_with(INDUSTRY_KINDS);
	int total = static_cast<int>(number * land_share);
	/* One of each, whatever the chances say. Forests come before sawmills. */
	const bool arctic = this->settings.climate == Climate::Arctic;
	const bool tropic = this->settings.climate == Climate::Tropic;
	if (arctic) this->town_industries = {IndustryKind::GoldBank};
	if (tropic) this->town_industries = {IndustryKind::DiamondBank, IndustryKind::WaterTower};
	const bool toyland = this->settings.climate == Climate::Toyland;
	for (IndustryKind kind : toyland ? std::vector{IndustryKind::CandyflossForest, IndustryKind::ToyShop, IndustryKind::SugarMine, IndustryKind::ToffeeQuarry, IndustryKind::SweetFactory, IndustryKind::BatteryFarm, IndustryKind::PlasticFountains, IndustryKind::ToyFactory, IndustryKind::ColaWells, IndustryKind::BubbleGenerator, IndustryKind::FizzyDrinkFactory}
			: arctic ? std::vector{IndustryKind::Forest, IndustryKind::Farm, IndustryKind::CoalMine, IndustryKind::PowerStation, IndustryKind::PaperMill, IndustryKind::PrintingWorks, IndustryKind::FoodPlant, IndustryKind::GoldMine, IndustryKind::OilWells, IndustryKind::OilRefinery}
			: tropic ? std::vector{IndustryKind::RubberPlantation, IndustryKind::TropicFarm, IndustryKind::FruitPlantation, IndustryKind::CopperMine, IndustryKind::WaterSupply, IndustryKind::TropicFoodPlant, IndustryKind::TropicFactory, IndustryKind::DiamondMine, IndustryKind::OilWells, IndustryKind::OilRefinery}
			: std::vector{IndustryKind::Forest, IndustryKind::CoalMine, IndustryKind::PowerStation, IndustryKind::Sawmill, IndustryKind::Farm, IndustryKind::IronOreMine, IndustryKind::SteelMill, IndustryKind::Factory, IndustryKind::OilWells, IndustryKind::OilRefinery}) {
		this->PlaceIndustry(kind, dice, true, towns_with);
		total--;
	}
	for (; total > 0; total--) {
		double pick = dice.Next() * all_chances;
		IndustryKind kind = IndustryKind::Farm;
		for (size_t i = 0; i < chances.size(); i++) {
			pick -= chances[i];
			if (pick >= 0) continue;
			kind = static_cast<IndustryKind>(i);
			break;
		}
		if (GetIndustryPlacement(kind).IsInTown()) {
			this->town_industries.push_back(kind);
		} else {
			this->PlaceIndustry(kind, dice, false, towns_with);
		}
	}

	/* The player starts at a town with a lot to do around it. */
	double best = -INFINITY;
	for (const TownSite &town : this->towns) {
		std::array<bool, INDUSTRY_KINDS> has{};
		this->ForNear(this->industry_buckets, town.centre, 2500, [&](uint32_t i) {
			if (Distance(this->industries[i].pos, town.centre) < 2500) has[static_cast<size_t>(this->industries[i].kind)] = true;
		});
		const auto both = [&](IndustryKind a, IndustryKind b) { return has[static_cast<size_t>(a)] && has[static_cast<size_t>(b)] ? 1.0 : 0.0; };
		const double edge = std::min({town.centre.x, town.centre.z, this->width - town.centre.x, this->depth - town.centre.z});
		const double score = 2 * both(IndustryKind::CoalMine, IndustryKind::PowerStation) + 2 * both(IndustryKind::RubberPlantation, IndustryKind::TropicFactory) + both(IndustryKind::CopperMine, IndustryKind::TropicFactory) + both(IndustryKind::FruitPlantation, IndustryKind::TropicFoodPlant) + both(IndustryKind::Forest, arctic ? IndustryKind::PaperMill : IndustryKind::Sawmill) + both(IndustryKind::Farm, arctic ? IndustryKind::FoodPlant : IndustryKind::Factory)
			+ both(IndustryKind::SugarMine, IndustryKind::SweetFactory) + both(IndustryKind::ToffeeQuarry, IndustryKind::SweetFactory) + both(IndustryKind::ColaWells, IndustryKind::FizzyDrinkFactory) + both(IndustryKind::PlasticFountains, IndustryKind::ToyFactory)
			+ Smooth(0, 3000, town.people) + 1.5 * Smooth(0, 1500, edge);
		if (score <= best) continue;
		best = score;
		this->start = town.centre;
	}
}

/* ---- Fields. After PlantFarmField() in src/industry_cmd.cpp. ---- */

Blob MapPlan::MakeBlob(Dice &dice, Vec2 centre, double radius)
{
	Blob blob{centre, radius, {}, {}};
	double size = 0.13;
	for (size_t i = 0; i < blob.cosines.size(); i++) {
		blob.cosines[i] = dice.Between(-size, size);
		blob.sines[i] = dice.Between(-size, size);
		size *= 0.78;
	}
	return blob;
}

/** Is a point inside a shape with four corners, given counterclockwise? */
bool IsIn(const Field &f, Vec2 p)
{
	for (size_t i = 0; i < 4; i++) {
		if (Cross(f.corners[(i + 1) % 4] - f.corners[i], p - f.corners[i]) < 0) return false;
	}
	return true;
}

Dice FarmLand::DiceFor(uint32_t seed, Vec2 farm)
{
	return Dice(seed, static_cast<int>(farm.x), static_cast<int>(farm.z), 24);
}

FarmLand::FarmLand(Dice &dice, Vec2 farm, double heading, Climate climate) : land(MapPlan::MakeBlob(dice, farm, dice.Between(520, 760)))
{
	const Vec2 along = FromHeading(heading), left = LeftOf(along);
	/* Arctic fields are larger, but the snow leaves them less room. */
	const double larger = climate == Climate::Arctic ? 1.2 : 1;
	const double wide = dice.Between(66, 108) * larger, deep = dice.Between(66, 108) * larger;
	for (int j = 0; j <= SIDE; j++) {
		for (int i = 0; i <= SIDE; i++) {
			/* The farm itself lies in the middle of a square. */
			const double x = (i - REACH - 0.5 + dice.Between(-0.13, 0.13)) * wide, z = (j - REACH - 0.5 + dice.Between(-0.13, 0.13)) * deep;
			this->corners[static_cast<size_t>(j)][static_cast<size_t>(i)] = farm + along * x + left * z;
		}
	}
}

Field FarmLand::FieldOn(int column, int row) const
{
	const size_t i = static_cast<size_t>(column), j = static_cast<size_t>(row);
	const Vec2 square[4] = {this->corners[j][i], this->corners[j][i + 1], this->corners[j + 1][i + 1], this->corners[j + 1][i]};
	const Vec2 middle = (square[0] + square[1] + square[2] + square[3]) * 0.25;
	Field field;
	for (size_t k = 0; k < 4; k++) field.corners[k] = square[k] + (middle - square[k]) * (3.5 / Distance(middle, square[k]));
	return field;
}

uint8_t FarmLand::PickFence(uint32_t roll, Climate climate)
{
	static constexpr uint8_t FENCES[16] = {1, 1, 1, 1, 1, 3, 3, 4, 4, 4, 5, 5, 5, 6, 6, 6};
	return climate == Climate::Arctic ? 3 : FENCES[roll % 16];
}

void MapPlan::PlaceFields()
{
	std::vector<std::vector<uint32_t>> centres(this->claim_buckets.size());
	std::vector<std::pair<uint32_t, uint32_t>> pairs;
	for (uint32_t number = 0; number < this->industries.size(); number++) {
		const IndustrySite &farm = this->industries[number];
		if (!HasFields(farm.kind)) continue;
		Dice dice = FarmLand::DiceFor(this->seed, farm.pos);
		const FarmLand squares(dice, farm.pos, farm.heading, this->settings.climate);
		const double larger = this->settings.climate == Climate::Arctic ? 1.2 : 1;
		/* First with the rules for good ground, and only when that gives too little, also on slopes. */
		for (double steepest : {0.13, 0.22, 0.35}) {
			size_t mine = 0;
			for (size_t j = 0; j < FarmLand::SIDE; j++) {
				for (size_t i = 0; i < FarmLand::SIDE; i++) {
					const Vec2 square[4] = {squares.corners[j][i], squares.corners[j][i + 1], squares.corners[j + 1][i + 1], squares.corners[j + 1][i]};
					const Vec2 middle = (square[0] + square[1] + square[2] + square[3]) * 0.25;
					const uint8_t crop = static_cast<uint8_t>(dice.Pick(9));
					const uint8_t fence = FarmLand::PickFence(static_cast<uint32_t>(dice.Pick(16)), this->settings.climate);
					if (dice.Next() < 0.06 || squares.land.Reach(middle) > 1 || !this->IsInside(middle, 70)) continue;
					Field field;
					field.industry = number;
					field.crop = crop;
					field.fence = fence;
					bool good = this->SuitsField(this->NodeNear(middle)) && !this->IsClaimed(middle, 45, number) && this->Slope(this->NodeNear(middle)) < steepest && this->to_water[this->NodeNear(middle)] > 30;
					for (size_t k = 0; k < 4 && good; k++) {
						/* Paths of 5 m between the fields. */
						const Vec2 corner = square[k] + (middle - square[k]) * (3.5 / Distance(middle, square[k]));
						field.corners[k] = corner;
						const size_t node = this->NodeNear(corner);
						good = this->DesertAt(corner) < 0.5 && this->to_water[node] > 18 && this->ToWater((square[k] + square[(k + 1) % 4]) * 0.5) > 14 && this->Slope(node) < steepest * 1.3 && Distance(corner, farm.pos) > farm.radius * 0.7 && !this->IsClaimed(corner, 4, number);
					}
					if (!good || (i == FarmLand::REACH && j == FarmLand::REACH)) continue;
					this->ForNear(centres, middle, 170 * larger, [&](uint32_t f) {
						const Field &other = this->fields[f];
						const Vec2 centre = (other.corners[0] + other.corners[1] + other.corners[2] + other.corners[3]) * 0.25;
						if (Distance(centre, middle) < (other.industry == number ? 30 : 155 * larger)) good = false;
					});
					/* Not over a small river. */
					for (size_t k = 0; k < 4 && good; k++) good = !this->At(field.corners[k]).IsWet() && !this->At((field.corners[k] + field.corners[(k + 1) % 4]) * 0.5).IsWet() && !this->At((field.corners[k] + middle) * 0.5).IsWet();
					/* Nor in a wetland. */
					for (int k = 0; k < 32 && good && this->settings.rules >= 1006; k++) {
						const size_t side = static_cast<size_t>(k / 8);
						good = this->WetlandAt(field.corners[side] + (field.corners[(side + 1) % 4] - field.corners[side]) * (k % 8 / 8.0)) == nullptr;
					}
					if (!good || this->At(middle).IsWet()) continue;
					mine++;
					const uint32_t index = static_cast<uint32_t>(this->fields.size());
					centres[this->Bucket(middle)].push_back(index);
					Vec2 low = field.corners[0], high = low;
					for (Vec2 c : field.corners) {
						low = {std::min(low.x, c.x), std::min(low.z, c.z)};
						high = {std::max(high.x, c.x), std::max(high.z, c.z)};
					}
					this->AddToBlocks(pairs, low, high, index);
					this->fields.push_back(field);
				}
			}
			if (mine >= 8) break;
		}
	}
	this->block_fields.Fill(*this, pairs);
}

const Field *MapPlan::FieldAt(Vec2 p) const
{
	const auto [first, last] = this->ItemsAt(this->block_fields, p);
	for (const uint32_t *i = first; i != last; i++) {
		if (IsIn(this->fields[*i], p)) return &this->fields[*i];
	}
	return nullptr;
}

/* ---- Lighthouses and transmitters. After GenerateObjects() in src/object_cmd.cpp. ---- */

/** In how many of 16 directions is there sea? */
int MapPlan::CountSeaAround(Vec2 p, double distance) const
{
	int sea = 0;
	for (int i = 0; i < 16; i++) sea += this->ground[this->NodeNear(p + FromHeading(i * PI / 8) * distance)] < WATER - 1;
	return sea;
}

/** Look for a place on the coast. Points of land that stick out into the sea are best. */
bool MapPlan::PlaceLighthouse(Vec2 p, double reach, Dice &dice)
{
	int best_sea = 6;
	std::optional<Vec2> best;
	for (int tries = 0; tries < 60; tries++) {
		const double heading = dice.Between(-PI, PI);
		const Vec2 q = p + FromHeading(heading) * dice.Between(0, reach);
		if (!this->IsInside(q, 40) || this->ground[this->NodeNear(q)] < WATER || !this->IsNearSea(q, 90)) continue;
		const int sea = this->CountSeaAround(q, 220);
		if (sea <= best_sea) continue;
		const Ground here = this->At(q);
		if (here.IsWet() || here.height < WATER + 1 || here.height > WATER + 40 || this->IsClaimed(q, 14)) continue;
		bool good = this->FieldAt(q) == nullptr;
		for (int i = 0; i < 8 && good; i++) {
			const Ground beside = this->At(q + FromHeading(i * PI / 4) * 9);
			good = !beside.IsWet() && std::abs(beside.height - here.height) < 2.5;
		}
		good = good && std::none_of(this->lighthouses.begin(), this->lighthouses.end(), [q](Vec2 other) { return Distance(other, q) < 16 * TILE; });
		if (!good) continue;
		best_sea = sea;
		best = q;
	}
	if (!best) return false;
	const std::string &town = this->towns[this->TownNear(*best)].name;
	this->buildings.push_back({BuildingKind::Lighthouse, town + " Lighthouse", town + " Lighthouse", *best, 0, {4, 4}, 22});
	this->lighthouses.push_back(*best);
	this->AddClaim(*best, 12, static_cast<uint32_t>(this->industries.size()));
	return true;
}

void MapPlan::PlaceLandmarks()
{
	if (this->towns.empty()) return;
	Dice dice(this->seed, 0, 0, 27);
	/* Beside towns that are low and have a coast. Deserts and toyland have none. */
	const bool lighthouses = this->settings.rules < 1005 || this->settings.climate == Climate::Temperate || this->settings.climate == Climate::Arctic;
	if (lighthouses) for (const TownSite &town : this->towns) {
		if (this->ground[this->NodeNear(town.centre)] <= WATER + 4 * LEVEL && this->IsNearSea(town.centre, town.radius + 500)) this->PlaceLighthouse(town.centre, town.radius + 500, dice);
	}
	/* And 8 on a map of 4 km, for the part of its edge that is sea. */
	int sea = 0;
	constexpr int SAMPLES = 256;
	for (int i = 0; i < SAMPLES; i++) {
		const double along = (i / 4 + 0.5) / (SAMPLES / 4);
		const Vec2 p = i % 4 == 0 ? Vec2{along * this->width, 0} : i % 4 == 1 ? Vec2{along * this->width, this->depth} : i % 4 == 2 ? Vec2{0, along * this->depth} : Vec2{this->width, along * this->depth};
		sea += this->ground[this->NodeNear(p)] < WATER;
	}
	for (int left = lighthouses ? static_cast<int>(8 * (this->width + this->depth) / 8192 * sea / SAMPLES) : 0; left > 0; left--) {
		/* Walk inwards from the edge until there is land. */
		const size_t side = dice.Pick(4);
		const double along = dice.Between(0, side < 2 ? this->width : this->depth);
		Vec2 p = side == 0 ? Vec2{along, 0} : side == 1 ? Vec2{along, this->depth} : side == 2 ? Vec2{0, along} : Vec2{this->width, along};
		const Vec2 step = side == 0 ? Vec2{0, CELL} : side == 1 ? Vec2{0, -CELL} : side == 2 ? Vec2{CELL, 0} : Vec2{-CELL, 0};
		if (this->ground[this->NodeNear(p)] >= WATER) continue;
		while (this->IsInside(p, 0) && this->ground[this->NodeNear(p)] < WATER) p = p + step;
		if (this->IsInside(p, 0)) this->PlaceLighthouse(p, 300, dice);
	}

	if (this->settings.climate == Climate::Toyland) return;
	/* Transmitters stand on land that is at least four levels high, 15 on a map of 4 km. */
	std::vector<Vec2> masts;
	const int wanted = static_cast<int>(std::ceil(15 * this->PerBlock4km()));
	for (int tries = static_cast<int>(250 * this->PerBlock4km()) + 50; tries > 0 && static_cast<int>(masts.size()) < wanted; tries--) {
		/* Out of a few places, the highest. */
		Vec2 best;
		double highest_place = WATER + 4 * LEVEL;
		for (int i = 0; i < 4; i++) {
			const double x = dice.Between(100, this->width - 100);
			const Vec2 p{x, dice.Between(100, this->depth - 100)};
			const size_t node = this->NodeNear(p);
			if (this->ground[node] <= highest_place || this->Slope(node) > 0.14 || this->to_water[node] < 40 || this->IsClaimed(p, 30) || this->FieldAt(p) != nullptr) continue;
			highest_place = this->ground[node];
			best = p;
		}
		if (highest_place <= WATER + 4 * LEVEL || this->At(best).IsWet()) continue;
		if (std::any_of(masts.begin(), masts.end(), [best](Vec2 m) { return Distance(m, best) < 400; })) continue;
		masts.push_back(best);
		const std::string &town = this->towns[this->TownNear(best)].name;
		this->buildings.push_back({BuildingKind::Transmitter, town + " Transmitter", town + " Transmitter", best, dice.Between(-PI, PI), {3, 3}, 70});
		this->AddClaim(best, 10, static_cast<uint32_t>(this->industries.size()));
	}
}

/* ---- Woods. After PlaceTreeGroups() and PlaceTreesRandomly() in src/tree_cmd.cpp. ---- */

static constexpr double WOOD_SHARE[4] = {0, 0.5, 1, 2};

void MapPlan::PlaceWoods()
{
	Dice dice(this->seed, 0, 0, 25);
	/* A forest without trees would be odd, so the forests have theirs with every setting. */
	for (const IndustrySite &site : this->industries) {
		if (site.kind == IndustryKind::FruitPlantation || site.kind == IndustryKind::RubberPlantation) {
			this->woods.push_back(this->MakeBlob(dice, site.pos, dice.Between(300, 420)));
			this->wood_kinds.push_back(site.kind == IndustryKind::FruitPlantation ? 8 : 9);
			continue;
		}
		if (site.kind == IndustryKind::CandyflossForest) {
			this->woods.push_back(this->MakeBlob(dice, site.pos, dice.Between(300, 460)));
			this->wood_kinds.push_back(12);
			continue;
		}
		if (site.kind != IndustryKind::Forest) continue;
		this->woods.push_back(this->MakeBlob(dice, site.pos, dice.Between(420, 620)));
		this->wood_kinds.push_back(static_cast<uint8_t>(1 + dice.Pick(2)));
	}
	/* OpenTTD plants no groups of trees in toyland. */
	const int groves = this->settings.climate == Climate::Toyland ? 0 : static_cast<int>(std::lround((25 + static_cast<int>(dice.Pick(32))) * this->PerBlock4km() * WOOD_SHARE[static_cast<size_t>(this->settings.trees)]));
	for (int i = 0; i < groves; i++) {
		/* One number at a time, because compilers may work out arguments in any order. */
		Vec2 p{dice.Between(0, this->width), 0};
		p.z = dice.Between(0, this->depth);
		const double radius = dice.Between(130, 340);
		this->woods.push_back(this->MakeBlob(dice, p, radius));
		this->wood_kinds.push_back(static_cast<uint8_t>(1 + dice.Pick(2)));
	}
	std::vector<std::pair<uint32_t, uint32_t>> pairs;
	for (uint32_t i = 0; i < this->woods.size(); i++) {
		const Blob &b = this->woods[i];
		this->AddToBlocks(pairs, b.centre - Vec2{b.radius, b.radius}, b.centre + Vec2{b.radius, b.radius}, i);
	}
	this->block_woods.Fill(*this, pairs);
}

/** Woods that belong to no forest. Some regions have more of them. */
double MapPlan::WoodNoise(Vec2 p) const
{
	return 0.75 * GradientNoise(p * (1 / 210.0), this->seed + 71) + 0.35 * GradientNoise(p * (1 / 64.0), this->seed + 72) + 0.55 * GradientNoise(p * (1 / 2300.0), this->seed + 73);
}

double MapPlan::Wood(Vec2 p) const
{
	static constexpr double LESS[4] = {9, 0.55, 0.3, 0.05};
	if (this->DesertAt(p) > 0.5) return -1;
	/* More trees on higher land, as in OpenTTD, and few on the highest tops. */
	const double above = this->ground[this->NodeNear(p)] - WATER;
	double wood = this->settings.climate == Climate::Toyland ? -1 : this->WoodNoise(p) - LESS[static_cast<size_t>(this->settings.trees)] + 0.35 * Smooth(15, 70, above) - 0.9 * Smooth(230, 330, above);
	/* There are more trees on the snow. */
	if (this->settings.trees != TreeAmount::None) wood += 0.25 * Smooth(-8, 24, above + WATER - this->snow_line);
	if (this->settings.trees != TreeAmount::None) wood += 0.8 * this->ZoneShare(p, LandZone::Rainforest);
	const auto [first, last] = this->ItemsAt(this->block_woods, p);
	for (const uint32_t *i = first; i != last; i++) {
		const double reach = this->woods[*i].Reach(p);
		if (reach < 1.2) wood = std::max(wood, 1.25 - reach);
	}
	return wood;
}

std::vector<Tree> MapPlan::TreesIn(int bx, int bz) const
{
	std::vector<Tree> trees;
	Dice dice(this->seed, bx, bz, 26);
	constexpr int SIDE = 16;
	const bool toyland = this->settings.climate == Climate::Toyland;
	const double lone = (toyland ? 0.05 : 0.012) * WOOD_SHARE[static_cast<size_t>(this->settings.trees)];
	/* In a block with many trees, take them from everywhere. */
	for (int i = 0; i < SIDE * SIDE; i++) {
		const double x = (i % SIDE + dice.Next()) * (BLOCK / SIDE);
		const double z = (i / SIDE + dice.Next()) * (BLOCK / SIDE);
		const double chance = dice.Next();
		const double tree_size = 0.75 + dice.Next() * 0.55;
		const double pick = dice.Next();
		if (chance > 0.88) continue;
		const Vec2 p{bx * BLOCK + x, bz * BLOCK + z};
		const double water = this->ToWater(p);
		const double wood = this->Wood(p);
		double density = wood > 0.25 ? Smooth(0.2, 0.5, wood) * 0.9 : lone;
		if (water < 40 && this->settings.trees != TreeAmount::None) density = std::max(density, 0.07);
		const Lake *wetland = this->WetlandAt(p);
		if (wetland != nullptr) density = wetland->kind == LakeKind::WoodedWetland && this->settings.trees != TreeAmount::None ? 0.4 : 0;
		if (chance > density) continue;
		const Ground here = this->At(p);
		if (here.IsWet() || here.height < WATER + 0.7) continue;
		if (this->FieldAt(p) != nullptr || this->IsClaimed(p, 2)) continue;
		uint8_t kind = static_cast<uint8_t>(pick < 0.86 ? 1 : 2);
		if (wetland != nullptr) {
			if (pick < 0.6) kind = 0;
		} else if (water < 40 && wood <= 0.25) {
			if (this->At(p + Vec2{14, 0}).IsWet() || this->At(p - Vec2{14, 0}).IsWet() || this->At(p + Vec2{0, 14}).IsWet() || this->At(p - Vec2{0, 14}).IsWet()) kind = 0;
			else if (chance > lone) continue;
		} else {
			const auto [first, last] = this->ItemsAt(this->block_woods, p);
			for (const uint32_t *w = first; w != last; w++) {
				if (this->woods[*w].Reach(p) < 1 && pick < 0.8) kind = this->wood_kinds[*w];
			}
		}
		/* Needle trees, but some others grow low in the valleys. */
		if (this->settings.climate == Climate::Arctic && (kind != 0 || here.height > this->snow_line) && pick < Smooth(this->snow_line - 45, this->snow_line - 5, here.height) + 0.55) kind = chance * 7919 - std::floor(chance * 7919) < Smooth(this->snow_line - 20, this->snow_line + 20, here.height) * 0.8 + 0.1 ? 4 : 3;
		if (this->settings.climate == Climate::Tropic && kind != 0 && kind < 8) {
			kind = this->DesertAt(p) > 0.5 ? 7 : this->ZoneShare(p, LandZone::Rainforest) > 0.5 && pick < 0.85 ? 6 : 5;
		}
		if (toyland && kind != 12) kind = pick < 0.5 ? 10 : 11;
		trees.push_back({p, static_cast<float>(tree_size), kind});
	}
	return trees;
}

GroundCover MapPlan::CoverAt(Vec2 p) const
{
	const Ground here = this->At(p);
	if (here.IsWet()) return GroundCover::Water;
	const size_t node = this->NodeNear(p);
	if (here.height < WATER + 1.2 && this->ToWater(p) < 34) return GroundCover::Shore;
	if (this->FieldAt(p) != nullptr) return GroundCover::Field;
	if (this->WetlandAt(p) != nullptr) return GroundCover::Rough;
	if (this->IsClaimed(p, 0)) return GroundCover::Grass;
	/* About 3.5% rocks and 5% rough land, as from GenerateClearTile(). Rocks are more often on steep land. */
	const double rocks = GradientNoise(p * (1 / 55.0), this->seed + 81) + 0.4 * GradientNoise(p * (1 / 19.0), this->seed + 82);
	if (rocks > 0.68 - 0.7 * Smooth(0.18, 0.5, this->Slope(node))) return GroundCover::Rocks;
	if (this->DesertAt(p) > 0.5) return GroundCover::Desert;
	if (this->Wood(p) > 0.25) return GroundCover::Wood;
	if (GradientNoise(p * (1 / 90.0), this->seed + 83) + 0.4 * GradientNoise(p * (1 / 31.0), this->seed + 84) > 0.57) return GroundCover::Rough;
	return GroundCover::Grass;
}

} // namespace rf
