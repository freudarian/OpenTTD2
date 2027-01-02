// Riverfold: checks of the kinds of roads: their width, their crossings, highways, and changing a road in place.
// roadwork_test PART runs one part. The parts are in main().
#include "common.h"
#include "rv/roadwork.h"
#include "rv/save.h"

static NewGame Rich(uint32_t seed, int size = 4)
{
	MapChoices c;
	c.seed = seed; c.width = c.depth = size;
	NewGame g;
	g.map = MapPlan::Make(c, Threads);
	g.settings[Setting::Unlimited] = 1;
	g.settings[Setting::FirstYear] = 1950;
	return g;
}

/** Whether the asphalt of each road ends at points that its crossing has as well, so that there is no gap. */
static bool Closed(const Network &net, uint32_t node, double &gap)
{
	RoadSurface crossing;
	AddCrossing(crossing, net, node);
	if (crossing.asphalt.vertices.empty()) return true;
	gap = 0;
	for (uint32_t id : net.GetNode(node)->edges) {
		const Edge &e = *net.GetEdge(id);
		RoadSurface road;
		AddRoad(road, e);
		const auto &v = road.asphalt.vertices;
		for (size_t k : {0, 2}) {
			const size_t i = e.a == node ? k : v.size() - 3 + k;
			double near = 1e9;
			for (const Vertex &c : crossing.asphalt.vertices) near = std::min(near, ((c.p.XY() - v[i].p.XY()).Length() + std::abs(c.p.z - v[i].p.z)));
			gap = std::max(gap, near);
		}
	}
	return gap < 1e-6;
}

/** Roads of all kinds that meet at all angles, on flat ground and on slopes. */
static void TestCrossings()
{
	Random r{5};
	int made = 0, sound = 0, tapers = 0;
	double worst = 0, longest = 0;
	bool closed = true;
	for (int round = 0; round < 6000; round++) {
		const int arms = 2 + int(r.Below(5));
		std::vector<double> angles;
		for (int i = 0; i < arms; i++) {
			const double angle = round % 3 == 0 && i == 1 ? angles[0] + 180 + int(r.Below(21)) - 10 : r.Below(3600) / 10.0;
			bool free = true;
			for (double other : angles) { const double apart = std::abs(std::remainder(angle - other, 360)); free &= apart > 40; }
			if (free) angles.push_back(angle);
		}
		if (angles.size() < 2) continue;
		Network net;
		const uint32_t middle = net.AddNode({0, 0, 10});
		const double tilt = r.Below(60) / 1000.0;
		const bool paths = r.Below(2) == 0; // These never meet a highway.
		for (double angle : angles) {
			const Vec2 way{Cos(angle * PI / 180), Sin(angle * PI / 180)}, end = way * 160;
			const double slope = tilt * way.x;
			const uint32_t far = net.AddNode({end.x, end.y, 10 + slope * 160});
			std::vector<double> z;
			for (int k = 0; k <= 80; k++) z.push_back(10 + slope * 2 * k);
			const uint32_t id = net.AddEdge(Kind::Road, middle, far, Path::Straight({0, 0}, end), z, std::vector<uint8_t>(z.size(), 0));
			auto e = std::make_shared<Edge>(*net.GetEdge(id));
			do e->road = RoadKind(r.Below(int(RoadKind::COUNT))); while (paths ? e->road == RoadKind::Highway : SpecOf(e->road).path);
			net.Replace(e);
		}
		made++;
		if (!UpdateCuts(net, middle)) { std::printf("  no room: %zu roads\n", angles.size()); continue; }
		if (SoundCrossing(net, middle)) sound++;
		double gap = 0;
		closed &= Closed(net, middle, gap);
		worst = std::max(worst, gap);
		for (uint32_t id : net.GetNode(middle)->edges) longest = std::max(longest, net.GetEdge(id)->cut_a);
		tapers += angles.size() == 2 && net.GetEdge(1)->cut_a > 0;
	}
	/* The outer roads of three can be so different that their sides cross each other. Building refuses that. */
	Check(made > 4000 && (made - sound) * 1000 < made, "roads of all kinds meet without a fold", made - sound);
	Check(closed, "and without a gap", worst);
	Check(longest < 45, "no crossing is too large, in metres", longest);
	Check(tapers > 100, "two roads of different width go on in each other", tapers);
}

/** A flat, dry place without anything, for lines of this length. */
static bool Empty(const World &w, double length, Vec2 &p, int skip = 0)
{
	const MapPlan &map = *w.Map();
	for (double y = -1500; y <= 1500; y += 100) for (double x = -1500; x <= 1500 - length; x += 100) {
		bool ok = true;
		double low = 1e9, high = -1e9;
		for (double s = -40; s <= length + 40 && ok; s += 20) for (double t = -120; t <= 120 && ok; t += 40) {
			const double z = w.land.Height(x + s, y + t);
			low = std::min(low, z); high = std::max(high, z);
			ok = z > 2 && w.land.Water(x + s, y + t, z) == Terrain::NO_WATER && high - low < 14;
		}
		if (!ok || map.RiverDistance(x, y) < 150 || w.Net()->Nearest({x, y}, 150, Kind::Road).edge || w.Net()->Nearest({x + length, y}, 150, Kind::Road).edge) continue;
		auto around = w.Around();
		for (double s = 0; s <= length && ok; s += 5) for (double t : {-60.0, 0.0, 60.0}) ok &= !around->InTheWay({x + s, y + t, high + 2}, 30) && !w.Net()->Nearest({x + s, y + t}, 40, Kind::Road).edge;
		if (ok && skip-- == 0) { p = {x, y}; return true; }
	}
	return false;
}
static Draft Road(RoadKind kind, Vec2 a, Vec2 b) { Draft d = std::get<Build>(Line(Kind::Road, a, b).what).draft; d.road = kind; return d; }
static Command Change(Vec2 a, Vec2 b, ChangeRoad::What what, int value) { return {1, ChangeRoad{Mm(a.x), Mm(a.y), Mm(b.x), Mm(b.y), what, int8_t(value)}}; }
static uint64_t Undone(const World &w) { return w.land.Digest() * 31 + w.Trees()->Digest() * 7 + w.Bare().Digest(); }

