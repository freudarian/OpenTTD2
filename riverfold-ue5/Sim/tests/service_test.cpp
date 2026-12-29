// Riverfold: checks of stations in the world: building, undo, and what service does for towns. The vehicles here are simple.
// service_test PART runs one part. The parts are in main().
#include "common.h"
#include "rv/tuning.h"

namespace rv {
/** Vehicles that go straight from stop to stop. The world lets them reach its stations. */
struct TestVehicles {
	struct Car {
		Caller c;
		std::vector<Hold> holds;
		std::vector<uint32_t> stops;
		int at = 0;
		int64_t wait = 0, earned = 0;
	};
	World &w;
	std::vector<Car> cars;
	uint32_t next = 1, line = 1;

	uint32_t BerthOf(uint32_t station) const { for (auto &[id, b] : this->w.stations->Plan()->berths) if (b.station == station) return id; return 0; }
	void Line(const std::vector<uint32_t> &stops, int count, Fleet fleet, const std::vector<std::pair<Cargo, int32_t>> &room, uint8_t company = 1)
	{
		const uint32_t id = this->line++;
		this->w.stations->SetLine(id, company, stops, count, 50);
		for (int i = 0; i < count; i++) {
			Car car;
			car.c.vehicle = this->next++; car.c.company = company; car.c.fleet = fleet; car.c.line = id; car.c.kmh = 50;
			for (auto [kind, much] : room) { Hold h; h.kind = kind; h.room = much; h.to = 120; car.holds.push_back(h); }
			car.stops = stops; car.at = i * int(stops.size()) / count; car.wait = i * 90;
			this->cars.push_back(car);
		}
	}
	void Step(const Parallel *parallel = nullptr)
	{
		for (Car &car : this->cars) {
			if (car.wait > 0) { car.wait--; continue; }
			if (car.c.phase == Caller::Phase::Away) { car.c.stop = car.at; this->w.stations->Begin(car.c, this->BerthOf(car.stops[size_t(car.at)]), 120, car.holds, *this->w.economy); }
			if (!this->w.stations->Handle(car.c, car.holds, *this->w.economy)) continue;
			car.earned += car.c.earned;
			const auto a = this->w.stations->all.find(car.stops[size_t(car.at)]);
			this->w.stations->Leave(car.c, car.holds, *this->w.economy);
			car.at = (car.at + 1) % int(car.stops.size());
			const auto b = this->w.stations->all.find(car.stops[size_t(car.at)]);
			car.wait = a != this->w.stations->all.end() && b != this->w.stations->all.end() ? 200 + int64_t(Metres(a->second.x, a->second.y, b->second.x, b->second.y)) * 72 / 50 : 500;
		}
		this->w.Step(parallel);
		this->w.changed.clear();
	}
	int64_t Earned() const { int64_t n = 0; for (const Car &c : this->cars) n += c.earned; return n; }
	void Buy(uint8_t from, uint8_t to) { this->w.Merged(from, to); }
};
}

static World NewWorld(uint32_t seed, int size, int growth = 2)
{
	MapChoices c;
	c.seed = seed; c.width = c.depth = size;
	NewGame g;
	g.map = MapPlan::Make(c, Threads);
	g.settings[Setting::Unlimited] = 1;
	g.settings[Setting::Disasters] = 0;
	g.settings[Setting::Rivals] = 0;
	g.towns.growth = growth;
	return World(g, Threads);
}
static StationDraft BusStop(Vec2 p, StopKind kind = StopKind::Bus) { StationDraft d; d.kind = kind; d.ax = Mm(p.x); d.ay = Mm(p.y); d.join = JOIN_NONE; return d; }
static StationDraft Platforms(Vec2 a, Vec2 b, int count) { StationDraft d; d.ax = Mm(a.x); d.ay = Mm(a.y); d.bx = Mm(b.x); d.by = Mm(b.y); d.tracks = uint8_t(count); return d; }

