// Riverfold: how trains look. The rules say where each vehicle is, what it carries and whose it is.
#pragma once
#include "goods.h"
#include "street.h"

namespace rv::art {

/** Vehicles. x points forward, y to the left and z up. z = 0 is the top of the rails, and the rails lie at y = -.75 and .75. */
enum class Car : uint8_t { ///< In the order of rv::TrainModels(), so that a number can be cast.
	Kestrel,      ///< Steam locomotive with six large wheels and its own coal and water, for all kinds of trains.
	Molehill,     ///< Small steam locomotive with a round tank over its boiler.
	Badger,       ///< Heavy one: a boiler between two engines that turn in bends.
	Marigold,     ///< Fast and smooth one, with a tender.
	Lantern,      ///< Diesel railcar of the thirties with a cab at both ends.
	Juniper,      ///< Diesel with round noses.
	Granite,      ///< Strong diesel on twelve wheels.
	Comet,        ///< Fast diesel with a long nose.
	Tundra,       ///< Modern diesel.
	Breeze,       ///< Coach with a cab in front. Two of them, back to back, are a train: the second one is `turned`.
	Coach,        ///< For passengers, with doors at both ends.
	Coal,         ///< Steel wagon for coal, ore, stone and sand.
	Grain,        ///< High wooden wagon for grain.
	Van,          ///< Closed wooden wagon.
	Flat,         ///< Wagon with stakes, for everything long.
	Tank,         ///< For everything that flows.
	Cattle,       ///< Wagon with open boards, for animals.
	Panorama,     ///< Coach with large windows.
	Hopper,       ///< Steel wagon that opens below.
	GrainHopper,  ///< Closed one, with a round roof.
	SlidingVan,   ///< With walls that slide.
	LongFlat,     ///< For wood, steel and containers.
	LongTank,     ///< Large and shiny.
	Straw,        ///< Two floors for animals.
	SwiftCoach,   ///< Modern coach.
	Bluebell,     ///< Electric locomotive with two long noses that turn in bends.
	Thistle,      ///< Heavy electric locomotive on twelve wheels.
	Larkspur,     ///< Fast electric locomotive.
	/* Monorail. They ride on a beam, see way.h. */
	Heron,        ///< Express with a long beak.
	Buffalo,      ///< Heavy one with horns.
	Damselfly,    ///< Coach with a cab in front, sold in pairs as Breeze.
	Peregrine,    ///< The fastest one.
	BeamCoach,
	BeamHopper,   ///< Two tubs, one on each side of the beam.
	BeamSilo,     ///< Three closed bins for grain.
	BeamVan,
	BeamFlat,
	BeamTank,
	BeamStable,   ///< For animals.
	/* Maglev. They float above a guideway. */
	Moonbeam,     ///< Express.
	Whisper,      ///< Coach with a cab in front, sold in pairs.
	Glacier,      ///< Heavy one.
	Meteor,       ///< The fastest one.
	GlideCoach,
	GlideHopper,  ///< Closed by two shells.
	GlideSilo,
	GlideVan,
	GlideFlat,    ///< With a hood over the goods.
	GlideTank,    ///< A drop on its side.
	GlideStable,
	Teapot,       ///< Steam locomotive of the toy world: the spout is its chimney.
	TickTock,     ///< Wound up with a key on its roof.
	Nutcracker,   ///< Strong one: his eyes are the windscreen.
	Zipper,       ///< Fast, with a cab at both ends.
	BiscuitCoach, ///< Coach made of a biscuit tin.
	ButtonTub,    ///< Open wagon like a wash tub.
	ToyChest,     ///< Closed.
	Tray,         ///< Flat, with clothes pegs as stakes.
	PaintPots,    ///< For everything that flows.
	CreamCoach,   ///< A cake.
	BigButtonTub,
	TreasureChest,
	LongTray,
	PaintBarrels,
	/* Later ones. */
	Primrose,     ///< Electric coach with a cab in front, sold in pairs as Breeze.
	Foxglove,     ///< Fast electric locomotive with ribs along its sides.
	Gentian,      ///< The fastest one on rails, with a long nose.
	Edelweiss,    ///< Tall and strong electric locomotive.
	Clover,       ///< With hydrogen in tanks on its roof, sold in pairs.
	Aspen,        ///< Locomotive between whose cabs large round tanks lie.
	ArrowCoach,   ///< For the Gentian.
	QuickHopper,
	QuickSilo,
	QuickVan,
	QuickFlat,
	QuickTank,
	QuickStable,
	End
};
struct CarSize {
	double length; ///< Between the ends of the buffers. Vehicles stand exactly this far behind each other.
	double pivot;  ///< From the middle to each of the two places that follow the track.
};
CarSize SizeOf(Car car);
/** Where people get on and off, on both sides. */
struct CarDoor { double x, wide, low, high; bool swings; };
std::vector<CarDoor> DoorsOf(Car car); ///< Empty for wagons and engines.

struct CarArt {
	Car car = Car::Kestrel;
	V3 company = Rgb(0x2F6B5E);
	V3 goods = Rgb(0x2A2B2E); ///< Colour of the load.
	double fill = 0;          ///< 0 empty to 1 full.
	bool turned = false;      ///< It stands with its back to the front of the train.
	Goods look = Goods::Logs; ///< What lies on a flat wagon: Logs, Stack, Rolls or Containers. Other wagons don't use it.
	bool wire = true;         ///< An electric locomotive reaches up to the wire. It lies down in a depot.
	bool toy = false;         ///< In the toy world, trains that are the same in all worlds are dressed as what they are called.
};
/**
 * All pieces of a vehicle, always the same number in the same order, so that each one can keep its instance.
 * A piece of -1 is not there now, such as the load of an empty wagon.
 * @param front, back Places on the track at `pivot` before and behind its middle: x along the track to the front of the train, z up.
 * @param travelled Metres that the train has gone, less when it went back. It turns the wheels.
 */
void PoseCar(const CarArt &car, const Frame &front, const Frame &back, double travelled, std::vector<Placement> &out);
/** The open doors of a coach, on the left (y above 0) or the right side of its body: a dark opening and its leaves beside it. `open` 0 to 1. At 0 there is nothing to add. */
void PoseCarDoors(const CarArt &car, const Frame &body, bool left, double open, std::vector<Placement> &out);
/** Frame of the body, for marks and for the camera. */
Frame BodyOf(const CarArt &car, const Frame &front, const Frame &back);

struct CarMark {
	enum class Kind : uint8_t {
		Smoke, ///< From the chimney or the exhaust, when the engine works.
		Steam, ///< From the cylinders, when it starts.
		Front, ///< White lamp, lit on the first vehicle.
		Rear,  ///< The same place, red on the last vehicle.
		Inside, ///< Warm light behind the windows.
		Spark  ///< Where the wire is touched, now and then.
	} kind = Kind::Smoke;
	V3 at;     ///< In the frame of the body.
	V3 way;    ///< Where it blows or shines.
	double size = .1;
};
std::vector<CarMark> MarksOf(Car car);

/** Two trains in a bend with a radius of 300 m, one of coaches and one of wagons that are empty, half full and full. `body` gets the tracks. */
std::vector<Placement> SampleTrains(Shape &body);
/** Kinds beside each other: 0 steam, 1 and 2 diesel, 3 electric, 4 old wagons, 5 new wagons, 6 coaches, 7 to 9 monorail and 10 to 12 maglev. */
std::vector<Placement> SampleCars(int look, Shape &body);
constexpr int CAR_SAMPLES = 13;

} // namespace rv::art
