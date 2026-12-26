// Riverfold: how trains look. The rules say where each vehicle is, what it carries and whose it is.
#pragma once
#include "street.h"

namespace rv::art {

/** Vehicles. x points forward, y to the left and z up. z = 0 is the top of the rails, and the rails lie at y = -.75 and .75. */
enum class Car : uint8_t {
	Kestrel, ///< Steam locomotive with six large wheels and its own coal and water, for all kinds of trains.
	Coach,   ///< For passengers, with doors at both ends.
	Coal,    ///< Steel wagon for coal, ore, stone and sand.
	Grain,   ///< High wooden wagon for grain.
	End
};
struct CarSize {
	double length; ///< Between the ends of the buffers. Vehicles stand exactly this far behind each other.
	double pivot;  ///< From the middle to each of the two places that follow the track.
};
CarSize SizeOf(Car car);

struct CarArt {
	Car car = Car::Kestrel;
	V3 company = Rgb(0x2F6B5E);
	V3 goods = Rgb(0x2A2B2E); ///< Colour of the load.
	double fill = 0;          ///< 0 empty to 1 full.
	bool turned = false;      ///< It stands with its back to the front of the train.
};
/**
 * All pieces of a vehicle, always the same number in the same order, so that each one can keep its instance.
 * A piece of -1 is not there now, such as the load of an empty wagon.
 * @param front, back Places on the track at `pivot` before and behind its middle: x along the track to the front of the train, z up.
 * @param travelled Metres that the train has gone, less when it went back. It turns the wheels.
 */
void PoseCar(const CarArt &car, const Frame &front, const Frame &back, double travelled, std::vector<Placement> &out);
/** Frame of the body, for marks and for the camera. */
Frame BodyOf(const CarArt &car, const Frame &front, const Frame &back);

struct CarMark {
	enum class Kind : uint8_t {
		Smoke, ///< From the chimney, when the engine works.
		Steam, ///< From the cylinders, when it starts.
		Front, ///< White lamp, lit on the first vehicle.
		Rear,  ///< The same place, red on the last vehicle.
		Inside ///< Warm light behind the windows.
	} kind = Kind::Smoke;
	V3 at;     ///< In the frame of the body.
	V3 way;    ///< Where it blows or shines.
	double size = .1;
};
std::vector<CarMark> MarksOf(Car car);

/** Two trains in a bend with a radius of 300 m, one of coaches and one of wagons that are empty, half full and full. `body` gets the tracks. */
std::vector<Placement> SampleTrains(Shape &body);

} // namespace rv::art
