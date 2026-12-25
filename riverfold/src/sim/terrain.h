/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file terrain.h The editable ground. */

#ifndef RIVERFOLD_SIM_TERRAIN_H
#define RIVERFOLD_SIM_TERRAIN_H

#include "vec.h"

#include <vector>

namespace rf {

/** One changed ground sample. Heights are in millimetres. */
struct TerrainChange {
	uint32_t index = 0;
	int32_t before = 0;
	int32_t after = 0;
};

/**
 * Square height field. Samples are stored once and shared by the chunks that touch them, so
 * chunk borders cannot open up. Heights are whole millimetres, which makes undo exact.
 */
class Terrain {
public:
	static constexpr int SAMPLES = 1025;                  ///< Samples along each side.
	static constexpr double SPACING = 2.0;                ///< Metres between samples.
	static constexpr double SIZE = (SAMPLES - 1) * SPACING;
	static constexpr int CHUNK_CELLS = 64;
	static constexpr int CHUNKS = (SAMPLES - 1) / CHUNK_CELLS; ///< Chunks along each side.

	Terrain() : heights(static_cast<size_t>(SAMPLES) * SAMPLES), chunk_revisions(CHUNKS * CHUNKS, 1) {}

	static constexpr uint32_t Index(int x, int z) { return static_cast<uint32_t>(z) * SAMPLES + static_cast<uint32_t>(x); }
	static constexpr Vec2 SamplePos(uint32_t index) { return {(index % SAMPLES) * SPACING, (index / SAMPLES) * SPACING}; }
	static constexpr bool Contains(Vec2 p) { return p.x >= 0 && p.z >= 0 && p.x <= SIZE && p.z <= SIZE; }

	double SampleHeight(int x, int z) const { return this->heights[Index(x, z)] / 1000.0; }
	int32_t RawHeight(uint32_t index) const { return this->heights[index]; }

	/** Ground height on the triangles that are drawn. */
	double HeightAt(Vec2 p) const;

	void SetRaw(uint32_t index, int32_t height);
	void Apply(const std::vector<TerrainChange> &changes);
	void Revert(const std::vector<TerrainChange> &changes);

	/** Goes up when a sample in or on the border of the chunk changes. */
	uint32_t ChunkRevision(int cx, int cz) const { return this->chunk_revisions[cz * CHUNKS + cx]; }

	const std::vector<int32_t> &Raw() const { return this->heights; }

private:
	std::vector<int32_t> heights;
	std::vector<uint32_t> chunk_revisions;
};

/** Smooth random hills. Gives values from -1 to 1, repeatable for a seed. */
double ValueNoise(Vec2 p, uint32_t seed);

} // namespace rf

#endif /* RIVERFOLD_SIM_TERRAIN_H */
