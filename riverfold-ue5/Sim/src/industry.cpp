// Riverfold: kinds of industries, chains, and where they can stand.
#include "own.h"
#include "rv/airfield.h"
#include "rv/hinder.h"
#include "rv/station.h"
#include "rv/tuning.h"

namespace rv {

/* ---------------------------------------------------------------- Kinds */

/*
 * Amounts: a mine makes 100 tonnes in a month, which three or four early trains carry over 5 km. Factories and users can
 * work about four times as fast as one producer, so one of them serves a whole district. The product of a factory
 * weighs less than its supplies but pays more for each unit.
 */
const WorksSpec &OwnWorks(Works kind)
{
	using C = Cargo;
	using P = PartKind;
	constexpr auto MAKE = WorksClass::Producer;
	constexpr auto WORK = WorksClass::Factory;
	constexpr auto USE = WorksClass::User;
	constexpr uint8_t M = 1, N = 2, S = 4, T = 8;
	constexpr int64_t MILLION = 100000000;
	static const WorksSpec specs[WORKS] = {
		{"coal mine", MAKE, M | N, Siting::Hills, 55, 40, 10, 26 * MILLION, {{{}, {{C::Coal, 1}}, 100}}, {{P::Headframe, 1, 9, 9, 24}, {P::Hall, 1, 26, 14, 10}, {P::Heap, 2, 18, 18, 7}, {P::Belt, 1, 24, 3, 9}, {P::Shed, 2, 10, 7, 5}, {P::Chimney, 1, 4, 4, 26}}, 0},
		{"iron ore mine", MAKE, M, Siting::Hills, 55, 45, 7, 26 * MILLION, {{{}, {{C::IronOre, 1}}, 90}}, {{P::Headframe, 1, 9, 9, 20}, {P::Hall, 1, 24, 16, 11}, {P::Heap, 2, 20, 16, 6}, {P::Crane, 1, 6, 6, 18}, {P::Shed, 2, 9, 7, 5}, {}}, 0},
		{"quarry", MAKE, M | N, Siting::Hills, 60, 50, 5, 18 * MILLION, {{{}, {{C::Stone, 1}}, 110}}, {{P::Yard, 1, 44, 36, 0}, {P::Crane, 1, 6, 6, 16}, {P::Belt, 1, 26, 3, 8}, {P::Heap, 2, 14, 14, 6}, {P::Shed, 1, 10, 7, 5}, {}}, 0},
		{"forest", MAKE, M | N, Siting::Woods, 70, 60, 8, 16 * MILLION, {{{}, {{C::Wood, 1}}, 80}}, {{P::Shed, 2, 12, 8, 5}, {P::Yard, 1, 24, 16, 0}, {P::Heap, 2, 12, 6, 3}, {P::Crane, 1, 5, 5, 9}, {}, {}}, 0},
		{"farm", MAKE, M | N | S, Siting::Farmland, 42, 36, 11, 14 * MILLION, {{{}, {{C::Grain, 1}}, 60}, {{}, {{C::Animals, 1}}, 45}}, {{P::Barn, 2, 22, 12, 9}, {P::Office, 1, 12, 9, 7}, {P::Silo, 2, 6, 6, 13}, {P::Yard, 1, 18, 14, 0}, {P::Shed, 1, 10, 7, 4}, {}}, 18},
		{"fishing ground", MAKE, M | N | S, Siting::Shore, 40, 26, 3, 14 * MILLION, {{{}, {{C::Fish, 1}}, 55}}, {{P::Shed, 3, 11, 8, 6}, {P::Yard, 1, 20, 12, 0}, {P::Crane, 1, 4, 4, 8}, {}, {}, {}}, 0},
		{"oil field", MAKE, M | N | S, Siting::Wells, 55, 45, 5, 32 * MILLION, {{{}, {{C::Oil, 1}}, 110}}, {{P::Pump, 4, 9, 4, 8}, {P::Tank, 2, 12, 12, 9}, {P::Shed, 1, 10, 7, 5}, {}, {}, {}}, 0},

		{"power station", USE, M | N, Siting::AwayFromHouses, 70, 50, 6, 20 * MILLION, {{{{C::Coal, 1}}, {}, 420}}, {{P::Hall, 1, 46, 24, 22}, {P::Chimney, 2, 6, 6, 60}, {P::Cooler, 1, 28, 28, 42}, {P::Heap, 1, 24, 18, 7}, {P::Belt, 1, 28, 3, 12}, {P::Office, 1, 14, 9, 8}}, 0},
		{"steelworks", WORK, M, Siting::Flat, 80, 55, 4, 24 * MILLION, {{{{C::IronOre, 3}, {C::Coal, 2}}, {{C::Steel, 3}}, 110}}, {{P::Hall, 2, 52, 24, 18}, {P::Tower, 1, 14, 14, 36}, {P::Chimney, 2, 5, 5, 44}, {P::Heap, 2, 20, 14, 6}, {P::Crane, 1, 8, 8, 22}, {P::Office, 1, 14, 9, 8}}, 0},
		{"sawmill", WORK, M, Siting::Flat, 48, 36, 5, 14 * MILLION, {{{{C::Wood, 4}}, {{C::Planks, 3}}, 85}}, {{P::Hall, 1, 32, 16, 9}, {P::Yard, 1, 24, 18, 0}, {P::Heap, 2, 12, 6, 3}, {P::Chimney, 1, 3, 3, 18}, {P::Shed, 1, 10, 7, 5}, {}}, 0},
		{"mill", WORK, M | N | S, Siting::NearWater, 38, 28, 5, 13 * MILLION, {{{{C::Grain, 5}}, {{C::Food, 4}}, 55}}, {{P::Hall, 1, 26, 15, 17}, {P::Silo, 3, 7, 7, 18}, {P::Chimney, 1, 4, 4, 24}, {P::Shed, 1, 12, 8, 5}, {P::Yard, 1, 14, 10, 0}, {}}, 0},
		{"food works", WORK, M | N | S, Siting::Flat, 50, 38, 5, 16 * MILLION, {{{{C::Animals, 5}}, {{C::Food, 2}}, 45}, {{{C::Fish, 4}}, {{C::Food, 3}}, 60}, {{{C::Fruit, 5}}, {{C::Food, 4}}, 60}}, {{P::Hall, 2, 34, 18, 10}, {P::Chimney, 1, 4, 4, 22}, {P::Tank, 1, 8, 8, 10}, {P::Office, 1, 12, 9, 7}, {P::Yard, 1, 18, 14, 0}, {}}, 0},
		{"refinery", WORK, M | N | S, Siting::NearWater, 85, 60, 3, 30 * MILLION, {{{{C::Oil, 10}}, {{C::Fuel, 6}, {C::Chemicals, 3}}, 42}}, {{P::Tower, 3, 7, 7, 34}, {P::Tank, 4, 18, 18, 12}, {P::Chimney, 1, 4, 4, 48}, {P::Hall, 1, 26, 14, 9}, {P::Office, 1, 14, 9, 8}, {}}, 0},
		{"factory", WORK, M, Siting::Flat, 65, 45, 5, 22 * MILLION, {{{{C::Steel, 2}}, {{C::Goods, 3}}, 110}, {{{C::Planks, 2}}, {{C::Goods, 3}}, 90}, {{{C::Chemicals, 2}}, {{C::Goods, 3}}, 80}}, {{P::Hall, 2, 44, 24, 13}, {P::Chimney, 2, 4, 4, 32}, {P::Office, 1, 18, 10, 11}, {P::Yard, 1, 22, 16, 0}, {P::Crane, 1, 6, 6, 12}, {}}, 0},
		{"building yard", USE, M | N, Siting::Flat, 48, 38, 3, 12 * MILLION, {{{{C::Planks, 1}}, {}, 160}, {{{C::Stone, 1}}, {}, 300}, {{{C::Steel, 1}}, {}, 160}}, {{P::Yard, 1, 34, 24, 0}, {P::Crane, 1, 7, 7, 26}, {P::Shed, 2, 14, 9, 6}, {P::Heap, 2, 10, 10, 4}, {P::Office, 1, 10, 8, 6}, {}}, 0},
		{"export port", USE, M | N | S, Siting::Shore, 75, 38, 2, 28 * MILLION, {{{{C::Goods, 1}}, {}, 260}, {{{C::Grain, 1}}, {}, 260}, {{{C::Steel, 1}}, {}, 200}, {{{C::Chemicals, 1}}, {}, 200}}, {{P::Crane, 2, 10, 10, 30}, {P::Hall, 1, 40, 18, 11}, {P::Yard, 1, 36, 20, 0}, {P::Silo, 2, 8, 8, 20}, {P::Office, 1, 12, 9, 9}, {}}, 0},
		{"bank", USE, M | N | S, Siting::InTown, 13, 11, 3, 12 * MILLION, {{{{C::Valuables, 1}}, {}, 60}, {{}, {{C::Valuables, 1}}, 9}, {{{C::Gold, 1}}, {}, 80}, {{{C::Gems, 1}}, {}, 80}}, {{P::Office, 1, 20, 16, 16}, {}, {}, {}, {}, {}}, 0},

		{"paper works", WORK, N, Siting::NearWater, 60, 42, 5, 20 * MILLION, {{{{C::Wood, 4}}, {{C::Paper, 3}}, 85}}, {{P::Hall, 2, 40, 18, 12}, {P::Chimney, 1, 5, 5, 36}, {P::Tank, 2, 9, 9, 9}, {P::Heap, 2, 14, 7, 4}, {P::Office, 1, 12, 9, 7}, {}}, 0},
		{"printing works", WORK, N, Siting::Flat, 42, 32, 4, 17 * MILLION, {{{{C::Paper, 2}}, {{C::Goods, 3}}, 110}, {{{C::Chemicals, 2}}, {{C::Goods, 3}}, 80}}, {{P::Hall, 1, 38, 20, 11}, {P::Office, 1, 18, 10, 13}, {P::Chimney, 1, 4, 4, 20}, {P::Yard, 1, 14, 12, 0}, {}, {}}, 0},
		{"gold mine", MAKE, N, Siting::Hills, 42, 34, 3, 30 * MILLION, {{{}, {{C::Gold, 1}}, 26}}, {{P::Headframe, 1, 8, 8, 17}, {P::Hall, 1, 18, 12, 8}, {P::Heap, 1, 14, 12, 5}, {P::Pond, 1, 14, 10, 0}, {P::Shed, 1, 9, 6, 4}, {}}, 0},

		{"fruit farm", MAKE, S, Siting::Warm, 40, 34, 7, 14 * MILLION, {{{}, {{C::Fruit, 1}}, 75}}, {{P::Shed, 2, 16, 10, 6}, {P::Office, 1, 12, 9, 6}, {P::Yard, 1, 16, 12, 0}, {P::Tank, 1, 5, 5, 7}, {}, {}}, 16},
		{"copper ore mine", MAKE, S, Siting::Hills, 55, 42, 7, 26 * MILLION, {{{}, {{C::CopperOre, 1}}, 90}}, {{P::Headframe, 1, 9, 9, 20}, {P::Hall, 1, 24, 14, 10}, {P::Heap, 2, 18, 15, 6}, {P::Belt, 1, 22, 3, 8}, {P::Shed, 1, 9, 7, 5}, {}}, 0},
		{"copper smelter", WORK, S, Siting::Flat, 60, 42, 4, 21 * MILLION, {{{{C::CopperOre, 4}}, {{C::Copper, 3}}, 85}}, {{P::Hall, 1, 42, 22, 15}, {P::Chimney, 2, 5, 5, 46}, {P::Heap, 2, 15, 12, 5}, {P::Office, 1, 12, 9, 7}, {}, {}}, 0},
		{"rubber farm", MAKE, S, Siting::Warm, 55, 45, 5, 16 * MILLION, {{{}, {{C::Rubber, 1}}, 70}}, {{P::Shed, 3, 15, 9, 6}, {P::Tank, 1, 6, 6, 6}, {P::Yard, 1, 16, 12, 0}, {}, {}, {}}, 0},
		{"gem mine", MAKE, S, Siting::Hills, 42, 34, 3, 32 * MILLION, {{{}, {{C::Gems, 1}}, 22}}, {{P::Headframe, 1, 8, 8, 16}, {P::Hall, 1, 18, 12, 8}, {P::Pond, 1, 16, 11, 0}, {P::Heap, 1, 13, 12, 5}, {P::Tower, 1, 5, 5, 11}, {}}, 0},
		{"spring", MAKE, S, Siting::NearWater, 26, 22, 5, 9 * MILLION, {{{}, {{C::Water, 1}}, 120}}, {{P::Pump, 2, 6, 5, 6}, {P::Tank, 1, 10, 10, 7}, {P::Shed, 1, 9, 7, 4}, {}, {}, {}}, 0},
		{"water tower", USE, S, Siting::InTown, 12, 12, 4, 6 * MILLION, {{{{C::Water, 1}}, {}, 420}}, {{P::Tower, 1, 11, 11, 24}, {}, {}, {}, {}, {}}, 0},
		{"lumber works", MAKE, S, Siting::Woods, 42, 34, 4, 13 * MILLION, {{{}, {{C::Planks, 1}}, 60}}, {{P::Hall, 1, 28, 14, 8}, {P::Yard, 1, 20, 14, 0}, {P::Heap, 2, 12, 6, 3}, {P::Chimney, 1, 3, 3, 14}, {}, {}}, 0},
		{"workshop", WORK, S, Siting::Flat, 55, 40, 5, 20 * MILLION, {{{{C::Copper, 2}}, {{C::Goods, 3}}, 100}, {{{C::Rubber, 2}}, {{C::Goods, 3}}, 90}, {{{C::Planks, 2}}, {{C::Goods, 3}}, 80}}, {{P::Hall, 2, 34, 20, 11}, {P::Chimney, 1, 4, 4, 26}, {P::Office, 1, 14, 9, 9}, {P::Yard, 1, 18, 13, 0}, {}, {}}, 0},

		{"button hill", MAKE, T, Siting::Hills, 45, 36, 8, 18 * MILLION, {{{}, {{C::Buttons, 1}}, 95}}, {{P::Headframe, 1, 9, 9, 15}, {P::Heap, 3, 14, 13, 7}, {P::Shed, 2, 9, 7, 6}, {P::Belt, 1, 20, 3, 8}, {}, {}}, 0},
		{"yarn meadow", MAKE, T, Siting::Farmland, 42, 36, 8, 15 * MILLION, {{{}, {{C::Yarn, 1}}, 95}}, {{P::Barn, 2, 18, 11, 9}, {P::Heap, 2, 9, 9, 7}, {P::Windmill, 1, 8, 8, 16}, {}, {}, {}}, 12},
		{"paint spring", MAKE, T, Siting::Flat, 38, 32, 6, 16 * MILLION, {{{}, {{C::Paint, 1}}, 85}}, {{P::Pond, 3, 12, 11, 0}, {P::Pump, 2, 6, 5, 7}, {P::Tank, 2, 8, 8, 8}, {}, {}, {}}, 0},
		{"moonberry grove", MAKE, T, Siting::Woods, 48, 42, 7, 14 * MILLION, {{{}, {{C::Moonberries, 1}}, 80}}, {{P::Shed, 2, 11, 8, 7}, {P::Tower, 1, 6, 6, 14}, {P::Yard, 1, 14, 12, 0}, {}, {}, {}}, 0},
		{"kite works", WORK, T, Siting::Flat, 48, 36, 5, 18 * MILLION, {{{{C::Yarn, 2}, {C::Paint, 1}}, {{C::Kites, 3}}, 120}}, {{P::Hall, 1, 32, 18, 12}, {P::Tower, 1, 8, 8, 24}, {P::Windmill, 1, 7, 7, 18}, {P::Yard, 1, 18, 14, 0}, {}, {}}, 0},
		{"plush works", WORK, T, Siting::Flat, 48, 38, 5, 18 * MILLION, {{{{C::Yarn, 2}, {C::Buttons, 1}}, {{C::Plush, 2}}, 130}}, {{P::Hall, 2, 28, 17, 13}, {P::Chimney, 1, 5, 5, 22}, {P::Office, 1, 12, 10, 10}, {}, {}, {}}, 0},
		{"jam kitchen", WORK, T, Siting::NearWater, 38, 30, 5, 15 * MILLION, {{{{C::Moonberries, 5}}, {{C::Jam, 4}}, 65}}, {{P::Hall, 1, 26, 16, 11}, {P::Tank, 2, 9, 9, 12}, {P::Chimney, 2, 4, 4, 17}, {}, {}, {}}, 0},
		{"breeze tower", USE, T, Siting::Hills, 28, 28, 4, 12 * MILLION, {{{{C::Kites, 1}}, {}, 340}}, {{P::Windmill, 1, 14, 14, 38}, {P::Yard, 1, 18, 14, 0}, {P::Shed, 1, 9, 7, 6}, {}, {}, {}}, 0},

		{"oil rig", MAKE, M | N | S, Siting::Offshore, 30, 22, 5, 60 * MILLION, {{{}, {{C::Oil, 1}}, 150}}, {{P::Headframe, 1, 11, 11, 42}, {P::Hall, 1, 18, 14, 14}, {P::Tank, 2, 8, 8, 8}, {P::Crane, 1, 5, 5, 20}, {P::Chimney, 1, 3, 3, 26}, {}}, 0},
	};
	return specs[std::min(int(kind), WORKS - 1)];
}

/** What it gets each time that it grows. Those of add-ons have a site of their own size, so they stay as they are. */
const PartSpec *GrowthOf(Works kind)
{
	using P = PartKind;
	static const PartSpec all[WORKS][GROWTHS] = {
		{{P::Shed, 1, 18, 9, 6}, {P::Hall, 1, 20, 12, 12}, {P::Headframe, 1, 9, 9, 21}}, // CoalMine
		{{P::Shed, 1, 16, 8, 6}, {P::Heap, 1, 18, 14, 6}, {P::Headframe, 1, 9, 9, 18}}, // IronMine
		{{P::Shed, 1, 12, 8, 5}, {P::Heap, 1, 14, 14, 6}, {P::Crane, 1, 6, 6, 16}}, // Quarry
		{{P::Shed, 1, 12, 8, 5}, {P::Heap, 1, 12, 6, 3}, {P::Yard, 1, 20, 14, 0}}, // Forest
		{{P::Shed, 1, 12, 8, 5}, {P::Silo, 1, 6, 6, 14}, {P::Barn, 1, 24, 12, 9}}, // Farm
		{{P::Shed, 1, 11, 8, 6}, {P::Crane, 1, 4, 4, 8}, {P::Shed, 1, 14, 8, 7}}, // FishingGround
		{{P::Pump, 1, 9, 4, 8}, {P::Tank, 1, 12, 12, 9}, {P::Pump, 1, 9, 4, 8}}, // OilWells
		{{P::Office, 1, 16, 10, 10}, {P::Chimney, 1, 6, 6, 60}, {P::Cooler, 1, 28, 28, 42}}, // PowerStation
		{{P::Office, 1, 18, 10, 11}, {P::Chimney, 1, 5, 5, 44}, {P::Hall, 1, 44, 20, 17}}, // Steelworks
		{{P::Shed, 1, 14, 9, 6}, {P::Yard, 1, 20, 14, 0}, {P::Hall, 1, 26, 14, 9}}, // Sawmill
		{{P::Silo, 1, 7, 7, 18}, {P::Shed, 1, 14, 9, 6}, {P::Hall, 1, 20, 12, 14}}, // Mill
		{{P::Tank, 1, 8, 8, 10}, {P::Silo, 1, 7, 7, 14}, {P::Hall, 1, 26, 15, 10}}, // FoodWorks
		{{P::Tank, 1, 12, 12, 9}, {P::Tower, 1, 7, 7, 34}, {P::Tank, 1, 18, 18, 12}}, // Refinery
		{{P::Tower, 1, 8, 8, 24}, {P::Chimney, 1, 4, 4, 32}, {P::Hall, 1, 32, 18, 13}}, // Factory
		{{P::Shed, 1, 12, 8, 6}, {P::Heap, 1, 10, 10, 4}, {P::Crane, 1, 7, 7, 22}}, // BuildingYard
		{{P::Shed, 1, 14, 9, 7}, {P::Silo, 1, 8, 8, 20}, {P::Hall, 1, 32, 16, 11}}, // ExportPort
		{}, // Bank
		{{P::Tank, 1, 9, 9, 9}, {P::Shed, 1, 16, 9, 7}, {P::Hall, 1, 34, 16, 12}}, // PaperWorks
		{{P::Shed, 1, 14, 8, 6}, {P::Tower, 1, 7, 7, 20}, {P::Hall, 1, 22, 14, 11}}, // Printer
		{{P::Shed, 1, 10, 7, 5}, {P::Pond, 1, 12, 9, 0}, {P::Hall, 1, 16, 11, 8}}, // GoldMine
		{{P::Shed, 1, 13, 9, 6}, {P::Tank, 1, 5, 5, 7}, {P::Shed, 1, 18, 10, 6}}, // FruitFarm
		{{P::Shed, 1, 16, 8, 6}, {P::Heap, 1, 18, 14, 6}, {P::Headframe, 1, 9, 9, 18}}, // CopperMine
		{{P::Office, 1, 18, 10, 11}, {P::Chimney, 1, 5, 5, 44}, {P::Hall, 1, 44, 20, 17}}, // Smelter
		{{P::Shed, 1, 15, 9, 6}, {P::Tank, 1, 6, 6, 6}, {P::Yard, 1, 16, 12, 0}}, // RubberFarm
		{{P::Shed, 1, 10, 7, 5}, {P::Pond, 1, 13, 9, 0}, {P::Headframe, 1, 7, 7, 14}}, // GemMine
		{{P::Pump, 1, 6, 5, 6}, {P::Tank, 1, 8, 8, 6}, {P::Shed, 1, 10, 7, 4}}, // Spring
		{}, // WaterTower
		{{P::Shed, 1, 14, 9, 6}, {P::Yard, 1, 20, 14, 0}, {P::Hall, 1, 26, 14, 9}}, // LumberWorks
		{{P::Tower, 1, 8, 8, 24}, {P::Chimney, 1, 4, 4, 32}, {P::Hall, 1, 32, 18, 13}}, // Workshop
		{{P::Shed, 1, 12, 8, 7}, {P::Heap, 1, 12, 11, 6}, {P::Headframe, 1, 8, 8, 14}}, // ButtonHill
		{{P::Heap, 1, 9, 9, 7}, {P::Barn, 1, 18, 11, 9}, {P::Windmill, 1, 8, 8, 16}}, // YarnMeadow
		{{P::Tank, 1, 8, 8, 8}, {P::Pump, 1, 6, 5, 7}, {P::Pond, 1, 12, 11, 0}}, // PaintSpring
		{{P::Shed, 1, 11, 8, 7}, {P::Yard, 1, 14, 12, 0}, {P::Tower, 1, 6, 6, 14}}, // MoonberryGrove
		{{P::Shed, 1, 12, 8, 7}, {P::Windmill, 1, 7, 7, 18}, {P::Hall, 1, 24, 15, 12}}, // KiteWorks
		{{P::Shed, 1, 12, 8, 7}, {P::Chimney, 1, 5, 5, 22}, {P::Hall, 1, 24, 15, 13}}, // PlushWorks
		{{P::Tank, 1, 9, 9, 12}, {P::Shed, 1, 12, 8, 7}, {P::Hall, 1, 20, 13, 11}}, // JamKitchen
		{{P::Shed, 1, 9, 7, 6}, {P::Yard, 1, 12, 9, 0}, {P::Windmill, 1, 9, 9, 22}}, // BreezeTower
		{}, // OilRig
	};
	return int(kind) < WORKS && all[int(kind)][0].count ? all[int(kind)] : nullptr;
}

bool LivesIn(Works kind, Climate climate) { return SpecOf(kind).climates >> int(climate) & 1; }

Use UseOf(Works kind)
{
	if (LikeOf(kind) == Works::Quarry) return Use::Quarry;
	switch (SpecOf(kind).siting) {
		case Siting::Hills: return Use::Mine;
		case Siting::Farmland: return Use::Farm;
		case Siting::Warm: return Use::Plantation;
		case Siting::Woods: return Use::Forest;
		case Siting::Shore: case Siting::NearWater: return Use::Waterside;
		case Siting::Wells: return Use::Wells;
		case Siting::Flat: return Use::Works;
		case Siting::AwayFromHouses: return Use::Power;
		case Siting::Offshore: return Use::Offshore;
		default: return Use::COUNT;
	}
}

static int32_t InStock(int32_t in_a_month, int32_t one_round) { return std::max({in_a_month * tune::STOCK_DAYS / 30, one_round * 4, 20}); }

int32_t MostIn(Works kind, int slot)
{
	int32_t month = 0, once = 0;
	for (const Recipe &r : SpecOf(kind).recipes) for (Recipe::Flow f : r.in) if (f.amount && f.kind == SlotsOf(kind).in[slot]) { month += f.amount * r.rounds; once = std::max(once, f.amount); }
	return InStock(month, once);
}

int32_t MostOut(Works kind, int slot)
{
	int32_t month = 0, once = 0;
	for (const Recipe &r : SpecOf(kind).recipes) for (Recipe::Flow f : r.out) if (f.amount && f.kind == SlotsOf(kind).out[slot]) { month += f.amount * r.rounds; once = std::max(once, f.amount); }
	return InStock(month, once);
}

/* ---------------------------------------------------------------- Chains */

std::vector<Works> MakersOf(Cargo kind, Climate climate)
{
	std::vector<Works> out;
	for (int k = 0; k < WorksEnd(); k++) if (LivesIn(Works(k), climate) && SlotsOf(Works(k)).Out(kind) >= 0) out.push_back(Works(k));
	return out;
}

std::vector<Works> TakersOf(Cargo kind, Climate climate)
{
	std::vector<Works> out;
	for (int k = 0; k < WorksEnd(); k++) if (LivesIn(Works(k), climate) && SlotsOf(Works(k)).In(kind) >= 0) out.push_back(Works(k));
	return out;
}

bool TownTakes(Cargo kind) { return SpecOf(kind).town; }
int32_t ShopPay(int32_t full) { return std::clamp(1000 - (full - 1000) * tune::SHOP_FALL / 1000, tune::SHOP_LEAST, 1000); }
bool OwnTownTakes(Cargo kind)
{
	switch (kind) {
		case Cargo::People: case Cargo::Mail: case Cargo::Food: case Cargo::Goods: case Cargo::Fuel: case Cargo::Kites: case Cargo::Plush: case Cargo::Jam: return true;
		default: return false;
	}
}

std::vector<Cargo> NeedsOf(Works kind, Climate climate)
{
	std::vector<Cargo> out;
	for (Cargo c : SlotsOf(kind).in) if (!MakersOf(c, climate).empty()) out.push_back(c);
	return out;
}

std::vector<Works> ChainOf(Works kind, Climate climate)
{
	std::vector<bool> in(size_t(WorksEnd()), false);
	std::vector<Works> todo{kind};
	in[int(kind)] = true;
	/* Up to everything that supplies it, and down to everything that uses its products. Not up again from there. */
	for (bool up : {true, false}) {
		std::vector<Works> from{kind};
		while (!from.empty()) {
			Works at = from.back();
			from.pop_back();
			const Slots &slots = SlotsOf(at);
			for (Cargo c : up ? slots.in : slots.out) for (Works w : up ? MakersOf(c, climate) : TakersOf(c, climate)) {
				if (in[int(w)]) continue;
				in[int(w)] = true;
				todo.push_back(w);
				from.push_back(w);
			}
		}
	}
	std::stable_sort(todo.begin(), todo.end(), [](Works a, Works b) { return SpecOf(a).type != SpecOf(b).type ? SpecOf(a).type < SpecOf(b).type : a < b; });
	return todo;
}

/* ---------------------------------------------------------------- History */

Industry::Month Industry::Sum(int months) const
{
	Month sum;
	for (size_t n = this->past.size() - std::min(this->past.size(), size_t(std::max(months, 0))); n < this->past.size(); n++) {
		const Month &m = this->past[n];
		for (int i = 0; i < INS; i++) { sum.got[i] += m.got[i]; sum.used[i] += m.used[i]; }
		for (int i = 0; i < OUTS; i++) { sum.could[i] += m.could[i]; sum.made[i] += m.made[i]; sum.taken[i] += m.taken[i]; }
	}
	return sum;
}

int Industry::Carried(int months) const
{
	Month sum = this->Sum(months);
	int64_t could = 0, taken = 0;
	for (int i = 0; i < OUTS; i++) { could += sum.could[i]; taken += std::min(sum.taken[i], sum.could[i]); }
	return could ? int(taken * 100 / could) : 0;
}

/* ---------------------------------------------------------------- Places */

double Place::Woods(Vec2 p) const
{
	double h = this->Height(p);
	if (!this->map) return this->land->CoverAt(p.x, p.y, h).forest;
	Ground g = this->map->GroundAt(p.x, p.y, h);
	return std::max(g.forest, g.jungle);
}

double Place::Farmland(Vec2 p) const
{
	double h = this->Height(p);
	return this->map ? this->map->GroundAt(p.x, p.y, h).farm : this->land->CoverAt(p.x, p.y, h).farm;
}

std::vector<TownSpot> TownsOf(const MapPlan &map)
{
	std::vector<TownSpot> out;
	for (const TownPlace &t : map.Towns()) out.push_back({uint32_t(out.size() + 1), t.name, t.p, t.radius, t.people});
	return out;
}

static Vec2 Turned(Vec2 p, double turn) { double c = Cos(turn), s = Sin(turn); return {p.x * c - p.y * s, p.x * s + p.y * c}; }

double WorksSite::Distance(Vec2 p) const
{
	const WorksSpec &spec = SpecOf(this->kind);
	Vec2 q = Turned(p - this->Middle(), -this->turn);
	return Vec2{std::max(std::abs(q.x) - spec.half_width, 0.0), std::max(std::abs(q.y) - spec.half_depth, 0.0)}.Length();
}

/** Whether two rectangles that are turned come closer than some metres. */
static bool Touch(Vec2 a, Vec2 half_a, double turn_a, Vec2 b, Vec2 half_b, double turn_b, double room)
{
	half_a = half_a + Vec2{room, room};
	for (double turn : {turn_a, turn_b}) for (int k = 0; k < 2; k++) {
		Vec2 axis = Turned(k ? Vec2{0, 1} : Vec2{1, 0}, turn);
		auto reach = [&](Vec2 half, double t) { return half.x * std::abs(axis.Dot(Turned({1, 0}, t))) + half.y * std::abs(axis.Dot(Turned({0, 1}, t))); };
		if (std::abs((b - a).Dot(axis)) > reach(half_a, turn_a) + reach(half_b, turn_b)) return false;
	}
	return true;
}

static std::string Capital(std::string text) { if (!text.empty() && text[0] >= 'a' && text[0] <= 'z') text[0] = char(text[0] - 32); return text; }
static std::string An(const char *name) { return std::string(std::string("aeiou").find(name[0]) != std::string::npos ? "an " : "a ") + name; }

/** What the land does not have. Empty when it suits. */
static std::string Lack(const Place &place, const Area &area, const WorksSpec &spec, Vec2 p, double round)
{
	const char *lack = "";
	switch (spec.siting) {
		case Siting::Hills: lack = "needs hills, and this land is too flat."; break;
		case Siting::Farmland: lack = "needs good flat farmland."; break;
		case Siting::Woods: lack = "needs woods around it."; break;
		case Siting::Shore: lack = "must stand beside the water."; break;
		case Siting::Wells: lack = "needs quiet land far from the middle of the map, or a desert."; break;
		case Siting::NearWater: lack = "needs water within 400 m."; break;
		case Siting::Warm: lack = "needs warm and wet land."; break;
		default: return "";
	}
	double low = 1e9, high = 0;
	bool water = false;
	auto around = [&](double reach) {
		for (int k = 0; k < 12; k++) { Vec2 q = p + Vec2{Cos(k * PI / 6), Sin(k * PI / 6)} * (k % 2 ? reach : reach * 0.6); double h = std::max(place.Height(q), 0.0); low = std::min(low, h); high = std::max(high, h); water |= place.Wet(q); }
	};
	bool ok = true;
	switch (spec.siting) {
		case Siting::Hills: around(500); ok = high - low >= 16; break;
		case Siting::Farmland: ok = place.map ? place.map->Suits(Use::Farm, p) > 0.12 : place.Farmland(p) >= 0.5; break;
		case Siting::Woods: ok = place.Woods(p) >= 0.5; break;
		case Siting::Shore: around(round + 45); ok = water; break;
		case Siting::NearWater: around(420); ok = water; break;
		case Siting::Warm: ok = place.map ? place.map->Suits(Use::Plantation, p) > 0.12 : place.Farmland(p) + place.Woods(p) >= 0.5; break;
		case Siting::Wells:
			if (place.map) { ok = place.map->Suits(Use::Wells, p) > 0.12; break; }
			around(500);
			ok = water || std::min({p.x - area.x0, p.y - area.y0, area.x1 - p.x, area.y1 - p.y}) <= std::min(area.x1 - area.x0, area.y1 - area.y0) * 0.16;
			break;
		default: break;
	}
	return ok ? "" : lack;
}

/** At sea nothing is built on the ground: everything stands on one deck, on legs. */
static SitePlan PlanRig(const Place &place, const std::vector<SitePtr> &sites, SitePlan plan, int32_t turn, bool show)
{
	WorksSite &site = plan.site;
	const WorksSpec &spec = SpecOf(site.kind);
	const Vec2 p = site.Middle();
	auto level = [&](Vec2 q, double ground) { return place.land ? place.land->Water(q.x, q.y, ground) : place.map ? place.map->Water(q.x, q.y, ground) : Terrain::NO_WATER; };
	const double bed = place.Height(p), water = level(p, bed);
	const double z = (water == Terrain::NO_WATER ? std::max(bed, 0.0) : water) + tune::RIG_DECK;
	if (turn >= 0) site.turn = (turn % 360000) / 180000.0 * PI; else site.turn = Hash01(int32_t(site.seed), 1, 31) * 2 * PI;
	plan.outline = Outline::Of(p, Vec2{Cos(site.turn), Sin(site.turn)}.Left(), spec.half_width * 2.0, spec.half_depth * 2.0, z);
	auto build = [&] {
		/* The same places on each deck, now and then the other way around. */
		const double flip = Hash01(int32_t(site.seed), 2, 31) < 0.5 ? -1 : 1;
		static constexpr Vec2 AT[] = {{0, 2}, {-19, -11}, {19, 12}, {19, -14}, {9, -14}, {-20, 12}};
		int n = 0;
		for (const PartSpec &part : spec.parts) for (int i = 0; i < part.count; i++, n++) {
			const Vec2 at = p + Turned({AT[n].x * flip, AT[n].y}, site.turn);
			site.parts.push_back({part.kind, {at.x, at.y, z}, site.turn, double(part.width), double(part.depth), double(part.height)});
		}
	};
	Reds reds(show);
	auto fail = [&](Vec2 at, const std::string &why) { if (show) build(); plan.problem = why; plan.where = {at.x, at.y, place.Height(at)}; if (show) plan.outline.blocked = reds.Take(plan.where, p); return plan; };
	const std::string name = Capital(An(spec.name));
	if (water == Terrain::NO_WATER) return fail(p, name + " stands in deep water, far from the coast.");
	if (water - bed > tune::RIG_DEEPEST) return fail(p, "The water is too deep here for its legs.");
	/* Ships come close on every side, and large ones have to turn. */
	for (double far : {0.0, 70.0, tune::RIG_ROOM}) for (int k = 0; k < 12; k++) {
		const Vec2 q = p + Vec2{Cos(k * PI / 6), Sin(k * PI / 6)} * far;
		const double ground = place.Height(q), w = level(q, ground);
		if (w == Terrain::NO_WATER || w != water || w - ground < tune::RIG_SHALLOWEST) return fail(q, name + " stands in deep water, far from the coast.");
	}
	for (int k = 0; k < 12; k++) if (!place.Wet(p + Vec2{Cos(k * PI / 6), Sin(k * PI / 6)} * tune::RIG_COAST)) return fail(p, name + " must be " + std::to_string(int(tune::RIG_COAST)) + " m away from the coast.");
	for (const SitePtr &s : sites) if (SpecOf(s->kind).siting == Siting::Offshore && (s->Middle() - p).Length() < tune::RIG_APART) return reds.Site(*s), fail(s->Middle(), "Another " + std::string(spec.name) + " is too close.");
	if (place.layout) for (auto &[id, b] : place.layout->berths) if (b.kind == StopKind::Dock && b.Distance(p) < tune::RIG_ROOM * 2) return fail(b.line.front(), "Too close to a dock: ships need room to turn.");
	for (uint32_t id : place.net.Near(p.x - tune::RIG_ROOM, p.y - tune::RIG_ROOM, p.x + tune::RIG_ROOM, p.y + tune::RIG_ROOM)) for (Vec2 q : place.net.GetEdge(id)->line) if ((q - p).Length() < tune::RIG_ROOM) return fail(q, "A bridge or a canal is in the way.");
	build();
	plan.ok = true;
	return plan;
}

SitePlan PlanSite(const Place &place, const std::vector<SitePtr> &sites, const Area &area, Works kind, int32_t x, int32_t y, uint32_t seed, int32_t turn, bool show)
{
	SitePlan plan;
	const WorksSpec &spec = SpecOf(kind);
	plan.cost = spec.price;
	WorksSite &site = plan.site;
	site.kind = kind; site.x = x; site.y = y; site.seed = seed;
	Vec2 p = site.Middle(), half{double(spec.half_width), double(spec.half_depth)};
	double round = half.Length();
	/* The long side along the slope, or beside a street with the front towards it. */
	auto face = [&] {
		const double dx = place.Height({p.x + half.x, p.y}) - place.Height({p.x - half.x, p.y}), dy = place.Height({p.x, p.y + half.x}) - place.Height({p.x, p.y - half.x});
		site.turn = turn >= 0 ? (turn % 360000) / 180000.0 * PI : dx * dx + dy * dy > 0.25 ? Atan2(dx, -dy) : Hash01(int32_t(seed), 1, 31) * PI;
		double front = 1;
		const Hit road = spec.siting == Siting::InTown && turn < 0 ? place.net.Nearest(p, 60, Kind::Road) : Hit{};
		if (road.edge) {
			const Path &path = place.net.GetEdge(road.edge)->path;
			const Vec2 way = path.Direction(road.s);
			site.turn = Atan2(way.y, way.x);
			if (way.Cross(path.At(road.s) - p) < 0) front = -1;
		}
		plan.outline = Outline::Of(p, Vec2{Cos(site.turn), Sin(site.turn)}.Left() * front, half.x * 2, half.y * 2, place.Height(p));
		return spec.siting != Siting::InTown || turn >= 0 || road.edge != 0;
	};
	bool any = false; ///< Also where it is too steep: For the picture of a site that is refused.
	auto build = [&] {
		/* Buildings, yards and chimneys: large ones first, each in a free place that is flat enough. */
		int32_t number = 0;
		for (const PartSpec &part : spec.parts) for (int n = 0; n < part.count; n++) {
			bool done = false;
			for (int attempt = 0; attempt < 40 && !done; attempt++) {
				number++;
				Vec2 size{double(part.width), double(part.depth)};
				bool across = Hash01(number, 2, seed) < 0.3 && spec.siting != Siting::InTown;
				if (across) std::swap(size.x, size.y);
				Vec2 room{half.x - size.x / 2 - 2, half.y - size.y / 2 - 2};
				if (room.x < 0 || room.y < 0) { if (spec.siting != Siting::InTown) continue; room = {std::max(room.x, 0.0), std::max(room.y, 0.0)}; }
				/* From the middle outwards, so that it looks like one place. */
				double wide = 0.35 + 0.65 * std::min(1.0, attempt / 12.0);
				Vec2 local{(Hash01(number, 3, seed) * 2 - 1) * room.x * wide, (Hash01(number, 4, seed) * 2 - 1) * room.y * wide};
				Vec2 at = p + Turned(local, site.turn);
				bool free = true;
				for (const WorksSite::Part &o : site.parts) {
					/* A chimney may stand close to a hall. */
					double gap = part.kind == PartKind::Chimney || part.kind == PartKind::Silo || part.kind == PartKind::Belt ? 1.5 : 4;
					free &= !Touch(at, size * 0.5, site.turn, o.p.XY(), {o.width / 2, o.depth / 2}, site.turn + (o.turn - site.turn), gap);
				}
				if (!free) continue;
				double sum = 0, lowest = 1e9, highest = -1e9;
				for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) { Vec2 q = at + Turned({size.x * i / 2, size.y * j / 2}, site.turn); double h = place.Height(q); sum += h; lowest = std::min(lowest, h); highest = std::max(highest, h); }
				if (highest - lowest > 5 && !any) continue;
				double height = part.height * (0.9 + 0.2 * Hash01(number, 5, seed));
				site.parts.push_back({part.kind, {at.x, at.y, sum / 9}, across ? site.turn + PI / 2 : site.turn, double(part.width), double(part.depth), height});
				done = true;
			}
			if (!done && n == 0) return false;
		}
		/* Buildings that stand close together stand at the same height. Farther apart there is room for a bank. */
		struct Pair { size_t a, b; double most; };
		std::vector<Pair> pairs;
		for (size_t a = 0; a < site.parts.size(); a++) for (size_t b = a + 1; b < site.parts.size(); b++) {
			const WorksSite::Part &q = site.parts[a], &o = site.parts[b];
			for (double gap : {4.5, 7.0, 10.0, 15.0}) if (Touch(q.p.XY(), {q.width / 2, q.depth / 2}, q.turn, o.p.XY(), {o.width / 2, o.depth / 2}, o.turn, gap)) { pairs.push_back({a, b, gap < 5 ? 0 : (gap - 5.5) * 0.4}); break; }
		}
		for (int n = 0; n < 200; n++) for (const Pair &q : pairs) {
			double &a = site.parts[q.a].p.z, &b = site.parts[q.b].p.z, over = std::abs(a - b) - q.most;
			if (over <= 0) continue;
			double move = a > b ? over / 2 : -over / 2;
			a -= move; b += move;
		}
		return true;
	};
	const bool early = show || turn >= 0; // Else only where a cheap question did not refuse it.
	Reds reds(show);
	auto fail = [&](Vec2 at, const std::string &why) { if (show && site.parts.empty()) { any = true; build(); } plan.problem = why; plan.where = {at.x, at.y, place.Height(at)}; if (show) plan.outline.blocked = reds.Take(plan.where, p); return plan; };
	const std::string name = Capital(An(spec.name));

