/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */


/** @file news.h News, with links to what it is about. */

#ifndef RIVERFOLD_SIM_NEWS_H
#define RIVERFOLD_SIM_NEWS_H

#include "cargo.h"
#include "industry_types.h"
#include "vec.h"

#include <string>

namespace rf {

class World;

/** Saved games hold these numbers, so add new kinds at the end. */
enum class NewsType : uint8_t {
	FirstTrain, FirstDelivery,
	MillStarts, ///< An industry gets supplies again.
	MillStops,  ///< An industry has no supplies left.
	FarmFull,   ///< The stores of an industry are full.
	NoRoute, InDebt,
	IndustryOpens,      ///< item.industry near item.place.
	IndustryCloses,     ///< It will be gone next month. value is 1 for a lack of supplies.
	ProductionUp,       ///< item.cargo, by item.value per cent.
	ProductionDown,
	ProductionDoubles,  ///< In the original economy.
	ProductionHalves,
	RecessionStarts, RecessionEnds,
	CompanyInTrouble,
	CompanyForSale,     ///< To item.other, for item.amount.
	CompanySold,        ///< item.place was bought by item.company for item.amount.
	CompanyBankrupt,    ///< item.place was the name.
	CompanyFounded,
	SubsidyOffered,     ///< item.cargo from item.place to item.place2.
	SubsidyAwarded,     ///< To item.company. value is the multiplier.
	SubsidyWithdrawn,   ///< Nobody took the offer.
	SubsidyEnds,
	MoneyGiven,         ///< item.company gave item.amount to item.other.
	TrainLosesMoney,    ///< item.place is its name, and item.amount the profit of last year.
	NowAccepts,         ///< Station item.place takes the kinds of cargo with a bit in item.value.
	NoLongerAccepts,
	TownFounded,        ///< item.place, by item.company.
	RoadWorks, ExclusiveRights, ///< item.company pays the town item.place.
	PreviewOffered,     ///< item.company may try the new model item.place. value is its VehicleKind.
	NewModel,           ///< item.place is for sale. value is its VehicleKind.
	TrainOld,           ///< value is 0 when it gets old, 1 when it is old, and 2 a year or more later.
	RenewalFailed,      ///< value is 0 for a model that is not for sale, 1 for a train that gets too long, and 2 for a lack of money.
	TrainInDepot,       ///< It waits there.
	OrdersNeedWork,     ///< value is 0 when a train has fewer than two places to go to, and 1 when the first order is also the last.
	UfoLands,           ///< Near item.place.
	IndustryAttacked,   ///< item.place must be built up again.
	MineSinks,          ///< The ground under item.place gives way.
	GameEnds,           ///< The last year is over. item.company did best, with item.value points.
	FirstBus, FirstTruck, ///< Of item.company, at the stop item.place.
	RoadVehicleHit,     ///< A train hit item.place. value is the number of people.
	UfoHitsVehicle,     ///< The same for an UFO.
	FirstShip,          ///< Of item.company, at the dock item.place.
	FirstAircraft,      ///< Of item.company, at the airport item.place.
	AircraftCrash,      ///< item.place, at item.place2. value is the number of people.
	AircraftLost,       ///< It had nowhere to land.
	AirshipCrash,       ///< An airship falls on the airport item.place.
	AircraftTooFar,     ///< item.place cannot reach its next airport.
	End
};

enum class NewsLinkKind : uint8_t { None, Train, Station, Industry, Town, Company, Place, RoadVehicle, Ship, Aircraft, End };

/** What a news item is about. A click on the news goes there. */
struct NewsLink {
	NewsLinkKind kind = NewsLinkKind::None;
	uint32_t id = 0; ///< Number of the train, station (or depot), industry, town or company.
	Vec2 pos;        ///< For a place, and for things that stand still.
};

struct NewsItem {
	uint64_t tick = 0;
	NewsType type = NewsType::FirstTrain;
	uint8_t company = 0;   ///< 0 when it is not about a company.
	std::string place;     ///< Name of the station or business.
	int64_t amount = 0;
	CargoType cargo = CargoType::Grain;
	NewsLink link, link2 = {}; ///< The first one is where a click goes.
	std::string place2 = {};
	uint8_t other = 0;     ///< Another company, or 0.
	CompanyMask served = 0;   ///< Bit 0 for company 1, and so on: companies with trains to the industry of this news.
	int32_t value = 0;
	IndustryKind industry = IndustryKind::Farm;
};

/** An amount of money with commas. */
std::string MoneyText(int64_t amount);

/** Headline of a news item. */
std::string NewsText(const World &world, const NewsItem &item);

/** Groups of news with their own setting and their own age, like NewsType in OpenTTD. */
enum class NewsGroup : uint8_t {
	ArrivalOwn, ArrivalOther, Accident, AccidentOther, CompanyInfo, IndustryOpen,
	IndustryCloseOwn, IndustryCloseOther, IndustryCloseNobody, Economy,
	IndustryOwn, IndustryOther, IndustryNobody, Advice, NewVehicles, Acceptance, Subsidies, General, End
};

/** Group of a news item for a player of a company. */
NewsGroup GetNewsGroup(const NewsItem &item, uint8_t viewer);

/** Days after which an item is old. It disappears after twice this time, once there is a lot of other news. */
uint32_t NewsAge(const NewsItem &item);

} // namespace rf

#endif /* RIVERFOLD_SIM_NEWS_H */
