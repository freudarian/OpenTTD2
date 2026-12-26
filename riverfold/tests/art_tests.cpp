/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file art_tests.cpp Tests of the models of buildings. */

#include "test.h"

#include "art/houses.h"
#include "art/industries.h"
#include "art/stations.h"
#include "art/trees.h"
#include "sim/industry_sites.h"
#include "sim/world.h"

#include <chrono>
#include <cstring>

using namespace rf;

static art::Place PlaceFor(uint8_t type)
{
	art::Place place;
	place.half_x = GetHouseSpec(type).half_size.x;
	place.half_y = GetHouseSpec(type).half_size.z;
	return place;
}

TEST(art, EveryHouseHasAModel)
{
	for (uint8_t type = 0; type < CountHouseSpecs(); type++) {
		const HouseSpec &spec = GetHouseSpec(type);
		const art::Place place = PlaceFor(type);
		size_t most[3]{};
		double high = 0;
		bool inside = true, sound = true;
		for (uint64_t seed = 0; seed < 12; seed++) {
			for (int d = 0; d < 3; d++) {
				const art::Model model = art::BuildHouse(type, seed * 977 + 5, place, static_cast<art::Detail>(d));
				most[d] = std::max(most[d], model.Triangles());
				for (const art::Part &p : model.parts) {
					for (const art::Part::Vertex &v : p.vertices) {
						high = std::max(high, double{v.pos[1]});
						/* Eaves, signs and steps may go over the edge a little, and the garden goes on to the pavement. */
						inside &= std::abs(v.pos[2]) < spec.half_size.x + 1.3 && v.pos[0] < spec.half_size.z + place.front + .8 && v.pos[0] > -spec.half_size.z - 1.3;
						sound &= std::isfinite(v.pos[0] + v.pos[1] + v.pos[2] + v.uv[0] + v.uv[1]) && std::abs(v.normal[0] * v.normal[0] + v.normal[1] * v.normal[1] + v.normal[2] * v.normal[2] - 1) < .01;
					}
					for (uint32_t i : p.indices) sound &= i < p.vertices.size();
				}
			}
		}
		const bool low_enough = most[0] < 24000 && most[1] < 5000 && most[2] < 1300;
		if (!inside || !sound || !low_enough || high < spec.height * .6 || high > spec.height + 12) std::printf("    %d %s: %zu, %zu and %zu triangles, %.1f m of %.1f m\n", type, spec.name, most[0], most[1], most[2], high, spec.height);
		CHECK(inside);
		CHECK(sound);
		CHECK(low_enough);
		CHECK(high >= spec.height * .6 && high <= spec.height + 12);
	}
}

TEST(art, HousesStayTheSame)
{
	const art::Place place = PlaceFor(23);
	const art::Model a = art::BuildHouse(23, 7, place, art::Detail::Near), b = art::BuildHouse(23, 7, place, art::Detail::Near), c = art::BuildHouse(23, 8, place, art::Detail::Near);
	bool same = a.anchors.size() == b.anchors.size();
	for (size_t i = 0; i < art::MATERIALS; i++) {
		const auto &p = a.parts[i].vertices, &q = b.parts[i].vertices;
		same &= p.size() == q.size() && (p.empty() || std::memcmp(p.data(), q.data(), p.size() * sizeof(p[0])) == 0);
	}
	CHECK(same);
	CHECK(a.Triangles() != c.Triangles());
}

TEST(art, HousesReachTheGround)
{
	/* On a slope, no lower edge of the building may stay above the ground. */
	art::Place place = PlaceFor(23);
	place.ground = [](double x, double) { return -.15 * (x + 6); };
	for (uint64_t seed = 0; seed < 20; seed++) {
		double low = 0;
		const art::Model model = art::BuildHouse(23, seed, place, art::Detail::Far); // Keep it as long as its triangles are used.
		for (const art::Part::Vertex &v : model.Of(art::Material::Stone).vertices) low = std::min(low, double{v.pos[1]});
		CHECK(low < -1);
	}
}

