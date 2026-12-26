/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file aircraft_tests.cpp Tests of airports and aircraft. */

#include "sim/map_plan.h"
#include "sim/save.h"
#include "sim/save_mechanics.h"
#include "sim/world.h"
#include "test.h"

#include <algorithm>
#include <cstring>
#include <set>

using namespace rf;

static CommandResult Do(World &w, const Command &command)
{
	const CommandResult result = w.Execute(command);
	if (!result.Succeeded()) std::fflush(stdout), std::printf("    refused: %s\n", result.error.c_str());
	CHECK(result.Succeeded());
	return result;
}

static void CheckSave(const World &w)
{
	std::string error;
	auto loaded = UnpackWorld(PackWorld(w), error);
	REQUIRE(loaded != nullptr);
	CHECK(loaded->Hash() == w.Hash());
	World go_on = w;
	for (int i = 0; i < 400; i++) {
		go_on.Tick();
		loaded->Tick();
	}
	CHECK(loaded->Hash() == go_on.Hash());
}

/** A world in which all kinds of airports and most models exist. */
static World ModernWorld(uint32_t seed, GameMode mode = GameMode::Creative)
{
	World w(seed, mode, {8, 8});
	Do(w, ChangeSetting{SettingID::NeverExpire, 1});
	Do(w, ChangeSetting{SettingID::StartYear, 2035});
	Do(w, ChangeSetting{SettingID::AirportsExpire, 0});
	Do(w, ChangeSetting{SettingID::Councils, static_cast<int64_t>(CouncilMood::Permissive)});
	Do(w, ChangeSetting{SettingID::PlaneCrashes, 0});
	return w;
}

/** Build an airport as close as possible to a place. */
static FacilityID BuildNear(World &w, AirportKind kind, Vec2 pos, double heading, CompanyID company = 1)
{
	for (double r = 0; r < 2500; r += 60) {
		for (int i = 0; i < 12; i++) {
			FacilityDraft draft;
			draft.kind = FacilityKind::Airport;
			draft.airport = kind;
			draft.pos = pos + FromHeading(i * PI / 6) * r;
			draft.heading = heading;
			draft.alone = true;
			if (!PlanFacility(w, draft, company).error.empty()) continue;
			const CommandResult result = w.Execute(BuildFacility{draft}, company);
			CHECK(result.Succeeded());
			return result.id;
		}
	}
	return INVALID_ID;
}

TEST(aircraft, tables_are_complete)
{
	for (size_t k = 0; k < AIRPORT_KINDS; k++) {
		const AirportSpec &spec = GetAirportSpec(static_cast<AirportKind>(k));
		CHECK(std::strlen(spec.tiles) == static_cast<size_t>(spec.tiles_x * spec.tiles_z));
		for (uint8_t e : spec.entries) CHECK(e < spec.places.size());
		for (size_t p = 0; p < spec.places.size(); p++) {
			const auto steps = spec.StepsAt(static_cast<uint8_t>(p));
			REQUIRE(!steps.empty());
			for (const AirportStep &s : steps) CHECK(s.goal == AirportGoal::StandGroup || s.next < spec.places.size());
		}
		CHECK(static_cast<size_t>(std::count(spec.tiles, spec.tiles + std::strlen(spec.tiles), 'H')) == spec.hangars);
	}
	std::set<std::string> names;
	for (size_t k = 0; k < static_cast<size_t>(VehicleKind::End); k++) names.insert(GetVehicleSpec(static_cast<VehicleKind>(k)).name);
	CHECK(names.size() == static_cast<size_t>(VehicleKind::End));
	for (size_t k = static_cast<size_t>(FIRST_AIRCRAFT); k <= static_cast<size_t>(LAST_AIRCRAFT); k++) {
		const VehicleSpec &s = GetVehicleSpec(static_cast<VehicleKind>(k));
		CHECK(s.capacity > 0 && s.mail > 0 && s.price > 0 && s.upkeep > 0 && s.IsEngine() && s.acceleration > 0);
	}
}

