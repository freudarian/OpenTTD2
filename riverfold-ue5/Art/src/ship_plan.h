// Riverfold: where things are on ships. The models and the rules share it.
#pragma once
#include "rvart/ship.h"

namespace rv::art {

struct Hold { double x0, x1, half, z; }; ///< z: the deck around it.
struct Stack { V3 at; double r, high, lean, flat; bool modern; }; ///< A funnel, from its foot.
struct ShipPlan {
	BoatSize size;
	std::vector<Hold> holds;
	double goods = 1;            ///< Scale of what lies in them.
	std::vector<Stack> funnels;
	std::vector<V3> radars;
	std::vector<V3> cranes;      ///< Top of the foot on which one turns.
	std::vector<V3> paddles;     ///< Middles of the wheels, with the outside of the ship at larger |y|.
	std::vector<V3> screws;      ///< Propellers in the air.
	struct Wind { V3 at; int piece; };
	std::vector<Wind> sails;     ///< Foot of what turns in the wind.
	V3 lamp;                     ///< On the mast.
	V3 bridge;                   ///< Its middle.
	double wing;                 ///< Half the width where the red and green lamps are.
	double top = 0, back = 0;    ///< Windows for the light inside: from the back to the bridge.
};
const ShipPlan &PlanOf(Boat boat);
constexpr double FOIL_LIFT = .9; ///< How much higher the Flying fish stands while it sails.
constexpr double PADDLE_R = 2.7, AIR_SCREW_R = 2.35;

} // namespace rv::art
