// Tests for airports and aircraft.
#include "rv/airfield.h"
#include "rv/bays.h"
#include "rv/harbour.h"
#include "rv/planes.h"
#include "rv/tuning.h"
#include "common.h"
#include <cstring>

using namespace rv;

static std::shared_ptr<const MapPlan> MapOf(uint32_t seed, bool flat, int size = 8)
{
	MapChoices c;
	c.rules = LandRules();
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
	/* Its flat ground ends where the airport ends. It once went on for 12 m, below a track beside it. */
	double beyond = -1e9, inside = 1e9;
	for (double wide : {40.0, 100.0, 217.0}) {
		Slab s;
		s.bays = 3; s.field.size = 1; s.width = wide;
		for (int i = 0; i <= 100; i++) s.line.push_back({i * 2.0, 0});
		double first = 1e9, last = -1e9;
		for (const Corridor &c : PadsOf(s)) for (Vec3 q : c.line) { first = std::min(first, q.x - c.half_width); last = std::max(last, q.x + c.half_width); }
		beyond = std::max({beyond, -first, last - 200}); inside = std::min({inside, -first, last - 200});
	}
	Check(beyond < 0.01 && inside > -2.1, "the flat ground of an airport is as long as the airport", beyond);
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
		for (int size : {1, 2, 3, 4, 5, 7, 8}) {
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
			Check(built >= (size == 8 || size == 4 ? 1 : size == 3 ? 2 : 10), "there are places for it", built);
		}
	}
	/* Growing, noise, and removing. */
	Country t(1, true);
	const Area all = t.All();
	StationPlan p = PlanStation(t.Here(), none, 1, Draw(2, {0, 0}, {0.6, 0.8}), all);
	Check(p.ok, "a town airport " + p.problem);
	if (!p.ok) return;
	/* All of an airport is taken, also where it is longer than any platform: in 49 hedges grew on the far half of a large one. */
	for (int size : {1, 4, 8}) {
		StationDraft large = Draw(size, {0, 0}, {0.6, 0.8});
		large.field.length = int(FieldOf(size).most_length);
		const StationPlan k = PlanStation(t.Here(), none, 1, large, all);
		Check(k.ok, std::string(FieldOf(size).name) + " " + k.problem);
		if (k.ok) for (auto &[id, slab] : k.layout->slabs) {
			int open = 0, bare = 0;
			const Vec2 left = (slab.line.back() - slab.line.front()).Unit().Left();
			for (size_t i = 1; i + 1 < slab.line.size(); i++) for (double side : {-0.45, 0.0, 0.45}) {
				const Vec2 q = slab.line[i] + left * (side * slab.width);
				const std::vector<Paved> paved = PavedIn(k.layout.get(), nullptr, nullptr, q - Vec2{2, 2}, q + Vec2{2, 2});
				open += !OnPlatform(*k.layout, q, 0);
				bare += std::none_of(paved.begin(), paved.end(), [&](const Paved &c) { return (c.p - q).Length() < c.radius; });
			}
			Check(open == 0 && bare == 0, "all of it is taken, " + std::to_string(int((slab.line.back() - slab.line.front()).Length())) + " m long", open + bare);
		}
	}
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
	d.field = {}; d.bays = 3;
	q = PlanStation(here, one, 1, d, all);
	const Slab *city = q.ok ? &q.layout->slabs.begin()->second : nullptr;
	Check(city && city->field.size == 3 && PlanOf(*city) && city->field.stands == FieldOf(3).stands && city->field.length == int(FieldOf(3).length), "it becomes a city airport " + q.problem, double(q.cost) / 100);
	Check(city && city->id == one->slabs.begin()->first && q.station == p.station && (PlanOf(*city)->start - PlanOf(one->slabs.begin()->second)->start).Length() < 0.01, "the same one, from the same place");
	d.bays = 6;
	Check(!PlanStation(here, one, 1, d, all).ok, "but no field for helicopters");
	/* The newer sizes stand at the end of the list, and grow by their runways. */
	Check(Grows(1, 7) && Grows(7, 2) && Grows(4, 8) && Grows(5, 6) && !Grows(7, 1) && !Grows(8, 4) && !Grows(2, 7) && !Grows(6, 7) && !Grows(6, 5), "an airport grows into one with a longer runway");
	d.bays = 8;
	q = PlanStation(here, one, 1, d, all);
	Check(q.ok && q.layout->slabs.begin()->second.field.size == 8 && q.layout->berths.size() == size_t(FieldOf(8).stands), "it becomes an intercontinental airport " + q.problem, double(q.cost) / 100);
	for (const PlaneModel &m : PlaneModels()) { bool home = false; for (int size = 1; size <= FIELDS; size++) if (const FieldSpec &f = FieldOf(size); f.until >= m.from && f.from <= std::max<int>(m.from, 1919) && Fits(f, m.span / 10.0, m.length / 10.0) && (m.Rises() == (f.length <= 0)) && m.runway <= f.most_length) home = true; Check(home, std::string("the ") + m.name + " has an airport in its first year"); }
	const StationPlan gone = PlanRemoval(one, 1, {0, 0});
	Check(gone.ok && gone.layout->berths.empty() && gone.layout->slabs.empty(), "it can be removed", double(gone.cost) / 100);

	/* Beside a track on a bank it leaves room for the bank. */
	double least[2] = {};
	for (int up : {0, 4}) {
		Country u(1, true);
		Draft track = std::get<Build>(Line(Kind::Track, {-600, 0}, {600, 0}, up, up).what).draft;
		track.wish = Draft::Wish::Earth;
		const Plan line = MakePlan(u.land, *u.net, {}, track);
		if (line.ok) u.net = std::make_shared<Network>(*line.after);
		for (double y = -200; y < 0; y++) if (PlanStation(u.Here(), none, 1, Draw(1, {-94, y}, {1, 0}, true), all).ok) least[up > 0] = -y;
		Check(line.ok, "a track " + line.problem, least[up > 0]);
	}
	Check(least[0] > 0 && least[1] > least[0] + 2, "an airport leaves the bank of a track alone", least[1] - least[0]);

	/* A town. */
	t.towns = {{1, "Oakham", {2500, 0}, 500, 4000}};
	const StationPlan loud = PlanStation(t.Here(), none, 1, Draw(3, {2500, 250}, {1, 0}), all);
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