static void TestKinds()
{
	World w(Rich(4), Threads);
	std::string why;
	Vec2 p;
	Check(Empty(w, 600, p), "there is an empty place");
	const uint64_t before = Undone(w);
	int64_t street = 0;
	for (int k = 0; k < int(RoadKind::COUNT); k++) {
		Result r = w.Do({1, Build{Road(RoadKind(k), p, p + Vec2{300, 0})}}, Threads);
		const Edge &e = *w.Net()->edges.back();
		if (k == 0) street = r.cost;
		Check(r.ok && Healthy(w, why) && e.road == RoadKind(k), std::string(SpecOf(RoadKind(k)).name) + " " + r.message + why, double(r.cost) / 100);
		Check((k == int(RoadKind::Highway)) == (e.one_way == 1) && (k == int(RoadKind::Tramway)) == e.tram, "  only a highway has a direction, and only a tram track has rails");
		if (k) Check((r.cost > street) == (SpecOf(RoadKind(k)).extra > 0), "  it has its own price", double(r.cost) / street);
		w.Do({1, Undo{}}, Threads);
	}
	Check(Undone(w) == before, "undo brings back the land");

	/* An avenue, a street from its side, a country road at its end and a highway across the end of that. */
	Draft tram = Road(RoadKind::Avenue, p, p + Vec2{200, 0});
	tram.tram = true;
	Result r = w.Do({1, Build{tram}}, Threads);
	Check(r.ok && w.Net()->edges.back()->tram, "an avenue with rails " + r.message, double(r.cost) / 100);
	r = w.Do({1, Build{Road(RoadKind::Street, p + Vec2{100, 0}, p + Vec2{130, 100})}}, Threads);
	Check(r.ok && Healthy(w, why), "a street from its side " + r.message + why);
	Check(w.Net()->GetEdge(w.Net()->Nearest(p + Vec2{30, 0}, 5, Kind::Road).edge)->tram && w.Net()->GetEdge(w.Net()->Nearest(p + Vec2{170, 0}, 5, Kind::Road).edge)->road == RoadKind::Avenue, "both parts of the avenue stay an avenue with rails");
	r = w.Do({1, Build{Road(RoadKind::Country, p + Vec2{200, 0}, p + Vec2{450, 0})}}, Threads);
	const Edge &country = *w.Net()->edges.back();
	Check(r.ok && Healthy(w, why) && country.cut_a > 10, "a country road goes on where it ends " + r.message + why, country.cut_a);
	r = w.Do({1, Build{Road(RoadKind::Highway, p + Vec2{420, -100}, p + Vec2{420, 100})}}, Threads);
	Check(r.ok && Healthy(w, why), "a highway across it " + r.message + why);
	r = w.Do({1, Build{Road(RoadKind::Street, p + Vec2{0, 14}, p + Vec2{80, 14})}}, Threads);
	Check(!r.ok, "no street on the pavement of the avenue: " + r.message);
	/* Paths. */
	r = w.Do({1, Build{Road(RoadKind::Footpath, p + Vec2{50, 0}, p + Vec2{50, 80})}}, Threads);
	Check(r.ok && Healthy(w, why), "a footpath from the avenue " + r.message + why, double(r.cost) / 100);
	Check(w.Roads()->Map()->Of(w.Net()->Nearest(p + Vec2{50, 40}, 5, Kind::Road).edge) && !w.Roads()->Map()->Of(w.Net()->Nearest(p + Vec2{50, 40}, 5, Kind::Road).edge)->cars && !w.Roads()->Map()->Of(w.Net()->Nearest(p + Vec2{50, 40}, 5, Kind::Road).edge)->tram, "no vehicle goes there");
	StationDraft stop;
	stop.kind = StopKind::Bus; stop.ax = Mm(p.x + 50); stop.ay = Mm(p.y + 40);
	r = w.Do({1, BuildStation{stop}}, Threads);
	Check(!r.ok, "no stop on it: " + r.message);
	r = w.Do({1, Build{Road(RoadKind::Cyclepath, p + Vec2{420, 50}, p + Vec2{480, 50})}}, Threads);
	Check(!r.ok, "no cycle path on to a highway: " + r.message);
	r = w.Do({1, Build{Road(RoadKind::Cyclepath, p + Vec2{330, 50}, p + Vec2{510, 50})}}, Threads);
	Check(!r.ok, "or across it: " + r.message);
	Check(w.Do({1, Undo{}}, Threads).ok, "undo the footpath");
	Draft track = std::get<Build>(Line(Kind::Track, p + Vec2{350, 60}, p + Vec2{550, 60}).what).draft;
	r = w.Do({1, Build{track}}, Threads);
	Check(!r.ok, "no track across a highway: " + r.message);
	track.road = RoadKind::Avenue;
	Check(!MakePlan(w.land, *w.Net(), *w.Houses(), track, w.Around().get()).ok, "a track is no avenue");
	Draft early = Road(RoadKind(200), p, p + Vec2{300, 0});
	MakePlan(w.land, *w.Net(), *w.Houses(), early, w.Around().get());
	for (int i = 0; i < 4; i++) w.Do({1, Undo{}}, Threads);
	Check(Undone(w) == before, "undo brings back the land again");
}

