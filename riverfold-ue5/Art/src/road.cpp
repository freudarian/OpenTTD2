// Riverfold: rules that put the pieces of road vehicles together.
#include "rvart/road.h"
#include <algorithm>
#include <array>

namespace rv::art {

namespace {

const V3 WHITE{1, 1, 1};

struct Wheel { double x, y, radius; int piece; double wide = 1; int part = 0; bool steers = false; };
struct Door { double x, wide, low, high, y; int part = 0; bool both = false; int side = -1; }; ///< `x` is its middle. On the right side, or on both.
struct Build {
	std::vector<double> holds;       ///< Nose, first axle, then the next ones.
	double joint = 0;                ///< 0: no joint.
	std::array<int, 2> body{-1, -1};
	std::vector<Wheel> wheels;
	std::vector<Door> doors;
	std::vector<RoadMark> marks;
	int middle = -1;                 ///< Piece at the joint.
	struct Bed { double front = 0, back = 0, high = 0, half = 1.2; int part = 0; } bed; ///< Deck for goods, behind the nose. Empty for buses and vans.
};

using Mark = RoadMark::Kind;

/** Lamps at both ends, and light inside. */
void Lamps(Build &p, double front, double fy, double fz, double back, double by, double bz, int last = 0)
{
	for (double k : {1.0, -1.0}) {
		p.marks.push_back({Mark::Front, {front, k * fy, fz}, {1, 0, -.06}, .1, 0});
		p.marks.push_back({Mark::Rear, {back, k * by, bz}, {-1, 0, 0}, .06, last});
	}
}
void Inside(Build &p, std::initializer_list<double> xs, double z, int part = 0) { for (double x : xs) p.marks.push_back({Mark::Inside, {x, 0, z}, {0, 0, -1}, 1.8, part}); }
/** `y` is where the wheels end on the outside. */
void Axle(Build &p, double x, double y, double radius, int piece, bool steers = false, double wide = 1, int part = 0) { for (double k : {1.0, -1.0}) p.wheels.push_back({x, k * (y + .03 - .24 * radius * wide), radius, piece, wide, part, steers}); }

const Build &PlanOf(Road road)
{
	static const std::vector<Build> all = [] {
		std::vector<Build> v(static_cast<size_t>(Road::End));
		{
			Build &p = v[static_cast<int>(Road::Cricket)];
			p.holds = {0, 1.15, 4.75};
			p.body = {piece::CRICKET, -1};
			Axle(p, -1.15, 1.0, .45, piece::WHEEL_SPOKES, true);
			Axle(p, -4.75, 1.06, .52, piece::WHEEL_SPOKES, false, 1.5);
			Lamps(p, -.28, .62, 1.0, -6.75, .85, .9);
			Inside(p, {-3.4, -5.0}, 1.95);
			p.marks.push_back({Mark::Smoke, {-6.6, .5, .45}, {-1, .2, 0}, .1, 0});
		}
		{
			Build &p = v[static_cast<int>(Road::Ladybird)];
			p.holds = {0, 1.40, 6.55};
			p.body = {piece::LADYBIRD, -1};
			Axle(p, -1.40, 1.10, .46, piece::WHEEL_DISC, true);
			Axle(p, -6.55, 1.215, .46, piece::WHEEL_DISC, false, 1.6);
			p.doors = {{-2.98, .80, .52, 2.36, 1.19, 0, false, -1}};
			Lamps(p, -.30, .66, 1.08, -8.78, .85, .95);
			Inside(p, {-3.4, -5.4, -7.4}, 2.3);
			p.marks.push_back({Mark::Smoke, {-8.7, .7, .4}, {-1, 0, 0}, .1, 0});
		}
		{
			Build &p = v[static_cast<int>(Road::Dragonfly)];
			p.holds = {0, 2.55, 8.10};
			p.body = {piece::DRAGONFLY, -1};
			Axle(p, -2.55, 1.265, .50, piece::WHEEL_TRUCK, true);
			Axle(p, -8.10, 1.265, .50, piece::WHEEL_TRUCK, false, 1.7);
			p.doors = {{-1.25, .95, .50, 2.50, 1.235, 0, false, -1}, {-5.35, 1.15, .50, 2.50, 1.235, 0, false, -1}};
			Lamps(p, 0, .86, .92, -11, .95, .95);
			Inside(p, {-2.0, -5.0, -8.5}, 2.6);
			p.marks.push_back({Mark::Smoke, {-10.95, .8, .38}, {-1, 0, 0}, .1, 0});
		}
		{
			Build &p = v[static_cast<int>(Road::Swallowtail)];
			p.holds = {0, 2.70, 8.60, 15.10};
			p.joint = 10.8;
			p.body = {piece::SWALLOWTAIL, piece::SWALLOWTAIL_BACK};
			p.middle = piece::BUS_JOINT;
			Axle(p, -2.70, 1.265, .50, piece::WHEEL_TRUCK, true);
			Axle(p, -8.60, 1.265, .50, piece::WHEEL_TRUCK, false, 1.7);
			Axle(p, -15.10, 1.265, .50, piece::WHEEL_TRUCK, false, 1.7, 1);
			p.doors = {{-1.30, 1.15, .45, 2.45, 1.245, 0, false, -1}, {-5.80, 1.25, .45, 2.45, 1.245, 0, false, -1}, {-13.0, 1.25, .45, 2.45, 1.245, 1, false, -1}};
			Lamps(p, 0, .90, .80, -17.8, 1.0, .95, 1);
			Inside(p, {-2.5, -5.5, -8.5}, 2.6);
			Inside(p, {-13.0, -16.0}, 2.6, 1);
			p.marks.push_back({Mark::Smoke, {-17.75, .8, .38}, {-1, 0, 0}, .1, 1});
		}
		{
			Build &p = v[static_cast<int>(Road::Firefly)];
			p.holds = {0, 2.65, 8.70};
			p.body = {piece::FIREFLY, -1};
			Axle(p, -2.65, 1.285, .48, piece::WHEEL_TRUCK, true);
			Axle(p, -8.70, 1.285, .48, piece::WHEEL_TRUCK, false, 1.7);
			p.doors = {{-1.25, 1.20, .33, 2.42, 1.245, 0, false, -1}, {-5.65, 1.30, .33, 2.42, 1.245, 0, false, -1}};
			Lamps(p, -.05, .95, .78, -12, 1.05, 1.2);
			Inside(p, {-2.5, -6.0, -9.5}, 2.6);
		}
		{
			Build &p = v[static_cast<int>(Road::Magpie)];
			p.holds = {0, 1.05, 4.25};
			p.body = {piece::MAGPIE, -1};
			Axle(p, -1.05, 1.0, .45, piece::WHEEL_SPOKES, true);
			Axle(p, -4.25, 1.02, .45, piece::WHEEL_SPOKES);
			Lamps(p, -.30, .60, 1.0, -5.78, .88, 1.02);
			p.marks.push_back({Mark::Smoke, {-5.6, .5, .4}, {-1, 0, 0}, .1, 0});
		}
		{
			Build &p = v[static_cast<int>(Road::Wagtail)];
			p.holds = {0, 1.20, 4.85};
			p.body = {piece::WAGTAIL, -1};
			Axle(p, -1.20, 1.04, .42, piece::WHEEL_DISC, true);
			Axle(p, -4.85, 1.09, .42, piece::WHEEL_DISC);
			Lamps(p, -.35, .60, 1.0, -6.40, .80, .84);
			Inside(p, {-2.5}, 1.9);
			p.marks.push_back({Mark::Smoke, {-6.35, .5, .35}, {-1, 0, 0}, .1, 0});
		}
		{
			Build &p = v[static_cast<int>(Road::Swift)];
			p.holds = {0, 1.30, 5.75};
			p.body = {piece::SWIFT, -1};
			Axle(p, -1.30, 1.145, .42, piece::WHEEL_TRUCK, true);
			Axle(p, -5.75, 1.145, .42, piece::WHEEL_TRUCK, false, 1.4);
			Lamps(p, -.03, .80, .81, -7.82, 1.0, .95);
			Inside(p, {-2.0}, 2.1);
			p.marks.push_back({Mark::Smoke, {-7.75, .7, .32}, {-1, 0, 0}, .1, 0});
		}
		{
			Build &p = v[static_cast<int>(Road::Donkey)];
			p.holds = {0, 1.10, 4.70};
			p.body = {piece::DONKEY, -1};
			p.bed = {2.45, 6.05, .94, 1.02, 0};
			Axle(p, -1.10, 1.0, .45, piece::WHEEL_SPOKES, true);
			Axle(p, -4.70, 1.0, .45, piece::WHEEL_SPOKES, false, 1.4);
			Lamps(p, -.35, .64, 1.02, -6.12, .40, .72);
			p.marks.push_back({Mark::Smoke, {-6.0, .3, .5}, {-1, 0, 0}, .1, 0});
		}
		{
			Build &p = v[static_cast<int>(Road::Ox)];
			p.holds = {0, 1.45, 5.95};
			p.body = {piece::OX, -1};
			p.bed = {3.0, 7.7, 1.0, 1.12, 0};
			Axle(p, -1.45, 1.10, .48, piece::WHEEL_DISC, true);
			Axle(p, -5.95, 1.10, .48, piece::WHEEL_DISC, false, 1.6);
			Lamps(p, -.36, .68, 1.14, -7.8, .44, .76);
			Inside(p, {-2.4}, 2.1);
			p.marks.push_back({Mark::Smoke, {-7.6, .3, .5}, {-1, 0, 0}, .1, 0});
		}
		{
			Build &p = v[static_cast<int>(Road::Bison)];
			p.holds = {0, 1.50, 7.02};
			p.body = {piece::BISON, -1};
			p.bed = {3.42, 9.5, 1.10, 1.2, 0};
			Axle(p, -1.50, 1.115, .50, piece::WHEEL_TRUCK, true);
			for (double x : {-6.45, -7.60}) Axle(p, x, 1.18, .50, piece::WHEEL_TRUCK, false, 1.8);
			Lamps(p, -.12, .76, 1.0, -9.62, .46, .84);
			Inside(p, {-2.4}, 2.4);
			p.marks.push_back({Mark::Smoke, {-3.36, .92, 3.08}, {-.5, 0, 1}, .12, 0});
		}
		{
			Build &p = v[static_cast<int>(Road::Mammoth)];
			p.holds = {0, 1.45, 4.88, 13.60};
			p.joint = 4.8;
			p.body = {piece::MAMMOTH, piece::TRAILER};
			p.bed = {3.78, 16.12, 1.25, 1.23, 1};
			Axle(p, -1.45, 1.25, .50, piece::WHEEL_TRUCK, true);
			for (double x : {-4.25, -5.50}) Axle(p, x, 1.20, .50, piece::WHEEL_TRUCK, false, 1.8);
			for (double x : {-12.45, -13.60, -14.75}) Axle(p, x, 1.20, .50, piece::WHEEL_TRUCK, false, 1.4, 1);
			Lamps(p, .02, .88, .86, -16.2, .7, .82, 1);
			Inside(p, {-1.3}, 2.6);
			for (double y : {-.7, .7}) p.marks.push_back({Mark::Smoke, {-2.58, y, 3.27}, {-.3, 0, 1}, .14, 0});
		}
		return v;
	}();
	return all[static_cast<int>(road)];
}

/** Frame with its x from b to a, that stands upright. */
Frame Between(V3 a, V3 b)
{
	Frame f;
	f.o = a;
	f.x = Norm(a - b);
	f.y = Norm(Cross(V3{0, 0, 1}, f.x));
	f.z = Cross(f.x, f.y);
	return f;
}

RoadFrames Frames(const Build &p, std::span<const V3> holds)
{
	RoadFrames out;
	Frame a = Between(holds[1], holds[2]);
	a.o = holds[1] + a.x * p.holds[1];
	out.part[0] = out.part[1] = a;
	if (p.joint > 0 && p.holds.size() > 3) {
		const V3 joint = a.At({-p.joint, 0, 0});
		Frame b = Between(joint, holds[3]);
		b.o = joint + b.x * p.joint;
		out.part[1] = b;
	}
	return out;
}

/** How far the wheels in front are turned. */
double Steer(const Frame &body, V3 nose, V3 axle)
{
	const V3 d = nose - axle;
	return std::clamp(std::atan2(Dot(d, body.y), Dot(d, body.x)) * 1.6, -.6, .6);
}

using Adder = std::function<void(int piece, const Frame &at, V3 tint, V3 stretch, double scale)>;

/** Body for the goods, and the goods themselves. The number of pieces depends only on the kind of goods. */
void Cargo(const RoadArt &art, const Build::Bed &bed, const Frame &body, const Adder &add)
{
	const double length = bed.back - bed.front, wide = bed.half / 1.2, fill = std::clamp(art.fill, 0.0, 1.0);
	const int n = std::max(1, static_cast<int>(std::lround(length / 1.2)));
	const double part = length / n;
	const Frame deck = body.Moved({-bed.front, 0, bed.high});
	struct Kind { int side = -1, front = -1, back = -1; };
	const Kind kind = [&]() -> Kind {
		switch (art.goods) {
			case Goods::Heap: return {piece::BED_TIP, piece::BED_TIP_END, piece::BED_TIP_END};
			case Goods::Logs: return {piece::BED_STAKE, piece::BED_STAKE_END, -1};
			case Goods::Rolls: return {piece::BED_STAKE, piece::BED_STAKE_END, piece::BED_STAKE_END};
			case Goods::Animals: return {piece::BED_PEN, piece::BED_PEN_END, piece::BED_PEN_END};
			case Goods::Tank: return {piece::BED_TANK, piece::BED_TANK_END, piece::BED_TANK_END};
			case Goods::Containers: return {piece::BED_BOX, piece::BED_BOX_END, piece::BED_BOX_END};
			case Goods::Safe: return {piece::BED_SAFE, piece::BED_SAFE_END, piece::BED_SAFE_END};
			default: return {piece::BED_LOW, piece::BED_HEAD, piece::BED_LOW_END};
		}
	}();
	/* The lids of a tank stay inside the length of the vehicle. */
	const double lid = art.goods == Goods::Tank ? .30 : 0;
	const double inner = (length - 2 * lid) / n;
	for (int i = 0; i < n; i++) {
		add(piece::BED_FLOOR, deck.Moved({-(i + .5) * part, 0, 0}), art.company, {part / 1.2, wide, 1}, 1);
		add(kind.side, deck.Moved({-lid - (i + .5) * inner, 0, 0}), art.company, {inner / 1.2, wide, 1}, 1);
	}
	add(kind.front, deck.Moved({-lid, 0, 0}), art.company, {1, wide, 1}, 1);
	if (kind.back >= 0) add(kind.back, deck.Moved({-length + lid, 0, 0}).Turned(Pi), art.company, {1, wide, 1}, 1);
	/* Goods in rows and layers: the first ones come at the front, below. */
	auto rows = [&](int piece, double long_one, int layers, double high, double low) {
		const int m = std::max(1, static_cast<int>(length / long_one + .15)), shown = static_cast<int>(std::ceil(fill * m * layers - 1e-6));
		const double step = (length - .10) / m;
		for (int layer = 0; layer < layers; layer++) for (int i = 0; i < m; i++) add(layer * m + i < shown ? piece : -1, deck.Moved({-.05 - (i + .5) * step, 0, low + layer * high}), art.colour, {std::min(1.0, step / long_one), wide * .97, 1}, 1);
	};
	switch (art.goods) {
		case Goods::Heap:
			for (int i = 0; i < n; i++) add(fill > .01 ? piece::HEAP_LOAD : -1, deck.Moved({-.03 - (i + .5) * (length - .06) / n, 0, -.10 + .30 * fill}), art.colour, {(length - .06) / n / 1.2, wide * .985, .35 + .65 * fill}, 1);
			break;
		case Goods::Logs: rows(piece::LOG_LOAD, 4, 3, .335, .07); break;
		case Goods::Stack: rows(piece::STACK_LOAD, 2.4, 3, .41, 0); break;
		case Goods::Rolls: rows(piece::ROLL_LOAD, 1.2, 1, 1, .02); break;
		case Goods::Sacks: rows(piece::SACK_LOAD, 1.2, 3, .27, 0); break;
		case Goods::Crates: rows(piece::CRATE_LOAD, 1.2, 2, .43, 0); break;
		case Goods::Animals: {
			const int m = std::max(1, static_cast<int>(length / 1.15)), shown = static_cast<int>(std::ceil(fill * m - 1e-6));
			for (int i = 0; i < m; i++) {
				/* They stand across the deck and look out over the boards, to both sides. */
				const double k = i % 2 == 0 ? 1 : -1;
				const Frame cow = deck.Moved({-.05 - (i + .5) * (length - .1) / m, -k * .10 * wide, 0}).Turned(k * Pi / 2);
				const V3 coat = i % 3 == 0 ? V3{1, 1, 1} : i % 3 == 1 ? Rgb(0xD9A878) : Rgb(0x8C8480);
				add(i < shown ? piece::COW : -1, cow, coat, {1, 1, 1}, .80);
				add(i < shown ? piece::COW_HEAD : -1, cow.Moved({.84 * .8, 0, 1.06 * .8}).Tipped(-.35), coat, {1, 1, 1}, .80);
			}
			break;
		}
		default: break;
	}
}

} // namespace

std::span<const double> HoldsOf(Road road) { return PlanOf(road).holds; }

RoadFrames FramesOf(const RoadArt &art, std::span<const V3> holds) { return Frames(PlanOf(art.road), holds); }

void PoseRoad(const RoadArt &art, std::span<const V3> holds, double travelled, std::vector<Placement> &out)
{
	const Build &p = PlanOf(art.road);
	const RoadFrames f = Frames(p, holds);
	const auto add = [&](int piece, const Frame &at, V3 tint = WHITE, V3 stretch = {1, 1, 1}, double scale = 1) { out.push_back({piece, at, scale, tint, stretch}); };
	for (int i = 0; i < 2; i++) if (p.body[i] >= 0) add(p.body[i], f.part[i], art.company);
	if (p.middle >= 0) {
		Frame m = f.part[0];
		m.o = f.part[0].At({-p.joint, 0, 0});
		const Frame half = Between(f.part[0].x + f.part[1].x, {0, 0, 0});
		m.x = half.x; m.y = half.y; m.z = half.z;
		add(p.middle, m, art.company);
	}
	const double steer = Steer(f.part[0], holds[0], holds[1]);
	for (const Wheel &w : p.wheels) {
		Frame at = f.part[w.part].Moved({w.x, w.y, w.radius});
		if (w.steers) at = at.Turned(steer);
		add(w.piece, at.Tipped(std::fmod(travelled / w.radius, 2 * Pi)), art.company, {1, w.wide, 1}, w.radius * 2);
	}
	if (p.bed.back > 0) Cargo(art, p.bed, f.part[p.bed.part], add);
	/* Doors slide beside the body, one leaf to each side. */
	const double open = std::clamp(art.doors, 0.0, 1.0), step = std::min(1.0, open * 5);
	for (const Door &d : p.doors) for (int side = d.both ? 0 : 1; side < 2; side++) for (int leaf = 0; leaf < 2; leaf++) {
		const double k = side == 0 ? 1 : -1, l = leaf == 0 ? 1 : -1;
		add(piece::BUS_DOOR, f.part[d.part].Moved({d.x + l * d.wide * (.25 + .46 * open), k * (d.y + .03 + .035 * step), d.low}), art.company, {d.wide / 2, 1, (d.high - d.low) / 2});
	}
}

std::vector<RoadMark> MarksOf(const RoadArt &art) { return PlanOf(art.road).marks; }

std::vector<Placement> SampleRoad(int which, Shape &body)
{
	std::vector<Placement> out;
	const Paint asphalt = Made(Surface::Stone, 0x57565A, .95), line = Made(Surface::Plain, 0xEFE9DA, .8);
	/* x to the viewer. The road bends a little. */
	constexpr double R = 45;
	auto road = [=](double lane, double s) { const double a = s / R, r = R + lane; return V3{r * std::cos(a) - R, r * std::sin(a), .12}; };
	for (int i = -40; i < 40; i++) {
		{ body.Quad(road(-13, i), road(6, i), road(6, i + 1), road(-13, i + 1), asphalt); body.Quad(road(6, i), road(6.1, i) - V3{0, 0, .2}, road(6.1, i + 1) - V3{0, 0, .2}, road(6, i + 1), asphalt); }
		if (i % 4 < 2 && i % 4 > -2) for (double l : {-3.4, 0.4, -7.2}) body.Quad(road(l - .06, i) + V3{0, 0, .01}, road(l + .06, i) + V3{0, 0, .01}, road(l + .06, i + 1) + V3{0, 0, .01}, road(l - .06, i + 1) + V3{0, 0, .01}, line);
	}
	auto put = [&](RoadArt art, double lane, double front, double travelled) {
		std::vector<V3> holds;
		for (double h : HoldsOf(art.road)) holds.push_back(road(lane, front - h));
		PoseRoad(art, holds, travelled, out);
	};
	const V3 red = Rgb(0xD0402E), green = Rgb(0x2F7A5E), blue = Rgb(0x2F6FA8), yellow = Rgb(0xF0B030);
	auto art = [](Road r, V3 c, double doors = 0) { RoadArt a; a.road = r; a.company = c; a.doors = doors; return a; };
	auto load = [](Road r, V3 c, Goods g, uint32_t colour, double fill) { RoadArt a; a.road = r; a.company = c; a.goods = g; a.colour = Rgb(colour); a.fill = fill; return a; };
	if (which == 1) {
		put(art(Road::Magpie, blue), 2.6, 4, 1); put(art(Road::Wagtail, red), -1.5, 7, 1); put(art(Road::Swift, blue), -5.3, 11, 1);
		put(load(Road::Donkey, green, Goods::Sacks, 0x8FB26A, .8), 2.6, -4, .4); put(load(Road::Ox, red, Goods::Animals, 0, 1), -1.5, -2, .4); put(load(Road::Bison, blue, Goods::Heap, 0x2A2B2E, 1), -5.3, 1, .4);
	} else if (which == 2) {
		put(load(Road::Mammoth, yellow, Goods::Logs, 0, 1), 2.6, 9, .3); put(load(Road::Mammoth, red, Goods::Containers, 0, 1), -1.5, 14, .3); put(load(Road::Mammoth, blue, Goods::Tank, 0, 1), -5.3, 19, .3);
	} else if (which == 3) {
		put(load(Road::Ox, green, Goods::Crates, 0xE2503A, .9), 2.6, 9, .3); put(load(Road::Bison, red, Goods::Stack, 0xC98F55, .9), -1.5, 13, .3); put(load(Road::Bison, yellow, Goods::Safe, 0, 1), -5.3, 16, .3); put(load(Road::Donkey, blue, Goods::Rolls, 0xF3EAD8, 1), 2.6, 0, .3); put(load(Road::Ox, yellow, Goods::Heap, 0xE3B04B, .6), -1.5, 2, .3);
	} else {
		put(art(Road::Cricket, green), -5.3, -8, 1.3);
		put(art(Road::Ladybird, red, 1), -1.5, -2, .7);
		put(art(Road::Dragonfly, blue, 1), -1.5, 11, .7);
		put(art(Road::Swallowtail, yellow, .6), -5.3, 12, .2);
		put(art(Road::Firefly, green, 1), 2.6, 12, .2);
	}
	std::erase_if(out, [](const Placement &p) { return p.piece < 0; });
	return out;
}

} // namespace rv::art
