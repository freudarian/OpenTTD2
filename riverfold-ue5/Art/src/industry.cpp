// Riverfold: rules that put industries together from pieces.
#include "rvart/adobe.h"
#include "rvart/build.h"
#include "rvart/life.h"
#include "rvart/road.h"
#include "rvart/yard.h"
#include <algorithm>
#include <array>
#include <queue>

namespace rv::art {

/** Whether a place lies on a part, with `room` metres around it. */
static bool Covers(const WorksPart &p, V3 at, double room)
{
	Frame f; f.o = p.at; f = f.Turned(p.turn);
	const V3 d = at - p.at;
	return std::abs(Dot(d, f.x)) < p.width / 2 + room && std::abs(Dot(d, f.y)) < p.depth / 2 + room;
}

namespace {

enum class Walls : uint8_t { Brick, Wood, Log };

struct Colours { V3 wall, second, steel; Cover cover; Walls hall, shed; };

bool IsToy(Style style) { return style >= Style::Buttons; }

/* Coats of farm animals. They choose the animal of a pack too, so that it has the same colour from close by: see PoseStock. */
constexpr uint32_t COWS[] = {0x2E2926, 0x9A5B36, 0x6B4632, 0xB98458}, WOOL[] = {0xF3EAD8, 0xE6D8BE, 0x6B5546}, SKIN[] = {0xF0B8A8, 0xE8A898, 0x8A6A5C}, FEATHERS[] = {0xF5ECDC, 0xB0683A, 0x6E4632};

/** Bright colours of the toy world. */
V3 Bright(int i)
{
	constexpr uint32_t ALL[] = {0xE9566A, 0xF5B93A, 0x4FB3A6, 0x5A8FE0, 0xA66FD0, 0xF08A3C, 0x7CC45A, 0xF29AC0};
	return Rgb(ALL[static_cast<unsigned>(i) % 8]);
}

Colours ColoursOf(Style style, Random &r)
{
	auto pick = [&](std::initializer_list<uint32_t> all) { return Rgb(all.begin()[r.Below(static_cast<int>(all.size()))]); };
	if (IsToy(style)) {
		const int a = r.Below(8), b = 1 + r.Below(3), d = r.Below(2);
		return {Mix(Bright(a), {1, .95, .85}, .30), Mix(Bright(a + b), {1, .95, .85}, .30), Bright(a + b * 2 + 1), d == 0 ? Cover::Pantile : Cover::Slate, Walls::Wood, Walls::Wood};
	}
	switch (style) {
		case Style::Mine: { const V3 a = pick({0xC4694A, 0xBE7150, 0xCB7A55}), b = pick({0x8C6A4A, 0x7E8A78, 0x9A7352}), c = pick({0x3F7466, 0xA8483A, 0x46708A}); return {a, b, c, Cover::Slate, Walls::Brick, Walls::Wood}; }
		case Style::Power: { const V3 a = pick({0xB55A44, 0xA9604C, 0xC0694F}), b = pick({0x8C6A4A, 0x7E8A78}), c = pick({0x3F6E7A, 0x55685C, 0x4F5F78}); return {a, b, c, Cover::Slate, Walls::Brick, Walls::Brick}; }
		case Style::Farm: { const V3 a = pick({0xB4452F, 0xA83E2E, 0x8F5A38, 0x5D7A5A}), b = pick({0x9A7352, 0xB4452F, 0xCDB894}), c = pick({0xD8D2C2, 0x9FB2B4}); return {a, b, c, Cover::Pantile, Walls::Wood, Walls::Wood}; }
		case Style::Ore: { const V3 a = pick({0xA9583F, 0xB5654A, 0x9E5A48}), b = pick({0x7E5A44, 0x8A6A50, 0x6F7A70}), c = pick({0xA8483A, 0x8C4A3A, 0x55685C}); return {a, b, c, Cover::Slate, Walls::Brick, Walls::Wood}; }
		case Style::Quarry: { const V3 a = pick({0xD9C7A2, 0xCDB894}), b = pick({0xC9B08A, 0x9FB2A4, 0xB98458}), c = pick({0xD9A33A, 0x3F7466}); return {a, b, c, Cover::Pantile, Walls::Wood, Walls::Wood}; }
		case Style::Forest: { const V3 a = pick({0x7A5236, 0x6B4632}), b = pick({0x8F5A38, 0x7A5236, 0x5D7A5A}), c = pick({0x3F6F4A, 0xA8483A}); return {a, b, c, Cover::Slate, Walls::Wood, Walls::Wood}; }
		case Style::Sawmill: { const V3 a = pick({0xB9773F, 0xA8483A, 0x6E8A6A}), b = pick({0xC08D58, 0x9A7352}), c = pick({0x3F7466, 0x46708A}); return {a, b, c, Cover::Pantile, Walls::Wood, Walls::Wood}; }
		case Style::Oil: { const V3 a = pick({0xD8D2C2, 0xC9B08A}), b = pick({0xE6DEC8, 0xB9C9BC}), c = pick({0x3F7A5A, 0x2F6F78, 0xC2622E}); return {a, b, c, Cover::Slate, Walls::Wood, Walls::Wood}; }
		case Style::Steel: { const V3 a = pick({0x9E5A48, 0x8E5A4C, 0xA9583F}), b = pick({0x7E5A44, 0x6F7A70}), c = pick({0x7F93A3, 0xA8624C, 0x7E9284}); return {a, b, c, Cover::Slate, Walls::Brick, Walls::Brick}; }
		case Style::Factory: { const V3 a = pick({0xC4694A, 0xBE7150, 0xD08A5C}), b = pick({0xE3CFA6, 0xA9BDB4}), c = pick({0x3F7466, 0x46708A, 0xA8483A}); return {a, b, c, Cover::Slate, Walls::Brick, Walls::Brick}; }
		case Style::Food: { const V3 a = pick({0xF0DDB4, 0xEBD2B0, 0xE6D8BE}), b = pick({0xEFE6D2, 0xA9CDBE, 0xF0C9A8}), c = pick({0x4F9A88, 0xC75A41, 0x3F7A9A}); return {a, b, c, Cover::Pantile, Walls::Brick, Walls::Wood}; }
		case Style::Port: { const V3 a = pick({0xB86A50, 0xC4785A, 0xA9604C}), b = pick({0xE3CFA6, 0xC9B08A}), c = pick({0x3F7A9A, 0xD9A33A, 0xC2622E}); return {a, b, c, Cover::Slate, Walls::Brick, Walls::Wood}; }
		case Style::Site: { const V3 a = pick({0xC9B08A, 0xB98458}), b = pick({0xD9A33A, 0x9FB2A4, 0xB98458}), c = pick({0xE8B23A, 0xD9702E}); return {a, b, c, Cover::Pantile, Walls::Wood, Walls::Wood}; }
		case Style::Bank: { const V3 a = pick({0xEADFC8, 0xE3D3B4, 0xDCD6C8}), b = a, c = pick({0x3F6E5A, 0x46607A}); return {a, b, c, Cover::Slate, Walls::Brick, Walls::Brick}; }
		case Style::Paper: { const V3 a = pick({0xE6D3B0, 0xD9C7B0, 0xCFD0BE}), b = pick({0xEADBC0, 0xA9BDB4}), c = pick({0x3F7A8A, 0x4F8A6A}); return {a, b, c, Cover::Slate, Walls::Brick, Walls::Wood}; }
		case Style::Gems: { const V3 a = pick({0xD9A868, 0xCF9A5C}), b = pick({0xC98A52, 0xE0C08A}), c = pick({0x3F7A8A, 0x7A5AA0}); return {a, b, c, Cover::Pantile, Walls::Wood, Walls::Wood}; }
		case Style::Fruit: { const V3 a = pick({0xF1EADA, 0xF0DDB4}), b = pick({0xF1EADA, 0xE8C98A, 0xA9CDBE}), c = pick({0xE0862E, 0x3F8A6A}); return {a, b, c, Cover::Pantile, Walls::Wood, Walls::Wood}; }
		case Style::Rubber: { const V3 a = pick({0x7FA07A, 0x8FB09A}), b = pick({0x7FA07A, 0xC9B08A}), c = pick({0x8C979F, 0x3F7A5A}); return {a, b, c, Cover::Pantile, Walls::Wood, Walls::Wood}; }
		case Style::Spring: { const V3 a = pick({0xDCE6E4, 0xA9C6CF}), b = pick({0xEAF0EC, 0xA9CDD8}), c = pick({0x4F86A6, 0x3F7A8A}); return {a, b, c, Cover::Slate, Walls::Wood, Walls::Wood}; }
		case Style::Fishing: { const V3 a = pick({0xA8342E, 0x46708A, 0xD9A33A, 0x4F8A78}), b = a, c = pick({0x3F6E7A, 0xA8483A}); return {a, b, c, Cover::Slate, Walls::Wood, Walls::Wood}; }
		default: { const V3 a = pick({0xE0B482, 0xD8A878, 0xE6C296}), b = pick({0xEADBC0, 0xC9B08A, 0xA9BDB4}), c = pick({0x3F7466, 0x46708A}); return {a, b, c, Cover::Pantile, Walls::Brick, Walls::Wood}; }
	}
}

/** More colours than those of the style, and the walls that belong to the climate. */
void Repaint(Colours &c, const WorksArt &works, Random &r)
{
	const Style style = works.style;
	auto pick = [&](std::initializer_list<uint32_t> all) { return Rgb(all.begin()[r.Below(static_cast<int>(all.size()))]); };
	const V3 iron = pick({0x3F7466, 0xA8483A, 0x46708A, 0xD9A33A, 0x55685C, 0x7A4A3A, 0x3F6F4A, 0x8C979F, 0xC2622E, 0x5A5F78});
	if (IsToy(style)) return;
	if (style != Style::Port && style != Style::Site) c.steel = iron;
	if (style == Style::Bank) {
		/* Stone of the land: pale, warm in the dry south, lime in the jungle and sugar in the toy world. */
		c.wall = works.clime == Clime::Toy ? pick({0xF6BBD0, 0xC4ECE4, 0xFBE3A0, 0xD9CAF6}) : works.clime == Clime::Hot ? (works.dry ? pick({0xE9C99A, 0xE2B98A, 0xF0DDB4}) : pick({0xF1EADA, 0xBFE0D4, 0xF3CFA8})) : pick({0xEADFC8, 0xE3D3B4, 0xDCD6C8, 0xE6C9B4, 0xCFD6CC});
		c.second = c.wall;
		return;
	}
	const bool dark = style == Style::Power || style == Style::Steel || style == Style::Ore || style == Style::Mine;
	if (c.hall == Walls::Brick) c.wall = dark ? pick({0xC4694A, 0xB5654A, 0xA9583F, 0x9E5A48, 0xD08A5C, 0xC9A27A, 0x8E6A5C, 0xBFA58C}) : pick({0xC4694A, 0xD8A06A, 0xC87B4E, 0xF0DDB4, 0xB0563E, 0xDDB07C, 0xA85A44, 0xC98A62, 0xC9CDBE, 0xB9684C});
	const V3 board = pick({0xB4452F, 0x8F5A38, 0x5D7A5A, 0xCDB894, 0x6E8FA6, 0xE8D7B0, 0xD9A441, 0x7E8A78, 0xF1EADA, 0xA9BF9A, 0x9A7352});
	if (c.shed != Walls::Brick) c.second = board;
	if (c.hall == Walls::Wood) c.wall = r.Chance(.5) ? board : pick({0xB4452F, 0xC9B08A, 0x8FB3C4, 0xE8D7B0, 0x7A5236, 0x7FA07A, 0xD9A868, 0xF1EADA});
	if (r.Chance(.4)) c.cover = c.cover == Cover::Slate ? Cover::Pantile : Cover::Slate;
	/* Bricks belong to the mild world, and to power stations and furnaces everywhere. */
	if (works.clime == Clime::Cold || (works.clime == Clime::Hot && !works.dry)) {
		const bool cold = works.clime == Clime::Cold;
		if (c.hall == Walls::Brick && !dark) { c.hall = Walls::Wood; c.wall = cold ? pick({0xA8342A, 0xB5482F, 0xC98F35, 0x5C7F93, 0x9A3B2E}) : pick({0xF1EADA, 0x8FC0B4, 0xE9B77A, 0x9CC48A, 0x7FB3C9}); }
		if (c.shed == Walls::Brick && !dark) { c.shed = Walls::Wood; c.second = cold ? pick({0xA8342A, 0xC98F35, 0xC08A55}) : pick({0xE8D7B0, 0x8FC0B4, 0xE0A08A}); }
		if (cold && !dark && c.hall == Walls::Wood && style == Style::Factory) return; // Painted boards, for logs don't reach four floors.
	}
	if (works.clime == Clime::Toy) {
		c.wall = pick({0xF29BB8, 0x8FD8CC, 0xF6D26A, 0xBFA6EA, 0xA9D67C, 0xF7B27A, 0x8CC6F0}); c.second = pick({0xFFF1DC, 0xF6BBD0, 0xC4ECE4, 0xFBE3A0, 0xD9CAF6});
		c.steel = pick({0xE0568A, 0x3FA9A0, 0xE8A020, 0x7A5AC0, 0xE0702E});
	}
	if (works.clime == Clime::Cold) {
		const V3 log = pick({0xC08A55, 0xA06B40, 0x8A5A3A, 0xD2A56E, 0xA83A2C, 0xB5482F});
		if (c.hall == Walls::Wood) { c.hall = Walls::Log; c.wall = log; }
		if (c.shed == Walls::Wood) { c.shed = Walls::Log; c.second = r.Chance(.6) ? log : pick({0xA83A2C, 0xD9A441, 0x5C7F93, 0xC08A55}); }
	} else if (works.clime == Clime::Hot && !works.dry) {
		const V3 light = pick({0xE8D7B0, 0x8FC0B4, 0xF1EADA, 0xE9B77A, 0x9CC48A, 0xE0A08A, 0x7FB3C9});
		if (c.hall == Walls::Wood) c.wall = light;
		if (c.shed == Walls::Wood) c.second = r.Chance(.5) ? light : pick({0xC9B08A, 0x8FC0B4, 0xB98458});
	}
}

/** Of the parts that were there from the start: buildings turn to it, and may not turn again when the industry grows. */
V3 MiddleOf(const WorksArt &works)
{
	V3 sum; double n = 0;
	for (const WorksPart &p : works.parts) if (!p.later) { sum = sum + p.at; n++; }
	return n > 0 ? sum * (1 / n) : works.parts.empty() ? sum : works.parts.front().at;
}

class Builder {
public:
	Builder(const WorksArt &works) : works(works), r(works.seed * 2 + 11), c(ColoursOf(works.style, this->r))
	{
		if (works.varied) {
			Repaint(this->c, works, this->r);
			this->tile = RoofTint(works.seed + 1, works.seed, false); this->slate = RoofTint(works.seed + 1, works.seed, true);
			constexpr V3 SLATES[] = {{1, 1, 1}, {1.35, 1.08, .84}, {1.05, 1.12, .82}, {.72, .74, .80}, {1.5, 1.0, .82}}; // Blue, grey, green, dark and purple brown.
			const V3 stone = SLATES[this->r.Below(5)];
			this->slate = {this->slate.x * stone.x, this->slate.y * stone.y, this->slate.z * stone.z};
			this->shingles = works.clime == Clime::Cold && this->r.Chance(.6);
			if (works.clime == Clime::Cold) this->c.cover = Cover::Slate;
			if (works.clime == Clime::Toy) { constexpr uint32_t SWEET[] = {0xE8568C, 0x46B8A8, 0xF08A3C, 0x8A62D0, 0xE04A4A, 0x4A9AE0}; const V3 want = Rgb(SWEET[this->r.Below(6)]), t = Rgb(0xCF6240), s = Rgb(0x5E7186); this->tile = {want.x / t.x, want.y / t.y, want.z / t.z}; this->slate = {want.x / s.x, want.y / s.y, want.z / s.z}; }
			this->clay = Rgb(MUD[this->r.Below(6)]); this->cloth = Rgb(CLOTHS[this->r.Below(5)]);
			this->rings = this->r.Below(5); this->clad = this->r.Chance(.45);
		}
		this->middle = MiddleOf(works);
	}

	const WorksArt &works;
	WorksLook out;
	Random r;
	Colours c;
	V3 middle;
	bool bear = false;
	/* Only when every industry is different. */
	static constexpr uint32_t MUD[] = {0xF6EBD4, 0xEAD2A6, 0xE2BC90, 0xF7F2E6, 0xE8C2A6, 0xDDB183}, CLOTHS[] = {0xC9583C, 0x2F7F8A, 0xE0A63A, 0x7A4A8A, 0x4E7F5A};
	V3 tile{1, 1, 1}, slate{1, 1, 1}, clay{1, 1, 1}, cloth{1, 1, 1};
	bool shingles = false, clad = false;
	int rings = 0;
	std::vector<std::pair<V3, double>> busy; ///< Small things around the parts, with their radius.
	/** How a part of a building is made. `main` is the side with the gate or -1 for the old rule, and `shut` has one bit for each side that another part covers. */
	struct Make { int main = -1, shut = 0; bool teeth = false, bare = false; };

	bool Varied() const { return this->works.varied; }
	bool Dry() const { return this->works.varied && this->works.clime == Clime::Hot && this->works.dry; }
	bool Jungle() const { return this->works.varied && this->works.clime == Clime::Hot && !this->works.dry; }
	int ponds = 0, tanks = 0, jars = 0;

	void Add(int piece, const Frame &f, V3 tint = {1, 1, 1}, V3 stretch = {1, 1, 1}, double scale = 1) { this->out.still.push_back({piece, f, scale, tint, stretch}); }
	void Lamp(const Frame &f, V3 at, double reach) { this->out.marks.push_back({Mark::Kind::Lamp, f.At(at), reach}); }

	static Frame FrameOf(const WorksPart &p) { Frame f; f.o = p.at; return f.Turned(p.turn); }
	/** Whether the middle of the industry lies on the side of y. */
	bool FacesY(const Frame &f) const { return Dot(this->middle - f.o, f.y) > 0; }
	/** A free place beside a hall, on the ground of the industry. `room` is the radius that it needs. */
	bool Free(V3 at, double room, const WorksPart *own = nullptr) const
	{
		for (const WorksPart &p : this->works.parts) {
			if (&p == own) continue;
			const Frame f = FrameOf(p);
			const V3 d = at - f.o;
			if (std::abs(Dot(d, f.x)) < p.width / 2 + room && std::abs(Dot(d, f.y)) < p.depth / 2 + room) return false;
			if (std::abs(d.z) > 1.2 && Len({d.x, d.y, 0}) < 25) return false;
		}
		return true;
	}

	/** Hall of bays. Its roofs run along x, and one or more of them lie beside each other. */
	void Hall(const WorksPart &p, Walls walls, V3 paint, Cover cover, bool monitor, bool tall) { this->Hall(p, walls, paint, cover, monitor, tall, {}); }
	void Hall(const WorksPart &p, Walls walls, V3 paint, Cover cover, bool monitor, bool tall, const Make &make)
	{
		const Frame f = FrameOf(p);
		const bool brick = walls == Walls::Brick, front = this->FacesY(f);
		const int naves = p.depth > 16.5 ? std::max(2, static_cast<int>(std::lround(p.depth / 12))) : 1;
		const double span = p.depth / naves, nominal = span > 10.5 ? SPAN_LARGE : SPAN_SMALL;
		/* The roof takes what is left above whole floors. */
		const double like = span / 2 * WORKS_PITCH;
		const bool teeth = make.teeth || (this->works.style == Style::Factory && p.kind == Part::Hall && !this->Varied());
		const int floors = teeth ? std::max(1, static_cast<int>(std::lround((p.height - 2.3) / STOREY))) : !brick && p.height < 3.9 + like * 1.7 ? 1 : std::max(1, static_cast<int>(std::lround((p.height - like) / STOREY))); // Barns are mostly roof.
		const double rise = teeth ? 2.3 : std::clamp(p.height - floors * STOREY, like * .72, like * (brick || IsToy(this->works.style) ? 1.35 : 1.7)), high = std::max(2.7, p.height - rise), storey = high / floors;
		const int offset = brick ? piece::BRICK_BLANK : piece::WOOD_BLANK, log = walls == Walls::Log ? piece::LOG_BLANK - piece::WOOD_BLANK : 0;
		const V3 lift{1, 1, storey / STOREY};

		for (int side = 0; side < 4; side++) {
			if (make.shut >> side & 1) continue;
			const bool along = side % 2 == 1;             // 1 looks along y, and 3 along -y.
			const double length = along ? p.width : p.depth, off = along ? p.depth / 2 : p.width / 2;
			const int bays = std::max(naves, static_cast<int>(std::lround(length / BAY_WIDE)));
			const double wide = length / bays;
			const Frame wall = f.Turned(side * Pi / 2).Moved({off, 0, 0});
			const bool main = make.main >= 0 ? side == make.main : along && (side == 1) == front;
			const int gate = main ? (bays > 4 ? 1 + this->r.Below(bays - 2) : this->r.Below(bays)) : !along && bays % 2 == 1 ? bays / 2 : -1;
			int door = main ? (gate + 2) % bays : -1;
			if (door == gate) door = -1;
			for (int i = 0; i < bays; i++) {
				const Frame bay = wall.Moved({0, (i + .5 - bays / 2.0) * wide, 0});
				this->Add(piece::WORKS_FOOT, bay, {1, 1, 1}, {1, wide / BAY_WIDE, 1});
				int floor = 0;
				while (floor < floors) {
					const bool two = brick && tall && floors - floor >= 2;
					int kind = brick ? piece::BRICK_WINDOW : piece::WOOD_WINDOW;
					if (two) kind = piece::BRICK_TALL;
					const bool blank = this->r.Chance(brick ? .10 : .42);
					if (blank && !two) kind = offset;
					if (floor == 0 && i == gate) {
						/* A gate of bricks needs two floors. */
						if (brick && floors >= 2) kind = piece::BRICK_GATE;
						else if (!brick) kind = piece::WOOD_GATE;
						else kind = piece::BRICK_DOOR;
					} else if (floor == 0 && i == door && !two) kind = brick ? piece::BRICK_DOOR : piece::WOOD_DOOR;
					this->Add(brick ? kind : kind + log, bay.Moved({0, 0, floor * storey}), paint, {1, wide / BAY_WIDE, lift.z});
					if (kind == piece::BRICK_GATE || kind == piece::WOOD_GATE || kind == piece::BRICK_DOOR) {
						const double z = kind == piece::BRICK_GATE ? 5.35 * lift.z : kind == piece::WOOD_GATE ? 3.05 * lift.z : 2.75 * lift.z, y = kind == piece::BRICK_DOOR ? -.45 : 0;
						this->Add(piece::WALL_LAMP, bay.Moved({brick ? .10 : .12, (y + (kind == piece::BRICK_DOOR ? .9 : 0)) * wide / BAY_WIDE, kind == piece::BRICK_DOOR ? 2.0 : z}), {1, 1, 1}, {1, 1, 1}, kind == piece::BRICK_DOOR ? 1 : 1.3);
						/* Worn stones before it. */
						if (kind != piece::BRICK_DOOR) this->Stones(p, bay);
						this->Lamp(bay, {.8, y, kind == piece::BRICK_DOOR ? 2.0 : z}, 9);
					}
					floor += kind == piece::BRICK_TALL || kind == piece::BRICK_GATE ? 2 : 1;
				}
				if (brick) this->Add(piece::CORNICE, bay.Moved({0, 0, high}), paint, {1, wide / BAY_WIDE, 1});
			}
			for (int floor = 0; floor < floors; floor++) {
				Frame corner = wall.Moved({0, length / 2, floor * storey});
				if (!(make.shut >> (side + 1) % 4 & 1)) this->Add(brick ? piece::BRICK_CORNER : piece::WOOD_CORNER + log, corner, paint, lift);
			}
		}
		for (int n = 0; n < naves; n++) {
			const Frame nave = f.Moved({0, (n + .5) * span - p.depth / 2, high}).Turned(Pi / 2); // Its y runs along the ridge.
			const int bays = std::max(1, static_cast<int>(std::lround(p.width / BAY_WIDE)));
			const double length = p.width + (brick ? -.30 : .50), wide = length / bays;
			if (teeth) { for (int i = 0; i < bays; i++) this->Add(piece::SAW_TOOTH, nave.Moved({0, (i + .5 - bays / 2.0) * p.width / bays, 0}), paint, {span / SPAN_LARGE, p.width / bays / 4, 1}); continue; }
			const int large = nominal == SPAN_LARGE ? 1 : 0;
			const V3 stretch{span / nominal, wide / BAY_WIDE, rise / (nominal / 2 * WORKS_PITCH)};
			const int roof = this->shingles && !brick ? piece::SHINGLE_SMALL + large : this->Jungle() && !brick ? piece::THATCH_SMALL + large : piece::WORKS_ROOF + large * 2 + static_cast<int>(cover);
			const V3 tint = cover == Cover::Slate ? this->slate : this->tile;
			for (int i = 0; i < bays; i++) this->Add(roof, nave.Moved({0, (i + .5 - bays / 2.0) * wide, 0}), tint, stretch);
			for (int side : {-1, 1}) if (!(make.shut >> (side > 0 ? 2 : 0) & 1)) this->Add((brick ? piece::BRICK_GABLE_SMALL : piece::WOOD_GABLE_SMALL + log) + large, nave.Turned(side > 0 ? Pi / 2 : -Pi / 2).Moved({p.width / 2, 0, 0}), paint, {1, span / nominal, stretch.z});
			if (monitor && bays >= 4) {
				const int count = bays - 2;
				for (int i = 0; i < count; i++) this->Add(piece::MONITOR, nave.Moved({0, (i + .5 - count / 2.0) * wide, rise + .1}), this->slate, {1, wide / BAY_WIDE, 1});
				for (int side : {0, 1}) this->Add(piece::MONITOR_END, nave.Turned(side * Pi).Moved({0, count * wide / 2, rise + .1}));
			}
		}
		if (make.bare) return;
		const Style style = this->works.style;
		if (p.kind == Part::Hall && !tall && (style == Style::Factory || style == Style::Food || style == Style::Paper || style == Style::Port || IsToy(style))) {
			/* Vents on the roof that turn in the wind of the machines. Their axis is x, so x goes up. */
			const int count = std::max(2, static_cast<int>(p.width / 11));
			for (int i = 0; i < count; i++) {
				Frame top = f.Moved({(i + .5 - count / 2.0) * p.width / count, p.depth / naves * (naves > 1 ? .5 : 0), high + (teeth ? 1.05 : rise + (monitor ? 1.9 : .05))});
				const V3 x = top.x;
				top.x = top.z; top.z = x * -1.0;
				this->out.moving.push_back({Mover::Way::Turn, {piece::ROOF_VENT, top, 1, {1, 1, 1}, {1, 1, 1}}, 1.6 + .3 * (i % 3), 0, i * 1.0, 0});
			}
		}
		if (this->works.style == Style::Mill && p.kind == Part::Hall) {
			/* Sacks go up on a rope, under a small house below the gable. */
			const int side = this->r.Chance(.5) ? 1 : -1;
			this->Hoist(f.Turned(side > 0 ? 0 : Pi).Moved({p.width / 2, span * .02, 0}), high);
		}
		this->Yardside(p, f, front);
	}

