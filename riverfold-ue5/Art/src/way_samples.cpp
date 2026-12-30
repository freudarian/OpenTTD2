// Riverfold: pictures of beams and guideways.
#include "kit.h"
#include "rvart/station.h"
#include "rvart/train.h"
#include "rvart/way.h"
#include "rvart/safe.h"
#include <algorithm>

namespace rv::art {

namespace {

using Line = SafeFunction<Frame(double)>;

Line Straight(V3 o, double angle) { return [=](double s) { Frame f; f.x = {std::cos(angle), std::sin(angle), 0}; f.y = {-f.x.y, f.x.x, 0}; f.o = o + f.x * s; return f; }; }
/** Bend with 1 / radius, more than 0 to the left. */
Line Bend(V3 o, double angle, double bend) { return [=](double s) { const double a = angle + bend * s; Frame f; f.x = {std::cos(a), std::sin(a), 0}; f.y = {-f.x.y, f.x.x, 0}; f.o = o + V3{(std::sin(a) - std::sin(angle)) / bend, (std::cos(angle) - std::cos(a)) / bend, 0}; return f; }; }

/** The bank of stones that the game makes. */
void Bank(Shape &body, const Line &track, double from, double to)
{
	const Paint ballast = Made(Surface::Stone, 0x9C9182, .95);
	Random r(5);
	for (double s = from; s < to - .01; s += 1) {
		const Frame a = track(s), b = track(std::min(to, s + 1.003));
		const double y[] = {-3.4, -2.05, -1.55, 1.55, 2.05, 3.4}, z[] = {-.8, -.24, -.12, -.12, -.24, -.8};
		for (int i = 0; i < 5; i++) body.Quad(a.At({0, y[i], z[i]}), b.At({0, y[i], z[i]}), b.At({0, y[i + 1], z[i + 1]}), a.At({0, y[i + 1], z[i + 1]}), ballast);
		for (int i = 0; i < 40; i++) { const double p = r.Unit(), q = r.Around(1.9), t = r.In(.03, .06); body.Box(a.At({p, q, -.14}) - V3{t, t, t}, a.At({p, q, -.12}) + V3{t, t, t * .8}, ballast.Times(r.In(.8, 1.15)), .02); }
	}
}
void Take(std::vector<Placement> &out, const std::vector<Placement> &more) { out.insert(out.end(), more.begin(), more.end()); }
void Lay(Way way, const Line &line, double from, double to, Shape &body, std::vector<Placement> &out, const SafeFunction<double(double)> &lean = {}, bool bridge = false)
{
	WayArt w; w.way = way; w.along = line; w.from = from; w.to = to; w.lean = lean;
	if (bridge) w.bed = [](double) { return WayBed::Bridge; };
	PaveWay(w, body);
	Take(out, DressWay(w));
	if (bridge) for (double s = from; s < to - .01; s += 1) { const Frame a = line(s), b = line(std::min(to, s + 1)); body.Quad(a.At({0, -2.1, -.12}), b.At({0, -2.1, -.12}), b.At({0, 2.1, -.12}), a.At({0, 2.1, -.12}), Made(Surface::Stone, 0x9C9182, .95)); }
}
void Drive(Way way, const std::vector<CarArt> &train, const Line &line, double head, std::vector<Placement> &out, const SafeFunction<double(double)> &lean = {})
{
	auto on = [&](double s) { return OnWay(way, line(s), lean ? lean(s) : 0); };
	for (const CarArt &c : train) { const CarSize z = SizeOf(c.car); const double m = head - z.length / 2; PoseCar(c, on(m + z.pivot), on(m - z.pivot), 1.3, out); head -= z.length; }
}
void Plant(std::vector<Placement> &out, const SafeFunction<bool(double, double)> &free, int count)
{
	Random r(9);
	constexpr int WHAT[] = {piece::OAK, piece::BIRCH, piece::HAZEL, piece::HAZEL, piece::ROCKS, piece::BEECH};
	for (int i = 0; i < count; i++) { const double x = r.Around(56), y = r.In(-26, 86), size = r.In(.7, 1.1); const int pick = r.Below(6); if (!free(x, y)) continue; Frame f; f.o = {x, y, 0}; out.push_back({WHAT[pick], f.Turned(x * 3 + y), size, {1, 1, 1}, {1, 1, 1}}); }
}

} // namespace

std::vector<Placement> SampleWay(int which, Shape &body)
{
	std::vector<Placement> out;
	const Way way = which % 2 == 0 ? Way::Beam : Way::Glide;
	const V3 red = Rgb(0xA8342E), teal = Rgb(0x2C8C8C);
	if (which < 2) {
		/* High on a bridge, in a bend. */
		const Line high = Bend({-26, -30, 5.5}, Pi / 2 + .22, -1.0 / 260);
		const SafeFunction<double(double)> lean = [=](double) { return LeanOf(way, -1.0 / 260); };
		BridgeArt b; b.along = high; b.from = 0; b.to = 118; b.style = BridgeArt::Style::Concrete; b.ground = [](double, double) { return 0.0; };
		Take(out, BuildBridge(b).still);
		Lay(way, high, 0, 118, body, out, lean, true);
		/* A switch, whose straight leg crosses another track, and whose other leg ends. */
		SwitchArt sw; sw.way = way; sw.legs = {Straight({0, -8, .55}, Pi / 2), Bend({0, -8, .55}, Pi / 2, -1.0 / 170)};
		const double reach = SwitchReach(sw);
		Bank(body, sw.legs[0], -24, 130); Bank(body, [&](double s) { return sw.legs[1](s).Moved({0, 0, -.013}); }, 0, 50);
		Lay(way, sw.legs[0], -24, 0, body, out);
		PaveSwitch(sw, reach, body);
		PoseSwitch(sw, reach, 0, 1, 1, out);
		CrossArt cr; cr.way = way; cr.first = Straight({0, 62, .55}, Pi / 2); cr.second = Straight({0, 62, .55}, 2.45);
		const double gap = CrossReach(cr);
		Bank(body, [&](double s) { return cr.second(s).Moved({0, 0, -.017}); }, -60, 60);
		Lay(way, sw.legs[0], reach, 70 - gap, body, out); Lay(way, sw.legs[0], 70 + gap, 130, body, out);
		Lay(way, cr.second, -60, -gap, body, out); Lay(way, cr.second, gap, 60, body, out);
		PaveCross(cr, body); PoseCross(cr, 0, out);
		Lay(way, sw.legs[1], reach, 48, body, out);
		AddWayEnd(way, sw.legs[1](48), out);
		if (way == Way::Beam) {
			Drive(way, {{Car::Peregrine, red}, {Car::BeamCoach, red}, {Car::BeamCoach, red}}, high, 70, out, lean);
			Drive(way, {{Car::Damselfly, teal}, {Car::Damselfly, teal, {}, 0, true}}, sw.legs[0], 124, out);
		} else {
			Drive(way, {{Car::Meteor, red}, {Car::GlideCoach, red}, {Car::GlideCoach, red}}, high, 70, out, lean);
			Drive(way, {{Car::Whisper, teal}, {Car::Whisper, teal, {}, 0, true}}, sw.legs[0], 124, out);
		}
		Plant(out, [&](double x, double y) { return std::abs(x) > 8 && std::abs(x + 24) > 11 && !(x > 0 && x < 26 && y > 0) && std::abs(x * std::sin(2.45) - (y - 62) * std::cos(2.45)) > 8; }, 70);
	} else {
		/* A depot with two tracks, a road, and a platform. */
		auto line = [](double x) { return Straight({x, 0, .55}, Pi / 2); };
		DepotArt depot; depot.tracks = 2; depot.seed = 4; depot.way = way; depot.company = way == Way::Beam ? red : teal;
		Frame f; f.o = {0, 40, .55}; f.x = {0, -1, 0}; f.y = {1, 0, 0};
		out = BuildDepot(depot, f).still;
		PoseDoors(depot, f, 0, 1, out); PoseDoors(depot, f, 1, .12, out);
		const Line road = [](double s) { Frame g; g.o = {DEPOT_TRACK / 2 + s * std::cos(.25), -6 + s * std::sin(.25), .68 - .5 * std::clamp((std::abs(s) - 9) / 12, 0.0, 1.0)}; g.x = {std::cos(.25), std::sin(.25), 0}; g.y = {-std::sin(.25), std::cos(.25), 0}; return g; };
		const Paint asphalt = Made(Surface::Stone, 0x8D867C, .95);
		for (double s = -55; s < 58; s += 1) { const Frame a = road(s), b = road(s + 1); body.Quad(a.At({0, -4, 0}), b.At({0, -4, 0}), b.At({0, 4, 0}), a.At({0, 4, 0}), asphalt); }
		CrossingArt cross; cross.road = road; cross.angle = Pi / 2 - .25; cross.tracks = {-DEPOT_TRACK / 2 * std::cos(.25), DEPOT_TRACK / 2 * std::cos(.25)}; cross.way = way;
		Take(out, BuildCrossing(cross));
		PoseCrossing(cross, which >= 4 ? 0 : 1, .2, out);
		for (int i = 0; i < 2; i++) {
			const double x = i * DEPOT_TRACK, at = -6 + (i == 0 ? -1 : 1) * DEPOT_TRACK / 2 * std::tan(.25), gap = RoadReach(cross);
			Bank(body, line(x), -28, 40);
			if (gap > 0) { Lay(way, line(x), -28, at - gap, body, out); Lay(way, line(x), at + gap, 62, body, out); }
			else Lay(way, line(x), -28, 62, body, out);
		}
		const std::vector<CarArt> train = way == Way::Beam ? std::vector<CarArt>{{Car::Heron, red}} : std::vector<CarArt>{{Car::Moonbeam, teal}};
		const Line out_of = [](double s) { Frame g; g.o = {0, 60 - s, .55}; g.x = {0, -1, 0}; g.y = {1, 0, 0}; return g; };
		Drive(way, train, out_of, 30, out);
	}
	std::erase_if(out, [](const Placement &p) { return p.piece < 0; });
	return out;
}

} // namespace rv::art
