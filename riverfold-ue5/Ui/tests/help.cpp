// The help: every page is short, has a picture that exists, and says what the rules of this world say. Every "Show me" finds its button.
#include "look.h"
#include "rvui/bars.h"
#include "rvui/company.h"
#include "rvui/game.h"
#include "rvui/help.h"
#include "rvui/keys.h"
#include "rvui/lessons.h"
#include "rvui/opening.h"
#include "rvui/vehicles.h"
#include "rv/airfield.h"
#include "rv/traffic.h"

namespace rvui {

static Ask Me() { Ask a; a.taste = std::make_shared<const Taste>(); return a; }
static std::string Name(Topic t) { return "help-" + std::to_string(int(t)); }
template <class F> static void AllButtons(const Sheet &s, F &&f) { for (const Part &p : s.parts) for (const Button &b : p.buttons) f(b); }
static std::string TextIn(const Sheet &s, const std::string &what) { for (const Part &p : s.parts) for (const Row &r : p.rows) if (r.cells.size() == 2 && r.cells[0].text == what) return r.cells[1].text; return ""; }

static void TestPages(const World &w)
{
	std::ifstream in(CHOICES);
	std::stringstream all;
	all << in.rdbuf();
	const std::string choices = all.str();
	std::map<std::string, int> wrong;
	std::set<uint32_t> led;                // Pages that another page leads to.
	std::set<std::string> pictures;
	for (const World *world : {&w, static_cast<const World *>(nullptr)}) for (int i = 0; i < int(Topic::COUNT); i++) {
		const Ask ask = HelpOn(Me(), Topic(i));
		const Sheet s = MakeHelp(world, ask);
		const std::string where = s.title + (world ? "" : " (main menu)") + ": ";
		if (const std::string bad = Wrong(s, ask); !bad.empty()) wrong[where + bad]++;
		Keep(s, Name(Topic(i)) + (world ? "" : "-menu"));
		for (const Part &p : s.parts) if (*p.picture) pictures.insert(p.picture);
		AllButtons(s, [&](const Button &b) {
			if (*b.picture) pictures.insert(b.picture);
			if (i && b.act.go && b.act.go->window == Window::Help) led.insert(b.act.go->about);
			if (!world && (b.act.show || (b.act.go && b.act.go->window != Window::Help && b.act.go->window != Window::Lessons && b.act.go->window != Window::Keys))) wrong[where + "a button that the main menu does not have: " + b.text]++;
		});
		if (!i) continue;
		if (!s.back || s.back->about) wrong[where + "no way back"]++;
		const auto &lines = s.parts[0].rows;
		if (lines.size() < 4 || lines.size() > 7) wrong[where + std::to_string(lines.size()) + " sentences"]++;
		for (const Row &r : lines) {
			const std::string &t = r.cells[0].text;
			if (t.size() > 125) wrong[where + "too long: " + t]++;
			if (t.find_first_of("0123456789$") != std::string::npos) wrong[where + "a number in a sentence: " + t]++;
			if (!*r.cells[0].icon) wrong[where + "no icon: " + t]++;
		}
	}
	for (int i = 1; i < int(Topic::COUNT); i++) if (!led.contains(uint32_t(i))) wrong["no page leads to " + MakeHelp(&w, HelpOn(Me(), Topic(i))).title]++;
	for (const std::string &p : pictures) if (!std::regex_search(choices, std::regex("X\\(" + p + "\\)"))) wrong["no picture " + p]++;
	if (pictures.size() != size_t(Topic::COUNT) - 1) wrong["two pages with one picture"]++;
	for (auto &[m, n] : wrong) std::printf("     %s\n", m.c_str());
	Check(wrong.empty(), "pages are well-formed, with so many pictures", double(pictures.size()));
}

/** The loading picture: each tip is a sentence of these pages, the strip has room for it, and the train arrives. */
static void TestOpening()
{
	std::set<std::string> sentences;
	for (int i = 1; i < int(Topic::COUNT); i++) { const Sheet s = MakeHelp(nullptr, HelpOn(Me(), Topic(i))); for (const Row &r : s.parts[0].rows) sentences.insert(r.cells[0].text); }
	int lost = 0;
	for (const OpeningTip &t : OpeningTips()) if (!sentences.contains(t.text)) { std::printf("     no help page says: %s\n", t.text); lost++; }
	Check(!lost, "every tip of the loading picture is a sentence of the help", double(OpeningTips().size()));
	double before = -1e9;
	bool right = true;
	for (const double wide : {1440., 1662., 1920., 2580., 3840.}) for (const double done : {0., .5, 1.}) {
		double train = 0, station = 0;
		for (const OpeningPiece &p : OpeningScene(wide, done, 7, false)) {
			if (std::string(p.picture) == "opening-day") right &= p.x <= 0 && p.x + p.w >= wide && p.y <= 0 && p.y + p.h >= 1080;
			if (std::string(p.picture) == "opening-station-day") station = p.x;
			if (std::string(p.picture) == "opening-train") train = p.x + p.w;
		}
		right &= done ? train > before : train <= 0;
		if (done == 1) right &= train > station + 150 && train < station + 340 && station + 340 < wide;
		before = train;
	}
	Check(right, "on every screen the picture is full, and the train comes from outside and stops in its station", 1);
}

/** Presses each "Show me", as the game does: first the light is on the bar, then on one button of it. */
static void TestShow(const World &w)
{
	int shown = 0;
	std::string bad;
	for (int i = 1; i < int(Topic::COUNT); i++) AllButtons(Make(w, HelpOn(Me(), Topic(i))), [&](const Button &b) {
		if (!b.act.show) return;
		const Act::Show show = *b.act.show;
		if (!b.enabled) { bad += " not now: " + b.text; return; }
		if (const NextStep s = Pointer(show, Window::None); s.bar != show.bar || s.press || s.text.empty()) bad += " the bar of " + b.text;
		Bench bench;
		bench.Open(w, Me(), show.bar);
		const NextStep s = Pointer(show, bench.bar.window);
		int hits = 0;
		AllButtons(Make(w, bench.bar), [&](const Button &one) { if (s.press && s.press(one.act)) { hits++; if (one.text != b.text && !one.text.empty()) bad += " " + b.text + " lights " + one.text; } });
		if (hits != 1) bad += " " + std::to_string(hits) + " buttons for " + b.text + " of page " + std::to_string(i);
		shown++;
	});
	Check(bad.empty() && shown > 25, "each Show me finds its button." + bad, shown);
	/* What opens a window opens one. */
	std::string gone;
	for (int i = 1; i < int(Topic::COUNT); i++) AllButtons(Make(w, HelpOn(Me(), Topic(i))), [&](const Button &b) {
		if (b.act.go && b.act.go->window == Window::Lessons) { if (CourseOf(Lesson(b.act.go->about)).name == std::string()) gone += " " + b.text; } // The GameLoop makes that window: see ui_evening_begin.
		else if (b.act.go && Make(w, *b.act.go).gone) gone += " " + b.text;
	});
	Check(gone.empty(), "every other button opens something." + gone);
}

static void TestFacts(World &w)
{
	auto page = [&](Topic t) { return Make(w, HelpOn(Me(), t)); };
	const std::string stop = TextIn(page(Topic::Bus), "A stop, on one side of the street"), month = TextIn(page(Topic::Stations), "Each part, every month");
	const int32_t builds = w.Money()->settings[Setting::BuildingCosts], runs = w.Money()->settings[Setting::RunningCosts];
	const Parallel threads = Threads;
	auto set = [&](Setting s, int32_t v) { return w.Do(Command{0, EconomyCommand{ChangeSetting{s, v}}, 1}, threads).ok; };
	const bool set_both = set(Setting::BuildingCosts, builds == 150 ? 120 : 150) && set(Setting::RunningCosts, runs == 150 ? 120 : 150);
	const std::string dear = TextIn(page(Topic::Bus), "A stop, on one side of the street"), dear_month = TextIn(page(Topic::Stations), "Each part, every month");
	set(Setting::BuildingCosts, builds); set(Setting::RunningCosts, runs);
	Check(set_both && !stop.empty() && !month.empty() && dear != stop && dear_month != month, "prices follow the rules of this world: " + stop + ", " + dear);
	/* Keys of the player. */
	Taste t;
	Assign(t, Deed::Undo, 0, ChordFrom("J"));
	Ask ask = HelpOn(Me(), Topic::Keys);
	ask.taste = std::make_shared<const Taste>(t);
	Check(TextIn(Make(w, ask), SpecOf(Deed::Undo).name) == "J", "and keys those of the player");
	/* What the sentences promise about models and years. */
	std::string bad;
	for (int climate = 0; climate < 4; climate++) for (int year = 1905; year < 2050; year++) {
		const RoadModel *tram = nullptr, *bus = nullptr;
		for (const RoadModel &m : RoadModels()) if (m.load == Cargo::People && OnSale(m, year, climate)) { const RoadModel *&best = m.tram ? tram : bus; if (!best || m.room > best->room) best = &m; }
		if (!tram || !bus || tram->room <= bus->room || tram->price <= bus->price) bad += " " + std::to_string(year) + "/" + std::to_string(climate);
	}
	Check(bad.empty(), "a tram carries more than a bus of its time and costs more" + bad);
	int plane = 9999, heli = 9999;
	for (int i = 1; i <= FIELDS; i++) (FieldOf(i).length > 0 ? plane : heli) = std::min((FieldOf(i).length > 0 ? plane : heli), int(FieldOf(i).from));
	Check(LookOf(Window::AirBar, BarItem::Airport).from == plane && LookOf(Window::AirBar, BarItem::Heliport).from == heli, "the first years of airports are those of the rules", plane);
}

static void TestSearch(const World &w)
{
	auto find = [&](const std::string &what, std::shared_ptr<const Language> tongue = {}) {
		Ask a = HelpOn(Me());
		Taste t; t.tongue = std::move(tongue);
		a.taste = std::make_shared<const Taste>(t); a.find = what;
		const Sheet s = Make(w, a);
		if (what == "signal") Keep(s, "help-search");
		if (what == "qqq") Keep(s, "help-nothing");
		std::set<Topic> out;
		AllButtons(s, [&](const Button &b) { if (b.act.go && *b.picture) out.insert(Topic(b.act.go->about)); });
		return out;
	};
	Check(find("").size() == size_t(Topic::COUNT) - 1, "the front page has all pages");
	Check(find("signal").contains(Topic::Signals) && find("lorry") == std::set<Topic>{Topic::Truck} && find("interest").contains(Topic::Money) && find("qqq").empty(), "the search looks in names, other words and sentences", double(find("signal").size()));
	auto nl = std::make_shared<Language>();
	std::vector<Language::Problem> problems;
	nl->Read("language nl\nen Signals\nto Seinen\nen Each cargo has its own time. Who comes later gets less.\nto Elke lading heeft haar eigen tijd. Wie later komt krijgt minder.\n", problems);
	Check(problems.empty() && find("seinen", nl) == std::set<Topic>{Topic::Signals} && find("eigen tijd", nl) == std::set<Topic>{Topic::Cargo} && find("lorry", nl) == std::set<Topic>{Topic::Truck}, "and in the words of the player's language");
	const double before = Now();
	for (int i = 0; i < 20; i++) find("signals", nl);
	Check((Now() - before) / 20 < 5, "without taking long, ms", (Now() - before) / 20);
}

static void TestMark(const World &w)
{
	/* The question mark stands in the title, and only where there is a page. */
	Ask towns = Me(); towns.window = Window::Towns;
	const Sheet s = Make(w, towns);
	Check(s.help && Topic(s.help->about) == Topic::Towns && !Make(w, HelpOn(Me())).help, "a question mark in the title of a window");
#ifdef PAGES
	Atlas atlas;
	PageLook look;
	int marks = 0;
	for (const Hit &h : Lay(s, look, atlas).hits) marks += h.what == Hit::What::Help;
	Check(marks == 1, "and a place to click on it");
	Keep(s, "help-mark");
#endif
	/* A tool in the hand goes before the window in front. */
	Bench bench;
	bench.Open(w, Me(), Window::RailBar);
	AllButtons(Make(w, bench.bar), [&](const Button &b) { if (b.id == int32_t(BarItem::Signals)) bench.Click(w, b.act, true); });
	Check(bench.hand && Topic(HelpHere(Me(), &*bench.hand, &towns).about) == Topic::Signals, "help about the tool in the hand");
	Check(Topic(HelpHere(Me(), nullptr, &towns).about) == Topic::Towns && !HelpHere(Me(), nullptr, nullptr).about, "or about the window in front, or the front page");
	std::string none;
	for (const BarLook &b : Bars()) { Ask a = Me(); a.window = b.bar; if (TopicOf(a) == Topic::None) none += " " + std::string(b.name); }
	for (const Window t : {Window::Draw, Window::PlaceDepot, Window::PlaceStation, Window::PlaceStop, Window::PlaceSignals, Window::PlaceDock, Window::PlaceAirport, Window::Mould}) { Ask a = Me(); a.window = t; if (TopicOf(a) == Topic::None) none += " " + std::to_string(int(t)); }
	Check(none.empty(), "every tool has a page." + none);
}

} // namespace rvui

int main() { const auto w = rvui::Busy(3); rvui::TestOpening(); rvui::TestPages(*w); rvui::TestShow(*w); rvui::TestFacts(*w); rvui::TestSearch(*w); rvui::TestMark(*w); std::printf("%d failed\n", failures); return failures != 0; }
