// Riverfold: the companies of the computer, and the tools of Creative.
#include "garage.h"
#include "knobs.h"
#include <algorithm>
#include <cmath>

namespace rvui {

using namespace rv;

static std::string PlanOf(const World &w, const Rival &r)
{
	using Stage = Rival::Stage;
	const auto way = [&] { const Place here = w.Here(); return w.Money()->NameOf(r.plan.from, here) + " to " + w.Money()->NameOf(r.plan.to, here); };
	switch (r.stage) {
		case Stage::Rests: return "Rests";
		case Stage::Looks: return "Looks for an idea";
		case Stage::Checks: return "Measures the way from " + way();
		case Stage::Saves: return "Saves for a line from " + way();
		case Stage::First: case Stage::Second: return "Builds stops for " + way();
		case Stage::Lays: return "Builds the way from " + way();
		case Stage::Shed: return "Builds a depot for " + way();
		case Stage::Buys: return "Buys vehicles for " + way();
		default: return "Takes away the line from " + way();
	}
}

Sheet MakeRivals(const World &w, const Ask &ask)
{
	const Economy &e = *w.Money();
	const std::string guest = ask.host ? "" : ONLY_HOST;
	Sheet s;
	s.title = "Rivals"; s.icon = "Rivals"; s.company = ask.company;
	Part list;
	list.kind = Part::Kind::Table; list.empty = "There are no companies of the computer.";
	list.columns.resize(4);
	static const char *const TITLES[] = {"Company", "Character", "Now", "Lines"}, *const WIDEST[] = {"Company 100 Lines", "loves ships", "", "10"};
	for (size_t i = 0; i < 4; i++) { list.columns[i].title = TITLES[i]; list.columns[i].widest = WIDEST[i]; }
	list.columns[2].grows = true; list.columns[3].right = true;
	int32_t many = 0;
	for (auto &[id, c] : e.companies) {
		if (!c.computer) continue;
		many++;
		auto r = w.Others().all.find(id);
		const bool known = r != w.Others().all.end();
		Row row;
		row.key = id;
		Cell who = Named(c);
		who.face = PortraitOf(c);
		const std::string plan = c.by_hand ? "A player plays it, and the computer waits" : known ? PlanOf(w, r->second) : "";
		row.cells = {who, Say(known ? NameOf(r->second.nature) : "", Tone::Dim), Say(plan), Number(known ? double(r->second.lines.size()) : 0, Measure::Count)};
		row.act = Go(Open(ask, Window::Company, id));
		Input sure;
		sure.need = Need::Sure; sure.question = "Close " + c.name + "? All that it has disappears.";
		Button close = Press(1, "Bin", "", "Close this company. All that it has disappears", sure, [ask, id = id](const Given &) { return Send(ask, {By(ask, EconomyCommand{CloseCompany{id}})}); });
		close.shape = Shape::Danger;
		row.buttons.push_back(Grey(close, guest));
		list.rows.push_back(std::move(row));
	}
	list.total = int32_t(list.rows.size());
	s.parts.push_back(std::move(list));
	Part tools;
	tools.kind = Part::Kind::Buttons;
	Button add = Press(1, "Rivals", "New rival", "A new company of the computer starts now", Send(ask, {By(ask, EconomyCommand{StartCompany{true}})}));
	add.badge = "Plus";
	Grey(add, guest);
	Grey(add, many >= e.settings[Setting::Rivals] ? "There are as many as the setting below allows." : "");
	tools.buttons.push_back(Grey(add, e.companies.size() >= size_t(COLOURS) - 1 ? "There are as many companies as possible." : ""));
	tools.buttons.push_back(Press(2, "Story", "Written rivals", "Rivals that players wrote", Go(Open(ask, Window::Scripts))));
	s.parts.push_back(std::move(tools));
	Part knobs = KnobTable();
	for (const Knob &k : KnobsOf(&w, e.settings, w.Cities()->rules, ask)) if (k.tab == SettingsTab::Rivals || k.id == int32_t(Setting::BuyHealthy) + 1) knobs.rows.push_back(RowOf(k));
	knobs.total = int32_t(knobs.rows.size());
	s.parts.push_back(std::move(knobs));
	return s;
}

/* ---------------------------------------------------------------- Creative */

Sheet MakeCreative(const World &w, const Ask &ask)
{
	using What = Sandbox::What;
	const Economy &e = *w.Money();
	const std::string guest = ask.host ? "" : ONLY_HOST;
	auto play = [ask](What what, uint32_t id, int64_t value) { return Send(ask, {By(ask, StoryCommand{Sandbox{what, id, value}})}); };
	Sheet s;
	s.title = "Creative"; s.icon = "Design"; s.company = ask.company;
	Part words;
	words.rows.push_back(Sentence(w.Tale().used ? "These tools were used. The scores of this game say so." : "Whoever uses these tools finds that beside the scores of this game.", Tone::Dim));
	s.parts.push_back(std::move(words));

	Part tools;
	tools.kind = Part::Kind::Buttons;
	const bool all_free = e.settings[Setting::Creative] != 0;
	Act free;
	free.commands = {By(ask, EconomyCommand{ChangeSetting{Setting::Creative, !all_free}})};
	Button creative = Press(1, "Design", "All free", all_free ? "Everything is free, and towns can be built by hand. Click to stop that" : "Everything is free, and towns can be built by hand", free);
	creative.pressed = all_free;
	tools.buttons.push_back(Grey(creative, guest));
	const Company *me = Firm(w, ask.company);
	Input money;
	money.need = Need::Number; money.question = "How much money"; money.measure = Measure::Money; money.step = 10000000; money.least = -10000000000; money.most = 10000000000; money.number = 100000000;
	Button cash = Press(2, "Money", "Money", "Give your company money, or take it away", money, [play](const Given &g) { return g.number ? play(What::Money, 0, g.number) : Act{}; });
	cash.badge = "Plus";
	Grey(cash, guest);
	tools.buttons.push_back(Grey(cash, me ? "" : "You have no company."));
	Input play_as;
	play_as.need = Need::Pick; play_as.question = "Which company do you want to play? Yours goes on by itself, and you can come back.";
	for (auto &[id, c] : e.companies) { Option o{int64_t(id), "", c.name}; o.now = id == ask.company; play_as.options.push_back(o); }
	Button other = Press(8, "Companies", "Play as", "Go on as another company. The computer waits while you have one of its companies", play_as, [play, mine = ask.company](const Given &g) { return g.number == mine ? Act{} : play(What::Play, uint32_t(g.number), 1); });
	Grey(other, guest);
	tools.buttons.push_back(Grey(other, e.companies.size() > (me ? 1u : 0u) ? "" : "There is no other company."));
	Input year;
	year.need = Need::Number; year.question = "Which year"; year.least = 1800; year.most = 3000; year.number = std::clamp(e.Today().year, 1800, 3000);
	Button calendar = Press(3, "Calendar", std::to_string(e.Today().year), "Go to 1 January of another year", year, [play](const Given &g) { return play(What::Year, 0, g.number); });
	tools.buttons.push_back(Grey(calendar, guest));
	Button crash = Press(4, "Crash", "No crashes", w.Tale().no_crashes ? "Vehicles pass through each other. Click to stop that" : "Let vehicles pass through each other", play(What::NoCrashes, 0, !w.Tale().no_crashes));
	crash.pressed = w.Tale().no_crashes;
	tools.buttons.push_back(Grey(crash, guest));
	Button remove = Press(5, "Remove", "Remove all", w.Tale().remove_all ? "Everybody can remove what belongs to others. Click to stop that" : "Let everybody remove what belongs to others", play(What::RemoveAll, 0, !w.Tale().remove_all));
	remove.pressed = w.Tale().remove_all;
	tools.buttons.push_back(Grey(remove, guest));
	Input which;
	which.need = Need::Pick; which.question = "Which disaster";
	static const char *const NAMES[] = {"An airship falls", "Visitors from the sky", "A raid on a factory", "The ground sinks", "A submarine"};
	static_assert(std::size(NAMES) == size_t(DisasterKind::COUNT));
	for (size_t i = 0; i < std::size(NAMES); i++) which.options.push_back({int64_t(i), "", NAMES[i]});
	Button bad = Press(6, "Warning", "Disaster", "Let a disaster happen now", which, [play](const Given &g) { return play(What::Disaster, 0, g.number); });
	bad.shape = Shape::Danger;
	tools.buttons.push_back(Grey(bad, guest));
	tools.buttons.push_back(Grey(Press(7, "House", "Place a building", "A building of a chosen kind, beside a street", Go(Open(ask, Window::Houses))), all_free ? "" : "First choose All free."));
	s.parts.push_back(std::move(tools));

	/* The land and what stands on it. */
	Part land;
	land.kind = Part::Kind::Buttons; land.title = "Make the world";
	const std::string first = all_free ? "" : "First choose All free.";
	Ask river = Open(ask, Window::River), ground = Open(ask, Window::ShapeLand);
	river.tab = 1; ground.tab = 4;
	land.buttons.push_back(Grey(Press(30, "River", "New river", "Draw a river from its spring to the sea, a lake or another river", Go(river)), first));
	land.buttons.push_back(Grey(Press(31, "Design", "Paint ground", "Desert, rocks or green land", Go(ground)), first));
	for (const bool towns : {true, false}) {
		Input many;
		many.need = Need::Pick; many.question = towns ? "How many new towns" : "How many new industries";
		for (const int n : {5, 10, 25, 50}) many.options.push_back({n, "", std::to_string(n)});
		const uint32_t seed = uint32_t(w.tick * 64 + w.Cities()->list.size() + e.industries.size());
		land.buttons.push_back(Grey(Press(towns ? 32 : 33, towns ? "Towns" : "Industries", towns ? "More towns" : "More industries", towns ? "Put new towns of all sizes at good places, everywhere on the map" : "Put new industries everywhere on the map, those that are missed most first", many,
			[ask, towns, seed](const Given &g) { return Send(ask, {By(ask, FillMap{towns, int32_t(g.number), seed})}, towns ? "The new towns are there. Undo takes them away." : "The new industries are there. Undo takes them away."); }), first));
	}
	s.parts.push_back(std::move(land));

	/* Mines and farms by hand. */
	auto maker = [](const Industry &i) { return SpecOf(i.kind).type == WorksClass::Producer; };
	Part mine;
	mine.kind = Part::Kind::Buttons; mine.title = "Production";
	auto places = std::make_shared<std::vector<std::pair<uint32_t, Vec2>>>();
	for (auto &[id, i] : e.industries) if (maker(i)) if (auto p = PlaceOf(w, Party{Party::Type::Industry, id})) places->emplace_back(id, *p);
	Input where;
	where.need = Need::Place; where.question = "Click a mine, a farm or a forest";
	auto chosen = e.industries.find(ask.about);
	const bool one = chosen != e.industries.end() && maker(chosen->second);
	Button pick = Press(10, "Industries", one ? chosen->second.name : "Choose", "Choose an industry that makes something from the land", where, [ask, places](const Given &g) {
		Ask then = ask;
		double best = 1e18;
		for (auto &[id, p] : *places) if (const double d = (p - g.place).Length(); d < best) { best = d; then.about = id; }
		return Go(then);
	});
	mine.buttons.push_back(Grey(pick, places->empty() ? "There is no such industry." : ""));
	if (one) {
		Input much;
		much.need = Need::Number; much.question = "Production, in per cent"; much.least = 10; much.most = 400; much.step = 10; much.number = std::clamp(chosen->second.level / 10, 10, 400);
		Button level = Press(11, "Up", Count(chosen->second.level / 10) + "%", "How much it makes", much, [play, id = chosen->first](const Given &g) { return play(What::Production, id, g.number * 10); });
		level.shape = Shape::Slider;
		mine.buttons.push_back(Grey(level, guest));
	}
	s.parts.push_back(std::move(mine));
	Part more;
	more.kind = Part::Kind::Buttons;
	more.buttons.push_back(Press(20, "Story", "Scenario", "Make a scenario of this game", Go(Open(ask, Window::Scenario))));
	more.buttons.push_back(Press(21, "Settings", "Settings", "All settings of this game", Go(Open(ask, Window::Settings))));
	s.parts.push_back(std::move(more));
	return s;
}

} // namespace rvui
