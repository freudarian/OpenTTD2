// Riverfold: buses, trucks and trams that can be bought. All names and numbers are chosen for Riverfold.
//
// A bus with 34 seats costs 45,000, a thirteenth of the first train, and runs for 9,000 a year. With half its seats taken
// over 1.5 km it earns that back in about five years. Trucks earn less for each tonne than a train, but need no track.
#include "own.h"
#include "rv/map.h"
#include "rv/tuning.h"

namespace rv {

using namespace tune;

static constexpr uint32_t Looks(std::initializer_list<CargoLook> all) { uint32_t bits = 0; for (CargoLook l : all) bits |= 1u << int(l); return bits; }

const std::vector<RoadModel> &OwnRoads()
{
	constexpr int64_t K = 100000; // A thousand, in cents.
	constexpr uint8_t TOY = 1 << int(Climate::Toy);
	/* Trucks get another body for another cargo. Only mail has its own vans. */
	constexpr uint32_t ANY = Looks({CargoLook::Heap, CargoLook::Logs, CargoLook::Stack, CargoLook::Sacks, CargoLook::Animals, CargoLook::Tank, CargoLook::Crates, CargoLook::Containers, CargoLook::Rolls, CargoLook::Safe});
	/* Name, about, tram, cab at both ends, years of sale, life, price, a year of running, km/h, kW, kilograms, length, joint, reliability, cargo, room, loading, looks, climates. */
	static const std::vector<RoadModel> all{
		{"Cricket", "Horse power without the horse. Loud, but it gets there.", false, false, 1904, 1936, 14, 32 * K, 7 * K, 32, 26, 3600, 68, 0, 640, Cargo::People, 22, 3, 0},
		{"Ladybird", "Round and red, for every town.", false, false, 1928, 1962, 15, 45 * K, 9 * K, 56, 66, 6200, 88, 0, 740, Cargo::People, 34, 4, 0},
		{"Dragonfly", "Large windows, strong diesel.", false, false, 1955, 1992, 16, 68 * K, 11 * K, 80, 125, 8800, 110, 0, 790, Cargo::People, 52, 6, 0},
		{"Swallowtail", "Long, with a joint in the middle, for busy lines.", false, false, 1979, 9999, 16, 118 * K, 16 * K, 80, 205, 15200, 178, 108, 780, Cargo::People, 92, 11, 0},
		{"Firefly", "Low floor, quick doors, quiet as a cat.", false, false, 1996, 9999, 16, 96 * K, 11 * K, 90, 210, 11200, 120, 0, 860, Cargo::People, 64, 12, 0},

		{"Magpie", "Mail van. Carries everything that glitters, and postcards.", false, false, 1905, 1946, 14, 30 * K, 6 * K, 38, 28, 2600, 58, 0, 660, Cargo::Mail, 26, 4, 0},
		{"Wagtail", "Mail van, quick around the corners.", false, false, 1938, 1982, 15, 42 * K, 8 * K, 72, 62, 3400, 64, 0, 760, Cargo::Mail, 40, 6, 0},
		{"Swift", "Mail van for long distances.", false, false, 1974, 9999, 16, 64 * K, 9 * K, 105, 130, 5200, 78, 0, 840, Cargo::Mail, 66, 10, 0},

		{"Donkey", "Small truck with solid tyres.", false, false, 1906, 1938, 14, 20 * K, 4 * K, 28, 30, 3400, 62, 0, 650, Cargo::Coal, 6, 2, ANY},
		{"Ox", "Not fast, but it pulls.", false, false, 1930, 1966, 15, 52 * K, 9 * K, 52, 78, 5600, 78, 0, 750, Cargo::Coal, 11, 3, ANY},
		{"Bison", "Three axles and a deep voice.", false, false, 1957, 1998, 16, 82 * K, 12 * K, 75, 165, 8400, 96, 0, 800, Cargo::Coal, 18, 5, ANY},
		{"Mammoth", "Tractor and trailer, for as much as a road can carry.", false, false, 1972, 9999, 16, 128 * K, 17 * K, 85, 320, 13800, 162, 48, 800, Cargo::Coal, 28, 8, ANY},

		{"Hazel", "Small tram with open ends and a bell.", true, true, 1892, 1934, 26, 72 * K, 8 * K, 35, 50, 9800, 92, 0, 760, Cargo::People, 40, 5, 0},
		{"Linden", "Tram with sliding doors.", true, true, 1926, 1974, 28, 104 * K, 10 * K, 55, 110, 16200, 140, 0, 820, Cargo::People, 78, 8, 0},
		{"Maple", "Tram with a joint. One cab: it needs a loop at the end.", true, false, 1954, 2002, 28, 148 * K, 13 * K, 65, 200, 24000, 196, 98, 820, Cargo::People, 124, 14, 0},
		{"Silver birch", "Long, low and quiet, with a cab at both ends.", true, true, 1990, 9999, 28, 226 * K, 15 * K, 80, 400, 34000, 270, 135, 870, Cargo::People, 176, 26, 0},
		{"Oak", "Goods tram, for industries beside the line.", true, true, 1900, 9999, 30, 96 * K, 10 * K, 40, 90, 13500, 130, 0, 800, Cargo::Goods, 20, 5, ANY},

		/* The toy world has its own, in the same balance. */
		{"Boot", "A bus with laces. The heel is the driver's seat.", false, false, 1904, 1955, 15, 40 * K, 8 * K, 44, 48, 4600, 88, 0, 690, Cargo::People, 28, 3, 0, TOY},
		{"Quack", "Yellow bus that waddles, but only on corners.", false, false, 1948, 1995, 16, 65 * K, 11 * K, 78, 120, 8500, 110, 0, 790, Cargo::People, 50, 6, 0, TOY},
		{"Roller skate", "Eight small wheels, low floor, quick doors.", false, false, 1985, 9999, 16, 97 * K, 12 * K, 90, 205, 11000, 120, 0, 850, Cargo::People, 66, 12, 0, TOY},
		{"Envelope", "Mail van. Close the flap before it rains.", false, false, 1905, 1960, 14, 34 * K, 7 * K, 48, 40, 2900, 64, 0, 700, Cargo::Mail, 31, 4, 0, TOY},
		{"Parcel", "Mail van, tied up with string.", false, false, 1955, 9999, 16, 56 * K, 9 * K, 92, 105, 4700, 78, 0, 820, Cargo::Mail, 56, 9, 0, TOY},
		{"Blocks", "Put together from blocks, and never quite finished.", false, false, 1906, 1960, 15, 42 * K, 8 * K, 40, 54, 4500, 78, 0, 700, Cargo::Buttons, 17, 5, ANY, TOY},
		{"Crayon", "A long truck that stays between the lines.", false, false, 1955, 9999, 16, 106 * K, 15 * K, 80, 260, 11500, 160, 48, 800, Cargo::Buttons, 46, 13, ANY, TOY},
		{"Centipede", "Tram with a joint and a head at both ends. Nobody has counted its feet.", true, true, 1892, 9999, 28, 150 * K, 12 * K, 55, 170, 22000, 196, 98, 820, Cargo::People, 112, 13, 0, TOY},
		{"Cotton reel", "Goods tram that rolls out its own thread.", true, true, 1900, 9999, 30, 96 * K, 10 * K, 42, 95, 13500, 130, 0, 800, Cargo::Yarn, 32, 8, ANY, TOY},
		{"Drum", "A toy drum on wheels. It leaves on the first beat.", false, false, 1942, 1985, 15, 66 * K, 11 * K, 58, 110, 6300, 84, 0, 770, Cargo::Buttons, 28, 8, ANY, TOY},
		{"Domino", "Long and dotted. It has never been knocked over.", false, false, 1985, 9999, 16, 128 * K, 16 * K, 95, 300, 9800, 116, 0, 830, Cargo::Buttons, 60, 17, ANY, TOY},
	};
	return all;
}

bool OnSale(const RoadModel &m, int32_t year, int climate) { return year >= m.from && year <= m.until && (m.climates >> climate & 1); }

int32_t RoomFor(const RoadModel &m, Cargo kind)
{
	if (!m.Takes(kind)) return 0;
	if (kind == m.load) return m.room;
	/* The same weight, but light things fill it before that. */
	return int32_t(std::clamp<int64_t>(int64_t(m.room) * SpecOf(m.load).kilograms / std::max(1, SpecOf(kind).kilograms), 1, m.room * 2));
}

int32_t AllowedReliability(const RoadModel &m, int32_t year, int32_t age)
{
	int64_t r = m.reliability * 1000;
	if (int young = year - m.from; young < TEETHING_YEARS && young >= 0) r = r * (750 + 250 * young / TEETHING_YEARS) / 1000;
	if (year > m.until) r -= std::min(year - m.until, 20) * 8000;
	if (age > m.life) r -= std::min<int64_t>(age - m.life, 12) * 50000;
	return int32_t(std::max<int64_t>(r, 150000));
}

} // namespace rv
