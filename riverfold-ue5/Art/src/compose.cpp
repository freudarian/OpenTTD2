// Riverfold: the rules that make each house its own. Runs in the game.
#include "rvart/yard.h"
#include <algorithm>

namespace rv::art {

namespace {

using Kind = Slot::Kind;

constexpr uint32_t PLASTER[] = {0xFFF4DC, 0xF7D9A0, 0xF2B98C, 0xE89B84, 0xC9DDC4, 0xBFD6E3, 0xF6E6E0, 0xE9C46A, 0xD8C7E0};
constexpr uint32_t TIMBER[] = {0xFFF6E4, 0xFBE8C4, 0xF6D6B8, 0xEFE6D2};
constexpr uint32_t BOARDS[] = {0x8FB3C4, 0xA9BF9A, 0xE8D7B0, 0xC96F55, 0xF4EFE2, 0x6E8FA6};
constexpr uint32_t LOGS[] = {0xC08A55, 0xA06B40, 0x8A5A3A, 0xD2A56E, 0x9C4F38};
constexpr uint32_t NORDIC[] = {0xA83A2C, 0xB5482F, 0xD9A441, 0x5C7F93, 0xEDE6D6, 0x7C8F6A};
constexpr uint32_t CAKE[] = {0xC98A4E, 0xB9773F, 0xE2B07A, 0xF3C9D2, 0xBFE3DC};
constexpr uint32_t CANDY[] = {0xF28FB0, 0x7FCBE0, 0xF6D35A, 0x9ADB8C, 0xF5A562, 0xB79BE0};
constexpr uint32_t LIGHT[] = {0xFFFBF0, 0xF7EFDC, 0xEFE3CC, 0xE3E6E1, 0xF1D9BE, 0xF6E7B8};
constexpr uint32_t ACCENT[] = {0x2F6B5E, 0x2E5C8A, 0xB23A34, 0x3E7A3B, 0xD98A2B, 0x7A3E57, 0x1F4E5F, 0x587B8C};
constexpr uint32_t FRAMES[] = {0xFFFDF5, 0xFFFDF5, 0xFFFDF5, 0xDCE8DE, 0x5B4636};

template <size_t N> V3 Pick(const uint32_t (&all)[N], Random &r) { return Rgb(all[r.Below(static_cast<int>(N))]); }

class Builder {
public:
	explicit Builder(const Site &site) : site(site), plan(PlanOf(site.body)), r(site.seed) {}
	std::vector<Placement> Run();

private:
	const Site &site;
	const Plan &plan;
	Random r;
	std::vector<Placement> out;
	double floor = 0; ///< Height of the ground floor in the frame of the site.
	V3 wall, accent, frames, door;
	int awning = piece::AWNING, goods = piece::SHOP_WINDOW;

