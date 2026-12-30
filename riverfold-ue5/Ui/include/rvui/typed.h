// Riverfold: every setting by its name, as somebody types it: "Climate = North, with snow". For the file of a server and its typed lines. See Docs/server.md.
#pragma once
#include "rvui/game.h"

namespace rvui {

/** One setting in words. */
struct Typed {
	std::string name, help;
	std::string value, usual;              ///< As the windows show them. SetTyped() understands all of these.
	std::string may;                       ///< What it can be: "Yes or No", "0% to 100%".
	std::string why;                       ///< Why it cannot change now. Empty: it can.
};
/** Of the next world: its land, its towns and its rules. */
std::vector<Typed> TypedOf(const Shelf &shelf);
/** Of a world that runs. */
std::vector<Typed> TypedOf(const rv::World &world);

/** Changes the next world. The name counts without capitals. Gives a sentence that says what is wrong, or nothing. */
std::string SetTyped(Shelf &shelf, const std::string &name, const std::string &value);
/** Finds the command for a world that runs. @param out Give it to the rules, as the host. */
std::string SetTyped(const rv::World &world, const std::string &name, const std::string &value, rv::Command &out);

} // namespace rvui