/** A track across a road, and the stops of that road. */
static void TestRails()
{
	World w(Rich(4), Threads);
	std::string why;
	Vec2 p;
	Check(Empty(w, 900, p), "there is an empty place");
	const double level = w.land.Height(p.x + 300, p.y);
	for (double x = 0; x <= 600; x += 40) for (double y = -160; y <= 160; y += 40) w.Do({1, Sculpt{Brush::Flatten, Mm(p.x + x), Mm(p.y + y), 60000, 3000, 1000000, Mm(level)}}, Threads);
	Check(w.Do({1, Build{Road(RoadKind::Country, p, p + Vec2{600, 0})}}, Threads).ok, "a road on level ground");
	const uint32_t road = w.Net()->Nearest(p + Vec2{300, 0}, 5, Kind::Road).edge;
	auto track = [&](double x) { return w.Do(Line(Kind::Track, p + Vec2{x, -160}, p + Vec2{x, 160}), Threads); };
	auto stop = [&](double x) { StationDraft d; d.kind = StopKind::Bus; d.ax = Mm(p.x + x); d.ay = Mm(p.y); d.join = JOIN_NONE; return w.Do({1, BuildStation{d}}, Threads); };
	Result r = stop(300);
	Check(r.ok, "a stop " + r.message);
	for (double x : {300.0, 275.0, 325.0}) if (r = track(x); r.ok || r.message.find("stop") == std::string::npos) Check(false, "no track so close to it: " + r.message, x);
	r = track(335);
	Check(r.ok && w.Net()->GetEdge(road)->crossings.size() == 1, "further away it crosses the road " + r.message);
	Check(!stop(360).ok && !stop(312).ok, "and no other stop comes close to the rails");
	r = w.Do({1, BuildRoads{{RoadTool::Yard, Mm(p.x + 500), Mm(p.y + 8), Rule::Auto}}}, Threads);
	Check(r.ok && !track(510).ok && track(535).ok && w.Do({1, Undo{}}, Threads).ok && w.Do({1, Undo{}}, Threads).ok, "the gate of a depot keeps its room too " + r.message);
	StationDraft bays;
	bays.kind = StopKind::Truck; bays.bays = 3; bays.join = JOIN_NONE; bays.ax = Mm(p.x + 160); bays.ay = Mm(p.y + 12);
	r = w.Do({1, BuildStation{bays}}, Threads);
	double from = 1e9, to = 0;
	for (auto &[id, b] : w.Stops()->Plan()->berths) if (b.edge == road && b.yard) { from = std::min(from, b.from); to = std::max(to, b.to); }
	Check(r.ok && to > from && !track(from - 15).ok && !track(to + 15).ok, "a yard with bays keeps its room as well " + r.message, to - from);
	Check(track(to + 25).ok && w.Do({1, Undo{}}, Threads).ok, "and further away a track crosses");
	w.Do({1, Undo{}}, Threads);
	/* What undo brings back must fit as well. */
	Check(w.Do({1, Undo{}}, Threads).ok && w.Net()->GetEdge(road)->crossings.empty() && stop(350).ok, "without the track there is room for one");
	Check(!track(335).ok && Healthy(w, why), "and then the track finds no place " + why);
}

/** At a sharp angle over a track of another company: the bridge reaches as far as no land can be raised. */
static void TestSharp()
{
	World w(Rich(1), Threads);
	std::string why;
	Vec2 p;
	Check(Empty(w, 900, p), "there is an empty place");
	const Vec2 c = p + Vec2{450, 0}, way = Vec2{1, 1}.Unit();
	const double level = w.land.Height(c.x, c.y);
	for (double x = -280; x <= 280; x += 40) for (double y = -280; y <= 280; y += 40) w.Do({1, Sculpt{Brush::Flatten, Mm(c.x + x), Mm(c.y + y), 60000, 3000, 1000000, Mm(level)}}, Threads);
	w.Do({2, EconomyCommand{StartCompany{}}, 2}, Threads);
	Command track = Line(Kind::Track, c - way * 300, c + way * 300);
	track.player = track.company = 2;
	Check(w.Do(track, Threads).ok, "a track of another company");
	for (double degrees : {12.0, 13.0, 14.0, 20.0}) for (double off : {0.0, 0.7, 1.3}) {
		const double turn = PI / 4 + degrees * PI / 180;
		const Vec2 d{std::cos(turn), std::sin(turn)}, m = c + way * off;
		const Result r = w.Do({1, Build{Road(RoadKind::Country, m - d * 290, m + d * 290)}}, Threads);
		Check(r.ok && Healthy(w, why), "a road over it, in degrees: " + r.message + why, degrees);
		w.Do({1, Undo{}}, Threads);
	}
}

