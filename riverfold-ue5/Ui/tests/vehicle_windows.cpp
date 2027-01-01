// Riverfold: tests of the windows for vehicles.
#include "look.h"
#include "rvui/tools.h"
#include "rvui/vehicles.h"
#include "../src/garage.h"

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
	/* The spare time of a timetable. */
	bool tried = false;
	for (auto &[id, v] : w->Roads()->vehicles) {
		const auto known = w->Stops()->lines.find(v.list);
		const Service *line = known == w->Stops()->lines.end() ? nullptr : &known->second;
		std::vector<Order> orders = w->Roads()->lists.at(v.list).orders;
		if (!line || line->stops.size() != 2 || orders.size() != 2 || line->ride[0] <= 0 || line->ride[1] <= 0) continue;
		Ask one = For(*w, Window::Times, Kind::Road);
		one.company = v.company; one.about = id;
		auto spare = [&](int32_t more) {
			for (int i = 0; i < 2; i++) orders[size_t(i)].travel = line->ride[size_t(1 - i)] + more; // The way to a stop is the one from the stop before it.
			Check(w->Do({v.company, TrafficCommand{SetOrders{id, orders}}, v.company}, Threads).ok, "times for the way");
			const Sheet s = Make(*w, one);
			std::string out = s.parts.at(1).rows.at(0).cells.at(4).text + ", " + s.parts.at(1).rows.at(1).cells.at(4).text;
			for (const Part &p : s.parts) for (const Row &r : p.rows) if (r.cells.at(0).text == "Spare time on the way") out += ", " + r.cells.at(1).text;
			return out;
		};
		const std::string some = spare(400), none = spare(0), less = spare(-200);
		Check(some == "0:20, 0:20, 0:40" && none == "None, None, None" && less == "0:10 short, 0:10 short, 0:20 short", "the window shows the spare time: " + some + "; " + none + "; " + less);
		tried = true;
		break;
	}
	Check(tried, "there is a line with times");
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
	auto may = [](const std::string &m) { return m.find("has no engine") != std::string::npos || m.find("finds no way") != std::string::npos || m.find("No way leads from them") != std::string::npos || m.find("finds no hangar") != std::string::npos || m.find("cannot go back") != std::string::npos || m.find("name is used") != std::string::npos || m.find("has this name") != std::string::npos || m.find("no room to turn") != std::string::npos; };
	/* Many at once: those that can't are left out, and the player reads why. */
	auto some = [](const std::string &m) { for (const char *x : {"old ones go on.", "km at most.", "for this ship."}) if (m.ends_with(x)) return true; return m.find("too large for the stands of") != std::string::npos; };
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
			if (i.need == Need::Vehicle && i.options.empty()) continue; // Only by a click on the land.
			if (i.need == Need::Vehicle) { const Option &o = i.options[random.Below(uint32_t(i.options.size()))]; if (!o.enabled) continue; g.id = uint32_t(o.value); }
			act = b.Do(g);
			what = b.tip;
			pressed[std::to_string(int(ask.window)) + "/" + std::to_string(b.id < 100 ? b.id : 100)]++;
		} else { ask = homes[0]; continue; }
		clicks++;
		Result last{true, "", {}, 0, 0, {}};
		for (const Command &c : act.commands) {
			commands++;
			last = w->Do(c, threads);
			if (!last.ok && !may(last.message) && !(act.each && some(last.message))) refused[last.message + "   [" + what + "]"]++;
			if (!last.ok && !act.each) break;
		}
		if (act.go && last.ok) { ask = *act.go; if (act.about_new) ask.about = last.id; }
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

