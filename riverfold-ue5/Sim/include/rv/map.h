// Riverfold: new maps. The choices of a player become a whole landscape with water, towns and places for industries.
// The same choices give the same map on every computer. See Docs/maps.md.
#pragma once
#include "rv/terrain.h"
#include "rv/safe.h"
#include <map>
#include <string>

namespace rv {

enum class Relief : uint8_t { Flat, Hilly, Mountains, HighMountains, COUNT };
enum class Climate : uint8_t { Mild, North, South, Toy, COUNT };
enum class Amount : uint8_t { None, Few, Normal, Many, COUNT };
/** How towns lie on the map: everywhere, or in groups with open land between them. */
enum class Spread : uint8_t { Even, Groups, COUNT };
/** The first seven are made up from our own syllables. From England on they are names of real places there, from GeoNames: see place_names.inl. */
enum class NameStyle : uint8_t {
	English, Dutch, German, French, Nordic, Spanish, Invented,
	England, Wales, Scotland, Ireland, Netherlands, Belgium, Germany, Austria, Switzerland, France, Spain, Catalonia, Portugal, Italy, Norway, Sweden, Denmark, Finland, Poland, Czechia, Slovakia, Hungary, Romania, Turkey, America, LatinAmerica, Brazil, Australia, Japan, Indonesia, COUNT
};
template <> uint64_t Beyond<NameStyle>(); ///< Add-ons bring more, from COUNT + 1. See Catalog::names.

/** Heights from a picture: 0 is dark, 65535 is light. The first row is the north side (largest y), and the first point of a row is in the west (largest x). */
struct HeightPicture {
	int width = 0, height = 0;
	std::vector<uint16_t> grey;
	int32_t highest = 400;    ///< Metres of the lightest grey.
	uint16_t sea_level = 0;   ///< Darker than this is sea.
	uint8_t turns = 0;        ///< Quarter turns to the left.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.width, s.height, s.grey, s.highest, s.sea_level, s.turns); }
};

/** A town that must be on the map. */
struct TownWish {
	std::string name;         ///< Empty: choose one.
	int32_t x = 0, y = 0;     ///< Metres.
	int32_t people = 500;
	template <class S, class A> static void Fields(S &s, A &a) { a(s.name, s.x, s.y, s.people); }
};

/** What an industry needs from its place. The industries themselves are made elsewhere. */
enum class Use : uint8_t {
	Mine,       ///< In hills or at the foot of a mountain.
	Quarry,     ///< On rocky slopes.
	Wells,      ///< In quiet land far from the middle of the map; in the desert in the south.
	Farm,       ///< Flat fertile land, with fields around it.
	Plantation, ///< Like a farm, in warm and wet land.
	Forest,     ///< In real woods.
	Works,      ///< Level ground, not far from a town.
	Waterside,  ///< Level ground beside deep water: refinery, port.
	Power,      ///< Beside a river or lake, away from houses.
	Offshore,   ///< In the sea: oil, fishing grounds.
	COUNT
};
struct Site {
	Use use; Vec2 p; double radius;
	template <class S, class A> static void Fields(S &s, A &a) { a(s.use, s.p.x, s.p.y, s.radius); }
}; ///< Farms: how far the fields go. Forests: how far the woods go.

struct MapChoices {
	static constexpr uint8_t EAST = 1, WEST = 2, SOUTH = 4, NORTH = 8, ANY_SIDES = 16; ///< East is where x is small: see rv::EAST. The numbers stand in saved games.
	uint32_t seed = 1;             ///< The number for chance.
	int32_t width = 8, depth = 8;  ///< Kilometres from west to east and from south to north: 2, 4, 8, 16 or 32.
	Relief relief = Relief::Hilly;
	uint8_t roughness = 50;        ///< 0 to 100.
	uint8_t variety = 60;          ///< 0 to 100: how different the regions are.
	uint8_t sea = 25;              ///< 0 to 100: about how much of the map is sea.
	uint8_t sea_sides = ANY_SIDES; ///< Sides with sea. ANY_SIDES: chance chooses.
	Amount rivers = Amount::Normal, lakes = Amount::Normal, wetlands = Amount::Normal;
	Amount towns = Amount::Normal, industries = Amount::Normal, trees = Amount::Normal;
	uint8_t cities = 255;          ///< How many towns are large. 255: what fits the size of the map.
	Spread spread = Spread::Even;
	static constexpr int MOST_TOWNS = 400, MOST_SITES = 800; ///< More take too long to find a place for.
	uint16_t town_number = 0, site_number = 0; ///< As many as there is room for, up to this number, instead of `towns` and `industries`. 0: those decide.
	Climate climate = Climate::Mild;
	uint8_t snow = 35;             ///< North: percent of the land with snow.
	uint8_t desert = 35;           ///< South: percent of the land that is desert.
	NameStyle names = NameStyle::English;
	int32_t first_year = 1930;
	std::shared_ptr<const HeightPicture> picture; ///< Takes the place of the made land.
	std::vector<TownWish> town_wishes;
	std::vector<Site> site_wishes; ///< Places that must be there, unless they lie in the wrong element.
	bool empty = false;            ///< Flat land without towns, water and industries, for builders.
	static constexpr uint8_t RULES = 9;
	uint8_t rules = RULES;         ///< How the land is made, so that older saved games find the same land. 1: the sea stays shallow far from the coast. 2: there are no landmarks. 3: no towns are put in snow or desert on purpose. 4: those in the snow only stand above the mean snow line. 5: west and east are changed. 6: flat worlds have no mines, few woods and spotted snow, and all coasts are equally smooth. 7: with much sea no industry looks for the coast.

