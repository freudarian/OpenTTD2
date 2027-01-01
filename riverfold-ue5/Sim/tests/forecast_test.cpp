// Riverfold: checks of travel times before and after building, of stricter limits, of drafts for later, and of demolishing along a line.
// forecast_test PART runs one of: ride, lines, limits, keep, along, water. Without a part it runs all.
#include "common.h"
#include "rv/forecast.h"
#include "rv/save.h"
#include "rv/survey.h"
#include <fstream>

static World NewWorld(uint32_t seed, int size, int rivals = 0)
{
	MapChoices c;
	c.seed = seed; c.width = c.depth = size;
	NewGame g;
	g.map = MapPlan::Make(c, Threads);
	g.settings[Setting::Unlimited] = 1;
	g.settings[Setting::Rivals] = rivals;
	g.settings[Setting::RivalMonths] = 1;
	g.settings[Setting::FirstYear] = 1960;
	return World(g, Threads);
}
static Course Flat(double metres, double limit, double slope = 0)
{
	Course c;
	for (double s = 0; s <= metres; s += c.step) { c.at.push_back({s, 0}); c.z.push_back(s * slope); c.limit.push_back(limit); }
	return c;
}

static void TestRide()
{
	Rider r;
	r.top = 20; r.length = 100; r.pull = 0.5; r.power = 5; r.inertia = 1; r.quickest = 0.5; r.braking = 0.5; r.creep = 1;
	const Journey flat = JourneyOver(Flat(4000, 100), r);
	/* By hand: 10 m/s after 20 s and 100 m; from there with 5 W for each kilogram: 150 / 5 = 30 s to 20 m/s, over 466.7 m; braking 40 s over 400 m; the rest at 20 m/s. */
	const double hand = 20 + 30 + 40 + (4000 - 100 - 1400.0 / 3 - 400) / 20;
	Check(flat.ok && std::abs(flat.seconds - hand) < 2, "the time on a level line, by hand " + std::to_string(hand), flat.seconds);
	Course bend = Flat(4000, 100);
	for (size_t i = 500; i < 510; i++) bend.limit[i] = 8;
	const Journey slow = JourneyOver(bend, r);
	Check(slow.seconds > flat.seconds + 15 && std::abs(slow.slowest - 8) < 0.1 && std::abs(slow.where.x - 2060) < 100, "one tight bend holds it up, until its end has passed", slow.seconds);
	const Journey hill = JourneyOver(Flat(4000, 100, 0.02), r), steep = JourneyOver(Flat(4000, 100, 0.06), r);
	Check(hill.seconds > flat.seconds && !hill.heavy && steep.heavy && steep.seconds > 3000, "hills cost time, and one is too steep", hill.seconds);
	Check(!JourneyOver({}, r).ok && !JourneyOver(Flat(100, 10), {}).ok, "nothing gives nothing");
	/* Rivals ask for the way between two places where somebody may have taken the road away. */
	const Network none;
	Check(WayAlong(none, {}, {}, Kind::Road, 1000, false).empty(), "without a road there is no way");
}

