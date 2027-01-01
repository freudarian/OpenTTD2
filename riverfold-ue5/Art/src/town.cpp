// Riverfold: rules that put the buildings of a town together. This runs in the game, and is safe on any thread.
#include "rvart/great.h"
#include "rvart/adobe.h"
#include "rvart/local.h"
#include "rvart/build.h"
#include "rvart/yard.h"
#include "rvart/harbour.h"
#include "rvart/head.h"
#include "rvart/roadside.h"
#include "rvart/station.h"
#include "rvart/industry.h"
#include "rvart/safe.h"
#include <algorithm>

namespace rv::art {

namespace {

enum Wall : int { Plaster, Brick, Ashlar, Modern, Curtain };
constexpr int Blank = 0, Window = 1, Tall = 2, Balcony = 3; // Bays of the upper floors.
enum class Top : uint8_t { Mansard, Flat, Tower, Plain, None };

constexpr int Upper(int finish, int bay) { return finish == Curtain ? piece::GLASS_WALL : finish == Modern ? piece::MODERN_WALL + bay : piece::CITY_WALL + finish * 4 + bay; }
constexpr int Ground(int finish, int bay) { return finish == Curtain ? (bay == 2 ? piece::GLASS_DOOR : piece::GLASS_BASE) : finish == Modern ? piece::MODERN_BASE + bay : piece::BASE_BLANK + bay; }

/** Part of a building with straight walls. */
constexpr double DESERT_BASE = 3.2;
constexpr int WAVE_YEAR = 2010; ///< New stations get a roof like a wave since then.
struct Block {
	double x0, x1, y0, y1;
	int floors;               ///< With the ground floor.
	int finish;
	V3 tint;
	Top top = Top::Mansard;
	bool closed[4] = {};      ///< Sides that stand against something: no windows, and no roof edge.
	bool joined[4] = {};      ///< Closed, against something higher: its roof ends there without a wall of its own.
	bool turret[4] = {};      ///< Round tower on the corner after a side.
	double z = 0;             ///< Of its ground floor.
	double round = 0;         ///< Radius of its corners. Only for glass.
	bool odd = false;         ///< Its front has a middle.
	bool upper = false;       ///< It stands on another block: its lowest floor is a floor like the others.
	SafeFunction<int(int side, int floor, int i, int count)> pick = {}; ///< Which piece, or -1 for none.
	V3 second{1, 1, 1};       ///< Another tone, where `pattern` says so.
	V3 slate{1, 1, 1};        ///< Of a steep roof.
	double base = CITY_BASE;  ///< Height of the ground floor.
	int pattern = 0;          ///< 0 none, 1 every third floor, 2 a stripe in the middle, 3 the two highest floors, 4 both outer bays.
	/** The colour of a bay above the ground floor. `i` -1: a corner. */
	V3 Tone(int floor, int i, int count) const
	{
		const bool other = this->pattern == 1 ? floor % 3 == 2 : this->pattern == 2 ? i >= 0 && count > 2 && i == count / 2 : this->pattern == 3 ? this->floors > 4 && floor >= this->floors - 2 : this->pattern == 4 && (i < 0 || (count > 3 && (i == 0 || i == count - 1)));
		return other ? this->second : this->tint;
	}
	double High() const { return this->z + this->Level(this->floors); }
	double Level(int floor) const { return this->upper ? floor * CITY_FLOOR : floor == 0 ? 0 : this->base + (floor - 1) * CITY_FLOOR; } ///< Of a floor above the lowest one.
};

/** Which body belongs to a kind that BuildHouse makes. */
Body BodyOf(Town kind, Clime clime)
{
	/* Homes of the north and of the toy world look different. They fit on the same plots. */
	if (clime == Clime::Cold) switch (kind) {
		case Town::Cottage: case Town::GardenHouse: return Body::Cabin;
		case Town::GableHouse: return Body::Loft;
		case Town::WingHouse: case Town::Villa: return Body::Lodge;
		default: break;
	}
	if (clime == Clime::Toy) switch (kind) {
		case Town::Cottage: case Town::GardenHouse: return Body::ToyCake;
		case Town::GableHouse: case Town::Merchant: return Body::ToyTower;
		case Town::WingHouse: case Town::Villa: return Body::ToyBlocks;
		default: break;
	}
	Body body = Body::Corner;
	switch (kind) {
		case Town::GableHouse: body = Body::Gable; break;
		case Town::Cottage: body = Body::Cottage; break;
		case Town::Merchant: body = Body::Merchant; break;
		case Town::Farmhouse: body = Body::Farm; break;
		case Town::WorkersRow: body = Body::Row; break;
		case Town::Villa: body = Body::Villa; break;
		case Town::GardenHouse: body = Body::Twin; break;
		case Town::Workshop: body = Body::Workshop; break;
		case Town::Shop: body = Body::Shop; break;
		case Town::Inn: body = Body::Inn; break;
		case Town::Chapel: body = Body::Chapel; break;
		case Town::Church: body = Body::Church; break;
		case Town::School: body = Body::School; break;
		default: break;
	}
	return body;
}

/** 0: built until 1920, with timber, towers and mansards. 1: until 1960, brick and plain lines. 2: after that. A part of the shops is always built in the old way. */
int PeriodOf(const TownArt &art)
{
	if (!art.periods || art.year < 1920 || (art.kind != (art.clime == Clime::Toy ? Town::Offices : Town::Shop) && art.kind != Town::TownFlats && art.kind != Town::Offices)) return 0;
	const int period = art.year < 1960 ? 1 : 2;
	if (art.kind == Town::Shop && Random(art.seed ^ 0x5E0D).Chance(period == 1 ? .4 : .3)) return 0;
	return period;
}

/** The same for homes, which follow it in the mild world only: the other worlds have homes of their own. */
int HomePeriodOf(const TownArt &art)
{
	if (!art.periods || art.year < 1920 || art.clime != Clime::Mild) return 0;
	switch (art.kind) {
		case Town::GableHouse: case Town::Cottage: case Town::WorkersRow: case Town::Villa: case Town::GardenHouse: case Town::WingHouse: case Town::Merchant: case Town::Inn: case Town::Workshop: return art.year < 1960 ? 1 : 2;
		default: return 0;
	}
}

/** Homes with a flat roof, large windows and a terrace. Half of the others of their time keep a tiled roof, so that streets stay warm; nobody builds a villa with a tower any more. */
bool FlatHome(const TownArt &art)
{
	return HomePeriodOf(art) == 2 && art.kind != Town::Merchant && art.kind != Town::Inn && art.kind != Town::Workshop && (art.kind == Town::Villa || Random(art.seed ^ 0xF1A7).Chance(.5));
}

/** Homes of the cold, the desert and the rainforest world. 1: since 1950, 2: since 1985, 0: the old ones, which a part of the people still builds. */
int WorldPeriodOf(const TownArt &art)
{
	if (!art.periods || art.year < 1950 || (art.clime != Clime::Cold && art.clime != Clime::Hot)) return 0;
	switch (art.kind) { case Town::GableHouse: case Town::Cottage: case Town::WingHouse: case Town::Villa: case Town::GardenHouse: break; default: return 0; }
	return Random(art.seed ^ 0x9D21).Chance(.7) ? art.year < 1985 ? 1 : 2 : 0;
}

/** High on posts, where the steps have room. */
bool OnStilts(const TownArt &art) { return WorldPeriodOf(art) == 2 && art.clime == Clime::Hot && !art.dry && art.front > 3.4; }

/** The small shops of villages. Plain: the same as in towns. */
enum class Rural { Plain, Baker, Store, Smithy };
constexpr double RURAL_RISE = 2.7;
Rural RuralOf(const TownArt &art)
{
	if (!art.village || art.kind != Town::Shop || art.clime == Clime::Hot || art.clime == Clime::Toy) return Rural::Plain;
	const double which = Random(art.seed ^ 0xB4C3).Unit();
	return which < .27 ? Rural::Baker : which < .54 ? Rural::Store : which < .75 ? Rural::Smithy : Rural::Plain;
}

class Builder {
public:
	explicit Builder(const TownArt &art) : art(art), r(art.seed) {}

	TownLook Run()
	{
		const double d = this->art.depth, w = this->art.width;
		if (const int world = WorldPeriodOf(this->art); world > 0 && this->art.clime == Clime::Hot) { if (this->art.dry) this->DesertHome(w, d, world == 2); else this->RainHome(w, d, world == 2); return std::move(this->out); }
		const int period = PeriodOf(this->art);
		switch (this->art.kind) {
			case Town::TownFlats: if (period == 0) this->Flats(w, d); else if (period == 1) this->BrickFlats(w, d); else this->PlainFlats(w, d); break;
			case Town::Offices: if (period == 0) this->Offices(w, d); else if (period == 1) this->SteppedOffices(w, d); else this->BandOffices(w, d); break;
			case Town::Shop: if (RuralOf(this->art) != Rural::Plain) this->VillageShop(w, d); else if (period == 0) this->Houses(); else this->FlatShop(w, d, period); break;
			case Town::DepartmentStore: this->Store(w, d); break;
			case Town::TownHall: this->Hall(w, d); break;
			case Town::Hospital: this->Hospital(w, d); break;
			case Town::PostOffice: this->Post(w, d); break;
			case Town::MarketHall: this->Market(w, d); break;
			case Town::Museum: this->Museum(w, d); break;
			case Town::Theatre: this->Theatre(w, d); break;
			case Town::FireStation: this->Fire(w, d); break;
			case Town::ModernFlats: this->Slab(w, d); break;
			case Town::TerracedFlats: this->Terraces(w, d); break;
			case Town::GlassTower: this->Tower(w, d); break;
			case Town::Stadium: this->Stadium(w, d); break;
			case Town::Square: this->Square(w, d); break;
			case Town::Park: this->Park(w, d); break;
			case Town::Supermarket: this->Super(w, d); break;
			case Town::Warehouse: this->Warehouse(w, d); break;
			default: this->Houses(); break;
		}
		return std::move(this->out);
	}

	/** The building of a station. `floor` is the height of the platform minus .12. */
	TownLook Station(const StationArt &a)
	{
		this->accent = a.accent;
		this->floor = a.floor;
		this->varied = a.varied; this->clime = a.clime; this->dry = a.clime == Clime::Hot && a.dry;
		if (const int period = ModernOf(a.year); period > 0 && a.varied && a.clime != Clime::Toy && a.look < StationLook::Glass) { this->newest = a.year >= WAVE_YEAR; this->NewStation(a.look, period == 2); return std::move(this->out); }
		if (a.varied && (a.look == StationLook::Halt || a.look == StationLook::Village)) {
			const bool small = a.look == StationLook::Halt;
			if (this->dry) this->MudStation(small); else if (small && !this->r.Chance(a.clime == Clime::Mild ? .25 : a.clime == Clime::Toy ? 0 : .7)) this->Halt(); else this->KitStation(small, a.seed);
			return std::move(this->out);
		}
		if (a.varied && a.clime == Clime::Toy && a.look != StationLook::Halt) { this->ToyStation(a.look == StationLook::Glass); return std::move(this->out); }
		switch (a.look) {
			case StationLook::Halt: this->Halt(); break;
			case StationLook::Town: this->TownStation(); break;
			case StationLook::Glass: this->GlassStation(); break;
			default: break;
		}
		return std::move(this->out);
	}

	/** What a station with an old building gets when it is modernised: a part of `wide` metres beside it, which begins `from` metres from its middle on the side `k`. */
	TownLook NewPart(const StationArt &a, double k, double from, double wide)
	{
		const int world = a.clime == Clime::Cold ? 1 : a.clime != Clime::Hot ? 0 : a.dry ? 2 : 3;
		constexpr uint32_t WALLS[4] = {0xF4E6CC, 0xEFE4CC, 0xF8EEDB, 0xF5EEDD};
		this->floor = a.floor; this->accent = a.accent; this->wood = a.accent * 1.3;
		const double y = k * (from + wide / 2), z = this->floor + .12;
		if (a.renewed >= WAVE_YEAR) {
			this->Add(piece::STATION_WAVE_PART, this->At({0, y, this->floor}), a.accent * 1.5, {1, wide / 8.2, 1});
			this->In(piece::NAME_SIGN, {3.72, y, 3.35}, 0, a.accent, .8);
			this->In(piece::NAME_SIGN, {-3.95, y, 3.35}, Pi, a.accent, .8);
			this->Down(3.8, y, .05, 2);
			for (double x : {3.1, -4.4}) this->Lamp({x, y, z + 4}, 10);
			return std::move(this->out);
		}
		const bool late = ModernOf(a.renewed) == 2;
		Block q{-3.9, 2.7, y - wide / 2, y + wide / 2, late ? 3 : 2, late ? Curtain : Modern, Rgb(late ? 0xBFE0E6 : WALLS[world]), Top::Plain};
		q.z = z; q.odd = true;
		if (late) q.round = GLASS_ROUND;
		q.pick = [late](int side, int floor, int i, int count) { return side == 0 && floor == 0 && i == count / 2 ? 2 : late ? 1 : floor > 0 ? static_cast<int>(Tall) : side % 2 == 0 ? 3 : 1; };
		this->Build(q);
		if (late) this->Garden(q.x0 + 1, q.x1 - 1, q.y0 + 1, q.y1 - 1, q.High() + .12); else this->Deco(q, WHITE, true);
		this->In(piece::NAME_SIGN, {2.8, y, late ? 7.7 : 7.5}, 0, a.accent, .9);
		this->In(piece::NAME_SIGN, {-4.0, y, 3.6}, Pi, a.accent, .9);
		this->Down(4.4, y, .05, 3);
		this->Lamp({3.5, y, z + 3.3}, 9);
		return std::move(this->out);
	}

	/** Halls and offices of industries. Since 1950: painted walls, wide windows and a roof like the teeth of a saw. Since 1985: pale halls with few windows and panels for the sun, and offices of glass. */
	TownLook Plant(const PlantArt &a)
	{
		const int world = a.clime == Clime::Cold ? 1 : a.clime != Clime::Hot ? 0 : a.dry ? 2 : 3;
		constexpr uint32_t OLD[4][4] = {{0xEFD9B8, 0xE8C9A0, 0xC9D3B4, 0xE3B48F}, {0xC4694A, 0xDDB055, 0x8FABB8, 0xEFE4CC}, {0xF1DDB4, 0xE9C592, 0xE3AE80, 0xF8EEDB}, {0x8CC7B8, 0xE9A88B, 0xF0CF86, 0xF5EEDD}};
		constexpr uint32_t NEW[4][4] = {{0xE6ECE8, 0xC7D6DA, 0xD9DCC8, 0xEADFCF}, {0xB9C9CF, 0xA9553F, 0xE6E2D6, 0x8FA39A}, {0xF6ECD8, 0xE8CDA4, 0xE3BC96, 0xEFE3CC}, {0xBFDDD4, 0xF0DDB4, 0xE9C0A4, 0xF1EEE2}};
		constexpr uint32_t SECOND[4][3] = {{0xD0785A, 0xC4694A, 0xB9CBD0}, {0xA83A2C, 0xEFE4CC, 0x5C7F93}, {0xD98F62, 0x8FB7B4, 0xC9785A}, {0xC9925F, 0xF5EEDD, 0x74BBAA}};
		Random all(a.works * 2 + 1950);
		const V3 wall = Rgb((a.late ? NEW : OLD)[world][all.Below(4)]), second = Rgb(SECOND[world][all.Below(3)]), glass = Rgb(0xBFE0E6);
		this->wood = this->accent = a.accent * 1.25;
		const double w = a.width, d = a.depth;
		const int floors = std::max(1, static_cast<int>(std::lround((a.height - .9 - CITY_BASE) / CITY_FLOOR)) + 1);
		Block b{-d / 2, d / 2, -w / 2, w / 2, floors, Modern, wall, Top::Plain};
		if (floors == 1) b.base = std::clamp(a.height - .9, 3.2, 5.2);
		const auto sign = [&](double x, double y, double high, double size) { this->Add(piece::NAME_SIGN, this->At({x + .1, y, high - .55}), this->accent, WHITE, size); };
		if (a.office) {
			b.odd = true;
			b.tint = second;
			b.pick = [](int side, int floor, int i, int count) { return side == 0 && floor == 0 && i == count / 2 ? 2 : floor > 0 ? Tall : 1; };
			if (a.late && std::min(w, d) > GLASS_ROUND * 2 + 2) { b.finish = Curtain; b.tint = glass; b.round = GLASS_ROUND; b.pick = [](int side, int floor, int i, int count) { return side == 0 && floor == 0 && i == count / 2 ? 2 : 1; }; }
			this->Build(b);
			if (a.late) this->Garden(b.x0 + 1, b.x1 - 1, b.y0 + 1, b.y1 - 1, b.High() + .12); else this->Flag({b.x1 - 1.5, w / 2 - 1.5, b.High() + .15}, 1.2);
			sign(b.x1, 0, b.High(), std::min(1.5, w / 7));
			return std::move(this->out);
		}
		/* One of the gates is always there, and the other ones where the dice say so. */
		const int gate = this->r.Below(3), count = std::max(1, static_cast<int>(std::lround(w / CITY_BAY)));
		const int shift = count < 3 ? 0 : gate;
		b.pick = [shift, late = a.late](int side, int floor, int i, int) { return side == 0 && floor == 0 ? (i % 4 == shift ? 4 : i % 4 == shift + 1 && i < 5 ? 2 : late ? 0 : 1) : late ? (i % 4 == 3 ? 1 : 0) : floor > 0 ? static_cast<int>(Tall) : i % 2; };
		this->Build(b);
		const double top = b.High() + .15;
		if (!a.late && w > 9 && d > 7) {
			const double span = d - 1.4, along = w - 1.4; const int naves = std::max(1, static_cast<int>(std::lround(span / 11))), rows = std::max(2, static_cast<int>(std::lround(along / 4.4)));
			for (int n = 0; n < naves; n++) for (int i = 0; i < rows; i++) this->Add(piece::SAW_TOOTH, this->At({(n + .5) * span / naves - span / 2, (i + .5) * along / rows - along / 2, top}), wall, {span / naves / 13, along / rows / 4, .9});
		} else if (a.late) {
			/* In rows of at most six, with room to walk. All of them look to the same side of the world, as near as the walls allow. */
			const double yaw = std::round(-(std::atan2(a.frame.x.y, a.frame.x.x) + Pi / 2) / (Pi / 2)) * Pi / 2;
			const int nx = std::clamp(static_cast<int>((d - 3) / 4.6), 1, 3), ny = std::clamp(static_cast<int>((w - 5) / 4.8), 1, 6);
			if (d > 6) for (int i = 0; i < ny; i++) for (int k = 0; k < nx; k++) this->Add(piece::SUN_PANELS, this->At({(k + .5 - nx / 2.0) * 4.4, (i + .5 - ny / 2.0) * 4.6 - 1, top}, yaw), WHITE, WHITE, 1.3);
		}
		sign(b.x1, w * .2, b.High(), std::min(1.5, w / 10));
		/* Vents that turn while it works. Their axis is x, so x goes up. */
		for (int i = 0, n = std::clamp(static_cast<int>(w / 11), 1, 4); i < n; i++) {
			Frame vent = this->At({a.late ? -d / 2 + 1.3 : 0, (i + .5 - n / 2.0) * w / n, top + (a.late ? .1 : 1.0)});
			const V3 x = vent.x;
			vent.x = vent.z; vent.z = x * -1.0;
			this->out.moving.push_back({Mover::Way::Turn, {piece::ROOF_VENT, vent, 1, WHITE, WHITE}, 1.6 + .3 * (i % 3), 0, i * 1.0, 0});
		}
		return std::move(this->out);
	}

	/** The seat of a company. The site is 26 x 26 m. */
	TownLook Head(const HeadArt &a)
	{
		this->clime = a.clime; this->dry = a.clime == Clime::Hot && a.dry; this->floor = -.12;
		const int size = std::clamp(a.size, 0, 4);
		if (size == 0) this->HeadOffice(a); else if (size == 1) this->HeadHouse(a); else this->HeadPalace(a, size);
		if (a.landing) {
			this->Add(piece::HELIPAD, this->At({0, 0, HEAD_PAD}), WHITE, WHITE, HEAD_PAD_ROUND / 12);
			if (size < 2) this->Add(piece::HEAD_FRAME, this->At({0, 0, HEAD_PAD - .4 * HEAD_PAD_ROUND / 12}), a.colours[0]);
			const Frame sock = this->At({-10.6, -9.8, size < 2 ? this->Land(-10.6, -9.8) : HEAD_PAD});
			if (size < 2) { this->Add(piece::WINDSOCK_POLE, sock, WHITE, {1, 1, 2.2}); }
			else this->Add(piece::WINDSOCK_POLE, sock.Moved({.9, .0, -.3}), WHITE, WHITE, .5);
			this->Add(piece::WINDSOCK, size < 2 ? sock.Moved({0, 0, 5.8 * 2.2}).Turned(.5) : sock.Moved({.9, 0, 2.6}).Turned(.5), WHITE, WHITE, size < 2 ? 1 : .6);
			for (int i = 0; i < 4; i++) this->Lamp({HEAD_PAD_ROUND * std::cos(i * Pi / 2), HEAD_PAD_ROUND * std::sin(i * Pi / 2), HEAD_PAD + .2}, 5);
		}
		return std::move(this->out);
	}

private:
	V3 accent{1, 1, 1};
	double floor = 0;
	bool varied = false, dry = false, newest = false; ///< Of stations.
	Clime clime = Clime::Mild;
	const TownArt &art;
	Random r;
	TownLook out;

	static constexpr V3 WHITE{1, 1, 1};

	void Add(int piece, const Frame &f, V3 tint = WHITE, V3 stretch = WHITE, double scale = 1)
	{
		if (piece == piece::CITY_FOOT) { const V3 d = f.o - this->art.frame.o; piece = piece::FootOf(d.z - this->Land(Dot(d, this->art.frame.x), Dot(d, this->art.frame.y))); }
		this->out.still.push_back({piece, f, scale, tint, stretch});
	}
	Frame At(V3 p, double yaw = 0) const { return this->art.frame.Moved(p).Turned(yaw); }
	double Land(double x, double y) const { return this->art.ground ? this->art.ground(x, y) : 0; }
	/** Something that stands on the land around the building. */
	void Stand(int piece, double x, double y, double yaw = 0, double scale = 1, V3 tint = WHITE)
	{
		if (this->art.periods && piece == piece::BIRCH) piece = RoadTree(this->art.clime, this->art.dry, this->art.clime == Clime::Mild ? 1 : 0);
		if (this->art.periods && piece == piece::HEDGE && this->art.clime == Clime::Hot && this->art.dry) piece = piece::DUNE_GRASS;
		this->Add(piece, this->At({x, y, this->Land(x, y)}, yaw), tint, WHITE, scale);
	}
	void Lamp(V3 at, double size = 8) { this->out.marks.push_back({Mark::Kind::Lamp, this->art.frame.At(at), size}); }

	V3 Pick(std::initializer_list<uint32_t> list) { return Rgb(list.begin()[this->r.Below(static_cast<int>(list.size()))]); }
	V3 Warm() { return this->Pick({0xF3DDB3, 0xEFC59A, 0xE9B7A0, 0xF4E8CF, 0xC9D3B4, 0xB9CBD0, 0xE8A98B, 0xF0CE86}); }
	V3 Bricks() { return this->Pick({0xC4694A, 0xB85B42, 0xD08258, 0xD9A06E}); }
	V3 Stone() { return this->Pick({0xEADCC2, 0xE3D0AF, 0xDCD5C6, 0xEBCFAF}); }
	V3 Wood() { return this->Pick({0x2F5D50, 0x7C2F35, 0x2E4A6B, 0x6B4A2C, 0x3C3F45, 0x8A5A2E}); }

	void Clock(V3 at, double yaw, double size)
	{
		const Frame f = this->At(at, yaw);
		const double hour = this->r.In(0, 2 * Pi);
		this->Add(piece::WALL_CLOCK, f, WHITE, WHITE, size);
		this->Add(piece::HAND_HOUR, f.Moved({.14 * size, 0, 0}).Rolled(-hour), WHITE, WHITE, size);
		this->Add(piece::HAND_MINUTE, f.Moved({.16 * size, 0, 0}).Rolled(-hour * 12), WHITE, WHITE, size);
	}

	/** A pole with a flag that moves in the wind. */
	void Flag(V3 at, double scale = 1)
	{
		const Frame f = this->At(at);
		const V3 tint = this->Pick({0xD9483B, 0x2F6FA8, 0x3E8E6A, 0xE0A030});
		const double yaw = this->r.In(-.6, .6), phase = this->r.In(0, 9);
		this->Add(piece::FLAG_POLE, f, WHITE, WHITE, scale);
		this->out.moving.push_back({Mover::Way::Swing, {piece::FLAG, f.Moved({0, 0, 5.85 * scale}).Turned(yaw), scale, tint, WHITE}, .22, .25, phase, 0});
	}

	/** Frame of a side, at its middle on the ground floor, and its length. */
	Frame Side(const Block &b, int side, double &length) const
	{
		const V3 mid{(b.x0 + b.x1) / 2, (b.y0 + b.y1) / 2, b.z};
		length = side % 2 == 0 ? b.y1 - b.y0 : b.x1 - b.x0;
		const V3 at[] = {{b.x1, mid.y, b.z}, {mid.x, b.y1, b.z}, {b.x0, mid.y, b.z}, {mid.x, b.y0, b.z}};
		return this->At(at[side], side * Pi / 2);
	}

