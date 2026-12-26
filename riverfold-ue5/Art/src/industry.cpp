// Riverfold: rules that put industries together from pieces.
#include "rvart/industry.h"
#include <algorithm>

namespace rv::art {

namespace {

enum class Walls : uint8_t { Brick, Wood };

struct Colours { V3 wall, second, steel; Cover cover; Walls hall, shed; };

Colours ColoursOf(Style style, Random &r)
{
	auto pick = [&](std::initializer_list<uint32_t> all) { return Rgb(all.begin()[r.Below(static_cast<int>(all.size()))]); };
	switch (style) {
		case Style::Mine: { const V3 a = pick({0xC4694A, 0xBE7150, 0xCB7A55}), b = pick({0x8C6A4A, 0x7E8A78, 0x9A7352}), c = pick({0x3F7466, 0xA8483A, 0x46708A}); return {a, b, c, Cover::Slate, Walls::Brick, Walls::Wood}; }
		case Style::Power: { const V3 a = pick({0xB55A44, 0xA9604C, 0xC0694F}), b = pick({0x8C6A4A, 0x7E8A78}), c = pick({0x3F6E7A, 0x55685C, 0x4F5F78}); return {a, b, c, Cover::Slate, Walls::Brick, Walls::Brick}; }
		case Style::Farm: { const V3 a = pick({0xB4452F, 0xA83E2E, 0x8F5A38, 0x5D7A5A}), b = pick({0x9A7352, 0xB4452F, 0xCDB894}), c = pick({0xD8D2C2, 0x9FB2B4}); return {a, b, c, Cover::Pantile, Walls::Wood, Walls::Wood}; }
		default: { const V3 a = pick({0xE0B482, 0xD8A878, 0xE6C296}), b = pick({0xEADBC0, 0xC9B08A, 0xA9BDB4}), c = pick({0x3F7466, 0x46708A}); return {a, b, c, Cover::Pantile, Walls::Brick, Walls::Wood}; }
	}
}

class Builder {
public:
	Builder(const WorksArt &works) : works(works), r(works.seed * 2 + 11), c(ColoursOf(works.style, this->r))
	{
		for (const WorksPart &p : works.parts) this->middle = this->middle + p.at * (1.0 / static_cast<double>(works.parts.size()));
	}

