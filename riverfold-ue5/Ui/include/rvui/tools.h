// Riverfold: the tools to build with. Which options they have, what the mouse does, what to show before it happens, and the command.
// Nothing here knows about pixels, meshes or Unreal. See Docs/tools.md.
//
//     Hand hand = Take(world, ask);                    // A tool in the hand. The game keeps this. hand.ask is its panel: a window as all others.
//     Sheet panel = Make(world, hand.ask);             // Its options. A click there gives a new Ask as always: hand.ask = *act.go.
//     each frame:   Reply r = Use(world, hand, mouse); // Quick, except in the frame where something is built.
//                   hand = r.hand; carry out r.act as for a window; tell r.say; when r.ask is there, ask that first, as for a button.
//     sometimes:    Thought t = Think(world, hand);    // Quick. When t.key is another one than before, and on any thread:
//                   Preview p = t.work(land);          // What would happen here, with the price or the reason why not.
//
// The bars from which a player takes these tools, and what stays in the hand after building: see bars.h.
#pragma once
#include "rvui/sheet.h"
#include "rv/layers.h"
#include "rv/safe.h"
#include <map>

namespace rvui {

/** The mouse, as it is in this frame. */
struct Mouse {
	Vec2 at;                               ///< Metres: the place on the land, or on a bridge that is nearer.
	bool over = false;                     ///< It points at the world, and not at a window.
	bool down = false;                     ///< The left button.
	double far = 500;                      ///< Metres from the camera, for how near a click must be to a sign.
	double seconds = 0;                    ///< Since the last frame.
	bool other = false;                    ///< Ctrl is held: the other way to use a tool.
};
struct Hand {
	Ask ask;                               ///< The tool with its options.
	Vec2 at, from;                         ///< The mouse, and where the button went down.
	bool over = false, down = false;
	double far = 500;
	bool other = false;
	double rests = 0;                      ///< Seconds that the mouse has not moved.
	uint32_t held = 0;                     ///< A thing that is being pulled, such as a sign.
	std::optional<Vec2> built;             ///< Something was just built with the mouse here. Nothing is shown until the mouse goes away from it: that the same does not fit there again would look like a failure.
	/* For brushes. */
	uint32_t stroke = 0;
	double level = 0;                      ///< Not for the game.
	bool started = false;                  ///< This stroke does something.
	std::vector<Vec3> ends;                ///< The two ends of a slope, as high as the land was.
	/** A road, track or canal that is being drawn: a click for each point. */
	struct Line {
		bool on = false;                   ///< It has a beginning.
		bool pulls = false;                ///< The button of the first click is still down: pulling away gives the direction to start in.
		bool leaves = false;               ///< That direction is given: towards `way`.
		bool pinned = false;               ///< The next point is chosen, and the button is still down: pulling away gives the direction to arrive in.
		bool arrives = false;              ///< That one is given: towards `turn`.
		Vec2 from, way, pin, turn;
		double from_up = 0;                ///< Metres above the ground where it begins.
		/* A whole line, that the game finds by itself. */
		bool ends = false;                 ///< It has an end too: `to`.
		Vec2 to;
		std::vector<Vec2> through{};       ///< Places in between where the player wants it, in order.
		int grip = -1;                     ///< The point that the mouse holds: 0 the beginning, then those in between, then the end. -1: none.
		bool moved = false;                ///< And has pulled away.
		int64_t price = -1;                ///< The button that builds it is pressed, and it cost so much then. It is built as soon as the game has looked again. -1: not pressed.
	} line;
	bool Pulls() const { return this->down && (this->at - this->from).Length() >= 3; }
};

/** Something to draw over the land, in the colour of its tone: Good is new, Bad goes away, Warning is in the way, Company is owned. */
struct Mark {
	enum class Shape : uint8_t { Line, Area, Circle, Spot, Arrow, Word } shape = Shape::Line; ///< Arrow: from the first point to the second, never smaller than it can be seen. Each pair after that is another place for it, for when the one before is not on the screen or lies under a window. Word: only `text`, without a sheet of paper behind it.
	std::vector<Vec3> points;              ///< Of a line; the corners of an area; or one place.
	double wide = 4;                       ///< Metres: the width of a line, or the radius of a circle.
	Tone tone = Tone::Good;
	bool hangs = false;                    ///< The heights of the points count, as on a bridge. Otherwise it lies on the land.
	bool arrows = false;                   ///< Along a line: in this direction.
	const char *icon = "";                 ///< Above it. Always for a spot.
	std::string text{};                    ///< Beside the icon.
	uint8_t company = 0;                   ///< For Tone::Company.
	bool dashed = false;                   ///< A line or an area: where a ship lies, or what must still be deeper.
	bool edge = false;                     ///< The line around what will be built: a few points wide on the screen, however far away, with a dark edge.
};
/** What will stand there, for who can draw the real models: half clear, before the click. Only copies, and pointers to things that never change. What it does not name is not new. */
struct Ghost {
	std::shared_ptr<const rv::Network> net;
	rv::LayoutPtr layout;                  ///< With the new parts, whose numbers are below.
	std::vector<uint32_t> slabs, stops;
	rv::RailsPtr rails;
	std::vector<uint32_t> depots;
	rv::StreetsPtr streets;
	std::vector<uint32_t> yards;
	rv::HarboursPtr harbours;
	std::vector<uint32_t> shipyards;
	rv::SitePtr site;
	rv::BuildingPtr house;
	std::optional<rv::Landmark> mark;
	struct Head { Vec3 p; double turn = 0; int size = 0; };
	std::optional<Head> head;
	uint8_t company = 0;                   ///< Whose colours it has.
	uint8_t style = 1;                     ///< Of a railway station: rv::StationStyle.
	rv::Outline outline;                   ///< As long as its shape and all that is above stay the same, the picture only has to move.
	bool Any() const { return !this->slabs.empty() || !this->stops.empty() || !this->depots.empty() || !this->yards.empty() || !this->shipyards.empty() || this->site || this->house || this->mark || this->head; }
};
/** What a company can build with. */
struct Purse {
	int64_t cash = 0, room = 0;            ///< Cents. Room: how much more it may borrow.
	bool endless = false;                  ///< Endless money, or the creative mode: nothing is ever too dear.
	int64_t Lacks(int64_t cost) const { return this->endless || cost <= 0 || cost <= this->cash ? 0 : cost - this->cash; }
	std::string Words(int64_t cost) const; ///< How much is short, and whether a loan can cover it. Empty: there is enough.
};
Purse PurseOf(const rv::World &world, uint8_t company);

struct Preview {
	bool shown = false;                    ///< False: nothing to show, and no words.
	bool ok = false;                       ///< A click would do it.
	std::string what;                      ///< "Change 340 m of road", in a few words.
	std::string problem;                   ///< Why not.
	std::optional<Vec3> where;             ///< Of the problem: put a sign there.
	std::optional<int64_t> cost;           ///< Cents. Less than 0: money comes back.
	int64_t lacks = 0;                     ///< Cents. More than 0: only the money is missing. Then `problem` says so, and new lines get a colour of their own.
	std::vector<Vec3> beyond;              ///< The points of a new line that the money does not reach. Empty: nobody knows, so all of it.
	bool most = false;                     ///< The price is the most it can be: part of it may stay, when a vehicle or a council is in the way.
	std::vector<Row> facts;                ///< More to know, two cells each.
	std::vector<Mark> marks;
	std::string sure;                      ///< To be asked before it happens. Empty: nothing.
	std::vector<rv::Command> commands;     ///< What a click sends.
	std::optional<Button> ask;             ///< Instead of that, a click asks this first: words on a sign, or a kind of bridge.
	std::optional<Act> act;                ///< Or it does this: the window of an airport.
	/* For who can draw the new roads themselves. */
	std::shared_ptr<const rv::Network> after;
	std::vector<uint32_t> edges;           ///< Of `after`: new or changed.
	std::shared_ptr<const Ghost> ghost;    ///< The buildings. Null: none. Also of what is refused, when its place is known.
	std::vector<rv::Hindrance> blocked;      ///< What is in the way of the building, to be drawn red. Only when it is refused.
	Tone tone = Tone::Good;                ///< Of its outline: Good, Warning for possible but look out, Bad for not possible.
	std::optional<Vec3> end;               ///< Of a new line: the next piece begins there.
	Style style;                           ///< Of the player, for Panel().
	Part Panel() const;                    ///< The words beside the mouse: what, the price, the facts, and the problem in red.
};
/** The tools whose settings can be kept as an own favourite: stations, stops, depots, docks, airports, houses and lines. */
bool CanKeep(Window window);
std::string FavouriteName(const std::string &text); ///< Of a favourite: one line, at most 40 letters.
/** For the key "Only show the price": what a click would do and cost, in one line. */
std::string PriceWords(const Preview &preview);
struct Thought {
	uint64_t key = 0;                      ///< Changes when the answer may be another one. 0: nothing to show.
	rv::SafeFunction<Preview(const rv::Terrain &)> work; ///< Safe on any thread, as MakePlan() is. Holds all that it needs, except the land.
	explicit operator bool() const { return bool(this->work); }
};
struct Reply {
	Hand hand;
	Act act;                               ///< Often nothing.
	std::string say;                       ///< Why nothing happened.
	std::optional<Button> ask;             ///< Ask what its input says, then carry out ask->then(given).
};

Hand Take(const rv::World &world, const Ask &ask); ///< A tool in the hand, with its usual options where the Ask has none.
Reply Use(const rv::World &world, const Hand &hand, const Mouse &mouse); ///< Call it in each frame, also when nothing moves.
Thought Think(const rv::World &world, const Hand &hand);
Preview See(const rv::World &world, const Hand &hand); ///< Both at once, on the thread of the game: for a click and for tests.
bool Cancel(Hand &hand);                   ///< The right button or Escape: forgets what was begun. False: there was nothing, so put the tool away.
void Wheel(Hand &hand, int steps);         ///< With Ctrl: a larger or smaller brush, or turning what will be placed: by 15 degrees, or to the other side of the road or track.
Ask Turned(const Ask &ask, int steps);     ///< The same for a button or a key. For a tool that turns nothing: as it was.
bool IsTool(Window window);
Wash WashFor(const Ask &tool);             ///< The colours that help with this tool, for who has chosen none: how deep the water is, for a dock, a shipyard, a buoy and digging.
bool Turns(Window window);                 ///< It has a direction, or two sides: for the help beside the mouse, and the keys.

/* ---------------------------------------------------------------- Beside a line */

/** The design in the panel Beside, for LayOut() and World::Try(). It lies in Ask::picked, so it is kept with the Ask. */
rv::Design DesignOf(const Ask &ask);
Ask WithDesign(Ask ask, const rv::Design &design);
/** Adds to a Build what the design puts beside its first line. Gives the problem, or nothing. */
std::string Beside(const rv::World &world, const rv::Plan &line, const rv::Design &design, rv::Build &build);
/** One line of text for a file of the player, and back. Nothing when it makes no sense. */
std::string TextOf(const rv::Design &design);
std::optional<rv::Design> DesignFrom(const std::string &text);
/** The designs that this player has kept: Taste::kept, at the end of the panel Beside. A click takes one. */
Part KeptDesigns(const Ask &ask, const std::vector<rv::Design> &kept);

/* ---------------------------------------------------------------- Help for the tools that the game has */

/** What the remove tool of the game would take away here, with its price or the reason why not. The same as See() of the tool Demolish. */
Preview Removal(const rv::World &world, const Ask &ask, Vec2 at);
/** Who a planned station would serve: the area, the people, and the cargos that it brings and takes. @param plan As PlanStation() gives it. */
Preview Served(const rv::World &world, const rv::StationPlan &plan, uint8_t company);
/** The track that trains of this company have claimed, for the signal tool. Only what lies in the rectangle. */
std::vector<Mark> Claimed(const rv::World &world, uint8_t company, Vec2 low, Vec2 high);

/** Money that was just earned, to float up from the vehicle. */
struct Amount { Vec3 p; int64_t cents = 0; uint8_t kind = 0; uint32_t vehicle = 0; std::string text; }; ///< Kind: as in vehicles.h.
class Till {
public:
	/** Call it a few times in each second. The first time it gives nothing. */
	std::vector<Amount> Ring(const rv::World &world, uint8_t company);
private:
	std::map<uint64_t, int64_t> told;
	bool open = false;
};

/** The way that a vehicle goes by its orders, to show while the window Orders is open: Ask::kind and Ask::about. */
std::vector<Mark> Route(const rv::World &world, const Ask &ask);

const std::vector<Maker> &ToolWindows();

} // namespace rvui
