// Riverfold: the window for a new game, and the small map in it. See rvui/start.h.
#include "knobs.h"
#include "rvui/heights.h"
#include "rvui/start.h"
#include <algorithm>
#include <cmath>

namespace rvui {

using namespace rv;

/* ---------------------------------------------------------------- The small map */

uint64_t KeyOf(const MapChoices &c)
{
	uint64_t h = 1469598103934665603ull;
	auto put = [&](uint64_t v) { h = (h ^ v) * 1099511628211ull; h ^= h >> 29; };
	for (int64_t v : {int64_t(c.seed), int64_t(c.width), int64_t(c.depth), int64_t(c.relief), int64_t(c.roughness), int64_t(c.variety), int64_t(c.sea), int64_t(c.sea_sides), int64_t(c.rivers), int64_t(c.lakes), int64_t(c.wetlands),
		int64_t(c.towns), int64_t(c.industries), int64_t(c.trees), int64_t(c.cities), int64_t(c.climate), int64_t(c.snow), int64_t(c.desert), int64_t(c.names), int64_t(c.first_year), int64_t(c.empty), int64_t(c.rules), int64_t(c.spread), int64_t(c.town_number), int64_t(c.site_number)}) put(uint64_t(v));
	if (c.picture) { put(uint64_t(c.picture->width)); put(uint64_t(c.picture->height)); put(uint64_t(c.picture->highest)); put(c.picture->sea_level); put(c.picture->turns); for (size_t i = 0; i < c.picture->grey.size(); i += 1 + c.picture->grey.size() / 4096) put(c.picture->grey[i]); }
	return h;
}

namespace {
struct Paint { double r = 0, g = 0, b = 0; };
Paint Mixed(const Paint &a, const Paint &b, double t) { t = std::clamp(t, 0.0, 1.0); return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t}; }
uint32_t Pixel(const Paint &p) { auto one = [](double v) { return uint32_t(std::lround(std::clamp(v, 0.0, 255.0))); }; return 0xFF000000u | one(p.r) << 16 | one(p.g) << 8 | one(p.b); }
}