	if (early) face();
	/* The cheap questions first, because new maps ask them for thousands of places. */
	if (p.x - round < area.x0 + 8 || p.y - round < area.y0 + 8 || p.x + round > area.x1 - 8 || p.y + round > area.y1 - 8) return reds.All(plan.outline, Hindrance::Why::Other), fail(p, "This is too close to the edge of the map.");
	if (spec.siting == Siting::Offshore) return PlanRig(place, sites, std::move(plan), turn, show);
	double middle = place.Height(p);
	if (middle < 1.8 || place.Wet(p)) return fail(p, name + " needs dry ground.");

	const TownSpot *town = nullptr;
	double town_far = 1e18;
	for (const TownSpot &t : place.towns) { double d = (t.centre - p).Length() - t.radius; if (d < town_far) { town_far = d; town = &t; } }
	const std::string lack = Lack(place, area, spec, p, round);
	if (!lack.empty()) return fail(p, name + " " + lack);
	if (spec.siting == Siting::InTown) {
		if (!town || town_far > 0) return fail(p, name + " belongs inside a town.");
		if (kind == Works::Bank && town->people < 1000) return fail(p, town->name + " is too small for a bank. It needs 1,000 people.");
	}
	if (spec.siting == Siting::AwayFromHouses && town_far < 250) return fail(p, name + " must be 250 m away from " + town->name + ".");
	if (spec.siting != Siting::InTown && town_far < 0) return fail(p, name + " cannot stand inside a town.");

