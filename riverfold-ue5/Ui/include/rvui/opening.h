// Riverfold: the loading picture. A train drives over a long bridge to its station while the game gets ready. See Docs/opening.md.
#pragma once
#include "rvui/page.h"

namespace rvui {

/** One picture of the scene. Units: the screen is 1080 high. */
struct OpeningPiece {
	const char *picture;                   ///< A file of Art/pictures/opening. Empty: a plain gold bar.
	double x, y, w, h;
	double alpha = 1;
};
/** In the order to draw them. `wide`: of the screen, in units. `done`: 0 to 1. `seconds`: since the picture appeared, for the smoke and the ship. */
std::vector<OpeningPiece> OpeningScene(double wide, double done, double seconds, bool dark);

struct OpeningTip { const char *icon, *text; };
const std::vector<OpeningTip> &OpeningTips(); ///< Each is a sentence of a help page, so it is true and has its translations.
/** The strip of paper below: a tip, what the game does now, and how far it is. `also`: another sentence behind that, such as how to stop it. */
Page OpeningCard(const OpeningTip &tip, const std::string &doing, const std::string &also, double done, const PageLook &look, Kit &kit);

} // namespace rvui