	/** Before a gate, in the middle of a bay that looks along x. */
	void Stones(const WorksPart &p, const Frame &bay)
	{
		for (int a = 0; a < 2; a++) for (int b = 0; b < 2; b++) if (this->Free(bay.At({1.2 + a * 2, b * 2 - 1.0, 0}), 1, &p)) {
			this->Add(piece::PAVING, bay.Moved({1.15 + a * 2, b * 2 - 1.0, .02}));
			if (!this->works.settled || !this->works.ground) continue;
			/* On a slope they are a place to load, with walls down to the land. */
			const auto foot = [&](V3 at, double yaw) {
				const Frame f = bay.Moved(at).Turned(yaw);
				double low = 0;
				for (double y : {-1.0, 1.0}) { const V3 q = f.At({.1, y, 0}); low = std::max(low, f.o.z - this->works.ground(q.x, q.y)); }
				if (low > .1 && low < 4) this->Add(piece::WORKS_FOOT, f.Moved({-.14, 0, -.03}), {1, 1, 1}, {1, 2.0 / BAY_WIDE, (low + .3) / 1.8}); // Only drawn up to 1,300 m: there is one below each gate of the world.
			};
			if (a == 1) foot({4.08, b * 2 - 1.0, 0}, 0);
			foot({1.15 + a * 2, (b * 2 - 1) * 1.95, 0}, (b * 2 - 1) * Pi / 2);
		}
	}

	/** A belt ends at it, so it needs the plain old shape. */
	bool HasBelt(const WorksPart &p) const { return std::any_of(this->works.parts.begin(), this->works.parts.end(), [&](const WorksPart &q) { return q.kind == Part::Belt && this->Nearest(q, Part::Hall) == &p; }); }

	/** Whether a part follows the year in which it was built. */
	bool Modern(const WorksPart &p) const
	{
		if (!this->Varied() || (ModernOf(p.year) == 0 && !(this->works.local && p.year > 0 && (this->works.clime == Clime::Cold || this->works.clime == Clime::Hot))) || this->works.clime == Clime::Toy || p.width < 6 || p.depth < 5 || p.height < 3.5) return false;
		switch (this->works.style) {
			case Style::Factory: case Style::Food: case Style::Paper: case Style::Port: return (p.kind == Part::Hall || p.kind == Part::Shed || p.kind == Part::Office) && !this->HasBelt(p);
			case Style::Steel: case Style::Power: case Style::Oil: return p.kind == Part::Office;
			default: return false;
		}
	}

	void Plant(const WorksPart &p)
	{
		const Frame f = FrameOf(p);
		const bool front = this->FacesY(f);
		PlantArt a;
		a.frame = f.Turned(front ? Pi / 2 : -Pi / 2);
		a.width = p.width; a.depth = p.depth; a.height = p.height;
		a.office = p.kind == Part::Office; a.late = ModernOf(p.year) == 2;
		a.works = this->works.seed; a.seed = this->works.seed * 64 + static_cast<uint64_t>(&p - this->works.parts.data());
		a.accent = this->c.steel; a.clime = this->works.clime; a.dry = this->works.dry; a.local = this->works.local; a.year = p.year;
		if (this->works.ground) a.ground = [this, g = a.frame](double x, double y) { const V3 q = g.At({x, y, 0}); return this->works.ground(q.x, q.y) - g.o.z; };
		const TownLook look = BuildPlant(a);
		this->out.still.insert(this->out.still.end(), look.still.begin(), look.still.end());
		this->out.moving.insert(this->out.moving.end(), look.moving.begin(), look.moving.end());
		this->out.marks.insert(this->out.marks.end(), look.marks.begin(), look.marks.end());
		for (const Placement &q : look.still) if (q.piece == piece::MODERN_BASE + 4) { this->Stones(p, q.frame); this->Lamp(q.frame, {.8, 0, 3.4}, 9); }
		this->Yardside(p, f, front);
	}

	/** Sacks go up along a wall, which looks along x. */
	void Hoist(const Frame &wall, double high)
	{
		this->Add(piece::HOIST, wall.Moved({.10, 0, high - 2.2}), this->c.second);
		const double top = high - 1.4;
		/* On the stones before a gate, when it has them here. Else on the land. */
		const V3 place = wall.At({2.7, .5, 0});
		const bool stones = std::any_of(this->out.still.begin(), this->out.still.end(), [&](const Placement &q) { return q.piece == piece::PAVING && std::hypot(q.frame.o.x - place.x, q.frame.o.y - place.y) < 1.5; });
		const bool settled = this->works.settled && this->works.ground;
		Frame heap = wall.Moved(settled && stones ? V3{2.7, .5, .03} : V3{3.6, 1.2, 0});
		if (settled && !stones) heap.o.z = this->works.ground(heap.o.x, heap.o.y);
		this->Add(piece::SACKS, heap);
		this->out.moving.push_back({Mover::Way::Lift, {piece::SACK, wall.Moved({2.55, 0, 1.0}), 1, {1, 1, 1}, {1, 1, 1}}, .55, top - 1.2, this->r.In(0, 9), 1});
	}

	/** A building in one of several shapes. */
	void Shaped(const WorksPart &p, Walls walls, V3 paint, Cover cover, bool monitor, bool tall)
	{
		if (!this->Varied()) { this->Hall(p, walls, paint, cover, monitor, tall); return; }
		if (this->Dry()) { this->Blocks(p); return; }
		const Frame f = FrameOf(p);
		const bool front = this->FacesY(f), brick = walls == Walls::Brick, main = p.kind == Part::Hall;
		const Style style = this->works.style;
		if (monitor && this->r.Chance(.4)) monitor = false;
		/* Belts, rollers and hoists need the plain shape. */
		bool belt = style == Style::Sawmill && main;
		belt = belt || this->HasBelt(p);
		const double pick = this->r.Unit();
		const bool can_teeth = this->works.clime != Clime::Toy && main && brick && !tall && !belt && p.height > 8 && (style == Style::Factory || style == Style::Paper || style == Style::Food || style == Style::Port);
		if (can_teeth && pick < (style == Style::Factory ? .45 : .22)) { Make make; make.teeth = true; this->Hall(p, walls, paint, cover, monitor, tall, make); return; }
		auto part = [&](double x, double y, double wide, double deep, double high, bool across, int shut, bool bare, bool roof) {
			WorksPart q = p;
			q.at = f.At({x, y, 0}); q.width = wide; q.depth = deep; q.height = high;
			Make make;
			make.main = front ? 1 : 3; make.shut = shut; make.bare = bare;
			if (across) { q.turn += Pi / 2; std::swap(q.width, q.depth); make.main = front ? 0 : 2; make.shut = (shut & 1 ? 8 : 0) | (shut & 4 ? 2 : 0); } // Its x is our y: our side 0 is its side 3.
			this->Hall(q, walls, paint, cover, roof && !across, tall, make);
		};
		const bool long_ = p.width > p.depth * 1.15 && p.width >= 15, high = p.height >= (brick ? 9 : 7.5);
		const double back = front ? -1 : 1; // The way to the back, along y.
		if (!belt && long_ && pick < .28) { part(0, 0, p.width, p.depth, p.height, true, 0, false, false); return; }
		if (!belt && high && p.width >= 17 && pick < .60) {
			/* A high part and a lower wing beside it. */
			const double cut = p.width * this->r.In(.56, .68), low = std::max(brick ? 6.2 : 5.0, p.height * this->r.In(.58, .74)), deep = p.depth * this->r.In(.72, .9), k = this->r.Chance(.5) ? 1 : -1;
			part(k * (cut - p.width) / 2, 0, cut, p.depth, p.height, this->r.Chance(.4) && p.depth < 17 && cut < 27, 0, false, monitor);
			part(k * cut / 2, back * (p.depth - deep) / 2, p.width - cut, deep, low, false, k > 0 ? 4 : 1, true, false);
			this->Yardside(p, f, front);
			return;
		}
		if (!belt && high && p.width >= 25 && pick < .84) {
			/* A gable in the middle between two wings. */
			const double cut = std::min(p.width * this->r.In(.34, .44), 15.0), wing = (p.width - cut) / 2, low = std::max(brick ? 6.2 : 5.0, p.height * this->r.In(.66, .8)), deep = p.depth * this->r.In(.76, .9);
			part(0, 0, cut, p.depth, p.height, true, 0, false, false);
			for (double k : {-1.0, 1.0}) part(k * (cut + wing) / 2, back * (p.depth - deep) / 2, wing, deep, low, false, k > 0 ? 4 : 1, true, monitor);
			this->Yardside(p, f, front);
			return;
		}
		this->Hall(p, walls, paint, cover, monitor, tall);
	}

	/** The dry south: thick pale walls, with a flat roof and a terrace, or a row of round roofs. */
	void Blocks(const WorksPart &p)
	{
		const Frame f = FrameOf(p);
		const bool front = this->FacesY(f), vaults = this->r.Chance(p.kind == Part::Office ? .25 : .55);
		const V3 wall = p.kind == Part::Hall || p.kind == Part::Office ? this->clay : Mix(this->clay, Rgb(0xE2BC90), .35);
		const double pick = this->r.Unit();
		/* Sometimes a part of it is higher. */
		const bool step = p.width >= 14 && p.height >= 7 && pick < .6;
		const double cut = step ? p.width * this->r.In(.5, .66) : p.width, k = this->r.Chance(.5) ? 1 : -1;
		auto block = [&](double x, double wide, double deep, double y, double high, int shut, bool round) {
			const int count = std::max(1, static_cast<int>(std::lround(wide / 4.4)));
			const double rise = round ? std::min(1.9, 1.55 * wide / count / 4) : .55, walls = high - rise;
			const int floors = std::max(1, static_cast<int>(std::lround(walls / 3.9)));
			const double storey = walls / floors, tall = storey / ADOBE_FLOOR;
			for (int side = 0; side < 4; side++) {
				if (shut >> side & 1) continue;
				const bool along = side % 2 == 1, main = along && (side == 1) == front;
				const double whole = along ? wide : deep, length = whole - 2 * ADOBE_ROUND, off = (along ? deep : wide) / 2;
				const int bays = std::max(1, static_cast<int>(std::lround(length / ADOBE_BAY)));
				const double w = length / bays, s = w / ADOBE_BAY;
				const Frame face = f.Moved({x, y, 0}).Turned(side * Pi / 2).Moved({off, 0, 0});
				const int gate = main ? this->r.Below(bays) : -1, door = main && bays > 2 ? (gate + 2) % bays : -1;
				auto run = [&](int piece, int from, int n, double z, double up) { this->Add(piece, face.Moved({0, (from + n / 2.0) * w - length / 2, z}), wall, {1, s * n, up}); };
				run(piece::ADOBE_FOOT, 0, bays, 0, 1);
				for (int floor = 0; floor < floors; floor++) {
					int blank = 0;
					for (int i = 0; i <= bays; i++) {
						int what = piece::ADOBE_BLANK;
						if (i < bays) {
							if (floor == 0 && i == gate) what = piece::ADOBE_GATE; else if (floor == 0 && i == door) what = piece::ADOBE_DOOR;
							else if (this->r.Chance(main ? .55 : .32)) what = floor > 0 && p.kind == Part::Office && this->r.Chance(.5) ? piece::ADOBE_SCREEN : piece::ADOBE_WINDOW;
							if (what == piece::ADOBE_BLANK) { blank++; continue; }
						}
						if (blank > 0) run(piece::ADOBE_BLANK, i - blank, blank, floor * storey, tall);
						blank = 0;
						if (i == bays) break;
						run(what, i, 1, floor * storey, tall);
						if (what != piece::ADOBE_GATE && what != piece::ADOBE_DOOR) continue;
						const Frame at = face.Moved({0, (i + .5) * w - length / 2, 0});
						this->Lamp(at, {.8, 0, 2.9 * tall}, 9);
						this->Add(piece::WALL_LAMP, at.Moved({.02, w * .46, 2.2}));
						if (what == piece::ADOBE_DOOR) this->Add(piece::SHADE_CLOTH, at.Moved({0, 0, 2.75 * tall}), this->cloth);
					}
				}
				if (!(shut >> (side + 1) % 4 & 1)) { this->Add(piece::ADOBE_CORNER, face.Moved({0, whole / 2, -1.6}), wall, {1, 1, (walls + 1.6) / ADOBE_FLOOR}); if (!round) this->Add(piece::ADOBE_POST, face.Moved({0, whole / 2, walls}), wall); }
				if (!round) run(piece::ADOBE_TOP, 0, bays, walls, 1);
				else if (along) for (int i = 0; i < count; i++) this->Add(piece::VAULT_END, face.Moved({.01, (i + .5 - count / 2.0) * wide / count, walls}), wall, {1, wide / count / 4, rise / 1.55});
			}
			const Frame top = f.Moved({x, y, walls});
			if (round) { for (int i = 0; i < count; i++) this->Add(piece::VAULT, top.Moved({(i + .5 - count / 2.0) * wide / count, 0, 0}), Mix(wall, {1, 1, 1}, .25), {wide / count / 4, (deep - .1) / 4, rise / 1.55}); return; }
			this->Add(piece::ADOBE_ROOF, top.Moved({0, 0, .08}), wall, {(wide - .3) / 4, (deep - .3) / 4, 1});
			const double q = this->r.Unit();
			if (q < .3 && std::min(wide, deep) > 6) this->Add(piece::ADOBE_DOME, top.Moved({0, 0, .13}), this->r.Chance(.5) ? Rgb(0x4F9AA8) : Rgb(0xF4EBD6), {1, 1, 1}, std::min(wide, deep) > 11 ? 1.5 : 1.1);
			else if (q < .55) this->Add(piece::ROOF_TANK, top.Moved({wide * .25, 0, .13}));
			else if (q < .8) this->Add(piece::CLAY_JARS, top.Moved({wide * .3, deep * .25, .13}), {1, 1, 1}, {1, 1, 1}, 1.3);
			else if (wide > 6 && deep > 6) this->Add(piece::SHADE_SEAT, top.Moved({0, 0, .13}), this->cloth);
		};
		if (step) {
			const double deep = p.depth * this->r.In(.75, 1), low = p.height * this->r.In(.55, .72);
			block(k * (cut - p.width) / 2, cut, p.depth, 0, p.height, 0, vaults);
			block(k * cut / 2, p.width - cut, deep, (front ? -1 : 1) * (p.depth - deep) / 2, low, k > 0 ? 4 : 1, !vaults && this->r.Chance(.5));
		} else block(0, p.width, p.depth, 0, p.height, 0, vaults);
		const Style style = this->works.style;
		if (style == Style::Mill && p.kind == Part::Hall) this->Hoist(f.Turned((step ? -k : 1) > 0 ? 0 : Pi).Moved({p.width / 2, 0, 0}), p.height - 2);
		if (p.kind == Part::Hall && (style == Style::Factory || style == Style::Food || style == Style::Paper || style == Style::Port || IsToy(style))) {
			/* Vents that turn, as on other halls, on the higher part and beside its middle. */
			const int count = std::max(1, static_cast<int>(cut / 14));
			for (int i = 0; i < count; i++) {
				Frame top = f.Moved({(step ? k * (cut - p.width) / 2 : 0) + (i + .5 - count / 2.0) * cut / count, p.depth * .3, p.height - (vaults ? .05 : .47)});
				const V3 x = top.x;
				top.x = top.z; top.z = x * -1.0;
				this->out.moving.push_back({Mover::Way::Turn, {piece::ROOF_VENT, top, 1, {1, 1, 1}, {1, 1, 1}}, 1.6 + .3 * (i % 3), 0, i * 1.0, 0});
			}
		}
		this->Yardside(p, f, front);
	}

	/** Sheep or pigs. They are only outside when the farm works. */
	void Flock(const WorksPart &p, const Frame &f, bool pigs)
	{
		const int count = pigs ? 7 : 9;
		for (int i = 0; i < count; i++) {
			const double x = (-.34 + (i % 3) * .33) * p.width + this->r.Around(1.1), y = (i / 3 - 1) * p.depth * .24 + this->r.Around(.8), turn = this->r.In(0, 2 * Pi), size = this->r.In(.85, 1.1), phase = this->r.In(0, 50);
			const V3 coat = Rgb((pigs ? SKIN : WOOL)[this->r.Chance(.12) ? 2 : this->r.Below(2)]);
			const Frame at = f.Moved({x, y, 0}).Turned(turn);
			const int least = 1 + i * 10;
			this->out.moving.push_back({Mover::Way::Swing, {pigs ? piece::PIG : piece::SHEEP, at, size, coat, {1, 1, 1}}, 0, 0, phase, least});
		}
	}

	/** Goods and tools on a yard, in another order for each industry. */
	void Scatter(const WorksPart &p, const Frame &f)
	{
		const Style style = this->works.style;
		std::vector<std::pair<int, double>> all = {{piece::CRATES, 1.3}, {piece::BARREL, .7}, {piece::SACKS, 1.3}, {piece::CART, 2.0}, {piece::PLANKS, 1.8}, {piece::CRATES, 1.3}};
		if (style == Style::Factory || style == Style::Steel) { all.push_back({piece::STEEL_STACK, 2.2}); all.push_back({piece::STEEL_STACK, 2.2}); }
		if (style == Style::Mill || style == Style::Food) { all.push_back({piece::SACKS, 1.3}); all.push_back({piece::FRUIT_BOXES, 1.4}); }
		const Frame lamp = f.Moved({p.width * .42, p.depth * .40, .03});
		if (style == Style::Food) this->out.moving.push_back({Mover::Way::Swing, {piece::GIANT_CAN, f.Moved({-p.width * .02, p.depth * .18, .03}).Turned(this->FacesY(f) ? Pi / 2 : -Pi / 2), 1, this->c.steel, {1, 1, 1}}, .012, Pi, 0, 0});
		std::vector<std::pair<V3, double>> there{{{p.width * .42, p.depth * .40, 0}, .5}};
		if (style == Style::Food) there.push_back({{-p.width * .02, p.depth * .18, 0}, 2.4});
		this->Add(piece::STREET_LAMP, lamp);
		this->Lamp(f, {p.width * .42, p.depth * .40, 3.4}, 10);
		const int count = 5 + this->r.Below(4);
		for (int i = 0; i < count; i++) {
			const auto [piece, room] = all[this->r.Below(static_cast<int>(all.size()))];
			for (int k = 0; k < 6; k++) {
				const V3 at{this->r.Around(p.width / 2 - room), this->r.Around(p.depth / 2 - room), 0};
				if (std::any_of(there.begin(), there.end(), [&, room = room](const auto &q) { return Len(q.first - at) < q.second + room; })) continue;
				there.push_back({at, room});
				this->Add(piece, f.Moved({at.x, at.y, .06}).Turned(this->r.Below(4) * Pi / 2 + this->r.Around(.25)));
				break;
			}
		}
	}

	/* ---- Surroundings of industries that would be bare otherwise. Only when every industry is different. ---- */

	double steep = 1.5; ///< Most that the land may lie above or below the part.
	/** Places a small thing where it has room, on the land. `f` lies on the ground of part `p`, and with `own` it may touch that part. */
	bool Put(const WorksPart &p, int piece, Frame f, double room, V3 tint = {1, 1, 1}, double scale = 1, V3 stretch = {1, 1, 1}, bool own = false)
	{
		if (!this->Free(f.o, room, own ? &p : nullptr)) return false;
		if (std::any_of(this->busy.begin(), this->busy.end(), [&](const auto &q) { return Len(V3{q.first.x - f.o.x, q.first.y - f.o.y, 0}) < q.second + room; })) return false;
		const double up = f.o.z - p.at.z;
		if (this->works.ground) { const double g = this->works.ground(f.o.x, f.o.y); if (std::abs(g - p.at.z) > this->steep) return false; f.o.z = g + up; }
		this->busy.push_back({f.o, room});
		this->Add(piece, f, tint, stretch, scale);
		return true;
	}

