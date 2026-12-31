// Tests for walking to stations: water, bridges, tracks and entrances.
#include "rv/walk.h"
#include "rv/tuning.h"
#include "rv/water.h"
#include "common.h"

struct Shore : Outside {
	std::shared_ptr<const MapPlan> map;
	Terrain land;
	std::shared_ptr<Network> net = std::make_shared<Network>();
	std::vector<House> houses;
	std::vector<TownSpot> towns;
	ChartPtr chart;
	Economy e;
	Stations st{2};
	static std::shared_ptr<const MapPlan> MapOf(bool flat) { MapChoices c; c.seed = 3; c.width = c.depth = 8; c.empty = flat; c.rivers = Amount::Many; return MapPlan::Make(c, Threads); }
	explicit Shore(bool flat) : map(MapOf(flat)), land(map), e(1, Settings{}, Area{})
	{
		chart = Chart::Make({&land, *net, houses, towns, map.get()}, land.Reach(), Threads);
		e.Do(1, StartCompany{}, *this); e.Do(2, StartCompany{}, *this);
	}
	Place Here() const override { Place p{&land, *net, houses, towns, map.get()}; p.chart = chart.get(); return p; }
	Area All() const { const Vec2 r = land.Reach(); return {-r.x, -r.y, r.x, r.y}; }
	bool Dry(Vec2 p) const { return chart->Depth(p) == 0 && !Here().Wet(p); }
	uint32_t Stop(Vec2 a, Vec2 b, StopKind kind)
	{
		auto l = std::make_shared<Layout>(*st.Plan());
		Berth x;
		x.id = l->next++; x.station = l->next_station++; x.kind = kind; x.to = (b - a).Length(); x.line = {a, (a + b) * 0.5, b};
		l->berths[x.id] = x; l->owners[x.station] = 1;
		st.SetLayout(l, e, Here());
		return x.station;
	}
	Walk From(uint32_t station, Barrier barrier, const Layout *layout = nullptr) const
	{
		const Layout &l = layout ? *layout : *st.Plan();
		std::vector<const Berth *> mine;
		for (auto &[id, b] : l.berths) if (b.station == station) mine.push_back(&b);
		return Walk(Here(), l, mine, barrier);
	}
};

static uint32_t Road(Network &net, Vec2 a, Vec2 b, double z, bool bridge)
{
	const Path p = Path::Straight(a, b);
	const int n = std::max(3, int(p.length / 2) + 1);
	return net.AddEdge(Kind::Road, net.AddNode({a.x, a.y, z}), net.AddNode({b.x, b.y, z}), p, std::vector<double>(size_t(n), z), std::vector<uint8_t>(size_t(n), uint8_t(bridge ? Bed::Bridge : Bed::Ground)));
}

static void TestRiver()
{
	Shore t(false);
	/* A river, with dry land on both sides. */
	Vec2 near, far, out;
	for (int i = 0; i < int(t.chart->depth.size()) && out.Length() == 0; i++) {
		const Vec2 m = t.chart->PointOf(i);
		if (!t.chart->depth[size_t(i)] || std::abs(m.x) > 3000 || std::abs(m.y) > 3000) continue;
		bool good = true;
		for (double y = -320; y <= 320 && good; y += 10) { double wide = 0; for (double x = -140; x <= 140; x += 10) wide += t.chart->Depth(m + Vec2{x, y}) > 0 ? 10 : 0; good = wide >= 30 && (std::abs(y) > 100 || (t.Dry(m + Vec2{-140, y}) && t.Dry(m + Vec2{140, y}))); }
		if (good) { near = m - Vec2{140, 0}; far = m + Vec2{140, 0}; out = {1, 0}; }
	}
	Check(out.Length() > 0, "a river with two banks");
	if (out.Length() == 0) return;
	const uint32_t s = t.Stop(near - Vec2{0, 80}, near + Vec2{0, 80}, StopKind::Rail);
	Check(t.From(s, Barrier::None).Reaches(far, Cargo::People) && !t.From(s, Barrier::Water).Reaches(far, Cargo::People), "people don't walk through a river");
	Check(t.From(s, Barrier::Water).Reaches(near - Vec2{60, 0}, Cargo::People), "but on their own side they come");
	/* The rules use it. */
	t.towns.push_back({1, "Bankside", near, 300, 1000});
	for (int i = 0; i < 20; i++) { House h{}; h.size = 1; h.p = {far.x + 20, far.y - 100 + i * 10, 5}; t.houses.push_back(h); h.p.x = near.x - 40; t.houses.push_back(h); }
	int32_t homes[2];
	for (int k = 0; k < 2; k++) { t.e.settings[Setting::Walking] = k; for (int i = 0; i < 3; i++) t.st.Step(t.e, t.Here()); homes[k] = t.st.all.at(s).homes; }
	Check(homes[1] > 0 && homes[0] == 2 * homes[1], "so only half of the houses belong to the station", homes[1]);
	Road(*t.net, near + Vec2{20, 0}, far - Vec2{0, 0}, 20, true);
	const Walk over = t.From(s, Barrier::Water);
	Check(over.Reaches(far, Cargo::People), "a bridge changes that", over.Metres(far));
	double begin = Now();
	for (int i = 0; i < 200; i++) (void)t.From(s, Barrier::Water).Metres(far);
	const double took = (Now() - begin) / 200;
	Check(took < 3, "ms for one station", took);
}

