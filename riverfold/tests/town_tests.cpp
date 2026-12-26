/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file town_tests.cpp Tests of roads and towns. */

#include "test.h"
#include "sim/save.h"
#include "sim/world.h"

#include <algorithm>
#include <chrono>
#include <map>
#include <optional>

using namespace rf;

static CommandResult Do(World &w, const Command &command, CompanyID company = FIRST_COMPANY)
{
	CommandResult result = w.Execute(command, company);
	if (!result.Succeeded()) std::printf("    refused: %s\n", result.error.c_str());
	return result;
}

static double Now() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

/** A point on the ground, at the height of a road. */
static ControlPoint OnGround(const World &w, Vec2 p) { return {p, w.Ground().HeightAt(p) + rules::ROAD_DEPTH}; }

/** World with one town, in the River Bend. */
static World TownWorld(GameMode mode = GameMode::Creative)
{
	static const World made = [] {
		World w(1, GameMode::Creative);
		w.FoundTown(PlaceTowns(w).at(0));
		return w;
	}();
	if (mode == GameMode::Creative) return made;
	World w(1, mode);
	w.FoundTown(PlaceTowns(w).at(0));
	return w;
}

/** Look for things that lie on top of each other, or numbers that do not add up. */
static void CheckTowns(const World &w)
{
	std::map<TownID, std::pair<uint32_t, uint32_t>> counted;
	for (const auto &[id, h] : w.Houses()) {
		const HouseSpec &spec = GetHouseSpec(h.type);
		counted[h.town].first++;
		if (h.IsFinished()) counted[h.town].second += spec.population;
		const double reach = Length(spec.half_size);
		const Vec2 box{reach + 10, reach + 10};
		CHECK(!w.IsRiver(h.pos));
		for (RoadID road_id : w.Roads().Near(h.pos - box, h.pos + box)) {
			const Road &road = *w.Roads().Get(road_id);
			for (double at = 0; at < road.Length(); at += 2) CHECK(DistanceToBox(road.At(at).pos.Flat(), h.pos, h.heading, spec.half_size) > 5);
		}
		for (HouseID other : w.HousesNear(h.pos - box, h.pos + box)) {
			if (other <= id) continue;
			const House &o = w.Houses().at(other);
			const Vec2 size = GetHouseSpec(o.type).half_size;
			for (int x : {-1, 0, 1}) {
				for (int z : {-1, 0, 1}) {
					const Vec2 corner = o.pos + FromHeading(o.heading) * (x * size.x) + LeftOf(FromHeading(o.heading)) * (z * size.z);
					CHECK(DistanceToBox(corner, h.pos, h.heading, spec.half_size) > 0);
				}
			}
		}
	}
	for (const auto &[id, t] : w.Towns()) {
		CHECK(counted[id].first == t.houses);
		CHECK(counted[id].second == t.population);
	}
	for (const auto &[id, node] : w.Roads().Nodes()) {
		CHECK(node.roads.size() <= rules::ROAD_MAX_ARMS);
		for (RoadID road_id : node.roads) {
			const Road &road = *w.Roads().Get(road_id);
			CHECK(road.start == id || road.end == id);
			const Vec3 pos = road.At(road.start == id ? 0 : road.Length()).pos;
			CHECK(Distance(pos.Flat(), node.pos) < 0.2);
			CHECK(std::abs(pos.y - node.height) < rules::ROAD_LEVEL + 0.1);
		}
	}
}

