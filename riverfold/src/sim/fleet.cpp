/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file fleet.cpp Commands for many vehicles at once, and the looks of a company. Adapted from vehicle_cmd.cpp, train_cmd.cpp and company_cmd.cpp of OpenTTD. */

#include <algorithm>

#include "world.h"

namespace rf {

static constexpr uint8_t COLOURS = 16;

/** Vehicles in a depot. @param standing Only those that do not run. */
std::vector<TrainID> World::VehiclesIn(FacilityID depot, bool standing) const
{
	std::vector<TrainID> found;
	for (const auto &[id, t] : this->trains) {
		if (!t.test && t.depot == depot && !(standing && t.running)) found.push_back(id);
	}
	for (const auto &[id, v] : this->road_vehicles) {
		if (v.InDepot() && v.depot == depot && !(standing && v.running)) found.push_back(id);
	}
	for (const auto &[id, a] : this->aircraft) {
		if (a.InHangar() && a.airport == depot && !(standing && a.running)) found.push_back(id);
	}
	for (const auto &[id, s] : this->ships) {
		if (s.depot == depot && !(standing && s.running)) found.push_back(id);
	}
	return found;
}

/** Adapted from CmdChangeCompanySetting() and UpdateServiceInterval(). */
CommandResult World::Run(const SetCompanyServiceDays &command, CompanyID company)
{
	if (command.percent && !IsServicePercent(command.days)) return {"Choose 5 to 90 per cent."};
	if (!command.percent && !IsServiceTime(command.days)) return {"Choose 5 to 800 days, or 0 for never."};
	Company &c = this->Owner(company);
	const VehicleClass type = command.aircraft ? VehicleClass::Aircraft : command.ship ? VehicleClass::Ship : command.road ? VehicleClass::Road : VehicleClass::Train;
	uint32_t &days = c.ServiceDays(type);
	uint8_t &percent = c.ServicePercent(type);
	if (!command.percent) days = command.days;
	percent = static_cast<uint8_t>(command.percent ? command.days : 0);
	for (const auto &[id, carrier] : this->Carriers()) {
		if (carrier->owner == company && !carrier->life.own_service_days && ClassOf(carrier->vehicles[0].kind) == type) {
			carrier->life.service_days = days;
			carrier->life.service_percent = percent;
		}
	}
	return {};
}

/** Adapted from CmdForceTrainProceed(). A train never drives into another one here. */
CommandResult World::Run(const PassRedSignal &command, CompanyID company)
{
	Train *t = this->OwnTrain(command.train, company);
	if (t == nullptr || t->test) return {"There is no train."};
	if (command.pass && t->depot != INVALID_ID) return {"This train is in a depot."};
	t->pass_red = command.pass;
	t->retry = 0;
	t->clock.ForgetDistance();
	return {};
}

/** Adapted from CmdMassStartStopVehicle(). */
CommandResult World::Run(const RunVehiclesIn &command, CompanyID company)
{
	std::vector<TrainID> vehicles;
	if (auto depot = this->facilities.find(command.place); depot != this->facilities.end()) {
		if (depot->second.owner != company || !(depot->second.IsDepot() || depot->second.HasHangar())) return {"Choose one of your depots or groups."};
		vehicles = this->VehiclesIn(command.place, false);
	} else if (this->OwnGroup(command.place, company) != nullptr) {
		for (const auto &[id, carrier] : this->Carriers()) {
			if (carrier->owner == company && this->IsInGroup(carrier->group, command.place)) vehicles.push_back(id);
		}
	} else {
		return {"Choose one of your depots or groups."};
	}
	/* What cannot start, such as a wreck, stays as it is. */
	for (TrainID id : vehicles) {
		if (this->GetCarrier(id)->running != command.running) this->Run(SetTrainRunning{id, command.running}, company);
	}
	return {};
}

/** Adapted from CmdDepotSellAllVehicles(). */
CommandResult World::Run(const SellVehiclesIn &command, CompanyID company)
{
	auto depot = this->facilities.find(command.depot);
	if (depot == this->facilities.end() || depot->second.owner != company || !(depot->second.IsDepot() || depot->second.HasHangar())) return {"Choose one of your depots."};
	const std::vector<TrainID> vehicles = this->VehiclesIn(command.depot, true);
	if (vehicles.empty()) return {"No vehicle stands still in this depot."};
	Money cost = 0;
	for (TrainID id : vehicles) cost += this->Run(SellTrain{id}, company).cost;
	return {{}, cost};
}

/** Adapted from CmdDepotMassAutoReplace(). */
CommandResult World::Run(const RenewVehiclesIn &command, CompanyID company)
{
	auto depot = this->facilities.find(command.depot);
	if (depot == this->facilities.end() || depot->second.owner != company || !(depot->second.IsDepot() || depot->second.HasHangar())) return {"Choose one of your depots."};
	const Money before = this->Owner(company).money;
	for (TrainID id : this->VehiclesIn(command.depot, true)) this->RenewCarrier(id, *this->OwnCarrier(id, company));
	return {{}, before - this->Owner(company).money};
}

CommandResult World::Run(const SetManagerFace &command, CompanyID company)
{
	if (command.face.style >= ManagerFace::STYLES) return {"There is no such face."};
	this->Owner(company).face = command.face;
	return {};
}

/** Adapted from CmdSetCompanyColour(), for all schemes but the first. */
CommandResult World::Run(const SetPaint &command, CompanyID company)
{
	if (command.scheme >= PaintScheme::End) return {"There is no such kind of vehicle."};
	for (uint8_t colour : {command.paint.colour, command.paint.second}) {
		if (colour != Paint::FOLLOW && colour >= COLOURS) return {"This colour does not exist."};
	}
	this->Owner(company).paint[static_cast<size_t>(command.scheme)] = command.paint;
	return {};
}

/** Like GetEngineLiveryScheme(): carriages follow the kind of locomotive in front. */
static PaintScheme SchemeOf(const Carrier &carrier, const Vehicle &vehicle)
{
	const VehicleSpec &spec = GetVehicleSpec(vehicle.kind);
	const bool people = spec.capacity > 0 && spec.cargo == CargoType::Passengers;
	if (IsShip(vehicle.kind)) return people ? PaintScheme::PassengerShip : PaintScheme::FreightShip;
	if (IsAircraft(carrier.vehicles[0].kind)) {
		const VehicleSpec &front = GetVehicleSpec(carrier.vehicles[0].kind);
		return front.helicopter ? PaintScheme::Helicopter : front.fast ? PaintScheme::LargePlane : PaintScheme::SmallPlane;
	}
	if (IsRoadVehicle(vehicle.kind)) return people ? PaintScheme::Bus : PaintScheme::Truck;
	const bool carriage = people || spec.cargo == CargoType::Mail;
	if (!spec.IsEngine() && !carriage) return PaintScheme::FreightWagon;
	switch (GetVehicleSpec(carrier.vehicles[0].kind).traction) {
		case Traction::Diesel: return spec.IsEngine() ? PaintScheme::Diesel : PaintScheme::DieselCarriage;
		case Traction::Electric: return spec.IsEngine() ? PaintScheme::Electric : PaintScheme::ElectricCarriage;
		default: return spec.IsEngine() ? PaintScheme::Steam : PaintScheme::SteamCarriage;
	}
}

/** Like GetEngineLivery(): the group comes first, then the kind of vehicle, and then the company. */
Paint World::PaintOf(const Carrier &carrier, size_t vehicle) const
{
	Paint paint;
	auto fill = [&paint](uint8_t colour, uint8_t second) {
		if (paint.colour == Paint::FOLLOW) paint.colour = colour;
		if (paint.second == Paint::FOLLOW) paint.second = second;
	};
	for (uint32_t g = carrier.group; g != 0; g = this->groups.at(g).parent) fill(this->groups.at(g).colour, this->groups.at(g).second_colour);
	const Company &c = this->GetCompany(carrier.owner);
	const Paint &own = c.paint[static_cast<size_t>(SchemeOf(carrier, carrier.vehicles.at(vehicle)))];
	fill(own.colour, own.second);
	fill(c.colour, c.second_colour);
	return paint;
}

} // namespace rf