/** One bus and one train, each alone on a line of its own: nothing is in the way, so they need the time that is expected. */
static void TestAlone()
{
	World w = NewWorld(31, 8);
	w.Do({1, EconomyCommand{ChangeSetting{Setting::Breakdowns, 0}}}, Threads);
	std::string why;
	auto all = [&](std::initializer_list<Command> commands, std::vector<uint32_t> &made) {
		for (const Command &c : commands) { const Result r = w.Do(c, Threads); if (!r.ok) { why = r.message; return false; } made.push_back(r.id); }
		return true;
	};
	/* The first place where all of it fits. */
	auto somewhere = [&](Kind kind, double length, std::vector<uint32_t> &made, const std::function<bool(Vec2, Vec2, const Command &)> &build) {
		for (double y = -3000; y < 3000; y += 310) for (double x = -3000; x < 3000; x += 290) {
			const Vec2 a{x, y}, b{x + length, y};
			if (w.land.Height(x, y) < 5 || w.land.Height(b.x, y) < 5 || !w.Net()->Near(x - 50, y - 200, x + length + 50, y + 200).empty()) continue;
			const Command c = Line(kind, a, b);
			if (const Plan p = MakePlan(w.land, *w.Net(), *w.Houses(), std::get<Build>(c.what).draft, w.Around().get()); !p.ok || p.tunnel_length > 0 || p.bridge_length > 0) continue;
			if (build(a, b, c)) return true;
			for (size_t i = 0; i < made.size(); i++) w.Do({1, Undo{}}, Threads);
			made.clear();
		}
		return false;
	};
	auto orders = [](uint32_t from, uint32_t to) { Order there, back; there.target = to; back.target = from; return std::vector<Order>{there, back}; };
	const int32_t year = w.Money()->Today().year;
	std::vector<uint32_t> bus, train;
	auto stop = [](Vec2 p) { StationDraft d; d.kind = StopKind::Bus; d.ax = Mm(p.x); d.ay = Mm(p.y); d.join = JOIN_NONE; return Command{1, BuildStation{d}}; };
	uint16_t model = 0;
	while (RoadModels()[model].tram || RoadModels()[model].load != Cargo::People || !OnSale(RoadModels()[model], year)) model++;
	bool ok = somewhere(Kind::Road, 900, bus, [&](Vec2 a, Vec2 b, const Command &c) { return all({c, stop(a + Vec2{120, 5}), stop(b + Vec2{-120, 5}), {1, BuildRoads{{RoadTool::Yard, Mm(a.x + 450), Mm(a.y + 5), Rule::Auto}}}}, bus); });
	if (ok) ok = all({{1, TrafficCommand{BuyRoad{bus[3], model}}}}, bus) && all({{1, TrafficCommand{SetOrders{bus[4], orders(bus[1], bus[2])}}}, {1, TrafficCommand{RunTrain{bus[4], true}}}}, bus);
	Check(ok, "a road with two stops and a bus " + (ok ? "" : why));

	/* Two stops in the middle of a long road: it can only turn round at the ends. */
	std::vector<uint32_t> far_bus;
	bool turns = ok && somewhere(Kind::Road, 1400, far_bus, [&](Vec2 a, Vec2 b, const Command &c) { return all({c, stop(a + Vec2{550, 5}), stop(b + Vec2{-550, 5}), {1, BuildRoads{{RoadTool::Yard, Mm(a.x + 300), Mm(a.y + 5), Rule::Auto}}}}, far_bus); });
	if (turns) turns = all({{1, TrafficCommand{BuyRoad{far_bus[3], model}}}}, far_bus) && all({{1, TrafficCommand{SetOrders{far_bus[4], orders(far_bus[1], far_bus[2])}}}, {1, TrafficCommand{RunTrain{far_bus[4], true}}}}, far_bus);
	Check(turns, "a long road with two stops in the middle " + (turns ? "" : why));

	auto station = [](Vec2 p, Vec2 q) { StationDraft d; d.ax = Mm(p.x); d.ay = Mm(p.y); d.bx = Mm(q.x); d.by = Mm(q.y); d.join = JOIN_NONE; return Command{1, BuildStation{d}}; };
	auto named = [](const char *name) { uint16_t i = 0; while (std::strcmp(TrainModels()[i].name, name)) i++; return i; };
	const Vec2 far{130, 0};
	bool rails = ok && somewhere(Kind::Track, 1500, train, [&](Vec2 a, Vec2 b, const Command &) {
		RailDraft shed;
		shed.tool = RailTool::Depot; shed.ax = Mm(a.x - 95); shed.ay = Mm(a.y);
		return all({station(a, a + far), station(b - far, b), Line(Kind::Track, a + far, b - far), Line(Kind::Track, a, a - Vec2{90, 0}), {1, BuildRails{shed}}}, train);
	});
	if (rails) rails = all({{1, TrainCommand{BuyTrain{w.Rail()->Plan()->depots.begin()->first, {named("Lantern")}, 0}}}}, train) && all({{1, TrainCommand{SetOrders{train[5], orders(train[0], train[1])}}}, {1, TrainCommand{RunTrain{train[5], true}}}}, train);
	Check(rails, "a track with two stations and a train " + (rails ? "" : why));
	if (!ok || !rails) return;

	const Parallel parallel = Threads;
	for (int i = 0; i < 9000; i++) { w.Step(&parallel); w.changed.clear(); }
	for (Kind kind : {Kind::Road, Kind::Track}) {
		const LineLook look = LookAtLine(w, kind, kind == Kind::Road ? w.Roads()->vehicles.at(bus[4]).list : w.Rail()->trains.at(train[5]).list);
		const double part = look.expected ? double(look.real) / look.expected : 0;
		std::printf("  %s alone: %d s expected, %d s real. %s\n", kind == Kind::Track ? "train" : "bus", look.expected, look.real, look.advice.c_str());
		Check(look.ok && look.vehicles == 1 && part > 0.8 && part < 1.4, "alone it needs about the time that is expected", part);
	}
	if (turns) {
		for (int i = 0; i < 16000; i++) { w.Step(&parallel); w.changed.clear(); } // The time of a ride is an average of the last ones.
		const LineLook look = LookAtLine(w, Kind::Road, w.Roads()->vehicles.at(far_bus[4]).list);
		std::printf("  bus in the middle: %d s expected, %d s real. %s\n", look.expected, look.real, look.advice.c_str());
		Check(look.ok && look.advice.find("it drives") != std::string::npos, "where it can only turn round far away, that is the advice");
	}
}

