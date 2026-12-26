/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file ship.cpp Ships: sailing, locks, depots and services. Adapted from src/ship_cmd.cpp of OpenTTD. */

#include "ship.h"
#include "world.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace rf {

static constexpr double TICK_SECONDS = 1.0 / TICKS_PER_SECOND;
static constexpr double SHARP_TURN = PI / 4; ///< From here on, a ship first turns on the spot.

std::string DescribeShip(const World &world, const Ship &s)
{
	auto place = [&world](FacilityID id) -> std::string {
		auto it = world.Facilities().find(id);
		return it == world.Facilities().end() ? "a dock that is gone" : it->second.name;
	};
	const std::string next = s.current_order < s.orders.size() ? place(s.orders[s.current_order].station) : "";
	switch (s.status) {
		case TrainStatus::Running:
		case TrainStatus::Braking: return s.to_depot ? "On its way to the depot." : "On its way to " + next + ".";
		case TrainStatus::Loading: return "Loads at " + place(s.at_station) + ".";
		case TrainStatus::Unloading: return "Unloads at " + place(s.at_station) + ".";
		case TrainStatus::WaitingForCargo: return "Waits at " + place(s.at_station) + " for a full load.";
		case TrainStatus::WaitingForRoom: return "Waits, because the stores are full.";
		case TrainStatus::NoOrders: return "Needs orders for at least two docks.";
		case TrainStatus::NoRoute: return "Is lost. No water leads to " + (s.to_depot ? "a depot" : next) + ".";
		case TrainStatus::InDepot: return "Lies in the depot. Press Go to start it.";
		default: return "Lies still. Press Go to start it.";
	}
}

/** Depots of its company. */
static std::vector<FacilityID> ShipDepotsOf(const World &world, const Ship &s, double reach = 1e9)
{
	std::vector<FacilityID> depots;
	for (const auto &[id, f] : world.Facilities()) {
		if (f.kind == FacilityKind::ShipDepot && f.owner == s.owner && Distance(f.berth.pos, s.place.pos) <= reach) depots.push_back(id);
	}
	return depots;
}

static WaterPath SeaWay(const World &world, const Ship &s, const std::vector<FacilityID> &targets)
{
	std::vector<WaterPlace> goals;
	for (FacilityID id : targets) goals.push_back(world.Facilities().at(id).berth);
	return world.FindWaterPath(s.place, goals);
}

/** Plan the way to the closest of some targets. */
void World::PlanShip(Ship &s, const std::vector<FacilityID> &targets)
{
	WaterPath path = SeaWay(*this, s, targets);
	const bool was_lost = std::exchange(s.lost, !path.found);
	s.target = targets.empty() ? INVALID_ID : targets[path.target];
	s.path = std::move(path.points);
	std::reverse(s.path.begin(), s.path.end());
	if (!s.lost || was_lost || s.target == INVALID_ID) return;
	this->AddNews(NewsType::NoRoute, s.owner, this->facilities.at(s.target).name);
	this->LinkNews(s, s.target);
}

/** Send a ship that leaves a dock to a depot, when it needs a service and there is one near enough. */
void World::PlanShipService(Ship &s)
{
	if (s.to_depot || s.HasDepotOrder() || !this->NeedsService(s)) return;
	const std::vector<FacilityID> depots = ShipDepotsOf(*this, s, rules::SHIP_DEPOT_REACH);
	if (depots.empty()) return;
	const WaterPath path = SeaWay(*this, s, depots);
	if (path.found && path.length <= rules::SHIP_DEPOT_REACH) s.to_depot = s.life.to_service = true;
}

