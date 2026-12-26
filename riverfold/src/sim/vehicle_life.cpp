/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */


/** @file vehicle_life.cpp New models, breakdowns, servicing, and the renewal of old vehicles. */

#include "vehicle_life.h"
#include "world.h"

#include <algorithm>

namespace rf {

static constexpr double EMERGENCY_BRAKING = 2.5;  ///< m/s2 of a train that breaks down.
static constexpr double SERVICE_DETOUR = 1000;    ///< Metres that a train goes back for a service. It goes further when the service is late.
static constexpr size_t MAX_VEHICLE_NAME = 40;

static size_t Number(VehicleKind kind) { return static_cast<size_t>(kind); }
static CompanyMask Bit(CompanyID company) { return static_cast<CompanyMask>(1 << (company - 1)); }

/* ---- The life of one vehicle. ---- */

/** Adapted from _breakdown_chance in OpenTTD's src/vehicle.cpp: the strain at which a vehicle breaks down, for 64 steps of reliability. */
static constexpr std::array<uint8_t, 64> BREAKING_STRAIN = {
	3, 3, 3, 3, 3, 3, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7,
	8, 8, 9, 9, 10, 10, 11, 11, 12, 13, 13, 13, 13, 14, 15, 16,
	17, 19, 21, 25, 28, 31, 34, 37, 40, 44, 48, 52, 56, 60, 64, 68,
	72, 80, 90, 100, 110, 120, 130, 140, 150, 170, 190, 210, 230, 250, 250, 250,
};

VehicleLife MakeLife(VehicleKind kind, const VehicleModel &model, uint64_t tick, int64_t price)
{
	const VehicleSpec &spec = GetVehicleSpec(kind);
	VehicleLife life;
	life.built = tick;
	life.value = price;
	life.old_at = spec.lifespan * DAYS_A_YEAR;
	if (spec.IsEngine()) {
		life.reliability = model.reliability;
		life.decay = 80;
	}
	return life;
}

int32_t AgeVehicle(VehicleLife &life, bool engine)
{
	life.age++;
	if (life.age % 8 == 0) life.value -= life.value / 256;
	const int32_t past = static_cast<int32_t>(life.age) - static_cast<int32_t>(life.old_at);
	if (engine && past >= 0 && past <= 4 * DAYS_A_YEAR && past % DAYS_A_YEAR == 0) life.decay = static_cast<uint16_t>(life.decay * 2);
	return past;
}

void WearDown(VehicleLife &life, const VehicleModel &model)
{
	life.reliability = static_cast<uint16_t>(std::clamp<int>(life.reliability - life.decay, 0, model.reliability));
}

bool BreaksDown(VehicleLife &life, BreakdownLevel level, uint32_t dice, bool ship)
{
	constexpr int HELP = 0x6666; // Added to the reliability with fewer breakdowns, and for ships.
	const int strain = life.strain + 1 + ((dice & 0xFFFF) < 0x10000 / 25 ? 25 : 0);
	life.strain = static_cast<uint8_t>(std::min(strain, 255));
	const int reliability = std::min(life.reliability + (level == BreakdownLevel::Reduced ? HELP : 0) + (ship ? HELP : 0), 0xFFFF);
	if (BREAKING_STRAIN[static_cast<size_t>(reliability >> 10)] > life.strain) return false;
	life.strain = 0;
	return true;
}

void ServiceVehicle(VehicleLife &life, const VehicleModel &model, BreakdownLevel level)
{
	life.reliability = model.reliability;
	life.strain = level == BreakdownLevel::Reduced ? 0 : life.strain / 4;
}

/* ---- Models. ---- */

void World::StartModels()
{
	this->models.clear();
	const int32_t month = static_cast<int32_t>(this->tick / calendar::MONTH);
	for (size_t i = 0; i < VEHICLE_KINDS; i++) this->models.push_back(MakeModel(static_cast<VehicleKind>(i), this->seed, this->settings.start_year, month, this->settings.never_expire, this->land->GetClimate()));
}

std::string World::ModelName(VehicleKind kind) const
{
	const std::string &name = this->Model(kind).name;
	return name.empty() ? GetVehicleSpec(kind).name : name;
}

bool World::CanBuyModel(VehicleKind kind, CompanyID company) const
{
	if (kind >= VehicleKind::End || !GetVehicleSpec(kind).IsSoldIn(this->land->GetClimate())) return false;
	const VehicleModel &m = this->Model(kind);
	return m.stage == ModelStage::ForSale || (m.stage == ModelStage::Preview && (m.preview_for & Bit(company)) != 0);
}

bool World::FitsTrack(VehicleKind kind, FacilityID depot) const
{
	return !GetVehicleSpec(kind).IsElectric() || !this->settings.overhead_wires || this->sections.at(this->facilities.at(depot).section).HasWires();
}

/** Has a company any vehicle of this kind? */
static bool Uses(const World &world, CompanyID company, VehicleKind kind)
{
	const std::vector<std::pair<TrainID, const Carrier *>> carriers = world.Carriers();
	return std::any_of(carriers.begin(), carriers.end(), [company, kind](const auto &item) {
		const Carrier &t = *item.second;
		return t.owner == company && std::any_of(t.vehicles.begin(), t.vehicles.end(), [kind](const Vehicle &v) { return v.kind == kind; });
	});
}

/** The best company that has not had the offer yet, or 0. */
CompanyID World::FindPreviewCompany(const VehicleModel &model) const
{
	const std::vector<std::pair<TrainID, const Carrier *>> carriers = this->Carriers();
	CompanyID best = 0;
	int64_t best_performance = -1;
	for (size_t i = 0; i < this->companies.size(); i++) {
		const CompanyID id = static_cast<CompanyID>(i + 1);
		const Company &c = this->companies[i];
		const int64_t performance = c.quarters.empty() ? 0 : c.quarters[0].performance;
		if (c.gone || c.preview_pause != 0 || (model.asked & Bit(id)) != 0 || performance <= best_performance) continue;
		const bool has_trains = std::any_of(carriers.begin(), carriers.end(), [id](const auto &item) { return item.second->owner == id && item.second->Capacity() > 0; });
		if (!has_trains) continue;
		best = id;
		best_performance = performance;
	}
	return best;
}

void World::AddModelNews(NewsType type, VehicleKind kind, CompanyID company)
{
	NewsItem item{this->tick, type, company, this->ModelName(kind)};
	item.value = static_cast<int32_t>(kind);
	this->AddNews(std::move(item));
}

/** Offer new models to one company after another. */
void World::TickModelsDay()
{
	for (size_t i = 0; i < this->models.size(); i++) {
		VehicleModel &m = this->models[i];
		if (m.stage != ModelStage::Preview) continue;
		if (m.offered_to != 0) {
			if (--m.offer_days == 0) m.offered_to = 0;
			continue;
		}
		m.offered_to = this->FindPreviewCompany(m);
		if (m.offered_to == 0) continue;
		m.asked |= Bit(m.offered_to);
		m.offer_days = rules::PREVIEW_DAYS;
		this->AddModelNews(NewsType::PreviewOffered, static_cast<VehicleKind>(i), m.offered_to);
	}
}

/** Adapted from CalendarEnginesMonthlyLoop() in OpenTTD's src/engine.cpp. */
void World::TickModelsMonth()
{
	if (this->Today().year >= rules::LAST_MODEL_YEAR) return;
	const int32_t month = static_cast<int32_t>(this->tick / calendar::MONTH);
	for (size_t i = 0; i < this->models.size(); i++) {
		VehicleModel &m = this->models[i];
		const VehicleKind kind = static_cast<VehicleKind>(i);
		const VehicleSpec &spec = GetVehicleSpec(kind);
		if (m.stage == ModelStage::ForSale) {
			m.age++;
			m.Update(this->settings.never_expire || spec.sold_for == 0);
			continue;
		}
		if (m.stage == ModelStage::Retired || !spec.IsSoldIn(this->land->GetClimate())) continue;
		if (month >= m.appears + rules::PREVIEW_MONTHS) {
			if (m.stage == ModelStage::Preview) {
				for (size_t c = 0; c < this->companies.size(); c++) {
					const CompanyID id = static_cast<CompanyID>(c + 1);
					if ((m.preview_for & Bit(id)) != 0 && !Uses(*this, id, kind)) this->companies[c].preview_pause = rules::PREVIEW_PAUSE;
				}
			}
			m.stage = ModelStage::ForSale;
			m.offered_to = m.offer_days = 0;
			m.preview_for = 0;
			if (spec.IsEngine()) this->AddModelNews(NewsType::NewModel, kind, 0);
		} else if (m.stage == ModelStage::Unknown && month >= m.appears && spec.IsEngine()) {
			m.stage = ModelStage::Preview;
			m.asked = 0;
		}
	}
}

CommandResult World::Run(const AcceptPreview &command, CompanyID company)
{
	if (command.kind >= VehicleKind::End || this->Model(command.kind).stage != ModelStage::Preview || this->Model(command.kind).offered_to != company) return {"This offer has ended."};
	VehicleModel &m = this->models[Number(command.kind)];
	m.offered_to = m.offer_days = 0;
	m.asked = 0xFFFF;
	m.preview_for |= Bit(company);
	return {};
}

CommandResult World::Run(const HideModel &command, CompanyID company)
{
	if (!this->CanBuyModel(command.kind, company)) return {"This model is not for sale."};
	VehicleModel &m = this->models[Number(command.kind)];
	m.hidden = static_cast<CompanyMask>(command.hidden ? m.hidden | Bit(company) : m.hidden & ~Bit(company));
	return {};
}

CommandResult World::Run(const RenameModel &command, CompanyID)
{
	if (command.kind >= VehicleKind::End) return {"There is no such model."};
	if (command.name.size() > MAX_VEHICLE_NAME) return {"This name is too long."};
	for (size_t i = 0; i < VEHICLE_KINDS && !command.name.empty(); i++) {
		if (i != Number(command.kind) && this->ModelName(static_cast<VehicleKind>(i)) == command.name) return {"Another model has this name."};
	}
	this->models[Number(command.kind)].name = command.name;
	return {};
}

/* ---- Buying and selling. ---- */

Vehicle World::MakeVehicle(VehicleKind kind) const
{
	Vehicle v(kind);
	v.life = MakeLife(kind, this->Model(kind), this->tick, this->ModelPrice(kind));
	return v;
}

void Carrier::UpdateValue()
{
	this->value = 0;
	for (const Vehicle &v : this->vehicles) this->value += v.life.value;
}

double Carrier::TopSpeed() const
{
	double speed = 1000;
	for (const Vehicle &v : this->vehicles) {
		if (const double own = GetVehicleSpec(v.kind).top_speed; own > 0) speed = std::min(speed, own);
	}
	return speed;
}

FacilityID World::DepotOf(const Train &train) const { return train.depot; }

/** Give a train in a depot other vehicles, and keep it in the middle of the depot. */
void World::ChangeVehicles(Train &train, FacilityID depot, std::vector<Vehicle> vehicles)
{
	train.vehicles = std::move(vehicles);
	const Facility &f = this->facilities.at(depot);
	train.position = train.limit = (f.from + f.to + train.Length()) / 2;
	train.UpdateValue();
}

static double LengthOf(const std::vector<Vehicle> &vehicles)
{
	double length = 0;
	for (const Vehicle &v : vehicles) length += GetVehicleSpec(v.kind).length;
	return length;
}

static bool IsEngine(const Vehicle &v) { return GetVehicleSpec(v.kind).IsEngine(); }

/** Drop the cargo of a vehicle that leaves the game. */
void World::WasteCargo(const Vehicle &vehicle)
{
	for (const CargoPacket &p : vehicle.cargo) this->wasted[p.cargo] += p.amount;
}

CommandResult World::Run(const BuyVehicles &command, CompanyID company)
{
	Train *t = this->OwnTrain(command.train, company);
	if (t == nullptr || t->test) return {"There is no train."};
	const FacilityID depot = this->DepotOf(*t);
	if (depot == INVALID_ID) return {"Vehicles can only be added in a depot."};
	if (!this->CanBuyModel(command.kind, company)) return {"This model is not for sale."};
	if (ClassOf(command.kind) != VehicleClass::Train) return {"Only locomotives and wagons can run on rails."};
	if (!this->FitsTrack(command.kind, depot)) return {"This locomotive needs overhead wires over the track of the depot."};
	if (command.count < 1 || command.count > 100) return {"Choose how many to buy."};
	std::vector<Vehicle> vehicles = t->vehicles;
	const Vehicle bought = this->MakeVehicle(command.kind);
	/* Locomotives stay together at the front. */
	auto place = IsEngine(bought) ? std::find_if_not(vehicles.begin(), vehicles.end(), IsEngine) : vehicles.end();
	vehicles.insert(place, command.count, bought);
	if (LengthOf(vehicles) > rules::FACILITY_LENGTH) return {"The train would not fit along a platform."};
	const Money price = bought.life.value * command.count;
	if (!this->CanPay(company, price)) return {"There is not enough money for this."};
	this->Book(company, LedgerKind::Vehicles, -price);
	this->ChangeVehicles(*t, depot, std::move(vehicles));
	return {{}, price, command.train};
}

CommandResult World::Run(const SellVehicle &command, CompanyID company)
{
	Train *t = this->OwnTrain(command.train, company);
	if (t == nullptr || t->test) return {"There is no train."};
	const FacilityID depot = this->DepotOf(*t);
	if (depot == INVALID_ID) return {"Vehicles can only be sold in a depot."};
	if (command.index >= t->vehicles.size()) return {"There is no such vehicle."};
	std::vector<Vehicle> vehicles = t->vehicles;
	const Vehicle sold = vehicles[command.index];
	vehicles.erase(vehicles.begin() + command.index);
	if (vehicles.empty() || !IsEngine(vehicles[0])) return {"A train needs a locomotive. Sell the whole train instead."};
	this->WasteCargo(sold);
	this->Book(company, LedgerKind::Vehicles, sold.life.value);
	this->ChangeVehicles(*t, depot, std::move(vehicles));
	return {{}, -sold.life.value};
}

CommandResult World::Run(const MoveVehicle &command, CompanyID company)
{
	Train *t = this->OwnTrain(command.train, company);
	if (t == nullptr || t->test) return {"There is no train."};
	const FacilityID depot = this->DepotOf(*t);
	if (depot == INVALID_ID) return {"Vehicles can only be moved in a depot."};
	if (command.from >= t->vehicles.size() || command.to >= t->vehicles.size()) return {"There is no such vehicle."};
	std::vector<Vehicle> vehicles = t->vehicles;
	const Vehicle moved = vehicles[command.from];
	vehicles.erase(vehicles.begin() + command.from);
	vehicles.insert(vehicles.begin() + command.to, moved);
	if (!IsEngine(vehicles[0])) return {"A train needs a locomotive in front."};
	this->ChangeVehicles(*t, depot, std::move(vehicles));
	return {};
}

Money World::RefitPrice(VehicleKind kind) const
{
	return this->mode == GameMode::Creative ? 0 : this->ConstructionPrice(IsShip(kind) ? rules::SHIP_REFIT_PRICE : rules::TRAIN_REFIT_PRICE);
}

/** Adapted from RefitVehicle() in OpenTTD's src/vehicle_cmd.cpp. */
CommandResult World::Refit(Carrier &carrier, CargoType cargo, uint32_t index)
{
	Money price = 0;
	bool any = false;
	auto can = [&](const Vehicle &v, size_t i) { return (index == INVALID_ID || index == i) && CanRefit(v.kind, cargo, this->land->GetClimate()); };
	for (size_t i = 0; i < carrier.vehicles.size(); i++) {
		const Vehicle &v = carrier.vehicles[i];
		if (!can(v, i)) continue;
		any = true;
		if (v.cargo_type != cargo) price += this->RefitPrice(v.kind);
	}
	if (!any) return {"Nothing here can be refitted for this cargo."};
	if (!this->CanPay(carrier.owner, price)) return {"There is not enough money for this."};
	for (size_t i = 0; i < carrier.vehicles.size(); i++) {
		Vehicle &v = carrier.vehicles[i];
		if (!can(v, i) || v.cargo_type == cargo) continue;
		this->WasteCargo(v);
		v.cargo.clear();
		v.cargo_type = cargo;
	}
	this->Book(carrier.owner, LedgerKind::RunningCosts, -price);
	return {{}, price};
}

CommandResult World::Run(const RefitVehicles &command, CompanyID company)
{
	Carrier *t = this->OwnCarrier(command.train, company);
	if (t == nullptr || t->test) return {"There is no such vehicle."};
	const Train *train = this->OwnTrain(command.train, company);
	auto ship = this->ships.find(command.train);
	const bool in_depot = train != nullptr ? this->DepotOf(*train) != INVALID_ID : ship != this->ships.end() && ship->second.InDepot();
	if (!in_depot || t->running) return {"The vehicle must stand still in a depot."};
	if (command.cargo >= CargoType::End || (command.index != INVALID_ID && command.index >= t->vehicles.size())) return {"There is no such vehicle."};
	return this->Refit(*t, command.cargo, command.index);
}

CommandResult World::Run(const RenameTrain &command, CompanyID company)
{
	Carrier *t = this->OwnCarrier(command.train, company);
	if (t == nullptr) return {"There is no such vehicle."};
	if (command.name.empty() || command.name.size() > MAX_VEHICLE_NAME) return {"Choose a name of 1 to 40 characters."};
	for (const auto &[id, other] : this->Carriers()) {
		if (id != command.train && other->owner == company && other->name == command.name) return {"Another vehicle has this name."};
	}
	t->name = command.name;
	return {};
}

/* ---- Breakdowns and servicing. ---- */

/** Wear and breakdowns of a day. */
void World::CheckBreakdown(Carrier &train)
{
	const BreakdownLevel level = this->settings.breakdowns;
	if (level == BreakdownLevel::None) return;
	if (level == BreakdownLevel::Reduced && train.at_station != INVALID_ID) return;
	for (Vehicle &v : train.vehicles) {
		if (!IsEngine(v)) continue;
		WearDown(v.life, this->Model(v.kind));
		if (train.life.breaks_in != 0 || train.life.broken_for != 0 || !train.running || train.speed < 2) continue;
		const uint32_t dice = this->Random();
		if (BreaksDown(v.life, level, dice, IsShip(v.kind))) train.life.breaks_in = BreaksIn(dice);
	}
}

/** Count down to a breakdown. @return True while the vehicle is broken. */
bool World::IsBroken(Carrier &carrier)
{
	TrainLife &life = carrier.life;
	if (life.breaks_in > 0 && carrier.at_station == INVALID_ID && carrier.running && --life.breaks_in == 0) {
		life.broken_for = BrokenFor(this->Random());
		life.breakdowns++;
	}
	return life.broken_for > 0;
}

/**
 * Let a train break down, and stand still until it is repaired.
 * @return True while it is broken.
 */
bool World::TickBreakdown(Train &train)
{
	TrainLife &life = train.life;
	if (!this->IsBroken(train)) return false;
	if (train.speed > 0) {
		train.speed = std::max(0.0, train.speed - EMERGENCY_BRAKING / TICKS_PER_SECOND);
		train.position += train.direction * train.speed / TICKS_PER_SECOND;
		train.status = TrainStatus::Braking;
	} else {
		life.broken_for--;
		train.status = TrainStatus::Stopped;
	}
	return life.broken_for > 0;
}

/** Everything in a depot gets a service, like VehicleServiceInDepot() in OpenTTD. */
void World::ServiceTrain(Carrier &train)
{
	train.life.serviced = this->tick;
	train.life.breaks_in = train.life.broken_for = train.life.breakdowns = 0;
	for (Vehicle &v : train.vehicles) {
		if (IsEngine(v)) ServiceVehicle(v.life, this->Model(v.kind), this->settings.breakdowns);
	}
}

bool World::NeedsService(const Carrier &train) const
{
	if (train.test || !train.running) return false;
	if (train.life.service_percent != 0) {
		/* As in Vehicle::NeedsServicing(), compared with a vehicle that comes from a service. */
		const Vehicle &front = train.vehicles[0];
		if (front.life.reliability >= this->Model(front.kind).reliability * (100u - train.life.service_percent) / 100) return false;
	} else if (train.life.service_days == 0 || this->tick - train.life.serviced < uint64_t{train.life.service_days} * calendar::DAY) {
		return false;
	}
	if (this->settings.breakdowns != BreakdownLevel::None || this->settings.service_without_breakdowns) return true;
	/* Without breakdowns, only to renew something. */
	return std::any_of(train.vehicles.begin(), train.vehicles.end(), [&](const Vehicle &v) {
		const VehicleKind kind = this->ReplacementFor(train, v);
		return kind != VehicleKind::End && this->CanBuyModel(kind, train.owner);
	});
}

/** How many services could it have had since the last one? The longer ago, the longer the way to a depot may be. */
double World::ServicesMissed(const Carrier &train) const
{
	const uint32_t days = train.life.service_percent != 0 || train.life.service_days == 0 ? TrainLife{}.service_days : train.life.service_days;
	return std::max(1.0, std::floor(static_cast<double>(this->tick - train.life.serviced) / (days * calendar::DAY)));
}

/** Send a train to a depot, when it needs a service and there is one on its way or near it. */
void World::PlanService(TrainID train_id, Train &train, bool only_ahead)
{
	/* Whoever gives a depot order wants to decide about it. */
	if (train.to_depot || !train.HasGoals() || train.HasDepotOrder() || !this->NeedsService(train)) return;
	auto next = this->facilities.find(train.orders[train.current_order].station);
	if (next == this->facilities.end()) return;
	std::optional<double> goal;
	for (FacilityID platform : this->PlatformsFor(next->first, train)) {
		const std::optional<double> way = this->WayTo(train_id, platform);
		if (way.has_value() && (!goal.has_value() || *way < *goal)) goal = way;
	}
	if (!goal.has_value()) return;
	const double late = this->ServicesMissed(train);
	for (const auto &[id, f] : this->facilities) {
		if (f.kind != FacilityKind::Depot || f.owner != train.owner) continue;
		const std::optional<double> way = this->WayTo(train_id, id);
		if (!way.has_value() || (only_ahead && !this->CanGoOn(train_id, train, {id}))) continue;
		const double detour = *way + Distance(f.pos, next->second.pos) - *goal;
		if (detour > 2 * SERVICE_DETOUR * late) continue;
		train.to_depot = train.life.to_service = true;
		return;
	}
}

/** A train has reached a depot. */
void World::EnterDepot(TrainID id, Train &train, FacilityID depot)
{
	this->PutInDepot(train, depot);
	train.to_depot = false;
	this->RenewTrain(id, train);
	this->ServiceTrain(train);
	if (train.life.to_service) {
		train.life.to_service = false;
		return;
	}
	train.running = false;
	this->AddTrainNews(NewsType::TrainInDepot, id, train);
}

void World::AddTrainNews(NewsType type, TrainID id, const Carrier &train, int32_t value)
{
	NewsItem item{this->tick, type, train.owner, train.name};
	item.link = this->LinkTo(id);
	item.value = value;
	this->AddNews(std::move(item));
}

/** Adapted from AgeVehicle() and Train::OnNewEconomyDay() in OpenTTD. */
void World::TickVehiclesDay()
{
	for (const auto &[id, carrier] : this->Carriers()) {
		Carrier &t = *carrier;
		this->CheckBreakdown(t);
		if (t.vehicles[0].life.age % 20 == 19) this->ReviewOrders(id, t);
		for (size_t i = 0; i < t.vehicles.size(); i++) {
			Vehicle &v = t.vehicles[i];
			const int32_t past = AgeVehicle(v.life, IsEngine(v));
			if (i != 0 || !t.running || past < -DAYS_A_YEAR || past % DAYS_A_YEAR != 0) continue;
			/* Nobody needs to know when the vehicle is renewed anyway. */
			if ((this->Owner(t.owner).renew.active && this->CanBuyModel(v.kind, t.owner)) || this->FindRule(t, v.kind) != nullptr) continue;
			this->AddTrainNews(NewsType::TrainOld, id, t, past < 0 ? 0 : past == 0 ? 1 : 2);
		}
		t.UpdateValue();
	}
	for (auto &[id, t] : this->trains) {
		if (!t.test && t.at_station == INVALID_ID && t.depot == INVALID_ID) this->PlanService(id, t, true);
	}
}

CommandResult World::Run(const SetServiceDays &command, CompanyID company)
{
	Carrier *t = this->OwnCarrier(command.train, company);
	if (t == nullptr) return {"There is no such vehicle."};
	if (command.own && command.percent && !IsServicePercent(command.days)) return {"Choose 5 to 90 per cent."};
	if (command.own && !command.percent && !IsServiceTime(command.days)) return {"Choose 5 to 800 days, or 0 for never."};
	const Company &c = this->Owner(company);
	t->life.own_service_days = command.own;
	if (!command.own) {
		const VehicleClass type = ClassOf(t->vehicles[0].kind);
		t->life.service_days = c.ServiceDays(type);
		t->life.service_percent = c.ServicePercent(type);
	} else if (command.percent) {
		t->life.service_percent = static_cast<uint8_t>(command.days);
	} else {
		t->life.service_days = command.days;
		t->life.service_percent = 0;
	}
	return {};
}

/* ---- Renewing and replacing. ---- */

const ReplaceRule *World::FindRule(const Carrier &train, VehicleKind kind) const
{
	const std::vector<ReplaceRule> &rules = this->GetCompany(train.owner).replacements;
	/* A rule for the group comes first, and then one for all trains, as in GetEngineReplacement() of OpenTTD. */
	for (uint32_t group : {train.group, 0u}) {
		if (group == 0 && train.group != 0 && this->groups.at(train.group).protect) break;
		const auto rule = std::find_if(rules.begin(), rules.end(), [kind, group](const ReplaceRule &r) { return r.from == kind && r.group == group; });
		if (rule != rules.end()) return &*rule;
	}
	return nullptr;
}

/** Adapted from GetNewEngineType() in OpenTTD's src/autoreplace_cmd.cpp. @return VehicleKind::End when it can stay. */
VehicleKind World::ReplacementFor(const Carrier &train, const Vehicle &vehicle) const
{
	const RenewSettings &renew = this->GetCompany(train.owner).renew;
	const bool old = IsEngine(vehicle) && static_cast<int>(vehicle.life.age) - static_cast<int>(vehicle.life.old_at) >= renew.months * 30;
	const ReplaceRule *rule = this->FindRule(train, vehicle.kind);
	if (rule != nullptr && (!rule->when_old || old) && this->CanBuyModel(rule->to, train.owner)) return rule->to;
	return old && renew.active ? vehicle.kind : VehicleKind::End;
}

/** Buy new vehicles for old ones. Either everything is replaced, or nothing, as in ReplaceChain() of OpenTTD. */
void World::RenewTrain(TrainID id, Train &train)
{
	const FacilityID depot = this->DepotOf(train);
	if (depot == INVALID_ID) return;
	const Company &company = this->Owner(train.owner);
	std::vector<Vehicle> vehicles;
	Money price = 0;
	bool any = false;
	for (const Vehicle &v : train.vehicles) {
		const VehicleKind kind = this->ReplacementFor(train, v);
		if (kind == VehicleKind::End) {
			vehicles.push_back(v);
			continue;
		}
		if (!this->CanBuyModel(kind, train.owner)) return this->AddTrainNews(NewsType::RenewalFailed, id, train, 0);
		if (!this->FitsTrack(kind, depot)) return this->AddTrainNews(NewsType::RenewalFailed, id, train, 3);
		Vehicle fresh = this->MakeVehicle(kind);
		price += fresh.life.value - v.life.value;
		if (fresh.cargo_type != v.cargo_type && v.Capacity() > 0 && CanRefit(kind, v.cargo_type, this->land->GetClimate())) {
			fresh.cargo_type = v.cargo_type;
			price += this->RefitPrice(kind);
		}
		/* The cargo comes along as far as it fits. */
		if (fresh.cargo_type == v.cargo_type) {
			std::vector<CargoPacket> cargo = v.cargo;
			MovePackets(cargo, fresh.cargo, std::min(v.Amount(), fresh.Capacity()));
		}
		vehicles.push_back(std::move(fresh));
		any = true;
	}
	if (!any) return;

	const double before = train.Length();
	if (company.renew.keep_length) {
		/* Wagons go from behind the locomotives, as in OpenTTD. */
		while (LengthOf(vehicles) > before) {
			const auto wagon = std::find_if_not(vehicles.begin(), vehicles.end(), IsEngine);
			if (wagon == vehicles.end()) return this->AddTrainNews(NewsType::RenewalFailed, id, train, 1);
			/* A new wagon is not bought after all, and an old one is sold. */
			price -= wagon->life.value;
			vehicles.erase(wagon);
		}
	}
	if (LengthOf(vehicles) > rules::FACILITY_LENGTH) return this->AddTrainNews(NewsType::RenewalFailed, id, train, 1);
	if (this->mode == GameMode::Company && company.money - price < company.renew.money) return this->AddTrainNews(NewsType::RenewalFailed, id, train, 2);

	/* What did not fit is lost. */
	for (const Vehicle &v : train.vehicles) this->WasteCargo(v);
	for (const Vehicle &v : vehicles) {
		for (const CargoPacket &p : v.cargo) this->wasted[p.cargo] -= p.amount;
	}
	this->Book(train.owner, LedgerKind::Vehicles, -price);
	this->ChangeVehicles(train, depot, std::move(vehicles));
}

CommandResult World::Run(const ReplaceModel &command, CompanyID company)
{
	if (command.rule.from >= VehicleKind::End || command.rule.to >= VehicleKind::End) return {"There is no such model."};
	if (command.rule.group != 0 && this->OwnGroup(command.rule.group, company) == nullptr) return {"There is no such group."};
	std::vector<ReplaceRule> &rules = this->Owner(company).replacements;
	std::erase_if(rules, [&command](const ReplaceRule &r) { return r.from == command.rule.from && r.group == command.rule.group; });
	/* The same model in both places only ends the rule. */
	if (command.rule.from == command.rule.to) return {};
	if (ClassOf(command.rule.from) != ClassOf(command.rule.to)) return {"Trains, road vehicles and ships cannot take each other's place."};
	const VehicleSpec &from = GetVehicleSpec(command.rule.from), &to = GetVehicleSpec(command.rule.to);
	if (from.tram != to.tram) return {"Only a tram can take the place of a tram."};
	if (from.IsEngine() != to.IsEngine()) return {"A locomotive cannot take the place of a wagon."};
	if (from.capacity > 0 && (to.capacity == 0 || (from.cargo != to.cargo && !CanRefit(command.rule.to, from.cargo, this->land->GetClimate())))) return {"The new model does not carry the same cargo."};
	if (!this->CanBuyModel(command.rule.to, company)) return {"This model is not for sale."};
	rules.push_back(command.rule);
	return {};
}

CommandResult World::Run(const SetRenewal &command, CompanyID company)
{
	const RenewSettings &s = command.settings;
	if (s.months < -12 || s.months > 12) return {"Choose up to 12 months before or after."};
	if (s.money < 0 || s.money > 24000000) return {"Choose an amount up to " + MoneyText(24000000) + "."};
	this->Owner(company).renew = s;
	return {};
}

} // namespace rf
