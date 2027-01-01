// Riverfold: rules that put the pieces of road vehicles together.
#include "rvart/road.h"
#include "cargo.h"
#include <algorithm>
#include <array>
#include <tuple>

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
	struct Bogie { double x; int hold; };
	std::vector<Bogie> bogies;       ///< Of trams. `hold` is its place in `holds`.
	std::vector<double> axles;       ///< Of a short tram without bogies.
	int current = -1;                ///< Piece that takes the current from the wire...
	V3 contact;                      ///< ...and its place on the first half.
	bool hung = false;               ///< The second body begins at the joint, not at the nose.
	double twin = 0;                 ///< The second half is the first one turned around, in a tram of this length.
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
		auto ends = [](Build &p, double length, double y, double z) {
			for (double x : {-.05, -length + .05}) for (Mark kind : {Mark::Front, Mark::Rear}) for (double k : {1.0, -1.0}) p.marks.push_back({kind, {x, k * y, z}, {x > -1 ? 1.0 : -1.0, 0, -.06}, .1, x > -1 || p.joint == 0 ? 0 : 1});
		};
		{
			Build &p = v[static_cast<int>(Road::Hazel)];
			p.holds = {0, 3.35, 5.85, 9.2};
			p.body = {piece::HAZEL_TRAM, -1};
			p.axles = {-3.35, -5.85};
			p.current = piece::TROLLEY_POLE; p.contact = {-4.6, 0, 3.30};
			ends(p, 9.2, 0, 1.28);
			Inside(p, {-2.8, -4.6, -6.4}, 2.45);
			p.marks.push_back({Mark::Spark, {-7.84, 0, TRAM_WIRE}, {0, 0, 1}, .08, 0});
		}
		{
			Build &p = v[static_cast<int>(Road::Linden)];
			p.holds = {0, 3.4, 10.6, 14.0};
			p.body = {piece::LINDEN_TRAM, -1};
			p.bogies = {{-3.4, 1}, {-10.6, 2}};
			p.current = piece::PANTOGRAPH; p.contact = {-7.0, 0, 3.20};
			p.doors = {{-4.30, 1.15, .42, 2.44, 1.13, 0, true}, {-9.70, 1.15, .42, 2.44, 1.13, 0, true}};
			ends(p, 14.0, 0, 1.02);
			Inside(p, {-2.5, -5.5, -8.5, -11.5}, 2.55);
			p.marks.push_back({Mark::Spark, {-7.0, 0, TRAM_WIRE}, {0, 0, 1}, .08, 0});
		}
		{
			Build &p = v[static_cast<int>(Road::Maple)];
			p.joint = 9.8;
			p.holds = {0, 2.9, 9.8, 16.7, 19.6};
			p.body = {piece::MAPLE_TRAM, piece::MAPLE_TRAM_BACK};
			p.middle = piece::TRAM_JOINT;
			p.bogies = {{-2.9, 1}, {-9.8, 2}, {-16.7, 3}};
			p.current = piece::PANTOGRAPH; p.contact = {-5.4, 0, 3.0};
			p.doors = {{-1.35, 1.0, .40, 2.44, 1.15, 0, false}, {-6.2, 1.25, .40, 2.44, 1.15, 0, false}, {-13.0, 1.25, .40, 2.44, 1.15, 1, false}, {-18.1, 1.0, .40, 2.44, 1.15, 1, false}};
			Lamps(p, -.04, .62, .86, -19.56, .74, .86, 1);
			Inside(p, {-2.5, -5.5, -8.0}, 2.6); Inside(p, {-12.0, -15.0, -18.0}, 2.6, 1);
			p.marks.push_back({Mark::Spark, {-5.4, 0, TRAM_WIRE}, {0, 0, 1}, .08, 0});
		}
		{
			Build &p = v[static_cast<int>(Road::SilverBirch)];
			p.joint = 13.5;
			p.twin = 27.0;
			p.holds = {0, 3.2, 13.5, 23.8, 27.0};
			p.body = {piece::BIRCH_TRAM, piece::BIRCH_TRAM};
			p.middle = piece::TRAM_JOINT;
			p.bogies = {{-3.2, 1}, {-13.5, 2}, {-23.8, 3}};
			p.current = piece::PANTOGRAPH; p.contact = {-7.0, 0, 3.10};
			for (double x : {-5.65, -10.3, -16.7, -21.35}) p.doors.push_back({x, 1.35, .34, 2.52, 1.20, x > -13.5 ? 0 : 1, true});
			ends(p, 27.0, .80, .81);
			Inside(p, {-3.0, -7.0, -11.0}, 2.8); Inside(p, {-16.0, -20.0, -24.0}, 2.8, 1);
			p.marks.push_back({Mark::Spark, {-7.0, 0, TRAM_WIRE}, {0, 0, 1}, .08, 0});
		}
		{
			Build &p = v[static_cast<int>(Road::Oak)];
			p.holds = {0, 3.0, 10.0, 13.0};
			p.body = {piece::OAK_TRAM, -1};
			p.bogies = {{-3.0, 1}, {-10.0, 2}};
			p.bed = {2.62, 10.38, 1.06, 1.14, 0};
			p.current = piece::PANTOGRAPH; p.contact = {-1.5, 0, 3.05};
			ends(p, 13.0, 0, 1.12);
			Inside(p, {-1.4, -11.6}, 2.5);
			p.marks.push_back({Mark::Spark, {-1.5, 0, TRAM_WIRE}, {0, 0, 1}, .08, 0});
		}
		{
			Build &p = v[static_cast<int>(Road::Boot)];
			p.holds = {0, 1.95, 6.90};
			p.body = {piece::BOOT_BUS, -1};
			Axle(p, -1.95, 1.43, .50, piece::TOY_WHEEL, true);
			Axle(p, -6.90, 1.43, .50, piece::TOY_WHEEL);
			p.doors = {{-4.30, .80, .52, 2.36, 1.20, 0, false, -1}};
			Lamps(p, -.25, .60, 1.30, -8.75, .72, 1.02);
			Inside(p, {-4.6, -7.0}, 2.7);
			p.marks.push_back({Mark::Smoke, {-8.6, .5, .42}, {-1, 0, 0}, .1, 0});
		}
		{
			Build &p = v[static_cast<int>(Road::Quack)];
			p.holds = {0, 2.20, 8.40};
			p.body = {piece::DUCK_BUS, -1};
			Axle(p, -2.20, 1.46, .46, piece::TOY_WHEEL, true);
			Axle(p, -8.40, 1.46, .46, piece::TOY_WHEEL);
			p.doors = {{-3.45, 1.0, .52, 2.36, 1.23, 0, false, -1}};
			Lamps(p, -.26, .62, 1.30, -10.12, .55, 1.55);
			Inside(p, {-3.0, -5.5, -8.0}, 2.4);
			p.marks.push_back({Mark::Smoke, {-9.8, .5, .5}, {-1, 0, 0}, .1, 0});
		}
		{
			Build &p = v[static_cast<int>(Road::RollerSkate)];
			p.holds = {0, 2.40, 9.60};
			p.body = {piece::SKATE_BUS, -1};
			for (double x : {-1.75, -3.05}) Axle(p, x, 1.18, .46, piece::TOY_WHEEL, true, 1.6);
			for (double x : {-8.95, -10.25}) Axle(p, x, 1.18, .46, piece::TOY_WHEEL, false, 1.6);
			p.doors = {{-5.35, 1.0, .86, 2.72, 1.21, 0, false, -1}};
			Lamps(p, -.11, .62, 1.36, -11.94, .74, 1.30);
			Inside(p, {-4.5, -7.0, -9.8}, 2.7);
			p.marks.push_back({Mark::Smoke, {-11.8, .5, .6}, {-1, 0, 0}, .1, 0});
		}
		{
			Build &p = v[static_cast<int>(Road::Envelope)];
			p.holds = {0, 1.10, 4.95};
			p.body = {piece::ENVELOPE_VAN, -1};
			Axle(p, -1.10, 1.08, .44, piece::TOY_WHEEL, true);
			Axle(p, -4.95, 1.20, .44, piece::TOY_WHEEL);
			Lamps(p, -.02, .58, .98, -6.38, .84, .96);
			Inside(p, {-1.8}, 2.0);
			p.marks.push_back({Mark::Smoke, {-6.3, .4, .5}, {-1, 0, 0}, .1, 0});
		}
		{
			Build &p = v[static_cast<int>(Road::Parcel)];
			p.holds = {0, 1.15, 6.10};
			p.body = {piece::PARCEL_VAN, -1};
			Axle(p, -1.15, 1.10, .46, piece::TOY_WHEEL, true);
			Axle(p, -6.10, 1.32, .46, piece::TOY_WHEEL);
			Lamps(p, -.02, .58, .98, -7.78, .95, .92);
			Inside(p, {-1.8}, 2.1);
			p.marks.push_back({Mark::Smoke, {-7.7, .4, .5}, {-1, 0, 0}, .1, 0});
		}
		{
			Build &p = v[static_cast<int>(Road::Blocks)];
			p.holds = {0, 1.45, 5.95};
			p.body = {piece::BLOCK_TRUCK, -1};
			p.bed = {3.0, 7.7, 1.0, 1.12, 0};
			Axle(p, -1.45, 1.13, .50, piece::TOY_WHEEL, true);
			Axle(p, -5.95, 1.13, .50, piece::TOY_WHEEL);
			Lamps(p, -.03, .52, 1.30, -7.79, .42, .78);
			Inside(p, {-2.0}, 2.3);
			p.marks.push_back({Mark::Smoke, {-1.55, 0, 3.36}, {0, 0, 1}, .1, 0});
		}
		{
			Build &p = v[static_cast<int>(Road::Crayon)];
			p.holds = {0, 1.45, 4.88, 13.18};
			p.joint = 4.8;
			p.body = {piece::CRAYON_TRUCK, piece::CRAYON_TRAILER};
			p.bed = {3.78, 15.90, 1.25, 1.23, 1};
			Axle(p, -1.45, 1.36, .50, piece::TOY_WHEEL, true);
			for (double x : {-4.25, -5.50}) Axle(p, x, 1.20, .50, piece::TOY_WHEEL, false, 1.8);
			for (double x : {-12.45, -13.90}) Axle(p, x, 1.20, .50, piece::TOY_WHEEL, false, 1.6, 1);
			Lamps(p, .06, .88, .82, -15.97, .98, .84, 1);
			Inside(p, {-1.3}, 2.4);
			p.marks.push_back({Mark::Smoke, {-2.89, 0, 3.8}, {-.3, 0, 1}, .14, 0});
		}
		{
			Build &p = v[static_cast<int>(Road::Centipede)];
			p.joint = 9.8;
			p.twin = 19.6;
			p.holds = {0, 2.9, 9.8, 16.7, 19.6};
			p.body = {piece::CENTIPEDE, piece::CENTIPEDE};
			p.middle = piece::TRAM_JOINT;
			p.bogies = {{-2.9, 1}, {-9.8, 2}, {-16.7, 3}};
			p.current = piece::PANTOGRAPH; p.contact = {-6.02, 0, 3.12};
			p.doors = {{-3.58, 1.24, .42, 2.44, 1.21, 0, true}, {-8.46, 1.24, .42, 2.44, 1.21, 0, true}, {-11.14, 1.24, .42, 2.44, 1.21, 1, true}, {-16.02, 1.24, .42, 2.44, 1.21, 1, true}};
			ends(p, 19.6, .62, 1.42);
			Inside(p, {-1.5, -5.0, -8.0}, 2.6); Inside(p, {-12.0, -15.0, -17.5}, 2.6, 1);
			p.marks.push_back({Mark::Spark, {-6.02, 0, TRAM_WIRE}, {0, 0, 1}, .08, 0});
		}
		{
			Build &p = v[static_cast<int>(Road::CottonReel)];
			p.holds = {0, 3.0, 10.0, 13.0};
			p.body = {piece::REEL_TRAM, -1};
			p.bogies = {{-3.0, 1}, {-10.0, 2}};
			p.bed = {2.62, 10.38, 1.06, 1.14, 0};
			p.current = piece::PANTOGRAPH; p.contact = {-1.5, 0, 3.05};
			ends(p, 13.0, 0, 1.30);
			Inside(p, {-1.4, -11.6}, 2.4);
			p.marks.push_back({Mark::Spark, {-1.5, 0, TRAM_WIRE}, {0, 0, 1}, .08, 0});
		}
		{
			Build &p = v[static_cast<int>(Road::Drum)];
			p.holds = {0, 1.40, 6.35};
			p.body = {piece::DRUM_TRUCK, -1};
			p.bed = {2.92, 8.30, 1.0, 1.16, 0};
			Axle(p, -1.40, 1.16, .50, piece::TOY_WHEEL, true);
			Axle(p, -6.35, 1.16, .50, piece::TOY_WHEEL);
			Lamps(p, .02, .96, .86, -8.39, .48, .78);
			Inside(p, {-1.9}, 2.3);
			p.marks.push_back({Mark::Smoke, {-2.74, .72, 3.72}, {0, 0, 1}, .1, 0});
		}
		{
			Build &p = v[static_cast<int>(Road::Domino)];
			p.holds = {0, 1.50, 9.05};
			p.body = {piece::DOMINO_TRUCK, -1};
			p.bed = {3.50, 11.50, 1.10, 1.23, 0};
			Axle(p, -1.50, 1.22, .50, piece::TOY_WHEEL, true);
			for (double x : {-8.45, -9.65}) Axle(p, x, 1.22, .50, piece::TOY_WHEEL, false, 1.6);
			Lamps(p, .10, .84, 1.02, -11.58, .92, .82);
			Inside(p, {-1.5}, 2.3);
			p.marks.push_back({Mark::Smoke, {-3.0, .95, 1.3}, {0, 0, 1}, .1, 0});
		}
		const auto at = [&](Road road) -> Build & { return v[static_cast<size_t>(road)]; };
		/* Later ones. `one`: a bus or van with a single body. */
		const auto one = [&](Road road, int body, std::vector<double> holds) -> Build & { Build &p = at(road); p.body = {body, -1}; p.holds = std::move(holds); return p; };
		const auto door = [](Build &p, double x, double wide, double y = 1.245, double low = .33, double high = 2.42, int part = 0, bool both = false) { p.doors.push_back({x, wide, low, high, y, part, both, -1}); };
		{
			Build &p = one(Road::StagBeetle, piece::STAG_BEETLE, {0, 1.35, 6.45}); // Open at the back, so it has no doors.
			Axle(p, -1.35, 1.18, .50, piece::WHEEL_DISC, true); Axle(p, -6.45, 1.24, .50, piece::WHEEL_DISC, false, 1.6);
			Lamps(p, -.24, .95, .98, -9.16, .90, .86); Inside(p, {-3.2, -5.4, -7.4}, 2.2); Inside(p, {-2.4, -5.0, -7.6}, 3.8);
			p.marks.push_back({Mark::Smoke, {-7.8, .7, .4}, {-1, 0, 0}, .1, 0});
		}
		{
			Build &p = one(Road::Grasshopper, piece::GRASSHOPPER, {0, 2.75, 8.85});
			Axle(p, -2.75, 1.27, .50, piece::WHEEL_TRUCK, true); Axle(p, -8.85, 1.27, .50, piece::WHEEL_TRUCK, false, 1.7);
			door(p, -1.35, .90, 1.285, .50, 2.55); Lamps(p, .02, .88, .82, -12.16, 1.04, .90); Inside(p, {-2.5, -5.5, -8.5, -11.0}, 2.9);
			p.marks.push_back({Mark::Smoke, {-12.1, .8, .38}, {-1, 0, 0}, .1, 0});
		}
		{
			Build &p = one(Road::Glowworm, piece::GLOWWORM, {0, 2.70, 8.95});
			Axle(p, -2.70, 1.285, .48, piece::WHEEL_TRUCK, true); Axle(p, -8.95, 1.285, .48, piece::WHEEL_TRUCK, false, 1.7);
			door(p, -1.32, 1.20, 1.29); door(p, -5.85, 1.30, 1.29); Lamps(p, .0, .92, .66, -11.99, 1.08, .74); Inside(p, {-2.5, -6.0, -9.5}, 2.6);
		}
		{
			Build &p = one(Road::Silkworm, piece::SILKWORM, {0, 2.70, 8.60, 15.10});
			p.body[1] = piece::SILKWORM_BACK; p.joint = 10.8; p.middle = piece::BUS_JOINT;
			Axle(p, -2.70, 1.285, .48, piece::WHEEL_TRUCK, true); Axle(p, -8.60, 1.285, .48, piece::WHEEL_TRUCK, false, 1.7); Axle(p, -15.10, 1.285, .48, piece::WHEEL_TRUCK, false, 1.7, 1);
			door(p, -1.32, 1.20, 1.29); door(p, -5.60, 1.30, 1.29); door(p, -13.0, 1.30, 1.29, .33, 2.42, 1); Lamps(p, .0, .92, .66, -17.79, 1.08, .74, 1); Inside(p, {-2.5, -5.5, -8.5}, 2.6); Inside(p, {-13.0, -16.0}, 2.6, 1);
		}
		{
			Build &p = one(Road::Ant, piece::ANT_BUS, {0, 1.05, 4.55});
			for (double x : {-1.05, -4.55}) Axle(p, x, 1.05, .36, piece::WHEEL_TRUCK, x > -2);
			door(p, -2.80, 1.50, 1.075, .32, 2.28); Lamps(p, .0, .76, .74, -5.6, .76, .74); Inside(p, {-1.6, -4.0}, 2.3);
		}
		{
			Build &p = one(Road::Butterfly, piece::BUTTERFLY_BUS, {0, 2.30, 10.20});
			for (double x : {-2.30, -10.20}) Axle(p, x, 1.14, .38, piece::WHEEL_TRUCK, x > -5);
			for (double x : {-3.55, -6.25, -8.95}) door(p, x, 1.70, 1.325, .30, 2.34); Lamps(p, -.1, .80, .62, -12.35, .80, .62); Inside(p, {-2.5, -5.0, -7.5, -10.0}, 2.5);
		}
		{
			Build &p = one(Road::Chiffchaff, piece::CHIFFCHAFF, {0, 1.20, 5.35});
			Axle(p, -1.20, 1.02, .40, piece::WHEEL_TRUCK, true); Axle(p, -5.35, 1.02, .40, piece::WHEEL_TRUCK);
			Lamps(p, -.05, .79, .91, -7.0, .93, .98); Inside(p, {-2.2}, 2.1); p.marks.push_back({Mark::Smoke, {-6.95, .6, .32}, {-1, 0, 0}, .1, 0});
		}
		{
			Build &p = one(Road::Redstart, piece::REDSTART, {0, 1.05, 4.72});
			Axle(p, -1.05, .97, .36, piece::WHEEL_TRUCK, true); Axle(p, -4.72, 1.09, .36, piece::WHEEL_TRUCK);
			Lamps(p, .0, .73, .84, -6.0, 1.02, .64); Inside(p, {-1.3}, 1.8);
		}
		{
			Build &p = one(Road::Robin, piece::ROBIN_VAN, {0, 1.15, 5.45});
			for (double x : {-1.15, -5.45}) Axle(p, x, 1.08, .40, piece::WHEEL_TRUCK, x > -2);
			Lamps(p, .0, .70, .80, -6.6, .70, .80);
		}
		{
			Build &p = one(Road::Pony, piece::PONY, {0, 1.10, 4.55});
			p.bed = {1.90, 6.10, .92, 1.08, 0};
			Axle(p, -1.10, 1.04, .42, piece::WHEEL_DISC, true); Axle(p, -4.55, 1.04, .42, piece::WHEEL_DISC, false, 1.5);
			Lamps(p, .02, .70, .92, -6.16, .58, .66); Inside(p, {-1.1}, 1.9); p.marks.push_back({Mark::Smoke, {-6.0, .4, .45}, {-1, 0, 0}, .1, 0});
		}
		{
			Build &p = one(Road::Yak, piece::YAK, {0, 2.20, 7.30});
			p.bed = {2.50, 9.10, 1.12, 1.22, 0};
			for (double x : {-1.35, -3.10}) Axle(p, x, 1.22, .50, piece::WHEEL_TRUCK, true); for (double x : {-6.65, -7.95}) Axle(p, x, 1.20, .50, piece::WHEEL_TRUCK, false, 1.8);
			Lamps(p, .02, .88, .86, -9.16, .58, .84); Inside(p, {-1.3}, 2.5); p.marks.push_back({Mark::Smoke, {-2.34, .90, 3.0}, {-.3, 0, 1}, .13, 0});
		}
		/* Three tractors with the same trailer, that begins where it turns. */
		const auto pull = [&](Road road, int body, double joint, double axle, double behind, double y, double z) -> Build & {
			Build &p = one(road, body, {0, axle, behind, joint + 9.5});
			p.body[1] = piece::SMOOTH_TRAILER; p.hung = true; p.joint = joint; p.bed = {joint - .88, joint + 11.98, 1.25, 1.23, 1};
			Axle(p, -axle, 1.25, .50, piece::WHEEL_TRUCK, true); Axle(p, -behind, 1.20, .50, piece::WHEEL_TRUCK, false, 1.8);
			for (double x : {8.20, 9.50, 10.80}) Axle(p, -joint - x, 1.20, .50, piece::WHEEL_TRUCK, false, 1.4, 1);
			Lamps(p, .02, y, z, -joint - 12.02, .56, .96, 1);
			return p;
		};
		{ Build &p = pull(Road::MuskOx, piece::MUSK_OX, 4.4, 1.40, 4.90, .90, .74); Inside(p, {-1.3}, 2.8); p.marks.push_back({Mark::Smoke, {-2.6, -.6, 3.3}, {-.3, 0, 1}, .14, 0}); }
		Inside(pull(Road::Ibex, piece::IBEX, 4.4, 1.40, 4.90, .96, .84), {-1.3}, 2.8);
		pull(Road::Reindeer, piece::REINDEER, 4.0, 1.20, 4.50, .92, .66);
		const auto twin = [&](Road road, int half, double length, double first, double wire) -> Build & {
			Build &p = at(road); const double mid = length / 2;
			p.joint = mid; p.twin = length; p.holds = {0, first, mid, length - first, length}; p.body = {half, half}; p.middle = piece::TRAM_JOINT; p.bogies = {{-first, 1}, {-mid, 2}, {-length + first, 3}};
			if (wire > 0) { p.current = piece::PANTOGRAPH; p.contact = {-7.0, 0, wire}; p.marks.push_back({Mark::Spark, {-7.0, 0, TRAM_WIRE}, {0, 0, 1}, .08, 0}); }
			return p;
		};
		{ Build &p = twin(Road::Larch, piece::LARCH_TRAM, 26, 3.0, 3.04); p.contact.x = p.marks[0].at.x = -5.2; ends(p, 26, .84, .84); Inside(p, {-1.5}, 2.4); Inside(p, {-24.5}, 2.4, 1); }
		for (const auto &[road, half, y, z, wire] : {std::tuple{Road::Rowan, piece::ROWAN_TRAM, .88, .76, 3.0}, {Road::Willow, piece::WILLOW_TRAM, .98, .84, .0}, {Road::Ginkgo, piece::GINKGO_TRAM, .80, .86, 3.04}}) {
			Build &p = twin(road, half, 27, 3.2, wire);
			for (double x : {-5.65, -10.3, -16.7, -21.35}) door(p, x, 1.35, 1.235, .34, 2.50, x > -13.5 ? 0 : 1, true);
			ends(p, 27, y, z); Inside(p, {-3.0, -7.0, -11.0}, 2.7); Inside(p, {-16.0, -20.0, -24.0}, 2.7, 1);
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

/** A turned tram runs with its back in front. Such trams are the same from both ends, so the places only change order. */
std::vector<V3> Order(const RoadArt &art, std::span<const V3> holds)
{
	std::vector<V3> out(holds.begin(), holds.end());
	if (art.turned) std::reverse(out.begin(), out.end());
	return out;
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
	Stow(art.goods, art.colour, fill, deck, length, wide, add);
}

} // namespace