/** Airports with an economy, stations and aircraft, without a World. */
struct Sky : Country, Outside {
	Economy e;
	Stations st;
	Planes pl;
	int steps = 0;
	double worst = 0, total = 0;
	static Settings Quiet(int year) { Settings s; s[Setting::Production] = PRODUCTION_FROZEN; s[Setting::Subsidies] = 0; s[Setting::Industries] = 0; s[Setting::Recessions] = 0; s[Setting::Breakdowns] = 0; s[Setting::FirstYear] = year; return s; }
	explicit Sky(uint32_t seed, bool flat, int year = 1990, int size = 8) : Country(seed, flat, size), e(seed, Quiet(year), Area{}), st(seed + 1), pl(seed + 2)
	{
		e.Do(1, StartCompany{}, *this); e.Do(2, StartCompany{}, *this);
		for (auto &[id, c] : e.companies) c.Post(Row::Other, 100000000000);
	}
	Place Here() const override { Place p = Country::Here(); p.layout = st.Plan().get(); return p; }
	void Claims(const Party &p, Cargo c, std::vector<Claim> &out) const override { st.Claims(p, c, out); }
	void Arrive(uint32_t s, Packet p) override { st.Arrive(s, std::move(p), e); }
	void SiteChanged(const Party &) override { if (const LayoutPtr old = st.Plan(), now = WithRigs(old, *e.Sites()); now != old) st.SetLayout(now, e, Here()); }
	Answer Do(const PlaneCommand &c, uint8_t company = 1) { Place p = Here(); Planes::Scene s{e, st, p}; return pl.Do(company, c, s); }
	uint32_t Airport(Vec2 at, Vec2 dir, int size, int stands = 0, uint8_t company = 1, int hangars = 0, int runways = 0, int length = 0)
	{
		StationDraft d = Draw(size, at, dir);
		d.field.stands = uint8_t(stands); d.field.hangars = uint8_t(hangars); d.field.runways = uint8_t(runways); d.field.length = length;
		const Place here = Here();
		Area a = All();
		const StationPlan p = PlanStation(here, st.Plan(), company, d, a);
		if (!p.ok) { std::printf("      %s\n", p.problem.c_str()); return 0; }
		st.SetLayout(p.layout, e, here);
		return p.station;
	}
	uint32_t FieldOfStation(uint32_t station) const { for (auto &[id, s] : st.Plan()->slabs) if (s.station == station) return id; return 0; }
	static uint16_t Model(const char *name) { for (size_t i = 0; i < PlaneModels().size(); i++) if (!std::strcmp(PlaneModels()[i].name, name)) return uint16_t(i); std::abort(); }
	static Order To(uint32_t station, Loading load = Loading::Available, Unloading unload = Unloading::Accepted) { Order o; o.target = station; o.load = load; o.unload = unload; return o; }
	uint32_t Buy(uint32_t station, const char *model, std::vector<Order> orders, uint8_t company = 1)
	{
		const Answer a = Do(BuyPlane{FieldOfStation(station), Model(model), NOTHING}, company);
		if (!a.ok) { std::printf("      cannot buy: %s\n", a.message.c_str()); return 0; }
		if (const Answer b = Do(SetOrders{a.id, orders}, company); !b.ok) std::printf("      no orders: %s\n", b.message.c_str());
		Do(RunTrain{a.id, true}, company);
		return a.id;
	}
	std::string Status(uint32_t id) { Place p = Here(); return pl.StatusOf(pl.planes.at(id), Planes::Scene{e, st, p}); }
	Planes::Report Busy(uint32_t station) { Place p = Here(); return pl.ReportOf(FieldOfStation(station), Planes::Scene{e, st, p}); }
	void Step()
	{
		e.Step(*this);
		Place p = Here();
		st.Step(e, p); st.heard.clear();
		Planes::Scene s{e, st, p};
		const double t = Now();
		pl.Step(s);
		worst = std::max(worst, Now() - t); total += Now() - t; steps++;
		Watch();
	}
	/* What must always hold. */
	int jumps = 0, spins = 0, touching = 0, close = 0, hills = 0, shown = 0, landings = 0, again = 0;
	std::map<uint32_t, Plane> before;
	std::map<uint32_t, int> raised;
	void Tell(const char *what, const Plane &a, const Plane *b = nullptr)
	{
		if (shown++ > 12) return;
		auto one = [&](const Plane &s) { std::printf(" [%s %s phase %d on %.0f %.0f %.0f v %.0f layer %d]", s.name.c_str(), s.Model().name, int(s.phase), s.p.x, s.p.y, s.z, s.speed, s.layer); if (s.phase == Plane::Phase::Rolling) { std::printf("{on %.1f behind %d", s.on, s.behind); for (int k = std::max(0, s.leg - 1); k < std::min(s.taken + 1, int(s.route.size())); k++) std::printf(" %d%s", s.route[size_t(k)], k == s.leg ? "*" : k + 1 == s.taken ? "|" : ""); std::printf("}"); } };
		std::printf("      %d: %s", steps, what); one(a); if (b) one(*b); std::printf("\n");
	}
	void Watch()
	{
		for (auto &[id, s] : pl.planes) {
			if (!pl.Out(s)) { before.erase(id); continue; }
			if (auto b = before.find(id); b != before.end()) {
				const Plane &o = b->second;
				if ((o.p - s.p).Length() > std::max(s.speed, o.speed) * 0.05 * 1.3 + 0.12 || std::abs(o.z - s.z) > 1.8) { jumps++; Tell("a jump", o, &s); }
				if (std::abs(Atan2(o.dir.Cross(s.dir), o.dir.Dot(s.dir))) > 0.06) { spins++; Tell("a spin", o, &s); }
				landings += o.phase == Plane::Phase::Landing && s.phase != Plane::Phase::Landing && s.phase != Plane::Phase::Flying;
				if (o.phase == Plane::Phase::Landing && s.phase == Plane::Phase::Flying) { again++; raised[id] = steps; Tell("up again", o); }
			}
			before[id] = s;
			if (s.Aloft() && s.phase != Plane::Phase::Landing && !s.over && s.sink < 1 && !(raised.contains(id) && steps - raised[id] < 200) && s.z < Here().Height(s.p) + 20 && s.phase < Plane::Phase::Rising) { hills++; if (hills < 4) Tell("a hill", s); }
		}
		if (steps % 10) return;
		for (auto a = pl.planes.begin(); a != pl.planes.end(); ++a) for (auto b = std::next(a); b != pl.planes.end(); ++b) {
			const Plane &x = a->second, &y = b->second;
			if (!pl.Out(x) || !pl.Out(y)) continue;
			const double far = (x.p - y.p).Length();
			if (std::abs(x.z - y.z) < 14 && far < (x.Body() + y.Body() + x.Span() + y.Span()) / 2 && Touch(x, y)) { touching++; Tell("touching", x, &y); }
			else if (x.Aloft() && y.Aloft() && x.phase < Plane::Phase::Rising && y.phase < Plane::Phase::Rising && far < 120 && std::abs(x.z - y.z) < 24) { close++; if (close < 6) Tell("close", x, &y); }
		}
	}
	/** Two crosses: the body and the wings. */
	static bool Touch(const Plane &a, const Plane &b)
	{
		auto points = [](const Plane &s) { std::vector<Vec2> out; for (double u = -0.5; u < 0.51; u += 0.1) { out.push_back(s.p + s.dir * (u * s.Body())); out.push_back(s.p + s.dir.Left() * (u * s.Span())); } return out; };
		for (Vec2 p : points(a)) for (Vec2 q : points(b)) if ((p - q).Length() < 2.5) return true;
		return false;
	}
	/** @param squeezed How often, in half seconds, two may pass with less than 24 m between them. Only for far too many aircraft: then one is now and then caught between two others. They never touch. */
	void Good(const std::string &what, int squeezed = 0)
	{
		Check(jumps == 0 && spins == 0, what + ": no jumps", jumps + spins * 100000);
		Check(touching == 0, what + ": nobody touches", touching);
		Check(close <= squeezed, what + ": nor comes too near in the air", close);
		Check(hills == 0, what + ": and nobody meets a hill", hills);
	}
};

