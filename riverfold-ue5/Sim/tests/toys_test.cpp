// Riverfold: checks of the vehicles of the toy world. toys_test PART runs one part.
#include "common.h"
#include "rv/rival.h"
#include "rv/save.h"

static World NewWorld(Climate climate, int rivals)
{
	MapChoices c;
	c.rules = LandRules();
	c.seed = 3; c.width = c.depth = 8; c.climate = climate;
	NewGame g;
	g.map = MapPlan::Make(c, Threads);
	g.settings[Setting::FirstYear] = 1950;
	g.settings[Setting::Rivals] = rivals; g.settings[Setting::RivalMonths] = 1; g.settings[Setting::RivalSkill] = 2;
	return World(g, Threads);
}
static constexpr int USUAL = 7, TOYS = 1 << int(Climate::Toy);

/** Everything that the toy world makes can be carried in every year, by its own vehicles. */
static void TestList()
{
	const int toy = int(Climate::Toy);
	int odd = 0, lost = 0;
	for (const TrainModel &m : TrainModels()) odd += m.needs == Rail::Plain ? m.climates != USUAL && m.climates != TOYS : m.climates != (USUAL | TOYS);
	for (const RoadModel &m : RoadModels()) odd += m.climates != USUAL && m.climates != TOYS;
	for (const ShipModel &m : ShipModels()) odd += m.climates != USUAL && m.climates != TOYS;
	for (const PlaneModel &m : PlaneModels()) odd += m.climates != USUAL && m.climates != TOYS;
	Check(!odd, "each model is for the toy world or for the others, and wires, beams and magnets for all", odd);
	auto some = [&](const auto &all, int32_t year, Cargo c, auto &&fits) {
		for (const auto &m : all) if (OnSale(m, year, toy) && fits(m) && RoomFor(m, c) > 0) return;
		std::printf("  nothing for %s in %d\n", SpecOf(c).name, year);
		lost++;
	};
	const Cargo toys[] = {Cargo::People, Cargo::Mail, Cargo::Buttons, Cargo::Yarn, Cargo::Paint, Cargo::Moonberries, Cargo::Kites, Cargo::Plush, Cargo::Jam};
	for (int32_t year = 1906; year <= 2100; year++) {
		for (Cargo c : toys) {
			some(TrainModels(), year, c, [](const TrainModel &m) { return !m.engine && m.needs == Rail::Plain; });
			some(RoadModels(), year, c, [](const RoadModel &m) { return !m.tram; });
			some(ShipModels(), year, c, [](const ShipModel &m) { return FitsCanals(m.size) || m.load == Cargo::Paint; });
		}
		some(RoadModels(), year, Cargo::People, [](const RoadModel &m) { return m.tram && m.cab; });
		if (year >= 1924) some(PlaneModels(), year, Cargo::People, [](const PlaneModel &m) { return !m.Rises(); });
		bool engine = false;
		for (const TrainModel &m : TrainModels()) engine |= m.engine && m.needs == Rail::Plain && m.partner < 0 && OnSale(m, year, toy);
		lost += !engine;
	}
	Check(!lost, "every cargo has a wagon, a road vehicle and a ship in every year", lost);
	/* What a full truck brings in an hour, by weight. Without better ones rivals stay poor there. */
	int32_t last = 0, longest = 0;
	double best = 0;
	for (int32_t year = 1906; year <= 1990; year++) for (const RoadModel &m : RoadModels()) {
		const double worth = double(m.room) * SpecOf(m.load).kilograms * (m.kmh + 20);
		if (m.tram || m.load == Cargo::People || m.load == Cargo::Mail || !OnSale(m, year, toy) || worth <= best * 1.2) continue;
		longest = std::max(longest, last ? year - last : 0);
		best = worth; last = year;
	}
	Check(last == 1985 && longest < 40, "a better truck comes now and then, years between two of them", longest);
}

/** A company can buy only what its world has, from the first moment on, and also when the game is opened again. */
static void TestShop()
{
	for (Climate climate : {Climate::Mild, Climate::Toy}) {
		const World w = NewWorld(climate, 0);
		std::string why;
		const auto copy = Unpack(Pack(*w.Freeze(), {}, 1, Threads), Threads, why, {}, w.Map());
		Check(bool(copy), "the game opens again " + why);
		if (!copy) return;
		int wrong = 0, sold = 0;
		for (const World *o : {&w, static_cast<const World *>(copy.get())}) {
			auto look = [&](const Dispatch &all, const auto &models) {
				for (size_t i = 0; i < models.size(); i++) if (all.Sells(1, uint16_t(i), 1950)) { sold++; wrong += !(models[i].climates >> int(climate) & 1); }
			};
			look(*o->Rail(), TrainModels()); look(*o->Roads(), RoadModels()); look(*o->Fleet(), ShipModels()); look(*o->Air(), PlaneModels());
		}
		Check(sold > 20 && !wrong, "only what is made for this world is for sale", sold);
	}
}

/** Rivals drive with toys, and earn with them. */
static void TestRivals()
{
	World w = NewWorld(Climate::Toy, 4);
	for (int i = 0; i < World::MONTH * 36; i++) { w.Step(&static_cast<const Parallel &>(Threads)); w.changed.clear(); }
	int toys = 0, others = 0;
	int64_t won = 0;
	auto count = [&](const auto &m) { (m.climates == TOYS ? toys : others)++; };
	for (auto &[id, t] : w.Rail()->trains) { for (const RailCar &c : t.cars) count(TrainModels()[c.model]); won += t.earned + t.earned_before; }
	for (auto &[id, v] : w.Roads()->vehicles) { count(v.Model()); won += v.earned + v.earned_before; }
	for (auto &[id, s] : w.Fleet()->ships) { count(s.Model()); won += s.earned + s.earned_before; }
	for (auto &[id, p] : w.Air()->planes) { count(p.Model()); won += p.earned + p.earned_before; }
	Check(toys > 10 && !others, "rivals buy only toys", toys);
	Check(won > 0, "and earn with them, in thousands", double(won / 100000));
}

int main(int count, char **args)
{
	struct Part { const char *name; std::function<void()> run; } parts[] = {{"list", TestList}, {"shop", TestShop}, {"rivals", TestRivals}};
	for (const Part &p : parts) if (count < 2 || !std::strcmp(args[1], p.name)) p.run();
	std::printf("%d failed\n", failures);
	return failures != 0;
}