static void TestHighway()
{
	World w(Rich(4), Threads);
	std::string why;
	Vec2 p;
	Check(Empty(w, 900, p), "there is an empty place");
	const uint64_t before = Undone(w);
	auto both = [&](Draft first) {
		const Plan plan = MakePlan(w.land, *w.Net(), *w.Houses(), first, w.Around().get());
		return w.Do({1, Build{first, {OtherHalf(plan)}}}, Threads);
	};
	Draft d = Road(RoadKind::Highway, p, p + Vec2{400, 0});
	Result r = both(d);
	Check(r.ok && Healthy(w, why), "a highway with two halves " + r.message + why, double(r.cost) / 100);
	const size_t n = w.Net()->edges.size();
	const Edge &one = *w.Net()->edges[n - 2], &two = *w.Net()->edges[n - 1];
	Check(one.one_way == 1 && two.one_way == -1 && std::abs(two.path.At(100).y - one.path.At(100).y - 15) < 0.01, "people drive on the right", two.path.At(100).y - one.path.At(100).y);
	/* On in a bend, from either half. */
	for (int half = 0; half < 2; half++) {
		d = Road(RoadKind::Highway, p + Vec2{400, half * 15.0}, p + Vec2{800, 130});
		r = both(d);
		const Edge &a = *w.Net()->edges[w.Net()->edges.size() - 2], &b = *w.Net()->edges.back();
		Check(r.ok && Healthy(w, why) && a.one_way == (half ? -1 : 1) && b.one_way == -a.one_way, "it goes on in a bend from " + std::string(half ? "the left" : "the right") + " half " + r.message + why, a.one_way);
		int joined = 0;
		for (const NodePtr &node : w.Net()->nodes) if (node && node->edges.size() == 2 && w.Net()->GetEdge(node->edges[0])->road == RoadKind::Highway && w.Net()->GetEdge(node->edges[1])->road == RoadKind::Highway) joined++;
		Check(joined == 2, "  both halves are joined", joined);
		w.Do({1, Undo{}}, Threads);
	}
	Draft bend = Road(RoadKind::Highway, p, p + Vec2{100, 0});
	bend.has_dir = true; bend.dx = Mm(p.x); bend.dy = Mm(p.y + 100);
	w.Do({1, Undo{}}, Threads);
	r = w.Do({1, Build{bend}}, Threads);
	Check(!r.ok, "a highway has wide bends: " + r.message);
	Check(Undone(w) == before, "undo brings back the land");
}

/** Both halves end on the roads at the ends, far enough apart for two crossings. */
static void TestHalves()
{
	MapChoices c;
	c.seed = 5; c.width = c.depth = 4; c.empty = true; c.trees = Amount::None;
	NewGame g;
	g.map = MapPlan::Make(c, Threads);
	g.settings[Setting::FirstYear] = 1960; g.settings[Setting::Unlimited] = 1; g.settings[Setting::Rivals] = 0;
	struct Case { const char *name; double lean; bool track; };
	for (const Case &k : {Case{"between two streets", 0, false}, {"between two streets at an angle", 120, false}, {"the other way", -120, false}, {"over a railway", 0, true}}) for (bool back : {false, true}) for (bool left : {false, true}) {
		World w(g, Threads);
		std::string why;
		const double lean = k.lean;
		auto street = [&](double x) { return w.Do({1, Build{Road(RoadKind::Street, {x - lean, -200}, {x + lean, 200})}}, Threads).ok; };
		bool made = street(-500) && street(500);
		if (k.track) { Draft d; d.kind = Kind::Track; d.ax = Mm(0); d.ay = Mm(-700); d.bx = Mm(20); d.by = Mm(700); made &= w.Do({1, Build{d}}, Threads).ok; }
		Check(made, std::string(k.name) + (back ? ", drawn back" : "") + (left ? ", on the left" : ""));
		Draft first = Road(RoadKind::Highway, {back ? 500.0 : -500.0, 0}, {back ? -500.0 : 500.0, 0});
		if (k.track) { first.straight = first.steady = true; first.wish = Draft::Wish::Structures; }
		const Plan plan = MakePlan(w.land, *w.Net(), *w.Houses(), first, w.Around().get());
		const Result r = w.Do({1, Build{first, {OtherHalf(plan, left)}}}, Threads);
		int ends = 0, halves = 0;
		for (const EdgePtr &e : w.Net()->edges) if (e && e->road == RoadKind::Highway && e->kind == Kind::Road) { halves++; for (uint32_t n : {e->a, e->b}) ends += w.Net()->GetNode(n)->edges.size() >= 3; }
		Check(r.ok && halves == 2 && ends == 4 && Healthy(w, why), "  two halves with four joined ends " + r.message + why, ends);
	}
}

