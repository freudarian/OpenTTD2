// Riverfold: rules that put the great works of towns together, also while they are being built. This runs in the game, and is safe on any thread. See great.h.
#include "rvart/great.h"
#include "rvart/place.h"
#include "rvart/wait.h"
#include <algorithm>

namespace rv::art {

namespace {

constexpr V3 PLAIN{1, 1, 1};
const V3 YELLOW = Rgb(0xF0AE2C);

class Work {
public:
	explicit Work(const GreatArt &art) : a(art), world(WorldOf(art.clime, art.dry)), step(std::clamp(art.step, 0, GREAT_STEPS - 1)), done((GreatStage(std::max(0, art.step), art.part) % GREAT_PARTS + 1) / (GREAT_PARTS + 1.0)), r(art.seed * 7 + 311), W(art.width), D(art.depth) {}

	SiteLook Run()
	{
		if (this->a.step < 0) { this->Wish(); return std::move(this->out); }
		if (this->a.kind != Great::Park) this->Plot();
		switch (this->a.kind) {
			case Great::MarketHall: this->Market(); break;
			case Great::Theatre: this->Theatre(); break;
			case Great::Stadium: this->Stadium(); break;
			case Great::Garden: this->Garden(); break;
			case Great::Museum: this->Museum(); break;
			case Great::Tower: this->Lookout(); break;
			default: this->Park(); break;
		}
		if (this->step < Done) this->Yard(); else this->Add(piece::WORD_SIGN, GreatBoard(this->a), this->a.company);
		return std::move(this->out);
	}

private:
	/** Dice for what must stay the same in all steps. The others depend on how many people and goods there are. */
	Random Own(int what) const { return Random(this->a.seed * 7 + 311 + what * 1009); }
	/** In which step a thing comes. */
	enum Stage : int { Goods, Found, Bones, Walls, Roofs, Done };
	const GreatArt &a;
	const int world, step;
	const double done; ///< Part of this step that is there.
	Random r;
	const double W, D;
	SiteLook out;

	Frame At(double x, double y, double z = 0, double yaw = 0) const { return this->a.frame.Moved({x, y, z}).Turned(yaw); }
	double Land(double x, double y) const { return this->a.ground ? this->a.ground(x, y) : 0; }
	Frame OnLand(double x, double y, double yaw = 0) const { return this->At(x, y, this->Land(x, y), yaw); }
	/** `order` from 0 to 1 is when it comes within its step. */
	bool There(int stage, double order = 0) const { return this->step > stage || (this->step == stage && order < this->done); }
	void Add(int piece, const Frame &f, V3 tint = PLAIN, V3 stretch = {1, 1, 1}, double scale = 1) { this->out.still.push_back({piece, f, scale, tint, stretch}); }
	void Put(int stage, double order, int piece, const Frame &f, V3 stretch = {1, 1, 1}, V3 tint = PLAIN, double scale = 1) { if (this->There(stage, order)) this->Add(piece, f, tint, stretch, scale); }
	/** A small thing on the finished plot. */
	void Set(int piece, double x, double y, double yaw = 0, double scale = 1, V3 tint = PLAIN) { this->Put(Done, 0, piece, this->a.kind == Great::Park ? this->OnLand(x, y, yaw) : this->At(x, y, .03, yaw), PLAIN, tint, scale); }
	void Lamp(V3 at, double size) { if (this->step == Done) this->out.marks.push_back({Mark::Kind::Lamp, this->a.frame.At(at), size}); }
	void Post(double x, double y) { this->Set(piece::STREET_LAMP, x, y); this->Lamp({x, y, 3.4 + (this->a.kind == Great::Park ? this->Land(x, y) : 0)}, 11); }
	void Flag(const Frame &f, double scale, V3 tint)
	{
		if (this->step == Done) this->Colours(f, scale, tint);
	}
	void Colours(const Frame &f, double scale, V3 tint)
	{
		this->Add(piece::FLAG_POLE, f, PLAIN, PLAIN, scale);
		this->out.moving.push_back({Mover::Way::Swing, {piece::FLAG, f.Moved({0, 0, 5.85 * scale}).Turned(this->r.In(-.6, .6)), scale, tint, PLAIN}, .22, .25, this->r.In(0, 9), 0});
	}
	/** The colour of its walls: each work has its own in each world. */
	V3 Paint() const
	{
		constexpr uint32_t ALL[GREAT_WORLDS][4] = {{0xC4694A, 0xC4694A, 0xF1DDB8, 0xB5583F}, {0xA5432F, 0xA5432F, 0xD9A441, 0x4F7185}, {0xEBCF9E, 0xE3B27A, 0xF4E6CC, 0xD99A6C}, {0x6FA99A, 0x6FA99A, 0xF0E3C8, 0xE0B04E}, {0xFFFFFF, 0xFFFFFF, 0xFFFFFF, 0xFFFFFF}};
		return Rgb(ALL[this->world][this->a.kind == Great::Garden ? 1 : static_cast<int>(this->a.kind) & 3]);
	}
	V3 Cloth(int i) const { constexpr uint32_t ALL[] = {0xD9483B, 0x3E8E6A, 0x2F6FA8, 0xE0A030}, TOY[] = {0xF27BA0, 0x4CB08A, 0x5B8BD9, 0xF7C948}; return Rgb((this->world == 4 ? TOY : ALL)[i & 3]); }
	int Tree(int i) const
	{
		constexpr int ALL[GREAT_WORLDS][4] = {{piece::OAK, piece::BEECH, piece::BIRCH, piece::BEECH}, {piece::SPRUCE, piece::PINE, piece::BIRCH, piece::SPRUCE}, {piece::PALM, piece::ACACIA, piece::CITRUS, piece::PALM}, {piece::PALM, piece::JUNGLE, piece::PALM, piece::JUNGLE}, {piece::LOLLY, piece::CONE, piece::LOLLY, piece::LOLLY}};
		return ALL[this->world][i & 3];
	}
	int Low() const { constexpr int ALL[] = {piece::BUSH, piece::BUSH, piece::CLAY_JARS, piece::FERN, piece::MOONBERRY}; return ALL[this->world]; }

	/* ---- Walls and roofs with their frame and scaffold. ---- */