	const WorksArt &works;
	WorksLook out;
	Random r;
	Colours c;
	V3 middle;
	int tubs = 0, cows = 0;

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
	void Hall(const WorksPart &p, Walls walls, V3 paint, Cover cover, bool monitor, bool tall)
	{
		const Frame f = FrameOf(p);
		const bool brick = walls == Walls::Brick, front = this->FacesY(f);
		const int naves = p.depth > 16.5 ? 2 : 1;
		const double span = p.depth / naves, nominal = span > 10.5 ? SPAN_LARGE : SPAN_SMALL;
		/* The roof takes what is left above whole floors. */
		const double like = span / 2 * WORKS_PITCH;
		const int floors = !brick && p.height < 3.9 + like * 1.7 ? 1 : std::max(1, static_cast<int>(std::lround((p.height - like) / STOREY))); // Barns are mostly roof.
		const double rise = std::clamp(p.height - floors * STOREY, like * .72, like * (brick ? 1.35 : 1.7)), high = std::max(2.7, p.height - rise), storey = high / floors;
		const int offset = brick ? piece::BRICK_BLANK : piece::WOOD_BLANK;
		const V3 lift{1, 1, storey / STOREY};

		for (int side = 0; side < 4; side++) {
			const bool along = side % 2 == 1;             // 1 looks along y, and 3 along -y.
			const double length = along ? p.width : p.depth, off = along ? p.depth / 2 : p.width / 2;
			const int bays = std::max(naves, static_cast<int>(std::lround(length / BAY_WIDE)));
			const double wide = length / bays;
			const Frame wall = f.Turned(side * Pi / 2).Moved({off, 0, 0});
			const bool main = along && (side == 1) == front;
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
					this->Add(kind, bay.Moved({0, 0, floor * storey}), paint, {1, wide / BAY_WIDE, lift.z});
					if (kind == piece::BRICK_GATE || kind == piece::WOOD_GATE || kind == piece::BRICK_DOOR) {
						const double z = kind == piece::BRICK_GATE ? 5.35 * lift.z : kind == piece::WOOD_GATE ? 3.05 * lift.z : 2.75 * lift.z, y = kind == piece::BRICK_DOOR ? -.45 : 0;
						this->Add(piece::WALL_LAMP, bay.Moved({brick ? .10 : .12, (y + (kind == piece::BRICK_DOOR ? .9 : 0)) * wide / BAY_WIDE, kind == piece::BRICK_DOOR ? 2.0 : z}), {1, 1, 1}, {1, 1, 1}, kind == piece::BRICK_DOOR ? 1 : 1.3);
						/* Worn stones before it. */
						if (kind != piece::BRICK_DOOR) for (int a = 0; a < 2; a++) for (int b = 0; b < 2; b++) if (this->Free(bay.At({1.2 + a * 2, b * 2 - 1.0, 0}), 1, &p)) this->Add(piece::PAVING, bay.Moved({1.15 + a * 2, b * 2 - 1.0, .02}));
						this->Lamp(bay, {.8, y, kind == piece::BRICK_DOOR ? 2.0 : z}, 9);
					}
					floor += kind == piece::BRICK_TALL || kind == piece::BRICK_GATE ? 2 : 1;
				}
				if (brick) this->Add(piece::CORNICE, bay.Moved({0, 0, high}), paint, {1, wide / BAY_WIDE, 1});
			}
			for (int floor = 0; floor < floors; floor++) {
				Frame corner = wall.Moved({0, length / 2, floor * storey});
				this->Add(brick ? piece::BRICK_CORNER : piece::WOOD_CORNER, corner, paint, lift);
			}
		}
		for (int n = 0; n < naves; n++) {
			const Frame nave = f.Moved({0, (n + .5) * span - p.depth / 2, high}).Turned(Pi / 2); // Its y runs along the ridge.
			const int bays = std::max(1, static_cast<int>(std::lround(p.width / BAY_WIDE)));
			const double length = p.width + (brick ? -.30 : .50), wide = length / bays;
			const int large = nominal == SPAN_LARGE ? 1 : 0;
			const V3 stretch{span / nominal, wide / BAY_WIDE, rise / (nominal / 2 * WORKS_PITCH)};
			for (int i = 0; i < bays; i++) this->Add(piece::WORKS_ROOF + large * 2 + static_cast<int>(cover), nave.Moved({0, (i + .5 - bays / 2.0) * wide, 0}), {1, 1, 1}, stretch);
			for (int side : {-1, 1}) this->Add((brick ? piece::BRICK_GABLE_SMALL : piece::WOOD_GABLE_SMALL) + large, nave.Turned(side > 0 ? Pi / 2 : -Pi / 2).Moved({p.width / 2, 0, 0}), paint, {1, span / nominal, stretch.z});
			if (monitor && bays >= 4) {
				const int count = bays - 2;
				for (int i = 0; i < count; i++) this->Add(piece::MONITOR, nave.Moved({0, (i + .5 - count / 2.0) * wide, rise + .1}), {1, 1, 1}, {1, wide / BAY_WIDE, 1});
				for (int side : {0, 1}) this->Add(piece::MONITOR_END, nave.Turned(side * Pi).Moved({0, count * wide / 2, rise + .1}));
			}
		}
		if (this->works.style == Style::Mill && p.kind == Part::Hall) {
			/* Sacks go up on a rope, under a small house below the gable. */
			const int side = this->r.Chance(.5) ? 1 : -1;
			const Frame wall = f.Turned(side > 0 ? 0 : Pi).Moved({p.width / 2, span * .02, 0});
			this->Add(piece::HOIST, wall.Moved({.10, 0, high - 2.2}), this->c.second);
			const double top = high - 1.4;
			this->Add(piece::SACKS, wall.Moved({3.6, 1.2, 0}));
			Mover rope{Mover::Way::Lift, {piece::SACK, wall.Moved({2.55, 0, 1.0}), 1, {1, 1, 1}, {1, 1, 1}}, .55, top - 1.2, this->r.In(0, 9), 1};
			this->out.moving.push_back(rope);
		}
		this->Yardside(p, f, front);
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
			this->Add(piece::STACK, f.Moved({0, 0, foot + i * high}), paint, {wide, wide, high / STACK_HIGH});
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
		this->Add(piece::HEADFRAME, f, this->c.steel, {k, k, z});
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