/** A line that loses money is seen without its colour, also on the same track as a good one. */
static void TestPieces()
{
	using Pay = Earnings::Pay;
	auto parts = [](std::initializer_list<Pay> pays, double from = 0, bool forward = true) {
		std::string out;
		Earnings::Bit bit{0, from, forward};
		for (Pay p : pays) bit.pays |= uint8_t(1 << int(p));
		EachPiece(bit, 95, 20, [&](double a, double b, Pay pay) { out += a < 0 || b > 95 || b <= a ? '!' : "nlw-"[int(pay)]; });
		return out;
	};
	Check(parts({}) == "" && parts({Pay::Well}) == "w" && parts({Pay::New, Pay::Little, Pay::Well}) == "w" && parts({Pay::New}) == "n", "one colour where all is well");
	Check(parts({Pay::Loses}) == "---" && parts({Pay::Loses, Pay::Little}) == "-l-l-" && parts({Pay::Loses, Pay::Little}, 30, false) == "l-l-l-", "dashes where a line loses money, and the other line between them");
}

static void TestLines()
{
	/* A game that was saved with vehicles of the computer. */
	int lines = 0, known = 0, near = 0, shown = 0;
	for (const char *name : {"/version5.save", "/version3.save"}) {
		std::string why;
		std::ifstream in(std::string(DATA) + name, std::ios::binary);
		auto w = Unpack(std::vector<uint8_t>((std::istreambuf_iterator<char>(in)), {}), Threads, why);
		Check(w != nullptr, "opens " + why);
		if (!w) return;
		for (int i = 0; i < 6000; i++) w->Step();
		const uint64_t before = w->Digest();
		for (Kind kind : {Kind::Track, Kind::Road}) {
			const Dispatch &all = kind == Kind::Track ? static_cast<const Dispatch &>(*w->Rail()) : static_cast<const Dispatch &>(*w->Roads());
			for (auto &[id, l] : all.lists) {
				const LineLook look = LookAtLine(*w, kind, id);
				if (!look.ok || !look.expected) continue; // Somebody took its road away.
				lines++;
				const double part = look.expected ? double(look.real) / look.expected : 0;
				/* How long others hold it up depends on the whole game. But nobody is much faster than with a free way. */
				known += look.expected > 0; near += look.expected > 0 && part > 0.75;
				if (shown++ < 14) std::printf("  %s %u: %d vehicles, %d s expected, %d s real, room %lld. %s\n", kind == Kind::Track ? "track" : "road", id, look.vehicles, look.expected, look.real, (long long)look.room, look.advice.c_str());
			}
		}
		/* The colours of profit: each company sees its own lines, where they run. */
		size_t roads = 0, foreign = 0;
		for (auto &[id, c] : w->Money()->companies) for (auto &[edge, bit] : EarningsOf(*w, id).edges) { roads++; foreign += !w->Net()->GetEdge(edge) || !bit.pays || bit.pays >> int(Earnings::Pay::COUNT); }
		Check(roads > 3 && foreign == 0, "the lines of companies are shown on roads and tracks that are there", double(roads));
		Check(w->Digest() == before, "looking changes nothing");
	}
	Check(lines > 3 && known * 3 >= lines * 2 && near == known, "the time with a free way is known for most lines, and nobody is faster", lines ? double(known) / lines : 0);
	TestAlone();
	TestPieces();
}

