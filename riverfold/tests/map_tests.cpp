/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */


/** @file map_tests.cpp Tests of maps of different sizes. */

#include "sim/save.h"
#include "test.h"

#include <algorithm>
#include <chrono>
#include <set>

using namespace rf;

static double Milliseconds(std::chrono::steady_clock::time_point from)
{
	return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - from).count();
}

TEST(map, EverySizeHasItsPlaces)
{
	std::vector<int> sizes(MAP_SIZES.begin(), MAP_SIZES.end());
	sizes.push_back(64);
	for (int side : sizes) {
		const auto start = std::chrono::steady_clock::now();
		const World w(1, GameMode::Company, {side, side});
		const double ms = Milliseconds(start);
		int farms = 0, mills = 0;
		std::set<std::string> names;
		for (const Industry &i : w.Industries()) {
			(i.kind == IndustryKind::Farm ? farms : mills)++;
			CHECK(names.insert(IndustryName(w, i)).second);
		}
		std::printf("    %d km: %d farms, %d mills, %d buildings, made in %.0f ms\n", side, farms, mills, static_cast<int>(w.Buildings().size()), ms);
		CHECK(farms >= side * side / 8 && mills >= side * side / 20 && farms >= 1 && mills >= 1);
		for (const Building &b : w.Buildings()) {
			CHECK(w.Ground().Contains(b.pos));
			CHECK(!w.IsRiver(b.pos));
			for (const Building &other : w.Buildings()) {
				if (&b < &other && Distance(b.pos, other.pos) < b.half_size.z + other.half_size.z + 3) {
					std::printf("    %s touches %s\n", b.name.c_str(), other.name.c_str());
					CHECK(false);
				}
			}
		}
	}
}

TEST(map, RiverBendIsTheSameInEverySize)
{
	const World small(5), large(5, GameMode::Company, {8, 4});
	const Vec2 home = large.GetLand().Home();
	CHECK(home == (Vec2{3072, 1024}));
	int different = 0;
	for (int z = 0; z <= 1024; z += 7) {
		for (int x = 0; x <= 1024; x += 7) {
			if (small.Ground().SampleHeight(x, z) != large.Ground().SampleHeight(x + 1536, z + 512)) different++;
		}
	}
	/* Places nearby may only touch the edge. */
	std::printf("    %d of 21609 samples differ\n", different);
	CHECK(different < 20);
}

TEST(map, LandDoesNotDependOnTheOrder)
{
	const Land land(3, {4, 4});
	const Terrain forward(std::make_shared<Land>(3, MapSize{4, 4})), backward(std::make_shared<Land>(3, MapSize{4, 4}));
	std::vector<uint32_t> blocks;
	for (uint32_t b = 0; b < 33 * 33; b += 13) blocks.push_back(b);
	std::vector<std::shared_ptr<const LandBlock>> made;
	for (uint32_t b : blocks) made.push_back(forward.GetBlock(b));
	for (size_t i = blocks.size(); i-- > 0;) {
		const auto other = backward.GetBlock(blocks[i]);
		CHECK(other->heights == made[i]->heights && other->river == made[i]->river && other->trees.size() == made[i]->trees.size());
	}
	/* Single samples give the same as whole blocks. */
	for (int i = 0; i < 2000; i++) {
		const int x = i * 37 % 2049, z = i * 101 % 2049;
		CHECK(land.At(x, z).height == forward.RawHeight(forward.Index(x, z)));
	}
	CHECK_NEAR(forward.PeekHeightAt({1234.5, 3210.7}), forward.HeightAt({1234.5, 3210.7}), 0);
}

TEST(map, LandHasNoCliffs)
{
	const Land land(1, {16, 16});
	int worst = 0;
	for (int z = 0; z < 8192; z += 31) {
		int last = land.At(0, z).height;
		for (int x = 1; x < 8192; x++) {
			const int h = land.At(x, z).height;
			worst = std::max(worst, std::abs(h - last));
			CHECK(h > 5000 && h < 195000);
			last = h;
		}
	}
	for (int x = 0; x < 8192; x += 131) {
		int last = land.At(x, -4000).height;
		for (int z = -3999; z < 12000; z++) {
			const int h = land.At(x, z).height;
			worst = std::max(worst, std::abs(h - last));
			last = h;
		}
	}
	std::printf("    steepest: %.0f%%\n", worst / 20.0);
	CHECK(worst < 3000); // A few river banks are this steep.
}

