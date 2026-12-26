/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file ship_tests.cpp Tests of ships, docks and canals. */

#include "test.h"
#include "sim/save.h"
#include "sim/world.h"

#include <chrono>
#include <functional>
#include <queue>

using namespace rf;

static CommandResult Do(World &w, const Command &command, CompanyID company = FIRST_COMPANY)
{
	CommandResult result = w.Execute(command, company);
	if (!result.Succeeded()) std::printf("    refused: %s\n", result.error.c_str());
	return result;
}

static const Ship &Get(const World &w, TrainID id) { return w.Ships().at(id); }

static void CheckSave(const World &w)
{
	std::string error;
	auto loaded = UnpackWorld(PackWorld(w), error);
	REQUIRE(loaded != nullptr);
	CHECK(loaded->Hash() == w.Hash());
	World go_on = w;
	for (int i = 0; i < 500; i++) {
		go_on.Tick();
		loaded->Tick();
	}
	CHECK(loaded->Hash() == go_on.Hash());
}

/** A new map with much sea. */
static World SeaWorld(uint32_t seed, int km = 4)
{
	MapSettings s;
	s.sea = SeaLevel::High;
	World w(seed, GameMode::Creative, {km, km}, s);
	w.FoundTowns(PlaceTowns(w));
	w.Execute(ChangeSetting{SettingID::Breakdowns, 0}, FIRST_COMPANY);
	return w;
}

/** Build a dock, depot or buoy as close as possible to a place. */
static FacilityID BuildNear(World &w, FacilityKind kind, Vec2 pos, double reach = 800)
{
	for (double r = 0; r <= reach; r += 32) {
		const int steps = std::max(1, static_cast<int>(2 * PI * r / 32));
		for (int i = 0; i < steps; i++) {
			FacilityDraft draft;
			draft.kind = kind;
			draft.pos = pos + FromHeading(2 * PI * i / steps) * r;
			if (!w.Ground().Contains(draft.pos) || !PlanFacility(w, draft, FIRST_COMPANY).error.empty()) continue;
			return Do(w, BuildFacility{draft}).id;
		}
	}
	return INVALID_ID;
}

/** All parts of the way lie in water, and falls are only in locks. */
static void CheckWay(const World &w, const WaterPlace &from, const WaterPath &path)
{
	WaterPlace last = from;
	int dry = 0, falls = 0;
	for (const WaterPlace &p : path.points) {
		const double length = Distance(last.pos, p.pos);
		for (double d = 0; d < length; d += 2) {
			const double height = w.WaterHeight(last.pos + (p.pos - last.pos) * (d / length));
			if (std::isnan(height)) dry++;
		}
		if (length > 0.01 && std::abs(p.level - last.level) > rules::WATER_STEP + 0.05 * length) falls++;
		last = p;
	}
	CHECK(dry == 0);
	CHECK(falls == 0);
}

/** Length of the shortest way over the squares, found by looking everywhere. */
static double ShortestWay(const World &w, Vec2 from, Vec2 to)
{
	const int side = static_cast<int>(w.Ground().SamplesX() * Terrain::SPACING / rules::WATER_CELL);
	const int goal = WaterMap::CellOf(to.z) * side + WaterMap::CellOf(to.x), start = WaterMap::CellOf(from.z) * side + WaterMap::CellOf(from.x);
	std::vector<double> best(static_cast<size_t>(side) * side, 1e18);
	std::priority_queue<std::pair<double, int>, std::vector<std::pair<double, int>>, std::greater<>> open;
	open.emplace(best[start] = 0, start);
	while (!open.empty()) {
		const auto [cost, cell] = open.top();
		open.pop();
		if (cell == goal) return cost;
		if (cost > best[cell]) continue;
		const int x = cell % side, z = cell / side;
		auto level = [&](int cx, int cz) { return cx < 0 || cz < 0 || cx >= side || cz >= side ? std::nullopt : w.Water().LevelOf(w, cx, cz); };
		auto open_to = [&](int cx, int cz) { const auto l = level(cx, cz); return l && std::abs(*l - *level(x, z)) <= rules::WATER_STEP; };
		for (int dz = -1; dz <= 1; dz++) {
			for (int dx = -1; dx <= 1; dx++) {
				if ((dx == 0 && dz == 0) || !open_to(x + dx, z + dz) || !open_to(x + dx, z) || !open_to(x, z + dz)) continue;
				const double next = cost + rules::WATER_CELL * std::sqrt(static_cast<double>(dx * dx + dz * dz));
				const int c = (z + dz) * side + x + dx;
				if (next < best[c]) open.emplace(best[c] = next, c);
			}
		}
	}
	return -1;
}

