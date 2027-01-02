// Riverfold: checks of ships in the whole world: building at the shore, undo, saving, floods and other players.
// fleet_test PART runs one part. The parts are in main().
#include "common.h"
#include "rv/forecast.h"
#include "rv/save.h"
#include <set>

static const Parallel PARALLEL = Threads;

static World NewWorld(uint32_t seed, int size)
{
	MapChoices c;
	c.seed = seed; c.width = c.depth = size; c.sea = 35;
	NewGame g;
	g.map = MapPlan::Make(c, Threads);
	g.settings[Setting::Unlimited] = 1;
	g.settings[Setting::Disasters] = 0;
	g.settings[Setting::FirstYear] = 1930;
	return World(g, Threads);
}
static Command DockAt(Vec2 p, int size) { StationDraft d; d.kind = StopKind::Dock; d.ax = d.bx = Mm(p.x); d.ay = d.by = Mm(p.y); d.bays = size; d.join = JOIN_NONE; return {1, BuildStation{d}}; }
static Command At(HarbourTool tool, Vec2 p) { return {1, BuildHarbour{{tool, Mm(p.x), Mm(p.y)}}}; }
static uint16_t Coaster(const World &w)
{
	for (size_t i = 0; i < ShipModels().size(); i++) if (const ShipModel &m = ShipModels()[i]; OnSale(m, w.Money()->Today().year) && m.size.draught < 40) return uint16_t(i);
	return 0;
}
static bool SameCopy(const World &w, std::string &why)
{
	auto copy = Unpack(Pack(*w.Freeze(), {}, 1, Threads), Threads, why, {}, w.Map());
	if (copy && copy->Digest() != w.Digest()) why = "another game after loading";
	return copy && copy->Digest() == w.Digest();
}
/** The chart is changed bit by bit. It must be the same as a new one. */
static bool SoundChart(const World &w, std::string &why)
{
	const ChartPtr fresh = Chart::Make(w.Here(), w.land.Reach(), Threads), have = w.Fleet()->Water();
	if (*fresh == *have) return true;
	for (size_t i = 0; i < fresh->depth.size(); i++) if (fresh->depth[i] != have->depth[i] || fresh->head[i] != have->head[i]) {
		const Vec2 p = fresh->PointOf(int(i));
		why = "the chart is old at " + std::to_string(p.x) + ", " + std::to_string(p.y) + ": depth " + std::to_string(have->depth[i]) + " but " + std::to_string(fresh->depth[i]) + ", head " + std::to_string(have->head[i]) + " but " + std::to_string(fresh->head[i]);
		return false;
	}
	why = "the chart has another size";
	return false;
}

struct Line2 { bool ok = false; uint32_t from = 0, to = 0, yard = 0; Vec2 a, b, shed; std::string why; };
/** Two docks and a shipyard on the same water. */
static Line2 Connect(World &w, uint32_t seed)
{
	Line2 out;
	Random r{seed};
	const SeaPtr sea = w.Fleet()->SeaFor(ShipModels()[Coaster(w)].size);
	const int32_t reach = int32_t(w.land.Reach().x) - 300;
	int part = -1;
	auto place = [&]() { const double x = r.Below(uint32_t(2 * reach)); const double y = r.Below(uint32_t(2 * reach)); return Vec2{x - reach, y - reach}; };
	for (int k = 0; k < 40000 && !out.to; k++) {
		const Vec2 p = place();
		if (sea->Nearest(p, 200) < 0 || (out.from && (p - out.a).Length() < 700)) continue;
		const Result built = w.Do(DockAt(p, 1), Threads);
		if (!built.ok) { out.why = built.message; continue; }
		int here = -1;
		for (auto &[id, b] : w.Stops()->Plan()->berths) if (b.station == built.id) { const Mooring m = MooringAt(b, DockLength(b) / 2, 11); if (const int i = sea->Nearest(m.before, 60); i >= 0 && DockFits(*sea, b)) here = sea->part[size_t(i)]; }
		if (here < 0 || (part >= 0 && here != part)) { w.Do({1, Undo{}}, Threads); continue; }
		part = here;
		if (!out.from) { out.from = built.id; out.a = built.end.XY(); } else { out.to = built.id; out.b = built.end.XY(); }
	}
	for (int k = 0; k < 40000 && out.to && !out.yard; k++) {
		const Vec2 p = place();
		if (sea->Nearest(p, 200) < 0) continue;
		const Result built = w.Do(At(HarbourTool::Shipyard, p), Threads);
		if (!built.ok) { out.why = built.message; continue; }
		const Shipyard &y = w.Fleet()->Harbour()->yards.at(built.id);
		if (const int i = sea->Nearest(y.Gate(), 40); i < 0 || sea->part[size_t(i)] != part) { w.Do({1, Undo{}}, Threads); continue; }
		out.yard = built.id; out.shed = y.p - y.out * 10;
	}
	out.ok = out.yard != 0;
	return out;
}
static uint32_t Buy(World &w, const Line2 &l, const Parallel &parallel = PARALLEL)
{
	const Result r = w.Do({1, ShipCommand{BuyShip{l.yard, Coaster(w), NOTHING}}}, parallel);
	if (!r.ok) { std::printf("      %s\n", r.message.c_str()); return 0; }
	Order there, back;
	there.target = l.to; back.target = l.from;
	w.Do({1, ShipCommand{SetOrders{r.id, {there, back}}}}, parallel);
	w.Do({1, ShipCommand{RunTrain{r.id, true}}}, parallel);
	return r.id;
}

