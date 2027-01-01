// Riverfold: the window for a new game: which land, which towns, which rules, with a small map of the world before it is made. See Docs/windows.md.
#pragma once
#include "rvui/game.h"
#include "rvui/loop.h"
#include <array>

namespace rvui {

/** A ready-made land: a few clicks in one. It changes all of the land and the names, but not the size, the number of the world, or a rule. */
struct Land { const char *name, *tip; void (*change)(rv::MapChoices &); };
inline constexpr int LANDS = 10;
const std::array<Land, LANDS> &Lands();
void UseLand(rv::MapChoices &map, int which);
int LandOf(const rv::MapChoices &map);     ///< Which of them this is. -1: the player changed something.

/** What the land will look like. */
struct Sketch {
	Image image;                           ///< From above, with north at the top: 720 wide, and as high as the map asks for. Around the map the land goes on, paler.
	std::vector<MapLabel> names;              ///< Of the towns, the largest first.
	int32_t towns = 0, cities = 0, people = 0, works = 0;
	int32_t missed = 0;                    ///< Towns of the player's own list that cannot be there,
	std::string missing;                   ///< and the names of the first five.
	double water = 0, highest = 0;         ///< From 0 to 1, and metres.
	double apart = 0;                      ///< Metres from a town of more than 800 people to the next one, for half of them. 0: there are no two.
	uint64_t key = 0;                      ///< KeyOf() of the choices that it was made from.
};
uint64_t KeyOf(const rv::MapChoices &choices); ///< Another number for another land.
/** Makes the same land as the game will, and draws it: 0.1 seconds for 4 km, 3 for 32 km, on any thread but that of the game. Null: `progress` stopped it, or the choices do not work. */
std::shared_ptr<const Sketch> DrawSketch(const rv::MapChoices &choices, const rv::Parallel &parallel, const rv::MapProgress &progress = {});
/** For Shelf::lands: the same for all ready-made lands, about 2 seconds. They are always the same, so once is enough. */
std::shared_ptr<const Image> DrawLands(const rv::Parallel &parallel, const rv::MapProgress &progress = {});

/** A world as a short text, for a friend: the land with all choices and the first year, but no other rule. Empty: it has a picture or places of its own, which don't fit in there. */
std::string TextOfWorld(const rv::MapChoices &map);
std::string ReadWorld(const std::string &text, rv::MapChoices &out); ///< What is wrong with it. Empty: nothing.

/** Window::NewGame. It needs no world: Make(shelf, ask) gives it. Its clicks change Shelf::map (Act::map) and Shelf::settings (commands, for Do()). Ask::tab: 0 what most players choose, 1 to 4 all choices. */
Sheet MakeNewGame(const Shelf &shelf, const Ask &ask);
/** For GameLoop::New(), after Act::start. @param addons ChosenOf(). */
NewWorld NextWorld(const Shelf &shelf, std::vector<rv::UsedAddOn> addons);

} // namespace rvui
