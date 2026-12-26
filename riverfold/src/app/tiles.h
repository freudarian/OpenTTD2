/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file tiles.h Threads that make pieces of the ground while the game goes on. */

#ifndef RIVERFOLD_APP_TILES_H
#define RIVERFOLD_APP_TILES_H

#include "meshes.h"

#include <condition_variable>
#include <mutex>
#include <thread>

namespace rf {

class TileWorkers {
public:
	struct Job {
		TileKey key;
		uint32_t revision = 0; ///< Of the ground, to know which result is newer.
		GroundView view;
	};
	struct Result {
		TileKey key;
		uint32_t revision = 0;
		TileModel model;
	};

	TileWorkers();
	~TileWorkers();
	TileWorkers(const TileWorkers &) = delete;
	TileWorkers &operator=(const TileWorkers &) = delete;

	/** Replace the work that nobody has started yet. The first job is the most urgent. */
	void SetWork(std::vector<Job> jobs);
	/** Is somebody making this tile, or is the result waiting? */
	bool IsBusyWith(TileKey key, uint32_t revision);
	/** Take finished tiles, at most a given number. */
	std::vector<Result> Take(size_t most);

private:
	std::mutex mutex;
	std::condition_variable wake;
	std::vector<Job> jobs; ///< The last one is the most urgent.
	std::vector<std::pair<TileKey, uint32_t>> started;
	std::vector<Result> results;
	bool stop = false;
	std::vector<std::thread> threads;

	void Run();
};

} // namespace rf

#endif /* RIVERFOLD_APP_TILES_H */
