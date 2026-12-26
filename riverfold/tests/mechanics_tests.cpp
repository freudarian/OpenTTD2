/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */


/** @file mechanics_tests.cpp Tests of industries, news, money and subsidies over the years. */

#include "sim/industry_sites.h"
#include "sim/map_plan.h"
#include "sim/save.h"
#include "sim/save_mechanics.h"
#include "sim/world.h"
#include "test.h"

#include <set>

using namespace rf;

/** Save, load, and compare. */
static void CheckSave(const World &w)
{
	std::string error;
	const auto loaded = UnpackWorld(PackWorld(w), error);
	REQUIRE(loaded != nullptr);
	CHECK(loaded->Hash() == w.Hash());
}

static void Pass(World &w, uint64_t steps)
{
	for (uint64_t i = 0; i < steps; i++) w.Tick();
}

TEST(mechanics, industry_table_is_complete)
{
	for (size_t k = 0; k < INDUSTRY_KINDS; k++) {
		const IndustryKind kind = static_cast<IndustryKind>(k);
		const std::vector<Building> parts = IndustryBuildings(kind, "Name", "Place", {1000, 1000}, 0.7);
		REQUIRE(!parts.empty());
		CHECK_NEAR(Distance(parts[0].pos, {1000, 1000}), 0, 1e-9);
		CHECK(IndustryRadius(kind) < 100);
		for (const Building &b : parts) CHECK(Distance(b.pos, {1000, 1000}) < IndustryRadius(kind));
		/* Every cargo that is used up has a place to come from, and every product has a store. */
		const Industry industry = MakeIndustry(kind, 0);
		for (const auto &i : GetIndustrySpec(kind).inputs) CHECK(i.result == CargoType::End || industry.Output(i.result) != nullptr);
	}
}

TEST(mechanics, industries_open_and_close)
{
	World a(7, GameMode::Company, {8, 8});
	const size_t before = a.Industries().size();
	Pass(a, 25ull * calendar::YEAR);
	std::set<IndustryKind> kinds;
	size_t closed = 0;
	for (const Industry &i : a.Industries()) {
		if (i.closed) {
			closed++;
			CHECK(a.Buildings()[i.building].pos.x < 0);
		} else {
			kinds.insert(i.kind);
			for (uint32_t b : i.buildings) {
				const Building &building = a.Buildings()[b];
				CHECK(a.Ground().Contains(building.pos));
				CHECK(a.IsLocked(a.Ground().Index(static_cast<int>(building.pos.x / 2), static_cast<int>(building.pos.z / 2))));
			}
		}
	}
	std::printf("    %zu industries became %zu, %zu closed, %zu kinds, %zu news items\n", before, a.Industries().size() - closed, closed, kinds.size(), a.News().size());
	for (size_t i = a.News().size() - std::min<size_t>(a.News().size(), 12); i < a.News().size(); i++) std::printf("    %d: %s\n", DateOf(a.News()[i].tick).year, NewsText(a, a.News()[i]).c_str());
	CHECK(a.Industries().size() > before);
	CHECK(kinds.size() >= 5);
	CheckSave(a);
}

TEST(mechanics, same_seed_gives_the_same_industries)
{
	World a(11, GameMode::Company, {4, 4}), b(11, GameMode::Company, {4, 4});
	Pass(a, 5ull * calendar::YEAR);
	Pass(b, 5ull * calendar::YEAR / 2);
	std::string error;
	auto c = UnpackWorld(PackWorld(b), error);
	REQUIRE(c != nullptr);
	Pass(*c, 5ull * calendar::YEAR - 5ull * calendar::YEAR / 2);
	CHECK(a.Hash() == c->Hash());
}

TEST(mechanics, a_company_founds_an_industry)
{
	World w(3, GameMode::Creative, {4, 4});
	CHECK(!w.Execute(BuildIndustry{IndustryKind::CoalMine, {2000, 2000}, 0}).Succeeded());
	CHECK(!w.Execute(BuildIndustry{IndustryKind::Factory, {-50, 2000}, 0}).Succeeded());
	CommandResult r;
	Vec2 at;
	for (double x = 300; x < 3800 && r.id == INVALID_ID; x += 90) {
		for (double z = 300; z < 3800 && r.id == INVALID_ID; z += 90) {
			at = {x, z};
			r = w.Execute(BuildIndustry{IndustryKind::Factory, at, 0.3});
		}
	}
	REQUIRE(r.id != INVALID_ID);
	CHECK(w.Industries()[r.id].kind == IndustryKind::Factory);
	CHECK(w.News().back().type == NewsType::IndustryOpens);
	CHECK(w.News().back().link.id == r.id);
	CHECK(!w.Execute(BuildIndustry{IndustryKind::Factory, at, 0.3}).Succeeded());
	/* Raw industries need the setting. */
	CHECK(w.Execute(ChangeSetting{SettingID::RawIndustries, 2}).Succeeded());
	bool found = false;
	for (int i = 0; i < 20 && !found; i++) found = w.Execute(ProspectIndustry{IndustryKind::CoalMine}).id != INVALID_ID;
	CHECK(found);
	CheckSave(w);
}

static bool IsLedgerRight(const World &w)
{
	for (const Company &c : w.Companies()) {
		Money sum = c.loan;
		for (Money total : c.totals) sum += total;
		if (sum != c.money) return false;
	}
	return true;
}

TEST(mechanics, loans_and_interest)
{
	World w;
	CHECK(w.GetCompany(1).loan == World::START_MONEY);
	CHECK(w.Execute(BorrowMoney{}).Succeeded());
	CHECK(w.Balance() == World::START_MONEY + rules::LOAN_STEP);
	CHECK(w.Execute(BorrowMoney{LoanChoice::Most}).Succeeded());
	CHECK(w.GetCompany(1).loan == w.MostToBorrow());
	CHECK(!w.Execute(BorrowMoney{}).Succeeded());
	CHECK(!w.Execute(RepayMoney{LoanChoice::Amount, 1000}).Succeeded());
	CHECK(w.Execute(RepayMoney{LoanChoice::Amount, 3000000}).Succeeded());
	Pass(w, calendar::YEAR);
	/* Two per cent a year. */
	CHECK(w.GetCompany(1).Total(LedgerKind::LoanInterest) == -6000000 * 2 / 100);
	CHECK(w.GetCompany(1).Total(LedgerKind::Other) == -12 * rules::COMPANY_FEE);
	CHECK(w.GetCompany(1).quarters.size() == 4);
	CHECK(w.Execute(BorrowMoney{}).Succeeded());
	CHECK(w.Execute(RepayMoney{LoanChoice::Most}).Succeeded());
	CHECK(w.GetCompany(1).loan == 250000);
	CHECK(IsLedgerRight(w));
	CheckSave(w);
}