TEST(road, JunctionsAndUndo)
{
	World w(1);
	const uint64_t before = w.Hash();
	const Money money = w.Balance();
	const CommandResult first = Do(w, BuildRoad{{{OnGround(w, {1300, 1500}), OnGround(w, {1400, 1530}), OnGround(w, {1500, 1490})}}});
	REQUIRE(first.Succeeded());
	CHECK(first.cost > 0 && w.Balance() == money - first.cost);
	const uint64_t one = w.Hash();

	/* End in the middle of the first road. Its two halves keep exactly the same shape. */
	const Road whole = *w.Roads().Get(first.id);
	RoadDraft side{{OnGround(w, {1430, 1610}), OnGround(w, {1400, 1530})}};
	const RoadNetwork::Place place = w.Roads().Closest({1400, 1528}, 20);
	REQUIRE(place.road == first.id);
	side.end = {INVALID_ID, place.road, place.at};
	REQUIRE(Do(w, BuildRoad{side}).Succeeded());
	CHECK(w.Roads().Roads().size() == 3);
	CHECK(w.Roads().Nodes().size() == 4);
	for (double s = 0; s < whole.Length(); s += 5) CHECK(w.Roads().Closest(whole.At(s).pos.Flat(), 5).distance < 0.05);
	CheckTowns(w);

	/* Cross it at the same height: that makes a junction too. */
	const Vec2 at = whole.At(30).pos.Flat(), across = LeftOf(FromHeading(whole.At(30).heading));
	const CommandResult cross = Do(w, BuildRoad{{{OnGround(w, at - across * 50), OnGround(w, at + across * 50)}}});
	REQUIRE(cross.Succeeded());
	CHECK(w.Roads().Nodes().size() == 7);
	CheckTowns(w);

	auto loaded_error = std::string();
	const auto loaded = UnpackWorld(PackWorld(w), loaded_error);
	REQUIRE(loaded != nullptr);
	CHECK(loaded->Hash() == w.Hash());

	const uint64_t all = w.Hash();
	CHECK(w.Undo());
	CHECK(w.Undo());
	CHECK(w.Balance() == money - first.cost);
	CHECK(w.Redo());
	CHECK(w.Redo());
	CHECK(w.Balance() < money - first.cost);
	(void)all;
	(void)one;
	CHECK(w.Undo() && w.Undo() && w.Undo());
	CHECK(w.Balance() == money);
	CHECK(w.Roads().Roads().empty() && w.Roads().Nodes().empty());
	CHECK(w.Ground().Changes().empty());
	(void)before;
}

TEST(road, Problems)
{
	World w(1);
	auto first_issue = [&](const RoadDraft &draft) {
		const RoadPlan plan = PlanRoad(w, draft);
		for (const Issue &i : plan.issues) std::printf("    %s %s\n", i.message.c_str(), i.fix.c_str());
		return plan.issues.empty() ? std::optional<IssueType>() : plan.issues.front().type;
	};
	CHECK(first_issue({{OnGround(w, {1300, 1500}), OnGround(w, {1303, 1500})}}) == IssueType::TooShort);
	CHECK(first_issue({{OnGround(w, {1300, 1500}), {{1360, 1500}, w.Ground().HeightAt({1360, 1500}) + 12}}}) == IssueType::Grade);
	CHECK(first_issue({{OnGround(w, {1300, 1500}), OnGround(w, {-60, 1500})}}) == IssueType::OutsideMap);
	CHECK(first_issue({{OnGround(w, {1300, 1500}), OnGround(w, {1310, 1500}), OnGround(w, {1302, 1506})}}) == IssueType::Radius);
	/* Through the houses of Mill Lane. */
	const Vec2 lane = w.Buildings()[std::find_if(w.Buildings().begin(), w.Buildings().end(), [](const Building &b) { return b.place == "Mill Lane"; }) - w.Buildings().begin()].pos;
	CHECK(first_issue({{OnGround(w, lane + Vec2{-40, 4}), OnGround(w, lane + Vec2{40, 4})}}) == IssueType::Building);
	const CommandResult road = Do(w, BuildRoad{{{OnGround(w, {1300, 1500}), OnGround(w, {1500, 1490})}}});
	REQUIRE(road.Succeeded());
	CHECK(first_issue({{OnGround(w, {1300, 1506}), OnGround(w, {1500, 1497})}}).has_value());
	RoadDraft sharp{{OnGround(w, {1300, 1500}), OnGround(w, {1400, 1510})}};
	sharp.start.node = w.Roads().Get(road.id)->start;
	CHECK(first_issue(sharp).has_value());
}

