// Riverfold: rare events that do some damage: an airship, visitors, a raid, a cave-in and a submarine.
#pragma once
#include "rvart/safe.h"
#include "industry.h"

namespace rv::art {

struct TroubleArt {
	enum class Kind : uint8_t { Airship, Visitors, Raid, CaveIn, Submarine, End } kind = Kind::Airship; ///< As rv::DisasterKind.
	enum class Phase : uint8_t { Comes, Follows, Falls, Stays, Leaves, End } phase = Phase::Comes;      ///< As rv::Disaster::Phase.
	double part = 0;    ///< Of the phase: rv::Disaster::Part.
	double seconds = 0; ///< Since the phase began.
	uint32_t seed = 0;
	V3 at;              ///< rv::Disaster::Where.
	V3 from, to;        ///< Its way in this phase.
	SafeFunction<double(double x, double y)> ground; ///< Height of the land on the map. Empty: that of `at`.
};
struct TroubleLook {
	std::vector<Placement> parts; ///< All moving. A piece of -1 is not there now.
	std::vector<Mark> marks;      ///< Smoke, flames, dust, spray (Steam) and lamps.
	double shake = 0;             ///< The ground trembles: 0 to 1, for the camera of somebody near `at`.
};
/** Call it for each picture. The same event has the same number of parts in each phase. Safe on any thread. */
void PoseTrouble(const TroubleArt &art, TroubleLook &out);

/** 0: airship, 1: it falls, 2: its wreck, 3: visitors on a track, 4: above a truck, 5: raid, 6: cave-in, 7: submarine. */
std::vector<Placement> SampleTrouble(int which, Shape &body);

} // namespace rv::art
