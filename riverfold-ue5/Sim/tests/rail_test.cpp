// Riverfold: checks of trains in a whole game: a line between two towns, building around it, saving and undo.
// rail_test PART runs one part. The parts are in main().
#include "common.h"
#include "rv/route.h"
#include "rv/addon.h"
#include "rv/lost.h"
#include "rv/sound.h"
#include "rv/save.h"
#include "rv/tuning.h"

static const Parallel PARALLEL = Threads;
namespace rv { struct TestVehicles {
	static void End(World &w, uint8_t company) { w.Closed(company); }
	/** A year of a station with so many people, in a town with so many. */
	static void Year(World &w, uint32_t id, int32_t come, int32_t live)
	{
		Station &s = w.stations->all.at(id);
		s.town = 1; s.rated[Cargo::People].in_month = come; w.towns->list[1].people = live;
		for (int i = 0; i < 12; i++) { w.tick += World::MONTH; w.MonthOfSquare(s); }
		w.tick -= 12 * World::MONTH; s.town = 0; s.rated.erase(Cargo::People); w.towns->list.erase(1);
	}
	static void Set(World &w, const Slab &s) { w.SetSlab(s); }
	static uint64_t WoodsOf(const World &w) { return w.woods->Digest(); }
	/** Towns build much at once. */
	static void Grow(World &w) { for (auto &[id, t] : w.towns->list) for (int k = 0; k < 10; k++) w.TownBuilds(t, true); w.changed.clear(); }
}; } // What a bankruptcy does.

static World NewWorld(uint32_t seed, int size)
{
	MapChoices c;
	c.rules = LandRules();
	c.seed = seed; c.width = c.depth = size;
	NewGame g;
	g.map = MapPlan::Make(c, Threads);
	g.settings[Setting::Unlimited] = 1;
	g.settings[Setting::Disasters] = 0;
	g.settings[Setting::Breakdowns] = 0;
	return World(g, Threads);
}
static uint16_t Model(const char *name) { for (size_t i = 0; i < TrainModels().size(); i++) if (!std::strcmp(TrainModels()[i].name, name)) return uint16_t(i); std::abort(); }
static Command RailWork(RailTool tool, Vec2 p, int32_t every = 0, Vec2 to = {})
{
	RailDraft d;
	d.tool = tool; d.ax = Mm(p.x); d.ay = Mm(p.y); d.bx = Mm(to.x); d.by = Mm(to.y);
	if (every) { d.drag = true; d.every = every; }
	return {1, BuildRails{d}};
}

/** A single track between two towns, with a station at each end, and a depot behind the first one. */
struct Between { bool ok = false; uint32_t from = 0, to = 0, depot = 0; Vec2 shed, middle; std::string why; };
static Between Connect(World &w)
{
	Between b;
	/* These tests are about tracks, so any river near the town may be crossed. */
	w.Do({1, EconomyCommand{ChangeSetting{Setting::Walking, 0}}}, Threads);
	std::vector<std::pair<const TownData *, const TownData *>> pairs;
	for (auto &[i, s] : w.Cities()->list) for (auto &[j, t] : w.Cities()->list) if (double far = (s.Centre() - t.Centre()).Length(); i < j && far > 900 && far < 3400 && s.people > 250 && t.people > 250) pairs.push_back({&s, &t});
	std::vector<Vec2> turns;
	for (int k = 0; k < 9; k++) turns.push_back({double(k / 3 - 1) * 120, double(k % 3 - 2) * 90});
	for (int k = 0; k < 35; k++) turns.push_back({double(k / 7 - 2) * 170, double(k % 7 - 4) * 70}); // Where streets leave no room for those.
	for (auto [s, t] : pairs) for (Vec2 move : turns) {
		const Vec2 way = (t->Centre() - s->Centre()).Unit();
		const Vec2 a = s->Centre() + way.Left() * move.x + way * (s->Radius() * 0.7 + move.y), c = t->Centre() + way.Left() * move.x - way * (t->Radius() * 0.7 + move.y);
		if ((c - a).Dot(way) < 600) continue;
		auto station = [&](Vec2 p) {
			StationDraft d;
			d.ax = Mm(p.x); d.ay = Mm(p.y); d.bx = Mm(p.x + way.x * 130); d.by = Mm(p.y + way.y * 130);
			d.join = JOIN_NONE;
			Result r = w.Do({1, BuildStation{d}}, Threads);
			if (r.ok && w.Stops()->all.at(r.id).homes < 40) { w.Do({1, Undo{}}, Threads); r.ok = false; r.message = "Nobody lives here."; }
			return r;
		};
		int built = 0;
		auto keep = [&](const Result &r) { if (r.ok) built++; else b.why = r.message; return r.ok; };
		const Vec2 start = a, end = c - way * 130;
		Result one = station(start), two;
		if (keep(one) && keep(two = station(end)) && keep(w.Do(Line(Kind::Track, start + way * 130, end), Threads)) && keep(w.Do(Line(Kind::Track, start, start - way * 90), Threads)) && keep(w.Do(RailWork(RailTool::Depot, start - way * 90), Threads))) {
			b.ok = true; b.from = one.id; b.to = two.id; b.shed = start - way * 95; b.middle = w.Net()->GetEdge(w.Net()->Nearest((start + end) * 0.5, 200, Kind::Track).edge)->path.At(200);
			b.depot = w.Rail()->Plan()->depots.begin()->first;
			b.why.clear();
			return b;
		}
		while (built-- > 0) w.Do({1, Undo{}}, Threads);
	}
	return b;
}
static uint32_t Buy(World &w, const Between &b, int coaches)
{
	std::vector<uint16_t> models{Model("Kestrel")};
	for (int i = 0; i < coaches; i++) models.push_back(Model("Coach"));
	Result r = w.Do({1, TrainCommand{BuyTrain{b.depot, models, 0}}}, Threads);
	Check(r.ok, "a train is bought " + r.message, double(r.cost) / 100);
	if (!r.ok) return 0;
	Order there, back;
	there.target = b.to; back.target = b.from;
	w.Do({1, TrainCommand{SetOrders{r.id, {there, back}}}}, Threads);
	Check(w.Do({1, TrainCommand{RunTrain{r.id, true}}}, Threads).ok, "and leaves");
	return r.id;
}
static void Run(World &w, int steps) { for (int i = 0; i < steps; i++) { w.Step(&PARALLEL); w.changed.clear(); } }
static std::string Status(const World &w, uint32_t train)
{
	const Place place = w.Here();
	return w.Rail()->StatusOf(w.Rail()->trains.at(train), {const_cast<Economy &>(*w.Money()), const_cast<Stations &>(*w.Stops()), place});
}
static uint64_t Undone(const World &w)
{
	uint64_t h = w.land.Digest() * 31 + w.Trees()->Digest() * 7 + w.Bare().Digest();
	for (const EdgePtr &e : w.Net()->edges) h += e != nullptr;
	Hasher rails;
	rails(w.Rail()->Plan()->signals, w.Rail()->Plan()->waypoints);
	for (auto &[id, d] : w.Rail()->Plan()->depots) rails(id, d);
	return (h * 1000003 + rails.hash) * 1000003 + uint64_t(w.Money()->companies.at(1).cash);
}

static void TestLine()
{
	World w = NewWorld(29, 8);
	std::string why;
	const Between b = Connect(w);
	Check(b.ok && Healthy(w, why), "two towns get a railway " + b.why + why);
	if (!b.ok) return;
	const Vec2 in = b.shed + (b.shed - b.middle).Unit() * 10;
	Check(FindTarget(*w.Net(), *w.Houses(), in, w.Around().get()).depot == b.depot, "the mouse finds the depot");

	/* The depot goes and comes back. */
	uint64_t before = Undone(w);
	Result r = w.Do({1, Remove{Mm(in.x), Mm(in.y)}}, Threads);
	Check(r.ok && w.Rail()->Plan()->depots.empty(), "a depot can go " + r.message, double(r.cost) / 100);
	r = w.Do({1, Undo{}}, Threads);
	Check(r.ok && Undone(w) == before, "undo brings it back " + r.message);
	r = w.Do(Line(Kind::Road, in + Vec2{0, 60}, in - Vec2{0, 60}), Threads);
	Check(!r.ok, "no road through a depot: " + r.message);
	r = w.Do(Line(Kind::Track, b.shed, in + (in - b.middle).Unit() * 150), Threads);
	Check(!r.ok, "no track goes on behind it: " + r.message);
	Check(Undone(w) == before, "nothing has changed");
	bool bare = true;
	for (const GrownPlant &p : PlantsIn(w.land, *w.Trees(), int(in.x) - 30, int(in.y) - 30, 60)) bare &= !OnDepot(*w.Rail()->Plan(), p.p.XY(), 0);
	Check(bare, "no trees in the depot");

	/* Money. */
	const uint32_t id = Buy(w, b, 3);
	if (!id) return;
	const double now = Now();
	Run(w, 12 * World::MONTH);
	const RealTrain &t = w.Rail()->trains.at(id);
	std::printf("  a year in %.0f ms; %s; earned %.0f, cost %.0f; %.1f km\n  %s\n", Now() - now, t.name.c_str(), double(t.earned + t.earned_before) / 100, double(t.cost + t.cost_before) / 100, t.travelled / 1000, Status(w, id).c_str());
	Check(t.earned + t.earned_before > 0, "it earns money", double(t.earned + t.earned_before) / 100);
	Check(!w.Stops()->Plan()->slabs.empty() && std::all_of(w.Stops()->Plan()->slabs.begin(), w.Stops()->Plan()->slabs.end(), [&](const auto &s) { return s.second.rig || s.second.year == w.Money()->Today().year - 1 || s.second.year == w.Money()->Today().year; }), "each platform knows the year in which it was built");
	Check(w.Stops()->all.at(b.to).company == 1 && w.Money()->companies.at(1).id == 1, "both towns are served");
	Check(static_cast<const Railway *>(w.Rail())->FactsOf(1, w.Money()->clock.day).vehicles == 1, "the company has a vehicle");

	/* Building while it drives. */
	r = w.Do(RailWork(RailTool::Signal, b.middle), Threads);
	Check(r.ok, "a signal " + r.message, double(r.cost) / 100);
	const uint32_t signal = r.id;
	const uint32_t edge = w.Rail()->Plan()->signals.at(signal).edge;
	Vec3 at = w.Net()->GetEdge(edge)->At(w.Rail()->Plan()->signals.at(signal).s);
	int tries = 0;
	for (; tries < 9000 && !w.Rail()->Holds(edge); tries++) Run(w, 1);
	r = w.Do({1, Remove{Mm(at.x), Mm(at.y)}}, Threads);
	Check(!r.ok && r.message.find("train") != std::string::npos, "the track below a train stays: " + r.message);
	/* A switch in the middle of the line, also while the train is there. */
	const Vec2 way = w.Net()->GetEdge(edge)->path.Direction(w.Rail()->Plan()->signals.at(signal).s);
	bool divided = false;
	for (double off : {60.0, 90.0, 130.0, -60.0, -90.0, -130.0, 170.0, -170.0}) for (int side : {-1, 1}) {
		if (divided) break;
		Hit h = w.Net()->Nearest(at.XY() + way * off, 5, Kind::Track);
		if (!h.edge) continue;
		const Vec2 p = w.Net()->GetEdge(h.edge)->path.At(h.s);
		r = w.Do(Line(Kind::Track, p, p + way * 160 + way.Left() * (side * 40.0)), Threads);
		divided = r.ok && !w.Net()->GetEdge(edge);
	}
	Check(divided && w.Rail()->Plan()->signals.contains(signal), "a switch divides the track, and the signal goes along " + r.message);
	if (divided) {
		const Signal &s = w.Rail()->Plan()->signals.at(signal);
		Check((w.Net()->GetEdge(s.edge)->At(s.s).XY() - at.XY()).Length() < 0.01, "at the same place");
		const Vec3 was = w.Rail()->HeadOf(w.Rail()->trains.at(id));
		r = w.Do({1, Undo{}}, Threads);
		std::string why;
		Check(r.ok && w.Net()->GetEdge(edge) && w.Rail()->Plan()->signals.at(signal).edge == edge && Healthy(w, why), "undo makes the track whole again " + r.message + why);
		Check((w.Rail()->HeadOf(w.Rail()->trains.at(id)).XY() - was.XY()).Length() < 0.01, "at once, and the train on it stays where it is");
	}
	const int64_t earned = t.earned + t.earned_before;
	Run(w, 6 * World::MONTH);
	Check(w.Rail()->trains.at(id).earned + w.Rail()->trains.at(id).earned_before != earned || w.Rail()->trains.at(id).earned > 0, "the train goes on: " + Status(w, id));

	/* Saving. */
	const auto map = w.Map();
	const auto bytes = Pack(*w.Freeze(), {}, 1, Threads);
	auto copy = Unpack(bytes, Threads, why, {}, map);
	Check(copy && copy->Digest() == w.Digest(), "a loaded game is the same " + why);
	w.Do({1, Settle{}}, Threads);
	if (copy) { Run(w, 4000); Run(*copy, 4000); Check(copy->Digest() == w.Digest(), "and its train drives on in the same way"); }

	/* Another company, and the end. */
	w.Do({2, EconomyCommand{StartCompany{}}, 2}, Threads);
	r = w.Do({2, TrainCommand{RunTrain{id, false}}, 2}, Threads);
	Check(!r.ok, "another company cannot stop it: " + r.message);
	r = w.Do({2, Remove{Mm(in.x), Mm(in.y)}, 2}, Threads);
	Check(!r.ok, "or take its depot: " + r.message);
	TestVehicles::End(w, 1);
	Run(w, 100);
	int tracks = 0;
	/* The companies of the computer may have railways of their own by now. */
	for (const EdgePtr &e : w.Net()->edges) tracks += e && e->kind == Kind::Track && e->owner == 1;
	size_t left = 0;
	for (auto &[n, x] : w.Rail()->trains) left += x.company == 1;
	for (auto &[n, x] : w.Rail()->Plan()->depots) left += x.company == 1;
	Check(left == 0 && tracks == 0 && Healthy(w, why), "a company that stops leaves no trains, depots and tracks " + why, tracks);
}

