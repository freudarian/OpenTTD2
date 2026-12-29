// Riverfold: the windows for towns, buildings, districts, industries and news. See Docs/windows.md.
#pragma once
#include "rvui/sheet.h"
#include "rv/building.h"

namespace rvui {

/** The window of one building. Ask::about is its number, and Ask::filter its place in millimetres, to find it quickly. */
Ask AboutBuilding(const Ask &ask, const rv::Building &building);

/** What the player chose about news, one for each rv::NewsGroup, for rv::NewsDesk::choice. It lives in the filter of Window::News: keep that Ask between games. */
struct NewsWish { int32_t mine = 2, others = 2; }; ///< Numbers of rv::Show: 0 only in the list, 1 one line, 2 the newspaper.
NewsWish WishOf(const Ask &news, size_t group);

const std::vector<Maker> &PlaceWindows();

} // namespace rvui
