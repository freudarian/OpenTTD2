/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file export_models.cpp Writes models for art/preview.py, which draws them. Usage: riverfold_models FILE DETAIL MODEL ..., where MODEL is TYPE:SEED[:SLOPE] for a house, iKIND:SEED[:SLOPE] for a whole industry, tKIND:SHAPE[:1 for snow] for a tree, sKIND:SEED[:SIZE.REGION] for a station or stop, or cSIZE:SEED:DONE for a building site. */

#include "art/houses.h"
#include "art/industries.h"
#include "art/stations.h"
#include "art/trees.h"
#include "sim/industry_sites.h"
#include "sim/town.h"

#include <cstdio>
#include <cstdlib>

using namespace rf;

/** All buildings of an industry as one model, as they stand around the main one. */
static art::Model BuildSite(IndustryKind kind, unsigned seed, double slope, art::Detail detail)
{
	art::Model site;
	for (const Building &building : IndustryBuildings(kind, "", "", {}, 0)) {
		const Vec2 along = FromHeading(building.heading), left = LeftOf(along);
		art::Place place;
		place.half_x = building.half_size.x;
		place.half_y = building.half_size.z;
		place.front = 0;
		if (slope != 0) place.ground = [=](double x, double y) { return slope * (along.x * x + left.x * y); };
		art::Model model = art::BuildBuilding(kind, building, seed * 100 + static_cast<unsigned>(building.kind), place, detail);
		model.Freeze(.7);
		/* From the axes of the building to those of the site. */
		auto turn = [&](float (&v)[3], Vec2 from, double up) {
			const Vec2 p = from + along * v[2] - left * v[0];
			v[0] = static_cast<float>(-Dot(p, LeftOf(FromHeading(0))));
			v[1] = static_cast<float>(v[1] + up);
			v[2] = static_cast<float>(Dot(p, FromHeading(0)));
		};
		for (size_t i = 0; i < art::MATERIALS; i++) {
			art::Part &to = site.parts[i];
			const uint32_t first = static_cast<uint32_t>(to.vertices.size());
			for (art::Part::Vertex v : model.parts[i].vertices) {
				turn(v.pos, building.pos, slope * building.pos.x);
				turn(v.normal, {}, 0);
				to.vertices.push_back(v);
			}
			for (uint32_t k : model.parts[i].indices) to.indices.push_back(first + k);
		}
	}
	return site;
}

int main(int argc, char **argv)
{
	if (argc < 4) return 1;
	std::FILE *file = std::fopen(argv[1], "wb");
	if (file == nullptr) return 1;
	auto number = [file](uint32_t v) { std::fwrite(&v, sizeof(v), 1, file); };
	const auto detail = static_cast<art::Detail>(std::atoi(argv[2]));
	number(static_cast<uint32_t>(argc - 3));
	for (int i = 3; i < argc; i++) {
		const bool site = argv[i][0] == 'i', tree = argv[i][0] == 't', stop = argv[i][0] == 's', building = argv[i][0] == 'c';
		unsigned type = 0, seed = 0;
		double slope = 0;
		if (std::sscanf(argv[i] + (site || tree || stop || building), "%u:%u:%lf", &type, &seed, &slope) < 2 || type >= (site ? INDUSTRY_KINDS : tree ? LAND_TREE_KINDS : stop ? 6 : building ? 3 : CountHouseSpecs())) return 1;
		art::Model model;
		if (building) {
			Building b;
			b.kind = type == 2 ? BuildingKind::RigPlatform : BuildingKind::Hall;
			b.height = 8;
			art::Place place;
			place.half_x = type == 1 ? 5 : 13;
			place.half_y = type == 1 ? 4 : 9;
			model = art::BuildSite(b, seed, place, slope, detail);
			model.Freeze(0);
		} else if (stop) {
			static constexpr art::Tint PAINTS[] = {{.16, .42, .50}, {.78, .24, .20}, {.25, .42, .68}, {.32, .55, .36}};
			art::StopStyle style;
			style.size = static_cast<int>(slope);
			style.region = static_cast<art::StopStyle::Region>(std::lround((slope - style.size) * 10));
			style.paint = PAINTS[seed % 4];
			const auto kind = static_cast<FacilityKind>(type);
			art::Place place;
			place.half_x = 5.5;
			place.half_y = 7;
			if (kind == FacilityKind::BusStop || kind == FacilityKind::TruckStop) style.length = 28;
			model = art::BuildStop(kind, style, seed, place, detail);
			model.Freeze(.5);
		} else if (tree) {
			model = art::BuildTree(static_cast<int>(type), static_cast<int>(seed), detail, slope != 0);
		} else if (site) {
			model = BuildSite(static_cast<IndustryKind>(type), seed, slope, detail);
		} else {
			art::Place place;
			place.half_x = GetHouseSpec(static_cast<uint8_t>(type)).half_size.x;
			place.half_y = GetHouseSpec(static_cast<uint8_t>(type)).half_size.z;
			if (slope != 0) place.ground = [slope, place](double x, double y) { return slope * (x - place.half_x + y - place.half_y); };
			model = art::BuildHouse(static_cast<uint8_t>(type), seed, place, detail);
		}
		std::printf("%-24s seed %u: %zu triangles\n", tree ? "Tree" : stop ? "Stop" : site ? IndustrySiteName(static_cast<IndustryKind>(type), "").c_str() : GetHouseSpec(static_cast<uint8_t>(type)).name, seed, model.Triangles());
		for (const art::Part &p : model.parts) {
			number(static_cast<uint32_t>(p.vertices.size()));
			number(static_cast<uint32_t>(p.indices.size()));
			std::fwrite(p.vertices.data(), sizeof(art::Part::Vertex), p.vertices.size(), file);
			std::fwrite(p.indices.data(), sizeof(uint32_t), p.indices.size(), file);
		}
	}
	return std::fclose(file);
}