/** A scenario: connect two towns with a railway. */
static void TestGoal()
{
	World w = NewWorld(29, 8);
	auto towns = [&](uint32_t station) { std::set<uint32_t> out; for (auto &[id, t] : w.Cities()->list) if ((t.Centre() - Vec2{w.Stops()->all.at(station).x / 1000.0, w.Stops()->all.at(station).y / 1000.0}).Length() < t.Radius() + 300) out.insert(id); return out; };
	const Between b = Connect(w);
	Check(b.ok, "a railway " + b.why);
	if (!b.ok) return;
	const std::set<uint32_t> here = towns(b.from), there = towns(b.to);
	Check(!here.empty() && !there.empty(), "between two towns");
	if (here.empty() || there.empty()) return;
	Goal g;
	g.kind = GoalKind::Connect; g.amount = 10; g.cargo = Cargo::People; g.from = {Party::Type::Town, *here.begin()}; g.to = {Party::Type::Town, *there.begin()}; g.reward = 5000000; g.points = 10;
	const uint32_t goal = w.Do({1, StoryCommand{PutGoal{g}}}, Threads).id;
	Check(goal && w.Do({1, StoryCommand{BeginStory{1935, false, {}}}}, Threads).ok, "a scenario with the railway in it: " + w.Tale().TextOf(g, *w.Money(), w.Here().towns));
	const uint32_t id = Buy(w, b, 3);
	if (!id) return;
	int months = 0;
	for (; months < 24 && w.Tale().careers.at(1).end == Career::End::Playing; months++) Run(w, World::MONTH);
	const Progress p = *w.Tale().Of(1, goal);
	std::printf("  %lld there, %lld back\n", (long long)p.have, (long long)p.back);
	Check(w.Tale().careers.at(1).end == Career::End::Won && w.Tale().PointsOf(1) == 10, "won after months", months);
}

/** Closed track: the train that is in it leaves, none comes in, then it can be changed. */
static void TestShut()
{
	World w = NewWorld(29, 8);
	std::string why;
	const Between b = Connect(w);
	Check(b.ok, "a railway " + b.why);
	const uint32_t id = b.ok ? Buy(w, b, 1) : 0;
	if (!id) return;
	auto edge_at = [&](Vec2 p) { return w.Net()->Nearest(p, 8, Kind::Track); };
	const Hit h = edge_at(b.middle);
	const double length = w.Net()->GetEdge(h.edge)->Length();
	const Vec2 p = w.Net()->GetEdge(h.edge)->path.At(length * 0.4), q = w.Net()->GetEdge(h.edge)->path.At(length * 0.6);
	/* While the head is inside. */
	auto head_in = [&] { const RealTrain &t = w.Rail()->trains.at(id); if (t.state != TrainState::Driving) return false; const Hit at = edge_at(w.Rail()->HeadOf(t).XY()); return at.edge == h.edge && at.s > length * 0.45 && at.s < length * 0.55; };
	int tries = 0;
	for (; tries < 12000 && !head_in(); tries++) Run(w, 1);
	Check(tries < 12000, "the train is in the middle", tries);
	const uint64_t before = Undone(w);
	Result r = w.Do(RailWork(RailTool::Close, p, 1, q), Threads);
	Check(r.ok && w.Rail()->Plan()->shuts.size() == 1 && w.Rail()->Plan()->shuts.begin()->second.from < length * 0.41, "track is closed " + r.message);
	Check(!w.Do(RailWork(RailTool::Close, p, 1, q), Threads).ok, "not twice");
	r = w.Do({1, Undo{}}, Threads);
	Check(r.ok && w.Rail()->Plan()->shuts.empty() && Undone(w) == before, "undo opens it");
	w.Do(RailWork(RailTool::Close, p, 1, q), Threads);
	auto inside = [&] { for (const Stretch &s : w.Rail()->ClaimOf(w.Rail()->trains.at(id))) if (s.edge == h.edge && s.to > length * 0.4 + 1 && s.from < length * 0.6 - 1) return true; return false; };
	Check(inside(), "with the train in it");
	int left = 0;
	for (; left < 9000 && inside(); left++) Run(w, 1);
	Check(left < 9000, "it leaves", left);
	int back = 0;
	for (int i = 0; i < 20000; i++) { Run(w, 1); back += inside(); }
	Check(back == 0, "and does not come back: " + Status(w, id), back);
	auto copy = Unpack(Pack(*w.Freeze(), {}, 1, Threads), Threads, why, {}, w.Map());
	Check(copy && copy->Digest() == w.Digest() && copy->Rail()->Plan()->shuts.size() == 1, "saved with it " + why);

	/* A switch in the closed part: it stays closed on both sides. */
	const Vec2 m = w.Net()->GetEdge(h.edge)->path.At(length * 0.5), way = w.Net()->GetEdge(h.edge)->path.Direction(length * 0.5);
	bool divided = false;
	for (double off : {0.0, 20.0, -20.0, 40.0, -40.0}) for (int side : {-1, 1}) if (!divided) { const Hit x = edge_at(m + way * off); if (!x.edge) continue; const Vec2 from = w.Net()->GetEdge(x.edge)->path.At(x.s); divided = (r = w.Do(Line(Kind::Track, from, from + way * 160 + way.Left() * (side * 40.0)), Threads)).ok; }
	double sum = 0;
	for (auto &[n, x] : w.Rail()->Plan()->shuts) sum += x.to - x.from;
	Check(divided && w.Rail()->Plan()->shuts.size() == 2 && std::abs(sum - length * 0.2) < 1, "a switch in closed track " + r.message, sum);
	for (int i = 0; i < 4000; i++) { Run(w, 1); back += inside(); }
	Check(back == 0, "still nobody comes in");
	Check(FitsOn(*w.Rail()->Plan(), *w.Net()) && Healthy(w, why), "all is sound " + why);

	/* Open again with one click. */
	r = w.Do(RailWork(RailTool::Open, p), Threads);
	Check(r.ok || !divided, "one click opens it " + r.message);
	Check(w.Rail()->Plan()->shuts.empty(), "all of it", double(w.Rail()->Plan()->shuts.size()));
	const Vec2 half = b.middle;
	int through = 0;
	bool near = false;
	for (int i = 0; i < 20000 && through < 2; i++) { Run(w, 1); const RealTrain &t = w.Rail()->trains.at(id); const bool now = t.state == TrainState::Driving && (w.Rail()->HeadOf(t).XY() - half).Length() < 60; through += now && !near; near = now; }
	Check(through == 2, "and the train goes there and back again: " + Status(w, id), through);
}

/** A platform beside a track that was drawn in pieces, while trains use it. */
static void TestBeside()
{
	World w = NewWorld(29, 8);
	std::string why;
	const Between b = Connect(w);
	Check(b.ok, "a railway " + b.why);
	const uint32_t id = b.ok ? Buy(w, b, 2) : 0;
	if (!id) return;
	/* A branch that goes again leaves a joint in the track, and signals stand near it. */
	const Hit first = w.Net()->Nearest(b.middle, 8, Kind::Track);
	const double whole = w.Net()->GetEdge(first.edge)->Length();
	std::vector<Vec2> places;
	for (int i = 1; i < 12; i++) places.push_back(w.Net()->GetEdge(first.edge)->path.At(whole * i / 12));
	const Vec2 way = w.Net()->GetEdge(first.edge)->path.Direction(whole / 2);
	auto pieces = [&] { std::set<uint32_t> all; for (Vec2 p : places) all.insert(w.Net()->Nearest(p, 5, Kind::Track).edge); return all.size(); };
	for (size_t i = 0; i < places.size(); i += 2) for (int side : {-1, 1}) {
		const Vec2 p = places[i], q = p + way * 160 + way.Left() * (side * 40.0);
		if (!w.Do(Line(Kind::Track, p, q), Threads).ok) continue;
		for (int k = 0; k < 9000 && !w.Do({1, Remove{Mm(q.x), Mm(q.y)}}, Threads).ok; k++) Run(w, 1);
		break;
	}
	const size_t before = pieces();
	Check(before > 3, "a track in pieces", double(before));
	int signals = 0;
	for (size_t i = 1; i < places.size(); i += 3) signals += w.Do(RailWork(RailTool::Signal, places[i]), Threads).ok;
	Check(signals > 1, "with signals", signals);
	Run(w, 200);

	const Vec2 half = w.land.Reach();
	const Area area{-half.x, -half.y, half.x, half.y};
	int built = 0, joined = 0, below = 0, undone = 0, same = 0, moved = 0, saved = 0, held = 0;
	bool sound = true, still = true, price = true, stand = true;
	Random r{5};
	for (int i = 0; i < 160 && sound; i++) {
		Run(w, 40 + r.Below(200));
		const Vec2 mouse = places[r.Below(uint32_t(places.size()))];
		const double off = r.Below(2) ? 4 : -4, length = 60 + r.Below(120);
		const StationDraft d = StationAt(w.Here(), w.Stops()->Plan(), 1, mouse + way.Left() * off, length, way, {}, w.Around().get());
		const StationPlan plan = PlanStation(w.Here(), w.Stops()->Plan(), 1, d, area, w.Around().get());
		held += !plan.ok;
		if (!plan.ok) continue;
		stand &= d.along && plan.along && std::abs(plan.length - length) < 1.1;
		const Vec3 head = w.Rail()->HeadOf(w.Rail()->trains.at(id));
		std::map<uint32_t, Vec3> signs;
		for (auto &[n, s] : w.Rail()->Plan()->signals) signs[n] = w.Net()->GetEdge(s.edge)->At(s.s);
		const auto rails = w.Rail()->Plan();
		const uint64_t was = Undone(w);
		const bool on = std::any_of(plan.fresh.begin(), plan.fresh.end(), [&](uint32_t e) { return w.Rail()->Holds(e); }) || std::any_of(plan.joined.begin(), plan.joined.end(), [&](const auto &j) { return w.Rail()->Holds(j.first); });
		const Result out = w.Do({1, BuildStation{d}}, Threads);
		if (!out.ok) { sound = false; why = out.message; break; }
		built++; joined += !plan.joined.empty(); below += on; moved += plan.after != nullptr;
		price &= out.cost == plan.cost;
		const Vec3 now = w.Rail()->HeadOf(w.Rail()->trains.at(id));
		still &= (now.XY() - head.XY()).Length() < 0.01;
		for (auto &[n, s] : w.Rail()->Plan()->signals) still &= (w.Net()->GetEdge(s.edge)->At(s.s).XY() - signs.at(n).XY()).Length() < 0.01;
		sound &= Healthy(w, why) && FitsOn(*w.Rail()->Plan(), *w.Net());
		if (i % 16 == 0) {
			auto copy = Unpack(Pack(*w.Freeze(), {}, 1, Threads), Threads, why, {}, w.Map());
			Check(copy && copy->Digest() == w.Digest(), "saved with it " + why);
			if (copy) { Run(*copy, 300); Run(w, 300); saved += copy->Digest() == w.Digest(); }
		}
		/* Most of them go again, and then everything is as before. */
		if (i % 5 == 4) continue;
		const bool at_once = i % 16 != 0;
		Result back = w.Do({1, Undo{}}, Threads);
		if (at_once && back.ok && Undone(w) == was) same++;
		undone += back.ok;
		if (!back.ok) for (auto &[n, s] : std::map<uint32_t, Slab>(w.Stops()->Plan()->slabs)) {
			if (!w.Stops()->Plan()->slabs.contains(n) || s.station != out.id) continue;
			for (int k = 0; k < 4000 && !w.Do({1, Remove{Mm(s.At(s.Length() / 2).x), Mm(s.At(s.Length() / 2).y)}}, Threads).ok; k++) Run(w, 1);
		}
		sound &= Healthy(w, why);
	}
	std::printf("  %d built, %d with other heights or pieces, %d joined pieces, %d below a train, %d undone (%d at once and the same), %d refused; %s\n", built, moved, joined, below, undone, same, held, why.c_str());
	Check(built > 40 && joined > 2 && below > 5, "platforms beside the track", built);
	Check(stand, "of the length that was asked for");
	Check(sound, "tracks and land fit " + why);
	Check(still, "trains and signals stay where they are");
	Check(price, "the price is the one that was shown");
	Check(undone > 5 && same > 5, "undo brings everything back", same);
	Check(saved > 2, "saved games go on in the same way", saved);
	double far = 0;
	int stops = 0;
	Vec3 last = w.Rail()->HeadOf(w.Rail()->trains.at(id));
	bool stood = false;
	for (int i = 0; i < 1200; i++) {
		Run(w, 20);
		const RealTrain &t = w.Rail()->trains.at(id);
		const Vec3 now = w.Rail()->HeadOf(t);
		far += (now.XY() - last.XY()).Length(); last = now;
		stops += t.state == TrainState::AtStation && !stood; stood = t.state == TrainState::AtStation;
	}
	Check(far > 6000 && stops > 3, "the train still drives between its stations: " + Status(w, id), far);
}

