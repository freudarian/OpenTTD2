/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */


/** @file industry.h Industries: what they make, and how they open, change and close. */

#ifndef RIVERFOLD_SIM_INDUSTRY_H
#define RIVERFOLD_SIM_INDUSTRY_H

#include "cargo.h"
#include "industry_types.h"
#include "land.h"
#include "vec.h"

#include <algorithm>
#include <array>
#include <string>
#include <vector>

namespace rf {

class World;

/** What decides over the future of an industry, like IndustryLifeType in OpenTTD. */
enum class IndustryLife : uint8_t {
	Extractive, ///< Takes something from the ground.
	Organic,    ///< Grows something.
	Processing, ///< Makes one cargo out of another, and may close when nobody brings it anything.
	Permanent,  ///< Never changes or closes.
};

/** What an industry does. New kinds only need a row in the table. */
struct IndustrySpec {
	struct Output {
		CargoType cargo;
		uint32_t rate; ///< Units in each period of rules::INDUSTRY_TICKS, for an industry that needs no supplies.
	};
	struct Input {
		CargoType cargo;
		CargoType result; ///< CargoType::End when nothing comes out of it.
		uint32_t yield;   ///< Units of the result, for each 16 units that are used.
	};
	const char *name;
	std::vector<Output> outputs;
	std::vector<Input> inputs;
	IndustryLife life = IndustryLife::Processing;
	uint32_t cost = 208;                      ///< In 256ths of the price to build an industry.
	uint32_t prospect_chance = 0xFFFFFFFF;    ///< That a search for a place succeeds, of 2^32.
	bool only_decreases = false;              ///< Production never goes up, and the last one may close too.
	bool cuts_trees = false;                  ///< Makes its cargo from trees around it, one after the other.

	/** Does it make cargo from nothing? */
	bool IsRaw() const { return this->life == IndustryLife::Extractive || this->life == IndustryLife::Organic; }
};

const IndustrySpec &GetIndustrySpec(IndustryKind kind);

/** What was made (or used) and moved (or brought) in a month. */
struct IndustryMonth {
	uint32_t made = 0, moved = 0;
};

/** One kind of cargo that an industry keeps. */
struct IndustryStore {
	CargoType cargo = CargoType::Grain;
	uint32_t amount = 0;
	uint32_t total = 0; ///< Ever made, or ever used for a supply.
	uint32_t made = 0, moved = 0;           ///< In this month.
	uint32_t last_made = 0, last_moved = 0; ///< In the previous month.
	uint32_t rate = 0; ///< Units that are made in each period from nothing. Changes during the game.

	static constexpr size_t MAX_MONTHS = 24;
	std::vector<IndustryMonth> months = {}; ///< For graphs, latest first.

	/** Part of last month's production that reached a station. */
	uint32_t PercentMoved() const { return this->last_made == 0 ? 0 : std::min(100u, static_cast<uint32_t>(uint64_t{this->last_moved} * 100 / this->last_made)); }
};

/** A business with its own stock. */
struct Industry {
	static constexpr uint8_t LOWEST_LEVEL = 4, NORMAL_LEVEL = 16, HIGHEST_LEVEL = 128;
	static constexpr uint8_t BUILDING_PERIODS = 12; ///< To build one, or to build it again after an attack.

	IndustryKind kind = IndustryKind::Farm;
	uint32_t building = 0; ///< The main one, in World::Buildings().
	std::vector<IndustryStore> outputs;
	std::vector<IndustryStore> inputs;
	bool working = false;
	std::vector<uint32_t> buildings; ///< All of them, in World::Buildings().
	Vec2 pos;                 ///< Of the main building. Stays the same after closing.
	uint8_t unfinished = 0;   ///< Periods of rules::INDUSTRY_TICKS until it is built. Carts only come after that.
	uint8_t level = NORMAL_LEVEL; ///< Of the production, with EconomyKind::Original.
	bool closing = false;     ///< It has announced that it closes next month.
	bool closed = false;      ///< It is gone. The place in the list stays, so that numbers keep their meaning.
	uint8_t founder = 0;      ///< Company that paid for it, or 0.
	uint64_t opened = 0;      ///< Step.
	uint64_t last_worked = 0; ///< Step of the last month in which it made something.

	const IndustryStore *Output(CargoType cargo) const;
	const IndustryStore *Input(CargoType cargo) const;
	bool IsSupplier() const { return this->inputs.empty(); }
};

/** A new industry with empty or partly filled stores. */
Industry MakeIndustry(IndustryKind kind, uint32_t building);

/** How much of a cargo fits in an industry that makes it. */
uint32_t StoreCapacity(const IndustryStore &store);

/** Decides which industries open, like IndustryBuildData in OpenTTD. */
struct IndustryPlanner {
	struct Kind {
		uint32_t chance = 0;
		uint32_t target = 0; ///< Number that is wanted.
		uint32_t longest_wait = 1;
		uint32_t wait = 0;   ///< Turns without trying, after no place was found.
	};
	uint32_t wanted = 0;         ///< Number of industries on the map, in 65536ths.
	uint32_t change_counter = 0; ///< Changes to make, in 65536ths.
	std::array<Kind, INDUSTRY_KINDS> kinds;
};

/** The village or town that an industry is named after. Farms and other industries don't count. */
std::string NameOfPlace(const World &world, Vec2 pos);

/** Why a single building cannot stand here. Empty when it can. */
std::string CheckBuildingSite(const World &world, const Building &building, uint8_t company = 0);

/** Why an industry cannot stand here. Empty when it can. */
std::string CheckIndustrySite(const World &world, IndustryKind kind, Vec2 pos, double heading, uint8_t company = 0);

/** What it costs a company to found an industry, or to look for a place. */
int64_t IndustryPrice(const World &world, IndustryKind kind);

/** Can this kind of industry be founded by a company or open by itself in this year? */
bool IsIndustryAvailable(const World &world, IndustryKind kind);

} // namespace rf

#endif /* RIVERFOLD_SIM_INDUSTRY_H */
