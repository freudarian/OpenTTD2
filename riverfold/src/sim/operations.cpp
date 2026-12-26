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
	for (auto &[id, s] : this->ships) carriers.emplace_back(id, &s);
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
	if (auto ship = this->ships.find(id); ship != this->ships.end()) return &ship->second;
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
	const bool buoy = it->second.kind == FacilityKind::Buoy;
	if (it->second.owner != company && !buoy) return {"This belongs to another company."};
	for (const auto &[id, ship] : this->ships) {
		if (buoy && ship.owner != company && std::any_of(ship.orders.begin(), ship.orders.end(), [&command](const Order &o) { return o.kind == OrderKind::Station && o.station == command.facility; })) return {"Ships of another company go by this buoy."};
	}
	Edit edit;
	edit.company = company;
	/* The number of the first platform belongs to the station, so another platform takes its place. */
	const std::vector<FacilityID> platforms = this->PlatformsOf(command.facility);
	if (platforms.size() > 1) {
		const Facility &gone = it->second;
		Facility first = this->facilities.at(platforms[1]);
		first.name = gone.name;
		first.arrivals = gone.arrivals;
		first.cargo = gone.cargo;
		first.main = INVALID_ID;
		edit.removed_facilities.emplace(platforms[1], this->facilities.at(platforms[1]));
		edit.added_facilities.emplace(command.facility, std::move(first));
	}
	edit.removed_facilities.emplace(*it);
	if (this->Blocked(edit, true)) return {(it->second.IsOnWater() ? "A ship is at " : it->second.IsOnRoad() ? "A vehicle is in " : "A train is in ") + it->second.name + "."};
	const Money cost = this->mode == GameMode::Creative ? 0 : this->ConstructionPrice(it->second.IsOnRoad() || it->second.IsOnWater() ? rules::ROAD_FACILITY_DEMOLITION : rules::FACILITY_DEMOLITION);
	if (!this->CanPay(company, cost)) return {"There is not enough money for this."};
	edit.cost = cost;
	this->Commit(std::move(edit));
	return {{}, cost};
}

std::vector<FacilityID> World::PlatformsOf(FacilityID station) const
{
	std::vector<FacilityID> platforms = {station};
	auto first = this->facilities.find(station);
	if (first == this->facilities.end() || first->second.places.empty()) return platforms;
	for (const auto &[id, f] : this->facilities) {
		if (f.main == station) platforms.push_back(id);
	}
	return platforms;
}

std::vector<FacilityID> World::PlatformsFor(FacilityID station, const Carrier &carrier) const
{
	std::vector<FacilityID> platforms = this->PlatformsOf(station);
	const VehicleClass type = ClassOf(carrier.vehicles[0].kind);
	const bool on_road = type == VehicleClass::Road;
	std::erase_if(platforms, [&](FacilityID id) {
		auto it = this->facilities.find(id);
		if (it == this->facilities.end()) return true;
		const Facility &f = it->second;
		if (GetVehicleSpec(carrier.vehicles[0].kind).tram && f.IsOnRoad() && !this->roads.Get(f.road)->tram) return true;
		return f.IsOnWater() != (type == VehicleClass::Ship) || f.IsOnRoad() != on_road || (on_road && f.TakesCargo() && !f.Fits(carrier.vehicles[0].cargo_type));
	});
	return platforms;
}

/** Tell the first platform of each station where the others are. */
void World::UpdatePlaces()
{
	for (auto &[id, f] : this->facilities) {
		f.places.clear();
		f.shares.clear();
		f.parts = 0;
	}
	for (auto &[id, f] : this->facilities) {
		if (f.main == INVALID_ID) continue;
		Facility &first = this->facilities.at(f.main);
		if (first.places.empty()) {
			first.places.push_back(first.pos);
			first.parts = static_cast<uint8_t>(1 << static_cast<uint8_t>(first.kind));
		}
		first.places.push_back(f.pos);
		first.parts |= static_cast<uint8_t>(1 << static_cast<uint8_t>(f.kind));
	}
	for (auto &[id, f] : this->facilities) {
		if (f.places.empty()) continue;
		f.shares.push_back(f.OwnCatchment() / f.Catchment());
	}
	for (auto &[id, f] : this->facilities) {
		if (f.main == INVALID_ID) continue;
		Facility &first = this->facilities.at(f.main);
		first.shares.push_back(f.OwnCatchment() / first.Catchment());
	}
}

