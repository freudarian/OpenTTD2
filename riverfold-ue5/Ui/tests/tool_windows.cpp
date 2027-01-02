// The tools to build with: every panel, and a hand that uses all of them in a world with companies.
#include "look.h"
#include "rvui/ten_lines.h"
#include "rvui/tools.h"
#include "rvui/likes.h"
#include "rvui/measure.h"
#include "rvui/vehicles.h"
#include "rvui/wash.h"
#include "rv/airfield.h"
#include "rv/harbour.h"

namespace rvui {

static const Window ALL[] = {Window::ChangeTrack, Window::ChangeRoad, Window::ChangeBridge, Window::ClearArea, Window::Crossing, Window::CloseTrack, Window::ShapeLand, Window::Trees, Window::Land, Window::Signs, Window::River, Window::Objects, Window::Houses, Window::Improve, Window::Airfield, Window::Points, Window::Demolish, Window::PlaceHead, Window::PlaceIndustry, Window::PlaceTown};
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
		if (const int free = x == Window::Objects || x == Window::Houses; w->Money()->settings[Setting::Creative] != free) w->Do({1, EconomyCommand{ChangeSetting{Setting::Creative, free}}}, threads);
		Hand h = Take(*w, With(who, x, int(random.Below(4))));
		const std::string tool = std::to_string(int(x)) + "/" + std::to_string(h.ask.tab);
		if (x == Window::PlaceIndustry) h.ask.about = random.Below(uint32_t(Works::COUNT)) + random.Below(2);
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

static const Button *ButtonOf(const Sheet &s, int32_t id) { for (const Part &p : s.parts) for (const Button &b : p.buttons) if (b.id == id) return &b; return nullptr; }
/** What stands on the land before the click: the building, the line around it, its front and the depth that it needs. And the click builds exactly that. */
static void TestStand()
{
	auto w = Busy(3, 1, 8, 5);
	const uint8_t who = Largest(*w);
	Random random;
	random.state = 77;
	w->Do({1, EconomyCommand{ChangeSetting{Setting::Creative, 1}}}, Threads); // Only the place decides here, not the money.
	const auto has = [](const Preview &p, const char *what) { return std::any_of(p.facts.begin(), p.facts.end(), [&](const Row &r) { return r.cells[0].text == what; }); };
	const auto see = [&](const Ask &a, Vec2 at) { Hand h; h.ask = a; h.at = at; h.over = true; return See(*w, h); };
	struct One { Window window; int tab; std::vector<int32_t> filter; uint32_t about; const char *name; };
	const One list[] = {{Window::PlaceDepot, 0, {}, 0, "depot for trains"}, {Window::PlaceDepot, 1, {}, 0, "depot for buses"}, {Window::PlaceDepot, 3, {}, 0, "shipyard"}, {Window::PlaceStation, 0, {}, 0, "station"}, {Window::PlaceStop, 0, {3}, 0, "bus station"}, {Window::PlaceDock, 0, {4}, 0, "harbour"}, {Window::PlaceAirport, 0, {}, 0, "airport"}, {Window::PlaceHead, 0, {}, 0, "headquarters"}, {Window::PlaceIndustry, 0, {}, uint32_t(Works::Factory), "industry"}};
	for (const One &x : list) {
		Ask a = With(who, x.window, x.tab);
		a.filter = x.filter; a.about = x.about;
		int fits = 0, refused = 0, seen = 0;
		std::map<std::string, int> wrong;
		bool built = false, turned = x.window != Window::PlaceAirport && x.window != Window::PlaceHead && x.window != Window::PlaceIndustry;
		for (int n = 0; n < 1500 && (fits < 12 || refused < 12 || !built); n++) {
			Vec2 at{double(random.Below(7000)) - 3500, double(random.Below(7000)) - 3500};
			if (x.window == Window::PlaceDock || x.tab == 3) { for (int i = 0; i < 200 && w->land.Water(at.x, at.y) == Terrain::NO_WATER; i++) at = {double(random.Below(7000)) - 3500, double(random.Below(7000)) - 3500}; }
			else if (x.window == Window::PlaceDepot || x.window == Window::PlaceStop) for (int i = 0; i < 300; i++) if (const Edge *e = w->Net()->GetEdge(random.Below(uint32_t(w->Net()->edges.size()))); e && (e->owner == who || !e->owner) && e->kind == (x.window == Window::PlaceDepot && !x.tab ? rv::Kind::Track : rv::Kind::Road)) { at = Middle(*e) + Vec2{9, 7}; break; }
			const Preview p = see(a, at);
			if (!p.shown || (p.ok && p.commands.empty())) continue; // A click on a depot that stands there opens it.
			int arrows = 0, lines = 0;
			for (const Mark &m : p.marks) { arrows += m.shape == Mark::Shape::Arrow; lines += m.shape == Mark::Shape::Area && m.edge && !m.dashed && m.tone == p.tone; }
			for (const Mark &m : p.marks) if (m.shape == Mark::Shape::Arrow) for (size_t i = 0; i < m.points.size(); i += 2) {
				/* Each place for the arrow points out of the front. */
				const Vec2 to = m.points.at(i + 1).XY() - m.points.at(i).XY(), first = m.points.at(1).XY() - m.points.at(0).XY();
				if (m.points.size() % 2 || m.points.size() < 20 || (to - first).Length() > 0.01 || to.Length() < 13) { wrong["an arrow that points elsewhere"]++; break; }
			}
			if (p.ok) {
				fits++;
				if (!p.ghost || !p.ghost->Any()) { wrong["fits, without its building"]++; continue; }
				if (p.ghost->company != who) wrong["the colours of somebody else"]++;
				if (p.ghost->outline.corners.size() < 4 || !lines || !arrows) wrong["fits, without a line around it and its front"]++;
				if (p.tone != Tone::Good && p.tone != Tone::Warning) wrong["fits, and is red"]++;
			} else {
				refused++;
				if (lines) seen++;
				if (p.ghost && !p.lacks && (p.tone != Tone::Bad || !lines)) wrong["refused, and not red"]++;
				if (p.problem.empty()) wrong["refused without words"]++;
			}
			if (p.ok && !turned) {
				Ask to = a; // The button Turn, once and then six times more.
				const auto turn = [&](int times) { for (int i = 0; i < times; i++) { const Sheet s = Make(*w, to); to = *ButtonOf(s, 80)->act.go; } return see(to, at); };
				const Preview one = turn(1), other = turn(6);
				if (one.ghost && other.ghost && !one.ghost->outline.corners.empty() && !other.ghost->outline.corners.empty()) { turned = true; if (std::abs(one.ghost->outline.way.Dot(other.ghost->outline.way)) > 0.01) wrong["turned by 90 degrees, and its front is not"]++; }
			}
			if (p.ok && !built && p.sure.empty()) {
				const std::vector<Command> commands = p.act ? p.act->commands : p.commands;
				bool all = !commands.empty();
				for (const Command &c : commands) all = all && w->Do(c, Threads).ok;
				if (!all) continue; // A vehicle came in the way.
				built = true;
				const Layout &now = *w->Stops()->Plan();
				for (uint32_t id : p.ghost->slabs) if (const auto s = now.slabs.find(id); s == now.slabs.end() || (s->second.line.front() - p.ghost->layout->slabs.at(id).line.front()).Length() > 0.01) wrong["another station than was shown"]++;
				for (uint32_t id : p.ghost->shipyards) if (!w->Fleet()->Harbour()->yards.contains(id)) wrong["another shipyard than was shown"]++;
				if (p.ghost->head) if (const auto &h = w->Money()->companies.at(who).head; !h.built || (Vec2{h.x / 1000.0, h.y / 1000.0} - p.ghost->head->p.XY()).Length() > 0.01 || std::abs(h.turn - p.ghost->head->turn) > 1e-6) wrong["other headquarters than were shown"]++;
			}
		}
		for (auto &[m, n] : wrong) std::printf("     %s: %d times %s\n", x.name, n, m.c_str());
		std::printf("     %s: %d fit, %d are refused, %d of these are shown\n", x.name, fits, refused, seen);
		Check(wrong.empty() && fits > 0 && built && turned, std::string("seen before the click, and built as it was shown: ") + x.name, double(wrong.size()));
	}
	/* A harbour that is too shallow for some ships: in amber, with their names. Dug deeper with it, or later in the window of its station, every ship that is not too long can come. */
	Ask plain = With(who, Window::PlaceDock), dug;
	plain.filter = {4}; dug = plain.With(4, 2);
	const auto creative = [&](int on) { w->Do({1, EconomyCommand{ChangeSetting{Setting::Creative, on}}}, Threads); };
	int amber = 0;
	bool with = false, later = false, by_hand = false, dearer = false;
	const auto shallow = [&](uint32_t station) {
		int left = 0;
		for (auto &[id, b] : w->Stops()->Plan()->berths) if (b.station == station && b.kind == StopKind::Dock) for (const ShipModel &m : ShipsNow(*w)) left += m.length / 10.0 <= DockLength(b) && DepthAt(*w->Fleet()->Water(), b, m.size.beam / 10.0) < NeedOf(m.size);
		return left;
	};
	for (int n = 0; n < 4000 && !(with && later); n++) {
		const Vec2 at{double(random.Below(7000)) - 3500, double(random.Below(7000)) - 3500};
		if (w->land.Water(at.x, at.y) == Terrain::NO_WATER) continue;
		const Preview p = see(plain, at);
		if (!p.ok || !has(p, "Too shallow for")) continue;
		amber++;
		if (p.tone != Tone::Warning) { Check(false, "too shallow for some: in amber"); break; }
		const Preview deep = see(dug, at);
		if (!deep.ok || has(deep, "Too shallow for")) continue;
		if (!with) { creative(0); dearer = *see(dug, at).cost > *see(plain, at).cost && std::any_of(p.facts.begin(), p.facts.end(), [](const Row &r) { return r.cells[0].text.starts_with("Deepened to "); }); creative(1); }
		const bool now = !with;
		const Result r = w->Do((now ? deep : p).commands.at(0), Threads);
		if (!r.ok) continue;
		if (now) { with = true; Check(shallow(r.id) == 0, "dug with the harbour: deep enough for all that fit", shallow(r.id)); continue; }
		Check(shallow(r.id) > 0, "without digging it is as shallow as it was shown", shallow(r.id));
		Ask brush = With(who, Window::Mould, 1);
		by_hand = has(see(brush, at), "Still to dig");
		Ask station = With(who, Window::Station);
		station.about = r.id;
		const Sheet s = Make(*w, station);
		const Button *b = ButtonOf(s, 7);
		if (!b || !b->enabled) { Check(false, "the station has a button to deepen its water"); break; }
		later = w->Do(b->act.commands.at(0), Threads).ok && shallow(r.id) == 0 && !ButtonOf(Make(*w, station), 7);
	}
	std::printf("     %d harbours were too shallow for some\n", amber);
	Check(with && later, "a harbour that stands is dug deeper with one button, and then the button is gone");
	Check(dearer, "digging costs more, and the panel says how much before it is chosen");
	/* A bus stop that is kept apart from the harbour or the stop beside it, and then becomes one with it. */
	Ask apart = With(who, Window::PlaceStop);
	apart = apart.With(4, 2);
	bool joined = false, offered = false;
	for (int n = 0; n < 4000 && !joined; n++) {
		const Edge *e = w->Net()->GetEdge(random.Below(uint32_t(w->Net()->edges.size())));
		if (!e || e->kind != rv::Kind::Road) continue;
		const Vec2 at = Middle(*e), beside = at + e->path.Direction(e->Length() / 2) * 45;
		const Preview one = see(apart, at);
		if (!one.ok || one.commands.empty()) continue;
		const Result first = w->Do(one.commands.at(0), Threads);
		if (!first.ok) continue;
		const Preview two = see(apart, beside);
		if (!two.ok || two.commands.empty()) continue;
		const Result second = w->Do(two.commands.at(0), Threads);
		if (!second.ok || second.id == first.id) continue;
		Ask station = With(who, Window::Station);
		station.about = first.id;
		const Sheet s = Make(*w, station);
		const Button *b = ButtonOf(s, 8);
		if (!b || !b->enabled) continue;
		offered = std::any_of(b->input.options.begin(), b->input.options.end(), [&](const Option &o) { return o.value == int64_t(second.id); });
		Given g;
		g.number = second.id;
		joined = offered && w->Do(b->Do(g).commands.at(0), Threads).ok && !w->Stops()->all.contains(second.id) && w->Stops()->all.contains(first.id);
	}
	Check(joined, "two stations beside each other become one with one button");
	Check(by_hand, "the tool to lower land says what is still to dig");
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
	for (int i = 0; i < 2400 || (!rung && i < 9600); i++) {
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
	/* Painting the ground and a new river: only in Creative. */
	h = Take(*w, With(who, Window::ShapeLand, 4));
	Check(move(h, a, true).act.commands.empty() && !See(*w, h).ok, "no painting outside Creative");
	move(h, a, false);
	w->Do({0, EconomyCommand{ChangeSetting{Setting::Creative, 1}}, 0}, Threads);
	h = Take(*w, With(who, Window::ShapeLand, 4));
	const float sand = w->land.CoverAt(a.x, a.y, w->land.Height(a.x, a.y)).desert;
	const Reply paint = move(h, a, true);
	Check(See(*w, h).ok && !paint.act.commands.empty() && send(paint.act).ok && w->land.CoverAt(a.x, a.y, w->land.Height(a.x, a.y)).desert > sand + 0.5f, "the ground is desert now: " + paint.say);
	move(h, a, false);
	bool flows = false;
	std::string why;
	for (int i = 0; i < 60 && !flows; i++) {
		h = Take(*w, With(who, Window::River, 1));
		const auto &river = w->Map()->Rivers()[size_t(i) % w->Map()->Rivers().size()];
		const Vec2 mouth = river.points[river.points.size() / 2].p.XY(), spring = mouth + Vec2{std::cos(i * 1.0), std::sin(i * 1.0)} * 500;
		move(h, spring, true); move(h, mouth, true);
		const Preview seen = See(*w, h);
		why = seen.problem;
		if (!seen.ok) continue;
		flows = send(move(h, mouth, false).act).ok;
	}
	Check(flows, "a new river: " + why);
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
	/* A place that an airport cannot have: when the mouse rests, the nearest one that works is shown, and there it works. */
	Ask field = With(who, Window::PlaceAirport).With(0, 2);
	h = Take(*w, field);
	Vec2 mouse{0, 0};
	for (const auto &[id, t] : w->Cities()->list) if (mouse = t.Centre(); id) break;
	auto nearest = [](const Preview &p) { for (const Row &x : p.facts) if (x.cells[0].text == "Nearest place") return x.cells[1].text; return std::string(); };
	move(h, mouse, false); move(h, mouse, false);
	Check(!See(*w, h).ok && nearest(See(*w, h)).empty(), "no search while the mouse moves");
	for (int i = 0; i < 12; i++) move(h, mouse, false);
	const Preview hint = See(*w, h);
	Check(nearest(hint).find(" to the ") != std::string::npos && !hint.ok, "the nearest place for an airport: " + nearest(hint));
	const Mark there = hint.marks.empty() ? Mark() : hint.marks.back();
	Check(there.shape == Mark::Shape::Spot && there.tone == Tone::Good, "with a mark");
	bool fits = false;
	for (int turn = 0; turn < 24 && !there.points.empty() && !fits; turn++) { h.ask = field.With(1, turn + 1); h.rests = 0; h.at = there.points[0].XY(); fits = See(*w, h).ok; }
	Check(fits, "it can be built there");
	/* A guest cannot change the side of the road. */
	Ask guest = With(who, Window::Crossing);
	guest.host = false;
	bool grey = false;
	for (const Part &p : Make(*w, guest).parts) for (const Button &x : p.buttons) if (x.id == 20) grey = !x.enabled;
	Check(grey, "only the host chooses the side of the road");
}

/** A dock at a refinery says where ships can fetch its oil: an oil rig has no shore that a player would try. */
static void TestRigs()
{
	MapChoices c;
	c.seed = 1; c.sea = 45; c.first_year = 1955; c.width = c.depth = 12;
	NewGame g;
	g.settings[Setting::FirstYear] = 1955; g.settings[Setting::Rivals] = 0;
	g.map = MapPlan::Make(c, Threads);
	World w(g, Threads);
	Hand h = Take(w, With(1, Window::PlaceDock));
	h.at = h.from = {459, -5141}; h.over = true;
	const Preview p = See(w, h);
	std::string sends;
	for (const Row &x : p.facts) if (x.cells[0].text == "Works on this water that send what it takes") sends = x.cells[1].text;
	Check(p.ok && sends.find("il rig (2.8 km)") != std::string::npos, "a dock at a refinery names the oil rigs: " + sends);
}

/** A dock and an airport say where their vehicles can go, before the first one is paid. */
static void TestReach()
{
	MapChoices c;
	c.seed = 3; c.first_year = 1925;
	NewGame g;
	g.settings[Setting::FirstYear] = 1925; g.settings[Setting::Rivals] = 0; g.settings[Setting::Unlimited] = 1;
	g.map = MapPlan::Make(c, Threads);
	World w(g, Threads);
	Hand h;
	auto fact = [&](Vec2 at, const char *name) { h.at = h.from = at; h.over = true; const Preview p = See(w, h); for (const Row &x : p.facts) if (x.cells[0].text == name) return x.cells[1].text; return std::string(p.ok ? "" : "it can't stand there: " + p.problem); };
	auto build = [&](Vec2 at) { const Reply r = Use(w, h, {at, true, true, 200, 0.05}); h = Use(w, r.hand, {at, true, false, 200, 0.05}).hand; bool ok = !r.act.commands.empty(); for (const Command &x : r.act.commands) ok &= w.Do(x, Threads).ok; return ok; };
	const std::vector<TownSpot> towns = w.Here().towns;
	/* Two shores of one water, and one of another. */
	const Vec2 first{667, -2764}, same{-2291, -3110}, other{3613, -917};
	h = Take(w, With(1, Window::PlaceDock));
	const std::string shores = fact(first, "Towns on this water");
	Check(shores.find(" km)") != std::string::npos && build(first), "the first dock names towns on the same water: " + shores);
	Check(fact(same, "To your other docks").empty() && !fact(other, "To your other docks").empty(), "one shore is joined, and one is not");
	int named = 0, right = 0;
	for (const TownSpot &t : towns) if (shores.find(t.name + " (") != std::string::npos) {
		named++;
		bool found = false;
		for (int k = 0; k < 24 * 30 && !found; k++) { const Vec2 p = t.centre + Vec2{rv::Cos(k * 0.2618), rv::Sin(k * 0.2618)} * (k / 24 * 20.0 + 60); found = fact(p, "Water").find("deep") != std::string::npos && fact(p, "To your other docks").empty(); }
		right += found;
	}
	Check(named == 3 && right >= 2, "and ships can come there", right); // One has only a street and houses at that water.
	/* Airports. */
	h = Take(w, With(1, Window::PlaceAirport));
	std::string range;
	for (const Part &p : Make(w, h.ask).parts) for (const Row &r : p.rows) if (r.cells[0].text == "The longest flight now") range = r.cells[1].text;
	std::string sizes;
	for (const Part &p : Make(w, h.ask).parts) if (p.title == "Kind of airport") for (const Button &b : p.buttons) sizes += b.text + ", ";
	Check(sizes == "Grass airstrip, Commuter airport, Town airport, City airport, International airport, Intercontinental airport, ", "airports from small to large: " + sizes);
	Check(range.find("Dandelion") != std::string::npos, "how far aircraft of 1925 fly: " + range);
	std::vector<Vec2> fields;
	for (const TownSpot &t : towns) for (int k = 0; k < 60; k++) if (const Vec2 p = t.centre + Vec2{rv::Cos(k * 0.5236), rv::Sin(k * 0.5236)} * (300 + k / 12 * 250.0); fact(p, "").empty()) { fields.push_back(p); break; }
	Vec2 a, b;
	double far = 0;
	for (Vec2 p : fields) for (Vec2 q : fields) if ((p - q).Length() > far) { far = (p - q).Length(); a = p; b = q; }
	Check(far > 6100 && fact(a, "To your nearest airport").empty() && build(a), "an airport, with a place far from it", far);
	Check(fact(b, "To your nearest airport").find("Too far") != std::string::npos, "the second one says that nobody can fly there: " + fact(b, "To your nearest airport"));
	for (Vec2 p : fields) if (const double d = (p - a).Length(); d > 2000 && d < 5500) { Check(!fact(p, "To your nearest airport").empty() && fact(p, "To your nearest airport").find("Too far") == std::string::npos, "and a nearer one that it is fine", d); break; }
}

/** What costs more than there is says so before the click, for the tools of the bars and for those of the game. */
static void TestMoney()
{
	auto w = Rails(3);
	const uint8_t who = Largest(*w);
	Economy &e = const_cast<Economy &>(*w->Money());
	Company &c = e.companies.at(who);
	c.cash = 1000000000000ll; e.settings[Setting::Unlimited] = e.settings[Setting::Creative] = 0;
	Hand h;
	Preview p;
	Vec2 a, b;
	auto put = [&](Vec2 q, bool down) { const Reply r = Use(*w, h, {q, true, down, 200, 0.05}); h = r.hand; return r; };
	for (int i = 0; i < 900 && !(p.ok && !p.edges.empty()); i++) {
		a = {double(i % 30) * 200 - 3000, double(i / 30) * 200 - 3000}; b = a + Vec2{400, 0};
		h = Take(*w, With(who, Window::Draw, 1));
		put(a, true); put(a, false); put(b, false);
		p = See(*w, h);
	}
	Check(p.ok && p.cost && *p.cost > 100 && !p.lacks && p.beyond.empty(), "a road that can be paid warns of nothing " + p.problem);
	if (!p.ok) return;
	const int64_t cost = *p.cost, most = e.MostLoan();
	auto price = [](const Preview &x) { for (const Row &r : x.Panel().rows) if (r.cells[0].text == "Price") return r.cells[1].tone; return Tone::Dim; };
	Check(price(p) == Tone::Normal, "its price is an ordinary one");
	c.cash = cost; Check(See(*w, h).ok, "exactly enough is enough");
	c.cash = cost / 2; c.loan = most;
	p = See(*w, h);
	Check(!p.ok && p.lacks == cost - cost / 2 && p.problem == "You are " + Cash(p.lacks) + " short." && price(p) == Tone::Bad, "too dear: " + p.problem);
	Check(p.after && !p.beyond.empty() && std::none_of(p.marks.begin(), p.marks.end(), [](const Mark &m) { return m.tone == Tone::Good; }), "the road still shows, with the part that is too dear", double(p.beyond.size()));
	double least = 1e9;
	for (Vec3 q : p.beyond) least = std::min(least, (q.XY() - a).Length());
	Check(least > 40 && least < 360, "that part begins on the way, not at the start", least);
	Check(PriceWords(p).find("It costs " + Cash(cost) + ". You are ") != std::string::npos, PriceWords(p));
	c.loan = 0;
	p = See(*w, h);
	Check(p.lacks <= most && p.problem == "You are " + Cash(p.lacks) + " short. A loan can cover that.", p.problem);
	const Reply r = put(b, true);
	const Reply up = put(b, false);
	Check(r.act.commands.empty() && up.act.commands.empty() && (r.say + up.say).find("short") != std::string::npos, "a click builds nothing and tells why: " + r.say + up.say);
	e.settings[Setting::Unlimited] = 1; h.over = true;
	Check(!See(*w, h).lacks && !PurseOf(*w, who).Lacks(cost), "endless money never warns");
	e.settings[Setting::Unlimited] = 0; e.settings[Setting::Creative] = 1;
	Check(!See(*w, h).lacks && !PurseOf(*w, who).Lacks(cost), "nor does the creative mode");
	e.settings[Setting::Creative] = 0;

	/* The tools of the game. */
	Draft d;
	d.ax = Mm(a.x); d.ay = d.by = Mm(a.y); d.bx = Mm(b.x);
	const Plan plan = MakePlan(w->land, *w->Net(), {}, d);
	Purse poor;
	poor.cash = plan.cost / 4;
	const Preview tip = TipOf(plan, nullptr, nullptr, &poor);
	Check(plan.ok && !tip.ok && tip.lacks == plan.cost - plan.cost / 4 && !tip.facts.empty() && price(tip) == Tone::Bad && TipOf(plan).ok, "the game's own line: " + tip.problem);
	Check(TipOf("Depot", false, "There is water.", {}, 500, nullptr, &poor).problem == "There is water." && TipOf("Depot", true, "", {}, plan.cost, nullptr, &poor).lacks > 0 && TipOf("Depot", true, "", {}, -5, nullptr, &poor).ok, "what cannot be built says that first, and money that comes back is no price");
	/* Two lanes of a highway, which run against each other: both are red at the same end. */
	Plan back = plan;
	std::reverse(back.line.begin(), back.line.end()); std::reverse(back.ground.begin(), back.ground.end()); std::reverse(back.state.begin(), back.state.end());
	const auto far = BeyondMoney({plan, back}, plan.cost / 2);
	const size_t n = plan.line.size();
	Check(far.size() == 2 && far[0].second == n && far[1].first == 0 && far[0].first > 0 && far[0].first < n && std::abs(double(n - far[0].first) - double(far[1].second)) <= 1, "both lanes at the same end", double(far[0].first));
	Check(BeyondMoney({plan}, -500)[0].first <= 1 && BeyondMoney({plan}, plan.cost)[0].first == n, "with a debt all of it, with enough nothing");
}

/** Lines that are only planned, own favourites, the price in words, and the time that a new line takes. */
static void TestPlans()
{
	auto w = Rails(3);
	const uint8_t who = Largest(*w);
	auto button = [&](const Ask &a, int32_t id) -> std::optional<Button> { for (const Part &p : Make(*w, a).parts) for (const Button &b : p.buttons) if (b.id == id) return b; return {}; };
	auto send = [&](const Act &a) { Result last; last.ok = !a.commands.empty(); for (const Command &c : a.commands) { last = w->Do(c, Threads); if (!last.ok) { std::printf("     %s\n", last.message.c_str()); break; } } return last.ok; };
	auto click = [&](Hand &h, Vec2 p) { Reply r = Use(*w, h, {p, true, true, 200, 0.05}); h = r.hand; const Reply up = Use(*w, h, {p, true, false, 200, 0.05}); h = up.hand; return r.act.commands.empty() && !r.ask ? up : r; };
	auto over = [&](Hand &h, Vec2 p) { h = Use(*w, h, {p, true, false, 200, 0.05}).hand; return See(*w, h); };
	auto drawings = [&] { std::vector<rv::Kept> out; for (auto &[id, k] : w->Drafts()) if (k.company == who) out.push_back(k); return out; };
	{
		/* The lines of dev.sh draws: each is built, one after the other. */
		auto full = Rails(3);
		const std::vector<TenLine> lines = TenLines(full->land, *full->Net(), *full->Around(), full->Map()->Towns()[0].p);
		size_t built = 0;
		for (const TenLine &l : lines) built += full->Do({0, Build{l.draft}, who}, Threads).ok;
		Check(lines.size() >= 6 && built == lines.size(), "lines beside a town and through woods can all be built", double(built));
	}
	const size_t had = drawings().size();
	auto roads = [&] { size_t n = 0; for (const EdgePtr &e : w->Net()->edges) n += e != nullptr; return n; };
	const size_t edges = roads();

	Ask draw = Take(*w, With(who, Window::Draw, 1)).ask;
	const std::optional<Button> only = button(draw, 700);
	Check(only && only->enabled && !only->pressed, "there is a switch to only plan lines");
	if (!only) return;
	const Act on = only->Do({});
	if (on.go) draw = *on.go;
	Check(button(draw, 700)->pressed, "it is on");
	/* Two pieces, one behind the other, where there is room. */
	Vec2 a{0, 0};
	bool found = false;
	std::string why;
	for (int i = 0; i < 900 && !found; i++) {
		a = {double(i % 30) * 200 - 3000, double(i / 30) * 200 - 3000};
		found = true;
		for (int k = 0; k < 2 && found; k++) { Hand h = Take(*w, draw); click(h, a + Vec2{k * 150.0, 0}); const Preview p = over(h, a + Vec2{k * 150.0 + 150, 0}); found = p.ok; if (!p.ok) why = p.problem; }
	}
	Check(found, "there is room for two pieces of road " + (found ? "" : why));
	Hand h = Take(*w, draw);
	click(h, a);
	Preview p = over(h, a + Vec2{150, 0});
	Check(p.ok && !p.cost && p.what.starts_with("Only planned") && p.commands.size() == 1, "a piece that is only planned has no price to pay: " + p.what);
	Check(send(click(h, a + Vec2{150, 0}).act), "it is kept");
	std::vector<rv::Kept> now = drawings();
	Check(now.size() == had + 1 && now.back().drafts.size() == 1, "as a drawing with one piece", double(now.size()));
	if (now.size() != had + 1) return;
	p = over(h, a + Vec2{300, 0});
	Check(p.ok, "the next piece begins at the end of the first, which is not built: " + p.problem);
	Check(send(click(h, a + Vec2{300, 0}).act), "it is kept too");
	now = drawings();
	Check(now.size() == had + 1 && now.back().drafts.size() == 2, "in the same drawing", double(now.back().drafts.size()));
	Check(roads() == edges, "nothing is built");
	const Sheet sheet = Make(*w, h.ask);
	const std::string bad = Wrong(sheet, h.ask);
	Check(bad.empty(), "its panel is well-formed " + bad);
	Keep(sheet, "tool-drawings");
	const uint32_t id = now.back().id;
	auto row = [&]() -> std::optional<Row> { for (const Part &x : Make(*w, h.ask).parts) if (x.title == "Draw now, build later") for (const Row &r : x.rows) if (r.key == id) return r; return {}; };
	auto press = [&](int32_t b, const Given &g = {}) { const auto r = row(); if (r) for (const Button &x : r->buttons) if (x.id == b) return send(x.Do(g)); return false; };
	Check(row() && row()->picked, "it is the one that goes on");
	Given g;
	g.text = "Road to the mill";
	Check(press(3, g) && drawings().back().name == g.text && drawings().back().drafts.size() == 2, "another name");
	Check(press(4) && drawings().back().drafts.size() == 1, "its last piece goes away");
	h = Take(*w, h.ask);
	click(h, a + Vec2{150, 0});
	over(h, a + Vec2{300, 0});
	Check(send(click(h, a + Vec2{300, 0}).act) && drawings().back().drafts.size() == 2, "and comes back");
	Check(press(1) && drawings().size() == had && roads() > edges, "all of it is built at once, and the drawing is gone", double(roads()) - double(edges));

	/* The ride. */
	const Riding ride = RidingOn(*w, who, rv::Kind::Track, Rail::Plain);
	Draft d;
	d.kind = rv::Kind::Track;
	Plan plan;
	for (int i = 0; i < 900 && !plan.ok; i++) { const Vec2 q{double(i % 30) * 200 - 3000, double(i / 30) * 200 - 3000}; d.ax = Mm(q.x); d.ay = d.by = Mm(q.y); d.bx = Mm(q.x + 800); plan = MakePlan(w->land, *w->Net(), {}, d); }
	const Preview tip = TipOf(plan, nullptr, &ride);
	std::string facts;
	for (const Row &r : tip.facts) facts += r.cells[0].text + ": " + r.cells[1].text + "; ";
	std::printf("     %s\n", facts.c_str());
	Check(plan.ok && tip.facts.size() > TipOf(plan).facts.size(), "a new track tells how long the ride takes");

	/* The price in words. */
	Preview price;
	Check(!PriceWords(price).empty(), "nothing to do is said too");
	price.shown = price.ok = true; price.what = "A road"; price.cost = 1234500;
	Check(PriceWords(price) == "A road. It costs $ 12,345. Nothing was built.", PriceWords(price));
	price.cost = -100000; Check(PriceWords(price).find("brings in $ 1,000") != std::string::npos, PriceWords(price));
	price.ok = false; price.problem = "There is water."; Check(PriceWords(price) == "A road. There is water.", PriceWords(price));

	/* Favourites. */
	auto taste = std::make_shared<Taste>();
	Ask stop = With(who, Window::PlaceStation);
	stop.taste = taste;
	stop = Take(*w, stop).ask;
	for (int i = 0; i < int(FAVOURITES); i++) {
		stop = stop.With(1, i + 1);
		const auto keep = button(stop, 991);
		if (!keep || !keep->enabled) { Check(false, "keeping a favourite", i); break; }
		Given name;
		name.text = "  Long\nplatform " + std::to_string(i) + "  ";
		const Act act = keep->Do(name);
		if (!act.taste) { Check(false, "a favourite changes the choices of the player", i); break; }
		taste = std::make_shared<Taste>(*act.taste);
		stop.taste = taste;
	}
	Check(taste->favourites.size() == FAVOURITES && taste->favourites[0].name == "Longplatform 0", "twelve favourites", double(taste->favourites.size()));
	Check(button(stop.With(1, 99), 991) && !button(stop.With(1, 99), 991)->enabled, "a thirteenth is refused");
	const auto first = button(stop, 900);
	const Act take = first ? first->Do({}) : Act{};
	Check(take.go && take.go->Filter(1) == 1 && button(*take.go, 900)->pressed && button(*take.go, 990), "a click sets the tool as it was kept");
	if (take.go) if (const auto bin = button(*take.go, 990)) { const Act act = bin->Do({}); Check(act.taste && act.taste->favourites.size() == FAVOURITES - 1, "and it can be thrown away"); }
	Taste back;
	ReadLikes(back, TextOfLikes(*taste));
	Check(back.favourites == taste->favourites, "favourites are kept in the file of the choices", double(back.favourites.size()));
	Check(FavouriteName(std::string(39, 'x') + "\u00E9") == std::string(39, 'x') && FavouriteName(" \n ").empty(), "names stay whole and short");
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

/** The brush that lowers says that water will run in, and then it does. Away from water it says nothing. */
static void TestFlood()
{
	MapChoices c;
	c.seed = 5; c.width = c.depth = 8;
	NewGame g;
	g.map = MapPlan::Make(c, Threads);
	g.settings[Setting::Unlimited] = 1; g.settings[Setting::Rivals] = 0; g.settings[Setting::Councils] = 0;
	World w(g, Threads);
	Random r{9};
	int warned = 0, came = 0, quiet = 0, dry = 0;
	double worst = 0;
	for (int k = 0; k < 40000 && (warned < 12 || dry < 12); k++) {
		const double x = r.Below(7001) - 3500.0;
		const double y = r.Below(7001) - 3500.0;
		const Vec2 p{x, y};
		auto wet = [&](double far) { for (double d = 0; d <= far; d += 5) for (int i = 0; i < 16; i++) if (const Vec2 q = p + Vec2{Cos(i * PI / 8), Sin(i * PI / 8)} * d; w.land.Water(q.x, q.y) != Terrain::NO_WATER) return true; return false; };
		if (w.land.Water(x, y) != Terrain::NO_WATER || !w.Net()->Near(x - 60, y - 60, x + 60, y + 60).empty()) continue;
		const bool close = wet(25);
		if (close ? warned >= 12 : dry >= 12 || wet(80)) continue;
		Hand h = Take(w, With(1, Window::Mould, 1));
		h.at = p; h.over = true;
		const double begin = Now();
		const Preview v = See(w, h);
		worst = std::max(worst, Now() - begin);
		std::string said;
		for (const Row &row : v.facts) if (row.cells[0].text == "Look out") said = row.cells[1].text;
		if (!v.ok) continue;
		if (!close) { dry++; quiet += said.empty(); continue; }
		if (said.empty()) continue; // High above the water.
		warned++;
		bool in = false;
		for (int i = 0; i < 400 && !in; i++) {
			Reply now = Use(w, h, {p, true, true, 200, 0.05});
			h = now.hand;
			for (const Command &what : now.act.commands) { const Result x2 = w.Do(what, Threads); in |= x2.message.find("ater runs in") != std::string::npos || x2.message.find("run away") != std::string::npos; }
		}
		came += in;
		if (!in) std::printf("      at %.0f, %.0f: %s\n", x, y, said.c_str());
	}
	Check(warned == 12 && came == 12, "where the brush warns, water comes", came);
	Check(dry == 12 && quiet == 12, "away from water it says nothing", quiet);
	std::printf("     the slowest preview took %.1f ms\n", worst);
}

} // namespace rvui

int main(int argc, char **argv)
{
	const std::string part = argc > 1 ? argv[1] : "";
	if (part.empty() || part == "look") rvui::TestLook();
	if (part.empty() || part == "use") rvui::TestUse(0);
	if (part.empty() || part == "stand") rvui::TestStand();
	if (part.empty() || part == "ships") rvui::TestUse(5);
	if (part.empty() || part == "aircraft") rvui::TestUse(6);
	if (part.empty() || part == "measure") rvui::TestMeasure();
	if (part.empty() || part == "help") rvui::TestHelp();
	if (part.empty() || part == "steps") rvui::TestSteps();
	if (part.empty() || part == "plans") rvui::TestPlans();
	if (part.empty() || part == "money") rvui::TestMoney();
	if (part.empty() || part == "reach") rvui::TestReach();
	if (part.empty() || part == "rigs") rvui::TestRigs();
	if (part.empty() || part == "designs") rvui::TestDesigns();
	if (part.empty() || part == "flood") rvui::TestFlood();
	std::printf("%d failed\n", failures);
	return failures != 0;
}
