/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */


/** @file economy_tests.cpp Tests of stations, trains, cargo and money. */

#include "test.h"
#include "sim/economy.h"
#include "sim/save.h"

#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <memory>
#include <set>
#ifdef _MSC_VER
#	include <math.h>
#endif

using namespace rf;

static World NewWorld(GameMode mode = GameMode::Company)
{
	static const World company(1), creative(1, GameMode::Creative);
	return mode == GameMode::Company ? company : creative;
}

/** A line from Hill Farm, over the river, to the bank opposite the mill. */
static TrackDraft FarmToMill()
{
	return {{{{370, 1440}, 27}, {{640, 1440}, 25, 160}, {{790, 1320}, 20}, {{870, 1010}, 16, 160}, {{1240, 1125}, 15}}};
}

/** The same ends, with a detour through the fields. */
static TrackDraft WindingFarmToMill()
{
	return {{{{370, 1440}, 27}, {{705, 1440}, 25}, {{642, 1107}, 18}, {{806, 990}, 16}, {{1240, 1125}, 15}}};
}

/** Everything that was harvested must be somewhere. */
static bool IsCargoConserved(const World &w)
{
	constexpr CargoType GRAIN = CargoType::Grain;
	uint32_t harvested = 0, stored = w.Wasted(GRAIN), at_mill = 0, delivered = 0, unpaid = 0;
	uint32_t food = 0, food_stored = w.Wasted(CargoType::Food);
	for (const Industry &i : w.Industries()) {
		if (const IndustryStore *s = i.Output(GRAIN); s != nullptr) {
			harvested += s->total;
			stored += s->amount;
		}
		if (const IndustryStore *s = i.Input(GRAIN); s != nullptr) at_mill += s->amount + s->total;
		if (const IndustryStore *s = i.Output(CargoType::Food); s != nullptr) {
			food += s->total;
			food_stored += s->amount;
		}
	}
	stored += at_mill;
	for (const auto &[id, f] : w.Facilities()) stored += f.Cargo(GRAIN).Waiting();
	for (const auto &[id, t] : w.Trains()) {
		stored += t.Amount();
		unpaid += CountCargo(t.unloaded);
	}
	for (const Company &c : w.Companies()) delivered += c.delivered[GRAIN];
	return harvested == stored && delivered + unpaid == at_mill && food == food_stored;
}

/** The ledger explains every pound. */
static bool IsLedgerRight(const World &w)
{
	for (const Company &c : w.Companies()) {
		Money sum = c.loan; // Every company starts with borrowed money.
		for (Money total : c.totals) sum += total;
		if (sum != c.money) return false;
	}
	return true;
}

struct Line {
	SectionID section = 0;
	FacilityID farm = 0, mill = 0, depot = 0;
	TrainID train = 0;
};

static uint32_t Do(World &w, const Command &command, CompanyID company = FIRST_COMPANY)
{
	const CommandResult r = w.Execute(command, company);
	if (!r.Succeeded()) std::printf("    refused: %s\n", r.error.c_str());
	CHECK(r.Succeeded());
	return r.id;
}

/** Everything a player does to earn the first payment. */
static Line BuildBusiness(World &w, const TrackDraft &draft)
{
	const TrackPlan plan = PlanTrack(w, draft);
	for (const Issue &i : plan.issues) std::printf("    issue %.0f-%.0f m: %s %s\n", i.from, i.to, i.message.c_str(), i.fix.c_str());
	Line line;
	line.section = Do(w, BuildTrack{draft});
	if (line.section == 0) return line;
	const double length = w.GetSection(line.section)->alignment.Length();
	line.depot = Do(w, BuildFacility{{FacilityKind::Depot, line.section, 45, -1}});
	line.farm = Do(w, BuildFacility{{FacilityKind::Station, line.section, 130, 1}});
	line.mill = Do(w, BuildFacility{{FacilityKind::Station, line.section, length - 105, -1}});
	if (line.farm == 0 || line.mill == 0 || line.depot == 0) return line;
	line.train = Do(w, BuyTrain{line.depot, 3});
	Do(w, SetOrders{line.train, {{line.farm, OrderLoad::Full, OrderUnload::IfPossible}, {line.mill, OrderLoad::None, OrderUnload::IfPossible}}});
	Do(w, SetTrainRunning{line.train, true});
	return line;
}

