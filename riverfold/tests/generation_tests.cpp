/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file generation_tests.cpp Tests of new maps by the rules of OpenTTD. */

#include "test.h"

#include "sim/height_picture.h"
#include "sim/map_plan.h"
#include "sim/planner.h"
#include "sim/save.h"
#include "sim/town.h"
#include "sim/town_list.h"
#include "sim/town_names.h"
#include "sim/world.h"

#include <chrono>
#include <fstream>
#include <iterator>
#include <map>
#include <set>

using namespace rf;

static double Milliseconds(std::chrono::steady_clock::time_point from)
{
	return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - from).count();
}

/** What must hold on every new map. */
static void CheckPlaces(const Land &land, const MapSettings &settings)
{
	const double width = land.CellsX() * Land::SPACING, depth = land.CellsZ() * Land::SPACING;
	const std::vector<TownSite> &towns = land.Towns();
	std::set<std::string> names;
	size_t bad = 0;
	for (size_t i = 0; i < towns.size(); i++) {
		const TownSite &t = towns[i];
		if (!names.insert(t.name).second || t.name.empty() || t.size < 1 || land.WaterAt(t.centre) || t.centre.x < 190 || t.centre.z < 190 || t.centre.x > width - 190 || t.centre.z > depth - 190) bad++;
		for (size_t j = 0; j < i; j++) bad += Distance(t.centre, towns[j].centre) < settings.town_distance * 16;
	}
	CHECK(bad == 0);
	bad = 0;
	CHECK(!towns.empty());

	names.clear();
	std::vector<int> fields(land.Industries().size(), 0);
	for (const Field &f : land.Fields()) {
		const Vec2 middle = (f.corners[0] + f.corners[1] + f.corners[2] + f.corners[3]) * 0.25;
		REQUIRE(f.industry < land.Industries().size());
		fields[f.industry]++;
		bad += land.WaterAt(middle).has_value() || land.CoverAt(middle) != GroundCover::Field || Distance(middle, land.Industries()[f.industry].pos) > 800 || f.crop > 8 || land.DesertAt(middle) > 0.5 || f.fence > 6;
	}
	CHECK(bad == 0);
	bad = 0;
	size_t touching = 0;
	int poor_farms = 0, bare_forests = 0, farms = 0, forests = 0;
	for (size_t i = 0; i < land.Industries().size(); i++) {
		const IndustrySite &site = land.Industries()[i];
		CHECK(names.insert(site.name).second);
		const IndustryPlacement &rules = GetIndustryPlacement(site.kind);
		for (size_t j = 0; j < i; j++) {
			const IndustrySite &other = land.Industries()[j];
			const Vec2 d = other.pos - site.pos;
			if (std::find(rules.conflicts.begin(), rules.conflicts.end(), other.kind) != rules.conflicts.end() && std::max(std::abs(d.x), std::abs(d.z)) <= placement::CONFLICT_DISTANCE) bad++;
			if (Length(d) < site.radius + other.radius) touching++;
		}
		for (const TownSite &t : towns) touching += Distance(t.centre, site.pos) < t.radius + site.radius;
		if (HasFields(site.kind)) {
			farms++;
			poor_farms += fields[i] < 6;
		}
		if (site.kind == IndustryKind::Forest) {
			int trees = 0;
			const int bx = static_cast<int>(site.pos.x / 128), bz = static_cast<int>(site.pos.z / 128);
			for (int z = bz - 1; z <= bz + 1; z++) {
				for (int x = bx - 1; x <= bx + 1; x++) trees += static_cast<int>(land.TreesIn(x, z).size());
			}
			forests++;
			bare_forests += trees < 300;
		}
	}
	CHECK(bad == 0);
	bad = 0;
	CHECK(touching == 0);
	if (poor_farms * 10 > farms) std::printf("    %d of %d farms have few fields\n", poor_farms, farms);
	if (settings.town_number < 5000) CHECK(poor_farms * 5 <= farms + 5); // The first farm of a small map may have to stand between hills.
	CHECK(bare_forests * 10 <= forests);
	for (const Building &b : land.Buildings()) {
		const Vec2 along = FromHeading(b.heading) * b.half_size.x, left = LeftOf(FromHeading(b.heading)) * b.half_size.z;
		for (Vec2 corner : {along + left, along - left, left - along, Vec2{} - along - left}) bad += land.WaterAt(b.pos + corner).has_value();
	}
	CHECK(bad == 0);
	for (const IndustrySite &i : land.Industries()) {
		if (GetIndustryPlacement(i.kind).map_chance[static_cast<size_t>(settings.climate)] == 0) bad++;
		if (settings.climate >= Climate::Tropic) bad += !land.Plan()->Suits(i.kind, i.pos, land.HeightAt(i.pos));
		if (settings.climate != Climate::Arctic) continue;
		if (i.kind == IndustryKind::Forest && land.HeightAt(i.pos) < land.SnowLine() - 3) bad++;
		if (i.kind == IndustryKind::Farm && land.HeightAt(i.pos) > land.SnowLine() + 1) bad++;
	}
	CHECK(bad == 0);
	/* Lighthouses stand on the coast, and transmitters on hills. */
	for (const Building &b : land.Buildings()) {
		if (b.kind == BuildingKind::Transmitter) CHECK(land.HeightAt(b.pos) > Land::WATER_LEVEL + 28);
		if (b.kind != BuildingKind::Lighthouse) continue;
		bool coast = false;
		for (int i = 0; i < 32; i++) coast |= land.WaterAt(b.pos + FromHeading(i * PI / 8) * (i < 16 ? 110 : 60)) == Land::WATER_LEVEL;
		CHECK(coast);
	}
}