	/** One bay of a wall: `f` is the middle of its foot with x outwards. */
	void Bay(const Frame &f, double k, double tall, double order, bool door = false, bool ground = true)
	{
		if (ground) this->Foot(f, k, order);
		const double high = GREAT_WALL * tall, wide = GREAT_BAY_WIDE * k;
		const bool wall = this->There(Walls, order);
		if (wall) this->Add((door ? piece::GREAT_ENTRY : piece::GREAT_BAY) + this->world, f, this->Paint(), {1, k, tall});
		else if (this->There(Bones, order)) {
			const bool wood = this->world == 1 || this->world == 3 || this->a.year < 1900; const int post = wood ? piece::POST_WOOD : piece::POST_STEEL, joist = wood ? piece::JOIST_WOOD : piece::JOIST_STEEL; const double t = wood ? 2 : 1.4;
			for (double y : {-.5, 0.0}) this->Add(post, f.Moved({-.3, y * wide, 0}), PLAIN, {t, t, high});
			for (double z : {.55, 1.0}) this->Add(joist, f.Moved({-.3, 0, high * z}), PLAIN, {t, wide, t});
			/* The wall grows in rows of bricks before it is whole. */
			if (this->step == Walls) for (int i = 0; i < 3; i++) this->Add(piece::BRICK_RUN, f.Moved({0, (i - 1) * wide / 3, .1}), this->Paint(), {1.4, wide / 6, 1.0 + .5 * ((i * 2 + static_cast<int>(order * 40)) % 3)});
		}
		/* The scaffold follows the work, and goes away while the roof is made. */
		if ((this->step == Walls && this->done > order - .25) || (this->step == Roofs && this->done < .35 + order * .6)) this->Scaffold(f, wide, high);
	}
	void Scaffold(const Frame &f, double wide, double high)
	{
		const V3 pole = this->a.year < 1950 ? Rgb(0xB58A56) : Rgb(0xA9B4BC), net = Rgb(this->a.year < 1960 ? 0xE6D8B4 : 0x4FA37A);
		const int levels = std::max(1, static_cast<int>(high / 2)), n = std::max(1, static_cast<int>(std::lround(wide / 2.6)));
		for (int i = 0; i < n; i++) for (int z = 0; z < levels; z++) {
			const Frame g = f.Moved({.35, (i + .5) * wide / n - wide / 2, z * high / levels}); const V3 size{1, wide / n / 2.5, high / levels / 2};
			this->Add(piece::SCAFFOLD, g, pole, size);
			if (z > 0 && this->r.Below(4) == 0) this->Add(piece::SCAFFOLD_NET, g, net, size);
			if (z > 0 && this->r.Below(9) == 0 && this->out.crew.size() < 30) this->out.crew.push_back({g.Moved({.7, 0, 0}).Turned(Pi), this->r.Chance(.7) ? Doing::Hammer : Doing::Sweep});
		}
	}
	/** The wall below the floor, down to the land. */
	void Foot(const Frame &f, double k, double order)
	{
		if (!this->There(Found, order)) return;
		const V3 d = f.o - this->a.frame.o; const double low = this->Land(Dot(d, this->a.frame.x), Dot(d, this->a.frame.y)) - Dot(d, this->a.frame.z);
		this->Add(piece::GREAT_FOOT + this->world, f.Moved({.02, 0, .02}), PLAIN, {1, k, std::max(.25, (.4 - low) / 2)});
	}
	/** A straight wall from a to b with the outside at the right of the way. `door` counts from a, and -1 is none. */
	void Wall(V3 p, V3 q, double tall, double from, double to, int door = -1, bool ground = true)
	{
		const V3 way = q - p; const double length = std::hypot(way.x, way.y), yaw = std::atan2(way.y, way.x) - Pi / 2;
		const int n = std::max(1, static_cast<int>(std::lround(length / GREAT_BAY_WIDE)));
		for (int i = 0; i < n; i++) { const V3 m = Mix(p, q, (i + .5) / n); this->Bay(this->At(m.x, m.y, p.z, yaw), length / n / GREAT_BAY_WIDE, tall, from + (to - from) * (i + .5) / n, i == door, ground); }
	}
	/** A box of walls. */
	void Box(double x0, double x1, double y0, double y1, double z, double tall, bool ground)
	{
		const V3 c[] = {{x1, y0, z}, {x1, y1, z}, {x0, y1, z}, {x0, y0, z}};
		for (int i = 0; i < 4; i++) {
			this->Wall(c[i], c[(i + 1) % 4], tall, i * .22, i * .22 + .25, -1, ground);
			this->Pillar(c[(i + 1) % 4], tall, .15 + i * .2, i * Pi / 2);
		}
	}
	void Pillar(V3 p, double tall, double order, double yaw = 0) { this->Put(Walls, order, piece::GREAT_PILLAR + this->world, this->At(p.x, p.y, p.z, yaw), {1.15, 1.15, tall}, this->Paint()); }
	/** A roof with its ridge from p to q, on walls whose top is at their z. */
	void Roof(V3 p, V3 q, double span, double from, double to)
	{
		const V3 way = q - p; const double length = std::hypot(way.x, way.y), yaw = std::atan2(way.y, way.x) - Pi / 2;
		const int n = std::max(1, static_cast<int>(std::lround(length / GREAT_BAY_WIDE)));
		for (int i = 0; i < n; i++) {
			const V3 m = Mix(p, q, (i + .5) / n); const Frame f = this->At(m.x, m.y, p.z, yaw); const double order = from + (to - from) * (i + .5) / n, k = length / n / GREAT_BAY_WIDE;
			if (this->There(Roofs, order)) this->Add(piece::GREAT_ROOF + this->world, f, this->Paint(), {span / 16, k, 1});
			else if (this->There(Walls, .3 + order * .7)) for (int j = 0; j < 4; j++) this->Add(piece::RAFTERS, f.Moved({0, ((j + .5) / 4 - .5) * GREAT_BAY_WIDE * k, 0}), PLAIN, {span / 2, 1.5 * k, 5.2});
		}
	}
	void Face(const Frame &f, double span, double order, bool name)
	{
		const double k = span / 16;
		for (int i = 0; i < 3; i++) this->Foot(f.Moved({0, (i - 1) * span / 3, 0}), span / 18, order);
		if (this->There(Walls, order)) this->Add(piece::GREAT_FACE + this->world, f, this->Paint(), {1, k, 1});
		else if (this->There(Bones, order)) { for (int i = 0; i <= 4; i++) this->Add(piece::POST_STEEL, f.Moved({-.3, (i / 4.0 - .5) * span, 0}), PLAIN, {1.6, 1.6, GREAT_WALL}); this->Add(piece::RAFTERS, f.Moved({-.3, 0, GREAT_WALL}).Turned(Pi / 2), PLAIN, {span / 2, 1, 5.5}); }
		if ((this->step == Walls && this->done > order - .2) || (this->step == Roofs && this->done < .5)) this->Scaffold(f.Moved({.3, 0, 0}), span * .96, GREAT_WALL + 2);
		if (this->step == Done && name) for (double y : {-5.55, 5.55}) this->out.marks.push_back({Mark::Kind::Lamp, f.At({1.2, y * k, 3.2}), 14});
	}
	void Tower(double x, double y, double order)
	{
		const Frame f = this->At(x, y);
		for (int i = 0; i < 4; i++) this->Foot(f.Turned(i * Pi / 2).Moved({2.5, 0, 0}), .85, order);
		if (this->There(Roofs, order)) {
			this->Add(piece::GREAT_TOWER + this->world, f, this->Paint());
			const double hour = this->Own(2).In(0, 2 * Pi);
			for (int i = 0; i < 4; i++) { const Frame c = f.Turned(i * Pi / 2).Moved({2.62, 0, GREAT_CLOCK}); this->Add(piece::WALL_CLOCK, c, PLAIN, PLAIN, 2.4); this->Add(piece::HAND_HOUR, c.Moved({.34, 0, 0}).Rolled(-hour), PLAIN, PLAIN, 2.4); this->Add(piece::HAND_MINUTE, c.Moved({.39, 0, 0}).Rolled(-hour * 12), PLAIN, PLAIN, 2.4); }
			this->Lamp({x, y, 19.5}, 14);
		} else if (this->There(Bones, order)) {
			const double high = this->step == Bones ? 8 : this->step == Walls ? 8 + 9 * this->done : 17;
			for (double kx : {-1.0, 1.0}) for (double ky : {-1.0, 1.0}) this->Add(piece::POST_STEEL, f.Moved({kx * 2.2, ky * 2.2, 0}), PLAIN, {1.5, 1.5, high});
			for (double z = 4; z <= high; z += 4) for (int i = 0; i < 4; i++) this->Add(piece::JOIST_STEEL, f.Turned(i * Pi / 2).Moved({2.2, 0, z}), PLAIN, {1.4, 4.4, 1.4});
			if (this->step >= Walls) for (int i = 0; i < 4; i++) this->Scaffold(f.Turned(i * Pi / 2).Moved({2.5, 0, 0}), 5, high);
		}
	}
	/** The dome over the middle, on a box of walls from `z0`, that hides where the roofs meet. */
	void Dome(double x, double y, double z0, double z1, double size, double order)
	{
		const double half = GREAT_CROWN * size * .96;
		if (this->There(Roofs, order)) {
			if (z1 - z0 > .5) for (int i = 0; i < 4; i++) {
				const Frame f = this->At(x, y, z0, i * Pi / 2);
				for (double k : {-.5, .5}) this->Add(piece::GREAT_BAY + this->world, f.Moved({half, k * half, 0}), this->Paint(), {1, half / GREAT_BAY_WIDE, (z1 - z0) / GREAT_WALL});
				this->Add(piece::GREAT_PILLAR + this->world, f.Moved({half, half, 0}), this->Paint(), {1, 1, (z1 - z0) / GREAT_WALL});
			}
			this->Deck(x - half + .2, x + half - .2, y - half + .2, y + half - .2, z1);
			this->Add(piece::GREAT_DOME + this->world, this->At(x, y, z1 + .25), this->Paint(), PLAIN, size);
			this->Lamp({x, y, z1 + 9 * size}, 20 * size);
		} else if (this->step == Roofs) { // Ribs of the dome.
			for (int i = 0; i < 4; i++) this->Add(piece::RAFTERS, this->At(x, y, z1, i * Pi / 4), PLAIN, {half, 1, half});
			for (int i = 0; i < 4; i++) for (double k : {-1.0, 1.0}) this->Add(piece::POST_STEEL, this->At(x, y, z0, i * Pi / 2).Moved({half, k * half * .95, 0}), PLAIN, {1.4, 1.4, z1 - z0});
		}
	}
	/** Flat roof in the colour of the world. */
	void Deck(double x0, double x1, double y0, double y1, double z)
	{
		const V3 tint[] = {Rgb(0xE8E0D0), Rgb(0xC9C4BA), Rgb(0xF2DFBC), Rgb(0xD8C49A), Rgb(0xFBE3C0)};
		const int nx = std::max(1, static_cast<int>(std::ceil((x1 - x0) / 6))), ny = std::max(1, static_cast<int>(std::ceil((y1 - y0) / 6)));
		for (int i = 0; i < nx; i++) for (int k = 0; k < ny; k++) this->Add(piece::FLAT_ROOF, this->At(x0 + (i + .5) * (x1 - x0) / nx, y0 + (k + .5) * (y1 - y0) / ny, z), tint[this->world], {(x1 - x0) / nx / 4, (y1 - y0) / ny / 4, 1});
	}

	/* ---- The plot. ---- */

	/** A level floor on stones, with steps to the street before the entrance. */
	double Drop() const { return std::clamp(-this->Land(this->D / 2, 0), 0.0, 3.0); } ///< From the floor to the street.
	double Steps() const { return this->Drop() < .25 ? 0 : this->Drop() * 1.95; } ///< How far they go into the plot.
	void Plot()
	{
		const double x1 = this->D / 2, y1 = this->W / 2, drop = this->Drop(), run = this->Steps(), gate = 6.5;
		const int nx = std::max(1, static_cast<int>(std::lround(this->D / 10))), ny = std::max(1, static_cast<int>(std::lround(this->W / 10)));
		for (int i = 0; i < nx; i++) for (int k = 0; k < ny; k++) {
			double lo = -x1 + i * this->D / nx, hi = lo + this->D / nx; const double a = -y1 + k * this->W / ny, b = a + this->W / ny;
			if (this->step == Done && this->a.kind == Great::Stadium && std::abs((lo + hi) / 2) - (hi - lo) / 2 < this->D / 2 - 24 && std::abs((a + b) / 2) - (b - a) / 2 < this->W / 2 - 24) continue; // The field.
			if (this->step < Done) { this->Add(piece::SITE_GROUND, this->At((lo + hi) / 2, (a + b) / 2, this->There(Found) ? -.04 : this->Land((lo + hi) / 2, (a + b) / 2), Pi * this->r.Below(2)), PLAIN, {(hi - lo + 1.8) / 10, (b - a + 1.8) / 10, 1}); continue; }
			auto tile = [&](double l, double h, double c, double d) { if (h - l <= .1 || d - c <= .1) return; if (this->a.kind == Great::Garden) this->Add(piece::GARDEN_LAWN, this->At((l + h) / 2, (c + d) / 2), this->Grass(), {(h - l) / 10, (d - c) / 10, 1}); else this->Add(piece::GREAT_GROUND + this->world, this->At((l + h) / 2, (c + d) / 2), PLAIN, {(h - l) / 10, (d - c) / 10, 1}); };
			if (hi > x1 - run && run > 0) { const double cut = std::max(lo, x1 - run); tile(lo, cut, a, b); tile(cut, hi, a, std::clamp(-gate, a, b)); tile(cut, hi, std::clamp(gate, a, b), b); } else tile(lo, hi, a, b);
		}
		/* Its edge, where the land is lower. */
		auto edge = [&](V3 p, V3 q) {
			const V3 way = q - p; const double length = std::hypot(way.x, way.y); if (length < .5) return;
			const int n = std::max(1, static_cast<int>(std::lround(length / GREAT_BAY_WIDE))); const double yaw = std::atan2(way.y, way.x) - Pi / 2;
			for (int i = 0; i < n; i++) { const V3 m = Mix(p, q, (i + .5) / n), o{std::cos(yaw), std::sin(yaw), 0}; double low = 0; for (double t : {0.0, .5, 1.0}) { const V3 at = Mix(p, q, (i + t) / n) + o * .3; low = std::min(low, this->Land(at.x, at.y)); }
				if (low < -.12) this->Put(Found, (i + .5) / n, piece::GREAT_FOOT + this->world, this->At(m.x, m.y, .03, yaw).Moved({-.16, 0, 0}), {1, length / n / GREAT_BAY_WIDE, (.35 - low) / 2}); }
		};
		if (run > 0) { edge({x1, -y1}, {x1, -gate}); edge({x1, -gate}, {x1 - run, -gate}); edge({x1 - run, -gate}, {x1 - run, gate}); edge({x1 - run, gate}, {x1, gate}); edge({x1, gate}, {x1, y1}); } else edge({x1, -y1}, {x1, y1});
		edge({x1, y1}, {-x1, y1}); edge({-x1, y1}, {-x1, -y1}); edge({-x1, -y1}, {x1, -y1});
		if (run > 0) this->Put(Walls, .5, piece::GRAND_STEPS, this->At(x1 - run + .1, 0, .04), {drop / 1.5, 2 * gate / 9.5, drop / 1.5});
	}

