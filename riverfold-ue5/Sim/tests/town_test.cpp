// Riverfold: checks of towns: streets, houses, growth and the council.
// town_test PART runs one part. The parts are in main().
#include "common.h"
#include "rv/save.h"
#include "rv/scenic.h"
#include "rv/woods.h"

static bool SoundTowns(const World &w, std::string &why, bool dug = false);
static void Sound(const World &w, const char *what)
{
	std::string why;
	bool ok = Healthy(w, why) && SoundTowns(w, why);
	Check(ok, what + (" " + why));
	int hang = 0;
	for (const EdgePtr &e : w.Net()->edges) if (e && e->kind == Kind::Road) hang += (e->cut_a > 0 && !OnGround(*e, 0, e->cut_a)) + (e->cut_b > 0 && !OnGround(*e, e->Length() - e->cut_b, e->Length()));
	Check(hang == 0, "and no crossing holds a piece of a bridge", hang);
}

static const Parallel Threads0 = Threads;
static NewGame Game(uint32_t seed, int size = 6, Climate climate = Climate::Mild, Pattern pattern = Pattern::Loose)
{
	MapChoices c;
	c.seed = seed; c.width = c.depth = size; c.climate = climate;
	NewGame g;
	g.map = MapPlan::Make(c, Threads);
	g.towns.pattern = pattern;
	g.settings[Setting::Unlimited] = 1;
	g.settings[Setting::Rivals] = 0;
	return g;
}

/** Everything that must hold for buildings at any time. */
static bool SoundTowns(const World &w, std::string &why, bool dug)
{
	char text[200];
	auto bad = [&](const char *what, const Building &b, double value) { std::snprintf(text, sizeof text, "%s: %s %u at %.1f, %.1f: %.3f", what, SpecOf(b.kind).name, b.id, b.p.x, b.p.y, value); why = text; return false; };
	const Buildings &all = w.Cities()->buildings;
	NetworkPtr net = w.Net();
	size_t count = 0;
	for (auto &[cell, list] : all.Cells()) for (const BuildingPtr &b : *list) {
		count++;
		const Vec2 p = b->p.XY(), f = b->Front(), l = f.Left();
		for (const BuildingPtr &o : all.Near(p - Vec2{100, 100}, p + Vec2{100, 100})) if (o->id != b->id && Overlap(*b, *o, -0.05)) return bad("two buildings overlap", *b, o->id);
		for (uint32_t id : net->Near(p.x - 70, p.y - 70, p.x + 70, p.y + 70)) {
			const Edge &e = *net->GetEdge(id);
			for (size_t k = 0; k < e.line.size(); k++) if (e.bridge[k] != uint8_t(Bed::Tunnel) || e.z[k] > b->p.z - b->base - 6) if (double d = b->Distance(e.line[k]); d < (e.kind == Kind::Road ? RulesOf(e).side : 2.2) && e.z[k] < b->p.z + 4) return bad("a house on a road", *b, d);
		}
		for (const SitePtr &s : *w.Money()->Sites()) if (s->Distance(p) < 1) return bad("a house in an industry", *b, s->id);
		const bool shaped = b->great != GreatStep::Wished; // Only a plot so far: its ground is made level and its trees go when the work begins.
		double door = w.land.Height(p.x + f.x * (b->depth / 2 + 0.6), p.y + f.y * (b->depth / 2 + 0.6)) - b->p.z;
		if (shaped && !dug && door > 0.35) return bad("the door is below the ground", *b, door);
		for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) {
			Vec2 q = p + l * (b->width / 2 * i) + f * (b->depth / 2 * j), in = p + l * ((b->width / 2 - 1) * i) + f * ((b->depth / 2 - 1) * j);
			double z = w.land.Height(q.x, q.y), floor = w.land.Height(in.x, in.y); // A shared wall may have the higher ground of the neighbour.
			if (shaped && !dug && z < b->p.z - b->base - 0.05) return bad("a corner floats", *b, z - b->p.z + b->base);
			if (shaped && !dug && floor > b->p.z + 0.4) return bad("the ground comes into the house", *b, floor - b->p.z);
			if (!dug && w.land.Water(q.x, q.y, z) != Terrain::NO_WATER) return bad("a house in the water", *b, z);
		}
		if (shaped && w.Trees()->Count(p, 3) > 0) return bad("a tree in a house", *b, 0);
		if (b->touches != TouchesOf(all, *b)) return bad("the neighbours are wrong", *b, b->touches);
	}
	if (count != all.Count()) { why = "wrong number of buildings"; return false; }
	return true;
}

static void TestMade(int part)
{
	std::string why;
	int maps = 0, sound = 0, towns = 0, right = 0;
	size_t houses = 0;
	double dead = 0, nodes = 0;
	for (uint32_t seed = uint32_t(part); seed < 13; seed += 3) {
		World w(Game(seed, 5, Climate(seed % 4), Pattern(seed / 3 % 4)), Threads);
		maps++;
		bool ok = Healthy(w, why) && SoundTowns(w, why);
		if (!ok) std::printf("  seed %u: %s\n", seed, why.c_str());
		sound += ok;
		for (auto &[id, t] : w.Cities()->list) {
			const TownPlace &p = w.Map()->Towns()[id - 1];
			towns++;
			bool near = std::abs(t.people - p.people) <= std::max(90, p.people / 12);
			right += near;
			if (!near) std::printf("  seed %u: %s has %d people in place of %d\n", seed, t.name.c_str(), t.people, p.people);
		}
		houses += w.Cities()->buildings.Count();
		for (const NodePtr &n : w.Net()->nodes) if (n) { nodes++; dead += n->edges.size() == 1; }
	}
	Check(sound == maps, "streets and houses of new maps are sound", sound);
	Check(right * 20 >= towns * 18, "towns have the size that the map wants", double(right) / towns);
	Check(dead / nodes < 0.45, "most streets lead somewhere", dead / nodes);
	std::printf("  %d towns, %zu houses\n", towns, houses);
}

static const TownData *TownLike(const World &w, int least, int most)
{
	for (auto &[id, t] : w.Cities()->list) if (t.people >= least && t.people <= most) return &t;
	return nullptr;
}
static void Years(World &w, int years, const std::vector<uint32_t> &served = {}, int stops = 4, int months = 12)
{
	for (int i = 0; i < years * months * World::MONTH; i++) {
		if (i % 400 == 0) for (uint32_t id : served) {
			const TownData &t = w.Cities()->list.at(id);
			for (int k = 0; k < stops; k++) w.Service()->Visit(id, id * 100 + uint32_t(k), 1, t.x + int32_t(180000 * Cos(k * 1.6)) * (k > 0), t.y + int32_t(180000 * Sin(k * 1.6)) * (k > 0), w.Money()->clock.day);
		}
		w.Step();
		w.changed.clear();
	}
}

