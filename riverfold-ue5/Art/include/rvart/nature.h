// Riverfold: who calls near the camera, and when. Only the picture and the sound; nothing of the game depends on it.
#pragma once
#include "rvart/shape.h"
#include <vector>

namespace rv::art {

enum class Voices : uint8_t { Gull, Duck, Goose, Frog, Cow, Sheep, Hen, Rooster, Drill, End };

/** An animal, or a few of a kind, that can be heard. Or the drill of road works. */
struct Caller {
	Voices kind = Voices::Gull;
	V3 at;
	double radius = 8; ///< Each call comes from another place inside it.
	uint64_t seed = 0;
};
struct VoiceSpec {
	const char *file; ///< Sound/recorded/near_FILE.ogg, and FILE2, FILE3 for the other recordings.
	int kinds;
	double every;     ///< Seconds between two calls, about.
	double reach;     ///< Metres from the camera: silent from there.
	double loud;
};
const VoiceSpec &SpecOf(Voices kind);

struct Call { Voices kind; int which; V3 at; double loud, pitch; }; ///< which: from 0. loud: from 0 to 1, with the distance in it.
/** All calls that begin after `from` and up to `to`, in seconds. The same callers call at the same moments, so no memory is needed. `night`: from 0 to 1; frogs call then, the others hardly. `rain`: from 0 to 1. */
std::vector<Call> CallsIn(const std::vector<Caller> &callers, V3 ear, double from, double to, double night, double rain);

/** From 1 close by to 0 at `reach`, softly. */
double NearLoud(double distance, double reach);
/** Small waves at the water's edge, `distance` metres away, and reeds in a wind of `wind` m/s. */
double LapLoud(double distance);
double ReedsLoud(double distance, double wind);
/** The digger of road works. */
double DigLoud(double distance);
/** Who lives at a farm around `middle`. */
std::vector<Caller> FarmCallers(V3 middle, double radius, uint64_t seed);

} // namespace rv::art
