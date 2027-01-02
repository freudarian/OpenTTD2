// Riverfold: how ships look. The rules say where each one is, what it carries and whose it is.
#pragma once
#include "goods.h"
#include "street.h"

namespace rv::art {

/** x points to the bow, y to the left and z up. z = 0 is the water, and the middle of the ship is at the origin. */
enum class Boat : uint8_t { ///< In the order of rv::ShipModels(), so that a number can be cast.
	Otter,     ///< Small steam boat for rivers.
	Beaver,    ///< Long and flat river barge.
	Duckling,  ///< Little ferry with a striped roof.
	Puffin,    ///< Paddle steamer.
	Gannet,    ///< Motor ferry with a sun deck.
	Albatross, ///< Large ferry.
	Skimmer,   ///< Hovercraft.
	Walrus,    ///< Steam coaster.
	Narwhal,   ///< Cargo ship with cranes.
	BlueWhale, ///< Very large one.
	Herring,   ///< Small tanker.
	Sturgeon,  ///< Large tanker.
	PaperBoat, ///< Ferry of the toy world, small enough for canals.
	Teacup,    ///< Large ferry with three cups.
	Bathtub,   ///< For cargo on rivers and canals.
	ToyCrate,  ///< Cargo ship with cranes.
	Bottle,    ///< Tanker.
	Porpoise,  ///< Motor coaster with two masts.
	Pilchard,  ///< Coastal tanker.
	Swordfish, ///< Very large tanker.
	Manatee,   ///< Long river boat.
	FinWhale,  ///< For containers.
	Petrel,    ///< Fast ferry on two hulls.
	Kittiwake, ///< Electric ferry, the same at both ends.
	Beluga,    ///< Cargo ship without a crew.
	FlyingFish, ///< Small ferry on foils.
	Bowhead,   ///< Cargo ship with stiff sails.
	Marlin,    ///< Tanker with turning cylinders.
	End
};
struct BoatSize { double length, beam, draught, high; }; ///< Never more than in the rules. `high`: above the water.
BoatSize SizeOf(Boat boat);
int BodyPiece(Boat boat);
/** Where people step on board, on the side of y: from the middle of the ship at the water. False for ships without passengers. */
bool BoardAt(Boat boat, V3 &at);

struct BoatArt {
	Boat boat = Boat::Otter;
	V3 company = Rgb(0x2F6B5E);
	Goods look = Goods::Heap;    ///< What lies in the holds of a cargo ship. Ferries and tankers don't use it.
	V3 goods = Rgb(0x2A2B2E);    ///< Its colour.
	double fill = 0;             ///< 0 empty to 1 full.
	double travelled = 0;        ///< Metres, less when it went back. It turns the paddles.
	double time = 0;             ///< Seconds. It turns the radar, sails, and the propellers of the Skimmer.
	bool running = true;         ///< Whether the propellers of the Skimmer turn, and its cushion is full of air. The Flying fish stands on its foils.
	double side = 1;             ///< Where the quay is: 1 left, -1 right.
	double cranes = 0;           ///< Seconds since it began to load or unload. 0 when it does not: then its cranes lie down.
};
Frame BodyOf(const BoatArt &boat, const Frame &frame); ///< A hovercraft rests lower, and a ship on foils sails higher. The driver sits in this.
/** All pieces of a ship, always the same number in the same order for the same kind of goods. A piece of -1 is not there now. */
void PoseBoat(const BoatArt &boat, const Frame &frame, std::vector<Placement> &out);

struct BoatMark {
	enum class Kind : uint8_t {
		Smoke, ///< From the funnel, while it sails.
		Mast,  ///< White lamp.
		Left,  ///< Red lamp on the left side,
		Right, ///< and green on the right.
		Inside, ///< Warm light behind the windows.
		Wake   ///< Where the bow cuts the water: waves start here, on both sides.
	} kind = Kind::Smoke;
	V3 at;     ///< In the frame of the ship.
	double size = .3;
};
std::vector<BoatMark> MarksOf(Boat boat);

/** 0 river boats, 1 ferries, 2 the large ferry and the hovercraft, 3 coasters, 4 the ship with cranes and the large tanker, 5 the largest. `body` gets the water. */
std::vector<Placement> SampleBoats(int look, Shape &body);
constexpr int BOAT_SAMPLES = 6;

} // namespace rv::art
