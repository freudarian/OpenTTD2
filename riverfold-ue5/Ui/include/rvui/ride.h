// Riverfold: pictures of vehicles in windows, in the colours of their company. Plain C++ without an engine.
#pragma once
#include "rvui/own.h"
#include "rvui/sheet.h"

namespace rvui {

constexpr int RIDE_WIDE = 480, RIDE_HIGH = 200; ///< Of one picture.

/** The file in Content/Choices, without its ending, for a model of the game. An add-on without a model of its own shows what it is like. */
std::string RideFile(const rv::Catalog &goods, const Ride &ride);

/**
 * Such a file and DrawRide both hold three pictures below each other, 4 bytes for each point, sRGB: first the vehicle with black paint, then the light that
 * white paint would add where the company has its first colour, then where it has its second one.
 * A company that has not chosen a second colour has white there: then it is as it was painted.
 * Gives one picture with paint in these colours, in linear light. Empty: the sizes are wrong.
 */
std::vector<uint8_t> DyeRide(std::span<const uint8_t> layers, const std::array<std::array<float, 3>, 2> &paint);

/** Half as large, until it is less than twice as wide as this on the screen: the graphics card mixes only four points, so edges would look rough. Gives its new width; its height is still RIDE_HIGH / RIDE_WIDE of that. */
int ShrinkRide(std::vector<uint8_t> &picture, int wide);

/** A picture on a model, unpacked: blue, green, red and alpha for each point. */
struct Skinned { const uint8_t *bgra = nullptr; int wide = 0, high = 0; };
/** Draws a vehicle of an add-on from the same side and in the same light as Art/tools/vehicles.py does. Pictures: one for each of model.pictures. Flies: seen from higher up. */
std::vector<uint8_t> DrawRide(const OwnModel &model, std::span<const Skinned> pictures, bool flies);

} // namespace rvui
