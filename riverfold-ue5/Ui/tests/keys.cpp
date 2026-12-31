// Keys: the table, the keyboard, the window. And dragging: wild pulls, of which every promise must be kept by the rules.
#include "look.h"
#include "rvui/drag.h"
#include "rvui/game.h"
#include "rvui/keys.h"
#include "rvui/vehicles.h"

namespace rvui {

static void TestTable()
{
	Taste t;
	KeyTable usual = KeysOf(t);
	std::set<std::string> words;
	bool codes = true, clash = false;
	for (size_t i = 0; i < size_t(Deed::COUNT); i++) {
		const DeedSpec &d = SpecOf(Deed(i));
		words.insert(d.word);
		const char *two[] = {d.first, d.second};
		for (int p = 0; p < 2; p++) if (CodeOf(ChordFrom(two[p])) != two[p] || CodeOf(usual[i][size_t(p)]) != two[p]) { codes = false; std::printf("     %s\n", d.word); }
		/* In a table with the player's own keys the usual ones are looked at too, so this finds two that are equal. */
		Taste own;
		own.keys["glass-wires"] = {"", ""};
		if (KeysOf(own)[i] != usual[i]) { clash = true; std::printf("     clash: %s\n", d.word); }
	}
	Check(words.size() == size_t(Deed::COUNT) && codes, "every usual key exists", double(words.size()));
	Check(!clash, "no two usual keys are the same at the same time");
	Check(ChordFrom("Ctrl+Shift+K").Text() == "Ctrl + Shift + K" && ChordFrom("One").Text() == "1" && !ChordFrom("Hyper+K") && !ChordFrom("") && !ChordFrom("Ctrl+") && !ChordFrom("Escape"), "names of keys");

	std::vector<Deed> lost;
	Check(Assign(t, Deed::Names, 0, ChordFrom("M"), &lost).empty() && lost == std::vector<Deed>{Deed::Map} && KeyText(t, Deed::Names) == "M" && KeyText(t, Deed::Map).empty(), "who had a key loses it");
	Check(t.keys.size() == 1 && Assign(t, Deed::Names, 0, ChordFrom("N")).empty() && t.keys.empty() && KeyText(t, Deed::Map) == "M", "and gets it back when it is free again");
	lost.clear();
	Check(Assign(t, Deed::Straight, 0, ChordFrom("LeftBracket"), &lost).empty() && lost.empty() && KeyText(t, Deed::Smaller) == "[", "the same key for two tools that are never in the hand together");
	Check(Assign(t, Deed::Straight, 0, ChordFrom("K"), &lost).empty() && lost == std::vector<Deed>{Deed::NextKind}, "but not within one tool");
	Check(!Assign(t, Deed::Map, 0, ChordFrom("Alt+F4")).empty(), "Alt + F4 stays");
	Check(Assign(t, Deed::Forward, 1, ChordFrom("W")).empty() && KeysOf(t)[0][1] == ChordFrom("W") && !KeysOf(t)[0][0], "not twice for the same");

	/* Wild, and through a file. */
	uint32_t seed = 9;
	auto random = [&](size_t n) { seed = seed * 1664525 + 1013904223; return size_t(seed >> 8) % n; };
	bool good = true, same = true;
	for (int k = 0; k < 4000; k++) {
		Chord c;
		if (random(6)) { c.key = AllKeys()[random(AllKeys().size())]; c.ctrl = !random(4); c.shift = !random(4); c.alt = !random(6); c = ChordFrom(CodeOf(c)); }
		const Deed d = Deed(random(size_t(Deed::COUNT)));
		const int place = int(random(2));
		if (Assign(t, d, place, c).empty() && c) good &= KeysOf(t)[size_t(d)][size_t(place)] == c;
		if (k % 50) continue;
		const KeyTable all = KeysOf(t);
		for (size_t a = 0; a < all.size(); a++) for (size_t b = a; b < all.size(); b++) for (int p = 0; p < 2; p++) for (int q = 0; q < 2; q++) {
			if (!all[a][size_t(p)] || all[a][size_t(p)] != all[b][size_t(q)] || (a == b && p == q)) continue;
			const Scope x = SpecOf(Deed(a)).scope, y = SpecOf(Deed(b)).scope;
			if (a == b || x == y || x == Scope::Always || y == Scope::Always || (x != Scope::Brush && y != Scope::Brush && x != Scope::Placing && y != Scope::Placing && (x == Scope::Drawing || y == Scope::Drawing))) good = false;
		}
		Taste back;
		ReadKeys(back, TextOfKeys(t));
		same &= back.keys == t.keys && KeysOf(back) == all;
	}
	Check(good, "4,000 changes, and never two that clash");
	Check(same, "kept in a file and read again");
	Taste odd;
	ReadKeys(odd, "map = \nmap = Foo Bar\r\nnothing = A B\n = \nnames=K\nnames = Ctrl+K\nhelp = K K extra\n\xFF\xFE");
	Check(odd.keys.size() == 3 && KeyText(odd, Deed::Map).empty() && KeyText(odd, Deed::Names) == "Ctrl + K" && KeyText(odd, Deed::Help) == "K", "a strange file");
}

static void TestKeyboard()
{
	Taste t;
	Keyboard k;
	auto step = [&](std::vector<std::string> down, uint32_t scopes = WITH_NOTHING, bool typing = false) { return k.Step(t, down, scopes, typing); };
	Check(step({"W"}).Held(Deed::Forward) && step({"W", "LeftShift"}).Held(Deed::Forward) && step({"W", "LeftShift"}).Held(Deed::Quicker) && step({"W", "LeftControl"}).Held(Deed::Forward), "moving, also with Shift or Ctrl");
	step({});
	Check(step({"M"}).hit == std::vector<Deed>{Deed::Map} && step({"M"}).hit.empty() && step({}).hit.empty(), "once for each press");
	Check(step({"LeftShift", "N"}).hit == std::vector<Deed>{Deed::Names}, "Shift does not stand in the way");
	step({"LeftControl"});
	{ const auto now = step({"LeftControl", "S"}); Check(now.hit == std::vector<Deed>{Deed::Save} && !now.Held(Deed::Back), "Ctrl + S saves, and does not move"); }
	step({});
	Check(step({"LeftControl", "H"}).hit == std::vector<Deed>{Deed::HideAll}, "Ctrl + H is not H");
	step({});
	Check(step({"LeftControl", "N"}).hit.empty(), "Ctrl + N is nothing");
	step({});
	Check(step({"LeftControl", "LeftShift", "Z"}).hit == std::vector<Deed>{Deed::Redo}, "three at once");
	step({});
	Check(step({"K"}).hit.empty(), "the key of a tool that is not in the hand"); step({});
	Check(step({"K"}, WITH_TRACK).hit == std::vector<Deed>{Deed::NextKind}, "and one that is"); step({});
	Check(step({"X"}, WITH_TRACK).hit.empty(), "straight is for roads only"); step({});
	Check(step({"M"}, WITH_NOTHING, true).hit.empty() && step({"M"}).hit.empty(), "nothing while somebody types, and not when the field closes with the key still down"); step({});
	Assign(t, Deed::Map, 0, ChordFrom("ThumbMouseButton"));
	const auto &watch = k.Watch(t);
	Check(std::find(watch.begin(), watch.end(), "ThumbMouseButton") != watch.end() && step({"ThumbMouseButton"}).hit == std::vector<Deed>{Deed::Map}, "a changed key works at once");
	/* Asking for a key. */
	auto ask = [&](std::vector<std::vector<std::string>> all) { std::string out; for (auto &d : all) if (out.empty()) out = k.Catch(d); step({}); return out; };
	Check(ask({{"Enter"}, {"Enter"}, {}, {"K"}}) == "K", "the key that asked does not count");
	Check(ask({{}, {"LeftControl"}, {"LeftControl", "K"}}) == "Ctrl+K", "with Ctrl");
	Check(ask({{}, {"LeftShift"}, {}}) == "LeftShift" && ask({{}, {"LeftShift"}, {"LeftShift"}}).empty(), "Shift alone, when it is let go");
	double worst = 0;
	for (int i = 0; i < 50; i++) { const double t0 = Now(); step({"W", "LeftShift", "Q"}, WITH_ROAD); worst = std::max(worst, Now() - t0); }
	Check(worst < 0.5, "a picture needs little time", worst);
}

static void TestWindow()
{
	const Shelf shelf;
	Taste taste;
	Ask ask;
	ask.window = Window::Keys; ask.count = 200;
	bool good = true;
	auto sheet = [&] { ask.taste = std::make_shared<Taste>(taste); const Sheet s = Make(shelf, ask); if (const std::string bad = s.gone ? "gone" : Wrong(s, ask); !bad.empty()) { good = false; std::printf("     %s\n", bad.c_str()); } return s; };
	auto rowOf = [&](Deed d) { for (const Part &p : sheet().parts) if (p.kind == Part::Kind::Table) for (const Row &r : p.rows) if (r.key == uint64_t(d) + 1) return r; return Row{}; };
	auto press = [&](Deed d, int32_t id, const std::string &key = "") { const Row r = rowOf(d); for (const Button &b : r.buttons) if (b.id == id && b.enabled) { Given g; g.text = key; const Act a = b.Do(g); if (a.taste) taste = *a.taste; return a.done; } return std::string("off"); };
	Check(sheet().parts[2].total == int(Deed::COUNT), "all of them", sheet().parts[2].total);
	for (int tab = 0; tab < 8; tab++) { ask.tab = tab; const Sheet s = sheet(); good &= s.parts[2].total > 0; if (tab) Keep(s, "keys-" + std::to_string(tab)); }
	ask.tab = 0;
	const std::string told = press(Deed::Names, 1, "M");
	Check(told == "M was for \"Map\". That has no key now" && rowOf(Deed::Map).cells[0].tip == "M is for \"Names\" now", "it tells who lost a key: " + told);
	Check(press(Deed::Names, 1, "Escape") == "This key can't be used." && press(Deed::Names, 1, "Alt+F4") == "Alt + F4 stops the game.", "and what cannot be");
	ask = ask.With(0, 1);
	Check(sheet().parts[2].total == 1, "only what was changed");
	Keep(sheet(), "keys-changed");
	ask = ask.With(0, 0);
	Check(press(Deed::Map, 4) == "off" || KeyText(taste, Deed::Map) == "M", "the usual key back, also from another");
	Check(press(Deed::Forward, 3).empty() && KeyText(taste, Deed::Forward).empty() && press(Deed::Forward, 4).empty() && KeyText(taste, Deed::Forward) == "W", "none, and as usual again");
	ask.find = "saved";
	Check(sheet().parts[2].total == 0, "nothing found");
	ask.find = "ctrl + s";
	Check(sheet().parts[2].total >= 1, "found by the key", sheet().parts[2].total);
	Check(good, "well-formed");
	ask.taste = nullptr;
	Check(Wrong(MakeKeys(ask), ask).empty(), "without a taste nothing can be changed");
	for (uint32_t s : {WITH_NOTHING, WITH_ROAD, WITH_TRACK, WITH_BRUSH}) { const Part p = KeyHelp(taste, s); std::printf("     help: %zu lines, first %s: %s\n", p.rows.size(), p.rows[0].cells[0].text.c_str(), p.rows[0].cells[1].text.c_str()); good &= p.rows.size() >= 2 && p.rows.size() <= 14; }
	Check(good, "help in the corner");
	/* All windows exist. */
	auto w = Busy(3);
	Ask me;
	me.company = me.player = 1; me.taste = std::make_shared<Taste>();
	int windows = 0, acts = 0;
	for (size_t i = 0; i < size_t(Deed::COUNT); i++) {
		if (ActOf(Deed(i), me)) acts++;
		const auto a = WindowOf(Deed(i), me);
		if (!a || a->window == Window::Chat) continue; // From Together.
		windows++;
		const Sheet s = Make(*w, *a);
		if (s.gone || !Wrong(s, *a).empty()) { good = false; std::printf("     no window for %s\n", SpecOf(Deed(i)).word); }
	}
	Check(good && windows > 18 && acts > windows, "every key for a window opens one", windows);
}

/* ---------------------------------------------------------------- Dragging */

static Result Do(World &w, const Act &a) { Result r{true, "", {}, 0, 0, {}}; for (const Command &c : a.commands) { r = w.Do(c, Threads); if (!r.ok && !a.each) break; } return r; }

static void TestDrag()
{
	auto w = Rails(3);
	for (Kind kind : {Kind::Train, Kind::Road}) {
		const std::string word = kind == Kind::Train ? "trains: " : "road: ";
		/* Who has most of them. */
		std::map<uint8_t, int> many;
		std::map<uint8_t, std::vector<uint32_t>> of;
		if (kind == Kind::Train) for (auto &[id, t] : w->Rail()->trains) of[t.company].push_back(id); else for (auto &[id, v] : w->Roads()->vehicles) of[v.company].push_back(id);
		uint8_t c = 1;
		for (auto &[x, list] : of) if (list.size() > of[c].size()) c = x;
		const std::vector<uint32_t> &mine = of[c];
		Check(mine.size() >= 3, word + "there are some", double(mine.size()));
		if (mine.size() < 3) continue;
		Ask fleet, groups;
		fleet.window = Window::Fleet; groups.window = Window::Groups;
		fleet.company = fleet.player = groups.company = groups.player = c; fleet.kind = groups.kind = uint8_t(kind);
		auto tell = [&](auto what) { return kind == Kind::Train ? w->Do(By(groups, TrainCommand{what}), Threads) : w->Do(By(groups, TrafficCommand{what}), Threads); };
		const uint32_t north = tell(MakeGroup{"North", 0}).id, coal = tell(MakeGroup{"Coal", north}).id, south = tell(MakeGroup{"South", 0}).id;
		auto group = [&](uint32_t id) { return kind == Kind::Train ? w->Rail()->trains.at(id).group : w->Roads()->vehicles.at(id).group; };
		auto parent = [&](uint32_t id) { return kind == Kind::Train ? w->Rail()->groups.at(id).parent : w->Roads()->groups.at(id).parent; };
		auto at = [](uint64_t row, bool after = false) { Spot s; s.row = row; s.after = after; return s; };
		/* One, and then the chosen ones together. */
		auto one = Lift(*w, fleet, at(KeyOf(kind, mine[0])));
		Check(one && one->keys.size() == 1 && !one->text.empty(), word + "a vehicle can be picked up");
		Landing l = Over(*w, *one, groups, at(north));
		Check(l.ok && l.where == Landing::Where::Row && l.tip == "Into North" && Do(*w, l.act).ok && group(mine[0]) == north, word + "into a group: " + l.tip);
		Check(!Over(*w, *one, groups, at(north)).ok && Over(*w, *one, groups, at(north)).tip == "In North already", word + "it is there already");
		Ask chosen = fleet;
		for (int i = 0; i < 3; i++) chosen = Pick(chosen, KeyOf(kind, mine[size_t(i)]));
		auto three = Lift(*w, chosen, at(KeyOf(kind, mine[1])));
		l = Over(*w, *three, groups, at(coal));
		Check(three && three->keys.size() == 3 && l.ok && Do(*w, l.act).ok && group(mine[2]) == coal, word + "three at once: " + three->text);
		l = Over(*w, *three, fleet.With(2, int32_t(south)), at(NO_ROW));
		Check(l.ok && l.where == Landing::Where::All && Do(*w, l.act).ok && group(mine[0]) == south, word + "into the open list of a group");
		l = Over(*w, *three, groups, at(~0u));
		Check(l.ok && Do(*w, l.act).ok && !group(mine[0]), word + "out of all groups: " + l.tip);
		Check(!Over(*w, *three, fleet, at(KeyOf(kind, mine[0]))).ok && !Over(*w, *three, Ask{}, at(1)).ok, word + "nothing above the list of all, and above the land");
		Ask others = groups; others.kind = uint8_t(Kind::Ship);
		Check(!Over(*w, *three, others, at(0)).ok && !Over(*w, *three, others, at(0)).tip.empty(), word + "not among the groups of ships: " + Over(*w, *three, others, at(0)).tip);
		/* Groups. */
		auto g = Lift(*w, groups, at(north));
		Check(g && Over(*w, *g, groups, at(coal)).tip == "A group can't go into itself." && !Lift(*w, groups, at(0)) && !Lift(*w, groups, at(~0u)), word + "a group, but not into itself");
		l = Over(*w, *g, groups, at(south));
		Check(l.ok && Do(*w, l.act).ok && parent(north) == south && parent(coal) == north, word + "into another group: " + l.tip);
		l = Over(*w, *g, groups, at(0));
		Check(l.ok && Do(*w, l.act).ok && parent(north) == 0, word + "and out of it");
		/* Orders. */
		uint32_t id = 0;
		auto orders = [&] { const uint32_t list = kind == Kind::Train ? w->Rail()->trains.at(id).list : w->Roads()->vehicles.at(id).list; return kind == Kind::Train ? w->Rail()->lists.at(list).orders : w->Roads()->lists.at(list).orders; };
		for (uint32_t x : mine) { id = x; if (orders().size() >= 2) break; }
		std::vector<Order> now = orders();
		if (now.size() < 2) { Check(false, word + "one has orders"); continue; }
		while (now.size() < 5) now.push_back(now[now.size() - 2]);
		for (size_t i = 0; i < 5; i++) now[i].travel = int32_t(1000 + i); // So that each is another one.
		Check(tell(SetOrders{id, now}).ok, word + "five orders");
		Ask list;
		list.window = Window::Orders; list.company = list.player = c; list.kind = uint8_t(kind); list.about = id; list.other = 2;
		bool right = true;
		int moved = 0;
		for (int from = 0; from < 5; from++) for (int to = 0; to < 5; to++) for (bool after : {false, true}) {
			tell(SetOrders{id, now});
			const auto load = Lift(*w, list, at(uint64_t(from) + 1));
			if (!load) { right = false; continue; }
			const Landing x = Over(*w, *load, list, at(uint64_t(to) + 1, after));
			const int gap = to + after;
			std::vector<Order> want = now;
			const Order o = want[size_t(from)];
			want.erase(want.begin() + from); want.insert(want.begin() + (gap > from ? gap - 1 : gap), o);
			if (want == now) { right &= !x.ok; continue; }
			moved++;
			right &= x.ok && Do(*w, x.act).ok && orders() == want && (!x.act.go || orders()[x.act.go->other - 1] == now[1]);
		}
		Check(right && moved == 32, word + "an order to every other place", moved);
		tell(SetOrders{id, now});
		const auto load = Lift(*w, list, at(1));
		now.pop_back(); tell(SetOrders{id, now});
		Check(!Over(*w, *load, list, at(3)).ok, word + "not when somebody changed the list: " + Over(*w, *load, list, at(3)).tip);
		Check(!Lift(*w, list, at(99)) && !Lift(*w, list, at(0)), word + "nothing where there is no order");
	}

	/* Wagons, wildly. */
	uint8_t c = 1;
	size_t best = 0;
	std::map<uint8_t, size_t> many;
	for (auto &[id, t] : w->Rail()->trains) if (++many[t.company] > best) { best = many[t.company]; c = t.company; }
	uint32_t shed = 0;
	for (auto &[id, d] : w->Rail()->Plan()->depots) if (d.company == c && !shed) shed = id;
	Ask depot;
	depot.window = Window::Shed; depot.kind = uint8_t(Kind::Train); depot.company = depot.player = c; depot.about = shed;
	w->Do(By(depot, EconomyCommand{Borrow{}}), Threads);
	Ask shop = depot;
	shop.window = Window::Shop; shop.count = 200;
	uint32_t first = 0;
	for (auto &[id, t] : w->Rail()->trains) if (t.company == c && !first) first = id;
	int have = 0;
	for (int i = 0; i < 4; i++) have += w->Do(By(depot, TrainCommand{CopyTrain{first, shed, false}}), Threads).ok;
	Check(shed && have >= 2, "trains in a depot", have);
	auto cars = [&] { std::multiset<uint32_t> out; for (auto &[id, t] : w->Rail()->trains) if (t.company == c) for (const RailCar &x : t.cars) out.insert(x.id); return out; };
	const auto before = cars();
	uint32_t seed = 3;
	auto random = [&](size_t n) { seed = seed * 1664525 + 1013904223; return size_t(seed >> 8) % n; };
	int lifted = 0, landed = 0, refused = 0, odd = 0;
	for (int k = 0; k < 1500; k++) {
		const Sheet s = Make(*w, depot);
		const Part *yard = nullptr;
		for (const Part &p : s.parts) if (p.kind == Part::Kind::Strip) yard = &p;
		if (!yard || yard->rows.empty()) break;
		auto spot = [&] { const Row &r = yard->rows[random(yard->rows.size())]; Spot x; x.row = r.key; x.cell = random(12) ? r.cells[random(r.cells.size())].key : 0; x.after = random(2); return x; };
		if (!random(4)) { const Row &r = yard->rows[random(yard->rows.size())]; for (const Cell &x : r.cells) if (!x.gap && x.key && x.act && x.act->go && x.act->go->window == Window::Shed && !random(3)) { depot = *x.act->go; break; } continue; }
		const auto load = Lift(*w, depot, spot());
		if (!load) continue;
		lifted++;
		Spot to = spot();
		if (!random(10)) { to = Spot{}; to.row = NO_ROW; to.button = 20; }
		const Landing l = Over(*w, *load, depot, to);
		if (!l.ok) { refused++; if (!l.act.Nothing()) odd++; continue; }
		const Result r = Do(*w, l.act);
		if (!r.ok) { odd++; std::printf("     refused: %s   [%s, %s]\n", r.message.c_str(), load->text.c_str(), l.tip.c_str()); }
		landed++;
		if (l.act.go) depot = *l.act.go;
	}
	Check(lifted > 100 && landed > 80 && !odd, "wagons pulled about, and all that was promised was done", landed);
	Check(cars() == before, "no wagon was lost", double(before.size()));
	std::printf("     %d picked up, %d put down, %d not possible there\n", lifted, landed, refused);
	/* To sell: asked first. */
	const Sheet s = Make(*w, depot);
	for (const Part &p : s.parts) if (p.kind == Part::Kind::Strip) for (const Row &r : p.rows) for (const Cell &x : r.cells) if (!x.gap && x.key && x.act && x.act->go && x.act->go->window == Window::Shed) { // The name opens the window of the train.
		Spot a, sell;
		a.row = r.key; a.cell = x.key; sell.row = NO_ROW; sell.button = 23;
		const auto load = Lift(*w, depot, a);
		const Landing l = Over(*w, *load, depot, sell);
		Check(l.ok && l.ask && l.ask->input.need == Need::Sure && l.act.Nothing(), "above Sell it asks first");
		return;
	}
	Check(false, "a wagon to sell");
}

} // namespace rvui

int main(int count, char **words)
{
	const std::string part = count > 1 ? words[1] : "";
	if (part.empty() || part == "table") rvui::TestTable();
	if (part.empty() || part == "keyboard") rvui::TestKeyboard();
	if (part.empty() || part == "window") rvui::TestWindow();
	if (part.empty() || part == "drag") rvui::TestDrag();
	std::printf("%d failed\n", failures);
	return failures != 0;
}
