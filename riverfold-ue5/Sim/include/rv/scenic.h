// Riverfold: scenic rides. People pay up to 30% more for a ride with a beautiful view. See Docs/economy.md.
#pragma once
#include "cargo.h"
#include "math.h"

namespace rv {

class Terrain;
class Woods;

constexpr int32_t SCENIC_MOST = 300;       ///< Thousandths more, at most.
constexpr double SCENIC_STEP = 100;        ///< Metres between two looks out of the window.
/** What one sees from here, 0 to 1000: water, grown trees and hills. The same on every computer. Safe on any thread as long as nobody changes the land and the woods. */
int32_t ViewAt(const Terrain &land, const Woods *woods, Vec2 p);
/** Thousandths that people pay more for this view, as an average of the ride. */
int32_t ScenicPay(int32_t view);
/** The same for a packet that arrives here. 0 for all other cargo, and for less than a kilometre. */
int32_t ScenicPay(const Packet &packet, int32_t x, int32_t y);

} // namespace rv
