// Riverfold: checks of scenarios, the sandbox and disasters. story_test PART runs one part.
#include "common.h"
#include "rv/save.h"
#include "rv/tales.h"

static NewGame SmallGame(uint32_t seed, int size = 8)
{
	MapChoices c;
	c.seed = seed; c.width = c.depth = size;
	NewGame g;
	g.map = MapPlan::Make(c, Threads);
	g.settings[Setting::Creative] = 1;
	return g;
}
static Result Tell(World &w, StoryCommand c, uint8_t company = 1) { return w.Do({company, std::move(c), company}, Threads); }
static void Run(World &w, int steps) { const Parallel p = Threads; for (int i = 0; i < steps; i++) { w.Step(&p); w.changed.clear(); } }
static bool Copies(World &w, int steps, std::string &why)
{
	auto copy = Unpack(Pack(*w.Freeze(), {}, 1, Threads), Threads, why, {}, w.Map());
	if (!copy || copy->Digest() != w.Digest()) return false;
	Run(w, steps); Run(*copy, steps);
	return copy->Digest() == w.Digest();
}
static bool Shows(const World &w, uint8_t company, uint32_t page) { auto c = w.Tale().careers.find(company); return c != w.Tale().careers.end() && !c->second.open.empty() && c->second.open.front() == page; }

