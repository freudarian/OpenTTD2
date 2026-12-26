/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */


/** @file vehicle_models.h The locomotives and wagons that can be bought, and when. */

#ifndef RIVERFOLD_SIM_VEHICLE_MODELS_H
#define RIVERFOLD_SIM_VEHICLE_MODELS_H

#include "map_settings.h"
#include "cargo.h"
#include "vec.h"

#include <cstdint>
#include <string>

namespace rf {

/** Saved games hold these numbers, so add new kinds at the end. */
enum class VehicleKind : uint8_t {
	Locomotive, ///< The Kestrel, which is always for sale.
	GrainWagon,
	/* Steam. */
	Wren, Heron, Swallow, Falcon,
	/* Diesel. */
	Finch, Osprey, Plover, Buzzard, Swift, Martin,
	/* Electric. */
	Kite, Merlin, Peregrine, Gyrfalcon,
	PassengerCoach, MailVan, CoalWagon, OilTanker, LivestockVan, GoodsVan, WoodWagon, OreWagon, SteelWagon, ValuablesVan, FoodVan, PaperVan,
	/* Buses, and three generations of trucks for each cargo. See road_models.cpp. */
	RobinBus, LinnetBus, StarlingBus, OrioleCoach,
	CoalTruck1, CoalTruck2, CoalTruck3, MailTruck1, MailTruck2, MailTruck3, OilTruck1, OilTruck2, OilTruck3,
	LivestockTruck1, LivestockTruck2, LivestockTruck3, GoodsTruck1, GoodsTruck2, GoodsTruck3, GrainTruck1, GrainTruck2, GrainTruck3,
	WoodTruck1, WoodTruck2, WoodTruck3, OreTruck1, OreTruck2, OreTruck3, SteelTruck1, SteelTruck2, SteelTruck3,
	ValuablesTruck1, ValuablesTruck2, ValuablesTruck3, FoodTruck1, FoodTruck2, FoodTruck3, PaperTruck1, PaperTruck2, PaperTruck3,
	/* Locomotives of the arctic and sub-tropical climates, and the other wagons there. */
	Raven,
	Puffin, Skua, Eider, Petrel, Tern, Albatross, Goshawk,
	GoldVan, MaizeWagon, FruitWagon, RubberWagon, CopperOreWagon, DiamondVan, WaterTanker,
	/* Trucks for the other climates. */
	GoldTruck1, GoldTruck2, GoldTruck3, MaizeTruck1, MaizeTruck2, MaizeTruck3, FruitTruck1, FruitTruck2, FruitTruck3, RubberTruck1, RubberTruck2, RubberTruck3,
	CopperOreTruck1, CopperOreTruck2, CopperOreTruck3, DiamondTruck1, DiamondTruck2, DiamondTruck3, WaterTruck1, WaterTruck2, WaterTruck3,
	/* Buses and trucks of toyland. */
	DucklingBus, GoslingBus, CygnetBus,
	SugarTruck1, SugarTruck2, SugarTruck3, ColaTruck1, ColaTruck2, ColaTruck3, CandyflossTruck1, CandyflossTruck2, CandyflossTruck3,
	ToffeeTruck1, ToffeeTruck2, ToffeeTruck3, ToyTruck1, ToyTruck2, ToyTruck3, CandyTruck1, CandyTruck2, CandyTruck3,
	BatteryTruck1, BatteryTruck2, BatteryTruck3, FizzyDrinkTruck1, FizzyDrinkTruck2, FizzyDrinkTruck3, PlasticTruck1, PlasticTruck2, PlasticTruck3,
	BubbleTruck1, BubbleTruck2, BubbleTruck3,
	WagtailTram, KingfisherTram, AvocetTram,
	/* Locomotives and wagons of toyland. */
	Dodo, Toucan, Flamingo, Cockatoo, Parakeet,
	SugarWagon, CandyflossWagon, ToffeeWagon, BubbleVan, ColaTanker, CandyVan, ToyVan, BatteryWagon, FizzyDrinkWagon, PlasticWagon,
	/* Ships. See ship_models.cpp. */
	PelicanTanker, CormorantTanker, PuffinFerry, GannetFerry, ShearwaterHovercraft, BathDuckFerry, PaperBoatFerry,
	GullFreighter, FulmarFreighter, TubFreighter, WalrusFreighter,
	/* Aircraft. See aircraft_models.cpp. */
	Lapwing, Stork, Hobby, Frigatebird, Pipit, Chough, Curlew, Sandpiper, Whimbrel, Condor, Jackdaw, Dunlin, Redshank, Crane, Wheatear, Ruff, Snipe,
	Bittern, Godwit, Spoonbill, Turnstone, Egret, Fieldfare, Redwing, Waxwing, Nightjar, BeeEater, Hoopoe, Ibis, Lammergeier, Needletail, Bustard, Tropicbird,
	Budgerigar, Canary, Lovebird, Cassowary, Roadrunner,
	HummingbirdHelicopter, SunbirdHelicopter, HornbillHelicopter,
	MailHold, ///< Room for mail in an aircraft with passengers. Nobody can buy it.
	End
};

constexpr size_t VEHICLE_KINDS = static_cast<size_t>(VehicleKind::End);
constexpr VehicleKind FIRST_ROAD_KIND = VehicleKind::RobinBus;
constexpr VehicleKind AFTER_ROAD_KINDS = VehicleKind::Raven; ///< Trains again.
constexpr VehicleKind FIRST_LATER_TRUCK = VehicleKind::GoldTruck1, LAST_LATER_TRUCK = VehicleKind::AvocetTram;
constexpr VehicleKind FIRST_LAST_TRAIN = VehicleKind::Dodo; ///< Trains once more.
constexpr VehicleKind FIRST_SHIP = VehicleKind::PelicanTanker, LAST_SHIP = VehicleKind::WalrusFreighter;
constexpr VehicleKind FIRST_AIRCRAFT = VehicleKind::Lapwing, LAST_AIRCRAFT = VehicleKind::HornbillHelicopter;

constexpr uint8_t ClimateBit(Climate climate) { return static_cast<uint8_t>(1 << static_cast<uint8_t>(climate)); }

/** Climates in which there is something of a cargo to carry, as bits. */
constexpr uint8_t ClimatesWith(CargoType cargo)
{
	constexpr uint8_t TEMPERATE = ClimateBit(Climate::Temperate), ARCTIC = ClimateBit(Climate::Arctic), TROPIC = ClimateBit(Climate::Tropic), TOYLAND = ClimateBit(Climate::Toyland);
	switch (cargo) {
		case CargoType::Coal: case CargoType::Livestock: case CargoType::Grain: return TEMPERATE | ARCTIC;
		case CargoType::IronOre: case CargoType::Steel: case CargoType::Valuables: return TEMPERATE;
		case CargoType::Paper: case CargoType::Gold: return ARCTIC;
		case CargoType::Food: return ARCTIC | TROPIC;
		case CargoType::Maize: case CargoType::Fruit: case CargoType::Rubber: case CargoType::CopperOre: case CargoType::Diamonds: case CargoType::Water: return TROPIC;
		case CargoType::Passengers: case CargoType::Mail: return TEMPERATE | ARCTIC | TROPIC | TOYLAND;
		case CargoType::Sugar: case CargoType::Toys: case CargoType::Batteries: case CargoType::Candy: case CargoType::Toffee: case CargoType::Cola: case CargoType::Candyfloss: case CargoType::Bubbles: case CargoType::Plastic: case CargoType::FizzyDrinks: return TOYLAND;
		default: return TEMPERATE | ARCTIC | TROPIC;
	}
}

/** What drives a vehicle. */
enum class Traction : uint8_t { None, Steam, Diesel, Electric, Jet };

/** Fixed properties of a vehicle. */
struct VehicleSpec {
	const char *name;
	double length;        ///< Over the couplings, in metres.
	double bogie_spacing; ///< Between the pivots of the bogies.
	double mass;          ///< kg, without cargo.
	CargoType cargo;      ///< That it carries when it is new.
	uint32_t capacity;    ///< Units of that cargo.
	double power;         ///< W
	double tractive_effort; ///< N
	int64_t price;
	Traction traction;
	double top_speed;     ///< km/h, or 0 when it can follow every locomotive.
	int64_t upkeep;       ///< For each month in which the train runs.
	int32_t first_year;   ///< In which it is about to appear.
	uint32_t lifespan;    ///< Years until a vehicle is old.
	uint32_t sold_for;    ///< Years for which the model does well, or 0: it is always for sale.
	uint8_t climates = ClimateBit(Climate::Temperate); ///< A bit for each climate in which it is sold.
	bool tram = false;    ///< It needs tram tracks in the road.
	uint8_t parts = 1;    ///< Of the same length, that bend where they meet. The distance of the bogies is that in one part.
	bool refit = false;   ///< Can its holds be changed for another cargo?
	/* Only for aircraft. */
	uint32_t mail = 0;        ///< Mail that it carries beside the passengers.
	double acceleration = 0;  ///< km/h in each step.
	bool helicopter = false;
	bool fast = false;        ///< Dangerous on a short runway.
	double range = 0;         ///< km, or 0: it can fly everywhere. Only with GameSettings::aircraft_range.