/** Let time pass until the company has been paid this many times. */
static int RunUntilPaid(World &w, uint32_t trips, int limit = 30000)
{
	auto paid = [&w] { return w.Trains().begin()->second.trips; };
	int ticks = 0;
	for (; ticks < limit && paid() < trips; ticks++) {
		w.Tick();
		if (ticks % 7 == 0 && !IsCargoConserved(w)) {
			CHECK(!"cargo is conserved");
			break;
		}
	}
	CHECK(paid() == trips);
	return ticks;
}

TEST(economy, FirstPayment)
{
	World w = NewWorld();
	const Line line = BuildBusiness(w, FarmToMill());
	REQUIRE(line.train != 0);
	std::printf("    %.0f m of track, %lld pounds left\n", w.GetSection(line.section)->alignment.Length(), static_cast<long long>(w.Balance()));
	CHECK(w.TrainAt(w.Facilities().at(line.depot)) == line.train);
	CHECK(Serves(w, w.Facilities().at(line.farm), w.Industries()[1]) || Serves(w, w.Facilities().at(line.farm), w.Industries()[0]));

	const int ticks = RunUntilPaid(w, 1);
	const Company &c = w.GetCompany(FIRST_COMPANY);
	REQUIRE(c.deliveries.size() == 1);
	const Delivery &d = c.deliveries[0];
	std::printf("    paid after %d s: %u t over %u m in %u periods, %lld pounds\n", ticks / TICKS_PER_SECOND, d.amount, d.metres, d.periods, static_cast<long long>(d.income));
	CHECK(d.amount == 120);
	CHECK(d.origin == line.farm);
	CHECK(d.destination == line.mill);
	CHECK(d.income > 0);
	CHECK(c.Total(LedgerKind::CargoIncome) == d.income);
	/* Cargo that waited in the first wagon is older than the last tonnes, so the income is between these. */
	const double metres = Distance(w.Facilities().at(line.farm).pos, w.Facilities().at(line.mill).pos);
	CHECK(d.income <= DeliveryIncome(CargoType::Grain, d.amount, metres, 0));
	CHECK(d.income >= DeliveryIncome(CargoType::Grain, d.amount, metres, d.periods) - 200);
	CHECK(IsLedgerRight(w));

	/* The income does not come twice, also not while the train waits, or when it is stopped at the platform. */
	Do(w, SetTrainRunning{line.train, false});
	for (int i = 0; i < 500; i++) w.Tick();
	Do(w, SetTrainRunning{line.train, true});
	for (int i = 0; i < 200; i++) w.Tick();
	CHECK(w.GetCompany(FIRST_COMPANY).Total(LedgerKind::CargoIncome) == d.income);

	RunUntilPaid(w, 4);
	CHECK(IsLedgerRight(w));
	CHECK(w.GetCompany(FIRST_COMPANY).delivered[CargoType::Grain] == 480);
	std::set<NewsType> types;
	for (const NewsItem &n : w.News()) {
		types.insert(n.type);
		std::printf("    news %llu s: %s\n", static_cast<unsigned long long>(n.tick / TICKS_PER_SECOND), NewsText(w, n).c_str());
	}
	CHECK(types.contains(NewsType::FirstTrain));
	CHECK(types.contains(NewsType::FirstDelivery));
	CHECK(types.contains(NewsType::MillStarts));
}

TEST(economy, MillKeepsUp)
{
	World w = NewWorld();
	Do(w, ChangeSetting{SettingID::Breakdowns, 0}); // The mill gets the most grain when nothing breaks.
	const Line line = BuildBusiness(w, FarmToMill());
	REQUIRE(line.train != 0);
	uint32_t most = 0;
	for (int i = 0; i < 72000; i++) {
		w.Tick();
		for (const Industry &industry : w.Industries()) {
			if (industry.kind == IndustryKind::Mill) most = std::max(most, industry.inputs[0].amount);
		}
	}
	std::printf("    %u trips in an hour, at most %u t at the mill, %d news items\n", w.GetTrain(line.train)->trips, most, static_cast<int>(w.News().size()));
	CHECK(most <= 240);
	CHECK(w.GetTrain(line.train)->trips >= 15);
	auto stops = [&w] { return std::count_if(w.News().begin(), w.News().end(), [](const NewsItem &n) { return n.type == NewsType::MillStops; }); };
	CHECK(stops() == 0);
	Do(w, SetTrainRunning{line.train, false});
	for (int i = 0; i < 6000; i++) w.Tick();
	CHECK(stops() == 1);
}