static void TestStory()
{
	World w(SmallGame(11), Threads);
	std::string why;
	const uint32_t town = w.Cities()->list.begin()->first, other = std::next(w.Cities()->list.begin())->first;
	const int tracks = int(w.Net()->edges.size());
	Check(tracks > 10 && w.Money()->Today().year == 1925, "a world to make a scenario in", tracks);
	Vec2 p = w.Cities()->list.begin()->second.Centre();
	Result r;
	for (int k = 0; k < 160 && !r.ok; k++) { const Vec2 at = p + Vec2{Cos(k * 2.4), Sin(k * 2.4)} * (500 + k * 10.0); r = w.Do(Line(Kind::Track, at, at + Vec2{200, 0}), Threads); }
	Check(r.ok, "a track " + r.message);

	/* Goals and pages. */
	Check(Tell(w, SetStory{"The Long Winter", "A Maker", {"Two towns without a railway."}, {{100, "Director"}, {0, "Beginner"}}}).ok, "a title");
	Check(!Tell(w, SetStory{"Bad \x01 title", "", {}, {}}).ok, "no signs that cannot be seen");
	Goal cash; cash.kind = GoalKind::Cash; cash.amount = 50000000; cash.points = 60; cash.reward = 1000000;
	const uint32_t g1 = Tell(w, PutGoal{cash}).id;
	Goal connect; connect.kind = GoalKind::Connect; connect.amount = 20; connect.from = {Party::Type::Town, town}; connect.to = {Party::Type::Town, other}; connect.cargo = Cargo::People; connect.until = DayOf(1952, 1, 1); connect.points = 40;
	const uint32_t g2 = Tell(w, PutGoal{connect}).id;
	Goal late; late.kind = GoalKind::Rating; late.amount = 1000; late.must = false; late.waits = true; late.until = DayOf(1950, 2, 1);
	const uint32_t g3 = Tell(w, PutGoal{late}).id;
	Goal coal; coal.amount = 100; coal.again = true; coal.must = false; coal.points = 5; coal.cargo = Cargo::Coal;
	const uint32_t g4 = Tell(w, PutGoal{coal}).id;
	Check(g1 && g2 && g3 && g4, "four goals");
	Goal wrong = connect; wrong.to = wrong.from;
	Check(!Tell(w, PutGoal{wrong}).ok, "not from a town to itself");
	wrong = connect; wrong.to.id = 9999;
	Check(!Tell(w, PutGoal{wrong}).ok, "not to a town that does not exist");
	for (uint32_t g : {g1, g2, g3, g4}) std::printf("      %s\n", w.Tale().TextOf(w.Tale().goals.at(g), *w.Money(), w.Here().towns).c_str());
	StoryPage second; second.title = "A choice"; second.text = {"The mayor waits."}; second.when = StoryPage::When::Called; second.buttons = {{"Take the money", 0, 0, 5000000}, {"Take the challenge", 0, g3, 0}};
	const uint32_t p2 = Tell(w, PutPage{second}).id;
	StoryPage start; start.title = "Snow"; start.text = {"It has snowed for a week.", "Nobody can leave."}; start.look = true; start.buttons = {{"Go on", p2, 0, 0}};
	const uint32_t p1 = Tell(w, PutPage{start}).id;
	StoryPage won; won.title = "Spring"; won.when = StoryPage::When::Won;
	const uint32_t p3 = Tell(w, PutPage{won}).id;
	Check(p1 && p2 && p3, "three pages");
	StoryPage bad = start; bad.id = 0; bad.picture = {1, 2, 3, 4, 5, 6, 7, 8, 9};
	Check(!Tell(w, PutPage{bad}).ok, "a picture must be a PNG");
	Check(!Tell(w, PutPage{second, true}).ok, "no page goes without its number");
	second.id = p2;
	Check(!Tell(w, PutPage{second, true}).ok, "nor one that a button leads to");
	Check(!Tell(w, PutGoal{w.Tale().goals.at(g3), true}).ok, "nor a goal that a button brings");
	Run(w, 200);
	Check(w.Tale().careers.empty(), "nothing counts while it is made");

	/* The start. */
	BeginStory begin; begin.year = 1950; begin.rules = {{Setting::Creative, 0}, {Setting::StartLoan, 7000}};
	BeginStory never = begin; never.year = 1960;
	Check(!Tell(w, never).ok, "not after the end of a goal: " + Tell(w, never).message);
	never = begin; never.rules.push_back({Setting::Climate, 1});
	Check(!Tell(w, never).ok, "the climate stays");
	r = Tell(w, begin);
	Check(r.ok, "it starts: " + r.message);
	const Company &me = w.Money()->companies.at(1);
	int left = 0;
	for (const EdgePtr &e : w.Net()->edges) left += e && e->kind == Kind::Track;
	Check(left == 0 && w.Money()->companies.size() == 1 && me.cash == 700000000 && me.loan == 700000000 && me.years.size() == 1 && me.years.back().year == 1950, "with a clean company and new books", double(me.cash) / 100);
	Check(w.Money()->Today().year == 1950 && w.Money()->Today().day_of_year == 0 && w.Money()->news.empty() && !w.Money()->settings[Setting::Creative], "in another year");
	Check(!w.Do({1, Undo{}}, Threads).ok, "and nothing to undo");
	Check(Shows(w, 1, p1), "the first page is there");
	Check(Copies(w, 300, why), "saved as a scenario, it is the same " + why);

	/* Playing. */
	Check(!Tell(w, PressButton{p2, 0}).ok, "only a page that is open");
	Check(Tell(w, PressButton{p1, 0}).ok && Shows(w, 1, p2), "a button opens the next page");
	Check(!Tell(w, PressButton{p2, 7}).ok, "only a button that exists");
	Check(!w.Tale().Of(1, g3), "one goal waits");
	Check(Tell(w, PressButton{p2, 1}).ok && w.Tale().Of(1, g3) && w.Tale().careers.at(1).open.empty(), "until its button is pressed");
	Check(ForHost({1, StoryCommand{Sandbox{}}}) && ForHost({1, StoryCommand{begin}}) && !ForHost({1, StoryCommand{PressButton{}}}), "only the host changes a scenario");
	Check(w.Do({2, EconomyCommand{StartCompany{}}, 2}, Threads).ok, "a second company");
	Run(w, 100);
	Check(Shows(w, 2, p1), "begins with the first page too");
	Run(w, 3 * World::MONTH);
	Check(w.Tale().Of(1, g3)->state == Progress::State::Failed, "too late for one goal");
	Check(w.Tale().careers.at(1).end == Career::End::Playing, "that was not needed");
	Story copy = w.Tale();
	copy.Count({1, Cargo::Coal, {Party::Type::Industry, 1}, {Party::Type::Industry, 2}, 250});
	Check(copy.PointsOf(1) == 10, "points for each hundred tonnes", double(copy.PointsOf(1)));
	copy.Count({1, Cargo::People, connect.from, connect.to, 30});
	copy.Count({1, Cargo::Mail, connect.to, connect.from, 30});
	Check(copy.Of(1, g2)->have == 30 && copy.Of(1, g2)->back == 0, "only the cargo that was asked for");
	Check(Tell(w, Sandbox{Sandbox::What::Money, 0, 60000000}).ok && w.Tale().used, "money out of the sandbox, which is remembered");
	Run(w, 100);
	Check(w.Tale().Of(1, g1)->state == Progress::State::Done && w.Tale().PointsOf(1) == 60, "a goal is reached", double(w.Tale().PointsOf(1)));
	auto table = w.Tale().Table(*w.Money());
	Check(table.size() == 2 && table[0].company == 1 && table[0].rank == "Beginner" && table[0].done == 1, "the table of scores");
	Run(w, 28 * World::MONTH);
	Check(w.Tale().careers.at(1).end == Career::End::Lost && w.Tale().careers.at(2).end == Career::End::Lost, "too late for the railway: lost");
	bool told = false;
	for (const News &n : w.Money()->news) told |= n.kind == NewsKind::StoryLost && n.company == 1;
	Check(told, "and in the news");
	Check(Copies(w, 200, why), "a copy goes on the same " + why);

	/* A running game as a scenario, with everything in it. */
	begin.clean = false; begin.year = 1930;
	const size_t companies = w.Money()->companies.size();
	r = Tell(w, begin);
	Check(r.ok && w.Money()->companies.size() == companies && w.Money()->Today().year == 1930 && w.Tale().careers.size() == companies && !w.Tale().used, "with its companies " + r.message);
	Run(w, 13 * World::MONTH);
	Check(w.Money()->companies.at(1).years.back().year == 1931 && w.Money()->companies.at(1).years.size() == 2, "its books go on in the right year", w.Money()->companies.at(1).years.back().year);
}

