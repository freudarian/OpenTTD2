// Riverfold: platforms that follow curved tracks, and what stands on them. Only how it looks: the rules say where they are.
#pragma once
#include "street.h"

namespace rv::art {

constexpr double PLATFORM_HEIGHT = .76; ///< Above the top of the rails.

struct PlatformSite {
	double length = 100, width = 4;
	/** Middle of the platform at a distance along it, at the height of its top: y along the track, x to the right and z up. */
	std::function<Frame(double s)> along;
	bool left = false, right = true;  ///< Sides with a track: -x and x.
	uint64_t seed = 0;
	double canopy = .4;               ///< Part of the length that has a roof, 0 to 1.
	std::vector<double> stairs;       ///< Where stairs to a footbridge begin. They go up along y and need STAIRS_LENGTH.
	V3 accent = Rgb(0x2F6B5E);        ///< Colour of ironwork and signs. Give all platforms of a station the same.
};
constexpr double STAIRS_LENGTH = 12.2, BRIDGE_HEIGHT = 5.61;

/** From the middle of a track to the edge of a platform, for wagons of 3 m wide, 20 m long and 14 m between their bogies. */
double EdgeDistance(double radius);

/** Pieces on a platform. Like BuildHouse, it always gives the same for the same site. */
std::vector<Placement> BuildPlatform(const PlatformSite &site);
/** Footbridge between the tops of two stairs that begin at a and b. */
std::vector<Placement> BuildFootbridge(const Frame &a, const Frame &b, V3 accent);
/** The part that bends: paving, walls and ramps. Not a piece, so make it for each platform. */
Shape PlatformBody(const PlatformSite &site);

/** A station of three tracks in a bend with a radius of 300 m, to look at and to measure. `body` gets everything that is not a piece. */
std::vector<Placement> SampleStation(Shape &body);

} // namespace rv::art
