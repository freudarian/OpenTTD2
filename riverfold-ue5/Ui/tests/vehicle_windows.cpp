// Riverfold: tests of the windows for vehicles.
#include "look.h"
#include "rvui/vehicles.h"

namespace rvui {

/** The company with the most vehicles of a kind. */
static uint8_t Largest(const World &w, Kind kind)
{
	std::map<uint8_t, int> many;
	auto count = [&](Kind k, const auto &all) { if (kind == Kind::All || kind == k) for (auto &[id, u] : all) many[u.company]++; };
	count(Kind::Train, w.Rail()->trains); count(Kind::Road, w.Roads()->vehicles); count(Kind::Ship, w.Fleet()->ships); count(Kind::Plane, w.Air()->planes);
	uint8_t best = 1;
	for (auto &[c, n] : many) if (n > many[best]) best = c;
	return best;
}
static Ask For(const World &w, Window window, Kind kind) { Ask a; a.window = window; a.kind = uint8_t(kind); a.company = a.player = Largest(w, kind); return a; }


static Result Do(World &w, const Act &a) { Result r{true, "", {}, 0, 0, {}}; for (const Command &c : a.commands) { r = w.Do(c, Threads); if (!r.ok && !a.each) break; } return r; }
static const Button *Of(const Sheet &s, int32_t id) { for (const Part &p : s.parts) for (const Button &b : p.buttons) if (b.id == id) return &b; return nullptr; }
/** Presses a button of the window, and gives the Ask after it. */
static Ask Press(World &w, const Ask &ask, int32_t id, const Given &given = {}, const char *what = "")
{
	const Sheet s = Make(w, ask);
	const Button *b = Of(s, id);
	if (!b || !b->enabled) { Check(false, std::string(what) + ": " + (b ? b->why : "no such button")); return ask; }
	const Act a = b->Do(given);
	const Result r = Do(w, a);
	if (!r.ok) Check(false, std::string(what) + ": " + r.message);
	Ask next = a.go ? *a.go : ask;
	if (a.about_new) next.about = r.id;
	return next;
}

static void TestLook()
{
	auto w = Busy(3);
	auto look = [&](const Ask &a, const std::string &name, bool print = true) {
		const Sheet s = Make(*w, a);
		if (print) Show(s);
		Keep(s, name);
		const std::string bad = Wrong(s, a);
		Check(bad.empty() && !s.gone, name + " " + bad);
	};
	for (Kind k : {Kind::All, Kind::Train, Kind::Road, Kind::Ship, Kind::Plane}) {
		const std::string n = std::to_string(int(k));
		Ask a = For(*w, Window::Fleet, k);
		a.count = 6;
		look(a, "fleet" + n);
		a = For(*w, Window::Shed, k); a.count = 6;
		look(a, "sheds" + n);
		if (k == Kind::All) continue;
		for (auto [window, name] : {std::pair{Window::Groups, "groups"}, {Window::Replace, "replace"}, {Window::Models, "models"}}) { a.window = window; look(a, name + n); }
		const Sheet all = Make(*w, For(*w, Window::Shed, k));
		if (!all.parts[1].rows.empty()) { Ask shed = *all.parts[1].rows[0].act->go; look(shed, "shed" + n); shed.window = Window::Shop; shed.count = 8; look(shed, "shop" + n); }
		const Sheet fleet = Make(*w, For(*w, Window::Fleet, k));
		if (!fleet.parts[2].rows.empty()) { Ask one = *fleet.parts[2].rows[0].act->go; look(one, "vehicle" + n); one.window = Window::Times; look(one, "times" + n); }
	}
	/* What does not exist, and nonsense. */
	bool calm = true;
	for (int window = 0; window < 12; window++) for (int kind : {0, 1, 2, 3, 4, 5, 200}) for (uint32_t about : {0u, 1u, 999999u}) {
		Ask a;
		a.window = Window(window); a.kind = uint8_t(kind); a.about = about; a.other = about; a.sort = 99; a.from = -5; a.count = -1; a.filter = {99, -7, 12345, 77777, 9999, -1}; a.picked = {1, 5, ~0ull}; a.company = kind == 3 ? 77 : 2;
		const Sheet s = Make(*w, a);
		if (const std::string bad = Wrong(s, a); !bad.empty()) { calm = false; std::printf("     window %d kind %d about %u: %s\n", window, kind, about, bad.c_str()); }
	}
	Check(calm, "nonsense gives a window without mistakes, or none");
}

/** Clicks everywhere for a while. What a button can do must be allowed, and each window must stay well-formed. */
static void TestPress(int nature, int least)
{
	auto w = nature ? Busy(3, 1, 8, nature) : Busy(3);
	if (nature) Check(!w->Fleet()->ships.empty() || !w->Air()->planes.empty(), "there are ships or aircraft", double(w->Fleet()->ships.size() + w->Air()->planes.size()));
	const Parallel threads = Threads;
	Random random;
	random.state = 5;
	std::map<std::string, int> refused, wrong;
	std::map<std::string, int> pressed;
	int clicks = 0, commands = 0;
	std::array<Ask, 4> homes;
	for (int k = 0; k < 4; k++) homes[size_t(k)] = For(*w, Window::Fleet, nature == 5 && k < 3 ? Kind::Ship : nature == 6 && k < 3 ? Kind::Plane : Kind(k + 1));
	/* These can be found out only by trying: the rules look for a way first. */
	auto may = [](const std::string &m) { return m.find("finds no way") != std::string::npos || m.find("finds no hangar") != std::string::npos || m.find("cannot go back") != std::string::npos || m.find("name is used") != std::string::npos || m.find("has this name") != std::string::npos || m.find("no room to turn") != std::string::npos; };
	Ask ask = homes[0];
	const double start = Now();
	for (int n = 0; n < 6000 && Now() - start < 40000; n++) {
		if (random.Below(12) == 0) { ask = homes[random.Below(4)]; if (random.Below(3) == 0) ask.window = std::array{Window::Shed, Window::Groups, Window::Replace, Window::Models}[random.Below(4)]; }
		const Sheet s = Make(*w, ask);
		if (s.gone) { ask = s.back ? *s.back : homes[random.Below(4)]; continue; }
		if (const std::string bad = Wrong(s, ask); !bad.empty()) wrong[bad]++;
		/* All that can be clicked. */
		std::vector<const Act *> acts;
		std::vector<const Button *> buttons;
		for (const Part &p : s.parts) {
			for (const Button &b : p.buttons) if (b.enabled) buttons.push_back(&b);
			for (const Column &c : p.columns) if (c.act) acts.push_back(&*c.act);
			for (const Row &r : p.rows) { if (r.act) acts.push_back(&*r.act); for (const Button &b : r.buttons) if (b.enabled) buttons.push_back(&b); for (const Cell &c : r.cells) if (c.act) acts.push_back(&*c.act); }
		}
		Act act;
		std::string what;
		if (!acts.empty() && (buttons.empty() || random.Below(100) < 45)) { act = *acts[random.Below(uint32_t(acts.size()))]; what = "a cell in " + s.title; }
		else if (!buttons.empty()) {
			const Button &b = *buttons[random.Below(uint32_t(buttons.size()))];
			Given g;
			const Input &i = b.input;
			if (i.need == Need::Text) g.text = random.Below(3) == 0 && !i.filled ? "" : "Name " + std::to_string(random.Below(500));
			if (i.need == Need::Number) g.number = i.least + int64_t(random.Below(uint32_t(std::min<int64_t>((i.most - i.least) / i.step, 200)) + 1)) * i.step;
			if (i.need == Need::Pick) { const Option &o = i.options[random.Below(uint32_t(i.options.size()))]; if (!o.enabled) continue; g.number = o.value; }
			act = b.Do(g);
			what = b.tip;
			pressed[std::to_string(int(ask.window)) + "/" + std::to_string(b.id < 100 ? b.id : 100)]++;
		} else { ask = homes[0]; continue; }
		clicks++;
		Result last{true, "", {}, 0, 0, {}};
		for (const Command &c : act.commands) {
			commands++;
			last = w->Do(c, threads);
			if (!last.ok && !may(last.message)) refused[last.message + "   [" + what + "]"]++;
			if (!last.ok && !act.each) break;
		}
		if (act.go && last.ok) { ask = *act.go; if (act.about_new) ask.about = last.id; if (ask.window == Window::Orders) ask = homes[random.Below(4)]; }
		for (int i = 0; i < 6; i++) w->Step(&threads);
		w->changed.clear();
	}
	for (auto &[m, n] : refused) std::printf("     refused %d times: %s\n", n, m.c_str());
	for (auto &[m, n] : wrong) std::printf("     wrong %d times: %s\n", n, m.c_str());
	Check(clicks > 1500, "clicks", clicks);
	Check(commands > 300, "commands", commands);
	Check(refused.size() == 0, "what a button can do is allowed", double(refused.size()));
	Check(wrong.empty(), "all windows are well-formed", double(wrong.size()));
	Check(int(pressed.size()) > least, "different buttons", double(pressed.size()));
	std::string problem;
	Check(Unpack(Pack(*w->Freeze(), {}, 1, Threads), Threads, problem) != nullptr, "the game can still be saved and loaded " + problem);
}

/** A train is bought, taken apart and put together with clicks only. */
static void TestWagons()
{
	auto w = Busy(3);
	Ask shop = For(*w, Window::Shed, Kind::Train);
	const Sheet all = Make(*w, shop);
	Check(!all.parts[1].rows.empty(), "there is a depot for trains");
	if (all.parts[1].rows.empty()) return;
	const Ask shed = *all.parts[1].rows[0].act->go;
	shop = shed; shop.window = Window::Shop; shop.count = 100;
	auto choose = [&](Ask a, bool engine) {
		const Sheet s = Make(*w, a);
		for (const Row &r : s.parts[1].rows) if (TrainModels()[r.key].engine == engine && r.cells[0].tone == Tone::Normal && TrainModels()[r.key].partner < 0) return *r.act->go;
		Check(false, engine ? "an engine to buy" : "a wagon to buy");
		return a;
	};
	auto trains = [&] { std::vector<const RealTrain *> t; for (auto &[id, x] : w->Rail()->trains) if (x.company == shed.company && x.state == TrainState::InDepot && x.depot == shed.about && x.stopped) t.push_back(&x); return t; };
	const size_t before = trains().size();
	for (int k = 0; k < 2; k++) {
		Ask a = choose(shop, true);
		a = Press(*w, a, 10, {}, "add an engine");
		a = choose(a, false);
		for (int i = 0; i < 4; i++) a = Press(*w, a, 10, {}, "add a wagon");
		Check(Make(*w, a).parts[3].rows[0].cells.size() == 6, "the new train has five pieces in the shop");
		a = Press(*w, a, 11, {}, "buy the train");
		Check(a.window == Window::Shed && a.about == shed.about, "after buying the depot is shown");
	}
	auto now = trains();
	Check(now.size() == before + 2 && now.back()->cars.size() == 5, "two trains of five were bought", double(now.size() - before));
	if (now.size() < 2) return;
	const uint32_t one = now[now.size() - 2]->id, two = now.back()->id;
	Keep(Make(*w, shed), "depot");
	auto ids = [&](uint32_t t) { std::vector<uint32_t> out; auto i = w->Rail()->trains.find(t); if (i != w->Rail()->trains.end()) for (const RailCar &c : i->second.cars) out.push_back(c.id); return out; };
	auto row = [&](const Sheet &s, uint32_t t) -> const Row * { for (const Part &p : s.parts) if (p.kind == Part::Kind::Strip) for (const Row &r : p.rows) if (r.key == t) return &r; return nullptr; };
	auto pick = [&](Ask a, uint32_t t, uint32_t car) { const Sheet s = Make(*w, a); if (const Row *r = row(s, t)) for (const Cell &c : r->cells) if (!c.gap && c.key == car && c.act) return *c.act->go; Check(false, "the wagon can be chosen"); return a; };
	auto drop = [&](const Ask &a, uint32_t t, uint32_t car) { const Sheet s = Make(*w, a); if (const Row *r = row(s, t)) for (const Cell &c : r->cells) if (c.gap && c.key >> 32 == (car ? car : t)) { if (!c.act) { Check(false, "a gap: " + c.tip); return a; } const Result res = Do(*w, *c.act); Check(res.ok, "moved " + res.message); return *c.act->go; } Check(false, "there is a gap"); return a; };
	const std::vector<uint32_t> a1 = ids(one), a2 = ids(two);
	/* Two that do not stand beside each other, to between the first two of the other train. */
	Ask a = shed;
	a.count = 100;
	a = pick(pick(a, one, a1[1]), one, a1[3]);
	Check(a.picked.size() == 2, "two are chosen");
	a = drop(a, two, a2[1]);
	Check(a.picked.empty(), "and then nothing is chosen any more");
	Check(ids(one) == std::vector<uint32_t>{a1[0], a1[2], a1[4]} && ids(two) == std::vector<uint32_t>{a2[0], a1[1], a1[3], a2[1], a2[2], a2[3], a2[4]}, "two wagons went to the other train, in order");
	/* Within a train, from the front to the end and back over a chosen one. */
	a = drop(pick(a, two, a1[1]), two, 0);
	Check(ids(two) == std::vector<uint32_t>{a2[0], a1[3], a2[1], a2[2], a2[3], a2[4], a1[1]}, "one went to the end of its own train");
	a = drop(pick(pick(a, two, a2[1]), two, a2[3]), two, a2[2]);
	Check(ids(two) == std::vector<uint32_t>{a2[0], a1[3], a2[1], a2[3], a2[2], a2[4], a1[1]}, "two came together around another one");
	/* A new train from pieces of both. */
	a = pick(pick(pick(a, one, a1[0]), one, a1[4]), two, a2[4]);
	a = Press(*w, a, 20, {}, "a new train from both");
	bool there = false;
	for (const RealTrain *t : trains()) there |= ids(t->id) == std::vector<uint32_t>{a1[0], a1[4], a2[4]} || ids(t->id) == std::vector<uint32_t>{a2[4], a1[0], a1[4]};
	Check(there, "the chosen three are a train of their own now");
	Check(ids(one).size() + ids(two).size() == 7, "and the others stayed where they were");
	/* Too long: nothing happens, and it says why. */
	a = pick(a, one, ids(one)[0]);
	w->Do({shed.player, EconomyCommand{ChangeSetting{Setting::TrainLength, 40}}, shed.company}, Threads);
	const Sheet s = Make(*w, a);
	bool told = false;
	if (const Row *r = row(s, two)) for (const Cell &c : r->cells) told |= c.gap && !c.act && c.tip.find("too long") != std::string::npos;
	Check(told && w->Money()->settings[Setting::TrainLength] == 40, "a gap in a train that would be too long says so");
	/* Sell what is chosen. */
	const int64_t cash = w->Money()->companies.at(shed.company).cash;
	a = Press(*w, a, 23, {}, "sell a wagon");
	Check(ids(one).empty() && w->Money()->companies.at(shed.company).cash > cash, "the wagon was sold");
}

/** Thousands of vehicles. */
static void TestLarge()
{
	auto w = Busy(3);
	const uint8_t c = Largest(*w, Kind::Road);
	uint32_t like = 0;
	for (auto &[id, v] : w->Roads()->vehicles) if (v.company == c) like = id;
	w->Do({c, EconomyCommand{ChangeSetting{Setting::MostRoadVehicles, 5000}}, c}, Threads);
	int many = 0;
	for (; many < 4000; many++) if (!w->Do({c, TrafficCommand{CopyRoad{like, 0, true}}, c}, Threads).ok) break;
	Check(many > 2000, "a company with many vehicles", many);
	std::map<int, double> most;
	auto time = [&](const Ask &a) { double best = 1e9; for (int i = 0; i < 5; i++) { const double t = Now(); const Sheet s = Make(*w, a); best = std::min(best, Now() - t); if (s.gone) return 0.0; } return best; };
	Ask a = For(*w, Window::Fleet, Kind::Road);
	for (Kind k : {Kind::All, Kind::Road}) for (int sort : {0, 2, 3, 5, 6, 7}) { a.kind = uint8_t(k); a.sort = sort; most[int(Window::Fleet)] = std::max(most[int(Window::Fleet)], time(a)); }
	for (Window win : {Window::Groups, Window::Replace, Window::Models, Window::Shed, Window::Vehicle, Window::Times, Window::Shop}) {
		Ask b = For(*w, win, Kind::Road);
		if (win == Window::Vehicle || win == Window::Times) b.about = like;
		if (win == Window::Shed || win == Window::Shop) b.about = w->Roads()->vehicles.at(like).depot;
		most[int(win)] = time(b);
	}
	for (auto &[win, ms] : most) { std::printf("     window %d: %.2f ms%s\n", win, ms, Slow(Window(win)) ? ", on a worker" : ""); Check(ms < (Slow(Window(win)) ? 12 : 2.5), "window " + std::to_string(win) + " is quick enough", ms); }
	/* The stamp stays while nothing happens, and changes with a name. */
	Ask v = For(*w, Window::Vehicle, Kind::Road);
	v.about = like;
	const uint64_t s = Stamp(*w, v);
	v.eye = {500, 500};
	Check(s == Stamp(*w, v), "the same window has the same stamp, wherever the camera is");
	w->Do({c, TrafficCommand{NameTrain{like, "The last one"}}, c}, Threads);
	Check(s != Stamp(*w, v), "another name gives another stamp");
}

} // namespace rvui

int main(int count, char **args)
{
	const std::string part = count > 1 ? args[1] : "";
	if (part.empty() || part == "look") rvui::TestLook();
	if (part.empty() || part == "press") rvui::TestPress(0, 60);
	if (part.empty() || part == "ships") rvui::TestPress(5, 40);
	if (part.empty() || part == "aircraft") rvui::TestPress(6, 40);
	if (part.empty() || part == "wagons") rvui::TestWagons();
	if (part.empty() || part == "large") rvui::TestLarge();
	std::printf("%d failed\n", failures);
	return failures != 0;
}