	/* Others. Similar ones keep some distance, but less on a small map. */
	double apart = std::min(1200.0, std::min(area.x1 - area.x0, area.y1 - area.y0) * 0.12);
	if (spec.siting == Siting::InTown) apart = 350;
	for (const SitePtr &s : sites) if (s->kind == kind && (s->Middle() - p).Length() < apart) return reds.Site(*s), fail(s->Middle(), "Another " + std::string(spec.name) + " is too close.");

	if (!early && !face()) return fail(p, name + " needs a street.");
	if (early && spec.siting == Siting::InTown && place.net.Nearest(p, 60, Kind::Road).edge == 0) return fail(p, name + " needs a street.");
	/* To show it everything is asked, and the first reason is the one that is told. */
	auto no = [&](Vec2 at, const std::string &why) { if (!plan.problem.empty()) return; if (show && site.parts.empty()) { any = true; build(); } plan.problem = why; plan.where = {at.x, at.y, place.Height(at)}; };
	double low = 1e9, high = -1e9;
	for (int j = -2; j <= 2; j++) for (int i = -2; i <= 2; i++) {
		Vec2 q = p + Turned({half.x * i / 2, half.y * j / 2}, site.turn);
		double h = place.Height(q);
		auto red = [&](Hindrance::Why why) { const Vec2 m = p + Turned({half.x * i * 0.4, half.y * j * 0.4}, site.turn); return reds.Spot({m.x, m.y, h}, Vec2{Cos(site.turn), Sin(site.turn)}.Left(), half.y * 0.4, half.x * 0.4, why); };
		if (h < 1.2 || place.Wet(q)) { no(q, "A part of the site is under water."); if (!red(Hindrance::Why::Water)) return plan; continue; }
		if (OwnerOf(place.lands, q)) if (no(q, "A company has bought this land."); !red(Hindrance::Why::Foreign)) return plan;
		if (const Landmark *l = MarkAt(place.map, place.lands, q, std::max(half.x, half.y) / 4 + 3)) if (no(q, std::string(WhatIs(l->kind)) + " is in the way."); !reds.Box({l->p.x, l->p.y, h}, {Cos(l->turn), Sin(l->turn)}, l->Round() * 2, l->Round() * 2, l->height, Hindrance::Why::Other)) return plan;
		low = std::min(low, h); high = std::max(high, h);
	}
	double steep = (high - low) / (2 * round), limit = spec.siting == Siting::Hills ? 0.16 : spec.siting == Siting::Woods ? 0.14 : 0.08;
	if (steep > limit) { char text[96]; std::snprintf(text, sizeof text, "The land is too steep here: %d%%. At most %d%% is possible.", int(steep * 100 + 0.99), int(limit * 100)); if (no(p, text); !show) return plan; reds.All(plan.outline, Hindrance::Why::Steep); }