/** A ship has reached the depot that it sails to. */
void World::EnterShipDepot(TrainID id, Ship &s)
{
	s.depot = s.target;
	s.speed = 0;
	s.path.clear();
	s.target = INVALID_ID;
	s.heading = this->facilities.at(s.depot).heading;
	s.status = TrainStatus::InDepot;
	const bool sent = std::exchange(s.to_depot, false);
	if (!sent && s.current_order < s.orders.size() && s.orders[s.current_order].kind == OrderKind::Depot) return this->FollowDepotOrder(id, s);
	this->RenewShip(id, s);
	this->ServiceTrain(s);
	if (!std::exchange(s.life.to_service, false) && sent) {
		s.running = false;
		this->AddTrainNews(NewsType::TrainInDepot, id, s);
	}
}

/** Buy a new ship for an old one, or another model. */
void World::RenewShip(TrainID id, Ship &s)
{
	Vehicle &old = s.vehicles[0];
	const VehicleKind kind = this->ReplacementFor(s, old);
	if (kind == VehicleKind::End) return;
	if (!this->CanBuyModel(kind, s.owner) || !CanRefit(kind, old.cargo_type, this->land->GetClimate())) return this->AddTrainNews(NewsType::RenewalFailed, id, s, 0);
	Vehicle fresh = this->MakeVehicle(kind);
	fresh.cargo_type = old.cargo_type;
	const Money price = fresh.life.value - old.life.value;
	const Company &company = this->Owner(s.owner);
	if (this->mode == GameMode::Company && company.money - price < company.renew.money) return this->AddTrainNews(NewsType::RenewalFailed, id, s, 2);
	/* The cargo comes along as far as it fits. */
	MovePackets(old.cargo, fresh.cargo, std::min(old.Amount(), GetVehicleSpec(kind).capacity));
	this->WasteCargo(old);
	this->Book(s.owner, LedgerKind::Vehicles, -price);
	old = std::move(fresh);
	s.UpdateValue();
}

void World::RemoveShip(TrainID id)
{
	Ship &s = this->ships.at(id);
	this->PayDelivery(s);
	for (const Vehicle &v : s.vehicles) this->WasteCargo(v);
	this->train_results.erase(id);
	this->DeleteNewsAbout(NewsLinkKind::Ship, id);
	this->ships.erase(id);
}

