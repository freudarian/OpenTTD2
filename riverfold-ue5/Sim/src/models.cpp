// Riverfold: engines and wagons that can be bought. All names and numbers are chosen for Riverfold.
//
// The first train for coal, a Kestrel with 8 wagons, costs 600,000, carries 176 tonnes and runs for 80,000 a year.
// The test "firstline" of the economy needs that. Later models earn more for each metre of track, not for each cent.
#include "own.h"
#include "rv/map.h"
#include "rv/tuning.h"

namespace rv {

using namespace tune;

static constexpr uint32_t Looks(std::initializer_list<CargoLook> all) { uint32_t bits = 0; for (CargoLook l : all) bits |= 1u << int(l); return bits; }

const std::vector<TrainModel> &OwnTrains()
{
	constexpr int64_t K = 100000; // A thousand, in cents.
	constexpr Cargo NO = NOTHING;
	constexpr uint8_t TOY = 1 << int(Climate::Toy);
	constexpr uint32_t BOX = Looks({CargoLook::Bags, CargoLook::Crates, CargoLook::Sacks, CargoLook::Safe}), OPEN = Looks({CargoLook::Heap}), FLAT = Looks({CargoLook::Logs, CargoLook::Stack, CargoLook::Rolls, CargoLook::Containers});
	constexpr uint32_t TANK = Looks({CargoLook::Tank}), PEN = Looks({CargoLook::Animals}), HOPPER = Looks({CargoLook::Sacks});
	/* Name, about, engine, cab, years of sale, life, price, a year of running, km/h, kW, kN, tonnes, length, pivot, reliability, cargo, room, loading, looks, track, partner, climates. */
	static const std::vector<TrainModel> all{
		{"Kestrel", "Steam. Good at everything, best at nothing.", true, false, 1890, 1958, 24, 320 * K, 56 * K, 75, 450, 110, 62, 123, 39, 780, NO, 0, 0, 0, Rail::Plain, -1},
		{"Molehill", "Small steam engine for short lines and yards.", true, false, 1890, 1950, 26, 210 * K, 36 * K, 55, 260, 70, 38, 96, 26, 800, NO, 0, 0, 0, Rail::Plain, -1},
		{"Badger", "Heavy steam engine for long coal trains and steep hills.", true, false, 1922, 1965, 24, 480 * K, 82 * K, 65, 900, 210, 108, 192, 62, 760, NO, 0, 0, 0, Rail::Plain, -1},
		{"Marigold", "Fast steam engine for expresses.", true, false, 1931, 1966, 22, 560 * K, 90 * K, 125, 1200, 140, 118, 198, 66, 740, NO, 0, 0, 0, Rail::Plain, -1},
		{"Lantern", "Diesel railcar: carries people, and turns around quickly.", true, true, 1934, 1972, 22, 290 * K, 40 * K, 90, 220, 45, 34, 190, 65, 770, Cargo::People, 64, 8, 0, Rail::Plain, -1},
		{"Juniper", "Diesel with a cab at both ends, for all kinds of trains.", true, true, 1956, 1996, 25, 520 * K, 66 * K, 110, 950, 220, 76, 152, 48, 800, NO, 0, 0, 0, Rail::Plain, -1},
		{"Granite", "Very strong diesel for the heaviest trains.", true, true, 1964, 2012, 25, 780 * K, 94 * K, 100, 2200, 400, 122, 198, 66, 800, NO, 0, 0, 0, Rail::Plain, -1},
		{"Comet", "Fast diesel for expresses.", true, true, 1976, 2022, 22, 900 * K, 100 * K, 200, 1750, 150, 72, 178, 58, 790, NO, 0, 0, 0, Rail::Plain, -1},
		{"Tundra", "Modern diesel, strong and quiet.", true, true, 1998, 2042, 26, 1150 * K, 104 * K, 140, 3200, 480, 128, 200, 67, 860, NO, 0, 0, 0, Rail::Plain, -1},
		{"Breeze", "Two coaches with a cab at each end, always together.", true, true, 1988, 2026, 24, 420 * K, 38 * K, 150, 420, 60, 46, 198, 66, 850, Cargo::People, 76, 16, 0, Rail::Plain, 9},

		{"Coach", "Wooden seats, brass lamps.", false, false, 1890, 1955, 30, 45 * K, 4 * K, 90, 0, 0, 24, 187, 61, 1000, Cargo::People, 60, 6, 0, Rail::Plain, -1},
		{"Coal wagon", "For coal, ore, stone and sand.", false, false, 1890, 1962, 34, 35 * K, 3 * K, 75, 0, 0, 9, 104, 29, 1000, Cargo::Coal, 22, 6, OPEN, Rail::Plain, -1},
		{"Grain wagon", "High sides, and a cover against the rain.", false, false, 1890, 1962, 34, 36 * K, 3 * K, 75, 0, 0, 10, 116, 35, 1000, Cargo::Grain, 22, 6, HOPPER, Rail::Plain, -1},
		{"Van", "Closed and dry, for mail, food and goods.", false, false, 1890, 1960, 32, 38 * K, 3 * K, 80, 0, 0, 11, 110, 32, 1000, Cargo::Goods, 18, 4, BOX, Rail::Plain, -1},
		{"Flat wagon", "For wood, steel and everything long.", false, false, 1890, 1962, 34, 32 * K, 3 * K, 75, 0, 0, 8, 120, 38, 1000, Cargo::Wood, 22, 5, FLAT, Rail::Plain, -1},
		{"Tank wagon", "For everything that flows.", false, false, 1890, 1964, 32, 42 * K, 4 * K, 75, 0, 0, 11, 104, 29, 1000, Cargo::Oil, 21, 7, TANK, Rail::Plain, -1},
		{"Cattle wagon", "Fresh air and straw.", false, false, 1890, 1968, 30, 34 * K, 3 * K, 75, 0, 0, 10, 110, 32, 1000, Cargo::Animals, 20, 4, PEN, Rail::Plain, -1},

		{"Panorama coach", "Large windows and soft seats.", false, false, 1952, 1998, 30, 78 * K, 6 * K, 160, 0, 0, 32, 198, 66, 1000, Cargo::People, 72, 10, 0, Rail::Plain, -1},
		{"Steel hopper", "Opens below, so it is empty in a moment.", false, false, 1958, 2010, 34, 66 * K, 5 * K, 100, 0, 0, 18, 140, 46, 1000, Cargo::Coal, 46, 14, OPEN, Rail::Plain, -1},
		{"Grain hopper", "Round roof, large mouth.", false, false, 1960, 2012, 34, 68 * K, 5 * K, 100, 0, 0, 18, 150, 50, 1000, Cargo::Grain, 46, 14, HOPPER, Rail::Plain, -1},
		{"Sliding van", "Walls that slide away for quick loading.", false, false, 1957, 2008, 32, 72 * K, 5 * K, 110, 0, 0, 19, 160, 53, 1000, Cargo::Goods, 38, 9, BOX, Rail::Plain, -1},
		{"Long flat", "For wood, steel and containers.", false, false, 1959, 2008, 34, 60 * K, 5 * K, 110, 0, 0, 16, 180, 60, 1000, Cargo::Wood, 48, 12, FLAT, Rail::Plain, -1},
		{"Long tank", "Shiny outside, spotless inside.", false, false, 1961, 2011, 32, 80 * K, 6 * K, 105, 0, 0, 20, 150, 50, 1000, Cargo::Oil, 46, 15, TANK, Rail::Plain, -1},
		{"Straw car", "Two floors for animals.", false, false, 1964, 2014, 30, 62 * K, 5 * K, 105, 0, 0, 17, 160, 53, 1000, Cargo::Animals, 42, 9, PEN, Rail::Plain, -1},
		{"Swift coach", "Quiet, cool, and quick at the doors.", false, false, 1992, 9999, 28, 140 * K, 9 * K, 200, 0, 0, 36, 198, 66, 1000, Cargo::People, 82, 18, 0, Rail::Plain, -1},

		{"Bluebell", "Electric. Pulls hard and gets going quickly. Needs wires.", true, true, 1928, 1975, 32, 540 * K, 44 * K, 100, 1300, 200, 82, 148, 46, 830, NO, 0, 0, 0, Rail::Electric, -1, 15},
		{"Thistle", "Heavy electric engine for mountains. Needs wires.", true, true, 1953, 2005, 32, 860 * K, 62 * K, 120, 3600, 390, 112, 184, 60, 840, NO, 0, 0, 0, Rail::Electric, -1, 15},
		{"Larkspur", "Fast electric engine for expresses. Needs wires.", true, true, 1974, 2012, 30, 1240 * K, 78 * K, 220, 5200, 270, 84, 180, 58, 860, NO, 0, 0, 0, Rail::Electric, -1, 15},

		/* A monorail train sits on a beam. Its wagons are short of nothing but patience: freight goes at half the speed of people. */
		{"Heron", "Monorail for expresses, on rubber tyres. Climbs well.", true, true, 1984, 2019, 26, 1580 * K, 112 * K, 260, 4600, 300, 58, 186, 62, 830, NO, 0, 0, 0, Rail::Monorail, -1, 15},
		{"Buffalo", "Strong monorail for heavy goods.", true, true, 1988, 9999, 28, 1720 * K, 118 * K, 180, 6000, 480, 88, 194, 65, 840, NO, 0, 0, 0, Rail::Monorail, -1, 15},
		{"Damselfly", "Two monorail coaches with a cab at each end, always together.", true, true, 1991, 9999, 25, 760 * K, 54 * K, 220, 1500, 120, 40, 198, 66, 850, Cargo::People, 80, 22, 0, Rail::Monorail, 30, 15},
		{"Peregrine", "The fastest monorail, with a long nose.", true, true, 2003, 9999, 26, 2150 * K, 132 * K, 320, 7400, 330, 62, 198, 66, 850, NO, 0, 0, 0, Rail::Monorail, -1, 15},
		{"Beam coach", "Rides high, with a view over the hedges.", false, false, 1984, 9999, 28, 190 * K, 11 * K, 320, 0, 0, 30, 198, 66, 1000, Cargo::People, 86, 22, 0, Rail::Monorail, -1, 15},
		{"Beam hopper", "Two tubs, one on each side of the beam.", false, false, 1988, 9999, 32, 98 * K, 7 * K, 180, 0, 0, 17, 150, 50, 1000, Cargo::Coal, 50, 18, OPEN, Rail::Monorail, -1, 15},
		{"Beam silo", "For grain and everything that must stay dry.", false, false, 1988, 9999, 32, 100 * K, 7 * K, 180, 0, 0, 17, 160, 53, 1000, Cargo::Grain, 50, 18, HOPPER, Rail::Monorail, -1, 15},
		{"Beam van", "For mail, food and goods in a hurry.", false, false, 1984, 9999, 30, 110 * K, 7 * K, 260, 0, 0, 18, 170, 56, 1000, Cargo::Goods, 42, 13, BOX, Rail::Monorail, -1, 15},
		{"Beam flat", "For wood, steel and containers.", false, false, 1988, 9999, 32, 92 * K, 7 * K, 180, 0, 0, 15, 180, 60, 1000, Cargo::Wood, 52, 16, FLAT, Rail::Monorail, -1, 15},
		{"Beam tank", "A long tank that hangs low.", false, false, 1988, 9999, 32, 112 * K, 8 * K, 180, 0, 0, 19, 160, 53, 1000, Cargo::Oil, 50, 19, TANK, Rail::Monorail, -1, 15},
		{"Beam stable", "Soft springs, so the animals sleep.", false, false, 1988, 9999, 30, 96 * K, 7 * K, 180, 0, 0, 16, 170, 56, 1000, Cargo::Animals, 46, 12, PEN, Rail::Monorail, -1, 15},

		/* Maglev: nothing touches the track. Dear to buy, nothing wears out, and faster than any wheel. */
		{"Moonbeam", "Maglev for expresses. Floats a hand above its track.", true, true, 2010, 9999, 30, 2900 * K, 165 * K, 430, 11000, 420, 54, 196, 66, 860, NO, 0, 0, 0, Rail::Maglev, -1, 15},
		{"Whisper", "Two floating coaches with a cab at each end, always together.", true, true, 2014, 9999, 28, 1350 * K, 78 * K, 360, 3600, 170, 38, 198, 66, 870, Cargo::People, 84, 28, 0, Rail::Maglev, 40, 15},
		{"Glacier", "Maglev for heavy goods. Slow to look at, hard to stop.", true, true, 2016, 9999, 30, 3100 * K, 172 * K, 280, 13000, 640, 82, 198, 66, 870, NO, 0, 0, 0, Rail::Maglev, -1, 15},
		{"Meteor", "The fastest thing on the ground.", true, true, 2029, 9999, 30, 3900 * K, 195 * K, 500, 16500, 480, 56, 198, 66, 880, NO, 0, 0, 0, Rail::Maglev, -1, 15},
		{"Glide coach", "So smooth that a coin stays on its edge.", false, false, 2010, 9999, 30, 270 * K, 14 * K, 500, 0, 0, 26, 198, 66, 1000, Cargo::People, 90, 28, 0, Rail::Maglev, -1, 15},
		{"Glide hopper", "Closed above, so that nothing blows away.", false, false, 2016, 9999, 34, 150 * K, 9 * K, 280, 0, 0, 14, 160, 53, 1000, Cargo::Coal, 54, 24, OPEN, Rail::Maglev, -1, 15},
		{"Glide silo", "For grain, and as clean as a kitchen.", false, false, 2016, 9999, 34, 152 * K, 9 * K, 280, 0, 0, 14, 170, 56, 1000, Cargo::Grain, 54, 24, HOPPER, Rail::Maglev, -1, 15},
		{"Glide van", "For mail, food and goods that cannot wait.", false, false, 2010, 9999, 32, 165 * K, 9 * K, 430, 0, 0, 15, 180, 60, 1000, Cargo::Goods, 46, 18, BOX, Rail::Maglev, -1, 15},
		{"Glide flat", "For wood, steel and containers, under a hood.", false, false, 2016, 9999, 34, 145 * K, 9 * K, 280, 0, 0, 13, 190, 63, 1000, Cargo::Wood, 56, 22, FLAT, Rail::Maglev, -1, 15},
		{"Glide tank", "Round and shiny as a drop.", false, false, 2016, 9999, 34, 170 * K, 10 * K, 280, 0, 0, 16, 170, 56, 1000, Cargo::Oil, 54, 26, TANK, Rail::Maglev, -1, 15},
		{"Glide stable", "Straw, warm air and no bumps.", false, false, 2016, 9999, 32, 148 * K, 9 * K, 280, 0, 0, 13, 180, 60, 1000, Cargo::Animals, 50, 16, PEN, Rail::Maglev, -1, 15},

		/* The toy world has its own, in the same balance. Each has to last longer, because there are fewer. Wires, beams and magnets are the same everywhere. */
		{"Teapot", "Whistles when the water boils. Good at everything.", true, false, 1890, 1962, 24, 310 * K, 54 * K, 75, 460, 112, 60, 120, 38, 790, NO, 0, 0, 0, Rail::Plain, -1, TOY},
		{"Tick-Tock", "Wound up with a key, and off it goes.", true, false, 1928, 1980, 23, 490 * K, 80 * K, 110, 950, 145, 84, 140, 44, 770, NO, 0, 0, 0, Rail::Plain, -1, TOY},
		{"Nutcracker", "Strong jaws and a straight back, for the heaviest trains.", true, false, 1956, 2012, 25, 700 * K, 86 * K, 95, 1900, 370, 110, 160, 50, 800, NO, 0, 0, 0, Rail::Plain, -1, TOY},
		{"Zipper", "Opens the land in one pull. A cab at both ends.", true, true, 1986, 9999, 25, 1050 * K, 102 * K, 190, 2700, 380, 90, 180, 58, 850, NO, 0, 0, 0, Rail::Plain, -1, TOY},

		{"Biscuit coach", "Crisp outside, soft seats inside.", false, false, 1890, 1960, 30, 44 * K, 4 * K, 90, 0, 0, 22, 160, 53, 1000, Cargo::People, 52, 6, 0, Rail::Plain, -1, TOY},
		{"Button tub", "For buttons, and everything else that rolls away.", false, false, 1890, 1960, 34, 35 * K, 3 * K, 75, 0, 0, 9, 104, 29, 1000, Cargo::Buttons, 44, 12, OPEN, Rail::Plain, -1, TOY},
		{"Toy chest", "Closed and dry, for moonberries, jam, plush friends and mail.", false, false, 1890, 1960, 32, 38 * K, 3 * K, 80, 0, 0, 11, 110, 32, 1000, Cargo::Moonberries, 24, 6, BOX, Rail::Plain, -1, TOY},
		{"Tray", "For yarn, kites and everything long.", false, false, 1890, 1960, 34, 32 * K, 3 * K, 75, 0, 0, 8, 120, 38, 1000, Cargo::Yarn, 55, 12, FLAT, Rail::Plain, -1, TOY},
		{"Paint pots", "Three pots with lids. Most of them fit.", false, false, 1890, 1960, 32, 42 * K, 4 * K, 75, 0, 0, 11, 104, 29, 1000, Cargo::Paint, 23, 8, TANK, Rail::Plain, -1, TOY},

		{"Cream coach", "Soft all the way through, with large windows.", false, false, 1955, 9999, 29, 96 * K, 7 * K, 190, 0, 0, 33, 198, 66, 1000, Cargo::People, 76, 13, 0, Rail::Plain, -1, TOY},
		{"Big button tub", "Tips over, and is empty in a moment.", false, false, 1955, 9999, 34, 67 * K, 5 * K, 100, 0, 0, 18, 150, 50, 1000, Cargo::Buttons, 92, 28, OPEN, Rail::Plain, -1, TOY},
		{"Treasure chest", "A long box with four locks and no keys.", false, false, 1955, 9999, 32, 72 * K, 5 * K, 110, 0, 0, 19, 160, 53, 1000, Cargo::Moonberries, 63, 15, BOX, Rail::Plain, -1, TOY},
		{"Long tray", "Room for the longest kite tail.", false, false, 1955, 9999, 34, 60 * K, 5 * K, 110, 0, 0, 16, 180, 60, 1000, Cargo::Yarn, 120, 30, FLAT, Rail::Plain, -1, TOY},
		{"Paint barrels", "Two colours at once, never mixed.", false, false, 1955, 9999, 32, 80 * K, 6 * K, 105, 0, 0, 20, 150, 50, 1000, Cargo::Paint, 51, 17, TANK, Rail::Plain, -1, TOY},

		/* Since version 48, at the end, so that saves and pictures keep their numbers. */
		{"Primrose", "Two electric coaches with a cab at each end, always together. Needs wires.", true, true, 1984, 9999, 28, 520 * K, 30 * K, 150, 1200, 100, 44, 198, 66, 870, Cargo::People, 78, 20, 0, Rail::Electric, 64, 15},
		{"Foxglove", "Electric, for fast coaches by day and heavy goods by night. Needs wires.", true, true, 1996, 9999, 32, 1120 * K, 66 * K, 200, 6400, 320, 86, 192, 62, 900, NO, 0, 0, 0, Rail::Electric, -1, 15},
		{"Gentian", "Very fast, with a nose like a bird. Needs wires.", true, true, 2002, 9999, 30, 1700 * K, 96 * K, 280, 8000, 250, 78, 198, 66, 890, NO, 0, 0, 0, Rail::Electric, -1, 15},
		{"Edelweiss", "Pulls a mountain over a mountain. Needs wires.", true, true, 2014, 9999, 34, 1380 * K, 74 * K, 140, 9000, 560, 132, 200, 67, 910, NO, 0, 0, 0, Rail::Electric, -1, 15},
		{"Clover", "Two coaches that run on hydrogen, and leave only steam behind.", true, true, 2018, 9999, 28, 560 * K, 24 * K, 140, 700, 90, 48, 198, 66, 900, Cargo::People, 82, 20, 0, Rail::Plain, 68},
		{"Aspen", "Hydrogen and batteries, for lines without wires.", true, true, 2031, 9999, 30, 1300 * K, 62 * K, 160, 4200, 480, 124, 200, 67, 920, NO, 0, 0, 0, Rail::Plain, -1},
		{"Arrow coach", "Pressed tight, so that tunnels do not hurt the ears.", false, false, 2002, 9999, 30, 190 * K, 11 * K, 280, 0, 0, 34, 198, 66, 1000, Cargo::People, 84, 22, 0, Rail::Plain, -1},
		{"Quick hopper", "Empties itself while it rolls, and runs faster than any before.", false, false, 2000, 9999, 36, 90 * K, 6 * K, 120, 0, 0, 19, 150, 50, 1000, Cargo::Coal, 52, 22, OPEN, Rail::Plain, -1},
		{"Quick silo", "For grain. A pipe takes it out without a crumb.", false, false, 2002, 9999, 36, 92 * K, 6 * K, 120, 0, 0, 19, 160, 53, 1000, Cargo::Grain, 52, 22, HOPPER, Rail::Plain, -1},
		{"Quick van", "High and smooth, with walls that vanish.", false, false, 1998, 9999, 34, 98 * K, 6 * K, 140, 0, 0, 21, 180, 60, 1000, Cargo::Goods, 42, 15, BOX, Rail::Plain, -1},
		{"Quick flat", "Low and light, for containers, wood and steel.", false, false, 1998, 9999, 36, 84 * K, 6 * K, 140, 0, 0, 17, 196, 65, 1000, Cargo::Wood, 54, 20, FLAT, Rail::Plain, -1},
		{"Quick tank", "Wide and low, and never in a hurry to leak.", false, false, 2001, 9999, 34, 108 * K, 7 * K, 120, 0, 0, 21, 165, 55, 1000, Cargo::Oil, 52, 24, TANK, Rail::Plain, -1},
		{"Quick stable", "Water, fans and straw on both floors.", false, false, 2004, 9999, 32, 86 * K, 6 * K, 120, 0, 0, 18, 170, 56, 1000, Cargo::Animals, 47, 15, PEN, Rail::Plain, -1},
	};
	return all;
}

const Ride &RideOf(Rail needs)
{
	const Rail like = SpecOf(needs).like;
	return like == Rail::Monorail ? ON_BEAM : like == Rail::Maglev ? ON_MAGNETS : ON_RAILS;
}

bool OnSale(const TrainModel &m, int32_t year, int climate) { return year >= m.from && year <= m.until && (m.climates >> climate & 1); }

int32_t RoomFor(const TrainModel &m, Cargo kind)
{
	if (m.room == 0 || !m.Takes(kind)) return 0;
	if (kind == m.load) return m.room;
	/* The same weight, but light things fill it before that. */
	return int32_t(std::clamp<int64_t>(int64_t(m.room) * SpecOf(m.load).kilograms / std::max(1, SpecOf(kind).kilograms), 1, m.room * 2));
}

int32_t AllowedReliability(const TrainModel &m, int32_t year, int32_t age)
{
	int64_t r = m.reliability * 1000;
	if (int young = year - m.from; young < TEETHING_YEARS && young >= 0 && m.from > 1900) r = r * (750 + 250 * young / TEETHING_YEARS) / 1000;
	if (year > m.until) r -= std::min(year - m.until, 20) * 8000;       // Nobody makes parts for it any more.
	if (age > m.life) r -= std::min<int64_t>(age - m.life, 12) * 40000;
	return int32_t(std::max<int64_t>(r, 150000));
}

void RealTrain::Refresh()
{
	Made m;
	m.kmh = m.engine_kmh = 9999;
	int64_t kilograms = 0;
	for (const RailCar &c : this->cars) {
		const TrainModel &x = TrainModels()[c.model];
		m.length += x.length / 10.0;
		kilograms += x.tonnes * 1000;
		if (x.kmh > 0) m.kmh = std::min(m.kmh, x.kmh);
		if (x.kmh > 0 && x.engine) m.engine_kmh = std::min(m.engine_kmh, x.kmh);
		m.power += x.power; m.pull += x.pull;
		if (&c == &this->cars.front() || Carries(x.needs, m.needs)) m.needs = x.needs; // All were bought on one track, so one of them asks the most.
	}
	for (const Hold &h : this->holds) for (const Packet &p : h.load.packets) kilograms += int64_t(p.amount) * SpecOf(p.kind).kilograms;
	m.mass = double(kilograms);
	if (!this->cars.empty()) {
		/* A driver at both ends: an engine there that looks outwards, or one with two cabs. */
		auto cab = [](const RailCar &c, bool outwards) { const TrainModel &x = TrainModels()[c.model]; return x.engine && (x.cab || outwards); };
		m.cab = cab(this->cars.front(), !this->cars.front().turned) && cab(this->cars.back(), this->cars.back().turned);
	}
	this->made = m;
	this->kmh = m.kmh;
}

std::string RealTrain::WhyNot() const
{
	if (this->cars.empty()) return "This train is empty.";
	for (const RailCar &c : this->cars) if (TrainModels()[c.model].engine) return this->made.length > TRAIN_LONGEST + 0.05 ? "This train is too long." : "";
	return "This train has no engine.";
}

} // namespace rv
