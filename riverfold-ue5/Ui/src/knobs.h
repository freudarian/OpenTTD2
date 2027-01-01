// Riverfold: settings as the windows show them. Not for the game.
#pragma once
#include "firm.h"
#include "rvui/game.h"
#include "rv/safe.h"

namespace rvui {

/** One setting: how it is called, shown and changed. */
struct Knob {
	int32_t id = 0;                        ///< One more than its rv::Setting. From 100: what other parts of the rules keep.
	SettingsTab tab = SettingsTab::Game;
	std::string name, help;
	int32_t value = 0, least = 0, most = 1, step = 1, normal = 0;
	enum class Shown : uint8_t { Switch, Words, Count, Percent, Hundredths, Thousands, Metres, Year, Pace } shown = Shown::Switch;
	std::vector<const char *> words;       ///< From least on.
	std::string why;                       ///< Why it cannot change now.
	rv::SafeFunction<rv::Command(int32_t)> set;
	rv::SafeFunction<Act(int32_t)> put;       ///< In the place of `set`, for what is no command.
	Act To(int32_t v) const { if (this->put) return this->put(v); Act a; a.commands = {this->set(v)}; return a; }
};
/** @param world Null: for a new game. */
std::vector<Knob> KnobsOf(const rv::World *world, const rv::Settings &settings, const rv::TownRules &towns, const Ask &ask);
/** What the window of a new game shows on page Ask::tab, 0 to 3: the land as well as the rules. */
std::vector<Knob> KnobsOfNew(const Shelf &shelf, const Ask &ask);
Knob LandKnob(const Shelf &shelf);         ///< The ready-made lands of start.h in one row.
std::string TextOf(const Knob &knob, int32_t value);
Row RowOf(const Knob &knob);               ///< For a table of three columns: name, value and nothing.
Part KnobTable();                          ///< With those columns.
const char *const ONLY_HOST = "Only the host can do this.";

} // namespace rvui