std::shared_ptr<const Sketch> DrawSketch(const MapChoices &choices, const Parallel &parallel, const MapProgress &progress)
{
	if (!choices.Problem().empty()) return nullptr;
	const std::shared_ptr<const MapPlan> plan = MapPlan::Make(choices, parallel, progress);
	if (!plan) return nullptr;
	static constexpr int WIDE = 720, HIGH = 330, EDGE = 8;
	auto out = std::make_shared<Sketch>();
	out->key = KeyOf(choices);
	Image &image = out->image;
	image.wide = WIDE; image.high = HIGH; image.key = out->key;
	image.pixels.resize(size_t(WIDE) * HIGH);
	const Vec2 half = plan->Half();
	const double step = std::max(half.x * 2 / (WIDE - 2 * EDGE), half.y * 2 / (HIGH - 2 * EDGE)); // Metres for a pixel.
	/* West is where x is large, and north where y is large. */
	auto at = [&](double px, double py) { return Vec2{(WIDE / 2.0 - px) * step, (HIGH / 2.0 - py) * step}; };
	std::vector<double> height(size_t(WIDE + 1) * (HIGH + 1));
	parallel(HIGH + 1, [&](int y) { for (int x = 0; x <= WIDE; x++) { const Vec2 p = at(x, double(y)); height[size_t(y) * (WIDE + 1) + size_t(x)] = plan->Height(p.x, p.y); } });
	std::vector<int32_t> wet(HIGH), all(HIGH);
	std::vector<double> top(HIGH, -1e9);
	const Paint grass{146, 170, 98}, farm{186, 184, 112}, forest{88, 126, 74}, rock{150, 142, 130}, snow{244, 246, 248}, sand{222, 200, 142}, desert{226, 186, 116}, marsh{122, 146, 108}, jungle{64, 116, 62}, sea{74, 130, 158}, deep{40, 88, 124}, paper{244, 236, 216};
	parallel(HIGH, [&](int y) {
		const size_t row = size_t(y);
		for (int x = 0; x < WIDE; x++) {
			const Vec2 p = at(x + .5, y + .5);
			const double *h = &height[row * (WIDE + 1) + size_t(x)];
			const double z = (h[0] + h[1] + h[WIDE + 1] + h[WIDE + 2]) / 4, water = plan->Water(p.x, p.y, z);
			const bool in = plan->Inside(p.x, p.y), under = water > z;
			Paint c;
			if (under) c = Mixed(sea, deep, (water - z) / 30);
			else {
				const Ground g = plan->GroundAt(p.x, p.y, z);
				c = Mixed(grass, farm, g.farm); c = Mixed(c, marsh, g.marsh); c = Mixed(c, forest, g.forest); c = Mixed(c, jungle, g.jungle); c = Mixed(c, desert, g.desert); c = Mixed(c, sand, g.sand); c = Mixed(c, rock, g.rock); c = Mixed(c, snow, g.snow);
				/* The sun stands in the north-west, as on every map. */
				const double slope = ((h[1] + h[WIDE + 2] - h[0] - h[WIDE + 1]) + (h[WIDE + 1] + h[WIDE + 2] - h[0] - h[1])) / (2 * step);
				const double light = std::clamp(1 - slope * 2.2, .62, 1.3);
				c.r *= light; c.g *= light; c.b *= light;
			}
			if (!in) c = Mixed(c, paper, .82); else { all[row]++; wet[row] += under; top[row] = std::max(top[row], z); }
			image.pixels[row * WIDE + size_t(x)] = Pixel(c);
		}
	});
	int64_t water = 0, land = 0;
	out->highest = -1e9;
	for (int y = 0; y < HIGH; y++) { water += wet[size_t(y)]; land += all[size_t(y)]; out->highest = std::max(out->highest, top[size_t(y)]); }
	out->water = land ? double(water) / double(land) : 0;
	/* Rivers are often narrower than a pixel, so they get a line of their own. */
	auto dot = [&](double px, double py, double r, const Paint &c, double part) {
		for (int y = std::max(0, int(py - r - 1)); y <= std::min(HIGH - 1, int(py + r + 1)); y++) for (int x = std::max(0, int(px - r - 1)); x <= std::min(WIDE - 1, int(px + r + 1)); x++) {
			const double near = std::clamp(r + .5 - std::hypot(x + .5 - px, y + .5 - py), 0.0, 1.0) * part;
			uint32_t &q = image.pixels[size_t(y) * WIDE + size_t(x)];
			if (near > 0) q = Pixel(Mixed({double(q >> 16 & 255), double(q >> 8 & 255), double(q & 255)}, c, near));
		}
	};
	auto on = [&](Vec2 p) { return Vec2{WIDE / 2.0 - p.x / step, HIGH / 2.0 - p.y / step}; };
	for (const River &r : plan->Rivers()) for (size_t i = 1; i < r.points.size(); i++) {
		const RiverPoint &a = r.points[i - 1], &b = r.points[i];
		if (a.lake || b.lake || !plan->Inside(b.p.x, b.p.y)) continue;
		const Vec2 p = on(a.p.XY()), q = on(b.p.XY());
		const int steps = std::max(1, int((q - p).Length()));
		for (int k = 0; k < steps; k++) { const Vec2 m = p + (q - p) * (double(k) / steps); dot(m.x, m.y, std::max(.35, double(b.width) / step / 2), sea, .8); }
	}
	/* The border, and the towns: a larger dot for more people. */
	const Vec2 a = on(half), b = on(half * -1);
	const Paint ink{66, 52, 40};
	for (double x = a.x; x <= b.x; x += .5) { dot(x, a.y, .3, ink, .5); dot(x, b.y, .3, ink, .5); }
	for (double y = a.y; y <= b.y; y += .5) { dot(a.x, y, .3, ink, .5); dot(b.x, y, .3, ink, .5); }
	for (const TownPlace &t : plan->Towns()) {
		const Vec2 p = on(t.p);
		const double size = t.size == TownPlace::Size::City ? 5.5 : t.size == TownPlace::Size::Town ? 4 : t.size == TownPlace::Size::Village ? 2.8 : 2.1;
		dot(p.x, p.y, size + 1.2, {255, 250, 236}, 1); dot(p.x, p.y, size, {188, 74, 48}, 1);
		out->towns++; out->people += t.people; out->cities += t.size == TownPlace::Size::City;
	}
	out->missed = int32_t(plan->MissedTowns().size());
	for (size_t i = 0; i < std::min<size_t>(5, plan->MissedTowns().size()); i++) out->missing += (i ? ", " : "") + plan->MissedTowns()[i].name;
	if (out->missed > 5) out->missing += " ...";
	out->works = int32_t(plan->Sites().size());
	return out;
}