TEST(economy, RatingFollowsService)
{
	/* Values from UpdateStationRating() in OpenTTD's src/station_cmd.cpp, worked out by hand. */
	StationCargo c;
	c.last_speed = 100;
	c.last_age = 0;
	c.since_pickup = 0;
	CHECK(DeservedRating(c) == 3 + 130 - 90 + 130 + 33);
	c.packets.push_back({CargoType::Grain, 601});
	c.since_pickup = 22;
	c.last_age = 9;
	CHECK(DeservedRating(c) == 3 - 90 + 90);

	World w = NewWorld();
	const Line line = BuildBusiness(w, FarmToMill());
	REQUIRE(line.train != 0);
	auto grain = [&]() -> const StationCargo & { return w.Facilities().at(line.farm).Cargo(CargoType::Grain); };
	CHECK(!grain().rated);
	RunUntilPaid(w, 3);
	const int good = grain().rating;
	CHECK(grain().rated);
	Do(w, SetTrainRunning{line.train, false});
	for (int i = 0; i < 10000; i++) w.Tick();
	std::printf("    rating %d%% with a train, %d%% without, %u t waiting, %u t lost\n", good * 100 / 255, grain().rating * 100 / 255, grain().Waiting(), w.Wasted(CargoType::Grain));
	CHECK(grain().rating < good);
	CHECK(IsCargoConserved(w));
	for (int i = 0; i < 20000; i++) w.Tick();
	CHECK(!grain().rated);
	CHECK(grain().Waiting() == 0);
	CHECK(IsCargoConserved(w));
}

TEST(economy, DetourDoesNotEarnMore)
{
	World direct = NewWorld(), winding = NewWorld();
	const Line a = BuildBusiness(direct, FarmToMill());
	const Line b = BuildBusiness(winding, WindingFarmToMill());
	REQUIRE(a.train != 0 && b.train != 0);
	const Facility &from_a = direct.Facilities().at(a.farm), &from_b = winding.Facilities().at(b.farm);
	const Facility &to_a = direct.Facilities().at(a.mill), &to_b = winding.Facilities().at(b.mill);
	CHECK_NEAR(Distance(from_a.pos, from_b.pos), 0, 0.01);
	CHECK_NEAR(Distance(to_a.pos, to_b.pos), 0, 0.05); // The handles are whole metres.
	RunUntilPaid(direct, 1);
	RunUntilPaid(winding, 1);
	const Delivery &x = direct.GetCompany(1).deliveries[0], &y = winding.GetCompany(1).deliveries[0];
	const double la = direct.GetSection(a.section)->alignment.Length(), lb = winding.GetSection(b.section)->alignment.Length();
	std::printf("    direct %.0f m, %u periods, %lld pounds; winding %.0f m, %u periods, %lld pounds\n", la, x.periods, static_cast<long long>(x.income), lb, y.periods, static_cast<long long>(y.income));
	CHECK(lb > la + 100);
	CHECK(x.metres == y.metres);
	CHECK(x.amount == y.amount);
	CHECK(y.periods > x.periods);
	CHECK(y.income <= x.income);
	CHECK(DeliveryIncome(CargoType::Grain, 120, x.metres, 6) == DeliveryIncome(CargoType::Grain, 120, y.metres, 6));
}

TEST(economy, ReloadOnTheBridge)
{
	World w = NewWorld();
	const Line line = BuildBusiness(w, FarmToMill());
	REQUIRE(line.train != 0);
	const TrackSection &s = *w.GetSection(line.section);
	auto on_bridge = [&] {
		const Train &t = *w.GetTrain(line.train);
		return t.Amount() == 120 && StructureAt(s.spans, s.alignment.StationFromDistance(t.position - t.Length() / 2)) == StructureType::Bridge;
	};
	for (int i = 0; i < 10000 && !on_bridge(); i++) w.Tick();
	REQUIRE(on_bridge());

	const auto folder = std::filesystem::temp_directory_path() / "riverfold_test_economy";
	std::string error;
	CHECK(SaveWorld(w, folder / "bridge.rvf").empty());
	std::unique_ptr<World> loaded = LoadWorld(folder / "bridge.rvf", error);
	std::filesystem::remove_all(folder);
	REQUIRE(loaded != nullptr);
	CHECK(loaded->Hash() == w.Hash());
	CHECK(IsCargoConserved(*loaded));
	RunUntilPaid(w, 1);
	RunUntilPaid(*loaded, 1);
	CHECK(loaded->Balance() == w.Balance());
	CHECK(loaded->GetCompany(1).delivered.amounts == w.GetCompany(1).delivered.amounts);
	CHECK(loaded->Hash() == w.Hash());
}