static Clear Around(Vec2 middle, double half) { Clear c; c.ax = Mm(middle.x - half); c.ay = Mm(middle.y - half); c.bx = Mm(middle.x + half); c.by = Mm(middle.y + half); return c; }
static double TrackLength(const World &w) { double sum = 0; for (const EdgePtr &e : w.Net()->edges) if (e && e->kind == Kind::Track) sum += e->Length(); return sum; }

/** Clearing an area, bought land, signs and an even slope. */
static void TestArea()
{
	World w = NewWorld(29, 8);
	std::string why;
	const Between b = Connect(w);
	Check(b.ok, "a railway " + b.why);
	if (!b.ok) return;
	const uint32_t id = Buy(w, b, 2);
	w.Do({1, TrainCommand{RunTrain{id, false}}}, Threads); // It waits in its depot.
	Run(w, 20);
	uint64_t before = Undone(w);
	const double length = TrackLength(w);
	ClearPlan plan = PlanClear(*w.Net(), *w.Around(), Around(b.middle, 60));
	Result r = w.Do({1, Around(b.middle, 60)}, Threads);
	Check(r.ok && plan.ok && plan.pieces.size() == 1 && r.cost == plan.cost && Healthy(w, why), "a piece out of the middle of a line " + r.message + why, double(r.cost) / 100);
	const double gone = length - TrackLength(w);
	Check(gone > 100 && gone < 230, "only that piece goes", gone);
	r = w.Do({1, Undo{}}, Threads);
	Check(r.ok && Undone(w) == before, "and undo makes the line whole again " + r.message);
	r = w.Do({1, Redo{}}, Threads);
	Check(r.ok && std::abs(length - TrackLength(w) - gone) < 0.01, "redo as well " + r.message);
	w.Do({1, Undo{}}, Threads);

	/* The depot with the train stays, and so does its track. */
	r = w.Do({1, Around(b.shed, 40)}, Threads);
	Check(!r.message.empty() && w.Rail()->Plan()->depots.size() == 1 && w.Rail()->trains.contains(id) && FitsOn(*w.Rail()->Plan(), *w.Net()), "a depot with a train stays: " + r.message);
	/* The whole station and a part of the town. */
	const Station &s = w.Stops()->all.at(b.to);
	const Vec2 at{s.x / 1000.0, s.y / 1000.0};
	w.Service()->Judge(s.town, 1, 1000);
	before = Undone(w);
	const size_t houses = w.Homes()->Count();
	plan = PlanClear(*w.Net(), *w.Around(), Around(at, 280));
	std::printf("  %zu pieces, %zu platforms, %zu houses, %d stay: %s\n", plan.pieces.size(), plan.platforms.size(), plan.buildings.size(), plan.skipped, plan.why.c_str());
	r = w.Do({1, Around(at, 280)}, Threads);
	Check(r.ok && !w.Stops()->all.contains(b.to) && w.Homes()->Count() < houses && Healthy(w, why), "a station and houses go at once: " + r.message + why, double(r.cost) / 100);
	r = w.Do({1, Undo{}}, Threads);
	Check(r.ok && w.Stops()->all.contains(b.to) && w.Homes()->Count() == houses && Undone(w) == before, "one undo brings everything back " + r.message);

	/* Land. */
	Vec2 p{};
	r = {};
	for (double y = -3000; y < 3000 && !r.ok; y += 220) for (double x = -3000; x < 3000 && !r.ok; x += 220) {
		p = {x, y};
		if (w.land.Height(x, y) < 5 || w.Net()->Nearest(p, 200, Kind::Road).edge || w.Net()->Nearest(p, 200, Kind::Track).edge || w.Map()->Slope(x, y) > 0.03 || w.Map()->RiverDistance(x, y) < 200) continue;
		Result road = w.Do(Line(Kind::Road, p - Vec2{0, 90}, p + Vec2{0, 90}), Threads);
		if (!road.ok) continue;
		w.Do({1, Undo{}}, Threads);
		before = Undone(w);
		r = w.Do({1, BuyLand{Mm(x - 40), Mm(y - 40), Mm(x + 40), Mm(y + 40)}}, Threads);
	}
	Check(r.ok && w.Bought()->owner.size() >= 25 && w.Bought()->At(p) == 1, "land is bought " + r.message, double(r.cost) / 100);
	w.Do({2, EconomyCommand{StartCompany{}}, 2}, Threads);
	Command road = Line(Kind::Road, p - Vec2{0, 90}, p + Vec2{0, 90});
	road.player = road.company = 2;
	r = w.Do(road, Threads);
	Check(!r.ok, "no road of another company: " + r.message);
	std::get<Build>(road.what).draft.a_up = std::get<Build>(road.what).draft.b_up = 9000;
	r = w.Do(road, Threads);
	Check(r.ok, "but a bridge is possible " + r.message);
	w.Do({2, Undo{}, 2}, Threads);
	Check(!w.Do({2, Sculpt{Brush::Raise, Mm(p.x), Mm(p.y), 30000, 1000, 50000, 0, 0}, 2}, Threads).ok, "another company cannot dig there");
	r = w.Do({1, BuyLand{Mm(p.x - 5), Mm(p.y - 5), Mm(p.x + 5), Mm(p.y + 5), true}}, Threads);
	Check(r.ok && r.cost < 0 && w.Bought()->At(p) == 0, "a part is sold again " + r.message, double(r.cost) / 100);
	Check(w.Do({1, Undo{}}, Threads).ok && w.Do({1, Undo{}}, Threads).ok && w.Bought()->owner.empty() && Undone(w) == before, "undo of both");

	/* Tracks of two companies are only joined when the owner lets the other one in. */
	Command on;
	for (double turn = 0; turn < 3.1; turn += 0.4) {
		const Vec2 way = Vec2{Cos(turn), Sin(turn)} * 150;
		on = Line(Kind::Track, p, p + way);
		on.player = on.company = 2;
		if (!w.Do(on, Threads).ok) continue;
		w.Do({2, Undo{}, 2}, Threads);
		if (w.Do(Line(Kind::Track, p - way, p), Threads).ok) break;
	}
	r = w.Do(on, Threads);
	Check(!r.ok, "the second one may not join it: " + r.message);
	Check(w.Do({1, TrainCommand{LetIn{2, true}}}, Threads).ok && MakePlan(w.land, *w.Net(), *w.Houses(), std::get<Build>(on.what).draft, w.Around(2).get()).ok, "until it is let in");
	r = w.Do(on, Threads);
	int joined = 0;
	for (const NodePtr &n : w.Net()->nodes) if (n && n->edges.size() == 2 && w.Net()->GetEdge(n->edges[0])->owner + w.Net()->GetEdge(n->edges[1])->owner == 3) joined++;
	Check(r.ok && joined == 1 && Healthy(w, why), "then the tracks are joined " + r.message + why, joined);
	w.Do({2, Undo{}, 2}, Threads);
	/* A road of the second one goes over the track of the first one by itself, and a rival finds that way too. */
	Edge first; // The newest track.
	for (const EdgePtr &e : w.Net()->edges) if (e && e->owner == 1 && e->kind == Kind::Track) first = *e;
	Vec2 middle, over;
	Plan bridge;
	double above = 0;
	/* Where nothing else is in the way. */
	for (double part : {0.5, 0.3, 0.7}) for (double turn = -0.8; turn < 0.9 && !bridge.ok; turn += 0.2) for (double far : {260.0, 200.0, 150.0}) if (!bridge.ok) {
		const Vec2 out = first.path.Direction(first.Length() * part).Left();
		middle = first.At(first.Length() * part).XY(); over = (out * Cos(turn) + out.Left() * Sin(turn)) * far;
		bridge = MakePlan(w.land, *w.Net(), *w.Houses(), std::get<Build>(Line(Kind::Road, middle - over, middle + over).what).draft, w.Around(2).get());
		above = bridge.line.empty() ? 0 : bridge.line[bridge.line.size() / 2].z - first.At(first.Length() * part).z;
	}
	Check(bridge.ok && above > 5, "a road goes over the track of somebody else " + bridge.problem, above);
	RouteWish route_over;
	route_over.a = middle - over; route_over.b = middle + over;
	const Route route = FindRoute(w.land, *w.Net(), *w.Around(2), route_over);
	bool built = !route.drafts.empty();
	for (const Draft &d : route.drafts) built &= w.Do({2, Build{d}, 2}, Threads).ok;
	Check(built && Healthy(w, why), "and so does a way that a rival finds " + route.problem + why, double(route.drafts.size()));
	for (size_t i = 0; i < route.drafts.size(); i++) w.Do({2, Undo{}, 2}, Threads);
	w.Do({1, Undo{}}, Threads);
	Check(Undone(w) == before, "undo of both tracks");

	/* An even slope. */
	Sculpt slope{Brush::Slope, Mm(p.x), Mm(p.y), 60000, 3000, 50000, 0, 5};
	const double low = w.land.Height(p.x, p.y);
	slope.from_x = Mm(p.x - 25); slope.from_y = Mm(p.y); slope.level = Mm(low - 1); slope.to_x = Mm(p.x + 25); slope.to_y = Mm(p.y); slope.to_level = Mm(low + 1.5);
	for (int i = 0; i < 200; i++) w.Do({1, slope}, Threads);
	double off = 0;
	for (int d = -20; d <= 20; d += 5) off = std::max(off, std::abs(w.land.Height(p.x + d, p.y) - (low - 1 + 2.5 * (d + 25) / 50.0)));
	Check(off < 0.1, "the brush makes an even slope", off);
	w.Do({1, Undo{}}, Threads);
	Check(Undone(w) == before, "one stroke is one step for undo");

	/* Signs. */
	r = w.Do({1, PutSign{0, Mm(p.x), Mm(p.y), "  Harbour here  ", false, 3}}, Threads);
	Check(r.ok && w.Signs().at(r.id).text == "Harbour here" && w.Signs().at(r.id).colour == 3 && !w.Do({1, PutSign{0, Mm(p.x), Mm(p.y), "x", false, COLOURS + 1}}, Threads).ok, "a sign with a colour");
	const uint32_t sign = r.id;
	Check(!w.Do({2, PutSign{sign, 0, 0, "No"}, 2}, Threads).ok && !w.Do({1, PutSign{0, 0, 0, "two\nlines"}}, Threads).ok, "of others it stays as it is");
	w.Do({1, BuyLand{Mm(p.x - 40), Mm(p.y - 40), Mm(p.x + 40), Mm(p.y + 40)}}, Threads);
	auto copy = Unpack(Pack(*w.Freeze(), {}, 1, Threads), Threads, why, {}, w.Map());
	Check(copy && copy->Digest() == w.Digest() && copy->Signs().size() == 1 && copy->Signs().begin()->second.colour == 3 && copy->Bought()->At(p) == 1, "land and signs are saved " + why);
	Check(w.Do({1, PutSign{sign, 0, 0, ""}}, Threads).ok && w.Signs().empty(), "and the sign goes");
	/* Where lines cross at the same height, seen from both. */
	for (const Kind kind : {Kind::Road, Kind::Track}) {
		const Hit on = w.Net()->Nearest(b.middle, 50, Kind::Track);
		const Vec2 at = w.Net()->GetEdge(on.edge)->path.At(on.s), along = w.Net()->GetEdge(on.edge)->path.Direction(on.s), side = kind == Kind::Road ? along.Left() : along + along.Left() * 0.6;
		const size_t none = w.Net()->MeetsOf(on.edge).size();
		r = w.Do(Line(kind, at - side * 60, at + side * 60), Threads);
		const std::vector<Meet> meets = w.Net()->MeetsOf(on.edge);
		bool both = r.ok && none == 0 && meets.size() == 1 && std::abs(meets[0].s - on.s) < 0.1;
		if (both) {
			const std::vector<Meet> back = w.Net()->MeetsOf(meets[0].edge);
			const Edge &o = *w.Net()->GetEdge(meets[0].edge);
			both = back.size() == 1 && back[0].edge == on.edge && std::abs(back[0].s - meets[0].other) < 0.001 && (kind == Kind::Track || (o.crossings.size() == 1 && std::abs(o.crossings[0] - back[0].s) < 0.01));
		}
		Check(both, std::string(kind == Kind::Road ? "a road" : "a track") + " crosses the track, seen from both " + r.message, double(meets.size()));
		w.Do({1, Undo{}}, Threads);
	}
	size_t meets = 0;
	const double t0 = Now();
	for (size_t i = 1; i < w.Net()->edges.size(); i++) meets += w.Net()->MeetsOf(uint32_t(i)).size();
	Check(Now() - t0 < 200 && meets % 2 == 0, "found quickly for all lines", Now() - t0);
	/* A setting. */
	Check(w.Do({1, EconomyCommand{ChangeSetting{Setting::LevelCrossings, 0}}}, Threads).ok, "no more level crossings");
	const Vec2 way = (w.Net()->GetEdge(w.Net()->Nearest(b.middle, 50, Kind::Track).edge)->path.Direction(w.Net()->Nearest(b.middle, 50, Kind::Track).s)).Left();
	r = w.Do(Line(Kind::Road, b.middle - way * 60, b.middle + way * 60), Threads);
	std::printf("  a road across the track: %s\n", r.ok ? "with a bridge" : r.message.c_str());
	bool level = false;
	for (const EdgePtr &e : w.Net()->edges) level |= e && !e->crossings.empty();
	Check(!level, "so none is made");
}

