// Riverfold: who is on board. Seats on open decks and places behind windows, filled by how many there are. Runs in the game.
#pragma once
#include "life.h"

namespace rv::art {

/** The places for people in a body of a vehicle, in its own frame. They are found in the models by tools/bake_board.cpp. */
struct BoardPlace {
	Frame at;            ///< On an open deck: the middle of the front of a seat, as for PoseSitter. Behind a window: the lower middle of who is seen there, on the glass, and x looks out.
	double high = 0;     ///< Behind a window: how high and how wide who sits there can be. 0: an open seat.
	double wide = 0;
};
const std::vector<BoardPlace> &BoardOf(int body);
/**
 * People on board of one vehicle. Call it after PoseRoad, PoseCar, PoseBoat or PosePlane and before PoseRide: it looks for its bodies in `parts` and adds to them.
 * @param fill 0 to 1, only of people: as many places as that are taken, in an order that looks random, and none at 0.
 * @param view Within `far` people on open decks move. Further away they sit still, and behind windows nobody is seen from one and a half times as far.
 */
void PoseAboard(std::vector<Placement> &parts, double fill, uint64_t seed, const LifeView &view);

/** All bodies of vehicles with places for people. For the tool and the tests only, and slow: it looks at every triangle. */
std::vector<std::pair<int, std::vector<BoardPlace>>> FindBoards();

} // namespace rv::art