	bool IsEngine() const { return this->traction != Traction::None; }
	/** Is there track for it? Overhead wires cannot be built yet. */
	bool HasTrack() const { return this->traction != Traction::Electric; }
	/** Can companies ever buy it on a map with this climate? */
	bool IsSoldIn(Climate climate) const { return this->HasTrack() && (this->climates & ClimateBit(climate)) != 0; }
};

const VehicleSpec &GetVehicleSpec(VehicleKind kind);

/** Is this a bus, truck or tram? */
bool IsRoadVehicle(VehicleKind kind);

/** Is this an aeroplane or helicopter? */
constexpr bool IsAircraft(VehicleKind kind) { return kind >= FIRST_AIRCRAFT && kind <= LAST_AIRCRAFT; }

/** Properties of an aircraft, or of its hold. */
const VehicleSpec &GetAircraftSpec(VehicleKind kind);

/** Properties of a bus, truck or tram. */
const VehicleSpec &GetRoadVehicleSpec(VehicleKind kind);

/** Is this a ship? */
constexpr bool IsShip(VehicleKind kind) { return kind >= FIRST_SHIP && kind <= LAST_SHIP; }

/** Properties of a ship. */
const VehicleSpec &GetShipSpec(VehicleKind kind);

/** Where vehicles go. */
enum class VehicleClass : uint8_t { Train, Road, Ship, Aircraft };

inline VehicleClass ClassOf(VehicleKind kind) { return kind >= FIRST_AIRCRAFT && kind <= VehicleKind::MailHold ? VehicleClass::Aircraft : IsShip(kind) ? VehicleClass::Ship : IsRoadVehicle(kind) ? VehicleClass::Road : VehicleClass::Train; }

/** How far a model is, like the flags of Engine in OpenTTD. */
enum class ModelStage : uint8_t {
	Unknown,
	Preview,  ///< One company at a time may try it, for a year.
	ForSale,
	Retired,  ///< Nobody makes it any more.
	End
};

/** State of a model in the game, like Engine in OpenTTD's src/engine_base.h. Reliabilities are in 65536ths. */
struct VehicleModel {
	ModelStage stage = ModelStage::Unknown;
	std::string name;           ///< Given by a player, or empty.
	int32_t appears = 0;        ///< Month since the start of the game, negative when it was earlier.
	uint32_t age = 0;           ///< Months for sale.
	uint16_t reliability = 0;   ///< Of a new or serviced vehicle now.
	uint16_t reliability_start = 0;
	uint16_t reliability_best = 0;
	uint16_t reliability_end = 0;
	uint32_t growing = 0;       ///< Months in which it gets better.
	uint32_t steady = 0;        ///< Months after that at its best.
	uint32_t declining = 0;     ///< Months after that until it retires.
	CompanyMask hidden = 0;     ///< Not in the list of these companies.
	CompanyMask preview_for = 0; ///< Companies that may buy it already.
	CompanyMask asked = 0;      ///< Companies that had the offer.
	uint8_t offered_to = 0;     ///< Company that has the offer now, or 0.
	uint8_t offer_days = 0;     ///< That are left.

