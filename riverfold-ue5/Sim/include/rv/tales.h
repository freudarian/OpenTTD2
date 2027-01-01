// Riverfold: the scenarios that come with the game. See Docs/scenarios.md.
#pragma once
#include "rv/world.h"

namespace rv {

/** For the list in the main menu. */
struct Scenario {
	const char *key;         ///< Also of its picture: Tale<key>.png.
	const char *title, *about, *goal;
	int32_t year;
	Climate climate;
	uint8_t level;           ///< 1: easy, to 3: hard.
};
const std::vector<Scenario> &Scenarios(); ///< The easiest first.

/** The land and the rules. Made anew each time, so a new version of saved games does not matter. */
NewGame GameOf(const Scenario &scenario, const Parallel &parallel);
/** The goals and pages for that world when it is just made, and BeginStory at the end. Give them in this order, as the host. */
std::vector<Command> StoryOf(const Scenario &scenario, const World &world);

} // namespace rv