TEST(economy, DepotsAndOrders)
{
	World w = NewWorld();
	const Line line = BuildBusiness(w, FarmToMill());
	REQUIRE(line.train != 0);
	/* What is not possible costs nothing and changes nothing. */
	const uint64_t before = w.Hash();
	CHECK(!w.Execute(PlaceTrain{line.section}).Succeeded());
	CHECK(!w.Execute(BuyTrain{line.depot, 2}).Succeeded());
	CHECK(!w.Execute(BuyTrain{line.farm, 2}).Succeeded());
	CHECK(!w.Execute(DemolishTrack{line.section}).Succeeded());
	CHECK(!w.Execute(DemolishFacility{line.depot}).Succeeded());
	CHECK(!w.Execute(BuildFacility{{FacilityKind::Station, line.section, 140, -1}}).Succeeded());
	CHECK(!w.Execute(SetOrders{line.train, {{line.depot}, {line.mill}}}).Succeeded());
	CHECK(w.Hash() == before);

	/* A train that is half loaded can go home and be sold. Its grain is counted as lost. */
	for (int i = 0; i < 10000 && w.GetTrain(line.train)->Amount() < 50; i++) w.Tick();
	CHECK(!w.Execute(SellTrain{line.train}).Succeeded());
	Do(w, SendToDepot{line.train});
	for (int i = 0; i < 5000 && w.GetTrain(line.train)->running; i++) w.Tick();
	CHECK(!w.GetTrain(line.train)->running);
	const uint32_t onboard = w.GetTrain(line.train)->Amount();
	CHECK(onboard >= 50);
	const uint32_t wasted = w.Wasted(CargoType::Grain);
	Do(w, SellTrain{line.train});
	CHECK(w.Trains().empty());
	CHECK(w.Wasted(CargoType::Grain) == wasted + onboard);
	CHECK(IsCargoConserved(w));
	CHECK(IsLedgerRight(w));

	/* Undo of a demolished station brings back its grain and the money. */
	const uint64_t standing = w.Hash();
	Do(w, DemolishFacility{line.farm});
	CHECK(IsCargoConserved(w));
	Do(w, UndoEdit{});
	CHECK(w.Hash() == standing);
}

TEST(economy, LosesItsWayAndFindsItAgain)
{
	World w = NewWorld();
	const Line line = BuildBusiness(w, FarmToMill());
	REQUIRE(line.train != 0);
	RunUntilPaid(w, 1);
	/* Remove the farm station while the train is away from it. One order is not enough to go on. */
	Do(w, DemolishFacility{line.farm});
	for (int i = 0; i < 3000; i++) w.Tick();
	CHECK(w.GetTrain(line.train)->orders.size() == 1);
	CHECK(w.GetTrain(line.train)->status == TrainStatus::NoOrders);
	const FacilityID again = Do(w, BuildFacility{{FacilityKind::Station, line.section, 140, 1}});
	Do(w, SetOrders{line.train, {{again, OrderLoad::IfPossible}, {line.mill, OrderLoad::None}}});
	RunUntilPaid(w, 2);
	CHECK(IsCargoConserved(w));
}

TEST(economy, CreativeIsFree)
{
	World w = NewWorld(GameMode::Creative);
	const Line line = BuildBusiness(w, FarmToMill());
	REQUIRE(line.train != 0);
	CHECK(w.Balance() == World::START_MONEY);
	RunUntilPaid(w, 1);
	CHECK(w.Balance() == World::START_MONEY + w.GetCompany(1).Total(LedgerKind::CargoIncome));
}

