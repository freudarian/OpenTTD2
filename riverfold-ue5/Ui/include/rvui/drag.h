// Riverfold: dragging in windows. What can be picked up, where it may go, what to show, and the command. Without Unreal. See Docs/windows.md, "Dragging".
//
//     the left button goes down on a row or cell:   std::optional<Load> load = Lift(world, ask of that window, spot);
//     the mouse has moved 5 pixels since then:       from now on it is dragged. Until then a release is an ordinary click.
//     each picture, or when the spot has changed:    Landing l = Over(world, *load, ask of the window below the mouse, spot);
//                                                    Beside the mouse: load->icon, load->text, and l.tip. Where it would land: l.where.
//     the button goes up:                            Landing l = Over(...) once more; if (l.ok) carry out l.act, or ask l.ask first, for that window.
//     Escape, or the right button:                   forget the load. Nothing has happened yet.
#pragma once
#include "rvui/sheet.h"
#include "rv/dispatch.h"

namespace rvui {

/** What is below the mouse in a window. */
struct Spot {
	uint64_t row = 0;                      ///< Row::key, in the table or strip. ~0: none.
	uint64_t cell = 0;                     ///< In a strip: Cell::key. 0: none.
	int32_t button = 0;                    ///< Button::id of a part, not of a row. 0: none.
	bool after = false;                    ///< In the lower half of the row, or the right half of the cell.
};
constexpr uint64_t NO_ROW = ~uint64_t(0);

/** What hangs on the mouse. */
struct Load {
	enum class What : uint8_t { Vehicles, Group, Order, Wagons, COUNT } what = What::Vehicles;
	Ask ask;                               ///< The window that it came from. Wagons: they are the chosen ones here.
	uint8_t kind = 0;                      ///< Of the vehicles, as in Ask.
	uint32_t id = 0;                       ///< The group; the vehicle with the orders; the depot.
	int32_t place = 0;                     ///< Of the order.
	std::vector<uint64_t> keys;            ///< Vehicles or wagons.
	std::vector<rv::Order> orders;         ///< As they were, because somebody else may change them.
	const char *icon = "";
	std::string text;                      ///< "3 trains"
};
struct Landing {
	enum class Where : uint8_t { Nowhere, Row, Before, After, Cell, Button, All, COUNT } where = Where::Nowhere; ///< Row: light it up. Before and After: a line at the edge of the row. Cell: the gap in a strip. All: the whole window.
	uint64_t row = NO_ROW, cell = 0;
	int32_t button = 0;
	bool ok = false;                       ///< Letting go does something.
	std::string tip;                       ///< What it does, or why it can't. Empty: nothing to say, as over the land.
	Act act;
	std::optional<Button> ask;             ///< Ask what its input says, then carry out ask->then(given).
};

/** Nothing: it can't be dragged, and a press there is only a click. */
std::optional<Load> Lift(const rv::World &world, const Ask &from, const Spot &spot);
/** @param on The window below the mouse, or an Ask with Window::None over the land. */
Landing Over(const rv::World &world, const Load &load, const Ask &on, const Spot &spot);

} // namespace rvui
