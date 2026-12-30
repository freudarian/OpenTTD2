// Riverfold: checks of lighthouses and transmitters. mark_test PART runs one part: map, build, own.
#include "common.h"
#include "rv/addon.h"
#include "rv/property.h"
#include "rv/save.h"
#include "rv/survey.h"

static void TestMap()
{
	double over = 0;
	int hidden = 0, rays = 0;
	int lights = 0, masts = 0, maps = 0, bare = 0;
	bool dry = true, level = true, coast = true, apart = true, clear = true, seen = false;
	for (int k = 0; k < 16; k++) {
		MapChoices c;
		c.seed = uint32_t(300 + k); c.width = c.depth = k % 4 == 3 ? 16 : 8; c.relief = Relief(k % 4); c.climate = Climate(k / 4); c.sea = uint8_t(10 + k * 3);
		auto m = MapPlan::Make(c, Threads);
		maps++;
		int here = 0;
		for (const Landmark &l : m->Landmarks()) {
			(l.kind == LandmarkKind::Lighthouse ? lights : masts)++;
			here += l.kind == LandmarkKind::Lighthouse;
			double low = 1e9, high = -1e9;
			int sea = 0;
			for (int a = 0; a < 16; a++) {
				const Vec2 way{Cos(a * PI / 8), Sin(a * PI / 8)}, q = l.p + way * Landmark::ROUND;
				const double h = m->Height(q.x, q.y);
				low = std::min(low, h); high = std::max(high, h);
				dry &= m->Water(q.x, q.y) == MapPlan::NO_WATER;
				sea += m->Height(l.p.x + way.x * 600, l.p.y + way.y * 600) < 0;
				if (l.kind == LandmarkKind::Transmitter) for (double far : {400.0, 900.0}) { const double off = m->Height(l.p.x + way.x * far, l.p.y + way.y * far) - m->Height(l.p.x, l.p.y); over = std::max(over, off); hidden += off > 0; rays++; }
			}
			level &= high - low < 6;
			if (l.kind == LandmarkKind::Lighthouse) coast &= sea >= 6;
			for (const Landmark &o : m->Landmarks()) if (&o != &l) apart &= (o.p - l.p).Length() > (o.kind == l.kind ? 2499 : 399);
			for (const TownPlace &t : m->Towns()) clear &= (t.p - l.p).Length() > t.radius;
			seen |= !l.name.empty() && l.name.find(" of ") != std::string::npos;
		}
		bare += here == 0;
	}
	std::printf("      %d maps: %d lighthouses, %d transmitters; %d without a lighthouse\n", maps, lights, masts, bare);
	Check(lights > 25 && masts > 20, "there are lighthouses and transmitters", lights);
	Check(dry && level, "on dry and level land");
	Check(coast, "lighthouses look out over the sea");
	Check(over < 8, "transmitters stand on top", over);
	std::printf("      %d of %d places around them are higher\n", hidden, rays);
	Check(apart && clear, "apart from each other and from towns");
	Check(seen, "they are called after a town");

	MapChoices c;
	c.seed = 303; c.sea = 40; c.rules = 2;
	auto old = MapPlan::Make(c, Threads);
	c.rules = 3;
	auto now = MapPlan::Make(c, Threads);
	Check(old->Landmarks().empty() && !now->Landmarks().empty() && old->Towns().size() == now->Towns().size() && old->Sites().size() == now->Sites().size(), "older games stay as they were", double(now->Landmarks().size()));

	/* The light. */
	const Landmark l{LandmarkKind::Lighthouse, {0, 0}, 0, 24, 5, ""};
	int flashes = 0, bright = 0;
	bool was = false;
	for (int i = 0; i < 6000; i++) { const bool on = l.Light({3000, 800}, i * 0.02) > 0.3; flashes += on && !was; bright += on; was = on; }
	Check(flashes >= 14 && flashes <= 20 && bright < 600, "two flashes in each turn, and dark between them", flashes);
}

