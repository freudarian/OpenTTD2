// Riverfold: every building of a town, put together from pieces by rules.
#pragma once
#include "rvart/safe.h"
#include "industry.h"
#include <span>

namespace rv::art {

constexpr double CITY_BAY = 3.2, CITY_FLOOR = 3.3, CITY_BASE = 4.0, CITY_ROOF = 2.9; ///< Width of a bay; height of an upper floor, the ground floor and a steep roof.
constexpr double GLASS_ROUND = 2.4; ///< Radius of the corners of a glass tower.

/** What stands on a plot, in the order of rv::BuildingKind. */
enum class Town : uint8_t {
	GableHouse, Cottage, WingHouse, Merchant, Farmhouse, WorkersRow, Villa, GardenHouse, TownFlats, ModernFlats, TerracedFlats,
	Shop, Inn, Workshop, MarketHall, DepartmentStore, Offices, GlassTower, Supermarket, Warehouse,
	Chapel, Church, TownHall, School, PostOffice, Theatre, Museum, Hospital, Stadium, FireStation, Square, Park,
	End
};

/** A large piece that is `na` by `nb` times the same small one. */
struct PanelKind { int piece, one; V3 a; int na; V3 b; int nb; };
/** From large to small, in the order in which BuildTown looks for them. */
std::span<const PanelKind> PanelKinds();

struct TownArt {
	Town kind = Town::Cottage;
	uint64_t seed = 0;
	Frame frame;                      ///< Middle of the plot at the height of the ground floor, with x to the street.
	double width = 10, depth = 8;     ///< Of the plot. The width lies along the street.
	int floors = 1;
	double base = 1;                  ///< How far the walls must go down below the ground floor.
	double front = 0;                 ///< Free depth between the plot and the pavement.
	bool left = false, right = false; ///< A neighbour touches, on the side of -y or y.
	bool tones = false;           ///< Many colours for tall flats, most with a second tone. False: the five of version 35.
	bool settled = false;         ///< Places for cars and goods before a building lie on the land. False: level, as until version 35, and on a slope they hang in the air.
	double left_high = 1e9, right_high = 1e9; ///< The neighbour hides the wall up to here, in metres above `frame`. What is higher gets windows or a painting. 1e9: all of it is hidden, or plain.
	int year = 1900;                  ///< In which it was built.
	bool periods = false;         ///< Shops, flats and offices show when they were built: until 1920, until 1960 and after. False: all alike, as until version 43.
	bool panels = false;          ///< Walls, foundations and flat roofs in large pieces: it looks the same with fewer of them.
	bool village = false;         ///< Most of its shops are a baker, a general store or a smithy, that is a garage since 1925. Not in the hot and the toy world.
	SafeFunction<double(double x, double y)> ground; ///< Height of the land, seen from `frame`. Empty when it is flat.
	uint64_t town = 0;                ///< As Site::town.
	bool yard = false, varied = false; ///< As in Site.
	Clime clime = Clime::Mild;        ///< Hot: homes and shops with flat roofs, see adobe.h.
	bool dry = true;                  ///< Only for Hot. Without it these are wooden houses of the rainforest.
	bool dressed = false;             ///< Blinds, curtains, plants and lamps in the windows of large buildings, different in each. False: all alike, as until version 36.
	double trade = -1;                ///< How full the shops of the town are, 0 to 1: more or fewer stalls on squares and at market halls. Below 0: as until version 37. The picture only changes when TradeOf changes.
	double grass = 0, vines = 0;      ///< How much of them grows against the walls, 0 to 1: more at old houses. For Overgrow in yard.h.
	int now = 0;                      ///< The year of the game: what people put on their chimneys. 0: nothing.
	bool local = false;               ///< Buildings that belong to their region, see local.h. False: as until version 43.
	bool halls = false;               ///< Only for Hot: public buildings of the south, see adobe.h.
};

struct TownLook {
	std::vector<Placement> still;
	std::vector<Mover> moving;        ///< Flags, sails, lifts. Use MovedAt with the time in seconds.
	std::vector<Mark> marks;          ///< Lamps for the night.
};
/** `trade` in five steps, so that a square is not made again for every delivery. */
constexpr double TradeOf(double full) { return full < 0 ? -1 : full >= 1 ? 1 : static_cast<int>(full * 4 + .5) / 4.0; }
/** Whether stall i of n is open: always one, and all when the shops are full. */
constexpr bool StallOpen(double trade, int i, int n) { return trade < 0 || i < 1 + static_cast<int>(TradeOf(trade) * (n - 1) + .5); }
/** Every kind works, with any size close to that of the rules. Safe on any thread. */
TownLook BuildTown(const TownArt &art);

/** The best free spot on the paving of a square for a flock of pigeons, also when all stalls are open. `middle` is in the world, on the paving. @return How wide it is from there, at most 2.8 m. 0: there is none. */
double FlockSpot(const TownArt &square, V3 &middle);

/** A hall, a shed or the offices of an industry since 1950. BuildWorks uses it. */
struct PlantArt {
	Frame frame;                          ///< Middle of its floor, with x to the front.
	double width = 30, depth = 16, height = 10; ///< The width lies along the front.
	bool office = false, late = false;    ///< Late: as since 1985.
	uint64_t seed = 0, works = 0;         ///< Of this part, and of the whole industry for what its parts share.
	V3 accent{1, 1, 1};                   ///< Of its gates, signs and flags.
	Clime clime = Clime::Mild;
	bool dry = true;
	SafeFunction<double(double x, double y)> ground; ///< Height of the land, seen from `frame`.
	bool local = false;                   ///< As TownArt::local.
	int year = 0;                         ///< Only for that.
};
TownLook BuildPlant(const PlantArt &plant);

/** Whether a piece of BuildTown is a wall or a frame with a door that people use. x points out of it. */
bool IsFrontDoor(int piece);

/** Height of the roof above the ground floor, without chimneys. */
double TopOf(const TownArt &art);

/** Kinds to look at: `which` counts from 0 to TOWN_SAMPLES - 1. */
std::vector<Placement> SampleTown(int which);
constexpr int TOWN_SAMPLES = 17;

} // namespace rv::art