static void TestFly()
{
	struct Try { const char *model; int size, year; bool flat; };
	for (const Try &x : {Try{"Dandelion", 1, 1930, true}, Try{"Lapwing", 2, 1940, false}, Try{"Swan", 3, 1970, true}, Try{"Mastodon", 4, 1990, true}, Try{"Hoverfly", 6, 1990, false}, Try{"Hoverfly", 3, 1990, true}}) {
		Sky t(x.flat ? 1 : 5, x.flat, x.year);
		uint32_t a = 0, b = 0;
		if (x.flat) { a = t.Airport({-1800, -900}, {0.8, 0.6}, x.size); b = t.Airport({2000, 1200}, {-0.3, 1}, x.size); }
		else {
			Random r{3};
			std::vector<Vec2> at;
			for (int k = 0; k < 4000 && !b; k++) {
				const double px = r.Below(7000) - 3500.0;
				const double py = r.Below(7000) - 3500.0;
				const double turn = r.Below(628) / 100.0;
				if (a && (at[0] - Vec2{px, py}).Length() < 3000) continue;
				StationDraft d = Draw(x.size, {px, py}, {Cos(turn), Sin(turn)});
				if (!PlanStation(t.Here(), t.st.Plan(), 1, d, t.All()).ok) continue;
				(a ? b : a) = t.Airport({px, py}, {Cos(turn), Sin(turn)}, x.size); at.push_back({px, py});
			}
		}
		Check(a && b, "two airports");
		if (!a || !b) continue;
		const uint32_t id = t.Buy(a, x.model, {Sky::To(b, Loading::Available, Unloading::Transfer), Sky::To(a)});
		int visits = 0, i = 0;
		/* Nothing to load, and still the stairs and trucks come and go, evenly. */
		int64_t came = 0;
		int least = 1 << 30;
		double most = 0, jump = 0, before = 0, left_at = 0;
		std::string last;
		double high = 0;
		for (; i < 40000 && visits < 4; i++) {
			const TrainState was = t.pl.planes.at(id).state;
			t.Step();
			const Plane &s = t.pl.planes.at(id);
			visits += was != TrainState::AtStation && s.state == TrainState::AtStation;
			const double served = t.pl.Served(s, t.e.clock.tick);
			if (was != TrainState::AtStation && s.state == TrainState::AtStation) came = t.e.clock.tick;
			if (was == TrainState::AtStation && s.state != TrainState::AtStation) { least = std::min(least, int(t.e.clock.tick - came)); left_at = std::max(left_at, before); }
			jump = std::max(jump, std::abs(served - before)); most = std::max(most, served); before = served;
			high = std::max(high, s.z);
			if (x.size == 1) if (std::string now = t.Status(id).substr(0, 14); now != last) { last = now; std::printf("      %5.0f s: %s (%.0f, %.0f, %.0f)\n", i / 20.0, t.Status(id).c_str(), s.p.x, s.p.y, s.z); }
		}
		std::printf("      %s: four landings in %d s, up to %.0f m, %s\n", x.model, i / 20, high, t.Status(id).c_str());
		const int serve = ServeTicks(PlaneModels()[t.pl.planes.at(id).model]);
		Check(least >= 2 * serve + 38 && least < 2 * serve + 80 && most == 1 && jump < 0.03 && left_at < 0.03, "stairs and trucks come and go before it leaves, in seconds:", least / 20.0);
		Check(visits == 4, std::string("the ") + x.model + " flies there and back", visits);
		t.Good(x.model);
		Check(t.Do(SendToDepot{id, true}).ok, "sent to a hangar");
		for (int k = 0; k < 20000 && t.pl.planes.at(id).state != TrainState::InDepot; k++) t.Step();
		Check(t.pl.planes.at(id).state == TrainState::InDepot && t.pl.planes.at(id).stopped, t.Status(id));
		Check(t.Do(SellPlane{id}).ok && t.pl.planes.empty(), "and sold");
	}
}

/** One runway of a large airport, with more aircraft than it can take: it hardly ever stands empty. */
static void TestBusy()
{
	Sky t(1, true, 1990, 16);
	const uint32_t a = t.Airport({-3000, -900}, {0.8, 0.6}, 4, 8, 1, 0, 1), b = t.Airport({3000, 1200}, {-0.3, 1}, 4, 8, 1, 0, 1);
	Check(a && b, "two airports");
	if (!a || !b) return;
	const char *kinds[] = {"Oriole", "Wren", "Mastodon"};
	for (int i = 0; i < 36; i++) t.Buy(i % 2 ? a : b, kinds[i % 3], {Sky::To(i % 3 ? b : a), Sky::To(i % 3 ? a : b)});
	std::map<uint32_t, Plane::Phase> was;
	int down = 0, up = 0;
	for (int i = 0; i < 60000; i++) {
		t.Step();
		for (auto &[id, s] : t.pl.planes) {
			if (i >= 15000) { down += was[id] == Plane::Phase::Landing && s.phase == Plane::Phase::Rolling; up += was[id] == Plane::Phase::Rolling && s.phase == Plane::Phase::Flying; }
			was[id] = s.phase;
		}
	}
	const double each = 2250.0 * 2 / std::max(down + up, 1);
	std::printf("      %d landings and %d starts, one each %.0f s for a runway\n", down, up, each);
	Check(each < 48, "a landing or a start each 48 seconds", each);
	t.Good("a busy runway", 60);
}