	std::string Problem() const;   ///< Why these choices cannot be used, for the player. Empty if they can.
	/** The picture is saved apart. */
	template <class S, class A> static void Fields(S &s, A &a)
	{
		a(s.seed, s.width, s.depth, s.relief, s.roughness, s.variety, s.sea, s.sea_sides, s.rivers, s.lakes, s.wetlands, s.towns, s.industries, s.trees);
		a(s.cities, s.climate, s.snow, s.desert, s.names, s.first_year, s.town_wishes, s.site_wishes, s.empty);
		a.Since(2, s.rules);
		a.Since(18, s.spread); a.Since(18, s.town_number); a.Since(18, s.site_number);
	}
};

/** What covers the land, each from 0 to 1. */
struct Ground { float forest, farm, sand, town, rock, marsh, snow, desert, jungle; };

/** What building costs on this ground, compared with grass. */
double GroundCost(const Ground &ground);

/** What somebody painted on the ground in Creative. Green: in the south a rainforest. */
enum class GroundPaint : uint8_t { AsMade, Green, Desert, Rock, COUNT };
struct Painted {
	static constexpr int CELL = 8, SIDE = 64, SQUARES = 128, HALF = SIDE * SQUARES / 2; ///< Metres, cells in a square, squares beside each other, and cells from the edge to the middle of the largest map.
	using Square = std::array<uint8_t, SIDE * SIDE>;
	std::map<int32_t, std::shared_ptr<const Square>> squares;
	struct Change { int32_t cell; uint8_t before, after; };
	uint8_t At(int i, int j) const;
	/** Gives these cells another colour. */
	static std::shared_ptr<const Painted> With(const Painted *old, const std::vector<Change> &cells);
	void Save(Saver &s) const;
	bool Load(Loader &l);
};

struct RiverPoint { Vec3 p; float width; bool lake; }; ///< z is the water. In a lake the river has no bed of its own.
struct River {
	std::vector<RiverPoint> points; ///< From the spring down. The water never rises.
	int into = -1;                  ///< The river that it joins, or -1: the sea, or beyond the edge.
	bool to_sea = false;
};
struct WaterShape {
	std::vector<Vec3> points;
	std::vector<Vec2> flow;         ///< How fast the water moves, in metres a second.
	std::vector<uint32_t> indices;  ///< Triangles turn from x to y, seen from above.
};
struct Lake { double level; Vec2 low, high; int cells; }; ///< low and high are the corners of the area around it.

struct TownPlace {
	enum class Size : uint8_t { Hamlet, Village, Town, City };
	Vec2 p;
	double radius;       ///< About how far the houses go.
	int32_t people;
	Size size;
	std::string name;
	bool river, coast;
};

/** Things that stand in the landscape. Those of add-ons come after COUNT. New kinds only at the end. */
enum class LandmarkKind : uint8_t { Lighthouse, Transmitter, COUNT };
/** Where the map maker puts an object of an add-on. The built-in ones have rules of their own. */
enum class MarkPlace : uint8_t { Anywhere, Shore, Hills, Flat, Woods, COUNT };
struct MarkSpec {
	const char *name = "";
	int32_t from = 0, until = 9999;  ///< Years in which it can be placed. What the map maker puts down was always there.
	int64_t price = 0;               ///< Cents for placing it. Removing costs a tenth.
	int32_t height = 10, room = 9;   ///< Metres. Room: from the middle to the edge of its level ground.
	MarkPlace place = MarkPlace::Anywhere;
	uint8_t climates = 15;           ///< Bits, in the order of Climate.
	int32_t many = 0;                ///< In 100 square kilometres of a new map, besides those with rules of their own.
	bool build = false, remove = false; ///< Whether every company may do that. In Creative anybody may.
};
const MarkSpec &SpecOf(LandmarkKind kind);
template <> uint64_t Beyond<LandmarkKind>(); ///< In addon.cpp.
struct Lands;
struct Landmark {
	static constexpr double ROUND = 9;  ///< Metres of level ground around the middle of the built-in ones. For others: Round().
	static constexpr int MOST_ROOM = 25;
	LandmarkKind kind = LandmarkKind::Lighthouse;
	Vec2 p{};
	double turn = 0;     ///< Where its door looks: a lighthouse away from the sea.
	double height = 0;   ///< Metres above the ground.
	uint32_t seed = 0;   ///< For what only the picture shows, and the rhythm of its light.
	std::string name;
	uint32_t id = 0;     ///< 0: the map maker put it here. The others: see Lands::marks.
	uint8_t company = 0; ///< Who placed it. 0: it belongs to nobody.
	double z = 0;        ///< Height of its ground. Only when it has a number.
	double Round() const { return SpecOf(this->kind).room; } ///< Everything has to stay outside.
	static constexpr int CELL = 256, CELLS = 256;
	static int32_t CellOf(Vec2 p) { return std::clamp(int(std::floor(p.y / CELL)) + CELLS / 2, 0, CELLS - 1) * CELLS + std::clamp(int(std::floor(p.x / CELL)) + CELLS / 2, 0, CELLS - 1); }
	template <class S, class A> static void Fields(S &s, A &a) { a(s.kind, s.p.x, s.p.y, s.turn, s.height, s.seed, s.name, s.id, s.company, s.z); }
	/** How bright its light is now, from 0 to 1, for somebody in the direction @p towards from it. In the dark only: see Sky. */
	double Light(Vec2 towards, double seconds) const;
	double Beam(double seconds) const; ///< Lighthouse: the direction of its first beam. The second one looks the other way.
};

/** Called with the name of a step and how much is done, from 0 to 1. Give false to stop. */
using MapProgress = SafeFunction<bool(const char *step, double done)>;

/** A finished map. It never changes, so every thread can read it. */
class MapPlan {
public:
	static constexpr int CELL = 32;           ///< Metres between the points of the grid.
	static constexpr double NO_WATER = -1e9;

