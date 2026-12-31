// Riverfold: the books of a company by year, and where each sum came from.
#include "rv/safe.h"
#include "firm.h"
#include "garage.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace rvui {

using namespace rv;
using Entry = rv::Row; ///< A row in the books. Row alone is one of the window.

/** Below the word Income or Costs a short name is enough. Empty: the name of the rules. */
struct Look2 { Entry row; const char *icon; const char *name = ""; };
static constexpr Look2 INCOME[] = {{Entry::EarnTrains, "Train", "Trains"}, {Entry::EarnRoad, "Bus", "Road vehicles"}, {Entry::EarnShips, "Ship", "Ships"}, {Entry::EarnAircraft, "Aircraft", "Aircraft"}, {Entry::Transfers, "Transfer"}, {Entry::Subsidies, "Subsidy"}, {Entry::Gifts, "Happy"}, {Entry::SoldVehicles, "Sell"}};
static constexpr Look2 COSTS[] = {{Entry::RunTrains, "Train", "Trains"}, {Entry::RunRoad, "Bus", "Road vehicles"}, {Entry::RunShips, "Ship", "Ships"}, {Entry::RunAircraft, "Aircraft", "Aircraft"}, {Entry::Stations, "Station"}, {Entry::Network, "Track", "Tracks and roads"}, {Entry::NewVehicles, "Renew"}, {Entry::Building, "Bridge"}, {Entry::Headquarters, "Headquarters"}, {Entry::Industries, "Industries"}, {Entry::Towns, "Towns"}, {Entry::Interest, "Money"}, {Entry::Other, "List"}};
static constexpr Look2 LARGE[] = {{Entry::Loan, "Loan"}, {Entry::Takeovers, "Companies"}};
static_assert(std::size(INCOME) + std::size(COSTS) + std::size(LARGE) == size_t(ROWS), "A new row of the books needs a place here.");
static const char *IconOf(Entry row)
{
	for (const auto &l : INCOME) if (l.row == row) return l.icon;
	for (const auto &l : COSTS) if (l.row == row) return l.icon;
	for (const auto &l : LARGE) if (l.row == row) return l.icon;
	return "";
}

static Cell Sum(int64_t cents) { Cell c = Number(double(cents), Measure::Money, cents < 0 ? Tone::Bad : cents ? Tone::Normal : Tone::Dim); if (!cents) c.text = "-"; return c; }

/** The kind of a vehicle in this row. Rows for all kinds together don't say it: then only when no other kind has this number. */
static Kind KindIn(const World &w, Entry row, uint32_t id, uint8_t company)
{
	if (row >= Entry::RunTrains && row <= Entry::RunAircraft) return Kind(int(row) - int(Entry::RunTrains) + 1);
	if (row >= Entry::EarnTrains && row <= Entry::EarnAircraft) return Kind(int(row) - int(Entry::EarnTrains) + 1);
	Kind found = Kind::All;
	for (Kind k : {Kind::Train, Kind::Road, Kind::Ship, Kind::Plane}) if (const Unit *u = Find(w, k, id); u && u->company == company) { if (found != Kind::All) return Kind::All; found = k; }
	return found;
}
/** What a sum was for, and what a click on it does. */
static Cell Because(const World &w, const Ask &ask, Entry row, const Reason &why, uint8_t company)
{
	const Economy &e = *w.Money();
	auto look = [](Vec2 p) { Act a; a.look = Look{p, 500}; return a; };
	Cell c;
	switch (why.type) {
		case Reason::Type::Vehicle: {
			const Kind k = KindIn(w, row, why.id, company);
			const Unit *u = k == Kind::All ? nullptr : Find(w, k, why.id);
			if (u && u->company == company) { c = Say(u->name); c.icon = rvui::IconOf(k, *u); if (company == ask.company) c.act = Go(About(ask, Window::Vehicle, k, why.id)); else c.act = look(PlaceOf(w, k, *u)); }
			else { c = Say(k == Kind::All ? "A vehicle" : std::string("A ") + Word(k) + " that is gone", Tone::Dim); c.icon = IconOf(row); }
			return c;
		}
		case Reason::Type::Station: {
			auto s = w.Stops()->all.find(why.id);
			if (s == w.Stops()->all.end()) c = Say("A station that is gone", Tone::Dim); else { c = Say(s->second.name); c.act = look({s->second.x / 1000.0, s->second.y / 1000.0}); }
			c.icon = "Station";
			return c;
		}
		case Reason::Type::Industry: {
			auto i = e.industries.find(why.id);
			if (i == e.industries.end()) c = Say(why.id ? "An industry that has closed" : "A search that found nothing", Tone::Dim); else { c = Say(i->second.name); if (auto p = PlaceOf(w, {Party::Type::Industry, why.id})) c.act = look(*p); }
			c.icon = "Industries";
			return c;
		}
		case Reason::Type::Town:
			c = Say(e.NameOf({Party::Type::Town, why.id}, w.Here()));
			if (auto p = PlaceOf(w, {Party::Type::Town, why.id})) c.act = look(*p);
			c.icon = "Towns";
			return c;
		case Reason::Type::Company:
			if (const Company *o = Firm(w, uint8_t(why.id))) { c = Named(*o); c.act = Go(Open(ask, Window::Company, why.id)); } else c = Say("A company that is gone", Tone::Dim);
			c.icon = "Rivals";
			return c;
		case Reason::Type::Line: c = Say("Line " + std::to_string(why.id)); break;
		default: c = Say(row == Entry::Loan ? "The bank" : row == Entry::Building ? "Building and removing" : row == Entry::Stations || row == Entry::Network ? "Upkeep of all" : "Everything else");
	}
	c.icon = IconOf(row);
	return c;
}

