/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */


/** @file terrain.h The editable ground. */

#ifndef RIVERFOLD_SIM_TERRAIN_H
#define RIVERFOLD_SIM_TERRAIN_H

#include "land.h"

#include <deque>
#include <map>

namespace rf {

/** One changed ground sample. Heights are in millimetres. */
struct TerrainChange {
	uint32_t index = 0;
	int32_t before = 0;
	int32_t after = 0;

	bool operator==(const TerrainChange &) const = default;
};

/**
 * Height field that players can change. Samples are stored once and shared by the chunks that touch
 * them, so chunk borders cannot open up. Heights are whole millimetres, which makes undo exact.
 *
 * A chunk is made when it is first needed. Chunks that nobody changed can be forgotten and made again,
 * so the size of the map hardly matters for the memory.
 */
class Terrain {
public:
	static constexpr double SPACING = Land::SPACING;
	static constexpr int CHUNK_CELLS = LandBlock::CELLS;
	static constexpr size_t MAX_UNCHANGED = 3000; ///< Unchanged chunks to remember.

	/** Flat ground at height 0, for tests. */
	Terrain() : Terrain(nullptr) {}
	explicit Terrain(std::shared_ptr<const Land> land);

	int SamplesX() const { return this->samples_x; }
	int SamplesZ() const { return this->samples_z; }
	double SizeX() const { return (this->samples_x - 1) * SPACING; }
	double SizeZ() const { return (this->samples_z - 1) * SPACING; }
	int ChunksX() const { return (this->samples_x - 1) / CHUNK_CELLS; }
	int ChunksZ() const { return (this->samples_z - 1) / CHUNK_CELLS; }

	uint32_t Index(int x, int z) const { return static_cast<uint32_t>(z) * static_cast<uint32_t>(this->samples_x) + static_cast<uint32_t>(x); }
	int ColumnOf(uint32_t index) const { return static_cast<int>(index % static_cast<uint32_t>(this->samples_x)); }
	int RowOf(uint32_t index) const { return static_cast<int>(index / static_cast<uint32_t>(this->samples_x)); }
	Vec2 SamplePos(uint32_t index) const { return {this->ColumnOf(index) * SPACING, this->RowOf(index) * SPACING}; }
	bool Contains(Vec2 p) const { return p.x >= 0 && p.z >= 0 && p.x <= this->SizeX() && p.z <= this->SizeZ(); }

	double SampleHeight(int x, int z) const { return this->Block(this->BlockOf(x, z)).heights[Within(x, z)] / 1000.0; }
	int32_t RawHeight(uint32_t index) const { return this->Block(this->BlockOf(this->ColumnOf(index), this->RowOf(index))).heights[Within(this->ColumnOf(index), this->RowOf(index))]; }
	bool IsRiver(uint32_t index) const { return this->Block(this->BlockOf(this->ColumnOf(index), this->RowOf(index))).river[Within(this->ColumnOf(index), this->RowOf(index))]; }

	/** Ground height on the triangles that are drawn. */
	double HeightAt(Vec2 p) const;
	/** The same height, without making chunks for it. Better for looking far away. */
	double PeekHeightAt(Vec2 p) const;

	void SetRaw(uint32_t index, int32_t height);
	void Apply(const std::vector<TerrainChange> &changes);
	void Revert(const std::vector<TerrainChange> &changes);
	/** A block that changed, before and after. */
	struct ChangedBlock {
		uint32_t block = 0;
		std::shared_ptr<const LandBlock> before;
		std::shared_ptr<LandBlock> after;
	};
	/** This was a copy. Make all ground as in the original again, and return what was different. */
	std::vector<ChangedBlock> TakeChanges(const Terrain &original);
	/** Make the changes from a copy here. */
	void Merge(std::vector<ChangedBlock> changes);
	/** All samples that differ from the land as it was made. */
	std::vector<TerrainChange> Changes() const;

	/** Goes up when something in or on the border of the chunk changes. */
	uint32_t ChunkRevision(int cx, int cz) const { return this->chunk_revisions[static_cast<size_t>(cz) * this->ChunksX() + cx]; }
	/** Goes up with every change. */
	uint32_t Revision() const { return this->revision; }
	/** Note that something else on a sample changed, such as a tree. */
	void Touch(int x, int z);

	/* Blocks also cover the last row and column of samples. */
	int BlocksX() const { return this->ChunksX() + 1; }
	uint32_t BlockOf(int x, int z) const { return static_cast<uint32_t>(z / CHUNK_CELLS) * static_cast<uint32_t>(this->BlocksX()) + static_cast<uint32_t>(x / CHUNK_CELLS); }
	static size_t Within(int x, int z) { return static_cast<size_t>(z % CHUNK_CELLS) * CHUNK_CELLS + static_cast<size_t>(x % CHUNK_CELLS); }
	std::shared_ptr<const LandBlock> GetBlock(uint32_t block) const;
	/** The block if somebody changed it, or nullptr. */
	std::shared_ptr<const LandBlock> GetChangedBlock(uint32_t block) const;
	/** Make many blocks at once, on all cores. The result is the same as making them one by one. */
	void Prepare(std::vector<uint32_t> wanted) const;
	size_t LoadedBlocks() const { return this->order.size() + this->originals.size(); }

private:
	std::shared_ptr<const Land> land;
	int samples_x, samples_z;
	mutable std::vector<std::shared_ptr<LandBlock>> blocks;
	mutable std::deque<uint32_t> order; ///< Unchanged blocks, oldest first.
	std::map<uint32_t, std::shared_ptr<const LandBlock>> originals; ///< Changed blocks as they were made.
	std::vector<uint32_t> chunk_revisions;
	uint32_t revision = 1;

	const LandBlock &Block(uint32_t block) const
	{
		if (this->blocks[block] == nullptr) this->LoadBlock(block);
		return *this->blocks[block];
	}
	void LoadBlock(uint32_t block) const;
	void MakeRoom() const;
};

} // namespace rf

#endif /* RIVERFOLD_SIM_TERRAIN_H */
