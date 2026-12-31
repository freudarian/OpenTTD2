// Riverfold: the four qualities of the picture, and which one a computer can show. See "The quality of the picture" in Docs/likes.md.
#pragma once
#include "rvui/sheet.h"
#include <optional>
#include <vector>

namespace rvui {

/** The same screen with another picture: what has nothing to do with quality stays. @param level Low to Ultra. */
Display OfQuality(Display screen, Display::Level level);
/** Which of the four this is. Nothing: the player made a choice of their own. */
std::optional<Display::Level> QualityOf(const Display &screen);

/** Begins with the best quality and goes down until the graphics card is quick enough. It measures the real game, so no list of graphics cards grows old. */
class Chooser {
public:
	/** Once in each frame. @param card Milliseconds that the graphics card needed, or 0 when that is not known. @param whole Whether all of the world is there. While it is made again after a change, the frame says nothing. @return whether `screen` has changed. */
	bool Frame(Display &screen, double seconds, double card, bool whole = true);
	double Took() const { return took; } ///< Milliseconds of the last quality that was tried.
	static double Most(const Display &screen); ///< Milliseconds that a picture may take: for 60 in a second, or for the limit of the player.

private:
	static constexpr double SETTLE = 1.5, LOOK = 1.5; ///< Seconds. After a change shadows and light need a moment.
	static constexpr double LONGEST = 8;              ///< Seconds that it waits for the world: in play something is made nearly always.
	static constexpr size_t FEW = 5;                  ///< Frames that must be seen, also on a slow computer.
	bool on = false;
	double since = 0, took = 0, waited = 0;
	Display::Level at = Display::Level::Ultra;
	std::vector<double> seen;
};

/** For the bar below the loading picture. @param views Part of the views that were shown. @param left, most Programs that the graphics card still has to make, now and at most. @return from 0 to 1. */
double LoadedPart(double views, int left, int most);

} // namespace rvui