/** What must hold for stations in the world at any time. */
static bool SoundStops(const World &w, std::string &why)
{
	auto bad = [&](const std::string &what, Vec2 p) { why = what + " at " + std::to_string(p.x) + ", " + std::to_string(p.y); return false; };
	const LayoutPtr l = w.Stops()->Plan();
	for (auto &[id, b] : l->berths) {
		const Edge *e = w.Net()->GetEdge(b.edge);
		if (!l->owners.contains(b.station) || !w.Stops()->all.contains(b.station)) return bad("a stop without a station", b.line[0]);
		if (!e) return bad("a stop without a road or track", b.line[0]);
		if ((e->path.At(b.from) - b.line.front()).Length() > 0.3 || (e->path.At(b.to) - b.line.back()).Length() > 0.3) return bad("a stop is not at its place on the road", b.line[0]);
	}
	if (l->owners.size() != w.Stops()->all.size()) return bad("wrong number of stations", {});
	for (auto &[id, s] : l->slabs) for (double at = 0; at <= s.Length(); at += 4) {
		const Vec3 p = s.At(at);
		const double under = p.z - w.land.Height(p.x, p.y);
		if (under < 0.5 || under > 2.2) return bad("the ground below a platform is wrong by " + std::to_string(under), p.XY());
		if (w.Cities()->buildings.At(p.XY(), s.width / 2)) return bad("a house on a platform", p.XY());
		if (w.Trees()->Count(p.XY(), 2) > 0) return bad("a tree on a platform", p.XY());
	}
	return true;
}

/** Stops on streets of a town, away from each other. */
static std::vector<uint32_t> Stops(World &w, const TownData &t, size_t count, double spread)
{
	std::vector<uint32_t> out;
	std::vector<Vec2> at;
	for (int k = 0; k < 400 && out.size() < count; k++) {
		const double r = t.Radius() * 0.8 * std::sqrt(Hash01(k, 1, t.id)), a = 6.28 * Hash01(k, 2, t.id);
		Hit h = w.Net()->Nearest(t.Centre() + Vec2{Cos(a), Sin(a)} * r, 40, Kind::Road);
		if (h.edge == 0) continue;
		const Vec2 p = w.Net()->GetEdge(h.edge)->path.At(h.s);
		bool far = true;
		for (Vec2 q : at) far &= (q - p).Length() > spread;
		if (!far) continue;
		if (Result res = w.Do({1, BuildStation{BusStop(p)}}, Threads); res.ok) { out.push_back(res.id); at.push_back(p); }
	}
	return out;
}

