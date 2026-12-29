// Riverfold: light at night. Rules that find every lamp, choose which ones get a real light, and lay cheap light on the ground for the others.
#pragma once
#include "plane.h"
#include "road.h"
#include "ship.h"
#include "train.h"
#include "industry.h"
#include <span>

namespace rv::art {

/** One place that gives light. */
struct NightLight {
	enum class Kind : uint8_t {
		Lamp,    ///< Goes on when it gets dark, each at its own moment.
		Window,  ///< What falls out of a shop: goes off when people go to bed.
		Always,  ///< Fire, and lamps of vehicles: whenever it is dark.
	} kind = Kind::Lamp;
	bool ahead = false;    ///< Shines along `way`, as headlights do. Otherwise all around.
	V3 at, way{1, 0, 0};
	V3 colour{1, .78, .5}; ///< Linear.
	double reach = 11;     ///< How far one sees its light on the ground, in metres. `ahead`: how far the beam goes.
	float order = 0;       ///< From 0 to 1, always the same for the same place.
};
constexpr double LAMP_CANDELA = 9000, LAMP_REACH = 11; ///< A street lamp. Others follow with the square of their reach.
double CandelaOf(const NightLight &light);
/** Where its light ends: AttenuationRadius of a real light, and the size of a pool. */
double RadiusOf(const NightLight &light);

/** Every lamp of a building, station, industry, street or dock: from its pieces, and from its marks where no piece has a lamp. `share` below 1 leaves some dark, for an industry that sleeps. */
void LampsOf(std::span<const Placement> still, std::span<const Mark> marks, std::vector<NightLight> &out, double share = 1);
/** Light that falls out of large windows at the street: one for each stretch of about 6 m. */
void SpillOf(std::span<const Placement> still, std::vector<NightLight> &out);

/* ---- Vehicles, ships and aircraft, each frame. Call these only when it is dark. ---- */

/** `parts`: always the same number for the same vehicle; -1 is not there. Draw HEAD_BEAM with M_Beam and LIGHT_POOL and LIGHT_AHEAD with M_Pool; the others are ordinary pieces. */
struct NightPose { std::vector<Placement> parts; std::vector<NightLight> lights; };
/** @param body From BodyOf. @param ahead The way that the train goes. */
void LightCar(Car car, const Frame &body, V3 ahead, bool first, bool last, NightPose &out);
/** @param backwards A tram that shows its back to where it goes. */
void LightRoad(const RoadArt &art, std::span<const V3> holds, bool backwards, NightPose &out);
void LightCar(std::span<const V3> holds, NightPose &out); ///< A private car.
void LightBoat(Boat boat, const Frame &frame, NightPose &out);
/** Next to PosePlaneLamps: the beam of an aircraft that lands or takes off. */
void LightPlane(Plane plane, const Frame &frame, bool landing, NightPose &out);

/* ---- What to draw. ---- */

struct NightNow { double lamps = 1, windows = .4; };   ///< The same two numbers from 0 to 1 that M_Art gets.
bool IsLit(const NightLight &light, const NightNow &now);
struct NightBudget {
	int real = 24;       ///< Lights of the engine, for what is nearest.
	int pools = 1500;    ///< Light on the ground, at most.
	double far = 1800;   ///< Metres where the pool of a street lamp has faded. Large lamps go on further, small ones stop before.
};
struct NightPlan {
	struct Real { int light; double share; }; ///< Its number in `lights`, and how much of CandelaOf to give it. The pool below it has the rest.
	std::vector<Real> real;
	std::vector<Placement> pools;             ///< For M_Pool: LIGHT_POOL and LIGHT_AHEAD. The tint is the colour, darker where it fades.
};
/** Chooses for one camera. Again when the camera has moved some metres, not each frame. */
NightPlan PlanNight(std::span<const NightLight> lights, V3 eye, const NightNow &now, const NightBudget &budget = {});
/** The pool of one light. For vehicles: call it each frame with share 1. */
Placement PoolOf(const NightLight &light, double share);
/** What M_Pool gives at a place, before the colour of the ground: the same sum as in the material, to test and to draw pictures. */
V3 PoolAt(const Placement &pool, V3 at, V3 normal);

/** Vehicles, whose windows stay lit all night. RvMakeAssets can mark their panes. */
bool LitAllNight(int piece);

/** 0 a street with a bus and cars, 1 two trains. */
std::vector<Placement> SampleNight(int which, std::vector<NightLight> &lights, Shape &body);

} // namespace rv::art