	/** Grass and vines against a wall that stands on the land. */
	void Grow(WallFoot &wall, int side, uint64_t part)
	{
		wall.ground = [this, f = wall.at](double y) { const Frame g = f.Moved({.1, y, 0}); const V3 d = g.o - this->art.frame.o; return this->Land(Dot(d, this->art.frame.x), Dot(d, this->art.frame.y)) - Dot(d, this->art.frame.z); };
		Overgrow(this->out.still, wall, this->art.grass * (side == 0 && this->art.front < 1 ? .6 : 1), this->art.vines, this->art.seed * 16 + part * 64 + side);
	}
	/** Large buildings in the colours of the other worlds: sweets, painted boards and dark roofs in the north, sand in the desert, bright paint in the rainforest. The south builds no steep roofs of slate. */
	void Recolour(Block &b)
	{
		const int world = this->art.periods ? PortLook(this->art.clime, this->art.dry) : -1;
		if (world < 0) return;
		switch (this->art.kind) { case Town::Shop: case Town::TownFlats: case Town::Offices: case Town::DepartmentStore: case Town::ModernFlats: case Town::TerracedFlats: case Town::GlassTower: case Town::Supermarket: break; default: if (this->art.clime != Clime::Toy) return; }
		constexpr uint32_t WALLS[4][6][2] = {
			{{0xB5482F, 0xF4EFE2}, {0xDDB055, 0xF4EFE2}, {0x6E93A6, 0xF4EFE2}, {0x8C9F78, 0xF4EFE2}, {0xEFE4CC, 0xB5482F}, {0xC98A5C, 0x5C7F93}},
			{{0xF1DDB4, 0xD98F62}, {0xE9C592, 0xF8EEDB}, {0xF8EEDB, 0xD98F62}, {0xE3AE80, 0xF8EEDB}, {0xF3CDB0, 0xC9785A}, {0xE8D2A4, 0x4E9A9A}},
			{{0xE88F7A, 0xFFF3E0}, {0x74BBAA, 0xFFF3E0}, {0xF2CB70, 0xFFF3E0}, {0x8FB6D9, 0xFFF3E0}, {0xF6EFE0, 0x74BBAA}, {0xCBD98C, 0xFFF3E0}},
			{{0xF6B8C8, 0xFFF3E6}, {0xA8DCCB, 0xFFF3E6}, {0xF9D77E, 0xE98BA6}, {0xB7C8F2, 0xFFF1DC}, {0xD9B8EA, 0xF9E3A2}, {0xF4A48C, 0xFFF0DE}}};
		constexpr uint32_t ROOFS[4][3] = {{0x4C4A50, 0x6B4636, 0x6F9C8A}, {}, {}, {0xF28FB0, 0x7FCBE0, 0xB79BE0}}, SWEET[] = {0xE9627F, 0x3FA9B8, 0x8C6AC4, 0xE8923A};
		Random p(this->art.seed ^ 0x6C1D);
		const auto &w = WALLS[world][p.Below(6)];
		if (b.finish == Curtain && this->art.kind == Town::Offices) { b.finish = Modern; b.round = 0; b.pick = [pick = b.pick](int side, int floor, int i, int count) { return floor > 0 ? Tall : pick(side, floor, i, count); }; } // Walls of paint, not of glass alone.
		if (b.finish != Curtain || world > 0) b.tint = Rgb(w[0]);
		b.second = Rgb(w[1]);
		if (world == 1 || world == 2) { if (b.top == Top::Mansard) b.top = Top::Flat; }
		else if (const V3 want = Rgb(ROOFS[world][p.Below(3)]); true) b.slate = {want.x / .097, want.y / .143, want.z / .203};
		if (world == 3) this->wood = Rgb(SWEET[p.Below(4)]);
	}
	void Build(Block b)
	{
		this->Recolour(b);
		const double high = b.High() - b.z, down = this->art.base + .4 + b.z;
		const int deep = std::max(1, static_cast<int>(std::ceil(down / 2.6)));
		for (int side = 0; side < 4; side++) {
			double length;
			const Frame f = this->Side(b, side, length);
			length -= 2 * b.round;
			int count = std::max(1, static_cast<int>(std::lround(length / CITY_BAY)));
			if (b.odd && side % 2 == 0 && count % 2 == 0) count += length / CITY_BAY > count ? 1 : -1;
			const double wide = length / count, k = wide / CITY_BAY;
			const bool shut = b.closed[side], before = b.closed[(side + 3) % 4], after = b.closed[(side + 1) % 4];
			/* A side wall that rises above its neighbour: windows, or a large painting. */
			const double hidden = !shut || b.joined[side] || b.z > 0 || b.upper ? 1e9 : side == 1 ? this->art.right_high : side == 3 ? this->art.left_high : 1e9;
			WallFoot wall{f, length / 2, high, {}, {}};
			bool windows = false;
			if (hidden < high - 2.5 && b.finish != Curtain) {
				Random own(this->art.seed * 4 + 1301 + side);
				const double room = high + (b.top == Top::Mansard ? 1.8 : 0) - hidden - 1.3; // The wall goes on beside a steep roof.
				if (room > 5.4 && length > 6 && own.Chance(.6)) {
					const double size = std::min({1.45, room / 8, (length - 1) / 6});
					this->Add(piece::MURAL_TRAIN + own.Below(4), f.Moved({0, 0, hidden + .7 + (room - 8 * size) * .5}), WHITE, {1, size, size});
				} else windows = true;
			}
			for (int i = 0; i < count; i++) {
				const Frame at = f.Moved({0, (i + .5) * wide - length / 2, 0});
				/* Between two houses nobody sees its stones: one long piece for two or three bays. */
				if (const int part = std::max(1, static_cast<int>(2.9 / k)); !shut || i % part == 0) {
					const int bays = shut ? std::min(part, count - i) : 1;
					for (int n = 0; n < deep && !b.upper; n++) this->Add(piece::CITY_FOOT, at.Moved({0, (bays - 1) * wide / 2, -down * n / deep}), WHITE, {1, k * bays, down / deep / 2});
				}
				for (int floor = 0; floor < b.floors; floor++) {
					int what = shut ? (windows && floor > 0 && b.Level(floor) > hidden - .5 && (count < 3 || i % 2 == 1) ? Window : 0) : b.pick(side, floor, i, count);
					if (what < 0) continue;
					const bool by_turret = floor > 0 && ((i == count - 1 && b.turret[side]) || (i == 0 && b.turret[(side + 3) % 4]));
					if (by_turret) what = Blank;
					const double z = b.Level(floor);
					if (what != 0) wall.gaps.push_back({(i + .5) * wide - length / 2, floor == 0 && what > 1 ? wide / 2 : 1.2, floor == 0 && what > 1 ? -9 : z + .6, z + 3.4});
					if (floor == 0 && !b.upper) this->Add(Ground(b.finish, what), at, b.finish >= Modern && what < 2 ? b.tint : what >= 2 ? this->wood : WHITE, {1, k, b.base / CITY_BASE});
					else this->Add(Upper(b.finish, what), at.Moved({0, 0, z}), b.Tone(floor, i, count), {1, k, 1});
					if (floor == 0 && !b.upper && what == 2) { this->Lamp(this->Local(at, {.9, 1.33, 2.6}), 7); this->Lamp(this->Local(at, {.9, -1.33, 2.6}), 7); }
					if (floor == 0 && !b.upper && what == 3) this->Lamp(this->Local(at, {1.2, 0, 2.8}), 6);
				}
				if (shut && b.joined[side]) continue;
				if (shut) {
					/* The wall between two houses goes up beside the roof. */
					const Frame inner = at.Moved({-.34, 0, high}).Turned(Pi); // Its other side can be seen from the street.
					/* A stone edge at both ends, or one looks into the hollow wall from the street. */
					const double tall = b.top == Top::Mansard ? CITY_ROOF : .46 * CITY_FLOOR;
					if (b.top == Top::Mansard || b.top == Top::Flat || b.top == Top::Plain) for (int end : {-1, 1}) if (i == (end < 0 ? 0 : count - 1)) this->Add(piece::COPING, at.Moved({0, end * wide / 2, high + tall / 2}).Rolled(end * -Pi / 2), WHITE, {1, tall / CITY_BAY, 1});
					if (b.top == Top::Mansard) { this->Add(Upper(b.finish, Blank), at.Moved({0, 0, high}), b.tint, {1, k, CITY_ROOF / CITY_FLOOR}); this->Add(Upper(b.finish, Blank), inner, b.tint, {1, k, CITY_ROOF / CITY_FLOOR}); this->Add(piece::COPING, at.Moved({0, 0, high + CITY_ROOF}), WHITE, {1, k, 1}); }
					else if (b.top == Top::Flat || b.top == Top::Plain) { this->Add(Upper(b.finish, Blank), at.Moved({0, 0, high}), b.tint, {1, k, .46}); this->Add(Upper(b.finish, Blank), inner, b.tint, {1, k, .46}); this->Add(piece::COPING, at.Moved({0, 0, high + .46 * CITY_FLOOR}), WHITE, {1, k, 1}); }
					continue;
				}
				if (b.top == Top::None) continue;
				if (b.top == Top::Plain) {
					const int bays = this->art.panels ? std::max(1, static_cast<int>(2.9 / k)) : 1, some = std::min(bays, count - i); // It is plain, so one long piece for two bays.
					if (i % bays == 0) this->Add(piece::MODERN_EDGE, at.Moved({0, (some - 1) * wide / 2, high}), b.tint, {1, k * some, 1});
					continue;
				}
				const Frame top = at.Moved({0, 0, high});
				this->Add(piece::CITY_CORNICE, top, WHITE, {1, k, 1});
				if (b.top == Top::Tower) continue;
				if (b.top == Top::Flat) { this->Add(piece::BALUSTRADE, top, WHITE, {1, k, 1}); continue; }
				const bool first = i == 0 && !before, last = i == count - 1 && !after;
				const bool dormer = !first && !last && b.finish != Brick ? (side % 2 == 0 || i % 2 == 1) : !first && !last && i % 2 == 1;
				if (first && last) { /* One bay between two corners: two halves. */ const Frame l = top.Moved({0, -wide / 4, 0}), h = top.Moved({0, wide / 4, 0}); this->Add(piece::MANSARD_LOW, l, b.slate, {1, k / 2, 1}); this->Add(piece::MANSARD_HIGH, h, b.slate, {1, k / 2, 1}); continue; }
				this->Add(first ? piece::MANSARD_LOW : last ? piece::MANSARD_HIGH : dormer ? piece::MANSARD_DORMER : piece::MANSARD, top, b.slate, {1, k, 1});
			}
			if (!shut && !b.upper && b.finish != Curtain && this->art.grass + this->art.vines > 0) {
				this->Grow(wall, side, static_cast<uint64_t>(b.x0 * 7 + b.y0 * 31));
			}
			/* The corner after this side. */
			if (shut || after) continue;
			const Frame c = f.Moved({0, length / 2, 0});
			if (b.finish == Curtain) {
				for (int n = 0; n < deep && !b.upper; n++) this->Add(piece::GLASS_FOOT, c.Moved({0, 0, -down * n / deep}), WHITE, {1, 1, down / deep / 2});
				for (int floor = 0; floor < b.floors; floor++) this->Add(floor == 0 && !b.upper ? piece::GLASS_CORNER_BASE : piece::GLASS_CORNER, c.Moved({0, 0, b.Level(floor)}), b.tint);
				this->Add(piece::GLASS_EDGE_CORNER, c.Moved({0, 0, high}), b.tint);
				continue;
			}
			if (b.finish == Modern) {
				if (this->art.panels && b.pattern == 0) this->Add(piece::MODERN_CORNER, c, b.tint, {1, 1, (b.High() - b.z) / CITY_FLOOR});
				else for (int floor = 0; floor < b.floors; floor++) this->Add(piece::MODERN_CORNER, c.Moved({0, 0, b.Level(floor)}), b.Tone(floor, -1, 0), {1, 1, (b.Level(floor + 1) - b.Level(floor)) / CITY_FLOOR});
				if (b.top == Top::Plain) this->Add(piece::MODERN_EDGE_CORNER, c.Moved({0, 0, high}), b.tint);
				continue;
			}
			this->Add(piece::CITY_CORNER + 3, c);
			for (int floor = 1; floor < b.floors; floor++) {
				const Frame at = c.Moved({0, 0, CITY_BASE + (floor - 1) * CITY_FLOOR});
				if (b.turret[side]) this->Add(piece::TURRET, at.Moved({-.55, -.55, 0}).Turned(Pi / 4), b.tint); else this->Add(piece::CITY_CORNER + b.finish, at, b.tint);
			}
			if (b.turret[side]) { this->Add(piece::TURRET_FOOT, c.Moved({-.55, -.55, CITY_BASE})); this->Add(piece::TURRET_TOP, c.Moved({-.55, -.55, high + .55}), b.slate); }
			else if (b.top != Top::None) {
				this->Add(b.top == Top::Plain ? piece::MODERN_EDGE_CORNER : piece::CITY_CORNICE_CORNER, c.Moved({0, 0, high}), b.top == Top::Plain ? b.tint : WHITE);
				if (b.top == Top::Flat) this->Add(piece::BALUSTRADE_POST, c.Moved({0, 0, high}));
			}
		}
		if (b.top == Top::None) return;
		if (b.top == Top::Tower) { this->Add(piece::TOWER_ROOF, this->At({(b.x0 + b.x1) / 2, (b.y0 + b.y1) / 2, b.High()}), WHITE, {(b.x1 - b.x0) / 3.6, (b.y1 - b.y0) / 3.6, 1}); return; }
		/* The flat part of the roof. */
		const double in = b.top == Top::Mansard ? .92 : .25, z = b.top == Top::Mansard ? b.High() + CITY_ROOF - .06 : b.High() + .12;
		auto edge = [&](int side) { return b.joined[side] ? 0 : b.closed[side] ? .28 : in; };
		this->Deck(b.x0 + edge(2), b.x1 - edge(0), b.y0 + edge(3), b.y1 - edge(1), z);
	}

	V3 Local(const Frame &f, V3 p) const { const V3 d = f.At(p) - this->art.frame.o; return {Dot(d, this->art.frame.x), Dot(d, this->art.frame.y), Dot(d, this->art.frame.z)}; }

	void Deck(double x0, double x1, double y0, double y1, double z)
	{
		const double size = this->art.panels && this->art.kind == Town::GlassTower ? 8 : 4;
		const int nx = std::max(1, static_cast<int>(std::lround((x1 - x0) / size))), ny = std::max(1, static_cast<int>(std::lround((y1 - y0) / size)));
		const double w = (x1 - x0) / nx, d = (y1 - y0) / ny;
		for (int i = 0; i < nx; i++) for (int k = 0; k < ny; k++) this->Add(piece::FLAT_ROOF, this->At({x0 + (i + .5) * w, y0 + (k + .5) * d, z}), WHITE, {w / 4, d / 4, 1});
	}

	/** Chimneys along the walls between houses, and a hut or a tank in the middle. */
	void OnRoof(const Block &b, bool old)
	{
		const double z = b.High() + (b.top == Top::Mansard ? CITY_ROOF : .2), mid = (b.x0 + b.x1) / 2, y = (b.y0 + b.y1) / 2;
		const double room = std::min(b.x1 - b.x0, b.y1 - b.y0);
		if (old) for (double k : {-1.0, 1.0}) {
			const double x = mid + this->r.Around(room * .16), at = y + k * (b.y1 - b.y0) * .32;
			this->Add(piece::CHIMNEY + this->r.Below(2), this->At({x, at, z + .1}, Pi / 2));
			this->out.marks.push_back({Mark::Kind::Smoke, this->art.frame.At({x, at, z + 2.5}), .25});
		}
		if (room > 9) this->Add(piece::ROOF_HUT, this->At({mid - room * .12, y, z}, this->r.Chance(.5) ? 0 : Pi / 2), Rgb(0xE8DCC6));
		if (room > 11 && this->r.Chance(.55)) this->Add(piece::ROOF_TANK, this->At({b.x0 + (b.x1 - b.x0) * .3, y + (b.y1 - b.y0) * .22, z}));
	}

	V3 wood{1, 1, 1};

	/** Block for a whole plot, with closed sides where neighbours touch. */
	Block Whole(double w, double d, int finish, V3 tint) const
	{
		Block b{-d / 2, d / 2, -w / 2, w / 2, std::max(1, this->art.floors), finish, tint};
		b.closed[1] = this->art.right;
		b.closed[3] = this->art.left;
		return b;
	}

	void Flats(double w, double d)
	{
		this->wood = this->Wood();
		const bool brick = this->r.Chance(.35);
		const V3 tint = brick ? this->Bricks() : this->Warm();
		Block b = this->Whole(w, d, brick ? Brick : Plaster, tint);
		if (!b.closed[1] || !b.closed[3]) { const bool tower = this->r.Chance(.6); if (tower) b.turret[b.closed[1] ? 3 : 0] = true; }
		const int door = this->r.Below(2) + 1, style = this->r.Below(3);
		b.pick = [=](int side, int floor, int i, int count) {
			if (floor == 0) return side == 0 ? (i == door % count ? 2 : 3) : i % 2 == 0 ? 1 : 0;
			if (side % 2 == 1) return i % 2 == 0 ? Window : Blank;
			if (side == 2) return i == door ? Balcony : Window;
			const int away = std::min(i, count - 1 - i);
			if (floor == b.floors - 1) return style == 1 && away > 0 ? Balcony : Window;
			if (style == 0) return away == 0 ? Balcony : floor == 1 ? Tall : Window;
			if (style == 1) return away == 0 ? Tall : Window;
			return (i + floor) % 2 == 0 ? Balcony : Window;
		};
		this->Build(b);
		this->OnRoof(b, true);
		for (int i = 0; i < 4; i++) if (i != door && this->r.Chance(.6)) this->Add(piece::AWNING, this->At({d / 2 + .16, (i + .5) * w / 4 - w / 2, 3.02}), this->Pick({0xD9483B, 0x3E8E6A, 0x2F6FA8, 0xE0A030}));
	}

	/** Between the wars: piers of stone between the bays of the front, and an upper edge that rises in steps to the middle. */
	void Deco(const Block &b, V3 tint, bool piers)
	{
		const int count = std::max(1, static_cast<int>(std::lround((b.y1 - b.y0) / CITY_BAY))) | 1;
		const double wide = (b.y1 - b.y0) / count, k = wide / CITY_BAY, z = b.High(), mid = (b.y0 + b.y1) / 2, low = b.upper ? b.z : b.z + CITY_BASE;
		const int parts = static_cast<int>(std::ceil((z + 1.5 - low) / CITY_FLOOR));
		const double part = (z + 1.5 - low) / parts;
		for (int i = 1; i < count && piers; i++) for (int n = 0; n < parts; n++) this->Add(piece::COPING, this->At({b.x1, b.y0 + i * wide, low + (n + .5) * part}).Rolled(Pi / 2), WHITE, {1, part / CITY_BAY, 2.4});
		for (int i = -1; i < 2 && count > 3; i++) this->Add(piece::MODERN_EDGE, this->At({b.x1, mid + i * wide, z}), tint, {1.2, k, 1.35});
		this->Add(piece::MODERN_EDGE, this->At({b.x1, mid, z}), tint, {1.45, k, count > 3 ? 1.95 : 1.55});
	}

	/** Between the wars: brick with light bands, balconies above each other, and no towers. */
	void BrickFlats(double w, double d)
	{
		this->wood = this->Wood();
		const bool plaster = this->r.Chance(.3);
		Block b = this->Whole(w, d, plaster ? Plaster : Brick, plaster ? this->Warm() : this->Bricks());
		b.top = this->r.Chance(.5) ? Top::Mansard : Top::Plain;
		b.odd = true;
		b.second = plaster ? this->Bricks() : Rgb(0xF0E3CC); b.pattern = 3 + this->r.Below(2);
		const int style = this->r.Below(2);
		b.pick = [=](int side, int floor, int i, int count) {
			const int away = std::min(i, count - 1 - i);
			if (floor == 0) return side == 0 ? (i == count / 2 ? 2 : style == 0 ? 3 : 1) : i % 2 == 0 ? 1 : 0;
			if (side % 2 == 1) return i % 2 == 0 ? Window : Blank;
			return i == count / 2 ? Tall : (away == 0) == (style == 0) ? Balcony : Window;
		};
		this->Build(b);
		if (b.top == Top::Plain) this->Deco(b, b.second, false);
		this->OnRoof(b, true);
	}

	/** Light walls, large windows and loggias in a row of houses. */
	void PlainFlats(double w, double d)
	{
		this->wood = this->Pick({0x4E7A6A, 0x3D5A73, 0xB8623E, 0x8A6A3E});
		Block b = this->Whole(w, d, Modern, this->Pick({0xF7EFDC, 0xF0CFA4, 0xBFD8D2, 0xEDB79C, 0xF1DC9A}));
		b.top = Top::Plain;
		this->Tones(b);
		const int style = this->r.Below(3);
		b.pick = [=](int side, int floor, int i, int count) {
			if (floor == 0) return side == 0 ? (i == count - 1 ? 2 : 3) : side == 2 ? (i == 0 ? 4 : 1) : i % 2;
			if (side % 2 == 1) return i % 2 == 0 ? Window : Blank;
			return style == 0 ? (i % 2 == 0 ? Balcony : Window) : style == 1 ? ((i + floor) % 2 == 0 ? Balcony : Tall) : i == count - 1 ? Window : Balcony;
		};
		this->Build(b);
		this->Add(piece::ROOF_HUT, this->At({-d * .2, w * .15, b.High() + .12}), b.tint);
		if (this->art.year >= 2000) this->Garden(0, d / 2 - 1, -w / 2 + 1, w / 2 - 1, b.High() + .12);
	}

	/** Brick or stone with tall windows, and floors that step back above. */
	void SteppedOffices(double w, double d)
	{
		this->wood = this->Pick({0x5A4630, 0x2E4A6B, 0x2F5D50});
		const bool brick = this->r.Chance(.6);
		Block b = this->Whole(w, d, brick ? Brick : Ashlar, brick ? this->Bricks() : this->Stone());
		b.odd = true; b.top = Top::Plain;
		const int all = b.floors;
		b.floors = std::max(2, all - 2);
		b.pick = [=](int side, int floor, int i, int count) {
			if (floor == 0) return side == 0 ? (i == count / 2 ? 2 : 1) : side == 2 && i == 0 ? 4 : 1;
			return side == 2 ? Window : Tall;
		};
		this->Build(b);
		Block top = b;
		top.x0 += 1.6; top.x1 -= 1.6; top.y0 += b.closed[3] ? 0 : 2.4; top.y1 -= b.closed[1] ? 0 : 2.4;
		top.floors = all - b.floors; top.z = b.High(); top.upper = true;
		this->Build(top);
		const V3 light = brick ? Rgb(0xF0E3CC) : b.tint;
		this->Deco(b, light, true); this->Deco(top, light, true);
		this->OnRoof(top, false);
		this->Flag({top.x1 - .8, 0, top.High() + .2}, 1.1);
	}

	/** Bands of glass and light walls, and since 1985 often glass only. */
	void BandOffices(double w, double d)
	{
		const bool glass = this->art.year >= 1985 && !this->art.left && !this->art.right && this->r.Chance(.5);
		this->wood = this->Pick({0x3D5A73, 0x4E7A6A, 0x3C3F45});
		Block b = this->Whole(w, d, glass ? Curtain : Modern, glass ? this->Pick({0xBFE0E6, 0xD8E8DC, 0xF1DFC0, 0xC6D6EE}) : this->Pick({0xE2A78A, 0xD9C3A5, 0xC9785A, 0xB8C6D3, 0xB9CFC8, 0xE3C98F}));
		b.odd = true; b.top = Top::Plain;
		if (glass) b.round = GLASS_ROUND;
		b.pick = [=](int side, int floor, int i, int count) {
			if (floor == 0) return side == 0 ? (i == count / 2 ? 2 : glass ? 1 : 3) : side == 2 && i == 0 && !glass ? 4 : 1;
			return Tall;
		};
		this->Build(b);
		this->Add(piece::ROOF_HUT, this->At({-d * .12, w * .15, b.High() + .12}), Rgb(0xF4EFE4));
		for (int i = 0; i < 3 && this->art.year >= 2000; i++) this->Add(piece::SUN_PANELS, this->At({-d * .25, -w * .32 + i * 2.3, b.High() + .12}));
	}

	/** A shop with a flat roof: brick with a light upper edge, or light walls with large windows. */
	void FlatShop(double w, double d, int period)
	{
		this->wood = this->Wood();
		const bool brick = period == 1 && this->r.Chance(.65);
		Block b = this->Whole(w, d, period == 2 ? Modern : brick ? Brick : Plaster, brick ? this->Bricks() : this->Warm());
		b.floors = 2; b.odd = true; b.top = Top::Plain;
		if (period == 2) this->Tones(b);
		const int style = this->r.Below(2);
		b.pick = [=](int side, int floor, int i, int count) {
			if (floor == 0) return side == 0 ? (i == (style == 0 ? count / 2 : 0) ? 2 : 3) : side == 2 && i == 0 ? 4 : 1;
			return side == 0 ? (style == 0 ? Tall : Window) : i % 2 == 0 ? Window : Blank;
		};
		this->Build(b);
		if (period == 1) { this->Deco(b, brick ? Rgb(0xF0E3CC) : b.tint, false); this->OnRoof(b, true); }
		const V3 cloth = this->Pick({0xD9483B, 0x3E8E6A, 0x2F6FA8, 0xE0A030});
		if (this->r.Chance(.7)) for (int i = 0; i < 3; i++) this->Add(piece::AWNING, this->At({d / 2 + .16, (i - 1) * w / 3, 3.02}), cloth);
	}

	/** One floor below a steep roof: a baker, a general store with its gable to the street, or a smithy. */
	void VillageShop(double w, double d)
	{
		const Rural what = RuralOf(this->art);
		const bool cold = this->art.clime == Clime::Cold, garage = what == Rural::Smithy && this->art.year >= 1925, store = what == Rural::Store;
		const bool brick = !cold && (what == Rural::Baker || (!store && this->r.Chance(.6))), slate = cold || this->r.Chance(.4);
		const int walls = cold ? piece::LOG_BLANK : brick ? piece::BRICK_BLANK : piece::WOOD_BLANK;
		const int roof = cold ? piece::SHINGLE_SMALL : piece::WORKS_ROOF + static_cast<int>(slate ? Cover::Slate : Cover::Pantile);
		const V3 paint = cold ? this->Pick({0xC08A55, 0xA06B40, 0xA83A2C, 0xD9A441, 0x5C7F93}) : brick ? (this->art.year >= 1920 && this->r.Chance(.5) ? Rgb(0xF4EADA) : this->Bricks()) : this->Pick({0x8FB3C4, 0xE8D7B0, 0x7FA07A, 0xB4452F, 0xD9A868, 0xF1EADA});
		this->accent = this->Pick({0x2F6B5E, 0x2E5C8A, 0xB23A34, 0x3E7A3B, 0xC98A2B, 0x7A3E57});
		const int side_door = this->r.Below(2);
		this->Kit({-d / 2 + .3, d / 2, -w / 2 + .2, w / 2 - .2, 1, store, 0, RURAL_RISE}, walls, roof, paint, RoofTint(this->art.town, this->art.seed, slate), [&](int side, int, int i, int count) {
			if ((side == 1 && this->art.right) || (side == 3 && this->art.left)) return 0;
			if (side != 0) return i % 2 == 0 ? 1 : 0;
			const bool door = i == (store ? count / 2 : side_door * (count - 1));
			return door ? 2 : what == Rural::Smithy ? Gate : Display;
		});
		const double x = d / 2, top = (brick ? 3.35 : 3.15) + .12, bay = (w - .4) / 3, door = store ? 0 : (side_door * 2 - 1) * bay;
		if (what != Rural::Smithy) {
			const int cloth = store ? piece::AWNING_BOARD : piece::AWNING;
			for (int i = -1; i < 2; i++) if (store || std::abs(i * bay - door) > .5) this->In(cloth, {x + .12, i * bay, 2.72}, 0, this->accent, bay / 3.1);
			this->In(piece::SIGN + (store ? 2 : this->r.Chance(.7) ? 0 : 1), {x + .1, door + (store ? bay * 1.45 : side_door ? -bay / 2 : bay / 2), 2.95}, 0, this->accent);
		}
		/* The oven and the forge have a wide chimney, a store only a small one. */
		if (store) this->In(piece::CHIMNEY, {-d * .22, 1.1, top + RURAL_RISE - .7}, Pi / 2);
		else this->In(piece::CHIMNEY + 1, {-.6, -door * .8, top + RURAL_RISE - .5});
		if (what == Rural::Baker) {
			this->Stand(piece::MENU_BOARD, x + .8, door * .3, .3, 1, this->accent);
			this->Stand(this->r.Chance(.5) ? piece::CAFE_SET : piece::CRATES, x + .75, -door, this->r.Around(.3), 1, this->accent);
		} else if (store) {
			this->Stand(piece::BARREL, x + .5, -bay * 1.3); this->Stand(piece::SACKS, x + .7, bay * 1.1, 0, .8);
			this->Stand(this->art.year < 1970 ? piece::MILK_CANS : piece::CRATES, x + .5, -bay * .75);
		} else if (garage) {
			this->Stand(piece::FUEL_PUMP, x + .6, door + (side_door ? -bay / 2 : bay / 2), 0, 1, this->accent);
			this->Stand(piece::TYRE_STACK, x + .6, -door * 1.45, this->r.In(-1, 1));
		} else {
			this->Stand(piece::BARREL, x + .5, door * 1.45);
			if (this->art.front > 2.5) this->Stand(piece::CART, x + 1.6, -door * .8, 1.3, .8);
		}
		if (!cold || store) this->WallLamp({x + .1, door + (side_door || store ? -bay / 2 : bay / 2), 2.45}, 0);
	}

	void Offices(double w, double d)
	{
		this->wood = Rgb(0x5A4630);
		const bool brick = this->r.Chance(.4);
		Block b = this->Whole(w, d, brick ? Brick : Ashlar, brick ? this->Bricks() : this->Stone());
		b.odd = true;
		b.top = this->r.Chance(.6) ? Top::Flat : Top::Mansard;
		b.pick = [=](int side, int floor, int i, int count) {
			if (floor == 0) return side == 0 ? (i == count / 2 ? 2 : i == 0 || i == count - 1 ? 1 : 3) : side == 2 && i == 0 ? 4 : 1;
			if (side == 0 && floor == 1 && i == count / 2) return Balcony;
			return side != 2 && (floor == 1 || floor == b.floors - 1) ? Tall : Window;
		};
		this->Build(b);
		this->OnRoof(b, false);
		const double x = d / 2 + .10, z = b.High() + .10;
		this->Add(piece::CLOCK_GABLE, this->At({x, 0, z}));
		this->Clock({x + .09, 0, z + 1.75}, 0, 1.5);
		for (double k : {-1.0, 1.0}) this->Flag({x - .7, k * w * .36, z}, .8);
	}

	void Store(double w, double d)
	{
		this->wood = this->Pick({0x2F5D50, 0x7C2F35, 0x2E4A6B});
		Block b = this->Whole(w, d, Ashlar, this->Stone());
		b.odd = true;
		b.top = Top::Flat;
		b.pick = [=](int side, int floor, int i, int count) {
			if (floor == 0) return side == 0 && i == count / 2 ? 2 : side == 2 ? (i % 3 == 1 ? 4 : 1) : 3;
			return side == 2 ? Window : floor == 1 && side == 0 && i % 2 == 1 ? Balcony : Tall;
		};
		this->Build(b);
		const double z = b.High(), k = b.closed[1] ? -1 : 1;
		this->Add(piece::DOME, this->At({d / 2 - 3.8, k * (w / 2 - 3.8), z + .7}));
		this->Add(piece::ROOF_HUT, this->At({-d * .2, 0, z + .1}), Rgb(0xE8DCC6));
		for (int i = 0; i < 4; i++) this->Flag({d / 2 - .2, -k * (w / 2 - 1.5 - i * 3.6), z}, .75);
		const int count = static_cast<int>(std::lround(w / CITY_BAY)) | 1;
		for (int i = 0; i < count; i++) if (i != count / 2) this->Add(piece::AWNING, this->At({d / 2 + .16, (i + .5) * w / count - w / 2, 3.02}), this->wood * 1.6);
	}

