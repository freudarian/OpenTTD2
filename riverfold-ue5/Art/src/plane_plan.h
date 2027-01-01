// Riverfold: where things are on aircraft. The models and the rules share it.
#pragma once
#include "rvart/plane.h"

namespace rv::art {

struct Screw { V3 at; double r; int piece; bool left; }; ///< A propeller that turns around x.
struct Leg { double x, y, scale; int wheels; };          ///< 2, 4 or 6 wheels.
struct Jet { V3 at; double r, length; };                 ///< Middle of its front.
struct PlanePlan {
	PlaneSize size;
	std::vector<Screw> screws;
	std::vector<Leg> legs;
	std::vector<Jet> jets;
	double sit = 0;       ///< Angle on the ground, with the tail low.
	bool fixed = false;   ///< Its wheels stay out.
	bool low = false;     ///< They hang below a low wing.
	int engine = -1;      ///< The piece for its jets. -1: they belong to the body.
	int blades = -1;      ///< The piece for its rotor. -1: by its size.
	double tilt = 0;      ///< Its propellers look up on the ground, and turn around a point so far behind them.
	V3 rotor{}; double rotor_r = 0;
	V3 tip{};             ///< Of the left wing.
	V3 tail{};
	V3 door{};
	double beacon = 0;    ///< Height of its back.
};
const PlanePlan &PlanOf(Plane plane);
constexpr V3 PELICAN_HINGE{7.9, 1.78, 0}, DOVE_HINGE{6.2, 0, 3.61}; ///< Of their noses: the left one of two, and the middle of the top.
void PlanNew(std::vector<PlanePlan> &all); ///< Those behind the Whirligig.

} // namespace rv::art
