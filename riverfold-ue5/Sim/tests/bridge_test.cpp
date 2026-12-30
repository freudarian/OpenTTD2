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
				for (size_t i = 0; i < TrainModels().size(); i++) if (TrainModels()[i].power && TrainModels()[i].needs == Rail::Plain && w.Money()->Today().year >= TrainModels()[i].from && w.Money()->Today().year <= TrainModels()[i].until) models[0] = uint16_t(i);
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

int main(int count, char **words)
{
	struct Part { const char *name; std::function<void()> run; } parts[] = {{"work", TestWork}, {"draw", TestDraw}, {"locked", TestLocked}, {"road", [] { Share(Kind::Road); }}, {"track", [] { Share(Kind::Track); }}};
	for (const Part &p : parts) if (count < 2 || !std::strcmp(words[1], p.name)) p.run();
	std::printf("%d failed\n", failures);
	return failures != 0;
}
