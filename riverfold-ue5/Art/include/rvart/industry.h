// Riverfold: industries put together from pieces. Only how they look: the rules say which part stands where, and how busy it is.
#pragma once
#include "rvart/safe.h"
#include "street.h"

namespace rv::art {

/* ---- Sizes that the pieces and the rules share. ---- */

constexpr double BAY_WIDE = 4, STOREY = 3.2;             ///< Of a part of a wall. The rules stretch it a little, so that each hall gets whole bays.
constexpr double SPAN_SMALL = 8.5, SPAN_LARGE = 13;      ///< Widths of roofs.
constexpr double WORKS_PITCH = .62;
constexpr double STACK_HIGH = 4, STACK_RADIUS = 2, STACK_THIN = .965; ///< A ring of a chimney, and how much thinner each one is than that below.
constexpr double HEADFRAME_HIGH = 24, COOLER_HIGH = 42, SILO_HIGH = 3, CROP_WIDE = 4;

/** Parts, in the order of rv::PartKind. */
enum class Part : uint8_t { Hall, Shed, Office, Barn, Silo, Tank, Chimney, Cooler, Headframe, Pump, Crane, Belt, Windmill, Tower, Yard, Heap, Pond, Pier, End };
/** How the buildings look. The game chooses one for each kind of industry. */
enum class Style : uint8_t {
	Mine,  ///< Red bricks and slate.
	Power, ///< Dark red bricks with high windows.
	Farm,  ///< Painted boards and red tiles.
	Mill,  ///< Pale bricks and red tiles.
	Ore,     ///< Dark bricks, slate and red steel. For mines of iron and copper.
	Quarry,  ///< Pale stone colours. Its yard is a pit with walls of rock.
	Forest,  ///< Sheds of dark boards, and logs.
	Sawmill, ///< Painted boards, logs and planks.
	Oil,     ///< Light boards and green steel. For oil fields and refineries.
	Steel,   ///< Dark bricks and dark steel, with a furnace.
	Factory, ///< Red bricks, roofs like the teeth of a saw.
	Food,    ///< Cream bricks, and a giant can in the yard.
	Port,    ///< Red bricks and cranes on legs, with cargo on the quay.
	Site,    ///< Building yard: boards, a tower crane and a house that is half done.
	Bank,    ///< Pale stone with columns.
	Paper,   ///< Light bricks, logs and rolls of paper. For paper works and printers.
	Gems,    ///< Sand coloured boards and red tiles. For mines of gems.
	Fruit,   ///< White boards, orange trees and boxes with fruit.
	Rubber,  ///< Green boards, and trees with cups.
	Spring,  ///< Blue and white, with wind pumps. Also for the water tower.
	Fishing, ///< Boards in the colours of a harbour. Its yard has boats and nets.
	Buttons, ///< From here on for the toy world, in bright colours: a hill of buttons,
	Yarn,    ///< balls of yarn,
	Paint,   ///< ponds of paint,
	Berries, ///< bushes with berries that shine,
	Kites,
	Plush,   ///< a large bear,
	Jam,     ///< jars of jam,
	Breeze,  ///< and a very large pinwheel.
	End
};

/** All kinds of industries, in the order of rv::Works. */
enum class Trade : uint8_t {
	CoalMine, IronMine, Quarry, Forest, Farm, FishingGround, OilWells,
	PowerStation, Steelworks, Sawmill, Mill, FoodWorks, Refinery, Factory, BuildingYard, ExportPort, Bank,
	PaperWorks, Printer, GoldMine,
	FruitFarm, CopperMine, Smelter, RubberFarm, GemMine, Spring, WaterTower, LumberWorks, Workshop,
	ButtonHill, YarnMeadow, PaintSpring, MoonberryGrove, KiteWorks, PlushWorks, JamKitchen, BreezeTower,
	OilRig, ///< At sea: use BuildRig in harbour.h.
	End
};
/** What to fill in WorksArt for a kind of industry. */
Style StyleOf(Trade trade);
V3 GoodsOf(Trade trade);
enum class Grow : uint8_t;
Grow GrowOf(Trade trade); ///< For its fields.

/** 0: the old way, 1: since 1950, 2: since 1985. For stations and works. */
constexpr int ModernOf(int year) { return year < 1950 ? 0 : year < 1985 ? 1 : 2; }
struct WorksPart {
	Part kind = Part::Hall;
	V3 at;           ///< Middle of its floor.
	double turn = 0;
	double width = 20, depth = 10, height = 8;
	bool later = false; ///< It came when the industry grew. These stand at the end of the list, in the order in which they came: then all that stood there stays as it was.
	double built = 1;   ///< Below 1 it is still being built: 0 to 1 over the time that this takes. The picture only changes with WorksStage.
	int year = 0;       ///< In which it was built. Halls, sheds and offices of works look like it since 1950 and again since 1985, when `varied`. 0: the old look. Not at farms, mines, mills and woods, and not in the toy world.
};
/** Build an industry again when this changes for one of its parts. */
int WorksStage(double built);
struct WorksArt {
	Style style = Style::Mine;
	std::vector<WorksPart> parts;
	uint64_t seed = 0;
	V3 goods = Rgb(0x2A2B2E); ///< Colour of what lies on its heaps and belts.
	Clime clime = Clime::Mild; ///< Of the map: logs and dark wooden roofs in the north, and pale blocks with flat or round roofs in the dry south.
	bool dry = true;          ///< Only for Hot: false where jungle grows. Then boards and thatch.
	bool settled = false;     ///< Stones before a gate that stand above the land get walls around them, as a place to load. Needs `ground`.
	int year = 1950;          ///< Only for parts that are being built: poles of wood or steel, and machines.
	bool ways = false;        ///< Worn ways from door to door, with people who work there. Only with `varied`.
	bool varied = false;      ///< Every industry gets its own shapes, colours and small things. The game should set it.
	bool local = false;       ///< As TownArt::local, for halls, sheds and offices.
	SafeFunction<double(double x, double y)> ground; ///< Height of the land in the world, for the small things. Empty: as high as the nearest part.
};

/* ---- What comes out. ---- */

/** Something that moves. Each one keeps still until its industry wakes. */
struct Mover {
	enum class Way : uint8_t {
		Turn,  ///< Around the x axis of its frame. `speed` in radians for each second.
		Slide, ///< Along the y axis, from its place over `range` metres, and then again from the start. `speed` in metres for each second.
		Lift,  ///< Up along z over `range` metres and down again.
		Shuttle, ///< The same along y.
		Swing, ///< To both sides around the z axis, as Sway.
		Sway,  ///< To both sides around the y axis, over `range` radians. `speed` in swings for each second.
	} way = Way::Turn;
	Placement part;
	double speed = 1, range = 0, phase = 0;
	int least = 0; ///< It is only there when the industry is at least this busy, 0 to 100.
};
/** Where a mover is. `run` is the time that its industry has worked: add `seconds * life / 100` to it in each frame. */
Frame MovedAt(const Mover &mover, double run);

/* ---- Farm animals. ---- */

struct Deer; // life.h
/** Whether a piece is the body of a farm animal: a cow on its feet or lying, a sheep, a pig or a hen. Who lists animals, still or moving, only lists this one piece: PoseStock gives it a head, a tail and a coat, so that nobody can forget those. */
bool IsStock(int piece);
/** An animal that was listed among still pieces, such as a hen in a garden. Its place decides what it does when. */
Mover StockOf(const Placement &body);
/**
 * Adds all its pieces, as it grazes, looks around or lies there. Without a colour of its own it gets a coat.
 * @param seconds The time of the world, not of its farm: animals don't graze faster when more goods leave.
 * @param pack The animal is listed there, and gives no pieces. Then some sheep are goats, and some pigs lie down.
 */
void PoseStock(const Mover &body, double seconds, std::vector<Placement> &out, std::vector<Deer> *pack = nullptr);
/** Adds what a mover is now, animals too. */
void PoseMover(const Mover &mover, double run, std::vector<Placement> &out);

/** Place for something that the engine makes. */
struct Mark {
	enum class Kind : uint8_t { Smoke, Steam, Dust, Lamp, Flame } kind = Kind::Smoke;
	V3 at;
	double size = 1; ///< Radius of the opening, or how far a lamp reaches.
};

/** Somebody who works at one place. See PoseCrew in build.h. */
enum class Doing : uint8_t { Hammer, Shovel, Sweep, Point, Look, Cheer, Wave, Drum, Blow, End }; ///< Blow: plays a trumpet.
struct Crew {
	Frame at;                     ///< On the ground, or on the boards of a scaffold. x is where they look.
	Doing doing = Doing::Look;
};
/** A worn way on the ground of an industry, from a door or a heap to the others. */
struct WorksWay {
	std::vector<V3> line;     ///< On the land, about 2 m from each other.
	bool door = false;        ///< It begins at a door: people come out there.
};

struct WorksLook {
	std::vector<Placement> still;
	std::vector<Mover> moving;
	std::vector<Mark> marks;
	std::vector<WorksWay> ways; ///< Only with WorksArt::ways, or `life` of a harbour or airport.
	Shape body;                 ///< Their ground, where the land lies. The rest are pieces.
	std::vector<Crew> crew;     ///< As `ways`. For a day on which it works.
	std::vector<Placement> people; ///< Of a harbour or airport with `wait`: where people stand who wait there, see CrowdOn in wait.h.
};
/** Pieces, moving parts and marks of an industry. It always gives the same for the same industry, and is safe on any thread. */
WorksLook BuildWorks(const WorksArt &works);

/** How a field looks, in the order of rv::FieldLook. */
enum class Crop : uint8_t { Ploughed, Green, Ripe, Harvested, Meadow };
/** What grows on a field. An orchard keeps its trees all year: only Crop::Ripe has fruit on them. */
enum class Grow : uint8_t { Grain, Fruit, Yarn };
struct FieldArt {
	V3 corner[4];     ///< Counterclockwise seen from above. Only x and y count.
	Crop crop = Crop::Green;
	Grow grow = Grow::Grain; ///< See GrowOf.
	uint64_t seed = 0;
	SafeFunction<double(double x, double y)> ground; ///< Height of the land. Empty when it is flat.
};
std::vector<Placement> BuildField(const FieldArt &field);
/** Hedges and trees around a field. They stay when the crop changes. */
std::vector<Placement> BuildHedges(const FieldArt &field);

constexpr int WORKS_SAMPLES = 33;
/** Industries to look at and to measure: 0 coal mine, 1 power station, 2 farm with fields, 3 mill, 4 iron ore mine, 5 quarry, 6 forest, 7 sawmill, 8 oil field, 9 steelworks, 10 factory, 11 food works, 12 fishing ground, 13 refinery, 14 export port, 15 building yard, 16 bank, 17 paper works 18 printing works, 19 gold mine, 20 fruit farm, 21 rubber farm, 22 gem mine, 23 spring, 24 water tower, 25 button hill, 26 yarn meadow, 27 paint spring, 28 moonberry grove, 29 kite works, 30 plush works, 31 jam kitchen and 32 breeze tower. `run` is the time that it has worked, or less than 0 when it is asleep. */
/** `steps`: how often it grew, 0 to 3. `built` belongs to its newest part. With `body` a varied one has its worn ways, and their ground goes there. */
std::vector<Placement> SampleWorks(int which, double run, bool varied = false, uint64_t seed = 0, Clime clime = Clime::Mild, bool dry = true, int steps = 0, double built = 1, Shape *body = nullptr);

} // namespace rv::art
