// Riverfold: checks of new maps. map_test PART runs one part: quick, many1, many2, large, woods, ground, first, same.
#include "rv/map.h"
#include "rv/woods.h"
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
	/* A square of heights at once: exactly the same, also across the edge of the map. */
	{
		std::vector<float> square(64 * 64);
		int other = 0;
		const int half = int(a->Half().x);
		for (int k = 0; k < 60; k++) {
			const int x0 = int(Hash(k, 1, 5) % uint32_t(2 * half)) - half - (k % 7 ? 0 : 200), y0 = int(Hash(k, 2, 5) % uint32_t(2 * half)) - half;
			a->Heights(x0, y0, 64, square.data());
			for (int i = 0; i < 64 * 64; i++) other += square[size_t(i)] != float(a->Height(x0 + i % 64, y0 + i / 64));
		}
		Check(other == 0, "a square of heights is the same as one by one", other);
	}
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
		want.x *= EAST; // On paper x goes to the east.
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

/** Names of real places: enough for the fullest map, each once, and at the right spot. */
static void TestNames()
{
	for (int s = int(NameStyle::England); s < int(NameStyle::COUNT); s++) {
		const std::string style = "style " + std::to_string(s);
		std::vector<std::string> used;
		Random random{uint64_t(s)};
		for (int i = 0; i < MapChoices::MOST_TOWNS + 50; i++) used.push_back(TownName(NameStyle(s), i % 3 == 0, i % 4 == 0, i % 5 == 0, i % 40 == 0, random, used));
		Check(std::set<std::string>(used.begin(), used.end()).size() == used.size(), (style + ": each once").c_str());
		size_t longest = 0;
		bool good = true;
		for (const std::string &n : used) { longest = std::max(longest, n.size()); good &= IsText(n) && n.size() > 2 && n.find_first_of("*~=^|0123456789") == std::string::npos; }
		Check(good && longest <= 40, (style + ": good texts, none too long").c_str(), double(longest));
	}
	Random one{7}, two{7};
	Check(TownName(NameStyle::Japan, false, false, false, false, one, {}) == TownName(NameStyle::Japan, false, false, false, false, two, {}), "the same number, the same name");
	int on_sea = 0, inland = 0;
	for (int i = 0; i < 400; i++) {
		auto sea = [](const std::string &n) { return n.ends_with("-sur-Mer") || n.ends_with("-Plage"); };
		on_sea += sea(TownName(NameStyle::France, false, true, false, false, one, {}));
		inland += sea(TownName(NameStyle::France, true, false, true, false, one, {}));
	}
	Check(on_sea > 50 && inland == 0, "a name with the sea in it only stands at the sea", on_sea);
	/* The largest town of a map is a large city there. */
	MapChoices c = Some(3, 8, Relief::Hilly, Climate::Mild);
	c.names = NameStyle::Netherlands; c.cities = 2;
	const auto m = MapPlan::Make(c, Threads);
	std::string why;
	Check(Healthy(*m, why), ("a map with real names " + why).c_str());
	static const std::set<std::string> LARGE{"Amsterdam", "Rotterdam", "Den Haag", "Utrecht", "Eindhoven", "Groningen", "Tilburg", "Breda", "Nijmegen", "Almere", "Haarlem", "Arnhem", "Enschede", "Zaanstad", "Amersfoort", "Apeldoorn", "Zwolle", "Leeuwarden", "Maastricht", "Leiden", "Dordrecht", "Zoetermeer", "Venlo", "Deventer", "Delft", "Alkmaar", "Heerlen", "Hilversum", "Hengelo", "Purmerend", "Lelystad", "Amstelveen", "Roosendaal", "Oss", "Schiedam", "Spijkenisse", "Helmond", "Almelo", "Gouda", "Hoofddorp", "'s-Hertogenbosch", "Vlaardingen", "Zaandam"};
	int large = 0, wrong = 0;
	for (const TownPlace &t : m->Towns()) (t.size == TownPlace::Size::City ? large : wrong) += LARGE.count(t.name) > 0 ? 1 : 0;
	Check(large > 0 && wrong == 0, "the names of large cities are for large towns", wrong);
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

/** Towns in groups, and an exact number of towns and industries. */
static void TestGroups()
{
	/* Metres from each town with work for a railway to the next such town: the middle one of all. */
	auto next = [](const MapPlan &m) {
		std::vector<double> all;
		for (const TownPlace &a : m.Towns()) if (a.people >= 800) { double best = 1e9; for (const TownPlace &b : m.Towns()) if (&a != &b && b.people >= 800) best = std::min(best, (a.p - b.p).Length()); all.push_back(best); }
		std::sort(all.begin(), all.end());
		return all.empty() ? 0.0 : all[all.size() / 2];
	};
	double even = 0, groups = 0;
	size_t fewer = 0;
	for (int k = 0; k < 8; k++) {
		MapChoices c = Some(uint32_t(300 + k), k < 4 ? 16 : 4 << k % 3, Relief(k % 4), Climate(k / 2 % 4));
		c.sea = uint8_t(k * 10);
		auto a = MapPlan::Make(c, Threads);
		c.spread = Spread::Groups;
		auto b = MapPlan::Make(c, Threads);
		CheckHealthy(*b, "a healthy map with towns in groups", k);
		if (k < 4) { even += next(*a) / 4; groups += next(*b) / 4; }
		fewer += a->Towns().size() > b->Towns().size() + 1;
		if (k == 3) Check(MapPlan::Make(c, Serial)->Digest() == b->Digest() && a->Digest() != b->Digest(), "the same groups on one thread");
	}
	Check(groups < even * 0.75, "in groups the next larger town is nearer", groups / even);
	Check(fewer == 0, "and there are as many towns", double(fewer));
	MapChoices c = Some(12, 8, Relief::Hilly, Climate::Mild);
	c.town_number = 21; c.site_number = 40; c.industries = Amount::None;
	auto m = MapPlan::Make(c, Threads);
	CheckHealthy(*m, "a healthy map with exact numbers");
	Check(m->Towns().size() == 21 && m->Sites().size() > 34 && m->Sites().size() <= 40, "as many towns and industries as were asked for", double(m->Sites().size()));
	c.town_number = MapChoices::MOST_TOWNS + 1;
	Check(!c.Problem().empty(), "too many towns are refused");
	c = {}; c.names = NameStyle::Indonesia;
	Check(c.Problem().empty(), "the last kind of names is there");
	c.names = NameStyle::COUNT;
	Check(!c.Problem().empty(), "and none after it");
	c = {}; c.spread = Spread(9);
	Check(!c.Problem().empty(), "nor another way to spread towns");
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
		std::printf("%d cities, %d hamlets, %zu towns\n", cities, hamlets, m->Towns().size());
		Check(cities >= 4 && hamlets >= 10 && m->Towns().size() >= 60, "cities, hamlets and many towns", double(m->Towns().size()));
		t = Now();
		double sum = 0;
		for (int j = 0; j < 1000; j++) for (int i = 0; i < 1000; i++) sum += m->Height(i * 7.3 - 3600, j * 7.3 - 3600);
		std::printf("%.0f ns for a height (%.0f)\n", Now() - t, sum / 1e6);
	}
}