/** After a bus a mail van, as a newcomer buys it: from the shop that still shows the bus, with the orders of the bus. */
static void TestMail()
{
	auto w = Busy(3);
	uint32_t bus = 0, truck = 0;
	for (auto &[id, b] : w->Roads()->vehicles) if (!b.Model().tram && b.Model().load == Cargo::People) for (auto &[other, t] : w->Roads()->vehicles) if (t.company == b.company && KerbFor(t.Model().load) == StopKind::Truck && !bus) { bus = id; truck = other; }
	Check(bus != 0, "a company with a bus and a truck");
	if (!bus) return;
	Ask shop;
	shop.window = Window::Shop; shop.kind = uint8_t(Kind::Road); shop.company = shop.player = w->Roads()->vehicles.at(bus).company; shop.count = 100;
	for (const auto &[id, y] : w->Roads()->Plan()->yards) if (y.company == shop.company && !y.tram) shop.about = id;
	w->Do({shop.company, EconomyCommand{Borrow{tune::LOAN_STEP}}, shop.company}, Threads);
	const Sheet all = Make(*w, shop);
	for (const Row &r : all.parts[1].rows) if (RoadModels()[r.key].load == Cargo::People) { shop = *r.act->go; break; }
	Given mail;
	mail.number = int64_t(Cargo::Mail) + 1;
	shop = Press(*w, shop, 2, mail, "only for mail");
	const Ask van = Press(*w, shop, 10, {}, "buy it");
	const auto v = w->Roads()->vehicles.find(van.about);
	Check(v != w->Roads()->vehicles.end() && v->second.Model().load == Cargo::Mail, "who chooses mail buys a mail van, not the bus that was shown before");
	if (v == w->Roads()->vehicles.end()) return;
	Ask orders = van;
	orders.window = Window::Orders;
	const Sheet s = Make(*w, orders);
	const Button *share = Of(s, 11);
	bool with_bus = false, with_truck = true, why = false;
	if (share) for (const Option &o : share->input.options) {
		const uint32_t list = w->Roads()->vehicles.at(uint32_t(o.value)).list;
		if (list == w->Roads()->vehicles.at(bus).list) with_bus = o.enabled;
		if (list == w->Roads()->vehicles.at(truck).list) { with_truck = o.enabled; why = !o.why.empty(); }
	}
	Check(with_bus, "it can take over the orders of the bus");
	Check(!with_truck && why, "and not those of a truck, and the window says why");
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
	for (auto &[win, ms] : most) { std::printf("     window %d: %.2f ms%s\n", win, ms, Slow(Window(win)) ? ", on a worker" : ""); /* All 4,000 stand in one depot here: no player has that. */ Check(ms < (Slow(Window(win)) ? 12 : win == int(Window::Shed) ? 4 : 2.5), "window " + std::to_string(win) + " is quick enough", ms); }
	/* The stamp stays while nothing happens, and changes with a name. */
	Ask v = For(*w, Window::Vehicle, Kind::Road);
	v.about = like;
	const uint64_t s = Stamp(*w, v);
	v.eye = {500, 500};
	Check(s == Stamp(*w, v), "the same window has the same stamp, wherever the camera is");
	w->Do({c, TrafficCommand{NameTrain{like, "The last one"}}, c}, Threads);
	Check(s != Stamp(*w, v), "another name gives another stamp");
}