	/* What stands there. */
	for (const SitePtr &s : sites) {
		const WorksSpec &other = SpecOf(s->kind);
		if ((s->Middle() - p).Length() < round + Vec2{double(other.half_width), double(other.half_depth)}.Length() + 25 && Touch(p, half, site.turn, s->Middle(), {double(other.half_width), double(other.half_depth)}, s->turn, 20)) if (no(s->Middle(), "Another industry is in the way."); !reds.Site(*s)) return plan;
	}
	double houses = spec.siting == Siting::AwayFromHouses ? 180 : 3;
	for (const House &h : place.houses) {
		if (std::abs(h.p.x - p.x) > round + houses + 12 || std::abs(h.p.y - p.y) > round + houses + 12) continue;
		if (site.Distance(h.p.XY()) < houses + 8) if (no(h.p.XY(), spec.siting == Siting::AwayFromHouses ? name + " must not stand next to houses." : "A house is in the way."); !reds.House(h)) return plan;
	}
	if (place.buildings) for (const BuildingPtr &b : place.buildings->Near(p - Vec2{round + houses + LONGEST, round + houses + LONGEST}, p + Vec2{round + houses + LONGEST, round + houses + LONGEST})) {
		if (site.Distance(b->p.XY()) < houses + std::max(b->width, b->depth) / 2 + 1) if (no(b->p.XY(), spec.siting == Siting::AwayFromHouses ? name + " must not stand next to houses." : "A house is in the way."); !reds.House(*b)) return plan;
	}
	for (uint32_t id : place.net.Near(p.x - round - 12, p.y - round - 12, p.x + round + 12, p.y + round + 12)) {
		const Edge &e = *place.net.GetEdge(id);
		double free = (e.kind == Kind::Track ? 2.5 : RulesOf(e).side) + 1;
		for (size_t i = 0; i < e.line.size(); i++) if (const Vec2 q = e.line[i]; site.Distance(q) < free) if (no(q, e.kind == Kind::Road ? "A road is in the way." : e.kind == Kind::Canal ? "A canal is in the way." : "A track is in the way."); !reds.Line(e, i)) return plan;
	}

