// Riverfold: how airports look. The rules say where the runways, taxiways, stands and buildings are; everything here fits any layout.
#pragma once
#include "industry.h"
#include "plane.h"

namespace rv::art {

enum class Field : uint8_t { Grass, Town, City, Large, Commuter, Hub }; ///< Four sizes, and a small and a very large one of later times. A field for helicopters by itself is Town.

constexpr double TERMINAL_DEEP = 20, TERMINAL_BAY = 12, STAND_STOP = 12; ///< Depth and width of a bay, and how far the nose stops from the wall.

/** A place that looks along the x axis of its turn. */
struct Spot { V3 at; double turn = 0; int size = 0; };

struct AirportArt {
	Field field = Field::Town;
	struct Way { std::vector<V3> line; double width = 14; };
	struct Ramp { V3 at; double turn = 0, width = 40, deep = 40; }; ///< `at` is the middle; `deep` along x.
	struct Hall { V3 at; double turn = 0, length = 60; };           ///< `at`: middle of the wall on the side of the aircraft, and x points to them.
	std::vector<Way> runways;     ///< Two points each.
	std::vector<Way> taxiways;    ///< Any line. Those that meet join by themselves.
	std::vector<std::vector<V3>> guides; ///< Yellow lines to follow, for example the curves into the stands.
	double deep = 0;              ///< From the wall of the terminal to the edge of the lane along the stands. 0: as SizeOfStand says.
	std::vector<Ramp> ramps;      ///< More pavement, for example in front of a hangar.
	std::vector<Spot> stands;     ///< Where the nose stops, looking at the wall. Size 0 small, 1 middle, 2 large.
	std::vector<Hall> terminals;
	std::vector<Spot> towers;     ///< Middle of its ground. Size 0: as the field needs, or 1 to 4 for 18, 30, 45 or 60 m. That of a Commuter field stands on the roof: put it in the middle of the hall.
	std::vector<Spot> hangars;    ///< Middle of the door, looking out. Size as for stands.
	std::vector<Spot> pads;       ///< Middle of a field for helicopters.
	std::vector<Spot> radars, socks, fuel; ///< Only looks: put them where there is room. Fuel needs 24 x 14 m.
	V3 company = Rgb(0x2F6B5E);
	uint64_t seed = 0;
	Clime clime = Clime::Mild;   ///< Its buildings are those of its world: see PortLook().
	bool dry = true;             ///< Only for Hot: false where jungle grows.
	bool life = false;            ///< People at work, things along the walls and in hangars, and wear on the concrete.
	bool wait = false;            ///< Also the places of people who wait, in `people` of the look.
	bool local = false;           ///< Hangars and larger terminals belong to their region: see local.h.
	bool squares = false;         ///< A grass runway in bright squares, as until version 35.
};
struct StandSize { double wide, deep, wings; };
StandSize SizeOfStand(int size);
struct HangarSize { double wide, deep, high, door; }; ///< `door`: height of its opening.
HangarSize SizeOfHangar(int size);

/** The ground: runways, taxiways, stands, and all lines and numbers on them. A mesh that the game makes when the airport changes, as it does for roads. All heights follow the lines. */
Shape PaveAirport(const AirportArt &airport);
/** Buildings, lamps and signs. Radars and windsocks are among the moving parts: they always move. */
WorksLook BuildAirport(const AirportArt &airport);

/** What happens around an aircraft on its stand: always the same number of pieces. */
struct StandArt {
	Spot stand;
	bool bridge = false;       ///< A bridge for people from the terminal. Otherwise stairs on a truck.
	V3 company = Rgb(0x2F6B5E);
	const PlaneArt *plane = nullptr; ///< The one that stands there, or none.
	double served = 0;         ///< 0 nobody is at the aircraft, 1 all are. Go from one to the other in about 15 seconds.
	uint64_t seed = 0;
};
void PoseStand(const StandArt &art, std::vector<Placement> &out);
/** Doors of a hangar, `open` from 0 to 1. */
void PoseHangar(const Spot &hangar, double open, V3 company, std::vector<Placement> &out);
/** Truck that pushes an aircraft back. It is in front of the nose wheel. */
void PosePush(Plane plane, const Frame &frame, std::vector<Placement> &out);

/** 0 to 3: the four sizes, 4: a field for helicopters, 5: a stand from close by, 6: Commuter, 7: Hub. `body` gets the ground. */
std::vector<Placement> SampleAirport(int look, Shape &body);
constexpr int AIRPORT_SAMPLES = 8;

} // namespace rv::art