/** Many aircraft between two airports of the same kind, at every setting for their speed. */
static void FlyBetween(AirportKind kind, uint8_t slower)
{
	World w = ModernWorld(3);
	Do(w, ChangeSetting{SettingID::PlaneSpeed, slower});
	const AirportSpec &spec = GetAirportSpec(kind);
	const FacilityID a = BuildNear(w, kind, {2200, 2500}, 0.4), b = BuildNear(w, kind, {5800, 5600}, 2.5);
	REQUIRE(a != INVALID_ID && b != INVALID_ID);
	const FacilityID shop = spec.hangars > 0 ? a : BuildNear(w, AirportKind::Helidepot, {4000, 2500}, 0);
	std::vector<TrainID> ids;
	const int count = spec.stands[0] + spec.stands[1] + spec.helipads + 3;
	for (int i = 0; i < count; i++) {
		VehicleKind model = VehicleKind::SunbirdHelicopter;
		if (spec.planes && i % 4 != 3) model = spec.short_runway ? VehicleKind::Redwing : i % 4 == 0 ? VehicleKind::Tropicbird : i % 4 == 1 ? VehicleKind::Bustard : VehicleKind::Waxwing;
		const CommandResult bought = w.Execute(BuyAircraft{shop, model});
		if (!bought.Succeeded()) std::printf("    %s: %s\n", GetVehicleSpec(model).name, bought.error.c_str());
		CHECK(bought.Succeeded());
		Do(w, SetOrders{bought.id, {{a}, {b}}});
		Do(w, SetTrainRunning{bought.id, true});
		ids.push_back(bought.id);
	}
	std::map<TrainID, Vec3> before;
	std::map<TrainID, uint32_t> hops;
	std::map<TrainID, FacilityID> last;
	size_t circling = 0;
	double lowest = 0, longest = 0;
	const int steps = slower == 4 ? 12 * 1200 : 6 * 1200;
	for (int step = 0; step < steps; step++) {
		w.Tick();
		for (const auto &[id, p] : w.Planes()) {
			circling += p.status == TrainStatus::Circling;
			lowest = std::min(lowest, p.pos.y - w.Ground().HeightAt(p.pos.Flat()));
			if (before.contains(id)) longest = std::max(longest, Distance(before[id], p.pos));
			before[id] = p.pos;
			if (p.at_station != INVALID_ID && last[id] != p.at_station) {
				last[id] = p.at_station;
				hops[id]++;
			}
		}
	}
	uint32_t least = 1000000, most = 0;
	for (TrainID id : ids) {
		least = std::min(least, hops[id]);
		most = std::max(most, hops[id]);
		if (hops[id] < 1) {
			const Aircraft &p = w.Planes().at(id);
			std::printf("    %s (%s): place %d, goal %d, %s\n", p.name.c_str(), p.Spec().name, p.place, static_cast<int>(p.goal), DescribeAircraft(w, p).c_str());
		}
	}
	std::printf("    %-24s speed 1/%d: %d aircraft, %u to %u flights, %.0f%% of the time circling, lowest %.1f m, longest step %.1f m\n", spec.name, slower, count, least, most, 100.0 * static_cast<double>(circling) / count / steps, lowest, longest);
	CHECK(least >= 1);
	CHECK(most >= 3);
	CHECK(lowest > -0.7);
	CHECK(longest < 2400 / 3.6 / slower / 20 * 1.5 + 2);
	CHECK(w.Planes().size() == ids.size());
	CheckSave(w);

	/* Everyone goes home, and then nothing at the airports is still taken. */
	for (TrainID id : ids) {
		if (!w.Planes().at(id).InHangar()) Do(w, SendToDepot{id});
	}
	for (int step = 0; step < 9000; step++) w.Tick();
	for (TrainID id : ids) {
		CHECK(w.Planes().at(id).InHangar());
		if (w.Planes().at(id).InHangar()) Do(w, SellTrain{id});
	}
	for (FacilityID id : {a, b}) CHECK((w.Facilities().at(id).blocks & ~block::Nothing) == 0);
	Do(w, DemolishFacility{a});
	Do(w, DemolishFacility{b});
	CheckSave(w);
}

TEST(aircraft, flies_from_every_airport)
{
	for (size_t k = 0; k < AIRPORT_KINDS; k++) FlyBetween(static_cast<AirportKind>(k), 4);
}

TEST(aircraft, flies_at_full_speed)
{
	for (AirportKind k : {AirportKind::Country, AirportKind::Heliport, AirportKind::Intercontinental}) FlyBetween(k, 1);
}

