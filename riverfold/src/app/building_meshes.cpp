/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file building_meshes.cpp Models of industries, headquarters and landmarks. */

#include "mesh_tools.h"

namespace rf {

/** Tower of steel beams that gets narrower. */
static void AddLattice(MeshData &mesh, Vec3 foot, double half, double top_half, double height, int panels, double beam, Colour colour)
{
	auto corner = [&](int k, double t) {
		const double r = half + (top_half - half) * t;
		return foot + Vec3{(k == 0 || k == 3 ? -1 : 1) * r, height * t, (k < 2 ? -1 : 1) * r};
	};
	for (int k = 0; k < 4; k++) {
		mesh.AddBeam(corner(k, 0), corner(k, 1), beam, beam, colour);
		for (int i = 0; i < panels; i++) {
			const double t0 = static_cast<double>(i) / panels, t1 = static_cast<double>(i + 1) / panels;
			mesh.AddBeam(corner(k, t1), corner((k + 1) % 4, t1), beam * 0.7, beam * 0.7, colour);
			mesh.AddBeam(corner(i % 2 == 0 ? k : (k + 1) % 4, t0), corner(i % 2 == 0 ? (k + 1) % 4 : k, t1), beam * 0.6, beam * 0.6, colour);
		}
	}
}

/** Wheel with spokes that stands upright, with its axle along x. */
static void AddWheel(MeshData &mesh, Vec3 centre, double radius, Colour colour)
{
	constexpr int SIDES = 18;
	for (int i = 0; i < SIDES; i++) {
		const double a = 2 * PI * i / SIDES, b = 2 * PI * (i + 1) / SIDES;
		const Vec3 p = centre + Vec3{0, std::cos(a) * radius, std::sin(a) * radius}, q = centre + Vec3{0, std::cos(b) * radius, std::sin(b) * radius};
		mesh.AddBeam(p, q, 0.25, 0.25, colour);
		if (i % 3 == 0) mesh.AddBeam(centre, p, 0.1, 0.1, colour);
	}
}

/** Heap with an uneven surface. */
static void AddHeap(MeshData &mesh, double hx, double hz, double height, Colour colour, uint32_t seed)
{
	constexpr int N = 14;
	auto point = [&](int i, int j) {
		const double u = 2.0 * i / N - 1, v = 2.0 * j / N - 1;
		const double r = std::min(1.0, std::sqrt(u * u * u * u + v * v * v * v + u * u * v * v));
		const double bump = 0.8 + 0.4 * ValueNoise({u * 2.5 + seed * 3.1 + 30, v * 2.5 + 30}, seed);
		return Vec3{u * hx, (1 - r) * height * bump * 1.2 - 0.4, v * hz};
	};
	const uint32_t first = static_cast<uint32_t>(mesh.vertices.size());
	for (int j = 0; j <= N; j++) {
		for (int i = 0; i <= N; i++) {
			const Vec3 dx = point(std::min(N, i + 1), j) - point(std::max(0, i - 1), j), dz = point(i, std::min(N, j + 1)) - point(i, std::max(0, j - 1));
			mesh.AddVertex(point(i, j), Normalise(Cross(dz, dx)), colour * static_cast<float>(0.8 + 0.4 * Hash01(static_cast<uint32_t>(j * N + i), seed)));
		}
	}
	for (uint32_t j = 0; j < N; j++) {
		for (uint32_t i = 0; i < N; i++) {
			const uint32_t v = first + j * (N + 1) + i;
			mesh.AddTriangle(v, v + 1, v + N + 2);
			mesh.AddTriangle(v, v + N + 2, v + N + 1);
		}
	}
}

void AddIndustryBuilding(BuildingModel &m, const Building &b, uint32_t variant)
{
	const Frame f;
	const double hx = b.half_size.z, hz = b.half_size.x, h = b.height;
	const Colour brick{0.37f, 0.20f, 0.135f}, steel{0.33f, 0.35f, 0.36f}, rust{0.27f, 0.115f, 0.055f}, concrete{0.42f, 0.41f, 0.385f}, dark{0.045f, 0.05f, 0.055f}, wood{0.22f, 0.15f, 0.09f}, white{0.62f, 0.61f, 0.57f}, slate{0.085f, 0.095f, 0.11f}, copper{0.17f, 0.36f, 0.30f};

	switch (b.kind) {
		case BuildingKind::Hall: {
			/* Saw-tooth roof with glass on the steep sides. */
			AddBox(m.walls, f, {-hx, -1.5, -hz}, {hx, h, hz}, brick);
			AddBox(m.walls, f, {-hx - 0.1, -1.5, -hz - 0.1}, {hx + 0.1, 0.8, hz + 0.1}, brick * 0.65f);
			const int teeth = std::max(3, static_cast<int>(hz * 2 / 7));
			const double step = hz * 2 / teeth, rise = 2.6;
			for (int i = 0; i < teeth; i++) {
				const double z0 = -hz + step * i, z1 = z0 + step;
				m.roof.AddQuad({-hx, h, z0}, {hx, h, z0}, {hx, h + rise, z1}, {-hx, h + rise, z1}, Normalise({0, step, -rise}), slate);
				m.walls.AddQuad({-hx, h, z1}, {hx, h, z1}, {hx, h + rise, z1}, {-hx, h + rise, z1}, {0, 0, 1}, steel);
				m.glass.AddQuad({-hx + 0.6, h + 0.5, z1 + 0.05}, {hx - 0.6, h + 0.5, z1 + 0.05}, {hx - 0.6, h + rise - 0.4, z1 + 0.05}, {-hx + 0.6, h + rise - 0.4, z1 + 0.05}, {0, 0, 1}, {0.06f, 0.09f, 0.10f});
				for (double x : {-1.0, 1.0}) {
					const uint32_t v = m.walls.AddVertex({x * hx, h, z0}, {x, 0, 0}, brick);
					m.walls.AddVertex({x * hx, h, z1}, {x, 0, 0}, brick);
					m.walls.AddVertex({x * hx, h + rise, z1}, {x, 0, 0}, brick);
					m.walls.AddTriangle(v, v + 1, v + 2);
					AddWindow(m, {x * hx, h * 0.55, (z0 + z1) / 2}, {x, 0, 0}, step * 0.5, h * 0.45);
				}
			}
			for (double z : {-1.0, 1.0}) AddBox(m.walls, f, {-2.4, 0, std::min(z * hz, z * (hz + 0.1))}, {2.4, std::min(5.0, h - 1), std::max(z * hz, z * (hz + 0.1))}, {0.05f, 0.11f, 0.10f});
			break;
		}

		case BuildingKind::Shed:
			AddGabled(m, hx, hz, h, h + hx * 0.4, Colour{0.30f, 0.31f, 0.30f}, rust);
			for (double z : {-1.0, 1.0}) AddBox(m.walls, f, {-hx * 0.5, 0, std::min(z * hz, z * (hz + 0.1))}, {hx * 0.5, h * 0.75, std::max(z * hz, z * (hz + 0.1))}, dark);
			break;

		case BuildingKind::Headframe: {
			AddLattice(m.roof, {0, 0, 0}, std::min(hx, hz) * 0.8, 1.6, h - 3, 6, 0.4, rust);
			/* Slanting legs towards the winding house. */
			for (double x : {-1.6, 1.6}) m.roof.AddBeam({x, h - 4, 0}, {x * 1.8, -0.5, -hz - 9}, 0.45, 0.45, rust);
			for (double x : {-0.8, 0.8}) AddWheel(m.roof, {x, h - 1.4, 0}, 2.3, dark);
			AddBox(m.walls, f, {-hx * 0.8, -1.5, -hz * 0.8}, {hx * 0.8, 5, hz * 0.8}, brick);
			AddBox(m.roof, f, {-hx * 0.8 - 0.3, 5, -hz * 0.8 - 0.3}, {hx * 0.8 + 0.3, 5.3, hz * 0.8 + 0.3}, slate);
			break;
		}

		case BuildingKind::Heap: {
			const bool coal = b.name.find("coal") != std::string::npos, slag = b.name.find("slag") != std::string::npos;
			AddHeap(m.walls, hx, hz, h, coal ? Colour{0.028f, 0.028f, 0.03f} : slag ? Colour{0.16f, 0.145f, 0.135f} : Colour{0.30f, 0.15f, 0.08f}, variant);
			break;
		}

		case BuildingKind::Chimney: {
			const double r = std::min(hx, hz);
			const bool flare = b.name.find("flare") != std::string::npos;
			if (flare) {
				AddLattice(m.roof, {0, 0, 0}, r, 0.5, h, 9, 0.2, steel);
				AddCylinder(m.roof, {0, 0, 0}, {0, h + 1.5, 0}, 0.3, 0.3, 8, dark);
				break;
			}
			AddBox(m.walls, f, {-r, -1.5, -r}, {r, 3, r}, brick * 0.8f);
			AddCylinder(m.walls, {0, 3, 0}, {0, h, 0}, r * 0.85, r * 0.55, 24, brick);
			for (double t : {0.86, 0.93}) AddCylinder(m.walls, {0, h * t, 0}, {0, h * t + h * 0.03, 0}, r * 0.63, r * 0.6, 24, white);
			AddCylinder(m.walls, {0, h - 0.4, 0}, {0, h + 0.3, 0}, r * 0.62, r * 0.62, 24, dark);
			break;
		}

		case BuildingKind::CoolingTower: {
			const double r = std::min(hx, hz);
			constexpr int RINGS = 10;
			auto radius = [r](double t) { return r * (0.62 + 0.38 * std::pow(std::abs(t - 0.75) / 0.75, 1.8)); };
			for (int i = 0; i < RINGS; i++) {
				const double t0 = static_cast<double>(i) / RINGS, t1 = static_cast<double>(i + 1) / RINGS;
				AddCylinder(m.walls, {0, 3 + (h - 3) * t0, 0}, {0, 3 + (h - 3) * t1, 0}, radius(t0), radius(t1), 36, concrete * static_cast<float>(1.05 - 0.02 * i), false);
			}
			AddCylinder(m.walls, {0, h - 1.5, 0}, {0, h - 1.0, 0}, radius(0.98) - 0.2, radius(0.98) - 0.2, 36, dark);
			for (int i = 0; i < 24; i++) {
				const double a = 2 * PI * i / 24, c = a + PI / 24;
				m.walls.AddBeam({std::cos(a) * r, -0.5, std::sin(a) * r}, {std::cos(c) * r, 3.2, std::sin(c) * r}, 0.5, 0.5, concrete);
			}
			break;
		}

		case BuildingKind::Tank: {
			const double r = std::min(hx, hz);
			AddCylinder(m.roof, {0, -1.5, 0}, {0, h, 0}, r, r, 36, white, false);
			AddCylinder(m.roof, {0, h, 0}, {0, h + r * 0.14, 0}, r + 0.05, 0.3, 36, white * 0.85f);
			for (double t : {0.33, 0.66, 1.0}) AddCylinder(m.roof, {0, h * t - 0.15, 0}, {0, h * t, 0}, r + 0.1, r + 0.1, 36, white * 0.7f, false);
			/* Stairs that wind around it. */
			for (int i = 0; i < 20; i++) {
				const double a = 1.6 * i / 20;
				Frame s = Frame::Upright({std::cos(a) * (r + 0.5), h * i / 20, std::sin(a) * (r + 0.5)}, a);
				AddBox(m.roof, s, {-0.5, 0, -0.5}, {0.5, 0.1, 0.5}, dark);
			}
			break;
		}

		case BuildingKind::Column: {
			const double r = std::min(hx, hz) * 0.5;
			AddCylinder(m.roof, {0, 1.5, 0}, {0, h, 0}, r, r * 0.8, 20, steel);
			AddCylinder(m.roof, {0, -1.5, 0}, {0, 1.5, 0}, r * 1.3, r, 20, concrete);
			for (int i = 1; i < 6; i++) {
				const double y = h * i / 6;
				AddCylinder(m.roof, {0, y, 0}, {0, y + 0.15, 0}, r + 1.1, r + 1.1, 20, dark);
				AddCylinder(m.roof, {0, y + 1.0, 0}, {0, y + 1.08, 0}, r + 1.1, r + 1.1, 20, {0.5f, 0.36f, 0.04f}, false);
			}
			m.roof.AddBeam({r + 0.6, 0, 0}, {r + 0.6, h * 0.95, 0}, 0.4, 0.4, white);
			m.roof.AddBeam({r + 0.6, h * 0.95, 0}, {0, h * 0.97, 0}, 0.4, 0.4, white);
			break;
		}

		case BuildingKind::Furnace: {
			const double r = std::min(hx, hz) * 0.55;
			AddCylinder(m.roof, {0, -1.5, 0}, {0, h * 0.3, 0}, r, r * 1.15, 24, rust);
			AddCylinder(m.roof, {0, h * 0.3, 0}, {0, h * 0.75, 0}, r * 1.15, r * 0.65, 24, rust * 0.9f);
			AddCylinder(m.roof, {0, h * 0.75, 0}, {0, h * 0.85, 0}, r * 0.75, r * 0.75, 24, dark);
			AddLattice(m.roof, {0, 0, 0}, r * 1.4, r * 0.95, h * 0.95, 5, 0.35, steel * 0.6f);
			for (double x : {-1.0, 1.0}) {
				m.roof.AddBeam({x * r * 0.5, h * 0.82, 0}, {x * r * 0.5, h, 0}, 1.1, 1.1, rust);
				m.roof.AddBeam({x * r * 0.5, h - 0.4, 0}, {0, h * 0.6, hz + 2}, 1.1, 1.1, rust);
			}
			AddCylinder(m.roof, {0, -1, hz + 2}, {0, h * 0.62, hz + 2}, 2.2, 2.2, 18, steel * 0.8f);
			m.roof.AddBeam({0, -0.5, -hz - 9}, {0, h * 0.83, -1}, 2.0, 0.8, steel * 0.7f);
			break;
		}

		case BuildingKind::PumpJack: {
			AddBox(m.walls, f, {-hx * 0.6, -1, -hz}, {hx * 0.6, 0.3, hz}, concrete);
			for (double x : {-0.9, 0.9}) {
				m.roof.AddBeam({x, 0.3, -1.2}, {0, h * 0.7, 0}, 0.3, 0.3, dark);
				m.roof.AddBeam({x, 0.3, 1.2}, {0, h * 0.7, 0}, 0.3, 0.3, dark);
			}
			const Colour paint{0.42f, 0.14f, 0.03f};
			m.roof.AddBeam({0, h * 0.62, -hz * 0.75}, {0, h * 0.78, hz * 0.7}, 0.5, 0.7, paint);
			AddBox(m.roof, f, {-0.3, h * 0.58, hz * 0.65}, {0.3, h * 0.95, hz * 0.65 + 1.0}, paint);
			m.roof.AddBeam({0, 0, hz * 0.65 + 0.9}, {0, h * 0.7, hz * 0.65 + 0.9}, 0.08, 0.08, steel);
			AddWheel(m.roof, {0.7, 2, -hz * 0.6}, 1.3, paint * 0.7f);
			AddBox(m.roof, f, {-0.8, 0.3, -hz + 0.2}, {0.8, 1.8, -hz * 0.75}, steel);
			break;
		}

		case BuildingKind::LogPile: {
			/* Logs lie along x, in rows that get shorter. */
			constexpr double R = 0.42;
			const int most = static_cast<int>(hz * 2 / (R * 2)), rows = std::min(most - 1, static_cast<int>(h / (R * 1.75)));
			for (int row = 0; row < rows; row++) {
				for (int i = row; i < most - row; i++) {
					const double z = -hz + R + (i - row * 0.5) * R * 2 + 0.0, y = R + row * R * 1.73 - 0.1, shift = (Hash01(static_cast<uint32_t>(i), static_cast<uint32_t>(row)) - 0.5) * 0.8;
					if (row > 0 && row < rows - 1 && i > row && i < most - row - 1) {
						/* Only the ends of the logs inside show. */
						for (double x : {-1.0, 1.0}) AddCylinder(m.walls, {x * (hx - 1.2) + shift, y, z}, {x * (hx - 0.5) + shift, y, z}, R, R, 7, Mix(wood, {0.42f, 0.29f, 0.16f}, 0.5));
						continue;
					}
					AddCylinder(m.walls, {-hx + 0.5 + shift, y, z}, {hx - 0.5 + shift, y, z}, R, R, 8, wood * static_cast<float>(0.8 + 0.4 * Hash01(static_cast<uint32_t>(i * 7 + row), 5)));
				}
			}
			break;
		}

		case BuildingKind::Cabin:
			AddGabled(m, hx, hz, h * 0.8, h * 0.8 + hx * 0.75, wood, Colour{0.10f, 0.12f, 0.07f});
			for (int i = 0; i < 7; i++) AddBox(m.walls, f, {-hx - 0.1, 0.1 + i * h * 0.11, -hz - 0.1}, {hx + 0.1, 0.1 + i * h * 0.11 + 0.18, hz + 0.1}, wood * 1.25f);
			for (double x : {-1.0, 1.0}) AddWindow(m, {x * (hx + 0.1), h * 0.45, hz * 0.4}, {x, 0, 0}, 1.0, 1.0);
			AddBox(m.walls, f, {hx, 0, -hz * 0.6}, {hx + 0.16, 2.1, -hz * 0.6 + 1.1}, wood * 0.5f);
			AddBox(m.walls, f, {-0.4, h * 0.8, -hz * 0.7}, {0.4, h * 0.8 + hx * 0.75 + 1.2, -hz * 0.7 + 0.8}, STONE);
			break;

		case BuildingKind::RigPlatform: {
			/* The origin is the surface of the sea. */
			const double deck = h * 0.4;
			for (double x : {-1.0, 1.0}) {
				for (double z : {-1.0, 1.0}) AddCylinder(m.roof, {x * hx * 0.75, -40, z * hz * 0.75}, {x * hx * 0.75, deck, z * hz * 0.75}, 1.6, 1.6, 16, {0.45f, 0.25f, 0.03f});
				m.roof.AddBeam({x * hx * 0.75, 1, -hz * 0.75}, {x * hx * 0.75, deck - 1, hz * 0.75}, 0.6, 0.6, steel);
				m.roof.AddBeam({-hx * 0.75, 1, x * hz * 0.75}, {hx * 0.75, deck - 1, x * hz * 0.75}, 0.6, 0.6, steel);
			}
			AddBox(m.walls, f, {-hx, deck, -hz}, {hx, deck + 1.5, hz}, steel * 0.8f);
			AddBox(m.walls, f, {-hx * 0.9, deck + 1.5, -hz * 0.9}, {-hx * 0.2, deck + 9, hz * 0.1}, white);
			for (int i = 0; i < 2; i++) AddWindow(m, {-hx * 0.55, deck + 3.6 + i * 3, hz * 0.1}, {0, 0, 1}, hx * 0.5, 1.3);
			AddBox(m.walls, f, {-hx * 0.9, deck + 1.5, hz * 0.3}, {hx * 0.1, deck + 5, hz * 0.85}, {0.10f, 0.20f, 0.30f});
			AddLattice(m.roof, {hx * 0.4, deck + 1.5, -hz * 0.25}, 4.5, 1.2, h * 0.9, 7, 0.35, {0.45f, 0.06f, 0.03f});
			AddCylinder(m.roof, {hx * 0.75, deck + 4, hz * 0.7}, {hx * 0.75, deck + 4.5, hz * 0.7}, 8, 8, 24, concrete);
			m.roof.AddBeam({hx * 0.75, deck + 1, hz * 0.7}, {hx * 0.75, deck + 4, hz * 0.7}, 1.5, 1.5, steel);
			m.roof.AddBeam({-hx, deck + 1, -hz}, {-hx - 16, deck + 12, -hz - 6}, 0.6, 0.6, steel);
			break;
		}

		case BuildingKind::Bank: {
			const Colour stone{0.52f, 0.49f, 0.41f};
			AddGabled(m, hx - 1.5, hz, h * 0.8, h, stone, copper);
			AddBox(m.walls, f, {-hx, -1.5, -hz - 0.4}, {hx, 0.9, hz + 0.4}, stone * 0.8f);
			for (double x : {-1.0, 1.0}) {
				for (int i = 0; i < 7; i++) {
					const double z = -hz + 0.6 + (hz * 2 - 1.2) * i / 6;
					AddCylinder(m.walls, {x * (hx - 0.6), 0.9, z}, {x * (hx - 0.6), h * 0.72, z}, 0.5, 0.4, 14, stone * 1.12f);
					if (i < 6) AddWindow(m, {x * (hx - 1.5), h * 0.4, z + (hz - 0.6) / 6}, {x, 0, 0}, 1.1, h * 0.4);
				}
				AddBox(m.walls, f, {std::min(x * hx, x * (hx - 1.6)), h * 0.72, -hz}, {std::max(x * hx, x * (hx - 1.6)), h * 0.8, hz}, stone);
			}
			break;
		}

		case BuildingKind::Headquarters: {
			/* It grows from a small office to a tower with wings. */
			const Colour wall{0.50f, 0.47f, 0.40f}, glass{0.035f, 0.07f, 0.09f};
			auto part = [&](double w, double d, double y0, double y1) {
				AddBox(m.walls, f, {-w, y0, -d}, {w, y1, d}, wall);
				AddBox(m.roof, f, {-w - 0.25, y1, -d - 0.25}, {w + 0.25, y1 + 0.35, d + 0.25}, copper);
				for (double y = std::max(0.0, y0) + 0.9; y + 2 < y1; y += 3.4) {
					for (double x : {-1.0, 1.0}) {
						AddBox(m.glass, f, {std::min(x * w, x * (w + 0.06)), y, -d + 0.6}, {std::max(x * w, x * (w + 0.06)), y + 1.8, d - 0.6}, glass);
						AddBox(m.glass, f, {-w + 0.6, y, std::min(x * d, x * (d + 0.06))}, {w - 0.6, y + 1.8, std::max(x * d, x * (d + 0.06))}, glass);
					}
				}
			};
			part(hx, hz, -1.5, std::min(h, 8.0));
			if (h > 8) part(hx * 0.75, hz * 0.75, 8, std::min(h, 20.0));
			if (h > 20) part(hx * 0.52, hz * 0.52, 20, h);
			AddCylinder(m.roof, {0, h, 0}, {0, h + 7, 0}, 0.12, 0.06, 8, white);
			AddBox(m.walls, f, {0, h + 5, 0.05}, {0.06, h + 6.8, 2.8}, {0.45f, 0.06f, 0.04f});
			AddBox(m.walls, f, {hx, 0, -1.6}, {hx + 0.12, 3, 1.6}, {0.10f, 0.055f, 0.03f});
			break;
		}

		case BuildingKind::Lighthouse: {
			const double r = std::min(hx, hz) * 0.75;
			constexpr int BANDS = 6;
			for (int i = 0; i < BANDS; i++) {
				const double t0 = static_cast<double>(i) / BANDS, t1 = static_cast<double>(i + 1) / BANDS;
				AddCylinder(m.walls, {0, i == 0 ? -1.5 : h * 0.85 * t0, 0}, {0, h * 0.85 * t1, 0}, r * (1 - 0.4 * t0), r * (1 - 0.4 * t1), 28, i % 2 == 0 ? white : Colour{0.45f, 0.05f, 0.035f}, false);
			}
			AddCylinder(m.roof, {0, h * 0.85, 0}, {0, h * 0.85 + 0.4, 0}, r * 0.9, r * 0.9, 28, dark);
			AddCylinder(m.glass, {0, h * 0.85 + 0.4, 0}, {0, h * 0.95, 0}, r * 0.45, r * 0.45, 16, {0.55f, 0.5f, 0.3f});
			AddCylinder(m.roof, {0, h * 0.95, 0}, {0, h + 0.8, 0}, r * 0.6, 0.1, 20, {0.45f, 0.05f, 0.035f});
			AddBox(m.walls, f, {-r - 5, -1.5, -2.5}, {-r + 0.5, 3, 2.5}, white);
			AddBox(m.roof, f, {-r - 5.3, 3, -2.8}, {-r + 0.5, 3.3, 2.8}, {0.21f, 0.085f, 0.055f});
			break;
		}

		case BuildingKind::Transmitter:
			for (int i = 0; i < 5; i++) AddLattice(m.roof, {0, h * i / 5, 0}, 1.2 - 0.16 * i, 1.2 - 0.16 * (i + 1), h / 5, 5, 0.16, i % 2 == 0 ? Colour{0.45f, 0.05f, 0.035f} : white);
			for (int i = 0; i < 3; i++) {
				const double a = 2 * PI * i / 3;
				for (double t : {0.5, 0.9}) m.roof.AddBeam({std::cos(a) * 26 * t, -1, std::sin(a) * 26 * t}, {0, h * t, 0}, 0.05, 0.05, dark);
			}
			AddBox(m.walls, f, {1.8, -1.5, -1.5}, {hx + 1.5, 2.6, 1.5}, concrete);
			break;

		default: AddGabled(m, hx, hz, h, h + hx * 0.6, brick, slate); break;
	}
}

} // namespace rf