static void TestGrowth()
{
	NewGame g = Game(21, 6);
	World served(g, Threads), alone(g, Threads);
	const TownData *t = TownLike(served, 500, 3000);
	Check(t != nullptr, "there is a town");
	if (!t) return;
	const uint32_t id = t->id;
	const int people = t->people;
	double now = Now();
	std::thread other([&] { Years(alone, 10); });
	Years(served, 10, {id});
	other.join();
	std::printf("two times ten years in %.0f ms\n", Now() - now);
	const TownData &a = served.Cities()->list.at(id), &b = alone.Cities()->list.at(id);
	std::printf("  %s: %d people at the start, %d with good service, %d without\n  %s\n  %s\n", a.name.c_str(), people, a.people, b.people, served.Cities()->StateOf(a, *served.Map(), served.Money()->clock.day).c_str(), alone.Cities()->StateOf(b, *alone.Map(), alone.Money()->clock.day).c_str());
	Check(a.people > people * 14 / 10 && a.people < people * 4, "ten years of good service make a town clearly larger", double(a.people) / people);
	Check(b.people > people * 88 / 100 && b.people < people * 115 / 100, "without service it stays about the same", double(b.people) / people);
	Check(b.empty > 0 && a.empty == 0, "and some houses become empty", b.empty);
	Check(a.OpinionOf(1) > 300 && b.OpinionOf(1) == 0, "good service makes a good name", a.OpinionOf(1));
	Sound(served, "it is still sound");
	int jobs = 0;
	for (auto &[k, x] : served.Cities()->list) jobs += x.jobs;
	Check(jobs > 0 && !served.Cities()->WhyOf(*served.Cities()->buildings.Near(a.Centre() - Vec2{100, 100}, a.Centre() + Vec2{100, 100}).front(), served.Money()->clock.day).empty(), "each house can say why it is there");
	/* What a building says of its future is what the town does. */
	int more = 0, wrong = 0;
	std::set<std::string> said;
	std::vector<uint32_t> all;
	for (auto &[k, x] : served.Cities()->list) all.push_back(k);
	for (int month = 0; month < 36; month++) {
		const Buildings before = served.Cities()->buildings;
		const int32_t day = served.Money()->clock.day, year = served.Money()->Today().year;
		const uint32_t next = served.Cities()->next_building;
		Years(served, 1, all, 4, 1);
		for (auto &[k, x] : served.Cities()->list) for (const BuildingPtr &b : served.Cities()->buildings.Near(x.Centre() - Vec2{3000, 3000}, x.Centre() + Vec2{3000, 3000})) if (b->town == k && b->id >= next && b->reason == 3) {
			bool old = false;
			for (const BuildingPtr &o : before.Near(b->p.XY() - Vec2{80, 80}, b->p.XY() + Vec2{80, 80})) if (!served.Cities()->buildings.Find(o->id, o->p.XY())) old |= served.Cities()->MoreOf(*o, day + 31, year).starts_with("It is old enough");
			more++; wrong += !old;
		}
	}
	for (const BuildingPtr &b : served.Cities()->buildings.Near(served.Map()->Half() * -1, served.Map()->Half())) said.insert(served.Cities()->MoreOf(*b, served.Money()->clock.day, served.Money()->Today().year));
	for (const std::string &text : said) if (std::getenv("TELL")) std::printf("  %s\n", text.c_str());
	Check(more > 10 && wrong * 20 <= more, "each larger building took the place of one that said so", wrong * 1000 + more);
	Check(said.size() > 5 && said.count(""), "and they say different things", double(said.size()));
}

static void TestShape()
{
	World w(Game(21, 6), Threads);
	const TownData *t = TownLike(w, 500, 3000);
	if (!t) { Check(false, "there is a town"); return; }
	const uint32_t id = t->id;
	std::string why;

	/* A street of the player at the edge of the town, from the end of a street outwards. */
	Vec2 c = t->Centre(), at{};
	Result r;
	double far = 0;
	Command best;
	for (const NodePtr &n : w.Net()->nodes) {
		if (!n || n->edges.size() != 1 || (n->p.XY() - c).Length() > t->Radius() * 1.05 || (n->p.XY() - c).Length() < far) continue;
		Vec2 way = (n->p.XY() - c).Unit();
		Command k = Line(Kind::Road, n->p.XY(), n->p.XY() + way * 70 + way.Left() * 60);
		if (!MakePlan(w.land, *w.Net(), *w.Houses(), std::get<Build>(k.what).draft, w.Around().get()).ok) continue;
		best = k; far = (n->p.XY() - c).Length(); at = n->p.XY() + way * 40 + way.Left() * 30;
	}
	r = w.Do(best, Threads);
	Check(r.ok, "a street of the player joins the town " + r.message);
	auto near = [&](Vec2 p, double d) { return w.Cities()->buildings.Near(p - Vec2{d, d}, p + Vec2{d, d}).size(); };
	const size_t before = near(at, 45);

	/* A protected house, a frozen district and a station in an empty field. */
	auto old = w.Cities()->buildings.Near(c - Vec2{90, 90}, c + Vec2{90, 90});
	std::vector<BuildingPtr> kept;
	w.Service()->Judge(id, 1, 1000);
	for (const BuildingPtr &b : old) if (!SpecOf(b->kind).once && kept.size() < 6 && w.Do({1, TownCommand{Protect{b->id, Mm(b->p.x), Mm(b->p.y), true}}}, Threads).ok) kept.push_back(b);
	Vec2 field{};
	double empty = 0;
	for (double y = -2500; y <= 2500; y += 250) for (double x = -2500; x <= 2500; x += 250) {
		double d = 1e9;
		for (auto &[k, o] : w.Cities()->list) d = std::min(d, (o.Centre() - Vec2{x, y}).Length() - o.Radius());
		if (d > empty) { empty = d; field = {x, y}; }
	}
	for (int i = 0; i < 40; i++) w.Service()->Visit(id, 9999, 1, Mm(field.x), Mm(field.y), w.Money()->clock.day);
	Years(w, 12, {id}, 5);
	Check(near(at, 45) >= before + 3, "the town fills the street of the player with houses", double(near(at, 45) - before));
	bool same = true;
	for (const BuildingPtr &b : kept) { BuildingPtr now = w.Cities()->buildings.Find(b->id, b->p.XY()); same &= now && now->kind == b->kind; }
	Check(same && kept.size() > 3, "protected houses stay", double(kept.size()));
	Check(near(field, 300) == 0, "nothing comes to a stop in an empty field");
	Sound(w, "everything is sound");
	const auto &now = w.Cities()->buildings;
	int larger = 0;
	for (const BuildingPtr &b : now.Near(c - Vec2{400, 400}, c + Vec2{400, 400})) larger += b->reason == 3;
	Check(larger > 0, "old houses gave way to larger ones", larger);

	/* Districts. */
	w.Service()->Judge(id, 1, 1000);
	District d;
	d.wish = Wish::Empty;
	d.corners = {Mm(c.x - 900), Mm(c.y - 900), Mm(c.x + 900), Mm(c.y - 900), Mm(c.x + 900), Mm(c.y + 900), Mm(c.x - 900), Mm(c.y + 900)};
	Check(w.Do({1, TownCommand{DrawDistrict{d}}}, Threads).ok, "a district");
	const int32_t count = w.Cities()->list.at(id).buildings;
	Years(w, 2, {id}, 5);
	Check(std::abs(w.Cities()->list.at(id).buildings - count) <= 1, "nothing new in an area that must stay empty", w.Cities()->list.at(id).buildings - count);
	Check(w.Do({1, TownCommand{FreezeTown{id, true}}}, Threads).ok && w.Cities()->SpeedOf(w.Cities()->list.at(id), *w.Map(), w.Money()->clock.day) == 0, "a frozen town doesn't grow");
}