/** Trees over many years. */
static void TestWoods()
{
	std::shared_ptr<const MapPlan> map = MapPlan::Make(Some(9, 8, Relief::Hilly, Climate::Mild), Threads);
	Woods w(map);
	auto any = [](Vec2) { return true; };
	Vec2 wood{}, meadow{};
	double most = 0;
	for (double y = -3000; y < 3000; y += 130) for (double x = -3000; x < 3000; x += 130) {
		double forest = 0, other = 0;
		for (int k = 0; k < 25; k++) { double a = x + (k % 5 - 2) * 60, b = y + (k / 5 - 2) * 60; Ground g = map->GroundAt(a, b, map->Height(a, b)); forest += g.forest; other += g.farm + g.sand + g.town + g.rock + g.marsh + (map->Water(a, b) != MapPlan::NO_WATER); }
		if (forest > most) { most = forest; wood = {x, y}; }
		if (forest < 0.05 && other < 0.05 && w.Count({x, y}, 100) < 15) meadow = {x, y}; // Some have a small wood.
	}
	int before = w.Count(wood, 100), open = w.Count(meadow, 100), stable = 0;
	Check(before > 200 && open < 15, "a wood has trees and a meadow few", before);
	for (int year = 0; year < 100; year += 20) { w.month = year * 12; stable = std::max(stable, std::abs(w.Count(wood, 100) - before)); }
	Check(stable < before * 0.12, "a wood stays about the same for a hundred years", stable);
	w.month = 0;

	double t = Now();
	size_t trees = w.In(wood - Vec2{256, 256}, wood + Vec2{256, 256}).size(), parts = 0;
	std::printf("%zu trees of 512 m in %.1f ms\n", trees, Now() - t);
	for (int k = 0; k < 16; k++) { Vec2 low = wood + Vec2{(k % 4) * 128 - 256.0, (k / 4) * 128 - 256.0}; parts += w.In(low, low + Vec2{128, 128}).size(); }
	Check(parts == trees, "squares fit together", double(parts));

	/* Felled with some left: it comes back. A road stays free. */
	Woods copy = w;
	int felled = w.Fell(wood, 60);
	Check(felled > 60 && w.Count(wood, 60) == 0 && copy.Count(wood, 60) == felled, "felling takes the trees, and a copy keeps them", felled);
	auto road = [&](Vec2 p) { return std::abs(p.x - wood.x) < 8; };
	w.Clear(wood - Vec2{150, 150}, wood + Vec2{150, 150}, road);
	int planted = w.Plant(meadow, 50, TreeKind::Mix, 90, any), young = w.Count(meadow, 50, true);
	Check(planted > 60 && young < 5, "planting makes a young wood", planted);
	t = Now();
	int after10 = 0;
	Woods still = w;
	still.spreads = false;
	auto free = [&](Vec2 p) { return !road(p); };
	for (int m = 0; m < 60 * 12; m++) { if (m == 120) after10 = w.Count(wood, 60); w.NextMonth(free); still.NextMonth(free); }
	std::printf("60 years twice in %.0f ms, %zu patches\n", Now() - t, w.Patches());
	int back = w.Count(wood, 60);
	Check(after10 < felled * 0.6 && back > felled * 0.5, "a felled wood comes back slowly: share after 10 years", double(after10) / felled);
	bool clear = true;
	for (const Tree &q : w.In(wood - Vec2{150, 150}, wood + Vec2{150, 150})) clear &= !road(q.p);
	Check(clear, "no tree grows on a road");
	Check(still.Count(wood, 55) < 3, "without spreading it stays bare", still.Count(wood, 55));
	int wide = w.Count(meadow, 120) - w.Count(meadow, 50);
	Check(wide > 3 && wide < 200, "a planted wood sows a little around it", wide);
	/* A save. A number outside the map, which only a damaged file has, is left out. */
	Saver save;
	save(std::as_const(w));
	Loader load(save.bytes);
	Woods again(map);
	load(again);
	Check(load.Good() && load.AtEnd() && again.Digest() == w.Digest() && again.Patches() == w.Patches(), "the woods come back from a save");
	for (int id : {-1, Woods::MANY, Woods::MANY - 1}) {
		Saver odd;
		const int32_t month = 1; const bool spreads = true; const uint32_t count = 1;
		odd(month, spreads, count, id);
		odd.bytes.resize(odd.bytes.size() + Woods::SIDE * Woods::SIDE); // No trees in it.
		Loader read(odd.bytes);
		read(again);
		Check(read.Good() && read.AtEnd() && again.Patches() == size_t(id == Woods::MANY - 1), "only a patch on the map is kept", id);
	}
	std::printf("woods: 0x%016llxull\n", (unsigned long long)w.Digest());
	Check(w.Digest() == 0xc3fc68e591f13dc3ull, "the same woods as on other computers");
}

