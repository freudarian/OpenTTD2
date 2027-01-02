// Riverfold: the rules for houses of the dry south: blocks with flat roofs, terraces and shade. Runs in the game.
#include "rvart/adobe.h"
#include "rvart/yard.h"
#include "rvart/safe.h"
#include "rvart/industry.h"
#include <algorithm>
#include <array>

namespace rv::art {

bool HasAdobe(Town kind)
{
	switch (kind) {
		case Town::GableHouse: case Town::Cottage: case Town::WorkersRow: case Town::Villa: case Town::GardenHouse: case Town::WingHouse: case Town::Merchant: case Town::Shop: case Town::Workshop: case Town::Inn: case Town::Farmhouse: case Town::TownFlats: return true;
		default: return false;
	}
}

namespace {

/** Two closed parts of a wooden wall beside each other are one piece: its boards run along the wall. Only when the last piece is such a part. */
bool Wider(std::vector<Placement> &all, double w)
{
	if (all.empty() || all.back().piece != piece::HUT_BLANK || all.back().stretch.y + w / HUT_BAY > 2.95) return false;
	Placement &last = all.back();
	last.frame.o = last.frame.o + last.frame.y * (w / 2);
	last.stretch.y += w / HUT_BAY;
	return true;
}

constexpr V3 WHITE{1, 1, 1};
template <size_t N> V3 Pick(const uint32_t (&all)[N], Random &r) { return Rgb(all[r.Below(static_cast<int>(N))]); }
constexpr uint32_t WALLS[] = {0xF6EBD4, 0xEAD2A6, 0xE2BC90, 0xF7F2E6, 0xE8C2A6, 0xDDB183}, WOODS[] = {0x2F7F9A, 0x2F6B5E, 0x7A4F32, 0x4F7FA8, 0x8A5A3A}, CLOTHS[] = {0xC9583C, 0x2F7F8A, 0xE0A63A, 0x7A4A8A, 0x4E7F5A};

class Mason {
public:
	explicit Mason(const TownArt &art) : art(art), r(art.seed ^ 0xAD0BE), wall(Pick(WALLS, this->r)), wood(Pick(WOODS, this->r)), cloth(Pick(CLOTHS, this->r)) {}
	TownLook Run();

private:
	const TownArt &art;
	Random r;
	V3 wall, wood, cloth;
	TownLook out;
	struct Block { double x0, x1, y0, y1, z; int floors; bool foot; std::array<bool, 4> shut{}; };

