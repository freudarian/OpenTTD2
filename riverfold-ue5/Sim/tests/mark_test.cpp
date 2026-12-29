// Riverfold: checks of lighthouses and transmitters. mark_test PART runs one part: map, build.
#include "common.h"
#include "rv/save.h"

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

int main(int argc, char **argv)
{
	const std::string part = argc > 1 ? argv[1] : "map";
	if (part == "map") TestMap();
	if (part == "build") TestBuild();
	std::printf("%d failed\n", failures);
	return failures != 0;
}