/** Nobody makes land where ships need their water. */
static void TestBury()
{
	World w = NewWorld(6, 8);
	const Line2 l = Connect(w, 5);
	Check(l.ok, "two docks and a shipyard " + l.why);
	if (!l.ok) return;
	const uint8_t rival = uint8_t(w.Do({0, EconomyCommand{StartCompany{}}}, Threads).id);
	const uint32_t id = Buy(w, l);
	const Shipyard yard = w.Fleet()->Harbour()->yards.at(l.yard);
	std::vector<Vec2> places{yard.Gate(), yard.Gate() + yard.out * 60};
	for (auto &[n, b] : w.Stops()->Plan()->berths) if (b.kind == StopKind::Dock) places.push_back(MooringAt(b, DockLength(b) / 2, 8).before);
	const auto deep = [&](Vec2 p) { return -w.land.Height(p.x, p.y); };
	auto fill = [&](Vec2 p, Brush brush) {
		Sculpt s;
		s.brush = brush; s.x = Mm(p.x); s.y = Mm(p.y); s.radius = 40000; s.strength = 10000; s.microseconds = 400000; s.level = 6000; s.stroke = 7;
		int done = 0;
		for (int k = 0; k < 12; k++) done += w.Do({rival, s, rival}, Threads).ok;
		return done;
	};
	int done = 0;
	bool same = true;
	for (Vec2 p : places) for (Brush b : {Brush::Flatten, Brush::Raise}) { const double was = deep(p); done += fill(p, b); same &= std::abs(deep(p) - was) < 0.06; }
	Check(places.size() == 4 && same, "the water in front of docks and shipyards stays", done);
	/* On the land behind it anybody may work, and out on the water too. */
	Check(fill(yard.p - yard.out * 200, Brush::Raise) > 0, "land behind it can be shaped");
	Check(fill(yard.Gate() + yard.out * 160, Brush::Raise) > 0, "and water farther away");
	for (int i = 0; i < 9000; i++) { w.Step(&PARALLEL); w.changed.clear(); }
	const Ship &s = w.Fleet()->ships.at(id);
	std::string why;
	Check(s.trouble == Unit::Trouble::None && Healthy(w, why), "the ship sails " + why);

	/* Rows of trees or plots and walls with a wrong size are refused before anything is built. */
	Command c = Line(Kind::Road, yard.p - yard.out * 300, yard.p - yard.out * 300 + yard.out.Left() * 200);
	const uint64_t before = w.Digest();
	for (int kind = 0; kind < 3; kind++) {
		Command bad = c;
		Build &b = std::get<Build>(bad.what);
		if (kind == 0) { b.rows.emplace_back(); b.rows[0].wide = 5; }
		if (kind == 1) { b.plots.emplace_back(); b.plots[0].wide = 5; }
		if (kind == 2) { b.walls.emplace_back(); b.walls[0].apart = 5; }
		const Result r = w.Do(bad, Threads);
		Check(!r.ok && w.Digest() == before && r.message == "This layer has a wrong size.", r.message, kind);
	}
}

