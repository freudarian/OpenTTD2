// Riverfold: a whole line, built only with clicks: the railway, a tram, a ship, an aircraft, a truck and a bus. For tests. See Docs/bars.md.
//
// It looks for a place in the world that is there, and says each time what a player would do next: this button, that place on the land. Somebody else
// does it: Ui/tests/trial.cpp without a picture, and the game with its real mouse (-RvLines). So both try the same clicks, and what fails here needs no build.
//
//     Trial t(Trial::Line::Train);
//     for (Trial::Move m = t.Next(view); m.what != Trial::What::Done && m.what != Trial::What::Failed; m = t.Next(view)) carry out m;
//     t.report: one line for each step.
#pragma once
#include "rvui/bars.h"
#include "rv/safe.h"

namespace rvui {

class Trial {
public:
	enum class Line : uint8_t { Bus, Truck, Train, Tram, Ship, Aircraft, COUNT };
	enum class What : uint8_t {
		Show,     ///< Open this window (`open`), as a button of the main screen does.
		Bar,      ///< The button of the main bar for `open.window`.
		Press,    ///< The button, row or cell in any open window whose act is `press`. Not one that is grey, or that asks something first; but it may be a choice in the list of a button, and then that takes two clicks.
		Land,     ///< A click on the land at `at`.
		Turn,     ///< Ctrl and the wheel, `steps` times.
		Escape,
		Open,     ///< A click without a tool on what stands at `at`: the window `open` must come.
		Wait,     ///< A moment, and ask again. With `days`: so much time must pass in the world.
		Done, Failed,
	};
	struct Move {
		What what = What::Wait;
		std::string name;                  ///< For the player who reads the report.
		Vec2 at;
		double far = 400;                  ///< Metres that should be in the picture around it.
		int steps = 0, days = 0;
		Ask open;
		rv::SafeFunction<bool(const Act &)> press;
	};
	/** What the player sees. */
	struct View {
		const rv::World &world;
		Ask me;                            ///< Company, player and taste.
		const Hand *hand = nullptr;        ///< The tool in the hand, of a bar or of a window.
		std::vector<Ask> open;             ///< All open windows.
	};
	explicit Trial(Line line);
	Move Next(const View &view);           ///< On the thread of the game. Looking for a place can take some seconds.
	std::string report;                    ///< "ok     two clicks build a track", a line for each step.
	uint32_t Vehicle() const { return this->vehicle; }
	Line Which() const { return this->line; }
	static const char *NameOf(Line line);

private:
	struct Step {
		std::string name;
		rv::SafeFunction<std::optional<Move>(const View &)> move; ///< Nothing: there is no place for it.
		rv::SafeFunction<bool(const View &)> done;                ///< Whether it did what it should.
		bool slow = false;                                     ///< It takes time in the world.
	};
	std::vector<Step> steps;
	size_t at = 0;
	int tries = 0;
	bool asked = false;
	Line line;
	/* What was found and built. */
	std::vector<Vec2> way;                 ///< Clicks for the road or track, or places along streets that are there.
	Vec2 ends[2];                          ///< Near these a station must come.
	rv::Cargo cargo = rv::NOTHING;
	std::vector<uint32_t> stations;
	uint32_t depot = 0, vehicle = 0;
	uint16_t model = 0;
	size_t before = 0;
	bool lonely = false;                   ///< Nobody lives near both ends: it can only show that it goes there.
	int order = -1, changes = 0;           ///< How often the vehicle went on to the next order.

	void Add(std::string name, rv::SafeFunction<std::optional<Move>(const View &)> move, rv::SafeFunction<bool(const View &)> done, bool slow = false);
	void Bar(Window bar);
	void Tool(BarItem item);
	void Station(int which, std::string name);
	void Depot(Kind kind, std::string name);
	void Away();
	void Buy(Kind kind, bool quick = false);
	void Orders(Kind kind, bool quick = false);
	bool FindWorks(const View &view, double least, double most);
	bool FindStreet(const View &view, bool rails);
	bool FindShores(const View &view);
	bool FindFields(const View &view);
};

} // namespace rvui
