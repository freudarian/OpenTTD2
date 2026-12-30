// Riverfold: the buttons of the bars on the screen: each group of tools has its own small landscape. Runs in the game.
#pragma once
#include "rvart/panel.h"

namespace rv::art {

enum class Scene : uint8_t {
	Land,     ///< Hills: raise, lower, smooth, plant.
	Ways,     ///< A path through fields: roads, tracks, bridges.
	Town,     ///< Roofs: stations, depots, towns, companies.
	Rails,    ///< A track: signals, trains, all vehicles.
	Earth,    ///< Bare soil: remove, undo.
	Water,    ///< Waves: canals, docks, ships.
	Air,      ///< High above the clouds: airports, aircraft.
	Desk,     ///< Calm paper, for windows with words and numbers, and for settings.
	Time,     ///< Evening sky: pause, play, speed.
	Streets,  ///< Tall houses, a street and a wire: trams.
	End
};
enum class Press : uint8_t { Normal, Over, Down, On, Off, End }; ///< On: chosen. Off: not possible now.

struct BarArt {
	Scene scene = Scene::Land;
	Press press = Press::Normal;
	double scale = 4.0 / 3;     ///< Pixels for one unit. The button is 62 units wide and 64 high at `size` 1.
	double size = 1;            ///< .62 for the small ones at the top (38 x 40). Edges stay as thick.
	Mood mood = Mood::Day;
	V3 accent = Rgb(0x2F6B5E);  ///< The company's: the rim of the chosen one.
};
/** Pixels of the whole picture and where things are in it. Give each button the picture for its own state, always at the same place. */
struct BarPicture {
	int width = 0, height = 0;
	std::vector<uint8_t> pixels;                  ///< RGBA, sRGB, alpha not multiplied.
	double x = 0, y = 0, wide = 0, high = 0;      ///< The button at rest: put this on its place. Clicks count here, in every state.
	double icon_x = 0, icon_y = 0, icon = 0;      ///< Upper left corner and size of the icon, in whole pixels.
	double key_x = 0, key_y = 0;                  ///< Upper left corner of the number of its key, 10.5 units high in `ink`.
};
BarPicture DrawBarButton(const BarArt &button);
/** The ledge on which the buttons stand, `length` units long. Its top belongs 47 units below the top of the buttons, and it reaches 11 units past the first and the last. */
struct LedgePicture { int width = 0, height = 0, out = 0; std::vector<uint8_t> pixels; }; ///< `out` pixels of shadow on each side.
LedgePicture DrawBarLedge(double length, double scale, Mood mood);

} // namespace rv::art
