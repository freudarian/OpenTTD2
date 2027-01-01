// Riverfold: the loading picture: where its parts stand, and the strip with a tip. And the main menu. Docs/opening.md.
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

Page StartPage(const StartMenu &menu, const PageLook &look, Kit &kit)
{
	using rv::art::Skin;
	constexpr double WIDE = 500, BETWEEN = 17, HALF = (WIDE - BETWEEN) / 2, BUTTON = 46;
	constexpr int32_t CREAM = 0xFFF3D6, DEEP = 0x0C2621;
	struct Plate { Start start; const char *icon, *text; }; // Without an icon: the triangle that starts a song.
	Page page;
	Pen pen(page, look, kit);
	page.wide = WIDE;
	auto listen = [&](Start start, double x, double y, double w, double h) {
		Hit &hit = pen.Listen(Hit::What::Give, x, y, w, h);
		hit.give = int32_t(start);
		return pen.Hovers();
	};
	double y = 0;
	auto sign = [&](const Plate &p, double x, double w, double h, double size, bool main = false, const std::string &below = "") {
		const bool over = listen(p.start, x, y, w, h), down = over && look.down;
		pen.Skin(down ? Skin::SignDown : main ? (over ? Skin::SignMainOver : Skin::SignMain) : over ? Skin::SignOver : Skin::Sign, x, y, w, h);
		const double icon = h > 54 ? 34 : 30, room = w - 30 - icon - 9, middle = y + h / 2 + (down ? 2 : 0);
		/* A long word of another language gets smaller letters. */
		std::string text = pen.Say(p.text);
		while (size > 12 && pen.Wide(text, size, SIGNS) > room) size -= .5;
		text = pen.Cut(text, room, size, SIGNS);
		const std::string second = pen.Cut(below, room, 15);
		const double wide = std::max(pen.Wide(text, size, SIGNS), second.empty() ? 0 : pen.Wide(second, 15)), from = x + (w - wide - icon - 9) / 2, line = middle - (second.empty() ? 1 : 11);
		const int32_t both[] = {DEEP, CREAM};
		if (*p.icon) pen.Icon(p.icon, from, middle - icon / 2, icon);
		else for (const int32_t rgb : both) { pen.Glyph(rv::art::Glyph::Play, from, middle - icon / 2 + (rgb == DEEP ? 1.5 : 0), icon, Ink::Exact); page.items.back().rgb = rgb; }
		auto write = [&](const std::string &words, double at, double high, int head) {
			for (const int32_t rgb : both) { pen.Text(words, from + icon + 9, at + (rgb == DEEP ? 1.5 : 0), high, Ink::Exact, head); page.items.back().rgb = rgb; }
		};
		write(text, line, size, SIGNS);
		if (!second.empty()) write(second, middle + 17, 15, 0);
	};
	auto pair = [&](const Plate &a, const Plate &b) { sign(a, 0, HALF, 52, 17); sign(b, HALF + BETWEEN, HALF, 52, 17); y += 52 + BETWEEN; };

	/* The large one is what most players want now. */
	const Plate fresh{Start::New, "Map", "New game"};
	if (menu.can_go_back) sign({Start::Back, "", "Back to the game"}, 0, WIDE, 78, 27, true);
	else if (menu.can_continue) sign({Start::Continue, "", menu.company.empty() && menu.date.empty() ? "Play" : "Continue"}, 0, WIDE, 78, 29, true, menu.company + (menu.company.empty() || menu.date.empty() ? "" : ", ") + menu.date);
	else sign(fresh, 0, WIDE, 78, 29, true);
	y += 78 + BETWEEN;
	if (menu.can_go_back || menu.can_continue) { sign(fresh, 0, WIDE, 56, 23); y += 56 + BETWEEN; }
	pair({Start::Saves, "Load", "Saved games"}, {Start::Together, "Players", "Play together"});
	pair({Start::Tales, "Goals", "Scenarios"}, {Start::Lessons, "Story", "Lessons"});
	if (menu.guest) pair({Start::Leave, "Back", "Leave this game"}, {Start::SaveAndQuit, "Close", "Quit"});
	else if (menu.can_go_back) pair({Start::SaveAndQuit, "Save", "Save and quit"}, {Start::Quit, "Close", "Quit without saving"});

	/* What is needed less often: only a picture, and its words when the mouse is there. */
	std::vector<Plate> small = {{Start::Scores, "League", "High scores"}, {Start::Medals, "Medal", "Achievements"}, {Start::Finds, "Addons", "Find more"}, {Start::Choices, "Settings", "Sound, music and choices"}, {Start::Languages, "Language", "Language"}, {Start::Help, "Help", "Help"}, {Start::Credits, "Credits", "Credits"}};
	if (!menu.guest && !menu.can_go_back) small.push_back({Start::SaveAndQuit, "Close", "Quit"});
	const double wide = double(small.size()) * (BUTTON + rv::art::ui::GAP) - rv::art::ui::GAP + 24, left = (WIDE - wide) / 2;
	page.high = page.bottom = std::max(look.tall, y + 30 + 62);
	y = page.high - 62;
	pen.Listen(Hit::What::Window, left, y, wide, 62);
	pen.Skin(Skin::Window, left, y, wide, 62);
	double x = left + 12;
	for (const Plate &p : small) {
		const bool over = listen(p.start, x, y + 9, BUTTON, 44), open = std::find(menu.open.begin(), menu.open.end(), p.start) != menu.open.end();
		pen.Skin(open ? Skin::ButtonOn : over && look.down ? Skin::ButtonDown : over ? Skin::ButtonOver : Skin::Button, x, y + 9, BUTTON, 44);
		pen.Icon(p.icon, x + 8, y + 16, 30);
		if (over) {
			const std::string words = pen.Say(p.text);
			const double w = pen.Wide(words, 17, 1) + 28, middle = std::clamp(x + BUTTON / 2, w / 2, std::max(w / 2, WIDE - w / 2));
			pen.layer = 1;
			pen.Skin(Skin::Tip, middle - w / 2, y - 42, w, 34);
			pen.Text(words, middle, y - 25, 17, Ink::OnTip, 1, 'm');
			pen.layer = 0;
		}
		x += BUTTON + rv::art::ui::GAP;
	}
	return page;
}