/** A free line of about this length on level land, from a on. */
static bool FindLine(World &w, Kind kind, double length, Command &out, Vec2 &a, Vec2 &b)
{
	for (double y = -3000; y < 3000; y += 310) for (double x = -3000; x < 3000; x += 290) {
		a = {x, y}; b = {x + length, y};
		if (w.land.Height(x, y) < 5 || w.land.Height(b.x, y) < 5 || !w.Net()->Near(x - 50, y - 200, x + length + 50, y + 200).empty()) continue;
		out = Line(kind, a, b);
		if (const Plan p = MakePlan(w.land, *w.Net(), *w.Houses(), std::get<Build>(out.what).draft, w.Around().get()); p.ok && p.tunnel_length == 0 && p.bridge_length == 0) return true;
	}
	return false;
}

static void TestLimits()
{
	World w = NewWorld(31, 8);
	Command c;
	Vec2 a, b;
	Check(FindLine(w, Kind::Track, 700, c, a, b), "a place for a track");
	/* A bend: it leaves a to the side. */
	Draft d = std::get<Build>(c.what).draft;
	auto plan = [&](const Draft &x) { return MakePlan(w.land, *w.Net(), *w.Houses(), x, w.Around().get()); };
	d.has_dir = true; d.dx = d.ax + 100000; d.dy = d.ay + 90000;
	const Plan free = plan(d);
	d.own_radius = 2500;
	const Plan strict = plan(d);
	Check(free.path.length > 0 && free.radius < 2500 && !strict.ok && strict.problem.find("2500 m") != std::string::npos, "a bend that is tighter than the own limit: " + strict.problem, free.radius);
	d.own_radius = 0; d.own_grade = 2;
	const Plan level = plan(d);
	Check(!level.ok || level.grade <= 0.002 * 1.05, "and a slope: " + level.problem, level.grade);
	Draft wild = d;
	wild.own_radius = -2000000000; wild.own_grade = 2000000000;
	Check(plan(wild).problem == free.problem, "strange limits do nothing");
	/* What the preview says about time. */
	std::string name;
	const Rider train = UsualRider(w, 1, Kind::Track, Rail::Plain, name);
	const Journey j = JourneyOver(CourseOf(plan(std::get<Build>(c.what).draft)), train);
	Check(train.Good() && j.ok && j.seconds > 20 && j.seconds < 200, "a ride in the preview with " + name, j.seconds);
	const Result r = w.Do(c, Threads);
	const Journey k = JourneyOver(CourseOf(*w.Net(), a + Vec2{2, 0}, b - Vec2{2, 0}, Kind::Track), train);
	Check(r.ok && k.ok && std::abs(k.seconds - j.seconds) < 4, "is the same when it is built " + r.message, k.seconds);
	const Rider bus = UsualRider(w, 1, Kind::Road, Rail::Plain, name);
	Check(bus.Good(), "a road vehicle: " + name, bus.top * 3.6);
	size_t pieces = 0;
	bool good = true;
	for (const EdgePtr &e : w.Net()->edges) if (e) {
		const std::vector<LimitPiece> all = LimitsOn(*e);
		pieces += all.size();
		good &= !all.empty() && all.front().from == 0 && std::abs(all.back().to - e->Length()) < 0.01;
		for (size_t i = 1; i < all.size(); i++) good &= all[i].from == all[i - 1].to && all[i].kmh != all[i - 1].kmh;
	}
	Check(good, "limits cover each line", double(pieces));
}