	/** What stands around a site: a hedge, pickets or a wall of clay. It leaves room for paths. */
	void Border(const WorksPart &p, const Frame &f, V3 a, V3 b)
	{
		const bool toy = this->works.clime == Clime::Toy, wall = this->Dry();
		const double unit = wall ? 3.0 : 1.5, length = Len(b - a);
		const int count = std::max(1, static_cast<int>(std::lround(length / unit)));
		const V3 way = Norm(b - a);
		Frame along = f;
		along.y = f.Way(way); along.x = Cross(along.y, f.z);
		const std::vector<std::pair<V3, double>> before = this->busy; // Its own parts stand close together.
		std::vector<std::pair<V3, double>> after = before;
		for (int i = 0; i < count; i++) {
			along.o = f.At(a + way * ((i + .5) * length / count));
			this->busy = before;
			if (this->Put(p, wall ? piece::MUD_WALL : toy ? piece::PICKETS : piece::HEDGE, along, wall ? .5 : .35, wall ? this->clay : toy ? this->c.second : V3{1, 1, 1}, 1, {1, length / count / unit, wall ? .75 : 1})) after.push_back(this->busy.back());
		}
		this->busy = after;
	}

	void Flag(const WorksPart &p, const Frame &f)
	{
		constexpr uint32_t ALL[] = {0xD9483B, 0x2F6FA8, 0x3E8E6A, 0xE0A030};
		const V3 tint = Rgb(ALL[this->r.Below(4)]);
		const double yaw = this->r.In(-.6, .6), phase = this->r.In(0, 9);
		if (!this->Put(p, piece::FLAG_POLE, f, .3)) return;
		const Frame top = this->out.still.back().frame;
		this->out.moving.push_back({Mover::Way::Swing, {piece::FLAG, top.Moved({0, 0, 5.85}).Turned(yaw), 1, tint, {1, 1, 1}}, .22, .25, phase, 0});
	}

	/** A square before a bank, a garden beside it, and money at its back door. */
	void BankSquare(const WorksPart &p)
	{
		const Frame f = FrameOf(p);
		const bool toy = this->works.clime == Clime::Toy;
		const double w = p.width / 2 + 2.6, front = -p.depth / 2, back = p.depth / 2 + 2.6;
		/* The strong boxes stand beside a side door. */
		for (const Placement &q : this->out.still) if (q.piece == piece::PAVING && Dot(q.frame.o - f.o, f.y) > front) {
			const Frame door = q.frame;
			this->busy.push_back({door.o, 1.5});
			this->Add(piece::HAND_TRUCK, door.Moved({.35, .55, .05}).Turned(.4)); this->Add(piece::STRONG_BOX, door.Moved({-.4, -.45, .05}).Turned(.2)); this->Add(piece::STRONG_BOX, door.Moved({-.35, -.42, .52}).Turned(-.15));
			break;
		}
		for (double k : {-1.0, 1.0}) this->Border(p, f, {k * w, front + .4, 0}, {k * w, back, 0});
		this->Border(p, f, {-w, back, 0}, {w, back, 0});
		/* Stones up to the steps. */
		const int across = std::max(3, static_cast<int>(w));
		for (int i = 0; i < across; i++) for (int n = 0; n < 2; n++) {
			Frame at = f.Moved({(i - (across - 1) / 2.0) * 2.0, front - 1.0 - 2.0 * n, .02});
			if (this->works.ground) { const double g = this->works.ground(at.o.x, at.o.y); if (std::abs(g - p.at.z) > 1.5) continue; at.o.z = g + .02; }
			this->Add(piece::PAVING, at);
		}
		const double line = front - 2.4;
		this->busy.push_back({f.At({0, line, 0}), 2.6}); // The way in stays free.
		const int pick = this->r.Below(4);
		for (double k : {-1.0, 1.0}) {
			const Frame corner = f.Moved({k * (w - 2.4), line + .4, .06});
			if (pick == 0) this->Put(p, piece::ROUND_BENCH, corner, 1.3);
			else if (pick == 1 && k > 0) this->Put(p, this->works.varied ? OfWorld(piece::STATUE, this->works.clime, this->works.dry) : piece::STATUE, corner.Turned(-Pi / 2), 1.6, {1, 1, 1}, .85);
			else if (pick == 2 && k > 0) this->Put(p, piece::AD_COLUMN, corner, .9);
			else if (pick == 3) this->Put(p, piece::FLOWER_RING, corner, .9, {1, 1, 1}, 1.35);
			else this->Put(p, this->Dry() ? piece::SHADE_SEAT : piece::ROUND_BENCH, corner, 1.5, this->Dry() ? this->cloth : V3{1, 1, 1}, this->Dry() ? .9 : 1);
			this->Flag(p, f.Moved({k * (w - 4.9), line - .2, .05}));
			this->Put(p, toy ? piece::LOLLY : this->Dry() ? piece::PALM : piece::BENCH, f.Moved({k * (w - 6.4), line - .6, .05}).Turned(Pi / 2), .8, {1, 1, 1}, toy ? .45 : this->Dry() ? .5 : 1);
			/* Flowers along the walls at the sides. */
			for (double y = front + 4; y < back - 2; y += 3.4) this->Put(p, this->Dry() ? piece::CLAY_JARS : piece::BORDER, f.Moved({k * (w - 1.0), y, 0}).Turned(k > 0 ? 0 : Pi), .75);
		}
		for (double k : {-1.0, -.5, 0.0, .5, 1.0}) { this->busy.push_back({f.At({k * w, front - 6, 0}), 3.2}); this->busy.push_back({f.At({k * w, line, 0}), 3.0}); } // No trees or rocks before its front.
	}

	/** A garden around the tower with water for everybody. */
	void WaterGarden(const WorksPart &p)
	{
		const Frame f = FrameOf(p);
		const double w = p.width / 2 + 5.4;
		for (double k : {-1.0, 1.0}) { this->Border(p, f, {k * w, -w, 0}, {k * w, w, 0}); this->Border(p, f, {k * 2.2, -w, 0}, {k * w, -w, 0}); }
		this->Border(p, f, {-w, w, 0}, {w, w, 0});
		for (double y = -w + .8; y < -p.depth / 2 + 1.5; y += 1.9) this->Put(p, piece::PAVING, f.Moved({0, y, .03}), .9);
		const double k = this->r.Chance(.5) ? 1 : -1, in = w - 2.8;
		/* A fountain, and a trough beside it. */
		if (this->Put(p, piece::FOUNTAIN, f.Moved({k * in, -in, .02}), 2.0, {1, 1, 1}, .58)) for (int i = 0; i < 2; i++) this->Put(p, piece::BENCH, f.Moved({k * (in - (i == 0 ? 3.0 : 0)), -in + (i == 0 ? 0 : 3.0), 0}).Turned(i == 0 ? (k > 0 ? 0 : Pi) : -Pi / 2), .5);
		this->Put(p, piece::SHADE_SEAT, f.Moved({-k * (in + .4), -in - .4, 0}).Turned(k > 0 ? 0 : Pi), 1.6, this->cloth);
		this->Put(p, piece::CLAY_JARS, f.Moved({-k * (in - 2.6), -in - 1.6, 0}), .7);
		this->Put(p, piece::TROUGH, f.Moved({-k * (w - .9), -2.4, 0}), .8);
		/* Vegetables that get its water, and palms. */
		for (int i = 0; i < 4; i++) for (int n = 0; n < 2; n++) this->Put(p, i % 2 == 0 ? piece::VEGETABLES : piece::BEANS, f.Moved({k * (w - 1.4 - i * 1.5), w - 2.3 - n * 3.2, 0}), .7);
		this->Put(p, piece::PALM, f.Moved({-k * (w - 1.6), w - 1.6, 0}).Turned(this->r.In(0, 2 * Pi)), .9, {1, 1, 1}, this->r.In(.85, 1.05));
		this->Put(p, piece::PALM, f.Moved({-k * (w - 3.8), w - 1.4, 0}).Turned(this->r.In(0, 2 * Pi)), .9, {1, 1, 1}, this->r.In(.55, .75));
		this->Put(p, piece::PALM, f.Moved({k * (w - 1.4), 1.0, 0}).Turned(this->r.In(0, 2 * Pi)), .9, {1, 1, 1}, this->r.In(.7, .9));
	}

	/** A pipe over the ground from one part to the nearest one of another kind. */
	void Pipe(const WorksPart &from, Part to, V3 paint)
	{
		const WorksPart *best = nullptr;
		for (const WorksPart &q : this->works.parts) if (q.kind == to && (best == nullptr || Len(q.at - from.at) < Len(best->at - from.at))) best = &q;
		if (best == nullptr) return;
		const V3 a = from.at + V3{0, 0, .45}, b = best->at + V3{0, 0, .45}, d = b - a;
		if (Len(d) > 34 || std::abs(d.z) > 1.2) return;
		const V3 way = Norm(d);
		const double begin = from.kind == Part::Pond ? from.depth / 2 - .3 : .5, end = Len(d) - best->width / 2 + .3;
		if (end - begin < 2) return;
		for (double s = begin; s < end; s += 1) for (const WorksPart &q : this->works.parts) {
			if (&q == &from || &q == best) continue;
			const Frame g = FrameOf(q);
			const V3 e = a + way * s - q.at;
			if (std::abs(Dot(e, g.x)) < q.width / 2 + .5 && std::abs(Dot(e, g.y)) < q.depth / 2 + .5) return;
		}
		Frame f;
		f.o = a + way * ((begin + end) / 2); f.x = way; f.y = Norm(Cross(V3{0, 0, 1}, way)); f.z = Cross(f.x, f.y);
		this->Add(piece::RIG_TUBE, f, paint, {(end - begin) / 10, .36, .36});
		for (double s = begin; s < end; s += 1.5) this->busy.push_back({from.at + way * s, .8});
	}

	/** Water that comes up at a well, with green around it and animals that drink. */
	void Oasis()
	{
		int sheep = 0;
		for (const WorksPart &p : this->works.parts) if (p.kind == Part::Pump) {
			this->Pipe(p, Part::Tank, Rgb(0x4F86A6));
			const Frame f = FrameOf(p);
			const double turn = std::atan2(Dot(p.at - this->middle, f.y), Dot(p.at - this->middle, f.x));
			for (int n = 0; n < 7; n++) {
				/* The pool lies on the outer side, where it has room. */
				const Frame way = f.Turned(turn + (n % 2 == 0 ? 1 : -1) * (n + 1) / 2 * .6);
				if (!this->Put(p, piece::POND, way.Moved({5.6, 0, 0}), 3.0, Rgb(0x4FA6B8), .52, {1, 1, 1}, true)) continue;
				const Frame pool = this->out.still.back().frame;
				this->Add(piece::LILIES, pool.Moved({1.0, .6, .16}).Turned(1), {1, 1, 1}, {1, 1, 1}, .8);
				for (int i = 0; i < 9; i++) {
					const double at = i * 2 * Pi / 9 + this->r.Around(.2), size = this->r.In(.8, 1.15);
					const Frame edge = pool.Turned(at).Moved({4.1 - .7 * std::abs(std::sin(at)), 0, 0});
					const int what = i % 3 == 0 ? piece::CATTAILS : i % 3 == 1 ? piece::PALM : piece::REEDS;
					this->Put(p, what, edge.Turned(this->r.In(0, 2 * Pi)), .15, {1, 1, 1}, what == piece::PALM ? size * .8 : size, {1, 1, 1}, true);
				}
				break;
			}
			/* A trough beside the pump. The sheep come when the industry works. */
			for (int n = 0; n < 4 && sheep < 5; n++) {
				const Frame side = f.Turned(turn + Pi / 2 + n * Pi / 2).Moved({3.4, 0, 0});
				if (!this->Put(p, piece::TROUGH, side, 1.3, {1, 1, 1}, 1, {1, 1, 1}, true)) continue;
				const Frame trough = this->out.still.back().frame;
				for (int i = 0; i < 3; i++, sheep++) {
					const double phase = this->r.In(0, 50);
					const V3 coat = Rgb(WOOL[this->r.Below(3)]);
					const Frame at = trough.Moved({i == 1 ? -1.3 : 1.3, (i - 1) * .8, 0}).Turned(i == 1 ? this->r.Around(.2) : Pi + this->r.Around(.2));
					if (!this->Free(at.o, .4)) continue;
					this->out.moving.push_back({Mover::Way::Swing, {piece::SHEEP, at, 1, coat, {1, 1, 1}}, 0, 0, phase, 1 + sheep * 12});
				}
				break;
			}
		}
	}

	/** Splashes, stepping stones and barrels in the colours of the ponds. */
	void PaintGarden()
	{
		int number = 0;
		std::vector<const WorksPart *> pools;
		for (const WorksPart &p : this->works.parts) if (p.kind == Part::Pond) pools.push_back(&p);
		for (const WorksPart *q : pools) {
			const WorksPart &p = *q;
			const V3 colour = Bright(number * 3 + static_cast<int>(this->works.seed % 8));
			const Frame f = FrameOf(p);
			this->Pipe(p, Part::Tank, colour);
			for (int i = 0; i < 6; i++) {
				const double turn = i * Pi / 3 + this->r.Around(.4);
				const Frame at = f.Turned(turn).Moved({7.0 - std::abs(std::sin(turn)) + this->r.In(.4, 2.2), 0, .05 + i * .012});
				if (this->Free(at.o, 1.2)) this->Add(piece::WORN, at.Turned(this->r.In(0, 6)), Mix(colour, {1, 1, 1}, .12), {1, 1, 1}, this->r.In(.36, .55));
			}
			/* Somebody paints here: a chair below a parasol, and barrels to fill. */
			bool seat = false;
			for (int n = 0; n < 8 && !seat; n++) {
				const Frame at = f.Turned(this->r.In(0, 2 * Pi)).Moved({8.4, 0, 0});
				if (!this->Put(p, piece::PARASOL, at, 1.5, Bright(number * 3 + 4))) continue;
				seat = true;
				this->Add(piece::DECK_CHAIR, this->out.still.back().frame.Moved({-.3, .8, 0}).Turned(Pi), Bright(number + 2));
			}
			for (int n = 0, done = 0; n < 12 && done < 2; n++) {
				const Frame at = f.Turned(this->r.In(0, 2 * Pi)).Moved({7.9, 0, 0});
				if (!this->Put(p, piece::BARREL, at, .8, colour)) continue;
				done++;
				const Frame g = this->out.still.back().frame;
				this->Add(piece::BARREL, g.Moved({.72, .1, 0}), colour); this->Add(piece::BARREL, g.Moved({.3, .68, 0}), Bright(number * 3 + 1 + n));
			}
			number++;
		}
		/* Stones from pond to pond. */
		for (size_t i = 0; i + 1 < pools.size(); i++) {
			const V3 a = pools[i]->at, d = pools[i + 1]->at - a;
			if (Len(d) > 34) continue;
			Frame f = FrameOf(*pools[i]);
			f.x = Norm(V3{d.x, d.y, 0}); f.y = Cross(f.z, f.x);
			for (double s = 6; s < Len(d) - 5; s += 1.0) { f.o = a + f.x * s + f.y * (.35 * std::sin(s * 1.7)); this->Put(*pools[i], piece::STONE_PATH, f.Turned(Pi / 2), .3, Bright(static_cast<int>(s) + 1)); }
		}
	}

	/** The wood around a camp: stumps close by, young trees behind them, and then the old ones. */
	void Woods()
	{
		Frame f = FrameOf(this->works.parts.front());
		f.o = this->middle;
		this->steep = 14; // A wood grows on a slope.
		const bool cold = this->works.clime == Clime::Cold;
		const int road = this->r.Below(6);
		const double start = this->r.In(0, 2 * Pi);
		constexpr double GOLDEN = 2.39996;
		for (int i = 0; i < 150; i++) {
			/* Even over the ground, a bit out of place, and thicker further away. */
			const double turn = i * GOLDEN + start, far = 15 + 31 * std::sqrt((i + .5) / 150), x = far * std::cos(turn) * 1.12 + this->r.Around(1.4), y = far * std::sin(turn) + this->r.Around(1.4), pick = this->r.Unit(), more = this->r.Unit(), own = this->r.In(0, 2 * Pi);
			const double off = std::remainder(std::atan2(y, x) - road * Pi / 3, 2 * Pi);
			if (std::abs(off) * far < 5) continue; // The way in.
			Frame at = f.Moved({x, y, 0}).Turned(own);
			const WorksPart *close = &this->works.parts.front();
			for (const WorksPart &p : this->works.parts) if (Len(p.at - at.o) < Len(close->at - at.o)) close = &p;
			at.o.z = close->at.z;
			const double edge = far + 5 * std::sin(3 * turn + start);
			if (edge < 27) { if (pick < .34) this->Put(*close, piece::STUMP, at, .7, {1, 1, 1}, .8 + more * .5); else if (pick < .44) this->Put(*close, piece::LOG, at, 1.6); else if (pick < .56) this->Put(*close, piece::FERN, at, .7); continue; }
			const int kind = cold ? (pick < .55 ? piece::SPRUCE : pick < .85 ? piece::PINE : piece::BIRCH) : pick < .30 ? piece::OAK : pick < .60 ? piece::BEECH : pick < .80 ? piece::BIRCH : piece::SPRUCE;
			if (edge < 34) this->Put(*close, kind, at, 1.3, {1, 1, 1}, .36 + more * .22);
			else this->Put(*close, kind, at, 2.0, {1, 1, 1}, .8 + more * .3);
		}
		this->steep = 1.5;
	}

	void Surroundings()
	{
		for (const Placement &p : this->out.still) if (p.piece == piece::RAILS || p.piece == piece::ROLLERS || p.piece == piece::STREET_LAMP || p.piece == piece::WIND_PUMP || p.piece == piece::BEAR || p.piece == piece::PIPES || p.piece == piece::BENCH || p.piece == piece::BARREL || p.piece == piece::CRATES || p.piece == piece::LOGS || p.piece == piece::PAVING || p.piece == piece::SACKS) this->busy.push_back({p.frame.o, 1.3});
		for (const Mover &m : this->out.moving) if (m.least > 0) this->busy.push_back({m.part.frame.o, 1});
		const WorksPart &p = this->works.parts.front();
		if (this->works.style == Style::Bank) this->BankSquare(p);
		else if (this->works.style == Style::Paint) this->PaintGarden();
		else if (this->works.style == Style::Forest) this->Woods();
		else if (this->works.style == Style::Spring && p.kind == Part::Tower) this->WaterGarden(p);
		else if (this->works.style == Style::Spring) this->Oasis();
	}

	/** Trees, plants and small things between and beside the parts. */
	void Around()
	{
		const Clime clime = this->works.clime;
		const bool toy = IsToy(this->works.style) || clime == Clime::Toy;
		struct Thing { int piece; double room, near; double scale = 1; V3 tint{1, 1, 1}; };
		std::vector<Thing> trees, small;
		if (toy) { trees = {{piece::LOLLY, 1.8, 3, .8}, {piece::CONE, 1.8, 3, .8}}; small = {{piece::FLOWERS, .7, 1.0}, {piece::CAFE_SET, 1.3, 2, 1, Bright(this->r.Below(8))}, {piece::BIKE_STAND, 1.5, 1.6}, {piece::BALLOON, .5, 1.5, 1.2, Bright(this->r.Below(8))}}; }
		else if (clime == Clime::Cold) { trees = {{piece::SPRUCE, 2.2, 3.4, .8}, {piece::PINE, 2.2, 3.4, .75}, {piece::BIRCH, 2.2, 3.4, .8}, {piece::SPRUCE, 1.8, 3, .55}}; small = {{piece::ROCKS, 1.1, 2}, {piece::FERN, .8, 1.2}, {piece::STUMP, .8, 2}, {piece::SLED, 1.0, 1.6}, {piece::LOG_STACK, 2.4, 3.2, .45}, {piece::BIKE_STAND, 1.5, 1.6}}; }
		else if (this->Dry()) { trees = {{piece::PALM, 1.6, 3, .8}, {piece::ACACIA, 2.4, 3.6, .7}, {piece::CACTUS, .9, 2, .7}, {piece::CACTUS, .9, 2, 1}}; small = {{piece::CLAY_JARS, .9, 1.1}, {piece::SHADE_SEAT, 1.8, 2.6, 1, this->cloth}, {piece::ROCKS, 1.1, 2}, {piece::WATER_PUMP, 1.0, 2}, {piece::CART, 2.0, 2.8}}; }
		else if (this->Jungle()) { trees = {{piece::JUNGLE, 2.4, 4, .6}, {piece::PALM, 1.6, 3, .8}, {piece::PALM, 1.6, 3, 1}, {piece::PALM, 1.6, 3, .6}}; small = {{piece::FERN, .8, 1.2, 1.4}, {piece::FERN, .8, 1.2, 1.1}, {piece::CLAY_JARS, .9, 1.1}, {piece::SHADE_SEAT, 1.8, 2.6, 1, this->cloth}, {piece::FRUIT_BOXES, 1.4, 1.8}}; }
		else { trees = {{piece::OAK, 2.6, 4, .7}, {piece::BIRCH, 2.2, 3.4, .75}, {piece::POPLAR, 1.6, 3, .8}, {piece::APPLE, 1.8, 3, .8}}; small = {{piece::BUSH, .7, 1.0}, {piece::FLOWERS, .7, 1.0}, {piece::BIKE_STAND, 1.5, 1.6}, {piece::CAFE_SET, 1.3, 2, 1, this->cloth}, {piece::WATER_PUMP, 1.0, 1.6}, {piece::GRASS, .8, 1.6}, {piece::BENCH, 1.0, 1.1}}; }
		/* Each industry has two favourite trees and four kinds of small things. */
		std::rotate(trees.begin(), trees.begin() + this->r.Below(static_cast<int>(trees.size())), trees.end());
		std::rotate(small.begin(), small.begin() + this->r.Below(static_cast<int>(small.size())), small.end());
		trees.resize(2); small.resize(4);
		const int parts = static_cast<int>(this->works.parts.size()), many = 5 + parts * 2;
		int left = many, wood = 2 + parts / 2;
		bool pump = false; // One is enough.
		for (int i = 0; i < many * 9 && left > 0; i++) {
			const WorksPart &p = this->works.parts[this->r.Below(parts)];
			const bool tree = wood > 0 && this->r.Chance(.4);
			const Thing &t = tree ? trees[this->r.Below(2)] : small[this->r.Below(4)];
			const Frame f = FrameOf(p);
			const int side = this->r.Below(4);
			const Frame face = f.Turned(side * Pi / 2);
			const double off = (side % 2 == 1 ? p.depth : p.width) / 2, half = (side % 2 == 1 ? p.width : p.depth) / 2, y = this->r.Around(half + (tree ? 2 : 0)), x = off + t.near + this->r.In(0, tree ? 2 : 1);
			const double turn = this->r.Around(.2), size = t.scale * this->r.In(.88, 1.12);
			Frame at = face.Moved({x, y, 0});
			/* Trees stand on the outer side of the industry, away from its work. */
			if (tree && Dot(at.o - this->middle, face.x) < 0) continue;
			if (!this->Free(at.o, t.room, nullptr)) continue;
			if (std::any_of(this->busy.begin(), this->busy.end(), [&](const auto &q) { return Len(V3{q.first.x - at.o.x, q.first.y - at.o.y, 0}) < q.second + t.room; })) continue;
			if (this->works.ground) { const double g = this->works.ground(at.o.x, at.o.y); if (std::abs(g - p.at.z) > 1.5) continue; at.o.z = g; }
			if (t.piece == piece::WATER_PUMP) { if (pump) continue; pump = true; }
			this->busy.push_back({at.o, t.room});
			this->Add(t.piece, at.Turned(tree ? this->r.In(0, 2 * Pi) : turn), t.tint, {1, 1, 1}, size);
			left--;
			if (tree) wood--;
		}
	}