static void TestGround()
{
	auto north = MapPlan::Make(Some(4, 8, Relief::Mountains, Climate::North), Threads);
	double summer = 0, winter = 0, year = 0;
	int n = 0;
	for (double y = -3900; y < 3900; y += 71) for (double x = -3900; x < 3900; x += 71) {
		double z = north->Height(x, y);
		if (z < 0.5) continue;
		n++; summer += north->SnowAt(x, y, z, -1); winter += north->SnowAt(x, y, z, 1); year += north->SnowAt(x, y, z, 0);
	}
	Check(std::abs(year / n - 0.35) < 0.08, "snow lies on the share of the land that the player chose", year / n);
	Check(summer < year * 0.95 && winter > year * 1.05, "the snow line moves with the seasons", (winter - summer) / n);
	int agree = 0, places = 0;
	double deep = 0;
	for (int k = 0; k < 4000; k++) {
		const double x = (k % 80 - 40) * 90.0, y = (k / 80 - 25) * 130.0, z = north->Height(x, y);
		if (z < 1) continue;
		places++;
		agree += north->InSnow({x, y}) == (north->SnowAt(x, y, z, 0) > 0.5);
		deep += north->SnowAt(x, y, z, 1, 1);
	}
	Check(agree > places * 96 / 100, "the rules and the picture agree where snow lies", double(agree) / places);
	Check(deep > places * 0.98, "in the depth of the winter low land is white too", deep / places);
	auto south = MapPlan::Make(Some(4, 8, Relief::Hilly, Climate::South), Threads);
	double desert = 0;
	n = 0;
	for (double y = -3900; y < 3900; y += 71) for (double x = -3900; x < 3900; x += 71) if (double z = south->Height(x, y); z > 0.5) { n++; desert += south->GroundAt(x, y, z).desert; }
	Check(std::abs(desert / n - 0.35) < 0.08, "the desert has its share", desert / n);
	Ground grass{}, rock{};
	rock.rock = 1;
	Check(GroundCost(grass) == 1 && GroundCost(rock) > 1.5, "rock costs more to build on");
	Scars s;
	s.Mark({0, 0}, {100, 100}, 5, [](Vec2 p) { return p.x < 50; });
	Check(s.At(25, 50, 5) == 1 && s.At(80, 50, 5) == 0 && s.At(25, 50, 10) < 0.9 && s.At(25, 50, 15) == 0, "a building site is bare, and grass comes back");
	s.NextMonth(15);
	Check(s.Cells() == 0, "and is forgotten");
}

