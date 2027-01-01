// Riverfold: checks of airports in a whole game. sky_test PART runs one part. air_test checks them alone.
#include "common.h"
#include "rv/airfield.h"
#include "rv/bays.h"
#include "rv/planes.h"
#include "rv/save.h"

static World NewWorld(uint32_t seed, int size, int32_t year = 1950)
{
	MapChoices c;
	c.rules = LandRules();
	c.seed = seed; c.width = c.depth = size;
	NewGame g;
	g.map = MapPlan::Make(c, Threads);
	g.settings[Setting::Creative] = 1; g.settings[Setting::FirstYear] = year;
	return World(g, Threads);
}
static void Run(World &w, int steps) { const Parallel p = Threads; for (int i = 0; i < steps; i++) { w.Step(&p); w.changed.clear(); } }
static Command Airfield(int size, Vec2 p, Vec2 dir, uint8_t company = 1)
{
	StationDraft d;
	d.kind = StopKind::Air; d.bays = uint8_t(size); d.ax = Mm(p.x); d.ay = Mm(p.y); d.dx = Mm(p.x + dir.x * 100); d.dy = Mm(p.y + dir.y * 100); d.has_dir = true; d.join = JOIN_NONE;
	return {company, BuildStation{d}, company};
}
/** The land, what stands on it, and the money. */
static uint64_t Undone(const World &w)
{
	Hasher h;
	h(w.Stops()->Plan()->berths, w.Stops()->Plan()->slabs, w.Stops()->Plan()->owners);
	h.Add(w.land.Digest()); h.Add(w.Trees()->Digest()); h.Add(uint64_t(w.Money()->companies.at(1).cash));
	return h.hash;
}
/** The first airport. Oil rigs have slabs as well. */
static const Slab *First(const World &w) { for (auto &[id, s] : w.Stops()->Plan()->slabs) if (s.field.size) return &s; return nullptr; }
/** An airport somewhere. */
static Result Somewhere(World &w, int size, Random &r, Vec2 &p, int tries = 3000)
{
	const Vec2 half = w.land.Reach();
	Result out;
	for (int k = 0; k < tries && !out.ok; k++) {
		const double x = r.Below(uint32_t(2 * half.x)) - half.x;
		const double y = r.Below(uint32_t(2 * half.y)) - half.y;
		const double turn = r.Below(6283) / 1000.0;
		p = {x, y};
		out = w.Do(Airfield(size, p, {Cos(turn), Sin(turn)}), Threads);
	}
	return out;
}

/** Helicopters on the roof of a headquarters, which can move. */
static void TestRoof()
{
	World w = NewWorld(5, 8, 1990);
	std::string why;
	Random r{4};
	auto settle = [&] {
		Result out;
		for (int k = 0; k < 3000 && !out.ok; k++) {
			const int32_t x = int32_t(r.Below(6000000)) - 3000000;
			const int32_t y = int32_t(r.Below(6000000)) - 3000000;
			out = w.Do({1, EconomyCommand{PlaceHead{x, y, 0}}}, Threads);
		}
		return out;
	};
	StationDraft d;
	d.roof = true; d.join = JOIN_NONE; d.kind = StopKind::Air;
	Check(!w.Do({1, BuildStation{d}}, Threads).ok, "no roof without a headquarters");
	Check(settle().ok, "a headquarters");
	Result roof;
	for (int k = 0; k < 60 && !roof.ok; k++) {
		if (k) settle();
		d.ax = w.Money()->companies.at(1).head.x; d.ay = w.Money()->companies.at(1).head.y;
		roof = w.Do({1, BuildStation{d}}, Threads);
	}
	auto roofs = [&] { int n = 0; for (auto &[id, s] : w.Stops()->Plan()->slabs) n += s.roof != 0; return n; };
	Check(roof.ok && roofs() == 1 && Healthy(w, why), "a landing on its roof " + roof.message + why);
	Check(settle().ok && roofs() == 0 && Healthy(w, why), "it goes when the headquarters moves " + why, roofs());
	w.Do({1, Undo{}}, Threads);
	for (int k = 0; k < 200; k++) w.Step();
	Check(roofs() == 0 && Healthy(w, why), "undo doesn't bring back a roof in the air " + why, roofs());
	auto copy = Unpack(Pack(*w.Freeze(), {}, 1, Threads), Threads, why, {}, w.Map());
	Check(copy && copy->Digest() == w.Digest(), "saved and loaded " + why);
}