	V3 Earth() const
	{
		const Style style = this->works.style;
		return style == Style::Quarry ? Rgb(0xCDBE9E) : style == Style::Ore ? Rgb(0x9A6A4C) : style == Style::Mine || style == Style::Power || style == Style::Steel ? Rgb(0x8C7A66) : style == Style::Fishing ? Rgb(0xD9C79C) : Rgb(0xA98A62);
	}

	/** Bare earth along a line, 2.7 m wide with an uneven edge. It follows the land, and its sides go below it. */
	void Ribbon(const std::vector<V3> &line)
	{
		Random r(static_cast<uint64_t>(std::abs(line.front().x * 16)) * 4099 + static_cast<uint64_t>(std::abs(line.front().y * 16)) + line.size()); // Its own dice: it stays the same when an industry grows.
		const V3 earth = this->Earth();
		const auto level = [&](V3 q, double z) { q.z = this->works.ground ? this->works.ground(q.x, q.y) : z; return q; };
		constexpr int ACROSS = 6;
		std::vector<V3> along;
		for (size_t i = 0; i + 1 < line.size(); i++) { const int n = std::max(1, static_cast<int>(std::lround(Len(line[i + 1] - line[i]) / .65))); for (int k = 0; k < n; k++) along.push_back(Mix(line[i], line[i + 1], static_cast<double>(k) / n)); }
		along.push_back(line.back());
		const int n = static_cast<int>(along.size());
		if (n < 3) return;
		const double phase = r.In(0, 6), lift = r.In(.10, .125); // Above the ground that the game gives to a site: .08.
		std::vector<std::array<V3, ACROSS + 1>> rows(n);
		for (int i = 0; i < n; i++) {
			V3 run = along[std::min(i + 1, n - 1)] - along[std::max(i - 1, 0)]; run.z = 0;
			const V3 side = Cross({0, 0, 1}, Len(run) > .001 ? Norm(run) : V3{1, 0, 0});
			const double end = std::min(1.0, std::sqrt((std::min(i, n - 1 - i) + .15) / 3.8));
			for (int k = 0; k <= ACROSS; k++) {
				const double t = k * 2.0 / ACROSS - 1, half = (1.35 + .22 * std::sin(i * .85 + phase + (t > 0 ? 2 : 0)) + .14 * std::sin(i * 1.9 + phase * 2 + (t > 0 ? 1 : 0))) * end;
				rows[i][k] = level(along[i] + side * (t * half), along[i].z);
				rows[i][k].z += k == 0 || k == ACROSS ? -.06 : lift * (1 - .5 * t * t) - (std::abs(t) > .3 && std::abs(t) < .4 ? .015 : 0);
			}
		}
		for (int i = 0; i + 1 < n; i++) for (int k = 0; k < ACROSS; k++) {
			Paint paint = Made(Surface::Plain, 0xFFFFFF, .95);
			paint.rgb = (k == 0 || k == ACROSS - 1 ? Mix(earth, Rgb(0x7E8A4C), .35) : earth) * r.In(.93, 1.05);
			const V3 a = rows[i][k], b = rows[i + 1][k], c = rows[i + 1][k + 1], d = rows[i][k + 1], up = Norm(Cross(b - a, d - a));
			this->out.body.Tri(a, b, c, up, up, up, paint); this->out.body.Tri(a, c, d, up, up, up, paint);
		}
	}

	/** Worn ways from each door, heap and machine to the others, around what stands there, and the people who work at their ends. They look for the shortest way on a grid, and an older way is easier to walk. With `again` there are ways already: only the newest part and the ends in it get one. */
	void Ways(const std::vector<V3> *again = nullptr)
	{
		const WorksPart &last = this->works.parts.back();
		constexpr double CELL = 2, AROUND = 10;
		if (this->works.style == Style::Bank || this->works.parts.size() < 2) return;
		V3 low{1e9, 1e9, 0}, high{-1e9, -1e9, 0};
		for (const WorksPart &p : this->works.parts) { const double r = std::hypot(p.width, p.depth) / 2 + AROUND; low = {std::min(low.x, p.at.x - r), std::min(low.y, p.at.y - r), 0}; high = {std::max(high.x, p.at.x + r), std::max(high.y, p.at.y + r), 0}; }
		const int nx = static_cast<int>((high.x - low.x) / CELL) + 1, ny = static_cast<int>((high.y - low.y) / CELL) + 1;
		if (nx * ny > 40000) return;
		const auto spot = [&](int i) { return V3{low.x + (i % nx + .5) * CELL, low.y + (i / nx + .5) * CELL, 0}; };
		const auto cell = [&](V3 q) { return std::clamp(static_cast<int>((q.y - low.y) / CELL), 0, ny - 1) * nx + std::clamp(static_cast<int>((q.x - low.x) / CELL), 0, nx - 1); };
		/* Open ground, and how high it lies. */
		std::vector<char> shut(nx * ny), used(nx * ny);
		std::vector<double> land(nx * ny);
		for (int i = 0; i < nx * ny; i++) {
			const V3 q = spot(i);
			double near = 1e9, level = 0;
			for (const WorksPart &p : this->works.parts) {
				const Frame f = FrameOf(p); const V3 d = q - f.o;
				const double off = std::max(std::abs(Dot(d, f.x)) - p.width / 2, std::abs(Dot(d, f.y)) - p.depth / 2);
				if (off < near) { near = off; level = p.at.z; }
				if (off < 1.1 && p.kind != Part::Yard) shut[i] = 1;
			}
			land[i] = this->works.ground ? this->works.ground(q.x, q.y) : level;
			if (near > AROUND || std::abs(land[i] - level) > 2.5) shut[i] = 1;
		}
		std::vector<std::pair<V3, double>> things;
		for (const Placement &p : this->out.still) if (!LiesFlat(p.piece) && p.piece != piece::WORKS_FOOT) things.push_back({p.frame.o, 1.0});
		for (const auto &[at, room] : things) if (const int i = cell(at); Len(V3{at.x, at.y, 0} - spot(i)) < CELL) shut[i] = 1;
		/* Where the ways begin. A gate has worn stones before it. */
		struct End { V3 at, look; bool door; Part kind; };
		std::vector<End> ends;
		if (again) for (V3 q : *again) ends.push_back({q, {1, 0, 0}, false, Part::End});
		for (const Placement &p : this->out.still) {
			if (again && (last.built < 1 || !Covers(last, p.frame.o, 1))) continue;
			const bool gate = p.piece == piece::BRICK_GATE || p.piece == piece::WOOD_GATE || p.piece == piece::LOG_BLANK + piece::WOOD_GATE - piece::WOOD_BLANK || p.piece == piece::MODERN_BASE + 4;
			if (gate || p.piece == piece::ADOBE_GATE || p.piece == piece::ADOBE_DOOR || p.piece == piece::HUT_DOOR || p.piece == piece::BRICK_DOOR || p.piece == piece::WOOD_DOOR || p.piece == piece::MODERN_BASE + 2 || p.piece == piece::GLASS_DOOR || p.piece == piece::LOG_BLANK + piece::WOOD_DOOR - piece::WOOD_BLANK) ends.push_back({p.frame.At({gate ? 4.4 : 1.4, 0, 0}), p.frame.x * -1.0, true, Part::Hall});
		}
		for (const WorksPart &p : this->works.parts) {
			if (again && (&p != &last || p.built < 1)) continue;
			if (p.kind != Part::Heap && p.kind != Part::Headframe && p.kind != Part::Crane && p.kind != Part::Pump && p.kind != Part::Yard && p.kind != Part::Pond && p.kind != Part::Tank && p.kind != Part::Silo) continue;
			const Frame f = FrameOf(p);
			const V3 d = this->middle - f.o; const double x = Dot(d, f.x) / p.width, y = Dot(d, f.y) / p.depth;
			const Frame face = f.Turned(std::abs(x) > std::abs(y) ? (x > 0 ? 0 : Pi) : (y > 0 ? Pi / 2 : -Pi / 2));
			ends.push_back({face.Moved({(std::abs(x) > std::abs(y) ? p.width : p.depth) / 2 + (p.kind == Part::Yard ? -1.5 : 1.9), 0, 0}).o, face.x * -1.0, false, p.kind});
		}
		if (ends.size() < (again ? 1 : 2)) return;
		const auto from = [&](V3 q) { return Len(V3{q.x - this->middle.x, q.y - this->middle.y, 0}); };
		std::stable_sort(ends.begin(), ends.end(), [&](const End &a, const End &b) { return from(a.at) < from(b.at); });
		/* A cell beside the end that is open. */
		const auto open = [&](V3 q) { int best = -1; double least = 3.2; for (int dy = -2; dy <= 2; dy++) for (int dx = -2; dx <= 2; dx++) { const int i = cell({q.x + dx * CELL, q.y + dy * CELL, 0}); const double far = Len(spot(i) - V3{q.x, q.y, 0}); if (!shut[i] && far < least) { least = far; best = i; } } return best; };
		std::vector<double> cost(nx * ny);
		std::vector<int> before(nx * ny);
		const V3 earth = this->Earth();
		int patch = 0, hands = again ? 5 : 0;
		bool first = true;
		for (const WorksWay &w : this->out.ways) for (V3 q : w.line) if (const int i = open(q); i >= 0) { used[i] = 1; first = false; }
		for (const End &e : ends) {
			const int start = open(e.at);
			if (start < 0) continue;
			if (first) { used[start] = 1; first = false; }
			std::fill(cost.begin(), cost.end(), 1e9);
			using Step = std::pair<double, int>;
			std::priority_queue<Step, std::vector<Step>, std::greater<Step>> next;
			next.push({0, start}); cost[start] = 0; before[start] = -1;
			int found = -1;
			while (!next.empty()) {
				const auto [c, i] = next.top(); next.pop();
				if (c > cost[i]) continue;
				if (used[i]) { found = i; break; }
				for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) {
					const int x = i % nx + dx, y = i / nx + dy, k = y * nx + x;
					if ((!dx && !dy) || x < 0 || y < 0 || x >= nx || y >= ny || shut[k] || (dx && dy && (shut[i / nx * nx + x] || shut[y * nx + i % nx]))) continue;
					const double length = CELL * std::hypot(dx, dy), steep = std::abs(land[k] - land[i]) / length;
					if (steep > .45) continue;
					if (const double now = c + length * (1 + 4 * steep); now < cost[k]) { cost[k] = now; before[k] = i; next.push({now, k}); }
				}
			}
			/* Somebody works at its end, also when no way leads there. */
			const auto level = [&](V3 q, double z) { q.z = this->works.ground ? this->works.ground(q.x, q.y) : z; return q; };
			if (hands < 7 && e.kind != Part::End && std::abs(level(e.at, e.at.z).z - e.at.z) < 1.5) {
				Frame f; f.x = Norm(V3{e.look.x, e.look.y, 0}); f.y = Cross(f.z, f.x);
				if (e.kind == Part::Heap) { f.o = level(e.at + e.look * .5, e.at.z); this->out.crew.push_back({f, Doing::Shovel}); f.o = level(e.at - e.look * .3 + f.y * 1.7, e.at.z); this->Add(piece::BARROW, f.Turned(this->r.Around(.6)), Rgb(0x4E7F5A)); this->busy.push_back({f.o, 1.2}); hands++; }
				else if (e.door ? this->r.Chance(.4) : e.kind != Part::Yard) { f.o = level(e.at + f.y * (e.door ? 2.6 : 0), e.at.z); if (!shut[cell(f.o)] || !e.door) { this->out.crew.push_back({e.door ? f.Turned(Pi * .5 + this->r.Around(.8)) : f, e.door ? (this->r.Chance(.6) ? Doing::Sweep : Doing::Look) : this->r.Chance(.5) ? Doing::Point : Doing::Look}); hands++; } }
			}
			if (found < 0) continue;
			WorksWay way;
			way.door = e.door;
			std::vector<V3> line;
			const auto clear = [&](V3 q) { return std::none_of(this->works.parts.begin(), this->works.parts.end(), [&](const WorksPart &p) { const Frame f = FrameOf(p); const V3 d = q - f.o; return p.kind != Part::Yard && std::abs(Dot(d, f.x)) < p.width / 2 + .5 && std::abs(Dot(d, f.y)) < p.depth / 2 + .5; }); };
			if (clear(e.at)) line.push_back({e.at.x, e.at.y, 0});
			std::vector<int> cells;
			for (int i = found; i >= 0; i = before[i]) cells.push_back(i);
			std::reverse(cells.begin(), cells.end());
			for (int i : cells) { used[i] = 1; line.push_back(spot(i)); }
			/* Round corners. */
			for (int n = 0; n < 3; n++) { std::vector<V3> old = line; for (size_t i = 1; i + 1 < line.size(); i++) if (const V3 q = old[i - 1] * .25 + old[i] * .5 + old[i + 1] * .25; clear(q)) line[i] = q; }
			for (V3 &q : line) q = level(q, e.at.z);
			for (size_t i = 0; i < line.size(); i++) {
				const V3 q = line[i], a = line[i > 0 ? i - 1 : 0], b = line[std::min(i + 1, line.size() - 1)];
				this->busy.push_back({q, 1.5});
				if (std::any_of(this->works.parts.begin(), this->works.parts.end(), [&](const WorksPart &p) { const Frame f = FrameOf(p); const V3 d = q - f.o; return p.kind == Part::Yard && std::abs(Dot(d, f.x)) < p.width / 2 && std::abs(Dot(d, f.y)) < p.depth / 2; })) continue; // It has a ground of its own.
				/* On level land with stones and grass. Elsewhere only the ribbon below, which bends with the land. */
				const V3 run = Len(b - a) > .01 ? Norm(V3{b.x - a.x, b.y - a.y, 0}) : V3{1, 0, 0};
				Frame f; f.o = q; f.x = run; f.y = Cross(f.z, run);
				double off = 0;
				for (double x : {-2.0, 2.0}) for (double y : {-1.5, 1.5}) { const V3 c = f.At({x, y, 0}); off = std::max(off, std::abs(level(c, c.z).z - c.z)); }
				if (off < .08 && i % 2 == 0) this->Add(piece::WORN, f.Moved({0, this->r.Around(.25), .02 + .007 * (patch++ % 5)}).Turned(this->r.Around(.3) + (patch % 2) * Pi), earth * this->r.In(.94, 1.04), {this->r.In(.44, .54), this->r.In(.30, .38), .8});
			}
			way.line = std::move(line);
			if (way.line.size() > 1) this->out.ways.push_back(std::move(way));
		}
	}

	/** Worn ground over a part, with patches that lie over each other. They end a bit outside it. */
	void Ground(const WorksPart &p)
	{
		const Frame f = FrameOf(p);
		const V3 earth = this->Earth();
		const double more = p.kind == Part::Yard ? -1 : 1.2, w = p.width / 2 + more, d = p.depth / 2 + more;
		const int nx = std::max(1, static_cast<int>(std::ceil(w * 2 / 7.2))), ny = std::max(1, static_cast<int>(std::ceil(d * 2 / 7.2)));
		int count = 0;
		for (int i = 0; i < nx; i++) for (int k = 0; k < ny; k++) {
			const double x = nx > 1 ? -w + 4 + (2 * w - 8) * i / (nx - 1) : 0, y = ny > 1 ? -d + 4 + (2 * d - 8) * k / (ny - 1) : 0, turn = this->r.In(0, 2 * Pi), size = this->r.In(.92, 1.10);
			/* Each a little higher than the last, so that no two lie in one plane. */
			this->Add(piece::WORN, f.Moved({x, y, .004 + .009 * (count++ % 5)}).Turned(turn), earth, {1, 1, 1}, size);
		}
	}

	/** Things that people left along the front of a building. */
	void Yardside(const WorksPart &p, const Frame &f, bool front)
	{
		const Frame side = f.Turned(front ? Pi / 2 : -Pi / 2);
		for (double y = -p.width / 2 + 1.5; y < p.width / 2 - 1; y += 3.1) {
			const double x = p.depth / 2 + 1.35, turn = this->r.Around(.3);
			const V3 at = side.At({x, y, 0});
			const int pick = this->r.Below(9);
			if (!this->Free(at, 1.2, &p)) continue;
			const bool farm = this->works.style == Style::Farm, mill = this->works.style == Style::Mill;
			const int thing = pick == 0 ? piece::BARREL : pick == 1 ? piece::CRATES : pick == 2 ? (farm ? piece::HAY : mill ? piece::SACKS : piece::LOGS) : pick == 3 ? piece::BENCH : pick == 4 && farm ? piece::POTS : -1;
			if (thing >= 0) this->Add(thing, side.Moved({x - (thing == piece::BENCH ? .7 : .3), y, 0}).Turned(turn * .4));
		}
	}

	void Chimney(const WorksPart &p, V3 paint)
	{
		const Frame f = FrameOf(p);
		const double k = std::clamp(p.width / 5.3 * (p.height > 40 ? 1.12 : 1), .6, 1.5), foot = STACK_HIGH * k, top = 2.9 * k;
		this->Add(piece::STACK_FOOT, f, paint, {k, k, k});
		const int rings = std::max(2, static_cast<int>(std::lround((p.height - foot - top) / (STACK_HIGH * k))));
		const double high = (p.height - foot - top) / rings;
		double wide = k;
		for (int i = 0; i < rings; i++) {
			const bool top_part = i >= rings - 2;
			const V3 ring = this->rings == 1 && top_part && i % 2 == rings % 2 ? Rgb(0xF6EEDC) : this->rings == 2 && top_part ? paint * .62 : this->rings == 3 && i % 2 == 1 ? Mix(paint, Rgb(0xF6E3C0), .45) : this->rings == 4 && i == rings - 1 ? Rgb(0xC2422E) : paint;
			this->Add(piece::STACK, f.Moved({0, 0, foot + i * high}), ring, {wide, wide, high / STACK_HIGH});
			wide *= STACK_THIN;
		}
		this->Add(piece::STACK_TOP, f.Moved({0, 0, foot + rings * high}), paint, {wide, wide, k});
		this->out.marks.push_back({Mark::Kind::Smoke, f.At({0, 0, p.height + .1}), (STACK_RADIUS - .4) * wide});
		if (p.height > 35) this->out.marks.push_back({Mark::Kind::Lamp, f.At({STACK_RADIUS * wide + .3, 0, p.height - .6}), 3});
	}

	void Headframe(const WorksPart &p)
	{
		Frame f = FrameOf(p);
		/* The slanted legs go to the hall. */
		if (const WorksPart *hall = this->Nearest(p, Part::Hall)) { const V3 d = hall->at - f.o; int best = 0; double most = -1e9; for (int i = 0; i < 4; i++) { const double v = Dot(d, f.Turned(i * Pi / 2).x); if (v > most) { most = v; best = i; } } f = f.Turned(best * Pi / 2); }
		const double k = p.width / 9, z = p.height / HEADFRAME_HIGH;
		this->Add(this->clad ? piece::HEAD_CLAD : piece::HEADFRAME, f, this->clad ? this->c.second : this->c.steel, {k, k, z});
		for (int i = 0; i < 2; i++) {
			const Frame wheel = f.Moved({-1.6 * k, (i == 0 ? -.7 : .7) * k, 20.4 * z}).Turned(Pi / 2);
			/* One rope goes up while the other goes down. */
			this->out.moving.push_back({Mover::Way::Turn, {piece::WINDING_WHEEL, wheel, std::min(k, z) * .98, this->c.steel, {1, 1, 1}}, i == 0 ? 2.6 : -2.6, 0, i * .4, 0});
		}
		this->Lamp(f, {-1.6 * k, 0, 22.4 * z}, 14);
		this->Lamp(f, {1.4 * k, 0, 2.9}, 8);
		/* A narrow track with tubs, out of the shed over the shaft. */
		const Frame track = f.Moved({-3.4 * k, 0, 0}).Turned(Pi / 2);
		int length = 0;
		while (length < 14 && this->Free(track.At({0, 1.0 + length * 2 + 1, 0}), 1.1, &p)) length++;
		for (int i = 0; i < length; i++) this->Add(piece::RAILS, track.Moved({0, 1.0 + i * 2, .02}));
		if (length >= 3) {
			/* A short train that goes to the end and back. */
			const int count = std::min(4, length - 2);
			for (int i = 0; i < count; i++) this->out.moving.push_back({Mover::Way::Shuttle, {piece::TUB_COAL, track.Moved({0, 1.0 + i * 1.62, .15}), 1, this->works.goods, {1, 1, 1}}, .8, length * 2.0 - count * 1.62 - .4, 0, 0});
		}
	}

	const WorksPart *Nearest(const WorksPart &p, Part kind) const
	{
		const WorksPart *best = nullptr;
		for (const WorksPart &o : this->works.parts) if (o.kind == kind && &o != &p && (best == nullptr || Len(o.at - p.at) < Len(best->at - p.at))) best = &o;
		return best;
	}

	void Belt(const WorksPart &p)
	{
		Frame f = FrameOf(p);
		const WorksPart *hall = this->Nearest(p, Part::Hall);
		/* Along y, up to the hall. */
		f = f.Turned(hall != nullptr && Dot(hall->at - f.o, f.x) < 0 ? Pi / 2 : -Pi / 2);
		const double low = -.55, high = p.height - 4.2, run = p.width - 3.4, slope = std::atan2(high - low, run), length = std::sqrt(run * run + (high - low) * (high - low));
		const Frame start = f.Moved({0, -p.width / 2 + .2, low}), way = start.Rolled(slope);
		const int bays = std::max(1, static_cast<int>(std::lround(length / 4)));
		const double wide = length / bays;
		for (int i = 0; i < bays; i++) this->Add(piece::CONVEYOR, way.Moved({0, (i + .5) * wide, 0}), this->c.steel, {1, wide / 4, 1});
		const Frame head = start.Moved({0, run + 1.2, high - low});
		this->Add(piece::CONVEYOR_HEAD, head, this->c.steel);
		this->Lamp(head, {0, 0, 1.9}, 6);
		auto stand = [&](double y, double top) {
			if (top < 1.5) return;
			const int parts = std::max(1, static_cast<int>(std::lround(top / 3)));
			for (int i = 0; i < parts; i++) this->Add(piece::TRESTLE, start.Moved({0, y, -low + i * top / parts}), this->c.steel, {1, 1, top / parts / 3});
		};
		for (double y = run * .36; y < run - 1; y += std::max(3.2, run * .3)) stand(y, low + y * std::tan(slope) - .12);
		for (double y : {run + .1, run + 2.3}) stand(y, high - .22);
		const int loads = std::max(1, static_cast<int>(length / 2.3));
		for (int i = 0; i < loads; i++) this->out.moving.push_back({Mover::Way::Slide, {piece::BELT_GOODS, way.Moved({0, 1.0, 0}), 1, this->works.goods, {1, 1, 1}}, 1.1, length - .4, i * (length - .4) / loads, 0});
		this->out.marks.push_back({Mark::Kind::Dust, head.At({0, 1.4, -2.6}), .6});
	}