/** Beyond the edge of the map the picture goes on with land like that in it. */
static void TestEdge()
{
	{
		auto map = MapPlan::Make(Some(9, 4, Relief::Mountains, Climate::Mild), Threads);
		Random r;
		r.state = 5;
		int other = 0;
		for (int k = 0; k < 60000; k++) {
			const int x = int(r.Below(6600)) - 3300, y = int(r.Below(6600)) - 3300; // Also beyond the grid.
			double z[4];
			map->Corners(x, y, z);
			for (int c = 0; c < 4; c++) other += z[c] != map->Height(x + (c & 1), y + (c >> 1));
		}
		Check(other == 0, "four corners at once are exactly the same", other);
	}
	for (int size : {2, 8}) {
		auto map = MapPlan::Make(Some(4, size, Relief::Hilly, Climate::Mild), Threads);
		const double half = size * 500.0;
		auto high = [&](double x, double y) { return map->Outland(x, y); };
		bool same = true;
		double steep = 0, jump = 0;
		int moves = 0, dry = 0;
		for (int k = 0; k < 40; k++) {
			const double along = (k - 19.5) * half / 20;
			double before = 0;
			for (double out = 0; out < 16000; out += 8) {
				const Vec2 p = k % 4 == 0 ? Vec2{out, along} : k % 4 == 1 ? Vec2{-out, along} : k % 4 == 2 ? Vec2{along, out} : Vec2{along, -out};
				if (out <= half) same &= map->Outland(p.x, p.y) == map->Height(p.x, p.y);
				const double z = high(p.x, p.y), step = std::abs(z - before);
				if (out > 0) { if (out <= half + 1000) steep = std::max(steep, step); else { jump = std::max(jump, step); if (std::max(z, before) > 0) { dry++; moves += step > 0.001; } } }
				before = z;
			}
		}
		Check(same, "in the map nothing changes", size);
		Check(jump < steep * 2.5, "without a cliff", jump);
		Check(moves > dry * 8 / 10, "and without stripes", double(moves) / std::max(1, dry));
		/* The ground has no seam and is no mirror image. And all land ends in a coast. */
		double seam = 0;
		int same_wood = 0, wood = 0, dry_far = 0;
		for (int k = 0; k < 4000; k++) {
			const double x = (Hash01(k, 1, 9) * 2 - 1) * (half + MapPlan::ONLY_SEA), y = (Hash01(k, 2, 9) * 2 - 1) * (half + MapPlan::ONLY_SEA), edge = half + MapPlan::EDGE;
			const double along = (Hash01(k, 3, 9) * 2 - 1) * edge, out = 700 + 1200 * Hash01(k, 4, 9);
			auto ground = [&](double a) { return map->GroundAt(a, along, high(a, along)); };
			const Ground in = ground(edge - 0.5), beyond = ground(edge + 0.5), far_in = ground(edge - out), far_out = ground(edge + out);
			seam = std::max({seam, std::abs(double(in.forest - beyond.forest)), std::abs(double(in.farm - beyond.farm)), std::abs(double(in.marsh - beyond.marsh))});
			if (far_out.forest > 0.5) { wood++; same_wood += far_in.forest > 0.5; }
			const Vec2 far = k % 4 == 0 ? Vec2{half + MapPlan::ONLY_SEA, y} : k % 4 == 1 ? Vec2{-half - MapPlan::ONLY_SEA, y} : k % 4 == 2 ? Vec2{x, half + MapPlan::ONLY_SEA} : Vec2{x, -half - MapPlan::ONLY_SEA};
			dry_far += map->Outland(far.x, far.y) > -5;
		}
		Check(seam < 0.25, "the ground has no seam at the edge", seam);
		Check(same_wood < wood * 8 / 10, "and beyond it is no mirror image", double(same_wood) / std::max(1, wood));
		Check(!dry_far, "and far out there is only sea", dry_far);
	}
}

