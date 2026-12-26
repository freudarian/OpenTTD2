/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */


/** @file orders.h What a train does, where, and when. */

#ifndef RIVERFOLD_SIM_ORDERS_H
#define RIVERFOLD_SIM_ORDERS_H

#include "planner.h"

#include <string>
#include <vector>

namespace rf {

/** What to pick up at a station. The values are those of OrderLoadType in OpenTTD's src/order_type.h. */
enum class OrderLoad : uint8_t {
	IfPossible = 0,
	Full = 2,    ///< Wait until every wagon is full.
	FullAny = 3, ///< Wait until all wagons for one kind of cargo are full.
	None = 4
};

/** What to drop at a station. The values are those of OrderUnloadType in OpenTTD's src/order_type.h. */
enum class OrderUnload : uint8_t {
	IfPossible = 0, ///< What somebody here takes.
	Everything = 1, ///< The rest goes on the platform.
	Transfer = 2,   ///< All of it goes on the platform, for another train.
	None = 4
};

enum class OrderKind : uint8_t {
	Station,
	Depot,
	Conditional, ///< Go on with another order, if something is true.
	End
};

/** What to do in a depot. A train always gets a service there. */
enum class DepotAction : uint8_t {
	Always,
	IfNeeded, ///< Only go there when it is time for a service.
	Stop,
	Unbunch,  ///< Wait there until there is some distance to the train before it. Only for trains that share orders.
	End
};

/** What a conditional order looks at. */
enum class OrderCondition : uint8_t {
	Load,            ///< Per cent.
	Reliability,     ///< Per cent.
	BestReliability, ///< Per cent, after a service.
	TopSpeed,        ///< km/h
	Age,             ///< Years.
	NeedsService,
	Always,
	YearsLeft,       ///< Until it is old.
	End
};

enum class OrderComparator : uint8_t { Equal, NotEqual, Less, LessOrEqual, More, MoreOrEqual, IsTrue, IsFalse, End };

/** Where along the platform a train stops. The values are not those of OrderStopLocation in OpenTTD, because the middle comes first here. */
enum class StopPlace : uint8_t { Middle, Near, Far, End };

struct Order {
	uint32_t station = INVALID_ID; ///< Or a depot. INVALID_ID for the nearest depot.
	OrderLoad load = OrderLoad::IfPossible;
	OrderUnload unload = OrderUnload::IfPossible;

	OrderKind kind = OrderKind::Station;
	DepotAction depot = DepotAction::Always;
	OrderCondition condition = OrderCondition::Always;
	OrderComparator comparator = OrderComparator::Equal;
	uint32_t value = 0;     ///< To compare with.
	uint32_t jump = 0;      ///< Number of the order that comes next if the condition is true.

	uint32_t wait = 0;      ///< Steps to stay. Measured, unless wait_fixed is set.
	uint32_t travel = 0;    ///< Steps to get here. Measured, unless travel_fixed is set.
	bool wait_fixed = false;   ///< Is this in the timetable?
	bool travel_fixed = false; ///< Is this in the timetable?
	bool via = false;       ///< Only pass this station, without stopping if possible.
	bool calls = false;     ///< Stop at every station of the company on the way here.
	uint32_t top_speed = 0; ///< km/h on the way here, or 0 for no limit.
	StopPlace stop = StopPlace::Middle; ///< Only for trains.
	CargoType refit = CargoType::End; ///< In a depot: make the train ready for this cargo. End: leave it as it is.

	bool operator==(const Order &) const = default;
	uint32_t TimetabledWait() const { return this->wait_fixed ? this->wait : 0; }
	uint32_t TimetabledTravel() const { return this->travel_fixed ? this->travel : 0; }
};

/** How a train keeps to its timetable, and its distance to the others. */
struct TrainClock {
	uint32_t time = 0;     ///< Steps since the last arrival or departure.
	int32_t late = 0;      ///< Steps, negative when it is early.
	uint64_t start = 0;    ///< Step in which the timetable starts, or 0.
	bool started = false;
	bool measuring = false;  ///< The next round fills in the timetable.
	bool keep_waits = false; ///< While it does so, waiting times only get longer.
	bool emptied = false;  ///< Has it unloaded everything at this stop?

	bool unbunching = false;     ///< It waits in a depot for its turn.
	uint64_t last_departure = 0; ///< From that depot, or 0.
	uint64_t next_departure = 0;
	uint32_t round_trip = 0;     ///< Steps.

	void ForgetDistance()
	{
		this->unbunching = false;
		this->last_departure = this->next_departure = 0;
		this->round_trip = 0;
	}
};

enum class TimetableField : uint8_t { Wait, Travel, TopSpeed, End };

/** Trains that belong together. A group can be part of another group. */
struct TrainGroup {
	static constexpr uint8_t NO_COLOUR = 0xFF;

	std::string name;
	CompanyID owner = 0;
	uint32_t parent = 0;    ///< Another group, or 0.
	uint8_t colour = NO_COLOUR; ///< Instead of the colour of the company or the parent.
	uint8_t second_colour = NO_COLOUR; ///< The same for the second colour.
	bool protect = false;   ///< Rules for all trains do not replace anything here.
};

/** Total time of a timetable, or 0 if something is missing. */
uint32_t TimetableLength(const std::vector<Order> &orders);

/** An order in words. */
std::string OrderText(const class World &world, const Order &order);

} // namespace rf

#endif /* RIVERFOLD_SIM_ORDERS_H */
