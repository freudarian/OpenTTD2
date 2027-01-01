// Riverfold: checks of bridges that open for ships: drawing them, and ships, road vehicles and trains that share one.
// bridge_test PART runs one part. The parts are in main().
#include "common.h"
#include "rv/bays.h"
#include "rv/save.h"
#include <set>

static const Parallel PARALLEL = Threads;

static World NewWorld(uint32_t seed, int size)
{
	MapChoices c;
	c.rules = LandRules();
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
		if (sea->Nearest(p, 200) < 0 || (out.from && ((p - out.a).Length() < 700 || (p - out.a).Length() > 1800))) continue;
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


static Command Opening(Kind kind, Vec2 a, Vec2 b) { Command c = Line(kind, a, b); std::get<Build>(c.what).draft.opens = true; return c; }
static Plan Try(const World &w, const Command &c) { return MakePlan(w.land, *w.Net(), *w.Houses(), std::get<Build>(c.what).draft, w.Around().get()); }
static uint16_t RoadModelNow(const World &w) { for (size_t i = 0; i < RoadModels().size(); i++) if (const RoadModel &m = RoadModels()[i]; !m.tram && m.load == Cargo::People && OnSale(m, w.Money()->Today().year)) return uint16_t(i); return 0; }

/** What goes over the bridge: a road with two stops and a depot, or a track with two stations. */
struct Over { bool ok = false; uint32_t edge = 0, one = 0, two = 0, yard = 0; LeafSite site; std::string why; };
static Over Across(World &w, const std::vector<Vec2> &way, Kind kind)
{
	Over o;
	for (double far : {170.0, 230.0, 300.0, 400.0}) for (size_t i = 0; i + 1 < way.size(); i++) for (double part : {0.0, 0.33, 0.66}) for (double turn : {0.0, 0.4, -0.4, 0.8, -0.8}) {
		const Vec2 p = way[i] + (way[i + 1] - way[i]) * part, dir = (way[i + 1] - way[i]).Unit().Left(), side = dir * Cos(turn) + dir.Left() * Sin(turn);
		const Vec2 a = p - side * far, b = p + side * far;
		const Command c = Opening(kind, a, b);
		const Plan plan = Try(w, c);
		if (!plan.ok) { if (far < 200) o.why = plan.problem; continue; }
		int built = 0;
		auto keep = [&](const Result &r) { if (r.ok) built++; else o.why = r.message; return r; };
		auto stop = [&](Vec2 q, Vec2 to) {
			StationDraft d;
			d.join = JOIN_NONE;
			if (kind == Kind::Track) { d.tracks = 1; d.ax = Mm(q.x); d.ay = Mm(q.y); d.bx = Mm(q.x + to.x * 130); d.by = Mm(q.y + to.y * 130); }
			else { const Vec2 at = q - to * 30 + to.Left() * 5; d.kind = StopKind::Bus; d.ax = Mm(at.x); d.ay = Mm(at.y); }
			return keep(w.Do({1, BuildStation{d}}, Threads));
		};
		const Result line = keep(w.Do(c, Threads));
		if (line.ok) {
			const Result r1 = stop(a, side * -1), r2 = r1.ok ? stop(b, side) : Result{};
			if (r1.ok && r2.ok) {
				o.one = r1.id; o.two = r2.id;
				Result shed;
				if (kind == Kind::Track) { if (keep(w.Do(Line(Kind::Track, a - side * 130, a - side * 220), Threads)).ok) { RailDraft d; d.tool = RailTool::Depot; d.ax = Mm((a - side * 225).x); d.ay = Mm((a - side * 225).y); shed = keep(w.Do({1, BuildRails{d}}, Threads)); } }
				else for (double s : {60.0, 75.0, 90.0}) for (int h : {1, -1}) if (!shed.ok) { const Vec2 q = a + side * s + side.Left() * (6.0 * h); shed = keep(w.Do({1, BuildRoads{{RoadTool::Yard, Mm(q.x), Mm(q.y), Rule::Auto}}}, Threads)); }
				if (shed.ok) {
					o.yard = kind == Kind::Track ? w.Rail()->Plan()->depots.begin()->first : shed.id;
					Leaves look;
					look.Follow(w.Net());
					if (look.Sites().empty()) { o.why = "no part that opens"; return o; }
					o.site = look.Sites().front(); o.edge = o.site.edge; o.ok = true; o.why.clear();
					return o;
				}
			}
		}
		while (built-- > 0) w.Do({1, Undo{}}, Threads);
	}
	return o;
}

/** A ship goes up and down below the bridge, while others go over it. */
static void Share(Kind kind)
{
	for (uint32_t seed = 9; seed < 40; seed++) {
		World w = NewWorld(seed, 8);
		const Line2 l = Connect(w, 5);
		if (!l.ok) continue;
		const uint32_t ship = Buy(w, l);
		std::vector<uint32_t> fleet{ship};
		std::vector<Vec2> way;
		for (int i = 0; i < 12000 && way.empty(); i++) { w.Step(&PARALLEL); w.changed.clear(); const Ship &s = w.Fleet()->ships.at(ship); if (s.phase == Ship::Phase::Sailing && s.aim == Ship::Aim::Dock && s.way.size() > 1 && s.marks.back() > 500 && std::min((s.way.front() - l.a).Length(), (s.way.front() - l.b).Length()) < 200) { way = s.way; if (s.marks.back() > 2600) break; } }
		if (way.empty() || w.Fleet()->ships.at(ship).marks.back() > 2600) { std::printf("      seed %u: %s\n", seed, way.empty() ? "no trip" : "too far"); continue; } // It must come by often.
		const Over o = Across(w, way, kind);
		if (!o.ok) { std::printf("      seed %u: %s\n", seed, o.why.c_str()); continue; }
		std::string why;
		Check(Healthy(w, why) && SoundChart(w, why) && SameCopy(w, why), "a bridge that opens " + why);
		std::printf("      it opens %.0f m, and leaves %.1f m of air when it is closed\n", o.site.half * 2, o.site.room);
		const double high = w.Fleet()->ships.at(ship).Model().size.height / 10.0;
		Check(o.site.room < high, "too low for the ship when it is closed", o.site.room);
		while (fleet.size() < 3) fleet.push_back(Buy(w, l));
		std::vector<uint32_t> ids;
		Order there, back;
		there.target = o.two; back.target = o.one;
		for (int n = 0; n < (kind == Kind::Road ? 5 : 1); n++) {
			Result r;
			if (kind == Kind::Road) { r = w.Do({1, TrafficCommand{BuyRoad{o.yard, RoadModelNow(w)}}}, Threads); w.Do({1, TrafficCommand{SetOrders{r.id, {there, back}}}}, Threads); w.Do({1, TrafficCommand{RunTrain{r.id, true}}}, Threads); }
			else {
				std::vector<uint16_t> models(1);
				for (size_t i = 0; i < TrainModels().size(); i++) if (TrainModels()[i].power && TrainModels()[i].needs == Rail::Plain && OnSale(TrainModels()[i], w.Money()->Today().year)) models[0] = uint16_t(i);
				r = w.Do({1, TrainCommand{BuyTrain{o.yard, models, 0}}}, Threads); w.Do({1, TrainCommand{SetOrders{r.id, {there, back}}}}, Threads); w.Do({1, TrainCommand{RunTrain{r.id, true}}}, Threads);
			}
			Check(r.ok, "it is bought " + r.message);
			if (r.ok) ids.push_back(r.id);
		}
		if (ids.empty()) return;
		int opened = 0, hit = 0, on = 0, passed = 0, crossed = 0, held = 0, waited = 0;
		std::map<uint32_t, double> was;
		std::map<uint32_t, bool> below;
		bool up = false;
		const int steps = 24000;
		for (int i = 0; i < steps; i++) {
			w.Step(&PARALLEL);
			w.changed.clear();
			const LeafState *s = w.Openings().Find(o.site.id);
			const bool open = s && s->angle == Leaves::OPEN, moves = s && s->angle > 0;
			if (moves && !up) opened++;
			up = moves;
			for (uint32_t id : fleet) {
				const Ship &x = w.Fleet()->ships.at(id);
				double least = 1e9;
				for (double d = -x.Body() / 2; d <= x.Body() / 2; d += 2) { const Vec2 q = x.p + x.dir * d - o.site.p.XY(); if (std::abs(q.Dot(o.site.along)) < 200) least = std::min(least, std::abs(q.Cross(o.site.along))); }
				const bool now = w.Fleet()->Afloat(x) && least < o.site.side;
				if (now && !open && hit++ % 1000 == 0) std::printf("      step %d: ship %u at %.0f along, phase %d, angle %d\n", i, id, (x.p - o.site.p.XY()).Dot(o.site.along), int(x.phase), s ? s->angle : -1);
				if (now && !below[id]) passed++;
				below[id] = now;
				waited += w.Fleet()->Afloat(x) && x.speed == 0 && x.phase == Ship::Phase::Sailing;
			}
			for (uint32_t id : ids) {
				Vec3 p;
				bool here = false;
				if (kind == Kind::Road) { const RoadVehicle &v = w.Roads()->vehicles.at(id); for (double d = 0; d <= v.body; d += 1) if (w.Roads()->Point(v, d, p)) here |= std::abs((p.XY() - o.site.p.XY()).Dot(o.site.along)) < o.site.half && std::abs((p.XY() - o.site.p.XY()).Cross(o.site.along)) < 10; if (w.Roads()->Point(v, 0, p)) { const double now = (p.XY() - o.site.p.XY()).Dot(o.site.along); if (was.contains(id) && (now < 0) != (was[id] < 0)) crossed++; was[id] = now; } }
				else { here = w.Rail()->Claimed(o.edge, o.site.s - o.site.half, o.site.s + o.site.half); const RealTrain &t = w.Rail()->trains.at(id); if (here && !below[1000 + id]) crossed++; below[1000 + id] = here; held += t.blocker == Railway::BRIDGE; }
				if (here && moves) on++;
			}
			if (open && i % 50 == 0 && opened == 2) { std::string no; if (!SameCopy(w, no)) { Check(false, "saved while it is open: " + no); return; } opened += 0; }
		}
		Check(opened >= 3, "it opens", opened);
		Check(hit == 0, "no ship is below it before it is quite open", hit);
		Check(on == 0, "and nobody is on it when it moves", on);
		Check(passed >= 4, "ships pass", passed);
		Check(crossed >= 6, "and vehicles go over it", crossed);
		int lost = 0;
		for (uint32_t id : fleet) lost += w.Fleet()->ships.at(id).trouble != Unit::Trouble::None;
		Check(lost == 0, "all ships find their way", lost);
		for (uint32_t id : fleet) { const Ship &x = w.Fleet()->ships.at(id); std::printf("      %s, phase %d, sailed %.0f m\n", w.Fleet()->StatusOf(x, Ships::Scene{*const_cast<Economy *>(w.Money()), *const_cast<Stations *>(w.Stops()), w.Here()}).c_str(), int(x.phase), x.travelled); }
		std::printf("      ships waited %d seconds in all, a train %d, of %d\n", waited / 20, held / 20, steps / 20);
		/* A copy goes on in the same way. */
		auto copy = Unpack(Pack(*w.Freeze(), {}, 1, Threads), Threads, why, {}, w.Map());
		for (int i = 0; i < 1500; i++) { w.Step(&PARALLEL); copy->Step(&PARALLEL); w.changed.clear(); copy->changed.clear(); }
		Check(copy->Digest() == w.Digest(), "a loaded game goes on in the same way");
		return;
	}
	Check(false, "no place for a bridge");
}

/** A low bridge may cut off the ships of its owner, but nobody else's. */
static void TestLocked()
{
	int tried = 0, opens = 0;
	for (uint32_t seed = 9; seed < 40 && tried < 3; seed++) {
		World w = NewWorld(seed, 8);
		const Line2 l = Connect(w, 5);
		if (!l.ok) continue;
		const uint32_t ship = Buy(w, l);
		const Result other = w.Do({0, EconomyCommand{StartCompany{}}, 0}, Threads);
		std::vector<Vec2> way;
		for (int i = 0; i < 12000 && way.empty(); i++) { w.Step(&PARALLEL); w.changed.clear(); const Ship &s = w.Fleet()->ships.at(ship); if (s.phase == Ship::Phase::Sailing && s.aim == Ship::Aim::Dock && s.way.size() > 1) way = s.way; }
		bool done = false;
		for (double far : {150.0, 250.0, 400.0}) for (size_t i = 0; i + 1 < way.size() && !done; i++) for (double turn : {0.0, 0.4, -0.4, 0.8, -0.8}) {
			const Vec2 p = (way[i] + way[i + 1]) * 0.5, dir = (way[i + 1] - way[i]).Unit().Left(), side = dir * Cos(turn) + dir.Left() * Sin(turn);
			Command c = Line(Kind::Road, p - side * far, p + side * far);
			const Plan plan = Try(w, c);
			if (done || !plan.ok || w.ShipsCutOff(*plan.after) != std::vector<std::string>{w.Fleet()->ships.at(ship).name}) continue;
			done = true;
			tried++;
			const uint64_t before = w.Digest();
			c.player = 2; c.company = uint8_t(other.id);
			Result r = w.Do(c, Threads);
			Check(!r.ok && r.message.find("another company") != std::string::npos && w.Digest() == before, "refused: " + r.message);
			std::get<Build>(c.what).draft.opens = true;
			const Result open = w.Do(c, Threads);
			std::printf("      with a part that opens: %s\n", open.ok ? "built" : open.message.c_str());
			opens += open.ok;
			if (open.ok) w.Do({2, Undo{}, uint8_t(other.id)}, Threads);
			c.player = c.company = 1;
			std::get<Build>(c.what).draft.opens = false;
			r = w.Do(c, Threads);
			Check(r.ok && w.ShipsCutOff(*w.Net()).empty(), "for the own ship it is only a warning " + r.message);
			std::string why;
			Check(w.Do({1, Undo{}}, Threads).ok && SoundChart(w, why), "undo " + why);
		}
	}
	Check(tried > 0 && opens > 0, "low bridges over a way of ships", tried);
}

/** Drawing: over canals, over rivers, and where it is not possible. */
static void TestDraw()
{
	World w = NewWorld(6, 8);
	Random r{5};
	std::string why;
	const double size = w.land.Reach().x - 300;
	int canals = 0, waters = 0, tracks = 0;
	std::map<std::string, int> no;
	for (int k = 0; k < 4000 && (canals < 6 || waters < 12 || tracks < 5); k++) {
		const double x = (r.Below(20001) / 10000.0 - 1) * size, turn = r.Below(6283) / 1000.0, length = 150 + r.Below(700);
		const double y = (r.Below(20001) / 10000.0 - 1) * size;
		const Vec2 a{x, y}, d{Cos(turn), Sin(turn)}, b = a + d * length;
		const Kind kind = k % 3 ? Kind::Road : Kind::Track;
		bool canal = false;
		if (canals < 6 && k % 2) { /* A canal first, and then a low road over it. */
			const Vec2 m = (a + b) * 0.5;
			if (w.Do(Line(Kind::Canal, m - d.Left() * 250, m + d.Left() * 250), Threads).ok) canal = true;
		}
		Command c = Opening(kind, a, b);
		const Plan p = Try(w, c);
		if (!p.ok) { no[p.problem]++; if (canal) w.Do({1, Undo{}}, Threads); continue; }
		const uint64_t before = w.Digest();
		const Result done = w.Do(c, Threads);
		if (!done.ok || !Healthy(w, why) || !SoundChart(w, why)) { Check(false, "the plan was right, but: " + done.message + why); return; }
		size_t leaves = 0;
		for (const EdgePtr &e : w.Net()->edges) if (e) for (const Leaf &l : e->leaves) { leaves++; if (l.s < l.half || l.s > e->Length() - l.half || !e->OnBridge(l.s - l.half) || !e->OnBridge(l.s + l.half)) { Check(false, "a part that opens without bridge beside it"); return; } }
		if (leaves < p.leaves.size() || p.leaves.empty()) { Check(false, "the parts of the plan", double(leaves)); return; }
		canals += canal; waters += !canal; tracks += kind == Kind::Track;
		if (canal && canals == 1) std::printf("      over a canal: %.0f m opens, %.1f m of air below it, %.0f in all\n", p.leaves[0].half * 2, p.leaves[0].room, double(p.cost) / 100);
		if (canals + waters < 4) {
			w.Do({1, Undo{}}, Threads);
			Check(w.Net()->Nearest(p.path.At(p.leaves[0].s), 3, kind).edge == 0, "undo");
			if (!w.Do({1, Redo{}}, Threads).ok || !SameCopy(w, why)) Check(false, "redo, saved and loaded " + why);
			/* The middle of it cannot be cut, and nothing may join it. */
			const Vec2 q = p.path.At(p.leaves[0].s), side = p.path.Direction(p.leaves[0].s).Left();
			Check(!Try(w, Line(kind, q, q + side * 200)).ok, "nothing joins it");
			Check(!w.Do({1, NewBridge{Mm(q.x), Mm(q.y), BridgeKind::Hanging}}, Threads).ok, "it does not become a hanging bridge");
		}
		(void)before;
	}
	Check(canals >= 3, "over canals", canals);
	Check(waters >= 5, "over rivers and bays", waters);
	Check(tracks >= 2, "also for tracks", tracks);
	for (auto &[text, n] : no) if (n > 20) std::printf("      %4d %s\n", n, text.c_str());
}

/** Without a world: its times, and that the road has its turn when ships come without end. */
static void TestWork()
{
	auto net = std::make_shared<Network>();
	const uint32_t a = net->AddNode({0, 0, 5}), b = net->AddNode({200, 0, 5});
	const uint32_t id = net->AddEdge(Kind::Road, a, b, Path::Straight({0, 0}, {200, 0}), std::vector<double>(101, 5), std::vector<uint8_t>(101, 1));
	auto e = std::make_shared<Edge>(*net->GetEdge(id));
	e->leaves.push_back({7, 100, 20, 2});
	net->Replace(e);
	Leaves l;
	l.Follow(net);
	Check(l.Sites().size() == 1 && l.Sites()[0].edge == id, "one part that opens");
	bool busy = true;
	auto empty = [&](const LeafSite &) { return !busy; };
	for (int i = 0; i < 300; i++) { l.Ask(7, false); l.Step(empty); }
	Check(l.Shut(7) && l.Up(7) == 0 && l.ShutOn(id, 0, 90) && !l.ShutOn(id, 0, 70), "it waits until nobody is on it");
	busy = false;
	int first = 0, open = 0, shut = 0, free = 0;
	for (int i = 0; i < 6000; i++) { const bool may = l.Ask(7, false); l.Step(empty); if (may && !first) first = i; open += may; shut += l.Shut(7); free += !l.Shut(7); }
	Check(first == Leaves::OPEN, "eight seconds to open", first);
	Check(open > 2500 && free > 1000 && l.Healthy(), "ships and the road in turn", double(free) / (free + shut));
	/* A ship below it holds it, however long that takes. */
	while (!l.Ask(7, false)) l.Step(empty);
	bool stays = true;
	for (int i = 0; i < 5000; i++) { l.Ask(7, true); l.Step(empty); stays &= l.Up(7) == 1; }
	Check(stays, "it never comes down on a ship");
	for (int i = 0; i < 1500; i++) l.Step(empty);
	Check(l.states.empty(), "then it rests");
}

/* ---------------------------------------------------------------- Junctions on a bridge */

static World Flat()
{
	MapChoices c;
	c.seed = 5; c.width = c.depth = 4; c.empty = true; c.trees = Amount::None;
	NewGame g;
	g.map = MapPlan::Make(c, Threads);
	g.settings[Setting::FirstYear] = 1960;
	g.settings[Setting::Unlimited] = 1;
	g.settings[Setting::Rivals] = 0;
	g.settings[Setting::Disasters] = 0;
	return World(g, Threads);
}
static Result Draw(World &w, Kind kind, RoadKind road, Vec2 a, Vec2 b, double up_a, double up_b, BridgeKind bridge = BridgeKind::Auto)
{
	Command c = Line(kind, a, b, up_a, up_b);
	Draft &d = std::get<Build>(c.what).draft;
	if (kind == Kind::Road) d.road = road;
	d.bridge = bridge;
	return w.Do(c, Threads);
}
/** The places where three or more lines meet on a bridge. */
static std::vector<uint32_t> Decks(const World &w)
{
	std::vector<uint32_t> out;
	for (const auto &n : w.Net()->nodes) {
		if (!n || n->edges.size() < 3) continue;
		bool all = true;
		for (uint32_t id : n->edges) { const Edge &e = *w.Net()->GetEdge(id); all &= e.OnBridge(e.a == n->id ? 0 : e.Length()); }
		if (all) out.push_back(n->id);
	}
	return out;
}
static std::string Shape(const World &w) { std::string s; for (const auto &e : w.Net()->edges) if (e) for (size_t i = 0; i < e->z.size(); i++) { char t[80]; std::snprintf(t, sizeof t, "%.6f %.6f %.6f %d;", e->line[i].x, e->line[i].y, e->z[i], int(e->bridge[i])); s += t; } return s; }

static void TestDeck()
{
	const struct { const char *name; Kind kind; RoadKind road; Vec2 a, b; double up_a, up_b; } cases[] = {
		{"a ramp of a street", Kind::Road, RoadKind::Street, {0, 0}, {60, -300}, 0, 0}, {"a level side street", Kind::Road, RoadKind::Street, {0, 0}, {60, 300}, 0, 10},
		{"streets that cross", Kind::Road, RoadKind::Street, {60, -400}, {-60, 400}, 10, 10}, {"a street that splits", Kind::Road, RoadKind::Street, {0, 0}, {300, -150}, 0, 0},
		{"a ramp of a highway", Kind::Road, RoadKind::Highway, {0, 0}, {60, -300}, 0, 0}, {"highways that cross", Kind::Road, RoadKind::Highway, {60, -400}, {-60, 400}, 10, 10},
		{"a track that splits", Kind::Track, RoadKind::Street, {0, 0}, {700, -120}, 0, 0}, {"a level side track", Kind::Track, RoadKind::Street, {0, 0}, {600, 300}, 0, 10}, {"tracks that cross", Kind::Track, RoadKind::Street, {60, -400}, {-60, 400}, 10, 10}};
	for (const auto &c : cases) {
		World w = Flat();
		const std::string name = c.name;
		std::string why;
		Result r = Draw(w, c.kind, c.road, {-400, -80}, {400, 80}, 10, 10);
		Check(r.ok, name + ": first the bridge " + r.message);
		const std::string before = Shape(w);
		r = Draw(w, c.kind, c.road, c.a, c.b, c.up_a, c.up_b);
		const auto decks = Decks(w);
		const bool flat = c.kind == Kind::Track && c.a.x != 0; // Tracks that cross have no switch, so no node, as on the ground.
		Check(r.ok && decks.size() == (flat ? 0 : 1) && Healthy(w, why) && SameCopy(w, why), name + " " + r.message + why, double(decks.size()));
		if (!r.ok || decks.empty() != flat) continue;
		if (flat) {
			int shared = 0;
			for (const auto &e : w.Net()->edges) if (e) for (double s = 0; s < e->Length(); s += 1) for (bool left : {false, true}) shared += SharedSide(*w.Net(), *e, s, left);
			Check(shared > 8 && shared < 60, "  no railing stands on the other track", shared);
			continue;
		}
		const Node &n = *w.Net()->GetNode(decks[0]);
		if (c.kind == Kind::Road) {
			RoadSurface s;
			AddCrossing(s, *w.Net(), n.id);
			double low = 1e9;
			for (const Vertex &v : s.deck.vertices) low = std::min(low, double(v.p.z));
			Check(!s.deck.indices.empty() && low < n.p.z - 1, "  it has walls and an underside", n.p.z - low);
			Check(low < w.land.Height(n.p.x, n.p.y), "  and a pillar down to the ground", low);
			/* A road that passes below the middle of it: no pillar stands on that. */
			const double turn = c.b.y < c.a.y ? 1 : -1;
			if (Draw(w, Kind::Road, RoadKind::Street, n.p.XY() + Vec2{-90, 110 * turn}, n.p.XY() + Vec2{90, -110 * turn}, 0, 0).ok) {
				RoadSurface t;
				AddCrossing(t, *w.Net(), n.id);
				double near = 1e9;
				for (const Vertex &v : t.deck.vertices) if (v.p.z < n.p.z - 5) for (const auto &e : w.Net()->edges) if (e && !e->OnBridge(0) && !e->OnBridge(e->Length())) near = std::min(near, NearestOf(*e, v.p.XY()).distance);
				Check(near > 5, "  no pillar on a road below it", near);
				w.Do({1, Undo{}}, Threads);
			} else std::printf("      nothing passes below it\n");
		} else {
			int shared = 0, far = 0;
			for (uint32_t id : n.edges) { const Edge &e = *w.Net()->GetEdge(id); const double near = 6, off = 250; for (bool left : {false, true}) { shared += SharedSide(*w.Net(), e, e.a == n.id ? near : e.Length() - near, left); far += e.Length() > off && SharedSide(*w.Net(), e, e.a == n.id ? off : e.Length() - off, left); } }
			Check(shared >= 2 && far == 0, "  no railing stands between the two tracks, and further on there is one", shared);
		}
		/* Another kind for the bridge, but none that leaves no room for the side line. */
		const Vec2 at = w.Net()->GetEdge(n.edges[0])->At(w.Net()->GetEdge(n.edges[0])->Length() / 2).XY();
		const Result arch = w.Do({1, NewBridge{Mm(at.x), Mm(at.y), BridgeKind::SteelArch}}, Threads);
		if (arch.ok) { Check(Healthy(w, why), "  an arch on one arm " + why); w.Do({1, Undo{}}, Threads); } else std::printf("      arch: %s\n", arch.message.c_str());
		w.Do({1, Undo{}}, Threads);
		Check(Shape(w) == before && Healthy(w, why), "  Undo mends the bridge " + why);
		r = w.Do({1, Redo{}}, Threads);
		Check(r.ok && Decks(w).size() == 1, "  and Redo makes it again " + r.message);
		/* Without the side line it is a bridge without a junction again. */
		for (bool more = true; more;) {
			more = false;
			for (const auto &e : w.Net()->edges) if (const Vec2 q = e ? e->path.At(e->Length() / 2) : Vec2{}; e && std::abs(q.y - q.x / 5) > 5) { r = w.Do({1, Remove{Mm(q.x), Mm(q.y)}}, Threads); more = r.ok; Check(r.ok, "  it goes away " + r.message); break; }
		}
		int ground = 0, meet = 0;
		double length = 0;
		for (const auto &e : w.Net()->edges) if (e) { length += e->Length(); for (uint8_t b : e->bridge) ground += b != uint8_t(Bed::Bridge); }
		for (const auto &k : w.Net()->nodes) meet += k && k->edges.size() > 2;
		Check(ground == 0 && meet == 0 && std::abs(length - 815.8) < 2 && Healthy(w, why) && SameCopy(w, why), "  and the bridge is whole again " + why, length);
	}
	/* What can't be. */
	auto refused = [](const char *what, Kind first, BridgeKind bridge, Kind second, Vec2 a, Vec2 b, double ua, double ub) {
		World w = Flat();
		Result r = Draw(w, first, RoadKind::Street, {-400, -80}, {400, 80}, 10, 10, bridge);
		Check(r.ok, std::string(what) + ": first the bridge " + r.message);
		r = Draw(w, second, RoadKind::Street, a, b, ua, ub);
		Check(!r.ok, std::string("  refused: ") + r.message);
	};
	refused("an arch", Kind::Road, BridgeKind::SteelArch, Kind::Road, {0, 0}, {60, -300}, 0, 0);
	refused("a track across a road", Kind::Road, BridgeKind::Auto, Kind::Track, {60, -400}, {-60, 400}, 10, 10);
}

/** The tool Bridge asks for a steady line of bridges: it goes over what lies there, or says how. */
static void TestLeap()
{
	auto leap = [](World &w, Kind kind, double before, double behind, double up, double end) {
		Command c = Line(kind, {0, -before}, {0, behind}, up, end);
		Draft &d = std::get<Build>(c.what).draft;
		d.steady = d.straight = true; d.wish = Draft::Wish::Structures;
		if (kind == Kind::Track) d.straight = false;
		return w.Do(c, Threads);
	};
	for (Kind below : {Kind::Road, Kind::Track}) for (Kind kind : {Kind::Road, Kind::Track}) {
		World w = Flat();
		std::string why;
		Check(Draw(w, below, RoadKind::Highway, {-500, 0}, {500, 0}, 0, 0).ok, "something to cross");
		Result r = leap(w, kind, 60, 60, 0, 0);
		double before = 0, behind = 0;
		double up = 0, end = 0;
		const size_t at = r.message.find("Begin the bridge"), more = r.message.find("Or begin it ");
		Check(!r.ok && at != std::string::npos && more != std::string::npos && std::sscanf(r.message.c_str() + at, "Begin the bridge %lf m before it, and end it %lf", &before, &behind) == 2 && std::sscanf(r.message.c_str() + more, "Or begin it %lf m above the ground and end it at %lf", &up, &end) == 2, "  too short: " + r.message);
		auto over = [&](const char *what) {
			int roads = 0;
			for (const auto &e : w.Net()->edges) roads += e != nullptr;
			Check(r.ok && roads == 2 && Decks(w).empty() && Healthy(w, why), std::string("  it goes over with the ") + what + " that it asks for " + r.message + why, roads);
			if (r.ok) w.Do({1, Undo{}}, Threads);
		};
		r = leap(w, kind, before, behind, 0, 0);
		over("length");
		r = leap(w, kind, 60, 60, up, end);
		over("height");
		/* Without that wish a road crosses a road at the same height, as always. */
		if (below == Kind::Road && kind == Kind::Road) { r = Draw(w, kind, RoadKind::Street, {0, -60}, {0, 60}, 0, 0); Check(r.ok && Healthy(w, why) && w.Net()->nodes.size() > 5, "  and a usual road makes a crossing " + r.message); }
	}
}

/** Roads and tracks at random heights over hills that mostly begin or end on a bridge that is there, with removals and other kinds of bridges between them. */
static void TestWildDeck(uint32_t seed)
{
	MapChoices c;
	c.seed = seed; c.width = c.depth = 4;
	NewGame g;
	g.map = MapPlan::Make(c, Threads);
	g.settings[Setting::FirstYear] = 1960;
	g.settings[Setting::Unlimited] = 1;
	g.settings[Setting::Rivals] = 0;
	World w(g, Threads);
	Random r{seed};
	std::string why;
	int built = 0, most = 0;
	bool healthy = true, exact = true;
	auto within = [&](double size) { return double(r.Below(uint32_t(size * 2))) - size; };
	for (int i = 0; i < 500 && healthy && exact; i++) {
		std::vector<Vec2> places;
		for (const auto &e : w.Net()->edges) if (e) for (double s = 0; s < e->Length(); s += 15) if (e->OnBridge(s)) places.push_back(e->At(s).XY());
		auto any = [&] { const double x = within(700); const double y = within(700); return Vec2{x, y}; };
		const Vec2 a = !places.empty() && r.Below(4) ? places[r.Below(uint32_t(places.size()))] : any();
		const double far = 120 + r.Below(450), turn = r.Below(628) / 100.0;
		const Vec2 b = !places.empty() && !r.Below(5) ? places[r.Below(uint32_t(places.size()))] : a + Vec2{Cos(turn), Sin(turn)} * far;
		const uint32_t what = r.Below(12);
		const std::string before = i % 5 ? "" : Shape(w);
		Result res;
		if (what == 0) res = w.Do({1, Remove{Mm(a.x), Mm(a.y)}}, Threads);
		else if (what == 1) { const auto kind = BridgeKind(r.Below(int(BridgeKind::COUNT))); res = w.Do({1, NewBridge{Mm(a.x), Mm(a.y), kind}}, Threads); }
		else if (what == 2) res = w.Do({1, Undo{}}, Threads);
		else {
			const Kind kind = r.Below(3) ? Kind::Road : Kind::Track;
			const auto road = RoadKind(r.Below(int(RoadKind::COUNT)));
			const double up_a = r.Below(14); const double up_b = r.Below(3) ? r.Below(14) : 0;
			res = Draw(w, kind, road, a, b, up_a, up_b);
		}
		if (!res.ok && !before.empty()) exact = Shape(w) == before;
		if (!res.ok) continue;
		built++;
		healthy = Healthy(w, why);
		most = std::max(most, int(Decks(w).size()));
		if (!healthy) std::printf("      command %d of kind %u from %.1f, %.1f to %.1f, %.1f\n", i, what, a.x, a.y, b.x, b.y);
		for (uint32_t id : Decks(w)) { RoadSurface s; AddCrossing(s, *w.Net(), id); Vec3 at; if (!s.asphalt.indices.empty() && Folded(s.asphalt, at) < -0.01) { healthy = false; why = "a folded crossing at " + std::to_string(at.x) + ", " + std::to_string(at.y); } }
	}
	Check(healthy && built > 60, "wild bridges leave a healthy network " + why, built);
	Check(exact, "what is refused changes nothing");
	Check(most >= 5, "many of them meet on a bridge", most);
	Check(SameCopy(w, why), "saved and loaded " + why);
}

/** Buses or trains that take a junction on a bridge both ways. */
static void Decked(Kind kind)
{
	World w = Flat();
	const bool rail = kind == Kind::Track;
	const double reach = rail ? 1000 : 600;
	Vec2 west{-reach, 0}, east{reach, 0};
	const Vec2 south = rail ? Vec2{1000, -250} : Vec2{80, -350};
	auto must = [&](const Result &r, const char *what) { Check(r.ok, std::string(what) + " " + r.message); return r; };
	must(Draw(w, kind, RoadKind::Street, {-300, 0}, {300, 0}, 10, 10), "a bridge");
	must(Draw(w, kind, RoadKind::Street, {-300, 0}, west, 0, 0), "a ramp in the west");
	if (rail) { must(Draw(w, kind, RoadKind::Street, west, west - Vec2{200, 0}, 0, 0), "level track"); west.x -= 200; }
	must(Draw(w, kind, RoadKind::Street, {300, 0}, east, 0, 0), "a ramp in the east");
	if (rail) { must(Draw(w, kind, RoadKind::Street, east, east + Vec2{200, 0}, 0, 0), "level track"); east.x += 200; }
	must(Draw(w, kind, RoadKind::Street, {0, 0}, south, 0, 0), "a ramp on the side");
	const auto decks = Decks(w);
	Check(decks.size() == 1, "a junction on the bridge", double(decks.size()));
	if (decks.size() != 1) return;
	const Vec2 middle = w.Net()->GetNode(decks[0])->p.XY();
	auto stop = [&](Vec2 end, Vec2 out) {
		StationDraft d;
		d.join = JOIN_NONE;
		if (rail) { d.tracks = 1; d.ax = Mm(end.x); d.ay = Mm(end.y); d.bx = Mm(end.x + out.x * 130); d.by = Mm(end.y + out.y * 130); }
		else { const Vec2 at = end - out * 30 + out.Left() * 5; d.kind = StopKind::Bus; d.ax = Mm(at.x); d.ay = Mm(at.y); }
		return must(w.Do({1, BuildStation{d}}, Threads), "a stop").id;
	};
	/* The way that a line really has at its end. */
	auto way = [&](Vec2 end) { for (const auto &e : w.Net()->edges) if (e) { if ((e->path.At(0) - end).Length() < 2) return e->path.Direction(0) * -1; if ((e->path.At(e->Length()) - end).Length() < 2) return e->path.Direction(e->Length()); } return Vec2{1, 0}; };
	const Vec2 out = way(west);
	const uint32_t a = stop(west, out), b = stop(east, way(east)), c = stop(south, way(south));
	uint32_t yard = 0;
	if (rail) { must(Draw(w, kind, RoadKind::Street, west + out * 130, west + out * 220, 0, 0), "a track to the depot"); RailDraft d; d.tool = RailTool::Depot; d.ax = Mm((west + out * 225).x); d.ay = Mm((west + out * 225).y); if (must(w.Do({1, BuildRails{d}}, Threads), "a depot").ok) yard = w.Rail()->Plan()->depots.begin()->first; }
	else { const Vec2 q = west - out * 75 + out.Left() * 6; yard = must(w.Do({1, BuildRoads{{RoadTool::Yard, Mm(q.x), Mm(q.y), Rule::Auto}}}, Threads), "a depot").id; }
	if (failures) return;
	std::vector<uint32_t> ids;
	for (int n = 0; n < (rail ? 1 : 4); n++) {
		Order one, two, three;
		one.target = b; two.target = a; three.target = c;
		const std::vector<Order> orders{one, two, three, two};
		Result r;
		if (rail) {
			std::vector<uint16_t> models(1);
			for (size_t i = 0; i < TrainModels().size(); i++) if (TrainModels()[i].power && TrainModels()[i].needs == Rail::Plain && OnSale(TrainModels()[i], w.Money()->Today().year)) models[0] = uint16_t(i);
			r = w.Do({1, TrainCommand{BuyTrain{yard, models, 0}}}, Threads); w.Do({1, TrainCommand{SetOrders{r.id, orders}}}, Threads); w.Do({1, TrainCommand{RunTrain{r.id, true}}}, Threads);
		} else { r = w.Do({1, TrafficCommand{BuyRoad{yard, RoadModelNow(w)}}}, Threads); w.Do({1, TrafficCommand{SetOrders{r.id, orders}}}, Threads); w.Do({1, TrafficCommand{RunTrain{r.id, true}}}, Threads); }
		if (must(r, "it is bought").ok) ids.push_back(r.id);
	}
	/* How often somebody comes from the junction onto the two lines behind it, and the height there. */
	int straight = 0, aside = 0;
	double low = 1e9;
	std::map<uint32_t, int> side;
	for (int i = 0; i < 16000; i++) {
		w.Step(&PARALLEL);
		w.changed.clear();
		for (uint32_t id : ids) {
			Vec3 p;
			if (rail) p = w.Rail()->HeadOf(w.Rail()->trains.at(id)); else if (!w.Roads()->Point(w.Roads()->vehicles.at(id), 0, p)) continue;
			if ((p.XY() - middle).Length() < 60) low = std::min(low, p.z - w.land.Height(p.x, p.y));
			const int now = p.x < middle.x - 20 ? 1 : p.y > middle.y - 12 && p.x > middle.x + (rail ? 500 : 150) ? 2 : p.y < middle.y - 40 ? 3 : 0;
			if (!now) continue;
			if (side[id] == 1 && now == 2) straight++;
			if (side[id] == 1 && now == 3) aside++;
			side[id] = now;
		}
	}
	std::string why;
	Check(straight >= (rail ? 1 : 2) && aside >= (rail ? 1 : 2), "they go straight on and down the side ramp", aside);
	Check(low > 5, "and stay on the bridge", low);
	Check(Healthy(w, why) && SameCopy(w, why), "saved and loaded with traffic on it " + why);
	std::printf("      %d times straight on, %d times aside\n", straight, aside);
}

/** A railway on a bridge: two tracks side by side with crossovers, a branch from both, a line across and a depot behind a switch. Trains use all of it while something is built there and undone again. */
static void TestElevated()
{
	World w = Flat();
	const_cast<Economy &>(*w.Money()).settings[Setting::Breakdowns] = 0; // No services: the depot lies on the wrong side for them.
	constexpr double UP = 10, D = 5;
	std::string why;
	Result r;
	auto must = [&](const char *what) { Check(r.ok && Healthy(w, why), std::string(what) + " " + r.message + why); return r.id; };
	auto track = [&](const char *what, Vec2 a, Vec2 b, double ua, double ub) { r = Draw(w, Kind::Track, RoadKind::Street, a, b, ua, ub); must(what); };
	/* In one piece it gets cables, which have no room beside them. What goes on from its end has. */
	r = Draw(w, Kind::Track, RoadKind::Street, {-600, 0}, {600, 0}, UP, UP);
	must("a long bridge");
	r = Draw(w, Kind::Track, RoadKind::Street, {0, 0}, {300, -150}, UP, UP);
	Check(!r.ok && r.message.find("pieces of at most 1000 m") != std::string::npos, "nothing joins it between its cables, and it says what to do: " + r.message);
	r = Draw(w, Kind::Track, RoadKind::Street, {600, 0}, {1150, 0}, UP, 0);
	must("but a line goes on from its end");
	while (w.Do({1, Undo{}}, Threads).ok) {}

	auto station = [&](Vec2 a, Vec2 b) { StationDraft s; s.ax = Mm(a.x); s.ay = Mm(a.y); s.bx = Mm(b.x); s.by = Mm(b.y); s.tracks = 2; s.join = JOIN_NONE; r = w.Do({1, BuildStation{s}}, Threads); return must("a station"); };
	/** The two open ends that are nearest to a place, in order of x or y. */
	auto ends = [&](Vec2 p, bool x) {
		std::vector<std::pair<double, Vec2>> all;
		for (const NodePtr &n : w.Net()->nodes) if (n && n->edges.size() == 1) all.push_back({(n->p.XY() - p).Length(), n->p.XY()});
		std::sort(all.begin(), all.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
		Vec2 a = all.at(0).second, b = all.at(1).second;
		if (x ? b.x < a.x : b.y < a.y) std::swap(a, b);
		return std::array<Vec2, 2>{a, b};
	};
	const uint32_t west = station({-1560, -2}, {-1430, -2}), east = station({1560, 7}, {1430, 7}), south = station({330, -1330}, {330, -1200}), north = station({-300, 1400}, {-300, 1270}), other = station({-300, -1330}, {-300, -1200});
	const auto at_west = ends({-1420, 2}, false), at_east = ends({1420, 2}, false), at_south = ends({330, -1190}, true), at_north = ends({-300, 1260}, true), at_other = ends({-300, -1190}, true);
	for (double x = -600; x < 600; x += 400) track("the deck", {x, 0}, {x + 400, 0}, UP, UP);
	track("a ramp", {-600, 0}, {-1150, 0}, UP, 0); track("a ramp", {600, 0}, {1150, 0}, UP, 0);
	auto beside = [&](double a, double b) { Draft d = std::get<Build>(Line(Kind::Track, {a, 0}, {b, 0}).what).draft; d.beside = Draft::Beside::Parallel; d.apart = Mm(D); r = w.Do({1, Build{d}}, Threads); };
	beside(-1150, 1150);
	Check(!r.ok && r.message.find("pieces of at most 1000 m") != std::string::npos, "the whole second track is too long for one bridge, and it says what to do: " + r.message);
	for (Vec2 part : {Vec2{-1150, -500}, Vec2{-500, 300}, Vec2{300, 1150}}) { beside(part.x, part.y); must("a second track beside it"); }
	for (int i : {0, 1}) { track("to the west", {-1150, i * D}, at_west[size_t(i)], 0, 0); track("to the east", {1150, i * D}, at_east[size_t(i)], 0, 0); }
	track("crossover", {-580, 0}, {-490, D}, UP, UP); track("crossover", {-470, D}, {-380, 0}, UP, UP); track("crossover", {380, 0}, {470, D}, UP, UP); track("crossover", {490, D}, {580, 0}, UP, UP);
	track("the branch", {-60, 0}, {200, -400}, UP, UP); track("its ramp", {200, -400}, {300, -950}, UP, 0); for (Vec2 p : at_south) track("its station", {300, -950}, p, 0, 0);
	r = Draw(w, Kind::Track, RoadKind::Street, {-120, D}, {200, -400}, UP, UP);
	Check(!r.ok && r.message.find("Turn off more sharply") != std::string::npos, "from the far track it has to cross the near one: " + r.message);
	track("with a narrower bend", {-180, D}, {-40, -260}, UP, UP);
	auto on = [&](Vec2 p) { const Hit h = w.Net()->Nearest(p, 60, Kind::Track); return h.edge ? w.Net()->GetEdge(h.edge)->At(h.s).XY() : p; };
	track("it joins the branch", {-40, -260}, on({240, -650}), UP, 5); track("from the east", {360, 0}, on({215, -480}), UP, UP);
	track("a line across", {-300, 400}, {-300, -400}, UP, UP);
	for (int i : {1, -1}) { track("its ramp", {-300, i * 400.0}, {-300, i * 950.0}, UP, 0); track("its station", {-300, i * 950.0}, i > 0 ? at_north[0] : at_other[1], 0, 0); }
	track("a track to a depot", {-250, D}, {250, 260}, UP, 0); track("level", {250, 260}, {340, 300}, 0, 0); track("another one", {-300, 1400}, {-300, 1477}, 0, 0);
	auto rails = [&](RailTool tool, Vec2 a, Vec2 b, int every) { RailDraft d; d.tool = tool; d.ax = Mm(a.x); d.ay = Mm(a.y); d.bx = Mm(b.x); d.by = Mm(b.y); d.one_way = true; if (every) { d.drag = true; d.every = every; } r = w.Do({1, BuildRails{d}}, Threads); return r.id; };
	const uint32_t yards[2] = {rails(RailTool::Depot, {343, 301}, {}, 0), rails(RailTool::Depot, {-300, 1480}, {}, 0)};
	Check(yards[0] && yards[1] && Decks(w).size() == 11, "two depots, and a deck with many switches", double(Decks(w).size()));
	rails(RailTool::Signal, {-345, -1}, {345, -1}, 120); must("signals to the east");
	rails(RailTool::Signal, {365, D + 1}, {-365, D + 1}, 120); must("signals to the west");
	for (Vec2 p : {Vec2{-480, 2}, Vec2{480, 2}, Vec2{200, -400}, Vec2{-250, D}, Vec2{-180, D}, Vec2{-60, 0}, Vec2{360, 0}, Vec2{300, -950}}) rails(RailTool::Junction, p, {}, 0); // Where none is missing it says so.

	std::map<uint32_t, std::pair<uint32_t, int>> calls; // Of each train: the last station, and how many.
	const struct { uint32_t yard; uint32_t a, b; } lines[] = {{yards[0], east, west}, {yards[0], south, west}, {yards[0], east, south}, {yards[1], other, north}};
	for (const auto &l : lines) {
		std::vector<uint16_t> models(1);
		for (size_t i = 0; i < TrainModels().size(); i++) if (TrainModels()[i].power && TrainModels()[i].needs == Rail::Plain && OnSale(TrainModels()[i], w.Money()->Today().year)) models[0] = uint16_t(i);
		for (size_t i = 0; i < TrainModels().size() && models.size() < 4; i++) if (!TrainModels()[i].power && TrainModels()[i].load == Cargo::People && TrainModels()[i].needs == Rail::Plain && OnSale(TrainModels()[i], w.Money()->Today().year)) models.resize(4, uint16_t(i));
		r = w.Do({1, TrainCommand{BuyTrain{l.yard, models, 0}}}, Threads);
		const uint32_t id = must("a train");
		Order a, b;
		a.target = l.a; b.target = l.b;
		w.Do({1, TrainCommand{SetOrders{id, {a, b}}}}, Threads); w.Do({1, TrainCommand{RunTrain{id, true}}}, Threads);
		calls[id] = {};
	}
	auto run = [&](int steps) {
		for (int i = 0; i < steps; i++) { w.Step(&PARALLEL); w.changed.clear(); for (auto &[id, c] : calls) if (const uint32_t at = w.Rail()->trains.at(id).caller.last_station; at != c.first) c = {at, c.second + 1}; }
	};
	Random random{7};
	int built = 0, bridges = 0, late = 0, wrong = 0;
	for (int i = 0; i < 700 && !wrong; i++) {
		run(70);
		const std::string before = Shape(w);
		const size_t signals = w.Rail()->Plan()->signals.size();
		const uint32_t what = random.Below(6);
		const double x = double(random.Below(1100)) - 550, y = double(random.Below(500)) - 400, side = random.Below(2) ? D : 0, more = random.Below(600);
		if (what < 2) r = Draw(w, Kind::Track, RoadKind::Street, {x, side}, {x + more - 300, y}, 0, what ? UP : 0);
		else if (what == 2) r = Draw(w, Kind::Track, RoadKind::Street, {x, 300}, {x + more / 3 - 100, -300}, UP, UP);
		else if (what == 3) r = w.Do({1, Remove{Mm(x), Mm(side)}}, Threads);
		else if (what == 4) { r = w.Do({1, NewBridge{Mm(x), Mm(side), BridgeKind(1 + random.Below(5))}}, Threads); bridges += r.ok; }
		else rails(RailTool::Signal, {x, side ? D + 1 : -1}, {}, 0);
		if (!r.ok) { wrong += Shape(w) != before; continue; }
		built++;
		wrong += !Healthy(w, why);
		run(int(random.Below(60)));
		r = w.Do({1, Undo{}}, Threads);
		late += !r.ok;
		wrong += !r.ok || Shape(w) != before || w.Rail()->Plan()->signals.size() != signals || !Healthy(w, why);
	}
	Check(!wrong && built > 200 && bridges > 50, "what is built there can be undone below the trains " + r.message + why, built);
	Check(late == 0, "also another kind of bridge", bridges);
	int least = 1000;
	for (const auto &[id, c] : calls) least = std::min(least, c.second);
	Check(least >= 6, "and all trains go on over the switches", least);
	Check(w.Rail()->trains.size() == 4 && SameCopy(w, why), "saved and loaded with traffic on it " + why);
}

int main(int count, char **words)
{
	struct Part { const char *name; std::function<void()> run; } parts[] = {{"work", TestWork}, {"draw", TestDraw}, {"locked", TestLocked}, {"road", [] { Share(Kind::Road); }}, {"track", [] { Share(Kind::Track); }}, {"deck", TestDeck}, {"leap", TestLeap}, {"deck_wild1", [] { TestWildDeck(1); }}, {"deck_wild2", [] { TestWildDeck(2); }}, {"deck_wild3", [] { TestWildDeck(3); }}, {"decked_road", [] { Decked(Kind::Road); }}, {"decked_rail", [] { Decked(Kind::Track); }}, {"elevated", TestElevated}};
	for (const Part &p : parts) if (count < 2 || !std::strcmp(words[1], p.name)) p.run();
	std::printf("%d failed\n", failures);
	return failures != 0;
}