static void TestChange()
{
	World w(Rich(4), Threads);
	std::string why;
	Vec2 p;
	Check(Empty(w, 600, p), "there is an empty place");
	const uint64_t empty = Undone(w);
	for (int i = 0; i < 3; i++) w.Do({1, Build{Road(RoadKind::Country, p + Vec2{i * 150.0, 0}, p + Vec2{i * 150.0 + 150, 0})}}, Threads);
	w.Do({1, Build{Road(RoadKind::Street, p + Vec2{150, 0}, p + Vec2{150, 120})}}, Threads);
	const uint64_t before = Undone(w);
	std::vector<double> heights;
	auto look = [&] { std::vector<double> out; for (int x = 0; x < 150; x += 3) for (int y = -20; y <= 20; y += 2) out.push_back(w.land.Height(p.x + x, p.y + y)); return out; };
	heights = look();
	auto at = [&](double x) { return w.Net()->GetEdge(w.Net()->Nearest(p + Vec2{x, 0}, 5, Kind::Road).edge); };
	const uint32_t id = at(75)->id;

	Result r = w.Do(Change(p + Vec2{10, 0}, p + Vec2{200, 3}, ChangeRoad::What::Type, int(RoadKind::Avenue)), Threads);
	Check(r.ok && r.cost > 0 && Healthy(w, why), "two stretches become an avenue " + r.message + why, double(r.cost) / 100);
	Check(at(75)->id == id && at(75)->road == RoadKind::Avenue && at(200)->road == RoadKind::Avenue && at(400)->road == RoadKind::Country, "in place, and only those two");
	const uint64_t wide = Undone(w);
	Check(w.Do(Change(p, p, ChangeRoad::What::Type, int(RoadKind::Avenue)), Threads).message == "This road is like that already.", "doing it twice changes nothing");
	r = w.Do(Change(p + Vec2{200, 0}, p + Vec2{10, 0}, ChangeRoad::What::Flow, 1), Threads);
	Check(r.ok && at(75)->one_way == -1 && at(200)->one_way == -1, "one direction, from the first place to the second " + r.message, double(r.cost) / 100);
	r = w.Do(Change(p + Vec2{75, 0}, p + Vec2{75, 0}, ChangeRoad::What::Tram, 1), Threads);
	Check(r.ok && at(75)->tram && !at(200)->tram && Undone(w) == wide, "rails for trams in one stretch, the land stays " + r.message, double(r.cost) / 100);
	r = w.Do(Change(p + Vec2{75, 0}, p + Vec2{75, 0}, ChangeRoad::What::Type, int(RoadKind::Highway)), Threads);
	Check(!r.ok, "no highway with rails: " + r.message);
	for (int i = 0; i < 2; i++) w.Do({1, Undo{}}, Threads);
	Check(at(75)->one_way == 0 && !at(75)->tram && w.Do({1, Undo{}}, Threads).ok && Undone(w) == before && at(75)->road == RoadKind::Country, "undo brings back the country road");
	for (int i = 0; i < 3; i++) Check(w.Do({1, Redo{}}, Threads).ok, "do it again");
	Check(at(75)->tram && at(75)->one_way == -1 && Healthy(w, why), "it is as it was " + why);
	for (int i = 0; i < 3; i++) w.Do({1, Undo{}}, Threads);

	/* What stands beside it. */
	w.Do({1, Build{Road(RoadKind::Country, p + Vec2{0, 11.5}, p + Vec2{100, 11.5})}}, Threads);
	r = w.Do(Change(p + Vec2{75, 0}, p + Vec2{75, 0}, ChangeRoad::What::Type, int(RoadKind::Avenue)), Threads);
	Check(!r.ok, "no room beside another road: " + r.message);
	w.Do({1, Undo{}}, Threads);
	Check(w.Do(Change(p + Vec2{75, 0}, p + Vec2{75, 0}, ChangeRoad::What::Type, int(RoadKind::Avenue)), Threads).ok, "with room it is possible");
	r = w.Do(Change(p + Vec2{75, 0}, p + Vec2{75, 0}, ChangeRoad::What::Type, int(RoadKind::Country)), Threads);
	double most = 0;
	const std::vector<double> now = look();
	for (size_t i = 0; i < now.size(); i++) most = std::max(most, std::abs(now[i] - heights[i]));
	Check(r.ok && Healthy(w, why) && most < 0.6, "and back to a country road gives almost the same land " + r.message + why, most);

	/* A town. */
	const Vec2 town = w.town;
	r = w.Do(Change(town, town, ChangeRoad::What::Type, int(RoadKind::Highway)), Threads);
	Check(!r.ok, "no highway through a town: " + r.message);
	int possible = 0, streets = 0;
	std::map<std::string, int> no;
	auto around = w.Around();
	for (const EdgePtr &e : w.Net()->edges) if (e && e->kind == Kind::Road && e->owner == 0) {
		streets++;
		const Vec2 q = e->path.At(e->Length() / 2);
		const RoadChange plan = PlanRoadChange(*w.Net(), *w.Houses(), {Mm(q.x), Mm(q.y), Mm(q.x), Mm(q.y), ChangeRoad::What::Type, int8_t(RoadKind::Avenue)}, around.get());
		possible += plan.ok; no[plan.problem]++;
	}
	std::printf("  %d of %d streets of towns can become an avenue\n", possible, streets);
	for (auto &[text, times] : no) std::printf("  %4d %s\n", times, text.c_str());
	/* The houses in the way are pulled down when the player says so. */
	bool pulled = false;
	for (const EdgePtr &e : w.Net()->edges) if (e && e->owner == 0 && !pulled) {
		const Vec2 q = e->path.At(e->Length() / 2);
		ChangeRoad c{Mm(q.x), Mm(q.y), Mm(q.x), Mm(q.y), ChangeRoad::What::Type, int8_t(RoadKind::Avenue), true};
		const RoadChange plan = PlanRoadChange(*w.Net(), *w.Houses(), c, w.Around().get());
		if (!plan.ok || plan.houses.size() < 3) continue;
		pulled = true;
		const uint64_t was = Undone(w);
		const int64_t cash = w.Money()->companies.at(1).cash;
		r = w.Do({1, c}, Threads);
		Check(r.ok && r.cost == plan.cost && cash - w.Money()->companies.at(1).cash == plan.cost && Healthy(w, why), "a street of a town becomes an avenue, and houses go " + r.message + why, double(plan.houses.size()));
		Check(w.Do({1, Undo{}}, Threads).ok && Undone(w) == was && w.Money()->companies.at(1).cash == cash && w.Net()->GetEdge(e->id)->road == RoadKind::Street, "one undo brings all of them back");
	}
	Check(pulled, "there is such a street");
	while (w.Do({1, Undo{}}, Threads).ok) {}
	Check(Undone(w) == empty, "undo brings back the land");
}

