// Riverfold: one sentence for a new player: what comes next, until the first line and the first railway earn money. See Docs/first-minutes.md.
//
// It looks at the world and at what is open, never at what was clicked. So it is right also when somebody does things in another order, and a saved game needs nothing for it.
//
//     FirstLine first;                                  // The game keeps this.
//     some times in a second, while taste.first_line:   NextStep s = first.Look(world, me, hand, open);
//     s.text is not empty: draw StripPage(s, look, kit) above the build bars. Its cross: taste.first_line = false, or in a lesson first.over = true.
//     Its other button (Hit::What::Act): look at s.at, or open Window::Lessons when there is none.
//     s.bar, s.press, s.at: a soft light around that button, or that place on the land.
//     s.done: the line earns. Show it for STAYS seconds, and then taste.first_line = false.
#pragma once
#include "rvui/bars.h"
#include "rv/safe.h"

namespace rvui {

struct NextStep {
	/* What the player has reached. Only for the tests and the report: the text is what counts. */
	enum class At : uint8_t { Nothing, Begin, Second, Shed, Free, Buy, Orders, Start, Rides, Lost, Done, COUNT } step = At::Nothing;
	std::string text;                      ///< Empty: nothing to say.
	const char *icon = "Info";
	Window bar = Window::None;             ///< The button of the main bar that opens this one.
	rv::SafeFunction<bool(const Act &)> press; ///< Whether a button in an open window is the one that is meant. None: no button.
	std::optional<Vec2> at;                ///< A click on the land, on what stands here.
	bool done = false;
	Lesson lesson = Lesson::None;          ///< Of which it is a step.
	bool operator==(const NextStep &o) const { return this->step == o.step && this->text == o.text; }
};

/** @param open All open windows, with the bar. @param hand The tool in the hand, or null. */
NextStep StepOf(const rv::World &world, const Ask &me, const Hand *hand, const std::vector<Ask> &open, Lesson lesson = Lesson::None);

class FirstLine {
public:
	Lesson lesson = Lesson::None;          ///< From GameLoop::Teaching(), once for each world.
	bool over = false;                     ///< The player closed the strip of a lesson, or has read its last sentence.
	static constexpr double STAYS = 60;    ///< Seconds that the last sentence is seen.
	/** Says nothing in a world where a railway earned already when it was opened, or where many vehicles are: whoever has that knows how. */
	NextStep Look(const rv::World &world, const Ask &me, const Hand *hand, const std::vector<Ask> &open);
private:
	bool began = false;                    ///< Something was said in this world.
	uint64_t tick = 0;
	uint8_t company = 0;
};

} // namespace rvui
