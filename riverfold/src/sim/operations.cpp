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

void World::Book(CompanyID company, LedgerKind kind, Money amount)
{
	/* Nothing has a price in Creative mode, but income is still shown. */
	if (this->mode == GameMode::Creative && kind != LedgerKind::CargoIncome) return;
	Company &c = this->Owner(company);
	c.money += amount;
	c.totals[static_cast<size_t>(kind)] += amount;
}

void World::AddNews(NewsType type, CompanyID company, std::string place, Money amount, CargoType cargo)
{
	this->news.push_back({this->tick, type, company, std::move(place), amount, cargo});
	if (this->news.size() > MAX_NEWS) this->news.erase(this->news.begin());
}

CommandResult World::Run(const FoundCompany &command, CompanyID)
{
	if (this->companies.size() >= MAX_COMPANIES) return {"There is no room for another company."};
	if (command.name.empty() || command.name.size() > 40) return {"Choose a name of 1 to 40 characters."};
	for (const Company &c : this->companies) {
		if (c.name == command.name) return {"There is already a company with this name."};
	}
	this->companies.push_back({command.name, START_MONEY});
	return {{}, 0, static_cast<uint32_t>(this->companies.size())};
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
	if (this->Blocked(edit, true)) return {"A train is in " + it->second.name + "."};
	const Money cost = this->mode == GameMode::Creative ? 0 : rules::FACILITY_DEMOLITION;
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
	Train *t = this->OwnTrain(command.train, company);
	if (t == nullptr) return {"There is no train."};
	t->running = command.running;
	t->to_depot = false;
	return {};
}

CommandResult World::Run(const BuyTrain &command, CompanyID company)
{
	auto depot = this->facilities.find(command.depot);
	if (depot == this->facilities.end() || depot->second.kind != FacilityKind::Depot || depot->second.owner != company) return {"Choose one of your depots first."};
	if (command.wagons < 1 || command.wagons > rules::MAX_WAGONS) return {"A train has 1 to 4 wagons."};
	const Money price = this->mode == GameMode::Creative ? 0 : TrainPrice(command.wagons);
	if (!this->CanPay(company, price)) return {"There is not enough money for this."};

	Train t;
	t.owner = company;
	t.name = "Train " + std::to_string(++this->Owner(company).trains_bought);
	t.vehicles.push_back(Vehicle(VehicleKind::Locomotive));
	for (uint32_t i = 0; i < command.wagons; i++) t.vehicles.push_back(Vehicle(VehicleKind::GrainWagon));
	this->PutInDepot(t, command.depot);
	t.running = false;
	t.value = price;
	t.built = this->tick;
	this->Book(company, LedgerKind::Vehicles, -price);
	const TrainID id = this->next_id++;
	this->trains.emplace(id, std::move(t));
	return {{}, price, id};
}

CommandResult World::Run(const SellTrain &command, CompanyID company)
{
	Train *t = this->OwnTrain(command.train, company);
	if (t == nullptr) return {"There is no train."};
	if (t->depot == INVALID_ID) return {"A train can only be sold in a depot."};
	this->PayDelivery(*t);
	for (const Vehicle &v : t->vehicles) {
		for (const CargoPacket &p : v.cargo) this->wasted[p.cargo] += p.amount;
	}
	const Money value = t->value;
	this->Book(company, LedgerKind::Vehicles, value);
	this->trains.erase(command.train);
	return {{}, -value};
}

CommandResult World::Run(const SetOrders &command, CompanyID company)
{
	Train *t = this->OwnTrain(command.train, company);
	if (t == nullptr || t->test) return {"There is no train."};
	if (command.orders.size() > rules::MAX_ORDERS) return {"A train can have at most 20 orders."};
	for (const Order &o : command.orders) {
		auto it = this->facilities.find(o.station);
		if (it == this->facilities.end() || it->second.kind != FacilityKind::Station || it->second.owner != company) return {"Choose one of your own stations."};
		if (o.load != OrderLoad::IfPossible && o.load != OrderLoad::Full && o.load != OrderLoad::None) return {"This order is not possible."};
		if (o.unload != OrderUnload::IfPossible && o.unload != OrderUnload::None) return {"This order is not possible."};
	}
	t->orders = command.orders;
	if (t->current_order >= t->orders.size()) t->current_order = 0;
	return {};
}

CommandResult World::Run(const SkipOrder &command, CompanyID company)
{
	Train *t = this->OwnTrain(command.train, company);
	if (t == nullptr) return {"There is no train."};
	if (t->orders.size() < 2) return {"This train has no other order."};
	t->current_order = (t->current_order + 1) % static_cast<uint32_t>(t->orders.size());
	return {};
}