	/** Where a town would like to have it. */
	void Wish()
	{
		const double x1 = this->D / 2 - .4, y1 = this->W / 2 - .4;
		for (int side = 0; side < 4; side++) {
			const double half = side % 2 ? x1 : y1, away = side % 2 ? y1 : x1, yaw = side * Pi / 2, c = std::cos(yaw), s = std::sin(yaw); const int n = static_cast<int>(std::lround(half / 1.5));
			for (int i = 0; i < n; i++) {
				const double u = (i + .5) * 2 * half / n - half, x = away * c - u * s, y = away * s + u * c;
				const double low = this->Land(x + s * .75, y - c * .75), high = this->Land(x - s * .75, y + c * .75);
				this->Add(piece::PARK_LINE, this->At(x, y, (low + high) / 2 + .05, yaw + Pi / 2).Tipped(-std::atan2(high - low, 1.5)), PLAIN, {.34, 5, 1});
			}
		}
		this->Colours(this->OnLand(x1 - 1.5, 4), 1, this->Cloth(static_cast<int>(this->a.kind)));
	}

	/** What the player brought of the goods that the town asked for: a block at each side of the way in, that grows from the gate. */
	void Brought()
	{
		for (int k = 0; k < 2; k++) {
			const GreatGoods &g = this->a.goods[k]; if (!g.asked) continue;
			WaitArt lane; lane.along = [&, k](double s) { return this->OnLand(this->D / 2 - 3.2 - s, 1.5 + (k ? 5.4 : -5.4), Pi / 2); };
			lane.from = 0; lane.to = GREAT_HEAPS / 2 * 1.36; lane.goods = -.8; lane.goods2 = .8; lane.seed = this->a.seed + k;
			const Waiting pile{g.look, g.colour, HeapsOf(g.share)};
			for (const Placement &p : BuildWaiting(lane, std::span(&pile, 1))) this->out.still.push_back(p);
		}
	}

	/** Everything that lies and stands around while it is being built. */
	void Yard()
	{
		const double x1 = this->D / 2 - .4, y1 = this->W / 2 - .4; const bool park = this->a.kind == Great::Park, floor = !park && this->There(Found);
		auto on = [&](double x, double y, double yaw) { return floor ? this->At(x, y, .05, yaw) : this->OnLand(x, y, yaw); };
		const V3 paint = this->world == 4 ? Rgb(0xF27BA0) : Rgb(0x4D856B);
		/* A fence all around, open at the front for carts. */
		for (int side = 0; side < 4; side++) {
			const double half = side % 2 ? x1 : y1, away = side % 2 ? y1 : x1, yaw = side * Pi / 2; const int n = static_cast<int>(std::lround(2 * half / 3)); const double w = 2 * half / n;
			for (int i = 0; i < n; i++) {
				const double u = (i + .5) * w - half; if (side == 0 && std::abs(u) < 4.5) continue;
				const double c = std::cos(yaw), s = std::sin(yaw), x = away * c - u * s, y = away * s + u * c, ax = -s * w / 2, ay = c * w / 2;
				const double low = floor ? 0 : this->Land(x - ax, y - ay), high = floor ? 0 : this->Land(x + ax, y + ay);
				this->Add(piece::SITE_FENCE, this->At(x, y, (low + high) / 2, yaw).Rolled(std::atan2(high - low, w)), paint, {1, w / 2.5, 1});
			}
		}
		this->Add(piece::SITE_BOARD, on(x1 - .6, 7.5, 0), paint, PLAIN, 1.7);
		this->Add(piece::SITE_HUT, on(x1 - 3, -y1 + 4, Pi / 2), paint); this->Add(piece::SITE_HUT, on(x1 - 3, -y1 + 8.6, Pi / 2), Rgb(0x4F8FC0)); this->Add(piece::PRIVY, on(x1 - 1.6, -y1 + 12, Pi), paint);
		/* What the player brings: heaps along the front, that grow in step 0 and are used up later. */
		const int goods[] = {piece::STEEL_STACK, piece::PLANKS, piece::BRICK_PALLET, piece::STONES, piece::BRICK_PALLET, piece::PLANKS, piece::STEEL_STACK, piece::CEMENT_BAGS, piece::STONES, piece::BRICK_PALLET};
		const double full = this->step == Goods ? this->done : this->step >= Roofs ? .35 : 1;
		const bool asked = this->step == Goods && (this->a.goods[0].asked || this->a.goods[1].asked);
		if (asked) this->Brought();
		int i = 0; const double from = -y1 + 15, to = y1 - 3; const int n = asked ? 0 : std::max(4, static_cast<int>((to - from) / 5));
		for (int k = 0; k < n; k++) {
			const double y = from + (k + .5) * (to - from) / n; const int what = goods[i++ % 10]; const double turn = this->r.Around(.12);
			if (std::abs(y - 1.5) < 7.5 || (k * 7 % n) >= full * n) continue;
			const Frame f = on(x1 - 2.6, y, Pi / 2 + turn);
			if (what == piece::BRICK_PALLET) for (int q = 0; q < 4; q++) this->Add(what, f.Moved({(q % 2 - .5) * 1.4, (q / 2 - .5) * 1.2, 0}), this->world == 4 ? this->Cloth(k) : this->Paint());
			else this->Add(what, f, what == piece::STONES ? Rgb(0xD9CDB6) : PLAIN, PLAIN, what == piece::STEEL_STACK ? .75 : what == piece::STONES ? 1.1 : 1);
		}
		const bool machines = this->a.year >= 1935;
		auto digger = [&](double x, double y, double yaw) { std::vector<Placement> all; PoseDigger(on(x, y, yaw), 3 + this->r.In(0, 5), 0, all); for (const Placement &p : all) this->out.still.push_back(p); };
		auto work = [&](double x, double y, Doing doing) { this->out.crew.push_back({on(x, y, this->r.In(0, 6)), doing}); };
		if (this->step <= Found) for (int k = 0; k < 4; k++) {
			const double x = (k % 2 - .5) * this->D * .42, y = (k / 2 - .5) * this->W * .45; if (asked && x > 0) continue;
			this->Add(piece::EARTH_HEAP, on(x, y, k), PLAIN, PLAIN, this->step == Found ? 2.2 : 1.2);
			if (this->step == Found && machines && k % 3 != 1) digger(x + 5, y + 1, this->r.In(0, 6)); else work(x + 3.4, y, Doing::Shovel);
			work(x - 3, y + 2, k % 2 ? Doing::Point : Doing::Look);
		}
		for (int k = 0; k < 6; k++) if (const double y = -y1 + 14 + k * (2 * y1 - 18) / 6; !asked || std::abs(std::abs(y - 1.5) - 5.4) > 2) work(x1 - 6 - this->r.Unit(), y, k % 3 == 0 ? Doing::Point : k % 3 == 1 ? Doing::Hammer : Doing::Look);
		this->Add(piece::MIXER, on(x1 - 6.4, 9.5, Pi / 2), YELLOW);
		/* A crane at the side, above everything. */
		if (!park && this->step >= Bones && this->a.year >= 1905) {
			const Frame f = on(-x1 + 3, this->a.kind == Great::Stadium ? y1 - 3 : -y1 + 3, 0); const int PARTS = this->a.kind != Great::Tower ? 9 : this->step == Bones ? 14 : this->step == Walls ? 18 + static_cast<int>(this->done * 14) : 34; // It grows with the tower.
			this->Add(piece::CRANE_FOOT, f, YELLOW); for (int k = 0; k < PARTS; k++) this->Add(piece::CRANE_MAST, f.Moved({0, 0, 1.2 + k * 3.0}), YELLOW);
			this->out.moving.push_back({Mover::Way::Swing, {piece::TOWER_JIB, f.Moved({0, 0, 1.2 + PARTS * 3.0}).Turned(.6), 1, YELLOW, PLAIN}, .012, 1.4, this->r.Unit(), 0});
			this->out.marks.push_back({Mark::Kind::Lamp, f.At({0, 0, 1.2 + PARTS * 3.0 + 5}), 8});
		}
	}

	/* ---- The works. ---- */

	double Ridge() const { constexpr double ALL[] = {6.4, 9, 5.4, 7.6, 6.4}; return ALL[this->world]; } ///< As Rise(world, 0) in great_models.cpp.