TEST(economy, CompaniesKeepOffEachOther)
{
	World w = NewWorld();
	const Line line = BuildBusiness(w, FarmToMill());
	REQUIRE(line.train != 0);
	const CompanyID rival = static_cast<CompanyID>(Do(w, FoundCompany{"Willow Lines"}, 0));
	CHECK(rival == 2);
	CHECK(!w.Execute(FoundCompany{"Willow Lines"}, 0).Succeeded());
	const uint64_t before = w.Hash();
	CHECK(!w.Execute(SetTrainRunning{line.train, false}, rival).Succeeded());
	CHECK(!w.Execute(DemolishFacility{line.farm}, rival).Succeeded());
	CHECK(!w.Execute(DemolishTrack{line.section}, rival).Succeeded());
	CHECK(!w.Execute(BuildFacility{{FacilityKind::Station, line.section, 400, 1}}, rival).Succeeded());
	CHECK(!w.Execute(BuyTrain{line.depot, 2}, rival).Succeeded());
	CHECK(!w.Execute(UndoEdit{}, rival).Succeeded());
	CHECK(!w.Execute(UndoEdit{}, 3).Succeeded());
	const TrackPose open = *w.OpenEnd(w.GetSection(line.section)->end);
	const Vec2 ahead = open.pos.Flat() + FromHeading(open.heading) * 150;
	const TrackDraft joining{{{open.pos.Flat(), open.pos.y}, {ahead, open.pos.y}}, w.GetSection(line.section)->end};
	CHECK(!w.Execute(BuildTrack{joining}, rival).Succeeded());
	CHECK(w.Hash() == before);
	Do(w, BuildTrack{{{{{300, 300}, 40}, {{600, 320}, 40}}, INVALID_ID, INVALID_ID, StructureMode::Viaduct}}, rival);
	CHECK(w.Balance(rival) < World::START_MONEY);
	CHECK(IsLedgerRight(w));
}

/** Two companies, one of which is run by two players. Each player sends commands at certain steps. */
static void PlayTogether(World &w, uint64_t step)
{
	static Line line; // The commands are the same for each computer, so the IDs are too.
	switch (step) {
		case 1: line = BuildBusiness(w, FarmToMill()); break;
		case 2: Do(w, FoundCompany{"Willow Lines"}, 0); break;
		case 40: Do(w, TerrainBrush{BrushMode::Raise, {300, 300}, 40, 0.8}, 2); break;
		case 41: Do(w, BuildTrack{{{{{250, 250}, 44}, {{520, 330}, 42, 300}, {{700, 560}, 34}}, INVALID_ID, INVALID_ID, StructureMode::Viaduct}}, 2); break;
		case 900: Do(w, SetOrders{line.train, {{line.farm, OrderLoad::IfPossible}, {line.mill, OrderLoad::None}}}); break; // Second player of company 1.
		case 2000: Do(w, SkipOrder{line.train}); break;
		case 2500: Do(w, SetOrders{line.train, {{line.farm, OrderLoad::Full}, {line.mill, OrderLoad::None}}}); break;
		default: break;
	}
}

/** The system functions for angles use other instructions on older processors. Switch to those. */
static void UseOldProcessor([[maybe_unused]] bool old)
{
#ifdef _MSC_VER
	_set_FMA3_enable(old ? 0 : 1);
#endif
}

TEST(economy, ComputersStayInStep)
{
	/* Show that the difference between processors is real, or this test would prove nothing. */
	int different = 0, own_different = 0;
	for (int i = 1; i <= 20000; i++) {
		volatile double angle = i * 0.000731;
		UseOldProcessor(false);
		const double a = std::sin(angle), b = Sin(angle);
		UseOldProcessor(true);
		different += a != std::sin(angle);
		own_different += b != Sin(angle);
	}
	std::printf("    of 20000 sines, %d of the system and %d of the game differ between processors\n", different, own_different);
	CHECK(own_different == 0);

	/* A new processor, an old one, and a player who joins halfway from a save. */
	UseOldProcessor(false);
	World here(1);
	UseOldProcessor(true);
	World there(1);
	std::unique_ptr<World> late;
	int compared = 0;
	for (uint64_t step = 1; step <= 9000; step++) {
		UseOldProcessor(false);
		PlayTogether(here, step);
		here.Tick();
		UseOldProcessor(true);
		PlayTogether(there, step);
		there.Tick();
		if (late != nullptr) {
			PlayTogether(*late, step);
			late->Tick();
		}
		if (step == 1500) {
			std::string error;
			late = UnpackWorld(PackWorld(here), error);
			REQUIRE(late != nullptr);
		}
		if (step % 300 != 0) continue;
		compared++;
		if (here.Hash() == there.Hash() && (late == nullptr || late->Hash() == here.Hash())) continue;
		std::printf("    out of step at %llu\n", static_cast<unsigned long long>(step));
		CHECK(!"the computers agree");
		break;
	}
	UseOldProcessor(false);
	CHECK(compared == 30);
	CHECK(here.GetCompany(1).delivered.Total() > 0);
	std::printf("    compared %d times over 9000 steps, %u t delivered\n", compared, here.GetCompany(1).delivered.Total());
}

