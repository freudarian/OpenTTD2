// Riverfold: the list of industries, one industry, and founding a new one.
#include "places.h"
#include "toolkit.h"
#include "rv/addon.h"
#include "rv/tuning.h"
#include "rv/safe.h"
#include <algorithm>
#include <cmath>

namespace rvui {

using namespace rv;

enum Columns : int32_t { NAME = 1, KIND, MADE, TAKEN, FAR_AWAY };

static int32_t MadeOf(const Industry &i) { int32_t n = 0; if (!i.past.empty()) for (int32_t v : i.past.back().made) n += v; return n; }
static std::string Kinds(const std::vector<Cargo> &all) { std::string s; for (Cargo c : all) s += (s.empty() ? "" : ", ") + std::string(SpecOf(c).name); return s.empty() ? "nothing" : s; }
/** What it makes of 100 units of one supply, without real stocks: "60 fuel, 30 chemicals". */
static std::string GivesOf(Works kind, Cargo of)
{
	std::string s;
	for (const Recipe &r : SpecOf(kind).recipes) if ((r.in[0].amount && r.in[0].kind == of) || (r.in[1].amount && r.in[1].kind == of)) for (const Recipe::Flow &f : r.out) if (f.amount) s += (s.empty() ? "" : ", ") + Count(f.amount * 100 / (r.in[0].amount + r.in[1].amount)) + " " + SpecOf(f.kind).name;
	return s;
}
static Tone Share(int percent) { return percent >= 60 ? Tone::Good : percent >= 25 ? Tone::Normal : Tone::Bad; }

Sheet MakeIndustries(const World &w, const Ask &ask)
{
	const Economy &e = *w.Money();
	Sheet s;
	s.title = "Industries (" + Count(int64_t(e.industries.size())) + ")"; s.icon = "Industries"; s.company = ask.company;
	Part tools;
	tools.kind = Part::Kind::Buttons;
	tools.buttons.push_back(Search(1, ask, "an industry"));
	tools.buttons.push_back(Choice(2, ask, 0, "Filter", "All", "Which industries to show", {{0, "", "All"}, {1, "", "That make something themselves"}, {2, "", "That work with something"}, {3, "Station", "That you visit"}, {4, "Search", "Whose products nobody takes"}, {5, "Warning", "In danger of closing"}}));
	uint64_t used = 0;
	for (auto &[id, i] : e.industries) for (const auto *list : {&SlotsOf(i.kind).in, &SlotsOf(i.kind).out}) for (Cargo c : *list) if (size_t(c) < 64) used |= 1ull << int(c);
	std::vector<Option> cargo{{0, "", "All cargo"}};
	for (int c = 0; c < 64; c++) if (used >> c & 1) cargo.push_back({c + 1, IconOf(Cargo(c)), Capital(SpecOf(Cargo(c)).name)});
	tools.buttons.push_back(Choice(3, ask, 1, "Goods", "All cargo", "Only industries that make this or need it", cargo));
	Button fresh = Press(4, "Industries", "New industry", "Pay for a new industry, or search for a mine", Go(OpenAt(ask, Window::NewIndustry)));
	fresh.badge = "Plus";
	tools.buttons.push_back(Grey(fresh, e.settings[Setting::Founding] == FOUNDING_OFF ? "Companies cannot build industries in this game." : ""));
	s.parts.push_back(tools);

	Part list;
	list.kind = Part::Kind::Table; list.empty = e.industries.empty() ? "There are no industries yet." : "No industry fits this choice.";
	const int32_t sort = ask.sort < NAME || ask.sort > FAR_AWAY ? int32_t(NAME) : ask.sort;
	const bool down = ask.sort == sort && ask.down;
	Ask shown = ask;
	shown.sort = sort; shown.down = down;
	list.columns = {Title(shown, NAME, "Name", "Upper Longbridge coal mine", false, true), Title(shown, KIND, "Gives", "Chemicals, fuel"), Title(shown, MADE, "Last month", "10,000", true, false, "What it made last month"), Title(shown, TAKEN, "Taken away", "Taken away", true, false, "How much of that somebody collected, in the last year"), Title(shown, FAR_AWAY, "Far", "100 km", false, false, "How far it is from the place that you look at. Click for the nearest first")};
	list.columns.back().right = true;      // Said here, so that the first click gives the nearest.
	std::vector<Item> items;
	for (auto &[id, i] : e.industries) {
		if (i.gone || !Found(i.name, ask.find)) continue;
		const Slots &slots = SlotsOf(i.kind);
		const bool producer = SpecOf(i.kind).type == WorksClass::Producer;
		if (const int32_t c = ask.Filter(1); c > 0 && slots.In(Cargo(c - 1)) < 0 && slots.Out(Cargo(c - 1)) < 0) continue;
		if (ask.Filter(0) == 1 && !producer) continue;
		if (ask.Filter(0) == 2 && producer) continue;
		if (ask.Filter(0) == 3 && !i.companies.contains(ask.company)) continue;
		if (ask.Filter(0) == 4 && (slots.out.empty() || i.Carried(12) > 0)) continue;
		if (ask.Filter(0) == 5 && i.warned < 0) continue;
		Item it{id, 0, {}};
		switch (sort) {
			case KIND: it.text = Kinds(slots.out); break;
			case MADE: it.number = MadeOf(i); break;
			case TAKEN: it.number = slots.out.empty() ? -1 : i.Carried(12); break;
			case FAR_AWAY: it.number = i.site ? (i.site->Middle() - ask.eye).Length() : 1e9; break;
			default: it.text = Lower(i.name);
		}
		items.push_back(std::move(it));
	}
	Choose(items, ask, down, list);
	s.from = list.from;
	for (const Item &it : items) {
		const Industry &i = rv::ItemOf(e.industries, uint32_t(it.key));
		const Slots &slots = SlotsOf(i.kind);
		Row r;
		r.key = i.id;
		Cell name = Say(i.name, i.warned >= 0 ? Tone::Bad : Tone::Normal);
		name.tip = i.warned >= 0 ? "It closes soon when nobody comes" : e.StatusOf(i);
		Cell gives = Say(slots.out.empty() ? "needs " + Kinds(slots.in) : Kinds(slots.out), slots.out.empty() ? Tone::Dim : Tone::Normal);
		gives.icon = !slots.out.empty() ? IconOf(slots.out[0]) : !slots.in.empty() ? IconOf(slots.in[0]) : "";
		Cell made = slots.out.empty() ? Say("") : Number(MadeOf(i), Measure::Count), taken = slots.out.empty() ? Say("") : Number(i.Carried(12) / 100.0, Measure::Percent, Share(i.Carried(12)));
		r.cells = {name, gives, made, taken, Say(i.site ? Long((i.site->Middle() - ask.eye).Length()) : "")};
		r.act = Go(OpenAt(ask, Window::Industry, i.id));
		if (i.site) r.buttons.push_back(Press(1, "Place", "", "Show " + i.name, Show(i.site->Middle(), 500)));
		list.rows.push_back(std::move(r));
	}
	s.parts.push_back(std::move(list));
	return s;
}

Sheet MakeIndustry(const World &w, const Ask &ask)
{
	const Economy &e = *w.Money();
	Sheet s;
	s.back = OpenAt(ask, Window::Industries);
	auto found = e.industries.find(ask.about);
	if (found == e.industries.end() || found->second.gone) { s.gone = true; return s; }
	const Industry &i = found->second;
	const Slots &slots = SlotsOf(i.kind);
	s.title = i.name; s.icon = "Industries"; s.company = ask.company;

	Part how;
	how.rows.push_back(Sentence(e.StatusOf(i), i.state == WorkState::Working ? Tone::Good : i.state == WorkState::Building ? Tone::Normal : Tone::Warning));
	if (i.warned >= 0) how.rows.push_back(Sentence("It closes soon when nobody comes.", Tone::Bad));
	if (!i.change.empty()) how.rows.push_back(Sentence(i.change, Tone::Dim));
	AddWishes(how, w, ask, {Party::Type::Industry, i.id});
	s.parts.push_back(how);
	if (GrowthOf(i.kind) && e.settings[Setting::Production] != PRODUCTION_FROZEN) {
		Part size;
		size.kind = Part::Kind::Facts;
		Cell c = Say(std::to_string(i.grown) + " of " + std::to_string(GROWTHS));
		c.share = double(i.grown) / GROWTHS;
		c.tip = SpecOf(i.kind).type == WorksClass::Producer ? "It builds more when it makes more and most of that is taken away" : "It builds more when much is brought here";
		size.rows.push_back(Fact("Times it has grown", c));
		s.parts.push_back(size);
	}

	const Industry::Month last = i.past.empty() ? Industry::Month() : i.past.back();
	const Climate climate = Climate(e.settings[Setting::Climate]);
	const bool stocks = e.settings[Setting::RealStocks];
	auto stock = [](int32_t have, int32_t most) { Cell c = Say(Count(have) + " of " + Count(most) + " in store"); c.share = most > 0 ? std::clamp(double(have) / most, 0.0, 1.0) : 0; return c; };
	if (!slots.in.empty()) {
		Part in;
		in.kind = Part::Kind::Table; in.title = stocks ? "It needs" : "It takes"; in.empty = "Nothing.";
		in.columns = {Title(ask, 0, "Cargo", "Iron ore", false, true), stocks ? Title(ask, 0, "Store", "10,000 of 10,000 in store") : Title(ask, 0, "From 100 come", "60 fuel, 30 chemicals", false, false, "What it makes of 100 that come. Each supply makes something by itself, and it always takes everything"), Title(ask, 0, "Came last month", "10,000", true)};
		const std::vector<Cargo> needs = NeedsOf(i.kind, climate);
		for (size_t k = 0; k < slots.in.size() && k < i.in.size(); k++) {
			if (std::find(needs.begin(), needs.end(), slots.in[k]) == needs.end()) continue;
			Row r;
			r.key = k;
			Cell c = Say(Capital(SpecOf(slots.in[k]).name), i.missing >> k & 1 ? Tone::Warning : Tone::Normal);
			c.icon = IconOf(slots.in[k]);
			std::string from;
			for (Works maker : MakersOf(slots.in[k], climate)) from += (from.empty() ? "It comes from: " : ", ") + std::string(SpecOf(maker).name);
			c.tip = from;
			c.act = Go(OpenAt(ask, Window::Chain, uint32_t(slots.in[k]) + 1));
			c.act->go->other = i.id;
			r.cells = {c, stocks ? stock(i.in[k], MostIn(i.kind, int(k))) : Say(GivesOf(i.kind, slots.in[k])), Number(last.got[k], Measure::Count)};
			in.rows.push_back(r);
		}
		in.total = int32_t(in.rows.size());
		if (in.total) s.parts.push_back(in);
	}
	if (!slots.out.empty()) {
		Part out;
		out.kind = Part::Kind::Table; out.title = "It makes"; out.empty = "Nothing.";
		out.columns = {Title(ask, 0, "Cargo", "Iron ore", false, true), Title(ask, 0, "Made last month", "10,000", true), Title(ask, 0, "Taken away", "10,000", true)};
		if (stocks) out.columns.insert(out.columns.begin() + 1, Title(ask, 0, "Store", "10,000 of 10,000 in store"));
		for (size_t k = 0; k < slots.out.size() && k < i.out.size(); k++) {
			Row r;
			r.key = k;
			Cell c = Say(Capital(SpecOf(slots.out[k]).name));
			c.icon = IconOf(slots.out[k]);
			std::string to;
			for (Works taker : TakersOf(slots.out[k], climate)) to += (to.empty() ? "Who takes it: " : ", ") + std::string(SpecOf(taker).name);
			if (TownTakes(slots.out[k])) to += to.empty() ? "Who takes it: towns" : ", towns";
			c.tip = to;
			c.act = Go(OpenAt(ask, Window::Chain, uint32_t(slots.out[k]) + 1));
			c.act->go->other = i.id;
			r.cells = {c, Number(last.made[k], Measure::Count), Number(last.taken[k], Measure::Count, last.made[k] ? Share(int(int64_t(last.taken[k]) * 100 / last.made[k])) : Tone::Dim)};
			if (stocks) r.cells.insert(r.cells.begin() + 1, stock(i.out[k], MostOut(i.kind, int(k))));
			out.rows.push_back(r);
		}
		out.total = int32_t(out.rows.size());
		s.parts.push_back(out);
		if (i.past.size() > 1) {
			Part graph;
			graph.kind = Part::Kind::Graph; graph.title = "Made and taken away"; graph.measure = Measure::Count;
			graph.lines = {{"Made", Tone::Normal, 0, {}}, {"Taken away", Tone::Good, 0, {}}};
			int back = int(i.past.size());
			for (const Industry::Month &m : i.past) {
				double made = 0, taken = 0;
				for (int32_t v : m.made) made += v;
				for (int32_t v : m.taken) taken += v;
				graph.lines[0].values.push_back(made); graph.lines[1].values.push_back(taken);
				graph.along.push_back(back % 12 == 0 ? std::to_string(back / 12) + (back == 12 ? " year ago" : " years ago") : "");
				back--;
			}
			s.parts.push_back(graph);
		}
	}
	Part who;
	who.kind = Part::Kind::Facts;
	for (auto &[id, day] : i.companies) if (auto c = e.companies.find(id); c != e.companies.end() && e.clock.day - day < 365) {
		Row r = Fact(c->second.name, Say(e.clock.day - day < 2 ? "today" : Count(e.clock.day - day) + " days ago"));
		r.cells[0].tone = Tone::Company; r.cells[0].company = id; r.cells[0].colour = c->second.colours[0];
		who.rows.push_back(r);
	}
	who.title = "Who comes here";
	who.empty = "Nobody. A station close to it can collect and bring cargo.";
	s.parts.push_back(who);
	Part below;
	below.kind = Part::Kind::Buttons;
	if (i.site) below.buttons.push_back(Press(10, "Place", "", "Show it", Show(i.site->Middle(), 500)));
	s.parts.push_back(below);
	return s;
}

/* Ask::about: one more than the cargo. Ask::other: the industry where the player came from, for the way back. */
Sheet MakeChain(const World &w, const Ask &ask)
{
	const Economy &e = *w.Money();
	const Climate climate = Climate(e.settings[Setting::Climate]);
	Sheet s;
	s.company = ask.company; s.icon = "Goods";
	s.back = ask.other ? OpenAt(ask, Window::Industry, ask.other) : OpenAt(ask, Window::Industries);
	if (!ask.about || int64_t(ask.about) > CargosEnd() || Cargo(ask.about - 1) == NOTHING) { s.gone = true; return s; }
	const Cargo kind = Cargo(ask.about - 1);
	s.title = Capital(SpecOf(kind).name); s.icon = IconOf(kind);
	auto link = [&](Cargo c) { Ask a = OpenAt(ask, Window::Chain, uint32_t(c) + 1); a.other = ask.other; return a; };
	/* Before and after it: one row for each kind of industry, with cargo that can be clicked. */
	auto side = [&](const std::vector<Works> &all, bool makers) {
		Part p;
		p.kind = Part::Kind::Table; p.title = makers ? "Who makes it" : "Who takes it"; p.empty = makers ? "No industry makes it." : "No industry takes it.";
		p.columns = {Title(ask, 0, "Industry", "Upper Longbridge coal mine", false, true), Title(ask, 0, makers ? "Made" : "Got", "10,000", true, false, "Last month"), Title(ask, 0, makers ? "Taken away" : "In store", "10,000", true)};
		for (Works works : all) {
			const std::vector<Cargo> others = makers ? NeedsOf(works, climate) : SlotsOf(works).out;
			Row head;
			head.key = uint64_t(works) + 1;
			head.cells = {Say(Capital(SpecOf(works).name), Tone::Title), Say(""), Say("")};
			for (size_t k = 0; k < others.size() && k < 4; k++) {
				Button b = Press(int32_t(k) + 1, IconOf(others[k]), Capital(SpecOf(others[k]).name), makers ? "It needs this" : "It makes this of it", Go(link(others[k])));
				head.buttons.push_back(b);
			}
			p.rows.push_back(std::move(head));
			for (auto &[id, i] : e.industries) {
				if (i.kind != works || i.gone) continue;
				const Slots &slots = SlotsOf(works);
				const int at = makers ? slots.Out(kind) : slots.In(kind);
				if (at < 0) continue;
				p.total++;
				if (p.total > 60) continue;    // Enough to look at. The list of industries has all, with a filter for this cargo.
				const Industry::Month last = i.past.empty() ? Industry::Month() : i.past.back();
				Row r;
				r.key = uint64_t(id) << 16; r.depth = 1;
				r.cells = {Say(i.name), Number(makers ? last.made[size_t(at)] : last.got[size_t(at)], Measure::Count), Number(makers ? last.taken[size_t(at)] : i.in[size_t(at)], Measure::Count)};
				r.act = Go(OpenAt(ask, Window::Industry, id));
				if (i.site) r.buttons.push_back(Press(1, "Place", "", "Show " + i.name, Show(i.site->Middle(), 500)));
				p.rows.push_back(std::move(r));
			}
		}
		p.total = int32_t(p.rows.size());
		return p;
	};
	Part what;
	const std::vector<Works> makers = MakersOf(kind, climate), takers = TakersOf(kind, climate);
	const bool everybody = kind == Cargo::People || kind == Cargo::Mail;
	if (everybody) what.rows.push_back(Sentence("It comes from the houses of towns, and goes to other towns."));
	else if (TownTakes(kind)) what.rows.push_back(Sentence(takers.empty() ? "Towns take it." : "Towns take it too."));
	Part more;
	more.kind = Part::Kind::Buttons;
	more.buttons.push_back(Press(1, "List", "All industries with it", "The list of industries that make it or need it", Go(OpenAt(ask, Window::Industries).With(1, int32_t(ask.about)))));
	more.buttons.push_back(Press(2, "Station", "My stations with it", "Your stations where it is collected", Go(OpenAt(ask, Window::Stations).With(1, int32_t(ask.about)))));
	if (!what.rows.empty()) s.parts.push_back(what);
	s.parts.push_back(more);
	if (!makers.empty() || !everybody) s.parts.push_back(side(makers, true));
	if (!takers.empty() || (!everybody && !TownTakes(kind))) s.parts.push_back(side(takers, false));
	return s;
}

std::string FoundingNo(const World &w, Works kind)
{
	const int way = w.Money()->settings[Setting::Founding];
	return Known(kind) && !LivesIn(kind, Climate(w.Money()->settings[Setting::Climate])) ? "This industry does not exist in this climate." : way == FOUNDING_OFF ? "Companies cannot build industries in this game." : way == FOUNDING_SEARCH && FoundBySearch(kind) ? "Mines and wells can only be found with a search." : "";
}

Sheet MakeNewIndustry(const World &w, const Ask &ask)
{
	const Economy &e = *w.Money();
	const Climate climate = Climate(e.settings[Setting::Climate]);
	const int way = e.settings[Setting::Founding];
	const int32_t year = e.Today().year;
	Sheet s;
	s.title = "New industry"; s.icon = "Industries"; s.company = ask.company;
	s.back = OpenAt(ask, Window::Industries);
	const int64_t search = e.Cost(tune::FOUND_SEARCH);
	Part help;
	help.rows.push_back(Sentence(way == FOUNDING_OFF ? "Companies cannot build industries in this game." : "Everybody may use an industry, also when you have paid for it.", Tone::Dim));
	if (way == FOUNDING_SEARCH || way == FOUNDING_BOTH) help.rows.push_back(Sentence("A search for a mine or well costs " + Cash(search) + ". " + std::to_string(tune::SEARCH_CHANCE) + " of 100 searches find something, somewhere on the map.", Tone::Dim));
	s.parts.push_back(help);
	Part list;
	list.kind = Part::Kind::Table; list.empty = "Nothing can be built in this year.";
	const int32_t sort = ask.sort < 1 || ask.sort > 2 ? 1 : ask.sort;
	const bool down = ask.sort == sort && ask.down;
	Ask shown = ask;
	shown.sort = sort; shown.down = down;
	list.columns = {Title(shown, 1, "Kind", "Moonberry grove", false, true), Title(ask, 0, "Needs", "Iron ore, coal"), Title(ask, 0, "Makes", "Chemicals, fuel"), Title(shown, 2, "Price", "$ 100,000,000", true)};
	std::vector<Item> items;
	for (int k = 0; k < WorksEnd(); k++) if (k != WORKS && LivesIn(Works(k), climate) && InTime(Works(k), year)) items.push_back({uint64_t(k), sort == 2 ? double(SpecOf(Works(k)).price) : 0, sort == 1 ? SpecOf(Works(k)).name : ""});
	Choose(items, ask, down, list);
	s.from = list.from;
	for (const Item &i : items) {
		const Works kind = Works(i.key);
		const int64_t price = e.Cost(SpecOf(kind).price);
		const bool hidden = FoundBySearch(kind);
		Row r;
		r.key = i.key;
		const std::vector<Cargo> needs = NeedsOf(kind, climate);
		Cell in = Say(needs.empty() ? "" : Capital(Kinds(needs))), out = Say(SlotsOf(kind).out.empty() ? "" : Capital(Kinds(SlotsOf(kind).out)));
		if (!needs.empty()) in.icon = IconOf(needs[0]);
		if (!SlotsOf(kind).out.empty()) out.icon = IconOf(SlotsOf(kind).out[0]);
		r.cells = {Say(Capital(SpecOf(kind).name)), in, out, Number(double(price), Measure::Money)};
		Ask tool = OpenAt(ask, Window::PlaceIndustry);
		tool.about = uint32_t(kind);
		Button build = Press(1, "Place", "Build", "Choose a place for it", Go(tool));
		const std::string no = FoundingNo(w, kind);
		Grey(build, no.empty() ? MoneyNo(w, ask.company, price) : no);
		r.buttons.push_back(build);
		if (hidden && (way == FOUNDING_SEARCH || way == FOUNDING_BOTH)) r.buttons.push_back(Grey(*std::make_unique<Button>(Press(2, "Search", "Search", "Look for a place somewhere on the map, for " + Cash(search), Send(ask, {By(ask, EconomyCommand{SearchIndustry{kind}})}))), MoneyNo(w, ask.company, search)));
		list.rows.push_back(std::move(r));
	}
	s.parts.push_back(std::move(list));
	return s;
}

} // namespace rvui
