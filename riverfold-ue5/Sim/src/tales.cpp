// Riverfold: the scenarios that come with the game. Each asks for something else: a first line, a cold winter, ships, a railway through the mountains, a town in the desert.
#include "rv/tales.h"
#include <algorithm>
#include <cstring>

namespace rv {

const std::vector<Scenario> &Scenarios()
{
	static const std::vector<Scenario> all = {
		{"River", "The River Bend", "A farm, a mill and one small town beside a wide river. A good place to learn the trade.", "Feed the mill, and bring people to Alderbend.", 1930, Climate::Mild, 1},
		{"Islands", "Three islands", "Three islands with a town each, and no bridge is long enough. Whoever has a ship has friends everywhere.", "Connect the three islands by ship.", 1930, Climate::Mild, 1},
		{"Winter", "The long winter", "The stoves of the largest town go out one by one, and the coal lies in the hills.", "Bring coal before the second winter is over.", 1925, Climate::North, 2},
		{"Pass", "Over the pass", "The ore lies west of the mountains and the steelworks stands east of them. Everybody says that a railway cannot cross.", "Bring iron ore through the mountains.", 1935, Climate::Mild, 3},
		{"Desert", "Roses in the desert", "A town in the desert dreams of gardens. Without water and food nobody stays.", "Make the town in the desert grow.", 1950, Climate::South, 3},
	};
	return all;
}

static bool Is(const Scenario &s, const char *key) { return std::strcmp(s.key, key) == 0; }

/* ---------------------------------------------------------------- The land */

/** Land that no map maker would find by chance, from a height in metres at each place. Below 0 is water. */
static void Draw(MapChoices &c, int32_t highest, const SafeFunction<double(Vec2)> &height)
{
	constexpr int SIDE = 257;
	constexpr double DEEP = 40; // Metres of the darkest grey: nothing is deeper.
	auto p = std::make_shared<HeightPicture>();
	p->width = p->height = SIDE;
	p->highest = int32_t(highest);
	p->sea_level = uint16_t(65535 * DEEP / (DEEP + highest));
	for (int j = 0; j < SIDE; j++) for (int i = 0; i < SIDE; i++) {
		/* The first row is the north, and the first point the west, where x is large. */
		const double z = height({(0.5 - i / (SIDE - 1.0)) * 1000 * c.width, (0.5 - j / (SIDE - 1.0)) * 1000 * c.depth});
		p->grey.push_back(uint16_t(std::clamp(z < 0 ? p->sea_level * (1 + z / DEEP) - 1 : p->sea_level + z / highest * (65535 - p->sea_level), 0.0, 65535.0)));
	}
	c.picture = std::move(p);
}

static constexpr Vec2 ORE = {2000, 900}, STEEL = {-2700, -500}; // In Pass: west and east of the mountains.
static constexpr Vec2 ISLANDS[] = {{1700, 1500}, {-1900, 1300}, {-100, -2000}};

NewGame GameOf(const Scenario &s, const Parallel &parallel)
{
	if (Is(s, "River")) return TheFirstGame(parallel);
	MapChoices c;
	c.climate = s.climate;
	c.first_year = s.year;
	if (Is(s, "Islands")) {
		c.seed = 3;
		c.cities = 0;
		c.town_wishes = {{"", 560, 720, 3000}, {"", -640, 880, 2400}, {"", 160, -800, 2000}};
		Draw(c, 120, [](Vec2 p) {
			double best = -1;
			for (Vec2 island : ISLANDS) best = std::max(best, 1 - (p - island).Length() / 1550);
			best += 0.35 * Noise(p.x / 900, p.y / 900, 5) + 0.12 * Noise(p.x / 260, p.y / 260, 6);
			return best < 0 ? best * 90 : 3 + 130 * best * best;
		});
	} else if (Is(s, "Winter")) {
		c.seed = 2;
		c.snow = 60;
		c.sea = 15;
	} else if (Is(s, "Pass")) {
		c.seed = 4;
		c.industries = Amount::Few;
		c.town_wishes = {{"", 2500, -300, 1600}, {"", -2500, 400, 2400}};
		c.site_wishes = {{Use::Mine, ORE, 120}, {Use::Works, STEEL, 120}};
		Draw(c, 520, [](Vec2 p) {
			/* A wall from north to south, with one saddle. */
			const double across = std::abs(p.x + 350 * Noise(p.y / 1500, 3, 8)), saddle = Exp(-(p.y - 700) * (p.y - 700) / 400000);
			const double wall = (1 - SmoothStep(200, 2300, across)) * (430 - 390 * saddle);
			/* The land on both sides falls to the edge, so that rivers find their way. */
			return 12 + 30 * (1 - across / 4300) + wall + (5 + wall * 0.28) * (Noise(p.x / 800, p.y / 800, 9) + 0.4 * Noise(p.x / 240, p.y / 240, 10));
		});
	} else {
		c.seed = 4;
		c.sea = 10;
		c.desert = 60;
	}
	NewGame game;
	game.map = MapPlan::Make(c, parallel);
	game.settings[Setting::FirstYear] = s.year;
	if (Is(s, "Pass")) game.first = {{Works::IronMine, ORE}, {Works::Steelworks, STEEL}};
	return game;
}

/* ---------------------------------------------------------------- The story */

namespace {
/** Puts a story together. Goals and pages share one row of numbers, which begins at 1 in a new world. */
struct Writer {
	const Scenario &scenario;
	const World &world;
	std::vector<Command> out;
	uint32_t last = 0;