/* ---------------------------------------------------------------- The window */

static constexpr int32_t SIDES[] = {MapChoices::ANY_SIDES, 0, MapChoices::NORTH | MapChoices::EAST | MapChoices::SOUTH | MapChoices::WEST, MapChoices::NORTH, MapChoices::EAST, MapChoices::SOUTH, MapChoices::WEST, MapChoices::NORTH | MapChoices::SOUTH, MapChoices::EAST | MapChoices::WEST};
static constexpr int32_t SIZES[] = {2, 4, 8, 16, 32};
static constexpr int32_t TOPS[] = {50, 100, 150, 200, 300, 400, 600, 800, 1000, 1500, 2000, 3000}; ///< Metres.

/** Others may still draw the old picture, so a changed one is another one. */
template <class Change> static void WithPicture(MapChoices &map, Change &&change)
{
	auto now = std::make_shared<HeightPicture>(*map.picture);
	change(*now);
	map.picture = std::move(now);
}

/** Something of the land as a row. */
static Knob MapKnob(const MapChoices &map, int32_t id, const char *name, const char *help, int32_t value, int32_t normal, std::vector<const char *> words, void (*change)(MapChoices &, int32_t))
{
	Knob k;
	k.id = id; k.name = name; k.help = help; k.value = value; k.normal = normal;
	k.shown = words.empty() ? Knob::Shown::Percent : Knob::Shown::Words;
	k.most = words.empty() ? 100 : int32_t(words.size()) - 1; k.step = 5; k.words = std::move(words);
	k.put = [map, change](int32_t v) { Act a; a.map = map; change(*a.map, v); KeepTowns(*a.map, map); return a; };
	return k;
}