CommandResult World::Run(const RenameFacility &command, CompanyID company)
{
	auto it = this->facilities.find(command.facility);
	if (it == this->facilities.end() || it->second.owner != company) return {"There is no station or depot here."};
	if (command.name.empty() || command.name.size() > 40) return {"Choose a name of 1 to 40 characters."};
	const FacilityID station = it->second.main == INVALID_ID ? command.facility : it->second.main;
	for (const auto &[id, f] : this->facilities) {
		if (id != station && f.main != station && f.name == command.name) return {"Another station or depot has this name."};
	}
	for (FacilityID id : this->PlatformsOf(station)) this->facilities.at(id).name = command.name;
	/* Older edits would bring the old name back. */
	this->undo_stack.clear();
	this->redo_stack.clear();
	return {};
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
	auto train = this->trains.find(command.train);
	if (command.running && train != this->trains.end() && !this->HasPower(train->second)) return {"This train has no power here. Its locomotive needs overhead wires."};
	t->running = command.running;
	t->to_depot = false;
	if (!command.running) t->clock.ForgetDistance();
	return {};
}

CommandResult World::Run(const BuyTrain &command, CompanyID company)
{
	if (command.engine >= VehicleKind::End || !GetVehicleSpec(command.engine).IsEngine()) return {"Choose a locomotive."};
	if (command.wagon >= VehicleKind::End || GetVehicleSpec(command.wagon).IsEngine()) return {"Choose a wagon."};
	if (ClassOf(command.engine) != VehicleClass::Train || ClassOf(command.wagon) != VehicleClass::Train) return {"Only locomotives and wagons can run on rails."};
	/* A railcar carries passengers by itself. */
	const uint32_t fewest = GetVehicleSpec(command.engine).capacity > 0 ? 0 : 1;
	if (command.wagons < fewest || command.wagons > rules::MAX_WAGONS) return {"A train has 1 to 4 wagons."};
	std::vector<VehicleKind> kinds(command.wagons, command.wagon);
	kinds.insert(kinds.begin(), command.engine);
	return this->BuildTrain(command.depot, kinds, company);
}

/** Buy a whole train. */
CommandResult World::BuildTrain(FacilityID depot_id, const std::vector<VehicleKind> &kinds, CompanyID company)
{
	auto depot = this->facilities.find(depot_id);
	if (depot == this->facilities.end() || depot->second.kind != FacilityKind::Depot || depot->second.owner != company) return {"Choose one of your depots first."};
	if (std::count_if(this->trains.begin(), this->trains.end(), [company](const auto &t) { return t.second.owner == company && !t.second.test; }) >= this->settings.max_trains) return {"You have the most trains that a company can have."};
	Train t;
	Money price = 0;
	for (VehicleKind kind : kinds) {
		if (!this->CanBuyModel(kind, company)) return {"The " + this->ModelName(kind) + " is not for sale."};
		if (!this->FitsTrack(kind, depot_id)) return {"The " + this->ModelName(kind) + " needs overhead wires over the track of the depot."};
		t.vehicles.push_back(this->MakeVehicle(kind));
		price += t.vehicles.back().life.value;
	}
	if (t.Length() > rules::FACILITY_LENGTH) return {"The train would not fit along a platform."};
	if (!this->CanPay(company, price)) return {"There is not enough money for this."};

	t.owner = company;
	t.name = "Train " + std::to_string(++this->Owner(company).trains_bought);
	this->PutInDepot(t, depot_id);
	t.running = false;
	t.value = price;
	t.built = t.life.serviced = this->tick;
	t.life.service_days = this->Owner(company).train_service_days;
	t.life.service_percent = this->Owner(company).train_service_percent;
	this->Book(company, LedgerKind::Vehicles, -price);
	const TrainID id = this->next_id++;
	this->trains.emplace(id, std::move(t));
	return {{}, price, id};
}

