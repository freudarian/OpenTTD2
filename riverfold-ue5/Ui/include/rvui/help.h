// Riverfold: the help window: short pages about everything a player does, with a search. What it tells comes from the rules, so it is never out of date. See Docs/help.md.
#pragma once
#include "rvui/first.h"

namespace rvui {

/** One page each, in the order of the front page. Ask::about of Window::Help. 0: the front page. */
enum class Topic : uint8_t {
	None,
	Bus, Truck, Tram, Railway,
	Signals, Stations, Orders, Depots,
	Service, Cargo, Industries, Towns,
	Ships, Aircraft, Land, Money,
	Camera, Time, Together, Keys,
	COUNT
};
Ask HelpOn(const Ask &me, Topic topic = Topic::None); ///< To open a page from anywhere: Go(HelpOn(ask, Topic::Signals)).
Topic TopicOf(const Ask &ask);             ///< The page that belongs to a window or a tool. None: there is none.
/** For the key and the button: about the tool in the hand, or else the window in front. Both may be null. */
Ask HelpHere(const Ask &me, const Hand *hand, const Ask *front);
/** What Act::show means: where the soft light of first.h goes. First to the button of the bar, and when that is open to the button on it. */
NextStep Pointer(const Act::Show &show, Window open);
Sheet MakeHelp(const rv::World *world, const Ask &ask); ///< Without a world, in the main menu: without prices and buttons to build.
const std::vector<Maker> &HelpWindows();

} // namespace rvui
