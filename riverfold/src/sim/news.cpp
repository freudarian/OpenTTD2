/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */


/** @file news.cpp News: headlines, groups, and when it is old. Adapted from OpenTTD's src/news_gui.cpp. */

#include "news.h"
#include "world.h"

namespace rf {

static std::string AnIndustry(IndustryKind kind)
{
	std::string name = GetIndustrySpec(kind).name;
	std::transform(name.begin(), name.end(), name.begin(), [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 'a' - 'A') : c; });
	return name;
}

/** Names of the kinds of cargo with a bit in a number, as in "coal, oil and steel". */
static std::string CargoList(uint32_t cargoes)
{
	std::string list;
	for (size_t i = 0; i < CARGO_TYPES; i++) {
		if ((cargoes >> i & 1) == 0) continue;
		cargoes &= ~(1u << i);
		list += (list.empty() ? "" : cargoes == 0 ? " and " : ", ") + std::string(GetCargoSpec(static_cast<CargoType>(i)).name);
	}
	return list;
}

static std::string Capital(std::string text)
{
	if (!text.empty() && text[0] >= 'a' && text[0] <= 'z') text[0] = static_cast<char>(text[0] + 'A' - 'a');
	return text;
}

std::string MoneyText(Money amount)
{
	std::string digits = std::to_string(amount < 0 ? -amount : amount);
	for (int at = static_cast<int>(digits.size()) - 3; at > 0; at -= 3) digits.insert(static_cast<size_t>(at), ",");
	return (amount < 0 ? "-\u00A3" : "\u00A3") + digits;
}

