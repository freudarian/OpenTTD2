// Riverfold: the loading picture, in which a train drives over a long bridge to its station while the game gets ready, and the main menu with its station signs. See Docs/opening.md.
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

/** What a button of the main menu does. The numbers stand in ARvPlayer::PressSheet. */
enum class Start : int32_t { Continue = 0, New = 1, Choices = 2, SaveAndQuit = 3, Back = 4, Quit = 5, Saves = 6, Together = 7, Leave = 8, Languages = 10, Credits = 13, Scores = 16, Help = 17, Tales = 18, Lessons = 19, Finds = 20, Agree = 21, Terms = 22, Medals = 23 };
struct StartMenu {
	bool can_continue = false, can_go_back = false, guest = false; ///< As GameLoop::Menu.
	std::string company, date;             ///< Of the newest saved game, in the language of the player already. Empty: there is none.
	bool credits = false;                  ///< They lie over the menu. Every window takes its place.
};
/** Signs in the middle, and a strip with small buttons at the lower edge. PageLook::tall: from the first sign to that edge; the page is higher when it needs more. Hit::give is a Start. */
Page StartPage(const StartMenu &menu, const PageLook &look, Kit &kit);

constexpr int TERMS = 1;                   ///< The number of the text on TermsPage. One more when its meaning changes: then everybody is asked again.
/** What each player accepts once, before the first game. Asks: with "I agree" and "Quit"; else only to read, with "Close". Joris approved these words. */
Page TermsPage(bool asks, const PageLook &look, Kit &kit);

} // namespace rvui
