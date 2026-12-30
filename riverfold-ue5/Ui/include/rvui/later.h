// Riverfold: clicks that must wait. A guest's command is on its way to the host for a moment, and until it comes back the windows show the world of before.
// A second click in that moment would be made from old lists: a stop would take the place of the one before it, and the wrong wagon would be sold.
// So the game remembers what was clicked, and does it as soon as the answer is there, with the window of then. See Docs/windows.md, "Clicks of a guest".
//
//     when a window is laid out, for each place that does something:   Clicked on = WhereIs(sheet, button, act);
//     a click, while a command is under way:                           remember the window, `on` and what was answered.
//     the answer has come:   Sheet now = Make(world, ask of that window);   if (auto act = Again(now, on, given)) carry it out, and wait again.
//     the answer is no:      forget all that waits.
#pragma once
#include "rvui/drag.h"

namespace rvui {

/** One thing in a window, so that it can be found again when the window has changed. */
struct Clicked {
	int32_t button = 0;                    ///< Button::id. 0: a row or a cell itself.
	int32_t part = -1;                     ///< Of a row or a cell. Button numbers of a part are unique in the window already.
	uint64_t row = NO_ROW, cell = 0;       ///< Keys. The cell: one more than its place in a table, or its key in a strip.
	int32_t same = 0;                      ///< Rows that only show something may share a key: how many of the same key stand above it.
	explicit operator bool() const { return this->button || this->row != NO_ROW; }
};
Clicked WhereIs(const Sheet &sheet, const Button *button, const Act *act); ///< Either may be null. Empty: it is not in this window.
std::optional<Act> Again(const Sheet &now, const Clicked &on, const Given &given = {}); ///< Nothing: it is not there any more, or can't be pressed now.

} // namespace rvui
