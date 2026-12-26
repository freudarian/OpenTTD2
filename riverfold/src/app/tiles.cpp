/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file tiles.cpp Threads that make pieces of the ground while the game goes on. */

#include "tiles.h"

namespace rf {

TileWorkers::TileWorkers()
{
	const unsigned count = std::clamp(std::thread::hardware_concurrency() / 3, 1u, 6u);
	for (unsigned i = 0; i < count; i++) this->threads.emplace_back([this] { this->Run(); });
}

TileWorkers::~TileWorkers()
{
	{
		std::lock_guard lock(this->mutex);
		this->stop = true;
	}
	this->wake.notify_all();
	for (std::thread &t : this->threads) t.join();
}

void TileWorkers::Run()
{
	std::unique_lock lock(this->mutex);
	for (;;) {
		this->wake.wait(lock, [this] { return this->stop || !this->jobs.empty(); });
		if (this->stop) return;
		const Job job = std::move(this->jobs.back());
		this->jobs.pop_back();
		this->started.emplace_back(job.key, job.revision);
		lock.unlock();
		Result result{job.key, job.revision, BuildTile(job.view, job.key)};
		lock.lock();
		std::erase(this->started, std::pair(job.key, job.revision));
		this->results.push_back(std::move(result));
	}
}

void TileWorkers::SetWork(std::vector<Job> work)
{
	std::reverse(work.begin(), work.end());
	{
		std::lock_guard lock(this->mutex);
		this->jobs = std::move(work);
	}
	this->wake.notify_all();
}

bool TileWorkers::IsBusyWith(TileKey key, uint32_t revision)
{
	std::lock_guard lock(this->mutex);
	return std::find(this->started.begin(), this->started.end(), std::pair(key, revision)) != this->started.end()
		|| std::any_of(this->results.begin(), this->results.end(), [&](const Result &r) { return r.key == key && r.revision == revision; });
}

std::vector<TileWorkers::Result> TileWorkers::Take(size_t most)
{
	std::lock_guard lock(this->mutex);
	const size_t count = std::min(most, this->results.size());
	std::vector<Result> taken(std::make_move_iterator(this->results.begin()), std::make_move_iterator(this->results.begin() + static_cast<ptrdiff_t>(count)));
	this->results.erase(this->results.begin(), this->results.begin() + static_cast<ptrdiff_t>(count));
	return taken;
}

} // namespace rf