static void TestField()
{
	World w = NewWorld(5, 8);
	std::string why;
	Random r{3};
	/* A hill before the runway that is a little too high: then the airport lies higher than its ground on average. */
	int fits = 0, raised = 0, low_ones = 0;
	for (int k = 0; k < 600; k++) {
		FieldWish wish;
		wish.p = {double(r.Below(7000)) - 3500, double(r.Below(7000)) - 3500}; wish.dir = {Cos(k), Sin(k)}; wish.field.size = 1;
		const FieldGround g = GroundFor(w.Here(), nullptr, wish);
		if (!g.problem.empty()) continue;
		fits++;
		const FieldPtr field = PlanOf(g.slab);
		double sum = 0, over = -1e9;
		int n = 0;
		for (size_t i = 0; i < g.slab.line.size(); i += 5) for (double y = -0.45; y <= 0.45; y += 0.1) { const Vec2 q = g.slab.line[i] + field->aside * (g.slab.width * y); sum += w.land.Height(q.x, q.y); n++; }
		for (double d = 200; d <= tune::FREE_FAR; d += 25) for (double x : {-d, g.slab.field.length + d}) { const Vec2 q = field->At(x, 0); over = std::max(over, w.land.Height(q.x, q.y) - tune::FREE_LOW - d * tune::FREE_RISE); }
		raised += g.slab.z > sum / n + 1;
		low_ones += over > g.slab.z + 0.5;
	}
	Check(raised > 0 && low_ones == 0, "an airport lies higher when a hill stands before its runway", raised);
	Check(fits > 0, "places for a small airport of 600", fits);
	/* A corner of the beach is filled up. */
	bool beach = false, dry = true;
	for (int k = 0; k < 6000 && !beach; k++) {
		const Vec2 p{double(r.Below(7000)) - 3500, double(r.Below(7000)) - 3500};
		FieldWish wish;
		wish.p = p; wish.dir = {Cos(k), Sin(k)}; wish.field.size = 1;
		const FieldGround g = GroundFor(w.Here(), nullptr, wish);
		if (!g.problem.empty()) continue;
		const FieldPtr field = PlanOf(g.slab);
		std::vector<Vec2> ground;
		for (size_t i = 5; i + 5 < g.slab.line.size(); i += 5) for (double y = -0.45; y <= 0.45; y += 0.1) ground.push_back(g.slab.line[i] + field->aside * (g.slab.width * y));
		if (std::none_of(ground.begin(), ground.end(), [&](Vec2 q) { return w.land.Height(q.x, q.y) < 0.3; }) || !w.Do(Airfield(1, p, wish.dir), Threads).ok) continue;
		beach = true;
		for (Vec2 q : ground) { const double z = w.land.Height(q.x, q.y); dry &= z > 0.5 && w.land.Water(q.x, q.y, z) == Terrain::NO_WATER; }
		Check(dry && Healthy(w, why), "an airport fills up a corner of the beach, and lies dry " + why);
		w.Do({1, Undo{}}, Threads);
	}
	Check(beach, "such a place is found");
	/* A large airport near each town: the villages around bear it, and the search finds the place. */
	World later = NewWorld(5, 8, 1965);
	const Vec2 most = later.land.Reach();
	int towns = 0, found = 0, built = 0;
	for (auto &[id, t] : later.Cities()->list) {
		StationDraft d = std::get<BuildStation>(Airfield(3, t.Centre() + Vec2{t.Radius() + 200, 0}, {0, 1}).what).draft;
		towns++;
		const StationSpot spot = NearestStation(later.Here(), later.Stops()->Plan(), 1, d, {-most.x, -most.y, most.x, most.y}, later.Around(1).get());
		if (!spot.found) continue;
		found++;
		Check(spot.moved <= 2000 && (Vec2{spot.draft.ax / 1000.0, spot.draft.ay / 1000.0} - Vec2{d.ax / 1000.0, d.ay / 1000.0}).Length() < spot.moved + 1, "as far away as it says", spot.moved);
		if (later.Do({1, BuildStation{spot.draft}, 1}, Threads).ok) { built++; later.Do({1, Undo{}}, Threads); }
	}
	Check(found * 10 >= towns * 8, "a city airport finds a place near most towns", found * 100 + towns);
	Check(built * 10 >= found * 8, "and it can be built there", built);
	const uint64_t before = Undone(w);
	Vec2 p;
	Result a = Somewhere(w, 2, r, p);
	Check(a.ok, "an airport on a real map " + a.message);
	if (!a.ok) return;
	Check(w.Do({1, Undo{}}, Threads).ok && Undone(w) == before, "undo takes it away without a trace");
	Check(w.Do({1, Redo{}}, Threads).ok, "and redo brings it back");
	if (!First(w)) return;
	const Slab slab = *First(w);
	const FieldPtr plan = PlanOf(slab);
	double off = 0;
	for (double x = 0; x <= slab.field.length; x += 10) for (double y : {-15.0, 0.0, 15.0}) { const Vec2 q = plan->At(x, y); off = std::max(off, std::abs(w.land.Height(q.x, q.y) - (slab.z - 0.0))); }
	Check(off < 0.6, "the runway is level", off);
	bool trees = false;
	for (const GrownPlant &t : PlantsIn(w.land, *w.Trees(), int(p.x) - 100, int(p.y) - 100, 200)) trees |= OnBays(slab, t.p.XY(), 0);
	Check(!trees, "no trees on it");

	/* The free air. */
	Vec2 end;
	double low = 1e9;
	for (double x : {-150.0, slab.field.length + 150.0}) { const Vec2 q = plan->At(x, 0); if (const double z = w.land.Height(q.x, q.y); z < low) { low = z; end = q; } }
	Sculpt hill;
	hill.x = Mm(end.x); hill.y = Mm(end.y); hill.radius = 60000; hill.strength = 5000; hill.microseconds = 50000; hill.stroke = 7;
	Result h{true, "", {}, 0, 0, {}};
	int pushes = 0;
	for (; pushes < 400 && h.ok; pushes++) h = w.Do({1, hill}, Threads);
	Check(!h.ok && w.land.Height(end.x, end.y) <= FreeAbove(*w.Stops()->Plan(), end) + 0.01, "no hill where aircraft come down: " + h.message, pushes);
	const Vec2 side = plan->aside * 150;
	const Plan bridge = MakePlan(w.land, *w.Net(), *w.Houses(), std::get<Build>(Line(Kind::Road, end - side, end + side, 14, 14).what).draft, w.Around().get());
	Check(!bridge.ok && bridge.problem.find("air") != std::string::npos, "no high bridge: " + bridge.problem);
	bool house = true;
	for (const BuildingPtr &b : w.Homes()->Near(end - Vec2{400, 400}, end + Vec2{400, 400})) house &= b->p.z + 4 + 3.2 * b->floors <= FreeAbove(*w.Stops()->Plan(), b->p.XY());
	Check(house, "no high houses");

	/* It grows, is saved, and goes. */
	StationDraft more;
	more.kind = StopKind::Air; more.bays = 2; more.ax = Mm(p.x); more.ay = Mm(p.y); more.along = true; more.field.stands = uint8_t(slab.field.stands + 1);
	/* One is stopped in the hangar while it waited for the door. */
	uint16_t model = 0;
	Result parked;
	for (; model < PlaneModels().size() && !parked.ok; model++) parked = w.Do({1, PlaneCommand{BuyPlane{slab.id, model}}}, Threads);
	if (parked.ok) { Plane &x = const_cast<Planes &>(*w.Air()).planes.at(parked.id); x.stopped = true; x.asked = w.tick; x.field = slab.id; x.place = 0; }
	const Result grown = w.Do({1, BuildStation{more}}, Threads);
	Check(parked.ok && grown.ok, "one more stand, with an aircraft in the hangar " + parked.message + grown.message);
	auto copy = Unpack(Pack(*w.Freeze(), {}, 1, Threads), Threads, why, {}, w.Map());
	Check(copy && copy->Digest() == w.Digest(), "saved " + why);
	if (copy) { Run(w, 2000); Run(*copy, 2000); Check(copy->Digest() == w.Digest(), "a copy goes on the same"); }
	w.Do({1, PlaneCommand{SellPlane{parked.id}}}, Threads);
	Check(w.Do({1, Remove{Mm(p.x), Mm(p.y)}}, Threads).ok && !First(w), "removed");
	Check(w.Do({1, Undo{}}, Threads).ok && First(w), "and back");
	w.Do({1, Remove{Mm(p.x), Mm(p.y)}}, Threads);
	Check(w.Do(Line(Kind::Track, p, p + plan->along * 200), Threads).ok, "a track in its place");
	const Result late = w.Do({1, Undo{}}, Threads);
	Check(late.ok && w.Do({1, Undo{}}, Threads).ok, "undo in the right order " + late.message);

	/* The rule for towns is a setting. */
	w.Do({1, EconomyCommand{ChangeSetting{Setting::AirportRule, 0}}}, Threads);
	Check(w.Stops()->Plan()->airport_rule == 0, "the setting reaches the stations");

	/* An airship that nearly makes it. */
	bool on = false;
	for (int k = 0; k < 12 && !on; k++) {
		if (!w.Do({1, StoryCommand{Sandbox{Sandbox::What::Disaster, 0, int(DisasterKind::Airship)}}}, Threads).ok) continue;
		on = w.Trouble().now.begin()->second.target == 0;
		Run(w, 4000);
	}
	std::string news;
	for (const News &n : w.Money()->news) if (n.kind == NewsKind::Disaster && n.text.find("runway") != std::string::npos) news = n.text;
	Check(on && w.Trouble().now.empty() && !news.empty(), "an airship on the runway: " + news);
}

