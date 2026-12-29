// Riverfold: lighthouses and transmitters that stand in the landscape. The rules say where, and when their light is on.
#pragma once
#include "industry.h"

namespace rv::art {

struct LandmarkArt {
	enum class Kind : uint8_t { Lighthouse, Transmitter } kind = Kind::Lighthouse; ///< In the order of rv::LandmarkKind.
	enum class Land : uint8_t { Mild, North, South, Toy } land = Land::Mild;        ///< In the order of rv::Climate.
	Frame frame;       ///< The middle of the level ground: x points where the door looks, rv::Landmark::turn.
	uint64_t seed = 0; ///< rv::Landmark::seed.
};
constexpr double LANDMARK_ROUND = 9;     ///< Everything stands inside this circle.
constexpr double LIGHT_HIGH = 21.0, MAST_HIGH = 95; ///< The middle of the lamp of a lighthouse, and the top of a transmitter. A lighthouse is 24 m high in all.

/** All that stands still. */
WorksLook BuildLandmark(const LandmarkArt &landmark);
/** What turns or changes: one piece for a lighthouse, and six for a transmitter. `beam` is the direction of the first beam on the map, rv::Landmark::Beam. `light` is 0 to 1: how bright its own lamp looks. In daylight 0. */
void PoseLandmark(const LandmarkArt &landmark, double beam, double light, std::vector<Placement> &out);
/** Where its light comes from: one place for a lighthouse, and two for a transmitter. */
std::vector<V3> LightsOf(const LandmarkArt &landmark);

/** 0 four lighthouses, 1 one from close by, 2 a transmitter. */
std::vector<Placement> SampleLandmark(int which, Shape &body);

} // namespace rv::art
