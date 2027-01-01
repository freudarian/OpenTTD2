// Riverfold: the window for saved games: load, save, another name, delete, and how often the game saves by itself.
#include "rvui/loop.h"
#include "rvui/style.h"
#include "rv/safe.h"
#include <algorithm>
#include <chrono>

namespace rvui {

using namespace rv;

uint64_t GameLoop::KeyOf(const std::string &file) { Hasher h; h(file); return h.hash ? h.hash : 1; }

/** How long ago, so that it needs no time zone. */
static std::string Ago(int64_t seconds)
{
	auto say = [](int64_t n, const char *one, const char *many) { return std::to_string(n) + (n == 1 ? one : many); };
	if (seconds < 60) return "just now"; // Also when the clock of the computer went back.
	if (seconds < 3600) return say(seconds / 60, " minute ago", " minutes ago");
	if (seconds < 86400) return say(seconds / 3600, " hour ago", " hours ago");
	if (seconds < 14 * 86400) return say(seconds / 86400, " day ago", " days ago");
	if (seconds < 60 * 86400) return say(seconds / (7 * 86400), " week ago", " weeks ago");
	if (seconds < 730 * 86400) return say(seconds / (30 * 86400), " month ago", " months ago");
	return say(seconds / (365 * 86400), " year ago", " years ago");
}
static std::string Played(uint64_t ticks)
{
	const uint64_t minutes = ticks / 1200;
	return minutes < 60 ? std::to_string(minutes) + " min" : std::to_string(minutes / 60) + " h " + std::to_string(minutes % 60) + " min";
}
static bool ByItself(const SavedGame &s) { return s.file.starts_with(std::string(GameLoop::AUTOSAVE) + "-") || s.file == GameLoop::LAST; }

const std::vector<uint8_t> *GameLoop::PictureOf(uint64_t key) const
{
	for (const SavedGame &s : this->saves) if (KeyOf(s.file) == key && !s.card.picture.empty()) return &s.card.picture;
	return nullptr;
}

Sheet GameLoop::Make(const Ask &ask)
{
	if (ask.window != Window::Saves && ask.window != Window::Lessons && ask.window != Window::Tales) return this->together.Make(ask);
	Sheet s = ask.window == Window::Lessons ? this->MakeLessons(ask) : ask.window == Window::Tales ? this->MakeTales(ask) : this->MakeSaves(ask);
	if (ask.taste) Dress(*ask.taste, s);
	s.stamp = DigestOf(s);
	return s;
}

Sheet GameLoop::MakeSaves(const Ask &ask)
{
	Sheet out;
	out.title = "Saved games"; out.icon = "Save";
	auto does = [](rv::SafeFunction<void()> what, bool close = false) { Act a; a.run = [what = std::move(what)] { what(); return std::string(); }; a.close = close; return a; };
	const bool own = this->Own();
	const std::string cannot = own ? "" : this->together.Is() == Together::Role::Guest ? "This game belongs to somebody else. Its host saves it." : "There is no game to save.";

	/* Save this game. */
	if (this->begun || this->together.Is() == Together::Role::Guest) {
		Part save;
		save.kind = Part::Kind::Buttons;
		Input in;
		in.need = Need::Text; in.question = "Under which name must it be saved?"; in.text = this->Called(); in.filled = true;
		Button b = Press(1, "Save", "Save this game", "Under a name of your own", in, [this, does](const Given &g) {
			if (this->Known(g.text)) { Act a; a.run = [] { return std::string("There is a saved game with this name. Choose it in the list, and save over it."); }; return a; }
			return does([this, name = g.text] { this->Save(name); });
		});
		b.shape = Shape::Main;
		save.buttons.push_back(Grey(std::move(b), cannot));
		out.parts.push_back(std::move(save));
	}

	/* The list. */
	Part list;
	list.kind = Part::Kind::Table;
	list.empty = this->saves.empty() ? "There are no saved games yet." : "No saved game has these letters.";
	list.columns = {Title(ask, 1, "Name", "A long name for a game", false, true), Title(ask, 2, "Company", "Evening Lines & Co"), Title(ask, 3, "Day", "30 Sep 1955", false, false, "The day in the game"), Title(ask, 4, "Saved", "10 minutes ago", false, false, "When it was written")};
	list.buttons.push_back(Search(2, ask, "Search in names, companies and add-ons"));
	list.buttons.push_back(Choice(3, ask, 0, "Filter", "Show", "Which games to show", {{0, "Save", "All"}, {1, "Person", "Saved by you"}, {2, "Clock", "Saved by itself"}}));
	std::vector<Item> items;
	std::map<uint64_t, const SavedGame *> known;
	for (const SavedGame &s : this->saves) {
		std::string words = s.card.name + " " + s.card.company;
		for (const auto &a : s.card.add_ons) words += " " + a.name;
		if (!Found(words, ask.find) || (ask.Filter(0) == 1 && ByItself(s)) || (ask.Filter(0) == 2 && !ByItself(s))) continue;
		const uint64_t key = KeyOf(s.file);
		known[key] = &s;
		items.push_back({key, ask.sort == 3 ? double(s.card.day) : ask.sort == 1 || ask.sort == 2 ? 0.0 : double(s.card.saved), Lower(ask.sort == 1 ? s.card.name : ask.sort == 2 ? s.card.company : "")});
	}
	Choose(items, ask, ask.sort ? ask.down : true, list);
	const int64_t now = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
	const std::string behind = this->Now() && !this->Touched() ? this->from : "";
	for (const Item &i : items) {
		const SavedGame &s = *rv::ItemOf(known, i.key);
		Row r;
		r.key = i.key;
		r.picked = Picked(ask, i.key);
		Cell name = Say(s.card.name, s.problem.empty() ? Tone::Normal : Tone::Bad);
		name.icon = !s.problem.empty() ? "Warning" : ByItself(s) ? "Clock" : s.file == QUICK ? "Fast" : "Save";
		name.tip = !s.problem.empty() ? s.problem : s.file == behind ? "This is the game of now" : "";
		if (!s.problem.empty()) r.cells = {name, Say(""), Say(""), Say(s.card.saved ? Ago(now - s.card.saved) : "", Tone::Dim)};
		else r.cells = {name, Say(s.card.company), Say(Date(s.card.day)), Say(Ago(now - s.card.saved), Tone::Dim)};
		Ask one = ask;
		one.picked = r.picked ? std::vector<uint64_t>{} : std::vector<uint64_t>{i.key};
		r.act = Go(one);
		list.rows.push_back(std::move(r));
	}
	out.from = list.from;
	out.parts.push_back(std::move(list));

	/* The one that was chosen. */
	for (const SavedGame &s : this->saves) if (Picked(ask, KeyOf(s.file))) {
		const std::string file = s.file, busy = this->InUse(file);
		Part facts;
		facts.kind = Part::Kind::Facts; facts.title = s.card.name;
		if (!s.card.picture.empty()) { Part shot; Row r; Cell c; c.picture = true; c.key = KeyOf(file); r.cells = {c}; shot.rows.push_back(r); out.parts.push_back(shot); }
		if (!s.problem.empty()) facts.rows.push_back(Fact("Can't be loaded", Say(s.problem, Tone::Bad)));
		else {
			if (!s.card.company.empty()) facts.rows.push_back(Fact("Company", Say(s.card.company)));
			facts.rows.push_back(Fact("Money", Say(Cash(s.card.cash), s.card.cash < 0 ? Tone::Bad : Tone::Normal)));
			facts.rows.push_back(Fact("Day", Say(Date(s.card.day))));
			facts.rows.push_back(Fact("Played", Say(Played(s.card.ticks))));
			facts.rows.push_back(Fact("Land", Say(std::to_string(s.card.width) + " x " + std::to_string(s.card.depth) + " km")));
			facts.rows.push_back(Fact("Towns", Say(Count(s.card.towns) + ", with " + Count(s.card.people) + " people")));
			for (const auto &a : s.card.add_ons) facts.rows.push_back(Fact("Add-on", Say(a.name + " " + a.version)));
			facts.rows.push_back(Fact("Saved", Say(Ago(now - s.card.saved))));
		}
		out.parts.push_back(std::move(facts));

		Part does_it;
		does_it.kind = Part::Kind::Buttons;
		Button load = Press(10, "Load", file == behind ? "Go on" : "Load", "Play this game", does([this, file] { this->Load(file); }, true));
		load.shape = Shape::Main;
		does_it.buttons.push_back(Grey(std::move(load), s.problem));
		Input over;
		over.need = Need::Sure; over.question = "Save the game of now in the place of \"" + s.card.name + "\"?";
		if (this->begun) does_it.buttons.push_back(Grey(Press(11, "Save", "Save over it", "The game of now comes in its place", over, [this, does, file](const Given &) { return does([this, file] { this->Over(file); }); }), !cannot.empty() ? cannot : busy));
		Input name;
		name.need = Need::Text; name.question = "What must it be called?"; name.text = s.card.name; name.filled = true;
		Button other = Press(12, "Edit", "Another name", ByItself(s) || file == QUICK ? "With a name of your own it is not overwritten any more" : "Change its name", name, [this, ask, file](const Given &g) {
			Act a;
			Ask none = ask;
			none.picked.clear();
			a.run = [this, file, name = g.text] { this->Rename(file, name); return std::string(); };
			a.go = none;
			return a;
		});
		does_it.buttons.push_back(Grey(std::move(other), !s.problem.empty() ? s.problem : busy));
		Input sure;
		sure.need = Need::Sure; sure.question = "Delete \"" + s.card.name + "\"? This can't be undone.";
		Button away = Press(13, "Bin", "Delete", "It is gone for good", sure, [this, ask, file](const Given &) {
			Act a;
			Ask none = ask;
			none.picked.clear();
			a.run = [this, file] { this->Remove(file); return std::string(); };
			a.go = none;
			return a;
		});
		away.shape = Shape::Danger;
		does_it.buttons.push_back(Grey(std::move(away), busy));
		out.parts.push_back(std::move(does_it));
		break;
	}

	/* By itself. */
	if (ask.taste) {
		Part self;
		self.kind = Part::Kind::Buttons; self.title = "Saving by itself";
		auto choice = [&](int32_t id, const char *icon, const std::string &text, const std::string &tip, const std::string &question, std::vector<Option> options, int32_t Taste::*what) {
			Input in;
			in.need = Need::Pick; in.question = question;
			for (Option &o : options) o.now = o.value == (*ask.taste).*what;
			in.options = std::move(options);
			self.buttons.push_back(Press(id, icon, text, tip, in, [taste = *ask.taste, what](const Given &g) { Act a; a.taste = taste; (*a.taste).*what = int32_t(g.number); return a; }));
		};
		const int32_t every = ask.taste->save_every, kept = ask.taste->save_slots;
		std::vector<Option> minutes;
		for (int m : {2, 5, 10, 15, 30, 60}) minutes.push_back({m, "Clock", "Every " + std::to_string(m) + " minutes"});
		minutes.push_back({0, "Close", "Only when you leave a game"});
		choice(20, "Clock", every ? "Every " + std::to_string(every) + " minutes" : "Only when you leave", "How often the game saves by itself while you play", "How often must the game save by itself?", minutes, &Taste::save_every);
		std::vector<Option> slots;
		for (int k : {1, 2, 3, 5, 10}) slots.push_back({k, "Save", k == 1 ? "The last one" : "The last " + std::to_string(k)});
		choice(21, "List", "Keep " + std::to_string(kept), "How many of these it keeps. The oldest one makes room", "How many must be kept?", slots, &Taste::save_slots);
		out.parts.push_back(std::move(self));
	}
	return out;
}

} // namespace rvui