/** Orders of one vehicle of a kind: everything in the window, and clicking on the map. */
static void TestOrders(Kind kind)
{
	auto w = kind == Kind::Ship ? Busy(3, 1, 8, 5) : kind == Kind::Plane ? Busy(3, 1, 8, 6) : Busy(3);
	const Dispatch &all = kind == Kind::Train ? static_cast<const Dispatch &>(*w->Rail()) : kind == Kind::Road ? static_cast<const Dispatch &>(*w->Roads()) : kind == Kind::Ship ? static_cast<const Dispatch &>(*w->Fleet()) : *w->Air();
	const char *names[] = {"", "train", "road", "ship", "plane"};
	const std::string word = names[int(kind)];
	Ask ask = For(*w, Window::Orders, kind);
	/* A vehicle with stops, that others share. */
	std::map<uint32_t, int> many;
	all.LookAll([&](const Unit &u, Vec3) { if (u.company == ask.company) many[u.list]++; });
	uint32_t list = 0;
	all.LookAll([&](const Unit &u, Vec3) { if (u.company == ask.company && u.state != TrainState::Crashed && u.trouble == Unit::Trouble::None && all.lists.at(u.list).orders.size() >= 2 && (!ask.about || many[u.list] > many[list])) { ask.about = u.id; list = u.list; } });
	if (!ask.about) { Check(false, word + ": a vehicle with orders"); return; }
	auto unit = [&] { const Unit *out = nullptr; all.LookAll([&](const Unit &u, Vec3) { if (u.id == ask.about) out = &u; }); return out; };
	auto orders = [&] { return all.lists.at(unit()->list).orders; };
	auto press = [&](int32_t id, const char *what, const Given &g = {}) { ask = Press(*w, ask, id, g, (word + ", " + what).c_str()); if (const std::string bad = Wrong(Make(*w, ask), ask); !bad.empty()) Check(false, bad); };
	auto row = [&](int place, int32_t id, const char *what) {
		const Sheet s = Make(*w, ask);
		for (const Part &p : s.parts) if (p.kind == Part::Kind::Table) for (const Row &r : p.rows) if (r.key == uint64_t(place) + 1) for (const Button &b : r.buttons) if (b.id == id) {
			const Act a = b.Do();
			if (const Result done = Do(*w, a); !b.enabled || !done.ok) Check(false, word + ", " + what + ": " + b.why + done.message);
			if (a.go) ask = *a.go;
			return;
		}
		Check(false, word + ", " + what + ": no such button");
	};
	auto pick = [&](int64_t v) { Given g; g.number = v; return g; };
	std::printf("     %s: %d share it, %d orders\n", unit()->name.c_str(), many[list], int(orders().size()));
	ask.count = 200;
	if (const std::string bad = Wrong(Make(*w, ask), ask); !bad.empty()) Check(false, bad);

	if (many[list] > 1) { press(12, "its own list"); Check(unit()->list != list, word + ": it no longer shares its orders"); Given g; all.LookAll([&](const Unit &u, Vec3) { if (u.list == list) g.id = u.id; }); press(11, "share", g); Check(unit()->list == list, word + ": it shares them again"); press(12, "its own list again"); }
	const std::vector<Order> first = orders();
	const int n = int(first.size());
	/* A question that points at the last one, and orders that move around it. */
	press(5, "a question", pick(int(rv::Ask::BestReliability)));
	Check(int(orders().size()) == n + 1 && orders().back().kind == OrderKind::If && ask.other == uint32_t(n + 1), word + ": the question is the last order, and chosen");
	press(45, "where to go on", pick(1)); press(43, "at least"); press(44, "a value", pick(75));
	{ const Order q = orders().back(); Check(q.jump == 1 && !q.less && q.value == 75 && q.ask == rv::Ask::BestReliability, word + ": the question is as chosen"); }
	const Order second = orders()[1];
	auto still = [&] { const auto now = orders(); for (const Order &o : now) if (o.kind == OrderKind::If) return size_t(o.jump) < now.size() && now[size_t(o.jump)].target == second.target && now[size_t(o.jump)].kind == second.kind; return false; };
	press(46, "to the first place", pick(1)); Check(orders()[0].kind == OrderKind::If && still(), word + ": moved to the front, it still points at the same stop");
	row(1, 3, "down"); Check(still(), word + ": also when that one moves down");
	row(int(ask.other) - 1, 3, "the question down"); Check(orders()[ask.other - 1].kind == OrderKind::If && still(), word + ": the choice moves with it");
	ask.other = 1;
	press(3, "nearest depot", pick(-1)); Check(orders()[1].kind == OrderKind::NearestDepot && orders()[1].only_due && still(), word + ": a depot after the first one");
	press(41, "stay"); press(40, "always"); press(38, "even"); Check(orders()[1].stay && !orders()[1].only_due && orders()[1].even, word + ": what it does in the depot");
	row(1, 5, "remove"); Check(int(orders().size()) == n + 1 && still(), word + ": and gone again");
	/* A stop. */
	int stop = -1;
	for (int i = 0; i < int(orders().size()); i++) if (orders()[size_t(i)].kind == OrderKind::Station) stop = i;
	ask.other = uint32_t(stop + 1);
	press(30, "load", pick(int(Loading::FullAny))); press(31, "unload", pick(int(Unloading::Transfer))); press(38, "even");
	if (kind == Kind::Train) { press(34, "far", pick(2)); press(35, "turn", pick(1)); press(39, "stops on the way"); press(37, "speed", pick(80)); }
	if (kind == Kind::Plane) { press(37, "speed", pick(30)); Check(orders()[size_t(stop)].most_kmh == 60, "plane: not slower than it can"); }
	{ const Order o = orders()[size_t(stop)]; Check(o.load == Loading::FullAny && o.unload == Unloading::Transfer && o.even && (kind != Kind::Train || (o.place == 2 && o.turn == Side::Turn && o.calls && o.most_kmh == 80)), word + ": what it does at the station"); }
	{ const Sheet s = Make(*w, ask); const Button *b = Of(s, 33); if (b && b->enabled) { const uint32_t berth = uint32_t(b->input.options.back().value); press(33, "a platform", pick(berth)); Check(orders()[size_t(stop)].berth == berth, word + ": always the same place in the station"); } }
	/* Another cargo there: one by name, or whatever waits. */
	if (const Sheet s = Make(*w, ask); Of(s, 36) && Of(s, 36)->enabled) {
		const int64_t named = Of(s, 36)->input.options.back().value;
		press(36, "another cargo", pick(named)); Check(orders()[size_t(stop)].refit == Cargo(named) && !orders()[size_t(stop)].any, word + ": changes for that cargo");
		press(36, "whatever waits", pick(-1)); Check(orders()[size_t(stop)].any && orders()[size_t(stop)].refit == NOTHING, word + ": takes whatever waits, and no longer the one by name");
		const Sheet now = Make(*w, ask);
		int chosen = 0;
		for (const Option &o : Of(now, 36)->input.options) chosen += o.now;
		Check(chosen == 1 && Of(now, 36)->text == "Whatever waits", word + ": and the window says so");
		if (word == "train") Keep(now, "orders-any");
		press(30, "load nothing", pick(int(Loading::Nothing))); Check(!Of(Make(*w, ask), 36)->input.options[1].enabled, word + ": not where it loads nothing"); press(30, "load again", pick(int(Loading::FullAny)));
	}
	Keep(Make(*w, ask), std::string("orders-") + word);
	press(32, "through"); Check(orders()[size_t(stop)].pass, word + ": it goes through without stopping");
	Check(!Of(Make(*w, ask), 30)->enabled, word + ": then there is nothing to load");
	row(0, 1, "skip there"); Check(unit()->order == 0 || unit()->state == TrainState::AtStation, word + ": it goes on with the first one");
	/* On the map. */
	press(16, "empty"); Check(orders().empty(), word + ": no orders");
	Ask tool = Press(*w, ask, 1, {}, "add stops");
	Hand hand = Take(*w, tool);
	auto click = [&](Vec2 p, bool other = false) {
		std::string said;
		for (bool down : {false, true, false}) { const Reply r = Use(*w, hand, {p, true, down, 300, 0.02, other}); hand = r.hand; if (!r.say.empty()) said = r.say; if (r.act.Nothing()) continue; Result done = Do(*w, r.act); if (done.ok && r.act.with_new) { Act a; a.commands = r.act.with_new(done.id); done = Do(*w, a); } if (!done.ok) said = done.message; if (r.act.go) hand.ask = *r.act.go; }
		return said;
	};
	int seen = 0;
	for (const Order &o : first) if (o.kind == OrderKind::Station) if (auto s = w->Stops()->all.find(o.target); s != w->Stops()->all.end()) {
		Vec2 p{s->second.x / 1000.0, s->second.y / 1000.0};
		for (auto &[id, b] : w->Stops()->Plan()->berths) if (b.station == o.target && all.StopsAt(*unit(), b.kind)) p = b.line[b.line.size() / 2];
		const std::string said = click(p);
		if (!said.empty() && said != "This is already the order before it.") Check(false, word + ", a click on a station: " + said);
		const auto now = orders();
		seen += !now.empty() && now.back().target == o.target;
		Check(click(p) == "This is already the order before it.", word + ": twice the same makes no sense");
	}
	Check(seen >= 2, word + ": clicking on stations puts them into the orders", seen);
	if (kind == Kind::Plane) {
		Vec2 p{0, 0}; // Between its airports, so that it is not too far for this aircraft.
		for (size_t i = 0; i < 2; i++) { const auto &s = w->Stops()->all.at(first.at(i).target); p = p + Vec2{s.x / 2000.0, s.y / 2000.0}; }
		Check(click(p, true).empty() && orders().back().kind == OrderKind::Waypoint, "plane: a new point comes into the orders");
	}
	{ Hand look = hand; look.at = {5, 5}; look.over = true; look.other = false; const Preview p = See(*w, look); Check(p.shown && !p.ok && !p.problem.empty() && p.marks.size() >= 2, word + ": the way is on the map, and a click beside everything says why not"); }
	if (const std::string bad = Wrong(Make(*w, hand.ask), hand.ask); !bad.empty()) Check(false, bad);
	ask.other = 0;
	/* The orders of another one. */
	Given from;
	all.LookAll([&](const Unit &u, Vec3) { if (u.company == ask.company && u.list != unit()->list && !all.lists.at(u.list).orders.empty()) from.id = u.id; });
	if (from.id && Of(Make(*w, ask), 10)->enabled) { const Sheet s = Make(*w, ask); const Button &b = *Of(s, 10); for (const Option &o : b.input.options) if (o.enabled) { from.id = uint32_t(o.value); press(10, "copy", from); uint32_t l = 0; all.LookAll([&](const Unit &u, Vec3) { if (u.id == from.id) l = u.list; }); Check(orders() == all.lists.at(l).orders && l != unit()->list, word + ": the same orders, in its own list"); break; } }
	const double begin = Now();
	for (int i = 0; i < 20; i++) Make(*w, ask);
	std::printf("     %s: %.2f ms for the window\n", word.c_str(), (Now() - begin) / 20);
}