	void Yard(const WorksPart &p)
	{
		const Frame f = FrameOf(p);
		if (this->works.style == Style::Farm) { this->Paddock(p, f); return; }
		const int nx = std::max(1, static_cast<int>(std::lround(p.width / 2))), ny = std::max(1, static_cast<int>(std::lround(p.depth / 2)));
		const V3 size{p.width / nx / 2, p.depth / ny / 2, 1};
		for (int i = 0; i < nx; i++) for (int k = 0; k < ny; k++) this->Add(piece::PAVING, f.Moved({(i + .5) * size.x * 2 - p.width / 2, (k + .5) * size.y * 2 - p.depth / 2, .03}), {1, 1, 1}, size);
		const double a = this->r.In(-.5, .5), b = this->r.In(-.4, .4);
		this->Add(this->works.style == Style::Mill ? piece::CART : piece::CRATES, f.Moved({p.width * .18, -.4, .06}).Turned(1.2 + a));
		this->Add(piece::SACKS, f.Moved({-p.width * .30, p.depth * .20, .06}).Turned(b));
		this->Add(piece::BARREL, f.Moved({-p.width * .36, -p.depth * .32, .06}));
		this->Add(piece::STREET_LAMP, f.Moved({p.width * .42, p.depth * .40, .03}));
		this->Lamp(f, {p.width * .42, p.depth * .40, 3.4}, 10);
	}

	/** A cow that lies down, or grazes on its feet. Cows are only outside when the farm works. */
	void Cow(const Frame &at, int least)
	{
		constexpr uint32_t COATS[] = {0x2E2926, 0x9A5B36, 0x6B4632, 0xB98458};
		const V3 coat = Rgb(COATS[(this->works.seed / 3 + (this->r.Chance(.25) ? 1 : 0)) % 4]);
		const bool lies = this->r.Chance(.28);
		const double drop = lies ? -.62 : 0, phase = this->r.In(0, 50), size = this->r.In(.92, 1.06);
		auto part = [&](int piece, V3 off, Mover::Way way, double speed, double range, double tip) {
			this->out.moving.push_back({way, {piece, at.Moved(off * size).Tipped(tip), size, coat, {1, 1, 1}}, speed, range, phase, least});
		};
		part(lies ? piece::COW_LYING : piece::COW, {}, Mover::Way::Sway, 0, 0, 0);
		if (lies) part(piece::COW_HEAD, {.86, 0, 1.22 + drop}, Mover::Way::Sway, .11, .10, -.05); else if (this->r.Chance(.6)) part(piece::COW_HEAD, {.84, 0, 1.06}, Mover::Way::Sway, .09, .09, 1.16); else part(piece::COW_HEAD, {.86, 0, 1.22}, Mover::Way::Sway, .06, .14, .05);
		const Frame root = at.Moved(V3{-.99, 0, 1.30 + drop} * size).Turned(Pi / 2);
		this->out.moving.push_back({Mover::Way::Sway, {piece::COW_TAIL, root, size, coat, {1, 1, 1}}, .35, lies ? 0 : .22, phase, least});
	}

	void Paddock(const WorksPart &p, const Frame &f)
	{
		/* A fence with a gate on the side of the farm. */
		const bool front = this->FacesY(f);
		for (int side = 0; side < 4; side++) {
			const bool along = side % 2 == 1;
			const double length = along ? p.width : p.depth, off = (along ? p.depth : p.width) / 2 - .1;
			const int parts = std::max(2, static_cast<int>(std::lround(length / 3)));
			const Frame wall = f.Turned(side * Pi / 2).Moved({off, 0, 0});
			for (int i = 0; i < parts; i++) {
				if (along && (side == 1) == front && i == parts / 2) continue;
				this->Add(piece::FENCE, wall.Moved({0, (i + .5 - parts / 2.0) * length / parts, 0}), {1, 1, 1}, {1, length / parts / 3, 1});
			}
		}
		this->Add(piece::TROUGH, f.Moved({-p.width * .34, front ? -p.depth * .34 : p.depth * .34, 0}).Turned(Pi / 2));
		this->Add(piece::HAY, f.Moved({p.width * .33, front ? -p.depth * .32 : p.depth * .32, 0}).Turned(this->r.Around(.3)));
		const Frame pump = f.Moved({-p.width * .5 - 1.9, front ? -p.depth * .3 : p.depth * .3, 0});
		if (this->Free(pump.o, 1.6, &p)) this->Pump(pump);
		for (int i = 0; i < 6; i++) {
			const double x = (-.36 + (i % 3) * .33) * p.width + this->r.Around(.9), y = (i / 3 - .5) * p.depth * .30 + this->r.Around(.7), turn = this->r.In(0, 2 * Pi);
			this->Cow(f.Moved({x, y, 0}).Turned(turn), 1 + i * 14);
		}
		for (int i = 0; i < 60; i++) {
			const double x = this->r.Around(p.width * .47), y = this->r.Around(p.depth * .47), turn = this->r.In(0, 6);
			this->Add(i % 5 == 0 ? piece::MEADOW : piece::GRASS, f.Moved({x, y, 0}).Turned(turn), {1, 1, 1}, {1, 1, 1}, .62);
		}
	}