/** Tracks touch only what is there. */
static bool Forgotten(const World &w)
{
	const Tracks &map = *w.Rail()->Map();
	for (uint32_t id = 1; id < w.Net()->edges.size(); id++) for (const Foul &f : map.FoulsOf(id)) if (!map.Get(f.other)) return false;
	return true;
}

/** Players who build, dig and take away while trains drive. */
static uint64_t Wilder(uint32_t seed, int times, const Parallel &parallel, bool check)
{
	World w = NewWorld(29, 8);
	const Between b = Connect(w);
	if (!b.ok) { Check(false, "a railway " + b.why); return 0; }
	std::vector<uint16_t> models{Model("Kestrel"), Model("Coach")};
	Order there, back;
	there.target = b.to; back.target = b.from;
	Random r{seed};
	std::string why;
	int signals = 0, shut = 0, depots = 0, bought = 0, undone = 0, points = 0;
	double longest = 0;
	const auto map = w.Map();
	for (int i = 0; i < times; i++) {
		w.Service()->Judge(1, 1, 100);
		/* Along the line and near its stations. */
		std::vector<Vec2> places{b.shed, b.middle, b.shed + (b.middle - b.shed) * 0.3};
		const Vec2 middle = places[r.Below(3)];
		Command c = Wild(w, r, middle, 300);
		const uint32_t what = r.Below(100);
		if (std::holds_alternative<PlaceTrain>(c.what)) c.what = Undo{};
		if (what < 45) {
			const double x = r.Below(600);
			const double y = r.Below(600);
			Vec2 p = middle + Vec2{x - 300, y - 300};
			RailDraft d;
			d.tool = RailTool(r.Below(4));
			if (d.tool == RailTool::Waypoint && points > 3) d.tool = points % 3 ? RailTool::Close : RailTool::Open;
			if (d.tool == RailTool::Remove && r.Below(3)) d.tool = r.Below(3) ? RailTool::Signal : RailTool::Junction;
			if (d.tool == RailTool::Depot) {
				/* At an open end. */
				double best = 500;
				Vec2 end = p;
				for (const NodePtr &n : w.Net()->nodes) if (n && n->edges.size() == 1 && w.Net()->GetEdge(n->edges[0])->kind == Kind::Track) if (double far = (n->p.XY() - p).Length(); far < best) { best = far; end = n->p.XY(); }
				p = end;
			} else if (Hit h = w.Net()->Nearest(p, 300, Kind::Track); h.edge) p = w.Net()->GetEdge(h.edge)->path.At(h.s);
			d.ax = Mm(p.x); d.ay = Mm(p.y);
			d.kind = SignalKind(r.Below(int(SignalKind::COUNT)));
			d.one_way = r.Below(4) == 0; d.both = r.Below(3) == 0;
			if (r.Below(4) == 0) { d.drag = true; d.bx = d.ax + int32_t(r.Below(400000)) - 200000; d.by = d.ay + int32_t(r.Below(400000)) - 200000; d.every = int32_t(80 + r.Below(200)); }
			c.what = BuildRails{d};
		} else if (std::vector<uint32_t> own; what < 55 && w.Rail()->trains.size() < 8) {
			/* Rivals have depots too. */
			for (auto &[id, d] : w.Rail()->Plan()->depots) if (d.company == 1) own.push_back(id);
			if (own.empty()) continue;
			if (Result bought_now = w.Do({1, TrainCommand{BuyTrain{own[r.Below(uint32_t(own.size()))], models, 0}}}, parallel); bought_now.ok) {
				bought++;
				w.Do({1, TrainCommand{SetOrders{bought_now.id, {there, back}}}}, parallel);
				c.what = TrainCommand{RunTrain{bought_now.id, true}};
			}
		} else if (what < 60 && !w.Rail()->trains.empty()) {
			auto t = w.Rail()->trains.begin();
			std::advance(t, r.Below(uint32_t(w.Rail()->trains.size())));
			const uint32_t how = r.Below(4);
			c.what = how == 0 ? TrainCommand{TurnTrain{t->first}} : how == 1 ? TrainCommand{PassRed{t->first}} : how == 2 ? TrainCommand{SendToDepot{t->first, false}} : TrainCommand{SellCars{t->first, 0, 0}};
		} else if (what < 70) c.what = Undo{};
		else if (what < 76) {
			const int32_t x = Mm(middle.x) + int32_t(r.Below(500000)) - 250000;
			const int32_t y = Mm(middle.y) + int32_t(r.Below(500000)) - 250000;
			const int32_t far = int32_t(20000 + r.Below(150000));
			Clear area{x, y, x + far, y + far};
			area.stations = r.Below(4) == 0; area.trees = r.Below(3) == 0;
			if (r.Below(3)) c.what = area; else c.what = BuyLand{x, y, x + far, y + far, r.Below(3) == 0};
		}
		const Result done = w.Do(c, parallel);
		if (done.ok) {
			if (auto *x = std::get_if<BuildRails>(&c.what)) { signals += x->draft.tool == RailTool::Signal; shut += x->draft.tool == RailTool::Close; depots += x->draft.tool == RailTool::Depot; points += x->draft.tool == RailTool::Waypoint || x->draft.tool >= RailTool::Close; }
			undone += std::holds_alternative<Undo>(c.what);
		}
		for (int k = 0; k < 150; k++) { double t = Now(); w.Step(&parallel); longest = std::max(longest, Now() - t); }
		w.changed.clear();
		if (!check) continue;
		bool sound = FitsOn(*w.Rail()->Plan(), *w.Net()) && w.Rail()->Map()->net == w.Net();
		if (!sound) why = "a signal or depot without its track";
		if (sound && !Forgotten(w)) { sound = false; why = "a track touches one that is gone"; }
		if (sound && i % 4 == 0) sound = Healthy(w, why);
		if (sound && i % 25 == 0) { auto copy = Unpack(Pack(*w.Freeze(), {}, 1, Threads), Threads, why, {}, map); sound = copy && copy->Digest() == w.Digest(); if (copy && !sound) why = "another game after loading"; }
		if (!sound) { Check(false, "wild building with trains, step " + std::to_string(i) + ": " + why); return 0; }
	}
	if (check) {
		std::printf("  %d signals, %d closed, %d of them and waypoints, %d depots, %d trains, %d undone; longest step %.1f ms\n", signals, shut, points, depots, bought, undone, longest);
		Check(signals + points > 20 && bought > 0 && undone > 5, "wild building with trains leaves everything sound", signals);
	}
	return w.Digest();
}

static void TestSame()
{
	constexpr uint64_t EXPECTED = 0x0449c44ff90b6e72;
	uint64_t digest[2];
	std::thread other([&] { digest[1] = Wilder(5, 150, Serial, false); });
	digest[0] = Wilder(5, 150, Threads, false);
	other.join();
	Check(digest[0] == digest[1], "one and eight threads give the same game with trains");
	std::printf("digest: 0x%016llx\n", static_cast<unsigned long long>(digest[0]));
	Check(digest[0] == EXPECTED, "a game with trains is the same as on the other computers");
}

/** One side of a station with eight platforms: every track runs into the one beside it, switch after switch, and two crossovers join the two sides. */
static void TestThroat()
{
	MapChoices c;
	c.seed = 3; c.width = c.depth = 8; c.empty = true;
	NewGame g;
	g.map = MapPlan::Make(c, Threads);
	g.settings[Setting::Unlimited] = 1;
	World w(g, Threads);
	StationDraft d;
	d.kind = StopKind::Rail; d.ax = Mm(-130); d.bx = Mm(130); d.ay = d.by = 0; d.tracks = 8; d.join = JOIN_NONE;
	const Result station = w.Do({1, BuildStation{d}}, Threads);
	std::vector<Vec2> ends;
	for (auto &[id, b] : w.Stops()->Plan()->berths) { const Edge &e = *w.Net()->GetEdge(b.edge); const Vec2 p = e.path.At(b.from), q = e.path.At(b.to); ends.push_back(p.x > q.x ? p : q); }
	std::sort(ends.begin(), ends.end(), [](Vec2 p, Vec2 q) { return p.y < q.y; });
	Check(station.ok && ends.size() == 8, "a station with eight platforms " + station.message, double(ends.size()));
	if (ends.size() != 8) return;
	int refused = 0;
	std::string first;
	auto track = [&](Vec2 a, Vec2 b) {
		Draft t;
		t.kind = Kind::Track; t.ax = Mm(a.x); t.ay = Mm(a.y); t.bx = Mm(b.x); t.by = Mm(b.y);
		const Result r = w.Do({1, Build{t}}, Threads);
		if (!r.ok && refused++ == 0) first = r.message;
	};
	/* The main line leaves from the two in the middle. */
	const double up = ends[3].y, down = ends[4].y;
	for (Vec2 end : {ends[3], ends[4]}) track(end, {130 + 700, end.y});
	double far = 70;
	for (int k = 1; k < 4; k++) {
		far += k == 1 ? 90 : k == 2 ? 70 : 100;
		track(ends[size_t(3 - k)], {130 + far, up});
		track(ends[size_t(4 + k)], {130 + far, down});
	}
	track({130 + far + 40, up}, {130 + far + 140, down});
	track({130 + far + 160, down}, {130 + far + 260, up});
	Check(refused == 0, "all tracks before a station with eight platforms can be built " + first, refused);
	std::string why;
	Check(Healthy(w, why), "and the world is healthy " + why);
}

