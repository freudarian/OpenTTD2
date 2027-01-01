// Riverfold: the loading picture: where its parts stand, and the strip with a tip. Docs/opening.md.
#include "rvui/opening.h"
#include <algorithm>
#include <cmath>

namespace rvui {

std::vector<OpeningPiece> OpeningScene(double wide, double done, double seconds, bool dark)
{
	/* The landscape is 2580 x 1080, for a screen of 21 to 9. Others see its middle, and on a wider one it grows around the rail. */
	constexpr double WIDE = 2580, HIGH = 1080, RAIL = 742;
	const double grow = std::max(1.0, wide / WIDE);
	const double station = wide - std::max(40.0, wide * .045) - 340;
	const double from = -60, front = from + (station + 300 - from) * std::clamp(done, 0.0, 1.0); // The train begins outside the picture, and stops before the building.
	std::vector<OpeningPiece> all = {
		{dark ? "opening-night" : "opening-day", (wide - WIDE * grow) / 2, RAIL - RAIL * grow, WIDE * grow, HIGH * grow},
		{dark ? "opening-station-night" : "opening-station-day", station, RAIL - 220, 340, 240},
		{"", 0, RAIL, std::max(0.0, front - 20), 6}};
	/* Each cloud is born at the chimney, grows, rises, stays behind and fades. */
	constexpr int CLOUDS = 7;
	for (int i = 0; i < CLOUDS; i++) {
		const double age = std::fmod(seconds * .55 + double(i) / CLOUDS, 1), r = 9 + age * 26;
		all.push_back({"opening-smoke", front - 37 - age * 150 - r, RAIL - 90 - age * 62 - r, 2 * r, 2 * r, (1 - age) * (dark ? .35 : .8) * std::min(1.0, age * 6)});
	}
	all.push_back({"opening-train", front - 484, RAIL - 92, 484, 96});
	all.push_back({"opening-ship", std::fmod(wide * .1 + 230 + seconds * 9, wide + 230) - 230, RAIL + 104, 230, 106});
	all.push_back({"riverfold-logo", wide / 2 - 430, 28, 860, 860 * 1460. / 2400});
	return all;
}

const std::vector<OpeningTip> &OpeningTips()
{
	static const std::vector<OpeningTip> ALL = {
		{"Money", "Pay depends on how much you bring, how far, and how soon."},
		{"Curve", "Wide bends and gentle slopes keep a train fast."},
		{"Join", "A new part close to your station joins it. So people can change from a bus to a train."},
		{"Shared", "Vehicles of one line can share their orders. Then a change holds for all of them."},
		{"Timetable", "A timetable keeps the vehicles of a line apart."},
		{"Ruler", "The straight way between the two stations counts. A detour earns nothing more."},
		{"Transfer", "One vehicle can bring cargo to a station, and another one can take it on from there."},
		{"Up", "A mine or a farm that is served well makes more as the years go by."},
		{"Towns", "A town grows when vehicles stop there often. Stops in several parts of it help more."},
		{"Happy", "Each town has an opinion of you. Good service and new trees make it better."},
		{"Ship", "Ships are slow, but they carry a lot, and open water costs nothing."},
		{"Aircraft", "Aircraft are fast and dear, so they earn best on long ways."},
		{"Undo", "You can take back what you built within the last minute."},
		{"SeeThrough", "Trees and houses can become glass, so that you see what lies behind them."},
		{"Info", "Click on anything to open its window: a town, a station, a vehicle."},
		{"Save", "The game saves by itself. You can also save under a name of your own."},
	};
	return ALL;
}

Page OpeningCard(const OpeningTip &tip, const std::string &doing, const std::string &also, double done, const PageLook &look, Kit &kit)
{
	Page page;
	Pen pen(page, look, kit);
	constexpr double LEFT = 98, TEXT = 750;
	page.wide = LEFT + TEXT + 24; page.high = page.bottom = 116;
	pen.Skin(rv::art::Skin::Window, 0, 0, page.wide, page.high);
	pen.Icon(tip.icon, 22, 30, 56);
	std::vector<std::string> lines = pen.Wrap(pen.Say(tip.text), TEXT, 20, true);
	if (lines.size() > 2) { lines.resize(2); lines[1] = pen.Cut(lines[1] + " ...", TEXT, 20, true); }
	double y = lines.size() > 1 ? 28 : 40;
	for (const std::string &line : lines) { pen.Text(line, LEFT, y, 20, Ink::Ink, true); y += 26; }
	const double right = pen.Text(std::to_string(int(std::clamp(done, 0.0, 1.0) * 100)) + "%", page.wide - 24, 89, 20, Ink::Ink, true, 'r');
	pen.Text(pen.Cut(pen.Say(doing) + (also.empty() ? "" : "   " + pen.Say(also)), TEXT - right - 16, 15), LEFT, 89, 15, Ink::Soft);
	return page;
}

} // namespace rvui