static void TestFirst()
{
	FirstMap f = TheRiverBend();
	auto m = MapPlan::Make(f.choices, Threads);
	CheckHealthy(*m, "The River Bend is healthy");
	Check(m->Towns()[0].name == "Alderbend" && m->Sites().size() > 3 && m->Sites()[0].use == Use::Farm && m->Sites()[1].use == Use::Works && m->Sites()[2].use == Use::Waterside, "town, farm, mill and port stand where they must");
	Check(m->Suits(Use::Waterside, f.port) > 0.3, "the port lies at deep water", m->Suits(Use::Waterside, f.port));
	Check(m->RiverDistance(f.mill.x, f.mill.y) < 200, "the mill stands at the river", m->RiverDistance(f.mill.x, f.mill.y));
	double far = (f.farm - f.mill).Length(), high = 0, low = 1e9;
	for (int i = 0; i <= 100; i++) { Vec2 p = f.farm + (f.mill - f.farm) * (i / 100.0); double z = m->Height(p.x, p.y); high = std::max(high, z); low = std::min(low, z); }
	Check(far > 1200 && far < 2200 && high - low < 20, "the first line is short and nearly level", high - low);
	Check((f.port - f.mill).Length() > 20000, "the port is far away", (f.port - f.mill).Length());
}

/** The same numbers on every computer. When a rule for maps changes on purpose, put the new numbers here. */
static void TestSameMaps()
{
	static const uint64_t KNOWN[] = {0x36c99041686c08d8ull, 0x97cf9c987c4af34eull, 0xfb91ef2ab7f747ceull, 0xb49d1d10c8dd7695ull};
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
	if (part == "groups") TestGroups();
	if (part == "names") TestNames();
	if (part == "large") TestLarge();
	if (part == "ground") TestGround();
	if (part == "edge") TestEdge();
	if (part == "first") TestFirst();
	if (part == "woods") TestWoods();
	if (part == "same") TestSameMaps();
	std::printf("%d failed\n", failures);
	return failures != 0;
}
