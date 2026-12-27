// Tests for ships and water.
#include "rv/water.h"
#include "rv/tuning.h"
#include "common.h"
#include <cstring>

using namespace rv;

static std::shared_ptr<const MapPlan> MapOf(uint32_t seed, int size = 8, uint8_t sea = 35)
{
	MapChoices c;
	c.seed = seed; c.width = c.depth = size; c.sea = sea; c.rivers = Amount::Many;
	return MapPlan::Make(c, Threads);
}
struct Coast {
	std::shared_ptr<const MapPlan> map;
	Terrain land;
	std::shared_ptr<Network> net = std::make_shared<Network>();
	std::vector<House> houses;
	std::vector<TownSpot> towns;
	explicit Coast(uint32_t seed, int size = 8) : map(MapOf(seed, size)), land(map) {}
	Place Here() const { return {&land, *net, houses, towns, map.get()}; }
};
static constexpr ShipSize BOAT{12, 50, 50}, COASTER{35, 110, 150}, LARGE{80, 240, 320};

static void TestChart()
{
	Coast t(3);
	double begin = Now();
	ChartPtr chart = Chart::Make(t.Here(), t.land.Reach(), Threads);
	std::printf("      a chart of 8 km takes %.0f ms\n", Now() - begin);
	/* What it says is true. */
	Random r{5};
	int wrong = 0, wet = 0;
	for (int i = 0; i < 20000; i++) {
		const int n = int(r.Below(uint32_t(chart->depth.size())));
		if (!chart->depth[size_t(n)]) continue;
		wet++;
		const Vec2 p = chart->PointOf(n);
		wrong += !t.Here().Wet(p) || chart->Depth(p) > t.land.Water(p.x, p.y, t.land.Height(p.x, p.y)) - t.land.Height(p.x, p.y) + 0.001;
	}
	Check(wet > 2000 && wrong == 0, "depths are those of the water", wet);
	size_t before = 0;
	for (ShipSize s : {BOAT, COASTER, LARGE}) {
		begin = Now();
		const SeaPtr sea = Sea::Make(chart, s);
		size_t open = 0;
		for (uint8_t x : sea->room) open += x > 0;
		std::printf("      %.1f m deep and %.0f m wide: %.1f%% of the map, in %.1f ms\n", s.draught / 10.0, s.beam / 10.0, 100.0 * double(open) / double(sea->room.size()), Now() - begin);
		Check(open > 0 && (!before || open < before), "larger ships have less water", double(open));
		before = open;
	}
	/* Land that rises in the sea closes it, and the chart follows. */
	const SeaPtr sea = Sea::Make(chart, COASTER);
	int at = -1;
	for (size_t i = 0; i < sea->room.size() && at < 0; i++) if (sea->room[i] == tune::SEA_ROOM && chart->depth[i] < 80) at = int(i);
	Check(at >= 0, "a place in shallow sea");
	const Vec2 p = chart->PointOf(at);
	std::vector<LandChange> log;
	for (int k = 0; k < 40; k++) t.land.Apply(Brush::Raise, p.x, p.y, 60, 1, 1, 0, Threads, log);
	std::vector<Chart::Area> areas;
	for (const LandChange &c : log) { const LandRect q = TileRect(c.tile); areas.push_back({{double(q.x0), double(q.y0)}, {double(q.x1), double(q.y1)}}); }
	const ChartPtr next = chart->Changed(t.Here(), areas);
	Check(next && next->Depth(p) == 0, "an island rises", next ? next->Depth(p) : -1);
	Check(next && *next == *Chart::Make(t.Here(), t.land.Reach(), Threads), "a change gives the same as a new chart");
	Check(!next || !next->Changed(t.Here(), areas), "and nothing when nothing changed");
	/* A bridge. */
	int low = -1;
	for (size_t i = 0; i < sea->room.size() && low < 0; i++) if (sea->room[i] == tune::SEA_ROOM && int(i) != at && (chart->PointOf(int(i)) - p).Length() > 500) low = int(i);
	const Vec2 q = chart->PointOf(low);
	const Path path = Path::Straight(q - Vec2{40, 0}, q + Vec2{40, 0});
	const int count = 41;
	t.net->AddEdge(Kind::Road, t.net->AddNode({q.x - 40, q.y, 9}), t.net->AddNode({q.x + 40, q.y, 9}), path, std::vector<double>(count, 9), std::vector<uint8_t>(count, 1));
	const ChartPtr under = next->Changed(t.Here(), {{q - Vec2{50, 20}, q + Vec2{50, 20}}});
	Check(under && under->head[size_t(low)] == 15, "7.5 m under a bridge", under ? under->head[size_t(low)] / 2.0 : -1);
	Check(under && Sea::Make(under, BOAT)->Open(q) && !Sea::Make(under, COASTER)->Open(q), "a small boat fits under it, a coaster does not");
}

static void TestWays()
{
	for (int size : {8, 32}) {
		Coast t(4, size);
		double begin = Now();
		const ChartPtr chart = Chart::Make(t.Here(), t.land.Reach(), Threads);
		std::printf("      a chart of %d km: %.0f ms", size, Now() - begin);
		begin = Now();
		const SeaPtr sea = Sea::Make(chart, BOAT);
		std::printf(", for one size %.0f ms\n", Now() - begin);
		std::vector<int> open;
		for (size_t i = 0; i < sea->room.size(); i++) if (sea->room[i]) open.push_back(int(i));
		Random r{9};
		int found = 0, none = 0, bad = 0;
		double most = 0, sum = 0, longest = 0, detour = 0;
		int64_t looked = 0;
		for (int k = 0; k < (size == 8 ? 300 : 60); k++) {
			const Vec2 a = chart->PointOf(open[r.Below(uint32_t(open.size()))]);
			const Vec2 b = chart->PointOf(open[r.Below(uint32_t(open.size()))]);
			begin = Now();
			const SeaWay w = FindWay(*sea, a, b);
			const double ms = Now() - begin;
			most = std::max(most, ms); sum += ms; looked += w.looked;
			if (w.ok != (sea->PartAt(a) == sea->PartAt(b))) bad++;
			if (!w.ok) { none++; continue; }
			found++;
			for (size_t i = 1; i < w.points.size(); i++) bad += !sea->Straight(w.points[i - 1], w.points[i]);
			bad += w.points.front().x != a.x || w.points.back().y != b.y;
			longest = std::max(longest, w.length);
			if ((b - a).Length() > 500) detour = std::max(detour, w.length / (b - a).Length());
		}
		std::printf("      %d ways, %d not connected, longest %.1f km, %.2f ms each, at most %.1f ms, %lld points each\n", found, none, longest / 1000, sum / (found + none), most, (long long)(looked / (found + none)));
		Check(found > 30 && bad == 0, "ways over water", bad);
	}
}

int main(int argc, char **argv)
{
	struct Part { const char *name; void (*run)(); } parts[] = {{"chart", TestChart}, {"ways", TestWays}};
	for (const Part &p : parts) if (argc < 2 || !std::strcmp(argv[1], p.name)) p.run();
	std::printf(failures ? "%d FAILED\n" : "All good.\n", failures);
	return failures != 0;
}
