// Riverfold: can a player get to every window with buttons that are always in sight? Begins with the bars of the game and presses everything.
#include "look.h"
#include "../src/garage.h"
#include "rvui/bars.h"
#include "rvui/game.h"
#include "rvui/keys.h"
#include "rvui/opening.h"
#include "rvui/vehicles.h"
#include <deque>

namespace rvui {

/** What the game itself has a button for: RvPlayer.cpp (DrawBar), RvWindows.cpp (DrawMenu), RvEyes.cpp (DrawCamera). Change it there first, then here. */
static std::vector<Window> InSight()
{
	using enum Window;
	std::vector<Window> out = {Map, Fleet, Towns, Company, News, Here, Game, Help, Photo, SeeThrough, Music};
	for (const BarLook &b : Bars()) out.push_back(b.bar);
	return out;
}
/** These open by themselves, or come from another part of the program than Make. */
static bool Elsewhere(Window w)
{
	using enum Window;
	switch (w) {
		case Players: case Chat: case HouseRules: return true; // Together::Make.
		case Final: case Advice: return true;                  // They come when it is time.
		case Reports: case Scores: case Finds: case NewGame: case Languages: case Credits: return true;    // From the shelf or the web. Scores: after a bad end by itself.
		case Inspect: case Speeds: return true;                // For makers, after a switch in the settings.
		default: return false;
	}
}

struct Path { std::string text; int presses = 0; };
static std::map<Window, Path> Reach(const World &w, const std::vector<Ask> &begin)
{
	std::map<Window, Path> out;
	std::set<std::string> seen;
	std::map<Window, int> often;
	struct Next { Ask ask; Path way; };
	std::deque<Next> todo;
	auto add = [&](const Ask &a, const Path &way) {
		out.try_emplace(a.window, way);
		std::string key = std::to_string(int(a.window)) + "," + std::to_string(a.kind) + "," + std::to_string(a.tab) + "," + std::to_string(a.other) + (a.about ? ",one" : ",all"); // One of its kind is like the others.
		for (const int32_t f : a.filter) key += "," + std::to_string(f);
		if (!seen.insert(key).second || ++often[a.window] > 60) return;
		todo.push_back({a, way});
	};
	for (const Ask &a : begin) add(a, {"", 1});
	while (!todo.empty()) {
		const Next n = todo.front();
		todo.pop_front();
		const Sheet s = Make(w, n.ask);
		if (s.gone) continue;
		auto act = [&](const Act &a, const std::string &by) {
			if (a.start_at == Start::Saves) { Ask to = n.ask; to.window = Window::Saves; to.about = 0; add(to, {s.title + ": " + by, n.way.presses + 1}); }
			 if (a.go) add(*a.go, {n.way.text + (n.way.text.empty() ? "" : " > ") + s.title + ": " + by, n.way.presses + 1}); };
		auto press = [&](const Button &b) {
			if (!b.enabled) return;
			const std::string name = b.text.empty() ? std::string(b.icon) : b.text;
			if (!b.then) { act(b.act, name); return; }
			Given g;
			g.number = b.input.number; g.text = "Name"; g.area = {{0, 0}, {200, 0}, {200, 200}};
			if (b.input.need == Need::Pick) { for (const Option &o : b.input.options) if (o.enabled) { g.number = o.value; act(b.then(g), name); } }
			else if (b.input.need != Need::File && b.input.need != Need::Vehicle && b.input.need != Need::Station) act(b.then(g), name);
		};
		for (const Button &b : s.pages) act(b.act, "page " + b.tip);
		for (const Part &p : s.parts) {
			for (const Button &b : p.buttons) press(b);
			int rows = 0;
			for (const Row &r : p.rows) {
				if (++rows > 12) break;
				if (r.act) act(*r.act, "a row");
				for (const Button &b : r.buttons) press(b);
				for (const Cell &c : r.cells) if (c.act) act(*c.act, "a cell");
			}
		}
	}
	return out;
}

static void TestReach()
{
	const auto w = Busy(3);
	static const auto taste = std::make_shared<const Taste>();
	/* As the company with the most: only that one has vehicles and depots to click on. */
	uint8_t me = 1;
	size_t most = 0;
	for (int c = 1; c <= 15; c++) {
		size_t n = 0;
		Each(*w, Kind::All, uint8_t(c), [&](Kind, const Unit &) { n++; });
		if (n > most) { most = n; me = uint8_t(c); }
	}
	Check(most > 0, "somebody has vehicles", double(most));
	std::vector<Ask> begin;
	for (const Window x : InSight()) { Ask a; a.window = x; a.company = me; a.taste = taste; begin.push_back(a); }
	const std::map<Window, Path> way = Reach(*w, begin);
	int far = 0;
	for (const auto &[x, how] : way) { std::printf("%4d  %d  %s\n", int(x), how.presses, how.text.c_str()); far = std::max(far, how.presses); }
	std::string missing;
	for (int n = 1; n < 400; n++) {
		Ask a;
		a.window = Window(n); a.company = me; a.taste = taste;
		if (Elsewhere(a.window) || way.contains(a.window)) continue;
		bool any = false; // Is there such a window at all?
		for (uint32_t about : {0u, 1u, 2u}) for (uint8_t kind : {0, 1, 2, 3}) { a.about = about; a.kind = kind; any = any || !Make(*w, a).gone; }
		if (any) missing += " " + std::to_string(n);
	}
	Check(missing.empty(), "every window can be reached with buttons, not:" + missing, double(way.size()));
	Check(far <= 5, "with so many clicks at most", far);
	/* Who only watches, and whose company is gone: the button at the top opens all companies, and no page leads to nothing. */
	for (const uint8_t nobody : {uint8_t(0), uint8_t(99)}) {
		Ask a;
		a.window = Window::League; a.company = nobody; a.taste = taste;
		std::set<Window> pages;
		bool there = true;
		const Sheet league = Make(*w, a);
		for (const Button &b : league.pages) if (b.act.go) { pages.insert(b.act.go->window); there &= !Make(*w, *b.act.go).gone; }
		Check(!league.gone && there && pages.contains(Window::Graphs) && pages.contains(Window::Subsidies) && !pages.contains(Window::Company), "without a company the graphs and subsidies are one page away", double(pages.size()));
	}
	/* A key is a shorter way, never the only one. */
	std::string only;
	Ask from; from.taste = taste;
	for (int d = 0; d < int(Deed::COUNT); d++) if (const std::optional<Ask> a = WindowOf(Deed(d), from)) if (!way.contains(a->window) && !Elsewhere(a->window)) only += std::string(" ") + SpecOf(Deed(d)).word;
	Check(only.empty(), "no window has only a key:" + only);
}

} // namespace rvui

int main() { setvbuf(stdout, nullptr, _IONBF, 0); rvui::TestReach(); std::printf("%d failed\n", failures); return failures != 0; }