/** Straight track over even ground, that climbs all the way. */
static SectionID BuildClimb(World &w, double grade, double x0 = 300, double x1 = 900, NodeID node = INVALID_ID)
{
	const double z = 1700, base = 45;
	if (node == INVALID_ID) Do(w, TerrainBrush{BrushMode::Ramp, {290, z}, 45, 1, 0.3, base - 10 * grade - rules::BALLAST_DEPTH, {1010, z}, base + 710 * grade - rules::BALLAST_DEPTH});
	return Do(w, BuildTrack{{{{{x0, z}, base + (x0 - 300) * grade}, {{x1, z}, base + (x1 - 300) * grade}}, node}});
}

/** Check that rails are smooth and lie on the ground, and return the steepest grade. */
static double CheckRails(const World &w, const TrackSection &s)
{
	const Alignment &a = s.alignment;
	double steepest = 0;
	TrackPose last = a.AtStation(0);
	for (double at = 0.5; at <= a.HorizontalLength(); at += 0.5) {
		const TrackPose now = a.AtStation(at);
		steepest = std::max(steepest, std::abs(now.grade));
		CHECK_NEAR(now.pos.y - last.pos.y, (now.grade + last.grade) / 4, 0.0005);
		CHECK(std::abs(now.grade - last.grade) < 0.5 / rules::MIN_VERTICAL_RADIUS);
		if (StructureAt(s.spans, at) == StructureType::Earth) CHECK_NEAR(w.Ground().HeightAt(now.pos.Flat()), now.pos.y - rules::BALLAST_DEPTH, 0.12);
		last = now;
	}
	return steepest;
}

TEST(level, StationsOnASlope)
{
	for (double grade : {0.012, -0.012, 0.02, 0.03, -0.03}) {
		World w = NewWorld(GameMode::Creative);
		const SectionID id = BuildClimb(w, grade);
		REQUIRE(id != INVALID_ID);
		const uint64_t before = w.Hash();
		const FacilityPlan plan = PlanFacility(w, {FacilityKind::Station, id, 300, 1});
		std::printf("    %.1f%%: %s %s\n", grade * 100, plan.error.c_str(), plan.fix.c_str());
		REQUIRE(plan.error.empty() && plan.level.has_value());
		const FacilityID station = Do(w, BuildFacility{{FacilityKind::Station, id, 300, 1}});
		REQUIRE(station != INVALID_ID);
		const Facility &f = w.Facilities().at(station);
		const TrackSection &s = *w.GetSection(id);
		for (double d = f.from; d <= f.to; d += 1) CHECK(std::abs(s.alignment.AtDistance(d).grade) <= rules::LEVEL_GRADE + 1e-9);
		const Levelling &l = s.alignment.Levellings().at(0);
		const double steepest = CheckRails(w, s);
		std::printf("    changed %.0f to %.0f m, steepest %.2f%%, %.0f m3\n", l.from, l.to, steepest * 100, plan.level->volume);
		CHECK(steepest <= rules::RAMP_GRADE + 1e-9);
		/* The rest stays where it was. */
		CHECK_NEAR(s.alignment.AtStation(l.to).pos.y, 45 + l.to * grade, 1e-4);
		CHECK_NEAR(s.alignment.AtStation(590).pos.y, 45 + 590 * grade, 1e-6);

		std::string error;
		const auto loaded = UnpackWorld(PackWorld(w), error);
		REQUIRE(loaded != nullptr);
		CHECK(loaded->Hash() == w.Hash());
		CHECK_NEAR(loaded->GetSection(id)->alignment.AtStation(300).pos.y, s.alignment.AtStation(300).pos.y, 0);
		const uint64_t after = w.Hash();
		CHECK(w.Undo());
		CHECK(w.GetSection(id)->alignment.Levellings().empty() && w.Ground().Changes() != loaded->Ground().Changes());
		CHECK(w.Redo());
		CHECK(w.Hash() == after);
		CHECK(w.Undo());
		CHECK(before != after);
	}
}

