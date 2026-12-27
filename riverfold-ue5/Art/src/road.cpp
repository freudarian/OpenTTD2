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

} // namespace

std::span<const double> HoldsOf(Road road) { return PlanOf(road).holds; }

RoadFrames FramesOf(const RoadArt &art, std::span<const V3> holds) { return Frames(PlanOf(art.road), holds); }

void PoseRoad(const RoadArt &art, std::span<const V3> holds, double travelled, std::vector<Placement> &out)
{
	const Build &p = PlanOf(art.road);
	const RoadFrames f = Frames(p, holds);
	auto add = [&](int piece, const Frame &at, V3 tint = WHITE, V3 stretch = {1, 1, 1}, double scale = 1) { out.push_back({piece, at, scale, tint, stretch}); };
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
	(void)which;
	auto art = [](Road r, V3 c, double doors = 0) { RoadArt a; a.road = r; a.company = c; a.doors = doors; return a; };
	put(art(Road::Cricket, green), -5.3, -8, 1.3);
	put(art(Road::Ladybird, red, 1), -1.5, -2, .7);
	put(art(Road::Dragonfly, blue, 1), -1.5, 11, .7);
	put(art(Road::Swallowtail, yellow, .6), -5.3, 12, .2);
	put(art(Road::Firefly, green, 1), 2.6, 12, .2);
	std::erase_if(out, [](const Placement &p) { return p.piece < 0; });
	return out;
}

} // namespace rv::art