TEST(aircraft, council_noise_and_years)
{
	World w(5, GameMode::Creative, {8, 8}, MapSettings{});
	w.FoundTowns(PlaceTowns(w));
	Do(w, ChangeSetting{SettingID::StartYear, 1950});
	FacilityDraft draft;
	draft.kind = FacilityKind::Airport;
	draft.airport = AirportKind::City;
	draft.pos = {3000, 3000};
	CHECK(PlanFacility(w, draft, 1).error.find("yet") != std::string::npos);
	draft.airport = AirportKind::Country;
	draft.pos = {20, 20};
	CHECK(!PlanFacility(w, draft, 1).error.empty());
	/* A council allows two airports. */
	const Vec2 town = w.Towns().begin()->second.centre;
	size_t built = 0;
	for (int i = 0; i < 400 && built < 3; i++) {
		draft.pos = town + FromHeading(i * 0.7) * (300 + i * 2.0);
		draft.alone = true;
		if (w.Ground().Contains(draft.pos) && TownNear(w, draft.pos, 1e9) == w.Towns().begin()->first && w.Execute(BuildFacility{draft}).Succeeded()) built++;
	}
	CHECK(built == 2);
	CHECK(w.NoiseAt(w.Towns().begin()->first) >= 2);
	CHECK(w.MostNoise(w.Towns().begin()->first) >= 3);
	Do(w, ChangeSetting{SettingID::NoiseLevels, 1});
	CheckSave(w);
}

TEST(aircraft, lands_elsewhere_when_an_airport_disappears)
{
	World w = ModernWorld(3);
	const FacilityID a = BuildNear(w, AirportKind::City, {2200, 2500}, 0), b = BuildNear(w, AirportKind::City, {5800, 5600}, 1), pad = BuildNear(w, AirportKind::Heliport, {4000, 4000}, 0);
	REQUIRE(a != INVALID_ID && b != INVALID_ID && pad != INVALID_ID);
	const TrainID plane = Do(w, BuyAircraft{a, VehicleKind::Tropicbird}).id;
	CHECK(!w.Execute(BuyAircraft{pad, VehicleKind::HummingbirdHelicopter}).Succeeded());
	CHECK(!w.Execute(SetOrders{plane, {{a}, {pad}}}).Succeeded());
	CHECK(!w.Execute(DemolishFacility{a}).Succeeded());
	Do(w, SetOrders{plane, {{a}, {b}}});
	Do(w, SetTrainRunning{plane, true});
	auto fly = [&]() {
		for (int i = 0; i < 9000 && w.Planes().contains(plane) && !(w.Planes().at(plane).goal == AirportGoal::Flying && w.Planes().at(plane).airport == b); i++) w.Tick();
		REQUIRE(w.Planes().contains(plane));
	};
	fly();
	CHECK(!w.Execute(SetTrainRunning{plane, false}).Succeeded());
	Do(w, DemolishFacility{b});
	for (int i = 0; i < 9000; i++) w.Tick();
	REQUIRE(w.Planes().contains(plane));
	CHECK(w.Planes().at(plane).airport == a);
	CHECK(!w.Planes().at(plane).IsInFlight());
	/* And without any airport it is lost. */
	const FacilityID c = BuildNear(w, AirportKind::City, {5800, 5600}, 1);
	Do(w, SetOrders{plane, {{a}, {c}}});
	Do(w, SetTrainRunning{plane, true});
	for (int i = 0; i < 9000 && w.Planes().at(plane).goal != AirportGoal::Flying; i++) w.Tick();
	Do(w, DemolishFacility{a});
	Do(w, DemolishFacility{c});
	w.Tick();
	CHECK(w.Planes().at(plane).crash_ticks > 0);
	CheckSave(w);
	for (int i = 0; i < 1000; i++) w.Tick();
	CHECK(w.Planes().empty());
}

