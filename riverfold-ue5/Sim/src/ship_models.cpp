// Riverfold: ships that can be bought. All names and numbers are chosen for Riverfold.
//
// A ship carries as much as several trains and needs no track, so it costs less for each tonne and kilometre than anything
// else. It pays with time: the first ones do 30 km/h, less than half as fast as a train. With SHIP_PRICES one ship costs as much as one train or up to eight.
// There are only five sizes, so that players learn quickly which water is wide enough, and the game keeps few charts.
#include "own.h"
#include "rv/map.h"
#include "rv/tuning.h"

namespace rv {

using namespace tune;

static constexpr uint32_t Looks(std::initializer_list<CargoLook> all) { uint32_t bits = 0; for (CargoLook l : all) bits |= 1u << int(l); return bits; }

const std::vector<ShipModel> &OwnShips()
{
	constexpr int64_t K = 100000, P = K * SHIP_PRICES / 100, F = K * FERRY_PRICES / 100; // A thousand, in cents, and one of the price.
	constexpr uint32_t DRY = Looks({CargoLook::Heap, CargoLook::Logs, CargoLook::Stack, CargoLook::Sacks, CargoLook::Animals, CargoLook::Crates, CargoLook::Containers, CargoLook::Rolls, CargoLook::Safe});
	constexpr uint32_t DECK = Looks({CargoLook::Bags, CargoLook::Crates}), TANK = Looks({CargoLook::Tank});
	constexpr uint8_t TOY = 1 << int(Climate::Toy);
	/* Draught, beam and height in decimetres. */
	constexpr ShipSize RIVER{12, 60, 60}, COAST{30, 110, 160}, SEA{60, 180, 280}, OCEAN{85, 260, 350}, AIR{4, 150, 120};
	/* Name, about, type, years of sale, life, price, a year of running, km/h, per cent on rivers, length, size, reliability, cargo, room, loading, looks, climates. */
	static const std::vector<ShipModel> all{
		{"Otter", "Small steam boat for rivers and quiet bays.", "river boat", 1850, 1946, 34, 160 * P, 14 * K, 30, 100, 260, RIVER, 860, Cargo::Coal, 90, 9, DRY},
		{"Beaver", "Long and flat: carries a whole train along a river.", "river boat", 1938, 9999, 36, 420 * P, 26 * K, 36, 100, 540, RIVER, 900, Cargo::Coal, 320, 24, DRY},
		{"Duckling", "Little ferry for rivers, with a striped roof.", "ferry", 1862, 9999, 32, 150 * F, 13 * K, 34, 100, 240, RIVER, 870, Cargo::People, 80, 8, DECK},

		{"Puffin", "Paddle steamer for people, mail and their parcels.", "ferry", 1868, 1938, 32, 360 * F, 30 * K, 38, 70, 460, COAST, 850, Cargo::People, 220, 14, DECK},
		{"Gannet", "Motor ferry with a sun deck.", "ferry", 1928, 1988, 32, 580 * F, 42 * K, 52, 70, 580, COAST, 890, Cargo::People, 380, 26, DECK},
		{"Albatross", "Large ferry with a restaurant and a view.", "ferry", 1966, 9999, 34, 1450 * F, 88 * K, 62, 50, 1080, SEA, 920, Cargo::People, 1100, 70, DECK},
		{"Skimmer", "Flies on a cushion of air, just above the waves.", "fast ferry", 1970, 9999, 22, 1250 * F, 110 * K, 110, 60, 400, AIR, 800, Cargo::People, 190, 26, DECK},

		{"Walrus", "Steam coaster that loads everything dry.", "cargo ship", 1872, 1952, 34, 260 * P, 38 * K, 32, 70, 560, COAST, 870, Cargo::Coal, 480, 22, DRY},
		{"Narwhal", "Motor ship with its own cranes.", "cargo ship", 1944, 2004, 34, 1100 * P, 64 * K, 42, 50, 980, SEA, 900, Cargo::Coal, 1350, 48, DRY},
		{"Blue whale", "Very large. Needs a deep harbour with cranes.", "cargo ship", 1974, 2038, 34, 2300 * P, 105 * K, 46, 40, 1850, OCEAN, 930, Cargo::Coal, 3800, 90, DRY},

		{"Herring", "Small tanker for oil and fuel.", "tanker", 1888, 1958, 32, 400 * P, 40 * K, 32, 70, 540, COAST, 860, Cargo::Oil, 460, 24, TANK},
		{"Sturgeon", "Tanker with pumps that make short work of it.", "tanker", 1952, 2040, 34, 1350 * P, 72 * K, 44, 50, 1240, SEA, 910, Cargo::Oil, 1700, 70, TANK},

		/* The toy world has its own, in the same balance. */
		{"Paper boat", "Folded from one sheet, with room for a village.", "ferry", 1850, 9999, 32, 150 * F, 13 * K, 34, 100, 240, RIVER, 870, Cargo::People, 80, 8, DECK, TOY},
		{"Teacup", "Large ferry with a handle. The deck is warm.", "ferry", 1930, 9999, 33, 660 * F, 46 * K, 54, 70, 580, COAST, 890, Cargo::People, 420, 30, DECK, TOY},
		{"Bathtub", "Carries everything dry along a river. The plug stays in.", "river boat", 1850, 9999, 35, 330 * P, 23 * K, 33, 100, 540, RIVER, 880, Cargo::Buttons, 460, 34, DRY, TOY},
		{"Toy crate", "Large box with an engine and its own cranes.", "cargo ship", 1944, 9999, 34, 1150 * P, 66 * K, 43, 50, 980, SEA, 910, Cargo::Buttons, 2700, 100, DRY, TOY},
		{"Bottle", "Tanker with a cork. Paint in, message out.", "tanker", 1888, 9999, 33, 620 * P, 43 * K, 35, 70, 540, COAST, 880, Cargo::Paint, 560, 30, TANK, TOY},

		/* Since version 48, at the end, so that saves and pictures keep their numbers. */
		{"Porpoise", "Motor coaster with one long hold.", "cargo ship", 1950, 2010, 34, 430 * P, 38 * K, 40, 70, 720, COAST, 900, Cargo::Coal, 640, 30, DRY},
		{"Pilchard", "Small motor tanker, for harbours where others run aground.", "tanker", 1956, 2014, 34, 500 * P, 40 * K, 40, 70, 680, COAST, 900, Cargo::Oil, 600, 34, TANK},
		{"Swordfish", "Very large tanker. Takes a mile to stop.", "tanker", 1976, 9999, 34, 2600 * P, 112 * K, 44, 40, 1850, OCEAN, 930, Cargo::Oil, 4300, 130, TANK},
		{"Manatee", "Long motor barge that lives on rivers.", "river boat", 1982, 9999, 38, 620 * P, 30 * K, 38, 100, 600, RIVER, 920, Cargo::Coal, 480, 40, DRY},
		{"Fin whale", "Container ship, as quick as its cranes.", "cargo ship", 1990, 9999, 34, 1500 * P, 78 * K, 54, 50, 1180, SEA, 930, Cargo::Coal, 1450, 110, DRY},
		{"Petrel", "Two slim hulls and very much wind.", "fast ferry", 1992, 9999, 28, 900 * F, 76 * K, 74, 70, 480, COAST, 880, Cargo::People, 420, 40, DECK},
		{"Kittiwake", "Electric ferry. It drinks from the quay at every stop.", "electric ferry", 2015, 9999, 34, 760 * F, 24 * K, 46, 80, 600, COAST, 930, Cargo::People, 480, 44, DECK},
		{"Beluga", "Small electric cargo ship that steers itself.", "pilotless cargo ship", 2022, 9999, 35, 620 * P, 18 * K, 36, 80, 800, COAST, 930, Cargo::Coal, 760, 48, DRY},
		{"Flying fish", "Electric boat that stands up on wings under water.", "fast ferry", 2028, 9999, 28, 225 * F, 7 * K, 56, 100, 200, RIVER, 910, Cargo::People, 80, 14, DECK},
		{"Bowhead", "Tall stiff sails and a quiet engine. The wind is free.", "cargo ship", 2032, 9999, 36, 2350 * P, 62 * K, 42, 40, 1850, OCEAN, 940, Cargo::Coal, 4000, 120, DRY},
		{"Marlin", "Tanker that burns ammonia, with two turning towers on deck.", "tanker", 2034, 9999, 35, 1500 * P, 46 * K, 44, 50, 1260, SEA, 940, Cargo::Oil, 1800, 90, TANK},
	};
	return all;
}

bool OnSale(const ShipModel &m, int32_t year, int climate) { return year >= m.from && year <= m.until && (m.climates >> climate & 1); }

int32_t RoomFor(const ShipModel &m, Cargo kind)
{
	if (!m.Takes(kind)) return 0;
	if (kind == m.load) return m.room;
	/* The same weight, but light things fill it before that. */
	return int32_t(std::clamp<int64_t>(int64_t(m.room) * SpecOf(m.load).kilograms / std::max(1, SpecOf(kind).kilograms), 1, m.room * 2));
}

int32_t AllowedReliability(const ShipModel &m, int32_t year, int32_t age)
{
	int64_t r = m.reliability * 1000;
	if (int young = year - m.from; young < TEETHING_YEARS && young >= 0) r = r * (750 + 250 * young / TEETHING_YEARS) / 1000;
	if (year > m.until) r -= std::min(year - m.until, 20) * 8000;
	if (age > m.life) r -= std::min<int64_t>(age - m.life, 12) * 50000;
	return int32_t(std::max<int64_t>(r, 150000));
}

} // namespace rv