	/** Two halls beside each other, with a higher one across them, a dome in the middle and a clock tower. */
	void Market()
	{
		const double x1 = this->D / 2 - 5.2, x0 = -this->D / 2 + 2.4, mid = (x0 + x1) / 2, span = (x1 - x0) / 2, y1 = this->W / 2 - 2.6, in = 8, z = GREAT_WALL;
		this->Slabs(x0, x1, -y1, y1);
		for (double k : {-1.0, 1.0}) {
			const double a = k < 0 ? -y1 : in, b = k < 0 ? -in : y1;
			this->Wall({x1, a}, {x1, b}, 1, k < 0 ? .0 : .3, k < 0 ? .3 : .6, 1); this->Wall({x0, b}, {x0, a}, 1, k < 0 ? .5 : .7, k < 0 ? .7 : .9);
			for (int hall = 0; hall < 2; hall++) { const double x = x0 + (hall + .5) * span; this->Face(this->At(x, k * y1, 0, k * Pi / 2), span, .45 + hall * .2, false); this->Roof({x, k * 1.0, z}, {x, k * y1, z}, span, k < 0 ? .0 : .3, k < 0 ? .4 : .7); }
			for (double x : {x0, x1}) this->Pillar({x, k * y1, 0}, 1.02, .5);
		}
		this->Face(this->At(x1 + 1.6, 0), 16, .35, true); this->Face(this->At(x0 - .3, 0, 0, Pi), 16, .8, false);
		this->Roof({x0 - .3, 0, z}, {x1 + 1.5, 0, z}, 16, .35, .75);
		this->Dome(mid, 0, z, z + this->Ridge() + .7, .74, .8);
		this->Tower(x1 + .6, -in - 2.7, .55);
		/* Stalls before it, below their own cloth, and goods from the country. */
		const int n = static_cast<int>((y1 - 13) / 3.6);
		for (double k : {-1.0, 1.0}) for (int i = 0; i < n; i++) { const double y = k * (13.4 + i * 3.6); this->Set(piece::STALL, x1 + 2.5, y, this->r.Around(.05), 1, this->Cloth(i + (k > 0 ? 1 : 0))); if (i % 2) this->Set(i % 4 == 1 ? piece::FRUIT_BOXES : piece::CRATES, x1 + 3.4, y + 1.8, this->r.In(0, 6)); }
		for (double k : {-1.0, 1.0}) { this->Post(x1 + 4.2, k * 9.6); this->Set(piece::FLOWER_STAND, x1 + 3.6, k * 11.3); this->Set(piece::BENCH, x1 + 4.4, k * (y1 - 2)); this->Flag(this->At(x1 + 4.3, k > 0 ? 7.6 : -12.4), 1.2, this->Cloth(k > 0 ? 0 : 2)); }
	}
	/** The floor of a building, that is poured in step 1 and seen until the roof is on. */
	void Slabs(double x0, double x1, double y0, double y1)
	{
		if (this->step >= Done) return;
		const int nx = static_cast<int>(std::ceil((x1 - x0) / 5)), ny = static_cast<int>(std::ceil((y1 - y0) / 5));
		for (int i = 0; i < nx; i++) for (int k = 0; k < ny; k++) this->Put(Found, (i * ny + k + .5) / (nx * ny), piece::SITE_SLAB, this->At(x0 + (i + .5) * (x1 - x0) / nx, y0 + (k + .5) * (y1 - y0) / ny, .06), {(x1 - x0) / nx * .985, (y1 - y0) / ny * .985, 1});
	}

	/** A front with a great face between two wings, a round hall with a dome, and a high house for the stage. */
	void Theatre()
	{
		const double x1 = this->D / 2 - 11.5, x0 = -this->D / 2 + 1.2, y1 = this->W / 2 - 3, z = GREAT_WALL, foyer = 13, stage = (x1 - x0) * .30, xf = x1 - foyer, xs = x0 + stage, side = this->W * .27, high = 1.62;
		this->Slabs(x0, x1, -y1, y1);
		/* The foyer. Its roof lies along the street. */
		for (double k : {-1.0, 1.0}) {
			this->Wall(k < 0 ? V3{x1, -y1} : V3{x1, 7.8}, k < 0 ? V3{x1, -7.8} : V3{x1, y1}, 1, .0, .3); this->Wall(k < 0 ? V3{xf, -side} : V3{xf, y1}, k < 0 ? V3{xf, -y1} : V3{xf, side}, 1, .3, .4);
			this->Face(this->At((x1 + xf) / 2, k * y1, 0, k * Pi / 2), foyer, .35, false); for (double x : {xf, x1}) this->Pillar({x, k * y1, 0}, 1.02, .4);
		}
		this->Roof({(x1 + xf) / 2, -y1, z}, {(x1 + xf) / 2, y1, z}, foyer, .1, .45);
		this->Face(this->At(x1 + 2.6, 0), 17, .25, true); this->Roof({xf, 0, z}, {x1 + 2.5, 0, z}, 17, .2, .4);
		for (double k : {-1.0, 1.0}) this->Wall(k < 0 ? V3{x1, -8.3} : V3{x1 + 2.6, 8.3}, k < 0 ? V3{x1 + 2.6, -8.3} : V3{x1, 8.3}, 1, .2, .25);
		/* The hall with the seats. */
		const double top = z * high, mid = (xf + xs) / 2, size = std::min((xf - xs) / 2, side) / GREAT_CROWN * .94;
		this->Box(xs, xf, -side, side, 0, high, true);
		if (this->There(Roofs, .5)) this->Deck(xs, xf, -side, side, top - .1);
		this->Dome(mid, 0, top, top + .3, size, .75);
		/* The house above the stage. */
		this->Box(x0, xs, -side * .82, side * .82, 0, 2.1, true);
		this->Roof({(x0 + xs) / 2, -side * .82, z * 2.1}, {(x0 + xs) / 2, side * .82, z * 2.1}, stage, .5, .9);
		for (double k : {-1.0, 1.0}) this->Put(Roofs, .5, piece::GREAT_FACE + this->world, this->At((x0 + xs) / 2, k * (side * .82 - .3), z * 1.1, k * Pi / 2), {1, stage / 16, 1}, this->Paint());
		/* Before it a square with a fountain, statues, posters and lamps. */
		const double x = this->D / 2 - 4.6;
		for (double k : {-1.0, 1.0}) {
			this->Set(OfWorld(piece::STATUE, this->a.clime, this->a.dry), x + .8, k * 7.6, 0, .9); this->Set(piece::NOTICE, x1 + 1.4, k * 10.2, 0, 1.2); this->Set(piece::AD_COLUMN, x + 1, k * (y1 - 1.2)); this->Post(x + 2.2, k * 9.6); this->Post(x1 + 3, k * (y1 - .6));
			this->Set(piece::FOUNTAIN, x - .4, k * 13.2, 0, .8); if (this->step == Done) this->out.moving.push_back({Mover::Way::Lift, {piece::SPOUT, this->At(x - .4, k * 13.2, 2.05), .8, PLAIN, PLAIN}, .35, .12, 0, 0});
			this->Set(piece::BENCH, x + 3, k * 16); for (int i = 0; i < 3; i++) this->Set(this->Tree(i * 2), -this->D / 2 + 4 + i * 11, k * (this->W / 2 - 2.2), this->r.In(0, 6), .55);
			for (int i = 0; i < 2; i++) this->Set(piece::FLOWER_RING, x1 + 1.4, k * (12.6 + i * 3.4), 0, 1.3); this->Flag(this->At(x + 3.4, k * 11.4), 1.3, this->Cloth(k > 0 ? 1 : 3));
		}
	}

	/* ---- The three larger ones: in large pieces, each cut into walls and roof. ---- */

	V3 Grass() const { constexpr uint32_t ALL[] = {0x8FB55A, 0x7F9E62, 0xDDBB82, 0x5F9A48, 0xA8DE8C}; return Rgb(ALL[this->world]); }
	struct Block { double x0, x1, y0, y1, cut; }; ///< On the ground, and where its walls end and its roof begins.
	/** One house: poured floor, frame, walls with scaffolds, rafters and roof. `low` and `top` are its two pieces. */
	void House(const Block &b, double order, int low, int top, V3 at, double size, V3 tint = PLAIN)
	{
		this->Slabs(b.x0, b.x1, b.y0, b.y1);
		const double high = b.cut, wx = b.x1 - b.x0, wy = b.y1 - b.y0, mx = (b.x0 + b.x1) / 2, my = (b.y0 + b.y1) / 2; const bool walls = this->There(Walls, order), roof = this->There(Roofs, order);
		if (walls) this->Add(low, this->At(at.x, at.y, at.z), tint, PLAIN, size);
		if (roof) this->Add(top, this->At(at.x, at.y, at.z), tint, PLAIN, size);
		const bool wood = this->world == 1 || this->world == 3; const int post = wood ? piece::POST_WOOD : piece::POST_STEEL, joist = wood ? piece::JOIST_WOOD : piece::JOIST_STEEL; const double t = wood ? 2 : 1.5;
		const int nx = std::max(2, static_cast<int>(wx / 5.5)), ny = std::max(2, static_cast<int>(wy / 5.5));
		if (!walls && this->There(Bones, order)) {
			for (int i = 0; i <= nx; i++) for (int k = 0; k <= ny; k++) if (i % nx == 0 || k % ny == 0 || (i + k) % 2) this->Add(post, this->At(b.x0 + wx * i / nx, b.y0 + wy * k / ny, .06), PLAIN, {t, t, high});
			if (this->There(Bones, order + .14)) for (double z : {.5, 1.0}) { for (int k = 0; k <= ny; k++) this->Add(joist, this->At(mx, b.y0 + wy * k / ny, high * z, Pi / 2), PLAIN, {t, wx, t}); for (int i = 0; i <= nx; i++) this->Add(joist, this->At(b.x0 + wx * i / nx, my, high * z), PLAIN, {t, wy, t}); }
		}
		/* Planks over the walls, and then the rafters, until the roof comes. */
		if (this->There(Walls, order + .14) && !roof) for (int i = 0; i < nx; i++) for (int k = 0; k < ny; k++) this->Add(piece::SITE_SLAB, this->At(b.x0 + wx * (i + .5) / nx, b.y0 + wy * (k + .5) / ny, high - .15), PLAIN, {wx / nx * .97, wy / ny * .97, 1});
		if (this->step == Roofs && !roof) for (int k = 0; k < ny; k++) this->Add(piece::RAFTERS, this->At(mx, b.y0 + wy * (k + .5) / ny, high), PLAIN, {wx / 2, 1, std::min(6.0, wx * .3)});
		if ((this->step == Walls && this->done > order - .25) || (this->step == Roofs && this->done < .35 + order * .6)) { this->Scaffold(this->At(b.x1 + .6, my), wy, high); this->Scaffold(this->At(b.x0 - .6, my, 0, Pi), wy, high); this->Scaffold(this->At(mx, b.y1 + .6, 0, Pi / 2), wx, high); this->Scaffold(this->At(mx, b.y0 - .6, 0, -Pi / 2), wx, high); }
	}
	/** Things on a square, but none before the board. */
	void Stands(int piece, double x, double y, double yaw = 0, double scale = 1, V3 tint = PLAIN) { const V3 d = GreatBoard(this->a).o - this->a.frame.At({x, y, 0}); if (std::abs(Dot(d, this->a.frame.x)) > 1.6 || std::abs(Dot(d, this->a.frame.y)) > 2.4) this->Set(piece, x, y, yaw, scale, tint); }