std::span<const double> HoldsOf(Road road) { return PlanOf(road).holds; }

RoadFrames FramesOf(const RoadArt &art, std::span<const V3> holds) { return Frames(PlanOf(art.road), Order(art, holds)); }

void PoseRoad(const RoadArt &art, std::span<const V3> places, double travelled, std::vector<Placement> &out)
{
	const Build &p = PlanOf(art.road);
	const std::vector<V3> holds = Order(art, places);
	if (art.turned) travelled = -travelled;
	const RoadFrames f = Frames(p, holds);
	const auto add = [&](int piece, const Frame &at, V3 tint = WHITE, V3 stretch = {1, 1, 1}, double scale = 1) { out.push_back({piece, at, scale, tint, stretch}); };
	for (int i = 0; i < 2; i++) if (p.body[i] >= 0) add(p.body[i], i == 1 && p.twin > 0 ? f.part[1].Moved({-p.twin, 0, 0}).Turned(Pi) : i == 1 && p.hung ? f.part[1].Moved({-p.joint, 0, 0}) : f.part[i], art.company);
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
	/* Wheels of trams follow the rails. */
	auto axle = [&](const Frame &at) { add(piece::BOGIE_AXLE, at.Moved({0, 0, .36}).Tipped(std::fmod(travelled / .36, 2 * Pi)), art.company, {.36 / .46, 1, .36 / .46}); };
	for (double x : p.axles) axle(f.part[0].Moved({x, 0, 0}));
	for (size_t i = 0; i < p.bogies.size(); i++) {
		const Build::Bogie &b = p.bogies[i];
		const bool joint = p.joint > 0 && -b.x == p.joint;
		/* The first one looks to the nose, the last one away from the tail, and one below a joint lies between both halves. */
		Frame at = joint ? Between(f.part[0].x + f.part[1].x, {0, 0, 0}) : i == 0 ? Between(holds[0], holds[1]) : Between(holds[b.hold], holds[b.hold + 1]);
		at.o = holds[b.hold];
		add(piece::TRAM_BOGIE, at, art.company);
		for (double x : {.95, -.95}) axle(at.Moved({x, 0, 0}));
	}
	if (p.current >= 0) { Frame at = f.part[0].Moved(p.contact); if (art.turned) at = at.Turned(Pi); add(p.current, at, art.company, {1, 1, (TRAM_WIRE - p.contact.z) / (p.current == piece::PANTOGRAPH ? 1.905 : 1.96)}); }
	if (p.bed.back > 0) Cargo(art, p.bed, f.part[p.bed.part], add);
	/* Doors slide beside the body, one leaf to each side. */
	const double open = std::clamp(art.doors, 0.0, 1.0), step = std::min(1.0, open * 5);
	for (const Door &d : p.doors) for (int side = d.both ? 0 : 1; side < 2; side++) for (int leaf = 0; leaf < 2; leaf++) {
		const double k = side == 0 ? 1 : -1, l = leaf == 0 ? 1 : -1;
		add(piece::BUS_DOOR, f.part[d.part].Moved({d.x + l * d.wide * (.25 + .46 * open), k * (d.y + .03 + .035 * step), d.low}), art.company, {d.wide / 2, 1, (d.high - d.low) / 2});
	}
}