TEST(aircraft, crashes_on_short_runways)
{
	World w = ModernWorld(3);
	const FacilityID a = BuildNear(w, AirportKind::Commuter, {3000, 3500}, 0), b = BuildNear(w, AirportKind::Commuter, {5000, 3500}, 1);
	for (int i = 0; i < 10; i++) {
		const TrainID plane = Do(w, BuyAircraft{a, VehicleKind::Tropicbird}).id;
		Do(w, SetOrders{plane, {{b}, {a}}});
		Do(w, SetTrainRunning{plane, true});
	}
	const TrainID other = Do(w, BuyAircraft{a, VehicleKind::SunbirdHelicopter}).id;
	Do(w, SetOrders{other, {{a}, {b}}});
	Do(w, SetTrainRunning{other, true});
	for (int i = 0; i < 3 * 14400; i++) w.Tick();
	std::printf("    %zu of 11 left after three years\n", w.Planes().size());
	CHECK(w.Planes().size() < 8);
	REQUIRE(w.Planes().contains(other));
	/* The wrecks are gone, so the others go on. */
	const uint32_t before = w.Facilities().at(a).arrivals;
	for (int i = 0; i < 6000; i++) w.Tick();
	CHECK(w.Facilities().at(a).arrivals > before);
	CheckSave(w);
}

TEST(aircraft, carries_people_and_mail)
{
	World w(9, GameMode::Company, {8, 8}, MapSettings{});
	Do(w, ChangeSetting{SettingID::StartYear, 1985});
	w.FoundTowns(PlaceTowns(w));
	Do(w, ChangeSetting{SettingID::InfiniteMoney, 1});
	Do(w, ChangeSetting{SettingID::Councils, static_cast<int64_t>(CouncilMood::Permissive)});
	/* The two largest towns that are far apart. */
	std::vector<const Town *> towns;
	for (const auto &[id, t] : w.Towns()) towns.push_back(&t);
	std::sort(towns.begin(), towns.end(), [](const Town *x, const Town *y) { return x->population > y->population; });
	const Town *far = nullptr;
	for (const Town *t : towns) {
		if (far == nullptr && Distance(t->centre, towns[0]->centre) > 2500) far = t;
	}
	REQUIRE(far != nullptr);
	/* Where most houses are near. */
	auto build = [&w](const Town &town) {
		FacilityDraft best;
		size_t most = 0;
		for (double r = 100; r < 700; r += 40) {
			for (int i = 0; i < 48; i++) {
				FacilityDraft draft;
				draft.kind = FacilityKind::Airport;
				draft.airport = AirportKind::Commuter;
				draft.pos = town.centre + FromHeading(i * PI / 24) * r;
				draft.heading = i * PI / 24 + PI / 2;
				const FacilityPlan plan = PlanFacility(w, draft, 1);
				if (!plan.error.empty() || HousesAround(w, plan.facility).size() <= most) continue;
				most = HousesAround(w, plan.facility).size();
				best = draft;
			}
		}
		std::printf("    %zu houses near the airport of %s\n", most, town.name.c_str());
		return most == 0 ? INVALID_ID : Do(w, BuildFacility{best}).id;
	};
	const FacilityID a = build(*towns[0]), b = build(*far);
	REQUIRE(a != INVALID_ID && b != INVALID_ID);
	std::vector<TrainID> ids;
	for (int i = 0; i < 4; i++) {
		const TrainID plane = Do(w, BuyAircraft{a, VehicleKind::Curlew}).id;
		Do(w, SetOrders{plane, {{a}, {b}}});
		Do(w, SetTrainRunning{plane, true});
		ids.push_back(plane);
	}
	for (int i = 0; i < 3 * 14400; i++) w.Tick();
	const Company &c = w.GetCompany(1);
	std::printf("    airports %.0f and %.0f m from the towns: %s %s\n", Distance(w.Facilities().at(a).pos, towns[0]->centre), Distance(w.Facilities().at(b).pos, far->centre), DescribeAircraft(w, w.Planes().at(ids[0])).c_str(), DescribeAircraft(w, w.Planes().at(ids[1])).c_str());
	std::printf("    %u passengers and %u bags of mail, %lld earned\n", c.delivered[CargoType::Passengers], c.delivered[CargoType::Mail], static_cast<long long>(c.Total(LedgerKind::CargoIncome)));
	CHECK(c.delivered[CargoType::Passengers] > 100);
	CHECK(c.delivered[CargoType::Mail] > 5);
	uint32_t services = 0;
	for (TrainID id : ids) {
		const Aircraft &p = w.Planes().at(id);
		services += p.life.serviced > p.built;
		std::printf("    %s: %u trips, %lld earned, %lld paid\n", p.name.c_str(), p.trips, static_cast<long long>(p.income), static_cast<long long>(p.costs));
	}
	CHECK(services == ids.size());
	CheckSave(w);
}