	double Ground(double x, double y) const { return this->site.ground ? this->site.ground(x, y) : 0; }
	void Add(int piece, V3 at, double yaw, V3 tint = {1, 1, 1}, double scale = 1) { this->out.push_back({piece, this->site.frame.Moved(at).Turned(yaw), scale, tint}); }
	/** On the house, so above its floor. */
	void OnHouse(int piece, V3 at, double yaw, V3 tint = {1, 1, 1}, double scale = 1) { this->Add(piece, at + V3{0, 0, this->floor}, yaw, tint, scale); }
	void OnGround(int piece, double x, double y, double yaw, V3 tint = {1, 1, 1}, double scale = 1) { this->Add(piece, {x, y, this->Ground(x, y)}, yaw, tint, scale); }
	void SetHeight();
	void Openings(Finish finish);
	void Entrance(const Slot &slot);
	void Steps(double x, double y, double z, int first);
	void Garden();
	void Climbers(); ///< Plants on walls without openings.
	void Overgrown();
	void Surroundings(); ///< Of the special buildings, instead of a garden.
	void Clock(V3 at, double yaw, double scale);
	void Fence(V3 a, V3 b, int piece, V3 tint) { FenceLine(this->out, this->site.frame, a, b, piece, tint, this->site.ground); }
};

/** The floor lies just above the highest ground that touches the house. The foot reaches the lowest. */
void Builder::SetHeight()
{
	double high = -1e9, low = 1e9;
	for (const Volume &v : this->plan.volumes) for (int i = 0; i <= 4; i++) for (int k = 0; k <= 4; k++) {
		const double g = this->Ground(v.x0 + (v.x1 - v.x0) * i / 4, v.y0 + (v.y1 - v.y0) * k / 4);
		high = std::max(high, g);
		low = std::min(low, g);
	}
	this->floor = std::isnan(this->site.floor) ? std::min(high, low + 2.8) : this->site.floor;
}

void Builder::Openings(Finish finish)
{
	int window = finish == Finish::Timber ? (this->r.Chance(.7) ? 2 : 0) : finish == Finish::Brick ? (this->r.Chance(.6) ? 1 : 3) : this->r.Below(4);
	bool shutters = finish != Finish::Timber && this->r.Chance(.65), boxes = this->r.Chance(.75);
	if (const int period = this->site.period; period > 0) {
		Random own(this->site.seed ^ 0x9E21);
		window = period == 1 ? own.Below(2) : 3;
		shutters = period == 1 && own.Chance(.25);
		boxes = own.Chance(period == 1 ? .4 : .2);
	}
	const bool oriel = this->site.body == Body::Merchant && this->r.Chance(.6);
	const double full = this->r.In(.35, 1); // Part of the windows that have flowers.
	for (const Slot &slot : this->plan.slots) {
		const V3 way{std::cos(slot.yaw), std::sin(slot.yaw), 0};
		switch (slot.kind) {
			case Kind::Attic: this->OnHouse(piece::ATTIC, slot.at, slot.yaw, this->frames); continue;
			case Kind::ShopWindow:
				this->OnHouse(this->goods, slot.at, slot.yaw, this->accent);
				this->OnHouse(this->awning, slot.at + V3{0, 0, 2.62}, slot.yaw, this->accent);
				continue;
			case Kind::Door: this->Entrance(slot); continue;
			case Kind::Dormer: this->OnHouse(piece::DORMER, slot.at, slot.yaw, this->frames); continue;
			case Kind::Chimney: {
				const int which = this->r.Below(CHIMNEYS);
				this->OnHouse(piece::CHIMNEY + which, slot.at, this->plan.volumes[slot.volume].roof == Volume::Roof::AlongX ? Pi / 2 : 0);
				continue;
			}
			case Kind::Window: break;
			default: {
				const bool door = slot.kind == Kind::GreatDoor || slot.kind == Kind::BarnDoor || slot.kind == Kind::CoachGate || slot.kind == Kind::HayDoor;
				this->OnHouse(piece::ARCH_WINDOW + static_cast<int>(slot.kind) - static_cast<int>(Kind::ArchWindow), slot.at, slot.yaw, door ? this->door : this->frames);
				if (slot.kind == Kind::GreatDoor) this->OnHouse(piece::STEPS_WIDE, slot.at + V3{0, 0, -.02}, slot.yaw);
				if (slot.kind == Kind::BarnDoor || slot.kind == Kind::CoachGate) this->OnHouse(piece::RAMP, slot.at, slot.yaw);
				if (slot.kind == Kind::WideWindow && slot.floor == 0 && this->site.body == Body::Row && boxes) this->OnHouse(piece::FLOWER_BOX, slot.at, slot.yaw, this->accent);
				continue;
			}
		}
		/* Behind a neighbour, or where the house stands too deep in a hill. */
		const V3 before = slot.at + way * .6;
		const bool closed = (slot.side == 3 && this->site.left && slot.at.y < this->plan.Low().y + .01) || (slot.side == 1 && this->site.right && slot.at.y > this->plan.High().y - .01) || this->Ground(before.x, before.y) > this->floor + slot.at.z - .1;
		if (closed) { this->OnHouse(piece::BLIND, slot.at, slot.yaw); continue; }
		const bool front = slot.side == 0;
		if (oriel && front && slot.floor == 1 && std::abs(slot.at.y) < .01) {
			this->OnHouse(piece::BLIND, slot.at, slot.yaw);
			this->OnHouse(piece::ORIEL, slot.at, slot.yaw, this->accent);
			continue;
		}
		this->OnHouse(piece::WINDOW + window, slot.at, slot.yaw, this->frames);
		/* Shutters need room on both sides. */
		const Volume &v = this->plan.volumes[slot.volume];
		const V3 along{-way.y, way.x, 0};
		const double half = slot.side % 2 == 0 ? (v.y1 - v.y0) / 2 : (v.x1 - v.x0) / 2, s = Dot(slot.at - V3{(v.x0 + v.x1) / 2, (v.y0 + v.y1) / 2, 0}, along);
		bool room = half - std::abs(s) > 1.02;
		for (const Slot &other : this->plan.slots) {
			const double d = std::abs(Dot(other.at - slot.at, along));
			if (&other != &slot && other.side == slot.side && std::abs(other.at.z - slot.at.z) < 1.3 && std::abs(Dot(other.at - slot.at, way)) < 1 && d < (other.kind == Kind::Window ? 2.05 : 1.75)) room = false;
		}
		const bool box = boxes && (front || slot.floor > 0) && this->r.Chance(front ? full : full * .4), leaves = shutters && room;
		if (box || leaves) this->OnHouse(box && leaves ? piece::SHUTTERS_BOX : box ? piece::FLOWER_BOX : piece::SHUTTERS, slot.at, slot.yaw, this->accent);
	}
}

/** As many as the slope asks for, from a door or a porch down to the land. */
void Builder::Steps(double x, double y, double z, int first)
{
	const int steps = std::clamp(static_cast<int>(std::ceil((this->floor + z - this->Ground(x + .4, y)) / .17 - .3)), 0, 16);
	for (int i = 0; i < steps - 1 || i == 0; i++) this->OnHouse(piece::STEP, {x + i * .30, y, z - .02 - (i + first) * .17}, 0);
}

void Builder::Entrance(const Slot &slot)
{
	this->OnHouse(piece::DOOR + this->r.Below(DOORS), slot.at, slot.yaw, this->door);
	double x = slot.at.x + .10;
	const bool shop = this->site.body == Body::Shop;
	if (slot.side == 2) return; // To the platform.
	if (this->site.body == Body::Station) for (double y : {-1.05, 1.05}) this->OnHouse(piece::WALL_LAMP, slot.at + V3{0, y, 1.85}, 0);
	if (this->site.body == Body::Corner || this->site.body == Body::Villa || this->site.body == Body::Twin || (this->site.body == Body::Cottage && this->r.Chance(.5))) {
		this->OnHouse(piece::PORCH, slot.at, slot.yaw, this->wall);
		x = slot.at.x + 1.45;
	} else if (!shop && this->site.body != Body::Gable && (this->site.body == Body::School || this->r.Chance(.6))) {
		this->OnHouse(piece::HOOD, slot.at, slot.yaw);
	}
	this->Steps(x, slot.at.y, slot.at.z, x > slot.at.x + 1 ? 1 : 0);
	if (x < slot.at.x + 1 && !shop && this->site.body != Body::Station) this->OnHouse(piece::WALL_LAMP, slot.at + V3{0, .95, 1.75}, 0);
	if (!shop) return;
	this->OnHouse(piece::SIGN + this->r.Below(SIGNS), {slot.at.x, slot.at.y + (this->r.Chance(.5) ? .98 : -.98), 3.05}, 0, this->accent);
	const V3 low = this->plan.Low(), high = this->plan.High();
	if (this->goods != piece::SHOP_WINDOW) {
		const double y = this->r.In(1.7, 2.3);
		if (this->goods == piece::SHOP_FLOWERS) this->OnGround(piece::FLOWER_STAND, high.x + .5, y, 0);
		else if (this->goods == piece::SHOP_BOOKS) this->OnGround(piece::BOOK_CART, high.x + .55, y, 0, this->accent);
		else this->OnGround(piece::MENU_BOARD, high.x + .75, y - .6, .3, this->accent);
	} else if (this->site.varied && this->site.front > 1) { // A baker with some tables.
		for (double y : {-1.6, 1.9}) this->OnGround(piece::CAFE_SET, high.x + .75, y, this->r.In(-.3, .3), this->accent);
		this->OnGround(piece::MENU_BOARD, high.x + .8, .95, .3, this->accent);
	} else if (this->r.Chance(.8)) this->OnGround(piece::CRATES, high.x + .5, this->r.In(1.7, 2.6), 0);
	if (this->r.Chance(.6)) this->OnGround(piece::BICYCLE, high.x + .08, low.y + 1.4, 0, this->door);
}

void Builder::Garden()
{
	const V3 low = this->plan.Low(), high = this->plan.High();
	Slot door = *std::find_if(this->plan.slots.begin(), this->plan.slots.end(), [](const Slot &s) { return s.kind == Kind::Door; });
	if (!std::isnan(this->site.entry.x)) door.at = this->site.entry;
	/* Beside the door. */
	const double depth = this->site.front;
	if (this->site.body != Body::Corner && this->r.Chance(.7)) this->OnGround(piece::POTS, door.at.x + .32, door.at.y - 1.08, 0);
	/* Beside or behind the house. */
	const double free = this->site.left ? high.y : low.y, way = this->site.left ? 1 : -1;
	if (!(this->site.left && this->site.right)) {
		if (this->r.Chance(.5)) this->OnGround(piece::BARREL, high.x - .55, free + way * .52, 0);
		if (this->r.Chance(.5)) this->OnGround(piece::LOGS, (low.x + high.x) / 2 - .3, free + way * .12, way * Pi / 2);
		if (this->r.Chance(.6)) {
			const double x = high.x - (this->plan.volumes[0].z0 == 0 && this->site.body == Body::Gable ? .8 : .42);
			this->Add(piece::IVY, {x, free, std::min(this->floor, this->Ground(x, free) + .3)}, way * Pi / 2);
		}
	}
	if (this->r.Chance(.5) && !this->site.yard) this->OnGround(piece::LAUNDRY, low.x - 3, (low.y + high.y) / 2, 0);
	if (this->site.varied) this->Climbers();
	if (depth < 1.8 || this->site.body == Body::Shop) return;
	/* A garden to the street, with a path to the gate. */
	const double edge = high.x + depth, y0 = low.y - (this->site.left ? 0 : .5), y1 = high.y + (this->site.right ? 0 : .5);
	const bool hedge = this->r.Chance(.4);
	const V3 paint = hedge ? V3{1, 1, 1} : this->r.Chance(.7) ? Rgb(0xFBF7EA) : this->accent;
	const int which = hedge ? piece::HEDGE : piece::PICKETS;
	this->Fence({edge, y0, 0}, {edge, door.at.y - .58, 0}, which, paint);
	const double drive = this->site.drive; // Behind the door along y.
	const auto on_drive = [drive](double y) { return std::abs(y - drive) < 1.75; };
	if (std::isnan(drive)) this->Fence({edge, door.at.y + .58, 0}, {edge, y1, 0}, which, paint);
	else {
		this->Fence({edge, door.at.y + .58, 0}, {edge, drive - 1.4, 0}, which, paint);
		if (y1 - drive > 1.8) this->Fence({edge, drive + 1.4, 0}, {edge, y1, 0}, which, paint);
		const int slabs = std::max(1, static_cast<int>(std::lround((depth + .4) / 2.1)));
		for (int i = 0; i < slabs; i++) this->OnGround(piece::PATIO, high.x + (i + .5) * (depth + .4) / slabs, drive, 0);
	}
	this->OnGround(piece::GATE, edge, door.at.y, 0, hedge ? this->accent : paint);
	if (!this->site.left) this->Fence({high.x + .2, y0, 0}, {edge, y0, 0}, which, paint); // Else the neighbour has it.
	this->Fence({edge, y1, 0}, {high.x + .2, y1, 0}, which, paint);
	const double wall = high.x; // Plants along the wall and along the fence, away from the path.
	for (double y = y0 + .55; y < y1 - .4; y += this->r.In(.75, 1.15)) {
		if (std::abs(y - door.at.y) < 1.5 || on_drive(y)) continue;
		const bool wing = this->site.body == Body::Corner && y < .3;
		const double front = !std::isnan(this->site.entry.x) && y < door.at.y + 1.6 ? door.at.x : wing ? this->plan.volumes[0].x1 : wall, turn = this->r.In(0, 2 * Pi), size = this->r.In(.8, 1.15);
		this->OnGround(this->r.Chance(.45) ? piece::BUSH : piece::FLOWERS, front + .62, y, turn, {1, 1, 1}, size);
	}
	for (double y = y0 + .6; y < y1 - .5; y += this->r.In(.7, 1.6)) {
		if (std::abs(y - door.at.y) < 1.1 || on_drive(y)) continue;
		const double turn = this->r.In(0, 2 * Pi), size = this->r.In(.8, 1.2);
		this->OnGround(piece::FLOWERS, edge - .5, y, turn, {1, 1, 1}, size);
	}
	if (this->r.Chance(.5) && std::isnan(drive)) this->OnGround(piece::BENCH, wall + depth * .52, door.at.y > 0 ? low.y + 1.3 : high.y - 1.3, 0, this->accent);
}

void Builder::Climbers()
{
	Random own(this->site.seed ^ 0xC11B);
	for (const Volume &v : this->plan.volumes) {
		if (v.z0 > .1 || v.z1 < 2.9) continue;
		for (int side : {1, 2, 3}) {
			if ((side == 1 && this->site.right) || (side == 3 && this->site.left) || !own.Chance(.4)) continue;
			const double yaw = side * Pi / 2, from = side == 2 ? v.y0 : v.x0, to = side == 2 ? v.y1 : v.x1, wall = side == 1 ? v.y1 : side == 2 ? v.x0 : v.y0;
			const bool roses = own.Chance(.55);
			const double half = roses ? .85 : 1.5;
			if (to - from < 2 * half + .6) continue;
			for (int k = 0; k < 6; k++) {
				const double t = own.In(from + half + .3, to - half - .3);
				const V3 at = side == 2 ? V3{wall, t, 0} : V3{t, wall, 0}, out{std::cos(yaw), std::sin(yaw), 0};
				const bool blocked = std::any_of(this->plan.slots.begin(), this->plan.slots.end(), [&](const Slot &s) { return s.side == side && s.floor == 0 && s.at.z < 2.7 && std::abs(Dot(s.at - at, out)) < .5 && std::abs(side == 2 ? s.at.y - t : s.at.x - t) < half + OpeningSize(s.kind).y / 2 + .1; }) || std::any_of(this->plan.volumes.begin(), this->plan.volumes.end(), [&](const Volume &o) { const V3 p = at + out * .3; return &o != &v && p.x > o.x0 - 1 && p.x < o.x1 + 1 && p.y > o.y0 - 1 && p.y < o.y1 + 1; });
				if (blocked) continue;
				this->Add(roses ? piece::WALL_ROSES : piece::WALL_FRUIT, {at.x, at.y, std::min(this->floor, this->Ground(at.x, at.y) + .3)}, yaw);
				break;
			}
		}
	}
}

void Builder::Overgrown()
{
	const auto &all = this->plan.volumes;
	for (size_t i = 0; i < all.size(); i++) for (int side = 0; side < 4; side++) {
		const Volume &v = all[i];
		if (v.z0 > .1 || (side == 1 && this->site.right) || (side == 3 && this->site.left)) continue;
		const bool across = side % 2 == 0; // The wall runs along y.
		const double yaw = side * Pi / 2, turn = side == 0 || side == 3 ? 1 : -1; // Which way its own y runs.
		const V3 middle{side == 0 ? v.x1 : side == 2 ? v.x0 : (v.x0 + v.x1) / 2, side == 1 ? v.y1 : side == 3 ? v.y0 : (v.y0 + v.y1) / 2, this->floor}, out{std::cos(yaw), std::sin(yaw), 0};
		WallFoot wall{this->site.frame.Moved(middle).Turned(yaw), (across ? v.y1 - v.y0 : v.x1 - v.x0) / 2, v.z1, {}, {}};
		const auto along = [&](double x, double y) { return (across ? y - middle.y : x - middle.x) * turn; };
		for (const Slot &s : this->plan.slots) {
			const V3 size = OpeningSize(s.kind);
			if (s.side == side && std::abs(Dot(s.at - middle, out)) < .6) wall.gaps.push_back({along(s.at.x, s.at.y), size.y / 2 + (s.kind == Kind::Window ? .55 : .25), s.at.z - .3, s.at.z + size.z}); // With its shutters.
		}
		for (size_t k = 0; k < all.size(); k++) {
			const Volume &o = all[k];
			const double near = across ? (side == 0 ? o.x1 - v.x1 : v.x0 - o.x0) : side == 1 ? o.y1 - v.y1 : v.y0 - o.y0, a = across ? o.y0 : o.x0, b = across ? o.y1 : o.x1;
			const double back = across ? (side == 0 ? o.x0 - v.x1 : v.x0 - o.x1) : side == 1 ? o.y0 - v.y1 : v.y0 - o.y1;
			if (k != i && near > .05 && back < .5) wall.gaps.push_back({((a + b) / 2 - (across ? middle.y : middle.x)) * turn, (b - a) / 2, o.z0, o.z1});
		}
		wall.ground = [this, middle, out](double y) { return this->Ground(middle.x + out.x * .1 - out.y * y, middle.y + out.y * .1 + out.x * y) - this->floor; };
		Overgrow(this->out, wall, this->site.grass * (side == 0 && this->site.front < 1 ? .6 : 1), this->site.vines, this->site.seed * 16 + i * 4 + side);
	}
}

void Builder::Clock(V3 at, double yaw, double scale)
{
	const V3 out{std::cos(yaw), std::sin(yaw), 0};
	this->OnHouse(piece::WALL_CLOCK, at, yaw, {1, 1, 1}, scale);
	this->OnHouse(piece::HAND_HOUR, at + out * (.14 * scale), yaw, {1, 1, 1}, scale);
	this->OnHouse(piece::HAND_MINUTE, at + out * (.15 * scale), yaw, {1, 1, 1}, scale);
}

void Builder::Surroundings()
{
	const double depth = this->site.front;
	auto plants = [&](double x, double y0, double y1, double skip0, double skip1) { // Along a wall that looks to the street.
		for (double y = y0; y < y1; y += this->r.In(.8, 1.3)) {
			const double turn = this->r.In(0, 2 * Pi), size = this->r.In(.8, 1.15);
			const bool bush = this->r.Chance(.45);
			if (y > skip0 && y < skip1) continue;
			this->OnGround(bush ? piece::BUSH : piece::FLOWERS, x, y, turn, {1, 1, 1}, size);
		}
	};
	switch (this->site.body) {
		case Body::Farm: {
			plants(3.9, -9.2, -.8, -6.4, -3.6);
			this->OnGround(piece::POTS, 3.55, -6.1, 0);
			if (this->r.Chance(.7)) this->OnGround(piece::BENCH, 3.75, -2.0, 0, this->accent);
			this->OnGround(piece::BARREL, 4.95, .7, 0);
			if (this->r.Chance(.8)) this->OnGround(piece::CART, 6.0, 8.6, -1.45);
			this->OnGround(piece::HAY, 5.1, 1.7, .3, {1, 1, 1}, .8);
			this->OnGround(piece::TROUGH, -5.6, 8.2, 0);
			this->OnGround(piece::LOGS, -3.52, -4.0, Pi);
			this->OnGround(piece::LAUNDRY, -7.0, -5.0, 0);
			const int hens = 3 + this->r.Below(4);
			for (int i = 0; i < hens; i++) { const double x = this->r.In(5.2, 7.4), y = this->r.In(-3.2, 2.2), turn = this->r.In(0, 2 * Pi); this->OnGround(piece::HEN, x, y, turn); }
			if (this->r.Chance(.5)) this->Add(piece::IVY, {2.8, -9.6, std::min(this->floor, this->Ground(2.8, -9.6) + .3)}, -Pi / 2);
			this->OnHouse(piece::VANE, {4.6, 4.8, 4.4 + 4.8 + .3}, 0);
			break;
		}
		case Body::Inn: {
			this->OnHouse(piece::INN_SIGN, {4.0, -2.65, 3.35}, 0, this->accent);
			for (double y : {2.25, 5.95}) this->OnHouse(piece::WALL_LAMP, {4.8, y, 2.7}, 0, {1, 1, 1}, 1.2);
			this->OnGround(piece::BENCH, 4.5, -3.75, 0, this->accent);
			this->OnGround(piece::BARREL, 4.45, .95, 0);
			for (double y : {-.6, -2.6}) this->OnGround(piece::TUB, 4.55, y, 0);
			/* Tables where there is room. */
			if (depth > 2.2) for (double y : {-6.0, -3.0}) { const double turn = this->r.In(0, Pi); this->OnGround(piece::TABLE, 4.0 + std::min(depth - 1.4, 2.5) + this->r.Around(.2), y + this->r.Around(.2), turn, this->accent); }
			else if (this->r.Chance(.6)) this->OnGround(piece::BICYCLE, 4.1, -5.6, 0, this->door);
			this->OnGround(piece::CRATES, -5.1, 4.4, Pi);
			this->OnGround(piece::LOGS, -4.72, -4.0, Pi);
			if (!this->site.left) this->Add(piece::IVY, {3.5, -6.9, std::min(this->floor, this->Ground(3.5, -6.9) + .3)}, -Pi / 2);
			break;
		}
		case Body::Chapel: {
			for (double k : {-1.0, 1.0}) {
				for (double x : {-5.3, -1.95, 1.55, 4.9}) this->OnHouse(piece::BUTTRESS, {x, k * 3.2, 0}, k * Pi / 2, {1, 1, 1}, .72);
				this->OnGround(this->r.Chance(.5) ? piece::BUSH : piece::FLOWERS, 5.9, k * 2.6, 0);
			}
			this->OnHouse(piece::CROSS, {-5.54, 0, 8.4 + .77}, 0);
			this->OnHouse(piece::VANE, {3.75, 0, 11.0 + 1.1 * 2.3 - .25 * 2.3 + .35}, 0, {1, 1, 1}, 1.2);
			this->OnGround(piece::BENCH, 3.4, -4.0, -Pi / 2, this->accent);
			if (depth > 1.5) this->OnGround(piece::NOTICE, 5.3 + std::min(depth - .4, 2.2), 2.6, 0);
			break;
		}
		case Body::Church: {
			for (double k : {-1.0, 1.0}) {
				for (double x : {-.6, 2.2, 5.2, 8.2}) this->OnHouse(piece::BUTTRESS, {x, k * 4.7, 0}, k * Pi / 2);
				this->OnHouse(piece::BUTTRESS, {14.6, k * 2.15, 0}, 0, {1, 1, 1}, 1.05);
				for (double x : {-6.25, -1.55}) this->OnHouse(piece::BUTTRESS, {x, k * 6.9, 0}, k * Pi / 2, {1, 1, 1}, .9);
				this->OnHouse(piece::BUTTRESS, {-14.7, k * 2.9, 0}, Pi, {1, 1, 1}, .9);
				this->OnGround(piece::BENCH, 9.3, k * 6.2, k * Pi / 2, this->accent);
				for (int i = 0; i < 4; i++) { const double x = this->r.In(-.2, 8), y = k * this->r.In(5.8, 6.6), turn = this->r.In(0, 2 * Pi); this->OnGround(this->r.Chance(.5) ? piece::BUSH : piece::FLOWERS, x, y, turn); }
				this->OnGround(piece::STREET_LAMP, 15.0, k * 4.0, 0);
			}
			this->OnHouse(piece::CROSS, {-14.54, 0, 6.2 + 3.4 * 1.15 + .77}, 0, {1, 1, 1}, 1.2);
			this->OnHouse(piece::CROSS, {-9.24, 0, 7.6 + 4.7 * 1.15 + .77}, 0, {1, 1, 1}, 1.3);
			for (double k : {-1.0, 1.0}) this->OnHouse(piece::CROSS, {-3.9, k * 6.74, 6.8 + 2.7 * 1.15 + .77}, Pi / 2, {1, 1, 1}, 1.1);
			for (int side : {0, 1, 3}) { const double yaw = side * Pi / 2; this->Clock({12 + 2.6 * std::cos(yaw), 2.6 * std::sin(yaw), 12.3}, yaw, 1.75); }
			this->OnHouse(piece::VANE, {12, 0, 17 + 2.6 * 3 + .45}, 0, {1, 1, 1}, 1.7);
			this->OnGround(piece::NOTICE, 14.9, -5.6, .3);
			this->Add(piece::IVY, {8.9, -4.7, std::min(this->floor, this->Ground(8.9, -4.7) + .3)}, -Pi / 2, {1, 1, 1}, 1.4);
			break;
		}
		case Body::School: {
			this->Clock({5.4, 0, 7.5}, 0, 1.25);
			this->OnHouse(piece::VANE, {-.6, 0, 13.4 + .8 * 1.7 + .35}, 0, {1, 1, 1}, 1.2);
			plants(4.5, -10.2, 10.2, -4.2, 4.2);
			this->OnGround(piece::NOTICE, 5.9, -2.4, 0);
			for (double y : {4.6, 6.2}) this->OnGround(piece::BICYCLE, 4.05, y + 3, 0, y < 5 ? this->accent : this->door);
			/* The yard with a tree lies before the school when the plot is deep, or else behind it. */
			const bool before = depth > 6;
			const double x = before ? 5.4 + depth * .5 : -9.5;
			this->OnGround(piece::SWING, x, -7, 0, this->accent);
			const double hx = x + (before ? .6 : 1.5), hy = 3.4;
			const double along = std::atan2(this->Ground(hx, hy + 2) - this->Ground(hx, hy - 2), 4), across = std::atan2(this->Ground(hx + .7, hy) - this->Ground(hx - .7, hy), 1.4);
			this->out.push_back({piece::HOPSCOTCH, this->site.frame.Moved({hx, hy, this->Ground(hx, hy)}).Turned(Pi / 2).Tipped(-along).Rolled(-across), 1});
			this->OnGround(piece::OAK, x, 8.2, this->r.In(0, 2 * Pi), {1, 1, 1}, .8);
			this->OnGround(piece::BENCH, x - 1.6, 5.4, before ? 0 : Pi, this->accent);
			if (depth < 1.8) break;
			const double edge = 5.4 + depth;
			this->Fence({edge, -11, 0}, {edge, -.8, 0}, piece::PICKETS, Rgb(0xFBF7EA));
			this->Fence({edge, .8, 0}, {edge, 11, 0}, piece::PICKETS, Rgb(0xFBF7EA));
			break;
		}
		case Body::Workshop: {
			this->OnGround(piece::LOGS, -4.5, -2.8, Pi);
			this->OnGround(piece::BARREL, 4.7, -.1, 0);
			this->OnGround(piece::CRATES, 4.8, -4.3, 0);
			this->OnGround(piece::POTS, 3.4, 4.4, 0);
			if (depth > 2) this->OnGround(piece::CART, 5.6, .6, -1.2, {1, 1, 1}, .85);
			this->OnGround(piece::PLANKS, 1.5, -5.6, Pi / 2, {1, 1, 1}, .7);
			for (double y : {-3.8, .2}) this->OnHouse(piece::WALL_LAMP, {4.2, y, 2.6}, 0);
			this->OnHouse(piece::VANE, {4.2, -1.8, 4.0 + 3.1 + .3}, 0);
			break;
		}
		case Body::Villa:
			this->OnHouse(piece::VANE, {2.75, 3.95, 10.6 + 1.95 * 1.7 + .35}, 0, {1, 1, 1}, 1.2);
			for (double k : {-1.0, 1.0}) this->OnGround(piece::TUB, 4.6, .5 + k * 1.0, 0);
			if (!this->site.left) this->Add(piece::IVY, {3.6, -5.3, std::min(this->floor, this->Ground(3.6, -5.3) + .3)}, -Pi / 2);
			this->OnGround(piece::BENCH, -5.4, 1.0, Pi, this->accent);
			this->Garden();
			break;
		default: this->Garden(); break;
	}
}

std::vector<Placement> Builder::Run()
{
	const int body = static_cast<int>(this->site.body);
	std::vector<Finish> can;
	for (int f = 0; f < FINISHES; f++) if (Allows(this->site.body, static_cast<Finish>(f))) can.push_back(static_cast<Finish>(f));
	Finish finish = can[this->r.Below(static_cast<int>(can.size()))];
	if (this->site.body == Body::Row && this->r.Chance(.5)) finish = Finish::Brick;
	if (this->site.body == Body::Church && this->r.Chance(.5)) finish = Finish::Stone;
	const bool church = this->site.body == Body::Church || this->site.body == Body::Chapel;
	const bool north = this->site.body >= Body::Cabin && this->site.body <= Body::Lodge, toy = this->site.body >= Body::ToyCake;
	Cover cover = this->r.Chance(church ? .7 : north || toy ? .5 : this->site.body == Body::Shop || this->site.body == Body::Merchant ? .5 : .25) ? Cover::Slate : Cover::Pantile;
	if (north) cover = this->site.body == Body::Cabin && Random(this->site.seed ^ 0x6A55).Chance(GRASS_ROOFS) ? Cover::Pantile : Cover::Slate;
	this->wall = finish == Finish::Timber ? Pick(TIMBER, this->r) : finish == Finish::Boards ? Pick(BOARDS, this->r) : finish == Finish::Brick || finish == Finish::Stone ? Rgb(0xFFF4DC) : church ? Pick(TIMBER, this->r) : Pick(PLASTER, this->r);
	this->accent = Pick(ACCENT, this->r);
	this->frames = Pick(FRAMES, this->r);
	this->door = this->r.Chance(.6) ? this->accent : Pick(ACCENT, this->r);
	if (this->site.varied) { Random own(this->site.seed ^ 0xA3F1); constexpr int ALL[] = {piece::AWNING, piece::AWNING_PLAIN, piece::AWNING_ROUND, piece::AWNING_BOARD}; this->awning = ALL[own.Below(4)]; constexpr int GOODS[] = {piece::SHOP_WINDOW, piece::SHOP_FLOWERS, piece::SHOP_HATS, piece::SHOP_BOOKS, piece::SHOP_TOYS}; this->goods = GOODS[own.Below(5)]; }
	if (this->site.toy && !toy && Allows(this->site.body, Finish::Plaster)) finish = Finish::Plaster;
	V3 roof = this->site.varied ? RoofTint(this->site.town, this->site.seed, cover == Cover::Slate) : V3{1, 1, 1};
	if (this->site.north && !north && finish != Finish::Stone && Allows(this->site.body, Finish::Boards)) finish = Finish::Boards;
	if (north || (this->site.north && finish == Finish::Boards)) { this->wall = finish == Finish::Log ? Pick(LOGS, this->r) : Pick(NORDIC, this->r); constexpr V3 WOODS[] = {{1, 1, 1}, {.68, .70, .76}, {1.15, .92, .78}, {.84, .90, .82}}; roof = cover == Cover::Slate ? WOODS[Random(this->site.seed ^ 0x3C1).Below(4)] : V3{1, 1, 1}; }
	if (toy) { this->wall = Pick(CAKE, this->r); roof = Pick(CANDY, this->r); this->accent = Pick(CANDY, this->r); this->door = Pick(CANDY, this->r); this->frames = {1, 1, 1}; }
	if (this->site.toy && !toy) {
		const V3 want = Pick(CANDY, this->r), tile = cover == Cover::Slate ? V3{.097, .143, .203} : V3{.555, .110, .046};
		roof = {want.x / tile.x, want.y / tile.y, want.z / tile.z};
		this->wall = Pick(PLASTER, this->r); this->accent = Pick(CANDY, this->r); this->door = Pick(CANDY, this->r);
	}
	if (this->site.period > 0) {
		Random own(this->site.seed ^ 0x71D3);
		const bool first = this->site.period == 1;
		finish = Allows(this->site.body, Finish::Brick) && own.Chance(first ? .6 : .35) ? Finish::Brick : Finish::Plaster;
		this->wall = finish == Finish::Brick ? Rgb(0xFFF4DC) : first ? Pick(TIMBER, own) : Pick(LIGHT, own);
		cover = own.Chance(first ? .15 : .55) ? Cover::Slate : Cover::Pantile;
		if (this->site.varied) roof = RoofTint(this->site.town, this->site.seed, cover == Cover::Slate);
	}
	this->SetHeight();
	if (!std::isnan(this->site.entry.x)) {
		this->Steps(this->site.entry.x + 1.6, this->site.entry.y, 0, 1);
		this->Garden();
		return std::move(this->out);
	}
	this->OnHouse(piece::WALLS + WallPiece(body, static_cast<int>(finish)), {}, 0, this->wall);
	this->OnHouse(piece::ROOFS + body * COVERS + static_cast<int>(cover), {}, 0, roof);
	this->OnHouse(piece::FEET + body, {}, 0, this->site.toy && !toy && this->site.body == Body::Station ? [&] { const V3 want = Mix(Pick(CANDY, this->r), {1, 1, 1}, .25), stone = Rgb(0xBCAF9B); /* Of the foot. */ return V3{want.x / stone.x, want.y / stone.y, want.z / stone.z}; }() : V3{1, 1, 1});
	this->Openings(finish);
	if (this->site.body == Body::Corner && this->r.Chance(.6)) this->OnHouse(piece::VANE, {4.5, 2.6, 5.2 + 2.1 * 1.2 + .3}, 0);
	if (this->site.body == Body::Station) {
		for (double k : {-1.0, 1.0}) {
			const double yaw = k > 0 ? 0 : Pi;
			this->OnHouse(piece::WALL_CLOCK, {k * 4, 0, 5.0}, yaw);
			this->OnHouse(piece::NAME_SIGN, {k * 4, 0, 3.05}, yaw, this->accent);
			this->OnHouse(piece::HAND_HOUR, {k * 4.14, 0, 5.0}, yaw);
			this->OnHouse(piece::HAND_MINUTE, {k * 4.15, 0, 5.0}, yaw);
		}
		for (double y : {-7.2, 7.2}) this->OnGround(piece::BENCH, 3.5, y, 0, this->accent);
		if (this->site.toy) { // Striped cloth over the windows, and sweets beside the door.
			for (double k : {-1.0, 1.0}) for (double y : {6.55, 8.5, 10.45, -6.55, -8.5, -10.45}) { this->OnHouse(piece::AWNING, {k * 3, y, 2.52}, k > 0 ? 0 : Pi, this->accent); this->out.back().scale = .60; }
			for (double y : {-3.1, 3.1}) { this->OnGround(piece::LOLLY, 5.3, y, y); this->out.back().scale = .42; }
		}
		for (double y : {-1.75, 1.75, -9.6, 9.6}) this->OnGround(piece::TUB, std::abs(y) < 5 ? 4.55 : 3.6, y, 0);
		return std::move(this->out);
	}
	this->Surroundings();
	if (this->site.grass + this->site.vines > 0) this->Overgrown();
	return std::move(this->out);
}

} // namespace

std::vector<Placement> BuildHouse(const Site &site) { return Builder(site).Run(); }

/** Land of the sample: a hill that the street climbs, and a slope to one side. */
double SampleGround(double x, double y) { return 2.6 * std::sin(y * .045) + .055 * x + .35 * std::sin(x * .11 + 1) * std::sin(y * .08); }

std::vector<Placement> SampleStreet(int houses, uint64_t seed)
{
	std::vector<Placement> all;
	Random r(seed);
	for (int side = 0; side < 2; side++) {
		double y = 0;
		for (int i = 0; i < houses; i++) {
			Site site;
			site.body = static_cast<Body>((i + side * 2 + (i / HOUSES) * 2) % HOUSES);
			site.seed = r.Bits();
			const V3 low = PlanOf(site.body).Low(), high = PlanOf(site.body).High();
			const double wide = high.y - low.y, gap = r.In(2.2, 3.6);
			site.front = site.body == Body::Shop ? 0 : r.In(2.4, 3.4);
			const double middle = y + wide / 2, away = 5.2 + site.front + high.x + (site.body == Body::Shop ? 1.2 : 0);
			/* x looks to the street from both sides. */
			const V3 at{side == 0 ? -away : away, middle, 0};
			site.frame.o = {at.x, at.y, SampleGround(at.x, at.y)};
			if (side == 1) site.frame = site.frame.Turned(Pi);
			const Frame frame = site.frame;
			site.ground = [frame](double u, double v) { const V3 p = frame.At({u, v, 0}); return SampleGround(p.x, p.y) - frame.o.z; };
			const std::vector<Placement> house = BuildHouse(site);
			all.insert(all.end(), house.begin(), house.end());
			y += wide + gap;
			Placement tree;
			tree.piece = r.Chance(.5) ? piece::OAK : piece::BIRCH;
			tree.scale = r.In(.75, 1.1);
			const double tx = (side == 0 ? -1 : 1) * (away + r.In(9, 13)), ty = middle + r.Around(3);
			tree.frame.o = {tx, ty, SampleGround(tx, ty)};
			tree.frame = tree.frame.Turned(r.In(0, 2 * Pi));
			all.push_back(tree);
			if (i % 2 == side) {
				Placement lamp;
				lamp.piece = piece::STREET_LAMP;
				const double x = side == 0 ? -4.1 : 4.1, ly = y - gap / 2;
				lamp.frame.o = {x, ly, SampleGround(x, ly)};
				all.push_back(lamp);
			}
			if (i % 3 == 1) {
				Placement street = tree;
				street.piece = piece::BIRCH;
				street.scale = r.In(.7, .85);
				const double x = side == 0 ? -4.3 : 4.3, ly = y - gap / 2 - 1.2;
				street.frame.o = {x, ly, SampleGround(x, ly)};
				all.push_back(street);
			}
		}
	}
	return all;
}

std::vector<Placement> SampleVillage(uint64_t seed)
{
	std::vector<Placement> all;
	Random r(seed);
	struct Lot { Body body; double y; double front; bool left, right; };
	/* On both sides of the street, by the middle of each. Seen from the street, left is a larger y on the far side. */
	const Lot lots[2][8] = {
		{{Body::Farm, -14, 4, false, false}, {Body::Row, 1.5, 2.2, false, true}, {Body::Row, 6.5, 2.2, true, true}, {Body::Row, 11.5, 2.2, true, true}, {Body::Row, 16.5, 2.2, true, false}, {Body::Inn, 29, 3.6, false, false}, {Body::Cottage, 45, 3, false, false}, {Body::Merchant, 56, 2.6, false, false}},
		{{Body::School, -12, 8, false, false}, {Body::Corner, 5, 3, false, false}, {Body::Church, 23, 3.5, false, false}, {Body::Shop, 37, 0, false, false}, {Body::Chapel, 47, 3, false, false}, {Body::Gable, 56, 3, false, false}, {Body::End, 0, 0, false, false}, {Body::End, 0, 0, false, false}},
	};
	for (int side = 0; side < 2; side++) for (const Lot &lot : lots[side]) {
		if (lot.body == Body::End) continue;
		Site site;
		site.body = lot.body;
		site.seed = r.Bits();
		site.front = lot.front;
		site.left = lot.left;
		site.right = lot.right;
		const double away = 5.2 + lot.front + PlanOf(lot.body).High().x + (lot.body == Body::Shop ? 1.2 : lot.body == Body::Church || lot.body == Body::Chapel ? 1 : 0);
		const V3 at{side == 0 ? -away : away, lot.y, 0};
		site.frame.o = {at.x, at.y, SampleGround(at.x, at.y)};
		if (side == 1) site.frame = site.frame.Turned(Pi);
		const Frame frame = site.frame;
		site.ground = [frame](double u, double v) { const V3 p = frame.At({u, v, 0}); return SampleGround(p.x, p.y) - frame.o.z; };
		const std::vector<Placement> house = BuildHouse(site);
		all.insert(all.end(), house.begin(), house.end());
	}
	auto put = [&](int piece, double x, double y, double scale) { Placement p; p.piece = piece; p.scale = scale; p.frame.o = {x, y, SampleGround(x, y)}; p.frame = p.frame.Turned(x * 3 + y); all.push_back(p); };
	for (int i = 0; i < 34; i++) { const double x = r.In(32, 56) * (i % 2 == 0 ? -1 : 1), y = r.In(-26, 86), size = r.In(.8, 1.15); const int pick = r.Below(5); constexpr int WHAT[] = {piece::OAK, piece::BIRCH, piece::BEECH, piece::HAZEL, piece::SPRUCE}; if (x > 0 && x < 45 && y > 12 && y < 34) continue; put(WHAT[pick], x, y, size); }
	for (double y : {-4.0, 20.0, 38.5, 51.5}) for (double x : {-4.2, 4.2}) put(piece::STREET_LAMP, x, y, 1);
	for (double y : {13.2, 32.2}) put(piece::BEECH, 14, y, .9);
	return all;
}

std::vector<Placement> SampleTrees()
{
	std::vector<Placement> all;
	auto put = [&](Wild kind, bool snow, bool dying, double x, double y, uint32_t pick) {
		Placement p;
		p.piece = TreePiece(kind, snow, dying, pick);
		p.frame.o = {x, y, SampleGround(x, y)};
		p.frame = p.frame.Turned(x + y);
		all.push_back(p);
	};
	for (int i = 0; i < static_cast<int>(Wild::End); i++) put(static_cast<Wild>(i), false, false, 10 + i % 2 * 2, i * 6.5 - 10, 1);
	for (int i = 0; i < 5; i++) { constexpr Wild COLD[] = {Wild::Spruce, Wild::Pine, Wild::Birch, Wild::Willow, Wild::Bush}; put(COLD[i], true, false, 20, i * 6.5 - 10, 1); }
	put(Wild::Round, false, true, 20, 23, 1);
	put(Wild::Spruce, false, true, 20, 28, 1);
	return all;
}

std::vector<Placement> SampleWoods(uint64_t seed)
{
	std::vector<Placement> all;
	Random r(seed);
	auto put = [&](int piece, double x, double y, double scale) {
		Placement p;
		p.piece = piece;
		p.scale = scale * r.In(.85, 1.15);
		p.frame.o = {x, y, SampleGround(x, y)};
		p.frame = p.frame.Turned(r.In(0, 2 * Pi));
		all.push_back(p);
	};
	/* Each kind of tree once in front, and a mixed wood behind. */
	for (int i = 0; i < 7; i++) put(piece::OAK + i, 14 + (i % 2) * 2.5, i * 6.2, 1);
	for (int i = 0; i < 70; i++) { const double x = r.In(23, 58), y = r.In(-15, 60); put(r.Chance(.6) ? piece::SPRUCE + r.Below(2) : piece::OAK + r.Below(3), x, y, 1); }
	for (int i = 0; i < 10; i++) put(piece::HAZEL + i, 9 + (i % 2) * .8, 1 + i * 3.6, 1);
	for (int i = 0; i < 520; i++) {
		const double x = r.In(5.5, 24), y = r.In(-8, 46), kind = r.Unit();
		put(kind < .66 ? piece::GRASS : kind < .84 ? piece::MEADOW : kind < .92 ? piece::FERN : kind < .955 ? piece::HAZEL + r.Below(2) : piece::BOULDER + r.Below(4), x, y, kind > .92 ? .6 : 1);
	}
	return all;
}

} // namespace rv::art
