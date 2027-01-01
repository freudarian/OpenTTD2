// Riverfold: the window for a new game, and the small map in it. See rvui/start.h.
#include "knobs.h"
#include "rvui/heights.h"
#include "rvui/start.h"
#include "rv/archive.h"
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

/** @param full The middle of the map fills the picture, without an edge. */
static std::shared_ptr<Sketch> Drawn(const MapChoices &choices, const int WIDE, const int HIGH, bool full, const Parallel &parallel, const MapProgress &progress)
{
	if (!choices.Problem().empty()) return nullptr;
	const std::shared_ptr<const MapPlan> plan = MapPlan::Make(choices, parallel, progress);
	if (!plan) return nullptr;
	const int EDGE = full ? 0 : 8;
	auto out = std::make_shared<Sketch>();
	out->key = KeyOf(choices);
	Image &image = out->image;
	image.wide = WIDE; image.high = HIGH; image.key = out->key;
	image.pixels.resize(size_t(WIDE) * size_t(HIGH));
	const Vec2 half = plan->Half();
	const double across = half.x * 2 / (WIDE - 2 * EDGE), along = half.y * 2 / (HIGH - 2 * EDGE), step = full ? std::min(across, along) : std::max(across, along); // Metres for a pixel.
	/* West is where x is large, and north where y is large. */
	auto at = [&](double px, double py) { return Vec2{(WIDE / 2.0 - px) * step, (HIGH / 2.0 - py) * step}; };
	std::vector<double> height(size_t(WIDE + 1) * size_t(HIGH + 1));
	parallel(HIGH + 1, [&](int y) { for (int x = 0; x <= WIDE; x++) { const Vec2 p = at(x, double(y)); height[size_t(y) * size_t(WIDE + 1) + size_t(x)] = plan->Height(p.x, p.y); } });
	std::vector<int32_t> wet(size_t(HIGH), 0), all(size_t(HIGH), 0);
	std::vector<double> top(size_t(HIGH), -1e9);
	const Paint grass{146, 170, 98}, farm{186, 184, 112}, forest{88, 126, 74}, rock{150, 142, 130}, snow{244, 246, 248}, sand{222, 200, 142}, desert{226, 186, 116}, marsh{122, 146, 108}, jungle{64, 116, 62}, sea{74, 130, 158}, deep{40, 88, 124}, paper{244, 236, 216};
	parallel(HIGH, [&](int y) {
		const size_t row = size_t(y);
		for (int x = 0; x < WIDE; x++) {
			const Vec2 p = at(x + .5, y + .5);
			const double *h = &height[row * size_t(WIDE + 1) + size_t(x)];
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
			image.pixels[row * size_t(WIDE) + size_t(x)] = Pixel(c);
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
			uint32_t &q = image.pixels[size_t(y) * size_t(WIDE) + size_t(x)];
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
	if (!full) {
		for (double x = a.x; x <= b.x; x += .5) { dot(x, a.y, .3, ink, .5); dot(x, b.y, .3, ink, .5); }
		for (double y = a.y; y <= b.y; y += .5) { dot(a.x, y, .3, ink, .5); dot(b.x, y, .3, ink, .5); }
	}
	out->missed = int32_t(plan->MissedTowns().size());
	for (size_t i = 0; i < std::min<size_t>(5, plan->MissedTowns().size()); i++) out->missing += (i ? ", " : "") + plan->MissedTowns()[i].name;
	if (out->missed > 5) out->missing += " ...";
	std::vector<const TownPlace *> towns;
	for (const TownPlace &t : plan->Towns()) towns.push_back(&t);
	std::stable_sort(towns.begin(), towns.end(), [](const TownPlace *x, const TownPlace *y) { return x->people > y->people; });
	std::vector<double> apart;
	for (const TownPlace *t : towns) {
		const Vec2 p = on(t->p);
		const double size = (t->size == TownPlace::Size::City ? 5.5 : t->size == TownPlace::Size::Town ? 4 : t->size == TownPlace::Size::Village ? 2.8 : 2.1) * (full ? .6 : 1);
		dot(p.x, p.y, size + 1.2, {255, 250, 236}, 1); dot(p.x, p.y, size, {188, 74, 48}, 1);
		out->towns++; out->people += t->people; out->cities += t->size == TownPlace::Size::City;
		if (out->names.size() < 60) out->names.push_back({p.x / WIDE, p.y / HIGH, t->name});
		double next = 1e18;
		if (t->people > 800) for (const TownPlace *o : towns) if (o != t && o->people > 800) next = std::min(next, (o->p - t->p).Length());
		if (next < 1e18) apart.push_back(next);
	}
	if (!apart.empty()) { std::nth_element(apart.begin(), apart.begin() + long(apart.size() / 2), apart.end()); out->apart = apart[apart.size() / 2]; }
	out->works = int32_t(plan->Sites().size());
	return out;
}
std::shared_ptr<const Sketch> DrawSketch(const MapChoices &choices, const Parallel &parallel, const MapProgress &progress)
{
	/* A wide map gives a low picture. A deep one stays in a square, or the window becomes too high. */
	static constexpr int WIDE = 720;
	return Drawn(choices, WIDE, std::clamp(choices.width > 0 ? WIDE * choices.depth / choices.width : WIDE, WIDE / 2, WIDE), false, parallel, progress);
}
std::shared_ptr<const Image> DrawLands(const Parallel &parallel, const MapProgress &progress)
{
	static constexpr int WIDE = 192, HIGH = 136;
	static constexpr uint32_t WORLDS[LANDS] = {5, 3, 4, 4, 6, 4, 7, 5, 7, 2}; // Those that show best what the land is.
	auto out = std::make_shared<Image>();
	out->wide = WIDE * LANDS; out->high = HIGH; out->key = 2;
	out->pixels.resize(size_t(out->wide) * HIGH);
	for (int i = 0; i < LANDS; i++) {
		MapChoices map = UsualMap();
		map.seed = WORLDS[i];
		UseLand(map, i);
		const std::shared_ptr<Sketch> one = Drawn(map, WIDE, HIGH, true, parallel, progress);
		if (!one) return nullptr;
		for (size_t y = 0; y < size_t(HIGH); y++) std::copy_n(one->image.pixels.begin() + long(y * WIDE), WIDE, out->pixels.begin() + long(y * size_t(out->wide) + size_t(i) * WIDE));
	}
	return out;
}

/* ---------------------------------------------------------------- Ready-made lands */

MapChoices UsualMap() { MapChoices c; c.names = NameStyle::England; return c; }

const std::array<Land, LANDS> &Lands()
{
	using M = MapChoices;
	static const std::array<Land, LANDS> ALL{{
		{"Green valleys", "Hills, rivers and a coast. Names from England", [](M &) {}},
		{"Low country", "Flat, with much water and many towns. Names from the Netherlands", [](M &c) { c.relief = Relief::Flat; c.sea = 30; c.rivers = c.lakes = c.wetlands = c.towns = Amount::Many; c.trees = Amount::Few; c.roughness = 20; c.names = NameStyle::Netherlands; }},
		{"River land", "Long rivers for ships between gentle hills. Names from France", [](M &c) { c.sea = 10; c.rivers = Amount::Many; c.variety = 50; c.roughness = 35; c.names = NameStyle::France; }},
		{"High valleys", "Tall mountains and no sea: railways need tunnels. Names from Austria", [](M &c) { c.relief = Relief::HighMountains; c.sea = 0; c.lakes = Amount::Many; c.roughness = 60; c.names = NameStyle::Austria; }},
		{"Fjords", "Deep water between snowy mountains. Names from Norway", [](M &c) { c.climate = Climate::North; c.relief = Relief::Mountains; c.sea = 40; c.roughness = 70; c.snow = 40; c.trees = Amount::Many; c.names = NameStyle::Norway; }},
		{"Northern lakes", "Flat snowy woods, full of lakes. Names from Finland", [](M &c) { c.climate = Climate::North; c.relief = Relief::Flat; c.sea = 5; c.lakes = c.wetlands = c.trees = Amount::Many; c.snow = 60; c.variety = 40; c.names = NameStyle::Finland; }},
		{"Dry coast", "Half of it is desert, with towns at the sea. Names from Spain", [](M &c) { c.climate = Climate::South; c.sea = 30; c.desert = 50; c.variety = 70; c.names = NameStyle::Spain; }},
		{"Great plains", "Wide and flat, with towns in groups: for long and fast lines. Names from America", [](M &c) { c.relief = Relief::Flat; c.sea = 5; c.variety = 25; c.spread = Spread::Groups; c.lakes = c.wetlands = c.trees = Amount::Few; c.names = NameStyle::America; }},
		{"Islands", "More sea than land: for ships and aircraft. Names from Indonesia", [](M &c) { c.climate = Climate::South; c.sea = 65; c.desert = 5; c.trees = c.industries = Amount::Many; c.names = NameStyle::Indonesia; }},
		{"Toy world", "Sweets, toys and colours. Names that we made up", [](M &c) { c.climate = Climate::Toy; c.variety = 80; c.names = NameStyle::Invented; }},
	}};
	return ALL;
}
void UseLand(MapChoices &map, int which)
{
	MapChoices next = UsualMap();
	next.seed = map.seed; next.width = map.width; next.depth = map.depth; next.first_year = map.first_year; next.picture = map.picture; next.town_wishes = map.town_wishes; next.site_wishes = map.site_wishes; next.empty = map.empty; next.rules = map.rules;
	Lands()[size_t(std::clamp(which, 0, LANDS - 1))].change(next);
	map = std::move(next);
}
int LandOf(const MapChoices &map)
{
	for (int i = 0; i < LANDS; i++) { MapChoices other = map; UseLand(other, i); if (KeyOf(other) == KeyOf(map)) return i; }
	return -1;
}

/* ---------------------------------------------------------------- A world as a text */

static const char LETTERS[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
static const char BEGIN[] = {'R', 'F', '-', 0};
static uint32_t SumOf(const uint8_t *from, size_t size) { uint32_t h = 2166136261u; for (size_t i = 0; i < size; i++) h = (h ^ from[i]) * 16777619u; return h ^ h >> 15; }

std::string TextOfWorld(const MapChoices &map)
{
	if (map.picture || !map.town_wishes.empty() || !map.site_wishes.empty()) return "";
	Saver s;
	s.bytes.push_back(uint8_t(SAVE_VERSION));
	s(map);
	const uint32_t sum = SumOf(s.bytes.data(), s.bytes.size());
	for (int i = 0; i < 3; i++) s.bytes.push_back(uint8_t(sum >> (8 * i)));
	std::string out = BEGIN;
	uint32_t held = 0;
	int bits = 0;
	for (const uint8_t b : s.bytes) { held = held << 8 | b; for (bits += 8; bits >= 6; bits -= 6) out += LETTERS[held >> (bits - 6) & 63]; }
	if (bits) out += LETTERS[held << (6 - bits) & 63];
	return out;
}
std::string ReadWorld(const std::string &text, MapChoices &out)
{
	static const char *const WRONG = "This is not the text of a world, or a part of it is missing.";
	/* Around it there may be words of a letter. */
	const size_t from = text.find(BEGIN);
	if (from == std::string::npos) return WRONG;
	std::vector<uint8_t> bytes;
	uint32_t held = 0;
	int bits = 0;
	for (size_t i = from + 3; i < text.size() && bytes.size() < 400; i++) {
		const char *at = std::find(LETTERS, LETTERS + 64, text[i]);
		if (at == LETTERS + 64) break;
		held = held << 6 | uint32_t(at - LETTERS);
		if ((bits += 6) >= 8) { bits -= 8; bytes.push_back(uint8_t(held >> bits)); }
	}
	if (bytes.size() < 8) return WRONG;
	const size_t end = bytes.size() - 3;
	const uint32_t sum = SumOf(bytes.data(), end);
	for (size_t i = 0; i < 3; i++) if (bytes[end + i] != uint8_t(sum >> (8 * i))) return WRONG;
	if (bytes[0] > SAVE_VERSION) return "This world comes from a newer version of Riverfold.";
	const std::vector<uint8_t> body(bytes.begin() + 1, bytes.begin() + long(end));
	Loader l(body);
	l.version = bytes[0]; l.longest = 1; l.strict = true;
	MapChoices map;
	l(map);
	if (!l.Good() || !l.AtEnd() || map.rules > MapChoices::RULES) return "This world needs an add-on or a version of Riverfold that is not here.";
	if (const std::string no = map.Problem(); !no.empty()) return no;
	out = std::move(map);
	return "";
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

namespace {
/** Real places first, then what we made up. */
struct Names { NameStyle style; const char *name; };
constexpr Names NAMES[] = {{NameStyle::England, "England"}, {NameStyle::Scotland, "Scotland"}, {NameStyle::Wales, "Wales"}, {NameStyle::Ireland, "Ireland"}, {NameStyle::Netherlands, "Netherlands"}, {NameStyle::Belgium, "Belgium"}, {NameStyle::Germany, "Germany"}, {NameStyle::Austria, "Austria"}, {NameStyle::Switzerland, "Switzerland"}, {NameStyle::France, "France"},
	{NameStyle::Spain, "Spain"}, {NameStyle::Catalonia, "Catalonia"}, {NameStyle::Portugal, "Portugal"}, {NameStyle::Italy, "Italy"}, {NameStyle::Norway, "Norway"}, {NameStyle::Sweden, "Sweden"}, {NameStyle::Denmark, "Denmark"}, {NameStyle::Finland, "Finland"}, {NameStyle::Poland, "Poland"}, {NameStyle::Czechia, "Czechia"}, {NameStyle::Slovakia, "Slovakia"}, {NameStyle::Hungary, "Hungary"}, {NameStyle::Romania, "Romania"}, {NameStyle::Turkey, "Turkey"},
	{NameStyle::America, "United States"}, {NameStyle::LatinAmerica, "Latin America"}, {NameStyle::Brazil, "Brazil"}, {NameStyle::Australia, "Australia"}, {NameStyle::Japan, "Japan"}, {NameStyle::Indonesia, "Indonesia"}, {NameStyle::Invented, "Invented"},
	{NameStyle::English, "English, made up"}, {NameStyle::Dutch, "Dutch, made up"}, {NameStyle::German, "German, made up"}, {NameStyle::French, "French, made up"}, {NameStyle::Nordic, "Nordic, made up"}, {NameStyle::Spanish, "Spanish, made up"}};
static_assert(std::size(NAMES) == size_t(NameStyle::COUNT));
}

/** Which of them. One more than the last: a list of an add-on. */
static int32_t NamesAt(NameStyle style) { int32_t i = 0; while (i < int32_t(std::size(NAMES)) && NAMES[i].style != style) i++; return i; }
static std::vector<const char *> NamesOf(NameStyle style) { std::vector<const char *> all; for (const Names &n : NAMES) all.push_back(n.name); if (style > NameStyle::COUNT) all.push_back("From an add-on"); return all; }
static void UseNames(MapChoices &c, int32_t v) { if (v >= 0 && v < int32_t(std::size(NAMES))) c.names = NAMES[v].style; }

/** The ten lands as a choice, for a list. The last one is what the player made of it. */
Knob LandKnob(const Shelf &shelf)
{
	std::vector<const char *> words;
	for (const Land &l : Lands()) words.push_back(l.name);
	words.push_back("Your own");
	const int now = LandOf(shelf.map);
	return MapKnob(shelf.map, 198, "Ready-made land", "All of the land and its names at once. What you choose below it changes that.", now < 0 ? LANDS : now, 0, std::move(words), [](MapChoices &c, int32_t v) { if (v < LANDS) UseLand(c, v); });
}

/** The choices on one page of that window. */
std::vector<Knob> KnobsOfNew(const Shelf &shelf, const Ask &ask)
{
	const MapChoices &m = shelf.map, usual = UsualMap();
	const int32_t tab = ask.tab;
	std::vector<Knob> all;
	auto add = [&](int32_t id, const char *name, const char *help, int32_t value, int32_t normal, std::vector<const char *> words, void (*change)(MapChoices &, int32_t)) -> Knob & { all.push_back(MapKnob(m, id, name, help, value, normal, std::move(words), change)); return all.back(); };
	const std::vector<Knob> rules = KnobsOf(nullptr, shelf.settings, shelf.towns, ask);
	auto rule = [&](int32_t id) { for (const Knob &k : rules) if (k.id == id) { all.push_back(k); all.back().why.clear(); } };
	auto exactly = [](Knob &k, int32_t most) { k.shown = Knob::Shown::Count; k.most = most; };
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
			exactly(add(224, "Towns, exactly", "As far as there is room. 0: the choice above.", m.town_number, 0, {}, [](MapChoices &c, int32_t v) { c.town_number = uint16_t(v); }), MapChoices::MOST_TOWNS);
			add(226, "Towns lie", "In groups, first lines are short.", int32_t(m.spread), int32_t(usual.spread), {"Everywhere", "In groups"}, [](MapChoices &c, int32_t v) { c.spread = Spread(v); });
			add(221, "Large towns", "How many of them are cities.", m.cities == 255 ? 0 : std::min<int32_t>(m.cities, 8) + 1, 0, {"What fits the map", "None", "1", "2", "3", "4", "5", "6", "7", "8"}, [](MapChoices &c, int32_t v) { c.cities = uint8_t(v ? v - 1 : 255); });
			add(222, "Names of places", "The country that they come from.", NamesAt(m.names), NamesAt(usual.names), NamesOf(m.names), UseNames);
			add(223, "Industries", "How many there are in the beginning.", int32_t(m.industries), int32_t(usual.industries), amounts, [](MapChoices &c, int32_t v) { c.industries = Amount(v); });
			exactly(add(225, "Industries, exactly", "As far as there is room. 0: the choice above.", m.site_number, 0, {}, [](MapChoices &c, int32_t v) { c.site_number = uint16_t(v); }), MapChoices::MOST_SITES);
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
	return all;
}

/** What most players choose, with a picture of each land. */
static void Quick(Sheet &s, const Shelf &shelf)
{
	const MapChoices &m = shelf.map;
	Part lands;
	lands.kind = Part::Kind::Buttons; lands.title = "Choose a land"; lands.side = Part::Side::Left;
	static const auto blank = std::make_shared<const Image>(Image{LANDS, 1, std::vector<uint32_t>(LANDS, 0xFFE9DFC6u), 3});
	lands.image = shelf.lands ? shelf.lands : blank;
	static const char *const SIGNS[] = {"Trees", "Canal", "River", "Heights", "Snow", "Winter", "Sun", "Track", "Ship", "Kites"}; // Until the pictures are ready.
	const int now = LandOf(m);
	for (int i = 0; i < LANDS; i++) {
		Act a;
		a.map = m; UseLand(*a.map, i); KeepTowns(*a.map, m);
		Button b = Press(40 + i, SIGNS[i], Lands()[size_t(i)].name, Lands()[size_t(i)].tip, a);
		b.pressed = now == i;
		if (shelf.lands && i != LANDS - 1) b.icon = ""; // From above only the toys look like another land.
		lands.buttons.push_back(std::move(b));
	}
	s.parts.push_back(std::move(lands));

	Part own;
	own.kind = Part::Kind::Buttons; own.title = "Make it your own"; own.side = Part::Side::Left;
	using Choice = std::pair<int32_t, std::string>;
	auto turn = [&](int32_t id, const char *icon, const char *name, const char *tip, std::vector<Choice> choices, int32_t value, void (*put)(MapChoices &, int32_t), const char *why = "") {
		Input in;
		in.need = Need::Pick; in.question = name;
		for (Choice &c : choices) { Option o; o.value = c.first; o.text = std::move(c.second); o.now = c.first == value; in.options.push_back(std::move(o)); }
		Button b = Press(id, icon, name, tip, in, [m, put](const Given &g) { Act a; a.map = m; put(*a.map, int32_t(g.number)); KeepTowns(*a.map, m); return a; });
		b.shape = Shape::Arrows;
		own.buttons.push_back(Grey(std::move(b), why));
	};
	/* A choice from the other pages that lies between these stands here as well. */
	auto amounts = [](const char *none, int32_t exactly) { std::vector<Choice> all{{0, none}, {1, "Few"}, {2, "Normal"}, {3, "Many"}}; if (exactly) all.push_back({4, "At most " + Count(exactly)}); return all; };
	const char *const picture = m.picture ? "The picture decides this." : "";
	std::vector<Choice> seas;
	for (int32_t v : {0, 5, 10, 20, 25, 30, 40, 50, 65, 80}) { if (m.sea < v && (seas.empty() || seas.back().first < m.sea)) seas.push_back({m.sea, ""}); seas.push_back({v, ""}); }
	if (m.sea > 80) seas.push_back({m.sea, ""});
	for (Choice &c : seas) c.second = c.first ? Count(c.first) + "% of the map" : "No sea";
	turn(50, "Water", "Sea", "About how much of the map is sea", seas, m.sea, [](MapChoices &c, int32_t v) { c.sea = uint8_t(v); }, picture);
	turn(51, "Heights", "Hills", "How high the land is", {{0, "Flat"}, {1, "Hills"}, {2, "Mountains"}, {3, "High mountains"}}, int32_t(m.relief), [](MapChoices &c, int32_t v) { c.relief = Relief(v); }, picture);
	turn(52, "Towns", "Towns", "How many there are in the beginning", amounts("None", m.town_number), m.town_number ? 4 : int32_t(m.towns), [](MapChoices &c, int32_t v) { if (v < 4) { c.towns = Amount(v); c.town_number = 0; } });
	turn(53, "Map", "Towns lie", "In groups the next town is near, with open land between the groups", {{0, "Everywhere"}, {1, "In groups"}}, int32_t(m.spread), [](MapChoices &c, int32_t v) { c.spread = Spread(v); });
	turn(54, "Industries", "Industries", "How many there are in the beginning", amounts("None", m.site_number), m.site_number ? 4 : int32_t(m.industries), [](MapChoices &c, int32_t v) { if (v < 4) { c.industries = Amount(v); c.site_number = 0; } });
	turn(55, "Trees", "Woods", "Woods, and trees between the fields", amounts("None", 0), int32_t(m.trees), [](MapChoices &c, int32_t v) { c.trees = Amount(v); });
	std::vector<Choice> sizes;
	for (int32_t km : SIZES) sizes.push_back({km, Count(km) + " by " + Count(km) + " km"});
	if (m.width != m.depth) sizes.push_back({0, Count(m.width) + " by " + Count(m.depth) + " km"});
	turn(56, "Ruler", "Size", "From west to east, and from south to north", sizes, m.width == m.depth ? m.width : 0, [](MapChoices &c, int32_t v) { if (v) c.width = c.depth = v; });
	static const char *const CLIMATES[] = {"Mild", "North", "South", "Toys"}, *const WEATHER[] = {"Spring", "Snow", "Sun", "Kites"};
	static const char *const ABOUT[] = {"Fields and woods, with a little snow in winter", "Snow on the hills, and other industries", "Desert and rainforest, and other industries", "A land of toys, with sweets to carry"};
	for (int i = 0; i < 4; i++) { Act a; a.map = m; a.map->climate = Climate(i); Button b = Press(60 + i, WEATHER[i], CLIMATES[i], ABOUT[i], a); b.pressed = int(m.climate) == i; own.buttons.push_back(std::move(b)); }
	Input names;
	names.need = Need::Pick; names.question = "The country that towns have their names from";
	const std::vector<const char *> words = NamesOf(m.names);
	const int32_t named = NamesAt(m.names);
	for (int32_t i = 0; i < int32_t(words.size()); i++) { Option o; o.value = i; o.text = words[size_t(i)]; o.now = i == named; names.options.push_back(std::move(o)); }
	own.buttons.push_back(Press(64, "Sign", words[size_t(named)], "The country that towns have their names from", names, [m](const Given &g) { Act a; a.map = m; UseNames(*a.map, int32_t(g.number)); return a; }));
	s.parts.push_back(std::move(own));
}

Sheet MakeNewGame(const Shelf &shelf, const Ask &given)
{
	Ask ask = given;
	ask.tab = std::clamp(ask.tab, 0, 4);
	const MapChoices &m = shelf.map;
	Sheet s;
	s.title = "New game"; s.icon = "Map";
	const std::string wrong = m.Problem();
	const bool ready = shelf.sketch && shelf.sketch->key == KeyOf(m);

	Part tabs;
	tabs.kind = Part::Kind::Buttons;
	static const char *const NAMES[] = {"Your world", "Land", "Nature", "Towns and industries", "Game and rivals"}, *const ICONS[] = {"Map", "Heights", "Water", "Towns", "Rivals"};
	static const char *const TIPS[] = {"What matters most", "Size, hills and climate", "Sea, rivers, lakes and woods", "How many there are, and how towns grow", "Years, money, and companies of the computer"};
	for (int i = 0; i < 5; i++) { Ask then = ask; then.tab = i; then.from = 0; Button b = Press(10 + i, ICONS[i], NAMES[i], TIPS[i], Go(then)); b.pressed = ask.tab == i; b.shape = Shape::Tab; tabs.buttons.push_back(b); }
	s.parts.push_back(tabs);

	Part view;
	view.kind = Part::Kind::View; view.side = Part::Side::Right;
	if (shelf.sketch) { view.image = std::shared_ptr<const Image>(shelf.sketch, &shelf.sketch->image); view.marks = shelf.sketch->names; }
	else { static const auto empty = std::make_shared<const Image>(Image{24, 24, std::vector<uint32_t>(24 * 24, 0xFFE9DFC6u), 1}); view.image = empty; }
	s.parts.push_back(view);
	Part about;
	about.side = Part::Side::Right;
	if (!wrong.empty()) about.rows.push_back(Sentence(wrong, Tone::Bad));
	else {
		/* The old numbers stay until the new ones are there, so that nothing jumps. */
		about.kind = Part::Kind::Facts;
		const Sketch none, &k = shelf.sketch ? *shelf.sketch : none;
		auto fact = [&](const char *icon, const char *name, const std::string &value, const char *tip, Tone tone = Tone::Normal) { Row r; Cell a = Say(name), b = Say(ready ? value : "...", ready ? tone : Tone::Dim); a.icon = icon; a.tip = tip; r.key = about.rows.size() + 1; r.cells = {a, b}; about.rows.push_back(std::move(r)); };
		fact("Towns", "Towns", Count(k.towns) + ", with " + Count(k.people) + " people", "In the beginning. They grow with good transport");
		fact("Industries", "Industries", Count(k.works), "In the beginning");
		fact("Ruler", "To the next larger town", k.apart > 0 ? Count(int64_t(k.apart / 1000)) + "." + std::to_string(int(k.apart / 100) % 10) + " km" : "There are no two", "For half of the towns with more than 800 people. Near ones make the first line easy and cheap", k.apart > 0 && k.apart < 2600 ? Tone::Good : Tone::Normal);
		fact("Heights", "Highest point", Count(int64_t(std::max(0.0, k.highest))) + " m, and " + Percent(k.water) + " is water", "Ground that is high is often steep");
	}
	s.parts.push_back(about);
	if (ready && shelf.sketch->missed > 0) {
		Part missed;
		missed.side = Part::Side::Right;
		const Sketch &k = *shelf.sketch;
		missed.rows.push_back(Sentence(Count(k.missed) + " " + (k.missed == 1 ? "town" : "towns") + " of your list cannot be there, because of water, the edge or another town: " + k.missing + ".", Tone::Warning));
		s.parts.push_back(missed);
	}
	/* The game with the largest map took 5 GB at most, an old full world takes nearly one more, and Windows needs its share: Docs/quality.md. */
	if (wrong.empty() && shelf.memory > 0 && shelf.memory < 11 && m.width * m.depth > 256) {
		Part warning;
		warning.side = Part::Side::Right;
		warning.rows.push_back(Sentence("This computer has " + Count(int64_t(shelf.memory + 0.5)) + " GB of memory. That is little for so large a map: the game may become slow after many years. Up to 16 by 16 km is safer.", Tone::Warning));
		s.parts.push_back(warning);
	}

	Part go;
	go.kind = Part::Kind::Buttons; go.side = Part::Side::Right;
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
	Act copy;
	{ MapChoices whole = m; whole.first_year = shelf.settings[Setting::FirstYear]; copy.copy = TextOfWorld(whole); }
	go.buttons.push_back(Grey(Press(8, "Copy", "Share", "Copy a short text for a friend. With it they get this same land, and choose their own rules", copy), copy.copy.empty() ? "A picture does not fit in so short a text." : ""));
	Input text;
	text.need = Need::Text; text.question = "Paste the text of a world that a friend shared"; text.filled = true;
	go.buttons.push_back(Press(9, "Load", "From a friend", "Make the land that a friend shared with you as a text", text, [ask](const Given &g) {
		Act a;
		MapChoices map;
		if (const std::string no = ReadWorld(g.text, map); !no.empty()) { a.run = [no] { return no; }; return a; }
		a.commands = {By(ask, EconomyCommand{ChangeSetting{Setting::FirstYear, map.first_year}})};
		a.map = std::move(map);
		return a;
	}));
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
	Button towns = Press(15, "Towns", m.town_wishes.empty() ? "Real towns" : "Other towns", "Put towns at their real places in the picture, from a list that you wrote", names, [m](const Given &g) {
		Act a;
		MapChoices with = m;
		if (const std::string no = UseTowns(with, g.text); !no.empty()) a.run = [no] { return no; }; else a.map = std::move(with);
		return a;
	});
	towns.pressed = !m.town_wishes.empty();
	go.buttons.push_back(Grey(std::move(towns), m.picture ? "" : "First choose a picture of heights."));
	if (!m.town_wishes.empty()) { Act made; made.map = m; made.map->town_wishes.clear(); made.map->towns = UsualMap().towns; go.buttons.push_back(Press(16, "Bin", "Without the list", "The game chooses the towns again", made)); }
	s.parts.push_back(go);

	if (!ask.tab) Quick(s, shelf);

	/* Measured with whole lines, see Docs/economy.md. The setting itself is under "All rules". */
	struct Pace { const char *icon, *name, *tip; int32_t costs; };
	static constexpr Pace PACES[] = {{"Play", "Normal", "A good railway earns its price back in about 3 to 5 years", 100}, {"Clock", "Slow", "Everything costs two thirds more, so it takes longer until a line earns its price back", 165}, {"Clock", "Very slow", "Everything costs three times as much. Each line has to be planned well", 300}};
	Part pace;
	pace.kind = Part::Kind::Buttons; pace.title = "Pace of building"; pace.side = Part::Side::Left;
	for (int i = 0; i < 3; i++) {
		Button b = Press(20 + i, PACES[i].icon, PACES[i].name, PACES[i].tip, Send(ask, {By(ask, EconomyCommand{ChangeSetting{Setting::BuildingCosts, PACES[i].costs}})}));
		b.pressed = shelf.settings[Setting::BuildingCosts] == PACES[i].costs;
		pace.buttons.push_back(b);
	}
	if (ask.tab % 4 == 0) s.parts.push_back(std::move(pace));
	Part works;
	works.kind = Part::Kind::Buttons; works.title = "What industries take"; works.side = Part::Side::Left;
	for (int real = 0; real < 2; real++) {
		Button b = Press(24 + real, real ? "Industries" : "Goods", real ? "Real stocks" : "Take everything", real ? "Harder: a works needs all its supplies together, and takes no more when its stores are full" : "A works always takes and pays what you bring, and makes something of each supply by itself", Send(ask, {By(ask, EconomyCommand{ChangeSetting{Setting::RealStocks, real}})}));
		b.pressed = shelf.settings[Setting::RealStocks] == real;
		works.buttons.push_back(b);
	}
	if (ask.tab % 4 == 0) s.parts.push_back(std::move(works));
	if (!ask.tab) return s;

	Ask page = ask;
	page.tab--;
	const std::vector<Knob> all = KnobsOfNew(shelf, page);
	Part list = KnobTable();
	list.side = Part::Side::Left;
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
