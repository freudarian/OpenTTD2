// Riverfold: the window for a new game: which land, which towns, which rules, with a small map of the world before it is made. See Docs/windows.md.
#pragma once
#include "rvui/game.h"
#include "rvui/loop.h"

namespace rvui {

/** What the land will look like. */
struct Sketch {
	Image image;                           ///< From above, 720 by 330: north at the top. Around the map the land goes on, paler.
	int32_t towns = 0, cities = 0, people = 0, works = 0;
	int32_t missed = 0;                    ///< Towns of the player's own list that cannot be there,
	std::string missing;                   ///< and the names of the first five.
	double water = 0, highest = 0;         ///< From 0 to 1, and metres.
	uint64_t key = 0;                      ///< KeyOf() of the choices that it was made from.
};
uint64_t KeyOf(const rv::MapChoices &choices); ///< Another number for another land.
/** Makes the same land as the game will, and draws it: 0.1 seconds for 4 km, 3 for 32 km, on any thread but that of the game. Null: `progress` stopped it, or the choices do not work. */
std::shared_ptr<const Sketch> DrawSketch(const rv::MapChoices &choices, const rv::Parallel &parallel, const rv::MapProgress &progress = {});

/** Window::NewGame. It needs no world: Make(shelf, ask) gives it. Its clicks change Shelf::map (Act::map) and Shelf::settings (commands, for Do()). Ask::tab: the page. */
Sheet MakeNewGame(const Shelf &shelf, const Ask &ask);
/** For GameLoop::New(), after Act::start. @param addons ChosenOf(). */
NewWorld NextWorld(const Shelf &shelf, std::vector<rv::UsedAddOn> addons);

} // namespace rvui
