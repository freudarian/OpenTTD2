// Riverfold: goals, scores and pages of a scenario, for who plays it.
#include "firm.h"
#include "rvui/game.h"
#include "rv/safe.h"
#include <algorithm>

namespace rvui {

using namespace rv;

static const char *IconOf(GoalKind kind)
{
	static const char *const ICONS[] = {"Goods", "Flows", "Companies", "Money", "People", "League"};
	static_assert(std::size(ICONS) == size_t(GoalKind::COUNT));
	return ICONS[std::min(size_t(kind), std::size(ICONS) - 1)];
}

static Part Goals(const World &w, const Ask &ask, bool making)
{
	const Story &tale = w.Tale();
	const Place place = w.Here();
	Part list;
	list.kind = Part::Kind::Table; list.empty = making ? "The story has not begun." : "There are no goals.";
	list.columns.resize(4);
	static const char *const TITLES[] = {"Goal", "So far", "Time left", "Points"}, *const WIDEST[] = {"", "1,000,000", "12 months", "1,000"};
	for (size_t i = 0; i < 4; i++) { list.columns[i].title = TITLES[i]; list.columns[i].widest = WIDEST[i]; list.columns[i].right = i > 0; }
	list.columns[0].grows = true;
	auto career = tale.careers.find(ask.company);
	if (career == tale.careers.end()) return list;
	const int32_t today = w.Money()->clock.calendar;
	/* What is left to do stands first, and in that what ends first. */
	std::vector<std::pair<const Goal *, const Progress *>> all;
	for (auto &[id, p] : career->second.goals) all.emplace_back(&rv::ItemOf(tale.goals, id), &p);
	std::stable_sort(all.begin(), all.end(), [](const auto &a, const auto &b) {
		if (a.second->state != b.second->state) return a.second->state < b.second->state;
		return (a.first->until ? a.first->until : INT32_MAX) < (b.first->until ? b.first->until : INT32_MAX);
	});
	for (auto &[g, p] : all) {
		Row r;
		r.key = g->id;
		const bool open = p->state == Progress::State::Open, done = p->state == Progress::State::Done;
		Cell what = Say(tale.TextOf(*g, *w.Money(), place.towns), open ? Tone::Normal : Tone::Dim);
		what.icon = open ? IconOf(g->kind) : done ? "Check" : "Lost";
		what.tip = g->must ? "Needed to win" : g->again ? "Points each time" : "Not needed to win";
		const bool money = g->kind == GoalKind::Value || g->kind == GoalKind::Cash;
		const int64_t have = g->kind == GoalKind::Connect ? std::min(p->have, p->back) : g->again ? p->have % std::max<int64_t>(g->amount, 1) : p->have;
		Cell so = done && !g->again ? Say("Done", Tone::Good) : !open && !done ? Say("Too late", Tone::Bad) : Number(double(have), money ? Measure::Money : Measure::Count);
		if (open || g->again) { so.share = std::clamp(double(have) / double(g->amount), 0.0, 1.0); if (g->kind == GoalKind::Connect) so.tip = Count(p->have) + " there, " + Count(p->back) + " back"; }
		Cell left = Say("");
		if (g->until && open) { const int32_t days = std::max(0, g->until - today); left = Number(days, Measure::Days, days < 90 ? Tone::Warning : Tone::Normal); if (days > 90) left.text = Count((days + 29) / 30) + " months"; }
		Cell points = g->points ? Number(g->points, Measure::Count) : Say("");
		if (g->reward) { points.tip = "And " + Cash(g->reward); if (points.text.empty()) points.text = Cash(g->reward); }
		r.cells = {what, so, left, points};
		const Party &where = g->from.type != Party::Type::None ? g->from : g->to;
		if (auto at = PlaceOf(w, where)) { Act look; look.look = Look{*at, 700}; r.act = look; }
		list.rows.push_back(std::move(r));
	}
	list.total = int32_t(list.rows.size());
	return list;
}

Sheet MakeStory(const World &w, const Ask &ask)
{
	const Story &tale = w.Tale();
	Sheet s;
	s.title = tale.title.empty() ? "Goals" : tale.title; s.icon = "Goals"; s.company = ask.company;
	const auto career = tale.careers.find(ask.company);
	const bool playing = tale.begun && career != tale.careers.end();

	Part about;
	for (const std::string &p : tale.about) about.rows.push_back(Sentence(p));
	if (!tale.maker.empty()) about.rows.push_back(Sentence("Made by " + tale.maker, Tone::Dim));
	if (!tale.begun && tale.goals.empty() && tale.about.empty()) about.rows.push_back(Sentence("This game has no story. Play as you like."));
	if (playing && career->second.end != Career::End::Playing) {
		const bool won = career->second.end == Career::End::Won;
		about.rows.push_back(Sentence(won ? "You have won, with " + Count(tale.PointsOf(ask.company)) + " points." : "This story can't be won any more. You can go on as long as you like.", won ? Tone::Good : Tone::Warning));
		about.rows.back().cells[0].icon = won ? "League" : "Lost";
	}
	if (!about.rows.empty()) s.parts.push_back(std::move(about));

	if (tale.begun) {
		Part goals = Goals(w, ask, false);
		goals.title = "Goals";
		s.parts.push_back(std::move(goals));

		Part table;
		table.kind = Part::Kind::Table; table.title = tale.used ? "Scores. The tools of Creative were used" : "Scores"; table.empty = "Nobody plays yet.";
		table.columns.resize(4);
		static const char *const TITLES[] = {"Company", "Rank", "Goals", "Points"}, *const WIDEST[] = {"", "Stationmaster", "10", "10,000"};
		for (size_t i = 0; i < 4; i++) { table.columns[i].title = TITLES[i]; table.columns[i].widest = WIDEST[i]; table.columns[i].right = i > 1; }
		table.columns[0].grows = true;
		for (const Standing &at : tale.Table(*w.Money())) {
			const Company *c = Firm(w, at.company);
			Row r;
			r.key = at.company; r.picked = at.company == ask.company;
			Cell who = Named(*c);
			who.face = PortraitOf(*c);
			if (at.end != Career::End::Playing) { who.icon = at.end == Career::End::Won ? "League" : "Lost"; who.tip = at.end == Career::End::Won ? "Has won" : "Can't win any more"; }
			r.cells = {who, Say(at.rank, Tone::Dim), Number(at.done, Measure::Count), Number(double(at.points), Measure::Count)};
			r.act = Go(Open(ask, Window::Company, at.company));
			table.rows.push_back(std::move(r));
		}
		table.total = int32_t(table.rows.size());
		s.parts.push_back(std::move(table));
	}
	if (playing && !career->second.shown.empty()) {
		Part pages;
		pages.kind = Part::Kind::Buttons; pages.title = "Pages";
		int32_t n = 0;
		for (uint32_t id : career->second.shown) if (auto p = tale.pages.find(id); p != tale.pages.end()) {
			const bool open = std::find(career->second.open.begin(), career->second.open.end(), id) != career->second.open.end();
			Button b = Press(100 + n++, "Story", p->second.title.empty() ? "A page" : p->second.title, open ? "This page waits for you" : "Read this page again", Go(Open(ask, Window::Page, id)));
			if (open) b.badge = "Star";
			pages.buttons.push_back(b);
		}
		s.parts.push_back(std::move(pages));
	}
	Part more;
	more.kind = Part::Kind::Buttons;
	Button edit = Press(1, "Edit", "Editor", "Make a scenario of this game", Go(Open(ask, Window::Scenario)));
	more.buttons.push_back(Grey(edit, ask.host ? "" : "Only the host can do this."));
	more.buttons.push_back(Press(2, "List", "Written stories", "Stories and rivals that players wrote", Go(Open(ask, Window::Scripts))));
	s.parts.push_back(std::move(more));
	return s;
}

Sheet MakePage(const World &w, const Ask &ask)
{
	const Story &tale = w.Tale();
	Sheet s;
	const auto career = tale.careers.find(ask.company);
	const bool known = career != tale.careers.end();
	const uint32_t id = ask.about ? ask.about : known && !career->second.open.empty() ? career->second.open.front() : 0;
	const auto found = tale.pages.find(id);
	if (found == tale.pages.end()) { s.gone = true; return s; }
	const StoryPage &p = found->second;
	const bool open = known && std::find(career->second.open.begin(), career->second.open.end(), id) != career->second.open.end();
	const bool read = known && std::find(career->second.shown.begin(), career->second.shown.end(), id) != career->second.shown.end();
	/* Before the story begins the maker looks at it. After that nobody can read ahead. */
	if (!open && !read && !(ask.host && !tale.begun)) { s.gone = true; return s; }
	s.title = p.title.empty() ? tale.title.empty() ? "A page" : tale.title : p.title; s.icon = "Story"; s.company = ask.company;
	if (!open) s.back = tale.begun ? Open(ask, Window::Story) : Open(ask, Window::PageMaker, id);
	Part text;
	if (!p.picture.empty()) { Row r = Sentence(""); r.cells[0].key = id; r.cells[0].picture = true; text.rows.push_back(std::move(r)); }
	for (const std::string &t : p.text) text.rows.push_back(Sentence(t));
	if (!text.rows.empty()) s.parts.push_back(std::move(text));

	Part answer;
	answer.kind = Part::Kind::Buttons;
	if (p.look) { Act look; look.look = Look{{p.x / 1000.0, p.y / 1000.0}, 600}; answer.buttons.push_back(Press(1, "Camera", "Look", "Go to the place that this page is about", look)); }
	auto press = [&](int32_t n, uint32_t next) { Act a = Send(ask, {By(ask, StoryCommand{PressButton{id, uint8_t(n)}})}); if (next) a.go = Open(ask, Window::Page, next); else a.close = true; return a; };
	const std::string why = open ? "" : tale.begun ? "This page has been answered." : "The story has not begun.";
	if (p.buttons.empty()) { Button b = Press(10, "Check", "Go on", "Close this page", press(0, 0)); b.shape = Shape::Main; if (open || !tale.begun) answer.buttons.push_back(Grey(b, why)); }
	for (size_t i = 0; i < p.buttons.size(); i++) {
		const PageButton &q = p.buttons[i];
		std::string tip = q.goal ? "This brings a new goal" : "Your answer";
		if (q.money) tip += (q.money < 0 ? ". It costs " : ". You get ") + Cash(std::abs(q.money));
		Button b = Press(10 + int32_t(i), q.money ? "Money" : q.goal ? "Goals" : "", q.text, tip, press(int32_t(i), q.page));
		if (q.money) b.badge = q.money < 0 ? "Minus" : "Plus";
		if (!i) b.shape = Shape::Main;
		Grey(b, why);
		answer.buttons.push_back(Grey(b, q.money < 0 ? w.Money()->CannotPay(ask.company, -q.money) : ""));
	}
	if (!answer.buttons.empty()) s.parts.push_back(std::move(answer));
	return s;
}

/* ---------------------------------------------------------------- Written by players */

Sheet MakeScripts(const World &w, const Ask &ask)
{
	const Scripts &all = w.Written();
	const std::string guest = ask.host ? "" : "Only the host can do this.";
	Sheet s;
	s.icon = "Story"; s.company = ask.company;
	auto load = [&](int32_t id, const char *text, const std::string &tip, uint32_t old) {
		Input in;
		in.need = Need::File; in.question = "Choose the text of a story or a rival"; in.text = "txt";
		return Press(id, "Load", text, tip, in, [ask, old](const Given &g) { PutScript put; put.lines = LinesOf(g.text); put.id = old; return Send(ask, {By(ask, ScriptCommand{put})}, "The text works."); });
	};
	if (auto found = all.all.find(ask.other); ask.other && found != all.all.end()) {
		const Script &one = found->second;
		s.title = one.program->name.empty() ? one.program->key : one.program->name;
		s.back = Open(ask, Window::Scripts);
		Part about;
		if (!one.program->about.empty()) about.rows.push_back(Sentence(one.program->about));
		about.rows.push_back(Sentence(std::to_string(one.lines.size()) + " lines, version " + std::to_string(one.program->version), Tone::Dim));
		s.parts.push_back(std::move(about));
		Part notes;
		notes.kind = Part::Kind::Table; notes.title = "Notes and faults"; notes.empty = "It has written nothing yet.";
		notes.columns.resize(3);
		notes.columns[0].title = "Day"; notes.columns[0].widest = "30 Sep 1950";
		notes.columns[1].title = "Line"; notes.columns[1].widest = "3000"; notes.columns[1].right = true;
		notes.columns[2].title = "Note"; notes.columns[2].grows = true;
		notes.total = int32_t(one.notes.size());
		notes.from = s.from = std::clamp(ask.from, 0, std::max(0, notes.total - std::max(1, ask.count)));
		/* The newest first. */
		for (int32_t i = notes.from; i < std::min(notes.total, notes.from + std::max(1, ask.count)); i++) {
			const Script::Note &n = one.notes[one.notes.size() - 1 - size_t(i)];
			Row r;
			r.key = uint64_t(i) + 1;
			r.cells = {Say(Date(n.day), Tone::Dim), n.line ? Number(n.line, Measure::Count, Tone::Dim) : Say(""), Say(n.text)};
			notes.rows.push_back(std::move(r));
		}
		s.parts.push_back(std::move(notes));
		Part tools;
		tools.kind = Part::Kind::Buttons;
		Button again = load(1, "New text", "Read a new text for this one. It begins again", one.id);
		tools.buttons.push_back(Grey(again, guest));
		s.parts.push_back(std::move(tools));
		return s;
	}
	s.title = "Written by players";
	Part list;
	list.kind = Part::Kind::Table; list.empty = "No stories or rivals here yet. They are texts that anybody can write.";
	list.columns.resize(3);
	list.columns[0].title = "Name"; list.columns[0].grows = true;
	list.columns[1].title = "By"; list.columns[1].widest = "Somebody";
	list.columns[2].title = "Now"; list.columns[2].widest = "Waits for a company";
	for (auto &[id, one] : all.all) {
		const bool rival = one.program->kind == ScriptKind::Rival;
		const Company *leads = one.company ? Firm(w, one.company) : nullptr;
		Row r;
		r.key = id;
		Cell name = Say(one.program->name.empty() ? one.program->key : one.program->name);
		name.icon = rival ? "Rivals" : "Story"; name.tip = one.program->about;
		Cell now = one.off ? Say(one.faults ? "Stopped by faults" : "Stopped", one.faults ? Tone::Bad : Tone::Dim) : one.faults ? Say(Count(one.faults) + (one.faults == 1 ? " fault" : " faults"), Tone::Warning) : rival ? leads ? Named(*leads) : Say("Waits for a company", Tone::Dim) : w.Tale().begun ? Say("Tells", Tone::Good) : Say("Waits for the start", Tone::Dim);
		r.cells = {name, Say(one.program->maker, Tone::Dim), now};
		Ask deep = Open(ask, Window::Scripts);
		deep.other = id;
		r.act = Go(deep);
		Button stop = Press(1, one.off ? "Start" : "Halt", "", one.off ? "Let it go on" : "Stop it for now", Send(ask, {By(ask, ScriptCommand{StopScript{id, !one.off}})}));
		r.buttons.push_back(Grey(stop, guest));
		Input sure;
		sure.need = Need::Sure; sure.question = "Take \"" + name.text + "\" out of this game?";
		Button drop = Press(2, "Bin", "", "Take it out of this game", sure, [ask, id = id](const Given &) { return Send(ask, {By(ask, ScriptCommand{DropScript{id}})}); });
		drop.shape = Shape::Danger;
		r.buttons.push_back(Grey(drop, guest));
		list.rows.push_back(std::move(r));
	}
	list.total = int32_t(list.rows.size());
	s.parts.push_back(std::move(list));
	Part tools;
	tools.kind = Part::Kind::Buttons;
	Button add = load(1, "Add", "Read the text of a story or a rival into this game", 0);
	add.badge = "Plus";
	Grey(add, guest);
	tools.buttons.push_back(Grey(add, all.all.size() >= Scripts::MOST ? "A game can have at most " + std::to_string(Scripts::MOST) + " of them." : ""));
	tools.buttons.push_back(Press(2, "Goals", "Goals", "The story of this game", Go(Open(ask, Window::Story))));
	s.parts.push_back(std::move(tools));
	return s;
}

} // namespace rvui