static void TestBuild()
{
	NewGame game;
	MapChoices c;
	c.seed = 311; c.width = c.depth = 8; c.sea = 35;
	game.map = MapPlan::Make(c, Threads);
	game.settings[Setting::Unlimited] = 1;
	auto w = std::make_unique<World>(game, Threads);
	const Landmark *tower = nullptr, *mast = nullptr;
	for (const Landmark &l : w->Map()->Landmarks()) (l.kind == LandmarkKind::Lighthouse ? tower : mast) = &l;
	Check(tower && mast, "both kinds");
	if (!tower || !mast) return;
	auto level = [&] { double worst = 0; for (const Landmark &l : w->Map()->Landmarks()) for (int k = 0; k < 8; k++) worst = std::max(worst, std::abs(w->land.Height(l.p.x + Cos(k * PI / 4) * 5, l.p.y + Sin(k * PI / 4) * 5) - w->land.Height(l.p.x, l.p.y))); return worst; };
	Check(level() < 0.3, "the ground below them is level", level());
	int refused = 0, tried = 0;
	std::string why;
	for (const Landmark *l : {tower, mast}) for (int k = 0; k < 4; k++) {
		const Vec2 way{Cos(k * PI / 4), Sin(k * PI / 4)}, a = l->p - way * 90, b = l->p + way * 90;
		const Command line = Line(k % 2 ? Kind::Track : Kind::Road, a, b);
		const auto preview = w->Try(std::get<Build>(line.what));
		tried++;
		refused += !preview.problem.empty();
		if (preview.problem.find("lighthouse") != std::string::npos || preview.problem.find("transmitter") != std::string::npos) why = preview.problem;
	}
	Check(refused == tried && !why.empty(), "no road or track goes through one", refused);
	std::printf("      %s\n", why.c_str());
	Result r = w->Do({1, Remove{Mm(tower->p.x), Mm(tower->p.y)}}, Threads);
	Check(!r.ok && r.message.find("lighthouse") != std::string::npos, "nobody can remove it");
	for (int k = 0; k < 6; k++) w->Do({1, Sculpt{Brush::Raise, Mm(mast->p.x + 12), Mm(mast->p.y), 40000, 3000, 900000}}, Threads);
	Check(level() < 0.3, "a brush leaves its ground alone", level());
	w->Do({1, PlantTrees{Mm(mast->p.x), Mm(mast->p.y), 40000}}, Threads);
	int trees = 0;
	for (const Tree &t : w->Trees()->In(mast->p - Vec2{9, 9}, mast->p + Vec2{9, 9})) trees += (t.p - mast->p).Length() < 7;
	Check(trees == 0, "no tree grows there", trees);
	r = w->Do({1, BuyLand{Mm(mast->p.x), Mm(mast->p.y), Mm(mast->p.x), Mm(mast->p.y)}}, Threads);
	Check(!r.ok, "nobody can buy it");

	/* Towns grow, but not into it. */
	bool house = false;
	for (const Landmark &l : w->Map()->Landmarks()) house |= !w->Homes()->Near(l.p - Vec2{8, 8}, l.p + Vec2{8, 8}).empty() && w->Homes()->At(l.p, 5);
	for (const SitePtr &s : *w->Money()->Sites()) for (const Landmark &l : w->Map()->Landmarks()) house |= s->Distance(l.p) < 8;
	Check(!house, "houses and industries stand beside them");

	std::string problem;
	auto copy = Unpack(Pack(*w->Freeze(), {}, 1, Threads), Threads, problem);
	Check(copy && copy->Digest() == w->Digest() && copy->Map()->Landmarks().size() == w->Map()->Landmarks().size(), "a saved game has them again");
	if (!copy) return;
	for (int i = 0; i < 400; i++) { w->Step(); copy->Step(); }
	Check(copy->Digest() == w->Digest(), "and goes on the same");
}