	/** Makes a map. Gives nothing if progress stopped it. The choices must have no Problem(). */
	static std::shared_ptr<const MapPlan> Make(const MapChoices &choices, const Parallel &parallel, const MapProgress &progress = {});

	void Corners(int x, int y, double *out) const; ///< Exactly Height() at the corners of a square metre: (x, y), (x + 1, y), (x, y + 1) and (x + 1, y + 1). In half the time.
	double Height(double x, double y) const;  ///< The land, anywhere. Beyond the map it goes on as scenery.
	void Heights(int x0, int y0, int size, float *out) const; ///< A square of whole metres, row by row: exactly the same as Height, but quicker.
	/** Height of the river, lake or sea here, or NO_WATER. */
	double Water(double x, double y) const { return this->Water(x, y, this->Height(x, y)); }
	double Water(double x, double y, double ground) const; ///< The same, where a player has changed the land.
	bool MayBeWet(double x0, double y0, double size) const; ///< Quick: whether a river or lake can be in this square. The sea does not count.
	/** Rivers and lakes of a square as triangles, for the picture. Each triangle belongs to one square of a tiling. The sea is not in it. */
	WaterShape WaterIn(double x0, double y0, double size) const;
	Ground GroundAt(double x, double y, double height) const;
	/** What is painted over the ground, or null. The only thing of a map that changes: World::PaintGround does it, between steps. */
	std::shared_ptr<const Painted> Repainted() const { return this->any_paint.load() ? this->paint.load(std::memory_order_acquire) : nullptr; }
	void Repaint(std::shared_ptr<const Painted> now) const { const bool any = now && !now->squares.empty(); if (!any) { now = nullptr; this->any_paint = false; } this->paint.exchange(std::move(now), std::memory_order_acq_rel); if (any) this->any_paint = true; }
	/** Snow with the time of the year: @p winter is 1 in the middle of the winter and -1 in the middle of the summer. Only for the picture. */
	double SnowAt(double x, double y, double height, double winter, double low = 0) const; ///< Low: from 0 to 1, how far the low land gets snow too in the winter.
	/** The height where the snow begins here, without its small patches. Above it by one SnowRange() everything is white. 1e9: this map has no snow line. */
	double SnowFrom(double x, double y, double winter = 0, double low = 0) const;
	double SnowRange() const;
	/** For the rules: snow lies here for most of the year. Towns there need food. */
	bool InSnow(Vec2 p) const { return this->Height(p.x, p.y) > this->SnowFrom(p.x, p.y); }
	double RiverDistance(double x, double y) const; ///< To the nearest river, at most 1,500 m.
	double Slope(double x, double y) const;   ///< Of the land around here, without small bumps. 0.1 is 10%.
	bool Inside(double x, double y, double margin = 0) const { return std::abs(x) <= this->half.x - margin && std::abs(y) <= this->half.y - margin; }