Page TermsPage(bool asks, const PageLook &look, Kit &kit)
{
	using rv::art::Skin;
	constexpr double WIDE = 660, EDGE = 28, TEXT = EDGE + 26, LINE = 21, BUTTON = 180;
	static const char *const terms[] = {
		"You may install and play Riverfold. It stays the property of its maker.",
		"Riverfold comes as it is, without a promise that it always works. As far as the law allows, its maker is not liable for damage.",
		"Riverfold contains Unreal Engine and Epic Online Services of Epic Games. For these, Epic Games, its partners and the maker of Riverfold give no warranties, conditions or promises of any kind, and accept no liability.",
		"Only if you say yes to Epic's relay, Epic sees your internet address and with whom you play.",
		"Rights that the law of your country gives you stay yours."};
	Page page;
	Pen pen(page, look, kit);
	page.wide = WIDE;
	pen.Skin(Skin::Window, 0, 0, WIDE, 0); // As high as the text, below.
	pen.Text(pen.Say("Before you play"), EDGE, 36, 24, Ink::Ink, SIGNS);
	double y = 74;
	for (int i = 0; i < int(std::size(terms)); i++, y += 8) {
		pen.Text(std::to_string(i + 1) + ".", EDGE, y, 16, Ink::Ink, 1);
		for (const std::string &line : pen.Wrap(pen.Say(terms[i]), WIDE - TEXT - EDGE, 16)) { pen.Text(line, TEXT, y, 16); y += LINE; }
	}
	auto button = [&](Start start, const char *text, double x, bool main) {
		Hit &hit = pen.Listen(Hit::What::Give, x, y, BUTTON, 42);
		hit.give = int32_t(start);
		const bool over = pen.Hovers();
		pen.Skin(main ? Skin::ButtonOn : over && look.down ? Skin::ButtonDown : over ? Skin::ButtonOver : Skin::Button, x, y, BUTTON, 42);
		pen.Text(pen.Cut(pen.Say(text), BUTTON - 16, 17, 1), x + BUTTON / 2, y + 21, 17, main ? Ink::OnAmber : Ink::Ink, 1, 'm');
	};
	if (asks) { button(Start::SaveAndQuit, "Quit", WIDE - EDGE - 2 * BUTTON - 12, false); button(Start::Agree, "I agree", WIDE - EDGE - BUTTON, true); }
	else button(Start::Terms, "Close", WIDE - EDGE - BUTTON, false);
	page.high = page.bottom = y + 42 + 22;
	page.items.front().h = page.high;
	return page;
}

} // namespace rvui
