// Riverfold: one window follows the player.
#include "rvui/follow.h"
#include "garage.h"
#include "firm.h"
#include "toolkit.h"
#include "rvui/keys.h"
#include "rvui/tools.h"
#include <algorithm>
#include <iterator>

namespace rvui {

bool Stands(Window w)
{
	switch (w) {
		case Window::View: case Window::Photo: case Window::SeeThrough: case Window::Music: case Window::Chat: case Window::Advice:
		case Window::Help: case Window::Lessons: case Window::Page: case Window::Speeds: case Window::Inspect: return true;
		default: return IsTool(w) || (w >= Window::RailBar && w <= Window::LandBar);
	}
}
bool Partners(Window a, Window b)
{
	auto are = [&](Window x, Window y) { return (a == x && b == y) || (a == y && b == x); };
	return are(Window::Fleet, Window::Groups) || are(Window::Shed, Window::Shop);
}

int Heir(const std::vector<Opened> &open, Window wanted, int from, bool menu)
{
	auto takes = [&](size_t i) { return open[i].free && (menu || (!Stands(open[i].window) && !Stands(wanted) && !Partners(open[i].window, wanted))); };
	if (from >= 0 && size_t(from) < open.size() && takes(size_t(from))) return from;
	for (size_t i = open.size(); i-- > 0;) if (takes(i)) return int(i);
	return -1;
}

Window TopOf(Window w)
{
	using enum Window;
	switch (w) {
		case Vehicle: case Orders: case Times: case Groups: case Shed: case Shop: case Replace: case Models: return Fleet;
		case Town: case Building: case Districts: case District: case Industries: case Industry: case NewIndustry: case Chain: case Stations: case Station: case Waypoint: return Towns;
		case FaceMaker: case Books: case Graphs: case Subsidies: case League: case History: case Medals: return Company;
		case Settings: case Keys: case Languages: case Scores: case Credits: case Saves: case Story: case Rivals: case Creative: case Scenario: case GoalMaker: case PageMaker: case Scripts: case AddOns: case Tools: case Play: case HouseRules: return Game;
		default: return w;
	}
}

namespace {
struct Leaf { Window window; const char *icon, *name; };
}
std::vector<Button> PagesOf(const Ask &ask, const Sheet &sheet, bool menu, const rv::World *world)
{
	using W = Window;
	static const std::vector<Leaf> VEHICLE = {{W::Fleet, "List", "All vehicles"}, {W::Vehicle, "Info", "This vehicle"}, {W::Orders, "Orders", "Orders"}, {W::Times, "Timetable", "Timetable"}},
		PLACES = {{W::Towns, "Towns", "Towns"}, {W::Industries, "Industries", "Industries"}, {W::Stations, "Station", "Stations"}, {W::Waypoint, "Waypoint", "Waypoints"}},
		COMPANY = {{W::Company, "Headquarters", "Company"}, {W::Books, "Report", "Income and costs"}, {W::Graphs, "Graph", "Graphs"}, {W::Subsidies, "Subsidy", "Subsidies"}, {W::League, "League", "All companies"}, {W::History, "Story", "History book"}, {W::Medals, "Medal", "Achievements"}},
		GAME = {{W::Game, "Game", "Game"}, {W::Settings, "Settings", "Settings"}, {W::Keys, "Keyboard", "Keys"}, {W::Languages, "Language", "Language"}, {W::Scores, "Finish", "High scores"}, {W::Credits, "Credits", "Credits"}},
		MENU = {{W::Settings, "Settings", "Settings"}, {W::Languages, "Language", "Language"}, {W::Keys, "Keyboard", "Keys"}, {W::AddOns, "Addons", "Add-ons"}, {W::Scores, "Finish", "High scores"}, {W::Medals, "Medal", "Achievements"}, {W::Credits, "Credits", "Credits"}, {W::Help, "Help", "Help"}};
	if (sheet.gone) return {};
	/* One thing belongs to the list of its kind. */
	W home = ask.window;
	switch (ask.window) {
		case W::Town: case W::Building: case W::Districts: case W::District: home = W::Towns; break;
		case W::Industry: case W::NewIndustry: case W::Chain: home = W::Industries; break;
		case W::Station: home = W::Stations; break;
		case W::FaceMaker: home = W::Company; break;
		default: break;
	}
	const std::vector<Leaf> *leaves = nullptr;
	for (const std::vector<Leaf> *l : menu ? std::vector<const std::vector<Leaf> *>{&MENU} : std::vector<const std::vector<Leaf> *>{&VEHICLE, &PLACES, &COMPANY, &GAME})
		if (std::any_of(l->begin(), l->end(), [&](const Leaf &x) { return x.window == home; })) { leaves = l; break; }
	if (!leaves) return {};
	const bool vehicle = leaves == &VEHICLE, books = ask.window == W::Company || ask.window == W::Books || ask.window == W::Graphs || ask.window == W::History;
	/* The list of all vehicles has buttons of its own, and a rival keeps its orders to itself. */
	if (vehicle && (ask.window == W::Fleet || !ask.about || sheet.company != ask.company)) return {};
	const uint32_t rival = leaves == &COMPANY && books && ask.about < 256 && ask.about != ask.company ? ask.about : 0;
	/* Who only watches has no books, and after a bad end only the history is left. */
	const bool none = leaves == &COMPANY && !rival && world && !Firm(*world, ask.company), past = none && world->Money()->history.contains(ask.company);
	std::vector<Button> out;
	for (const Leaf &l : *leaves) {
		if (none && (l.window == W::Company || l.window == W::Books || (l.window == W::History && !past))) continue;
		if (rival && (l.window == W::Subsidies || l.window == W::Medals)) continue;
		Ask to = vehicle ? About(ask, l.window, Kind(ask.kind), l.window == W::Fleet ? 0 : ask.about) : Open(ask, l.window, l.window == W::League ? 0 : rival);
		const bool here = home == l.window;
		Button b = Press(9800 + int32_t(out.size()), l.icon, "", l.name, here && ask.window == l.window && ask.about == to.about ? Act() : Go(std::move(to)));
		b.pressed = here;
		for (int d = 0; d < int(Deed::COUNT) && !vehicle && !menu; d++) if (const auto opens = WindowOf(Deed(d), ask); opens && opens->window == l.window) { KeyOn(b, ask, Deed(d)); break; }
		out.push_back(std::move(b));
	}
	return out;
}

static bool Same(const Ask &a, const Ask &b) { return a.window == b.window && a.about == b.about && (a.kind == b.kind || !a.about); } // Trains or buses in the list of vehicles are only another page.
void Trail::Leave(Step now, const Ask &next)
{
	if (now.ask.window == Window::None || Same(now.ask, next)) return;
	if (!this->steps.empty() && Same(this->steps.back().ask, next)) { this->steps.pop_back(); return; }
	this->steps.push_back(std::move(now));
	if (this->steps.size() > MOST) this->steps.erase(this->steps.begin());
}
void Trail::Turn(const Ask &page) { if (!this->steps.empty() && Same(this->steps.back().ask, page)) this->steps.pop_back(); }
std::optional<Trail::Step> Trail::Back()
{
	if (this->steps.empty()) return {};
	Step last = std::move(this->steps.back());
	this->steps.pop_back();
	return last;
}

} // namespace rvui