TEST(mechanics, companies_give_and_go_bankrupt)
{
	World w;
	const CompanyID rival = static_cast<CompanyID>(w.Execute(FoundCompany{"Willow Lines"}, 0).id);
	const CompanyID robot = static_cast<CompanyID>(w.Execute(FoundCompany{"Clockwork Rail", true}, 0).id);
	REQUIRE(rival == 2 && robot == 3);
	CHECK(w.GetCompany(2).colour != w.GetCompany(3).colour);
	CHECK(!w.Execute(GiveMoney{rival, 1000}).Succeeded());
	/* The rival has a track and a station, and spends more than any bank lends. */
	CHECK(w.Execute(ChangeSetting{SettingID::MaxLoan, 60000000}).Succeeded());
	CHECK(w.Execute(BorrowMoney{LoanChoice::Most}, rival).Succeeded());
	const uint32_t track = w.Execute(BuildTrack{{{{{370, 1440}, 27}, {{640, 1440}, 25, 160}, {{790, 1320}, 20}}}}, rival).id;
	REQUIRE(track != INVALID_ID);
	CHECK(w.Execute(BuildFacility{{FacilityKind::Station, track, 130, 1}}, rival).Succeeded());
	uint32_t factory = INVALID_ID;
	for (double x = 200; x < 1900 && factory == INVALID_ID; x += 40) {
		for (double z = 100; z < 1900 && factory == INVALID_ID; z += 40) factory = w.Execute(BuildIndustry{IndustryKind::Factory, {x, z}, 0}, rival).id;
	}
	REQUIRE(factory != INVALID_ID);
	CHECK(w.Industries()[factory].founder == rival);
	CHECK(w.Execute(ChangeSetting{SettingID::MaxLoan, 3000000}).Succeeded());
	std::set<NewsType> seen;
	bool offered = false;
	for (int month = 1; month <= 10; month++) {
		CHECK(!w.GetCompany(rival).gone);
		Pass(w, calendar::MONTH / 2);
		if (month == 8) CheckSave(w);
		Pass(w, calendar::MONTH / 2);
		for (const NewsItem &n : w.News()) {
			seen.insert(n.type);
			offered |= n.type == NewsType::CompanyForSale && n.company == rival && n.other == FIRST_COMPANY;
		}
	}
	CHECK(offered);
	CHECK(seen.contains(NewsType::CompanyInTrouble) && seen.contains(NewsType::CompanyForSale) && seen.contains(NewsType::CompanyBankrupt));
	CHECK(w.GetCompany(rival).gone);
	CHECK(w.CountCompanies() == 2);
	CHECK(w.Sections().empty() && w.Facilities().empty());
	CHECK(w.Industries()[factory].founder == 0);
	CHECK(IsLedgerRight(w));
	CheckSave(w);
}

TEST(mechanics, a_subsidy_pays_more)
{
	/* The same business with and without a subsidy. */
	Money income[2] = {};
	for (int with : {0, 1}) {
		World w;
		const uint32_t farm = w.Industries()[0].kind == IndustryKind::Farm ? 0 : 1;
		if (with == 1) MechanicsAccess::OpenSubsidies(w).push_back({CargoType::Grain, {SourceKind::Industry, farm}, {SourceKind::Industry, 1 - farm}});
		const uint32_t line = w.Execute(BuildTrack{{{{{370, 1440}, 27}, {{640, 1440}, 25, 160}, {{790, 1320}, 20}, {{870, 1010}, 16, 160}, {{1240, 1125}, 15}}}}).id;
		REQUIRE(line != INVALID_ID);
		const double length = w.GetSection(line)->alignment.Length();
		const uint32_t depot = w.Execute(BuildFacility{{FacilityKind::Depot, line, 45, -1}}).id;
		const uint32_t from = w.Execute(BuildFacility{{FacilityKind::Station, line, 130, 1}}).id;
		const uint32_t to = w.Execute(BuildFacility{{FacilityKind::Station, line, length - 105, -1}}).id;
		const uint32_t train = w.Execute(BuyTrain{depot, 3}).id;
		REQUIRE(train != INVALID_ID);
		CHECK(w.Execute(SetOrders{train, {{from, OrderLoad::Full}, {to, OrderLoad::None}}}).Succeeded());
		CHECK(w.Execute(SetTrainRunning{train, true}).Succeeded());
		for (int i = 0; i < 20000 && w.GetCompany(1).deliveries.empty(); i++) w.Tick();
		REQUIRE(!w.GetCompany(1).deliveries.empty());
		income[with] = w.GetCompany(1).deliveries[0].income;
		if (with == 0) continue;
		CHECK(w.Subsidies().size() == 1 && w.Subsidies()[0].company == FIRST_COMPANY);
		Pass(w, calendar::YEAR * 2);
		/* It ends after a year, and the same offer can come again. */
		CHECK(std::any_of(w.News().begin(), w.News().end(), [](const NewsItem &n) { return n.type == NewsType::SubsidyEnds; }));
		CHECK(w.GetCompany(1).quarters[0].performance > 0);
		std::printf("    performance %u, value %lld, profit of the train last year %lld\n", w.GetCompany(1).quarters[0].performance, static_cast<long long>(w.GetCompany(1).quarters[0].value), static_cast<long long>(w.GetTrainResult(train).last_year));
		for (const NewsItem &n : w.News()) std::printf("    %s\n", NewsText(w, n).c_str());
		CheckSave(w);
		/* As soon as the train is out of it. */
		bool gone = false;
		for (int i = 0; i < 4000 && !gone; i++) {
			gone = w.Execute(DemolishFacility{from}).Succeeded();
			w.Tick();
		}
		CHECK(gone);
		Pass(w, calendar::DAY);
		for (const NewsItem &n : w.News()) CHECK(n.link.kind != NewsLinkKind::Station || n.link.id != from);
	}
	CHECK(income[1] == income[0] * 3);
}