	/** Glass houses in a row, the shape of each world, before them a lake with lilies between eight beds. */
	void Garden()
	{
		const double k = std::min(this->D / 80, this->W / 110), hx = -16 * k, top = this->D / 2 - this->Steps(), front = std::min(34 * k, top - 3);
		/* Where the houses at the sides stand: beside the middle, and at the ends. */
		constexpr double Y[2][GREAT_WORLDS] = {{20.5, 20, 24, 27, 20}, {36, 37.5, 41.5, 45.6, 38}}, X[2][GREAT_WORLDS] = {{0, -2, 0, -3, 3}, {0, 0, 0, 3.5, 0}}, HALF[3][GREAT_WORLDS][2] = {{{11, 11}, {12, 9}, {11, 11}, {11, 11}, {7, 7}}, {{6.5, 8}, {7, 10}, {6, 6}, {8, 8}, {5, 5}}, {{6, 6}, {9.5, 6}, {5, 5}, {2.4, 2.4}, {4.4, 4.4}}};
		constexpr uint32_t POTS[] = {0xF7C948, 0x5B8BD9, 0xE9536F, 0x4CB08A, 0xE9536F};
		for (int i = 0; i < 5; i++) {
			const int kind = (i + 1) / 2; const double e = i % 2 ? 1 : -1, x = hx + (kind ? X[kind - 1][this->world] * k : 0), y = kind ? e * Y[kind - 1][this->world] * k : 0, rx = HALF[kind][this->world][0] * k, ry = HALF[kind][this->world][1] * k;
			this->House({x - rx, x + rx, y - ry, y + ry, LARGE_CUTS[kind][this->world] * k}, .08 + i * .17, piece::GLASS_MAIN + kind * 10 + this->world, piece::GLASS_MAIN_TOP + kind * 10 + this->world, {x, y, 0}, k, this->world == 4 ? Rgb(POTS[i]) : PLAIN);
			/* Palms below the nets of the desert and the rainforest. */
			if (this->world == 2 || (this->world == 3 && kind < 2)) { const double in = (this->world == 2 ? kind == 0 ? 7.7 : kind == 1 ? 4.6 : 3.8 : kind ? 6.6 : 9) * k; for (int n = 0; n < (kind ? 6 : 11); n++) { const double q = n ? in * (n % 4 ? 1 : .35) : 0; this->Put(Roofs, .8, n % 3 == 1 ? (this->world == 2 ? piece::CITRUS : piece::JUNGLE) : piece::PALM, this->At(x + q * std::cos(n * 2.4), y + q * std::sin(n * 2.4), .06, n), PLAIN, PLAIN, (kind ? .8 : 1.15) * k); } }
			this->Lamp({x + rx, y, 5}, 16);
		}
		this->Put(Roofs, .7, piece::GARDEN_THING + this->world, this->world == 1 ? this->At(hx - 18 * k, 0) : this->world == 3 ? this->At(hx, 0) : this->world == 4 ? this->At(20 * k, 46 * k) : this->At(4.5 * k, 0, .06), PLAIN, PLAIN, k);
		auto path = [&](double x0, double x1, double y0, double y1) { const int nx = std::max(1, static_cast<int>(std::lround((x1 - x0) / 10))), ny = std::max(1, static_cast<int>(std::lround((y1 - y0) / 10))); for (int i = 0; i < nx; i++) for (int n = 0; n < ny; n++) this->Put(Roofs, .2 + .6 * (n + .5) / ny, piece::GREAT_GROUND + this->world, this->At(x0 + (i + .5) * (x1 - x0) / nx, y0 + (n + .5) * (y1 - y0) / ny, .05), {(x1 - x0) / nx / 10, (y1 - y0) / ny / 10, 1}); };
		path(0, 9 * k, -42 * k, 42 * k); path(30 * k, std::max(front, 30 * k + 3), -42 * k, 42 * k); if (top - front > .5) path(std::max(front, 30 * k + 3), std::max(top, 30 * k + 3.5), -3.2, 3.2);
		for (double e : {-1.0, 1.0}) { path(9 * k, 30 * k, (e > 0 ? 7 : -11) * k, (e > 0 ? 11 : -7) * k); path(9 * k, 30 * k, (e > 0 ? 38 : -42) * k, (e > 0 ? 42 : -38) * k); }
		this->Put(Walls, .6, piece::GARDEN_BASIN + this->world, this->At(19.5 * k, 0, .02), PLAIN, PLAIN, k);
		for (double e : {-1.0, 1.0}) for (int i = 0; i < 4; i++) this->Set((i + (e > 0 ? 0 : 1)) % 2 ? piece::GARDEN_BED + this->world : piece::GARDEN_ROWS + this->world, (14.4 + (i / 2) * 10.2) * k, e * (17.6 + (i % 2) * 13.6) * k, e > 0 ? 0 : Pi, k);
		const double gate = top - 1.5; this->Put(Walls, .8, piece::GREAT_GATE + this->world, this->At(gate, 0, .04), PLAIN, this->Paint());
		for (double e : {-1.0, 1.0}) { for (int i = 0; i < 5; i++) { const double x = 32.4 * k, y = e * (9 + i * 7.6) * k; if (i % 2) this->Stands(piece::BENCH, x - 1.2, y, Pi); else { this->Post(x, y); } } for (int i = 0; i < 3; i++) this->Set(piece::ROSE_ARCH, (11.2 + i * 8) * k, e * 9 * k, 0, 1.1); for (int i = 0; i < 3; i++) { this->Post(1 * k, e * (9 + i * 14) * k); this->Set(piece::FLOWER_RING, 1 * k, e * (15.6 + i * 13) * k, 0, 1.3); } }
		/* Trees at the sides and behind, and a border around it all. */
		for (double e : {-1.0, 1.0}) for (int i = 0; i < 9; i++) { const double x = (32 - i * 8.2) * k, y = e * (this->W / 2 - 4.2 - (i % 2) * 1.5); if (this->world == 4 && e > 0 && i < 3) continue; this->Put(Roofs, i / 9.0, this->Tree(i), this->At(x, y, .02, i * 1.7), PLAIN, PLAIN, (.74 + .05 * (i % 4)) * k); if (i % 3 == 1) this->Set(this->Low(), x + 3.6 * k, y - e * 1.4); }
		for (int i = 0; i < 12; i++) if (const double y = (-44 + i * 8) * k; this->world != 1 || std::abs(y) > 9 * k) this->Put(Roofs, i / 12.0, this->Tree(i * 3 + 1), this->At(-this->D / 2 + 3.6, y, .02, i), PLAIN, PLAIN, .76 * k);
		const int fence = this->world == 2 ? piece::MUD_WALL : this->world == 4 ? piece::PICKETS_LONG : piece::HEDGE_LONG; const double unit = this->world == 2 ? 3 : 6;
		auto run = [&](V3 p, V3 q) { const V3 way = q - p; const double length = std::hypot(way.x, way.y); const int n = std::max(1, static_cast<int>(std::lround(length / unit))); for (int i = 0; i < n; i++) { const V3 m = Mix(p, q, (i + .5) / n); this->Put(Roofs, (i % 5) / 5.0, fence, this->At(m.x, m.y, .02, std::atan2(way.y, way.x) - Pi / 2), {1, length / n / unit * 1.01, 1}, this->world == 2 ? Rgb(0xF1E2C6) : PLAIN); } };
		const double x1 = this->D / 2 - .5, y1 = this->W / 2 - .5; run({x1, -y1, 0}, {x1, -6.7, 0}); run({x1, 6.7, 0}, {x1, y1, 0}); run({x1, y1, 0}, {-x1, y1, 0}); run({-x1, y1, 0}, {-x1, -y1, 0}); run({-x1, -y1, 0}, {x1, -y1, 0});
	}

	/** A middle and two sides, and before them a square with something to look at. */
	void Museum()
	{
		const double k = std::min(this->D / 60, this->W / 90);
		constexpr double X[GREAT_WORLDS][2] = {{-24, 6}, {-23, 11}, {-21, 3}, {-24, 12}, {-22, 8}}; ///< Of the walls.
		for (int i = 0; i < 3; i++) {
			const double e = i == 1 ? 1 : i == 2 ? -1 : 0, y0 = i == 0 ? -9.5 : e > 0 ? 13 : -36, y1 = i == 0 ? 9.5 : e > 0 ? 36 : -13;
			this->House({X[this->world][0] * k, std::min(X[this->world][1], i && this->world == 1 ? 5.0 : 99) * k, y0 * k, y1 * k, LARGE_CUTS[3 + i][this->world] * k}, .1 + i * .26, piece::MUSEUM_MAIN + i * 10 + this->world, piece::MUSEUM_MAIN_TOP + i * 10 + this->world, {0, e * MUSEUM_SIDE * k, 0}, k);
			this->Lamp({X[this->world][1] * k + 2, e * 24 * k, 6}, 18);
		}
		this->Set(piece::MUSEUM_THING + this->world, 21.5 * k, -26 * k, this->world == 4 ? -.9 : 0, k);
		for (double e : {-1.0, 1.0}) {
			for (int i = 0; i < 4; i++) { if (i != 1 || e > 0) this->Post(27.6 * k, e * (14 + i * 9.4) * k); if (i || e > 0) this->Stands(piece::BENCH, 25 * k, e * (17 + i * 8) * k); }
			for (int i = 0; i < 5; i++) this->Put(Roofs, .15 + i * .15, this->Tree(i * 2), this->At((23 - i * 11.5) * k, e * 42 * k, .03, i), PLAIN, PLAIN, .72 * k);
			for (int i = 0; i < 3; i++) if (e > 0) this->Set(piece::FLOWER_RING, 20 * k, (24 + i * 6) * k, 0, 1.4);
			if (this->world == 2) for (int i = 0; i < 2; i++) this->Set(piece::PALM, (18.5 + i * 7) * k, e * 4.6 * k, i, .9 * k);
			for (int i = 0; i < 2; i++) this->Flag(this->At(26.4 * k, e * (11.4 + i * 3) * k, .03), 1.5, this->Cloth(i + (e > 0 ? 2 : 0)));
		}
	}