/** The columns: at most three years, the newest at the right. */
static std::vector<const Year *> YearsOf(const Company &c, int32_t back)
{
	std::vector<const Year *> out;
	const int end = int(c.years.size()) - back;
	for (int i = std::max(0, end - 3); i < end; i++) out.push_back(&c.years[size_t(i)]);
	return out;
}

static Sheet Detail(const World &w, const Ask &ask, const Company &c, Entry row)
{
	Sheet s;
	s.title = NameOf(row); s.icon = IconOf(row); s.company = c.id;
	Ask back = ask;
	back.other = 0; back.from = back.sort = 0; back.down = false; back.find.clear();
	s.back = back;
	const auto years = YearsOf(c, 0); // Only the last three years know it.
	std::map<Reason, std::array<int64_t, 3>> sums;
	for (size_t y = 0; y < years.size(); y++) for (auto i = years[y]->detail.lower_bound({row, {}}); i != years[y]->detail.end() && i->first.row == row; ++i) sums[i->first.why][y] += i->second;

	Part list;
	list.kind = Part::Kind::Table; list.empty = "Nothing in these years.";
	list.columns.push_back(Title(ask, 1, "For", "", false, true));
	for (size_t y = 0; y < years.size(); y++) list.columns.push_back(Title(ask, int32_t(y) + 2, std::to_string(years[y]->year), "- $ 1,000,000", true));
	const size_t sort = ask.sort >= 2 && ask.sort < int32_t(years.size()) + 2 ? size_t(ask.sort - 2) : years.empty() ? 0 : years.size() - 1;
	std::vector<const Reason *> all;
	std::vector<Item> items;
	for (auto &[why, v] : sums) {
		Item i{all.size() + 1, 0, {}};
		if (ask.sort == 1) i.text = Natural(Because(w, ask, row, why, c.id).text); else i.number = double(ask.sort ? v[sort] : std::abs(v[sort]));
		all.push_back(&why);
		items.push_back(std::move(i));
	}
	Choose(items, ask, ask.sort ? ask.down : true, list);
	s.from = list.from;
	for (const Item &i : items) {
		const Reason &why = *all[size_t(i.key - 1)];
		Row r;
		r.key = uint64_t(why.type) << 32 | why.id;
		r.cells.push_back(Because(w, ask, row, why, c.id));
		r.act = r.cells[0].act; r.cells[0].act.reset();
		for (size_t y = 0; y < years.size(); y++) r.cells.push_back(Sum(rv::ItemOf(sums, why)[y]));
		list.rows.push_back(std::move(r));
	}
	s.parts.push_back(std::move(list));
	return s;
}

