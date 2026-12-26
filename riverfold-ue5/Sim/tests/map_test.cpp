// Riverfold: checks of new maps. map_test PART runs one part: quick, many, large, same.
#include "rv/map.h"
#include <chrono>
#include <cstdio>
#include <set>
#include <thread>

using namespace rv;
static int failures = 0;
static void Check(bool ok, const char *what, double value = 0) { std::printf("%s  %s (%.4g)\n", ok ? "ok  " : "FAIL", what, value); failures += !ok; }
static void Threads(int count, const std::function<void(int)> &work)
{
	std::atomic<int> next = 0;
	std::vector<std::thread> pool;
	for (int t = 0; t < 8; t++) pool.emplace_back([&] { for (int i; (i = next++) < count;) work(i); });
	for (std::thread &t : pool) t.join();
}
static void Serial(int count, const std::function<void(int)> &work) { for (int i = 0; i < count; i++) work(i); }
static double Now() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

static MapChoices Some(uint32_t seed, int size, Relief relief, Climate climate) { MapChoices c; c.seed = seed; c.width = c.depth = size; c.relief = relief; c.climate = climate; return c; }

/** Everything that must hold on any map. */
static bool Healthy(const MapPlan &m, std::string &why)
{
	char text[200];
	auto bad = [&](const char *what, double x, double y, double value) { std::snprintf(text, sizeof text, "%s at %.1f, %.1f: %.3f", what, x, y, value); why = text; return false; };
	for (const River &r : m.Rivers()) {
		if (r.points.size() < 4) return bad("short river", 0, 0, double(r.points.size()));
		for (size_t i = 0; i < r.points.size(); i++) {
			const RiverPoint &p = r.points[i];
			if (i > 0) {
				if (p.p.z > r.points[i - 1].p.z + 1e-9) return bad("a river climbs", p.p.x, p.p.y, p.p.z - r.points[i - 1].p.z);
				if ((p.p.XY() - r.points[i - 1].p.XY()).Length() > 90) return bad("a gap in a river", p.p.x, p.p.y, (p.p.XY() - r.points[i - 1].p.XY()).Length());
			}
			if (p.p.z < 0) return bad("a river below the sea", p.p.x, p.p.y, p.p.z);
			double w = m.Water(p.p.x, p.p.y);
			if (w == MapPlan::NO_WATER) return bad("a dry river", p.p.x, p.p.y, p.p.z - m.Height(p.p.x, p.p.y));
			if (std::abs(w - p.p.z) > 1.2) return bad("wrong water in a river", p.p.x, p.p.y, w - p.p.z);
		}
		const RiverPoint &end = r.points.back();
		if (r.into >= 0) {
			double near = 1e9, z = 0;
			for (const RiverPoint &q : m.Rivers()[r.into].points) if (double d = (q.p.XY() - end.p.XY()).Length(); d < near) { near = d; z = q.p.z; }
			if (near > 1 || std::abs(z - end.p.z) > 0.01) return bad("a river misses the one it joins", end.p.x, end.p.y, near);
		} else if (r.to_sea) {
			if (end.p.z != 0) return bad("a river ends above the sea", end.p.x, end.p.y, end.p.z);
		} else if (m.Inside(end.p.x, end.p.y)) return bad("a river ends nowhere", end.p.x, end.p.y, 0);
	}
	/* Water never stands beside lower dry land. */
	Random random{m.Choices().seed};
	Vec2 half = m.Half();
	auto look = [&](double x, double y) {
		double here = m.Water(x, y);
		if (here == MapPlan::NO_WATER) return true;
		for (int k = 0; k < 4; k++) {
			double a = x + (k == 0) - (k == 1), b = y + (k == 2) - (k == 3), next = m.Water(a, b);
			if (next == MapPlan::NO_WATER) { double z = m.Height(a, b); if (z < here - 0.4) return bad("water stands above dry land", a, b, here - z); }
			else if (std::abs(next - here) > 1.6) return bad("a step in the water", a, b, next - here);
		}
		return true;
	};
	for (const River &r : m.Rivers()) for (size_t i = 0; i + 1 < r.points.size(); i += 5) {
		const RiverPoint &p = r.points[i];
		Vec2 side = (r.points[i + 1].p.XY() - p.p.XY()).Unit().Left();
		for (double d = -p.width; d <= p.width; d += 0.8) if (!look(p.p.x + side.x * d, p.p.y + side.y * d)) return false;
	}
	for (const Lake &l : m.Lakes()) for (double y = l.low.y; y < l.high.y; y += 23) for (double x = l.low.x; x < l.high.x; x += 1) if (!look(x, y)) return false;
	/* No cliffs in one metre, except on a river bank. */
	for (int i = 0; i < 40000; i++) {
		double x = (random.Below(100000) / 50000.0 - 1) * half.x;
		double y = (random.Below(100000) / 50000.0 - 1) * half.y;
		double z = m.Height(x, y), step = std::max(std::abs(m.Height(x + 1, y) - z), std::abs(m.Height(x, y + 1) - z));
		if (step > 1.6) return bad("a cliff", x, y, step);
		Ground g = m.GroundAt(x, y, z);
		for (float v : {g.forest, g.farm, g.sand, g.town, g.rock, g.marsh, g.snow, g.desert, g.jungle}) if (!(v >= 0 && v <= 1)) return bad("wrong ground", x, y, v);
	}
	std::set<std::string> names;
	for (const TownPlace &t : m.Towns()) {
		if (m.Water(t.p.x, t.p.y) != MapPlan::NO_WATER || !m.Inside(t.p.x, t.p.y, 100)) return bad("a town in the water", t.p.x, t.p.y, t.people);
		if (t.name.empty() || !names.insert(t.name).second) return bad("a name twice", t.p.x, t.p.y, 0);
		for (const TownPlace &o : m.Towns()) if (&o != &t && (o.p - t.p).Length() < (o.radius + t.radius) * 1.05) return bad("towns too close", t.p.x, t.p.y, (o.p - t.p).Length());
	}
	for (const Site &s : m.Sites()) {
		bool wet = m.Water(s.p.x, s.p.y) != MapPlan::NO_WATER;
		if (wet != (s.use == Use::Offshore)) return bad("an industry in the wrong element", s.p.x, s.p.y, int(s.use));
		for (const TownPlace &t : m.Towns()) if ((t.p - s.p).Length() < t.radius) return bad("an industry in a town", s.p.x, s.p.y, int(s.use));
	}
	return true;
}

