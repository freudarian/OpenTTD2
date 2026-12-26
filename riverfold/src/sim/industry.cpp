/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */


/**
 * @file industry.cpp Industries: what they make, and how they open, change and close.
 * The table is the temperate part of OpenTTD's src/table/build_industry.h. The changes are those of ChangeIndustryProduction() and
 * IndustryBuildData in its src/industry_cmd.cpp. Rates and periods are the same.
 * Unlike in OpenTTD, an industry keeps real stocks, and only makes what fits.
 */

#include "industry.h"
#include "industry_sites.h"
#include "map_plan.h"
#include "world.h"

#include <unordered_set>
#include <utility>

namespace rf {

/** Where the buildings of a closed industry are: out of sight, so that the numbers of the other buildings stay the same. */
static constexpr Vec2 NOWHERE = {-1e7, -1e7};
/** Units of 1024 by 1024 m in the map of 256 by 256 tiles that OpenTTD scales its numbers to. */
static constexpr uint32_t NORMAL_MAP_UNITS = 16;
static constexpr uint32_t ABANDONED_YEARS = 5;

const IndustrySpec &GetIndustrySpec(IndustryKind kind)
{
	using enum CargoType;
	using enum IndustryLife;
	static const IndustrySpec specs[] = {
		{"Farm", {{Grain, 10}, {Livestock, 10}}, {}, Organic, 250, 0xD9999999},
		{"Mill", {{Food, 0}}, {{Grain, Food, 16}}, Processing, 208},
		{"Coal Mine", {{Coal, 15}}, {}, Extractive, 210, 0xB3333333},
		{"Power Station", {}, {{Coal, End, 0}}, Permanent, 240},
		{"Sawmill", {{Goods, 0}}, {{Wood, Goods, 16}}, Processing, 224},
		{"Forest", {{Wood, 13}}, {}, Organic, 200, 0xBFFFFFFF},
		{"Oil Refinery", {{Goods, 0}}, {{Oil, Goods, 16}}, Processing, 244},
		{"Oil Rig", {{Oil, 15}, {Passengers, 2}}, {}, Extractive, 240, 0x99999999},
		{"Factory", {{Goods, 0}}, {{Livestock, Goods, 16}, {Grain, Goods, 16}, {Steel, Goods, 16}}, Processing, 208},
		{"Steel Mill", {{Steel, 0}}, {{IronOre, Steel, 16}}, Processing, 215},
		{"Oil Wells", {{Oil, 12}}, {}, Extractive, 220, 0x99999999, true},
		{"Bank", {{Valuables, 6}}, {{Valuables, End, 0}}, Permanent, 255, 0xA6666666},
		{"Iron Ore Mine", {{IronOre, 10}}, {}, Extractive, 220, 0xB3333333},
		{"Food Processing Plant", {{Food, 0}}, {{Livestock, Food, 16}, {Grain, Food, 16}}, Processing, 206},
		{"Paper Mill", {{Paper, 0}}, {{Wood, Paper, 16}}, Processing, 227},
		{"Printing Works", {{Goods, 0}}, {{Paper, Goods, 16}}, Processing, 208},
		{"Gold Mine", {{Gold, 7}}, {}, Extractive, 208, 0x99999999},
		{"Gold Bank", {}, {{Gold, End, 0}}, Permanent, 151, 0xA6666666},
		{"Farm", {{Maize, 11}}, {}, Organic, 250, 0xD9999999},
		{"Fruit Plantation", {{Fruit, 10}}, {}, Organic, 225, 0xBFFFFFFF},
		{"Rubber Plantation", {{Rubber, 10}}, {}, Organic, 218, 0xBFFFFFFF},
		{"Copper Ore Mine", {{CopperOre, 10}}, {}, Extractive, 205, 0xB3333333},
		{"Diamond Mine", {{Diamonds, 7}}, {}, Extractive, 213, 0x99999999},
		{"Water Supply", {{Water, 12}}, {}, Extractive, 199, 0xB3333333},
		{"Factory", {{Goods, 0}}, {{Rubber, Goods, 16}, {CopperOre, Goods, 16}, {Wood, Goods, 16}}, Processing, 208},
		{"Food Processing Plant", {{Food, 0}}, {{Fruit, Food, 16}, {Maize, Food, 16}}, Processing, 206},
		{"Diamond Bank", {}, {{Diamonds, End, 0}}, Permanent, 151, 0xA6666666},
		{"Water Tower", {}, {{Water, End, 0}}, Permanent, 115},
		{"Lumber Mill", {{Wood, 0}}, {}, Processing, 135, 0xFFFFFFFF, false, true},
		{"Candyfloss Forest", {{Candyfloss, 13}}, {}, Organic, 195, 0xBFFFFFFF},
		{"Sweet Factory", {{Candy, 0}}, {{Sugar, Candy, 16}, {Toffee, Candy, 16}, {Candyfloss, Candy, 16}}, Processing, 206},
		{"Battery Farm", {{Batteries, 11}}, {}, Organic, 187, 0xB3333333},
		{"Cola Wells", {{Cola, 12}}, {}, Extractive, 193, 0x99999999},
		{"Toy Shop", {}, {{Toys, End, 0}}, Permanent, 133},
		{"Toy Factory", {{Toys, 0}}, {{Plastic, Toys, 16}, {Batteries, Toys, 16}}, Processing, 163},
		{"Plastic Fountains", {{Plastic, 14}}, {}, Extractive, 192, 0xA6666666},
		{"Fizzy Drink Factory", {{FizzyDrinks, 0}}, {{Cola, FizzyDrinks, 16}, {Bubbles, FizzyDrinks, 16}}, Processing, 177},
		{"Bubble Generator", {{Bubbles, 13}}, {}, Extractive, 203, 0xB3333333},
		{"Toffee Quarry", {{Toffee, 10}}, {}, Extractive, 213, 0xCCCCCCCC},
		{"Sugar Mine", {{Sugar, 11}}, {}, Extractive, 210, 0xBFFFFFFF},
	};
	static_assert(std::size(specs) == INDUSTRY_KINDS);
	return specs[static_cast<size_t>(kind)];
}

static const IndustryStore *FindStore(const std::vector<IndustryStore> &stores, CargoType cargo)
{
	for (const IndustryStore &s : stores) {
		if (s.cargo == cargo) return &s;
	}
	return nullptr;
}

const IndustryStore *Industry::Output(CargoType cargo) const { return FindStore(this->outputs, cargo); }
const IndustryStore *Industry::Input(CargoType cargo) const { return FindStore(this->inputs, cargo); }

uint32_t StoreCapacity(const IndustryStore &store) { return std::max(rules::STORE_CAPACITY, 20 * store.rate); }

Industry MakeIndustry(IndustryKind kind, uint32_t building)
{
	Industry industry{kind, building};
	industry.buildings = {building};
	for (const IndustrySpec::Output &o : GetIndustrySpec(kind).outputs) {
		const uint32_t start = o.rate > 0 ? rules::STORE_START : 0;
		IndustryStore store{o.cargo, start, start};
		store.rate = o.rate;
		industry.outputs.push_back(store);
	}
	for (const IndustrySpec::Input &i : GetIndustrySpec(kind).inputs) industry.inputs.push_back({i.cargo});
	industry.working = industry.IsSupplier();
	return industry;
}

bool Serves(const World &world, const Facility &station, const Industry &industry)
{
	constexpr double LARGEST = 100; // From the middle of a site to its furthest building.
	if (!station.IsStation() || industry.closed || !station.IsWithin(industry.pos, station.Catchment(), LARGEST)) return false;
	return std::any_of(industry.buildings.begin(), industry.buildings.end(), [&](uint32_t b) { return station.IsWithin(world.Buildings()[b].pos, station.Catchment()); });
}

std::string IndustryName(const World &world, const Industry &industry)
{
	const std::string &place = world.Buildings()[industry.building].place;
	return place == "Old Mill" ? "the old mill" : place;
}

bool IsIndustryAvailable(const World &world, IndustryKind kind)
{
	/* Rigs wait for ships. */
	if (kind >= IndustryKind::End || kind == IndustryKind::OilRig) return false;
	const IndustryPlacement &placement = GetIndustryPlacement(kind);
	const size_t climate = static_cast<size_t>(world.GetLand().GetClimate());
	if (kind == IndustryKind::LumberMill) return world.GetLand().GetClimate() == Climate::Tropic;
	return placement.map_chance[climate] != 0 || placement.game_chance[climate] != 0;
}

/** Chance that a new industry is of this kind, like GetIndustryGamePlayProbability(). */
static uint32_t OpeningChance(const World &world, IndustryKind kind)
{
	if (!IsIndustryAvailable(world, kind)) return 0;
	const int year = world.Today().year;
	if (world.Settings().only_raw_industries && !GetIndustrySpec(kind).IsRaw()) return 0;
	if (kind == IndustryKind::OilWells && year > placement::LAST_OIL_WELL_YEAR) return 0;
	if (kind == IndustryKind::OilRig && year < placement::FIRST_OIL_RIG_YEAR) return 0;
	return GetIndustryPlacement(kind).game_chance[static_cast<size_t>(world.GetLand().GetClimate())];
}

Money IndustryPrice(const World &world, IndustryKind kind)
{
	const IndustrySpec &spec = GetIndustrySpec(kind);
	const Money base = Money{1000000} * scale::PRICE_LEVEL * (world.Settings().raw_industries == RawIndustryFunding::Fund && spec.IsRaw() ? 8 : 1);
	return world.ConstructionPrice(base * spec.cost / 256);
}

std::string NameOfPlace(const World &world, Vec2 pos)
{
	if (const std::vector<TownSite> &towns = world.GetLand().Towns(); !towns.empty()) {
		return std::min_element(towns.begin(), towns.end(), [pos](const TownSite &a, const TownSite &b) { return Distance(a.centre, pos) < Distance(b.centre, pos); })->name;
	}
	std::unordered_set<uint32_t> industrial;
	for (const Industry &i : world.Industries()) industrial.insert(i.buildings.begin(), i.buildings.end());
	std::string name = "River Bend";
	double nearest = 1e300;
	for (uint32_t b = 0; b < world.Buildings().size(); b++) {
		const Building &building = world.Buildings()[b];
		const double d = Distance(building.pos, pos);
		if (building.kind != BuildingKind::House || d >= nearest || industrial.contains(b)) continue;
		nearest = d;
		name = building.place;
	}
	return name;
}

/** Call a function with each ground sample within a distance of a building, and how far it is. Stops when the function returns false. */
template <typename Tfunc>
static bool ForSamplesNear(const Building &b, double margin, Tfunc func)
{
	const Vec2 along = FromHeading(b.heading);
	const double reach = Length(b.half_size + Vec2{margin, margin});
	for (int z = static_cast<int>(std::ceil((b.pos.z - reach) / Terrain::SPACING)); z <= (b.pos.z + reach) / Terrain::SPACING; z++) {
		for (int x = static_cast<int>(std::ceil((b.pos.x - reach) / Terrain::SPACING)); x <= (b.pos.x + reach) / Terrain::SPACING; x++) {
			const Vec2 rel = Vec2{x * Terrain::SPACING, z * Terrain::SPACING} - b.pos;
			const double away = std::max({0.0, std::abs(Dot(rel, along)) - b.half_size.x, std::abs(Dot(rel, LeftOf(along))) - b.half_size.z});
			if (away <= margin && !func(x, z, away)) return false;
		}
	}
	return true;
}

/** The difference in height over the corners of a building, and the lowest of them. */
static std::pair<double, double> LookAtGround(const Terrain &ground, const Building &b)
{
	const Vec2 along = FromHeading(b.heading) * b.half_size.x, left = LeftOf(FromHeading(b.heading)) * b.half_size.z;
	double low = ground.PeekHeightAt(b.pos), high = low;
	for (Vec2 corner : {along + left, along - left, left - along, Vec2{} - along - left}) {
		const double height = ground.PeekHeightAt(b.pos + corner);
		low = std::min(low, height);
		high = std::max(high, height);
	}
	return {high - low, low};
}

std::string CheckBuildingSite(const World &world, const Building &building, CompanyID company)
{
	constexpr double SPACE = 6, STEEPEST = 4;
	const Terrain &ground = world.Ground();
	const bool sea = building.kind == BuildingKind::RigPlatform;
	const double reach = Length(building.half_size) + 20;
	if (building.pos.x < reach || building.pos.z < reach || building.pos.x > ground.SizeX() - reach || building.pos.z > ground.SizeZ() - reach) return "This is too close to the edge of the map.";
	if (!sea) {
		/* A quick look first, because most random places are too steep. */
		const auto [slope, low] = LookAtGround(ground, building);
		if (slope > STEEPEST) return "The ground is too steep here.";
		if (low < World::WATER_LEVEL + 0.5) return "The ground is too low here.";
	}
	if (const CompanyID owner = world.LandOwnerNear(building.pos, reach - 20 + SPACE, company); owner != 0) return world.LandProblem(owner);
	bool wet = false, taken = false;
	ForSamplesNear(building, SPACE, [&](int x, int z, double) {
		const uint32_t index = ground.Index(x, z);
		wet = ground.IsRiver(index) != sea;
		taken = world.IsLocked(index);
		return !wet && !taken;
	});
	if (wet) return sea ? "This can only stand in the sea." : "There is water here.";
	if (taken) return "Something else stands here.";
	return {};
}

std::string CheckIndustrySite(const World &world, IndustryKind kind, Vec2 pos, double heading, CompanyID company)
{
	constexpr double HIGHEST = 12;
	const IndustryPlacement &rules = GetIndustryPlacement(kind);
	const Terrain &ground = world.Ground();
	if (const MapPlan *plan = world.GetLand().Plan(); plan != nullptr && !plan->Suits(kind, pos, ground.PeekHeightAt(pos))) {
		switch (kind) {
			case IndustryKind::Forest: return "Forests can only be planted above the snow line.";
			case IndustryKind::Farm: return "There is too much snow here.";
			case IndustryKind::WaterSupply:
			case IndustryKind::WaterTower: return "This can only be built in the desert.";
			case IndustryKind::LumberMill: return "This can only be built in the rainforest.";
			case IndustryKind::BubbleGenerator: return "This can only be built on low land.";
			default: return "This cannot be built in the desert.";
		}
	}
	if (rules.IsInTown()) return world.FindHouseFor(kind, pos) == INVALID_ID ? "This can only take the place of a house in a town that is large enough." : "";
	if (rules.ground == IndustryGround::NearTown) {
		constexpr Vec2 REACH{placement::NEAR_TOWN, placement::NEAR_TOWN};
		if (world.HousesNear(pos - REACH, pos + REACH).empty()) return "This can only be built beside a town.";
	}
	if (rules.ground == IndustryGround::MapEdge || rules.ground == IndustryGround::Sea) {
		const MapSettings *settings = world.GetLand().Settings();
		const int tiles = settings != nullptr ? settings->refinery_distance : MapSettings{}.refinery_distance;
		const double x = IndustryEdgeDistance(ground.SizeX(), tiles), z = IndustryEdgeDistance(ground.SizeZ(), tiles);
		if (pos.x > x && pos.x < ground.SizeX() - x && pos.z > z && pos.z < ground.SizeZ() - z) return "This can only stand close to the edge of the map.";
	}
	for (const Industry &i : world.Industries()) {
		if (i.closed || std::find(rules.conflicts.begin(), rules.conflicts.end(), i.kind) == rules.conflicts.end()) continue;
		if (std::max(std::abs(i.pos.x - pos.x), std::abs(i.pos.z - pos.z)) <= placement::CONFLICT_DISTANCE) return "This is too close to " + IndustryName(world, i) + ".";
	}
	const std::vector<Building> buildings = IndustryBuildings(kind, "", "", pos, heading);
	for (const Building &b : buildings) {
		if (std::abs(ground.PeekHeightAt(b.pos) - ground.PeekHeightAt(pos)) > HIGHEST) return "The ground is too steep here.";
	}
	for (const Building &b : buildings) {
		std::string error = CheckBuildingSite(world, b, company);
		if (!error.empty()) return error;
	}
	if (world.Settings().several_industries) return {};
	const std::string name = IndustrySiteName(kind, NameOfPlace(world, pos));
	for (const Industry &i : world.Industries()) {
		if (!i.closed && world.Buildings()[i.building].place == name) return "There is already " + name + ".";
	}
	return {};
}

void World::ChangeBuildingLocks(const Building &building, int change)
{
	ForSamplesNear(building, 3, [&](int x, int z, double) {
		if (x >= 0 && z >= 0 && x < this->terrain.SamplesX() && z < this->terrain.SamplesZ()) this->ChangeLock(x, z, change);
		return true;
	});
}

/** Put up a building: level the ground, fell the trees, and keep others away. */
uint32_t World::AddBuilding(Building building)
{
	constexpr double LEVEL = 3, SLOPE = 6;
	const int32_t height = static_cast<int32_t>(std::lround(this->terrain.HeightAt(building.pos) * 1000));
	std::vector<std::pair<uint32_t, int32_t>> levelled;
	if (building.kind != BuildingKind::RigPlatform) {
		ForSamplesNear(building, LEVEL + SLOPE, [&](int x, int z, double away) {
			if (x < 0 || z < 0 || x >= this->terrain.SamplesX() || z >= this->terrain.SamplesZ()) return true;
			const uint32_t index = this->terrain.Index(x, z);
			if (this->IsLocked(index) || this->terrain.IsRiver(index)) return true;
			const double part = std::max(0.0, away - LEVEL) / SLOPE;
			const int32_t old = this->terrain.RawHeight(index);
			levelled.emplace_back(index, static_cast<int32_t>(std::lround(height + (old - height) * part)));
			return true;
		});
	}
	for (const auto &[index, h] : levelled) this->terrain.SetRaw(index, h);

	const double reach = Length(building.half_size) + 6;
	constexpr double SIZE = Terrain::CHUNK_CELLS * Terrain::SPACING;
	const Vec2 along = FromHeading(building.heading);
	for (int z = std::max(0, static_cast<int>((building.pos.z - reach) / SIZE)); z <= std::min(this->terrain.ChunksZ() - 1, static_cast<int>((building.pos.z + reach) / SIZE)); z++) {
		for (int x = std::max(0, static_cast<int>((building.pos.x - reach) / SIZE)); x <= std::min(this->terrain.ChunksX() - 1, static_cast<int>((building.pos.x + reach) / SIZE)); x++) {
			std::vector<TreeID> trees;
			this->ForTreesIn(static_cast<uint32_t>(z * this->terrain.BlocksX() + x), [&](TreeID id, const Tree &tree) {
				const Vec2 rel = tree.pos - building.pos;
				if (std::abs(Dot(rel, along)) <= building.half_size.x + 4 && std::abs(Dot(rel, LeftOf(along))) <= building.half_size.z + 4) trees.push_back(id);
			});
			if (trees.empty()) continue;
			this->felled.insert(trees.begin(), trees.end());
			this->terrain.Touch(x * Terrain::CHUNK_CELLS + 32, z * Terrain::CHUNK_CELLS + 32);
		}
	}
	this->ChangeBuildingLocks(building, 1);
	this->buildings.push_back(std::move(building));
	this->revision++;
	return static_cast<uint32_t>(this->buildings.size() - 1);
}

/** Take a building down. Its place in the list stays, with the name for old news and old cargo. */
void World::RemoveBuilding(uint32_t index)
{
	Building &b = this->buildings.at(index);
	if (b.pos == NOWHERE) return;
	this->ChangeBuildingLocks(b, -1);
	b.pos = NOWHERE;
	b.half_size = {};
	b.height = 0;
	this->revision++;
}

/** Where a building stands when it takes the place of a house, with its front along the same street. */
static Building InsteadOf(const House &house, Building building)
{
	building.heading = house.heading;
	building.pos = house.pos + LeftOf(FromHeading(house.heading)) * (building.half_size.z - GetHouseSpec(house.type).half_size.z);
	return building;
}

HouseID World::FindHouseFor(IndustryKind kind, Vec2 pos) const
{
	constexpr double REACH = 14;
	if (this->land->Plan() != nullptr && !this->land->Plan()->Suits(kind, pos, this->terrain.PeekHeightAt(pos))) return INVALID_ID;
	HouseID nearest = INVALID_ID;
	double distance = REACH;
	for (HouseID id : this->HousesNear(pos - Vec2{REACH, REACH}, pos + Vec2{REACH, REACH})) {
		const double d = Distance(this->houses.at(id).pos, pos);
		if (d >= distance) continue;
		distance = d;
		nearest = id;
	}
	if (nearest == INVALID_ID) return INVALID_ID;
	const House &house = this->houses.at(nearest);
	const HouseSpec &spec = GetHouseSpec(house.type);
	if (!house.IsFinished() || spec.special != HouseSpec::Special::None) return INVALID_ID;
	const Town &town = this->towns.at(house.town);
	if (GetIndustryPlacement(kind).ground == IndustryGround::BigTown && town.population < placement::BANK_TOWN) return INVALID_ID;
	const Building building = InsteadOf(house, IndustryBuildings(kind, "", "", house.pos, 0)[0]);
	const std::string name = IndustrySiteName(kind, town.name);
	for (const Industry &i : this->industries) {
		if (i.closed) continue;
		if (this->buildings[i.building].place == name && !this->settings.several_industries) return INVALID_ID;
		const auto &conflicts = GetIndustryPlacement(kind).conflicts;
		if (std::find(conflicts.begin(), conflicts.end(), i.kind) != conflicts.end() && std::max(std::abs(i.pos.x - pos.x), std::abs(i.pos.z - pos.z)) <= placement::CONFLICT_DISTANCE) return INVALID_ID;
	}
	/* The house itself is the only thing in the way. */
	const Vec2 along = FromHeading(house.heading);
	const bool free = ForSamplesNear(building, 0.5, [&](int x, int z, double) {
		if (x < 0 || z < 0 || x >= this->terrain.SamplesX() || z >= this->terrain.SamplesZ()) return false;
		const uint32_t index = this->terrain.Index(x, z);
		const Vec2 rel = this->terrain.SamplePos(index) - house.pos;
		const int own = std::abs(Dot(rel, along)) <= spec.half_size.x + rules::HOUSE_MARGIN && std::abs(Dot(rel, LeftOf(along))) <= spec.half_size.z + rules::HOUSE_MARGIN;
		return this->LocksOn(index) <= own && !this->IsRiver(index) && std::abs(this->terrain.SampleHeight(x, z) - house.height) < 4;
	});
	return free ? nearest : INVALID_ID;
}

uint32_t World::OpenIndustry(IndustryKind kind, Vec2 pos, double heading, CompanyID founder)
{
	std::string town = NameOfPlace(*this, pos);
	if (GetIndustryPlacement(kind).IsInTown()) {
		const HouseID id = this->FindHouseFor(kind, pos);
		const House house = this->houses.at(id);
		town = this->towns.at(house.town).name;
		pos = InsteadOf(house, IndustryBuildings(kind, "", "", house.pos, 0)[0]).pos;
		heading = house.heading;
		this->RemoveHouse(id);
	}
	const std::string base = IndustrySiteName(kind, town);
	std::string name = base;
	auto taken = [&](const Industry &i) { return !i.closed && this->buildings[i.building].place == name; };
	for (int i = 2; std::any_of(this->industries.begin(), this->industries.end(), taken); i++) name = base + " " + std::to_string(i);
	const uint32_t first = static_cast<uint32_t>(this->buildings.size());
	std::vector<uint32_t> parts;
	for (Building &b : IndustryBuildings(kind, name, name, pos, heading)) parts.push_back(this->AddBuilding(std::move(b)));
	Industry industry = MakeIndustry(kind, first);
	for (IndustryStore &s : industry.outputs) s.amount = s.total = 0;
	industry.buildings = std::move(parts);
	industry.pos = pos;
	industry.founder = founder;
	industry.unfinished = Industry::BUILDING_PERIODS;
	industry.opened = industry.last_worked = this->tick;
	this->industries.push_back(std::move(industry));
	/* Older edits did not know about these buildings. */
	this->undo_stack.clear();
	this->redo_stack.clear();
	const uint32_t index = static_cast<uint32_t>(this->industries.size() - 1);
	NewsItem item{this->tick, NewsType::IndustryOpens, founder, name};
	item.link = {NewsLinkKind::Industry, index, pos};
	item.industry = kind;
	this->AddNews(std::move(item));
	/* The first fields, like IndustryBehaviour::PlantOnBuild. */
	for (int i = 0; HasFields(kind) && i < 50; i++) this->PlantField(index);
	return index;
}

void World::RemoveIndustry(uint32_t index)
{
	Industry &industry = this->industries.at(index);
	for (uint32_t b : industry.buildings) this->RemoveBuilding(b);
	for (IndustryStore &s : industry.outputs) {
		this->wasted[s.cargo] += s.amount;
		s.amount = s.rate = 0;
	}
	/* Supplies that were not used count as used, so that no cargo disappears from the books. */
	for (IndustryStore &s : industry.inputs) s.total += std::exchange(s.amount, 0);
	industry.closing = false;
	industry.closed = true;
	industry.working = false;
	this->DeleteNewsAbout(NewsLinkKind::Industry, index);
	this->DeleteSubsidiesWith({SourceKind::Industry, index});
	this->LeaveFields(index);
	this->ReleaseVisitors(index);
}

uint32_t World::CountIndustries(IndustryKind kind) const
{
	return static_cast<uint32_t>(std::count_if(this->industries.begin(), this->industries.end(), [kind](const Industry &i) { return !i.closed && (kind == IndustryKind::End || i.kind == kind); }));
}

/** Companies with a running train that brings or takes cargo of this industry, like WhoCanServiceIndustry(). */
CompanyMask World::ServedBy(const Industry &industry) const
{
	std::vector<FacilityID> stations;
	for (const auto &[id, f] : this->facilities) {
		if (Serves(*this, f, industry)) stations.push_back(id);
	}
	CompanyMask companies = 0;
	if (stations.empty()) return companies;
	for (const auto &[id, carrier] : this->Carriers()) {
		const Carrier &t = *carrier;
		if ((companies >> (t.owner - 1) & 1) != 0) continue;
		if (std::none_of(t.vehicles.begin(), t.vehicles.end(), [&](const Vehicle &v) { return GetVehicleSpec(v.kind).capacity > 0 && (industry.Input(v.cargo_type) != nullptr || industry.Output(v.cargo_type) != nullptr); })) continue;
		if (std::any_of(t.orders.begin(), t.orders.end(), [&](const Order &o) { return std::find(stations.begin(), stations.end(), o.station) != stations.end(); })) companies |= static_cast<CompanyMask>(1 << (t.owner - 1));
	}
	return companies;
}

void World::AddIndustryNews(NewsType type, uint32_t index, CargoType cargo, int32_t value)
{
	const Industry &industry = this->industries[index];
	NewsItem item{this->tick, type, 0, IndustryName(*this, industry)};
	item.cargo = cargo;
	/* News about a closure stays when the industry is gone, so it links to the place. */
	item.link = {type == NewsType::IndustryCloses ? NewsLinkKind::Place : NewsLinkKind::Industry, index, industry.pos};
	item.value = value;
	item.industry = industry.kind;
	item.served = this->ServedBy(industry);
	this->AddNews(std::move(item));
}

/**
 * Let the production change, or the industry close.
 * @param monthly True for the change of every month, false for the one of a random industry.
 */
void World::ChangeIndustry(uint32_t index, bool monthly)
{
	Industry &industry = this->industries[index];
	const IndustrySpec &spec = GetIndustrySpec(industry.kind);
	const bool original = this->settings.economy == EconomyKind::Original;
	/* Arctic oil wells are as good as other industries. */
	const bool only_decreases = spec.only_decreases && this->land->GetClimate() == Climate::Temperate;
	if (monthly == original || this->settings.economy == EconomyKind::Frozen || spec.life == IndustryLife::Permanent) return;

	bool close = false;
	if (spec.IsRaw() && original) {
		if (!only_decreases && this->RandomBelow(3) != 0) return;
		const bool served = industry.outputs[0].PercentMoved() > 60;
		const bool up = !only_decreases && served != (this->RandomBelow(3) == 0);
		if (!up && industry.level <= Industry::LOWEST_LEVEL) {
			close = true;
		} else if (!up || industry.level < Industry::HIGHEST_LEVEL) {
			industry.level = static_cast<uint8_t>(up ? industry.level * 2 : industry.level / 2);
			for (IndustryStore &s : industry.outputs) {
				const auto row = std::find_if(spec.outputs.begin(), spec.outputs.end(), [&s](const IndustrySpec::Output &o) { return o.cargo == s.cargo; });
				s.rate = (row->rate * industry.level + Industry::NORMAL_LEVEL - 1) / Industry::NORMAL_LEVEL;
			}
			this->AddIndustryNews(up ? NewsType::ProductionDoubles : NewsType::ProductionHalves, index, industry.outputs[0].cargo);
		}
	} else if (spec.IsRaw()) {
		close = true;
		for (IndustryStore &s : industry.outputs) {
			const uint32_t old = s.rate;
			uint32_t rate = old;
			if (this->RandomBelow(22) == 0) {
				const uint32_t moved = s.PercentMoved();
				const uint32_t dice = this->RandomBelow(6);
				const bool up = !only_decreases && dice < (moved <= 60 ? 2u : moved <= 80 ? 4u : 5u);
				const uint32_t change = std::max(1u, (this->RandomBelow(50) + 10) * old / 256);
				rate = up ? old + change : old - std::min(old, change);
			}
			rate = std::clamp(rate, 1u, s.cargo == CargoType::Passengers ? 16u : 255u);
			if (rate == old && old > 1) {
				close = false;
				continue;
			}
			s.rate = rate;
			if (rate > 1) close = false;
			const int32_t percent = static_cast<int32_t>(rate * 100 / std::max(old, 1u)) - 100;
			if (std::abs(percent) >= 10) this->AddIndustryNews(percent > 0 ? NewsType::ProductionUp : NewsType::ProductionDown, index, s.cargo, std::abs(percent));
		}
	} else if (this->tick - industry.last_worked >= uint64_t{ABANDONED_YEARS} * calendar::YEAR) {
		close = this->RandomBelow(original ? 2 : 180) == 0;
	}
	/* The last one of its kind stays, except for oil wells. */
	if (!close || (!only_decreases && this->CountIndustries(industry.kind) <= 1)) return;
	industry.closing = true;
	this->AddIndustryNews(NewsType::IndustryCloses, index, industry.outputs[0].cargo, spec.IsRaw() ? 0 : 1);
}

/** Decide how many industries of each kind there should be. */
void World::PlanIndustries()
{
	IndustryPlanner &p = this->industry_planner;
	bool changed = false;
	uint32_t planned = 0, chances = 0;
	for (size_t k = 0; k < INDUSTRY_KINDS; k++) {
		const uint32_t chance = OpeningChance(*this, static_cast<IndustryKind>(k));
		changed |= chance != p.kinds[k].chance;
		p.kinds[k].chance = chance;
		planned += p.kinds[k].target;
		chances += chance;
	}
	const uint32_t total = p.wanted >> 16;
	if ((!changed && planned == total) || chances == 0) return;
	for (auto &k : p.kinds) k.target = 0;
	for (uint32_t i = 0; i < total; i++) {
		uint32_t dice = this->RandomBelow(chances);
		size_t k = 0;
		while (dice >= p.kinds[k].chance) dice -= p.kinds[k++].chance;
		p.kinds[k].target++;
	}
}

/** Look for a place at random. @return Number of the industry, or INVALID_ID. */
uint32_t World::PlaceIndustry(IndustryKind kind, uint32_t tries, CompanyID founder)
{
	if (GetIndustryPlacement(kind).IsInTown()) {
		for (; tries > 0 && !this->houses.empty(); tries--) {
			auto house = std::next(this->houses.begin(), this->RandomBelow(static_cast<uint32_t>(this->houses.size())));
			const Vec2 pos = house->second.pos;
			if (this->FindHouseFor(kind, pos) == house->first) return this->OpenIndustry(kind, pos, 0, founder);
		}
		return INVALID_ID;
	}
	const MapPlan *plan = this->land->Plan(); // It knows where towns and ground suit an industry.
	for (; tries > 0; tries--) {
		const double x = this->RandomBelow(static_cast<uint32_t>(this->terrain.SizeX()));
		const double z = this->RandomBelow(static_cast<uint32_t>(this->terrain.SizeZ()));
		const double heading = this->RandomBelow(628) / 100.0;
		if (plan != nullptr && !plan->SiteScore(kind, {x, z}).has_value()) continue;
		if (CheckIndustrySite(*this, kind, {x, z}, WrapAngle(heading)).empty()) return this->OpenIndustry(kind, {x, z}, WrapAngle(heading), founder);
	}
	return INVALID_ID;
}

/** Let an industry open, if there are too few. */
void World::TryNewIndustry()
{
	this->PlanIndustries();
	IndustryPlanner &p = this->industry_planner;
	std::array<uint32_t, INDUSTRY_KINDS> lacking{};
	int64_t missing = 0;
	uint32_t total = 0;
	for (size_t k = 0; k < INDUSTRY_KINDS; k++) {
		const int64_t difference = static_cast<int64_t>(p.kinds[k].target) - this->CountIndustries(static_cast<IndustryKind>(k));
		missing += difference;
		if (p.kinds[k].wait > 0 || difference <= 0) continue;
		lacking[k] = static_cast<uint32_t>(difference);
		total += lacking[k];
	}
	if (!this->IsInRecession() && missing > 0 && total > 0) {
		uint32_t dice = this->RandomBelow(total);
		size_t k = 0;
		while (dice >= lacking[k]) dice -= lacking[k++];
		IndustryPlanner::Kind &kind = p.kinds[k];
		if (this->PlaceIndustry(static_cast<IndustryKind>(k), 2000, 0) == INVALID_ID) {
			kind.wait = kind.longest_wait + 1;
			kind.longest_wait = std::min(1000u, kind.longest_wait + 2);
		} else {
			kind.longest_wait = std::max(kind.longest_wait / 2, 1u);
		}
	}
	for (auto &k : p.kinds) {
		if (k.wait > 0) k.wait--;
	}
}

/** A few random changes a day, more on a bigger map. */
void World::TickIndustryDay()
{
	IndustryPlanner &p = this->industry_planner;
	const uint32_t units = static_cast<uint32_t>(this->land->Size().width * this->land->Size().height);
	p.change_counter += std::max(1u, 65536 / 31 * units / NORMAL_MAP_UNITS);
	const uint32_t changes = p.change_counter >> 16;
	p.change_counter &= 0xFFFF;
	if (changes == 0) return;

	const uint32_t count = this->CountIndustries();
	const uint32_t behind = (p.wanted >> 16) - std::min(p.wanted >> 16, count);
	const uint32_t chance = std::min(9u, 3 + behind);
	for (uint32_t i = 0; i < changes; i++) {
		if (this->RandomBelow(100) < chance) {
			if (this->settings.new_industries) this->TryNewIndustry();
		} else if (count > 0) {
			/* One of those that are open. */
			uint32_t skip = this->RandomBelow(count), index = 0;
			while (index < this->industries.size() && (this->industries[index].closed || skip-- > 0)) index++;
			if (index < this->industries.size() && !this->industries[index].closing) this->ChangeIndustry(index, false);
		}
	}
}

void World::TickIndustryMonth()
{
	/* Three and a half more industries for every ten years on a map of normal size, if there was room for the last ones. */
	const uint32_t units = static_cast<uint32_t>(this->land->Size().width * this->land->Size().height);
	const uint32_t behind = 1 + std::min(99u, 3 * units / NORMAL_MAP_UNITS);
	IndustryPlanner &p = this->industry_planner;
	if (this->settings.new_industries && this->CountIndustries() + behind >= p.wanted >> 16) p.wanted += 0x38000 / 120 * units / NORMAL_MAP_UNITS;

	for (uint32_t index = 0; index < this->industries.size(); index++) {
		Industry &i = this->industries[index];
		if (i.closed) continue;
		if (std::any_of(i.outputs.begin(), i.outputs.end(), [](const IndustryStore &s) { return s.made > 0; }) || (GetIndustrySpec(i.kind).cuts_trees && i.working)) i.last_worked = this->tick;
		for (auto *stores : {&i.outputs, &i.inputs}) {
			for (IndustryStore &s : *stores) {
				s.last_made = std::exchange(s.made, 0);
				s.last_moved = std::exchange(s.moved, 0);
				s.months.insert(s.months.begin(), {s.last_made, s.last_moved});
				if (s.months.size() > IndustryStore::MAX_MONTHS) s.months.pop_back();
			}
		}
		if (i.closing) {
			this->RemoveIndustry(index);
		} else {
			this->ChangeIndustry(index, true);
		}
	}
}

/** Fell the closest tree, as ChopLumberMillTrees(). @return False when there are none left. */
bool World::CutTreeNear(Vec2 pos)
{
	constexpr double REACH = 20 * 16, SIZE = Terrain::CHUNK_CELLS * Terrain::SPACING;
	TreeID nearest = INVALID_ID;
	double distance = REACH;
	for (int z = std::max(0, static_cast<int>((pos.z - REACH) / SIZE)); z <= std::min(this->terrain.ChunksZ() - 1, static_cast<int>((pos.z + REACH) / SIZE)); z++) {
		for (int x = std::max(0, static_cast<int>((pos.x - REACH) / SIZE)); x <= std::min(this->terrain.ChunksX() - 1, static_cast<int>((pos.x + REACH) / SIZE)); x++) {
			this->ForTreesIn(static_cast<uint32_t>(z * this->terrain.BlocksX() + x), [&](TreeID id, const Tree &tree) {
				const double d = Distance(tree.pos, pos);
				if (d >= distance) return;
				distance = d;
				nearest = id;
			});
		}
	}
	if (nearest == INVALID_ID) return false;
	const int block = static_cast<int>(nearest / 256);
	this->felled.insert(nearest);
	this->terrain.Touch(block % this->terrain.BlocksX() * Terrain::CHUNK_CELLS + 32, block / this->terrain.BlocksX() * Terrain::CHUNK_CELLS + 32);
	this->revision++;
	return true;
}

void World::TickIndustry(Industry &industry, uint32_t index)
{
	const IndustrySpec &spec = GetIndustrySpec(industry.kind);
	auto store = [](std::vector<IndustryStore> &stores, CargoType cargo) -> IndustryStore & {
		return *std::find_if(stores.begin(), stores.end(), [cargo](const IndustryStore &s) { return s.cargo == cargo; });
	};
	std::vector<FacilityID> stations;
	for (const auto &[id, f] : this->facilities) {
		if (Serves(*this, f, industry)) stations.push_back(id);
	}

	uint32_t made = 0;
	for (IndustryStore &s : industry.outputs) {
		if (s.rate == 0) continue;
		const uint32_t capacity = StoreCapacity(s);
		const uint32_t harvest = std::min(this->ScaleCargo(this->IsInRecession() ? (s.rate + 1) / 2 : s.rate, this->settings.industry_cargo), capacity - std::min(s.amount, capacity));
		s.amount += harvest;
		s.total += harvest;
		s.made += harvest;
		made += harvest;
	}
	bool cuts = false;
	if (spec.cuts_trees && industry.unfinished == 0) {
		constexpr uint32_t WOOD_OF_TREE = 45;
		IndustryStore &wood = industry.outputs[0];
		cuts = wood.amount + WOOD_OF_TREE <= rules::STORE_CAPACITY;
		/* One tree every 512 ticks of OpenTTD. */
		if (cuts && (this->tick / rules::INDUSTRY_TICKS + index) % 2 == 0) {
			cuts = this->CutTreeNear(industry.pos);
			if (cuts) {
				wood.amount += WOOD_OF_TREE;
				wood.total += WOOD_OF_TREE;
				wood.made += WOOD_OF_TREE;
			}
		} else {
			cuts = industry.working; // A full store is no reason to close.
		}
	}
	uint32_t used = 0;
	for (const IndustrySpec::Input &i : spec.inputs) {
		IndustryStore &s = store(industry.inputs, i.cargo);
		const uint32_t ground = std::min(s.amount, std::max(rules::MILL_SPEED, s.amount / 10));
		s.amount -= ground;
		s.total += ground;
		s.made += ground;
		used += ground;
		if (i.result == CargoType::End) continue;
		IndustryStore &result = store(industry.outputs, i.result);
		const uint32_t product = ground * i.yield / 16;
		const uint32_t kept = std::min(product, rules::STORE_CAPACITY - std::min(result.amount, rules::STORE_CAPACITY));
		result.amount += kept;
		result.total += product;
		result.made += product;
		this->wasted[i.result] += product - kept;
	}

	if (spec.cuts_trees) {
		industry.working = cuts;
	} else if (industry.IsSupplier()) {
		if (industry.working && made == 0) {
			/* On a big map, only industries with a station make news. */
			if (!stations.empty()) this->AddIndustryNews(NewsType::FarmFull, index, industry.outputs[0].cargo);
			industry.working = false;
		} else if (std::any_of(industry.outputs.begin(), industry.outputs.end(), [](const IndustryStore &s) { return s.amount < StoreCapacity(s) / 2; })) {
			industry.working = true;
		}
	} else if (industry.working != (used > 0)) {
		/* Waiting for the next train is not news. An industry that nobody serves any more is. */
		const std::vector<std::pair<TrainID, Carrier *>> carriers = this->Carriers();
		const bool served = std::any_of(carriers.begin(), carriers.end(), [&](const auto &t) {
			return t.second->running && std::any_of(t.second->orders.begin(), t.second->orders.end(), [&](const Order &o) { return std::find(stations.begin(), stations.end(), o.station) != stations.end(); });
		});
		if (used > 0 || !served) {
			industry.working = used > 0;
			this->AddIndustryNews(industry.working ? NewsType::MillStarts : NewsType::MillStops, index, industry.inputs[0].cargo);
		}
	}

	if (industry.unfinished > 0) {
		industry.unfinished--;
		return;
	}
	/* Cargo only comes to stations where a vehicle has called for it. What the carts take and the station does not get is lost. */
	for (IndustryStore &s : industry.outputs) {
		if (std::none_of(stations.begin(), stations.end(), [&](FacilityID id) { return this->facilities.at(id).Cargo(s.cargo).rated; })) continue;
		const uint32_t taken = std::min(std::max(rules::CART_LOAD, 2 * s.rate), s.amount);
		const uint32_t moved = this->MoveCargo(s.cargo, taken, stations, {SourceKind::Industry, index});
		s.amount -= taken;
		s.moved += moved;
		this->wasted[s.cargo] += taken - moved;
	}
}

void World::TickIndustries()
{
	if (this->tick % calendar::DAY == 0) this->TickIndustryDay();
	if (this->tick % rules::INDUSTRY_TICKS != 0) return;
	for (uint32_t i = 0; i < this->industries.size(); i++) {
		if (this->industries[i].closed) continue;
		this->TickIndustry(this->industries[i], i);
		if (HasFields(this->industries[i].kind) && this->RandomBelow(8) == 0) this->PlantField(i);
	}
	this->TickFields();
}

CommandResult World::Run(const BuildIndustry &command, CompanyID company)
{
	if (!IsIndustryAvailable(*this, command.kind)) return {"This industry cannot be built here."};
	const IndustrySpec &spec = GetIndustrySpec(command.kind);
	if (spec.IsRaw() && this->settings.raw_industries != RawIndustryFunding::Fund) return {"Only industries that need supplies can be built."};
	if (!(std::abs(command.pos.x) < 1e6 && std::abs(command.pos.z) < 1e6 && std::abs(command.heading) < 10)) return {"This is not on the map."};
	const std::string error = CheckIndustrySite(*this, command.kind, command.pos, command.heading, company);
	if (!error.empty()) return {error};
	const Money cost = this->mode == GameMode::Creative ? 0 : IndustryPrice(*this, command.kind);
	if (!this->CanPay(company, cost)) return {"There is not enough money for this."};
	this->Book(company, LedgerKind::Property, -cost);
	return {{}, cost, this->OpenIndustry(command.kind, command.pos, command.heading, company)};
}

CommandResult World::Run(const ProspectIndustry &command, CompanyID company)
{
	if (!IsIndustryAvailable(*this, command.kind) || !GetIndustrySpec(command.kind).IsRaw() || this->settings.raw_industries != RawIndustryFunding::Prospect) return {"Nobody can search for this."};
	const Money cost = this->mode == GameMode::Creative ? 0 : IndustryPrice(*this, command.kind);
	if (!this->CanPay(company, cost)) return {"There is not enough money for this."};
	/* The search costs the same when nothing is found. */
	this->Book(company, LedgerKind::Property, -cost);
	if (this->Random() > GetIndustrySpec(command.kind).prospect_chance) return {{}, cost};
	return {{}, cost, this->PlaceIndustry(command.kind, 5000, company)};
}

} // namespace rf