static void TestLine()
{
	World w = NewWorld(6, 8);
	std::string why;
	const uint64_t before = w.land.Digest();
	Line2 l = Connect(w, 5);
	Check(l.ok, "two docks and a shipyard " + l.why);
	if (!l.ok) return;
	Check(SoundChart(w, why), "the chart is right " + why);
	const Shipyard yard = w.Fleet()->Harbour()->yards.at(l.yard);
	for (double s : {4.0, 14.0, 24.0}) { const Vec2 q = yard.p + yard.out * s; Check(std::abs(w.land.Height(q.x, q.y) - (yard.z - 0.3 - 0.16 * s)) < 0.4, "the ground slopes into the water", w.land.Height(q.x, q.y) - yard.z); }
	Check(FindTarget(*w.Net(), *w.Houses(), l.shed, w.Around().get()).harbour == l.yard, "the mouse finds the shipyard");
	Check(!w.Do(Line(Kind::Road, l.shed - yard.out.Left() * 80, l.shed + yard.out.Left() * 80), Threads).ok, "no road through it");
	for (int i = 0; i < 3; i++) Check(w.Do({1, Undo{}}, Threads).ok, "undo");
	Check(w.land.Digest() == before && w.Fleet()->Harbour()->yards.empty(), "the shore is as it was");
	for (int i = 0; i < 3; i++) { const Result again = w.Do({1, Redo{}}, Threads); Check(again.ok, "and again " + again.message); }
	l.from = w.Stops()->all.begin()->first; l.to = std::next(w.Stops()->all.begin())->first; l.yard = w.Fleet()->Harbour()->yards.begin()->first;
	std::vector<uint32_t> ids;
	for (int i = 0; i < 3; i++) ids.push_back(Buy(w, l));
	Check(ids[2] != 0, "three ships are bought");
	Check(!w.Do(At(HarbourTool::Remove, l.shed), Threads).ok, "a shipyard with ships stays");
	Check(!w.Do({1, Remove{Mm(l.shed.x), Mm(l.shed.y)}}, Threads).ok, "also with the bulldozer");
	const double t = Now();
	double worst = 0;
	std::set<std::pair<uint32_t, uint32_t>> calls; // Which ship was at which dock.
	for (int i = 0; i < 60000 && calls.size() < 6; i++) { const double s = Now(); w.Step(&PARALLEL); worst = std::max(worst, Now() - s); w.changed.clear(); for (auto &[id, x] : w.Fleet()->ships) if (x.state == TrainState::AtStation) calls.insert({id, x.berth}); }
	std::printf("      a step takes %.3f ms, at most %.1f ms\n", (Now() - t) / 60000, worst);
	for (uint32_t id : ids) { const Ship &s = w.Fleet()->ships.at(id); std::printf("      %s: %.0f m\n", s.name.c_str(), double(s.travelled)); }
	Check(calls.size() == 6, "all three call at both docks", double(calls.size()));
	/* A copy right after a command goes on the same. */
	w.Do(DockAt(l.a + (l.b - l.a).Unit() * 40, 1), Threads);
	auto copy = Unpack(Pack(*w.Freeze(), {}, 1, Threads), Threads, why, {}, w.Map());
	bool same = copy != nullptr;
	for (int i = 0; i < 2000 && same; i++) { w.Step(&PARALLEL); copy->Step(); if (i % 100 == 0) same = copy->Digest() == w.Digest(); }
	Check(same, "saved and loaded, it goes on the same " + why);
	Check(w.Fleet()->ships.size() == 3 && w.Stops()->all.size() >= 2, "all is there");
	/* They carry coal, and there is none here. */
	const LineLook look = LookAtLine(w, Kind::Canal, w.Fleet()->ships.at(ids[0]).list);
	Check(look.ok && look.vehicles == 1 && look.real > 0 && look.advice.find("goes empty") != std::string::npos, "a ship that leaves empty is told so: " + look.advice);
	/* A coal mine at its first dock: then it can wait there. */
	std::vector<uint32_t> &works = const_cast<Stations &>(*w.Stops()).all.at(l.from).industries;
	const std::vector<uint32_t> had = works;
	for (auto &[id, i] : w.Money()->industries) if (i.kind == Works::CoalMine) { works = {id}; break; }
	const LineLook mine = LookAtLine(w, Kind::Canal, w.Fleet()->ships.at(ids[0]).list);
	Check(mine.advice.find("wait until all is full") != std::string::npos, "and where its cargo comes from, to wait: " + mine.advice);
	works = had;
	/* Land under a ship. */
	const Ship *afloat = nullptr;
	for (auto &[id, s] : w.Fleet()->ships) if (w.Fleet()->Afloat(s) && s.state == TrainState::Driving) afloat = &s;
	if (afloat) {
		Sculpt s;
		s.brush = Brush::Flatten; s.x = Mm(afloat->p.x); s.y = Mm(afloat->p.y); s.radius = 80000; s.strength = 10000; s.level = 5000; s.microseconds = 50000; s.stroke = 9;
		Result r;
		for (int i = 0; i < 80; i++) r = w.Do({1, s}, Threads);
		Check(!r.ok && w.land.Water(afloat->p.x, afloat->p.y) != Terrain::NO_WATER, "no land under a ship: " + r.message);
	}
	Check(SoundChart(w, why), "the chart is still right " + why);
	/* The end of the company. */
	for (uint32_t id : ids) w.Do({1, ShipCommand{RunTrain{id, false}}}, Threads);
	const Result r = w.Do({0, EconomyCommand{CloseCompany{1}}, 0}, Threads);
	Check(r.ok && w.Fleet()->ships.empty() && w.Fleet()->Harbour()->yards.empty(), "a company goes with its ships " + r.message);
	for (int i = 0; i < 100; i++) w.Step(&PARALLEL);
	Check(SameCopy(w, why), "and the game goes on " + why);
}