/** The choices on one page of that window. */
std::vector<Knob> KnobsOfNew(const Shelf &shelf, const Ask &ask)
{
	const MapChoices &m = shelf.map, usual;
	const int32_t tab = ask.tab;
	std::vector<Knob> all;
	auto add = [&](int32_t id, const char *name, const char *help, int32_t value, int32_t normal, std::vector<const char *> words, void (*change)(MapChoices &, int32_t)) -> Knob & { all.push_back(MapKnob(m, id, name, help, value, normal, std::move(words), change)); return all.back(); };
	const std::vector<Knob> rules = KnobsOf(nullptr, shelf.settings, shelf.towns, ask);
	auto rule = [&](int32_t id) { for (const Knob &k : rules) if (k.id == id) { all.push_back(k); all.back().why.clear(); } };
	auto size = [](int32_t km) { int32_t i = 0; while (i < 4 && SIZES[i] < km) i++; return i; };
	const std::vector<const char *> kilometres{"2 km", "4 km", "8 km", "16 km", "32 km"}, amounts{"None", "Few", "Normal", "Many"};
	switch (tab) {
		case 0:
			add(200, "From west to east", "How large the map is.", size(m.width), size(usual.width), kilometres, [](MapChoices &c, int32_t v) { c.width = SIZES[v]; });
			add(201, "From south to north", "It need not be a square.", size(m.depth), size(usual.depth), kilometres, [](MapChoices &c, int32_t v) { c.depth = SIZES[v]; });
			add(202, "Land", "How high the hills are.", int32_t(m.relief), int32_t(usual.relief), {"Flat", "Hills", "Mountains", "High mountains"}, [](MapChoices &c, int32_t v) { c.relief = Relief(v); });
			add(203, "Climate", "It decides the weather, the industries and the houses.", int32_t(m.climate), int32_t(usual.climate), {"Mild", "North, with snow", "South, with desert", "Toy land"}, [](MapChoices &c, int32_t v) { c.climate = Climate(v); });
			add(204, "Roughness", "Smooth slopes, or many small bumps.", m.roughness, usual.roughness, {}, [](MapChoices &c, int32_t v) { c.roughness = uint8_t(v); });
			add(205, "Variety", "How different one region is from another.", m.variety, usual.variety, {}, [](MapChoices &c, int32_t v) { c.variety = uint8_t(v); });
			add(206, "Snow", "How much of the land lies in the snow.", m.snow, usual.snow, {}, [](MapChoices &c, int32_t v) { c.snow = uint8_t(v); }).why = m.climate == Climate::North ? "" : "Only in the north.";
			add(207, "Desert", "How much of the land is desert.", m.desert, usual.desert, {}, [](MapChoices &c, int32_t v) { c.desert = uint8_t(v); }).why = m.climate == Climate::South ? "" : "Only in the south.";
			break;
		case 1: {
			int32_t side = 0;
			for (int32_t i = 0; i < int32_t(std::size(SIDES)); i++) if (SIDES[i] == m.sea_sides) side = i;
			add(210, "Sea", "About how much of the map is sea.", m.sea, usual.sea, {}, [](MapChoices &c, int32_t v) { c.sea = uint8_t(v); });
			add(211, "The sea lies", "At which sides of the map.", side, 0, {"By chance", "At no side", "All around", "North", "East", "South", "West", "North and south", "East and west"}, [](MapChoices &c, int32_t v) { c.sea_sides = uint8_t(SIDES[v]); });
			add(212, "Rivers", "Ships can use the wide ones.", int32_t(m.rivers), int32_t(usual.rivers), amounts, [](MapChoices &c, int32_t v) { c.rivers = Amount(v); });
			add(213, "Lakes", "Water between the hills.", int32_t(m.lakes), int32_t(usual.lakes), amounts, [](MapChoices &c, int32_t v) { c.lakes = Amount(v); });
			add(214, "Wetlands", "Soft ground. Building there costs more.", int32_t(m.wetlands), int32_t(usual.wetlands), amounts, [](MapChoices &c, int32_t v) { c.wetlands = Amount(v); });
			add(215, "Trees", "Woods, and trees between the fields.", int32_t(m.trees), int32_t(usual.trees), amounts, [](MapChoices &c, int32_t v) { c.trees = Amount(v); });
			break;
		}
		case 2:
			add(220, "Towns", "How many there are in the beginning.", int32_t(m.towns), int32_t(usual.towns), amounts, [](MapChoices &c, int32_t v) { c.towns = Amount(v); });
			add(221, "Large towns", "How many of them are cities.", m.cities == 255 ? 0 : std::min<int32_t>(m.cities, 8) + 1, 0, {"What fits the map", "None", "1", "2", "3", "4", "5", "6", "7", "8"}, [](MapChoices &c, int32_t v) { c.cities = uint8_t(v ? v - 1 : 255); });
			add(222, "Names of places", "In which language towns have their names.", int32_t(m.names), int32_t(usual.names), {"English", "Dutch", "German", "French", "Nordic", "Spanish", "Invented"}, [](MapChoices &c, int32_t v) { c.names = NameStyle(v); });
			add(223, "Industries", "How many there are in the beginning.", int32_t(m.industries), int32_t(usual.industries), amounts, [](MapChoices &c, int32_t v) { c.industries = Amount(v); });
			rule(int32_t(Setting::Industries) + 1); rule(int32_t(Setting::Production) + 1);
			rule(100); rule(101); rule(102);
			break;
		default:
			for (Setting which : {Setting::FirstYear, Setting::LastYear, Setting::DayLength, Setting::StartLoan, Setting::Unlimited, Setting::Creative, Setting::Rivals, Setting::RivalSkill, Setting::RivalNature, Setting::RivalMonths}) rule(int32_t(which) + 1);
			break;
	}
	if (m.picture) {
		if (tab == 0) {
			const HeightPicture &p = *m.picture;
			int32_t top = 0;
			for (int32_t i = 1; i < int32_t(std::size(TOPS)); i++) if (std::abs(TOPS[i] - p.highest) < std::abs(TOPS[top] - p.highest)) top = i;
			std::vector<Knob> own;
			std::swap(own, all);
			add(230, "Highest place", "How high the lightest part of the picture is.", top, 5, {"50 m", "100 m", "150 m", "200 m", "300 m", "400 m", "600 m", "800 m", "1,000 m", "1,500 m", "2,000 m", "3,000 m"}, [](MapChoices &c, int32_t v) { WithPicture(c, [v](HeightPicture &x) { x.highest = TOPS[v]; }); });
			Knob &sea = add(231, "Water", "The dark part of the picture that lies under water.", (p.sea_level * 100 + 32767) / 65535, 1, {}, [](MapChoices &c, int32_t v) { WithPicture(c, [v](HeightPicture &x) { x.sea_level = uint16_t(v * 65535 / 100); }); });
			sea.most = 90; sea.step = 1;
			add(232, "Turned", "Which side of the picture is north.", p.turns % 4, 0, {"As it is", "A quarter to the left", "Upside down", "A quarter to the right"}, [](MapChoices &c, int32_t v) { if ((c.picture->turns ^ v) & 1) std::swap(c.width, c.depth); WithPicture(c, [v](HeightPicture &x) { x.turns = uint8_t(v); }); });
			all.insert(all.end(), own.begin(), own.end());
		}
		for (Knob &k : all) for (int32_t id : {202, 205, 210, 211, 213}) if (k.id == id) k.why = "The picture decides this.";
	}
	if (int32_t(m.names) > 6) for (Knob &k : all) if (k.id == 222) { k.words.push_back("From an add-on"); k.value = k.most = 7; }
	return all;
}