TEST(road, CrossesTheRailway)
{
	World w(1);
	const CommandResult track = Do(w, BuildTrack{{{{{370, 1440}, 27}, {{640, 1440}, 25, 160}, {{790, 1320}, 20}}}});
	REQUIRE(track.Succeeded());
	/* The road starts lower than the track, and climbs to meet it. */
	RoadDraft draft{{OnGround(w, {480, 1340}), OnGround(w, {480, 1540})}};
	const RoadPlan plan = PlanRoad(w, draft);
	for (const Issue &i : plan.issues) std::printf("    %s %s\n", i.message.c_str(), i.fix.c_str());
	REQUIRE(plan.meets.size() == 1 && plan.meets[0].track);
	const CommandResult road = Do(w, BuildRoad{draft});
	REQUIRE(road.Succeeded());
	REQUIRE(w.Roads().Crossings().size() == 1);
	const LevelCrossing c = w.Roads().Crossings()[0];
	CHECK_NEAR(w.Roads().Get(c.road)->At(c.road_at).pos.y, w.GetSection(c.section)->alignment.AtStation(c.section_at).pos.y, 0.05);
	std::string error;
	const auto loaded = UnpackWorld(PackWorld(w), error);
	REQUIRE(loaded != nullptr);
	CHECK(loaded->Roads().Crossings() == w.Roads().Crossings());
	CHECK(loaded->Hash() == w.Hash());

	/* The crossing goes away with the track. */
	CHECK(Do(w, DemolishTrack{track.id}).Succeeded());
	CHECK(w.Roads().Crossings().empty());
	CHECK(w.Undo());
	CHECK(w.Roads().Crossings().size() == 1);

	/* High above, it is a bridge instead. */
	World high(1);
	REQUIRE(Do(high, BuildTrack{{{{{370, 1440}, 27}, {{640, 1440}, 25, 160}, {{790, 1320}, 20}}}}).Succeeded());
	const RoadPlan over = PlanRoad(high, {{OnGround(high, {480, 1220}), {{480, 1400}, 35}, {{480, 1480}, 35}, OnGround(high, {480, 1660})}});
	for (const Issue &i : over.issues) std::printf("    %s %s\n", i.message.c_str(), i.fix.c_str());
	CHECK(over.meets.empty());
	CHECK(over.CanBuild() && StructureAt(over.shape->spans, 220) == StructureType::Bridge);
}

TEST(road, TracksRespectTowns)
{
	World w(1);
	const CommandResult road = Do(w, BuildRoad{{{OnGround(w, {480, 1340}), OnGround(w, {480, 1540})}}});
	REQUIRE(road.Succeeded());
	const double height = w.Roads().Get(road.id)->At(100).pos.y;
	auto plan = [&](double y) { return PlanTrack(w, {{{{400, 1440}, y}, {{560, 1440}, y}}}); };
	CHECK(plan(height).CanBuild());
	const TrackPlan wrong = plan(height + 2);
	REQUIRE(!wrong.issues.empty());
	std::printf("    %s %s\n", wrong.issues[0].message.c_str(), wrong.issues[0].fix.c_str());
	CHECK(Do(w, BuildTrack{plan(height).draft}).Succeeded());
	CHECK(w.Roads().Crossings().size() == 1);

	World town = TownWorld();
	const House &h = town.Houses().begin()->second;
	const TrackPlan through = PlanTrack(town, {{{h.pos - Vec2{60, 0}, h.height}, {h.pos + Vec2{60, 0}, h.height}}});
	CHECK(std::any_of(through.issues.begin(), through.issues.end(), [](const Issue &i) { return i.type == IssueType::Building; }));
}

TEST(town, GrowsFromTheMiddle)
{
	World w(1, GameMode::Creative, {8, 8});
	for (const TownSeed &seed : PlaceTowns(w)) {
		const double begin = Now();
		const TownID id = w.FoundTown(seed);
		CHECK(id != INVALID_ID);
		if (id == INVALID_ID) continue;
		const Town &t = w.Towns().at(id);
		std::printf("    %s, size %d: %u houses, %u people, %.0f ms\n", t.name.c_str(), seed.size, t.houses, t.population, Now() - begin);
		CHECK(t.houses >= 10 && t.population >= 100);
	}
	CheckTowns(w);
}