TEST(generation, EverySizeHasItsPlaces)
{
	for (int side : {2, 4, 8, 16, 32}) {
		const auto start = std::chrono::steady_clock::now();
		const World w(3, GameMode::Company, {side, side}, MapSettings{});
		const double ms = Milliseconds(start);
		const Land &land = w.GetLand();
		std::printf("    %d km: %d towns, %d industries, %d fields, made in %.0f ms\n", side, static_cast<int>(land.Towns().size()), static_cast<int>(w.Industries().size()), static_cast<int>(land.Fields().size()), ms);
		CheckPlaces(land, MapSettings{});
		CHECK(w.Industries().size() == land.Industries().size() && w.Industries().size() >= 8);
		CHECK(static_cast<int>(land.Towns().size()) >= std::max(2, side * side * 23 / 16 / 2));
		std::map<IndustryKind, int> kinds;
		for (const IndustrySite &i : land.Industries()) kinds[i.kind]++;
		if (side >= 8) CHECK(kinds.size() == 10);
		/* A large map has cities that stand out, and hamlets. */
		if (side >= 8) {
			uint32_t most = 0, least = UINT32_MAX;
			for (const TownSite &t : land.Towns()) {
				most = std::max(most, t.people);
				least = std::min(least, t.people);
			}
			CHECK(most > 2000 && least < 200);
			auto count = [&land](BuildingKind kind) { return std::count_if(land.Buildings().begin(), land.Buildings().end(), [kind](const Building &b) { return b.kind == kind; }); };
			std::printf("    %d lighthouses, %d transmitters\n", static_cast<int>(count(BuildingKind::Lighthouse)), static_cast<int>(count(BuildingKind::Transmitter)));
			CHECK(count(BuildingKind::Lighthouse) >= 3 && count(BuildingKind::Transmitter) >= 10);
		}
	}
}

TEST(generation, EverySettingWorks)
{
	std::vector<MapSettings> all;
	auto each = [&all](auto MapSettings::*member, int last) {
		for (int i = 0; i <= last; i++) {
			MapSettings s;
			s.*member = static_cast<std::remove_reference_t<decltype(s.*member)>>(i);
			all.push_back(s);
		}
	};
	each(&MapSettings::terrain, 5);
	each(&MapSettings::roughness, 3);
	each(&MapSettings::shape, 3);
	each(&MapSettings::climate, 2);
	each(&MapSettings::variety, 5);
	each(&MapSettings::sea, 4);
	each(&MapSettings::sea_sides, SIDES_RANDOM);
	each(&MapSettings::rivers, 3);
	each(&MapSettings::towns, 4);
	each(&MapSettings::industries, 6);
	each(&MapSettings::trees, 3);
	each(&MapSettings::town_names, static_cast<int>(CountTownNameStyles()) - 1);
	MapSettings s;
	s.sea = SeaLevel::Custom;
	s.sea_percent = 90;
	all.push_back(s);
	s = {};
	s.terrain = TerrainType::Alpine;
	s.roughness = Roughness::VeryRough;
	s.sea_sides = 15;
	s.town_distance = 200;
	all.push_back(s);
	s = {};
	s.towns = TownAmount::Custom;
	s.town_number = 5000;
	s.city_share = 1;
	s.city_size = 10;
	s.industries = IndustryAmount::Custom;
	s.industry_number = 2000;
	all.push_back(s);
	s = {};
	s.city_share = 0;
	all.push_back(s);
	for (int terrain = 0; terrain < 6; terrain++) {
		s = {};
		s.climate = Climate::Arctic;
		s.terrain = static_cast<TerrainType>(terrain);
		s.snow_percent = static_cast<uint8_t>(terrain * 20);
		all.push_back(s);
	}
	for (int terrain = 0; terrain < 6; terrain++) {
		s = {};
		s.climate = Climate::Tropic;
		s.terrain = static_cast<TerrainType>(terrain);
		s.desert_percent = static_cast<uint8_t>(terrain * 20);
		all.push_back(s);
	}
	for (int terrain = 0; terrain < 6; terrain++) {
		s = {};
		s.climate = Climate::Toyland;
		s.terrain = static_cast<TerrainType>(terrain);
		all.push_back(s);
	}
	uint32_t seed = 100;
	for (const MapSettings &settings : all) {
		REQUIRE(settings.IsValid());
		const int failures = _failures;
		seed++;
		const Land land(seed - 1, {2 + 2 * static_cast<int>(seed % 2), 4}, settings);
		CheckPlaces(land, settings);
		if (_failures != failures) std::printf("    seed %u, setting %d\n", seed - 1, static_cast<int>(&settings - all.data()));
		if (settings.industries == IndustryAmount::None) CHECK(land.Industries().empty());
		if (settings.rivers == RiverAmount::None) CHECK(land.Plan()->Rivers().empty());
		if (settings.city_share == 0) {
			for (const TownSite &t : land.Towns()) CHECK(!t.city);
		}
	}
}

/** Fingerprint of everything on a map. */
static uint64_t Fingerprint(const Land &land)
{
	uint64_t hash = land.Checksum();
	auto add = [&hash](double value) { hash = (hash ^ static_cast<uint64_t>(std::llround(value * 1000))) * 0x100000001B3ull; };
	for (const TownSite &t : land.Towns()) {
		add(t.centre.x); add(t.centre.z); add(t.size);
		for (char c : t.name) add(static_cast<unsigned char>(c));
	}
	for (const IndustrySite &i : land.Industries()) {
		add(static_cast<int>(i.kind)); add(i.pos.x); add(i.pos.z); add(i.heading);
	}
	for (const Field &f : land.Fields()) {
		for (Vec2 c : f.corners) { add(c.x); add(c.z); }
	}
	for (const Tree &t : land.TreesIn(5, 7)) { add(t.pos.x); add(t.pos.z); add(t.size); }
	return hash;
}

/** There is a wagon for every cargo that an industry makes, and for none of the others. */
static void CheckVehicles(const World &w)
{
	std::set<CargoType> made{CargoType::Passengers, CargoType::Mail}, carried;
	for (size_t k = 0; k < static_cast<size_t>(IndustryKind::End); k++) {
		const IndustryKind kind = static_cast<IndustryKind>(k);
		if (!IsIndustryAvailable(w, kind)) continue;
		for (const auto &o : GetIndustrySpec(kind).outputs) made.insert(o.cargo);
	}
	for (size_t k = 0; k < VEHICLE_KINDS; k++) {
		const VehicleKind kind = static_cast<VehicleKind>(k);
		const VehicleSpec &spec = GetVehicleSpec(kind);
		if (!spec.IsEngine() && w.CanBuyModel(kind, 1)) carried.insert(spec.cargo);
	}
	CHECK(carried == made);
}