CommandResult World::Run(const SendToDepot &command, CompanyID company)
{
	Train *t = this->OwnTrain(command.train, company);
	if (t == nullptr) return {"There is no train."};
	if (t->depot != INVALID_ID) return {"This train is in a depot already."};
	for (const auto &[id, f] : this->facilities) {
		if (f.kind != FacilityKind::Depot || f.owner != company || !this->CanReach(command.train, id)) continue;
		t->to_depot = true;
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
		if (f.kind == FacilityKind::Station && f.Cargo(cargo).rated && f.Cargo(cargo).rating > 0) shares.push_back({id, &f, 0});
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
		if (f.kind != FacilityKind::Station) continue;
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
		}
	}
	for (const CargoPacket &p : lost) this->wasted[p.cargo] += p.amount;
}

void World::TickIndustry(Industry &industry, uint32_t index)
{
	const IndustrySpec &spec = GetIndustrySpec(industry.kind);
	auto store = [](std::vector<IndustryStore> &stores, CargoType cargo) -> IndustryStore & {
		return *std::find_if(stores.begin(), stores.end(), [cargo](const IndustryStore &s) { return s.cargo == cargo; });
	};
	std::vector<FacilityID> stations;
	for (const auto &[id, f] : this->facilities) {
		if (Serves(*this, f, industry)) stations.push_back(id);
	}

	if (industry.IsSupplier()) {
		uint32_t made = 0;
		for (const IndustrySpec::Output &o : spec.outputs) {
			IndustryStore &s = store(industry.outputs, o.cargo);
			const uint32_t harvest = std::min(o.rate, rules::STORE_CAPACITY - std::min(s.amount, rules::STORE_CAPACITY));
			s.amount += harvest;
			s.total += harvest;
			s.made += harvest;
			made += harvest;
		}
		if (industry.working && made == 0) {
			/* On a big map, only farms with a station make news. */
			if (!stations.empty()) this->AddNews(NewsType::FarmFull, 0, IndustryName(*this, industry), 0, industry.outputs[0].cargo);
			industry.working = false;
		} else if (std::any_of(industry.outputs.begin(), industry.outputs.end(), [](const IndustryStore &s) { return s.amount < rules::STORE_CAPACITY / 2; })) {
			industry.working = true;
		}
	} else {
		uint32_t used = 0;
		for (const IndustrySpec::Input &i : spec.inputs) {
			IndustryStore &s = store(industry.inputs, i.cargo);
			const uint32_t ground = std::min(s.amount, std::max(rules::MILL_SPEED, s.amount / 10));
			s.amount -= ground;
			s.total += ground;
			s.made += ground;
			used += ground;
			IndustryStore &result = store(industry.outputs, i.result);
			const uint32_t made = ground * i.yield / 16;
			const uint32_t kept = std::min(made, rules::STORE_CAPACITY - std::min(result.amount, rules::STORE_CAPACITY));
			result.amount += kept;
			result.total += made;
			result.made += made;
			this->wasted[i.result] += made - kept;
		}
		if (industry.working != (used > 0)) {
			/* Waiting for the next train is not news. An industry that nobody serves any more is. */
			const bool served = std::any_of(this->trains.begin(), this->trains.end(), [&](const auto &t) {
				return t.second.running && std::any_of(t.second.orders.begin(), t.second.orders.end(), [&](const Order &o) { return std::find(stations.begin(), stations.end(), o.station) != stations.end(); });
			});
			if (used > 0 || !served) {
				industry.working = used > 0;
				this->AddNews(industry.working ? NewsType::MillStarts : NewsType::MillStops, 0, IndustryName(*this, industry), 0, industry.inputs[0].cargo);
			}
		}
	}

	/* Cargo only comes to stations where a vehicle has called for it. What the carts take and the station does not get is lost. */
	for (IndustryStore &s : industry.outputs) {
		if (std::none_of(stations.begin(), stations.end(), [&](FacilityID id) { return this->facilities.at(id).Cargo(s.cargo).rated; })) continue;
		const uint32_t taken = std::min(rules::CART_LOAD, s.amount);
		const uint32_t moved = this->MoveCargo(s.cargo, taken, stations, {SourceKind::Industry, index});
		s.amount -= taken;
		s.moved += moved;
		this->wasted[s.cargo] += taken - moved;
	}
}

void World::TickIndustries()
{
	if (this->tick % rules::INDUSTRY_TICKS != 0) return;
	for (uint32_t i = 0; i < this->industries.size(); i++) this->TickIndustry(this->industries[i], i);
}