	void Hall(double w, double d)
	{
		this->wood = Rgb(0x6B4A2C);
		const bool brick = this->r.Chance(.35);
		const double back = -d / 2, front = d / 2 - 4.7, rise = .9;
		const V3 tint = brick ? this->Bricks() : this->Stone();
		Block b{back, front, -w / 2, w / 2, std::max(2, this->art.floors), brick ? Brick : Ashlar, tint};
		b.odd = true;
		b.z = rise;
		b.pick = [=](int side, int floor, int i, int count) {
			if (floor == 0) return side % 2 == 0 && i == count / 2 ? 2 : 1;
			if (floor == 1 && side == 0) return i == count / 2 ? Balcony : Tall;
			return side % 2 == 1 && i % 2 == 1 ? Tall : Window;
		};
		this->Build(b);
		this->Add(piece::STONE_PORCH, this->At({front, 0, rise}));
		this->Pad(front, front + 2.45, 5.7, rise);
		this->Steps(front + 2.45, 0, rise, .62);
		const double top = b.High() + CITY_ROOF;
		this->Add(piece::TOWN_SPIRE, this->At({front - 2.6, 0, top}), tint);
		for (int side = 0; side < 4; side++) { const Frame f = Frame{{front - 2.6, 0, top + 4.6}}.Turned(side * Pi / 2).Moved({2.14, 0, 0}); this->Clock(f.o, side * Pi / 2, 1.9); }
		for (double k : {-1.0, 1.0}) { this->Flag({front + 3.3, k * w * .42, this->Land(front + 3.3, k * w * .42)}); this->Stand(piece::HEDGE, front + 1.4, k * w * .36, Pi / 2); this->Stand(piece::BENCH, front + 1.0, k * w * .28); this->Stand(piece::FLOWERS, front + 1.7, k * w * .22); }
		this->Lamp({front + 1.2, 0, rise + 3}, 12);
	}

	/** Steps down from a raised floor. */
	void Steps(double x, double y, double rise, double wide)
	{
		const double fall = std::max(rise, rise - this->Land(x + 2, y));
		this->Add(piece::GRAND_STEPS, this->At({x, y, rise}), WHITE, {fall / 1.5, wide, fall / 1.5});
	}
	/** Floor of a porch, on stones. */
	void Pad(double x0, double x1, double wide, double rise)
	{
		const int n = std::max(1, static_cast<int>(std::lround(wide / CITY_BAY)));
		const double down = this->art.base + rise + .4, k = wide / n / CITY_BAY, deep = (x1 - x0) / CITY_BAY;
		for (int i = 0; i < n; i++) { const double y = (i + .5) * wide / n - wide / 2; this->Add(piece::CITY_FOOT, this->At({x1, y, rise}), WHITE, {1, k, down / 2}); this->Add(piece::FLAT_ROOF, this->At({(x0 + x1) / 2, y, rise + .02}), Rgb(0xFFFFFF), {(x1 - x0) / 4, wide / n / 4, 1}); }
		for (double s : {-1.0, 1.0}) this->Add(piece::CITY_FOOT, this->At({(x0 + x1) / 2, s * wide / 2, rise}, s * Pi / 2), WHITE, {1, deep, down / 2});
	}

	void Hospital(double w, double d)
	{
		this->wood = Rgb(0x3E7F78);
		const V3 tint = this->Pick({0xE3BC8C, 0xD9A06E, 0xE8CFA6});
		const double front = d / 2 - 2, mid = w * .30, back = -d / 2;
		const int floors = std::max(2, this->art.floors);
		/* A middle part that comes forward, and two wings. */
		Block b{back, front, -mid / 2, mid / 2, floors, Ashlar, this->Pick({0xF0E4CC, 0xEADCC2})};
		b.odd = true;
		b.top = Top::Flat;
		b.pick = [=](int side, int floor, int i, int count) { if (side % 2 == 1) return floor == 0 ? 0 : Blank; if (floor == 0) return i == count / 2 ? 2 : 1; return i == count / 2 && side == 0 ? Balcony : Tall; };
		this->Build(b);
		for (int k : {-1, 1}) {
			Block wing{back + 1, front - 2.6, k < 0 ? -w / 2 : mid / 2, k < 0 ? -mid / 2 : w / 2, floors, Brick, tint};
			wing.pick = [=](int side, int floor, int i, int) { if (side == (k < 0 ? 1 : 3)) return -1; if (floor == 0) return 1; return side == 0 && i % 2 == 1 && floor < floors - 1 ? Balcony : Window; };
			wing.top = Top::Mansard;
			wing.closed[k < 0 ? 1 : 3] = true;
			this->Build(wing);
			this->Stand(piece::BIRCH, front - .2, k * w * .36, 1.0, .62);
			this->Stand(piece::BENCH, front - 1.9, k * w * .27);
			this->Stand(piece::FLOWERS, front - 1.7, k * w * .44);
			this->Stand(piece::HEDGE, front + 1.2, k * w * .30, 0);
			this->Stand(piece::HEDGE, front + 1.2, k * w * .42, 0);
		}
		const double z = b.High();
		this->Add(piece::CARE_SIGN, this->At({front + .14, 0, z - .28}), WHITE);
		this->Lamp({front + 1, 0, z - .3}, 10);
		this->Add(piece::CLOCK_GABLE, this->At({front + .1, 0, z + .1}));
		this->Clock({front + .19, 0, z + 1.85}, 0, 1.5);
		this->Add(piece::ROOF_HUT, this->At({back + 4, 0, z + .1}), Rgb(0xF0E4CC));
	}

	void Post(double w, double d)
	{
		this->wood = Rgb(0xE0A92E);
		Block b = this->Whole(w, d, Brick, this->Bricks());
		b.odd = true;
		b.pick = [=](int side, int floor, int i, int count) {
			if (floor == 0) return side == 0 ? (i == count / 2 ? 2 : 1) : side == 2 && i == 0 ? 4 : i % 2 == 0 ? 1 : 0;
			return side == 0 ? (i == count / 2 ? Balcony : Tall) : side == 2 || i % 2 == 0 ? Window : Blank;
		};
		this->Build(b);
		this->OnRoof(b, true);
		const double x = d / 2, z = b.High() + .1;
		this->Add(piece::CLOCK_GABLE, this->At({x + .1, 0, z}));
		this->Clock({x + .19, 0, z + 1.75}, 0, 1.5);
		for (double k : {-1.0, 1.0}) this->Add(piece::HORN_SIGN, this->At({x + .1, k * w * .3, CITY_BASE + .15}));
		this->Stand(piece::POST_BOX, x + .7, w * .22, 0);
		this->Stand(piece::BICYCLE, x + .5, -w * .30, Pi / 2);
	}

	void Market(double w, double d)
	{
		/* The hall lies along the street, or with its front to it when it is deeper. Its span is 16 m. */
		const V3 iron = this->Pick({0x3E7F78, 0x2F5D50, 0x4A6E8A, 0x8A3B3B});
		const bool along = w >= d;
		const double length = std::max(w, d) - 1.2, across = (std::min(w, d) - .8) / 16;
		const int n = std::max(1, static_cast<int>(std::lround(length / 4)));
		const double bay = length / n;
		const Frame hall = this->At({0, 0, .12}, along ? 0 : Pi / 2); // Its y runs along the hall.
		const double down = this->art.base + .5;
		for (int i = 0; i < n; i++) {
			const double y = (i + .5) * bay - length / 2;
			this->Add(piece::MARKET_ROOF, hall.Moved({0, y, 0}), iron, {across, bay / 4, 1});
			for (int side : {0, 1}) {
				const Frame f = hall.Turned(side * Pi).Moved({8 * across, side == 0 ? y : -y, 0});
				/* Doors for goods in the middle of a long side. */
				this->Add(piece::MARKET_SIDE, f, iron, {1, bay / 4, 1});
				this->Add(piece::CITY_FOOT, f, WHITE, {1, bay / CITY_BAY, down / 2});
			}
		}
		for (int side : {0, 1}) {
			const Frame f = hall.Turned(side == 0 ? Pi / 2 : -Pi / 2).Moved({length / 2 + .05, 0, 0});
			this->Add(piece::MARKET_FRONT, f, iron, {1, across, 1});
			for (int i = 0; i < 5; i++) this->Add(piece::CITY_FOOT, f.Moved({0, (i - 2) * 3.2 * across, 0}), WHITE, {1, across, down / 2});
			this->Lamp(this->Local(f, {2, 0, 3.4}), 12);
		}
		const V3 cloth[] = {Rgb(0xD9483B), Rgb(0x3E8E6A), Rgb(0x2F6FA8), Rgb(0xE0A030)};
		const double front = along ? 8 * across : length / 2, wide = along ? length : 16 * across;
		const int stalls = static_cast<int>(wide / 4.2);
		for (int i = 0; i < stalls; i++) { const double y = (i + .5) * wide / stalls - wide / 2; if ((!along && std::abs(y) < 5) || !StallOpen(this->art.trade, i, stalls)) continue; this->Stand(piece::STALL, front + 1.9, y + this->r.Around(.3), this->r.Around(.05), 1, cloth[(i + this->r.Below(2)) % 4]); }
	}

	void Museum(double w, double d)
	{
		this->wood = Rgb(0x5A4630);
		const double rise = 1.35, front = d / 2 - 6.6, back = -d / 2;
		const V3 tint = this->Pick({0xEADCC2, 0xE6D8BC, 0xE3D9C8});
		Block b{back, front, -w / 2, w / 2, std::max(2, this->art.floors), Ashlar, tint, Top::Flat};
		b.odd = true;
		b.z = rise;
		b.pick = [=](int side, int floor, int i, int count) { if (floor == 0) return i == count / 2 && side % 2 == 0 ? 2 : 1; return Tall; };
		this->Build(b);
		const double k = std::min(1.15, w * .42 / 13);
		this->Add(piece::PORTICO, this->At({front, 0, rise}), WHITE, {1, k, 1});
		this->Pad(front, front + 3.55, 13 * k + .2, rise);
		this->Steps(front + 3.55, 0, rise, 1.25);
		this->Add(piece::DOME, this->At({(front + back) / 2, 0, b.High() + .7}), WHITE, WHITE, 1.35);
		for (double s : {-1.0, 1.0}) {
			this->Flag({front + 4.6, s * w * .40, this->Land(front + 4.6, s * w * .40)});
			for (int i = 0; i < 2; i++) { this->Stand(piece::HEDGE, front + 1.6, s * (w * .29 + i * 2.6), 0); this->Stand(piece::FLOWERS, front + 2.6, s * (w * .29 + i * 2.6)); }
			this->Stand(piece::BENCH, front + 4.2, s * w * .30);
			this->Stand(piece::STREET_LAMP, front + 5.8, s * w * .24);
		}
	}

	void Theatre(double w, double d)
	{
		this->wood = Rgb(0x8A2F35);
		const double rise = .9, front = d / 2 - 5.4, back = -d / 2, stage = back + d * .36;
		const V3 tint = this->Pick({0xF1DDB8, 0xEBC9A6, 0xEFD9CB});
		Block b{stage, front, -w / 2, w / 2, std::max(2, this->art.floors), Ashlar, tint, Top::Flat};
		b.odd = true;
		b.z = rise;
		b.closed[2] = true;
		b.pick = [=](int side, int floor, int i, int count) { if (floor == 0) return side == 0 && std::abs(i - count / 2) < 2 ? 2 : 1; return side == 0 ? Tall : i % 2 == 0 ? Tall : Blank; };
		this->Build(b);
		/* The part for the stage is higher and has few windows. */
		Block high{back, stage, -w * .40, w * .40, b.floors + 1, Plaster, tint};
		high.pick = [=](int side, int floor, int i, int count) { if (floor == 0) return side == 2 && i == count / 2 ? 4 : 0; return side == 2 && floor == 1 ? Window : Blank; };
		this->Build(high);
		const double k = std::min(1.1, w * .56 / 13);
		this->Add(piece::PORTICO, this->At({front, 0, rise}), WHITE, {1, k, 1});
		this->Pad(front, front + 3.55, 13 * k + .2, rise);
		this->Steps(front + 3.55, 0, rise, 1.3);
		this->Add(piece::DOME, this->At({(front + stage) / 2, 0, b.High() + .5}), WHITE, WHITE, 1.1);
		for (double s : {-1.0, 1.0}) { this->Stand(piece::STREET_LAMP, front + 4.6, s * w * .36); this->Stand(piece::NOTICE, front + 2.4, s * w * .42); this->Stand(piece::TUB, front + 1.2, s * w * .40); }
		this->Lamp({front + 1.8, 0, rise + 5}, 16);
	}

	void Fire(double w, double d)
	{
		this->wood = Rgb(0xC4312B);
		const V3 tint = this->Bricks();
		Block b{-d / 2, d / 2, -w / 2, w / 2 - 3.6, std::max(2, this->art.floors), Brick, tint};
		b.closed[1] = true;
		b.pick = [=](int side, int floor, int i, int) { if (floor == 0) return side == 0 ? 4 : side == 2 ? 1 : i % 2 == 0 ? 1 : 0; return side == 0 ? Tall : i % 2 == 0 || side == 2 ? Window : Blank; };
		this->Build(b);
		/* The tower where hoses hang to dry. */
		Block tower{d / 2 - 3.6, d / 2, w / 2 - 3.6, w / 2, b.floors + 2, Brick, tint, Top::Tower};
		tower.pick = [=](int side, int floor, int, int) { if (floor == 0) return side == 0 ? 2 : 0; return floor == tower.floors - 1 ? Tall : side == 0 ? Window : Blank; };
		this->Build(tower);
		this->Clock({d / 2 + .06, w / 2 - 1.8, tower.High() - CITY_FLOOR - .28}, 0, .8);
		this->Flag({d / 2 + .5, w / 2 - .2, this->Land(d / 2 + .5, w / 2 - .2)}, .9);
		this->Stand(piece::BENCH, d / 2 + .6, w / 2 - 4.3);
	}

	/** Tables, plants and sunshades on a flat roof. */
	void Garden(double x0, double x1, double y0, double y1, double z)
	{
		const int nx = std::max(1, static_cast<int>((x1 - x0) / 2.6)), ny = std::max(1, static_cast<int>((y1 - y0) / 2.6));
		for (int i = 0; i < nx; i++) for (int k = 0; k < ny; k++) {
			const Frame f = this->At({x0 + (i + .5) * (x1 - x0) / nx, y0 + (k + .5) * (y1 - y0) / ny, z}, this->r.Below(2) * Pi / 2);
			const int what = this->r.Below(5);
			if (what <= 1) this->Add(piece::PLANTER, f); else if (what == 2) this->Add(piece::PARASOL, f, this->Pick({0xE9566A, 0xF5B93A, 0x4FB3A6, 0xF08A3C, 0xFFFFFF})); else if (what == 3) this->Add(piece::TUB, f);
		}
	}

	/** Colours of tall flats: many more of them, and most have a second tone in bands, in a stripe, or above. Always the same for one building. */
	void Tones(Block &b)
	{
		if (!this->art.tones) return;
		Random p(this->art.seed * 2 + 931);
		constexpr uint32_t WALLS[][2] = {{0xF7EFDC, 0xC9785A}, {0xEFE7DA, 0x7F9AA0}, {0xD9C3A5, 0xF4EBDC}, {0xB9CFC8, 0xF3EDDF}, {0xE2A78A, 0xF6E6D2}, {0xC98F74, 0xEBD9C2}, {0xDDE3DF, 0x8FA79A}, {0xF3E3C3, 0xA9B9A0}, {0xB8C6D3, 0xF2EEE6}, {0xD6B7A6, 0xF3E8DD}, {0xF5F1E8, 0xD9A24E}, {0xA9B79C, 0xEEE6D3}, {0xC7B9C9, 0xF3EDEA}, {0xE8D2B4, 0x9A6B52}};
		constexpr uint32_t WOODS[] = {0x4E7A6A, 0x3D5A73, 0xB8623E, 0x8A6A3E, 0x5C4A3E, 0xF4EFE6, 0x8C3F3A, 0x6F8F86};
		constexpr uint32_t SWEET[][2] = {{0xF6B8C8, 0xFFF3E6}, {0xA8DCCB, 0xFFF3E6}, {0xF9D77E, 0xE98BA6}, {0xB7C8F2, 0xFFF1DC}, {0xD9B8EA, 0xF9E3A2}, {0xFFE9D2, 0x7FC9C4}, {0xF4A48C, 0xFFF0DE}};
		const auto &w = this->art.clime == Clime::Toy ? SWEET[p.Below(7)] : WALLS[p.Below(14)];
		b.tint = Rgb(w[0]); b.second = Rgb(w[1]); b.pattern = p.Below(5);
		this->wood = Rgb(WOODS[p.Below(8)]);
	}

	/** Tall flats with deep balconies. */
	void Slab(double w, double d)
	{
		this->wood = this->Pick({0x4E7A6A, 0x3D5A73, 0xB8623E, 0x8A6A3E});
		const V3 tint = this->Pick({0xF7EFDC, 0xF0CFA4, 0xBFD8D2, 0xEDB79C, 0xF1DC9A});
		Block b{-d / 2, d / 2 - 1.2, -w / 2, w / 2, std::max(2, this->art.floors), Modern, tint, Top::Plain};
		this->Tones(b);
		const int style = this->r.Below(3), count = std::max(1, static_cast<int>(std::lround(w / CITY_BAY)));
		b.pick = [=](int side, int floor, int i, int) {
			if (floor == 0) return side == 0 ? (i == count / 2 ? 2 : 3) : side == 2 ? (i == 0 ? 4 : 1) : i % 2;
			if (side % 2 == 1) return i % 2 == 0 ? Window : Blank;
			if (side == 2) return i == count / 2 ? Tall : i % 2 == 0 ? Balcony : Window;
			return style == 0 ? (i == count / 2 ? Tall : Balcony) : style == 1 ? ((i + floor) % 2 == 0 ? Balcony : Tall) : i == 0 || i == count - 1 ? Balcony : Window;
		};
		this->Build(b);
		const double z = b.High() + .12;
		this->Add(piece::ROOF_HUT, this->At({-d * .28, w * .22, z}), tint);
		for (int i = 0; i < 3; i++) this->Add(piece::SUN_PANELS, this->At({-d * .22, -w * .32 + i * 2.3, z}));
		this->Garden(0, d / 2 - 2, -w / 2 + 1, w / 2 - 1, z);
		for (double k : {-1.0, 1.0}) this->Stand(piece::HEDGE, d / 2 - .2, k * w * .36, 0);
	}

	/** Flats that step back, with a garden on each step. */
	void Terraces(double w, double d)
	{
		this->wood = this->Pick({0x4E7A6A, 0xB8623E, 0x8A6A3E});
		const V3 tint = this->Pick({0xF7EFDC, 0xF1D3A8, 0xEFC3AA, 0xCFDDC4});
		const int floors = std::max(3, this->art.floors);
		double front = d / 2 - 1.1, left = -w / 2, right = w / 2, z = 0;
		int from = 0, step = 0;
		while (from < floors) {
			const int part = std::min(floors - from, step == 0 ? floors - 2 * ((floors - 1) / 2) + (floors > 5 ? 1 : 0) : 2);
			Block b{-d / 2, front, left, right, part, Modern, tint, Top::Plain};
			b.z = z;
			b.upper = step > 0;
			this->Tones(b);
			const int n = step;
			b.pick = [=](int side, int floor, int i, int count) { if (floor == 0 && n == 0) return side == 0 ? (i == count / 2 ? 2 : 3) : side == 2 ? 4 : 1; if (side == 0) return (i + floor + n) % 2 == 0 ? Balcony : Tall; return side == 2 ? (i % 2 == 0 ? Balcony : Window) : i % 2 == 0 ? Window : Blank; };
			this->Build(b);
			from += part;
			z = b.High();
			if (from >= floors) { this->Add(piece::ROOF_HUT, this->At({(front - d / 2) / 2, (left + right) / 2, z + .12}), tint); this->Garden(-d / 2 + .8, front - .8, left + .8, (left + right) / 2 - 2.2, z + .12); this->Garden(-d / 2 + .8, front - .8, (left + right) / 2 + 2.2, right - .8, z + .12); break; }
			const double back = 3.0, side = step % 2 == 0 ? 3.4 : 3.2;
			this->Garden(front - back + .4, front - .5, left + .6, right - .6, z + .12);
			if (step % 2 == 0) { this->Garden(-d / 2 + 1, front - back, right - side + .3, right - .5, z + .12); right -= side; } else { this->Garden(-d / 2 + 1, front - back, left + .5, left + side - .3, z + .12); left += side; }
			front -= back;
			step++;
		}
	}

	/** Four designs for towers. The last one is only built since 1995. */
	void Tower(double w, double d)
	{
		const int which = this->art.periods ? Random(this->art.seed ^ 0x70E3).Below(this->art.year >= 1995 ? 4 : 3) : 0;
		if (which == 0) this->Glass(w, d); else if (which == 1) this->StepTower(w, d); else if (which == 2) this->TwinTower(w, d); else this->GreenTower(w, d);
	}

	/** Trees and tubs on the land before a tower. */
	void TowerFoot(double w, double d) { for (double k : {-1.0, 1.0}) { this->Stand(piece::BIRCH, d / 2 + .1, k * w * .42, this->r.In(0, 6), .55); this->Stand(piece::TUB, d / 2 + .1, k * 3); } }

	/** A coloured frame around large windows, that gets narrower twice, with gardens on its steps. */
	void StepTower(double w, double d)
	{
		this->wood = this->Pick({0x3D5A73, 0x3C3F45, 0x8A5A2E});
		const int all = std::max(4, this->art.floors);
		Block b{-d / 2 + .4, d / 2 - .8, -w / 2 + .4, w / 2 - .4, 0, Modern, this->Pick({0xC9785A, 0xE2A78A, 0xD9B36A, 0x9DB5C4, 0xA9BFA8}), Top::Plain};
		b.odd = true;
		b.pick = [](int side, int floor, int i, int count) { return floor > 0 ? Tall : side % 2 == 0 ? (i == count / 2 ? 2 : 3) : 1; };
		for (int step = 0, from = 0; step < 3; step++) {
			const int to = step == 2 ? all : all * (step == 0 ? 5 : 8) / 10;
			b.floors = to - from;
			if (step > 0) { b.x0 += 1.6; b.x1 -= 2.4; b.y0 += 2.4; b.y1 -= 2.4; b.upper = true; b.pick = [](int, int, int, int) { return Tall; }; }
			this->Build(b);
			if (step < 2) { this->Garden(b.x1 - 2.1, b.x1 - .3, b.y0 + .6, b.y1 - .6, b.High() + .12); b.z = b.High(); from = to; }
		}
		this->Deco(b, Rgb(0xF4EBDC), true);
		this->Add(piece::ROOF_HUT, this->At({(b.x0 + b.x1) / 2, 0, b.High() + .12}), Rgb(0xF4EFE4));
		this->Flag({b.x1 - .8, 0, b.High() + .2}, 1.6);
		this->TowerFoot(w, d);
	}

	/** Two slim towers of glass, one higher than the other, with the door between them. */
	void TwinTower(double w, double d)
	{
		this->wood = Rgb(0x3C3F45);
		const int all = std::max(4, this->art.floors), high = this->r.Below(2);
		const V3 tint = this->Pick({0xBFE0E6, 0xD8E8DC, 0xF1DFC0, 0xC6D6EE});
		for (int n = 0; n < 2; n++) {
			Block b{-d / 2 + .4 + (n == high ? 0 : 3), d / 2 - .8 - (n == high ? 3 : 0), n == 0 ? -w / 2 + .4 : 1.3, n == 0 ? -1.3 : w / 2 - .4, n == high ? all : std::max(3, all * 7 / 10), Curtain, tint, Top::Plain};
			b.round = GLASS_ROUND;
			b.pick = [](int, int, int, int) { return 1; };
			this->Build(b);
			const double z = b.High() + .12, mid = (b.y0 + b.y1) / 2;
			if (n == high) { this->Add(piece::ROOF_HUT, this->At({b.x0 + 5, mid, z}), Rgb(0xF4EFE4)); for (int i = 0; i < 2; i++) this->Add(piece::SUN_PANELS, this->At({b.x1 - 4 - i * 3, mid, z})); }
			else this->Garden(b.x0 + 1.5, b.x1 - 1.5, b.y0 + 1.5, b.y1 - 1.5, z);
		}
		Block hall{-d / 2 + 5, d / 2 - 5, -1.3, 1.3, 2, Modern, Rgb(0xF4EBDC), Top::Plain};
		hall.closed[1] = hall.closed[3] = hall.joined[1] = hall.joined[3] = true;
		hall.pick = [](int, int floor, int, int) { return floor == 0 ? 2 : Tall; };
		this->Build(hall);
		this->TowerFoot(w, d);
	}

	/** Flats and offices with a garden before every second window, on a foot of glass. */
	void GreenTower(double w, double d)
	{
		this->wood = this->Pick({0x4E7A6A, 0x8A6A3E});
		const int all = std::max(5, this->art.floors);
		Block foot{-d / 2 + .4, d / 2 - .8, -w / 2 + .4, w / 2 - .4, 2, Curtain, Rgb(0xD8E8DC), Top::Plain};
		foot.round = GLASS_ROUND; foot.odd = true;
		foot.pick = [](int side, int floor, int i, int count) { return floor == 0 && side % 2 == 0 && i == count / 2 ? 2 : 1; };
		this->Build(foot);
		Block b = foot;
		b.x0 += 2.2; b.x1 -= 3; b.y0 += 3; b.y1 -= 3; b.z = foot.High(); b.floors = all - 2; b.upper = true; b.round = 0; b.finish = Modern;
		b.tint = this->Pick({0xF7EFDC, 0xF1D3A8, 0xEFC3AA, 0xCFDDC4});
		b.pick = [](int side, int floor, int i, int) { return side % 2 == 0 && (i + floor) % 4 == 0 ? Balcony : Tall; };
		this->Build(b);
		this->Garden(foot.x1 - 2.4, foot.x1 - .6, foot.y0 + 1.5, foot.y1 - 1.5, foot.High() + .12);
		this->Garden(b.x0 + 4.5, b.x1 - .8, b.y0 + .8, b.y1 - .8, b.High() + .12);
		this->Add(piece::ROOF_HUT, this->At({b.x0 + 2.4, 0, b.High() + .12}), b.tint);
		this->TowerFoot(w, d);
	}

	/** Tower of glass with round corners, a lift outside and a garden on the roof. */
	void Glass(double w, double d)
	{
		this->wood = WHITE;
		const V3 tint = this->Pick({0xBFE0E6, 0xD8E8DC, 0xF1DFC0, 0xC6D6EE});
		Block b{-d / 2 + .4, d / 2 - .8, -w / 2 + .4, w / 2 - .4, std::max(4, this->art.floors), Curtain, tint, Top::Plain};
		const int all = b.floors;
		b.floors = std::max(3, all * 3 / 5);
		b.round = GLASS_ROUND;
		b.odd = true;
		b.pick = [=](int side, int floor, int i, int count) { return floor == 0 && side % 2 == 0 && i == count / 2 ? 2 : 1; };
		this->Build(b);
		/* The upper part is narrower, with a garden around it. */
		Block top = b;
		top.x0 += 2.6; top.x1 -= 2.6; top.y0 += 2.6; top.y1 -= 2.6;
		top.floors = all - b.floors;
		top.z = b.High();
		top.upper = true;
		this->Build(top);
		for (int side = 0; side < 4; side++) {
			double length;
			const Frame f = this->Side(b, side, length).Moved({0, 0, b.High() - b.z});
			for (int i = 0; i < 6; i++) { const Frame at = f.Moved({-1.35, (i - 2.5) * (length - 5) / 6, .1}); if (this->r.Chance(.3)) this->Add(piece::PARASOL, at, this->Pick({0xE9566A, 0xF5B93A, 0x4FB3A6, 0xFFFFFF}), WHITE, .8); else this->Add(i % 3 == 1 ? piece::BUSH : piece::PLANTER, at); }
		}
		const double z = b.High();
		const double roof = top.High() + .1;
		/* The lift goes up on the side of -y, in the middle. */
		const Frame lift = this->At({(b.x0 + b.x1) / 2, b.y0 - .05, 0}, -Pi / 2);
		for (int i = 0; i * 4 < z; i++) this->Add(piece::LIFT_RAIL, lift.Moved({0, 0, i * z / std::ceil(z / 4)}), WHITE, {1, 1, z / std::ceil(z / 4) / 4});
		this->out.moving.push_back({Mover::Way::Lift, {piece::LIFT_CAR, lift.Moved({0, 0, .2}), 1, WHITE, WHITE}, 1.6, z - 3.2, this->r.In(0, 30), 0});
		this->Add(piece::ROOF_HUT, this->At({-2, 0, roof}), Rgb(0xF4EFE4), {1.4, 1.5, 1.3});
		this->Garden(1, d / 2 - 4.6, -w / 2 + 4.4, w / 2 - 4.4, roof);
		for (int i = 0; i < 4; i++) this->Add(piece::SUN_PANELS, this->At({-d / 2 + 5, -w * .20 + i * 2.6, roof}));
		for (double k : {-1.0, 1.0}) { this->Stand(piece::BIRCH, d / 2 + .1, k * w * .42, this->r.In(0, 6), .55); this->Stand(piece::TUB, d / 2 + .1, k * 3); }
	}