/** Airports, houses, roads and hills at random: the air stays free. */
static uint64_t Wilder(uint32_t seed, int times, bool check)
{
	World w = NewWorld(seed, 8);
	Random r{seed};
	std::string why;
	int built = 0, undone = 0;
	Vec2 last;
	for (int i = 0; i < times; i++) {
		const uint32_t what = r.Below(100);
		Command c{1, Undo{}};
		const double x = r.Below(3000) - 1500.0;
		const double y = r.Below(3000) - 1500.0;
		const Vec2 near = last + Vec2{x, y};
		if (what < 25) {
			const uint32_t size = 1 + r.Below(5);
			const Result a = Somewhere(w, int(size), r, last, 60);
			built += a.ok;
			continue;
		}
		if (what < 45) {
			StationDraft d;
			d.kind = StopKind::Air; d.along = true; d.ax = Mm(last.x); d.ay = Mm(last.y); d.bays = 1;
			d.field.stands = uint8_t(r.Below(12)); d.field.hangars = uint8_t(r.Below(4)); d.field.runways = uint8_t(r.Below(3)); d.field.length = int32_t(r.Below(2) * (500 + r.Below(2500)));
			c.what = BuildStation{d};
		} else if (what < 65) {
			const double ex = r.Below(800) - 400.0;
			const double ey = r.Below(800) - 400.0;
			const double up = r.Below(16);
			c = Line(r.Below(2) ? Kind::Road : Kind::Track, near, near + Vec2{ex, ey}, up, up);
		} else if (what < 75) { Sculpt s; s.x = Mm(near.x); s.y = Mm(near.y); s.radius = 80000; s.strength = 8000; s.microseconds = 200000; s.stroke = uint32_t(i) + 1; c.what = s; }
		else if (what < 80) c.what = Remove{Mm(last.x), Mm(last.y)};
		else if (what < 90 && !w.Cities()->list.empty()) { auto t = w.Cities()->list.begin(); std::advance(t, r.Below(uint32_t(w.Cities()->list.size()))); c.what = TownCommand{GrowTown{t->first, 60}}; }
		const Result done = w.Do(c, Threads);
		undone += done.ok && std::holds_alternative<Undo>(c.what);
		w.changed.clear();
		Run(w, 40);
		if (!check) continue;
		const Layout &all = *w.Stops()->Plan();
		bool sound = w.Stops()->Healthy();
		if (!sound) why = "a wrong airport";
		for (auto &[id, s] : all.slabs) {
			if (!s.field.size) continue;
			const FieldPtr plan = PlanOf(s);
			for (int n = 0; n < s.field.runways && sound; n++) for (double d : {-700.0, -300.0, -100.0, -30.0, 0.5 * s.field.length, s.field.length + 30.0, s.field.length + 100.0, s.field.length + 300.0, s.field.length + 700.0}) {
				const Vec2 q = plan->At(d, n ? -plan->height : 0);
				if (w.land.Height(q.x, q.y) > FreeAbove(all, q) + 0.05) { sound = false; why = "a hill in the air"; }
			}
		}
		for (const EdgePtr &e : w.Net()->edges) if (e && sound) for (size_t k = 0; k < e->line.size(); k += 3) if (e->z[k] + 4.9 > FreeAbove(all, e->line[k]) && e->bridge[k] != uint8_t(Bed::Tunnel)) { sound = false; why = "a line in the air"; }
		if (sound && i % 20 == 0) { auto copy = Unpack(Pack(*w.Freeze(), {}, 1, Threads), Threads, why, {}, w.Map()); sound = copy && copy->Digest() == w.Digest(); }
		if (!sound) { Check(false, "wild building around airports, step " + std::to_string(i) + " what " + std::to_string(what) + ": " + why); return 0; }
	}
	if (check) { std::printf("  %d airports, %d undone\n", built, undone); Check(built > 3 && undone > 0, "wild building around airports", built); }
	return w.Digest();
}

