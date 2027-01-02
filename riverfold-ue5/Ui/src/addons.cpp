// Riverfold: add-ons and languages, and the list of windows about the game.
#include "firm.h"
#include "toolkit.h"
#include "rvui/makers.h"
#include "rvui/finds.h"
#include "rvui/follow.h"
#include "rvui/start.h"
#include "rvui/game.h"
#include "rvui/medals.h"
#include "rvui/help.h"
#include "rvui/style.h"
#include "rvui/keys.h"
#include "rvui/music.h"
#include <algorithm>
#include <map>
#include <set>

namespace rvui {

using namespace rv;

/* What the player chooses is in Ask: `picked` the numbers of add-ons in their order, as places in Shelf::addons,
 * and `filter` what was chosen of their options, in threes: add-on, option, value. */

struct Read { bool ok = false; AddOn addon; std::vector<AddOnProblem> problems; };
static std::vector<Read> ReadAll(const Shelf &shelf)
{
	std::vector<Read> out(shelf.addons.size());
	for (size_t i = 0; i < out.size(); i++) out[i].ok = ReadAddOn(shelf.addons[i], out[i].addon, out[i].problems);
	return out;
}
static std::vector<size_t> InUse(const Shelf &shelf, const Ask &ask)
{
	std::vector<size_t> out;
	for (uint64_t k : ask.picked) if (k < shelf.addons.size() && std::find(out.begin(), out.end(), size_t(k)) == out.end()) out.push_back(size_t(k));
	return out;
}
static int32_t OptionOf(const Ask &ask, size_t addon, size_t option, int32_t normal)
{
	for (size_t i = 0; i + 2 < ask.filter.size(); i += 3) if (ask.filter[i] == int32_t(addon) && ask.filter[i + 1] == int32_t(option)) return ask.filter[i + 2];
	return normal;
}
static Ask WithOption(Ask ask, size_t addon, size_t option, int32_t value)
{
	for (size_t i = 0; i + 2 < ask.filter.size(); i += 3) if (ask.filter[i] == int32_t(addon) && ask.filter[i + 1] == int32_t(option)) { ask.filter[i + 2] = value; return ask; }
	ask.filter.insert(ask.filter.end(), {int32_t(addon), int32_t(option), value});
	return ask;
}
static std::vector<UsedAddOn> Used(const Shelf &shelf, const Ask &ask, const std::vector<Read> &all)
{
	std::vector<UsedAddOn> out;
	for (size_t i : InUse(shelf, ask)) {
		if (!all[i].ok) continue;
		UsedAddOn u;
		u.text = shelf.addons[i];
		const auto &options = all[i].addon.options;
		for (size_t o = 0; o < options.size(); o++) if (const int32_t v = std::clamp(OptionOf(ask, i, o, options[o].normal), options[o].least, options[o].most); v != options[o].normal) u.chosen[options[o].key] = v;
		out.push_back(std::move(u));
	}
	return out;
}
std::vector<UsedAddOn> ChosenOf(const Shelf &shelf, const Ask &ask) { return Used(shelf, ask, ReadAll(shelf)); }

Ask Chosen(const Shelf &shelf, Ask ask, const Preset &preset)
{
	const std::vector<Read> all = ReadAll(shelf);
	ask.picked.clear(); ask.filter.clear();
	for (const Preset::Item &item : preset.items) {
		/* The newest one with this key. */
		int best = -1;
		for (size_t i = 0; i < all.size(); i++) if (all[i].ok && all[i].addon.key == item.key && (best < 0 || all[i].addon.version > all[size_t(best)].addon.version)) best = int(i);
		if (best < 0) continue;
		ask.picked.push_back(uint64_t(best));
		const auto &options = all[size_t(best)].addon.options;
		for (size_t o = 0; o < options.size(); o++) if (auto v = item.chosen.find(options[o].key); v != item.chosen.end()) ask = WithOption(ask, size_t(best), o, v->second);
	}
	return ask;
}
Preset PresetOf(const Shelf &shelf, const Ask &ask, std::string name)
{
	const std::vector<Read> all = ReadAll(shelf);
	Preset p;
	p.name = std::move(name);
	const std::vector<UsedAddOn> used = Used(shelf, ask, all);
	size_t n = 0;
	for (size_t i : InUse(shelf, ask)) if (all[i].ok) p.items.push_back({all[i].addon.key, all[i].addon.version, used[n++].chosen});
	return p;
}

static std::string Brings(const AddOn &a)
{
	static const char *const ONE[] = {"train", "road vehicle", "ship", "aircraft", "house", "industry", "cargo", "set of names", "bridge", "kind of track", "look for stations", "object"}, *const MANY[] = {"trains", "road vehicles", "ships", "aircraft", "houses", "industries", "kinds of cargo", "sets of names", "bridges", "kinds of track", "looks for stations", "objects"};
	static_assert(std::size(ONE) == size_t(Good::COUNT));
	std::array<int, size_t(Good::COUNT)> many{};
	int changed = 0, languages = 0;
	for (const AddOn::Block &b : a.blocks) if (b.change) changed++; else many[size_t(b.kind)]++;
	for (const AddOn::File &f : a.files) languages += f.kind == "language";
	std::string out;
	auto add = [&](int n, const char *one, const char *all) { if (n) out += (out.empty() ? "" : ", ") + std::to_string(n) + " " + (n == 1 ? one : all); };
	for (size_t i = 0; i < many.size(); i++) add(many[i], ONE[i], MANY[i]);
	add(changed, "change", "changes"); add(languages, "language", "languages");
	return out.empty() ? "Nothing new" : out;
}
static void Columns(Part &list, bool order)
{
	list.kind = Part::Kind::Table;
	list.columns.resize(3);
	list.columns[0].title = order ? "In this order" : "Add-on"; list.columns[0].widest = "Alpine valley";
	list.columns[1].title = "Brings"; list.columns[1].grows = true;
	list.columns[2].title = "By"; list.columns[2].widest = "Somebody";
}
static Row Card(const AddOn &a, uint64_t key)
{
	Row r;
	r.key = key;
	Cell name = Say(a.name.empty() ? a.key : a.name);
	name.icon = "Addons"; name.tip = a.about + (a.about.empty() ? "" : " ") + "Version " + std::to_string(a.version) + (a.license.empty() ? "" : ", " + a.license);
	r.cells = {name, Say(Brings(a), Tone::Dim), Say(a.maker, Tone::Dim)};
	return r;
}

/** Before a game: which ones, and in which order. */
static Sheet MenuAddOns(const Shelf &shelf, const Ask &ask)
{
	const std::vector<Read> all = ReadAll(shelf);
	const std::vector<size_t> used = InUse(shelf, ask);
	Sheet s;
	s.title = "Add-ons"; s.icon = "Addons";
	Part top;
	top.kind = Part::Kind::Buttons;
	top.buttons.push_back(Search(1, ask, "an add-on"));
	Input which;
	which.need = Need::Pick; which.question = "Which list";
	for (size_t i = 0; i < shelf.presets.size(); i++) which.options.push_back({int64_t(i), "List", shelf.presets[i].name.empty() ? "A list" : shelf.presets[i].name});
	std::vector<Ask> lists;
	for (const Preset &p : shelf.presets) lists.push_back(Chosen(shelf, ask, p));
	Button load = Press(2, "Load", "Lists", "Take a list that you kept", which, [lists](const Given &g) { return Go(lists[size_t(std::clamp<int64_t>(g.number, 0, int64_t(lists.size()) - 1))]); });
	top.buttons.push_back(Grey(load, shelf.presets.empty() ? "You have not kept a list yet." : ""));
	Input name;
	name.need = Need::Text; name.question = "A name for this list";
	const Preset now = PresetOf(shelf, ask, "");
	Button save = Press(3, "Save", "Keep", "Keep this list for other games", name, [now](const Given &g) { Preset p = now; p.name = g.text; Act a; a.keep = Keep{Keep::What::AddOnList, g.text, WritePreset(p)}; return a; });
	top.buttons.push_back(Grey(save, used.empty() ? "There is nothing in the list." : ""));
	if (finds_on_web) top.buttons.push_back(FindMore(ask, 5, FindKind::AddOn));
	s.parts.push_back(std::move(top));

	Part list;
	Columns(list, true);
	list.title = "In the new game"; list.empty = "No add-ons: the game as it is.";
	for (size_t n = 0; n < used.size(); n++) {
		const size_t i = used[n];
		if (!all[i].ok) continue;
		Row r = Card(all[i].addon, i + 1);
		auto moved = [&](size_t to) { Ask a = ask; a.picked.assign(used.begin(), used.end()); std::swap(a.picked[n], a.picked[to]); return Go(a); };
		Button up = Press(1, "Up", "", "Earlier. What it needs must stand before it", n ? moved(n - 1) : Act{}), down = Press(2, "Down", "", "Later", n + 1 < used.size() ? moved(n + 1) : Act{});
		r.buttons.push_back(Grey(up, n ? "" : "It is the first one."));
		r.buttons.push_back(Grey(down, n + 1 < used.size() ? "" : "It is the last one."));
		Ask without = ask;
		without.picked.assign(used.begin(), used.end());
		without.picked.erase(without.picked.begin() + std::ptrdiff_t(n));
		r.buttons.push_back(Press(3, "Minus", "", "Not in this game", Go(without)));
		list.rows.push_back(std::move(r));
	}
	list.total = int32_t(list.rows.size());
	s.parts.push_back(std::move(list));

	/* Does this go together? */
	std::vector<AddOnProblem> problems;
	const std::vector<UsedAddOn> chosen = Used(shelf, ask, all);
	if (!chosen.empty() && !MakeCatalog(chosen, problems)) {
		Part wrong;
		for (size_t i = 0; i < std::min<size_t>(problems.size(), 5); i++) { wrong.rows.push_back(Sentence((problems[i].addon.empty() ? "" : problems[i].addon + ": ") + problems[i].text, Tone::Bad)); wrong.rows.back().cells[0].icon = "Warning"; }
		std::vector<UsedAddOn> order = chosen;
		PutInOrder(order);
		std::vector<AddOnProblem> rest;
		if (MakeCatalog(order, rest)) {
			Ask better = ask;
			better.picked.clear();
			for (const UsedAddOn &u : order) for (size_t i : used) if (shelf.addons[i] == u.text && std::find(better.picked.begin(), better.picked.end(), uint64_t(i)) == better.picked.end()) { better.picked.push_back(i); break; }
			wrong.buttons.push_back(Press(4, "Sort", "Put in order", "Put what is needed first", Go(better)));
		}
		wrong.title = "This does not work together";
		s.parts.push_back(std::move(wrong));
	}
	/* Their own settings. */
	int32_t id = 100;
	for (size_t i : used) if (all[i].ok && !all[i].addon.options.empty()) {
		Part options;
		options.kind = Part::Kind::Buttons; options.title = all[i].addon.name;
		for (size_t o = 0; o < all[i].addon.options.size(); o++) {
			const AddOn::Option &op = all[i].addon.options[o];
			const int32_t v = std::clamp(OptionOf(ask, i, o, op.normal), op.least, op.most);
			const std::string text = op.name.empty() ? op.key : op.name;
			if (op.least == 0 && op.most == 1) { Button b = Press(id++, "", text, text, Go(WithOption(ask, i, o, !v))); b.pressed = v != 0; b.icon = v ? "Check" : ""; options.buttons.push_back(b); continue; }
			Input in;
			in.need = Need::Number; in.question = text; in.number = v; in.least = op.least; in.most = op.most; in.step = std::max(1, op.step);
			Button b = Press(id++, "Settings", text + ": " + Count(v), text, in, [ask, i, o](const Given &g) { return Go(WithOption(ask, i, o, int32_t(g.number))); });
			b.pressed = v != op.normal;
			options.buttons.push_back(b);
		}
		s.parts.push_back(std::move(options));
	}

	Part shelf_list;
	Columns(shelf_list, false);
	shelf_list.title = "On this computer"; shelf_list.empty = all.empty() ? "No add-ons were found. Put each one in a folder of its own, with its addon.txt." : "No other add-ons.";
	std::vector<Row> rows;
	for (size_t i = 0; i < all.size(); i++) {
		if (std::find(used.begin(), used.end(), i) != used.end() && all[i].ok) continue;
		const AddOn &a = all[i].addon;
		if (!Found(a.name + " " + a.key + " " + a.maker + " " + Brings(a), ask.find)) continue;
		Row r = Card(a, i + 1);
		Ask with = ask;
		with.picked.assign(used.begin(), used.end());
		with.picked.push_back(i);
		Button add = Press(1, "Plus", "", "Use it in the new game", Go(with));
		if (!all[i].ok) { r.cells[1] = Say(all[i].problems.empty() ? "It can't be read." : "Line " + std::to_string(all[i].problems[0].line) + ": " + all[i].problems[0].text, Tone::Bad); if (r.cells[0].text.empty()) r.cells[0].text = "Without a name"; }
		r.buttons.push_back(Grey(add, all[i].ok ? "" : "There is a fault in its text."));
		rows.push_back(std::move(r));
	}
	shelf_list.total = int32_t(rows.size());
	shelf_list.from = s.from = std::clamp(ask.from, 0, std::max(0, shelf_list.total - std::max(1, ask.count)));
	for (int32_t i = shelf_list.from; i < std::min(shelf_list.total, shelf_list.from + std::max(1, ask.count)); i++) shelf_list.rows.push_back(std::move(rows[size_t(i)]));
	s.parts.push_back(std::move(shelf_list));
	return s;
}

Sheet MakeUsedAddOns(const World &, const Ask &ask)
{
	const Catalog &all = Goods();
	Sheet s;
	s.title = "Add-ons of this game"; s.icon = "Addons"; s.company = ask.company;
	Part list;
	Columns(list, true);
	list.empty = "This game has no add-ons.";
	for (const AddOn &a : all.addons) list.rows.push_back(Card(a, list.rows.size() + 1));
	list.total = int32_t(list.rows.size());
	s.parts.push_back(std::move(list));
	Part words;
	words.rows.push_back(Sentence("Add-ons are chosen before a game begins, and stay as they are.", Tone::Dim));
	if (finds_on_web) words.buttons.push_back(FindMore(ask, 5, FindKind::AddOn));
	s.parts.push_back(std::move(words));
	/* For makers. */
	if (!all.log.empty()) {
		Part log;
		log.kind = Part::Kind::Table; log.title = "What they brought and changed";
		log.columns.resize(1);
		log.columns[0].grows = true;
		log.total = int32_t(all.log.size());
		log.from = s.from = std::clamp(ask.from, 0, std::max(0, log.total - std::max(1, ask.count)));
		for (int32_t i = log.from; i < std::min(log.total, log.from + std::max(1, ask.count)); i++) { Row r; r.key = uint64_t(i) + 1; r.cells = {Say(all.log[size_t(i)], Tone::Dim)}; log.rows.push_back(std::move(r)); }
		s.parts.push_back(std::move(log));
	}
	return s;
}

/* ---------------------------------------------------------------- Languages */

Sheet MakeLanguages(const Shelf &shelf, const Ask &ask)
{
	Sheet s;
	s.title = "Language"; s.icon = "Language";
	size_t most = 1;
	for (const Language &l : shelf.languages) most = std::max(most, l.Size());
	Part list;
	list.kind = Part::Kind::Table;
	list.columns.resize(3);
	list.columns[0].title = "Language"; list.columns[0].grows = true;
	list.columns[1].title = "By"; list.columns[1].widest = "Somebody";
	list.columns[2].title = "Sentences"; list.columns[2].widest = "10,000"; list.columns[2].right = true;
	auto add = [&](uint32_t n, const std::string &name, const std::string &maker, Cell size) {
		Row r;
		r.key = uint64_t(n) + 1; r.picked = ask.about == n;
		Cell c = Say(name);
		c.icon = r.picked ? "Check" : "Language";
		r.cells = {c, Say(maker, Tone::Dim), std::move(size)};
		Ask then = ask;
		then.about = n;
		r.act = Go(then);
		list.rows.push_back(std::move(r));
	};
	add(0, "English", "Riverfold", Say("All"));
	for (size_t i = 0; i < shelf.languages.size(); i++) {
		const Language &l = shelf.languages[i];
		Cell size = Number(double(l.Size()), Measure::Count);
		size.share = double(l.Size()) / double(most);
		add(uint32_t(i) + 1, l.name.empty() ? l.key : l.name, l.maker, size);
	}
	list.total = int32_t(list.rows.size());
	s.parts.push_back(std::move(list));
	Part words;
	words.rows.push_back(Sentence("What is not translated stays in English. Players with other languages can play together.", Tone::Dim));
	s.parts.push_back(std::move(words));
	return s;
}

/* ---------------------------------------------------------------- All of them */

Sheet MenuSettings(const Shelf &shelf, const Ask &ask); // settings.cpp

Sheet Make(const Shelf &shelf, const Ask &ask)
{
	Sheet s;
	switch (ask.window) {
		case Window::Settings: s = MenuSettings(shelf, ask); break;
		case Window::AddOns: s = MenuAddOns(shelf, ask); break;
		case Window::Languages: s = MakeLanguages(shelf, ask); break;
		case Window::Music: s = MakeMusic(ask); break;
		case Window::Keys: s = MakeKeys(ask); break;
		case Window::Help: s = MakeHelp(nullptr, ask); break;
		case Window::NewGame: s = MakeNewGame(shelf, ask); break;
		case Window::Reports: s = MakeReports(shelf, ask); break;
		case Window::Medals: s = MakeMedals(shelf, ask); break;
		case Window::Credits: s = MakeCredits(ask); break;
		case Window::Scores: s = MakeScores(shelf, ask); break;
		default: s.gone = true;
	}
	/* In a game these three lie beside its own windows. The others here are about the next game. */
	if (shelf.menu || ask.window == Window::Languages || ask.window == Window::Credits || ask.window == Window::Scores) s.pages = PagesOf(ask, s, shelf.menu);
	return Finish(std::move(s), ask);
}

/** All that is about the game and not about the company. Where the player looks for "save" and "stop". */
static Sheet MakeGame(const World &, const Ask &ask)
{
	static const Taste USUAL;
	const Taste &likes = ask.taste ? *ask.taste : USUAL;
	Sheet s;
	s.title = "Game"; s.icon = "Game"; s.company = ask.company;
	auto at = [](Start what) { Act a; a.start_at = what; return a; };
	auto open = [&](Window w) { return Go(Open(ask, w)); };
	auto part = [&](const char *title) -> Part & { Part p; p.kind = Part::Kind::Buttons; p.title = title; s.parts.push_back(std::move(p)); return s.parts.back(); };
	Part &saves = part("Saved games");
	saves.buttons = {Press(1, "Save", "Save now", "Named after your company and the day", at(Start::Save)), Press(2, "Load", "All saved games", "Open one, or save under a name of your own", at(Start::Saves)),
		Press(3, "Play", "New game", "Another world", at(Start::New)), Press(4, "Home", "Main menu", "Stop playing. This game is saved first", at(Start::Menu))};
	saves.buttons[0].shape = Shape::Main;
	if (const std::string save = KeyText(likes, Deed::Save), load = KeyText(likes, Deed::Load); !save.empty() && !load.empty()) { Part keys; keys.rows.push_back(Sentence(save + " saves quickly and " + load + " brings that one back.", Tone::Dim)); s.parts.push_back(std::move(keys)); }
	Part &game = part("This game");
	game.buttons = {Press(10, "Goals", "Goals", "What there is to reach, and the story", open(Window::Story)), Press(11, "Rivals", "Rivals", "Companies that the computer leads", open(Window::Rivals)), Press(12, "Host", "Play together", "With friends: who is here, and the chat", open(Window::Play)),
		Press(13, "Edit", "More tools", "All tools to build with", open(Window::Tools))};
	KeyOn(game.buttons[0], ask, Deed::Goals); KeyOn(game.buttons[3], ask, Deed::AllTools);
	part("Make your own").buttons = {Press(20, "Design", "Creative", "Build without limits", open(Window::Creative)), Press(21, "Story", "Scenario editor", "Make a scenario of this game", open(Window::Scenario)),
		Press(22, "List", "Scripts", "Stories and rivals that players wrote", open(Window::Scripts)), Press(23, "Addons", "Add-ons", "What this game was begun with", open(Window::AddOns))};
	if (Makers(ask)) {
		Part &makers = part("For makers");
		makers.buttons = {Press(30, "Keyboard", "Console", "Commands, and what the game says about itself", at(Start::Console)), Press(31, "Search", "Inspector", "All that the game knows about one thing", at(Start::Inspect))};
		KeyOn(makers.buttons[0], ask, Deed::Console); KeyOn(makers.buttons[1], ask, Deed::Inspect);
	}
	return s;
}

const std::vector<Maker> &GameWindows()
{
	static const std::vector<Maker> LIST = {
		{Window::Game, "Game", MakeGame, false},
		{Window::Settings, "Settings", MakeSettings, false},
		{Window::Here, "What is here?", MakeHere, true},
		{Window::Story, "Goals", MakeStory, false},
		{Window::Page, "Page", MakePage, false},
		{Window::Scripts, "Written by players", MakeScripts, false},
		{Window::Rivals, "Rivals", MakeRivals, false},
		{Window::Scenario, "Scenario", MakeScenario, false},
		{Window::GoalMaker, "Goal", MakeGoalMaker, false},
		{Window::PageMaker, "Page of a story", MakePageMaker, false},
		{Window::AddOns, "Add-ons", MakeUsedAddOns, false},
		{Window::Creative, "Creative", MakeCreative, false},
	};
	return LIST;
}

} // namespace rvui
