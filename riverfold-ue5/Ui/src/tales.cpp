// Riverfold: the window to choose a scenario and start it: those of the game, which are made by code, and the player's own, which are saved games.
#include "rvui/lessons.h"
#include "rvui/style.h"
#include "rv/safe.h"
#include "rv/tales.h"
#include <algorithm>

namespace rvui {

using namespace rv;

static NewWorld WorldFor(const Scenario &scenario)
{
	NewWorld n;
	n.opens = Window::Story;
	n.make = [&scenario](const Parallel &parallel) { return GameOf(scenario, parallel); }; // The list of scenarios stays as long as the program.
	n.then = [&scenario](World &w, const Parallel &parallel) {
		std::string wrong;
		for (const Command &c : StoryOf(scenario, w)) if (const Result r = w.Do(c, parallel); !r.ok && wrong.empty()) wrong = r.message;
		return wrong;
	};
	return n;
}

/** The player's own, and those from others: saved games with this name. See Keep::What::Scenario. */
static bool IsTale(const SavedGame &s) { return s.file.starts_with("Scenario "); }

Sheet GameLoop::MakeTales(const Ask &ask)
{
	static constexpr const char *LANDS[] = {"Mild", "North", "South", "Toy world"}, *LEVELS[] = {"Easy", "Normal", "Hard"};
	static_assert(std::size(LANDS) == size_t(Climate::COUNT));
	Sheet s;
	s.title = "Scenarios"; s.icon = "Goals";
	const std::vector<Scenario> &all = Scenarios();
	Part tiles;
	tiles.kind = Part::Kind::Buttons;
	for (size_t i = 0; i < all.size(); i++) {
		Ask one = ask;
		one.about = uint32_t(i) + 1; one.picked.clear();
		Button b = Press(10 + int32_t(i), "Goals", all[i].title, all[i].goal, Go(one));
		static std::vector<std::string> names; // Button::picture is the name of a picture, and points to it.
		if (names.empty()) for (const Scenario &x : all) names.push_back(std::string("Tale") + x.key);
		b.picture = names[i].c_str(); b.pressed = ask.about == one.about && ask.picked.empty();
		tiles.buttons.push_back(std::move(b));
	}
	s.parts.push_back(std::move(tiles));
	if (ask.about && ask.about <= all.size() && ask.picked.empty()) {
		const Scenario &x = all[ask.about - 1];
		Part about, facts, go;
		about.title = x.title; about.rows.push_back(Sentence(x.about));
		facts.kind = Part::Kind::Facts;
		facts.rows = {Fact("Goal", Say(x.goal)), Fact("Begins in", Say(std::to_string(x.year))), Fact("Land", Say(LANDS[std::min(size_t(x.climate), std::size(LANDS) - 1)])), Fact("Difficulty", Say(LEVELS[std::clamp(int(x.level), 1, 3) - 1]))};
		go.kind = Part::Kind::Buttons;
		go.buttons.push_back(this->Begins(2, "Begin this scenario", [&x] { return WorldFor(x); }));
		for (Part *p : {&about, &facts, &go}) s.parts.push_back(std::move(*p));
	}

	/* Those of the player. A scenario can come from outside while the game runs. */
	std::error_code error;
	if (!this->writing && std::filesystem::last_write_time(this->setup.saves, error) != this->looked && !error) this->Read();
	Part own;
	own.kind = Part::Kind::Table; own.title = "Your own, and those from others";
	own.empty = "None yet. In a game, Goals has an editor that makes a scenario of it.";
	own.columns.resize(2);
	own.columns[0].title = "Name"; own.columns[0].grows = true; own.columns[1].title = "Begins in"; own.columns[1].widest = "30 Sep 1955";
	const SavedGame *chosen = nullptr;
	for (const SavedGame &g : this->saves) if (IsTale(g)) {
		Row r;
		r.key = KeyOf(g.file); r.picked = Picked(ask, r.key);
		if (r.picked) chosen = &g;
		Cell name = Say(Cut(g.card.name.starts_with("Scenario ") ? g.card.name : g.file, 9), g.problem.empty() ? Tone::Normal : Tone::Bad);
		name.icon = g.problem.empty() ? "Goals" : "Warning"; name.tip = g.problem;
		r.cells = {std::move(name), Say(g.problem.empty() ? std::to_string(DateOf(g.card.day).year) : "")};
		Ask one = ask;
		one.about = 0; one.picked = {r.key};
		r.act = Go(one);
		own.rows.push_back(std::move(r));
	}
	own.total = int32_t(own.rows.size());
	s.parts.push_back(std::move(own));
	if (!chosen) return s;
	if (!chosen->card.picture.empty()) { Part shot; Row r; Cell c; c.picture = true; c.key = KeyOf(chosen->file); r.cells = {c}; shot.rows.push_back(r); s.parts.push_back(std::move(shot)); }
	Part go;
	go.kind = Part::Kind::Buttons;
	Act load;
	load.close = true;
	load.run = [this, file = chosen->file] { this->Load(file); return std::string(); };
	Button b = Press(3, "Start", "Begin this scenario", "It opens as it was made. Your game gets a name of its own when you save it", load);
	b.shape = Shape::Main;
	go.buttons.push_back(Grey(std::move(b), chosen->problem));
	s.parts.push_back(std::move(go));
	return s;
}

} // namespace rvui