Sheet MakeBooks(const World &w, const Ask &given)
{
	Sheet s;
	const Company *c = FirmOf(w, given);
	if (!c) { s.gone = true; return s; }
	if (given.other > 0 && given.other <= uint32_t(ROWS)) return Detail(w, given, *c, Entry(given.other - 1));
	const Ask &ask = given;
	const int32_t back = std::clamp(ask.Filter(0), 0, std::max(0, int32_t(c->years.size()) - 3));
	const auto years = YearsOf(*c, back);
	const bool own = c->id == ask.company;
	s.title = own ? "Your books" : "Books of " + c->name; s.icon = "Report"; s.company = c->id;

	Part turn;
	turn.kind = Part::Kind::Buttons;
	Button older = Press(1, "Back", "", "Earlier years", Go(ask.With(0, back + 1))), newer = Press(2, "Next", "", "Later years", Go(ask.With(0, back - 1)));
	turn.buttons.push_back(Grey(older, back + 3 < int32_t(c->years.size()) ? "" : "These are the first years."));
	turn.buttons.push_back(Grey(newer, back > 0 ? "" : "These are the last years."));
	turn.buttons.push_back(Press(3, "Graph", "Graphs", "All companies through the years", Go(Open(ask, Window::Graphs, c->id))));
	s.parts.push_back(turn);

	Part list;
	list.kind = Part::Kind::Table; list.empty = "No year yet.";
	list.columns.resize(1);
	list.columns[0].grows = true;
	for (const Year *y : years) { Column k; k.title = std::to_string(y->year); k.widest = "- $ 10,000,000"; k.right = true; list.columns.push_back(k); }
	auto total = [&](uint64_t key, const char *icon, std::string name, std::string tip, auto value, bool colour) {
		Row r;
		r.key = key;
		Cell n = Say(std::move(name), Tone::Title);
		n.icon = icon; n.tip = std::move(tip);
		r.cells.push_back(n);
		for (const Year *y : years) { const int64_t v = value(*y); r.cells.push_back(Number(double(v), Measure::Money, colour ? Gain(v) : v < 0 ? Tone::Bad : Tone::Title)); }
		list.rows.push_back(std::move(r));
	};
	auto group = [&](const auto &rows) {
		for (const Look2 &l : rows) {
			/* What never happened in these years is left out. */
			if (std::none_of(years.begin(), years.end(), [&](const Year *y) { return y->rows[size_t(l.row)] != 0; })) continue;
			Row r;
			r.key = uint64_t(l.row) + 1; r.depth = 1;
			Cell n = Say(*l.name ? l.name : NameOf(l.row));
			n.icon = l.icon;
			r.cells.push_back(n);
			for (const Year *y : years) r.cells.push_back(Sum(y->rows[size_t(l.row)]));
			if (back == 0) { Ask deep = ask; deep.other = uint32_t(l.row) + 1; deep.from = deep.sort = 0; deep.down = false; r.act = Go(deep); r.cells[0].tip = std::string(NameOf(l.row)) + ". Click to see what it is from"; }
			list.rows.push_back(std::move(r));
		}
	};
	auto of = [](const auto &rows) { return [&rows](const Year &y) { int64_t sum = 0; for (const Look2 &l : rows) sum += y.rows[size_t(l.row)]; return sum; }; };
	if (!years.empty()) {
		total(101, "Plus", "Income", "", of(INCOME), false);
		group(INCOME);
		total(102, "Minus", "Costs", "", of(COSTS), false);
		group(COSTS);
		total(103, "Report", "Profit", "Income and costs together", [](const Year &y) { return y.Profit(); }, true);
		group(LARGE);
		total(104, "Money", "In the bank", "At the end of the year, or now", [](const Year &y) { return y.start + y.Total(); }, false);
	}
	list.total = int32_t(list.rows.size());
	s.parts.push_back(std::move(list));

	if (own) {
		Part loan;
		loan.kind = Part::Kind::Buttons; loan.title = "Loan: " + Cash(c->loan) + (c->loan > w.Money()->MostLoan() ? ", more than the " : " of at most ") + Cash(w.Money()->MostLoan()) + (c->loan > w.Money()->MostLoan() ? " that you may borrow yourself" : "");
		LoanButtons(w, ask, 30, loan);
		s.parts.push_back(loan);
	}
	return s;
}

} // namespace rvui