/** An airport within two or three kilometres of a town. */
static uint32_t Beside(World &w, int size, Vec2 town, Random &r)
{
	for (int k = 0; k < 900; k++) {
		const double turn = r.Below(6283) / 1000.0;
		const double way = r.Below(6283) / 1000.0;
		const double far = 500.0 + r.Below(1200 + 2 * uint32_t(k));
		const Result a = w.Do(Airfield(size, town + Vec2{Cos(way), Sin(way)} * far, {Cos(turn), Sin(turn)}), Threads);
		if (a.ok) for (auto &[id, s] : w.Stops()->Plan()->slabs) if (s.field.size && a.id == s.station) return id;
		if (a.ok) return w.Stops()->Plan()->slabs.rbegin()->first;
	}
	return 0;
}

/** Aircraft between the two largest towns. */
static uint64_t Flights(uint32_t seed, int steps, bool check)
{
	World w = NewWorld(seed, 8);
	Random r{seed + 77};
	std::string why;
	std::vector<std::pair<int32_t, Vec2>> towns;
	for (auto &[id, t] : w.Cities()->list) towns.push_back({-t.people, t.Centre()});
	std::stable_sort(towns.begin(), towns.end(), [](auto &a, auto &b) { return a.first < b.first; });
	w.Do({1, EconomyCommand{ChangeSetting{Setting::Walking, 0}}}, Threads); // A river lies between one of the towns and its airport.
	uint32_t from = Beside(w, 2, towns[0].second, r), to = 0;
	for (size_t i = 1; i < towns.size() && !to; i++) if ((towns[i].second - towns[0].second).Length() > 3000) to = Beside(w, 2, towns[i].second, r);
	if (check) Check(from && to, "two airports");
	if (!from || !to) return 0;
	const auto stop = [&](uint32_t slab) { Order o; o.target = w.Stops()->Plan()->slabs.at(slab).station; return o; };
	uint16_t model = 0;
	for (size_t i = 0; i < PlaneModels().size(); i++) if (const PlaneModel &m = PlaneModels()[i]; OnSale(m, 1950) && !m.Rises() && m.runway <= w.Stops()->Plan()->slabs.at(from).field.length) model = uint16_t(i);
	std::vector<uint32_t> mine;
	for (int k = 0; k < 4; k++) {
		const Result one = w.Do({1, PlaneCommand{BuyPlane{k % 2 ? from : to, model}}}, Threads);
		if (!one.ok) { Check(false, "buying an aircraft: " + one.message); return 0; }
		mine.push_back(one.id);
		w.Do({1, PlaneCommand{SetOrders{one.id, k % 2 ? std::vector{stop(from), stop(to)} : std::vector{stop(to), stop(from)}}}}, Threads);
		const Result go = w.Do({1, PlaneCommand{RunTrain{one.id, true}}}, Threads);
		if (check && k == 0) Check(go.ok, "it starts " + go.message);
	}
	if (check) Check(!w.Do({1, PlaneCommand{BuyPlane{from, 60000}}}, Threads).ok && !w.Do({1, PlaneCommand{BuyPlane{from, model, Cargo(77)}}}, Threads).ok && !w.Do({2, PlaneCommand{SellPlane{mine[0]}}, 2}, Threads).ok, "wrong wishes are refused");
	std::unique_ptr<World> copy;
	const Parallel p = Threads;
	bool refused = false, equal = true, rolls = false;
	for (int i = 0; i < steps; i++) {
		w.Step(&p); w.changed.clear();
		if (copy) { copy->Step(&p); copy->changed.clear(); }
		if (!check) continue;
		if (i % 997 == 500) {
			if (copy) equal &= copy->Digest() == w.Digest();
			if (i == 997 * 7 + 500) w.Do({1, EconomyCommand{ChangeSetting{Setting::AirPace, 1}}}, Threads); // Saved right after it, and later with it.
			copy = Unpack(Pack(*w.Freeze(), {}, 1, Threads), Threads, why, {}, w.Map());
			if (!copy || copy->Digest() != w.Digest()) { Check(false, "saved with aircraft at step " + std::to_string(i) + " " + why); return 0; }
		}
		/* It cannot grow under somebody who rolls there. */
		if (!rolls) for (uint32_t id : mine) if (const Plane &x = w.Air()->planes.at(id); x.field == from && x.phase == Plane::Phase::Rolling && !rolls) {
			const Slab s = w.Stops()->Plan()->slabs.at(from);
			StationDraft more;
			const Vec2 on = PlanOf(s)->At(s.field.length / 2.0, 0);
			more.kind = StopKind::Air; more.bays = s.field.size; more.ax = Mm(on.x); more.ay = Mm(on.y); more.along = true; more.field.stands = uint8_t(s.field.stands + 1);
			const Result grown = w.Do({1, BuildStation{more}}, Threads);
			Check(!grown.ok && grown.message.find("uses this airport now") != std::string::npos, "no larger airport under an aircraft that rolls: " + grown.message);
			rolls = true;
		}
		/* Building something in the way of those that land. */
		if (i == 3000) {
			const Slab s = w.Stops()->Plan()->slabs.at(from);
			const Vec2 q = PlanOf(s)->At(s.field.length / 2.0, 0);
			const Result away = w.Do({1, Remove{Mm(q.x), Mm(q.y)}}, Threads);
			refused = !away.ok;
			std::printf("  removing it: %s\n", away.message.c_str());
			copy.reset();
		}
	}
	if (check) {
		Check(rolls, "an aircraft rolled on it");
		int64_t earned = 0;
		for (auto &[id, s] : w.Air()->planes) { earned += s.earned + s.earned_before; std::printf("  %s: %s\n", s.name.c_str(), w.Air()->StatusOf(s, Planes::Scene{*const_cast<Economy *>(w.Money()), *const_cast<Stations *>(w.Stops()), w.Here()}).c_str()); }
		Check(earned > 0, "they earn money", double(earned / 100));
		Check(refused, "an airport in use stays");
		Check(equal, "a loaded game goes on like the first one");
	}
	return w.Digest();
}

static void TestSame()
{
	static constexpr uint64_t EXPECTED = 0x89520ce6d17241cd;
	uint64_t flown = 0;
	std::thread other([&] { flown = Flights(6, 6000, false); });
	const uint64_t wild = Wilder(9, 40, false);
	other.join();
	Hasher h;
	h.Add(wild); h.Add(flown);
	const uint64_t now = h.hash;
	Check(flown != 0, "aircraft fly");
	std::printf("  0x%016llx\n", (unsigned long long)now);
	Check(now == EXPECTED, "a game with airports is the same as on other computers");
}

int main(int count, char **args)
{
	struct Part { const char *name; std::function<void()> run; } parts[] = {{"field", TestField}, {"roof", TestRoof}, {"wild1", [] { Wilder(1, 150, true); }}, {"wild2", [] { Wilder(2, 150, true); }}, {"fly", [] { Flights(5, 20000, true); }}, {"same", TestSame}};
	for (const Part &p : parts) if (count < 2 || !std::strcmp(args[1], p.name)) p.run();
	std::printf("%d failed\n", failures);
	return failures != 0;
}