TEST(art, TrianglesFaceOutwards)
{
	/* In left-handed axes, the front of a triangle has its corners clockwise. */
	const art::Model model = art::BuildHouse(24, 3, PlaceFor(24), art::Detail::Middle);
	int wrong = 0;
	for (const art::Part &p : model.parts) {
		for (size_t i = 0; i < p.indices.size(); i += 3) {
			const auto &a = p.vertices[p.indices[i]], &b = p.vertices[p.indices[i + 1]], &c = p.vertices[p.indices[i + 2]];
			const double u[] = {b.pos[0] - a.pos[0], b.pos[1] - a.pos[1], b.pos[2] - a.pos[2]}, v[] = {c.pos[0] - a.pos[0], c.pos[1] - a.pos[1], c.pos[2] - a.pos[2]};
			const double dot = (u[1] * v[2] - u[2] * v[1]) * a.normal[0] + (u[2] * v[0] - u[0] * v[2]) * a.normal[1] + (u[0] * v[1] - u[1] * v[0]) * a.normal[2];
			wrong += dot < -1e-4;
		}
	}
	CHECK(wrong == 0);
}

TEST(art, TownOnRealGround)
{
	World w(1, GameMode::Creative);
	for (const auto &place : PlaceTowns(w)) w.FoundTown(place);
	const uint64_t before = w.Hash();
	REQUIRE(!w.Houses().empty());
	size_t triangles[3]{}, neighbours = 0;
	const auto start = std::chrono::steady_clock::now();
	for (const auto &[id, h] : w.Houses()) {
		const art::Place place = art::PlaceOf(w, h);
		neighbours += place.left || place.right;
		CHECK(std::abs(place.Ground(0, 0)) < 5);
		for (int d = 0; d < 3; d++) triangles[d] += art::BuildHouse(w, h, static_cast<art::Detail>(d)).Triangles();
	}
	const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
	std::printf("    %zu houses, %zu with a neighbour: %zu, %zu and %zu triangles in %.0f ms\n", w.Houses().size(), neighbours, triangles[0], triangles[1], triangles[2], ms);
	CHECK(neighbours > 0);
	CHECK(w.Hash() == before); // Looking changes nothing.
}

/* ---- Industries. ---- */

static art::Model BuildAlone(IndustryKind kind, const Building &b, art::Detail detail, double slope = 0)
{
	art::Place place;
	place.half_x = b.half_size.x;
	place.half_y = b.half_size.z;
	place.front = 0;
	if (slope != 0) place.ground = [slope](double x, double) { return slope * x; };
	return art::BuildBuilding(kind, b, 5, place, detail);
}

TEST(art, EveryIndustryHasModels)
{
	for (size_t k = 0; k < INDUSTRY_KINDS; k++) {
		const auto kind = static_cast<IndustryKind>(k);
		size_t most[3]{};
		for (const Building &b : IndustryBuildings(kind, "", "", {}, 0)) {
			/* The arm with the flame of a rig and its legs go further, and the top of its tower too. */
			const bool rig = b.kind == BuildingKind::RigPlatform;
			const double room = rig ? 8.5 : 1.3;
			size_t anchors[3]{}, pieces[3]{};
			for (int d = 0; d < 3; d++) {
				art::Model model = BuildAlone(kind, b, static_cast<art::Detail>(d));
				anchors[d] = model.anchors.size();
				pieces[d] = model.pieces.size();
				most[d] += model.Triangles();
				const size_t all = model.Triangles();
				model.Freeze(.3);
				CHECK(model.Triangles() == all && model.pieces.empty());
				double high = 0, wide = 0;
				bool sound = all > 0;
				for (const art::Part &p : model.parts) {
					for (const art::Part::Vertex &v : p.vertices) {
						high = std::max(high, double{v.pos[1]});
						wide = std::max({wide, std::abs(v.pos[2]) - b.half_size.x, std::abs(v.pos[0]) - b.half_size.z});
						sound &= std::isfinite(v.pos[0] + v.pos[1] + v.pos[2] + v.uv[0] + v.uv[1]) && std::abs(v.normal[0] * v.normal[0] + v.normal[1] * v.normal[1] + v.normal[2] * v.normal[2] - 1) < .01;
					}
					for (uint32_t i : p.indices) sound &= i < p.vertices.size();
				}
				const bool fits = wide < room && high > b.height * .6 && high < b.height + (rig ? 24 : b.kind == BuildingKind::Mill ? 12 : 8.5);
				if (!sound || !fits) std::printf("    %zu%s, detail %d: %.1f m of %.1f m high, %.1f m outside its plot\n", k, b.name.c_str(), d, high, b.height, wide);
				CHECK(sound);
				CHECK(fits);
			}
			if (anchors[0] != anchors[1] || anchors[1] != anchors[2]) std::printf("    %zu%s: %zu, %zu and %zu places for lamps\n", k, b.name.c_str(), anchors[0], anchors[1], anchors[2]);
			CHECK(anchors[0] == anchors[1] && anchors[1] == anchors[2]);
			CHECK(pieces[0] == pieces[1] && pieces[1] == pieces[2]);
		}
		const bool low_enough = most[0] < 60000 && most[1] < 16000 && most[2] < 4500;
		if (!low_enough) std::printf("    %zu %s: %zu, %zu and %zu triangles\n", k, IndustrySiteName(kind, "").c_str(), most[0], most[1], most[2]);
		CHECK(low_enough);
	}
}