	void Super(double w, double d)
	{
		this->wood = this->Pick({0x3E8E6A, 0xD9483B, 0x2F6FA8});
		const V3 tint = Rgb(0xF7F0E0);
		const double front = d / 2 - 7.5;
		Block b{-d / 2, front, -w / 2, w / 2, 1, Modern, tint, Top::Plain};
		b.odd = true;
		b.pick = [=](int side, int, int i, int count) { return side == 0 ? (i == count / 2 ? 2 : 3) : side == 2 ? (i % 4 == 1 ? 4 : 0) : i < 2 ? 1 : 0; };
		this->Build(b);
		const double z = b.High();
		this->Add(piece::MARKET_SIGN, this->At({front + .2, w * .22, z + .1}), this->wood);
		for (int i = 0; i < static_cast<int>(w / 3); i++) if (i % 4 != 3) this->Add(piece::SUN_PANELS, this->At({-d * .2, -w / 2 + 2 + i * 2.7, z + .12}));
		for (int i = 0; i < static_cast<int>(w / CITY_BAY); i++) this->Add(piece::AWNING, this->At({front + .18, (i + .5) * w / static_cast<int>(w / CITY_BAY) - w / 2, 3.0}), this->wood * 1.2, {1, 1.05, 1});
		/* Paving and places for cars. It begins level at the doors, and comes down to the land at the road. */
		const bool lies = this->art.settled && this->art.ground;
		const int nx = lies ? 4 : 2, ny = std::max(2, static_cast<int>(w / 4));
		const double deep = 7.4, one = deep / nx;
		auto high = [&](double x, double y) { if (!lies) return .05; const double t = std::clamp((x - front - .8) / (deep - 1.2), 0.0, 1.0); return .05 + (this->Land(x, y) + .02) * t * t * (3 - 2 * t); };
		auto put = [&](int piece, double x, double y, V3 stretch) {
			Frame f = this->At({x, y, high(x, y) - .05});
			if (lies) {
				const double sx = one * stretch.x / 2, sy = 1.2, zx = (high(x + sx, y) - high(x - sx, y)) / (2 * sx), zy = (high(x, y + sy) - high(x, y - sy)) / (2 * sy);
				const V3 z = Norm({-zx, -zy, 1}), u = Norm(V3{1, 0, 0} - z * z.x), v = Cross(z, u);
				const Frame &a = this->art.frame;
				f.x = a.Way(u); f.y = a.Way(v); f.z = a.Way(z);
			}
			f.o.z += piece == piece::PARK_LINE ? .055 : .05;
			this->Add(piece, f, WHITE, piece == piece::FLAT_ROOF ? V3{one / 4 * (lies ? 1.02 : 1), w / ny / 4 * (lies ? 1.01 : 1), 1} : stretch);
		};
		for (int i = 0; i < nx; i++) for (int k = 0; k < ny; k++) put(piece::FLAT_ROOF, front + (i + .5) * one, (k + .5) * w / ny - w / 2, {1, 1, 1});
		for (int k = 0; k <= static_cast<int>(w / 2.8); k++) if (std::abs(k * 2.8 - w / 2) > 3.2) put(piece::PARK_LINE, front + 5.0, k * 2.8 - w / 2 + .1, {1, 1, 1});
		/* A wall where its sides stand above the land. */
		if (lies) for (double k : {-1.0, 1.0}) for (int i = 0; i < nx; i++) {
			const double x = front + (i + .5) * one, y = k * w / 2, gap = high(x - one / 2, y) - .02 - std::min(this->Land(x - one / 2, y), this->Land(x + one / 2, y));
			if (gap > .12) this->Add(piece::CITY_FOOT, this->At({x, y, high(x + one / 2, y) - .03}, k * Pi / 2), WHITE, {1, one / CITY_BAY, (gap + .4) / 2});
		}
		this->Add(piece::TROLLEYS, this->At({front + 1.3, -w * .17, high(front + 1.3, -w * .17)}));
		this->Add(piece::TROLLEYS, this->At({front + 1.3, w * .36, high(front + 1.3, w * .36)}));
		for (double k : {-1.0, 1.0}) { const double z2 = high(front + 6.9, k * 2.6); this->Add(piece::STREET_LAMP, this->At({front + 6.9, k * 2.6, z2})); this->Lamp({front + 6.9, k * 2.6, z2 + 3.35}, 11); this->Stand(piece::APPLE, front + 6.2, k * (w / 2 - .8), 0, .6); }
	}

	void Stadium(double w, double d)
	{
		constexpr double DEPTH = 12.5, BAY = 6;
		const V3 club = this->Pick({0xD9483B, 0x2F6FA8, 0x3E8E6A, 0xE0A030, 0x7A4FA0});
		const double lx = d / 2 - DEPTH - .6, ly = w / 2 - DEPTH - .6; // Half of the field. It lies along x.
		/* Grass in stripes, and white lines. */
		const int nx = std::max(2, static_cast<int>(std::lround(lx / 4))), ny = std::max(2, static_cast<int>(std::lround(ly / 4)));
		const double tx = 2 * lx / nx, ty = 2 * ly / ny;
		for (int i = 0; i < nx; i++) for (int k = 0; k < ny; k++) this->Add(piece::LAWN, this->At({-lx + (i + .5) * tx, -ly + (k + .5) * ty, 0}), i % 2 == 0 ? Rgb(0xFFFFFF) : Rgb(0xDDE8C8), {tx / 8, ty / 8, 1});
		const double fx = lx - 2.6, fy = ly - 2.2;
		auto line = [&](V3 a, V3 b) { const double length = Len(b - a); const int n = std::max(1, static_cast<int>(std::lround(length / 5))); for (int i = 0; i < n; i++) { const V3 p = Mix(a, b, (i + .5) / n); this->Add(piece::PARK_LINE, this->At(p + V3{0, 0, .035}, std::atan2(b.y - a.y, b.x - a.x)), WHITE, {length / n / 4.4, 1, 1}); } };
		for (double k : {-1.0, 1.0}) {
			line({-fx, k * fy, 0}, {fx, k * fy, 0});
			line({k * fx, -fy, 0}, {k * fx, fy, 0});
			line({k * fx, -8, 0}, {k * (fx - 8), -8, 0}); line({k * fx, 8, 0}, {k * (fx - 8), 8, 0}); line({k * (fx - 8), -8, 0}, {k * (fx - 8), 8, 0});
			this->Add(piece::GOAL, this->At({k * fx, 0, .03}, k > 0 ? Pi : 0));
			for (double q : {-1.0, 1.0}) this->Add(piece::LIGHT_MAST, this->At({k * (d / 2 - 6), q * (w / 2 - 6), 5.2}, std::atan2(-q * w, -k * d)));
			for (double q : {-1.0, 1.0}) this->Lamp({k * (d / 2 - 8), q * (w / 2 - 8), 20}, 60);
		}
		line({0, -fy, 0}, {0, fy, 0});
		this->Add(piece::CIRCLE, this->At({0, 0, .035}));
		/* Stands on four sides, with a brick tower on each corner. */
		const double down = this->art.base + .4;
		for (int side = 0; side < 4; side++) {
			const double away = side % 2 == 0 ? lx + .6 : ly + .6, length = 2 * (side % 2 == 0 ? ly + .6 : lx + .6);
			const Frame f = this->At({0, 0, 0}, side * Pi / 2 + Pi).Moved({-away, 0, 0}); // x looks to the field.
			const int n = std::max(1, static_cast<int>(std::lround(length / BAY)));
			for (int i = 0; i < n; i++) {
				const double k = length / n / BAY;
				const Frame at = f.Moved({0, (i + .5) * length / n - length / 2, 0});
				this->Add(piece::STAND, at, club, {1, k, 1});
				for (int half = 0; half < 2; half++) this->Add(piece::CITY_FOOT, at.Moved({-DEPTH + .2, (half - .5) * length / n / 2, 0}).Turned(Pi), WHITE, {1, length / n / 2 / CITY_BAY, down / 2});
			}
			const Frame c = f.Moved({-DEPTH / 2, length / 2 + DEPTH / 2, 0});
			this->Add(piece::STAND_CORNER, c, club, {1, 1, 1});
			for (int turn = 0; turn < 4; turn++) for (int half = -1; half <= 1; half++) this->Add(piece::CITY_FOOT, c.Turned(turn * Pi / 2).Moved({6.0, half * 4.0, 0}), WHITE, {1, 1.25, down / 2});
			this->Flag(this->Local(c, {side % 2 == 0 ? -3.0 : 3.0, 3.0, 5.2}), 1);
		}
		this->Add(piece::SCORE_BOARD, this->At({-lx - 9.5, 0, 9.1}), club);
	}

	/** Ground that follows the land: tiles that lean. */
	void Tiles(int piece, double x0, double x1, double y0, double y1, double size, V3 tint, double lift)
	{
		const int nx = std::max(1, static_cast<int>(std::lround((x1 - x0) / size))), ny = std::max(1, static_cast<int>(std::lround((y1 - y0) / size)));
		const double w = (x1 - x0) / nx, d = (y1 - y0) / ny;
		for (int i = 0; i < nx; i++) for (int k = 0; k < ny; k++) this->Lean(piece, x0 + (i + .5) * w, y0 + (k + .5) * d, w, d, tint, {w / size, d / size, 1}, lift);
	}
	/** One piece that lies flat on the land. */
	void Lean(int piece, double x, double y, double w, double d, V3 tint, V3 stretch, double lift)
	{
		const double ax = (this->Land(x + w / 2, y) - this->Land(x - w / 2, y)) / w, ay = (this->Land(x, y + d / 2) - this->Land(x, y - d / 2)) / d;
		Frame f = this->At({x, y, (this->Land(x + w / 2, y) + this->Land(x - w / 2, y) + this->Land(x, y + d / 2) + this->Land(x, y - d / 2)) / 4 + lift});
		const V3 z = Norm({-ax, -ay, 1}), u = Norm(V3{1, 0, 0} - z * z.x), v = Cross(z, u);
		const Frame &a = this->art.frame;
		f.x = a.Way(u); f.y = a.Way(v); f.z = a.Way(z);
		this->Add(piece, f, tint, stretch);
	}

	void Square(double w, double d)
	{
		this->Tiles(piece::PAVING, -d / 2, d / 2, -w / 2, w / 2, 2, WHITE, .03);
		const int what = this->r.Below(3);
		if (what == 0) { this->Stand(piece::FOUNTAIN, 0, 0); this->out.moving.push_back({Mover::Way::Lift, {piece::SPOUT, this->At({0, 0, this->Land(0, 0) + 2.55}), 1, WHITE, WHITE}, .35, .12, 0, 0}); }
		else if (what == 1) this->Stand(piece::STATUE, 0, 0, 0);
		else this->Stand(piece::BANDSTAND, 0, 0, this->r.Below(8) * Pi / 4);
		const V3 cloth[] = {Rgb(0xD9483B), Rgb(0x3E8E6A), Rgb(0x2F6FA8), Rgb(0xE0A030)};
		for (double a : {-1.0, 1.0}) for (double b : {-1.0, 1.0}) {
			const double x = a * (d / 2 - 3.2), y = b * (w / 2 - 3.2);
			this->Stand(this->r.Chance(.5) ? piece::OAK : piece::BEECH, x, y, this->r.In(0, 6), .72);
			this->Stand(piece::ROUND_BENCH, x, y);
			this->Stand(piece::STREET_LAMP, a * (d / 2 - 6.6), b * (w / 2 - 1.2));
			this->Lamp({a * (d / 2 - 6.6), b * (w / 2 - 1.2), 3.4}, 11);
			this->Stand(piece::BENCH, a * 4.6, b * 2.2, a > 0 ? Pi : 0);
			this->Stand(piece::TUB, a * 5.4, b * 4.6);
		}
		this->Stand(piece::KIOSK, -d / 2 + 2.6, -w * .16, 0, 1, cloth[this->r.Below(4)]);
		this->Stand(piece::AD_COLUMN, d / 2 - 1.6, w * .22, this->r.In(0, 6));
		if (this->art.trade < 0) { for (int i = 0; i < 3; i++) this->Stand(piece::STALL, -d / 2 + 2.2, w * .02 + i * 3.4, 0, 1, cloth[i]); return; }
		/* The more there is in the shops, the more stalls: first where they always were, then along both sides. */
		const int row = std::clamp(static_cast<int>((d - 15.5) / 3.5) + 1, 0, 6), all = 3 + 2 * row;
		for (int i = 0; i < all && StallOpen(this->art.trade, i, all); i++) {
			const int k = (i - 3) / 2; const double side = i % 2 ? 1 : -1;
			const Frame f = i < 3 ? Frame{{-d / 2 + 2.2, w * .02 + i * 3.4, 0}} : Frame{{(k - (row - 1) / 2.0) * 3.5, side * (w / 2 - 2.3), 0}}.Turned(-side * Pi / 2);
			this->Stand(piece::STALL, f.o.x, f.o.y, std::atan2(f.x.y, f.x.x), 1, cloth[i % 4]);
			if (this->r.Chance(.35 + .5 * this->art.trade)) { const V3 q = f.At({-.2, 1.65, 0}); const int goods[] = {piece::FRUIT_BOXES, piece::CRATES, piece::SACKS, piece::BARREL}; this->Stand(goods[this->r.Below(4)], q.x, q.y, this->r.In(0, 6), .8); }
		}
	}

	void Park(double w, double d)
	{
		/* Two paths that cross, with something on their crossing. */
		auto path = [&](V3 a, V3 b) { const double length = Len(b - a); const int n = std::max(1, static_cast<int>(length / 2)); for (int i = 0; i < n; i++) { const V3 p = Mix(a, b, (i + .5) / n); if (std::hypot(p.x, p.y) > 4.6) this->Lean(piece::FLAT_ROOF, p.x, p.y, std::abs(b.x - a.x) > 1 ? length / n : 2.2, std::abs(b.x - a.x) > 1 ? 2.2 : length / n, WHITE, std::abs(b.x - a.x) > 1 ? V3{length / n / 4, .55, 1} : V3{.55, length / n / 4, 1}, .035); } };
		path({-d / 2, 0, 0}, {d / 2, 0, 0});
		path({0, -w / 2, 0}, {0, w / 2, 0});
		this->Stand(this->r.Chance(.5) ? piece::BANDSTAND : piece::FOUNTAIN, 0, 0);
		/* Quarters: a pond, a playground, a rose garden and trees. */
		const int turn = this->r.Below(4);
		const double qx = d / 4 + .6, qy = w / 4 + .6;
		for (int q = 0; q < 4; q++) {
			const int k = (q + turn) % 4;
			const double sx = k == 0 || k == 3 ? 1 : -1, sy = k < 2 ? 1 : -1, x = sx * qx, y = sy * qy;
			switch (q) {
				case 0:
					this->Add(piece::POND, this->At({x, y, this->Land(x, y)}, Pi / 2), WHITE, {.78, .78, 1});
					this->Stand(piece::WILLOW, x + sx * 4.8, y + sy * 6.2, 1, .7);
					this->Stand(piece::BENCH, x - sx * 5.2, y, sx > 0 ? 0 : Pi);
					break;
				case 1:
					this->Stand(piece::SLIDE, x + 1.5, y + 2.6, this->r.In(0, 6));
					this->Stand(piece::SWING, x - 1.8, y - 3.4, 0, 1, Rgb(0xD9483B));
					this->Stand(piece::SANDPIT, x + 2.6, y - 2.8);
					this->Stand(piece::BENCH, x - 4.6, y + 2.6);
					this->Stand(piece::BEECH, x + sx * 4.6, y + sy * 6.4, 2, .75);
					break;
				case 2:
					for (int i = 0; i < 3; i++) this->Stand(piece::ROSE_ARCH, x, y + (i - 1) * 3.2, Pi / 2);
					for (int i = 0; i < 8; i++) { const double a = i < 4 ? -1 : 1, fy = y + (i % 4 - 1.5) * 2.6; this->Stand(i % 2 == 0 ? piece::FLOWERS : piece::BUSH, x + a * 2.6, fy, this->r.In(0, 6), 1.2); }
					this->Stand(piece::STATUE, x, y + sy * 6.6, 0, .62);
					break;
				default:
					for (int i = 0; i < 5; i++) { const int tree[] = {piece::OAK, piece::BIRCH, piece::BEECH, piece::APPLE, piece::PINE}; const double tx = x + (i % 2 - .5) * 6 + this->r.Around(.8), ty = y + (i - 2) * 2.9, yaw = this->r.In(0, 6), size = this->r.In(.7, .95); this->Stand(tree[i], tx, ty, yaw, size); }
					this->Stand(piece::TABLE, x, y + 1.2, 0, 1, Rgb(0x3E8E6A));
					break;
			}
			this->Stand(piece::STREET_LAMP, sx * 5.6, sy * 1.7);
			this->Lamp({sx * 5.6, sy * 1.7, 3.4}, 11);
			this->Stand(piece::BENCH, sx * (d / 2 - 4.5), sy * 1.9, sy > 0 ? -Pi / 2 : Pi / 2);
		}
		/* A hedge around it, open where the paths come in. */
		for (int side = 0; side < 4; side++) {
			const double away = side % 2 == 0 ? d / 2 - .3 : w / 2 - .3, half = side % 2 == 0 ? w / 2 : d / 2, a = side * Pi / 2;
			const int n = static_cast<int>((half - 1.8) / 1.5);
			for (int k : {-1, 1}) for (int i = 0; i < n; i++) { const double at = k * (1.8 + (i + .5) * 1.5); this->Stand(piece::HEDGE, away * std::cos(a) - at * std::sin(a), away * std::sin(a) + at * std::cos(a), a); }
		}
	}

	/** Boards and bricks from the kit of industries, with a hoist. */
	void Warehouse(double w, double d)
	{
		WorksArt works;
		works.style = Style::Mill;
		works.seed = this->art.seed;
		works.parts = {{Part::Hall, this->art.frame.o, std::atan2(this->art.frame.x.y, this->art.frame.x.x) + Pi / 2, w, d, CITY_BASE + this->art.floors * 3.3}};
		if (this->art.settled && this->art.ground) {
			works.settled = true;
			works.ground = [f = this->art.frame, land = this->art.ground](double x, double y) { const V3 p = V3{x, y, f.o.z} - f.o; return f.o.z + land(Dot(p, f.x), Dot(p, f.y)); };
		}
		WorksLook look = BuildWorks(works);
		this->out.still.insert(this->out.still.end(), look.still.begin(), look.still.end());
		this->out.marks.insert(this->out.marks.end(), look.marks.begin(), look.marks.end());
	}

	/* Stations. */
	void In(int piece, V3 at, double yaw = 0, V3 tint = WHITE, double scale = 1) { this->Add(piece, this->At(at + V3{0, 0, this->floor}, yaw), tint, WHITE, scale); }
	/** Clock of which the hands point up: the game turns them. */
	void Dial(V3 at, double yaw, double size)
	{
		const V3 out{std::cos(yaw), std::sin(yaw), 0};
		this->In(piece::WALL_CLOCK, at, yaw, WHITE, size);
		this->In(piece::HAND_HOUR, at + out * (.14 * size), yaw, WHITE, size);
		this->In(piece::HAND_MINUTE, at + out * (.15 * size), yaw, WHITE, size);
	}
	void WallLamp(V3 at, double yaw, double size = 1) { this->In(piece::WALL_LAMP, at, yaw, WHITE, size); this->Lamp(at + V3{.3 * std::cos(yaw), .3 * std::sin(yaw), this->floor}, 6); }
	/** Steps down to the street. */
	void Down(double x, double y, double z, double wide)
	{
		const double drop = this->floor + z - this->Land(x + .5, y);
		const int count = std::clamp(static_cast<int>(std::ceil(drop / .17 - .3)), 0, 16);
		for (int i = 0; i < count; i++) for (int k = 0; k < static_cast<int>(wide / 1.3 + .5); k++) this->In(piece::STEP, {x + i * .30, y + (k - (static_cast<int>(wide / 1.3 + .5) - 1) / 2.0) * 1.3, z - .02 - i * .17});
	}

