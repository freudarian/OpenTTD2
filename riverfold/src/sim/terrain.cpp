/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */


/** @file terrain.cpp Implementation of the editable ground. */

#include "terrain.h"

#include <algorithm>
#include <atomic>
#include <thread>

namespace rf {

Terrain::Terrain(std::shared_ptr<const Land> land) :
	land(std::move(land)),
	samples_x(this->land == nullptr ? 1025 : this->land->CellsX() + 1),
	samples_z(this->land == nullptr ? 1025 : this->land->CellsZ() + 1),
	blocks(static_cast<size_t>(this->ChunksX() + 1) * (this->ChunksZ() + 1)),
	chunk_revisions(static_cast<size_t>(this->ChunksX()) * this->ChunksZ(), 1)
{
}

void Terrain::MakeRoom() const
{
	/* Forget the oldest block. A changed one is no longer in this list. */
	while (this->order.size() >= MAX_UNCHANGED) {
		if (!this->originals.contains(this->order.front())) this->blocks[this->order.front()].reset();
		this->order.pop_front();
	}
}

void Terrain::Prepare(std::vector<uint32_t> wanted) const
{
	std::sort(wanted.begin(), wanted.end());
	wanted.erase(std::unique(wanted.begin(), wanted.end()), wanted.end());
	std::erase_if(wanted, [this](uint32_t block) { return this->blocks[block] != nullptr; });
	if (wanted.size() > MAX_UNCHANGED) wanted.resize(MAX_UNCHANGED);
	if (this->land == nullptr || wanted.empty()) return;

	std::vector<std::shared_ptr<LandBlock>> made(wanted.size());
	std::atomic<size_t> next = 0;
	auto work = [&] {
		for (size_t i = next++; i < wanted.size(); i = next++) {
			made[i] = this->land->MakeBlock(static_cast<int>(wanted[i] % static_cast<uint32_t>(this->BlocksX())), static_cast<int>(wanted[i] / static_cast<uint32_t>(this->BlocksX())));
		}
	};
	const size_t helpers = std::min<size_t>({std::max(1u, std::thread::hardware_concurrency()) - 1, wanted.size() / 4, 15});
	std::vector<std::thread> threads;
	for (size_t i = 0; i < helpers; i++) threads.emplace_back(work);
	work();
	for (std::thread &t : threads) t.join();
	for (size_t i = 0; i < wanted.size(); i++) {
		this->MakeRoom();
		this->blocks[wanted[i]] = std::move(made[i]);
		this->order.push_back(wanted[i]);
	}
}

void Terrain::LoadBlock(uint32_t block) const
{
	this->MakeRoom();
	const int bx = static_cast<int>(block % static_cast<uint32_t>(this->BlocksX())), bz = static_cast<int>(block / static_cast<uint32_t>(this->BlocksX()));
	this->blocks[block] = this->land == nullptr ? std::make_shared<LandBlock>() : this->land->MakeBlock(bx, bz);
	this->order.push_back(block);
}

std::shared_ptr<const LandBlock> Terrain::GetBlock(uint32_t block) const
{
	(void)this->Block(block);
	return this->blocks[block];
}

std::shared_ptr<const LandBlock> Terrain::GetChangedBlock(uint32_t block) const
{
	return this->originals.contains(block) ? this->blocks[block] : nullptr;
}

double Terrain::HeightAt(Vec2 p) const
{
	const double gx = std::clamp(p.x / SPACING, 0.0, this->samples_x - 1.0);
	const double gz = std::clamp(p.z / SPACING, 0.0, this->samples_z - 1.0);
	const int x = std::min(static_cast<int>(gx), this->samples_x - 2);
	const int z = std::min(static_cast<int>(gz), this->samples_z - 2);
	return InterpolateHeight(this->SampleHeight(x, z), this->SampleHeight(x + 1, z), this->SampleHeight(x, z + 1), this->SampleHeight(x + 1, z + 1), gx - x, gz - z);
}

double Terrain::PeekHeightAt(Vec2 p) const
{
	const double gx = std::clamp(p.x / SPACING, 0.0, this->samples_x - 1.0);
	const double gz = std::clamp(p.z / SPACING, 0.0, this->samples_z - 1.0);
	const int x = std::min(static_cast<int>(gx), this->samples_x - 2);
	const int z = std::min(static_cast<int>(gz), this->samples_z - 2);
	auto at = [this](int sx, int sz) {
		const auto &block = this->blocks[this->BlockOf(sx, sz)];
		if (block != nullptr || this->land == nullptr) return this->SampleHeight(sx, sz);
		return this->land->At(sx, sz).height / 1000.0;
	};
	return InterpolateHeight(at(x, z), at(x + 1, z), at(x, z + 1), at(x + 1, z + 1), gx - x, gz - z);
}

void Terrain::Touch(int x, int z)
{
	/* A sample next to a border also shapes the normals of the neighbouring chunk. */
	this->revision++;
	const int x0 = std::max(0, (x - 2) / CHUNK_CELLS), x1 = std::min(this->ChunksX() - 1, (x + 1) / CHUNK_CELLS);
	const int z0 = std::max(0, (z - 2) / CHUNK_CELLS), z1 = std::min(this->ChunksZ() - 1, (z + 1) / CHUNK_CELLS);
	for (int cz = z0; cz <= z1; cz++) {
		for (int cx = x0; cx <= x1; cx++) this->chunk_revisions[static_cast<size_t>(cz) * this->ChunksX() + cx]++;
	}
}

void Terrain::SetRaw(uint32_t index, int32_t height)
{
	const int x = this->ColumnOf(index), z = this->RowOf(index);
	const uint32_t number = this->BlockOf(x, z);
	if (this->Block(number).heights[Within(x, z)] == height) return;

	std::shared_ptr<LandBlock> &block = this->blocks[number];
	const bool first = !this->originals.contains(number);
	if (first) {
		this->originals.emplace(number, block);
		std::erase(this->order, number);
	}
	/* Somebody may still be looking at this block, such as the thread that draws it or a copy of the world. */
	if (first || block.use_count() > 1) block = std::make_shared<LandBlock>(*block);
	block->heights[Within(x, z)] = height;
	this->Touch(x, z);
}

void Terrain::Apply(const std::vector<TerrainChange> &changes)
{
	for (const TerrainChange &c : changes) this->SetRaw(c.index, c.after);
}

void Terrain::Revert(const std::vector<TerrainChange> &changes)
{
	for (const TerrainChange &c : changes) this->SetRaw(c.index, c.before);
}

std::vector<Terrain::ChangedBlock> Terrain::TakeChanges(const Terrain &original)
{
	std::vector<ChangedBlock> changes;
	for (auto it = this->originals.begin(); it != this->originals.end();) {
		std::shared_ptr<LandBlock> &block = this->blocks[it->first];
		const bool changed_before = original.originals.contains(it->first);
		if (changed_before && block == original.blocks[it->first]) {
			it++;
			continue;
		}
		this->Touch(static_cast<int>(it->first % static_cast<uint32_t>(this->BlocksX())) * CHUNK_CELLS, static_cast<int>(it->first / static_cast<uint32_t>(this->BlocksX())) * CHUNK_CELLS);
		changes.push_back({it->first, changed_before ? original.blocks[it->first] : it->second, std::move(block)});
		block = changed_before ? original.blocks[it->first] : nullptr;
		it = changed_before ? std::next(it) : this->originals.erase(it);
	}
	return changes;
}

void Terrain::Merge(std::vector<ChangedBlock> changes)
{
	for (ChangedBlock &c : changes) {
		const int x0 = static_cast<int>(c.block % static_cast<uint32_t>(this->BlocksX())) * CHUNK_CELLS, z0 = static_cast<int>(c.block / static_cast<uint32_t>(this->BlocksX())) * CHUNK_CELLS;
		if (this->originals.contains(c.block)) {
			for (int i = 0; i < CHUNK_CELLS * CHUNK_CELLS; i++) {
				if (c.after->heights[i] != c.before->heights[i]) this->SetRaw(this->Index(x0 + i % CHUNK_CELLS, z0 + i / CHUNK_CELLS), c.after->heights[i]);
			}
			continue;
		}
		/* Nothing changed here before, so the whole block can be used. */
		if (this->blocks[c.block] != nullptr) std::erase(this->order, c.block);
		this->originals.emplace(c.block, std::move(c.before));
		this->blocks[c.block] = std::move(c.after);
		for (int corner = 0; corner < 4; corner++) {
			this->Touch(std::min(x0 + corner % 2 * (CHUNK_CELLS - 1), this->samples_x - 1), std::min(z0 + corner / 2 * (CHUNK_CELLS - 1), this->samples_z - 1));
		}
	}
}

std::vector<TerrainChange> Terrain::Changes() const
{
	std::vector<TerrainChange> changes;
	for (const auto &[number, original] : this->originals) {
		const LandBlock &now = *this->blocks[number];
		const int x0 = static_cast<int>(number % static_cast<uint32_t>(this->BlocksX())) * CHUNK_CELLS, z0 = static_cast<int>(number / static_cast<uint32_t>(this->BlocksX())) * CHUNK_CELLS;
		for (int i = 0; i < CHUNK_CELLS * CHUNK_CELLS; i++) {
			if (now.heights[i] != original->heights[i]) changes.push_back({this->Index(x0 + i % CHUNK_CELLS, z0 + i / CHUNK_CELLS), original->heights[i], now.heights[i]});
		}
	}
	return changes;
}

} // namespace rf