/** Buses make a town grow. */
static void TestTown()
{
	World w = NewWorld(23, 6), alone = NewWorld(23, 6);
	const TownData *t = nullptr;
	for (auto &[id, o] : w.Cities()->list) if (o.people >= 900 && o.people <= 3000) { t = &o; break; }
	if (!t) { Check(false, "there is a town"); return; }
	const uint32_t id = t->id;
	const int32_t people = t->people;
	TestVehicles v{w, {}};
	std::vector<uint32_t> stops = Stops(w, *t, 4, 200);
	Check(stops.size() == 4, "four bus stops", double(stops.size()));
	const Station &first = w.Stops()->all.at(stops[0]);
	Check(first.homes > 20 && first.pull > 20 && first.name.starts_with(t->name), first.name + " has people around", first.homes);
	v.Line(stops, 4, Fleet::Road, {{Cargo::People, 35}, {Cargo::Mail, 10}});
	const double now = Now();
	std::thread other([&] { for (int i = 0; i < 8 * 12 * World::MONTH; i++) { alone.Step(); alone.changed.clear(); } });
	for (int i = 0; i < 8 * 12 * World::MONTH; i++) v.Step();
	other.join();
	const TownData &a = w.Cities()->list.at(id), &b = alone.Cities()->list.at(id);
	std::printf("  eight years in %.0f ms; %d people at the start, %d with buses, %d without; earned %.0f; %d travellers in a month\n  %s\n", Now() - now, people, a.people, b.people, double(v.Earned()) / 100, a.past.back().left_people, w.Cities()->StateOf(a, *w.Map(), w.Money()->clock.day).c_str());
	Check(a.people > b.people * 12 / 10, "buses make the town grow", double(a.people) / b.people);
	Check(a.GoodStops(w.Money()->clock.day) >= 3 && a.OpinionOf(1) > 200, "the town knows its stops and likes the company", a.OpinionOf(1));
	Check(a.past.back().left_people > 20 && v.Earned() > 0, "people travel and pay", a.past.back().left_people);
	std::string why;
	const bool ok = Healthy(w, why) && SoundStops(w, why);
	Check(ok, "everything is sound " + why);

	/* Statue, advertising, exclusive rights. */
	const int before = [&] { int n = 0; for (auto &p : w.Stops()->ReasonsOf(first, Cargo::People, w.Money()->clock.tick)) n += p.points; return n; }();
	w.Do({1, TownCommand{AskTown{id, Favour::Adverts}}}, Threads);
	w.Do({1, TownCommand{AskTown{id, Favour::Statue}}}, Threads);
	const int after = [&] { int n = 0; for (auto &p : w.Stops()->ReasonsOf(first, Cargo::People, w.Money()->clock.tick)) n += p.points; return n; }();
	Check(after - before > 180, "advertising and a statue help the stations", after - before);

	/* A station cannot walk away from the place its trips are paid from. */
	{
		World walk = NewWorld(23, 6);
		uint32_t me = 0;
		Vec2 begin, last;
		int steps = 0;
		for (int k = 0; k < 4000 && steps < 6; k++) {
			const Vec2 near = steps ? last + Vec2{double(k % 40) * 10, double(k / 40 % 21 - 10) * 20} : t->Centre();
			Hit h = walk.Net()->Nearest(near, 60, Kind::Road);
			if (!h.edge) continue;
			const Vec2 p = walk.Net()->GetEdge(h.edge)->path.At(h.s);
			if (steps && (p - begin).Length() < (last - begin).Length() + 60) continue;
			StationDraft d = BusStop(p);
			if (me) d.join = me;
			Result one = walk.Do({1, BuildStation{d}}, Threads);
			if (!one.ok) continue;
			if (!me) { me = one.id; begin = p; }
			else for (bool more = true; more;) {
				more = false;
				/* The old stops, on both sides of the street. */
				for (auto &[id, b] : walk.Stops()->Plan()->berths) if (b.Distance(p) > 30) { const Vec2 old = b.line[b.line.size() / 2]; more = walk.Do({1, Remove{Mm(old.x), Mm(old.y)}}, Threads).ok; break; }
			}
			last = p;
			steps++;
		}
		const Station &s = walk.Stops()->all.at(me);
		const double off = (Vec2{s.x / 1000.0, s.y / 1000.0} - last).Length();
		Check(steps >= 3 && (last - begin).Length() > 200 && off <= tune::STATION_NEAR + 60, "a station that moves takes its place along", off);
		std::printf("  it walked %.0f m in %d steps, %d parts\n", (last - begin).Length(), steps, int(walk.Stops()->Plan()->berths.size()));
	}

	/* A stop that goes, a road that must stay, and undo. */
	const Berth berth = w.Stops()->Plan()->berths.at(v.BerthOf(stops[1]));
	const Vec2 at = berth.line[berth.line.size() / 2];
	for (int k = 0; k < 3000 && w.Stops()->Busy(berth.id); k++) v.Step();
	const size_t all = w.Stops()->Plan()->berths.size();
	Result r;
	int parts = 0;
	while ((r = w.Do({1, Remove{Mm(at.x), Mm(at.y)}}, Threads)).ok && ++parts < 3 && w.Stops()->all.contains(stops[1])) {}
	Check(!w.Stops()->all.contains(stops[1]) && w.Stops()->Plan()->berths.size() == all - size_t(parts) && !a.stops.contains(stops[1]), "a stop can go " + r.message, parts);
	for (int k = 0; k < parts; k++) r = w.Do({1, Undo{}}, Threads);
	Check(r.ok && w.Stops()->all.contains(stops[1]) && w.Stops()->Plan()->berths.size() == all, "and undo brings it back " + r.message);
	for (int i = 0; i < 3000; i++) v.Step();
	Check(SoundStops(w, why), "vehicles go on " + why);
}