	/** Tower crane, or a small one of wood. Its top turns slowly. */
	void Crane(const WorksPart &p)
	{
		const Frame f = FrameOf(p).Turned(this->r.In(-.4, .4));
		const double phase = this->r.In(0, 9);
		if (p.height < 13) {
			const double k = p.height / 9;
			this->Add(piece::DERRICK, f, this->c.steel, {1, 1, 1}, k);
			this->out.moving.push_back({Mover::Way::Swing, {piece::DERRICK_TOP, f, k, this->c.steel, {1, 1, 1}}, .035, 1.1, phase, 0});
			return;
		}
		const Style style = this->works.style;
		if (style == Style::Port && p.height >= 21) { // Lower ones have no room for the legs.
			/* On four legs, so that a train can go through below it. */
			const double k = 1.45, w = p.width / 10, legs = 9, top = 6 * k;
			const int parts = std::max(1, static_cast<int>(std::lround((p.height - legs - top) / 3)));
			const double high = (p.height - legs - top) / parts;
			const Frame square = FrameOf(p);
			this->Add(piece::PORT_LEGS, square, this->c.steel, {w, w, 1});
			for (int i = 0; i < parts; i++) this->Add(piece::CRANE_MAST, square.Moved({0, 0, legs + i * high}), this->c.steel, {1.5, 1.5, high / 3});
			this->out.moving.push_back({Mover::Way::Swing, {piece::CRANE_TOP, f.Moved({0, 0, p.height - top}), k, this->c.steel, {1, 1, 1}}, .02, 1.4, phase, 0});
			this->Lamp(square, {0, 0, 7.8}, 14);
			return;
		}
		if (style == Style::Site) {
			const double foot = 1.2, top = 5;
			const int parts = std::max(1, static_cast<int>(std::lround((p.height - foot - top) / 3)));
			const double high = (p.height - foot - top) / parts;
			this->Add(piece::CRANE_FOOT, f, this->c.steel);
			for (int i = 0; i < parts; i++) this->Add(piece::CRANE_MAST, f.Moved({0, 0, foot + i * high}), this->c.steel, {1, 1, high / 3});
			this->out.moving.push_back({Mover::Way::Swing, {piece::TOWER_JIB, f.Moved({0, 0, p.height - top}), 1, this->c.steel, {1, 1, 1}}, .012, 1.6, phase, 0});
			this->Lamp(f, {.8, 0, p.height - top + 1.6}, 8);
			return;
		}
		const double k = std::clamp(p.height / 18, .85, 1.3), foot = 1.2, top = 6 * k;
		const int parts = std::max(1, static_cast<int>(std::lround((p.height - foot - top) / 3)));
		const double high = (p.height - foot - top) / parts;
		this->Add(piece::CRANE_FOOT, f, this->c.steel);
		for (int i = 0; i < parts; i++) this->Add(piece::CRANE_MAST, f.Moved({0, 0, foot + i * high}), this->c.steel, {1, 1, high / 3});
		this->out.moving.push_back({Mover::Way::Swing, {piece::CRANE_TOP, f.Moved({0, 0, p.height - top}), k, this->c.steel, {1, 1, 1}}, .025, 1.3, phase, 0});
		this->Lamp(f, {.8, 0, p.height - top + 2.6}, 8);
	}

	void Tank(const WorksPart &p)
	{
		const Frame f = FrameOf(p);
		const int side = this->FacesY(f) ? 1 : -1;
		const bool large = p.width > 10.5;
		if (this->works.style == Style::Jam) { this->Add(piece::JAM_JAR, f.Turned(this->FacesY(f) ? Pi / 2 : -Pi / 2), this->jars++ % 2 == 0 ? Rgb(0x7A3FA8) : Rgb(0xC9304F), {p.width / 9, p.width / 9, p.height / 12}); this->Lamp(f, {0, 0, p.height * .5}, 6); return; }
		const double wide = large ? 12 : 8;
		const V3 pale = Mix(Rgb(0x8FC4D6), Rgb(0xF4F6F0), static_cast<double>(this->works.seed % 5) / 5); // Water, not oil.
		this->Add(large ? piece::TANK : piece::TANK_SMALL, f.Turned(side * Pi / 2), this->works.style == Style::Oil ? Rgb(0xF1EADA) : this->works.style == Style::Paint ? Bright(this->tanks++ * 3 + static_cast<int>(this->works.seed % 8)) : this->works.style == Style::Spring && this->Varied() ? pale : this->c.second, {p.width / wide, p.width / wide, p.height / 9});
	}

	void Pump(const WorksPart &p)
	{
		if (p.width < 8) { this->Pump(FrameOf(p), std::clamp(p.height / 9, .62, 1.0)); return; }
		const Frame f = FrameOf(p);
		const double k = p.height / 8, phase = this->r.Unit(), speed = this->r.In(.13, .17);
		this->Add(piece::PUMPJACK, f, this->c.steel, {1, 1, 1}, k);
		this->out.moving.push_back({Mover::Way::Sway, {piece::PUMPJACK_BEAM, f.Moved(V3{.3, 0, 5.7} * k), k, this->c.steel, {1, 1, 1}}, speed, .26, phase, 0});
		this->out.moving.push_back({Mover::Way::Turn, {piece::PUMPJACK_CRANK, f.Moved(V3{-2.8, 0, 2.3} * k).Turned(Pi / 2), k, this->c.steel, {1, 1, 1}}, 2 * Pi * speed, 0, phase * 2 * Pi, 0});
	}

	void Tower(const WorksPart &p)
	{
		Frame f = FrameOf(p);
		if (this->works.style == Style::Steel) {
			if (const WorksPart *hall = this->Nearest(p, Part::Hall)) { const V3 d = hall->at - f.o; int best = 0; double most = -1e9; for (int i = 0; i < 4; i++) { const double v = Dot(d, f.Turned(i * Pi / 2).y); if (v > most) { most = v; best = i; } } f = f.Turned(best * Pi / 2); }
			const double k = p.width / 14, z = p.height / 36;
			this->Add(piece::FURNACE, f, this->c.steel, {k, k, z});
			/* Wagons that carry the ore to the top. Its rails lean. */
			const V3 low{6.6 * k, 0, 1.0 * z}, high{2.0 * k, 0, 27.6 * z}, way = Norm(high - low);
			Frame rails;
			rails.o = f.At(low);
			rails.y = f.Way(way);
			rails.x = f.y * -1.0;
			rails.z = Cross(rails.x, rails.y);
			this->out.moving.push_back({Mover::Way::Shuttle, {piece::SKIP, rails, 1, this->works.goods, {1, 1, 1}}, 1.2, Len(high - low) - 2.2, 0, 0});
			this->out.marks.push_back({Mark::Kind::Flame, f.At({0, 4.6 * k, .6}), 1.2});
			this->out.marks.push_back({Mark::Kind::Steam, f.At({0, 0, 34 * z}), .9});
			this->Lamp(f, {0, 5.5 * k, 2.5}, 16);
			this->Lamp(f, {3.4 * k, 0, 25.5 * z}, 10);
			return;
		}
		if (this->works.style == Style::Spring) {
			this->Add(piece::TOWN_TANK, f, this->c.wall, {p.width / 11, p.width / 11, p.height / 24});
			this->Lamp(f, {0, 0, p.height * .55}, 14);
			this->Lamp(f, {3.4, 0, 2.4}, 7);
			return;
		}
		if (this->works.style == Style::Kites) {
			this->Add(piece::TOY_TOWER, f.Turned(this->FacesY(f) ? Pi / 2 : -Pi / 2), this->c.steel, {p.width / 8, p.width / 8, p.height / 24});
			this->Lamp(f, {0, 0, p.height * .72}, 10);
			this->Kites(f.Moved({0, 0, p.height * .70}), 5);
			return;
		}
		if (p.width < 5.5 || this->works.style == Style::Berries) {
			this->Add(piece::WATCHTOWER, f.Turned(this->FacesY(f) ? Pi / 2 : -Pi / 2), this->c.second, {p.width / 5, p.width / 5, p.height / 11});
			this->Lamp(f, {0, 0, p.height * .8}, 10);
			return;
		}
		if (this->works.style != Style::Oil) {
			/* A tank for water on legs suits all other kinds. */
			this->Add(IsToy(this->works.style) ? piece::TOY_TOWER : piece::TOWN_TANK, f.Turned(this->FacesY(f) ? Pi / 2 : -Pi / 2), this->c.steel, IsToy(this->works.style) ? V3{p.width / 8, p.width / 8, p.height / 24} : V3{p.width / 11, p.width / 11, p.height / 24});
			this->Lamp(f, {0, 0, p.height * .55}, 12);
			return;
		}
		/* Column of steel with floors around it. */
		const double k = p.width / 7;
		const int rings = std::max(1, static_cast<int>(std::lround((p.height - 8) / 6)));
		const double high = (p.height - 8) / rings;
		this->Add(piece::COLUMN_FOOT, f, this->c.steel, {k, k, 1});
		for (int i = 0; i < rings; i++) this->Add(piece::COLUMN_RING, f.Moved({0, 0, 4 + i * high}).Turned(i % 2 == 0 ? 0 : Pi), this->c.steel, {k, k, high / 6});
		this->Add(piece::COLUMN_TOP, f.Moved({0, 0, p.height - 4}), this->c.steel, {k, k, 1});
		this->out.marks.push_back({Mark::Kind::Steam, f.At({0, 0, p.height}), .35});
		this->Lamp(f, {2.6 * k, 0, p.height - 1.6}, 10);
		/* A bridge of pipes to the next column, when nothing stands between them. */
		bool own = false;
		for (const WorksPart &q : this->works.parts) {
			if (&q == &p) { own = true; continue; }
			if (!own || (q.kind != Part::Tower && q.kind != Part::Tank)) continue;
			const V3 d{q.at.x - p.at.x, q.at.y - p.at.y, 0}, way = Norm(d);
			const double from = p.width * .34, length = Len(d) - from - q.width * (q.kind == Part::Tank ? .47 : .34);
			if (length < 2.5 || length > 30 || std::abs(q.at.z - p.at.z) > .8) continue;
			bool free = true;
			for (const WorksPart &o : this->works.parts) {
				if (&o == &p || &o == &q) continue;
				const Frame g = FrameOf(o);
				for (double s = 0; s < length; s += 1) { const V3 e = p.at + way * (from + s) - g.o; if (std::abs(Dot(e, g.x)) < o.width / 2 + 1 && std::abs(Dot(e, g.y)) < o.depth / 2 + 1) free = false; }
			}
			if (!free) continue;
			Frame line;
			line.o = p.at;
			line.y = way;
			line.x = {way.y, -way.x, 0};
			const int bays = std::max(1, static_cast<int>(std::lround(length / 4)));
			for (int i = 0; i < bays; i++) this->Add(piece::PIPES, line.Moved({0, from + (i + .5) * length / bays, 0}), this->c.steel, {1, length / bays / 4, 1});
			break;
		}
	}

	/** Chimney of a refinery, with a flame. */
	void Flare(const WorksPart &p)
	{
		const Frame f = FrameOf(p);
		const double foot = 1.2, top = 3.2;
		const int parts = std::max(1, static_cast<int>(std::lround((p.height - foot - top) / 3)));
		const double high = (p.height - foot - top) / parts;
		this->Add(piece::CRANE_FOOT, f, this->c.steel, {.9, .9, 1});
		for (int i = 0; i < parts; i++) this->Add(piece::CRANE_MAST, f.Moved({0, 0, foot + i * high}), i % 4 < 2 ? Rgb(0xF1EADA) : Rgb(0xC2422E), {.9, .9, high / 3});
		this->Add(piece::FLARE_TOP, f.Moved({0, 0, p.height - top}));
		this->out.marks.push_back({Mark::Kind::Flame, f.At({0, 0, p.height + .05}), .8});
		this->Lamp(f, {.9, 0, p.height - top}, 8);
	}

	/** Ground of planks and stones where boats are mended and nets dry. */
	void Harbour(const WorksPart &p)
	{
		const Frame f = FrameOf(p);
		this->Add(piece::BOAT, f.Moved({-p.width * .24, -p.depth * .12, 0}).Turned(.25 + this->r.Around(.1)), Rgb(0x3F7A9A));
		this->Add(piece::BOAT, f.Moved({p.width * .26, p.depth * .22, 0}).Turned(-.12 + this->r.Around(.1)), Rgb(0xC75A41), {1, 1, 1}, .85);
		for (int i = 0; i < 2; i++) this->Add(piece::NET_RACK, f.Moved({-p.width * .22 + i * 4.6, p.depth * .40, 0}));
		this->Add(piece::FISH_BOXES, f.Moved({p.width * .10, -p.depth * .28, 0}).Turned(.3));
		this->Add(piece::FISH_BOXES, f.Moved({p.width * .38, -p.depth * .30, 0}).Turned(-1.2));
		this->Add(piece::BARREL, f.Moved({p.width * .22, -p.depth * .38, 0}));
		this->Add(piece::STREET_LAMP, f.Moved({p.width * .47, p.depth * .46, 0}));
		this->Lamp(f, {p.width * .47, p.depth * .46, 3.4}, 10);
	}

	/** Pit with walls of rock on three sides. Its open side is to the middle of the industry. */
	void Pit(const WorksPart &p)
	{
		Frame f = FrameOf(p);
		if (!this->FacesY(f)) f = f.Turned(Pi);
		const double high[] = {.62, .85, 1.0, 1.12};
		auto wall = [&](const Frame &from, double length, bool rising) {
			const int bays = std::max(1, static_cast<int>(std::lround(length / 4)));
			for (int i = 0; i < bays; i++) {
				const double z = rising ? high[std::min(i, 3)] : this->r.In(.98, 1.2);
				this->Add(piece::ROCK_FACE, from.Moved({0, (i + .5) * length / bays, 0}), this->works.goods, {1, length / bays / 4, z});
			}
		};
		/* x of a face points into the pit. */
		const double w = p.width / 2, d = p.depth / 2;
		wall(f.Moved({w - 5, d * .55, 0}).Turned(Pi), d * 1.55 - 5, true);
		{ Frame g = f.Moved({-w + 5, d * .55, 0}); const double length = d * 1.55 - 5; const int bays = std::max(1, static_cast<int>(std::lround(length / 4))); for (int i = 0; i < bays; i++) this->Add(piece::ROCK_FACE, g.Moved({0, -(i + .5) * length / bays, 0}), this->works.goods, {1, length / bays / 4, high[std::min(i, 3)]}); }
		wall(f.Moved({w, -d + 5, 0}).Turned(Pi / 2), p.width, false);
		/* Cut stones in rows, and a cart track. */
		for (int i = 0; i < 9; i++) {
			const double x = (i % 3 - 1) * w * .42 + this->r.Around(1.2), y = -d * .35 + (i / 3) * d * .42 + this->r.Around(.8), turn = this->r.Around(.25);
			if (i == 4) { this->Add(piece::DERRICK, f.Moved({x, y, 0}), this->c.steel); this->out.moving.push_back({Mover::Way::Swing, {piece::DERRICK_TOP, f.Moved({x, y, 0}), 1, this->c.steel, {1, 1, 1}}, .03, 1.4, .3, 0}); continue; }
			this->Add(piece::STONES, f.Moved({x, y, 0}).Turned(turn), this->works.goods);
		}
		const Frame track = f.Moved({w * .21, -d + 7, 0});
		const int rails = static_cast<int>((p.depth - 9) / 2);
		for (int i = 0; i < rails; i++) this->Add(piece::RAILS, track.Moved({0, 1.0 + i * 2, .02}));
		for (int i = 0; i < 3; i++) this->out.moving.push_back({Mover::Way::Shuttle, {piece::TUB_COAL, track.Moved({0, 1.0 + i * 1.62, .15}), 1, this->works.goods, {1, 1, 1}}, .7, rails * 2.0 - 5.4, 0, 0});
		for (int i = 0; i < 24; i++) {
			const double x = this->r.Around(w - 7), y = this->r.In(-d + 6.5, d - 1), turn = this->r.In(0, 6), size = this->r.In(.55, .9);
			this->Add(i % 3 == 0 ? piece::ROCKS : piece::GRASS, f.Moved({x, y, 0}).Turned(turn), {1, 1, 1}, {1, 1, 1}, size);
		}
		this->out.marks.push_back({Mark::Kind::Dust, f.At({0, -d * .3, 1}), 2.5});
		this->Add(piece::STREET_LAMP, f.Moved({w * .5, d * .8, 0}));
		this->Lamp(f, {w * .5, d * .8, 3.4}, 10);
	}

	/** Open ground with wood. */
	void Woodyard(const WorksPart &p)
	{
		const Frame f = FrameOf(p);
		const bool saw = this->works.style == Style::Sawmill;
		if (saw) {
			/* Stacks of planks that dry in the wind, with a lane for the cart. */
			const int nx = std::max(2, static_cast<int>(p.width / 5.2)), ny = std::max(2, static_cast<int>(p.depth / 3.4));
			for (int i = 0; i < nx; i++) for (int k = 0; k < ny; k++) {
				const double turn = this->r.Around(.05), z = this->r.In(.55, 1.25);
				if (k == ny / 2 || this->r.Chance(.12)) continue;
				this->Add(piece::PLANKS, f.Moved({(i + .5 - nx / 2.0) * p.width / nx, (k + .5 - ny / 2.0) * p.depth / ny, 0}).Turned(turn), {1, 1, 1}, {1, 1, z});
			}
			this->Add(piece::TIMBER_CART, f.Moved({p.width * .22, (ny / 2 + .5 - ny / 2.0) * p.depth / ny, 0}).Turned(.1));
		} else {
			this->Add(piece::SAW_BENCH, f.Moved({-p.width * .18, p.depth * .12, 0}).Turned(.3));
			this->Add(piece::TIMBER_CART, f.Moved({p.width * .24, -p.depth * .16, 0}).Turned(2.8));
			this->Add(piece::LOG_STACK, f.Moved({p.width * .16, p.depth * .34, 0}), {1, 1, 1}, {.6, .55, .6});
			for (int i = 0; i < 7; i++) {
				const double x = this->r.Around(p.width * .46), y = this->r.Around(p.depth * .44), turn = this->r.In(0, 6);
				if (this->Free(f.At({x, y, 0}), .8, &p)) this->Add(i < 4 ? piece::STUMP : piece::FERN, f.Moved({x, y, 0}).Turned(turn));
			}
		}
		this->Add(piece::STREET_LAMP, f.Moved({p.width * .47, p.depth * .46, 0}));
		this->Lamp(f, {p.width * .47, p.depth * .46, 3.4}, 10);
	}

	/** Logs roll into the end of a hall, one after the other. */
	void Rollers(const WorksPart &p)
	{
		const Frame f = FrameOf(p);
		int best = 0, most = 0;
		for (int side : {1, -1}) {
			const Frame way = f.Turned(side > 0 ? 0 : Pi).Moved({p.width / 2, 0, 0}); // x away from the hall.
			int n = 0;
			while (n < 4 && this->Free(way.At({2 + n * 4.0, 0, 0}), 2, &p)) n++;
			if (n > most) { most = n; best = side; }
		}
		if (most == 0) return;
		const Frame in = f.Turned(best > 0 ? 0 : Pi).Moved({p.width / 2 + most * 4.0, 0, 0}).Turned(Pi / 2); // y to the hall.
		for (int i = 0; i < most; i++) this->Add(piece::ROLLERS, in.Moved({0, 2 + i * 4.0, 0}), this->c.steel);
		const double range = most * 4.0 + 1;
		for (int i = 0; i < most; i++) { const double size = this->r.In(.8, 1.1); this->out.moving.push_back({Mover::Way::Slide, {piece::LOG, in.Moved({0, 1.6, .98}), 1, {1, 1, 1}, {size, .8, size}}, .45, range, i * range / most, i == 0 ? 0 : 1 + i * 20}); }
		this->out.marks.push_back({Mark::Kind::Dust, in.At({0, most * 4.0 - .5, 1.6}), .8});
	}

	bool Wood() const { return this->works.style == Style::Forest || this->works.style == Style::Sawmill; }

	/** Kites on lines, high in the air. They swing around the place where they are tied. */
	void Kites(const Frame &at, int count)
	{
		for (int i = 0; i < count; i++) {
			const double turn = i * 2 * Pi / count + this->r.Around(.4), phase = this->r.In(0, 9), speed = this->r.In(.05, .09), size = this->r.In(.8, 1.1);
			this->out.moving.push_back({Mover::Way::Swing, {piece::KITE, at.Turned(turn), size, Bright(this->r.Below(8)), {1, 1, 1}}, speed, .35, phase, 1 + i * 18});
		}
	}

	void ToyMill(const WorksPart &p)
	{
		const Frame f = FrameOf(p).Turned(this->FacesY(FrameOf(p)) ? Pi / 2 : -Pi / 2);
		if (this->works.style == Style::Breeze) {
			const double k = p.width / 14, z = p.height / 38;
			this->Add(piece::BREEZE_BODY, f, this->c.wall, {k, k, z});
			this->out.moving.push_back({Mover::Way::Turn, {piece::PINWHEEL, f.Moved({2.3 * k, 0, 30 * z}), k, {1, 1, 1}, {1, 1, 1}}, .55, 0, 0, 0});
			this->Lamp(f, {3 * k, 0, 3}, 12);
			this->Kites(f.Moved({0, 0, 21 * z}), 3);
			return;
		}
		if (!IsToy(this->works.style)) { this->Pump(FrameOf(p), std::clamp(p.height / 10.4, .62, 1.5)); return; }
		const double k = p.width / 8, z = p.height / 16;
		this->Add(piece::TOY_MILL, f, this->c.second, {k, k, z});
		this->out.moving.push_back({Mover::Way::Turn, {piece::TOY_SAILS, f.Moved({2.35 * k, 0, 11.2 * z}), k, this->c.steel, {1, 1, 1}}, .8, 0, .3, 0});
		this->Lamp(f, {3 * k, 0, 2.6}, 8);
	}

	void ToyYard(const WorksPart &p, const Frame &f)
	{
		const Style style = this->works.style;
		if (style == Style::Berries) {
			for (int i = 0; i < 4; i++) for (int k = 0; k < 3; k++) { const double turn = this->r.In(0, 6), size = this->r.In(.9, 1.1); this->Add(piece::MOONBERRY, f.Moved({(i - 1.5) * p.width * .25, (k - 1) * p.depth * .32, 0}).Turned(turn), {1, 1, 1}, {1, 1, 1}, size); }
			this->Lamp(f, {0, 0, .8}, 7);
			const Frame pump = f.Moved({p.width / 2 + 2.4, 0, 0});
			if (this->Free(pump.o, 1.6, &p)) this->Pump(pump);
			return;
		}
		this->Kites(f.Moved({0, 0, .5}), 3);
		this->Add(piece::CRATES, f.Moved({-p.width * .3, p.depth * .2, .05}));
		this->Add(piece::BENCH, f.Moved({p.width * .3, -p.depth * .3, .05}).Turned(1.6));
		this->Add(piece::STREET_LAMP, f.Moved({p.width * .47, p.depth * .46, .03}));
		this->Lamp(f, {p.width * .47, p.depth * .46, 3.4}, 10);
	}

	/** A large bear beside the front of a hall. It nods when the industry works. */
	void Bear(const WorksPart &p)
	{
		const Frame f = FrameOf(p), wall = f.Turned(this->FacesY(f) ? Pi / 2 : -Pi / 2);
		for (double y : {p.width * .32, -p.width * .32, 0.0}) {
			const Frame at = wall.Moved({p.depth / 2 + 2.6, y, 0});
			if (!this->Free(at.o, 1.8, &p)) continue;
			this->Add(piece::BEAR, at, Rgb(0xB97B48));
			this->out.moving.push_back({Mover::Way::Sway, {piece::BEAR_HEAD, at.Moved({0, 0, 3.05}), 1, Rgb(0xB97B48), {1, 1, 1}}, .10, .12, 0, 0});
			return;
		}
	}