/** A river boat goes through a canal with a lock, from one water to another. */
static void TestCanal()
{
	World w = NewWorld(7, 8);
	std::string why;
	uint16_t boat = 0;
	for (size_t i = 0; i < ShipModels().size(); i++) if (const ShipModel &m = ShipModels()[i]; OnSale(m, 1930) && m.size.beam <= 60 && m.size.height <= 75) boat = uint16_t(i);
	const SeaPtr sea = w.Fleet()->SeaFor(ShipModels()[boat].size);
	Random r{5};
	Vec2 a, b;
	uint32_t yard = 0;
	size_t locks = 0;
	for (int k = 0; k < 400000 && !yard; k++) {
		const double x = r.Below(7000) - 3500.0;
		const double y = r.Below(7000) - 3500.0;
		const double turn = r.Below(6283) / 1000.0;
		const double length = 500 + r.Below(1200);
		const Vec2 p{x, y}, d{Cos(turn), Sin(turn)}, q = p + d * length;
		const int from = sea->PartAt(p), to = sea->PartAt(q);
		if (from < 0 || to < 0 || !sea->Straight(p - d * 100, p) || !sea->Straight(q + d * 60, q)) continue;
		int land = 0;
		for (int i = 1; i < 20; i++) land += !sea->Open(p + d * (length * i / 20));
		if (land < 13) continue;
		if (from == to) if (const SeaWay round = FindWay(*sea, p, q); round.length < length + 2500) continue;
		const Command c = Line(Kind::Canal, p, q);
		const Plan plan = MakePlan(w.land, *w.Net(), *w.Houses(), std::get<Build>(c.what).draft, w.Around().get());
		if (!plan.ok || plan.locks.empty()) continue;
		/* A shipyard on the first water. */
		for (int n = 0; n < 3000 && !yard; n++) {
			const double u = r.Below(7000) - 3500.0;
			const double v = r.Below(7000) - 3500.0;
			if (sea->Nearest({u, v}, 100) < 0) continue;
			const Result built = w.Do(At(HarbourTool::Shipyard, {u, v}), Threads);
			if (!built.ok) continue;
			if (const int i = sea->Nearest(w.Fleet()->Harbour()->yards.at(built.id).Gate(), 40); i >= 0 && sea->part[size_t(i)] == from) yard = built.id; else w.Do({1, Undo{}}, Threads);
		}
		if (!yard) continue;
		const Result built = w.Do(c, Threads);
		if (!built.ok) { w.Do({1, Undo{}}, Threads); yard = 0; continue; }
		a = p - d * 100; b = q + d * 60; locks = plan.locks.size();
	}
	Check(yard, "a canal between two waters", double(locks));
	if (!yard) return;
	Result one = w.Do(At(HarbourTool::Buoy, a), Threads), two = w.Do(At(HarbourTool::Buoy, b), Threads);
	Check(one.ok && two.ok, "buoys on both sides " + one.message + two.message);
	{
		/* An area with nothing but a buoy can be cleared too. */
		const Result gone = w.Do({1, Clear{Mm(a.x - 6), Mm(a.y - 6), Mm(a.x + 6), Mm(a.y + 6), true, true, true, true, false, false}}, Threads);
		Check(gone.ok, "clearing a buoy " + gone.message);
		one = w.Do(At(HarbourTool::Buoy, a), Threads);
		Check(one.ok, "and it can come back " + one.message);
	}
	const Result ship = w.Do({1, ShipCommand{BuyShip{yard, boat, NOTHING}}}, Threads);
	Check(ship.ok, "a river boat " + ship.message);
	if (!one.ok || !two.ok || !ship.ok) return;
	Order there, back;
	there.kind = back.kind = OrderKind::Waypoint; there.target = two.id; back.target = one.id;
	Check(w.Do({1, ShipCommand{SetOrders{ship.id, {there, back}}}}, Threads).ok, "orders");
	w.Do({1, ShipCommand{RunTrain{ship.id, true}}}, Threads);
	/* A low bridge over it that opens. */
	EdgePtr water;
	for (const EdgePtr &e : w.Net()->edges) if (e && e->kind == Kind::Canal && (!water || e->Length() > water->Length())) water = e;
	double air = 100;
	for (double at = 60; at < water->Length() - 60 && air > 90; at += 10) {
		const Vec2 m = water->path.At(at), d = water->path.Direction(at).Left();
		Command c = Line(Kind::Road, m - d * 90, m + d * 90);
		std::get<Build>(c.what).draft.opens = true;
		const Plan plan = MakePlan(w.land, *w.Net(), *w.Houses(), std::get<Build>(c.what).draft, w.Around().get());
		if (plan.ok && plan.leaves[0].room < 6 && w.Do(c, Threads).ok) air = plan.leaves[0].room;
	}
	Check(air < 6, "a low bridge over the canal", air);
	int opened = 0, below = 0;
	bool up = false;
	bool worked = false, same = true, held = false;
	int far = 0;
	bool at_b = false;
	std::unique_ptr<World> guest;
	int joined = -1;
	uint32_t canal = 0;
	for (int i = 0; i < 90000 && far < 2; i++) {
		w.Step(&PARALLEL);
		const Ship &s = w.Fleet()->ships.at(ship.id);
		for (const LeafSite &x : w.Openings().Sites()) {
			const bool open = w.Openings().Up(x.id) >= 1;
			opened += open && !up;
			up = open;
			for (double d = -s.Body() / 2; d <= s.Body() / 2; d += 1) if (const Vec2 q = s.p + s.dir * d - x.p.XY(); !open && std::abs(q.Dot(x.along)) < x.half && std::abs(q.Cross(x.along)) < x.side) { below++; break; }
		}
		if (!w.Sluices().chambers.empty()) {
			worked = true;
			/* Somebody joins while it is in the lock. */
			if (!guest && joined < 0) { guest = Unpack(Pack(*w.Freeze(), {}, 1, Threads), Threads, why, {}, w.Map()); joined = i; for (const EdgePtr &e : w.Net()->edges) if (e && e->kind == Kind::Canal && !e->locks.empty()) canal = e->id; }
		}
		if (guest && i > joined) { guest->Step(); if (i == joined + 3000) { same = guest->Digest() == w.Digest(); guest = nullptr; } }
		if (canal && !held && NearestOf(*w.Net()->GetEdge(canal), s.p, false).distance < 8 && i % 50 == 0) { const Vec2 q = w.Net()->GetEdge(canal)->path.At(w.Net()->GetEdge(canal)->Length() / 2); held = true; Check(!w.Do({1, Remove{Mm(q.x), Mm(q.y)}}, Threads).ok, "the canal stays while a ship is in it"); }
		const bool near_b = (s.p - b).Length() < 120;
		far += near_b && !at_b;
		if (near_b || (s.p - a).Length() < 150) at_b = near_b;
	}
	Check(worked, "the lock works for it");
	Check(far > 1, "it goes through and back, and again", far);
	Check(held, "it was seen in the canal");
	Check(joined >= 0 && same, "a copy in the lock goes on the same " + why);
	Check(Healthy(w, why) && SoundChart(w, why), "all is sound " + why);
	Check(opened >= 2 && below == 0, "the low bridge opens for it each time", below ? -below : opened);
}