TEST(mechanics, recession_and_inflation)
{
	World w(5);
	CHECK(w.Execute(ChangeSetting{SettingID::Recessions, 1}).Succeeded());
	CHECK(w.Execute(ChangeSetting{SettingID::Inflation, 1}).Succeeded());
	CHECK(!w.Execute(ChangeSetting{SettingID::Interest, 9}).Succeeded());
	int bad_months = 0;
	for (int month = 0; month < 50 * 12; month++) {
		Pass(w, calendar::MONTH);
		bad_months += w.IsInRecession();
	}
	CHECK(bad_months >= 9 && bad_months <= 40);
	/* Two per cent a year for fifty years. */
	CHECK_NEAR(static_cast<double>(w.Inflated(1000)), 2690, 60);
	CheckSave(w);
}

TEST(mechanics, headquarters_and_industries_of_a_sold_company)
{
	World w;
	const CompanyID robot = static_cast<CompanyID>(w.Execute(FoundCompany{"Clockwork Rail", true}, 0).id);
	const uint32_t track = w.Execute(BuildTrack{{{{{370, 1440}, 27}, {{640, 1440}, 25, 160}, {{790, 1320}, 20}}}}, robot).id;
	REQUIRE(track != INVALID_ID);
	const uint32_t station = w.Execute(BuildFacility{{FacilityKind::Station, track, 130, 1}}, robot).id;
	REQUIRE(station != INVALID_ID);
	uint32_t office = INVALID_ID;
	for (double x = 100; x < 1900 && office == INVALID_ID; x += 50) office = w.Execute(BuildHeadquarters{{x, 1800}, 0}, robot).id;
	REQUIRE(office != INVALID_ID);
	CHECK(w.Buildings()[office].kind == BuildingKind::Headquarters);
	/* A station beside a big headquarters takes passengers and mail. */
	Facility beside;
	beside.pos = w.Buildings()[office].pos;
	CHECK(w.AcceptedCargo(beside) == 0);
	CheckSave(w);
	const Money price = w.TakeoverPrice(robot);
	CHECK(!w.Execute(BuyCompany{robot}).Succeeded());
	const CommandResult r = w.Execute(BorrowMoney{LoanChoice::Most});
	CHECK(r.Succeeded());
	CHECK(w.Execute(BuyCompany{robot, true}).cost == price);
	CHECK(w.GetCompany(robot).gone);
	CHECK(w.Facilities().at(station).owner == FIRST_COMPANY);
	CHECK(w.GetSection(track)->owner == FIRST_COMPANY);
	CHECK(w.Buildings()[office].pos.x < 0);
	CHECK(!w.Execute(BorrowMoney{}, robot).Succeeded());
	CHECK(w.News().back().type == NewsType::CompanySold);
	CHECK(w.Execute(FoundCompany{"New Lines"}, 0).id == robot);
	Pass(w, 100);
	CheckSave(w);
}

/** A farm, a mill, and a train between them. */
struct Business {
	uint32_t depot, from, to, train;
};

static Business OpenBusiness(World &w)
{
	const uint32_t line = w.Execute(BuildTrack{{{{{370, 1440}, 27}, {{640, 1440}, 25, 160}, {{790, 1320}, 20}, {{870, 1010}, 16, 160}, {{1240, 1125}, 15}}}}).id;
	Business b{};
	CHECK(line != INVALID_ID);
	const double length = w.GetSection(line)->alignment.Length();
	b.depot = w.Execute(BuildFacility{{FacilityKind::Depot, line, 45, -1}}).id;
	b.from = w.Execute(BuildFacility{{FacilityKind::Station, line, 130, 1}}).id;
	b.to = w.Execute(BuildFacility{{FacilityKind::Station, line, length - 105, -1}}).id;
	b.train = w.Execute(BuyTrain{b.depot, 3}).id;
	CHECK(b.train != INVALID_ID);
	CHECK(w.Execute(SetOrders{b.train, {{b.from, OrderLoad::Full}, {b.to, OrderLoad::None}}}).Succeeded());
	return b;
}

TEST(mechanics, models_come_and_go)
{
	World w(3);
	for (size_t k = 0; k < VEHICLE_KINDS; k++) {
		const VehicleKind kind = static_cast<VehicleKind>(k);
		const VehicleSpec &spec = GetVehicleSpec(kind);
		CHECK((spec.length > spec.bogie_spacing && spec.mass > 0 && spec.price > 0) || kind == VehicleKind::MailHold);
		CHECK(spec.IsEngine() == (spec.power > 0 || IsAircraft(kind)));
		/* In 1950, with a grain wagon for every train. */
		CHECK(w.CanBuyModel(kind, 1) == (spec.first_year <= 1950 && spec.IsSoldIn(Climate::Temperate)));
	}
	const Business b = OpenBusiness(w);
	CHECK(!w.Execute(BuyTrain{b.depot, 1, VehicleKind::Falcon}).Succeeded());
	std::set<VehicleKind> offered, sold;
	/* An offer lasts for twenty days. */
	for (int i = 0; i < 45 * 24; i++) {
		Pass(w, calendar::MONTH / 2);
		for (size_t k = 0; k < VEHICLE_KINDS; k++) {
			const VehicleKind kind = static_cast<VehicleKind>(k);
			const VehicleModel &m = w.Model(kind);
			if (m.stage == ModelStage::ForSale) sold.insert(kind);
			if (m.stage != ModelStage::Preview || m.offered_to != 1) continue;
			CHECK(!w.CanBuyModel(kind, 1));
			CHECK(w.Execute(AcceptPreview{kind}).Succeeded());
			CHECK(w.CanBuyModel(kind, 1));
			offered.insert(kind);
		}
	}
	std::printf("    %zu models were offered first, %zu were for sale\n", offered.size(), sold.size());
	CHECK(!offered.empty());
	/* The game is in 1995 now. */
	for (size_t k = 0; k < VEHICLE_KINDS; k++) {
		const VehicleKind kind = static_cast<VehicleKind>(k);
		const VehicleSpec &spec = GetVehicleSpec(kind);
		if (spec.first_year < 1990) CHECK(sold.contains(kind) == spec.IsSoldIn(Climate::Temperate));
	}
	CHECK(w.Model(VehicleKind::Wren).stage == ModelStage::Retired);
	CHECK(w.CanBuyModel(VehicleKind::Locomotive, 1) && w.CanBuyModel(VehicleKind::CoalWagon, 1));
	CheckSave(w);
}