	void Halt()
	{
		V3 wall = this->Pick({0xE7B25E, 0xB9543F, 0x7FA08C, 0x8FB3BE, 0xE9D7B0});
		if (this->varied) wall = this->clime == Clime::Toy ? this->Pick({0xF29BB8, 0x8FD0C8, 0xF4C95D, 0xB9A2E0, 0x9CCB6E, 0xF2A65A}) : this->Pick({0xE7B25E, 0xB9543F, 0x7FA08C, 0x8FB3BE, 0xE9D7B0, 0xC98A5C, 0x6E8FA6, 0xF1EADA, 0x9AA86C, 0xD08E7A});
		this->In(piece::STATION_HALT, {}, 0, wall);
		for (double k : {-1.0, 1.0}) {
			this->Dial({k < 0 ? -4.74 : .09, 0, 3.98}, k > 0 ? 0 : Pi, .62);
			this->In(piece::NAME_SIGN, {k < 0 ? -4.76 : .11, 0, 2.93}, k > 0 ? 0 : Pi, this->accent, .8);
			for (double q : {-1.0, 1.0}) {
				this->WallLamp({k < 0 ? -3.80 : -.60, q * 2.05, 2.0}, k > 0 ? 0 : Pi, .85);
				this->In(piece::FLOWER_BOX, {k < 0 ? -3.70 : -.70, q * 3.275, 1.02}, k > 0 ? 0 : Pi, this->accent, .9);
			}
		}
		this->In(piece::TUB, {-4.3, 4.6, .12}); this->In(piece::LUGGAGE, {-4.25, -3.3, .12}, Pi / 2, Rgb(0xB5793F), .85);
		if (this->varied) this->HaltGarden(); else this->PlainGarden();
	}
	void PlainGarden()
	{
		/* A garden to the street with a path to the passage. */
		this->Down(.12, 0, .12, 2.6);
		for (int i = 0; i < 2; i++) this->Stand(piece::LIGHT_PATH, 1.7 + i * 1.7, 0);
		const V3 paint = Rgb(0xFBF7EA);
		for (double k : {-1.0, 1.0}) {
			for (int i = 0; i < 3; i++) this->Slope(piece::PICKETS, 3.8, k * (1.65 + i * 1.5), Pi / 2 * 0, paint);
			for (double x : {.95, 2.45}) this->Slope(piece::PICKETS, x + .6, k * 5.4, Pi / 2, paint);
			for (int i = 0; i < 7; i++) { const double y = k * (1.5 + i * .55), turn = this->r.In(0, 6), size = this->r.In(.8, 1.15); const bool bush = this->r.Chance(.35); this->Stand(bush ? piece::BUSH : piece::FLOWERS, .55, y, turn, size); }
			for (int i = 0; i < 4; i++) { const double y = k * (1.5 + i * 1.0) + this->r.Around(.2), turn = this->r.In(0, 6); this->Stand(piece::FLOWERS, 3.3, y, turn, .9); }
		}
		this->Stand(piece::BENCH, 1.7, -2.9, 0, 1, this->accent);
		this->Stand(piece::BICYCLE, 2.2, 1.35, .2, 1, this->Wood());
		this->Stand(piece::NOTICE, 3.5, 4.3, 0);
		this->Stand(this->r.Chance(.5) ? piece::BIRCH : piece::APPLE, 1.3, -7.6, this->r.In(0, 6), .72);
		this->Stand(piece::HAZEL, 1.2, 7.4, this->r.In(0, 6), .8);
	}
	/** The same garden with another fence, other plants and other things. */
	void HaltGarden()
	{
		this->Down(.12, 0, .12, 2.6);
		for (int i = 0; i < 2; i++) this->Stand(piece::LIGHT_PATH, 1.7 + i * 1.7, 0);
		const bool jungle = this->clime == Clime::Hot, cold = this->clime == Clime::Cold, toy = this->clime == Clime::Toy;
		const int fence = this->r.Chance(.45) ? piece::HEDGE : piece::PICKETS, tree = toy ? (this->r.Chance(.5) ? piece::LOLLY : piece::CONE) : cold ? (this->r.Chance(.5) ? piece::SPRUCE : piece::BIRCH) : jungle ? piece::PALM : this->r.Chance(.33) ? piece::BIRCH : this->r.Chance(.5) ? piece::APPLE : piece::POPLAR;
		const V3 paint = toy ? this->Pick({0xF29BB8, 0x8FD0C8, 0xF4C95D}) : this->Pick({0xFBF7EA, 0xFBF7EA, 0xB08A5C, 0x7FA08C, 0xC9D8DC});
		const double beds = this->r.Unit();
		if (this->r.Chance(.8)) for (double k : {-1.0, 1.0}) {
			if (fence == piece::HEDGE) { for (int i = 0; i < 2; i++) this->Stand(piece::HEDGE, 3.8, k * (2.0 + i * 2.0)); this->Stand(piece::HEDGE, 2.8, k * 5.3, Pi / 2); }
			else { for (int i = 0; i < 3; i++) this->Slope(piece::PICKETS, 3.8, k * (1.65 + i * 1.5), 0, paint); for (double x : {.95, 2.45}) this->Slope(piece::PICKETS, x + .6, k * 5.4, Pi / 2, paint); }
		}
		for (double k : {-1.0, 1.0}) {
			if (beds < .25) { this->Stand(piece::VEGETABLES, 1.7, k * 3.2, 0, .9); continue; }
			for (int i = 0; i < 7; i++) { const double y = k * (1.5 + i * .55), turn = this->r.In(0, 6), size = this->r.In(.8, 1.15); const bool bush = this->r.Chance(beds < .5 ? .8 : .3); this->Stand(jungle && bush ? piece::FERN : bush ? piece::BUSH : piece::FLOWERS, .55, y, turn, size); }
			if (beds > .7) for (int i = 0; i < 4; i++) { const double y = k * (1.5 + i * 1.0) + this->r.Around(.2), turn = this->r.In(0, 6); this->Stand(piece::FLOWERS, 3.2, y, turn, .9); }
		}
		if (beds >= .25) this->Stand(this->r.Chance(.5) ? piece::BENCH : piece::CAFE_SET, 2.0, -2.9, 0, 1, this->accent);
		this->Stand(this->r.Chance(.6) ? piece::BICYCLE : piece::MENU_BOARD, 2.2, 1.35, .2, 1, this->Wood());
		this->Stand(piece::NOTICE, 3.4, 4.3, 0);
		this->Stand(tree, 1.3, -7.6, this->r.In(0, 6), tree == piece::PALM ? .6 : .66);
		const int other = this->r.Below(3);
		if (other == 0) this->Stand(cold ? piece::LOG_STACK : piece::WATER_PUMP, 1.4, 7.4, 0, cold ? .3 : 1); else this->Stand(other == 1 ? tree : jungle ? piece::FERN : piece::HAZEL, 1.2, 7.4, this->r.In(0, 6), .7);
	}
	/** One part of a station from the kit of halls. Its ridge runs along x or y. `shut` has a bit for each side that another part covers; `pick` says what stands in a bay: 0 a blank wall, 1 a window, 2 a door, Gate or Display. */
	struct Room { double x0, x1, y0, y1; int floors; bool across; int shut; double rise; };
	static constexpr int Gate = 8, Display = 9, Pane = 10, Entry = 11; ///< Display: the window of a shop. Pane and Entry: a wide window and a door of glass, in any wall.
	void Kit(const Room &q, int walls, int roof, V3 paint, V3 tiles, const SafeFunction<int(int side, int floor, int i, int count)> &pick)
	{
		const bool brick = walls == piece::BRICK_BLANK;
		const double z = this->floor + .12, down = this->art.base + z + .4, storey = brick ? 3.35 : 3.15;
		const int deep = std::max(1, static_cast<int>(std::ceil(down / 2.6)));
		for (int side = 0; side < 4; side++) {
			if (q.shut >> side & 1) continue;
			const double length = side % 2 == 0 ? q.y1 - q.y0 : q.x1 - q.x0, yaw = side * Pi / 2;
			const V3 at[] = {{q.x1, (q.y0 + q.y1) / 2, z}, {(q.x0 + q.x1) / 2, q.y1, z}, {q.x0, (q.y0 + q.y1) / 2, z}, {(q.x0 + q.x1) / 2, q.y0, z}};
			const Frame f = this->At(at[side], yaw);
			const int count = std::max(1, static_cast<int>(std::lround(length / 2.75)));
			const double wide = length / count;
			WallFoot wall{f, length / 2, q.floors * storey, {}, {}};
			for (int i = 0; i < count; i++) {
				const Frame bay = f.Moved({0, (i + .5) * wide - length / 2, 0});
				for (int n = 0; n < deep; n++) this->Add(piece::CITY_FOOT, bay.Moved({0, 0, -down * n / deep}), WHITE, {1, wide / CITY_BAY, down / deep / 2});
				for (int floor = 0; floor < q.floors; floor++) {
					const int what = pick(side, floor, i, count);
					if (what > 0) wall.gaps.push_back({(i + .5) * wide - length / 2, what == 1 ? .9 : wide / 2, what == 1 ? .8 : -9, floor * storey + 3.1});
					if (what == Display) { this->Add(piece::BASE_SHOP, bay.Moved({0, 0, floor * storey}), this->accent, {1, wide / CITY_BAY, storey / CITY_BASE}); this->Lamp(this->Local(bay, {1.2, 0, 2.6}), 6); continue; }
					if (what == Pane || what == Entry) { this->Add(what == Pane ? piece::MODERN_WALL + Tall : piece::MODERN_BASE + 2, bay.Moved({0, 0, floor * storey}), what == Pane ? paint : this->accent, {1, wide / CITY_BAY, storey / (what == Pane ? CITY_FLOOR : CITY_BASE)}); if (what == Entry) this->Lamp(this->Local(bay, {.9, 1.2, 2.5}), 7); continue; }
					if (what == Gate && this->art.year >= 1960) { this->Add(piece::MODERN_BASE + 4, bay.Moved({0, 0, floor * storey}), this->accent, {1, wide / CITY_BAY, storey / CITY_BASE}); continue; }
					this->Add(what == Gate && brick ? piece::WOOD_GATE : walls + (what == Gate ? piece::WOOD_GATE - piece::WOOD_BLANK : what), /* The gate of bricks is two floors high. */ bay.Moved({0, 0, floor * storey}), paint, {1, wide / BAY_WIDE, storey / STOREY});
					if (what == 2) this->Lamp(at[side] + V3{std::cos(yaw), std::sin(yaw), 2.6}, 7);
				}
				if (brick) this->Add(piece::CORNICE, bay.Moved({0, 0, q.floors * storey}), paint, {1, wide / BAY_WIDE, 1});
			}
			if (this->art.grass + this->art.vines > 0 && !(side == 1 && this->art.right) && !(side == 3 && this->art.left)) this->Grow(wall, side, 0);
			if (!(q.shut >> (side + 1) % 4 & 1)) for (int floor = 0; floor < q.floors; floor++) this->Add(walls + (brick ? piece::BRICK_CORNER - piece::BRICK_BLANK : piece::WOOD_CORNER - piece::WOOD_BLANK), f.Moved({0, length / 2, floor * storey}), paint, {1, 1, storey / STOREY});
		}
		/* The roof. */
		const double span = q.across ? q.y1 - q.y0 : q.x1 - q.x0, run = q.across ? q.x1 - q.x0 : q.y1 - q.y0, top = z + q.floors * storey;
		const Frame ridge = this->At({(q.x0 + q.x1) / 2, (q.y0 + q.y1) / 2, top}, q.across ? Pi / 2 : 0); // Its y runs along the ridge.
		const double length = run + (brick ? -.30 : .50);
		const int parts = std::max(1, static_cast<int>(std::lround(length / BAY_WIDE)));
		const double tall = q.rise / (SPAN_SMALL / 2 * WORKS_PITCH);
		for (int i = 0; i < parts; i++) this->Add(roof, ridge.Moved({0, (i + .5 - parts / 2.0) * length / parts, 0}), tiles, {span / SPAN_SMALL, length / parts / BAY_WIDE, tall});
		for (int side = 0; side < 4; side++) if (side % 2 == (q.across ? 0 : 1) && !(q.shut >> side & 1)) {
			const V3 at[] = {{q.x1, (q.y0 + q.y1) / 2, top}, {(q.x0 + q.x1) / 2, q.y1, top}, {q.x0, (q.y0 + q.y1) / 2, top}, {(q.x0 + q.x1) / 2, q.y0, top}};
			this->Add(walls + (brick ? piece::BRICK_GABLE_SMALL - piece::BRICK_BLANK : piece::WOOD_GABLE_SMALL - piece::WOOD_BLANK), this->At(at[side], side * Pi / 2), paint, {1, span / SPAN_SMALL, tall});
		}
	}
	/** What stands along the front of a small station. `front` is the wall, and `wide` half of its length. */
	void FrontThings(double front, double wide, double free)
	{
		const bool toy = this->clime == Clime::Toy, cold = this->clime == Clime::Cold, jungle = this->clime == Clime::Hot && !this->dry;
		std::vector<std::pair<int, double>> all = {{piece::TUB, .8}, {piece::BENCH, 1.1}, {piece::BIKE_STAND, 1.4}, {piece::PLANTER, 1.2}, {piece::BICYCLE, 1.0}, {piece::POST_BOX, .5}, {piece::MENU_BOARD, .6}};
		if (this->dry) all = {{piece::CLAY_JARS, .9}, {piece::BENCH, 1.1}, {piece::CACTUS, .8}, {piece::CLAY_JARS, .9}, {piece::BICYCLE, 1.0}, {piece::POST_BOX, .5}};
		else if (cold) { all.push_back({piece::SLED, 1.0}); all.push_back({piece::LOG_STACK, 1.4}); }
		else if (jungle) { all.push_back({piece::FRUIT_BOXES, 1.3}); all.push_back({piece::FERN, .7}); all.push_back({piece::FERN, .7}); }
		else if (toy) { all.push_back({piece::FLOWERS, .7}); all.push_back({piece::FLOWERS, .7}); }
		for (double k : {-1.0, 1.0}) {
			for (double y = free; y < wide - .6;) {
				const auto [piece, room] = all[this->r.Below(static_cast<int>(all.size()))];
				if (y + 2 * room > wide + .3) break;
				const V3 tint = piece == piece::BICYCLE ? this->Pick({0xD9483B, 0x3E8E6A, 0x2F6FA8, 0xE0A030}) : piece == piece::BENCH || piece == piece::MENU_BOARD ? this->accent : WHITE;
				this->Stand(piece, front + (piece == piece::BIKE_STAND ? 1.1 : .75), k * (y + room), piece == piece::PLANTER ? Pi / 2 : this->r.Around(.08), piece == piece::CACTUS ? .5 : piece == piece::LOG_STACK ? .32 : 1, tint);
				y += 2 * room + this->r.In(.2, 1.6);
			}
		}
	}
	/** Boards, logs or bricks: a high middle with its gable to the street, and one or two wings. */
	void KitStation(bool small, uint64_t seed)
	{
		const bool cold = this->clime == Clime::Cold, jungle = this->clime == Clime::Hot, toy = this->clime == Clime::Toy, brick = !cold && !jungle && !toy && !small && this->r.Chance(.35);
		const int walls = brick ? piece::BRICK_BLANK : cold ? piece::LOG_BLANK : piece::WOOD_BLANK;
		const bool slate = this->r.Chance(.5) || cold, shingles = cold && this->r.Chance(.65);
		const int roof = shingles ? piece::SHINGLE_SMALL : jungle ? piece::THATCH_SMALL : piece::WORKS_ROOF + (slate ? 0 : 1) * (static_cast<int>(Cover::Pantile) - static_cast<int>(Cover::Slate)) + static_cast<int>(Cover::Slate);
		const V3 tiles = RoofTint(seed + 5, seed, slate);
		const V3 paint = brick ? this->Bricks() : cold ? this->Pick({0xC08A55, 0xA06B40, 0x8A5A3A, 0xD2A56E, 0xA83A2C, 0xB5482F, 0xD9A441, 0x5C7F93}) : jungle ? this->Pick({0xE8D7B0, 0x8FC0B4, 0xF1EADA, 0xE9B77A, 0x9CC48A, 0xE0A08A, 0x7FB3C9}) : this->Pick({0xB4452F, 0xC9B08A, 0x8FB3C4, 0xE8D7B0, 0x7FA07A, 0xD9A868, 0xF1EADA, 0xB98A62});
		const auto one = [this](int side, int floor, int i, int count) { return floor == 0 && side % 2 == 0 && i == count / 2 ? 2 : side % 2 == 0 && floor > 0 && i == count / 2 ? 0 : this->r.Chance(.8) ? 1 : 0; };
		const auto wing = [this](int, int, int, int) { return this->r.Chance(.78) ? 1 : 0; };
		const double storey = brick ? 3.35 : 3.15, front = small ? 0 : 3.0, back = small ? -4.05 : -3.9;
		if (small) {
			this->Kit({back, front, -4.2, 4.2, 1, false, 0, this->r.In(2.0, 2.6)}, walls, roof, paint, tiles, one);
			for (double k : {-1.0, 1.0}) {
				const double x = k > 0 ? front : back, yaw = k > 0 ? 0 : Pi;
				this->In(piece::NAME_SIGN, {x + k * .10, 0, .12 + storey - .56}, yaw, this->accent, .75);
				this->Dial({x + k * .10, k * 1.45, 2.45}, yaw, .55);
				this->WallLamp({x + k * .12, -k * 1.45, 2.3}, yaw, .9);
			}
			this->HaltGarden();
			return;
		}
		const double high = this->r.In(2.9, 3.9), low = this->r.In(1.9, 2.4), half = brick ? 4.2 : this->r.In(3.9, 4.4), k = this->r.Chance(.5) ? 1 : -1;
		const bool two = this->r.Chance(.6);
		this->Kit({back, front, -half, half, 2, true, 0, high}, walls, roof, paint, tiles, one);
		for (double s : {-1.0, 1.0}) {
			if (!two && s != k) continue;
			const double to = 11.2;
			this->Kit({back + .5, front - .9, s > 0 ? half : -to, s > 0 ? to : -half, 1, false, s > 0 ? 8 : 2, low}, walls, roof, paint, tiles, wing);
		}
		for (double s : {-1.0, 1.0}) {
			const double x = s > 0 ? front : back, yaw = s > 0 ? 0 : Pi;
			this->In(piece::NAME_SIGN, {x + s * (brick ? .16 : .10), 0, .12 + storey - .30}, yaw, this->accent);
			this->Dial({x + s * (brick ? .14 : .10), 0, .12 + storey * 1.62}, yaw, 1.15);
			for (double y : {-1.0, 1.0}) this->WallLamp({x + s * .12, y * 1.45, 2.35}, yaw);
		}
		this->Down(front + .1, 0, .12, 2.6);
		this->FrontThings(front - .9, 11, half + .4);
		for (double s : {-1.0, 1.0}) if (this->r.Chance(.8)) this->Stand(toy ? piece::FLOWERS : piece::TUB, front + .7, s * 2.4);
		if (!two) { const int tree = cold ? (this->r.Chance(.5) ? piece::SPRUCE : piece::BIRCH) : jungle ? piece::PALM : toy ? piece::LOLLY : this->r.Chance(.5) ? piece::BIRCH : piece::APPLE; this->Stand(tree, .6, -k * 8.6, this->r.In(0, 6), .7); this->Stand(piece::BENCH, 2.6, -k * 6.6, 0, 1, this->accent); }
	}
	/** Part of a building of clay. `shut` has a bit for each side that another part covers, and `main` puts a gate in the middle. */
	void MudBlock(V3 wall, double x0, double x1, double y0, double y1, int floors, int shut, bool round, bool main)
	{
		const double z = this->floor + .12, down = this->art.base + z + .4;
		const double tall = floors * ADOBE_FLOOR;
		const int vaults = std::max(1, static_cast<int>(std::lround((y1 - y0) / 3.6)));
		const double each = (y1 - y0) / vaults, rise = std::min(1.7, 1.55 * each / 4);
		for (int side = 0; side < 4; side++) {
			if (shut >> side & 1) continue;
			const double yaw = side * Pi / 2, whole = side % 2 == 0 ? y1 - y0 : x1 - x0, length = whole - 2 * ADOBE_ROUND;
			const V3 at[] = {{x1, (y0 + y1) / 2, z}, {(x0 + x1) / 2, y1, z}, {x0, (y0 + y1) / 2, z}, {(x0 + x1) / 2, y0, z}};
			const Frame f = this->At(at[side], yaw);
			int count = std::max(1, static_cast<int>(std::lround(length / ADOBE_BAY)));
			if (main && side % 2 == 0 && count % 2 == 0) count++;
			const double w = length / count;
			this->Add(piece::ADOBE_FOOT, f, wall, {1, length / ADOBE_BAY, down / 2});
			for (int floor = 0; floor < floors; floor++) for (int i = 0; i < count; i++) {
				const bool door = main && floor == 0 && side % 2 == 0 && i == count / 2, plain = main && floor == 1 && i == count / 2;
				const int what = door ? piece::ADOBE_GATE : plain || this->r.Chance(.2) ? piece::ADOBE_BLANK : floor == 1 && this->r.Chance(.25) ? piece::ADOBE_SCREEN : piece::ADOBE_WINDOW;
				this->Add(what, f.Moved({0, (i + .5) * w - length / 2, floor * ADOBE_FLOOR}), wall, {1, w / ADOBE_BAY, 1});
			}
			if (!(shut >> (side + 1) % 4 & 1)) { this->Add(piece::ADOBE_CORNER, f.Moved({0, whole / 2, -down}), wall, {1, 1, (tall + down) / ADOBE_FLOOR}); if (!round) this->Add(piece::ADOBE_POST, f.Moved({0, whole / 2, tall}), wall); }
			if (!round) this->Add(piece::ADOBE_TOP, f.Moved({0, 0, tall}), wall, {1, length / ADOBE_BAY, 1});
			else if (side % 2 == 0) for (int i = 0; i < vaults; i++) this->Add(piece::VAULT_END, f.Moved({.01, (i + .5 - vaults / 2.0) * each, tall}), wall, {1, each / 4, rise / 1.55});
		}
		const V3 mid{(x0 + x1) / 2, (y0 + y1) / 2, z + tall};
		if (round) { for (int i = 0; i < vaults; i++) this->Add(piece::VAULT, this->At(mid + V3{0, (i + .5 - vaults / 2.0) * each, 0}, Pi / 2), wall, {each / 4, (x1 - x0 - .1) / 4, rise / 1.55}); return; }
		this->Add(piece::ADOBE_ROOF, this->At(mid + V3{0, 0, .08}), wall, {(x1 - x0 - .3) / 4, (y1 - y0 - .3) / 4, 1});
	}
	/** The dry south: pale blocks with a dome in the middle and round roofs beside it. */
	void MudStation(bool small)
	{
		const V3 wall = this->Pick({0xF6EBD4, 0xEAD2A6, 0xE2BC90, 0xF7F2E6, 0xE8C2A6, 0xDDB183}), cloth = this->Pick({0xC9583C, 0x2F7F8A, 0xE0A63A, 0x7A4A8A, 0x4E7F5A});
		const double z = this->floor + .12;
		auto block = [&](double x0, double x1, double y0, double y1, int floors, int shut, bool round, bool main) { this->MudBlock(wall, x0, x1, y0, y1, floors, shut, round, main); };
		const double front = small ? 0 : 3.0, back = small ? -4.05 : -3.9, half = small ? this->r.In(3.4, 4.6) : 4.4;
		const bool round = small && this->r.Chance(.5), dome = !round && (!small || this->r.Chance(.6));
		block(back, front, -half, half, small ? 1 : 2, 0, round, true);
		const double top = z + (small ? 1 : 2) * ADOBE_FLOOR;
		if (dome) this->Add(piece::ADOBE_DOME, this->At({(front + back) / 2, 0, top + .1}), this->Pick({0x4F9AA8, 0xF4EBD6, 0x3E8E7A, 0xE0B050}), WHITE, small ? 1 : 1.5);
		if (!small) {
			const bool vaults = this->r.Chance(.6);
			const double k = this->r.Chance(.5) ? 1 : -1;
			const bool two = this->r.Chance(.65);
			for (double s : {-1.0, 1.0}) if (two || s == k) block(back + .5, front - .9, s > 0 ? half : -11.3, s > 0 ? 11.3 : -half, 1, s > 0 ? 8 : 2, vaults, false);
			if (!vaults) this->Add(piece::SHADE_SEAT, this->At({-.6, k * 7.8, z + ADOBE_FLOOR + .13}), cloth);
			if (!two) { this->Stand(piece::PALM, .4, -k * 8.2, this->r.In(0, 6), .8); this->Stand(piece::SHADE_SEAT, 1.6, -k * 6.4, 0, 1, cloth); }
			this->FrontThings(front - .9, 11, half + .4);
		} else {
			for (double s : {-1.0, 1.0}) { this->Stand(this->r.Chance(.5) ? piece::CLAY_JARS : piece::CACTUS, .9, s * (half - .5), 0, .6); this->Stand(this->r.Chance(.6) ? piece::PALM : piece::ACACIA, 1.2, s * 7.6, this->r.In(0, 6), .6); }
			this->Stand(piece::BENCH, .8, 2.0, 0, 1, this->accent);
			this->Stand(piece::NOTICE, 2.6, -2.8);
		}
		for (double s : {-1.0, 1.0}) {
			const double x = s > 0 ? front : back, yaw = s > 0 ? 0 : Pi;
			this->Add(piece::SHADE_CLOTH, this->At({x, 0, z + 2.75}, yaw), cloth);
			this->In(piece::NAME_SIGN, {x + s * .08, small ? s * -2.6 : 0, small ? 2.35 : ADOBE_FLOOR + .35}, yaw, this->accent, small ? .7 : 1);
			this->Dial({x + s * .06, small ? s * 2.6 : 0, small ? 2.45 : ADOBE_FLOOR * 1.62 + .1}, yaw, small ? .6 : 1.1);
			for (double y : {-1.0, 1.0}) this->WallLamp({x + s * .04, y * 1.5, 2.2}, yaw);
		}
		this->Down(front + .1, 0, .12, 2.6);
	}
	/** Part of a fence of 1.5 m that leans with the land. */
	void Slope(int piece, double x, double y, double yaw, V3 tint)
	{
		const double cx = -std::sin(yaw) * .75, cy = std::cos(yaw) * .75, h0 = this->Land(x - cx, y - cy), h1 = this->Land(x + cx, y + cy), tilt = std::atan2(h1 - h0, 1.5);
		this->Add(piece, this->At({x, y, (h0 + h1) / 2}, yaw).Rolled(tilt), tint, WHITE, 1 / std::cos(tilt));
	}

	/** Brick and stone: a middle with a clock, two wings with shops, and a tower at one end. */
	void TownStation()
	{
		this->wood = this->accent * 1.5;
		const bool brick = this->r.Chance(.7);
		V3 tint = brick ? this->Bricks() : this->Warm(), pale = this->Stone();
		if (this->varied && this->clime == Clime::Toy) { tint = this->Pick({0xF4B8CC, 0xBFE3DC, 0xF8DE9A, 0xD6C6F0, 0xCFE6AE}); pale = Rgb(0xFFF8EC); }
		else if (this->varied) { if (brick) tint = this->Pick({0xC4694A, 0xB85B42, 0xD08258, 0xD9A06E, 0xE6C48E, 0xA9583F, 0xC9B7A4}); if (this->dry) tint = this->Pick({0xF1DDB4, 0xE9C592, 0xE8B98E}); }
		const bool towers = !this->varied || this->r.Chance(.6); // Else two equal wings.
		const double k = this->r.Chance(.5) ? 1 : -1, z = this->floor + .12, front = 1.75, back = -3.9;
		Block mid{back, front, -4.8, 4.8, 2, Ashlar, pale, Top::Flat};
		mid.odd = true;
		mid.z = z;
		mid.pick = [](int side, int floor, int i, int count) { if (side % 2 == 1) return 0; if (floor == 0) return i == count / 2 ? 2 : 1; return side == 0 && i == count / 2 ? Balcony : Tall; };
		this->Build(mid);
		for (double s : {-1.0, 1.0}) {
			const bool tower = towers && s == k;
			const double from = 4.8, to = tower ? 7.9 : 11.5;
			Block b{tower ? -2.6 : back + .35, tower ? .5 : front - .55, s > 0 ? from : -to, s > 0 ? to : -from, 2, brick ? Brick : Plaster, tint, Top::Mansard};
			b.floors = 1;
			b.z = z;
			b.closed[s > 0 ? 3 : 1] = b.joined[s > 0 ? 3 : 1] = true;
			if (tower) b.closed[s > 0 ? 1 : 3] = b.joined[s > 0 ? 1 : 3] = true;
			b.pick = [](int side, int, int, int) { return side == 0 ? 3 : 1; };
			this->Build(b);
			const int n = std::max(1, static_cast<int>(std::lround((to - from) / CITY_BAY)));
			for (int i = 0; i < n; i++) this->Add(piece::AWNING, this->At({b.x1 + .16, s * (from + (i + .5) * (to - from) / n), z + 3.02}), this->accent * 1.6);
		}
		if (towers) {
		Block high{-2.85, .75, k > 0 ? 7.9 : -11.5, k > 0 ? 11.5 : -7.9, 4, brick ? Brick : Plaster, tint, Top::Tower};
		high.z = z;
		high.pick = [](int side, int floor, int, int) { if (floor == 0) return 1; return floor == 3 ? Blank : side % 2 == 0 || floor == 1 ? Window : Tall; };
		this->Build(high);
		const double ty = k * 9.7, tx = -1.05, face = high.High() - this->floor - CITY_FLOOR / 2 - .15;
		for (int side = 0; side < 4; side++) { const double yaw = side * Pi / 2; this->Dial({tx + 1.86 * std::cos(yaw), ty + 1.86 * std::sin(yaw), face}, yaw, 1.85); }
		}
		/* The middle: a porch to the street, and a gable with a clock on both sides. */
		this->Add(piece::STONE_PORCH, this->At({front, 0, z}));
		this->Pad(front, front + 2.45, 5.7, z);
		this->Down(front + 2.45, 0, .12, 4);
		this->In(piece::NAME_SIGN, {front + 2.53, 0, 3.46}, 0, this->accent);
		this->In(piece::NAME_SIGN, {back - .06, 0, 3.72}, Pi, this->accent);
		const double top = mid.High() - this->floor + .1;
		for (double s : {-1.0, 1.0}) {
			const double x = s > 0 ? front + .1 : back - .1;
			this->In(piece::CLOCK_GABLE, {x, 0, top}, s > 0 ? 0 : Pi);
			this->Dial({x + s * .09, 0, top + 1.75}, s > 0 ? 0 : Pi, 1.5);
			this->Flag({front - .7, s * 4.1, mid.High()}, .75);
			this->Stand(piece::STREET_LAMP, front + 2.1, s * 4.6);
			this->Lamp({front + 2.1, s * 4.6, 3.4}, 11);
			this->Stand(piece::TUB, front + .9, s * 3.5);
			this->WallLamp({back - .02, s * 1.35, 2.35}, Pi);
		}
		this->Lamp({front + 1.2, 0, z + 3}, 10);
		this->Add(piece::CHIMNEY, this->At({-1.5, -k * 9.4, z + CITY_BASE + CITY_ROOF}, Pi / 2));
		this->out.marks.push_back({Mark::Kind::Smoke, this->art.frame.At({-1.5, -k * 9.4, z + CITY_BASE + CITY_ROOF + 2.4}), .25});
		this->Stand(piece::POST_BOX, front + .2, -k * 5.3);
		this->Stand(piece::BENCH, front + .1, -k * 8.2, 0, 1, this->accent);
		if (this->varied && this->clime == Clime::Hot) { for (double s : {-1.0, 1.0}) this->Stand(piece::PALM, front + 1.6, s * 7.4, this->r.In(0, 6), .7); }
		else if (this->varied && this->r.Chance(.5)) { for (int i = 0; i < 3; i++) this->Stand(this->clime == Clime::Toy ? piece::FLOWERS : piece::PLANTER, front + 1.0, k * (6.6 + i * 2.0), Pi / 2); }
		else this->Stand(piece::AD_COLUMN, front + 1.5, k * 9.7, .4);
	}

	/** A flag in the colour of the company. */
	void Colours(V3 at, V3 tint, double scale = 1)
	{
		const Frame f = this->At(at);
		const double phase = this->r.In(0, 9);
		this->Add(piece::FLAG_POLE, f, WHITE, WHITE, scale);
		this->out.moving.push_back({Mover::Way::Swing, {piece::FLAG, f.Moved({0, 0, 5.85 * scale}).Turned(.3), scale, tint, WHITE}, .22, .25, phase, 0});
	}

	/** The way to the door, with the board, lamps and the flags. */
	void Forecourt(const HeadArt &a, double front, double wide, bool board)
	{
		const int n = std::max(1, static_cast<int>(std::lround((13 - front) / 2)));
		const double one = (13 - front) / n;
		for (int i = 0; i < n; i++) for (int k = 0; k < wide / 2; k++) { const double x = front + (i + .5) * one, y = (k + .5) * 2 - wide / 2; this->Add(piece::PAVING, this->At({x, y, this->Land(x, y) + .03}), WHITE, {one / 2, 1, 1}); }
		for (double k : {-1.0, 1.0}) { const double y = k * (wide / 2 + .5); this->Stand(piece::STREET_LAMP, 12.2, y); this->Lamp({12.2, y, this->Land(12.2, y) + 3.4}, 11); }
		if (board) this->Stand(piece::HEAD_BOARD, 11.9, wide > 3 ? -8.6 : -4.2, 0, 1, a.colours[0]);
	}

	/** One room, a garden, and large plans. */
	void HeadOffice(const HeadArt &a)
	{
		TownArt t = this->art;
		t.kind = Town::Cottage; t.width = 9; t.depth = 8; t.front = 0; t.clime = a.clime; t.dry = a.dry; t.varied = a.clime != Clime::Mild;
		t.frame = this->art.frame.Moved({-1.5, 1, 0});
		if (a.ground) t.ground = [&a](double x, double y) { return a.ground(x - 1.5, y + 1); };
		const TownLook house = BuildTown(t);
		double front = 0, high = 0;
		for (const Placement &p : house.still) { if (p.piece < piece::ROOFS) { front = PlanOf(Body::Cottage).High().x; } high = std::max(high, p.frame.o.z); }
		this->out.still = house.still; this->out.moving = house.moving; this->out.marks = house.marks;
		const double x = -1.5 + t.depth / 2;
		(void)front; (void)high;
		this->Forecourt(a, x + .3, 2, true);
		this->Colours({11.6, 4.2, this->Land(11.6, 4.2)}, a.colours[0], 1);
		for (int i = 0; i < 5; i++) for (double k : {-1.0, 1.0}) this->Stand(this->HeadHedge(), -9.6 + i * 2.0, k * 11.6, Pi / 2);
		for (int i = 0; i < 4; i++) { this->Stand(piece::FLOWERS, 5 + i * 1.6, 1.9); this->Stand(piece::FLOWERS, 5 + i * 1.6, -1.9); }
		this->Stand(piece::BICYCLE, x + .9, -4.0, .2, 1, a.colours[1]);
		this->Stand(piece::BENCH, x + .8, 4.6, 0, 1, a.colours[1]);
		if (!a.landing) { this->Stand(this->HeadTree(piece::OAK, 0), -9.5, -8.5, this->r.In(0, 6), .6); this->Stand(this->HeadTree(piece::APPLE, 1), -4.5, 9.6, this->r.In(0, 6), this->clime == Clime::Mild ? .9 : .6); this->Stand(this->HeadTree(piece::BIRCH, 2), 8.6, 9.8, this->r.In(0, 6), .5); }
		else for (double k : {-1.0, 1.0}) this->Stand(piece::BUSH, 7, k * 9, this->r.In(0, 6));
	}

	/** What grows around a headquarters. In the mild world the ones that are asked for. */
	int HeadTree(int mild, int pick) const { return this->clime == Clime::Mild ? mild : RoadTree(this->clime, this->clime != Clime::Hot || this->dry, pick); }
	int HeadHedge() const { return this->dry ? piece::DUNE_GRASS : piece::HEDGE; }

	/** The same house in the other worlds: of logs, of boards below palm leaves, of clay, or a castle of blocks. */
	void HeadHall(const HeadArt &a)
	{
		const bool cold = this->clime == Clime::Cold;
		double front = 4.4, high = 6.3, reach = 8;
		if (this->clime == Clime::Toy) { front = 2.6; high = 6.4; reach = 11; this->In(piece::STATION_BLOCKS, {}, 0, a.colours[0] * 1.6); this->Add(piece::GRAND_STEPS, this->At({3.05, 0, .15}), WHITE, {std::max(.15, .15 - this->Land(5, 0)) / 1.5, .62, std::max(.15, .15 - this->Land(5, 0)) / 1.5}); }
		else if (this->dry) {
			const V3 wall = this->Pick({0xF6EBD4, 0xEAD2A6, 0xE2BC90, 0xE8C2A6});
			this->MudBlock(wall, -5.6, front, -5, 5, 2, 0, false, true);
			for (double k : {-1.0, 1.0}) this->MudBlock(wall, -5, front - .8, k > 0 ? 5 : -reach - .6, k > 0 ? reach + .6 : -5, 1, k > 0 ? 8 : 2, false, false);
			high = 2 * ADOBE_FLOOR;
			if (!a.landing) this->Add(piece::ADOBE_DOME, this->At({-.6, 0, high + .1}), Rgb(0x4F9AA8), WHITE, 1.9);
			this->Add(piece::SHADE_CLOTH, this->At({front, 0, 2.75}), a.colours[0] * 1.4);
			this->Add(piece::SHADE_SEAT, this->At({-.6, 6.8, ADOBE_FLOOR + .13}), a.colours[1]);
		} else {
			const V3 paint = cold ? this->Pick({0xC08A55, 0xA06B40, 0xB5482F, 0xD2A56E}) : this->Pick({0xE8D7B0, 0x8FC0B4, 0xF1EADA, 0xE9B77A});
			const int walls = cold ? piece::LOG_BLANK : piece::WOOD_BLANK, roof = cold ? piece::SHINGLE_SMALL : piece::THATCH_SMALL;
			const V3 tiles = cold ? RoofTint(a.seed + 5, a.seed, true) : WHITE;
			const double rise = a.landing ? 2.0 : 3.6; // Below the landing.
			const auto pick = [](int side, int floor, int i, int count) { return floor == 0 && side % 2 == 0 && i == count / 2 ? 2 : 1; };
			this->Kit({-6.4, front, -4.1, 4.1, 2, true, 0, rise}, walls, roof, paint, tiles, pick);
			for (double k : {-1.0, 1.0}) this->Kit({-5.6, front - 1, k > 0 ? 4.1 : -reach - 1.6, k > 0 ? reach + 1.6 : -4.1, 1, false, k > 0 ? 8 : 2, a.landing ? 1.8 : 2.8}, walls, roof, paint, tiles, [](int, int, int, int) { return 1; });
		}
		this->Add(piece::HEAD_BADGE, this->At({front + .16, 0, this->clime == Clime::Toy ? 5.6 : high - 1.1}), a.colours[0], WHITE, .72);
		for (double k : {-1.0, 1.0}) {
			this->Add(piece::HEAD_BANNER, this->At({front + .14, k * 2.55, high - .45}), a.colours[k > 0 ? 0 : 1], WHITE, .66);
			this->WallLamp({front + .12, k * 1.6, 2.4}, 0);
			this->Colours({11.4, k * 5.2, this->Land(11.4, k * 5.2)}, a.colours[k > 0 ? 0 : 1]);
			this->Stand(piece::BENCH, front + 1.6, k * 6.6, 0, 1, a.colours[1]);
			this->Stand(this->dry ? piece::CLAY_JARS : piece::TUB, front + 1.4, k * 3.0);
			for (int i = 0; i < 7; i++) this->Stand(this->HeadHedge(), -7 + i * 2.0, k * 12.2, Pi / 2);
			if (!a.landing) { this->Stand(this->HeadTree(piece::BIRCH, k > 0), 8.6, k * 10, this->r.In(0, 6), .55); this->Stand(this->HeadTree(piece::BIRCH, k < 0), -9.6, k * 7, this->r.In(0, 6), .7); }
		}
		this->Forecourt(a, front + (this->clime == Clime::Toy ? 1.2 : .3), 4, true);
	}