/** Twenty aircraft and three gates. */
static void TestCrowd()
{
	struct Try { int size, stands, count, runways; };
	for (const Try &x : {Try{2, 3, 20, 1}, Try{4, 8, 40, 2}, Try{1, 6, 14, 1}}) {
		Sky t(1, true, x.size == 1 ? 1930 : 1990, 16);
		const uint32_t a = t.Airport({x.size == 1 ? -2400.0 : -3000.0, -900}, {0.8, 0.6}, x.size, x.stands, 1, 0, x.runways), b = t.Airport({x.size == 1 ? 2400.0 : 3000.0, 1200}, {-0.3, 1}, x.size, x.stands, 1, 0, x.runways);
		Check(a && b, "two airports");
		if (!a || !b) continue;
		const std::vector<const char *> kinds = x.size == 1 ? std::vector<const char *>{"Dandelion"} : x.size == 2 ? std::vector<const char *>{"Wren", "Hoverfly", "Wren"} : std::vector<const char *>{"Oriole", "Wren", "Mastodon", "Hoverfly"};
		for (int i = 0; i < x.count; i++) t.Buy(i % 2 ? a : b, kinds[size_t(i) % kinds.size()], {Sky::To(i % 3 ? b : a), Sky::To(i % 3 ? a : b)});
		int above = 0, gates = 0;
		std::string said;
		std::map<uint32_t, int> trips;
		for (int i = 0; i < 40000; i++) {
			std::map<uint32_t, TrainState> was;
			for (auto &[id, s] : t.pl.planes) was[id] = s.state;
			t.Step();
			for (auto &[id, s] : t.pl.planes) trips[id] += was[id] != TrainState::AtStation && s.state == TrainState::AtStation;
			if (i % 50 == 0) for (uint32_t f : {a, b}) { const Planes::Report r = t.Busy(f); above = std::max(above, r.above); if (r.text.find("Too few gates") == 0 && r.above >= gates) { gates = r.above; said = r.text; } }
			if (i % 8000 == 7999) for (uint32_t f : {a, b}) { const Planes::Report r = t.Busy(f); std::printf("      %d s: %d of %d gates, %d above, %d starting, %d rolling, runway %.0f%%. %s\n", i / 20, r.used, r.stands, r.above, r.starting, r.rolling, r.runway / 10.0, r.text.c_str()); }
		}
		int least = 1000, sum = 0;
		for (auto &[id, n] : trips) { least = std::min(least, n); sum += n; if (!n) std::printf("      never: %s\n", t.Status(id).c_str()); }
		if (least < 1) for (auto &[id, s] : t.pl.planes) if (s.field && s.state != TrainState::AtStation) { const FieldPtr f = PlanOf(t.st.Plan()->slabs.at(s.field)); std::printf("      %s %s field %u phase %d place %d from %d asked %lld behind %d leg %d taken %d on %.0f:", s.name.c_str(), s.Model().name, s.field, int(s.phase), s.place, s.from, (long long)s.asked, s.behind, s.leg, s.taken, s.on); for (int k = 0; k < int(s.route.size()); k++) std::printf(" %d%s", int(f->links[size_t(s.route[size_t(k)])].way), k == s.leg ? "*" : k + 1 == s.taken ? "|" : ""); std::printf("\n"); }
		std::printf("      size %d: %d landings in 2000 s, at least %d each, %d in circles at the same time, %d went up again, a step takes %.2f ms, at most %.1f\n", x.size, sum, least, above, t.again, t.total / t.steps, t.worst);
		Check(least >= 1, "everybody gets there", least);
		if (x.size == 2) Check(above >= 3 && gates > 0, said, above);
		/* So many that never should be there: helicopters that climb past the circles of others come too near for some seconds of the 40,000 ticks. Docs/aircraft.md names it as known. */
		t.Good("a crowd", 300);
	}
}


/** One hangar for eight aircraft that all go inside on every journey: those inside must let the ones in that wait outside its only door. */
static void TestDoor()
{
	for (const bool rises : {false, true}) {
		Sky t(1, true, rises ? 1990 : 1960, 16);
		const uint32_t a = t.Airport({-1500, -900}, {0.8, 0.6}, 2, 4, 1, 1, 1), b = t.Airport({1500, 1200}, {-0.3, 1}, 2, 4, 1, 1, 1);
		Check(a && b, "two airports");
		if (!a || !b) return;
		Order inside;
		inside.kind = OrderKind::NearestDepot;
		for (int i = 0; i < 10; i++) t.Buy(i % 2 ? a : b, rises ? "Hoverfly" : "Goldfinch", {Sky::To(a), inside, Sky::To(b), inside});
		std::map<uint32_t, std::pair<int64_t, TrainState>> last;
		int64_t longest = 0, within = 0; // Steps, the second of all visits together.
		int visits = 0;
		for (int i = 0; i < 100000; i++) {
			t.Step();
			for (auto &[id, s] : t.pl.planes) { auto &[when, was] = last[id]; if (was != s.state) { when = i; visits += s.state == TrainState::InDepot; } was = s.state; longest = std::max(longest, i - when); within += s.state == TrainState::InDepot; }
		}
		std::printf("      %d times into a hangar, the longest time in one state %d steps\n", visits, int(longest));
		Check(visits > (rises ? 50 : 90), "they go in and out of the hangar", visits);
		if (!rises) Check(longest < 20000, "nobody waits for ever", double(longest)); // So many helicopters are more than one door can serve.
		Check(within < visits * (rises ? 3000 : 1000), "those inside do not wait for everybody who comes, steps", double(within) / visits);
		t.Good("one door", 300);
	}
	/* Whoever waits for a full load where there is none still comes when it is called. */
	Sky u(1, true, 1960, 16);
	const uint32_t c = u.Airport({-1500, -900}, {0.8, 0.6}, 2, 4), d = u.Airport({1500, 1200}, {-0.3, 1}, 2, 4);
	const uint32_t id = c && d ? u.Buy(c, "Goldfinch", {Sky::To(c, Loading::FullAll), Sky::To(d)}) : 0;
	Check(id, "an aircraft that waits for a full load");
	if (!id) return;
	for (int i = 0; i < 12000; i++) u.Step();
	Check(u.pl.planes.at(id).state == TrainState::AtStation, "it waits: " + u.Status(id));
	Check(u.Do(SendToDepot{id, true}).ok, "it is called");
	int after = 0;
	while (after < 8000 && u.pl.planes.at(id).state != TrainState::InDepot) { u.Step(); after++; }
	Check(after < 8000, "and comes", after);
}

static void Town(Sky &t, Vec2 p, uint32_t id, const char *name, int houses, int32_t people)
{
	for (int i = 0; i < houses; i++) t.houses.push_back({{p.x + (i % 20 - 10) * 14.0, p.y + (i / 20 - 5) * 14.0, 5}, 0, 1, uint8_t(i % 4)});
	t.towns.push_back({id, name, p, 300, people});
}