TEST(mechanics, trains_change_in_a_depot)
{
	World w;
	const Business b = OpenBusiness(w);
	const Money before = w.Balance();
	CHECK(w.Execute(BuyVehicles{b.train, VehicleKind::CoalWagon}).Succeeded());
	CHECK(before - w.Balance() == GetVehicleSpec(VehicleKind::CoalWagon).price);
	CHECK(!w.Execute(BuyVehicles{b.train, VehicleKind::CoalWagon}).Succeeded()); // Too long.
	CHECK(w.Execute(SellVehicle{b.train, 1}).Succeeded());
	CHECK(!w.Execute(SellVehicle{b.train, 0}).Succeeded());
	CHECK(w.Execute(MoveVehicle{b.train, 3, 1}).Succeeded());
	CHECK(!w.Execute(MoveVehicle{b.train, 0, 2}).Succeeded());
	const Train &t = *w.GetTrain(b.train);
	CHECK(t.vehicles.size() == 4 && t.vehicles[1].kind == VehicleKind::CoalWagon);
	CHECK(w.DepotOf(t) == b.depot);
	Money value = 0;
	for (const Vehicle &v : t.vehicles) value += v.life.value;
	CHECK(t.value == value);
	CHECK(w.Execute(RenameTrain{b.train, "Night Harvest"}).Succeeded());
	CHECK(w.Execute(RenameModel{VehicleKind::Heron, "Grey Lady"}).Succeeded());
	CHECK(!w.Execute(RenameModel{VehicleKind::Wren, "Grey Lady"}).Succeeded());
	CHECK(w.ModelName(VehicleKind::Heron) == "Grey Lady");
	CHECK(IsLedgerRight(w));
	CheckSave(w);
	CHECK(w.Execute(SetTrainRunning{b.train, true}).Succeeded());
	Pass(w, 200);
	CHECK(!w.Execute(SellVehicle{b.train, 1}).Succeeded());
}

TEST(mechanics, breakdowns_and_service)
{
	uint32_t trips[4] = {};
	for (int run = 0; run < 4; run++) {
		World w;
		const Business b = OpenBusiness(w);
		CHECK(w.Execute(ChangeSetting{SettingID::Breakdowns, run == 0 ? 0 : run == 1 ? 1 : 2}).Succeeded());
		if (run == 3) CHECK(w.Execute(SetServiceDays{b.train, 0}).Succeeded());
		CHECK(w.Execute(SetTrainRunning{b.train, true}).Succeeded());
		const Train &t = *w.GetTrain(b.train);
		uint32_t stops = 0, services = 0, lowest = 0xFFFF;
		for (uint64_t i = 0; i < 6ull * calendar::YEAR; i++) {
			const TrainLife before = t.life;
			w.Tick();
			if (before.broken_for == 0 && t.life.broken_for > 0) stops++;
			if (before.serviced != t.life.serviced) services++;
			lowest = std::min<uint32_t>(lowest, t.vehicles[0].life.reliability);
		}
		trips[run] = t.trips;
		std::printf("    breakdowns %d: %u trips, %u breakdowns, %u services, reliability at least %u%%\n", run, t.trips, stops, services, lowest * 100 / 0xFFFF);
		CHECK((stops == 0) == (run == 0));
		CHECK((services == 0) == (run == 0 || run == 3));
		CHECK(t.running);
		CheckSave(w);
	}
	CHECK(trips[0] > trips[2] && trips[2] > trips[3]);
}

TEST(mechanics, old_trains_are_renewed)
{
	World w;
	const Business b = OpenBusiness(w);
	CHECK(!w.Execute(ReplaceModel{{VehicleKind::Locomotive, VehicleKind::CoalWagon}}).Succeeded());
	CHECK(!w.Execute(ReplaceModel{{VehicleKind::GrainWagon, VehicleKind::CoalWagon}}).Succeeded());
	CHECK(w.Execute(SetTrainRunning{b.train, true}).Succeeded());
	const Train &t = *w.GetTrain(b.train);
	Pass(w, 19ull * calendar::YEAR);
	CHECK(t.vehicles[0].life.built == 0);
	CHECK(w.Execute(BorrowMoney{LoanChoice::Most}).Succeeded());
	Pass(w, 3ull * calendar::YEAR);
	CHECK(t.vehicles[0].life.built > 20ull * calendar::YEAR);
	CHECK(t.vehicles[1].life.built == 0);
	/* Another model takes over at the next service. */
	CHECK(w.Execute(ReplaceModel{{VehicleKind::Locomotive, VehicleKind::Osprey}}).Succeeded());
	Pass(w, calendar::YEAR);
	CHECK(t.vehicles[0].kind == VehicleKind::Osprey);
	CHECK(t.vehicles.size() == 4);
	for (const NewsItem &n : w.News()) {
		if (GetNewsGroup(n, 1) == NewsGroup::Advice || GetNewsGroup(n, 1) == NewsGroup::NewVehicles) std::printf("    %d: %s\n", DateOf(n.tick).year, NewsText(w, n).c_str());
	}
	CHECK(IsLedgerRight(w));
	CheckSave(w);
}

TEST(mechanics, industries_change_on_a_generated_map)
{
	World w(9, GameMode::Company, {8, 8}, MapSettings{});
	const size_t before = w.CountIndustries();
	const size_t listed = w.Industries().size();
	Pass(w, 10ull * calendar::YEAR);
	for (size_t i = listed; i < w.Industries().size(); i++) {
		const Industry &industry = w.Industries()[i];
		if (!industry.closed) CHECK(w.GetLand().Plan()->SiteScore(industry.kind, industry.pos).has_value());
	}
	std::printf("    %zu industries became %u, %zu opened, %zu subsidies\n", before, w.CountIndustries(), w.Industries().size() - listed, w.Subsidies().size());
	CHECK(w.Industries().size() > listed);
	CheckSave(w);
}

/** Runs until the train has made some more trips. */
static bool RunTrips(World &w, uint32_t train, uint32_t trips, int limit = 60000)
{
	const uint32_t goal = w.GetTrain(train)->trips + trips;
	for (int i = 0; i < limit && w.GetTrain(train)->trips < goal; i++) w.Tick();
	return w.GetTrain(train)->trips >= goal;
}

