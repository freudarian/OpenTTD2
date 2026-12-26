/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */


/** @file mechanics_tests.cpp Tests of industries, news, money and subsidies over the years. */

#include "sim/industry_sites.h"
#include "sim/save.h"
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