/** A bus yard in a world: its ground, its price, and taking it away again. */
static void TestBays()
{
	World w = NewWorld(31, 8);
	std::string why, first;
	const Vec2 way{0, 1};
	Vec2 p{};
	Result r;
	int roads = 0, built = 0;
	double worst = 0, edge = 0;
	for (double y = -3000; y < 3000 && built < 12; y += 260) for (double x = -3000; x < 3000 && built < 12; x += 260) {
		p = {x, y};
		if (w.land.Height(x, y) < 5 || w.Net()->Nearest(p, 200, Kind::Road).edge || w.Map()->Slope(x, y) > 0.03) continue;
		if (!w.Do(Line(Kind::Road, p - way * 90, p + way * 90), Threads).ok) continue;
		roads++;
		StationDraft d;
		d.kind = built % 2 ? StopKind::Truck : StopKind::Bus; d.bays = uint8_t(built % 4 == 3 ? 1 : 2 + built % 7); d.join = JOIN_NONE;
		d.ax = Mm(x + (built % 3 ? 10 : -10)); d.ay = Mm(y);
		const uint64_t before = Undone(w);
		StationPlan plan = PlanStation(w.Here(), w.Stops()->Plan(), 1, d, {-1e5, -1e5, 1e5, 1e5}, w.Around().get());
		r = w.Do({1, BuildStation{d}}, Threads);
		if (!r.ok) { if (first.empty()) first = r.message; continue; }
		built++;
		const Slab yard = w.Stops()->Plan()->slabs.rbegin()->second;
		for (double u = 1; u < yard.Length(); u += 6) for (double v = -yard.width / 2 + 1; v < yard.width / 2; v += 6) { const Vec2 q = yard.At(u).XY() + yard.Direction(u).Left() * v; double &most = std::abs(q.x - x) < 12 ? edge : worst; most = std::max(most, std::abs(w.land.Height(q.x, q.y) - yard.z)); }
		if (r.cost != plan.cost || yard.bays != d.bays || !Healthy(w, why)) { Check(false, "price and health " + why, double(r.cost - plan.cost)); return; }
		if (built > 1) continue;
		std::printf("  a yard with %d bays costs %s, and is %.0f m long\n", d.bays, MoneyText(r.cost).c_str(), plan.length);
		/* A house, a road or another yard has no place here. */
		Check(!w.Do({1, BuildStation{d}}, Threads).ok, "not two at one place");
		const Vec2 inside = yard.At(yard.Length() / 2).XY();
		const Vec2 across = (inside - p).Unit();
		Check(!w.Do(Line(Kind::Road, inside + across * 60, inside + across * 5), Threads).ok, "no road through it");
		r = w.Do({1, Undo{}}, Threads);
		Check(r.ok && Undone(w) == before, "undo " + r.message);
		r = w.Do({1, Redo{}}, Threads);
		Check(r.ok && w.Stops()->Plan()->slabs.size() == 1 && Healthy(w, why), "redo " + r.message + why);
		r = w.Do({1, Remove{Mm(inside.x), Mm(inside.y)}}, Threads);
		Check(r.ok && w.Stops()->Plan()->berths.empty() && w.Stops()->all.empty() && Healthy(w, why), "removed as a whole " + r.message + why);
		r = w.Do({1, Undo{}}, Threads);
		Check(r.ok && int(w.Stops()->Plan()->berths.size()) == d.bays, "and back " + r.message);
		r = w.Do({1, Around(inside, 15)}, Threads);
		Check(r.ok && w.Stops()->Plan()->berths.empty() && Healthy(w, why), "cleared with its area " + r.message + why);
		r = w.Do({1, Undo{}}, Threads);
		Check(r.ok && int(w.Stops()->Plan()->berths.size()) == d.bays && Healthy(w, why), "and back again " + r.message + why);
		/* A building over its bays. */
		StationDraft hall;
		hall.kind = d.kind; hall.cover = true; hall.ax = Mm(inside.x); hall.ay = Mm(inside.y);
		const uint64_t open = Undone(w);
		r = w.Do({1, BuildStation{hall}}, Threads);
		Check(r.ok && w.Stops()->Plan()->slabs.rbegin()->second.cover == 1 && Healthy(w, why), "a building over the bays " + r.message + why, double(r.cost) / 100);
		Check(!w.Do({1, BuildStation{hall}}, Threads).ok, "but only one");
		r = w.Do({1, Undo{}}, Threads);
		Check(r.ok && Undone(w) == open && w.Stops()->Plan()->slabs.rbegin()->second.cover == 0, "undo takes it away " + r.message);
	}
	Check(built >= 8, "yards beside many roads" + (first.empty() ? "" : ", or else: " + first), double(built) / std::max(1, roads));
	Check(worst < 0.35, "on level ground", worst);
	Check(edge < 0.9, "that meets a road which climbs a little", edge);
	Run(w, 60);
	Check(Healthy(w, why), "and the world goes on " + why);
	/* For trams: it needs rails in its road, and they must stay there. */
	first.clear(); built = 0;
	for (double y = -3000; y < 3000 && !built; y += 260) for (double x = -2900; x < 3000 && !built; x += 210) {
		p = {x, y};
		if (w.land.Height(x, y) < 5 || w.Net()->Nearest(p, 200, Kind::Road).edge || w.Map()->Slope(x, y) > 0.02) continue;
		if (!w.Do(Line(Kind::Road, p - way * 90, p + way * 90), Threads).ok) continue;
		StationDraft d;
		d.kind = StopKind::Bus; d.bays = 3; d.join = JOIN_NONE; d.rails = true; d.ax = Mm(x + 10); d.ay = Mm(y);
		r = w.Do({1, BuildStation{d}}, Threads);
		if (r.ok || r.message != "A yard for trams needs a road with rails.") { Check(false, "no yard for trams without rails: " + r.message); return; }
		auto rails = [&](int value) { return w.Do({1, ChangeRoad{Mm(x), Mm(y), Mm(x), Mm(y), ChangeRoad::What::Tram, int8_t(value)}}, Threads); };
		if (r = rails(1); !r.ok) { if (first.empty()) first = r.message; continue; }
		const uint64_t before = Undone(w);
		r = w.Do({1, BuildStation{d}}, Threads);
		if (!r.ok) { if (first.empty()) first = r.message; continue; }
		built++;
		const Slab yard = w.Stops()->Plan()->slabs.rbegin()->second;
		std::printf("  a yard for trams with %d bays costs %s, is %.0f m long and %.0f m deep\n", d.bays, MoneyText(r.cost).c_str(), yard.Length() + 6, yard.width);
		Check(yard.rails && Healthy(w, why), "a yard for trams " + why);
		r = rails(0);
		Check(!r.ok, "its rails stay: " + r.message);
		r = w.Do({1, Undo{}}, Threads);
		Check(r.ok && Undone(w) == before, "undo " + r.message);
	}
	Check(built == 1, "trams get a yard too" + (first.empty() ? "" : ", or else: " + first));
	/* One bay beside the lane, and roads where everybody goes one way. */
	first.clear(); built = 0;
	for (double y = -2950; y < 3000 && !built; y += 230) for (double x = -2850; x < 3000 && !built; x += 190) {
		p = {x, y};
		if (w.land.Height(x, y) < 5 || w.Net()->Nearest(p, 200, Kind::Road).edge || w.Map()->Slope(x, y) > 0.02) continue;
		if (!w.Do(Line(Kind::Road, p - way * 90, p + way * 90), Threads).ok) continue;
		StationDraft d;
		d.kind = StopKind::Bus; d.bays = 1; d.join = JOIN_NONE; d.ax = Mm(x + 8); d.ay = Mm(y - 40);
		const uint64_t before = Undone(w);
		r = w.Do({1, BuildStation{d}}, Threads);
		if (!r.ok) { if (first.empty()) first = r.message; continue; }
		built++;
		const uint64_t with = Undone(w);
		const Slab bay = w.Stops()->Plan()->slabs.rbegin()->second;
		std::printf("  a bay beside the lane costs %s and is %.0f m long\n", MoneyText(r.cost).c_str(), bay.Length() + 6);
		Check(w.Stops()->Plan()->berths.rbegin()->second.Lay() && Healthy(w, why), "a bay beside the lane " + why);
		auto copy = Unpack(Pack(*w.Freeze(), {}, 1, Threads), Threads, why, {}, w.Map());
		Check(copy && copy->Digest() == w.Digest(), "saved " + why);
		r = w.Do({1, Undo{}}, Threads);
		Check(r.ok && Undone(w) == before, "undo " + r.message);
		r = w.Do({1, Redo{}}, Threads);
		Check(r.ok && Undone(w) == with && Healthy(w, why), "redo " + r.message);
		StationDraft roof = d;
		roof.bays = 0; roof.cover = true;
		Check(!w.Do({1, BuildStation{roof}}, Threads).ok, "no building over a single bay");
		/* A depot on the other side. Then no direction serves both. */
		RoadDraft shed;
		shed.x = Mm(x - 8); shed.y = Mm(y + 40);
		r = w.Do({1, BuildRoads{shed}}, Threads);
		Check(r.ok, "a depot on the other side " + r.message);
		auto flow = [&](int value) { return w.Do({1, ChangeRoad{Mm(x), Mm(y - 60), Mm(x), Mm(y + 60), ChangeRoad::What::Flow, int8_t(value)}}, Threads); };
		const Result one = flow(1), other = flow(-1);
		Check(!one.ok && !other.ok && one.message != other.message, "a road doesn't get a direction in which one of them is lost: " + one.message + " / " + other.message);
		r = w.Do({1, Undo{}}, Threads);
		const Result again = flow(1), back = flow(-1);
		Check(r.ok && again.ok != back.ok, "with only the bay one direction is possible");
		Check(!w.Do({1, BuildRoads{shed}}, Threads).ok, "and then no depot on the side that nobody reaches");
		StationDraft stop;
		stop.kind = StopKind::Bus; stop.join = JOIN_NONE; stop.ax = Mm(x); stop.ay = Mm(y + 45);
		const size_t had = w.Stops()->Plan()->berths.size();
		r = w.Do({1, BuildStation{stop}}, Threads);
		Check(r.ok && w.Stops()->Plan()->berths.size() == had + 1 && Healthy(w, why), "a stop in the street has only one side there " + r.message + why);
	}
	Check(built == 1, "a bay beside the lane fits somewhere" + (first.empty() ? "" : ", or else: " + first));
}

/** What one hears, and that a game with all its light, weather and sound goes on as one without. */
static void TestSound()
{
	World w = NewWorld(29, 8), quiet = NewWorld(29, 8);
	const Between b = Connect(w);
	Connect(quiet);
	if (!b.ok) { Check(false, "a railway " + b.why); return; }
	const uint32_t id = Buy(w, b, 4);
	Buy(quiet, b, 4);
	Check(w.Digest() == quiet.Digest(), "two equal games");
	Ears ears;
	std::array<int, SOUNDS> once{}, on{};
	int most = 0, bridge = 0, jumps = 0;
	double slowest = 0, sum = 0, smoke = 0;
	int asked = 0;
	uint64_t key = 0;
	int64_t money = 0;
	for (int i = 0; i < 15500; i++) {
		w.Step(&PARALLEL); w.changed.clear(); quiet.Step(&PARALLEL); quiet.changed.clear();
		const RealTrain &t = w.Rail()->trains.at(id);
		const Vec3 head = w.Rail()->HeadOf(t);
		Listener l;
		l.ear = {head.x + 30, head.y + 20, head.z + 25}; l.company = 1;
		if (i % 5 == 0) for (const Noted &h : ears.Listen(w, l)) { once[int(h.sound)]++; money += h.money; }
		if (i % 7) continue;
		const double begin = Now();
		const std::vector<Voice> all = VoicesNear(w, l);
		const double took = Now() - begin;
		slowest = std::max(slowest, took); sum += took; asked++;
		most = std::max(most, int(all.size()));
		std::array<int, SOUNDS> now{};
		for (const Voice &v : all) { on[int(v.sound)]++; now[int(v.sound)]++; bridge += v.on == Bed::Bridge; if (v.loud <= 0 || v.loud > 1 || v.effort < 0 || v.effort > 1 || v.speed < 0 || v.speed > 1) jumps = 1000; if (v.sound == Sound::Steam) { if (key && key != v.key) jumps++; key = v.key; } }
		for (int n : now) if (n > tune::SAME_SOUND) jumps = 1000;
		smoke = std::max(smoke, SmokeOf(*w.Rail(), t).steam);
	}
	for (int s = 0; s < SOUNDS; s++) if (on[s] || once[s]) std::printf("  %s: %d %d\n", SpecOf(Sound(s)).name, on[s], once[s]);
	Check(on[int(Sound::Steam)] > 500 && on[int(Sound::Wheels)] > 200 && smoke > 0.8, "beside a train one hears its engine and its wheels", smoke);
	Check(once[int(Sound::Whistle)] > 0 && once[int(Sound::Till)] > 0 && money > 0, "it whistles when it leaves, and the till rings for the income", double(money / 100));
	Check(once[int(Sound::Applause)] > 0, "applause for the first arrival", once[int(Sound::Applause)]);
	Check(jumps == 0 && most <= 24, "one source keeps its number, and there are never too many", most);
	Check(sum / asked < 1, "milliseconds to ask what goes on", sum / asked);
	Check(w.Digest() == quiet.Digest() && w.Money()->companies.at(1).cash == quiet.Money()->companies.at(1).cash, "the money and everything else is the same as without it");

	/* A cart in a town: hooves, as many beats as its animal makes steps. */
	int carts = 0, heard = 0, wrong = 0;
	for (auto &[car, c] : w.Roads()->cars) {
		Vec3 p;
		if (!c.Cart() || c.speed < 2.5 || !w.Roads()->Point(c, 0, p)) continue;
		carts++;
		Listener beside; beside.ear = {p.x + 5, p.y, p.z + 5};
		for (const Voice &v : VoicesNear(w, beside)) if (v.sound == Sound::Hooves && v.p.x == p.x && v.p.y == p.y) { heard++; wrong += FileOf(v.sound, v.timbre) != "hooves" || std::abs(RateOf(v) * 3.2 - c.speed / 1.2) > 0.8; } // Not slower than 0.85, or it sounds wrong.
	}
	Check(carts > 0 && heard == carts && !wrong, "before a cart one hears the hooves of a trot " + std::to_string(heard) + " " + std::to_string(wrong), carts);

	/* From high above only the background. */
	const Vec3 head = w.Rail()->HeadOf(w.Rail()->trains.at(id));
	Listener high; high.ear = {head.x, head.y, 2600};
	const Backdrop far = BackdropAt(w, high);
	Check(VoicesNear(w, high).empty() && far.high == 1 && far.town > 0, "from high above it is one soft background", far.town);
	for (int i = 0; i < 2000 && w.Rail()->trains.at(id).speed < 5; i++) { w.Step(&PARALLEL); w.changed.clear(); }
	std::set<int> kinds;
	bool good = true;
	for (uint32_t k = 0; k < 40; k++) { const View v = NextView(w, 5, k); kinds.insert(int(v.what)); good &= v.seconds > 10 && v.distance > 40 && w.Map()->Inside(v.p.x, v.p.y); }
	Check(good && kinds.contains(int(View::What::Train)) && kinds.contains(int(View::What::Town)) && kinds.contains(int(View::What::Valley)), "the camera that travels finds trains, towns and valleys", double(kinds.size()));
}

