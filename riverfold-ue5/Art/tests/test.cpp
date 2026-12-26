// Riverfold: checks the pieces and the rules that place them.
#include "rvart/street.h"
#include <algorithm>
#include <array>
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
	size_t all = 0;
	for (int i = 0; i < piece::COUNT; i++) {
		const Shape s = MakePiece(i);
		const std::string name = PieceAt(i).name;
		CHECK(names.insert(name).second, "%s is there twice", name.c_str());
		CHECK(s.triangles.size() > 20 && s.triangles.size() < 260000, "%s has %zu triangles", name.c_str(), s.triangles.size());
		int bad = 0, away = 0, colour = 0;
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
			colour += c.x < 0 || c.y < 0 || c.z < 0 || c.x > 1.35 || c.y > 1.35 || c.z > 1.35;
		}
		CHECK(bad == 0, "%s has %d corners that are not sound", name.c_str(), bad);
		CHECK(away == 0, "%s has %d corners that are lit from the wrong side", name.c_str(), away);
		CHECK(colour == 0, "%s has %d wrong colours", name.c_str(), colour);
		CHECK(high.z - low.z < 16 && high.x - low.x < 16, "%s is too large", name.c_str());
		std::printf("%-24s %7zu triangles\n", name.c_str(), s.triangles.size());
		sizes.push_back(s.triangles.size());
		all += s.triangles.size();
	}
	std::printf("All %d pieces: %zu triangles\n", static_cast<int>(piece::COUNT), all);
}

/** Two faces in one place that look the same way flicker, or show the wrong one. */
static void NoDoubles()
{
	for (int i = 0; i < piece::OAK; i++) {
		if (PieceAt(i).leaves) continue;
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
				openings += p.piece >= piece::WINDOW && p.piece < piece::DOOR + DOORS;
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
	CHECK(looks.size() == BODIES * 60, "only %zu different houses of %d", looks.size(), BODIES * 60);
}

static void Street()
{
	size_t triangles = 0, parts = 0;
	const std::vector<Placement> all = SampleStreet(10, 7);
	for (const Placement &p : all) { triangles += sizes[p.piece]; parts++; }
	std::printf("Street of 20 houses: %zu instances, %zu triangles when all are drawn in full\n", parts, triangles);
	CHECK(parts > 400, "the street is empty");
}

int main()
{
	Pieces();
	NoDoubles();
	Rules();
	Street();
	std::printf(failed == 0 ? "All good\n" : "%d checks failed\n", failed);
	return failed != 0;
}
