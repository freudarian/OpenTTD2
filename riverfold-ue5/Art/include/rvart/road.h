// Riverfold: how buses, trucks, trams and cars look. The rules say where each one is, what it carries and whose it is.
#pragma once
#include "goods.h"
#include "street.h"
#include <span>

namespace rv::art {

/** In the order of rv::RoadModels(). */
enum class Road : uint8_t { Cricket, Ladybird, Dragonfly, Swallowtail, Firefly, Magpie, Wagtail, Swift, Donkey, Ox, Bison, Mammoth, Hazel, Linden, Maple, SilverBirch, Oak, Boot, Quack, RollerSkate, Envelope, Parcel, Blocks, Crayon, Centipede, CottonReel, Drum, Domino,
	StagBeetle, Grasshopper, Glowworm, Silkworm, Ant, Butterfly, Chiffchaff, Redstart, Robin, Pony, Yak, MuskOx, Ibex, Reindeer, Larch, Rowan, Willow, Ginkgo, End };
constexpr double TRAM_WIRE = 5.2; ///< Height of the wire above the road for trams.

struct RoadArt {
	Road road = Road::Cricket;
	V3 company = Rgb(0xC8412F);
	Goods goods = Goods::People;      ///< Trucks and goods trams get another body for each.
	V3 colour = Rgb(0x2A2B2E);        ///< Of the load.
	double fill = 0;                  ///< 0 empty to 1 full.
	double doors = 0;                 ///< 0 closed to 1 open.
	bool turned = false;              ///< A tram that has changed its direction an odd number of times.
};

/** How far behind the front of the vehicle PoseRoad needs a place on the road, in metres. The first one is always 0. */
std::span<const double> HoldsOf(Road road);

/**
 * All pieces of a vehicle, always the same number in the same order for the same `road` and `goods`, so that each one can keep its instance.
 * A piece of -1 is not there now.
 * @param holds Places on the road, one for each of HoldsOf(road). Up is z.
 * @param travelled Metres that it has driven. It turns the wheels.
 */
void PoseRoad(const RoadArt &art, std::span<const V3> holds, double travelled, std::vector<Placement> &out);

/** Private cars. All are 4.5 m long. */
constexpr double CAR_HOLDS[] = {0, .85, 3.55};
/** @param look As in rv::Car. With the year it gives the kind of car, and its colour. The toy world has cars of its own, the same in all years. */
void PoseCar(uint8_t look, int year, std::span<const V3> holds, double travelled, std::vector<Placement> &out, bool toy = false);

/** Carts on the streets of towns until 1940, 6.5 m long with their horse, donkey or ox: its nose, the joint and the last axle. */
constexpr double CART_HOLDS[] = {0, 2.9, 5.6};
struct LifeView;
struct Deer;
/** Animals of a pack, in the order of Beast, of which those on farms only stand, graze and lie: how much larger we show them than they are made, metres of one round of their legs at their own size, and how their back goes up and down, so that the harness stays on it: twice in a round of a walk, once in a round of a run. */
constexpr struct PackBeast { double size, walk, run, walk_lift, walk_late, run_lift, run_late; } PACK_BEASTS[] = {{1, 1, 1, 0, 0, 0, 0}, {1.06, 1.25, 2.40, 0, 0, 0, 0}, {1.05, 1.35, 2.10, .034, -.64, .073, -2.44}, {.82, 2.20, 2.95, .023, -2.54, 0, 0}, {1, 1, 1, 0, 0, 0, 0}, {.88, 1, 1, 0, 0, 0, 0}, {1.05, 1, 1, 0, 0, 0, 0}, {1, 1, 1, 0, 0, 0, 0}, {.95, 1, 1, 0, 0, 0, 0}};
/**
 * @param look As in rv::Car. With the world it gives the kind, its load and its colours.
 * @param speed Metres a second. An animal stands, walks up to 1.7 and trots above that.
 * @param alone Only the cart, after an accident.
 * @param pack The animal is listed there, and only gives its harness. Not in the toy world, whose horse is of wood.
 */
void PoseCart(uint8_t look, std::span<const V3> holds, double speed, double travelled, Clime clime, bool dry, const LifeView &view, std::vector<Placement> &out, bool alone = false, std::vector<Deer> *pack = nullptr);

struct RoadMark {
	enum class Kind : uint8_t {
		Smoke,  ///< From the exhaust: a little when it starts, much for a breakdown.
		Front,  ///< White lamp. On a tram with two cabs, take the ones that point forward.
		Rear,   ///< Red lamp.
		Inside, ///< Warm light behind the windows.
		Spark,  ///< Where a tram touches its wire.
	} kind = Kind::Front;
	V3 at, way;
	double size = .1;
	int part = 0;                     ///< 0 for the first half, 1 for what comes behind a joint. See FramesOf.
};
std::vector<RoadMark> MarksOf(const RoadArt &art);
std::vector<RoadMark> CarMarksOf(); ///< The same for every car.
Frame CarFrame(std::span<const V3> holds);
/** Frames of both halves, for the marks and the camera. The second one is the same as the first when there is no joint. */
struct RoadFrames { Frame part[2]; };
RoadFrames FramesOf(const RoadArt &art, std::span<const V3> holds);

/** The doors on the side of the pavement (right: -y), at the height of the road, each with x to the pavement. Empty for trucks. */
std::vector<Frame> DoorsOf(const RoadArt &art, std::span<const V3> holds, bool left = false);

/** Vehicles beside each other: `which` counts from 0. `body` gets the road. */
std::vector<Placement> SampleRoad(int which, Shape &body);
constexpr int ROAD_SAMPLES = 7;

} // namespace rv::art