/** An add-on brings a narrow gauge with its own trains, a monorail, and a bridge. */
static void TestKinds()
{
	const std::string text = "addon small\nname A\nmaker B\nlicense CC0\ntrack narrow\n\tlike plain\n\tname Narrow gauge\n\tfrom 1890\n\tprice -50\n\tkeep 70\n\tspeed 40\n\town-trains yes\n"
		"track heavy\n\tlike electric\n\tname Heavy track\n\tfrom 1900\n\tprice 700\nchange track monorail\n\tfrom 1910\ntrain mouse\n\tlike kestrel\n\tname Mouse\n\ttrack narrow\ntrain cart\n\tlike coach\n\tname Cart\n\ttrack narrow\n"
		"train beam\n\tlike kestrel\n\ttrack monorail\nbridge rope\n\tlike hanging-bridge\n\tname Rope bridge\n\tfrom 1900\n\tspeed 50\n";
	std::vector<AddOnProblem> wrong;
	Check(UseAddOns({{text, {}}}, wrong), "an add-on with tracks and a bridge");
	if (!wrong.empty()) { std::printf("  %d %s\n", wrong[0].line, wrong[0].text.c_str()); return; }
	const Rail narrow = Rail(Goods().Find(Good::Track, "small:narrow")), heavy = Rail(Goods().Find(Good::Track, "small:heavy"));
	const BridgeKind rope = BridgeKind(Goods().Find(Good::Bridge, "small:rope"));
	Check(Known(narrow) && Known(rope) && !Known(Rail::COUNT) && LikeOf(rope) == BridgeKind::Hanging && LikeOf(heavy) == Rail::Electric, "they have numbers and pictures");
	Check(Carries(heavy, Rail::Plain) && Carries(heavy, Rail::Electric) && !Carries(narrow, Rail::Plain) && !Carries(Rail::Plain, narrow) && !Carries(Rail::Monorail, Rail::Plain) && !Carries(Rail::Electric, heavy), "each carries the right trains");
	const uint16_t mouse = uint16_t(Goods().Find(Good::Train, "small:mouse")), cart = uint16_t(Goods().Find(Good::Train, "small:cart")), beam = uint16_t(Goods().Find(Good::Train, "small:beam"));
	World w = NewWorld(29, 8);
	std::string why;
	const Between b = Connect(w);
	Check(b.ok, "two towns get a railway " + b.why);
	if (!b.ok) return;
	auto buy = [&](std::vector<uint16_t> models) { return w.Do({1, TrainCommand{BuyTrain{b.depot, models, 0}}}, Threads); };
	Result r = buy({mouse});
	Check(!r.ok, "not on plain track: " + r.message);
	const ChangeRail all{-8000000, -8000000, 8000000, 8000000, narrow};
	r = w.Do({1, all}, Threads);
	Check(r.ok && r.cost > 0 && Healthy(w, why), "the whole line becomes narrow " + r.message + why, double(r.cost) / 100);
	r = buy({Model("Kestrel")});
	Check(!r.ok, "not on narrow track: " + r.message);
	r = buy({beam});
	Check(!r.ok, "and no monorail: " + r.message);
	r = buy({mouse, cart, cart});
	Check(r.ok, "its own train " + r.message);
	if (!r.ok) return;
	const uint32_t id = r.id;
	ChangeRail wide = all;
	wide.rail = Rail::Plain;
	r = w.Do({1, wide}, Threads);
	Check(!r.ok && w.Net()->GetEdge(w.Net()->Nearest(b.middle, 9, Kind::Track).edge)->rail == narrow, "no train is shut in: " + r.message);
	Order there, back;
	there.target = b.to; back.target = b.from;
	w.Do({1, TrainCommand{SetOrders{id, {there, back}}}}, Threads);
	Check(w.Do({1, TrainCommand{RunTrain{id, true}}}, Threads).ok, "leaves");
	double fastest = 0;
	bool busy = false;
	for (int i = 0; i < 5000; i++) {
		Run(w, 1);
		fastest = std::max(fastest, w.Rail()->trains.at(id).speed);
		if (i == 2500) { ChangeRail plain = all; plain.rail = Rail::Plain; const Result no = w.Do({1, plain}, Threads); std::printf("  %s\n", no.message.c_str()); busy = no.message.find("rain") != std::string::npos; if (no.ok) w.Do({1, Undo{}}, Threads); }
	}
	Check(busy, "nobody takes the track away under the train");
	Check(fastest * 3.6 > 30 && fastest * 3.6 < 41, "never faster than the track allows", fastest * 3.6);
	auto copy = Unpack(Pack(*w.Freeze(), {}, 1, Threads), Threads, why, {}, w.Map());
	Check(copy && copy->Digest() == w.Digest(), "a loaded game is the same " + why);
	w.Do({1, Settle{}}, Threads);
	if (copy) { Run(w, 2000); Run(*copy, 2000); Check(copy->Digest() == w.Digest(), "and goes on in the same way"); }
	auto load = [&] { int n = 0; for (const auto &h : w.Rail()->trains.at(id).holds) for (const auto &p : h.load.packets) n += p.amount; return n; };
	for (int i = 0; i < 12 * World::MONTH && !load(); i++) Run(w, 1);
	Check(load() > 0, "and people travel with it: " + Status(w, id), load());
	Check(BestBridge(2020, 100, 10) != BestBridge(2020, 100, 10, 100, Rail::Maglev) && SpecOf(BestBridge(2020, 100, 10, 100, Rail::Maglev)).speed == 500, "a maglev line gets a fast bridge");
	Check(std::abs(TrackSpeed(narrow, 0) * 3.6 - 40) < 1e-6 && TrackSpeed(Rail::Plain, 0) == NO_LIMIT && TrackSpeed(Rail::Plain, 1 / 90.0) < TrackSpeed(Rail::Maglev, 1 / 90.0), "and each track its own speed");
	Check(BestBridge(1905, 1800, 30) == rope && Unfit(rope, 1899, 100, 10) != "", "the usual kind finds a new bridge when nothing else is long enough");
}

/** What a train says when it finds no way: each time the real cause, and its place. */
static void TestLost()
{
	World w = NewWorld(29, 8);
	const Between b = Connect(w);
	Check(b.ok, "two towns get a railway " + b.why);
	if (!b.ok) return;
	const uint32_t id = Buy(w, b, 2);
	if (!id) return;
	auto why = [&] { return WhyLost(w, w.Rail()->trains.at(id)); };
	Check(why().text.empty(), "nothing is wrong " + why().text);
	const Hit h = w.Net()->Nearest(b.middle, 200, Kind::Track);
	const Edge &e = *w.Net()->GetEdge(h.edge);
	const Vec2 p = e.path.At(e.Length() * 0.4), q = e.path.At(e.Length() * 0.5), way = e.path.Direction(e.Length() * 0.4);
	/* A signal for one direction: one of the two journeys has no way. */
	bool to_there = false;
	for (int side : {1, -1}) {
		RailDraft d;
		d.kind = SignalKind::Path; d.one_way = true;
		d.ax = Mm(p.x + way.Left().x * 3 * side); d.ay = Mm(p.y + way.Left().y * 3 * side);
		const Result r = w.Do({1, BuildRails{d}}, Threads);
		Check(r.ok, "a one-way signal " + r.message);
		const LostWhy now = why();
		w.Do({1, Undo{}}, Threads);
		if (now.text.empty()) continue;
		to_there = true;
		Check(now.at && (now.place - p).Length() < 15 && now.text.find("signal") != std::string::npos, now.text, (now.place - p).Length());
	}
	Check(to_there, "one of the two is in the way");
	w.Do(RailWork(RailTool::Close, p, 1, q), Threads);
	const LostWhy shut = why();
	Check(shut.text.find("closed") != std::string::npos && shut.at, shut.text);
	w.Do({1, Undo{}}, Threads);
	/* A piece of the line is gone. */
	Remove gone{Mm(p.x), Mm(p.y)};
	const Result r = w.Do({1, gone}, Threads);
	Check(r.ok, "the track in between goes " + r.message);
	Check(why().at && why().text.find("track") != std::string::npos, why().text);
	/* A stop that has no platform for trains any more. */
	Order nowhere;
	nowhere.target = 9999;
	w.Do({1, TrainCommand{SetOrders{id, {nowhere}}}}, Threads);
	Check(!why().text.empty() && !why().at, why().text);
}

/** What a click means close to other things: a track that goes straight on, a signal over a platform, a switch right beside a signal. */
static void TestHandy()
{
	MapChoices c;
	c.width = c.depth = 4; c.empty = true;
	NewGame g;
	g.map = MapPlan::Make(c, Threads);
	for (Setting s : {Setting::Disasters, Setting::Breakdowns, Setting::Rivals, Setting::Industries}) g.settings[s] = 0;
	g.settings[Setting::Unlimited] = 1;
	World w(g, Threads);
	auto ends_at = [&](Vec2 p) { for (const NodePtr &n : w.Net()->nodes) if (n && (n->p.XY() - p).Length() < 0.3) return n->edges.size(); return size_t(0); };

	/* A second track beside the first one, drawn in two pieces by hand. */
	Check(w.Do(Line(Kind::Track, {0, 300}, {500, 300}), Threads).ok, "a track");
	Draft d = std::get<Build>(Line(Kind::Track, {100, 304.6}, {300, 304.6}).what).draft;
	d.beside = Draft::Beside::Parallel; d.apart = 4600;
	Result r = w.Do({1, Build{d}}, Threads);
	Check(r.ok && ends_at({300, 304.6}) == 1, "a second one beside it " + r.message);
	r = w.Do(Line(Kind::Track, {300, 304.6}, {400, 304.8}), Threads);
	Check(r.ok && ends_at({400, 304.6}) == 1, "goes straight on and stays beside it " + r.message);
	r = w.Do(Line(Kind::Track, {400, 304.6}, {470, 300.5}), Threads);
	Check(r.ok && ends_at({470, 300}) == 3, "a click on the first track joins it " + r.message);

	/* Two tracks with an island platform between them: the second track of the line goes to its far side. */
	{
		StationDraft i;
		i.ax = Mm(300); i.bx = Mm(500); i.ay = i.by = Mm(-400); i.tracks = 2; i.join = JOIN_NONE;
		r = w.Do({1, BuildStation{i}}, Threads);
		std::vector<Vec2> ends;
		for (const NodePtr &n : w.Net()->nodes) if (n && n->edges.size() == 1 && n->p.y < -350 && n->p.x < 400) ends.push_back(n->p.XY());
		Check(r.ok && ends.size() == 2, "a station with two tracks " + r.message, double(ends.size()));
		std::sort(ends.begin(), ends.end(), [](Vec2 a, Vec2 b) { return a.y < b.y; });
		const double wide = ends[1].y - ends[0].y;
		Check(w.Do(Line(Kind::Track, {-300, ends[0].y}, ends[0]), Threads).ok, "one line");
		d.ax = Mm(-300); d.bx = Mm(300); d.ay = d.by = Mm(ends[0].y); d.apart = 4600;
		r = w.Do({1, Build{d}}, Threads);
		Check(r.ok && wide > 6 && ends_at(ends[1]) == 2 && ends_at(ends[0]) == 2, "the second goes around the platform " + r.message, wide);
	}

	/* Over a road at a sharp angle there is a bridge, where there is room for the climb. */
	Check(w.Do(Line(Kind::Road, {-1500, 1200}, {-300, 1200}), Threads).ok, "a road");
	r = w.Do(Line(Kind::Track, {-1700, 1010}, {-100, 1390}), Threads);
	double high = 0;
	for (uint32_t id = 1; r.ok && id < w.Net()->edges.size(); id++) if (const Edge *e = w.Net()->GetEdge(id); e && e->kind == Kind::Track && e->Length() > 1600) high = e->Z(e->Length() / 2) - w.land.Height(-900, 1200);
	Check(r.ok && high > 5, "a track goes over a road at a sharp angle " + r.message, high);
	Check(!w.Do(Line(Kind::Track, {-1100, 1180}, {-960, 1215}), Threads).ok, "and a short one is refused");

	/* Two stations with a line between them. */
	auto station = [&](double x) { StationDraft s; s.ax = Mm(x); s.bx = Mm(x + 120); s.join = JOIN_NONE; r = w.Do({1, BuildStation{s}}, Threads); return r.ok ? r.id : 0; };
	const uint32_t west = station(-600), east = station(600);
	Check(west && east && w.Do(Line(Kind::Track, {-480, 0}, {600, 0}), Threads).ok && w.Do(Line(Kind::Track, {-600, 0}, {-700, 0}), Threads).ok, "a line " + r.message);
	r = w.Do(RailWork(RailTool::Depot, {-700, 0}), Threads);
	const uint32_t depot = r.id;
	Check(r.ok, "a depot " + r.message);
	/* The right side of the way east is below on the map. */
	for (double y : {-1.5, 1.5}) {
		r = w.Do(RailWork(RailTool::Signal, {y < 0 ? 620.0 : -500.0, y}), Threads);
		if (!r.ok) continue;
		const Signal &x = w.Rail()->Plan()->signals.rbegin()->second;
		const Edge &e = *w.Net()->GetEdge(x.edge);
		const double at = e.At(x.s).x, way = e.path.Direction(x.s).x * (x.forward ? 1 : -1);
		Check(way > 0 ? at > -480 && at < -470 : at < 600 && at > 590, "a signal clicked over a platform stands behind the end of it", at);
	}
	Check(w.Rail()->Plan()->signals.size() == 2, "both of them " + r.message, double(w.Rail()->Plan()->signals.size()));

	/* A train waits at a signal behind which another one stands. Then a switch comes right behind that signal, and right before it. */
	const bool below = Vec2{1, 0}.Cross({0, -1}) >= 0;
	Check((r = w.Do(RailWork(RailTool::Signal, {200, below ? -1.5 : 1.5}), Threads)).ok, "a signal " + r.message);
	uint32_t trains[2];
	for (uint32_t &id : trains) {
		r = w.Do({1, TrainCommand{BuyTrain{depot, {Model("Kestrel"), Model("Coach")}, 0}}}, Threads);
		Check(r.ok, "a train " + r.message);
		id = r.id;
		Order there, back;
		there.target = east; back.target = west;
		w.Do({1, TrainCommand{SetOrders{id, {there, back}}}}, Threads);
	}
	auto head = [&](uint32_t id) { const RealTrain &t = w.Rail()->trains.at(id); return t.state == TrainState::InDepot ? -1e9 : w.Rail()->HeadOf(t).x; };
	w.Do({1, TrainCommand{RunTrain{trains[0], true}}}, Threads);
	for (int i = 0; i < 20000 && head(trains[0]) < 420; i++) Run(w, 1);
	w.Do({1, TrainCommand{RunTrain{trains[0], false}}}, Threads);
	w.Do({1, TrainCommand{RunTrain{trains[1], true}}}, Threads);
	double last = 0;
	for (int i = 0; i < 20000 && (head(trains[1]) < 150 || head(trains[1]) != last); i++) { last = head(trains[1]); Run(w, 1); }
	Check(last > 190 && last <= 200, "a train waits before the signal: " + Status(w, trains[1]), last);
	std::string why;
	for (double x : {201.0, 199.5}) {
		const size_t was = w.Net()->edges.size();
		r = w.Do(Line(Kind::Track, {x, 0}, {x + 180, x > 200 ? 40.0 : -40.0}), Threads);
		Check(r.ok && w.Net()->edges.size() > was, "a switch beside the signal " + r.message, x);
		for (auto &[id, y] : w.Rail()->Plan()->signals) if (const double at = w.Net()->GetEdge(y.edge)->At(y.s).x; at > 190 && at < 210) Check(y.s > 2.99 && y.s < w.Net()->GetEdge(y.edge)->Length() - 2.99, "the signal made room", at);
		Run(w, 200);
		Check(w.Rail()->Plan()->signals.size() == 3 && FitsOn(*w.Rail()->Plan(), *w.Net()) && Healthy(w, why), "all is sound " + why);
		Check(head(trains[1]) < 205, "the train still waits: " + Status(w, trains[1]), head(trains[1]));
	}
	w.Do(RailWork(RailTool::Signal, {560, below ? -1.5 : 1.5}), Threads); // Room to wait before the station.
	w.Do({1, TrainCommand{RunTrain{trains[0], true}}}, Threads);
	int steps = 0;
	for (; steps < 60000 && head(trains[1]) < 400; steps++) Run(w, 1);
	Check(w.Rail()->trains.size() == 2 && steps < 60000, "and goes on when the other one has left: " + Status(w, trains[1]), steps);
}

