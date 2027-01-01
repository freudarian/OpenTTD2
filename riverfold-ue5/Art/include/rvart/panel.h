// Riverfold: the look of all windows: colours, sizes, and pictures of panels, buttons and graphs. Drawn by code, without assets: the game makes textures from them. See PANELS.md.
#pragma once
#include "shape.h"
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace rv::art {

/** All sizes are in units of the window: the height of the screen is 1080 units. At 3440 x 1440 one unit is 1.33 pixels. */
namespace ui {
	constexpr double GAP = 8;          ///< Between things that belong together. Everything else is a multiple.
	constexpr double PAD = 16;         ///< From the edge of a window or card to what is in it.
	constexpr double TITLE = 40;       ///< Height of the bar with the name.
	constexpr double ROW = 32;         ///< Of a table.
	constexpr double BUTTON = 34;      ///< Height of a button, and both sides of one with only an icon.
	constexpr double BIG = 46;         ///< The most important button of a window, and buttons on the bar.
	constexpr double TAB = 40;
	constexpr double SCROLL = 10;      ///< Width of the scroll bar.
	constexpr double ICON = 26;        ///< In a button or a row.
	/* Heights of text, from the top of a tall letter to the bottom of a deep one. */
	constexpr double SMALL = 13.5, TEXT = 16, HEAD = 19, NUMBER = 26, HUGE_ = 44;
}

enum class Mood : uint8_t { Day, Evening }; ///< Light paper, or dark panels for the night and for tired eyes.

/** The colours of text and lines. Linear, like all V3 here. */
struct Palette {
	V3 paper, card, line;    ///< A window, a card on it, thin lines.
	V3 ink, soft;            ///< Text, and text that matters less.
	V3 good, bad, gold;      ///< More, less, and what is special. Never without a sign, a word or a place that says the same.
	V3 edge;                 ///< Rim for icons (IconArt::edge).
};
const Palette &PaletteOf(Mood mood);
/** Light or dark text, whichever is easier to read on this ground. */
V3 InkOn(V3 ground);
/** How well two colours differ, from 1 to 21, as WCAG counts it. Text needs 4.5. */
double Contrast(V3 a, V3 b);
/** The 16 colours of rv::Company::colours, in their order: all differ, and none is too light or too dark for a title. */
V3 PaintOf(int number);
const char *NameOfPaint(int number);

enum class Skin : uint8_t {
	Window,                                                  ///< With its shadow.
	Title,                                                   ///< The bar at its top, in `accent`: the colour of the company that it is about.
	Card, Field,                                             ///< A lighter part, and a hollow one for text and pictures.
	Button, ButtonOver, ButtonDown, ButtonOn, ButtonOff,     ///< Over: below the mouse. On: chosen.
	Main, MainOver, MainDown,                                ///< The one thing that most players want here. In `accent`.
	Danger, DangerOver,                                      ///< Cannot be undone.
	Tab, TabOver, TabOn,                                     ///< Stand on a card.
	RowOver, RowOn,                                          ///< Of a table. Other rows have none, only a thin line between them.
	Track, Fill,                                             ///< How much of something, as a bar. Fill in `accent`.
	Rail, Thumb,                                             ///< Scroll bar.
	Tip,                                                     ///< Small dark note at the mouse.
	Sign, SignOver, SignDown,                                ///< A green station sign with a gold rim, as in the logo: the main menu. The same by day and in the evening. At least 52 units high.
	SignMain, SignMainOver,                                  ///< The one that most players want. Pressed it is SignDown.
	Cover, LeafLeft, LeafRight,                              ///< An open book: leather in `accent`, and its two pages, darker where they meet. Leaves are at least 130 units wide.
	Coin, Bronze, Silver, Gold,                              ///< Medals, MEDAL units wide and high. Coin: not earned yet.
	End
};
constexpr double MEDAL = 64;       ///< Units.
struct SkinArt {
	Skin skin = Skin::Window;
	double scale = 4.0 / 3;          ///< Pixels for one unit.
	Mood mood = Mood::Day;
	V3 accent = Rgb(0x2F6B5E);
};
/** A picture in nine parts. The four corners of `corner` pixels keep their size, the middle is stretched. It is drawn `out` pixels larger on each side than the thing itself, for the shadow. */
struct SkinPicture { int side = 0, corner = 0, out = 0; std::vector<uint8_t> pixels; }; ///< Square. RGBA, sRGB, alpha not multiplied.
SkinPicture DrawSkin(const SkinArt &skin);

/** Lines or bars for the graphs. The game writes the numbers and names beside it. */
struct GraphArt {
	struct Line { std::vector<double> values; V3 colour; };  ///< The oldest first. Not a number: nothing there yet.
	std::vector<Line> lines;         ///< At most 8. The end of each has its own sign (GraphSign), so that nobody needs the colours.
	bool bars = false;               ///< Side by side, such as income and costs.
	int width = 800, height = 400;   ///< Pixels.
	double scale = 4.0 / 3;
	Mood mood = Mood::Day;
	int chosen = -1;                 ///< This line is thick, the others are pale.
	int over = -1;                   ///< A thin upright line at this value: where the mouse is.
};
struct GraphPicture {
	std::vector<uint8_t> pixels;     ///< RGBA, clear where nothing is.
	struct Tick { double value; double y; }; std::vector<Tick> ticks; ///< For the numbers at the left. y in pixels from the top.
	double left = 0, step = 0;       ///< Value i stands at left + i * step.
};
GraphPicture DrawGraph(const GraphArt &graph);
/** The sign at the end of line `number`, for the list of names. Square. */
std::vector<uint8_t> DrawGraphSign(int number, V3 colour, int size);
/** Simple signs in the colour of the text, where an icon would be too much or too pale: arrows to step through choices, to sort and to scroll, and pause. Square. */
enum class Glyph : uint8_t { Left, Right, Up, Down, Pause, Dots, Play, End };
std::vector<uint8_t> DrawGlyph(Glyph glyph, V3 colour, int size);

} // namespace rv::art