TEST(town, SameOnEveryComputer)
{
	World a = TownWorld(), b = TownWorld();
	const TownID town = a.Towns().begin()->first;
	for (World *w : {&a, &b}) CHECK(Do(*w, DoTownAction{town, TownAction::FundBuildings}).Succeeded());
	std::string error;
	for (int round = 0; round < 6; round++) {
		for (int i = 0; i < 2000; i++) {
			a.Tick();
			b.Tick();
		}
		CHECK(a.Hash() == b.Hash());
		/* Going on from a save is the same too. */
		auto loaded = UnpackWorld(PackWorld(b), error);
		REQUIRE(loaded != nullptr);
		CHECK(loaded->Hash() == b.Hash());
		b = std::move(*loaded);
	}
	CheckTowns(a);
	const Town &t = a.Towns().at(town);
	std::printf("    %u houses, %u people, year %u\n", t.houses, t.population, a.Year());
}

TEST(town, OpinionsAndActions)
{
	World w = TownWorld(GameMode::Company);
	const TownID id = w.Towns().begin()->first;
	auto town = [&]() -> const Town & { return w.Towns().at(id); };
	CHECK(town().Rating(1) == rating::INITIAL);

	/* Demolishing costs money and goodwill, and undo gives both back. */
	const Money money = w.Balance();
	const HouseID house = w.Houses().begin()->first;
	const uint32_t houses = town().houses;
	const CommandResult gone = Do(w, DemolishHouse{house});
	CHECK(gone.cost > 0 && town().houses == houses - 1 && town().Rating(1) < rating::INITIAL);
	CHECK(w.Undo());
	CHECK(w.Balance() == money && town().houses == houses && town().Rating(1) == rating::INITIAL);
	int refused = 0;
	for (int i = 0; i < 20 && refused == 0; i++) refused += !w.Execute(DemolishHouse{w.Houses().begin()->first}).Succeeded();
	CHECK(refused == 1);
	CHECK(town().Rating(1) >= 0);

	World rich = TownWorld();
	for (TownAction a : {TownAction::Statue, TownAction::RoadWorks, TownAction::ExclusiveRights, TownAction::FundBuildings, TownAction::Bribe}) {
		std::printf("    %s: %lld pounds\n", TownActionName(a), static_cast<long long>(TownActionPrice(a)));
		CHECK(Do(rich, DoTownAction{id, a}).Succeeded());
	}
	CHECK(!rich.Execute(DoTownAction{id, TownAction::Statue}).Succeeded());
	CHECK(!rich.Execute(DoTownAction{id, TownAction::ExclusiveRights}).Succeeded());
	CheckTowns(rich);
	const size_t before = rich.Houses().size() + rich.Roads().Roads().size();
	for (int i = 0; i < 4 * static_cast<int>(scale::MONTH); i++) rich.Tick();
	CHECK(rich.Houses().size() + rich.Roads().Roads().size() > before);
	CHECK(rich.Towns().at(id).fund_months == 0);
	CheckTowns(rich);
}

TEST(town, ManyTownsOnABigMap)
{
	double begin = Now();
	World w(3, GameMode::Creative, {32, 32});
	std::vector<TownSeed> seeds;
	uint32_t dice = 1;
	for (int i = 0; i < 1500; i++) {
		dice = dice * 1664525u + 1013904223u;
		const double x = 300 + (dice >> 8) % 32000;
		dice = dice * 1664525u + 1013904223u;
		const double z = 300 + (dice >> 8) % 32000;
		seeds.push_back({"Town " + std::to_string(i), {x, z}, 8 + static_cast<int>(dice >> 28), i % 4 == 0});
	}
	w.FoundTowns(seeds);
	std::printf("    %zu towns with %zu houses and %zu roads in %.0f ms\n", w.Towns().size(), w.Houses().size(), w.Roads().Roads().size(), Now() - begin);
	begin = Now();
	for (int i = 0; i < 2400; i++) w.Tick();
	std::printf("    %.3f ms for each step\n", (Now() - begin) / 2400);
	begin = Now();
	const std::vector<uint8_t> save = PackWorld(w);
	std::string error;
	const auto loaded = UnpackWorld(save, error);
	std::printf("    save of %.1f MB, written and read in %.0f ms\n", static_cast<double>(save.size()) / 1e6, Now() - begin);
	REQUIRE(loaded != nullptr);
	CHECK(loaded->Hash() == w.Hash());
}