static void TestSandbox()
{
	World w(SmallGame(12), Threads);
	std::string why;
	w.Do({2, EconomyCommand{StartCompany{}}, 2}, Threads);
	const Vec2 p = w.Cities()->list.begin()->second.Centre();
	Result r;
	Vec2 at;
	for (int k = 0; k < 60 && !r.ok; k++) { at = p + Vec2{700 + k * 40.0, 300}; r = w.Do(Line(Kind::Track, at, at + Vec2{200, 0}), Threads); }
	Check(r.ok, "a track of company 1 " + r.message);
	const Remove away{Mm(at.x + 100), Mm(at.y)};
	Check(!w.Do({2, away, 2}, Threads).ok, "another company cannot remove it");
	Check(Tell(w, Sandbox{Sandbox::What::RemoveAll, 0, 1}).ok && w.Do({2, away, 2}, Threads).ok, "in the sandbox it can");
	Check(Tell(w, Sandbox{Sandbox::What::Year, 0, 1999}).ok && w.Money()->Today().year == 1999, "another year");
	uint32_t mine = 0, works = 0;
	for (auto &[id, i] : w.Money()->industries) (SpecOf(i.kind).type == WorksClass::Producer ? mine : works) = id;
	Check(Tell(w, Sandbox{Sandbox::What::Production, mine, 3000}).ok && w.Money()->industries.at(mine).level == 3000, "production by hand");
	Check(!Tell(w, Sandbox{Sandbox::What::Production, works, 3000}).ok && !Tell(w, Sandbox{Sandbox::What::Money, 0, 0}).ok && !Tell(w, Sandbox{Sandbox::What::Disaster, 0, 99}).ok, "nothing senseless");
	Check(Tell(w, Sandbox{Sandbox::What::NoCrashes, 0, 1}).ok && w.Tale().no_crashes, "no crashes");
	Run(w, 2000);
	Check(Copies(w, 500, why), "a copy goes on the same " + why);
}