/** One click around a junction: a double track, a branch with one track, and a crossover for the branch. */
static void TestJunction()
{
	MapChoices c;
	c.width = c.depth = 4; c.empty = true;
	NewGame g;
	g.map = MapPlan::Make(c, Threads);
	g.settings[Setting::Rivals] = 0; g.settings[Setting::Unlimited] = 1;
	World w(g, Threads);
	Result r;
	auto track = [&](Vec2 a, Vec2 b) { r = w.Do(Line(Kind::Track, a, b), Threads); Check(r.ok, "a track " + r.message, a.x); };
	track({-900, 0}, {900, 0});
	Draft d = std::get<Build>(Line(Kind::Track, {-900, 0}, {900, 0}).what).draft;
	d.beside = Draft::Beside::Parallel; d.apart = 5000;
	Check((r = w.Do({1, Build{d}}, Threads)).ok, "and one beside it " + r.message);
	track({0, 5}, {500, 250});
	track({200, 0}, {290, 5});
	auto place = [&](const Signal &x) { return w.Net()->GetEdge(x.edge)->At(x.s).XY(); };
	/** For trains to the east: E, else W. With a small letter when trains of the other direction may pass. */
	auto signals = [&] {
		std::map<int, std::string> all;
		for (auto &[id, x] : w.Rail()->Plan()->signals) {
			const bool east = w.Net()->GetEdge(x.edge)->path.Direction(x.s).x * (x.forward ? 1 : -1) > 0;
			all[int(place(x).x) * 10 + (place(x).y > 2 ? 5 : 0)] = x.one_way ? east ? "E" : "W" : east ? "e" : "w";
		}
		std::string text;
		for (auto &[at, letter] : all) text += letter;
		return text;
	};
	auto click = [&](Vec2 at, bool one_way) { RailDraft x; x.tool = RailTool::Junction; x.ax = Mm(at.x); x.ay = Mm(at.y); x.one_way = one_way; return r = w.Do({1, BuildRails{x}}, Threads); };
	auto clear = [&] { while (!w.Rail()->Plan()->signals.empty() && w.Do(RailWork(RailTool::Remove, place(w.Rail()->Plan()->signals.begin()->second)), Threads).ok) {} };

	Check(!click({-700, 100}, false).ok, "nothing without a junction: " + r.message);
	Check(click({250, 2}, false).ok && signals() == "eeww", "one click at a crossover puts four signals: " + signals() + r.message);
	bool clean = true;
	for (auto &[id, x] : w.Rail()->Plan()->signals) clean &= w.Rail()->Map()->RoomBehind({x.edge, !x.forward}, x.s) >= 60;
	Check(clean, "a train that waits there stands on no switch");
	Check(!click({250, 2}, false).ok, "a second click finds nothing to do: " + r.message);
	clear();
	/* A track that crosses them is forgotten when it is undone. */
	track({-600, -300}, {-600, 300});
	Check((r = w.Do({1, Undo{}}, Threads)).ok && Forgotten(w), "a track that is undone touches nothing " + r.message);
	Check(click({250, 2}, true).ok && signals() == "EW", "for one direction each track gets its own: " + signals() + r.message);
	clear();

	Check(click({0, 5}, true).ok && signals() == "Ew", "a branch with one track at a line with two directions gets one too: " + signals() + r.message);
	clear();

	/* Where another track crosses both at the same height. */
	track({-600, -300}, {-600, 300});
	const RailPlan plan = [&] { RailDraft x; x.tool = RailTool::Junction; x.ax = Mm(-600); x.ay = Mm(2); return PlanRails({&w.land, *w.Net(), {}, {}}, w.Rail()->Map(), w.Stops()->Plan(), 1, x); }();
	Check(plan.ok && plan.fresh.size() == 4 && plan.single == 2, "a crossing: signals on the double track, none on the single one " + plan.problem, double(plan.fresh.size()));

	/* Trains from a branch drive over the track of the other direction, up to the crossover. */
	track({0, 0}, {-500, -250});
	track({-300, 0}, {-210, 5}); // So there are two ways of the same length.
	RailDraft row;
	row.drag = true; row.one_way = true; row.every = 50;
	row.ax = Mm(450); row.ay = Mm(-1); row.bx = Mm(-500); row.by = 0;
	r = w.Do({1, BuildRails{row}}, Threads);
	bool open = r.ok, shut = r.ok;
	int between = 0;
	for (auto &[id, x] : w.Rail()->Plan()->signals) if (const double at = place(x).x; at > 0 && at < 200) { between++; shut &= place(x).y < 1; open &= !x.one_way; } else shut &= x.one_way && place(x).y < 1;
	Check(open && shut && between > 0, "a row for one direction stays on its track, and leaves their way open " + r.message, between);
}

/** A whole line from one place to another, for a player. */
static void TestWhole()
{
	NewGame g;
	MapChoices c;
	c.seed = 1; c.width = c.depth = 16;
	g.map = MapPlan::Make(c, Threads);
	g.settings[Setting::Rivals] = 0; g.settings[Setting::Unlimited] = 1;
	World w(g, Threads);
	const auto around = w.Around(1);
	auto look = [&](const LineWish &wish) { return FindLine(w.land, *w.Net(), *w.Houses(), *around, wish); };
	int asked = 0, cheap = 0, flat = 0, dearer = 0, wrong_name = 0, steep = 0, sum = 0;
	const std::vector<TownSpot> towns = w.Here().towns;
	LineWish best;
	std::vector<std::pair<LineWish, int64_t>> pairs;
	double longest = 0;
	for (size_t i = 0; i < towns.size() && asked < 20; i++) for (size_t k = i + 1; k < towns.size() && asked < 20; k += 7) {
		const Vec2 way = (towns[k].centre - towns[i].centre).Unit();
		const double far_on = (towns[k].centre - towns[i].centre).Length();
		LineWish wish;
		wish.like.kind = Kind::Track;
		wish.points = {towns[i].centre + way * 450, towns[k].centre - way * 450};
		if (far_on < 3000 || far_on > 11000 || w.land.Water(wish.points[0].x, wish.points[0].y) != Terrain::NO_WATER || w.land.Water(wish.points[1].x, wish.points[1].y) != Terrain::NO_WATER) continue;
		asked++;
		const WholeLine one = look(wish);
		if (one.problem.empty() && pairs.size() < 10) pairs.push_back({wish, one.cost});
		wish.flat = true;
		const WholeLine other = look(wish);
		cheap += one.problem.empty(); flat += other.problem.empty();
		if (one.problem.empty() && one.plans.size() > longest) { longest = double(one.plans.size()); best = wish; best.flat = false; }
		if (one.problem.empty() && other.problem.empty()) { dearer += other.cost > one.cost; wrong_name += other.cost < one.cost; }
		if (other.problem.empty()) for (const Plan &p : other.plans) steep += p.grade > RulesOf(Kind::Track).grade / 2 + 0.0005;
		if (!one.problem.empty()) sum += one.plans.empty() || one.plans.back().ok;
	}
	Check(cheap >= asked * 3 / 4 && flat >= asked * 3 / 4, "a way for most pairs of towns, and a flat one", cheap);
	Check(dearer >= flat / 2 && steep == 0, "the flat one has half of the slopes, for a price", dearer);
	Check(wrong_name == 0, "the cheap one never costs more than the flat one", wrong_name);
	Check(sum == 0, "a line that can't be built shows the piece where it goes wrong");
	/* Between two platforms it must leave each of them in one direction. It tries several places for the first bend, and so it often finds a cheaper valley than without them. */
	double free_price = 0, price = 0;
	int none = 0;
	for (const auto &[wish, cost] : pairs) {
		const Vec2 way = (wish.points[1] - wish.points[0]).Unit();
		int laid = 0;
		for (int end : {0, 1}) {
			const Vec2 p = wish.points[size_t(end)], q = p + (way * Cos(0.4) + way.Left() * Sin(0.4)) * (end ? 180 : -180);
			Draft d;
			d.kind = Kind::Track; d.ax = Mm(p.x); d.ay = Mm(p.y); d.bx = Mm(q.x); d.by = Mm(q.y);
			laid += w.Do({1, Build{d, {}}}, Threads).ok;
		}
		if (laid == 2) {
			const WholeLine x = FindLine(w.land, *w.Net(), *w.Houses(), *w.Around(1), wish);
			if (x.problem.empty()) { price += double(x.cost); free_price += double(cost); } else none++;
		}
		while (laid-- > 0) w.Do({1, Undo{}}, Threads);
	}
	Check(free_price > 0 && price < free_price * 0.85 && none <= 1, "between two platforms it costs hardly more", price / free_price * 100 + none);
	/* Through a place that the player wants, and built with one command. */
	const Vec2 on = (best.points[1] - best.points[0]) * 0.5;
	WholeLine line;
	Vec2 through;
	for (double off : {200.0, -200.0, 400.0, -400.0, 0.0}) {
		through = best.points[0] + on + on.Unit().Left() * off;
		LineWish wish = best;
		wish.points.insert(wish.points.begin() + 1, through);
		if (line = look(wish); line.problem.empty()) { best = wish; break; }
	}
	double least = 1e9;
	for (const Plan &p : line.plans) for (const Vec3 &q : p.line) least = std::min(least, (q.XY() - through).Length());
	Check(line.problem.empty() && least < 6 && line.plans.size() > 31, "and one through a place in between, of many pieces " + line.problem, double(line.plans.size()));
	Build build{line.plans[0].draft, {}};
	for (size_t i = 1; i < line.plans.size(); i++) build.more.push_back(line.plans[i].draft);
	/* The last piece can't be built: then nothing of it was ever there, not even a piece that was taken back. */
	Build bad = build;
	bad.more.back().bx = bad.more.back().ax + 3000; bad.more.back().by = bad.more.back().ay;
	const uint64_t before = w.Digest();
	const Result no = w.Do({1, bad}, Threads);
	Check(!no.ok && !no.message.empty() && w.Digest() == before, "a line that is refused at its last piece changes nothing: " + no.message);
	const Result r = w.Do({1, build}, Threads);
	Check(r.ok && r.cost == line.cost, "one command builds all of it for that price " + r.message, double(r.cost) / double(line.cost));
	Check(FindSnap(*w.Net(), Kind::Track, best.points.front()).type == Snap::AtNode && FindSnap(*w.Net(), Kind::Track, best.points.back()).type == Snap::AtNode, "from end to end");
	/* Somebody else put something on a piece in the middle: then none of the line goes, and not only the pieces behind that one. */
	{
		const Plan &p = line.plans[line.plans.size() / 2];
		const Vec2 q = p.path.At(p.length / 2);
		RailDraft point;
		point.tool = RailTool::Waypoint;
		point.ax = point.bx = int32_t(std::llround(q.x * 1000)); point.ay = point.by = int32_t(std::llround(q.y * 1000));
		const Result put = w.Do({2, BuildRails{point}}, Threads);
		const uint64_t with = w.Digest();
		const Result back = w.Do({1, Undo{}}, Threads);
		std::string why;
		Check(put.ok && !back.ok && w.Digest() == with && Healthy(w, why), "a line that can't go whole stays whole: " + put.message + " " + back.message + " " + why);
		Check(w.Do({2, Undo{}}, Threads).ok && w.Do({1, Undo{}}, Threads).ok && FindSnap(*w.Net(), Kind::Track, best.points.back()).type != Snap::AtNode, "and goes at once when nothing is on it");
		Check(w.Do({1, build}, Threads).ok, "and comes again");
	}
	/* The next one goes on from there, in the same direction. */
	const Snap end = FindSnap(*w.Net(), Kind::Track, best.points.back());
	const Vec2 out = WaysOn(*w.Net(), Kind::Track, end)[0];
	int joined = 0;
	for (double turn : {0.0, 0.5, -0.5, 1.0, -1.0}) {
		LineWish more;
		more.like.kind = Kind::Track;
		more.points = {best.points.back(), best.points.back() + (out * Cos(turn) + out.Left() * Sin(turn)) * 1800};
		if (const WholeLine next = FindLine(w.land, *w.Net(), *w.Houses(), *w.Around(1), more); next.problem.empty()) joined += next.plans[0].a.type == Snap::AtNode && next.plans[0].path.Direction(0).Dot(out) > 0.99;
	}
	Check(joined > 0, "another one goes on from its end, in the same direction", joined);
	/* Across it: over a bridge, because trains would wait for each other. */
	int over = 0, level = 0, refused = 0;
	for (size_t i = 4; i + 4 < line.plans.size(); i += 6) {
		const Plan &p = line.plans[i];
		const Vec2 m = p.path.At(p.length / 2), side = p.path.Direction(p.length / 2).Left();
		LineWish across;
		across.like.kind = Kind::Track;
		across.points = {m + side * 1300, m - side * 1300};
		const WholeLine x = FindLine(w.land, *w.Net(), *w.Houses(), *w.Around(1), across);
		if (!x.problem.empty()) continue;
		(x.crosses ? level : over)++;
		Build two{x.plans[0].draft, {}};
		for (size_t k = 1; k < x.plans.size(); k++) two.more.push_back(x.plans[k].draft);
		refused += !w.Do({1, two}, Threads).ok;
		w.Do({1, Undo{}}, Threads);
	}
	Check(over >= 2 && refused == 0, "a line across it goes over it, and what is shown is built", over * 100 + level * 10 + refused);
}