std::vector<RoadMark> MarksOf(const RoadArt &art) { return PlanOf(art.road).marks; }

std::vector<Frame> DoorsOf(const RoadArt &art, std::span<const V3> holds, bool left)
{
	std::vector<Frame> out;
	const RoadFrames f = FramesOf(art, holds);
	for (const Door &d : PlanOf(art.road).doors) if (left ? d.both : true) out.push_back(f.part[d.part].Moved({d.x, left ? d.y : -d.y, 0}).Turned(left ? Pi / 2 : -Pi / 2));
	return out;
}

Frame CarFrame(std::span<const V3> holds)
{
	Frame f = Between(holds[1], holds[2]);
	f.o = holds[1] + f.x * CAR_HOLDS[1];
	return f;
}

void PoseCar(uint8_t look, int year, std::span<const V3> holds, double travelled, std::vector<Placement> &out, bool toy)
{
	/* From when to when each kind is seen. Old ones slowly disappear. */
	struct Kind { int body, wheel, from, until; double radius, y; };
	static constexpr Kind kinds[] = {
		{piece::CAR_TOURER, piece::WHEEL_SPOKES, 0, 1928, .38, .80}, {piece::CAR_SALOON, piece::WHEEL_SPOKES, 1919, 1945, .36, .83}, {piece::CAR_ROUND, piece::WHEEL_DISC, 1934, 1962, .33, .83}, {piece::CAR_WAGON, piece::WHEEL_DISC, 1949, 1976, .33, .84},
		{piece::CAR_FINS, piece::WHEEL_DISC, 1956, 1978, .33, .87}, {piece::CAR_VAN, piece::WHEEL_DISC, 1961, 1996, .33, .84}, {piece::CAR_BOXY, piece::WHEEL_CAR, 1974, 2006, .33, .84}, {piece::CAR_MODERN, piece::WHEEL_CAR, 1998, 2045, .33, .895},
		{piece::CAR_TALL, piece::WHEEL_CAR, 2003, 2052, .33, .89}, {piece::CAR_CITY, piece::WHEEL_CAR, 2011, 1 << 30, .33, .87}, {piece::CAR_PARCEL, piece::WHEEL_CAR, 2013, 1 << 30, .33, .89}, {piece::CAR_POD, piece::WHEEL_CAR, 2034, 1 << 30, .33, .88},
	};
	static constexpr Kind toys[] = {{piece::CAR_TIN, piece::TOY_WHEEL, 0, 0, .34, .82}, {piece::CAR_BRICKS, piece::TOY_WHEEL, 0, 0, .34, .78}, {piece::CAR_BUBBLE, piece::TOY_WHEEL, 0, 0, .34, .80}};
	static constexpr uint32_t colours[] = {0xC23B2E, 0x2F6FA8, 0x3E8E6A, 0xE8B23A, 0xEFE6D2, 0x7DB9C9, 0xD9774A, 0x55606A, 0x8A3B52, 0x9FBF8A, 0x2C3E57, 0xE59AA4};
	int there[std::size(kinds)], n = 0;
	for (size_t i = 0; i < std::size(kinds); i++) if (year >= kinds[i].from && year <= kinds[i].until) there[n++] = static_cast<int>(i);
	const Kind &kind = toy ? toys[look % std::size(toys)] : kinds[there[look % n]];
	const V3 paint = Rgb(colours[look / 8 % std::size(colours)]);
	const Frame f = CarFrame(holds);
	out.push_back({kind.body, f, 1, paint, {1, 1, 1}});
	const double steer = Steer(f, holds[0], holds[1]);
	for (int axle = 0; axle < 2; axle++) for (double k : {1.0, -1.0}) {
		Frame at = f.Moved({-CAR_HOLDS[axle + 1], k * (kind.y + .03 - .24 * kind.radius), kind.radius});
		if (axle == 0) at = at.Turned(steer);
		out.push_back({kind.wheel, at.Tipped(std::fmod(travelled / kind.radius, 2 * Pi)), kind.radius * 2, kind.wheel == piece::WHEEL_SPOKES || toy ? paint : WHITE, {1, 1, 1}});
	}
}