/** A railway station in the open, with everything that may and may not be built there. */
static void TestTracks()
{
	World w = NewWorld(9, 6);
	std::string why;
	auto sound = [&](const char *what) { why.clear(); bool ok = Healthy(w, why) && SoundStops(w, why); Check(ok, what + (" " + why)); };
	/* A long flat place without streets. */
	Vec2 a{}, b{};
	Result r;
	auto free = [&](Vec2 p, Vec2 q) {
		Command c = Line(Kind::Track, p, q);
		return MakePlan(w.land, *w.Net(), *w.Houses(), std::get<Build>(c.what).draft, w.Around().get()).ok;
	};
	for (double y = -2400; y <= 2400 && !r.ok; y += 100) for (double x = -2400; x <= 2400 && !r.ok; x += 100) {
		a = {x, y}; b = {x + 200, y};
		double low = 1e9, high = -1e9;
		for (double d = -350; d <= 550; d += 10) for (double side : {-60, 0, 60}) { double z = w.land.Height(x + d, y + side); low = std::min(low, z); high = std::max(high, z); }
		if (high - low > 7 || !free(a - Vec2{260, 0}, b + Vec2{260, 0})) continue;
		r = w.Do({1, BuildStation{Platforms(a, b, 3)}}, Threads);
	}
	Check(r.ok, "a station with three tracks " + r.message);
	if (!r.ok) return;
	const uint32_t station = r.id;
	sound("the station is sound");
	std::printf("  %s, %d trees\n", w.Stops()->all.at(station).name.c_str(), w.Trees()->Count((a + b) * 0.5, 60));
	Check(w.Do({1, Undo{}}, Threads).ok && w.Net()->edges.size() > 0 && w.Stops()->all.empty(), "undo takes it away");
	r = w.Do({1, BuildStation{Platforms(a, b, 3)}}, Threads);
	Check(r.ok, "and it can be built again");

	/* Tracks go on from both ends. */
	Result on = w.Do(Line(Kind::Track, b, b + Vec2{250, 0}), Threads), back = w.Do(Line(Kind::Track, a, a - Vec2{250, 0}), Threads);
	Check(on.ok && back.ok, "tracks go on from the platforms " + on.message + back.message);
	sound("with tracks it is sound");
	/* Not through the platforms, no switch inside, no removing below. */
	const Slab slab = w.Stops()->Plan()->slabs.begin()->second;
	const Vec2 m = slab.At(slab.Length() / 2).XY();
	r = w.Do(Line(Kind::Road, m - Vec2{0, 70}, m + Vec2{0, 70}), Threads);
	Check(!r.ok, "no road through a platform: " + r.message);
	Result high = w.Do(Line(Kind::Road, m - Vec2{0, 170}, m + Vec2{0, 170}, 12, 12), Threads);
	std::printf("  a road on a high bridge above it: %s\n", high.ok ? "possible" : high.message.c_str());
	if (high.ok) { sound("under a bridge it is sound"); w.Do({1, Undo{}}, Threads); }
	const Vec2 half = (a + b) * 0.5;
	const uint64_t before = w.Digest();
	r = w.Do(Line(Kind::Track, half, half + Vec2{230, -90}), Threads);
	Check(!r.ok, "no switch beside a platform: " + r.message);
	r = w.Do({1, Remove{Mm(half.x), Mm(half.y)}}, Threads);
	Check(!r.ok, "no removing of a track beside a platform: " + r.message);
	Check(w.Digest() == before, "and nothing has changed");
	r = w.Do({1, Sculpt{Brush::Raise, Mm(m.x), Mm(m.y), 60000, 3000, 900000, 0, 0}}, Threads);
	sound("a brush doesn't touch it");
	w.Do({1, Undo{}}, Threads);

	/* Numbers that do not exist. */
	Check(!w.Do({1, StationCommand{SetStyle{w.Stops()->all.begin()->first, StationStyle(99)}}}, Threads).ok && !w.Do({1, StationCommand{GoalRule{Cargo(200), true}}}, Threads).ok && w.Stops()->all.begin()->second.style < StationStyle::COUNT, "a style and a cargo that do not exist are refused");

	/* Another company. */
	w.Do({2, EconomyCommand{StartCompany{}}, 2}, Threads);
	r = w.Do({2, Remove{Mm(m.x), Mm(m.y)}, 2}, Threads);
	Check(!r.ok, "another company cannot remove it: " + r.message);
	/* Platforms go one by one, and the tracks stay. */
	const size_t edges = w.Net()->edges.size();
	int gone = 0;
	while (!w.Stops()->Plan()->slabs.empty() && gone < 9) {
		const Slab s = w.Stops()->Plan()->slabs.begin()->second;
		const Vec2 p = s.At(s.Length() / 2).XY();
		r = w.Do({1, Remove{Mm(p.x), Mm(p.y)}}, Threads);
		if (!r.ok) break;
		gone++;
		why.clear();
		if (!SoundStops(w, why)) break;
	}
	Check(w.Stops()->all.empty() && w.Net()->edges.size() == edges && why.empty(), "platforms can go, and the tracks stay " + r.message + why, gone);
	r = w.Do({1, Remove{Mm(half.x), Mm(half.y)}}, Threads);
	Check(r.ok, "then a track can go as well " + r.message);
	bool ok = true;
	for (int k = 0; k < gone + 3; k++) ok &= w.Do({1, Undo{}}, Threads).ok;
	Check(ok && w.Stops()->Plan()->slabs.size() == size_t(gone), "undo of everything " + why, gone);
	sound("and all is sound again");
	/* Its company is bought. */
	TestVehicles{w, {}}.Buy(1, 2);
	Check(w.Stops()->all.begin()->second.company == 2, "a station goes to the new owner");
}