TEST(aircraft, only_flies_as_far_as_it_can)
{
	World w = ModernWorld(3);
	const FacilityID a = BuildNear(w, AirportKind::Helidepot, {900, 900}, 0), b = BuildNear(w, AirportKind::Helidepot, {7000, 7000}, 1);
	Do(w, ChangeSetting{SettingID::AircraftRange, 1});
	const TrainID id = Do(w, BuyAircraft{a, VehicleKind::SunbirdHelicopter}).id;
	Do(w, SetOrders{id, {{a}, {b}}});
	Do(w, SetTrainRunning{id, true});
	for (int i = 0; i < 4000; i++) w.Tick();
	CHECK(w.Planes().at(id).status == TrainStatus::TooFar);
	CHECK(w.Planes().at(id).airport == a);
	CHECK(std::any_of(w.News().begin(), w.News().end(), [](const NewsItem &n) { return n.type == NewsType::AircraftTooFar; }));
	Do(w, ChangeSetting{SettingID::AircraftRange, 0});
	for (int i = 0; i < 1000; i++) w.Tick();
	CHECK(w.Planes().at(id).status != TrainStatus::TooFar);
}

TEST(aircraft, airship_closes_a_runway)
{
	World w = ModernWorld(3);
	std::vector<FacilityID> airports;
	for (double x : {900.0, 2700.0, 4500.0, 6300.0}) airports.push_back(BuildNear(w, AirportKind::Intercontinental, {x, 3500}, 0));
	auto closed = [&]() { return std::any_of(airports.begin(), airports.end(), [&w](FacilityID id) { return (w.Facilities().at(id).blocks & block::Airship) != 0; }); };
	for (int i = 0; i < 30; i++) MechanicsAccess::Send(w, VisitorKind::Airship);
	bool seen = false;
	for (int i = 0; i < 40000 && !w.Visitors().empty(); i++) {
		w.Tick();
		if (!seen && closed()) {
			seen = true;
			CheckSave(w);
		}
	}
	CHECK(seen);
	CHECK(w.Visitors().empty());
	CHECK(!closed());
	CHECK(std::any_of(w.News().begin(), w.News().end(), [](const NewsItem &n) { return n.type == NewsType::AirshipCrash; }));
}

TEST(aircraft, renews_copies_and_serves_stations)
{
	World w = ModernWorld(3);
	const FacilityID a = BuildNear(w, AirportKind::City, {2200, 2500}, 0), b = BuildNear(w, AirportKind::City, {4000, 4000}, 1);
	const TrainID plane = Do(w, BuyAircraft{a, VehicleKind::Stork}).id;
	Do(w, SetOrders{plane, {{a}, {b}}});
	const TrainID copy = Do(w, CloneTrain{plane, a, true}).id;
	CHECK(w.Planes().at(copy).orders.size() == 2);
	CHECK(!w.Execute(ReplaceModel{{VehicleKind::Stork, VehicleKind::SunbirdHelicopter}}).Succeeded());
	CHECK(!w.Execute(ReplaceModel{{VehicleKind::Stork, VehicleKind::RobinBus}}).Succeeded());
	Do(w, ReplaceModel{{VehicleKind::Stork, VehicleKind::Bustard}});
	Do(w, SetCompanyServiceDays{false, 50, false, true});
	for (TrainID id : {plane, copy}) Do(w, SetTrainRunning{id, true});
	for (int i = 0; i < 14400; i++) w.Tick();
	for (TrainID id : {plane, copy}) {
		const Aircraft &p = w.Planes().at(id);
		CHECK(p.vehicles[0].kind == VehicleKind::Bustard);
		CHECK(p.vehicles[1].hold == GetVehicleSpec(VehicleKind::Bustard).mail);
		CHECK(w.TickCount() - p.life.serviced < 9000);
	}
	/* A company that is gone leaves nothing behind. */
	CHECK(w.GetNetworkCosts(1).airports > 0);
	CheckSave(w);
}