/** A street beside a railway on a bank, in a direction across the metres of the land: nobody digs away the ground under the rails. */
static void TestBank()
{
	for (double apart : {9.5, 11.0}) {
		MapChoices c;
		c.width = c.depth = 4; c.empty = true;
		NewGame g;
		g.map = MapPlan::Make(c, Threads);
		World w(g, Threads);
		const Vec2 a{-300, -210}, b{300, 190}, off = (b - a).Unit().Left() * apart;
		auto steady = [](Command k) { Draft &d = std::get<Build>(k.what).draft; d.steady = d.exact = true; d.wish = Draft::Wish::Earth; return k; };
		Check(w.Do(steady(Line(Kind::Track, a, b, 3, 3)), Threads).ok, "a railway on a bank", apart);
		const Result r = w.Do(steady(Line(Kind::Road, a + off, b + off)), Threads);
		Check(r.ok == (apart > 10), "a street far enough beside it " + r.message, apart);
		double most = 0;
		for (const EdgePtr &e : w.Net()->edges) if (e && e->kind == Kind::Track) for (size_t i = 0; i < e->line.size(); i++) most = std::max(most, e->z[i] - w.land.Height(e->line[i].x, e->line[i].y));
		Check(most < 0.6, "the ground stays under the rails", most);
	}
}

/** The square before the building of a station: it grows, makes room for roads, is renewed, and is saved. */
static void TestSquare()
{
	MapChoices c;
	c.width = c.depth = 4; c.empty = true; c.trees = Amount::None;
	NewGame g;
	g.map = MapPlan::Make(c, Threads);
	for (Setting s : {Setting::Disasters, Setting::Breakdowns, Setting::Rivals, Setting::Industries}) g.settings[s] = 0;
	g.settings[Setting::Unlimited] = 1;
	World w(g, Threads);
	for (int tracks : {1, 2}) {
		StationDraft d;
		d.ax = Mm(0); d.bx = Mm(200); d.ay = d.by = Mm(tracks * 400); d.tracks = tracks; d.join = JOIN_NONE;
		const Result r = w.Do({1, BuildStation{d}}, Threads);
		Check(r.ok, "a station " + r.message, tracks);
		if (!r.ok) return;
		auto slab = [&]() -> const Slab & { for (auto &[id, s] : w.Stops()->Plan()->slabs) if (s.station == r.id && s.hall >= 0) return s; std::abort(); };
		const Vec2 front = slab().HallFront(), at = slab().HallAt().XY();
		if (tracks == 1) w.Do({1, PlantTrees{Mm((at + front * 14).x), Mm((at + front * 14).y), 15000}}, Threads); // The other one lies on bare ground.
		const int trees = w.Trees()->Count(at + front * 14, 15);
		TestVehicles::Year(w, r.id, 0, 0);
		const int32_t year = slab().square_year;
		Check(slab().square == 1 && year == w.Money()->Today().year, "a small square", slab().square);
		TestVehicles::Year(w, r.id, 1200, 1000);
		Check(slab().square == 1, "stays small in a small town");
		TestVehicles::Year(w, r.id, 1200, 2500);
		Check(slab().square == 2, "grows with the people and the town", slab().square);
		(void)w.Trees(); // The copy for a save, which must not stay as it is.
		TestVehicles::Year(w, r.id, 5000, 12000);
		Check(slab().square == 3, "and again", slab().square);
		Check(w.Trees()->Digest() == TestVehicles::WoodsOf(w), "a save has the cleared ground, also where no tree stood");
		TestVehicles::Year(w, r.id, 0, 300);
		Check(slab().square == 3, "never shrinks by itself");
		if (tracks == 1) Check(w.Trees()->Count(at + front * 14, 15) < trees, "its trees are gone", double(trees - w.Trees()->Count(at + front * 14, 15)));
		bool kept = true;
		const std::vector<Paved> paved = PavedIn(w.Stops()->Plan().get(), nullptr, nullptr, at - Vec2{50, 50}, at + Vec2{50, 50});
		for (double out = SQUARE_IN + 0.1; out < SQUARES[3].out; out += 1) for (double side = 0.1 - SQUARES[3].half; side < SQUARES[3].half; side += 1) {
			const Vec2 p = at + front * out + front.Left() * side;
			kept &= slab().OnSquare(p, 0) && std::any_of(paved.begin(), paved.end(), [&](const Paved &x) { return (x.p - p).Length() < x.radius; });
		}
		Check(kept, "no house or works is built on it");
		std::string why;
		const auto copy = Unpack(Pack(*w.Freeze(), {}, 1, Threads), Threads, why);
		Check(copy && copy->Digest() == w.Digest() && copy->Stops()->Plan()->slabs.at(slab().id) == slab(), "it is saved " + why);
		/* A road goes first. */
		const Vec2 middle = at + front * 26;
		Check(w.Do(Line(Kind::Road, middle - front.Left() * 90, middle + front.Left() * 90), Threads).ok && slab().square == 1, "a road makes it smaller", slab().square);
		Check(w.Do({1, Undo{}}, Threads).ok && slab().square == 1, "undo of the road");
		TestVehicles::Year(w, r.id, 5000, 12000);
		Check(slab().square == 3, "it grows back");
		Slab old = slab();
		old.square_year -= SQUARE_YEARS; old.year -= STATION_YEARS + 8;
		TestVehicles::Set(w, old);
		TestVehicles::Year(w, r.id, 0, 0);
		Check(slab().square == 3 && slab().square_year == year && !slab().renewed, "and is renewed after many years, but not a station that nobody uses");
		TestVehicles::Year(w, r.id, STATION_BUSY, 0);
		Check(slab().renewed == year && slab().year == old.year, "a busy one is modernised", slab().renewed);
		old = slab(); old.year = year; old.renewed = 0;
		TestVehicles::Set(w, old);
	}
	/* The streets that a town builds go around it: first look where they come, then lay squares there. */
	{
		World first = NewWorld(29, 8), then = NewWorld(29, 8);
		const Between b = Connect(first);
		Connect(then);
		Check(b.ok, "a railway between towns " + b.why);
		const NetworkPtr before = first.Net();
		TestVehicles::Grow(first);
		std::vector<std::pair<Vec2, Vec2>> streets; // Their middle, and where they go.
		for (size_t i = before->edges.size(); i < first.Net()->edges.size(); i++) if (const EdgePtr &e = first.Net()->edges[i]; e && e->kind == Kind::Road && !before->Nearest(e->path.At(e->Length() / 2), 12, Kind::Road).edge) streets.push_back({e->path.At(e->Length() / 2), e->path.Direction(e->Length() / 2)});
		std::vector<Slab> squares;
		for (auto &[id, s] : std::as_const(*then.Stops()->Plan()).slabs) if (s.hall >= 0 && squares.size() < streets.size()) {
			Slab large = s;
			large.square = 3;
			const auto [middle, way] = streets[squares.size()];
			const Vec2 at = s.HallAt().XY(), front = s.HallFront(), from = middle - way.Left() * 26; // The platform lies beside the street.
			for (Vec2 &p : large.line) p = from + way.Left() * (p - at).Dot(front) + way.Left().Left() * (p - at).Dot(front.Left());
			squares.push_back(large);
		}
		for (const Slab &s : squares) TestVehicles::Set(then, s);
		TestVehicles::Grow(then);
		int over = 0;
		for (size_t i = before->edges.size(); i < then.Net()->edges.size(); i++) if (const EdgePtr &e = then.Net()->edges[i]) for (const Slab &s : squares) over += s.OnSquare(e->path.At(e->Length() / 2), 0);
		Check(squares.size() == 2 && over == 0, "no street of a town runs over it", over);
	}
	const size_t slabs = w.Stops()->Plan()->slabs.size();
	Result undone;
	while ((undone = w.Do({1, Undo{}}, Threads)).ok) {}
	Check(w.Stops()->Plan()->slabs.empty(), "undo takes stations away that have a square: " + undone.message, double(slabs));
}

int main(int count, char **words)
{
	struct Part { const char *name; std::function<void()> run; } parts[] = {{"line", TestLine}, {"shut", TestShut}, {"handy", TestHandy}, {"square", TestSquare}, {"bank", TestBank}, {"junction", TestJunction}, {"whole", TestWhole}, {"lost", TestLost}, {"beside", TestBeside}, {"goal", TestGoal}, {"area", TestArea}, {"bays", TestBays}, {"throat", TestThroat}, {"wild1", [] { Wilder(1, 400, Threads, true); }}, {"wild2", [] { Wilder(2, 400, Threads, true); }}, {"wild3", [] { Wilder(3, 400, Threads, true); }}, {"sound", TestSound}, {"kinds", TestKinds}, {"same", TestSame}};
	for (const Part &p : parts) if (count < 2 || !std::strcmp(words[1], p.name)) p.run();
	std::printf("%d failed\n", failures);
	return failures != 0;
}
