// Riverfold: rules for the place of the driver.
#include "cab_plan.h"
#include <algorithm>

namespace rv::art {

const CabPlan &PlanOf(Cab cab)
{
	static const std::vector<CabPlan> all = [] {
		std::vector<CabPlan> v(static_cast<size_t>(Cab::End));
		const auto at = [&](Cab c) -> CabPlan & { return v[static_cast<size_t>(c)]; };
		/* On glass that leans as `wall` in cab_models.cpp: u to the left, v up. */
		const auto wiper = [](CabPlan &p, const Frame &wall, double u, double v, double reach, double from, double to) { p.wipers.push_back({{wall.At({.05, u, v}), -wall.y, wall.z, -wall.x}, reach, from, to}); };
		const auto clock = [](CabPlan &p, const Frame &f, double r) { p.dials.push_back({f, r, Shows::Hour, 0}); };
		{
			CabPlan &p = at(Cab::Brass); p.deep = 1.7; p.origin = {-1.50, 0, 1.52}; p.half = .84; p.high = .93; p.eye = {-2.45, -.34, 2.13}; p.down = .22;
			p.dials = {{DeskAt({-1.66, .02, 1.42}, .2), .085, Shows::Speed, 0}}; clock(p, DeskAt({-1.66, .30, 1.41}, .2), .060);
			p.parts = {{piece::CAB_WHEEL_BRASS, DeskAt({-1.90, -.36, 1.45}, .55), Shows::Turn, -1.9, 1.9}};
		}
		{
			CabPlan &p = at(Cab::Round); p.deep = 2.8; p.origin = {-.20, 0, 1.425}; p.half = 1.10; p.high = .90; p.eye = {-1.72, .40, 2.08}; p.down = .17;
			const Frame d = DeskAt({-.585, .42, 1.51}, .12);
			p.dials = {{d, .092, Shows::Speed, 0}, {d.Moved({-.205, .03, 0}), .05, Shows::Rest, .7}, {d.Moved({.205, .03, 0}), .05, Shows::Load, 0}}; clock(p, DeskAt({-.43, 0, 2.43}, 0), .07);
			p.parts = {{piece::CAB_WHEEL_ROUND, DeskAt({-.92, .42, 1.42}, .55), Shows::Turn, -2.1, 2.1}};
			for (double u : {.95, -.15}) wiper(p, Lean({-.16, 0, 1.28}, .26), u, .13, .74, -1.5, .2);
		}
		{
			CabPlan &p = at(Cab::Modern); p.deep = 2.9; p.origin = {-.163, 0, 1.175}; p.half = 1.14; p.high = 1.13; p.eye = {-1.78, .40, 2.02}; p.down = .17;
			const Frame d = DeskAt({-.672, .41, 1.43}, .20);
			p.dials = {{d.Moved({-.125, 0, 0}), .075, Shows::Speed, 0}, {d.Moved({.125, 0, 0}), .075, Shows::Load, 0}}; clock(p, DeskAt({-.43, 0, 2.47}, 0), .06);
			p.parts = {{piece::CAB_WHEEL_MODERN, DeskAt({-.98, .41, 1.28}, .70), Shows::Turn, -2.1, 2.1}};
			for (double u : {1.0, -.05}) wiper(p, Lean({-.12, 0, 1.00}, .24), u, .15, .95, -1.5, .2);
		}
		{
			CabPlan &p = at(Cab::Tram); p.deep = 2.4; p.origin = {-.31, 0, 1.48}; p.half = 1.10; p.high = .885; p.eye = {-1.85, .12, 2.10}; p.down = .17;
			p.dials = {{DeskAt({-.62, -.03, 1.56}, .1), .075, Shows::Speed, 0}}; clock(p, DeskAt({-.50, 0, 2.47}, 0), .07);
			Frame crank; crank.o = {-.89, .40, 1.60}; crank.x = {0, -1, 0}; crank.y = {1, 0, 0};
			p.parts = {{piece::CAB_CRANK, crank, Shows::Power, 2.2, .3}};
			wiper(p, Lean({-.28, 0, 1.20}, .10), 0, 1.19, .60, Pi - 1.45, Pi + 1.45);
		}
		{
			CabPlan &p = at(Cab::Steam); p.deep = 2.0; p.origin = {-1.95, 0, 2.68}; p.half = 1.26; p.high = .90; p.eye = {-3.06, .84, 3.20}; p.down = .1;
			p.dials = {{DeskAt({-2.34, .20, 3.00}, .25), .105, Shows::Rest, .66}, {DeskAt({-2.20, -.14, 3.30}, .12), .085, Shows::Speed, 0}, {DeskAt({-2.20, .14, 3.34}, .12), .07, Shows::Load, 0}};
			p.parts = {{piece::CAB_REGULATOR, DeskAt({-2.42, 0, 2.66}, 0), Shows::Power, -1.0, -1.8}};
		}
		{
			CabPlan &p = at(Cab::Desk); p.deep = 2.9; p.origin = {9.13, 0, 2.33}; p.half = 1.20; p.high = .875; p.eye = {7.62, .30, 3.02}; p.down = .13;
			p.dials = {{DeskAt({8.715, .34, 2.56}, .22), .088, Shows::Speed, 0}, {DeskAt({8.715, .11, 2.56}, .22), .060, Shows::Load, 0}}; clock(p, DeskAt({8.715, -.48, 2.55}, .22), .060);
			const auto lever = [](V3 o) { Frame f; f.o = o; f.x = {0, 0, 1}; f.y = {-1, 0, 0}; f.z = {0, -1, 0}; return f; };
			p.parts = {{piece::CAB_LEVER, lever({8.56, .80, 2.35}), Shows::Power, -1.1, -2.0}, {piece::CAB_LEVER, lever({8.56, -.20, 2.35}), Shows::Rest, -1.8, -1.8}};
			for (double u : {1.05, -.12}) wiper(p, Lean({9.26, 0, 2.06}, .48), u, .27, .80, -1.5, .2);
		}
		{
			CabPlan &p = at(Cab::Wheelhouse); p.deep = 2.5; p.origin = {-.06, 0, 1.14}; p.half = 1.35; p.high = .80; p.eye = {-1.55, 0, 1.68}; p.down = .17;
			p.dials = {{DeskAt({-.52, -.47, 1.14}, .2), .085, Shows::Speed, 0}, {DeskAt({-.52, -.68, 1.13}, .2), .06, Shows::Load, 0}}; clock(p, DeskAt({-.14, 0, 2.06}, 0), .065);
			p.parts = {{piece::CAB_HELM, DeskAt({-.80, 0, 1.02}, 0), Shows::Turn, -1.6, 1.6, .85}};
			wiper(p, {}, 0, 1.97, .62, Pi - 1.45, Pi + 1.45);
		}
		{
			CabPlan &p = at(Cab::Bridge); p.deep = 4.6; p.origin = {-27.32, 0, 14.17}; p.half = 4.0; p.high = 1.13; p.eye = {-29.35, 1.72, 14.90}; p.down = .17;
			p.dials = {{DeskAt({-27.80, -.4, 14.18}, .2), .13, Shows::Speed, 0}, {DeskAt({-27.80, 0, 14.16}, .2), .10, Shows::Load, 0}}; clock(p, DeskAt({-27.42, 1.0, 15.50}, 0), .11);
			p.parts = {{piece::CAB_HELM, DeskAt({-28.42, 1.72, 14.02}, 0), Shows::Turn, -1.6, 1.6}};
			for (double u : {1.77, 0.0, -1.77}) wiper(p, Lean({-27.45, 0, 12.9}, -.10), u, 2.45, .90, Pi - 1.45, Pi + 1.45);
		}
		{
			CabPlan &p = at(Cab::Cockpit); p.deep = 2.5; p.origin = {10.065, 0, 3.603}; p.half = .84; p.high = .74; p.eye = {8.74, .44, 4.08}; p.down = .17;
			for (double k : {1.0, -1.0}) for (int i = 0; i < 6; i++) p.dials.push_back({DeskAt({9.60 - (i / 3) * .014, k * .46 - (i % 3 - 1) * .185, 3.675 - i / 3 * .17}, .06), .072, i == 0 ? Shows::Speed : i == 1 ? Shows::Bank : i == 5 ? Shows::Load : Shows::Rest, .2 + .13 * i});
			clock(p, DeskAt({9.60, .065, 3.66}, .06), .05);
			for (double k : {1.0, -1.0}) p.parts.push_back({piece::CAB_YOKE, DeskAt({9.20, k * .46, 3.45}, .1), Shows::Turn, -.8, .8});
			for (double k : {1.0, -1.0}) wiper(p, Lean({10.15, 0, 3.40}, .42), k * .08, .19, .68, k * 1.5, k * .15);
		}
		{
			CabPlan &p = at(Cab::Toy); p.deep = 2.1; p.origin = {-.12, 0, 1.20}; p.half = .95; p.high = .72; p.eye = {-1.30, .30, 1.66};
			p.dials = {{DeskAt({-.47, .30, 1.25}, .12), .105, Shows::Speed, 0}, {DeskAt({-.47, -.30, 1.24}, .12), .085, Shows::Load, 0}}; clock(p, DeskAt({-.20, 0, 2.02}, 0), .08);
			p.parts = {{piece::CAB_WHEEL_TOY, DeskAt({-.78, .30, 1.10}, .5), Shows::Turn, -2.1, 2.1}};
			for (double u : {.5, -.5}) wiper(p, Lean({-.10, 0, .5}, 0), u, .67, .62, -1.3, 1.3);
		}
		return v;
	}();
	return all[std::min(static_cast<size_t>(cab), all.size() - 1)];
}

namespace {

struct Hooded { int body; Seat seat; };
/** All vehicles with a cab, each with the number of its body. */
const std::vector<Hooded> &AllHooded()
{
	static const std::vector<Hooded> all = [] {
		std::vector<Hooded> v;
		std::vector<Placement> parts;
		const auto add = [&](Seat seat) {
			/* The body of one long engine does not stand at its middle. */
			seat.at.x -= parts[0].frame.o.x; seat.eye.x -= parts[0].frame.o.x;
			if (seat.cab != Cab::None && std::none_of(v.begin(), v.end(), [&](const Hooded &h) { return h.body == parts[0].piece; })) v.push_back({parts[0].piece, seat});
			parts.clear();
		};
		for (int i = 0; i < static_cast<int>(Road::End); i++) { RoadArt a; a.road = static_cast<Road>(i); std::vector<V3> h; for (double d : HoldsOf(a.road)) h.push_back({-d, 0, 0}); PoseRoad(a, h, 0, parts); add(SeatOf(a.road)); }
		for (int i = 0; i < static_cast<int>(Car::End); i++) { CarArt a; a.car = static_cast<Car>(i); const double p = SizeOf(a.car).pivot; PoseCar(a, Frame{}.Moved({p, 0, 0}), Frame{}.Moved({-p, 0, 0}), 0, parts); add(SeatOf(a.car)); }
		for (int i = 0; i < static_cast<int>(Boat::End); i++) { parts.push_back({BodyPiece(static_cast<Boat>(i)), {}, 1, {}, {1, 1, 1}}); add(SeatOf(static_cast<Boat>(i))); }
		for (int i = 0; i < static_cast<int>(Plane::End); i++) { parts.push_back({BodyPiece(static_cast<Plane>(i)), {}, 1, {}, {1, 1, 1}}); add(SeatOf(static_cast<Plane>(i))); }
		return v;
	}();
	return all;
}

/** @param x, z The middle of the lower edge of the glass. @param half, high Half its width and its height. */
Seat Fit(Cab cab, double x, double z, double half, double high, bool both = false)
{
	const CabPlan &p = PlanOf(cab);
	Seat s;
	s.cab = cab; s.at = {x, 0, z}; s.both = both; s.down = p.down;
	s.stretch = {high / p.high, half / p.half, high / p.high};
	const V3 e = p.eye - p.origin;
	s.eye = s.at + V3{e.x * s.stretch.x, -e.y * s.stretch.y, e.z * s.stretch.z};
	return s;
}
Seat Aside(Seat s, double y) { s.eye.y = -y; return s; } ///< Leaning out a little, to look past a wide boiler.
Seat Narrow(Seat s) { s.side = 1.885; return s; } ///< Its hull or boiler shows from 109 degrees on.
Seat Beside(Seat s, double y) { s.at.y += y; s.eye.y += y; return s; } ///< A cab beside the bonnet.
Frame Turned(Frame f) { f.x = -f.x; f.y = -f.y; return f; }
Seat Bare(V3 eye, bool both = false) { Seat s; s.eye = eye; s.both = both; return s; }

} // namespace

Seat SeatOf(Road road)
{
	switch (road) {
		case Road::Cricket: return Fit(Cab::Brass, -1.30, 1.45, .90, .80);
		case Road::Ladybird: return Fit(Cab::Round, -1.92, 1.50, 1.20, .77);
		case Road::Dragonfly: return Fit(Cab::Round, -.16, 1.42, 1.20, .92);
		case Road::Swallowtail: return Fit(Cab::Round, -.05, 1.45, 1.20, .90);
		case Road::Firefly: return Fit(Cab::Modern, -.12, 1.20, 1.20, 1.15);
		case Road::Magpie: return Fit(Cab::Brass, -1.45, 1.55, .90, .80);
		case Road::Wagtail: return Fit(Cab::Round, -1.78, 1.37, 1.08, .62);
		case Road::Swift: return Fit(Cab::Modern, -.60, 1.31, 1.15, .76);
		case Road::Donkey: return Fit(Cab::Brass, -1.50, 1.52, .84, .93);
		case Road::Ox: return Fit(Cab::Round, -1.91, 1.62, 1.03, .58);
		case Road::Bison: return Fit(Cab::Round, -1.70, 1.84, 1.15, .62);
		case Road::Mammoth: return Fit(Cab::Modern, -.05, 1.74, 1.22, .85);
		case Road::Hazel: return Fit(Cab::Tram, -.31, 1.50, 1.05, .88, true);
		case Road::Linden: return Fit(Cab::Tram, -.31, 1.48, 1.10, .885, true);
		case Road::Maple: return Fit(Cab::Desk, -.12, 1.45, 1.18, .95, true);
		case Road::SilverBirch: return Fit(Cab::Desk, -.20, 1.35, 1.18, 1.00, true);
		case Road::Oak: return Fit(Cab::Tram, -.10, 1.70, 1.14, .80, true);
		case Road::Boot: return Fit(Cab::Toy, -3.22, 2.66, 1.00, .72);
		case Road::Quack: return Fit(Cab::Toy, -.45, 1.69, .80, .65);
		case Road::RollerSkate: return Fit(Cab::Toy, -.77, 1.73, .91, .55);
		case Road::Envelope: case Road::Parcel: return Fit(Cab::Toy, -1.06, 1.43, .76, .62);
		case Road::Blocks: return Fit(Cab::Toy, -1.40, 1.84, .92, .76);
		case Road::Crayon: return Fit(Cab::Toy, .0, 1.72, 1.0, .80);
		case Road::Centipede: return Fit(Cab::Toy, -.10, 1.87, .80, .64, true);
		case Road::CottonReel: return Fit(Cab::Toy, -.45, 1.84, .86, .70, true);
		case Road::Drum: return Fit(Cab::Toy, -.10, 1.88, 1.0, .65);
		case Road::Domino: return Fit(Cab::Toy, -.05, 1.76, 1.10, .80);
		case Road::StagBeetle: return Beside(Fit(Cab::Round, -.46, 1.46, .52, .74), .64);
		case Road::Grasshopper: return Fit(Cab::Modern, -.15, 1.45, 1.22, 1.25);
		case Road::Glowworm: case Road::Silkworm: return Fit(Cab::Modern, -.05, 1.03, 1.20, 1.20);
		case Road::Chiffchaff: return Fit(Cab::Modern, -1.0, 1.42, .95, .78);
		case Road::Redstart: return Fit(Cab::Modern, -.12, 1.18, .90, .84);
		case Road::Pony: return Fit(Cab::Round, -.03, 1.40, .98, .62);
		case Road::Yak: return Fit(Cab::Modern, -.03, 1.63, 1.17, .86);
		case Road::MuskOx: return Fit(Cab::Modern, -.05, 1.77, 1.18, .98);
		case Road::Ibex: return Fit(Cab::Modern, -.10, 1.66, 1.20, 1.10);
		case Road::Larch: return Fit(Cab::Desk, -.12, 1.30, 1.14, 1.05, true);
		case Road::Rowan: return Fit(Cab::Desk, -.10, 1.15, 1.16, 1.10, true);
		case Road::Willow: return Fit(Cab::Desk, -.06, 1.20, 1.15, 1.05, true);
		case Road::Ginkgo: return Bare({.3, 0, 1.9}, true);
		/* Nobody drives the Ant, the Butterfly, the Robin and the Reindeer. */
		default: return Bare({.3, 0, 1.9});
	}
}

Seat SeatOf(Car car)
{
	const double end = SizeOf(car).length / 2;
	/* A cab below a nose that leans: where its lowest panes begin, and how far they reach back. */
	const auto nose = [&](double back, double low, bool both) { return Fit(Cab::Desk, end - back, low, 1.20, .85, both); };
	switch (car) {
		case Car::Kestrel: return Fit(Cab::Steam, -1.95, 2.68, 1.26, .90);
		case Car::Molehill: return Narrow(Fit(Cab::Steam, -1.54, 2.40, 1.20, .85));
		case Car::Badger: return Aside(Fit(Cab::Steam, -1.44, 3.18, 1.30, .85), .96);
		case Car::Marigold: return Narrow(Aside(Fit(Cab::Steam, .05, 2.90, 1.30, .88), 1.04));
		case Car::Lantern: return Fit(Cab::Desk, 8.95, 2.15, 1.25, .85, true);
		case Car::Juniper: return Fit(Cab::Desk, 5.95, 2.33, 1.20, .84, true);
		case Car::Granite: return Fit(Cab::Desk, 7.90, 2.28, 1.20, .95, true);
		case Car::Comet: return Fit(Cab::Desk, 7.10, 2.45, 1.20, .80, true);
		case Car::Tundra: return Fit(Cab::Desk, 9.10, 2.35, 1.20, .85, true);
		case Car::Breeze: return Fit(Cab::Desk, 9.10, 2.30, 1.20, .80);
		case Car::Bluebell: return Fit(Cab::Desk, 2.75, 2.36, 1.20, .75, true);
		case Car::Thistle: return Fit(Cab::Desk, 8.52, 2.36, 1.20, .75, true);
		case Car::Larkspur: return Fit(Cab::Desk, 8.32, 2.44, 1.20, .75, true);
		case Car::Buffalo: return Fit(Cab::Desk, 9.05, 2.16, 1.20, .80, true);
		case Car::Glacier: return Fit(Cab::Desk, 8.45, 2.16, 1.20, .85, true);
		case Car::Heron: return nose(2.45, 2.75, false);
		case Car::Damselfly: return nose(1.15, 2.65, false);
		case Car::Peregrine: return nose(4.1, 2.75, false);
		case Car::Moonbeam: return nose(3.6, 2.75, false);
		case Car::Whisper: return nose(1.65, 2.65, false);
		case Car::Meteor: return nose(5.1, 2.65, false);
		case Car::Teapot: return Fit(Cab::Toy, -.97, 2.35, 1.0, .68);
		case Car::TickTock: return Fit(Cab::Toy, 6.40, 2.22, .95, .68);
		case Car::Nutcracker: return Fit(Cab::Toy, 7.40, 2.22, 1.10, .66);
		case Car::Zipper: return Fit(Cab::Toy, 8.15, 2.15, 1.10, .80, true);
		case Car::Primrose: return Fit(Cab::Desk, 9.40, 2.26, 1.20, .75);
		case Car::Foxglove: return Fit(Cab::Desk, 8.93, 2.22, 1.20, .85, true);
		case Car::Gentian: return nose(4.1, 2.75, false);
		case Car::Edelweiss: return Fit(Cab::Desk, 9.47, 2.37, 1.20, .90, true);
		case Car::Clover: return Fit(Cab::Desk, 9.25, 2.14, 1.20, .85);
		case Car::Aspen: return Fit(Cab::Desk, 9.28, 2.24, 1.20, .88, true);
		default: return Bare({end + .1, 0, 2.5}, true);
	}
}

Seat SeatOf(Boat boat)
{
	switch (boat) {
		case Boat::Otter: return Fit(Cab::Wheelhouse, -2.35, 3.60, 1.60, .75);
		case Boat::Beaver: return Fit(Cab::Wheelhouse, -14.95, 4.15, 1.50, .70);
		case Boat::Duckling: return Fit(Cab::Wheelhouse, 3.85, 4.25, 1.15, .75);
		case Boat::Puffin: return Fit(Cab::Wheelhouse, 6.40, 5.60, 1.90, .85);
		case Boat::Gannet: return Fit(Cab::Bridge, 11.55, 9.20, 4.3, 1.0);
		case Boat::Albatross: return Fit(Cab::Bridge, 24.0, 15.2, 6.2, 1.1);
		case Boat::Skimmer: return Narrow(Fit(Cab::Bridge, 16.2, 3.75, 2.9, .95));
		case Boat::Walrus: return Fit(Cab::Bridge, -13.65, 8.45, 3.3, .95);
		case Boat::Narwhal: return Narrow(Fit(Cab::Bridge, -27.32, 14.17, 4.0, 1.13));
		case Boat::BlueWhale: return Narrow(Fit(Cab::Bridge, -63.1, 25.0, 6.4, 1.2));
		case Boat::Herring: return Fit(Cab::Bridge, -12.65, 8.10, 2.8, .95);
		case Boat::Sturgeon: return Fit(Cab::Bridge, -38.1, 17.1, 5.0, 1.1);
		case Boat::PaperBoat: return Fit(Cab::Toy, 4.0, 3.50, 1.0, .75);
		case Boat::Teacup: return Narrow(Fit(Cab::Toy, 5.2, 9.0, 1.3, .9));
		case Boat::Bathtub: return Fit(Cab::Toy, -15.5, 3.75, 1.3, .8);
		case Boat::ToyCrate: return Fit(Cab::Bridge, -28.2, 15.3, 4.0, 1.1);
		case Boat::Bottle: return Fit(Cab::Bridge, -13.3, 9.95, 2.4, .95);
		case Boat::Porpoise: return Fit(Cab::Bridge, -19.0, 11.28, 3.3, .95);
		case Boat::Pilchard: return Fit(Cab::Bridge, -16.4, 10.91, 3.3, .95);
		case Boat::Swordfish: return Narrow(Fit(Cab::Bridge, -65.65, 27.2, 6.4, 1.1));
		case Boat::Manatee: return Fit(Cab::Wheelhouse, -18.85, 3.80, 1.65, .72);
		case Boat::FinWhale: return Narrow(Fit(Cab::Bridge, -39.45, 21.2, 5.0, 1.1));
		case Boat::Petrel: return Fit(Cab::Bridge, 5.40, 8.80, 2.5, .90);
		case Boat::Kittiwake: return Fit(Cab::Bridge, 3.60, 11.2, 2.8, .95);
		case Boat::FlyingFish: return Fit(Cab::Wheelhouse, 5.6, 1.75, 1.25, .75);
		case Boat::Bowhead: return Narrow(Fit(Cab::Bridge, -63.95, 22.1, 6.4, 1.1));
		case Boat::Marlin: return Fit(Cab::Bridge, -27.45, 20.05, 4.6, 1.1);
		case Boat::Beluga: return Bare({33.3, 0, 11.4}); // Nobody is on board. One looks from its mast.
		default: return Bare({0, 0, 6});
	}
}

Seat SeatOf(Plane plane)
{
	switch (plane) {
		case Plane::Dandelion: return Fit(Cab::Brass, -2.05, 2.98, .50, .45);
		case Plane::Lapwing: return Fit(Cab::Cockpit, 7.45, 3.65, .80, .60);
		case Plane::Curlew: return Fit(Cab::Cockpit, 10.55, 3.60, .90, .74);
		case Plane::Stork: return Fit(Cab::Cockpit, 14.5, 4.55, 1.05, .80);
		case Plane::Goldfinch: return Fit(Cab::Cockpit, 13.6, 3.75, .90, .66);
		case Plane::Swan: return Fit(Cab::Cockpit, 21.0, 4.90, 1.0, .74);
		case Plane::Arrowtail: return Fit(Cab::Cockpit, 22.5, 5.75, .95, .66);
		case Plane::Wren: return Fit(Cab::Cockpit, 17.0, 4.75, 1.0, .74);
		case Plane::Oriole: return Fit(Cab::Cockpit, 28.0, 6.90, 1.2, .90);
		case Plane::Mastodon: return Fit(Cab::Cockpit, 21.2, 8.45, 1.2, .90);
		case Plane::Bumblebee: return Fit(Cab::Cockpit, 2.45, 1.50, .80, .85);
		case Plane::Hoverfly: return Fit(Cab::Cockpit, 5.20, 2.20, .85, .80);
		case Plane::PaperDart: return Bare({2.0, 0, 3.7});
		case Plane::RubberBand: return Fit(Cab::Toy, 6.4, 3.7, .70, .55);
		case Plane::PencilJet: return Fit(Cab::Toy, 14.0, 4.95, .9, .60);
		case Plane::PiggyBank: return Fit(Cab::Toy, 12.85, 5.44, 1.0, .65);
		case Plane::Whirligig: return Fit(Cab::Toy, 2.25, 1.64, 1.0, .62);
		case Plane::Sparrow: return Aside(Fit(Cab::Brass, -1.28, 2.80, .50, .45), -.31); // Past the bags, below the wing.
		case Plane::Starling: return Fit(Cab::Cockpit, 9.15, 2.82, .78, .62);
		case Plane::Pelican: return Fit(Cab::Cockpit, 8.1, 5.12, .72, .52);
		case Plane::Crane: return Fit(Cab::Cockpit, 13.4, 3.82, .95, .72);
		case Plane::Lark: return Fit(Cab::Cockpit, 12.05, 3.62, .93, .70);
		case Plane::Mayfly: return Fit(Cab::Cockpit, 7.6, 2.72, .85, .62);
		case Plane::Jackdaw: return Fit(Cab::Cockpit, 6.05, 1.72, .56, .42);
		case Plane::Plover: return Fit(Cab::Cockpit, 6.5, 2.08, .65, .50);
		case Plane::Sandpiper: return Fit(Cab::Cockpit, 14.25, 4.30, 1.0, .76);
		case Plane::Bustard: return Fit(Cab::Cockpit, 26.2, 6.70, 1.2, .90);
		case Plane::Siskin: case Plane::Partridge: return Fit(Cab::Cockpit, 12.7, 2.80, .85, .64);
		case Plane::Martlet: return Fit(Cab::Cockpit, 12.4, 2.60, .78, .60);
		case Plane::Toucan: return Fit(Cab::Cockpit, 26.0, 6.15, 1.15, .86);
		case Plane::Condor: case Plane::Marabou: return Fit(Cab::Cockpit, 30.1, 6.90, 1.2, .90);
		case Plane::Hawkmoth: return Fit(Cab::Cockpit, 6.45, 1.90, .85, .80);
		case Plane::Merlin: return Fit(Cab::Cockpit, 17.1, 3.60, .88, .68);
		case Plane::Tern: return Fit(Cab::Cockpit, 25.5, 6.40, 1.2, .90);
		case Plane::Nightingale: return Fit(Cab::Cockpit, 17.7, 4.55, 1.0, .76);
		case Plane::Goldcrest: return Fit(Cab::Cockpit, 10.1, 2.48, .80, .62);
		case Plane::Falcon: return Fit(Cab::Cockpit, 22.2, 5.55, .95, .66);
		case Plane::Hummingbird: return Fit(Cab::Cockpit, 7.2, 2.18, .80, .64);
		case Plane::Kingfisher: return Fit(Cab::Cockpit, 16.25, 3.50, .95, .74);
		case Plane::SnowyOwl: return Fit(Cab::Cockpit, 19.6, 6.40, 1.1, .80);
		default: return Bare({6.6, 0, 2.2}); // Nobody flies the Dove.
	}
}

Frame SeatFrame(Seat &seat, const Frame &body, V3 ahead, double length)
{
	if (Dot(body.x, ahead) >= 0) return body;
	if (!seat.both) seat = Bare({length / 2 + .1, 0, 2.5});
	return Turned(body);
}

Frame SeatFrame(Road road, std::span<const V3> holds)
{
	RoadArt art; art.road = road;
	return FramesOf(art, holds).part[0];
}

void PoseCab(const Seat &seat, const CabArt &art, const Frame &body, std::vector<Placement> &out)
{
	if (seat.cab == Cab::None || seat.cab >= Cab::End) return;
	const CabPlan &p = PlanOf(seat.cab);
	const double size = std::min(seat.stretch.y, seat.stretch.z);
	const Frame home = body.Moved(seat.at);
	const auto place = [&](int piece, const Frame &f, double scale, V3 tint, V3 stretch = {1, 1, 1}) {
		const Frame m = Mirrored(f);
		const V3 d = m.o - V3{p.origin.x, 0, p.origin.z};
		out.push_back({piece, {home.At({d.x * seat.stretch.x, d.y * seat.stretch.y, d.z * seat.stretch.z}), home.Way(m.x), home.Way(m.y), home.Way(m.z)}, scale * size, tint, stretch});
	};
	const auto value = [&](Shows s, double rest) {
		switch (s) {
			case Shows::Speed: return std::clamp(art.speed, 0.0, 1.0);
			case Shows::Load: return std::clamp(art.load, 0.0, 1.0);
			case Shows::Power: return std::clamp(art.power, 0.0, 1.0);
			case Shows::Turn: return .5 + .5 * std::clamp(art.turn, -1.0, 1.0);
			default: return rest;
		}
	};
	out.push_back({piece::CAB_BRASS + static_cast<int>(seat.cab) - static_cast<int>(Cab::Brass), home, 1, art.company, seat.stretch});
	const V3 red = Rgb(0xC8321E), ink = Rgb(0x1E1C1C);
	for (const CabPlan::Dial &d : p.dials) {
		if (d.shows == Shows::Hour) {
			place(piece::CAB_NEEDLE, d.at.Turned(-2 * Pi * std::fmod(art.hour, 12) / 12), d.r, ink, {1.5, .62, 1});
			place(piece::CAB_NEEDLE, d.at.Turned(-2 * Pi * std::fmod(art.hour, 1)), d.r, ink);
		} else if (d.shows == Shows::Bank) {
			const double lean = std::asin(std::clamp(body.y.z, -1.0, 1.0)); // To the left: y is on the right of the screen in the engine.
			for (double k : {1.0, -1.0}) place(piece::CAB_NEEDLE, d.at.Turned(k * Pi / 2 + lean), d.r * .95, Rgb(0xF3C65A));
		} else if (d.shows != Shows::Rest) place(piece::CAB_NEEDLE, d.at.Turned(Pi * (.75 - 1.5 * value(d.shows, 0))), d.r, red);
	}
	for (const CabPlan::Part &q : p.parts) place(q.piece, q.at.Turned(q.from + (q.to - q.from) * value(q.shows, 0)), q.scale, art.company);
	/* A long thin needle is a wiper too: its tip is .8 from its middle. */
	for (const CabPlan::Wiper &w : p.wipers) place(piece::CAB_NEEDLE, w.at.Turned(w.from + (w.to - w.from) * std::clamp(art.wipe, 0.0, 1.0)), w.reach / .8, Rgb(0x17181A), {.42, 1, .3});
}

double Wipers::Step(double seconds, double wet)
{
	wet = std::clamp(wet, 0.0, 1.0);
	const double stroke = 1.6 - .7 * wet, rest = std::max(0.0, 1 - wet * 2) * 3;
	this->at += seconds / stroke;
	if (this->at >= 1 + rest / stroke && wet > .03) this->at = 0;
	return this->at >= 1 ? 0 : .5 - .5 * std::cos(2 * Pi * this->at);
}

Through HeardIn(Cab cab, bool own)
{
	switch (cab) {
		case Cab::None: case Cab::Brass: return {};
		case Cab::Steam: return own ? Through{} : Through{.8, 6000}; // Open at its back.
		case Cab::Tram: case Cab::Wheelhouse: return own ? Through{.85, 4500} : Through{.6, 2200};
		default: return own ? Through{.75, 2800} : Through{.45, 1300};
	}
}

Seat PlainSeat(Seat like, double half)
{
	if (like.cab == Cab::None) return Bare({half + .2, 0, 2.5});
	const double on = half - .25 - like.at.x;
	like.at.x += on; like.eye.x += on;
	return like;
}

int HoodOf(int body)
{
	for (size_t i = 0; i < AllHooded().size(); i++) if (AllHooded()[i].body == body) return piece::DRIVER_HOOD + static_cast<int>(i);
	return -1;
}
int BodyOfHood(int hood) { return AllHooded()[std::min<size_t>(hood - piece::DRIVER_HOOD, AllHooded().size() - 1)].body; }
const Seat &SeatOfHood(int hood) { return AllHooded()[std::min<size_t>(hood - piece::DRIVER_HOOD, AllHooded().size() - 1)].seat; }

bool InCab(const Seat &seat, V3 p, double ahead)
{
	const CabPlan &c = PlanOf(seat.cab);
	return p.x < seat.at.x + ahead && p.x > seat.at.x - c.deep * seat.stretch.x - .3 && std::abs(p.y - seat.at.y) < (c.half + .25) * seat.stretch.y + .2;
}

void PoseRide(const Seat &seat, const CabArt &art, const Frame &body, std::vector<Placement> &parts)
{
	if (seat.cab != Cab::None) {
		const auto from = [&](V3 p) { const V3 d = p - body.o; return V3{Dot(d, body.x), Dot(d, body.y), Dot(d, body.z)}; };
		for (Placement &p : parts) {
			if (p.piece >= piece::COUNT) { p.piece = -1; continue; } // A model of an add-on has no hood. It would stand around the driver.
			if (const int hood = p.piece < 0 ? -1 : HoodOf(p.piece); hood >= 0) { p.piece = hood; if (Dot(p.frame.x, body.x) < 0) p.frame = Turned(p.frame); }
			else if (InCab(seat, from(p.frame.o), .05)) p.piece = -1;
		}
	}
	PoseCab(seat, art, body, parts);
}

} // namespace rv::art