/** Draws with all kinds of roads, and changes them. */
static Command WildRoad(const World &w, Random &r, Vec2 middle, double size)
{
	Command c = Wild(w, r, middle, size);
	if (r.Below(4) == 0) {
		Vec2 p = middle;
		p.x += double(r.Below(uint32_t(2 * size))) - size;
		p.y += double(r.Below(uint32_t(2 * size))) - size;
		const Hit h = w.Net()->Nearest(p, size, Kind::Road);
		if (!h.edge) return c;
		const Vec2 a = w.Net()->GetEdge(h.edge)->path.At(h.s);
		Vec2 b = a;
		if (r.Below(3) == 0) { b.x += double(r.Below(300)) - 150; b.y += double(r.Below(300)) - 150; }
		const uint32_t what = r.Below(6);
		const int value = what < 4 ? int(r.Below(5)) : what == 4 ? int(r.Below(3)) - 1 : int(r.Below(2));
		Command out = Change(a, b, what < 4 ? ChangeRoad::What::Type : what == 4 ? ChangeRoad::What::Flow : ChangeRoad::What::Tram, value);
		std::get<ChangeRoad>(out.what).houses = r.Below(3) == 0;
		return out;
	}
	if (auto *b = std::get_if<Build>(&c.what); b && b->draft.kind == Kind::Road && r.Below(3)) {
		b->draft.road = RoadKind(r.Below(int(RoadKind::COUNT)));
		b->draft.one_way = int8_t(int(r.Below(3)) - 1);
		b->draft.tram = r.Below(4) == 0;
		if (r.Below(8) == 0) { b->draft.beside = Draft::Beside::Parallel; b->draft.apart = 15000; }
		if (r.Below(6) == 0) for (int side : {1, -1}) if (r.Below(3)) { WallRow wall; wall.apart = side * int32_t(9000 + r.Below(20000)); wall.steps = r.Below(2); b->walls.push_back(wall); }
	}
	if (auto *b = std::get_if<Build>(&c.what); b && r.Below(4) == 0) {
		b->draft.has_end = true;
		b->draft.ex = b->draft.bx + int32_t(r.Below(200000)) - 100000;
		b->draft.ey = b->draft.by + int32_t(r.Below(200000)) - 100000;
	}
	return c;
}

static void TestWild(uint32_t seed)
{
	const NewGame game = Rich(seed);
	World w(game, Threads);
	Random r{seed};
	std::string why;
	bool healthy = true, exact = true;
	int built = 0, changed = 0;
	double worst = 0;
	std::map<std::string, int> no;
	LanesPtr lanes = w.Roads()->Map();
	std::vector<LampArm> arms = lanes->Arms();
	bool lamps = true;
	size_t most = 0;
	for (int i = 0; i < 700 && healthy && exact; i++) {
		const Command c = WildRoad(w, r, i % 2 ? w.town : game.map->Half() * 0.5, 450);
		const uint64_t before = i % 5 == 0 ? w.Digest() : 0;
		const NetworkPtr net = w.Net();
		const double t = Now();
		const Result res = w.Do(c, Threads);
		if (std::holds_alternative<ChangeRoad>(c.what)) { worst = std::max(worst, Now() - t); changed += res.ok; if (!res.ok) no[res.message]++; }
		if (!res.ok && before) exact &= w.Digest() == before;
		if (const LanesPtr now = w.Roads()->Map(); now != lanes) { arms = now->Arms(lanes.get(), arms); lanes = now; lamps &= arms == now->Arms(); most = std::max(most, arms.size()); }
		if (res.ok && w.Net() != net) { built++; healthy = Healthy(w, why); if (!healthy) { std::printf("  after command %d of kind %zu\n", i, c.what.index()); if (auto *b = std::get_if<Build>(&c.what)) std::printf("  kind %d road %d wish %d steady %d up %d %d beside %d\n", int(b->draft.kind), int(b->draft.road), int(b->draft.wish), b->draft.steady, b->draft.a_up, b->draft.b_up, int(b->draft.beside)); if (const char *at = std::strstr(why.c_str(), " at ")) { double x = 0, y = 0; std::sscanf(at, " at %lf, %lf", &x, &y); for (uint32_t id : w.Net()->Near(x - 30, y - 30, x + 30, y + 30)) { const Edge &e = *w.Net()->GetEdge(id); const Hit h = NearestOf(e, {x, y}); std::printf("  edge %u kind %d road %d: %.1f m away at %.1f of %.1f, height %.2f, bed %d%d%d land %.2f\n", id, int(e.kind), int(e.road), h.distance, h.s, e.Length(), e.Z(h.s), int(e.On(h.s - 4)), int(e.On(h.s)), int(e.On(h.s + 4)), w.land.Height(x, y)); } } } }
	}
	std::printf("  built %d, roads changed %d times, the longest took %.1f ms, %zu walls\n", built, changed, worst, w.Around()->lands->walls.size());
	for (auto &[text, times] : no) std::printf("  %4d %s\n", times, text.c_str());
	Check(healthy && built > 80 && changed > 15, "wild roads of all kinds leave a healthy network " + why, changed);
	Check(exact, "a refused command changes nothing");
	Check(lamps && most > 20, "arms of crossings where only the changed roads were looked at are the same as all of them anew", double(most));
	World u(game, Threads);
	const uint64_t first = Undone(u);
	for (int i = 0; i < 60; i++) u.Do(WildRoad(u, r, game.map->Half() * 0.5, 350), Threads);
	while (u.Do({1, Undo{}}, Threads).ok) {}
	Check(u.trains.size() > 0 || Undone(u) == first, "undo brings back the exact map");
}