	for (const Paved &c : PavedIn(place.layout, place.rails, place.streets, p - Vec2{round + 10, round + 10}, p + Vec2{round + 10, round + 10})) if (site.Distance(c.p) < c.radius + 1) if (no(c.p, "A station or depot is in the way."); !reds.Spot({c.p.x, c.p.y, place.Height(c.p)}, {1, 0}, c.radius * 1.6, c.radius * 1.6, Hindrance::Why::Station)) return plan;

	if (place.layout) {
		double high = 0;
		for (const PartSpec &part : spec.parts) if (part.count) high = std::max(high, double(part.height));
		if (InTheAir(*place.layout, {p.x, p.y, place.Height(p)}, high)) { if (no(p, "Aircraft come down and go up here, and this is too high for that."); !show) return plan; reds.All(plan.outline, Hindrance::Why::Other); }
	}

	if (!plan.problem.empty()) { plan.outline.blocked = reds.Take(plan.where, p); return plan; }
	if (!build()) return fail(p, "There is no room for all buildings here. Try a flatter place.");
	plan.ok = true;
	return plan;
}

const char *AnotherOf(PartKind kind)
{
	static const char *const names[] = {"a new hall", "a new shed", "a new office", "a new barn", "a new silo", "a new tank", "a new chimney", "a new cooling tower", "a new headframe", "a new pump", "a new crane", "a new belt", "a new windmill", "a new tower", "a new yard", "a new heap", "a new pond", "a new pier"};
	static_assert(std::size(names) == size_t(PartKind::COUNT));
	return names[std::min(size_t(kind), std::size(names) - 1)];
}