TEST(mechanics, lists_of_orders)
{
	World w;
	const Business b = OpenBusiness(w);
	const uint32_t line = w.Execute(BuildTrack{{{{{300, 300}, 20}, {{700, 300}, 20}}}}).id;
	REQUIRE(line != INVALID_ID);
	const uint32_t depot = w.Execute(BuildFacility{{FacilityKind::Depot, line, 100, 1}}).id;
	REQUIRE(depot != INVALID_ID);
	const uint32_t copy = w.Execute(CloneTrain{b.train, depot, true}).id;
	REQUIRE(copy != INVALID_ID);
	const Train &t = *w.GetTrain(b.train), &c = *w.GetTrain(copy);
	CHECK(c.orders == t.orders && c.sharing == t.sharing && c.sharing != 0);

	Order skip;
	skip.kind = OrderKind::Conditional;
	skip.condition = OrderCondition::Load;
	skip.comparator = OrderComparator::More;
	skip.value = 50;
	skip.jump = 1;
	CHECK(w.Execute(InsertOrder{copy, 0, skip}).Succeeded());
	CHECK(t.orders.size() == 3 && t.orders[0].jump == 2 && t.orders == c.orders);
	CHECK(t.current_order == 0);
	CHECK(w.Execute(MoveOrder{b.train, 2, 0}).Succeeded());
	CHECK(t.orders[1].kind == OrderKind::Conditional && t.orders[1].jump == 0 && t.orders[0].station == b.to);
	skip.value = 101;
	CHECK(!w.Execute(ChangeOrder{b.train, 1, skip}).Succeeded());
	CHECK(w.Execute(DeleteOrder{b.train, 1}).Succeeded());
	CHECK(t.orders.size() == 2 && c.orders.size() == 2);
	CHECK(w.Execute(CopyOrders{copy, INVALID_ID, false}).Succeeded());
	CHECK(w.Execute(DeleteOrder{copy, 0}).Succeeded());
	CHECK(t.orders.size() == 2 && c.orders.size() == 1);
	CHECK(w.Execute(CopyOrders{copy, b.train, true}).Succeeded());

	/* Groups, and a rule that only counts for one of them. */
	const uint32_t north = w.Execute(CreateGroup{"North"}).id;
	const uint32_t coast = w.Execute(CreateGroup{"Coast", north}).id;
	TrainGroup changed = w.Groups().at(north);
	changed.colour = 9;
	CHECK(w.Execute(ChangeGroup{north, changed}).Succeeded());
	changed.parent = coast;
	CHECK(!w.Execute(ChangeGroup{north, changed}).Succeeded());
	CHECK(w.Execute(AddToGroup{b.train, coast, true}).Succeeded());
	CHECK(t.group == coast && c.group == coast && w.IsInGroup(coast, north));
	CHECK(w.ColourOf(t) == 9);
	CHECK(w.Execute(ReplaceModel{{VehicleKind::Locomotive, VehicleKind::Heron, false, coast}}).Succeeded());
	CheckSave(w);

	/* The station is gone, and so are its orders. */
	CHECK(w.Execute(DemolishFacility{b.to}).Succeeded());
	w.Tick();
	CHECK(t.orders.size() == 1 && c.orders.size() == 1);
	CHECK(w.Execute(DeleteGroup{north}).Succeeded());
	CHECK(w.Groups().empty() && t.group == 0 && w.GetCompany(1).replacements.empty());
	CheckSave(w);
}

TEST(mechanics, depot_orders_and_conditions)
{
	World w;
	const Business b = OpenBusiness(w);
	CHECK(w.Execute(ChangeSetting{SettingID::Breakdowns, 0}).Succeeded());
	const Train &t = *w.GetTrain(b.train);
	Order depot;
	depot.kind = OrderKind::Depot;
	CHECK(w.Execute(InsertOrder{b.train, 2, depot}).Succeeded());
	CHECK(w.Execute(SetTrainRunning{b.train, true}).Succeeded());
	CHECK(RunTrips(w, b.train, 1));
	const uint64_t before = t.life.serviced;
	CHECK(RunTrips(w, b.train, 1));
	CHECK(t.life.serviced > before);

	depot.depot = DepotAction::Stop;
	CHECK(w.Execute(ChangeOrder{b.train, 2, depot}).Succeeded());
	for (int i = 0; i < 20000 && t.running; i++) w.Tick();
	CHECK(!t.running && t.current_order == 0 && w.DepotOf(t) == b.depot);
	CHECK(w.News().back().type == NewsType::TrainInDepot);

	/* A full train skips the depot, and here it is always empty after the mill: so it always stops there. */
	Order skip;
	skip.kind = OrderKind::Conditional;
	skip.jump = 0;
	CHECK(w.Execute(InsertOrder{b.train, 2, skip}).Succeeded());
	CHECK(w.Execute(SetTrainRunning{b.train, true}).Succeeded());
	CHECK(RunTrips(w, b.train, 2));
	CHECK(t.running);
	skip.condition = OrderCondition::Load;
	skip.comparator = OrderComparator::More;
	skip.value = 10;
	CHECK(w.Execute(ChangeOrder{b.train, 2, skip}).Succeeded());
	for (int i = 0; i < 20000 && t.running; i++) w.Tick();
	CHECK(!t.running);
	for (const Order &o : t.orders) std::printf("    %s\n", OrderText(w, o).c_str());
	CheckSave(w);

	/* Conditions that lead nowhere do no harm. */
	Order loop;
	loop.kind = OrderKind::Conditional;
	CHECK(w.Execute(SetOrders{b.train, {loop, {b.from}, {b.to}}}).Succeeded());
	CHECK(w.Execute(SetTrainRunning{b.train, true}).Succeeded());
	Pass(w, 100);
	CHECK(t.status == TrainStatus::NoOrders);
}

