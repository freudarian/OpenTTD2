// Riverfold: one window follows the player, instead of a new one beside it for each click. Without Unreal. See "One window follows" in Docs/windows.md.
//
//     a click wants a window:    int i = Heir(open, wanted, from, in the main menu);
//         i >= 0: that window shows it from now on:  trail[i].Leave({its ask, ...}, wanted);
//         otherwise a new one opens beside the others.
//     the arrow in the title:    if (auto before = trail[i].Back()) it shows that again; otherwise Sheet::back.
#pragma once
#include "rvui/sheet.h"

namespace rvui {

/** It stays while the player does something else: a camera, the chat, a page of help, a bar. Nothing takes its place, and it takes none. */
bool Stands(Window window);
/** Side by side, because things are pulled from one into the other. */
bool Partners(Window a, Window b);

struct Opened {
	Window window = Window::None;
	bool free = true;                      ///< Not pinned, and no bar or tool.
};
/** Which of the open windows shows `wanted` from now on. -1: none of them, so it opens beside them.
 *  @param open The last one lies on top. @param from The one that was clicked in. -1: the land, a bar or a key. @param menu In the main menu: there one window is enough for everything. */
int Heir(const std::vector<Opened> &open, Window wanted, int from, bool menu = false);

/** The pages of a window: itself and what belongs to it. Empty: it stands alone. Each one that opens another window is for the same place.
 *  @param sheet Made already: whose thing it shows counts. @param menu In the main menu, where there is no company. @param world So that nobody is led to books of a company that is not there. */
std::vector<Button> PagesOf(const Ask &ask, const Sheet &sheet, bool menu = false, const rv::World *world = nullptr);

Window TopOf(Window window);               ///< Under which button at the top of the screen it is: Fleet, Towns, Company, Game or itself.

/** What a window showed before, for the arrow in its title. */
class Trail {
public:
	struct Step { Ask ask; bool shelf = false; double scroll = 0; };
	void Leave(Step now, const Ask &next); ///< Call it before the window changes. Another page or another order of the same list is no step, and who goes to the last step goes back.
	void Turn(const Ask &page);            ///< Another page of the same strip is no step either. But who turns to where the last step was, has gone back.
	std::optional<Step> Back();
	bool Empty() const { return this->steps.empty(); }
	static constexpr size_t MOST = 20;     ///< The oldest is forgotten.
private:
	std::vector<Step> steps;
};

} // namespace rvui
