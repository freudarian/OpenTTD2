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

TrainID World::TrainOnLine(SectionID section) const
{
	for (const auto &[id, t] : this->trains) {
		if (std::any_of(t.route.begin(), t.route.end(), [section](const RouteLeg &l) { return l.section == section; })) return id;
	}
	return INVALID_ID;
}

TrainID World::TrainAt(const Facility &facility) const
{
	for (const auto &[id, t] : this->trains) {
		const std::optional<double> place = PlaceOnRoute(t, facility);
		if (place.has_value() && std::abs(t.position - t.Length() / 2 - *place) < (t.Length() + rules::FACILITY_LENGTH) / 2) return id;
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
	if (plan.level.has_value()) {
		const TrackSection &old = this->sections.at(command.draft.section);
		const Levelling &level = plan.level->alignment.Levellings().back();
		edit.levelled.emplace(command.draft.section, std::pair(old.alignment.DistanceFromStation(level.from), old.alignment.DistanceFromStation(level.to)));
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
	const Money cost = this->mode == GameMode::Creative ? 0 : this->Inflated(rules::FACILITY_DEMOLITION);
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
	t.route = TraceRoute(*this, command.section, false);
	const double length = t.Length();
	if (t.RouteLength() < length + 20) return {"The track is too short for the test train. It needs at least 75 m."};
	const TrainID other = this->TrainOnLine(command.section);
	if (other != INVALID_ID && !this->trains.at(other).test) return {"There is already a train on this line."};
	/* There is one test train for each company. */
	std::erase_if(this->trains, [company](const auto &item) { return item.second.test && item.second.owner == company; });
	t.position = length + 5;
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
	if (!command.running) t->clock.ForgetDistance();
	return {};
}

CommandResult World::Run(const BuyTrain &command, CompanyID company)
{
	if (command.engine >= VehicleKind::End || !GetVehicleSpec(command.engine).IsEngine()) return {"Choose a locomotive."};
	if (command.wagon >= VehicleKind::End || GetVehicleSpec(command.wagon).IsEngine()) return {"Choose a wagon."};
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
	Train t;
	Money price = 0;
	for (VehicleKind kind : kinds) {
		if (!this->CanBuyModel(kind, company)) return {"The " + this->ModelName(kind) + " is not for sale."};
		t.vehicles.push_back(this->MakeVehicle(kind));
		price += t.vehicles.back().life.value;
	}
	if (t.Length() > rules::FACILITY_LENGTH) return {"The train would not fit along a platform."};
	if (this->TrainOnLine(depot->second.section) != INVALID_ID) return {"There is already a train on this line, and there are no signals yet to keep two apart."};
	if (!this->CanPay(company, price)) return {"There is not enough money for this."};

	t.owner = company;
	t.name = "Train " + std::to_string(++this->Owner(company).trains_bought);
	t.route = TraceRoute(*this, depot->second.section, false);
	t.position = *StopPosition(t, depot->second);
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
	Train *t = this->OwnTrain(command.train, company);
	if (t == nullptr) return {"There is no train."};
	if (this->DepotOf(*t) == INVALID_ID) return {"A train can only be sold in a depot."};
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
	Train *t = this->OwnTrain(command.train, company);
	if (t == nullptr) return {"There is no train."};
	for (const auto &[id, f] : this->facilities) {
		if (f.kind != FacilityKind::Depot || !PlaceOnRoute(*t, f).has_value()) continue;
		t->to_depot = true;
		t->life.to_service = false;
		t->running = true;
		return {};
	}
	return {"There is no depot on this line."};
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
	for (const auto &[id, f] : this->facilities) upkeep[f.owner - 1u] += rules::FACILITY_UPKEEP;
	for (auto &[id, t] : this->trains) {
		if (t.test) continue;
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

void World::Arrive(Train &train, FacilityID id)
{
	Facility &f = this->facilities.at(id);
	if (f.arrivals++ == 0) {
		this->AddNews(NewsType::FirstTrain, train.owner, f.name);
		this->LinkNews(train, id);
	}
	train.at_station = id;
	train.stop_ticks = 0;
	train.clock.emptied = false;
	this->UpdateTimetable(train, true);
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
	Money earned = 0; // By trains that brought it part of the way.
	for (const CargoPacket &p : packets) {
		const double metres = Distance(p.origin_pos, to);
		auto bill = std::find_if(bills.begin(), bills.end(), [&p](const Delivery &d) { return d.origin == p.origin && d.cargo == p.cargo; });
		if (bill == bills.end()) bill = bills.insert(bills.end(), Delivery{this->tick, p.origin, train.at_station, p.cargo, 0, static_cast<uint32_t>(std::lround(metres))});
		const Money income = this->WithSubsidy(DeliveryIncome(p.cargo, p.amount, metres, p.periods), p.cargo, p.source, station->second, train.owner);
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
void World::TransferCargo(Train &train, Facility &station, CargoPacket part)
{
	/* The company is paid at the end. This only shows which train did what part of the work. */
	constexpr int SHARE = 75; // Per cent.
	const Money worth = DeliveryIncome(part.cargo, part.amount, Distance(part.origin_pos, station.pos), part.periods);
	const Money earned = (worth - part.earned) * SHARE / 100;
	part.earned += earned;
	train.income += earned;
	AddPacket(station.Cargo(part.cargo).packets, part);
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

	if (order.unload != OrderUnload::None && !train.clock.emptied) {
		/* Cargo that was loaded here stays on the train. */
		auto is_for_here = [id](const CargoPacket &p) { return p.origin != id; };
		for (Vehicle &wagon : train.vehicles) {
			auto packet = std::find_if(wagon.cargo.begin(), wagon.cargo.end(), is_for_here);
			if (packet == wagon.cargo.end()) continue;
			auto user = std::find_if(this->industries.begin(), this->industries.end(), [&](const Industry &i) { return i.Input(packet->cargo) != nullptr && Serves(*this, station, i); });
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
			c.last_speed = static_cast<uint8_t>(std::min(255.0, train.TopSpeed()));
			c.last_age = static_cast<uint8_t>(std::min<uint64_t>(255, (this->tick - train.vehicles[0].life.built) / rules::YEAR));
			if (next == nullptr && !c.packets.empty()) next = &v;
		}
		if (next != nullptr) {
			train.status = TrainStatus::Loading;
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

void World::TickTrain(TrainID id, Train &train)
{
	if (train.test) {
		TickTestTrain(*this, train);
		return;
	}

	if (++train.age_ticks >= scale::CARGO_AGING_TICKS) {
		train.age_ticks = 0;
		for (Vehicle &v : train.vehicles) {
			for (CargoPacket &p : v.cargo) p.periods++;
		}
	}

	if (train.running) train.clock.time++;
	if (this->TickBreakdown(train)) return;
	if (train.running && this->TickUnbunching(train)) return;

	const bool has_orders = train.HasGoals();
	if (train.at_station != INVALID_ID) {
		if (!train.running) {
			train.status = TrainStatus::Stopped;
			return;
		}
		const bool stay = has_orders && !train.to_depot && train.orders[train.current_order].kind == OrderKind::Station && train.orders[train.current_order].station == train.at_station;
		if (stay) {
			const bool ready = this->HandleCargo(train);
			if (!ready || train.clock.time < this->StepsToStay(train)) return;
		}
		this->PayDelivery(train);
		if (stay) {
			this->UpdateTimetable(train, false);
			train.current_order = (train.current_order + 1) % static_cast<uint32_t>(train.orders.size());
		}
		train.at_station = INVALID_ID;
		if (has_orders && this->ProcessOrders(train)) this->PlanService(train);
	}

	/* Where to? */
	FacilityID target = INVALID_ID;
	std::optional<double> stop;
	TrainStatus problem = TrainStatus::Stopped;
	auto find_depot = [&]() {
		for (const auto &[depot, f] : this->facilities) {
			if (f.kind != FacilityKind::Depot || f.owner != train.owner) continue;
			const std::optional<double> place = StopPosition(train, f);
			if (!place.has_value() || (stop.has_value() && std::abs(*stop - train.position) <= std::abs(*place - train.position))) continue;
			stop = place;
			target = depot;
		}
	};
	bool depot_order = false;
	if (train.to_depot) {
		find_depot();
		if (target == INVALID_ID) train.to_depot = train.life.to_service = false;
	} else if (!has_orders || !this->ProcessOrders(train)) {
		problem = TrainStatus::NoOrders;
	} else {
		const Order &order = train.orders[train.current_order];
		depot_order = order.kind == OrderKind::Depot;
		target = order.station;
		if (target == INVALID_ID) {
			find_depot();
			if (target == INVALID_ID) {
				/* As in OpenTTD, a train without a depot nearby goes on with the next order. */
				this->UpdateTimetable(train, true);
				train.current_order = (train.current_order + 1) % static_cast<uint32_t>(train.orders.size());
			}
		} else {
			stop = StopPosition(train, this->facilities.at(target));
			if (!stop.has_value()) problem = TrainStatus::NoRoute;
		}
	}

	bool go = train.running && stop.has_value();
	if (go) {
		const int8_t wanted = *stop > train.position ? 1 : -1;
		if (train.speed == 0) train.direction = wanted;
		if (wanted != train.direction && std::abs(*stop - train.position) > 0.02) go = false; // Brake first, then reverse.
	}
	const TrainStatus before = train.status;
	if (go) {
		if (!DriveTrain(*this, train, std::abs(*stop - train.position), true)) return;
		if (train.to_depot) {
			this->EnterDepot(id, train);
		} else if (depot_order) {
			this->FollowDepotOrder(id, train);
		} else {
			this->Arrive(train, target);
		}
		return;
	}
	const double to_end = train.direction > 0 ? train.RouteLength() - train.position : train.position - train.Length();
	DriveTrain(*this, train, std::max(0.0, to_end), false);
	if (train.running && problem != TrainStatus::Stopped) {
		train.status = problem;
		if (problem == TrainStatus::NoRoute && before != problem) {
			this->AddNews(NewsType::NoRoute, train.owner, this->facilities.at(target).name);
			this->LinkNews(train, target);
		}
	} else if (train.speed > 0) {
		train.status = TrainStatus::Braking;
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
	for (auto &[id, t] : this->trains) this->PruneOrders(t);
	for (auto &[id, t] : this->trains) this->TickTrain(id, t);
	this->TickMonth();
	this->TickTowns();
}

} // namespace rf
