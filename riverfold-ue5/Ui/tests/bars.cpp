// The build bars: every button and choice, building with each tool in a world with companies, turning, and what stays in the hand.
#include "look.h"
#include "rvui/bars.h"
#include "rv/harbour.h"

namespace rvui {

static Ask Me(uint8_t company, std::shared_ptr<const Taste> taste = std::make_shared<Taste>()) { Ask a; a.company = company; a.player = 3; a.taste = taste; return a; }
static uint8_t Largest(const World &w)
{
	std::map<uint8_t, double> metres;
	for (const EdgePtr &e : w.Net()->edges) if (e && e->owner) metres[e->owner] += e->Length() * (e->kind == rv::Kind::Track ? 3 : 1);
	uint8_t best = 2;
	for (auto &[id, m] : metres) if (m > metres[best]) best = id;
	return best;
}
static const Button *Find(const Sheet &s, const std::string &text) { for (const Part &p : s.parts) for (const Button &b : p.buttons) if (b.text == text) return &b; return nullptr; }
static const Button *Find(const Sheet &s, BarItem item) { for (const Part &p : s.parts) for (const Button &b : p.buttons) if (b.id == int32_t(item)) return &b; return nullptr; }

/** Every button of every bar, and every choice in the window that it opens. */
static void TestLook()
{
	auto w = Busy(3);
	const uint8_t who = Largest(*w);
	std::map<std::string, int> wrong;
	std::set<std::string> pictures;
	int windows = 0;
	for (const BarLook &l : Bars()) {
		Check(BarExists(*w, l.bar), std::string("the bar ") + l.name);
		Bench bench;
		bench.Open(*w, Me(who), l.bar);
		const Sheet bar = Make(*w, bench.bar);
		if (const std::string bad = Wrong(bar, bench.bar); !bad.empty()) wrong[std::string(l.name) + ": " + bad]++;
		Keep(bar, std::string("bar-") + l.name);
		for (const Part &p : bar.parts) for (const Button &b : p.buttons) if (b.enabled && b.act.go && b.id < 90) {
			Bench own = bench;
			const bool took = own.Click(*w, b.act, true);
			if (b.id == int32_t(BarItem::Head)) { if (took) wrong["the headquarters are a window"]++; continue; }
			if (!took || !own.hand) { wrong[b.text + " takes no tool"]++; continue; }
			if (const Button *now = Find(Make(*w, own.bar), BarItem(b.id)); !now || !now->pressed) wrong[b.text + " is not pressed"]++;
			std::set<uint64_t> seen;
			std::vector<Ask> todo{own.hand->ask};
			while (!todo.empty() && seen.size() < 60) {
				const Ask a = todo.back();
				todo.pop_back();
				const Sheet s = Make(*w, a);
				if (!seen.insert(s.stamp ? s.stamp : DigestOf(s)).second) continue;
				windows++;
				if (const std::string bad = Wrong(s, a); !bad.empty()) wrong[b.text + ": " + bad]++;
				if (seen.size() == 1) Keep(s, std::string("tool-") + l.name + "-" + std::to_string(b.id));
				for (const Part &q : s.parts) for (const Button &c : q.buttons) {
					if (*c.picture) pictures.insert(c.picture);
					if (c.enabled && c.act.go && c.act.go->window == a.window) todo.push_back(*c.act.go);
				}
			}
		}
	}
	for (auto &[m, n] : wrong) std::printf("     wrong %d times: %s\n", n, m.c_str());
	std::printf("     %d windows, %zu pictures:", windows, pictures.size());
	for (const std::string &p : pictures) std::printf(" %s", p.c_str());
	std::printf("\n");
	/* Each name has its picture. */
	std::ifstream in(CHOICES);
	std::stringstream all;
	all << in.rdbuf();
	const std::string text = all.str();
	for (const std::string &p : pictures) if (!text.empty() && !std::regex_search(text, std::regex("\\b" + p + "\\b"))) wrong["no picture " + p]++;
	Check(wrong.empty(), "bars and choices are well-formed", double(wrong.size()));
}

/** Carries out what a click does, as the game would. */
static bool Carry(World &w, const Preview &p, const Reply &r, std::string &why, int64_t &paid)
{
	paid = 0;
	const Parallel threads = Threads;
	for (const Command &c : r.act.commands) { const Result x = w.Do(c, threads); if (!x.ok) { why = x.message; return false; } paid += x.cost; }
	(void)p;
	return true;
}

struct Used { int shown = 0, ok = 0, done = 0; std::map<std::string, int> no, refused; double slowest = 0, sum = 0; };
/** Uses the tools of all bars at places where a player would. */
static void TestUse(int nature)
{
	auto w = nature ? Busy(3, 1, 8, nature) : Rails(3);
	const uint8_t who = Largest(*w);
	const Parallel threads = Threads;
	Random random;
	random.state = 5 + uint64_t(nature);
	std::map<std::string, Used> used;
	std::map<std::string, int> wrong;
	const std::vector<std::pair<Window, BarItem>> ALL = nature == 5
		? std::vector<std::pair<Window, BarItem>>{{Window::WaterBar, BarItem::Dock}, {Window::WaterBar, BarItem::Shipyard}, {Window::WaterBar, BarItem::Canal}, {Window::WaterBar, BarItem::Buoy}}
		: std::vector<std::pair<Window, BarItem>>{{Window::RailBar, BarItem::Depot}, {Window::RailBar, BarItem::Station}, {Window::RailBar, BarItem::Signals}, {Window::RailBar, BarItem::Track}, {Window::RailBar, BarItem::Waypoint}, {Window::RailBar, BarItem::SecondTrack}, {Window::RailBar, BarItem::Loop},
			{Window::RoadBar, BarItem::Depot}, {Window::RoadBar, BarItem::BusStop}, {Window::RoadBar, BarItem::TruckStop}, {Window::RoadBar, BarItem::Road}, {Window::RoadBar, BarItem::Bridge}, {Window::RoadBar, BarItem::Tunnel}, {Window::RoadBar, BarItem::Paths},
			{Window::TramBar, BarItem::Depot}, {Window::TramBar, BarItem::TramTrack}, {Window::TramBar, BarItem::TramStop}, {Window::AirBar, BarItem::Airport}, {Window::AirBar, BarItem::Heliport}, {Window::LandBar, BarItem::Raise}, {Window::LandBar, BarItem::Flatten}};
	auto may = [](const std::string &m) { for (const char *x : {"train", "vehicle", "bus", "truck", "tram", "aircraft", "Aircraft", "ship", "Somebody", "drives", "is there now", "tunnel just below"}) if (m.find(x) != std::string::npos) return true; return false; };
	for (const auto &[bar, item] : ALL) {
		Used &u = used[std::to_string(int(bar)) + "/" + std::to_string(int(item))];
		const double start = Now();
		for (int n = 0; n < 60 && Now() - start < 2500; n++) {
			Bench b;
			b.Open(*w, Me(who), bar);
			const Sheet s = Make(*w, b.bar);
			b.Click(*w, Find(s, item)->act, true);
			if (!b.hand) { wrong["no tool"]++; break; }
			for (int k = int(random.Below(4)); k > 0; k--) {
				const Sheet panel = Make(*w, b.hand->ask);
				std::vector<const Button *> list;
				for (const Part &p : panel.parts) for (const Button &x : p.buttons) if (x.enabled && x.act.go && x.act.go->window == b.hand->ask.window) list.push_back(&x);
				if (!list.empty()) b.Click(*w, list[random.Below(uint32_t(list.size()))]->act, false);
			}
			const bool takes = item != BarItem::Raise && item != BarItem::Flatten && item != BarItem::Waypoint && item != BarItem::Buoy && random.Below(8) == 0;
			if (takes) b.Click(*w, Find(Make(*w, b.bar), BarItem::TakeAway)->act, true);
			/* A place: near what it belongs to, or somewhere. */
			const Network &net = *w->Net();
			Vec2 at{double(random.Below(7000)) - 3500, double(random.Below(7000)) - 3500}, along{1, 0};
			const rv::Kind like = bar == Window::RailBar ? rv::Kind::Track : rv::Kind::Road;
			if (bar == Window::WaterBar) {
				for (int i = 0; i < 400; i++) { const Vec2 p{double(random.Below(7800)) - 3900, double(random.Below(7800)) - 3900}; if (w->land.Water(p.x, p.y) != Terrain::NO_WATER || w->land.Water(p.x + 60, p.y) == Terrain::NO_WATER) continue; at = p + Vec2{item == BarItem::Buoy ? 300.0 : 30.0, 0}; break; }
			} else if (bar != Window::AirBar && random.Below(6)) for (int i = 0; i < 400; i++) if (const Edge *e = net.GetEdge(random.Below(uint32_t(net.edges.size()))); e && e->kind == like && (e->owner == who || (e->owner == 0 && like == rv::Kind::Road)) && (bar != Window::TramBar || item == BarItem::TramTrack || random.Below(30) == 0 || e->tram || e->road == RoadKind::Tramway)) {
				const double s = random.Below(uint32_t(e->Length() * 100)) / 100.0;
				along = e->path.Direction(s);
				at = e->path.At(s) + along.Left() * (double(random.Below(item == BarItem::Depot ? 60 : 8)) - (item == BarItem::Depot ? 30 : 4));
				break;
			}
			if (random.Below(3) == 0) Wheel(*b.hand, int(random.Below(9)) - 4);
			std::string why;
			auto frame = [&](Vec2 p, bool down) {
				Hand look = *b.hand;
				look.at = p; look.over = true;
				const double t0 = Now();
				const Preview seen = See(*w, look);
				const double took = Now() - t0;
				u.slowest = std::max(u.slowest, took); u.sum += took;
				if (seen.shown) {
					u.shown++; u.ok += seen.ok;
					if (!seen.ok) u.no[seen.problem]++;
					if (seen.what.empty() || seen.ok != seen.problem.empty()) wrong[std::to_string(int(item)) + " words: " + seen.what + ", " + seen.problem]++;
					for (const Mark &m : seen.marks) if (m.points.empty() || (m.shape == Mark::Shape::Spot) != (*m.icon != 0) || m.wide <= 0) wrong[std::to_string(int(item)) + " a strange mark"]++;
				}
				Reply r = Use(*w, *b.hand, {p, true, down, 300, 0.05});
				b.hand = r.hand;
				if (!r.act.commands.empty()) {
					int64_t paid = 0;
					const int64_t before = w->Money()->companies.at(who).cash;
					const bool ok = Carry(*w, seen, r, why, paid);
					u.done += ok;
					if (!ok && !may(why)) u.refused[why]++;
					(void)before;
					b.Built(*w, ok);
				}
			};
			const bool draws = b.hand->ask.window == Window::Draw && !takes;
			if (draws) {
				const double far = 60 + random.Below(200);
				Vec2 to = at + along * far + along.Left() * (item == BarItem::SecondTrack || item == BarItem::Loop ? 0.0 : double(random.Below(200)) - 100);
				frame(at, false); frame(at, true); frame(at, false);
				frame(to, false); frame(to, true);
				if (random.Below(2)) frame(to + Vec2{double(random.Below(80)) - 40, 30}, true);
				frame(to, false);
				if (random.Below(2)) { to = to + along * 90; frame(to, false); frame(to, true); frame(to, false); }
				b.Cancel();
			} else {
				frame(at, false); frame(at, true);
				if (random.Below(4) == 0) frame(at + along * 160, true);
				frame(at, false);
			}
			if (random.Below(3) == 0) w->Do({3, Undo{}, who}, threads);
			for (int i = 0; i < 3; i++) w->Step(&threads);
			w->changed.clear();
		}
	}
	int refused = 0;
	for (auto &[name, u] : used) {
		std::printf("     %s: shown %d, possible %d, done %d, slowest %.1f ms, usually %.1f\n", name.c_str(), u.shown, u.ok, u.done, u.slowest, u.sum / std::max(1, u.shown));
		for (auto &[m, n] : u.refused) { refused += n; std::printf("       refused %d times: %s\n", n, m.c_str()); }
		if (std::getenv("WHY")) for (auto &[m, n] : u.no) std::printf("       %d times: %s\n", n, m.c_str());
		Check(u.done > 0, "tool " + name + " was used", u.done);
	}
	for (auto &[m, n] : wrong) std::printf("     wrong %d times: %s\n", n, m.c_str());
	Check(refused == 0, "what the preview allows is done", refused);
	Check(wrong.empty(), "previews are well-formed", double(wrong.size()));
	std::string problem;
	Check(Unpack(Pack(*w->Freeze(), {}, 1, Threads), Threads, problem) != nullptr, "the game can still be saved and loaded " + problem);
}

/** Turning, the bar that stays open, the switch, what is remembered, and the keys. */
static void TestBench()
{
	auto w = Rails(3);
	const uint8_t who = Largest(*w);
	auto taste = std::make_shared<Taste>();
	const Ask me = Me(who, taste);
	Bench b;
	auto press = [&](BarItem item) { const Sheet s = Make(*w, b.bar); const Button *x = Find(s, item); return x && b.Click(*w, x->act, true); };
	auto choose = [&](const std::string &text) { const Sheet s = Make(*w, b.hand->ask); const Button *x = Find(s, text); return x && x->enabled && b.Click(*w, x->act, false); };
	b.Open(*w, me, Window::RoadBar);
	Check(b.bar.window == Window::RoadBar && !b.hand, "a bar opens without a tool");
	Check(press(BarItem::Depot) && b.hand && b.hand->ask.window == Window::PlaceDepot && b.hand->ask.tab == 1, "the depot of the road bar is for buses and trucks");
	const Sheet kinds = Make(*w, b.hand->ask);
	Check(Find(kinds, "Buses and trucks")->pressed && std::string(Find(kinds, "Buses and trucks")->picture) == "DepotRoad" && Find(kinds, "Trains") && Find(kinds, "Trams") && Find(kinds, "Ships"), "the window has a picture for each kind of depot");
	/* Beside a road of a town: on the side of the mouse, and with Ctrl and the wheel on the other. */
	int sides = 0, tried = 0;
	for (const EdgePtr &e : w->Net()->edges) if (e && e->kind == rv::Kind::Road && !e->one_way && e->Length() > 60 && tried < 400) {
		const Vec2 on = e->path.At(e->Length() / 2), out = e->path.Direction(e->Length() / 2).Left();
		Hand h = *b.hand;
		h.at = on + out * 9; h.over = true;
		const Preview left = See(*w, h);
		Hand t = h;
		Wheel(t, 1);
		tried++;
		const Preview right = See(*w, t);
		if (!left.ok || !right.ok || left.commands.empty() || right.commands.empty()) continue; // Without a command it shows a depot that stands there already.
		auto side = [&](const Preview &p) { const RoadDraft &d = std::get<BuildRoads>(p.commands.back().what).draft; return out.Dot(Vec2{d.x / 1000.0, d.y / 1000.0} - on); };
		if (side(left) > 0 && (side(right) < 0) == (t.ask.Filter(0) % 2 == 0)) sides++;
	}
	Check(sides > 3, "a depot comes on the side of the mouse, and the wheel puts it on the other", sides);
	/* The bar stays, and the tool too. */
	b.Built(*w, true);
	Check(b.hand && b.bar.window == Window::RoadBar, "after building the tool stays in the hand");
	Taste away; away.keep_tool = false;
	b.Remember(away); b.Built(*w, true);
	Check(!b.hand && b.bar.window == Window::RoadBar && !b.bar.about, "or it is put away, and the bar stays");
	b.Remember(*taste);
	/* Choices are kept. */
	press(BarItem::BusStop);
	Check(choose("Yard with bays") && choose("7"), "bays for buses");
	Check(press(BarItem::Depot) && press(BarItem::BusStop) && Find(Make(*w, b.hand->ask), "7")->pressed, "a tool is as it was left");
	Check(press(BarItem::BusStop) && !b.hand, "the same button puts it away");
	/* Another kind of road, for the tool in the hand as well. */
	press(BarItem::Road);
	{ const Sheet s = Make(*w, b.bar); Given g; g.number = int(RoadKind::Avenue); b.Click(*w, Find(s, BarItem::Kind)->Do(g), true); }
	Check(b.hand && Find(Make(*w, b.hand->ask), "Avenue")->pressed && Find(Make(*w, b.bar), BarItem::Kind)->text == "Avenue", "the kind on the bar is the kind in the hand");
	/* Beside the line, and back. */
	Check(choose("Beside it") && b.hand->ask.window == Window::Beside, "the window for what comes beside the line");
	b.Cancel();
	Check(b.hand && b.hand->ask.window == Window::Draw && b.bar.about == uint32_t(BarItem::Road), "and back to the line");
	/* Keys. */
	const Ask before = b.hand->ask;
	Check(b.Scopes() == WITH_ROAD && b.Key(*w, me, Deed::OneWay) && Find(Make(*w, b.hand->ask), "One way")->pressed, "a key is a button");
	Check(b.Key(*w, me, Deed::Station) && b.bar.window == Window::RailBar && b.hand->ask.window == Window::PlaceStation, "a key takes a tool, and opens its bar");
	Check(b.Scopes() == WITH_PLACE && b.Key(*w, me, Deed::More) && Find(Make(*w, b.hand->ask), "3")->pressed && b.Key(*w, me, Deed::Fewer) && Find(Make(*w, b.hand->ask), "2")->pressed, "more and fewer tracks");
	b.hand->ask.other = 5;
	Check(b.Key(*w, me, Deed::TurnIt) && b.hand->ask.Filter(3) == 7, "turning by hand goes on from how it lay", b.hand->ask.Filter(3));
	for (int i = 0; i < 30; i++) Wheel(*b.hand, 1);
	Check(b.hand->ask.Filter(3) == 13, "all the way round", b.hand->ask.Filter(3));
	Check(choose("By itself") && !b.hand->ask.Filter(3), "and by itself again");
	Check(!b.Key(*w, me, Deed::Map), "other keys are not for the bars");
	/* Cancel: first what was begun, then the tool, then the bar. */
	b.Key(*w, me, Deed::Track);
	Reply r = Use(*w, *b.hand, {{0, 0}, true, true, 300, 0.05}); b.hand = r.hand;
	r = Use(*w, *b.hand, {{0, 0}, true, false, 300, 0.05}); b.hand = r.hand;
	Check(b.hand->line.on && b.Cancel() && b.hand && !b.hand->line.on && b.Cancel() && !b.hand && b.bar.window == Window::RailBar && b.Cancel() && b.bar.window == Window::None && !b.Cancel(), "the right button takes one step back each time");
	(void)before;
}

/** What stands behind a word beside the mouse. */
static std::string ToldBy(const Preview &p, const std::string &what) { for (const Row &r : p.facts) if (r.cells[0].text == what) return r.cells[1].text; return {}; }

/** A bridge that closes the water for ships says so before it is built, and the choices beside it help. */
static void TestBelow()
{
	auto w = Rails(0);
	const uint8_t who = Largest(*w);
	Bench b;
	b.Open(*w, Me(who), Window::RoadBar);
	b.Click(*w, Find(Make(*w, b.bar), BarItem::Road)->act, true);
	auto told = ToldBy;
	auto wet = [&](Vec2 p) { return w->land.Water(p.x, p.y) != Terrain::NO_WATER; };
	int low = 0, opened = 0, dry = 0, wrong = 0;
	Random random;
	random.state = 5;
	const ChartPtr chart = w->Fleet()->Water();
	for (int n = 0; n < 60000 && (low < 6 || dry < 20); n++) {
		const Vec2 at{double(random.Below(7000)) - 3500, double(random.Below(7000)) - 3500};
		const double turn = random.Below(24) * 0.2618;
		const Vec2 way{std::cos(turn), std::sin(turn)};
		const Vec2 from = at - way * 90, to = at + way * 90;
		if (wet(from) || wet(to) || std::abs(w->land.Height(from.x, from.y) - w->land.Height(to.x, to.y)) > 6) continue;
		const bool deep = chart->Depth(at) > 2 && chart->Depth(at + way * 16) > 2 && chart->Depth(at - way * 16) > 2;
		bool any = false;
		for (int d = -90; d <= 90; d += 5) any |= wet(at + way * d);
		if (deep ? low >= 6 : any || dry >= 20) continue;
		Hand h = *b.hand;
		h.line = {}; h.line.on = true; h.line.from = from; h.at = to; h.over = true;
		const Preview p = See(*w, h);
		if (!p.ok) { if (std::getenv("WHY")) std::printf("     %s%s\n", deep ? "over water: " : "", p.problem.c_str()); continue; }
		const std::string look = told(p, "Look out");
		if (!deep) { dry++; wrong += !look.empty() || !told(p, "Ships below it").empty(); continue; }
		if (look.empty()) continue;
		low++;
		if (low == 1) std::printf("     %s\n", look.c_str());
		h.ask = Find(Make(*w, h.ask), "Opens for ships")->act.go.value_or(h.ask);
		const Preview q = See(*w, h);
		opened += q.ok && told(q, "Look out").empty();
	}
	Check(low >= 2, "a low bridge says that no ship fits below", low);
	Check(opened > 0, "one that opens does not", opened);
	Check(dry >= 20 && !wrong, "and on dry land nobody hears of ships", wrong);
}

/** Curves where two tracks cross: both with one click, or one of them, and elsewhere the reason why not. */
static void TestSlip()
{
	auto w = Rails(3);
	const uint8_t who = Largest(*w);
	Bench b;
	b.Open(*w, Me(who), Window::RailBar);
	b.Click(*w, Find(Make(*w, b.bar), BarItem::Slip)->act, true);
	auto switches = [&] { int n = 0; for (const NodePtr &x : w->Net()->nodes) n += x && x->edges.size() > 2 && w->Net()->GetEdge(x->edges[0])->kind == rv::Kind::Track; return n; };
	int crossed = 0, two = 0, one = 0, none = 0;
	std::string why;
	const auto edges = w->Net()->edges; // As it was before the crossings.
	for (const EdgePtr &e : edges) {
		if (!e || e->kind != rv::Kind::Track || e->owner != who || e->Length() < 300 || crossed >= 2) continue;
		const Vec2 m = e->path.At(e->Length() / 2), along = e->path.Direction(e->Length() / 2), way = along * std::cos(0.35) + along.Left() * std::sin(0.35);
		auto seen = [&] { Hand h = *b.hand; h.at = m + Vec2{2, 1}; h.over = true; return See(*w, h); };
		if (!crossed) none += !seen().ok && seen().problem.find("must cross") != std::string::npos;
		Draft d;
		d.kind = rv::Kind::Track; d.steady = true;
		const Vec2 from = m - way * 120, to = m + way * 120;
		d.ax = int32_t(from.x * 1000); d.ay = int32_t(from.y * 1000); d.bx = int32_t(to.x * 1000); d.by = int32_t(to.y * 1000);
		if (!w->Do({who, Build{d}, who}, Threads).ok || SlipsAt(*w->Net(), m, true, why).empty()) continue;
		const int before = switches();
		if (crossed) b.Click(*w, Find(Make(*w, b.hand->ask), "One curve")->act, false);
		const Preview p = seen();
		if (!p.ok) { std::printf("     %s\n", p.problem.c_str()); continue; }
		Reply r;
		int64_t paid = 0;
		for (const bool down : {false, true}) { r = Use(*w, *b.hand, {m + Vec2{2, 1}, true, down, 300, 0.05}); b.hand = r.hand; }
		if (!Carry(*w, p, r, why, paid)) { std::printf("     refused: %s\n", why.c_str()); continue; }
		(crossed++ ? one : two) = switches() - before;
	}
	Check(none >= 1, "where no tracks cross it says so", none); // More than once when the first tracks had no room for a crossing.
	Check(two == 4, "a slip with both curves has four switches", two);
	Check(one == 2, "one with one curve has two", one);
}

/** A road between two towns says that it connects them, and only when they were apart. */
static void TestConnects()
{
	auto w = Busy(3);
	const uint8_t who = Largest(*w);
	Bench b;
	b.Open(*w, Me(who), Window::RoadBar);
	b.Click(*w, Find(Make(*w, b.bar), BarItem::Road)->act, true);
	int right = 0, wrong = 0, same = 0;
	/* Which towns are joined by roads now, counted in another way than the tool does. */
	const NetworkPtr net = w->Net();
	std::vector<uint32_t> group(net->nodes.size());
	for (size_t i = 0; i < group.size(); i++) group[i] = uint32_t(i);
	for (bool more = true; more;) { more = false; for (const EdgePtr &e : net->edges) if (e && e->kind == rv::Kind::Road && !SpecOf(e->road).path && group[e->a] != group[e->b]) { group[e->a] = group[e->b] = std::min(group[e->a], group[e->b]); more = true; } }
	struct End { const TownData *town; Vec2 p; uint32_t group; };
	std::vector<End> ends;
	for (auto &[id, t] : w->Cities()->list) if (const rv::Hit h = net->Nearest(t.Centre(), 250, rv::Kind::Road); h.edge)
		for (uint32_t n = 0; n < net->nodes.size(); n++) if (const Node *at = net->GetNode(n); at && group[n] == group[net->GetEdge(h.edge)->a] && at->edges.size() == 1 && net->GetEdge(at->edges[0])->kind == rv::Kind::Road && (at->p.XY() - t.Centre()).Length() < t.Radius() + 300) ends.push_back({&t, at->p.XY(), group[n]});
	int looks = 0;
	for (const End &x : ends) for (const End &y : ends) if (const double far = (x.p - y.p).Length(); &x < &y && far > 100 && far < 2500 && looks < 400 && (x.group != y.group ? right < 1 : same < 1)) {
		Hand h = *b.hand;
		h.line = {}; h.line.on = true; h.line.from = x.p; h.at = y.p; h.over = true;
		looks++;
		const Preview p = See(*w, h);
		if (!p.ok) continue;
		std::string told;
		for (const Row &r : p.facts) if (r.cells[0].text == "Connects") told = r.cells[1].text;
		if (x.group == y.group) { same++; wrong += !told.empty(); continue; }
		if (!right++) std::printf("     Connects: %s\n", told.c_str());
		wrong += told.empty();
	}
	Check(right > 0 && same > 0, "roads between towns and inside one can be drawn", right * 100 + same);
	Check(!wrong, "only a road between towns that were apart says that it connects them", wrong);
}

/** A line of points, as smooth as before, and depots that bring their own road or track. */
static void TestLine()
{
	auto w = Rails(3);
	const uint8_t who = Largest(*w);
	const Parallel threads = Threads;
	w->Do({3, EconomyCommand{Borrow{}}, who}, threads);
	Bench b;
	b.Open(*w, Me(who), Window::RoadBar);
	b.Click(*w, Find(Make(*w, b.bar), BarItem::Road)->act, true);
	auto frame = [&](Vec2 p, bool down) { Reply r = Use(*w, *b.hand, {p, true, down, 200, 0.05}); b.hand = r.hand; bool ok = true; for (const Command &c : r.act.commands) ok &= w->Do(c, threads).ok; if (!r.act.commands.empty()) b.Built(*w, ok); return !r.act.commands.empty() && ok; };
	/* Somewhere on empty land. */
	int chains = 0, joined = 0, arrived = 0, houses = 0, built = 0, quiet = 0, talks = 0;
	Random random;
	random.state = 3;
	for (int n = 0; n < 200 && (chains < 5 || arrived < 5); n++) {
		const Vec2 at{double(random.Below(6000)) - 3000, double(random.Below(6000)) - 3000};
		if (w->Net()->Nearest(at, 300, rv::Kind::Road).edge) continue;
		b.hand->line = {};
		frame(at, true); frame(at, false);
		if (!frame(at + Vec2{100, 0}, true)) if (!frame(at + Vec2{100, 0}, false)) continue;
		quiet += !See(*w, *b.hand).shown; frame(at + Vec2{101, 0}, false); quiet += !See(*w, *b.hand).shown;
		frame(at + Vec2{110, 0}, false); talks += See(*w, *b.hand).shown; built++;
		const Vec2 from = b.hand->line.from;
		if (!b.hand->line.on || (from - at - Vec2{100, 0}).Length() > 3) continue;
		/* The next point, and it arrives in the direction in which the player pulls. */
		const Vec2 to = at + Vec2{190, 60};
		frame(to, true); frame(to + Vec2{0, 40}, true);
		if (!frame(to + Vec2{0, 40}, false)) continue;
		chains++;
		const Snap s = FindSnap(*w->Net(), rv::Kind::Road, to);
		if (s.type == Snap::AtNode) { const Node &e = *w->Net()->GetNode(s.id); const Vec2 way = w->Net()->GetEdge(e.edges[0])->Away(e.id) * -1; arrived += way.y > 0.95; }
		joined += b.hand->line.on;
		(void)houses;
	}
	Check(chains >= 5 && joined == chains, "a road of several points goes on from its end", chains);
	Check(arrived == chains, "and arrives in the chosen direction", arrived);
	Check(quiet == built * 2 && talks == built, "nothing is said about the next piece until the mouse goes away from what was just built", built);
	/* Depots away from everything bring their own road or track, and so near a track. */
	for (const auto &[bar, tab] : {std::pair{Window::RailBar, 0}, std::pair{Window::RoadBar, 1}, std::pair{Window::TramBar, 2}}) {
		b.Open(*w, Me(who), bar);
		b.Click(*w, Find(Make(*w, b.bar), BarItem::Depot)->act, true);
		int done = 0, loose = 0, seen = 0;
		for (int n = 0; n < 60 && !tab && seen < 3; n++) {
			Hand h = *b.hand;
			h.over = true; h.at = {double(random.Below(6000)) - 3000, double(random.Below(6000)) - 3000};
			if (const Preview p = See(*w, h); p.ok && !w->Net()->Nearest(h.at, 60, rv::Kind::Track).edge) { seen++; loose += ToldBy(p, "Look out").find("not joined") == 0; }
		}
		if (!tab) Check(seen && loose == seen, "a depot for trains away from every track says that nothing leads to it", loose);
		for (int n = 0; n < 60 && done < 3; n++) done += frame({double(random.Below(6000)) - 3000, double(random.Below(6000)) - 3000}, true) || (frame({0, 0}, false), false);
		Check(done >= 1, "a depot on open land, kind " + std::to_string(tab), done);
	}
	b.Open(*w, Me(who), Window::RailBar);
	b.Click(*w, Find(Make(*w, b.bar), BarItem::Depot)->act, true);
	int beside = 0, tried = 0;
	for (const EdgePtr &e : w->Net()->edges) if (e && e->kind == rv::Kind::Track && e->owner == who && e->Length() > 150) {
		if (tried++ > 60) break;
		Hand h = *b.hand;
		h.over = true; h.at = e->path.At(e->Length() / 2) + e->path.Direction(e->Length() / 2).Left() * 14;
		const Preview p = See(*w, h);
		beside += p.ok && p.commands.size() == 2 && ToldBy(p, "Look out").empty();
		if (!p.ok && std::getenv("WHY")) std::printf("       %s\n", p.problem.c_str());
	}
	std::printf("     beside %d of %d tracks a depot is possible\n", beside, tried);
	Check(beside > 0, "a depot beside a track brings its switch", beside);
}

/** A whole line from two clicks: two proposals, a point in between, and the button that builds it. */
static void TestWhole()
{
	const Parallel threads = Threads;
	for (Window bar : {Window::RailBar, Window::RoadBar}) {
		auto w = Rails(3); // Each in the same world: the tracks of the first part cut up the land for the roads.
		const uint8_t who = Largest(*w);
		const_cast<Economy &>(*w->Money()).settings[Setting::Unlimited] = 1;
		Random random;
		random.state = 11;
		const std::string name = bar == Window::RailBar ? "track: " : "road: ";
		const rv::Kind kind = bar == Window::RailBar ? rv::Kind::Track : rv::Kind::Road;
		Bench b;
		b.Open(*w, Me(who), bar);
		b.Click(*w, Find(Make(*w, b.bar), BarItem::WholeLine)->act, true);
		std::string said;
		auto frame = [&](Vec2 p, bool down) {
			Reply r = Use(*w, *b.hand, {p, true, down, 300, 0.05});
			b.hand = r.hand; said = r.say;
			if (r.act.commands.empty()) return false;
			std::string why;
			int64_t paid = 0;
			const bool ok = Carry(*w, {}, r, why, paid);
			if (!ok) said = why;
			b.Built(*w, ok);
			return ok;
		};
		auto press = [&](int id) { for (const Sheet s = Make(*w, b.hand->ask); const Part &p : s.parts) for (const Button &x : p.buttons) if (x.id == id) { b.Click(*w, x.act, false); return; } };
		auto click = [&](Vec2 p) { frame(p, true); frame(p, false); };
		/* Across an own track: over it, or it says that trains wait there. */
		int over = 0, level = 0, wrong = 0;
		if (kind == rv::Kind::Track) for (const EdgePtr &e : w->Net()->edges) {
			if (!e || e->kind != kind || e->owner != who || e->Length() < 100 || over + level >= 8) continue;
			const Vec2 m = e->path.At(e->Length() / 2), side = e->path.Direction(e->Length() / 2).Left();
			b.hand->line = {};
			click(m + side * 900); click(m - side * 900);
			const Preview p = See(*w, *b.hand);
			if (!p.ok || !b.hand->line.ends) continue;
			double least = 1e9, apart = 0;
			for (const Mark &x : p.marks) if (x.tone == Tone::Good) for (const Vec3 &q : x.points) if (const rv::Hit h = NearestOf(*e, q.XY()); h.distance < least) { least = h.distance; apart = std::abs(e->Z(h.s) - q.z); }
			if (least > 3) continue;
			const bool warns = ToldBy(p, "Look out").find("it crosses") == 0;
			(warns ? level : over)++;
			wrong += apart < 1 && !warns;
		}
		if (kind == rv::Kind::Track) Check(over + level > 2 && !wrong, "a track across an own one goes over it, or says that trains wait there", over * 100 + level * 10 + wrong);
		b.hand->line = {};
		auto text = [&](int id) { for (const Sheet sheet = Make(*w, b.hand->ask); const Part &p : sheet.parts) for (const Button &x : p.buttons) if (x.id == id) return x.text; return std::string(); };
		int lines = 0, priced = 0, still = 0, both = 0, pulled = 0, led = 0, away = 0, tried = 0, built = 0, on_ends = 0;
		double slowest = 0;
		std::map<std::string, int> no;
		const int enough = kind == rv::Kind::Track ? 8 : 24; // The world changes with the rules. Of eight roads the share is luck, and tracks take long.
		for (int n = 0; n < enough * 10 && lines < enough; n++) {
			const Vec2 at{double(random.Below(6400)) - 3200, double(random.Below(6400)) - 3200}, to{double(random.Below(6400)) - 3200, double(random.Below(6400)) - 3200};
			if ((to - at).Length() < 1500 || w->land.Water(at.x, at.y) != Terrain::NO_WATER || w->land.Water(to.x, to.y) != Terrain::NO_WATER || w->Net()->Nearest(at, 60, kind).edge || w->Net()->Nearest(to, 60, kind).edge) continue;
			b.hand->line = {};
			press(40);
			click(at);
			const Preview before = See(*w, *b.hand);
			if (before.ok) Check(false, name + "a beginning alone builds nothing");
			click(to);
			const double t0 = Now();
			Preview p = See(*w, *b.hand);
			slowest = std::max(slowest, Now() - t0);
			if (!b.hand->line.ends) { Check(false, name + "two clicks are enough " + said); break; }
			if (!p.ok) {
				/* There is always something to pull, also where the game found nothing. */
				no[p.problem]++;
				bool red = false;
				for (const Mark &m : p.marks) red |= m.tone == Tone::Bad && m.points.size() > 1;
				if (p.lacks || !p.where || !red) Check(false, name + "it shows where: " + p.problem);
				continue;
			}
			lines++;
			auto pale = [&](const Preview &x) { int count = 0; for (const Mark &m : x.marks) count += m.tone == Tone::Dim && m.points.size() > 1; return count > 0; };
			both += pale(p);
			/* The window shows what both ways cost, without a click and without the mouse over a button. */
			frame(at, false);
			const std::array<int64_t, 2> &prices = b.hand->ask.prices;
			priced += p.commands.size() == 1 && prices[0] == p.cost && (prices[1] >= 0) == pale(p) && (!pale(p) || ToldBy(p, "Price of the flat way") == Cash(prices[1]))
				&& text(40) == "Cheap: " + Cash(prices[0]) && text(45) == "Build it for " + Cash(prices[0]);
			/* The mouse on its way to the button asks no new question. */
			Hand there = *b.hand;
			there.at = there.at + Vec2{500, 300};
			still += Think(*w, there).key == Think(*w, *b.hand).key;
			/* Pull the line in the middle, 150 m aside, and to the other side when a hill is in the way. */
			std::vector<Vec3> line;
			for (const Mark &m : p.marks) if (m.tone == Tone::Good && m.points.size() > 1) line.insert(line.end(), m.points.begin(), m.points.end());
			const Vec2 middle = line[line.size() / 2].XY();
			bool found = false, gone = true;
			for (double side : {150.0, -150.0}) if (!found) {
				const Vec2 aside = middle + (to - at).Unit().Left() * side;
				frame(middle, true); frame(aside, true); frame(aside, false);
				const Preview other = See(*w, *b.hand);
				double least = 1e9;
				for (const Mark &m : other.marks) if (m.tone == Tone::Good) for (const Vec3 &q : m.points) least = std::min(least, (q.XY() - aside).Length());
				found = other.ok;
				led += found && b.hand->line.through.size() == 1 && least < 6;
				click(aside);
				gone &= b.hand->line.through.empty();
			}
			pulled += found; away += gone;
			/* Building, only with the button. */
			click(at + (to - at).Unit().Left() * 900);
			const auto was = w->Net();
			if (lines % 2) press(41);
			p = See(*w, *b.hand);
			if (!p.ok) continue;
			tried++;
			press(45);
			built += frame({0, 0}, false) && w->Net() != was && !b.hand->line.on;
			on_ends += FindSnap(*w->Net(), kind, at).type == Snap::AtNode && FindSnap(*w->Net(), kind, to).type == Snap::AtNode;
			if (b.hand->line.on) std::printf("     %s\n", said.c_str());
		}
		std::printf("     %s%d lines, both ways %d, led %d, point away %d, built %d of %d with both ends %d, slowest %.0f ms\n", name.c_str(), lines, both, led, away, built, tried, on_ends, slowest);
		for (auto &[why, times] : no) std::printf("       %d times: %s\n", times, why.c_str());
		Check(lines * 4 >= enough * 3, name + "the game finds a way", lines);
		Check(both * 8 >= enough * 3, name + "and often a second one, paler", both);
		Check(priced == lines, name + "the window shows the price of both ways", priced);
		Check(still == lines, name + "the mouse moves without a new answer", still);
		Check(pulled * 8 >= enough * 3 && led == pulled && away == lines, name + "a pull leads it over another place, a click takes that back", led);
		Check(tried >= 5 && built >= tried - 1 && on_ends == built, name + "the button builds it from end to end", built);
		/* Others build all the time. Far away that changes nothing. Beside the line the game looks once more, and the click is not lost. */
		int far_away = 0, once_more = 0, dearer = 0;
		Random places;
		places.state = 5;
		for (int n = 0; n < 200 && dearer < 2; n++) {
			const Vec2 at{double(places.Below(6400)) - 3200, double(places.Below(6400)) - 3200}, to = at + Vec2{1800, 300}, middle = (at + to) * 0.5;
			auto street = [&](Vec2 m) { Draft d; d.ax = Mm(m.x); d.ay = Mm(m.y); d.bx = Mm(m.x + 60); d.by = Mm(m.y + 10); return w->Do({0, Build{d}, who}, Threads).ok; };
			b.hand->line = {};
			if (to.x > 3200) continue;
			click(at); click(to);
			const Preview p = See(*w, *b.hand);
			if (!p.ok) continue;
			Vec2 beside = middle;
			for (const Mark &m : p.marks) if (m.tone == Tone::Good) for (const Vec3 &q : m.points) if ((q.XY() - middle).Length() < (beside - middle).Length() || beside == middle) beside = q.XY();
			const bool last = far_away > 1 && once_more > 1;
			if (far_away < 2 ? !street(at + Vec2{0, at.y > 0 ? -900.0 : 900.0}) : !street(beside + Vec2{0, 25})) continue;
			press(45);
			if (last) { b.hand->ask = b.hand->ask.With(12, 0); b.hand->line.price = 1; }
			const bool at_once = frame({0, 0}, false);
			if (far_away < 2) { Check(at_once, name + "it builds at once when something was built far away " + said); far_away++; continue; }
			Check(!at_once && b.hand->line.on, name + "it looks again when something was built beside it");
			const Preview after = See(*w, *b.hand);
			if (!after.ok) continue;
			const int64_t paid = p.cost.value_or(0);
			const bool dear = last || after.cost.value_or(0) > paid + paid / 20; // The street beside it can need a bridge.
			const bool then = frame({0, 0}, false);
			if (dear) { Check(!then && b.hand->line.on && said.find("costs more") != std::string::npos, name + "and asks when it became dearer"); dearer += last; } else { Check(then, name + "and then it builds without another click " + said); once_more++; }
		}
		Check(far_away == 2 && once_more == 2 && dearer == 2, name + "clicks in a busy world", far_away * 100 + once_more * 10 + dearer);
		b.hand->line = {};
		press(45);
		frame({0, 0}, false);
		Check(!said.empty() && !b.hand->ask.Filter(12), name + "the button without a line says what to do: " + said);
	}
}

/** The tool Bridge after a highway: it draws a highway too, and goes over the one that lies there. */
static void TestOver()
{
	MapChoices c;
	c.seed = 5; c.width = c.depth = 4; c.empty = true; c.trees = rv::Amount::None;
	NewGame g;
	g.map = MapPlan::Make(c, Threads);
	g.settings[Setting::FirstYear] = 1960; g.settings[Setting::Unlimited] = 1; g.settings[Setting::Rivals] = 0;
	World w(g, Threads);
	Bench b;
	b.Open(w, Me(1), Window::RoadBar);
	auto take = [&](BarItem item) { b.Click(w, Find(Make(w, b.bar), item)->act, true); };
	auto click = [&](Vec2 p) { bool ok = true; for (bool down : {true, false}) { const Reply r = Use(w, *b.hand, {p, true, down, 300, 0.05}); b.hand = r.hand; if (r.act.commands.empty()) continue; std::string why; int64_t paid = 0; ok = Carry(w, {}, r, why, paid); b.Built(w, ok); } return ok; };
	take(BarItem::Road);
	b.Click(w, Find(Make(w, b.hand->ask), "Highway")->act, false);
	click({-500, 0}); click({500, 0});
	take(BarItem::Bridge);
	click({0, -200}); click({0, 200});
	int roads = 0, highways = 0, bridges = 0;
	for (const EdgePtr &e : w.Net()->edges) if (e) { roads++; highways += e->road == RoadKind::Highway; bridges += e->OnBridge(e->Length() / 2); }
	Check(roads == 4 && highways == 4 && bridges == 2, "a bridge for a highway goes over another highway, both with two directions", roads * 100 + highways * 10 + bridges);
	const Sheet panel = Make(w, b.hand->ask);
	const Button *kind = Find(panel, "Highway");
	Check(kind && kind->pressed && Find(panel, "Avenue"), "and its window shows the kind of road");
	Check(Wrong(panel, b.hand->ask).empty(), "which is a good window " + Wrong(panel, b.hand->ask));
}

/** A highway from one street to another over a third: drawn, in two pieces, as a whole road, and with one half only. */
static void TestBoth()
{
	MapChoices c;
	c.seed = 5; c.width = c.depth = 4; c.empty = true; c.trees = rv::Amount::None;
	NewGame g;
	g.map = MapPlan::Make(c, Threads);
	g.settings[Setting::FirstYear] = 1960; g.settings[Setting::Unlimited] = 1; g.settings[Setting::Rivals] = 0;
	for (int way = 0; way < 4; way++) {
		World w(g, Threads);
		for (double x : {-700.0, 0.0, 700.0}) { Draft d; d.kind = rv::Kind::Road; d.ax = d.bx = int32_t(x * 1000); d.ay = -300000; d.by = 300000; w.Do({1, Build{d}}, Threads); }
		Bench b;
		b.Open(w, Me(1), Window::RoadBar);
		std::string why;
		auto frame = [&](Vec2 p, bool down) { const Reply r = Use(w, *b.hand, {p, true, down, 300, 0.05}); b.hand = r.hand; if (r.act.commands.empty()) return; int64_t paid = 0; b.Built(w, Carry(w, {}, r, why, paid)); };
		auto click = [&](Vec2 p) { frame(p, true); frame(p, false); };
		b.Click(w, Find(Make(w, b.bar), way == 2 ? BarItem::WholeLine : BarItem::Road)->act, true);
		b.Click(w, Find(Make(w, b.hand->ask), "Highway")->act, false);
		if (way == 3) b.Click(w, Find(Make(w, b.hand->ask), "One way")->act, false);
		click({-700, 0});
		if (way == 1) click({-300, 60});
		if (way == 2) { click({700, 0}); const Preview seen = See(w, *b.hand); why = seen.problem; for (const Sheet s = Make(w, b.hand->ask); const Part &p : s.parts) for (const Button &x : p.buttons) if (x.id == 45) { b.Click(w, x.act, false); break; } frame({700, 0}, false); frame({700, 0}, false); frame({700, 0}, false); }
		else click({700, 0});
		int there = 0, back = 0, ends = 0, over = 0;
		for (const EdgePtr &e : w.Net()->edges) if (e && e->road == RoadKind::Highway) {
			(e->one_way > 0 ? there : back)++;
			for (uint32_t n : {e->a, e->b}) ends += w.Net()->GetNode(n)->edges.size() > 2;
			bool up = false;
			for (double s = 0; s < e->Length(); s += 4) up |= e->OnBridge(s);
			over += up;
		}
		static const char *const NAMES[] = {"a highway", "in two pieces", "as a whole road", "only one way"};
		const bool one = way == 3;
		Check(there > 0 && back == (one ? 0 : there) && ends == (one ? 2 : 4) && over == (one ? 1 : 2), std::string(NAMES[way]) + " joins the streets at its ends and goes over the one between them " + why, there * 1000 + back * 100 + ends * 10 + over);
	}
}

} // namespace rvui

int main(int argc, char **argv)
{
	const std::string part = argc > 1 ? argv[1] : "";
	if (part.empty() || part == "look") rvui::TestLook();
	if (part.empty() || part == "use") rvui::TestUse(0);
	if (part.empty() || part == "ships") rvui::TestUse(5);
	if (part.empty() || part == "bench") rvui::TestBench();
	if (part.empty() || part == "line") rvui::TestLine();
	if (part.empty() || part == "whole") rvui::TestWhole();
	if (part.empty() || part == "below") rvui::TestBelow();
	if (part.empty() || part == "over") rvui::TestOver();
	if (part.empty() || part == "both") rvui::TestBoth();
	if (part.empty() || part == "slip") rvui::TestSlip();
	if (part.empty() || part == "connects") rvui::TestConnects();
	std::printf("%d failed\n", failures);
	return failures != 0;
}
