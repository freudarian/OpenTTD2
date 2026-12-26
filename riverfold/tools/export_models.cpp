/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file export_models.cpp Writes models for art/preview.py, which draws them. Usage: riverfold_models FILE DETAIL TYPE:SEED[:SLOPE] ... */

#include "art/houses.h"
#include "sim/town.h"

#include <cstdio>
#include <cstdlib>

int main(int argc, char **argv)
{
	using namespace rf;
	if (argc < 4) return 1;
	std::FILE *file = std::fopen(argv[1], "wb");
	if (file == nullptr) return 1;
	auto number = [file](uint32_t v) { std::fwrite(&v, sizeof(v), 1, file); };
	const auto detail = static_cast<art::Detail>(std::atoi(argv[2]));
	number(static_cast<uint32_t>(argc - 3));
	for (int i = 3; i < argc; i++) {
		unsigned type = 0, seed = 0;
		double slope = 0;
		if (std::sscanf(argv[i], "%u:%u:%lf", &type, &seed, &slope) < 2 || type >= CountHouseSpecs()) return 1;
		art::Place place;
		place.half_x = GetHouseSpec(static_cast<uint8_t>(type)).half_size.x;
		place.half_y = GetHouseSpec(static_cast<uint8_t>(type)).half_size.z;
		if (slope != 0) place.ground = [slope, place](double x, double y) { return slope * (x - place.half_x + y - place.half_y); };
		const art::Model model = art::BuildHouse(static_cast<uint8_t>(type), seed, place, detail);
		std::printf("%-24s seed %u: %zu triangles\n", GetHouseSpec(static_cast<uint8_t>(type)).name, seed, model.Triangles());
		for (const art::Part &p : model.parts) {
			number(static_cast<uint32_t>(p.vertices.size()));
			number(static_cast<uint32_t>(p.indices.size()));
			std::fwrite(p.vertices.data(), sizeof(art::Part::Vertex), p.vertices.size(), file);
			std::fwrite(p.indices.data(), sizeof(uint32_t), p.indices.size(), file);
		}
	}
	return std::fclose(file);
}