bool GrowSite(const Place &place, WorksSite &site, const PartSpec &part, int32_t day)
{
	const WorksSpec &spec = SpecOf(site.kind);
	const Vec2 half{double(spec.half_width), double(spec.half_depth)};
	/* Nobody can build on a site, so only its own buildings are in the way. The numbers go on where the last part ended. */
	for (int attempt = 0; attempt < 120; attempt++) {
		const int32_t number = 1000 * int32_t(site.parts.size()) + attempt;
		const bool across = Hash01(number, 2, site.seed) < 0.5;
		Vec2 size{double(part.width), double(part.depth)};
		if (across) std::swap(size.x, size.y);
		const Vec2 room{half.x - size.x / 2 - 2, half.y - size.y / 2 - 2};
		if (room.x < 0 || room.y < 0) continue;
		const Vec2 at = site.Middle() + Turned({(Hash01(number, 3, site.seed) * 2 - 1) * room.x, (Hash01(number, 4, site.seed) * 2 - 1) * room.y}, site.turn);
		double sum = 0, low = 1e9, high = -1e9;
		bool free = true;
		for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) { const Vec2 q = at + Turned({size.x * i / 2, size.y * j / 2}, site.turn); const double h = place.Height(q); sum += h; low = std::min(low, h); high = std::max(high, h); free &= h >= 1.2 && !place.Wet(q); }
		if (!free || high - low > 4) continue;
		double z = sum / 9;
		/* Close to another building it stands as high as that one, and there must be room for each bank. */
		auto near = [&](const WorksSite::Part &o, double gap) { return Touch(at, size * 0.5, site.turn, o.p.XY(), {o.width / 2, o.depth / 2}, o.turn, gap); };
		for (const WorksSite::Part &o : site.parts) if (near(o, 5.5)) { z = o.p.z; break; }
		for (const WorksSite::Part &o : site.parts) free &= !near(o, 3) && !near(o, std::abs(o.p.z - z) < 0.01 ? 3 : 5.5 + std::abs(o.p.z - z) / 0.4);
		const double far = size.Length() / 2 + 20;
		for (uint32_t id : place.net.Near(at.x - far, at.y - far, at.x + far, at.y + far)) {
			const Edge &e = *place.net.GetEdge(id);
			for (size_t i = 0; i < e.line.size(); i++) if (std::abs(e.z[i] - z) < 12) free &= !Touch(at, size * 0.5, site.turn, e.line[i], {0, 0}, 0, RulesOf(e).side + 1 + std::abs(e.z[i] - z) * 2);
		}
		const double height = part.height * (0.9 + 0.2 * Hash01(number, 5, site.seed));
		if (!free || (place.layout && InTheAir(*place.layout, {at.x, at.y, z}, height))) continue;
		site.parts.push_back({part.kind, {at.x, at.y, z}, across ? site.turn + PI / 2 : site.turn, double(part.width), double(part.depth), height, day});
		return true;
	}
	return false;
}