static void TestDisasters()
{
	const char *names[] = {"airship", "visitors", "raid", "cave-in", "submarine"};
	int seen[int(DisasterKind::COUNT)] = {};
	std::string why;
	for (uint32_t seed = 21; seed < 25; seed++) {
		World w(SmallGame(seed, 8), Threads);
		/* A track for the visitors. */
		const Vec2 p = w.Cities()->list.begin()->second.Centre();
		uint32_t track = 0;
		for (int k = 0; k < 90 && !track; k++) { const Vec2 at = p + Vec2{700.0 + k % 30 * 60, k / 30 * 400.0 - 400}; if (w.Do(Line(Kind::Track, at, at + Vec2{260, 0}), Threads).ok) track = w.Net()->Nearest(at + Vec2{130, 0}, 5, Kind::Track).edge; }
		for (int k = 0; k < int(DisasterKind::COUNT); k++) {
			const size_t news = w.Money()->news.size();
			const Result r = Tell(w, Sandbox{Sandbox::What::Disaster, 0, k});
			if (!r.ok) continue;
			seen[k]++;
			const uint64_t land = w.land.Digest();
			bool told = false, closed = false, calm = true;
			Vec3 last = w.Trouble().now.begin()->second.Where(int64_t(w.tick));
			const uint32_t target = w.Trouble().now.begin()->second.target;
			double leap = 0;
			int steps = 0;
			for (; steps < 8000 && !w.Trouble().now.empty(); steps++) {
				Run(w, 1);
				closed |= !w.Rail()->Plan()->shuts.empty();
				if (w.Trouble().now.empty()) break;
				const Vec3 now = w.Trouble().now.begin()->second.Where(int64_t(w.tick));
				leap = std::max(leap, std::max((now.XY() - last.XY()).Length(), std::abs(now.z - last.z)));
				last = now;
				if (steps == 150) calm &= Copies(w, 0, why);
			}
			for (size_t i = news; i < w.Money()->news.size(); i++) if (const News &n = w.Money()->news[i]; n.kind == NewsKind::Disaster) { told = true; if (seen[k] == 1) std::printf("      %s: %s\n", names[k], n.text.c_str()); }
			Check(w.Trouble().now.empty() && told && calm, std::string(names[k]) + " comes, is in the news, and goes " + why, steps);
			if (k != int(DisasterKind::CaveIn)) Check(leap < 40, "  without a leap", leap);
			if (k == int(DisasterKind::Visitors)) Check(closed && w.Rail()->Plan()->shuts.empty(), "  the track was closed, and is open again");
			if (k == int(DisasterKind::Raid)) { const Industry &i = w.Money()->industries.at(target); Check(i.state == WorkState::Building, "  the factory is being built again"); Run(w, 95 * 50); Check(w.Money()->industries.contains(target) && w.Money()->industries.at(target).state != WorkState::Building, "  and works after three months"); }
			if (k == int(DisasterKind::CaveIn)) Check(w.Money()->industries.at(target).level < 1000 && w.land.Digest() != land, "  the ground has sunk, and there is less to find", w.Money()->industries.at(target).level);
		}
		Check(Copies(w, 500, why), "a copy goes on the same " + why);
	}
	for (int k = 0; k < int(DisasterKind::COUNT); k++) Check(seen[k] > 0, std::string("there was a place for: ") + names[k], seen[k]);

	/* By themselves: seldom, and only with the setting. */
	int with = 0, without = 0;
	for (int on = 0; on < 2; on++) {
		NewGame g = SmallGame(31, 4);
		g.settings[Setting::Disasters] = on; g.settings[Setting::FirstYear] = 1950;
		World w(g, Threads);
		uint32_t before = w.Trouble().next;
		Run(w, 100 * World::MONTH);
		(on ? with : without) = int(w.Trouble().next - before);
	}
	Check(without == 0 && with > 0 && with < 7, "in eight years a few, and none without the setting", with);
}

static void TestSame()
{
	static constexpr uint64_t EXPECTED = 0x852e727c437a4ad5;
	NewGame g = SmallGame(21, 8);
	World w(g, Threads);
	Hasher h;
	for (int k = 0; k < int(DisasterKind::COUNT); k++) { h.Add(Tell(w, Sandbox{Sandbox::What::Disaster, 0, k}).ok); Run(w, 700); }
	Goal cash; cash.kind = GoalKind::Cash; cash.amount = 100;
	Tell(w, PutGoal{cash});
	Tell(w, BeginStory{1940, true, {}});
	Run(w, 1000);
	h.Add(w.Digest());
	std::printf("  0x%016llx\n", (unsigned long long)h.hash);
	Check(h.hash == EXPECTED, "the same as on other computers");
}

/** The scenarios that come with the game. That each can be won was played with the clicks of a player: Docs/scenarios.md. */
static void TestTales()
{
	static constexpr uint64_t EXPECTED = 0xd4d4af0c85a10265;
	Hasher h;
	for (const Scenario &s : Scenarios()) {
		const std::string name = std::string(s.key) + ": ";
		World w(GameOf(s, Threads), Threads);
		bool ok = true;
		for (const Command &c : StoryOf(s, w)) if (const Result r = w.Do(c, Threads); !r.ok) { ok = false; std::printf("  %s\n", r.message.c_str()); }
		int must = 0;
		for (const auto &[id, g] : w.Tale().goals) must += g.must;
		Check(ok && must > 0 && w.Tale().begun && w.Money()->Today().year == s.year, name + "it begins, with goals", must);
		Check(w.Map()->MissedTowns().empty() && w.Tale().careers.at(1).open.size() == 1 && w.Tale().pages.size() >= 3 && !w.Tale().used, name + "the first page is open");
		Run(w, 200);
		Check(w.Tale().careers.at(1).end == Career::End::Playing, name + "nobody has won or lost yet");
		h.Add(w.Digest());
	}
	std::printf("  0x%016llx\n", (unsigned long long)h.hash);
	Check(h.hash == EXPECTED, "the same as on other computers");
}

int main(int count, char **args)
{
	struct Part { const char *name; void (*run)(); } parts[] = {{"story", TestStory}, {"sandbox", TestSandbox}, {"disasters", TestDisasters}, {"same", TestSame}, {"tales_same", TestTales}};
	for (const Part &p : parts) if (count < 2 || !std::strcmp(args[1], p.name)) p.run();
	std::printf("%d failed\n", failures);
	return failures != 0;
}
