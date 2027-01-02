// Riverfold: the place of the driver in every vehicle, and the cab around it. See Docs/driver-view.md.
#pragma once
#include "plane.h"
#include "road.h"
#include "ship.h"
#include "train.h"

namespace rv::art {

/** The inside around the driver. Vehicles of the same kind and time share one, in the colour of their company. */
enum class Cab : uint8_t {
	None, ///< Only a place to look from, such as the front of a wagon that leads.
	Brass, Round, Modern, Tram, Steam, Desk, Wheelhouse, Bridge, Cockpit, Toy, End
};

/** In the frame of the body: x to the nose, y to the left and z up. */
struct Seat {
	Cab cab = Cab::None;
	V3 at;                 ///< Middle of the lower edge of the windscreen.
	V3 stretch{1, 1, 1};   ///< Makes the cab as wide and its windows as high as those of the vehicle.
	V3 eye;                ///< Of the driver.
	double down = .08;     ///< How far the driver looks down when nobody moves the mouse, in radians.
	double side = 2.0944;  ///< From ahead up to where one may see, in radians: 120 degrees. Further back stand walls that have no inside. The tests say when it must be less.
	bool both = false;     ///< A second one looks back from the other end.
};
Seat SeatOf(Road road);
Seat SeatOf(Car car);
Seat SeatOf(Boat boat);
Seat SeatOf(Plane plane);
/** Frame to put the seat in, when the vehicle goes along `ahead`: turned around when it goes back. `seat` becomes only a place to look from when nobody can drive there. */
Frame SeatFrame(Seat &seat, const Frame &body, V3 ahead, double length);
/** Frame of a road vehicle with its nose at the front of its way, also of a tram that has turned. */
Frame SeatFrame(Road road, std::span<const V3> holds);

struct CabArt {
	V3 company = Rgb(0xC8412F);
	double speed = 0; ///< 0 to 1: what the needle shows. 1 is the end of the dial.
	double load = 0;  ///< 0 empty to 1 full.
	double power = 0; ///< 0 to 1: how far the lever or the crank stands open.
	double turn = 0;  ///< -1 to 1: the steering wheel, above 0 to the left on the screen.
	double hour = 12; ///< 0 to 24, for the clock.
	double wipe = 0;  ///< 0 to 1: how far the wipers are on their way. See Wipers.
};
/** The seat of a vehicle with a model of an add-on, `half` as long: the cab of the one that it is like, right behind its front. Nothing is known of its own shape. */
Seat PlainSeat(Seat like, double half);

/** Wipers go faster the harder it rains, wait between two strokes when it only drizzles, and always end at their place. */
class Wipers {
public:
	double Step(double seconds, double wet); ///< @param wet Rain or snow, 0 to 1. @return CabArt::wipe.
private:
	double at = 1e9; ///< Strokes since the last one began. From 1 on they lie still.
};
/** What one hears through the walls: how loud, and up to how many hertz. `own`: the vehicle itself, whose engine shakes the floor. */
struct Through { double loud = 1, cut = 20000; };
Through HeardIn(Cab cab, bool own);

/** The cab and what moves in it, always the same number of pieces for the same `seat.cab`. `body`: from SeatFrame. */
void PoseCab(const Seat &seat, const CabArt &art, const Frame &body, std::vector<Placement> &out);
/** Changes all pieces of a vehicle into what its driver sees: only the hood of its body, nothing that stands in the cab, and the cab itself. */
void PoseRide(const Seat &seat, const CabArt &art, const Frame &body, std::vector<Placement> &parts);
int HoodOf(int body); ///< The piece for what is seen of a body from its seat, or -1.
int BodyOfHood(int hood);

} // namespace rv::art
