# Lessons

Six short lessons, each about one thing that the player does alone: the first bus line, the first freight (a truck), the first railway, signals, the first ship and the first aircraft. Code: `Ui/include/rvui/lessons.h`, `Ui/src/lessons.cpp` (worlds and window 351), and `Ui/src/first.cpp` (what the strip says). The strip itself is that of [first-minutes.md](first-minutes.md).

## How a player gets there

- "Lessons" in the main menu: a card with a picture for each. One that was finished has a tick (`Taste::lessons`, kept with the other choices in `likes.h`).
- "Lesson" on the page of the help about the same thing. In a game it asks first; that game is saved by itself, as always when another world comes.

## What happens

- Each lesson is a world of its own: The River Bend in 1960, without rivals, breakdowns and disasters, and with money without an end (`WorldFor`). It is an ordinary game: whoever likes it goes on playing and saves it. Once saved and loaded again it is no lesson any more.
- The camera begins at the right place (`Course::at`). The strip says one sentence, and a gold light stands on the button or on the land. Its pin moves the camera to a light that is far away. After the last sentence an arrow opens the list of lessons.
- The strip looks at the world, never at clicks. So another order, another place or undo is no problem. The places of the light are advice: a stop elsewhere counts too.
- The lessons about a bus, a truck and a railway end with the first money. Those about ships and aircraft end when the first one is on its way, because its money comes after a year or two.
- **Signals** begins with a track, two stations and two trains that are there already (`TwoTrains` in lessons.cpp). Without signals the second one never leaves the depot. The player builds a passing loop and puts the signals around both switches with "Around a junction". `SwitchesOf` says which switch still needs them. Both trains have to bring grain to the mill: then they have passed each other.

## A new lesson

A value in `Lesson` (sheet.h) before `COUNT`, a line in `CourseOf`, its steps in `StepOf`, the page of the help in `LessonOn`, and its name in `LESSONS` of `Ui/tests/trial.cpp`. Find its places with the clicks of a `Trial` in The River Bend.

**When the land of The River Bend changes, the places have to be found again.** The tests say so.

## Tests

`ui_trial_learn_*`: a player who does only what the strip says, and clicks exactly on the light, finishes each lesson. `ui_evening_begin`: both windows, starting from the menu and from a game.