static void CheckHealthy(const MapPlan &m, const char *what, double value = 0)
{
	std::string why;
	bool ok = Healthy(m, why);
	Check(ok, (std::string(what) + " " + why).c_str(), value);
}

static void TestQuick()
{
	for (int k = 0; k < 4; k++) {
		auto m = MapPlan::Make(Some(uint32_t(k + 1), k == 3 ? 4 : 8, Relief(k), Climate(k)), Threads);
		CheckHealthy(*m, "a healthy map", k);
	}
	MapChoices c = Some(5, 8, Relief::Hilly, Climate::Mild);
	auto a = MapPlan::Make(c, Threads), b = MapPlan::Make(c, Serial);
	Check(a->Digest() == b->Digest(), "one thread and eight threads make the same map");
	c.seed = 6;
	Check(MapPlan::Make(c, Threads)->Digest() != a->Digest(), "another number gives another map");
	c.seed = 5;
	int calls = 0;
	Check(MapPlan::Make(c, Threads, [&](const char *, double) { return ++calls < 3; }) == nullptr, "making a map can be stopped", calls);
	c.width = 5;
	Check(!c.Problem().empty(), "a wrong size is refused");

	/* The picture of the water covers the water of the rules, and all triangles lie the right way up. */
	{
		WaterShape one = a->WaterIn(-6000, -6000, 12000);
		size_t parts = 0;
		for (int j = 0; j < 12; j++) for (int i = 0; i < 12; i++) parts += a->WaterIn(-6000 + i * 1000, -6000 + j * 1000, 1000).indices.size();
		double turned = 0, water = 0, full = 0;
		for (size_t i = 0; i < one.indices.size(); i += 3) {
			Vec3 p = one.points[one.indices[i]], q = one.points[one.indices[i + 1]], r = one.points[one.indices[i + 2]];
			double size = (q.XY() - p.XY()).Cross(r.XY() - p.XY()) / 2;
			if (size < -1) turned -= size;
			full += std::abs(size);
			if (Vec2 mid = (p.XY() + q.XY() + r.XY()) * (1 / 3.0); a->Water(mid.x, mid.y) != MapPlan::NO_WATER) water += std::abs(size);
		}
		Check(parts == one.indices.size() && parts > 1000, "squares of water fit together", double(parts));
		Check(turned < full * 0.01, "water is seen from above", turned / full);
		Check(water > full * 0.6, "most of the drawn water is real water", water / full);
	}

	/* Farms have fields, loggers have trees, mines have hills. */
	double fields = 0, woods = 0, mines = 0, all = 0;
	int farms = 0, loggers = 0, pits = 0, n = 0;
	auto large = MapPlan::Make(Some(9, 16, Relief::Hilly, Climate::Mild), Threads);
	auto around = [&](Vec2 p, double r, auto value) { double sum = 0; for (int i = 0; i < 64; i++) { double t = i * 2.4, d = r * std::sqrt((i + 0.5) / 64); Vec2 q = p + Vec2{Cos(t), Sin(t)} * d; sum += value(q) / 64; } return sum; };
	auto farm = [&](Vec2 q) { return double(large->GroundAt(q.x, q.y, large->Height(q.x, q.y)).farm); };
	auto wood = [&](Vec2 q) { return double(large->GroundAt(q.x, q.y, large->Height(q.x, q.y)).forest); };
	auto slope = [&](Vec2 q) { return large->Slope(q.x, q.y); };
	for (const Site &s : large->Sites()) {
		if (s.use == Use::Farm) { fields += around(s.p, s.radius * 0.8, farm); farms++; }
		if (s.use == Use::Forest) { woods += around(s.p, s.radius * 0.7, wood); loggers++; }
		if (s.use == Use::Mine) { mines += around(s.p, 150, slope); pits++; }
	}
	Random random{3};
	for (int i = 0; i < 4000; i++) { double x = random.Below(16000) - 8000.0; double y = random.Below(16000) - 8000.0; if (large->Height(x, y) > 0) { all += large->Slope(x, y); n++; } }
	Check(farms > 3 && fields / farms > 0.6, "farms have fields around them", fields / farms);
	Check(loggers > 3 && woods / loggers > 0.55, "forests have trees", woods / loggers);
	Check(pits > 3 && mines / pits > all / n, "mines lie in hills", mines / pits / (all / n));

	/* A picture of heights goes out and comes back. */
	auto picture = std::make_shared<HeightPicture>(a->Heights(512, 512, Threads));
	c = Some(5, 8, Relief::Hilly, Climate::Mild);
	c.picture = picture;
	auto back = MapPlan::Make(c, Threads);
	double off = 0;
	int count = 0;
	for (double y = -3900; y < 3900; y += 97) for (double x = -3900; x < 3900; x += 97) { double z = a->Height(x, y); if (z > 1) { off += std::abs(back->Height(x, y) - z); count++; } }
	Check(off / count < 3.5, "a saved picture gives the same hills", off / count);
	CheckHealthy(*back, "a healthy map from a picture");
	auto peak = std::make_shared<HeightPicture>();
	peak->width = peak->height = 64; peak->grey.assign(64 * 64, 20000); peak->highest = 500;
	for (int j = 0; j < 64; j++) for (int i = 0; i < 64; i++) peak->grey[size_t(j) * 64 + i] = uint16_t(std::max(4000.0, 65535 - 5000 * std::sqrt(double((i - 48) * (i - 48) + (j - 10) * (j - 10)))));
	for (int turns = 0; turns < 4; turns++) {
		peak->turns = uint8_t(turns);
		c.picture = std::make_shared<HeightPicture>(*peak);
		auto m = MapPlan::Make(c, Threads);
		Vec2 want{48 / 63.0 * 8000 - 4000, 4000 - 10 / 63.0 * 8000}, best{};
		for (int t = 0; t < turns; t++) want = want.Left();
		double high = 0;
		for (double y = -3950; y < 3950; y += 25) for (double x = -3950; x < 3950; x += 25) if (double z = m->Height(x, y); z > high) { high = z; best = {x, y}; }
		Check((best - want).Length() < 150 && high > 400, "the mountain of a picture is where it belongs", (best - want).Length());
	}
	c = Some(5, 8, Relief::Hilly, Climate::Mild);
	int line = 0;
	bool read = ReadTowns("# mine\nBeek, 0, 100, 900\r\nVer weg,90000,0\nMid,1500,-900,300\n", c.town_wishes, line);
	Check(read && c.town_wishes.size() == 3 && c.town_wishes[0].people == 900, "a list of towns is read", double(c.town_wishes.size()));
	std::vector<TownWish> none;
	read = ReadTowns("A,1,2\nB,x,2\n", none, line);
	Check(!read && line == 2, "a wrong line is named", line);
	auto listed = MapPlan::Make(c, Threads);
	Check(listed->Towns()[0].name == "Beek" && !listed->MissedTowns().empty(), "towns of a list are on the map", double(listed->MissedTowns().size()));
	CheckHealthy(*listed, "a healthy map with a list of towns");
	c = MapChoices{};
	c.empty = true;
	auto blank = MapPlan::Make(c, Threads);
	Check(blank->Towns().empty() && blank->Sites().empty() && blank->Rivers().empty() && blank->Height(100, 200) == 6 && blank->Height(-3000, 77) == 6, "an empty map is flat and empty");
}