TEST(town, SettingsNamesAndCreativeTools)
{
	World w(1, GameMode::Creative);
	std::vector<TownSeed> seeds = PlaceTowns(w);
	REQUIRE(!seeds.empty());
	const TownID first = w.FoundTown(seeds[0]);
	seeds.push_back(seeds[0]);
	seeds[1].name = "Farfield";
	TownID second = INVALID_ID;
	for (int i = 0; i < 100 && second == INVALID_ID; i++) {
		seeds[1].centre = {300 + i % 10 * w.Ground().SizeX() / 11, 300 + i / 10 * w.Ground().SizeZ() / 11};
		const CommandResult result = w.Execute(BuildTown{seeds[1]});
		if (result.Succeeded()) second = result.id;
	}
	REQUIRE(first != INVALID_ID && second != INVALID_ID);
	CHECK(Do(w, RenameTown{first, "Newbridge"}).Succeeded());
	CHECK(w.Towns().at(first).name == "Newbridge");
	CHECK(!w.Execute(RenameTown{second, "Newbridge"}).Succeeded());
	CHECK(!w.Execute(RenameTown{second, ""}).Succeeded());

	/* More houses at once. */
	const uint32_t houses = w.Towns().at(first).houses, people = w.Towns().at(first).population;
	CHECK(Do(w, ExpandTown{first}).Succeeded());
	std::printf("    %u houses became %u, %u people became %u\n", houses, w.Towns().at(first).houses, people, w.Towns().at(first).population);
	CHECK(w.Towns().at(first).houses > houses);
	CheckTowns(w);

	/* A house in the field that stays. */
	CommandResult house{"No place for a house."};
	const Vec2 centre = w.Towns().at(first).centre;
	for (int i = 0; i < 400 && !house.Succeeded(); i++) house = w.Execute(PlaceHouse{3, centre + Vec2{200.0 + i % 20 * 15, 100.0 + i / 20 * 15}, true});
	if (!house.Succeeded()) std::printf("    %s\n", house.error.c_str());
	REQUIRE(house.Succeeded());
	CHECK(w.Houses().at(house.id).keep && w.Houses().at(house.id).IsFinished());
	CHECK(!w.Execute(PlaceHouse{3, w.Houses().at(house.id).pos}).Succeeded());
	CheckTowns(w);

	/* Another house in its place, and many at once. */
	const Vec2 place = w.Houses().at(house.id).pos;
	const uint32_t before_houses = w.Towns().at(first).houses;
	const CommandResult other = w.Execute(PlaceHouse{4, place, true, true});
	if (!other.Succeeded()) std::printf("    %s\n", other.error.c_str());
	CHECK(other.Succeeded() ? w.Houses().at(other.id).type == 4 && !w.Houses().contains(house.id) : w.Houses().contains(house.id));
	CHECK(w.Towns().at(first).houses == before_houses);
	if (other.Succeeded()) house = other;
	uint8_t small = 0;
	while (std::max(GetHouseSpec(small).half_size.x, GetHouseSpec(small).half_size.z) > 8 || GetHouseSpec(small).special != HouseSpec::Special::None) small++;
	const size_t all = w.Houses().size();
	CHECK(Do(w, PlaceHouses{small, centre + Vec2{200, 100}, centre + Vec2{400, 300}}).Succeeded());
	std::printf("    %zu houses at once\n", w.Houses().size() - all);
	CHECK(w.Houses().size() > all + 5);
	/* What fails changes nothing. */
	const uint64_t hash = w.Hash();
	CHECK(!w.Execute(PlaceHouses{small, centre, centre + Vec2{2000, 2000}}).Succeeded());
	CHECK(!w.Execute(PlaceHouse{255, place, false, true}).Succeeded());
	CHECK(w.Hash() == hash);
	CheckTowns(w);

	/* Without streets of their own, towns only fill the ones they have. */
	CHECK(Do(w, ChangeSetting{SettingID::TownStreets, 0}).Succeeded());
	const size_t streets = w.Roads().Roads().size();
	for (int i = 0; i < 3 * static_cast<int>(scale::MONTH); i++) w.Tick();
	CHECK(w.Roads().Roads().size() == streets);
	CHECK(w.Houses().contains(house.id));

	std::string error;
	const auto loaded = UnpackWorld(PackWorld(w), error);
	REQUIRE(loaded != nullptr);
	CHECK(loaded->Hash() == w.Hash());
	CHECK(loaded->Houses().at(house.id).keep);

	/* A town goes with all it has. */
	CHECK(Do(w, DeleteTown{first}).Succeeded());
	CHECK(!w.Towns().contains(first));
	CHECK(std::none_of(w.Houses().begin(), w.Houses().end(), [&](const auto &h) { return h.second.town == first; }));
	CHECK(std::none_of(w.Roads().Roads().begin(), w.Roads().Roads().end(), [&](const auto &r) { return r.second.town == first; }));
	CheckTowns(w);
	for (int i = 0; i < 2000; i++) w.Tick();
	CheckTowns(w);

	/* What the settings forbid to companies. */
	World c(1, GameMode::Company);
	const TownID town = c.FoundTown(PlaceTowns(c).at(0));
	CHECK(!c.Execute(ExpandTown{town}).Succeeded());
	CHECK(!c.Execute(DeleteTown{town}).Succeeded());
	CHECK(!c.Execute(PlaceHouse{3, centre}).Succeeded());
	CHECK(!c.Execute(BuildTown{seeds[1]}).Succeeded());
	CHECK(Do(c, ChangeSetting{SettingID::Bribes, 0}).Succeeded());
	CHECK(!c.Execute(DoTownAction{town, TownAction::Bribe}).Succeeded());
	/* No growth at all, unless somebody pays. */
	CHECK(Do(c, ChangeSetting{SettingID::TownGrowth, 0}).Succeeded());
	for (int i = 0; i < 2 * static_cast<int>(scale::MONTH); i++) c.Tick();
	const uint32_t before = c.Towns().at(town).houses;
	for (int i = 0; i < 6 * static_cast<int>(scale::MONTH); i++) c.Tick();
	CHECK(c.Towns().at(town).houses <= before);
}

