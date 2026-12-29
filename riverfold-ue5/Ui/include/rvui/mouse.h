// Riverfold: how the mouse moves the camera, as the player likes it (Taste::steering). Without Unreal. See Docs/likes.md.
#pragma once
#include "rvui/sheet.h"

namespace rvui {

/** What pulling with a button does to the camera. A short click with the right button stays what it is: the end of a line. */
enum class Pull : uint8_t { Turn, Move };
enum class MouseButton : uint8_t { Right, Middle };
Pull PullOf(const Steering &steering, MouseButton button);

/** Moves the view when the mouse is at the edge of the screen. One for each player. */
class EdgeScroll {
public:
	/** @param x, y Of the mouse, in the same unit as the size of the screen. @param full The game fills the whole screen.
	 *  @param busy A button is down to turn or move the camera, a window is being dragged, or a menu is open: nothing moves.
	 *  @return x to the right, y ahead: each from -1 to 1. Use it as the arrow keys, times the speed. */
	Vec2 Step(double seconds, const Steering &steering, double x, double y, double width, double height, bool full, bool busy);
private:
	double waited = 0;
};

/** Factors on the usual speeds of the game. */
struct Speeds {
	double move = 1;                       ///< Keys, the edge, and pulling the land does not need it.
	double turn = 1;                       ///< Keys and pulling, to the side and up and down.
	double tilt = 1;                       ///< The same, but less than 0 when up and down are the other way round.
	double wheel = 1;                      ///< Less than 0: the other way round.
};
Speeds SpeedsOf(const Steering &steering);

} // namespace rvui