/** Single plots by hand, and a district with its own kind of street. */
static void TestPlots()
{
	NewGame g = Game(21, 8);
	g.settings[Setting::FirstYear] = 1960;
	World w(g, Threads);
	const TownData *t = TownLike(w, 500, 3000);
	if (!t) { Check(false, "there is a town"); return; }
	const uint32_t id = t->id;
	const Vec2 c = t->Centre();
	auto at = [](const BuildingPtr &b) { ChangePlot p; p.building = b->id; p.x = Mm(b->p.x); p.y = Mm(b->p.y); return p; };
	const std::vector<BuildingPtr> all = w.Cities()->buildings.Near(c - Vec2{300, 300}, c + Vec2{300, 300});
	if (all.empty()) { Check(false, "there are houses"); return; }
	Check(!w.Do({1, TownCommand{at(all[0])}}, Threads).ok, "the council must like the company");
	w.Service()->Judge(id, 1, 1000);
	ChangePlot other = at(all[0]);
	other.kind = BuildingKind::Theatre;
	Check(!w.Do({1, TownCommand{other}}, Threads).ok, "what stands there is the choice of the town");
	/* What one company protects, another one leaves alone. */
	{
		const uint8_t other_one = uint8_t(w.Do({0, EconomyCommand{StartCompany{}}}, Threads).id);
		w.Service()->Judge(id, other_one, 1000);
		const Protect on{all[0]->id, Mm(all[0]->p.x), Mm(all[0]->p.y), true}, off{on.building, on.x, on.y, false};
		Check(other_one > 1 && w.Do({other_one, TownCommand{on}, other_one}, Threads).ok, "a company protects a building");
		const Result no = w.Do({1, TownCommand{off}}, Threads);
		Check(!no.ok && !w.Do({1, TownCommand{at(all[0])}}, Threads).ok, no.message);
		Check(w.Do({other_one, TownCommand{off}, other_one}, Threads).ok, "and frees it again");
	}
	int turned = 0, moved = 0, higher = 0, tried = 0;
	bool right = true, exact = true;
	int64_t cost = 0;
	std::vector<BuildingPtr> mine;
	for (const BuildingPtr &b : all) {
		if (SpecOf(b->kind).once) continue;
		ChangePlot p = at(b);
		const int what = tried++ % 3;
		if (what == 0) p.turn = 15000; else if (what == 1) p.back = 6000; else p.floors = SpecOf(b->kind).most_floors;
		const uint64_t before = w.Digest();
		const Result r = w.Do({1, TownCommand{p}}, Threads);
		if (!r.ok) { exact &= w.Digest() == before; continue; }
		const BuildingPtr now = w.Cities()->buildings.Find(b->id, b->p.XY());
		right &= now && now->kept && now->kind == b->kind && now->seed == b->seed && r.cost > 0;
		if (!now) continue;
		cost += r.cost;
		mine.push_back(now);
		if (what == 0) turned += std::abs(now->Front().Dot(b->Front()) - Cos(15 * PI / 180)) < 0.05; else if (what == 1) moved += (now->p.XY() - b->p.XY()).Length() > 0.3; else higher += now->floors == SpecOf(b->kind).most_floors;
	}
	std::printf("  %d plots, %d turned, %d moved, %d with all floors, %.0f in all\n", tried, turned, moved, higher, double(cost) / 100);
	Check(turned > 2 && moved > 2 && higher > 2, "houses turn, move back and become higher", turned + moved + higher);
	Check(right, "each one stays the same house");
	Check(exact, "what doesn't fit changes nothing");
	Sound(w, "everything is sound");

	District d;
	d.corners = {Mm(c.x - 900), Mm(c.y - 900), Mm(c.x + 900), Mm(c.y - 900), Mm(c.x + 900), Mm(c.y + 900), Mm(c.x - 900), Mm(c.y + 900)};
	d.road = uint8_t(RoadKind::Highway) + 1;
	Check(!w.Do({1, TownCommand{DrawDistrict{d}}}, Threads).ok, "no doors beside a highway");
	d.road = uint8_t(RoadKind::Avenue) + 1;
	Check(w.Do({1, TownCommand{DrawDistrict{d}}}, Threads).ok, "a district with avenues");
	const NetworkPtr before = w.Net();
	Years(w, 6, {id}, 5);
	int avenues = 0, streets = 0;
	for (const EdgePtr &e : w.Net()->edges) if (e && e->kind == Kind::Road && !e->owner && !before->GetEdge(e->id) && (e->path.At(e->Length() / 2) - c).Length() < 850) (e->road == RoadKind::Avenue ? avenues : streets)++;
	Check(avenues > 2, "new streets are avenues", avenues);
	std::printf("  %d avenues, %d other new pieces\n", avenues, streets);
	bool same = true;
	for (const BuildingPtr &b : mine) { const BuildingPtr now = w.Cities()->buildings.Find(b->id, b->p.XY()); same &= now && now->turn == b->turn && now->floors == b->floors; }
	Check(same && !mine.empty(), "what was done by hand stays", double(mine.size()));
	Sound(w, "and everything is still sound");
	std::string why;
	const auto copy = Unpack(Pack(*w.Freeze(), {}, 1, Threads), Threads, why, {}, w.Map());
	Check(copy && copy->Digest() == w.Digest(), "saved " + why);
}

static void TestCouncil()
{
	NewGame g = Game(33, 6);
	g.settings[Setting::Unlimited] = 1;
	World w(g, Threads);
	/* A town with a wood near by. */
	uint32_t id = 0;
	Vec2 wood{};
	int most = 0;
	for (auto &[k, t] : w.Cities()->list) if (t.people > 200) for (double a = 0; a < 6.2; a += 0.3) {
		Vec2 p = t.Centre() + Vec2{Cos(a), Sin(a)} * (t.Radius() + 120);
		if (int n = w.Trees()->Count(p, 150); n > most) { most = n; id = k; wood = p; }
	}
	Check(most > 60, "a wood beside a town", most);
	if (!id) return;
	const TownData &t = w.Cities()->list.at(id);
	const int64_t cash = w.Money()->companies.at(1).cash;
	while (t.OpinionOf(1) > -400) {
		w.Do({1, PlantTrees{Mm(wood.x), Mm(wood.y), 150000, TreeKind::Mix, 100}}, Threads);
		if (!w.Do({1, FellTrees{Mm(wood.x), Mm(wood.y), 150000}}, Threads).ok) break;
	}
	Check(t.OpinionOf(1) <= -400, std::string("felling a wood makes the name ") + OpinionWord(t.OpinionOf(1)), t.OpinionOf(1));
	std::string no = w.Cities()->Refuses(id, 1, "a new station", w.Money()->settings[Setting::Councils]);
	Check(no.find("trees") != std::string::npos, no);
	BuildingPtr house = w.Cities()->buildings.Near(t.Centre() - Vec2{80, 80}, t.Centre() + Vec2{80, 80}).front();
	Command demolish{1, Remove{Mm(house->p.x), Mm(house->p.y)}};
	uint64_t before = w.Digest();
	Result r = w.Do(demolish, Threads);
	Check(!r.ok && w.Digest() == before, "no demolishing: " + r.message);
	Check(!w.Do({1, Sculpt{Brush::Raise, Mm(t.Centre().x), Mm(t.Centre().y), 50000, 1000, 50000, 0, 0}}, Threads).ok, "no digging either");
	r = w.Do({1, TownCommand{AskTown{id, Favour::Statue}}}, Threads);
	Check(!r.ok, r.message);
	for (int k = 0; k < 60 && t.OpinionOf(1) < 200; k++) w.Service()->Judge(id, 1, 20);
	r = w.Do(demolish, Threads);
	Check(r.ok && !w.Cities()->buildings.Find(house->id, house->p.XY()) && r.cost > 0, "with a good name a house can go");
	int32_t opinion = t.OpinionOf(1);
	r = w.Do({1, Undo{}}, Threads);
	Check(r.ok && w.Cities()->buildings.Find(house->id, house->p.XY()) && t.OpinionOf(1) > opinion, "undo brings the house back " + r.message);
	Check(w.Do({1, TownCommand{AskTown{id, Favour::Statue}}}, Threads).ok, "a statue");
	Check(w.Do({1, TownCommand{AskTown{id, Favour::Adverts}}}, Threads).ok, "advertising");
	const int32_t slow = w.Cities()->SpeedOf(t, *w.Map(), w.Money()->clock.day);
	Check(w.Do({1, TownCommand{AskTown{id, Favour::NewBuildings}}}, Threads).ok && t.speed > slow * 5, "money for new buildings", t.speed);
	w.Service()->Judge(id, 1, 1000);
	Check(w.Do({1, TownCommand{AskTown{id, Favour::Exclusive}}}, Threads).ok && w.Stops()->rights.at(id) == 1, "exclusive rights");
	/* The host forbids both. Rights that are there stay until their year is over. */
	for (auto [what, rule] : {std::pair{Favour::Exclusive, Setting::TownRights}, {Favour::Bribe, Setting::Bribes}}) {
		const int64_t had = w.Money()->companies.at(1).cash;
		w.Do({1, EconomyCommand{ChangeSetting{rule, 0}}}, Threads);
		r = w.Do({1, TownCommand{AskTown{id, what}}}, Threads);
		Check(!r.ok && w.Money()->companies.at(1).cash == had && w.Stops()->rights.at(id) == 1, "not when the host forbids it: " + r.message);
		w.Do({1, EconomyCommand{ChangeSetting{rule, 1}}}, Threads);
	}
	bool caught = false;
	for (int k = 0; k < 80 && !caught; k++) caught = !w.Do({1, TownCommand{AskTown{id, Favour::Bribe}}}, Threads).message.empty();
	Check(caught && t.OpinionOf(1) <= -700, "a bribe is found out one day", t.OpinionOf(1));
	Check(w.Money()->companies.at(1).cash < cash, "all of this costs money");

	/* A new town. */
	Result made;
	for (double y = -2300; y <= 2300 && !made.ok; y += 300) for (double x = -2300; x <= 2300 && !made.ok; x += 300) made = w.Do({1, TownCommand{FoundTown{Mm(x), Mm(y), 300, Pattern::SmallBlocks, "Newhaven"}}}, Threads);
	std::string why;
	Check(made.ok && w.Cities()->list.at(made.id).name == "Newhaven" && w.Cities()->list.at(made.id).begun > 200, "a new town is founded " + made.message, made.ok ? w.Cities()->list.at(made.id).begun : 0);
	Sound(w, "everything is sound");
	Check(!w.Do({1, TownCommand{GrowTown{id, 5}}}, Threads).ok, "some commands are only for Creative");
	w.Do({1, EconomyCommand{ChangeSetting{Setting::Creative, 1}}}, Threads);
	Check(w.Do({1, TownCommand{GrowTown{id, 30}}}, Threads).ok, "in Creative a town grows at once");
	Vec2 h = w.Cities()->buildings.Near(t.Centre() - Vec2{80, 80}, t.Centre() + Vec2{80, 80}).back()->p.XY();
	r = w.Do({1, TownCommand{PutBuilding{BuildingKind::Theatre, Mm(h.x), Mm(h.y)}}}, Threads);
	Check(r.ok || r.message == "It doesn't fit here.", "and a building can be chosen " + r.message);
	Sound(w, "and everything is still sound");
	Check(w.Do({1, TownCommand{RemoveTown{made.id}}}, Threads).ok && !w.Cities()->list.contains(made.id), "and a town can go");
}

