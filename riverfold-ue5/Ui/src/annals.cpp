// Riverfold: the history book that a company writes by itself. Everything in it comes from Economy::history and from the years and quarters in its books.
#include "firm.h"
#include "rv/paper.h"
#include "rvui/shelf.h"
#include <algorithm>

namespace rvui {

using namespace rv;

static constexpr size_t LINES = 11;            // So many events for a year: more would be a list and not a book.
static constexpr int32_t OF_KIND = 1000;       // As Dispatch::FirstWare(): so many numbers for each kind of vehicle.

static const char *IconOf(const News &n)
{
	switch (n.kind) {
		case NewsKind::FirstArrival: return "Station";
		case NewsKind::SubsidyWon: return "Subsidy";
		case NewsKind::ScenicLine: return "Scenic";
		case NewsKind::GreatOpens: return "Stadium";
		case NewsKind::TownNew: return "Towns";
		case NewsKind::TownBribe: return "Bribe";
		case NewsKind::RightsGiven: return "Exclusive";
		case NewsKind::IndustryPlanned: return "Industries";
		case NewsKind::CompanyBought: return "Companies";
		case NewsKind::CompanyForSale: case NewsKind::CompanyClosed: return "Warning";
		case NewsKind::Accident: return "Crash";
		case NewsKind::GoalDone: case NewsKind::StoryWon: case NewsKind::StoryLost: return "Goals";
		case NewsKind::VehicleOffer: return "Renew";
		default: break;
	}
	const Feat what = Feat(n.number);
	if (what >= Feat::Town) return "Towns";
	if (what >= Feat::Cargo) return rvui::IconOf(Cargo(n.number - int32_t(Feat::Cargo)));
	if (what >= Feat::Track) return "Track";
	if (what >= Feat::Carried) return "People";
	if (what >= Feat::Vehicles) return "Depot";
	switch (what) {
		case Feat::Headquarters: case Feat::LargestHead: return "Headquarters";
		case Feat::NoLoan: return "Loan";
		case Feat::First: return "League";
		default: return "Money";
	}
}
/** What matters most in a year that has too much. */
static int RankOf(const News &n, bool first)
{
	switch (n.kind) {
		case NewsKind::FirstArrival: return first ? 5 : 0;
		case NewsKind::StoryWon: case NewsKind::StoryLost: case NewsKind::CompanyBought: case NewsKind::CompanyClosed: return 5;
		case NewsKind::GreatOpens: case NewsKind::TownNew: case NewsKind::CompanyForSale: return 4;
		case NewsKind::Accident: return 3;
		case NewsKind::GoalDone: return 1;
		case NewsKind::Milestone: return n.number >= int32_t(Feat::Cargo) ? 1 : n.number < int32_t(Feat::Vehicles) ? 4 : 3;
		default: return 2;
	}
}
/** The vehicle that was there first, in the colours of the company. */
static std::optional<Ride> RideOf(const World &w, const Company *c, const News &n)
{
	if (n.kind != NewsKind::FirstArrival || n.number <= 0) return {};
	static constexpr Good KINDS[] = {Good::Train, Good::Road, Good::Ship, Good::Aircraft};
	const int32_t at = (n.number - 1) / OF_KIND, model = (n.number - 1) % OF_KIND;
	if (at >= 4) return {};
	Ride r{KINDS[at], model, {}, w.Map() && w.Map()->Choices().climate == Climate::Toy};
	if (c) { const auto own = c->liveries.find(LiveryOf(r.kind, model)); r.colours = own != c->liveries.end() ? own->second : c->colours; }
	return r;
}
/** The first train, bus, ship and aircraft. */
static std::vector<const News *> FirstOnes(const std::deque<News> &all)
{
	std::vector<const News *> out;
	for (const News &n : all) if (n.kind == NewsKind::FirstArrival && n.number > 0 && std::none_of(out.begin(), out.end(), [&](const News *o) { return (o->number - 1) / OF_KIND == (n.number - 1) / OF_KIND; })) out.push_back(&n);
	return out;
}
/** As short as a book tells it. */
static std::string TextOf(const News &n)
{
	if (n.kind == NewsKind::FirstArrival && !n.who.empty()) for (const char *what : {"The first train", "The first bus", "The first truck", "The first tram", "The first ship", "The first aircraft"}) if (n.text.starts_with(what)) return std::string(what) + " arrives in " + n.who + ".";
	return n.text;
}
static Row Told(const World &w, const Company *c, const News &n, bool first)
{
	Row r;
	r.key = n.id;
	Cell when = Say(TextOf(DateOf(n.day)), Tone::Dim), what = Say(TextOf(n));
	what.icon = IconOf(n);
	if (first) what.ride = RideOf(w, c, n);
	r.picked = first;
	if (n.x || n.y) { Act go; go.look = Look{{n.x / 1000.0, n.y / 1000.0}, 300}; r.act = std::move(go); what.tip = "Go there"; }
	r.cells = {std::move(when), std::move(what)};
	return r;
}
static Row Entry(const char *icon, std::string name, Cell much) { Row r = Fact(std::move(name), std::move(much)); r.cells[0].icon = icon; return r; }

/** A year as the books have it. */
struct Sums { int32_t quarters = 0, rating = 0; int64_t income = 0, costs = 0, carried = 0, value = 0; };
static std::map<int32_t, Sums> YearsOf(const Economy &e, const Company &c)
{
	std::map<int32_t, Sums> out;
	if (c.years.empty()) return out;
	rv::Date today = DateOf(e.clock.day);
	if (today.year != c.years.back().year) today = DateOf(e.clock.calendar);
	const int32_t last = c.years.back().year * 4 + (today.month - 1) / 3 - 1; // The last whole quarter.
	auto add = [&](int32_t year, const Quarter &q) { Sums &s = out[year]; s.quarters++; s.income += q.income; s.costs += q.costs; s.carried += q.delivered; if (q.rating) s.rating = q.rating; if (q.value) s.value = q.value; };
	for (size_t i = 0; i < c.quarters.size(); i++) add((last - int32_t(c.quarters.size() - 1 - i)) / 4, c.quarters[i]);
	add(c.years.back().year, c.now);
	return out;
}

static void FirstPage(const World &w, const Company *c, const std::string &name, const std::deque<News> &all, const std::map<int32_t, Sums> &years, Part &book)
{
	const Economy &e = *w.Money();
	book.title = name;
	if (c) {
		Cell who = Say(c->manager.empty() ? name : c->manager);
		who.face = PortraitOf(*c);
		Row r; r.cells = {std::move(who)};
		book.rows.push_back(std::move(r));
		book.rows.push_back(Sentence(name + " was founded on " + TextOf(DateOf(c->founded)) + "."));
		const Facts facts = OutsideOf(w).FactsOf(c->id);
		book.rows.push_back(Sentence("Today", Tone::Title));
		book.rows.push_back(Entry("Depot", "Vehicles", Number(facts.vehicles, Measure::Count)));
		book.rows.push_back(Entry("Station", "Stations", Number(facts.served, Measure::Count)));
		book.rows.push_back(Entry("People", "Brought in all years", Number(double(c->delivered_ever), Measure::Count)));
		book.rows.push_back(Entry("Companies", "Worth", Number(double(ValueOf(*c, facts)), Measure::Money)));
	} else book.rows.push_back(Sentence("This company no longer exists. What it did is not forgotten."));
	const size_t right = book.rows.size();
	const std::vector<const News *> first = FirstOnes(all);
	if (!first.empty()) book.rows.push_back(Sentence("How it began", Tone::Title));
	for (const News *n : first) { Row r = Told(w, c, *n, true); r.picked = false; book.rows.push_back(std::move(r)); }
	/* The best of whole years. */
	const int32_t now = c && !c->years.empty() ? c->years.back().year : e.Today().year;
	auto best = [&](auto &&of) { const std::pair<const int32_t, Sums> *top = nullptr; for (const auto &y : years) if (y.first != now && of(y.second) > 0 && (!top || of(y.second) > of(top->second))) top = &y; return top; };
	std::vector<Row> records;
	if (const auto *y = best([](const Sums &s) { return s.income + s.costs; })) records.push_back(Entry("Money", "Highest profit: " + std::to_string(y->first), Number(double(y->second.income + y->second.costs), Measure::Money)));
	if (const auto *y = best([](const Sums &s) { return s.carried; })) records.push_back(Entry("Goods", "Busiest year: " + std::to_string(y->first), Number(double(y->second.carried), Measure::Count)));
	if (const auto *y = best([](const Sums &s) { return s.rating; })) records.push_back(Entry("Up", "Best performance: " + std::to_string(y->first), Number(y->second.rating, Measure::Count)));
	if (const auto *y = best([](const Sums &s) { return s.value; })) records.push_back(Entry("Companies", "Highest worth: " + std::to_string(y->first), Number(double(y->second.value), Measure::Money)));
	if (!records.empty()) book.rows.push_back(Sentence("Records", Tone::Title));
	for (Row &r : records) book.rows.push_back(std::move(r));
	if (book.rows.size() == right) book.rows.push_back(Sentence("The first pages are still empty. Build a line, and the book begins to write itself.", Tone::Dim));
	book.rows[right].depth = 1;
}
static void OneYear(const World &w, const Company *c, const std::string &name, const std::deque<News> &all, int32_t year, const std::map<int32_t, Sums> &years, Part &book)
{
	const bool runs = c && !c->years.empty() && c->years.back().year == year;
	book.title = std::to_string(year);
	const int32_t from = c ? DateOf(c->founded).year : year;
	book.empty = year <= from ? name : "Year " + std::to_string(year - from + 1) + " of " + name;
	if (const auto sums = years.find(year); sums != years.end()) {
		const Sums &s = sums->second;
		if (runs) book.rows.push_back(Sentence("This year is still being written.", Tone::Dim));
		book.rows.push_back(Entry("Money", "Income", Number(double(s.income), Measure::Money)));
		book.rows.push_back(Entry("Report", s.income + s.costs < 0 ? "Loss" : "Profit", Number(double(std::abs(s.income + s.costs)), Measure::Money, Gain(s.income + s.costs))));
		book.rows.push_back(Entry("Goods", "Carried", Number(double(s.carried), Measure::Count)));
		if (s.rating) book.rows.push_back(Entry("Up", "Performance", Number(s.rating, Measure::Count)));
	}
	struct One { const News *n; bool first; int rank; };
	std::vector<One> list;
	const std::vector<const News *> first = FirstOnes(all);
	for (const News &n : all) if (DateOf(n.day).year == year) { const bool is = std::find(first.begin(), first.end(), &n) != first.end(); list.push_back({&n, is, RankOf(n, is)}); }
	std::stable_sort(list.begin(), list.end(), [](const One &a, const One &b) { return a.rank > b.rank; });
	size_t stations = 0, others = 0;
	for (size_t i = LINES; i < list.size(); i++) (list[i].n->kind == NewsKind::FirstArrival ? stations : others)++;
	if (list.size() > LINES) list.resize(LINES);
	const One *seen = nullptr;                                                  // A photo of where the most important thing happened.
	for (const One &o : list) if ((o.n->x || o.n->y) && (!seen || o.rank > seen->rank)) seen = &o;
	const News *const photo = seen ? seen->n : nullptr;
	std::sort(list.begin(), list.end(), [](const One &a, const One &b) { return a.n->day != b.n->day ? a.n->day < b.n->day : a.n->id < b.n->id; });
	if (year == from && c) {
		Row r;
		Cell what = Say(name + " is founded.");
		what.icon = "Companies";
		r.cells = {Say(TextOf(DateOf(c->founded)), Tone::Dim), std::move(what)};
		book.rows.push_back(std::move(r));
	}
	for (const One &o : list) book.rows.push_back(Told(w, c, *o.n, o.first));
	if (stations) book.rows.push_back(Sentence(stations == 1 ? "One more station had its first visit." : std::to_string(stations) + " more stations had their first visit.", Tone::Dim));
	if (others) book.rows.push_back(Sentence(others == 1 ? "And one more thing happened." : "And " + std::to_string(others) + " more things happened.", Tone::Dim));
	if (list.empty() && year != from) book.rows.push_back(Sentence("A quiet year. Everything went as it should.", Tone::Dim));
	if (photo) {
		const PaperEra era = EraOf(year);
		book.faded = era == PaperEra::Engraved ? 2 : era == PaperEra::BlackAndWhite ? 1 : 0;
		book.subject = {0, 0, {photo->x / 1000.0, photo->y / 1000.0}, 250}; book.way = Way::Still;
		Row r;
		Cell shown = Say(photo->who.empty() ? TextOf(DateOf(photo->day)) : photo->who);
		shown.picture = true; shown.tip = "Go there";
		r.cells = {std::move(shown)};
		Act go; go.look = Look{book.subject.p, 300};
		r.act = std::move(go);
		book.rows.push_back(std::move(r));
	}
}

Sheet MakeHistory(const World &w, const Ask &given)
{
	const Economy &e = *w.Money();
	const uint8_t id = given.about ? uint8_t(std::min(given.about, 255u)) : given.company;
	const Company *c = Firm(w, id);
	const auto kept = e.history.find(id);
	static const std::deque<News> NOTHING_YET;
	const std::deque<News> &all = kept == e.history.end() ? NOTHING_YET : kept->second;
	Sheet s;
	if (!c && all.empty()) { s.gone = true; return s; }
	std::string name = c ? c->name : "";
	if (!c) for (const News &n : all) if (n.kind == NewsKind::CompanyClosed || n.kind == NewsKind::CompanyForSale || n.kind == NewsKind::Milestone) name = n.who;
	if (name.empty()) name = "A company of before";
	s.title = "History of " + name; s.icon = "Story"; s.company = c ? id : 0;
	const std::map<int32_t, Sums> sums = c ? YearsOf(e, *c) : std::map<int32_t, Sums>{};
	std::vector<int32_t> years;
	for (const News &n : all) years.push_back(DateOf(n.day).year);
	for (const auto &[year, q] : sums) years.push_back(year);
	if (c) years.push_back(DateOf(c->founded).year);
	std::sort(years.begin(), years.end());
	years.erase(std::unique(years.begin(), years.end()), years.end());
	Ask ask = given;
	const int32_t last = int32_t(years.size());
	ask.tab = std::clamp(ask.tab, 0, last);
	Part book;
	book.kind = Part::Kind::Book;
	if (ask.tab) OneYear(w, c, name, all, years[size_t(ask.tab - 1)], sums, book); else FirstPage(w, c, name, all, sums, book);
	auto to = [&](int32_t tab) { Ask a = ask; a.tab = tab; return Go(a); };
	book.buttons.push_back(Grey(Press(1, "Back", "", "The page before", to(std::max(0, ask.tab - 1))), ask.tab ? "" : "This is the first page."));
	book.buttons.push_back(Grey(Press(2, "Next", "", "The next page", to(std::min(last, ask.tab + 1))), ask.tab < last ? "" : "This is the last page."));
	s.parts.push_back(std::move(book));
	Part more;
	more.kind = Part::Kind::Buttons;
	more.buttons.push_back(Grey(Press(3, "Home", "First page", "How it began, and the records", to(0)), ask.tab ? "" : "This is the first page."));
	Input in;
	in.need = Need::Pick; in.question = "To which year?";
	const int32_t step = last <= 60 ? 1 : last <= 120 ? 2 : 5;
	for (int32_t i = 1; i <= last; i++) if (i == last || (i - 1) % step == 0) in.options.push_back({i, "", std::to_string(years[size_t(i - 1)]), true, "", i == ask.tab});
	more.buttons.push_back(Press(4, "Calendar", ask.tab ? std::to_string(years[size_t(ask.tab - 1)]) : "Choose a year", "Open the book at another year", in, [ask](const Given &g) { Ask a = ask; a.tab = int32_t(g.number); return Go(a); }));
	if (e.companies.size() > 1 || !c) {
		Input who;
		who.need = Need::Pick; who.question = "The book of which company?";
		for (auto &[n, o] : e.companies) { Option one{n, "", o.name}; one.colour = o.colours[0]; one.now = n == id; who.options.push_back(one); }
		more.buttons.push_back(Grey(Press(5, "Rivals", "Other companies", "Each company writes its own book", who, [ask](const Given &g) { Ask a = ask; a.about = uint32_t(g.number); a.tab = 0; return Go(a); }), who.options.empty() ? "There are no companies." : ""));
	}
	more.buttons.push_back(Press(6, "Medal", "Achievements", "The medals that you have earned", Go(Open(ask, Window::Medals))));
	s.parts.push_back(std::move(more));
	return s;
}

} // namespace rvui
