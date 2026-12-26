/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file vehicle_meshes.cpp Models of trucks, buses, coaches and other rolling stock, stops, road depots and what waits there. */

#include "meshes.h"
#include "mesh_tools.h"

namespace rf {

static constexpr Colour BLACK{0.03f, 0.03f, 0.032f};
static constexpr Colour GLASS{0.02f, 0.03f, 0.035f};
static constexpr Colour CHROME{0.42f, 0.42f, 0.42f};
static constexpr Colour CREAM{0.60f, 0.52f, 0.36f};

Colour CompanyPaint(uint8_t colour)
{
	static constexpr Colour PAINTS[] = {
		{0.020f, 0.085f, 0.060f}, {0.018f, 0.045f, 0.20f}, {0.38f, 0.03f, 0.02f}, {0.62f, 0.42f, 0.03f}, {0.10f, 0.33f, 0.55f}, {0.60f, 0.17f, 0.02f}, {0.17f, 0.05f, 0.28f}, {0.17f, 0.18f, 0.19f},
		{0.24f, 0.42f, 0.24f}, {0.60f, 0.20f, 0.30f}, {0.58f, 0.49f, 0.30f}, {0.32f, 0.18f, 0.35f}, {0.19f, 0.085f, 0.035f}, {0.04f, 0.13f, 0.48f}, {0.09f, 0.36f, 0.06f}, {0.65f, 0.65f, 0.62f},
	};
	return PAINTS[colour % std::size(PAINTS)];
}

/** Closed body with a slightly round roof. The ends are at z0 and z1. */
static void AddVan(MeshData &m, double half, double low, double high, double z0, double z1, Colour side, Colour roof)
{
	const Frame f;
	AddBox(m, f, {-half, low, z0}, {half, high, z1}, side);
	constexpr int STEPS = 6;
	for (int i = 0; i < STEPS; i++) {
		const double a0 = PI * i / STEPS, a1 = PI * (i + 1) / STEPS, rise = half * 0.24;
		const Vec3 p{std::cos(a0) * (half + 0.04), high + std::sin(a0) * rise, 0}, q{std::cos(a1) * (half + 0.04), high + std::sin(a1) * rise, 0};
		const double mid = (a0 + a1) / 2;
		m.AddQuad({p.x, p.y, z0}, {q.x, q.y, z0}, {q.x, q.y, z1}, {p.x, p.y, z1}, Normalise({std::cos(mid) * 0.3, std::sin(mid), 0}), roof);
		for (double z : {z0, z1}) {
			const Vec3 n{0, 0, z == z0 ? -1.0 : 1.0};
			const uint32_t v = m.AddVertex({0, high, z}, n, side);
			m.AddVertex({p.x, p.y, z}, n, side);
			m.AddVertex({q.x, q.y, z}, n, side);
			m.AddTriangle(v, v + 1, v + 2);
		}
	}
}

/** Row of windows on both sides. */
static void AddSideWindows(MeshData &m, double half, double y0, double y1, double z0, double z1, int count)
{
	const double bay = (z1 - z0) / count;
	for (int i = 0; i < count; i++) {
		for (double x : {-1.0, 1.0}) AddBox(m, {}, {std::min(x * half, x * (half + 0.02)), y0, z0 + bay * i + bay * 0.1}, {std::max(x * half, x * (half + 0.02)), y1, z0 + bay * (i + 1) - bay * 0.1}, GLASS);
	}
}

/** Round tank that lies along z. */
static void AddTank(MeshData &m, double y, double radius, double z0, double z1, Colour c)
{
	AddCylinder(m, {0, y, z0}, {0, y, z1}, radius, radius, 20, c, false);
	AddCylinder(m, {0, y, z0 - 0.2}, {0, y, z0}, radius * 0.72, radius, 20, c, true);
	AddCylinder(m, {0, y, z1}, {0, y, z1 + 0.2}, radius, radius * 0.72, 20, c, true);
	for (int i = 0; i < 4; i++) {
		const double z = z0 + (z1 - z0) * (i + 0.5) / 4;
		AddCylinder(m, {0, y, z - 0.04}, {0, y, z + 0.04}, radius + 0.02, radius + 0.02, 20, c * 0.6f, true);
	}
	AddCylinder(m, {0, y + radius - 0.05, (z0 + z1) / 2}, {0, y + radius + 0.3, (z0 + z1) / 2}, 0.32, 0.32, 12, c * 0.7f, true);
}

/** What lies in or on an open vehicle, between z0 and z1 and from a height up. */
static void AddLoad(MeshData &m, CargoType cargo, double half, double low, double high, double z0, double z1)
{
	const Colour c = [cargo] { const auto &k = GetCargoSpec(cargo).colour; return Colour{k[0], k[1], k[2]}; }();
	if (cargo == CargoType::Wood) {
		const double r = 0.24;
		for (int row = 0; low + r + row * r * 1.75 < high; row++) {
			for (double x = -half + r + (row % 2) * r; x <= half - r + 0.01; x += r * 2) AddCylinder(m, {x, low + r + row * r * 1.75, z0 + 0.2 * Hash01(static_cast<uint32_t>(row), static_cast<uint32_t>(x * 9 + 50))}, {x, low + r + row * r * 1.75, z1 - 0.2 * Hash01(static_cast<uint32_t>(row + 9), static_cast<uint32_t>(x * 9 + 50))}, r, r * 0.92, 8, Colour{0.17f, 0.10f, 0.055f} * static_cast<float>(0.8 + 0.5 * Hash01(static_cast<uint32_t>(row * 7), static_cast<uint32_t>(x * 11 + 50))), true);
		}
		return;
	}
	if (cargo == CargoType::Steel) {
		for (double z = z0 + 0.8; z + 0.6 < z1; z += 1.9) {
			AddCylinder(m, {-half * 0.7, low + 0.65, z}, {half * 0.7, low + 0.65, z}, 0.65, 0.65, 20, c, true);
			AddCylinder(m, {-half * 0.71, low + 0.65, z}, {half * 0.71, low + 0.65, z}, 0.25, 0.25, 12, BLACK, true);
		}
		return;
	}
	constexpr int STEPS = 10;
	for (int i = 0; i < STEPS; i++) {
		const double a0 = z0 + (z1 - z0) * i / STEPS, a1 = z0 + (z1 - z0) * (i + 1) / STEPS;
		auto crown = [&](int k) { return high + 0.35 * std::sin(PI * k / STEPS) + 0.06 * Hash01(static_cast<uint32_t>(k)); };
		for (double x : {-half, half}) m.AddQuad({0, crown(i), a0}, {0, crown(i + 1), a1}, {x, high - 0.05, a1}, {x, high - 0.05, a0}, Normalise({x * 0.25, 1, 0}), c);
	}
}

/** Is this only made in toyland? Everything has bright colours there. */
static bool IsToyCargo(CargoType c) { return ClimatesWith(c) == ClimateBit(Climate::Toyland); }

static Colour CargoColour(CargoType c)
{
	const auto &k = GetCargoSpec(c).colour;
	return {k[0], k[1], k[2]};
}

/** Is this carried in the open? */
static bool IsOpenLoad(CargoType c) { return c == CargoType::Coal || c == CargoType::Grain || c == CargoType::IronOre || c == CargoType::CopperOre || c == CargoType::Wood || c == CargoType::Steel || c == CargoType::Maize; }

bool AddRollingStock(VehicleMeshes &m, VehicleKind kind, Colour paint)
{
	const Frame f;
	const VehicleSpec &spec = GetVehicleSpec(kind);
	const double half = spec.length / 2 - 0.55;
	if (spec.IsEngine()) {
		if (kind == VehicleKind::Locomotive) return false;
		AddBox(m.metal, f, {-1.4, 0.85, -half}, {1.4, 1.15, half}, BLACK);
		if (spec.traction == Traction::Steam) {
			/* Tender, cab, boiler and chimney, with large wheels in the middle. */
			const double cab = -half * 0.18, tender = -half * 0.42, r = 0.88, y = 2.35;
			AddBox(m.paint, f, {-1.4, 1.15, -half + 0.1}, {1.4, 2.75, tender}, paint);
			AddBox(m.paint, f, {-1.41, 1.6, -half + 0.09}, {1.41, 1.68, tender}, CREAM);
			AddLoad(m.metal, CargoType::Coal, 1.2, 2.5, 2.8, -half + 0.4, tender - 0.3);
			AddBox(m.paint, f, {-1.42, 1.15, tender + 0.35}, {1.42, 3.45, cab + 0.6}, paint);
			AddVan(m.paint, 1.5, 3.4, 3.45, tender + 0.1, cab + 0.8, BLACK, BLACK);
			AddSideWindows(m.metal, 1.42, 2.5, 3.2, tender + 0.6, cab + 0.4, 1);
			AddCylinder(m.paint, {0, y, cab + 0.6}, {0, y, half - 1.3}, r + 0.05, r, 24, paint, false);
			AddCylinder(m.metal, {0, y, half - 1.3}, {0, y, half - 0.3}, r + 0.03, r + 0.03, 24, BLACK, true);
			AddCylinder(m.metal, {0, y, half - 0.3}, {0, y, half - 0.22}, r * 0.8, r * 0.7, 24, {0.06f, 0.06f, 0.062f}, true);
			for (int i = 0; i < 4; i++) {
				const double z = cab + 1.4 + (half - 3.0 - cab) * i / 3;
				AddCylinder(m.paint, {0, y, z - 0.04}, {0, y, z + 0.04}, r + 0.07, r + 0.07, 24, CREAM * 0.8f, true);
			}
			AddCylinder(m.metal, {0, y + r * 0.8, half - 0.8}, {0, y + r + 0.75, half - 0.8}, 0.22, 0.27, 14, BLACK, true);
			AddCylinder(m.metal, {0, y + r * 0.8, half * 0.35}, {0, y + r + 0.35, half * 0.35}, 0.32, 0.26, 16, {0.45f, 0.30f, 0.07f}, true);
			AddCylinder(m.metal, {0, y + r * 0.8, half * 0.05}, {0, y + r + 0.25, half * 0.05}, 0.24, 0.2, 12, paint, true);
			for (double x : {-1.0, 1.0}) {
				AddBox(m.metal, f, {std::min(x * 0.95, x * 1.42), 1.3, cab + 0.6}, {std::max(x * 0.95, x * 1.42), 1.36, half - 0.2}, BLACK);
				for (double z : {0.4, 2.1}) AddCylinder(m.metal, {x * 0.72, 0.78, z}, {x * 0.84, 0.78, z}, 0.78, 0.78, 20, paint * 0.8f, true);
				m.metal.AddBeam({x * 1.0, 0.7, -0.1}, {x * 1.0, 0.75, half - 1.6}, 0.07, 0.14, CHROME);
				AddCylinder(m.metal, {x * 1.15, 0.85, half - 2.1}, {x * 1.15, 0.85, half - 0.9}, 0.32, 0.32, 14, BLACK, true);
				AddCylinder(m.metal, {x * 0.9, 1.6, half - 0.05}, {x * 0.9, 1.6, half + 0.05}, 0.13, 0.13, 12, {0.9f, 0.88f, 0.75f}, true);
			}
			return true;
		}
		/* Diesel with a body over the full width, and a cab at each end. */
		const double nose = 1.0, top = 3.35;
		AddVan(m.paint, 1.42, 1.15, top, -half + nose, half - nose, paint, {0.12f, 0.125f, 0.13f});
		AddBox(m.paint, f, {-1.435, 1.75, -half + nose}, {1.435, 1.95, half - nose}, CREAM);
		for (double e : {-1.0, 1.0}) {
			/* Sloping front. */
			const double z = e * (half - nose), tip = e * half;
			const Vec3 n = Normalise({0, nose * 0.6, e * 1.2});
			m.paint.AddQuad({-1.42, 1.15, tip}, {1.42, 1.15, tip}, {1.42, 2.2, tip}, {-1.42, 2.2, tip}, {0, 0, e}, paint);
			m.paint.AddQuad({-1.42, 2.2, tip}, {1.42, 2.2, tip}, {1.42, top + 0.15, z}, {-1.42, top + 0.15, z}, n, paint);
			for (double x : {-1.42, 1.42}) m.paint.AddQuad({x, 1.15, tip}, {x, 2.2, tip}, {x, top, z}, {x, 1.15, z}, {x > 0 ? 1.0 : -1.0, 0, 0}, paint);
			auto on_front = [&](double y) { return tip + (z - tip) * (y - 2.2) / (top - 2.05); };
			for (double x : {-0.68, 0.68}) {
				const Vec3 off = n * 0.02;
				m.metal.AddQuad(Vec3{x - 0.55, 2.4, on_front(2.4)} + off, Vec3{x + 0.55, 2.4, on_front(2.4)} + off, Vec3{x + 0.55, 3.15, on_front(3.15)} + off, Vec3{x - 0.55, 3.15, on_front(3.15)} + off, n, GLASS);
				AddCylinder(m.metal, {x * 1.5, 1.5, tip - 0.03 * e}, {x * 1.5, 1.5, tip + 0.05 * e}, 0.13, 0.13, 12, {0.9f, 0.88f, 0.75f}, true);
			}
			for (double x : {-1.0, 1.0}) AddBox(m.metal, f, {std::min(x * 1.42, x * 1.44), 2.45, z - e * 0.4 - 0.4}, {std::max(x * 1.42, x * 1.44), 3.1, z - e * 0.4 + 0.4}, GLASS);
		}
		for (double x : {-1.0, 1.0}) {
			for (int i = 0; i < 8; i++) {
				const double z = -half * 0.55 + half * 1.1 * i / 8;
				AddBox(m.metal, f, {std::min(x * 1.42, x * 1.44), 2.3, z}, {std::max(x * 1.42, x * 1.44), 3.0, z + half * 0.09}, BLACK);
			}
		}
		AddBox(m.metal, f, {-1.1, 0.35, -1.8}, {1.1, 0.9, 1.8}, BLACK);
		for (double z : {-half * 0.35, half * 0.35}) AddCylinder(m.metal, {0, top + 0.2, z}, {0, top + 0.42, z}, 0.6, 0.6, 18, BLACK, true);
		return true;
	}
	if (kind == VehicleKind::GrainWagon || kind == VehicleKind::CoalWagon || kind == VehicleKind::OreWagon || kind == VehicleKind::MaizeWagon || kind == VehicleKind::CopperOreWagon || kind == VehicleKind::SugarWagon || kind == VehicleKind::ToffeeWagon || kind == VehicleKind::PlasticWagon) return false; // Hoppers.

	const double z0 = -half + 0.1, z1 = half - 0.1;
	const Colour roof{0.16f, 0.165f, 0.17f};
	AddBox(m.metal, f, {-1.3, 0.85, -half}, {1.3, 1.15, half}, BLACK);
	switch (kind) {
		case VehicleKind::PassengerCoach:
			AddVan(m.paint, 1.42, 1.1, 3.3, z0, z1, paint, roof);
			AddBox(m.paint, f, {-1.43, 2.15, z0}, {1.43, 3.1, z1}, CREAM);
			AddSideWindows(m.metal, 1.43, 2.25, 2.95, z0 + 1.2, z1 - 1.2, std::max(4, static_cast<int>(spec.length / 1.7)));
			for (double x : {-1.0, 1.0}) for (double z : {z0 + 0.65, z1 - 0.65}) AddBox(m.paint, f, {std::min(x * 1.42, x * 1.45), 1.2, z - 0.42}, {std::max(x * 1.42, x * 1.45), 3.15, z + 0.42}, paint * 0.75f);
			break;
		case VehicleKind::OilTanker: case VehicleKind::RubberWagon: case VehicleKind::WaterTanker: case VehicleKind::ColaTanker: case VehicleKind::FizzyDrinkWagon:
			AddTank(m.paint, 2.3, 1.15, z0 + 0.4, z1 - 0.4, IsToyCargo(spec.cargo) ? CargoColour(spec.cargo) : kind == VehicleKind::OilTanker ? Colour{0.10f, 0.105f, 0.11f} : kind == VehicleKind::WaterTanker ? Colour{0.10f, 0.22f, 0.36f} : Colour{0.45f, 0.44f, 0.40f});
			break;
		case VehicleKind::WoodWagon: case VehicleKind::SteelWagon:
			AddBox(m.paint, f, {-1.4, 1.15, z0}, {1.4, 1.3, z1}, {0.20f, 0.13f, 0.08f});
			for (int i = 0; i < 6; i++) {
				for (double x : {-1.34, 1.34}) AddBox(m.metal, f, {x - 0.05, 1.15, z0 + 0.3 + (z1 - z0 - 0.6) * i / 5 - 0.05}, {x + 0.05, kind == VehicleKind::WoodWagon ? 3.1 : 2.0, z0 + 0.3 + (z1 - z0 - 0.6) * i / 5 + 0.05}, BLACK);
			}
			AddLoad(m.load, spec.cargo, 1.25, 1.3, 2.9, z0 + 0.3, z1 - 0.3);
			break;
		default: {
			const bool animals = kind == VehicleKind::LivestockVan, safe = kind == VehicleKind::ValuablesVan || kind == VehicleKind::GoldVan || kind == VehicleKind::DiamondVan;
			const Colour side = IsToyCargo(spec.cargo) ? CargoColour(spec.cargo) : kind == VehicleKind::MailVan ? Colour{0.36f, 0.035f, 0.025f} : safe ? Colour{0.10f, 0.13f, 0.17f} : kind == VehicleKind::FoodVan || kind == VehicleKind::FruitWagon ? Colour{0.58f, 0.58f, 0.55f} : animals ? Colour{0.24f, 0.15f, 0.08f} : Colour{0.21f, 0.075f, 0.04f};
			AddVan(m.paint, 1.42, 1.1, 3.2, z0, z1, side, roof);
			for (double x : {-1.0, 1.0}) {
				/* Ribs and a sliding door, or slats for animals. */
				for (int i = 0; i <= 6; i++) AddBox(m.paint, f, {std::min(x * 1.42, x * 1.47), 1.1, z0 + (z1 - z0) * i / 6 - 0.05}, {std::max(x * 1.42, x * 1.47), 3.2, z0 + (z1 - z0) * i / 6 + 0.05}, side * 0.75f);
				if (animals) {
					for (double y : {1.7, 2.1, 2.5, 2.9}) AddBox(m.metal, f, {std::min(x * 1.42, x * 1.44), y, z0 + 0.2}, {std::max(x * 1.42, x * 1.44), y + 0.13, z1 - 0.2}, BLACK);
				} else {
					AddBox(m.paint, f, {std::min(x * 1.42, x * 1.50), 1.25, -1.1}, {std::max(x * 1.42, x * 1.50), 3.1, 1.1}, side * 1.25f);
				}
			}
			break;
		}
	}
	return true;
}

/** Wheel of a truck, with its axle along x. */
static void AddRoadWheel(MeshData &m, double x, double z, double radius)
{
	const double out = x > 0 ? 1 : -1;
	AddCylinder(m, {x - 0.14 * out, radius, z}, {x + 0.14 * out, radius, z}, radius, radius, 18, {0.022f, 0.022f, 0.023f}, true);
	AddCylinder(m, {x + 0.14 * out, radius, z}, {x + 0.155 * out, radius, z}, radius * 0.55, radius * 0.5, 14, CHROME * 0.8f, true);
}

/** One part of a tram. The first has the driver, and the last looks the same from behind. */
static VehicleMeshes BuildTram(VehicleKind kind, Colour paint, int part)
{
	VehicleMeshes m;
	const Frame f;
	const VehicleSpec &spec = GetRoadVehicleSpec(kind);
	const int age = static_cast<int>(kind) - static_cast<int>(VehicleKind::WagtailTram);
	const bool first = part == 0, last = part + 1 == spec.parts;
	const double half = spec.length / spec.parts / 2, w = 1.18, floor = age == 2 ? 0.3 : 0.55, top = age == 2 ? 3.25 : 3.05, axle = spec.bogie_spacing / 2;
	/* Nothing sticks out of the ends between two parts. */
	const double front = first ? half : half - 0.25, rear = last ? -half : -half + 0.25;
	for (double z : {-axle, axle}) {
		AddBox(m.metal, f, {-0.85, 0.2, z - 0.8}, {0.85, 0.5, z + 0.8}, BLACK);
		for (double x : {-0.72, 0.72}) for (double dz : {-0.5, 0.5}) AddCylinder(m.metal, {x - 0.05, 0.34, z + dz}, {x + 0.05, 0.34, z + dz}, 0.32, 0.32, 14, DARK_STEEL, true);
	}
	AddBox(m.metal, f, {-1.0, floor - 0.12, rear + 0.1}, {1.0, floor, front - 0.1}, BLACK);
	AddVan(m.paint, w, floor, top, rear, front, age == 2 ? Colour{0.62f, 0.62f, 0.60f} : paint, age == 0 ? CREAM * 0.8f : Colour{0.36f, 0.36f, 0.35f});
	if (age == 2) {
		AddBox(m.paint, f, {-w - 0.01, floor, rear + 0.02}, {w + 0.01, 1.15, front + 0.01}, paint);
	} else {
		AddBox(m.paint, f, {-w - 0.01, 1.45, rear - 0.01}, {w + 0.01, top - 0.2, front + 0.01}, CREAM);
	}
	const double low = age == 2 ? 1.2 : 1.55, high = top - 0.35;
	AddSideWindows(m.metal, w + 0.012, low, high, rear + 0.35, front - 0.35, std::max(2, static_cast<int>(half * 2 / (age == 0 ? 1.2 : 1.7))));
	for (double z : {-half * 0.45, half * 0.45}) for (double x : {-1.0, 1.0}) {
		AddBox(m.metal, f, {std::min(x * w, x * (w + 0.022)), floor + 0.08, z - 0.6}, {std::max(x * w, x * (w + 0.022)), high, z + 0.6}, GLASS);
	}
	for (int end = 0; end < 2; end++) {
		const bool outer = end == 0 ? first : last;
		const double z = end == 0 ? front : rear, out = end == 0 ? 1 : -1;
		auto slab = [&](MeshData &to, double x, double y0, double y1, double depth, Colour colour) { AddBox(to, f, {-x, y0, std::min(z, z + out * depth)}, {x, y1, std::max(z, z + out * depth)}, colour); };
		if (!outer) {
			slab(m.metal, w - 0.15, floor, top - 0.1, 0.25, {0.04f, 0.04f, 0.042f}); // Folds between the parts.
			continue;
		}
		slab(m.metal, w - 0.15, low, high, 0.03, GLASS);
		slab(m.metal, 0.65, high + 0.06, top - 0.06, 0.05, {0.45f, 0.35f, 0.08f});
		slab(m.metal, 0.9, floor - 0.1, floor + 0.12, 0.12, DARK_STEEL);
		const Colour lamp = end == 0 ? Colour{0.9f, 0.88f, 0.75f} : Colour{0.5f, 0.03f, 0.02f};
		for (double x : {-0.8, 0.8}) AddCylinder(m.metal, {x, 0.95, z}, {x, 0.95, z + out * 0.05}, 0.12, 0.11, 12, lamp, true);
	}
	/* The wire hangs at 5.3 m. */
	if (age == 0) {
		AddBox(m.paint, f, {-0.6, top + 0.1, -half + 0.8}, {0.6, top + 0.4, half - 0.8}, CREAM * 0.8f);
		m.metal.AddBeam({0, top + 0.4, 0.3}, {0, 5.28, -3.6}, 0.05, 0.05, DARK_STEEL);
	} else if (part == spec.parts / 2) {
		AddBox(m.metal, f, {-0.6, top + 0.1, -0.9}, {0.6, top + 0.3, 0.9}, DARK_STEEL);
		for (double x : {-0.4, 0.4}) {
			m.metal.AddBeam({x, top + 0.3, -0.6}, {x, 4.35, 0.7}, 0.05, 0.05, DARK_STEEL);
			m.metal.AddBeam({x, 4.35, 0.7}, {x * 0.8, 5.24, -0.2}, 0.04, 0.04, DARK_STEEL);
		}
		m.metal.AddBeam({-0.8, 5.25, -0.2}, {0.8, 5.25, -0.2}, 0.07, 0.05, DARK_STEEL);
	}
	return m;
}

VehicleMeshes BuildRoadVehicleBody(VehicleKind kind, uint8_t colour, int part)
{
	if (GetRoadVehicleSpec(kind).tram) return BuildTram(kind, CompanyPaint(colour), part);
	VehicleMeshes m;
	const Frame f;
	const VehicleSpec &spec = GetRoadVehicleSpec(kind);
	const double half = spec.length / 2, axle = spec.bogie_spacing / 2;
	const Colour paint = CompanyPaint(colour), lamp{0.9f, 0.88f, 0.75f}, red{0.5f, 0.03f, 0.02f};
	const double wheel = 0.5;
	for (double x : {-1.05, 1.05}) {
		AddRoadWheel(m.metal, x, axle, wheel);
		AddRoadWheel(m.metal, x, -axle, wheel);
		if (spec.length > 8 && spec.cargo != CargoType::Passengers) AddRoadWheel(m.metal, x, -axle + 1.15, wheel);
	}
	auto lights = [&](double y, double front, double rear) {
		for (double x : {-0.92, 0.92}) {
			AddCylinder(m.metal, {x, y, front - 0.02}, {x, y, front + 0.05}, 0.13, 0.12, 12, lamp, true);
			AddBox(m.metal, f, {x - 0.1, y - 0.08, rear - 0.04}, {x + 0.1, y + 0.08, rear}, red);
		}
	};

	if (spec.cargo == CargoType::Passengers) {
		const int age = static_cast<int>(kind) - static_cast<int>(kind >= VehicleKind::DucklingBus ? VehicleKind::DucklingBus : VehicleKind::RobinBus);
		const double w = 1.22, top = age == 3 ? 3.3 : 2.75, front = age == 0 ? half - 1.3 : half;
		AddBox(m.metal, f, {-1.05, 0.35, -half + 0.1}, {1.05, 0.6, half - 0.1}, BLACK);
		AddVan(m.paint, w, 0.55, top, -half, front, paint, age == 0 ? CREAM : paint * 1.2f);
		if (age < 3) AddBox(m.paint, f, {-w - 0.01, 1.35, -half - 0.01}, {w + 0.01, top - 0.15, front + 0.01}, CREAM);
		AddSideWindows(m.metal, w + 0.01, age == 3 ? 1.75 : 1.5, top - 0.35, -half + 0.35, front - 0.3, static_cast<int>(spec.length / 1.35));
		AddBox(m.metal, f, {-w + 0.15, 1.5, front}, {w - 0.15, top - 0.4, front + 0.03}, GLASS);
		AddBox(m.metal, f, {-w + 0.3, 1.6, -half - 0.03}, {w - 0.3, top - 0.45, -half}, GLASS);
		AddBox(m.metal, f, {-0.7, top - 0.32, front}, {0.7, top - 0.08, front + 0.04}, {0.45f, 0.35f, 0.08f}); // Where it goes.
		if (age == 0) {
			/* Bonnet with a radiator and mudguards. */
			AddVan(m.paint, 0.62, 0.55, 1.3, front, half, paint, paint);
			AddBox(m.metal, f, {-0.5, 0.65, half}, {0.5, 1.3, half + 0.05}, CHROME);
			for (double x : {-1.02, 1.02}) AddCylinder(m.metal, {x - 0.17, 0.52, axle}, {x + 0.17, 0.52, axle}, 0.62, 0.62, 16, BLACK, false);
		} else {
			AddBox(m.metal, f, {-w, 0.5, half - 0.02}, {w, 0.7, half + 0.07}, CHROME * 0.7f);
		}
		AddBox(m.metal, f, {w, 0.62, front - 1.35}, {w + 0.02, top - 0.35, front - 0.45}, GLASS); // Door at the pavement.
		lights(0.85, half, -half);
		return m;
	}

	/* A truck: chassis, cab and a body for its cargo. */
	const int age = (static_cast<int>(kind) - static_cast<int>(VehicleKind::CoalTruck1)) % 3;
	const double cab = age == 0 ? 1.5 : 1.75, w = 1.2, cab_top = age == 0 ? 2.35 : age == 1 ? 2.6 : 2.95;
	const double bonnet = age == 0 ? 1.15 : 0, cab_front = half - bonnet, cab_rear = cab_front - cab;
	AddBox(m.metal, f, {-0.5, 0.55, -half + 0.1}, {0.5, 0.85, half - 0.2}, BLACK);
	AddBox(m.paint, f, {-w + 0.05, 0.6, cab_rear}, {w - 0.05, cab_top, cab_front}, paint);
	AddBox(m.paint, f, {-w + 0.02, cab_top, cab_rear}, {w - 0.02, cab_top + 0.08, cab_front - 0.1}, paint * 0.8f);
	if (age == 0) {
		AddVan(m.paint, 0.65, 0.6, 1.35, cab_front, half, paint, paint);
		AddBox(m.metal, f, {-0.5, 0.65, half}, {0.5, 1.35, half + 0.05}, CHROME);
		for (double x : {-1.02, 1.02}) AddCylinder(m.metal, {x - 0.17, 0.52, axle}, {x + 0.17, 0.52, axle}, 0.62, 0.62, 16, BLACK, false);
	} else {
		AddBox(m.metal, f, {-0.85, 0.75, half}, {0.85, 1.25, half + 0.03}, BLACK);
		AddBox(m.metal, f, {-w, 0.45, half - 0.05}, {w, 0.68, half + 0.08}, CHROME * 0.7f);
		if (age == 2) m.paint.AddQuad({-w + 0.1, cab_top + 0.08, cab_front - 0.5}, {w - 0.1, cab_top + 0.08, cab_front - 0.5}, {w - 0.1, cab_top + 0.75, cab_rear + 0.1}, {-w + 0.1, cab_top + 0.75, cab_rear + 0.1}, Normalise({0, 1, 0.7}), paint);
	}
	AddBox(m.metal, f, {-w + 0.18, cab_top - 0.95, cab_front}, {w - 0.18, cab_top - 0.2, cab_front + 0.02}, GLASS);
	for (double x : {-1.0, 1.0}) {
		AddBox(m.metal, f, {std::min(x * (w - 0.05), x * (w - 0.03)), cab_top - 0.95, cab_rear + 0.35}, {std::max(x * (w - 0.05), x * (w - 0.03)), cab_top - 0.25, cab_front - 0.2}, GLASS);
		AddBox(m.metal, f, {x * (w + 0.12) - 0.05, cab_top - 0.8, cab_front - 0.1}, {x * (w + 0.12) + 0.05, cab_top - 0.4, cab_front - 0.04}, BLACK);
	}
	lights(0.9, age == 0 ? half - 0.25 : half, -half);

	const double z0 = -half + 0.05, z1 = cab_rear - 0.15, floor = 1.05;
	AddBox(m.metal, f, {-w, floor - 0.15, z0}, {w, floor, z1}, BLACK);
	switch (spec.cargo) {
		case CargoType::Oil: case CargoType::Cola: case CargoType::FizzyDrinks: AddTank(m.paint, floor + 0.95, 0.92, z0 + 0.25, z1 - 0.25, IsToyCargo(spec.cargo) ? CargoColour(spec.cargo) : age == 0 ? paint : Colour{0.50f, 0.51f, 0.52f}); break;
		case CargoType::Wood: case CargoType::Steel:
			for (int i = 0; i < 4; i++) for (double x : {-w + 0.05, w - 0.05}) AddBox(m.metal, f, {x - 0.05, floor, z0 + 0.3 + (z1 - z0 - 0.6) * i / 3 - 0.05}, {x + 0.05, floor + (spec.cargo == CargoType::Wood ? 1.6 : 0.6), z0 + 0.3 + (z1 - z0 - 0.6) * i / 3 + 0.05}, BLACK);
			AddLoad(m.load, spec.cargo, w - 0.12, floor, floor + 1.5, z0 + 0.1, z1 - 0.1);
			break;
		default:
			if (IsOpenLoad(spec.cargo)) {
				/* Open box. */
				const double high = floor + 1.25;
				const Colour box = Mix(paint, {0.20f, 0.19f, 0.18f}, 0.6);
				for (double x : {-w, w}) AddBox(m.paint, f, {x - 0.05, floor, z0}, {x + 0.05, high, z1}, box);
				for (double z : {z0, z1}) AddBox(m.paint, f, {-w, floor, z - 0.05}, {w, high, z + 0.05}, box);
				for (int i = 0; i < 5; i++) for (double x : {-w - 0.05, w + 0.05}) AddBox(m.paint, f, {x - 0.04, floor, z0 + (z1 - z0) * (i + 0.5) / 5 - 0.05}, {x + 0.04, high, z0 + (z1 - z0) * (i + 0.5) / 5 + 0.05}, box * 0.7f);
				AddLoad(m.load, spec.cargo, w - 0.06, floor, high - 0.05, z0 + 0.06, z1 - 0.06);
				break;
			}
			{
				const bool animals = spec.cargo == CargoType::Livestock, safe = spec.cargo == CargoType::Valuables;
				const Colour side = IsToyCargo(spec.cargo) ? CargoColour(spec.cargo) : spec.cargo == CargoType::Mail ? Colour{0.36f, 0.035f, 0.025f} : animals ? Colour{0.26f, 0.17f, 0.09f} : safe ? Colour{0.12f, 0.15f, 0.18f} : spec.cargo == CargoType::Food ? Colour{0.60f, 0.60f, 0.57f} : Mix(paint, {0.5f, 0.48f, 0.42f}, 0.55);
				const double high = floor + (animals ? 1.75 : safe ? 1.5 : 2.0);
				AddVan(m.paint, w, floor, high, z0, z1, side, side * 0.85f);
				for (double x : {-1.0, 1.0}) {
					if (animals) {
						for (double y = floor + 0.35; y < high - 0.2; y += 0.38) AddBox(m.metal, f, {std::min(x * w, x * (w + 0.02)), y, z0 + 0.15}, {std::max(x * w, x * (w + 0.02)), y + 0.13, z1 - 0.15}, BLACK);
					} else {
						AddBox(m.paint, f, {std::min(x * w, x * (w + 0.015)), floor + 0.75, z0 + 0.3}, {std::max(x * w, x * (w + 0.015)), floor + 1.05, z1 - 0.3}, paint);
					}
				}
				AddBox(m.metal, f, {-0.02, floor + 0.1, z0 - 0.02}, {0.02, high - 0.05, z0}, BLACK);
				break;
			}
	}
	return m;
}

/* ---- Stops and depots along a road. ---- */

FacilityModel BuildRoadFacilityModel(const World &world, const Facility &facility)
{
	FacilityModel out;
	const Road *road = world.Roads().Get(facility.road);
	if (road == nullptr) return out;
	const Colour paint = CompanyPaint(world.GetCompany(facility.owner).colour), concrete{0.37f, 0.365f, 0.345f}, yellow{0.62f, 0.42f, 0.03f};
	if (facility.kind == FacilityKind::RoadDepot) {
		/* z points away from the road, and the door is on the other side. */
		const TrackPose pose = road->At((facility.from + facility.to) / 2);
		const Vec2 away = facility.pos - pose.pos.Flat();
		const Frame f = Frame::Upright({facility.pos.x, facility.height, facility.pos.z}, std::atan2(away.z, away.x));
		const double hx = ROAD_DEPOT_HALF_SIZE.x, hz = ROAD_DEPOT_HALF_SIZE.z, high = 4.6;
		const Colour brick{0.33f, 0.165f, 0.11f};
		AddBox(out.matte, f, {-hx, -2.5, -hz}, {hx, 0.02, hz}, concrete);
		AddBox(out.matte, f, {-3.0, -0.6, -Length(away) + 3.4}, {3.0, 0.03, -hz}, {0.075f, 0.075f, 0.078f});
		for (double x : {-1.0, 1.0}) {
			AddBox(out.matte, f, {std::min(x * hx, x * (hx - 0.3)), 0, -hz + 0.3}, {std::max(x * hx, x * (hx - 0.3)), high, hz}, brick);
			AddBox(out.matte, f, {std::min(x * hx, x * 2.6), 0, -hz}, {std::max(x * hx, x * 2.6), high, -hz + 0.4}, brick);
			for (int i = 0; i < 3; i++) AddBox(out.glass, f, {std::min(x * hx, x * (hx + 0.04)), 1.7, -hz + 1.6 + i * 4.2}, {std::max(x * hx, x * (hx + 0.04)), 3.5, -hz + 4.2 + i * 4.2}, GLASS);
		}
		AddBox(out.matte, f, {-hx, 0, hz - 0.3}, {hx, high, hz}, brick);
		AddBox(out.matte, f, {-2.6, 3.7, -hz}, {2.6, high, -hz + 0.4}, brick);
		AddBox(out.steel, f, {-2.6, 3.72, -hz - 0.06}, {2.6, 4.4, -hz}, paint);
		constexpr int STEPS = 8;
		for (int i = 0; i < STEPS; i++) {
			const double a0 = PI * i / STEPS, a1 = PI * (i + 1) / STEPS, mid = (a0 + a1) / 2;
			const Vec3 n = Normalise(f.right * (std::cos(mid) * 0.5) + f.up * std::sin(mid));
			auto p = [&](double a, double z) { return f.At(std::cos(a) * (hx + 0.35), high + std::sin(a) * 1.7, z); };
			out.steel.AddQuad(p(a0, -hz - 0.4), p(a1, -hz - 0.4), p(a1, hz + 0.3), p(a0, hz + 0.3), n, {0.20f, 0.21f, 0.22f});
			out.steel.AddQuad(p(a0, -hz - 0.4), p(a1, -hz - 0.4), p(a1, hz + 0.3), p(a0, hz + 0.3), n * -1, {0.10f, 0.105f, 0.11f});
			for (double z : {-hz + 0.05, hz - 0.05}) {
				const Vec3 out_way = f.forward * (z < 0 ? -1.0 : 1.0);
				const uint32_t v = out.matte.AddVertex(f.At(0, high, z), out_way, brick);
				out.matte.AddVertex(p(a0, z), out_way, brick);
				out.matte.AddVertex(p(a1, z), out_way, brick);
				out.matte.AddTriangle(v, v + 1, v + 2);
			}
		}
		return out;
	}

	const bool bus = facility.kind == FacilityKind::BusStop;
	/* A yellow line along both kerbs. */
	const double length = facility.to - facility.from;
	const int count = std::max(2, static_cast<int>(length / 3));
	for (double side : {-1.0, 1.0}) {
		for (int i = 0; i < count; i++) {
			const Frame a = Frame::OnTrack(road->At(facility.from + length * i / count)), b = Frame::OnTrack(road->At(facility.from + length * (i + 1) / count));
			out.matte.AddQuad(a.At(side * 3.15, 0.03, 0), a.At(side * 3.32, 0.03, 0), b.At(side * 3.32, 0.03, 0), b.At(side * 3.15, 0.03, 0), {0, 1, 0}, yellow);
			if (bus) continue;
			/* Loading platform for trucks. */
			out.matte.AddQuad(a.At(side * 3.75, 0.75, 0), a.At(side * 5.9, 0.75, 0), b.At(side * 5.9, 0.75, 0), b.At(side * 3.75, 0.75, 0), {0, 1, 0}, concrete);
			for (double x : {3.75, 5.9}) out.matte.AddQuad(a.At(side * x, -2.5, 0), a.At(side * x, 0.75, 0), b.At(side * x, 0.75, 0), b.At(side * x, -2.5, 0), a.right * (x < 4 ? -side : side), concrete * 0.7f);
		}
		const TrackPose middle = road->At((facility.from + facility.to) / 2);
		const Frame f = Frame::Upright(middle.pos, middle.heading);
		if (!bus) {
			for (double z : {-length / 2, length / 2}) AddBox(out.matte, f, {std::min(side * 3.75, side * 5.9), -2.5, z - 0.05}, {std::max(side * 3.75, side * 5.9), 0.75, z + 0.05}, concrete * 0.8f);
			for (double z : {-4.5, 0.0, 4.5}) AddBox(out.steel, f, {side * 5.6 - 0.08, 0.75, z - 0.08}, {side * 5.6 + 0.08, 3.7, z + 0.08}, DARK_STEEL);
			AddBox(out.steel, f, {std::min(side * 3.7, side * 6.0), 3.7, -5}, {std::max(side * 3.7, side * 6.0), 3.85, 5}, paint);
			AddBox(out.matte, f, {std::min(side * 4.9, side * 5.7), 0.75, 1.5}, {std::max(side * 4.9, side * 5.7), 1.5, 2.6}, {0.30f, 0.20f, 0.10f});
			continue;
		}
		const double y = 0.13;
		for (double z : {-2.6, 0.0, 2.6}) AddBox(out.steel, f, {side * 5.75 - 0.04, y, z - 0.04}, {side * 5.75 + 0.04, y + 2.5, z + 0.04}, DARK_STEEL);
		AddBox(out.steel, f, {std::min(side * 4.2, side * 5.95), y + 2.5, -2.8}, {std::max(side * 4.2, side * 5.95), y + 2.62, 2.8}, paint);
		AddBox(out.glass, f, {side * 5.75 - 0.02, y + 0.3, -2.55}, {side * 5.75 + 0.02, y + 2.3, 2.55}, {0.10f, 0.14f, 0.15f});
		AddBox(out.matte, f, {std::min(side * 5.25, side * 5.6), y + 0.42, -1.6}, {std::max(side * 5.25, side * 5.6), y + 0.5, 1.6}, {0.24f, 0.15f, 0.08f});
		for (double z : {-1.4, 1.4}) AddBox(out.matte, f, {std::min(side * 5.3, side * 5.55), 0, z - 0.05}, {std::max(side * 5.3, side * 5.55), y + 0.42, z + 0.05}, DARK_STEEL);
		const double sign = side * (length / 2 - 1.5);
		AddCylinder(out.steel, f.At(side * 3.95, 0, sign), f.At(side * 3.95, 3.0, sign), 0.05, 0.05, 8, DARK_STEEL, true);
		AddBox(out.steel, f, {side * 3.95 - 0.35, 2.4, sign - 0.03}, {side * 3.95 + 0.35, 3.0, sign + 0.03}, yellow);
		AddBox(out.steel, f, {side * 3.95 - 0.35, 2.15, sign - 0.03}, {side * 3.95 + 0.35, 2.38, sign + 0.03}, paint);
	}
	return out;
}

MeshData BuildWaiting(const World &world, const Facility &facility)
{
	MeshData m;
	if (!facility.IsStation() || facility.Waiting() == 0) return m;
	const Road *road = facility.IsOnRoad() ? world.Roads().Get(facility.road) : nullptr;
	const TrackSection *section = facility.IsOnRoad() ? nullptr : world.GetSection(facility.section);
	if (road == nullptr && section == nullptr) return m;
	const double middle = (facility.from + facility.to) / 2, half = (facility.to - facility.from) / 2;
	const double low = facility.kind == FacilityKind::BusStop ? 0.13 : facility.kind == FacilityKind::TruckStop ? 0.75 : 0.74;
	auto frame = [&](double at) { return Frame::OnTrack(road != nullptr ? road->At(at) : section->alignment.AtDistance(at)); };

	/* People stand near the middle, on both sides of a road. */
	const uint32_t people = std::min(40u, (facility.Cargo(CargoType::Passengers).Waiting() + 3) / 4);
	static constexpr Colour CLOTHES[] = {{0.05f, 0.08f, 0.20f}, {0.35f, 0.05f, 0.04f}, {0.10f, 0.10f, 0.11f}, {0.30f, 0.24f, 0.14f}, {0.07f, 0.17f, 0.10f}, {0.42f, 0.40f, 0.36f}};
	for (uint32_t i = 0; i < people; i++) {
		const double side = road != nullptr ? (i % 2 == 0 ? 1 : -1) : facility.side;
		const Frame f = frame(middle + (Hash01(i, 71) - 0.5) * std::min(half * 1.7, 12 + people * 0.6));
		const double x = side * (road != nullptr ? 4.2 + 1.0 * Hash01(i, 72) : 2.6 + 2.4 * Hash01(i, 72)), tall = 1.55 + 0.25 * Hash01(i, 73);
		const Colour coat = CLOTHES[static_cast<size_t>(Hash01(i, 74) * std::size(CLOTHES)) % std::size(CLOTHES)];
		AddCylinder(m, f.At(x, low, 0), f.At(x, low + tall * 0.48, 0), 0.13, 0.16, 6, coat * 0.6f, false);
		AddCylinder(m, f.At(x, low + tall * 0.45, 0), f.At(x, low + tall * 0.84, 0), 0.21, 0.17, 7, coat, true);
		AddLeaves(m, f.At(x, low + tall * 0.93, 0), {0.11, 0.14, 0.11}, {0.50f, 0.32f, 0.22f}, i, 4);
	}

	/* A heap or a stack for each other cargo. */
	double along = -half * 0.75;
	for (size_t c = 1; c < CARGO_TYPES; c++) {
		const CargoType cargo = static_cast<CargoType>(c);
		const uint32_t waiting = facility.Cargo(cargo).Waiting();
		if (waiting == 0 || along > half - 3) continue;
		const auto &k = GetCargoSpec(cargo).colour;
		const Colour colour{k[0], k[1], k[2]};
		const Frame f = frame(middle + along);
		const double side = road != nullptr ? 1 : facility.side, x = side * (road != nullptr ? 4.8 : 4.2);
		const double size = std::cbrt(std::min(waiting, 240u) / 240.0);
		if (cargo == CargoType::Coal || cargo == CargoType::Grain || cargo == CargoType::IronOre || cargo == CargoType::CopperOre || cargo == CargoType::Maize) {
			const double wide = road != nullptr ? 1.0 : 2.0;
			AddCylinder(m, f.At(x, low, 0), f.At(x, low + 1.9 * size * std::sqrt(wide / 2), 0), wide * size + 0.2, 0.05, 20, colour);
		} else {
			/* Crates, sacks, drums or logs. */
			const int count = std::clamp(static_cast<int>(waiting / 6) + 1, 1, 24);
			const bool drums = cargo == CargoType::Oil || cargo == CargoType::Rubber || cargo == CargoType::Water;
			for (int i = 0; i < count; i++) {
				const double z = (i / 2 % 4) * 0.95, sideways = (i % 2 - 0.5) * 0.95, y = low + (i / 8) * 0.8;
				if (cargo == CargoType::Wood) {
					AddCylinder(m, f.At(x + sideways * 0.6, y + 0.25 + (i / 2 % 2) * 0.4, -1.6), f.At(x + sideways * 0.6, y + 0.25 + (i / 2 % 2) * 0.4, 1.8), 0.22, 0.2, 8, colour * 0.6f);
				} else if (drums) {
					AddCylinder(m, f.At(x + sideways * 0.8, y, z), f.At(x + sideways * 0.8, y + 0.78, z), 0.32, 0.32, 12, colour);
				} else {
					AddBox(m, f, {x + sideways - 0.4, y, z - 0.4}, {x + sideways + 0.4, y + 0.74, z + 0.4}, colour * static_cast<float>(0.8 + 0.35 * Hash01(static_cast<uint32_t>(i), static_cast<uint32_t>(c))));
				}
			}
		}
		along += 5.5;
	}
	return m;
}

/* ---- Barriers. ---- */

MeshData BuildBarrier()
{
	MeshData m;
	constexpr int BANDS = 6;
	constexpr double REACH = 3.9;
	for (int i = 0; i < BANDS; i++) AddBox(m, {}, {REACH * i / BANDS, -0.06, -0.04}, {REACH * (i + 1) / BANDS, 0.06, 0.04}, i % 2 == 0 ? Colour{0.5f, 0.03f, 0.02f} : Colour{0.66f, 0.66f, 0.62f});
	AddBox(m, {}, {-0.9, -0.16, -0.1}, {-0.2, 0.16, 0.1}, DARK_STEEL);
	return m;
}

std::vector<Frame> CrossingPosts(const World &world, const LevelCrossing &c)
{
	std::vector<Frame> posts;
	const TrackSection *section = world.GetSection(c.section);
	const Road *road = world.Roads().Get(c.road);
	if (section == nullptr || road == nullptr) return posts;
	const double angle = std::abs(std::sin(WrapAngle(road->At(c.road_at).heading - section->alignment.AtStation(c.section_at).heading)));
	const double back = 4.0 / std::max(0.4, angle) + 1.5;
	for (double way : {-1.0, 1.0}) {
		const double s = c.road_at + way * back;
		if (s < 0 || s > road->Length()) continue;
		const TrackPose pose = road->At(s);
		Frame f = Frame::Upright(pose.pos, way > 0 ? pose.heading : pose.heading + PI);
		f.origin = f.At(-4.3, 0, 0); // On the right of those who come.
		posts.push_back(f);
	}
	return posts;
}

} // namespace rf
