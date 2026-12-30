// Riverfold: buildings that are not finished yet, streets that are dug up, and the people who work there. Runs in the game.
#pragma once
#include "rvart/safe.h"
#include "life.h"
#include "town.h"

namespace rv::art {

/* ---- People who do something at one place. ---- */

enum class Doing : uint8_t { Hammer, Shovel, Sweep, Point, Look, Cheer, Wave, Drum, Blow, End }; ///< Blow: plays a trumpet.
struct Crew {
	Frame at;                     ///< On the ground, or on the boards of a scaffold. x is where they look.
	Doing doing = Doing::Look;
};
/** `coats`: work clothes, as at a building site. Otherwise people of the town. */
void PoseCrew(std::span<const Crew> crew, bool coats, uint64_t seed, const LifeView &view, std::vector<Placement> &out);

/* ---- A building that is being built. ---- */

struct BuildSiteArt {
	enum class Step : uint8_t { Ground, Frame, Scaffolding } step = Step::Ground; ///< As rv::BuildStep.
	double part = .5;             ///< How far this step is, 0 to 1. It only changes at 1/3 and 2/3, see StageOf.
	Frame frame;                  ///< Middle of the walls at the height of the ground floor, with x to the street.
	double width = 10, depth = 8; ///< Of the walls. The width lies along the street.
	double height = 6;            ///< Of the walls.
	int floors = 2;
	bool pitched = true;          ///< It gets a roof with a ridge along the street.
	bool left = false, right = false; ///< A neighbour touches, on the side of -y or y: nothing stands there.
	double front = 3, back = 4, side = 1.6; ///< Free metres around it, to the pavement and to what is behind.
	V3 wall = Rgb(0xC4694A);      ///< Of its bricks.
	uint64_t seed = 0;
	int year = 1900;              ///< Poles of wood until 1950, and machines from 1935 on.
	SafeFunction<double(double x, double y)> ground; ///< Height of the land, seen from `frame`. Empty when it is flat.
};
/** 0, 1 or 2: build the site again when this changes. */
int StageOf(double part);
/** The site of a building of a town. Fill in `step`, `part` and the free metres. */
BuildSiteArt SiteOf(const TownArt &art);

struct SiteLook : TownLook {
	std::vector<Crew> crew;       ///< For PoseCrew, near the camera and by day.
};
/** In the first two steps this is all there is. In the third the finished building stands inside it. */
SiteLook BuildSite(const BuildSiteArt &site);

/* ---- Machines. ---- */

/** Digs in front of it and empties its scoop at its left. Always 5 pieces. The frame lies on the ground below its middle. */
void PoseDigger(const Frame &frame, double seconds, uint64_t seed, std::vector<Placement> &out);
/** Goes up and down along x over `range` metres. Always 3 pieces. */
void PoseRoller(const Frame &frame, double range, double seconds, std::vector<Placement> &out);

/* ---- A street that is dug up. ---- */

struct RoadWorksArt {
	SafeFunction<Frame(double s)> along; ///< The middle of the road, as in TramPostArt: x along it, y to the left and z up.
	double from = 0, to = 60;     ///< Without the crossings at its ends.
	double half = 4, kerb = .14;  ///< RoadSpec::half and RoadSpec::kerb.
	int year = 1950;
	uint64_t seed = 0;
};
struct RoadWorksLook : SiteLook {
	Shape surface;                ///< Broken asphalt and earth, just above the road. A mesh for each street.
	struct Machine { Frame at; double range = 0; }; ///< `range` 0: a digger, otherwise a roller.
	std::vector<Machine> machines;
};
RoadWorksLook BuildRoadWorks(const RoadWorksArt &works);
void PoseMachines(const RoadWorksLook &works, double seconds, uint64_t seed, std::vector<Placement> &out);

/** 0 the steps of a house, 1 of a large building, 2 a street that is dug up. */
std::vector<Placement> SampleBuild(int which, double seconds, Shape &body);

} // namespace rv::art
