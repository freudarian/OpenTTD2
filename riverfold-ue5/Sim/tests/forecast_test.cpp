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
}

static void TestLines()
{
	/* A game that was saved with vehicles of the computer. */
	int lines = 0, near = 0, shown = 0;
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
				near += part > 0.75 && part < 1.6;
				if (shown++ < 14) std::printf("  %s %u: %d vehicles, %d s expected, %d s real, room %lld. %s\n", kind == Kind::Track ? "track" : "road", id, look.vehicles, look.expected, look.real, (long long)look.room, look.advice.c_str());
			}
		}
		Check(w->Digest() == before, "looking changes nothing");
	}
	Check(lines > 3 && near * 3 >= lines * 2, "most lines need about the time that is expected", lines ? double(near) / lines : 0);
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
	const Rider train = UsualRider(w, 1, Kind::Track, name);
	const Journey j = JourneyOver(CourseOf(plan(std::get<Build>(c.what).draft)), train);
	Check(train.Good() && j.ok && j.seconds > 20 && j.seconds < 200, "a ride in the preview with " + name, j.seconds);
	const Result r = w.Do(c, Threads);
	const Journey k = JourneyOver(CourseOf(*w.Net(), a + Vec2{2, 0}, b - Vec2{2, 0}, Kind::Track), train);
	Check(r.ok && k.ok && std::abs(k.seconds - j.seconds) < 4, "is the same when it is built " + r.message, k.seconds);
	const Rider bus = UsualRider(w, 1, Kind::Road, name);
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
