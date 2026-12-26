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

void World::Book(CompanyID company, LedgerKind kind, Money amount)
{
	/* Nothing has a price in Creative mode, but income is still shown. */
	if (this->mode == GameMode::Creative && kind != LedgerKind::CargoIncome) return;
	Company &c = this->Owner(company);
	c.money += amount;
	c.totals[static_cast<size_t>(kind)] += amount;
}

void World::AddNews(NewsType type, CompanyID company, std::string place, Money amount)
{
	this->news.push_back({this->tick, type, company, std::move(place), amount});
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
	t.vehicles = {{VehicleKind::Locomotive}, {VehicleKind::GrainWagon}, {VehicleKind::GrainWagon}, {VehicleKind::GrainWagon}};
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
	return {};
}

CommandResult World::Run(const BuyTrain &command, CompanyID company)
{
	auto depot = this->facilities.find(command.depot);
	if (depot == this->facilities.end() || depot->second.kind != FacilityKind::Depot || depot->second.owner != company) return {"Choose one of your depots first."};
	if (command.wagons < 1 || command.wagons > rules::MAX_WAGONS) return {"A train has 1 to 4 wagons."};
	if (this->TrainOnLine(depot->second.section) != INVALID_ID) return {"There is already a train on this line, and there are no signals yet to keep two apart."};
	const Money price = this->mode == GameMode::Creative ? 0 : TrainPrice(command.wagons);
	if (!this->CanPay(company, price)) return {"There is not enough money for this."};

	Train t;
	t.owner = company;
	t.name = "Train " + std::to_string(++this->Owner(company).trains_bought);
	t.vehicles.push_back({VehicleKind::Locomotive});
	for (uint32_t i = 0; i < command.wagons; i++) t.vehicles.push_back({VehicleKind::GrainWagon});
	t.route = TraceRoute(*this, depot->second.section, false);
	t.position = *StopPosition(t, depot->second);
	t.running = false;
	t.value = price;
	this->Book(company, LedgerKind::Vehicles, -price);
	const TrainID id = this->next_id++;
	this->trains.emplace(id, std::move(t));
	return {{}, price, id};
}

CommandResult World::Run(const SellTrain &command, CompanyID company)
{
	Train *t = this->OwnTrain(command.train, company);
	if (t == nullptr) return {"There is no train."};
	const bool in_depot = t->speed == 0 && std::any_of(this->facilities.begin(), this->facilities.end(), [t](const auto &item) {
		if (item.second.kind != FacilityKind::Depot) return false;
		const std::optional<double> stop = StopPosition(*t, item.second);
		return stop.has_value() && std::abs(*stop - t->position) < 1;
	});
	if (!in_depot) return {"A train can only be sold in a depot."};
	this->PayDelivery(*t);
	this->wasted += t->Tonnes();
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
	for (const auto &[id, f] : this->facilities) {
		if (f.kind != FacilityKind::Depot || !PlaceOnRoute(*t, f).has_value()) continue;
		t->to_depot = true;
		t->running = true;
		return {};
	}
	return {"There is no depot on this line."};
}

void World::TickIndustries()
{
	if (this->tick % rules::INDUSTRY_TICKS != 0) return;
	for (Industry &industry : this->industries) {
		if (industry.kind == IndustryKind::Mill) {
			const uint32_t ground = std::min(industry.stock, std::max(rules::MILL_SPEED, industry.stock / 10));
			industry.stock -= ground;
			industry.total += ground;
			if (industry.working == (ground > 0)) continue;
			/* Waiting for the next train is not news. A mill that nobody serves any more is. */
			const bool served = std::any_of(this->trains.begin(), this->trains.end(), [&](const auto &t) {
				return t.second.running && std::any_of(t.second.orders.begin(), t.second.orders.end(), [&](const Order &o) {
					auto f = this->facilities.find(o.station);
					return f != this->facilities.end() && Serves(*this, f->second, industry);
				});
			});
			if (ground == 0 && served) continue;
			industry.working = ground > 0;
			this->AddNews(industry.working ? NewsType::MillStarts : NewsType::MillStops, 0, IndustryName(*this, industry));
			continue;
		}

		const uint32_t harvest = std::min(rules::FARM_HARVEST, rules::FARM_CAPACITY - std::min(industry.stock, rules::FARM_CAPACITY));
		industry.stock += harvest;
		industry.total += harvest;
		if (industry.working && harvest == 0) {
			/* On a big map, only farms with a station make news. */
			const bool served = std::any_of(this->facilities.begin(), this->facilities.end(), [&](const auto &f) { return Serves(*this, f.second, industry); });
			if (served) this->AddNews(NewsType::FarmFull, 0, IndustryName(*this, industry));
			industry.working = false;
		} else if (industry.stock < rules::FARM_CAPACITY / 2) {
			industry.working = true;
		}

		/* As in OpenTTD, cargo only comes to stations where a train has called. They share it evenly. */
		std::vector<Facility *> stations;
		for (auto &[id, f] : this->facilities) {
			if (f.arrivals > 0 && Serves(*this, f, industry)) stations.push_back(&f);
		}
		for (Facility *f : stations) {
			const uint32_t share = rules::CART_LOAD / static_cast<uint32_t>(stations.size());
			const uint32_t load = std::min({share, industry.stock, rules::STATION_CAPACITY - std::min(f->waiting, rules::STATION_CAPACITY)});
			industry.stock -= load;
			f->waiting += load;
		}
	}
}

