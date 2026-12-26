/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */


/**
 * @file operations.cpp The transport business: stations, trains, orders, cargo and bills.
 * The order of a stop (unload, then load, then leave) and the ageing of cargo are adapted from LoadUnloadVehicle() and
 * CargoPayment in OpenTTD's src/economy.cpp, and from VehicleCargoList::AgeCargo() in src/cargopacket.cpp.
 */

#include "world.h"

#include <numeric>
#include <utility>

namespace rf {

static constexpr uint32_t SHORTEST_STOP = 3 * TICKS_PER_SECOND;
static constexpr uint32_t WAIT_AT_END = 5 * TICKS_PER_SECOND;

const Train *World::GetTrain(TrainID id) const
{
	auto it = this->trains.find(id);
	return it == this->trains.end() ? nullptr : &it->second;
}

Train *World::OwnTrain(TrainID id, CompanyID company)
{
	auto it = this->trains.find(id);
	return it == this->trains.end() || it->second.owner != company ? nullptr : &it->second;
}

std::vector<std::pair<TrainID, Carrier *>> World::Carriers()
{
	std::vector<std::pair<TrainID, Carrier *>> carriers;
	for (auto &[id, t] : this->trains) {
		if (!t.test) carriers.emplace_back(id, &t);
	}
	for (auto &[id, v] : this->road_vehicles) carriers.emplace_back(id, &v);
	return carriers;
}

std::vector<std::pair<TrainID, const Carrier *>> World::Carriers() const
{
	std::vector<std::pair<TrainID, const Carrier *>> carriers;
	for (const auto &[id, c] : const_cast<World *>(this)->Carriers()) carriers.emplace_back(id, c);
	return carriers;
}

const Carrier *World::GetCarrier(TrainID id) const
{
	auto it = this->road_vehicles.find(id);
	return it == this->road_vehicles.end() ? static_cast<const Carrier *>(this->GetTrain(id)) : &it->second;
}

Carrier *World::OwnCarrier(TrainID id, CompanyID company)
{
	Carrier *carrier = const_cast<Carrier *>(this->GetCarrier(id));
	return carrier == nullptr || carrier->owner != company ? nullptr : carrier;
}

TrainID World::TrainAt(FacilityID facility) const
{
	const Facility &f = this->facilities.at(facility);
	for (const auto &[id, t] : this->trains) {
		if (t.depot == facility) return id;
		if (t.depot != INVALID_ID) continue;
		for (const TrackHold &h : HoldsBetween(t, t.Trailing(), t.Leading())) {
			if (h.section == f.section && h.from < f.to && h.to > f.from) return id;
		}
	}
	return INVALID_ID;
}

CommandResult World::Run(const BuildFacility &command, CompanyID company)
{
	FacilityPlan plan = PlanFacility(*this, command.draft, company);
	if (!plan.error.empty()) return {plan.error + " " + plan.fix};
	const FacilityID id = this->next_id++;
	const Money cost = this->mode == GameMode::Creative ? 0 : plan.total;
	Edit edit;
	edit.company = company;
	edit.trees = std::move(plan.trees);
	edit.terrain = std::move(plan.terrain);
	if (plan.level.has_value()) {
		const TrackSection &old = this->sections.at(command.draft.section);
		edit.levelled.emplace(command.draft.section, std::pair(old.alignment.DistanceFromStation(plan.level->from), old.alignment.DistanceFromStation(plan.level->to)));
		edit.removed.emplace(command.draft.section, old);
		TrackSection section = old;
		section.alignment = std::move(plan.level->alignment);
		edit.added.emplace(command.draft.section, std::move(section));
		edit.terrain = std::move(plan.level->terrain);
		if (this->Blocked(edit, true)) return {"The track must be levelled here, but a train is on it. Try again when it has passed."};
	}
	plan.facility.town = TownNear(*this, plan.facility.pos, 1e9);
	edit.added_facilities.emplace(id, std::move(plan.facility));
	edit.cost = cost;
	this->Commit(std::move(edit));
	return {{}, cost, id};
}

CommandResult World::Run(const DemolishFacility &command, CompanyID company)
{
	auto it = this->facilities.find(command.facility);
	if (it == this->facilities.end()) return {"There is no station or depot here."};
	if (it->second.owner != company) return {"This belongs to another company."};
	Edit edit;
	edit.company = company;
	edit.removed_facilities.emplace(*it);
	if (this->Blocked(edit, true)) return {(it->second.IsOnRoad() ? "A vehicle is in " : "A train is in ") + it->second.name + "."};
	const Money cost = this->mode == GameMode::Creative ? 0 : this->Inflated(it->second.IsOnRoad() ? rules::ROAD_FACILITY_DEMOLITION : rules::FACILITY_DEMOLITION);
	if (!this->CanPay(company, cost)) return {"There is not enough money for this."};
	edit.cost = cost;
	this->Commit(std::move(edit));
	return {{}, cost};
}

CommandResult World::Run(const PlaceTrain &command, CompanyID company)
{
	if (this->mode != GameMode::Creative) return {"The free test train is for Creative mode. Build a depot and buy a train."};
	const TrackSection *section = this->GetSection(command.section);
	if (section == nullptr || section->owner != company) return {"Choose a track first."};
	Train t;
	t.owner = company;
	t.test = true;
	t.name = "Test train";
	t.vehicles = {Vehicle(VehicleKind::Locomotive), Vehicle(VehicleKind::GrainWagon), Vehicle(VehicleKind::GrainWagon), Vehicle(VehicleKind::GrainWagon)};
	const double length = t.Length(), track = section->alignment.Length();
	t.route = {{command.section, false, 0, track}};
	if (track < length + 20) return {"The track is too short for the test train. It needs at least 75 m."};
	/* There is one test train for each company. */
	std::erase_if(this->trains, [company](const auto &item) { return item.second.test && item.second.owner == company; });
	t.position = t.limit = length + 5;
	if (this->TrainHolding(HeldTrack(t)) != INVALID_ID) return {"Another train is on this track."};
	const TrainID id = this->next_id++;
	this->trains.emplace(id, std::move(t));
	return {{}, 0, id};
}

CommandResult World::Run(const RemoveTrain &command, CompanyID company)
{
	const Train *t = this->OwnTrain(command.train, company);
	if (t == nullptr) return {"There is no train."};
	if (!t->test) return {"Send this train to a depot to sell it."};
	this->trains.erase(command.train);
	return {};
}

CommandResult World::Run(const SetTrainRunning &command, CompanyID company)
{
	Carrier *t = this->OwnCarrier(command.train, company);
	if (t == nullptr) return {"There is no such vehicle."};
	auto road = this->road_vehicles.find(command.train);
	if (road != this->road_vehicles.end() && road->second.wreck_ticks > 0) return {"This vehicle was hit by a train."};
	/* Someone who is on the way into a depot must first get there. */
	if (road != this->road_vehicles.end() && road->second.depot != INVALID_ID && !road->second.InDepot() && t->to_depot) return {"It is just driving into the depot."};
	t->running = command.running;
	t->to_depot = false;
	return {};
}

CommandResult World::Run(const BuyTrain &command, CompanyID company)
{
	auto depot = this->facilities.find(command.depot);
	if (depot == this->facilities.end() || depot->second.kind != FacilityKind::Depot || depot->second.owner != company) return {"Choose one of your depots first."};
	if (!this->CanBuyModel(command.engine, company) || !GetVehicleSpec(command.engine).IsEngine()) return {"This locomotive is not for sale."};
	if (IsRoadVehicle(command.engine) || IsRoadVehicle(command.wagon)) return {"Buses and trucks cannot run on rails."};
	/* A railcar carries passengers by itself. */
	const uint32_t fewest = GetVehicleSpec(command.engine).capacity > 0 ? 0 : 1;
	if (command.wagons < fewest || command.wagons > rules::MAX_WAGONS) return {"A train has 1 to 4 wagons."};
	if (!this->CanBuyModel(command.wagon, company) || GetVehicleSpec(command.wagon).IsEngine()) return {"This wagon is not for sale."};
	const Money price = this->ModelPrice(command.engine) + command.wagons * this->ModelPrice(command.wagon);
	if (!this->CanPay(company, price)) return {"There is not enough money for this."};

	Train t;
	t.owner = company;
	t.name = "Train " + std::to_string(++this->Owner(company).trains_bought);
	t.vehicles.push_back(this->MakeVehicle(command.engine));
	for (uint32_t i = 0; i < command.wagons; i++) t.vehicles.push_back(this->MakeVehicle(command.wagon));
	this->PutInDepot(t, command.depot);
	t.running = false;
	t.value = price;
	t.built = t.life.serviced = this->tick;
	this->Book(company, LedgerKind::Vehicles, -price);
	const TrainID id = this->next_id++;
	this->trains.emplace(id, std::move(t));
	return {{}, price, id};
}

CommandResult World::Run(const SellTrain &command, CompanyID company)
{
	if (auto it = this->road_vehicles.find(command.train); it != this->road_vehicles.end() && it->second.owner == company) {
		if (!it->second.InDepot()) return {"Buses and trucks can only be sold in a depot."};
		const Money value = it->second.value;
		this->Book(company, LedgerKind::Vehicles, value);
		this->RemoveRoadVehicle(command.train);
		return {{}, -value};
	}
	Train *t = this->OwnTrain(command.train, company);
	if (t == nullptr) return {"There is no train."};
	if (t->depot == INVALID_ID) return {"A train can only be sold in a depot."};
	this->PayDelivery(*t);
	for (const Vehicle &v : t->vehicles) this->WasteCargo(v);
	const Money value = t->value;
	this->train_results.erase(command.train);
	this->Book(company, LedgerKind::Vehicles, value);
	this->DeleteNewsAbout(NewsLinkKind::Train, command.train);
	this->trains.erase(command.train);
	return {{}, -value};
}

CommandResult World::Run(const SetOrders &command, CompanyID company)
{
	Carrier *t = this->OwnCarrier(command.train, company);
	if (t == nullptr || t->test) return {"There is no such vehicle."};
	const bool on_road = this->road_vehicles.contains(command.train);
	if (command.orders.size() > rules::MAX_ORDERS) return {"A vehicle can have at most 20 orders."};
	for (const Order &o : command.orders) {
		auto it = this->facilities.find(o.station);
		if (it == this->facilities.end() || !it->second.IsStation() || it->second.owner != company) return {"Choose one of your own stations."};
		if (it->second.IsOnRoad() != on_road) return {on_road ? "Buses and trucks only go to stops along a road." : "Trains only go to railway stations."};
		if (on_road && !it->second.Handles(t->vehicles[0].cargo_type)) return {it->second.kind == FacilityKind::BusStop ? "Only buses can use a bus stop." : "Buses need a bus stop."};
		if (o.load != OrderLoad::IfPossible && o.load != OrderLoad::Full && o.load != OrderLoad::None) return {"This order is not possible."};
		if (o.unload != OrderUnload::IfPossible && o.unload != OrderUnload::None) return {"This order is not possible."};
	}
	t->orders = command.orders;
	if (t->current_order >= t->orders.size()) t->current_order = 0;
	return {};
}

CommandResult World::Run(const SkipOrder &command, CompanyID company)
{
	Carrier *t = this->OwnCarrier(command.train, company);
	if (t == nullptr) return {"There is no such vehicle."};
	if (t->orders.size() < 2) return {"This vehicle has no other order."};
	t->current_order = (t->current_order + 1) % static_cast<uint32_t>(t->orders.size());
	return {};
}

CommandResult World::Run(const SendToDepot &command, CompanyID company)
{
	if (auto it = this->road_vehicles.find(command.train); it != this->road_vehicles.end() && it->second.owner == company) return this->SendRoadVehicleToDepot(it->second);
	Train *t = this->OwnTrain(command.train, company);
	if (t == nullptr) return {"There is no train."};
	if (t->depot != INVALID_ID) return {"This train is in a depot already."};
	for (const auto &[id, f] : this->facilities) {
		if (f.kind != FacilityKind::Depot || f.owner != company || !this->CanReach(command.train, id)) continue;
		t->to_depot = true;
		t->life.to_service = false;
		t->running = true;
		return {};
	}
	return {"There is no depot on this line."};
}

CommandResult World::Run(const TurnTrain &command, CompanyID company)
{
	Train *t = this->OwnTrain(command.train, company);
	if (t == nullptr) return {"There is no train."};
	if (t->speed > 0 || t->at_station != INVALID_ID || t->depot != INVALID_ID) return {"Stop the train on the track first."};
	t->direction = -t->direction;
	t->limit = t->Leading();
	t->arriving = INVALID_ID;
	t->retry = t->waiting = 0;
	return {};
}

/** Trains in a depot stand out of the way of others. The route shows where they come out. */
void World::PutInDepot(Train &train, FacilityID depot)
{
	const Facility &f = this->facilities.at(depot);
	train.route = {{f.section, false, 0, this->sections.at(f.section).alignment.Length()}};
	train.direction = 1;
	train.position = train.limit = (f.from + f.to + train.Length()) / 2;
	train.speed = 0;
	train.depot = depot;
	train.arriving = INVALID_ID;
	train.may_turn = true;
	train.retry = train.waiting = 0;
	train.status = TrainStatus::InDepot;
}

uint32_t World::Random()
{
	/* The splitmix64 generator. Only commands and steps may use it, never the view. */
	this->random_state += 0x9E3779B97F4A7C15ull;
	uint64_t z = this->random_state;
	z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
	z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
	return static_cast<uint32_t>((z ^ (z >> 31)) >> 32);
}

/**
 * Bring cargo to stations. This is MoveGoodsToStation() of OpenTTD's src/station_cmd.cpp: the best rating decides how much
 * comes, companies share it by their best rating, and stations of one company by their own.
 * @return Amount that reached a platform. The rest is lost.
 */
uint32_t World::MoveCargo(CargoType cargo, uint32_t amount, const std::vector<FacilityID> &stations, CargoSource source)
{
	struct Share {
		FacilityID id;
		Facility *station;
		uint64_t amount;
	};
	std::vector<Share> shares;
	for (FacilityID id : stations) {
		Facility &f = this->facilities.at(id);
		/* The town may have promised everything to one company. */
		auto town = this->towns.find(f.town);
		if (town != this->towns.end() && town->second.exclusive != 0 && town->second.exclusive != f.owner) continue;
		if (f.IsStation() && f.Handles(cargo) && f.Cargo(cargo).rated && f.Cargo(cargo).rating > 0) shares.push_back({id, &f, 0});
	}
	if (shares.empty() || amount == 0) return 0;

	std::array<uint64_t, MAX_COMPANIES + 1> best{}, sum{};
	uint64_t best_rating = 0, best_sum = 0;
	for (const Share &s : shares) {
		const uint64_t rating = s.station->Cargo(cargo).rating;
		if (rating > best[s.station->owner]) {
			best_sum += rating - best[s.station->owner];
			best[s.station->owner] = rating;
			best_rating = std::max(best_rating, rating);
		}
		sum[s.station->owner] += rating;
	}
	/* In parts of 1/256 from here. What is left by rounding goes to the best stations. */
	const uint64_t parts = amount * (best_rating + 1);
	uint64_t moving = 0;
	for (Share &s : shares) {
		s.amount = parts * best[s.station->owner] * s.station->Cargo(cargo).rating / best_sum / sum[s.station->owner];
		moving += s.amount;
	}
	std::stable_sort(shares.begin(), shares.end(), [cargo](const Share &a, const Share &b) { return a.station->Cargo(cargo).rating > b.station->Cargo(cargo).rating; });
	for (size_t i = 0; moving < parts; i = (i + 1) % shares.size(), moving++) shares[i].amount++;

	uint32_t moved = 0;
	for (const Share &s : shares) {
		StationCargo &c = s.station->Cargo(cargo);
		const uint64_t arriving = s.amount + c.fraction;
		c.fraction = static_cast<uint8_t>(arriving % 256);
		const uint32_t units = static_cast<uint32_t>(arriving / 256);
		AddPacket(c.packets, {cargo, units, s.id, s.station->pos, 0, source});
		moved += units;
	}
	return moved;
}

/** Adapted from UpdateStationRating() in OpenTTD's src/station_cmd.cpp. */
void World::TickRatings()
{
	if (this->tick % scale::CARGO_AGING_TICKS != 0) return;
	std::vector<CargoPacket> lost;
	for (auto &[id, f] : this->facilities) {
		if (!f.IsStation()) continue;
		for (StationCargo &c : f.cargo) {
			if (!c.rated) {
				if (c.rating < INITIAL_RATING) c.rating++;
				continue;
			}
			if (c.since_pickup < 255) c.since_pickup++;
			if (c.since_pickup == 255) {
				/* Nobody came for a very long time, so nobody brings it any more. */
				c.rated = false;
				c.last_speed = 0;
				c.crowd = 0;
				MovePackets(c.packets, lost, c.Waiting());
				continue;
			}
			c.rating = static_cast<uint8_t>(c.rating + std::clamp(DeservedRating(c) - c.rating, -2, 2));

			const uint32_t waiting = c.Waiting();
			uint32_t gone = 0;
			if (c.rating <= 64 && waiting >= 200) gone += (this->Random() & (waiting < 400 ? 7 : 31)) + 1;
			if (c.rating <= 127 && waiting > 0) {
				const uint32_t dice = this->Random();
				if (c.rating <= (dice & 127)) gone += (dice >> 8 & 3) + 1;
			}
			if (waiting > 4096) gone += std::max(waiting - std::min(waiting, 32768u), (waiting - 4096) / 64);
			if (gone > 0) MovePackets(c.packets, lost, std::min(gone, waiting));
			c.crowd = gone > 0 ? 0 : waiting / 2;
		}
	}
	for (const CargoPacket &p : lost) this->wasted[p.cargo] += p.amount;
}

void World::TickMonth()
{
	if (this->tick % scale::MONTH != 0) return;
	this->TickIndustryMonth();
	this->TickModelsMonth();
	std::vector<Money> before, upkeep(this->companies.size());
	for (const Company &c : this->companies) before.push_back(c.money);
	for (const auto &[id, s] : this->sections) upkeep[s.owner - 1u] += static_cast<Money>(s.alignment.Length() / 2) * rules::TRACK_UPKEEP;
	for (const auto &[id, f] : this->facilities) upkeep[f.owner - 1u] += f.IsOnRoad() ? rules::ROAD_FACILITY_UPKEEP : rules::FACILITY_UPKEEP;
	for (const auto &[id, carrier] : this->Carriers()) {
		Carrier &t = *carrier;
		if (!t.running) continue;
		const Money running = this->Inflated(std::accumulate(t.vehicles.begin(), t.vehicles.end(), Money{0}, [](Money sum, const Vehicle &v) { return sum + GetVehicleSpec(v.kind).upkeep; }));
		if (this->mode == GameMode::Company) t.costs += running;
		this->Book(t.owner, LedgerKind::RunningCosts, -running);
	}
	for (size_t i = 0; i < this->companies.size(); i++) {
		const CompanyID company = static_cast<CompanyID>(i + 1);
		this->Book(company, LedgerKind::Maintenance, -this->Inflated(upkeep[i]));
		if (before[i] >= 0 && this->companies[i].money < 0) this->AddNews(NewsType::InDebt, company, "");
	}
	this->TickFinanceMonth();
	this->TickSubsidies();
}

void World::Arrive(Carrier &train, FacilityID id)
{
	Facility &f = this->facilities.at(id);
	if (f.arrivals++ == 0) {
		this->AddNews(f.kind == FacilityKind::BusStop ? NewsType::FirstBus : f.kind == FacilityKind::TruckStop ? NewsType::FirstTruck : NewsType::FirstTrain, train.owner, f.name);
		this->LinkNews(train, id);
	}
	train.at_station = id;
	train.stop_ticks = 0;
}

/** Pay for everything that was unloaded during this stop, once. */
void World::PayDelivery(Carrier &train)
{
	if (train.unloaded.empty()) return;
	auto station = this->facilities.find(train.at_station);
	const Vec2 to = station->second.pos;
	Company &company = this->Owner(train.owner);
	const std::vector<CargoPacket> packets = std::move(train.unloaded);
	train.unloaded.clear();

	std::vector<Delivery> bills;
	Money sum = 0;
	for (const CargoPacket &p : packets) {
		const double metres = Distance(p.origin_pos, to);
		auto bill = std::find_if(bills.begin(), bills.end(), [&p](const Delivery &d) { return d.origin == p.origin && d.cargo == p.cargo; });
		if (bill == bills.end()) bill = bills.insert(bills.end(), Delivery{this->tick, p.origin, train.at_station, p.cargo, 0, static_cast<uint32_t>(std::lround(metres))});
		const Money income = this->WithSubsidy(DeliveryIncome(p.cargo, p.amount, metres, p.periods), p.cargo, p.source, station->second, train.owner);
		bill->amount += p.amount;
		bill->periods = std::max(bill->periods, p.periods);
		bill->income += income;
		sum += income;
	}
	if (company.delivered.Total() == 0) {
		this->AddNews(NewsType::FirstDelivery, train.owner, station->second.name, sum, packets[0].cargo);
		this->LinkNews(train, train.at_station);
	}
	for (const Delivery &d : bills) {
		company.delivered[d.cargo] += d.amount;
		company.quarter.delivered[d.cargo] += d.amount;
		company.deliveries.push_back(d);
		if (company.deliveries.size() > MAX_DELIVERIES) company.deliveries.erase(company.deliveries.begin());
	}
	this->last_unloaded[train.at_station] = this->tick;
	this->Book(train.owner, LedgerKind::CargoIncome, sum);
	train.income += sum;
	train.trips++;
}

/**
 * Unload and load a train that stands in a station.
 * @return True when it is ready to leave.
 */
bool World::HandleCargo(Carrier &train)
{
	const Order order = train.orders[train.current_order];
	const FacilityID id = train.at_station;
	Facility &station = this->facilities.at(id);
	train.stop_ticks++;

	if (order.unload != OrderUnload::None) {
		/* Cargo that was loaded here stays on the train. */
		auto is_for_here = [id](const CargoPacket &p) { return p.origin != id; };
		for (Vehicle &wagon : train.vehicles) {
			auto packet = std::find_if(wagon.cargo.begin(), wagon.cargo.end(), is_for_here);
			if (packet == wagon.cargo.end()) continue;
			auto user = std::find_if(this->industries.begin(), this->industries.end(), [&](const Industry &i) { return i.Input(packet->cargo) != nullptr && Serves(*this, station, i); });
			if (user == this->industries.end()) {
				if (!this->Consumes(station, packet->cargo)) continue;
				train.status = TrainStatus::Unloading;
				if (train.stop_ticks % rules::LOAD_TICKS != 0) return false;
				CargoPacket part = *packet;
				part.amount = std::min(part.amount, rules::LOAD_AMOUNT);
				packet->amount -= part.amount;
				if (packet->amount == 0) wagon.cargo.erase(packet);
				AddPacket(train.unloaded, part);
				return false;
			}
			IndustryStore &store = *std::find_if(user->inputs.begin(), user->inputs.end(), [&](const IndustryStore &s) { return s.cargo == packet->cargo; });
			if (store.amount >= rules::MILL_CAPACITY) {
				train.status = TrainStatus::WaitingForRoom;
				train.waited++;
				return false;
			}
			train.status = TrainStatus::Unloading;
			if (train.stop_ticks % rules::LOAD_TICKS != 0) return false;
			CargoPacket part = *packet;
			part.amount = std::min({part.amount, rules::LOAD_AMOUNT, rules::MILL_CAPACITY - store.amount});
			packet->amount -= part.amount;
			if (packet->amount == 0) wagon.cargo.erase(packet);
			store.amount += part.amount;
			store.moved += part.amount;
			AddPacket(train.unloaded, part);
			return false;
		}
	}
	this->PayDelivery(train);

	if (order.load != OrderLoad::None) {
		bool room = false;
		Vehicle *next = nullptr;
		for (Vehicle &v : train.vehicles) {
			if (v.Room() == 0) continue;
			room = true;
			StationCargo &c = station.Cargo(v.cargo_type);
			c.rated = true;
			c.since_pickup = 0;
			c.last_speed = static_cast<uint8_t>(std::min(255.0, train.TopSpeed()));
			c.last_age = static_cast<uint8_t>(std::min<uint64_t>(255, (this->tick - train.vehicles[0].life.built) / rules::YEAR));
			if (next == nullptr && !c.packets.empty()) next = &v;
		}
		if (next != nullptr) {
			train.status = TrainStatus::Loading;
			if (train.stop_ticks % rules::LOAD_TICKS == 0) MovePackets(station.Cargo(next->cargo_type).packets, next->cargo, std::min(next->Room(), rules::LOAD_AMOUNT));
			return false;
		}
		if (room && order.load == OrderLoad::Full) {
			train.status = TrainStatus::WaitingForCargo;
			train.waited++;
			return false;
		}
	}
	return train.stop_ticks >= SHORTEST_STOP;
}

/** What every step does to trains, buses and trucks alike: cargo ages, and orders for stations that are gone disappear. */
void World::TickCarrier(Carrier &carrier)
{
	if (++carrier.age_ticks >= scale::CARGO_AGING_TICKS) {
		carrier.age_ticks = 0;
		for (Vehicle &v : carrier.vehicles) {
			for (CargoPacket &p : v.cargo) p.periods++;
		}
	}

	/* Forget orders for stations that are gone. */
	for (size_t i = 0; i < carrier.orders.size();) {
		if (this->facilities.contains(carrier.orders[i].station)) {
			i++;
			continue;
		}
		carrier.orders.erase(carrier.orders.begin() + static_cast<ptrdiff_t>(i));
		if (carrier.current_order > i) carrier.current_order--;
	}
	if (carrier.current_order >= carrier.orders.size()) carrier.current_order = 0;
}

/** Load and unload. @return True while the carrier stays at its station. */
bool World::StaysAtStation(Carrier &carrier)
{
	if (!carrier.running) {
		carrier.status = TrainStatus::Stopped;
		return true;
	}
	const bool stay = carrier.orders.size() >= 2 && !carrier.to_depot && carrier.orders[carrier.current_order].station == carrier.at_station;
	if (stay && !this->HandleCargo(carrier)) return true;
	this->PayDelivery(carrier);
	if (stay) carrier.current_order = (carrier.current_order + 1) % static_cast<uint32_t>(carrier.orders.size());
	carrier.at_station = INVALID_ID;
	return false;
}

/** The test train runs between the ends of the line. */
void World::TickTestTrain(TrainID id, Train &train)
{
	if (train.status == TrainStatus::WaitingAtEnd) {
		if (!train.running || --train.wait_ticks > 0) return;
		train.direction = -train.direction;
		train.limit = train.Leading();
		train.status = TrainStatus::Running;
		train.retry = 0;
	}
	const Movement m = this->MoveTrain(id, train, {}, true);
	if (m != Movement::NoWay || !train.running || train.speed > 0) return;
	train.status = TrainStatus::WaitingAtEnd;
	train.wait_ticks = WAIT_AT_END;
}

void World::TickTrain(TrainID id, Train &train)
{
	if (train.test) return this->TickTestTrain(id, train);

	this->TickCarrier(train);
	if (this->TickBreakdown(train)) return;

	const bool has_orders = train.orders.size() >= 2;
	if (train.at_station != INVALID_ID) {
		if (this->StaysAtStation(train)) return;
		train.arriving = INVALID_ID;
		train.may_turn = true;
		this->PlanService(id, train);
	}

	/* Where to? */
	std::vector<FacilityID> goals;
	if (train.to_depot) {
		for (const auto &[f_id, f] : this->facilities) {
			if (f.kind == FacilityKind::Depot && f.owner == train.owner) goals.push_back(f_id);
		}
		if (goals.empty()) train.to_depot = train.life.to_service = false;
	} else if (has_orders) {
		goals.push_back(train.orders[train.current_order].station);
	}
	if (train.depot != INVALID_ID && !train.running) {
		train.status = TrainStatus::InDepot;
		return;
	}
	if (train.depot != INVALID_ID && !train.running) {
		train.status = TrainStatus::InDepot;
		return;
	}

	const TrainStatus before = train.status;
	const Movement m = this->MoveTrain(id, train, goals, false);
	if (m == Movement::Arrived) {
		const FacilityID here = train.arriving;
		train.arriving = INVALID_ID;
		if (train.to_depot) {
			this->EnterDepot(id, train, here);
		} else {
			this->Arrive(train, here);
		}
	} else if (!train.running) {
		train.status = train.speed > 0 ? TrainStatus::Braking : TrainStatus::Stopped;
	} else if (goals.empty()) {
		train.status = TrainStatus::NoOrders;
	} else if (m == Movement::NoWay) {
		train.status = TrainStatus::NoRoute;
		if (before != TrainStatus::NoRoute && !train.to_depot) {
			this->AddNews(NewsType::NoRoute, train.owner, this->facilities.at(goals[0]).name);
			this->LinkNews(train, goals[0]);
		}
	} else if (m == Movement::Waiting && train.depot != INVALID_ID) {
		train.status = TrainStatus::InDepot;
	}
}

void World::Tick()
{
	this->undo_stack.clear();
	this->redo_stack.clear();
	this->tick++;
	this->TickIndustries();
	this->TickRatings();
	this->TickHeadquarters();
	if (this->tick % calendar::DAY == 0) {
		this->TickFinanceDay();
		this->TickNewsDay();
		this->TickModelsDay();
		this->TickVehiclesDay();
	}
	for (auto &[id, t] : this->trains) this->TickTrain(id, t);
	this->TickRoadVehicles();
	this->TickMonth();
	this->TickTowns();
}

} // namespace rf
