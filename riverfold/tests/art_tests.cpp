/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file art_tests.cpp Tests of the models of buildings. */

#include "test.h"

#include "art/houses.h"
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