/** A town asks for a great work, a company pays for it, the goods come, it opens. A copy half way goes the same way. */
static void TestGreat()
{
	Check(OrderOfGreat({}) == std::vector{3, 2, 1, 0, 6, 5, 4} && OrderOfGreat({1, 1, 1, 0, 0, 0, 1}) == std::vector{3, 5, 4, 6, 2, 1, 0}, "a second tower only after the museum and the garden");
	World w(Game(21, 8), Threads);
	const TownData *t = nullptr;
	for (auto &[id, o] : w.Cities()->list) if (!t || o.people > t->people) t = &o;
	if (!t || t->people < GREAT[0].people) { Check(false, "there is a town that is large enough"); return; }
	const uint32_t id = t->id;
	const GreatWork &g = t->great;
	w.Service()->Judge(id, 1, 500);
	Check(!w.Do({1, TownCommand{BuildGreat{id}}}, Threads).ok, "a town that plans nothing needs no sponsor");
	int years = 0;
	for (; years < 6 && g.state != GreatWork::State::Wished; years++) Years(w, 1, {id});
	Check(g.state == GreatWork::State::Wished, "a town with good service plans a great work", years);
	if (g.state != GreatWork::State::Wished) return;
	const GreatSpec &spec = GREAT[g.which];
	const uint32_t building = g.building;
	const Vec2 middle = g.Middle();
	auto now = [&] { return w.Cities()->buildings.Find(building, middle); };
	std::printf("  %s, %d people: a %s for %lld in five parts, %d of cargo %d and %d of cargo %d\n", t->name.c_str(), t->people, spec.name, (long long)g.part / 100, g.need[0], int(g.kind[0]), g.need[1], int(g.kind[1]));
	Check(now() && now()->great == GreatStep::Wished && LifeOf(*now(), w.Money()->clock.day).visits == 0, "its plot is marked, and nobody comes yet");
	Check(!w.Do({1, Remove{int32_t(g.x), int32_t(g.y)}}, Threads).ok, "nobody takes the plot away");
	Sound(w, "with the plot");

	Check(w.Do({1, TownCommand{BuildGreat{id}}}, Threads).ok && g.patron == 1 && g.paid == 1 && now()->great == GreatStep::Fence, "the company is the sponsor");
	Check(!w.Do({1, TownCommand{BuildGreat{id}}}, Threads).ok, "but only once");
	Check((t->takes >> int(g.kind[0]) & 1), "the town takes the goods");
	Sound(w, "with the fence");
	{ // The sponsor is gone, and nobody takes over.
		std::string why;
		const std::unique_ptr<World> other = Unpack(Pack(*w.Freeze(), {}, 1, Threads), Threads, why);
		if (!other) { Check(false, "a copy " + why); return; }
		other->Service()->Merged(1, 0);
		const GreatWork &left = other->Cities()->list.at(id).great;
		Years(*other, 3, {id});
		Check(left.state == GreatWork::State::Building && other->Cities()->buildings.Find(building, middle), "without a sponsor the plot waits some years");
		Years(*other, 2, {id});
		const auto &news = other->Money()->news;
		Check(left.state == GreatWork::State::None && left.rest > other->Money()->clock.day && !other->Cities()->buildings.Find(building, middle), "and then the town clears it");
		Check(std::any_of(news.begin(), news.end(), [&](const News &n) { return n.kind == NewsKind::GreatEnds; }), "with a word about it in the news");
		Sound(*other, "without the plot");
	}
	Years(w, 1, {id});
	Check(g.paid <= 2 && now()->great <= GreatStep::Ground, "without goods it hardly gets further", g.paid);
	for (size_t k = 0; k < 2; k++) w.Service()->Got(id, 1, g.kind[k], g.need[k] / 2, w.Money()->clock.day);
	Years(w, 1, {id});
	Check(g.state == GreatWork::State::Building && g.paid >= 3 && g.paid < 5, "with half of the goods it is half way", g.paid);

	std::string why;
	const std::unique_ptr<World> copy = Unpack(Pack(*w.Freeze(), {}, 1, Threads), Threads, why);
	Check(copy && copy->Digest() == w.Digest(), "it can be saved " + why);
	if (!copy) return;
	const int32_t speed = t->speed;
	for (World *x : {&w, copy.get()}) {
		for (size_t k = 0; k < 2; k++) x->Service()->Got(id, 1, x->Cities()->list.at(id).great.kind[k], 1000000, x->Money()->clock.day);
		Years(*x, 1, {id});
	}
	Check(copy->Digest() == w.Digest(), "and the copy opens it on the same day");
	Check(g.state == GreatWork::State::None && now() && now()->great == GreatStep::Finished, "it opens");
	Check(LifeOf(*now(), w.Money()->clock.day).visits == spec.visits, "and people come to see it", spec.visits);
	Check(t->speed > speed * 3 / 2, "the town grows faster", double(t->speed) / std::max(1, speed));
	w.Service()->Judge(id, 1, -2000);
	Check(t->OpinionOf(1) == 120, "the name of the sponsor stays good", t->OpinionOf(1));
	Check(!w.Do({1, Remove{Mm(middle.x), Mm(middle.y)}}, Threads).ok, "and it stays");
	w.Service()->Judge(id, 1, -50, true);
	w.Service()->Judge(id, 1, -10);
	Check(t->OpinionOf(1) == 70, "but not when the sponsor pulls down houses", t->OpinionOf(1));
	Clear all;
	all.buildings = true;
	all.ax = Mm(middle.x - 200); all.ay = Mm(middle.y - 200); all.bx = Mm(middle.x + 200); all.by = Mm(middle.y + 200);
	const ClearPlan clear = PlanClear(*w.Net(), *w.Around(), all);
	Check(std::find(clear.buildings.begin(), clear.buildings.end(), building) == clear.buildings.end() && clear.skipped > 0, "clearing land leaves it out", clear.skipped);
	Check(now()->kept == 1, "the board has the name of the sponsor");
	w.Service()->Merged(1, 0);
	Check(now()->kept == 0, "until it is gone");
	Sound(w, "at the end");
}