static uint64_t Wilder(uint32_t seed, int times, const Parallel &parallel, bool check)
{
	World w = NewWorld(6, 8);
	const Line2 l = Connect(w, 5);
	if (!l.ok) { Check(false, "a line " + l.why); return 0; }
	w.Do({0, Settle{}, 0}, Threads);
	Random r{seed};
	std::string why;
	int bought = 0, docks = 0, yards = 0, bridges = 0, dug = 0, undone = 0, refused = 0;
	double longest = 0;
	for (int i = 0; i < times; i++) {
		const std::vector<Vec2> places{l.a, l.b, l.shed};
		const Vec2 middle = places[r.Below(3)];
		const double x = r.Below(700);
		const double y = r.Below(700);
		const Vec2 p = middle + Vec2{x - 350, y - 350};
		const uint32_t what = r.Below(100);
		const double turn = r.Below(6283) / 1000.0;
		Command c = Wild(w, r, middle, 400);
		if (std::holds_alternative<PlaceTrain>(c.what)) c.what = Undo{};
		if (what < 12) c = DockAt(p, 1 + int(what % 3));
		else if (what < 20) c = At(what % 2 ? HarbourTool::Shipyard : HarbourTool::Buoy, p);
		else if (what < 24) c = At(HarbourTool::Remove, p);
		else if (what < 32) { if (w.Fleet()->Harbour()->yards.contains(l.yard) && w.Fleet()->ships.size() < 10) bought += Buy(w, l, parallel) != 0; continue; }
		else if (what < 40 && !w.Fleet()->ships.empty()) {
			auto s = w.Fleet()->ships.begin();
			std::advance(s, r.Below(uint32_t(w.Fleet()->ships.size())));
			c.what = what % 2 ? ShipCommand{SendToDepot{s->first, false}} : ShipCommand{SellShip{s->first}};
		} else if (what < 60) {
			Sculpt s;
			s.brush = what % 4 ? Brush::Flatten : Brush::Raise; s.x = Mm(p.x); s.y = Mm(p.y); s.radius = 20000 + int32_t(r.Below(60000)); s.strength = 10000; s.level = int32_t(r.Below(12000)) - 8000; s.microseconds = 50000; s.stroke = 100 + uint32_t(i);
			c.what = s;
			for (int k = 0; k < 15; k++) w.Do(c, parallel);
		} else if (what < 70) c = Line(Kind::Road, p, p + Vec2{Cos(turn), Sin(turn)} * 400, what < 64 ? 0 : 12, what < 64 ? 0 : 12), std::get<Build>(c.what).draft.opens = what < 64;
		else if (what < 78) c.what = Undo{};
		else if (what < 84) c = Line(Kind::Canal, p, p + Vec2{Cos(turn), Sin(turn)} * (150 + 5.0 * (what - 78) * 20));
		const Result done = w.Do(c, parallel);
		if (done.ok) { docks += what < 12; yards += what >= 12 && what < 20; dug += what >= 40 && what < 60; bridges += what >= 60 && what < 70; undone += std::holds_alternative<Undo>(c.what); } else refused++;
		std::unique_ptr<World> guest;
		if (check && i % 10 == 5) guest = Unpack(Pack(*w.Freeze(), {}, 1, Threads), Threads, why, {}, w.Map());
		bool sound = true;
		for (int k = 0; k < 100 && sound; k++) {
			const double t = Now();
			w.Step(&parallel);
			longest = std::max(longest, Now() - t);
			if (guest && k < 20) { guest->Step(&parallel); if (guest->Digest() != w.Digest()) { sound = false; why = "a copy goes on differently after " + std::to_string(k); } }
			if (check && k % 25 == 0) for (auto &[id, s] : w.Fleet()->ships) if (w.Fleet()->Afloat(s) && w.land.Water(s.p.x, s.p.y) == Terrain::NO_WATER) { sound = false; why = s.name + " lies on land at " + std::to_string(s.p.x) + ", " + std::to_string(s.p.y); }
		}
		w.changed.clear();
		if (!check) continue;
		if (sound && i % 4 == 0) sound = Healthy(w, why) && SoundChart(w, why);
		if (!sound) { Check(false, "wild building with ships, step " + std::to_string(i) + " what " + std::to_string(what) + ": " + why); return 0; }
	}
	if (check) {
		std::printf("      %d ships, %d docks, %d shipyards and buoys, %d brushes, %d bridges, %d undone, %d refused; longest step %.1f ms\n", bought, docks, yards, dug, bridges, undone, refused, longest);
		Check(bought > 3 && docks > 0 && yards > 0 && dug > 10 && undone > 3, "wild building with ships leaves everything sound");
	}
	return w.Digest();
}