std::vector<Corridor> PadsOf(const WorksSite &site)
{
	/* Strips beside each other. One wide line would reach too far beyond its round ends. */
	constexpr double HALF = 2.5;
	std::vector<Corridor> out;
	if (SpecOf(site.kind).siting == Siting::Offshore) return out; // It stands on legs.
	for (const WorksSite::Part &part : site.parts) {
		const bool deep = part.depth > part.width;
		const double length = std::max(part.width, part.depth) - 2, wide = std::max(0.0, std::min(part.width, part.depth) - 3);
		const Vec2 way = Turned(deep ? Vec2{0, 1} : Vec2{1, 0}, part.turn);
		const int count = std::max(2, int(std::ceil(length / 2)) + 1), strips = int(std::ceil(wide / 4)) + 1;
		const size_t first = out.size();
		for (int n = 0; n < strips; n++) {
			Corridor c;
			Vec2 middle = part.p.XY() + way.Left() * (strips > 1 ? wide * (double(n) / (strips - 1) - 0.5) : 0);
			for (int i = 0; i < count; i++) { Vec2 q = middle + way * (length * (double(i) / (count - 1) - 0.5)); c.line.push_back({q.x, q.y, part.p.z}); }
			c.bridge.assign(c.line.size(), 0);
			c.half_width = HALF;
			c.drop = 0;
			out.push_back(std::move(c));
		}
		SquareEnds(out, first);
	}
	return out;
}

/* ---------------------------------------------------------------- Fields */

std::vector<Field> FieldsOf(const WorksSite &site, const Place &place)
{
	const WorksSpec &spec = SpecOf(site.kind);
	std::vector<Field> out;
	constexpr double WIDE = 92, DEEP = 68, HEDGE = 3;
	/* Places in a grid around the site, the nearest first. */
	struct Spot { double far; int i, j; };
	std::vector<Spot> spots;
	for (int j = -4; j <= 4; j++) for (int i = -4; i <= 4; i++) spots.push_back({(Vec2{i * WIDE, j * DEEP}).Length() + 40 * Hash01(i, j, site.seed + 1), i, j});
	std::sort(spots.begin(), spots.end(), [](const Spot &a, const Spot &b) { return a.far != b.far ? a.far < b.far : a.j != b.j ? a.j < b.j : a.i < b.i; });
	for (const Spot &s : spots) {
		if (int(out.size()) >= spec.fields) break;
		Field f;
		f.seed = Hash(s.i, s.j, site.seed);
		bool ok = true;
		Vec2 middle{s.i * WIDE, s.j * DEEP};
		for (int k = 0; k < 4; k++) {
			/* Neighbours share their corners, so hedges meet although nothing is straight. */
			int ci = s.i + (k == 1 || k == 2), cj = s.j + (k >= 2);
			Vec2 corner{(ci - 0.5) * WIDE + 22 * (Hash01(ci, cj, site.seed + 2) - 0.5), (cj - 0.5) * DEEP + 18 * (Hash01(ci, cj, site.seed + 3) - 0.5)};
			corner = corner + (middle - corner).Unit() * HEDGE;
			f.corner[k] = site.Middle() + Turned(corner, site.turn);
		}
		double low = 1e9, high = -1e9;
		for (int j = 0; j <= 3 && ok; j++) for (int i = 0; i <= 3; i++) {
			Vec2 a = f.corner[0] + (f.corner[1] - f.corner[0]) * (i / 3.0), b = f.corner[3] + (f.corner[2] - f.corner[3]) * (i / 3.0), q = a + (b - a) * (j / 3.0);
			double h = place.Height(q);
			low = std::min(low, h); high = std::max(high, h);
			if (h < 2.2 || place.Wet(q) || site.Distance(q) < 4 || std::abs(q.x) > REGION_HALF - 10 || std::abs(q.y) > REGION_HALF - 10) { ok = false; break; }
			if (place.Woods(q) > 0.6) { ok = false; break; }
		}
		if (!ok || high - low > 9) continue;
		auto inside = [&](Vec2 q, double room) { for (int k = 0; k < 4; k++) { Vec2 a = f.corner[k], b = f.corner[(k + 1) % 4]; if ((b - a).Unit().Cross(q - a) < -room) return false; } return true; };
		Vec2 lo = f.corner[0], hi = lo;
		for (Vec2 c : f.corner) { lo = {std::min(lo.x, c.x), std::min(lo.y, c.y)}; hi = {std::max(hi.x, c.x), std::max(hi.y, c.y)}; }
		for (uint32_t id : place.net.Near(lo.x - 11, lo.y - 11, hi.x + 11, hi.y + 11)) { const Edge &e = *place.net.GetEdge(id); for (Vec2 q : e.line) if (inside(q, e.kind == Kind::Track ? 5 : RulesOf(e).side + 0.6)) { ok = false; break; } }
		for (const House &h : place.houses) if (h.p.x > lo.x - 12 && h.p.x < hi.x + 12 && h.p.y > lo.y - 12 && h.p.y < hi.y + 12 && inside(h.p.XY(), 9)) { ok = false; break; }
		if (ok && place.buildings) for (const BuildingPtr &b : place.buildings->Near(lo - Vec2{LONGEST, LONGEST}, hi + Vec2{LONGEST, LONGEST})) if (inside(b->p.XY(), std::max(b->width, b->depth) / 2 + 2)) { ok = false; break; }
		for (Vec2 c : f.corner) ok &= OwnerOf(place.lands, c) == 0;
		if (place.map) for (int k = 0; k < 9; k++) {
			const double u = (k % 3) / 2.0, v = (k / 3) / 2.0;
			const Vec2 a = f.corner[0] + (f.corner[1] - f.corner[0]) * u, b = f.corner[3] + (f.corner[2] - f.corner[3]) * u;
			ok &= !MarkAt(place.map, place.lands, a + (b - a) * v, 25);
		}
		if (ok) for (const Paved &c : PavedIn(place.layout, place.rails, place.streets, lo - Vec2{10, 10}, hi + Vec2{10, 10})) if (inside(c.p, c.radius + 1)) { ok = false; break; }
		if (ok) out.push_back(f);
	}
	return out;
}