	void Add(int piece, const Frame &f, V3 tint = WHITE, V3 stretch = WHITE, double scale = 1) { this->out.still.push_back({piece, f, scale, tint, stretch}); }
	Frame At(V3 p, double yaw = 0) const { return this->art.frame.Moved(p).Turned(yaw); }
	void Stand(int piece, double x, double y, double yaw = 0, double scale = 1, V3 tint = WHITE) { this->Add(piece, this->At({x, y, this->art.ground ? this->art.ground(x, y) : 0}, yaw), tint, WHITE, scale); }
	void Build(const Block &b, const SafeFunction<int(int side, int floor, int i, int count)> &pick, const SafeFunction<bool(V3)> &covered);
};

/** Walls, corners, the roof and its edge. `covered` says where another block stands on the roof. */
void Mason::Build(const Block &b, const SafeFunction<int(int side, int floor, int i, int count)> &pick, const SafeFunction<bool(V3)> &covered)
{
	const double top = b.z + b.floors * ADOBE_FLOOR, down = this->art.base + .4;
	for (int side = 0; side < 4; side++) {
		const double yaw = side * Pi / 2, mx = (b.x0 + b.x1) / 2, my = (b.y0 + b.y1) / 2;
		const V3 at = side == 0 ? V3{b.x1, my, b.z} : side == 1 ? V3{mx, b.y1, b.z} : side == 2 ? V3{b.x0, my, b.z} : V3{mx, b.y0, b.z}, along{-std::sin(yaw), std::cos(yaw), 0}, in{-std::cos(yaw), -std::sin(yaw), 0};
		const double whole = side % 2 == 0 ? b.y1 - b.y0 : b.x1 - b.x0, length = whole - 2 * ADOBE_ROUND;
		const int count = std::max(1, static_cast<int>(std::lround(length / ADOBE_BAY)));
		const double wide = length / count, k = wide / ADOBE_BAY;
		/* Parts without an opening are stretched over as many bays as they can, so that there are fewer. */
		auto run = [&](int piece, int from, int n, double z, V3 tint, double tall) { this->Add(piece, this->At(at + along * ((from + n / 2.0) * wide - length / 2) + V3{0, 0, z}, yaw), tint, {1, k * n, tall}); };
		if (b.foot) run(piece::ADOBE_FOOT, 0, count, 0, this->wall, down / 2);
		for (int floor = 0; floor < b.floors; floor++) {
			int blank = 0;
			for (int i = 0; i < count; i++) {
				const int what = b.shut[side] ? piece::ADOBE_BLANK : pick(side, floor, i, count);
				if (what == piece::ADOBE_BLANK) { blank++; continue; }
				if (blank > 0) run(piece::ADOBE_BLANK, i - blank, blank, floor * ADOBE_FLOOR, this->wall, 1);
				blank = 0;
				run(what, i, 1, floor * ADOBE_FLOOR, this->wall, 1);
			}
			if (blank > 0) run(piece::ADOBE_BLANK, count - blank, blank, floor * ADOBE_FLOOR, this->wall, 1);
		}
		int open = 0;
		for (int i = 0; i <= count; i++) {
			const bool there = i < count && (!covered || !covered(at + along * ((i + .5) * wide - length / 2) + in * .3));
			if (there) { open++; continue; }
			if (open > 0) run(piece::ADOBE_TOP, i - open, open, top - b.z, this->wall, 1);
			open = 0;
		}
		const V3 corner = at + along * (whole / 2);
		if (b.foot) this->Add(piece::ADOBE_CORNER, this->At(corner + V3{0, 0, -down}, yaw), this->wall * .82, {1, 1, down / ADOBE_FLOOR});
		this->Add(piece::ADOBE_CORNER, this->At(corner, yaw), this->wall, {1, 1, static_cast<double>(b.floors)});
		const V3 post = corner + V3{0, 0, top - b.z};
		if (!covered || !covered(post + in * .3 - along * .3)) this->Add(piece::ADOBE_POST, this->At(post, yaw), this->wall);
	}
	const double w = b.x1 - b.x0 - .3, d = b.y1 - b.y0 - .3;
	this->Add(piece::ADOBE_ROOF, this->At({(b.x0 + b.x1) / 2, (b.y0 + b.y1) / 2, top + .08}), this->wall, {w / 4, d / 4, 1});
}

TownLook Mason::Run()
{
	const TownArt &a = this->art;
	const bool shop = a.kind == Town::Shop || a.kind == Town::Merchant || a.kind == Town::Workshop, grand = a.kind == Town::Villa || a.kind == Town::Inn || a.kind == Town::Farmhouse;
	const int floors = std::clamp(a.floors, 1, 5);
	const double x0 = -a.depth / 2, x1 = a.depth / 2, y0 = -a.width / 2 + (a.left ? 0 : .3), y1 = a.width / 2 - (a.right ? 0 : .3), wide = y1 - y0;
	const int bays = std::max(1, static_cast<int>(std::lround((wide - 2 * ADOBE_ROUND) / ADOBE_BAY)));
	const double bay = (wide - 2 * ADOBE_ROUND) / bays;
	/* The highest floor covers only a part, and the rest is a terrace. */
	const bool terrace = floors > 1 && bays > 1, high = this->r.Chance(.5);
	const int part = terrace ? std::max(1, bays - 1 - (bays > 3 ? this->r.Below(2) : 0)) : 0;
	const double cut = part * bay + 2 * ADOBE_ROUND, u0 = high ? y1 - cut : y0, u1 = high ? y1 : y0 + cut;
	const int deep = std::max(1, static_cast<int>(std::lround((a.depth - 2 * ADOBE_ROUND) / ADOBE_BAY)));
	const double ux0 = terrace && deep > 2 && this->r.Chance(.5) ? x0 + (a.depth - 2 * ADOBE_ROUND) / deep : x0; // Sometimes also a terrace at the back.
	const int door = this->r.Below(bays);
	auto opening = [&, door, shop](int side, int floor, int i, int count) {
		if (floor == 0 && side == 0) return i == std::min(door, count - 1) ? piece::ADOBE_DOOR : shop ? piece::ADOBE_SHOP : this->r.Chance(.75) ? piece::ADOBE_WINDOW : piece::ADOBE_BLANK;
		const double chance = side == 0 ? .8 : side == 2 ? .55 : .35;
		if (!this->r.Chance(chance)) return piece::ADOBE_BLANK;
		return side == 0 && floor > 0 && this->r.Chance(.45) ? piece::ADOBE_SCREEN : piece::ADOBE_WINDOW;
	};
	Block low{x0, x1, y0, y1, 0, terrace ? floors - 1 : floors, true, {false, a.right, false, a.left}};
	auto covered = [&](V3 p) { return terrace && p.y > u0 && p.y < u1 && p.x > ux0; };
	this->Build(low, opening, covered);
	const double top = low.floors * ADOBE_FLOOR;
	if (terrace) {
		const Block up{ux0, x1, u0, u1, top, 1, false, {false, high && a.right, false, !high && a.left}};
		this->Build(up, [&](int side, int, int i, int count) { if (side == (high ? 3 : 1)) return i == count / 2 ? piece::ADOBE_DOOR : piece::ADOBE_BLANK; return opening(side, 1, i, count); }, {});
		/* Life on the terrace. */
		const double m0 = high ? y0 : u1, m1 = high ? u0 : y1, my = (m0 + m1) / 2, z = top + .13;
		const double room = m1 - m0;
		if (room > 3.6) this->Add(piece::SHADE_SEAT, this->At({x0 + 2.1, my, z}, 0), this->cloth);
		this->Add(piece::CLAY_JARS, this->At({x1 - .9, m0 + (high ? .9 : room - .9), z}, Pi), WHITE);
		if (room > 2.4 && a.depth > 8) this->Add(this->r.Chance(.5) ? piece::LAUNDRY : piece::POTS, this->At({x1 - 3.4, my, z}, Pi / 2), WHITE, WHITE, .75);
	} else {
		if (this->r.Chance(.7)) this->Add(piece::CLAY_JARS, this->At({x0 + 1, y0 + 1.1, top + .13}, 0), WHITE, WHITE, 1.1);
		if (a.depth > 7 && wide > 6 && this->r.Chance(.6)) this->Add(piece::SHADE_SEAT, this->At({0, 0, top + .13}, this->r.Chance(.5) ? Pi : 0), this->cloth);
	}
	if (grand && this->r.Chance(.7)) { const double s = std::min({1.25, (a.depth - 1.4) / 3.4, (terrace ? cut - 1.4 : wide - 1.4) / 3.4}); if (s > .6) this->Add(piece::ADOBE_DOME, this->At({terrace ? 0 : x0 + 2.2 * s, terrace ? (u0 + u1) / 2 : y1 - 2.2 * s, floors * ADOBE_FLOOR + .13}), Rgb(this->r.Chance(.5) ? 0xF7F2E6 : 0x7FB7BE), WHITE, s); }
	/* On the highest roof. */
	const double r0 = terrace ? u0 : y0, r1 = terrace ? u1 : y1, sky = floors * ADOBE_FLOOR + .13, q = this->r.Unit();
	if (terrace && !(grand && this->out.still.back().piece == piece::ADOBE_DOME)) {
		if (q < .35) this->Add(piece::LAUNDRY, this->At({ux0 + 1.8, (r0 + r1) / 2, sky}), WHITE);
		else if (q < .6 && r1 - r0 > 4.2) this->Add(piece::SHADE_SEAT, this->At({ux0 + 2.2, (r0 + r1) / 2, sky}), this->cloth);
		else if (q < .85) this->Add(piece::CLAY_JARS, this->At({ux0 + .9, r0 + 1.1, sky}), WHITE, WHITE, 1.3);
	}
	/* Before the house. */
	const double y = y0 + ADOBE_ROUND + (std::min(door, bays - 1) + .5) * bay;
	for (int i = 0; i < bays; i++) if (i != std::min(door, bays - 1) && (shop || this->r.Chance(.25))) {
		const double at = y0 + ADOBE_ROUND + (i + .5) * bay;
		if (a.front > 1.3 || shop) this->Add(piece::SHADE_CLOTH, this->At({x1, at, 2.62}), this->cloth);
	}
	if (this->r.Chance(.6)) this->Stand(piece::CLAY_JARS, x1 + .45, y + 1.25 < y1 - .5 ? y + 1.3 : y - 1.3, 0, .9);
	else this->Stand(piece::BENCH, x1 + .5, y - 1.7 > y0 ? y - 1.7 : y + 1.7, 0, 1, this->wood);
	if (a.front > 2.2 && !shop) {
		for (double k : {-1.0, 1.0}) { const double at = k < 0 ? y0 + .7 : y1 - .7; if (std::abs(at - y) > 1.2) { const double kind = this->r.Unit(); this->Stand(kind < .4 ? piece::CACTUS : kind < .7 ? piece::PALM : piece::CITRUS, x1 + a.front * .55, at, this->r.In(0, 6), kind < .4 ? .5 : kind < .7 ? .6 : .75); } }
	}
	return std::move(this->out);
}

} // namespace

TownLook BuildAdobe(const TownArt &art) { return Mason(art).Run(); }

TownLook BuildHut(const TownArt &a)
{
	TownLook out;
	Random r(a.seed ^ 0x4B17);
	constexpr uint32_t WOOD[] = {0x5FB3AE, 0xF0C65A, 0xE98A6B, 0xF5EEDD, 0x8CB86A, 0x7FA8CF, 0xC9925F, 0xB98050, 0xE7B0A0}, TIN[] = {0xB5533C, 0x7F9C8E, 0xA9ADAB, 0xC27A4E, 0x5E8A96}, CLOTH[] = {0xC9583C, 0x2F7F8A, 0xE0A63A};
	const V3 wall = Pick(WOOD, r), frame = Rgb(0xF4EEDF);
	const bool shop = a.kind == Town::Shop || a.kind == Town::Merchant || a.kind == Town::Workshop, tin = a.year >= 1890 && r.Chance(a.floors > 2 ? .85 : a.year < 1930 ? .3 : .55);
	const int floors = std::clamp(a.floors, 1, 5);
	const auto add = [&](int piece, V3 at, double yaw = 0, V3 tint = WHITE, V3 stretch = WHITE, double scale = 1) { out.still.push_back({piece, a.frame.Moved(at).Turned(yaw), scale, tint, stretch}); };
	const auto stand = [&](int piece, double x, double y, double yaw = 0, double scale = 1, V3 tint = WHITE) { add(piece, {x, y, a.ground ? a.ground(x, y) : 0}, yaw, tint, WHITE, scale); };
	const double deck = a.depth > 6.4 ? HUT_DEEP : 0, x0 = -a.depth / 2 + .25, x1 = a.depth / 2 - deck - (deck > 0 ? .05 : .15), y0 = -a.width / 2 + (a.left ? 0 : .35), y1 = a.width / 2 - (a.right ? 0 : .35);
	const double lift = HUT_LIFT, wide = y1 - y0, down = a.base + .4;
	const int bays = std::max(1, static_cast<int>(std::lround(wide / HUT_BAY))), door = bays > 2 ? 1 + r.Below(bays - 2) : r.Below(bays);
	const double bay = wide / bays, k = bay / HUT_BAY;
	/* Posts under the house. Between them it is open, for the water and the air. */
	for (int i = 0; i <= bays; i++) for (double x : {x0 + .12, (x0 + x1) / 2, x1 - .12}) add(piece::HUT_POST, {x, std::clamp(y0 + i * bay, y0 + .1, y1 - .1), -down}, 0, Rgb(0xB79A78), {1.3, 1.3, down + lift});
	/* Grass and vines climb up from the land, past the open space under the house. */
	std::array<WallFoot, 4> feet;
	for (int floor = 0; floor < floors; floor++) {
		const double z = lift + floor * HUT_FLOOR;
		for (int side = 0; side < 4; side++) {
			const bool shut = (side == 1 && a.right) || (side == 3 && a.left);
			const double yaw = side * Pi / 2, whole = side % 2 == 0 ? wide : x1 - x0;
			const V3 at = side == 0 ? V3{x1, (y0 + y1) / 2, z} : side == 1 ? V3{(x0 + x1) / 2, y1, z} : side == 2 ? V3{x0, (y0 + y1) / 2, z} : V3{(x0 + x1) / 2, y0, z}, along{-std::sin(yaw), std::cos(yaw), 0};
			const int count = side % 2 == 0 ? bays : std::max(1, static_cast<int>(std::lround(whole / HUT_BAY)));
			const double w = whole / count;
			feet[side].at = a.frame.Moved({at.x, at.y, 0}).Turned(yaw); feet[side].half = whole / 2; feet[side].high = z + HUT_FLOOR;
			for (int i = 0; i < count; i++) {
				int what = !shut && r.Chance(side == 0 ? .85 : side == 2 ? .55 : .5) ? piece::HUT_WINDOW : piece::HUT_BLANK;
				if (side == 0 && floor == 0) what = i == door ? piece::HUT_DOOR : shop ? piece::HUT_SHOP : what;
				else if (side == 0 && i == door && deck > 0) what = piece::HUT_DOOR;
				if (what != piece::HUT_BLANK) feet[side].gaps.push_back({(i + .5) * w - whole / 2, .8, z + .5, z + 2.6});
				if (what == piece::HUT_BLANK && i > 0 && Wider(out.still, w)) continue;
				add(what, at + along * ((i + .5) * w - whole / 2), yaw, wall, {1, w / HUT_BAY, 1});
			}
		}
		if (deck > 0) for (int i = 0; i < bays; i++) add(floor == 0 && (i == door || shop) ? piece::HUT_DECK_OPEN : piece::HUT_DECK, {x1, y0 + (i + .5) * bay, z}, 0, frame, {1, k, 1});
	}
	if (a.grass + a.vines > 0) for (int side = 0; side < 4; side++) {
		WallFoot &foot = feet[side];
		if ((side == 1 && a.right) || (side == 3 && a.left)) continue;
		if (side == 0) { foot.at = foot.at.Moved({deck, 0, 0}); foot.gaps = {{(door + .5) * bay - wide / 2, 1, -9, 9}}; } // Below the veranda, beside the steps.
		foot.ground = [&a, f = foot.at](double y) { const V3 d = f.Moved({.1, y, 0}).o - a.frame.o; return a.ground ? a.ground(Dot(d, a.frame.x), Dot(d, a.frame.y)) : 0.; };
		Overgrow(out.still, foot, a.grass, side == 0 && deck > 0 ? 0 : a.vines, a.seed * 16 + side);
	}
	const double top = lift + floors * HUT_FLOOR;
	for (double x : {x0, x1}) for (double y : {y0, y1}) add(piece::HUT_POST, {x, y, lift}, 0, frame, {1, 1, top - lift});
	if (deck > 0) for (int i = 0; i <= bays; i++) for (int part = 0; part < 1; part++) add(piece::HUT_POST, {x1 + HUT_DEEP - .10, std::clamp(y0 + i * bay, y0 + .07, y1 - .07), -down}, 0, frame, {.8, .8, top + down});
	/* The roof reaches far out, but not over a neighbour. */
	const double out_ = tin ? .55 : .75, rx0 = x0 - std::min(out_, .5), rx1 = x1 + deck + out_ * .8, ry0 = y0 - (a.left ? 0 : out_ * .8), ry1 = y1 + (a.right ? 0 : out_ * .8), dx = rx1 - rx0, dy = ry1 - ry0;
	const bool turned = dx > dy;
	const double small = std::min(dx, dy), high = std::clamp(small / 8, .62, 1.25) * (tin ? .85 : 1.1);
	add(tin ? piece::HUT_TIN : piece::HUT_THATCH, {(rx0 + rx1) / 2, (ry0 + ry1) / 2, top - .02}, turned ? Pi / 2 : 0, tin ? Pick(TIN, r) * r.In(.9, 1.1) : V3{1, 1, 1} * r.In(.82, 1.12), turned ? V3{dy / 8, dx / 8, high} : V3{dx / 8, dy / 8, high});
	/* Steps, and life on the veranda. */
	const double front = x1 + deck, dy_ = y0 + (door + .5) * bay;
	add(piece::HUT_STEPS, {front, dy_, lift}, 0, Rgb(0xB79A78));
	if (deck > 0) for (int i = 0; i < bays; i++) if (i != door) {
		const double y = y0 + (i + .5) * bay, q = r.Unit();
		if (q < .22) add(piece::BENCH, {x1 + .45, y, lift + .03}, 0, Pick(CLOTH, r));
		else if (q < .45) add(piece::POTS, {x1 + 1.3, y, lift + .03}, 0, WHITE, WHITE, .8);
		else if (q < .58) add(piece::CLAY_JARS, {x1 + .5, y, lift + .03}, 0, WHITE, WHITE, .8);
		else if (q < .72 && floors > 1 && !shop) add(piece::LAUNDRY, {x1 + 1.0, y, lift + HUT_FLOOR + .03}, 0, WHITE, WHITE, .6);
	}
	/* The forest comes up to the house. */
	if (a.front > 2) for (int i = 0; i < bays + 1; i++) {
		const double y = y0 + r.Unit() * wide, x = front + r.In(.8, std::min(a.front, 4.0) - .4);
		if (std::abs(y - dy_) < 1.3) continue;
		const double q = r.Unit();
		stand(q < .45 ? piece::FERN : q < .75 ? piece::BUSH : q < .9 ? piece::FLOWERS : piece::PALM, x, y, r.In(0, 2 * Pi), q < .45 ? r.In(1.0, 1.6) : q < .9 ? r.In(.7, 1.0) : r.In(.45, .6));
	}
	return out;
}

/* ---- Public buildings. ---- */

bool HasSouthHall(Town kind)
{
	switch (kind) {
		case Town::Chapel: case Town::Church: case Town::TownHall: case Town::School: case Town::PostOffice: case Town::Theatre: case Town::Museum: case Town::Hospital: case Town::FireStation: case Town::MarketHall: case Town::Warehouse: return true;
		default: return false;
	}
}

namespace {

/** One plan for both worlds. In the desert it is of blocks with flat roofs, domes and arches, and in the rainforest of boards on posts with wide roofs. */
class Hall {
public:
	explicit Hall(const TownArt &art) : art(art), r(art.seed ^ 0x9A11), wood(!art.dry), tin(art.year >= 1905 && r.Chance(.5)), lift(wood ? HUT_LIFT : 0), storey(wood ? HUT_FLOOR : ADOBE_FLOOR), unit(wood ? HUT_BAY : ADOBE_BAY) {}
	TownLook Run();

private:
	enum What : uint8_t { Blank, Window, Door, Front, Gate, Fine };
	using Choose = SafeFunction<What(int side, int floor, int i, int count)>;
	const TownArt &art;
	Random r;
	const bool wood, tin;
	const double lift, storey, unit;
	V3 wall, trim = Rgb(0xF4EEDF), roof, dome;
	TownLook out;

