// Riverfold: the rules that make each house its own. Runs in the game.
#include "rvart/street.h"
#include <algorithm>

namespace rv::art {

namespace {

using Kind = Slot::Kind;

constexpr uint32_t PLASTER[] = {0xFFF4DC, 0xF7D9A0, 0xF2B98C, 0xE89B84, 0xC9DDC4, 0xBFD6E3, 0xF6E6E0, 0xE9C46A, 0xD8C7E0};
constexpr uint32_t TIMBER[] = {0xFFF6E4, 0xFBE8C4, 0xF6D6B8, 0xEFE6D2};
constexpr uint32_t BOARDS[] = {0x8FB3C4, 0xA9BF9A, 0xE8D7B0, 0xC96F55, 0xF4EFE2, 0x6E8FA6};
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

	double Ground(double x, double y) const { return this->site.ground ? this->site.ground(x, y) : 0; }
	void Add(int piece, V3 at, double yaw, V3 tint = {1, 1, 1}, double scale = 1) { this->out.push_back({piece, this->site.frame.Moved(at).Turned(yaw), scale, tint}); }
	/** On the house, so above its floor. */
	void OnHouse(int piece, V3 at, double yaw, V3 tint = {1, 1, 1}, double scale = 1) { this->Add(piece, at + V3{0, 0, this->floor}, yaw, tint, scale); }
	void OnGround(int piece, double x, double y, double yaw, V3 tint = {1, 1, 1}, double scale = 1) { this->Add(piece, {x, y, this->Ground(x, y)}, yaw, tint, scale); }
	void SetHeight();
	void Openings(Finish finish);
	void Entrance(const Slot &slot);
	void Garden();
	void Fence(V3 a, V3 b, int piece, V3 tint);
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
	const int window = finish == Finish::Timber ? (this->r.Chance(.7) ? 2 : 0) : finish == Finish::Brick ? (this->r.Chance(.6) ? 1 : 3) : this->r.Below(4);
	const bool shutters = finish != Finish::Timber && this->r.Chance(.65), boxes = this->r.Chance(.75), oriel = this->site.body == Body::Merchant && this->r.Chance(.6);
	const double full = this->r.In(.35, 1); // Part of the windows that have flowers.
	for (const Slot &slot : this->plan.slots) {
		const V3 way{std::cos(slot.yaw), std::sin(slot.yaw), 0};
		switch (slot.kind) {
			case Kind::Attic: this->OnHouse(piece::ATTIC, slot.at, slot.yaw, this->frames); continue;
			case Kind::ShopWindow:
				this->OnHouse(piece::SHOP_WINDOW, slot.at, slot.yaw, this->accent);
				this->OnHouse(piece::AWNING, slot.at + V3{0, 0, 2.62}, slot.yaw, this->accent);
				continue;
			case Kind::Door: this->Entrance(slot); continue;
			case Kind::Dormer: this->OnHouse(piece::DORMER, slot.at, slot.yaw, this->frames); continue;
			case Kind::Chimney: {
				const int which = this->r.Below(CHIMNEYS);
				this->OnHouse(piece::CHIMNEY + which, slot.at, this->plan.volumes[slot.volume].roof == Volume::Roof::AlongX ? Pi / 2 : 0);
				continue;
			}
			case Kind::Window: break;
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
		if (shutters && room) this->OnHouse(piece::SHUTTERS, slot.at, slot.yaw, this->accent);
		if (boxes && (front || slot.floor > 0) && this->r.Chance(front ? full : full * .4)) this->OnHouse(piece::FLOWER_BOX, slot.at, slot.yaw, this->accent);
	}
}

void Builder::Entrance(const Slot &slot)
{
	this->OnHouse(piece::DOOR + this->r.Below(DOORS), slot.at, slot.yaw, this->door);
	double x = slot.at.x + .10;
	const bool shop = this->site.body == Body::Shop;
	if (slot.side == 2) return; // To the platform.
	if (this->site.body == Body::Station) for (double y : {-1.05, 1.05}) this->OnHouse(piece::WALL_LAMP, slot.at + V3{0, y, 1.85}, 0);
	if (this->site.body == Body::Corner || (this->site.body == Body::Cottage && this->r.Chance(.5))) {
		this->OnHouse(piece::PORCH, slot.at, slot.yaw, this->wall);
		x = slot.at.x + 1.45;
	} else if (!shop && this->site.body != Body::Gable && this->r.Chance(.6)) {
		this->OnHouse(piece::HOOD, slot.at, slot.yaw);
	}
	/* As many steps as the slope asks for. */
	const double drop = this->floor + slot.at.z - this->Ground(x + .4, slot.at.y);
	const int steps = std::clamp(static_cast<int>(std::ceil(drop / .17 - .3)), 0, 16);
	for (int i = 0; i < steps - 1 || i == 0; i++) this->OnHouse(piece::STEP, {x + i * .30, slot.at.y, slot.at.z - .02 - (i + (x > slot.at.x + 1 ? 1 : 0)) * .17}, 0);
	if (x < slot.at.x + 1 && !shop && this->site.body != Body::Station) this->OnHouse(piece::WALL_LAMP, slot.at + V3{0, .95, 1.75}, 0);
	if (!shop) return;
	this->OnHouse(piece::SIGN + this->r.Below(SIGNS), {slot.at.x, slot.at.y + (this->r.Chance(.5) ? .98 : -.98), 3.05}, 0, this->accent);
	const V3 low = this->plan.Low(), high = this->plan.High();
	if (this->r.Chance(.8)) this->OnGround(piece::CRATES, high.x + .5, this->r.In(1.7, 2.6), 0);
	if (this->r.Chance(.6)) this->OnGround(piece::BICYCLE, high.x + .08, low.y + 1.4, 0, this->door);
}

/** Pieces in a line that follows the ground. */
void Builder::Fence(V3 a, V3 b, int which, V3 tint)
{
	const double length = std::hypot(b.x - a.x, b.y - a.y);
	const int count = static_cast<int>(std::lround(length / 1.5));
	if (count < 1) return;
	const double yaw = std::atan2(b.y - a.y, b.x - a.x) - Pi / 2;
	for (int i = 0; i < count; i++) {
		const V3 p = Mix(a, b, static_cast<double>(i) / count), q = Mix(a, b, static_cast<double>(i + 1) / count), m = (p + q) * .5;
		const double h0 = this->Ground(p.x, p.y), h1 = this->Ground(q.x, q.y), tilt = std::atan2(h1 - h0, length / count);
		const Frame f = this->site.frame.Moved({m.x, m.y, (h0 + h1) / 2}).Turned(yaw).Rolled(tilt);
		this->out.push_back({which, f, length / count / 1.5 / std::cos(tilt), tint});
	}
}

void Builder::Garden()
{
	const V3 low = this->plan.Low(), high = this->plan.High();
	const Slot &door = *std::find_if(this->plan.slots.begin(), this->plan.slots.end(), [](const Slot &s) { return s.kind == Kind::Door; });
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
	if (this->r.Chance(.5)) this->OnGround(piece::LAUNDRY, low.x - 3, (low.y + high.y) / 2, 0);
	if (depth < 1.8 || this->site.body == Body::Shop) return;
	/* A garden to the street, with a path to the gate. */
	const double edge = high.x + depth, y0 = low.y - .5, y1 = high.y + .5;
	const bool hedge = this->r.Chance(.4);
	const V3 paint = hedge ? V3{1, 1, 1} : this->r.Chance(.7) ? Rgb(0xFBF7EA) : this->accent;
	const int which = hedge ? piece::HEDGE : piece::PICKETS;
	this->Fence({edge, y0, 0}, {edge, door.at.y - .58, 0}, which, paint);
	this->Fence({edge, door.at.y + .58, 0}, {edge, y1, 0}, which, paint);
	this->OnGround(piece::GATE, edge, door.at.y, 0, hedge ? this->accent : paint);
	this->Fence({high.x + .2, y0, 0}, {edge, y0, 0}, which, paint);
	this->Fence({edge, y1, 0}, {high.x + .2, y1, 0}, which, paint);
	const double wall = high.x; // Plants along the wall and along the fence, away from the path.
	for (double y = y0 + .55; y < y1 - .4; y += this->r.In(.75, 1.15)) {
		if (std::abs(y - door.at.y) < 1.5) continue;
		const bool wing = this->site.body == Body::Corner && y < .3;
		const double front = wing ? this->plan.volumes[0].x1 : wall, turn = this->r.In(0, 2 * Pi), size = this->r.In(.8, 1.15);
		this->OnGround(this->r.Chance(.45) ? piece::BUSH : piece::FLOWERS, front + .62, y, turn, {1, 1, 1}, size);
	}
	for (double y = y0 + .6; y < y1 - .5; y += this->r.In(.7, 1.6)) {
		if (std::abs(y - door.at.y) < 1.1) continue;
		const double turn = this->r.In(0, 2 * Pi), size = this->r.In(.8, 1.2);
		this->OnGround(piece::FLOWERS, edge - .5, y, turn, {1, 1, 1}, size);
	}
	if (this->r.Chance(.5)) this->OnGround(piece::BENCH, wall + depth * .52, door.at.y > 0 ? low.y + 1.3 : high.y - 1.3, 0, this->accent);
}

std::vector<Placement> Builder::Run()
{
	const int body = static_cast<int>(this->site.body);
	const Finish finish = static_cast<Finish>(this->r.Below(FINISHES));
	const Cover cover = this->r.Chance(this->site.body == Body::Shop || this->site.body == Body::Merchant ? .5 : .25) ? Cover::Slate : Cover::Pantile;
	this->wall = finish == Finish::Timber ? Pick(TIMBER, this->r) : finish == Finish::Boards ? Pick(BOARDS, this->r) : finish == Finish::Brick ? Rgb(0xFFF4DC) : Pick(PLASTER, this->r);
	this->accent = Pick(ACCENT, this->r);
	this->frames = Pick(FRAMES, this->r);
	this->door = this->r.Chance(.6) ? this->accent : Pick(ACCENT, this->r);
	this->SetHeight();
	this->OnHouse(piece::WALLS + body * FINISHES + static_cast<int>(finish), {}, 0, this->wall);
	this->OnHouse(piece::ROOFS + body * COVERS + static_cast<int>(cover), {}, 0);
	this->OnHouse(piece::FEET + body, {}, 0);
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
		for (double y : {-1.75, 1.75, -9.6, 9.6}) this->OnGround(piece::TUB, std::abs(y) < 5 ? 4.55 : 3.6, y, 0);
		return std::move(this->out);
	}
	this->Garden();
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