	/** How good a place is, from 0 (impossible) to 1. Also for industries that open during the game. */
	double Suits(Use use, Vec2 p) const;
	/** Looks for a good free place, at least @p apart metres from the others of the same use. False if there is none. */
	bool FindSite(Use use, double apart, const std::vector<Site> &others, Random &random, Site &out, bool coast = false) const; ///< Coast: rather where a dock can stand close by.

	const MapChoices &Choices() const { return this->choices; }
	Vec2 Half() const { return this->half; }  ///< The map runs from -half to half.
	static constexpr double EDGE = 1000;      ///< So far beyond the map the heights still go on by themselves, in metres.
	static constexpr double ONLY_SEA = 14000;     ///< From here on, so far beyond the map, Outland is only sea. The picture must go on at least that far.
	/** For the picture only: the height beyond the edge too, where the map has no land. In the map the same as Height. */
	double Outland(double x, double y) const;
	const std::vector<River> &Rivers() const { return this->rivers; }
	const std::vector<Lake> &Lakes() const { return this->lakes; }
	const std::vector<TownPlace> &Towns() const { return this->towns; }
	const std::vector<Site> &Sites() const { return this->sites; }
	const std::vector<Landmark> &Landmarks() const { return this->landmarks; } ///< As the map was made. For what stands there now: MarksIn().
	const Landmark *LandmarkAt(Vec2 p, double room, const Lands *lands = nullptr) const; ///< One that stands closer than this, or null. Lands: leaves out those that are gone by now.
	const std::vector<std::pair<int32_t, uint32_t>> &LandmarkCells() const { return this->landmark_cells; } ///< Landmark::CellOf() and the place in Landmarks(), in order.
	const std::vector<TownWish> &MissedTowns() const { return this->missed; } ///< Wishes that stood in water or outside the map.
	double Highest() const { return this->highest; }
	double SnowLine() const { return this->snow_line; }
	uint64_t Digest() const;