TEST(map, ForgetsLandThatNobodyChanged)
{
	World w(1, GameMode::Creative, {32, 32});
	const Terrain &t = w.Ground();
	const Vec2 far_away{30000, 31000};
	const double before = t.HeightAt(far_away);
	REQUIRE(w.Execute(TerrainBrush{BrushMode::Raise, far_away, 30, 5}).Succeeded());
	const auto start = std::chrono::steady_clock::now();
	for (uint32_t b = 0; b < 8000; b++) (void)t.GetBlock(b);
	std::printf("    %.2f ms for each block of 128 m\n", Milliseconds(start) / 8000);
	CHECK(t.LoadedBlocks() <= Terrain::MAX_UNCHANGED + 10);
	CHECK_NEAR(t.HeightAt(far_away), before + 5, 0.01);
	CHECK(w.Undo());
	CHECK_NEAR(t.HeightAt(far_away), before, 0);
	CHECK(t.Changes().empty());
}

TEST(map, SavesOnlyChanges)
{
	World w(9, GameMode::Creative, {32, 16});
	CHECK(PackWorld(w).size() < 60000);
	const Vec2 place{21000, 9000};
	REQUIRE(w.Execute(TerrainBrush{BrushMode::Raise, place, 100, 5}).Succeeded());

	/* A straight track through a wood, far from the River Bend. */
	Vec2 wood{};
	for (int i = 0; i < 4000 && wood == Vec2{}; i++) {
		const Vec2 p{2000.0 + i * 61 % 28000, 2000.0 + i * 337 % 12000};
		int trees = 0;
		w.ForTreesIn(w.Ground().BlockOf(static_cast<int>(p.x / 2), static_cast<int>(p.z / 2)), [&trees](TreeID, const Tree &) { trees++; });
		const TrackDraft d{{{p, w.Ground().HeightAt(p) + 1}, {p + Vec2{200, 0}, w.Ground().HeightAt(p + Vec2{200, 0}) + 1}}};
		if (trees > 60 && PlanTrack(w, d).CanBuild()) wood = p;
	}
	REQUIRE(wood != Vec2{});
	REQUIRE(w.Execute(BuildTrack{{{{wood, w.Ground().HeightAt(wood) + 1}, {wood + Vec2{200, 0}, w.Ground().HeightAt(wood + Vec2{200, 0}) + 1}}}}).Succeeded());
	CHECK(w.FelledTrees() > 3);
	const std::vector<uint8_t> data = PackWorld(w);
	std::printf("    %d kB with %d changed samples and %d felled trees\n", static_cast<int>(data.size() / 1024), static_cast<int>(w.Ground().Changes().size()), static_cast<int>(w.FelledTrees()));

	std::string error;
	const std::unique_ptr<World> loaded = UnpackWorld(data, error);
	REQUIRE(loaded != nullptr);
	CHECK(loaded->GetLand().Size() == (MapSize{32, 16}));
	CHECK(loaded->Hash() == w.Hash());
	CHECK(loaded->Ground().Changes() == w.Ground().Changes());
	CHECK(loaded->FelledTrees() == w.FelledTrees());
}

TEST(map, ViewStaysAsItWas)
{
	World w(1, GameMode::Creative, {4, 4});
	const Vec2 p{300, 300};
	const GroundView before = w.ViewGround(0, 0, 4, 4);
	const double height = before.HeightAt(p);
	REQUIRE(w.Execute(TerrainBrush{BrushMode::Raise, p, 20, 3}).Succeeded());
	const GroundView raised = w.ViewGround(0, 0, 4, 4);
	REQUIRE(w.Execute(TerrainBrush{BrushMode::Raise, p, 20, 3}).Succeeded());
	CHECK_NEAR(before.HeightAt(p), height, 0);
	CHECK_NEAR(raised.HeightAt(p), height + 3, 0.01);
	CHECK_NEAR(w.Ground().HeightAt(p), height + 6, 0.01);
	/* The land goes on outside the map. */
	CHECK_NEAR(before.HeightAt({-0.001, 300}), w.Ground().HeightAt({0, 300}), 0.01);
	CHECK(before.HeightAt({-15000, -15000}) > 5);
}