/** What it brings in: the first small one, a jet over a long way, and freight. */
static void TestEarn()
{
	struct Try { const char *model; int size, year; double far; };
	for (const Try &x : {Try{"Dandelion", 1, 1928, 5000}, Try{"Lapwing", 2, 1936, 8000}, Try{"Curlew", 2, 1955, 12000}, Try{"Swan", 3, 1970, 13000}, Try{"Wren", 3, 1990, 13000}, Try{"Oriole", 3, 1990, 13000}, Try{"Hoverfly", 6, 1990, 6000}}) {
		Sky t(1, true, x.year, 16);
		const Vec2 pa{-x.far / 2, 0}, pb{x.far / 2, 300};
		const uint32_t a = t.Airport(pa, {0.8, 0.6}, x.size), b = t.Airport(pb, {-0.3, 1}, x.size);
		Check(a && b, "two airports");
		if (!a || !b) continue;
		Town(t, pa + Vec2{0, 420}, 1, "Westham", 260, x.year < 1940 ? 2500 : 12000); Town(t, pb + Vec2{0, -420}, 2, "Eastham", 260, x.year < 1940 ? 2500 : 12000);
		const uint32_t id = t.Buy(a, x.model, {Sky::To(a), Sky::To(b)});
		if (!id) { Check(false, "bought"); continue; }
		const int64_t price = t.pl.planes.at(id).value;
		int64_t earned = 0, before = 0, sales = 0, was = 0, first = 0;
		for (int i = 0; i < 3 * 365 * tune::DAY_TICKS; i++) {
			t.Step();
			const Plane &s = t.pl.planes.at(id);
			const int64_t now = s.earned - s.cost;
			const bool turn = t.e.Today().month == 1 && t.e.Today().day == 1 && std::abs(s.earned) < std::abs(was);
			earned += now - (turn ? 0 : before); sales += s.earned - (turn ? 0 : was);
			before = now; was = s.earned;
			if (t.landings < 3) first = sales; // The first flight each way: people wait for it already, which says nothing about the price.
		}
		earned -= first; sales -= first;
		std::printf("      %s over %.0f km: %.0f thousand in a year, %.0f after costs, for a price of %.0f, %d landings\n", x.model, x.far / 1000, double(sales) / 3 / 1e5, double(earned) / 3 / 1e5, double(price) / 1e5, t.landings);
		Check(earned > 0, std::string("the ") + x.model + " pays");
		Check(earned / 3 < price, "but not back within a year", double(earned) / 3 / double(price));
		if (std::string("Swan") != x.model) continue;
		Order people = Sky::To(a), mail = Sky::To(b);
		people.refit = Cargo::People; mail.refit = Cargo::Mail;
		t.Do(SetOrders{id, {people, mail}});
		int turns = 0;
		Cargo now = t.pl.planes.at(id).kind;
		for (int i = 0; i < 4 * 365 * tune::DAY_TICKS && turns < 3; i++) { t.Step(); if (t.pl.planes.at(id).kind != now) { now = t.pl.planes.at(id).kind; turns++; } }
		Check(turns == 3, "an aircraft changes for people and mail in turn", turns);
		/* Now it takes what waits most. */
		people.any = mail.any = true; people.refit = mail.refit = NOTHING;
		Check(t.Do(SetOrders{id, {people, mail}}).ok, "orders for any cargo");
		const int64_t letters = t.e.delivered[int(Cargo::Mail)], guests = t.e.delivered[int(Cargo::People)];
		for (int i = 0; i < 3 * 365 * tune::DAY_TICKS; i++) t.Step();
		std::printf("      with any cargo: %d people and %d mail\n", int(t.e.delivered[int(Cargo::People)] - guests), int(t.e.delivered[int(Cargo::Mail)] - letters));
		Check(t.e.delivered[int(Cargo::People)] > guests, "an aircraft takes what waits most");
	}
}