/** Many towns or industries at once, and all of them away again. */
static void TestFill()
{
	World w(Game(21, 16), Threads);
	Check(!w.Do({1, FillMap{true, 5, 1}}, Threads).ok, "only in Creative");
	w.Do({1, EconomyCommand{ChangeSetting{Setting::Creative, 1}}}, Threads);
	const size_t towns = w.Cities()->list.size(), works = w.Money()->industries.size();
	auto roads = [&] { size_t n = 0; for (const EdgePtr &e : w.Net()->edges) n += e && e->kind == Kind::Road; return n; };
	auto houses = [&] { size_t n = 0; for (auto &[cell, list] : w.Cities()->buildings.Cells()) n += list->size(); return n; };
	const size_t streets = roads(), homes = houses();
	auto start = std::chrono::steady_clock::now();
	auto ms = [&] { const auto now = std::chrono::steady_clock::now(); const double d = std::chrono::duration<double, std::milli>(now - start).count(); start = now; return d; };
	const Result t = w.Do({1, FillMap{true, 10, 7}}, Threads);
	const double town_ms = ms();
	Check(t.ok && w.Cities()->list.size() > towns + 5, t.message, town_ms);
	for (auto &[id, c] : w.Cities()->list) if (id > towns) std::printf("      %s: %d people of %d\n", c.name.c_str(), c.homes, c.people);
	start = std::chrono::steady_clock::now();
	const Result i = w.Do({1, FillMap{false, 12, 7}}, Threads);
	const double works_ms = ms();
	Check(i.ok && w.Money()->industries.size() > works + 6, i.message, works_ms);
	Sound(w, "a fuller map");
	std::string why;
	const std::unique_ptr<World> copy = Unpack(Pack(*w.Freeze(), {}, 1, Threads), Threads, why);
	Check(copy && copy->Digest() == w.Digest(), "it can be saved " + why);
	for (int k = 0; k < World::UNDO_STEPS / 2; k++) { w.Step(); w.changed.clear(); }
	Check(w.Do({1, Undo{}}, Threads).ok && w.Money()->industries.size() == works, "undo takes the industries away", double(w.Money()->industries.size()));
	Check(w.Do({1, Undo{}}, Threads).ok && w.Cities()->list.size() == towns, "and the towns", double(w.Cities()->list.size()));
	Check(roads() <= streets + 6 && houses() <= homes + 20, "with their streets and houses", double(roads()) - double(streets));
	Sound(w, "without them");
}

/** Shops that are full let a town grow, and those that are overfull pay less. */
static void TestShops()
{
	Check(ShopPay(0) == 1000 && ShopPay(1000) == 1000 && ShopPay(1500) == 875 && ShopPay(2000) == 750 && ShopPay(3000) == 500 && ShopPay(10000) == 500, "what shops pay");
	World w(Game(21, 8), Threads);
	Towns &all = *w.Service();
	const TownData &t = all.list.begin()->second;
	const uint32_t id = t.id;
	auto months = [&](World &x, int n, Cargo kind, int32_t year) { // It comes a little before the end of the month.
		for (int m = 0; m < n; m++) { x.Service()->Got(id, 1, kind, x.Cities()->ShopNeed(x.Cities()->list.at(id)) * year / 1200, x.Money()->clock.day); for (int i = 0; i < World::MONTH; i++) x.Step(); }
	};
	const int32_t speed = t.speed;
	months(w, 24, Cargo::Food, 100);
	Check(std::abs(all.ShopFull(t, Cargo::Food) - 1000) < 80 && all.ShopFull(t, Cargo::Goods) == 0, "a year of food fills the shops", all.ShopFull(t, Cargo::Food));
	Check(all.Trade(t) > 450 && all.Trade(t) <= 500 && t.speed > speed * 14 / 10 && t.speed < speed * 17 / 10, "and the town grows half faster", double(t.speed) / speed);
	Check(all.StateOf(t, *w.Map(), w.Money()->clock.day).find("% faster") != std::string::npos, "it says so");
	Check(w.Stops()->pays.empty() && !t.overfull, "for the usual price");
	Check(ShopPay(all.ShopFull(t, Cargo::Food, all.ShopNeed(t))) < 800, "somebody who wants to bring as much again knows better");
	months(w, 24, Cargo::Goods, 200);
	Check(all.ShopFull(t, Cargo::Food) < 100, "food is eaten", all.ShopFull(t, Cargo::Food));
	const auto pays = w.Stops()->pays.find(id);
	const int32_t pay = pays == w.Stops()->pays.end() || !pays->second.contains(Cargo::Goods) ? 0 : pays->second.at(Cargo::Goods);
	Check(std::abs(pay - 750) < 30, "too many goods get a lower price", pay);
	Check(t.overfull && std::any_of(w.Money()->news.begin(), w.Money()->news.end(), [](const News &n) { return n.kind == NewsKind::ShopsFull; }), "the news tells it");
	std::string why;
	const std::unique_ptr<World> copy = Unpack(Pack(*w.Freeze(), {}, 1, Threads), Threads, why);
	Check(copy && copy->Digest() == w.Digest(), "it can be saved " + why);
	if (!copy) return;
	for (World *x : {&w, copy.get()}) months(*x, 2, Cargo::Fuel, 100);
	Check(copy->Digest() == w.Digest(), "and goes on the same way");
	months(w, 6, Cargo::Fuel, 100);
	Check(w.Stops()->pays.empty(), "the price comes back by itself");
	Check(all.Trade(t) < 500 && all.ShopFull(t, Cargo::Fuel) > 0, "fuel gives no growth", all.Trade(t));
	TownRules rules;
	rules.shops = 0;
	Check(w.Do({1, TownCommand{ChangeTownRules{rules}}}, Threads).ok && all.Trade(t) == 0 && all.ShopFull(t, Cargo::Fuel) == 0, "a game without this rule");
}