static void TestSame()
{
	constexpr uint64_t EXPECTED = 0x164201a40c4de01f;
	uint64_t digest[2];
	const NewGame game = Rich(3);
	auto play = [&](int k) {
		Parallel parallel = k ? Parallel(Serial) : Parallel(Threads);
		World w(game, Threads);
		Random r{91};
		for (int i = 0; i < 300; i++) {
			w.Do(WildRoad(w, r, w.town, 500), parallel);
			for (int n = 0; n < 50; n++) w.Step();
		}
		digest[k] = w.Digest();
	};
	std::thread other(play, 1);
	play(0);
	other.join();
	Check(digest[0] == digest[1], "one and eight threads build the same roads");
	std::printf("digest: 0x%016llx\n", static_cast<unsigned long long>(digest[0]));
	Check(digest[0] == EXPECTED, "the roads are the same as on the other computers");
}

static bool Copied(const World &w, std::string &why)
{
	auto copy = Unpack(Pack(*w.Freeze(), {}, 1, Threads), Threads, why, {}, w.Map());
	return copy && copy->Digest() == w.Digest();
}

/** A line with roads, paths, a track and rows of trees beside it, drawn in one go. */
static void TestLayers()
{
	World w(Rich(4), Threads);
	std::string why;
	Vec2 p;
	Check(Empty(w, 900, p), "there is an empty place");
	const uint64_t before = Undone(w);
	auto command = [&](const Draft &line, const Design &design, LayerPlan &beside) {
		const Plan plan = MakePlan(w.land, *w.Net(), *w.Houses(), line, w.Around().get());
		beside = LayOut(*w.Net(), plan, design);
		if (!beside.problem.empty()) std::printf("  %s\n", beside.problem.c_str());
		return Build{line, beside.more, beside.rows, beside.walls, beside.plots};
	};
	Draft bend = Road(RoadKind::Street, p, p + Vec2{420, 90});
	bend.has_dir = true; bend.dx = Mm(p.x + 100); bend.dy = Mm(p.y);
	for (const Design &d : OwnDesigns()) {
		if (std::any_of(d.left.begin(), d.left.end(), [](const Layer &l) { return l.what == Layer::What::Plots; })) continue; // See TestPlots.
		LayerPlan b;
		const Build c = command(bend, d, b);
		const World::Preview look = w.Try(c);
		const Result r = w.Do({1, c}, Threads);
		Check(look.problem.empty() && r.ok && Healthy(w, why), d.name + ": " + look.problem + r.message + why, double(r.cost) / 100);
		Check((look.trees > 70 || c.rows.empty()) && std::abs(double(look.cost - r.cost)) < 0.03 * double(r.cost), "  the price was known before", double(look.cost) / 100);
		int wrong = 0, trees = 0;
		for (const Tree &t : w.Trees()->In(p - Vec2{60, 100}, p + Vec2{480, 200})) {
			const Hit h = w.Net()->Nearest(t.p, 60, Kind::Road);
			if (h.edge) { trees++; wrong += h.distance < RulesOf(*w.Net()->GetEdge(h.edge)).side + 1; }
		}
		Check(wrong == 0 && trees >= look.trees, "  trees stand beside the roads", trees);
		for (int k = 0; k < 200; k++) w.Step();
		Check(Copied(w, why), "  saved and loaded " + why);
		w.Do({1, Undo{}}, Threads);
		Check(Undone(w) == before, "  one undo takes all of it back");
	}
	/* A track beside a road and a road beside a track. */
	Design mixed;
	Layer track; track.what = Layer::What::Track;
	Layer path; path.what = Layer::What::Road;
	mixed.right = {Layer{}, track, track, Layer{}, path};
	Draft wide = Road(RoadKind::Country, p, p + Vec2{500, 0});
	LayerPlan b;
	Result r = w.Do({1, command(wide, mixed, b)}, Threads);
	int tracks = 0;
	for (const EdgePtr &e : w.Net()->edges) tracks += e && e->owner == 1 && e->kind == Kind::Track;
	Check(r.ok && tracks == 2 && Healthy(w, why), "two tracks and a path beside a road " + r.message + why, tracks);
	/* The next part goes on from there, with everything beside it. */
	r = w.Do({1, command(Road(RoadKind::Country, p + Vec2{500, 0}, p + Vec2{850, 40}), mixed, b)}, Threads);
	int open = 0;
	for (const NodePtr &n : w.Net()->nodes) if (n && n->edges.size() == 1 && w.Net()->GetEdge(n->edges[0])->owner == 1) open++;
	Check(r.ok && open == 8 && Healthy(w, why), "the next part goes on with all layers " + r.message + why, open);
	/* From the side of a road the layers begin a little further on. */
	Design green = OwnDesigns()[0];
	r = w.Do({1, command(Road(RoadKind::Street, p + Vec2{250, 0}, p + Vec2{250, -200}), green, b)}, Threads);
	Check(r.ok && b.rows.size() == 2 && b.rows[0].cut_a > 8000 && b.rows[0].cut_b == 0 && Healthy(w, why), "layers beside a side street " + r.message + why, b.rows.empty() ? 0 : b.rows[0].cut_a);
	/* Too tight on the inner side, and too much. */
	const uint64_t now = Undone(w);
	Design far;
	Layer grass; grass.wide = 25000;
	Layer road = path; road.road = RoadKind::Avenue;
	far.left = {grass, road}; far.right = far.left;
	Draft tight = Road(RoadKind::Street, p + Vec2{0, 300}, p + Vec2{45, 330});
	tight.has_dir = true; tight.dx = Mm(p.x + 100); tight.dy = Mm(p.y + 300);
	r = w.Do({1, command(tight, far, b)}, Threads);
	Check(!r.ok && !r.message.empty() && Undone(w) == now, "nothing is built when one layer is not possible: " + r.message);
	far.left.assign(3, grass);
	command(wide, far, b);
	Check(!b.problem.empty(), "layers are at most 60 m away");
	/* Nonsense from another computer. */
	Build odd{Road(RoadKind::Street, p + Vec2{0, 300}, p + Vec2{200, 300})};
	odd.rows = {{int32_t(-2147483647 - 1), 5000}};
	Check(!w.Do({1, odd}, Threads).ok && Undone(w) == now, "a row far away is refused");
	odd.rows = {{9000, 5000, TreeKind::Mix, -5, 2147483647}};
	Check(w.Do({1, odd}, Threads).ok, "a row without length does nothing");
}