TEST(art, LandmarksHaveModels)
{
	for (const Building &b : {Building{BuildingKind::Lighthouse, "", "", {}, 0, {4, 4}, 22}, Building{BuildingKind::Transmitter, "", "", {}, 0, {3, 3}, 70}, Building{BuildingKind::Mill, "", "", {}, 0, {17, 9}, 17},
			Building{BuildingKind::Headquarters, "", "", {}, 0, {14, 14}, 9}, Building{BuildingKind::Headquarters, "", "", {}, 0, {14, 14}, 22}, Building{BuildingKind::Headquarters, "", "", {}, 0, {14, 14}, 50}}) {
		const size_t near = BuildAlone(IndustryKind::End, b, art::Detail::Near).Triangles(), far = BuildAlone(IndustryKind::End, b, art::Detail::Far).Triangles();
		if (near < 500 || near > 24000 || far > 1700) std::printf("    building %d: %zu and %zu triangles\n", static_cast<int>(b.kind), near, far);
		CHECK(near >= 500 && near <= 24000 && far <= 1700);
	}
}

TEST(art, PumpKeepsTogether)
{
	/* The beam, the rod in the well, the crank and the rods of the crank: the same period, and up and down together. */
	const art::Model model = BuildAlone(IndustryKind::OilWells, {BuildingKind::PumpJack, "", "", {}, 0, {5, 2.5}, 8}, art::Detail::Near);
	REQUIRE(model.pieces.size() == 4);
	const art::Piece &beam = model.pieces[0], &rod = model.pieces[1], &crank = model.pieces[2], &link = model.pieces[3];
	auto rise = [](const art::Piece &p, Vec3 at, double t) { return p.At(at, t).y - p.At(at, 0).y; };
	for (double t : {.6, 1.25, 2.0, 3.1, 4.4}) {
		CHECK(std::abs(rise(beam, {0, 0, rod.pivot.z - beam.pivot.z}, t) - rise(rod, {}, t)) < .2);
		CHECK(std::abs(rise(beam, {0, 0, link.pivot.z - beam.pivot.z}, t) - rise(link, {}, t)) < .1);
		CHECK(std::abs(rise(crank, {0, 0, -link.reach}, t) - rise(link, {}, t)) < .1 || std::abs(rise(crank, {0, 0, link.reach}, t) - rise(link, {}, t)) < .1);
	}
	CHECK(std::abs(beam.At({1, 2, 3}, beam.period).y - beam.At({1, 2, 3}, 0).y) < 1e-6);
}

TEST(art, IndustriesOnRealGround)
{
	World w(1, GameMode::Creative);
	const uint64_t before = w.Hash();
	size_t triangles[3]{}, known = 0;
	double low = 0;
	const auto start = std::chrono::steady_clock::now();
	for (uint32_t i = 0; i < w.Buildings().size(); i++) {
		known += art::IndustryOf(w, i) != IndustryKind::End;
		for (int d = 0; d < 3; d++) {
			const art::Model model = art::BuildBuilding(w, i, static_cast<art::Detail>(d));
			triangles[d] += model.Triangles();
			for (const art::Part &p : model.parts) for (const art::Part::Vertex &v : p.vertices) low = std::min(low, double{v.pos[1]});
		}
	}
	const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
	std::printf("    %zu buildings, %zu of industries: %zu, %zu and %zu triangles in %.0f ms, down to %.1f m\n", w.Buildings().size(), known, triangles[0], triangles[1], triangles[2], ms, low);
	CHECK(known > 0);
	CHECK(w.Hash() == before);
}