/** Industries that do well get new buildings on their own land. */
static void TestWorks()
{
	for (Climate climate : {Climate::Mild, Climate::North, Climate::South, Climate::Toy}) {
		World w(Game(21, 8, climate), Threads);
		Economy &e = const_cast<Economy &>(*w.Money());
		auto busy = [&](Economy &x) { // As if trains had come all the time.
			for (auto &[id, i] : x.industries) {
				i.level = 3000; i.warned = -1;
				i.past.resize(24);
				for (Industry::Month &m : i.past) { m.made.fill(100); m.taken.fill(100); m.used.fill(1000); }
			}
		};
		size_t could = 0, before = 0, after = 0, grown = 0;
		for (auto &[id, i] : e.industries) { before += i.site->parts.size(); could += GrowthOf(i.kind) ? GROWTHS : 0; }
		for (int m = 0; m < 8 * 12; m++) { busy(e); for (int i = 0; i < World::MONTH; i++) w.Step(); }
		int overlap = 0, uneven = 0, early = 0;
		for (auto &[id, i] : e.industries) {
			after += i.site->parts.size(); grown += i.grown;
			for (size_t a = 0; a < i.site->parts.size(); a++) {
				const WorksSite::Part &p = i.site->parts[a];
				if (p.since < 0) continue;
				const Vec2 way{Cos(p.turn), Sin(p.turn)};
				for (int k = 0; k < 9; k++) {
					const Vec2 q = p.p.XY() + way * (p.width / 2 * (k % 3 - 1)) + way.Left() * (p.depth / 2 * (k / 3 - 1));
					uneven += std::abs(w.land.Height(q.x, q.y) - p.p.z) > 0.4; // A corner may lie a hand higher or lower.
					for (size_t b = 0; b < a; b++) { const WorksSite::Part &o = i.site->parts[b]; const Vec2 d = q - o.p.XY(), way2{Cos(o.turn), Sin(o.turn)}; overlap += std::abs(d.Dot(way2)) < o.width / 2 + 1 && std::abs(d.Dot(way2.Left())) < o.depth / 2 + 1; }
				}
				if (a && i.site->parts[a - 1].since >= 0) early += p.since - i.site->parts[a - 1].since < 365 * tune::GROW_YEARS;
			}
		}
		std::printf("  climate %d: %zu buildings, then %zu; %zu times of %zu\n", int(climate), before, after, grown, could);
		Check(grown * 10 > could * 9 && after - before > grown * 8 / 10, "most of them find room for a new building", double(after - before) / double(grown));
		Check(overlap == 0 && uneven == 0 && early == 0, "on level ground, away from the others, and one after the other", overlap + uneven * 1000 + early * 1000000);
		if (climate != Climate::Mild) continue;
		const WorksSite::Part &last = std::find_if(e.industries.begin(), e.industries.end(), [](const auto &i) { return i.second.site->parts.back().since > 0; })->second.site->parts.back();
		Check(last.Built(last.since) == 0 && last.Built(last.since + tune::GROW_BUILD / 2) == 0.5 && last.Built(last.since + 1000) == 1, "it is built in some months");
		std::string why;
		const std::unique_ptr<World> copy = Unpack(Pack(*w.Freeze(), {}, 1, Threads), Threads, why);
		Check(copy && copy->Digest() == w.Digest(), "it can be saved " + why);
		if (copy) { for (World *x : {&w, copy.get()}) for (int i = 0; i < World::MONTH; i++) x->Step(); Check(copy->Digest() == w.Digest(), "and goes on the same way"); }
	}
}

/** What travellers see, and what they pay for it. */
static void TestScenic()
{
	World w(Game(21, 8), Threads);
	int32_t least = 1000, most = 0;
	Vec2 plain{};
	for (double y = -3000; y <= 3000; y += 300) for (double x = -3000; x <= 3000; x += 300) {
		if (w.Here().Wet({x, y})) continue;
		const int32_t view = ViewAt(w.land, w.Trees().get(), {x, y});
		if (view < least) { least = view; plain = {x, y}; }
		most = std::max(most, view);
	}
	Check(least >= 0 && least < 300 && most <= 1000 && most >= 700, "some places are plain and some are beautiful", most - least);
	Woods woods = *w.Trees();
	woods.Plant(plain, 100, TreeKind::Round, 100, [](Vec2) { return true; });
	const int32_t young = ViewAt(w.land, &woods, plain);
	woods.month += Woods::GROWN;
	const int32_t old = ViewAt(w.land, &woods, plain);
	Check(young < least + 100 && old >= young + 300, "trees that somebody plants count when they are grown", old - young);
	const int about = woods.About(plain, 100), count = woods.Count(plain, 100, true);
	Check(std::abs(about - count) * 5 < count, "and are counted about right", about - count);

	Check(ScenicPay(499) == 0 && ScenicPay(600) == 75 && ScenicPay(700) == 150 && ScenicPay(900) == 300 && ScenicPay(1000) == 300, "the extra payment");
	Packet p;
	p.amount = 100; p.left = 0; p.looks = 30; p.seen = 30 * 900;
	const int32_t to = 3000000;
	Check(ScenicPay(p, to, 0) == 300, "a beautiful ride of 3 km", ScenicPay(p, to, 0));
	Packet q = p;
	q.seen = 0;
	const int64_t with = w.Money()->Worth(p, Fleet::Trains, to, 0), without = w.Money()->Worth(q, Fleet::Trains, to, 0);
	Check(without > 0 && with == without + without * 3 / 10, "pays 30% more", double(with) / double(without));
	Check(ScenicPay(p, to * 3, 0) == 0, "after a long way by ship the view of the last part is not enough", ScenicPay(p, to * 3, 0));
	Load both;
	both.Add(p); both.Add(q);
	Check(both.packets.size() == 1 && both.packets[0].seen == p.seen / 2 && both.packets[0].looks == 30, "who travels together shares the mean");
	p.looks = 9; p.seen = 9000;
	Check(ScenicPay(p, 900000, 0) == 0, "nothing for less than a kilometre");
	p.looks = 30; p.seen = 30000; p.kind = Cargo::Coal;
	Check(ScenicPay(p, to, 0) == 0, "coal has no eyes");
}

/** Wild building in and around a town that grows fast. */
static void TestWild(uint32_t seed)
{
	NewGame g = Game(seed, 4, Climate(seed % 3), Pattern(seed % 4));
	g.towns.growth = 4;
	g.towns.crossings = seed % 2;
	World w(g, Threads);
	Random r{seed};
	std::string why;
	bool healthy = true, exact = true;
	int built = 0, undone = 0, dug = 0;
	const TownData &t = w.Cities()->list.begin()->second;
	for (int i = 0; i < 500 && healthy && exact; i++) {
		Command c = Wild(w, r, w.town, 450);
		if (r.Below(12) == 0) c.what = Undo{};
		if (std::holds_alternative<Sculpt>(c.what)) dug++;
		uint64_t before = i % 7 == 0 ? w.Digest() : 0;
		Result res = w.Do(c, Threads);
		if (!res.ok && before) exact &= w.Digest() == before;
		built += res.ok;
		undone += res.ok && std::holds_alternative<Undo>(c.what);
		w.Service()->Judge(t.id, 1, 100);
		for (int k = 0; k < 150; k++) { if (k % 50 == 0) for (uint32_t s = 0; s < 5; s++) w.Service()->Visit(t.id, s, 1, t.x + int32_t(s) * 150000, t.y, w.Money()->clock.day); w.Step(); }
		if (i % 4 == 0) healthy = Healthy(w, why) && SoundTowns(w, why, dug > 0);
	}
	std::printf("  %d commands, %d undone, %zu houses\n", built, undone, w.Cities()->buildings.Count());
	Check(healthy, "wild building in a town that grows leaves everything sound " + why, built);
	Check(exact, "a refused command changes nothing");
}

