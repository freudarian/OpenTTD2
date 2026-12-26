/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */


/** @file orders.cpp Lists of orders, conditions, timetables, sharing, and groups of trains. Adapted from OpenTTD's src/order_cmd.cpp, src/timetable_cmd.cpp and src/group_cmd.cpp. */

#include "world.h"

#include <algorithm>

namespace rf {

static constexpr uint32_t LONGEST_WAIT = 0xFFFF * 10; ///< Steps in a timetable.
static constexpr size_t MAX_GROUP_NAME = 40;

uint32_t TimetableLength(const std::vector<Order> &orders)
{
	uint32_t length = 0;
	for (const Order &o : orders) {
		if (o.kind == OrderKind::Conditional) continue;
		if (!o.travel_fixed || (o.kind == OrderKind::Station && !o.via && !o.wait_fixed)) return 0;
		length += o.travel + o.TimetabledWait();
	}
	return length;
}

std::string OrderText(const World &world, const Order &order)
{
	auto place = world.Facilities().find(order.station);
	const std::string name = place == world.Facilities().end() ? "a place that is gone" : place->second.name;
	const std::string on_the_way = order.calls && order.kind != OrderKind::Conditional ? ", and stop at stations on the way" : "";
	if (order.kind == OrderKind::Station && order.via) return "Pass " + name + on_the_way;
	if (order.kind == OrderKind::Station) {
		std::string text = "Go to " + name;
		if (order.unload == OrderUnload::Everything) text += ", unload everything";
		if (order.unload == OrderUnload::Transfer) text += ", leave the cargo for another vehicle";
		if (order.unload == OrderUnload::None) text += ", unload nothing";
		if (order.load == OrderLoad::Full) text += ", wait for a full load";
		if (order.load == OrderLoad::FullAny) text += ", wait for a full load of any cargo";
		if (order.load == OrderLoad::None) text += ", load nothing";
		if (order.stop == StopPlace::Near) text += ", stop at the near end";
		if (order.stop == StopPlace::Far) text += ", stop at the far end";
		return text + on_the_way;
	}
	if (order.kind == OrderKind::Depot) {
		const std::string where = order.station == INVALID_ID ? "the nearest depot" : name;
		if (order.refit < CargoType::End) return "Go to " + where + " and refit for " + GetCargoSpec(order.refit).name;
		switch (order.depot) {
			case DepotAction::IfNeeded: return "Service at " + where + " if needed";
			case DepotAction::Stop: return "Go to " + where + " and stop";
			case DepotAction::Unbunch: return "Go to " + where + " and wait for some distance";
			default: return "Service at " + where;
		}
	}
	const std::string jump = "Jump to order " + std::to_string(order.jump + 1);
	static const char *const comparators[] = {" is ", " is not ", " is less than ", " is at most ", " is more than ", " is at least "};
	auto compare = [&](const char *what, const char *unit) {
		return jump + " when " + what + comparators[std::min<size_t>(static_cast<size_t>(order.comparator), 5)] + std::to_string(order.value) + unit;
	};
	switch (order.condition) {
		case OrderCondition::Load: return compare("the load", "%");
		case OrderCondition::Reliability: return compare("the reliability", "%");
		case OrderCondition::BestReliability: return compare("the best reliability", "%");
		case OrderCondition::TopSpeed: return compare("the top speed", " km/h");
		case OrderCondition::Age: return compare("the age", " years");
		case OrderCondition::YearsLeft: return compare("the time until it is old", " years");
		case OrderCondition::NeedsService: return jump + (order.comparator == OrderComparator::IsFalse ? " when no service is needed" : " when a service is needed");
		default: return jump;
	}
}

/* ---- Following orders. ---- */

static uint32_t CountGoals(const Carrier &train)
{
	return static_cast<uint32_t>(std::count_if(train.orders.begin(), train.orders.end(), [](const Order &o) { return o.kind != OrderKind::Conditional; }));
}

bool Carrier::HasGoals() const { return CountGoals(*this) >= 2; }

bool Carrier::HasDepotOrder() const
{
	return std::any_of(this->orders.begin(), this->orders.end(), [](const Order &o) { return o.kind == OrderKind::Depot; });
}

static void Advance(Carrier &train)
{
	train.current_order = (train.current_order + 1) % static_cast<uint32_t>(train.orders.size());
}

/** Adapted from ProcessConditionalOrder() in OpenTTD's src/order_cmd.cpp. */
bool World::IsConditionTrue(const Carrier &train, const Order &order) const
{
	const Vehicle &front = train.vehicles[0];
	auto percent = [](uint32_t reliability) { return reliability * 101 >> 16; };
	auto years = [](int32_t days) { return static_cast<uint32_t>(std::max(days, 0) / 360); };
	uint32_t now = 0;
	switch (order.condition) {
		case OrderCondition::Load: now = train.Amount() * 100 / std::max(train.Capacity(), 1u); break;
		case OrderCondition::Reliability: now = percent(front.life.reliability); break;
		case OrderCondition::BestReliability: now = percent(this->Model(front.kind).reliability); break;
		case OrderCondition::TopSpeed: now = static_cast<uint32_t>(train.TopSpeed()); break;
		case OrderCondition::Age: now = years(static_cast<int32_t>(front.life.age)); break;
		case OrderCondition::NeedsService: now = this->NeedsService(train) ? 1 : 0; break;
		case OrderCondition::YearsLeft: now = years(static_cast<int32_t>(front.life.old_at) - static_cast<int32_t>(front.life.age) + 359); break;
		default: return true;
	}
	switch (order.comparator) {
		case OrderComparator::Equal: return now == order.value;
		case OrderComparator::NotEqual: return now != order.value;
		case OrderComparator::Less: return now < order.value;
		case OrderComparator::LessOrEqual: return now <= order.value;
		case OrderComparator::More: return now > order.value;
		case OrderComparator::MoreOrEqual: return now >= order.value;
		case OrderComparator::IsTrue: return now != 0;
		default: return now == 0;
	}
}

/**
 * Skip orders that do not lead anywhere now, until there is one with a goal.
 * @return False if the conditions run in a circle.
 */
bool World::ProcessOrders(Carrier &train)
{
	for (size_t i = 0; i <= train.orders.size(); i++) {
		const Order &order = train.orders[train.current_order];
		if (order.kind == OrderKind::Conditional) {
			if (this->IsConditionTrue(train, order)) {
				this->UpdateTimetable(train, false);
				train.current_order = std::min(order.jump, static_cast<uint32_t>(train.orders.size() - 1));
				train.clock.time += train.orders[train.current_order].TimetabledTravel();
			} else {
				this->UpdateTimetable(train, true);
				Advance(train);
			}
		} else if (order.kind == OrderKind::Depot && order.depot == DepotAction::IfNeeded && !this->NeedsService(train)) {
			this->UpdateTimetable(train, true);
			Advance(train);
		} else {
			return true;
		}
	}
	return false;
}

/** The train stands in the depot of its order. */
void World::FollowDepotOrder(TrainID id, Carrier &train)
{
	const DepotAction action = train.orders[train.current_order].depot;
	const CargoType refit = train.orders[train.current_order].refit;
	this->RenewCarrier(id, train);
	this->ServiceTrain(train);
	if (refit != CargoType::End) {
		const CommandResult result = this->Refit(train, refit);
		if (result.Succeeded()) {
			train.costs += result.cost;
		} else {
			train.running = false;
			train.status = TrainStatus::InDepot;
			this->AddTrainNews(NewsType::RefitFailed, id, train);
		}
	}
	this->UpdateTimetable(train, true);
	Advance(train);
	TrainClock &clock = train.clock;
	if (action == DepotAction::Stop) {
		clock.ForgetDistance();
		train.running = false;
		train.status = TrainStatus::InDepot;
		this->AddTrainNews(NewsType::TrainInDepot, id, train);
	} else if (action == DepotAction::Unbunch) {
		if (clock.last_departure > 0) {
			/* One bad trip should not change the average too much. */
			const uint32_t measured = static_cast<uint32_t>(this->tick - clock.last_departure);
			clock.round_trip = clock.round_trip == 0 ? measured : std::clamp(measured, clock.round_trip / 2, clock.round_trip * 2);
		}
		clock.unbunching = true;
	}
}

/**
 * Keep a train in the depot until it is its turn, like IsWaitingForUnbunching() and LeaveUnbunchingDepot() in OpenTTD.
 * @return True while it waits.
 */
bool World::TickUnbunching(Carrier &train)
{
	TrainClock &clock = train.clock;
	if (!clock.unbunching) return false;
	const std::vector<Carrier *> sharers = this->SharersOf(train);
	if (sharers.size() > 1 && clock.next_departure > this->tick) {
		train.status = TrainStatus::InDepot;
		return true;
	}
	clock.unbunching = false;
	clock.last_departure = this->tick;
	clock.late = 0;
	uint32_t count = 0;
	uint64_t total = 0;
	for (const Carrier *t : sharers) {
		if (!t->running) continue;
		count++;
		total += t->clock.round_trip;
	}
	count = std::max(count, 1u);
	const uint64_t next = this->tick + std::max<uint64_t>(total / count / count, 1);
	for (Carrier *t : sharers) {
		if (t->running) t->clock.next_departure = next;
	}
	return false;
}

/* ---- Timetables. ---- */

/** Steps that a train has to stay at its station, counted from its arrival. */
uint32_t World::StepsToStay(const Carrier &train) const
{
	const Order &order = train.orders[train.current_order];
	if (!order.wait_fixed || (train.clock.measuring && !train.clock.keep_waits)) return 0;
	return static_cast<uint32_t>(std::max<int64_t>(int64_t{order.wait} - train.clock.late, 0));
}

/**
 * A train arrives or leaves. Adapted from UpdateVehicleTimetable() in OpenTTD's src/timetable_cmd.cpp.
 * @param travelling True when it arrives.
 */
void World::UpdateTimetable(Carrier &train, bool travelling)
{
	TrainClock &clock = train.clock;
	const uint32_t taken = clock.time;
	clock.time = 0;
	if (train.current_order >= train.orders.size()) return;
	const Order order = train.orders[train.current_order];

	const bool round_is_done = train.current_order == 0 && travelling;
	if (round_is_done) {
		const bool just_started = !clock.started;
		if (clock.start != 0) {
			clock.late = static_cast<int32_t>(static_cast<int64_t>(this->tick) - static_cast<int64_t>(clock.start));
			clock.start = 0;
		}
		clock.started = true;
		if (just_started) return;
	}
	if (!clock.started) return;

	const bool measure_wait = !order.wait_fixed || (clock.measuring && !clock.keep_waits);
	if (order.kind != OrderKind::Conditional && (travelling || taken > order.wait || measure_wait)) {
		/* In whole seconds, and never nothing. */
		const uint32_t time = (std::max(taken, 1u) + TICKS_PER_SECOND - 1) / TICKS_PER_SECOND * TICKS_PER_SECOND;
		for (Carrier *t : this->SharersOf(train)) {
			Order &o = t->orders[train.current_order];
			if (travelling && (clock.measuring || !o.travel_fixed)) {
				o.travel = time;
				o.travel_fixed = clock.measuring;
			} else if (!travelling && (clock.measuring || !o.wait_fixed)) {
				o.wait = time;
				o.wait_fixed = clock.measuring;
			}
		}
	}

	const bool measuring = clock.measuring;
	if (round_is_done) clock.measuring = clock.keep_waits = false;
	if (measuring) return;

	const int32_t planned = static_cast<int32_t>(travelling ? order.TimetabledTravel() : order.TimetabledWait());
	if (planned == 0 && (travelling || clock.late >= 0)) return;
	clock.late -= planned - static_cast<int32_t>(taken);
	/* Being a whole round late is the same as being on time. */
	const int32_t round = static_cast<int32_t>(TimetableLength(train.orders));
	if (clock.late > planned && round > 0 && clock.late > round) clock.late %= round;
}

CommandResult World::Run(const SetTimetable &command, CompanyID company)
{
	Carrier *t = this->OwnCarrier(command.train, company);
	if (t == nullptr || t->test) return {"There is no such vehicle."};
	if (command.order != INVALID_ORDER && command.order >= t->orders.size()) return {"There is no such order."};
	if (command.field >= TimetableField::End || command.value > (command.field == TimetableField::TopSpeed ? 1000u : LONGEST_WAIT)) return {"This is not possible in a timetable."};
	bool changed = false;
	for (Carrier *sharer : this->SharersOf(*t)) {
		for (size_t i = 0; i < sharer->orders.size(); i++) {
			if (command.order != INVALID_ORDER && command.order != i) continue;
			Order &o = sharer->orders[i];
			if (o.kind == OrderKind::Conditional || (command.field == TimetableField::Wait && (o.kind != OrderKind::Station || o.via))) continue;
			changed = true;
			if (command.field == TimetableField::TopSpeed) {
				o.top_speed = command.value;
			} else {
				(command.field == TimetableField::Wait ? o.wait : o.travel) = command.value;
				(command.field == TimetableField::Wait ? o.wait_fixed : o.travel_fixed) = command.fixed;
			}
		}
	}
	if (!changed) return {"This order has no times."};
	return {};
}

CommandResult World::Run(const StartTimetable &command, CompanyID company)
{
	Carrier *t = this->OwnCarrier(command.train, company);
	if (t == nullptr || t->test) return {"There is no such vehicle."};
	/* Up to 15 years from now, or one year ago. */
	if (command.start == 0 || command.start > this->tick + 15ull * calendar::YEAR || command.start + calendar::YEAR < this->tick) return {"Choose a time closer to today."};
	std::vector<Carrier *> trains = {t};
	const uint32_t round = TimetableLength(t->orders);
	if (command.spread) {
		if (round == 0) return {"The timetable is not complete yet."};
		trains = this->SharersOf(*t);
		/* Whoever goes first now also starts first. */
		std::stable_sort(trains.begin(), trains.end(), [](const Carrier *a, const Carrier *b) { return a->current_order > b->current_order; });
	}
	for (size_t i = 0; i < trains.size(); i++) {
		trains[i]->clock.late = 0;
		trains[i]->clock.started = false;
		trains[i]->clock.start = command.start + uint64_t{round} * i / trains.size();
		trains[i]->clock.ForgetDistance();
	}
	return {};
}

CommandResult World::Run(const MeasureTimetable &command, CompanyID company)
{
	Carrier *t = this->OwnCarrier(command.train, company);
	if (t == nullptr || t->test) return {"There is no such vehicle."};
	/* Only one of the trains with these orders can fill in the timetable. */
	for (Carrier *sharer : this->SharersOf(*t)) sharer->clock.measuring = sharer->clock.keep_waits = false;
	if (command.on) {
		t->clock.measuring = true;
		t->clock.keep_waits = command.keep_waits;
		t->clock.started = false;
		t->clock.start = 0;
		t->clock.late = 0;
	}
	return {};
}

CommandResult World::Run(const ForgetLateness &command, CompanyID company)
{
	Carrier *t = this->OwnCarrier(command.train, company);
	if (t == nullptr || t->test) return {"There is no such vehicle."};
	std::vector<Carrier *> trains = {t};
	if (command.all) trains = this->SharersOf(*t);
	int32_t most = t->clock.late;
	for (const Carrier *sharer : trains) most = std::max(most, sharer->clock.late);
	/* Together they keep their distance: only the latest one is on time after this. */
	for (Carrier *sharer : trains) sharer->clock.late -= most;
	return {};
}

/* ---- Changing lists of orders. ---- */

std::vector<Carrier *> World::SharersOf(Carrier &train)
{
	std::vector<Carrier *> sharers;
	if (train.sharing == 0) return {&train};
	for (const auto &[id, t] : this->Carriers()) {
		if (t->sharing == train.sharing) sharers.push_back(t);
	}
	return sharers;
}

/** @return What is wrong, or nothing. */
std::string World::CheckOrder(const Order &order, const Carrier &carrier) const
{
	if (order.kind == OrderKind::Conditional) {
		if (order.condition >= OrderCondition::End || order.comparator >= OrderComparator::End) return "This condition is not possible.";
		const bool yes_or_no = order.comparator == OrderComparator::IsTrue || order.comparator == OrderComparator::IsFalse;
		if (order.condition != OrderCondition::Always && yes_or_no != (order.condition == OrderCondition::NeedsService)) return "This condition is not possible.";
		const bool percent = order.condition == OrderCondition::Load || order.condition == OrderCondition::Reliability || order.condition == OrderCondition::BestReliability;
		if (order.value > (percent ? 100u : 2047u)) return "This number is too high.";
		return {};
	}
	if (order.kind >= OrderKind::End || order.depot >= DepotAction::End || order.stop >= StopPlace::End) return "This order is not possible.";
	/* As in CmdOrderRefit() of OpenTTD: a train always goes to a depot for this, and does not stay there. Only add-ons have vehicles that do it at a station. */
	if (order.refit != CargoType::End) {
		if (order.refit > CargoType::End) return "This order is not possible.";
		if (order.kind != OrderKind::Depot) return "Vehicles can only be refitted in a depot.";
		if (order.depot == DepotAction::IfNeeded || order.depot == DepotAction::Stop) return "A vehicle that is refitted always goes to the depot, and goes on after that.";
		if (std::none_of(carrier.vehicles.begin(), carrier.vehicles.end(), [&](const Vehicle &v) { return CanRefit(v.kind, order.refit, this->land->GetClimate()); })) return "Nothing here can be refitted for " + std::string(GetCargoSpec(order.refit).name) + ".";
	}
	if (order.kind == OrderKind::Depot && order.station == INVALID_ID) return {};
	auto it = this->facilities.find(order.station);
	const VehicleClass type = ClassOf(carrier.vehicles[0].kind);
	const bool on_road = type == VehicleClass::Road, by_ship = type == VehicleClass::Ship;
	const bool buoy = it != this->facilities.end() && it->second.kind == FacilityKind::Buoy;
	const bool found = it != this->facilities.end() && (buoy || it->second.owner == carrier.owner);
	if (by_ship && order.calls) return "Ships do not stop on their way.";
	if (buoy && !by_ship) return "Only ships can go by a buoy.";
	if (order.kind == OrderKind::Depot) {
		if (by_ship && (!found || it->second.kind != FacilityKind::ShipDepot)) return "Choose one of your own ship depots.";
		if (!by_ship && (!found || it->second.kind != (on_road ? FacilityKind::RoadDepot : FacilityKind::Depot))) return on_road ? "Choose one of your own road depots." : "Choose one of your own depots.";
	} else if (found && it->second.kind == FacilityKind::Waypoint) {
		if (type != VehicleClass::Train) return "Only trains can go past a waypoint.";
		if (!it->second.IsWaypoint()) return "Choose the first track of this waypoint.";
		if (!order.via) return "Trains cannot stop at a waypoint.";
	} else if (!buoy) {
		if (!found || !it->second.TakesCargo()) return "Choose one of your own stations.";
		if (!it->second.IsStation()) return "Choose the station, and not one of its other platforms.";
		if (by_ship && !it->second.Has(FacilityKind::Dock)) return "Ships only go to stations with a dock.";
		if (type == VehicleClass::Train && !it->second.Has(FacilityKind::Station)) return "Trains only go to railway stations.";
		if (on_road && !it->second.Has(FacilityKind::BusStop) && !it->second.Has(FacilityKind::TruckStop)) return "Buses and trucks only go to stops along a road.";
		if (on_road && this->PlatformsFor(order.station, carrier).empty() && GetVehicleSpec(carrier.vehicles[0].kind).tram) return "Trams need a stop for passengers on a road with tram tracks.";
		if (on_road && this->PlatformsFor(order.station, carrier).empty()) return it->second.Has(FacilityKind::BusStop) ? "Only buses can use a bus stop." : "Buses need a bus stop.";
	}
	if (order.load != OrderLoad::IfPossible && order.load != OrderLoad::Full && order.load != OrderLoad::FullAny && order.load != OrderLoad::None) return "This order is not possible.";
	if (order.unload != OrderUnload::IfPossible && order.unload != OrderUnload::Everything && order.unload != OrderUnload::Transfer && order.unload != OrderUnload::None) return "This order is not possible.";
	if (order.wait > LONGEST_WAIT || order.travel > LONGEST_WAIT || order.top_speed > 1000) return "This is not possible in a timetable.";
	return {};
}

CommandResult World::Run(const SetOrders &command, CompanyID company)
{
	Carrier *t = this->OwnCarrier(command.train, company);
	if (t == nullptr || t->test) return {"There is no such vehicle."};
	if (command.orders.size() > rules::MAX_ORDERS) return {"This vehicle has too many orders."};
	for (const Order &o : command.orders) {
		if (std::string error = this->CheckOrder(o, *t); !error.empty()) return {error};
		if (o.kind == OrderKind::Conditional && o.jump >= command.orders.size()) return {"There is no order to jump to."};
	}
	for (Carrier *sharer : this->SharersOf(*t)) {
		sharer->orders = command.orders;
		sharer->clock.ForgetDistance();
		if (sharer->current_order >= sharer->orders.size()) sharer->current_order = 0;
	}
	return {};
}

CommandResult World::Run(const InsertOrder &command, CompanyID company)
{
	Carrier *t = this->OwnCarrier(command.train, company);
	if (t == nullptr || t->test) return {"There is no such vehicle."};
	if (t->orders.size() >= rules::MAX_ORDERS) return {"This vehicle has too many orders."};
	if (std::string error = this->CheckOrder(command.order, *t); !error.empty()) return {error};
	const uint32_t at = std::min(command.index, static_cast<uint32_t>(t->orders.size()));
	if (command.order.kind == OrderKind::Conditional && command.order.jump >= t->orders.size()) return {"There is no order to jump to."};
	for (Carrier *sharer : this->SharersOf(*t)) {
		sharer->orders.insert(sharer->orders.begin() + at, command.order);
		/* The number to jump to is the one before the change, also in the new order. */
		for (Order &o : sharer->orders) {
			if (o.kind == OrderKind::Conditional && o.jump >= at) o.jump++;
		}
		/* A train at a station finishes what it does there. */
		if (at < sharer->current_order || (at == sharer->current_order && sharer->at_station != INVALID_ID)) sharer->current_order++;
		sharer->current_order %= static_cast<uint32_t>(sharer->orders.size());
		sharer->clock.ForgetDistance();
	}
	return {};
}

/** Take an order out of the list of one train. */
static void EraseOrder(Carrier &train, uint32_t index)
{
	train.orders.erase(train.orders.begin() + index);
	for (Order &o : train.orders) {
		if (o.kind != OrderKind::Conditional) continue;
		if (o.jump > index) o.jump--;
		if (o.jump >= train.orders.size()) o.jump = 0;
	}
	if (train.current_order > index) train.current_order--;
	if (train.current_order >= train.orders.size()) train.current_order = 0;
	train.clock.ForgetDistance();
}

CommandResult World::Run(const DeleteOrder &command, CompanyID company)
{
	Carrier *t = this->OwnCarrier(command.train, company);
	if (t == nullptr || t->test) return {"There is no such vehicle."};
	if (command.index >= t->orders.size()) return {"There is no such order."};
	for (Carrier *sharer : this->SharersOf(*t)) EraseOrder(*sharer, command.index);
	return {};
}

/** Forget orders for stations and depots that are gone. */
void World::PruneOrders(Carrier &train)
{
	for (uint32_t i = 0; i < train.orders.size();) {
		const Order &o = train.orders[i];
		if (o.kind == OrderKind::Conditional || (o.kind == OrderKind::Depot && o.station == INVALID_ID) || this->facilities.contains(o.station)) {
			i++;
		} else {
			EraseOrder(train, i);
		}
	}
	if (train.current_order >= train.orders.size()) train.current_order = 0;
}

CommandResult World::Run(const MoveOrder &command, CompanyID company)
{
	Carrier *t = this->OwnCarrier(command.train, company);
	if (t == nullptr || t->test) return {"There is no such vehicle."};
	if (command.from >= t->orders.size() || command.to >= t->orders.size()) return {"There is no such order."};
	auto moved = [&command](uint32_t i) {
		if (i == command.from) return command.to;
		if (i > command.from && i <= command.to) return i - 1;
		if (i < command.from && i >= command.to) return i + 1;
		return i;
	};
	for (Carrier *sharer : this->SharersOf(*t)) {
		const Order order = sharer->orders[command.from];
		sharer->orders.erase(sharer->orders.begin() + command.from);
		sharer->orders.insert(sharer->orders.begin() + command.to, order);
		for (Order &o : sharer->orders) {
			if (o.kind == OrderKind::Conditional) o.jump = moved(o.jump);
		}
		sharer->current_order = moved(sharer->current_order);
		sharer->clock.ForgetDistance();
	}
	return {};
}

CommandResult World::Run(const ChangeOrder &command, CompanyID company)
{
	Carrier *t = this->OwnCarrier(command.train, company);
	if (t == nullptr || t->test) return {"There is no such vehicle."};
	if (command.index >= t->orders.size()) return {"There is no such order."};
	if (std::string error = this->CheckOrder(command.order, *t); !error.empty()) return {error};
	if (command.order.kind == OrderKind::Conditional && command.order.jump >= t->orders.size()) return {"There is no order to jump to."};
	for (Carrier *sharer : this->SharersOf(*t)) sharer->orders[command.index] = command.order;
	return {};
}

CommandResult World::Run(const SkipOrder &command, CompanyID company)
{
	Carrier *t = this->OwnCarrier(command.train, company);
	if (t == nullptr) return {"There is no such vehicle."};
	if (t->orders.size() < 2) return {"This vehicle has no other order."};
	if (command.to != INVALID_ORDER && command.to >= t->orders.size()) return {"There is no such order."};
	t->current_order = command.to != INVALID_ORDER ? command.to : (t->current_order + 1) % static_cast<uint32_t>(t->orders.size());
	t->clock.unbunching = false;
	return {};
}

/** Let a train use the orders of another. */
void World::TakeOrders(Carrier &train, Carrier &from, bool share)
{
	train.orders = from.orders;
	if (train.current_order >= train.orders.size()) train.current_order = 0;
	train.clock = {};
	train.sharing = 0;
	if (!share) return;
	if (from.sharing == 0) from.sharing = this->next_id++;
	train.sharing = from.sharing;
}

CommandResult World::Run(const CopyOrders &command, CompanyID company)
{
	Carrier *t = this->OwnCarrier(command.train, company);
	if (t == nullptr || t->test) return {"There is no such vehicle."};
	if (command.from == INVALID_ID) {
		if (this->SharersOf(*t).size() < 2) return {"This vehicle has its own orders already."};
		t->sharing = 0;
		return {};
	}
	Carrier *from = this->OwnCarrier(command.from, company);
	if (from == nullptr || from->test || from == t) return {"Choose another vehicle."};
	if (command.share && from->sharing != 0 && from->sharing == t->sharing) return {"These vehicles share their orders already."};
	for (const Order &o : from->orders) {
		if (std::string error = this->CheckOrder(o, *t); !error.empty()) return {std::move(error)};
	}
	this->TakeOrders(*t, *from, command.share);
	return {};
}

CommandResult World::Run(const CloneTrain &command, CompanyID company)
{
	Carrier *from = this->OwnCarrier(command.train, company);
	if (from == nullptr || from->test) return {"There is no such vehicle."};
	std::vector<VehicleKind> kinds;
	for (const Vehicle &v : from->vehicles) kinds.push_back(v.kind);
	CommandResult result = IsShip(kinds[0]) ? this->Run(BuyShip{command.depot, kinds[0], from->vehicles[0].cargo_type}, company) : IsRoadVehicle(kinds[0]) ? this->Run(BuyRoadVehicle{command.depot, kinds[0]}, company) : this->BuildTrain(command.depot, kinds, company);
	if (!result.Succeeded()) return result;
	for (uint32_t i = 0; i < kinds.size(); i++) {
		const CargoType cargo = this->GetCarrier(command.train)->vehicles[i].cargo_type;
		if (this->GetCarrier(result.id)->vehicles[i].cargo_type == cargo) continue;
		const CommandResult refitted = this->Refit(*this->OwnCarrier(result.id, company), cargo, i);
		if (!refitted.Succeeded()) result.note = "There is not enough money to refit it for the same cargo.";
		result.cost += refitted.cost;
	}
	Carrier &t = *this->OwnCarrier(result.id, company);
	from = this->OwnCarrier(command.train, company);
	this->TakeOrders(t, *from, command.share);
	t.group = from->group;
	t.life.service_days = from->life.service_days;
	t.life.own_service_days = from->life.own_service_days;
	t.life.service_percent = from->life.service_percent;
	return result;
}

/** Tell a company about trains that cannot do much with their orders, like CheckOrders() in OpenTTD. */
void World::ReviewOrders(TrainID id, Carrier &train)
{
	if (!train.running || train.life.to_service || &train != this->SharersOf(train)[0]) return;
	if (std::count_if(train.orders.begin(), train.orders.end(), [](const Order &o) { return o.kind == OrderKind::Station; }) < 2) {
		this->AddTrainNews(NewsType::OrdersNeedWork, id, train, 0);
	} else if (train.orders.front().kind == OrderKind::Station && train.orders.front() == train.orders.back()) {
		this->AddTrainNews(NewsType::OrdersNeedWork, id, train, 1);
	}
}

/* ---- Groups. ---- */

TrainGroup *World::OwnGroup(uint32_t id, CompanyID company)
{
	auto it = this->groups.find(id);
	return it == this->groups.end() || it->second.owner != company ? nullptr : &it->second;
}

bool World::IsInGroup(uint32_t group, uint32_t parent) const
{
	while (group != 0 && group != parent) group = this->groups.at(group).parent;
	return group == parent;
}

uint8_t World::ColourOf(const Carrier &train) const
{
	for (uint32_t g = train.group; g != 0; g = this->groups.at(g).parent) {
		if (this->groups.at(g).colour != TrainGroup::NO_COLOUR) return this->groups.at(g).colour;
	}
	return this->GetCompany(train.owner).colour;
}

CommandResult World::Run(const CreateGroup &command, CompanyID company)
{
	if (command.parent != 0 && this->OwnGroup(command.parent, company) == nullptr) return {"There is no such group."};
	if (command.name.size() > MAX_GROUP_NAME) return {"This name is too long."};
	const uint32_t id = this->next_id++;
	TrainGroup group;
	group.owner = company;
	group.parent = command.parent;
	const size_t count = static_cast<size_t>(std::count_if(this->groups.begin(), this->groups.end(), [company](const auto &item) { return item.second.owner == company; }));
	group.name = command.name.empty() ? "Group " + std::to_string(count + 1) : command.name;
	/* A new group follows the one it is in. */
	if (command.parent != 0) group.protect = this->groups.at(command.parent).protect;
	this->groups.emplace(id, std::move(group));
	return {{}, 0, id};
}

CommandResult World::Run(const ChangeGroup &command, CompanyID company)
{
	TrainGroup *group = this->OwnGroup(command.group, company);
	if (group == nullptr) return {"There is no such group."};
	const TrainGroup &to = command.to;
	if (to.name.empty() || to.name.size() > MAX_GROUP_NAME) return {"Choose a name of 1 to 40 characters."};
	if ((to.colour != TrainGroup::NO_COLOUR && to.colour >= 16) || (to.second_colour != TrainGroup::NO_COLOUR && to.second_colour >= 16)) return {"There is no such colour."};
	if (to.parent != 0 && (this->OwnGroup(to.parent, company) == nullptr || this->IsInGroup(to.parent, command.group))) return {"A group cannot be inside itself."};
	*group = to;
	group->owner = company;
	return {};
}

/** Its trains go to no group, and the groups inside it are gone too. */
void World::EraseGroup(uint32_t id)
{
	std::vector<uint32_t> inside;
	for (const auto &[other, g] : this->groups) {
		if (g.parent == id) inside.push_back(other);
	}
	for (uint32_t other : inside) this->EraseGroup(other);
	const CompanyID owner = this->groups.at(id).owner;
	for (const auto &[train, t] : this->Carriers()) {
		if (t->group == id) t->group = 0;
	}
	std::erase_if(this->Owner(owner).replacements, [id](const ReplaceRule &r) { return r.group == id; });
	this->groups.erase(id);
}

CommandResult World::Run(const DeleteGroup &command, CompanyID company)
{
	if (this->OwnGroup(command.group, company) == nullptr) return {"There is no such group."};
	this->EraseGroup(command.group);
	return {};
}

CommandResult World::Run(const AddToGroup &command, CompanyID company)
{
	Carrier *t = this->OwnCarrier(command.train, company);
	if (t == nullptr || t->test) return {"There is no such vehicle."};
	uint32_t group = command.group;
	if (group == NEW_GROUP) group = this->Run(CreateGroup{}, company).id;
	if (group != 0 && this->OwnGroup(group, company) == nullptr) return {"There is no such group."};
	t->group = group;
	if (command.sharers) {
		for (Carrier *sharer : this->SharersOf(*t)) sharer->group = group;
	}
	return {{}, 0, group};
}

} // namespace rf
