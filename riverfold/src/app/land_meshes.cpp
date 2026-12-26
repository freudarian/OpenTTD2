/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file land_meshes.cpp Models of strange visitors, and of land that companies own. */

#include "meshes.h"

#include "mesh_tools.h"

#include <cmath>

namespace rf {

/** Round body along z: a ring for each distance and radius. */
static void AddHull(MeshData &m, const std::vector<std::pair<double, double>> &rings, Colour colour, Vec3 at = {}, double flat = 1, int sides = 16)
{
	for (size_t i = 0; i + 1 < rings.size(); i++) {
		for (int k = 0; k < sides; k++) {
			auto point = [&](size_t ring, int side) {
				const double a = 2 * PI * side / sides;
				return at + Vec3{std::cos(a) * rings[ring].second, std::sin(a) * rings[ring].second * flat, rings[ring].first};
			};
			const double middle = 2 * PI * (k + 0.5) / sides;
			const double slope = (rings[i].second - rings[i + 1].second) / std::max(0.01, std::abs(rings[i + 1].first - rings[i].first)) * (rings[i + 1].first > rings[i].first ? 1 : -1);
			m.AddQuad(point(i, k), point(i, k + 1), point(i + 1, k + 1), point(i + 1, k), Normalise(Vec3{std::cos(middle), std::sin(middle), slope}), colour);
		}
	}
}

/** Disc around y, with a ring for each height and radius. */
static void AddDisc(MeshData &m, const std::vector<std::pair<double, double>> &rings, Colour colour, int sides = 24)
{
	for (size_t i = 0; i + 1 < rings.size(); i++) {
		for (int k = 0; k < sides; k++) {
			auto point = [&](size_t ring, int side) {
				const double a = 2 * PI * side / sides;
				return Vec3{std::cos(a) * rings[ring].second, rings[ring].first, std::sin(a) * rings[ring].second};
			};
			const double middle = 2 * PI * (k + 0.5) / sides, rise = rings[i + 1].first - rings[i].first, out = rings[i + 1].second - rings[i].second;
			m.AddQuad(point(i, k), point(i, k + 1), point(i + 1, k + 1), point(i + 1, k), Normalise(Vec3{std::cos(middle) * rise, -out, std::sin(middle) * rise}), colour);
		}
	}
}

MeshData BuildVisitor(VisitorKind kind)
{
	MeshData m;
	const Colour silver{0.42f, 0.44f, 0.46f}, dark{0.05f, 0.06f, 0.07f}, glass{0.03f, 0.10f, 0.14f};
	switch (kind) {
		case VisitorKind::Airship: {
			AddHull(m, {{-32, 0.4}, {-28, 3.2}, {-18, 6.2}, {-4, 7.6}, {12, 7.2}, {24, 5}, {30, 2.4}, {32, 0.2}}, {0.62f, 0.56f, 0.42f}, {0, 8, 0}, 1, 20);
			AddHull(m, {{-4, 7.75}, {2, 7.72}}, {0.45f, 0.06f, 0.04f}, {0, 8, 0}, 1, 20);
			for (double angle : {0.0, PI / 2, PI, 3 * PI / 2}) {
				const Vec3 out{std::cos(angle), std::sin(angle), 0}, side{-out.y, out.x, 0};
				const Vec3 a = Vec3{0, 8, -30} + out * 1.5, b = Vec3{0, 8, -20} + out * 5, c = Vec3{0, 8, -25} + out * 9.5, d = Vec3{0, 8, -32} + out * 9.5;
				for (double s : {-1.0, 1.0}) m.AddQuad(a + side * (0.15 * s), b + side * (0.15 * s), c + side * (0.15 * s), d + side * (0.15 * s), side * s, {0.45f, 0.06f, 0.04f});
			}
			AddBox(m, {}, {-1.3, -1.6, -4}, {1.3, 0.8, 6}, {0.20f, 0.13f, 0.08f});
			AddBox(m, {}, {-1.35, -0.5, -3.4}, {1.35, 0.3, 6.1}, glass);
			for (double x : {-4.2, 4.2}) {
				AddHull(m, {{-6, 0.3}, {-5, 0.8}, {-2, 0.8}, {-1.5, 0.2}}, dark, {x, 1.4, 0}, 1, 10);
				m.AddBeam({x, 1.4, -4}, {0, 2.2, -4}, 0.2, 0.2, dark);
			}
			break;
		}
		case VisitorKind::SmallUfo: case VisitorKind::BigUfo: {
			AddDisc(m, {{0.2, 0.1}, {0.2, 3}, {1.2, 7}, {1.6, 7.4}, {2.0, 7}, {3.0, 3.4}}, silver);
			AddDisc(m, {{3.0, 3.4}, {4.3, 2.8}, {5.2, 1.6}, {5.5, 0.05}}, {0.05f, 0.24f, 0.20f});
			for (int i = 0; i < 10; i++) {
				const double a = 2 * PI * i / 10;
				AddLeaves(m, {std::cos(a) * 7.2, 1.6, std::sin(a) * 7.2}, {0.4, 0.4, 0.4}, i % 2 == 0 ? Colour{1, 0.75f, 0.1f} : Colour{0.9f, 0.1f, 0.08f}, 1, 5);
			}
			if (kind == VisitorKind::BigUfo) {
				MeshData big;
				Frame f;
				f.right = f.right * 2.3;
				f.up = f.up * 2.3;
				f.forward = f.forward * 2.3;
				big.Append(m, f);
				return big;
			}
			break;
		}
		case VisitorKind::Jet: case VisitorKind::UfoHunter: {
			const Colour paint = kind == VisitorKind::Jet ? Colour{0.12f, 0.14f, 0.12f} : Colour{0.17f, 0.20f, 0.23f};
			AddHull(m, {{-8, 0.7}, {-5, 1.0}, {2, 1.0}, {6, 0.6}, {9, 0.05}}, paint, {}, 1, 12);
			AddHull(m, {{1.5, 0.1}, {2.5, 0.55}, {4.5, 0.5}, {6, 0.05}}, glass, {0, 0.75, 0}, 1, 10);
			for (double s : {-1.0, 1.0}) {
				for (double up : {-1.0, 1.0}) {
					const Vec3 lift{0, 0.06 * up, 0}, n{0, up, 0};
					m.AddQuad(Vec3{s * 0.8, 0, 2.5} + lift, Vec3{s * 6.4, 0, -4} + lift, Vec3{s * 6.4, 0, -5.4} + lift, Vec3{s * 0.8, 0, -4.6} + lift, n, paint * 1.15f);
					m.AddQuad(Vec3{s * 0.6, 0.1, -5.4} + lift, Vec3{s * 2.9, 0.1, -7.6} + lift, Vec3{s * 2.9, 0.1, -8.6} + lift, Vec3{s * 0.6, 0.1, -7.8} + lift, n, paint * 1.15f);
				}
				m.AddQuad({s * 0.06, 0.8, -4.8}, {s * 0.06, 3.2, -7.4}, {s * 0.06, 3.2, -8.6}, {s * 0.06, 0.7, -8}, {s, 0, 0}, paint * 1.15f);
			}
			AddHull(m, {{-8.05, 0.1}, {-8, 0.6}}, {0.9f, 0.35f, 0.08f}, {}, 1, 12);
			break;
		}
		case VisitorKind::Helicopter: {
			const Colour paint{0.10f, 0.14f, 0.07f};
			AddHull(m, {{-3, 0.5}, {-2, 1.3}, {1.6, 1.4}, {3, 0.9}, {3.6, 0.1}}, paint, {}, 1.05, 12);
			AddHull(m, {{1.2, 0.9}, {2, 1.15}, {3.2, 0.7}, {3.6, 0.1}}, glass, {0, 0.35, 0.12}, 1, 12);
			AddHull(m, {{-10, 0.18}, {-2.6, 0.55}}, paint, {0, 0.5, 0}, 1, 8);
			AddBox(m, {}, {-0.08, 0.4, -10.6}, {0.08, 2.4, -9.4}, paint);
			AddBox(m, {}, {-0.2, 1.2, -0.3}, {0.2, 2.1, 0.3}, dark);
			for (double s : {-1.0, 1.0}) {
				m.AddBeam({s * 1.3, -1.9, -2.4}, {s * 1.3, -1.9, 2.6}, 0.14, 0.14, dark);
				for (double z : {-1.4, 1.4}) m.AddBeam({s * 0.8, -1, z}, {s * 1.3, -1.9, z}, 0.1, 0.1, dark);
			}
			break;
		}
		case VisitorKind::SmallSubmarine: case VisitorKind::BigSubmarine: {
			const double size = kind == VisitorKind::BigSubmarine ? 1.7 : 1;
			const Colour paint = kind == VisitorKind::BigSubmarine ? Colour{0.035f, 0.045f, 0.05f} : Colour{0.30f, 0.26f, 0.05f};
			AddHull(m, {{-17 * size, 0.2}, {-13 * size, 1.5 * size}, {-5 * size, 2.1 * size}, {9 * size, 2.1 * size}, {14 * size, 1.4 * size}, {16 * size, 0.1}}, paint, {0, -0.6 * size, 0}, 1, 14);
			AddBox(m, {}, {-0.7 * size, 1 * size, -1 * size}, {0.7 * size, 3.4 * size, 3 * size}, paint * 1.2f);
			AddCylinder(m, {0, 3.3 * size, 1.5 * size}, {0, 5.2 * size, 1.5 * size}, 0.1, 0.1, 6, dark);
			break;
		}
		default: break;
	}
	return m;
}

MeshData BuildRotor()
{
	MeshData m;
	for (int i = 0; i < 4; i++) {
		const double a = PI / 2 * i;
		m.AddBeam({0, 2.15, 0}, {std::cos(a) * 6.5, 2.05, std::sin(a) * 6.5}, 0.3, 0.05, {0.04f, 0.04f, 0.045f});
	}
	return m;
}

MeshData BuildFlames()
{
	MeshData m;
	for (int i = 0; i < 9; i++) {
		const double a = i * 2.4, r = 1.6 * std::sqrt(i), tall = 3.2 + 3 * Hash01(i, 4);
		const Vec3 at{std::cos(a) * r, 0, std::sin(a) * r};
		AddCylinder(m, at, at + Vec3{0, tall, 0}, 1.3, 0.02, 6, {1, 0.30f, 0.03f, 0.75f}, false);
		AddCylinder(m, at, at + Vec3{0, tall * 0.55, 0}, 0.7, 0.02, 6, {1, 0.75f, 0.15f, 0.9f}, false);
	}
	return m;
}

MeshData BuildPlots(const World &world, Vec2 around, double reach)
{
	MeshData m;
	constexpr double SIZE = rules::PLOT_SIZE;
	const std::map<PlotKey, CompanyID> &plots = world.Plots();
	auto stand = [&](Vec2 p) { return Vec3{p.x, world.Ground().HeightAt(p), p.z}; };
	for (const auto &[key, owner] : plots) {
		const Vec2 low{key.first * SIZE, key.second * SIZE}, middle = low + Vec2{SIZE / 2, SIZE / 2};
		if (Distance(middle, around) > reach) continue;
		const Colour paint = CompanyPaint(world.GetCompany(owner).colour), wood{0.30f, 0.25f, 0.18f};
		/* A fence around all that belongs together. */
		const std::array<std::pair<PlotKey, std::array<Vec2, 2>>, 4> sides{{
			{{key.first, key.second - 1}, {low, low + Vec2{SIZE, 0}}}, {{key.first + 1, key.second}, {low + Vec2{SIZE, 0}, low + Vec2{SIZE, SIZE}}},
			{{key.first, key.second + 1}, {low + Vec2{SIZE, SIZE}, low + Vec2{0, SIZE}}}, {{key.first - 1, key.second}, {low + Vec2{0, SIZE}, low}},
		}};
		for (const auto &[next, ends] : sides) {
			const auto other = plots.find(next);
			if (other != plots.end() && other->second == owner) continue;
			for (int i = 0; i < 4; i++) {
				const Vec3 a = stand(ends[0] + (ends[1] - ends[0]) * (i / 4.0)), b = stand(ends[0] + (ends[1] - ends[0]) * ((i + 1) / 4.0));
				m.AddBeam(a - Vec3{0, 0.4, 0}, a + Vec3{0, 1.1, 0}, 0.14, 0.14, wood);
				m.AddBeam(a + Vec3{0, 0.95, 0}, b + Vec3{0, 0.95, 0}, 0.05, 0.14, paint);
			}
		}
		/* One board for each four plots. */
		if ((key.first & 1) != 0 || (key.second & 1) != 0) {
			const auto first = plots.find({key.first & ~1, key.second & ~1});
			if (first != plots.end() && first->second == owner) continue;
		}
		const Frame f = Frame::Upright(stand(middle), 0.6);
		for (double x : {-0.8, 0.8}) AddBox(m, f, {x - 0.06, -0.5, -0.06}, {x + 0.06, 2.1, 0.06}, wood);
		AddBox(m, f, {-1.1, 1.0, -0.12}, {1.1, 2.0, -0.05}, {0.62f, 0.60f, 0.52f});
		AddBox(m, f, {-1.1, 1.75, -0.14}, {1.1, 2.0, -0.04}, paint);
	}
	return m;
}

} // namespace rf
