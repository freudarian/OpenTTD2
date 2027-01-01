// Riverfold: aircraft that can be bought. All names and numbers are chosen for Riverfold.
//
// An aircraft carries little and costs much, but it goes in a straight line over mountains and sea, faster than any train. So it earns
// with people, mail and valuables over long distances, and never with coal. The range grows from one valley to the whole of the largest
// map. The runway decides which airport is good enough.
#include "own.h"
#include "rv/map.h"
#include "rv/tuning.h"

namespace rv {

using namespace tune;

static constexpr uint32_t Looks(std::initializer_list<CargoLook> all) { uint32_t bits = 0; for (CargoLook l : all) bits |= 1u << int(l); return bits; }

const std::vector<PlaneModel> &OwnPlanes()
{
	constexpr int64_t K = 100000; // A thousand, in cents.
	constexpr uint8_t TOY = 1 << int(Climate::Toy);
	constexpr uint32_t CABIN = Looks({CargoLook::Bags, CargoLook::Safe}), FREIGHT = Looks({CargoLook::Bags, CargoLook::Safe, CargoLook::Crates, CargoLook::Containers});
	/* Name, about, type, years, life, price, a year of running, km/h, range, runway, length, wings, height, reliability, cargo, room, mail, loading, looks, noise, climates. */
	static const std::vector<PlaneModel> all{
		{"Dandelion", "Two wings, one propeller, and a lot of wind.", "small aircraft", 1924, 1952, 22, 60 * K, 9 * K, 150, 6000, 340, 120, 150, 45, 800, Cargo::People, 12, 4, 3, CABIN, 1},
		{"Lapwing", "Three propellers, and seats with cushions.", "airliner", 1933, 1962, 24, 135 * K, 17 * K, 220, 9000, 440, 190, 250, 60, 840, Cargo::People, 28, 8, 5, CABIN, 2},
		{"Curlew", "Two strong propellers. Lands almost anywhere.", "airliner", 1948, 1986, 26, 330 * K, 27 * K, 380, 14000, 600, 240, 300, 80, 880, Cargo::People, 56, 14, 8, CABIN, 3},
		{"Stork", "Loads through a wide door at the back.", "cargo aircraft", 1954, 1996, 28, 420 * K, 40 * K, 420, 16000, 740, 320, 400, 110, 870, Cargo::Goods, 34, 30, 6, FREIGHT, 5},
		{"Goldfinch", "Small and quick, for the first people in a hurry.", "jet", 1960, 1994, 24, 480 * K, 52 * K, 780, 16000, 750, 300, 270, 90, 870, Cargo::People, 78, 18, 10, CABIN, 7},
		{"Swan", "Four jets under long wings.", "jet", 1964, 1992, 26, 950 * K, 98 * K, 900, 32000, 1350, 460, 430, 130, 890, Cargo::People, 160, 40, 18, CABIN, 10},
		{"Arrowtail", "Faster than its own sound. Drinks like a whale.", "very fast jet", 1974, 2006, 24, 2400 * K, 260 * K, 2150, 40000, 1600, 600, 260, 120, 820, Cargo::People, 110, 20, 14, CABIN, 20},
		{"Wren", "Two quiet jets. The bus of the sky.", "jet", 1986, 2021, 28, 1050 * K, 88 * K, 850, 24000, 1050, 380, 340, 120, 930, Cargo::People, 170, 40, 22, CABIN, 5},
		{"Oriole", "Two rows of seats become ten.", "large jet", 1978, 2017, 28, 2300 * K, 190 * K, 920, 64000, 1600, 620, 580, 170, 910, Cargo::People, 390, 90, 34, CABIN, 11},
		{"Mastodon", "Opens its nose and swallows a whole warehouse.", "cargo jet", 1984, 2022, 30, 2500 * K, 210 * K, 860, 48000, 1640, 660, 600, 180, 900, Cargo::Goods, 170, 160, 24, FREIGHT, 13},
		{"Bumblebee", "Goes straight up. Two sit beside the pilot, six behind.", "helicopter", 1950, 1992, 20, 80 * K, 12 * K, 160, 5000, 0, 120, 110, 40, 800, Cargo::People, 9, 3, 3, CABIN, 3},
		{"Hoverfly", "Large helicopter for oil rigs and roofs.", "helicopter", 1982, 2026, 24, 260 * K, 27 * K, 260, 12000, 0, 190, 170, 55, 870, Cargo::People, 26, 8, 6, CABIN, 4},

		/* The toy world has its own, in the same balance. */
		{"Paper dart", "Fold along the line, then hold on to your hat.", "small aircraft", 1924, 1960, 22, 64 * K, 9 * K, 160, 6000, 340, 120, 110, 40, 800, Cargo::People, 12, 4, 3, CABIN, 1, TOY},
		{"Rubber band", "Twist it two hundred times and let go.", "airliner", 1935, 1985, 25, 210 * K, 21 * K, 290, 12000, 460, 190, 250, 60, 860, Cargo::People, 40, 10, 6, CABIN, 2, TOY},
		{"Pencil jet", "Sharp in front, with a rubber at the back for mistakes.", "jet", 1960, 9999, 27, 960 * K, 86 * K, 830, 32000, 1050, 380, 340, 120, 910, Cargo::People, 145, 36, 19, CABIN, 7, TOY},
		{"Piggy bank", "Opens below, so nobody needs a hammer.", "cargo aircraft", 1954, 9999, 29, 460 * K, 43 * K, 440, 24000, 740, 320, 400, 110, 880, Cargo::Moonberries, 36, 32, 7, FREIGHT, 5, TOY},
		{"Whirligig", "A helicopter from the end of a stick.", "helicopter", 1950, 9999, 22, 110 * K, 14 * K, 190, 7000, 0, 120, 110, 40, 830, Cargo::People, 12, 4, 4, CABIN, 3, TOY},

		/* Since version 48: between the older ones, and after them until the middle of the century. At the end, so that saves and pictures keep their numbers. */
		{"Sparrow", "Carries letters through wind and rain, with its pilot outside.", "mail plane", 1926, 1950, 21, 62 * K, 8 * K, 170, 8000, 340, 101, 135, 37, 790, Cargo::Mail, 30, 0, 4, 0, 1},
		{"Starling", "Two propellers and shiny skin. Lands on any meadow.", "airliner", 1937, 1974, 26, 160 * K, 17 * K, 300, 11000, 440, 197, 290, 52, 870, Cargo::People, 32, 10, 6, CABIN, 3},
		{"Pelican", "Opens its nose, so that a whole car can drive in.", "cargo aircraft", 1946, 1970, 26, 230 * K, 27 * K, 265, 9000, 600, 208, 329, 66, 830, Cargo::Goods, 20, 20, 4, FREIGHT, 4},
		{"Crane", "Four propellers, for the longest way.", "airliner", 1946, 1972, 25, 400 * K, 38 * K, 365, 26000, 740, 286, 358, 84, 850, Cargo::People, 74, 24, 9, CABIN, 6},
		{"Lark", "Propeller turbines. A coin stays on its edge on the table.", "airliner", 1953, 1990, 26, 410 * K, 35 * K, 500, 15000, 740, 261, 286, 82, 890, Cargo::People, 64, 18, 9, CABIN, 4},
		{"Mayfly", "Carries many people to rigs and roofs, above two boats for the worst day.", "helicopter", 1962, 1996, 22, 190 * K, 22 * K, 220, 8000, 0, 180, 190, 55, 840, Cargo::People, 24, 6, 5, CABIN, 4},
		{"Jackdaw", "Small, quick and discreet, for letters and everything that glitters.", "courier jet", 1965, 9999, 24, 170 * K, 21 * K, 830, 30000, 600, 148, 134, 40, 880, Cargo::Valuables, 14, 0, 6, CABIN, 4},
		{"Plover", "Needs hardly any runway, and no good weather.", "small airliner", 1966, 9999, 26, 105 * K, 11 * K, 310, 9000, 300, 158, 198, 59, 900, Cargo::People, 19, 6, 4, CABIN, 1},
		{"Sandpiper", "Two jets and short legs, for short ways.", "jet", 1968, 2000, 25, 660 * K, 66 * K, 850, 18000, 900, 305, 284, 113, 900, Cargo::People, 112, 28, 14, CABIN, 8},
		{"Bustard", "Two aisles, and a third engine in its tail.", "large jet", 1971, 2004, 27, 1600 * K, 138 * K, 880, 48000, 1400, 555, 474, 177, 895, Cargo::People, 270, 60, 26, CABIN, 12},
		{"Siskin", "Six blades on each side, and a small thirst.", "small airliner", 1989, 9999, 28, 420 * K, 28 * K, 510, 12000, 620, 272, 271, 77, 930, Cargo::People, 70, 18, 12, CABIN, 2},
		{"Martlet", "A jet for places where nobody expected one.", "small jet", 1992, 2020, 26, 360 * K, 34 * K, 790, 20000, 740, 268, 212, 62, 920, Cargo::People, 50, 14, 10, CABIN, 4},
		{"Toucan", "Two engines, and not a single window.", "cargo jet", 1995, 9999, 28, 1250 * K, 104 * K, 850, 36000, 1350, 549, 476, 159, 930, Cargo::Goods, 82, 80, 20, FREIGHT, 7},
		{"Condor", "Two enormous engines do the work of four.", "large jet", 1997, 2034, 29, 2000 * K, 150 * K, 900, 64000, 1500, 637, 600, 185, 940, Cargo::People, 330, 76, 32, CABIN, 9},
		{"Hawkmoth", "Fast and smooth, with its wheels tucked in.", "helicopter", 2003, 9999, 23, 165 * K, 15 * K, 300, 14000, 0, 167, 138, 50, 910, Cargo::People, 17, 5, 6, CABIN, 2},
		{"Merlin", "No seat in the middle, so everybody likes it.", "jet", 2004, 2040, 28, 640 * K, 50 * K, 830, 26000, 1000, 363, 287, 106, 940, Cargo::People, 104, 26, 18, CABIN, 4},
		{"Tern", "Woven and not riveted. Flies around the world on very little.", "large jet", 2011, 9999, 30, 1650 * K, 100 * K, 910, 64000, 1350, 570, 600, 170, 950, Cargo::People, 250, 58, 28, CABIN, 5},
		{"Marabou", "Takes the heaviest loads to the other end of the map.", "cargo jet", 2009, 9999, 30, 2350 * K, 176 * K, 900, 60000, 1550, 637, 600, 185, 940, Cargo::Goods, 160, 150, 28, FREIGHT, 9},
		{"Nightingale", "Large slow fans. Half as loud as the jets before it.", "jet", 2016, 9999, 29, 1120 * K, 72 * K, 835, 32000, 1000, 376, 358, 118, 950, Cargo::People, 180, 42, 26, CABIN, 3},
		{"Goldcrest", "Flies on batteries, and hums.", "electric aircraft", 2030, 9999, 26, 230 * K, 8 * K, 340, 6500, 560, 230, 300, 72, 940, Cargo::People, 30, 10, 9, CABIN, 1},
		{"Falcon", "Faster than its own sound, and polite enough to slow down over towns.", "very fast jet", 2032, 9999, 26, 1120 * K, 95 * K, 1800, 52000, 1550, 610, 320, 110, 890, Cargo::People, 80, 18, 14, CABIN, 11},
		{"Dove", "Nobody on board. It knows the way.", "pilotless cargo aircraft", 2033, 9999, 27, 330 * K, 14 * K, 480, 20000, 600, 210, 280, 72, 940, Cargo::Goods, 24, 24, 12, FREIGHT, 1},
		{"Hummingbird", "Goes up like a helicopter, and then tilts its rotors forward.", "tilting rotors", 2034, 9999, 24, 330 * K, 25 * K, 500, 24000, 0, 180, 236, 62, 900, Cargo::People, 24, 7, 8, CABIN, 3},
		{"Kingfisher", "Burns hydrogen, and leaves only water behind.", "hydrogen airliner", 2038, 9999, 29, 860 * K, 42 * K, 700, 22000, 900, 350, 350, 112, 940, Cargo::People, 140, 34, 22, CABIN, 2},
		{"Snowy owl", "All wing and no tail. Nobody hears it come.", "flying wing", 2042, 9999, 31, 1900 * K, 88 * K, 870, 64000, 1400, 420, 600, 140, 950, Cargo::People, 290, 70, 36, CABIN, 3},
		{"Partridge", "The Siskin without windows. It brings what has to be there tomorrow.", "cargo aircraft", 1997, 9999, 28, 340 * K, 26 * K, 490, 13000, 620, 272, 271, 77, 920, Cargo::Goods, 26, 26, 8, FREIGHT, 2},
	};
	return all;
}

bool OnSale(const PlaneModel &m, int32_t year, int climate) { return year >= m.from && year <= m.until && (m.climates >> climate & 1); }

int32_t RoomFor(const PlaneModel &m, Cargo kind)
{
	if (!m.Takes(kind)) return 0;
	if (kind == m.load) return m.room;
	return int32_t(std::clamp<int64_t>(int64_t(m.room) * SpecOf(m.load).kilograms / std::max(1, SpecOf(kind).kilograms), 1, m.room * 2));
}

int32_t AllowedReliability(const PlaneModel &m, int32_t year, int32_t age)
{
	int64_t r = m.reliability * 1000;
	if (int young = year - m.from; young < TEETHING_YEARS && young >= 0) r = r * (750 + 250 * young / TEETHING_YEARS) / 1000;
	if (year > m.until) r -= std::min(year - m.until, 20) * 8000;
	if (age > m.life) r -= std::min<int64_t>(age - m.life, 12) * 50000;
	return int32_t(std::max<int64_t>(r, 150000));
}

int32_t WorldSpeed(int32_t kmh, int32_t divide) { return kmh <= AIR_REAL ? kmh : AIR_REAL + (kmh - AIR_REAL) / std::max(divide, 1); }

} // namespace rv