/** The objects of add-ons: over a new map, placed by hand, and removed. */
static void TestOwn()
{
	const std::string text = R"(addon things
name Things
maker Somebody
license CC0
object old-oak
	like transmitter
	name Old oak
	height 18
	room 8
	many 30
	place woods
object pebble
	like lighthouse
	name Pebble
	height 2
	room 4
	many 40
	place anywhere
	remove yes
object statue
	like lighthouse
	name Statue
	height 9
	room 5
	price 1000
	build yes
	remove yes
	years 1900 1960
)";
	std::vector<AddOnProblem> wrong;
	MapChoices c;
	c.seed = 311; c.width = c.depth = 8; c.sea = 35;
	const auto plain = MapPlan::Make(c, Threads);
	Check(UseAddOns({{text, {}}}, wrong), "the add-on works " + (wrong.empty() ? "" : wrong[0].text));
	if (!wrong.empty()) return;
	const LandmarkKind oak = LandmarkKind(Goods().Find(Good::Object, "things:old-oak")), pebble = LandmarkKind(Goods().Find(Good::Object, "things:pebble")), statue = LandmarkKind(Goods().Find(Good::Object, "things:statue"));
	Check(Known(oak) && Known(statue) && oak > LandmarkKind::COUNT && !Known(LandmarkKind::COUNT) && LikeOf(oak) == LandmarkKind::Transmitter, "new kinds", double(oak));
	NewGame game;
	game.map = MapPlan::Make(c, Threads);
	game.settings[Setting::FirstYear] = 1930; game.settings[Setting::Rivals] = 0;
	const MapPlan &map = *game.map;
	int oaks = 0, pebbles = 0;
	bool same = true, dry = true, apart = true;
	for (size_t i = 0; i < map.Landmarks().size(); i++) {
		const Landmark &l = map.Landmarks()[i];
		if (i < plain->Landmarks().size()) { const Landmark &o = plain->Landmarks()[i]; same &= o.kind == l.kind && o.p.x == l.p.x && o.p.y == l.p.y && o.name == l.name; continue; }
		oaks += l.kind == oak; pebbles += l.kind == pebble;
		dry &= map.Water(l.p.x, l.p.y) == MapPlan::NO_WATER;
		for (size_t k = 0; k < i; k++) apart &= (map.Landmarks()[k].p - l.p).Length() >= 149;
		if (l.kind == oak) dry &= map.GroundAt(l.p.x, l.p.y, map.Height(l.p.x, l.p.y)).forest >= 0.5;
	}
	std::printf("      %d oaks and %d pebbles, such as %s\n", oaks, pebbles, map.Landmarks().back().name.c_str());
	Check(same && oaks >= 10 && pebbles >= 20 && oaks <= 20 && pebbles <= 27, "they are spread over the map, and the rest stays as it was", oaks + pebbles);
	Check(dry && apart, "each in its own place");
	/* The quick search gives what a slow one does. */
	Random random{4};
	int hits = 0;
	bool right = true;
	for (int n = 0; n < 20000; n++) {
		const double x = random.Below(8000), y = random.Below(8000), room = random.Below(60);
		const Vec2 p{x - 4000, y - 4000};
		bool any = false;
		for (const Landmark &l : map.Landmarks()) any |= (l.p - p).Length() < l.Round() + room;
		const Landmark *found = map.LandmarkAt(p, room);
		hits += any;
		right &= any == (found != nullptr) && (!found || (found->p - p).Length() < found->Round() + room);
	}
	Check(right && hits > 50, "the search finds all of them", hits);

	auto w = std::make_unique<World>(game, Threads);
	auto digest = [&] { return w->Digest(); };
	auto at = [](Vec2 p) { return Remove{Mm(p.x), Mm(p.y)}; };
	const Landmark *tree = nullptr, *stone = nullptr;
	for (const Landmark &l : map.Landmarks()) { if (l.kind == oak) tree = &l; if (l.kind == pebble) stone = &l; }
	Result r = w->Do({1, at(tree->p)}, Threads);
	Check(!r.ok && r.message.find("has to stay") != std::string::npos, "an oak stays: " + r.message);
	const size_t many = MarksIn(map, w->Bought().get(), {-1e5, -1e5}, {1e5, 1e5}).size();
	const double before = w->land.Height(stone->p.x, stone->p.y);
	r = w->Do({1, at(stone->p)}, Threads);
	Check(r.ok && !MarkAt(&map, w->Bought().get(), stone->p, 0) && MarksIn(map, w->Bought().get(), {-1e5, -1e5}, {1e5, 1e5}).size() == many - 1, "a pebble can go " + r.message);
	Check(w->Do({1, Undo{}}, Threads).ok && MarkAt(&map, w->Bought().get(), stone->p, 0) && std::abs(w->land.Height(stone->p.x, stone->p.y) - before) < 0.01, "and come back");
	Check(w->Do({1, Redo{}}, Threads).ok && !MarkAt(&map, w->Bought().get(), stone->p, 0), "and go again");
	r = w->Do(Line(Kind::Road, stone->p - Vec2{40, 0}, stone->p + Vec2{40, 0}), Threads);
	if (r.ok) Check(!w->Do({1, PutMark{statue, Mm(stone->p.x), Mm(stone->p.y), 0}}, Threads).ok, "a road goes there now");
	std::printf("      a road there: %s\n", r.message.empty() ? "yes" : r.message.c_str());

	/* By hand. */
	Check(!w->Do({1, PutMark{LandmarkKind::Lighthouse, Mm(tree->p.x + 60), Mm(tree->p.y), 0}}, Threads).ok && !w->Do({1, PutMark{LandmarkKind::COUNT, 0, 0, 0}}, Threads).ok && !w->Do({1, PutMark{LandmarkKind(200), 0, 0, 0}}, Threads).ok, "a company places no lighthouse, and nothing that does not exist");
	std::map<std::string, int> no;
	std::vector<Vec2> placed;
	int64_t paid = 0;
	for (int n = 0; n < 3000 && placed.size() < 40; n++) {
		const double x = random.Below(7600), y = random.Below(7600);
		const Vec2 p{x - 3800, y - 3800};
		const PutMark c{statue, Mm(p.x), Mm(p.y), 700};
		const auto around = w->Around(1);
		const MarkPlan plan = PlanMark(Place{&w->land, *w->Net(), *w->Houses(), {}, &map, w->Homes().get(), w->Stops()->Plan().get(), w->Rail()->Plan().get(), w->Roads()->Plan().get(), w->Bought().get()}, *around, c, false);
		const int64_t cash = w->Money()->companies.at(1).cash;
		r = w->Do({1, c}, Threads);
		if (plan.ok != r.ok && r.message.find("Ships") == std::string::npos) Check(false, "the preview says something else: " + plan.problem + " / " + r.message);
		if (!r.ok) { no[r.message]++; continue; }
		if (r.cost != plan.cost || cash - w->Money()->companies.at(1).cash != plan.cost) Check(false, "another price");
		paid += r.cost;
		placed.push_back(p);
		const Landmark *l = MarkAt(&map, w->Bought().get(), p, 0);
		if (!l || l->id != r.id || l->company != 1 || l->kind != statue) { Check(false, "it is not found"); break; }
		double off = 0;
		for (int k = 0; k < 8; k++) off = std::max(off, std::abs(w->land.Height(p.x + Cos(k * PI / 4) * 3, p.y + Sin(k * PI / 4) * 3) - l->z));
		if (off > 0.3) Check(false, "the ground is not level", off);
	}
	for (auto &[m, n] : no) std::printf("      %4d  %s\n", n, m.c_str());
	Check(placed.size() == 40 && paid > 0, "statues here and there", double(placed.size()));
	if (placed.empty()) return;
	Check(!w->Do({1, PutMark{statue, Mm(placed[0].x + 6), Mm(placed[0].y), 0}}, Threads).ok, "not in each other");
	Check(!w->Do(Line(Kind::Road, placed[0] - Vec2{60, 0}, placed[0] + Vec2{60, 0}), Threads).ok, "no road through it");
	const std::vector<Fact> facts = WhatIsHere(*w, placed[0], 1);
	Check(!facts.empty() && facts[0].text.find("Statue") == 0, "the window says what it is: " + (facts.empty() ? "" : facts[0].text));
	r = w->Do({1, Clear{Mm(placed[1].x - 30), Mm(placed[1].y - 30), Mm(placed[1].x + 30), Mm(placed[1].y + 30)}}, Threads);
	Check(r.ok && !MarkAt(&map, w->Bought().get(), placed[1], 0), "clearing takes it along " + r.message);

	/* Another company, and a saved game. */
	Check(w->Do({2, EconomyCommand{StartCompany{}}, 2}, Threads).ok || w->Money()->companies.contains(2), "a second company");
	if (w->Money()->companies.contains(2)) Check(!w->Do({2, at(placed[2]), 2}, Threads).ok, "it leaves the statues of the first alone");
	std::string problem;
	std::vector<uint8_t> bytes = Pack(*w->Freeze(), {}, 1, Threads);
	auto copy = Unpack(bytes, Threads, problem);
	Check(copy && copy->Digest() == digest() && copy->Bought()->marks.size() == 39 && copy->Bought()->gone.size() == 1, "a saved game has them again " + problem);
	if (copy) {
		const Parallel threads = Threads;
		for (int i = 0; i < 2 * World::MONTH; i++) { w->Step(&threads); copy->Step(&threads); }
		Check(copy->Digest() == digest(), "and goes on the same");
		int trees = 0;
		for (Vec2 p : placed) if (MarkAt(&map, w->Bought().get(), p, 0)) for (const Tree &t : w->Trees()->In(p - Vec2{5, 5}, p + Vec2{5, 5})) trees += (t.p - p).Length() < 4;
		Check(trees == 0, "no tree grows into them", trees);
	}
	copy = nullptr;

	/* In Creative anything goes. */
	Check(w->Do({1, EconomyCommand{ChangeSetting{Setting::Creative, 1}}}, Threads).ok, "Creative");
	r = w->Do({1, at(tree->p)}, Threads);
	Check(r.ok && r.cost == 0, "there even an oak can go " + r.message);
	r = w->Do({1, PutMark{LandmarkKind::Lighthouse, Mm(tree->p.x), Mm(tree->p.y), 0}}, Threads);
	Check(r.ok && MarkAt(&map, w->Bought().get(), tree->p, 0)->company == 0, "and a lighthouse can come " + r.message);
	w = nullptr;
	game.map = nullptr;
	Check(UseAddOns({}, wrong), "away again");
}

int main(int argc, char **argv)
{
	const std::string part = argc > 1 ? argv[1] : "map";
	if (part == "map") TestMap();
	if (part == "build") TestBuild();
	if (part == "own") TestOwn();
	std::printf("%d failed\n", failures);
	return failures != 0;
}
