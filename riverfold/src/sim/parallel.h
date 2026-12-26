/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file parallel.h Work for all processor cores. */

#ifndef RIVERFOLD_SIM_PARALLEL_H
#define RIVERFOLD_SIM_PARALLEL_H

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <thread>
#include <vector>

namespace rf {

/**
 * Call a function with each number from 0 up to a count, on several cores and in any order. So no call may
 * need the result of another one, and the result is the same with any number of cores.
 * @param share Numbers that are enough work for one more core.
 */
template <typename Tfunc>
void ForAll(size_t count, size_t share, Tfunc func)
{
	std::atomic<size_t> next = 0;
	auto work = [&] {
		for (size_t i = next++; i < count; i = next++) func(i);
	};
	const size_t helpers = std::min<size_t>({std::max(1u, std::thread::hardware_concurrency()) - 1, count / share, 15});
	std::vector<std::thread> threads;
	for (size_t i = 0; i < helpers; i++) threads.emplace_back(work);
	work();
	for (std::thread &t : threads) t.join();
}

} // namespace rf

#endif /* RIVERFOLD_SIM_PARALLEL_H */
