// Riverfold: a game can be saved at every moment of a rival's plan. Whenever a rival does something for the first time (what it does, the kind of line, how
// far it is with it), and now and then in between, the world is saved in memory. That must open, be healthy, be the same world, and go on in the same way.
// From the overseer's check of version 33, which found that a rival with a shipyard under way could not be opened again.
// rivalsave_test land, water or mixed play the games for every test. rivalsave_test SEED SIZE SEA NATURE RICH STEPS plays another one.
#include "common.h"
#include "rv/save.h"
#include <cstdlib>
#include <list>
#include <set>

static const char *STAGES[] = {"rests", "looks", "checks", "saves", "first", "lays", "second", "shed", "buys", "tears"};
static const char *KINDS[] = {"town", "coach", "truck", "train", "ship", "air", "tram"};
static_assert(std::size(STAGES) == size_t(Rival::Stage::COUNT) && std::size(KINDS) == size_t(RivalLine::Kind::COUNT));

/** @param nature 0: mixed. Else the number of a Nature, and one more. @param must What has to be seen, or the test says nothing. */
static void Play(uint32_t seed, int size, int sea, int nature, bool rich, int64_t steps, std::initializer_list<std::pair<Rival::Stage, RivalLine::Kind>> must)
{
	constexpr int GOES_ON = 200, TOGETHER = 3;
	MapChoices c;
	c.rules = LandRules();
	c.seed = seed; c.width = c.depth = size; c.sea = uint8_t(sea); c.first_year = 1955;
	if (sea > 40) c.rivers = c.lakes = Amount::Many;
	NewGame g;
	g.settings[Setting::FirstYear] = 1955;
	g.map = MapPlan::Make(c, Threads);
	g.settings[Setting::Rivals] = 8; g.settings[Setting::RivalMonths] = 1; g.settings[Setting::RivalSkill] = 2; g.settings[Setting::RivalNature] = nature;
	g.settings[Setting::Unlimited] = rich;
	World w(g, Threads);
	std::set<std::array<int, 3>> seen;
	std::set<std::pair<int, int>> pairs;
	struct Copy { std::unique_ptr<World> world; int64_t from; int left; };
	std::list<Copy> copies;
	int saves = 0, wrong = 0;
	auto fault = [&](const std::string &what) { if (++wrong <= 5) std::printf("  step %lld: %s\n", (long long)w.tick, what.c_str()); };
	for (int64_t i = 0; i < steps; i++) {
		w.Step();
		w.changed.clear();
		for (auto k = copies.begin(); k != copies.end();) {
			k->world->Step();
			k->world->changed.clear();
			if (--k->left) { ++k; continue; }
			if (k->world->Digest() != w.Digest()) fault("the copy from step " + std::to_string(k->from) + " went another way");
			k = copies.erase(k);
		}
		bool fresh = i % 4000 == 3999;
		for (auto &[id, r] : w.Others().all) {
			const int far = r.part == 0 ? 0 : r.part == 1 ? 1 : r.part < 4 ? 2 : r.part <= 8 ? 3 : 4;
			if (seen.contains({int(r.stage), int(r.plan.kind), far}) || copies.size() >= TOGETHER) continue; // Else at the next step where it still is so.
			seen.insert({int(r.stage), int(r.plan.kind), far});
			pairs.insert({int(r.stage), int(r.plan.kind)});
			fresh = true;
		}
		if (!fresh) continue;
		saves++;
		std::string why;
		auto who = [&] { std::string out; for (auto &[id, r] : w.Others().all) out += std::string(out.empty() ? " (" : ", ") + STAGES[size_t(r.stage)] + " " + KINDS[size_t(r.plan.kind)] + " " + std::to_string(r.part); return out + ")"; };
		auto loaded = Unpack(Pack(*w.Freeze(), {}, 1, Threads), Threads, why, {}, w.Map());
		if (!loaded) { fault("the save does not open: " + why + who()); continue; }
		if (loaded->Digest() != w.Digest()) { fault("the save is another world" + who()); continue; }
		if (saves % 8 == 0 && !Healthy(*loaded, why)) fault("the world is not healthy: " + why + who());
		if (copies.size() < TOGETHER) copies.push_back({std::move(loaded), int64_t(w.tick), GOES_ON});
	}
	std::string why;
	if (!Healthy(w, why)) fault("the world is not healthy: " + why);
	for (int s = 0; s < int(std::size(STAGES)); s++) { std::printf("    %-7s", STAGES[s]); for (int k = 0; k < int(std::size(KINDS)); k++) std::printf(" %-5s", pairs.contains({s, k}) ? KINDS[k] : "-"); std::printf("\n"); }
	bool all = true;
	for (auto [stage, kind] : must) if (!pairs.contains({int(stage), int(kind)})) { all = false; std::printf("  never seen: %s %s\n", STAGES[size_t(stage)], KINDS[size_t(kind)]); }
	char text[200];
	std::snprintf(text, sizeof text, "map %u, %d km, %d%% sea: %d saves in %zu states of rivals open, are the same and go on in the same way", seed, size, sea, saves, seen.size());
	Check(wrong == 0, text, wrong);
	Check(all, "and rivals did all that this game is for", double(pairs.size()));
}

int main(int count, char **what)
{
	std::setvbuf(stdout, nullptr, _IONBF, 0); // Not _IOLBF: with size 0 Windows ends the program.
	using S = Rival::Stage;
	using K = RivalLine::Kind;
	auto number = [&](int i, int64_t otherwise) { return count > i ? std::atoll(what[i]) : otherwise; };
	const std::string part = count > 1 ? what[1] : "";
	if (part == "land") Play(7, 8, 25, int(Nature::Coachman) + 1, false, 26000, {{S::Lays, K::Coach}, {S::Buys, K::Truck}});
	else if (part == "water") Play(11, 8, 35, int(Nature::Skipper) + 1, true, 16000, {{S::Checks, K::Ship}, {S::First, K::Ship}, {S::Shed, K::Ship}, {S::Buys, K::Ship}});
	else if (part == "mixed") Play(4, 8, 55, 0, true, 24000, {{S::Lays, K::Train}, {S::Shed, K::Train}, {S::First, K::Air}, {S::Buys, K::Air}});
	else Play(uint32_t(number(1, 7)), int(number(2, 8)), int(number(3, 25)), int(number(4, 0)), number(5, 0) != 0, number(6, 30000), {});
	std::printf("%d failures\n", failures);
	return failures ? 1 : 0;
}
