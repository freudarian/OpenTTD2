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
		{"Wren", "Two quiet jets. The bus of the sky.", "jet", 1986, 9999, 28, 1050 * K, 88 * K, 850, 24000, 1050, 380, 340, 120, 930, Cargo::People, 170, 40, 22, CABIN, 5},
		{"Oriole", "Two rows of seats become ten.", "large jet", 1978, 9999, 28, 2300 * K, 190 * K, 920, 64000, 1600, 620, 580, 170, 910, Cargo::People, 390, 90, 34, CABIN, 11},
		{"Mastodon", "Opens its nose and swallows a whole warehouse.", "cargo jet", 1984, 9999, 30, 2500 * K, 210 * K, 860, 48000, 1640, 660, 600, 180, 900, Cargo::Goods, 170, 160, 24, FREIGHT, 13},
		{"Bumblebee", "Goes straight up. Two sit beside the pilot, six behind.", "helicopter", 1950, 1992, 20, 80 * K, 12 * K, 160, 5000, 0, 120, 110, 40, 800, Cargo::People, 9, 3, 3, CABIN, 3},
		{"Hoverfly", "Large helicopter for oil rigs and roofs.", "helicopter", 1982, 9999, 24, 260 * K, 27 * K, 260, 12000, 0, 190, 170, 55, 870, Cargo::People, 26, 8, 6, CABIN, 4},

		/* The toy world has its own, in the same balance. */
		{"Paper dart", "Fold along the line, then hold on to your hat.", "small aircraft", 1924, 1960, 22, 64 * K, 9 * K, 160, 6000, 340, 120, 110, 40, 800, Cargo::People, 12, 4, 3, CABIN, 1, TOY},
		{"Rubber band", "Twist it two hundred times and let go.", "airliner", 1935, 1985, 25, 210 * K, 21 * K, 290, 12000, 460, 190, 250, 60, 860, Cargo::People, 40, 10, 6, CABIN, 2, TOY},
		{"Pencil jet", "Sharp in front, with a rubber at the back for mistakes.", "jet", 1960, 9999, 27, 960 * K, 86 * K, 830, 32000, 1050, 380, 340, 120, 910, Cargo::People, 145, 36, 19, CABIN, 7, TOY},
		{"Piggy bank", "Opens below, so nobody needs a hammer.", "cargo aircraft", 1954, 9999, 29, 460 * K, 43 * K, 440, 24000, 740, 320, 400, 110, 880, Cargo::Moonberries, 36, 32, 7, FREIGHT, 5, TOY},
		{"Whirligig", "A helicopter from the end of a stick.", "helicopter", 1950, 9999, 22, 110 * K, 14 * K, 190, 7000, 0, 120, 110, 40, 830, Cargo::People, 12, 4, 4, CABIN, 3, TOY},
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