TEST(art, SitesGrow)
{
	World w(1, GameMode::Creative);
	size_t most[3]{};
	for (uint32_t i = 0; i < w.Buildings().size(); i++) {
		const Building &b = w.Buildings()[i];
		size_t anchors = 0;
		for (int d = 0; d < 3; d++) {
			for (int step = 0; step <= 12; step++) {
				const art::Place place = art::PlaceOf(w, b);
				const art::Model model = art::BuildSite(b, art::SeedOf(b), place, step / 12.0, static_cast<art::Detail>(d));
				most[d] = std::max(most[d], model.Triangles());
				bool inside = true;
				for (const art::Part &p : model.parts) for (const art::Part::Vertex &v : p.vertices) inside &= std::abs(v.pos[2]) < place.half_x + 2 && std::abs(v.pos[0]) < place.half_y + 2;
				CHECK(inside && model.Triangles() > 0);
				if (d == 0 && step == 0) anchors = model.anchors.size();
				CHECK(model.anchors.size() == anchors);
			}
		}
		CHECK(art::BuildSite(w, i, art::Detail::Near).Triangles() > 0);
	}
	std::printf("    at most %zu, %zu and %zu triangles\n", most[0], most[1], most[2]);
	CHECK(most[0] < 7000 && most[1] < 4000 && most[2] < 1300);
}

TEST(art, EveryTreeHasLightModels)
{
	for (int kind = 0; kind < LAND_TREE_KINDS; kind++) {
		for (int shape = 0; shape < art::TREE_SHAPES; shape++) {
			size_t count[3]{};
			for (int d = 0; d < 3; d++) {
				for (const bool snow : {true, false}) {
					const art::Model model = art::BuildTree(kind, shape, static_cast<art::Detail>(d), snow);
					count[d] = model.Triangles();
					double high = 0, low = 0, wide = 0;
					bool sound = true;
					int wrong = 0;
					for (const art::Part &p : model.parts) {
						for (const art::Part::Vertex &v : p.vertices) {
							high = std::max(high, double{v.pos[1]});
							low = std::min(low, double{v.pos[1]});
							wide = std::max({wide, std::abs(double{v.pos[0]}), std::abs(double{v.pos[2]})});
							sound &= std::isfinite(v.uv[0] + v.uv[1]) && std::abs(v.normal[0] * v.normal[0] + v.normal[1] * v.normal[1] + v.normal[2] * v.normal[2] - 1) < .01;
						}
					}
					/* From far away most crowns are one ball. In left-handed axes, the front of a triangle has its corners clockwise. */
					const art::Part &ball = model.Of(art::Material::Foliage);
					if (d == 2 && !snow && kind != 4 && kind != 5 && !ball.vertices.empty()) {
						Vec3 middle;
						auto at = [&ball](size_t i) { const art::Part::Vertex &v = ball.vertices[ball.indices[i]]; return Vec3{v.pos[0], v.pos[1], v.pos[2]}; };
						for (size_t i = 0; i < ball.indices.size(); i++) middle = middle + at(i) * (1.0 / static_cast<double>(ball.indices.size()));
						for (size_t i = 0; i < ball.indices.size(); i += 3) {
							const Vec3 u = at(i + 1) - at(i), v = at(i + 2) - at(i), out = at(i) - middle;
							wrong += (u.y * v.z - u.z * v.y) * out.x + (u.z * v.x - u.x * v.z) * out.y + (u.x * v.y - u.y * v.x) * out.z < 0;
						}
					}
					CHECK(sound);
					CHECK(wrong == 0);
					if (high < 3.5 || high > 13 || low > -.5 || wide > 5.5) std::printf("    tree %d, shape %d, detail %d: from %.1f to %.1f m high, %.1f m to each side\n", kind, shape, d, low, high, wide);
					CHECK(high >= 3.5 && high <= 13 && low <= -.5 && wide <= 5.5);
				}
			}
			if (count[0] > 1100 || count[1] > 240 || count[2] > 60) std::printf("    tree %d, shape %d: %zu, %zu and %zu triangles\n", kind, shape, count[0], count[1], count[2]);
			CHECK(count[0] <= 1100 && count[1] <= 240 && count[2] <= 60);
		}
	}
}