std::string NewsText(const World &world, const NewsItem &item)
{
	auto name = [&world](CompanyID id) { return id != 0 && id <= world.Companies().size() ? world.Companies()[id - 1].name : std::string(); };
	const std::string company = name(item.company), cargo = GetCargoSpec(item.cargo).name;
	switch (item.type) {
		case NewsType::FirstTrain: return "Crowds cheer as the first train of " + company + " reaches " + item.place + "!";
		case NewsType::FirstDelivery: return company + " delivers its first " + cargo + " to " + item.place + ".";
		case NewsType::MillStarts:
			if (item.industry == IndustryKind::Mill || item.link.kind == NewsLinkKind::None) return "The millstones turn again! Grain arrives at " + item.place + ".";
			return "Back to work! New " + cargo + " arrives at " + item.place + ".";
		case NewsType::MillStops:
			if (item.industry == IndustryKind::Mill || item.link.kind == NewsLinkKind::None) return "The millstones fall silent. There is no grain left at " + item.place + ".";
			return "All is quiet at " + item.place + ". The supplies have run out.";
		case NewsType::FarmFull:
			if (HasFields(item.industry)) return "The barns of " + item.place + " are full. The harvest waits for transport.";
			return "There is no more room for " + cargo + " at " + item.place + ". It waits for transport.";
		case NewsType::NoRoute: return (item.link.kind == NewsLinkKind::RoadVehicle ? "A driver of " : item.link.kind == NewsLinkKind::Ship ? "A captain of " : "A train of ") + company + " finds no way to " + item.place + ".";
		case NewsType::FirstBus: return "The whole street waves as the first bus of " + company + " stops at " + item.place + "!";
		case NewsType::FirstTruck: return "The first truck of " + company + " rolls into " + item.place + "!";
		case NewsType::FirstShip: return "Flags and brass bands on the quay: the first ship of " + company + " moors at " + item.place + "!";
		case NewsType::UfoHitsVehicle: return "An UFO destroys " + item.place + " of " + company + "!";
		case NewsType::RoadVehicleHit: return "A train hits " + item.place + " of " + company + " on a level crossing. " + (item.value == 1 ? "The driver does not survive." : std::to_string(item.value) + " people do not survive.");
		case NewsType::FirstAircraft: return "Crowds gather as the first aircraft of " + company + " lands at " + item.place + "!";
		case NewsType::AircraftCrash: return item.place + " of " + company + " crashes at " + item.place2 + ". " + std::to_string(item.value) + " people do not survive.";
		case NewsType::AircraftLost: return item.place + " of " + company + " has nowhere to land, and crashes without fuel. " + std::to_string(item.value) + " people do not survive.";
		case NewsType::AirshipCrash: return "An airship crashes at " + item.place + "! Its runway is closed.";
		case NewsType::AircraftTooFar: return item.place + " cannot fly as far as " + item.place2 + ".";
		case NewsType::InDebt: return company + " has run out of money.";
		case NewsType::IndustryOpens:
			if (IsPlantation(item.industry)) return "Young trees go into the ground at " + item.place + ".";
			return (company.empty() ? "Builders are at work on a new " : company + " founds a new ") + AnIndustry(item.industry) + ": " + item.place + ".";
		case NewsType::IndustryCloses:
			if (item.industry == IndustryKind::LumberMill) return Capital(item.place) + " has no trees left around it, and will close within a month.";
			if (item.value == 1) return Capital(item.place) + " has had no supplies for years, and will close within a month.";
			return Capital(item.place) + " will close within a month.";
		case NewsType::ProductionUp: return Capital(item.place) + " makes " + std::to_string(item.value) + "% more " + cargo + ".";
		case NewsType::ProductionDown: return Capital(item.place) + " makes " + std::to_string(item.value) + "% less " + cargo + ".";
		case NewsType::ProductionDoubles:
			if (item.industry == IndustryKind::CoalMine || item.industry == IndustryKind::IronOreMine || item.industry == IndustryKind::GoldMine || item.industry == IndustryKind::CopperMine || item.industry == IndustryKind::DiamondMine || item.industry == IndustryKind::SugarMine) return "Miners strike a rich new seam at " + item.place + ". Production doubles!";
			if (item.industry == IndustryKind::OilRig || item.industry == IndustryKind::OilWells) return "More oil is found at " + item.place + ". Production doubles!";
			if (HasFields(item.industry)) return "New ways of farming double the harvest at " + item.place + "!";
			return Capital(item.place) + " doubles its production!";
		case NewsType::ProductionHalves:
			if (HasFields(item.industry) || IsPlantation(item.industry)) return "Pests spoil half of the harvest at " + item.place + ".";
			return Capital(item.place) + " halves its production.";
		case NewsType::RecessionStarts: return "A recession begins. Industries and towns bring only half as much cargo.";
		case NewsType::RecessionEnds: return "The recession is over, and business picks up again!";
		case NewsType::CompanyInTrouble: return company + " is in trouble. Unless things improve soon, it will be sold or closed.";
		case NewsType::CompanyForSale: return company + " is for sale. " + name(item.other) + " may buy it for " + MoneyText(item.amount) + ".";
		case NewsType::CompanySold: return company + " buys " + item.place + " for " + MoneyText(item.amount) + "!";
		case NewsType::CompanyBankrupt: return item.place + " is bankrupt. The creditors sell everything it had.";
		case NewsType::CompanyFounded: return "A new company, " + item.place + ", opens its doors.";
		case NewsType::SubsidyOffered: return "Who brings the first " + cargo + " from " + item.place + " to " + item.place2 + "? There is a subsidy of a year for it!";
		case NewsType::SubsidyAwarded: {
			static const char *const times[] = {"half as much again", "double", "triple", "four times as much"};
			return company + " wins a subsidy. " + Capital(cargo) + " from " + item.place + " to " + item.place2 + " pays " + times[std::clamp(item.value, 0, 3)] + ".";
		}
		case NewsType::SubsidyWithdrawn: return "The offer of a subsidy for " + cargo + " from " + item.place + " to " + item.place2 + " has ended.";
		case NewsType::SubsidyEnds: return "The subsidy for " + cargo + " from " + item.place + " to " + item.place2 + " has ended.";
		case NewsType::MoneyGiven: return company + " gives " + MoneyText(item.amount) + " to " + name(item.other) + ".";
		case NewsType::TrainLosesMoney: return item.place + " of " + company + " lost " + MoneyText(-item.amount) + " last year.";
		case NewsType::NowAccepts: return item.place + " now takes " + CargoList(static_cast<uint32_t>(item.value)) + ".";
		case NewsType::NoLongerAccepts: return item.place + " no longer takes " + CargoList(static_cast<uint32_t>(item.value)) + ".";
		case NewsType::TownFounded: return company + " founds the new town of " + item.place + ".";
		case NewsType::RoadWorks: return "Traffic chaos in " + item.place + "! " + company + " pays for half a year of road works.";
		case NewsType::ExclusiveRights: return item.place + " signs with " + company + ": for one year, nobody else may carry its passengers and cargo.";
		case NewsType::PreviewOffered: return "The builders of the " + item.place + " offer it to " + company + " a year before anyone else.";
		case NewsType::NewModel: return (IsAircraft(static_cast<VehicleKind>(item.value)) ? "A new sight in the sky: the " : IsShip(static_cast<VehicleKind>(item.value)) ? "Fresh from the shipyard: the " : IsRoadVehicle(static_cast<VehicleKind>(item.value)) ? "New on the road: the " : "New on the rails: the ") + item.place + " is now for sale!";
		case NewsType::TrainOld: return item.place + (item.value == 0 ? " is getting old." : item.value == 1 ? " is old, and will break down more often." : " is very old, and needs to be replaced urgently.");
		case NewsType::RenewalFailed: {
			static const char *const reasons[] = {" is no longer for sale.", " would make the train too long.", " costs too much now."};
			return item.place + " cannot be renewed. The new model" + reasons[std::clamp(item.value, 0, 2)];
		}
		case NewsType::TrainInDepot: return item.place + (item.link.kind == NewsLinkKind::Aircraft ? " waits in the hangar." : " waits in the depot.");
		case NewsType::OrdersNeedWork: return item.place + (item.value == 0 ? " needs orders for at least two places." : " has the same order at the start and the end of its list.");
		case NewsType::UfoLands: return "Something from another world lands on the railway near " + item.place + "!";
		case NewsType::IndustryAttacked:
			if (item.industry == IndustryKind::OilRefinery) return "A fighter jet mistakes " + item.place + " for an enemy, and sets it on fire!";
			return "Something suspicious was seen at " + item.place + ". A helicopter leaves it in ruins!";
		case NewsType::MineSinks: return "The ground gives way at " + item.place + ", and leaves a trail of damage!";
		case NewsType::GameEnds: return company + " goes down in history as the greatest company of its time, with " + std::to_string(item.value) + " points.";
		default: return {};
	}
}