TEST(town, PlantTrees)
{
	World w(1, GameMode::Company);
	const TownID town = w.FoundTown(PlaceTowns(w).at(0));
	REQUIRE(town != INVALID_ID);
	const Vec2 centre = w.Towns().at(town).centre;
	/* A council that thinks well of a company cares little for trees, so annoy it first. */
	while (w.Towns().at(town).Rating(1) > 0) {
		HouseID next = INVALID_ID;
		for (const auto &[id, house] : w.Houses()) {
			if (GetHouseSpec(house.type).rating_loss > 0 && GetHouseSpec(house.type).rating_loss <= w.Towns().at(town).Rating(1)) next = id;
		}
		if (next == INVALID_ID || !w.Execute(DemolishHouse{next}).Succeeded()) break;
	}
	const int before = w.Towns().at(town).Rating(1);
	REQUIRE(before < rating::TREE_MAXIMUM);
	const Money money = w.Balance(1);
	const PlantTrees order{centre + Vec2{-200, -200}, centre + Vec2{200, 200}};
	const CommandResult first = Do(w, order);
	REQUIRE(first.Succeeded());
	const size_t count = w.PlantedTrees().size();
	std::printf("    %zu trees for %lld pounds, the council went from %d to %d\n", count, static_cast<long long>(first.cost), before, w.Towns().at(town).Rating(1));
	CHECK(count > 100 && w.Balance(1) == money - first.cost);
	CHECK(w.Towns().at(town).Rating(1) > before && w.Towns().at(town).Rating(1) <= rating::TREE_MAXIMUM);
	CHECK(!w.Execute(PlantTrees{{0, 0}, {5000, 5000}}).Succeeded());
	/* Not more than four on a square. */
	for (int i = 0; i < 6; i++) w.Execute(order);
	std::map<std::pair<int, int>, int> squares;
	for (const auto &[id, p] : w.PlantedTrees()) squares[{static_cast<int>(p.tree.pos.x / 16), static_cast<int>(p.tree.pos.z / 16)}]++;
	CHECK(std::all_of(squares.begin(), squares.end(), [](const auto &s) { return s.second <= 4; }));

	for (int i = 0; i < 3 * static_cast<int>(scale::MONTH); i++) w.Tick();
	CHECK(w.PlantedTrees().begin()->second.age == 3);
	std::string error;
	const auto loaded = UnpackWorld(PackWorld(w), error);
	REQUIRE(loaded != nullptr);
	CHECK(loaded->Hash() == w.Hash());
	const Terrain &ground = w.Ground();
	size_t seen = 0;
	const GroundView view = w.ViewGround(0, 0, ground.ChunksX() - 1, ground.ChunksZ() - 1);
	const int bx = static_cast<int>(centre.x / 128), bz = static_cast<int>(centre.z / 128);
	w.ForTreesIn(static_cast<uint32_t>(bz * ground.BlocksX() + bx), [&](TreeID, const Tree &) { seen++; });
	CHECK(view.TreesIn(bx, bz).size() == seen);
}

