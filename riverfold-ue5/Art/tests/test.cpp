// Riverfold: checks the pieces and the rules that place them.
#include "rvart/board.h"
#include "rvart/wall.h"
#include "rvart/face.h"
#include "rvart/bar.h"
#include "rvart/choice.h"
#include "rvart/panel.h"
#include "rvart/icon.h"
#include "rvart/night.h"
#include "rvart/place.h"
#include "rvart/puff.h"
#include "rvart/trouble.h"
#include "rvart/head.h"
#include "rvart/town.h"
#include "rvart/adobe.h"
#include "rvart/local.h"
#include "rvart/yard.h"
#include "rvart/far.h"
#include "rvart/canal.h"
#include "rvart/harbour.h"
#include "rvart/airport.h"
#include "rvart/ship.h"
#include "rvart/line.h"
#include "rvart/station.h"
#include "rvart/road.h"
#include "rvart/roadside.h"
#include "rvart/train.h"
#include "rvart/way.h"
#include "rvart/landmark.h"
#include "rvart/seat.h"
#include "../src/cab_plan.h"
#include "rvart/leaf.h"
#include "rvart/life.h"
#include "rvart/soft.h"
#include "rvart/shore.h"
#include "rvart/nature.h"
#include "rvart/fence.h"
#include "rvart/nook.h"
#include "rvart/feast.h"
#include "rvart/great.h"
#include "rvart/wait.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <map>
#include <set>

using namespace rv::art;

static int failed = 0;
#define CHECK(ok, ...) do { if (!(ok)) { failed++; std::printf("FAILED line %d: ", __LINE__); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)

static bool Finite(V3 v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }

static std::vector<size_t> sizes;

static void Pieces()
{
	std::set<std::string> names;
	std::map<std::array<double, 5>, std::string> shapes; // Two pieces that are the same mean that one is made by the wrong maker.
	size_t all = 0;
	for (int i = 0; i < piece::COUNT; i++) {
		const Shape s = MakePiece(i);
		const std::string name = PieceAt(i).name;
		CHECK(names.insert(name).second, "%s is there twice", name.c_str());
		CHECK(s.triangles.size() > (i == piece::ADOBE_BLANK ? 1 : i >= piece::DRESS_BLIND ? 5 : 20) && s.triangles.size() < 300000, "%s has %zu triangles", name.c_str(), s.triangles.size());
		int bad = 0, away = 0, colour = 0;
		double paints = 0;
		V3 low{1e9, 1e9, 1e9}, high{-1e9, -1e9, -1e9};
		for (const Triangle &t : s.triangles) {
			const V3 face = Norm(Cross(t.p[1] - t.p[0], t.p[2] - t.p[0]));
			for (int k = 0; k < 3; k++) {
				bad += !Finite(t.p[k]) || !Finite(t.n[k]) || std::abs(Len(t.n[k]) - 1) > 1e-6;
				away += t.paint.surface != Surface::Leaf && Dot(face, t.n[k]) < -.05;
				low = {std::min(low.x, t.p[k].x), std::min(low.y, t.p[k].y), std::min(low.z, t.p[k].z)};
				high = {std::max(high.x, t.p[k].x), std::max(high.y, t.p[k].y), std::max(high.z, t.p[k].z)};
			}
			const V3 c = t.paint.rgb;
			paints += c.x + 2 * c.y;
			colour += c.x < 0 || c.y < 0 || c.z < 0 || c.x > 1.35 || c.y > 1.35 || c.z > 1.35;
		}
		CHECK(bad == 0, "%s has %d corners that are not sound", name.c_str(), bad);
		CHECK(away == 0, "%s has %d corners that are lit from the wrong side", name.c_str(), away);
		CHECK(colour == 0, "%s has %d wrong colours", name.c_str(), colour);
		CHECK(i < piece::WINDOW || i == piece::COOLER || i == piece::HEADFRAME || i == piece::HEAP || i == piece::FURNACE || i == piece::TOWER_JIB || i == piece::BANK_FRONT || i == piece::TOWN_TANK || i == piece::BREEZE_BODY || i == piece::TOY_MILL || i == piece::TOWN_SPIRE || i == piece::LIGHT_MAST || i == piece::MARKET_FRONT || i == piece::MARKET_ROOF || i == piece::TOY_TOWER || i == piece::COACH || i == piece::LANTERN || i == piece::GRANITE || i == piece::COMET || i == piece::TUNDRA || i == piece::BREEZE || i == piece::THISTLE || i == piece::LARKSPUR || i == piece::LONG_FLAT || i == piece::SLIDING_VAN || i == piece::STRAW_CAR || i == piece::PANORAMA || i == piece::SWIFT_COACH || i == piece::BADGER || i >= piece::AQUEDUCT_ARCH || (high.z - low.z < 16 && high.x - low.x < 16), "%s is too large", name.c_str());
		const auto [same, fresh] = shapes.insert({{static_cast<double>(s.triangles.size()), low.x + high.x, low.y + high.y, high.z, paints}, name});
		CHECK(fresh || name.ends_with("_Coupling") || name.ends_with("_Left") || i == piece::TALL_FOOT, "%s is the same as %s", name.c_str(), same->second.c_str());
		std::printf("%-24s %7zu triangles\n", name.c_str(), s.triangles.size());
		sizes.push_back(s.triangles.size());
		all += s.triangles.size();
	}
	std::printf("All %d pieces: %zu triangles\n", static_cast<int>(piece::COUNT), all);
}

/** Two faces in one place that look the same way flicker, or show the wrong one. */
static void NoDoubles()
{
	for (int i = 0; i < piece::COUNT; i++) {
		if (PieceAt(i).leaves || (i >= piece::OAK && i < piece::BRICK_BLANK)) continue;
		std::map<std::array<long, 9>, int> seen;
		int twice = 0;
		for (const Triangle &t : MakePiece(i).triangles) {
			std::array<std::array<long, 3>, 3> c;
			for (int k = 0; k < 3; k++) c[k] = {std::lround(t.p[k].x * 2000), std::lround(t.p[k].y * 2000), std::lround(t.p[k].z * 2000)};
			std::sort(c.begin(), c.end());
			twice += seen[{c[0][0], c[0][1], c[0][2], c[1][0], c[1][1], c[1][2], c[2][0], c[2][1], c[2][2]}]++ > 0;
		}
		CHECK(twice == 0, "%s has %d double faces", PieceAt(i).name.c_str(), twice);
	}
}

static void Rules()
{
	std::set<std::vector<double>> looks;
	for (int body = 0; body < BODIES; body++) {
		const Plan &plan = PlanOf(static_cast<Body>(body));
		for (int seed = 0; seed < 60; seed++) {
			Site site;
			site.body = static_cast<Body>(body);
			site.seed = seed * 977 + 5;
			site.right = seed % 3 == 0;
			site.left = seed % 4 == 0;
			const double steep = (seed % 7) * .05, way = seed;
			site.ground = [=](double x, double y) { return steep * (x * std::cos(way) + y * std::sin(way)); };
			const std::vector<Placement> a = BuildHouse(site), b = BuildHouse(site);
			CHECK(a.size() == b.size(), "a house is not the same the second time");
			std::vector<double> look;
			int openings = 0;
			double floor = 1e9;
			for (size_t i = 0; i < a.size(); i++) {
				const Placement &p = a[i];
				CHECK(p.piece == b[i].piece && Len(p.frame.o - b[i].frame.o) == 0, "a piece is not the same the second time");
				CHECK(p.piece >= 0 && p.piece < piece::COUNT && p.scale > .3 && p.scale < 2, "wrong piece or size");
				CHECK(std::abs(Dot(p.frame.x, p.frame.y)) + std::abs(Dot(p.frame.x, p.frame.z)) < 1e-9 && Dot(Cross(p.frame.x, p.frame.y), p.frame.z) > .999, "axes are not square");
				openings += (p.piece >= piece::WINDOW && p.piece < piece::DOOR + DOORS) || (p.piece >= piece::ARCH_WINDOW && p.piece <= piece::WIDE_WINDOW);
				if (p.piece >= piece::FEET && p.piece < piece::WINDOW) floor = p.frame.o.z;
				look.push_back(p.piece + p.tint.x + p.tint.y * 7);
			}
			int wanted = 0;
			for (const Slot &s : plan.slots) wanted += OpeningSize(s.kind).z > 0;
			CHECK(openings == wanted, "%d openings filled of %d", openings, wanted);
			/* No edge floats: the foot is 3 m deep. */
			for (const Volume &v : plan.volumes) for (double x : {v.x0, v.x1}) for (double y : {v.y0, v.y1}) CHECK(floor - 3 < site.ground(x, y) && floor + .1 > std::min(site.ground(x, y), floor), "the foot does not reach the ground");
			looks.insert(look);
		}
	}
	CHECK(looks.size() >= BODIES * 60 - 6, "only %zu different houses of %d", looks.size(), BODIES * 60);
}

static void Street()
{
	size_t triangles = 0, parts = 0;
	const std::vector<Placement> all = SampleStreet(10, 7);
	for (const Placement &p : all) { triangles += sizes[p.piece]; parts++; }
	std::printf("Street of 20 houses: %zu instances, %zu triangles when all are drawn in full\n", parts, triangles);
	CHECK(parts > 400, "the street is empty");
}

/** 0 is the old look, and 1 to 5 the varied one: mild, north, desert, jungle and toy world. */
template <class T> static void Vary(T &art, int c)
{
	constexpr Clime ALL[] = {Clime::Mild, Clime::Mild, Clime::Cold, Clime::Hot, Clime::Hot, Clime::Toy};
	art.varied = c > 0; art.clime = ALL[c]; art.dry = c != 4;
}
/** Everything of a list in one number, to see whether two are the same. */
static double SumOf(const std::vector<Placement> &all) { double sum = 0; for (const Placement &p : all) sum = sum * .97 + p.piece + p.frame.o.x + p.frame.o.y * 3 + p.tint.x * 7 + p.stretch.y; return sum; }

static void Platforms()
{
	CHECK(std::abs(EdgeDistance(1e9) - 1.58) < 1e-3 && std::abs(EdgeDistance(300) - 1.665) < 1e-3, "the edge of a platform lies in the wrong place");
	std::set<int> covers;
	for (int seed = 0; seed < 240; seed++) {
		PlatformSite site;
		Vary(site, seed / 40); site.station = seed;
		site.length = 40 + seed % 40 * 7;
		site.width = seed % 2 == 0 ? 4 : 7;
		site.left = seed % 3 == 0;
		site.seed = seed;
		site.canopy = (seed % 5) * .25;
		if (seed % 4 == 1 && site.length > 60) site.stairs = {site.length * .6};
		const double radius = seed % 3 == 1 ? 300 : 1e6;
		site.along = [=](double s) { Frame f; f.o = {radius * std::cos(s / radius) - radius, radius * std::sin(s / radius), 1}; return f.Turned(s / radius); };
		const std::vector<Placement> all = BuildPlatform(site), again = BuildPlatform(site);
		CHECK(all.size() == again.size() && all.size() > site.length * .6, "a platform is not the same the second time, or empty");
		std::vector<std::pair<double, int>> stands;
		int posts = 0, bays = 0, ends = 0;
		for (const Placement &p : all) {
			const double s = std::atan2(p.frame.o.y, p.frame.o.x + radius) * radius, x = Len({p.frame.o.x + radius, p.frame.o.y, 0}) - radius;
			CHECK(std::abs(x) < site.width / 2 + 1e-6 && s > 0 && s < site.length, "%s stands beside the platform", PieceAt(p.piece).name.c_str());
			posts += p.piece == piece::CANOPY_POSTS || p.piece == piece::CANOPY_SLIM_POSTS;
			const bool cover = p.piece == piece::CANOPY || p.piece == piece::CANOPY_SLIM || (p.piece >= piece::CANOPY_TILE && p.piece <= piece::CANOPY_SLIM_CLOTH);
			bays += cover;
			if (cover) covers.insert(p.piece);
			ends += p.piece == piece::CANOPY_END || p.piece == piece::CANOPY_SLIM_END;
			if (p.piece > piece::CANOPY_SLIM_POSTS && !cover && p.piece != piece::HAND_HOUR && p.piece != piece::HAND_MINUTE && !IsStairs(p.piece)) stands.push_back({s, p.piece});
			for (double from : site.stairs) CHECK(p.piece <= piece::CANOPY_SLIM_POSTS || cover || IsStairs(p.piece) || s < from - .5 || s > from + STAIRS_LENGTH, "%s stands in the stairs", PieceAt(p.piece).name.c_str());
		}
		CHECK(ends % 2 == 0 && posts == bays + ends / 2, "a roof is not closed, or has no posts");
		std::sort(stands.begin(), stands.end());
		for (size_t i = 1; i < stands.size(); i++) CHECK(stands[i].first - stands[i - 1].first > .8, "%s and %s stand in each other", PieceAt(stands[i].second).name.c_str(), PieceAt(stands[i - 1].second).name.c_str());
		const Shape body = PlatformBody(site);
		int bad = 0;
		for (const Triangle &t : body.triangles) for (int k = 0; k < 3; k++) bad += !Finite(t.p[k]) || t.p[k].z > 1.02;
		CHECK(bad == 0 && body.triangles.size() > 100, "the body of a platform is not sound");
	}
	CHECK(covers.size() == 2 * CANOPY_LOOKS, "only %zu roofs over platforms", covers.size());
}

static void Trees()
{
	for (int kind = 0; kind < static_cast<int>(Wild::End); kind++) for (int k = 0; k < 16; k++) {
		const int i = TreePiece(static_cast<Wild>(kind), k % 2 != 0, k / 2 % 2 != 0, k / 4);
		CHECK(i >= 0 && i < piece::COUNT && (PieceAt(i).name.starts_with("Tree_") || PieceAt(i).name.starts_with("Plant_")), "kind %d has no tree", kind);
	}
}

/** A farm animal must never be a body alone: until 48 a cow on village greens was a white lump without a head. */
static void Whole(const Mover &m)
{
	const int body = m.part.piece, head = body == piece::SHEEP ? piece::SHEEP_HEAD : body == piece::COW ? piece::COW_HEAD : -1;
	CHECK(body != piece::COW_LYING, "a cow lies there as if it had fallen");
	for (double t : {0.0, 8.0, 1e6}) {
		std::vector<Placement> out, none;
		std::vector<Deer> pack;
		PoseStock(m, t, out); PoseStock(m, t, none, &pack);
		CHECK(out.size() == (head == piece::COW_HEAD ? 3u : head >= 0 ? 2u : 1u) && out[0].piece == body && (head < 0 || out[1].piece == head) && (head != piece::COW_HEAD || out[2].piece == piece::COW_TAIL), "%s without its head or tail", PieceAt(body).name.c_str());
		for (const Placement &p : out) CHECK(Finite(p.frame.o) && Len(p.frame.o - m.part.frame.o) < 1.8 && p.tint.z < .999 && std::abs(Dot(p.frame.x, p.frame.z)) < 1e-9, "%s has lost a part, or has no coat", PieceAt(body).name.c_str());
		CHECK(none.empty() && pack.size() == 1 && Len(pack[0].at.o - m.part.frame.o) < .15 && pack[0].beast >= Beast::Cow && pack[0].graze >= 0 && pack[0].graze <= 1 && pack[0].lies == 0, "%s of the pack stands wrong", PieceAt(body).name.c_str());
	}
}

static void Industries()
{
	struct Size { Part kind; int count; double width, depth, height; };
	/* Sizes that the rules ask for. */
	const std::vector<Size> all[] = {
		{{Part::Headframe, 1, 9, 9, 24}, {Part::Hall, 1, 26, 14, 10}, {Part::Heap, 2, 18, 18, 7}, {Part::Belt, 1, 24, 3, 9}, {Part::Shed, 2, 10, 7, 5}, {Part::Chimney, 1, 4, 4, 26}},
		{{Part::Hall, 1, 46, 24, 22}, {Part::Chimney, 2, 6, 6, 60}, {Part::Cooler, 1, 28, 28, 42}, {Part::Heap, 1, 24, 18, 7}, {Part::Belt, 1, 28, 3, 12}, {Part::Office, 1, 14, 9, 8}},
		{{Part::Barn, 2, 22, 12, 9}, {Part::Office, 1, 12, 9, 7}, {Part::Silo, 2, 6, 6, 13}, {Part::Yard, 1, 18, 14, 0}, {Part::Shed, 1, 10, 7, 4}},
		{{Part::Hall, 1, 26, 15, 17}, {Part::Silo, 3, 7, 7, 18}, {Part::Chimney, 1, 4, 4, 24}, {Part::Shed, 1, 12, 8, 5}, {Part::Yard, 1, 14, 10, 0}},
		{{Part::Headframe, 1, 9, 9, 20}, {Part::Hall, 1, 24, 16, 11}, {Part::Heap, 2, 20, 16, 6}, {Part::Crane, 1, 6, 6, 18}, {Part::Shed, 2, 9, 7, 5}},
		{{Part::Yard, 1, 44, 36, 0}, {Part::Crane, 1, 6, 6, 16}, {Part::Belt, 1, 26, 3, 8}, {Part::Heap, 2, 14, 14, 6}, {Part::Shed, 1, 10, 7, 5}},
		{{Part::Shed, 2, 12, 8, 5}, {Part::Yard, 1, 24, 16, 0}, {Part::Heap, 2, 12, 6, 3}, {Part::Crane, 1, 5, 5, 9}},
		{{Part::Hall, 1, 32, 16, 9}, {Part::Yard, 1, 24, 18, 0}, {Part::Heap, 2, 12, 6, 3}, {Part::Chimney, 1, 3, 3, 18}, {Part::Shed, 1, 10, 7, 5}},
		{{Part::Pump, 4, 9, 4, 8}, {Part::Tank, 4, 18, 18, 12}, {Part::Tank, 2, 12, 12, 9}, {Part::Shed, 1, 10, 7, 5}, {Part::Tower, 3, 7, 7, 34}, {Part::Chimney, 1, 4, 4, 48}, {Part::Hall, 1, 26, 14, 9}, {Part::Office, 1, 14, 9, 8}},
		{{Part::Hall, 2, 52, 24, 18}, {Part::Tower, 1, 14, 14, 36}, {Part::Chimney, 2, 5, 5, 44}, {Part::Heap, 2, 20, 14, 6}, {Part::Crane, 1, 8, 8, 22}, {Part::Office, 1, 14, 9, 8}, {Part::Hall, 1, 42, 22, 15}},
		{{Part::Hall, 2, 44, 24, 13}, {Part::Hall, 2, 34, 20, 11}, {Part::Chimney, 2, 4, 4, 32}, {Part::Office, 1, 18, 10, 11}, {Part::Yard, 1, 22, 16, 0}, {Part::Crane, 1, 6, 6, 12}},
		{{Part::Hall, 2, 34, 18, 10}, {Part::Chimney, 1, 4, 4, 22}, {Part::Tank, 1, 8, 8, 10}, {Part::Office, 1, 12, 9, 7}, {Part::Yard, 1, 18, 14, 0}},
		{{Part::Crane, 2, 10, 10, 30}, {Part::Hall, 1, 40, 18, 11}, {Part::Yard, 1, 36, 20, 0}, {Part::Silo, 2, 8, 8, 20}, {Part::Office, 1, 12, 9, 9}},
		{{Part::Yard, 1, 34, 24, 0}, {Part::Crane, 1, 7, 7, 26}, {Part::Shed, 2, 14, 9, 6}, {Part::Heap, 2, 10, 10, 4}, {Part::Office, 1, 10, 8, 6}},
		{{Part::Office, 1, 20, 16, 16}},
		{{Part::Hall, 2, 40, 18, 12}, {Part::Hall, 1, 38, 20, 11}, {Part::Office, 1, 18, 10, 13}, {Part::Chimney, 1, 5, 5, 36}, {Part::Chimney, 1, 4, 4, 20}, {Part::Tank, 2, 9, 9, 9}, {Part::Heap, 2, 14, 7, 4}, {Part::Office, 1, 12, 9, 7}, {Part::Yard, 1, 14, 12, 0}},
		{{Part::Headframe, 1, 8, 8, 16}, {Part::Hall, 1, 18, 12, 8}, {Part::Pond, 1, 16, 11, 0}, {Part::Pond, 1, 14, 10, 0}, {Part::Heap, 1, 13, 12, 5}, {Part::Tower, 1, 5, 5, 11}},
		{{Part::Shed, 2, 16, 10, 6}, {Part::Office, 1, 12, 9, 6}, {Part::Yard, 1, 16, 12, 0}, {Part::Tank, 1, 5, 5, 7}},
		{{Part::Shed, 3, 15, 9, 6}, {Part::Tank, 1, 6, 6, 6}, {Part::Yard, 1, 16, 12, 0}},
		{{Part::Pump, 2, 6, 5, 6}, {Part::Tank, 1, 10, 10, 7}, {Part::Shed, 1, 9, 7, 4}, {Part::Tower, 1, 11, 11, 24}},
		{{Part::Shed, 3, 11, 8, 6}, {Part::Yard, 1, 20, 12, 0}, {Part::Crane, 1, 4, 4, 8}},
		{{Part::Headframe, 1, 9, 9, 15}, {Part::Heap, 3, 14, 13, 7}, {Part::Shed, 2, 9, 7, 6}, {Part::Belt, 1, 20, 3, 8}},
		{{Part::Barn, 2, 18, 11, 9}, {Part::Heap, 2, 9, 9, 7}, {Part::Windmill, 1, 8, 8, 16}},
		{{Part::Pond, 3, 12, 11, 0}, {Part::Pump, 2, 6, 5, 7}, {Part::Tank, 2, 8, 8, 8}},
		{{Part::Shed, 2, 11, 8, 7}, {Part::Tower, 1, 6, 6, 14}, {Part::Yard, 1, 14, 12, 0}},
		{{Part::Hall, 1, 32, 18, 12}, {Part::Tower, 1, 8, 8, 24}, {Part::Windmill, 1, 7, 7, 18}, {Part::Yard, 1, 18, 14, 0}},
		{{Part::Hall, 2, 28, 17, 13}, {Part::Chimney, 1, 5, 5, 22}, {Part::Office, 1, 12, 10, 10}},
		{{Part::Hall, 1, 26, 16, 11}, {Part::Tank, 2, 9, 9, 12}, {Part::Chimney, 2, 4, 4, 17}},
		{{Part::Windmill, 1, 14, 14, 38}, {Part::Yard, 1, 18, 14, 0}, {Part::Shed, 1, 9, 7, 6}},
	};
	size_t plain = 0, rich = 0; std::set<double> sums; int animals = 0;
	for (int style = 0; style < static_cast<int>(Style::End); style++) for (int c = 0; c < 6; c++) for (int seed = 0; seed < (c == 0 ? 40 : 20); seed++) {
		Random r(seed * 31 + style);
		WorksArt w;
		Vary(w, c);
		w.style = static_cast<Style>(style);
		w.seed = seed;
		double x = 0;
		for (const Size &q : all[style]) for (int n = 0; n < q.count; n++) {
			const double more = r.In(.9, 1.1), z = r.Around(1), turn = r.In(0, 6);
			w.parts.push_back({q.kind, {x, 0, z}, turn, q.width, q.depth, q.height * more}); if (seed >= 10) w.parts.back().year = 1910 + seed * 5;
			x += 60;
		}
		const WorksLook a = BuildWorks(w), b = BuildWorks(w);
		CHECK(a.still.size() == b.still.size() && a.moving.size() == b.moving.size() && a.marks.size() == b.marks.size(), "an industry is not the same the second time");
		CHECK((!a.moving.empty() || w.style == Style::Bank) && !a.marks.empty(), "an industry has nothing that moves, or no lamps (%d, %d: %zu and %zu)", style, c, a.moving.size(), a.marks.size());
		CHECK(SumOf(a.still) == SumOf(b.still), "an industry is not the same the second time");
		if (seed < 20 && c < 2) { (c == 0 ? plain : rich) += a.still.size() + a.moving.size(); if (c == 1) sums.insert(SumOf(a.still)); }
		for (const Mover &m : a.moving) if (IsStock(m.part.piece)) { animals++; CHECK(m.least > 0, "an animal stands on a farm without transport"); Whole(m); }
		for (const Placement &w : a.still) if (w.piece == piece::WIND_PUMP) for (const Placement &e : a.still) if (e.piece == piece::FENCE) {
			const V3 d = w.frame.o - e.frame.o;
			CHECK(Len(V3{d.x, d.y, 0} - e.frame.y * std::clamp(Dot(d, e.frame.y), -1.5, 1.5)) > 2.5, "a leg of a wind pump stands in the fence");
		}
		int smoke = 0;
		size_t triangles = 0;
		for (const Mark &m : a.marks) smoke += m.kind == Mark::Kind::Smoke;
		CHECK(smoke > 0 || w.style == Style::Oil || std::none_of(w.parts.begin(), w.parts.end(), [](const WorksPart &q) { return q.kind == Part::Chimney; }), "an industry has no place for smoke");
		std::vector<int> found(w.parts.size());
		auto check = [&](const Placement &p) {
			triangles += sizes[p.piece];
			CHECK(p.scale > (c > 0 ? .35 : .5) && p.scale < 1.6 && ((p.piece >= piece::ADOBE_BLANK && p.piece <= piece::ADOBE_POST) || p.piece == piece::ADOBE_GATE || p.piece == piece::MUD_WALL || p.piece == piece::VAULT || p.piece == piece::MODERN_CORNER || p.piece == piece::MODERN_EDGE || (std::min({p.stretch.x, p.stretch.y, p.stretch.z}) > .45 && std::max({p.stretch.x, p.stretch.y, p.stretch.z}) < (c > 0 ? 2.1 : 1.7))), "%s has the wrong size: %.2f, %.2f %.2f %.2f", PieceAt(p.piece).name.c_str(), p.scale, p.stretch.x, p.stretch.y, p.stretch.z);
			CHECK(std::abs(Dot(p.frame.x, p.frame.y)) + std::abs(Dot(p.frame.x, p.frame.z)) < 1e-9 && Dot(Cross(p.frame.x, p.frame.y), p.frame.z) > .999, "axes are not square");
			/* Everything stays close to its own part, and on its height. */
			const size_t i = static_cast<size_t>(std::clamp(std::lround(p.frame.o.x / 60), 0L, static_cast<long>(w.parts.size()) - 1));
			found[i]++;
			const V3 d = p.frame.o - w.parts[i].at;
			CHECK(d.z > -1.61 && d.z < w.parts[i].height + 9.5, "%s stands at the wrong height", PieceAt(p.piece).name.c_str());
		};
		for (const Placement &p : a.still) check(p);
		for (const Mover &m : a.moving) {
			check(m.part);
			for (double run : {0.0, 7.3, 1e5}) CHECK(Finite(MovedAt(m, run).o) && Len(MovedAt(m, run).o - m.part.frame.o) <= m.range + 1e-6, "%s runs away", PieceAt(m.part.piece).name.c_str());
		}
		for (size_t i = 0; i < found.size(); i++) CHECK(found[i] > 0, "part %zu has no pieces", i);
		if (seed == 0 && c == 0) std::printf("Industry %d in Works: %zu still and %zu moving instances, %zu triangles when all are drawn in full\n", style, a.still.size(), a.moving.size(), triangles);
	}
	std::printf("Industries: %zu pieces in the old look, %zu in the varied one, %d animals\n", plain, rich, animals);
	CHECK(rich < plain * 1.15, "varied industries have too many pieces");
	CHECK(sums.size() == 20 * static_cast<size_t>(Style::End) && animals > 50, "only %zu varied industries differ", sums.size());
	FieldArt field;
	const V3 corners[] = {{-46, -34, 0}, {40, -38, 0}, {50, 30, 0}, {-41, 36, 0}};
	for (int k = 0; k < 4; k++) field.corner[k] = corners[k];
	field.ground = [](double x, double y) { return x * .05 + std::sin(y * .1); };
	for (int crop = 0; crop < 5; crop++) {
		field.crop = static_cast<Crop>(crop);
		const std::vector<Placement> all_crops = BuildField(field);
		CHECK(all_crops.size() > 200 && all_crops.size() < 1000, "a field has %zu pieces", all_crops.size());
		for (const Placement &p : all_crops) CHECK(std::abs(p.frame.o.z - field.ground(p.frame.o.x, p.frame.o.y)) < .1, "a crop floats");
	}
	{ double hedge = 0; for (const Placement &p : BuildHedges(field)) { hedge += p.piece == piece::HEDGE_LONG ? 6 : p.piece == piece::HEDGE ? 1.5 : 0; CHECK(std::abs(p.frame.o.z - field.ground(p.frame.o.x, p.frame.o.y)) < .15 && Dot(Cross(p.frame.x, p.frame.y), p.frame.z) > .999, "a hedge floats"); } CHECK(hedge > 280, "a field has only %.0f m of hedge", hedge); }
}

/** Any part in any industry and any size, and an industry that grows keeps what it has. */
static void GrowingWorks()
{
	struct Size { Part kind; double width, depth, height; };
	constexpr Size sizes[] = {{Part::Hall, 30, 16, 11}, {Part::Shed, 11, 8, 5.5}, {Part::Office, 14, 10, 8}, {Part::Barn, 20, 12, 9}, {Part::Silo, 7, 7, 15}, {Part::Tank, 12, 12, 9}, {Part::Chimney, 5, 5, 34}, {Part::Cooler, 28, 28, 42}, {Part::Headframe, 9, 9, 20},
		{Part::Pump, 9, 4, 8}, {Part::Crane, 7, 7, 18}, {Part::Belt, 24, 3, 8}, {Part::Windmill, 8, 8, 16}, {Part::Tower, 8, 8, 26}, {Part::Yard, 24, 16, 0}, {Part::Heap, 16, 14, 6}, {Part::Pond, 14, 10, 0}};
	constexpr double SCALES[][2] = {{1, 1}, {.7, .7}, {1.6, .8}, {.75, 1.5}, {2, 1.6}};
	size_t most = 0;
	for (int style = 0; style < static_cast<int>(Style::End); style++) for (int c = 0; c < 6; c++) for (size_t kind = 0; kind < std::size(sizes); kind++) {
		const Size &q = sizes[kind]; const double *scale = SCALES[(style + c + kind) % 5];
		const bool round = q.width == q.depth;
		WorksArt w;
		Vary(w, c);
		w.style = static_cast<Style>(style); w.seed = style * 37 + kind; w.year = c % 2 ? 1920 : 1980;
		w.parts = {{Part::Hall, {-20, 14, 0}, 0, 26, 14, 10}, {Part::Shed, {14, 16, 0}, Pi / 2, 10, 7, 5}, {Part::Yard, {-4, -14, 0}, 0, 18, 14, 0}};
		const WorksLook old = BuildWorks(w);
		WorksPart part{q.kind, {70, 0, .4}, kind * .7, q.width * scale[0], q.depth * (round ? scale[0] : scale[1]), q.height * (kind % 2 ? 1.15 : .85)};
		part.later = true; part.year = 1940 + (style + static_cast<int>(kind)) % 3 * 30;
		w.parts.push_back(part);
		for (double built : {0.0, .2, .3, .4, .5, .6, .7, .8, .95, 1.0}) {
			w.parts.back().built = built;
			const WorksLook a = BuildWorks(w), b = BuildWorks(w);
			CHECK(SumOf(a.still) == SumOf(b.still) && a.moving.size() == b.moving.size(), "an industry that grows is not the same the second time");
			/* All in the same order, without what stood in the way. Lamps may move. */
			size_t kept = 0, gone = 0;
			for (const Placement &p : old.still) {
				if (kept < a.still.size() && a.still[kept].piece == p.piece && Len(a.still[kept].frame.o - p.frame.o) < 1e-9) { kept++; continue; }
				if (p.piece != piece::STREET_LAMP && Len(V3{p.frame.o.x - 70, p.frame.o.y, 0}) > std::hypot(part.width, part.depth) / 2 + 1.2) gone++;
			}
			CHECK(gone == 0, "what stood there changed when a %zu was built (style %d, %zu of %zu)", kind, style, gone, old.still.size());
			int found = 0;
			auto check = [&](const Placement &p) {
				CHECK(p.piece >= 0 && p.piece < piece::COUNT && Finite(p.frame.o) && p.scale > 0 && std::min({p.stretch.x, p.stretch.y, p.stretch.z}) > .02, "%s is not sound (kind %zu, style %d, built %.1f: %.2f %.2f %.2f, scale %.2f)", PieceAt(p.piece).name.c_str(), kind, style, built, p.stretch.x, p.stretch.y, p.stretch.z, p.scale);
				CHECK(std::abs(Dot(p.frame.x, p.frame.y)) + std::abs(Dot(p.frame.x, p.frame.z)) < 1e-9 && Dot(Cross(p.frame.x, p.frame.y), p.frame.z) > .999, "axes are not square");
				const V3 d = p.frame.o - part.at; const double x = std::abs(Dot(d, V3{std::cos(part.turn), std::sin(part.turn), 0})), y = std::abs(Dot(d, V3{-std::sin(part.turn), std::cos(part.turn), 0}));
				if (Len({d.x, d.y, 0}) > 45 || p.piece == piece::RAILS) return; // Rails lead away from a shaft.
				found++;
				CHECK(x < part.width / 2 + 17 && y < part.depth / 2 + 9 && d.z > -1.7 && d.z < std::max(part.height, 3.0) + 14, "%s stands far from its part (kind %zu, style %d, built %.1f: %.1f %.1f %.1f)", PieceAt(p.piece).name.c_str(), kind, style, built, x - part.width / 2, y - part.depth / 2, d.z);
			};
			for (size_t i = kept; i < a.still.size(); i++) check(a.still[i]);
			for (const Mover &m : a.moving) check(m.part);
			CHECK(found > 0, "a new part shows nothing (kind %zu, style %d, built %.1f)", kind, style, built);
			most = std::max(most, a.still.size() - std::min(a.still.size(), old.still.size()));
		}
	}
	CHECK(WorksStage(0) == 0 && WorksStage(.999) == 8 && WorksStage(1) == 9, "wrong steps");
	std::printf("Growing industries: at most %zu pieces for a new part\n", most);
}

struct Rods { int rod, piston; double length, radius, crank, low, high; }; // The cross heads stay between their bars.

static void Trains()
{
	for (int kind = 0; kind < static_cast<int>(Car::End); kind++) {
		const CarSize size = SizeOf(static_cast<Car>(kind));
		CHECK(size.length <= 20 && size.pivot * 2 <= 14, "vehicle %d is longer than what platforms are made for", kind);
		size_t count = 0;
		for (int k = 0; k < 60; k++) {
			CarArt car;
			car.car = static_cast<Car>(kind);
			car.fill = k % 5 * .25;
			car.toy = true; // Only adds to what is there in other worlds.
			car.turned = k % 2 != 0;
			const double radius = k <= 1 ? 1e7 : 150, travelled = k * .173 - 4;
			auto track = [=](double s) { const double a = s / radius; Frame f; f.o = {radius * std::sin(a), radius - radius * std::cos(a), 0}; return f.Turned(a); };
			const Frame front = track(size.pivot), back = track(-size.pivot), body = BodyOf(car, front, back);
			std::vector<Placement> all;
			PoseCar(car, front, back, travelled, all);
			CHECK(count == 0 || count == all.size(), "the number of pieces changes");
			count = all.size();
			V3 pin, wheel;
			const Rods *rods = nullptr;
			double half = 0, below = 0, reach = 0, low = 1e9;
			for (const Placement &p : all) {
				if (p.piece < 0) { CHECK(car.fill == 0 || (car.car != Car::Coal && car.car != Car::Grain && car.car != Car::Hopper && car.car != Car::ButtonTub && car.car != Car::BigButtonTub && car.car != Car::QuickHopper), "a load is missing"); continue; }
				CHECK(car.fill > 0 || (p.piece != piece::LOAD_LUMPS && p.piece != piece::LOAD_GRAIN), "an empty wagon has a load");
				static const std::map<int, double> AXLES{{piece::KESTREL_AXLE, .80}, {piece::KESTREL_AXLE_SMALL, .48}, {piece::BOGIE_AXLE, .46}, {piece::MOLEHILL_AXLE, .56}, {piece::BADGER_AXLE, .62}, {piece::MARIGOLD_AXLE, .98}, {piece::DISC_AXLE, .50}, {piece::TOY_AXLE, .50}};
				if (AXLES.count(p.piece)) {
					const double radius_of = AXLES.at(p.piece) * p.stretch.z;
					CHECK(p.stretch.x == p.stretch.z && p.stretch.y == 1, "a wheel is not round");
					CHECK(std::abs(p.frame.o.z - radius_of) < 1e-9, "a wheel is not on the rail");
					/* Rails may be this far from the middle of a wheel, because the locomotive does not bend. */
					CHECK(std::abs(Len(p.frame.o - V3{0, radius, p.frame.o.z}) - radius) < .06, "an axle is %.3f m beside the track", Len(p.frame.o - V3{0, radius, p.frame.o.z}) - radius);
				}
				static const Rods RODS[] = {{piece::KESTREL_ROD, piece::KESTREL_PISTON, 2.5, .80, .32, 2.17, 2.83}, {piece::MOLEHILL_ROD, piece::SHORT_PISTON, 2.0, .56, .25, 1.74, 2.26}, {piece::BADGER_ROD, piece::SHORT_PISTON, 1.75, .62, .28, 1.44, 2.04}, {piece::MARIGOLD_ROD, piece::MARIGOLD_PISTON, 2.75, .98, .34, 2.38, 3.10}};
				for (const Rods &r : RODS) if (p.piece == r.rod) { rods = &r; pin = p.frame.At({r.length, 0, 0}); wheel = p.frame.o; CHECK(std::abs(Dot(p.frame.o - body.o, body.z) - r.radius) <= r.crank + 1e-4, "a rod left its crank"); }
				if (p.piece == piece::KESTREL_PISTON || p.piece == piece::SHORT_PISTON || p.piece == piece::MARIGOLD_PISTON) {
					CHECK(rods != nullptr && p.piece == rods->piston && std::abs(Dot(pin - p.frame.o, p.frame.x)) < 1e-9 && std::abs(Dot(pin - p.frame.o, p.frame.z)) < 1e-9, "a rod does not meet its cross head");
					const double x = Dot(p.frame.o - wheel, p.frame.x);
					CHECK(x > rods->low - rods->crank && x < rods->high + rods->crank, "a cross head left its bars");
				}
				if (k > 1) continue;
				for (const Triangle &t : MakePiece(p.piece).triangles) for (const V3 &q : t.p) { const V3 d = p.frame.At({q.x * p.stretch.x, q.y * p.stretch.y, q.z * p.stretch.z}) - body.o; half = std::max(half, std::abs(Dot(d, body.y))); if (d.z < 1.0) below = std::max(below, std::abs(Dot(d, body.y))); reach = std::max(reach, std::abs(Dot(d, body.x))); low = std::min(low, d.z); }
			}
			if (k > 1) continue;
			std::printf("Vehicle %d: %.3f m to the side, %.3f m beside a platform\n", kind, half, below);
			CHECK(below < EdgeDistance(1e9) - .06, "vehicle %d touches a platform", kind);
			CHECK(half <= 1.501, "vehicle %d is %.3f m wide on one side", kind, half);
			CHECK(std::abs(reach - size.length / 2) < .08, "vehicle %d ends at %.3f m", kind, reach);
			CHECK(low > -.05, "vehicle %d reaches %.3f m below the rails", kind, low);
		}
		int smoke = 0;
		const std::vector<CarMark> marks = MarksOf(static_cast<Car>(kind));
		for (const CarMark &m : marks) smoke += m.kind == CarMark::Kind::Smoke;
		CHECK(marks.size() >= 8 && smoke == (kind <= static_cast<int>(Car::Tundra) || kind == static_cast<int>(Car::Teapot) || kind == static_cast<int>(Car::Nutcracker) || kind == static_cast<int>(Car::Zipper)), "vehicle %d misses lamps or smoke", kind);
	}
}

/** Monorail and maglev: what trains touch, how far they lean, and that all parts of the track meet. */
static void Ways()
{
	/* Length and pivot as in the rules, in decimetres. */
	static const int SIZES[][2] = {{186, 62}, {194, 65}, {198, 66}, {198, 66}, {198, 66}, {150, 50}, {160, 53}, {170, 56}, {180, 60}, {160, 53}, {170, 56}, {196, 66}, {198, 66}, {198, 66}, {198, 66}, {198, 66}, {160, 53}, {170, 56}, {180, 60}, {190, 63}, {170, 56}, {180, 60}};
	static_assert(std::size(SIZES) == static_cast<size_t>(Car::Teapot) - static_cast<size_t>(Car::Heron));
	for (Way way : {Way::Beam, Way::Glide}) {
		const bool beam = way == Way::Beam;
		const double most = (beam ? 8 : 16) * Pi / 180;
		CHECK(std::abs(LeanOf(way, 1 / 300.0) - most) < 1e-9 && std::abs(LeanOf(way, -1 / 300.0) + most) < 1e-9 && LeanOf(way, 0) == 0, "a track leans too much or too little");
		/* It comes slowly, and is gone at a platform. */
		auto bend = [](double s) { return s > 0 && s < 200 ? 1 / 300.0 : 0; };
		auto level = [](double s) { return std::abs(s - 120); };
		double before = LeanAt(way, bend, level, -60), high = 0;
		CHECK(LeanAt(way, bend, level, 120) == 0, "a platform is not level");
		for (double s = -59; s < 260; s += 1) { const double now = LeanAt(way, bend, level, s); CHECK(std::abs(now - before) < most * .07, "the track turns %.3f in a metre", now - before); before = now; high = std::max(high, now); }
		CHECK(high > most * .95, "a track never leans fully");
		/* All vehicles at full lean, in a bend: free of tunnel walls and of the ground. */
		for (int i = beam ? 0 : 11; i < (beam ? 11 : 22); i++) {
			const Car car = static_cast<Car>(static_cast<int>(Car::Heron) + i);
			const CarSize size = SizeOf(car);
			CHECK(std::abs(size.length * 10 - SIZES[i][0]) < 1e-6 && std::abs(size.pivot * 10 - SIZES[i][1]) < 1e-6, "vehicle %d has another size than in the rules", i);
			CHECK((static_cast<int>(car) == 28 + i), "the order is not that of the rules");
			for (double r : {1e7, 90.0}) {
				auto on = [&](double s) { const double a = s / r; Frame f; f.o = {r * std::sin(a), r - r * std::cos(a), 0}; return OnWay(way, f.Turned(a), r < 1000 ? most : 0); };
				CarArt art; art.car = car; art.fill = 1; art.look = Goods::Containers; art.toy = true;
				std::vector<Placement> all;
				PoseCar(art, on(size.pivot), on(-size.pivot), .7, all);
				double side = 0, low = 1e9, inside = 1e9; bool wheels = false;
				for (const Placement &p : all) {
					if (p.piece < 0) continue;
					wheels = wheels || p.piece == piece::BEAM_TYRE;
					static std::map<int, Shape> made;
					if (!made.count(p.piece)) made[p.piece] = MakePiece(p.piece);
					if (p.piece == piece::BEAM_TYRE) { double foot = 1e9; for (const Triangle &t : made[p.piece].triangles) for (const V3 &q : t.p) foot = std::min(foot, p.frame.At(q).z); if (r > 1000) CHECK(std::abs(foot - RAIL_HIGH - BEAM_HIGH) < .012, "a tyre stands %.3f m above the beam", foot - RAIL_HIGH - BEAM_HIGH); }
					for (const Triangle &t : made[p.piece].triangles) for (const V3 &q : t.p) {
						const V3 w = p.frame.At({q.x * p.stretch.x * p.scale, q.y * p.stretch.y * p.scale, q.z * p.stretch.z * p.scale});
						const double y = r - std::hypot(w.x, w.y - r);
						side = std::max(side, std::abs(y)); low = std::min(low, w.z - RAIL_HIGH);
						/* The beam must have its room between the parts that hang beside it. */
						if (beam && r < 1000 && p.piece != piece::BEAM_BOGIE && p.piece != piece::BEAM_TYRE) { const double a = std::atan2(w.x, r - w.y); const Frame f = on(a * r); const V3 d = w - f.o; const double u = std::abs(Dot(d, f.y)), v = Dot(d, f.z); if (v < BEAM_HIGH - .02 && u > .30) inside = std::min(inside, u); }
					}
				}
				CHECK(wheels == beam, "vehicle %d has the wrong wheels", i);
				CHECK(side < TunnelHalf(TunnelArt::Kind::Track) - .05, "vehicle %d touches a tunnel: %.3f m", i, side);
				if (beam && i > 4 && r < 1000) CHECK(inside > BEAM_HALF + .02, "vehicle %d touches the beam: %.3f m", i, inside);
				CHECK(low > (beam ? -.22 : -.02), "vehicle %d touches the ground: %.3f m", i, low);
				if (r > 1000 && !beam) CHECK(low > .09 && low < .13, "vehicle %d floats %.3f m high", i, low);
			}
		}
		/* A track in a bend that starts to lean: closed, and feet on the ground. */
		WayArt w; w.way = way; w.from = 0; w.to = 80;
		w.along = [](double s) { const double a = s / 300; Frame f; f.o = {300 * std::sin(a), 300 - 300 * std::cos(a), s * .01}; return f.Turned(a); };
		w.lean = [=](double s) { return most * std::clamp(s / 60, 0.0, 1.0); };
		Shape track; PaveWay(w, track);
		std::map<std::array<long, 6>, int> edges;
		for (const Triangle &t : track.triangles) for (int k = 0; k < 3; k++) { auto n = [&](const V3 &p, int c) { return std::lround((c == 0 ? p.x : c == 1 ? p.y : p.z) * 2000); }; const V3 a = t.p[k], b = t.p[(k + 1) % 3]; edges[{n(a, 0), n(a, 1), n(a, 2), n(b, 0), n(b, 1), n(b, 2)}]++; }
		int open = 0;
		for (const auto &[e, count] : edges) { const auto back = edges.find({e[3], e[4], e[5], e[0], e[1], e[2]}); if (back == edges.end() || back->second != count) { const bool ground = e[2] < 2000 * (RAIL_HIGH + .55) && e[5] < 2000 * (RAIL_HIGH + .55); /* On the wall at its end, several corners lie on one line. */ const Frame end = w.along(80); const bool wall = std::abs(Dot(V3{e[0] / 2000.0, e[1] / 2000.0, 0} - V3{end.o.x, end.o.y, 0}, end.x)) < .01 && std::abs(Dot(V3{e[3] / 2000.0, e[4] / 2000.0, 0} - V3{end.o.x, end.o.y, 0}, end.x)) < .01; open += !ground && !wall; } }
		CHECK(open == 0, "a track has %d open edges", open);
		CHECK(track.triangles.size() > 200 && track.triangles.size() < 6000, "80 m of track have %zu triangles", track.triangles.size());
		CHECK(!DressWay(w).empty(), "a track has no feet");
		/* A switch: the beam starts at the node and ends exactly where the plain track of a leg begins. */
		SwitchArt sw; sw.way = way;
		sw.legs = {[](double s) { Frame f; f.o = {s, 0, 0}; return f; }, w.along, [](double s) { const double a = -s / 400; Frame f; f.o = {-400 * std::sin(a), -400 + 400 * std::cos(a), 0}; return f.Turned(a); }};
		const double reach = SwitchReach(sw);
		CHECK(reach > 20 && reach < 95, "a switch is %.1f m long", reach);
		size_t count = 0;
		for (int from = 0; from < 3; from++) for (double t : {0.0, .4, 1.0}) {
			std::vector<Placement> all; PoseSwitch(sw, reach, from, (from + 1) % 3, t, all);
			CHECK(count == 0 || count == all.size(), "the pieces of a switch change"); count = all.size();
			if (!beam || t == .4) continue;
			const int leg = t == 0 ? from : (from + 1) % 3;
			const Placement &last = all.back(), &first = all.front();
			const V3 end = last.frame.At({last.stretch.x, 0, 0}), start = first.frame.At({-first.stretch.x, 0, 0});
			CHECK(Len(end - sw.legs[leg](reach).o - V3{0, 0, RAIL_HIGH}) < .01 && Len(start - V3{0, 0, RAIL_HIGH}) < .01, "a beam does not meet the next one");
		}
		Shape plate; PaveSwitch(sw, reach, plate); CHECK(plate.triangles.size() > 50, "a switch has no ground");
		/* A crossing: a train on one track is free of the other beam while that one is down. */
		for (double angle : {Pi / 2, .6}) {
			CrossArt c; c.way = way; c.first = sw.legs[0]; c.second = [=](double s) { Frame f; f.o = {s * std::cos(angle), s * std::sin(angle), 0}; return f.Turned(angle); };
			const double gap = CrossReach(c);
			CHECK(gap > 1.5 && gap < 9, "a crossing takes %.1f m", gap);
			std::vector<Placement> all; PoseCross(c, 1, all);
			CHECK(all.size() == (beam ? 4 : 0), "a crossing has %zu pieces", all.size());
			if (beam) {
				CHECK(all[1].frame.o.z < -.40 && std::abs(all[3].frame.o.z - RAIL_HIGH) < 1e-9, "the wrong beam is up");
				/* The nearest corner of the plain beam that ends at the gap. */
				for (double k : {-1.0, 1.0}) { const V3 p = c.second(gap).At({0, k * BEAM_HALF, 0}); CHECK(std::abs(p.y) > 1.5, "a train touches the end of a beam: %.2f m", p.y); }
			}
		}
	}
	/* In a road the beam is flush while the arms are up. */
	CrossingArt road; road.way = Way::Beam; road.road = [](double s) { Frame f; f.o = {s, 0, RAIL_HIGH - .02}; return f; };
	std::vector<Placement> open, shut;
	PoseCrossing(road, 0, 0, open); PoseCrossing(road, 1, 0, shut);
	CHECK(open.size() == 13 && shut.size() == 13, "a crossing with a beam has %zu pieces", open.size());
	CHECK(std::abs(open.back().frame.o.z + BEAM_HIGH - RAIL_HIGH) < .012 && std::abs(shut.back().frame.o.z - RAIL_HIGH) < 1e-9, "the beam in a road stands at %.3f and %.3f m", open.back().frame.o.z, shut.back().frame.o.z);
	/* A depot for them has no smoke, and a floor. */
	DepotArt depot; depot.way = Way::Glide;
	const WorksLook look = BuildDepot(depot, {});
	int floors = 0; for (const Placement &p : look.still) floors += p.piece == piece::WAY_FLOOR;
	CHECK(floors == 8 && std::none_of(look.marks.begin(), look.marks.end(), [](const Mark &m) { return m.kind == Mark::Kind::Smoke; }), "a depot has %d floors", floors);
	for (int i = 0; i < 6; i++) { Shape body; CHECK(SampleWay(i, body).size() > 50, "a picture is empty"); }
}

/** Calls `f` with every corner of a placed piece. */
template <class F> static void Corners(const Placement &p, F f)
{
	if (p.piece < 0) return;
	static std::map<int, Shape> made;
	if (!made.count(p.piece)) made[p.piece] = MakePiece(p.piece);
	for (const Triangle &t : made[p.piece].triangles) for (const V3 &q : t.p) f(p.frame.At(V3{q.x * p.stretch.x, q.y * p.stretch.y, q.z * p.stretch.z} * p.scale));
}

/** Signals beside each other hang on one bridge, whose legs stand clear of all their tracks. */
static void SignalBridges()
{
	for (double turn : {0.0, .7, 2.9}) {
		const V3 way{std::cos(turn), std::sin(turn), 0}, across{-way.y, way.x, 0};
		auto at = [&](uint32_t id, double along, double beside, bool back = false) { return SignalPlace{id, way * along + across * beside + V3{100, -50, 3}, back ? way * -1.0 : way}; };
		const std::vector<SignalPlace> posts{at(1, 0, 0), at(2, 1.5, 4.5), at(3, -2, 9, true), at(4, 60, 0), at(5, 60, 0, true), at(6, 0, 40), at(7, 9, 44.5), at(8, 200, 0), at(9, 200, 10)};
		const auto all = BridgesOver(posts);
		CHECK(all.size() == 2, "%zu signal bridges", all.size());
		if (all.size() != 2) return;
		CHECK((all[0].ids == std::vector<uint32_t>{1, 2, 3}) && (all[1].ids == std::vector<uint32_t>{8, 9}), "a bridge has the wrong signals");
		CHECK(std::abs(Len(all[0].b - all[0].a) - 9 - 2 * BRIDGE_LEG) < .01, "a bridge is %.2f m long", Len(all[0].b - all[0].a));
		for (int i = 0; i < 3; i++) {
			std::vector<Placement> parts;
			PoseSignal({SignalArt::Kind::Path, SignalArt::Look::Lights, 0, true}, OnBridge(all[0], posts[i], .5), parts);
			for (const Placement &p : parts) Corners(p, [&](V3 q) { CHECK(q.z > 3 + GANTRY_HIGH - .02, "a signal hangs below its bridge"); });
			const V3 off = OnBridge(all[0], posts[i], 0).o - posts[i].track;
			CHECK(std::abs(Dot(off, across)) < .01 && std::abs(Dot(off, way)) < 4, "a signal is not above its track");
		}
		for (const Placement &p : BuildGantry(all[0].a, all[0].b)) Corners(p, [&](V3 q) { const V3 d = q - posts[0].track; if (d.z < 5.6) for (double t : {0.0, 4.5, 9.0}) CHECK(std::abs(Dot(d, across) - t) > 2.1, "a leg stands %.2f m from a track", std::abs(Dot(d, across) - t)); });
	}
}

static void Line()
{
	SignalBridges();
	/* Signals always have the same number of pieces, stay clear of trains, and change colour once. */
	for (int kind = 0; kind < static_cast<int>(SignalArt::Kind::End); kind++) for (int look = 0; look < 2; look++) for (bool hanging : {false, true}) {
		size_t count = 0;
		for (int i = 0; i <= 4; i++) {
			const SignalArt signal{static_cast<SignalArt::Kind>(kind), static_cast<SignalArt::Look>(look), i / 4.0, hanging};
			std::vector<Placement> all;
			PoseSignal(signal, {}, all);
			CHECK(count == 0 || count == all.size(), "the number of pieces of a signal changes");
			count = all.size();
			const auto lights = LightsOf(signal);
			CHECK(!lights.empty(), "a signal without light");
			for (const SignalLight &l : lights) CHECK((l.colour.y > l.colour.x) == (i >= 2), "a signal shows the wrong colour");
			double near = -1e9, low = 1e9;
			/* A signal on the right of its track: the middle of the track lies at y = -SIGNAL_BESIDE, seen from the train. On the left it is at the other side. */
			for (const Placement &p : all) Corners(p, [&](V3 q) { if (q.z < 4.5 && q.z > 0) near = std::max(near, std::abs(q.y)); low = std::min(low, q.z); });
			CHECK(hanging || SIGNAL_BESIDE - near > 1.6, "signal %d reaches %.2f m to the side", kind, near);
			CHECK(low > (hanging ? -.01 : -1), "signal %d reaches down to %.2f m", kind, low);
		}
	}
	for (const Placement &p : BuildGantry({0, -2.6, 0}, {0, 9.4, -.8})) Corners(p, [&](V3 q) { CHECK(q.z > 5.5 || q.y < -1.9 || q.y > 8.7, "a gantry stands in the way"); });

	/* On steep ground a fence of boards goes down in steps, and a hedge follows the land. */
	for (int which : {piece::PLANK_FENCE, piece::PICKETS, piece::GARDEN_WALL, piece::HEDGE}) {
		std::vector<Placement> line;
		FenceLine(line, {}, {0, 0, 0}, {0, 12, 0}, which, {1, 1, 1}, [](double, double y) { return y < 6 ? 0 : (6 - y) * .35; });
		double least = 1, deep = 0;
		for (const Placement &p : line) { least = std::min(least, p.frame.z.z); deep = std::max(deep, -.35 * std::max(0.0, p.frame.o.y - 6) - p.frame.o.z); }
		CHECK(which == piece::HEDGE ? least < .99 : least > .999 && deep < .3, "fence %d leans %.3f and lies %.2f m deep", which, least, deep);
	}
	/* Rails lie in a depot for trains, up to its back wall. */
	{ double back = 0; for (const Triangle &t : PaveDepot({}, {}).triangles) if (t.paint.surface == Surface::Metal) for (V3 q : t.p) back = std::min(back, q.x); CHECK(back < -22 && back > -24, "rails in a depot end at %.1f", back); }

	/* A depot leaves room for trains and for its open doors. */
	std::set<DepotLook> looks;
	for (int k = 0; k < 43; k++) {
		DepotArt depot;
		const int tracks = k < 3 ? std::array{1, 2, 5}[k] : 1 + k % 2;
		if (k >= 3) { depot.varied = true; depot.seed = k; depot.year = 1890 + k % 5 * 32; depot.clime = static_cast<Clime>(k / 5 % 4); depot.dry = k % 3 != 0; looks.insert(DepotLookOf(depot.year, depot.clime, depot.dry, depot.seed)); }
		depot.tracks = tracks;
		std::vector<Placement> all = BuildDepot(depot, {}).still;
		for (int t = 0; t < tracks; t++) PoseDoors(depot, {}, t, 1, all);
		int hit = 0;
		for (const Placement &p : all) Corners(p, [&](V3 q) { for (int t = 0; t < tracks; t++) if (std::abs(q.y - t * DEPOT_TRACK) < 1.75 && q.z > .05 && q.z < 4.2 && q.x > -depot.length + .6) hit++; });
		CHECK(hit == 0, "%d corners of a depot with %d tracks are in the way (case %d)", hit, tracks, k);
	}
	CHECK(looks.size() == static_cast<size_t>(DepotLook::End), "%zu looks of depots", looks.size());
	for (Clime clime : {Clime::Mild, Clime::Cold, Clime::Hot, Clime::Toy}) for (int seed = 0; seed < 9; seed++) { int changes = 0; for (int year = 1850; year < 2100; year++) changes += DepotLookOf(year, clime, true, seed) != DepotLookOf(year + 1, clime, true, seed); CHECK(changes <= 2, "a depot changes %d times", changes); }

	/* Level crossings at every angle that the rules allow, for one to three tracks. */
	for (int angle = 35; angle <= 145; angle += 5) for (int tracks = 1; tracks <= 3; tracks++) {
		CrossingArt c;
		c.road = [](double s) { Frame f; f.o = {s, 0, 0}; return f; };
		c.angle = angle * Pi / 180;
		c.tracks.clear();
		for (int i = 0; i < tracks; i++) c.tracks.push_back((i - (tracks - 1) / 2.0) * 5);
		auto beside = [&](V3 q) { double d = 1e9; for (double y : c.tracks) d = std::min(d, std::abs(q.x * std::sin(c.angle) - q.y * std::cos(c.angle) - y)); return d; };
		std::vector<Placement> still = BuildCrossing(c), shut, open;
		PoseCrossing(c, 1, 0, shut);
		PoseCrossing(c, 0, 0, open);
		CHECK(shut.size() == open.size() && shut.size() == 12, "a crossing has %zu moving pieces", shut.size());
		double near = 1e9, middle = 1e9, road = 1e9;
		for (const Placement &p : still) if (p.piece == piece::CROSS_PLANKS) Corners(p, [&](V3 q) { CHECK(q.z < .02 && beside(q) < 1.45 && std::abs(q.y) < 4.05, "planks at %.2f, %.2f are not on the crossing", q.x, q.y); }); else Corners(p, [&](V3 q) { near = std::min(near, beside(q)); road = std::min(road, std::abs(q.y)); });
		for (const Placement &p : shut) Corners(p, [&](V3 q) { near = std::min(near, beside(q)); middle = std::min(middle, std::abs(q.y)); });
		CHECK(near > 2.2, "a gate comes within %.2f m of a track at %d degrees", near, angle);
		CHECK(middle > .1 && middle < .6, "the gates end %.2f m from the middle", middle);
		CHECK(road > 6.4 || road > 6.2, "a post stands %.2f m from the middle of the road", road);
		for (const Placement &p : open) Corners(p, [&](V3 q) { CHECK(std::abs(q.y) > 4.2 && beside(q) > 2.0, "an open gate is in the way at %.2f", q.y); });
	}

	/* Bridges in bends and on slopes: free above, pillars only where they may stand, and down to the ground. */
	for (bool road : {false, true}) for (int style = 0; style <= static_cast<int>(BridgeArt::Style::End); style++) for (double radius : {1e6, 90.0, -90.0, 30.0}) for (double slope : {0.0, .028, -.08}) {
		if (!road && (std::abs(radius) < 90 || slope < 0)) continue;
		for (double length : {7.0, 31.0, 75.0}) {
			BridgeArt b;
			b.road = road;
			b.style = static_cast<BridgeArt::Style>(style);
			if (b.style == BridgeArt::Style::End) { b.style = BridgeArt::Style::Iron; b.own = {piece::GIRDER, 4, -1.5}; } // As if an add-on brought its sides.
			b.along = [=](double s) { const double a = s / radius; Frame f; f.o = {radius * std::sin(a), radius - radius * std::cos(a), 10 + s * slope}; f.x = Norm({std::cos(a), std::sin(a), slope}); f.y = {-std::sin(a), std::cos(a), 0}; f.z = Cross(f.x, f.y); return f; };
			b.from = 3; b.to = 3 + length;
			b.ground = [](double, double) { return 0.0; };
			b.free = [](double s) { return s < 34 || s > 40; };
			const BridgeLook look = BuildBridge(b);
			for (double s : look.pillars) CHECK(b.style == BridgeArt::Style::Stone || b.free(s), "a pillar stands on a line at %.1f", s);
			CHECK(length < 40 || b.style == BridgeArt::Style::SteelArch || b.style == BridgeArt::Style::Tube || !look.pillars.empty(), "a long bridge without pillars");
			CHECK(!look.still.empty(), "an empty bridge");
			int above = 0;
			double low = 1e9, wide = 0;
			for (const Placement &p : look.still) Corners(p, [&](V3 q) {
				const double a = std::atan2(q.x / radius, 1 - q.y / radius), s = a * radius;
				const double side = radius > 0 ? radius - std::hypot(q.x, q.y - radius) : radius + std::hypot(q.x, q.y - radius), z = q.z - 10 - s * slope;
				low = std::min(low, q.z);
				wide = std::max(wide, std::abs(side));
				if (std::abs(side) < (road ? 6.0 : 1.9) && z > .01 && z < (road ? 5.5 : 6.5)) above++;
			});
			CHECK(above == 0, "%d corners of a bridge stand on the line (road %d, style %d, radius %.0f, slope %.3f, length %.0f)", above, road, style, radius, slope, length);
			CHECK(low < -.5, "a bridge ends %.2f m above the ground", low);
			CHECK(style >= 6 || wide < BridgeHalf(road) + (style == 1 ? .8 : 0) + (std::abs(radius) < 50 ? .9 : .7), "a bridge is %.2f m wide (road %d, style %d, radius %.0f)", wide, road, style, radius);
		}
	}
	/* Where another track joins, nothing stands on that side of the deck, and all else is as before. */
	for (BridgeArt::Style style : {BridgeArt::Style::Timber, BridgeArt::Style::Stone, BridgeArt::Style::Iron, BridgeArt::Style::Concrete}) {
		BridgeArt b; b.style = style; b.to = 90;
		b.along = [](double s) { Frame f; f.o = {s, 0, 12}; return f; };
		b.ground = [](double, double) { return 0.0; };
		const size_t all = BuildBridge(b).still.size();
		b.open = [](double, bool) { return false; }; CHECK(BuildBridge(b).still.size() == all, "a bridge without a junction lacks something");
		b.open = [](double s, bool left) { return left && s > 30 && s < 60; };
		int before = 0, there = 0, other = 0;
		for (const Placement &p : BuildBridge(b).still) Corners(p, [&](V3 q) { if (q.z > 12.15 && std::abs(q.y) > 2) (q.x < 28 && q.y > 0 ? before : q.x > 30.1 && q.x < 59.9 && q.y > 0 ? there : other)++; });
		CHECK(before > 0 && other > 0 && there == 0, "a junction on a bridge of kind %d: %d, %d and %d corners", static_cast<int>(style), before, there, other);
	}
	/* Sides of an add-on: as many as fit, not where they are too long for a bend, and deep ones only above free land. */
	for (double radius : {1e6, 90.0}) for (double deep : {-1.0, -6.0}) for (bool busy : {false, true}) {
		BridgeArt b;
		b.style = BridgeArt::Style::Iron;
		b.along = [=](double s) { const double a = s / radius; Frame f; f.o = {radius * std::sin(a), radius - radius * std::cos(a), 20}; f.x = {std::cos(a), std::sin(a), 0}; f.y = {-std::sin(a), std::cos(a), 0}; return f; };
		b.to = 100;
		b.ground = [](double, double) { return 0.0; };
		if (busy) b.free = [](double s) { return s < 45 || s > 55; };
		b.own = {piece::RIB, 20, deep};
		b.apart = 40;
		const BridgeLook look = BuildBridge(b);
		const auto sides = std::count_if(look.still.begin(), look.still.end(), [](const Placement &p) { return p.piece == piece::RIB; });
		const bool fits = radius > 1e5 && !(busy && deep < -2);
		CHECK(sides == (fits ? 10 : 0), "%d sides of an add-on (radius %.0f, deep %.0f, busy %d)", static_cast<int>(sides), radius, deep, busy);
		if (fits) for (double s : look.pillars) CHECK(std::abs(std::remainder(s, 20)) < .01, "a pillar at %.1f stands between two places where sides meet", s);
	}
	{
		const auto bend = [](double s) { Frame f; f.o = {90 * std::sin(s / 90), 90 - 90 * std::cos(s / 90), s * .02}; f.x = {std::cos(s / 90), std::sin(s / 90), 0}; f.y = {-std::sin(s / 90), std::cos(s / 90), 0}; return f; };
		const std::vector<Placement> ties = BuildTies(bend, 0, 61, piece::RIB, 6, {1, 1, 1}, [](double s) { return s < 30 || s > 36; });
		CHECK(ties.size() == 9, "%zu pieces of track", ties.size());
		for (const Placement &p : ties) CHECK(std::abs(Len(p.frame.x) - 1) < 1e-6 && std::abs(Dot(p.frame.x, p.frame.z)) < 1e-6 && p.stretch.x > .9 && p.stretch.x < 1.1, "a piece of track is bent");
		CHECK(BuildTies(bend, 0, 61, 0, 6, {1, 1, 1}).empty() && BuildTies(bend, 0, 61, piece::RIB, 0, {1, 1, 1}).empty(), "nothing without a model");
	}
	/* Tunnels: nothing within the room for the traffic, also in a bend. */
	for (TunnelArt::Kind kind : {TunnelArt::Kind::Track, TunnelArt::Kind::Road, TunnelArt::Kind::Double}) for (double radius : {1e6, 90.0, -90.0}) {
		const bool road = kind == TunnelArt::Kind::Road, twin = kind == TunnelArt::Kind::Double;
		TunnelArt t;
		t.kind = kind;
		if (radius < 0) t.between = 6;
		t.along = [=](double s) { const double a = s / radius; Frame f; f.o = {radius * std::sin(a), radius - radius * std::cos(a), 0}; f.x = {std::cos(a), std::sin(a), 0}; f.y = {-std::sin(a), std::cos(a), 0}; return f; };
		t.to = 150;
		const WorksLook look = BuildTunnel(t);
		CHECK(look.marks.size() >= 4, "a tunnel without lamps");
		int inside = 0, mouths = 0;
		for (const Placement &p : look.still) {
			mouths += p.piece == piece::MOUTH_ROAD || p.piece == piece::MOUTH_TRACK || p.piece == piece::MOUTH_DOUBLE;
			Corners(p, [&](V3 q) { const double side = radius > 0 ? radius - std::hypot(q.x, q.y - radius) : radius + std::hypot(q.x, q.y - radius); inside += std::abs(side) < (road ? 4.2 : twin ? t.between / 2 + 1.6 : 1.7) && q.z > .01 && q.z < 5.4; inside += road && std::abs(side) < 6.2 && q.z > .01 && q.z < 3; /* People walk beside the road. */ });
		}
		CHECK(mouths == 2 && inside == 0, "%d mouths, and %d corners stand in a tunnel (kind %d, radius %.0f)", mouths, inside, static_cast<int>(kind), radius);
		/* The stone of a world changes the colour of the two mouths, and nothing else. */
		for (int world = 0; world < 5; world++) {
			std::vector<Placement> dressed = look.still;
			DressStone(dressed, std::array{Clime::Mild, Clime::Cold, Clime::Hot, Clime::Hot, Clime::Toy}[world], world == 2);
			int other = 0;
			for (size_t i = 0; i < dressed.size(); i++) other += Len(dressed[i].tint - look.still[i].tint) > .01;
			CHECK(dressed.size() == look.still.size() && other == (world > 0 ? 2 : 0), "%d pieces of a tunnel have the stone of world %d", other, world);
		}
	}
	/* Wires: always above the middle of the train, masts beside it, and no gaps. */
	for (double radius : {1e6, 90.0, -90.0, 300.0}) for (double length : {5.0, 60.0, 400.0}) {
		WireArt w;
		w.along = [=](double s) { const double a = s / radius; Frame f; f.o = {radius * std::sin(a), radius - radius * std::cos(a), 0}; f.x = {std::cos(a), std::sin(a), 0}; f.y = {-std::sin(a), std::cos(a), 0}; return f; };
		w.to = length;
		w.free = [](double s) { return s < 50 || s > 58; };
		w.roof = [](double s) { return s > 200 && s < 260; };
		auto off = [&](V3 q) { return radius > 0 ? radius - std::hypot(q.x, q.y - radius) : radius + std::hypot(q.x, q.y - radius); };
		V3 last = w.along(0).o;
		last.z = WIRE_HIGH;
		double worst = 0, gap = 0;
		for (const Placement &p : BuildWires(w)) {
			if (p.piece == piece::WIRE) {
				const V3 a = p.frame.At({0, -.5 * p.stretch.y, 0}), b = p.frame.At({0, .5 * p.stretch.y, 0});
				gap = std::max(gap, Len(a - last));
				last = b;
				for (int i = 0; i <= 8; i++) worst = std::max(worst, std::abs(off(Mix(a, b, i / 8.0))));
			} else if (p.piece == piece::MAST) Corners(p, [&](V3 q) { CHECK(std::abs(off(q)) > 2.2, "a mast stands %.2f m from the track", std::abs(off(q))); });
		}
		CHECK(gap < .01 && Len(last - w.along(length).o - V3{0, 0, WIRE_HIGH}) < .01, "a wire is broken");
		CHECK(worst < .55, "a wire hangs %.2f m beside the middle (radius %.0f)", worst, radius);
	}
	Shape body;
	size_t triangles = 0;
	const auto bridges = SampleBridges(body);
	for (const Placement &p : bridges) if (p.piece >= piece::ARCH) triangles += sizes[p.piece];
	std::printf("Two bridges of 68 m: %zu triangles when all are drawn in full\n", triangles);
}

/** Every building of a town, on flat land and on a slope. */
static void Towns()
{
	struct Plan { double width, depth; int low, high; };
	const Plan plans[] = {{6, 9, 2, 2}, {10, 7, 1, 1}, {9, 9, 2, 2}, {6, 9, 3, 3}, {20, 10, 1, 1}, {5, 8, 2, 2}, {12, 11, 2, 2}, {13, 9, 2, 2}, {14, 12, 4, 5}, {18, 12, 4, 10}, {22, 16, 5, 8}, {9, 8, 2, 2}, {14, 10, 2, 3}, {10, 9, 1, 2}, {24, 16, 1, 1}, {24, 20, 4, 4}, {18, 14, 5, 7}, {22, 22, 10, 20}, {30, 22, 1, 1}, {16, 12, 2, 4}, {7, 12, 1, 1}, {14, 30, 1, 1}, {20, 16, 3, 3}, {22, 12, 2, 2}, {14, 12, 2, 2}, {24, 30, 2, 2}, {34, 22, 2, 2}, {32, 16, 3, 3}, {70, 90, 1, 1}, {18, 12, 2, 2}, {26, 24, 1, 1}, {38, 32, 1, 1}};
	static_assert(std::size(plans) == static_cast<size_t>(Town::End));
	size_t most = 0;
	int heaviest = 0;
	for (int kind = 0; kind < static_cast<int>(Town::End); kind++) for (int which = 0; which < 12; which++) {
		const Plan &p = plans[kind];
		const double size = which % 3 == 0 ? 1 : which % 3 == 1 ? .9 : 1.1, slope = which < 4 ? 0 : (which % 2 == 0 ? .06 : -.06);
		TownArt art;
		art.kind = static_cast<Town>(kind);
		art.seed = 77 + which * 31;
		art.frame = Frame{{300, -200, 40}}.Turned(which * .7);
		art.width = p.width * size;
		art.depth = p.depth * size;
		art.floors = p.low + which % (p.high - p.low + 1);
		art.base = .8 + std::abs(slope) * (p.width + p.depth) * .55;
		art.front = which % 4;
		art.left = which % 2 == 1;
		art.right = which % 4 == 1;
		art.year = 1880 + which * 18;
		art.periods = which != 3;
		if (slope != 0) art.ground = [slope](double x, double y) { return -.2 + x * slope * .5 + y * slope; };
		const TownLook look = BuildTown(art), again = BuildTown(art);
		CHECK(look.still.size() > 5, "town building %d is empty", kind);
		CHECK(look.still.size() == again.still.size() && look.moving.size() == again.moving.size() && look.marks.size() == again.marks.size(), "town building %d differs the second time", kind);
		V3 low{1e9, 1e9, 1e9}, high{-1e9, -1e9, -1e9};
		size_t triangles = 0;
		auto look_at = [&](const Placement &q) {
			CHECK(q.piece >= 0 && q.piece < piece::COUNT && Finite(q.frame.o) && q.scale > 0 && Finite(q.stretch), "town building %d has a wrong piece", kind);
			CHECK(std::abs(Dot(q.frame.x, q.frame.y)) < 1e-6 && Len(Cross(q.frame.x, q.frame.y) - q.frame.z) < 1e-6 && std::abs(Len(q.frame.x) - 1) < 1e-6, "%s of town building %d has skew axes", PieceAt(q.piece).name.c_str(), kind);
			CHECK(q.stretch.x > .3 && q.stretch.x < 3 && q.stretch.y > .3 && q.stretch.y < 3, "%s of town building %d is stretched %.2f x %.2f", PieceAt(q.piece).name.c_str(), kind, q.stretch.x, q.stretch.y);
			const V3 d = q.frame.o - art.frame.o, at{Dot(d, art.frame.x), Dot(d, art.frame.y), d.z};
			low = {std::min(low.x, at.x), std::min(low.y, at.y), std::min(low.z, at.z)};
			high = {std::max(high.x, at.x), std::max(high.y, at.y), std::max(high.z, at.z)};
			triangles += sizes[q.piece];
		};
		for (const Placement &q : look.still) look_at(q);
		for (const Mover &m : look.moving) for (double t : {0.0, 7.3}) { Placement q = m.part; q.frame = MovedAt(m, t); look_at(q); }
		for (size_t i = 0; i < std::min(look.still.size(), again.still.size()); i++) CHECK(look.still[i].piece == again.still[i].piece && Len(look.still[i].frame.o - again.still[i].frame.o) < 1e-9, "town building %d differs the second time", kind);
		/* Gardens may be a little larger than the plot, but no more than that. */
		CHECK(low.x > -art.depth / 2 - 7 && high.x < art.depth / 2 + art.front + 7 && low.y > -art.width / 2 - 5 && high.y < art.width / 2 + 5, "town building %d (%.0f x %.0f, front %.0f) goes from %.1f %.1f to %.1f %.1f", kind, art.width, art.depth, art.front, low.x, low.y, high.x, high.y);
		CHECK(high.z < art.floors * 4.2 + 32, "town building %d is %.1f m high", kind, high.z);
		if (triangles > most) { most = triangles; heaviest = kind; }
	}
	std::printf("Town: building %d is the heaviest, %zu triangles when it is drawn in full\n", heaviest, most);
}

/** Buses, trucks, trams and cars on a straight road and in a bend. */
static void Roads()
{
	const double lengths[] = {6.8, 8.8, 11, 17.8, 12, 5.8, 6.4, 7.8, 6.2, 7.8, 9.6, 16.2, 9.2, 14, 19.6, 27, 13, 8.8, 11, 12, 6.4, 7.8, 7.8, 16, 19.6, 13, 8.4, 11.6, 9.2, 12.2, 12, 17.8, 5.6, 12.5, 7, 6, 6.6, 6.2, 9.2, 16.5, 16.5, 16, 26, 27, 27, 27};
	static_assert(std::size(lengths) == static_cast<size_t>(Road::End));
	size_t most = 0;
	for (int kind = 0; kind < static_cast<int>(Road::End); kind++) for (int goods = 0; goods <= static_cast<int>(Goods::Safe); goods++) {
		size_t count = 0;
		for (int k = 0; k < 6; k++) {
			RoadArt art;
			art.road = static_cast<Road>(kind);
			art.goods = static_cast<Goods>(goods);
			art.fill = k * .2;
			art.doors = k * .2;
			art.turned = kind >= static_cast<int>(Road::Hazel) && art.road != Road::Maple && (kind <= static_cast<int>(Road::Oak) || art.road == Road::Centipede || art.road == Road::CottonReel || art.road >= Road::Larch) && k % 2 == 1;
			const std::span<const double> at = HoldsOf(art.road);
			CHECK(at[0] == 0 && std::is_sorted(at.begin(), at.end()) && at.back() <= lengths[kind], "road vehicle %d has wrong holds", kind);
			const bool bend = k >= 3;
			std::vector<V3> holds;
			for (double s : at) holds.push_back(bend ? V3{25 * std::sin(-s / 25), 25 - 25 * std::cos(s / 25), 3 - s * .06} : V3{-s, 0, 0});
			std::vector<Placement> all;
			PoseRoad(art, holds, k * 1.7, all);
			CHECK(count == 0 || count == all.size(), "the number of pieces of road vehicle %d changes", kind);
			count = all.size();
			size_t triangles = 0;
			for (const Placement &p : all) {
				if (p.piece < 0) continue;
				triangles += sizes[p.piece];
				CHECK(p.piece < piece::COUNT && Finite(p.frame.o) && Finite(p.stretch) && p.scale > 0, "road vehicle %d has a wrong piece", kind);
				CHECK(std::abs(Dot(p.frame.x, p.frame.y)) < 1e-6 && Len(Cross(p.frame.x, p.frame.y) - p.frame.z) < 1e-6, "%s has skew axes", PieceAt(p.piece).name.c_str());
				if (p.piece == piece::BOGIE_AXLE && bend) CHECK(std::abs(Len(V3{p.frame.o.x, p.frame.o.y - 25, 0}) - 25) < .12, "an axle of road vehicle %d is %.2f m beside its rails", kind, Len(V3{p.frame.o.x, p.frame.o.y - 25, 0}) - 25);
				if (k != 0 && k != 1) continue;
				Corners(p, [&](V3 q) { CHECK(std::abs(q.y) < 1.58 && q.x < .25 && q.x > -lengths[kind] - .25 && q.z > (p.piece == piece::BOGIE_AXLE ? -.05 : -.02) && q.z < TRAM_WIRE + .06, "%s of road vehicle %d reaches %.2f %.2f %.2f", PieceAt(p.piece).name.c_str(), kind, q.x, q.y, q.z); });
			}
			most = std::max(most, triangles);
		}
		if (goods > 0 && kind < static_cast<int>(Road::Donkey)) break;
	}
	for (int look = 0; look < 256; look += 3) for (int year : {1905, 1925, 1946, 1960, 1975, 2001, 2080}) {
		const V3 holds[] = {{0, 0, 0}, {-CAR_HOLDS[1], 0, 0}, {-CAR_HOLDS[2], 0, 0}};
		std::vector<Placement> all;
		PoseCar(static_cast<uint8_t>(look), year, holds, look * .1, all);
		CHECK(all.size() == 5, "a car has %zu pieces", all.size());
		for (const Placement &p : all) if (look < 24) Corners(p, [&](V3 q) { CHECK(std::abs(q.y) < 1.18 && q.x < .1 && q.x > -4.6 && q.z > -.01, "%s of a car reaches %.2f %.2f %.2f", PieceAt(p.piece).name.c_str(), q.x, q.y, q.z); });
	}
	std::printf("Roads: the heaviest vehicle has %zu triangles when it is drawn in full\n", most);
}

/** Depots, stops and yards: free where vehicles drive, and the same each time. */
static void Roadside()
{
	const Frame gate = Frame{{40, 30, 5}}.Turned(.7);
	auto inside = [](const Frame &f, V3 q) { const V3 d = q - f.o; return V3{Dot(d, f.x), Dot(d, f.y), Dot(d, f.z)}; };
	for (int k = 0; k < 40; k++) {
		RoadDepotArt d; d.tram = k % 2; d.seed = k; if (k >= 8) { d.varied = true; d.year = 1890 + k % 5 * 32; d.clime = static_cast<Clime>(k / 5 % 4); d.dry = k % 3 != 0; }
		std::vector<Placement> all = BuildRoadDepot(d, gate).still;
		PoseRoadDepotDoor(d, gate, 1, all);
		for (const Placement &p : all) Corners(p, [&](V3 at) {
			const V3 q = inside(gate, at);
			CHECK(q.x > -.02 && q.x < 16.7 && std::abs(q.y) < 9.6, "%s of a road depot reaches %.2f %.2f", PieceAt(p.piece).name.c_str(), q.x, q.y);
			CHECK(!(std::abs(q.y) < 3.3 && q.z > .06 && q.z < 5.4 && q.x < 15.6), "%s stands in the way at %.2f %.2f %.2f", PieceAt(p.piece).name.c_str(), q.x, q.y, q.z);
		});
	}
	for (int k = 0; k < 36; k++) {
		StopArt t; t.goods = static_cast<Goods>(k / 3); t.what = static_cast<StopFor>(k % 3); t.seed = k; t.year = k % 2 ? 1990 : 1930; t.forward = k % 4 < 2; t.pavement = k % 5 == 0 ? 1.2 : k % 5 == 1 ? 3 : 2.4;
		t.along = [](double s) { Frame f; f.o = {60 * std::cos(s / 60), 60 * std::sin(s / 60), 2}; return f.Turned(s / 60); };
		std::vector<Placement> all = BuildStop(t).still;
		CHECK(all.size() >= 4 && all.size() == BuildStop(t).still.size(), "a stop has %zu pieces", all.size());
		for (const Placement &p : all) Corners(p, [&](V3 q) { const double x = Len(V3{q.x, q.y, 0}) - 60; CHECK(x > (q.z < 5 ? .0 : -9) && x < t.pavement + .45 && std::abs(q.y) < t.length / 2 + .4, "%s of a stop reaches %.2f %.2f with %.1f m of pavement", PieceAt(p.piece).name.c_str(), x, q.y, t.pavement); });
		for (int n : {0, 5, 12}) { std::vector<Placement> who; PoseWaiting(t, n, who); const int each = t.what == StopFor::Truck && t.goods == Goods::Heap ? 2 : 1; CHECK(who.size() == static_cast<size_t>(STOP_WAITING * each) && std::count_if(who.begin(), who.end(), [](const Placement &p) { return p.piece >= 0; }) == (t.what == StopFor::Truck && t.goods == Goods::Animals ? (n + 2) / 3 : n * each), "%d wait at a stop", n); for (const Placement &p : who) { const double x = Len(V3{p.frame.o.x, p.frame.o.y, 0}) - 60; CHECK(x > .2 && x < t.pavement + .1, "somebody waits %.2f m from the kerb", x); } }
		for (const Triangle &q : PaintStop(t).triangles) CHECK(Cross(q.p[1] - q.p[0], q.p[2] - q.p[0]).z > 0, "paint of a stop looks down");
	}
	/* Rails and wires in a bend, and lights. */
	{
		std::vector<V3> bend;
		for (int i = 0; i <= 40; i++) bend.push_back({30 * std::cos(i * .035), 30 * std::sin(i * .035), 2 + i * .03});
		Shape rails; PaveTramRails(bend, TramBed::Setts, rails);
		for (const Triangle &q : rails.triangles) for (const V3 &p : q.p) { CHECK(Cross(q.p[1] - q.p[0], q.p[2] - q.p[0]).z > 0, "tram rails look down"); const double x = std::abs(Len(V3{p.x, p.y, 0}) - 30); CHECK(x < 1.16, "tram rails reach %.2f m", x); }
		std::vector<Placement> wire; HangTramWire(bend, wire);
		double sum = 0; for (const Placement &p : wire) { sum += p.stretch.x; Corners(p, [&](V3 q) { CHECK(std::abs(Len(V3{q.x, q.y, 0}) - 30) < .06, "a tram wire is %.2f m beside its rails", Len(V3{q.x, q.y, 0}) - 30); }); }
		CHECK(std::abs(sum - 30 * 1.4) < .2, "a tram wire is %.2f m long", sum);
		TramPostArt t; t.along = [](double s) { Frame f; f.o = {s, 0, 4}; return f; }; t.free = [](double s) { return s < 10 || s > 20; };
		for (const Placement &p : BuildTramPosts(t)) Corners(p, [&](V3 q) { CHECK(!(std::abs(q.y) < 4.2 && q.z < 4 + TRAM_WIRE - .01) && (q.x < 10.3 || q.x > 19.7), "%s of a tram wire is in the way", PieceAt(p.piece).name.c_str()); });
		for (int k = 0; k < 16; k++) {
			RoadLightArt l; l.show = static_cast<RoadLightArt::Show>(k % 4); l.wide = k & 4; l.left_hand = k & 8; l.year = 1930 + k % 3 * 40; l.toy = k % 5 == 4;
			std::vector<Placement> all; PoseRoadLight(l, gate, all);
			CHECK(all.size() == (l.wide ? 10u : 5u) && MarksOf(l, gate).size() == (l.show == RoadLightArt::Show::RedAmber ? 2u : 1u) * (l.wide ? 2 : 1), "traffic lights have %zu pieces", all.size());
			for (const Placement &p : all) Corners(p, [&](V3 at) { const V3 q = inside(gate, at); CHECK(q.y * (l.left_hand ? -1 : 1) > .15 || q.z > 4.7, "%s hangs in the road", PieceAt(p.piece).name.c_str()); });
			Shape line; PaintWait(l, gate, 4, line); for (const Triangle &q : line.triangles) CHECK(Cross(q.p[1] - q.p[0], q.p[2] - q.p[0]).z > 0, "a line looks down");
		}
	}
	for (int bays = 2; bays <= 10; bays++) for (int k = 0; k < 6; k++) {
		const bool tram = k >= 4;
		BayYardArt a; a.bays = bays; a.truck = !tram && k % 2; a.tram = tram; a.seed = k + bays; a.goods = static_cast<Goods>((k + bays * 6) % 12); a.corner = gate; if (tram ? k % 2 : k >= 2) a.corner.y = a.corner.y * -1;
		const double length = BayYardLong(bays, tram), bend = tram ? 10 : 7, front = tram ? 9 : 2.5, nose = front + bend, tail = nose + (tram ? 28.5 : 19), first = 3 * bend, last = first + 5 * (bays - 1);
		for (const Placement &p : BuildBayYard(a).still) Corners(p, [&](V3 at) {
			const V3 q = inside(a.corner, at);
			const char *name = PieceAt(p.piece).name.c_str();
			CHECK(q.x > -.02 && q.x < tail + 11 + (tram ? 3 : 0) && q.y > 2.9 && q.y < length - 2.6, "%s of a yard with %d bays reaches %.2f %.2f", name, bays, q.x, q.y);
			if (q.z < .13 || q.z > 4.3) return;
			/* The ways of rv::BayLine, 1.3 m to each side, with some room in the bends. */
			CHECK(!(std::abs(q.y - bend) < 1.6 && q.x < tail + 5.5), "%s stands on the way in, at %.2f %.2f", name, q.x, q.y);
			CHECK(!(std::abs(q.x - tail - bend) < 1.5 && q.y > bend + 1 && q.y < last - 3), "%s stands on the lane at the back, at %.2f %.2f", name, q.x, q.y);
			CHECK(!(std::abs(q.x - front) < 1.5 && q.y > first - 3 && q.y < last + (tram ? 15 : 9)), "%s stands on the lane at the front, at %.2f %.2f", name, q.x, q.y);
			const double off = std::abs(std::remainder(q.y - first, 5.0));
			if (tram && q.z > TRAM_WIRE - .01) return;
			if (q.y > first - 2 && q.y < last + 2) CHECK(!(off < 1.35 && q.x > nose - .5 && q.x < tail + .5), "%s stands in a bay, at %.2f %.2f", name, q.x, q.y);
			/* The bend into the last bay, and out of it. */
			const double back = std::hypot(q.y - (last - bend), q.x - tail), out = std::hypot(q.y - (last + bend), q.x - nose);
			CHECK(!(q.y > last - bend && q.x > tail && std::abs(back - bend) < 1.45), "%s stands in the last bend, at %.2f %.2f", name, q.x, q.y);
			CHECK(!(q.y < last + bend && q.y > last && q.x < nose && std::abs(out - bend) < 1.45), "%s stands in the way out, at %.2f %.2f", name, q.x, q.y);
		});
		for (const Triangle &q : PaveBayYard(a).triangles) CHECK(Cross(q.p[1] - q.p[0], q.p[2] - q.p[0]).z > -1e-9, "the ground of a yard looks down");
	}
}

static void Canals()
{
	/* A canal in a bend. Nothing may stand where ships go, and it looks the same each time. */
	auto bend = [](double s) { Frame f; const double a = s / 120; f.o = {120 * std::sin(a), 120 - 120 * std::cos(a), 5}; f.x = {std::cos(a), std::sin(a), 0}; f.y = {-std::sin(a), std::cos(a), 0}; return f; };
	CanalArt c;
	c.along = bend; c.to = 260; c.seed = 9; c.ground = [](double, double) { return 5.6; };
	const CanalLook one = BuildCanal(c), two = BuildCanal(c);
	CHECK(one.still.size() > 200 && one.still.size() == two.still.size(), "A canal has %zu and %zu pieces", one.still.size(), two.still.size());
	for (size_t i = 0; i < one.still.size(); i++) {
		const Placement &p = one.still[i];
		const double off = std::abs(120 - Len(V3{p.frame.o.x, p.frame.o.y - 120, 0}));
		CHECK(off > 6 && off < 20.5, "%s stands %.1f m from the middle of a canal", PieceAt(p.piece).name.c_str(), off);
		CHECK(Len(p.frame.o - two.still[i].frame.o) < 1e-9, "A canal looks different the second time");
	}
	/* Locks that go up, down, and hardly at all. */
	for (double rise : {6.0, -3.0, .4}) {
		LockArt l;
		l.middle.o = {50, 20, 77}; l.before = 10; l.after = 10 + rise; l.seed = 3;
		const double low = std::min(l.before, l.after), high = std::max(l.before, l.after), up = rise > 0 ? 1 : -1;
		size_t count = 0;
		for (double open : {0.0, .4, 1.0}) {
			std::vector<Placement> gates;
			PoseLock(l, open, open, gates);
			if (count == 0) count = gates.size();
			CHECK(gates.size() == count, "Gates have %zu pieces instead of %zu", gates.size(), count);
			V3 tips[2]; int n = 0;
			for (const Placement &p : gates) if ((p.piece == piece::LOCK_GATE_TOP || p.piece == piece::LOCK_GATE_TOP_RIGHT) && n < 2) tips[n++] = p.frame.At({6.677, 0, 0});
			CHECK(std::abs(tips[0].z - high - CANAL_BANK) < 1e-9, "The gates are at %.2f", tips[0].z);
			if (open == 0) CHECK(Len(tips[0] - tips[1]) < .02 && std::abs(tips[0].x - (50 + up * (-45 + 2.28))) < .02, "Closed gates end at %.2f, %.2f and %.2f", tips[0].x, tips[0].y, tips[1].y);
			if (open == 1) CHECK(std::abs(tips[0].y - tips[1].y) > 2 * LOCK_HALF + .4, "Open gates are in the way");
		}
		double area = 0;
		for (const WaterPatch &w : LockWater(l, low + 1)) {
			const V3 a = Cross(w.corner[1] - w.corner[0], w.corner[2] - w.corner[0]), b = Cross(w.corner[2] - w.corner[0], w.corner[3] - w.corner[0]);
			CHECK(a.z > 0 && b.z > 0, "Water of a lock is upside down");
			area += (a.z + b.z) / 2;
		}
		CHECK(area > 110 * 12 && area < 110 * 15, "Water of a lock is %.0f square metres", area);
		/* At the lower end the steps lie on the land that the rules make: 1 m lower for each 3 m, with points each 2 m. */
		CHECK(LockReach(l, up > 0) == LOCK_LONG / 2 && LockReach(l, up < 0) < LOCK_LONG / 2 + 3 * 6.0 + 1.6, "A lock reaches %.1f m", LockReach(l, up < 0));
		std::vector<Placement> steps;
		for (const Placement &p : BuildLock(l).still) if (p.piece == piece::LOCK_STAIR) steps.push_back(p);
		for (const Placement &p : steps) CHECK((p.frame.o.y - 20) * p.frame.x.y > 0, "A step below a lock looks to the water");
		for (double d = .5; d < LockReach(l, up < 0) - LOCK_LONG / 2; d += .25) for (double k : {-1.0, 1.0}) {
			double top = -1e9;
			for (const Placement &p : steps) { const V3 q = p.frame.o - V3{50 - up * (LOCK_LONG / 2 + d), 20, 0}; if (q.y * k > 0 && std::abs(q.x) <= p.stretch.y / 2 + .001) top = std::max(top, p.frame.o.z); }
			const double land = std::max(low, high - std::max(0.0, d - 1) / 3) + CANAL_BANK;
			CHECK(top > land - .01 && top < land + .75, "Steps below a lock lie at %.2f and the land at %.2f", top, land);
		}
		for (const Placement &p : BuildLock(l).still) {
			const V3 q = p.frame.o - V3{50, 20, 0};
			const bool below = q.z < high - CANAL_DEEP + .01;
			CHECK(std::abs(q.y) >= LOCK_HALF - .01 || below, "%s stands in a lock", PieceAt(p.piece).name.c_str());
			CHECK(q.x < LockReach(l, true) + .01 && q.x > -LockReach(l, false) - .01 && std::abs(q.y) < 23, "%s lies outside a lock", PieceAt(p.piece).name.c_str());
		}
	}
	/* Aqueducts: pillars only where they may stand, and arches only between their own pillars. */
	for (int k = 0; k < static_cast<int>(AqueductArt::Style::End); k++) {
		AqueductArt a;
		a.style = static_cast<AqueductArt::Style>(k);
		a.along = bend; a.to = 160; a.ground = [](double, double) { return -30.0; };
		const size_t free = BuildAqueduct(a).still.size();
		CHECK(free > 100, "An aqueduct has %zu pieces", free);
		a.free = [](double s) { return s < 70 || s > 84; };
		const BridgeLook look = BuildAqueduct(a);
		CHECK(!look.pillars.empty(), "An aqueduct has no pillars");
		for (double s : look.pillars) CHECK(a.free(s), "A pillar of an aqueduct stands at %.1f", s);
	}
}

static void Boats()
{
	for (int k = 0; k < static_cast<int>(Boat::End); k++) {
		const Boat boat = static_cast<Boat>(k);
		const BoatSize size = SizeOf(boat);
		const std::string name = PieceAt(BodyPiece(boat)).name;
		/* No ship is larger than the rules say, but almost as long. */
		V3 low{1e9, 1e9, 1e9}, high{-1e9, -1e9, -1e9};
		for (const Triangle &t : MakePiece(BodyPiece(boat)).triangles) for (const V3 &p : t.p) { low = {std::min(low.x, p.x), std::min(low.y, p.y), std::min(low.z, p.z)}; high = {std::max(high.x, p.x), std::max(high.y, p.y), std::max(high.z, p.z)}; }
		CHECK(high.x <= size.length / 2 + .01 && high.x > size.length * .47, "%s ends at %.2f instead of %.2f", name.c_str(), high.x, size.length / 2);
		CHECK(low.x >= -size.length * .55 - 2.5 && low.x < -size.length * .46, "%s begins at %.2f", name.c_str(), low.x); // Only its flag may be further back.
		CHECK(high.y <= size.beam / 2 + .12 && low.y >= -size.beam / 2 - .12, "%s is %.2f wide instead of %.2f", name.c_str(), high.y - low.y, size.beam);
		CHECK(high.z <= size.high + .01, "%s is %.2f high instead of %.2f", name.c_str(), high.z, size.high);
		CHECK(low.z >= -size.draught - .01, "%s goes %.2f deep", name.c_str(), low.z);
		for (int g = 0; g <= static_cast<int>(Goods::Safe); g++) {
			size_t count = 0;
			for (double fill : {0.0, .35, 1.0}) {
				BoatArt b;
				b.boat = boat; b.look = static_cast<Goods>(g); b.fill = fill; b.time = fill * 50; b.travelled = fill * 99; b.cranes = fill * 40; b.side = fill > .5 ? 1 : -1; b.running = fill > 0;
				std::vector<Placement> out;
				PoseBoat(b, {}, out);
				if (count == 0) count = out.size();
				CHECK(out.size() == count, "%s has %zu pieces instead of %zu", name.c_str(), out.size(), count);
				for (const Placement &p : out) CHECK(p.piece == -1 || (std::abs(p.frame.o.x) < size.length / 2 && std::abs(p.frame.o.y) < size.beam / 2 && p.frame.o.z < size.high), "%s of %s is outside", PieceAt(p.piece).name.c_str(), name.c_str());
			}
		}
		CHECK(MarksOf(boat).size() > 5, "%s has too few marks", name.c_str());
	}
}

static void Docks()
{
	/* Stores of all worlds stand side by side every 8 m: their walls keep to that. */
	for (int i = piece::PORT_STORE_LOG; i <= piece::PORT_STORE_TOY; i++) {
		double wall = 0, eaves = 0;
		for (const Triangle &t : MakePiece(i).triangles) for (const V3 &q : t.p) { double &most = q.z < 3.5 ? wall : eaves; most = std::max(most, std::abs(q.y)); }
		CHECK(wall < 4.03 && eaves < 4.5, "%s is wider than its place: walls %.2f, roof %.2f", PieceAt(i).name.c_str(), wall, eaves);
	}
	struct Size { double length, land; };
	const Size sizes[] = {{60, 14}, {130, 22}, {240, 34}};
	for (int k = 0; k < 3; k++) for (double pier : {8.0, 47.0, 110.0}) {
		DockArt d;
		d.size = k + 1; d.length = sizes[k].length; d.shore = sizes[k].land; d.deep = d.shore + pier; d.seed = k * 10 + static_cast<uint64_t>(pier); d.busy = 1;
		const WorksLook look = BuildDock(d, {}), again = BuildDock(d, {});
		CHECK(look.still.size() == again.still.size() && look.still.size() > 60 && look.still.size() < 3500, "A dock has %zu pieces", look.still.size());
		for (const Placement &p : look.still) CHECK(p.frame.o.x <= .01 && p.frame.o.x > -d.deep - .01 && std::abs(p.frame.o.y) <= d.length / 2 + .01, "%s of a dock is outside", PieceAt(p.piece).name.c_str());
		/* With life: both free sides of the stores are dressed, and the ways are free of goods and stores. */
		d.life = true;
		const WorksLook busy = BuildDock(d, {});
		CHECK(!busy.crew.empty() && busy.ways.size() >= 1 && std::any_of(busy.still.begin(), busy.still.end(), [](const Placement &p) { return p.piece == piece::HARBOUR_SIDE || p.piece == piece::HARBOUR_SIDE_HIGH; }), "A dock has %zu people and %zu ways", busy.crew.size(), busy.ways.size());
		const auto stands = [](int i) { return i == piece::CARGO || i == piece::CRATES || i == piece::SACKS || i == piece::NET_RACK || i == piece::CONTAINER || i == piece::STEEL_STACK || i == piece::PLATFORM_LAMP || i == piece::STALL || i == piece::PARASOL; };
		for (const WorksWay &w : busy.ways) for (int q = 0; q <= 60; q++) { const V3 at = Mix(w.line.front(), w.line.back(), q / 60.0); for (const Placement &p : busy.still) { const V3 off = p.frame.o - at; CHECK(!(stands(p.piece) && std::hypot(off.x, off.y) < 1.3) && !((p.piece == piece::HARBOUR_SHED || p.piece == piece::HARBOUR_STORE) && std::abs(off.x) < 6.2 && std::abs(off.y) < 4.2), "A way of a dock goes through %s", PieceAt(p.piece).name.c_str()); } }
		for (const Crew &c : busy.crew) CHECK(c.at.o.x < -.5 && c.at.o.x > -d.deep && std::abs(c.at.o.y) < d.length / 2, "Somebody at a dock stands in the water");
		d.life = false;
		/* In each world the same pieces at the same places, only other houses. */
		for (int world = 0; world < 4; world++) {
			d.clime = world == 0 ? Clime::Cold : world == 3 ? Clime::Toy : Clime::Hot; d.dry = world != 2;
			const WorksLook other = BuildDock(d, {}); int houses = 0;
			for (const Placement &p : other.still) { houses += p.piece == piece::PORT_STORE_LOG + world || p.piece == piece::PORT_OFFICE_LOG + world; CHECK(p.piece != piece::HARBOUR_SHED && p.piece != piece::HARBOUR_STORE && p.piece != piece::HARBOUR_HOUSE, "World %d has a mild house at a dock", world); }
			CHECK(other.still.size() == look.still.size() && houses > 0, "A dock of world %d has %zu pieces and %d houses", world, other.still.size(), houses);
		}
		d.clime = Clime::Mild; d.dry = true;
		/* With land around it: what grows stands outside its walls and on the ground, and nothing else does. */
		d.ground = [&](double x, double) { return x < -d.deep + d.shore ? -.3 : -.3 - (x + d.deep - d.shore) * .5; };
		int wild = 0;
		for (const Placement &p : BuildDock(d, {}).still) if (p.frame.o.x < -d.deep || std::abs(p.frame.o.y) > d.length / 2 + .01) { wild++; CHECK(std::abs(p.frame.o.z - d.ground(p.frame.o.x, p.frame.o.y)) < .05 && p.frame.o.z < 0, "%s beside a dock floats", PieceAt(p.piece).name.c_str()); }
		if (k == 0) for (const Placement &p : look.still) CHECK(p.piece != piece::BOAT && ((p.piece != piece::ROW_BOAT && p.piece != piece::FISHING_BOAT) || p.frame.o.z <= -DOCK_ABOVE), "A boat lies on the planks of a landing");
		CHECK(wild > 10 && wild < 200, "%d plants and stones around a dock", wild);
		size_t count = 0;
		for (double work : {0.0, 3.0, 35.0}) {
			std::vector<Placement> cranes;
			PoseDockCranes(d, {}, work, cranes);
			if (work == 0) { count = cranes.size(); for (const Placement &p : cranes) CHECK(p.frame.o.x < -1, "A crane at rest reaches over the water"); }
			CHECK(cranes.size() == count && (count > 0) == (k == 2), "A dock has %zu pieces of cranes", cranes.size());
		}
	}
	for (double slip : {32.0, 62.0, 134.0}) for (int world = 0; world < 5; world++) {
		ShipyardArt y;
		y.slip = slip; y.clime = std::array{Clime::Mild, Clime::Cold, Clime::Hot, Clime::Hot, Clime::Toy}[world]; y.dry = world == 2;
		for (const Placement &p : BuildShipyard(y, {}).still) CHECK(p.frame.o.x > -SHIPYARD_BACK - .01 && p.frame.o.x <= slip + .5 && std::abs(p.frame.o.y) <= SHIPYARD_HALF && (std::abs(p.frame.o.y) > 14 || p.frame.o.x < 0 || p.piece == piece::SLIPWAY), "%s of a shipyard is outside", PieceAt(p.piece).name.c_str());
	}
}

static void Rigs()
{
	for (int k = 0; k < 6; k++) {
		const double flip = k % 2 ? -1 : 1, turn = k * 1.1;
		Frame f; f.o = {100, 50, 14}; f = f.Turned(turn);
		RigArt rig;
		rig.seed = k; rig.deep = 8 + k * 22;
		const struct { Part kind; double x, y, w, d, h; } parts[] = {{Part::Headframe, 0, 2, 11, 11, 42}, {Part::Hall, -19, -11, 18, 14, 14}, {Part::Tank, 19, 12, 8, 8, 8}, {Part::Tank, 19, -14, 8, 8, 8}, {Part::Crane, 9, -14, 5, 5, 20}, {Part::Chimney, -20, 12, 3, 3, 26}};
		for (const auto &p : parts) rig.parts.push_back({p.kind, f.At({p.x * flip, p.y, 0}), turn, p.w, p.d, p.h});
		const WorksLook a = BuildRig(rig, f), b = BuildRig(rig, f);
		CHECK(a.still.size() == b.still.size() && a.still.size() > 120 && a.still.size() < 500, "A rig has %zu pieces", a.still.size());
		CHECK(a.moving.size() == 3, "A rig has %zu moving parts", a.moving.size());
		CHECK(a.ways.size() >= 2 && a.crew.size() == 5, "On a rig are %zu ways and %zu people", a.ways.size(), a.crew.size());
		std::vector<V3> feet; for (const Crew &c : a.crew) feet.push_back(c.at.o);
		for (const WorksWay &w : a.ways) { CHECK(Len(w.line.back() - w.line.front()) > 9, "A way on a rig is short"); for (size_t i = 0; i + 1 < w.line.size(); i++) for (double t : {0.0, .5, 1.0}) feet.push_back(Mix(w.line[i], w.line[i + 1], t)); }
		for (const V3 &q : feet) {
			CHECK(std::abs(q.z - f.o.z) < .01 && std::abs(Dot(q - f.o, f.x)) < RIG_HALF_WIDE - .9 && std::abs(Dot(q - f.o, f.y)) < RIG_HALF_DEEP - .9, "Somebody on a rig is over the water");
			for (const WorksPart &p : rig.parts) { const V3 d = q - p.at; Frame g = Frame{}.Turned(p.turn); CHECK(std::abs(Dot(d, g.x)) > p.width / 2 + .3 || std::abs(Dot(d, g.y)) > p.depth / 2 + .3, "Somebody on a rig is in a building"); }
			for (const Placement &p : a.still) if (p.piece == piece::CONTAINER || p.piece == piece::RIG_LAMP) CHECK(Len(q - p.frame.o) > (p.piece == piece::CONTAINER ? 1.9 : 1), "Somebody on a rig is in %s", PieceAt(p.piece).name.c_str());
		}
		const Frame pad = RigPad(rig, f);
		for (const Placement &p : a.still) {
			const V3 q = p.frame.o - f.o;
			CHECK(std::abs(Dot(q, f.x)) <= RIG_LANDING / 2 && std::abs(Dot(q, f.y)) <= RIG_HALF_DEEP + 6.01, "%s of a rig is outside", PieceAt(p.piece).name.c_str());
			const V3 to = p.frame.o - pad.o;
			CHECK(p.piece == piece::HELIPAD || p.piece == piece::RIG_PAD_LEGS || p.frame.o.z < pad.o.z - 3 || std::hypot(to.x, to.y) > 12.5, "%s stands where helicopters land", PieceAt(p.piece).name.c_str());
		}
	}
}

static void Airports()
{
	constexpr int LEVEL[] = {0, 0, 1, 2, 0, 2}, STAND[] = {0, 1, 2, 2, 0, 2};
	/* The same airport in all sizes, with a runway that is crossed by nothing. */
	for (int size = 0; size < 6; size++) {
		AirportArt a;
		a.field = static_cast<Field>(size);
		a.runways = {{{{-200, -400, 5}, {-200, 400, 9}}, 45}};
		a.taxiways = {{{{-200, -300, 5.5}, {-100, -300, 5.5}, {-60, -200, 6}, {-60, 200, 8}}, 18}, {{{-60, 0, 7}, {-200, 0, 7}}, 18}};
		a.stands = {{{0, -40, 7}, 0, LEVEL[size]}, {{0, 40, 7}, 0, LEVEL[size]}};
		a.terminals = {{{12, 0, 7}, Pi, 132}}; a.towers = {{{30, 100, 7}, Pi, 0}}; a.hangars = {{{0, 160, 7}, Pi, LEVEL[size]}}; a.pads = {{{0, -120, 7}, 1, 0}};
		const Shape ground = PaveAirport(a);
		CHECK(ground.triangles.size() > 20 && ground.triangles.size() < 20000, "The ground of an airport has %zu triangles", ground.triangles.size());
		for (const Triangle &t : ground.triangles) { const V3 n = Cross(t.p[1] - t.p[0], t.p[2] - t.p[0]); if (n.z <= 0) { CHECK(false, "Ground of airport %d looks down at %.1f %.1f", size, t.p[0].x, t.p[0].y); break; } }
		const WorksLook look = BuildAirport(a), again = BuildAirport(a);
		CHECK(look.still.size() == again.still.size() && look.still.size() > 20 && look.still.size() < 700, "An airport has %zu pieces", look.still.size());
		for (const Placement &p : look.still) if (p.piece >= piece::STRIP_LAMP && p.piece <= piece::GLIDE_LAMP && p.piece != piece::STRIP_LAMP_END) { const V3 q = p.frame.o; CHECK(std::abs(q.x + 200) > 22.5 || std::abs(q.y) > 400, "%s stands on the runway", PieceAt(p.piece).name.c_str()); }
	}
	/* With life: nobody stands or walks in a building, in the bridge or on the runway, and wear stays below the lines. */
	for (int size = 0; size < 6; size++) {
		AirportArt a; a.field = static_cast<Field>(size); a.life = true;
		const StandSize z = SizeOfStand(STAND[size]); const double h = SizeOfHangar(LEVEL[size]).wide / 2;
		for (int i = 0; i < 9; i++) a.stands.push_back({{0, (i - 4) * z.wide, 0}, 0, STAND[size]});
		a.terminals = {{{STAND_STOP, 0, 0}, Pi, 9 * z.wide}}; a.hangars = {{{0, 5 * z.wide + h, 0}, Pi, LEVEL[size]}};
		const WorksLook look = BuildAirport(a);
		CHECK(look.crew.size() == 11 && look.ways.size() == (size ? 9u : 0u), "An airport has %zu people and %zu ways", look.crew.size(), look.ways.size());
		for (const WorksWay &w : look.ways) for (const V3 &q : w.line) CHECK(q.x < STAND_STOP - 1.6 && q.x > STAND_STOP - 4 && Len(w.line.back() - w.line.front()) > 6, "Somebody walks into the wall of a terminal");
		for (const Crew &c : look.crew) if (c.at.o.y < 4.6 * z.wide) CHECK(c.at.o.x < STAND_STOP - 1.6, "Somebody stands in the wall of a terminal");
		for (int world = 0; world < 4; world++) {
			AirportArt b = a; b.clime = world == 0 ? Clime::Cold : world == 3 ? Clime::Toy : Clime::Hot; b.dry = world != 2;
			const WorksLook other = BuildAirport(b); const auto own = std::count_if(other.still.begin(), other.still.end(), [](const Placement &p) { return p.piece >= piece::AIR_LODGE_LOG && p.piece <= piece::FIELD_GABLE_TOY; });
			CHECK(other.still.size() == look.still.size() && (size < 2 ? own > 0 : own == 0), "Airport %d of world %d has %zu pieces, %zu of its own", size, world, other.still.size(), static_cast<size_t>(own));
		}
		const Shape ground = PaveAirport(a); double top = 0, line = 1; int count = 0;
		for (const Triangle &t : ground.triangles) { const V3 n = Cross(t.p[1] - t.p[0], t.p[2] - t.p[0]); if (n.z <= 0) count++; (t.paint.surface == Surface::Stone ? top = std::max(top, t.p[0].z) : line = std::min(line, t.p[0].z)); }
		CHECK(count == 0 && ground.triangles.size() < 20000, "The worn ground of airport %d: %d look down, %zu triangles", size, count, ground.triangles.size());
		if (size) CHECK(top < line, "Wear at %.4f lies over the lines at %.4f", top, line);
	}
	/* Around each aircraft: the same number of pieces, nobody below the ground, and all within the stand. */
	for (int i = 0; i < static_cast<int>(Plane::End); i++) for (bool bridge : {false, true}) {
		if ((i >= static_cast<int>(Plane::Bumblebee) && i <= static_cast<int>(Plane::Whirligig)) || i == static_cast<int>(Plane::Mayfly) || i == static_cast<int>(Plane::Hawkmoth) || i == static_cast<int>(Plane::Hummingbird)) continue;
		PlaneArt plane; plane.plane = static_cast<Plane>(i);
		const PlaneSize z = SizeOf(plane.plane);
		StandArt t; t.stand.size = z.span <= 30 && z.length <= 30 ? 0 : z.span <= 44 && z.length <= 46 ? 1 : 2; t.bridge = bridge && t.stand.size > 0;
		size_t count = 0;
		for (double served : {0.0, .3, .7, 1.0}) {
			t.plane = &plane; t.served = served;
			std::vector<Placement> out; PoseStand(t, out);
			if (served == 0) { count = out.size(); t.plane = nullptr; std::vector<Placement> none; PoseStand(t, none); CHECK(none.size() == count, "An empty stand has %zu pieces instead of %zu", none.size(), count); }
			CHECK(out.size() == count, "A stand has %zu pieces instead of %zu", out.size(), count);
			for (const Placement &p : out) if (p.piece >= 0) CHECK(p.frame.o.z > -.01 && std::abs(p.frame.o.y) < SizeOfStand(t.stand.size).wide / 2 && p.frame.o.x < STAND_STOP && Len(p.frame.x) > .99 && Len(p.frame.x) < 1.01, "%s at %.1f %.1f %.1f beside %s", PieceAt(p.piece).name.c_str(), p.frame.o.x, p.frame.o.y, p.frame.o.z, PieceAt(BodyPiece(static_cast<Plane>(i))).name.c_str());
		}
	}
	for (int k = 0; k < 3; k++) for (double open : {0.0, .5, 1.0}) { std::vector<Placement> out; PoseHangar({{0, 0, 0}, 0, k}, open, {1, 1, 1}, out); CHECK(out.size() == 6, "A hangar has %zu leaves", out.size()); }
}

static void Planes()
{
	for (int i = 0; i < static_cast<int>(Plane::End); i++) {
		PlaneArt a;
		a.plane = static_cast<Plane>(i);
		const PlaneSize z = SizeOf(a.plane);
		const std::string text = PieceAt(BodyPiece(static_cast<Plane>(i))).name;
		const char *name = text.c_str();
		const bool heli = a.plane == Plane::Bumblebee || a.plane == Plane::Hoverfly || a.plane == Plane::Whirligig || a.plane == Plane::Mayfly || a.plane == Plane::Hawkmoth || a.plane == Plane::Hummingbird; // Its blades may point anywhere.
		const double more = a.plane == Plane::Hummingbird ? 1.6 : a.plane == Plane::Starling || a.plane == Plane::Pelican ? .7 : .35; // Rotors that tilt, and tails that are higher in flight.
		size_t count = 0;
		for (int pose = 0; pose < 3; pose++) {
			a.gear = pose == 2 ? 0 : 1; a.open = pose == 1; a.turns = pose * .4; a.ground = pose == 2 ? 0 : 1;
			std::vector<Placement> out;
			PosePlane(a, {}, out);
			if (pose == 0) count = out.size();
			CHECK(out.size() == count, "%s has %zu pieces", name, out.size());
			if (pose == 1) continue;
			V3 low{1e9, 1e9, 1e9}, high{-1e9, -1e9, -1e9};
			for (const Placement &p : out) if (p.piece >= 0) { const Shape made = MakePiece(p.piece); for (const Triangle &t : made.triangles) for (const V3 &v : t.p) { const V3 w = p.frame.At(v * p.scale); low = {std::min(low.x, w.x), std::min(low.y, w.y), std::min(low.z, w.z)}; high = {std::max(high.x, w.x), std::max(high.y, w.y), std::max(high.z, w.z)}; } }
			CHECK(std::max(high.x, -low.x) <= z.length / 2 + (heli ? 1.7 : .45) && (heli || high.x - low.x > z.length * .9), "%s goes from %.2f to %.2f", name, low.x, high.x);
			CHECK(std::max(high.y, -low.y) <= z.span / 2 + .05 && (heli || high.y - low.y > z.span * .85), "%s is %.2f wide", name, high.y - low.y);
			CHECK(high.z <= z.high + more && high.z > z.high * .85, "%s is %.2f high", name, high.z);
			if (pose == 0) CHECK(std::abs(low.z) < .08, "The wheels of %s are at %.2f", name, low.z);
		}
		int doors = 0;
		for (const PlaneMark &m : MarksOf(a.plane)) { doors += m.kind == PlaneMark::Kind::Door; CHECK(std::abs(m.at.x) <= z.length / 2 && std::abs(m.at.y) <= z.span / 2 && m.at.z > 0 && m.at.z < z.high, "A mark of %s is outside", name); }
		CHECK(doors == 1, "%s has %d doors", name, doors);
	}
}

/** Bridges that open: closed without a step, free of the piers while they move, and out of the way of ships when they are open. */
static bool IsBody(int i) { return IsSoft(i) || (i >= piece::BODY_GENT && i <= piece::BODY_GIRL) || (i >= piece::BODY_SUIT_A && i <= piece::BODY_STRAW) || (i >= piece::BODY_LONG && i <= piece::BODY_SCARF); }
/** People who get on and off, and who carry goods. */
static void Errands()
{
	auto shoe = [](const std::vector<Placement> &out) { double z = 1e9; for (const Placement &q : out) if (q.piece == piece::PERSON_SHIN) Corners(q, [&](V3 c) { z = std::min(z, c.z); }); return z; };
	for (int kind = 0; kind < 5; kind++) for (bool right : {true, false}) {
		PlatformSite p; p.length = 100; p.width = kind == 4 ? 7 : 4; p.seed = kind + 5; p.left = !right || kind == 4; p.right = right || kind == 4;
		p.along = [](double s) { Frame f; f.o = {0, s, 1}; return f; };
		if (kind == 1) p.stairs = {30}; if (kind == 2) p.stairs_back = {60};
		const WaitArt room = WaitOn(p); const double half = p.width / 2, k = right ? 1 : -1;
		for (int i = 0; i < 40; i++) {
			const double door = 8 + i * 2.1;
			const std::vector<V3> off = WayOffTrain(p, room, kind == 0 ? 50 : -1, door, right, i), on = WayToTrain(p, door, right, i), goods = WayOfGoods(p, room, door, right, i);
			for (const std::vector<V3> *way : {&off, &on, &goods}) for (size_t q = 1; q < way->size(); q++) CHECK(Len((*way)[q] - (*way)[q - 1]) < 14 && std::abs((*way)[q].x) < half + 1.01, "a way at a platform has a jump");
			CHECK(std::abs(off.front().x - on.back().x) < 1e-9 && off.front().x * k > half + .3, "nobody comes out of the train");
			CHECK(kind == 0 ? off.back().x * k < -half : kind == 1 || kind == 2 ? off.back().z > 6 : kind == 3 ? off.back().z < .4 : off.back().z < .4, "somebody leaves platform %d at %.1f, %.1f, %.1f", kind, off.back().x, off.back().y, off.back().z);
			for (const std::vector<V3> *way : {&on, &goods}) for (size_t q = 1; q + (way == &on ? 1 : 0) < way->size(); q++) CHECK(std::abs((*way)[q].x) < half - .2, "somebody walks beside the platform");
			Errand e; e.seed = i; e.line = off; e.begun = 100;
			LifeView v; v.soft = false; v.far = 1e9; std::vector<Placement> out;
			v.seconds = 99; CHECK(PoseErrand(e, v, out) && out.empty(), "somebody is there too early");
			v.seconds = 101.5; CHECK(PoseErrand(e, v, out) && std::abs(shoe(out) - 1.01) < .05, "feet at %.2f", shoe(out));
			v.seconds = 1000; out.clear(); CHECK(!PoseErrand(e, v, out) && out.empty(), "somebody never arrives");
			e.line = goods; e.carry = piece::SACK_LOAD; int full = 0, free = 0;
			for (int t = 0; t < 60; t++) { out.clear(); v.seconds = 100 + t; CHECK(PoseErrand(e, v, out), "a worker is gone"); (out.back().piece == piece::SACK_LOAD ? full : free)++; CHECK(std::abs(shoe(out) - 1.01) < .05, "feet at %.2f", shoe(out)); }
			CHECK(full > 10 && free > 10, "a worker carries %d times and goes back %d times", full, free);
		}
	}
	for (int c = 0; c < static_cast<int>(Car::End); c++) for (const CarDoor &d : DoorsOf(static_cast<Car>(c))) {
		CHECK(std::abs(d.x) < SizeOf(static_cast<Car>(c)).length / 2 - 1, "a door beside car %d", c);
		CarArt a; a.car = static_cast<Car>(c); std::vector<Placement> out;
		PoseCarDoors(a, {}, true, 0, out); CHECK(out.empty(), "a shut door is there twice");
		for (bool left : {true, false}) { out.clear(); PoseCarDoors(a, {}, left, 1, out); CHECK(!out.empty(), "car %d has no doors", c); for (const Placement &q : out) Corners(q, [&](V3 p) { const double y = left ? p.y : -p.y; CHECK(y > 1.4 && y < 2.55 && p.z > 1 && p.z < 3.3, "a door of car %d is at %.2f, %.2f", c, y, p.z); }); }
	}
	/* Who waits stays where they are, and far away nothing moves. */
	{
		std::vector<Placement> all; for (int i = 0; i < 20; i++) { Frame f; f.o = {0, i * .8, 0}; all.push_back({piece::WAITER_A + i % 4, f, 1, {1, .5, .5}}); } all.push_back({-1, {}});
		LifeView v; v.soft = false; v.far = 1e6; std::vector<Placement> a, b;
		for (int t = 0; t < 300; t += 7) { a.clear(); v.seconds = t; PoseWaiters(all, v, 3, a); int one = 0, whole = 0; for (const Placement &q : a) { one += q.piece >= piece::WAITER_A && q.piece <= piece::WAITER_D; whole += IsBody(q.piece); CHECK(q.piece >= 0 && std::abs(q.frame.o.x) < 1, "somebody who waits walks away"); } CHECK(one == 17 && whole == 3, "%d and %d wait", one, whole); }
		v.far = 1; v.eye = {0, 900, 0}; a.clear(); PoseWaiters(all, v, 3, a); v.seconds = 5; PoseWaiters(all, v, 3, b); CHECK(a.size() == 20 && b.size() == 20, "somebody is missing"); for (int i = 0; i < 20; i++) CHECK(Len(a[i].frame.x - b[i].frame.x) == 0, "somebody moves far away");
	}
	for (int size = 1; size <= 3; size++) { DockArt d; d.size = size; d.deep = size * 20; const std::vector<V3> off = WayOffShip(d, {}, {-.7, 9, .05}, {3, 9, .8}, 5), on = WayToShip(d, {}, {-.7, 9, .05}, {3, 9, .8}, 5); CHECK(off.back().x < -d.deep + 2 && Len(on.back() - off.front()) < 1e-9, "nobody reaches the land"); }
	{ Frame door; door.x = {0, -1, 0}; door.y = {1, 0, 0}; const std::vector<V3> off = WayOffBay(door, {1, 0, 0}, 2, 4), on = WayToBay(door, {1, 0, 0}, 4); CHECK(off.back().x > 10 && off[1].y < -.4 && off[1].y > -.7 && on.back().y > 0, "a way in a yard is wrong"); }
	int doors = 0;
	for (int r = 0; r < static_cast<int>(Road::End); r++) {
		RoadArt a; a.road = static_cast<Road>(r); std::vector<V3> holds; for (double h : HoldsOf(a.road)) holds.push_back({-h, 0, 0});
		for (const Frame &d : DoorsOf(a, holds)) { doors++; CHECK(d.o.y < -1 && d.o.y > -1.4 && d.x.y < -.99 && d.o.x < 0 && d.o.x > -36, "a door of road vehicle %d is at %.2f, %.2f", r, d.o.x, d.o.y); }
	}
	CHECK(doors > 20, "only %d doors", doors);
	/* Every shop has a door to the street, in each world. */
	for (Clime clime : {Clime::Mild, Clime::Cold, Clime::Hot, Clime::Toy}) for (bool dry : {true, false}) for (Town kind : {Town::Shop, Town::Inn}) {
		TownArt a; a.kind = kind; a.seed = 9; a.clime = clime; a.dry = dry; a.varied = a.halls = true; a.floors = 2;
		const std::vector<Placement> all = BuildTown(a).still;
		CHECK(std::any_of(all.begin(), all.end(), [](const Placement &q) { return IsFrontDoor(q.piece) && q.frame.x.x > .9 && q.frame.o.z < 1.2; }), "a shop without a door in world %d", static_cast<int>(clime));
	}
}

static void Life()
{
	LifeView v; v.soft = false; v.far = 1e6; // Shins and feet of their own: SoftPeople looks at the others.
	/* Feet stay on the ground, and nobody leaves the pavement. */
	Pavement p; p.length = 60; p.people = 12; p.seed = 3;
	p.along = [](double s) { Frame f; f.o = {0, s, s * .04}; return f; };
	auto body = [](const Placement &q) { return IsBody(q.piece); };
	for (bool doors : {false, true}) for (double rain : {0.0, 1.0}) {
		if (doors) p.doors = {{4, 3.2}, {18, 3.2}, {33, 3.4}, {51, 3.2}};
		v.rain = rain;
		double high = -1, low = 1, left = 1e9, right = -1e9; int seen = 0, umbrellas = 0, steps = 0;
		std::map<int, V3> last;
		for (int k = 0; k < 160; k++) {
			v.seconds = 1000 + k * 1.37;
			std::vector<Placement> out; PoseWalkers(p, v, out);
			double foot = 1e9; bool open = false;
			for (const Placement &q : out) {
				if (body(q)) { seen++; open = false; foot = 1e9; steps = 0; left = std::min(left, q.frame.o.x); right = std::max(right, q.frame.o.x); }
				if (q.piece == piece::UMBRELLA) umbrellas++;
				if (q.piece == piece::PERSON_SHIN) { Corners(q, [&](V3 c) { foot = std::min(foot, c.z - c.y * .04); }); if (++steps == 2) { high = std::max(high, foot); low = std::min(low, foot); } }
				CHECK(q.piece >= 0 && std::isfinite(q.frame.o.x + q.frame.o.y + q.frame.o.z) && std::abs(Len(q.frame.x) - 1) < 1e-6 && std::abs(Dot(q.frame.z, Cross(q.frame.x, q.frame.y)) - 1) < 1e-6, "a part of a person is bent");
			}
			(void)open;
		}
		CHECK(seen > 600 && low > -.035 && high < .035, "feet are between %.2f and %.2f m, %d people", low, high, seen);
		CHECK(left > p.from - .35 && right < (doors ? 3.5 : p.to + .6), "people walk from %.2f to %.2f m", left, right);
		CHECK((umbrellas > 0) == (rain > 0), "%d umbrellas", umbrellas);
	}
	/* Nothing jumps: at most as far in a frame as its speed allows. Those who go in or out of a door may come and go there only. */
	v.rain = 0;
	for (int what = 0; what < 4 + static_cast<int>(Animal::End); what++) {
		auto pose = [&](double t) {
			std::vector<Placement> out; v.seconds = t;
			if (what == 0) { p.doors.clear(); PoseWalkers(p, v, out); }
			else if (what == 1) { Pavement c = p; c.from = -1; c.to = 1; PoseCyclists(c, v, out); }
			else if (what == 2) { Gathering g; g.people = 16; g.seed = 9; PoseGathering(g, v, out); }
			else if (what == 3) PoseSitter({}, 4, v, out);
			else { Herd h; h.kind = static_cast<Animal>(what - 4); h.count = 7; h.seed = 5; PoseAnimals(h, v, out); }
			return out;
		};
		constexpr double DT = 1 / 60.0;
		double worst = 0, wide = 0; int changes = 0;
		std::vector<Placement> before = pose(500);
		CHECK(!before.empty(), "nobody is there (%d)", what);
		for (int k = 1; k < 9000; k++) {
			std::vector<Placement> now = pose(500 + k * DT);
			if (now.size() == before.size()) for (size_t i = 0; i < now.size(); i++) { if (now[i].piece != before[i].piece) { changes++; continue; } worst = std::max(worst, Len(now[i].frame.o - before[i].frame.o) / DT); }
			else changes++;
			for (const Placement &q : now) wide = std::max(wide, std::hypot(q.frame.o.x, q.frame.o.y));
			before = std::move(now);
		}
		const double limit = what < 4 ? (what == 1 ? 16 : what == 2 ? 14 : 7) : 26;
		CHECK(worst < limit && changes < 60, "something moves %.1f m in a second, with %d changes (%d)", worst, changes, what);
		if (what >= 4 && what - 4 != static_cast<int>(Animal::Pigeons)) CHECK(wide < 25, "animals go %.1f m far (%d)", wide, what - 4);
	}
	/* Far away there is nobody, and at night few. */
	std::vector<Placement> out;
	v.eye = {0, 2000, 0}; v.far = 100; v.seconds = 50; PoseWalkers(p, v, out); CHECK(out.empty(), "people are drawn far away");
	v.eye = {}; v.busy = [](double) { return 0.0; }; PoseWalkers(p, v, out); Gathering g; PoseGathering(g, v, out); CHECK(out.empty(), "people are out at night"); v.busy = nullptr;
	/* The map: the same each time, not too many, and nobody on foot in the sea. */
	int herds = 0, wet = 0, deer = 0;
	for (int x = -20; x < 20; x++) for (int y = -20; y < 20; y++) {
		LifeSpot s; s.trees = (x & 3) * .3; s.water = y < -14 ? .9 : y < -8 ? .1 : 0;
		const std::vector<Herd> all = AnimalsIn(x, y, s), again = AnimalsIn(x, y, s);
		herds += static_cast<int>(all.size());
		for (const Herd &h : all) deer += h.kind == Animal::Deer;
		CHECK(all.size() == again.size() && all.size() <= 2 && (all.empty() || all[0].middle.x == again[0].middle.x), "animals change");
		for (const Herd &h : all) { if (s.water > .5) wet += h.kind < Animal::Gulls; CHECK(h.middle.x > x * LIFE_CELL && h.middle.x < (x + 1) * LIFE_CELL && h.middle.y > y * LIFE_CELL && h.middle.y < (y + 1) * LIFE_CELL, "animals live elsewhere"); }
	}
	CHECK(herds > 400 && herds < 1500 && wet == 0, "%d herds, %d in the sea", herds, wet);
	/* 840 squares with trees, of which 280 are dense. */
	CHECK(deer > 60 && deer < 145, "%d herds of deer", deer);
	/* The time it takes for a busy street. */
	p.people = 200; v.far = 1e6; size_t parts = 0;
	const auto begin = std::chrono::steady_clock::now();
	for (int k = 0; k < 50; k++) { out.clear(); v.seconds = k; PoseWalkers(p, v, out); parts = out.size(); }
	std::printf("200 walkers: %d parts, %.2f ms\n", static_cast<int>(parts), std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count() / 50);
}

/** People who fit the place: as many and as heavy as elsewhere, in clothes of the time, and nobody changes them in the street. */
static void PlaceFolk()
{
	using namespace piece;
	auto body = [](const Placement &q) { return IsBody(q.piece); };
	std::map<int, size_t> heavy;
	for (int i = BODY_GENT; i <= BODY_SCARF; i++) if (IsBody(i)) heavy[i] = MakePiece(i).triangles.size();
	Pavement p; p.length = 100; p.people = 40; p.seed = 3; p.along = [](double s) { Frame f; f.o = {0, s, 0}; return f; }; p.doors = {{8, 3.2}, {30, 3.2}, {61, 3.4}, {90, 3.2}};
	Gathering g; g.people = 30; g.seed = 4;
	struct Count { int people = 0, office = 0, straw = 0, walk = 0; size_t parts = 0, triangles = 0; };
	auto count = [&](Folk folk, int year, double hour, bool cold, LifeLand land = LifeLand::Mild) {
		Count c; LifeView v; v.soft = false; v.far = 1e6; v.folk = folk; v.year = year; v.cold = cold; v.land = land; v.hour = [hour](double) { return hour; };
		for (int k = 0; k < 40; k++) {
			v.seconds = 500 + k * 11; std::vector<Placement> all; PoseWalkers(p, v, all); const size_t walk = all.size(); PoseGathering(g, v, all);
			double foot = 1e9;
			for (const Placement &q : all) {
				if (q.piece == PERSON_SHIN) Corners(q, [&](V3 at) { foot = std::min(foot, at.z); });
				if (!body(q)) continue;
				c.people++; c.triangles += heavy[q.piece]; c.office += q.piece >= BODY_SUIT_A && q.piece <= BODY_SMART; c.walk += &q < all.data() + walk && q.piece >= BODY_SUIT_A && q.piece <= BODY_SMART; c.straw += q.piece == BODY_STRAW;
			}
			CHECK(std::abs(foot) < .04, "feet at %.2f m (folk %d)", foot, static_cast<int>(folk));
			c.parts += all.size();
		}
		return c;
	};
	const Count city = count(Folk::City, 1995, 9, false), rush = count(Folk::Office, 1995, 8, false), night = count(Folk::Office, 1995, 23, false), old = count(Folk::Office, 1930, 8, false), farm = count(Folk::Country, 1995, 9, false), frost = count(Folk::Office, 1995, 8, true), winter = count(Folk::Country, 1995, 9, true, LifeLand::North);
	std::printf("people of a place: %d; parts %zu, offices %zu, country %zu; triangles of bodies %zu, %zu, %zu\n", city.people, city.parts, rush.parts, farm.parts, city.triangles, rush.triangles, farm.triangles);
	for (const Count &c : {rush, night, old, farm, winter}) CHECK(std::abs(c.people - city.people) < city.people * .15 && c.parts < city.parts * 1.05 && c.triangles < city.triangles * 1.1, "a crowd costs more: %d people, %zu parts, %zu triangles", c.people, c.parts, c.triangles);
	CHECK(city.office + city.straw == 0 && rush.office > rush.people * .35 && night.walk < rush.walk * .85 && old.office == 0, "in suits: %d, %d by day, %d by night, %d in 1930", city.office, rush.walk, night.walk, old.office);
	CHECK(frost.office > rush.office * .5, "in suits in winter: %d, otherwise %d", frost.office, rush.office);
	CHECK(farm.straw > farm.people * .15 && farm.office == 0 && winter.straw == 0, "straw hats: %d in summer, %d in winter", farm.straw, winter.straw);
	/* The hour goes on while they walk: whoever is still at the same place wears the same. */
	LifeView v; v.far = 1e6; v.year = 1995; v.folk = Folk::Office; v.hour = [](double s) { return std::fmod(s / 60, 24.0); };
	std::vector<Placement> before; int changed = 0;
	for (int k = 0; k < 14400; k++) {
		if (k == 7200) { p.doors.clear(); before.clear(); }
		v.seconds = 5000 + k * .1; std::vector<Placement> now; PoseWalkers(p, v, now); std::erase_if(now, [&](const Placement &q) { return !body(q); });
		for (const Placement &a : before) for (const Placement &b : now) changed += Len(a.frame.o - b.frame.o) < .2 && Dot(a.frame.x, b.frame.x) > .99 && Len(a.tint - b.tint) > .01 && std::none_of(now.begin(), now.end(), [&](const Placement &q) { return q.piece == a.piece && Len(q.tint - a.tint) < .01 && Len(q.frame.o - a.frame.o) < .3; });
		before = std::move(now);
	}
	CHECK(changed == 0, "%d people changed clothes in the street", changed);
	/* Who waits. */
	std::vector<Placement> wait, out; for (int i = 0; i < 40; i++) { Frame f; f.o = {0, i * .8, 0}; wait.push_back({WAITER_A + i % 4, f, 1, {1, .5, .5}}); }
	for (Folk folk : {Folk::City, Folk::Office, Folk::Country}) {
		LifeView w; w.far = 1e6; w.year = 1995; w.folk = folk; w.seconds = 9; out.clear(); PoseWaiters(wait, w, 4, out);
		int one = 0, other = 0, whole = 0; for (const Placement &q : out) { const bool simple = q.piece >= WAITER_A && q.piece <= WAITER_D; one += simple; other += simple && Len(q.tint - V3{1, .5, .5}) > .01; whole += body(q); }
		CHECK(one == 36 && whole == 4 && (folk == Folk::City ? other == 0 : other > 12), "%d and %d people wait, %d of the place (%d)", one, whole, other, static_cast<int>(folk));
	}
}

/** People of one soft piece: their table, and a coat that no leg goes through. */
static void SoftPeople()
{
	static_assert(SOFT_ROWS * piece::BODY_KINDS <= 16384, "no texture is higher");
	for (int kind = 0; kind < piece::SOFT_KINDS; kind++) {
		const SoftBody body = MakeSoft(piece::SOFT_GENT + kind);
		const std::vector<float> table = SoftTable(piece::SOFT_GENT + kind);
		CHECK(table.size() == size_t(SOFT_ROWS) * SOFT_BONES * 12 && body.corners.size() < 26000, "a soft body of at most 26,000 triangles");
		auto bent = [&](const SoftCorner &c, int row) {
			V3 d{};
			for (int i = 0; i < 3; i++) { const float *m = &table[(size_t(row) * SOFT_BONES + c.bone[i]) * 12]; const auto line = [&](int k) { return m[k * 4] * c.p.x + m[k * 4 + 1] * c.p.y + m[k * 4 + 2] * c.p.z + m[k * 4 + 3]; }; d = d + V3{line(0), line(1), line(2)} * c.weight[i]; }
			return c.p + d;
		};
		double reach = 0, jump = 0, blow = 0, low = 1, through = 0;
		bool whole = true;
		for (const auto &t : body.corners) for (const SoftCorner &c : t) whole &= std::abs(c.weight[0] + c.weight[1] + c.weight[2] - 1) < 1e-9;
		CHECK(whole, "the weights of each corner are 1 together");
		for (int clip = 0; clip < int(SoftClip::COUNT); clip++) {
			std::vector<V3> before;
			for (int j = 0; j <= SOFT_FRAMES; j++) {
				const int row = clip * SOFT_FRAMES + j % SOFT_FRAMES;
				std::vector<V3> now;
				for (const auto &t : body.corners) for (const SoftCorner &c : t) { const V3 p = bent(c, row), d = p - c.p; reach = std::max({reach, std::abs(d.x), std::abs(d.y), std::abs(d.z)}); low = std::min(low, p.z); now.push_back(p); }
				/* Also from the last one to the first one. */
				if (j) for (size_t k = 0; k < now.size(); k++) (clip < int(SoftClip::Hammers) ? jump : blow) = std::max(clip < int(SoftClip::Hammers) ? jump : blow, Len(now[k] - before[k]));
				/* The coat around the hips, in 24 ways and steps of 4 cm: how far out its cloth is there, and whether a leg above its hem is farther. */
				std::map<std::pair<int, int>, double> cloth;
				std::map<int, double> hem;
				const SoftCorner hip{{0, 0, .86}, {}, {0, 0, 0}, {1, 0, 0}};
				const V3 m = bent(hip, row);
				auto way = [&](V3 p) { return int(std::floor((std::atan2(p.y - m.y, p.x - m.x) / (2 * Pi) + .5) * 24)) % 24; };
				auto out = [&](V3 p) { return std::hypot(p.x - m.x, p.y - m.y); };
				for (size_t k = 0; k < now.size(); k++) {
					const SoftCorner &c = body.corners[k / 3][k % 3];
					if (std::max({c.bone[0], c.bone[1], c.bone[2]}) < SOFT_BONES - 8 || out(now[k]) < .1) continue; // Not a strip of the coat, or its floor.
					double &d = cloth[{way(now[k]), int(now[k].z / .04)}]; d = std::max(d, out(now[k]));
					double &h = hem.try_emplace(way(now[k]), 9).first->second; h = std::min(h, now[k].z);
				}
				if (clip < int(SoftClip::Sits) || clip > int(SoftClip::Cycles)) for (size_t k = 0; k < now.size(); k++) if (body.paint[k / 3].second) { // Who sits has it on the thighs: seen in pictures.
					const auto c = cloth.find({way(now[k]), int(now[k].z / .04)});
					if (c != cloth.end() && now[k].z > hem[way(now[k])] + .02) through = std::max(through, out(now[k]) - c->second);
				}
				before = std::move(now);
			}
		}
		std::printf("soft body %d: %zu triangles, reach %.2f, most between two frames %.3f, lowest %.3f, legs out of the coat %.3f\n", kind, body.corners.size(), reach, jump, low, through);
		CHECK(reach < SOFT_REACH, "no corner goes farther than the engine is told");
		CHECK(jump < .16 && blow < .30, "no jump in a clip, nor at its end: %.2f, %.2f at work", jump, blow); // A hammer comes down fast.
		CHECK(low > -.03, "nobody sinks into the ground");
		CHECK(through < .03, "no leg goes through a coat");
	}
	/* Each body has its own piece, and some have more than one head. */
	for (int kind = 0; kind < piece::BODY_KINDS; kind++) for (bool bare : {false, true}) for (uint64_t who = 0; who < 9; who++) { const int i = SoftOf(piece::BodyOf(kind), bare, who); CHECK(IsSoft(i) && LookOf(i).body == piece::BodyOf(kind), "the soft piece of another body"); }
	CHECK(SoftOf(piece::BODY_GENT, false, 0) != SoftOf(piece::BODY_GENT, false, 1) && LookOf(SoftOf(piece::BODY_BOY, true, 5)).bare, "other heads and short sleeves");
	/* Soft people in the street: one piece for each, with its motion in three numbers. */
	const SoftMotion m{SoftClip::Brisk, SoftClip::Reads, 3.25, -.25, 1, .01};
	const V3 n = SoftNumbers(piece::SOFT_GENT, m);
	CHECK(std::abs(n.x - 40) < 1e-6 && std::abs(n.y - (int(SoftClip::Reads) * 32 + 24)) < 1e-6 && std::floor(n.z) == 255 && std::abs((n.z - 255) * 8 - .32) < 1e-6, "the numbers of a motion");
}

/** Near the camera, frame by frame: at each moment one end of one foot stands still (but for the frame in which the other takes over), no shoe is below the ground, and an elbow or a knee never jumps. */
static void Footsteps()
{
	using namespace piece;
	Pavement p; p.length = 60; p.people = 10; p.seed = 3; p.along = [](double s) { const double t = s / 40; Frame f; f.x = {std::cos(t), std::sin(t), 0}; f.y = {-std::sin(t), std::cos(t), 0}; f.o = f.x * 40; return f; };
	Pavement q = p; q.doors = {{4, 3.2}, {18, 3.2}, {33, 3.4}, {51, 3.2}};
	Gathering g; g.people = 20; g.seed = 9;
	Errand e; e.seed = 4; e.begun = 990; e.line = {{0, 0, 0}, {0, .6, 0}, {5, .6, 0}, {5, 2, 0}}; e.carry = SACK_LOAD;
	std::vector<Placement> wait; for (int k = 0; k < 24; k++) { Frame f; f.o = {k * .8, 0, 0}; wait.push_back({WAITER_A + k % 4, f, 1, {1, 1, 1}}); }
	for (int what = 0; what < 5; what++) for (int year : {1905, 1955, 2015}) {
		LifeView v; v.soft = false; v.far = v.fine = 1e6; v.year = year; v.warm = year == 1955; v.cold = year == 2015;
		std::vector<Placement> a, b; int seen = 0, slips = 0; double low = 0, high = 0, jump = 0;
		for (int i = 0; i < 900; i++) {
			v.seconds = 1000 + i / 60.0; b.clear();
			if (what == 0) PoseWalkers(p, v, b); else if (what == 1) PoseWalkers(q, v, b); else if (what == 2) PoseGathering(g, v, b); else if (what == 3) PoseErrand(e, v, b); else PoseWaiters(wait, v, 6, b);
			std::vector<size_t> shoes;
			if (a.size() == b.size()) for (size_t k = 0; k < b.size(); k++) {
				if (a[k].piece != b[k].piece) { shoes.clear(); break; }
				if (b[k].piece == PERSON_SHOE) shoes.push_back(k);
				if (b[k].piece >= PERSON_CALF && b[k].piece <= PERSON_BARE_C) if (const double d = Len(a[k].frame.o - b[k].frame.o); d < .5) jump = std::max(jump, d);
			}
			for (size_t k = 0; k + 1 < shoes.size(); k += 2) {
				double still = 1, foot = 1;
				for (size_t j : {shoes[k], shoes[k + 1]}) for (double x : {-.05, .09}) { const V3 at = V3{x, 0, -.065} * b[j].scale, now = b[j].frame.At(at); still = std::min(still, Len(now - a[j].frame.At(at))); foot = std::min(foot, now.z); }
				if (still > .3) continue; // Another person at the same place in the list.
				seen++; slips += still > .002; low = std::min(low, foot); high = std::max(high, foot);
			}
			std::swap(a, b);
		}
		CHECK(seen > 800 && slips <= seen * .02 && low > -.004 && high < .004, "feet slide (%d, %d): %d of %d looks, between %.3f and %.3f m", what, year, slips, seen, low, high);
		CHECK(jump < .14, "a limb jumps %.2f m (%d, %d)", jump, what, year);
	}
	/* Clothes follow the decade and the season, and from further away a person has no more pieces than before. */
	auto wear = [&](int year, bool cold, bool warm) {
		std::map<int, int> n; LifeView v; v.soft = false; v.far = 1e6; v.year = year; v.cold = cold; v.warm = warm; Pavement c = q; c.people = 60; int parts = 0, people = 0;
		for (int k = 0; k < 20; k++) {
			v.seconds = 500 + k * 31; std::vector<Placement> out; c.seed = k; PoseWalkers(c, v, out);
			for (const Placement &t : out) { parts += IsBody(t.piece) || (t.piece >= PERSON_THIGH && t.piece <= PERSON_ARM_C) || t.piece >= PERSON_CALF; if (IsBody(t.piece)) { n[t.piece]++; people++; } }
		}
		CHECK(parts <= people * 7, "%d people of %d have %d pieces", people, year, parts); return n;
	};
	auto old = wear(1905, false, false), fifties = wear(1955, false, true), winter = wear(1955, true, false), now = wear(2015, true, false), beach = wear(2015, false, true);
	CHECK(old[BODY_LONG] > 100 && fifties[BODY_LONG] == 0 && old[BODY_CASUAL] + old[BODY_COAT] == 0, "clothes of 1905: %d long dresses", old[BODY_LONG]);
	CHECK(fifties[BODY_SUMMER] > 60 && fifties[BODY_TEE] + fifties[BODY_COAT] + fifties[BODY_SCARF] == 0 && beach[BODY_TEE] > 100 && beach[BODY_PUFFER] == 0, "clothes in summer: %d and %d", fifties[BODY_SUMMER], beach[BODY_TEE]);
	CHECK(winter[BODY_SCARF] > 60 && winter[BODY_PUFFER] + winter[BODY_SUMMER] == 0 && now[BODY_PUFFER] > 100 && now[BODY_TEE] + now[BODY_SUMMER] == 0, "clothes in winter: %d and %d", winter[BODY_SCARF], now[BODY_PUFFER]);
}

static void Landmarks()
{
	std::set<int> looks;
	for (int kind = 0; kind < 2; kind++) for (int land = 0; land < 4; land++) for (uint64_t seed = 0; seed < 12; seed++) {
		LandmarkArt a; a.kind = static_cast<LandmarkArt::Kind>(kind); a.land = static_cast<LandmarkArt::Land>(land); a.seed = seed; a.frame.o = {0, 0, 0};
		const WorksLook look = BuildLandmark(a);
		std::vector<Placement> all = look.still, lamps, later;
		for (const Mover &m : look.moving) all.push_back(m.part);
		PoseLandmark(a, .7, 0, lamps); PoseLandmark(a, 2.9, 1, later);
		all.insert(all.end(), lamps.begin(), lamps.end());
		double far = 0, top = -1e9; int door = 0;
		for (const Placement &p : all) { if (p.piece >= piece::LIGHT_TOWER && p.piece <= piece::LIGHT_TOWER_STONE) looks.insert(p.piece); Corners(p, [&](V3 q) { far = std::max(far, std::hypot(q.x, q.y)); top = std::max(top, q.z); door += q.x > 4.3 && std::abs(q.y) < .6 && q.z > .4 && q.z < 2.2; }); }
		CHECK(far < LANDMARK_ROUND, "a landmark is %.2f m wide (%d, %d, %d)", far, kind, land, int(seed));
		CHECK(std::abs(top - (kind ? MAST_HIGH : 24)) < .05, "a landmark is %.2f m high", top);
		CHECK(door == 0, "%d corners stand before the door of a landmark (%d, %d, %d)", door, kind, land, int(seed));
		CHECK(lamps.size() == (kind ? 6u : 3u) && later.size() == lamps.size() && LightsOf(a).size() == (kind ? 2u : 1u), "a landmark has %d lamps", int(lamps.size()));
		if (kind == 0) CHECK(std::abs(later[0].frame.x.x - std::cos(2.9)) < 1e-9 && std::abs(later[0].frame.x.y - std::sin(2.9)) < 1e-9, "the lens looks the wrong way");
		else for (const Placement &p : lamps) CHECK(p.frame.o.z > 94 || std::abs(p.frame.o.z - 47.9) < 1, "a red lamp is at %.1f m", p.frame.o.z);
	}
	for (uint64_t seed = 12; seed < 60; seed++) { LandmarkArt a; a.seed = seed; looks.insert(BuildLandmark(a).still[0].piece); }
	CHECK(looks.size() == 4, "only %d kinds of lighthouse", int(looks.size()));
	/* Both beams are the same. */
	double front = 0, back = 0;
	for (const Triangle &t : MakePiece(piece::LIGHT_LENS).triangles) for (const V3 &q : t.p) { front = std::max(front, q.x); back = std::min(back, q.x); }
	CHECK(std::abs(front + back) < .01, "the beams differ");
}

/** Nobody walks, rides or flies backwards, on any side of a road and with y of the frame to either end. */
static void Forwards()
{
	int seen = 0;
	auto check = [&](const char *what, int first, int last, double least, double allowed, auto pose) {
		int all = 0, wrong = 0;
		for (int i = 0; i < 1500; i++) {
			LifeView v; v.far = 1e9; v.seconds = 1000 + i * .37;
			std::vector<Placement> a, b; pose(v, a); v.seconds += .02; pose(v, b);
			if (a.size() != b.size()) continue; // Somebody came or went.
			for (size_t k = 0; k < a.size(); k++) if (a[k].piece >= first && a[k].piece <= last && a[k].piece == b[k].piece) {
				V3 d = b[k].frame.o - a[k].frame.o; d.z = 0;
				if (Len(d) < least * .02 || Len(d) > .6) continue;
				all++; wrong += Dot(Norm(d), a[k].frame.x) < -.1;
			}
		}
		seen += all;
		CHECK(all > 100 && wrong <= all * allowed, "%s: %d of %d go backwards", what, wrong, all);
	};
	for (double side : {-1.0, 1.0}) for (bool back : {false, true}) for (bool doors : {false, true}) for (double wide : {.4, 1.1, 2.0}) {
		Pavement p; p.length = 60; p.people = 8; p.seed = 5; p.from = .5; p.to = .5 + wide;
		p.along = [=](double s) { const double t = s / 40; Frame f; f.o = {40 * std::cos(t), 40 * std::sin(t), 0}; f.x = V3{std::cos(t), std::sin(t), 0} * side; f.y = V3{-std::sin(t), std::cos(t), 0} * (back ? -1.0 : 1.0); return f; };
		if (doors) p.doors = {{5, 3}, {30, 3}, {52, 3}};
		check("people", piece::SOFT_GENT, piece::SITTER_HAT - 1, .4, .02, [&](const LifeView &v, std::vector<Placement> &out) { PoseWalkers(p, v, out); });
		p.from = -1; p.to = 1;
		if (!doors) check("cyclists", piece::CYCLE, piece::CYCLE, 1, .02, [&](const LifeView &v, std::vector<Placement> &out) { PoseCyclists(p, v, out); });
	}
	for (uint64_t seed = 1; seed < 4; seed++) {
		Gathering g; g.people = 16; g.radius = 12; g.seed = seed;
		check("people on a square", piece::SOFT_GENT, piece::SITTER_HAT - 1, .4, .02, [&](const LifeView &v, std::vector<Placement> &out) { PoseGathering(g, v, out); });
	}
	for (const auto &[kind, body, least] : {std::tuple{Animal::Deer, int(piece::DEER), .4}, {Animal::Camels, int(piece::CAMEL), .4}, {Animal::Fox, int(piece::FOX), .4}, {Animal::Rabbits, int(piece::RABBIT), .4}, {Animal::Cat, int(piece::CAT), .3}, {Animal::Dog, int(piece::DOG), .4}, {Animal::Swans, int(piece::LAKE_SWAN), .05}, {Animal::Ducks, int(piece::LAKE_DUCK), .2}, {Animal::Gulls, int(piece::SEAGULL), 1.0}, {Animal::Swallows, int(piece::BIRD), 1.0}, {Animal::Crows, int(piece::BIRD), 1.0}, {Animal::Geese, int(piece::GOOSE), 1.0}, {Animal::Parrots, int(piece::BIRD), 1.0}}) {
		Herd h; h.kind = kind; h.count = 6; h.seed = 9; h.radius = 25;
		const std::string name = PieceAt(body).name;
		check(name.c_str(), body, body, least, .02, [&](const LifeView &v, std::vector<Placement> &out) { PoseAnimals(h, v, out); });
	}
	std::printf("Forwards: %d steps looked at\n", seen);
}

/** Deer that run from trains, pigeons that fly to the roofs and gulls behind a ship: nobody jumps, stands where they may not, or stays in danger. */
static void Animals()
{
	constexpr double DT = 1 / 30.0;
	/* The fastest piece of this kind, in metres a second. Pieces keep their order as long as all are shown. */
	auto fastest = [](const std::vector<Placement> &a, const std::vector<Placement> &b, int first, int last) { double most = 0; std::vector<V3> p, q; for (const Placement &x : a) if (x.piece >= first && x.piece <= last) p.push_back(x.frame.o); for (const Placement &x : b) if (x.piece >= first && x.piece <= last) q.push_back(x.frame.o); if (p.size() != q.size()) return 1e9; for (size_t i = 0; i < p.size(); i++) most = std::max(most, Len(q[i] - p[i]) / DT); return most; };
	int runs = 0, flights = 0, sat = 0, small = 0;
	for (uint64_t seed = 1; seed < 9; seed++) {
		Herd h; h.seed = seed; h.radius = 11; h.count = 5; h.size = 1.35;
		h.free = [](double x, double y) { return y > -20 && std::hypot(x - 60, y - 20) > 15; }; // A railway in the south, and a pond.
		h.cover = [](double, double y) { return y > 30 ? 1.0 : 0.0; };
		CHECK(ToEdge(h, {-64, -20, 0}, 128) && h.middle.y > 5 && h.middle.y < 30, "deer stand at %.1f, and the wood begins at 30", h.middle.y);
		h.middle = {0, 0, 0};
		Nerves n; std::vector<Placement> a, b, none; std::vector<Deer> deer; std::vector<V3> stood; double begun = n.begun, close = 1e9, low = 0, slid = 0, mouth_low = 1e9, mouth_high = 0, nearest = 1e9; int touch = 0;
		for (int i = 0; i < 9000; i++) {
			LifeView v; v.far = 1e9; v.seconds = 1000 + i * DT;
			std::vector<Threat> threats;
			if (const double x = std::fmod(i * DT, 100) * 25 - 300; x < 300) threats.push_back({{x, -24, 0}, 45});
			Stir(h, n, threats, {}, v.seconds, false);
			b.clear(); PoseAnimals(h, v, b, &n);
			if (i) { const double fast = fastest(a, b, piece::DEER, piece::DEER); CHECK(fast < 14, "a deer moves at %.1f m/s (%d, %d)", fast, int(seed), i); }
			for (const Placement &p : b) if (p.piece == piece::DEER) { CHECK(h.free(p.frame.o.x, p.frame.o.y), "a deer stands at %.1f, %.1f", p.frame.o.x, p.frame.o.y); if (!threats.empty() && v.seconds > n.begun + n.lasts) close = std::min(close, std::hypot(p.frame.o.x - threats[0].at.x, p.frame.o.y - threats[0].at.y)); }
			if (n.begun != begun) { begun = n.begun; runs += i > 0; }
			/* Hooves stay where they stand, not one goes into the ground, and who grazes has its mouth in the grass. */
			deer.clear(); PoseAnimals(h, v, none, &n, &deer);
			std::vector<V3> hooves; std::vector<const Placement *> heads;
			for (const Placement &p : b) { if (p.piece == piece::DEER_SHIN) hooves.push_back(p.frame.At(V3{.016, 0, -.40} * p.scale)); if (p.piece == piece::DEER_HEAD || p.piece == piece::STAG_HEAD) heads.push_back(&p); }
			CHECK(none.empty() && hooves.size() == deer.size() * 4 && heads.size() == deer.size(), "%d deer have %d hooves and %d heads", int(deer.size()), int(hooves.size()), int(heads.size()));
			for (size_t k = 0; k < hooves.size(); k++) {
				low = std::min(low, hooves[k].z);
				if (i && hooves[k].z < .001 && stood[k].z < .001) slid = std::max(slid, std::hypot(hooves[k].x - stood[k].x, hooves[k].y - stood[k].y) / DT);
			}
			/* At the edge of what is shown they are smaller, but their legs don't turn faster. */
			if (i % 100 == 0) { LifeView e = v; e.far = 14; std::vector<Deer> edge; PoseAnimals(h, e, none, &n, &edge); for (const Deer &d : edge) { small += d.size < .9; CHECK(std::ranges::any_of(deer, [&](const Deer &o) { return o.seconds == d.seconds && o.walked == d.walked; }), "a deer of size %.2f moves its legs in another way", d.size); } }
			/* Nobody walks through another: their middles are never closer than half a body, and seldom closer than a whole one. */
			for (size_t k = 0; k < deer.size(); k++) for (size_t j = 0; j < k; j++) { const V3 d = deer[k].at.o - deer[j].at.o; const double apart = std::hypot(d.x, d.y); nearest = std::min(nearest, apart); touch += apart < 1.5; }
			for (size_t k = 0; k < heads.size(); k++) if (deer[k].graze > .99) { const double z = heads[k]->frame.At(V3{.262, 0, -.04} * heads[k]->scale).z; mouth_low = std::min(mouth_low, z); mouth_high = std::max(mouth_high, z); }
			stood.swap(hooves);
			a.swap(b);
		}
		CHECK(nearest > .8 && touch < 90, "two deer stand %.2f m from each other, and are too close in %d of 9000 moments", nearest, touch);
		CHECK(low > -.03, "a hoof is %.2f m in the ground", -low);
		CHECK(slid < .5, "a hoof on the ground slides at %.2f m/s", slid);
		CHECK(mouth_low > -.02 && mouth_high < .25, "the mouth of a deer that grazes is %.2f to %.2f m high", mouth_low, mouth_high);
		CHECK(close > 30, "a train passes deer at %.1f m", close);

		Herd f; f.kind = Animal::Pigeons; f.seed = seed; f.radius = 2.5; f.count = 12; f.size = 1.6; f.high = 18; f.middle = {0, 0, 2};
		const std::vector<V3> seats = {{20, 5, 14}, {-15, 12, 11}, {8, -25, 13}};
		Nerves m; a.clear(); double top = 0;
		for (int i = 0; i < 9000; i++) {
			LifeView v; v.far = 1e9; v.seconds = 500 + i * DT;
			std::vector<Threat> threats; if (i % 2000 > 1900) threats.push_back({{6, 0, 2}, 1});
			const int before = m.turn;
			Stir(f, m, threats, seats, v.seconds, false);
			flights += i && m.turn != before;
			b.clear(); PoseAnimals(f, v, b, &m);
			if (i) { const double fast = std::max(fastest(a, b, piece::PIGEON, piece::PIGEON) < 1e8 ? fastest(a, b, piece::PIGEON, piece::PIGEON) : 0, fastest(a, b, piece::BIRD, piece::BIRD) < 1e8 ? fastest(a, b, piece::BIRD, piece::BIRD) : 0); CHECK(fast < 32, "a pigeon moves at %.1f m/s (%d, %d)", fast, int(seed), i); }
			for (const Placement &p : b) { top = std::max(top, p.frame.o.z); sat += p.piece == piece::PIGEON && p.frame.o.z > 10; if (p.piece == piece::PIGEON && p.frame.o.z < 3) CHECK(std::hypot(p.frame.o.x, p.frame.o.y) < 2.8, "a pigeon walks away from its square"); }
			a.swap(b);
		}
		CHECK(top > 16 && top < 30, "pigeons fly up to %.1f m", top);

		Wake w; w.seed = seed; w.count = 6; w.length = 40; w.height = 9; a.clear();
		double x = 0;
		for (int i = 0; i < 1500; i++) {
			LifeView v; v.far = 1e9; v.seconds = i * DT;
			w.speed = std::clamp(i * DT - 10, 0.0, 9.0); x += w.speed * DT; w.ship.o = {x, 0, 1};
			b.clear(); PoseFollowers(w, v, b);
			if (i) { const double fast = fastest(a, b, piece::SEAGULL, piece::SEAGULL); CHECK(fast < 25, "a gull moves at %.1f m/s", fast); }
			for (const Placement &p : b) if (p.piece == piece::SEAGULL) CHECK(std::abs(p.frame.o.x - x) < 45 && std::abs(p.frame.o.y) < 30 && p.frame.o.z > w.height + 1, "a gull is %.1f m from its ship and %.1f m high", p.frame.o.x - x, p.frame.o.z);
			a.swap(b);
		}
	}
	CHECK(small > 0, "no deer was at the edge of what is shown");
	/* Each square has a free spot for its pigeons. For a picture they come down and stay, whoever comes. */
	for (double wide : {18.0, 22.0, 26.0}) for (uint64_t seed = 1; seed < 7; seed++) {
		TownArt square; square.kind = Town::Square; square.seed = seed; square.width = wide; square.depth = 24; square.trade = 1; square.ground = [](double x, double) { return -.3 - .01 * x; };
		V3 at; const double room = FlockSpot(square, at);
		CHECK(room > 1.5 && at.z < -.1 && at.z > -.5, "pigeons have %.1f m on a square of %.0f m, at the height %.2f", room, wide, at.z);
		for (const Placement &p : BuildTown(square).still) if (p.piece == piece::STALL || p.piece == piece::BENCH || p.piece == piece::BANDSTAND || p.piece == piece::FOUNTAIN) CHECK(std::hypot(p.frame.o.x - at.x, p.frame.o.y - at.y) > room + 1, "pigeons walk through %s", PieceAt(p.piece).name.c_str());
		Herd f; f.kind = Animal::Pigeons; f.seed = seed; f.radius = room; f.count = 12; f.size = 1.6; f.high = 18; f.middle = at;
		Nerves n; n.tame = seed % 2 == 0; int sitting = 0;
		for (double t = 100; t < 400; t += .1) {
			const Threat boy[] = {{at, 1}}; std::vector<Placement> out; LifeView v; v.far = 1e9; v.seconds = t;
			Stir(f, n, boy, {}, t, false); PoseAnimals(f, v, out, &n);
			sitting += t > 160 && std::ranges::count_if(out, [](const Placement &p) { return p.piece == piece::PIGEON; }) == 12;
		}
		CHECK(n.tame ? sitting > 2390 : sitting < 1500, "pigeons sit in %d of 2400 moments", sitting);
	}
	CHECK(runs >= 8 && flights >= 30 && sat > 0, "deer ran %d times, and pigeons flew %d times and sat on roofs %d times", runs, flights, sat);
	std::printf("Animals: %d runs of deer, %d flights of pigeons\n", runs, flights);
}

static void Stations()
{
	std::set<int> roofs;
	std::set<double> sums;
	int kept = 0, renewals = 0;
	for (const auto &[year, renewed] : {std::pair{0, 0}, {1960, 0}, {2005, 0}, {2015, 0}, {1930, 1965}, {1930, 1995}, {1965, 2030}}) for (int c = 0; c < 6; c++) for (int look = 0; look < static_cast<int>(StationLook::End); look++) for (uint64_t seed = 0; seed < (renewed ? 8 : 12); seed++) for (double slope : {0.0, .05, -.06}) {
		StationArt a; a.year = year; a.renewed = renewed; a.local = renewed && seed % 2; a.look = static_cast<StationLook>(look); a.seed = seed; a.floor = .9; Vary(a, c);
		a.ground = [slope](double x, double y) { return slope * (y + x * .5); };
		const TownLook got = BuildStation(a), again = BuildStation(a);
		CHECK(got.still.size() == again.still.size() && !got.marks.empty(), "a station differs, or has no lamps (%d)", look);
		std::vector<Placement> all = got.still;
		for (const Mover &m : got.moving) all.push_back(m.part);
		double low = 0, high = 0; int hands = 0, signs = 0, door = 0;
		for (const Placement &p : all) {
			if (p.piece == piece::HAND_HOUR || p.piece == piece::HAND_MINUTE) { hands++; CHECK(p.frame.z.z > .999, "a hand of a clock leans"); }
			if (p.piece == piece::NAME_SIGN) signs += p.frame.x.x > .9 ? 1 : p.frame.x.x < -.9 ? 100 : 1000;
			if (p.piece == piece::STATION_HALT || p.piece == piece::STATION_GLASS || p.piece == piece::TOWER_ROOF || p.piece == piece::STONE_PORCH) roofs.insert(p.piece);
			if (DetailOf(p.piece) > 0 && p.piece != piece::NAME_SIGN) continue;
			Corners(p, [&](V3 q) { low = std::min(low, q.x); high = std::max(high, std::abs(q.y)); door += q.x < -4.35 && std::abs(q.y) < 1 && q.z > a.floor + .4 && q.z < a.floor + 2.3; });
		}
		CHECK(hands >= 2 && hands % 2 == 0, "a station has %d hands", hands);
		const bool both = renewed && a.varied && a.clime != Clime::Toy && KeepsOldStation(seed); // The new part has its own names.
		if (renewed) { renewals++; kept += both; }
		CHECK(signs == 101 || (both && signs % 100 >= 1 && signs % 100 <= 2 && signs / 100 >= 1 && signs / 100 <= 2), "a station has other names than one on each side (%d, %d)", look, signs);
		CHECK(low > -6.1 && high < (a.local ? 12.8 : 12.4), "a station is too large: %.2f and %.2f (%d)", low, high, look);
		CHECK(SumOf(got.still) == SumOf(again.still), "a station is not the same the second time");
		if (year == 0 && c == 1 && slope == 0) sums.insert(SumOf(got.still));
		CHECK(all.size() < 420, "a station has %zu pieces (%d)", all.size(), look);
		CHECK(door == 0, "%d corners stand before the door to the platform (%d)", door, look);
	}
	CHECK(kept > renewals / 5 && kept < renewals * 3 / 5, "%d of %d stations keep their old building", kept, renewals);
	/* Squares: all stands on them or on the strip of plants around them, the way to the door is free, and the paving looks up. */
	for (int size = 0; size < 4; size++) for (int year : {1930, 1965, 1995}) for (int c = 0; c < 6; c++) for (uint64_t seed = 1; seed < 9; seed++) {
		StationArt v; Vary(v, c);
		CourtArt a; a.size = size; a.year = year; a.seed = seed; a.clime = v.clime; a.dry = v.dry; CourtFit(a); if (size == 0 && seed % 2) { a.x1 = 9.6; a.half = 7.4; } // Where there is little room.
		const TownLook got = BuildCourt(a);
		CHECK(got.marks.size() >= 2 && got.still.size() < 260, "a square of size %d has %zu lamps and %zu things", size, got.marks.size(), got.still.size());
		for (const Placement &p : got.still) {
			const V3 q = p.frame.o;
			CHECK(q.x > a.x0 && q.x < a.x1 + .2 && std::abs(q.y) < a.half + 1, "%s stands beside a square of size %d at %.1f, %.1f", PieceAt(p.piece).name.c_str(), size, q.x, q.y);
			CHECK(std::abs(q.y) > 1.9 || p.piece == piece::SPOUT || p.piece == piece::FOUNTAIN || p.piece == piece::STATUE || (p.piece >= piece::STATUE_COLD && p.piece <= piece::STATUE_TOY), "%s stands in the way to the door (%d, %d)", PieceAt(p.piece).name.c_str(), size, year);
		}
		const Shape floor = PaveCourt(a);
		int down = 0; for (const Triangle &t : floor.triangles) down += Cross(t.p[1] - t.p[0], t.p[2] - t.p[0]).z < -1e-9;
		CHECK(down == 0 && floor.triangles.size() < 9000, "a square of size %d in %d has %d triangles that look down, of %zu", size, year, down, floor.triangles.size());
	}
	/* A truck stop is calm: two kinds that take turns change nothing, and a clear leader changes it once. */
	{
		StopLoad l; int changes = 0;
		for (int day = 0; day < 3000; day += 5) { const int lead = day / 60 % 2; const StopLoad next = NextLoad(l, lead, 100, lead == l.kind ? 100 : 20, day); changes += next.kind != l.kind; l = next; }
		CHECK(changes == 1, "a stop with two kinds changed %d times", changes);
		l = NextLoad({}, 3, 10, 0, 0); int when = 0;
		for (int day = 1; day < 900 && !when; day++) { l = NextLoad(l, 5, 100, day <= 500 ? 80 : 20, day); if (l.kind == 5) when = day; } // A small lead changes nothing.
		CHECK(when == 590, "a stop changed on day %d", when);
		l = {3, 0, 0}; when = 0; for (int day = 1; day < 900 && !when; day++) { l = NextLoad(l, 5, 100, 20, day); if (l.kind == 5) when = day; }
		CHECK(when == 365, "a stop changed after %d days", when);
	}
	/* The soft light sees a solid block coarsely, and a thin roof finely, or it would shine through. */
	{
		Shape block, board, hall;
		block.Box({0, 0, 0}, {10, 8, 6}, {}); board.Box({0, 0, 0}, {10, 8, .06}, {}); hall.Box({0, 0, 0}, {40, 8, 6}, {});
		CHECK(LightScale(block) == 1 && LightScale(board) == 1.5 && LightScale(hall) == 1.5 && LightScale({}) == 1.5, "the wrong shapes are fine for the light: %.1f %.1f %.1f", LightScale(block), LightScale(board), LightScale(hall));
	}
	std::set<int> loads; for (int i = 0; i <= static_cast<int>(Goods::Safe); i++) loads.insert(LoadStopOf(static_cast<Goods>(i)));
	CHECK(loads.size() == 6, "%zu kinds of truck stops", loads.size());
	CHECK(sums.size() > 36, "only %zu of 48 varied stations differ", sums.size()); // Those of glass have one shape.
	CHECK(roofs.size() == 4, "only %d kinds of station buildings", int(roofs.size()));
	/* The beams of a lighthouse stay in the lens without light. */
	LandmarkArt a; std::vector<Placement> dark; PoseLandmark(a, 1, 0, dark);
	for (const Placement &p : dark) if (p.piece == piece::LIGHT_BEAM) Corners(p, [&](V3 q) { CHECK(std::hypot(q.x, q.y) < .75, "a beam can be seen by day"); });
}

static void Lays()
{
	struct Road { double half, side, kerb, lane; };
	for (const Road &c : {Road{4, 2.4, .14, 2}, {3.6, 1.2, .02, 1.75}, {7, 3, .14, 5.25}}) for (bool forward : {true, false}) for (bool truck : {false, true}) for (int year : {1940, 1990}) for (double slope : {0.0, .05}) {
		LayArt a; a.half = c.half; a.side = c.side; a.kerb = c.kerb; a.lane = c.lane; a.forward = forward; a.truck = truck; a.year = year; a.seed = year + truck; a.goods = static_cast<Goods>((forward + 2 * (slope > 0) + 4 * (year > 1950) + 2 * static_cast<int>(c.half)) % 12);
		a.along = [&](double s) { Frame f; f.o = {0, s, s * slope}; f.y = Norm({0, 1, slope}); f.z = Cross(f.x, f.y); return f; };
		const double all = c.side + LAY_DEEP;
		/* How far a vehicle comes from the edge of the road, on rv::BayLine. */
		auto needs = [&](double y) { double u = (forward ? y : -y) + LAY_LONG / 2; u = std::min(u, LAY_LONG - u); return c.lane + (c.half + 1.7 - c.lane) * std::clamp((u - 2.5) / 12, 0.0, 1.0) + 1.3 - c.half; };
		const Shape ground = PaveLay(a);
		int wrong = 0, holes = 0, steps = 0;
		for (const Triangle &t : ground.triangles) { const V3 n = Cross(t.p[1] - t.p[0], t.p[2] - t.p[0]); wrong += Dot(n, V3{0, -slope, 1}) < -1e-6 || Dot(n, t.n[0]) < 0; }
		for (double y = -LAY_LONG / 2 + .11; y < LAY_LONG / 2; y += .37) for (double x = .031; x < all; x += .173) {
			double top = -1e9;
			for (const Triangle &t : ground.triangles) {
				const V3 &p = t.p[0], &q = t.p[1], &r = t.p[2];
				const double area = (q.x - p.x) * (r.y - p.y) - (q.y - p.y) * (r.x - p.x);
				if (std::abs(area) < 1e-9) continue;
				const double u = ((x - p.x) * (r.y - p.y) - (y - p.y) * (r.x - p.x)) / area, v = ((q.x - p.x) * (y - p.y) - (q.y - p.y) * (x - p.x)) / area;
				if (u >= -1e-6 && v >= -1e-6 && u + v <= 1 + 1e-6) top = std::max(top, p.z + u * (q.z - p.z) + v * (r.z - p.z) - y * slope);
			}
			holes += top < -.01; steps += x < needs(y) && top > .02;
		}
		CHECK(wrong == 0 && holes == 0 && steps == 0, "the ground of a bay has %d wrong faces, %d holes and %d kerbs in the way", wrong, holes, steps);
		std::vector<Placement> put = BuildLay(a).still; int sheds = 0, hit = 0; double over = 0, low = 1e9;
		for (const Placement &p : put) sheds += p.piece == piece::STOP_SHELTER || p.piece == piece::STOP_SHELTER_GLASS || p.piece == piece::LOAD_SHED || (p.piece >= piece::LOAD_BUNKER && p.piece <= piece::LOAD_VAULT);
		PoseWaiting(StopOf(a), 12, put);
		for (const Placement &p : put) if (p.piece >= 0) { Corners(p, [&](V3 q) { const double z = q.z - q.y * slope; if (z > .05 && z < 4.5) hit += q.x < needs(q.y); over = std::max(over, q.x - all); }); low = std::min(low, p.frame.o.z - p.frame.o.y * slope); }
		CHECK(sheds == 1 && hit == 0 && over < .4 && low > -.02, "a bay (half %.1f, forward %d, truck %d) has %d shelters, %d corners in the way, and is %.2f m too wide; lowest %.2f", c.half, forward, truck, sheds, hit, over, low);
	}
}

static void Leaves()
{
	using Style = BridgeArt::Style;
	struct Case { bool road; double asphalt, side, kerb; Way way; };
	for (const Case &c : {Case{true, 4, 2.4, .14, Way::Rails}, {true, 3.6, 1.2, .02, Way::Rails}, {true, 7, 3, .14, Way::Rails}, {true, 1.1, .3, .02, Way::Rails}, {false, 0, 0, 0, Way::Rails}, {false, 0, 0, 0, Way::Beam}, {false, 0, 0, 0, Way::Glide}}) for (double half : {12.0, 14.9, 15.1, 35.0}) for (double slope : {0.0, .05}) {
		LeafArt a;
		a.road = c.road; a.asphalt = c.asphalt; a.side = c.side; a.kerb = c.kerb; a.way = c.way; a.half = half; a.style = c.road ? Style::Stone : Style::Iron;
		if (c.asphalt > 5) a.rails = {-1.75, 1.75};
		a.along = [=](double s) { Frame f; f.o = {s, 0, s * slope}; f.x = Norm({1, 0, slope}); f.z = Cross(f.x, f.y); return f; };
		a.water = -6; a.ground = [](double, double) { return -11.0; };
		const double side = a.Side(), room = c.road ? c.asphalt - .01 : 1.7, over = c.road ? .025 : RAIL_HIGH + .01 + (c.way == Way::Beam ? BEAM_HIGH : 0);
		auto moves = [](const Placement &p) { return p.piece != piece::GATE_ARM && p.piece != piece::ROAD_LENS; };
		const WorksLook look = BuildLeaf(a);
		double low = 1e9, house = 0; int stands = 0;
		for (const Placement &p : look.still) { house += p.piece == piece::LEAF_HOUSE; Corners(p, [&](V3 q) { const double z = q.z - q.x * slope; low = std::min(low, q.z); if (std::abs(q.y) < room && z > over && z < 5.5) stands++; stands += std::abs(q.x) < half - LEAF_FRONT - .7; }); }
		CHECK(stands == 0 && low < -12 && house == 1, "a pier of %.0f m stands in the way with %d corners, ends at %.1f, %.0f houses", side, stands, low, house);
		size_t count = 0;
		for (double up : {0.0, .1, .3, .5, .7, .85, 1.0}) {
			std::vector<Placement> all; PoseLeaf(a, up, up > 0 ? 1 : 0, .3, all);
			CHECK(count == 0 || count == all.size(), "the pieces of a bridge that opens change"); count = all.size();
			double from = 1e9, to = -1e9, inner[2] = {-1e9, 1e9}; int touch = 0, above = 0, ships = 0;
			for (const Placement &p : all) {
				if (!moves(p)) { if (p.piece == piece::GATE_ARM && up == 0) Corners(p, [&](V3 q) { above += std::abs(q.y) < room && q.z - q.x * slope < 4.8; }); continue; }
				Corners(p, [&](V3 q) {
					const bool first = p.frame.x.x > 0, turns = 2 * half > LEAF_SINGLE ? first : true;
					const double x = turns ? q.x + half : half - q.x, z = q.z - q.x * slope; // From its own hinge.
					if (up == 0) { from = std::min(from, q.x); to = std::max(to, q.x); if (std::abs(q.y) < room) above += z > over; if (z > -.02 && std::abs(q.y) < side) { if (q.x < 0) inner[0] = std::max(inner[0], q.x); else inner[1] = std::min(inner[1], q.x); } }
					/* Under the bridge behind the hinge, or above it. */
					if (slope == 0 && std::abs(q.y) < side) touch += (x < -.05 && z < .0 && z > -.40) || (z < -2.75 && x > 1.95) || x < -LEAF_BACK + 1.0;
					if (up == 1) ships += std::abs(q.x) < half * .4 && 2 * half > LEAF_SINGLE;
				});
			}
			CHECK(above == 0, "%d corners stand on a closed bridge (%.1f m, half %.0f)", above, side, half);
			CHECK(touch == 0, "%d corners of a bridge that opens touch its pier at %.2f (%.1f m, half %.0f, way %d)", touch, up, side, half, static_cast<int>(c.way));
			CHECK(ships == 0, "an open bridge is in the way of ships");
			if (up == 0) CHECK(to > half - .06 && to < half + 4.4 && from < -half, "a closed bridge ends at %.2f of %.2f", to, half);
			if (up == 0 && 2 * half > LEAF_SINGLE) CHECK(inner[1] - inner[0] < .06 && inner[1] >= inner[0], "%.3f m between two halves", inner[1] - inner[0]);
		}
		/* Beside another bridge, that side stays free. */
		a.left = false;
		int beside = 0; for (const Placement &p : BuildLeaf(a).still) Corners(p, [&](V3 q) { if (q.y > side + .16) { beside++; } });
		std::vector<Placement> all; PoseLeaf(a, .4, .5, 0, all); for (const Placement &p : all) Corners(p, [&](V3 q) { beside += q.y > side + .16; });
		CHECK(beside == 0, "%d corners stand beside a bridge without room", beside);
		/* The bridge itself leaves the gap open, and nothing else. */
		for (Style style : {Style::Auto, Style::Timber, Style::Stone, Style::Iron, Style::Steel, Style::Concrete}) {
			BridgeArt b; b.road = c.road; b.style = style; b.along = a.along; b.from = -half - 34; b.to = half + 7.5; b.half = side; b.gaps = {{0, half}}; b.ground = a.ground;
			int gap = 0; double near[2] = {-1e9, 1e9};
			for (const Placement &p : BuildBridge(b).still) Corners(p, [&](V3 q) { gap += std::abs(q.x) < half + LEAF_BACK - .5; if (q.x < 0) near[0] = std::max(near[0], q.x); else near[1] = std::min(near[1], q.x); });
			CHECK(gap == 0, "%d corners of a bridge of style %d stand in its gap", gap, static_cast<int>(style));
			CHECK(near[0] > -half - LEAF_BACK - .03 && near[1] < half + LEAF_BACK + .03, "a bridge of style %d ends at %.2f and %.2f before its gap", static_cast<int>(style), near[0], near[1]);
		}
	}
}

/* Walls cover the slope of the land, and steps lie above it. */
void Walls()
{
	for (bool steps : {false, true}) for (double high : {-6.0, -1.0, 1.0, 6.0}) {
		WallArt a;
		a.steps = steps;
		for (int i = 0; i <= 10; i++) a.points.push_back({i * 3.0, 0, 0, -1, 10, 10 + high, std::abs(high) * 2, i != 10});
		const Shape s = WallBody(a);
		double low = 1e9, top = -1e9, front = 0, back = 0, under = 0;
		int turned = 0;
		for (const Triangle &t : s.triangles) for (int k = 0; k < 3; k++) {
			const V3 p = t.p[k], n = Norm(Cross(t.p[1] - t.p[0], t.p[2] - t.p[0]));
			turned += Dot(n, t.n[k]) < 0;
			low = std::min(low, p.z); top = std::max(top, p.z); front = std::max(front, -p.y); back = std::max(back, p.y);
			if (steps && n.z > .9) { const double out = -p.y, land = 10 + std::copysign(std::clamp(out / 2, 0.0, std::abs(high)), high); under = std::max(under, land - p.z); }
		}
		CHECK(turned == 0, "%d corners of a wall look the wrong way", turned);
		CHECK(!s.triangles.empty(), "a wall has stones");
		CHECK(low < std::min(10.0, 10 + high) && top > std::max(10.0, 10 + high) - .2 && top < std::max(10.0, 10 + high) + (steps ? 1.3 : .6), "a wall goes from the foot to the top");
		if (!steps) CHECK(front >= 1 && back >= 1 && front < 1.8 && back < 1.8, "a wall covers the slope of the land");
		else CHECK(under < .08, "steps lie on the land");
		const WorksLook look = BuildWall(a);
		int rails = 0;
		for (const Placement &p : look.still) if (p.piece == piece::RAILING) rails++;
		CHECK((rails > 5) == (!steps && high < -.9), "a railing stands where people can fall");
	}
	WallArt none; none.points.resize(5);
	CHECK(WallBody(none).triangles.empty() && BuildWall(none).still.empty(), "no wall where nothing is seen");
}

/* Headquarters stay on their site, grow, and leave the air above the landing free. */
void Heads()
{
	double before[7] = {};
	for (int size = 0; size < 5; size++) for (int year : {1930, 1980}) for (bool landing : {false, true}) for (uint64_t seed = 0; seed < 7; seed++) { // 6 is the rainforest.
		HeadArt a; a.size = size; a.landing = landing; a.year = year; a.seed = seed; a.clime = static_cast<Clime>(seed % 4); a.dry = seed < 4;
		const TownLook look = BuildHead(a);
		int out = 0, air = 0, under = 0, colours = 0; double high = 0;
		auto see = [&](const Placement &p) {
			CHECK(p.piece >= 0 && p.piece < piece::COUNT, "a headquarters has a piece that is not there");
			colours += p.piece >= piece::HEAD_BADGE;
			const bool plant = p.piece == piece::FLAG || p.piece == piece::OAK || p.piece == piece::BIRCH || p.piece == piece::APPLE;
			Corners(p, [&](V3 q) {
				high = std::max(high, q.z);
				out += !plant && std::max(std::abs(q.x), std::abs(q.y)) > 13.45;
				if (landing && p.piece != piece::HELIPAD && p.piece != piece::HEAD_FRAME && std::hypot(q.x, q.y) < 9.5) { air += q.z > 11.02; under += q.z > 10.9; }
			});
		};
		for (const Placement &p : look.still) see(p);
		for (const Mover &m : look.moving) see(m.part);
		CHECK(out == 0, "%d corners of headquarters %d (landing %d) are outside the site", out, size, landing);
		CHECK(air == 0 && under == 0, "%d corners of headquarters %d stand above its landing, %d touch it", air, size, under);
		CHECK(colours > 0 && !look.marks.empty(), "headquarters %d has no badge or no lamps", size);
		if (!landing && year == 1980) { CHECK(high > before[seed] + 1, "headquarters %d of %d is not higher than the one before (%.1f, %.1f)", size, static_cast<int>(seed), high, before[seed]); before[seed] = high; }
	}
}

/* Rare events keep their number of parts in a phase, and nothing jumps between two pictures. */
void Troubles()
{
	using K = TroubleArt::Kind;
	using P = TroubleArt::Phase;
	const struct { K kind; P phase; double seconds; V3 from, to; } all[] = {
		{K::Airship, P::Comes, 130, {-6000, 0, 300}, {0, 0, 220}}, {K::Airship, P::Falls, 7, {0, 0, 220}, {40, 25, 0}}, {K::Airship, P::Stays, 60, {40, 25, 0}, {40, 25, 0}},
		{K::Visitors, P::Comes, 12, {900, 500, 1501}, {0, 0, 1}}, {K::Visitors, P::Follows, 25, {0, 0, 28}, {0, 0, 28}}, {K::Visitors, P::Stays, 600, {0, 0, 1}, {0, 0, 1}}, {K::Visitors, P::Leaves, 6, {0, 0, 1}, {-700, 900, 1501}},
		{K::Raid, P::Comes, 60, {-6000, 0, 160}, {0, 0, 160}}, {K::Raid, P::Leaves, 30, {0, 0, 160}, {3000, 0, 160}}, {K::CaveIn, P::Comes, 8, {}, {}}, {K::CaveIn, P::Stays, 30, {}, {}},
		{K::Submarine, P::Comes, 10, {0, 0, -14}, {30, 0, 0}}, {K::Submarine, P::Stays, 60, {30, 0, 0}, {120, 0, 0}}, {K::Submarine, P::Leaves, 10, {120, 0, 0}, {150, 0, -14}},
	};
	for (const auto &q : all) for (uint32_t seed = 0; seed < 4; seed++) {
		TroubleArt a; a.kind = q.kind; a.phase = q.phase; a.seed = seed; a.from = q.from; a.to = q.to;
		a.ground = [](double, double) { return 0.0; };
		TroubleLook look, next;
		size_t count = 0;
		for (int i = 0; i <= 40; i++) {
			a.part = i / 40.0; a.seconds = a.part * q.seconds; a.at = Mix(a.from, a.to, a.part);
			PoseTrouble(a, look);
			if (i == 0) count = look.parts.size();
			CHECK(look.parts.size() == count, "event %d has %zu parts instead of %zu", static_cast<int>(q.kind), look.parts.size(), count);
			for (const Placement &p : look.parts) CHECK(p.piece >= -1 && p.piece < piece::COUNT && std::isfinite(p.frame.o.x) && p.stretch.z > 0, "a part of event %d is wrong", static_cast<int>(q.kind));
			for (const Mark &m : look.marks) CHECK(m.size > 0 && std::isfinite(m.at.x), "a mark of event %d is wrong", static_cast<int>(q.kind));
			a.seconds += .02; PoseTrouble(a, next);
			for (size_t k = 0; k < std::min(next.parts.size(), look.parts.size()); k++) CHECK(Len(next.parts[k].frame.o - look.parts[k].frame.o) < 1, "a part of event %d jumps", static_cast<int>(q.kind));
			if (q.kind == K::Submarine && a.at.z == -14) for (const Placement &p : look.parts) Corners(p, [&](V3 v) { CHECK(v.z < 0, "the submarine can be seen before it comes up"); });
		}
	}
}

/* Light at night. */
void Nights()
{
	/* Each lamp in the table must be where the model has its glass. */
	for (int i = 0; i < piece::LIGHT_POOL; i++) {
		Placement p; p.piece = i;
		std::vector<NightLight> lights;
		LampsOf(std::span(&p, 1), {}, lights);
		if (lights.empty()) continue;
		const Shape s = MakePiece(i);
		for (const NightLight &l : lights) {
			double near = 1e9;
			for (const Triangle &t : s.triangles) if (t.paint.surface == Surface::Lamp) near = std::min(near, Len((t.p[0] + t.p[1] + t.p[2]) * (1 / 3.0) - l.at));
			CHECK(near < 1.65 || ((i == piece::SHOP_WINDOW || (i >= piece::SHOP_FLOWERS && i <= piece::SHOP_TOYS)) && near < 2.1) || (i == piece::LIGHT_MAST && near < 2.5) || (i == piece::RAMP_MAST && near < 2.5) || (i >= piece::TERMINAL_TOWN && i <= piece::TERMINAL_PORCH && near < 4.5) || (i == piece::HARBOUR_LIGHT || i == piece::PORTICO || i == piece::STONE_PORCH ? near < 2.6 : false) || (i == piece::ROAD_DEPOT_HALL && near < 3) || (i == piece::YARD_STORE && near < 2.5) || (i == piece::STATION_GLASS && near < 2), "the light of %s is %.2f m from its lamp", PieceAt(i).name.c_str(), near);
		}
	}
	/* A street of lamps: never too many, nothing jumps when the camera moves a little, and each lamp keeps its light. */
	std::vector<NightLight> lamps;
	for (int i = 0; i < 4000; i++) { NightLight l; l.at = {i % 80 * 25.0, i / 80 * 30.0, 3}; l.order = static_cast<float>(i % 97) / 97; l.reach = i % 40 == 0 ? 40 : 11; lamps.push_back(l); }
	auto shares = [&](V3 eye) {
		const NightPlan plan = PlanNight(lamps, eye, {1, 0});
		CHECK(plan.real.size() <= 24 && plan.pools.size() <= 1500 && plan.pools.size() > 800, "%zu real lights and %zu pools", plan.real.size(), plan.pools.size());
		std::map<std::array<long, 2>, std::pair<double, double>> all;
		for (const NightPlan::Real &r : plan.real) all[{std::lround(lamps[r.light].at.x), std::lround(lamps[r.light].at.y)}].first = r.share;
		for (const Placement &p : plan.pools) all[{std::lround(p.frame.o.x), std::lround(p.frame.o.y)}].second = p.tint.x;
		return all;
	};
	for (double x = 300; x < 1500; x += 77) {
		const V3 eye{x, 700, 40};
		auto a = shares(eye), b = shares(eye + V3{.5, .3, 0});
		for (const auto &[at, s] : a) {
			const auto t = b[at];
			CHECK(std::abs(s.first - t.first) < .12 && std::abs(s.second - t.second) < .12, "a lamp jumps from %.2f to %.2f", s.first, t.first);
			if (std::hypot(at[0] - x, at[1] - 700) < 200) CHECK(std::abs(s.first + s.second - 1) < .01, "a lamp near the camera has %.2f of its light", s.first + s.second);
		}
	}
	CHECK(PlanNight(lamps, {}, {0, 0}).pools.empty() && PlanNight(lamps, {}, {0, 0}).real.empty(), "lamps are on by day");
	/* All light of a pool lies in the model that draws it. */
	for (bool ahead : {false, true}) {
		NightLight l; l.ahead = ahead; l.reach = 10; l.way = {0, 1, 0}; l.at = {3, 4, 5};
		const Placement p = PoolOf(l, 1);
		const Shape hull = MakePiece(p.piece);
		CHECK(hull.triangles.size() < 200, "the model of a pool is too heavy");
		Random r(3);
		for (int i = 0; i < 20000; i++) {
			const double x = r.Around(1.1), y = r.Around(1.1), z = r.Around(1.1);
			const V3 at = p.frame.At(V3{x, y, z} * p.scale);
			const double lit = PoolAt(p, at, Norm(p.frame.o - at)).x;
			CHECK(lit >= 0 && std::isfinite(lit), "a pool has no sound light");
			if (lit < (ahead ? 12 : 2)) continue;
			bool inside = true;
			for (const Triangle &t : hull.triangles) inside = inside && Dot(V3{x, y, z} - t.p[0], Cross(t.p[1] - t.p[0], t.p[2] - t.p[0])) > -1e-6;
			CHECK(inside, "light of %.1f at %.2f %.2f %.2f lies outside its model", lit, x, y, z);
		}
	}
	/* Vehicles: the same number of parts with and without light, white in front and red behind. */
	for (int c = 0; c < static_cast<int>(Car::End); c++) for (double way : {1.0, -1.0}) {
		Frame f;
		size_t count = 0;
		for (int k = 0; k < 4; k++) {
			NightPose pose;
			LightCar(static_cast<Car>(c), f, {way, 0, 0}, k & 1, k & 2, pose);
			if (k == 0) count = pose.parts.size();
			CHECK(count > 0 && pose.parts.size() == count && pose.lights.size() == (k & 1), "vehicle %d has %zu parts and %zu lights", c, pose.parts.size(), pose.lights.size());
			for (const Placement &p : pose.parts) {
				if (p.piece == piece::GLOW_WHITE) CHECK((k & 1) && p.frame.o.x * way > 0, "a white lamp is behind");
				if (p.piece == piece::GLOW_RED) CHECK((k & 2) && p.frame.o.x * way < 0, "a red lamp is in front");
			}
		}
	}
	for (int c = 0; c < static_cast<int>(Road::End); c++) {
		RoadArt a; a.road = static_cast<Road>(c);
		std::vector<V3> holds;
		for (double h : HoldsOf(a.road)) holds.push_back({-h, 0, 0});
		NightPose pose;
		LightRoad(a, holds, false, pose);
		CHECK(pose.lights.size() == 1 && pose.lights[0].way.x > .9 && pose.lights[0].at.x > -3, "road vehicle %d has no light ahead", c);
	}
	for (int c = 0; c < static_cast<int>(Boat::End); c++) { NightPose pose; LightBoat(static_cast<Boat>(c), {}, pose); CHECK(pose.parts.size() >= 3, "ship %d has too few lamps", c); }
	for (int c = 0; c < static_cast<int>(Plane::End); c++) { NightPose a, b; LightPlane(static_cast<Plane>(c), {}, true, a); LightPlane(static_cast<Plane>(c), {}, false, b); CHECK(a.parts.size() == 1 && b.parts.size() == 1 && a.lights.size() == 1 && b.lights.empty(), "aircraft %d has no landing light", c); }
}

/* Signs, bought land, tolls, roundabouts, second entrances and halls. */
/** Lookouts: found where there is something to see, and whole on every kind of land that is not too steep. */
static void Views()
{
	double turn = 0;
	const auto look = [&](SafeFunction<double(double, double)> ground, SafeFunction<bool(double, double)> water) { ViewAsk a; a.ground = std::move(ground); a.water = std::move(water); a.out = .3; return ViewFrom(a, turn); };
	const auto level = [](double, double) { return 5.0; }; const auto dry = [](double, double) { return false; }; const auto lake = [](double x, double y) { return std::hypot(x - 120, y) < 50; };
	CHECK(look(level, dry) == 0, "a plain is no view");
	CHECK(look(level, lake) > VIEW_GOOD && std::abs(turn) < .5, "a lake is a view, %.2f towards %.2f", look(level, lake), turn);
	CHECK(look([](double x, double) { return x > 20 && x < 40 ? 12.0 : 5.0; }, lake) < VIEW_GOOD, "not behind a hill");
	CHECK(look([](double x, double) { return 60 - std::clamp(x, 0.0, 250.0) * .22; }, dry) > VIEW_GOOD, "a valley is a view");
	int whole = 0;
	for (int world = 0; world < 5; world++) for (int seed = 0; seed < 40; seed++) {
		ViewArt a; a.seed = seed; a.clime = world == 1 ? Clime::Cold : world == 2 || world == 3 ? Clime::Hot : world == 4 ? Clime::Toy : Clime::Mild; a.dry = world == 2; a.year = 1880 + seed * 4; a.frame = Frame{{70, -30, 8}}.Turned(seed);
		const double fall = seed % 8 * .15; const Frame f = a.frame; a.ground = [=](double x, double y) { const V3 d = V3{x, y, 8} - f.o; return 8 - fall * std::max(0.0, Dot(d, f.x)) + .03 * Dot(d, f.y); };
		const ViewLook l = BuildView(a); whole += !l.still.empty();
		CHECK(l.still.empty() || (!l.seats.empty() && l.crew.size() >= 3 && l.still.size() < 60), "lookout %d has %zu pieces", seed, l.still.size());
		for (const Placement &p : l.still) { const V3 d = p.frame.o - f.o; const double x = Dot(d, f.x), y = Dot(d, f.y); CHECK(Finite(p.frame.o) && x > -2 && x < VIEW_DEEP + .1 && y > -VIEW_WIDE / 2 - .1 && y < VIEW_WIDE / 2 + 3 && d.z > -6 && d.z < 1, "%s of a lookout stands at %.1f %.1f %.1f", PieceAt(p.piece).name.c_str(), x, y, d.z); }
		CHECK(BuildView(a).still.size() == l.still.size(), "a lookout is always the same");
	}
	CHECK(whole > 150, "%d of 200 lookouts fit", whole);
}

void Places()
{
	Views();
	for (double inner : {12.0, 16.0, 20.0, 24.0, 36.0}) for (uint64_t seed = 0; seed < 12; seed++) {
		RingArt a; a.inner = inner; a.seed = seed; a.arms = {.2, 1.9, 3.6, 4.9}; a.left_hand = seed % 2 != 0;
		a.ground = [](double x, double y) { return .03 * x - .02 * y; };
		const TownLook look = BuildRingIsland(a);
		int boards = 0;
		for (const Placement &p : look.still) {
			const V3 o = p.frame.o;
			boards += p.piece == (a.left_hand ? piece::SIGN_BEND_LEFT : piece::SIGN_BEND);
			CHECK(std::hypot(o.x, o.y) < inner - 1.4 && std::abs(o.z + .02 - RingHeight(a, o.x, o.y)) < 1e-6, "something does not stand on the lawn of a roundabout");
			const double r = std::hypot(o.x, o.y);
			for (double way : a.arms) if (r > inner * .7 && p.piece != piece::SIGN_BEND && p.piece != piece::SIGN_BEND_LEFT) CHECK(std::cos(std::atan2(o.y, o.x) - way) < std::cos(.25), "something hides the arrows of a roundabout");
		}
		CHECK(boards == 4, "a roundabout has %d boards", boards);
		const Shape s = PaveRingIsland(a);
		for (const Triangle &t : s.triangles) { const V3 n = Norm(Cross(t.p[1] - t.p[0], t.p[2] - t.p[0])); CHECK(n.z > -.05 && Dot(n, t.n[0]) > 0, "the island of a roundabout has a wrong face"); }
	}
	CHECK(BuildLandPosts({{0, 0}}, 16, {}, {}, {}).size() == 4 && BuildLandPosts({{0, 0}, {1, 0}, {0, 1}, {1, 1}}, 16, {}, {}, {}).size() == 8, "posts of bought land are wrong");
	for (double length : {30.0, 60.0, 180.0}) for (double at = 4; at < length - 3; at += 2) for (double way : {-14.0, 22.0}) {
		PlatformSite p; p.length = length; p.width = 7; p.left = p.right = true; p.seed = 4; p.canopy = 1;
		p.along = [](double s) { Frame f; f.o = {400 - 400 * std::cos(s / 400), 400 * std::sin(s / 400), 1}; return f.Turned(-s / 400); };
		const PlatformSite before = p;
		AddDoorStairs(p, at);
		CHECK(p.stairs.size() + p.stairs_back.size() == 1, "an entrance has no stairs");
		const WorksLook door = BuildDoor(p, at, way, [](double, double) { return .3; });
		CHECK(door.still.size() == BuildDoor(before, at, way, [](double, double) { return .3; }).still.size(), "an entrance is not the same before its stairs are added");
		V3 landing, first{1e9, 0, 0};
		for (const Placement &q : BuildPlatform(p)) if (IsStairs(q.piece)) landing = q.frame.At({0, STAIRS_LENGTH - .9, BRIDGE_HEIGHT});
		for (const Placement &q : door.still) if ((q.piece == piece::FOOTBRIDGE || (q.piece >= piece::FOOTBRIDGE_COLD && q.piece <= piece::FOOTBRIDGE_TOY)) && Len(q.frame.o - landing) < Len(first - landing)) first = q.frame.o;
		CHECK(std::abs(Len(first - landing) - 1.9) < .3, "the bridge begins %.2f m from the stairs", Len(first - landing));
		const V3 out = p.along(at).At({-way, 0, 0});
		for (const Placement &q : door.still) if (q.piece == piece::DOOR_SHAFT) CHECK(std::hypot(q.frame.o.x - out.x, q.frame.o.y - out.y) < .01 && q.frame.o.z == .3 && Dot(q.frame.x, out - landing) > 0, "the tower stands in the wrong place");
	}
	/* Who waits in a yard with bays stands on an island, not in a bench or a post, and leaves the way along the bus free. */
	for (int k = 0; k < 24; k++) {
		BayYardArt y; y.seed = k; y.bays = 2 + k % 9; y.truck = k % 3 == 0; y.tram = k % 3 == 1; y.hall = k % 2; y.corner.o = {300, 200, 5};
		y.corner = y.corner.Turned(k * .7); if (k % 4 > 1) y.corner.y = y.corner.y * -1;
		const std::vector<WaitArt> rooms = WaitOnBays(y); const WorksLook yard = BuildBayYard(y);
		CHECK(static_cast<int>(rooms.size()) == y.bays, "%zu places to wait for %d bays", rooms.size(), y.bays);
		size_t all = 0;
		for (const WaitArt &w : rooms) for (const Placement &q : BuildWaiting(w, std::vector<Waiting>{{y.truck ? Goods::Crates : Goods::People, {1, 1, 1}, 5}})) {
			all++;
			double island = 1e9, near = 1e9;
			for (const Placement &o : yard.still) {
				const V3 d = q.frame.o - o.frame.o; const double s = std::abs(Dot(d, o.frame.x)), x = std::abs(Dot(d, o.frame.y));
				if (o.piece == piece::BAY_ISLAND) island = std::min(island, std::max(s / 7.2, x / .35));
				else if (o.piece == piece::BAY_ROOF) for (double at : {-4.2, 0.0, 4.2}) near = std::min(near, std::hypot(Dot(d, o.frame.x) - at, x));
				else if (o.piece != piece::CRATES || !y.truck) near = std::min(near, std::hypot(d.x, d.y));
			}
			CHECK(island < 1 && near > .3, "somebody in yard %d waits %.2f from the island, %.2f from something", k, island, near);
			CHECK(std::abs(q.frame.o.z - 5.165) < (y.truck ? 1.5 : .01), "somebody waits at a height of %.2f", q.frame.o.z);
		}
		CHECK(all >= rooms.size() * 2, "only %zu wait in yard %d", all, k);
	}
	HallArt h; h.bays = 7; h.length = 35;
	int columns = 0;
	for (const Placement &q : BuildHall(h).still) if (q.piece == piece::HALL_COLUMN) columns++;
	CHECK(columns == 24, "a hall has %d columns", columns);
	/* Smoke, trails, sparks and lamps. */
	const Path path = [](double ago) { return V3{-30 * ago, 0, 200}; };
	for (int kind = 0; kind < static_cast<int>(SmokeKind::End); kind++) {
		std::vector<Puff> a, b;
		PoseSmoke(static_cast<SmokeKind>(kind), path, .3, 1, {1, 0, 0}, 50, 3, a); PoseSmoke(static_cast<SmokeKind>(kind), path, .3, 1, {1, 0, 0}, 50, 3, b);
		CHECK(a.size() > 8 && a.size() < 40 && a.size() == b.size() && a[3].at.x == b[3].at.x, "smoke %d has %zu balls", kind, a.size());
		for (const Puff &p : a) CHECK(p.at.z >= 199 && p.thick > 0 && p.thick <= 1 && p.size.x > 0, "a ball of smoke is wrong");
		b.clear(); PoseSmoke(static_cast<SmokeKind>(kind), path, .3, 0, {}, 50, 3, b); CHECK(b.empty(), "an engine that rests smokes");
	}
	std::vector<Puff> trail, sparks;
	PoseTrail(path, 99, 0, 1, trail);
	CHECK(trail.size() > 40 && trail.size() < 60, "a trail has %zu balls", trail.size());
	for (size_t i = 1; i < trail.size(); i++) CHECK(trail[i].size.y > trail[i - 1].size.y && Len(trail[i].at - trail[i - 1].at) < trail[i].size.x * .7, "a trail has a gap");
	PoseSparks({}, {1, 0, 0}, 0, 5, 1, sparks); CHECK(sparks.empty(), "sparks without a reason");
	PoseSparks({}, {1, 0, 0}, 1, 5, 1, sparks); CHECK(sparks.size() > 8, "a crash has no sparks");
	for (int i = 0; i < 12; i++) {
		size_t count = 0;
		for (double t = 0; t < 3; t += .07) { std::vector<Placement> l; PosePlaneLamps(static_cast<Plane>(i), {}, t > 1, t, 5, l); if (t == 0) count = l.size(); CHECK(l.size() == count && count >= 3, "aircraft %d has %zu lamps", i, l.size()); }
	}
}

/* Each choice of each part of a face changes the picture, and any numbers give a whole one. */
void Icons()
{
	std::set<std::vector<uint8_t>> seen;
	for (int i = 0; i < ICONS; i++) {
		IconArt a; a.icon = static_cast<Icon>(i); a.size = 32;
		const std::vector<uint8_t> px = DrawIcon(a);
		const std::string name = NameOf(a.icon);
		CHECK(px.size() == 32 * 32 * 4, "icon %s has all its pixels", name.c_str());
		int there = 0, edge = 0;
		for (int j = 0; j < 32; j++) for (int k = 0; k < 32; k++) {
			const int alpha = px[(j * 32 + k) * 4 + 3];
			there += alpha > 200;
			if (j == 0 || k == 0 || j == 31 || k == 31) edge += alpha > 200;
		}
		CHECK(there > 90, "icon %s is large enough: %d", name.c_str(), there);
		CHECK(edge < 5, "icon %s is not cut off: %d", name.c_str(), edge);
		CHECK(seen.insert(px).second, "icon %s is not the same as another one", name.c_str());
	}
	std::set<std::vector<uint8_t>> badges;
	for (int i = 0; i < static_cast<int>(Badge::End); i++) { IconArt a; a.icon = Icon::Station; a.badge = static_cast<Badge>(i); a.size = 32; badges.insert(DrawIcon(a)); }
	CHECK(badges.size() == static_cast<size_t>(Badge::End), "badges differ");
	IconArt a; a.icon = Icon::Bus; const auto red = DrawIcon(a); a.accent = Rgb(0x3F7FBE); CHECK(red != DrawIcon(a), "a bus takes the colour of its company");
	int w = 0, h = 0; const auto all = DrawIcons(16, 16, w, h); CHECK(all.size() == static_cast<size_t>(w) * h * 4 && w == 256, "one picture with all icons");
}

void Faces()
{
	FaceArt a; a.width = 48; a.height = 60;
	a.parts = {1, 0, 0, 2, 1, 0, 0, 0, 0, 0};
	for (int part = 0; part < FACE_PARTS; part++) {
		std::set<std::vector<uint8_t>> seen;
		FaceArt b = a;
		for (int i = 0; i < FACE_CHOICES[part]; i++) { b.parts[part] = static_cast<uint8_t>(i); seen.insert(DrawFace(b)); }
		CHECK(static_cast<int>(seen.size()) == FACE_CHOICES[part], "%s has only %zu different choices", NameOf(static_cast<FacePart>(part)), seen.size());
	}
	Random r(3);
	int beards = 0, glasses = 0;
	for (int i = 0; i < 400; i++) {
		std::array<uint8_t, FACE_PARTS> any; for (uint8_t &p : any) p = static_cast<uint8_t>(r.Below(256));
		const auto s = Settled(any);
		for (int k = 0; k < FACE_PARTS; k++) CHECK(s[k] < FACE_CHOICES[k], "a settled face has no choice %d", s[k]);
		CHECK(Settled(s) == s, "a settled face changes");
		beards += s[8] > 1; glasses += s[9] >= 8;
	}
	CHECK(beards > 60 && beards < 200 && glasses > 80 && glasses < 220, "%d beards and %d glasses on 400 faces", beards, glasses);
	for (int w : {17, 64, 300}) { a.width = w; a.height = w * 5 / 4; const auto p = DrawFace(a); CHECK(p.size() == static_cast<size_t>(w) * (w * 5 / 4) * 4 && p[3] == 255, "a face of %d has the wrong size", w); }
}

void Panels()
{
	for (Mood m : {Mood::Day, Mood::Evening}) {
		const Palette &p = PaletteOf(m);
		for (V3 ground : {p.paper, p.card}) { CHECK(Contrast(p.ink, ground) > 7, "text is hard to read"); for (V3 c : {p.soft, p.good, p.bad, p.gold}) CHECK(Contrast(c, ground) >= 4.5, "a colour of text has only %.1f", Contrast(c, ground)); }
		for (int i = 0; i < static_cast<int>(Skin::End); i++) for (double k : {1.0, 4.0 / 3, 2.0}) {
			const SkinPicture s = DrawSkin({static_cast<Skin>(i), k, m});
			CHECK(s.pixels.size() == static_cast<size_t>(s.side) * s.side * 4 && s.side == 2 * s.corner + 2 && s.out < s.corner, "skin %d has the wrong size", i);
			if (i >= static_cast<int>(Skin::Coin)) continue; // Medals have one size.
			/* What is stretched must not change along it. */
			const size_t mid = static_cast<size_t>(s.corner);
			for (int j = 0; j < s.side; j++) for (int c = 0; c < 4; c++) CHECK(s.pixels[(static_cast<size_t>(j) * s.side + mid) * 4 + c] == s.pixels[(static_cast<size_t>(j) * s.side + mid + 1) * 4 + c], "skin %d cannot be stretched to the side", i);
			for (int j = 0; j < s.side; j++) for (int c = 0; c < 4; c++) CHECK(std::abs(s.pixels[(mid * s.side + j) * 4 + c] - s.pixels[((mid + 1) * s.side + j) * 4 + c]) <= 2, "skin %d cannot be stretched upwards", i);
		}
	}
	for (int i = 0; i < 16; i++) { CHECK(Contrast(InkOn(PaintOf(i)), PaintOf(i)) >= 3, "the title on %s has only %.1f", NameOfPaint(i), Contrast(InkOn(PaintOf(i)), PaintOf(i))); for (int j = 0; j < i; j++) CHECK(Len(PaintOf(i) + PaintOf(j) * -1) > .03, "%s and %s are too equal", NameOfPaint(i), NameOfPaint(j)); }
	GraphArt g; g.width = 200; g.height = 100;
	CHECK(DrawGraph(g).pixels.size() == 200u * 100 * 4, "an empty graph fails");
	g.lines = {{{std::nan(""), 3, 5, -2}, Rgb(0xFF0000)}, {{1}, Rgb(0x00FF00)}, {{}, Rgb(0x0000FF)}};
	for (bool bars : {false, true}) { g.bars = bars; const auto p = DrawGraph(g); CHECK(p.ticks.size() >= 3 && p.ticks.front().value <= -2 && p.ticks.back().value >= 5 && p.ticks.front().y > p.ticks.back().y, "the numbers beside a graph are wrong"); }
	std::set<std::vector<uint8_t>> seen; for (int i = 0; i < 8; i++) seen.insert(DrawGraphSign(i, {}, 20)); for (int i = 0; i < static_cast<int>(Glyph::End); i++) seen.insert(DrawGlyph(static_cast<Glyph>(i), {}, 20));
	CHECK(seen.size() == 8 + static_cast<size_t>(Glyph::End), "two signs are equal");
	for (double size : {1.0, .62}) for (Mood mood : {Mood::Day, Mood::Evening}) {
		std::set<std::vector<uint8_t>> all;
		for (int i = 0; i < static_cast<int>(Scene::End); i++) for (int j = 0; j < static_cast<int>(Press::End); j++) {
			BarArt b; b.scene = static_cast<Scene>(i); b.press = static_cast<Press>(j); b.size = size; b.mood = mood;
			const BarPicture p = DrawBarButton(b);
			CHECK(p.pixels.size() == static_cast<size_t>(p.width) * p.height * 4 && p.icon_x > p.x && p.icon_x + p.icon < p.x + p.wide && p.icon_y >= 0 && p.y + p.high < p.height, "button %d %d has the wrong size", i, j);
			for (int k = 0; k < p.width; k++) CHECK(p.pixels[static_cast<size_t>(k) * 4 + 3] < 4 && p.pixels[(static_cast<size_t>(p.height - 1) * p.width + k) * 4 + 3] < 12, "the shadow of button %d %d is cut", i, j);
			all.insert(p.pixels);
		}
		CHECK(all.size() == static_cast<size_t>(Scene::End) * static_cast<size_t>(Press::End), "two buttons are equal");
	}
}

/* Gardens never overlap, whatever way the houses stand. */
void Yards()
{
	Random r(77);
	for (int round = 0; round < 40; round++) {
		std::vector<Lot> lots;
		const double bend = r.In(-.02, .02), back = r.In(38, 50);
		for (int side = 0; side < 2; side++) for (int i = 0; i < 6; i++) {
			Lot l; l.width = r.In(8, 16); l.depth = r.In(8, 14); const double s = (i - 2.5) * 18.5;
			l.frame.o = {side == 0 ? -l.depth / 2 + bend * s * s * .5 : -back + l.depth / 2 + bend * s * s * .5, s, 0};
			l.frame = l.frame.Turned((side == 0 ? 0 : Pi) - std::atan(bend * s));
			lots.push_back(l);
		}
		std::vector<YardArt> yards;
		for (size_t i = 0; i < lots.size(); i++) { std::vector<Lot> near = lots; near.erase(near.begin() + static_cast<long>(i)); yards.push_back(YardOf(lots[i], near, {})); yards.back().seed = r.Bits(); yards.back().clime = static_cast<Clime>(round % 4); yards.back().year = 1900 + round * 3; }
		int wrong = 0, tests = 0, found = 0;
		for (size_t i = 0; i < yards.size(); i++) {
			const YardArt &y = yards[i];
			if (y.use == YardUse::None) continue;
			found++;
			for (int a = 0; a <= 8; a++) for (int b = 0; b <= 8; b++) {
				const V3 p = y.frame.At({y.x0 + (y.x1 - y.x0) * a / 8, y.y0 + (y.y1 - y.y0) * b / 8, 0});
				tests++;
				for (size_t j = 0; j < yards.size(); j++) {
					if (j == i) continue;
					const V3 d = p - yards[j].frame.o; const double u = Dot(d, yards[j].frame.x), v = Dot(d, yards[j].frame.y);
					const YardArt &o = yards[j];
					const bool yard = o.use != YardUse::None && u > o.x0 + .4 && u < o.x1 - .4 && v > o.y0 + .4 && v < o.y1 - .4, house = std::abs(u) < lots[j].depth / 2 && std::abs(v) < lots[j].width / 2;
					if (yard || house) { wrong++; break; }
				}
			}
			const std::vector<Placement> out = BuildYard(y);
			CHECK(!out.empty() && out.size() < 130, "a yard has %zu pieces", out.size());
			for (const Placement &p : out) { const V3 d = p.frame.o - y.frame.o; const double u = Dot(d, y.frame.x), v = Dot(d, y.frame.y); CHECK(u > y.x0 - .1 && u < y.x1 + .1 && v > y.y0 - .1 && v < y.y1 + .1, "%s stands outside its yard", PieceAt(p.piece).name.c_str()); }
		}
		CHECK(found >= 9 && wrong == 0, "%d yards, %d of %d places lie in another plot", found, wrong, tests);
	}
}

/* Houses of the south stand on their plot, for every kind and size, and a free corner is filled without leaving it. */
void South()
{
	for (int kind = 0; kind < static_cast<int>(Town::End); kind++) for (int seed = 0; seed < 12; seed++) {
		TownArt a; a.kind = static_cast<Town>(kind); if (!HasAdobe(a.kind)) continue;
		a.clime = Clime::Hot; a.seed = seed; a.width = 5 + seed * 1.7; a.depth = 6 + seed % 5 * 2; a.floors = 1 + seed % 5; a.left = seed % 3 == 0; a.right = seed % 4 == 0; a.front = seed % 2 ? 3 : 0;
		const TownLook look = BuildTown(a);
		int doors = 0;
		for (const Placement &p : look.still) {
			if (p.piece == piece::ADOBE_DOOR && std::abs(p.frame.o.z) < .01) doors++;
			if (p.piece >= piece::ADOBE_BLANK && p.piece <= piece::ADOBE_DOME) CHECK(std::abs(p.frame.o.x) < a.depth / 2 + .01 && std::abs(p.frame.o.y) < a.width / 2 + .01 && p.frame.o.z < a.floors * ADOBE_FLOOR + .2, "%s leaves its plot", PieceAt(p.piece).name.c_str());
		}
		CHECK(doors == 1 && look.still.size() < 260, "a house of the south has %d doors and %zu pieces", doors, look.still.size());
		/* The same plot in the rainforest: one door below, and its walls, posts and veranda stay on the plot. */
		a.dry = false; a.year = 1880 + seed * 10;
		const TownLook hut = BuildTown(a);
		int below = 0, roofs = 0;
		for (const Placement &p : hut.still) {
			below += p.piece == piece::HUT_DOOR && p.frame.o.z < 1;
			roofs += p.piece == piece::HUT_THATCH || p.piece == piece::HUT_TIN;
			if (p.piece >= piece::HUT_BLANK && p.piece <= piece::HUT_DECK_OPEN) CHECK(std::abs(p.frame.o.x) < a.depth / 2 + .01 && std::abs(p.frame.o.y) < a.width / 2 + .01, "%s leaves its plot", PieceAt(p.piece).name.c_str());
			if (p.piece == piece::HUT_THATCH || p.piece == piece::HUT_TIN) { const double half = 4 * (std::abs(p.frame.x.y) > .5 ? p.stretch.x : p.stretch.y); CHECK((!a.right || p.frame.o.y + half < a.width / 2 + .01) && (!a.left || p.frame.o.y - half > -a.width / 2 - .01), "A roof hangs over the neighbour"); }
		}
		CHECK(below == 1 && roofs == 1 && hut.still.size() < 420, "a house of the rainforest has %d doors, %d roofs and %zu pieces", below, roofs, hut.still.size());
	}
	for (int kind = 0; kind < static_cast<int>(Town::End); kind++) for (int seed = 0; seed < 16; seed++) {
		/* Public buildings: on their plot at every size, with a way in, and not too many parts. */
		TownArt a; a.kind = static_cast<Town>(kind); if (!HasSouthHall(a.kind)) continue;
		a.clime = Clime::Hot; a.halls = true; a.dry = seed % 2; a.seed = seed; a.width = 7 + seed * 1.8; a.depth = 8 + seed % 6 * 3; a.floors = 1 + seed % 3; a.front = seed % 3 ? 3 : 0; a.year = 1870 + seed * 9;
		const TownLook look = BuildTown(a);
		int doors = 0;
		for (const Placement &p : look.still) {
			doors += (p.piece == piece::HUT_DOOR || p.piece == piece::ADOBE_DOOR || p.piece == piece::ADOBE_GATE || p.piece == piece::WOOD_GATE) && p.frame.o.z < 1;
			if ((p.piece >= piece::HUT_BLANK && p.piece <= piece::HUT_DECK_OPEN) || (p.piece >= piece::ADOBE_BLANK && p.piece <= piece::ADOBE_DOME)) CHECK(std::abs(p.frame.o.x) < a.depth / 2 + .01 && std::abs(p.frame.o.y) < a.width / 2 + .01, "%s of public building %d leaves its plot of %.0f x %.0f", PieceAt(p.piece).name.c_str(), kind, a.width, a.depth);
			CHECK(p.stretch.x > 0 && p.stretch.y > 0 && p.stretch.z > 0 && p.scale > 0, "%s has no size", PieceAt(p.piece).name.c_str());
		}
		CHECK((doors >= 1 || a.kind == Town::MarketHall) && look.still.size() < 900, "public building %d has %d doors and %zu pieces", kind, doors, look.still.size());
	}
	/* Ways of an industry: on the land, not through a building, with people at work beside the parts. */
	int joined = 0, places = 0;
	for (int style = 0; style < static_cast<int>(Style::End); style++) for (int seed = 0; seed < 4; seed++) {
		WorksArt w; w.style = static_cast<Style>(style); w.seed = seed; w.varied = w.ways = true; w.clime = static_cast<Clime>(seed);
		w.ground = [](double x, double y) { return 5 + .8 * std::sin(x / 23) + .6 * std::cos(y / 17); };
		const auto add = [&](Part kind, double x, double y, double turn, double wide, double deep, double high) { w.parts.push_back({kind, {x, y, w.ground(x, y)}, turn, wide, deep, high}); };
		add(Part::Hall, 0, 0, .2, 32, 14, 9); add(Part::Shed, 34, 12, .2 + Pi / 2, 14, 8, 5); add(Part::Yard, 4, 30, .2, 20, 14, 0); add(Part::Heap, -30, 24, 0, 14, 13, 6); add(Part::Office, -34, -8, .2, 12, 9, 6); for (WorksPart &p : w.parts) p.year = 1900 + seed * 35;
		const WorksLook look = BuildWorks(w), again = BuildWorks(w);
		CHECK(look.body.triangles.size() == again.body.triangles.size() && look.ways.size() == again.ways.size() && look.still.size() == again.still.size(), "an industry is not the same twice");
		places++; joined += look.ways.size() >= 2;
		const auto inside = [&](V3 q, double room) { for (const WorksPart &p : w.parts) { if (p.kind == Part::Yard) continue; const double c = std::cos(p.turn), n = std::sin(p.turn), x = q.x - p.at.x, y = q.y - p.at.y; if (std::abs(x * c + y * n) < p.width / 2 + room && std::abs(y * c - x * n) < p.depth / 2 + room) return true; } return false; };
		for (const WorksWay &way : look.ways) {
			for (V3 q : way.line) CHECK(!inside(q, 0) && std::abs(q.z - w.ground(q.x, q.y)) < .01, "a way of style %d goes through a building or leaves the land", style);
			const Pavement walk = WalkOn(way, seed);
			if (walk.people) for (double s : {0.0, walk.length / 3, walk.length}) CHECK(std::isfinite(walk.along(s).o.z), "a way leads nowhere");
		}
		for (const Crew &c : look.crew) CHECK(!inside(c.at.o, -.5), "somebody of style %d works in a wall", style);
		/* A new hall on the ways: nobody walks through it, the rest stays, and a finished one has a way. */
		w.parts.push_back({Part::Hall, {-18, 14, w.ground(-18, 14)}, .2, 14, 10, 8});
		w.parts.back().later = true;
		for (double built : {0.0, .5, 1.0}) {
			w.parts.back().built = built;
			const WorksLook grown = BuildWorks(w);
			for (const WorksWay &way : grown.ways) for (V3 q : way.line) CHECK(!inside(q, 0), "a way of style %d goes through a new part", style);
			for (const WorksWay &way : look.ways) if (std::none_of(way.line.begin(), way.line.end(), [&](V3 q) { return inside(q, .5); })) CHECK(std::any_of(grown.ways.begin(), grown.ways.end(), [&](const WorksWay &g) { return g.line.size() == way.line.size() && Len(g.line.front() - way.line.front()) < 1e-9; }), "a way of style %d changed for nothing", style);
			CHECK(look.ways.empty() || grown.ways.size() + 1 >= look.ways.size(), "style %d lost its ways when it grew", style);
		}
		w.ways = false;
		CHECK(BuildWorks(w).ways.empty() && BuildWorks(w).body.triangles.empty(), "ways without asking");
	}
	CHECK(joined > places * .9, "only %d of %d industries have ways", joined, places);
	/* The fuller the shops, the more stalls, and none stands in another or outside the plot. */
	for (Town kind : {Town::Square, Town::MarketHall}) for (Clime clime : {Clime::Mild, Clime::Hot}) for (int seed = 0; seed < 8; seed++) {
		TownArt a; a.kind = kind; a.clime = clime; a.halls = true; a.seed = seed; a.width = 18 + seed * 3; a.depth = 16 + seed * 2;
		size_t before = 0;
		for (double full : {0.0, .3, .6, 1.0}) {
			a.trade = full;
			std::vector<V3> at;
			for (const Placement &p : BuildTown(a).still) if (p.piece == piece::STALL) {
				if (kind == Town::Square) CHECK(std::abs(p.frame.o.x) < a.depth / 2 && std::abs(p.frame.o.y) < a.width / 2, "a stall stands beside its square");
				for (const V3 &q : at) CHECK(Len(q - p.frame.o) > 2.4, "two stalls stand in each other on a square of %.0f by %.0f", a.width, a.depth);
				at.push_back(p.frame.o);
			}
			CHECK(at.size() >= std::max<size_t>(1, before), "fuller shops, and fewer stalls: %zu after %zu", at.size(), before);
			before = at.size();
		}
	}
	for (int i = 0; i < 400; i++) {
		PatchArt p; p.radius = i % 60 * .1; p.seed = i; p.clime = static_cast<Clime>(i % 4); p.year = i % 2 ? 1900 : 1990;
		const auto out = BuildPatch(p);
		CHECK((p.radius < 1) == out.empty(), "a patch of %.1f m has %zu pieces", p.radius, out.size());
		for (const Placement &q : out) CHECK(std::hypot(q.frame.o.x, q.frame.o.y) < p.radius, "something stands outside a patch");
	}
}

/** Free lawns: every kind comes, stays in its circle and never stands in a tree. */
static void Greens()
{
	/* Large buildings follow their world: no slate roofs in the south, no birches in the desert, and other colours everywhere. */
	for (Town kind : {Town::Offices, Town::GlassTower, Town::DepartmentStore}) for (int seed = 0; seed < 8; seed++) {
		std::vector<V3> first;
		for (int world = -1; world < 4; world++) {
			TownArt a; a.kind = kind; a.seed = seed; a.width = 16; a.depth = 14; a.floors = 6; a.year = std::array{1900, 1940, 1985, 2001}[seed % 4]; a.varied = a.tones = a.periods = true;
			a.clime = std::array{Clime::Mild, Clime::Cold, Clime::Hot, Clime::Hot, Clime::Toy}[world + 1]; a.dry = world == 1;
			V3 sum{};
			for (const Placement &p : BuildTown(a).still) { CHECK((world != 1 && world != 2) || p.piece < piece::MANSARD || p.piece > piece::MANSARD_HIGH, "a steep roof of slate in the south"); CHECK(world < 1 || p.piece != piece::BIRCH, "a birch in world %d", world); sum = sum + p.tint; }
			for (const V3 &other : first) CHECK(kind == Town::GlassTower || Len(sum - other) > .5, "kind %d has the same colours in world %d", static_cast<int>(kind), world);
			first.push_back(sum);
		}
	}
	/* Squares, parks and gardens have the plants of their world. */
	for (int world = 0; world < 3; world++) for (int seed = 0; seed < 24; seed++) {
		const Clime clime = world == 0 ? Clime::Cold : Clime::Hot;
		std::vector<Placement> all;
		for (Town kind : {Town::Square, Town::Park}) { TownArt a; a.kind = kind; a.seed = seed; a.width = a.depth = 30; a.year = 1950; a.varied = a.periods = true; a.clime = clime; a.dry = world == 1; const auto one = BuildTown(a).still; all.insert(all.end(), one.begin(), one.end()); }
		GreenArt g; g.radius = 12; g.seed = seed; g.clime = clime; g.dry = world == 1; for (const Placement &p : BuildGreen(g)) all.push_back(p);
		YardArt y; y.use = seed % 2 ? YardUse::Court : YardUse::Garden; y.x0 = -14; y.x1 = 0; y.y0 = -7; y.y1 = 7; y.seed = seed; y.clime = clime; y.dry = world == 1; for (const Placement &p : BuildYard(y)) all.push_back(p);
		for (const Placement &p : all) { CHECK(p.piece != piece::BEECH && (world == 0 || (p.piece != piece::OAK && p.piece != piece::WILLOW && p.piece != piece::BIRCH)), "%s in world %d", PieceAt(p.piece).name.c_str(), world); CHECK(world != 1 || (p.piece != piece::HEDGE && p.piece != piece::BUSH && p.piece != piece::FERN), "%s in the desert", PieceAt(p.piece).name.c_str()); }
	}
	/* What stands on chimneys follows the year, and a house keeps its choice. */
	const auto roofs = [](int now, Clime clime, int wanted) {
		int many = 0;
		for (int i = 0; i < 400; i++) { TownArt a; a.kind = Town::Cottage; a.seed = i; a.year = 1900; a.now = now; a.clime = clime; for (const Placement &p : BuildTown(a).still) many += p.piece == wanted; }
		return many;
	};
	CHECK(roofs(0, Clime::Mild, piece::ROOF_AERIAL) == 0 && roofs(1930, Clime::Mild, piece::ROOF_AERIAL) == 0 && roofs(2020, Clime::Toy, piece::ROOF_AERIAL) == 0, "aerials too early or in the toy world");
	const int few = roofs(1960, Clime::Mild, piece::ROOF_AERIAL), peak = roofs(1985, Clime::Mild, piece::ROOF_AERIAL), later = roofs(2020, Clime::Mild, piece::ROOF_AERIAL);
	CHECK(few > 0 && peak > few && later > 0 && later < peak, "aerials: %d, %d, %d", few, peak, later);
	CHECK(roofs(1980, Clime::Mild, piece::ROOF_DISH) == 0 && roofs(2010, Clime::Mild, piece::ROOF_DISH) > 0, "dishes in the wrong years");
	/* Shops, flats and offices show when they were built. What was built until 1920 stays as it was. */
	/* All designs of towers stay on their plot, with a door in the front, at every height. */
	for (int i = 0; i < 80; i++) {
		TownArt a; a.kind = Town::GlassTower; a.seed = i; a.width = a.depth = 22; a.floors = 10 + i % 11; a.year = i % 2 ? 1975 : 2005; a.periods = true;
		int doors = 0;
		for (const Placement &p : BuildTown(a).still) {
			doors += IsFrontDoor(p.piece) && p.frame.x.x > .9;
			CHECK(std::abs(p.frame.o.y) < 11.6 && std::abs(p.frame.o.x) < 11.6 && p.stretch.y > .3 && p.stretch.y < 3, "%s of tower %d stands at %.1f, %.1f, stretched %.2f", PieceAt(p.piece).name.c_str(), i, p.frame.o.x, p.frame.o.y, p.stretch.y);
		}
		CHECK(doors == 1, "tower %d has %d doors in the front", i, doors);
	}
	/* Large pieces show the same bays in the same places. */
	const auto panels = PanelKinds();
	const auto large = [&](int i) { return std::find_if(panels.begin(), panels.end(), [i](const PanelKind &k) { return k.piece == i; }); };
	size_t loose = 0, joined = 0;
	for (int kind = 0; kind < static_cast<int>(Town::Square); kind++) for (int i = 0; i < 24; i++) {
		const bool tower = kind == static_cast<int>(Town::GlassTower);
		TownArt a; a.kind = static_cast<Town>(kind); a.seed = i; a.width = a.depth = tower ? 22 : 11 + i % 7; a.floors = tower ? 10 + i % 11 : 1 + i % 6; a.year = 2005; a.periods = a.tones = a.dressed = a.varied = true; a.left = i % 3 == 0; a.frame = Frame{{40, -70, 3}}.Turned(i);
		std::map<int, std::vector<Placement>> small;
		size_t before = 0, after = 0;
		for (const Placement &p : BuildTown(a).still) { small[p.piece].push_back(p); before++; }
		a.panels = true;
		int wrong = 0;
		for (const Placement &p : BuildTown(a).still) {
			after++;
			const auto k = large(p.piece);
			if (k == panels.end()) continue;
			for (int n = 0; n < k->na * k->nb; n++) {
				const V3 to = k->a * (n / k->nb) + k->b * (n % k->nb), at = p.frame.At({to.x * p.stretch.x, to.y * p.stretch.y, to.z * p.stretch.z});
				auto &all = small[k->one];
				const auto it = std::find_if(all.begin(), all.end(), [&](const Placement &q) { return Len(q.frame.o - at) < .01 && Len(q.frame.x - p.frame.x) < .01 && Len(q.tint - p.tint) < .01; });
				if (it != all.end()) all.erase(it); else if (k->one != piece::FLAT_ROOF || !tower) wrong++; // Roofs of towers lie in larger slabs.
			}
		}
		CHECK(wrong == 0 && after <= before && (!tower || after < before * .7), "kind %d number %d in large pieces: %d bays differ, %zu pieces instead of %zu", kind, i, wrong, after, before);
		loose += before; joined += after;
	}
	CHECK(joined < loose * .8, "only %zu of %zu pieces are left out", loose - joined, loose);
	std::printf("buildings of 2005 in large pieces: %zu instead of %zu\n", joined, loose);
	for (const PanelKind &k : panels) CHECK(MakePiece(k.piece).triangles.size() == k.na * k.nb * MakePiece(k.one).triangles.size(), "%s is not whole", PieceAt(k.piece).name.c_str());
	/* Homes since 1960 stand on the plot of the old ones, with a front door for each family, and nothing but the house itself stands on their drive. */
	int flat = 0, drives = 0;
	for (Town kind : {Town::GableHouse, Town::Cottage, Town::WingHouse, Town::WorkersRow, Town::Villa, Town::GardenHouse}) for (int i = 0; i < 60; i++) {
		TownArt a; a.kind = kind; a.seed = i; a.width = kind == Town::WorkersRow ? 16 : kind == Town::GableHouse ? 9 : 13.5; a.depth = 12; a.front = 3; a.year = 1990; a.varied = a.periods = true;
		const Lot lot = LotOf(a);
		const auto all = BuildTown(a).still;
		int doors = 0;
		bool modern = false;
		for (const Placement &p : all) { doors += IsFrontDoor(p.piece) && p.frame.x.x > .9; modern = modern || (p.piece >= piece::MODERN_BASE && p.piece <= piece::MODERN_EDGE_CORNER); }
		CHECK(doors == (kind == Town::WorkersRow ? 3 : kind == Town::GardenHouse ? 2 : 1), "home %d of kind %d has %d doors in the front", i, static_cast<int>(kind), doors);
		CHECK(kind != Town::Villa || modern, "villa %d of 1990 has a tower", i);
		flat += modern;
		for (const Placement &p : all) {
			if (p.piece >= piece::MODERN_BASE && p.piece <= piece::MODERN_EDGE_CORNER) {
				const V3 d = p.frame.o - lot.frame.o;
				CHECK(std::abs(d.x) < lot.depth / 2 + .1 && std::abs(d.y) < lot.width / 2 + .1 && p.stretch.y > .3 && p.stretch.y < 3, "%s of home %d stands at %.1f, %.1f, stretched %.2f", PieceAt(p.piece).name.c_str(), i, d.x, d.y, p.stretch.y);
			}
			if (p.piece != piece::MODERN_BASE + 4) continue;
			drives++;
			for (const Placement &q : all) if (q.frame.o.x > p.frame.o.x + .3 && std::abs(q.frame.o.y - p.frame.o.y) < 1.2) CHECK(q.piece == piece::PATIO, "%s stands on a drive", PieceAt(q.piece).name.c_str());
		}
	}
	CHECK(flat > 120 && flat < 210 && drives > 40, "%d of 360 homes have a flat roof, %d a garage", flat, drives);
	/* Homes of the other worlds since 1950: one door, on their plot, under TopOf, and nothing but a wall at a neighbour. */
	int fresh = 0, asked = 0;
	for (int world = 0; world < 3; world++) for (Town kind : {Town::GableHouse, Town::Cottage, Town::WingHouse, Town::Villa, Town::GardenHouse}) for (int i = 0; i < 80; i++) {
		TownArt a; a.kind = kind; a.seed = i * 7919; a.clime = world ? Clime::Hot : Clime::Cold; a.dry = world == 1; a.varied = a.periods = a.panels = true; a.year = i % 2 ? 1965 : 2010; a.floors = kind == Town::Cottage ? 1 : 2; a.front = i % 5;
		a.width = kind == Town::GableHouse ? 6.2 : kind == Town::WingHouse ? 9 : kind == Town::Cottage ? 10 : 13; a.depth = kind == Town::Cottage ? 7 : 9 + i % 3; a.left = i % 3 == 0; a.right = i % 4 == 0;
		const auto all = BuildTown(a).still;
		a.year = 1940;
		const bool own = BuildTown(a).still.size() != all.size();
		a.year = i % 2 ? 1965 : 2010;
		asked++; fresh += own;
		if (!own) continue;
		const Lot lot = LotOf(a);
		int doors = 0;
		for (const Placement &p : all) {
			doors += IsFrontDoor(p.piece) && p.frame.x.x > .9;
			const V3 d = p.frame.o - lot.frame.o;
			if (p.piece != piece::HUT_POST && p.piece >= piece::MODERN_BASE && p.piece <= piece::MODERN_EDGE_CORNER) CHECK(std::abs(d.x) < lot.depth / 2 + .1 && std::abs(d.y) < lot.width / 2 + .1 && p.stretch.y > .3 && p.stretch.y < 3, "%s of home %d in world %d leaves its plot: %.1f, %.1f, stretched %.2f", PieceAt(p.piece).name.c_str(), i, world, d.x, d.y, p.stretch.y);
			if (p.piece == piece::MODERN_EDGE || p.piece == piece::WORKS_ROOF || p.piece == piece::HUT_TIN) CHECK(p.frame.o.z < TopOf(a) + .6, "the roof of home %d in world %d is at %.1f, not below %.1f", i, world, p.frame.o.z, TopOf(a));
			const bool glass = p.piece == piece::MODERN_BASE + 1 || p.piece == piece::MODERN_WALL + 1 || p.piece == piece::MODERN_WALL + 2 || p.piece == piece::WOOD_WINDOW;
			CHECK(!glass || !((a.right && p.frame.x.y > .9 && d.y > lot.width / 2 - .5) || (a.left && p.frame.x.y < -.9 && d.y < .5 - lot.width / 2)), "home %d in world %d has a window behind its neighbour", i, world);
		}
		CHECK(doors == 1, "home %d of kind %d in world %d has %d doors in the front", i, static_cast<int>(kind), world, doors);
	}
	CHECK(fresh > asked * .6 && fresh < asked * .8, "%d of %d homes of the other worlds look like their time", fresh, asked);
	/* Shops of villages: one door in the front, everything on the plot and the pavement, blank walls to a neighbour, pumps only since 1925. */
	int rural = 0, pumps = 0, big_shops = 0;
	for (int i = 0; i < 240; i++) {
		TownArt a; a.kind = Town::Shop; a.seed = i; a.width = 9; a.depth = 8; a.floors = 2; a.year = 1880 + i % 6 * 24; a.varied = a.periods = a.village = true; a.clime = static_cast<Clime>(i / 6 % 4); a.left = i % 3 == 0; a.right = i % 5 == 0;
		const auto all = BuildTown(a).still;
		a.village = false;
		const bool own = BuildTown(a).still.size() != all.size() || TopOf(a) > 7.4;
		a.village = true;
		const bool kit = TopOf(a) < 6.5;
		big_shops += !kit; rural += kit;
		CHECK(!kit || (own && a.clime != Clime::Hot && a.clime != Clime::Toy), "shop %d of a village", i);
		if (!kit) continue;
		int doors = 0;
		for (const Placement &p : all) {
			doors += IsFrontDoor(p.piece) && p.frame.x.x > .9;
			pumps += p.piece == piece::FUEL_PUMP;
			CHECK(p.piece != piece::FUEL_PUMP || a.year >= 1925, "a pump in %d", a.year);
			CHECK(p.frame.o.x < 6 && p.frame.o.x > -4.6 && std::abs(p.frame.o.y) < 4.6, "%s of shop %d stands at %.1f, %.1f", PieceAt(p.piece).name.c_str(), i, p.frame.o.x, p.frame.o.y);
			CHECK(!a.right || p.frame.x.y < .9 || (p.piece != piece::WOOD_WINDOW && p.piece != piece::BRICK_WINDOW && p.piece != piece::LOG_WINDOW), "shop %d has a window behind its neighbour", i);
		}
		CHECK(doors == 1, "shop %d of a village has %d doors in the front", i, doors);
	}
	CHECK(rural > 60 && rural < 110 && pumps > 5 && big_shops > 120, "%d shops of villages, %d pumps", rural, pumps);
	for (Town kind : {Town::Shop, Town::TownFlats, Town::Offices, Town::Villa}) for (Clime clime : {Clime::Mild, Clime::Toy}) {
		int changed[3] = {};
		for (int i = 0; i < 60; i++) for (int k = 0; k < 3; k++) {
			TownArt a; a.kind = kind; a.seed = i; a.clime = clime; a.width = kind == Town::Shop ? 9 : 16; a.depth = kind == Town::Shop ? 8 : 12; a.floors = kind == Town::Shop ? 2 : 5; a.year = 1900 + k * 45;
			const auto sum = [&] { double all = 0; for (const Placement &p : BuildTown(a).still) all += p.piece * (p.frame.o.z + 1.7); return all; };
			const double before = sum();
			a.periods = true;
			changed[k] += sum() != before;
		}
		const bool shows = clime == Clime::Mild || kind == Town::TownFlats || kind == Town::Offices; // Homes and shops of the toy world keep their sweets.
		CHECK(changed[0] == 0 && (shows ? changed[1] > 25 && changed[2] > 30 : changed[1] + changed[2] == 0), "kind %d built in 1900, 1945 and 1990: %d, %d and %d of 60 differ", static_cast<int>(kind), changed[0], changed[1], changed[2]);
	}
	int kinds[static_cast<int>(Green::End)] = {};
	size_t most = 0, stock = 0;
	for (int i = 0; i < 6000; i++) {
		GreenArt a; a.seed = i; a.radius = 2 + i % 131 * .1; a.clime = static_cast<Clime>(i % 4); a.year = 1880 + i % 7 * 20; a.city = i % 3 == 0; a.folk = static_cast<Folk>(i / 7 % 3); a.edge = i % 5 == 4; a.street = i % 11 * .5;
		if (i % 5 == 0) a.ground = [](double x, double) { return x * .06; };
		if (i % 4 == 0) a.taken = [](double x, double y) { return std::hypot(x - 3, y - 2) < 1; };
		const auto out = BuildGreen(a);
		CHECK((a.radius < GREEN_LEAST) == out.empty(), "a lawn of %.1f m has %zu pieces", a.radius, out.size());
		if (out.empty()) continue;
		const Green kind = GreenOf(a);
		kinds[static_cast<int>(kind)]++;
		for (const Placement &q : out) if (IsStock(q.piece)) { stock++; Whole(StockOf(q)); }
		CHECK(kind != Green::Plaza || (a.folk == Folk::Office && a.street < PLAZA_NEAR), "a paved square away from the offices or the street");
		CHECK(kind != Green::Pump || a.folk == Folk::Country, "a village pump in a city");
		most = std::max(most, out.size());
		for (const Placement &q : out) CHECK((std::hypot(q.frame.o.x, q.frame.o.y) < a.radius || (kind == Green::Plaza && std::abs(q.frame.o.y) < .01 && q.frame.o.x < a.radius + a.street)) && q.scale > 0 && (!a.taken || !a.taken(q.frame.o.x, q.frame.o.y)), "%s stands wrong on a lawn of %.1f m", PieceAt(q.piece).name.c_str(), a.radius);
		CHECK(BuildGreen(a).size() == out.size(), "a lawn differs the second time");
	}
	for (int k = 0; k < static_cast<int>(Green::End); k++) CHECK(kinds[k] > 20, "lawns of kind %d came %d times", k, kinds[k]);
	CHECK(most < 110, "a lawn has %zu pieces", most);
	CHECK(stock > 1000, "only %zu animals on lawns", stock);
	std::printf("Lawns: at most %zu pieces\n", most);
}

/** Narrow lanes: buses and trucks fit below everything, and no pole stands before a door. */
static void Lanes()
{
	/* Footbridges and statues of the other worlds fit where those of the mild world stand, and take about as many triangles. */
	for (const auto &[clime, dry] : {std::pair{Clime::Cold, true}, {Clime::Hot, true}, {Clime::Hot, false}, {Clime::Toy, true}}) for (int was : {piece::STAIRS, piece::FOOTBRIDGE, piece::STATUE, piece::OWNER_STATUE}) {
		const int i = OfWorld(was, clime, dry);
		const Shape s = MakePiece(i), plain = MakePiece(was);
		CHECK(i != was && OfWorld(was, Clime::Mild, true) == was, "%s has no form of its own", PieceAt(was).name.c_str());
		CHECK(s.triangles.size() < plain.triangles.size() * 2, "%s has %zu triangles", PieceAt(i).name.c_str(), s.triangles.size());
		for (const Triangle &t : s.triangles) for (const V3 &v : t.p) {
			if (was == piece::FOOTBRIDGE) CHECK(v.z > -.225 && std::abs(v.y) < 1.1 && std::abs(v.x) < 1.5 && (v.z < .02 || v.z > 1.9 || std::abs(v.x) > .5), "%s at %.2f %.2f %.2f", PieceAt(i).name.c_str(), v.x, v.y, v.z);
			if (was == piece::STAIRS) CHECK(v.z > -.5 && v.y > -.5 && v.y < STAIRS_LENGTH + .5 && std::abs(v.x) < 1.4 && !(std::abs(v.x) < .5 && v.y > STAIRS_LENGTH - 2.2 && v.y < STAIRS_LENGTH - .3 && v.z > BRIDGE_HEIGHT + .01 && v.z < BRIDGE_HEIGHT + 1.7), "%s at %.2f %.2f %.2f", PieceAt(i).name.c_str(), v.x, v.y, v.z);
			if (was == piece::STATUE || was == piece::OWNER_STATUE) CHECK(std::hypot(v.x, v.y) < 2.05 && v.z < 5.3, "%s at %.2f %.2f %.2f", PieceAt(i).name.c_str(), v.x, v.y, v.z);
		}
	}
	for (int piece : {piece::LANE_CLOTH, piece::LANE_ARCH}) for (const Triangle &t : MakePiece(piece).triangles) for (const V3 &v : t.p) {
		CHECK(std::abs(v.y) > 3.01 || v.z >= LANE_FREE, "%s hangs at %.2f, %.2f m", PieceAt(piece).name.c_str(), v.y, v.z);
		CHECK(std::abs(v.y) < 4.31, "%s reaches %.2f m to the side", PieceAt(piece).name.c_str(), v.y);
	}
	int cloths = 0, arches = 0, lamps = 0;
	for (int i = 0; i < 300; i++) {
		LaneArt a; a.seed = i; a.length = 10 + i % 90;
		a.along = [](double s) { Frame f; f.o = {s, 0, 0}; return f; };
		const auto door = [i](double s, int side) { return std::abs(std::fmod(s + i % 5 + (side > 0 ? 3 : 0), 9) - 4.5); };
		a.wall = [&](double s, int side) { LaneWall w; if (side > 0 && i % 4 == 0 && s > 20) return w; w.away = 4.3; w.edge = std::fmod(s, 9); w.door = door(s, side); return w; };
		for (const Placement &p : BuildLane(a)) {
			CHECK(p.frame.o.x > 0 && p.frame.o.x < a.length, "%s stands beyond the lane", PieceAt(p.piece).name.c_str());
			lamps += p.piece == piece::WALL_LAMP; cloths += p.piece == piece::LANE_CLOTH; arches += p.piece == piece::LANE_ARCH;
			if (p.piece == piece::LANE_CLOTH) for (double e : {-1.65, 1.65}) for (int side : {-1, 1}) CHECK(door(p.frame.o.x + e, side) >= .55, "a pole before a door");
			if (p.piece == piece::LANE_CLOTH || p.piece == piece::LANE_ARCH) CHECK(i % 4 || p.frame.o.x < 20, "nothing to hang it on");
		}
	}
	CHECK(cloths > 300 && arches > 50 && lamps > 800, "%d cloths, %d arches and %d lamps", cloths, arches, lamps);
}

/** Towns from far away: one shape in place of many pieces, about as large, and never much lost. */
static void Shores()
{
	auto river = [](double x, double y) { return std::abs(y) < 14 && std::abs(x) < 400; };
	auto lake = [](double x, double y) { return x * x + y * y < 90 * 90; };
	int boats = 0;
	for (uint64_t seed = 1; seed <= 30; seed++) {
		const bool stream = seed % 3 == 0;
		Pond p; p.seed = seed; p.radius = 100; p.most = 4; p.water = stream ? Water::River : seed % 3 == 1 ? Water::Lake : Water::Sea; p.land = seed % 5 == 0 ? LifeLand::Toy : LifeLand::Mild;
		p.free = [&](double x, double y) { return stream ? river(x, y) : lake(x, y); };
		const std::vector<Course> all = PlanBoats(p);
		boats += static_cast<int>(all.size());
		CHECK(all.size() <= 4, "Too many boats");
		std::vector<Placement> before;
		for (int i = 0; i < 400; i++) {
			LifeView v; v.seconds = 5000 + i * .05; v.far = 1000;
			std::vector<Placement> now, again;
			PoseBoats(all, v, 1, now); PoseBoats(all, v, 1, again);
			CHECK(now.size() == again.size(), "Boats must follow from the time");
			for (size_t j = 0; j < now.size(); j++) {
				const Placement &a = now[j];
				const bool hull = a.piece == piece::ROW_BOAT || a.piece == piece::DINGHY || a.piece == piece::FISHING_BOAT || a.piece == piece::CANOE || a.piece == piece::SWAN_BOAT;
				CHECK(std::isfinite(a.frame.o.x + a.frame.x.x + a.frame.z.z), "A strange place");
				if (hull) CHECK(p.free(a.frame.o.x, a.frame.o.y) && std::abs(a.frame.o.z) < .1, "A boat on land at %.1f %.1f", a.frame.o.x, a.frame.o.y);
				if (hull && before.size() == now.size()) CHECK(Len(a.frame.o - before[j].frame.o) < .2 && Dot(a.frame.x, before[j].frame.x) > .99 && Dot(a.frame.o - before[j].frame.o, a.frame.x) > -.01, "A boat jumps or goes backwards");
			}
			before = now;
		}
		LifeView far; far.eye = {5000, 0, 0}; far.far = 300;
		std::vector<Placement> none; PoseBoats(all, far, 1, none); CHECK(none.empty(), "Boats far away");
	}
	CHECK(boats > 40, "Only %d boats", boats);
	/* Bushes and tall grass stand on the land behind the line, and change nothing else. */
	for (uint64_t seed = 1; seed <= 20; seed++) {
		BankArt b; b.length = 90; b.water = seed % 2 ? Water::River : Water::Lake; b.land = static_cast<LifeLand>(seed % 4); b.seed = seed; b.along = [](double s) { Frame f; f.o = {0, s, 0}; return f; }; b.taken = [](double x, double) { return x < -11; };
		const std::vector<Placement> bare = BuildBank(b); b.lush = 1; const std::vector<Placement> lush = BuildBank(b);
		CHECK(lush.size() > bare.size() + 15 && lush.size() < bare.size() + 400, "bank %d: %zu things instead of %zu", static_cast<int>(seed), lush.size(), bare.size());
		for (size_t i = 0; i < lush.size(); i++) if (i < bare.size()) CHECK(lush[i].piece == bare[i].piece && Len(lush[i].frame.o - bare[i].frame.o) < 1e-9, "the reeds moved"); else CHECK(lush[i].frame.o.x < -.7 && lush[i].frame.o.x > -11.01 && lush[i].frame.o.z > .05, "a bush at %.1f, %.1f high", lush[i].frame.o.x, lush[i].frame.o.z);
	}
	/* No boat where there is no room. */
	Pond dry; dry.free = [](double, double) { return false; }; CHECK(PlanBoats(dry).empty(), "A boat on land");
	for (uint64_t seed = 1; seed <= 40; seed++) {
		BankArt b; b.length = 100; b.seed = seed; b.houses = seed % 5 / 4.0; b.water = static_cast<Water>(seed % 3);
		b.along = [](double s) { Frame f; f.o = {0, s, 0}; return f; };
		const std::vector<Placement> all = BuildBank(b), same = BuildBank(b);
		CHECK(!all.empty() && all.size() < 260 && all.size() == same.size(), "%zu things on a bank of 100 m", all.size());
		for (const Placement &p : all) {
			const double x = p.frame.o.x;
			CHECK(p.frame.o.y > -5 && p.frame.o.y < 105, "Beyond the bank");
			if (p.piece == piece::JETTY_HEAD) CHECK(x > 0, "A jetty on land");
			if (p.piece == piece::DINGHY) CHECK(x > 1, "A boat on land");
			if (p.piece == piece::BEACH_HUT) CHECK(x < -5 && b.water == Water::Sea, "A hut in the water");
		}
		/* The strip with wet ground and waves: in order, near the line, seen from above, and only where it may be. */
		b.along = [seed](double s) { const double a = s / 60 * (seed % 2 ? 1 : -1), k = seed % 2 ? 1 : -1; Frame f; f.o = {k * 60 * (1 - std::cos(a)), k * 60 * std::sin(a), 3 - s * .01}; f.x = {std::cos(a), -std::sin(a), 0}; f.y = {std::sin(a), std::cos(a), 0}; return f; };
		const ShoreStrip strip = BuildShoreStrip(b, [](double x, double) { return x < 40; });
		CHECK(!strip.points.empty() && !strip.triangles.empty() && strip.triangles.size() % 3 == 0 && strip.triangles.size() / 3 < 3000, "A strip of %zu triangles", strip.triangles.size() / 3);
		for (size_t i = 0; i + 2 < strip.triangles.size(); i += 3) {
			const ShorePoint &p = strip.points[strip.triangles[i]], &q = strip.points[strip.triangles[i + 1]], &w = strip.points[strip.triangles[i + 2]];
			const V3 u = q.at - p.at, v = w.at - p.at; CHECK(u.x * v.y - u.y * v.x >= 0, "A strip lies upside down");
			for (double t : {0.0, 3.3, 900.0}) for (double white : {0.0, .6, 1.0}) { const ShoreLook l = ShoreAt(p, t, white); CHECK(l.opacity >= 0 && l.opacity <= 1 && l.rough >= 0 && l.rough <= 1 && std::isfinite(l.colour.x) && (p.there > 0 || l.opacity == 0), "A strange look of the shore"); }
		}
		b.taken = [](double, double) { return true; };
		CHECK(BuildBank(b).empty(), "Something stands where the game has built");
	}
}

static void LightTrees()
{
	for (int kind = 0; kind < static_cast<int>(Wild::End); kind++) for (int snow = 0; snow < 2; snow++) {
		const int index = TreePiece(static_cast<Wild>(kind), snow != 0, false, 1);
		const Shape full = MakePiece(index), light = LightTree(index);
		double covers[2]{}, high[2]{}, wide[2]{};
		for (int k = 0; k < 2; k++) for (const Triangle &t : (k == 0 ? full : light).triangles) {
			if (t.paint.surface == Surface::Leaf) covers[k] += Len(Cross(t.p[1] - t.p[0], t.p[2] - t.p[0])) / 2;
			for (const V3 &p : t.p) { high[k] = std::max(high[k], p.z); wide[k] = std::max(wide[k], std::hypot(p.x, p.y)); }
		}
		CHECK(std::abs(covers[0] - covers[1]) <= covers[0] * .03, "a light tree has as much green as the full one: %s", PieceAt(index).name.c_str());
		CHECK(std::abs(high[0] - high[1]) < .25 && std::abs(wide[0] - wide[1]) < .25, "a light tree is as large as the full one: %s", PieceAt(index).name.c_str());
		CHECK(kind == static_cast<int>(Wild::Palm) || kind == static_cast<int>(Wild::Pine) || covers[0] < 5 || light.triangles.size() * 2 < full.triangles.size(), "a light tree is lighter: %s", PieceAt(index).name.c_str());
	}
}

/** Trees for slower computers: the same outline with a twelfth of the triangles, and a closed crown. */
static void CalmTrees()
{
	for (int i = 0; i < piece::COUNT; i++) {
		if (!PieceAt(i).leaves) continue;
		const Shape full = MakePiece(i), light = LightTree(i), calm = CalmTree(i);
		const char *name = PieceAt(i).name.c_str();
		CHECK(calm.triangles.size() <= light.triangles.size() && !calm.triangles.empty(), "%s: calm %zu, light %zu", name, calm.triangles.size(), light.triangles.size());
		V3 low[2]{{1e9, 1e9, 1e9}, {1e9, 1e9, 1e9}}, high[2]{{-1e9, -1e9, -1e9}, {-1e9, -1e9, -1e9}};
		for (int k = 0; k < 2; k++) for (const Triangle &t : (k == 0 ? full : calm).triangles) for (int j = 0; j < 3; j++) {
			const V3 p = t.p[j];
			CHECK(Finite(p) && std::abs(Len(t.n[j]) - 1) < .01, "%s has a wrong point or direction", name);
			low[k] = {std::min(low[k].x, p.x), std::min(low[k].y, p.y), std::min(low[k].z, p.z)}; high[k] = {std::max(high[k].x, p.x), std::max(high[k].y, p.y), std::max(high[k].z, p.z)};
		}
		CHECK(Len(low[0] - low[1]) < 1.2 && Len(high[0] - high[1]) < 1.2, "%s has another size: %.2f and %.2f", name, Len(low[0] - low[1]), Len(high[0] - high[1]));
		if (SeasonalOf(i) > 0) CHECK(LightWinterTree(i).triangles.size() * 2 < WinterTree(i).triangles.size(), "%s in winter is not lighter: %zu of %zu", name, LightWinterTree(i).triangles.size(), WinterTree(i).triangles.size());
	}
	/* Each side of the body of a crown has a neighbour, or one would look into it. */
	std::map<std::array<long, 6>, int> sides;
	for (const Triangle &t : CalmTree(piece::OAK).triangles) {
		if (t.paint.surface != Surface::Leaf || Len(t.n[0] - t.n[1]) < 1e-6) continue;
		for (int k = 0; k < 3; k++) { const V3 a = t.p[k], b = t.p[(k + 1) % 3]; auto w = [](double v) { return std::lround(v * 1e5); }; sides[{w(a.x), w(a.y), w(a.z), w(b.x), w(b.y), w(b.z)}]++; sides[{w(b.x), w(b.y), w(b.z), w(a.x), w(a.y), w(a.z)}]--; }
	}
	int open = 0; for (const auto &[at, n] : sides) open += n != 0;
	CHECK(open == 0 && sides.size() > 1000, "the crown of the calm oak has %d open sides of %zu", open, sides.size());
}

static void Seasons()
{
	int changing = 0;
	for (int i = 0; i < piece::COUNT; i++) {
		const int kind = SeasonalOf(i);
		if (kind == 0) continue;
		changing++;
		const Shape full = MakePiece(i), bare = WinterTree(i);
		double covers[2]{}, high[2]{};
		for (int k = 0; k < 2; k++) for (const Triangle &t : (k == 0 ? full : bare).triangles) {
			if (t.paint.surface == Surface::Leaf) covers[k] += Len(Cross(t.p[1] - t.p[0], t.p[2] - t.p[0])) / 2;
			for (const V3 &p : t.p) { high[k] = std::max(high[k], p.z); CHECK(Finite(p), "%s in winter", PieceAt(i).name.c_str()); }
		}
		CHECK(PieceAt(i).leaves && covers[1] > 0 && covers[1] < covers[0] * .45, "%s has %.0f of %.0f in winter", PieceAt(i).name.c_str(), covers[1], covers[0]);
		CHECK(std::abs(high[0] - high[1]) < .8, "%s is %.1f high in winter and %.1f in summer", PieceAt(i).name.c_str(), high[1], high[0]);
		CHECK(bare.triangles.size() < full.triangles.size() * .7, "%s is heavy in winter", PieceAt(i).name.c_str());
		const V3 green{.11, .29, .035}, red = SeasonLeaf(kind, green, 1, 0), same = SeasonLeaf(kind, green, 0, 0);
		CHECK(red.x > red.y && Len(same - green) < 1e-9, "%s in autumn", PieceAt(i).name.c_str());
	}
	CHECK(changing == 11, "%d pieces change with the year", changing);
}

/** What grows against walls: not before doors and windows, not on new houses, and what is there stays when it gets more. */
static void AgainstWalls()
{
	const auto plant = [](const Placement &q) { return q.piece >= piece::WALL_GRASS && q.piece <= piece::VINE; };
	int grass = 0, vines = 0, houses = 0;
	for (int hot = 0; hot < 2; hot++) for (int kind = 0; kind < static_cast<int>(Town::Square); kind++) for (int seed = 0; seed < 12; seed++) {
		TownArt a;
		if (hot == 1) a.clime = Clime::Hot; // Houses on posts.
		a.kind = static_cast<Town>(kind); a.seed = 77 + seed * 131; a.width = 16; a.depth = 13; a.floors = 3; a.year = 1900; a.varied = true; a.left = seed % 3 == 0;
		a.ground = [](double x, double y) { return .03 * y - .02 * x - .2; };
		const std::vector<Placement> none = BuildTown(a).still;
		a.grass = a.vines = .5;
		const std::vector<Placement> some = BuildTown(a).still;
		a.grass = 1;
		const std::vector<Placement> more = BuildTown(a).still;
		const auto same = [](const Placement &p, const Placement &q) { return p.piece == q.piece && Len(p.frame.o - q.frame.o) < 1e-9; };
		const auto within = [&](const std::vector<Placement> &small, const std::vector<Placement> &large) { return std::all_of(small.begin(), small.end(), [&](const Placement &p) { return std::any_of(large.begin(), large.end(), [&](const Placement &q) { return same(p, q); }); }); };
		CHECK(std::none_of(none.begin(), none.end(), plant), "a new house of kind %d is overgrown", kind);
		CHECK(within(none, some) && within(some, more), "kind %d looks different when more grows on it", kind);
		houses++;
		for (const Placement &q : more) {
			if (!plant(q)) continue;
			(q.piece == piece::VINE ? vines : grass)++;
			CHECK(Finite(q.frame.o) && std::abs(q.frame.o.z) < 2 && q.scale > .4 && q.scale < 1.5, "a plant at kind %d stands %.1f high, size %.2f", kind, q.frame.o.z, q.scale);
			for (const Placement &d : more) if (IsFrontDoor(d.piece)) {
				const V3 to = q.frame.o - d.frame.o;
				CHECK(std::abs(Dot(to, d.frame.x)) > .5 || std::abs(Dot(to, d.frame.y)) > .5 || std::abs(to.z) > 3, "%s before the door of kind %d", PieceAt(q.piece).name.c_str(), kind);
			}
		}
	}
	CHECK(grass > houses * 3 && vines > houses / 12, "%d tufts and %d vines at %d houses", grass, vines, houses);
	std::printf("against walls: %d tufts and %d vines at %d old buildings\n", grass, vines, houses);
}

static void Nooks()
{
	const auto ground = [](double x, double y) { return .02 * x + .4 * std::sin(y * .1); };
	/* Two streets, 60 m apart, that only meet far away. A stop at one, houses at the other, and between them a long building with one gap. */
	TrailAsk ask;
	ask.from = {5, 0, 0}; ask.ground = ground;
	for (double x : {0.0, 60.0}) { TrailAsk::Street street{{}, 6.8, true}; for (double y = -130; y <= 130; y += 1.5) street.line.push_back({x, y, 0}); ask.streets.push_back(street); }
	ask.goals = {{56, 10, 0}, {56, 40, 0}, {4, 60, 0}};
	ask.plots = {{{30, -60, 0}, {1, 0, 0}, 8, 8, 55}, {{30, 70, 0}, {1, 0, 0}, 8, 8, 55}};
	ask.spots = {{{30, 6, 0}, 1}};
	const std::vector<std::vector<V3>> found = FindTrails(ask), same = FindTrails(ask);
	CHECK(!found.empty() && found.size() <= 2, "%zu paths through the gap", found.size());
	CHECK(same.size() == found.size(), "Another number of paths the second time: %zu and %zu", same.size(), found.size());
	for (size_t i = 0; i < std::min(found.size(), same.size()); i++) {
		CHECK(found[i].size() == same[i].size() && Len(found[i].back() - same[i].back()) < 1e-9, "Path %zu is another one the second time", i);
		for (size_t k = 0; k < found[i].size(); k++) {
			const V3 q = found[i][k];
			CHECK(q.x > 6.6 && q.x < 53.4 && std::abs(q.z - ground(q.x, q.y)) < 1e-6, "A path on a street or off the ground at %.1f %.1f", q.x, q.y);
			CHECK(std::abs(q.x - 30) > 8 || (q.y > -5 && q.y < 15), "A path through a building at %.1f %.1f", q.x, q.y);
			CHECK(std::hypot(q.x - 30, q.y - 6) > 1, "A path through a tree at %.1f %.1f", q.x, q.y);
			if (k > 0) CHECK(Len(q - found[i][k - 1]) < 1.5, "A gap of %.1f m in a path", Len(q - found[i][k - 1]));
		}
	}
	if (!found.empty()) CHECK(std::max(found[0].front().x, found[0].back().x) > 52 && std::min(found[0].front().x, found[0].back().x) < 8, "The path goes from %.1f to %.1f", found[0].front().x, found[0].back().x);
	/* No path where the street is as short, over water, or from a place that is no street. */
	TrailAsk none = ask; none.goals = {{4, 60, 0}};
	CHECK(FindTrails(none).empty(), "A path along a street");
	none = ask; none.wet = [](double x, double) { return std::abs(x - 30) < 5; };
	CHECK(FindTrails(none).empty(), "A path through water");
	none = ask; none.from = {30, 6, 0};
	CHECK(FindTrails(none).empty(), "A path from nowhere");
	CHECK(FindTrails({}).empty(), "A path of nothing");

	const auto sane = [](const std::vector<Placement> &all, const char *what) { for (const Placement &p : all) CHECK(p.piece >= 0 && p.piece < piece::COUNT && std::isfinite(p.frame.o.x + p.frame.o.z + p.frame.x.x + p.frame.y.y + p.scale) && p.scale > 0 && p.stretch.y > 0 && p.stretch.y < 3, "%s: piece %d at %.1f %.1f", what, p.piece, p.frame.o.x, p.frame.o.y); };
	for (int c = 0; c < 4; c++) for (int seed = 0; seed < 25; seed++) {
		TrailArt t; t.line = found.empty() ? std::vector<V3>{} : found[0]; t.seed = seed; t.clime = static_cast<Clime>(c); t.dry = seed % 2; t.ground = ground;
		Shape body;
		sane(BuildTrail(t, body), "A path");
		for (const Triangle &q : body.triangles) { const V3 m = (q.p[0] + q.p[1] + q.p[2]) * (1. / 3); CHECK(q.n[0].z > .5 && std::abs(m.z - ground(m.x, m.y)) < .15 && Cross(q.p[1] - q.p[0], q.p[2] - q.p[0]).z > 0, "The ground of a path looks down or floats at %.1f %.1f", m.x, m.y); }

		/* A bank 2.6 m high beside a street, with a house below from 40 to 50 m. */
		const auto bank = [](double x, double) { return x < 3 ? -.44 : -.44 - 2.6 * std::clamp((x - 3) / 5, 0., 1.); };
		LedgeArt l; l.length = 80; l.seed = seed; l.clime = t.clime; l.dry = t.dry; l.city = seed % 3 == 0; l.ground = bank;
		l.along = [](double s) { Frame f; f.o = {0, s, 0}; return f; };
		l.taken = [](double, double y, double room) { return y > 40 - room && y < 50 + room; };
		const std::vector<Placement> ledge = BuildLedge(l);
		sane(ledge, "A railing");
		int rails = 0, steps = 0;
		double lowest = 0;
		for (const Placement &p : ledge) {
			rails += p.piece == piece::RAILING || p.piece == piece::RAIL_TIMBER;
			if (p.piece == piece::RAILING || p.piece == piece::RAIL_TIMBER || p.piece == piece::BANK_STEP) CHECK(p.frame.o.y < 40 || p.frame.o.y > 50, "Before the house at %.1f", p.frame.o.y);
			if (p.piece != piece::BANK_STEP) continue;
			steps++; lowest = std::min(lowest, p.frame.o.z);
			CHECK(p.frame.o.z > bank(p.frame.o.x, 0) - .01 && p.frame.o.z < bank(p.frame.o.x, 0) + .45, "A step %.2f m above the bank", p.frame.o.z - bank(p.frame.o.x, 0));
		}
		CHECK(rails > 28 && rails < 36 && steps > 12 && lowest < -2.6, "%d parts of a railing, %d steps, down to %.1f", rails, steps, lowest);
		l.ground = [](double, double) { return -.3; };
		CHECK(BuildLedge(l).empty(), "A railing on level land");

		NookArt n; n.seed = seed; n.clime = t.clime; n.dry = t.dry; n.year = 1850 + seed * 7; n.lamp = seed % 2; n.ground = ground; n.frame.o = {5, 5, 0};
		const std::vector<Placement> nook = BuildNook(n);
		sane(nook, "A corner");
		CHECK(nook.size() >= 4, "%zu things in a corner", nook.size());
		for (const Placement &p : nook) CHECK(std::hypot(p.frame.o.x - 5, p.frame.o.y - 5) < NOOK + .15, "%d is %.1f m from the middle of its corner", p.piece, std::hypot(p.frame.o.x - 5, p.frame.o.y - 5));
	}
	CHECK(BuildLedge({}).empty() && BuildNook({}).empty(), "Something without ground");
}

static void Fences()
{
	auto ground = [](double x, double y) { return 3 * std::sin(x * .05) + 2 * std::sin(y * .07); };
	for (uint64_t seed = 1; seed <= 40; seed++) {
		std::vector<V3> line;
		for (int i = 0; i <= 20; i++) { const double x = i * 3.9, y = 9 * std::sin(i * .2 + seed); line.push_back({x, y, ground(x, y)}); }
		const std::vector<Placement> all = BuildTrackFence(line, seed, static_cast<Clime>(seed % 4)), same = BuildTrackFence(line, seed, static_cast<Clime>(seed % 4));
		CHECK(all.size() == line.size() * 2 - 1 && same.size() == all.size(), "%zu parts of a fence", all.size());
		for (const Placement &p : all) CHECK(std::abs(p.frame.o.z - ground(p.frame.o.x, p.frame.o.y)) < .3 && p.frame.z.z > .7, "A fence off the ground at %.1f", p.frame.o.x);
		RockArt a; a.kind = static_cast<RockArt::Kind>(seed % 3); a.at = {seed * 7.0, seed * 3.0, 0}; a.size = .6 + seed * .09; a.turn = seed; a.seed = seed; a.clime = static_cast<Clime>(seed / 3 % 4); a.ground = ground;
		std::vector<Placement> rock; PutRock(a, rock);
		CHECK(!rock.empty() && rock.size() < 9, "%zu parts of a rock", rock.size());
		for (const Placement &p : rock) CHECK(std::abs(p.frame.o.z - ground(p.frame.o.x, p.frame.o.y)) < .15 * a.size + .05 && p.scale > .05 && std::isfinite(p.frame.x.x), "A rock in the air");
	}
	CHECK(BuildTrackFence({}, 1, Clime::Mild).empty(), "A fence of nothing");
}

static void Boarding()
{
	int with = 0;
	for (int b = 0; b < static_cast<int>(Boat::End); b++) {
		V3 at;
		if (!BoardAt(static_cast<Boat>(b), at)) continue;
		with++;
		/* Something of the ship is right below the feet. */
		double best = 9;
		BoatArt art; art.boat = static_cast<Boat>(b); std::vector<Placement> all; PoseBoat(art, {}, all);
		for (const Placement &p : all) if (p.piece == BodyPiece(art.boat)) for (const Triangle &t : MakePiece(p.piece).triangles) {
			const V3 q = p.frame.At((t.p[0] + t.p[1] + t.p[2]) * (1.0 / 3)), one = p.frame.At(t.p[0]), two = p.frame.At(t.p[1]), three = p.frame.At(t.p[2]);
			const double low = std::min({one.z, two.z, three.z}), high = std::max({one.z, two.z, three.z});
			if (at.x > std::min({one.x, two.x, three.x}) - .3 && at.x < std::max({one.x, two.x, three.x}) + .3 && at.y > std::min({one.y, two.y, three.y}) - .3 && at.y < std::max({one.y, two.y, three.y}) + .3) best = std::min(best, std::max({0.0, low - at.z, at.z - high}));
			(void)q;
		}
		CHECK(best < .3, "The gangway of %s ends %.2f m from its deck", PieceAt(BodyPiece(art.boat)).name.c_str(), best);
	}
	CHECK(with == 10, "%d ships with a gangway", with);
	/* Cranes stop where they are at rest, without a jump. */
	DockArt d; d.size = 3; d.length = 150;
	std::vector<Placement> rest, end, slow;
	PoseDockCranes(d, {}, 0, rest); PoseDockCranes(d, {}, 77, end, 0); PoseDockCranes(d, {}, 77, slow, .02);
	CHECK(rest.size() == end.size() && rest.size() >= 8, "%zu parts of cranes", rest.size());
	for (size_t i = 0; i < rest.size(); i++) CHECK(Len(rest[i].frame.o - end[i].frame.o) < .01 && Len(slow[i].frame.o - end[i].frame.o) < .2, "A crane jumps");
}

/** What stands along the streets of each world and time. */
static void StreetWorlds()
{
	std::set<int> roofs;
	for (int year = 1850; year < 2060; year += 5) for (Clime clime : {Clime::Mild, Clime::Cold, Clime::Hot, Clime::Toy}) for (bool dry : {true, false}) roofs.insert(ShelterOf(year, clime, dry));
	CHECK(roofs.size() == 7, "%zu shelters", roofs.size());
	/* Nobody may stand in a post: the piece must be as deep and as wide as the old one. */
	for (int i : roofs) for (const Triangle &t : MakePiece(i).triangles) for (const V3 &p : t.p) CHECK(p.z < 1.9 ? std::abs(p.y) < 2.75 && p.x > -.95 && p.x < .85 : std::abs(p.y) < 2.85 && p.x > -1.40 && p.x < 1.22 && p.z < 4.1, "%s is too large at %.2f %.2f %.2f", PieceAt(i).name.c_str(), p.x, p.y, p.z);
	/* Every year has cars, and since 2015 at least four kinds. All are as long as the rules say. */
	std::set<int> cars;
	const std::vector<V3> holds{{0, 0, 0}, {-.85, 0, 0}, {-3.55, 0, 0}};
	for (int year = 1905; year < 2080; year += 5) for (bool toy : {false, true}) {
		std::set<int> now;
		for (int look = 0; look < 256; look++) { std::vector<Placement> out; PoseCar(static_cast<uint8_t>(look), year, holds, 1, out, toy); CHECK(out.size() == 5, "A car has %zu pieces", out.size()); now.insert(out[0].piece); }
		CHECK(now.size() >= (toy ? 3u : year >= 2015 ? 3u : 1u), "%zu kinds of cars in %d", now.size(), year);
		cars.insert(now.begin(), now.end());
	}
	CHECK(cars.size() == 15, "%zu kinds of cars", cars.size());
	for (int i : cars) for (const Triangle &t : MakePiece(i).triangles) for (const V3 &p : t.p) CHECK(p.x < .10 && p.x > -4.62 && std::abs(p.y) < 1.17 && p.z > .10, "%s sticks out at %.2f %.2f %.2f", PieceAt(i).name.c_str(), p.x, p.y, p.z);
	/* Open gates leave the road and the track free. Shut ones close all of the road. */
	for (double angle : {Pi / 2, 1.1, 2.0}) for (bool toy : {false, true}) {
		CrossingArt c; c.road = [](double s) { Frame f; f.o = {s, 0, 0}; return f; }; c.angle = angle; c.tracks = {-2.25, 2.25}; c.year = 1900; c.toy = toy;
		std::vector<Placement> open, shut; PoseCrossing(c, 0, 0, open); PoseCrossing(c, 1, 0, shut);
		CHECK(open.size() == shut.size() && open.size() == (toy ? 12u : 4u), "%zu parts of a crossing", open.size());
		for (const std::vector<Placement> *all : {&open, &shut}) for (const Placement &p : *all) if (p.piece == piece::GATE_WING) Corners(p, [&](V3 at) {
			const double far = std::abs(at.x * std::sin(angle) - at.y * std::cos(angle)) - 2.25;
			CHECK(far > 1.9, "A gate is %.2f m from the track", far);
			if (all == &open) CHECK(std::abs(at.y) > 6.4, "An open gate stands in the road at %.2f", at.y);
		});
	}
	/* Each yard has one house or store, and it stands on its own ground. */
	for (Clime clime : {Clime::Cold, Clime::Hot, Clime::Toy}) for (bool truck : {false, true}) {
		BayYardArt a; a.clime = clime; a.truck = truck; a.bays = 3;
		int houses = 0;
		for (const Placement &p : BuildBayYard(a).still) if (p.piece >= piece::PORT_STORE_LOG && p.piece < piece::FIELD_BAY_LOG) { houses++; Corners(p, [&](V3 at) { if (at.z > .3) CHECK(at.x > 8 && at.x < BAY_YARD_DEEP && at.y < BayYardLong(3) - 2, "A house stands outside its yard: %.1f %.1f", at.x, at.y); }); }
		CHECK(houses == 1, "%d houses in a yard", houses);
	}
}

static void StreetLamps()
{
	/* Each has its light in the glass and high enough, and hangs over the road or stands straight. */
	std::set<int> all;
	for (int year = 1850; year < 2060; year += 5) for (Clime clime : {Clime::Mild, Clime::Toy}) all.insert(LampOf(year, clime));
	CHECK(all.size() == 6, "%zu street lamps", all.size());
	for (int lamp : all) {
		std::vector<NightLight> lights;
		const Placement p{lamp, {}, 1, {1, 1, 1}, {1, 1, 1}};
		LampsOf({&p, 1}, {}, lights);
		CHECK(!lights.empty(), "%s gives no light", PieceAt(lamp).name.c_str());
		bool near = false;
		for (const Triangle &t : MakePiece(lamp).triangles) if (t.paint.surface == Surface::Lamp) for (const NightLight &l : lights) near |= Len(t.p[0] - l.at) < 1.1;
		CHECK(near, "The light of %s is not at its lamp", PieceAt(lamp).name.c_str());
	}
}

static void Verges()
{
	/* Edges of fields: on the line between two fields, the same from every square, and nothing where it is not free. */
	size_t total = 0;
	int sorts[piece::COUNT] = {};
	for (int k = 0; k < 160; k++) {
		FieldEdgeArt a;
		a.x = (k % 16 - 8) * 128; a.y = (k / 16 - 5) * 128; a.clime = static_cast<Clime>(k / 40); a.dry = k % 2;
		a.ground = [](double x, double y) { return x * .03 + y * .01; };
		a.free = [](double x, double) { return x < 900; };
		const auto out = BuildFieldEdges(a);
		total += out.size();
		CHECK(out.size() < 260, "a square of fields has %zu pieces", out.size());
		for (const Placement &p : out) {
			sorts[p.piece]++;
			const V3 o = p.frame.o;
			CHECK(o.x < 902 && o.x > a.x - 6 && o.x < a.x + 134 && o.y > a.y - 6 && o.y < a.y + 134, "a hedge at %.1f %.1f", o.x, o.y);
			const V3 s = p.frame.x * 6, t = p.frame.y * 6;
			if (p.piece != piece::HAZEL && p.piece != piece::OAK && p.piece != piece::BIRCH) CHECK(PaintedField(o.x + s.x, o.y + s.y) != PaintedField(o.x - s.x, o.y - s.y) || PaintedField(o.x + s.x + t.x, o.y + s.y + t.y) != PaintedField(o.x - s.x - t.x, o.y - s.y - t.y), "a hedge in the middle of a field at %.1f %.1f", o.x, o.y);
		}
	}
	CHECK(total > 1500 && sorts[piece::FIELD_HEDGE] && sorts[piece::DRY_WALL] && sorts[piece::WILD_VERGE], "edges of fields: %zu pieces", total);
	auto ground = [](double x, double y) { return 3 * std::sin(x * .02) + 2 * std::sin(y * .03); };
	int kinds[piece::COUNT] = {};
	for (int k = 0; k < 480; k++) {
		VergeArt a;
		a.kind = static_cast<VergeArt::Kind>(k % 3); a.clime = static_cast<Clime>(k / 3 % 4); a.dry = k / 12 % 2; a.side = k / 24 % 2; a.year = 1880 + k / 48 * 15; a.lit = k % 2; a.seed = k / 48 * 77 + k;
		a.strip = k % 3 == 0 ? 1.2 : k % 3 == 1 ? 3 : 1.5; a.length = 30 + k * 2; a.ground = ground;
		a.along = [&](double s) { Frame f; f.o = {0, s, ground(0, s) + .1}; f.x = {-1, 0, 0}; f.y = {0, -1, 0}; return f; };
		a.taken = [&](double, double y, double room) { return std::abs(y - 60) < room + 4; };
		const std::vector<Placement> all = BuildVerge(a), same = BuildVerge(a);
		CHECK(!all.empty() && all.size() == same.size() && all.size() < a.length * 1.5 + 12, "%zu things beside %.0f m of road", all.size(), a.length);
		for (const Placement &p : all) {
			kinds[p.piece]++;
			const double x = -p.frame.o.x + a.strip; // From the asphalt.
			CHECK(x > .2 && x < a.strip + 5, "%s stands %.1f m from the asphalt", PieceAt(p.piece).name.c_str(), x);
			CHECK(std::abs(p.frame.o.z - ground(p.frame.o.x, p.frame.o.y)) < .5 && p.frame.z.z > .7 && Dot(Cross(p.frame.x, p.frame.y), p.frame.z) > .99, "%s off the ground", PieceAt(p.piece).name.c_str());
			CHECK(std::abs(p.frame.o.y - 60) > 2 || p.piece == piece::CRASH_END, "%s stands in the gate, %.1f", PieceAt(p.piece).name.c_str(), p.frame.o.y);
		}
	}
	for (int i = piece::FIELD_HEDGE; i <= piece::TALL_LAMP; i++) CHECK(kinds[i] > 0, "%s is never used", PieceAt(i).name.c_str());
}

static void Carts()
{
	LifeView view; view.seconds = 7; view.year = 1910;
	const Clime climes[] = {Clime::Mild, Clime::Cold, Clime::Hot, Clime::Hot, Clime::Toy};
	int used[piece::COUNT] = {};
	std::map<int, size_t> counts; // Triangles.
	size_t most = 0;
	for (int world = 0; world < 5; world++) for (int look = 0; look < 256; look += world < 1 ? 1 : 5) {
		const V3 holds[] = {{0, 0, 0}, {-CART_HOLDS[1], .1, 0}, {-CART_HOLDS[2], .3, 0}};
		std::vector<Placement> out, alone;
		PoseCart(static_cast<uint8_t>(look), holds, 3, look * .37, climes[world], world == 2, view, out);
		PoseCart(static_cast<uint8_t>(look), holds, 0, 0, climes[world], world == 2, view, alone, true);
		size_t triangles = 0;
		for (const Placement &p : out) {
			if (p.piece < 0) continue;
			used[p.piece]++;
			if (!counts.count(p.piece)) counts[p.piece] = MakePiece(p.piece).triangles.size();
			triangles += counts[p.piece];
			CHECK(std::isfinite(p.frame.o.x + p.frame.x.x + p.frame.z.z) && p.frame.o.x < .1 && p.frame.o.x > -6.6 && std::abs(p.frame.o.y) < 1.8 && p.frame.o.z > -.05 && p.frame.o.z < 3, "%s is not at its cart", PieceAt(p.piece).name.c_str());
		}
		most = std::max(most, triangles);
		for (const Placement &p : alone) CHECK(p.piece < piece::HORSE || p.piece > piece::TOY_HORSE, "An animal after an accident");
	}
	std::printf("a cart has at most %zu triangles\n", most);
	/* With the animals of a pack: one in front of each cart, which is the same, in a harness of its own. */
	for (int world = 0; world < 5; world++) for (const double speed : {0.0, 1.3, 3.2}) {
		const V3 holds[] = {{0, 0, 0}, {-CART_HOLDS[1], .1, 0}, {-CART_HOLDS[2], .3, 0}};
		std::vector<Placement> ours, packs;
		std::vector<Deer> pack;
		PoseCart(11, holds, speed, 5, climes[world], world == 2, view, ours);
		PoseCart(11, holds, speed, 5, climes[world], world == 2, view, packs, false, &pack);
		CHECK(pack.size() == (world < 4), "%zu animals", pack.size());
		if (pack.empty()) { CHECK(packs.size() == ours.size(), "The toy world has another horse"); continue; }
		CHECK(pack[0].beast == (world < 2 ? Beast::Horse : world == 2 ? Beast::Donkey : Beast::Ox) && pack[0].walks + pack[0].runs < 1.001 && (speed > 0) == (pack[0].walks + pack[0].runs > .99), "Its legs do not fit its speed");
		CHECK(packs.size() < ours.size() && packs[0].piece == ours[0].piece && packs.back().piece >= piece::HARNESS && packs.back().piece <= piece::YOKE, "The cart is another one");
		used[packs.back().piece]++;
	}
	for (int i = piece::HORSE; i <= piece::CART_TOY; i++) CHECK(used[i] > 0, "%s is never used", PieceAt(i).name.c_str());
	/* A hoof on the ground stands still, and never goes below it. */
	for (const double speed : {1.3, 3.2}) for (int world = 1; world < 4; world++) {
		std::vector<V3> before;
		int down = 0, all = 0;
		for (int i = 0; i < 400; i++) {
			const double gone = i * .01;
			const V3 holds[] = {{gone, 0, 0}, {gone - CART_HOLDS[1], 0, 0}, {gone - CART_HOLDS[2], 0, 0}};
			std::vector<Placement> out;
			PoseCart(5, holds, speed, gone, climes[world], world == 2, view, out);
			std::vector<V3> feet;
			for (const Placement &p : out) if (p.piece == piece::HORSE_SHIN) feet.push_back(p.frame.At({0, 0, -.52 * p.scale}));
			CHECK(feet.size() == 4, "%zu legs", feet.size());
			for (size_t k = 0; k < feet.size(); k++) {
				all++;
				CHECK(feet[k].z > -.02 && feet[k].z < .25, "A hoof at %.3f m", feet[k].z);
				if (i == 0 || feet[k].z > .0005 || before[k].z > .0005) continue;
				down++;
				CHECK(std::abs(feet[k].x - before[k].x) < .004, "A hoof slides %.1f mm in 10 at %.1f m/s", (feet[k].x - before[k].x) * 1000, speed);
			}
			before = feet;
		}
		CHECK(down > all * .3, "Hooves are on the ground for %d of %d", down, all);
	}
}

static void TrackSides()
{
	auto ground = [](double x, double y) { return 3 * std::sin(x * .02) + 2 * std::sin(y * .03); };
	int kinds[piece::COUNT] = {};
	for (int k = 0; k < 160; k++) {
		TrackSideArt a;
		a.clime = static_cast<Clime>(k % 4); a.dry = k / 4 % 2; a.seed = k * 7; a.length = 60 + k; a.ground = ground; a.near = k % 3 > 0;
		a.along = [&](double s) { Frame f; f.o = {0, s, 0}; f.x = {-1, 0, 0}; f.y = {0, -1, 0}; return f; };
		a.poles = [](double) { return true; };
		a.taken = [&](double, double y, double room) { return std::abs(y - 42) < room + 5; };
		a.fenced = [](double, double y) { return y > 90; };
		const std::vector<Placement> all = BuildTrackSide(a), same = BuildTrackSide(a);
		CHECK(all.size() > 2 && all.size() == same.size() && all.size() < a.length * 2, "%zu things beside %.0f m of track", all.size(), a.length);
		int poles = 0, spans = 0;
		for (const Placement &p : all) {
			kinds[p.piece]++;
			poles += p.piece == piece::TRACK_POLE; spans += p.piece == piece::TRACK_SPAN;
			const double x = -p.frame.o.x;
			CHECK(x > 3.2 && x < 11.1, "%s stands %.1f m from a track", PieceAt(p.piece).name.c_str(), x);
			if (p.piece == piece::TRACK_SPAN) {
				/* Both ends hang where a pole has its caps. */
				for (const double end : {-20.0, 20.0}) {
					const V3 q = p.frame.At({0, end * p.stretch.y, 6.35 * p.stretch.z});
					bool found = false;
					for (const Placement &o : all) if (o.piece == piece::TRACK_POLE) found |= Len(o.frame.At({0, 0, 6.35}) - q) < .02;
					CHECK(found, "Wires end in the air at %.1f", q.y);
				}
				continue;
			}
			CHECK(std::abs(p.frame.o.z - ground(p.frame.o.x, p.frame.o.y)) < .5 && p.frame.z.z > .7, "%s off the ground", PieceAt(p.piece).name.c_str());
			CHECK(std::abs(p.frame.o.y - 42) > 3, "%s stands on a crossing", PieceAt(p.piece).name.c_str());
			CHECK(p.piece < piece::FIELD_POST || p.piece > piece::FIELD_RAILS || p.frame.o.y < 90.1, "Two fences at one place");
		}
		CHECK(poles >= 2 && spans == poles - 1, "%d poles with %d spans", poles, spans);
		a.poles = nullptr;
		for (const Placement &p : BuildTrackSide(a)) CHECK(p.piece != piece::TRACK_POLE && p.piece != piece::TRACK_SPAN, "A pole that nobody asked for");
	}
	for (const int i : {piece::TRACK_POLE, piece::TRACK_SPAN, piece::FIELD_WIRES, piece::FIELD_RAILS, piece::HAZEL, piece::CACTUS, piece::JUNGLE, piece::BIRCH, piece::LOLLY}) CHECK(kinds[i] > 0, "%s is never used", PieceAt(i).name.c_str());
	CHECK(BuildTrackSide({}).empty(), "Something beside no track");
}

static void Ditches()
{
	int parts = 0, wet = 0, all = 0;
	for (int k = 0; k < 240; k++) {
		/* Level, going up, and leaning to one side. */
		const double up = k % 3 == 1 ? .02 : 0, lean = k % 3 == 2 ? .4 : 0;
		auto ground = [&](double x, double y) { return 5 + x * lean + y * up; };
		DitchArt a;
		a.length = 20 + k * 2; a.half = k % 2 ? 1 : 1.1; a.lift = .05; a.seed = k; a.clime = static_cast<Clime>(k / 3 % 4); a.dry = k / 12 % 2; a.ground = ground;
		const double side = k / 24 % 2 ? 1 : -1;
		a.along = [&](double s) { Frame f; f.o = {4 * side, s, 0}; f.x = {side, 0, 0}; f.y = {0, side, 0}; return f; };
		a.taken = [&](double, double y, double room) { return std::abs(y - 60) < room + 4; };
		const Ditch d = BuildDitch(a), same = BuildDitch(a);
		CHECK(d.points.size() == same.points.size() && d.plants.size() == same.plants.size(), "Another ditch the second time");
		if (lean > 0 || (a.clime == Clime::Hot && a.dry)) { CHECK(d.points.empty(), "A ditch on a slope or in the desert"); continue; }
		CHECK(a.clime != Clime::Toy || d.plants.empty(), "Reeds in the toy world");
		all++;
		parts += !d.parts.empty();
		for (const auto &[from, to] : d.parts) CHECK(to - from >= 18 && from >= 0 && to <= a.length + 1e-6 && (to < 56 || from > 64), "A ditch from %.1f to %.1f", from, to);
		for (const DitchPoint &p : d.points) {
			const double h = p.at.z - ground(p.at.x, p.at.y);
			CHECK(h > -.08 && h < .32 && p.up.z > .7 && std::abs(std::abs(p.at.x) - 4) <= a.half + 1e-6, "A ditch %.2f m above the land", h);
			CHECK(up == 0 || p.wet < .05, "Water stands on a slope");
			wet += p.wet > .5;
		}
		for (size_t i = 0; i < d.triangles.size(); i += 3) {
			const V3 p = d.points[d.triangles[i]].at, q = d.points[d.triangles[i + 1]].at, r = d.points[d.triangles[i + 2]].at;
			CHECK(Cross(q - p, r - p).z > 0, "A ditch looks down");
		}
	}
	CHECK(parts > all * 2 / 3 && wet > 300, "%d of %d with a ditch, %d wet places", parts, all, wet);
}

/** From far away the game leaves out loose straw. What is below it must be a closed roof. */
static void Thatched()
{
	for (int i : {piece::THATCH_SMALL, piece::THATCH_LARGE, piece::CANOPY_THATCH, piece::CANOPY_SLIM_THATCH}) {
		const Shape s = MakePiece(i);
		V3 low{1e9, 1e9, 0}, high{-1e9, -1e9, 0};
		for (const Triangle &t : s.triangles) if (t.paint.surface == Surface::Cloth) for (V3 p : t.p) { low = {std::min(low.x, p.x), std::min(low.y, p.y), 0}; high = {std::max(high.x, p.x), std::max(high.y, p.y), 0}; }
		for (int a = 0; a < 40; a++) for (int b = 0; b < 30; b++) {
			const double x = low.x + (high.x - low.x) * (a + .47) / 40, y = low.y + (high.y - low.y) * (b + .53) / 30;
			double top = -1e9; bool straw = false;
			for (const Triangle &t : s.triangles) {
				if (t.paint.surface == Surface::Leaf) continue;
				const double d = (t.p[1].x - t.p[0].x) * (t.p[2].y - t.p[0].y) - (t.p[2].x - t.p[0].x) * (t.p[1].y - t.p[0].y);
				if (d < 1e-9) continue; // Only what looks up.
				const double u = ((x - t.p[0].x) * (t.p[2].y - t.p[0].y) - (t.p[2].x - t.p[0].x) * (y - t.p[0].y)) / d, v = ((t.p[1].x - t.p[0].x) * (y - t.p[0].y) - (x - t.p[0].x) * (t.p[1].y - t.p[0].y)) / d;
				if (u < 0 || v < 0 || u + v > 1) continue;
				const double z = t.p[0].z + (t.p[1].z - t.p[0].z) * u + (t.p[2].z - t.p[0].z) * v;
				if (z > top) { top = z; straw = t.paint.surface == Surface::Cloth || t.paint.surface == Surface::Wood; }
				if (z > top - .001 && t.paint.surface == Surface::Cloth) straw = true;
			}
			CHECK(top > -1e8 && straw, "%s is open at %.1f %.1f", PieceAt(i).name.c_str(), x, y);
		}
	}
}

/** Banks beside lines: only on what is steep, on the ground, never where something else is, and the same each time. */
static void Slopes()
{
	for (Clime clime : {Clime::Mild, Clime::Cold, Clime::Hot, Clime::Toy}) for (double high : {-5.0, -1.5, 0.0, 1.5, 5.0}) for (uint64_t seed = 1; seed < 8; seed++) {
		SlopeArt a;
		a.length = 200; a.seed = seed; a.track = seed % 2 != 0; a.clime = clime; a.dry = seed % 3 != 0;
		a.along = [](double s) { Frame f; f.o = {0, s, 0}; return f; };
		a.ground = [high](double x, double) { return high * std::clamp((x - 1) / (std::abs(high) * 1.5 + .01), 0.0, 1.0); };
		a.taken = [](double, double y, double room) { return std::abs(y - 100) < 10 + room; };
		const std::vector<Placement> all = BuildSlope(a), again = BuildSlope(a);
		CHECK(all.size() == again.size() && all.size() < 700, "%zu and %zu pieces on a bank", all.size(), again.size());
		CHECK(high == 0 ? all.empty() : std::abs(high) < 2 || !all.empty(), "%zu pieces on a bank of %.1f m", all.size(), high);
		for (const Placement &p : all) {
			const V3 o = p.frame.o;
			CHECK(Finite(o) && o.y > -4 && o.y < 204 && o.x > 0 && o.x < 14, "a piece lies at %.1f %.1f", o.x, o.y);
			CHECK(std::abs(o.y - 100) > 9.5, "%s stands where something else is", PieceAt(p.piece).name.c_str());
			CHECK(std::abs(o.z - a.ground(o.x, o.y)) < .7, "%s hangs %.2f m", PieceAt(p.piece).name.c_str(), o.z - a.ground(o.x, o.y));
			CHECK(std::abs(Dot(Cross(p.frame.x, p.frame.y), p.frame.z) - 1) < 1e-6, "%s has axes that are not square", PieceAt(p.piece).name.c_str());
		}
	}
}

static void FarTowns()
{
	auto bounds = [](const std::vector<Triangle> &all, V3 &low, V3 &high) { low = {1e9, 1e9, 1e9}; high = -low; for (const Triangle &t : all) for (V3 p : t.p) { low = {std::min(low.x, p.x), std::min(low.y, p.y), std::min(low.z, p.z)}; high = {std::max(high.x, p.x), std::max(high.y, p.y), std::max(high.z, p.z)}; } };
	/* When a wall, roof or tree is new or changed, run rvart_bake_far again. */
	for (int i = 0; i < piece::WINDOW; i++) {
		if (i >= piece::ROOFS && i < piece::FEET && PlanOf(static_cast<Body>((i - piece::ROOFS) / COVERS)).volumes.empty()) continue;
		CHECK(HasFar(i), "%s has no shape for far away", PieceAt(i).name.c_str());
	}
	for (int i = 0; i < piece::COUNT; i++) {
		if (!HasFar(i) || DetailOf(i) > 1) continue;
		Placement p; p.piece = i;
		const FarTown far = JoinFar({&p, 1}, {});
		V3 a, b, c, d;
		bounds(far.shape.triangles, a, b); bounds(MakePiece(i).triangles, c, d);
		CHECK(far.shape.triangles.size() < 260, "%s has %zu triangles far away", PieceAt(i).name.c_str(), far.shape.triangles.size());
		CHECK(a.x > c.x - .5 && a.y > c.y - .5 && a.z > c.z - .5 && b.x < d.x + .5 && b.y < d.y + .5 && b.z < d.z + .5, "%s grows far away", PieceAt(i).name.c_str());
		for (const Triangle &t : far.shape.triangles) CHECK(t.paint.rgb.x >= 0 && t.paint.rgb.x < 1.3 && t.paint.surface < Surface::End, "%s has strange paint far away", PieceAt(i).name.c_str());
	}
	for (Clime clime : {Clime::Mild, Clime::Cold, Clime::Hot, Clime::Toy}) {
		const std::vector<Placement> town = SampleQuarter(true, 5, clime, 1950);
		const FarTown near = JoinFar(town, {}), far = JoinFar(town, {{100, 200, 5}, false, 2});
		CHECK(near.rest.empty(), "%zu pieces are left", near.rest.size());
		CHECK(near.shape.triangles.size() < 27 * 1000 && far.shape.triangles.size() <= near.shape.triangles.size(), "%zu and %zu triangles", near.shape.triangles.size(), far.shape.triangles.size());
		V3 a, b, c, d;
		bounds(near.shape.triangles, a, b); bounds(far.shape.triangles, c, d);
		CHECK(std::abs(d.z + 5 - b.z) < .1, "The origin is taken off");
	}
}

/** The great works of towns: every kind, world, step and size, on level land and on a slope. */
static void GreatWorks()
{
	auto large = [](int i) { return i >= piece::GLASS_MAIN && i < piece::GARDEN_LAWN; };
	size_t most = 0;
	for (int kind = 0; kind < static_cast<int>(Great::End); kind++) for (int world = 0; world < GREAT_WORLDS; world++) for (int size = 0; size < 3; size++) {
		GreatArt a; a.kind = static_cast<Great>(kind); a.clime = world == 1 ? Clime::Cold : world == 2 || world == 3 ? Clime::Hot : world == 4 ? Clime::Toy : Clime::Mild; a.dry = world == 2; a.seed = kind * 5 + world; a.year = 1880 + 45 * size;
		const GreatSize usual = SizeOf(a.kind); const double k = size == 0 ? .8 : size == 1 ? 1 : 1.25; a.width = usual.width * k; a.depth = usual.depth * k;
		a.frame = Frame{{100, -50, 3}}.Turned(size * .8);
		const double fall = size == 0 ? 0 : kind == 0 ? 3 : 1; ///< Of the land, to each side of the middle.
		if (fall > 0) a.ground = [=](double x, double y) { return (kind == 0 ? 0 : -fall) - fall * x / (a.depth / 2) * .7 - fall * y / (a.width / 2) * .3; };
		size_t last = 0; int same = 0;
		a.step = GREAT_STEPS - 1; const SiteLook ready = BuildGreat(a);
		for (int stage = 0; stage < (GREAT_STEPS - 1) * GREAT_PARTS + 1; stage++) {
			a.step = stage / GREAT_PARTS; a.part = (stage % GREAT_PARTS + .5) / GREAT_PARTS;
			if (a.step < GREAT_STEPS - 1) CHECK(GreatStage(a.step, a.part) == stage, "stage %d", stage);
			const SiteLook l = BuildGreat(a);
			same += l.still.size() == last; last = l.still.size(); most = std::max(most, last);
			CHECK(last > 40 && l.crew.size() <= 60 && (a.step < GREAT_STEPS - 1 || l.crew.empty()), "great work %d in world %d, stage %d: %zu pieces, %zu people", kind, world, stage, last, l.crew.size());
			/* What stands keeps its colour and its place until the end. */
			if (stage % 5 == 4) for (const Placement &p : l.still) {
				const bool part = (p.piece >= piece::GREAT_BAY && p.piece < piece::GREAT_GROUND) || large(p.piece), tree = kind == 0 && (p.piece == piece::OAK || p.piece == piece::BIRCH || p.piece == piece::SPRUCE || p.piece == piece::PINE || p.piece == piece::PALM || p.piece == piece::LOLLY || p.piece == piece::CONE);
				if (!part && !tree) continue;
				const auto q = std::find_if(ready.still.begin(), ready.still.end(), [&](const Placement &o) { return o.piece == p.piece && Len(V3{o.frame.o.x - p.frame.o.x, o.frame.o.y - p.frame.o.y, 0}) < .01 && std::abs(o.frame.o.z - p.frame.o.z) < 1; });
				CHECK(q != ready.still.end() || !tree, "a tree of the park moves");
				if (q != ready.still.end()) CHECK(Len(q->tint - p.tint) < 1e-9, "great work %d in world %d, stage %d: %s changes its colour", kind, world, stage, PieceAt(p.piece).name.c_str());
			}
			if (stage % 7 == 3) CHECK(BuildGreat(a).still.size() == last, "a great work is always the same");
			std::vector<Placement> all = l.still; for (const Mover &m : l.moving) all.push_back(m.part);
			for (const Placement &p : all) {
				const bool sound = p.piece >= 0 && p.piece < piece::COUNT && Finite(p.frame.o) && std::abs(Dot(p.frame.x, p.frame.y)) < 1e-6 && std::abs(Len(p.frame.z) - 1) < 1e-6 && p.scale > 0 && p.stretch.x > 0 && p.stretch.y > 0 && p.stretch.z > 0;
				CHECK(sound, "a part of great work %d is wrong: %d", kind, p.piece); if (!sound) continue;
				const V3 d = p.frame.o - a.frame.o; const double x = Dot(d, a.frame.x), y = Dot(d, a.frame.y), z = Dot(d, a.frame.z);
				CHECK(std::abs(x) < a.depth / 2 + .3 && std::abs(y) < a.width / 2 + .3 && z > -6 && z < (a.kind == Great::Tower ? 115 : 40), "great work %d in world %d, stage %d: %s stands at %.1f %.1f %.1f, outside the plot", kind, world, stage, PieceAt(p.piece).name.c_str(), x, y, z);
			}
		}
		CHECK(same < 9, "great work %d in world %d grows in every stage: %d did not change it", kind, world, same);
		CHECK(!BuildGreat(a).marks.empty(), "great work %d has lamps", kind);
		/* The board stands free. */
		const Frame board = GreatBoard(a);
		for (const Placement &p : ready.still) if (const V3 d = p.frame.o - board.o; p.piece != piece::WORD_SIGN && p.piece < piece::GREAT_BAY && d.z > -.5 && d.z < 2) CHECK(std::abs(Dot(d, board.x)) > .6 || std::abs(Dot(d, board.y)) > 1.5, "great work %d in world %d, size %d: %s stands at the board", kind, world, size, PieceAt(p.piece).name.c_str());
		/* A wish, and the goods that were asked for: they grow, one kind doesn't move the other, and nobody stands in them. */
		GreatArt w = a; w.step = GREAT_WISH; const SiteLook wish = BuildGreat(w);
		CHECK(GreatStage(GREAT_WISH, .5) == -1 && wish.still.size() > 40 && wish.moving.size() == 1 && wish.crew.empty(), "the wish for %d", kind);
		for (int look = 1; look <= static_cast<int>(Goods::Safe); look++) {
			w.step = 0; w.goods = {GreatGoods{static_cast<Goods>(look), {1, 1, 1}, 0, true}, GreatGoods{Goods::Crates, {1, 1, 1}, 0, true}};
			const size_t none = BuildGreat(w).still.size(); w.goods[0].share = .4; const size_t some = BuildGreat(w).still.size(); w.goods[0].share = 1; const SiteLook full = BuildGreat(w);
			CHECK(none < some && some < full.still.size(), "goods %d grow: %zu, %zu, %zu", look, none, some, full.still.size());
			w.goods[1].share = 7; for (const Placement &p : BuildGreat(w).still) { const V3 d = p.frame.o - w.frame.o; CHECK(std::abs(Dot(d, w.frame.x)) < w.depth / 2 && std::abs(Dot(d, w.frame.y)) < w.width / 2, "goods %d lie outside the plot", look); }
		}
		/* Its walls stay on the plot as well, not only their middles. */
		for (const Placement &p : BuildGreat(a).still) if ((p.piece >= piece::GREAT_BAY && p.piece < piece::GREAT_GROUND) || p.piece == piece::GREAT_LAKE || large(p.piece)) {
			double far = 0; Corners(p, [&](V3 v) { const V3 d = v - a.frame.o; far = std::max({far, std::abs(Dot(d, a.frame.x)) - a.depth / 2, std::abs(Dot(d, a.frame.y)) - a.width / 2}); });
			CHECK(far < 1.0, "great work %d in world %d, size %d: %s goes %.1f m over the edge of the plot", kind, world, size, PieceAt(p.piece).name.c_str(), far);
		}
	}
	/* Walls and roof of the large ones meet without a gap: what the cut leaves open in one is open in the other. */
	for (int i = piece::GLASS_MAIN; i < piece::GARDEN_LAWN; i++) {
		const int kind = (i - piece::GLASS_MAIN) / GREAT_WORLDS, world = (i - piece::GLASS_MAIN) % GREAT_WORLDS; const bool house = kind < 6 || (kind >= 10 && kind < 16); if (!house || kind % 2) continue;
		const double cut = LARGE_CUTS[kind < 6 ? kind / 2 : 3 + (kind - 10) / 2][world]; double low = -1e9, high = 1e9;
		for (const Triangle &t : MakePiece(i).triangles) for (V3 p : t.p) low = std::max(low, p.z);
		for (const Triangle &t : MakePiece(i + GREAT_WORLDS).triangles) for (V3 p : t.p) high = std::min(high, p.z);
		CHECK(std::abs(low - cut) < .01 && std::abs(high - cut) < .01, "%s ends at %.2f and its roof begins at %.2f, not at %.2f", PieceAt(i).name.c_str(), low, high, cut);
	}
	std::printf("Great works: at most %zu pieces\n", most);
}

void Builds()
{
	auto fine = [](const Placement &p) { return p.piece >= -1 && p.piece < piece::COUNT && Finite(p.frame.o) && Finite(p.frame.x) && std::abs(Dot(p.frame.x, p.frame.y)) < 1e-6 && std::abs(Len(p.frame.z) - 1) < 1e-6 && p.scale > 0 && p.stretch.x > 0 && p.stretch.y > 0 && p.stretch.z > 0; };
	using S = BuildSiteArt::Step;
	size_t most = 0, sum = 0; int sites = 0;
	for (int kind = 0; kind < static_cast<int>(Town::End); kind++) for (int step = 0; step < 3; step++) for (int stage = 0; stage < 3; stage++) for (int seed = 0; seed < 6; seed++) {
		TownArt t; t.kind = static_cast<Town>(kind); t.seed = seed * 77 + kind; t.width = 8 + 3 * seed; t.depth = 8 + seed; t.floors = 1 + seed * (kind % 4); t.year = 1900 + 20 * seed; t.left = seed == 2; t.right = seed == 3; t.frame = Frame{{100, -50, 3}}.Turned(seed); t.front = seed;
		t.ground = [seed](double x, double y) { return -.4 + .03 * seed * x + .02 * y; };
		BuildSiteArt a = SiteOf(t); a.step = static_cast<S>(step); a.part = (stage + .5) / 3; a.back = 1 + seed * 1.3;
		CHECK(StageOf(a.part) == stage, "stage %d", stage);
		CHECK(a.height > 2 && a.floors >= 1 && a.height / a.floors > 1.9 && a.height / a.floors < 5.5, "building %d has floors of %.1f m", kind, a.height / a.floors);
		const SiteLook l = BuildSite(a), again = BuildSite(a);
		CHECK(l.still.size() == again.still.size() && l.crew.size() == again.crew.size(), "a site is always the same");
		most = std::max(most, l.still.size()); sum += l.still.size(); sites++;
		CHECK(!l.still.empty() && l.crew.size() < 40, "site of %d has %zu people", kind, l.crew.size());
		for (const Placement &p : l.still) {
			CHECK(fine(p) && p.piece >= 0, "a part of site %d is wrong: %d", kind, p.piece);
			const V3 d = (p.piece == piece::SCAFFOLD_END ? p.frame.At({0, -1.25 * p.stretch.y, 0}) : p.frame.o) - a.frame.o; const double y = Dot(d, a.frame.y), x = Dot(d, a.frame.x);
			if (a.left) CHECK(y > -a.width / 2 - .2, "site %d stands in the house on its left: %s at %.1f of %.1f", kind, PieceAt(p.piece).name.c_str(), y, a.width / 2);
			if (a.right) CHECK(y < a.width / 2 + .2, "site %d stands in the house on its right: %s", kind, PieceAt(p.piece).name.c_str());
			CHECK(x < a.depth / 2 + std::max(a.front, .2) + .2, "site %d stands on the pavement: %s", kind, PieceAt(p.piece).name.c_str());
		}
		for (const Mover &m : l.moving) CHECK(fine(m.part) && m.range > 0, "a mover of site %d", kind);
	}
	std::printf("Building sites: %.0f pieces, at most %zu\n", static_cast<double>(sum) / sites, most);
	/* Machines and people move without jumps, and always have the same number of pieces. */
	std::vector<Placement> before, now;
	for (int i = 0; i < 1500; i++) {
		now.clear(); PoseDigger({}, i * .02, 3, now); PoseRoller({}, 8, i * .02, now);
		CHECK(now.size() == 8, "machines have %zu pieces", now.size());
		for (size_t k = 0; k < now.size(); k++) { CHECK(fine(now[k]), "a machine is wrong"); if (i > 0) CHECK(Len(now[k].frame.o - before[k].frame.o) < .12 && Dot(now[k].frame.x, before[k].frame.x) > .98, "part %zu of a machine jumps at %d", k, i); }
		Corners(now[4], [&](V3 v) { CHECK(v.z > -.75, "the scoop goes too deep: %.2f", v.z); });
		before = now;
	}
	for (int d = 0; d < static_cast<int>(Doing::End); d++) for (bool coats : {false, true}) {
		std::vector<Crew> crew(4); for (int i = 0; i < 4; i++) { crew[i].at.o.x = i * 3; crew[i].doing = static_cast<Doing>(d); }
		LifeView v; v.year = coats ? 1980 : 1920;
		for (int i = 0; i < 500; i++) {
			v.seconds = i * .02; now.clear(); PoseCrew(crew, coats, 5, v, now);
			if (i > 0) CHECK(now.size() == before.size(), "people who do %d change in number", d);
			for (size_t k = 0; k < now.size(); k++) { CHECK(fine(now[k]), "somebody who does %d is wrong", d); if (i > 0) CHECK(Len(now[k].frame.o - before[k].frame.o) < (d == 0 ? .2 : .13), "somebody who does %d jumps", d); CHECK(now[k].frame.o.z > -.05 && now[k].frame.o.z < 2.4, "a part of somebody who does %d is at %.2f", d, now[k].frame.o.z); }
			before = now;
		}
	}
	/* Streets of all lengths. */
	for (double length : {6.0, 14.0, 30.0, 120.0, 400.0}) for (double half : {2.5, 4.0, 7.0}) for (int year : {1910, 1980}) {
		RoadWorksArt a; a.along = [](double s) { const double t = s / 200; Frame f; f.o = {200 * std::sin(t), 200 - 200 * std::cos(t), .01 * s}; return f.Turned(t); }; a.to = length; a.half = half; a.year = year; a.seed = static_cast<uint64_t>(length);
		const RoadWorksLook l = BuildRoadWorks(a);
		CHECK((length < 8) == l.still.empty(), "a street of %.0f m has %zu pieces", length, l.still.size());
		CHECK(year > 1935 || l.machines.empty(), "no machines before 1935");
		for (const Placement &p : l.still) { CHECK(fine(p), "road works"); double least = 1e9; for (int i = 0; i <= 400; i++) least = std::min(least, Len(p.frame.o - a.along(length * i / 400).o)); CHECK(least < half + .6, "%s lies %.1f m beside the street", PieceAt(p.piece).name.c_str(), least); }
		for (const Triangle &t : l.surface.triangles) CHECK(t.n[0].z > .4, "the trench looks down");
		now.clear(); PoseMachines(l, 3, 1, now); for (const Placement &p : now) CHECK(fine(p), "a machine in a street");
	}
	/* A feast. */
	for (double length : {3.0, 10.0, 40.0, 200.0}) for (double depth : {1.5, 4.0}) {
		FeastArt a; a.along = [](double s) { Frame f; f.o.y = s; return f; }; a.to = length; a.depth = depth; a.seed = 4; a.taken = [](double s, double) { return std::fmod(s, 9) < 2; };
		const SiteLook l = BuildFeast(a);
		for (const Placement &p : l.still) { CHECK(fine(p), "feast"); if (p.piece == piece::FEAST_POLE) CHECK(!a.taken(p.frame.o.y, 0), "a pole stands in something else"); }
		for (const Crew &c : l.crew) CHECK(!a.taken(c.at.o.y, c.at.o.x) && c.at.o.x >= 1 && c.at.o.x <= depth + .1, "somebody at the feast stands at %.1f, %.1f", c.at.o.x, c.at.o.y);
		for (double t : {0.0, 3.0, 8.0, 30.0}) { now.clear(); PoseConfetti(a, t, now); CHECK(now.size() == CONFETTI, "confetti"); for (const Placement &p : now) CHECK(p.piece < 0 || (fine(p) && p.frame.o.z > 0), "confetti falls through the floor"); }
	}
	for (int n = 0; n <= 15; n++) { const std::vector<Frame> all = StatuePlaces({}, 3, n); CHECK(static_cast<int>(all.size()) == n, "%zu places for %d statues", all.size(), n); for (size_t i = 0; i < all.size(); i++) for (size_t k = 0; k < i; k++) CHECK(Len(all[i].o - all[k].o) > 4, "two statues touch: %.1f", Len(all[i].o - all[k].o)); }
	/* Goods and people on platforms. */
	for (int kind = 0; kind < 6; kind++) for (uint64_t seed = 0; seed < 12; seed++) {
		PlatformSite p; p.length = 40 + 30 * kind; p.width = kind % 2 ? 7 : 4; p.left = kind % 2; p.seed = seed; p.canopy = .1 * seed; p.varied = seed % 2; p.station = seed; p.stairs = {p.length * .7}; p.along = [](double s) { Frame f; f.o.y = s; return f; };
		const WaitArt w = WaitOn(p); size_t last = 0;
		for (int units = 0; units <= 14; units += 7) {
			std::vector<Waiting> all; for (int g = 0; g < 12; g++) all.push_back({static_cast<Goods>(g), {1, 1, 1}, units});
			const std::vector<Placement> l = BuildWaiting(w, all);
			CHECK(l.size() >= last && (units > 0) == !l.empty(), "%d units give %zu pieces", units, l.size()); last = l.size();
			for (const Placement &q : l) { CHECK(fine(q), "goods"); Corners(q, [&](V3 v) { CHECK(std::abs(v.x) < p.width / 2 + .02, "%s hangs over the edge: %.2f", PieceAt(q.piece).name.c_str(), v.x); }); }
		}
	}
	CHECK(UnitsOf(0) == 0 && UnitsOf(1) == 1 && UnitsOf(100000) == 14, "units");
}

/** Everybody who waits at a harbour, an airport, a stop or a platform has a place of their own, and nobody stands in something. */
static void Crowds()
{
	for (int64_t n : {0, 1, 70, 100}) CHECK(CrowdOf(n) == n, "%d people stand there for %d", CrowdOf(n), static_cast<int>(n));
	CHECK(CrowdOf(109) == 100 && CrowdOf(110) == 101 && CrowdOf(400) == 130 && CrowdOf(600) == CROWD_MOST && CrowdOf(1000000) == CROWD_MOST, "the rule for more than 100 people");
	std::map<int, Shape> made;
	/* Cells of .2 m in which something stands between .3 and 1.8 m above the floor. */
	const auto look = [&](const char *name, const std::vector<Placement> &still, const std::vector<Placement> &people, size_t least) {
		std::set<std::pair<int, int>> full; std::map<std::pair<int, int>, int> of;
		const auto cell = [](double q) { return static_cast<int>(std::floor(q / .2)); };
		if (people.empty()) { CHECK(least == 0, "%s: nobody has a place", name); return; }
		const double floor = people[0].frame.o.z;
		for (const Placement &p : still) {
			if (p.piece < 0 || std::ranges::none_of(people, [&](const Placement &q) { return std::hypot(q.frame.o.x - p.frame.o.x, q.frame.o.y - p.frame.o.y) < 22; })) continue;
			if (!made.count(p.piece)) made[p.piece] = MakePiece(p.piece);
			const auto at = [&](V3 v) { return p.frame.At({v.x * p.scale * p.stretch.x, v.y * p.scale * p.stretch.y, v.z * p.scale * p.stretch.z}); };
			for (const Triangle &t : made[p.piece].triangles) {
				const V3 a = at(t.p[0]), b = at(t.p[1]), c = at(t.p[2]);
				if (std::max({a.z, b.z, c.z}) < floor + .3 || std::min({a.z, b.z, c.z}) > floor + 1.8) continue;
				const int n = std::clamp(static_cast<int>(std::max(Len(b - a), Len(c - a)) / .15) + 1, 1, 80);
				for (int i = 0; i <= n; i++) for (int j = 0; i + j <= n; j++) { const V3 v = a + (b - a) * (double(i) / n) + (c - a) * (double(j) / n); if (v.z > floor + .3 && v.z < floor + 1.8) { full.insert({cell(v.x), cell(v.y)}); of[{cell(v.x), cell(v.y)}] = p.piece; } }
			}
		}
		CHECK(people.size() >= least && people.size() <= CROWD_MOST, "%s has places for %zu people", name, people.size());
		for (size_t i = 0; i < people.size(); i++) {
			const V3 v = people[i].frame.o;
			if (const auto hit = of.find({cell(v.x), cell(v.y)}); hit != of.end()) CHECK(false, "%s: somebody stands in %s, %.1f %.1f", name, PieceAt(hit->second).name.c_str(), v.x, v.y);
			for (size_t k = 0; k < i; k++) CHECK(Len(people[k].frame.o - v) > .44, "%s: two people stand in each other, %.2f m", name, Len(people[k].frame.o - v));
		}
	};
	for (int size = 1; size <= 3; size++) for (double pier : {8.0, 30.0}) for (uint64_t seed = 1; seed < 4; seed++) {
		DockArt d; d.size = size; d.length = size == 1 ? 60 : size == 2 ? 130 : 240; d.shore = size == 1 ? 14 : size == 2 ? 22 : 34; d.deep = d.shore + pier; d.seed = seed; d.life = d.wait = true;
		const WorksLook l = BuildDock(d, {});
		look(("harbour " + std::to_string(size)).c_str(), l.still, l.people, 100);
		for (const Placement &p : l.people) CHECK(p.frame.o.x < -1.5 && p.frame.o.x > -d.deep && std::abs(p.frame.o.y) < d.length / 2, "somebody waits in the water: %.1f %.1f of %.0f x %.0f", p.frame.o.x, p.frame.o.y, d.deep, d.length);
		for (const WorksWay &w : l.ways) for (const Placement &p : l.people) for (int q = 0; q <= 60; q++) { const V3 v = Mix(w.line.front(), w.line.back(), q / 60.0) - p.frame.o; CHECK(std::hypot(v.x, v.y) > .5, "somebody waits in the way of goods"); }
	}
	for (int size = 0; size < 8; size++) for (int world = 0; world < 4; world++) {
		AirportArt a; a.field = static_cast<Field>(size); a.life = a.wait = a.local = true; a.seed = world; a.clime = std::array{Clime::Mild, Clime::Cold, Clime::Hot, Clime::Toy}[world]; a.dry = true;
		const int stand = std::array{0, 1, 2, 2, 0, 2, 0, 2}[size]; const StandSize z = SizeOfStand(stand); const int many = size == 0 ? 2 : 4;
		if (size == 4) a.pads = {{{0, 0, 0}, 0, 0}}; else { for (int i = 0; i < many; i++) a.stands.push_back({{0, (i - (many - 1) / 2.0) * z.wide, 0}, 0, stand}); a.terminals = {{{STAND_STOP, 0, 0}, Pi, std::max(24.0, many * z.wide)}}; }
		const WorksLook l = BuildAirport(a);
		look(("airport " + std::to_string(size)).c_str(), l.still, l.people, 60);
	}
	for (double wide : {1.6, 2.4, 3.5}) for (bool forward : {true, false}) for (uint64_t seed = 0; seed < 4; seed++) {
		StopArt t; t.pavement = wide; t.forward = forward; t.seed = seed; t.length = 14; t.along = [](double s) { Frame f; f.o.y = s; return f; };
		std::vector<Placement> who; PoseWaiting(t, CROWD_MOST, who); std::vector<Placement> few; PoseWaiting(t, 20, few);
		look("stop", BuildStop(t).still, who, 40);
		CHECK(few.size() == 20 && std::ranges::equal(few, std::span(who).first(20), {}, [](const Placement &p) { return p.frame.o.y; }, [](const Placement &p) { return p.frame.o.y; }), "people at a stop move when others come");
	}
	for (int kind = 0; kind < 6; kind++) {
		PlatformSite p; p.length = 40 + 30 * (kind / 2); p.width = kind % 2 ? 7 : 4; p.left = kind % 2; p.seed = kind; p.canopy = .3; p.varied = true; p.station = kind; p.stairs = {p.length * .7}; p.along = [](double s) { Frame f; f.o.y = s; return f; };
		const WaitArt w = WaitOn(p); const Waiting all[] = {{Goods::People, {1, 1, 1}, CROWD_MOST}, {Goods::Crates, {1, 1, 1}, 8}};
		std::vector<Placement> who, rest = BuildPlatform(p);
		for (const Placement &q : BuildWaiting(w, all)) (q.piece >= piece::WAITER_A && q.piece <= piece::WAITER_D ? who : rest).push_back(q);
		look(("platform of " + std::to_string(static_cast<int>(p.length))).c_str(), rest, who, kind < 2 ? 25 : 60);
	}
}

/** Each choice has its picture, of the right size and with a background that one can see through. */
void Choices()
{
	for (int i = 0; i < CHOICES; i++) {
		const std::string name(NameOf(static_cast<Choice>(i)));
		CHECK(ChoiceOf(name) == static_cast<Choice>(i), "%s is there twice", name.c_str());
		unsigned char b[26] = {};
		FILE *f = std::fopen((std::string(RV_ART_PICTURES "/") + name + ".png").c_str(), "rb");
		CHECK(f != nullptr, "no picture for %s", name.c_str());
		if (f == nullptr) continue;
		const size_t got = std::fread(b, 1, sizeof b, f); std::fclose(f);
		CHECK(got == sizeof b && b[18] * 256 + b[19] == CHOICE_WIDE && b[22] * 256 + b[23] == CHOICE_HIGH && b[24] == 8 && b[25] == 6, "the picture of %s has another size", name.c_str());
	}
	CHECK(ChoiceOf("Nothing") == Choice::End, "a name that is not there");
}

/** Animals that call near the camera. */
static void Callers()
{
	std::vector<Caller> all;
	for (int k = 0; k < static_cast<int>(Voices::End); k++) all.push_back({static_cast<Voices>(k), {10.0 * k, 5, 0}, 6, static_cast<uint64_t>(k + 3)});
	/* In steps of a frame come the same calls as in one second. */
	for (double night : {0.0, 1.0}) {
		int steps = 0, whole = 0, kinds = 0, frogs = 0;
		std::vector<int> heard(static_cast<size_t>(Voices::End));
		for (int i = 0; i < 60 * 600; i++) for (const Call &c : CallsIn(all, {20, 0, 5}, i / 60.0, (i + 1) / 60.0, night, 0)) {
			steps++; heard[static_cast<size_t>(c.kind)]++; frogs += c.kind == Voices::Frog;
			CHECK(c.which >= 0 && c.which < SpecOf(c.kind).kinds && c.loud > 0 && c.loud <= .35 && c.pitch > .9 && c.pitch < 1.1, "a call is not sound");
		}
		for (int i = 0; i < 600; i++) whole += static_cast<int>(CallsIn(all, {20, 0, 5}, i, i + 1, night, 0).size());
		for (int n : heard) kinds += n > 0;
		CHECK(steps == whole, "%d calls in frames, %d in seconds", steps, whole);
		CHECK(night > 0 ? frogs > steps / 2 && steps < 160 : kinds == static_cast<int>(Voices::End) && steps > 180 && steps < 370, "%d calls in ten minutes, %d kinds, %d frogs, night %.0f", steps, kinds, frogs, night);
	}
	CHECK(CallsIn(all, {20, 0, 400}, 0, 100, 0, 0).empty() && CallsIn(all, {0, 0, 0}, 5, 5, 0, 0).empty(), "animals are heard from too far, or while time stands still");
	CHECK(NearLoud(0, 50) == 1 && NearLoud(50, 50) == 0 && LapLoud(200) == 0 && ReedsLoud(5, 8) > ReedsLoud(5, 1), "small waves or reeds are not soft");
	const std::vector<Caller> farm = FarmCallers({100, 100, 3}, 40, 9);
	CHECK(farm.size() >= 3, "a farm has no voices");
	for (const Caller &c : farm) CHECK(Len(c.at - V3{100, 100, 3}) < 40, "an animal is not at its farm");
}

/* Buildings that belong to their region: every kind, size and time works, stays on its plot and looks the same each time. Neighbours get no windows in the wall between them. */
static void LocalBuildings()
{
	int built = 0;
	for (int world = 0; world < 3; world++) for (int kind = 0; kind < static_cast<int>(Town::End); kind++) for (int i = 0; i < 24; i++) {
		TownArt a; a.kind = static_cast<Town>(kind); a.local = a.varied = a.periods = true; a.clime = world ? Clime::Hot : Clime::Cold; a.dry = world == 1; a.seed = i * 7919 + kind;
		a.year = std::array{1900, 1965, 2005}[i % 3]; a.width = 5 + i * 1.3; a.depth = 7 + i % 7 * 2; a.floors = 1 + i % 8; a.left = i % 4 == 1 || i % 4 == 3; a.right = i % 4 > 1; a.front = i % 5; a.base = 1 + i % 3;
		if (!HasLocal(a)) continue;
		built++;
		const auto all = BuildTown(a).still, again = BuildTown(a).still;
		CHECK(all.size() > 8 && all.size() == again.size(), "building %d of kind %d in world %d has %d parts", i, kind, world, static_cast<int>(all.size()));
		for (const Placement &p : all) {
			const V3 o = p.frame.o, t = p.stretch;
			CHECK(std::isfinite(o.x + o.y + o.z + t.x + t.y + t.z) && t.x > 0 && t.y > 0 && t.z > 0, "%s of building %d of kind %d in world %d is broken", PieceAt(p.piece).name.c_str(), i, kind, world);
			CHECK(std::abs(o.y) < a.width / 2 + .7 && o.x > -a.depth / 2 - 1 && o.x < a.depth / 2 + 3.6, "%s of building %d of kind %d in world %d stands at %.1f, %.1f of %.1f x %.1f", PieceAt(p.piece).name.c_str(), i, kind, world, o.x, o.y, a.depth, a.width);
			const bool window = p.piece == piece::NORTH_PANE || p.piece == piece::WOOD_WINDOW || p.piece == piece::LOG_WINDOW || p.piece == piece::ADOBE_WINDOW || p.piece == piece::LOUVRES || p.piece == piece::SUN_GRID || p.piece == piece::CLAUSTRA;
			CHECK(!window || !((a.right && p.frame.x.y > .9 && o.y > a.width / 2 - .2) || (a.left && p.frame.x.y < -.9 && o.y < .2 - a.width / 2)), "%s of building %d of kind %d in world %d looks into its neighbour", PieceAt(p.piece).name.c_str(), i, kind, world);
		}
	}
	CHECK(built > 1000, "only %d buildings", built);
	/* A neighbour that is lower gets windows above it, and none below its roof. Everybody finds a door. */
	for (int world = 0; world < 3; world++) { int seen = 0; for (int i = 0; i < 24; i++) {
		TownArt a; a.kind = i % 2 ? Town::TownFlats : Town::Offices; a.local = a.varied = a.periods = a.panels = true; a.clime = world ? Clime::Hot : Clime::Cold; a.dry = world == 1; a.seed = i; a.year = std::array{1900, 1965, 2005}[i % 3];
		a.width = 14; a.depth = 11; a.floors = 6; a.left = a.right = true;
		const double top = TopOf(a);
		CHECK(top > 10 && top < 30, "flats of 6 floors in world %d are %.1f m high", world, top);
		a.right_high = 6.5;
		int open = 0, low = 0, doors = 0;
		for (const Placement &p : BuildLocal(a).still) {
			const bool side = p.frame.x.y > .9 && p.frame.o.y > a.width / 2 - .2, pane = p.piece == piece::NORTH_PANE || p.piece == piece::WOOD_WINDOW || p.piece == piece::LOG_WINDOW || p.piece == piece::ADOBE_WINDOW || p.piece == piece::LOUVRES || p.piece == piece::SUN_GRID || p.piece == piece::CLAUSTRA || p.piece == piece::MODERN_WALL + 1;
			if (side && pane) (p.frame.o.z < 6 ? low : open)++;
			doors += IsFrontDoor(p.piece) && p.frame.x.x > .9;
		}
		CHECK(low == 0 && doors > 0, "building %d in world %d has %d windows behind its neighbour and %d doors", i, world, low, doors);
		seen += open > 0;
	} CHECK(seen > 16, "only %d of 24 buildings in world %d have windows above a neighbour", seen, world); }
	for (int world = 0; world < 3; world++) for (int i = 0; i < 24; i++) {
		const Clime clime = world ? Clime::Hot : Clime::Cold; const int year = std::array{1900, 1965, 2005}[i % 3];
		StationArt s; s.look = StationLook::Town; s.local = s.varied = true; s.seed = i; s.clime = clime; s.dry = world == 1; s.year = year; s.floor = .5;
		for (const Placement &p : BuildStation(s).still) CHECK(p.frame.o.x > -6.1 && p.frame.o.x < 5 && std::abs(p.frame.o.y) < 12.4, "%s of a station in world %d, %d, stands at %.1f, %.1f", PieceAt(p.piece).name.c_str(), world, year, p.frame.o.x, p.frame.o.y);
		PlantArt h; h.local = true; h.width = 10 + i * 2; h.depth = 8 + i % 6 * 3; h.height = 5 + i % 5 * 3; h.seed = i; h.works = i; h.year = year; h.clime = clime; h.dry = world == 1; h.office = i % 4 == 0;
		for (const Placement &p : BuildPlant(h).still) CHECK(std::isfinite(p.frame.o.z) && std::abs(p.frame.o.x) < h.depth / 2 + 2 && std::abs(p.frame.o.y) < h.width / 2 + .7, "%s of a hall in world %d, %d, stands at %.1f, %.1f", PieceAt(p.piece).name.c_str(), world, year, p.frame.o.x, p.frame.o.y);
	}
}

/* Depots, hangars and terminals of a region: nothing stands in a door or in the way of aircraft, and no part is broken. */
static void LocalHalls()
{
	std::map<int, Shape> made;
	const auto corners = [&](const std::vector<Placement> &all, auto &&look) { for (const Placement &p : all) {
		CHECK(std::isfinite(Len(p.frame.o)) && p.stretch.x > 0 && p.stretch.y > 0 && p.stretch.z > 0, "%s of a hall is broken", PieceAt(p.piece).name.c_str());
		if (!made.contains(p.piece)) made[p.piece] = MakePiece(p.piece);
		for (const Triangle &t : made[p.piece].triangles) for (const V3 &v : t.p) look(p, p.frame.At({v.x * p.stretch.x * p.scale, v.y * p.stretch.y * p.scale, v.z * p.stretch.z * p.scale}));
	} };
	for (int world = 0; world < 3; world++) for (int i = 0; i < 9; i++) {
		LocalHall h; h.clime = world ? Clime::Hot : Clime::Cold; h.dry = world == 1; h.seed = i;
		if (i < 6) { h.width = 6.5 * (i + 1); h.depth = 24; h.wall = 6; h.half = 2.05; h.high = 4.42; h.span = 6.5; h.doors.clear(); for (int k = 0; k <= i; k++) h.doors.push_back((k - i / 2.0) * 6.5); }
		else { const HangarSize z = SizeOfHangar(i - 6); h.width = z.wide; h.depth = z.deep; h.wall = z.door + 1.5; h.half = z.wide / 2 - 1.55; h.high = z.door; h.span = 12; }
		int closed = 0;
		corners(BuildLocalHall(h).still, [&](const Placement &, V3 v) { for (double d : h.doors) closed += std::abs(v.y - d) < h.half - .1 && v.x > -h.depth + 1 && v.z > .6 && v.z < h.high - .05; CHECK(v.x < 2.6 && v.x > -h.depth - 2 && std::abs(v.y) < h.width / 2 + 1.3 && v.z < h.wall * 1.4 + 9, "a hall in world %d reaches %.1f, %.1f, %.1f", world, v.x, v.y, v.z); });
		CHECK(closed == 0, "%d corners stand in the doors of hall %d in world %d", closed, i, world);
	}
	/* Whole bays, hangars and ends. */
	for (int i = piece::LOCAL_HANGAR; i <= piece::LOCAL_LAST; i++) {
		const Shape shape = MakePiece(i);
		const bool hangar = i < piece::LOCAL_BAYS, end = i >= piece::LOCAL_ENDS;
		CHECK(shape.triangles.size() > 500 && shape.triangles.size() < 120000, "%s has %d triangles", PieceAt(i).name.c_str(), static_cast<int>(shape.triangles.size()));
		for (const Triangle &t : shape.triangles) for (const V3 &v : t.p) {
			CHECK(t.paint.rgb.x >= 0 && t.paint.rgb.y >= 0 && t.paint.rgb.z >= 0, "%s has a colour below black", PieceAt(i).name.c_str());
			CHECK(hangar || (end ? v.y < .8 && v.y > -1 : v.x < (v.z < 8 ? 3.6 : 4.8) && v.x > -26 && std::abs(v.y) < 7.1 && v.z < 32), "%s reaches %.1f, %.1f, %.1f", PieceAt(i).name.c_str(), v.x, v.y, v.z);
		}
	}
	/* The depots of before don't change, and only the late ones of steel belong to their region. */
	DepotArt d; d.varied = d.local = true; d.clime = Clime::Cold; d.year = 1930; DepotArt e = d; e.local = false;
	CHECK(BuildDepot(d, {}).still.size() == BuildDepot(e, {}).still.size(), "an old depot changed");
	d.year = e.year = 2010; const auto now = BuildDepot(d, {}).still; CHECK(std::none_of(now.begin(), now.end(), [](const Placement &p) { return p.piece == piece::SHED_WALL || p.piece == piece::DEPOT_STEEL; }), "a late depot has walls of steel in the cold");
}

/** As far as the head turns, nobody looks at a wall that has no inside, and nobody through the floor. The corners of the picture end at `seat.side`: see Driver in rvui/camera.h. */
static void LooksBack(const std::string &name, const Seat &seat, const Frame &at, const std::vector<Placement> &parts, size_t own)
{
	constexpr int ACROSS = 61, HIGH = 25; // From one side to the other, and from 74 degrees down to 70 up.
	struct Ray { V3 to; double far = 1e9; bool hollow = false; };
	std::vector<Ray> rays(ACROSS * HIGH);
	const auto turn = [&](int i) { return seat.side * (i * 2.0 / (ACROSS - 1) - 1); };
	const auto rise = [](int j) { return (j * 6 - 74) * Pi / 180; };
	for (int i = 0; i < ACROSS; i++) for (int j = 0; j < HIGH; j++) rays[static_cast<size_t>(i * HIGH + j)].to = {std::cos(turn(i)) * std::cos(rise(j)), std::sin(turn(i)) * std::cos(rise(j)), std::sin(rise(j))};
	const auto from = [&](V3 p) { const V3 d = p - at.o; return V3{Dot(d, at.x), Dot(d, at.y), Dot(d, at.z)} - seat.eye; };
	const double back = seat.at.x - PlanOf(seat.cab).deep * seat.stretch.x - .2 - seat.eye.x; // Before it stands the cab, and there the body has no walls.
	const auto add = [&](const Placement &p, int piece, bool cab) {
		const V3 k = p.stretch * p.scale;
		for (const Triangle &t : MakePiece(piece).triangles) {
			if (t.paint.surface == Surface::Glass) continue;
			V3 w[3]; for (int i = 0; i < 3; i++) w[i] = from(p.frame.At({t.p[i].x * k.x, t.p[i].y * k.y, t.p[i].z * k.z}));
			const V3 n = Cross(w[1] - w[0], w[2] - w[0]); const double off = Dot(n, w[0]);
			const bool behind = off >= 0;
			if ((behind && (cab || std::min({w[0].x, w[1].x, w[2].x}) > back)) || (piece != p.piece && !behind)) continue;
			/* Only the columns that it can cover. */
			const double m = std::atan2(w[0].y + w[1].y + w[2].y, w[0].x + w[1].x + w[2].x); double lo = 0, hi = 0;
			for (const V3 &q : w) { const double d = std::remainder(std::atan2(q.y, q.x) - m, 2 * Pi); lo = std::min(lo, d); hi = std::max(hi, d); }
			const bool over = hi - lo > 2.5; // Above or below the head.
			for (int i = 0; i < ACROSS; i++) {
				if (const double d = std::remainder(turn(i) - m, 2 * Pi); !over && (d < lo - .001 || d > hi + .001)) continue;
				for (int j = 0; j < HIGH; j++) {
					Ray &r = rays[static_cast<size_t>(i * HIGH + j)];
					const double far = off / Dot(n, r.to);
					if (!(far > .02 && far < r.far) || (behind && r.to.x * far > back)) continue;
					const double a = Dot(Cross(w[0], w[1]), r.to), b = Dot(Cross(w[1], w[2]), r.to), c = Dot(Cross(w[2], w[0]), r.to);
					if ((a >= 0 && b >= 0 && c >= 0) || (a <= 0 && b <= 0 && c <= 0)) { r.far = far; r.hollow = behind; }
				}
			}
		}
	};
	for (size_t i = 0; i < parts.size(); i++) if (const Placement &p = parts[i]; p.piece >= 0) {
		add(p, p.piece, i >= own);
		if (i < own && HoodOf(p.piece) < 0 && p.piece >= piece::DRIVER_HOOD && p.piece < piece::DRIVER_HOOD + piece::DRIVER_HOODS) add(p, BodyOfHood(p.piece), false); // The walls that its hood left out.
	}
	int hollow = 0, holes = 0; double first = Pi;
	for (int i = 0; i < ACROSS; i++) for (int j = 0; j < HIGH; j++) {
		const Ray &r = rays[static_cast<size_t>(i * HIGH + j)];
		if (r.hollow) { hollow++; first = std::min(first, std::abs(turn(i))); }
		holes += j < 4 && r.far > 1e8 && seat.cab != Cab::Brass; // One can lean out of that one.
	}
	CHECK(hollow == 0, "%s: %d places where a wall of its own is missing, from %.0f degrees on. Give it a smaller `side` in SeatOf", name.c_str(), hollow, first * 180 / Pi);
	CHECK(holes == 0, "%s: %d holes in the floor of its cab", name.c_str(), holes);
}

/** In every vehicle the driver sits in the cab, sees the world through the windscreen, and nothing hangs right before the eyes. */
static void Seats()
{
	int cabs = 0, used[static_cast<int>(Cab::End)] = {};
	std::set<int> hoods;
	const auto look = [&](const std::string &name, Seat seat, const Frame &at, std::vector<Placement> parts, double least) {
		if (seat.cab == Cab::None) { CHECK(name.starts_with("car ") || seat.eye.x > .2, "%s has no seat of its own in SeatOf", name.c_str()); return; } // A wagon needs none.
		cabs++; used[static_cast<int>(seat.cab)]++;
		LifeView people; people.eye = at.At(seat.eye); people.far = 200; people.fine = 200; people.soft = false; PoseAboard(parts, 1, cabs, people); // Nobody on board sits before the driver.
		const size_t own = parts.size();
		const std::vector<Placement> before = parts;
		PoseRide(seat, {}, at, parts);
		std::vector<Placement> cab; PoseCab(seat, {}, at, cab);
		CHECK(parts.size() == own + cab.size() && parts.size() > own, "%s: no piece more or less", name.c_str());
		int hood = 0; double close = 1e9;
		for (size_t i = 0; i < own; i++) { if (parts[i].piece >= piece::DRIVER_HOOD && parts[i].piece < piece::GLASS_MAIN) { hood++; hoods.insert(parts[i].piece); CHECK(HoodOf(before[i].piece) == parts[i].piece && BodyOfHood(parts[i].piece) == before[i].piece, "%s: its own hood", name.c_str()); } }
		CHECK(hood >= 1, "%s has a hood", name.c_str());
		/* Rays to the horizon and a little above it, 11 degrees to each side: below lies the hood. */
		const V3 eye = at.At(seat.eye); constexpr int N = 5; V3 ray[N * 3]; bool shut[N * 3] = {};
		for (int i = 0; i < N * 3; i++) ray[i] = at.Way(Norm(V3{1, (i % N - 2) * .1, (i / N) * .05}));
		for (const Placement &p : parts) if (p.piece >= 0) for (const Triangle &t : MakePiece(p.piece).triangles) {
			V3 w[3]; for (int i = 0; i < 3; i++) { const V3 q = t.p[i], k = p.stretch * p.scale; w[i] = p.frame.At({q.x * k.x, q.y * k.y, q.z * k.z}) - eye; }
			const V3 n = Cross(w[1] - w[0], w[2] - w[0]); const double off = -Dot(n, w[0]);
			if (off <= 0) continue; // It shows its back.
			for (const V3 &q : w) close = std::min(close, Len(q));
			for (int i = 0; i < N * 3; i++) if (!shut[i] && Dot(n, ray[i]) < 0) shut[i] = Dot(Cross(w[0], w[1]), ray[i]) <= 0 && Dot(Cross(w[1], w[2]), ray[i]) <= 0 && Dot(Cross(w[2], w[0]), ray[i]) <= 0;
		}
		const int free = static_cast<int>(std::count(std::begin(shut), std::end(shut), false));
		CHECK(free >= least * N * 3, "%s: only %d of %d rays go out of the window", name.c_str(), free, N * 3);
		CHECK(close > .28, "%s: something %.2f m before the eyes", name.c_str(), close);
		LooksBack(name, seat, at, parts, own);
	};
	for (int i = 0; i < static_cast<int>(Road::End); i++) for (int turned = 0; turned < 2; turned++) {
		RoadArt a; a.road = static_cast<Road>(i); a.turned = turned; if (turned && !SeatOf(a.road).both) continue;
		std::vector<V3> holds; for (double b : HoldsOf(a.road)) holds.push_back({40 - b, 7, 2});
		std::vector<Placement> parts; PoseRoad(a, holds, 3, parts); look("road vehicle " + std::to_string(i) + (turned ? " turned" : ""), SeatOf(a.road), SeatFrame(a.road, holds), parts, .6);
	}
	for (int i = 0; i < static_cast<int>(Car::End); i++) for (int way = 0; way < 4; way++) {
		CarArt a; a.car = static_cast<Car>(i); a.toy = way & 1; const bool back = way & 2; const CarSize size = SizeOf(a.car);
		Frame f, b; f.o = {size.pivot, 0, 0}; b.o = {-size.pivot, 0, 0};
		std::vector<Placement> parts; PoseCar(a, f, b, 3, parts);
		Seat seat = SeatOf(a.car); const Frame at = SeatFrame(seat, BodyOf(a, f, b), {back ? -1.0 : 1.0, 0, 0}, size.length);
		if (back) CHECK(at.x.x < -.99 && (seat.cab != Cab::None || at.At(seat.eye).x < -size.length / 2), "car %d: from its other end", i);
		look("car " + std::to_string(i) + (a.toy ? " in the toy world" : "") + (back ? ", backwards" : ""), seat, at, parts, .6);
	}
	for (int i = 0; i < static_cast<int>(Boat::End); i++) { BoatArt a; a.boat = static_cast<Boat>(i); a.fill = 1; std::vector<Placement> parts; PoseBoat(a, {}, parts); look("ship " + std::to_string(i), SeatOf(a.boat), BodyOf(a, {}), parts, .6); }
	for (int i = 0; i < static_cast<int>(Plane::End); i++) { PlaneArt a; a.plane = static_cast<Plane>(i); a.turns = .3; std::vector<Placement> parts; PosePlane(a, {}, parts); look("aircraft " + std::to_string(i), SeatOf(a.plane), {}, parts, a.plane == Plane::Dandelion ? .25 : .5); }
	/* A model of an add-on: as many pieces more as the cab has, nothing of the model around the driver, and the cab right behind its front. */
	for (const Seat &like : {SeatOf(Road::Ladybird), SeatOf(Road::Firefly), SeatOf(Car::Badger), SeatOf(Car::Breeze), SeatOf(Boat::Narwhal), SeatOf(Plane::Curlew)}) {
		const Seat seat = PlainSeat(like, 9);
		CHECK(seat.cab == like.cab && seat.at.x > 8.5 && seat.at.x < 9 && std::abs(seat.eye.x - seat.at.x - like.eye.x + like.at.x) < 1e-9, "a plain cab stands at the front");
		std::vector<Placement> parts(3, Placement{piece::COUNT + 2, {}, 1, {}, {1, 1, 1}}), cab;
		PoseRide(seat, {}, {}, parts); PoseCab(seat, {}, {}, cab);
		CHECK(parts.size() == 3 + cab.size() && parts[0].piece == -1 && parts[2].piece == -1, "the model of an add-on is hidden");
	}
	CHECK(PlainSeat(SeatOf(Car::End), 9).cab == Cab::None && PlainSeat(SeatOf(Car::End), 9).eye.x > 9, "without a cab one looks from before the front");
	/* When one wing of an aircraft goes up, so does that side of the little wings in its instrument. */
	for (double lean : {-.3, 0.0, .3}) {
		const Frame body = Frame{}.Rolled(lean); std::vector<Placement> cab; PoseCab(SeatOf(Plane::Curlew), {}, body, cab);
		int wings = 0;
		for (const Placement &p : cab) if (p.piece == piece::CAB_NEEDLE && p.tint.x > .8 && p.tint.y > .5) {
			const V3 way = p.frame.y; const double side = Dot(way, body.y), up = Dot(way, body.z); wings++;
			CHECK(std::abs(std::abs(side) - std::cos(lean)) < .01 && (std::abs(lean) < .01 || (side * up > 0) == (lean > 0)), "a wing in the instrument: %.2f to the side and %.2f up, with a lean of %.1f", side, up, lean);
		}
		CHECK(wings == 4, "two instruments with two wings each, not %d needles", wings);
	}
	/* Wipers: still when it is dry, one stroke and a rest in drizzle, without a rest in heavy rain, and back at their place afterwards. */
	const auto strokes = [](double wet) { Wipers w; int n = 0; double was = 0; for (int i = 0; i < 3600; i++) { const double is = w.Step(1 / 60.0, i < 3000 ? wet : 0); CHECK(is >= 0 && is <= 1 && std::abs(is - was) < .07, "wipers jump from %f to %f", was, is); n += was < .5 && is >= .5; was = is; } CHECK(was == 0, "wipers end at their place"); return n; };
	CHECK(strokes(0) == 0, "no wipers in the sun");
	CHECK(strokes(.1) > 8 && strokes(.1) < 20 && strokes(1) > 45, "wipers: %d and %d strokes in 50 seconds", strokes(.1), strokes(1));
	for (int i = 1; i < static_cast<int>(Cab::End); i++) { const Cab cab = static_cast<Cab>(i); CHECK(HeardIn(cab, true).cut >= HeardIn(cab, false).cut && HeardIn(cab, true).loud >= HeardIn(cab, false).loud, "the own engine is the clearest in cab %d", i); }
	CHECK(hoods.size() == piece::DRIVER_HOODS, "%zu of %d hoods are used", hoods.size(), static_cast<int>(piece::DRIVER_HOODS));
	for (int i = 1; i < static_cast<int>(Cab::End); i++) CHECK(used[i] > 0, "nobody uses cab %d", i);
	std::printf("%d views from a driver's place\n", cabs);
}

/** As many people on board as there are, and everybody at a place of the model. */
static void Boards()
{
	size_t all = 0;
	for (const auto &[body, places] : FindBoards()) {
		const std::vector<BoardPlace> &is = BoardOf(body);
		bool same = is.size() == places.size();
		for (size_t i = 0; same && i < is.size(); i++) same = Len(is[i].at.o - places[i].at.o) < .02 && Dot(is[i].at.x, places[i].at.x) > .999 && std::abs(is[i].high - places[i].high) < .01;
		CHECK(same, "%s has changed since its places for people were found: run rvart_bake_board Art/src/board_data.cpp", PieceAt(body).name.c_str());
		all += places.size();
	}
	LifeView v; v.soft = false; v.fine = 1e6;
	const auto count = [&](int body, double fill, double side, double far, uint64_t seed) {
		std::vector<Placement> parts{{body, {}, 1, {}, {1, 1, 1}}}; v.far = far; v.eye = {-4, side * 40, 2}; PoseAboard(parts, fill, seed, v); return static_cast<int>(parts.size()) - 1;
	};
	for (int body : {piece::CRICKET, piece::DUCKLING, piece::PUFFIN, piece::BREEZE, piece::LADYBIRD}) for (uint64_t seed = 1; seed < 9; seed++) {
		CHECK(count(body, 0, 1, 15, seed) == 0, "nobody in an empty vehicle");
		const int places = static_cast<int>(BoardOf(body).size());
		int was = 0;
		/* Without moving people each one is one piece. At 40 m with 30 one sees the windows of one side, and the two sides together are all. */
		for (double fill : {.01, .3, .5, 1.0}) {
			int open = 0; for (const BoardPlace &p : BoardOf(body)) open += p.high <= 0;
			if (open == 0) { const int n = count(body, fill, 1, 30, seed) + count(body, fill, -1, 30, seed); CHECK(n == static_cast<int>(std::ceil(fill * places - 1e-6)) && n > was, "%d of %d places are taken at %.2f", n, places, fill); was = n; }
			else if (open == places) { const int n = count(body, fill, 1, 15, seed); CHECK(n == static_cast<int>(std::ceil(fill * places - 1e-6)) && n > was, "%d of %d seats are taken at %.2f", n, places, fill); was = n; }
		}
	}
	CHECK(count(piece::BREEZE, 1, 1, 10, 3) == 0, "nobody is seen behind windows from far away");
	std::printf("%zu places for people on board\n", all);
}

/** A cart fits into each coach house and garage, nothing stands over the plot of the neighbour, and no grass comes through the floor. */
static void Coaches()
{
	for (int i = piece::COACH_HOUSE; i < piece::COACH_WAY; i++) {
		double wide = 0, back = 0, front = 0; int inside = 0;
		for (const Triangle &t : MakePiece(i).triangles) {
			V3 low = t.p[0], high = low;
			for (const V3 &q : t.p) { wide = std::max(wide, std::abs(q.y)); back = std::min(back, q.x); front = std::max(front, q.x); low = {std::min(low.x, q.x), std::min(low.y, q.y), std::min(low.z, q.z)}; high = {std::max(high.x, q.x), std::max(high.y, q.y), std::max(high.z, q.z)}; }
			inside += high.x > -7.4 && low.x < 3 && high.y > -1.4 && low.y < 1.4 && high.z > .02 && low.z < COACH_HIGH - .06;
		}
		CHECK(inside == 0, "%s: %d triangles are in the way of a cart", PieceAt(i).name.c_str(), inside);
		CHECK(wide < COACH_WIDE / 2 + .52 && back > -COACH_DEEP - .5 && front < .75, "%s is %.2f m to a side, %.2f back and %.2f to the street", PieceAt(i).name.c_str(), wide, back, front);
	}
	for (double rise : {-.2, 0.0, .1, .25}) for (int year : {1880, 1960}) for (Clime clime : {Clime::Mild, Clime::Cold, Clime::Hot, Clime::Toy}) {
		CoachArt a; a.door = Frame{}.Moved({0, 0, 5}); a.start = {6, 0, 5.1}; a.year = year; a.clime = clime; a.seed = year;
		a.ground = [rise](double x, double) { return 5 + (x < 4 ? rise : rise / 2); };
		const std::vector<Placement> all = BuildCoach(a);
		CHECK(all.size() > 3 && all[0].piece >= (year < COACH_GARAGE ? piece::COACH_HOUSE : piece::GARAGE) && all[0].frame.o.z > 5 + rise, "a coach house of %d", year);
		for (const Placement &p : all) CHECK(p.frame.o.z >= 5.02 && (rise < 0 || p.frame.o.z > 5 + rise / 2), "the floor and the way lie on the land");
	}
}

/** The second colour of a company. */
static void TwoColours()
{
	for (int i = 0; i <= 20; i++) {
		const V3 a{i / 20.0, 1 - i / 20.0, 0}, b{1, i / 20.0, .5}, t = BothPaints(a, b), one = FirstOf(t), two = SecondOf(t);
		const V3 f{static_cast<float>(t.x), static_cast<float>(t.y), static_cast<float>(t.z)}; // As the graphics card gets it.
		CHECK(Len(one - a) < 1e-9 && Len(two - b) < .008 && Len(FirstOf(f) - a) < 1e-4 && Len(SecondOf(f) - two) < 1e-9, "two colours in one");
		CHECK(Len(FirstOf(a) - a) < 1e-12 && Len(SecondOf(a) - V3{1, 1, 1}) < 1e-12, "one colour stays one");
	}
	int seen = 0;
	for (int i = 0; i < static_cast<int>(Road::End); i++) {
		RoadArt r; r.road = static_cast<Road>(i);
		std::vector<V3> holds; for (const double b : HoldsOf(r.road)) holds.push_back({-b, 0, 0});
		std::vector<Placement> all; PoseRoad(r, holds, 0, all);
		bool has = false;
		for (const Placement &p : all) if (p.piece >= 0) for (const Triangle &t : MakePiece(p.piece).triangles) { CHECK(!(t.paint.second && t.paint.tinted), "one place has one of both colours"); has |= t.paint.second; }
		seen += has;
	}
	CHECK(seen == static_cast<int>(Road::End), "every road vehicle has a place for the second colour");
}

int main()
{
	Seats(); Boards(); Coaches();
	TwoColours();
	Lanes();
	LocalHalls();
	LocalBuildings();
	Callers();
	Choices();
	Shores();
	Builds();
	GreatWorks();
	Fences();
	Nooks();
	Verges();
	Ditches();
	TrackSides();
	Carts();
	StreetWorlds();
	StreetLamps();
	Boarding();
	Thatched();
	Greens();
	Slopes();
	FarTowns();
	South();
	Yards();
	Pieces();
	NoDoubles();
	Rules();
	Street();
	Platforms();
	Trees();
	LightTrees(); CalmTrees();
	Seasons();
	AgainstWalls();
	Industries();
	GrowingWorks();
	Trains();
	Ways();
	Leaves();
	Landmarks();
	Life();
	PlaceFolk();
	Footsteps();
	SoftPeople();
	Crowds(); Errands();
	Forwards();
	Animals();
	Walls(); Heads(); Troubles(); Places(); Nights(); Faces(); Panels(); Icons(); Stations();
	Lays();
	Canals();
	Boats();
	Docks();
	Rigs();
	Planes();
	Airports();
	Line();
	Towns();
	Roads();
	Roadside();
	std::printf(failed == 0 ? "All good\n" : "%d checks failed\n", failed);
	return failed != 0;
}
