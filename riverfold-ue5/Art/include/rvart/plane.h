// Riverfold: how aircraft look. The rules say where each one is and whose it is.
#pragma once
#include "street.h"

namespace rv::art {

/** x points to the nose, y to the left and z up. The wheels stand on z = 0, and the origin is the middle of the length. */
enum class Plane : uint8_t {
	Dandelion, ///< Small biplane.
	Lapwing,   ///< Three propellers.
	Curlew,    ///< Two propellers, of shiny metal.
	Stork,     ///< Cargo, with a high wing, four propellers and a ramp at the back.
	Goldfinch, ///< Small jet with its engines at the tail.
	Swan,      ///< Four jets.
	Arrowtail, ///< Very fast, with a wing like an arrow.
	Wren,      ///< Two jets.
	Oriole,    ///< Large jet with a third engine in its tail.
	Mastodon,  ///< Large cargo jet with a nose that opens.
	Bumblebee, ///< Small helicopter.
	Hoverfly,  ///< Larger helicopter.
	PaperDart, ///< Folded paper of the toy world, with a paper windmill behind.
	RubberBand, ///< Thin wood and tissue.
	PencilJet,  ///< Its wings are rulers.
	PiggyBank,  ///< For cargo.
	Whirligig,  ///< Helicopter like a spinning top.
	Sparrow, ///< For mail, with two wings.
	Starling, ///< Two propellers, of shiny metal.
	Pelican, ///< For cargo, with doors in its nose.
	Crane, ///< Four propellers.
	Lark, ///< Four slender propeller turbines.
	Mayfly, ///< Helicopter like a boat.
	Jackdaw, ///< Small jet for valuables.
	Plover, ///< Small, with struts.
	Sandpiper, ///< Two thin jets.
	Bustard, ///< Large, with a third jet in its fin.
	Siskin, ///< Two propellers with six blades.
	Martlet, ///< Small jet.
	Toucan, ///< Large, for cargo.
	Condor, ///< Very large.
	Hawkmoth, ///< Helicopter.
	Merlin, ///< Slender jet.
	Tern, ///< Large, with wings that bend up.
	Marabou, ///< The Condor without windows, for cargo.
	Nightingale, ///< Jet with tall wing tips.
	Goldcrest, ///< Four electric propellers.
	Falcon, ///< Very fast.
	Dove, ///< For cargo, without a pilot.
	Hummingbird, ///< Its two rotors tilt.
	Kingfisher, ///< Six propellers, and hydrogen behind its windows.
	SnowyOwl, ///< One large wing.
	Partridge, ///< The Siskin without windows, for cargo.
	End
};
struct PlaneSize { double length, span, high; };
PlaneSize SizeOf(Plane plane);
int BodyPiece(Plane plane);

struct PlaneArt {
	Plane plane = Plane::Dandelion;
	V3 company = Rgb(0x2F6B5E);
	double turns = 0;  ///< How far the propellers or the rotor have turned, in radians. Let it grow by about 25 in a second in flight.
	double gear = 1;   ///< Wheels: 1 out, 0 away. The old ones and most helicopters keep them out. The rotors of the Hummingbird look up while they are out.
	double ground = 1; ///< 1 on the ground and 0 in flight: the two oldest ones sit on their tail wheel when they stand.
	double open = 0;   ///< 0 to 1: the ramp of the Stork, and the noses of the Mastodon, the Pelican and the Dove.
};
/** Frame of the aircraft itself, for its marks. It only differs from the frame you gave for the two oldest ones on the ground. */
Frame Stance(const PlaneArt &plane, const Frame &frame);
/** All pieces of an aircraft, always the same number in the same order. A piece of -1 is not there now. */
void PosePlane(const PlaneArt &plane, const Frame &frame, std::vector<Placement> &out);

struct PlaneMark {
	enum class Kind : uint8_t {
		Left,    ///< Red lamp on the tip of the left wing,
		Right,   ///< and green on the right.
		Tail,    ///< White lamp.
		Beacon,  ///< Red, and blinks.
		Landing, ///< Strong white lamp that shines forward while it lands.
		Inside,  ///< Warm light behind the windows.
		Engine,  ///< Hot air behind an engine. White trails begin here when a jet flies high.
		Door     ///< Its sill, on the left side: stairs and bridges come here.
	} kind = Kind::Left;
	V3 at;       ///< In the frame from `Stance`.
	double size = .3;
};
std::vector<PlaneMark> MarksOf(Plane plane);

/** 0 the old ones, 1 propellers, 2 the first jets, 3 the fast one and the helicopters, 4 modern jets, 5 the cargo jet. `body` gets the ground. */
std::vector<Placement> SamplePlanes(int look, Shape &body);
constexpr int PLANE_SAMPLES = 6;
bool HasJets(Plane plane);

} // namespace rv::art