/** Building plots: the town fills them, in the strip and nowhere before it. */
static void TestPlots()
{
	NewGame game = Rich(4);
	game.settings[Setting::Creative] = 1;
	World w(game, Threads);
	std::string why;
	LayerPlan beside;
	Draft line;
	Build c;
	uint32_t town = 0;
	const Design *design = nullptr;
	for (const Design &d : OwnDesigns()) if (d.name == "Garden street") design = &d;
	for (const auto &[id, t] : w.Cities()->list) {
		if (t.people < 500) continue;
		for (int k = 0; k < 24 && !town; k++) {
			const Vec2 out{Cos(k * PI / 12), Sin(k * PI / 12)}, m = t.Centre() + out * (t.Radius() * 1.12 + 150);
			bool dry = true;
			for (int j = -4; j <= 4; j++) for (int i = -9; i <= 9; i++) { const Vec2 q = m + out.Left() * (20 * i) + out * (12 * j); const double z = w.land.Height(q.x, q.y); dry &= z > 2 && w.land.Water(q.x, q.y, z) == Terrain::NO_WATER; }
			if (!dry) continue;
			line = Road(RoadKind::Street, m - out.Left() * 170, m + out.Left() * 170);
			beside = LayOut(*w.Net(), MakePlan(w.land, *w.Net(), *w.Houses(), line, w.Around().get()), *design);
			c = {line, beside.more, beside.rows, beside.walls, beside.plots};
			const World::Preview look = w.Try(c);
			if (beside.problem.empty() && look.problem.empty() && look.plots.size() >= 4) town = id;
		}
		if (town) break;
	}
	Check(town != 0 && beside.plots.size() == 2, "there is a place for plots at the edge of a town", town);
	const uint64_t before = Undone(w);
	const size_t had = w.Cities()->districts.size();
	Result r = w.Do({1, c}, Threads);
	Check(r.ok && w.Cities()->districts.size() > had, "a street with plots " + r.message, double(w.Cities()->districts.size()));
	w.Do({1, Undo{}}, Threads);
	Check(w.Cities()->districts.size() == had && Undone(w) == before, "one undo takes the plots back too");
	w.Do({1, Redo{}}, Threads);
	Check(w.Cities()->districts.size() > had, "and Redo makes them again");
	/* The town fills them, also without another street to it. */
	auto look = [&](int &in, int &loose, int &work) {
		in = loose = work = 0;
		const Vec2 a{line.ax / 1000.0, line.ay / 1000.0}, b{line.bx / 1000.0, line.by / 1000.0}, m = (a + b) * 0.5;
		const Vec2 along = (b - a) * (1 / (b - a).Length());
		for (const BuildingPtr &o : w.Cities()->buildings.Near(m - Vec2{260, 260}, m + Vec2{260, 260})) {
			const Vec2 at = o->p.XY() - m;
			if (std::abs(at.Dot(along)) > 140 || std::abs(at.Cross(along)) > 48) continue;
			bool whole = false;
			for (const District &d : w.Cities()->districts) {
				if (!d.plots || !d.Has(o->p.XY())) continue;
				whole = true;
				for (int j = -1; j <= 1; j += 2) for (int i = -1; i <= 1; i += 2) whole &= d.Has(o->p.XY() + o->Front().Left() * ((o->width / 2.0 - 1) * i) + o->Front() * ((o->depth / 2.0 - 1) * j));
			}
			(whole ? in : loose)++;
			work += SpecOf(o->kind).homes == 0;
		}
	};
	int in = 0, loose = 0, work = 0;
	look(in, loose, work);
	Check(in == 0 && loose == 0, "nobody lives there yet", in + loose);
	r = w.Do({1, GrowTown{town, 60}}, Threads);
	look(in, loose, work);
	Check(r.ok && in >= 12, "the town builds on the plots first", in);
	Check(loose == 0 && work == 0, "in the strip behind the trees, and only homes there", loose + work);
	Check(Healthy(w, why) && Copied(w, why), "saved and loaded " + why);
}

int main(int count, char **words)
{
	struct Part { const char *name; std::function<void()> run; } parts[] = {{"crossings", TestCrossings}, {"kinds", TestKinds}, {"rails", TestRails}, {"sharp", TestSharp}, {"highway", TestHighway}, {"halves", TestHalves}, {"change", TestChange}, {"layers", TestLayers}, {"plots", TestPlots}, {"wild1", [] { TestWild(1); }}, {"wild2", [] { TestWild(2); }}, {"wild3", [] { TestWild(6); }}, {"same", TestSame}};
	for (const Part &p : parts) if (count < 2 || !std::strcmp(words[1], p.name)) p.run();
	std::printf("%d failed\n", failures);
	return failures != 0;
}