std::vector<RoadMark> CarMarksOf()
{
	std::vector<RoadMark> out;
	for (double k : {1.0, -1.0}) { out.push_back({Mark::Front, {-.08, k * .60, .68}, {1, 0, -.08}, .08, 0}); out.push_back({Mark::Rear, {-4.48, k * .66, .70}, {-1, 0, 0}, .05, 0}); }
	return out;
}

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
	} else if (which == 4) {
		put(art(Road::Hazel, red), 2.6, 9, .3); put(art(Road::Linden, green, 1), -1.5, 13, .3); put(load(Road::Oak, blue, Goods::Crates, 0xE0A030, 1), -5.3, 15, .3);
	} else if (which == 5) {
		put(art(Road::SilverBirch, green, 1), 2.6, 14, .3); put(art(Road::Maple, red), -1.5, 14, .3);
	} else if (which == 6) {
		const struct { int look, year; double lane, front; } cars[] = {{16, 1910, 2.6, 7}, {24, 1930, 2.6, 1}, {9, 1940, -1.5, 9.5}, {1, 1955, -1.5, 3.5}, {40, 1965, -5.3, 12}, {74, 1972, -5.3, 6}, {33, 1990, -1.5, -2.5}, {64, 2020, 2.6, -5}};
		for (const auto &c : cars) { std::vector<V3> holds; for (double h : CAR_HOLDS) holds.push_back(road(c.lane, c.front - h)); PoseCar(static_cast<uint8_t>(c.look), c.year, holds, .3, out); }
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