CommandResult World::Run(const SellTrain &command, CompanyID company)
{
	if (auto it = this->ships.find(command.train); it != this->ships.end() && it->second.owner == company) {
		if (!it->second.InDepot()) return {"Ships can only be sold in a depot."};
		const Money value = it->second.value;
		this->Book(company, LedgerKind::Vehicles, value);
		this->RemoveShip(command.train);
		return {{}, -value};
	}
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

CommandResult World::Run(const SendToDepot &command, CompanyID company)
{
	if (auto it = this->ships.find(command.train); it != this->ships.end() && it->second.owner == company) return this->SendShipToDepot(it->second);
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
	t->pass_red = false;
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

/** More or less cargo, as the settings want. Adapted from ScaleByCargoScale() in OpenTTD's src/economy_func.h. */
uint32_t World::ScaleCargo(uint32_t amount, uint32_t percentage)
{
	if (percentage == 100 || amount == 0) return amount;
	const uint32_t scaled = amount * percentage / 100;
	return scaled == 0 && this->RandomBelow(std::max(100 / percentage, 1u)) == 0 ? 1 : scaled;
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
	constexpr int STATUE_RATING = 26;
	if (this->tick % scale::CARGO_AGING_TICKS != 0) return;
	std::vector<CargoPacket> lost;
	for (auto &[id, f] : this->facilities) {
		if (!f.IsStation()) continue;
		const auto town = this->towns.find(f.town);
		const bool statue = town != this->towns.end() && (town->second.statues >> (f.owner - 1) & 1) != 0;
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
			const int deserved = std::min(255, DeservedRating(c, f.by_ship) + (statue ? STATUE_RATING : 0));
			c.rating = static_cast<uint8_t>(c.rating + std::clamp(deserved - c.rating, -2, 2));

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
	for (const auto &[id, f] : this->facilities) {
		if (f.owner != 0) upkeep[f.owner - 1u] += f.IsOnRoad() || f.IsOnWater() ? rules::ROAD_FACILITY_UPKEEP : rules::FACILITY_UPKEEP;
	}
	for (const auto &[id, c] : this->canals) {
		if (c.owner != 0) upkeep[c.owner - 1u] += static_cast<Money>(c.Length() / 2) * rules::TRACK_UPKEEP;
	}
	for (const auto &[id, carrier] : this->Carriers()) {
		Carrier &t = *carrier;
		if (!t.running) continue;
		const Money running = this->RunningPrice(std::accumulate(t.vehicles.begin(), t.vehicles.end(), Money{0}, [](Money sum, const Vehicle &v) { return sum + GetVehicleSpec(v.kind).upkeep; }));
		if (this->mode == GameMode::Company) t.costs += running;
		this->Book(t.owner, LedgerKind::RunningCosts, -running);
	}
	for (size_t i = 0; i < this->companies.size(); i++) {
		const CompanyID company = static_cast<CompanyID>(i + 1);
		this->Book(company, LedgerKind::Maintenance, -this->RunningPrice(upkeep[i]));
		if (before[i] >= 0 && this->companies[i].money < 0) this->AddNews(NewsType::InDebt, company, "");
	}
	this->TickFinanceMonth();
	this->TickSubsidies();
}

void World::Arrive(Carrier &train, FacilityID platform)
{
	/* The first platform stands for the whole station. */
	const FacilityID id = this->facilities.at(platform).main == INVALID_ID ? platform : this->facilities.at(platform).main;
	Facility &f = this->facilities.at(id);
	const FacilityKind kind = this->facilities.at(platform).kind;
	/* A station can have its first train and its first bus. */
	bool first = f.arrivals++ == 0;
	if (platform != id) {
		first |= kind != f.kind;
		for (FacilityID other : this->PlatformsOf(id)) first &= other == id || this->facilities.at(other).kind != kind || this->facilities.at(other).arrivals == 0;
		this->facilities.at(platform).arrivals++;
	}
	if (first) {
		this->AddNews(kind == FacilityKind::BusStop ? NewsType::FirstBus : kind == FacilityKind::TruckStop ? NewsType::FirstTruck : kind == FacilityKind::Dock ? NewsType::FirstShip : NewsType::FirstTrain, train.owner, f.name);
		this->LinkNews(train, id);
	}
	train.at_station = id;
	train.stop_ticks = 0;
	train.clock.emptied = false;
	/* A stop on the way is not in the timetable. */
	if (train.orders[train.current_order].station == id) this->UpdateTimetable(train, true);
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
	Money earned = 0; // By trains that brought it part of the way.
	for (const CargoPacket &p : packets) {
		const double metres = Distance(p.origin_pos, to);
		auto bill = std::find_if(bills.begin(), bills.end(), [&p](const Delivery &d) { return d.origin == p.origin && d.cargo == p.cargo; });
		if (bill == bills.end()) bill = bills.insert(bills.end(), Delivery{this->tick, p.origin, train.at_station, p.cargo, 0, static_cast<uint32_t>(std::lround(metres))});
		const Money income = this->WithSubsidy(DeliveryIncome(p.cargo, p.amount, metres, p.periods * this->settings.cargo_aging / 100, this->land->GetClimate()), p.cargo, p.source, station->second, train.owner);
		bill->amount += p.amount;
		bill->periods = std::max(bill->periods, p.periods);
		bill->income += income;
		sum += income;
		earned += p.earned;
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
	train.income += sum - earned;
	train.trips++;
}

/** Put cargo on a platform for another train. Adapted from CargoPayment::PayTransfer() in OpenTTD's src/economy.cpp. */
void World::TransferCargo(Carrier &train, Facility &station, CargoPacket part)
{
	/* The company is paid at the end. This only shows which train did what part of the work. */
	const Money worth = DeliveryIncome(part.cargo, part.amount, Distance(part.origin_pos, station.pos), part.periods * this->settings.cargo_aging / 100, this->land->GetClimate());
	const Money earned = (worth - part.earned) * this->settings.feeder_share / 100;
	part.earned += earned;
	train.income += earned;
	AddPacket(station.Cargo(part.cargo).packets, part);
}

/**
 * Cargo that is meant for trains which came earlier and wait for a full load, like ReserveConsist() in OpenTTD.
 * Otherwise, several trains could wait for ever with half a load.
 */
uint32_t World::ReservedCargo(const Carrier &train, CargoType cargo) const
{
	uint32_t reserved = 0;
	if (!this->settings.improved_loading) return reserved;
	auto count = [&](const auto &carriers) {
		bool passed = false; // Those with a lower number go first when they came at the same time.
		for (const auto &[id, t] : carriers) {
			passed |= &t == &train;
			if (&t == &train || t.at_station != train.at_station || !t.running || t.orders.empty()) continue;
			if (t.stop_ticks < train.stop_ticks || (t.stop_ticks == train.stop_ticks && passed)) continue;
			const Order &order = t.orders[t.current_order];
			if (order.station != t.at_station || (order.load != OrderLoad::Full && order.load != OrderLoad::FullAny)) continue;
			for (const Vehicle &v : t.vehicles) {
				if (v.cargo_type == cargo) reserved += v.Room();
			}
		}
	};
	const Facility &station = this->facilities.at(train.at_station);
	if (station.IsOnRoad() || !station.places.empty()) count(this->road_vehicles);
	if (station.Has(FacilityKind::Dock)) count(this->ships);
	if (!station.places.empty()) count(this->trains);
	return reserved;
}

/**
 * A train reaches a station that it only has to pass.
 * @param stopped It stands there, because it has to turn around. Otherwise it goes on without stopping, if it can.
 */
void World::PassStation(TrainID id, Train &train, bool stopped)
{
	const uint32_t next = (train.current_order + 1) % static_cast<uint32_t>(train.orders.size());
	if (!stopped) {
		const Order &order = train.orders[next];
		if (order.kind == OrderKind::Conditional || order.station == INVALID_ID || !this->CanGoOn(id, train, this->PlatformsFor(order.station, train))) return;
	}
	this->UpdateTimetable(train, true);
	train.current_order = next;
	train.arriving = INVALID_ID;
	train.may_turn = stopped;
	train.retry = 0;
	if (this->ProcessOrders(train)) this->PlanService(id, train);
}

/**
 * Unload and load a train that stands in a station.
 * @return True when it is ready to leave.
 */
bool World::HandleCargo(Carrier &train)
{
	const FacilityID id = train.at_station;
	Order order = train.orders[train.current_order];
	if (order.station != id) order = Order{id}; // A stop on the way.
	Facility &station = this->facilities.at(id);
	train.stop_ticks++;

	if (order.unload != OrderUnload::None && !train.clock.emptied) {
		/* Cargo that was loaded here stays on the train. */
		auto is_for_here = [id](const CargoPacket &p) { return p.origin != id; };
		for (Vehicle &wagon : train.vehicles) {
			auto packet = std::find_if(wagon.cargo.begin(), wagon.cargo.end(), is_for_here);
			if (packet == wagon.cargo.end()) continue;
			/* The first industry with room, or a full one when all are full. */
			auto user = this->industries.end();
			for (auto i = this->industries.begin(); i != this->industries.end(); ++i) {
				const IndustryStore *supply = i->Input(packet->cargo);
				if (supply == nullptr || !Serves(*this, station, *i)) continue;
				user = i;
				if (supply->amount < rules::MILL_CAPACITY) break;
			}
			const bool wanted = order.unload != OrderUnload::Transfer && (user != this->industries.end() || this->Consumes(station, packet->cargo));
			if (!wanted && order.unload == OrderUnload::IfPossible) continue;

			uint32_t amount = rules::LOAD_AMOUNT;
			IndustryStore *store = nullptr;
			if (wanted && user != this->industries.end()) {
				store = &*std::find_if(user->inputs.begin(), user->inputs.end(), [&](const IndustryStore &s) { return s.cargo == packet->cargo; });
				if (store->amount >= rules::MILL_CAPACITY) {
					train.status = TrainStatus::WaitingForRoom;
					train.waited++;
					return false;
				}
				amount = std::min(amount, rules::MILL_CAPACITY - store->amount);
			}
			train.status = TrainStatus::Unloading;
			if (train.stop_ticks % rules::LOAD_TICKS != 0) return false;
			CargoPacket part = TakeCargo(*packet, amount);
			if (packet->amount == 0) wagon.cargo.erase(packet);
			if (store != nullptr) {
				store->amount += part.amount;
				store->moved += part.amount;
			}
			if (wanted) {
				/* What people need goes to the town of the station, as in DeliverGoods(). */
				if (auto town = this->towns.find(station.town); town != this->towns.end()) {
					const TownEffect effect = GetCargoSpec(part.cargo).effect;
					if (effect == TownEffect::Food) town->second.food += part.amount;
					if (effect == TownEffect::Water) town->second.water += part.amount;
				}
				AddPacket(train.unloaded, part);
			} else {
				this->TransferCargo(train, station, part);
			}
			return false;
		}
		train.clock.emptied = true;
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
			c.last_speed = static_cast<uint8_t>(std::min(255.0, train.TopSpeed() * (IsShip(v.kind) ? 2 : 1))); // OpenTTD counts the speed of ships in halves.
			c.last_age = static_cast<uint8_t>(std::min<uint64_t>(255, (this->tick - train.vehicles[0].life.built) / rules::YEAR));
			if (next == nullptr && !c.packets.empty() && c.Waiting() > this->ReservedCargo(train, v.cargo_type)) next = &v;
		}
		if (next != nullptr) {
			train.status = TrainStatus::Loading;
			station.by_ship = IsShip(next->kind);
			if (train.stop_ticks % rules::LOAD_TICKS == 0) MovePackets(station.Cargo(next->cargo_type).packets, next->cargo, std::min(next->Room(), rules::LOAD_AMOUNT));
			return false;
		}
		if (room && order.load == OrderLoad::FullAny) {
			/* Is there a kind of cargo for which every wagon is full? */
			std::array<uint32_t, CARGO_TYPES> wagons{}, full{};
			for (const Vehicle &v : train.vehicles) {
				if (GetVehicleSpec(v.kind).capacity == 0) continue;
				wagons[static_cast<size_t>(v.cargo_type)]++;
				if (v.Room() == 0) full[static_cast<size_t>(v.cargo_type)]++;
			}
			for (size_t c = 0; c < CARGO_TYPES; c++) room &= wagons[c] == 0 || full[c] < wagons[c];
		}
		if (room && (order.load == OrderLoad::Full || order.load == OrderLoad::FullAny)) {
			train.status = TrainStatus::WaitingForCargo;
			train.waited++;
			return false;
		}
	}
	return train.stop_ticks >= SHORTEST_STOP;
}

/** What every step does to trains, buses and trucks alike: cargo ages, and the clock of the timetable runs. */
void World::TickCarrier(Carrier &carrier)
{
	if (++carrier.age_ticks >= scale::CARGO_AGING_TICKS) {
		carrier.age_ticks = 0;
		for (Vehicle &v : carrier.vehicles) {
			for (CargoPacket &p : v.cargo) p.periods++;
		}
	}
	if (carrier.running) carrier.clock.time++;
}

/** Load and unload. @return True while the carrier stays at its station. */
bool World::StaysAtStation(Carrier &carrier)
{
	if (!carrier.running) {
		carrier.status = TrainStatus::Stopped;
		return true;
	}
	const Order now = carrier.HasGoals() ? carrier.orders[carrier.current_order] : Order{};
	const bool planned = now.kind == OrderKind::Station && now.station == carrier.at_station && !now.via;
	const bool stay = carrier.HasGoals() && !carrier.to_depot && (planned || now.calls);
	if (stay) {
		const bool ready = this->HandleCargo(carrier);
		if (!ready || (planned && carrier.clock.time < this->StepsToStay(carrier))) return true;
	}
	this->PayDelivery(carrier);
	if (stay && planned) {
		this->UpdateTimetable(carrier, false);
		carrier.current_order = (carrier.current_order + 1) % static_cast<uint32_t>(carrier.orders.size());
	}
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

/** Is any part of a train as close to another one as it only gets in a collision? */
static bool AreTouching(const World &world, const Train &a, const Train &b)
{
	constexpr double STEP = 2;
	const double reach = a.Length() + b.Length() + STEP;
	if (Distance(RoutePose(world, a, a.position).pos, RoutePose(world, b, b.position).pos) > reach) return false;
	std::vector<Vec3> parts;
	for (double d = 0; d <= b.Length(); d += STEP) parts.push_back(RoutePose(world, b, b.position - d).pos);
	for (double d = 0; d <= a.Length(); d += STEP) {
		const Vec3 p = RoutePose(world, a, a.position - d).pos;
		if (std::any_of(parts.begin(), parts.end(), [&p](const Vec3 &q) { return Distance(p, q) < rules::CRASH_DISTANCE; })) return true;
	}
	return false;
}

/** Adapted from Train::Crash() in OpenTTD's src/train_cmd.cpp. @return Number of victims. */
uint32_t World::WreckTrain(Train &train)
{
	if (train.wreck_ticks > 0) return 0;
	uint32_t passengers = 0;
	this->PayDelivery(train);
	for (Vehicle &v : train.vehicles) {
		if (v.cargo_type == CargoType::Passengers) passengers += v.Amount();
		this->WasteCargo(v);
		v.cargo.clear();
	}
	train.wreck_ticks = 1;
	train.speed = 0;
	train.limit = train.Leading();
	train.arriving = train.at_station = INVALID_ID;
	train.running = train.to_depot = train.pass_red = train.unprotected = false;
	train.life.breaks_in = train.life.broken_for = 0;
	train.clock.ForgetDistance();
	train.status = TrainStatus::Wrecked;
	/* Two people drive a train. */
	return 2 + this->RandomBelow(passengers + 1);
}

/** Adapted from CheckTrainCollision(). Trains that obey their signals never meet, so only the others need a look. */
void World::TickCollisions()
{
	for (auto &[id, t] : this->trains) {
		if (!t.unprotected || t.wreck_ticks > 0 || t.depot != INVALID_ID) continue;
		for (auto &[other_id, other] : this->trains) {
			if (other_id == id || other.depot != INVALID_ID || other.owner != t.owner || (t.speed == 0 && other.speed == 0) || !AreTouching(*this, t, other)) continue;
			const Vec2 pos = RoutePose(*this, t, t.Leading()).pos.Flat();
			uint32_t people = this->WreckTrain(t);
			people += this->WreckTrain(other);
			NewsItem item{this->tick, NewsType::TrainsCollide, t.owner, t.name};
			item.place2 = other.name;
			item.value = static_cast<int32_t>(people);
			item.link = {NewsLinkKind::Place, 0, pos};
			this->AddNews(std::move(item));
			this->ChangeStationRatings(pos, t.owner, -160, 30);
			break;
		}
	}
}

/** Adapted from HandleCrashedTrain(): after some time, one vehicle after another is taken away. */
void World::TickWrecks()
{
	for (auto it = this->trains.begin(); it != this->trains.end();) {
		Train &t = it->second;
		if (t.wreck_ticks == 0 || ++t.wreck_ticks < rules::TRAIN_WRECK_TICKS || (t.wreck_ticks - rules::TRAIN_WRECK_TICKS) % rules::WRECK_PART_TICKS != 0) {
			++it;
			continue;
		}
		if (t.vehicles.size() > 1) {
			/* The end of the train moves up, also when that is the end that went first. */
			t.vehicles.pop_back();
			t.limit = t.Leading();
			t.UpdateValue();
			++it;
			continue;
		}
		this->train_results.erase(it->first);
		this->DeleteNewsAbout(NewsLinkKind::Train, it->first);
		it = this->trains.erase(it);
	}
}

void World::TickTrain(TrainID id, Train &train)
{
	if (train.wreck_ticks > 0) return;
	if (train.test) return this->TickTestTrain(id, train);

	this->TickCarrier(train);
	if (this->TickBreakdown(train)) return;
	if (train.running && this->TickUnbunching(train)) return;

	const bool has_orders = train.HasGoals();
	if (train.at_station != INVALID_ID) {
		if (this->StaysAtStation(train)) return;
		train.arriving = INVALID_ID;
		train.may_turn = true;
		if (has_orders && this->ProcessOrders(train)) this->PlanService(id, train);
	}

	/* Where to? */
	std::vector<FacilityID> goals;
	auto add_depots = [&]() {
		for (const auto &[f_id, f] : this->facilities) {
			if (f.kind == FacilityKind::Depot && f.owner == train.owner) goals.push_back(f_id);
		}
	};
	auto skip_order = [&]() {
		/* As in OpenTTD, a train without a depot nearby goes on with the next order. */
		this->UpdateTimetable(train, true);
		train.current_order = (train.current_order + 1) % static_cast<uint32_t>(train.orders.size());
		train.retry = 0;
		train.lost = false;
	};
	bool depot_order = false, any_depot = false, via = false;
	if (train.to_depot) {
		add_depots();
		if (goals.empty()) train.to_depot = train.life.to_service = false;
	} else if (has_orders && this->ProcessOrders(train)) {
		const Order &order = train.orders[train.current_order];
		depot_order = order.kind == OrderKind::Depot;
		any_depot = order.station == INVALID_ID;
		if (any_depot) {
			add_depots();
			if (goals.empty()) skip_order();
		} else {
			goals = this->PlatformsFor(order.station, train);
			if (goals.empty()) skip_order(); // All its platforms are gone, but not its stops.
			via = order.via && order.kind == OrderKind::Station;
		}
	}
	if (train.depot != INVALID_ID && !train.running) {
		train.status = TrainStatus::InDepot;
		return;
	}

	const TrainStatus before = train.status;
	const FacilityID was_arriving = train.arriving;
	const Movement m = this->MoveTrain(id, train, goals, false);
	if (m == Movement::Arrived) {
		const FacilityID here = train.arriving;
		train.arriving = INVALID_ID;
		if (train.to_depot) {
			this->EnterDepot(id, train, here);
		} else if (depot_order) {
			this->PutInDepot(train, here);
			this->FollowDepotOrder(id, train);
		} else if (via && std::find(goals.begin(), goals.end(), here) != goals.end()) {
			this->PassStation(id, train, true);
		} else {
			this->Arrive(train, here);
		}
	} else if (via && train.running && train.arriving != was_arriving && std::find(goals.begin(), goals.end(), train.arriving) != goals.end()) {
		this->PassStation(id, train, false);
	} else if (!train.running) {
		train.status = train.speed > 0 ? TrainStatus::Braking : TrainStatus::Stopped;
	} else if (goals.empty()) {
		train.status = TrainStatus::NoOrders;
	} else if (m == Movement::NoWay && any_depot) {
		skip_order();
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
	this->TickVisitors();
	if (this->tick % calendar::DAY == 0) {
		this->TickFinanceDay();
		this->TickNewsDay();
		this->TickModelsDay();
		this->TickVehiclesDay();
		this->TickDisasterDay();
	}
	for (const auto &[id, t] : this->Carriers()) this->PruneOrders(*t);
	for (auto &[id, t] : this->trains) this->TickTrain(id, t);
	this->TickCollisions();
	this->TickWrecks();
	this->TickRoadVehicles();
	for (auto &[id, s] : this->ships) this->TickShip(id, s);
	this->TickMonth();
	this->TickTowns();
}

} // namespace rf
