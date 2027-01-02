// Riverfold: people and goods that wait on a platform, a quay or before a terminal. Runs in the game.
#pragma once
#include "rvart/safe.h"
#include "goods.h"
#include "station.h"
#include <span>

namespace rv::art {

/** One kind of cargo that waits. */
struct Waiting {
	Goods look = Goods::Crates;   ///< People stand along the edge, and all others in the lane for goods.
	V3 colour{1, 1, 1};           ///< Of coal, sacks or crates, as for a wagon.
	int units = 0;                ///< See UnitsOf. Of people: how many.
};
/** From rv::Storage: 1 for a little, 14 for a very large heap. So the picture only changes now and then. */
int UnitsOf(int64_t amount);

constexpr int CROWD_MOST = 150; ///< People who are drawn for one station.
/** How many people stand there for so many who wait at a station: all of them up to 100, and then one more for each 10. */
int CrowdOf(int64_t waiting);
/** Places for CROWD_MOST people on free ground, alone and in small groups: the first ones stand nearest to one of the `middles`, in turn. So draw the first so many, and nobody moves when others come.
 * All is seen from the frame, and who is alone looks along its x. `free`: whether somebody can stand there with `room` metres around. Fewer when there is no more room within `reach` of a middle. */
std::vector<Placement> CrowdOn(const Frame &frame, std::span<const V3> middles, double reach, const SafeFunction<bool(double x, double y, double room)> &free, uint64_t seed);
/** The first of each, then the second of each and so on. */
std::vector<Placement> InTurn(std::span<const std::vector<Placement>> all);
/** Metres around the middle of a small thing on the ground that somebody can not stand on. 0: no such thing. */
double RoomOf(int piece);

struct WaitArt {
	SafeFunction<Frame(double s)> along; ///< y along the edge, z up, as PlatformSite::along.
	double from = 8, to = 92;
	double goods = -1.3;          ///< x of the middle of the lane for goods, which is 1.25 m wide.
	double goods2 = NAN;          ///< A second lane, when the first is full.
	double stand0 = .95, stand1 = 1.3; ///< x of the people...
	bool both = false;            ///< ...and the same at -x.
	bool start = true;            ///< Goods begin at `from`. Otherwise at `to`.
	uint64_t seed = 0;
	SafeFunction<bool(double s, double x, double room)> taken; ///< Whether something else stands within `room` metres. Empty: all is free.
};
/** The free places of a platform. It builds the platform to find them, so keep the result. */
WaitArt WaitOn(const PlatformSite &site);
struct BayYardArt;
/** The free places in a yard with bays: one for each bay, on the island beside its doors. */
std::vector<WaitArt> WaitOnBays(const BayYardArt &yard);
/** Make it again when a number of units changes, and always give the kinds in the same order. Of the people the first so many can be drawn for fewer. People keep their places, and so do the goods before the kind that changed. */
std::vector<Placement> BuildWaiting(const WaitArt &art, std::span<const Waiting> all);

/** A platform for each side of a track, with many kinds of cargo. */
std::vector<Placement> SampleWaiting(Shape &body);

} // namespace rv::art
