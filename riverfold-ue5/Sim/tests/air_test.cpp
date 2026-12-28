// Tests for airports and aircraft.
#include "rv/airfield.h"
#include "rv/bays.h"
#include "rv/tuning.h"
#include "common.h"
#include <cstring>

using namespace rv;

static std::shared_ptr<const MapPlan> MapOf(uint32_t seed, bool flat, int size = 8)
{
	MapChoices c;
	c.seed = seed; c.width = c.depth = size; c.empty = flat;
	return MapPlan::Make(c, Threads);
}
struct Country {
	std::shared_ptr<const MapPlan> map;
	Terrain land;
	std::shared_ptr<Network> net = std::make_shared<Network>();
	std::vector<House> houses;
	std::vector<TownSpot> towns;
	explicit Country(uint32_t seed, bool flat, int size = 8) : map(MapOf(seed, flat, size)), land(map) {}
	Place Here() const { return {&land, *net, houses, towns, map.get()}; }
	Area All() const { const Vec2 r = land.Reach(); return {-r.x, -r.y, r.x, r.y}; }
};
static StationDraft Draw(int size, Vec2 p, Vec2 dir, bool mirror = false)
{
	StationDraft d;
	d.kind = StopKind::Air; d.bays = uint8_t(size); d.ax = Mm(p.x); d.ay = Mm(p.y); d.dx = Mm(p.x + dir.x * 100); d.dy = Mm(p.y + dir.y * 100); d.has_dir = true; d.other_side = mirror; d.join = JOIN_NONE;
	return d;
}

/** The lanes of every airport that is possible. */
static void TestLanes()
{
	int plans = 0, broken = 0, bent = 0, outside = 0, ways = 0, none = 0;
	for (int size = 1; size <= FIELDS; size++) {
		const FieldSpec &f = FieldOf(size);
		for (int stands = 1; stands <= f.most_stands; stands++) for (int hangars = f.length > 0 ? 1 : f.hangars; hangars <= f.most_hangars; hangars++) for (int runways = f.length > 0; runways <= f.most_runways; runways++) for (double length : {f.length, f.most_length}) for (bool mirror : {false, true}) {
			Slab s;
			s.id = 1; s.bays = uint8_t(stands);
			s.field = {uint8_t(size), uint8_t(stands), uint8_t(hangars), uint8_t(runways), int32_t(length), mirror};
			s.line = {{0, 0}, {600, 800}}; s.width = 100;
			const FieldPtr p = PlanOf(s);
			if (!p) { none++; continue; }
			plans++;
			auto follow = [&](const std::vector<int> &way) {
				ways++;
				for (size_t i = 0; i < way.size(); i++) {
					if (way[i] < 0) { broken++; continue; }
					const auto &l = p->links[size_t(way[i])];
					if (l.line.size() < 2 || l.Length() < 1) { broken++; continue; }
					if (!i) continue;
					const auto &k = p->links[size_t(way[i - 1])];
					if (k.line.size() < 2) continue;
					broken += (k.line.back() - l.line.front()).Length() > 0.01;
					bent += (k.line.back() - k.line[k.line.size() - 2]).Unit().Dot((l.line[1] - l.line[0]).Unit()) < 0.98;
				}
			};
			for (int q = 0; q < stands + hangars; q++) {
				for (int r = 0; r < runways; r++) for (size_t k = 0; k < p->exits.size(); k++) follow(p->FromRunway(r, int(k), q));
				if (runways) follow(p->ToRunway(q));
				for (int o = 0; o < stands + hangars; o++) if (o != q && (runways || o > q)) follow(p->Between(q, o));
			}
			if (runways) { broken += p->exits.empty() || p->leave < 0 || p->back > p->leave || p->leave >= int(p->outer.size()); outside += p->exits.size() < 2 && size > 1; }
		}
	}
	Check(plans > 400 && none == 0, "all sizes have a plan", none);
	Check(broken == 0, "all ways are without a gap", broken);
	Check(bent == 0, "and without a corner", bent);
	std::printf("      %d airports, %d ways, %d large ones with one exit only\n", plans, ways, outside);
	for (int size = 1; size <= FIELDS; size++) { Country t(1, true); const StationPlan p = PlanStation(t.Here(), std::make_shared<const Layout>(), 1, Draw(size, {0, 0}, {1, 0}), t.All()); Check(p.ok, std::string(FieldOf(size).name) + " " + p.problem); if (p.ok) { const Slab &s = p.layout->slabs.begin()->second; const FieldPtr f = PlanOf(s); std::printf("      %s: %.0f x %.0f m, %zu lanes, %zu exits, %d in the circle, %lld thousand\n", FieldOf(size).name, s.Length(), s.width, f->links.size(), f->exits.size(), f->ring, (long long)(p.cost / 100000)); } }
}