/** Adapted from ShipController(). */
void World::TickShip(TrainID id, Ship &s)
{
	this->TickCarrier(s);
	const bool broken = this->IsBroken(s);
	if (s.InDepot() && s.running && this->TickUnbunching(s)) return;
	const bool has_orders = s.HasGoals();
	if (s.at_station != INVALID_ID) {
		if (this->StaysAtStation(s)) return;
		if (has_orders && this->ProcessOrders(s)) this->PlanShipService(s);
	}

	/* Where to? */
	auto skip_order = [&]() {
		this->UpdateTimetable(s, true);
		s.current_order = (s.current_order + 1) % static_cast<uint32_t>(s.orders.size());
		s.lost = false;
	};
	std::vector<FacilityID> targets;
	bool any_depot = false;
	Order now;
	if (s.to_depot) {
		targets = ShipDepotsOf(*this, s);
		if (targets.empty()) s.to_depot = s.life.to_service = false;
	} else if (has_orders && this->ProcessOrders(s)) {
		now = s.orders[s.current_order];
		any_depot = now.kind == OrderKind::Depot && now.station == INVALID_ID;
		targets = any_depot ? ShipDepotsOf(*this, s, rules::SHIP_DEPOT_REACH) : this->PlatformsFor(now.station, s);
		if (targets.empty()) skip_order();
	}
	if (s.InDepot()) {
		if (!s.running || targets.empty()) {
			s.status = s.running ? TrainStatus::NoOrders : TrainStatus::InDepot;
			return;
		}
		s.depot = s.target = INVALID_ID;
	}
	const bool go = s.running && !broken && !targets.empty();
	if (go && (std::find(targets.begin(), targets.end(), s.target) == targets.end() || (s.path.empty() && (!s.lost || (this->tick + id) % rules::SHIP_RETRY_TICKS == 0)))) {
		this->PlanShip(s, targets);
		/* As in OpenTTD, a ship without a depot nearby goes on with the next order. */
		if (any_depot && s.lost) return skip_order();
	}

	/* How fast? */
	double limit = go && !s.lost ? s.Spec().top_speed / 3.6 : 0;
	if (now.top_speed > 0) limit = std::min(limit, now.top_speed / 3.6);
	const Facility *goal = go && !s.lost ? &this->facilities.at(s.target) : nullptr;
	const bool passes = goal != nullptr && !s.to_depot && now.kind == OrderKind::Station && (now.via || goal->kind == FacilityKind::Buoy);
	if (goal != nullptr && !passes) limit = std::min(limit, std::max(0.5, std::sqrt(2 * rules::SHIP_BRAKING * Distance(s.place.pos, goal->berth.pos))));

	/* Turn towards the next point, and slow down for a lock. */
	const bool in_lock = !s.path.empty() && s.path.back().pos == s.place.pos && s.path.back().level != s.place.level && s.path.back().canal != INVALID_ID;
	if (!s.path.empty() && !in_lock) {
		const Vec2 way = s.path.back().pos - s.place.pos;
		if (Length(way) > 0.01 && limit > 0) {
			const double turn = WrapAngle(Atan2(way.z, way.x) - s.heading);
			const double most = rules::SHIP_TURN * TICK_SECONDS;
			s.heading = WrapAngle(s.heading + std::clamp(turn, -most, most));
			if (std::abs(turn) > SHARP_TURN) limit = 0;
		}
		for (size_t i = s.path.size(); i-- > 1 && Distance(s.path[i].pos, s.place.pos) < 60;) {
			if (s.path[i].pos == s.path[i - 1].pos && s.path[i].canal != INVALID_ID) limit = std::min(limit, std::max(0.5, std::sqrt(2 * rules::SHIP_BRAKING * Distance(s.path[i].pos, s.place.pos))));
		}
	}
	if (in_lock) {
		s.speed = 0;
		if (s.running && !broken) {
			const double rest = s.path.back().level - s.place.level;
			s.place.level += std::clamp(rest, -rules::LOCK_SPEED, rules::LOCK_SPEED);
			if (std::abs(rest) <= rules::LOCK_SPEED) {
				s.place = s.path.back();
				s.path.pop_back();
			}
			s.status = TrainStatus::Running;
			return;
		}
	} else if (s.speed > limit) {
		s.speed = std::max(limit, s.speed - rules::SHIP_BRAKING * 2 * TICK_SECONDS);
		s.status = TrainStatus::Braking;
	} else if (limit > 0) {
		s.speed = std::min(limit, s.speed + rules::SHIP_ACCELERATION * TICK_SECONDS);
		s.status = TrainStatus::Running;
	}

	/* Sail. */
	double step = s.speed * TICK_SECONDS;
	while (step > 0 && !s.path.empty()) {
		const WaterPlace &next = s.path.back();
		const double distance = Distance(s.place.pos, next.pos);
		if (distance > step) {
			const double part = step / distance;
			const bool same = s.place.canal == next.canal;
			s.place.pos = s.place.pos + (next.pos - s.place.pos) * part;
			s.place.level += (next.level - s.place.level) * part;
			if (same) s.place.at += (next.at - s.place.at) * part;
			break;
		}
		if (distance < 1e-9 && next.canal != INVALID_ID && next.canal == s.place.canal && std::abs(next.level - s.place.level) > 0.01) break; // In a lock.
		step -= distance;
		s.place = next;
		s.path.pop_back();
	}

	if (!go) {
		if (broken && s.speed == 0) s.life.broken_for--;
		if (s.speed == 0) s.status = s.running && !broken ? TrainStatus::NoOrders : TrainStatus::Stopped;
		return;
	}
	if (s.lost) {
		if (s.speed == 0) s.status = TrainStatus::NoRoute;
		return;
	}
	if (passes) {
		if (Distance(s.place.pos, goal->berth.pos) <= rules::BUOY_REACH) skip_order();
	} else if (s.path.empty()) {
		if (s.to_depot || now.kind == OrderKind::Depot) return this->EnterShipDepot(id, s);
		s.speed = 0;
		this->Arrive(s, s.target);
		s.target = INVALID_ID;
	}
}