/** Room that things may take beside the track or road: they stay out of the way of trains and vehicles. */
static bool KeepsClear(FacilityKind kind, double y, double z, double front)
{
	const double side = std::abs(y);
	switch (kind) {
		case FacilityKind::Station: return y > 1.7 && y < 7;
		case FacilityKind::Depot: return side < 5 && (side > 1.7 || z > 4.7);
		case FacilityKind::Waypoint: return side > 2 && side < 3.6;
		case FacilityKind::BusStop: case FacilityKind::TruckStop: return side < 6.6 && (z < .06 || side > 3.4);
		default: return y > -ROAD_DEPOT_HALF_SIZE.z - front - .7 && y < ROAD_DEPOT_HALF_SIZE.z + .5;
	}
}

TEST(art, StopsKeepTheTrackClear)
{
	art::Place place;
	place.half_x = ROAD_DEPOT_HALF_SIZE.x;
	place.half_y = ROAD_DEPOT_HALF_SIZE.z;
	for (int k = 0; k < static_cast<int>(FacilityKind::End); k++) {
		const auto kind = static_cast<FacilityKind>(k);
		size_t most[3]{};
		for (uint64_t seed = 0; seed < 24; seed++) {
			art::StopStyle style;
			style.size = static_cast<int>(seed % 4);
			style.region = static_cast<art::StopStyle::Region>(seed / 4 % 4);
			style.swap = seed % 5 == 0;
			if (kind == FacilityKind::BusStop || kind == FacilityKind::TruckStop) style.length = seed % 2 == 0 ? 28 : 14;
			size_t anchors[3]{}, pieces[3]{};
			for (int d = 0; d < 3; d++) {
				const art::Model model = art::BuildStop(kind, style, seed, place, static_cast<art::Detail>(d));
				most[d] = std::max(most[d], model.Triangles());
				anchors[d] = model.anchors.size();
				pieces[d] = model.pieces.size();
				int blocked = 0, unsound = 0;
				for (const art::Part &p : model.parts) for (const art::Part::Vertex &v : p.vertices) {
					blocked += !KeepsClear(kind, -v.pos[0], v.pos[1], place.front) || std::abs(v.pos[2]) > style.length / 2 + 1.2;
					unsound += std::abs(v.normal[0] * v.normal[0] + v.normal[1] * v.normal[1] + v.normal[2] * v.normal[2] - 1) > .01 || !std::isfinite(v.uv[0] + v.uv[1]);
				}
				if (blocked + unsound > 0) std::printf("    kind %d, seed %d, detail %d: %d corners in the way, %d unsound\n", k, static_cast<int>(seed), d, blocked, unsound);
				CHECK(blocked == 0 && unsound == 0);
			}
			CHECK(anchors[0] == anchors[1] && anchors[1] == anchors[2]);
			CHECK(pieces[0] == pieces[1] && pieces[1] == pieces[2]);
		}
		std::printf("    kind %d: at most %zu, %zu and %zu triangles\n", k, most[0], most[1], most[2]);
		CHECK(most[0] < 13000 && most[1] < 3500 && most[2] < 1000);
	}
}