static void TestSame()
{
	constexpr uint64_t EXPECTED = 0x76bd60ae00fe5bac;
	uint64_t digest[2];
	auto play = [&](int k) {
		Parallel parallel = k ? Parallel(Serial) : Parallel(Threads);
		NewGame g = Game(5, 5);
		g.towns.growth = 4;
		World w(g, parallel);
		Random r{17};
		for (int i = 0; i < 250; i++) {
			w.Do(Wild(w, r, w.town, 500), parallel);
			for (auto &[id, t] : w.Cities()->list) w.Service()->Visit(id, id, 1, t.x, t.y, w.Money()->clock.day);
			for (int n = 0; n < 300; n++) w.Step(&parallel);
		}
		digest[k] = w.Digest();
	};
	std::thread other(play, 1);
	play(0);
	other.join();
	Check(digest[0] == digest[1], "one and eight threads give the same towns");
	std::printf("digest: 0x%016llx\n", static_cast<unsigned long long>(digest[0]));
	Check(digest[0] == EXPECTED, "towns are the same as on the other computers");
}

/** How many towns in the desert have no water tower, but should. */
static size_t WithoutTower(const World &w)
{
	size_t without = 0;
	for (auto &[id, t] : w.Cities()->list) {
		const Vec2 c = t.Centre();
		if (t.people < tune::TOWER_PEOPLE || w.Map()->GroundAt(c.x, c.y, w.Map()->Height(c.x, c.y)).desert <= 0.5) continue;
		without += std::none_of(w.Money()->industries.begin(), w.Money()->industries.end(), [&](const auto &i) { return LikeOf(i.second.kind) == Works::WaterTower && (i.second.site->Middle() - c).Length() < t.Radius(); });
	}
	return without;
}

/** Towns in the snow and in the desert wait for food and water, and then grow. */
static void TestHard()
{
	for (const Climate climate : {Climate::North, Climate::South}) {
		World w(Game(3, 8, climate), Threads);
		w.Do({1, EconomyCommand{ChangeSetting{Setting::Rivals, 0}}}, Threads);
		int waiting = 0, towers = 0, springs = 0;
		uint32_t hard = 0;
		for (auto &[id, t] : w.Cities()->list) {
			std::string why;
			w.Cities()->SpeedOf(t, *w.Map(), w.Money()->clock.day, &why);
			if (why.find("before it can grow") == std::string::npos) continue;
			waiting++;
			hard = id;
			for (auto &[n, i] : w.Money()->industries) towers += LikeOf(i.kind) == Works::WaterTower && i.site->Distance(t.Centre()) < t.Radius() + 60;
			Check((why.find("drinking water") != std::string::npos) == (climate == Climate::South), why);
		}
		for (auto &[n, i] : w.Money()->industries) springs += LikeOf(i.kind) == Works::Spring;
		const bool south = climate == Climate::South;
		Check(waiting > 1, south ? "towns in the desert" : "towns in the snow", waiting);
		if (south) Check(towers >= waiting && springs > 0, "each with a water tower, and a spring somewhere", towers);
		if (!hard) continue;
		/* Nobody came to the other towers for ten years, and a town begins in the desert. */
		uint32_t fresh = 0;
		if (south) {
			for (auto &[n, i] : w.Money()->industries) if (LikeOf(i.kind) == Works::WaterTower) { Industry &old = const_cast<Industry &>(i); old.unused = 120; old.warned = 13; }
			Result made;
			w.Do({1, EconomyCommand{ChangeSetting{Setting::Creative, 1}}}, Threads);
			for (double y = -3300; y <= 3300 && !made.ok; y += 300) for (double x = -3300; x <= 3300 && !made.ok; x += 300) if (w.Map()->GroundAt(x, y, w.Map()->Height(x, y)).desert > 0.6) made = w.Do({1, TownCommand{FoundTown{Mm(x), Mm(y), 800, Pattern::SmallBlocks, "Newhaven"}}}, Threads);
			Check(made.ok, "a new town in the desert");
			fresh = made.id;
		}
		const TownData &t = w.Cities()->list.at(hard);
		const int32_t before = t.people;
		for (int month = 0; month < 36; month++) {
			const int32_t day = w.Money()->clock.day;
			w.Service()->Got(hard, 1, Cargo::Food, 20, day);
			if (south) w.Service()->Got(hard, 1, Cargo::Water, 20, day);
			for (uint32_t k = 1; k < 4; k++) for (int n = 0; n < 6; n++) w.Service()->Visit(hard, 900 + k, 1, t.x + int32_t(k) * 150000 - 300000, t.y, day);
			for (int i = 0; i < World::MONTH; i++) { w.Step(&Threads0); w.changed.clear(); }
		}
		Check(t.people > before * 103 / 100, "it grows with food" + std::string(south ? " and water" : ""), double(t.people) / before);
		if (south) Check(rv::ItemOf(w.Cities()->list, fresh).people >= tune::TOWER_PEOPLE && WithoutTower(w) == 0, "the new town got a water tower, and no other one closed", rv::ItemOf(w.Cities()->list, fresh).people);
	}
	/* Here a small village got one of the towers, and the largest town in the desert got none. */
	Check(WithoutTower(World(Game(7, 8, Climate::South), Threads)) == 0, "each larger town in the desert has a water tower");
}

/** Towns between hills: farms at the outer edge, and now and then a street through a hill. */
static void TestTunnels()
{
	MapChoices c;
	c.seed = 9; c.width = c.depth = 8; c.climate = Climate::North; c.relief = Relief::Mountains; c.roughness = 80; c.first_year = 1950;
	NewGame g;
	g.map = MapPlan::Make(c, Threads);
	g.settings[Setting::Rivals] = 0;
	World w(g, Threads);
	auto dug = [&] {
		std::map<uint32_t, int> towns;
		for (const EdgePtr &e : w.Net()->edges) {
			if (!e || e->kind != Kind::Road) continue;
			for (double s = 5; s < e->Length(); s += 10) if (e->InTunnel(s)) {
				uint32_t best = 0;
				double near = 1e9;
				for (const auto &[id, t] : w.Cities()->list) if (const double far = (t.Centre() - e->path.At(s)).Length(); far < near) { near = far; best = id; }
				towns[best]++;
				break;
			}
		}
		return towns;
	};
	Check(dug().empty(), "a new map has no tunnels");
	for (int month = 0; month < 48; month++) {
		for (auto &[id, t] : const_cast<Towns &>(*w.Cities()).list) t.meter += int64_t(100) * 365 * tune::DAY_TICKS * 8; // Eight more buildings a month.
		for (int i = 0; i < World::MONTH; i++) w.Step(&Threads0);
	}
	int all = 0, most = 0;
	for (const auto &[id, n] : dug()) { all += n; most = std::max(most, n - w.Cities()->list.at(id).people / 5000); }
	Check(all > 0 && most <= 1, "some towns dig a tunnel, and none digs many", all);
	std::map<Zone, int> zones;
	int farms = 0;
	for (auto &[cell, list] : w.Cities()->buildings.Cells()) for (const BuildingPtr &b : *list) { zones[b->zone]++; farms += b->zone == Zone::Outside && b->kind == BuildingKind::Farmhouse; }
	Check(zones[Zone::Outside] > 10 && zones[Zone::Outside] < zones[Zone::Middle] && farms * 5 > zones[Zone::Outside], "farms stand where a town ends", zones[Zone::Outside]);
	std::string why;
	const bool sound = Healthy(w, why) && SoundTowns(w, why);
	Check(sound, "hills " + why);
}