	/** The land between two corners from above, 3 bytes (red, green, blue) for each point, north at the top. Dots show towns and places. */
	std::vector<uint8_t> Picture(Vec2 low, Vec2 high, int width, int height, const Parallel &parallel, bool dots = true) const;
	std::vector<uint8_t> Picture(int width, int height, const Parallel &parallel, bool dots = true) const { return this->Picture(this->half * -1, this->half, width, height, parallel, dots); }
	/** The heights as a picture that can be loaded again. */
	HeightPicture Heights(int width, int height, const Parallel &parallel) const;

private:
	friend class MapMaker;
	struct Reach { Vec2 a, b; float za, zb, wa, wb; bool lake_a, lake_b; float quiet_a, quiet_b; }; ///< A piece of river.
	struct Around { Vec2 at; int i, j; double u, v; };

	double Land(double x, double y) const;
	Vec2 Mirror(Vec2 p) const;
	double LakeAt(double x, double y) const;
	double Shaped(double x, double y, double z) const;
	double Spline(const std::vector<float> &grid, double x, double y) const;
	double Between(const std::vector<float> &grid, double x, double y) const;
	const TownPlace *TownNear(double x, double y, double &share) const;

	MapChoices choices;
	Vec2 half, corner;               ///< corner: the first point of the grid, beyond the edge of the map.
	int w = 0, h = 0;
	std::vector<float> height;       ///< Without small bumps and river beds.
	std::vector<float> bumps;        ///< How large the small bumps are, in metres.
	std::vector<float> river_away;   ///< Metres to the nearest river, at most 1,500.
	std::vector<float> shore;        ///< Metres to the sea or a lake, at most 200.
	std::vector<float> wet;          ///< From 0 (dry) to 1.
	std::vector<float> dry;          ///< Larger than 0 in a desert, only in the south.
	double dry_scale = 1, dry_limit = 0; ///< How `dry` was made, to go on beyond the edge.
	uint32_t ground_seed = 0;        ///< The same for `wet` and `dry`.
	std::vector<int32_t> lake_of;    ///< Number of the lake, or -1.
	std::vector<Lake> lakes;
	std::vector<River> rivers;
	std::vector<Reach> reaches;
	int bw = 0, bh = 0;              ///< Squares of 64 m, each with the pieces of river that shape it.
	std::vector<uint32_t> bucket_start, bucket;
	std::vector<TownPlace> towns;
	std::vector<Site> sites;
	std::vector<Landmark> landmarks;
	std::vector<std::pair<int32_t, uint32_t>> landmark_cells;
	std::vector<TownWish> missed;
	int pw = 0, ph = 0;              ///< Squares of 512 m, each with the towns and fields that touch it.
	std::vector<std::vector<uint16_t>> town_near, site_near;
	double highest = 0, snow_line = 1e9;
	mutable Slot<std::shared_ptr<const Painted>> paint;
	mutable std::atomic<bool> any_paint = false; ///< Asking this takes no time.
};

/** The first map, made to teach the first line: grain from the farm to the mill. */
struct FirstMap {
	MapChoices choices;
	Vec2 middle;                     ///< Of the area of about 2 x 2 km where it begins.
	Vec2 town, farm, mill, port;     ///< The port lies in the opposite corner.
};
FirstMap TheRiverBend();

/** A new name for a town. @p used holds all names so far. @p city Of real places, one of the largest. */
std::string TownName(NameStyle style, bool river, bool coast, bool hill, bool city, Random &random, const std::vector<std::string> &used);
/** Reads lines like "Name, x, y, people", in metres from the middle of the map. False with the number of the wrong line. */
bool ReadTowns(const std::string &text, std::vector<TownWish> &out, int &wrong_line);

} // namespace rv