void World::TickMonth()
{
	if (this->tick % scale::MONTH != 0) return;
	for (Industry &i : this->industries) {
		for (auto *stores : {&i.outputs, &i.inputs}) {
			for (IndustryStore &s : *stores) {
				s.last_made = std::exchange(s.made, 0);
				s.last_moved = std::exchange(s.moved, 0);
			}
		}
	}
	std::vector<Money> before, upkeep(this->companies.size());
	for (const Company &c : this->companies) before.push_back(c.money);
	for (const auto &[id, s] : this->sections) upkeep[s.owner - 1u] += static_cast<Money>(s.alignment.Length() / 2) * rules::TRACK_UPKEEP;
	for (const auto &[id, f] : this->facilities) upkeep[f.owner - 1u] += rules::FACILITY_UPKEEP;
	for (auto &[id, t] : this->trains) {
		if (t.test) continue;
		t.value -= t.value / 120;
		if (!t.running) continue;
		if (this->mode == GameMode::Company) t.costs += rules::TRAIN_UPKEEP;
		this->Book(t.owner, LedgerKind::RunningCosts, -rules::TRAIN_UPKEEP);
	}
	for (size_t i = 0; i < this->companies.size(); i++) {
		const CompanyID company = static_cast<CompanyID>(i + 1);
		this->Book(company, LedgerKind::Maintenance, -upkeep[i]);
		if (before[i] >= 0 && this->companies[i].money < 0) this->AddNews(NewsType::InDebt, company, "");
	}
}

void World::Arrive(Train &train, FacilityID id)
{
	Facility &f = this->facilities.at(id);
	if (f.arrivals++ == 0) this->AddNews(NewsType::FirstTrain, train.owner, f.name);
	train.at_station = id;
	train.stop_ticks = 0;
}

/** Pay for everything that was unloaded during this stop, once. */
void World::PayDelivery(Train &train)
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
		const Money income = DeliveryIncome(p.cargo, p.amount, metres, p.periods);
		bill->amount += p.amount;
		bill->periods = std::max(bill->periods, p.periods);
		bill->income += income;
		sum += income;
	}
	if (company.delivered.Total() == 0) this->AddNews(NewsType::FirstDelivery, train.owner, station->second.name, sum, packets[0].cargo);
	for (const Delivery &d : bills) {
		company.delivered[d.cargo] += d.amount;
		company.deliveries.push_back(d);
		if (company.deliveries.size() > MAX_DELIVERIES) company.deliveries.erase(company.deliveries.begin());
	}
	this->Book(train.owner, LedgerKind::CargoIncome, sum);
	train.income += sum;
	train.trips++;
}

/**
 * Unload and load a train that stands in a station.
 * @return True when it is ready to leave.
 */
bool World::HandleCargo(Train &train)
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
			if (user == this->industries.end()) continue;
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
			c.last_speed = static_cast<uint8_t>(std::min(255.0, rules::LINE_SPEED * 3.6));
			c.last_age = static_cast<uint8_t>(std::min<uint64_t>(255, (this->tick - train.built) / rules::YEAR));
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

	if (++train.age_ticks >= scale::CARGO_AGING_TICKS) {
		train.age_ticks = 0;
		for (Vehicle &v : train.vehicles) {
			for (CargoPacket &p : v.cargo) p.periods++;
		}
	}

	/* Forget orders for stations that are gone. */
	for (size_t i = 0; i < train.orders.size();) {
		if (this->facilities.contains(train.orders[i].station)) {
			i++;
			continue;
		}
		train.orders.erase(train.orders.begin() + static_cast<ptrdiff_t>(i));
		if (train.current_order > i) train.current_order--;
	}
	if (train.current_order >= train.orders.size()) train.current_order = 0;

	const bool has_orders = train.orders.size() >= 2;
	if (train.at_station != INVALID_ID) {
		if (!train.running) {
			train.status = TrainStatus::Stopped;
			return;
		}
		const bool stay = has_orders && !train.to_depot && train.orders[train.current_order].station == train.at_station;
		if (stay && !this->HandleCargo(train)) return;
		this->PayDelivery(train);
		if (stay) train.current_order = (train.current_order + 1) % static_cast<uint32_t>(train.orders.size());
		train.at_station = INVALID_ID;
		train.arriving = INVALID_ID;
		train.may_turn = true;
	}

	/* Where to? */
	std::vector<FacilityID> goals;
	if (train.to_depot) {
		for (const auto &[f_id, f] : this->facilities) {
			if (f.kind == FacilityKind::Depot && f.owner == train.owner) goals.push_back(f_id);
		}
		if (goals.empty()) train.to_depot = false;
	} else if (has_orders) {
		goals.push_back(train.orders[train.current_order].station);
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
			train.to_depot = false;
			train.running = false;
			this->PutInDepot(train, here);
		} else {
			this->Arrive(train, here);
		}
	} else if (!train.running) {
		train.status = train.speed > 0 ? TrainStatus::Braking : TrainStatus::Stopped;
	} else if (goals.empty()) {
		train.status = TrainStatus::NoOrders;
	} else if (m == Movement::NoWay) {
		train.status = TrainStatus::NoRoute;
		if (before != TrainStatus::NoRoute && !train.to_depot) this->AddNews(NewsType::NoRoute, train.owner, this->facilities.at(goals[0]).name);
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
	for (auto &[id, t] : this->trains) this->TickTrain(id, t);
	this->TickMonth();
}

} // namespace rf