static void TestKeep()
{
	World w = NewWorld(31, 4);
	Draft d;
	d.kind = Kind::Track; d.ax = 0; d.ay = 0; d.bx = Mm(300); d.by = Mm(20); d.own_radius = 500;
	Draft e = d;
	e.ax = d.bx; e.ay = d.by; e.bx = Mm(700); e.by = Mm(90);
	Result r = w.Do({1, KeepDrafts{0, "Around the hill", {d, e}}}, Threads);
	const uint32_t id = r.id;
	Check(r.ok && id && w.Drafts().at(id).drafts.size() == 2, "kept " + r.message);
	Check(!w.Do({1, KeepDrafts{0, "", {}}}, Threads).ok && !w.Do({1, KeepDrafts{99, "x", {d}}}, Threads).ok && !w.Do({1, KeepDrafts{0, "a\nb", {d}}}, Threads).ok, "strange ones are refused");
	w.Do({0, EconomyCommand{StartCompany{}}, 0}, Threads);
	const uint8_t other = w.Money()->companies.rbegin()->first;
	Check(other != 1 && !w.Do({other, KeepDrafts{id, "", {}}, other}, Threads).ok, "another company leaves it alone");
	std::string why;
	auto copy = Unpack(Pack(*w.Freeze(), {}, 1, Threads), Threads, why, {}, w.Map());
	Check(copy && copy->Digest() == w.Digest() && copy->Drafts().at(id).drafts[1] == e && copy->Drafts().at(id).name == "Around the hill", "saved and loaded " + why);
	const uint64_t two = w.Digest();
	r = w.Do({1, KeepDrafts{id, "", {e}}}, Threads);
	Check(r.ok && w.Drafts().at(id).drafts.size() == 1 && w.Drafts().at(id).name == "Around the hill" && w.Digest() != two, "a part is built, the rest stays");
	{
		int kept = 0;
		for (int k = 0; k < 5; k++) {
			Draft odd = d;
			if (k == 0) odd.bridge = BridgeKind::COUNT; else if (k == 1) odd.rail = Rail(200); else if (k == 2) odd.road = RoadKind::COUNT; else if (k == 3) odd.wish = Draft::Wish(9); else odd.beside = Draft::Beside::COUNT;
			kept += w.Do({1, KeepDrafts{0, "", {odd}}}, Threads).ok;
		}
		Check(kept == 0, "unknown kinds of bridges, tracks and roads are refused", kept);
	}
	for (int i = 0; i < KEPT_MOST + 5; i++) r = w.Do({1, KeepDrafts{0, "", {d}}}, Threads);
	Check(!r.ok && int(w.Drafts().size()) == KEPT_MOST, "not without end: " + r.message, double(w.Drafts().size()));
	Check(w.Do({1, KeepDrafts{id, "", {}}}, Threads).ok && !w.Drafts().contains(id), "thrown away");
}