TEST(mechanics, a_timetable_keeps_time)
{
	World w;
	const Business b = OpenBusiness(w);
	CHECK(w.Execute(ChangeSetting{SettingID::Breakdowns, 0}).Succeeded());
	const Train &t = *w.GetTrain(b.train);
	CHECK(w.Execute(SetOrders{b.train, {{b.from}, {b.to, OrderLoad::None}}}).Succeeded());
	CHECK(w.Execute(MeasureTimetable{b.train, true}).Succeeded());
	CHECK(w.Execute(SetTrainRunning{b.train, true}).Succeeded());
	for (int i = 0; i < 40000 && t.clock.measuring; i++) w.Tick();
	CHECK(!t.clock.measuring);
	const uint32_t round = TimetableLength(t.orders);
	std::printf("    a round takes %u s: stays %u s and %u s, travels %u s and %u s\n", round / 20, t.orders[0].wait / 20, t.orders[1].wait / 20, t.orders[0].travel / 20, t.orders[1].travel / 20);
	CHECK(round > 0);
	/* With some room in the timetable, the train is on time from then on. */
	CHECK(w.Execute(SetTimetable{b.train, 0, TimetableField::Wait, t.orders[0].wait + 400}).Succeeded());
	CHECK(w.Execute(SetTimetable{b.train, 1, TimetableField::Wait, t.orders[1].wait + 200}).Succeeded());
	std::vector<uint64_t> arrivals;
	uint32_t last = t.at_station;
	for (int i = 0; i < 40000; i++) {
		w.Tick();
		if (t.at_station == b.from && last != b.from) arrivals.push_back(w.TickCount());
		last = t.at_station;
	}
	REQUIRE(arrivals.size() >= 4);
	const uint64_t a = arrivals[arrivals.size() - 1] - arrivals[arrivals.size() - 2];
	std::printf("    planned %u steps, took %llu, late %d\n", TimetableLength(t.orders), static_cast<unsigned long long>(a), t.clock.late);
	CHECK(std::abs(static_cast<int64_t>(a) - static_cast<int64_t>(TimetableLength(t.orders))) <= 40);
	CHECK(std::abs(t.clock.late) < 500);
	CheckSave(w);
	/* A lower speed takes longer. */
	CHECK(w.Execute(SetTimetable{b.train, INVALID_ORDER, TimetableField::TopSpeed, 30}).Succeeded());
	double fastest = 0;
	Pass(w, 1000);
	for (int i = 0; i < 5000; i++) {
		w.Tick();
		fastest = std::max(fastest, t.speed * 3.6);
	}
	CHECK(fastest < 30.01);
}

TEST(mechanics, cargo_changes_trains)
{
	/* A train leaves grain on a platform in the middle, and brings it to the mill later. */
	World w;
	const Business b = OpenBusiness(w);
	CHECK(w.Execute(ChangeSetting{SettingID::Breakdowns, 0}).Succeeded());
	const Train &t = *w.GetTrain(b.train);
	const uint32_t line = w.Facilities().at(b.from).section;
	uint32_t middle = INVALID_ID;
	for (double at = 260; at < 1100 && middle == INVALID_ID; at += 20) middle = w.Execute(BuildFacility{{FacilityKind::Station, line, at, 1}}).id;
	REQUIRE(middle != INVALID_ID);
	CHECK(w.Execute(SetOrders{b.train, {{b.from, OrderLoad::Full}, {middle, OrderLoad::None, OrderUnload::Transfer}}}).Succeeded());
	CHECK(w.Execute(SetTrainRunning{b.train, true}).Succeeded());
	for (int i = 0; i < 40000 && w.Facilities().at(middle).Waiting() < 120; i++) w.Tick();
	CHECK(w.Facilities().at(middle).Waiting() == 120);
	CHECK(w.GetCompany(1).Total(LedgerKind::CargoIncome) == 0);
	const Money share = t.income;
	CHECK(share > 0);
	CheckSave(w);
	CHECK(w.Execute(SetOrders{b.train, {{middle, OrderLoad::Full}, {b.to, OrderLoad::None}}}).Succeeded());
	CHECK(RunTrips(w, b.train, 1));
	const Money paid = w.GetCompany(1).Total(LedgerKind::CargoIncome);
	std::printf("    the first train counts %lld, both together %lld, the company got %lld\n", static_cast<long long>(share), static_cast<long long>(t.income), static_cast<long long>(paid));
	CHECK(t.income == paid);
	/* The way is that from the farm. */
	CHECK(w.GetCompany(1).deliveries[0].origin == b.from);
	CHECK(IsLedgerRight(w));
}

TEST(mechanics, visitors_and_sinking_mines)
{
	MapSettings settings;
	World w(5, GameMode::Creative, {4, 4}, settings);
	CHECK(w.Execute(ChangeSetting{SettingID::Breakdowns, 0}).Succeeded());
	auto count_news = [&w](NewsType type) { return std::count_if(w.News().begin(), w.News().end(), [type](const NewsItem &n) { return n.type == type; }); };

	/* All of them come and go. */
	for (VisitorKind kind : {VisitorKind::Airship, VisitorKind::SmallUfo, VisitorKind::Jet, VisitorKind::Helicopter, VisitorKind::BigUfo}) MechanicsAccess::Send(w, kind);
	const size_t sent = w.Visitors().size();
	CHECK(sent >= 3);
	Pass(w, 500);
	CheckSave(w);
	bool burnt = false;
	for (int i = 0; i < 40000 && !w.Visitors().empty(); i++) {
		w.Tick();
		for (const auto &[id, v] : w.Visitors()) {
			if (v.stage != VisitorStage::Burning) continue;
			burnt = true;
			CHECK(w.Industries()[v.target].unfinished > 0);
		}
	}
	CHECK(w.Visitors().empty());
	CHECK(burnt == (count_news(NewsType::IndustryAttacked) > 0));
	std::printf("    %zu visitors, %ld attacks\n", sent, static_cast<long>(count_news(NewsType::IndustryAttacked)));

	const size_t trees = w.FelledTrees();
	MechanicsAccess::SinkMine(w);
	CHECK((count_news(NewsType::MineSinks) == 1) == (w.CountIndustries(IndustryKind::CoalMine) > 0));
	CHECK(w.FelledTrees() >= trees);
	Pass(w, 10);
	CheckSave(w);
}

TEST(mechanics, disasters_come_by_themselves)
{
	World w;
	Pass(w, 3 * calendar::YEAR);
	CHECK(w.Visitors().empty());
	CHECK(w.Execute(ChangeSetting{SettingID::Disasters, 1}).Succeeded());
	bool seen = false;
	for (uint64_t i = 0; i < 20ull * calendar::YEAR && !seen; i++) {
		w.Tick();
		seen = !w.Visitors().empty();
	}
	CHECK(seen);
}