	/** Two floors of brick. */
	void HeadHouse(const HeadArt &a)
	{
		if (this->clime != Clime::Mild && !(this->clime == Clime::Toy && a.landing)) { this->HeadHall(a); return; }
		this->wood = a.colours[0] * 1.4;
		const bool toy = this->clime == Clime::Toy;
		Block b{-7.6, 4.4, -8, 8, 2, toy ? Plaster : Brick, toy ? Rgb(0xF4B8CC) : this->Bricks(), a.landing ? Top::Flat : Top::Mansard};
		b.odd = true;
		b.pick = [](int side, int floor, int i, int count) { if (floor == 0) return side % 2 == 0 && i == count / 2 ? 2 : 1; return side == 0 && i == count / 2 ? Balcony : side == 0 ? Tall : Window; };
		this->Build(b);
		const double x = b.x1, top = b.High() + .1;
		if (!a.landing) {
			this->OnRoof(b, true);
			this->Add(piece::CLOCK_GABLE, this->At({x + .10, 0, top}));
			this->Add(piece::HEAD_BADGE, this->At({x + .22, 0, top + 1.75}), a.colours[0], WHITE, .72);
		} else this->Add(piece::HEAD_BADGE, this->At({x + .20, 0, b.High() - .1}), a.colours[0], WHITE, .72);
		for (double k : {-1.0, 1.0}) {
			this->Add(piece::HEAD_BANNER, this->At({x + .12, k * 1.72, b.High() - .55}), a.colours[k > 0 ? 0 : 1], WHITE, .72);
			this->Colours({11.4, k * 5.2, this->Land(11.4, k * 5.2)}, a.colours[k > 0 ? 0 : 1]);
			for (int i = 0; i < 2; i++) { this->Add(piece::AWNING, this->At({x + .16, k * (3.2 + i * 3.2), 3.02}), a.colours[0] * 1.3); this->Stand(piece::TUB, x + 1.2, k * (2.2 + i * 3.2)); }
			for (int i = 0; i < 7; i++) this->Stand(piece::HEDGE, -7 + i * 2.0, k * 11.8, Pi / 2);
			this->Stand(piece::BENCH, x + 1.2, k * 6.6, 0, 1, a.colours[1]);
			if (!a.landing) this->Stand(this->HeadTree(piece::BIRCH, 0), 8.6, k * 10, this->r.In(0, 6), .55);
		}
		this->Forecourt(a, x + .3, 4, true);
	}

	/** Walls around a storey of a seat in another world, from the parts of its great works. `faces` leaves out the walls across y, where a great face comes. */
	void SeatWalls(int world, V3 paint, double x0, double x1, double y0, double y1, double z, double tall, bool faces = false)
	{
		const double up = tall / GREAT_WALL;
		const V3 mid{(x0 + x1) / 2, (y0 + y1) / 2, z}, at[] = {{x1, mid.y, z}, {mid.x, y1, z}, {x0, mid.y, z}, {mid.x, y0, z}};
		for (int side = 0; side < 4; side++) {
			const double length = side % 2 ? x1 - x0 : y1 - y0, yaw = side * Pi / 2;
			const int n = std::max(1, static_cast<int>(std::lround(length / GREAT_BAY_WIDE)));
			for (int i = 0; i < n; i++) {
				const Frame f = this->At(at[side], yaw).Moved({0, (i + .5) * length / n - length / 2, 0});
				const double k = length / n / GREAT_BAY_WIDE;
				if (z < .1) this->Add(piece::GREAT_FOOT + world, f.Moved({.02, 0, .02}), WHITE, {1, k, (this->art.base + .4) / 2});
				if (side % 2 == 0 || !faces) this->Add((z < .1 && side == 0 && n % 2 && i == n / 2 ? piece::GREAT_ENTRY : piece::GREAT_BAY) + world, f, paint, {1, k, up});
			}
			const V3 c[] = {{x1, y1, z}, {x0, y1, z}, {x0, y0, z}, {x1, y0, z}};
			this->Add(piece::GREAT_PILLAR + world, this->At(c[side], yaw), paint, {1, 1, up});
		}
	}
	/** A roof with its ridge along x of the frame at the middle of its foot, with a great face at its front, and at its back when it is `both`. */
	void SeatRoof(int world, V3 paint, const Frame &f, double span, double length, double tall, bool both)
	{
		const int n = std::max(1, static_cast<int>(std::lround(length / GREAT_BAY_WIDE)));
		const double up = tall / GREAT_WALL, k = span / (2 * GREAT_SPAN_HALF);
		for (int i = 0; i < n; i++) this->Add(piece::GREAT_ROOF + world, f.Moved({(i + .5) * length / n - length / 2, 0, tall}).Turned(Pi / 2), paint, {k, length / n / GREAT_BAY_WIDE, up});
		for (int i = 0; i <= (both ? 1 : 0); i++) this->Add(piece::GREAT_FACE + world, f.Turned(i * Pi).Moved({length / 2, 0, 0}), paint, {1, k, up});
	}
	/** A tower with clocks and with badges. */
	void SeatTower(const HeadArt &a, int world, V3 paint, double x, double y, double scale)
	{
		const Frame f = this->At({x, y, 0});
		this->Add(piece::GREAT_TOWER + world, f, paint, WHITE, scale);
		for (int side = 0; side < 4; side++) {
			this->Add(piece::GREAT_FOOT + world, f.Turned(side * Pi / 2).Moved({2.5 * scale, 0, .02}), WHITE, {1, .85 * scale, (this->art.base + .4) / 2});
			const Frame wall = this->At({x, y, 0}, side * Pi / 2).Moved({2.62 * scale, 0, 0});
			this->Clock(this->Local(wall, {0, 0, GREAT_CLOCK * scale}), side * Pi / 2, 2.4 * scale);
			this->Add(piece::HEAD_BADGE, wall.Moved({.04, 0, 11.6 * scale}), a.colours[0], WHITE, 1.1 * scale);
		}
		this->Lamp({x, y, 19.5 * scale}, 14);
	}

	/**
	 * The three largest seats of the other worlds, each with a shape of its own that grows: a hall with towers in the north, terraces with domes in the desert,
	 * wings around a round roof in the rainforest, and a castle with a tent in the toy world.
	 */
	void HeadSeat(const HeadArt &a, int size)
	{
		const int world = WorldOf(this->clime, this->dry), more = size - 2;
		const V3 paint = world == 1 ? this->Pick({0xA5432F, 0x4F7185, 0xC98F3C, 0x5F7F5E}) : world == 2 ? this->Pick({0xEBCF9E, 0xE3B27A, 0xF4E6CC, 0xDDA083}) : world == 3 ? this->Pick({0x6FA99A, 0xF0E3C8, 0xE0B04E, 0xD98E6A}) : WHITE;
		const auto dome = [&](double x, double y, double z, double scale) { this->Add(piece::GREAT_DOME + world, this->At({x, y, z + 1.2 * scale}), paint, WHITE, scale); this->Lamp({x, y, z + 9 * scale}, 20 * scale); };
		double front = 9.9, sign = 5.6; // Where the way in begins, and the height of the badge.
		if (a.landing) {
			/* The landing takes the roof, so the towers stand at its corners. */
			front = 9.4;
			this->SeatWalls(world, paint, -9.4, front, -11.6, 11.6, 0, 5.3); this->SeatWalls(world, paint, -9.4, front, -11.6, 11.6, 5.3, 5.3);
			this->Deck(-9.3, front - .1, -11.5, 11.5, 10.6);
			for (int i = 0; i < more; i++) this->SeatTower(a, world, paint, -10.2, i ? -10.2 : 10.2, .8);
		} else if (world == 1) {
			const double tall = size == 4 ? 9 : 6.4, up = tall / GREAT_WALL;
			this->SeatWalls(world, paint, -8, 5.6, -11.3, 11.3, 0, tall, true);
			this->SeatRoof(world, paint, this->At({-1.2, 0, 0}, Pi / 2), 13.6, 22.6, tall, true);
			this->SeatRoof(world, paint, this->At({(front - 1.2) / 2, 0, 0}), 9.6, front + 1.2, tall, false); this->SeatFoot(world, front, 4.8);
			for (double k : {-1.0, 1.0}) {
				this->Add(piece::GREAT_PILLAR + world, this->At({front, k * 4.8, 0}, k > 0 ? 0 : -Pi / 2), paint, {1, 1, up});
				this->Add(piece::GREAT_BAY + world, this->At({(5.6 + front) / 2, k * 4.8, 0}, k * Pi / 2), paint, {1, (front - 5.6) / GREAT_BAY_WIDE, up});
			}
			for (int i = 0; i < more; i++) this->SeatTower(a, world, paint, 7.6, i ? -9.4 : 9.4, size == 4 ? 1.15 : .95);
			sign = tall + .6;
		} else if (world == 2) {
			/* Terraces, with a garden on each. */
			double x0 = -10, x1 = front, half = 11.6, z = 0;
			for (int i = 0; i <= more; i++) {
				const double tall = i ? 5.6 : 6.2;
				this->SeatWalls(world, paint, x0, x1, -half, half, z, tall);
				z += tall; this->Deck(x0 + .1, x1 - .1, -half + .1, half - .1, z);
				if (i < more) { this->Garden(x1 - 2.6, x1 - .6, -half + 3, half - 3, z + .12); x0 += 2.4; x1 -= 2.6; half -= 3.2; }
			}
			dome((x0 + x1) / 2, 0, z, std::min({x1 - x0, 2 * half, 14.0}) / 2 / 8.6);
			if (more == 0) for (double k : {-1.0, 1.0}) dome(front - 2.6, k * 9, z, .26);
			for (int i = 0; i < 2 * more; i++) this->SeatTower(a, world, paint, i < 2 ? 9.6 : -9.8, (i % 2 ? -1 : 1) * 10.8, i < 2 && more == 2 ? .84 : .68);
		} else if (world == 3) {
			/* Four wings around a middle that rises. */
			const double tall = 5.6, mid = 5.6; double z = 0;
			for (int side = 0; side < 4; side++) {
				const double end = side % 2 ? 11.3 : 9.9, length = end - 2; const Frame f = this->At({0, 0, 0}, side * Pi / 2).Moved({2 + length / 2, 0, 0});
				this->SeatRoof(world, paint, f, 9, length, tall, false); this->SeatFoot(world, end, 4.5, side * Pi / 2);
				for (double k : {-1.0, 1.0}) { this->Add(piece::GREAT_BAY + world, f.Moved({(mid - 2) / 2, k * 4.5, 0}).Turned(k * Pi / 2), paint, {1, (end - mid) / GREAT_BAY_WIDE, tall / GREAT_WALL}); this->Add(piece::GREAT_PILLAR + world, f.Moved({length / 2, k * 4.5, 0}).Turned(k > 0 ? 0 : -Pi / 2), paint, {1, 1, tall / GREAT_WALL}); }
			}
			for (int i = 0; i <= more + 1; i++) { this->SeatWalls(world, paint, -mid, mid, -mid, mid, z, tall); z += tall; }
			this->Deck(-mid, mid, -mid, mid, z);
			dome(0, 0, z, .66);
			for (int i = 0; i < 2 * more; i++) { const double x = i < 2 ? 7.9 : -8.6, y = (i % 2 ? -1 : 1) * 8.6; this->Add(piece::GREAT_PAVILION + world, this->At({x, y, this->Land(x, y)}), paint, WHITE, .42); this->Lamp({x, y, 2}, 8); }
		} else {
			/* A castle: more towers, and a tent that climbs. */
			this->SeatWalls(world, paint, -9, 8.4, -10, 10, 0, 6); this->Deck(-8.9, 8.3, -9.9, 9.9, 6); front = 8.4;
			double z = 6;
			for (int i = 0; i < more; i++) { const double h = 6.6 - i * 1.2; this->SeatWalls(world, paint, -.3 - h, -.3 + h, -h, h, z, 4.8); z += 4.8; this->Deck(-.3 - h + .1, -.3 + h - .1, -h + .1, h - .1, z); }
			dome(-.3, 0, z, more == 2 ? .62 : .78);
			for (int i = 0; i < 2 + more; i++) this->SeatTower(a, world, paint, i < 2 ? 8.2 : -8.8, (i % 2 ? -1 : 1) * 9.8, i < 2 ? .62 + .12 * more : .74);
		}
		this->Add(piece::HEAD_BADGE, this->At({front + .5, 0, sign}), a.colours[0], WHITE, .9);
		for (double k : {-1.0, 1.0}) {
			this->Add(piece::HEAD_BANNER, this->At({front + .2, k * 3.1, sign + .3}), a.colours[k > 0 ? 0 : 1], WHITE, .8);
			this->Colours({12.2, k * 9.6, this->Land(12.2, k * 9.6)}, a.colours[k > 0 ? 0 : 1], 1.1);
			for (int i = 0; i < 2; i++) this->Stand(this->dry ? piece::CLAY_JARS : piece::TUB, front + 1.5, k * (2.8 + i * 2.6));
			this->Stand(piece::BENCH, front + 1.2, k * 4.1, 0, 1, a.colours[1]);
		}
		this->Forecourt(a, front + .3, 4, false);
		this->Stand(piece::HEAD_BOARD, 12.1, -6.6, 0, 1, a.colours[0]);
	}
	/** Stones below a great face at `far` along the way `yaw`. */
	void SeatFoot(int world, double far, double half, double yaw = 0) { this->Add(piece::GREAT_FOOT + world, this->At({}, yaw).Moved({far + .02, 0, .02}), WHITE, {1, 2 * half / GREAT_BAY_WIDE, (this->art.base + .4) / 2}); }

	/** Three floors of stone, and a tower for the largest two. */
	void HeadPalace(const HeadArt &a, int size)
	{
		if (this->clime != Clime::Mild) { this->HeadSeat(a, size); return; }
		this->wood = a.colours[0] * 1.4;
		const bool glass = size == 4 && a.year >= 1955;
		const V3 pale = this->Stone();
		const double wide = size == 2 ? 11.2 : 12;
		Block b{-10.2, 9.9, -wide, wide, 3, Ashlar, pale, Top::Flat};
		b.odd = true;
		b.pick = [](int side, int floor, int i, int count) {
			if (floor == 0) return side % 2 == 0 && i == count / 2 ? 2 : 1;
			if (floor == 1 && side == 0) return i == count / 2 ? Balcony : Tall;
			return floor == 1 ? Tall : Window;
		};
		this->Build(b);
		const double front = b.x1, top = b.High() + .1;
		const int count = static_cast<int>(std::lround(2 * wide / CITY_BAY)) | 1;
		const double bay = 2 * wide / count;
		for (int i = 0; i < count; i++) if (i != count / 2) this->Add(piece::AWNING, this->At({front + .16, (i - count / 2) * bay, 3.02}), a.colours[0] * 1.3);
		for (double k : {-1.0, 1.0}) {
			for (int i = 0; i < 2; i++) this->Add(piece::HEAD_BANNER, this->At({front + .12, k * (i + .5) * bay * 1 + k * i * bay, b.High() - .45}), a.colours[i], WHITE, 1.15);
			this->Colours({front + 2.3, k * (wide - 1.4), this->Land(front + 2.3, k * (wide - 1.4))}, a.colours[k > 0 ? 0 : 1], 1.1);
			for (int i = 0; i < 2; i++) this->Stand(piece::TUB, front + 1.5, k * (2.4 + i * 4.2));
			this->Stand(piece::BENCH, front + 1.1, k * 4.5, 0, 1, a.colours[1]);
		}
		this->Forecourt(a, front + .3, 4, false);
		this->Stand(piece::HEAD_BOARD, 12.1, -6.6, 0, 1, a.colours[0]);
		if (!a.landing) this->Add(piece::CLOCK_GABLE, this->At({front + .10, 0, top}));
		this->Add(piece::HEAD_BADGE, a.landing ? this->At({front + .55, 0, b.High() + .3}) : this->At({front + .22, 0, top + 1.75}), a.colours[0], WHITE, .72);
		if (a.landing) {
			/* The landing takes the roof, so the towers stand at its corners. */
			for (double k : {1.0, -1.0}) {
				if (size < 3 || (size == 3 && k < 0)) continue;
				const int floors = size == 3 ? 7 : 10;
				Block t{-12.7, -8.3, k > 0 ? 8.3 : -12.7, k > 0 ? 12.7 : -8.3, floors, glass ? Modern : Ashlar, glass ? Rgb(0xF4EFE4) : pale, glass ? Top::Plain : Top::Tower};
				t.pick = [](int, int floor, int, int) { return floor == 0 ? 1 : floor % 3 == 1 ? Tall : Window; };
				this->Build(t);
				this->Crown(a, t);
				if (glass) this->Colours({-10.5, k * 10.5, t.High() + .1}, a.colours[k > 0 ? 0 : 1], .8);
			}
			return;
		}
		if (size == 2) {
			this->Add(piece::DOME, this->At({0, 0, top + .5}), WHITE, WHITE, 1.5);
			for (double k : {-1.0, 1.0}) this->Add(piece::ROOF_HUT, this->At({-6, k * 7, top + .1}), Rgb(0xE8DCC6));
			this->Garden(4, 8.6, -9, 9, top + .12);
			return;
		}
		/* A garden around the foot of the tower. */
		this->Garden(6.6, 9.2, -10.6, 10.6, top + .12);
		for (double k : {-1.0, 1.0}) for (int i = 0; i < 3; i++) this->Add(i % 2 ? piece::BUSH : piece::PLANTER, this->At({-6 + i * 4.6, k * 10.2, top + .12}, Pi / 2));
		if (glass) {
			Block t{-8.2, 5.4, -8.4, 8.4, 9, Curtain, Rgb(0xC9E4E6), Top::Plain};
			t.z = b.High(); t.upper = true; t.round = GLASS_ROUND; t.odd = true;
			t.pick = [](int, int, int, int) { return 1; };
			this->Build(t);
			Block u = t;
			u.x0 += 2; u.x1 -= 2; u.y0 += 2.6; u.y1 -= 2.6; u.floors = 4; u.z = t.High();
			this->Build(u);
			const Frame lift = this->At({(t.x0 + t.x1) / 2, t.y0 - .05, t.z}, -Pi / 2);
			const double high = t.High() - t.z;
			const int n = static_cast<int>(std::ceil(high / 4));
			for (int i = 0; i < n; i++) this->Add(piece::LIFT_RAIL, lift.Moved({0, 0, i * high / n}), WHITE, {1, 1, high / n / 4});
			this->out.moving.push_back({Mover::Way::Lift, {piece::LIFT_CAR, lift.Moved({0, 0, .2}), 1, WHITE, WHITE}, 1.6, high - 3.2, this->r.In(0, 30), 0});
			this->Garden(3.2, 5, -6, 6, t.High() + .12);
			this->Add(piece::ROOF_HUT, this->At({-1.4, 0, u.High() + .1}), Rgb(0xF4EFE4), {1.4, 1.5, 1.3});
			this->Crown(a, u);
			return;
		}
		Block t{-7.6, 5.4, -8, 8, size == 3 ? 4 : 7, Ashlar, pale, size == 3 ? Top::Mansard : Top::Flat};
		t.z = b.High(); t.upper = true; t.odd = true;
		t.pick = [](int side, int floor, int i, int count) { return side % 2 == 0 && i == count / 2 ? Balcony : floor % 3 == 0 ? Tall : Window; };
		this->Build(t);
		if (size == 3) {
			this->OnRoof(t, false);
			this->Add(piece::CLOCK_GABLE, this->At({t.x1 + .10, 0, t.High() + .1}));
			this->Clock({t.x1 + .19, 0, t.High() + 1.85}, 0, 1.5);
			this->Colours({-1, 0, t.High() + CITY_ROOF}, a.colours[0], 1.2);
			return;
		}
		Block u{-4.9, 2.7, -4.8, 4.8, 3, Ashlar, pale, Top::Flat};
		u.z = t.High(); u.upper = true; u.odd = true; u.pick = t.pick;
		this->Build(u);
		this->Add(piece::TOWN_SPIRE, this->At({-1.1, 0, u.High() + .1}), pale);
		for (int side = 0; side < 4; side++) { const Frame f = Frame{{-1.1, 0, u.High() + 4.7}}.Turned(side * Pi / 2).Moved({2.14, 0, 0}); this->Clock(f.o, side * Pi / 2, 1.9); }
		this->Crown(a, u);
	}

	/** Badges on the four sides of a tower. */
	void Crown(const HeadArt &a, const Block &t)
	{
		const bool small = t.x1 - t.x0 < 5;
		const double z = t.High() - (small ? 1.55 : 1.7), size = small ? .9 : 1.45;
		for (int side = 0; side < 4; side++) {
			double length;
			const Frame f = this->Side(t, side, length);
			const V3 p = this->Local(f, {.06, 0, z - t.z});
			this->Add(piece::HEAD_BADGE, this->At(p, side * Pi / 2), a.colours[0], WHITE, size);
			this->Lamp(this->Local(f, {1, 0, z - t.z}), 9);
		}
	}

	/** The toy world: a castle of blocks, or three globes of glass. */
	void ToyStation(bool globes)
	{
		const double front = globes ? 4.35 : 2.6;
		this->In(globes ? piece::STATION_GLOBES : piece::STATION_BLOCKS, {}, 0, this->Pick({0xF06A8A, 0x4FB6C8, 0xF2A53A, 0x8E6FD0, 0x5DBB63, 0xE8574A}));
		for (double k : {-1.0, 1.0}) {
			const double yaw = k > 0 ? 0 : Pi;
			if (globes) { this->In(piece::NAME_SIGN, {k > 0 ? 4.25 : -4.55, 0, 3.98}, yaw, this->accent, .9); if (k > 0) this->Dial({4.12, 0, 4.98}, yaw, .8); }
			else { this->In(piece::NAME_SIGN, {k > 0 ? 2.60 : -3.80, 0, 3.98}, yaw, this->accent, 1.15); this->Dial({k > 0 ? 2.56 : -3.76, 0, 5.62}, yaw, 1.35); }
			this->Stand(piece::STREET_LAMP, front + 1.5, k * 3.1); this->Lamp({front + 1.5, k * 3.1, this->Land(front + 1.5, k * 3.1) + 3}, 11);
			this->Stand(piece::BENCH, front + .7, k * 6.4, 0, 1, this->accent);
			for (int i = 0; i < 3; i++) this->Stand(piece::FLOWERS, front + .8, k * (4.4 + i * 2.0), this->r.In(0, 6));
			this->Stand(this->r.Chance(.5) ? piece::LOLLY : piece::CONE, front + 2.6, k * 9.6, this->r.In(0, 6), .6);
			this->Lamp({-4.6, k * 6, this->floor + 4}, 10);
		}
		this->Lamp({front, 0, this->floor + 3.2}, 9);
		this->Down(globes ? 4.35 : 3.05, 0, .12, 4);
	}

