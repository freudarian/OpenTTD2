// Riverfold: the rules for houses of the dry south: blocks with flat roofs, terraces and shade. Runs in the game.
#include "rvart/adobe.h"
#include "rvart/safe.h"
#include <algorithm>

namespace rv::art {

bool HasAdobe(Town kind)
{
	switch (kind) {
		case Town::GableHouse: case Town::Cottage: case Town::WorkersRow: case Town::Villa: case Town::GardenHouse: case Town::WingHouse: case Town::Merchant: case Town::Shop: case Town::Workshop: case Town::Inn: case Town::Farmhouse: case Town::TownFlats: return true;
		default: return false;
	}
}

namespace {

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
	for (int floor = 0; floor < floors; floor++) {
		const double z = lift + floor * HUT_FLOOR;
		for (int side = 0; side < 4; side++) {
			const bool shut = (side == 1 && a.right) || (side == 3 && a.left);
			const double yaw = side * Pi / 2, whole = side % 2 == 0 ? wide : x1 - x0;
			const V3 at = side == 0 ? V3{x1, (y0 + y1) / 2, z} : side == 1 ? V3{(x0 + x1) / 2, y1, z} : side == 2 ? V3{x0, (y0 + y1) / 2, z} : V3{(x0 + x1) / 2, y0, z}, along{-std::sin(yaw), std::cos(yaw), 0};
			const int count = side % 2 == 0 ? bays : std::max(1, static_cast<int>(std::lround(whole / HUT_BAY)));
			const double w = whole / count;
			for (int i = 0; i < count; i++) {
				int what = !shut && r.Chance(side == 0 ? .85 : side == 2 ? .55 : .5) ? piece::HUT_WINDOW : piece::HUT_BLANK;
				if (side == 0 && floor == 0) what = i == door ? piece::HUT_DOOR : shop ? piece::HUT_SHOP : what;
				else if (side == 0 && i == door && deck > 0) what = piece::HUT_DOOR;
				add(what, at + along * ((i + .5) * w - whole / 2), yaw, wall, {1, w / HUT_BAY, 1});
			}
		}
		if (deck > 0) for (int i = 0; i < bays; i++) add(floor == 0 && (i == door || shop) ? piece::HUT_DECK_OPEN : piece::HUT_DECK, {x1, y0 + (i + .5) * bay, z}, 0, frame, {1, k, 1});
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

} // namespace rv::art