TEST(mechanics, a_big_ufo_stops_trains_and_tracks_break)
{
	World w;
	const Business b = OpenBusiness(w);
	CHECK(w.Execute(ChangeSetting{SettingID::Breakdowns, 0}).Succeeded());
	CHECK(w.Execute(SetTrainRunning{b.train, true}).Succeeded());
	CHECK(RunTrips(w, b.train, 1));
	MechanicsAccess::Send(w, VisitorKind::BigUfo);
	bool landed = false, stopped = false, hunted = false;
	for (int i = 0; i < 40000 && !w.Visitors().empty(); i++) {
		w.Tick();
		for (const auto &[id, v] : w.Visitors()) {
			landed |= v.stage == VisitorStage::Landed;
			hunted |= v.kind == VisitorKind::UfoHunter && v.stage == VisitorStage::Leaving;
		}
		stopped |= w.GetTrain(b.train)->life.broken_for > 0;
	}
	CHECK(landed && hunted && w.Visitors().empty());
	CHECK(w.News().size() > 0);
	std::printf("    the train %s, and %zu pieces of track are left\n", stopped ? "stopped" : "drove on", w.Sections().size());
	CheckSave(w);

	/* Break the line in the middle. Wait until the train is not there. */
	const size_t before = w.Sections().size();
	for (int i = 0; i < 20000 && w.Sections().size() == before; i++) {
		w.Tick();
		if (i % 100 == 0) MechanicsAccess::Destroy(w, {780, 1100}, {900, 1200});
	}
	CHECK(w.Sections().size() == before + 1);
	Pass(w, 5000);
	CheckSave(w);
	CHECK(w.GetTrain(b.train)->status == TrainStatus::NoRoute);
	/* What is left of it goes away as well. */
	MechanicsAccess::Destroy(w, {0, 0}, {2048, 2048});
	Pass(w, 1000);
	CHECK(w.Facilities().size() == 3);
	CheckSave(w);
}

TEST(mechanics, land_and_signs)
{
	World w;
	const CompanyID other = static_cast<CompanyID>(w.Execute(FoundCompany{"Other Lines"}, 0).id);
	const Money before = w.Balance();
	const CommandResult bought = w.Execute(BuyLand{{600, 1420}, {660, 1460}});
	CHECK(bought.Succeeded());
	CHECK(!w.Plots().empty());
	CHECK(bought.cost == static_cast<Money>(w.Plots().size()) * rules::PLOT_PRICE && w.Balance() == before - bought.cost);
	CHECK(!w.Execute(BuyLand{{600, 1420}, {660, 1460}}, other).Succeeded());
	CHECK(!w.Execute(SellLand{{600, 1420}, {660, 1460}}, other).Succeeded());
	const TrackDraft across{{{{370, 1440}, 27}, {{640, 1440}, 25, 160}, {{790, 1320}, 20}}};
	CHECK(PlanTrack(w, across, other).CanBuild() == false);
	CHECK(PlanTrack(w, across).CanBuild());
	CheckSave(w);
	CHECK(w.Execute(SellLand{{600, 1420}, {660, 1460}}).cost == -bought.cost / 5);
	CHECK(w.Plots().empty());
	CHECK(PlanTrack(w, across, other).CanBuild());

	const uint32_t sign = w.Execute(PlaceSign{{500, 500}, "Build here"}).id;
	CHECK(w.Execute(ChangeSign{sign, "Not here"}, other).Succeeded());
	CHECK(w.Signs().at(sign).owner == other);
	CHECK(w.Execute(MoveSign{sign, {600, 600}}).Succeeded());
	CHECK(!w.Execute(MoveSign{sign, {-5, 600}}).Succeeded());
	CheckSave(w);
	CHECK(w.Execute(ChangeSign{sign, ""}).Succeeded());
	CHECK(w.Signs().empty());
}

TEST(mechanics, the_last_year_and_costly_networks)
{
	World w;
	OpenBusiness(w);
	const NetworkCosts costs = w.GetNetworkCosts(FIRST_COMPANY);
	CHECK(costs.track_pieces > 60 && costs.station_pieces == 10 && costs.Total() > 0);
	std::printf("    a network of %u pieces costs %lld a month\n", costs.track_pieces, static_cast<long long>(costs.Total()));
	CHECK(w.Execute(ChangeSetting{SettingID::EndYear, 1951}).Succeeded());
	CHECK(w.Execute(ChangeSetting{SettingID::CostlyNetworks, 1}).Succeeded());
	CHECK(w.Execute(SetCompanyColour{5, true}).Succeeded());
	Pass(w, calendar::YEAR + 10);
	CHECK(std::count_if(w.News().begin(), w.News().end(), [](const NewsItem &n) { return n.type == NewsType::GameEnds; }) == 1);
	CHECK(w.Ranking().size() == 1 && w.GetCompany(FIRST_COMPANY).second_colour == 5);
	CHECK(std::string(PerformanceTitle(1000)) == "Tycoon of the century" && std::string(PerformanceTitle(0)) == "Shopkeeper");
	/* Without a limit, a company can buy anything. */
	CHECK(!w.CanPay(FIRST_COMPANY, 1000000000));
	CHECK(w.Execute(ChangeSetting{SettingID::InfiniteMoney, 1}).Succeeded());
	CHECK(w.CanPay(FIRST_COMPANY, 1000000000));
	CheckSave(w);
}

static size_t CountFields(const World &w, uint32_t farm)
{
	return static_cast<size_t>(std::count_if(w.Fields().begin(), w.Fields().end(), [farm](const FarmField &f) { return !f.gone && f.industry == farm; }));
}

TEST(mechanics, fields_ripen_and_disappear)
{
	World w(9, GameMode::Creative, {8, 8}, MapSettings{});
	const size_t first = w.GetLand().Fields().size();
	REQUIRE(first > 20 && w.Fields().size() == first);
	/* The squares around a farm are those of the map. */
	const FarmField &some = w.Fields()[0];
	const Industry &farm = w.Industries()[some.industry];
	Dice dice = FarmLand::DiceFor(w.GetLand().Seed(), farm.pos);
	const FarmLand squares(dice, farm.pos, w.Buildings()[farm.building].heading, w.GetLand().GetClimate());
	double nearest = 1e9;
	for (int row = 0; row < FarmLand::SIDE; row++) {
		for (int column = 0; column < FarmLand::SIDE; column++) nearest = std::min(nearest, Distance(squares.FieldOn(column, row).corners[0], some.corners[0]));
	}
	CHECK(nearest < 0.01);

	/* Each crop stays for 8 periods. */
	const uint8_t crop = some.crop;
	Pass(w, FarmField::PERIODS * rules::INDUSTRY_TICKS);
	CHECK(w.Fields()[0].crop == (crop + 1) % FarmField::CROPS);

	/* A track through a field costs more. */
	const Vec2 middle = w.Fields()[0].Middle();
	CHECK(w.FieldAt(middle) != nullptr && FieldsUnder(w, middle, 0, {5, 5}) > 99);
	const int bx = static_cast<int>(middle.x / 128), bz = static_cast<int>(middle.z / 128);
	CHECK(w.ViewGround(bx, bz, bx, bz).CoverAt(middle) == GroundCover::Field);

	/* A new farm ploughs its own land. */
	CHECK(w.Execute(ChangeSetting{SettingID::RawIndustries, 1}).Succeeded());
	CommandResult r;
	for (double x = 600; x < 7600 && r.id == INVALID_ID; x += 230) {
		for (double z = 600; z < 7600 && r.id == INVALID_ID; z += 230) r = w.Execute(BuildIndustry{IndustryKind::Farm, {x, z}, 0.4});
	}
	REQUIRE(r.id != INVALID_ID);
	const size_t start = CountFields(w, r.id);
	CHECK(start > 0);
	CheckSave(w);
	Pass(w, 3ull * calendar::YEAR);
	std::printf("    %zu fields on the map, and a new farm has %zu, and %zu three years later\n", first, start, CountFields(w, r.id));
	CHECK(w.Industries()[r.id].closed || CountFields(w, r.id) >= start);
	for (size_t i = 0; i < w.Fields().size(); i++) {
		for (size_t j = 0; j < i; j++) {
			if (!w.Fields()[i].gone && !w.Fields()[j].gone) CHECK(!IsIn(w.Fields()[i], w.Fields()[j].Middle()));
		}
	}

	/* Without the farm, the last harvest is the end. */
	const std::vector<FarmField> before = w.Fields();
	if (!w.Industries()[r.id].closed) MechanicsAccess::Close(w, r.id);
	CheckSave(w);
	Pass(w, (FarmField::CROPS + 1ull) * FarmField::PERIODS * rules::INDUSTRY_TICKS);
	for (size_t i = 0; i < before.size(); i++) {
		if (!before[i].gone && before[i].industry == r.id) CHECK(w.Fields()[i].gone || w.Fields()[i].industry != FarmField::NO_FARM);
	}
	CheckSave(w);
}