void World::TickMonth()
{
	if (this->tick % scale::MONTH != 0) return;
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
		auto bill = std::find_if(bills.begin(), bills.end(), [&p](const Delivery &d) { return d.origin == p.origin; });
		if (bill == bills.end()) bill = bills.insert(bills.end(), Delivery{this->tick, p.origin, train.at_station, 0, static_cast<uint32_t>(std::lround(metres))});
		const Money income = DeliveryIncome(p.tonnes, metres, p.periods);
		bill->tonnes += p.tonnes;
		bill->periods = std::max(bill->periods, p.periods);
		bill->income += income;
		sum += income;
	}
	if (company.delivered == 0) this->AddNews(NewsType::FirstDelivery, train.owner, station->second.name, sum);
	for (const Delivery &d : bills) {
		company.delivered += d.tonnes;
		company.deliveries.push_back(d);
		if (company.deliveries.size() > MAX_DELIVERIES) company.deliveries.erase(company.deliveries.begin());
	}
	this->Book(train.owner, LedgerKind::CargoIncome, sum);
	train.income += sum;
	train.trips++;
}

/** Add cargo, together with cargo that has the same origin and age. */
static void AddPacket(std::vector<CargoPacket> &list, const CargoPacket &packet)
{
	for (CargoPacket &p : list) {
		if (p.origin != packet.origin || p.periods != packet.periods) continue;
		p.tonnes += packet.tonnes;
		return;
	}
	list.push_back(packet);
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
		auto mill = std::find_if(this->industries.begin(), this->industries.end(), [&](const Industry &i) { return i.kind == IndustryKind::Mill && Serves(*this, station, i); });
		/* Cargo that was loaded here stays on the train. */
		auto is_for_here = [id](const CargoPacket &p) { return p.origin != id; };
		auto wagon = std::find_if(train.vehicles.begin(), train.vehicles.end(), [&](const Vehicle &v) { return std::any_of(v.cargo.begin(), v.cargo.end(), is_for_here); });
		if (mill != this->industries.end() && wagon != train.vehicles.end()) {
			if (mill->stock >= rules::MILL_CAPACITY) {
				train.status = TrainStatus::WaitingForRoom;
				train.waited++;
				return false;
			}
			train.status = TrainStatus::Unloading;
			if (train.stop_ticks % rules::LOAD_TICKS != 0) return false;
			auto packet = std::find_if(wagon->cargo.begin(), wagon->cargo.end(), is_for_here);
			CargoPacket part = *packet;
			part.tonnes = std::min({part.tonnes, rules::LOAD_AMOUNT, rules::MILL_CAPACITY - mill->stock});
			packet->tonnes -= part.tonnes;
			if (packet->tonnes == 0) wagon->cargo.erase(packet);
			mill->stock += part.tonnes;
			AddPacket(train.unloaded, part);
			return false;
		}
	}
	this->PayDelivery(train);

	if (order.load != OrderLoad::None) {
		auto wagon = std::find_if(train.vehicles.begin(), train.vehicles.end(), [](const Vehicle &v) { return v.Room() > 0; });
		if (wagon != train.vehicles.end()) {
			if (station.waiting > 0) {
				train.status = TrainStatus::Loading;
				if (train.stop_ticks % rules::LOAD_TICKS != 0) return false;
				const uint32_t amount = std::min({station.waiting, wagon->Room(), rules::LOAD_AMOUNT});
				station.waiting -= amount;
				AddPacket(wagon->cargo, {amount, id, station.pos, 0});
				return false;
			}
			if (order.load == OrderLoad::Full) {
				train.status = TrainStatus::WaitingForCargo;
				train.waited++;
				return false;
			}
		}
	}
	return train.stop_ticks >= SHORTEST_STOP;
}

void World::TickTrain(Train &train)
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
	}

	/* Where to? */
	FacilityID target = INVALID_ID;
	std::optional<double> stop;
	TrainStatus problem = TrainStatus::Stopped;
	if (train.to_depot) {
		for (const auto &[id, f] : this->facilities) {
			if (f.kind != FacilityKind::Depot || f.owner != train.owner) continue;
			const std::optional<double> place = StopPosition(train, f);
			if (!place.has_value() || (stop.has_value() && std::abs(*stop - train.position) <= std::abs(*place - train.position))) continue;
			stop = place;
			target = id;
		}
		if (target == INVALID_ID) train.to_depot = false;
	} else if (!has_orders) {
		problem = TrainStatus::NoOrders;
	} else {
		target = train.orders[train.current_order].station;
		stop = StopPosition(train, this->facilities.at(target));
		if (!stop.has_value()) problem = TrainStatus::NoRoute;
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
			train.to_depot = false;
			train.running = false;
			train.status = TrainStatus::Stopped;
		} else {
			this->Arrive(train, target);
		}
		return;
	}
	const double to_end = train.direction > 0 ? train.RouteLength() - train.position : train.position - train.Length();
	DriveTrain(*this, train, std::max(0.0, to_end), false);
	if (train.running && problem != TrainStatus::Stopped) {
		train.status = problem;
		if (problem == TrainStatus::NoRoute && before != problem) this->AddNews(NewsType::NoRoute, train.owner, this->facilities.at(target).name);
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
	for (auto &[id, t] : this->trains) this->TickTrain(t);
	this->TickMonth();
}

} // namespace rf