	/** Stations since 1950, with flat roofs, wide windows and a plain tower with clocks, and since 1985, with glass, light wood and bicycles. In the colours of their world. */
	void NewStation(StationLook look, bool late)
	{
		const int world = this->clime == Clime::Cold ? 1 : this->clime != Clime::Hot ? 0 : this->dry ? 2 : 3;
		constexpr uint32_t WALLS[4][4] = {{0xE2A078, 0xF4E6CC, 0xC9D3B4, 0xEFD9B8}, {0xC4694A, 0xDDB055, 0x8FABB8, 0xEFE4CC}, {0xF1DDB4, 0xE9C592, 0xE3AE80, 0xF8EEDB}, {0x8CC7B8, 0xE9A88B, 0xF0CF86, 0xF5EEDD}};
		constexpr uint32_t SECOND[4][2] = {{0xD98E6B, 0xB9CBD0}, {0xA83A2C, 0xEFE4CC}, {0xD98F62, 0x8FB7B4}, {0xC9925F, 0xF5EEDD}}, WOODS[4][2] = {{0xD9A86A, 0xC98A5C}, {0xA83A2C, 0xC08A55}, {0xE3AE80, 0xD98F62}, {0xB97A4A, 0x9C6B45}};
		const V3 wall = Rgb(WALLS[world][this->r.Below(4)]), second = Rgb(SECOND[world][this->r.Below(2)]), wood = Rgb(WOODS[world][this->r.Below(2)]), glass = Rgb(late ? 0xBFE0E6 : 0xD8E8DC);
		const double z = this->floor + .12, k = this->r.Chance(.5) ? 1 : -1;
		this->wood = this->accent * 1.3;
		/** From `a` to `b` along the platform, seen from the end that the dice chose. `shut` is the end that stands against another part: -1, 1 or 0. */
		const auto block = [&](double x0, double x1, double a, double b, int floors, int finish, V3 tint, int shut) {
			Block q{x0, x1, std::min(k * a, k * b), std::max(k * a, k * b), floors, finish, tint, Top::Plain};
			q.z = z;
			if (shut != 0) { const int side = shut * k > 0 ? 1 : 3; q.closed[side] = q.joined[side] = true; }
			return q;
		};
		const auto hall = [](int side, int floor, int i, int count) { return floor > 0 ? Tall : side == 0 && i == count / 2 ? 2 : side % 2 == 0 ? 3 : 1; };
		const auto plain = [](int side, int, int i, int) { return side % 2 == 0 || i % 2 ? 1 : 0; };
		const auto dials = [&](double x, double y, double high, double half_x, double half_y, double size) { for (int s = 0; s < 4; s++) { const double yaw = s * Pi / 2; this->Dial({x + half_x * std::cos(yaw), y + half_y * std::sin(yaw), high}, yaw, size); } };
		/** The name on both sides, over the street and over the platform. */
		const auto names = [&](double front, double back, double y, double high, double size) { this->In(piece::NAME_SIGN, {front + .1, y, high}, 0, this->accent, size); this->In(piece::NAME_SIGN, {back - .1, y, high}, Pi, this->accent, size); };
		/** A wing below a low roof: of boards, or of clay in the desert. */
		const auto wing = [&](double x0, double x1, double a, double b, int shut) {
			if (world == 2) { Block q = block(x0, x1, a, b, 1, Modern, wood, shut); q.base = 3.3; q.pick = plain; this->Build(q); return; }
			this->Kit({x0, x1, std::min(k * a, k * b), std::max(k * a, k * b), 1, false, shut * k > 0 ? 2 : 8, 1.0}, piece::WOOD_BLANK, piece::WORKS_ROOF + static_cast<int>(Cover::Slate), wood, RoofTint(3, 5, true), [](int side, int, int i, int) { return side % 2 == 0 ? 1 : i % 2; });
		};
		double front = 2.7, door = 0;
		if (look == StationLook::Town && this->newest) {
			this->Add(piece::STATION_WAVE, this->At({0, 0, this->floor}), this->accent * 1.5);
			names(2.72, -4.1, 5.4, 3.5, .9);
			for (double s : {-1.0, 1.0}) this->Dial({s > 0 ? 2.74 : -4.12, 5.4, 5.3}, s > 0 ? 0 : Pi, 1.5);
			front = 3.9;
		} else if (look == StationLook::Village && this->newest) {
			/* The same roof, smaller, between two wings of wood. */
			this->Add(piece::STATION_WAVE_PART, this->At({0, 0, this->floor}), this->accent * 1.5);
			names(3.72, -4.1, 0, 3.4, .9);
			wing(-3.4, 1.6, -11, -4.0, 1); wing(-3.4, 1.6, 4.0, 11, -1);
			for (double s : {-1.0, 1.0}) this->Dial({s > 0 ? 1.68 : -3.48, k * 7.6, 2.95}, s > 0 ? 0 : Pi, .6);
			front = 3.9;
		} else if (look == StationLook::Halt) {
			front = 0;
			if (!late) { Block q = block(-4.05, 0, -4.2, 4.2, 1, Modern, wall, 0); q.base = 3.4; q.odd = true; q.pick = hall; this->Build(q); }
			else if (world == 2) { Block q = block(-4.05, 0, -4.2, 4.2, 1, Modern, wood, 0); q.base = 3.3; q.odd = true; q.pick = hall; this->Build(q); }
			else this->Kit({-4.05, 0, -4.2, 4.2, 1, false, 0, .9}, piece::WOOD_BLANK, piece::WORKS_ROOF + static_cast<int>(Cover::Slate), wood, RoofTint(3, 5, true), [](int side, int, int i, int count) { return side == 0 && i == count / 2 ? static_cast<int>(Entry) : side % 2 == 0 ? static_cast<int>(Pane) : 1; });
			names(0, -4.05, door, late && world != 2 ? 2.95 : 3.55, .8);
			for (double s : {-1.0, 1.0}) this->Dial({s > 0 ? .08 : -4.13, k * 4.0, 2.7}, s > 0 ? 0 : Pi, .5);
			for (double y : {-1.9, 1.9}) this->WallLamp({.12, door + y, 2.6}, 0, .9);
			this->HaltGarden();
			this->Down(1.7, door, .05, 2.6);
			return;
		}
		if (this->newest) {
			/* Built above. */
		} else if (look == StationLook::Village && !late) {
			/* A hall of glass, a tower of bricks and a low wing. */
			door = k * 5.15;
			Block q = block(-3.9, 2.6, -1, 11.3, 1, Curtain, glass, 0); q.odd = true; q.round = GLASS_ROUND; q.pick = [](int side, int, int i, int count) { return side == 0 && i == count / 2 ? 2 : 1; }; this->Build(q);
			Block low = block(-3.6, 1.6, -11.2, 1.2, 1, Modern, wall, 1); low.base = 3.6; low.pick = [](int side, int, int i, int) { return side == 0 ? (i == 0 ? 3 : 1) : i % 2; }; this->Build(low);
			const bool bricks = world == 0;
			Block tower = block(0, 3.1, -1.6, 1.2, 3, bricks ? Brick : Modern, bricks ? this->Bricks() : second, 0); tower.pick = [](int, int, int, int) { return 0; }; this->Build(tower);
			dials(1.55, k * -.2, 9.0, 1.61, 1.46, 1.3);
			names(2.6, -3.9, door, 4.5, 1);
		} else if (look == StationLook::Village) {
			/* A round room of glass between two wings of wood. */
			door = k * .9;
			Block q = block(-3.9, 2.8, -3.6, 5.4, 1, Curtain, glass, 0); q.odd = true; q.round = GLASS_ROUND; q.pick = [](int side, int, int i, int count) { return side == 0 && i == count / 2 ? 2 : 1; }; this->Build(q);
			wing(-3.4, 1.6, -11, -3.5, 1); wing(-3.4, 1.6, 5.3, 11, -1);
			for (double y : {-1.2, 1.4}) this->In(piece::SUN_PANELS, {-1.6, k * y, 4.25});
			names(2.8, -3.9, door, 4.5, .95);
			for (double s : {-1.0, 1.0}) this->Dial({s > 0 ? 1.68 : -3.48, k * 7.6, 2.95}, s > 0 ? 0 : Pi, .6);
			this->Stand(piece::STREET_CLOCK, 5.0, k * 6.6);
		} else if (!late) {
			/* Offices, a hall with two rows of windows, and a tower that one sees from far away. */
			door = k * -1.6;
			Block q = block(-3.9, 2.6, -8.2, 5.0, 2, Modern, wall, 1); q.odd = true; q.pick = hall; this->Build(q); this->Deco(q, WHITE, true);
			Block office = block(-3.9, 1.8, 5.0, 11.5, 4, Modern, second, 0); office.pick = [](int side, int floor, int, int) { return floor > 0 ? Tall : side == 0 ? 3 : 1; }; this->Build(office);
			Block tower = block(-2.6, .4, -11.5, -8.2, 5, Modern, wall, 0); tower.pick = [](int, int floor, int, int) { return floor == 0 ? 1 : 0; }; this->Build(tower);
			dials(-1.1, k * -9.85, 15.5, 1.58, 1.73, 1.7);
			for (double y : {-4.2, 1.0}) this->Flag({1.8, k * y, q.High() + 1.5}, .8);
			names(2.72, -3.9, door, 7.7, 1.4);
		} else {
			/* The hall of glass and steel, shorter, and a round tower of offices beside it. */
			door = k * -3.2;
			this->Add(piece::STATION_GLASS, this->At({0, door, this->floor}), this->accent * 1.5, {1, .72, 1});
			Block tower = block(-3.4, 2.2, 5.5, 11.5, 5 + this->r.Below(2), Curtain, glass, 0); tower.round = GLASS_ROUND; tower.pick = [](int side, int floor, int i, int) { return floor == 0 && side == 0 && i == 0 ? 2 : 1; }; this->Build(tower);
			this->Garden(-2.6, 1.4, std::min(k * 6.3, k * 10.7), std::max(k * 6.3, k * 10.7), tower.High() + .12);
			for (double s : {-1.0, 1.0}) this->Dial({s > 0 ? 2.32 : -3.52, k * 8.5, 13.4}, s > 0 ? 0 : Pi, 2);
			names(3.99, -3.66, door, 3.92, 1.1);
			front = 4.3;
		}
		/* Before it: steps, seats, plants and bicycles. */
		this->Down(front + (look == StationLook::Town && late ? 0 : 1.7), door, .05, 4);
		this->Lamp({front + .8, door, z + 3.3}, 9);
		for (double s : {-1.0, 1.0}) {
			this->Lamp({-4.9, s * 5, this->floor + 4.5}, 11);
			for (int i = 0; i < 2; i++) { const double y = door + s * (3.6 + i * 2.7); if (std::abs(y) < 11.5) this->Stand(piece::PLANTER, front + .9, y, Pi / 2); }
			if (const double y = door + s * 9.6; std::abs(y) < 11.5) { if (late) this->Stand(piece::BIKE_STAND, front + 1.2, y); else this->Stand(piece::BENCH, front + .8, y, 0, 1, this->accent); }
		}
		for (int i = 0; i < 2; i++) this->Stand(piece::BICYCLE, front + 1.0, k * -10.6 + i * .7, .15, 1, this->Pick({0xD9483B, 0x3E8E6A, 0x2F6FA8, 0xE0A030}));
		this->Stand(piece::BIRCH, front + 3.2, k * 11.4, this->r.In(0, 6), .7);
	}

	/** A hall of glass that rises from the street. */
	void GlassStation()
	{
		this->In(piece::STATION_GLASS, {}, 0, this->accent * 1.5);
		this->In(piece::NAME_SIGN, {4.09, 0, 3.92}, 0, this->accent, 1.15);
		this->In(piece::NAME_SIGN, {-3.76, 0, 3.12}, Pi, this->accent);
		this->Dial({-3.76, 0, 4.35}, Pi, 1.15);
		this->Down(4.3, 0, .12, 4);
		this->Lamp({3.3, 0, this->floor + 3.6}, 9);
		for (double k : {-1.0, 1.0}) {
			this->Lamp({-4.9, k * 5, this->floor + 6}, 12);
			for (int i = 0; i < 3; i++) this->Stand(piece::PLANTER, 4.35, k * (3.6 + i * 2.7), Pi / 2);
			this->Stand(piece::STREET_LAMP, 4.4, k * 2.75);
			this->Lamp({4.4, k * 2.75, 3.4}, 10);
		}
		/* Seats under parasols, an advertising column and flags, so that the square is used. */
		if (this->art.clime != Clime::Cold) for (double y : {6.0, 8.8}) { this->Stand(piece::TABLE, 6.1, y, .3 * y); this->Stand(piece::PARASOL, 6.1, y, 0, 1, this->accent * 1.4); }
		this->Stand(piece::AD_COLUMN, 6.2, -6.4);
		for (int i = 0; i < 4; i++) this->Stand(piece::BICYCLE, 4.3, -10.8 + i * .0 + (i - 1.5) * .7, .15, 1, this->Pick({0xD9483B, 0x3E8E6A, 0x2F6FA8, 0xE0A030}));
	}

	/** A wooden home of the north, on the plot of an old one. Since 1950 long and low below a flat roof, since 1985 a steep dark barn beside a room of glass. As FlatHouse. */
	void NorthHome(Body body, V3 at, Site &site, bool late)
	{
		const V3 low = PlanOf(body).Low() + at, high = PlanOf(body).High() + at;
		const double wide = high.y - low.y, deep = high.x - low.x;
		const bool town = this->art.kind == Town::GableHouse, small = this->art.kind == Town::Cottage; // In a row, and with one floor.
		const bool shut[4] = {false, site.right, false, site.left};
		Random p(site.seed ^ 0x3F0C);
		constexpr uint32_t EARLY[] = {0x6E93A6, 0xD9A441, 0x8C9F78, 0xC4694A, 0xE8DCC4, 0x5C7F93}, LATE[] = {0x4A4C52, 0xA83A2C, 0xC98A5C, 0x5A5148, 0xE8DCC4, 0x3F5560}, ROOFS[] = {0x6B4636, 0x4A464A, 0x5E4A42}, DOORS_OF[] = {0xB5482F, 0xE0A63A, 0x2F6B5E, 0x3D5A73};
		const V3 paint = Rgb(late ? LATE[p.Below(6)] : EARLY[p.Below(6)]), dark = Rgb(ROOFS[late ? 1 : p.Below(3)]), tiles{dark.x / .097, dark.y / .143, dark.z / .203};
		const int roof = piece::WORKS_ROOF + static_cast<int>(Cover::Slate);
		this->accent = Rgb(DOORS_OF[p.Below(4)]); this->floor = -.12;
		const auto side_of = [&](int side, int i) { return shut[side] ? 0 : i % 2; };
		double front = high.x, door = 0;
		if (!late) {
			/* One slope to the street and one to the garden. In a village a part of the house comes forward. */
			const int bays = std::max(1, static_cast<int>(std::lround(wide / 2.75)));
			const bool wing = !town && p.Chance(.5), garage = !town && p.Chance(.7);
			const double back = wing ? 1.8 : 0, middle = low.y + wide * (bays > 3 ? 2. : 1.) / bays;
			const int entry = town ? 0 : bays > 3 ? 2 : 1;
			this->Kit({low.x, high.x - back, low.y, high.y, town ? 2 : 1, false, 0, (deep - back) * .21}, piece::WOOD_BLANK, roof, paint, tiles, [&](int side, int floor, int i, int count) {
				if (side != 0) return side_of(side, i);
				if (floor > 0) return static_cast<int>(Pane);
				return i == std::min(entry, count - 1) ? static_cast<int>(Entry) : garage && i == count - 1 ? static_cast<int>(Gate) : wing && i < entry ? 0 : static_cast<int>(Pane);
			});
			if (wing) this->Kit({high.x - deep * .6, high.x, low.y, middle, 1, true, 4, std::min(1.7, (middle - low.y) * .3)}, piece::WOOD_BLANK, roof, paint, tiles, [&](int side, int, int i, int) { return side == 0 ? static_cast<int>(Pane) : side_of(side, i); });
			front = high.x - back; door = low.y + (entry + .5) * wide / bays;
			if (garage) site.drive = high.y - wide / bays / 2 - at.y;
			this->Add(piece::CHIMNEY, this->At({(low.x + front) / 2 - .6, (low.y + high.y) / 2 + .8, (town ? 2 : 1) * 3.15 + .1}));
			this->out.marks.push_back({Mark::Kind::Smoke, this->art.frame.At({(low.x + front) / 2 - .6, (low.y + high.y) / 2 + .8, (town ? 2 : 1) * 3.15 + 2.5}), .25});
		} else {
			/* Its gable looks at the street. The room of glass is as high as one floor, with a terrace or panels on it. */
			const double barn = wide < 8 ? wide : wide * .5, edge = low.y + barn;
			const int floors = small ? 1 : 2;
			this->Kit({low.x, high.x, low.y, edge, floors, true, 0, barn * (small ? .45 : .6)}, piece::WOOD_BLANK, roof, paint, tiles, [&](int side, int floor, int i, int) { return side == 0 ? static_cast<int>(floor == 0 && i == 0 ? Entry : Pane) : side_of(side, i); });
			door = low.y + barn / std::max(1L, std::lround(barn / 2.75)) / 2;
			if (barn < wide) {
				Block room{low.x + 1.2, high.x - 1.6, edge, high.y, 1, Modern, Rgb(p.Chance(.5) ? 0xC98A5C : 0xEFE4CC), Top::Plain};
				room.base = 3.1; room.closed[3] = room.joined[3] = true; room.closed[1] = shut[1];
				room.pick = [](int side, int, int, int) { return side == 2 ? 1 : 3; };
				this->wood = Rgb(0x4A464A);
				this->Build(room);
				const double top = room.High() + .12;
				if (this->art.year >= 2000) for (double y = edge + 1.3; y < high.y - 1; y += 2.2) this->Add(piece::SUN_PANELS, this->At({(room.x0 + room.x1) / 2, y, top}));
				else this->Garden(room.x0 + .6, room.x1 - .6, edge + .6, high.y - .6, top);
			}
			if (p.Chance(.5)) this->Stand(piece::LOG_STACK, high.x - .8, high.y - 1.6, 0, .35);
		}
		if (!town) this->Stand(p.Chance(.5) ? piece::SPRUCE : piece::BIRCH, low.x - 2.2, low.y + wide * p.Unit(), p.In(0, 6), .7);
		site.entry = V3{front, door, 0} - at;
	}

	/** A home of the desert since 1950: white and low, with shade before large windows. Since 1985: blocks of clay that cross each other, and glass in their shade. */
	void DesertHome(double w, double d, bool late)
	{
		constexpr uint32_t SAND[] = {0xF8EEDB, 0xE8B98E, 0xF1DDB4, 0xEFC9A4}, CLAY[] = {0xD98F62, 0xE3AE80, 0xC9785A, 0xF8EEDB}, DOORS_OF[] = {0x2F7F9A, 0x7A4F32, 0x2F6B5E, 0xC9583C};
		const V3 sand = Rgb(SAND[this->r.Below(4)]), clay = Rgb(CLAY[this->r.Below(4)]);
		this->wood = Rgb(DOORS_OF[this->r.Below(4)]);
		const int floors = std::clamp(this->art.floors, 1, 3);
		const double y0 = -w / 2 + (this->art.left ? 0 : .3), y1 = w / 2 - (this->art.right ? 0 : .3), x0 = -d / 2, x1 = d / 2, out = late && floors > 1 ? 1.4 : 0;
		const int bays = std::max(1, static_cast<int>(std::lround((y1 - y0) / CITY_BAY)));
		const double bay = (y1 - y0) / bays;
		const int entry = bays > 2 ? 1 : 0;
		const bool garage = bays > 2 && this->r.Chance(.6), open = late && floors > 1 && bays > 2;
		Block low{x0, x1 - out, y0, open ? y1 - bay : y1, floors > 1 ? floors - 1 : 1, Modern, late ? clay : sand, Top::Plain};
		low.base = DESERT_BASE; low.closed[1] = !open && this->art.right; low.closed[3] = this->art.left;
		low.pick = [=](int side, int floor, int i, int count) { return side != 0 ? i % 2 : floor > 0 ? Tall : i == std::min(entry, count - 1) ? 2 : garage && i == count - 1 ? 4 : 1; };
		this->Build(low);
		const double top = low.High() + .12;
		if (open) { // A room of glass below the end of the upper block.
			Block glass{x0 + .4, x1 - 2.8, low.y1, y1 - .2, low.floors, Modern, sand * .92, Top::None};
			glass.base = DESERT_BASE; glass.closed[3] = glass.joined[3] = true; glass.closed[1] = this->art.right; glass.pick = [](int, int floor, int, int) { return floor > 0 ? Tall : 1; };
			this->Build(glass);
			for (double x : {x0 + .25, x1 - .25}) this->Add(piece::HUT_POST, this->At({x, y1 - .25, -this->art.base - .4}), sand, {2.4, 2.4, low.High() + this->art.base + .4});
		}
		if (floors > 1) { // Above one end, and the rest is a terrace.
			const int part = bays > 1 ? std::max(1, bays - 1) : 1;
			Block up{late ? x0 + .4 : x0 + .6, late ? x1 : x1 - 1, y1 - part * bay, y1, 1, Modern, late ? sand : this->r.Chance(.5) ? clay : sand, Top::Plain};
			up.z = low.High(); up.upper = true; up.closed[1] = this->art.right; up.closed[3] = this->art.left && part == bays;
			up.pick = [](int side, int, int i, int) { return side == 0 ? Tall : i % 2 ? Window : 0; };
			this->Build(up);
			if (out > 0) for (int i = 0; i < 2; i++) this->Add(piece::FLAT_ROOF, this->At({x1 - out / 2, up.y0 + (i + .5) * (up.y1 - up.y0) / 2, up.z}).Rolled(Pi), sand, {out / 4, (up.y1 - up.y0) / 8, 1}); // Its floor, seen from the street.
			const double sky = up.High() + .12;
			if (late) { for (double y = up.y0 + 1.4; y < up.y1 - 1; y += 2.3) this->Add(piece::SUN_PANELS, this->At({up.x0 + 2.2, y, sky})); }
			if (up.y0 - y0 > 2.6) { if (late) this->Garden(x0 + .6, x1 - out - .6, y0 + .6, up.y0 - .3, top); else this->Add(piece::SHADE_SEAT, this->At({x0 + 2.2, (y0 + up.y0) / 2, top}), Rgb(0xC9583C)); }
		} else if (w > 6) { if (late) for (double y = y0 + 1.6; y < y1 - 1.2; y += 2.3) this->Add(piece::SUN_PANELS, this->At({x0 + 2, y, top})); else this->Add(piece::SHADE_SEAT, this->At({x0 + 2.4, y1 - 2.4, top}), Rgb(0xC9583C)); }
		if (!late && this->art.front > 1.3) for (int i = 0; i < bays; i++) if (i != entry && !(garage && i == bays - 1)) this->Add(piece::SHADE_CLOTH, this->At({x1, y0 + (i + .5) * bay, 2.75}), this->wood * .5 + Rgb(0xE0A63A) * .5, {1, std::min(1.25, bay / 2.4), 1});
		if (this->art.front > 2.2) for (int i = 0; i < bays; i++) if (i != entry && !(garage && i == bays - 1)) { const double q = this->r.Unit(); this->Stand(q < .35 ? piece::CACTUS : q < .65 ? piece::PALM : q < .85 ? piece::CITRUS : piece::CLAY_JARS, x1 + this->art.front * .62, y0 + (i + .5) * bay, this->r.In(0, 6), q < .35 ? .5 : q < .65 ? .6 : q < .85 ? .7 : 1); }
	}

	/** A home of the rainforest since 1950: larger windows and a low roof of tin. Since 1985: brown wood and glass, high on posts where its steps have room. */
	void RainHome(double w, double d, bool late)
	{
		constexpr uint32_t EARLY[] = {0x74BBAA, 0xE98A6B, 0xF0C65A, 0x7FA8CF, 0xF5EEDD}, LATE[] = {0x9C6B45, 0xB97A4A, 0x7E5A42, 0xC9925F}, TIN[] = {0xB5533C, 0x5E8A96, 0x7F9C8E}; // Of their time.
		const V3 paint = Rgb(late ? LATE[this->r.Below(4)] : EARLY[this->r.Below(5)]), rail = Rgb(late ? 0xB98050 : 0xF4EEDF), post = Rgb(late ? 0xB79A78 : 0xF4EEDF);
		const bool stilts = OnStilts(this->art);
		const int floors = std::max(1, std::min(this->art.floors, 3) - stilts); // The space under it is as high as a floor.
		const double y0 = -w / 2 + (this->art.left ? 0 : .35), y1 = w / 2 - (this->art.right ? 0 : .35), x0 = -d / 2 + .25, wide = y1 - y0, deck = d > 6.4 ? HUT_DEEP : 0, x1 = d / 2 - deck - .1, lift = stilts ? 2.5 : .9, down = this->art.base + .4, front = x1 + deck;
		const int bays = std::max(1, static_cast<int>(std::lround(wide / HUT_BAY)));
		const double bay = wide / bays;
		const int entry = bays > 2 ? 1 : 0;
		Block home{x0, x1, y0, y1, floors, Modern, paint, Top::None};
		home.z = lift; home.upper = true; home.closed[1] = this->art.right; home.closed[3] = this->art.left;
		const double wall = wide / std::max(1L, std::lround(wide / CITY_BAY)), step = y0 + (entry + .5) * bay;
		home.pick = [=](int side, int floor, int i, int) { return side == 0 ? (floor == 0 && std::abs(y0 + (i + .5) * wall - step) < wall / 2 + .01 ? 0 : Tall) : late && i % 2 == 0 ? Tall : i % 2; };
		this->Build(home);
		const double top = home.High();
		this->Add(piece::HUT_DOOR, this->At({x1 + .03, step, lift}), rail, {1, std::min(1.0, wall / HUT_BAY), 1});
		for (int i = 0; i <= bays; i += bays > 3 && i < bays - 1 ? 2 : 1) for (double x : {x0 + .15, (x0 + x1) / 2, x1 - .15}) this->Add(piece::HUT_POST, this->At({x, std::clamp(y0 + i * bay, y0 + .15, y1 - .15), -down}), post, {1.6, 1.6, down + lift + .1});
		if (stilts) for (int i = 0; i < 2; i++) this->Add(piece::FLAT_ROOF, this->At({(x0 + x1) / 2, y0 + (i + .5) * wide / 2, lift}).Rolled(Pi), paint, {(x1 - x0) / 4, wide / 8, 1}); // Its floor, seen from below.
		if (deck > 0) {
			for (int floor = 0; floor < floors; floor++) for (int i = 0; i < bays; i++) this->Add(floor == 0 && i == entry ? piece::HUT_DECK_OPEN : piece::HUT_DECK, this->At({x1, y0 + (i + .5) * bay, lift + floor * CITY_FLOOR}), rail, {1, bay / HUT_BAY, 1});
			for (int i = 0; i <= bays; i++) this->Add(piece::HUT_POST, this->At({front - .1, std::clamp(y0 + i * bay, y0 + .07, y1 - .07), -down}), rail, {.8, .8, top + down});
		}
		/* The roof reaches far out, but not over a neighbour. */
		const double rx0 = x0 - .5, rx1 = front + .5, ry0 = y0 - (this->art.left ? 0 : .5), ry1 = y1 + (this->art.right ? 0 : .5), dx = rx1 - rx0, dy = ry1 - ry0, high = std::clamp(std::min(dx, dy) / 8, .62, 1.25) * (late ? .55 : .7);
		this->Add(piece::HUT_TIN, this->At({(rx0 + rx1) / 2, (ry0 + ry1) / 2, top - .02}, dx > dy ? Pi / 2 : 0), late ? Rgb(0x5E6A66) : Rgb(TIN[this->r.Below(3)]), dx > dy ? V3{dy / 8, dx / 8, high} : V3{dx / 8, dy / 8, high});
		if (late) this->Add(piece::SUN_PANELS, this->At({(rx0 + rx1) / 2 + dx * .2, (ry0 + ry1) / 2, top + high * 1.1}), WHITE, WHITE, .9);
		const int steps = std::clamp(static_cast<int>(std::ceil((lift - this->Land(front + 1, step) - .3) / HUT_LIFT)), 1, 6);
		for (int i = 0; i < steps; i++) this->Add(piece::HUT_STEPS, this->At({front + i * HUT_LIFT * 1.35, step, lift - i * HUT_LIFT}), Rgb(0xB79A78));
		if (stilts) { this->Stand(piece::BICYCLE, x0 + 2, y1 - 1.6, .3); this->Stand(piece::CRATES, x0 + 1.4, y0 + 1.8); }
		if (this->art.front > 2) for (int i = 0; i <= bays; i++) {
			const double y = y0 + this->r.Unit() * wide, q = this->r.Unit();
			if (std::abs(y - step) > 1.3) this->Stand(q < .45 ? piece::FERN : q < .75 ? piece::BUSH : q < .9 ? piece::FLOWERS : piece::PALM, front + this->r.In(.8, std::min(this->art.front, 4.0) - .4), y, this->r.In(0, 6), q < .45 ? this->r.In(1.0, 1.6) : q < .9 ? this->r.In(.7, 1.0) : .55);
		}
	}

	/** Buildings that have a body of their own, side by side when the plot has room for more. */
	/** A home since 1960, on the plot of an old one, around `at`. Tells `site` where its door and its garage are. */
	void FlatHouse(Body body, V3 at, Site &site)
	{
		const V3 low = PlanOf(body).Low() + at, high = PlanOf(body).High() + at;
		const bool wing = body == Body::Corner || body == Body::Villa, bungalow = body == Body::Cottage, twin = body == Body::Twin, row = body == Body::Row;
		Random p(site.seed ^ 0x3F0C), of(row ? this->art.seed : site.seed); // The homes of a row look alike.
		constexpr uint32_t WALLS[] = {0xFBF4E4, 0xF7EFDC, 0xEFD9B8, 0xE9C3A4, 0xCFDDD6, 0xF1DC9A}, DOORS_OF[] = {0x8A5A2E, 0xB8623E, 0x3D5A73, 0x4E7A6A, 0xC8963C};
		Block b{low.x, high.x - (wing ? 2.8 : 0), low.y, high.y, bungalow ? 1 : 2, Modern, Rgb(WALLS[of.Below(6)]), Top::Plain};
		b.base = 3.2; b.closed[1] = site.right; b.closed[3] = site.left;
		this->wood = Rgb(DOORS_OF[p.Below(5)]);
		const int style = of.Below(3);
		const bool garage = !twin && !row && p.Chance(.6);
		b.pick = [=](int side, int floor, int i, int count) {
			const int mirrored = twin && i >= count / 2 ? count - 1 - i : i;
			if (side == 0 && floor == 0) return twin ? (mirrored == count / 2 - 1 ? 2 : 1) : i == 0 ? 2 : wing ? 0 : garage && i == count - 1 ? 4 : 1;
			if (side == 0) return style == 2 && mirrored == 0 ? Balcony : style == 0 || mirrored % 2 == 0 ? Tall : Window;
			return side == 2 ? (floor == 0 ? 1 : Window) : i % 2 == 0 ? (floor == 0 ? 1 : Window) : 0;
		};
		this->Build(b);
		const int bays = std::max(1, static_cast<int>(std::lround((b.y1 - b.y0) / CITY_BAY)));
		const double bay = (b.y1 - b.y0) / bays, door = b.y0 + bay * (twin ? bays / 2 - .5 : .5), roof = b.High() + .12;
		Block last = b;
		if (wing) { // Lower, with a terrace on it.
			Block low_part = b;
			low_part.x0 = b.x1 - .3; low_part.x1 = high.x; low_part.y0 = b.y0 + bay * 1.1; low_part.floors = 1;
			low_part.closed[2] = low_part.joined[2] = true;
			low_part.pick = [=](int side, int, int i, int count) { return side == 0 ? (garage && i == count - 1 ? 4 : 1) : i % 2; };
			this->Build(low_part);
			last = low_part;
			this->Add(piece::PARASOL, this->At({high.x - 1.5, low_part.y0 + 1.6, low_part.High() + .12}), this->Pick({0xE9566A, 0xF5B93A, 0x4FB3A6}));
			this->Add(piece::TUB, this->At({high.x - 1, high.y - 1, low_part.High() + .12}));
		} else if (bungalow) { // One room higher at one side.
			Block room = b;
			room.y0 = (low.y + high.y) / 2; room.x0 += .6; room.x1 -= 1.4; room.y1 -= .4; room.z = b.High(); room.upper = true; room.closed[1] = false; room.closed[3] = false;
			room.tint = this->wood * .5 + b.tint * .5;
			room.pick = [](int side, int, int i, int) { return side == 0 || i % 2 == 0 ? Tall : 0; };
			this->Build(room);
		}
		if (this->art.year >= 2005 && p.Chance(.5)) this->Add(piece::SUN_PANELS, this->At({(b.x0 + b.x1) / 2 - .6, b.y0 + 2.2, roof}));
		site.entry = V3{b.x1, door, 0} - at;
		const double end = last.y1 - last.y0;
		if (garage) site.drive = last.y1 - end / std::max(1L, std::lround(end / CITY_BAY)) / 2 - at.y;
	}