/** Many maps of all kinds. */
static void TestMany(int from, int to)
{
	int wrong = 0, towns = 0, dull = 0;
	for (int k = from; k < to; k++) {
		static const int SIZE[] = {2, 4, 8, 16, 8, 4};
		MapChoices c = Some(uint32_t(1000 + k), SIZE[k % 6], Relief(k / 2 % 4), Climate(k / 3 % 4));
		c.depth = SIZE[(k / 6 + k) % 6];
		c.sea = uint8_t(k * 13 % 71); c.roughness = uint8_t(k * 37 % 101); c.variety = uint8_t(k * 53 % 101);
		c.rivers = Amount(k * 7 / 3 % 4); c.lakes = Amount(k * 5 / 2 % 4); c.wetlands = Amount(k % 4); c.towns = Amount(1 + k % 3); c.trees = Amount(k / 5 % 4);
		c.names = NameStyle(k % 7);
		auto m = MapPlan::Make(c, Threads);
		std::string why;
		if (!Healthy(*m, why)) { wrong++; std::printf("map %d: %s\n", k, why.c_str()); }
		towns += int(m->Towns().size());
		if (c.sea < 60 && m->Towns().size() < 2) { dull++; std::printf("map %d: %zu towns, %d x %d km, relief %d, sea %d\n", k, m->Towns().size(), c.width, c.depth, int(c.relief), c.sea); }
	}
	Check(wrong == 0, "all maps are healthy", wrong);
	Check(dull <= (to - from) / 12, "nearly all maps have at least two towns", dull);
	std::printf("%d towns\n", towns);
}

