/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file dice.h Random numbers that are the same on each computer. */

#ifndef RIVERFOLD_SIM_DICE_H
#define RIVERFOLD_SIM_DICE_H

#include <algorithm>
#include <cstddef>
#include <cstdint>

namespace rf {

/** Repeatable random numbers from 0 to 1. */
class Dice {
public:
	explicit Dice(uint64_t state) : state(state) {}
	/** Start from a place. */
	Dice(uint32_t seed, int x, int z, uint32_t use)
	{
		uint64_t h = (static_cast<uint64_t>(seed) << 32 | use) * 0x9E3779B97F4A7C15ull;
		h = (h ^ (h >> 29) ^ static_cast<uint32_t>(x)) * 0xBF58476D1CE4E5B9ull;
		h = (h ^ (h >> 32) ^ static_cast<uint32_t>(z)) * 0x94D049BB133111EBull;
		this->state = (h ^ (h >> 31)) | 1;
	}

	double Next()
	{
		this->state ^= this->state << 13;
		this->state ^= this->state >> 7;
		this->state ^= this->state << 17;
		return static_cast<double>(this->state >> 11) / 9007199254740992.0;
	}
	double Between(double low, double high) { return low + this->Next() * (high - low); }
	size_t Pick(size_t count) { return std::min(count - 1, static_cast<size_t>(this->Next() * static_cast<double>(count))); }

private:
	uint64_t state;
};

/** Even step from 0 to 1. */
inline double Smooth(double from, double to, double value)
{
	const double t = std::clamp((value - from) / (to - from), 0.0, 1.0);
	return t * t * (3 - 2 * t);
}

} // namespace rf

#endif /* RIVERFOLD_SIM_DICE_H */