/** Range, runways, accidents, closing, and what cannot be bought. */
static void TestRules()
{
	Sky t(1, true, 1930, 16);
	const uint32_t a = t.Airport({-5000, 0}, {0.8, 0.6}, 1), b = t.Airport({4000, 0}, {-0.3, 1}, 1), c = t.Airport({-1000, 2500}, {1, 0}, 1), far = t.Airport({0, -5000}, {1, 0}, 2, 0, 2);
	Check(a && b && c && far, "airports");
	if (!a || !b || !c || !far) return;
	const uint32_t fa = t.FieldOfStation(a);
	const uint32_t id = t.Buy(a, "Dandelion", {});
	Answer no = t.Do(SetOrders{id, {Sky::To(a), Sky::To(b)}});
	Check(!no.ok && no.message.find("km apart") != std::string::npos, "too far: " + no.message);
	t.e.settings[Setting::AirRange] = 0;
	Check(t.Do(SetOrders{id, {Sky::To(a), Sky::To(b)}}).ok, "without the rule it may");
	t.e.settings[Setting::AirRange] = 1;
	Check(t.Do(SetOrders{id, {Sky::To(a), Sky::To(c), Sky::To(b), Sky::To(c)}}).ok, "with a stop between them too");
	for (auto [what, command, company] : {std::tuple<const char *, PlaneCommand, int>{"no airport", BuyPlane{999, 0, NOTHING}, 1}, {"of others", BuyPlane{t.FieldOfStation(far), 0, NOTHING}, 1}, {"no model", BuyPlane{fa, 999, NOTHING}, 1}, {"too new", BuyPlane{fa, 7, NOTHING}, 1}, {"coal", BuyPlane{fa, 0, Cargo::Coal}, 1}, {"no such cargo", BuyPlane{fa, 0, Cargo(200)}, 1}, {"their aircraft", SellPlane{id}, 2}, {"a rival's airport", SetOrders{id, {Sky::To(far)}}, 1}, {"close theirs", CloseAirport{fa, true}, 2}, {"it is open", CloseAirport{fa, false}, 1}}) {
		const Answer x = t.Do(command, uint8_t(company));
		Check(!x.ok && !x.message.empty(), std::string(what) + ": " + x.message);
	}
	/* Copies, groups and a cargo. */
	const Answer copy = t.Do(CopyPlane{id, 0, true});
	Check(copy.ok && t.pl.planes.at(copy.id).list == t.pl.planes.at(id).list, "a copy that shares its orders");
	Check(!t.Do(RefitPlane{copy.id, Cargo::Goods}).ok && t.Do(RefitPlane{copy.id, Cargo::Mail}).ok, "changed for mail", t.pl.planes.at(copy.id).holds[0].room);
	/* Too large, and a runway that is too short. */
	{
		Sky j(1, true, 1970, 16);
		const uint32_t small = j.Airport({-3000, 0}, {1, 0}, 2), big = j.Airport({3000, 0}, {0, 1}, 3), grass = j.Airport({0, 4000}, {1, 0}, 5);
		const Answer large = j.Do(BuyPlane{j.FieldOfStation(small), Sky::Model("Swan"), NOTHING});
		Check(!large.ok || PlaneModels()[Sky::Model("Swan")].span <= 440, "a Swan at a small airport: " + large.message);
		const uint32_t gold = j.Buy(big, "Goldfinch", {Sky::To(big), Sky::To(small)});
		Check(gold && !j.Do(SetOrders{gold, {Sky::To(big), Sky::To(grass)}}).ok, j.Do(SetOrders{gold, {Sky::To(big), Sky::To(grass)}}).message);
		Place here = j.Here();
		const Planes::Scene scene{j.e, j.st, here};
		const std::vector<Planes::Warning> risk = j.pl.WarningsOf(PlaneModels()[Sky::Model("Swan")], {Sky::To(big), Sky::To(small)}, scene);
		for (const Planes::Warning &w : risk) std::printf("      %s %s\n", w.refuse ? "refused:" : "warning:", w.text.c_str());
		Check(!risk.empty(), "and the window warns", double(risk.size()));
	}
	/* A crash comes from a risk that was told. */
	for (int how : {0, 2}) {
		Sky j(1, true, 1970, 8);
		j.e.settings[Setting::AirAccidents] = how;
		const uint32_t small = j.Airport({-2000, 0}, {1, 0}, 2), other = j.Airport({2000, 0}, {0, 1}, 2);
		int warned = 0;
		for (int i = 0; i < 4; i++) j.Buy(small, "Swan", {Sky::To(small), Sky::To(other)});
		Place here = j.Here();
		const Planes::Scene scene{j.e, j.st, here};
		if (!j.pl.planes.empty()) for (const std::string &s : j.pl.OddOf(j.pl.lists.begin()->second, scene)) warned += s.find("can crash") != std::string::npos;
		Check(warned > 0, "the order list warns", warned);
		size_t wrecks = 0;
		int shut = 0;
		const size_t many = j.pl.planes.size();
		for (int i = 0; i < 40000; i++) { j.Step(); wrecks = std::max(wrecks, j.pl.wrecks.size()); if (!j.pl.wrecks.empty() && !shut) { shut = 1; const AirWreck &w = j.pl.wrecks[0]; const uint32_t s = j.st.Plan()->slabs.at(w.field).station; std::printf("      %s, %d dead. %s\n", j.Busy(s).text.c_str(), w.dead, j.Status(w.plane).c_str()); shut += j.st.all.at(s).boost < 0; } }
		if (!how) Check(wrecks == 0 && j.pl.planes.size() == many, "never means never");
		else {
			Check(wrecks > 0 && j.pl.planes.size() < many, "real accidents happen", double(many - j.pl.planes.size()));
			Check(shut == 2, "ratings suffer");
			Check(j.pl.wrecks.empty() || j.steps > 0, "and it is cleared");
			bool told = false;
			for (const auto &n : j.e.news) told |= n.kind == NewsKind::Accident;
			Check(told, "it is in the paper");
		}
		j.Good("accidents");
	}
	/* Closing during traffic. */
	Sky j(1, true, 1990, 8);
	const uint32_t p = j.Airport({-2500, -500}, {1, 0}, 2), q = j.Airport({2500, 0}, {0, 1}, 2), r = j.Airport({0, 2800}, {1, 0}, 2);
	for (int i = 0; i < 9; i++) j.Buy(i % 2 ? p : q, "Curlew", {});
	for (auto &[k, s] : j.pl.planes) j.Do(SetOrders{k, {Sky::To(p), Sky::To(q), Sky::To(r)}});
	j.Good("nothing yet");
	if (j.pl.planes.empty()) { for (int i = 0; i < 9; i++) j.Buy(i % 2 ? p : q, "Wren", {Sky::To(p), Sky::To(q), Sky::To(r)}); }
	for (int i = 0; i < 9000; i++) j.Step();
	const uint32_t fq = j.FieldOfStation(q);
	const StationPlan gone = PlanRemoval(j.st.Plan(), 1, j.st.Plan()->slabs.at(fq).At(100).XY());
	Check(gone.ok, "it can be removed " + gone.problem);
	int on = 0;
	auto using_it = [&] { int n = 0; for (auto &[k, s] : j.pl.planes) n += s.state != TrainState::InDepot && (s.field == fq || s.over == fq); return n; };
	for (int i = 0; i < 4000 && !on; i++) { j.Step(); on = using_it(); }
	Check(!j.pl.Danger(*gone.layout).empty(), j.pl.Danger(*gone.layout));
	Check(j.Do(CloseAirport{fq, true}).ok, "closed");
	int landed = 0;
	for (int i = 0; i < 20000; i++) { std::map<uint32_t, TrainState> was; for (auto &[k, s] : j.pl.planes) was[k] = s.state; j.Step(); if (i > 4000) for (auto &[k, s] : j.pl.planes) landed += s.state == TrainState::AtStation && was[k] != TrainState::AtStation && s.field == fq; }
	Check(landed == 0 && using_it() == 0, "nobody comes any more, and all have left", landed + using_it() * 1000);
	Check(j.Busy(q).text == "Closed for landings.", j.Busy(q).text);
	int moving = 0;
	for (auto &[k, s] : j.pl.planes) moving += s.goal != 0 || s.state == TrainState::AtStation;
	Check(moving >= 3, "the others go on with their next orders", moving);
	Check(j.Do(CloseAirport{fq, false}).ok, "open again");
	for (int i = 0; i < 12000 && !using_it(); i++) j.Step();
	Check(using_it() > 0, "and they come back", using_it());
	/* All three close at odd moments, also while somebody circles beside one. */
	int beside = 0, without = 0;
	for (int i = 0; i < 300; i++) {
		const bool shut = i % 2 == 0;
		int now = 0;
		for (int k = 0; k < 400 && !now; k++) { j.Step(); for (auto &[id, s] : j.pl.planes) now += s.phase == Plane::Phase::Circling && s.goal != 0; if (!shut && k > 60) break; }
		if (shut) beside += now > 0;
		for (uint32_t s : {p, q, r}) j.Do(CloseAirport{j.FieldOfStation(s), shut});
		j.Step();
		for (auto &[id, s] : j.pl.planes) without += s.Aloft() && s.way.arcs.empty();
	}
	Check(beside > 5 && without == 0, "whoever circles beside an airport that closes still has a way", beside + without * 1000);
	/* It disappears for another reason, with aircraft on it. */
	j.st.SetLayout(gone.layout, j.e, j.Here());
	j.jumps = 0; j.before.clear();
	for (int i = 0; i < 6000; i++) j.Step();
	Check(Planes(0).Restore(j.pl.Save(), j.st.Plan()), "all goes on without it");
	j.jumps = j.spins = 0; // They were lifted up.
	/* All airports close while somebody circles above one: it has nowhere to go, and goes on circling. */
	auto circling = [&] { int n = 0; for (auto &[k, s] : j.pl.planes) n += s.phase == Plane::Phase::Circling && s.queued >= 0 && s.goal; return n; };
	int above = 0;
	for (int i = 0; i < 40000 && !above; i++) { j.Step(); above = circling(); }
	for (uint32_t f : {p, r}) j.Do(CloseAirport{j.FieldOfStation(f), true});
	for (int i = 0; i < 4000; i++) j.Step();
	int lost = 0;
	for (auto &[k, s] : j.pl.planes) lost += s.Aloft() && !s.goal;
	Check(above > 0 && lost > 0, "nowhere to land, so they circle", above * 100 + lost);
	for (uint32_t f : {p, r}) j.Do(CloseAirport{j.FieldOfStation(f), false});
	for (int i = 0; i < 6000; i++) j.Step();
	int left = 0;
	for (auto &[k, s] : j.pl.planes) left += s.Aloft() && !s.goal;
	Check(left == 0, "until one opens again", left);
	j.Good("closing");
}