Sheet MakeNewGame(const Shelf &shelf, const Ask &given)
{
	Ask ask = given;
	ask.tab = std::clamp(ask.tab, 0, 3);
	const MapChoices &m = shelf.map;
	const MapChoices usual;
	Sheet s;
	s.title = "New game"; s.icon = "Map";
	const std::string wrong = m.Problem();
	const bool ready = shelf.sketch && shelf.sketch->key == KeyOf(m);

	Part view;
	view.kind = Part::Kind::View;
	if (shelf.sketch) view.image = std::shared_ptr<const Image>(shelf.sketch, &shelf.sketch->image);
	else { static const auto empty = std::make_shared<const Image>(Image{24, 11, std::vector<uint32_t>(24 * 11, 0xFFE9DFC6u), 1}); view.image = empty; }
	s.parts.push_back(view);
	Part about;
	if (!wrong.empty()) about.rows.push_back(Sentence(wrong, Tone::Bad));
	else if (!ready) about.rows.push_back(Sentence("Drawing the land.", Tone::Dim));
	else {
		const Sketch &k = *shelf.sketch;
		auto many = [](int32_t n, const char *one, const char *more) { return Count(n) + " " + (n == 1 ? one : more); };
		about.rows.push_back(Sentence(many(k.towns, "town", "towns") + " with " + many(k.people, "person", "people") + ", " + many(k.works, "place for an industry", "places for industries") + ". " + Percent(k.water) + " is water. The highest point lies at " + Count(int64_t(std::max(0.0, k.highest))) + " m."));
		if (k.missed > 0) about.rows.push_back(Sentence(many(k.missed, "town", "towns") + " of your list cannot be there, because of water, the edge or another town: " + k.missing + ".", Tone::Warning));
	}
	/* The game with the largest map took 5 GB at most, an old full world takes nearly one more, and Windows needs its share: Docs/quality.md. */
	if (wrong.empty() && shelf.memory > 0 && shelf.memory < 11 && m.width * m.depth > 256) about.rows.push_back(Sentence("This computer has " + Count(int64_t(shelf.memory + 0.5)) + " GB of memory. That is little for so large a map: the game may become slow after many years. Up to 16 by 16 km is safer.", Tone::Warning));
	s.parts.push_back(about);

	Part go;
	go.kind = Part::Kind::Buttons;
	Act start;
	start.start = true;
	Button begin = Press(1, "Play", "Start", m.width * m.depth >= 1024 ? "Begin this game. A large world takes a while to make" : "Begin this game", start);
	begin.shape = Shape::Main;
	go.buttons.push_back(Grey(std::move(begin), wrong));
	Act other;
	other.map = m; other.map->seed = uint32_t(uint64_t(m.seed) * 48271 % 99991 + 1);
	go.buttons.push_back(Press(2, "Dice", "Another world", "The same choices with other land", other));
	Input number;
	number.need = Need::Number; number.question = "The number of the world. The same number and the same choices give the same land"; number.number = std::clamp<int64_t>(m.seed, 1, 999999999); number.least = 1; number.most = 999999999; number.measure = Measure::Count;
	go.buttons.push_back(Press(3, "Info", "World " + std::to_string(m.seed), "Type the number of a world that you know", number, [m](const Given &g) { Act a; a.map = m; a.map->seed = uint32_t(std::clamp<int64_t>(g.number, 1, 999999999)); return a; }));
	auto open = [&](Window which) { Ask a; a.window = which; a.company = ask.company; a.player = ask.player; a.taste = ask.taste; return Go(a); };
	go.buttons.push_back(Press(4, "Rules", "All rules", "Every rule of the next game: loans, prices, trains, disasters", open(Window::Settings)));
	go.buttons.push_back(Press(5, "Addons", "Add-ons", "What the next game brings along", open(Window::AddOns)));
	Input file;
	file.need = Need::File; file.question = "Choose a PNG in which light is high and dark is low"; file.text = "png";
	Button heights = Press(6, "Heights", m.picture ? "Another picture" : "From a picture", "Make the land from a picture of heights, such as one of a real place", file, [m](const Given &g) {
		Act a;
		HeightPicture picture;
		if (m.picture) { picture.highest = m.picture->highest; }
		if (const std::string no = ReadHeights(g.text, picture); !no.empty()) { a.run = [no] { return no; }; return a; }
		a.map = m;
		UseHeights(*a.map, std::move(picture));
		return a;
	});
	heights.pressed = m.picture != nullptr;
	go.buttons.push_back(std::move(heights));
	if (m.picture) { Act made; made.map = m; made.map->picture = nullptr; made.map->town_wishes.clear(); go.buttons.push_back(Press(7, "Bin", "Without the picture", "The game makes the land again", made)); }
	Input names;
	names.need = Need::File; names.question = "Choose a text with a town on each line: name, percent from the left, percent from the top, people"; names.text = "txt";
	Button towns = Press(8, "Towns", m.town_wishes.empty() ? "Real towns" : "Other towns", "Put towns at their real places in the picture, from a list that you wrote", names, [m](const Given &g) {
		Act a;
		MapChoices with = m;
		if (const std::string no = UseTowns(with, g.text); !no.empty()) a.run = [no] { return no; }; else a.map = std::move(with);
		return a;
	});
	towns.pressed = !m.town_wishes.empty();
	go.buttons.push_back(Grey(std::move(towns), m.picture ? "" : "First choose a picture of heights."));
	if (!m.town_wishes.empty()) { Act made; made.map = m; made.map->town_wishes.clear(); made.map->towns = usual.towns; go.buttons.push_back(Press(9, "Bin", "Without the list", "The game chooses the towns again", made)); }
	s.parts.push_back(go);

	/* Measured with whole lines, see Docs/economy.md. The setting itself is under "All rules". */
	struct Pace { const char *icon, *name, *tip; int32_t costs; };
	static constexpr Pace PACES[] = {{"Play", "Normal", "A good railway earns its price back in about 3 to 5 years", 100}, {"Clock", "Slow", "Everything costs two thirds more, so it takes longer until a line earns its price back", 165}, {"Clock", "Very slow", "Everything costs three times as much. Each line has to be planned well", 300}};
	Part pace;
	pace.kind = Part::Kind::Buttons; pace.title = "Prices";
	for (int i = 0; i < 3; i++) {
		Button b = Press(20 + i, PACES[i].icon, PACES[i].name, PACES[i].tip, Send(ask, {By(ask, EconomyCommand{ChangeSetting{Setting::BuildingCosts, PACES[i].costs}})}));
		b.pressed = shelf.settings[Setting::BuildingCosts] == PACES[i].costs;
		pace.buttons.push_back(b);
	}
	s.parts.push_back(std::move(pace));
	Part works;
	works.kind = Part::Kind::Buttons; works.title = "Industries";
	for (int real = 0; real < 2; real++) {
		Button b = Press(24 + real, real ? "Industries" : "Goods", real ? "Real stocks" : "Take everything", real ? "Harder: a works needs all its supplies together, and takes no more when its stores are full" : "A works always takes and pays what you bring, and makes something of each supply by itself", Send(ask, {By(ask, EconomyCommand{ChangeSetting{Setting::RealStocks, real}})}));
		b.pressed = shelf.settings[Setting::RealStocks] == real;
		works.buttons.push_back(b);
	}
	s.parts.push_back(std::move(works));

	Part tabs;
	tabs.kind = Part::Kind::Buttons;
	static const char *const NAMES[] = {"World", "Nature", "Towns and industries", "Game and rivals"}, *const ICONS[] = {"Heights", "Water", "Towns", "Rivals"};
	static const char *const TIPS[] = {"Size, land and climate", "Sea, rivers, lakes and woods", "How many there are, and how towns grow", "Years, money, and companies of the computer"};
	for (int i = 0; i < 4; i++) { Ask then = ask; then.tab = i; then.from = 0; Button b = Press(10 + i, ICONS[i], NAMES[i], TIPS[i], Go(then)); b.pressed = ask.tab == i; b.shape = Shape::Tab; tabs.buttons.push_back(b); }
	s.parts.push_back(tabs);

	const std::vector<Knob> all = KnobsOfNew(shelf, ask);
	Part list = KnobTable();
	list.columns[0].title = "Choice"; list.columns[0].widest = "From south to north";
	for (const Knob &k : all) list.rows.push_back(RowOf(k));
	list.total = int32_t(list.rows.size());
	s.parts.push_back(std::move(list));
	return s;
}

NewWorld NextWorld(const Shelf &shelf, std::vector<UsedAddOn> addons)
{
	NewWorld next;
	next.map = shelf.map; next.settings = shelf.settings; next.towns = shelf.towns; next.addons = std::move(addons);
	next.map.first_year = shelf.settings[Setting::FirstYear];
	return next;
}

} // namespace rvui