	void Pump(const Frame &f)
	{
		const double turn = this->r.In(-.6, .6);
		const Frame at = f.Turned(turn);
		this->Add(piece::WIND_PUMP, at, this->c.steel);
		this->out.moving.push_back({Mover::Way::Turn, {piece::WIND_WHEEL, at.Moved({.50, 0, 9}), 1, this->c.steel, {1, 1, 1}}, 2.2, 0, 0, 0});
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
		Site site;
		site.body = Body::Cottage;
		site.seed = this->works.seed ^ 0x51;
		const Frame f = FrameOf(p);
		site.frame = f.Turned(this->FacesY(f) ? Pi / 2 : -Pi / 2);
		site.front = 0;
		for (const Placement &q : BuildHouse(site)) this->out.still.push_back(q);
		this->Lamp(site.frame, {3.9, .9, 2.2}, 8);
		this->out.marks.push_back({Mark::Kind::Smoke, site.frame.At({-.7, 3.9, 8.0}), .18});
	}

	void Run()
	{
		const V3 dark = this->c.wall * .93;
		for (const WorksPart &p : this->works.parts) {
			const Style style = this->works.style;
			switch (p.kind) {
				case Part::Hall: this->Hall(p, this->c.hall, this->c.wall, this->c.cover, style != Style::Mill, style == Style::Power || style == Style::Mine); break;
				case Part::Barn: this->Hall(p, Walls::Wood, this->c.wall, this->c.cover, false, false); break;
				case Part::Shed: this->Hall(p, this->c.shed, this->c.shed == Walls::Wood ? this->c.second : this->c.wall, this->c.cover, false, false); break;
				case Part::Office: if (style == Style::Farm) this->Farmhouse(p); else this->Hall(p, Walls::Brick, this->c.wall, this->c.cover, false, false); break;
				case Part::Silo: this->Silo(p); break;
				case Part::Chimney: this->Chimney(p, dark); break;
				case Part::Cooler: {
					const Frame f = FrameOf(p);
					this->Add(piece::COOLER, f, {1, 1, 1}, {p.width / 28, p.width / 28, p.height / COOLER_HIGH});
					this->out.marks.push_back({Mark::Kind::Steam, f.At({0, 0, p.height - 1}), 8 * p.width / 28});
					break;
				}
				case Part::Headframe: this->Headframe(p); break;
				case Part::Belt: this->Belt(p); break;
				case Part::Heap: this->Add(piece::HEAP, FrameOf(p), this->works.goods, {p.width / 18, p.depth / 18, p.height / 7}); break;
				case Part::Yard: this->Yard(p); break;
				default: break; // The other parts come with the other industries.
			}
		}
		if (this->works.style == Style::Farm) this->Hens();
	}

