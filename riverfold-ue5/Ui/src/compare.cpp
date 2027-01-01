// Riverfold: how companies do beside each other: graphs, the league, and the final screen.
#include "firm.h"
#include "rvui/game.h"
#include <algorithm>
#include <cmath>
#include <limits>

namespace rvui {

using namespace rv;

/* ---------------------------------------------------------------- Graphs */

static constexpr double HOLE = std::numeric_limits<double>::quiet_NaN();
static constexpr uint64_t OF_CARGO = 1000; ///< Keys of lines: a company, or this and a cargo.

static double ValueIn(const Quarter &q, GraphTab tab)
{
	switch (tab) {
		case GraphTab::Income: return double(q.income);
		case GraphTab::Profit: return double(q.income + q.costs);
		case GraphTab::Carried: return double(q.delivered);
		case GraphTab::Rating: return q.rating;
		default: return double(q.value);
	}
}
static Cell Eye(const Ask &ask, uint64_t key)
{
	Cell c = Say("");
	const bool hidden = Picked(ask, key);
	c.icon = hidden ? "Hidden" : "Seen"; c.tip = hidden ? "Show this line" : "Hide this line";
	c.act = Go(Pick(ask, key));
	return c;
}
/** The names of the lines, in the order of their last value, and the buttons to hide them. */
static Part Legend(const Ask &ask, std::vector<std::pair<Row, double>> &rows, const char *title, const char *widest)
{
	std::stable_sort(rows.begin(), rows.end(), [](const auto &a, const auto &b) { return a.second > b.second; });
	Part list;
	list.kind = Part::Kind::Table; list.empty = "Nothing to compare yet.";
	list.columns.resize(3);
	list.columns[1].title = title; list.columns[1].grows = true;
	list.columns[2].title = "Last"; list.columns[2].widest = widest; list.columns[2].right = true;
	list.total = int32_t(rows.size());
	list.from = std::clamp(ask.from, 0, std::max(0, list.total - std::max(1, ask.count)));
	for (int32_t i = list.from; i < std::min(list.total, list.from + std::max(1, ask.count)); i++) list.rows.push_back(std::move(rows[size_t(i)].first));
	return list;
}

static void Prices(const World &w, const Ask &ask, Sheet &s)
{
	/* A trip of 10 km, that takes from nothing to 20 minutes. */
	constexpr int32_t METRES = 10000, UNITS = 100;
	constexpr int STEPS = 40, SECONDS = 30;
	const Economy &e = *w.Money();
	Part graph;
	graph.kind = Part::Kind::Graph; graph.measure = Measure::Money; graph.title = "100 units over 10 km, by minutes of travel";
	for (int i = 0; i <= STEPS; i++) graph.along.push_back(i % 8 ? "" : std::to_string(i * SECONDS / 60));
	std::vector<std::pair<Row, double>> rows;
	int colour = 0;
	for (int i = 0; i < CargosEnd(); i++) {
		const Cargo kind = Cargo(i);
		if (kind == NOTHING || !e.made[size_t(i)]) continue;
		const uint64_t key = OF_CARGO + uint64_t(i);
		Line line;
		line.name = CargoName(kind); line.colour = colour++ % COLOURS; line.picked = ask.about == key;
		for (int t = 0; t <= STEPS; t++) line.values.push_back(double(UnitPay(kind, METRES, std::llround(t * SECONDS / World::STEP), e.pay_index) * UNITS));
		Row r;
		r.key = key; r.picked = line.picked;
		Cell name = Say(line.name);
		name.icon = IconOf(kind); name.colour = line.colour;
		r.cells = {Eye(ask, key), name, Number(line.values.front(), Measure::Money)};
		Ask chosen = ask;
		chosen.about = line.picked ? 0 : uint32_t(key);
		r.act = Go(chosen);
		rows.emplace_back(std::move(r), line.values.front());
		if (!Picked(ask, key)) graph.lines.push_back(std::move(line));
	}
	graph.empty = "Nothing is carried yet.";
	s.parts.push_back(std::move(graph));
	Part legend = Legend(ask, rows, "Cargo", "$ 100,000");
	legend.columns[2].title = "In time";
	s.from = legend.from;
	s.parts.push_back(std::move(legend));
}

Sheet MakeGraphs(const World &w, const Ask &given)
{
	static const char *const ICONS[] = {"Money", "Report", "Goods", "League", "Companies", "Clock"}, *const NAMES[] = {"Income", "Profit", "Carried", "Performance", "Worth", "Prices"};
	static const char *const TIPS[] = {"What companies earned in each quarter", "Income without the costs, in each quarter", "How much was brought in each quarter", "How well companies do, out of 1,000", "What companies are worth", "What cargo pays when the trip takes longer"};
	Ask ask = given;
	ask.tab = std::clamp(ask.tab, 0, int32_t(GraphTab::COUNT) - 1);
	const GraphTab tab = GraphTab(ask.tab);
	const Economy &e = *w.Money();
	Sheet s;
	s.title = "Graphs"; s.icon = "Graph"; s.company = ask.company;
	Part tabs;
	tabs.kind = Part::Kind::Buttons;
	for (int i = 0; i < int(GraphTab::COUNT); i++) {
		Ask then = ask;
		then.tab = i; then.from = 0;
		if (then.about >= OF_CARGO) then.about = 0;
		Button b = Press(1 + i, ICONS[i], NAMES[i], TIPS[i], Go(then));
		b.pressed = ask.tab == i; b.shape = Shape::Tab;
		tabs.buttons.push_back(b);
	}
	s.parts.push_back(std::move(tabs));
	if (tab == GraphTab::Prices) { Prices(w, ask, s); return s; }

	/* All companies count their quarters at the same moment, so the last ones belong together. */
	size_t longest = 0;
	for (auto &[id, c] : e.companies) longest = std::max(longest, c.quarters.size());
	static constexpr int32_t SPANS[] = {40, 12, 100000};
	const size_t n = std::min(longest, size_t(SPANS[std::clamp(ask.Filter(0), 0, 2)]));
	const Measure measure = tab == GraphTab::Carried || tab == GraphTab::Rating ? Measure::Count : Measure::Money;
	Part graph;
	graph.kind = Part::Kind::Graph; graph.measure = measure; graph.empty = "The first numbers come after a quarter of a year.";
	graph.buttons.push_back(Choice(20, ask, 0, "Calendar", "10 years", "How many years to show", {{0, "", "10 years"}, {1, "", "3 years"}, {2, "", "All years"}}));
	const Company *any = e.companies.empty() ? nullptr : &e.companies.begin()->second;
	if (n && any && !any->years.empty()) {
		/* Not later than this year in the books. After a scenario has chosen another year, only the calendar still knows the month. */
		rv::Date today = DateOf(e.clock.day);
		if (today.year != any->years.back().year) today = DateOf(e.clock.calendar);
		const int32_t last = any->years.back().year * 4 + (today.month - 1) / 3 - 1; // The last whole quarter.
		const int32_t years = int32_t(n) / 4 + 1, each = years <= 11 ? 1 : years <= 22 ? 2 : years <= 55 ? 5 : 20;
		for (size_t i = 0; i < n; i++) { const int32_t q = last - int32_t(n - 1 - i); graph.along.push_back(q % 4 == 0 && (n <= 12 || q / 4 % each == 0) ? std::to_string(q / 4) : ""); }
		if (n < 4 && std::all_of(graph.along.begin(), graph.along.end(), [](const auto &t) { return t.empty(); })) graph.along[0] = std::to_string((last - int32_t(n) + 1) / 4);
	}
	const uint32_t about = ask.about ? ask.about : ask.company;
	std::vector<std::pair<Row, double>> rows;
	for (auto &[id, c] : e.companies) {
		Line line;
		line.name = c.name; line.tone = Tone::Company; line.company = id; line.picked = about == id;
		line.values.assign(graph.along.size(), HOLE);
		const size_t have = std::min(c.quarters.size(), line.values.size());
		for (size_t i = 0; i < have; i++) line.values[line.values.size() - 1 - i] = ValueIn(c.quarters[c.quarters.size() - 1 - i], tab);
		const bool some = have > 0;
		const double now = some ? line.values.back() : -std::numeric_limits<double>::infinity();
		Row r;
		r.key = id; r.picked = line.picked;
		r.cells = {Eye(ask, id), Named(c), some ? Number(now, measure, measure == Measure::Money && now < 0 ? Tone::Bad : Tone::Normal) : Say("-", Tone::Dim)};
		Ask chosen = ask;
		chosen.about = id;
		r.act = Go(chosen);
		Button open = Press(1, "Companies", "", "Open the window of " + c.name, Go(Open(ask, Window::Company, id)));
		r.buttons.push_back(open);
		rows.emplace_back(std::move(r), now);
		if (some && !Picked(ask, id)) graph.lines.push_back(std::move(line));
	}
	/* The chosen line comes last, so that it lies on top. */
	std::stable_partition(graph.lines.begin(), graph.lines.end(), [](const Line &l) { return !l.picked; });
	s.parts.push_back(std::move(graph));
	Part legend = Legend(ask, rows, "Company", "$ 100,000,000");
	s.from = legend.from;
	s.parts.push_back(std::move(legend));
	return s;
}

/* ---------------------------------------------------------------- League */

static Part Table(const World &w, const Ask &ask, const std::vector<Score> &league)
{
	Part list;
	list.kind = Part::Kind::Table; list.empty = "There are no companies.";
	list.columns.resize(5);
	static const char *const TITLES[] = {"", "Company", "Title", "Performance", "Worth"}, *const WIDEST[] = {"15", "", "Keeper of the Network", "1,000", "$ 100,000,000"};
	for (size_t i = 0; i < 5; i++) { list.columns[i].title = TITLES[i]; list.columns[i].widest = WIDEST[i]; }
	list.columns[1].grows = true;
	list.columns[0].right = list.columns[3].right = list.columns[4].right = true;
	int place = 0;
	for (const Score &at : league) {
		place++;
		const Company *c = Firm(w, at.company);
		Row r;
		r.key = at.company; r.picked = at.company == ask.company;
		Cell who = Named(*c);
		who.face = PortraitOf(*c); who.tip = at.manager;
		Cell rating = Number(at.rating, Measure::Count);
		rating.share = at.rating / 1000.0;
		r.cells = {Number(place, Measure::Count, place == 1 ? Tone::Warning : Tone::Dim), who, Say(at.title, Tone::Dim), rating, Number(double(at.value), Measure::Money)};
		r.act = Go(Open(ask, Window::Company, at.company));
		list.rows.push_back(std::move(r));
	}
	list.total = int32_t(list.rows.size());
	return list;
}
Sheet MakeLeague(const World &w, const Ask &ask)
{
	Sheet s;
	s.title = "League of " + std::to_string(w.Money()->Today().year); s.icon = "League"; s.company = ask.company;
	s.parts.push_back(Table(w, ask, w.Money()->League(OutsideOf(w))));
	Part more;
	more.kind = Part::Kind::Buttons;
	more.buttons.push_back(Press(1, "Graph", "Graphs", "All companies through the years", Go(Open(ask, Window::Graphs))));
	Ask own = Open(ask, Window::Company);
	own.tab = int32_t(CompanyTab::Rating);
	Button how = Press(2, "Help", "Your points", "What gives points, and what is missing", Go(own));
	more.buttons.push_back(Grey(how, Firm(w, ask.company) ? "" : "You have no company."));
	more.buttons.push_back(Press(3, "Finish", "High scores", "The best results of all games on this computer", Go(Open(ask, Window::Scores))));
	s.parts.push_back(std::move(more));
	return s;
}

/* ---------------------------------------------------------------- The end */

static std::string Ordinal(int n) { const int t = n % 100; return std::to_string(n) + (t > 10 && t < 14 ? "th" : n % 10 == 1 ? "st" : n % 10 == 2 ? "nd" : n % 10 == 3 ? "rd" : "th"); }

Sheet MakeFinal(const World &w, const Ask &ask)
{
	const Economy &e = *w.Money();
	const Company *c = Firm(w, ask.company);
	Sheet s;
	s.icon = "Finish"; s.company = c ? c->id : 0;
	const std::vector<Score> league = e.League(OutsideOf(w));
	if (c) {
		size_t place = 0;
		while (place < league.size() && league[place].company != c->id) place++;
		const Score &mine = league[place];
		s.title = mine.title;
		Part who;
		who.kind = Part::Kind::Facts;
		Cell manager = Say(c->manager, Tone::Title);
		manager.face = PortraitOf(*c);
		who.rows.push_back(Fact("Manager", manager));
		who.rows.push_back(Fact("Company", Named(*c)));
		who.rows.back().cells[0].icon = "Headquarters";
		Cell rank = Say(Ordinal(int(place) + 1) + " of " + std::to_string(league.size()), place == 0 ? Tone::Good : Tone::Normal);
		who.rows.push_back(Fact("Place", rank));
		who.rows.back().cells[0].icon = "League";
		Cell rating = Number(mine.rating, Measure::Count);
		rating.share = mine.rating / 1000.0;
		who.rows.push_back(Fact("Performance", rating));
		who.rows.back().cells[0].icon = "Up";
		who.rows.push_back(Fact("Worth", Number(double(mine.value), Measure::Money)));
		who.rows.back().cells[0].icon = "Companies";
		who.rows.push_back(Fact("Brought in all years", Number(double(c->delivered_ever), Measure::Count)));
		who.rows.back().cells[0].icon = "Goods";
		const Year *best = nullptr;
		for (const Year &y : c->years) if (!best || y.Profit() > best->Profit()) best = &y;
		if (best) { who.rows.push_back(Fact("Best year: " + std::to_string(best->year), Number(double(best->Profit()), Measure::Money, Gain(best->Profit())))); who.rows.back().cells[0].icon = "Report"; }
		s.parts.push_back(std::move(who));
	} else {
		s.title = "Your company has closed";
		Part words;
		std::string text = "Its property is gone, but what you built is not forgotten.";
		for (auto n = e.news.rbegin(); n != e.news.rend(); ++n) if (n->kind == NewsKind::GameOver) { text = n->text; break; }
		words.rows.push_back(Sentence(text));
		s.parts.push_back(std::move(words));
	}
	Part table = Table(w, ask, league);
	table.title = "League of " + std::to_string(e.Today().year);
	s.parts.push_back(std::move(table));
	Part more;
	more.kind = Part::Kind::Buttons;
	Act close;
	close.close = true;
	Button go = Press(1, "Play", c ? "Go on" : "Watch", c ? "Play as long as you like" : "See how the world goes on without you", close);
	if (c) go.shape = Shape::Main;
	if (!c) {
		Act again;
		again.commands = {By(ask, EconomyCommand{StartCompany{}}), By(ask, EconomyCommand{ChangeSetting{Setting::Creative, 1}})};
		again.done = "A new company in the same world. Everything is free now.";
		again.close = true;
		Button free = Press(4, "Design", "Go on in Creative", "A new company in this world, where everything is free", again);
		free.shape = Shape::Main;
		more.buttons.push_back(Grey(free, ask.host ? "" : "Only the host can do this."));
	}
	more.buttons.push_back(go);
	more.buttons.push_back(Press(2, "Graph", "Graphs", "All companies through the years", Go(Open(ask, Window::Graphs))));
	if (c) more.buttons.push_back(Press(3, "Report", "Books", "Income and costs by year", Go(Open(ask, Window::Books))));
	if (c || e.history.contains(ask.company)) more.buttons.push_back(Press(5, "Story", "History book", "What your company did, year after year", Go(Open(ask, Window::History))));
	s.parts.push_back(std::move(more));
	return s;
}

Best BestOf(const World &w, uint8_t company)
{
	Best b;
	if (!w.Money()) return b;
	const Company *c = Firm(w, company);
	if (!c) return b;
	const Facts facts = OutsideOf(w).FactsOf(company);
	return {c->name, c->manager, RatingOf(*c, facts, w.Money()->costs_index).total, w.Money()->Today().year, ValueOf(*c, facts)};
}
Part BestList(std::vector<Best> all, const Best &now)
{
	std::stable_sort(all.begin(), all.end(), [](const Best &a, const Best &b) { return a.rating != b.rating ? a.rating > b.rating : a.worth > b.worth; });
	if (all.size() > 10) all.resize(10);
	Part list;
	list.kind = Part::Kind::Table; list.title = "Best of all games"; list.empty = "This is the first game that ends.";
	list.columns.resize(5);
	static const char *const TITLES[] = {"", "Company", "Title", "Performance", "Year"}, *const WIDEST[] = {"10", "", "Keeper of the Network", "1,000", "2050"};
	for (size_t i = 0; i < 5; i++) { list.columns[i].title = TITLES[i]; list.columns[i].widest = WIDEST[i]; list.columns[i].right = i == 0 || i > 2; }
	list.columns[1].grows = true;
	bool marked = false;
	for (size_t i = 0; i < all.size(); i++) {
		const Best &b = all[i];
		Row r;
		r.key = i + 1;
		if (!marked && b.company == now.company && b.manager == now.manager && b.rating == now.rating && b.year == now.year && b.worth == now.worth) r.picked = marked = true;
		Cell name = Say(b.company), year = Say(std::to_string(b.year));
		name.tip = b.manager;
		year.number = b.year; year.measure = Measure::Count;
		r.cells = {Number(double(i + 1), Measure::Count, i ? Tone::Dim : Tone::Warning), name, Say(TitleOf(b.rating), Tone::Dim), Number(b.rating, Measure::Count), year};
		r.cells[3].share = b.rating / 1000.0;
		list.rows.push_back(std::move(r));
	}
	list.total = int32_t(list.rows.size());
	return list;
}

Sheet MakeScores(const Shelf &shelf, const Ask &)
{
	Sheet s;
	s.title = "High scores"; s.icon = "League";
	s.parts.push_back(BestList(shelf.best, shelf.last));
	s.parts.back().empty = "No game has ended yet.";
	Part words;
	words.rows.push_back(Sentence("A game comes into this list after its last year, or when the company is bankrupt. The last year is one of the rules of a new game.", Tone::Dim));
	s.parts.push_back(std::move(words));
	return s;
}

} // namespace rvui