static void TestAlong()
{
	World w = NewWorld(31, 8);
	Command c;
	Vec2 a, b;
	Check(FindLine(w, Kind::Track, 900, c, a, b), "a place for a track");
	Check(w.Do(c, Threads).ok, "a track");
	const uint64_t whole = w.Digest();
	auto length = [&] { double sum = 0; for (const EdgePtr &e : w.Net()->edges) if (e && e->kind == Kind::Track) sum += e->Length(); return sum; };
	const double before = length();
	Clear part;
	part.ax = Mm(a.x + 200); part.ay = Mm(a.y + 3); part.bx = Mm(a.x + 500); part.by = Mm(a.y - 3); part.along = true;
	const ClearPlan plan = PlanClear(*w.Net(), *w.Around(), part);
	double gone = 0;
	for (const ClearPlan::Piece &p : plan.pieces) gone += p.to - p.from;
	Check(plan.ok && gone > 290 && gone < 330, "the part between two clicks " + plan.problem, gone);
	Result r = w.Do({1, part}, Threads);
	Check(r.ok && std::abs(before - length() - gone) < 1, "goes " + r.message, before - length());
	Check(w.Do({1, Undo{}}, Threads).ok && std::abs(length() - before) < 0.01, "and comes back", double(whole & 0));
	part.bx = Mm(a.x + 200); part.by = Mm(a.y + 400);
	r = w.Do({1, part}, Threads);
	Check(!r.ok, "not where there is no line: " + r.message);
	/* Streets of a town, over some crossings. Whatever stays, says why. */
	const TownData *town = nullptr;
	for (auto &[id, t] : w.Cities()->list) if (!town || t.people > town->people) town = &t;
	for (auto &[id, t] : w.Cities()->list) w.Service()->Judge(id, 1, 900);
	const Vec2 p = town->Centre();
	const Hit from = w.Net()->Nearest(p, 100, Kind::Road);
	Vec2 end{};
	for (const EdgePtr &e : w.Net()->edges) if (e && e->kind == Kind::Road && std::abs((e->path.At(e->Length() / 2) - p).Length() - 350) < 60) end = e->path.At(e->Length() / 2);
	const Vec2 start = w.Net()->GetEdge(from.edge)->path.At(from.s);
	Clear streets;
	streets.ax = Mm(start.x); streets.ay = Mm(start.y); streets.bx = Mm(end.x); streets.by = Mm(end.y); streets.along = true;
	const ClearPlan many = PlanClear(*w.Net(), *w.Around(), streets);
	const size_t homes = w.Homes()->Count();
	r = w.Do({1, streets}, Threads);
	Check(many.pieces.size() > 1 && r.ok && w.Homes()->Count() == homes, "over crossings, and houses stay: " + r.message, double(many.pieces.size()));
}

static void TestWater()
{
	World w = NewWorld(29, 8);
	const Vec2 half = w.Map()->Half();
	auto count = [&](const std::vector<uint32_t> &map, int key) { size_t n = 0; for (uint32_t x : map) n += x == KeysOfWater()[size_t(key)].rgb; return n; };
	const std::vector<uint32_t> small = DrawWater(w, {12, 40, 40}, half * -1, half, 512, 512), large = DrawWater(w, {100, 300, 300}, half * -1, half, 512, 512);
	Check(small.size() == 512 * 512 && count(small, 0) > count(large, 0) && count(small, 2) < count(large, 2) && count(small, 1) == 0, "a small ship can go to more places", double(count(small, 0)));
	/* From the largest water. */
	const SeaPtr sea = w.Fleet()->SeaFor({12, 40, 40});
	Vec2 best{};
	std::map<int, int> sizes;
	for (int32_t p : sea->part.All()) if (p >= 0) sizes[p]++;
	int part = -1;
	for (auto &[p, n] : sizes) if (part < 0 || n > sizes[part]) part = p;
	for (size_t i = 0; i < sea->part.size(); i++) if (sea->part[i] == part) best = sea->chart->PointOf(int(i));
	const std::vector<uint32_t> from = DrawWater(w, {12, 40, 40}, half * -1, half, 512, 512, &best);
	Check(count(from, 0) > 0 && count(from, 0) + count(from, 1) == count(small, 0), "from one place, some water is cut off", double(count(from, 1)));
	const Vec2 land{1e6, 1e6};
	Check(count(DrawWater(w, {12, 40, 40}, half * -1, half, 64, 64, &land), 0) == 0 && DrawWater(w, {12, 40, 40}, half, half * -1, 8, 8).size() == 64, "strange places do no harm");
}

int main(int argc, char **argv)
{
	const std::string part = argc > 1 ? argv[1] : "";
	const std::pair<const char *, void (*)()> parts[] = {{"ride", TestRide}, {"lines", TestLines}, {"limits", TestLimits}, {"keep", TestKeep}, {"along", TestAlong}, {"water", TestWater}};
	for (auto &[name, run] : parts) if (part.empty() || part == name) run();
	std::printf("%d failed\n", failures);
	return failures != 0;
}