/** Airports on real land, and what stands in their way. */
static void TestPlaces()
{
	const auto none = std::make_shared<const Layout>();
	for (uint32_t seed : {2u, 5u}) {
		Country t(seed, false);
		Random r{7};
		for (int size : {1, 2, 3, 4, 5}) {
			int built = 0;
			double most = 0, sum = 0;
			std::map<std::string, int> why;
			int64_t cost = 0;
			for (int k = 0; k < 400; k++) {
				const double x = r.Below(7000) - 3500.0;
				const double y = r.Below(7000) - 3500.0;
				const double turn = r.Below(628) / 100.0;
				const double begin = Now();
				const StationPlan p = PlanStation(t.Here(), none, 1, Draw(size, {x, y}, {Cos(turn), Sin(turn)}, k % 2), t.All());
				const double ms = Now() - begin;
				most = std::max(most, ms); sum += ms;
				if (p.ok) { built++; cost += p.cost; } else { std::string s = p.problem; for (char &c : s) if (c >= '0' && c <= '9') c = '#'; why[s]++; }
			}
			std::printf("      map %u, %s: %d of 400 places, %.1f ms each, at most %.1f, about %lld thousand\n", seed, FieldOf(size).name, built, sum / 400, most, (long long)(built ? cost / built / 100000 : 0));
			if (size == 4) for (auto &[s, n] : why) std::printf("         %3d %s\n", n, s.c_str());
			Check(built >= (size == 4 ? 1 : size == 3 ? 2 : 10), "there are places for it", built);
		}
	}
	/* Growing, noise, and removing. */
	Country t(1, true);
	const Area all = t.All();
	StationPlan p = PlanStation(t.Here(), none, 1, Draw(2, {0, 0}, {0.6, 0.8}), all);
	Check(p.ok, "a town airport " + p.problem);
	if (!p.ok) return;
	const LayoutPtr one = p.layout;
	Place here = t.Here();
	here.layout = one.get();
	StationDraft d = Draw(2, {0, 0}, {1, 0});
	d.along = true;
	Check(!PlanStation(here, one, 1, d, all).ok, "a change that changes nothing");
	d.field.stands = 6; d.field.hangars = 2;
	Check(!PlanStation(here, one, 2, d, all).ok, "somebody else's airport");
	StationPlan q = PlanStation(here, one, 1, d, all);
	Check(q.ok && q.layout->berths.size() == 6 && q.station == p.station, "two more stands and a hangar " + q.problem, double(q.cost) / 100);
	bool same = q.ok;
	if (q.ok) for (auto &[id, b] : one->berths) same &= q.layout->berths.contains(id) && (q.layout->berths.at(id).line[0] - b.line[0]).Length() < 0.01;
	Check(same, "the old stands stay where they are");
	d.field.runways = 2; d.field.length = 1050;
	q = PlanStation(here, one, 1, d, all);
	Check(q.ok, "a second runway, and longer " + q.problem, double(q.cost) / 100);
	if (q.ok) Check((PlanOf(q.layout->slabs.begin()->second)->start - PlanOf(one->slabs.begin()->second)->start).Length() < 0.01, "from the same place");
	d.field = {}; d.field.stands = 2;
	Check(!PlanStation(here, one, 1, d, all).ok, "it cannot shrink");
	const StationPlan gone = PlanRemoval(one, 1, {0, 0});
	Check(gone.ok && gone.layout->berths.empty() && gone.layout->slabs.empty(), "it can be removed", double(gone.cost) / 100);

	/* A town. */
	t.towns = {{1, "Oakham", {2500, 0}, 500, 4000}};
	const StationPlan loud = PlanStation(t.Here(), none, 1, Draw(3, {2500, 450}, {1, 0}), all);
	std::printf("      %s\n", loud.problem.c_str());
	Check(!loud.ok && loud.problem.find("Too loud") == 0, "too loud beside a town");
	double out = 0;
	for (double y = 450; y < 3400 && !out; y += 50) if (PlanStation(t.Here(), none, 1, Draw(3, {2500, y}, {1, 0}), all).ok) out = y;
	Check(out > 0, "allowed further out", out);
	auto rule = std::make_shared<Layout>();
	rule->airport_rule = 2; rule->airports_most = 1;
	const StationPlan first = PlanStation(t.Here(), rule, 1, Draw(1, {2500, 900}, {1, 0}), all);
	Check(first.ok, "a fixed number: the first one " + first.problem);
	if (first.ok) { Place now = t.Here(); now.layout = first.layout.get(); const StationPlan second = PlanStation(now, first.layout, 2, Draw(1, {2500, -900}, {1, 0}), all); Check(!second.ok, second.problem); }
	/* Free air. */
	t.houses.push_back({});
	t.houses.back().p = {0, 560, 0};
	t.houses.back().size = 1;
	const double z = t.Here().Height({0, 560});
	t.houses.back().p.z = z + 20;
	t.towns.clear();
	const StationPlan low = PlanStation(t.Here(), none, 1, Draw(1, {-94, 0}, {0, 1}), all);
	std::printf("      %s\n", low.ok ? "ok" : low.problem.c_str());
	Check(FreeAbove(*one, PlanOf(one->slabs.begin()->second)->At(-400, 0)) < 1000 && FreeAbove(*one, PlanOf(one->slabs.begin()->second)->At(100, 0)) < 1000 && FreeAbove(*one, {3000, -3000}) > 1000, "the free air above the ends");
}

int main(int count, char **args)
{
	const std::string part = count > 1 ? args[1] : "";
	auto run = [&](const char *name, void (*test)()) { if (part.empty() || part == name) { std::printf("%s\n", name); test(); } };
	run("lanes", TestLanes);
	run("places", TestPlaces);
	std::printf(failures ? "%d FAILED\n" : "All good.\n", failures);
	return failures != 0;
}
