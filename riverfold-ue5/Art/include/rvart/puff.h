// Riverfold: white trails, smoke, sparks and the lamps of aircraft. Rules for soft balls that the game draws, without any state of their own.
#pragma once
#include "rvart/safe.h"
#include "plane.h"

namespace rv::art {

/** A soft ball, for M_Smoke: it may be long. */
struct Puff {
	V3 at, way{1, 0, 0};     ///< Its middle, and the direction of `size.x`.
	V3 size{1, 1, 1};        ///< Whole length and widths, in metres.
	V3 colour{1, 1, 1};      ///< Linear. Red 1 and blue below .3 glows, as M_Smoke has it for fire.
	double thick = .3;       ///< 0 to 1.
};
/** Where the source was `ago` seconds before now. Without a history: at - speed * ago. */
using Path = SafeFunction<V3(double ago)>;

enum class SmokeKind : uint8_t { Coal, Diesel, ShipCoal, ShipDiesel, Steam, Trouble, End }; ///< Trouble: a breakdown.
/** Smoke of a vehicle or ship. `work` from 0 to 1: how hard its engine works. `wind` in metres for each second. The same moment always gives the same smoke. */
void PoseSmoke(SmokeKind kind, const Path &path, double size, double work, V3 wind, double now, uint64_t seed, std::vector<Puff> &out);
constexpr double TRAIL_SECONDS = 26;
/** Which aircraft leave white trails, and from what height. */
bool LeavesTrail(Plane plane, double metres_high);
/** The trail behind one engine. `began`: seconds ago that the trail began, at most TRAIL_SECONDS is used. `ended`: seconds ago that it ended, 0 while it goes on. */
void PoseTrail(const Path &path, double began, double ended, uint64_t seed, std::vector<Puff> &out);
/** Sparks: at a wire or a rail (`strength` about .3: a few now and then), under brakes (.6) or in a crash (1: all the time). `way`: where they fly. */
void PoseSparks(V3 at, V3 way, double strength, double now, uint64_t seed, std::vector<Puff> &out);

/** The lamps of an aircraft that can be seen from outside, also by day. Always the same number of pieces for the same aircraft; -1 is not lit now. `frame` from Stance. */
void PosePlaneLamps(Plane plane, const Frame &frame, bool landing, double now, uint64_t seed, std::vector<Placement> &out);

} // namespace rv::art