TEST(mechanics, costs_and_limits_can_be_set)
{
	World w;
	const Money price = w.ModelPrice(VehicleKind::GrainWagon);
	const Money building = w.ConstructionPrice(10000), running = w.RunningPrice(10000);
	CHECK(w.Execute(ChangeSetting{SettingID::ConstructionCosts, 0}).Succeeded());
	CHECK(w.Execute(ChangeSetting{SettingID::RunningCosts, 2}).Succeeded());
	CHECK(w.ConstructionPrice(10000) < building && w.RunningPrice(10000) > running && w.ModelPrice(VehicleKind::GrainWagon) < price);

	/* Half of the cargo comes from the farm. */
	World half(1), full(1);
	CHECK(half.Execute(ChangeSetting{SettingID::IndustryCargo, 50}).Succeeded());
	Pass(half, calendar::MONTH);
	Pass(full, calendar::MONTH);
	auto made = [](const World &world) {
		const Industry &farm = *std::find_if(world.Industries().begin(), world.Industries().end(), [](const Industry &i) { return i.kind == IndustryKind::Farm; });
		return farm.outputs[0].total - rules::STORE_START;
	};
	const uint32_t less = made(half), all = made(full);
	std::printf("    the farm made %u and %u\n", less, all);
	CHECK(less > 0 && less * 3 < all * 2);
	CHECK(w.Execute(ChangeSetting{SettingID::MaxTrains, 0}).Succeeded());
	CheckSave(w);
}

TEST(mechanics, a_fleet_and_its_looks)
{
	World w;
	const Business b = OpenBusiness(w);
	const uint32_t second = w.Execute(BuyTrain{b.depot, 2}).id;
	REQUIRE(second != INVALID_ID);
	/* A train with its own choice does not follow the company. */
	CHECK(w.Execute(SetServiceDays{second, 90}).Succeeded());
	CHECK(w.Execute(SetCompanyServiceDays{false, 200}).Succeeded());
	CHECK(!w.Execute(SetCompanyServiceDays{false, 3}).Succeeded());
	CHECK(w.GetTrain(b.train)->life.service_days == 200 && w.GetTrain(second)->life.service_days == 90);
	CHECK(w.Execute(SetServiceDays{second, 0, false}).Succeeded());
	CHECK(w.GetTrain(second)->life.service_days == 200);
	CHECK(!w.Execute(SetCompanyServiceDays{false, 95, true}).Succeeded());
	CHECK(w.Execute(SetCompanyServiceDays{false, 50, true}).Succeeded());
	CHECK(w.GetTrain(second)->life.service_percent == 50 && w.GetTrain(second)->life.service_days == 200);
	CHECK(w.Execute(SetServiceDays{second, 20, true, true}).Succeeded());
	CHECK(w.GetTrain(second)->life.service_percent == 20 && w.GetTrain(b.train)->life.service_percent == 50);

	const uint32_t group = w.Execute(CreateGroup{"Grain"}).id;
	CHECK(w.Execute(AddToGroup{second, group}).Succeeded());
	CHECK(w.Execute(SetPaint{PaintScheme::FreightWagon, {7, 8}}).Succeeded());
	CHECK(!w.Execute(SetPaint{PaintScheme::Bus, {16, 0}}).Succeeded());
	const Company &c = w.GetCompany(FIRST_COMPANY);
	CHECK(w.PaintOf(*w.GetTrain(second), 0).colour == c.colour && w.PaintOf(*w.GetTrain(second), 1).colour == 7 && w.PaintOf(*w.GetTrain(second), 1).second == 8);
	TrainGroup to = w.Groups().at(group);
	to.second_colour = 3;
	CHECK(w.Execute(ChangeGroup{group, to}).Succeeded());
	CHECK(w.PaintOf(*w.GetTrain(second), 1).colour == 7 && w.PaintOf(*w.GetTrain(second), 1).second == 3);
	CHECK(w.Execute(SetManagerFace{{2, 12345}}).Succeeded());
	CHECK(!w.Execute(SetManagerFace{{ManagerFace::STYLES, 0}}).Succeeded());

	CHECK(w.Execute(RunVehiclesIn{group, true}).Succeeded());
	CHECK(w.GetTrain(second)->running && !w.GetTrain(b.train)->running);
	CHECK(w.Execute(RunVehiclesIn{b.depot, false}).Succeeded());
	CHECK(!w.GetTrain(second)->running);
	CheckSave(w);
	CHECK(w.Execute(RenewVehiclesIn{b.depot}).Succeeded());
	const Money before = w.Balance(), worth = w.GetTrain(b.train)->value + w.GetTrain(second)->value;
	CHECK(w.Execute(SellVehiclesIn{b.depot}).cost == -worth);
	CHECK(w.Trains().empty() && w.Balance() == before + worth && IsLedgerRight(w));
	CHECK(!w.Execute(SellVehiclesIn{b.depot}).Succeeded());
}