NewsGroup GetNewsGroup(const NewsItem &item, uint8_t viewer)
{
	const bool own = viewer != 0 && (item.served >> (viewer - 1) & 1) != 0;
	switch (item.type) {
		case NewsType::UfoHitsVehicle:
		case NewsType::AirshipCrash:
		case NewsType::AircraftCrash:
		case NewsType::AircraftLost:
		case NewsType::RoadVehicleHit: return item.company == viewer ? NewsGroup::Accident : NewsGroup::AccidentOther;
		case NewsType::FirstBus:
		case NewsType::FirstTruck:
		case NewsType::FirstShip:
		case NewsType::FirstAircraft:
		case NewsType::FirstTrain: return item.company == viewer ? NewsGroup::ArrivalOwn : NewsGroup::ArrivalOther;
		case NewsType::FirstDelivery:
		case NewsType::RoadWorks:
		case NewsType::ExclusiveRights: return NewsGroup::General;
		case NewsType::TownFounded: return NewsGroup::IndustryOpen;
		case NewsType::NoRoute:
		case NewsType::TrainLosesMoney:
		case NewsType::TrainOld:
		case NewsType::RenewalFailed:
		case NewsType::TrainInDepot:
		case NewsType::OrdersNeedWork:
		case NewsType::AircraftTooFar:
		case NewsType::InDebt: return NewsGroup::Advice;
		case NewsType::UfoLands:
		case NewsType::IndustryAttacked:
		case NewsType::MineSinks: return NewsGroup::Accident;
		case NewsType::GameEnds: return NewsGroup::CompanyInfo;
		case NewsType::IndustryOpens: return NewsGroup::IndustryOpen;
		case NewsType::IndustryCloses: return own ? NewsGroup::IndustryCloseOwn : item.served != 0 ? NewsGroup::IndustryCloseOther : NewsGroup::IndustryCloseNobody;
		case NewsType::MillStarts:
		case NewsType::MillStops:
		case NewsType::FarmFull:
		case NewsType::ProductionUp:
		case NewsType::ProductionDown:
		case NewsType::ProductionDoubles:
		case NewsType::ProductionHalves: return own ? NewsGroup::IndustryOwn : item.served != 0 ? NewsGroup::IndustryOther : NewsGroup::IndustryNobody;
		case NewsType::PreviewOffered:
		case NewsType::NewModel: return NewsGroup::NewVehicles;
		case NewsType::NowAccepts:
		case NewsType::NoLongerAccepts: return NewsGroup::Acceptance;
		case NewsType::RecessionStarts:
		case NewsType::RecessionEnds: return NewsGroup::Economy;
		case NewsType::SubsidyOffered:
		case NewsType::SubsidyAwarded:
		case NewsType::SubsidyWithdrawn:
		case NewsType::SubsidyEnds: return NewsGroup::Subsidies;
		case NewsType::CompanyInTrouble:
		case NewsType::CompanyForSale:
		case NewsType::CompanySold:
		case NewsType::CompanyBankrupt:
		case NewsType::CompanyFounded: return NewsGroup::CompanyInfo;
		default: return NewsGroup::General;
	}
}