/** What the lists, the depot and the timetable can do besides. */
static void TestMore(Kind kind)
{
	auto w = kind == Kind::Plane ? Busy(3, 1, 8, 6) : kind == Kind::Ship ? Busy(3, 1, 8, 5) : Busy(3);
	const_cast<Rivals &>(w->Others()).all.clear(); // Nobody else sells or buys vehicles while the windows are tried.
	const Parallel threads = Threads;
	const Dispatch &all = kind == Kind::Train ? static_cast<const Dispatch &>(*w->Rail()) : kind == Kind::Road ? static_cast<const Dispatch &>(*w->Roads()) : kind == Kind::Ship ? static_cast<const Dispatch &>(*w->Fleet()) : *w->Air();
	const char *names[] = {"", "train", "road", "ship", "plane"};
	const std::string word = names[int(kind)];
	auto rows = [&](const Ask &a) { size_t n = 0; const Sheet s = Make(*w, a); if (const std::string bad = Wrong(s, a); !bad.empty()) Check(false, word + ": " + bad); for (const Part &p : s.parts) if (p.kind == Part::Kind::Table) n = std::max(n, size_t(p.total)); return n; };
	Ask fleet = For(*w, Window::Fleet, kind);
	fleet.count = 500;
	if (kind == Kind::Road) {
		/* The stores of all industries are full: who has cargo for one says so in the list. */
		auto full = [&] { int n = 0; for (const Part &p : Make(*w, fleet).parts) for (const Row &r : p.rows) for (const Cell &c : r.cells) n += c.text.find(" has hardly any room for more ") != std::string::npos && c.tone == Tone::Warning; return n; };
		std::map<uint32_t, Industry> &works = const_cast<Economy &>(*w->Money()).industries;
		const std::map<uint32_t, Industry> before = works;
		for (auto &[id, x] : works) for (size_t slot = 0; slot < x.in.size(); slot++) x.in[slot] = MostIn(x.kind, int(slot));
		Check(full() == 0, "without real stocks no works is ever full");
		int32_t &real = const_cast<Economy &>(*w->Money()).settings[Setting::RealStocks];
		real = 1;
		const int many = full();
		Check(many > 0, "a truck that is full for a store without room says so in the list", many);
		works = before; real = 0;
	}
	std::vector<const Unit *> mine;
	std::map<uint32_t, int> lists;
	all.LookAll([&](const Unit &u, Vec3) { if (u.company == fleet.company) { mine.push_back(&u); lists[u.list]++; } });
	if (mine.empty()) { Check(false, word + ": some vehicles"); return; }
	Check(rows(fleet) == mine.size(), word + ": all of them", double(mine.size()));
	Check(rows(fleet.With(7, 1)) == lists.size(), word + ": one row for each list of orders", double(lists.size()));
	Check(rows(fleet.With(6, int32_t(mine[0]->list))) == size_t(lists[mine[0]->list]), word + ": those that share");
	Check(rows(fleet.With(2, -1)) + rows(fleet.With(2, 1 << 30)) == mine.size() - size_t(std::count_if(mine.begin(), mine.end(), [](const Unit *u) { return u->group != 0; })), word + ": those in no group");
	for (int sort = 1; sort < 15; sort++) { Ask a = fleet; a.sort = sort; a.down = sort % 2; if (rows(a) != mine.size()) Check(false, word + ": sorted by " + std::to_string(sort)); }
	{ Ask rival = fleet; rival.other = fleet.company; rival.company = rival.player = fleet.company == 1 ? 2 : 1; Check(rows(rival) == mine.size() && !Of(Make(*w, rival), 20), word + ": another company can look at them, and do nothing"); }
	/* A new group of the chosen ones, and all that share their orders. */
	Ask chosen = fleet;
	chosen = Pick(chosen, KeyOf(kind, mine[0]->id));
	if (lists[mine[0]->list] > 1) chosen = Press(*w, chosen, 28, {}, "those that share too");
	{ Given g; g.text = "Test group"; const Act a = Of(Make(*w, chosen), 27)->Do(g); Result r = Do(*w, a); Act b; b.commands = a.with_new(r.id); r = Do(*w, b); Check(r.ok && mine[0]->group && rows(fleet.With(2, int32_t(mine[0]->group))) == size_t(lists[mine[0]->list]), word + ": a new group with all that share their orders"); }
	{ Ask g = fleet; g.window = Window::Groups; rows(g); }
	for (int tab = 0; tab < 3; tab++) { Ask a = fleet; a.window = Window::Vehicle; a.about = mine[0]->id; a.tab = tab; const Sheet s = Make(*w, a); if (const std::string bad = Wrong(s, a); !bad.empty()) Check(false, word + ": " + bad); Keep(s, "vehicle-" + word + std::to_string(tab)); }
	/* Expected at its stops: it comes there, later when it first waits for a full load. */
	{
		for (auto &[id, l] : const_cast<Dispatch &>(all).lists) for (Order &o : l.orders) if (o.load == Loading::FullAll || o.load == Loading::FullAny) o.load = Loading::Available; // A factory without deliveries never fills a ship.
		int known = 0;
		const Unit *u = nullptr;
		size_t at = 0;
		int64_t when = 0;
		const Place place = w->Here();
		const Dispatch::Scene scene{const_cast<Economy &>(*w->Money()), const_cast<Stations &>(*w->Stops()), place};
		/* A slow ship may still be on its first round. */
		for (int more = 0; !known && more < 40; more++) {
			if (more) for (int i = 0; i < 1000; i++) w->Step(&threads);
			all.LookAll([&](const Unit &y, Vec3) { const Unit *x = &y; if (y.company == fleet.company && y.state == TrainState::Driving) { const auto e = all.Expected(*x, scene); for (size_t i = 0; i < e.size(); i++) if (e[i] >= 0) { known++; if (int(i) != x->order && !u && e[i] - w->tick > 200) { u = x; at = i; when = e[i]; } } } });
		}
		Check(known > 0, word + ": when they are expected", known);
		if (u) { const uint32_t id = u->id; const int64_t begin = w->tick; int64_t came = -1; for (int i = 0; i < 90000 && came < 0; i++) { w->Step(&threads); const Unit *x = nullptr; all.LookAll([&](const Unit &y, Vec3) { if (y.id == id) x = &y; }); if (!x) break; if (x->state == TrainState::AtStation && x->order == int(at)) came = w->tick; } w->changed.clear(); std::printf("     expected after %d ticks, came after %d\n", int(when - begin), int(came - begin)); Check(came > 0, word + ": and it comes there"); }
	}
	/* Sent to a depot, and renewed there at once. */
	{
		Ask depot = fleet;
		depot.window = Window::Shed;
		const Sheet s = Make(*w, depot);
		uint32_t shed = 0, unit = 0;
		mine.clear();
		all.LookAll([&](const Unit &u, Vec3) { if (u.company == fleet.company) mine.push_back(&u); });
		for (const Unit *x : mine) Do(*w, Of(Make(*w, [&] { Ask a = fleet; a.window = Window::Vehicle; a.about = x->id; return a; }()), 6)->act);
		for (int i = 0; i < 40000 && !shed; i++) { w->Step(&threads); if (i % 20 == 0) all.LookAll([&](const Unit &u, Vec3) { if (u.company == fleet.company && u.state == TrainState::InDepot && u.stopped) { shed = u.depot; unit = u.id; } }); }
		w->changed.clear();
		Check(shed != 0, word + ": one stands in a depot");
		if (shed) {
			depot.about = shed;
			const Button b = *Of(Make(*w, depot), 17);
			const bool sold = b.why.find("not for sale") == std::string::npos; // Old models leave the shops.
			Check(b.enabled == sold, word + ": it can be renewed: " + b.why);
			const int64_t before = w->Money()->companies.at(fleet.company).cash;
			if (b.enabled) { const Result r = Do(*w, b.Do()); Check(r.ok, word + ": renewed " + r.message); Check(w->Money()->companies.at(fleet.company).cash < before, word + ": that costs money", double(before - w->Money()->companies.at(fleet.company).cash) / 100); }
			Check(!Of(Make(*w, depot), 17)->enabled || kind == Kind::Train, word + ": now it is new");
			(void)unit;
			mine.clear(); all.LookAll([&](const Unit &u, Vec3) { if (u.company == fleet.company) mine.push_back(&u); }); // Its company may have bought or sold some meanwhile.
			const size_t had = mine.size();
			Given g;
			g.id = unit;
			const Button copy = *Of(Make(*w, depot), 16);
			const bool may = copy.enabled && std::any_of(copy.input.options.begin(), copy.input.options.end(), [&](const Option &o) { return uint32_t(o.value) == unit && o.enabled; });
			Check(may == sold, word + ": copies only of what is for sale");
			if (may) { const Result r = Do(*w, copy.Do(g)); Check(r.ok, word + ": a copy " + r.message); }
			mine.clear(); all.LookAll([&](const Unit &u, Vec3) { if (u.company == fleet.company) mine.push_back(&u); });
			Check(mine.size() == had + may, word + ": there is one more");
			/* Five at once, from the window of the vehicle. They open their depot, where one click starts them all. */
			if (may) {
				Ask one = fleet;
				one.window = Window::Vehicle; one.about = unit;
				Given in;
				in.number = shed;
				const uint32_t list = Find(*w, kind, unit)->list;
				const Ask next = Press(*w, one, 28, in, (word + ": five more").c_str());
				int sharing = 0;
				all.LookAll([&](const Unit &u, Vec3) { if (u.company == fleet.company) sharing += u.list == list && u.depot == shed && u.stopped && u.id > unit; });
				Check(next.window == Window::Shed && next.about == shed && sharing >= 6, word + ": five more with the same orders wait in the depot", sharing);
			}
			const Button sell = *Of(Make(*w, depot), 18);
			Check(sell.enabled && Do(*w, sell.Do()).ok, word + ": everything sold " + sell.why);
			Keep(Make(*w, depot), "depot-" + word);
		}
	}
	{ Ask a = fleet; a.window = Window::Replace; const Sheet s = Make(*w, a); for (const Part &p : s.parts) if (p.kind == Part::Kind::Table && !p.rows.empty()) { a = *p.rows[0].act->go; break; } rows(a); Keep(Make(*w, a), "replace-" + word); }
}

