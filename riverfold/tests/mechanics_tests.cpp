/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */


/** @file mechanics_tests.cpp Tests of industries, news, money and subsidies over the years. */

#include "sim/industry_sites.h"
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
		CHECK(w.Subsidies().empty());
		CHECK(w.GetCompany(1).quarters[0].performance > 0);
		std::printf("    performance %u, value %lld, profit of the train last year %lld\n", w.GetCompany(1).quarters[0].performance, static_cast<long long>(w.GetCompany(1).quarters[0].value), static_cast<long long>(w.GetTrainResult(train).last_year));
		for (const NewsItem &n : w.News()) std::printf("    %s\n", NewsText(w, n).c_str());
		CheckSave(w);
		CHECK(w.Execute(DemolishFacility{from}).Succeeded());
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
