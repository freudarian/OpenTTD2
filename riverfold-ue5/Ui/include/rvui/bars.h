// Riverfold: the build bars: one for each kind of transport, as a small window that stays open while the player builds. And what stays in the hand. See Docs/bars.md.
//
//     Bench bench;                                     // The game keeps this.
//     a button of the main bar:    bench.Open(world, me, Window::RailBar);     // Again: closed.
//     each frame:                  draw Make(world, bench.bar) when bench.bar.window is not None: the bar.
//                                  draw Make(world, bench.hand->ask) when bench.hand is there: the small window with the choices.
//     a click in one of those two: if (!bench.Click(world, act, in_bar)) carry it out as in every window;
//     a key:                       if (!bench.Key(world, me, deed)) do what it does elsewhere;
//     Ctrl + the wheel:            Wheel(*bench.hand, steps);
//     each frame with a hand:      Reply r = Use(world, *bench.hand, mouse); bench.hand = r.hand;
//                                  carry out r.act, and then bench.Built(world, ok) when it had commands.
//                                  Think() and the Preview as in tools.h.
//     the right button or Escape:  bench.Cancel();     // First what was begun, then the tool, then the bar.
#pragma once
#include "rvui/keys.h"
#include "rvui/tools.h"

namespace rvui {

/** The buttons of all bars. The numbers stay: they are Button::id, and Ask::about of the tool. */
enum class BarItem : uint32_t {
	None = 0,
	Track = 1, Road = 2, TramTrack = 3, Canal = 4, SecondTrack = 5, Loop = 6, Bridge = 7, Tunnel = 8, WholeLine = 9,
	Depot = 10, Shipyard = 11, Station = 12, BusStop = 13, TruckStop = 14, TramStop = 15, Dock = 16, Airport = 17, Heliport = 18,
	Signals = 20, Waypoint = 21, Buoy = 22, AirPoint = 23,
	Entrance = 30, YardHall = 31, RoofLanding = 32, Airfield = 33, Crossing = 34, Roundabout = 35, CloseTrack = 36, River = 37, Paths = 38, Slip = 39,
	Change = 40, ChangeBridge = 41, Demolish = 42, Clear = 43,
	Raise = 50, Lower = 51, Smooth = 52, Flatten = 53, Shape = 54, Trees = 55, BuyLand = 56, Sign = 57, Head = 58, Beside = 59, Object = 60,
	/* On every bar. */
	Kind = 90, TakeAway = 91, Undo = 92, Redo = 93,
};

class Bench {
public:
	Ask bar;                               ///< The open bar. window None: there is none.
	std::optional<Hand> hand;              ///< The tool in the hand. None: a click chooses things, as always.

	void Open(const rv::World &world, const Ask &who, Window bar); ///< @param who Company, player, taste and host. The bar that is open: it closes. None: closes what is open.
	void Hold(const Ask &tool);            ///< A tool that a window gives instead of a bar: for the headquarters, an industry or a town. Its keys and the wheel work as for the others.
	/** A click on a button in the bar (@p in_bar) or in the window of the tool. False: it is about something else, such as undo or another window. */
	bool Click(const rv::World &world, const Act &act, bool in_bar);
	bool Key(const rv::World &world, const Ask &who, Deed deed); ///< The keys of all tools, and those that take a tool. False: not about building.
	uint32_t Scopes() const;               ///< For Keyboard::Step().
	void Built(const rv::World &world, bool ok); ///< The commands of the tool were carried out, or refused.
	bool Cancel();                         ///< False: there was nothing to put away.
	void PutAway(Window tool);             ///< For Act::put_away. The bar stays.
	void Remember(const Taste &taste);     ///< When the taste changed: the bar and the tool have it too.

private:
	std::map<uint32_t, Ask> kept;          ///< How each tool was left, by bar and button.
	std::map<Window, Ask> bars;
	std::vector<uint64_t> design;          ///< What comes beside a line.
	void Take(const Ask &tool);
	void Leave();
};

const std::vector<Maker> &BarWindows();
struct ItemLook { const char *icon = "", *name = "", *tip = ""; int from = 0; }; ///< From: the first year.
ItemLook LookOf(Window bar, BarItem item);  ///< A button of a bar, as it looks there. An empty name: it is not on that bar.
Window BarOf(BarItem item);                ///< The first bar with this button. For the letters that take a tool.
struct BarLook { Window bar; const char *icon, *name, *tip; Deed deed; }; ///< Deed::COUNT: no key.
const std::vector<BarLook> &Bars();        ///< In this order on the main bar, for a button that opens each. The scene for the picture: see Docs/bars.md.
bool BarExists(const rv::World &world, Window bar); ///< Whether there is something on it in this year.

} // namespace rvui
