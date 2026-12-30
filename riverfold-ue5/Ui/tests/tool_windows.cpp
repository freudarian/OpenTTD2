// The tools to build with: every panel, and a hand that uses all of them in a world with companies.
#include "look.h"
#include "rvui/tools.h"
#include "rvui/measure.h"
#include "rvui/vehicles.h"
#include "rv/airfield.h"

namespace rvui {

static const Window ALL[] = {Window::ChangeTrack, Window::ChangeRoad, Window::ChangeBridge, Window::ClearArea, Window::Crossing, Window::CloseTrack, Window::ShapeLand, Window::Trees, Window::Land, Window::Signs, Window::River, Window::Objects, Window::Improve, Window::Airfield, Window::Points, Window::Demolish};
static Ask With(uint8_t company, Window window, int tab = 0) { Ask a; a.window = window; a.company = company; a.player = 3; a.tab = tab; return a; }

/** The computer company with the most track. */
static uint8_t Largest(const World &w)
{
	std::map<uint8_t, double> metres;
	for (const EdgePtr &e : w.Net()->edges) if (e && e->owner) metres[e->owner] += e->Length() * (e->kind == rv::Kind::Track ? 3 : 1);
	uint8_t best = 2;
	for (auto &[id, m] : metres) if (m > metres[best]) best = id;
	return best;
}
static Vec2 Middle(const Edge &e) { return e.line[e.line.size() / 2]; }

static void TestLook()
{
	auto w = Busy(3);
	const uint8_t who = Largest(*w);
	std::map<std::string, int> wrong;
	auto look = [&](const Ask &a, const std::string &name) { const Sheet s = Make(*w, a); if (const std::string bad = Wrong(s, a); !bad.empty()) wrong[name + ": " + bad]++; if (!s.gone) Keep(s, name); };
	look(With(who, Window::Tools), "tools");
	for (Window x : ALL) for (int tab = 0; tab < 5; tab++) look(With(who, x, tab), "tool" + std::to_string(int(x)) + "-" + std::to_string(tab));
	/* Every design, and every layer of it chosen. */
	for (const Design &d : OwnDesigns()) for (uint32_t chosen : {0u, 1u, 2u, 3u, 101u, 102u, 103u, 777u}) {
		Ask a = WithDesign(With(who, Window::Beside), d);
		a.other = chosen;
		look(a, "beside-" + d.name + "-" + std::to_string(chosen));
		const auto back = DesignFrom(TextOf(d));
		if (!(DesignOf(a) == d) || !back || !(*back == d)) wrong["the design " + d.name + " changes"]++;
	}
	for (const char *bad : {"", "\t", "x\t12", "x\tffffffffffffffff", "x\t000000000000000g", "a\x01\t0"}) if (DesignFrom(bad)) wrong["a bad design is taken: " + std::string(bad)]++;
	Ask odd = With(77, Window::Beside);
	odd.filter = {99999, -5, 12345, 7}; odd.picked = {~0ull, 5, 123456789ull}; odd.other = 5;
	for (Window x : ALL) { odd.window = x; odd.tab = 9; odd.about = 99999; look(odd, "odd"); }
	odd.window = Window::Beside; look(odd, "odd");
	for (auto &[m, n] : wrong) std::printf("     wrong %d times: %s\n", n, m.c_str());
	Check(wrong.empty(), "all panels are well-formed", double(wrong.size()));
}

struct Tally { int shown = 0, ok = 0, done = 0; std::map<std::string, int> refused, price, problems; };

/** Does what the reply says, and compares it with the preview. */
static bool Carry(World &w, const Preview &p, const Reply &r, Random &random, Tally &t, const std::string &tool)
{
	Act act = r.act;
	bool asked = false;
	if (r.ask) {
		Given g;
		const Input &in = r.ask->input;
		asked = in.need != Need::Sure;
		if (in.need == Need::Text) g.text = random.Below(3) == 0 && !in.filled ? "" : "Name " + std::to_string(random.Below(9000));
		if (in.need == Need::Pick) { std::vector<int64_t> can; for (const Option &o : in.options) if (o.enabled) can.push_back(o.value); if (can.empty()) { t.refused[tool + ": nothing to choose"]++; return false; } g.number = can[random.Below(uint32_t(can.size()))]; }
		act = r.ask->then(g);
	}
	if (act.commands.empty()) return false;
	const Parallel threads = Threads;
	int64_t cost = 0;
	Result last;
	for (const Command &c : act.commands) { last = w.Do(c, threads); cost += last.cost; if (!last.ok) break; }
	/* Vehicles and councils may keep all of it. */
	if (!last.ok && (act.quiet || p.most)) return false;
	if (!last.ok) { t.refused[tool + ": " + last.message]++; return false; }
	t.done++;
	if (p.most ? cost > *p.cost + 100 : !asked && p.cost && std::abs(cost - *p.cost) > 100 + std::abs(*p.cost) / 1000) t.price[tool + ": " + Cash(*p.cost) + " became " + Cash(cost)]++;
	return true;
}

/** A hand that takes every tool, changes its options and uses it everywhere. */
static void TestUse(int nature)
{
	auto w = nature ? Busy(3, 1, 8, nature) : Rails(3);
	const uint8_t who = Largest(*w);
	Random random;
	random.state = 9 + nature;
	std::map<Window, Tally> tally;
	std::map<std::string, int> wrong;
	const Parallel threads = Threads;
	/* What moves can be in the way, and that is only known when it happens. A clearing goes on without those pieces. */
	auto may = [](const std::string &m) {
		for (const char *x : {"train", "vehicle", "Vehicle", "bus", "truck", "tram", "aircraft", "Aircraft", "ship", "Ship", "shut in", "has this name", "name is used", "Somebody", "drives", "is there now", "tunnel just below"}) if (m.find(x) != std::string::npos) return true;
		return false;
	};
	const double start = Now();
	double slowest = 0;
	std::string slow;
	for (int n = 0; n < 4000 && Now() - start < 70000; n++) {
		const Window x = ALL[random.Below(uint32_t(std::size(ALL)))];
		/* Without add-ons there are objects only in Creative. */
		if (const int free = x == Window::Objects; w->Money()->settings[Setting::Creative] != free) w->Do({1, EconomyCommand{ChangeSetting{Setting::Creative, free}}}, threads);
		Hand h = Take(*w, With(who, x, int(random.Below(4))));
		const std::string tool = std::to_string(int(x)) + "/" + std::to_string(h.ask.tab);
		if (x == Window::Airfield) { std::vector<uint32_t> own; for (auto &[id, s] : w->Stops()->Plan()->slabs) if (s.field.size && w->Stops()->Plan()->owners.at(s.station) == who) own.push_back(id); if (!own.empty() && random.Below(4)) h.ask.about = own[random.Below(uint32_t(own.size()))]; }
		/* Some clicks in its panel. */
		for (int i = 0; i < 3; i++) {
			const Sheet s = Make(*w, h.ask);
			if (const std::string bad = Wrong(s, h.ask); !bad.empty()) wrong[tool + ": " + bad]++;
			std::vector<const Button *> buttons;
			for (const Part &p : s.parts) for (const Button &b : p.buttons) if (b.enabled) buttons.push_back(&b);
			if (buttons.empty()) break;
			const Button &b = *buttons[random.Below(uint32_t(buttons.size()))];
			Given g;
			if (b.input.need == Need::Number) g.number = b.input.least + int64_t(random.Below(uint32_t((b.input.most - b.input.least) / b.input.step + 1))) * b.input.step;
			if (b.input.need == Need::Pick) { const Option &o = b.input.options[random.Below(uint32_t(b.input.options.size()))]; if (!o.enabled) continue; g.number = o.value; }
			const Act act = b.Do(g);
			if (act.go && act.go->window == x) h.ask = *act.go;
			if (x == Window::Airfield) for (const Command &c : act.commands) { const Result r = w->Do(c, threads); if (!r.ok && !may(r.message)) tally[x].refused[tool + ": " + r.message]++; else tally[x].done += r.ok; }
		}
		/* A place that means something: own tracks and roads, stations, rivers, or anywhere. */
		const Network &net = *w->Net();
		Vec2 at{double(random.Below(7000)) - 3500, double(random.Below(7000)) - 3500};
		const rv::Kind like = x == Window::ChangeTrack || x == Window::CloseTrack ? rv::Kind::Track : rv::Kind::Road;
		if (random.Below(10) < 8) for (int i = 0; i < 200; i++) if (const Edge *e = net.GetEdge(random.Below(uint32_t(net.edges.size()))); e && (e->owner == who || (e->owner == 0 && random.Below(3) == 0)) && (e->kind == like || random.Below(8) == 0)) {
			at = x == Window::Crossing ? net.GetNode(e->a)->p.XY() : Middle(*e);
			if (x == Window::ChangeBridge) { bool found = false; for (size_t k = 0; k < e->line.size(); k++) if (e->bridge[k] == uint8_t(Bed::Bridge)) { at = e->line[k]; found = true; } if (!found) continue; }
			break;
		}
		const Layout &l = *w->Stops()->Plan();
		if (x == Window::Improve || x == Window::Airfield || (x == Window::Demolish && random.Below(3) == 0)) { std::vector<const Slab *> own; for (auto &[id, s] : l.slabs) if (l.owners.at(s.station) == who && (x != Window::Airfield || s.field.size)) own.push_back(&s); if (!own.empty()) { const Slab &s = *own[random.Below(uint32_t(own.size()))]; const double d = s.Length() / 2; at = s.At(d).XY() + (x == Window::Improve && h.ask.tab == 0 ? s.Direction(d).Left() * (random.Below(2) ? 40.0 : -40.0) : Vec2{0, 0}); } }
		if (x == Window::River || (x == Window::ShapeLand && h.ask.tab == 3) || (x == Window::Points && random.Below(3) == 0)) { const auto &rivers = w->Map()->Rivers(); if (!rivers.empty()) { const auto &r = rivers[random.Below(uint32_t(rivers.size()))]; at = r.points[random.Below(uint32_t(r.points.size()))].p.XY(); } }
		if (x == Window::Signs && random.Below(2)) for (auto &[id, s] : w->Signs()) if (s.company == who && random.Below(4) == 0) at = {s.x / 1000.0, s.y / 1000.0};
		at = at + Vec2{random.Below(300) / 100.0 - 1.5, random.Below(300) / 100.0 - 1.5};
		Vec2 to = at;
		if (random.Below(2) || x == Window::River || x == Window::ClearArea) to = at + Vec2{double(random.Below(240)) - 120, double(random.Below(240)) - 120};
		if (random.Below(20) == 0) to = at + Vec2{4000, 0};
		/* The mouse goes there, down, along, and up. */
		Tally &t = tally[x];
		auto use = [&](Vec2 p, bool down) {
			const Reply first = Use(*w, h, {p, true, down, 300, 0.05});
			Hand seen = first.hand;
			const double before = Now();
			Preview look = See(*w, seen);
			const double took = Now() - before;
			if (took > slowest) { slowest = took; slow = tool; }
			if (look.shown) { t.shown++; if (look.ok) t.ok++; else t.problems[look.problem]++; }
			if (look.shown && look.what.empty()) wrong[tool + " has no words"]++;
			if (look.shown && look.ok != look.problem.empty()) wrong[tool + " has no reason, or one too many: " + look.what + ", " + look.problem]++;
			if (look.ok && look.commands.empty() && !look.ask && !look.act) wrong[tool + " does nothing"]++;
			for (const Command &c : look.commands) if (c.company != who || c.player != 3) wrong[tool + " for somebody else"]++;
			for (const Mark &m : look.marks) if (m.points.empty() || (m.shape == Mark::Shape::Spot) != (*m.icon != 0) || m.wide <= 0) wrong[tool + " has a strange mark"]++;
			{ Part part = look.Panel(); for (const Row &row : part.rows) if (row.cells.size() != 2) wrong[tool + " has strange words"]++; }
			return first;
		};
		use(at, false);
		Reply r;
		Preview p;
		auto step = [&](Vec2 q, bool down) {
			/* What the last frame showed is what must happen. */
			Hand look = h;
			look.at = q; look.over = true; if (down && !h.down) { look.down = true; look.from = q; }
			p = See(*w, look);
			r = Use(*w, h, {q, true, down, 300, 0.05});
			h = r.hand;
			if (!r.act.commands.empty() || r.ask) Carry(*w, p, r, random, t, tool);
		};
		step(at, false); step(at, true);
		use((at + to) * 0.5, true); step((at + to) * 0.5, true); step(to, true);
		use(to, true);
		step(to, false);
		if (x == Window::ShapeLand && h.ask.tab == 0) for (int i = 0; i < 4; i++) step(at + (to - at) * (i / 4.0), true);
		if (random.Below(4) == 0) w->Do({3, Undo{}, who}, threads);
		if (random.Below(12) == 0) w->Do({3, Redo{}, who}, threads);
		for (int i = 0; i < 5; i++) w->Step(&threads);
		w->changed.clear();
	}
	int refused = 0, price = 0;
	for (auto &[x, t] : tally) {
		std::printf("     tool %d: shown %d, possible %d, done %d\n", int(x), t.shown, t.ok, t.done);
		for (auto &[m, n] : t.refused) if (!may(m)) { refused++; std::printf("       refused %d times: %s\n", n, m.c_str()); }
		int told = 0;
		for (auto &[m, n] : t.price) { price++; if (told++ < 6) std::printf("       another price: %s\n", m.c_str()); }
		if (std::getenv("WHY")) for (auto &[m, n] : t.problems) std::printf("       %d times: %s\n", n, m.c_str());
	}
	for (auto &[m, n] : wrong) std::printf("     wrong %d times: %s\n", n, m.c_str());
	std::printf("     slowest preview %.1f ms, tool %s\n", slowest, slow.c_str());
	Check(refused == 0, "what the preview allows is done", refused);
	Check(price == 0, "for the price that it shows", price);
	Check(wrong.empty(), "previews and panels are well-formed", double(wrong.size()));
	for (Window x : ALL) if (nature == 0 ? x != Window::Airfield : nature == 5 ? x == Window::River || x == Window::Points : x == Window::Airfield || x == Window::Objects) Check(tally[x].done > 0, "tool " + std::to_string(int(x)) + " was used", tally[x].done);
	std::string problem;
	Check(Unpack(Pack(*w->Freeze(), {}, 1, Threads), Threads, problem) != nullptr, "the game can still be saved and loaded " + problem);
}

/** Length, height difference and area: the same words everywhere, and right. */
static void TestMeasure()
{
	auto w = Busy(3);
	const uint8_t who = Largest(*w);
	auto text = [](const std::vector<Row> &rows, const char *name) { for (const Row &r : rows) if (r.cells[0].text == name) return r.cells[1].text; return std::string(); };
	/* A slope of its own: 100 m long, 5 m up. */
	Measured m;
	m.length = 100; m.rise = 5; m.steepest = 0.05;
	Check(text(m.Rows(), "Length") == "100 m" && text(m.Rows(), "Height difference") == "5 m up" && text(m.Rows(), "Steepest") == "5%", "a slope in words");
	m = {}; m.wide = 120; m.deep = 80; m.relief = 0.3; m.height = -2;
	Check(text(m.Rows(), "Size") == "120 m x 80 m" && text(m.Rows(), "Area") == "9,600 m²" && text(m.Rows(), "Height difference") == "0.3 m" && text(m.Rows(), "Height") == "2 m below the sea", "an area in words");
	m = {}; m.height = 1; m.relief = 1;
	Check(text(m.Rows(), "Height") == "1 m above the sea" && text(m.Rows(), "Height difference") == "1 m", "one metre is one metre");
	Check(AreaText(34567) == "3.5 hectares" && AreaText(1234567) == "123 hectares" && AreaText(9999.6) == "1 hectare" && Measured{}.Rows().empty(), "large areas");
	const Vec2 a{-400, 300}, b{200, -500};
	const Measured line = AlongLand(w->land, a, b), area = OverArea(w->land, a, b), brush = AtBrush(w->land, a, 40);
	Check(line.length == 1000 && std::abs(*line.rise - (w->land.Height(b.x, b.y) - w->land.Height(a.x, a.y))) < 1e-9 && *line.steepest >= std::abs(*line.rise) / 1000 - 1e-9, "over the land", *line.rise);
	Check(area.wide == 600 && area.deep == 800 && *area.relief >= std::abs(*line.rise) - 1e-9 && *brush.height == w->land.Height(a.x, a.y), "in an area and below a brush", *area.relief);
	/* Every tool that pulls tells it while it is pulled. */
	int lines = 0, areas = 0, brushes = 0;
	for (Window x : ALL) for (int tab = 0; tab < 4; tab++) {
		Hand h = Take(*w, With(who, x, tab));
		h = Use(*w, h, {a, true, true, 300, 0.05}).hand;
		h = Use(*w, h, {b, true, true, 300, 0.05}).hand;
		const Preview p = See(*w, h);
		const std::string length = text(p.facts, "Length"), size = text(p.facts, "Size"), height = text(p.facts, "Height difference");
		if (!p.shown) continue;
		std::set<std::string> names;
		for (const Row &r : p.facts) if (r.cells[0].text != "Left out" && !names.insert(r.cells[0].text).second) Check(false, "told twice: " + r.cells[0].text);
		lines += length == "1 km" && !height.empty(); areas += size == "600 m x 800 m" && !height.empty(); brushes += !text(p.facts, "Height").empty();
	}
	Check(lines >= 4 && areas >= 3 && brushes == 3, "each tool that pulls or shapes tells it", lines * 100 + areas * 10 + brushes);
	/* The tools of the game: the same words. */
	Draft d;
	d.ax = Mm(a.x); d.ay = Mm(a.y); d.bx = Mm(a.x + 200); d.by = Mm(a.y);
	const Plan plan = MakePlan(w->land, *w->Net(), {}, d);
	Taste t;
	t.style.units = Style::Units::Imperial;
	const Preview metric = TipOf(plan), feet = TipOf(plan, &t);
	Check(metric.ok == plan.ok && !metric.problem.empty() == !plan.ok && text(metric.facts, "Length") == Number(plan.length, Measure::Metres).text && text(feet.facts, "Length").ends_with(" ft"), "a road that the game draws: " + text(metric.facts, "Length") + ", " + text(feet.facts, "Length"));
	StationPlan s;
	s.ok = true; s.length = 200; s.slope = 0.02; s.wagons = 10; s.cost = 1234500; s.fresh_station = true;
	const Part panel = TipOf(s).Panel();
	Check(text(panel.rows, "Price") == "$ 12,345" && text(panel.rows, "Length") == "200 m" && text(panel.rows, "Height difference") == "4 m" && text(panel.rows, "Slope") == "2%" && text(panel.rows, "Room for") == "10 wagons on each platform", "a station that the game places");
	Check(!TipOf("Depot", false, "", {}, 0).problem.empty() && TipOf("Depot", true, "", {}, 5).cost == 5, "a depot");
}

/** Who a station serves, claimed track, and money that floats up. */
static void TestHelp()
{
	auto w = Rails(3);
	const uint8_t who = Largest(*w);
	const Parallel threads = Threads;
	Till till;
	Check(till.Ring(*w, who).empty(), "the till begins empty");
	int rung = 0;
	int64_t cents = 0;
	size_t claims = 0;
	double worst = 0;
	for (int i = 0; i < 2400; i++) {
		w->Step(&threads);
		if (i % 10 == 0) { const double t = Now(); for (const Amount &a : till.Ring(*w, who)) { rung++; cents += a.cents; } worst = std::max(worst, Now() - t); }
		if (i % 100 == 0) claims += Claimed(*w, who, {-9000, -9000}, {9000, 9000}).size();
	}
	Check(rung > 0 && cents > 0, "money floats up", rung);
	Check(worst < 5, "the till is quick, ms", worst);
	Check(claims > 0, "trains claim track", double(claims));
	const Layout &l = *w->Stops()->Plan();
	int served = 0;
	for (auto &[id, b] : l.berths) if (l.owners.at(b.station) == who && b.kind == StopKind::Bus) {
		StationPlan plan;
		plan.ok = true; plan.station = b.station; plan.layout = std::make_shared<Layout>(l); plan.reach = ReachOf(b.kind);
		for (Vec2 q : b.line) plan.area.push_back({q.x, q.y, 0});
		const Preview p = Served(*w, plan, who);
		served += p.shown && !p.marks.empty() && p.facts.size() > 1;
		break;
	}
	for (auto &[id, s] : l.slabs) if (!served && l.owners.at(s.station) == who) {
		StationPlan plan;
		plan.ok = true; plan.station = s.station; plan.layout = std::make_shared<Layout>(l); plan.reach = ReachOf(StopKind::Rail);
		for (Vec2 q : s.line) plan.area.push_back({q.x, q.y, 0});
		const Preview p = Served(*w, plan, who);
		served += p.shown && !p.marks.empty() && p.facts.size() > 1;
	}
	Check(served > 0, "a station serves somebody", served);
}

/** Things that take several steps. */
static void TestSteps()
{
	auto w = Rails(3);
	const uint8_t who = Largest(*w);
	auto move = [&](Hand &h, Vec2 p, bool down) { Reply r = Use(*w, h, {p, true, down, 200, 0.05}); h = r.hand; return r; };
	auto send = [&](const Act &a) { Result last; for (const Command &c : a.commands) last = w->Do(c, Threads); return last; };
	/* A point in the air: made, named, and taken away. */
	Hand h = Take(*w, With(who, Window::Points, 1));
	const Vec2 at{1234, -987};
	Check(!See(*w, h).shown, "nothing is shown while the mouse is not over the land");
	const size_t before = w->Air()->points.size();
	send(move(h, at, true).act); move(h, at, false);
	Check(w->Air()->points.size() == before + 1, "a point in the air");
	Reply r = move(h, at + Vec2{20, 0}, true);
	Check(r.ask.has_value() && r.act.commands.empty(), "a click on it asks for a name");
	Given g;
	g.text = "Over the hill";
	if (r.ask) send(r.ask->then(g));
	bool named = false;
	for (auto &[id, x] : w->Air()->points) named |= x.name == g.text;
	Check(named, "it has that name");
	move(h, at, false); r = move(h, at, true); g.text = "";
	if (r.ask) send(r.ask->then(g));
	Check(w->Air()->points.size() == before, "without a name it goes away");
	/* A slope: first two ends, then the brush. */
	h = Take(*w, With(who, Window::ShapeLand, 0));
	Vec2 a{0, 0}, b;
	for (int i = 0; i < 4000; i++) { a = {double(i % 60) * 100 - 3000, double(i / 60) * 80 - 2600}; b = a + Vec2{60, 0}; if (std::abs(w->land.Height(a.x, a.y) - w->land.Height(b.x, b.y)) > 4 && !w->Cities()->At(a, 300)) break; }
	const Vec2 half = (a + b) * 0.5;
	Check(move(h, a, true).act.commands.empty() && move(h, b, true).act.commands.empty() && h.ends.empty(), "pulling a slope changes nothing yet");
	move(h, b, false);
	Check(h.ends.size() == 2, "a slope has two ends");
	const double za = w->land.Height(a.x, a.y), zb = w->land.Height(b.x, b.y), old = w->land.Height(half.x, half.y);
	int64_t dug = 0;
	for (int i = 0; i < 80; i++) { const Reply now = move(h, half, true); if (now.act.commands.empty()) { Check(false, "the brush works: " + now.say); break; } dug += send(now.act).cost; }
	move(h, half, false);
	const double now = w->land.Height(half.x, half.y);
	std::printf("     slope from %.1f to %.1f m: the middle went from %.2f to %.2f m for %s\n", za, zb, old, now, Cash(dug).c_str());
	Check(std::abs(now - (za + zb) / 2) <= std::abs(old - (za + zb) / 2) + 0.05, "the middle comes to the slope", now);
	Check(Cancel(h) && h.ends.empty() && !Cancel(h), "the right button begins again");
	/* Letting go outside the land does nothing, and the wheel stays between its limits. */
	h = Take(*w, With(who, Window::ClearArea));
	move(h, a, true); r = Use(*w, h, {b, false, false, 200, 0.05});
	Check(r.act.commands.empty() && !r.ask && !r.hand.down, "let go above a window");
	h = Take(*w, With(who, Window::Trees));
	Wheel(h, 100); const int most = h.ask.Filter(1) - 1; Wheel(h, -200); const int least = h.ask.Filter(1) - 1;
	Check(most == 200 && least == 5, "the wheel changes the size of the brush", most);
	/* A stroke plants once, and again only further on. */
	h = Take(*w, With(who, Window::Trees));
	int sent = !move(h, a, true).act.commands.empty();
	for (int i = 0; i < 20; i++) sent += !move(h, a + Vec2{double(i) * 0.2, 0}, true).act.commands.empty();
	const int first = sent;
	sent += !move(h, a + Vec2{40, 0}, true).act.commands.empty();
	Check(first == 1 && sent == 2, "trees are planted once at each place", sent);
	/* A guest cannot change the side of the road. */
	Ask guest = With(who, Window::Crossing);
	guest.host = false;
	bool grey = false;
	for (const Part &p : Make(*w, guest).parts) for (const Button &x : p.buttons) if (x.id == 20) grey = !x.enabled;
	Check(grey, "only the host chooses the side of the road");
}

/** All designs beside a new road. */
static void TestDesigns()
{
	auto w = Busy(3);
	int built = 0, tried = 0;
	Random random;
	random.state = 4;
	const Parallel threads = Threads;
	for (const Design &d : OwnDesigns()) for (int k = 0; k < 40; k++) {
		Draft line;
		line.kind = rv::Kind::Road; line.road = RoadKind::Country;
		const Vec2 a{double(random.Below(6000)) - 3000, double(random.Below(6000)) - 3000};
		line.ax = int32_t(a.x * 1000); line.ay = int32_t(a.y * 1000); line.bx = line.ax + 160000; line.by = line.ay;
		const Plan plan = MakePlan(w->land, *w->Net(), *w->Houses(), line, w->Around(2).get());
		if (!plan.ok) continue;
		Build b{line};
		const std::string no = Beside(*w, plan, DesignOf(WithDesign(With(2, Window::Beside), d)), b);
		tried++;
		if (!no.empty()) continue;
		if (!w->Try(b, 2).problem.empty()) continue;
		built += w->Do({3, b, 2}, threads).ok;
		break;
	}
	Check(built >= int(OwnDesigns().size()) - 2, "designs are built", built);
	std::printf("     %d designs, %d tries\n", int(OwnDesigns().size()), tried);
}

} // namespace rvui

int main(int argc, char **argv)
{
	const std::string part = argc > 1 ? argv[1] : "";
	if (part.empty() || part == "look") rvui::TestLook();
	if (part.empty() || part == "use") rvui::TestUse(0);
	if (part.empty() || part == "ships") rvui::TestUse(5);
	if (part.empty() || part == "aircraft") rvui::TestUse(6);
	if (part.empty() || part == "measure") rvui::TestMeasure();
	if (part.empty() || part == "help") rvui::TestHelp();
	if (part.empty() || part == "steps") rvui::TestSteps();
	if (part.empty() || part == "designs") rvui::TestDesigns();
	std::printf("%d failed\n", failures);
	return failures != 0;
}