TEST(art, StopsFollowTheTrack)
{
	World w(1, GameMode::Creative);
	for (const auto &place : PlaceTowns(w)) w.FoundTown(place);
	auto ground = [&w](Vec2 p) { return ControlPoint{p, w.Ground().HeightAt(p) + rules::ROAD_DEPTH}; };
	CHECK(w.Execute(BuildRoad{{{ground({1250, 1500}), ground({1400, 1530}), ground({1550, 1500})}}}).Succeeded());
	const uint32_t line = w.Execute(BuildTrack{{{{{370, 1440}, 27}, {{640, 1440}, 25, 160}, {{790, 1320}, 20}, {{870, 1010}, 16, 160}, {{1240, 1125}, 15}}}}).id;
	REQUIRE(line != INVALID_ID);
	/* As many as fit along the line, also in its bends. */
	const double length = w.GetSection(line)->alignment.Length();
	int n = 0;
	for (double at = 45; at < length - 45; at += 15) {
		const FacilityKind kind = n % 3 == 1 ? FacilityKind::Depot : FacilityKind::Station;
		const FacilityDraft draft{kind, line, at, static_cast<int8_t>(n % 2 == 0 ? 1 : -1)};
		if (PlanFacility(w, draft).error.empty() && w.Execute(BuildFacility{draft}).Succeeded()) n++;
	}
	int stops[6]{};
	for (const FacilityKind kind : {FacilityKind::BusStop, FacilityKind::TruckStop, FacilityKind::RoadDepot}) {
		for (const auto &[id, road] : w.Roads().Roads()) {
			for (double at = 12; at < road.Length() - 12 && stops[static_cast<int>(kind)] < 4; at += 9) {
				const FacilityDraft draft{kind, INVALID_ID, at, static_cast<int8_t>(stops[static_cast<int>(kind)] % 2 == 0 ? 1 : -1), id};
				if (PlanFacility(w, draft).error.empty() && w.Execute(BuildFacility{draft}).Succeeded()) stops[static_cast<int>(kind)]++;
			}
		}
	}
	std::printf("    %d along the track, %d bus stops, %d truck stops, %d road depots\n", n, stops[2], stops[3], stops[4]);
	CHECK(n >= 4 && stops[2] > 0 && stops[3] > 0 && stops[4] > 0);

	const uint64_t before = w.Hash();
	for (const auto &[id, f] : w.Facilities()) {
		for (int d = 0; d < 3; d++) {
			const art::Placed made = art::BuildStop(w, f, {.2, .4, .6}, static_cast<art::Detail>(d));
			REQUIRE(made.model.Triangles() > 0);
			const Vec2 along = FromHeading(made.heading), left = LeftOf(along);
			const TrackSection *section = f.IsOnRoad() ? nullptr : w.GetSection(f.section);
			const Road *road = f.IsOnRoad() ? w.Roads().Get(f.road) : nullptr;
			auto pose = [&](double at) { return section != nullptr ? section->alignment.AtDistance(at) : road->At(at); };
			int blocked = 0;
			Vec2 middle;
			size_t count = 0;
			for (const art::Part &p : made.model.parts) for (const art::Part::Vertex &v : p.vertices) {
				const Vec2 at = made.origin.Flat() + along * double{v.pos[2]} - left * double{v.pos[0]};
				middle = middle + at;
				count++;
				if (f.kind == FacilityKind::RoadDepot) continue;
				/* The nearest place on the track. */
				double s = (f.from + f.to) / 2;
				for (int step = 0; step < 12; step++) {
					s += Dot(at - pose(s).pos.Flat(), FromHeading(pose(s).heading)) * .8;
					s = std::clamp(s, f.from - 3, f.to + 3);
				}
				const TrackPose q = pose(s);
				const double beside = Dot(at - q.pos.Flat(), LeftOf(FromHeading(q.heading)));
				blocked += !KeepsClear(f.kind, f.kind == FacilityKind::Station ? -beside * f.side : beside, made.origin.y + v.pos[1] - q.pos.y, 0);
			}
			middle = middle * (1.0 / static_cast<double>(count));
			if (blocked > 0) std::printf("    kind %d, detail %d: %d of %zu corners in the way\n", static_cast<int>(f.kind), d, blocked, count);
			CHECK(blocked == 0);
			/* The model is where the simulation says it is. */
			if (f.kind == FacilityKind::RoadDepot) {
				CHECK(Distance(middle, f.pos) < 6);
				const Vec2 door = made.origin.Flat() - left * (ROAD_DEPOT_HALF_SIZE.z + 1);
				CHECK(Distance(door, pose(f.from).pos.Flat()) < Distance(f.pos, pose(f.from).pos.Flat()));
			}
		}
	}
	CHECK(w.Hash() == before);
}