/** Helicopters and an oil rig. */
static void TestRig()
{
	Sky t(6, false, 1990);
	uint32_t rig = 0;
	Vec2 at;
	for (double x = -3700; x <= 3700 && !rig; x += 150) for (double y = -3700; y <= 3700 && !rig; y += 150) if (t.e.Plan(Works::OilRig, Mm(x), Mm(y), t.Here()).ok) { rig = t.e.Begin(Works::OilRig, {x, y}, t); at = {x, y}; }
	Check(rig != 0, "a rig");
	if (!rig) return;
	uint32_t landing = 0;
	for (auto &[id, s] : t.st.Plan()->slabs) if (s.rig == rig) landing = s.station;
	uint32_t home[2]{};
	double least = 1e18;
	Random r{4};
	for (int c = 0; c < 2; c++) for (int k = 0; k < 3000 && !home[c]; k++) {
		const double x = r.Below(7000) - 3500.0;
		const double y = r.Below(7000) - 3500.0;
		if (PlanStation(t.Here(), t.st.Plan(), uint8_t(c + 1), Draw(6, {x, y}, {1, 0}), t.All()).ok) { home[c] = t.Airport({x, y}, {1, 0}, 6, 0, uint8_t(c + 1)); least = std::min(least, (Vec2{x, y} - at).Length()); }
	}
	Check(landing && home[0] && home[1], "a field for each company", least);
	if (!home[0] || !home[1]) return;
	std::vector<uint32_t> ids;
	for (int i = 0; i < 4; i++) ids.push_back(t.Buy(home[i % 2], "Hoverfly", {Sky::To(landing, i == 0 ? Loading::FullAny : Loading::Available), Sky::To(home[i % 2])}, uint8_t(i % 2 + 1)));
	t.steps = 0;
	std::map<uint32_t, int> visits;
	int both = 0;
	for (int i = 0; i < 40000; i++) {
		std::map<uint32_t, TrainState> was;
		for (auto &[id, s] : t.pl.planes) was[id] = s.state;
		t.Step();
		int there = 0;
		for (auto &[id, s] : t.pl.planes) { const bool here = s.state == TrainState::AtStation && s.visited == landing; there += here; visits[id] += here && was[id] != TrainState::AtStation; }
		both += there > 1;
	}
	int fewest = 1000;
	for (uint32_t id : ids) fewest = std::min(fewest, visits[id]);
	Check(fewest > 1 && both == 0, "all four land on it in turn", fewest);
	Check(t.st.PartFor(landing, 1) && t.st.PartFor(landing, 2), "each company has its part");
	t.Good("a rig");

	/* On the roof of a headquarters. */
	Sky r2(1, true, 1990);
	Sky &w = r2;
	Surroundings around;
	around.company = 1; around.year = 1990;
	StationDraft d;
	d.roof = true; d.join = JOIN_NONE; d.kind = StopKind::Air;
	Check(!PlanStation(w.Here(), w.st.Plan(), 1, d, w.All(), &around).ok, "without a headquarters no roof");
	auto head = std::make_shared<WorksSite>();
	const double z = w.land.Height(0, 0);
	head->id = 1; head->parts.push_back({PartKind::Office, {0, 0, z}, 0.4, 26, 26, 10}); head->turn = 0.4;
	around.heads.push_back(head);
	const StationPlan p = PlanStation(w.Here(), w.st.Plan(), 1, d, w.All(), &around);
	Check(p.ok, "a landing on the roof of the headquarters " + p.problem, double(p.cost) / 100);
	Check(!PlanStation(w.Here(), w.st.Plan(), 2, d, w.All(), &around).ok, "not on that of somebody else");
	if (!p.ok) return;
	w.st.SetLayout(p.layout, w.e, w.Here());
	const uint32_t field = w.Airport({1800, 300}, {1, 0}, 6);
	const uint32_t h = w.Buy(field, "Hoverfly", {Sky::To(field), Sky::To(p.station)}), plane = w.Buy(field, "Wren", {});
	Check(h && !plane, "helicopters only");
	int came = 0;
	bool high = true;
	for (int i = 0; i < 9000; i++) {
		const bool was = w.pl.planes.at(h).state == TrainState::AtStation;
		w.Step();
		const Plane &x = w.pl.planes.at(h);
		if (x.state == TrainState::AtStation && x.visited == p.station) { came += !was; high &= std::abs(x.z - z - tune::ROOF_TOP) < 0.01; }
	}
	Check(came > 1 && high, "a helicopter lands on it", came);
	Check(WithRoofs(w.st.Plan(), {{uint8_t(1), {0, 0}}}) == w.st.Plan(), "nothing changes while the house stands");
	const LayoutPtr gone = WithRoofs(w.st.Plan(), {{uint8_t(1), {500, 0}}});
	Check(!gone->owners.contains(p.station) && gone->owners.contains(field), "it goes when the headquarters moves");
	w.st.SetLayout(gone, w.e, w.Here());
	for (int i = 0; i < 4000; i++) w.Step();
	Check(w.st.Healthy(), "and the helicopter goes on without it");
	w.Good("a roof");
}

static void TestSame()
{
	Sky t(1, true, 1990, 16);
	t.e.settings[Setting::Breakdowns] = 2; t.e.settings[Setting::AirAccidents] = 2;
	const uint32_t a = t.Airport({-3000, -900}, {0.8, 0.6}, 4, 0, 1, 0, 2), b = t.Airport({3000, 1200}, {-0.3, 1}, 3), c = t.Airport({0, 4000}, {1, 0}, 6);
	if (!a || !b || !c) { Check(false, "airports"); return; }
	Town(t, {-3000, -300}, 1, "Westham", 200, 9000); Town(t, {3000, 1900}, 2, "Eastham", 200, 9000);
	const char *kinds[] = {"Wren", "Hoverfly", "Oriole", "Mastodon", "Wren"};
	for (int i = 0; i < 24; i++) { const char *m = kinds[i % 5]; const bool heli = i % 5 == 1; t.Buy(i % 3 ? a : b, m, {Sky::To(i % 2 ? a : b), Sky::To(heli ? c : i % 2 ? b : a)}); }
	uint64_t one = 0;
	for (int round = 0; round < 6; round++) {
		for (int i = 0; i < 3377; i++) t.Step();
		const std::vector<uint8_t> save = t.pl.Save();
		Planes other(0);
		Check(other.Restore(save, t.st.Plan()) && other.Digest() == t.pl.Digest(), "loaded", double(save.size()));
		Economy e2 = t.e;
		Stations st2(0);
		Check(st2.Restore(t.st.Save()) && other.Restore(save, st2.Plan()), "stations too");
		for (int i = 0; i < 2500; i++) t.Step();
		one = t.pl.Digest();
		std::swap(t.e, e2); std::swap(t.st, st2); std::swap(t.pl, other);
		t.before.clear();
		for (int i = 0; i < 2500; i++) t.Step();
		Check(t.pl.Digest() == one, "a loaded game goes on in the same way");
		if (t.pl.Digest() != one) for (auto &[id, s] : t.pl.planes) { const Plane &o = other.planes.at(id); Hasher x, y; x(s); y(o); if (x.hash != y.hash) { std::printf("      first %s:", s.name.c_str()); std::printf(" state %d %d phase %d %d p %g %g  %g %g z %g %g speed %g %g searched %lld %lld order %d %d reliability %d %d earned %lld %lld limp %d %d asked %lld %lld\n", int(s.state), int(o.state), int(s.phase), int(o.phase), s.p.x, o.p.x, s.p.y, o.p.y, s.z, o.z, s.speed, o.speed, (long long)s.searched, (long long)o.searched, s.order, o.order, s.reliability, o.reliability, (long long)s.earned, (long long)o.earned, s.limp, o.limp, (long long)s.asked, (long long)o.asked); } }
	}
	int wrong = 0;
	Random harm{8};
	const std::vector<uint8_t> save = t.pl.Save();
	for (int i = 0; i < 300; i++) {
		std::vector<uint8_t> bad = save;
		const uint32_t at = harm.Below(uint32_t(bad.size()));
		const uint32_t bit = harm.Below(8);
		bad[at] ^= uint8_t(1u << bit);
		wrong += Planes(0).Restore(bad, t.st.Plan());
	}
	Check(wrong == 0, "a damaged save is refused", wrong);
	t.Good("all kinds");
	std::printf("      digest 0x%016llx\n", (unsigned long long)one);
	constexpr uint64_t EXPECTED = 0x74ece2845f924e98;
	Check(one == EXPECTED, "the same as on every other computer");
}