/** All stores are full: who brings goods must see it, and get to the orders with one click. */
static void TestFull()
{
	auto w = Busy(3);
	const_cast<Economy &>(*w->Money()).settings[Setting::RealStocks] = 1;
	const Parallel threads = Threads;
	auto text = [](const Sheet &s) { std::string all; for (const Part &p : s.parts) for (const Row &r : p.rows) for (const Cell &c : r.cells) all += c.text + "\n"; return all; };
	int tried = 0;
	for (int k = 0; k < 40 && !tried; k++) {
		for (int i = 0; i < 400; i++) { w->Step(&threads); w->changed.clear(); }
		for (Kind kind : {Kind::Train, Kind::Road}) for (auto &[id, c] : w->Money()->companies) Each(*w, kind, id, [&, id = id](Kind, const Unit &u) {
			if (tried) return;
			Ask one, many;
			one.kind = many.kind = uint8_t(kind); one.company = one.player = many.company = many.player = id; many.count = 500;
			one.window = Window::Vehicle; one.about = u.id; many.window = Window::Fleet;
			const std::string before = NoRoom(*w, kind, u);
			if (!before.empty() || Of(Make(*w, one), 15)) return;
			std::map<uint32_t, Industry> kept = w->Money()->industries;
			auto &works = const_cast<Economy &>(*w->Money()).industries;
			for (auto &[n, x] : works) for (size_t s = 0; s < SlotsOf(x.kind).in.size(); s++) x.in[s] = MostIn(x.kind, int(s));
			if (NoRoom(*w, kind, u).empty()) { works = kept; return; } // It brings no goods to a works.
			tried++;
			const Sheet window = Make(*w, one);
			Check(text(window).find("has hardly any room for more") != std::string::npos, "the window says why: " + NoRoom(*w, kind, u));
			const Button *b = Of(window, 15);
			Check(b && b->enabled, "and has a button");
			if (b) {
				const Act act = b->Do();
				Check(act.go && act.go->window == Window::Orders && act.go->about == u.id, "to its orders");
				if (act.go) { const std::string orders = text(Make(*w, *act.go)); Check(orders.find("has hardly any room for more") != std::string::npos && orders.find("unload everything") != std::string::npos, "which say what can be done"); }
			}
			bool warned = false;
			for (const Part &p : Make(*w, many).parts) for (const Row &r : p.rows) if (r.key == KeyOf(kind, u.id)) for (const Button &x : r.buttons) warned |= x.act.go && x.act.go->window == Window::Orders;
			Check(warned, "also in the list of vehicles");
			works = kept;
			Check(!Of(Make(*w, one), 15), "with room again the warning goes away");
		});
	}
	Check(tried, "a vehicle that brings goods");
}