	/** Water in a ring of stones. Mines wash what they find in it, with a wheel that turns. */
	void Pond(const WorksPart &p)
	{
		const Frame f = FrameOf(p);
		if (this->works.style == Style::Paint) { this->Add(piece::PAINT_POND, f.Turned(this->r.Chance(.5) ? Pi : 0), Bright(this->ponds++ * 3 + static_cast<int>(this->works.seed % 8)), {p.width / 14, p.depth / 10, 1}); const Frame lamp = f.Moved({p.width * .30, p.depth * .60, 0}); if (this->Free(lamp.o, .6, &p)) { this->Add(piece::STREET_LAMP, lamp); this->Lamp(lamp, {0, 0, 3.4}, 10); } return; }
		this->Add(piece::POND, f, Rgb(0x4F93A6), {p.width / 14, p.depth / 10, 1});
		const Frame wheel = f.Moved({-p.width * .20, 0, 0});
		this->Add(piece::WHEEL_STAND, wheel, this->c.steel);
		this->out.moving.push_back({Mover::Way::Turn, {piece::WATER_WHEEL, wheel.Moved({0, .4, 2.55}), 1, this->c.steel, {1, 1, 1}}, .7, 0, 0, 0});
	}

	/** Yards of the warm farms. */
	void Warm(const WorksPart &p, const Frame &f)
	{
		const bool fruit = this->works.style == Style::Fruit;
		if (fruit) {
			for (int i = 0; i < 3; i++) { const double turn = this->r.Around(.2); this->Add(piece::FRUIT_BOXES, f.Moved({(i - 1) * p.width * .30, p.depth * .24, 0}).Turned(turn)); }
			this->Add(piece::CART, f.Moved({p.width * .12, -p.depth * .18, 0}).Turned(.4));
			for (double k : {-1.0, 1.0}) this->Add(piece::CITRUS, f.Moved({k * p.width * .40, -p.depth * .30, 0}));
		} else {
			for (int i = 0; i < 6; i++) { const double turn = this->r.In(0, 6), size = this->r.In(.85, 1.05); this->Add(piece::RUBBER_TREE, f.Moved({(i % 3 - 1) * p.width * .34, (i / 3 - .5) * p.depth * .62, 0}).Turned(turn), {1, 1, 1}, {1, 1, 1}, size); }
			for (int i = 0; i < 2; i++) this->Add(piece::RUBBER_SHEETS, f.Moved({(i - .5) * p.width * .46, 0, 0}));
		}
		this->Add(piece::STREET_LAMP, f.Moved({p.width * .47, p.depth * .46, 0}));
		this->Lamp(f, {p.width * .47, p.depth * .46, 3.4}, 10);
		for (double k : {-1.0, 1.0}) { const Frame pump = f.Moved({k * (p.width / 2 + 2.4), 0, 0}); if (this->Free(pump.o, 1.6, &p)) { this->Pump(pump); break; } }
	}

	/** Things on the stones of a port, a printer or a building yard, in rows with lanes between them. */
	bool Goods(const WorksPart &p, const Frame &f)
	{
		const Style style = this->works.style;
		if (style == Style::Site) {
			this->Add(piece::HOUSE_FRAME, f.Moved({-p.width * .18, p.depth * .12, 0}).Turned(this->FacesY(f) ? 0 : Pi), this->c.wall);
			this->Add(piece::MIXER, f.Moved({p.width * .10, -p.depth * .26, 0}).Turned(.6), this->c.steel);
			this->Add(piece::PLANKS, f.Moved({p.width * .30, p.depth * .30, 0}).Turned(.1), {1, 1, 1}, {1, 1, .7});
			this->Add(piece::PLANKS, f.Moved({p.width * .30, p.depth * .10, 0}), {1, 1, 1}, {1, 1, .5});
			this->Add(piece::STONES, f.Moved({p.width * .32, -p.depth * .16, 0}).Turned(.2), this->works.goods);
			this->Add(piece::STONES, f.Moved({-p.width * .30, -p.depth * .36, 0}).Turned(-.1), this->works.goods);
			this->Add(piece::STEEL_STACK, f.Moved({-p.width * .02, -p.depth * .42, 0}));
			this->Lamp(f, {-p.width * .18, p.depth * .12, 3.5}, 9);
			return true;
		}
		if (style != Style::Port && style != Style::Paper) return false;
		const int nx = std::max(2, static_cast<int>(p.width / 6)), ny = std::max(1, static_cast<int>(p.depth / 5));
		for (int i = 0; i < nx; i++) for (int k = 0; k < ny; k++) {
			const double turn = this->r.Around(.06), high = this->r.In(.75, 1.15);
			const int pick = this->r.Below(6);
			if (k == ny / 2 && ny > 2) continue; // A lane.
			const Frame at = f.Moved({(i + .5 - nx / 2.0) * p.width / nx, (k + .5 - ny / 2.0) * p.depth / ny, .05}).Turned(turn);
			if (style == Style::Paper) { if (pick < 5) this->Add(piece::PAPER_ROLLS, at); else this->Add(piece::CRATES, at); }
			else if (pick < 3) this->Add(piece::CARGO, at, Rgb(pick == 0 ? 0x5F8A6A : pick == 1 ? 0xB98458 : 0x5F7FA0), {1, 1, high}); else if (pick == 3) this->Add(piece::STEEL_STACK, at); else if (pick == 4) this->Add(piece::SACKS, at); else this->Add(piece::BARREL, at);
		}
		if (style == Style::Port) for (int i = 0; i < 5; i++) this->Add(piece::BOLLARD, f.Moved({(i - 2) * p.width * .22, (this->FacesY(f) ? -1 : 1) * (p.depth / 2 - .7), .05}));
		return true;
	}

	/** Hall of stone behind a row of columns. */
	void House(const WorksPart &p)
	{
		constexpr double DEEP = 3.2;
		Frame f = FrameOf(p);
		/* The town lies on the side of -y, as the rules turn it. */
		WorksPart hall = p;
		hall.depth = p.depth - DEEP;
		hall.at = f.At({0, DEEP / 2, 0});
		hall.kind = Part::Office;
		this->Hall(hall, Walls::Brick, this->c.wall, this->c.cover, false, true);
		const Frame front = f.Turned(-Pi / 2).Moved({p.depth / 2 - DEEP, 0, 0});
		this->Add(piece::BANK_FRONT, front, this->c.wall, {1, p.width / 20, 1});
		this->Lamp(front, {2.6, 0, 3.4}, 12);
		this->Lamp(front, {3.3, 4.6 * p.width / 20, 2.6}, 8);
		this->Lamp(front, {3.3, -4.6 * p.width / 20, 2.6}, 8);
	}

	void Yard(const WorksPart &p)
	{
		const Frame f = FrameOf(p);
		if (this->works.style == Style::Quarry) { this->Pit(p); return; }
		if (this->Wood()) { this->Woodyard(p); return; }
		if (this->works.style == Style::Fishing) { this->Harbour(p); return; }
		if (this->works.style == Style::Berries) { this->ToyYard(p, f); return; }
		if (this->works.style == Style::Fruit || this->works.style == Style::Rubber) { this->Warm(p, f); return; }
		if (this->works.style == Style::Farm) { this->Paddock(p, f); return; }
		const int nx = std::max(1, static_cast<int>(std::lround(p.width / 2))), ny = std::max(1, static_cast<int>(std::lround(p.depth / 2)));
		const V3 size{p.width / nx / 2, p.depth / ny / 2, 1};
		if (this->works.style == Style::Site) { this->Goods(p, f); return; }
		if (this->Varied() && this->r.Chance(.5)) this->Ground(p); else for (int i = 0; i < nx; i++) for (int k = 0; k < ny; k++) this->Add(piece::PAVING, f.Moved({(i + .5) * size.x * 2 - p.width / 2, (k + .5) * size.y * 2 - p.depth / 2, .03}), {1, 1, 1}, size);
		if (IsToy(this->works.style)) { this->ToyYard(p, f); return; }
		if (this->Goods(p, f)) { this->Add(piece::STREET_LAMP, f.Moved({p.width * .47, p.depth * .46, .03})); this->Lamp(f, {p.width * .47, p.depth * .46, 3.4}, 10); return; }
		const double a = this->r.In(-.5, .5), b = this->r.In(-.4, .4);
		if (this->Varied()) { this->Scatter(p, f); return; }
		if (this->works.style == Style::Food) this->out.moving.push_back({Mover::Way::Swing, {piece::GIANT_CAN, f.Moved({-p.width * .02, p.depth * .18, .03}).Turned(this->FacesY(f) ? Pi / 2 : -Pi / 2), 1, this->c.steel, {1, 1, 1}}, .012, Pi, 0, 0}); // A sign that turns.
		if (this->works.style == Style::Factory) this->Add(piece::STEEL_STACK, f.Moved({-p.width * .05, p.depth * .15, .05}).Turned(.1));
		this->Add(this->works.style == Style::Mill ? piece::CART : piece::CRATES, f.Moved({p.width * .18, -.4, .06}).Turned(1.2 + a));
		this->Add(piece::SACKS, f.Moved({-p.width * .30, p.depth * .20, .06}).Turned(b));
		this->Add(piece::BARREL, f.Moved({-p.width * .36, -p.depth * .32, .06}));
		this->Add(piece::STREET_LAMP, f.Moved({p.width * .42, p.depth * .40, .03}));
		this->Lamp(f, {p.width * .42, p.depth * .40, 3.4}, 10);
	}

	/** A cow on its feet: one that lies there looks from above, and above all from behind, as if it had fallen. Cows are only outside when the farm works. */
	void Cow(const Frame &at, int least)
	{
		const V3 coat = Rgb(COWS[(this->works.seed / 3 + (this->r.Chance(.25) ? 1 : 0)) % 4]);
		const double phase = this->r.In(0, 50), size = this->r.In(.92, 1.06);
		this->out.moving.push_back({Mover::Way::Swing, {piece::COW, at, size, coat, {1, 1, 1}}, 0, 0, phase, least});
	}

	void Paddock(const WorksPart &p, const Frame &f)
	{
		/* A fence with a gate on the side of the farm. */
		const bool front = this->FacesY(f);
		int fence = piece::FENCE;
		V3 paint{1, 1, 1};
		if (this->Varied()) { const double pick = this->r.Unit(); if (this->Dry()) { fence = piece::MUD_WALL; paint = this->clay; } else if (pick < .25) fence = piece::HEDGE; else if (pick < .45) { fence = piece::PICKETS; paint = Rgb(0xFBF7EA); } else if (pick < .6 && this->works.clime == Clime::Mild) fence = piece::GARDEN_WALL; }
		for (int side = 0; side < 4; side++) {
			const bool along = side % 2 == 1;
			const double length = along ? p.width : p.depth, off = (along ? p.depth : p.width) / 2 - .1;
			const int parts = std::max(2, static_cast<int>(std::lround(length / 3)));
			const Frame wall = f.Turned(side * Pi / 2).Moved({off, 0, 0});
			if (fence != piece::FENCE) {
				const bool open = along && (side == 1) == front;
				if (open) { FenceLine(this->out.still, wall, {0, -length / 2, 0}, {0, -1.6, 0}, fence, paint, {}); FenceLine(this->out.still, wall, {0, 1.6, 0}, {0, length / 2, 0}, fence, paint, {}); }
				else FenceLine(this->out.still, wall, {0, -length / 2, 0}, {0, length / 2, 0}, fence, paint, {});
				continue;
			}
			for (int i = 0; i < parts; i++) {
				if (along && (side == 1) == front && i == parts / 2) continue;
				if (fence == piece::FENCE) this->Add(piece::FENCE, wall.Moved({0, (i + .5 - parts / 2.0) * length / parts, 0}), {1, 1, 1}, {1, length / parts / 3, 1});
			}
		}
		this->Add(piece::TROUGH, f.Moved({-p.width * .34, front ? -p.depth * .34 : p.depth * .34, 0}).Turned(Pi / 2));
		this->Add(piece::HAY, f.Moved({p.width * .33, front ? -p.depth * .32 : p.depth * .32, 0}).Turned(this->r.Around(.3)));
		const Frame pump = f.Moved({-p.width * .5 - 2.8, front ? -p.depth * .3 : p.depth * .3, 0}); // Its legs reach 1.7 m, and a path's width of grass stays between them and the fence.
		if (this->Free(pump.o, 1.6, &p)) this->Pump(pump);
		const int kind = !this->Varied() ? 0 : this->r.Below(3); // Cows, sheep or pigs.
		if (kind > 0) this->Flock(p, f, kind == 2); else for (int i = 0; i < 6; i++) {
			const double x = (-.36 + (i % 3) * .33) * p.width + this->r.Around(.9), y = (i / 3 - .5) * p.depth * .30 + this->r.Around(.7), turn = this->r.In(0, 2 * Pi);
			this->Cow(f.Moved({x, y, 0}).Turned(turn), 1 + i * 14);
		}
		for (int i = 0; i < (this->Varied() ? this->Dry() ? 12 : 34 : 60); i++) {
			const double x = this->r.Around(p.width * .47), y = this->r.Around(p.depth * .47), turn = this->r.In(0, 6);
			this->Add(i % 5 == 0 ? piece::MEADOW : piece::GRASS, f.Moved({x, y, 0}).Turned(turn), {1, 1, 1}, {1, 1, 1}, .62);
		}
	}

	void Pump(const Frame &f, double size = 1)
	{
		const double turn = this->r.In(-.6, .6);
		const Frame at = f.Turned(turn);
		this->Add(piece::WIND_PUMP, at, this->c.steel, {1, 1, 1}, size);
		this->out.moving.push_back({Mover::Way::Turn, {piece::WIND_WHEEL, at.Moved(V3{.50, 0, 9} * size), size, this->c.steel, {1, 1, 1}}, 2.2, 0, 0, 0});
	}

	void Silo(const WorksPart &p)
	{
		const Frame f = FrameOf(p).Turned(this->FacesY(FrameOf(p)) ? Pi / 2 : -Pi / 2);
		const double k = p.width / 6.2, top = 2.7 * k;
		const int rings = std::max(1, static_cast<int>(std::lround((p.height - top) / SILO_HIGH)));
		const double high = (p.height - top) / rings;
		this->Add(piece::SILO, f.Moved({0, 0, -1.4}), this->c.second, {k * 1.02, k * 1.02, .5});
		for (int i = 0; i < rings; i++) this->Add(piece::SILO, f.Moved({0, 0, i * high}), this->c.second, {k, k, high / SILO_HIGH});
		this->Add(piece::SILO_TOP, f.Moved({0, 0, rings * high}), this->c.steel, {k, k, k});
	}

	void Farmhouse(const WorksPart &p)
	{
		const Frame f = FrameOf(p);
		if (this->Dry()) {
			TownArt art;
			art.kind = Town::Farmhouse; art.seed = this->works.seed ^ 0x51; art.width = p.width; art.depth = p.depth; art.floors = p.height > 6.4 ? 2 : 1; art.clime = Clime::Hot;
			art.frame = f.Turned(this->FacesY(f) ? Pi / 2 : -Pi / 2);
			const TownLook house = BuildAdobe(art);
			this->out.still.insert(this->out.still.end(), house.still.begin(), house.still.end());
			this->out.moving.insert(this->out.moving.end(), house.moving.begin(), house.moving.end());
			this->Lamp(art.frame, {p.depth / 2 + .3, 0, 2.4}, 8);
			return;
		}
		Site site;
		site.body = Body::Cottage;
		site.seed = this->works.seed ^ 0x51;
		if (this->Varied()) {
			constexpr Body MILD[] = {Body::Cottage, Body::Gable, Body::Merchant, Body::Cottage}, NORTH[] = {Body::Cabin, Body::Loft, Body::Lodge};
			site.body = this->works.clime == Clime::Cold ? NORTH[this->r.Below(3)] : MILD[this->r.Below(4)];
			site.varied = true; site.town = this->works.seed + 1;
		}
		site.frame = f.Turned(this->FacesY(f) ? Pi / 2 : -Pi / 2);
		site.front = 0;
		for (const Placement &q : BuildHouse(site)) this->out.still.push_back(q);
		this->Lamp(site.frame, {3.9, .9, 2.2}, 8);
		if (site.body == Body::Cottage) this->out.marks.push_back({Mark::Kind::Smoke, site.frame.At({-.7, 3.9, 8.0}), .18});
		else for (const Placement &q : this->out.still) if (q.piece >= piece::CHIMNEY && q.piece < piece::CHIMNEY + CHIMNEYS && Len(q.frame.o - p.at) < 12) { this->out.marks.push_back({Mark::Kind::Smoke, q.frame.At({0, 0, 1.7}), .18}); break; }
	}

	void Draw(const WorksPart &p)
	{
		const V3 dark = this->c.wall * .93;
		const Style style = this->works.style;
		if (p.kind == Part::Headframe || p.kind == Part::Heap || p.kind == Part::Crane || p.kind == Part::Pump || p.kind == Part::Tank || p.kind == Part::Tower || p.kind == Part::Pond || p.kind == Part::Windmill || (p.kind == Part::Yard && (this->Wood() || style == Style::Quarry || style == Style::Fishing || style == Style::Site || style == Style::Fruit || style == Style::Rubber || style == Style::Berries))) this->Ground(p);
		if (this->Modern(p)) { this->Plant(p); return; }
		switch (p.kind) {
			case Part::Hall: this->Shaped(p, this->c.hall, this->c.wall, this->c.cover, style != Style::Mill, style == Style::Power || style == Style::Mine || style == Style::Ore || style == Style::Steel); if (style == Style::Sawmill) this->Rollers(p); if (style == Style::Plush && !this->bear) { this->bear = true; this->Bear(p); } break;
			case Part::Barn: this->Shaped(p, this->c.hall == Walls::Log ? Walls::Log : Walls::Wood, this->c.wall, this->c.cover, false, false); break;
			case Part::Shed: this->Shaped(p, this->c.shed, this->c.shed != Walls::Brick ? this->c.second : this->c.wall, this->c.cover, false, false); break;
			case Part::Office: if (style == Style::Bank) this->House(p); else if (style == Style::Farm || style == Style::Fruit) this->Farmhouse(p); else this->Shaped(p, IsToy(style) ? Walls::Wood : Walls::Brick, IsToy(style) ? this->c.second : this->c.wall, this->c.cover, false, false); break;
			case Part::Silo: this->Silo(p); break;
			case Part::Chimney: if (style == Style::Oil) this->Flare(p); else this->Chimney(p, dark); break;
			case Part::Tower: this->Tower(p); break;
			case Part::Cooler: {
				const Frame f = FrameOf(p);
				this->Add(piece::COOLER, f, {1, 1, 1}, {p.width / 28, p.width / 28, p.height / COOLER_HIGH});
				this->out.marks.push_back({Mark::Kind::Steam, f.At({0, 0, p.height - 1}), 8 * p.width / 28});
				break;
			}
			case Part::Headframe: this->Headframe(p); break;
			case Part::Belt: this->Belt(p); break;
			case Part::Tank: this->Tank(p); break;
			case Part::Pump: this->Pump(p); break;
			case Part::Crane: this->Crane(p); break;
			case Part::Pond: this->Pond(p); break;
			case Part::Windmill: this->ToyMill(p); break;
			case Part::Heap: if (style == Style::Buttons) this->Add(piece::BUTTONS, FrameOf(p), {1, 1, 1}, {p.width / 14, p.depth / 13, p.height / 7}); else if (style == Style::Yarn) this->Add(piece::YARN_BALL, FrameOf(p), Bright(this->ponds++ * 3 + static_cast<int>(this->works.seed % 8)), {p.width / 9, p.depth / 9, p.height / 7}); else if (this->Wood() || style == Style::Paper) this->Add(piece::LOG_STACK, FrameOf(p), {1, 1, 1}, {p.width / 12, p.depth / 6, p.height / 3}); else this->Add(piece::HEAP, FrameOf(p), this->works.goods, {p.width / 18, p.depth / 18, p.height / 7}); break;
			case Part::Yard: this->Yard(p); break;
			default: break; // The other parts come with the other industries.
		}
	}

	void Run()
	{
		for (const WorksPart &p : this->works.parts) this->Draw(p);
		if (this->works.style == Style::Farm || this->works.style == Style::Fruit) this->Hens();
		if (this->Varied()) { if (this->works.ways) this->Ways(); this->Surroundings(); this->Around(); }
	}

	/** Only the newest part. Its dice and colours don't depend on what else there is. */
	void RunLater()
	{
		const WorksPart &p = this->works.parts.back();
		const int n = static_cast<int>(this->works.parts.size());
		this->r = Random(this->works.seed * 2 + 11 + n * 7919);
		this->ponds = this->tanks = this->jars = n;
		if (p.built >= 1) this->Draw(p); else this->Rise(p);
	}

	/** A part that is being built: buildings behind a scaffold, high round things in rings, and worn ground for the rest. */
	void Rise(const WorksPart &p)
	{
		const int stage = WorksStage(p.built);
		const bool house = p.kind == Part::Hall || p.kind == Part::Barn || p.kind == Part::Shed || p.kind == Part::Office;
		const bool high = p.kind == Part::Chimney || p.kind == Part::Silo || p.kind == Part::Tank || p.kind == Part::Cooler || p.kind == Part::Tower;
		if (!house && !high) {
			this->Ground(p);
			if (stage < 3) return;
		}
		const Frame f = FrameOf(p);
		BuildSiteArt site;
		site.frame = f.Turned(this->FacesY(f) ? Pi / 2 : -Pi / 2);
		site.width = std::max(p.width, 4.0); site.depth = std::max(p.depth, 4.0); site.height = std::clamp(p.height, 3.0, house ? 30.0 : 6.0);
		site.floors = std::max(1, static_cast<int>(site.height / 4.2)); site.pitched = house && p.width < 30;
		site.back = 2.4; site.side = 1.6; site.front = 3;
		site.wall = this->c.wall; site.year = this->works.year; site.seed = this->works.seed + this->works.parts.size();
		site.step = stage < 3 || !house ? BuildSiteArt::Step::Ground : stage < 6 ? BuildSiteArt::Step::Frame : BuildSiteArt::Step::Scaffolding;
		site.part = (std::min(stage, high ? 2 : stage) % 3 + .5) / 3;
		if (this->works.ground) site.ground = [this, g = site.frame](double x, double y) { const V3 q = g.At({x, y, 0}); return std::clamp(this->works.ground(q.x, q.y) - g.o.z, -1.5, .4); };
		const SiteLook look = BuildSite(site);
		this->out.still.insert(this->out.still.end(), look.still.begin(), look.still.end());
		this->out.moving.insert(this->out.moving.end(), look.moving.begin(), look.moving.end());
		this->out.marks.insert(this->out.marks.end(), look.marks.begin(), look.marks.end());
		if (stage < (house ? 6 : 3)) return;
		/* The walls are there, or the lowest rings. Nothing moves or smokes yet. */
		WorksLook before; std::swap(before, this->out);
		WorksPart part = p;
		if (high) part.height = std::max(std::min(p.height, p.width * 1.1), p.height * (stage < 6 ? .45 : .75));
		this->Draw(part);
		before.still.insert(before.still.end(), this->out.still.begin(), this->out.still.end());
		std::swap(before, this->out);
	}

	void Hens()
	{
		for (const WorksPart &p : this->works.parts) {
			if (p.kind != Part::Shed) continue;
			const Frame f = FrameOf(p).Turned(this->FacesY(FrameOf(p)) ? Pi / 2 : -Pi / 2);
			for (int i = 0; i < 9; i++) {
				const double x = p.depth / 2 + this->r.In(1.2, 4.5), y = this->r.Around(p.width * .5), turn = this->r.In(0, 2 * Pi), phase = this->r.In(0, 9);
				const V3 tint = Rgb(FEATHERS[this->r.Below(3)]);
				if (!this->Free(f.At({x, y, 0}), .4, &p)) continue;
				/* They pick at the ground. */
				this->out.moving.push_back({Mover::Way::Sway, {piece::HEN, f.Moved({x, y, 0}).Turned(turn), 1.15, tint, {1, 1, 1}}, 0, 0, phase, 1});
			}
		}
	}
};

} // namespace