static void TestLarge()
{
	for (int k = 0; k < 4; k++) {
		double t = Now();
		auto m = MapPlan::Make(Some(uint32_t(21 + k), 32, Relief((k * 2 + 1) % 4), Climate(k)), Threads);
		std::printf("32 km made in %.0f ms\n", Now() - t);
		CheckHealthy(*m, "a healthy map of 32 km", k);
		int cities = 0, hamlets = 0;
		for (const TownPlace &q : m->Towns()) { cities += q.size == TownPlace::Size::City; hamlets += q.size == TownPlace::Size::Hamlet; }
		Check(cities >= 4 && hamlets >= 10 && m->Towns().size() > 60, "cities, hamlets and many towns", double(m->Towns().size()));
		t = Now();
		double sum = 0;
		for (int j = 0; j < 1000; j++) for (int i = 0; i < 1000; i++) sum += m->Height(i * 7.3 - 3600, j * 7.3 - 3600);
		std::printf("%.0f ns for a height (%.0f)\n", Now() - t, sum / 1e6);
	}
}

/** The same numbers on every computer. When a rule for maps changes on purpose, put the new numbers here. */
static void TestSameMaps()
{
	static const uint64_t KNOWN[] = {0xd15ab4a4b3e90b8full, 0xd1278161a77e54b3ull, 0xc9c748be5771c81aull, 0x071eaa80628c560bull};
	for (int k = 0; k < 4; k++) {
		auto m = MapPlan::Make(Some(uint32_t(100 + k), k == 0 ? 16 : 8, Relief(k), Climate(k)), Threads);
		uint64_t h = m->Digest();
		for (int i = 0; i < 20000; i++) { double z = m->Height(i * 0.37 - 3700, i * 0.31 - 3100); Ground g = m->GroundAt(i * 0.37 - 3700, i * 0.31 - 3100, z); h = (h ^ uint64_t(int64_t(z * 1e9)) ^ uint64_t((g.forest + g.farm * 3 + g.snow * 5 + g.desert * 7 + g.marsh * 9) * 1e6f)) * 1099511628211ull; }
		std::printf("map %d: 0x%016llxull\n", k, (unsigned long long)h);
		Check(h == KNOWN[k], "the same map as on other computers", k);
	}
}

int main(int argc, char **argv)
{
	std::string part = argc > 1 ? argv[1] : "quick";
	if (part == "quick") TestQuick();
	if (part == "many1") TestMany(0, 36);
	if (part == "many2") TestMany(36, 72);
	if (part == "large") TestLarge();
	if (part == "same") TestSameMaps();
	std::printf("%d failed\n", failures);
	return failures != 0;
}