/** A large company: everything in a list at once, one list of orders for all of it, and away with it. */
static void TestMany()
{
	auto w = Busy(3);
	const Parallel threads = Threads;
	Ask ask = For(*w, Window::Fleet, Kind::Road);
	ask.count = 2; // The others are on more pages.
	std::vector<uint32_t> all;
	Each(*w, Kind::Road, ask.company, [&](Kind, const Unit &u) { all.push_back(u.id); });
	Check(all.size() > 4 && Of(Make(*w, ask), 32) && !Of(Make(*w, ask), 32)->enabled && !Of(Make(*w, ask), 33)->enabled, "nothing is chosen yet", double(all.size()));
	ask = Press(*w, ask, 26, {}, "choose all");
	Check(ask.picked.size() == all.size() && !Of(Make(*w, ask), 26)->enabled, "all of them, also on other pages", double(ask.picked.size()));
	size_t stands = 0; // By chance one may be in a depot just now.
	for (uint32_t id : all) stands += NotStanding(Kind::Road, *Find(*w, Kind::Road, id)).empty();
	Check(Of(Make(*w, ask), 32)->enabled == (stands > 0), "only those in a depot can be sold", double(stands));

	Given given;
	given.number = all[1];
	Ask few = ask;
	few.picked = {KeyOf(Kind::Road, all[1]), KeyOf(Kind::Road, all[2]), KeyOf(Kind::Road, all[3])};
	w->Do(Tell(ask, Kind::Road, UseOrders{all[2], 0, false}), threads); // A list of its own.
	const Unit *a = Find(*w, Kind::Road, all[1]), *b = Find(*w, Kind::Road, all[2]);
	Check(a->list != b->list, "two lists");
	const Act share = Of(Make(*w, few), 33)->Do(given);
	for (const Command &c : share.commands) w->Do(c, threads);
	Check(Find(*w, Kind::Road, all[1])->list == Find(*w, Kind::Road, all[2])->list, "one list now");
	bool again = false;
	for (const Command &c : Of(Make(*w, few), 33)->Do(given).commands) if (const auto *t = std::get_if<TrafficCommand>(&c.what)) if (const auto *u = std::get_if<UseOrders>(t)) again |= u->train == all[2];
	Check(!again, "who shares them already is left alone");

	Press(*w, ask, 23, {}, "to a depot");
	size_t inside = 0;
	for (int i = 0; i < 20000 && !inside; i++) { w->Step(&threads); w->changed.clear(); if (i % 100 == 0) Each(*w, Kind::Road, ask.company, [&](Kind k, const Unit &u) { inside += NotStanding(k, u).empty(); }); }
	Check(inside > 0, "some have arrived", double(inside));
	/* The company of the computer may have bought more in the meantime: those are not chosen. */
	std::set<uint32_t> ready, gone(all.begin(), all.end());
	for (uint32_t id : all) if (const Unit *u = Find(*w, Kind::Road, id); !u || NotStanding(Kind::Road, *u).empty()) ready.insert(id);
	Press(*w, ask, 32, {}, "sell");
	Each(*w, Kind::Road, ask.company, [&](Kind, const Unit &u) { gone.erase(u.id); });
	Check(!ready.empty() && gone == ready, "they are sold, and the others are not", double(gone.size()));
	Make(*w, ask);

	/* Twenty years later something better is for sale. */
	Economy &e = const_cast<Economy &>(*w->Money());
	e.clock.calendar += 20 * 365;
	Ask renew = For(*w, Window::Replace, Kind::Road);
	int better = 0;
	for (uint8_t c = 1; c < 9 && !better; c++) {
		renew.company = renew.player = c;
		for (const Part &p : Make(*w, renew).parts) if (p.kind == Part::Kind::Table) for (const Row &r : p.rows) if (r.cells.size() == 4 && r.cells[3].text.find("Better: ") != std::string::npos) {
			better++;
			const int32_t to = BetterFor(*w, Kind::Road, c, uint16_t(r.key));
			const Model a = ModelOf(Kind::Road, uint16_t(r.key)), b = ModelOf(Kind::Road, uint16_t(to));
			Check(b.from > a.from && b.kmh >= a.kmh && b.room >= a.room && b.load == a.load, b.name + " instead of " + a.name);
			const Sheet both = Make(*w, *r.act->go); // Kept: the button is a part of it.
			const Button *use = Of(both, 19);
			bool right = false;
			if (use && use->enabled) for (const Command &x : use->act.commands) if (const auto *t = std::get_if<TrafficCommand>(&x.what)) if (const auto *m = std::get_if<ReplaceModel>(t)) right = m->to == to;
			Check(right, "a click compares with the better one, and one more replaces them all");
		}
	}
	Check(better > 0, "a better model is named", better);
	News told;
	told.id = 1000000; told.day = e.clock.calendar; told.kind = NewsKind::VehicleNew; told.text = "A new bus.";
	bool button = false;
	for (size_t k = 0; k < ModelsOf(Kind::Road); k++) {
		told.number = AllOf(*w, Kind::Road).FirstWare() + int32_t(k);
		e.news.push_back(told);
		Ask news = renew; news.window = Window::News; news.kind = 0;
		for (const Part &p : Make(*w, news).parts) for (const Row &r : p.rows) for (const Button &b : r.buttons) if (b.id == 3 && b.act.go) button |= b.act.go->window == Window::Replace && b.act.go->Filter(4) == int32_t(k) + 1;
		e.news.pop_back();
	}
	Check(button, "the news of a new model leads there");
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
	if (part.empty() || part == "mail") rvui::TestMail();
	if (part.empty() || part == "orders") for (int k = 1; k < 5; k++) rvui::TestOrders(rvui::Kind(k));
	if (part.empty() || part == "more") for (int k = 1; k < 5; k++) rvui::TestMore(rvui::Kind(k));
	if (part.empty() || part == "full") rvui::TestFull();
	if (part.empty() || part == "many") rvui::TestMany();
	if (part.empty() || part == "large") rvui::TestLarge();
	std::printf("%d failed\n", failures);
	return failures != 0;
}