/* ---- Commands. ---- */

CommandResult World::SendShipToDepot(Ship &s)
{
	if (s.InDepot()) return {"It is in the depot already."};
	const std::vector<FacilityID> depots = ShipDepotsOf(*this, s);
	if (depots.empty()) return {"You have no ship depot yet."};
	if (!SeaWay(*this, s, depots).found) return {"No water leads to a depot of yours."};
	s.to_depot = s.running = true;
	s.life.to_service = false;
	return {};
}

CommandResult World::Run(const BuyShip &command, CompanyID company)
{
	auto depot = this->facilities.find(command.depot);
	if (depot == this->facilities.end() || depot->second.kind != FacilityKind::ShipDepot || depot->second.owner != company) return {"Choose one of your ship depots first."};
	if (!IsShip(command.kind)) return {"This is not a ship."};
	if (!this->CanBuyModel(command.kind, company)) return {"This model is not for sale."};
	const CargoType cargo = command.cargo == CargoType::End ? GetVehicleSpec(command.kind).cargo : command.cargo;
	if (!CanRefit(command.kind, cargo, this->land->GetClimate())) return {"This ship cannot carry that cargo."};
	if (std::count_if(this->ships.begin(), this->ships.end(), [company](const auto &s) { return s.second.owner == company; }) >= this->settings.max_ships) return {"You have the most ships that a company can have."};
	const Money price = this->ModelPrice(command.kind);
	const Money refit = this->mode == GameMode::Creative || cargo == GetVehicleSpec(command.kind).cargo ? 0 : this->ConstructionPrice(rules::REFIT_PRICE);
	if (!this->CanPay(company, price + refit)) return {"There is not enough money for this."};

	Ship s;
	s.owner = company;
	s.vehicles.push_back(this->MakeVehicle(command.kind));
	s.vehicles[0].cargo_type = cargo;
	s.name = "Ship " + std::to_string(++this->Owner(company).ships_bought);
	s.place = depot->second.berth;
	s.heading = depot->second.heading;
	s.depot = command.depot;
	s.running = false;
	s.status = TrainStatus::InDepot;
	s.value = price;
	s.built = s.life.serviced = this->tick;
	s.life.service_days = this->Owner(company).ship_service_days;
	s.life.service_percent = this->Owner(company).ship_service_percent;
	this->Book(company, LedgerKind::Vehicles, -price - refit);
	const TrainID id = this->next_id++;
	this->ships.emplace(id, std::move(s));
	return {{}, price + refit, id};
}

/** Adapted from CmdRefitVehicle(). */
CommandResult World::Run(const RefitShip &command, CompanyID company)
{
	auto it = this->ships.find(command.ship);
	if (it == this->ships.end() || it->second.owner != company) return {"There is no ship."};
	Ship &s = it->second;
	Vehicle &hold = s.vehicles[0];
	if (!s.InDepot() || s.running) return {"The ship must lie still in a depot."};
	if (!CanRefit(hold.kind, command.cargo, this->land->GetClimate())) return {"This ship cannot carry that cargo."};
	if (hold.cargo_type == command.cargo) return {};
	const Money cost = this->mode == GameMode::Creative ? 0 : this->ConstructionPrice(rules::REFIT_PRICE);
	if (!this->CanPay(company, cost)) return {"There is not enough money for this."};
	this->WasteCargo(hold);
	hold.cargo.clear();
	hold.cargo_type = command.cargo;
	this->Book(company, LedgerKind::Vehicles, -cost);
	return {{}, cost};
}

} // namespace rf