	void Houses()
	{
		const Body body = BodyOf(this->art.kind, this->art.clime);
		const V3 low = PlanOf(body).Low(), high = PlanOf(body).High();
		const double wide = high.y - low.y, x = std::max(0.0, this->art.depth / 2 - high.x);
		const int count = std::clamp(static_cast<int>((this->art.width + .8) / wide), 1, 6);
		for (int i = 0; i < count; i++) {
			Site site;
			const double y = (i - (count - 1) / 2.0) * wide;
			site.body = body;
			site.seed = count == 1 ? this->art.seed : this->art.seed * 31 + i;
			site.frame = this->At({x, y, 0});
			site.left = i > 0 || this->art.left;
			site.right = i < count - 1 || this->art.right;
			site.floor = 0;
			site.front = this->art.front;
			site.town = this->art.town; site.yard = this->art.yard; site.varied = this->art.varied; site.toy = this->art.clime == Clime::Toy; site.north = this->art.periods && this->art.clime == Clime::Cold; site.grass = this->art.grass; site.vines = this->art.vines;
			if (this->art.ground) { const auto &land = this->art.ground; site.ground = [&land, x, y](double u, double v) { return land(u + x, v + y); }; }
			site.period = HomePeriodOf(this->art);
			if (FlatHome(this->art)) this->FlatHouse(body, {x, y, 0}, site);
			else if (const int world = WorldPeriodOf(this->art)) this->NorthHome(body, {x, y, 0}, site, world == 2);
			const std::vector<Placement> house = BuildHouse(site);
			this->out.still.insert(this->out.still.end(), house.begin(), house.end());
		}
	}
};

} // namespace

Lot LotOf(const TownArt &art)
{
	Lot lot{art.frame, art.width, art.depth, YardUseOf(art.kind)};
	const bool house = art.kind == Town::GableHouse || art.kind == Town::Cottage || art.kind == Town::Merchant || art.kind == Town::Farmhouse || art.kind == Town::WorkersRow || art.kind == Town::Villa || art.kind == Town::GardenHouse || art.kind == Town::WingHouse || art.kind == Town::Workshop || (art.kind == Town::Shop && PeriodOf(art) == 0 && RuralOf(art) == Rural::Plain) || art.kind == Town::Inn;
	if (!house || HasLocal(art) || (art.clime == Clime::Hot && (HasAdobe(art.kind) || (art.halls && HasSouthHall(art.kind))))) return lot;
	const Plan &plan = PlanOf(BodyOf(art.kind, art.clime));
	const V3 low = plan.Low(), high = plan.High();
	const double wide = high.y - low.y, x = std::max(0.0, art.depth / 2 - high.x); // As Houses.
	lot.width = std::clamp(static_cast<int>((art.width + .8) / wide), 1, 6) * wide;
	lot.depth = high.x - low.x;
	lot.frame = art.frame.Moved({x + (low.x + high.x) / 2, (low.y + high.y) / 2, 0});
	return lot;
}

BuildSiteArt SiteOf(const TownArt &art)
{
	BuildSiteArt a;
	const Lot lot = LotOf(art);
	a.frame = lot.frame; a.width = lot.width; a.depth = lot.depth; a.left = art.left; a.right = art.right; a.seed = art.seed; a.year = art.year; a.front = std::max(0.0, art.front); a.floors = std::max(1, art.floors);
	const bool plan = lot.width != art.width || lot.depth != art.depth;
	if (plan) { a.height = 0; for (const Volume &v : PlanOf(BodyOf(art.kind, art.clime)).volumes) a.height = std::max(a.height, v.z1); a.floors = std::max(1, static_cast<int>(std::lround(a.height / 2.9))); }
	else a.height = art.floors <= 1 ? CITY_BASE : CITY_BASE + (art.floors - 1) * CITY_FLOOR;
	a.pitched = plan;
	Random r(art.seed ^ 0x51AB); constexpr uint32_t WALLS[] = {0xDB8E70, 0xE0A67E, 0xD07F68, 0xE6C8A4}; a.wall = Rgb(WALLS[r.Below(4)]);
	if (art.ground) { const Frame from = art.frame, to = lot.frame; a.ground = [land = art.ground, from, to](double x, double y) { const V3 d = to.At({x, y, 0}) - from.o; return land(Dot(d, from.x), Dot(d, from.y)); }; }
	return a;
}

bool IsFrontDoor(int i)
{
	return (i >= piece::DOOR && i < piece::DOOR + DOORS) || i == piece::GREAT_DOOR || i == piece::BASE_DOOR || i == piece::MODERN_BASE + 2 || i == piece::GLASS_DOOR || i == piece::ADOBE_DOOR || i == piece::ADOBE_GATE || i == piece::HUT_DOOR || i == piece::WOOD_DOOR || i == piece::BRICK_DOOR || i == piece::LOG_DOOR;
}

double TopOf(const TownArt &art)
{
	if (HasLocal(art)) return LocalTop(art);
	if (PeriodOf(art) > 0 && RuralOf(art) == Rural::Plain) return CITY_BASE + (std::max(1, art.floors) - 1) * CITY_FLOOR + 1;
	if (FlatHome(art)) return 7.6;
	if (const int world = WorldPeriodOf(art)) {
		if (art.clime == Clime::Cold) return art.kind == Town::Cottage || (world == 1 && art.kind != Town::GableHouse) ? 5 : 9.5;
		const int floors = std::clamp(art.floors, 1, 3);
		if (art.dry) return DESERT_BASE + (floors - 1) * CITY_FLOOR + .6;
		return OnStilts(art) ? 2.5 + std::max(1, floors - 1) * CITY_FLOOR : .9 + floors * CITY_FLOOR;
	}
	if (RuralOf(art) != Rural::Plain) return 3.47 + RURAL_RISE;
	switch (art.kind) {
		case Town::Cottage: case Town::GardenHouse: return 7.3;
		case Town::Workshop: return 7.9;
		case Town::GableHouse: case Town::WingHouse: case Town::Farmhouse: case Town::Villa: return 10;
		case Town::WorkersRow: return 10.3;
		case Town::Shop: case Town::Inn: return 10.9;
		case Town::Merchant: return 13.8;
		default: return CITY_BASE + (std::max(1, art.floors) - 1) * CITY_FLOOR + CITY_ROOF;
	}
}

/** Something else behind each window. It lies on the glass, between the bars, because nobody can look into a room. */
static void DressWindows(const TownArt &art, std::vector<Placement> &still)
{
	struct Window { double half, z0, z1; bool open; };
	/* The holes of Upper() in city_walls.cpp and city_modern.cpp, inside their frames. */
	constexpr Window MODERN[] = {{.93, .83, 2.62, false}, {1.35, .35, 2.72, false}, {1.33, .13, 2.72, false}};
	const auto of = [&](int piece, Window &w) {
		if (piece > piece::MODERN_WALL && piece < piece::MODERN_WALL + 4) { w = MODERN[piece - piece::MODERN_WALL - 1]; return true; }
		const int at = piece - piece::CITY_WALL, kind = at % 4;
		if (at < 0 || at >= 12 || kind == 0) return false;
		const double half = at / 4 == 2 ? .78 : .60;
		w = kind == 1 ? Window{half - .06, .90, 2.70, true} : kind == 2 ? Window{half, .60, 2.75, true} : Window{.64, .15, 2.65, false};
		return true;
	};
	const bool homes = art.kind == Town::TownFlats || art.kind == Town::ModernFlats || art.kind == Town::TerracedFlats, cold = art.clime == Clime::Cold;
	Random r(art.seed * 31 + 4099);
	const size_t count = still.size();
	for (size_t i = 0; i < count; i++) {
		const Placement p = still[i];
		Window w;
		if (!of(p.piece, w)) continue;
		const bool modern = p.piece >= piece::MODERN_WALL && p.piece < piece::MODERN_WALL + 4;
		const double pick = r.Unit(), wide = 2 * w.half, high = w.z1 - w.z0;
		const uint32_t cloths[] = {0xF3E8CF, 0xD98E73, 0x7E9C8A, 0xC24B3F, 0x5E82A6, 0xE3B45A, 0xE9D6D0, 0x8C6A8E};
		const V3 cloth = Rgb(cloths[r.Below(8)]), pale = Rgb(r.Chance(.5) ? 0xE9E0CC : 0xD8CDB4);
		auto put = [&](int piece, double z, V3 tint, V3 size) { still.push_back({piece, p.frame.Moved({modern ? .022 : 0, 0, z * p.stretch.z}), p.scale, tint, {1, size.y * p.stretch.y, size.z * p.stretch.z}}); };
		const V3 whole{1, wide, high}, part{1, wide, wide};
		if (homes) {
			if (pick < .20) { const double down = r.In(.25, .8); put(piece::DRESS_BLIND, w.z1 - high * down, r.Chance(.65) ? cloth : pale, {1, wide, high * down}); }
			else if (pick < .30) put(piece::DRESS_SLATS, w.z0, pale, whole);
			else if (pick < .52) put(piece::DRESS_DRAPES, w.z0, cloth, whole);
			else if (pick < .63) put(piece::DRESS_NET, w.z0, Rgb(0xFBF7EE), whole);
			else if (pick < .75) put(piece::DRESS_PLANTS, w.z0, V3{1, 1, 1}, part);
			else if (pick < .82) put(piece::DRESS_LAMP, w.z1, cloth, part);
			else if (pick < (cold ? .84 : .90) && w.open) put(piece::DRESS_OPEN, w.z0, V3{1, 1, 1}, whole);
		} else {
			if (pick < .28) { const double down = r.In(.2, .7); put(piece::DRESS_BLIND, w.z1 - high * down, pale, {1, wide, high * down}); }
			else if (pick < .42) put(piece::DRESS_SLATS, w.z0, pale, whole);
			else if (pick < .50) put(piece::DRESS_PLANTS, w.z0, V3{1, 1, 1}, part);
			else if (pick < .56) put(piece::DRESS_LAMP, w.z1, pale, part);
			else if (pick < .60 && w.open && !cold) put(piece::DRESS_OPEN, w.z0, V3{1, 1, 1}, whole);
		}
	}
}

/** Aerials and dishes on the chimneys of homes and shops. A whole town looks at the same mast, and at the same place in the sky. */
static void DressChimneys(const TownArt &art, std::vector<Placement> &still)
{
	if (art.now < 1952 || art.kind >= Town::Chapel || art.clime == Clime::Toy) return;
	const double year = art.now, aerials = .75 * std::min({1., (year - 1950) / 25, std::max(.33, 1 - (year - 1995) / 40)}), dishes = .4 * std::clamp((year - 1986) / 18, 0., 1.);
	Random town(art.town * 977 + 11), r(art.seed * 31 + 7013);
	const double mast = town.In(0, 2 * Pi), sky = town.In(0, 2 * Pi), aerial = r.Unit(), dish = r.Unit(), size = r.In(.85, 1.1);
	const auto top = std::find_if(still.begin(), still.end(), [](const Placement &p) { return p.piece >= piece::CHIMNEY && p.piece < piece::CHIMNEY + CHIMNEYS; });
	if (top == still.end()) return;
	const Frame f = top->frame;
	if (aerial < aerials) still.push_back({piece::ROOF_AERIAL, Frame{f.At({.33, .1, 1.6})}.Turned(mast), size}); // Through the stone on top.
	if (dish >= dishes) return;
	/* On the side of the chimney that looks most that way. */
	const V3 way{std::cos(sky), std::sin(sky), 0};
	const double x = Dot(way, f.x), y = Dot(way, f.y), wide = top->piece == piece::CHIMNEY + 1 ? .62 : .40;
	still.push_back({piece::ROOF_DISH, Frame{f.At(std::abs(x) > std::abs(y) ? V3{x > 0 ? .34 : -.34, 0, 1.15} : V3{0, y > 0 ? wide : -wide, 1.15})}.Turned(sky), size});
}

static TownLook MakeTown(const TownArt &art) { if (HasLocal(art)) return BuildLocal(art); if (art.clime == Clime::Hot && HasAdobe(art.kind) && WorldPeriodOf(art) == 0) return art.dry ? BuildAdobe(art) : BuildHut(art); if (art.clime == Clime::Hot && art.halls && HasSouthHall(art.kind)) return BuildSouthHall(art); return Builder(art).Run(); }

std::span<const PanelKind> PanelKinds()
{
	constexpr V3 BAY{0, CITY_BAY, 0}, FLOOR{0, 0, CITY_FLOOR}, LOCAL{0, LOCAL_BAY, 0}, HIGH{0, 0, 3.1}, HUT{0, HUT_BAY, 0}, DECK{0, 0, HUT_FLOOR};
	static constexpr PanelKind ALL[] = {
		{piece::GLASS_PANEL, piece::GLASS_WALL, BAY, 3, FLOOR, 4}, {piece::GLASS_PAIR, piece::GLASS_WALL, BAY, 1, FLOOR, 2},
		{piece::MODERN_PANEL, piece::MODERN_WALL + 2, BAY, 3, FLOOR, 4}, {piece::GLASS_CORNER_PANEL, piece::GLASS_CORNER, BAY, 1, FLOOR, 4},
		{piece::BLANK_TRIO, piece::MODERN_WALL, BAY, 3, FLOOR, 1},
		{piece::BLANK_HIGH, piece::MODERN_WALL, BAY, 1, FLOOR, 4},
		{piece::BLANK_TALL, piece::MODERN_WALL, BAY, 1, FLOOR, 2},
		{piece::PANE_TRIO, piece::MODERN_WALL + 1, BAY, 3, FLOOR, 1},
		{piece::PANE_HIGH, piece::MODERN_WALL + 1, BAY, 1, FLOOR, 4},
		{piece::PANE_TALL, piece::MODERN_WALL + 1, BAY, 1, FLOOR, 2},
		{piece::BALCONY_TRIO, piece::MODERN_WALL + 3, BAY, 3, FLOOR, 1},
		{piece::BALCONY_HIGH, piece::MODERN_WALL + 3, BAY, 1, FLOOR, 4},
		{piece::BALCONY_TALL, piece::MODERN_WALL + 3, BAY, 1, FLOOR, 2},
		{piece::LOW_BLANK_TRIO, piece::MODERN_BASE, BAY, 3, FLOOR, 1},
		{piece::LOW_PANE_TRIO, piece::MODERN_BASE + 1, BAY, 3, FLOOR, 1},
		{piece::CORNER_HIGH, piece::MODERN_CORNER, BAY, 1, FLOOR, 4},
		{piece::CORNER_TALL, piece::MODERN_CORNER, BAY, 1, FLOOR, 2},
		{piece::FOOT_TRIO, piece::CITY_FOOT, BAY, 3, {}, 1},
		{piece::FOOT_PAIR, piece::CITY_FOOT, BAY, 2, {}, 1},
		{piece::ROOF_NINE, piece::FLAT_ROOF, {4, 0, 0}, 3, {0, 4, 0}, 3},
		{piece::ROOF_FOUR, piece::FLAT_ROOF, {4, 0, 0}, 2, {0, 4, 0}, 2},
		{piece::BRICK_SIX, piece::BRICK_WINDOW, {0, BAY_WIDE, 0}, 3, {0, 0, STOREY}, 2},
		{piece::BRICK_TRIO, piece::BRICK_WINDOW, {0, BAY_WIDE, 0}, 3, {0, 0, STOREY}, 1},
		{piece::BRICK_TALL_PAIR, piece::BRICK_WINDOW, {0, BAY_WIDE, 0}, 1, {0, 0, STOREY}, 2},
		{piece::MODERN_PAIR, piece::MODERN_WALL + 2, BAY, 1, FLOOR, 2},
		{piece::BOARDS_PANE_HIGH, piece::NORTH_PANE, LOCAL, 1, HIGH, 4},
		{piece::BOARDS_PANE_TALL, piece::NORTH_PANE, LOCAL, 1, HIGH, 2},
		{piece::LOUVRES_SIX, piece::LOUVRES, HUT, 3, DECK, 2},
		{piece::LOUVRES_TALL, piece::LOUVRES, HUT, 1, DECK, 2},
		{piece::CLAUSTRA_SIX, piece::CLAUSTRA, LOCAL, 3, HIGH, 2},
		{piece::CLAUSTRA_TALL, piece::CLAUSTRA, LOCAL, 1, HIGH, 2},
		{piece::SUN_GRID_SIX, piece::SUN_GRID, LOCAL, 3, HIGH, 2},
		{piece::SUN_GRID_TALL, piece::SUN_GRID, LOCAL, 1, HIGH, 2},
		{piece::SUN_FINS_SIX, piece::SUN_FINS, HUT, 3, DECK, 2},
		{piece::SUN_FINS_TALL, piece::SUN_FINS, HUT, 1, DECK, 2},
		{piece::GREEN_PAIR, piece::GREEN_EDGE, HUT, 2, {}, 1},
		{piece::ADOBE_WINDOW_TALL, piece::ADOBE_WINDOW, {0, ADOBE_BAY, 0}, 1, {0, 0, ADOBE_FLOOR}, 2},
		{piece::HUT_BLANK_TALL, piece::HUT_BLANK, HUT, 1, DECK, 2},
	};
	return ALL;
}

/** Puts bays together that are alike. From far away the graphics card pays for each piece, not for its triangles.
 * Each kind of piece is one more component in each square of 256 m, so a large piece that seldom fits is not worth it. */
static void JoinPanels(std::vector<Placement> &still)
{
	std::vector<bool> gone(still.size()); // Part of a large piece.
	const auto same = [](V3 a, V3 b) { return Len(a - b) < 1e-3; };
	for (const PanelKind &kind : PanelKinds()) {
		std::vector<size_t> all;
		for (size_t i = 0; i < still.size(); i++) if (!gone[i] && still[i].piece == kind.one) all.push_back(i);
		std::stable_sort(all.begin(), all.end(), [&](size_t a, size_t b) { return still[a].frame.o.z < still[b].frame.o.z - 1e-3; });
		for (const size_t first : all) {
			if (gone[first] || still[first].piece != kind.one) continue;
			const Placement p = still[first];
			std::vector<size_t> found;
			for (int n = 0; n < kind.na * kind.nb; n++) {
				const V3 to = kind.a * (n / kind.nb) + kind.b * (n % kind.nb), at = p.frame.At({to.x * p.stretch.x, to.y * p.stretch.y, to.z * p.stretch.z});
				const auto next = std::find_if(all.begin(), all.end(), [&](size_t i) { const Placement &q = still[i]; return !gone[i] && q.piece == kind.one && same(q.frame.o, at) && same(q.frame.x, p.frame.x) && same(q.stretch, p.stretch) && same(q.tint, p.tint); });
				if (next == all.end()) break;
				found.push_back(*next);
			}
			if (found.size() < static_cast<size_t>(kind.na * kind.nb)) continue; // Not all of them are there.
			for (const size_t i : found) gone[i] = true;
			gone[first] = false;
			still[first].piece = kind.piece;
		}
	}
	size_t left = 0;
	for (size_t i = 0; i < still.size(); i++) if (!gone[i]) still[left++] = still[i];
	still.resize(left);
}

TownLook BuildTown(const TownArt &art)
{
	TownLook out = MakeTown(art);
	if (art.dressed) DressWindows(art, out.still);
	DressChimneys(art, out.still);
	if (art.panels) JoinPanels(out.still);
	return out;
}

TownLook BuildPlant(const PlantArt &a)
{
	if (a.local && (a.clime == Clime::Cold || a.clime == Clime::Hot)) return BuildLocalPlant(a);
	TownArt art;
	art.kind = Town::Park; // No town building: it chooses its own colours.
	art.seed = a.seed; art.frame = a.frame; art.ground = a.ground; art.clime = a.clime; art.dry = a.dry; art.panels = art.periods = true;
	art.base = 1.2;
	for (double x : {-a.depth / 2, a.depth / 2}) for (double y : {-a.width / 2, 0.0, a.width / 2}) if (a.ground) art.base = std::clamp(-a.ground(x, y), art.base, 6.0);
	TownLook out = Builder(art).Plant(a);
	JoinPanels(out.still);
	return out;
}

double FlockSpot(const TownArt &square, V3 &middle)
{
	TownArt art = square;
	art.trade = 1;
	const Frame &f = art.frame;
	struct Thing { double x, y, wide; };
	std::vector<Thing> things;
	for (const Placement &p : MakeTown(art).still) {
		if (p.piece == piece::PAVING) continue;
		const V3 d = p.frame.o - f.o;
		const bool big = p.piece == piece::BANDSTAND || p.piece == piece::FOUNTAIN;
		things.push_back({Dot(d, f.x), Dot(d, f.y), big ? 3.6 : p.piece == piece::STALL || p.piece == piece::KIOSK ? 1.9 : p.piece == piece::STREET_LAMP ? .3 : 1.2});
	}
	double best = 0, x = 0, y = 0;
	for (double u = -art.depth / 2 + 1; u < art.depth / 2 - 1; u += .5) for (double v = -art.width / 2 + 1; v < art.width / 2 - 1; v += .5) {
		double room = std::min({2.8, art.depth / 2 + std::min(u, -2 - u), art.width / 2 - std::abs(v)}); // Not close to the street, or every car would chase them up.
		for (const Thing &t : things) room = std::min(room, std::hypot(t.x - u, t.y - v) - t.wide);
		if (room > best + 1e-6) { best = room; x = u; y = v; }
	}
	middle = f.At({x, y, (art.ground ? art.ground(x, y) : 0) + .03});
	return best < .8 ? 0 : best;
}

TownLook BuildHead(const HeadArt &a)
{
	TownArt art;
	art.seed = a.seed * 16 + 5;
	art.frame = a.frame;
	art.ground = a.ground;
	art.base = a.base;
	art.year = a.year;
	return Builder(art).Head(a);
}

std::vector<Placement> SampleHead(int which)
{
	/* 20 to 23: the first three in a row, in the north, the desert, the rainforest and the toy world. 24 to 27: the three largest, and 28 to 31 those with a landing. */
	const int world = which >= 20 ? (which - 20) % 4 : -1, part = (which - 20) / 4;
	if (world >= 0) which = 11;
	std::vector<Placement> out;
	const V3 all[][2] = {{Rgb(0x2F6B5E), Rgb(0xE3B04B)}, {Rgb(0xB23A32), Rgb(0x2E4A6B)}, {Rgb(0x2F5F9A), Rgb(0xE07B39)}, {Rgb(0x6A3F75), Rgb(0xE3B04B)}, {Rgb(0xC97A1E), Rgb(0x2F6B5E)}};
	for (int i = 0; i < 5; i++) {
		if (which < 10 && i != which % 5) continue;
		if (which == 10 && i != 4) continue;
		if (world >= 0 && (part == 0 ? i > 2 : i < 2)) continue;
		HeadArt a;
		if (world >= 0) { a.clime = std::array{Clime::Cold, Clime::Hot, Clime::Hot, Clime::Toy}[world]; a.dry = world == 1; }
		a.size = i; a.seed = i + 1; a.landing = (which >= 5 && which < 10) || (world >= 0 && part == 2); a.year = which == 10 ? 1930 : 1975;
		a.colours[0] = all[i][0]; a.colours[1] = all[i][1];
		if (which == 11) a.frame.o.y = (i - 2) * 32.0;
		const TownLook look = BuildHead(a);
		out.insert(out.end(), look.still.begin(), look.still.end());
		for (const Mover &m : look.moving) { Placement p = m.part; p.frame = MovedAt(m, 3); out.push_back(p); }
	}
	return out;
}

V3 StationAccent(uint64_t station, Clime clime)
{
	Random r(station ^ 0xACCE);
	constexpr uint32_t ALL[] = {0x2F6B5E, 0x7C2F35, 0x2E4A6B, 0x3E6E3E, 0x8A5A2E, 0x5A4A7A, 0x2F7F8A, 0xA8483A}, TOY[] = {0xE0568A, 0x3FA9A0, 0xE8A020, 0x7A5AC0, 0x5CA83E, 0xE0702E};
	return Rgb(clime == Clime::Toy ? TOY[r.Below(6)] : ALL[r.Below(8)]);
}

bool KeepsOldStation(uint64_t station) { return Random(station ^ 0x0D1D).Chance(.5); }

/** The building of a station that was modernised. */
TownLook RenewedStation(StationArt a)
{
	const int renewed = a.renewed;
	a.renewed = 0;
	if (!KeepsOldStation(a.seed)) { a.year = renewed; return BuildStation(a); }
	TownLook old = BuildStation(a);
	/* The new part comes where the old building is lower. */
	const auto local = [&](V3 p) { p = p - a.frame.o; return V3{Dot(p, a.frame.x), Dot(p, a.frame.y), Dot(p, a.frame.z)}; };
	double top[2] = {};
	for (const Placement &p : old.still) { const V3 q = local(p.frame.o); if (std::abs(q.y) > 5 && q.x < 3) top[q.y > 0] = std::max(top[q.y > 0], q.z); }
	const double k = a.look == StationLook::Halt ? (a.seed % 2 ? 1 : -1) : top[1] > top[0] ? -1 : 1, from = a.look == StationLook::Halt ? 4.3 : 3.5, wide = a.look == StationLook::Halt ? 6.4 : 8;
	const auto gone = [&](V3 p) { return local(p).y * k > from - .2; };
	std::erase_if(old.still, [&](const Placement &p) { return gone(p.frame.o); });
	std::erase_if(old.moving, [&](const Mover &m) { return gone(m.part.frame.o); });
	std::erase_if(old.marks, [&](const Mark &m) { return gone(m.at); });
	TownArt art;
	art.seed = a.seed * 4 + 3; art.frame = a.frame; art.ground = a.ground; art.year = renewed; art.clime = a.clime; art.dry = a.dry; art.periods = true;
	double low = 0;
	for (int i = -4; i <= 4; i++) for (int j = -6; j <= 6; j++) low = std::min(low, a.ground ? a.ground(i, j * 1.95) : 0.0);
	art.base = -low + .3;
	a.renewed = renewed;
	TownLook part = Builder(art).NewPart(a, k, from, wide);
	old.still.insert(old.still.end(), part.still.begin(), part.still.end());
	old.moving.insert(old.moving.end(), part.moving.begin(), part.moving.end());
	old.marks.insert(old.marks.end(), part.marks.begin(), part.marks.end());
	return old;
}

TownLook BuildStation(const StationArt &a)
{
	if (a.renewed > 0 && a.varied && a.clime != Clime::Toy && ModernOf(a.renewed) > 0) return RenewedStation(a);
	const bool wave = a.year >= WAVE_YEAR && a.look != StationLook::Halt && Random(a.seed ^ 0x3A7E).Chance(.5); // In our time half of them are the same everywhere.
	if (a.local && !wave && (a.clime == Clime::Cold || a.clime == Clime::Hot) && a.look < StationLook::Glass) return BuildLocalStation(a);
	/* Half of the villages of the mild climate get a building from the kit of halls, and all those of the other climates. */
	const bool house = !a.varied || a.clime == Clime::Toy || (a.clime == Clime::Mild && ModernOf(a.year) == 0 && Random(a.seed ^ 0x57A7).Chance(.5));
	if ((a.look == StationLook::Village && house) || a.look >= StationLook::End) {
		Site site;
		site.body = Body::Station;
		site.seed = a.seed;
		site.frame = a.frame;
		site.floor = a.floor;
		site.front = 0;
		site.ground = a.ground;
		if (a.varied) { site.varied = true; site.town = a.seed + 3; site.toy = a.clime == Clime::Toy; }
		TownLook out;
		out.still = BuildHouse(site);
		for (const Placement &p : out.still) if (p.piece == piece::WALL_LAMP) out.marks.push_back({Mark::Kind::Lamp, p.frame.At({.3, 0, 0}), 6});
		return out;
	}
	TownArt art;
	art.seed = a.seed * 4 + 1;
	art.frame = a.frame;
	art.ground = a.ground;
	/* How far the walls go down below the floor. */
	double low = 0;
	for (int i = -4; i <= 4; i++) for (int k = -6; k <= 6; k++) low = std::min(low, a.ground ? a.ground(i, k * 1.95) : 0.0);
	art.base = -low + .3;
	if (ModernOf(a.year) > 0) { art.year = a.year; art.clime = a.clime; art.dry = a.dry; art.periods = true; } // For its trees.
	TownLook out = Builder(art).Station(a);
	if (ModernOf(a.year) > 0) JoinPanels(out.still);
	return out;
}

std::vector<Placement> SampleTown(int which)
{
	struct Lot { Town kind; double y, width, depth; int floors; bool left, right; };
	static const std::vector<Lot> all[] = {
		{{Town::TownFlats, -14, 14, 12, 4, false, true}, {Town::TownFlats, 0, 14, 12, 5, true, true}, {Town::TownFlats, 14, 14, 12, 4, true, false}},
		{{Town::Offices, -11, 18, 14, 6, false, false}, {Town::Offices, 11, 18, 14, 5, false, false}},
		{{Town::TownHall, 0, 20, 16, 3, false, false}},
		{{Town::Hospital, 0, 32, 16, 3, false, false}},
		{{Town::MarketHall, 0, 24, 16, 1, false, false}},
		{{Town::PostOffice, -13, 14, 12, 2, false, false}, {Town::FireStation, 9, 18, 12, 2, false, false}},
		{{Town::DepartmentStore, 0, 24, 20, 4, false, false}},
		{{Town::ModernFlats, -12, 18, 12, 6, false, false}, {Town::ModernFlats, 10, 18, 12, 8, false, false}},
		{{Town::TerracedFlats, 0, 22, 16, 7, false, false}},
		{{Town::GlassTower, 0, 22, 22, 13, false, false}},
		{{Town::Supermarket, 0, 30, 22, 1, false, false}},
		{{Town::Villa, -14, 12, 11, 2, false, false}, {Town::GardenHouse, 2, 13, 9, 2, false, false}, {Town::Workshop, 16, 10, 9, 1, false, false}},
		{{Town::Stadium, 0, 70, 90, 1, false, false}},
		{{Town::Square, 0, 26, 24, 1, false, false}},
		{{Town::Park, 0, 38, 32, 1, false, false}},
		{{Town::Museum, -22, 34, 22, 2, false, false}, {Town::Theatre, 16, 24, 30, 2, false, false}},
		{{Town::Warehouse, -9, 16, 12, 2, false, false}, {Town::Warehouse, 9, 16, 12, 4, false, false}},
	};
	std::vector<Placement> out;
	for (const Lot &l : all[std::clamp(which, 0, TOWN_SAMPLES - 1)]) {
		TownArt art;
		art.kind = l.kind;
		art.seed = 40 + which * 100 + static_cast<int>(l.y);
		art.frame.o = {-l.depth / 2, l.y, 0};
		art.front = 3; art.dressed = true; art.width = l.width; art.depth = l.depth; art.floors = l.floors; art.left = l.left; art.right = l.right;
		const TownLook look = BuildTown(art);
		out.insert(out.end(), look.still.begin(), look.still.end());
		for (const Mover &m : look.moving) { Placement p = m.part; p.frame = MovedAt(m, 3.1); out.push_back(p); }
	}
	return out;
}

} // namespace rv::art