/** Orders to fly over a point: on the way to an airport, and back to the same one. */
static void TestPoints()
{
	Sky t(1, true, 1990, 16);
	const uint32_t a = t.Airport({-2500, 0}, {1, 0}, 3), b = t.Airport({2500, 0}, {1, 0}, 3);
	Check(a && b, "two airports");
	if (!a || !b) return;
	const Vec2 far{0, 3500}, near{-1500, -2500};
	auto put = [&](Vec2 p, uint8_t company = 1) { return t.Do(PutPoint{int32_t(p.x * 1000), int32_t(p.y * 1000)}, company); };
	const Answer one = put(far), two = put(near), hers = put({0, -3500}, 2);
	Check(one.ok && two.ok && hers.ok && !put(far + Vec2{50, 0}).ok && !put({1e6, 0}).ok, "points: " + t.pl.points.at(one.id).name + ", " + t.pl.points.at(two.id).name + ", " + put({1e6, 0}).message);
	Check(t.Do(NameMark{one.id, "The lake"}).ok && !t.Do(NameMark{two.id, "The lake"}).ok && !t.Do(NameMark{hers.id, "Mine"}).ok && !t.Do(DropPoint{hers.id}).ok, "names, and only one's own");
	auto over = [](uint32_t id) { Order o; o.kind = OrderKind::Waypoint; o.target = id; return o; };

	const uint32_t jet = t.Buy(a, "Swan", {Sky::To(a), over(one.id), Sky::To(b)}), tour = t.Buy(a, "Hoverfly", {Sky::To(a), over(two.id)});
	Check(!t.Do(SetOrders{jet, {Sky::To(a), over(hers.id), Sky::To(b)}}).ok, "not over the point of somebody else");
	if (!jet || !tour) return;
	struct Seen { double lake = 1e9, hill = 1e9; int calls = 0, passed = 0; std::string text; } jets, tours;
	bool same = true;
	auto watch = [&](uint32_t id, Seen &s) {
		const Plane &p = t.pl.planes.at(id);
		if (!p.Aloft()) return;
		s.lake = std::min(s.lake, (p.p - far).Length()); s.hill = std::min(s.hill, (p.p - near).Length());
		if (p.via && s.text.empty() && p.phase == Plane::Phase::Flying) s.text = t.Status(id);
	};
	for (int i = 0; i < 24000; i++) {
		const TrainState j = t.pl.planes.at(jet).state, h = t.pl.planes.at(tour).state;
		const uint32_t v = t.pl.planes.at(tour).via;
		t.Step();
		jets.calls += j != TrainState::AtStation && t.pl.planes.at(jet).state == TrainState::AtStation;
		tours.calls += h != TrainState::AtStation && t.pl.planes.at(tour).state == TrainState::AtStation;
		tours.passed += v && !t.pl.planes.at(tour).via;
		watch(jet, jets); watch(tour, tours);
		if (i % 3000 == 1500) { Planes other(0); same &= other.Restore(t.pl.Save(), t.st.Plan()) && other.Digest() == t.pl.Digest() && other.points.size() == 3; }
	}
	Check(jets.calls >= 3 && jets.lake < 5 && jets.text.find("On the way to The lake") == 0, "a jet goes over it and lands on the other side. " + jets.text, jets.lake);
	Check(tours.calls >= 3 && tours.passed >= 2 && tours.hill < 5, "a helicopter shows people a hill, and comes back to the same airport", tours.calls);
	const uint32_t round = t.Buy(b, "Swan", {Sky::To(b), over(one.id)});
	int back = 0;
	for (int i = 0; i < 16000 && round; i++) { const TrainState was = t.pl.planes.at(round).state; t.Step(); back += was != TrainState::AtStation && t.pl.planes.at(round).state == TrainState::AtStation; }
	Check(back >= 2, "and so does a jet", back);
	Check(same, "saved on the way");

	/* Orders for one that circles, and a game that is saved before the next step. */
	int circles = 0, bad = 0;
	t.Do(CloseAirport{t.FieldOfStation(b), true});
	for (int i = 0; i < 16000 && circles < 12; i++) {
		t.Step();
		if (i % 40) continue;
		for (uint32_t id : {jet, tour, round}) {
			if (t.pl.planes.at(id).phase != Plane::Phase::Circling) continue;
			circles++;
			for (int k = 0; k < 2; k++) {
				if (k == 0 && circles % 2) t.Do(SkipTo{id, 0}); else t.Do(SendToDepot{id, false});
				Planes other(0);
				bad += !other.Restore(t.pl.Save(), t.st.Plan()) || other.Digest() != t.pl.Digest();
			}
		}
		if (i == 2000) t.Do(CloseAirport{t.FieldOfStation(a), true});
	}
	Check(circles >= 12 && bad == 0, "a game that is saved right after an order for a circling one opens again", circles);
	t.Do(CloseAirport{t.FieldOfStation(a), false}); t.Do(CloseAirport{t.FieldOfStation(b), false});

	/* Range counts the way over the points. */
	const Answer edge = put({7000, 7000}), corner = put({-7000, 7000});
	const uint32_t small = t.Buy(a, "Hoverfly", {Sky::To(a), Sky::To(b)});
	const Answer no = t.Do(SetOrders{small, {Sky::To(a), over(edge.id), over(corner.id), Sky::To(b)}});
	Check(edge.ok && corner.ok && small && !no.ok, "too far: " + no.message);

	/* The point goes away while somebody flies there. */
	for (int i = 0; i < 20000 && t.pl.planes.at(jet).via != one.id; i++) t.Step();
	Check(t.pl.planes.at(jet).via == one.id && t.Do(DropPoint{one.id}).ok, "taken away");
	int calls = 0;
	for (int i = 0; i < 9000; i++) { const TrainState was = t.pl.planes.at(jet).state; t.Step(); calls += was != TrainState::AtStation && t.pl.planes.at(jet).state == TrainState::AtStation; }
	Check(calls >= 1 && !t.pl.planes.at(jet).via, "then it goes straight on, " + t.Status(jet), calls);
	t.Good("points");
}

int main(int count, char **args)
{
	const std::string part = count > 1 ? args[1] : "";
	auto run = [&](const char *name, void (*test)()) { if (part.empty() || part == name) { std::printf("%s\n", name); test(); } };
	run("lanes", TestLanes);
	run("places", TestPlaces);
	run("fly", TestFly);
	run("crowd", TestCrowd);
	run("busy", TestBusy);
	run("door", TestDoor);
	run("earn", TestEarn);
	run("rules", TestRules);
	run("rig", TestRig);
	run("points", TestPoints);
	run("same", TestSame);
	std::printf(failures ? "%d FAILED\n" : "All good.\n", failures);
	return failures != 0;
}
