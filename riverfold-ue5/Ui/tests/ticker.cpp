// The line with small news: it runs evenly, nothing lies over something else, everybody can read it, and a click goes to the place.
#include "look.h"
#include "rvui/ticker.h"

namespace rvui {

static double Wide(const std::string &text) { return double(text.size()) * 9; }
static rv::Line Of(const std::string &text, NewsGroup group = NewsGroup::Towns, bool place = true) { rv::Line l; l.text = text; l.group = group; l.x = 1234000; l.y = -5000; l.has_place = place; return l; }

static void TestRuns()
{
	Ticker t;
	Taste taste;
	Check(t.Empty() && t.Wants(), "at first there is nothing");
	t.Add(Of("The first line of news."), taste); t.Add(Of("The second one, about 120 km/h.", NewsGroup::Accidents, false), taste);
	double last = 1e9, jump = 0, back = 0; int frames = 0, both = 0; bool apart = true, met = false, pictures = true;
	const std::set<std::string> icons = IconNames();
	while (!t.Empty() && frames < 5000) {
		const auto &all = t.Step(1 / 60.0, 900, 32, -1, Wide);
		frames++;
		if (all.empty()) continue;
		if (all.size() > 1) { both++; apart &= all[1].x >= all[0].x + all[0].wide + Ticker::GAP - 1e-6; }
		for (const auto &p : all) pictures &= icons.contains(p.icon);
		if (all[0].text.starts_with("The first")) { if (last < 1e8) { jump = std::max(jump, last - all[0].x); back = std::max(back, all[0].x - last); } else met = std::abs(all[0].x - 900) < 3; last = all[0].x; }
	}
	Check(met && jump < 2.5 && back <= 0, "it comes in at the right and runs evenly", jump);
	Check(both > 100 && apart && pictures, "two behind each other, never over each other", both);
	Check(frames > 60 * 9 && frames < 60 * 25, "each stays long enough to read, and then it is empty", frames / 60.0);
	/* A long picture: nothing is skipped. */
	t.Add(Of("Again."), taste);
	t.Step(0.01, 900, 32, -1, Wide);
	Check(t.Step(30, 900, 32, -1, Wide)[0].x > 850, "after half a minute without pictures it goes on where it was");
}

static void TestMouse()
{
	Ticker t;
	Taste taste;
	Ask ask; ask.company = 3; ask.player = 2;
	t.Add(Of("A new town."), taste); t.Add(Of("Money.", NewsGroup::Money, false), taste);
	for (int i = 0; i < 240; i++) t.Step(1 / 60.0, 900, 32, -1, Wide);
	const auto a = t.Step(1 / 60.0, 900, 32, 600, Wide);
	const auto b = t.Step(1 / 60.0, 900, 32, 600, Wide);
	Check(a.size() == 2 && a[0].x == b[0].x, "under the mouse it stands still");
	const auto town = t.Click(b[0].x + 20, ask), money = t.Click(b[1].x + 20, ask), none = t.Click(b[0].x + b[0].wide + 10, ask);
	Check(town && town->look && town->look->p.x == 1234 && town->look->p.y == -5, "a click goes to the place");
	Check(money && money->go && money->go->window == Window::News && money->go->company == 3 && money->go->player == 2, "without a place it opens the list of all news");
	Check(!none, "between them nothing happens");
	Check(t.Step(1 / 60.0, 900, 32, b[0].x + 5, Wide)[0].over, "and one sees which one the mouse is on");
}

static void TestSigns()
{
	Ticker t;
	Taste taste;
	t.Signs(false, true, true, nullptr, 0.1);
	Check(t.Empty(), "behind the menu nobody has to know that it stands still");
	t.Signs(true, true, false, nullptr, 0.016);
	t.Signs(false, true, false, nullptr, 0.016);
	t.Add(Of("Some news that runs up to the signs, and then goes under them."), taste);
	bool clear = true; double least = 1e9;
	const auto &signs = t.Step(0.016, 700, 32, -1, Wide);
	Check(signs.size() >= 2 && signs[0].sign && signs[0].text == "Paused" && signs[1].text == "Saving" && signs[0].x + signs[0].wide < signs[1].x, "paused and saving stand in front");
	for (int i = 0; i < 50; i++) t.Signs(false, false, false, nullptr, 0.016);
	Check(t.Step(0.016, 700, 32, -1, Wide)[0].text == "Saving", "a quick save can still be seen");
	for (int i = 0; i < 50; i++) t.Signs(false, true, false, nullptr, 0.016);
	for (int i = 0; i < 1500 && !t.Empty(); i++) {
		const auto &all = t.Step(1 / 60.0, 700, 32, -1, Wide);
		clear &= !all.empty() && all[0].text == "Paused";
		if (all.size() > 1) { least = std::min(least, all[1].x + all[1].wide - all[0].x - all[0].wide); if (const auto act = t.Click(all[0].x + 5, {})) clear = false; }
	}
	Check(clear && least > 0 && least < 20, "the news ends at the signs", least);
	t.Clear();
	Check(t.Empty(), "another world begins with an empty line");
}

static void TestStands()
{
	Ticker t;
	Taste taste;
	t.runs = false;
	t.Add(Of("One."), taste); t.Add(Of("Two."), taste);
	std::map<std::string, int> seen; double clear = 0; bool one = true, place = true;
	for (int i = 0; i < 60 * 40 && !t.Empty(); i++) { const auto &all = t.Step(1 / 60.0, 900, 32, -1, Wide); one &= all.size() <= 1; if (!all.empty()) { seen[all[0].text]++; clear = std::max(clear, all[0].shown); place &= all[0].x == 8; } }
	Check(one && place && seen["One."] > 400 && seen["Two."] > 400 && clear == 1 && t.Empty(), "who wants no movement sees one after the other", seen["One."] / 60.0);
	t.Add(Of("Three."), taste);
	for (int i = 0; i < 60 * 60; i++) t.Step(1 / 60.0, 900, 32, 100, Wide);
	Check(!t.Empty() && t.Step(0.01, 900, 32, 100, Wide)[0].shown > 0.9, "and it waits under the mouse");
}

/** Much news, other sizes of the screen, other choices in between: always sound. */
static void TestWild()
{
	Ticker t;
	Taste taste;
	taste.style.units = Style::Units::Imperial;
	uint32_t seed = 4;
	auto random = [&](size_t n) { seed = seed * 1664525 + 1013904223; return size_t(seed >> 8) % n; };
	double wide = 900;
	bool good = true;
	int most = 0;
	for (int i = 0; i < 100000; i++) {
		if (!random(40)) t.Add(Of(std::string(1 + random(120), 'a') + " 100 km/h", NewsGroup(random(size_t(NewsGroup::COUNT))), random(2)), taste);
		if (!random(900)) wide = 300 + double(random(3000));
		if (!random(2000)) t.runs = !t.runs;
		t.Signs(!random(300), i % 5000 < 1000, i % 20000 > 18000, nullptr, 0.016);
		const auto &all = t.Step(0.016, wide, 32, random(3) ? -1 : double(random(size_t(wide))), Wide);
		most = std::max(most, int(all.size()));
		double end = -1e9;
		for (const auto &p : all) { good &= p.wide > 0 && p.shown >= 0 && p.shown <= 1 && p.x <= wide + 1e-6 && (p.sign || p.text.ends_with("62 mph")); if (!p.sign) { good &= p.x >= end; end = p.x + p.wide; } }
		t.Click(double(random(4000)), {});
	}
	Check(good, "100,000 pictures with much news", most);
	t.Clear();
	for (int i = 0; i < 30; i++) t.Add(Of(std::to_string(i)), taste);
	Check(!t.Wants(), "what is too much goes only into the list");
}

/** The news of a real world, in the way of the game. */
static void TestWorld()
{
	auto w = Busy(3);
	NewsDesk desk(2, "Riverton", 5);
	desk.Read(*w->Money());
	Ticker t;
	Taste taste;
	const Parallel threads = Threads;
	int lines = 0, frames = 0;
	double now = 0;
	for (int k = 0; k < World::MONTH * 12; k++) {
		w->Step(&threads); w->changed.clear();
		if (k % 20) continue;
		desk.Read(*w->Money());
		for (int f = 0; f < 60; f++, frames++) {
			now += 1 / 60.0;
			while (t.Wants()) { const auto line = desk.NextLine(now); if (!line) break; lines++; t.Add(*line, taste); }
			t.Step(1 / 60.0, 900, 32, -1, Wide);
		}
	}
	Check(lines > 4, "a year of news", lines); // How much happens depends on the world.
}

} // namespace rvui

int main()
{
	std::setvbuf(stdout, nullptr, _IONBF, 0); // Not _IOLBF: with size 0 Windows ends the program.
	rvui::TestRuns(); rvui::TestMouse(); rvui::TestSigns(); rvui::TestStands(); rvui::TestWild(); rvui::TestWorld();
	std::printf("%d failed\n", failures);
	return failures != 0;
}