TEST(ship, FindsWaysOverWater)
{
	for (uint32_t seed : {1u, 2u, 3u}) {
		const World w = SeaWorld(seed, 8);
		std::vector<WaterPlace> places;
		for (double z = 400; z < 8000; z += 1200) {
			for (double x = 400; x < 8000; x += 1200) {
				if (auto p = w.Water().Nearest(w, {x, z}, 200)) places.push_back(*p);
			}
		}
		REQUIRE(places.size() > 4);
		int found = 0;
		double longest = 0, slowest = 0, total = 0;
		double detour = 0;
		const auto begin = std::chrono::steady_clock::now();
		for (size_t i = 1; i < places.size(); i++) {
			const auto start = std::chrono::steady_clock::now();
			const WaterPath path = w.FindWaterPath(places[0], {places[i]});
			slowest = std::max(slowest, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
			if (i % 4 == 0 && seed == 3) {
				const double shortest = ShortestWay(w, places[0].pos, places[i].pos);
				CHECK((shortest >= 0) == path.found);
				if (path.found) detour = std::max(detour, path.length / shortest);
			}
			if (!path.found) continue;
			found++;
			longest = std::max(longest, path.length);
			CHECK(Distance(path.points.back().pos, places[i].pos) < 0.01);
			CHECK(path.length >= Distance(places[0].pos, places[i].pos) - 0.01);
			CheckWay(w, places[0], path);
			const WaterPath back = w.FindWaterPath(places[i], {places[0]});
			CHECK(back.found && std::abs(back.length - path.length) < 0.15 * path.length + 50);
		}
		CHECK(detour < 1.15);
		std::printf("    longest detour %.2f\n", detour);
		total = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count();
		std::printf("    map %u: %d of %zu places, longest %.0f m, slowest %.1f ms, all %.0f ms\n", seed, found, places.size() - 1, longest, slowest, total);
	}
}

static ControlPoint OnGround(const World &w, Vec2 p) { return {p, w.Ground().HeightAt(p) + rules::ROAD_DEPTH}; }

static FacilityID BuildAt(World &w, FacilityKind kind, Vec2 pos)
{
	FacilityDraft draft;
	draft.kind = kind;
	draft.pos = pos;
	return Do(w, BuildFacility{draft}).id;
}

static const WaterPlace &Berth(const World &w, FacilityID id) { return w.Facilities().at(id).berth; }

/** Two docks at towns, a good way apart, and a depot. */
struct Ferryway {
	FacilityID first = INVALID_ID, second = INVALID_ID, depot = INVALID_ID;
	double length = 0;
};

static Ferryway BuildFerryway(World &w)
{
	Ferryway c;
	std::vector<FacilityID> docks;
	for (const auto &[id, town] : w.Towns()) {
		const FacilityID dock = BuildNear(w, FacilityKind::Dock, town.centre, town.Radius() + 50);
		if (dock != INVALID_ID) docks.push_back(dock);
	}
	for (size_t i = 0; i < docks.size() && c.first == INVALID_ID; i++) {
		for (size_t j = i + 1; j < docks.size() && c.first == INVALID_ID; j++) {
			const WaterPath path = w.FindWaterPath(Berth(w, docks[i]), {Berth(w, docks[j])});
			if (path.found && path.length > 1000 && path.length < 2500) c = {docks[i], docks[j], INVALID_ID, path.length};
		}
	}
	CHECK(c.first != INVALID_ID);
	if (c.first == INVALID_ID) return c;
	c.depot = BuildNear(w, FacilityKind::ShipDepot, Berth(w, c.first).pos);
	std::printf("    %s to %s: %.0f m over water, %.0f m in a straight line\n", w.Facilities().at(c.first).name.c_str(), w.Facilities().at(c.second).name.c_str(), c.length, Distance(Berth(w, c.first).pos, Berth(w, c.second).pos));
	return c;
}

/** Let time pass. The ship must stay in water. */
static void Sail(World &w, TrainID id, int steps, const std::function<bool()> &until = [] { return false; })
{
	int dry = 0;
	double fastest = 0;
	for (int i = 0; i < steps && !until(); i++) {
		const Vec2 before = Get(w, id).place.pos;
		w.Tick();
		fastest = std::max(fastest, Distance(before, Get(w, id).place.pos) * TICKS_PER_SECOND);
		if (std::isnan(w.WaterHeight(Get(w, id).place.pos))) dry++;
	}
	CHECK(dry == 0);
	CHECK(fastest <= Get(w, id).Spec().top_speed / 3.6 + 0.01);
}

TEST(ship, FerriesEarnMoney)
{
	World w = SeaWorld(2, 8);
	const Ferryway c = BuildFerryway(w);
	REQUIRE(c.depot != INVALID_ID);
	const TrainID ferry = Do(w, BuyShip{c.depot, VehicleKind::PuffinFerry}).id;
	REQUIRE(ferry != INVALID_ID);
	CHECK(!w.Execute(SetTrainRunning{ferry, true}, FIRST_COMPANY).Succeeded() || !Get(w, ferry).HasGoals());
	REQUIRE(Do(w, SetOrders{ferry, {Order{c.first}, Order{c.second}}}).Succeeded());
	REQUIRE(Do(w, SetTrainRunning{ferry, true}).Succeeded());
	CHECK(!w.Execute(DemolishFacility{c.depot}, FIRST_COMPANY).Succeeded());
	Sail(w, ferry, 20000);
	std::printf("    %u trips, income %lld\n", Get(w, ferry).trips, static_cast<long long>(Get(w, ferry).income));
	CHECK(Get(w, ferry).trips > 1);
	CHECK(Get(w, ferry).income > 0);
	CheckSave(w);

	/* By a buoy, which another company can use too. */
	const WaterPath path = w.FindWaterPath(Berth(w, c.first), {Berth(w, c.second)});
	Vec2 middle = path.points.back().pos;
	double sailed = 0;
	Vec2 last = Berth(w, c.first).pos;
	for (const WaterPlace &p : path.points) {
		sailed += Distance(last, p.pos);
		last = p.pos;
		if (sailed < path.length / 2) continue;
		middle = p.pos;
		break;
	}
	const FacilityID buoy = BuildNear(w, FacilityKind::Buoy, middle);
	REQUIRE(buoy != INVALID_ID);
	CHECK(w.Facilities().at(buoy).owner == 0);
	REQUIRE(Do(w, SetOrders{ferry, {Order{c.first}, Order{buoy}, Order{c.second}, Order{buoy}}}).Succeeded());
	const uint32_t trips = Get(w, ferry).trips;
	double nearest = 1e9;
	Sail(w, ferry, 20000, [&] {
		nearest = std::min(nearest, Distance(Get(w, ferry).place.pos, Berth(w, buoy).pos));
		return Get(w, ferry).trips >= trips + 3;
	});
	CHECK(Get(w, ferry).trips >= trips + 3);
	CHECK(nearest <= rules::BUOY_REACH);

	/* To the depot, another cargo, and sold. */
	REQUIRE(Do(w, SendToDepot{ferry}).Succeeded());
	Sail(w, ferry, 20000, [&] { return Get(w, ferry).InDepot(); });
	CHECK(Get(w, ferry).InDepot() && !Get(w, ferry).running);
	CHECK(!w.Execute(RefitShip{ferry, CargoType::Coal}, FIRST_COMPANY).Succeeded());
	const TrainID freighter = Do(w, BuyShip{c.depot, VehicleKind::GullFreighter, CargoType::Goods}).id;
	REQUIRE(freighter != INVALID_ID);
	CHECK(Do(w, RefitShip{freighter, CargoType::Coal}).Succeeded());
	CHECK(Get(w, freighter).vehicles[0].cargo_type == CargoType::Coal);
	CHECK(!w.Execute(RefitShip{freighter, CargoType::Oil}, FIRST_COMPANY).Succeeded());
	CHECK(Do(w, RefitVehicles{freighter, CargoType::Goods}).Succeeded() && Get(w, freighter).vehicles[0].cargo_type == CargoType::Goods);
	/* An order can do it too, in the depot. */
	Order refit{c.depot};
	refit.kind = OrderKind::Depot;
	refit.refit = CargoType::Wood;
	REQUIRE(Do(w, SetOrders{freighter, {Order{c.first}, refit}}).Succeeded());
	Order oil = refit;
	oil.refit = CargoType::Oil;
	CHECK(!w.Execute(SetOrders{freighter, {Order{c.first}, oil}}, FIRST_COMPANY).Succeeded());
	CheckSave(w);
	REQUIRE(Do(w, SetTrainRunning{freighter, true}).Succeeded());
	Sail(w, freighter, 20000, [&] { return Get(w, freighter).vehicles[0].cargo_type == CargoType::Wood; });
	CHECK(Get(w, freighter).vehicles[0].cargo_type == CargoType::Wood);
	REQUIRE(Get(w, freighter).InDepot() && Do(w, SetTrainRunning{freighter, false}).Succeeded());
	CHECK(Do(w, SellTrain{ferry}).Succeeded() && Do(w, SellTrain{freighter}).Succeeded());
	CHECK(w.Ships().empty());
	for (FacilityID id : {c.first, c.second, c.depot}) CHECK(Do(w, DemolishFacility{id}).Succeeded());
	CHECK(Do(w, DemolishFacility{buoy}).Succeeded());
}

TEST(ship, BringsOilFromTheSea)
{
	World w = SeaWorld(2, 8);
	Do(w, ChangeSetting{SettingID::RawIndustries, static_cast<int64_t>(RawIndustryFunding::Fund)});
	/* No oil rig stands on a new map, because they come in 1960. Look for a refinery at the sea, and build a rig off its coast. */
	const Industry *refinery = nullptr;
	FacilityID at_rig = INVALID_ID, at_refinery = INVALID_ID;
	for (size_t n = 0; n < w.Industries().size() && at_rig == INVALID_ID; n++) {
		if (w.Industries()[n].kind != IndustryKind::OilRefinery) continue;
		const Vec2 pos = w.Industries()[n].pos;
		at_refinery = BuildNear(w, FacilityKind::Dock, pos, 200);
		if (at_refinery == INVALID_ID) continue;
		for (double r = 400; r < 3000 && at_rig == INVALID_ID; r += 100) {
			for (int i = 0; i < 32 && at_rig == INVALID_ID; i++) {
				const Vec2 p = pos + FromHeading(2 * PI * i / 32) * r;
				const std::optional<WaterPlace> water = w.Ground().Contains(p) ? w.Water().Nearest(w, p, 30) : std::nullopt;
				if (!water || !w.FindWaterPath(*water, {Berth(w, at_refinery)}).found) continue;
				if (!w.Execute(BuildIndustry{IndustryKind::OilRig, p, 0}, FIRST_COMPANY).Succeeded()) continue;
				at_rig = BuildAt(w, FacilityKind::Dock, p);
			}
		}
		refinery = &w.Industries()[n];
	}
	REQUIRE(at_rig != INVALID_ID && at_refinery != INVALID_ID);
	std::printf("    %s to %s, %.0f m from the refinery\n", w.Facilities().at(at_rig).name.c_str(), w.Facilities().at(at_refinery).name.c_str(), Distance(w.Facilities().at(at_refinery).pos, refinery->pos));
	const FacilityID depot = BuildNear(w, FacilityKind::ShipDepot, Berth(w, at_rig).pos);
	REQUIRE(depot != INVALID_ID);
	const TrainID tanker = Do(w, BuyShip{depot, VehicleKind::PelicanTanker}).id;
	Order load{at_rig};
	load.load = OrderLoad::Full;
	REQUIRE(Do(w, SetOrders{tanker, {load, Order{at_refinery}}}).Succeeded());
	REQUIRE(Do(w, SetTrainRunning{tanker, true}).Succeeded());
	Sail(w, tanker, 30000, [&] { return Get(w, tanker).income > 0; });
	std::printf("    %s Income %lld\n", DescribeShip(w, Get(w, tanker)).c_str(), static_cast<long long>(Get(w, tanker).income));
	CHECK(Get(w, tanker).income > 0);
	CheckSave(w);
}

/** Look for a place for a canal of 600 m that suits a test. */
static CanalDraft FindCanal(const World &w, const std::function<bool(const CanalPlan &)> &suits, bool valley = false)
{
	for (double z = 700; z < w.Ground().SizeZ() - 700; z += 250) {
		for (double x = 700; x < w.Ground().SizeX() - 700; x += 250) {
			for (int i = 0; i < 4; i++) {
				const Vec2 a{x, z};
				CanalDraft draft;
				draft.points = {{a}, {a + FromHeading(i * PI / 4) * 600}};
				if (valley) {
					const double height = std::min(w.Ground().HeightAt(a), w.Ground().HeightAt(draft.points[1].pos));
					double lowest = height;
					for (int d = 150; d < 450; d += 25) lowest = std::min(lowest, w.Ground().HeightAt(a + FromHeading(i * PI / 4) * d));
					if (lowest > height - 9) continue;
				}
				const CanalPlan plan = PlanCanal(w, draft, FIRST_COMPANY);
				if (plan.error.empty() && suits(plan)) return draft;
			}
		}
	}
	return {};
}

TEST(ship, SailsThroughLocks)
{
	World w = SeaWorld(2, 8);
	const CanalDraft draft = FindCanal(w, [&w](const CanalPlan &p) {
		const std::vector<CanalLock> &locks = p.canal.locks;
		if (locks.size() < 2 || !p.canal.start.water || !p.canal.end.water) return false;
		/* Up and down, between waters that are not connected. */
		const bool up = std::any_of(locks.begin(), locks.end(), [](const CanalLock &l) { return l.after > l.before; });
		const bool down = std::any_of(locks.begin(), locks.end(), [](const CanalLock &l) { return l.after < l.before; });
		const auto from = w.Water().Nearest(w, p.canal.At(1, 0).pos, 20), to = w.Water().Nearest(w, p.canal.At(1, p.canal.Length()).pos, 20);
		return up && down && from && to && !w.FindWaterPath(*from, {*to}).found;
	});
	REQUIRE(!draft.points.empty());
	const uint64_t before = w.Hash();
	const CanalID id = Do(w, BuildCanal{draft}).id;
	REQUIRE(id != INVALID_ID);
	{
		World undone = w;
		CHECK(undone.Undo());
		CHECK(undone.Canals().empty());
		CHECK(undone.Redo());
		CHECK(undone.Hash() == w.Hash());
	}
	const Canal &canal = w.Canals().at(id);
	std::printf("    %.0f m with %zu locks:", canal.Length(), canal.locks.size());
	for (const CanalLock &l : canal.locks) std::printf(" %.1f to %.1f m at %.0f,", l.before, l.after, l.at);
	std::printf("\n");
	const WaterPlace from = *w.Water().Nearest(w, canal.At(id, 0).pos, 20), to = *w.Water().Nearest(w, canal.At(id, canal.Length()).pos, 20);
	const WaterPath path = w.FindWaterPath(from, {to});
	REQUIRE(path.found);
	CheckWay(w, from, path);
	/* The banks are dry, and higher than the water. */
	for (double at = 60; at < canal.Length() - 60; at += 10) {
		const Vec2 left = LeftOf(FromHeading(canal.shape->alignment.AtStation(at).heading));
		if (canal.StructureAt(at) != StructureType::Earth || w.Ground().IsRiver(w.Ground().Index(static_cast<int>(canal.At(id, at).pos.x / 2), static_cast<int>(canal.At(id, at).pos.z / 2)))) continue;
		CHECK(!std::isnan(w.WaterHeight(canal.At(id, at).pos)));
		if (!w.IsRiver(canal.At(id, at).pos + left * 10.5)) CHECK(w.Ground().HeightAt(canal.At(id, at).pos + left * 10.5) > canal.LevelAt(at));
	}

	const FacilityID first = BuildNear(w, FacilityKind::Dock, from.pos), second = BuildNear(w, FacilityKind::Dock, to.pos);
	const FacilityID depot = BuildNear(w, FacilityKind::ShipDepot, from.pos);
	REQUIRE(first != INVALID_ID && second != INVALID_ID && depot != INVALID_ID);
	const TrainID ship = Do(w, BuyShip{depot, VehicleKind::GullFreighter}).id;
	REQUIRE(Do(w, SetOrders{ship, {Order{first}, Order{second}}}).Succeeded());
	REQUIRE(Do(w, SetTrainRunning{ship, true}).Succeeded());
	double steepest = 0, level = Get(w, ship).place.level;
	bool checked = false;
	Sail(w, ship, 40000, [&] {
		steepest = std::max(steepest, std::abs(Get(w, ship).place.level - level));
		level = Get(w, ship).place.level;
		if (!checked && Get(w, ship).place.canal == id && Get(w, ship).place.at > canal.locks[0].at - 1 && Get(w, ship).speed == 0) {
			CheckSave(w);
			CHECK(!w.Execute(DemolishCanal{id}, FIRST_COMPANY).Succeeded());
			checked = true;
		}
		return w.Facilities().at(second).arrivals >= 2;
	});
	CHECK(checked);
	CHECK(w.Facilities().at(second).arrivals >= 2 && w.Facilities().at(first).arrivals >= 1);
	CHECK(steepest <= rules::LOCK_SPEED + 0.02);

	/* A road crosses it on a bridge that ships fit under. */
	const double at = canal.locks[0].at + 24;
	const Vec2 middle = canal.At(id, at).pos, across = LeftOf(FromHeading(canal.shape->alignment.AtStation(at).heading));
	const RoadPlan road = PlanRoad(w, RoadDraft{{OnGround(w, middle - across * 180), {middle - across * 60, canal.LevelAt(at) + 7}, {middle + across * 60, canal.LevelAt(at) + 7}, OnGround(w, middle + across * 180)}}, FIRST_COMPANY);
	CHECK(std::any_of(road.shape->spans.begin(), road.shape->spans.end(), [](const StructureSpan &s) { return s.type == StructureType::Bridge; }));
	CHECK(std::none_of(road.issues.begin(), road.issues.end(), [middle](const Issue &i) { return Distance(i.at.Flat(), middle) < 40; }));

	CHECK(Do(w, SendToDepot{ship}).Succeeded());
	Sail(w, ship, 40000, [&] { return Get(w, ship).InDepot(); });
	CHECK(Do(w, SellTrain{ship}).Succeeded());
	CHECK(!w.Execute(DemolishCanal{id}, FIRST_COMPANY).Succeeded());
	for (FacilityID f : {first, second, depot}) CHECK(Do(w, DemolishFacility{f}).Succeeded());
	CHECK(Do(w, DemolishCanal{id}).Succeeded());
	CHECK(w.Canals().empty() && !w.FindWaterPath(from, {to}).found);
	CHECK(before != w.Hash());
}

TEST(ship, CrossesValleysOnAqueducts)
{
	World w = SeaWorld(2, 8);
	double middle = 0;
	const CanalDraft draft = FindCanal(w, [&](const CanalPlan &p) {
		for (const StructureSpan &span : p.canal.shape->spans) {
			middle = (span.from + span.to) / 2;
			const WaterPlace at = p.canal.At(1, middle);
			if (span.type == StructureType::Bridge && !w.IsRiver(at.pos) && w.Ground().HeightAt(at.pos) < at.level - 9.5) return true;
		}
		return false;
	}, true);
	REQUIRE(!draft.points.empty());
	const CanalID id = Do(w, BuildCanal{draft}).id;
	const Canal &canal = w.Canals().at(id);
	const WaterPlace at = canal.At(id, middle);
	std::printf("    %.1f m above the ground\n", at.level - w.Ground().HeightAt(at.pos));
	const WaterPlace from = canal.At(id, 0), to = canal.At(id, canal.Length());
	CHECK(w.FindWaterPath(from, {to}).found);
	/* A road fits below, but not through the water. */
	const Vec2 across = LeftOf(FromHeading(canal.shape->alignment.AtStation(middle).heading));
	ControlPoint a = OnGround(w, at.pos - across * 60), b = OnGround(w, at.pos + across * 60);
	const RoadPlan below = PlanRoad(w, RoadDraft{{a, {at.pos, at.level - 10}, b}}, FIRST_COMPANY);
	CHECK(std::none_of(below.issues.begin(), below.issues.end(), [](const Issue &i) { return i.message == "An aqueduct is in the way."; }));
	a.height = b.height = at.level - 1;
	const RoadPlan through = PlanRoad(w, RoadDraft{{a, b}}, FIRST_COMPANY);
	CHECK(std::any_of(through.issues.begin(), through.issues.end(), [](const Issue &i) { return i.message == "An aqueduct is in the way."; }));
	CheckSave(w);
}

TEST(ship, NeedsServiceAndRenewal)
{
	World w = SeaWorld(2, 8);
	const Ferryway c = BuildFerryway(w);
	REQUIRE(c.depot != INVALID_ID);
	Do(w, ChangeSetting{SettingID::Breakdowns, 2});
	const TrainID ferry = Do(w, BuyShip{c.depot, VehicleKind::PuffinFerry}).id;
	REQUIRE(Do(w, SetOrders{ferry, {Order{c.first}, Order{c.second}}}).Succeeded());
	const TrainID copy = Do(w, CloneTrain{ferry, c.depot, true}).id;
	REQUIRE(copy != INVALID_ID);
	CHECK(Get(w, copy).orders.size() == 2 && Get(w, copy).sharing != 0);
	CHECK(!w.Execute(SetOrders{ferry, {Order{c.first}, Order{c.depot}}}, FIRST_COMPANY).Succeeded());
	REQUIRE(Do(w, SetCompanyServiceDays{false, 60, false, true}).Succeeded());
	CHECK(Get(w, ferry).life.service_days == 60 && w.GetCompany(FIRST_COMPANY).train_service_days == 150);
	REQUIRE(Do(w, SetTrainRunning{ferry, true}).Succeeded() && Do(w, SetTrainRunning{copy, true}).Succeeded());

	uint32_t breakdowns = 0, services = 0;
	uint64_t serviced = Get(w, ferry).life.serviced;
	bool broken = false;
	Sail(w, ferry, 30000, [&] {
		if (Get(w, ferry).life.serviced != serviced) services++;
		serviced = Get(w, ferry).life.serviced;
		if ((Get(w, ferry).life.broken_for > 0) && !broken) breakdowns++;
		broken = (Get(w, ferry).life.broken_for > 0);
		return false;
	});
	std::printf("    %u breakdowns, %u services, %u trips\n", breakdowns, services, Get(w, ferry).trips);
	CHECK(breakdowns > 0 && services > 1);
	CHECK(Get(w, ferry).running && Get(w, copy).running);
	CHECK(Get(w, copy).trips > 1);

	CheckSave(w);

	/* A company that is sold brings its ships and docks along. */
	const CompanyID rival = static_cast<CompanyID>(w.Execute(FoundCompany{"Rival", true}, FIRST_COMPANY).id);
	REQUIRE(rival > FIRST_COMPANY);
	FacilityDraft draft;
	draft.kind = FacilityKind::ShipDepot;
	for (double r = 60; r < 600; r += 20) {
		for (int i = 0; i < 16; i++) {
			draft.pos = Berth(w, c.second).pos + FromHeading(PI * i / 8) * r;
			if (w.Execute(BuildFacility{draft}, rival).Succeeded()) r = 1e9, i = 16;
		}
	}
	const auto depot = std::find_if(w.Facilities().begin(), w.Facilities().end(), [rival](const auto &f) { return f.second.owner == rival; });
	REQUIRE(depot != w.Facilities().end());
	const TrainID theirs = Do(w, BuyShip{depot->first, VehicleKind::PuffinFerry}, rival).id;
	CHECK(!w.Execute(SellTrain{theirs}, FIRST_COMPANY).Succeeded());
	CHECK(!w.Execute(BuyShip{depot->first, VehicleKind::PuffinFerry}, FIRST_COMPANY).Succeeded());
	REQUIRE(Do(w, BuyCompany{rival, true}).Succeeded());
	CHECK(Get(w, theirs).owner == FIRST_COMPANY && w.Facilities().at(depot->first).owner == FIRST_COMPANY);
}