static void Stir(World &w, Random &r, const Parallel &parallel, int &stations, Vec2 middle)
{
	Command c = Wild(w, r, middle, 400);
	if (r.Below(100) < 35) {
		StationDraft d;
		auto number = [&](int size) { return int32_t(r.Below(uint32_t(size * 2000))) - size * 1000; };
		d.kind = StopKind(r.Below(3));
		d.ax = Mm(middle.x) + number(450); d.ay = Mm(middle.y) + number(450);
		d.bx = d.ax + number(200); d.by = d.ay + number(200);
		const Kind on = d.kind == StopKind::Rail ? Kind::Track : Kind::Road;
		d.along = on == Kind::Track && r.Below(2);
		if (on == Kind::Road || d.along) if (Hit h = w.Net()->Nearest({d.ax / 1000.0, d.ay / 1000.0}, 300, on); h.edge) {
			const Edge &e = *w.Net()->GetEdge(h.edge);
			Vec2 p = e.path.At(h.s), q = e.path.At(std::min(h.s + 80, e.Length()));
			d.ax = Mm(p.x); d.ay = Mm(p.y); d.bx = Mm(q.x); d.by = Mm(q.y);
		}
		d.tracks = uint8_t(1 + r.Below(4));
		d.other_side = r.Below(2);
		c = {1, BuildStation{d}};
	} else if (r.Below(12) == 0 && !w.Stops()->Plan()->berths.empty()) {
		auto b = w.Stops()->Plan()->berths.begin();
		std::advance(b, r.Below(uint32_t(w.Stops()->Plan()->berths.size())));
		c = {1, Remove{Mm(b->second.line[0].x), Mm(b->second.line[0].y)}};
	} else if (r.Below(8) == 0) c.what = Undo{};
	stations += w.Do(c, parallel).ok && std::holds_alternative<BuildStation>(c.what);
}

static void TestWild(uint32_t seed)
{
	World w = NewWorld(seed + 30, 4, 4);
	Random r{seed};
	std::string why;
	bool ok = true;
	int stations = 0;
	double longest = 0;
	const Vec2 middle = w.town + Vec2{250, 0};
	for (int i = 0; i < 400 && ok; i++) {
		w.Service()->Judge(1, 1, 100);
		Stir(w, r, Threads, stations, middle);
		for (int k = 0; k < 120; k++) { double t = Now(); w.Step(); longest = std::max(longest, Now() - t); }
		w.changed.clear();
		const bool dug = i % 4 != 0;
		ok = (dug || Healthy(w, why)) && SoundStops(w, why);
	}
	std::printf("  %d stations built, %zu left, longest step %.1f ms\n", stations, w.Stops()->all.size(), longest);
	Check(ok && stations > 20, "wild building with stations leaves everything sound " + why, stations);
}

static void TestSame()
{
	constexpr uint64_t EXPECTED = 0x7afcf474be76f43d;
	uint64_t digest[2];
	auto play = [&](int k) {
		Parallel parallel = k ? Parallel(Serial) : Parallel(Threads);
		MapChoices c;
		c.seed = 21; c.width = c.depth = 5;
		NewGame g;
		g.map = MapPlan::Make(c, parallel);
		g.settings[Setting::Unlimited] = 1;
		g.towns.growth = 4;
		World w(g, parallel);
		Random r{5};
		TestVehicles v{w, {}};
		std::vector<uint32_t> stops = Stops(w, w.Cities()->list.begin()->second, 4, 150);
		v.Line(stops, 3, Fleet::Road, {{Cargo::People, 30}, {Cargo::Mail, 10}});
		int stations = 0;
		for (int i = 0; i < 200; i++) { Stir(w, r, parallel, stations, w.town); for (int n = 0; n < 300; n++) v.Step(&parallel); }
		digest[k] = w.Digest();
	};
	std::thread other(play, 1);
	play(0);
	other.join();
	Check(digest[0] == digest[1], "one and eight threads give the same stations and towns");
	std::printf("digest: 0x%016llx\n", static_cast<unsigned long long>(digest[0]));
	Check(digest[0] == EXPECTED, "stations are the same as on the other computers");
}

int main(int count, char **words)
{
	struct Part { const char *name; std::function<void()> run; } parts[] = {{"town", TestTown}, {"tracks", TestTracks}, {"wild1", [] { TestWild(1); }}, {"wild2", [] { TestWild(2); }}, {"wild3", [] { TestWild(3); }}, {"same", TestSame}};
	for (const Part &p : parts) if (count < 2 || !std::strcmp(words[1], p.name)) p.run();
	std::printf("%d failed\n", failures);
	return failures != 0;
}