TEST(generation, ArcticClimate)
{
	MapSettings settings;
	settings.climate = Climate::Arctic;
	World w(9, GameMode::Company, {8, 8}, settings);
	const Land &land = w.GetLand();
	CheckPlaces(land, settings);
	int snow = 0, dry = 0;
	for (int i = 0; i < 200 * 200; i++) {
		const Vec2 p{(i % 200 + 0.5) * 8192 / 200, (i / 200 + 0.5) * 8192 / 200};
		if (land.WaterAt(p)) continue;
		dry++;
		snow += land.HeightAt(p) > land.SnowLine();
	}
	const size_t before = w.Industries().size();
	w.FoundTowns(PlaceTowns(w));
	std::map<IndustryKind, int> kinds;
	for (const Industry &i : w.Industries()) kinds[i.kind]++;
	for (const auto &[kind, count] : kinds) std::printf("    %d %s\n", count, GetIndustrySpec(kind).name);
	std::printf("    snow above %.0f m, on %d%% of the land\n", land.SnowLine(), snow * 100 / dry);
	CHECK(std::abs(snow * 100 / dry - 40) <= 4);
	CHECK(kinds.size() == 11 && kinds[IndustryKind::GoldBank] == static_cast<int>(w.Industries().size() - before));
	/* Its own locomotives. */
	CheckVehicles(w);
	CHECK(w.CanBuyModel(VehicleKind::Locomotive, 1) && w.CanBuyModel(VehicleKind::Raven, 1) && w.CanBuyModel(VehicleKind::GoldVan, 1) && w.CanBuyModel(VehicleKind::FoodVan, 1) && w.CanBuyModel(VehicleKind::PaperVan, 1));
	CHECK(!w.CanBuyModel(VehicleKind::Heron, 1) && !w.CanBuyModel(VehicleKind::SteelWagon, 1) && w.Model(VehicleKind::Heron).stage == ModelStage::Unknown);
	CHECK(kinds[IndustryKind::GoldBank] * 3 >= static_cast<int>(land.Plan()->TownIndustries().size()));
	CHECK(w.News().empty());

	/* Every house fits its place. */
	size_t wrong = 0, on_snow = 0;
	for (const auto &[id, h] : w.Houses()) {
		wrong += (GetHouseSpec(h.type).places & (h.height > land.SnowLine() ? ON_SNOW : BELOW_SNOW)) == 0;
		on_snow += h.height > land.SnowLine();
	}
	CHECK(wrong * 50 <= w.Houses().size());
	size_t hungry = 0;
	for (const auto &[id, t] : w.Towns()) hungry += w.NeedsFood(t);
	std::printf("    %d of %d houses on the snow, %d of %d towns need food\n", static_cast<int>(on_snow), static_cast<int>(w.Houses().size()), static_cast<int>(hungry), static_cast<int>(w.Towns().size()));
	CHECK(hungry > 0 && hungry < w.Towns().size());

	/* Towns that need food and get none stay as they are. */
	for (uint32_t i = 0; i < 2 * scale::MONTH; i++) w.Tick();
	for (const auto &[id, t] : w.Towns()) CHECK(!(w.NeedsFood(t) && t.growing));
	std::string error;
	const auto loaded = UnpackWorld(PackWorld(w), error);
	REQUIRE(loaded != nullptr);
	CHECK(loaded->Hash() == w.Hash());
	CHECK(loaded->GetLand().SnowLine() == land.SnowLine());
}

TEST(generation, SubTropicalClimate)
{
	MapSettings settings;
	settings.climate = Climate::Tropic;
	World w(9, GameMode::Creative, {8, 8}, settings);
	const Land &land = w.GetLand();
	CheckPlaces(land, settings);
	int zones[3] = {}, dry = 0;
	for (int i = 0; i < 200 * 200; i++) {
		const Vec2 p{(i % 200 + 0.5) * 8192 / 200, (i / 200 + 0.5) * 8192 / 200};
		if (land.WaterAt(p)) continue;
		dry++;
		zones[static_cast<size_t>(land.ZoneAt(p))]++;
	}
	std::printf("    desert %d%%, rainforest %d%%\n", zones[1] * 100 / dry, zones[2] * 100 / dry);
	CHECK(std::abs(zones[1] * 100 / dry - settings.desert_percent) <= 10);
	CHECK(zones[2] * 100 / dry >= 5);

	w.FoundTowns(PlaceTowns(w));
	std::map<IndustryKind, int> kinds;
	for (const Industry &i : w.Industries()) kinds[i.kind]++;
	for (const auto &[kind, count] : kinds) std::printf("    %d %s\n", count, GetIndustrySpec(kind).name);
	CHECK(kinds.size() == 12 && !kinds.contains(IndustryKind::LumberMill));
	CheckVehicles(w);
	CHECK(w.CanBuyModel(VehicleKind::Raven, 1) && !w.CanBuyModel(VehicleKind::Heron, 1) && !w.CanBuyModel(VehicleKind::CoalWagon, 1) && !w.CanBuyModel(VehicleKind::GoldVan, 1));
	size_t wrong = 0, thirsty = 0;
	for (const auto &[id, h] : w.Houses()) wrong += (GetHouseSpec(h.type).places & TROPIC) == 0;
	CHECK(wrong == 0);
	for (const auto &[id, t] : w.Towns()) thirsty += w.NeedsWater(t) && w.NeedsFood(t);
	std::printf("    %d of %d towns need food and water\n", static_cast<int>(thirsty), static_cast<int>(w.Towns().size()));
	CHECK(thirsty > 0 && thirsty < w.Towns().size());

	/* A lumber mill cuts the trees around it. It only stands in the rainforest. */
	CommandResult built;
	std::string problem;
	for (int i = 0; i < 20000 && built.id == INVALID_ID; i++) {
		const Vec2 p{(i % 150 + 0.5) * 8192 / 150, (i / 150 + 0.5) * 8192 / 150};
		const CommandResult result = w.Execute(BuildIndustry{IndustryKind::LumberMill, p, 0}, 1);
		if (result.Succeeded()) built = result;
		if (land.ZoneAt(p) == LandZone::Desert) CHECK(!result.Succeeded());
	}
	REQUIRE(built.id != INVALID_ID);
	const size_t felled = w.FelledTrees();
	for (uint32_t i = 0; i < 3 * scale::MONTH; i++) w.Tick();
	std::printf("    the lumber mill cut %d trees\n", static_cast<int>(w.FelledTrees() - felled));
	CHECK(w.Industries()[built.id].outputs[0].total >= 45 * 5);
	/* It keeps working when its store is full. */
	for (uint32_t i = 0; i < 2 * scale::MONTH; i++) w.Tick();
	CHECK(w.Industries()[built.id].outputs[0].made == 0 && w.Industries()[built.id].working);
	CHECK(w.TickCount() - w.Industries()[built.id].last_worked <= scale::MONTH);
	CHECK(DeliveryIncome(CargoType::Wood, 100, 1600, 5, Climate::Tropic) > DeliveryIncome(CargoType::Wood, 100, 1600, 5));
	for (const auto &[id, t] : w.Towns()) CHECK(!(w.NeedsWater(t) && t.growing));
	std::string error;
	const auto loaded = UnpackWorld(PackWorld(w), error);
	REQUIRE(loaded != nullptr);
	CHECK(loaded->Hash() == w.Hash());
}