	void Hens()
	{
		constexpr uint32_t FEATHERS[] = {0xF5ECDC, 0xB0683A, 0x6E4632};
		for (const WorksPart &p : this->works.parts) {
			if (p.kind != Part::Shed) continue;
			const Frame f = FrameOf(p).Turned(this->FacesY(FrameOf(p)) ? Pi / 2 : -Pi / 2);
			for (int i = 0; i < 9; i++) {
				const double x = p.depth / 2 + this->r.In(1.2, 4.5), y = this->r.Around(p.width * .5), turn = this->r.In(0, 2 * Pi), phase = this->r.In(0, 9);
				const V3 tint = Rgb(FEATHERS[this->r.Below(3)]);
				if (!this->Free(f.At({x, y, 0}), .4, &p)) continue;
				/* They pick at the ground. */
				this->out.moving.push_back({Mover::Way::Sway, {piece::HEN, f.Moved({x, y, 0}).Turned(turn), 1.15, tint, {1, 1, 1}}, .5, .30, phase, 1});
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
		default: return f.Tipped(m.range * std::sin(2 * Pi * t));
	}
}

WorksLook BuildWorks(const WorksArt &works)
{
	Builder b(works);
	b.Run();
	return std::move(b.out);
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
		for (int i = 0; i < count; i++) {
			const double off = r.Around(.10), size = r.In(.95, 1.3);
			const bool open = k == gap && std::abs(i - count / 2) < 3, tree = r.Chance(.035);
			const V3 p = V3{a.x, a.y, 0} + way * ((i + .5) * length / count) + out_way * off;
			if (open) continue;
			const Frame f = OnLand(field, p, out_way, .7);
			out.push_back({piece::HEDGE, f, size, {1, 1, 1}, {1, 1, 1}});
			if (tree) { Frame up; up.o = f.o; const double turn = r.In(0, 2 * Pi); out.push_back({r.Chance(.6) ? piece::OAK : piece::BIRCH, up.Turned(turn), r.In(.8, 1.05), {1, 1, 1}, {1, 1, 1}}); }
		}
	}
	return out;
}

/* ---- Samples. ---- */

std::vector<Placement> SampleWorks(int which, double run)
{
	WorksArt w;
	w.seed = 21 + which;
	w.style = static_cast<Style>(which);
	std::vector<Placement> out;
	switch (which) {
		case 0: w.parts = {{Part::Headframe, {-20, 2, 0}, 0, 9, 9, 24}, {Part::Hall, {4, 14, 0}, 0, 26, 14, 10}, {Part::Heap, {26, -12, 0}, 0, 18, 18, 7}, {Part::Heap, {5, -18, 0}, .4, 18, 18, 6.4}, {Part::Belt, {13, 0, 0}, 1.2, 24, 3, 9}, {Part::Shed, {-24, 20, 0}, 0, 10, 7, 5}, {Part::Shed, {-14, -16, 0}, Pi / 2, 10, 7, 5.3}, {Part::Chimney, {24, 14, 0}, 0, 4, 4, 26}}; break;
		case 1: w.parts = {{Part::Hall, {-8, 16, 0}, 0, 46, 24, 22}, {Part::Chimney, {24, 22, 0}, 0, 6, 6, 60}, {Part::Chimney, {24, 10, 0}, 0, 6, 6, 58}, {Part::Cooler, {44, -8, 0}, 0, 28, 28, 42}, {Part::Heap, {-26, -22, 0}, 0, 24, 18, 7}, {Part::Belt, {6, -13, 0}, 1.9, 28, 3, 12}, {Part::Office, {-42, 14, 0}, Pi / 2, 14, 9, 8}}; break;
		case 2: w.parts = {{Part::Barn, {-10, 14, 0}, 0, 22, 12, 9}, {Part::Barn, {16, 8, 0}, Pi / 2, 22, 12, 9.4}, {Part::Office, {-22, -4, 0}, Pi / 2, 12, 9, 7}, {Part::Silo, {5, 20, 0}, 0, 6, 6, 13}, {Part::Silo, {5, 12.5, 0}, 0, 6, 6, 12.2}, {Part::Yard, {0, -8, 0}, 0, 18, 14, 0}, {Part::Shed, {18, -14, 0}, 0, 10, 7, 4}}; break;
		default: w.parts = {{Part::Hall, {0, 8, 0}, 0, 26, 15, 17}, {Part::Silo, {18, 13, 0}, 0, 7, 7, 18}, {Part::Silo, {18, 5, 0}, 0, 7, 7, 18.6}, {Part::Silo, {26, 9, 0}, 0, 7, 7, 17.5}, {Part::Chimney, {-17, 13, 0}, 0, 4, 4, 24}, {Part::Shed, {-18, -8, 0}, Pi / 2, 12, 8, 5}, {Part::Yard, {2, -8, 0}, 0, 14, 10, 0}}; break;
	}
	const WorksLook look = BuildWorks(w);
	out = look.still;
	for (const Mover &m : look.moving) {
		if (m.least > 0 && run < 0) continue;
		Placement p = m.part;
		p.frame = MovedAt(m, std::max(run, 0.0));
		out.push_back(p);
	}
	if (which == 2) {
		/* Fields behind the farm, one for each time of the year. */
		constexpr Crop CROPS[] = {Crop::Ripe, Crop::Green, Crop::Harvested, Crop::Ploughed};
		for (int i = 0; i < 4; i++) {
			FieldArt field;
			const double x = i % 2 == 0 ? -44 : 4, y = 28 + (i / 2) * 31;
			const V3 c[] = {{x, y, 0}, {x + 45, y + (i % 2 == 0 ? 1.0 : -2.0), 0}, {x + 44, y + 28, 0}, {x + 1, y + 29, 0}};
			for (int k = 0; k < 4; k++) field.corner[k] = c[k];
			field.crop = run < 0 ? Crop::Meadow : CROPS[i];
			field.seed = 71 + i;
			for (const Placement &p : BuildField(field)) out.push_back(p);
			for (const Placement &p : BuildHedges(field)) out.push_back(p);
		}
	}
	return out;
}

} // namespace rv::art