uint32_t NewsAge(const NewsItem &item)
{
	switch (GetNewsGroup(item, 0)) {
		case NewsGroup::Accident:
		case NewsGroup::AccidentOther:
		case NewsGroup::IndustryOpen:
		case NewsGroup::IndustryCloseOwn:
		case NewsGroup::IndustryCloseOther:
		case NewsGroup::IndustryCloseNobody:
		case NewsGroup::Acceptance: return 90;
		case NewsGroup::Economy:
		case NewsGroup::IndustryOwn:
		case NewsGroup::IndustryOther:
		case NewsGroup::IndustryNobody:
		case NewsGroup::NewVehicles: return 30;
		case NewsGroup::Advice: return 150;
		case NewsGroup::Subsidies: return 180;
		default: return 60;
	}
}

void World::AddNews(NewsItem item)
{
	this->news.push_back(std::move(item));
	if (this->news.size() > MAX_NEWS) this->news.erase(this->news.begin());
}

void World::AddNews(NewsType type, CompanyID company, std::string place, Money amount, CargoType cargo)
{
	this->AddNews(NewsItem{this->tick, type, company, std::move(place), amount, cargo});
}

/** Link to a train, bus, truck or ship. */
NewsLink World::LinkTo(TrainID vehicle) const
{
	return {this->road_vehicles.contains(vehicle) ? NewsLinkKind::RoadVehicle : this->ships.contains(vehicle) ? NewsLinkKind::Ship : this->aircraft.contains(vehicle) ? NewsLinkKind::Aircraft : NewsLinkKind::Train, vehicle, {}};
}

/** Let a click on the latest news go to a vehicle or a station. */
void World::LinkNews(const Carrier &carrier, FacilityID station)
{
	NewsLink to_vehicle;
	for (const auto &[id, c] : this->Carriers()) {
		if (c == &carrier) to_vehicle = this->LinkTo(id);
	}
	const NewsLink to_station{NewsLinkKind::Station, station, this->facilities.at(station).pos};
	NewsItem &item = this->news.back();
	/* Trouble is with the vehicle, and good news is at the station. */
	const bool trouble = item.type == NewsType::NoRoute;
	item.link = trouble ? to_vehicle : to_station;
	item.link2 = trouble ? to_station : to_vehicle;
}

/** Forget news about something that is gone, so that no click leads nowhere. */
void World::DeleteNewsAbout(NewsLinkKind kind, uint32_t id)
{
	std::erase_if(this->news, [kind, id](const NewsItem &n) {
		return (n.link.kind == kind && n.link.id == id) || (n.link2.kind == kind && n.link2.id == id);
	});
}

/** Forget old news, but keep the latest items. */
void World::TickNewsDay()
{
	constexpr uint32_t PATIENCE = 2; // The setting news_message_timeout of OpenTTD.
	size_t spare = this->news.size() - std::min(this->news.size(), MIN_NEWS);
	std::erase_if(this->news, [&](const NewsItem &n) {
		if (spare == 0 || n.tick + uint64_t{NewsAge(n)} * PATIENCE * calendar::DAY >= this->tick) return false;
		spare--;
		return true;
	});
}

} // namespace rf