TEST(level, EndsAndJoints)
{
	World w = NewWorld(GameMode::Creative);
	const SectionID first = BuildClimb(w, 0.03, 300, 700);
	REQUIRE(first != INVALID_ID);
	/* At an open end, the end itself moves, and new track continues from there. */
	REQUIRE(Do(w, BuildFacility{{FacilityKind::Station, first, 0, 1}}) != INVALID_ID);
	const NodeID end = w.GetSection(first)->end;
	const SectionID second = BuildClimb(w, 0.03, 700, 1000, end);
	REQUIRE(second != INVALID_ID);
	const double joint = w.GetSection(first)->alignment.AtStation(400).pos.y;
	/* Next to a joint, the joint stays. */
	int built = 0;
	for (double middle : {50.0, 80.0, 120.0, 150.0}) {
		const FacilityPlan plan = PlanFacility(w, {FacilityKind::Depot, second, middle, 1});
		std::printf("    depot %.0f m from the joint: %s\n", middle, plan.error.empty() ? "fits" : plan.error.c_str());
		if (!plan.error.empty() || built > 0) continue;
		Do(w, BuildFacility{{FacilityKind::Depot, second, middle, 1}});
		built++;
	}
	CHECK(built == 1);
	/* A depot close to a station on the same climb takes part of the ramp of the station. */
	World tight = NewWorld(GameMode::Creative);
	const SectionID line = BuildClimb(tight, 0.03, 300, 700);
	REQUIRE(Do(tight, BuildFacility{{FacilityKind::Station, line, 200, 1}}) != INVALID_ID);
	REQUIRE(Do(tight, BuildFacility{{FacilityKind::Depot, line, 50, 1}}) != INVALID_ID);
	CHECK(CheckRails(tight, *tight.GetSection(line)) <= rules::RAMP_GRADE + 1e-9);
	CHECK_NEAR(w.GetSection(second)->alignment.AtStation(0).pos.y, joint, 1e-6);
	CheckRails(w, *w.GetSection(first));
	CheckRails(w, *w.GetSection(second));
}

TEST(level, TrainsClimbTheRamps)
{
	World w = NewWorld(GameMode::Creative);
	const SectionID id = BuildClimb(w, 0.03);
	REQUIRE(id != INVALID_ID);
	const FacilityID low = Do(w, BuildFacility{{FacilityKind::Depot, id, 50, 1}});
	REQUIRE(low != INVALID_ID);
	const FacilityID high = Do(w, BuildFacility{{FacilityKind::Station, id, 320, 1}});
	REQUIRE(high != INVALID_ID);
	const TrainID train = Do(w, BuyTrain{low, 3});
	REQUIRE(train != INVALID_ID);
	/* The train stands far from here, so this is allowed. Next to the train it is not. */
	const FacilityID top = Do(w, BuildFacility{{FacilityKind::Station, id, 555, 1}});
	REQUIRE(top != INVALID_ID);
	CHECK(!w.Execute(DemolishFacility{low}).Succeeded());
	Do(w, SetOrders{train, {{high, OrderLoad::None, OrderUnload::IfPossible}, {top, OrderLoad::None, OrderUnload::IfPossible}}});
	Do(w, SetTrainRunning{train, true});
	bool seen_high = false, seen_top = false;
	for (int i = 0; i < 12000 && !(seen_high && seen_top); i++) {
		w.Tick();
		seen_high = seen_high || w.GetTrain(train)->at_station == high;
		seen_top = seen_top || w.GetTrain(train)->at_station == top;
	}
	CHECK(seen_high);
	CHECK(seen_top);
	std::string error;
	CHECK(UnpackWorld(PackWorld(w), error) != nullptr);
}
