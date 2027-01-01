// Riverfold: rules that put the pieces of trains on the track.
#include "rvart/train.h"
#include "cargo.h"
#include "rvart/way.h"
#include "rvart/safe.h"
#include <algorithm>

namespace rv::art {

namespace {

const V3 COAL = Rgb(0x2A2B2E);

/** Large wheels of a steam locomotive, three on each side, and the rods that turn them. The models use the same numbers. */
struct Gear { int axle, coupling, rod, piston; double radius, crank, length, step; };
const Gear KESTREL{piece::KESTREL_AXLE, piece::KESTREL_COUPLING, piece::KESTREL_ROD, piece::KESTREL_PISTON, .80, .32, 2.5, 1.9};
const Gear MOLEHILL{piece::MOLEHILL_AXLE, piece::MOLEHILL_COUPLING, piece::MOLEHILL_ROD, piece::SHORT_PISTON, .56, .25, 2.0, 1.6};
const Gear BADGER{piece::BADGER_AXLE, piece::BADGER_COUPLING, piece::BADGER_ROD, piece::SHORT_PISTON, .62, .28, 1.75, 1.45};
const Gear MARIGOLD{piece::MARIGOLD_AXLE, piece::MARIGOLD_COUPLING, piece::MARIGOLD_ROD, piece::MARIGOLD_PISTON, .98, .34, 2.75, 2.1};
const Gear BLUEBELL{piece::BADGER_AXLE, piece::BADGER_COUPLING, -1, -1, .62, .28, 0, 1.45};

/** A part that does not bend. It rests on two places on the track, `half` before and behind its middle. */
struct Rigid {
	int piece = -1;
	double at = 0;              ///< Its middle, before that of the vehicle.
	double half = 0;            ///< 0: it turns around one place.
	bool back = false;          ///< It looks to the back of the vehicle.
	const Gear *gear = nullptr;
	double middle = 0;          ///< Place of the middle one of the large wheels.
	int extra = -1;             ///< Another piece at the same place, such as coal.
	V3 colour{};                ///< Of that one.
};
/** Wheels that follow the track, with a frame around them. */
struct Truck { int piece; double at; std::vector<double> axles; double radius = .46; int axle = piece::BOGIE_AXLE; bool back = false; double lift = 0; }; ///< lift: height of what the wheels roll on.
struct Layout {
	CarSize size;
	std::vector<Rigid> parts;
	std::vector<Truck> trucks;
	struct { int piece = -1; double low = 0, high = 0, x = 1, y = 1; } load;             ///< Heights of an almost empty and of a full wagon.
	struct { double length = 0, high = 0, half = 1.2; bool animals = false; int floors = 1; double rise = 0; } deck; ///< For goods in rows.
	std::vector<double> bows;   ///< Places of the pieces that reach for the wire...
	double roof = 0;            ///< ...and how high they stand.
	V3 key{};                   ///< Foot of the key that turns while it drives. Height 0: none.
	std::vector<CarMark> marks;
};

using Kind = CarMark::Kind;
void Lamps(Layout &p, double y, double z, double in = .42) { const double x = p.size.length / 2 - in; for (double u : {y, -y}) for (double k : {1.0, -1.0}) for (Kind kind : {Kind::Front, Kind::Rear}) p.marks.push_back({kind, {k * x, u, z}, {k, 0, 0}, .1}); }
void Inside(Layout &p, std::initializer_list<double> xs, double z, double size = 2.5) { for (double x : xs) p.marks.push_back({Kind::Inside, {x, 0, z}, {0, 0, -1}, size}); }
void Smoke(Layout &p, double x, double z, double size = .2) { p.marks.push_back({Kind::Smoke, {x, 0, z}, {0, 0, 1}, size}); }
void Steam(Layout &p, double x, double z) { for (double y : {-1.2, 1.2}) p.marks.push_back({Kind::Steam, {x, y, z}, {x > 0 ? .5 : -.5, y, -.2}, .08}); }
/** One body on two trucks. */
void Simple(Layout &p, int body, int truck, std::vector<double> axles, double radius, int axle)
{
	p.parts = {{body, 0, p.size.pivot}};
	for (double k : {1.0, -1.0}) p.trucks.push_back({truck, k * p.size.pivot, axles, radius, axle, k < 0});
}
/** One body on four or eight painted wheels. */
void Toy(Layout &p, int body) { p.parts = {{body, 0, p.size.pivot}}; for (double k : {1.0, -1.0}) p.trucks.push_back({piece::TOY_BOGIE, k * p.size.pivot, {1, -1}, .50, piece::TOY_AXLE, k < 0}); }
/** One body that rides on a beam, or floats. `front`: its front wheels stand further back, below the nose. */
void Beam(Layout &p, int body, double front = 0) { p.parts = {{body, 0, p.size.pivot}}; for (double k : {1.0, -1.0}) p.trucks.push_back({piece::BEAM_BOGIE, k > 0 && front > 0 ? front : k * p.size.pivot, {.95, -.95}, .40, piece::BEAM_TYRE, k < 0, BEAM_HIGH}); }
void Glide(Layout &p, int body, double front = 0) { p.parts = {{body, 0, p.size.pivot}}; for (double k : {1.0, -1.0}) p.trucks.push_back({piece::GLIDE_SKI, k > 0 && front > 0 ? front : k * p.size.pivot, {}, 1, -1, k < 0}); }

const std::vector<double> TWO{1.35, -1.35}, SIX{1.75, 0, -1.75}, SMALL_TWO{1.25, -1.25}; ///< Places of axles, as the models of their frames have them.

Layout LayoutOf(Car car)
{
	Layout p;
	switch (car) {
		case Car::Kestrel:
			p.size = {12.3, 3.9};
			p.parts = {{piece::KESTREL, 0, 3.9, false, &KESTREL, 0, piece::KESTREL_COAL, COAL}};
			for (double k : {1.0, -1.0}) p.trucks.push_back({-1, k * 3.9, {0}, .48, piece::KESTREL_AXLE_SMALL});
			Smoke(p, 4.70, 4.12); Steam(p, 4.45, .55); Lamps(p, .95, 1.62); Inside(p, {-3.0}, 2.9, 1.2);
			break;
		case Car::Molehill:
			p.size = {9.6, 2.6};
			p.parts = {{piece::MOLEHILL, 0, 2.6, false, &MOLEHILL}};
			Smoke(p, 3.36, 4.05, .16); Steam(p, 3.6, .35); Lamps(p, .92, 1.42, .52); Inside(p, {-2.4}, 2.7, 1.2);
			break;
		case Car::Badger:
			p.size = {19.2, 6.2};
			p.parts = {{piece::BADGER, 0, 6.2}, {piece::BADGER_FRONT, 6.2, 0, false, &BADGER, -.35}, {piece::BADGER_BACK, -6.2, 0, true, &BADGER, -.35}};
			for (double k : {1.0, -1.0}) p.trucks.push_back({-1, k * 6.2, {2.45}, .44, piece::KESTREL_AXLE_SMALL, k < 0});
			Smoke(p, 2.88, 4.17, .26); Steam(p, 9.0, .4); Steam(p, -9.0, .4); Lamps(p, .95, 1.70, .75); Inside(p, {-2.5}, 3.0, 1.3);
			break;
		case Car::Marigold:
			p.size = {19.8, 6.6};
			p.parts = {{piece::MARIGOLD, 3.2, 4.0, false, &MARIGOLD, -.15}, {piece::MARIGOLD_TENDER, -6.3, 2.0}};
			p.trucks = {{-1, 7.5, {1.05, -1.05}, .46, piece::KESTREL_AXLE_SMALL}, {-1, -1.1, {0}, .54, piece::KESTREL_AXLE_SMALL}, {piece::BOGIE, -4.3, {1.1, -1.1}}, {piece::BOGIE, -8.3, {1.1, -1.1}}};
			Smoke(p, 7.3, 4.10, .22); Steam(p, 7.9, .75); Lamps(p, .90, 1.62, .55); Inside(p, {-1.3}, 3.2, 1.2);
			break;
		case Car::Lantern:
			p.size = {19.0, 6.5};
			Simple(p, piece::LANTERN, piece::MODERN_BOGIE, SMALL_TWO, .46, piece::DISC_AXLE);
			Smoke(p, 0, 3.85, .12); Lamps(p, .72, 1.68, .6); Lamps(p, 0, 3.38, 1.0); Inside(p, {-6.0, -3.0, 0, 3.0, 6.0}, 2.9);
			break;
		case Car::Juniper:
			p.size = {15.2, 4.8};
			Simple(p, piece::JUNIPER, piece::MOTOR_BOGIE, TWO, .50, piece::DISC_AXLE);
			Smoke(p, 0, 4.0, .16); Lamps(p, .78, 1.42, .75); Inside(p, {-5.2, 5.2}, 3.0, 1.2);
			break;
		case Car::Granite:
			p.size = {19.8, 6.6};
			Simple(p, piece::GRANITE, piece::MOTOR_BOGIE_SIX, SIX, .50, piece::DISC_AXLE);
			Smoke(p, -.9, 3.8, .22); Lamps(p, .56, 1.76, .75); Inside(p, {-6.8, 6.8}, 3.1, 1.3);
			break;
		case Car::Comet:
			p.size = {17.8, 5.8};
			Simple(p, piece::COMET, piece::MOTOR_BOGIE, TWO, .50, piece::DISC_AXLE);
			Smoke(p, 0, 3.9, .18); Lamps(p, .80, 1.48, .65); Inside(p, {-6.0, 6.0}, 3.0, 1.2);
			break;
		case Car::Tundra:
			p.size = {20.0, 6.7};
			Simple(p, piece::TUNDRA, piece::MOTOR_BOGIE_SIX, SIX, .50, piece::DISC_AXLE);
			Smoke(p, 0, 4.0, .14); Lamps(p, 1.08, 1.69, .55); Inside(p, {-8.0, 8.0}, 3.0, 1.2);
			break;
		case Car::Breeze:
			p.size = {19.8, 6.6};
			Simple(p, piece::BREEZE, piece::MODERN_BOGIE, SMALL_TWO, .46, piece::DISC_AXLE);
			Lamps(p, 1.06, 1.63, .5); Inside(p, {-7.0, -3.5, 0, 3.5, 7.0}, 3.0);
			break;
		case Car::Bluebell:
			p.size = {14.8, 4.6};
			p.parts = {{piece::BLUEBELL, 0, 4.6}, {piece::BLUEBELL_NOSE, 4.6, 0, false, &BLUEBELL}, {piece::BLUEBELL_NOSE, -4.6, 0, true, &BLUEBELL}};
			p.bows = {0}; p.roof = 3.64;
			Lamps(p, .95, 1.50, .55); Inside(p, {-1.5, 1.5}, 3.0, 1.5);
			p.marks.push_back({Kind::Spark, {0, 0, WIRE_HIGH}, {0, 0, 1}, .08});
			break;
		case Car::Thistle:
			p.size = {18.4, 6.0};
			Simple(p, piece::THISTLE, piece::MOTOR_BOGIE_SIX, SIX, .50, piece::DISC_AXLE);
			p.bows = {5.2, -5.2}; p.roof = 3.66;
			Lamps(p, .92, 1.62, .6); Inside(p, {-7.0, -2.5, 2.5, 7.0}, 3.0, 1.4);
			p.marks.push_back({Kind::Spark, {-5.2, 0, WIRE_HIGH}, {0, 0, 1}, .08});
			break;
		case Car::Larkspur:
			p.size = {18.0, 5.8};
			Simple(p, piece::LARKSPUR, piece::MOTOR_BOGIE, TWO, .50, piece::DISC_AXLE);
			p.bows = {5.1, -5.1}; p.roof = 3.74;
			Lamps(p, 1.06, 1.42, .5); Inside(p, {-6.8, -2.4, 2.4, 6.8}, 3.0, 1.4);
			p.marks.push_back({Kind::Spark, {-5.1, 0, WIRE_HIGH}, {0, 0, 1}, .08});
			break;
		case Car::Coal:
			p.size = {10.4, 2.9};
			Simple(p, piece::COAL_WAGON, piece::BOGIE, {1.1, -1.1}, .46, piece::BOGIE_AXLE);
			p.load = {piece::LOAD_LUMPS, 1.62, 2.72};
			Lamps(p, 1.1, 1.36);
			break;
		case Car::Grain:
			p.size = {11.6, 3.5};
			Simple(p, piece::GRAIN_WAGON, piece::BOGIE, {1.1, -1.1}, .46, piece::BOGIE_AXLE);
			p.load = {piece::LOAD_GRAIN, 1.62, 2.92};
			Lamps(p, 1.1, 1.36);
			break;
		case Car::Van:
			p.size = {11.0, 3.2};
			Simple(p, piece::VAN_WAGON, piece::BOGIE, {1.1, -1.1}, .46, piece::BOGIE_AXLE);
			Lamps(p, 1.1, 1.36);
			break;
		case Car::Flat:
			p.size = {12.0, 3.8};
			Simple(p, piece::FLAT_WAGON, piece::BOGIE, {1.1, -1.1}, .46, piece::BOGIE_AXLE);
			p.deck = {11.0, 1.34, 1.30};
			Lamps(p, 1.1, 1.36);
			break;
		case Car::Tank:
			p.size = {10.4, 2.9};
			Simple(p, piece::TANK_WAGON, piece::BOGIE, {1.1, -1.1}, .46, piece::BOGIE_AXLE);
			Lamps(p, 1.1, 1.36);
			break;
		case Car::Cattle:
			p.size = {11.0, 3.2};
			Simple(p, piece::CATTLE_WAGON, piece::BOGIE, {1.1, -1.1}, .46, piece::BOGIE_AXLE);
			p.deck = {9.7, 1.31, 1.26, true};
			Lamps(p, 1.1, 1.36);
			break;
		case Car::Panorama:
			p.size = {19.8, 6.6};
			Simple(p, piece::PANORAMA, piece::MODERN_BOGIE, SMALL_TWO, .46, piece::DISC_AXLE);
			Lamps(p, 1.02, 1.60); Inside(p, {-7.5, -4.5, -1.5, 1.5, 4.5, 7.5}, 2.9);
			break;
		case Car::Hopper:
			p.size = {14.0, 4.6};
			Simple(p, piece::STEEL_HOPPER, piece::MODERN_BOGIE, SMALL_TWO, .46, piece::DISC_AXLE);
			p.load = {piece::LOAD_LUMPS, 2.06, 3.18, 6.28 / 4.54, 1.0};
			Lamps(p, 1.1, 1.36);
			break;
		case Car::GrainHopper:
			p.size = {15.0, 5.0};
			Simple(p, piece::GRAIN_HOPPER, piece::MODERN_BOGIE, SMALL_TWO, .46, piece::DISC_AXLE);
			Lamps(p, 1.1, 1.36);
			break;
		case Car::SlidingVan:
			p.size = {16.0, 5.3};
			Simple(p, piece::SLIDING_VAN, piece::MODERN_BOGIE, SMALL_TWO, .46, piece::DISC_AXLE);
			Lamps(p, 1.1, 1.36);
			break;
		case Car::LongFlat:
			p.size = {18.0, 6.0};
			Simple(p, piece::LONG_FLAT, piece::MODERN_BOGIE, SMALL_TWO, .46, piece::DISC_AXLE);
			p.deck = {17.0, 1.30, 1.32};
			Lamps(p, 1.1, 1.36);
			break;
		case Car::LongTank:
			p.size = {15.0, 5.0};
			Simple(p, piece::LONG_TANK, piece::MODERN_BOGIE, SMALL_TWO, .46, piece::DISC_AXLE);
			Lamps(p, 1.1, 1.36);
			break;
		case Car::Straw:
			p.size = {16.0, 5.3};
			Simple(p, piece::STRAW_CAR, piece::MODERN_BOGIE, SMALL_TWO, .46, piece::DISC_AXLE);
			p.deck = {14.7, 1.21, 1.27, true, 2, 1.26};
			Lamps(p, 1.1, 1.36);
			break;
		case Car::SwiftCoach:
			p.size = {19.8, 6.6};
			Simple(p, piece::SWIFT_COACH, piece::MODERN_BOGIE, SMALL_TWO, .46, piece::DISC_AXLE);
			Lamps(p, 1.05, 1.36); Inside(p, {-7.5, -4.5, -1.5, 1.5, 4.5, 7.5}, 2.9);
			break;
		case Car::Heron:
			p.size = {18.6, 6.2};
			Beam(p, piece::HERON, 5.6);
			Lamps(p, .70, 1.75, 1.6); Inside(p, {5.0}, 3.0, 1.4);
			break;
		case Car::Buffalo:
			p.size = {19.4, 6.5};
			Beam(p, piece::BUFFALO);
			Lamps(p, .86, 1.86, .5); Inside(p, {7.6}, 2.9, 1.3);
			break;
		case Car::Damselfly:
			p.size = {19.8, 6.6};
			Beam(p, piece::DAMSELFLY);
			Lamps(p, .80, 1.60, .8); Inside(p, {-7.0, -3.5, 0, 3.5, 7.0}, 3.0);
			break;
		case Car::Peregrine:
			p.size = {19.8, 6.6};
			Beam(p, piece::PEREGRINE, 5.8);
			Lamps(p, .55, 1.20, 1.6); Inside(p, {4.4}, 3.0, 1.4);
			break;
		case Car::BeamCoach:
			p.size = {19.8, 6.6};
			Beam(p, piece::BEAM_COACH);
			Lamps(p, .98, 1.42, .1); Inside(p, {-7.5, -4.5, -1.5, 1.5, 4.5, 7.5}, 3.0);
			break;
		case Car::BeamHopper:
			p.size = {15.0, 5.0};
			Beam(p, piece::BEAM_HOPPER);
			p.load = {piece::LOAD_LUMPS, 1.80, 3.02, 6.86 / 4.54, 1.30 / 1.27};
			Lamps(p, 1.12, 1.06, .28);
			break;
		case Car::BeamSilo:
			p.size = {16.0, 5.3};
			Beam(p, piece::BEAM_SILO);
			Lamps(p, 1.12, 1.06, .28);
			break;
		case Car::BeamVan:
			p.size = {17.0, 5.6};
			Beam(p, piece::BEAM_VAN);
			Lamps(p, 1.12, 1.06, .28);
			break;
		case Car::BeamFlat:
			p.size = {18.0, 6.0};
			Beam(p, piece::BEAM_FLAT);
			p.deck = {17.0, 1.31, 1.32};
			Lamps(p, 1.12, 1.06, .28);
			break;
		case Car::BeamTank:
			p.size = {16.0, 5.3};
			Beam(p, piece::BEAM_TANK);
			Lamps(p, 1.12, 1.06, .28);
			break;
		case Car::BeamStable:
			p.size = {17.0, 5.6};
			Beam(p, piece::BEAM_STABLE);
			p.deck = {16.0, 1.25, 1.27, true};
			Lamps(p, 1.12, 1.06, .28);
			break;
		case Car::Moonbeam:
			p.size = {19.6, 6.6};
			Glide(p, piece::MOONBEAM, 5.7);
			Lamps(p, .60, 1.35, 1.6); Inside(p, {4.6}, 2.9, 1.4);
			break;
		case Car::Whisper:
			p.size = {19.8, 6.6};
			Glide(p, piece::WHISPER);
			Lamps(p, .85, 1.75, .7); Inside(p, {-7.0, -3.5, 0, 3.5, 7.0}, 2.9);
			break;
		case Car::Glacier:
			p.size = {19.8, 6.6};
			Glide(p, piece::GLACIER);
			Lamps(p, .76, 1.56, .6); Inside(p, {6.8}, 2.8, 1.3);
			break;
		case Car::Meteor:
			p.size = {19.8, 6.6};
			Glide(p, piece::METEOR, 4.9);
			Lamps(p, .50, 1.10, 2.0); Inside(p, {3.4}, 2.8, 1.4);
			break;
		case Car::GlideCoach:
			p.size = {19.8, 6.6};
			Glide(p, piece::GLIDE_COACH);
			Lamps(p, .98, 1.40, .1); Inside(p, {-7.5, -4.5, -1.5, 1.5, 4.5, 7.5}, 2.9);
			break;
		case Car::GlideHopper:
			p.size = {16.0, 5.3};
			Glide(p, piece::GLIDE_HOPPER);
			Lamps(p, 1.0, .79, .26);
			break;
		case Car::GlideSilo:
			p.size = {17.0, 5.6};
			Glide(p, piece::GLIDE_SILO);
			Lamps(p, 1.0, .79, .26);
			break;
		case Car::GlideVan:
			p.size = {18.0, 6.0};
			Glide(p, piece::GLIDE_VAN);
			Lamps(p, 1.0, .79, .26);
			break;
		case Car::GlideFlat:
			p.size = {19.0, 6.3};
			Glide(p, piece::GLIDE_FLAT);
			p.deck = {17.6, 1.225, 1.16};
			Lamps(p, 1.0, .79, .26);
			break;
		case Car::GlideTank:
			p.size = {17.0, 5.6};
			Glide(p, piece::GLIDE_TANK);
			Lamps(p, 1.0, .79, .26);
			break;
		case Car::GlideStable:
			p.size = {18.0, 6.0};
			Glide(p, piece::GLIDE_STABLE);
			p.deck = {17.0, 1.19, 1.27, true};
			Lamps(p, 1.0, .79, .26);
			break;
		case Car::Teapot:
			p.size = {12.0, 3.8};
			Toy(p, piece::TEAPOT);
			Smoke(p, 5.55, 4.05, .16); Lamps(p, .95, 1.62); Inside(p, {-2.7}, 2.8, 1.2);
			break;
		case Car::TickTock:
			p.size = {14.0, 4.4};
			Toy(p, piece::TICK_TOCK);
			p.key = {-1.1, 0, 3.66};
			Lamps(p, .62, 1.70, .4); Inside(p, {-4.0, 0, 4.0}, 2.8, 1.8);
			break;
		case Car::Nutcracker:
			p.size = {16.0, 5.0};
			Toy(p, piece::NUTCRACKER);
			Smoke(p, 0, 3.6, .2); Lamps(p, .86, 1.36, .5); Inside(p, {-6.5, 6.2}, 2.7, 1.2);
			break;
		case Car::Zipper:
			p.size = {18.0, 5.8};
			Toy(p, piece::ZIPPER);
			Smoke(p, -2.0, 3.8, .12); Lamps(p, .74, 1.42, .45); Inside(p, {-7.2, 7.2}, 2.8, 1.3);
			break;
		case Car::BiscuitCoach:
			p.size = {16.0, 5.3};
			Toy(p, piece::BISCUIT_COACH);
			Lamps(p, 1.05, 1.60); Inside(p, {-5.0, -1.7, 1.7, 5.0}, 2.8);
			break;
		case Car::ButtonTub:
			p.size = {10.4, 2.9};
			Toy(p, piece::BUTTON_TUB);
			p.load = {piece::LOAD_LUMPS, 1.62, 2.66, .92, 1};
			Lamps(p, 1.05, 1.36);
			break;
		case Car::ToyChest:
			p.size = {11.0, 3.2};
			Toy(p, piece::TOY_CHEST);
			Lamps(p, 1.05, 1.36);
			break;
		case Car::Tray:
			p.size = {12.0, 3.8};
			Toy(p, piece::PEG_TRAY);
			p.deck = {11.0, 1.34, 1.28};
			Lamps(p, 1.05, 1.10);
			break;
		case Car::PaintPots:
			p.size = {10.4, 2.9};
			Toy(p, piece::PAINT_POTS);
			Lamps(p, 1.05, 1.10);
			break;
		case Car::CreamCoach:
			p.size = {19.8, 6.6};
			Toy(p, piece::CREAM_COACH);
			Lamps(p, 1.05, 1.60); Inside(p, {-7.5, -4.5, -1.5, 1.5, 4.5, 7.5}, 2.8);
			break;
		case Car::BigButtonTub:
			p.size = {15.0, 5.0};
			Toy(p, piece::BIG_BUTTON_TUB);
			p.load = {piece::LOAD_LUMPS, 1.62, 2.66, 1.42, 1};
			Lamps(p, 1.05, 1.36);
			break;
		case Car::TreasureChest:
			p.size = {16.0, 5.3};
			Toy(p, piece::TREASURE_CHEST);
			Lamps(p, 1.05, 1.36);
			break;
		case Car::LongTray:
			p.size = {18.0, 6.0};
			Toy(p, piece::LONG_TRAY);
			p.deck = {17.0, 1.30, 1.30};
			Lamps(p, 1.05, 1.10);
			break;
		case Car::PaintBarrels:
			p.size = {15.0, 5.0};
			Toy(p, piece::PAINT_BARRELS);
			Lamps(p, 1.05, 1.10);
			break;
		case Car::Primrose:
			p.size = {19.8, 6.6};
			Simple(p, piece::PRIMROSE, piece::MODERN_BOGIE, SMALL_TWO, .46, piece::DISC_AXLE);
			p.bows = {-3.2}; p.roof = 3.76;
			Lamps(p, 1.04, 1.52, .5); Inside(p, {-7.0, -3.5, 0, 3.5, 7.0}, 3.0);
			break;
		case Car::Foxglove:
			p.size = {19.2, 6.3};
			Simple(p, piece::FOXGLOVE, piece::MOTOR_BOGIE, TWO, .50, piece::DISC_AXLE);
			p.bows = {5.4, -5.4}; p.roof = 3.74;
			Lamps(p, 1.02, 1.50, .5); Inside(p, {-7.4, 7.4}, 3.0, 1.3);
			p.marks.push_back({Kind::Spark, {-5.4, 0, WIRE_HIGH}, {0, 0, 1}, .08});
			break;
		case Car::Gentian:
			p.size = {19.8, 6.6};
			Simple(p, piece::GENTIAN, piece::MODERN_BOGIE, SMALL_TWO, .46, piece::DISC_AXLE);
			p.bows = {-5.6}; p.roof = 3.84;
			Lamps(p, .62, 1.50, 1.6); Inside(p, {-7.0, -4.0, -1.0, 2.0, 5.0}, 2.9);
			p.marks.push_back({Kind::Spark, {-5.6, 0, WIRE_HIGH}, {0, 0, 1}, .08});
			break;
		case Car::Edelweiss:
			p.size = {20.0, 6.6};
			Simple(p, piece::EDELWEISS, piece::MOTOR_BOGIE_SIX, SIX, .50, piece::DISC_AXLE);
			p.bows = {6.2, -6.2}; p.roof = 3.96;
			Lamps(p, 1.00, 1.56, .5); Inside(p, {-8.4, 8.4}, 3.1, 1.3);
			p.marks.push_back({Kind::Spark, {-6.2, 0, WIRE_HIGH}, {0, 0, 1}, .08});
			break;
		case Car::Clover:
			p.size = {19.8, 6.6};
			Simple(p, piece::CLOVER, piece::MODERN_BOGIE, SMALL_TWO, .46, piece::DISC_AXLE);
			Lamps(p, 1.02, 1.50, .5); Inside(p, {-7.0, -3.5, 0, 3.5, 7.0}, 3.0);
			break;
		case Car::Aspen:
			p.size = {20.0, 6.6};
			Simple(p, piece::ASPEN, piece::MOTOR_BOGIE_SIX, SIX, .50, piece::DISC_AXLE);
			Lamps(p, 1.00, 1.54, .5); Inside(p, {-8.0, 8.0}, 3.0, 1.3);
			break;
		case Car::ArrowCoach:
			p.size = {19.8, 6.6};
			Simple(p, piece::ARROW_COACH, piece::MODERN_BOGIE, SMALL_TWO, .46, piece::DISC_AXLE);
			Lamps(p, .98, 1.40, .1); Inside(p, {-7.5, -4.5, -1.5, 1.5, 4.5, 7.5}, 2.9);
			break;
		case Car::QuickHopper:
			p.size = {15, 5};
			Simple(p, piece::QUICK_HOPPER, piece::MODERN_BOGIE, SMALL_TWO, .46, piece::DISC_AXLE);
			p.load = {piece::LOAD_LUMPS, 2.30, 3.36, 6.86 / 4.54, 1.0};
			Lamps(p, 1.1, 1.36);
			break;
		case Car::QuickSilo:
			p.size = {16, 5.3};
			Simple(p, piece::QUICK_SILO, piece::MODERN_BOGIE, SMALL_TWO, .46, piece::DISC_AXLE);
			Lamps(p, 1.1, 1.36);
			break;
		case Car::QuickVan:
			p.size = {18, 6};
			Simple(p, piece::QUICK_VAN, piece::MODERN_BOGIE, SMALL_TWO, .46, piece::DISC_AXLE);
			Lamps(p, 1.1, 1.36);
			break;
		case Car::QuickFlat:
			p.size = {19.6, 6.5};
			Simple(p, piece::QUICK_FLAT, piece::MODERN_BOGIE, SMALL_TWO, .46, piece::DISC_AXLE);
			p.deck = {18.4, 1.20, 1.30};
			Lamps(p, 1.1, 1.36);
			break;
		case Car::QuickTank:
			p.size = {16.5, 5.5};
			Simple(p, piece::QUICK_TANK, piece::MODERN_BOGIE, SMALL_TWO, .46, piece::DISC_AXLE);
			Lamps(p, 1.1, 1.36);
			break;
		case Car::QuickStable:
			p.size = {17, 5.6};
			Simple(p, piece::QUICK_STABLE, piece::MODERN_BOGIE, SMALL_TWO, .46, piece::DISC_AXLE);
			p.deck = {15.6, 1.21, 1.27, true, 2, 1.26};
			Lamps(p, 1.1, 1.36);
			break;
		default:
			p.size = {18.7, 6.1};
			Simple(p, piece::COACH, piece::BOGIE, {1.1, -1.1}, .46, piece::BOGIE_AXLE);
			Lamps(p, 1.05, 1.75); Inside(p, {-6.0, -2.0, 2.0, 6.0}, 2.9);
			break;
	}
	return p;
}
const Layout &Of(Car car)
{
	static const std::vector<Layout> all = [] { std::vector<Layout> v; for (int i = 0; i < static_cast<int>(Car::End); i++) v.push_back(LayoutOf(static_cast<Car>(i))); return v; }();
	return all[static_cast<size_t>(car)];
}

Frame Around(const Frame &f) { Frame g = f; g.x = -f.x; g.y = -f.y; return g; }

/** Axes from a way forward and a way that is about up. */
Frame Upright(V3 o, V3 x, V3 up) { Frame f; f.o = o; f.x = Norm(x); f.z = Norm(up - f.x * Dot(up, f.x)); f.y = Cross(f.z, f.x); return f; }

/** The track below a vehicle, as far as its two known places tell: a smooth line between them, and the same bend beyond. */
Frame Track(const Frame &front, const Frame &back, double pivot, double s)
{
	if (s == pivot) return front;
	if (s == -pivot) return back;
	if (std::abs(s) < pivot) {
		const double u = (s + pivot) / (2 * pivot), v = u * u, w = v * u, h = Len(front.o - back.o);
		const V3 o = back.o * (2 * w - 3 * v + 1) + back.x * (h * (w - 2 * v + u)) + front.o * (3 * v - 2 * w) + front.x * (h * (w - v));
		const V3 x = (back.o - front.o) * ((6 * v - 6 * u) / h) + back.x * (3 * v - 4 * u + 1) + front.x * (3 * v - 2 * u);
		return Upright(o, x, back.z * (1 - u) + front.z * u);
	}
	const Frame &end = s > 0 ? front : back;
	const double beyond = s > 0 ? s - pivot : s + pivot;
	const V3 bend = (front.x - back.x) * (1 / (2 * pivot));
	return Upright(end.o + end.x * beyond + bend * (beyond * beyond / 2), end.x + bend * beyond, end.z);
}

} // namespace

CarSize SizeOf(Car car) { return Of(car).size; }
std::vector<CarDoor> DoorsOf(Car car)
{
	/* As the models have them. */
	switch (car) {
		case Car::Coach: return {{7.75, .84, 1.22, 1.80, true}, {-7.75, .84, 1.22, 1.80, true}};
		case Car::Panorama: return {{8.2, .88, 1.18, 1.79, true}, {-8.2, .88, 1.18, 1.79, true}};
		case Car::Lantern: return {{6.35, 1.04, 1.18, 1.70, false}, {-6.35, 1.04, 1.18, 1.70, false}};
		case Car::Breeze: return {{3.67, 1.30, 1.17, 1.85, false}, {-2.57, 1.30, 1.17, 1.85, false}};
		case Car::SwiftCoach: return {{8.35, 1.16, 1.12, 1.88, false}, {-8.35, 1.16, 1.12, 1.88, false}};
		case Car::BeamCoach: return {{8.35, 1.10, 1.18, 1.98, false}, {-8.35, 1.10, 1.18, 1.98, false}};
		case Car::GlideCoach: return {{8.4, 1.16, 1.12, 2.0, false}, {-8.4, 1.16, 1.12, 2.0, false}};
		case Car::Damselfly: return {{2.2, 1.20, 1.18, 1.98, false}, {-5.55, 1.20, 1.18, 1.98, false}};
		case Car::Whisper: return {{1.6, 1.24, 1.12, 2.0, false}};
		case Car::BiscuitCoach: return {{6.65, .80, 1.40, 1.58, true}, {-6.65, .80, 1.40, 1.58, true}};
		case Car::CreamCoach: return {{8.3, .80, 1.40, 1.50, true}, {-8.3, .80, 1.40, 1.50, true}};
		case Car::Primrose: return {{4.45, 1.20, 1.18, 1.86, false}, {-4.45, 1.20, 1.18, 1.86, false}};
		case Car::Clover: return {{3.0, 1.30, 1.17, 1.88, false}, {-3.0, 1.30, 1.17, 1.88, false}};
		case Car::ArrowCoach: return {{8.4, 1.0, 1.20, 1.90, false}, {-8.4, 1.0, 1.20, 1.90, false}};
		default: return {};
	}
}

void PoseCarDoors(const CarArt &car, const Frame &body, bool left, double open, std::vector<Placement> &out)
{
	open = std::clamp(open, 0.0, 1.0);
	if (open <= 0) return;
	constexpr double SKIN = 1.50; // Just outside of every coach.
	const double k = left ? 1 : -1;
	for (const CarDoor &d : DoorsOf(car.car)) {
		const auto leaf = [&](const Frame &f, double wide) { out.push_back({piece::BUS_DOOR, f, 1, car.company, {wide, 1, d.high / 2}}); };
		/* The dark inside, as wide as the leaves have left free: a blind of 1 by 1 m that looks to its x, .153 m behind its frame. */
		out.push_back({piece::DRESS_BLIND, body.Moved({d.x, k * (SKIN + .153), d.low}).Turned(k * Pi / 2), 1, {.012, .012, .014}, {1, d.wide * (d.swings ? 1 : open), d.high}});
		if (d.swings) leaf(body.Moved({d.x + d.wide / 2, k * (SKIN + .02), d.low}).Turned(k * -1.75 * open).Moved({-d.wide / 2, 0, 0}), d.wide);
		else for (double e : {1.0, -1.0}) leaf(body.Moved({d.x + e * d.wide * (.25 + .48 * open), k * (SKIN + .025), d.low}), d.wide / 2);
	}
}

Frame BodyOf(const CarArt &car, const Frame &front, const Frame &back)
{
	const Frame f = Upright((front.o + back.o) * .5, front.o - back.o, front.z + back.z);
	return car.turned ? Around(f) : f;
}

void PoseCar(const CarArt &car, const Frame &front, const Frame &back, double travelled, std::vector<Placement> &out)
{
	const Layout &p = Of(car.car);
	const Frame body = BodyOf(car, front, back);
	const Frame first = car.turned ? Around(back) : front, last = car.turned ? Around(front) : back;
	const double gone = car.turned ? -travelled : travelled;
	auto track = [&](double s) { return Track(first, last, p.size.pivot, s); };
	auto add = [&](int piece, const Frame &f, V3 tint, V3 stretch = {1, 1, 1}, double scale = 1) { out.push_back({piece, f, scale, tint, stretch}); };
	auto wheels = [&](const Gear &g, const Frame &f, double way) {
		const double turn = std::fmod(way / g.radius, 2 * Pi);
		for (int i = -1; i <= 1; i++) add(g.axle, f.Moved({i * g.step, 0, g.radius}).Tipped(turn), car.company);
		for (int side = 0; side < 2; side++) {
			/* The cranks on the two sides stand a quarter apart, so that the engine can always start. */
			const double a = turn + (side == 0 ? 0 : Pi / 2), px = g.crank * std::sin(a), pz = g.crank * std::cos(a);
			const double k = side == 0 ? 1 : -1; // The coupling on the right is the same one, turned around.
			add(g.coupling, (side == 0 ? f : Around(f)).Moved({k * px, 0, g.radius + pz}), car.company);
			if (g.rod < 0) continue;
			const double cross = px + std::sqrt(g.length * g.length - pz * pz);
			add(g.rod, f.Moved({px, k * 1.08, g.radius + pz}).Tipped(std::asin(pz / g.length)), car.company);
			add(g.piston, f.Moved({cross, k * 1.20, g.radius}), car.company);
		}
	};
	for (const Rigid &part : p.parts) {
		Frame f = part.half == p.size.pivot && part.at == 0 ? body : track(part.at);
		if (part.half > 0 && part.at != 0) { const Frame a = track(part.at + part.half), b = track(part.at - part.half); f = Upright((a.o + b.o) * .5, a.o - b.o, a.z + b.z); }
		if (part.back) f = Around(f);
		add(part.piece, f, car.company);
		if (part.extra >= 0) add(part.extra, f, part.colour);
		if (part.gear != nullptr) wheels(*part.gear, f.Moved({part.middle, 0, 0}), part.back ? -gone : gone);
	}
	for (const Truck &t : p.trucks) {
		const Frame f = t.back ? Around(track(t.at)) : track(t.at);
		if (t.piece >= 0) add(t.piece, f, car.company);
		const double made = t.axle == piece::KESTREL_AXLE_SMALL ? .48 : t.axle == piece::BOGIE_AXLE ? .46 : t.axle == piece::BEAM_TYRE ? .40 : .50, size = t.radius / made;
		for (double x : t.axles) add(t.axle, f.Moved({x, 0, t.lift + t.radius}).Tipped(std::fmod((t.back ? -gone : gone) / t.radius, 2 * Pi)), car.company, {size, 1, size});
	}
	if (p.key.z > 0) add(piece::TOY_KEY, body.Moved(p.key).Turned(std::fmod(gone * .35, 2 * Pi)), car.company);
	if (car.toy && ((car.car >= Car::Bluebell && car.car < Car::Teapot) || car.car >= Car::Primrose)) {
		const auto from = [&](Car engine, int dress, int count) { const int i = static_cast<int>(car.car) - static_cast<int>(engine); return i >= 0 && i < count ? dress + i : -1; };
		const int dress = std::max({from(Car::Bluebell, piece::TOY_BLUEBELL, 3), from(Car::Heron, piece::TOY_HERON, 4), from(Car::Moonbeam, piece::TOY_MOONBEAM, 4)});
		if (dress >= 0) add(dress, body, car.company);
		else for (double x : {p.size.length / 4, -p.size.length / 4}) add(piece::TOY_BUTTONS, body.Moved({x, 0, 0}), car.company);
	}
	const double fill = std::clamp(car.fill, 0.0, 1.0);
	/* A heap grows on top as the wagon fills. */
	if (p.load.piece >= 0) add(fill > .01 ? p.load.piece : -1, body.Moved({0, 0, p.load.low + (p.load.high - p.load.low) * fill}), car.goods, {p.load.x, p.load.y, .35 + .65 * fill});
	/* Goods in rows. The number of pieces does not depend on what lies there. */
	if (p.deck.length > 0) {
		size_t most = 0;
		auto stow = [&](Goods look, const Adder &to) {
			if (look == Goods::Containers) {
				const int m = static_cast<int>(p.deck.length / 5.4), shown = static_cast<int>(std::ceil(fill * m - 1e-6));
				for (int i = 0; i < m; i++) to(i < shown ? piece::CONTAINER : -1, body.Moved({(m - 1) / 2.0 * 5.62 - i * 5.62, 0, p.deck.high}), car.goods * (1 - .18 * (i % 3)), {5.5 / 5.62, 1, 1}, 1);
				return;
			}
			for (int i = 0; i < p.deck.floors; i++) Stow(look, look == Goods::Animals ? V3{1, 1, 1} : car.goods, std::clamp(fill * p.deck.floors - i, 0.0, 1.0), body.Moved({p.deck.length / 2, 0, p.deck.high + i * p.deck.rise}), p.deck.length, p.deck.half / 1.2, to);
		};
		size_t n = 0;
		const Adder count = [&](int, const Frame &, V3, V3, double) { n++; };
		const Goods look = p.deck.animals ? Goods::Animals : car.look;
		if (!p.deck.animals) for (Goods g : {Goods::Logs, Goods::Stack, Goods::Rolls, Goods::Containers}) { n = 0; stow(g, count); most = std::max(most, n); }
		n = 0;
		const Adder place = [&](int piece, const Frame &at, V3 tint, V3 stretch, double scale) { n++; add(piece, at, tint, stretch, scale); };
		stow(look, place);
		for (; n < most; n++) add(-1, body, {1, 1, 1});
	}
	/* Only the last one of two reaches for the wire. */
	for (size_t i = 0; i < p.bows.size(); i++) {
		const bool up = car.wire && i + 1 == p.bows.size() && !(car.car == Car::Primrose && !car.turned); // Of a pair of coaches the one behind.
		const Frame f = body.Moved({p.bows[i], 0, p.roof});
		add(piece::PANTOGRAPH, i == 0 ? f : Around(f), car.company, {1, 1, up ? (WIRE_HIGH - p.roof) / 1.905 : .30});
	}
}

std::vector<CarMark> MarksOf(Car car) { return Of(car).marks; }

namespace {

using Line = SafeFunction<Frame(double)>;

/** Rails with ballast and sleepers, for pictures. */
void Rails(Shape &body, const Line &track, double from, double to)
{
	const Paint ballast = Made(Surface::Stone, 0x9C9182, .95), sleeper = Made(Surface::Wood, 0x6B5240, .9), steel = Made(Surface::Metal, 0x9A9590, .35);
	Random rnd(5);
	for (double s = from; s < to; s += 1) {
		const Frame a = track(s), b = track(s + 1);
		const double y[] = {-2.2, -1.45, 1.45, 2.2}, z[] = {-.45, -.17, -.17, -.45};
		for (int i = 0; i < 3; i++) body.Quad(a.At({0, y[i], z[i]}), b.At({0, y[i], z[i]}), b.At({0, y[i + 1], z[i + 1]}), a.At({0, y[i + 1], z[i + 1]}), ballast);
		for (double k : {-.75, .75}) { body.Beam(a.At({0, k, -.07}), b.At({.005, k, -.07}), a.y, .07, .14, steel, .012); body.Beam(a.At({0, k, -.13}), b.At({.005, k, -.13}), a.y, .14, .02, steel.Times(.6), .004); }
		for (int i = 0; i < 40; i++) { const double p = rnd.Unit(), q = rnd.Around(1.7), t = rnd.In(.03, .06); body.Box(a.At({p, q, -.19}) - V3{t, t, t}, a.At({p, q, -.17}) + V3{t, t, t * .8}, ballast.Times(rnd.In(.8, 1.15)), .02); }
	}
	for (double s = from; s < to; s += .62) { const Frame f = track(s); body.Beam(f.At({0, -1.25, -.17}), f.At({0, 1.25, -.17}), f.x, .25, .10, sleeper.Times(rnd.In(.85, 1.15)), .015); }
}
/** A train whose nose is at `head`. */
void Drive(const std::vector<CarArt> &train, const Line &track, double head, double travelled, std::vector<Placement> &out)
{
	for (const CarArt &c : train) {
		const CarSize size = SizeOf(c.car);
		const double mid = head - size.length / 2;
		PoseCar(c, track(mid + size.pivot), track(mid - size.pivot), travelled, out);
		head -= size.length;
	}
}
/** A bend to the right that begins at y = 0 and goes to y. `aside` is how far this track lies from the first one. */
Line Bend(double radius, double aside)
{
	const double r = radius - aside;
	return [=](double s) { const double a = s / r; Frame f; f.o = {aside + r - r * std::cos(a), r * std::sin(a), .42}; f.x = {std::sin(a), std::cos(a), 0}; f.y = {-std::cos(a), std::sin(a), 0}; return f; };
}

} // namespace

std::vector<Placement> SampleTrains(Shape &body)
{
	std::vector<Placement> out;
	const V3 green = Rgb(0x2F6B5E), red = Rgb(0xA8342E), corn = Rgb(0xE3B04B);
	for (int line = 0; line < 2; line++) {
		const Line track = Bend(300, line * 5.5);
		Rails(body, track, -45, 110);
		std::vector<CarArt> train{{Car::Kestrel, line == 0 ? green : red}};
		if (line == 0) for (int i = 0; i < 3; i++) train.push_back({Car::Coach, green, COAL, 0, i == 2});
		else for (Car car : {Car::Coal, Car::Grain}) for (double fill : {1.0, .5, 0.0}) train.push_back({car, red, car == Car::Coal ? COAL : corn, fill});
		Drive(train, track, line == 0 ? 52 : 48, line == 0 ? .9 : 2.1, out);
	}
	std::erase_if(out, [](const Placement &p) { return p.piece < 0; });
	return out;
}

std::vector<Placement> SampleCars(int look, Shape &body)
{
	const V3 green = Rgb(0x2F6B5E), red = Rgb(0xA8342E), blue = Rgb(0x2E5E93), gold = Rgb(0xD9962E), corn = Rgb(0xE3B04B), wood = Rgb(0xC08A55), steel = Rgb(0x9AA3AA), teal = Rgb(0x2C8C8C), plum = Rgb(0x7A3B5E);
	struct Row { std::vector<CarArt> train; double head; };
	std::vector<Row> rows;
	switch (look) {
		case 0: rows = {{{{Car::Molehill, green}}, 9}, {{{Car::Marigold, gold}}, 13}, {{{Car::Badger, blue}}, 9}}; break;
		case 1: rows = {{{{Car::Lantern, red}}, 9}, {{{Car::Juniper, green}}, 9}, {{{Car::Granite, blue}}, 10}}; break;
		case 2: rows = {{{{Car::Comet, blue}}, 9}, {{{Car::Tundra, teal}}, 11}, {{{Car::Breeze, red}, {Car::Breeze, red, COAL, 0, true}}, 14}}; break;
		case 3: rows = {{{{Car::Bluebell, blue}}, 8}, {{{Car::Thistle, plum}}, 10}, {{{Car::Larkspur, red}}, 12}}; break;
		case 4: rows = {{{{Car::Van, red}, {Car::Flat, red, wood, 1, false, Goods::Logs}, {Car::Cattle, red, COAL, 1}}, 14}, {{{Car::Tank, green}, {Car::Flat, green, steel, .7, false, Goods::Rolls}, {Car::Flat, green, wood, .7, false, Goods::Stack}}, 16}}; break;
		case 5: rows = {{{{Car::Hopper, blue, COAL, 1}, {Car::SlidingVan, blue}, {Car::LongFlat, blue, red, 1, false, Goods::Containers}}, 16}, {{{Car::GrainHopper, gold, corn, 1}, {Car::LongTank, gold}, {Car::Straw, gold, COAL, 1}}, 20}}; break;
		case 7: rows = {{{{Car::Heron, blue}}, 9}, {{{Car::Buffalo, red}}, 10}, {{{Car::Peregrine, teal}}, 12}}; break;
		case 8: rows = {{{{Car::BeamHopper, gold, COAL, 1}, {Car::BeamSilo, gold}, {Car::BeamVan, gold}}, 18}, {{{Car::BeamTank, green}, {Car::BeamStable, green, COAL, 1}, {Car::BeamFlat, green, wood, .7, false, Goods::Logs}}, 20}}; break;
		case 9: rows = {{{{Car::BeamCoach, blue}, {Car::BeamCoach, blue}}, 16}, {{{Car::Damselfly, teal}, {Car::Damselfly, teal, COAL, 0, true}}, 18}}; break;
		case 10: rows = {{{{Car::Moonbeam, blue}}, 9}, {{{Car::Glacier, teal}}, 10}, {{{Car::Meteor, red}}, 12}}; break;
		case 11: rows = {{{{Car::GlideHopper, red}, {Car::GlideSilo, red}, {Car::GlideVan, red}}, 18}, {{{Car::GlideTank, blue}, {Car::GlideStable, blue, COAL, 1}, {Car::GlideFlat, blue, gold, 1, false, Goods::Containers}}, 20}}; break;
		case 12: rows = {{{{Car::GlideCoach, green}, {Car::GlideCoach, green}}, 16}, {{{Car::Whisper, plum}, {Car::Whisper, plum, COAL, 0, true}}, 18}}; break;
		default: rows = {{{{Car::Panorama, green}, {Car::Panorama, green}}, 16}, {{{Car::SwiftCoach, blue}, {Car::SwiftCoach, blue}}, 20}}; break;
	}
	std::vector<Placement> out;
	for (size_t i = 0; i < rows.size(); i++) {
		const Line track = Bend(400, i * 5.5);
		if (look < 7) Rails(body, track, -50, 60);
		else {
			WayArt w; w.way = look < 10 ? Way::Beam : Way::Glide; w.from = -50; w.to = 60;
			w.along = [=](double s) { Frame f = track(s); f.o.z -= RAIL_HIGH; return f; };
			PaveWay(w, body);
			for (const Placement &p : DressWay(w)) out.push_back(p);
			const Paint ballast = Made(Surface::Stone, 0x9C9182, .95);
			for (double s = -50; s < 60; s += 1) { const Frame a = track(s), b = track(s + 1); const double y[] = {-2.3, -1.55, 1.55, 2.3}, z[] = {-.45, -.27, -.27, -.45}; for (int j = 0; j < 3; j++) body.Quad(a.At({0, y[j], z[j]}), b.At({0, y[j], z[j]}), b.At({0, y[j + 1], z[j + 1]}), a.At({0, y[j + 1], z[j + 1]}), ballast); }
		}
		Drive(rows[i].train, track, rows[i].head, i * .6, out);
	}
	std::erase_if(out, [](const Placement &p) { return p.piece < 0; });
	return out;
}

} // namespace rv::art