	Writer(const Scenario &s, const World &w) : scenario(s), world(w)
	{
		this->Add(SetStory{s.title, "Riverfold", {s.about, s.goal}, {{0, "Newcomer"}, {100, "Carrier"}, {200, "Director"}, {300, "Legend"}}});
	}
	template <class T> void Add(T what) { this->out.push_back({0, StoryCommand{std::move(what)}, 1}); }
	/** @param years Time for it. 0: as long as it takes. */
	uint32_t Ask(GoalKind kind, int64_t amount, Cargo cargo, Party from, Party to, int years, int64_t reward, bool must = true)
	{
		Goal g;
		g.kind = kind; g.amount = amount; g.cargo = cargo; g.from = from; g.to = to; g.must = must; g.points = 100; g.reward = reward * 100;
		if (years) g.until = DayOf(this->scenario.year + years, 1, 1);
		this->Add(PutGoal{g});
		return ++this->last;
	}
	void Page(StoryPage::When when, uint32_t goal, const char *title, std::vector<std::string> text, Vec2 look)
	{
		StoryPage p;
		p.when = when; p.goal = goal; p.title = title; p.text = std::move(text);
		p.look = true; p.x = int32_t(look.x * 1000); p.y = int32_t(look.y * 1000);
		this->Add(PutPage{p});
		this->last++;
	}
	static Party Town(const TownData &t) { return {Party::Type::Town, t.id}; }
	/** The nearest works of a kind. Null: there is none. */
	const WorksSite *Nearest(Works kind, Vec2 to) const
	{
		const WorksSite *best = nullptr;
		for (const SitePtr &s : *this->world.Money()->Sites()) {
			const auto i = this->world.Money()->industries.find(s->id);
			if (i == this->world.Money()->industries.end() || i->second.kind != kind) continue;
			if (!best || (Place(*s) - to).Length() < (Place(*best) - to).Length()) best = s.get();
		}
		return best;
	}
	static Vec2 Place(const WorksSite &s) { return {s.x / 1000.0, s.y / 1000.0}; }
	static Party Site(const WorksSite &s) { return {Party::Type::Industry, s.id}; }
};
} // namespace

std::vector<Command> StoryOf(const Scenario &s, const World &world)
{
	using When = StoryPage::When;
	Writer t(s, world);
	std::vector<const TownData *> towns;
	for (const auto &[id, town] : world.Cities()->list) towns.push_back(&town);
	std::stable_sort(towns.begin(), towns.end(), [](const TownData *a, const TownData *b) { return a->people > b->people; });
	const TownData *const first = towns.empty() ? nullptr : towns[0];

	if (Is(s, "River")) {
		const TownData *home = first;
		for (const TownData *o : towns) if (o->name == "Alderbend") home = o;
		const WorksSite *farm = home ? t.Nearest(Works::Farm, home->Centre()) : nullptr, *mill = home ? t.Nearest(Works::Mill, home->Centre()) : nullptr;
		if (farm && mill) {
			const uint32_t grain = t.Ask(GoalKind::Carry, 100, Cargo::Grain, t.Site(*farm), t.Site(*mill), 0, 50000);
			const uint32_t people = t.Ask(GoalKind::Carry, 400, Cargo::People, t.Town(*home), {}, 0, 50000);
			t.Page(When::Start, 0, "The River Bend", {"The farm has more grain than it can store, and the mill stands still. Somebody has to bring them together.", "Build a stop for trucks at both, and a road depot between them. Then buy two or three trucks."}, t.Place(*farm));
			t.Page(When::Done, grain, "The mill turns", {"The miller waves from the window, white from head to foot.", "Alderbend hears of it. Its people would like to go somewhere too: a bus through the town is a good beginning."}, home->Centre());
			t.Page(When::Done, people, "A town that travels", {"Nobody in Alderbend walks any more when it rains."}, home->Centre());
			t.Page(When::Won, 0, "A good start", {"You know the trade now. The whole river lies open: go on here, or try something harder."}, home->Centre());
		}
	} else if (Is(s, "Islands") && towns.size() >= 3) {
		uint32_t way[3];
		for (int i = 0; i < 3; i++) way[i] = t.Ask(GoalKind::Connect, 250, Cargo::People, t.Town(*towns[size_t(i)]), t.Town(*towns[size_t(i + 1) % 3]), 0, 75000);
		t.Page(When::Start, 0, "Three islands", {"From " + first->name + " one can see the lights of " + towns[1]->name + " and " + towns[2]->name + ". Nobody has ever been there and back in one day.", "Begin with one ferry between two towns: a landing in each of them, a ship depot in the water and two ships. Build close to the houses, for people do not walk far."}, first->Centre());
		t.Page(When::Done, way[0], "The first crossing", {"Half of " + towns[1]->name + " stood on the quay. The other half was on board."}, towns[1]->Centre());
		t.Page(When::Won, 0, "One town on three islands", {"They share a football club now, and quarrel about its name."}, first->Centre());
	} else if (Is(s, "Winter") && first) {
		if (const WorksSite *mine = t.Nearest(Works::CoalMine, first->Centre())) {
			const uint32_t coal = t.Ask(GoalKind::Carry, 250, Cargo::Coal, {}, {}, 2, 200000), more = t.Ask(GoalKind::Carry, 1500, Cargo::Coal, {}, {}, 7, 300000, false);
			t.Page(When::Start, 0, "The long winter", {"The stoves of " + first->name + " go out one by one.", "There is coal in the hills. Bring it to any power station that you like, before the second winter is over. Trucks are ready sooner than a railway."}, t.Place(*mine));
			t.Page(When::Done, coal, "Warm hands", {"Children skate on the pond again, and the mayor of " + first->name + " takes off a glove to shake your hand.", "The other towns have heard of it. They need six times as much, and have five years."}, first->Centre());
			t.Page(When::Failed, coal, "Too late", {"Spring came by itself. Nobody says anything about it, and that is worse."}, first->Centre());
			t.Page(When::Done, more, "The end of the winter", {"Everybody is warm. There will be a statue of a coal wagon."}, first->Centre());
		}
	} else if (Is(s, "Pass") && first) {
		const WorksSite *steel = t.Nearest(Works::Steelworks, STEEL), *mine = t.Nearest(Works::IronMine, ORE);
		if (steel && mine) {
			const uint32_t ore = t.Ask(GoalKind::Carry, 400, Cargo::IronOre, t.Site(*mine), t.Site(*steel), 8, 500000);
			t.Ask(GoalKind::Carry, 100, Cargo::Steel, t.Site(*steel), {}, 0, 300000, false);
			t.Page(When::Start, 0, "Over the pass", {"Three engineers have looked at these mountains, and three went home.", "There is one low place in the wall, and where that is not low enough there are tunnels. Choose a strong engine and keep the slopes gentle. You have eight years."}, {0, 700});
			t.Page(When::Done, ore, "The first ore", {"The steelworks is black with smoke, and everybody is happy about it.", "Now there is steel. Somebody will want it."}, t.Place(*steel));
			t.Page(When::Failed, ore, "Three went home", {"And now there are four. The mountains do not mind."}, {0, 700});
		}
	} else if (Is(s, "Desert")) {
		const TownData *dry = nullptr;
		for (const TownData *o : towns) if (!dry && world.Map()->GroundAt(o->Centre().x, o->Centre().y, world.land.Height(o->Centre().x, o->Centre().y)).desert > 0.5) dry = o;
		const WorksSite *tower = dry ? t.Nearest(Works::WaterTower, dry->Centre()) : nullptr;
		if (dry && tower) {
			const uint32_t water = t.Ask(GoalKind::Carry, 300, Cargo::Water, {}, t.Site(*tower), 3, 200000), food = t.Ask(GoalKind::Carry, 200, Cargo::Food, {}, t.Town(*dry), 6, 200000);
			const uint32_t grown = t.Ask(GoalKind::People, (dry->people * 5 / 4 + 50) / 100 * 100, NOTHING, {}, t.Town(*dry), 15, 1000000);
			t.Page(When::Start, 0, "Roses in the desert", {"In " + dry->name + " a glass of water costs more than a glass of wine.", "Bring water from a spring to the water tower, and food to the town. Only then it can grow. Buses help as well: a town grows where people can travel."}, dry->Centre());
			t.Page(When::Done, water, "The fountain", {"There is water in the fountain of " + dry->name + ". The oldest people say that they remember it, but nobody believes them."}, t.Place(*tower));
			t.Page(When::Done, food, "The first market", {"Melons, bread and a queue around the corner. Keep it coming, every month."}, dry->Centre());
			t.Page(When::Done, grown, "Roses", {"Behind each new house is a small garden, and in each garden stands a rose. They named one after you."}, dry->Centre());
		}
	}
	BeginStory begin;
	begin.year = s.year;
	begin.clean = false;
	t.Add(begin);
	return std::move(t.out);
}

} // namespace rv
