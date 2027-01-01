// Riverfold: lessons: one thing to learn by doing it, each in a world of its own. See Docs/lessons.md.
//
// A lesson starts from the main menu or from a page of the help: Window::Lessons, made by GameLoop::Make. Then the strip of first.h leads through it:
//
//     FirstLine first; first.lesson = loop.Teaching();   // Once for each world. CourseOf(first.lesson).at: look there at first.
#pragma once
#include "rvui/loop.h"

namespace rvui {

/** All lessons are in The River Bend, so their places are known. Each was played there with clicks: Ui/tests/lessons.cpp. */
struct Course {
	const char *picture, *icon, *name, *about; ///< On its card.
	const char *begin;                     ///< The first sentence of the strip. It names the button of the bar.
	const char *learned;                   ///< The last one.
	std::array<Vec2, 2> line{};            ///< Where the track, the road or the passing loop begins and ends.
	std::array<Vec2, 2> stops{};
	Vec2 shed{}, at{};                     ///< At: where the camera begins.
	double far = 900;
};
const Course &CourseOf(Lesson lesson);
NewWorld WorldFor(Lesson lesson);          ///< For GameLoop::New.
/** A switch of the company on which the signals of the lesson are still missing. */
struct Switches { size_t all = 0; std::optional<Vec2> bare; };
Switches SwitchesOf(const rv::World &world, uint8_t company);

} // namespace rvui