	/** One tower in four pieces, that rises with its crane. */
	void Lookout()
	{
		const double k = std::clamp(std::min(this->D, this->W) / 50, .8, 1.1); constexpr double ORDER[] = {.08, .36, .66};
		this->Slabs(-13 * k, 13 * k, -13 * k, 13 * k);
		double high = 0;
		for (int i = 0; i < 3; i++) if (this->There(Walls, ORDER[i])) { this->Add(piece::VIEW_TOWER + i * 5 + this->world, this->At(0, 0, .02), PLAIN, PLAIN, k); high = TOWER_CUTS[i][this->world] * k; }
		const bool whole = this->There(Roofs, .5);
		if (whole) this->Add(piece::VIEW_TOWER_TOP + this->world, this->At(0, 0, .02), PLAIN, PLAIN, k);
		else if (this->There(Bones)) { /* Steel that is always one floor ahead of the walls. */
			const double half = 2.6 * k; const int first = static_cast<int>(high / 4), last = first + (this->step == Bones ? 1 + static_cast<int>(this->done * 5) : 2 + static_cast<int>(this->done * (GREAT_PARTS + 1)) % 2);
			for (int i = first; i < last; i++) for (int side = 0; side < 4; side++) { const Frame f = this->At(0, 0, i * 4.0, side * Pi / 2); this->Add(piece::POST_STEEL, f.Moved({half, half, 0}), PLAIN, {1.8, 1.8, 4}); this->Add(piece::JOIST_STEEL, f.Moved({half, 0, 4}), PLAIN, {1.6, 2 * half, 1.6}); }
			if (high > 0) this->Add(piece::SITE_SLAB, this->At(0, 0, high - .1), PLAIN, {2.6 * half, 2.6 * half, 1});
			for (int side = 0; side < 4; side++) this->Scaffold(this->At(0, 0, std::max(0.0, high - 6), side * Pi / 2).Moved({(high > 0 ? 7.4 : 4.6) * k, 0, 0}), (high > 0 ? 12 : 8) * k, 8);
			if (this->step == Roofs) for (int i = 0; i < 8 * this->done; i++) this->Add(piece::RAFTERS, this->At(0, 0, high, i * Pi / 4), PLAIN, {5 + 4 * this->done, 1, 5});
		}
		if (this->step == Done) this->out.marks.push_back({Mark::Kind::Lamp, this->a.frame.At({0, 0, (this->world == 0 ? 131 : 104) * k}), 12});
		this->Lamp({0, 0, TOWER_CUTS[2][this->world] * k + 10}, 30);
		for (double e : {-1.0, 1.0}) {
			const double x1 = this->D / 2, y1 = this->W / 2;
			for (int i = 0; i < 4; i++) { this->Put(Roofs, .6 + i * .1, this->Tree(i), this->At((i / 3.0 - .5) * (this->D - 8), e * (y1 - 3), .03, i), PLAIN, PLAIN, .7); if (i) this->Post(x1 - 3, e * (4 + i * 5) * k); }
			for (int i = 0; i < 2; i++) { const double y = e * (11 + i * 6) * k; this->Stands(piece::BENCH, x1 - 5.6, y); this->Set(piece::CAFE_SET, (11 - i * 7) * k, e * 17.6 * k, i); this->Set(piece::PARASOL, (11 - i * 7) * k, e * 17.6 * k, 0, 1, this->Cloth(i)); }
			this->Set(piece::FLOWER_RING, 14.6 * k, e * 16.4 * k, 0, 1.4);
		}
	}

	/** An oval of stands with round corners, and a hall as its entrance between two towers. */
	void Stadium()
	{
		constexpr double OUT = GREAT_STAND + GREAT_TURN; const double hx = (this->D - 9) / 2, hy = this->W / 2 - 1.5, sx = hx - OUT, sy = hy - OUT, cx = -3.2, tall = 1.42;
		const V3 club = this->world == 4 ? Rgb(0x5B8BD9) : this->Cloth(this->Own(1).Below(4));
		int n = 0; const int all = 2 * (static_cast<int>(std::lround(2 * sx / 6)) + static_cast<int>(std::lround(2 * sy / 6))) + 24;
		auto part = [&](const Frame &field, double k, bool round, bool open) {
			const double order = (n++ + .5) / all; const int piece = (round ? piece::GREAT_SEATS_ROUND : piece::GREAT_SEATS) + this->world;
			const Frame back = round ? field.Moved({-(OUT * std::cos(Pi / 24) - GREAT_TURN), 0, 0}).Turned(Pi) : field.Moved({-GREAT_STAND, 0, 0}).Turned(Pi); const double wide = round ? 2 * OUT * std::sin(Pi / 24) / GREAT_BAY_WIDE : k;
			if (!open) this->Bay(back, wide, tall, order, n % 5 == 3); else this->Foot(back, wide, order);
			/* The seats come with the walls, and the whole piece with its roof only in the step of the roofs. Until then its steps lie bare. */
			if (this->There(Roofs, order)) { this->Add(piece, field, club, {1, round ? 1 : k, 1}); if (this->step == Done && n % 3 == 0) this->out.marks.push_back({Mark::Kind::Lamp, field.At({-4, 0, 14}), 26}); return; }
			if (this->There(Found, order)) this->Add(piece::SITE_SLAB, field.Moved({-GREAT_STAND / 2, 0, .02}), PLAIN, {GREAT_STAND, wide * 4.4, 1});
			if (!this->There(Bones, order)) return;
			const bool seats = this->There(Walls, order);
			for (double x : {-3.0, -8.0, -13.0, -18.5}) for (double y : {-.4, .4}) this->Add(piece::POST_STEEL, field.Moved({x, y * wide * 6 * (round ? (GREAT_TURN - x) / OUT : 1), 0}), PLAIN, {1.3, 1.3, -x * .56 - .4});
			for (int i = 0; i < 10; i++) { const double x = -2.4 - i * 1.8, w = wide * 6 * (round ? (GREAT_TURN - x) / OUT : 1); if (seats) this->Add(piece::SITE_SLAB, field.Moved({x, 0, -x * .56 - .2}), PLAIN, {1.7, w * .97, 2.2}); else if (i % 2) this->Add(piece::JOIST_STEEL, field.Moved({x, 0, -x * .56 - .3}), PLAIN, {1.2, w, 1.2}); }
		};
		for (int side = 0; side < 4; side++) {
			const double yaw = side * Pi / 2, half = side % 2 ? sx : sy, away = (side % 2 ? sy : sx) + GREAT_TURN; const int m = std::max(1, static_cast<int>(std::lround(2 * half / 6)));
			for (int i = 0; i < m; i++) { const double u = (i + .5) * 2 * half / m - half; part(this->At(cx, 0, 0, yaw).Moved({away, u, 0}).Turned(Pi), 2 * half / m / 6, false, side == 0 && std::abs(u) < 7); }
			const Frame corner = this->At(cx, 0, 0, yaw).Moved({side % 2 ? sy : sx, half, 0});
			for (int i = 0; i < 6; i++) part(corner.Turned((i + .5) * Pi / 12).Moved({GREAT_TURN, 0, 0}).Turned(Pi), 1, true, false);
		}
		/* The entrance. */
		const double x1 = cx + hx, face = x1 + 5.2;
		this->Face(this->At(face, 0), 16, .15, true); this->Roof({x1 - 1, 0, GREAT_WALL}, {face - .1, 0, GREAT_WALL}, 16, .1, .2);
		this->Wall({x1, -7.8}, {face, -7.8}, 1, .1, .2); this->Wall({face, 7.8}, {x1, 7.8}, 1, .1, .2);
		for (double k : {-1.0, 1.0}) { this->Tower(face - 2.7, k * 10.7, .3); this->Set(piece::KIOSK, face - .5, k * 17); this->Set(piece::KIOSK, face - .5, k * 22, 0, 1, this->Cloth(1)); for (int i = 0; i < 4; i++) { this->Flag(this->At(face - .2, k * (27 + i * 7)), 1.4, i % 2 ? club : PLAIN); if (i < 3) this->Set(this->Tree(i), face - .6, k * (30.5 + i * 7), this->r.In(0, 6), .5); } this->Post(face + .4, k * 14); }
		/* The field: grass in stripes, lines and goals along x. */
		const double fx = sx + GREAT_TURN, fy = sy + GREAT_TURN; const int nx = std::max(2, static_cast<int>(std::lround(fy / 4))), ny = std::max(2, static_cast<int>(std::lround(fx / 4)));
		const V3 light = this->world == 4 ? Rgb(0xD8F5DC) : PLAIN;
		if (this->There(Roofs, .6)) for (int i = 0; i < nx; i++) for (int k = 0; k < ny; k++) this->Add(piece::LAWN, this->At(cx - fx + (k + .5) * 2 * fx / ny, -fy + (i + .5) * 2 * fy / nx), i % 2 ? Rgb(0xDDE8C8) : light, {2 * fx / ny / 8, 2 * fy / nx / 8, 1});
		if (this->step < Done) return;
		const double ly = fy - 3.4, lx = fx - 2.8;
		auto line = [&](V3 p, V3 q) { const double length = Len(q - p); const int parts = std::max(1, static_cast<int>(std::lround(length / 5))); for (int i = 0; i < parts; i++) { const V3 m = Mix(p, q, (i + .5) / parts); this->Add(piece::PARK_LINE, this->At(m.x + cx, m.y, .035, std::atan2(q.y - p.y, q.x - p.x)), PLAIN, {length / parts / 5, 1, 1}); } };
		for (double k : {-1.0, 1.0}) {
			line({-lx, k * ly}, {lx, k * ly}); line({k * lx, -ly}, {k * lx, ly}); line({-9, k * ly}, {-9, k * (ly - 9)}); line({9, k * ly}, {9, k * (ly - 9)}); line({-9, k * (ly - 9)}, {9, k * (ly - 9)});
			this->Add(piece::GOAL, this->At(cx, k * ly, .03, -k * Pi / 2));
			for (double q : {-1.0, 1.0}) { const double x = cx + q * (sx + 15.8), y = k * (sy + 15.8); this->Add(piece::LIGHT_MAST, this->At(x, y, 11, std::atan2(-y, cx - x)), PLAIN, PLAIN, 1.25); this->out.marks.push_back({Mark::Kind::Lamp, this->At(x - q * 8, y - k * 8, 24).o, 60}); }
			this->Add(piece::SCORE_BOARD, this->At(cx, k * (fy + 15.5), 15.8, -k * Pi / 2), club, PLAIN, 1.3);
		}
		line({-lx, 0}, {lx, 0}); this->Add(piece::CIRCLE, this->At(cx, 0, .035));
	}