	/** Work out the reliability and the end from the age. */
	void Update(bool never_expire);
};

namespace rules {
	constexpr int LAST_MODEL_YEAR = 2050; ///< Models stop ageing here, so that there is always something for sale.
	constexpr uint32_t PREVIEW_DAYS = 20; ///< For one company to decide.
	constexpr int32_t PREVIEW_MONTHS = 12;
	constexpr uint32_t PREVIEW_PAUSE = 20; ///< Quarters without offers after not using one.
}

/** A model at a moment of the game. The same seed always gives the same history. */
VehicleModel MakeModel(VehicleKind kind, uint32_t seed, int start_year, int32_t month, bool never_expire, Climate climate = Climate::Temperate);

/** What happens to one vehicle over the years. */
struct VehicleLife {
	uint64_t built = 0;       ///< Step.
	int64_t value = 0;        ///< For which it can be sold.
	uint32_t age = 0;         ///< Days.
	uint32_t old_at = 0;      ///< Days.
	uint16_t reliability = 0; ///< In 65536ths. It goes down each day until the next service.
	uint16_t decay = 0;       ///< Of the reliability, each day.
	uint8_t strain = 0;       ///< The chance of a breakdown grows with it.
};

/** 0 means never. */
constexpr bool IsServiceTime(uint32_t days) { return days == 0 || (days >= 5 && days <= 800); }
constexpr bool IsServicePercent(uint32_t percent) { return percent >= 5 && percent <= 90; }

/** What happens to a whole train. */
struct TrainLife {
	uint64_t serviced = 0;       ///< Step of the last service.
	uint32_t service_days = 150; ///< Between two services, or 0: never by itself.
	uint8_t service_percent = 0;   ///< Or a service after losing this much of the reliability. 0: after a time.
	bool own_service_days = false; ///< It does not follow the choice of the company.
	uint32_t breaks_in = 0;      ///< Steps to the breakdown that is coming, or 0.
	uint32_t broken_for = 0;     ///< Steps of standing still that are left, or 0.
	uint32_t breakdowns = 0;     ///< Since the last service.
	bool to_service = false;     ///< It goes to the depot by itself, and comes out again.
};

/** Buy another model in place of one, in a depot. */
struct ReplaceRule {
	VehicleKind from = VehicleKind::Locomotive;
	VehicleKind to = VehicleKind::Locomotive;
	bool when_old = false; ///< Only when it is old.
	uint32_t group = 0;    ///< Only for trains in this group, or 0 for all.
};

/** How a company renews old trains. */
struct RenewSettings {
	bool active = true;         ///< Buy the same model again when a locomotive is old.
	int32_t months = 6;         ///< After it is old, or before when negative.
	int64_t money = 1200000;    ///< Always keep at least this.
	bool keep_length = false;   ///< Take wagons off a train that would become longer.
};

} // namespace rf

#endif /* RIVERFOLD_SIM_VEHICLE_MODELS_H */