	Frame At(V3 p, double yaw = 0) const { return this->art.frame.Moved(p).Turned(yaw); }
	double Land(double x, double y) const { return this->art.ground ? this->art.ground(x, y) : 0; }
	void Add(int piece, const Frame &f, V3 tint = WHITE, V3 stretch = WHITE, double scale = 1) { this->out.still.push_back({piece, f, scale, tint, stretch}); }
	void Stand(int piece, double x, double y, double yaw = 0, double scale = 1, V3 tint = WHITE) { this->Add(piece, this->At({x, y, this->Land(x, y)}, yaw), tint, WHITE, scale); }
	void Lamp(V3 at, double size) { this->out.marks.push_back({Mark::Kind::Lamp, this->art.frame.At(at), size}); }
	void Clock(V3 at, double yaw, double size)
	{
		const Frame f = this->At(at, yaw);
		const double hour = this->r.In(0, 2 * Pi);
		this->Add(piece::WALL_CLOCK, f, WHITE, WHITE, size);
		this->Add(piece::HAND_HOUR, f.Moved({.14 * size, 0, 0}).Rolled(-hour), WHITE, WHITE, size);
		this->Add(piece::HAND_MINUTE, f.Moved({.16 * size, 0, 0}).Rolled(-hour * 12), WHITE, WHITE, size);
	}
	void Flag(double x, double y)
	{
		constexpr uint32_t ALL[] = {0xD9483B, 0x2F6FA8, 0x3E8E6A, 0xE0A030};
		const Frame f = this->At({x, y, this->Land(x, y)});
		this->Add(piece::FLAG_POLE, f);
		this->out.moving.push_back({Mover::Way::Swing, {piece::FLAG, f.Moved({0, 0, 5.85}).Turned(this->r.In(-.6, .6)), 1, Pick(ALL, this->r), WHITE}, .22, .25, this->r.In(0, 9), 0});
	}
	void Box(double x0, double x1, double y0, double y1, double z, int floors, bool ground, const Choose &pick, unsigned shut = 0);
	void Roof(double x0, double x1, double y0, double y1, double z, double over, double steep = 1);
	void Dome(double x, double y, double z, double wide) { this->Add(piece::ADOBE_DOME, this->At({x, y, z + .13}), this->dome, WHITE, wide / 3.3); }
	/** A veranda along the front, with a place to go up. */
	void Porch(double x, double y0, double y1, double top, int door, int count);
	void Tower(double x, double y, double wide, double z, int floors, bool ground, bool clock);
	/** A second roof above the first, with windows between them; in the desert a dome on a drum. */
	void Crown(double x0, double x1, double y0, double y1, double z, double part);
	double High(double span) const { return std::clamp(span / 8, .5, 1.45) * (this->tin ? .85 : 1.0) * (this->tin ? 2.6 : 3.0); }
};

void Hall::Box(double x0, double x1, double y0, double y1, double z, int floors, bool ground, const Choose &pick, unsigned shut)
{
	const double top = z + floors * this->storey, down = this->art.base + .4;
	for (int side = 0; side < 4; side++) {
		const double yaw = side * Pi / 2, mx = (x0 + x1) / 2, my = (y0 + y1) / 2, whole = side % 2 == 0 ? y1 - y0 : x1 - x0, length = this->wood ? whole : whole - 2 * ADOBE_ROUND;
		const V3 at = side == 0 ? V3{x1, my, z} : side == 1 ? V3{mx, y1, z} : side == 2 ? V3{x0, my, z} : V3{mx, y0, z}, along{-std::sin(yaw), std::cos(yaw), 0};
		const int count = std::max(1, static_cast<int>(std::lround(length / this->unit)));
		const double w = length / count, k = w / this->unit;
		if (!(shut >> side & 1)) for (int floor = 0; floor < floors; floor++) for (int i = 0; i < count; i++) {
			const What what = pick(side, floor, i, count);
			const Frame f = this->At(at + along * ((i + .5) * w - length / 2) + V3{0, 0, floor * this->storey}, yaw);
			if (this->wood && what == Gate) { this->Add(piece::WOOD_GATE, f, this->wall, {1, w / BAY_WIDE, HUT_FLOOR / STOREY}); continue; }
			constexpr int HUT[] = {piece::HUT_BLANK, piece::HUT_WINDOW, piece::HUT_DOOR, piece::HUT_SHOP, piece::HUT_DOOR, piece::HUT_WINDOW}, MUD[] = {piece::ADOBE_BLANK, piece::ADOBE_WINDOW, piece::ADOBE_DOOR, piece::ADOBE_SHOP, piece::ADOBE_GATE, piece::ADOBE_SCREEN};
			if (this->wood && what == Blank && i > 0 && Wider(this->out.still, w)) continue;
			this->Add(this->wood ? HUT[what] : MUD[what], f, this->wall, {1, k, 1});
		}
		const V3 corner = at + along * (whole / 2);
		if (this->wood) {
			this->Add(piece::HUT_POST, this->At(corner), this->trim, {1.3, 1.3, top - z});
			if (ground) for (int i = 0; i <= count; i++) this->Add(piece::HUT_POST, this->At({corner.x - along.x * (whole / count * i), corner.y - along.y * (whole / count * i), -down}), Rgb(0xB79A78), {1.6, 1.6, down + z});
			continue;
		}
		if (ground) { this->Add(piece::ADOBE_FOOT, this->At(at, yaw), this->wall, {1, length / ADOBE_BAY, down / 2}); this->Add(piece::ADOBE_CORNER, this->At(corner + V3{0, 0, -down}, yaw), this->wall * .82, {1, 1, down / ADOBE_FLOOR}); }
		this->Add(piece::ADOBE_CORNER, this->At(corner, yaw), this->wall, {1, 1, static_cast<double>(floors)});
		this->Add(piece::ADOBE_POST, this->At(corner + V3{0, 0, top - z}, yaw), this->wall);
		if (!(shut >> side & 1)) this->Add(piece::ADOBE_TOP, this->At(at + V3{0, 0, top - z}, yaw), this->wall, {1, length / ADOBE_BAY, 1});
	}
	if (!this->wood) this->Add(piece::ADOBE_ROOF, this->At({(x0 + x1) / 2, (y0 + y1) / 2, top + .08}), this->wall, {(x1 - x0 - .3) / 4, (y1 - y0 - .3) / 4, 1});
}

void Hall::Roof(double x0, double x1, double y0, double y1, double z, double over, double steep)
{
	if (!this->wood) return;
	const double dx = x1 - x0 + 2 * over, dy = y1 - y0 + 2 * over, small = std::min(dx, dy), high = this->High(small) * steep / (this->tin ? 2.6 : 3.0);
	const bool turned = dx > dy;
	this->Add(this->tin ? piece::HUT_TIN : piece::HUT_THATCH, this->At({(x0 + x1) / 2, (y0 + y1) / 2, z - .02}, turned ? Pi / 2 : 0), this->roof, turned ? V3{dy / 8, dx / 8, high} : V3{dx / 8, dy / 8, high});
}

void Hall::Porch(double x, double y0, double y1, double top, int door, int count)
{
	const double bay = (y1 - y0) / count, down = this->art.base + .4;
	for (int i = 0; i < count; i++) this->Add(std::abs(i - door) <= (count > 6 ? 1 : 0) ? piece::HUT_DECK_OPEN : piece::HUT_DECK, this->At({x, y0 + (i + .5) * bay, this->lift}), this->trim, {1, bay / HUT_BAY, 1});
	for (int i = 0; i <= count; i++) this->Add(piece::HUT_POST, this->At({x + HUT_DEEP - .12, std::clamp(y0 + i * bay, y0 + .1, y1 - .1), -down}), this->trim, {1.3, 1.3, top + down});
	for (int i = count > 6 ? -1 : 0; i <= (count > 6 ? 1 : 0); i++) this->Add(piece::HUT_STEPS, this->At({x + HUT_DEEP, y0 + (door + i + .5) * bay, this->lift}), Rgb(0xB79A78), {1, bay / HUT_BAY, 1});
}

void Hall::Tower(double x, double y, double wide, double z, int floors, bool ground, bool clock)
{
	const double h = wide / 2, top = z + floors * this->storey;
	this->Box(x - h, x + h, y - h, y + h, z, floors, ground, [&](int side, int floor, int, int) { return floor == 0 && ground && side == 0 ? Door : floor == floors - 1 ? Window : side == 0 ? Window : Blank; });
	if (this->wood) this->Roof(x - h, x + h, y - h, y + h, top, .45, 2.1); else this->Dome(x, y, top, wide * .92);
	if (clock) for (int side = 0; side < 4; side++) { const Frame f = Frame{}.Turned(side * Pi / 2); this->Clock(V3{x, y, top - .52} + f.x * (h + .06), side * Pi / 2, .9); }
}

void Hall::Crown(double x0, double x1, double y0, double y1, double z, double part)
{
	const double mx = (x0 + x1) / 2, my = (y0 + y1) / 2, small = std::min(x1 - x0, y1 - y0);
	if (this->wood) {
		/* Its walls begin inside the lower roof, so that only the upper half of them is seen. */
		const double hx = (x1 - x0) / 2 * part, hy = (y1 - y0) / 2 * part, at = z + this->High(small + 1.2) * (1 - part) - .9;
		this->Box(mx - hx, mx + hx, my - hy, my + hy, at, 1, false, [](int, int, int, int) { return Window; });
		this->Roof(mx - hx, mx + hx, my - hy, my + hy, at + this->storey, .7);
		return;
	}
	const double h = std::min(small * part / 2, 4.5);
	this->Box(mx - h, mx + h, my - h, my + h, z, 1, false, [h](int, int, int, int) { return h > 3 ? Fine : Window; });
	this->Dome(mx, my, z + this->storey, h * 1.85);
}

TownLook Hall::Run()
{
	const TownArt &a = this->art;
	const Town kind = a.kind;
	constexpr uint32_t TIN[] = {0xB5533C, 0x7F9C8E, 0xA9ADAB, 0x5E8A96}, MUDS[] = {0xF6EBD4, 0xEAD2A6, 0xF7F2E6, 0xE8C9A6}, DOMES[] = {0x4F9AA8, 0xF4EBD6, 0x3F8F86, 0xE0B65C};
	this->dome = Pick(DOMES, this->r); this->roof = this->tin ? Pick(TIN, this->r) : WHITE * this->r.In(.86, 1.08);
	if (this->wood) switch (kind) {
		case Town::FireStation: this->wall = Rgb(0xC4654F); break;
		case Town::Hospital: case Town::Chapel: case Town::Church: this->wall = Rgb(0xF4EFE2); break;
		case Town::PostOffice: this->wall = Rgb(0xE9BC55); break;
		case Town::School: this->wall = Rgb(0x8DBBC9); break;
		case Town::TownHall: this->wall = Rgb(0xEBDDB8); break;
		case Town::Theatre: this->wall = Rgb(0xD98A78); break;
		case Town::Museum: this->wall = Rgb(0x7FB3A6); break;
		default: this->wall = Rgb(0xB58A5C); break;
	} else this->wall = Pick(MUDS, this->r);
	const double L = this->lift, S = this->storey, y0 = -a.width / 2 + .45, y1 = a.width / 2 - .45, back = -a.depth / 2 + .35, w = y1 - y0;
	const int floors = std::clamp(a.floors, 1, 3);
	const bool porch = this->wood && a.depth > 7 && kind != Town::FireStation && kind != Town::Warehouse;
	double front = a.depth / 2 - (porch ? HUT_DEEP + .75 : this->wood ? .4 : a.depth > 12 ? 2.0 : .5);
	const auto over = [&](double y) { return std::min(1.0, a.width / 2 + .35 - y); };
	const auto porchOf = [&](double y, double wide, double top) { const int n = std::max(1, static_cast<int>(std::lround(wide / HUT_BAY))); if (porch) this->Porch(front, y - wide / 2, y + wide / 2, top, n / 2, n); };
	const auto plants = [&](double x) { for (double k : {-1.0, 1.0}) { this->Stand(this->wood ? piece::PALM : this->r.Chance(.5) ? piece::PALM : piece::CITRUS, x, k * (w / 2 - .6), this->r.In(0, 6), this->wood ? .55 : .7); this->Stand(this->wood ? piece::FERN : piece::CLAY_JARS, x + .1, k * (w / 2 - 2.0), this->r.In(0, 6), 1.2); } };
	/* Windows everywhere, and one door in the middle of the front. */
	const Choose usual = [this](int side, int floor, int i, int count) { if (side == 0 && floor == 0) return i == count / 2 ? Door : Window; return side == 0 ? (i % 2 == 0 ? Fine : Window) : this->r.Chance(side == 2 ? .5 : .65) ? Window : Blank; };
	const double face = front + (porch ? HUT_DEEP : 0);

	switch (kind) {
		case Town::Chapel: case Town::Church: {
			/* A hall with a tower before it. */
			const bool large = kind == Town::Church;
			const double side = std::min(large ? 3.9 : 2.9, w * .5), hall = front - side * .75;
			const int high = large ? 2 : 1;
			this->Box(back, hall, y0, y1, L, high, true, [](int s, int, int i, int count) { return s == 2 ? (i == count / 2 ? Fine : Blank) : s == 0 ? Blank : Fine; });
			this->Roof(back, hall, y0, y1, L + high * S, over(y1), 1.45);
			if (!this->wood) this->Dome((back + hall) / 2, 0, high * S, std::min(w, hall - back) * .62);
			this->Tower(front - side / 2, 0, side, L, high + 2, true, large);
			const double top = L + (high + 2) * S + (this->wood ? this->High(side + .9) * 2.1 : side * .92 / 3.3 * 2.6);
			this->Add(piece::CROSS, this->At({front - side / 2, 0, top}), WHITE, WHITE, large ? 1.2 : 1);
			if (this->wood) this->Add(piece::HUT_STEPS, this->At({front, 0, L}), Rgb(0xB79A78));
			for (double k : {-1.0, 1.0}) this->Stand(piece::BENCH, front - side * .35, k * (side / 2 + 1.2));
			break;
		}
		case Town::TownHall: {
			this->Box(back, front, y0, y1, L, floors, true, usual);
			porchOf(0, w, L + S);
			if (porch) this->Roof(front + .2, face, y0, y1, L + S + .1, .35, .55);
			this->Roof(back, front, y0, y1, L + floors * S, over(y1));
			const double wide = std::min({4.6, w * .4, (front - back) * .6}), z = this->wood ? L + floors * S + .4 : floors * S;
			this->Tower(front - wide / 2 - .4, 0, wide, z, 3, false, true);
			if (!this->wood) for (double k : {-1.0, 1.0}) this->Dome((back + front) / 2, k * w * .33, floors * S, std::min(4.2, w * .22));
			for (double k : {-1.0, 1.0}) this->Flag(face + .5, k * w * .36);
			this->Lamp({face + .8, 0, L + 2.6}, 12);
			break;
		}
		case Town::Museum: case Town::Theatre: {
			const bool stage = kind == Town::Theatre;
			this->Box(back, front, y0, y1, L, floors, true, usual);
			porchOf(0, w, L + S);
			if (porch) this->Roof(front + .2, face, y0, y1, L + S + .1, .35, .55);
			this->Roof(back, front, y0, y1, L + floors * S, over(y1));
			this->Crown(back, front, y0, y1, L + floors * S, stage ? .62 : .5);
			if (stage && this->wood) { const double hx = (front - back) * .18, hy = w * .18, z = L + floors * S + this->High(std::min(front - back, w) + 1.2) + 1.6; this->Box((back + front) / 2 - hx, (back + front) / 2 + hx, -hy, hy, z, 1, false, [](int, int, int, int) { return Window; }); this->Roof((back + front) / 2 - hx, (back + front) / 2 + hx, -hy, hy, z + S, .6, 1.3); }
			if (!this->wood) for (double kx : {0.0, 1.0}) for (double k : {-1.0, 1.0}) this->Dome(kx > 0 ? front - 2.0 : back + 2.0, k * (w / 2 - 2.0), floors * S, 2.6);
			for (double k : {-1.0, 1.0}) { if (stage) this->Stand(piece::NOTICE, face + .5, k * w * .3); else this->Flag(face + .5, k * w * .4); this->Stand(piece::STREET_LAMP, face + .5, k * w * .18); }
			this->Lamp({face + .8, 0, L + 2.8}, 14);
			break;
		}
		case Town::School: {
			this->Box(back, front, y0, y1, L, floors, true, [](int side, int floor, int i, int count) { return side == 0 && floor == 0 && i == count / 2 ? Door : side == 0 || i % 2 == 0 ? Window : Blank; });
			porchOf(0, w, L + S);
			if (porch) this->Roof(front + .2, face, y0, y1, L + S + .1, .35, .55);
			this->Roof(back, front, y0, y1, L + floors * S, over(y1));
			const double z = L + floors * S + (this->wood ? this->High(std::min(front - back, w) + 1.6) - .6 : 0);
			this->Tower((back + front) / 2, 0, 2.3, z, 1, false, false);
			this->Flag(face + .5, w * .38);
			this->Stand(piece::BENCH, face + .4, -w * .33);
			break;
		}
		case Town::PostOffice: {
			this->Box(back, front, y0, y1, L, floors, true, usual);
			porchOf(0, w, L + S);
			if (porch) this->Roof(front + .2, face, y0, y1, L + S + .1, .35, .55);
			this->Roof(back, front, y0, y1, L + floors * S, over(y1));
			if (!this->wood) { this->Crown(back, front, y0, y1, floors * S, .34); }
			const double sign = floors > 1 ? L + S + .9 : L + 1.9;
			for (double k : {-1.0, 1.0}) this->Add(piece::HORN_SIGN, this->At({(floors > 1 ? front : face) + .08, k * w * .30, sign}));
			this->Stand(piece::POST_BOX, face + .5, w * .24);
			this->Stand(piece::BICYCLE, face + .5, -w * .30, Pi / 2);
			break;
		}
		case Town::Hospital: {
			/* A part in the middle that comes forward, and two wings with roofs of their own. */
			const double mid = std::min(std::max(this->unit * 3, w * .32), w * .5);
			const Choose wing = [](int side, int, int i, int) { return side == 0 || side == 2 ? (i % 2 == 0 ? Fine : Window) : i % 2 == 0 ? Window : Blank; };
			for (double k : {-1.0, 1.0}) {
				const double u0 = k < 0 ? y0 : mid / 2, u1 = k < 0 ? -mid / 2 : y1;
				this->Box(back + .8, front - 1.6, u0, u1, L, std::max(1, floors - 1), true, wing, k < 0 ? 2u : 8u);
				this->Roof(back + .8, front - 1.6, u0, u1, L + std::max(1, floors - 1) * S, .55);
				if (!this->wood) this->Add(piece::SHADE_SEAT, this->At({(back + front) / 2, (u0 + u1) / 2, std::max(1, floors - 1) * S + .13}), Rgb(0xF4EFE2));
				this->Stand(piece::BENCH, front - .7, k * w * .28);
				this->Stand(piece::PALM, front - .2, k * w * .42, 1, .55);
			}
			this->Box(back, front, -mid / 2, mid / 2, L, floors, true, usual);
			porchOf(0, mid, L + S);
			if (porch) this->Roof(front + .2, face, -mid / 2, mid / 2, L + S + .1, .35, .55);
			this->Roof(back, front, -mid / 2, mid / 2, L + floors * S, .9);
			if (!this->wood) this->Dome((back + front) / 2, 0, floors * S, std::min(5.0, mid * .5));
			const double z = floors > 1 ? L + (floors - 1) * S + S * .5 : L + S * .5;
			this->Add(piece::CARE_SIGN, this->At({(floors > 1 ? front : face) + (this->wood ? .12 : .06), 0, floors > 1 ? z : L + S + .75}));
			this->Lamp({face + 1, 0, L + 3}, 12);
			break;
		}
		case Town::FireStation: {
			const double side = std::min(3.4, w * .3), cut = y1 - side;
			this->Box(back, front, y0, cut, L * .05, floors, true, [](int s, int floor, int i, int) { return s == 0 && floor == 0 ? Gate : s == 0 || i % 2 == 0 ? Window : Blank; }, 0);
			this->Roof(back, front, y0, cut, L * .05 + floors * S, .5);
			this->Tower(front - side / 2, y1 - side / 2, side, L * .05, floors + 2, true, false);
			if (!this->wood) this->Dome((back + front) / 2, (y0 + cut) / 2, floors * S, 3.4);
			this->Clock({front + .08, y1 - side / 2, floors * S + .2}, 0, .9);
			this->Stand(piece::BENCH, front + .5, cut - .2, 0, .9);
			break;
		}
		case Town::MarketHall: {
			/* Open on all sides below wide roofs, with stalls. */
			const double x0 = back + .5, x1 = a.depth / 2 - 1.9;
			const V3 cloth[] = {Rgb(0xD9483B), Rgb(0x3E8E6A), Rgb(0x2F6FA8), Rgb(0xE0A030)};
			const int ny = std::max(2, static_cast<int>(std::lround(w / 4.2))), nx = std::max(2, static_cast<int>(std::lround((x1 - x0) / 4.2)));
			const double tall = this->wood ? 3.5 : S;
			if (this->wood) {
				for (int i = 0; i <= nx; i++) for (int k = 0; k <= ny; k++) this->Add(piece::HUT_POST, this->At({x0 + (x1 - x0) * i / nx, y0 + w * k / ny, -a.base - .4}), this->trim, {2.2, 2.2, tall + a.base + .4});
				this->Roof(x0, x1, y0, y1, tall, over(y1), .8);
				this->Crown(x0, x1, y0, y1, tall, .5);
			} else {
				this->Box(x0, x1, y0, y1, 0, 1, true, [](int, int, int i, int) { return i % 2 == 0 ? Gate : Front; });
				const int n = std::max(1, static_cast<int>(std::lround(w / 5)));
				for (int i = 0; i < n; i++) this->Dome((x0 + x1) / 2, y0 + (i + .5) * w / n, S, std::min({w / n * .8, (x1 - x0) * .7, 4.4}));
			}
			for (int k = 0; k < ny; k++) if (StallOpen(a.trade, k, ny)) this->Stand(piece::STALL, x1 + .9, y0 + (k + .5) * w / ny, this->r.Around(.05), .95, cloth[(k + this->r.Below(2)) % 4]);
			if (this->wood) for (int i = 0; i < nx; i++) for (int k = 0; k < ny; k++) if (this->r.Chance(.8)) this->Stand(this->r.Chance(.5) ? piece::FRUIT_BOXES : this->r.Chance(.5) ? piece::CRATES : piece::CLAY_JARS, x0 + (i + .5) * (x1 - x0) / nx, y0 + (k + .5) * w / ny, this->r.In(0, 6));
			this->Lamp({x1, 0, 3}, 14);
			break;
		}
		default: { // Warehouse
			this->Box(back, front, y0, y1, L * .05, floors, true, [&](int side, int floor, int i, int count) { return side == 0 && floor == 0 && i % 3 == 1 ? Gate : side == 0 && floor == 0 && count < 2 ? Gate : i % 3 == 0 && floor > 0 ? Window : Blank; });
			this->Roof(back, front, y0, y1, L * .05 + floors * S, over(y1));
			for (int i = 0; i < 3; i++) this->Stand(i == 0 ? piece::CRATES : i == 1 ? piece::BARREL : piece::SACKS, front + .6, y0 + w * (i + .5) / 3 + this->r.Around(.4), this->r.In(0, 6));
			break;
		}
	}
	if (a.front > 1.5 && kind != Town::MarketHall && kind != Town::FireStation && kind != Town::Warehouse) plants(a.depth / 2 + .7);
	this->Add(piece::WALL_LAMP, this->At({front + .1, std::min(1.35, w * .3), L + 2.1})); this->Lamp({front + .7, 1.35, L + 2.1}, 6);
	return std::move(this->out);
}

} // namespace

TownLook BuildSouthHall(const TownArt &art) { return Hall(art).Run(); }

std::vector<Placement> SampleSouth(bool dry)
{
	struct Lot { Town kind; double x, y, width, depth; int floors; };
	constexpr Lot ALL[] = {{Town::Church, 0, -42, 12, 20, 2}, {Town::TownHall, 0, -22, 20, 16, 2}, {Town::Theatre, 0, 5, 24, 22, 2}, {Town::Hospital, 0, 37, 32, 16, 2}, {Town::Chapel, 32, -46, 8, 12, 1}, {Town::School, 32, -30, 18, 12, 1}, {Town::PostOffice, 32, -11, 14, 12, 2}, {Town::FireStation, 32, 7, 16, 12, 2}, {Town::MarketHall, 32, 29, 22, 16, 1}, {Town::Warehouse, 32, 50, 14, 12, 2}};
	std::vector<Placement> out;
	int n = 0;
	for (const Lot &l : ALL) {
		TownArt a; a.kind = l.kind; a.seed = 7 + n++; a.frame.o = {l.x - l.depth / 2, l.y, 0}; a.front = 3; a.width = l.width; a.depth = l.depth; a.floors = l.floors; a.clime = Clime::Hot; a.dry = dry; a.halls = true; a.year = n % 2 ? 1950 : 1890;
		const TownLook look = BuildTown(a);
		out.insert(out.end(), look.still.begin(), look.still.end());
		for (const Mover &m : look.moving) { Placement p = m.part; p.frame = MovedAt(m, 3.1); out.push_back(p); }
	}
	return out;
}

} // namespace rv::art
