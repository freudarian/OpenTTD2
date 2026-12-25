/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file terrain.cpp Implementation of the editable ground. */

#include "terrain.h"

namespace rf {

double Terrain::HeightAt(Vec2 p) const
{
	const double gx = std::clamp(p.x / SPACING, 0.0, SAMPLES - 1.0);
	const double gz = std::clamp(p.z / SPACING, 0.0, SAMPLES - 1.0);
	const int x = std::min(static_cast<int>(gx), SAMPLES - 2);
	const int z = std::min(static_cast<int>(gz), SAMPLES - 2);
	const double fx = gx - x;
	const double fz = gz - z;
	const double h00 = this->SampleHeight(x, z);
	const double h11 = this->SampleHeight(x + 1, z + 1);
	/* Each cell is split along the diagonal from (0, 0) to (1, 1). */
	if (fx >= fz) {
		const double h10 = this->SampleHeight(x + 1, z);
		return h00 + (h10 - h00) * fx + (h11 - h10) * fz;
	}
	const double h01 = this->SampleHeight(x, z + 1);
	return h00 + (h01 - h00) * fz + (h11 - h01) * fx;
}

void Terrain::SetRaw(uint32_t index, int32_t height)
{
	if (this->heights[index] == height) return;
	this->heights[index] = height;

	/* A sample next to a border also shapes the normals of the neighbouring chunk. */
	const int x = static_cast<int>(index % SAMPLES);
	const int z = static_cast<int>(index / SAMPLES);
	const int x0 = std::max(0, (x - 2) / CHUNK_CELLS), x1 = std::min(CHUNKS - 1, (x + 1) / CHUNK_CELLS);
	const int z0 = std::max(0, (z - 2) / CHUNK_CELLS), z1 = std::min(CHUNKS - 1, (z + 1) / CHUNK_CELLS);
	for (int cz = z0; cz <= z1; cz++) {
		for (int cx = x0; cx <= x1; cx++) this->chunk_revisions[cz * CHUNKS + cx]++;
	}
}

void Terrain::Apply(const std::vector<TerrainChange> &changes)
{
	for (const TerrainChange &c : changes) this->SetRaw(c.index, c.after);
}

void Terrain::Revert(const std::vector<TerrainChange> &changes)
{
	for (const TerrainChange &c : changes) this->SetRaw(c.index, c.before);
}

double ValueNoise(Vec2 p, uint32_t seed)
{
	auto lattice = [seed](int x, int z) {
		uint32_t h = seed ^ (static_cast<uint32_t>(x) * 0x9E3779B1u) ^ (static_cast<uint32_t>(z) * 0x85EBCA77u);
		h = (h ^ (h >> 15)) * 0x2C1B3C6Du;
		h = (h ^ (h >> 12)) * 0x297A2D39u;
		h ^= h >> 15;
		return h / 2147483647.5 - 1;
	};
	const double x = std::floor(p.x);
	const double z = std::floor(p.z);
	auto ease = [](double t) { return t * t * t * (t * (t * 6 - 15) + 10); };
	const double fx = ease(p.x - x);
	const double fz = ease(p.z - z);
	const int ix = static_cast<int>(x);
	const int iz = static_cast<int>(z);
	const double low = lattice(ix, iz) * (1 - fx) + lattice(ix + 1, iz) * fx;
	const double high = lattice(ix, iz + 1) * (1 - fx) + lattice(ix + 1, iz + 1) * fx;
	return low * (1 - fz) + high * fz;
}

} // namespace rf