static void TestDoors()
{
	Shore t(true);
	StationDraft d;
	d.ax = 0; d.ay = 0; d.bx = Mm(200); d.by = 0; d.tracks = 3; d.join = JOIN_NONE;
	const StationPlan p = PlanStation(t.Here(), t.st.Plan(), 1, d, t.All());
	Check(p.ok, "a station with three tracks " + p.problem);
	if (!p.ok) return;
	*t.net = *p.after;
	t.st.SetLayout(p.layout, t.e, t.Here());
	const Slab *hall = nullptr;
	for (auto &[id, s] : t.st.Plan()->slabs) if (s.hall >= 0) hall = &s;
	Check(hall != nullptr, "with a building");
	if (!hall) return;
	/* Long lines on both sides, so that nobody walks around the end. */
	std::vector<double> rows;
	for (const EdgePtr &e : std::vector<EdgePtr>(t.net->edges.begin(), t.net->edges.end())) if (e) rows.push_back(e->line[0].y);
	for (double y : rows) for (double x : {-800.0, 200.0}) { const Path way = Path::Straight({x, y}, {x + (x < 0 ? 800 : 700), y}); const int n = int(way.length / 2) + 1; const double z = hall->z; t.net->AddEdge(Kind::Track, t.net->AddNode({x, y, z}), t.net->AddNode({x + way.length, y, z}), way, std::vector<double>(size_t(n), z), std::vector<uint8_t>(size_t(n), 0)); }
	const Vec2 front = hall->HallFront(), here = hall->HallAt().XY() + front * 100, there = hall->HallAt().XY() - front * 150;
	const Vec2 mouse = hall->HallAt().XY() - front * 60;
	Check(t.From(p.station, Barrier::Water).Reaches(there, Cargo::People), "with the usual setting both sides are served");
	Check(t.From(p.station, Barrier::Tracks).Reaches(here, Cargo::People) && !t.From(p.station, Barrier::Tracks).Reaches(there, Cargo::People), "with the strict one only the side of the building");
	StationDraft q;
	q.door = true; q.ax = Mm(mouse.x); q.ay = Mm(mouse.y);
	Place place = t.Here();
	place.layout = t.st.Plan().get();
	Check(!PlanStation(place, t.st.Plan(), 2, q, t.All()).ok, "nobody builds an entrance for a rival");
	StationDraft same = q;
	same.ax = Mm((hall->HallAt().XY() + front * 20).x); same.ay = Mm((hall->HallAt().XY() + front * 20).y);
	Check(!PlanStation(place, t.st.Plan(), 1, same, t.All()).ok, "none beside the building: " + PlanStation(place, t.st.Plan(), 1, same, t.All()).problem);
	const LayoutPtr before = t.st.Plan();
	const StationPlan door = PlanStation(place, before, 1, q, t.All());
	Check(door.ok, "a second entrance on the other side " + door.problem, double(door.cost) / 100);
	if (!door.ok) return;
	Check(t.From(p.station, Barrier::Tracks, door.layout.get()).Reaches(there, Cargo::People), "brings the houses there within reach");
	Vec2 at;
	for (auto &[id, s] : door.layout->slabs) if (s.door >= 0) at = s.DoorAt().XY();
	double close = 1e9;
	for (const EdgePtr &e : t.net->edges) if (e) for (Vec2 x : e->line) close = std::min(close, (x - at).Length());
	Check((at - hall->HallAt().XY()).Dot(front) < -20 && close >= 5, "it stands clear of the tracks", close);
	Check(!PlanStation(place, door.layout, 1, q, t.All()).ok, "one is enough");
	const LayoutPtr back = LayoutWithout(door.layout, *before, *door.layout);
	bool gone = back != nullptr;
	if (back) for (auto &[id, s] : back->slabs) gone &= s.door < 0;
	Check(gone, "undo takes it away");
	t.st.SetLayout(door.layout, t.e, t.Here());
	Stations copy(0);
	Check(copy.Restore(t.st.Save()) && copy.Digest() == t.st.Digest(), "it is saved");
	/* A level crossing also leads to the other side. */
	const uint32_t r = Road(*t.net, {150, -200}, {150, 200}, hall->z, false);
	auto edge = std::make_shared<Edge>(*t.net->GetEdge(r));
	for (double y : rows) edge->crossings.push_back(y + 200);
	std::sort(edge->crossings.begin(), edge->crossings.end());
	t.net->edges.Change(r) = edge;
	const Walk around = t.From(p.station, Barrier::Tracks, before.get());
	Check(around.Reaches({150, there.y}, Cargo::People), "so does a level crossing", around.Metres({150, there.y}));
}

int main(int argc, char **argv)
{
	const std::string part = argc > 1 ? argv[1] : "";
	if (part.empty() || part == "river") TestRiver();
	if (part.empty() || part == "doors") TestDoors();
	std::printf(failures ? "%d FAILED\n" : "All good.\n", failures);
	return failures != 0;
}