/** Who cannot pay for trees is refused, and the towns go on building where trees stand. Finds the most with -fsanitize=address. */
static void TestDebt()
{
	for (int what = 0; what < 3; what++) {
		NewGame game = Game(7, 4);
		game.settings[Setting::Unlimited] = 0;
		World w(game, Threads);
		w.Do({2, EconomyCommand{StartCompany{}}, 0}, Threads);
		w.Do({1, EconomyCommand{Repay{w.Money()->companies.at(1).cash}}, 1}, Threads);
		const TownData *t = nullptr;
		for (auto &[id, o] : w.Cities()->list) if (!t || o.people > t->people) t = &o;
		const uint64_t before = w.Trees()->Digest();
		int refused = 0;
		for (int k = 0; k < 40; k++) {
			const Vec2 p = t->Centre() + Vec2{Cos(k * 0.7), Sin(k * 0.7)} * (t->Radius() * (0.9 + 0.02 * k));
			Command c;
			c.player = 1; c.company = 1;
			if (what == 0) c.what = PlantTrees{Mm(p.x), Mm(p.y), 60000};
			if (what == 1) c.what = FellTrees{Mm(p.x), Mm(p.y), 60000};
			if (what == 2) { Clear area; area.roads = area.tracks = area.stations = area.buildings = area.canals = false; area.trees = true; area.ax = Mm(p.x - 60); area.ay = Mm(p.y - 60); area.bx = Mm(p.x + 60); area.by = Mm(p.y + 60); c.what = area; }
			const Result r = w.Do(c, Threads);
			refused += !r.ok && r.message.find("costs") != std::string::npos;
		}
		Check(refused > 0, "no money for trees", refused);
		if (what < 2) Check(w.Trees()->Digest() == before, "so they stay as they were");
		Years(w, 2, {t->id});
	}
}

/** Each world lays its towns out in its own way. */
static void TestLay()
{
	struct Sum { double front = 0, beside = 0; int n = 0, touching = 0; } of[size_t(TownLay::COUNT)];
	int lanes[2] = {};
	bool stopped = false;
	for (Climate climate : {Climate::Mild, Climate::North, Climate::South, Climate::Toy}) {
		World w(Game(7, 8, climate), Threads);
		std::string why;
		Check(Healthy(w, why) && SoundTowns(w, why), "sound towns " + why, double(climate));
		const NetworkPtr net = w.Net();
		for (const EdgePtr &e : net->edges) if (e && e->road == RoadKind::Lane) {
			const Vec2 p = e->path.At(e->Length() / 2);
			const TownData *near = nullptr;
			for (auto &[id, t] : w.Cities()->list) if (!near || (t.Centre() - p).Length() < (near->Centre() - p).Length()) near = &t;
			lanes[near->lay == TownLay::Desert]++;
			if (stopped) continue;
			StationDraft d;
			d.kind = StopKind::Bus; d.join = JOIN_NONE; d.ax = Mm(p.x); d.ay = Mm(p.y);
			stopped = w.Do({1, BuildStation{d}}, Threads).ok;
		}
		const Buildings &all = w.Cities()->buildings;
		for (auto &[cell, list] : all.Cells()) for (const BuildingPtr &b : *list) {
			const TownData &t = w.Cities()->list.at(b->town);
			if (b->zone != Zone::Middle || LikeOf(b->kind) == BuildingKind::Park || LikeOf(b->kind) == BuildingKind::Square) continue;
			Sum &sum = of[size_t(t.lay)];
			const Hit h = w.Net()->Nearest(b->p.XY() + b->Front() * (b->depth / 2 + 4), 24, Kind::Road);
			if (!h.edge) continue;
			sum.front += std::min(20.0, h.distance + 4 - RulesOf(*w.Net()->GetEdge(h.edge)).side);
			sum.n++; sum.touching += b->touches != 0;
		}
	}
	/* Towns that began in version 44 keep their larger yards. */
	TownData now, then, same;
	now.lay = TownLay::Cold; now.people = 2000; now.roomy = false;
	for (uint32_t version : {16u, 17u}) {
		Saver to; to.version = version; to(std::as_const(now));
		Loader from(to.bytes); from.version = version; from(version < 17 ? then : same);
	}
	Check(then.lay == TownLay::Cold && then.Radius() > now.Radius() * 1.1 && same.Radius() == now.Radius(), "a cold town of version 44 keeps its larger yards");
	Check(lanes[1] > 20 && lanes[0] == 0, "narrow lanes in the desert only", lanes[1]);
	Check(stopped, "a bus stops in a lane");
	double front[size_t(TownLay::COUNT)], rows[size_t(TownLay::COUNT)];
	for (size_t i = 0; i < size_t(TownLay::COUNT); i++) {
		const Sum &x = of[i];
		front[i] = x.front / std::max(1, x.n); rows[i] = double(x.touching) / std::max(1, x.n);
		std::printf("  lay %zu: %d houses, %.1f m in front, %.0f%% touch another one\n", i, x.n, front[i], rows[i] * 100);
		Check(x.n > 30, "towns of this kind", x.n);
	}
	const auto at = [](const double *list, TownLay lay) { return list[size_t(lay)]; };
	Check(at(front, TownLay::Cold) > at(front, TownLay::Mild) + 2 && at(front, TownLay::Rainforest) > at(front, TownLay::Mild) + 1, "gardens in the cold world and the rainforest");
	Check(at(rows, TownLay::Desert) > at(rows, TownLay::Mild) + 0.1 && at(rows, TownLay::Cold) < 0.1 && at(rows, TownLay::Toy) < 0.1, "rows in the desert, loose houses elsewhere");
}

/** Offices and towers in the heart of a city may take up to seven plots, others three. */
static void TestTowers()
{
	NewGame g = Game(7, 8);
	TownWish wish;
	wish.name = "Bigham"; wish.people = 20000;
	MapChoices c = g.map->Choices();
	c.town_wishes.push_back(wish);
	g.map = MapPlan::Make(c, Threads);
	g.settings[Setting::FirstYear] = 1970;
	World w(g, Threads);
	const TownData *big = TownLike(w, 15000, 99999);
	if (!big) { Check(false, "a city"); return; }
	TownData t = *big;
	const auto around = w.Around(1);
	const TownLand land{w.land, *w.Net(), w.Cities()->buildings, *w.Money()->Sites(), w.Cities()->districts, around.get(), w.Cities()->rules, w.Money()->clock.day + 365 * 60, w.Money()->Today().year + 60};
	size_t heart = 0, other = 0;
	int towers = 0;
	for (int i = 0; i < 1500; i++) {
		Building out;
		std::vector<BuildingPtr> old;
		if (!PlanLarger(land, t, out, old)) continue;
		const bool tall = SpecOf(out.kind).least_floors >= 5 && ZoneAt(t, old[0]->p.XY()) == Zone::Core;
		towers += tall;
		(tall ? heart : other) = std::max(tall ? heart : other, old.size());
	}
	Check(heart > 3 && heart <= 7, "a tower takes the plots that it needs", double(heart));
	Check(other <= 3 && towers > 0, "others at most three", double(other));
}

int main(int count, char **words)
{
	struct Part { const char *name; std::function<void()> run; } parts[] = {{"made1", [] { TestMade(1); }}, {"made2", [] { TestMade(2); }}, {"made3", [] { TestMade(3); }}, {"growth", TestGrowth}, {"lay", TestLay}, {"towers", TestTowers}, {"shape", TestShape}, {"council", TestCouncil}, {"plots", TestPlots}, {"wild1", [] { TestWild(1); }}, {"wild2", [] { TestWild(2); }}, {"wild3", [] { TestWild(3); }}, {"great", TestGreat}, {"fill", TestFill}, {"scenic", TestScenic}, {"debt", TestDebt}, {"shops", TestShops}, {"works", TestWorks}, {"hard", TestHard}, {"tunnels", TestTunnels}, {"same", TestSame}};
	for (const Part &p : parts) if (count < 2 || !std::strcmp(words[1], p.name)) p.run();
	std::printf("%d failed\n", failures);
	return failures != 0;
}