	/** A lake with a bridge and boats, a pavilion, roses, a place to play, and trees around it all. */
	void Park()
	{
		const double kx = this->D / 70, ky = this->W / 90, k = std::min(kx, ky), lx = -4 * kx, ly = 18 * ky;
		/* The lake lies at its highest bank, with a wall where the land goes down. */
		double z = -1e9; for (int i = 0; i < 16; i++) for (double q : {.0, .5, 1.0}) z = std::max(z, this->Land(lx + 10 * k * q * std::cos(i * Pi / 8), ly + 15 * k * q * std::sin(i * Pi / 8)) + .02); // The land needs no hole.
		if (this->There(Found, .7)) this->Add(piece::GREAT_LAKE, this->At(lx, ly, z), PLAIN, {k, k, 1}); else if (this->There(Goods)) for (double q : {-1.0, 1.0}) this->Add(piece::SITE_GROUND, this->OnLand(lx, ly + q * 6 * k), PLAIN, {1.7 * k, 1.3 * k, 1});
		for (int i = 0; i < 16; i++) { const double t = (i + .5) * Pi / 8, x = lx + 10.9 * k * std::cos(t), y = ly + 16.2 * k * std::sin(t), drop = z - this->Land(x, y); if (drop > .55) this->Put(Found, .5, piece::GREAT_FOOT + this->world, this->At(x, y, z + .02, std::atan2(std::sin(t) * 10.9, std::cos(t) * 16.2)), {1, k * .98, (drop + .4) / 2}); }
		/* Paths of paving that follow the land: a round one, one from the gate, and one to each side. */
		struct Zone { double x, y, r; };
		std::vector<Zone> taken{{lx, ly - 7 * k, 11.5 * k}, {lx, ly + 7 * k, 11.5 * k}};
		const auto path = [&](V3 p, V3 q, double wide, double order) {
			const double length = std::hypot(q.x - p.x, q.y - p.y), yaw = std::atan2(q.y - p.y, q.x - p.x); const int n = std::max(1, static_cast<int>(std::lround(length / 3.5)));
			for (int i = 0; i < n; i++) {
				const V3 m = Mix(p, q, (i + .5) / n); const double h = length / n / 2, c = std::cos(yaw), s = std::sin(yaw);
				const double along = std::atan2(this->Land(m.x + c * h, m.y + s * h) - this->Land(m.x - c * h, m.y - s * h), 2 * h), across = std::atan2(this->Land(m.x - s, m.y + c) - this->Land(m.x + s, m.y - c), 2);
				taken.push_back({m.x, m.y, wide / 2 + .5});
				this->Put(Found, order, piece::GREAT_GROUND + this->world, this->At(m.x, m.y, this->Land(m.x, m.y) + .045 + .012 * (i % 2) + .006 * (static_cast<int>(taken.size()) % 5), yaw).Tipped(-along).Rolled(across), {(2 * h + .5) / 10, wide / 10, 1});
			}
		};
		const double rx = this->D / 2 - 9, ry = this->W / 2 - 9; constexpr int RING = 20;
		for (int i = 0; i < RING; i++) { auto at = [&](int n) { const double t = 2 * Pi * n / RING, c = std::cos(t), s = std::sin(t); auto soft = [](double v) { return std::copysign(std::pow(std::abs(v), .72), v); }; return V3{rx * soft(c), ry * soft(s), 0}; }; path(at(i), at(i + 1), 2.8, i / 25.0); }
		const double px = -5 * kx, py = -17 * ky;
		path({this->D / 2, 0}, {rx, 0}, 5, .1); path({rx, 0}, {8 * kx, 0}, 4.2, .3); path({8 * kx, 0}, {px + 6, py + 6}, 3.2, .5); path({px - 5, py - 4}, {-rx * .93, -ry * .62}, 2.8, .6); path({8 * kx, 0}, {lx + 9.5 * k, ly - 9.7 * k}, 2.8, .55); path({lx - 9.5 * k, ly - 9.7 * k}, {-rx, 2}, 2.8, .65);
		/* The gate, the pavilion, and the bridge over the narrow end of the lake. */
		const double gx = this->D / 2 - 1.6;
		if (this->There(Walls, .2)) this->Add(piece::GREAT_GATE + this->world, this->OnLand(gx, 0), this->Paint()); else this->Put(Bones, .3, piece::RAFTERS, this->At(gx, 0, this->Land(gx, 0), Pi / 2), {3, 1.5, 4.5});
		taken.push_back({gx - 3, -5.2, 2}); // The board.
		taken.push_back({gx, -4, 3}); taken.push_back({gx, 4, 3}); taken.push_back({px, py, 9.5});
		double pz = -1e9; for (int i = 0; i < 8; i++) pz = std::max(pz, this->Land(px + 7 * std::cos(i * Pi / 4), py + 7 * std::sin(i * Pi / 4)));
		const Frame pavilion = this->At(px, py, pz + .02, Pi / 4 + .02);
		for (int i = 0; i < 8; i++) { const double t = i * Pi / 4, drop = pz - this->Land(px + 7 * std::cos(t), py + 7 * std::sin(t)); if (drop > .6) this->Put(Found, .8, piece::GREAT_FOOT + this->world, this->At(px + 6.7 * std::cos(t), py + 6.7 * std::sin(t), pz + .3, t), {1, .95, (drop + .7) / 2}); }
		if (this->There(Roofs, .5)) { this->Add(piece::GREAT_PAVILION + this->world, pavilion); this->Lamp({px, py, pz + 4}, 16); }
		else if (this->There(Bones, .3)) { for (int i = 0; i < 8; i++) { this->Add(piece::POST_WOOD, pavilion.Turned(i * Pi / 4).Moved({6.4, 0, 0}), PLAIN, {1.7, 1.7, 4.6}); if (i % 2) this->Add(piece::JOIST_WOOD, pavilion.Turned((i + .5) * Pi / 4).Moved({5.9, 0, 4.6}), PLAIN, {1.7, 4.9, 1.7}); } if (this->step >= Walls) for (int i = 0; i < 4; i++) { this->Add(piece::RAFTERS, pavilion.Moved({0, 0, 4.6}).Turned(i * Pi / 4), PLAIN, {6.6, 1, 5}); this->Scaffold(pavilion.Turned((i * 2 + .5) * Pi / 4).Moved({6.3, 0, 0}), 4.8, 4); } }
		this->Put(Walls, .5, piece::GREAT_BRIDGE, this->At(lx, ly - 9.7 * k, z + .1, Pi / 2), {1, k, 1}, this->world == 1 ? Rgb(0xB5432F) : this->world == 4 ? Rgb(0xF27BA0) : this->world == 3 ? Rgb(0xC9A062) : this->world == 2 ? Rgb(0x2C6F9E) : Rgb(0xF4EEE0));
		/* On the water. */
		auto afloat = [&](int piece, double x, double y, double yaw, double scale, V3 tint = PLAIN) { if (this->step == Done) this->Add(piece, this->At(lx + x * k, ly + y * k, z + .07, yaw), tint, PLAIN, scale); };
		for (int i = 0; i < 3; i++) { const double y = 2 + i * 3.4, x = i % 2 ? 2.6 : -2.2, yaw = this->r.In(0, 6); if (this->world == 4 || (this->world == 0 && i == 1)) afloat(piece::SWAN_BOAT, x, y, yaw, .9, i % 2 ? Rgb(0xF7B9CB) : PLAIN); else { afloat(this->world == 3 ? piece::CANOE : piece::ROW_BOAT, x, y, yaw, .9, this->Cloth(i)); } }
		for (int i = 0; i < 5; i++) afloat(piece::DUCK, this->r.In(-5, 5), this->r.In(-6, 0), this->r.In(0, 6), 1);
		if (this->step == Done) this->Add(piece::JETTY, this->At(lx + 8.2 * k, ly + 3 * k, z + .1, Pi), PLAIN, PLAIN, .8);
		/* Roses at one side and a place to play at the other. */
		const double sx = 14 * kx, sy = -23.5 * ky, qx = 17 * kx, qy = 24 * ky; taken.push_back({sx, sy, 8}); taken.push_back({qx, qy, 8.5});
		for (int i = 0; i < 4; i++) this->Set(piece::ROSE_ARCH, qx, qy + (i - 1.5) * 3.2, Pi / 2);
		for (int i = 0; i < 12; i++) { const double t = i * Pi / 6; this->Set(i % 2 ? piece::FLOWER_RING : this->world == 0 || this->world == 1 ? piece::FLOWERS : this->Low(), qx + 5.6 * std::cos(t), qy + 6.8 * std::sin(t), t, 1.15); }
		for (double e : {-1.0, 1.0}) this->Set(OfWorld(piece::STATUE, this->a.clime, this->a.dry), qx + e * 3.2, qy, e > 0 ? 0 : Pi, .6);
		this->Set(piece::SLIDE, sx + 3, sy + 3, 1); this->Set(piece::SWING, sx - 3, sy - 3, .3, 1, this->Cloth(0)); this->Set(piece::SANDPIT, sx + 3, sy - 3); this->Set(piece::TRAMPOLINE, sx - 3.4, sy + 3); this->Set(piece::HOPSCOTCH, sx, sy);
		/* Coffee beside the main path, with a fountain in it. */
		const double fx = 8 * kx; taken.push_back({fx, 0, 5.5}); taken.push_back({fx + 7, -7.5, 5});
		this->Put(Walls, .7, piece::FOUNTAIN, this->OnLand(fx, 0), {1, 1, 1}); if (this->step == Done) this->out.moving.push_back({Mover::Way::Lift, {piece::SPOUT, this->At(fx, 0, this->Land(fx, 0) + 2.55), 1, PLAIN, PLAIN}, .35, .12, 0, 0});
		this->Set(piece::KIOSK, fx + 8, -9, Pi / 2); for (int i = 0; i < 4; i++) { const double x = fx + 4.6 + (i % 2) * 3.2, y = -5.0 - (i / 2) * 2.7; this->Set(piece::CAFE_SET, x, y, i * 1.3); this->Set(piece::PARASOL, x, y, 0, 1, this->Cloth(i)); }
		/* Lamps, benches and flowers along the way. */
		for (int i = 0; i < 4; i++) { const double x = rx - 1 - i * (rx - fx - 5) / 3.0; for (double e : {-1.0, 1.0}) { this->Set(piece::FLOWER_RING, x - 1.5, e * 3.2, 0, 1.2); if (i % 2 == 0) this->Post(x, e * 2.9); else this->Set(piece::BENCH, x, e * 3.0, -e * Pi / 2); } }
		for (int i = 0; i < 10; i++) { const double t = 2 * Pi * (i + .5) / 10, c = std::cos(t), s = std::sin(t), x = (rx - 2.4) * std::copysign(std::pow(std::abs(c), .72), c), y = (ry - 2.4) * std::copysign(std::pow(std::abs(s), .72), s); if (std::abs(y) < 5) continue; if (i % 2) this->Post(x, y); else this->Set(piece::BENCH, x, y, std::atan2(y, x)); }
		/* Trees: small in the step of the walls, and most of them later. A row stands around the edge. */
		const auto free = [&](double x, double y, double room) { for (const Zone &q : taken) if (std::hypot(x - q.x, y - q.y) < q.r + room) return false; return true; };
		const int row = static_cast<int>((this->D + this->W) / 7.5); int count = 0;
		this->r = this->Own(3);
		auto tree = [&](double x, double y, double size, double order) { const double yaw = this->r.In(0, 6); const int kind = this->Tree(this->r.Below(4)); if (!free(x, y, 1.1)) return; taken.push_back({x, y, 1.7}); count++; this->Put(Walls, order, kind, this->OnLand(x, y, yaw), PLAIN, PLAIN, size * (this->step < Done ? .75 : 1)); };
		for (int i = 0; i < 2 * row; i++) { double u = (i + .5) / (2 * row) * 2 * (this->D + this->W); const double x1 = this->D / 2 - 3.2, y1 = this->W / 2 - 3.2; const double x = u < this->W ? x1 : u < this->W + this->D ? x1 - (u - this->W) * x1 * 2 / this->D : u < 2 * this->W + this->D ? -x1 : -x1 + (u - 2 * this->W - this->D) * x1 * 2 / this->D, y = u < this->W ? -y1 + u * 2 * y1 / this->W : u < this->W + this->D ? y1 : u < 2 * this->W + this->D ? y1 - (u - this->W - this->D) * 2 * y1 / this->W : -y1; const double size = this->r.In(.78, 1.05); tree(x, y, size, (i % 7) / 7.0); }
		for (int i = 0; i < 260 && count < 66; i++) { const double x = this->r.Around(rx - 3), y = this->r.Around(ry - 3), size = this->r.In(.6, 1.0); tree(x, y, size, (i % 9) / 9.0); }
		for (int i = 0; i < 70; i++) { const double x = this->r.Around(this->D / 2 - 5), y = this->r.Around(this->W / 2 - 5), yaw = this->r.In(0, 6), size = this->r.In(.8, 1.3); if (free(x, y, .2)) this->Set(i % 3 ? this->Low() : piece::FLOWERS, x, y, yaw, size); }
		/* A border around it all. */
		const int fence = this->world == 2 ? piece::MUD_WALL : this->world == 4 ? piece::PICKETS_LONG : piece::HEDGE_LONG; const double unit = this->world == 2 ? 3 : 6;
		for (int side = 0; side < 4; side++) {
			const double half = (side % 2 ? this->D : this->W) / 2 - .5, away = (side % 2 ? this->W : this->D) / 2 - .5, yaw = side * Pi / 2, c = std::cos(yaw), s = std::sin(yaw);
			const auto run = [&](double from, double to) { const int n = std::max(1, static_cast<int>(std::lround((to - from) / unit))); const double w = (to - from) / n; for (int i = 0; i < n; i++) { const double u = from + (i + .5) * w, x = away * c - u * s, y = away * s + u * c, low = this->Land(x + s * w / 2, y - c * w / 2), high = this->Land(x - s * w / 2, y + c * w / 2); this->Put(Roofs, (i % 5) / 5.0, fence, this->At(x, y, (low + high) / 2, yaw).Rolled(std::atan2(high - low, w)), {1, w / unit * 1.01, 1}, this->world == 2 ? Rgb(0xF1E2C6) : PLAIN); } };
			if (side == 0) { run(-half, -5.4); run(5.4, half); } else run(-half, half);
		}
	}
};

} // namespace

int HeapsOf(double share) { return share > 0 ? std::clamp(static_cast<int>(std::lround(share * GREAT_HEAPS)), 1, GREAT_HEAPS) : 0; }
int GreatStage(int step, double part) { return step < 0 ? -1 : std::clamp(step, 0, GREAT_STEPS - 1) * GREAT_PARTS + (step >= GREAT_STEPS - 1 ? GREAT_PARTS - 1 : std::clamp(static_cast<int>(std::clamp(part, 0.0, 1.0) * GREAT_PARTS), 0, GREAT_PARTS - 1)); }
SiteLook BuildGreat(const GreatArt &art) { return Work(art).Run(); }
Frame GreatBoard(const GreatArt &a)
{
	if (a.kind == Great::Garden) return a.frame.Moved({a.depth / 2 - 7, -6.2, .08}); // Behind the steps, beside the way in.
	const bool park = a.kind == Great::Park; const double x = a.depth / 2 - (park ? 4.6 : 1.2), y = park ? -5.2 : -7.9; // Beside the steps to the street.
	return a.frame.Moved({x, y, park && a.ground ? a.ground(x, y) : .03});
}

std::vector<Placement> SampleGreat(int which, Shape &body)
{
	std::vector<Placement> out;
	LifeView v; v.far = 1e9; v.seconds = 3.1; v.year = 1955;
	auto show = [&](const GreatArt &a) {
		const SiteLook l = BuildGreat(a);
		out.insert(out.end(), l.still.begin(), l.still.end());
		for (const Mover &m : l.moving) { Placement p = m.part; p.frame = MovedAt(m, 3.1); out.push_back(p); }
		PoseCrew(l.crew, true, 4, v, out);
	};
	const int world = which % 10; const bool one = which >= 10;
	auto fill = [&](GreatArt &a, int w) { a.clime = w == 1 ? Clime::Cold : w == 2 || w == 3 ? Clime::Hot : w == 4 ? Clime::Toy : Clime::Mild; a.dry = w == 2; a.seed = 5; const GreatSize size = SizeOf(a.kind); a.width = size.width; a.depth = size.depth; };
	body.Quad({-300, -300, -.06}, {300, -300, -.06}, {300, 300, -.06}, {-300, 300, -.06}, Made(Surface::Plain, one && which < 100 ? 0x8FB55A : world == 2 ? 0xDDBB82 : world == 1 ? 0x7F9E62 : world == 3 ? 0x5F9A48 : world == 4 ? 0xA8DE8C : 0x8FB55A, .95));
	if (which >= 200) { // On a slope that goes down to the street.
		GreatArt a; a.kind = static_cast<Great>(std::clamp(which - 200, 0, 6)); fill(a, 0); const double x = a.depth / 2, y = a.width / 2, up = which == 200 ? 2.0 : -1;
		a.ground = [=](double u, double v) { return up - (which == 200 ? 2.0 : .7) * u / x - .3 * v / y; };
		body = Shape(); auto at = [&](double u, double v) { return V3{u, v, a.ground(u, v) - .06}; }; body.Quad(at(-150, -150), at(150, -150), at(150, 150), at(-150, 150), Made(Surface::Plain, 0x8FB55A, .95)); show(a);
	} else if (which >= 100) { GreatArt a; a.kind = static_cast<Great>(std::clamp((which - 100) / 10, 0, 6)); fill(a, std::min(world, 4)); show(a); }
	else if (one) { GreatArt a; a.kind = static_cast<Great>(std::clamp(which / 10 - 1, 0, 6)); fill(a, 0); a.step = world == 9 ? GREAT_WISH : std::min(world, 5); a.part = .6; if (world == 8) { a.step = 0; a.goods = {GreatGoods{Goods::Stack, Rgb(0xC98A5A), 1, true}, GreatGoods{Goods::Logs, {1, 1, 1}, .5, true}}; } a.company = Rgb(0x2F6FA8); show(a); }
	else {
		constexpr double X[] = {0, 0, 0, -115}, Y[] = {0, 85, 145, 40};
		for (int k = 0; k < 4; k++) { GreatArt a; a.kind = static_cast<Great>(k); fill(a, std::min(world, 4)); a.frame.o = {X[k] - a.depth / 2, Y[k], 0}; show(a); }
	}
	return out;
}

} // namespace rv::art