/** Play for two months, with new industries and all, and save. */
static void CheckPlayAndSave(World &w)
{
	for (uint32_t i = 0; i < 2 * scale::MONTH; i++) w.Tick();
	std::string error;
	const auto loaded = UnpackWorld(PackWorld(w), error);
	REQUIRE(loaded != nullptr);
	CHECK(loaded->Hash() == w.Hash());
}

static std::vector<uint8_t> ReadTestFile(const char *name)
{
	std::ifstream file(std::string(TEST_DATA) + name, std::ios::binary);
	return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

TEST(generation, MapsFromPictures)
{
	/* The same hill in six kinds of file. */
	std::string error;
	const auto hill = ReadHeightPicture(ReadTestFile("hill_grey.png"), error);
	REQUIRE(hill.has_value());
	CHECK(hill->width == 90 && hill->height == 61 && hill->pixels[25 * 90 + 50] == 255 && hill->pixels[0] == 0);
	for (const char *name : {"hill_grey.bmp", "hill_rgb.bmp", "hill_rle.bmp", "hill_rgba.png", "hill_grey16_interlaced.png"}) {
		const std::vector<uint8_t> data = ReadTestFile(name);
		const auto other = ReadHeightPicture(data, error);
		CHECK(other.has_value() && other->pixels == hill->pixels);
		/* Damaged files give an error, or another picture. */
		for (size_t size = 0; size < data.size(); size += 7) {
			const auto part = ReadHeightPicture(std::span(data).first(size), error);
			CHECK(part.has_value() || !error.empty());
		}
		for (size_t at = 8; at < data.size(); at += 5) {
			std::vector<uint8_t> broken = data;
			broken[at] ^= static_cast<uint8_t>(1 + at % 255);
			const auto part = ReadHeightPicture(broken, error);
			CHECK(!part.has_value() || part->pixels.size() == static_cast<size_t>(part->width) * part->height);
		}
	}
	CHECK(!ReadHeightPicture(ReadTestFile("map_1001.save"), error).has_value());

	/* The top is where the picture has it, also after a turn, and the edge is sea. */
	for (int turns = 0; turns < 4; turns++) {
		MapSettings settings;
		settings.terrain = TerrainType::Custom;
		settings.highest_level = 20;
		UsePicture(settings, {4, 2}, *hill, turns);
		const Land land(5, {4, 2}, settings);
		Vec2 top;
		double highest = 0;
		for (int i = 0; i < 128 * 64; i++) {
			const Vec2 p{(i % 128 + 0.5) * 32, (i / 128 + 0.5) * 32};
			if (land.HeightAt(p) <= highest) continue;
			highest = land.HeightAt(p);
			top = p;
		}
		/* Pixels to the east and north of the middle. */
		const Vec2 away[4] = {{5.5, 5}, {5, -5.5}, {-5.5, -5}, {-5, 5.5}};
		const double pixel = 2048.0 / (turns % 2 == 0 ? 61 : 90);
		CHECK(Distance(top, Vec2{2048, 1024} + away[turns] * pixel) < 70);
		CHECK(highest > 125 && highest < 175);
		CHECK(land.WaterAt(Vec2{20, 20}).has_value() && land.WaterAt(Vec2{4070, 2030}).has_value());
		CHECK(!land.Towns().empty());
	}

	/* The save holds the hills. */
	MapSettings settings;
	UsePicture(settings, {2, 2}, *hill);
	World w(5, GameMode::Company, {2, 2}, settings);
	w.FoundTowns(PlaceTowns(w));
	const auto loaded = UnpackWorld(PackWorld(w), error);
	REQUIRE(loaded != nullptr);
	CHECK(loaded->Hash() == w.Hash());
	CHECK(loaded->GetLand().Checksum() == w.GetLand().Checksum());
	std::printf("    picture fingerprint 0x%016llX\n", static_cast<unsigned long long>(Fingerprint(w.GetLand())));
	CHECK(Fingerprint(w.GetLand()) == 0x5A74E38342308BE5ull);
}

TEST(generation, TownsFromAList)
{
	/* The example of OpenTTD, with one that is there twice. */
	const std::string text = R"([{"name": "London", "population": 2400, "city": true, "x": 0.6, "y": 0.4}, {"name": "Canterbury", "population": 217.16, "city": false, "x": 0.3, "y": 0.75}, {"name": "London", "population": 100, "city": false, "x": 0.3, "y": 0.3}])";
	std::string error;
	const auto towns = ReadTownList(text, error);
	REQUIRE(towns.has_value() && towns->size() == 3);
	CHECK((*towns)[0].name == "London" && (*towns)[0].people == 2400 && (*towns)[0].city && (*towns)[1].people == 217 && !(*towns)[1].city);

	MapSettings settings;
	settings.land = LandMaker::Flat;
	settings.sea_sides = SIDE_WEST | SIDE_NORTH;
	UseTownList(settings, {4, 2}, *towns);
	World w(5, GameMode::Company, {4, 2}, settings);
	const std::vector<TownSite> &sites = w.GetLand().Towns();
	REQUIRE(sites.size() == 2 && w.GetLand().Plan()->MissedTowns().size() == 1);
	/* "x" goes down and "y" to the right, as in OpenTTD. */
	CHECK(Distance(sites[0].centre, {0.4 * 4096, 0.4 * 2048}) < 24 && Distance(sites[1].centre, {0.75 * 4096, 0.7 * 2048}) < 24);
	w.FoundTowns(PlaceTowns(w));
	REQUIRE(w.Towns().size() == 2 && w.Signs().size() == 1);
	for (const auto &[id, town] : w.Towns()) {
		const uint32_t wanted = town.name == "London" ? 2400 : 217;
		std::printf("    %s has %u of %u people in %u houses\n", town.name.c_str(), town.population, wanted, town.houses);
		CHECK(town.population >= wanted && town.population < wanted + 1200);
		CHECK(town.city == (town.name == "London"));
	}
	CHECK(w.Signs().begin()->second.text == "London");
	const auto loaded = UnpackWorld(PackWorld(w), error);
	REQUIRE(loaded != nullptr);
	CHECK(loaded->Hash() == w.Hash() && *loaded->GetLand().Settings() == settings);

	/* Towns stay where they are in a picture that turns. This one has its hill at pixel (50.5, 25.5) of 90 by 61. */
	const auto hill = ReadHeightPicture(ReadTestFile("hill_grey.png"), error);
	REQUIRE(hill.has_value());
	const std::vector<TownEntry> entry = {{"Hilltop", 25.5 / hill->height, 50.5 / hill->width, 50, false}};
	const Vec2 away[4] = {{5.5, 5}, {5, -5.5}, {-5.5, -5}, {-5, 5.5}};
	for (int turns = 0; turns < 4; turns++) {
		UseTownList(settings, {4, 2}, entry, &*hill, turns);
		const double pixel = 2048.0 / (turns % 2 == 0 ? 61 : 90);
		CHECK(Distance({settings.town_list[0].x, settings.town_list[0].z}, Vec2{2048, 1024} + away[turns] * pixel) < 1);
	}
	/* When no town has a place, the map gets others. */
	settings = {};
	UsePicture(settings, {4, 2}, *hill);
	settings.town_list = {{"Atlantis", 5, 5, 100, false}};
	const Land island(5, {4, 2}, settings);
	CHECK(!island.Towns().empty() && island.Plan()->MissedTowns().size() == 1);

	/* Files with mistakes. */
	for (const char *bad : {"", "{}", "[]", "[3]", "[{\"name\": 3}]", "[{\"name\": \"A\"}]", "[{\"name\": \"A\", \"population\": 1, \"city\": 1, \"x\": 0.5, \"y\": 0.5}]",
		"[{\"name\": \"A\", \"population\": 1, \"city\": true, \"x\": 1.5, \"y\": 0.5}]", "[{\"name\": \"\", \"population\": 1, \"city\": true, \"x\": 0.5, \"y\": 0.5}]", "[{\"name\": \"A\""}) {
		error.clear();
		CHECK(!ReadTownList(bad, error).has_value() && !error.empty());
	}
	CHECK(!ReadTownList(std::string(200000, '['), error).has_value());
	for (size_t i = 0; i < text.size(); i++) {
		std::string broken = text;
		broken[i] = static_cast<char>(1 + i * 37 % 255);
		ReadTownList(broken, error);
		ReadTownList(std::string_view(text).substr(0, i), error);
	}
}

TEST(generation, ShipsFitOnLongRivers)
{
	double wide = 0, usable = 0;
	int falls = 0;
	for (uint32_t seed = 1; seed <= 3; seed++) {
		const MapPlan plan(seed, {8, 8}, {});
		for (const River &r : plan.Rivers()) {
			for (size_t i = 0; i + 1 < r.points.size(); i++) {
				const RiverPoint &a = r.points[i], &b = r.points[i + 1];
				if (a.half_width < 15) continue;
				const double length = Distance(a.pos, b.pos);
				wide += length;
				if (std::abs(a.surface - b.surface) > 0.05) {
					falls++;
					continue;
				}
				bool fits = true;
				for (int k = 0; k < 8; k++) {
					const MapPlan::Ground g = plan.At(a.pos + FromHeading(k * PI / 4) * 9);
					fits = fits && g.IsWet() && std::abs(g.water - a.surface) < 0.3;
				}
				if (fits) usable += length;
			}
		}
	}
	std::printf("    %.1f km of wide rivers, level and deep for %.1f km, with %d falls\n", wide / 1000, usable / 1000, falls);
	CHECK(wide > 6000 && usable > wide * 0.7);
}

TEST(generation, OriginalAndFlatLand)
{
	for (int i = 0; i < 6; i++) {
		MapSettings settings;
		settings.land = i < 4 ? LandMaker::Original : LandMaker::Flat;
		settings.climate = static_cast<Climate>(i % 4);
		settings.flat_level = static_cast<uint8_t>(i);
		const Land land(7 + static_cast<uint32_t>(i), {4, 4}, settings);
		CheckPlaces(land, settings);
		CHECK(land.Industries().size() > 5);
		if (i < 4) continue;
		const Vec2 middle{2048, 2048};
		CHECK(std::abs(land.Plan()->At(middle).height - Land::WATER_LEVEL - 1.6 - 8 * i) < 0.1);
	}
	MapSettings settings;
	settings.land = LandMaker::Original;
	const uint64_t original = Fingerprint(Land(42, {4, 8}, settings));
	std::printf("    original land fingerprint 0x%016llX\n", static_cast<unsigned long long>(original));
	CHECK(original == 0x4F3D8CED7574D959ull);

	/* A refinery only stands close to the edge, as near as the setting says. */
	for (int tiles : {12, 40}) {
		settings = {};
		settings.refinery_distance = static_cast<uint8_t>(tiles);
		settings.industries = IndustryAmount::High;
		const Land land(3, {4, 4}, settings);
		for (const IndustrySite &site : land.Industries()) {
			if (site.kind == IndustryKind::OilRefinery) CHECK(std::min({site.pos.x, site.pos.z, 4096 - site.pos.x, 4096 - site.pos.z}) <= tiles * 16);
		}
	}
}

TEST(generation, OlderMapsStillOpen)
{
	/* A saved game for every older MapPlan::VERSION, with the checksum of its land. Add one when the version goes up. */
	struct OldMap { const char *file; uint64_t checksum; size_t towns, industries, houses; };
	const OldMap maps[] = {{"map_1001.save", 0x67078BC391B7550Aull, 5, 10, 181}, {"map_1002.save", 0x5940FC620E5B91E9ull, 5, 11, 187}, {"map_1003.save", 0x328ACE0508DA4D29ull, 5, 11, 229}, {"map_1004.save", 0x6C06B8CEB598FDBCull, 3, 10, 199}, {"map_1005.save", 0x64383922ABFB2C00ull, 5, 11, 237}};
	CHECK(std::size(maps) == MapPlan::VERSION - MapPlan::OLDEST_VERSION);
	for (const OldMap &map : maps) {
		const std::vector<uint8_t> data = ReadTestFile(map.file);
		std::string error;
		const auto world = UnpackWorld(data, error);
		REQUIRE(world != nullptr);
		CHECK(world->GetLand().Checksum() == map.checksum);
		/* Also after it is saved again. */
		const auto again = UnpackWorld(PackWorld(*world), error);
		REQUIRE(again != nullptr);
		CHECK(again->GetLand().Checksum() == map.checksum && again->Hash() == world->Hash());
		CHECK(world->Towns().size() == map.towns && world->Industries().size() == map.industries && world->Houses().size() == map.houses);
	}
}

TEST(generation, SameSeedSameMap)
{
	const Land a(42, {4, 8}, {}), b(42, {4, 8}, {}), other(43, {4, 8}, {});
	CHECK(Fingerprint(a) == Fingerprint(b));
	CHECK(Fingerprint(a) != Fingerprint(other));
	MapSettings settings;
	settings.roughness = Roughness::Rough;
	CHECK(Fingerprint(Land(42, {4, 8}, settings)) != Fingerprint(a));
	/* Every computer must make this map. Change the number only together with MapPlan::VERSION. */
	std::printf("    fingerprint 0x%016llX\n", static_cast<unsigned long long>(Fingerprint(a)));
	CHECK(Fingerprint(a) == 0xD518EBD2D105557Aull);
	settings = {};
	settings.climate = Climate::Arctic;
	const uint64_t arctic = Fingerprint(Land(42, {4, 8}, settings));
	std::printf("    arctic fingerprint 0x%016llX\n", static_cast<unsigned long long>(arctic));
	CHECK(arctic == 0x7773CC76B608DB48ull);
	settings.climate = Climate::Tropic;
	const uint64_t tropic = Fingerprint(Land(42, {4, 8}, settings));
	settings.climate = Climate::Toyland;
	const uint64_t toyland = Fingerprint(Land(42, {4, 8}, settings));
	std::printf("    toyland fingerprint 0x%016llX\n", static_cast<unsigned long long>(toyland));
	CHECK(toyland == 0xD1A11B1327A08538ull);
	std::printf("    sub-tropical fingerprint 0x%016llX\n", static_cast<unsigned long long>(tropic));
	CHECK(tropic == 0xF3F4AC99C52D37FAull);

	const auto start = std::chrono::steady_clock::now();
	const auto first = a.MakeBlock(3, 4);
	int blocks = 0;
	for (int z = 0; z < 64; z += 5) {
		for (int x = 0; x < 32; x += 5) {
			b.MakeBlock(x, z);
			blocks++;
		}
	}
	std::printf("    %.2f ms for a block\n", Milliseconds(start) / (blocks + 1));
	const auto again = b.MakeBlock(3, 4);
	CHECK(first->heights == again->heights && first->river == again->river && first->trees.size() == again->trees.size());
}

TEST(generation, WaterFlowsDownAndStaysIn)
{
	for (uint32_t seed : {1u, 2u, 3u, 4u}) {
		MapSettings settings;
		settings.terrain = static_cast<TerrainType>(seed);
		settings.roughness = static_cast<Roughness>(seed % 4);
		const Land land(seed, {4, 4}, settings);
		const MapPlan &plan = *land.Plan();
		CHECK(!plan.Rivers().empty());
		size_t points = 0, dry = 0, up = 0;
		for (const River &r : plan.Rivers()) {
			for (size_t i = 0; i < r.points.size(); i++) {
				points++;
				if (i > 0 && r.points[i].surface > r.points[i - 1].surface + 0.001) up++;
				if (!plan.At(r.points[i].pos).IsWet()) dry++;
			}
		}
		/* No water stands above dry ground beside it, and the ground has no cliffs. */
		size_t walls = 0, wet = 0, cliffs = 0, all = 0;
		double highest_wall = 0, steepest = 0;
		std::vector<MapPlan::Ground> row, previous;
		for (int z = 0; z <= 2048; z++) {
			row.clear();
			for (int x = 0; x <= 2048; x++) {
				row.push_back(plan.At({x * 2.0, z * 2.0}));
				auto compare = [&](const MapPlan::Ground &a, const MapPlan::Ground &b) {
					const MapPlan::Ground &water = a.IsWet() ? a : b, &land_beside = a.IsWet() ? b : a;
					if (water.IsWet()) wet++;
					if (water.IsWet() && !land_beside.IsWet() && land_beside.height < water.water - 0.05) {
						walls++;
						highest_wall = std::max(highest_wall, water.water - land_beside.height);
					}
					if (a.IsWet() && b.IsWet() && std::abs(a.water - b.water) > 0.8) {
						walls++;
						highest_wall = std::max(highest_wall, std::abs(a.water - b.water));
					}
					all++;
					const double step = std::abs(a.height - b.height);
					steepest = std::max(steepest, step);
					if (step > 2.4) cliffs++;
				};
				if (x > 0) compare(row[static_cast<size_t>(x - 1)], row.back());
				if (z > 0) compare(previous[static_cast<size_t>(x)], row.back());
			}
			std::swap(row, previous);
		}
		std::printf("    seed %u: %d rivers, %d lakes, %d of %d river points dry, %d walls of water up to %.1f m, %d cliffs, steepest step %.1f m\n", seed, static_cast<int>(plan.Rivers().size()), static_cast<int>(plan.Lakes().size()),
			static_cast<int>(dry), static_cast<int>(points), static_cast<int>(walls), highest_wall, static_cast<int>(cliffs), steepest);
		CHECK(up == 0);
		CHECK(dry * 100 <= points);
		CHECK(walls * 20000 <= wet && highest_wall < 1.5);
		CHECK(cliffs * 200000 <= all);
	}
}

TEST(generation, Toyland)
{
	MapSettings settings;
	settings.climate = Climate::Toyland;
	World w(9, GameMode::Creative, {8, 8}, settings);
	const Land &land = w.GetLand();
	CheckPlaces(land, settings);
	w.FoundTowns(PlaceTowns(w));
	std::map<IndustryKind, int> kinds;
	for (const Industry &i : w.Industries()) kinds[i.kind]++;
	for (const auto &[kind, count] : kinds) std::printf("    %d %s\n", count, GetIndustrySpec(kind).name);
	CHECK(kinds.size() == 11);
	size_t wrong = 0, away = 0;
	double sweets = 0, drinks = 0;
	for (const auto &[id, h] : w.Houses()) wrong += (GetHouseSpec(h.type).places & TOYLAND) == 0;
	CHECK(wrong == 0 && w.Houses().size() > 500);
	for (const auto &[id, t] : w.Towns()) {
		sweets += AcceptanceAround(w, t.centre, 150, CargoType::Candy);
		drinks += AcceptanceAround(w, t.centre, 150, CargoType::FizzyDrinks);
		CHECK(AcceptanceAround(w, t.centre, 150, CargoType::Goods) == 0 && AcceptanceAround(w, t.centre, 150, CargoType::Food) == 0);
	}
	CHECK(sweets > 100 && drinks > 20);
	for (const Industry &i : w.Industries()) {
		if (i.kind != IndustryKind::ToyShop) continue;
		away += w.HousesNear(i.pos - Vec2{250, 250}, i.pos + Vec2{250, 250}).empty();
	}
	CHECK(away == 0);
	for (const Building &b : land.Buildings()) CHECK(b.kind != BuildingKind::Lighthouse && b.kind != BuildingKind::Transmitter);
	for (int i = 0; i < 64 * 64; i++) {
		for (const Tree &t : land.TreesIn(i % 64, i / 64)) wrong += t.kind < 10 || t.kind >= LAND_TREE_KINDS;
	}
	CHECK(wrong == 0);

	/* Its own trains. */
	CheckVehicles(w);
	CHECK(w.CanBuyModel(VehicleKind::Locomotive, 1) && w.CanBuyModel(VehicleKind::Dodo, 1) && !w.CanBuyModel(VehicleKind::Parakeet, 1) && !w.CanBuyModel(VehicleKind::Raven, 1));
	CHECK(GetVehicleSpec(VehicleKind::Parakeet).power > 0 && GetVehicleSpec(VehicleKind::PlasticWagon).cargo == CargoType::Plastic && !IsRoadVehicle(VehicleKind::Dodo));

	CheckPlayAndSave(w);
	settings.rules = 1004; // Older maps have no toyland.
	CHECK(!settings.IsValid());
}

TEST(generation, WetlandsAndRiverSettings)
{
	MapSettings settings;
	settings.terrain = TerrainType::Hilly;
	int found[3] = {}, dry = 0, wet = 0, trees[2] = {};
	for (uint32_t seed = 1; seed <= 6; seed++) {
		const Land land(seed, {8, 8}, settings);
		const MapPlan &plan = *land.Plan();
		for (const Lake &lake : plan.Lakes()) {
			if (lake.high.x - lake.low.x < 250 || lake.high.z - lake.low.z < 250) continue;
			found[static_cast<size_t>(lake.kind)]++;
		}
		for (int i = 0; i < 512 * 512; i++) {
			const Vec2 p{(i % 512 + 0.5) * 16, (i / 512 + 0.5) * 16};
			if (plan.WetlandAt(p) == nullptr) continue;
			(plan.At(p).IsWet() ? wet : dry)++;
			CHECK(plan.At(p).IsWet() || plan.CoverAt(p) == GroundCover::Rough || plan.CoverAt(p) == GroundCover::Shore);
		}
		for (int i = 0; i < 64 * 64; i++) {
			for (const Tree &tree : plan.TreesIn(i % 64, i / 64)) {
				if (const Lake *lake = plan.WetlandAt(tree.pos); lake != nullptr) trees[lake->kind == LakeKind::WoodedWetland]++;
			}
		}
	}
	std::printf("    %d open lakes, %d wetlands with grass and %d with trees, %d%% water\n", found[0], found[1], found[2], wet * 100 / (wet + dry));
	CHECK(found[0] > 0 && found[1] > 0 && found[2] > 0);
	CHECK(wet * 100 / (wet + dry) >= 25 && wet * 100 / (wet + dry) <= 45);
	CHECK(trees[0] == 0 && trees[1] > 100);

	/* Longer rivers, or none. */
	settings.wetlands = false;
	settings.river_length = 60;
	settings.river_bends = 1;
	const Land land(3, {8, 8}, settings);
	for (const Lake &lake : land.Plan()->Lakes()) CHECK(lake.kind == LakeKind::Open);
	CHECK(!land.Plan()->Rivers().empty());
	for (const River &r : land.Plan()->Rivers()) CHECK(Distance(r.points.front().pos, r.points.back().pos) > 60 * 16 - 100);
	settings.river_length = 1;
	CHECK(!settings.IsValid());
}

TEST(generation, SavesRememberTheSettings)
{
	MapSettings settings;
	settings.terrain = TerrainType::Mountainous;
	settings.town_names = 7;
	settings.sea_sides = SIDE_EAST;
	World w(77, GameMode::Company, {4, 2}, settings);
	for (int i = 0; i < 200; i++) w.Tick();
	std::vector<uint8_t> data = PackWorld(w);
	std::string error;
	const auto loaded = UnpackWorld(data, error);
	REQUIRE(loaded != nullptr);
	CHECK(loaded->Hash() == w.Hash());
	REQUIRE(loaded->GetLand().Settings() != nullptr);
	CHECK(*loaded->GetLand().Settings() == settings);
	CHECK(loaded->GetLand().Towns().size() == w.GetLand().Towns().size());
	/* The River Bend has none. */
	const World old(5);
	const auto bend = UnpackWorld(PackWorld(old), error);
	REQUIRE(bend != nullptr);
	CHECK(bend->GetLand().Settings() == nullptr && bend->Hash() == old.Hash());
	settings.town_names = 200;
	CHECK(!settings.IsValid());
}

TEST(generation, BridgesStayAboveHighRivers)
{
	const World w(1, GameMode::Creative, {4, 4}, MapSettings{});
	int crossings = 0;
	for (const River &r : w.GetLand().Plan()->Rivers()) {
		const RiverPoint &p = r.points[r.points.size() / 2];
		if (p.surface < World::WATER_LEVEL + 5) continue;
		const Vec2 across = LeftOf(FromHeading(Atan2(r.points[r.points.size() / 2 + 1].pos.z - p.pos.z, r.points[r.points.size() / 2 + 1].pos.x - p.pos.x)));
		if (!w.Ground().Contains(p.pos + across * 80) || !w.Ground().Contains(p.pos - across * 80)) continue;
		auto too_low = [&](double above) {
			const TrackPlan plan = PlanTrack(w, {{{p.pos - across * 80, p.surface + above}, {p.pos + across * 80, p.surface + above}}, INVALID_ID, INVALID_ID, StructureMode::Viaduct});
			return std::any_of(plan.issues.begin(), plan.issues.end(), [](const Issue &i) { return i.type == IssueType::WaterClearance; });
		};
		CHECK(too_low(rules::WATER_CLEARANCE - 1));
		CHECK(!too_low(rules::WATER_CLEARANCE + 0.5));
		crossings++;
	}
	CHECK(crossings > 0);
}

TEST(generation, TownsGetStreetsAndHouses)
{
	World w(3, GameMode::Company, {8, 8}, MapSettings{});
	const std::vector<TownSite> &sites = w.GetLand().Towns();
	const auto start = std::chrono::steady_clock::now();
	w.FoundTowns(PlaceTowns(w));
	std::printf("    %d of %d towns with %d houses in %.0f ms\n", static_cast<int>(w.Towns().size()), static_cast<int>(sites.size()), static_cast<int>(w.Houses().size()), Milliseconds(start));
	CHECK(w.Towns().size() * 20 >= sites.size() * 19);
	uint32_t most = 0, least = UINT32_MAX;
	for (const auto &[id, t] : w.Towns()) {
		most = std::max(most, t.population);
		least = std::min(least, t.population);
	}
	CHECK(most > 3000 && least < 300);
	for (const auto &[id, h] : w.Houses()) CHECK(!w.IsRiver(h.pos));
	std::string error;
	const auto loaded = UnpackWorld(PackWorld(w), error);
	REQUIRE(loaded != nullptr);
	CHECK(loaded->Hash() == w.Hash());
	for (int i = 0; i < 100; i++) {
		w.Tick();
		loaded->Tick();
	}
	CHECK(loaded->Hash() == w.Hash());
}

TEST(generation, SameTownsOnEveryComputer)
{
	/* Players of one game must get the same towns, with any compiler. Two draws in one expression are the usual mistake. */
	World w(11, GameMode::Company, {4, 4}, MapSettings{});
	w.FoundTowns(PlaceTowns(w));
	uint64_t hash = 0xCBF29CE484222325ull;
	auto add = [&hash](int64_t value) { hash = (hash ^ static_cast<uint64_t>(value)) * 0x100000001B3ull; };
	for (int month = 0; month < 7; month++) {
		if (month > 0) {
			for (int i = 0; i < 1200; i++) w.Tick();
		}
		if (month % 6 != 0) continue;
		for (const auto &[id, h] : w.Houses()) {
			for (int64_t value : {int64_t{id}, int64_t{h.type}, int64_t{h.stage}, int64_t{std::lround(h.pos.x * 1000)}, int64_t{std::lround(h.pos.z * 1000)}}) add(value);
		}
		for (const auto &[id, road] : w.Roads().Roads()) {
			add(id);
			add(std::lround(road.Length() * 1000));
		}
		/* Change the numbers only when the rules for towns or new maps change. */
		std::printf("    towns after %d months: %zu houses, fingerprint 0x%016llX\n", month, w.Houses().size(), static_cast<unsigned long long>(hash));
		CHECK(hash == (month == 0 ? 0x540786914A1FD3F9ull : 0x18F9FF840790C068ull));
	}
}