std::vector<std::vector<Vec3>> FencesOf(const Edge &track, const std::vector<Field> &fields, const Place &place)
{
	constexpr double STEP = 4, NEAR = 40;
	std::vector<std::vector<Vec3>> out;
	if (track.kind != Kind::Track || fields.empty()) return out;
	const double length = track.Length(), off = RulesOf(track).flat + 2;
	Vec2 lo{1e9, 1e9}, hi{-1e9, -1e9};
	for (const Vec2 &p : track.line) { lo = {std::min(lo.x, p.x), std::min(lo.y, p.y)}; hi = {std::max(hi.x, p.x), std::max(hi.y, p.y)}; }
	std::vector<const Field *> close;
	for (const Field &f : fields) {
		Vec2 a = f.corner[0], b = a;
		for (Vec2 c : f.corner) { a = {std::min(a.x, c.x), std::min(a.y, c.y)}; b = {std::max(b.x, c.x), std::max(b.y, c.y)}; }
		if (a.x < hi.x + NEAR && b.x > lo.x - NEAR && a.y < hi.y + NEAR && b.y > lo.y - NEAR) close.push_back(&f);
	}
	if (close.empty()) return out;
	auto rural = [&](Vec2 p) {
		for (const Field *f : close) {
			bool inside = true;
			for (int k = 0; k < 4; k++) inside &= (f->corner[(k + 1) % 4] - f->corner[k]).Unit().Cross(p - f->corner[k]) > -NEAR;
			if (inside) return true;
		}
		return false;
	};
	const int parts = std::max(1, int(std::ceil(length / STEP)));
	for (const double side : {1.0, -1.0}) {
		std::vector<Vec3> line;
		auto end = [&] { if (line.size() > 2) out.push_back(line); line.clear(); };
		for (int i = 0; i <= parts; i++) {
			const double s = length * i / parts;
			const Vec2 p = track.path.At(s), q = p + track.path.Direction(s).Left() * (side * off);
			bool free = rural(p) && OnGround(track, std::max(0.0, s - STEP), std::min(length, s + STEP)) && !place.Wet(q);
			for (double c : track.crossings) free &= std::abs(c - s) > 10;
			if (free) for (uint32_t id : place.net.Near(q.x - 14, q.y - 14, q.x + 14, q.y + 14)) if (id != track.id) {
				const Edge &e = *place.net.GetEdge(id);
				/* The track itself goes on in another piece, exactly as far away as this one. */
				if (NearestOf(e, q).distance < (e.kind == Kind::Track ? off - 0.7 : RulesOf(e).side + 2)) { free = false; break; }
			}
			if (free) for (const Paved &c : PavedIn(place.layout, place.rails, place.streets, q - Vec2{4, 4}, q + Vec2{4, 4})) if ((c.p - q).Length() < c.radius + 1) { free = false; break; }
			if (free) line.push_back({q.x, q.y, place.Height(q)}); else end();
		}
		end();
	}
	return out;
}

std::vector<Stone> StonesIn(const Place &place, const std::vector<SitePtr> &sites, const Area &area)
{
	constexpr double CELL = 16;
	constexpr uint32_t SALT = 77151;
	std::vector<Stone> out;
	if (!place.map) return out;
	const uint32_t seed = place.map->Choices().seed + SALT;
	const auto cell = [](double v) { return int32_t(std::floor(v / CELL)); };
	for (int32_t j = cell(area.y0) - 1; j <= cell(area.y1); j++) for (int32_t i = cell(area.x0) - 1; i <= cell(area.x1); i++) {
		const double dice = Hash01(i, j, seed);
		if (dice > 0.5) continue; // Nowhere is it more likely than that.
		const Vec2 q{(i + Hash01(i, j, seed + 1)) * CELL, (j + Hash01(i, j, seed + 2)) * CELL};
		if (q.x < area.x0 || q.x >= area.x1 || q.y < area.y0 || q.y >= area.y1 || !place.map->Inside(q.x, q.y, 10)) continue;
		const double first = place.map->Height(q.x, q.y), z = place.Height(q);
		if (first < 1.5 || std::abs(first - z) > 1) continue;
		const Ground g = place.map->GroundAt(q.x, q.y, first);
		const double slope = place.map->Slope(q.x, q.y);
		double chance = 0.5 * g.rock + 0.07 * SmoothStep(0.06, 0.25, slope) + (dice < 0.02 && place.map->RiverDistance(q.x, q.y) < 25 ? 0.02 : 0) + 0.001;
		chance *= (1 - g.farm) * (1 - g.town) * (1 - 0.9 * g.sand) * (1 - g.marsh);
		if (dice >= chance || place.Wet(q)) continue;
		Stone s;
		const double kind = Hash01(i, j, seed + 3), large = Hash01(i, j, seed + 4);
		s.kind = slope > 0.2 && kind < 0.4 ? Stone::Kind::Ledge : kind < 0.75 ? Stone::Kind::Boulder : Stone::Kind::Group;
		s.size = 0.6 + 2.6 * large * large * large + (s.kind == Stone::Kind::Boulder ? 0 : 1.2); // Many small ones, a few large ones.
		/* A ledge lies across the slope. */
		const Vec2 down{place.map->Height(q.x + 3, q.y) - place.map->Height(q.x - 3, q.y), place.map->Height(q.x, q.y + 3) - place.map->Height(q.x, q.y - 3)};
		s.turn = s.kind == Stone::Kind::Ledge ? Atan2(down.x, -down.y) : Hash01(i, j, seed + 5) * 2 * PI;
		s.p = {q.x, q.y, z};
		/* Not where somebody has built. */
		const double room = s.size / 2 + 2;
		bool free = OwnerOf(place.lands, q) == 0 && !MarkAt(place.map, place.lands, q, 15);
		for (uint32_t id : place.net.Near(q.x - 20, q.y - 20, q.x + 20, q.y + 20)) { if (!free) break; const Edge &e = *place.net.GetEdge(id); if (const Hit h = NearestOf(e, q, false); h.distance < RulesOf(e).side + room && std::abs(e.Z(h.s) - z) < 8) free = false; }
		for (const SitePtr &site : sites) { if (!free) break; if ((site->Middle() - q).Length() < 400 && site->Distance(q) < room + 3) free = false; }
		if (free && place.buildings) for (const BuildingPtr &b : place.buildings->Near(q - Vec2{LONGEST, LONGEST}, q + Vec2{LONGEST, LONGEST})) if (b->Distance(q) < room + 2) { free = false; break; }
		if (free) for (const House &h : place.houses) if ((h.p.XY() - q).Length() < 12) { free = false; break; }
		if (free) for (const Paved &c : PavedIn(place.layout, place.rails, place.streets, q - Vec2{10, 10}, q + Vec2{10, 10})) if ((c.p - q).Length() < c.radius + room) { free = false; break; }
		if (free) out.push_back(s);
	}
	return out;
}

FieldLook LookOf(const Field &field, int day, int year)
{
	/* Each field has its own crop in each year, and rests now and then. */
	uint32_t crop = Hash(int32_t(field.seed), year, 5) % 7;
	if (crop == 0) return FieldLook::Meadow;
	int late = int(field.seed % 25) + (crop > 3 ? 20 : 0);
	if (day < 70 + late) return crop % 2 ? FieldLook::Ploughed : FieldLook::Green; // Winter grain is green early.
	if (day < 175 + late) return FieldLook::Green;
	if (day < 215 + late) return FieldLook::Ripe;
	if (day < 280 + late) return FieldLook::Harvested;
	return FieldLook::Ploughed;
}

} // namespace rv
