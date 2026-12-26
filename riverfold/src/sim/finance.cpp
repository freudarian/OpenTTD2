/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */


/**
 * @file finance.cpp Money: loans, results, performance and value of the companies, and the economy as a whole.
 * Adapted from OpenTTD's src/economy.cpp, src/company_cmd.cpp and src/misc_cmd.cpp. Amounts of money are 12 times those of OpenTTD, as all prices here.
 */

#include "finance.h"
#include "world.h"

#include <utility>

namespace rf {

static constexpr uint32_t HEADQUARTERS_TICKS = 138; ///< The time in which OpenTTD visits each tile once.
static constexpr uint8_t COLOURS = 16;

void World::Book(CompanyID company, LedgerKind kind, Money amount)
{
	/* Nothing has a price in Creative mode, but income is still shown. */
	if (this->mode == GameMode::Creative && kind != LedgerKind::CargoIncome) return;
	Company &c = this->Owner(company);
	c.money += amount;
	c.totals[static_cast<size_t>(kind)] += amount;
	c.years[0][static_cast<size_t>(kind)] += amount;
	switch (kind) {
		case LedgerKind::CargoIncome: c.quarter.income += amount; break;
		case LedgerKind::RunningCosts:
		case LedgerKind::Maintenance:
		case LedgerKind::LoanInterest: c.quarter.expenses += amount; break;
		default: break; // Investments don't count for the result.
	}
}

/** Size of the headquarters that a performance deserves. */
static uint8_t HeadquartersLevel(uint32_t performance)
{
	uint8_t level = 0;
	for (uint32_t needed : {170u, 350u, 520u, 720u}) level += performance >= needed;
	return level;
}

/* ---- Performance and value. ---- */

const ScoreSpec &GetScoreSpec(ScoreKind kind)
{
	static constexpr Money LEVEL = 12;
	static const ScoreSpec specs[] = {
		{"Vehicles that make a profit", 100, 120},
		{"Stations in use", 100, 80},
		{"Lowest profit of a vehicle", 100, 10000 * LEVEL},
		{"Lowest income of a quarter", 50, 50000 * LEVEL},
		{"Highest income of a quarter", 100, 100000 * LEVEL},
		{"Cargo delivered in a year", 400, 40000},
		{"Kinds of cargo", 50, 8},
		{"Money", 50, 10000000 * LEVEL},
		{"Loan paid back", 50, 250000 * LEVEL},
	};
	static_assert(std::size(specs) == SCORE_KINDS);
	return specs[static_cast<size_t>(kind)];
}

uint32_t Score::Points(ScoreKind kind) const
{
	const ScoreSpec &spec = GetScoreSpec(kind);
	return static_cast<uint32_t>(std::clamp<int64_t>(this->amounts[static_cast<size_t>(kind)], 0, spec.needed) * spec.points / spec.needed);
}

TrainResult World::GetTrainResult(TrainID train) const
{
	auto it = this->train_results.find(train);
	return it == this->train_results.end() ? TrainResult{} : it->second;
}

Money World::ProfitThisYear(TrainID train) const
{
	const Carrier *t = this->GetCarrier(train);
	return t == nullptr ? 0 : t->income - t->costs - this->GetTrainResult(train).at_new_year;
}

Score World::GetScore(CompanyID company) const
{
	constexpr uint64_t RECENT = 20 * scale::CARGO_AGING_TICKS;
	Score score;
	auto amount = [&score](ScoreKind kind) -> int64_t & { return score.amounts[static_cast<size_t>(kind)]; };
	const Company &c = this->GetCompany(company);

	std::optional<Money> lowest;
	for (const auto &[id, carrier] : this->Carriers()) {
		const Carrier &t = *carrier;
		if (t.owner != company) continue;
		const Money profit = this->GetTrainResult(id).last_year;
		if (profit > 0) amount(ScoreKind::Vehicles)++;
		if (this->tick - t.built > uint64_t{rules::PROFIT_YEARS} * calendar::YEAR) lowest = std::min(lowest.value_or(profit), profit);
	}
	amount(ScoreKind::LowestProfit) = std::max<Money>(lowest.value_or(0), 0);
	for (const auto &[id, f] : this->facilities) {
		if (f.owner != company || !f.IsStation()) continue;
		const auto unloaded = this->last_unloaded.find(id);
		const bool used = (unloaded != this->last_unloaded.end() && this->tick - unloaded->second <= RECENT) ||
			std::any_of(f.cargo.begin(), f.cargo.end(), [](const StationCargo &s) { return s.rated && s.since_pickup <= 20; });
		if (used) amount(ScoreKind::Stations)++;
	}
	for (size_t i = 0; i < std::min<size_t>(c.quarters.size(), 12); i++) {
		const Money result = c.quarters[i].income + c.quarters[i].expenses;
		amount(ScoreKind::LowestIncome) = i == 0 ? result : std::min(amount(ScoreKind::LowestIncome), result);
		amount(ScoreKind::HighestIncome) = i == 0 ? result : std::max(amount(ScoreKind::HighestIncome), result);
	}
	amount(ScoreKind::LowestIncome) = std::max<Money>(amount(ScoreKind::LowestIncome), 0);
	for (size_t i = 0; i < std::min<size_t>(c.quarters.size(), 4); i++) amount(ScoreKind::Delivered) += c.quarters[i].delivered.Total();
	if (!c.quarters.empty()) {
		const auto &last = c.quarters[0].delivered.amounts;
		amount(ScoreKind::Cargo) = std::count_if(last.begin(), last.end(), [](uint32_t a) { return a > 0; });
	}
	amount(ScoreKind::Money) = std::max<Money>(c.money, 0);
	amount(ScoreKind::Loan) = GetScoreSpec(ScoreKind::Loan).needed - c.loan;
	for (size_t i = 0; i < SCORE_KINDS; i++) score.total += score.Points(static_cast<ScoreKind>(i));
	return score;
}

/** Value of everything that a company has, without its money. */
static Money AssetValue(const World &world, CompanyID company)
{
	Money value = 0;
	for (const auto &[id, f] : world.Facilities()) {
		if (f.owner == company && f.IsStation()) value += world.Inflated(rules::STATION_VALUE);
	}
	for (const auto &[id, t] : world.Carriers()) {
		if (t->owner == company) value += t->value * 3 / 2;
	}
	return value;
}

Money World::CompanyValue(CompanyID company, bool with_loan) const
{
	const Company &c = this->GetCompany(company);
	return std::max<Money>(AssetValue(*this, company) + c.money - (with_loan ? c.loan : 0), 1);
}

Money World::TakeoverPrice(CompanyID company) const
{
	const Company &c = this->GetCompany(company);
	Money value = AssetValue(*this, company) + c.loan + std::max<Money>(-c.money, 0);
	/* And the profit of two years. */
	for (size_t i = 0; i < std::min<size_t>(c.quarters.size(), 4); i++) value += std::max<Money>(c.quarters[i].income + c.quarters[i].expenses, 0) * 2;
	return std::max<Money>(value, 1);
}

uint32_t World::CountCompanies(bool only_players) const
{
	return static_cast<uint32_t>(std::count_if(this->companies.begin(), this->companies.end(), [only_players](const Company &c) { return !c.gone && !(only_players && c.computer); }));
}

/* ---- Every day, month, quarter and year. ---- */

void World::AddCompanyNews(NewsType type, CompanyID company, std::string place, Money amount, CompanyID other)
{
	NewsItem item{this->tick, type, company, std::move(place), amount};
	item.other = other;
	/* A company that is gone has nothing to show. */
	if (type != NewsType::CompanyBankrupt) item.link = {NewsLinkKind::Company, company, {}};
	this->AddNews(std::move(item));
}

void World::TickFinanceDay()
{
	for (CompanyID id = 1; id <= this->companies.size(); id++) {
		if (this->HasCompany(id) && this->Owner(id).sale_value > 0) this->OfferCompany(id);
	}
	this->TickAcceptance();
}

/** Adapted from RailMaintenanceCost(), RoadMaintenanceCost() and StationMaintenanceCost() in OpenTTD. The price of a piece rises with the root of their number. */
NetworkCosts World::GetNetworkCosts(CompanyID company) const
{
	constexpr double PIECE = scale::METRES_PER_TILE;
	constexpr double RAIL = 10.0 * 8 / 2048, SIGNAL = 10.0 * 15 / 256, ROAD = 10.0 * 16 / 4096, WATER = 10.0 * 8 / 2048, STATION = 100.0 / 128;
	constexpr uint32_t STATION_PIECES = 5, STRUCTURE_FACTOR = 4;
	auto pieces = [](double length, const std::vector<StructureSpan> &spans) {
		double metres = length;
		for (const StructureSpan &s : spans) {
			if (s.type != StructureType::Earth) metres += (std::min(s.to, length) - std::min(s.from, length)) * (STRUCTURE_FACTOR - 1);
		}
		return static_cast<uint32_t>(metres / PIECE) + 1;
	};
	auto cost = [this](double price, uint32_t number) {
		uint32_t root = 0;
		while ((root + 1) * (root + 1) <= number) root++;
		return this->RunningPrice(static_cast<Money>(price * number * (1 + root) * scale::PRICE_LEVEL));
	};
	NetworkCosts n;
	uint32_t airport_upkeep = 0;
	for (const auto &[id, s] : this->sections) {
		if (s.owner == company) n.track_pieces += pieces(s.alignment.Length(), s.spans);
	}
	for (const auto &[id, s] : this->signals) n.signals += s.owner == company;
	for (const auto &[id, r] : this->roads.Roads()) {
		if (r.owner == company) n.road_pieces += 2 * (static_cast<uint32_t>(r.Length() / PIECE) + 1);
	}
	for (const auto &[id, f] : this->facilities) {
		if (f.owner == company && f.IsAirport()) {
			airport_upkeep += f.AsAirport().upkeep;
			continue;
		}
		if (f.owner == company && f.kind == FacilityKind::ShipDepot) n.canal_pieces += 2;
		if (f.owner == company && f.kind != FacilityKind::ShipDepot) (f.TakesCargo() ? n.station_pieces : f.IsOnRoad() ? n.road_pieces : n.track_pieces) += f.kind == FacilityKind::Station ? STATION_PIECES : f.kind == FacilityKind::RoadDepot ? 2 : 1;
	}
	for (const auto &[id, c] : this->canals) {
		if (c.owner == company) n.canal_pieces += pieces(c.Length(), c.shape->spans) + 2 * 3 * static_cast<uint32_t>(c.locks.size());
	}
	n.canals = cost(WATER, n.canal_pieces);
	n.tracks = cost(RAIL, n.track_pieces) + cost(SIGNAL, n.signals);
	n.roads = cost(ROAD, n.road_pieces);
	n.stations = cost(STATION, n.station_pieces);
	n.airports = this->RunningPrice(Money{airport_upkeep} * 5000 / 8 * scale::PRICE_LEVEL);
	return n;
}

std::vector<CompanyID> World::Ranking() const
{
	std::vector<CompanyID> order;
	for (CompanyID id = 1; id <= this->companies.size(); id++) {
		if (this->HasCompany(id)) order.push_back(id);
	}
	auto performance = [this](CompanyID id) { return this->GetCompany(id).quarters.empty() ? 0 : this->GetCompany(id).quarters[0].performance; };
	std::stable_sort(order.begin(), order.end(), [&](CompanyID a, CompanyID b) { return performance(a) > performance(b); });
	return order;
}

const char *PerformanceTitle(uint32_t performance)
{
	static const char *const titles[] = {"Shopkeeper", "Entrepreneur", "Industrialist", "Capitalist", "Magnate", "Mogul", "Tycoon of the century"};
	/* The same limits as in OpenTTD, in steps of 64 points. */
	size_t title = 0;
	for (uint32_t limit : {5u, 7u, 9u, 11u, 13u, 15u}) title += performance / 64 >= limit;
	return titles[title];
}

/** The last year is over. The best company gets its place in history, and the game goes on. */
void World::EndGame()
{
	const std::vector<CompanyID> order = this->Ranking();
	if (order.empty()) return;
	const Company &best = this->GetCompany(order[0]);
	NewsItem item{this->tick, NewsType::GameEnds, order[0], best.name};
	item.value = best.quarters.empty() ? 0 : static_cast<int32_t>(best.quarters[0].performance);
	item.link = {NewsLinkKind::Company, order[0], {}};
	this->AddNews(std::move(item));
}

void World::TickFinanceMonth()
{
	const uint64_t months = this->tick / scale::MONTH;
	for (CompanyID id = 1; id <= this->companies.size(); id++) {
		if (this->HasCompany(id)) this->CheckBankruptcy(id);
	}
	if (months % 12 == 0) this->TickYear();
	if (months % 3 == 0) this->TickQuarter();
	if (months % 12 == 0 && this->settings.end_year != 0 && this->Today().year == this->settings.end_year) this->EndGame();

	/* Interest. The months of a year add up to exactly the rate of a year. */
	const Money month = static_cast<Money>((months - 1) % 12);
	for (CompanyID id = 1; id <= this->companies.size(); id++) {
		if (!this->HasCompany(id)) continue;
		const Company &c = this->Owner(id);
		const Money yearly = c.loan * this->settings.interest / 100 + std::max<Money>(-c.money, 0) * this->settings.interest / 100;
		this->Book(id, LedgerKind::LoanInterest, -(yearly * (month + 1) / 12 - yearly * month / 12));
		this->Book(id, LedgerKind::Other, -this->Inflated(rules::COMPANY_FEE));
		if (this->settings.costly_networks) this->Book(id, LedgerKind::Maintenance, -this->GetNetworkCosts(id).Total());
	}
	this->TickRecession();

	const int year = this->Today().year;
	constexpr uint64_t MOST = uint64_t{1} << 40;
	if (this->settings.inflation && year >= 1920 && year < 2090 && this->economy.prices < MOST) {
		/* About a twelfth of the interest. Income rises one per cent less a year, so old lines earn a little less every year. */
		this->economy.prices += this->economy.prices * this->settings.interest * 54 >> 16;
		this->economy.payment += this->economy.payment * (this->settings.interest - 1u) * 54 >> 16;
	}
}

void World::TickRecession()
{
	if (this->settings.recessions) {
		this->economy.months_to_change--;
	} else if (this->IsInRecession()) {
		this->economy.months_to_change = -12;
	} else {
		return;
	}
	if (this->economy.months_to_change == 0) {
		this->economy.months_to_change = -static_cast<int32_t>(this->RandomBelow(4));
		this->AddNews(NewsType::RecessionStarts, 0, {});
	} else if (this->economy.months_to_change <= -12) {
		this->economy.months_to_change = static_cast<int32_t>(this->RandomBelow(256)) + 312;
		this->AddNews(NewsType::RecessionEnds, 0, {});
	}
}

void World::TickQuarter()
{
	for (CompanyID id = 1; id <= this->companies.size(); id++) {
		if (!this->HasCompany(id)) continue;
		Company &c = this->Owner(id);
		c.quarters.insert(c.quarters.begin(), std::exchange(c.quarter, {}));
		if (c.quarters.size() > rules::MAX_QUARTERS) c.quarters.pop_back();
		c.quarters[0].performance = this->GetScore(id).total;
		if (c.preview_pause > 0) c.preview_pause--;
		c.quarters[0].value = this->CompanyValue(id);

		/* A better company gets a bigger headquarters. It never shrinks. */
		if (c.headquarters == INVALID_ID) continue;
		const uint8_t level = HeadquartersLevel(c.quarters[0].performance);
		if (level <= c.headquarters_level) continue;
		c.headquarters_level = level;
		this->buildings[c.headquarters].height = rules::HEADQUARTERS_HEIGHTS[level];
		this->revision++;
	}
}

void World::TickYear()
{
	for (Company &c : this->companies) {
		std::rotate(c.years.rbegin(), c.years.rbegin() + 1, c.years.rend());
		c.years[0] = {};
	}
	for (const auto &[id, carrier] : this->Carriers()) {
		const Carrier &t = *carrier;
		TrainResult &result = this->train_results[id];
		result.last_year = t.income - t.costs - result.at_new_year;
		result.at_new_year = t.income - t.costs;
		if (result.last_year >= 0 || this->tick - t.built < uint64_t{rules::PROFIT_YEARS} * calendar::YEAR) continue;
		NewsItem item{this->tick, NewsType::TrainLosesMoney, t.owner, t.name, result.last_year};
		item.link = this->LinkTo(id);
		this->AddNews(std::move(item));
	}
}

/** Passengers and mail from the headquarters, as in TileLoop_Object(). */
void World::TickHeadquarters()
{
	if (this->tick % HEADQUARTERS_TICKS != 0) return;
	for (CompanyID id = 1; id <= this->companies.size(); id++) {
		if (!this->HasCompany(id) || this->Owner(id).headquarters == INVALID_ID) continue;
		const Vec2 pos = this->buildings[this->Owner(id).headquarters].pos;
		std::vector<FacilityID> stations;
		for (const auto &[f, facility] : this->facilities) {
			if (facility.IsStation() && facility.IsWithin(pos, facility.Catchment())) stations.push_back(f);
		}
		const uint32_t level = this->Owner(id).headquarters_level + 1u;
		for (int part = 0; part < 4; part++) {
			const uint32_t dice = this->Random();
			for (const auto &[cargo, bits, most] : {std::tuple{CargoType::Passengers, dice & 255, 256u}, std::tuple{CargoType::Mail, dice >> 8 & 255, 196u}}) {
				if (bits >= most / 4 / (6 - level)) continue;
				uint32_t amount = bits / 32 + 1;
				if (this->IsInRecession()) amount = (amount + 1) / 2;
				amount = this->ScaleCargo(amount, this->settings.town_cargo);
				this->wasted[cargo] += amount - this->MoveCargo(cargo, amount, stations, {SourceKind::Headquarters, id});
			}
		}
	}
}

bool World::Consumes(const Facility &station, CargoType cargo) const
{
	if (!station.IsStation() || GetCargoSpec(cargo).effect == TownEffect::None) return false;
	/* Each building takes some eighths, and a station needs eight. */
	uint32_t eighths = AcceptanceAround(*this, station, cargo);
	for (const Company &c : this->companies) {
		if (c.gone || c.headquarters == INVALID_ID || !station.IsWithin(this->buildings[c.headquarters].pos, station.Catchment())) continue;
		/* Each of the four tiles in OpenTTD takes this many. */
		const uint32_t level = c.headquarters_level + 1u;
		if (cargo == CargoType::Passengers) eighths += 4 * level;
		if (cargo == CargoType::Mail) eighths += 4 * std::max(1u, level / 2);
	}
	return eighths >= 8;
}

uint32_t World::AcceptedCargo(const Facility &station) const
{
	uint32_t cargoes = 0;
	for (const Industry &i : this->industries) {
		if (i.closed || i.inputs.empty() || !Serves(*this, station, i)) continue;
		for (const IndustryStore &s : i.inputs) cargoes |= 1u << static_cast<uint32_t>(s.cargo);
	}
	for (size_t i = 0; i < CARGO_TYPES; i++) {
		if (this->Consumes(station, static_cast<CargoType>(i))) cargoes |= 1u << i;
	}
	return cargoes;
}

/** Tell when a station takes other cargo than before, as in UpdateStationAcceptance(). Only stations in use matter. */
void World::TickAcceptance()
{
	/* Forget stations that are gone. This waits until here, because a demolition can be undone while the game is paused. */
	auto is_gone = [this](const auto &item) { return !this->facilities.contains(item.first); };
	std::erase_if(this->station_accepts, is_gone);
	std::erase_if(this->last_unloaded, is_gone);
	std::erase_if(this->news, [this](const NewsItem &n) {
		auto leads_nowhere = [this](const NewsLink &l) { return l.kind == NewsLinkKind::Station && !this->facilities.contains(l.id); };
		return leads_nowhere(n.link) || leads_nowhere(n.link2);
	});
	for (const auto &[id, f] : this->facilities) {
		if (!f.IsStation()) continue;
		const uint32_t now = this->AcceptedCargo(f);
		const auto [known, is_new] = this->station_accepts.emplace(id, now);
		const uint32_t before = std::exchange(known->second, now);
		if (is_new || f.arrivals == 0) continue;
		for (const auto &[type, cargoes] : {std::pair{NewsType::NoLongerAccepts, before & ~now}, std::pair{NewsType::NowAccepts, now & ~before}}) {
			if (cargoes == 0) continue;
			NewsItem item{this->tick, type, f.owner, f.name};
			item.value = static_cast<int32_t>(cargoes);
			item.link = {NewsLinkKind::Station, id, f.pos};
			this->AddNews(std::move(item));
		}
	}
}

/* ---- Bankruptcy and takeover. ---- */

void World::CheckBankruptcy(CompanyID company)
{
	Company &c = this->Owner(company);
	if (c.money - c.loan >= -this->MostToBorrow()) {
		c.months_in_trouble = 0;
		c.sale_value = 0;
		c.asked = 0;
		c.offered_to = 0;
		return;
	}
	c.months_in_trouble++;
	const CompanyMask self = static_cast<CompanyMask>(1 << (company - 1));
	if (c.months_in_trouble == 4) this->AddCompanyNews(NewsType::CompanyInTrouble, company);
	if (c.months_in_trouble == 7) {
		c.sale_value = this->CompanyValue(company, false);
		c.asked = self;
		c.offered_to = 0;
	}
	if (c.months_in_trouble < 10) return;
	/* A game with one player goes on, however bad it is. */
	if (!c.computer && (!this->settings.bankruptcy || this->CountCompanies(true) <= 1)) return;
	const std::string name = c.name;
	this->TransferCompany(company, 0);
	this->AddCompanyNews(NewsType::CompanyBankrupt, company, name);
}

/** Offer a company in trouble to one company after another, the best one first. */
void World::OfferCompany(CompanyID company)
{
	constexpr uint64_t PATIENCE = 90 * calendar::DAY / (MAX_COMPANIES - 1);
	Company &c = this->Owner(company);
	if (c.offered_to != 0 && this->HasCompany(c.offered_to) && this->tick < c.offer_until) return;
	c.offered_to = 0;
	int64_t best = -1;
	for (CompanyID other = 1; other <= this->companies.size(); other++) {
		const Company &o = this->Owner(other);
		if (!this->HasCompany(other) || o.asked != 0 || (c.asked >> (other - 1) & 1) != 0) continue;
		const int64_t performance = o.quarters.empty() ? 0 : o.quarters[0].performance;
		if (performance <= best || !this->HasRoomForFleet(other, company)) continue;
		best = performance;
		c.offered_to = other;
	}
	if (c.offered_to == 0) return;
	c.asked |= static_cast<CompanyMask>(1 << (c.offered_to - 1));
	c.offer_until = this->tick + PATIENCE;
	this->AddCompanyNews(NewsType::CompanyForSale, company, {}, c.sale_value, c.offered_to);
}

/** Give everything of a company to another, or sell it all when to is 0. The company is gone after this. */
void World::TransferCompany(CompanyID from, CompanyID to)
{
	this->undo_stack.clear();
	this->redo_stack.clear();
	Company &old = this->Owner(from);
	if (old.headquarters != INVALID_ID) this->RemoveBuilding(old.headquarters);
	/* The headlines look up the name, and another company may take this number. */
	std::erase_if(this->news, [from](const NewsItem &n) { return n.company == from || n.other == from; });
	if (to == 0) {
		std::vector<TrainID> sold;
		for (auto &[id, t] : this->trains) {
			if (t.owner != from) continue;
			this->PayDelivery(t);
			for (const Vehicle &v : t.vehicles) this->WasteCargo(v);
			sold.push_back(id);
		}
		for (TrainID id : sold) {
			this->trains.erase(id);
			this->train_results.erase(id);
			this->DeleteNewsAbout(NewsLinkKind::Train, id);
		}
		sold.clear();
		for (const auto &[id, v] : this->road_vehicles) {
			if (v.owner == from) sold.push_back(id);
		}
		for (TrainID id : sold) this->RemoveRoadVehicle(id);
		sold.clear();
		for (const auto &[id, s] : this->ships) {
			if (s.owner == from) sold.push_back(id);
		}
		for (TrainID id : sold) this->RemoveShip(id);
		sold.clear();
		for (const auto &[id, a] : this->aircraft) {
			if (a.owner == from) sold.push_back(id);
		}
		for (TrainID id : sold) this->RemoveAircraft(id);
		Edit edit;
		edit.company = from;
		for (const auto &[id, f] : this->facilities) {
			if (f.owner == from) edit.removed_facilities.emplace(id, f);
		}
		for (const auto &[id, s] : this->sections) {
			if (s.owner == from) edit.removed.emplace(id, s);
		}
		for (const auto &[id, s] : this->signals) {
			if (s.owner == from) edit.removed_signals.emplace(id, s);
		}
		this->ApplyEdit(edit, true);
		/* Everyone may use the roads and canals that are left. */
		this->roads.ChangeOwner(from, 0);
		for (auto &[id, c] : this->canals) {
			if (c.owner == from) c.owner = 0;
		}
		std::erase_if(this->subsidies, [from](const Subsidy &s) { return s.company == from; });
	} else {
		for (auto &[id, t] : this->trains) {
			if (t.owner != from) continue;
			t.owner = to;
			t.name = "Train " + std::to_string(++this->Owner(to).trains_bought);
		}
		for (auto &[id, v] : this->road_vehicles) {
			if (v.owner != from) continue;
			v.owner = to;
			v.name = v.Prefix() + std::to_string(++this->Owner(to).road_vehicles_bought);
		}
		for (auto &[id, a] : this->aircraft) {
			if (a.owner != from) continue;
			a.owner = to;
			a.name = a.Prefix() + std::to_string(++this->Owner(to).aircraft_bought);
		}
		for (auto &[id, s] : this->ships) {
			if (s.owner != from) continue;
			s.owner = to;
			s.name = "Ship " + std::to_string(++this->Owner(to).ships_bought);
		}
		for (auto &[id, c] : this->canals) {
			if (c.owner == from) c.owner = to;
		}
		this->roads.ChangeOwner(from, to);
		for (auto &[id, f] : this->facilities) {
			if (f.owner == from) f.owner = to;
		}
		for (auto &[id, s] : this->sections) {
			if (s.owner == from) s.owner = to;
		}
		for (auto &[id, s] : this->signals) {
			if (s.owner == from) s.owner = to;
		}
		for (Subsidy &s : this->subsidies) {
			if (s.company == from) s.company = to;
		}
		this->revision++;
	}
	for (Industry &i : this->industries) {
		if (i.founder == from) i.founder = to;
	}
	this->ForgetCompanyInTowns(from, to);
	const CompanyMask mask = static_cast<CompanyMask>(~(1 << (from - 1)));
	for (Company &c : this->companies) {
		c.asked &= mask;
		if (c.offered_to == from) c.offered_to = 0;
	}
	for (VehicleModel &m : this->models) {
		m.hidden &= mask;
		m.preview_for &= mask;
		if (m.offered_to == from) m.offered_to = m.offer_days = 0;
	}
	this->TransferEstate(from, to);
	std::vector<uint32_t> old_groups;
	for (const auto &[id, g] : this->groups) {
		if (g.owner == from && g.parent == 0) old_groups.push_back(id);
	}
	for (uint32_t id : old_groups) this->EraseGroup(id);
	Company left;
	left.name = old.name;
	left.delivered = old.delivered;
	left.colour = old.colour;
	left.second_colour = old.second_colour;
	left.gone = true;
	old = std::move(left);
}

/** Adapted from CmdCompanyCtrl() with CompanyCtrlAction::Delete. */
CommandResult World::Run(const CloseCompany &command, CompanyID)
{
	if (!this->HasCompany(command.company)) return {"This company does not exist."};
	if (this->CountCompanies() <= 1) return {"This is the last company."};
	const std::string name = this->Owner(command.company).name;
	this->TransferCompany(command.company, 0);
	this->AddCompanyNews(NewsType::CompanyBankrupt, command.company, name);
	return {};
}

/** Adapted from CheckTakeoverVehicleLimit(). */
bool World::HasRoomForFleet(CompanyID company, CompanyID other) const
{
	std::array<uint32_t, 4> count{};
	for (const auto &[id, t] : this->Carriers()) {
		if (t->owner == company || t->owner == other) count[static_cast<size_t>(ClassOf(t->vehicles[0].kind))]++;
	}
	return count[0] <= this->settings.max_trains && count[1] <= this->settings.max_road_vehicles && count[2] <= this->settings.max_ships && count[3] <= this->settings.max_aircraft;
}

CommandResult World::Run(const BuyCompany &command, CompanyID company)
{
	if (!this->HasCompany(command.company) || command.company == company) return {"This company cannot be bought."};
	const Company &c = this->Owner(command.company);
	const bool offered = c.sale_value > 0 && c.offered_to == company;
	if (!offered && (!command.hostile || !c.computer || this->CountCompanies(true) > 1)) return {"This company is not for sale."};
	const Money price = offered ? c.sale_value : this->TakeoverPrice(command.company);
	if (!this->CanPay(company, price)) return {"There is not enough money for this."};
	if (!this->HasRoomForFleet(company, command.company)) return {"Together you would have more vehicles than a company can have."};
	const std::string name = c.name;
	this->Book(company, LedgerKind::Other, -price);
	this->TransferCompany(command.company, company);
	this->AddCompanyNews(NewsType::CompanySold, company, name, price);
	return {{}, this->mode == GameMode::Creative ? 0 : price};
}

/* ---- What players do with their company. ---- */

static bool IsNameFree(const std::vector<Company> &companies, const std::string &name)
{
	return std::none_of(companies.begin(), companies.end(), [&name](const Company &c) { return !c.gone && c.name == name; });
}

CommandResult World::Run(const FoundCompany &command, CompanyID)
{
	auto place = std::find_if(this->companies.begin(), this->companies.end(), [](const Company &c) { return c.gone; });
	if (place == this->companies.end() && this->companies.size() >= MAX_COMPANIES) return {"There is no room for another company."};
	if (command.name.empty() || command.name.size() > 40) return {"Choose a name of 1 to 40 characters."};
	if (!IsNameFree(this->companies, command.name)) return {"There is already a company with this name."};
	Company c;
	c.name = command.name;
	c.money = c.loan = START_MONEY;
	c.computer = command.computer;
	c.founded = this->tick;
	c.face.style = static_cast<uint8_t>(this->RandomBelow(ManagerFace::STYLES));
	c.face.bits = this->Random();
	auto taken = [this](uint8_t colour) { return std::any_of(this->companies.begin(), this->companies.end(), [colour](const Company &o) { return !o.gone && o.colour == colour; }); };
	while (taken(c.colour)) c.colour++;
	/* What an earlier company in this place delivered stays in the books. */
	if (place == this->companies.end()) {
		place = this->companies.insert(place, std::move(c));
	} else {
		c.delivered = place->delivered;
		*place = std::move(c);
	}
	const CompanyID id = static_cast<CompanyID>(place - this->companies.begin() + 1);
	this->AddCompanyNews(NewsType::CompanyFounded, id, command.name);
	return {{}, 0, id};
}

Money World::MostToBorrow() const
{
	return this->Inflated(this->settings.max_loan) / rules::LOAN_STEP * rules::LOAN_STEP;
}

CommandResult World::Run(const BorrowMoney &command, CompanyID company)
{
	Company &c = this->Owner(company);
	const Money room = this->MostToBorrow() - c.loan;
	if (room <= 0) return {"No bank lends more than " + MoneyText(this->MostToBorrow()) + "."};
	const Money amount = command.choice == LoanChoice::Step ? rules::LOAN_STEP : command.choice == LoanChoice::Most ? room : command.amount;
	if (amount < rules::LOAN_STEP || amount > room || amount % rules::LOAN_STEP != 0) return {"This amount is not possible."};
	c.money += amount;
	c.loan += amount;
	return {};
}

CommandResult World::Run(const RepayMoney &command, CompanyID company)
{
	Company &c = this->Owner(company);
	if (c.loan == 0) return {"The loan has already been paid back."};
	Money amount = command.amount;
	if (command.choice == LoanChoice::Step) amount = std::min(c.loan, rules::LOAN_STEP);
	if (command.choice == LoanChoice::Most) {
		amount = std::max(std::min(c.loan, c.money), rules::LOAN_STEP);
		amount -= amount % rules::LOAN_STEP;
	}
	if (amount < rules::LOAN_STEP || amount > c.loan || amount % rules::LOAN_STEP != 0) return {"This amount is not possible."};
	if (c.money < amount) return {"There is not enough money for this."};
	c.money -= amount;
	c.loan -= amount;
	return {};
}

CommandResult World::Run(const GiveMoney &command, CompanyID company)
{
	if (!this->settings.give_money || this->mode == GameMode::Creative) return {"Companies cannot give money in this game."};
	if (!this->HasCompany(command.to) || command.to == company) return {"Choose another company."};
	const Company &c = this->Owner(company);
	const Money amount = std::min(command.amount, rules::MOST_TO_GIVE);
	/* Borrowed money cannot be given away. */
	if (amount <= 0 || c.money - c.loan < amount) return {"There is not enough money for this."};
	this->Book(company, LedgerKind::Other, -amount);
	this->Book(command.to, LedgerKind::Other, amount);
	this->AddCompanyNews(NewsType::MoneyGiven, company, {}, amount, command.to);
	return {{}, amount};
}

CommandResult World::Run(const RenameCompany &command, CompanyID company)
{
	if (command.name.empty() || command.name.size() > 40) return {"Choose a name of 1 to 40 characters."};
	if (this->Owner(company).name == command.name) return {};
	if (!IsNameFree(this->companies, command.name)) return {"There is already a company with this name."};
	this->Owner(company).name = command.name;
	return {};
}

CommandResult World::Run(const RenamePresident &command, CompanyID company)
{
	if (command.name.size() > 40) return {"Choose a name of at most 40 characters."};
	this->Owner(company).president = command.name;
	return {};
}

CommandResult World::Run(const SetCompanyColour &command, CompanyID company)
{
	if (command.colour >= COLOURS) return {"This colour does not exist."};
	if (command.second) {
		this->Owner(company).second_colour = command.colour;
		return {};
	}
	for (CompanyID id = 1; id <= this->companies.size(); id++) {
		if (id != company && this->HasCompany(id) && this->Owner(id).colour == command.colour) return {"Another company has this colour."};
	}
	/* The second colour follows until somebody chooses another one. */
	if (this->Owner(company).second_colour == this->Owner(company).colour) this->Owner(company).second_colour = command.colour;
	this->Owner(company).colour = command.colour;
	return {};
}

CommandResult World::Run(const BuildHeadquarters &command, CompanyID company)
{
	Company &c = this->Owner(company);
	const uint8_t level = std::max(c.headquarters_level, HeadquartersLevel(this->GetScore(company).total));
	if (!(std::abs(command.pos.x) < 1e6 && std::abs(command.pos.z) < 1e6 && std::abs(command.heading) < 10)) return {"This is not on the map."};
	Building building{BuildingKind::Headquarters, "Headquarters of " + c.name, c.name, command.pos, command.heading, {rules::HEADQUARTERS_SIZE, rules::HEADQUARTERS_SIZE}, rules::HEADQUARTERS_HEIGHTS[level]};
	const std::string error = CheckBuildingSite(*this, building, company);
	if (!error.empty()) return {error};
	const Money cost = c.headquarters == INVALID_ID || this->mode == GameMode::Creative ? 0 : this->CompanyValue(company) / 100;
	if (!this->CanPay(company, cost)) return {"There is not enough money for this."};
	this->Book(company, LedgerKind::Property, -cost);
	if (c.headquarters != INVALID_ID) this->RemoveBuilding(c.headquarters);
	c.headquarters = this->AddBuilding(std::move(building));
	c.headquarters_level = level;
	this->undo_stack.clear();
	this->redo_stack.clear();
	return {{}, cost, c.headquarters};
}

CommandResult World::Run(const ChangeSetting &command, CompanyID)
{
	if (command.setting == SettingID::DriveLeft && !this->road_vehicles.empty()) return {"Sell all buses and trucks first. They cannot change to the other side of the road."};
	if (command.setting == SettingID::StartYear && this->tick > 0) return {"The first year can only change before the game starts."};
	if (!ChangeSettingValue(this->settings, command.setting, command.value)) return {"This setting is not possible."};
	if (command.setting == SettingID::StartYear) this->StartModels();
	return {};
}

} // namespace rf
