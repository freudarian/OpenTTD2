// Riverfold: the console for makers.
#include "garage.h"
#include "knobs.h"
#include "rvui/console.h"
#include "rvui/field.h"
#include "rvui/makers.h"
#include "rvui/style.h"
#include "rv/addon.h"
#include "rv/archive.h"
#include "rv/property.h"
#include "rv/script.h"
#include <algorithm>
#include <cmath>

namespace rvui {

using namespace rv;

/* ---------------------------------------------------------------- Lines */

void Console::Tell(Voice voice, const std::string &text)
{
	size_t from = 0;
	while (from <= text.size()) {
		size_t end = text.find('\n', from);
		if (end == std::string::npos) end = text.size();
		std::string line = ShortText(rv::Cut(text, from, end - from), LONGEST);
		from = end + 1;
		if (line.empty() && from > text.size() && this->lines.size()) break; // The end of the last line.
		if (this->logs && this->unsaved.size() + line.size() < UNSAVED) this->unsaved += line + "\n";
		this->lines.push_back({std::move(line), voice});
		if (this->lines.size() > MOST) this->lines.pop_front();
		if (this->up) this->up = std::min(this->up + 1, this->lines.size() - 1); // Who reads older lines stays there.
	}
	this->stamp++;
}
std::string Console::Fresh() { std::string out; out.swap(this->unsaved); return out; }

void Console::Watch(const World &world)
{
	std::map<uint32_t, std::vector<std::string>> now;
	for (auto &[id, s] : world.Written().all) {
		std::vector<std::string> &mine = now[id];
		for (const Script::Note &n : s.notes) mine.push_back(Date(n.day) + ", script " + std::to_string(id) + (n.line ? ", line " + std::to_string(n.line) : "") + ": " + n.text);
		if (!this->watched) continue;
		/* The old notes fall off at the front, and the new ones come at the end. */
		auto before = this->noted.find(id);
		size_t fresh = 0;
		if (before != this->noted.end()) for (size_t drop = 0; drop <= before->second.size(); drop++) {
			const size_t left = before->second.size() - drop;
			if (left <= mine.size() && std::equal(mine.begin(), mine.begin() + ptrdiff_t(left), before->second.begin() + ptrdiff_t(drop))) { fresh = left; break; }
		}
		for (size_t i = fresh; i < mine.size(); i++) this->Tell(Voice::Game, mine[i]);
	}
	this->noted = std::move(now);
	this->watched = true;
}

/* ---------------------------------------------------------------- Typing */

void Console::Put(char32_t letter)
{
	Input in;
	in.need = Need::Text;
	Field f;
	f.text = this->field.text;
	f.Put(in, letter);
	this->field.text = f.text;
	this->at = 0; this->up = 0;
	this->stamp++;
}
void Console::Press(Key key)
{
	const size_t step = std::max<size_t>(this->page > 2 ? this->page - 2 : 1, 1);
	if (this->secret && (key == Key::Earlier || key == Key::Later || key == Key::Finish)) return;
	switch (key) {
		case Key::Earlier:
			if (this->at >= this->past.size()) return;
			if (!this->at) this->draft = this->field.text;
			this->at++; this->field.text = this->past[this->past.size() - this->at];
			break;
		case Key::Later:
			if (!this->at) return;
			this->at--; this->field.text = this->at ? this->past[this->past.size() - this->at] : this->draft;
			break;
		case Key::PageUp: this->up = std::min(this->up + step, this->lines.size() > this->page ? this->lines.size() - this->page : 0); break;
		case Key::PageDown: this->up -= std::min(this->up, step); break;
		case Key::Oldest: this->up = this->lines.size() > this->page ? this->lines.size() - this->page : 0; break;
		case Key::Newest: this->up = 0; break;
		case Key::Finish: {
			std::string &t = this->field.text;
			if (t.empty() || t.find(' ') != std::string::npos) return;
			std::vector<std::string> fit;
			for (const Command &c : Commands()) if (std::string(c.word).starts_with(Lower(t))) fit.push_back(c.word);
			if (fit.size() == 1) t = fit[0] + " ";
			else if (!fit.empty()) { std::string all; for (const std::string &f : fit) all += (all.empty() ? "" : ", ") + f; this->Say(all); }
			break;
		}
		default: return;
	}
	this->stamp++;
}
std::string Console::Enter()
{
	std::string line;
	line.swap(this->field.text);
	this->at = 0; this->up = 0; this->draft.clear();
	if (this->secret) { this->stamp++; return line; }
	if (const std::vector<std::string> w = Words(line); w.size() > 2 && Lower(w[0]) == "server" && Lower(w[1]) == "password") {
		/* Somebody typed it behind the word. */
		this->Tell(Voice::Typed, "> server password");
		return "server password";
	}
	if (!line.empty()) {
		this->Tell(Voice::Typed, "> " + line);
		if (this->past.empty() || this->past.back() != line) this->past.push_back(line);
		if (this->past.size() > PAST) this->past.pop_front();
	}
	this->stamp++;
	return line;
}
std::vector<std::string> Console::Words(const std::string &line)
{
	std::vector<std::string> out;
	bool quoted = false, word = false;
	for (const char c : line) {
		if (c == '"') { quoted = !quoted; if (!word) out.push_back(""); word = true; continue; }
		if (!quoted && (c == ' ' || c == '\t')) { word = false; continue; }
		if (!word) out.push_back("");
		word = true;
		out.back() += c;
	}
	return out;
}

/* ---------------------------------------------------------------- Commands */

const std::vector<Console::Command> &Console::Commands()
{
	static const std::vector<Command> ALL = {
		{"help", "help, or help with the name of a command", "All commands, or how to use one"},
		{"version", "version", "The version of the game"},
		{"addons", "addons, or addons log", "The add-ons of this game with their versions. With log: what each one brought and changed"},
		{"describe", "describe train kestrel", "A thing in the words of an add-on, to copy and to change. Without its key: all keys of that kind"},
		{"day", "day", "The day, and how long this game has been going on"},
		{"map", "map", "The number for chance and the size of the map, to make the same one again"},
		{"settings", "settings, or settings with a word", "The settings of this game, or only those with that word"},
		{"companies", "companies", "All companies: money, loan, worth and vehicles"},
		{"players", "players", "Who plays along"},
		{"find", "find \"a name\"", "Everything that is called so, with its number"},
		{"go", "go \"a name\", or go 1200 -350", "Moves the camera to a town, station, industry or vehicle, or to a place in metres"},
		{"inspect", "inspect \"a name\", or inspect 1200 -350", "Opens the inspector for a thing with that name, or for what lies at a place"},
		{"picture", "picture screen, picture clean, picture map or picture heights", "Takes a picture: with windows, without them, the whole land from above, or its heights"},
		{"notes", "notes", "What the stories and rivals that players wrote have noted"},
		{"speed", "speed", "Opens a window that tells how long each part of the game takes"},
		{"server", "server password, and then server help", "Looks after the server that you play on. With the password of its managers"},
		{"log", "log on or log off", "Writes everything here to a file too"},
		{"clear", "clear", "Wipes this panel"},
		{"close", "close", "Closes this panel"},
	};
	return ALL;
}

namespace {

/** Something with a name. */
struct Known { std::string name, what; Ask ask; Vec2 p; };

std::vector<Known> NamesOf(const World &w, const Ask &ask)
{
	std::vector<Known> all;
	auto add = [&](const std::string &name, const char *what, Sort sort, uint32_t id, Vec2 p) { if (!name.empty()) all.push_back({name, what, InspectOf(ask, sort, id), p}); };
	for (auto &[id, t] : w.Cities()->list) add(t.name, "town", Sort::Town, id, t.Centre());
	for (auto &[id, s] : w.Stops()->all) if (!s.part_of) add(s.name, "station", Sort::Station, id, {s.x / 1000.0, s.y / 1000.0});
	for (auto &[id, i] : w.Money()->industries) if (!i.gone && i.site) add(i.name, "industry", Sort::Industry, id, i.site->Middle());
	for (auto &[id, d] : w.Rail()->Plan()->depots) add(d.name, "train depot", Sort::Depot, id, d.p.XY());
	for (auto &[id, d] : w.Rail()->Plan()->waypoints) if (const Edge *e = w.Net()->GetEdge(d.edge)) add(d.name, "waypoint", Sort::Waypoint, id, e->path.At(d.s));
	for (auto &[id, d] : w.Roads()->Plan()->yards) add(d.name, "road depot", Sort::Yard, id, d.p.XY());
	for (auto &[id, d] : w.Fleet()->Harbour()->yards) add(d.name, "shipyard", Sort::Shipyard, id, d.p);
	for (auto &[id, d] : w.Fleet()->Harbour()->buoys) add(d.name, "buoy", Sort::Buoy, id, d.p);
	const std::pair<Kind, Sort> kinds[] = {{Kind::Train, Sort::Train}, {Kind::Road, Sort::Road}, {Kind::Ship, Sort::Ship}, {Kind::Plane, Sort::Plane}};
	for (auto &[kind, sort] : kinds) Each(w, kind, 0, [&, sort = sort](Kind k, const Unit &u) { add(u.name, Word(k), sort, u.id, PlaceOf(w, k, u)); });
	for (auto &[id, c] : w.Money()->companies) if (c.head.built) add(c.name, "company", Sort::Company, id, {c.head.x / 1000.0, c.head.y / 1000.0});
	return all;
}
/** Those that fit best: exactly this name, or else that begin with it, or else with it somewhere. */
std::vector<Known> BestFit(const World &w, const Ask &ask, const std::string &name)
{
	const std::string want = Lower(name);
	std::vector<Known> fit[3];
	for (Known &k : NamesOf(w, ask)) {
		const std::string is = Lower(k.name);
		if (is == want) fit[0].push_back(std::move(k)); else if (is.starts_with(want)) fit[1].push_back(std::move(k)); else if (is.find(want) != std::string::npos) fit[2].push_back(std::move(k));
	}
	return fit[0].size() ? fit[0] : fit[1].size() ? fit[1] : fit[2];
}
bool Metres(const std::string &text, double &out)
{
	size_t i = text.size() && text[0] == '-' ? 1 : 0;
	if (i >= text.size() || text.size() > 9) return false;
	for (; i < text.size(); i++) if (text[i] < '0' || text[i] > '9') return false;
	out = double(NumberIn(text));
	return true;
}
std::string Joined(const std::vector<std::string> &words, size_t from) { std::string s; for (size_t i = from; i < words.size(); i++) s += (i > from ? " " : "") + words[i]; return s; }

} // namespace

Act Console::Run(const World &w, const Ask &ask, const std::string &line)
{
	Act act;
	if (this->secret) {
		this->secret = false;
		if (this->server) act.run = [to = this->server, line] { return to(line, true); };
		return act;
	}
	const std::vector<std::string> words = Words(line);
	if (words.empty()) return act;
	const std::string word = Lower(words[0]);
	const Command *c = nullptr;
	for (const Command &x : Commands()) if (word == x.word) c = &x;
	if (!c) {
		std::string near;
		for (const Command &x : Commands()) if (std::string(x.word).starts_with(word.substr(0, 2))) near += (near.empty() ? "" : " or ") + std::string(x.word);
		this->Say("There is no command \"" + words[0] + "\"." + (near.empty() ? "" : " Did you mean " + near + "?") + " Type help to see them all.", Voice::Warning);
		return act;
	}
	const size_t more = words.size() - 1;
	const std::string rest = Joined(words, 1), low = Lower(rest);
	auto say = [&](const std::string &text, Voice voice = Voice::Answer) { this->Say(Written(ask, text), voice); };

	if (word == "help") {
		if (more) {
			for (const Command &x : Commands()) if (low == x.word) { this->Say(std::string(x.word) + ": " + x.help + "."); this->Say(std::string("Use it like this: ") + x.use); return act; }
			this->Say("There is no command \"" + rest + "\". Type help to see them all.", Voice::Warning);
			return act;
		}
		for (const Command &x : Commands()) this->Say(std::string(x.word) + ": " + x.help);
		this->Say("Put a name with spaces between \" and \". The arrows bring back what you typed, Page Up and Page Down show older lines.");
		return act;
	}
	if (word == "version") { this->Say(this->version.empty() ? "Riverfold" : this->version); return act; }
	if (word == "server") {
		if (!more) { this->Usage(*c); return act; }
		if (low == "password") { this->secret = true; this->Say("Type the password of the managers now. It is not shown."); return act; }
		size_t at = 0;
		while (at < line.size() && (line[at] == ' ' || line[at] == '\t')) at++;
		at = line.find_first_of(" \t", at); // The rest as it is: its " are for the server.
		if (this->server && at != std::string::npos) act.run = [to = this->server, text = Cut(line, at + 1)] { return to(text, false); };
		return act;
	}
	if (word == "clear") { this->lines.clear(); this->up = 0; this->stamp++; return act; }
	if (word == "close") { this->open = false; this->stamp++; return act; }
	if (word == "log") {
		if (low != "on" && low != "off") { this->Usage(*c); return act; }
		if (low == "off") this->Say("Nothing goes to the file any more.");
		this->logs = low == "on";
		if (this->logs) this->Say("From now on everything here goes to a file too, on this computer only.");
		return act;
	}
	if (word == "addons") {
		const Catalog &all = Goods();
		if (low == "log") { for (const std::string &l : all.log) this->Say(l); if (all.log.empty()) this->Say("No add-on noted anything."); return act; }
		if (more) { this->Usage(*c); return act; }
		for (const AddOn &a : all.addons) this->Say(a.key + ", version " + std::to_string(a.version) + ": " + a.name + (a.maker.empty() ? "" : ", by " + a.maker) + (a.license.empty() ? "" : ", " + a.license));
		if (all.addons.empty()) this->Say("This game has no add-ons.");
		return act;
	}
	if (word == "describe") {
		int kind = -1;
		if (more) for (int i = 0; i < int(Good::COUNT); i++) if (Lower(words[1]) == WordOf(Good(i))) kind = i;
		if (kind < 0) { std::string kinds; for (int i = 0; i < int(Good::COUNT); i++) kinds += (i ? ", " : "") + std::string(WordOf(Good(i))); this->Usage(*c); this->Say("There are: " + kinds, Voice::Warning); return act; }
		if (more == 1) { std::string keys; for (const Origin &o : Goods().from[size_t(kind)]) if (!o.key.empty()) keys += (keys.empty() ? "" : ", ") + o.key; this->Say(keys.empty() ? "There are none." : keys); return act; }
		const std::string key = Joined(words, 2), text = Goods().Describe(Good(kind), Goods().Find(Good(kind), key));
		if (text.empty()) this->Say("There is no " + std::string(WordOf(Good(kind))) + " with the key \"" + key + "\".", Voice::Warning); else { this->Say(text); act.copy = text; act.done = "It is on the clipboard too."; }
		return act;
	}

	const Economy *e = w.Money();
	if (!e || !w.Map()) { this->Say("There is no game yet.", Voice::Warning); return act; }
	if (word == "players") {
		const std::vector<std::string> who = this->players ? this->players() : std::vector<std::string>();
		for (const std::string &p : who) this->Say(p);
		if (who.empty()) this->Say("You play alone.");
	} else if (word == "day") {
		say(Date(e->clock.calendar) + " on the calendar. The books are at " + Date(e->clock.day) + ".");
		this->Say("The game has gone on for " + Clock(int64_t(w.tick)) + " minutes at normal speed, that is " + Count(int64_t(w.tick)) + " steps.");
	} else if (word == "speed") {
		act = Go(Open(ask, Window::Speeds));
		this->Say("The window is open.");
	} else if (word == "map") {
		static const char *const CLIMATES[] = {"mild", "north", "south", "toys"};
		const MapChoices &m = w.Map()->Choices();
		this->Say("Number for chance: " + std::to_string(m.seed));
		say("Size: " + std::to_string(m.width) + " by " + std::to_string(m.depth) + " km, climate: " + CLIMATES[std::min<size_t>(size_t(m.climate), 3)] + ", first year: " + std::to_string(m.first_year) + (m.picture ? ", made from a picture" : ""));
		this->Say(Count(int64_t(w.Cities()->list.size())) + " towns, " + Count(int64_t(e->industries.size())) + " industries, " + Count(int64_t(w.Stops()->all.size())) + " stations.");
	} else if (word == "settings") {
		std::vector<const Knob *> fit;
		const std::vector<Knob> all = KnobsOf(&w, e->settings, w.Cities()->rules, ask);
		for (const Knob &k : all) { if (Lower(k.name) == low) { fit = {&k}; break; } if (Found(k.name, rest)) fit.push_back(&k); }
		if (fit.empty()) for (const Knob &k : all) if (Found(k.help, rest)) fit.push_back(&k);
		for (const Knob *k : fit) say(k->name + ": " + TextOf(*k, k->value) + (k->value != k->normal ? " (usual: " + TextOf(*k, k->normal) + ")" : ""), k->value != k->normal ? Voice::Good : Voice::Answer);
		if (fit.size() == 1) say(fit[0]->help);
		if (fit.empty()) this->Say("No setting has \"" + rest + "\" in its name.", Voice::Warning);
	} else if (word == "companies") {
		for (auto &[id, co] : e->companies) {
			const Facts f = w.FactsOf(id);
			std::string text = std::to_string(id) + ". " + co.name + " (" + Lower(PaintName(co.colours[0])) + (co.computer ? ", computer" : "") + "): " + Cash(co.cash) + ", loan " + Cash(co.loan) + ", worth " + Cash(rv::ValueOf(co, f));
			for (const Kind k : {Kind::Train, Kind::Road, Kind::Ship, Kind::Plane}) {
				int64_t many = 0;
				Each(w, k, id, [&](Kind, const Unit &) { many++; });
				text += ", " + Count(many) + " " + (k == Kind::Road ? many == 1 ? "road vehicle" : "road vehicles" : Word(k, many != 1));
			}
			say(text, co.cash < 0 ? Voice::Warning : Voice::Answer);
		}
	} else if (word == "find" || word == "go" || word == "inspect") {
		if (!more) {
			if (word == "inspect") act.go = InspectOf(ask, Sort::Nothing, 0); else this->Usage(*c);
			return act;
		}
		double x = 0, y = 0;
		if (more == 2 && word != "find" && Metres(words[1], x) && Metres(words[2], y)) {
			if (!w.Map()->Inside(x, y)) { this->Say("That lies beyond the map: it goes from " + std::to_string(-std::lround(w.Map()->Half().x)) + " to " + std::to_string(std::lround(w.Map()->Half().x)) + " and from " + std::to_string(-std::lround(w.Map()->Half().y)) + " to " + std::to_string(std::lround(w.Map()->Half().y)) + ".", Voice::Warning); return act; }
			if (word == "go") act.look = Look{{x, y}, 500}; else act.go = InspectAt(ask, {x, y});
			return act;
		}
		const std::vector<Known> fit = BestFit(w, ask, rest);
		if (fit.empty()) { this->Say("Nothing is called \"" + rest + "\".", Voice::Warning); return act; }
		if (word == "find") {
			static constexpr size_t SHOWN = 30;
			for (size_t i = 0; i < fit.size() && i < SHOWN; i++) this->Say(fit[i].name + ": " + fit[i].what + " " + std::to_string(fit[i].ask.about) + ", at " + std::to_string(std::lround(fit[i].p.x)) + " " + std::to_string(std::lround(fit[i].p.y)));
			if (fit.size() > SHOWN) this->Say("And " + Count(int64_t(fit.size() - SHOWN)) + " more.");
			return act;
		}
		this->Say(fit[0].name + ", " + fit[0].what + (fit.size() > 1 ? ". " + Count(int64_t(fit.size() - 1)) + " more have a name like that: use find to see them." : ""));
		if (word == "go") act.look = Look{fit[0].p, 500}; else act.go = fit[0].ask;
	} else if (word == "picture") {
		if (low == "screen") act.shoot = Shoot{Shoot::What::Screen, 1, 0};
		else if (low == "clean") act.shoot = Shoot{Shoot::What::Clean, 1, 0};
		else if (low == "map") act.shoot = Shoot{Shoot::What::Map, 1, std::max(0.5, std::max(w.Map()->Half().x, w.Map()->Half().y) * 2 / 16384)};
		else if (low == "heights") act.keep = Keep{Keep::What::Land, "My land", ""};
		else this->Usage(*c);
	} else if (word == "notes") {
		size_t many = 0;
		for (auto &[id, s] : w.Written().all) {
			this->Say("Script " + std::to_string(id) + (s.company ? ", for company " + std::to_string(s.company) : "") + (s.off ? ", switched off" : "") + ", " + Count(s.faults) + (s.faults == 1 ? " fault" : " faults"), s.off || s.faults ? Voice::Warning : Voice::Answer);
			for (const Script::Note &n : s.notes) this->Say("  " + Date(n.day) + (n.line ? ", line " + std::to_string(n.line) : "") + ": " + n.text, Voice::Game);
			many++;
		}
		if (!many) this->Say("This game has no scripts.");
	}
	return act;
}

/* ---------------------------------------------------------------- The panel */

Page ConsolePage(Console &console, const PageLook &look, Kit &kit)
{
	Page page;
	Pen pen(page, look, kit);
	static constexpr double LINE = 21, SIDE = 18, SIZE = 15, FOOT = 46;
	page.wide = look.wide; page.high = look.tall; page.top = 0; page.bottom = page.high;
	pen.Listen(Hit::What::Window, 0, 0, page.wide, page.high);
	pen.Skin(rv::art::Skin::Window, 0, 0, page.wide, page.high);
	const double foot = page.high - FOOT, wide = page.wide - 2 * SIDE;
	pen.Skin(rv::art::Skin::Field, SIDE - 6, foot, wide + 12, 34);
	/* The end of a long line is what somebody types at. */
	std::string typed = console.Typed();
	if (console.Secret()) { std::string dots; for (const char c : typed) if ((uint8_t(c) & 0xC0) != 0x80) dots += "\xE2\x80\xA2"; typed = dots; }
	while (typed.size() > 1 && pen.Wide(typed, 16) > wide - 30) { size_t n = 1; while (n < typed.size() && (uint8_t(typed[n]) & 0xC0) == 0x80) n++; typed.erase(0, n); }
	pen.Text(">", SIDE, foot + 17, 16, Ink::Gold, true);
	const double end = SIDE + 16 + pen.Text(typed, SIDE + 16, foot + 17, 16);
	if (look.caret) pen.Rule(end + 1, foot + 8, 2, 18, Ink::Gold);
	if (typed.empty()) pen.Text(pen.Say("Type help, or press the key again to close this"), SIDE + 24, foot + 17, SIZE, Ink::Soft);

	/* From the newest line up, until the panel is full. */
	static constexpr Ink INKS[] = {Ink::Ink, Ink::Soft, Ink::Soft, Ink::Good, Ink::Gold, Ink::Bad, Ink::Gold};
	static_assert(std::size(INKS) == size_t(Voice::COUNT));
	const auto &lines = console.Lines();
	double y = foot - 10;
	const size_t up = std::min(console.Up(), lines.empty() ? 0 : lines.size() - 1);
	if (up) { pen.Text(pen.Say("Older lines. Page Down goes back"), page.wide - SIDE, y - LINE / 2, SIZE - 1, Ink::Gold, false, 'r'); y -= LINE; }
	size_t shown = 0;
	for (size_t i = lines.size() - up; i-- > 0 && y - LINE >= 8; shown++) {
		const std::vector<std::string> parts = pen.Wrap(lines[i].text, wide, SIZE);
		for (size_t k = parts.size(); k-- > 0 && y - LINE >= 8; y -= LINE) pen.Text(parts[k], SIDE, y - LINE / 2, SIZE, INKS[size_t(lines[i].voice)], lines[i].voice == Voice::Typed);
		if (parts.empty()) y -= LINE;
	}
	console.page = std::max<size_t>(shown, 3);
	std::stable_sort(page.items.begin(), page.items.end(), [](const Element &a, const Element &b) { return a.layer != b.layer ? a.layer < b.layer : a.kind > Element::Kind::Rule ? b.kind > a.kind : b.kind > Element::Kind::Rule; });
	return page;
}

} // namespace rvui
