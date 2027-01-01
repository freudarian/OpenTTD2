// Riverfold: achievements. They belong to the player and this computer, not to a world: Taste::medals, kept with what the player likes. See Docs/medals.md.
//
//     Reached now = FeatsOf(world, company);                      // Once in some seconds, on a world that stands still.
//     if (Earn(now, taste, &notes)) { keep the taste; show and sound each of the notes; }
#pragma once
#include "rvui/company.h"
#include "rvui/game.h"

namespace rvui {

/** One of them, with up to three steps: bronze, silver and gold. One that has a single step is gold at once. */
struct FeatSpec {
	const char *icon, *name, *about;       ///< About: what to do, as a sentence.
	Measure measure;                       ///< Money in cents, before the rise of costs.
	std::array<int64_t, 3> need;           ///< 0: there is no such step.
	int Steps() const { return 1 + (this->need[1] > 0) + (this->need[2] > 0); }
};
constexpr int FEATS = 24;
const std::array<FeatSpec, FEATS> &Feats(); ///< New ones only at the end: the numbers are kept.

/** How far a company is with each of them. The game takes this where the rules run, and gives it to Earn() where the choices of the player are. */
struct Reached { bool counts = false; std::array<int64_t, FEATS> have{}; int64_t index = 1000000; int32_t year = 0; std::string company; };
Reached FeatsOf(const rv::World &world, uint8_t company);
std::string NoMedals(const rv::World &world); ///< Why nothing can be earned in this game: Creative, unlimited money, the sandbox. Empty: it counts.

struct MedalNote { const char *icon = "", *name = ""; int level = 0; }; ///< To show with MedalPage() of page.h.
/** Puts what was reached since the last time into `taste`. False: nothing new. */
bool Earn(Reached now, Taste &taste, std::vector<MedalNote> *notes = nullptr);

Sheet MakeMedals(const rv::World &world, const Ask &ask);
Sheet MakeMedals(const Shelf &shelf, const Ask &ask); ///< In the main menu: without how far a company is.

} // namespace rvui