TEST(town, RoadWorksCloseStreets)
{
	World w(1, GameMode::Creative);
	const TownID town = w.FoundTown(PlaceTowns(w).at(0));
	REQUIRE(town != INVALID_ID);
	CHECK(Do(w, DoTownAction{town, TownAction::RoadWorks}).Succeeded());
	size_t most = 0;
	bool saved = false;
	for (int i = 0; i < 7 * static_cast<int>(scale::MONTH); i++) {
		w.Tick();
		most = std::max(most, w.RoadWorks().size());
		if (w.RoadWorks().empty() || saved) continue;
		saved = true;
		CHECK(!w.Execute(DemolishRoad{w.RoadWorks().begin()->first}).Succeeded());
		std::string error;
		const auto loaded = UnpackWorld(PackWorld(w), error);
		REQUIRE(loaded != nullptr);
		CHECK(loaded->Hash() == w.Hash() && loaded->RoadWorks() == w.RoadWorks());
	}
	std::printf("    up to %zu of %zu streets closed\n", most, w.Roads().Roads().size());
	CHECK(most > 0);
	for (int i = 0; i < 2 * static_cast<int>(scale::MONTH); i++) w.Tick();
	CHECK(w.RoadWorks().empty());
	CheckTowns(w);
}

TEST(town, WoodsGrow)
{
	World w(1, GameMode::Creative);
	const Vec2 middle{w.Ground().SizeX() / 2, w.Ground().SizeZ() / 2};
	CommandResult planted{"no"};
	Vec2 at;
	for (int i = 0; i < 100 && (!planted.Succeeded() || w.PlantedTrees().size() < 30); i++) {
		at = middle + Vec2{i % 10 * 200.0 - 1000, i / 10 * 200.0 - 1000};
		planted = w.Execute(PlantTrees{at, at + Vec2{96, 96}});
	}
	auto standing = [&]() { return std::count_if(w.PlantedTrees().begin(), w.PlantedTrees().end(), [&](const auto &p) { return w.IsStanding(p.first); }); };
	const auto before = standing();
	for (int i = 0; i < 5 * static_cast<int>(rules::YEAR); i++) w.Tick();
	std::printf("    %td trees became %td in five years\n", static_cast<std::ptrdiff_t>(before), static_cast<std::ptrdiff_t>(standing()));
	CHECK(standing() > before);
	std::string error;
	const auto loaded = UnpackWorld(PackWorld(w), error);
	REQUIRE(loaded != nullptr);
	CHECK(loaded->Hash() == w.Hash());
}

TEST(town, HousesOnSlopesTouchTheGround)
{
	MapSettings settings;
	settings.terrain = TerrainType::Mountainous;
	World w(1, GameMode::Creative, {4, 4}, settings);
	w.FoundTowns(PlaceTowns(w));
	size_t open = 0, hanging = 0;
	for (const auto &[id, h] : w.Houses()) {
		const Vec2 half = GetHouseSpec(h.type).half_size, along = FromHeading(h.heading), across = LeftOf(along);
		double gap = 0;
		for (int i = -8; i <= 8; i++) {
			for (int side : {-1, 1}) {
				gap = std::max(gap, h.height - w.Ground().HeightAt(h.pos + along * (half.x * i / 8) + across * (half.z * side)));
				gap = std::max(gap, h.height - w.Ground().HeightAt(h.pos + along * (half.x * side) + across * (half.z * i / 8)));
			}
		}
		open += gap > 0.15;
		hanging += gap > 0.8;
	}
	std::printf("    %zu of %zu houses have more than 15 cm of air below a wall\n", open, w.Houses().size());
	REQUIRE(w.Houses().size() > 100);
	CHECK(open * 20 < w.Houses().size());
	CHECK(hanging == 0);
}
