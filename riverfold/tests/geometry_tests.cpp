/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file geometry_tests.cpp Tests of the track shape, ground and income independent parts. */

#include "test.h"

#include "sim/alignment.h"
#include "sim/terrain.h"

using namespace rf;

static Vec2 Turn(double degrees) { return FromHeading(degrees * PI / 180); }

/** S-curve with an approach at 17 degrees. */
static std::vector<ControlPoint> SCurve()
{
	const Vec2 a{300, 400};
	const Vec2 b = a + Turn(17) * 260;
	const Vec2 c = b + Turn(62) * 420;
	const Vec2 d = c + Turn(-8) * 300;
	return {{a, 20}, {b, 21}, {c, 29}, {d, 27}};
}

TEST(geometry, SeventeenDegreeApproach)
{
	const Alignment a(SCurve());
	REQUIRE(a.IsValid());
	CHECK_NEAR(a.AtStation(0).heading, 17 * PI / 180, 1e-12);
	CHECK_NEAR(a.AtStation(50).pos.x, 300 + 50 * std::cos(17 * PI / 180), 1e-9);
	CHECK_NEAR(a.AtStation(50).pos.z, 400 + 50 * std::sin(17 * PI / 180), 1e-9);
	/* The far end is hit exactly, after integrating through two bends. */
	const TrackPose end = a.AtStation(a.HorizontalLength());
	CHECK_NEAR(end.pos.x, SCurve().back().pos.x, 1e-5);
	CHECK_NEAR(end.pos.z, SCurve().back().pos.z, 1e-5);
	CHECK_NEAR(end.heading, -8 * PI / 180, 1e-9);
	CHECK_NEAR(end.pos.y, 27, 1e-9);
}

TEST(geometry, SmoothEverywhere)
{
	for (double sign : {1.0, -1.0}) {
		std::vector<ControlPoint> points = SCurve();
		for (ControlPoint &p : points) p.pos.z *= sign;
		const Alignment a(points);
		const double h = 0.01;
		double worst_step = 0, worst_heading = 0, worst_curvature = 0, worst_grade = 0;
		for (double s = 0; s + h <= a.HorizontalLength(); s += h) {
			const TrackPose p = a.AtStation(s), q = a.AtStation(s + h);
			const Vec2 d = q.pos.Flat() - p.pos.Flat();
			worst_step = std::max(worst_step, std::abs(Length(d) - h));
			/* The stated heading is the real direction of the line. */
			worst_heading = std::max(worst_heading, std::abs(WrapAngle(std::atan2(d.z, d.x) - (p.heading + q.heading) / 2)));
			worst_curvature = std::max(worst_curvature, std::abs(WrapAngle(q.heading - p.heading) / h - (p.curvature + q.curvature) / 2));
			worst_grade = std::max(worst_grade, std::abs((q.pos.y - p.pos.y) / h - (p.grade + q.grade) / 2));
		}
		CHECK(worst_step < 1e-7);
		CHECK(worst_heading < 1e-4);
		CHECK(worst_curvature < 1e-4);
		CHECK(worst_grade < 1e-4);
	}
}

TEST(geometry, RadiusIsExact)
{
	std::vector<ControlPoint> points = SCurve();
	points[1].radius = 150;
	points[2].radius = 220;
	const Alignment a(points);
	CHECK_NEAR(a.TightestRadius(), 150, 1e-9);
	CHECK(!a.Overlaps());
	/* Fit a circle through three points of the first arc. */
	const double mid = a.Corners()[1].station;
	const Vec2 p = a.AtStation(mid - 8).pos.Flat(), q = a.AtStation(mid).pos.Flat(), r = a.AtStation(mid + 8).pos.Flat();
	const double area = std::abs(Cross(q - p, r - p)) / 2;
	CHECK_NEAR(Distance(p, q) * Distance(q, r) * Distance(p, r) / (4 * area), 150, 1e-6);
	points[1].radius = 5000;
	CHECK(Alignment(points).Overlaps());
}

TEST(geometry, DistanceIsMeasuredAlongTheRail)
{
	const Alignment a(SCurve());
	double measured = 0;
	Vec3 last = a.AtStation(0).pos;
	for (double s = 0.05; s <= a.HorizontalLength(); s += 0.05) {
		const Vec3 now = a.AtStation(s).pos;
		measured += Distance(last, now);
		last = now;
	}
	measured += Distance(last, a.AtStation(a.HorizontalLength()).pos);
	CHECK_NEAR(a.Length(), measured, 1e-3);
	CHECK(a.Length() > a.HorizontalLength());
	for (double d = 0; d < a.Length(); d += 13.7) CHECK_NEAR(a.DistanceFromStation(a.StationFromDistance(d)), d, 1e-9);
}

TEST(geometry, JoinsTheGradeOfAnExistingTrack)
{
	const Alignment a({{{0, 0}, 10}, {{400, 0}, 14}}, 0.02, -0.01);
	CHECK_NEAR(a.AtStation(0).grade, 0.02, 1e-12);
	CHECK_NEAR(a.AtStation(a.HorizontalLength()).grade, -0.01, 1e-12);
	CHECK_NEAR(a.AtStation(0).pos.y, 10, 1e-12);
	CHECK_NEAR(a.AtStation(400).pos.y, 14, 1e-9);
}

TEST(geometry, GroundMatchesItsTriangles)
{
	Terrain t;
	t.SetRaw(Terrain::Index(10, 10), 1000);
	t.SetRaw(Terrain::Index(11, 11), 3000);
	CHECK_NEAR(t.HeightAt({20, 20}), 1, 1e-12);
	CHECK_NEAR(t.HeightAt({21, 21}), 2, 1e-12); // Halfway the shared diagonal.
	CHECK_NEAR(t.HeightAt({21, 20}), 0.5, 1e-12);
}

TEST(geometry, SharedChunkBorder)
{
	Terrain t;
	const int border = Terrain::CHUNK_CELLS;
	t.SetRaw(Terrain::Index(border, 5), 1000);
	CHECK(t.ChunkRevision(0, 0) == 2);
	CHECK(t.ChunkRevision(1, 0) == 2);
	CHECK(t.ChunkRevision(2, 0) == 1);
	t.SetRaw(Terrain::Index(border + 20, 5), 1000);
	CHECK(t.ChunkRevision(0, 0) == 2);
	CHECK(t.ChunkRevision(1, 0) == 3);
}

TEST(geometry, AnglesMatchTheSystem)
{
	double worst = 0;
	for (int i = -40000; i <= 40000; i++) {
		const double a = i * 0.00037;
		worst = std::max({worst, std::abs(Sin(a) - std::sin(a)), std::abs(Cos(a) - std::cos(a))});
		const double x = std::cos(a) * (1 + (i & 7)), y = std::sin(a) * (1 + (i & 7));
		worst = std::max(worst, std::abs(WrapAngle(Atan2(y, x) - std::atan2(y, x))));
	}
	std::printf("    largest difference %.2g\n", worst);
	CHECK(worst < 2e-15);
	CHECK(Atan2(0, 0) == 0);
	CHECK(Atan2(0, -1) == PI);
}