static void TestSame()
{
	constexpr uint64_t EXPECTED = 0x1d3bbb075a2b2202;
	uint64_t digest[2];
	std::thread other([&] { digest[1] = Wilder(5, 100, Serial, false); });
	digest[0] = Wilder(5, 100, Threads, false);
	other.join();
	Check(digest[0] == digest[1], "one and eight threads give the same game with ships");
	std::printf("digest: 0x%016llx\n", static_cast<unsigned long long>(digest[0]));
	Check(digest[0] == EXPECTED, "a game with ships is the same as on the other computers");
}

/** Walls and steps between a road and the water. */
static void TestWalls()
{
	World w = NewWorld(1, 8);
	std::string why;
	const double reach = w.land.Reach().x - 700;
	/* Straight shores, with room for a road. */
	struct Place { Vec2 a, on; };
	std::vector<Place> places;
	auto deep = [&](Vec2 q) { const double z = w.land.Height(q.x, q.y), water = w.land.Water(q.x, q.y, z); return water == Terrain::NO_WATER ? 0 : std::max(0.0, water - z); };
	auto dry = [&](Vec2 q) { return deep(q) == 0; };
	for (double y = -reach; y < reach && places.size() < 6; y += 40) for (double x = -reach; x < reach && places.size() < 6; x += 40) for (int turn = 0; turn < 16; turn++) {
		const Vec2 a{x, y}, on{Cos(turn * PI / 8), Sin(turn * PI / 8)}, out = on.Left() * -1;
		bool good = places.empty() || (places.back().a - a).Length() > 500;
		for (double s = -20; s <= 220 && good; s += 20) {
			const Vec2 q = a + on * s;
			const double z = w.land.Height(q.x, q.y);
			good = dry(q) && z > 0.8 && z < 9 && deep(q + out * 50) > 0.5 && deep(q + out * 50) < 8 && !w.Net()->Nearest(q, 60, Kind::Road).edge && !w.Around()->InTheWay({q.x, q.y, z}, 60);
		}
		if (good) { places.push_back({a, on}); break; }
	}
	Check(places.size() >= 2, "there are straight shores", double(places.size()));
	int built = 0, longer = 0;
	for (size_t n = 0; n < places.size(); n++) {
		const auto [a, on] = places[n];
		Design d = OwnDesigns()[n % 2 ? 4 : 3];
		auto part = [&](double from, double to) {
			Draft line;
			const Vec2 p = a + on * from, q = a + on * to;
			line.ax = Mm(p.x); line.ay = Mm(p.y); line.bx = Mm(q.x); line.by = Mm(q.y);
			const Plan plan = MakePlan(w.land, *w.Net(), *w.Houses(), line, w.Around().get());
			const LayerPlan b = LayOut(*w.Net(), plan, d);
			if (!b.problem.empty()) std::printf("  %s\n", b.problem.c_str());
			return Build{line, b.more, b.rows, b.walls};
		};
		const Build c = part(0, 200);
		const World::Preview look = w.Try(c);
		const Result r = w.Do({1, c}, Threads);
		if (!r.ok || !look.problem.empty()) { std::printf("  %s / %s\n", r.message.c_str(), look.problem.c_str()); Check(r.ok == look.problem.empty(), "the preview knew that"); continue; }
		built++;
		Check(Healthy(w, why) && SoundChart(w, why) && SameCopy(w, why), "a wall at the water " + why, double(r.cost) / 100);
		Check(std::abs(double(look.cost - r.cost)) < 0.05 * double(r.cost), "  its price was known", double(look.cost) / 100);
		const Vec2 out = on.Left() * -1;
		auto test = [&](const char *name) {
			int seen = 0, points = 0; double high = 0, uneven = 0;
			for (auto &[id, wall] : w.Around()->lands->walls) for (const WallFace &f : FacesOf(w.land, *wall)) if (const double s = (f.p - a).Dot(on); s > 10 && s < 190) {
				points++; seen += f.seen && f.top > f.foot; high = std::max(high, f.top - f.foot);
				const Hit h = w.Net()->Nearest(f.p, 60, Kind::Road);
				uneven = std::max(uneven, std::abs(w.land.Height(f.p.x - out.x * 3, f.p.y - out.y * 3) - w.Net()->GetEdge(h.edge)->Z(h.s)));
			}
			Check(points > 60 && seen > points * 9 / 10, std::string("  ") + name + ": it is seen everywhere", seen);
			Check(uneven < 1, std::string("  ") + name + ": flat behind it", uneven);
			std::printf("  highest %.1f m\n", high);
		};
		test("alone");
		const Result more = w.Do({1, part(200, 400)}, Threads);
		if (more.ok) longer++; else std::printf("  no second part: %s\n", more.message.c_str());
		Check(Healthy(w, why), "the next part goes on " + why);
		if (more.ok) test("with a second part");
		/* A wall is hit by itself, and only there. */
		const WallPtr wall = w.Around()->lands->walls.rbegin()->second;
		const Vec2 mid = wall->line[wall->line.size() / 2];
		Check(FindTarget(*w.Net(), *w.Houses(), mid, w.Around().get()).wall == wall->id, "a wall can be chosen");
		const size_t count = w.Around()->lands->walls.size();
		const Result cut = w.Do({1, Clear{Mm(mid.x - 5), Mm(mid.y - 5), Mm(mid.x + 5), Mm(mid.y + 5), true, false, false, false, false, false}}, Threads);
		Check(cut.ok && w.Around()->lands->walls.size() == count + 1 && SameCopy(w, why), "a part is cleared away " + cut.message + why, double(w.Around()->lands->walls.size()));
		w.Do({1, Undo{}}, Threads);
		const Result gone = w.Do({1, Remove{Mm(mid.x), Mm(mid.y)}}, Threads);
		Check(gone.ok && w.Around()->lands->walls.size() == count - 1, "or the whole wall " + gone.message);
		w.Do({1, Undo{}}, Threads);
		if (more.ok) w.Do({1, Undo{}}, Threads);
		const Result back = w.Do({1, Undo{}}, Threads); Check(back.ok && w.Around()->lands->walls.empty(), "undo takes it all back");
	}
	Check(built >= 2 && longer, "walls are built", built);
}

int main(int count, char **words)
{
	struct Part { const char *name; std::function<void()> run; } parts[] = {{"line", TestLine}, {"bury", TestBury}, {"canal", TestCanal}, {"wild1", [] { Wilder(1, 200, Threads, true); }}, {"wild2", [] { Wilder(2, 200, Threads, true); }}, {"wild3", [] { Wilder(3, 200, Threads, true); }}, {"walls", TestWalls}, {"same", TestSame}};
	for (const Part &p : parts) if (count < 2 || !std::strcmp(words[1], p.name)) p.run();
	std::printf("%d failed\n", failures);
	return failures != 0;
}