Frame MovedAt(const Mover &m, double run)
{
	const double t = m.phase + run * m.speed;
	const Frame &f = m.part.frame;
	switch (m.way) {
		case Mover::Way::Turn: return f.Rolled(std::fmod(t, 2 * Pi));
		case Mover::Way::Slide: return m.range > 0 ? f.Moved({0, t - std::floor(t / m.range) * m.range, 0}) : f;
		case Mover::Way::Lift: case Mover::Way::Shuttle: {
			const double u = m.range > 0 ? t - std::floor(t / (2 * m.range)) * 2 * m.range : 0, far = u < m.range ? u : 2 * m.range - u;
			return f.Moved(m.way == Mover::Way::Lift ? V3{0, 0, far} : V3{0, far, 0});
		}
		case Mover::Way::Swing: return f.Turned(m.range * std::sin(2 * Pi * t));
		default: return f.Tipped(m.range * std::sin(2 * Pi * t));
	}
}

bool IsStock(int piece) { return piece == piece::COW || piece == piece::COW_LYING || piece == piece::SHEEP || piece == piece::PIG || piece == piece::HEN; }

Mover StockOf(const Placement &body) { return {Mover::Way::Swing, body, 0, 0, std::fmod(std::abs(body.frame.o.x * 12.9898 + body.frame.o.y * 78.233), 50), 0}; }

void PoseStock(const Mover &m, double seconds, std::vector<Placement> &out, std::vector<Deer> *pack)
{
	Random r(static_cast<uint64_t>(std::abs(m.phase) * 4096) * 0x9E3779B97F4A7C15ull + 57); r.Bits();
	Placement p = m.part;
	const int body = p.piece;
	const bool cow = body == piece::COW || body == piece::COW_LYING, sheep = body == piece::SHEEP, pig = body == piece::PIG;
	const double coat = r.Unit(), kind = r.Unit();
	if (p.tint.x == 1 && p.tint.y == 1 && p.tint.z == 1) p.tint = Rgb(cow ? COWS[static_cast<int>(coat * 4)] : (sheep ? WOOL : pig ? SKIN : FEATHERS)[coat < .12 ? 2 : coat < .56]);
	/* It grazes or pecks for a while and then looks up, each at its own time. */
	auto soft = [](double u) { u = std::clamp(u, 0.0, 1.0); return u * u * (3 - 2 * u); };
	auto beat = [&](double speed) { return std::sin(2 * Pi * (seconds * speed + m.phase)); };
	const bool lies = body == piece::COW_LYING;
	const double turn = r.In(18, 34), share = r.In(.5, .85), at = seconds / turn + r.Unit(), now = at - std::floor(at), down = lies ? 0 : soft(now / .06) * soft((share - now) / .06), size = p.scale;
	const Frame f = p.frame;
	if (pack) {
		Deer d;
		const double light = p.tint.x;
		d.beast = cow ? Beast::Cow : pig ? Beast::Pig : !sheep ? Beast::Hen : kind < .35 ? Beast::Goat : Beast::Sheep;
		/* The pack has a black and a brown cow; a brown, a salmon and a pink pig; a white, a grey and a brown sheep; a white and a brown goat; an orange, a white and a brown hen. */
		d.coat = cow ? light > .08 : pig ? (light > .85 ? 1 : light > .5 ? 2 : 0) : !sheep ? (light > .7 ? 1 : light > .3 ? 0 : 2) : d.beast == Beast::Goat ? light < .5 : light > .85 ? 0 : light > .5 ? 1 : 2;
		d.size = PACK_BEASTS[static_cast<int>(d.beast)].size * size; d.tint = p.tint;
		d.at = f.Moved({0, 0, lies ? .10 * size : 0}); // It lies that deep in the ground.
		d.graze = down; d.lies = lies; d.seconds = seconds + m.phase * 7;
		pack->push_back(d);
		return;
	}
	auto add = [&](int piece, const Frame &g) { p.piece = piece; p.frame = g; out.push_back(p); };
	if (body == piece::HEN) { add(body, f.Tipped(.30 * beat(.5) * (.3 + .7 * down))); return; }
	const Frame own = f.Turned(cow ? 0 : (pig ? .22 : .06) * beat(.05));
	add(body, own);
	if (sheep) add(piece::SHEEP_HEAD, own.Moved(V3{.50, 0, .76} * size).Tipped(.85 * down + .12 * beat(.10)));
	if (!cow) return;
	const double drop = lies ? -.62 : 0;
	add(piece::COW_HEAD, own.Moved((Mix(V3{.86, 0, 1.22}, V3{.84, 0, 1.06}, down) + V3{0, 0, drop}) * size).Tipped((lies ? -.05 : .05 + 1.11 * down) + .10 * beat(.09)));
	add(piece::COW_TAIL, own.Moved(V3{-.99, 0, 1.30 + drop} * size).Turned(Pi / 2).Tipped(lies ? 0 : .22 * beat(.35)));
}

void PoseMover(const Mover &m, double run, std::vector<Placement> &out)
{
	if (IsStock(m.part.piece)) { PoseStock(m, run, out); return; }
	out.push_back(m.part);
	out.back().frame = MovedAt(m, run);
}

Style StyleOf(Trade trade)
{
	switch (trade) {
		case Trade::CoalMine: case Trade::GoldMine: return Style::Mine;
		case Trade::ButtonHill: return Style::Buttons;
		case Trade::YarnMeadow: return Style::Yarn;
		case Trade::PaintSpring: return Style::Paint;
		case Trade::MoonberryGrove: return Style::Berries;
		case Trade::KiteWorks: return Style::Kites;
		case Trade::PlushWorks: return Style::Plush;
		case Trade::JamKitchen: return Style::Jam;
		case Trade::BreezeTower: return Style::Breeze;
		case Trade::GemMine: return Style::Gems;
		case Trade::FruitFarm: return Style::Fruit;
		case Trade::RubberFarm: return Style::Rubber;
		case Trade::Spring: case Trade::WaterTower: return Style::Spring;
		case Trade::IronMine: case Trade::CopperMine: return Style::Ore;
		case Trade::Quarry: return Style::Quarry;
		case Trade::Forest: return Style::Forest;
		case Trade::Sawmill: case Trade::LumberWorks: return Style::Sawmill;
		case Trade::OilWells: case Trade::Refinery: case Trade::OilRig: return Style::Oil;
		case Trade::PowerStation: return Style::Power;
		case Trade::Steelworks: case Trade::Smelter: return Style::Steel;
		case Trade::Factory: case Trade::Workshop: return Style::Factory;
		case Trade::FoodWorks: return Style::Food;
		case Trade::FishingGround: return Style::Fishing;
		case Trade::ExportPort: return Style::Port;
		case Trade::BuildingYard: return Style::Site;
		case Trade::Bank: return Style::Bank;
		case Trade::PaperWorks: case Trade::Printer: return Style::Paper;
		case Trade::Farm: return Style::Farm;
		default: return Style::Mill;
	}
}

Grow GrowOf(Trade trade) { return trade == Trade::FruitFarm ? Grow::Fruit : trade == Trade::YarnMeadow ? Grow::Yarn : Grow::Grain; }

V3 GoodsOf(Trade trade)
{
	switch (trade) {
		case Trade::CoalMine: case Trade::PowerStation: return Rgb(0x2A2B2E);
		case Trade::IronMine: case Trade::Steelworks: return Rgb(0x8E5742);
		case Trade::CopperMine: case Trade::Smelter: return Rgb(0x5E9A80);
		case Trade::Quarry: case Trade::BuildingYard: return Rgb(0xD6C8AC);
		case Trade::GoldMine: return Rgb(0xC9A45A);
		case Trade::GemMine: return Rgb(0x8C8496);
		case Trade::ButtonHill: return Rgb(0xD9634F);
		case Trade::YarnMeadow: return Rgb(0xE79AAE);
		default: return Rgb(0xC08D58);
	}
}

/** A lamp beside each open part, at the corner next to the middle of the industry, where there is room and no other lamp near. */
static void YardLamps(const WorksArt &works, WorksLook &out)
{
	const V3 middle = MiddleOf(works);
	auto frame = [](const WorksPart &p) { Frame f; f.o = p.at; return f.Turned(p.turn); };
	for (const WorksPart &p : works.parts) {
		if (p.kind != Part::Heap && p.kind != Part::Headframe && p.kind != Part::Chimney && p.kind != Part::Tank && p.kind != Part::Cooler && p.kind != Part::Pump && p.kind != Part::Crane && p.kind != Part::Silo) continue;
		if (p.built < 1) continue;
		const Frame f = frame(p);
		V3 best;
		double least = 1e9;
		for (double i : {-1.0, 1.0}) for (double k : {-1.0, 1.0}) {
			const V3 at = f.At({i * (p.width / 2 + .3), k * (p.depth / 2 + .3), 0});
			bool room = true;
			for (const WorksPart &q : works.parts) {
				if (&q == &p) continue;
				const V3 d = at - q.at;
				const Frame g = frame(q);
				if (std::abs(Dot(d, g.x)) < q.width / 2 + 1.2 && std::abs(Dot(d, g.y)) < q.depth / 2 + 1.2) room = false;
			}
			for (const Placement &q : out.still) if (Len(q.frame.o - at) < (q.piece == piece::STREET_LAMP ? 13 : 1.3)) { room = false; break; }
			if (const double d = Len(at - middle); room && d < least) { least = d; best = at; }
		}
		if (least > 1e8) continue;
		Frame lamp = f; lamp.o = best;
		out.still.push_back({piece::STREET_LAMP, lamp, 1, {1, 1, 1}, {1, 1, 1}});
		out.marks.push_back({Mark::Kind::Lamp, lamp.At({0, 0, 3.4}), 11});
	}
}

int WorksStage(double built) { return built >= 1 ? 9 : std::clamp(static_cast<int>(built * 9), 0, 8); }

WorksLook BuildWorks(const WorksArt &works)
{
	WorksArt now = works;
	size_t n = 0;
	while (n < works.parts.size() && !works.parts[n].later) n++;
	if (n == 0 && !works.parts.empty()) n = 1;
	now.parts.resize(n);
	Builder b(now);
	b.Run();
	WorksLook out = std::move(b.out);
	/* Each new part is built beside what is there, and takes the place of trees and small things. So nothing else changes when an industry grows. */
	for (; n < works.parts.size(); n++) {
		const WorksPart &p = works.parts[n];
		now.parts.push_back(p);
		auto low = [&](const Placement &q) { return q.frame.o.z < p.at.z + 1.5 && q.piece != piece::WORN; };
		std::erase_if(out.still, [&](const Placement &q) { return low(q) && Covers(p, q.frame.o, .8); });
		std::erase_if(out.moving, [&](const Mover &m) { return low(m.part) && Covers(p, m.part.frame.o, .8); });
		std::erase_if(out.crew, [&](const Crew &q) { return Covers(p, q.at.o, .8); });
		/* A way that the new part lies on goes around it from now on. */
		std::vector<V3> cut, gone;
		std::erase_if(out.ways, [&](const WorksWay &q) {
			if (p.kind == Part::Yard || std::none_of(q.line.begin(), q.line.end(), [&](V3 at) { return Covers(p, at, .5); })) return false;
			for (V3 at : {q.line.front(), q.line.back()}) if (!Covers(p, at, 1)) cut.push_back(at);
			gone.insert(gone.end(), q.line.begin(), q.line.end());
			return true;
		});
		const auto near = [](const std::vector<V3> &line, V3 at, double room) { return std::any_of(line.begin(), line.end(), [&](V3 q) { return std::hypot(q.x - at.x, q.y - at.y) < room; }); };
		std::erase_if(out.still, [&](const Placement &q) { return q.piece == piece::WORN && q.stretch.x < .6 && near(gone, q.frame.o, .6) && std::none_of(out.ways.begin(), out.ways.end(), [&](const WorksWay &w) { return near(w.line, q.frame.o, 1.2); }); });
		Builder one(now);
		one.RunLater();
		const size_t before = out.still.size();
		auto taken = [&](const Placement &q) {
			if (!low(q) || Covers(p, q.frame.o, .6)) return false;
			for (size_t i = 0; i < n; i++) if (Covers(works.parts[i], q.frame.o, .3)) return true;
			for (size_t i = 0; i < before; i++) if (out.still[i].piece != piece::WORN && Len(out.still[i].frame.o - q.frame.o) < 1.1) return true;
			return false;
		};
		for (const Placement &q : one.out.still) if (!taken(q)) out.still.push_back(q);
		for (const Mover &m : one.out.moving) if (!taken(m.part)) out.moving.push_back(m);
		out.marks.insert(out.marks.end(), one.out.marks.begin(), one.out.marks.end());
		if (works.ways && b.Varied()) {
			Builder more(now);
			more.r = Random(works.seed * 2 + 13 + n * 7919);
			more.out = std::move(out);
			more.Ways(&cut);
			out = std::move(more.out);
		}
	}
	b.out.body = {};
	for (const WorksWay &way : out.ways) b.Ribbon(way.line);
	out.body = std::move(b.out.body);
	YardLamps(works, out);
	return out;
}

/* ---- Fields. ---- */

namespace {

double GroundOf(const FieldArt &field, V3 p) { return field.ground ? field.ground(p.x, p.y) : 0; }

/** Metres from a place to the nearest side of a field, or less than 0 outside. */
double Inside(const FieldArt &field, V3 p)
{
	double least = 1e9;
	for (int k = 0; k < 4; k++) { const V3 a = field.corner[k], b = field.corner[(k + 1) % 4], d = Norm({b.x - a.x, b.y - a.y, 0}); least = std::min(least, d.x * (p.y - a.y) - d.y * (p.x - a.x)); }
	return least;
}

/** Frame that lies on the land, with x along `way`. */
Frame OnLand(const FieldArt &field, V3 p, V3 way, double size)
{
	const V3 side{-way.y, way.x, 0}, a = p + way * size, b = p - way * size, c = p + side * size, d = p - side * size;
	Frame f;
	f.o = {p.x, p.y, (GroundOf(field, a) + GroundOf(field, b) + GroundOf(field, c) + GroundOf(field, d)) / 4};
	f.x = Norm(V3{2 * size * way.x, 2 * size * way.y, GroundOf(field, a) - GroundOf(field, b)});
	const V3 y{2 * size * side.x, 2 * size * side.y, GroundOf(field, c) - GroundOf(field, d)};
	f.z = Norm(Cross(f.x, y));
	f.y = Cross(f.z, f.x);
	return f;
}

} // namespace

std::vector<Placement> BuildField(const FieldArt &field)
{
	std::vector<Placement> out;
	Random r(field.seed * 2 + 5);
	V3 middle;
	for (const V3 &c : field.corner) middle = middle + V3{c.x, c.y, 0} * .25;
	const V3 way = Norm({field.corner[1].x - field.corner[0].x, field.corner[1].y - field.corner[0].y, 0}), side{-way.y, way.x, 0};
	const int piece = field.crop == Crop::Green ? piece::CROP_GREEN : field.crop == Crop::Ripe ? piece::CROP_RIPE : field.crop == Crop::Harvested ? piece::STUBBLE : piece::FURROWS;
	if (field.grow == Grow::Fruit) {
		/* Trees in rows, with grass between them. */
		constexpr double APART = 5;
		for (int i = -13; i <= 13; i++) for (int k = -13; k <= 13; k++) {
			const double a = r.Around(.25), b = r.Around(.25), turn = r.In(0, 2 * Pi), size = r.In(.88, 1.08), more = r.Unit();
			const V3 p = middle + way * (i * APART + a) + side * (k * APART + b), q = p + way * (APART / 2);
			if (Inside(field, p) > 2.4) { Frame up; up.o = OnLand(field, p, way, .6).o; out.push_back({field.crop == Crop::Ripe ? piece::CITRUS : piece::CITRUS_GREEN, up.Turned(turn), size, {1, 1, 1}, {1, 1, 1}}); }
			if (Inside(field, q) < 1.6) continue;
			if (field.crop == Crop::Harvested && more < .16) out.push_back({piece::FRUIT_BOXES, OnLand(field, q, way, 1), 1, {1, 1, 1}, {1, 1, 1}}); else if (more < .6) out.push_back({more < .15 ? piece::MEADOW : piece::GRASS, OnLand(field, q, way, 1), 1, {1, 1, 1}, {1, 1, 1}});
		}
		return out;
	}
	constexpr int REACH = 16;
	for (int i = -REACH; i <= REACH; i++) for (int k = -REACH; k <= REACH; k++) {
		const V3 p = middle + way * (i * CROP_WIDE) + side * (k * CROP_WIDE);
		const double a = r.Unit(), b = r.Unit(), turn = r.In(0, 2 * Pi);
		if (field.crop == Crop::Meadow) {
			if (Inside(field, p) < 1.5) continue;
			for (int n = 0; n < 2; n++) {
				const V3 q = p + V3{(a - .5) * 3 + n * 1.9 - 1, (b - .5) * 3 - n * 1.7 + .8, 0};
				if (Inside(field, q) > 1) out.push_back({(i + k + n) % 3 == 0 ? piece::MEADOW : piece::GRASS, OnLand(field, q, V3{std::cos(turn), std::sin(turn), 0}, 1), 1.1, {1, 1, 1}, {1, 1, 1}});
			}
			continue;
		}
		if (field.grow == Grow::Yarn && (field.crop == Crop::Green || field.crop == Crop::Ripe)) {
			for (int n = 0; n < 4; n++) {
				const V3 q = p + way * ((n % 2 - .5) * 2) + side * ((n / 2 - .5) * 2);
				if (Inside(field, q) > 1.4) out.push_back({piece::YARN_PLANT, OnLand(field, q, n % 2 == 0 ? way : side, .5), field.crop == Crop::Ripe ? 1.1 : .75, Bright((k + 40) % 8), {1, 1, 1}});
			}
			continue;
		}
		if (Inside(field, p) < CROP_WIDE * .72) continue;
		Frame f = OnLand(field, p, way, CROP_WIDE / 2);
		if (a < .5) f = f.Turned(Pi); // The rows still meet.
		out.push_back({piece, f, 1, {1, 1, 1}, {1, 1, 1}});
		if (field.crop == Crop::Harvested && (i % 3 == 0) && k % 3 == 0) out.push_back({piece::STOOK, OnLand(field, p + way * ((b - .5) * 1.5), V3{std::cos(turn), std::sin(turn), 0}, 1), .95 + a * .15, {1, 1, 1}, {1, 1, 1}});
	}
	if (field.crop == Crop::Green || field.crop == Crop::Ripe) {
		const double turn = r.In(0, 2 * Pi), a = r.In(-12, 12), b = r.In(-8, 8);
		if (r.Chance(.5)) out.push_back({piece::SCARECROW, OnLand(field, middle + way * a + side * b, V3{std::cos(turn), std::sin(turn), 0}, 1), 1.15, {1, 1, 1}, {1, 1, 1}});
	}
	return out;
}

std::vector<Placement> BuildHedges(const FieldArt &field)
{
	std::vector<Placement> out;
	Random r(field.seed * 2 + 9);
	const int gap = r.Below(4);
	for (int k = 0; k < 4; k++) {
		const V3 a = field.corner[k], b = field.corner[(k + 1) % 4], d{b.x - a.x, b.y - a.y, 0};
		const double length = Len(d);
		const V3 way = Norm(d), out_way{way.y, -way.x, 0};
		const int count = std::max(1, static_cast<int>(length / 1.5));
		int covered = 0; // So many more places have their hedge already.
		for (int i = 0; i < count; i++) {
			const double off = r.Around(.10), size = r.In(.95, 1.3);
			const bool open = k == gap && std::abs(i - count / 2) < 3, tree = r.Chance(.035);
			const V3 p = V3{a.x, a.y, 0} + way * ((i + .5) * length / count) + out_way * off;
			if (open) continue;
			const Frame f = OnLand(field, p, out_way, .7);
			/* Four in one where the land is straight: a quarter of the pieces for the same hedge. */
			if (covered > 0) covered--;
			else {
				const double step = length / count;
				bool straight = i + 4 <= count && !(k == gap && i < count / 2 + 3 && i + 3 > count / 2 - 3);
				auto high = [&](double n) { return GroundOf(field, V3{a.x, a.y, 0} + way * ((i + n) * step) + out_way * off); };
				for (int n = 1; n < 4 && straight; n++) straight = std::abs(high(n) - high(0) - (high(4) - high(0)) * n / 4) < .10;
				if (straight) {
					const V3 q = V3{a.x, a.y, 0} + way * ((i + 2) * step) + out_way * off;
					Frame g = OnLand(field, q, out_way, .7);
					g.o.z = (high(0) + high(4)) / 2;
					g.y = Norm(V3{way.x * 4 * step, way.y * 4 * step, high(4) - high(0)}); g.z = Norm(Cross(out_way, g.y)); g.x = Cross(g.y, g.z);
					out.push_back({piece::HEDGE_LONG, g, 1, {1, 1, 1}, {size, step / 1.5, size}});
					covered = 3;
				} else out.push_back({piece::HEDGE, f, size, {1, 1, 1}, {1, 1, 1}});
			}
			if (tree) { Frame up; up.o = f.o; const double turn = r.In(0, 2 * Pi); out.push_back({r.Chance(.6) ? piece::OAK : piece::BIRCH, up.Turned(turn), r.In(.8, 1.05), {1, 1, 1}, {1, 1, 1}}); }
		}
	}
	return out;
}

/* ---- Samples. ---- */

/** New parts for a sample, each on the nearest free ground of its site. The rules choose their own. */
static void Grow(WorksArt &w, int which, int steps, double built)
{
	struct New { Part kind; double width, depth, height; };
	struct Row { int which; double half_width, half_depth; New parts[3]; }; ///< The first two as in the rules.
	static constexpr Row ROWS[] = {
		{0, 55, 40, {{Part::Shed, 18, 9, 6}, {Part::Hall, 20, 12, 12}, {Part::Headframe, 9, 9, 21}}}, // Coal mine.
		{1, 70, 50, {{Part::Office, 16, 10, 10}, {Part::Chimney, 6, 6, 60}, {Part::Cooler, 28, 28, 42}}}, // Power station.
		{2, 42, 36, {{Part::Shed, 12, 8, 5}, {Part::Silo, 6, 6, 14}, {Part::Barn, 24, 12, 9}}}, // Farm.
		{3, 38, 28, {{Part::Silo, 7, 7, 18}, {Part::Shed, 14, 9, 6}, {Part::Hall, 20, 12, 14}}}, // Mill.
		{4, 55, 45, {{Part::Shed, 16, 8, 6}, {Part::Heap, 18, 14, 6}, {Part::Headframe, 9, 9, 18}}}, // Iron ore mine.
		{5, 60, 50, {{Part::Shed, 12, 8, 5}, {Part::Heap, 14, 14, 6}, {Part::Crane, 6, 6, 16}}}, // Quarry.
		{6, 70, 60, {{Part::Shed, 12, 8, 5}, {Part::Heap, 12, 6, 3}, {Part::Yard, 20, 14, 0}}}, // Forest.
		{7, 48, 36, {{Part::Shed, 14, 9, 6}, {Part::Yard, 20, 14, 0}, {Part::Hall, 26, 14, 9}}}, // Sawmill.
		{8, 55, 45, {{Part::Pump, 9, 4, 8}, {Part::Tank, 12, 12, 9}, {Part::Tank, 12, 12, 10}}}, // Oil field.
		{9, 80, 55, {{Part::Office, 18, 10, 11}, {Part::Chimney, 5, 5, 44}, {Part::Hall, 44, 20, 17}}}, // Steelworks.
		{10, 65, 45, {{Part::Tower, 8, 8, 24}, {Part::Chimney, 4, 4, 32}, {Part::Hall, 32, 18, 13}}}, // Factory.
		{11, 50, 38, {{Part::Tank, 8, 8, 10}, {Part::Silo, 7, 7, 14}, {Part::Hall, 26, 15, 10}}}, // Food works.
		{12, 40, 26, {{Part::Shed, 11, 8, 6}, {Part::Crane, 4, 4, 8}, {Part::Shed, 14, 8, 7}}}, // Fishing ground.
		{13, 85, 60, {{Part::Tank, 12, 12, 9}, {Part::Tower, 7, 7, 34}, {Part::Tank, 18, 18, 12}}}, // Refinery.
		{14, 75, 38, {{Part::Shed, 14, 9, 7}, {Part::Silo, 8, 8, 20}, {Part::Hall, 32, 16, 11}}}, // Export port.
		{15, 48, 38, {{Part::Shed, 12, 8, 6}, {Part::Heap, 10, 10, 4}, {Part::Crane, 7, 7, 22}}}, // Building yard.
		{17, 60, 42, {{Part::Tank, 9, 9, 9}, {Part::Shed, 16, 9, 7}, {Part::Hall, 34, 16, 12}}}, // Paper works.
		{18, 42, 32, {{Part::Shed, 14, 8, 6}, {Part::Tower, 7, 7, 20}, {Part::Hall, 22, 14, 11}}}, // Printing works.
		{19, 42, 34, {{Part::Shed, 10, 7, 5}, {Part::Pond, 12, 9, 0}, {Part::Hall, 16, 11, 8}}}, // Gold mine.
		{20, 40, 34, {{Part::Shed, 13, 9, 6}, {Part::Tank, 5, 5, 7}, {Part::Shed, 18, 10, 6}}}, // Fruit farm.
		{21, 55, 45, {{Part::Shed, 15, 9, 6}, {Part::Tank, 6, 6, 6}, {Part::Yard, 16, 12, 0}}}, // Rubber farm.
		{22, 42, 34, {{Part::Shed, 10, 7, 5}, {Part::Pond, 13, 9, 0}, {Part::Headframe, 7, 7, 14}}}, // Gem mine.
		{23, 26, 22, {{Part::Tank, 8, 8, 6}, {Part::Shed, 10, 7, 4}, {Part::Tower, 6, 6, 13}}}, // Spring.
		{25, 45, 36, {{Part::Shed, 12, 8, 7}, {Part::Heap, 12, 11, 6}, {Part::Headframe, 8, 8, 14}}}, // Button hill.
		{26, 42, 36, {{Part::Heap, 9, 9, 7}, {Part::Barn, 18, 11, 9}, {Part::Windmill, 8, 8, 16}}}, // Yarn meadow.
		{27, 38, 32, {{Part::Tank, 8, 8, 8}, {Part::Windmill, 7, 7, 16}, {Part::Pond, 12, 11, 0}}}, // Paint spring.
		{28, 48, 42, {{Part::Shed, 11, 8, 7}, {Part::Yard, 14, 12, 0}, {Part::Tower, 6, 6, 14}}}, // Moonberry grove.
		{29, 48, 36, {{Part::Shed, 12, 8, 7}, {Part::Windmill, 7, 7, 18}, {Part::Hall, 24, 15, 12}}}, // Kite works.
		{30, 48, 38, {{Part::Shed, 12, 8, 7}, {Part::Chimney, 5, 5, 22}, {Part::Hall, 24, 15, 13}}}, // Plush works.
		{31, 38, 30, {{Part::Tank, 9, 9, 12}, {Part::Shed, 12, 8, 7}, {Part::Hall, 20, 13, 11}}}, // Jam kitchen.
		{32, 28, 28, {{Part::Shed, 9, 7, 6}, {Part::Windmill, 9, 9, 22}, {Part::Tower, 7, 7, 18}}}, // Breeze tower.
	};
	for (const Row &row : ROWS) for (int i = 0; row.which == which && i < std::min(steps, 3); i++) {
		WorksPart p{row.parts[i].kind, {}, 0, row.parts[i].width, row.parts[i].depth, row.parts[i].height};
		p.later = true;
		double least = 1e9;
		for (double turn : {0.0, Pi / 2}) for (double x = -row.half_width; x <= row.half_width; x++) for (double y = -row.half_depth; y <= row.half_depth; y++) {
			const double a = (turn > 0 ? p.depth : p.width) / 2, b = (turn > 0 ? p.width : p.depth) / 2;
			if (std::abs(x) + a > row.half_width || std::abs(y) + b > row.half_depth) continue;
			bool free = true;
			for (const WorksPart &q : w.parts) {
				const double c = std::abs(std::cos(q.turn)), d = std::abs(std::sin(q.turn));
				if (std::abs(q.at.x - x) < a + 3 + (q.width * c + q.depth * d) / 2 && std::abs(q.at.y - y) < b + 3 + (q.width * d + q.depth * c) / 2) free = false;
			}
			if (const double far = std::hypot(x, y) + (turn > 0 ? 2 : 0); free && far < least) { least = far; p.at = {x, y, 0}; p.turn = turn; }
		}
		if (least > 1e8) break;
		w.parts.push_back(p);
	}
	if (w.parts.back().later) w.parts.back().built = built;
}

std::vector<Placement> SampleWorks(int which, double run, bool varied, uint64_t seed, Clime clime, bool dry, int steps, double built, Shape *body)
{
	WorksArt w;
	w.seed = 21 + which + seed * 100;
	w.varied = varied; w.clime = clime; w.dry = dry; w.ways = varied && body != nullptr;
	constexpr Style LATER[] = {Style::Steel, Style::Factory, Style::Food, Style::Fishing, Style::Oil, Style::Port, Style::Site, Style::Bank, Style::Paper, Style::Paper, Style::Mine, Style::Fruit, Style::Rubber, Style::Gems, Style::Spring, Style::Spring, Style::Buttons, Style::Yarn, Style::Paint, Style::Berries, Style::Kites, Style::Plush, Style::Jam, Style::Breeze};
	w.style = which < 9 ? static_cast<Style>(which) : LATER[which - 9];
	if (which == 4) w.goods = GoodsOf(Trade::IronMine);
	if (which == 5) w.goods = GoodsOf(Trade::Quarry);
	if (which == 9) w.goods = GoodsOf(Trade::Steelworks);
	if (which == 19) w.goods = GoodsOf(Trade::GoldMine);
	if (which == 25) w.goods = GoodsOf(Trade::ButtonHill);
	if (which == 22) w.goods = GoodsOf(Trade::GemMine);
	if (which == 15) w.goods = GoodsOf(Trade::BuildingYard);
	std::vector<Placement> out;
	switch (which) {
		case 0: w.parts = {{Part::Headframe, {-20, 2, 0}, 0, 9, 9, 24}, {Part::Hall, {4, 14, 0}, 0, 26, 14, 10}, {Part::Heap, {26, -12, 0}, 0, 18, 18, 7}, {Part::Heap, {5, -18, 0}, .4, 18, 18, 6.4}, {Part::Belt, {13, 0, 0}, 1.2, 24, 3, 9}, {Part::Shed, {-24, 20, 0}, 0, 10, 7, 5}, {Part::Shed, {-14, -16, 0}, Pi / 2, 10, 7, 5.3}, {Part::Chimney, {24, 14, 0}, 0, 4, 4, 26}}; break;
		case 1: w.parts = {{Part::Hall, {-8, 16, 0}, 0, 46, 24, 22}, {Part::Chimney, {24, 22, 0}, 0, 6, 6, 60}, {Part::Chimney, {24, 10, 0}, 0, 6, 6, 58}, {Part::Cooler, {44, -8, 0}, 0, 28, 28, 42}, {Part::Heap, {-26, -22, 0}, 0, 24, 18, 7}, {Part::Belt, {6, -13, 0}, 1.9, 28, 3, 12}, {Part::Office, {-42, 14, 0}, Pi / 2, 14, 9, 8}}; break;
		case 2: w.parts = {{Part::Barn, {-10, 14, 0}, 0, 22, 12, 9}, {Part::Barn, {16, 8, 0}, Pi / 2, 22, 12, 9.4}, {Part::Office, {-22, -4, 0}, Pi / 2, 12, 9, 7}, {Part::Silo, {5, 20, 0}, 0, 6, 6, 13}, {Part::Silo, {5, 12.5, 0}, 0, 6, 6, 12.2}, {Part::Yard, {0, -8, 0}, 0, 18, 14, 0}, {Part::Shed, {18, -14, 0}, 0, 10, 7, 4}}; break;
		case 4: w.parts = {{Part::Headframe, {-22, 4, 0}, 0, 9, 9, 20}, {Part::Hall, {2, 16, 0}, 0, 24, 16, 11}, {Part::Heap, {24, -10, 0}, 0, 20, 16, 6}, {Part::Heap, {2, -16, 0}, .5, 20, 16, 6}, {Part::Crane, {13, -4, 0}, -1.2, 6, 6, 18}, {Part::Shed, {-24, 20, 0}, 0, 9, 7, 5}, {Part::Shed, {-18, -14, 0}, Pi / 2, 9, 7, 5.2}}; break;
		case 5: w.parts = {{Part::Yard, {-6, 20, 0}, Pi, 44, 36, 0}, {Part::Crane, {26, 2, 0}, 2.2, 6, 6, 16}, {Part::Belt, {4, -10, 0}, 0, 26, 3, 8}, {Part::Heap, {26, -14, 0}, 0, 14, 14, 6}, {Part::Heap, {-20, -12, 0}, .5, 14, 14, 5.6}, {Part::Shed, {26, 16, 0}, Pi / 2, 10, 7, 5}}; break;
		case 6: w.parts = {{Part::Shed, {-14, 12, 0}, .1, 12, 8, 5}, {Part::Shed, {18, 14, 0}, Pi / 2, 12, 8, 5.3}, {Part::Yard, {0, -2, 0}, 0, 24, 16, 0}, {Part::Heap, {-22, -4, 0}, Pi / 2, 12, 6, 3}, {Part::Heap, {4, -17, 0}, .1, 12, 6, 3}, {Part::Crane, {17, -10, 0}, 2.4, 5, 5, 9}}; break;
		case 7: w.parts = {{Part::Hall, {-2, 14, 0}, 0, 32, 16, 9}, {Part::Yard, {-8, -10, 0}, 0, 24, 18, 0}, {Part::Heap, {24, -2, 0}, Pi / 2, 12, 6, 3}, {Part::Heap, {14, -10, 0}, Pi / 2, 12, 6, 3.2}, {Part::Chimney, {-12, 26, 0}, 0, 3, 3, 18}, {Part::Shed, {-28, 2, 0}, Pi / 2, 10, 7, 5}}; break;
		case 8: w.parts = {{Part::Pump, {-14, -8, 0}, .2, 9, 4, 8}, {Part::Pump, {6, -10, 0}, -.3, 9, 4, 8}, {Part::Pump, {-18, 10, 0}, .1, 9, 4, 8.3}, {Part::Pump, {-2, 26, 0}, .5, 9, 4, 7.8}, {Part::Tank, {10, 9, 0}, 0, 12, 12, 9}, {Part::Tank, {26, 5, 0}, 0, 12, 12, 9.4}, {Part::Shed, {20, -9, 0}, 0, 10, 7, 5}}; break;
		case 9: w.parts = {{Part::Hall, {-14, 22, 0}, 0, 52, 24, 18}, {Part::Hall, {-20, -10, 0}, 0, 52, 24, 17}, {Part::Tower, {28, 12, 0}, 0, 14, 14, 36}, {Part::Chimney, {20, 30, 0}, 0, 5, 5, 44}, {Part::Chimney, {30, 30, 0}, 0, 5, 5, 42}, {Part::Heap, {46, 2, 0}, 0, 20, 14, 6}, {Part::Heap, {24, -16, 0}, .3, 20, 14, 6}, {Part::Crane, {40, -14, 0}, 1, 8, 8, 22}}; break;
		case 10: w.parts = {{Part::Hall, {-4, 24, 0}, 0, 44, 24, 13}, {Part::Hall, {-20, -4, 0}, 0, 44, 24, 13.4}, {Part::Chimney, {24, 30, 0}, 0, 4, 4, 32}, {Part::Chimney, {24, 20, 0}, 0, 4, 4, 31}, {Part::Office, {16, 4, 0}, 0, 18, 10, 11}, {Part::Yard, {16, -14, 0}, 0, 22, 16, 0}, {Part::Crane, {32, -10, 0}, 2, 6, 6, 12}}; break;
		case 11: w.parts = {{Part::Hall, {-8, 18, 0}, 0, 34, 18, 10}, {Part::Hall, {-20, -6, 0}, Pi / 2, 34, 18, 10}, {Part::Chimney, {14, 24, 0}, 0, 4, 4, 22}, {Part::Tank, {18, 14, 0}, 0, 8, 8, 10}, {Part::Office, {18, 2, 0}, Pi / 2, 12, 9, 7}, {Part::Yard, {2, -8, 0}, 0, 18, 14, 0}}; break;
		case 12: w.parts = {{Part::Shed, {-14, 12, 0}, 0, 11, 8, 6}, {Part::Shed, {0, 13, 0}, 0, 11, 8, 6.4}, {Part::Shed, {14, 11, 0}, Pi / 2, 11, 8, 6}, {Part::Yard, {-2, -3, 0}, 0, 20, 12, 0}, {Part::Crane, {13, -8, 0}, 2, 4, 4, 8}}; break;
		case 13: w.parts = {{Part::Tower, {-22, 14, 0}, 0, 7, 7, 34}, {Part::Tower, {-8, 18, 0}, 0, 7, 7, 32}, {Part::Tower, {6, 16, 0}, 0, 7, 7, 35}, {Part::Tank, {28, 16, 0}, 0, 18, 18, 12}, {Part::Tank, {30, -8, 0}, 0, 18, 18, 12}, {Part::Tank, {8, -12, 0}, 0, 18, 18, 12}, {Part::Chimney, {-36, 24, 0}, 0, 4, 4, 48}, {Part::Hall, {-20, -10, 0}, 0, 26, 14, 9}, {Part::Office, {-42, -2, 0}, Pi / 2, 14, 9, 8}}; break;
		case 14: w.parts = {{Part::Crane, {-24, -12, 0}, 0, 10, 10, 30}, {Part::Crane, {6, -12, 0}, 0, 10, 10, 31}, {Part::Hall, {-20, 24, 0}, 0, 40, 18, 11}, {Part::Yard, {-6, 4, 0}, 0, 36, 20, 0}, {Part::Silo, {12, 24, 0}, 0, 8, 8, 20}, {Part::Silo, {21, 24, 0}, 0, 8, 8, 20.6}, {Part::Office, {24, 6, 0}, Pi / 2, 12, 9, 9}}; break;
		case 15: w.parts = {{Part::Yard, {-4, 4, 0}, 0, 34, 24, 0}, {Part::Crane, {8, 21, 0}, -2, 7, 7, 26}, {Part::Shed, {24, 12, 0}, Pi / 2, 14, 9, 6}, {Part::Shed, {-20, 24, 0}, 0, 14, 9, 6}, {Part::Heap, {22, -8, 0}, 0, 10, 10, 4}, {Part::Heap, {10, -15, 0}, 1, 10, 10, 4}, {Part::Office, {-28, 2, 0}, Pi / 2, 10, 8, 6}}; break;
		case 16: w.parts = {{Part::Office, {0, 6, 0}, 0, 20, 16, 16}}; break;
		case 17: w.parts = {{Part::Hall, {-10, 20, 0}, 0, 40, 18, 12}, {Part::Hall, {-22, -4, 0}, 0, 40, 18, 12.5}, {Part::Chimney, {18, 26, 0}, 0, 5, 5, 36}, {Part::Tank, {18, 14, 0}, 0, 9, 9, 9}, {Part::Tank, {28, 14, 0}, 0, 9, 9, 9.3}, {Part::Heap, {12, -6, 0}, 0, 14, 7, 4}, {Part::Heap, {12, -16, 0}, .1, 14, 7, 4}, {Part::Office, {28, 0, 0}, Pi / 2, 12, 9, 7}}; break;
		case 18: w.parts = {{Part::Hall, {-6, 14, 0}, 0, 38, 20, 11}, {Part::Office, {22, 4, 0}, Pi / 2, 18, 10, 13}, {Part::Chimney, {19, 24, 0}, 0, 4, 4, 20}, {Part::Yard, {0, -7, 0}, 0, 14, 12, 0}}; break;
		case 19: w.parts = {{Part::Headframe, {-16, 10, 0}, 0, 8, 8, 17}, {Part::Hall, {4, 14, 0}, 0, 18, 12, 8}, {Part::Heap, {20, -4, 0}, 0, 14, 12, 5}, {Part::Pond, {0, -6, 0}, 0, 14, 10, 0}, {Part::Shed, {-18, -6, 0}, Pi / 2, 9, 6, 4}}; break;
		case 20: w.parts = {{Part::Shed, {-12, 12, 0}, 0, 16, 10, 6}, {Part::Shed, {12, 14, 0}, Pi / 2, 16, 10, 6}, {Part::Office, {-22, -6, 0}, Pi / 2, 12, 9, 6}, {Part::Yard, {0, -5, 0}, 0, 16, 12, 0}, {Part::Tank, {2, 14, 0}, 0, 5, 5, 7}}; break;
		case 21: w.parts = {{Part::Shed, {-14, 13, 0}, 0, 15, 9, 6}, {Part::Shed, {5, 14, 0}, 0, 15, 9, 6}, {Part::Shed, {20, 2, 0}, Pi / 2, 15, 9, 6}, {Part::Tank, {-20, 0, 0}, 0, 6, 6, 6}, {Part::Yard, {-2, -5, 0}, 0, 16, 12, 0}}; break;
		case 22: w.parts = {{Part::Headframe, {-16, 10, 0}, 0, 8, 8, 16}, {Part::Hall, {4, 14, 0}, 0, 18, 12, 8}, {Part::Pond, {0, -6, 0}, 0, 16, 11, 0}, {Part::Heap, {20, 0, 0}, 0, 13, 12, 5}, {Part::Tower, {-18, -8, 0}, 0, 5, 5, 11}}; break;
		case 23: w.parts = {{Part::Pump, {-10, 4, 0}, 0, 6, 5, 6}, {Part::Pump, {-6, -6, 0}, 0, 6, 5, 6}, {Part::Tank, {6, 4, 0}, 0, 10, 10, 7}, {Part::Shed, {6, -8, 0}, 0, 9, 7, 4}}; break;
		case 24: w.parts = {{Part::Tower, {0, 4, 0}, 0, 11, 11, 24}}; break;
		case 25: w.parts = {{Part::Headframe, {-14, 12, 0}, 0, 9, 9, 15}, {Part::Heap, {6, -8, 0}, 0, 14, 13, 7}, {Part::Heap, {22, -2, 0}, 0, 14, 13, 7}, {Part::Heap, {-14, -10, 0}, 0, 14, 13, 6.5}, {Part::Shed, {4, 16, 0}, 0, 9, 7, 6}, {Part::Shed, {18, 16, 0}, 0, 9, 7, 6}, {Part::Belt, {-2, 5, 0}, .2, 20, 3, 8}}; break;
		case 26: w.parts = {{Part::Barn, {-10, 14, 0}, 0, 18, 11, 9}, {Part::Barn, {12, 14, 0}, 0, 18, 11, 9}, {Part::Heap, {-14, -4, 0}, 0, 9, 9, 7}, {Part::Heap, {-3, -6, 0}, 1, 9, 9, 7}, {Part::Windmill, {28, 8, 0}, 0, 8, 8, 16}}; break;
		case 27: w.parts = {{Part::Pond, {-14, 4, 0}, 0, 12, 11, 0}, {Part::Pond, {0, -4, 0}, 0, 12, 11, 0}, {Part::Pond, {2, 12, 0}, 0, 12, 11, 0}, {Part::Pump, {-16, -8, 0}, 0, 6, 5, 7}, {Part::Pump, {12, 4, 0}, 0, 6, 5, 7}, {Part::Tank, {18, 12, 0}, 0, 8, 8, 8}, {Part::Tank, {20, -2, 0}, 0, 8, 8, 8}}; break;
		case 28: w.parts = {{Part::Shed, {-14, 10, 0}, 0, 11, 8, 7}, {Part::Shed, {12, 12, 0}, Pi / 2, 11, 8, 7}, {Part::Tower, {0, 12, 0}, 0, 6, 6, 14}, {Part::Yard, {0, -3, 0}, 0, 14, 12, 0}}; break;
		case 29: w.parts = {{Part::Hall, {-6, 16, 0}, 0, 32, 18, 12}, {Part::Tower, {20, 14, 0}, 0, 8, 8, 24}, {Part::Windmill, {30, 12, 0}, 0, 7, 7, 18}, {Part::Yard, {0, -4, 0}, 0, 18, 14, 0}}; break;
		case 30: w.parts = {{Part::Hall, {-12, 16, 0}, 0, 28, 17, 13}, {Part::Hall, {18, 14, 0}, Pi / 2, 28, 17, 13}, {Part::Chimney, {-30, 18, 0}, 0, 5, 5, 22}, {Part::Office, {-24, -2, 0}, Pi / 2, 12, 10, 10}}; break;
		case 31: w.parts = {{Part::Hall, {-4, 17, 0}, 0, 26, 16, 11}, {Part::Tank, {15, 17, 0}, 0, 9, 9, 12}, {Part::Tank, {25, 16, 0}, 0, 9, 9, 12}, {Part::Chimney, {-20, 9, 0}, 0, 4, 4, 17}, {Part::Chimney, {33, 8, 0}, 0, 4, 4, 17}}; break;
		case 32: w.parts = {{Part::Windmill, {0, 12, 0}, 0, 14, 14, 38}, {Part::Yard, {0, -6, 0}, 0, 18, 14, 0}, {Part::Shed, {-16, 4, 0}, Pi / 2, 9, 7, 6}}; break;
		default: w.parts = {{Part::Hall, {0, 8, 0}, 0, 26, 15, 17}, {Part::Silo, {18, 13, 0}, 0, 7, 7, 18}, {Part::Silo, {18, 5, 0}, 0, 7, 7, 18.6}, {Part::Silo, {26, 9, 0}, 0, 7, 7, 17.5}, {Part::Chimney, {-17, 13, 0}, 0, 4, 4, 24}, {Part::Shed, {-18, -8, 0}, Pi / 2, 12, 8, 5}, {Part::Yard, {2, -8, 0}, 0, 14, 10, 0}}; break;
	}
	Grow(w, which, steps, built);
	const WorksLook look = BuildWorks(w);
	out = look.still;
	if (body) *body = look.body;
	for (const Mover &m : look.moving) if (m.least == 0 || run >= 0) PoseMover(m, std::max(run, 0.0), out);
	if (which == 2 || which == 20 || which == 26) {
		/* Fields behind the farm, one for each time of the year. */
		constexpr Crop CROPS[] = {Crop::Ripe, Crop::Green, Crop::Harvested, Crop::Ploughed};
		for (int i = 0; i < 4; i++) {
			FieldArt field;
			const double x = i % 2 == 0 ? -44 : 4, y = 28 + (i / 2) * 31;
			const V3 c[] = {{x, y, 0}, {x + 45, y + (i % 2 == 0 ? 1.0 : -2.0), 0}, {x + 44, y + 28, 0}, {x + 1, y + 29, 0}};
			for (int k = 0; k < 4; k++) field.corner[k] = c[k];
			field.crop = run < 0 ? Crop::Meadow : CROPS[i];
			if (which == 20) field.grow = Grow::Fruit;
			if (which == 26) field.grow = Grow::Yarn;
			field.seed = 71 + i;
			for (const Placement &p : BuildField(field)) out.push_back(p);
			for (const Placement &p : BuildHedges(field)) out.push_back(p);
		}
	}
	return out;
}

} // namespace rv::art
