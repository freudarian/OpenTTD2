/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file meshes.cpp Implementation of the triangle builders. */

#include "mesh_tools.h"

namespace rf {

Vec3 Cross(Vec3 a, Vec3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
Vec3 Normalise(Vec3 v)
{
	const double l = Length(v);
	return l < 1e-12 ? Vec3{0, 1, 0} : v * (1 / l);
}
static Vec3 Up3(Vec2 p, double y) { return {p.x, y, p.z}; }

double Hash01(uint32_t a, uint32_t b)
{
	uint32_t h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u) * 0x85EBCA77u;
	h = (h ^ (h >> 15)) * 0x2C1B3C6Du;
	h = (h ^ (h >> 12)) * 0x297A2D39u;
	return (h ^ (h >> 15)) / 4294967295.0;
}

uint32_t MeshData::AddVertex(Vec3 pos, Vec3 normal, Colour c, double u, double v)
{
	auto byte = [](float f) { return static_cast<uint32_t>(std::clamp(f, 0.0f, 1.0f) * 255 + 0.5f); };
	this->vertices.push_back({
		{static_cast<float>(pos.x), static_cast<float>(pos.y), static_cast<float>(pos.z)},
		{static_cast<float>(normal.x), static_cast<float>(normal.y), static_cast<float>(normal.z)},
		{static_cast<float>(u), static_cast<float>(v)},
		byte(c.r) | byte(c.g) << 8 | byte(c.b) << 16 | byte(c.a) << 24,
	});
	return static_cast<uint32_t>(this->vertices.size() - 1);
}

void MeshData::AddTriangle(uint32_t a, uint32_t b, uint32_t c)
{
	auto pos = [this](uint32_t i) { const float *p = this->vertices[i].pos; return Vec3{p[0], p[1], p[2]}; };
	const float *n = this->vertices[a].normal;
	const Vec3 face = Cross(pos(b) - pos(a), pos(c) - pos(a));
	/* The renderer uses a left-handed system, in which this order faces the viewer. */
	if (Dot(face, {n[0], n[1], n[2]}) > 0) std::swap(b, c);
	this->indices.insert(this->indices.end(), {a, b, c});
}

void MeshData::AddQuad(Vec3 a, Vec3 b, Vec3 c, Vec3 d, Vec3 normal, Colour colour)
{
	const uint32_t i = this->AddVertex(a, normal, colour, 0, 0);
	this->AddVertex(b, normal, colour, 1, 0);
	this->AddVertex(c, normal, colour, 1, 1);
	this->AddVertex(d, normal, colour, 0, 1);
	this->AddTriangle(i, i + 1, i + 2);
	this->AddTriangle(i, i + 2, i + 3);
}

void MeshData::AddBeam(Vec3 from, Vec3 to, double width, double height, Colour colour)
{
	Frame f;
	f.origin = from;
	f.forward = Normalise(to - from);
	f.right = std::abs(f.forward.y) > 0.99 ? Vec3{1, 0, 0} : Normalise(Cross({0, 1, 0}, f.forward));
	f.up = Cross(f.forward, f.right);
	AddBox(*this, f, {-width / 2, -height / 2, 0}, {width / 2, height / 2, Distance(from, to)}, colour);
}

Frame Frame::Upright(Vec3 origin, double heading)
{
	return {origin, {std::sin(heading), 0, -std::cos(heading)}, {0, 1, 0}, {std::cos(heading), 0, std::sin(heading)}};
}

Frame Frame::OnTrack(const TrackPose &pose)
{
	Frame f = Upright(pose.pos, pose.heading);
	f.forward = pose.Forward();
	f.up = Cross(f.forward, f.right);
	return f;
}

void AddBox(MeshData &mesh, const Frame &f, Vec3 lo, Vec3 hi, Colour colour)
{
	const Vec3 p[8] = {
		f.At(lo.x, lo.y, lo.z), f.At(hi.x, lo.y, lo.z), f.At(hi.x, hi.y, lo.z), f.At(lo.x, hi.y, lo.z),
		f.At(lo.x, lo.y, hi.z), f.At(hi.x, lo.y, hi.z), f.At(hi.x, hi.y, hi.z), f.At(lo.x, hi.y, hi.z),
	};
	mesh.AddQuad(p[0], p[1], p[2], p[3], f.forward * -1, colour);
	mesh.AddQuad(p[4], p[5], p[6], p[7], f.forward, colour);
	mesh.AddQuad(p[0], p[3], p[7], p[4], f.right * -1, colour);
	mesh.AddQuad(p[1], p[2], p[6], p[5], f.right, colour);
	mesh.AddQuad(p[3], p[2], p[6], p[7], f.up, colour);
	mesh.AddQuad(p[0], p[1], p[5], p[4], f.up * -1, colour);
}

void AddCylinder(MeshData &mesh, Vec3 from, Vec3 to, double radius, double end_radius, int sides, Colour colour, bool caps)
{
	const Vec3 axis = Normalise(to - from);
	const Vec3 side = Normalise(Cross(std::abs(axis.y) > 0.9 ? Vec3{1, 0, 0} : Vec3{0, 1, 0}, axis));
	const Vec3 other = Cross(axis, side);
	const uint32_t first = static_cast<uint32_t>(mesh.vertices.size());
	for (int i = 0; i <= sides; i++) {
		const double a = 2 * PI * i / sides;
		const Vec3 n = side * std::cos(a) + other * std::sin(a);
		mesh.AddVertex(from + n * radius, n, colour, static_cast<double>(i) / sides, 0);
		mesh.AddVertex(to + n * end_radius, n, colour, static_cast<double>(i) / sides, 1);
	}
	for (int i = 0; i < sides; i++) {
		const uint32_t v = first + i * 2;
		mesh.AddTriangle(v, v + 1, v + 3);
		mesh.AddTriangle(v, v + 3, v + 2);
	}
	if (!caps) return;
	for (int end = 0; end < 2; end++) {
		const Vec3 c = end == 0 ? from : to;
		const Vec3 n = axis * (end == 0 ? -1.0 : 1.0);
		const double r = end == 0 ? radius : end_radius;
		const uint32_t centre = mesh.AddVertex(c, n, colour);
		for (int i = 0; i <= sides; i++) {
			const double a = 2 * PI * i / sides;
			mesh.AddVertex(c + (side * std::cos(a) + other * std::sin(a)) * r, n, colour);
		}
		for (int i = 0; i < sides; i++) mesh.AddTriangle(centre, centre + 1 + i, centre + 2 + i);
	}
}

void Extrude(MeshData &mesh, const Alignment &a, double from, double to, double step, const std::vector<ProfilePoint> &profile)
{
	const int count = std::max(1, static_cast<int>(std::ceil((to - from) / step)));
	const size_t sides = profile.size() - 1;
	const uint32_t first = static_cast<uint32_t>(mesh.vertices.size());
	for (int i = 0; i <= count; i++) {
		const double s = from + (to - from) * i / count;
		const Frame f = Frame::OnTrack(a.AtStation(s));
		for (size_t k = 0; k < sides; k++) {
			const ProfilePoint &p = profile[k], &q = profile[k + 1];
			const double l = std::hypot(q.x - p.x, q.y - p.y);
			/* The cross-section goes from left to right over the top, so this points outward. */
			const Vec3 n = f.right * (-(q.y - p.y) / l) + f.up * ((q.x - p.x) / l);
			mesh.AddVertex(f.At(p.x, p.y, 0), n, p.colour, s, p.x);
			mesh.AddVertex(f.At(q.x, q.y, 0), n, q.colour, s, q.x);
		}
	}
	const uint32_t row = static_cast<uint32_t>(sides * 2);
	for (int i = 0; i < count; i++) {
		for (size_t k = 0; k < sides; k++) {
			const uint32_t v = first + i * row + static_cast<uint32_t>(k) * 2;
			mesh.AddTriangle(v, v + 1, v + row + 1);
			mesh.AddTriangle(v, v + row + 1, v + row);
		}
	}
}

static constexpr Colour BALLAST{0.23f, 0.20f, 0.17f};
static constexpr Colour SLEEPER{0.10f, 0.075f, 0.055f};
static constexpr Colour RAIL_TOP{0.62f, 0.62f, 0.63f};
static constexpr Colour RAIL_SIDE{0.17f, 0.085f, 0.05f};

static constexpr double RAIL_OFFSET = 0.7175 + 0.035; ///< Centre of a rail head at standard gauge.

/** Move a pier along the bridge until it stands clear of all tracks below. */
static std::optional<double> ClearPierStation(const World &world, const TrackSection &bridge, double station, double reach)
{
	constexpr double CLEAR = 7.5; // Half a pier, half a train, and some air.
	auto is_clear = [&](double s) {
		const TrackPose pose = bridge.alignment.AtStation(s);
		for (const auto &[id, other] : world.Sections()) {
			if (&other == &bridge) continue;
			const Alignment &a = other.alignment;
			for (double t = 0; t <= a.HorizontalLength(); t += 3) {
				const Vec3 p = a.AtStation(t).pos;
				if (p.y < pose.pos.y && Distance(p.Flat(), pose.pos.Flat()) < CLEAR) return false;
			}
		}
		return true;
	};
	for (double move = 0; move <= reach; move += 1) {
		if (is_clear(station + move)) return station + move;
		if (is_clear(station - move)) return station - move;
	}
	return {};
}

TrackMeshes BuildTrackMeshes(const World &world, const TrackSection &section, double from, double to)
{
	TrackMeshes out;
	const Alignment &a = section.alignment;

	/* Rails. */
	for (double side : {-RAIL_OFFSET, RAIL_OFFSET}) {
		Extrude(out.rails, a, from, to, 1.5, {{side - 0.035, -0.04, RAIL_SIDE}, {side - 0.035, 0, RAIL_TOP}, {side + 0.035, 0, RAIL_TOP}, {side + 0.035, -0.04, RAIL_SIDE}});
		Extrude(out.matte, a, from, to, 1.5, {{side - 0.07, -0.17, RAIL_SIDE}, {side - 0.012, -0.14, RAIL_SIDE}, {side - 0.012, -0.04, RAIL_SIDE}});
		Extrude(out.matte, a, from, to, 1.5, {{side + 0.012, -0.04, RAIL_SIDE}, {side + 0.012, -0.14, RAIL_SIDE}, {side + 0.07, -0.17, RAIL_SIDE}});
	}

	/* Sleepers at an even distance, counted from the start of the track so that stretches fit together. */
	constexpr double SPACING = 0.65;
	for (int i = static_cast<int>(std::ceil(from / SPACING)); i * SPACING < to; i++) {
		const Frame f = Frame::OnTrack(a.AtStation(i * SPACING));
		const float shade = static_cast<float>(0.75 + 0.5 * Hash01(static_cast<uint32_t>(i)));
		AddBox(out.matte, f, {-1.3, -0.33, -0.12}, {1.3, -0.165, 0.12}, SLEEPER * shade);
	}

	for (const StructureSpan &span : section.spans) {
		const double s0 = std::max(from, span.from), s1 = std::min(to, span.to);
		if (s1 <= s0) continue;

		if (span.type != StructureType::Bridge) {
			const Colour edge = Mix(BALLAST, {0.12f, 0.12f, 0.06f}, 0.5);
			Extrude(out.matte, a, s0, s1, 2, {{-3.1, -0.85, edge}, {-1.75, -0.22, BALLAST}, {1.75, -0.22, BALLAST}, {3.1, -0.85, edge}});
		}

		if (span.type == StructureType::Tunnel) {
			/* Lining, seen from the inside, and a stone portal at each end. */
			std::vector<ProfilePoint> arch;
			for (int i = 0; i <= 12; i++) {
				const double angle = PI * i / 12;
				arch.push_back({3.0 * std::cos(angle), 2.6 + 3.0 * std::sin(angle), STONE_DARK * 0.5f});
			}
			arch.insert(arch.begin(), {3.0, -0.85, STONE_DARK * 0.5f});
			arch.push_back({-3.0, -0.85, STONE_DARK * 0.5f});
			Extrude(out.matte, a, s0, s1, 3, arch);
			for (double end : {span.from, span.to}) {
				if (end < from || end > to || end <= 0 || end >= a.HorizontalLength()) continue;
				const Frame f = Frame::OnTrack(a.AtStation(end));
				AddBox(out.matte, f, {-6.5, -1.5, -0.8}, {-3.0, 7.2, 0.8}, STONE);
				AddBox(out.matte, f, {3.0, -1.5, -0.8}, {6.5, 7.2, 0.8}, STONE);
				AddBox(out.matte, f, {-3.0, 5.6, -0.8}, {3.0, 7.2, 0.8}, STONE);
				AddBox(out.matte, f, {-6.9, 7.2, -1.0}, {6.9, 7.7, 1.0}, STONE_DARK);
			}
		}

		if (span.type != StructureType::Bridge) continue;

		/* Deck between two plate girders. */
		const double depth = 1.5;
		Extrude(out.steel, a, s0, s1, 2, {{-2.5, -0.36, DARK_STEEL}, {2.5, -0.36, DARK_STEEL}});
		Extrude(out.steel, a, s0, s1, 2, {{2.5, -0.7, DARK_STEEL}, {-2.5, -0.7, DARK_STEEL}});
		for (double side : {-1.0, 1.0}) {
			const double in = side * 2.5 - 0.06, outer = side * 2.5 + 0.06;
			Extrude(out.steel, a, s0, s1, 2, {{in, -0.36 - depth, DARK_STEEL}, {in, 0.25, DARK_STEEL}, {outer, 0.25, DARK_STEEL}, {outer, -0.36 - depth, DARK_STEEL}, {in, -0.36 - depth, DARK_STEEL}});
			Extrude(out.steel, a, s0, s1, 2, {{side * 2.5 - 0.22, -0.36 - depth, DARK_STEEL}, {side * 2.5 - 0.22, -0.3 - depth, DARK_STEEL}, {side * 2.5 + 0.22, -0.3 - depth, DARK_STEEL}, {side * 2.5 + 0.22, -0.36 - depth, DARK_STEEL}, {side * 2.5 - 0.22, -0.36 - depth, DARK_STEEL}});
		}

		/* Piers and trusses are placed from the start of the span, so stretches fit together. */
		const double length = span.to - span.from;
		const int bays = std::max(1, static_cast<int>(std::lround(length / 26)));
		const double bay = length / bays;
		for (int i = 0; i <= bays; i++) {
			const double s = span.from + bay * i;
			if (s < from || (s >= to && !(i == bays && s <= to))) continue;
			const bool abutment = i == 0 || i == bays;
			const std::optional<double> clear = abutment ? s : ClearPierStation(world, section, s, bay / 2 - 1);
			if (!clear.has_value()) continue;
			const TrackPose pose = a.AtStation(*clear);
			const Frame f = Frame::Upright(pose.pos, pose.heading);
			const double ground = world.Ground().HeightAt(pose.pos.Flat()) - pose.pos.y;
			const double top = -0.36 - depth;
			const double half = abutment ? 1.4 : 0.85;
			const double base = std::min(ground - 2, top - 1.5);
			AddBox(out.matte, f, {-3.0, base, -half}, {3.0, top - 0.5, half}, STONE);
			AddBox(out.matte, f, {-3.3, top - 0.5, -half - 0.25}, {3.3, top, half + 0.25}, STONE_DARK);
			if (!abutment) {
				/* Pointed cutwaters split the stream. */
				for (double side : {-1.0, 1.0}) {
					const double foot = std::min(top - 0.6, World::WATER_LEVEL + 1.2 - pose.pos.y);
					if (foot <= base) continue;
					const Vec3 l0 = f.At(side * 3, base, -half), l1 = f.At(side * 3, base, half), l2 = f.At(side * 4.3, base, 0);
					const Vec3 h0 = f.At(side * 3, foot, -half), h1 = f.At(side * 3, foot, half), h2 = f.At(side * 4.3, foot, 0);
					out.matte.AddQuad(l0, l2, h2, h0, Normalise(f.right * side * half + f.forward * -1.3), STONE_DARK);
					out.matte.AddQuad(l1, l2, h2, h1, Normalise(f.right * side * half + f.forward * 1.3), STONE_DARK);
					const uint32_t v = out.matte.AddVertex(h0, {0, 1, 0}, STONE);
					out.matte.AddVertex(h1, {0, 1, 0}, STONE);
					out.matte.AddVertex(h2, {0, 1, 0}, STONE);
					out.matte.AddTriangle(v, v + 1, v + 2);
				}
			}
		}

		/* Low lattice above each girder. */
		const int panels = std::max(1, static_cast<int>(std::lround(bay / 3.25)));
		const double panel = bay / panels;
		for (int i = 0; i < bays * panels; i++) {
			const double p0 = span.from + panel * i;
			if (p0 < from || p0 >= to) continue;
			const int in_bay = i % panels;
			const Frame f0 = Frame::OnTrack(a.AtStation(p0)), f1 = Frame::OnTrack(a.AtStation(p0 + panel));
			auto rise = [&](int k) { const double t = static_cast<double>(k) / panels; return 0.3 + 2.3 * std::min(1.0, 6 * t * (1 - t)); };
			const double h0 = rise(in_bay), h1 = rise(in_bay + 1);
			for (double side : {-2.62, 2.62}) {
				const Vec3 top0 = f0.At(side, h0, 0), top1 = f1.At(side, h1, 0);
				out.steel.AddBeam(top0, top1, 0.24, 0.2, DARK_STEEL);
				if (in_bay > 0) out.steel.AddBeam(f0.At(side, 0.2, 0), top0, 0.16, 0.16, DARK_STEEL);
				if (in_bay < panels / 2) {
					out.steel.AddBeam(top0, f1.At(side, 0.2, 0), 0.1, 0.1, DARK_STEEL);
				} else {
					out.steel.AddBeam(f0.At(side, 0.2, 0), top1, 0.1, 0.1, DARK_STEEL);
				}
			}
		}
	}

	/* Buffer stops where the track ends. */
	for (bool at_end : {false, true}) {
		const double s = at_end ? a.HorizontalLength() : 0;
		if (s < from || s > to || (at_end && to < a.HorizontalLength()) || world.Nodes().at(at_end ? section.end : section.start).sections.size() > 1) continue;
		const Frame f = Frame::OnTrack(a.AtStation(at_end ? s - 0.8 : 0.8));
		const Colour red{0.42f, 0.045f, 0.03f};
		for (double x : {-RAIL_OFFSET, RAIL_OFFSET}) {
			AddBox(out.matte, f, {x - 0.08, -0.1, -0.1}, {x + 0.08, 1.2, 0.1}, DARK_STEEL);
			out.matte.AddBeam(f.At(x, 0, at_end ? 0.7 : -0.7), f.At(x, 1.0, 0), 0.1, 0.1, DARK_STEEL);
		}
		AddBox(out.matte, f, {-1.25, 0.85, -0.16}, {1.25, 1.2, 0.16}, red);
	}
	return out;
}

void AddFoundation(MeshData &mesh, const Terrain &ground, const Frame &place, const Frame &frame, double hx, double hz, Colour top)
{
	const double x = hx + 0.12, z = hz + 0.12;
	const Vec3 corners[] = {{-x, 0, -z}, {x, 0, -z}, {x, 0, z}, {-x, 0, z}};
	std::vector<std::pair<Vec3, double>> edge; // Points around it, with the ground there.
	double lowest = 0;
	for (int side = 0; side < 4; side++) {
		const Vec3 a = corners[side], b = corners[(side + 1) % 4];
		const int count = std::max(1, static_cast<int>(std::ceil(Distance(a, b) / 2.5)));
		for (int i = 0; i < count; i++) {
			const Vec3 p = a + (b - a) * (static_cast<double>(i) / count);
			const double low = ground.PeekHeightAt(place.At(p.x, 0, p.z).Flat()) - place.origin.y;
			lowest = std::min(lowest, low);
			edge.push_back({p, low});
		}
	}
	if (lowest > -0.3) return;
	constexpr double FLOOR = 0.03, COPING = 0.35;
	for (size_t i = 0; i < edge.size(); i++) {
		const auto &[p, low_p] = edge[i];
		const auto &[q, low_q] = edge[(i + 1) % edge.size()];
		const Vec3 way = q - p, out = Normalise(frame.right * way.z - frame.forward * way.x);
		const double bottom = std::min({low_p, low_q, 0.0}) - 1.0;
		const float light = 0.88f + 0.22f * static_cast<float>(Hash01(static_cast<uint32_t>(i), static_cast<uint32_t>(hx * 100)));
		mesh.AddQuad(frame.At(p.x, FLOOR, p.z), frame.At(q.x, FLOOR, q.z), frame.At(q.x, -COPING, q.z), frame.At(p.x, -COPING, p.z), out, STONE * 1.15f);
		mesh.AddQuad(frame.At(p.x, -COPING, p.z), frame.At(q.x, -COPING, q.z), frame.At(q.x, bottom, q.z), frame.At(p.x, bottom, p.z), out, STONE_DARK * light);
	}
	mesh.AddQuad(frame.At(-x, FLOOR, -z), frame.At(x, FLOOR, -z), frame.At(x, FLOOR, z), frame.At(-x, FLOOR, z), frame.up, top);
}

double LowestBeside(const Terrain &ground, const Alignment &a, double from, double to, double offset)
{
	double lowest = 0;
	for (double s = from; s <= to + 0.1; s += 4) {
		const Vec3 p = Frame::OnTrack(a.AtStation(std::min(s, to))).At(offset, 0, 0);
		lowest = std::min(lowest, ground.PeekHeightAt(p.Flat()) - p.y);
	}
	return lowest;
}

FacilityModel BuildFacilityModel(const World &world, const Facility &facility)
{
	FacilityModel out;
	const TrackSection &section = *world.GetSection(facility.section);
	const Alignment &a = section.alignment;
	const double from = a.StationFromDistance(facility.from), to = a.StationFromDistance(facility.to);
	const Colour brick{0.36f, 0.20f, 0.125f}, brick_dark{0.25f, 0.13f, 0.085f}, copper{0.17f, 0.34f, 0.27f}, paving{0.40f, 0.37f, 0.32f}, edge{0.66f, 0.62f, 0.50f}, glass{0.10f, 0.14f, 0.15f}, cream{0.60f, 0.53f, 0.38f};

	if (facility.kind == FacilityKind::Waypoint) {
		/* A white board with a blue edge on a post, on both sides of the track. */
		const Frame middle = Frame::OnTrack(a.AtStation((from + to) / 2));
		for (double side : {-1.0, 1.0}) {
			const double x = side * 2.7;
			AddCylinder(out.steel, middle.At(x, -1, 0), middle.At(x, 3.1, 0), 0.06, 0.05, 8, DARK_STEEL, true);
			AddBox(out.matte, middle, {x - 0.55, 2.05, -0.03}, {x + 0.55, 3.0, 0.03}, {0.03f, 0.10f, 0.32f});
			AddBox(out.matte, middle, {x - 0.45, 2.15, -0.045}, {x + 0.45, 2.9, 0.045}, {0.72f, 0.72f, 0.68f});
			AddBox(out.matte, middle, {x - 0.28, 2.44, -0.055}, {x + 0.28, 2.61, 0.055}, {0.03f, 0.10f, 0.32f});
		}
		return out;
	}
	if (facility.kind == FacilityKind::Depot) {
		/* A brick shed over the track, open at both ends. */
		constexpr double W = 3.7, WALL = 0.35, EAVES = 5.4, RIDGE = 7.6;
		for (double side : {-1.0, 1.0}) {
			const double x0 = side < 0 ? -W : W - WALL, x1 = x0 + WALL;
			const double bottom = std::min(-1.6, LowestBeside(world.Ground(), a, from, to, side * (W + 0.4)) - 0.8);
			Extrude(out.matte, a, from, to, 4, {{x0, bottom, brick_dark}, {x0, EAVES, brick}, {x1, EAVES, brick}, {x1, bottom, brick_dark}});
		}
		Extrude(out.matte, a, from, to, 4, {{-W - 0.5, EAVES - 0.25, copper}, {0, RIDGE, copper}, {W + 0.5, EAVES - 0.25, copper}});
		Extrude(out.matte, a, from, to, 4, {{W + 0.5, EAVES - 0.4, brick_dark}, {0, RIDGE - 0.15, brick_dark}, {-W - 0.5, EAVES - 0.4, brick_dark}});
		Extrude(out.steel, a, from, to, 4, {{-0.5, RIDGE - 0.1, DARK_STEEL}, {-0.5, RIDGE + 0.5, DARK_STEEL}, {0.5, RIDGE + 0.5, DARK_STEEL}, {0.5, RIDGE - 0.1, DARK_STEEL}});
		for (bool far_end : {false, true}) {
			const Frame f = Frame::OnTrack(a.AtStation(far_end ? to : from));
			const Vec3 n = f.forward * (far_end ? 1.0 : -1.0);
			for (double out_of_wall : {0.0, 0.25}) {
				const double z = (far_end ? 1 : -1) * (0.02 - out_of_wall);
				const Vec3 face = out_of_wall == 0 ? n : n * -1;
				out.matte.AddQuad(f.At(-W, EAVES - 0.6, z), f.At(W, EAVES - 0.6, z), f.At(W, EAVES, z), f.At(-W, EAVES, z), face, cream);
				const uint32_t v = out.matte.AddVertex(f.At(-W, EAVES, z), face, brick);
				out.matte.AddVertex(f.At(W, EAVES, z), face, brick);
				out.matte.AddVertex(f.At(0, RIDGE - 0.15, z), face, brick);
				out.matte.AddTriangle(v, v + 1, v + 2);
			}
		}
		const int windows = 11;
		for (int i = 0; i < windows; i++) {
			const Frame f = Frame::OnTrack(a.AtStation(from + (to - from) * (i + 0.5) / windows));
			for (double side : {-1.0, 1.0}) {
				const double x = side * W;
				AddBox(out.glass, f, {std::min(x, x + side * 0.03), 1.5, -1.3}, {std::max(x, x + side * 0.03), 4.2, 1.3}, glass);
				AddBox(out.matte, f, {std::min(x, x + side * 0.12), 4.2, -1.5}, {std::max(x, x + side * 0.12), 4.5, 1.5}, cream);
				AddBox(out.matte, f, {std::min(x, x + side * 0.12), 1.3, -1.5}, {std::max(x, x + side * 0.12), 1.5, 1.5}, cream);
				for (double z : {-0.45, 0.45}) AddBox(out.steel, f, {std::min(x, x + side * 0.06), 1.5, z - 0.04}, {std::max(x, x + side * 0.06), 4.2, z + 0.04}, DARK_STEEL);
				/* Buttresses between the windows. */
				AddBox(out.matte, f, {std::min(x, x + side * 0.35), -1.6, 2.9}, {std::max(x, x + side * 0.35), EAVES - 0.7, 3.5}, brick_dark);
			}
		}
		return out;
	}

	/* Platform, from the track outward. */
	const double side = facility.side;
	constexpr double TOP = 0.75, NEAR_EDGE = 1.75, FAR_EDGE = 6.2;
	auto strip = [&](double x0, double x1, double y0, double y1, Colour colour) {
		/* Points run from left to right, so mirror them for a platform on the left. */
		if (side > 0) {
			Extrude(out.matte, a, from, to, 2, {{x0, y0, colour}, {x0, y1, colour}, {x1, y1, colour}, {x1, y0, colour}});
		} else {
			Extrude(out.matte, a, from, to, 2, {{-x1, y0, colour}, {-x1, y1, colour}, {-x0, y1, colour}, {-x0, y0, colour}});
		}
	};
	const double bottom = std::min(-1.8, LowestBeside(world.Ground(), a, from, to, side * FAR_EDGE) - 0.8);
	strip(NEAR_EDGE + 0.2, FAR_EDGE, bottom, TOP, paving);
	strip(NEAR_EDGE, NEAR_EDGE + 0.55, 0.35, TOP + 0.02, edge);
	for (double s : {from, to}) {
		const Frame f = Frame::OnTrack(a.AtStation(s));
		AddBox(out.matte, f, {std::min(side * NEAR_EDGE, side * FAR_EDGE), bottom, -0.15}, {std::max(side * NEAR_EDGE, side * FAR_EDGE), TOP + 0.01, 0.15}, STONE);
	}

	/* Canopy on iron posts over the middle, with a patterned edge. */
	const double middle = (from + to) / 2;
	auto across = [side](const Frame &f, double x, double y, double z) { return f.At(side * x, y, z); };
	constexpr double BAY = 6;
	for (int i = -3; i < 3; i++) {
		const Frame f0 = Frame::OnTrack(a.AtStation(middle + i * BAY)), f1 = Frame::OnTrack(a.AtStation(middle + (i + 1) * BAY));
		for (double lift : {0.0, 0.12}) {
			const Vec3 n = f0.up * (lift > 0 ? 1.0 : -1.0);
			out.matte.AddQuad(across(f0, 2.1, 4.5 + lift, 0), across(f1, 2.1, 4.5 + lift, 0), across(f1, 4.2, 3.9 + lift, 0), across(f0, 4.2, 3.9 + lift, 0), n, copper);
			out.matte.AddQuad(across(f0, 4.2, 3.9 + lift, 0), across(f1, 4.2, 3.9 + lift, 0), across(f1, 6.0, 4.4 + lift, 0), across(f0, 6.0, 4.4 + lift, 0), n, copper);
		}
		constexpr int TEETH = 12;
		for (int t = 0; t < TEETH; t++) {
			const Vec3 step = (f1.origin - f0.origin) * (1.0 / TEETH);
			const Vec3 p = across(f0, 2.1, 4.5, 0) + step * t;
			AddBox(out.matte, {p, f0.right, f0.up, f0.forward}, {-0.03, t % 2 == 0 ? -0.55 : -0.32, 0}, {0.03, 0.1, BAY / TEETH}, t % 2 == 0 ? cream : copper);
		}
	}
	for (int i = -3; i <= 3; i++) {
		const Frame f = Frame::OnTrack(a.AtStation(middle + i * BAY));
		AddCylinder(out.steel, across(f, 4.2, TOP, 0), across(f, 4.2, 3.95, 0), 0.10, 0.08, 10, DARK_STEEL);
		out.steel.AddBeam(across(f, 4.2, 3.0, 0), across(f, 2.3, 4.4, 0), 0.07, 0.09, DARK_STEEL);
		out.steel.AddBeam(across(f, 4.2, 3.0, 0), across(f, 5.8, 4.3, 0), 0.07, 0.09, DARK_STEEL);
	}
	/* Brick office, lamps and benches. */
	const Frame office = Frame::OnTrack(a.AtStation(middle + 24));
	auto box = [&](MeshData &mesh, const Frame &f, Vec3 lo, Vec3 hi, Colour colour) { AddBox(mesh, f, {std::min(side * lo.x, side * hi.x), lo.y, lo.z}, {std::max(side * lo.x, side * hi.x), hi.y, hi.z}, colour); };
	box(out.matte, office, {3.7, TOP, -4}, {6.2, 3.7, 4}, brick);
	box(out.matte, office, {3.4, 3.7, -4.4}, {6.4, 3.95, 4.4}, copper);
	for (double z : {-2.6, 0.9, 2.7}) box(out.glass, office, {3.66, 1.6, z - 0.5}, {3.72, 3.0, z + 0.5}, glass);
	box(out.matte, office, {3.64, TOP, -1.3}, {3.72, 2.9, -0.3}, {0.05f, 0.12f, 0.09f});
	for (double at : {-32.0, -24.0, 32.0}) {
		const Frame f = Frame::OnTrack(a.AtStation(middle + at));
		AddCylinder(out.steel, across(f, 5.6, TOP, 0), across(f, 5.6, 4.6, 0), 0.07, 0.05, 8, DARK_STEEL);
		box(out.steel, f, {5.35, 4.6, -0.2}, {5.85, 5.0, 0.2}, cream);
	}
	for (int i : {-2, 0, 2}) {
		const Frame f = Frame::OnTrack(a.AtStation(middle + i * BAY + 3));
		box(out.matte, f, {4.7, TOP + 0.4, -0.9}, {5.2, TOP + 0.48, 0.9}, SLEEPER * 1.6f);
		box(out.matte, f, {5.2, TOP + 0.4, -0.9}, {5.27, TOP + 0.95, 0.9}, SLEEPER * 1.6f);
		for (double z : {-0.8, 0.8}) box(out.steel, f, {4.75, TOP, z - 0.04}, {5.2, TOP + 0.4, z + 0.04}, DARK_STEEL);
	}
	return out;
}

/** @param step Metres between the points that get a colour. Finer patterns are left out. */
static Colour GroundColour(const GroundView &view, Vec2 p, double height, double slope, double step)
{
	const double patch = ValueNoise(p * (1 / 46.0), 11) * 0.5 + ValueNoise(p * (1 / 13.0), 12) * 0.3 + ValueNoise(p * (1 / 4.1), 13) * 0.2;
	const double broad = ValueNoise(p * (1 / 210.0), 14);
	const Colour lush{0.155f, 0.245f, 0.042f}, dry{0.285f, 0.285f, 0.072f}, dark{0.095f, 0.170f, 0.036f};
	Colour c = Mix(lush, dry, 0.30 + patch * 0.42 + broad * 0.26);
	c = Mix(c, dark, std::clamp(-patch * 0.7 + 0.05, 0.0, 0.5));

	const Land &land = *view.land;
	const bool planned = land.Plan() != nullptr;
	const GroundCover cover = planned ? view.CoverAt(p) : GroundCover::Grass;
	double above = height - World::WATER_LEVEL;
	if (planned) {
		if (step < 32) c = Mix(c, {0.105f, 0.150f, 0.036f}, std::clamp((land.Wood(p) - 0.15) * 2.5, 0.0, 0.6)); // Shade of trees.
		const std::optional<double> water = land.WaterAt(p);
		if (water.has_value()) {
			above = height - *water;
		} else {
			/* Rivers and lakes can be higher than the sea. */
			if (above > 2) above = 2;
			switch (cover) {
				case GroundCover::Shore: above = std::min(above, 0.35); break;
				case GroundCover::Rough: c = Mix(c, {0.27f, 0.245f, 0.105f}, 0.35 + patch * 0.4); break;
				case GroundCover::Rocks: c = Mix(c, {0.38f, 0.345f, 0.285f}, std::clamp(0.5 + patch * 1.2, 0.0, 1.0)); break;
				case GroundCover::Field:
					if (const FarmField *field = view.FieldAt(p); field != nullptr) {
						static constexpr Colour CROPS[] = {{0.27f, 0.155f, 0.078f}, {0.27f, 0.19f, 0.085f}, {0.20f, 0.245f, 0.055f}, {0.15f, 0.28f, 0.045f}, {0.175f, 0.31f, 0.050f}, {0.32f, 0.34f, 0.065f}, {0.52f, 0.40f, 0.09f}, {0.60f, 0.43f, 0.10f}, {0.42f, 0.30f, 0.11f}};
						const Vec2 along = field->corners[1] - field->corners[0];
						const double across = Cross(along * (1 / Length(along)), p);
						const double row = step > 2 ? 0.5 : 0.5 + 0.5 * std::sin(across * 1.55);
						c = CROPS[std::min<size_t>(field->crop, std::size(CROPS) - 1)] * static_cast<float>(0.88 + 0.18 * row + patch * 0.12);
					}
					break;
				default: break;
			}
		}
	}

	if (planned) {
		/* Sand with ripples, where it is dry. */
		const double sand = land.DesertAt(p);
		if (sand > 0) {
			const double ripple = step > 4 ? 0.5 : 0.5 + 0.5 * std::sin((p.x * 0.4 + p.z) * 0.9 + broad * 12);
			c = Mix(c, Mix({0.50f, 0.36f, 0.19f}, {0.42f, 0.27f, 0.14f}, 0.5 + patch * 0.9) * static_cast<float>(0.95 + 0.07 * ripple), std::clamp(sand * 1.25 + patch * 0.15, 0.0, 1.0) * (cover == GroundCover::Field ? 0.25 : 1));
		}
	}

	/* Fields on the open valley floor, with slightly different crops. */
	double away = 0;
	if (!planned) (void)land.NearestRiver(p, away);
	away = std::abs(away);
	if (away > 150 && away < 420 && slope < 0.12) {
		const double angle = 0.32;
		const double u = p.x * std::cos(angle) + p.z * std::sin(angle), v = -p.x * std::sin(angle) + p.z * std::cos(angle);
		const int fu = static_cast<int>(std::floor(u / 145)), fv = static_cast<int>(std::floor(v / 95));
		const double kind = Hash01(static_cast<uint32_t>(fu + 1000), static_cast<uint32_t>(fv + 1000));
		const double eu = u / 145 - fu, ev = v / 95 - fv;
		const double edge = std::min({eu * 145, (1 - eu) * 145, ev * 95, (1 - ev) * 95});
		if (kind < 0.62 && edge > 3) {
			const double row = step > 2 ? 0.5 : 0.5 + 0.5 * std::sin(v * 1.55);
			Colour crop = kind < 0.2 ? Colour{0.57f, 0.41f, 0.10f} : (kind < 0.4 ? Colour{0.21f, 0.31f, 0.050f} : Colour{0.27f, 0.165f, 0.085f});
			const double fade = std::clamp((edge - 3) / 3, 0.0, 1.0) * std::clamp((away - 150) / 25, 0.0, 1.0) * std::clamp((420 - away) / 25, 0.0, 1.0);
			c = Mix(c, crop * static_cast<float>(0.88 + 0.18 * row + patch * 0.12), fade * 0.9);
		} else if (kind < 0.62) {
			c = Mix(c, dark, 0.65);
		}
	}

	/* Bare soil and rock on slopes, and mud and gravel by the water. */
	const Colour soil{0.34f, 0.205f, 0.105f}, rock{0.40f, 0.355f, 0.285f}, gravel{0.46f, 0.375f, 0.235f}, mud{0.165f, 0.130f, 0.075f};
	c = Mix(c, soil, std::clamp((slope - 0.42 + patch * 0.14) * 4, 0.0, 0.85));
	c = Mix(c, rock, std::clamp((slope - 0.85) * 3, 0.0, 0.9));
	c = Mix(c, gravel, std::clamp((0.75 + patch * 0.5 - above) * 1.6, 0.0, 1.0));
	c = Mix(c, mud, std::clamp((0.08 - above) * 2, 0.0, 1.0));
	/* Trees that are too far away to draw. */
	if (step >= 32) c = Mix(c, {0.080f, 0.130f, 0.032f}, std::clamp((land.Wood(p) - 0.2) * 3, 0.0, 0.7) * std::clamp((above - 2) / 3, 0.0, 1.0));
	if (planned && !land.WaterAt(p).has_value()) {
		const double snow = land.SnowAt(p, height);
		if (snow > 0) c = Mix(c, {0.74f, 0.78f, 0.84f}, std::clamp(snow * 1.35 - 0.12 + patch * 0.5 - std::max(0.0, slope - 0.7), 0.0, 0.97));
	}
	/* Nobody can build outside the map. */
	const double outside = std::max({-p.x, -p.z, p.x - land.CellsX() * Land::SPACING, p.z - land.CellsZ() * Land::SPACING});
	if (outside > 0) c = Mix(c, {0.115f, 0.125f, 0.115f}, 0.5);
	return c;
}

/** A tree for the distance, with the size and colours of the real ones. */
static void AddCrown(MeshData &mesh, const Tree &tree, double ground, int detail, double scale)
{
	const double s = tree.size * scale;
	const Vec3 at{tree.pos.x, ground, tree.pos.z};
	const uint32_t seed = static_cast<uint32_t>(tree.pos.x * 7 + tree.pos.z * 131) % 64;
	const float light = 1.25f + 0.4f * static_cast<float>(Hash01(seed, 3));
	switch (tree.kind) {
		case 0: AddLeaves(mesh, at + Vec3{0, 4.4 * s, 0}, {2.1 * s, 2.5 * s, 2.1 * s}, Colour{0.18f, 0.22f, 0.085f} * light, seed, detail); break;
		case 1: AddLeaves(mesh, at + Vec3{0, 5.9 * s, 0}, {3.3 * s, 3.2 * s, 3.3 * s}, Colour{0.09f, 0.13f, 0.03f} * light, seed, detail); break;
		case 3: case 4:
			AddCylinder(mesh, at + Vec3{0, 1.6 * s, 0}, at + Vec3{0, 10.5 * s, 0}, (tree.kind == 3 ? 1.9 : 2.4) * s, 0.05, 5, Colour{0.030f, 0.065f, 0.032f} * light, false);
			break;
		case 5: AddLeaves(mesh, at + Vec3{0, 8.2 * s, 0}, {2.3 * s, 0.9 * s, 2.3 * s}, Colour{0.09f, 0.16f, 0.035f} * light, seed, detail); break;
		case 6: AddLeaves(mesh, at + Vec3{0, 7.2 * s, 0}, {3.4 * s, 3.4 * s, 3.4 * s}, Colour{0.035f, 0.095f, 0.022f} * light, seed, detail); break;
		case 7: AddCylinder(mesh, at, at + Vec3{0, 4.2 * s, 0}, 0.35 * s, 0.3 * s, 5, Colour{0.07f, 0.14f, 0.045f} * light, false); break;
		case 8: AddLeaves(mesh, at + Vec3{0, 3.4 * s, 0}, {2.0 * s, 1.7 * s, 2.0 * s}, Colour{0.08f, 0.16f, 0.03f} * light, seed, detail); break;
		case 9: AddLeaves(mesh, at + Vec3{0, 7.0 * s, 0}, {2.2 * s, 2.6 * s, 2.2 * s}, Colour{0.07f, 0.135f, 0.035f} * light, seed, detail); break;
		case 10: AddCylinder(mesh, at, at + Vec3{0, 7.6 * s, 0}, 0.35 * s, 0.35 * s, 5, Colour{0.76f, 0.35f, 0.33f} * light, true); break;
		case 11: AddLeaves(mesh, at + Vec3{0, 6.6 * s, 0}, {2.0 * s, 2.0 * s, 0.6 * s}, Colour{0.75f, 0.20f, 0.15f} * light, seed, detail); break;
		case 12: AddLeaves(mesh, at + Vec3{0, 5.3 * s, 0}, {2.1 * s, 1.8 * s, 2.1 * s}, Colour{0.75f, 0.36f, 0.50f} * light, seed, detail); break;
		default: AddLeaves(mesh, at + Vec3{0, 7.0 * s, 0}, {1.3 * s, 6.0 * s, 1.3 * s}, Colour{0.09f, 0.137f, 0.037f} * light, seed, detail); break;
	}
}

/** Hedges, fences and walls around the fields in a tile. */
static void AddFences(MeshData &mesh, const GroundView &view, TileKey key)
{
	const double size = key.Size(), x0 = key.x * size, z0 = key.z * size;
	for (const FarmField &field : view.fields) {
		if (field.fence == 0 || field.gone) continue;
		if (Distance((field.corners[0] + field.corners[2]) * 0.5, {x0 + size / 2, z0 + size / 2}) > size + 400) continue;
		for (size_t side = 0; side < 4; side++) {
			const Vec2 a = field.corners[side], b = field.corners[(side + 1) % 4];
			const double length = Distance(a, b);
			const int count = std::max(1, static_cast<int>(length / 6));
			for (int i = 0; i < count; i++) {
				const Vec2 p = a + (b - a) * (static_cast<double>(i) / count), q = a + (b - a) * (static_cast<double>(i + 1) / count), mid = (p + q) * 0.5;
				if (mid.x < x0 || mid.z < z0 || mid.x >= x0 + size || mid.z >= z0 + size) continue;
				if (field.fence == 2 && side == 0 && i == count / 2) continue; // The gate.
				const int cx = static_cast<int>(std::floor(mid.x / Land::SPACING + 0.5)), cz = static_cast<int>(std::floor(mid.z / Land::SPACING + 0.5));
				if (view.IsLocked(cx, cz) || view.land->WaterAt(cx, cz).has_value()) continue;
				const Vec3 low = Up3(p, view.HeightAt(p)), high = Up3(q, view.HeightAt(q));
				if (field.fence == 1 || field.fence == 2 || field.fence == 5) {
					const double tall = field.fence == 5 ? 2.2 : 1.3;
					const float light = 0.85f + 0.3f * static_cast<float>(Hash01(static_cast<uint32_t>(i), static_cast<uint32_t>(side)));
					mesh.AddBeam(low + Vec3{0, tall / 2 - 0.2, 0}, high + Vec3{0, tall / 2 - 0.2, 0}, 1.1, tall + 0.4, Colour{0.055f, 0.09f, 0.025f} * light);
				} else if (field.fence == 4) {
					mesh.AddBeam(low + Vec3{0, 0.4, 0}, high + Vec3{0, 0.4, 0}, 0.45, 1.2, STONE_DARK);
				} else {
					const Colour wood = field.fence == 3 ? Colour{0.16f, 0.115f, 0.075f} : Colour{0.32f, 0.31f, 0.29f};
					for (double y : {0.55, 1.05}) mesh.AddBeam(low + Vec3{0, y, 0}, high + Vec3{0, y, 0}, 0.06, 0.12, wood);
					mesh.AddBeam(low + Vec3{0, -0.3, 0}, low + Vec3{0, 1.25, 0}, 0.13, 0.13, wood);
				}
			}
		}
	}
}

TileModel BuildTile(const GroundView &view, TileKey key)
{
	TileModel model;
	MeshData &mesh = model.ground;
	const Land &land = *view.land;
	constexpr int N = LandBlock::CELLS, WIDE = N + 3;
	const int step = key.Blocks(), x0 = key.x * N * step, z0 = key.z * N * step;
	const double spacing = step * Land::SPACING;

	/* One more row on each side, for the normals. */
	std::vector<double> heights(WIDE * WIDE);
	for (int j = 0; j < WIDE; j++) {
		for (int i = 0; i < WIDE; i++) {
			const int x = x0 + (i - 1) * step, z = z0 + (j - 1) * step;
			double h = view.SampleHeight(x, z);
			if (step >= 8) {
				/* Large triangles would jump over a river, so make its bed wide enough for them. */
				double away = INFINITY;
				if (land.Plan() == nullptr) {
					(void)land.NearestRiver({x * Land::SPACING, z * Land::SPACING}, away);
				} else {
					const int half = step / 2;
					for (const auto &[ax, az] : {std::pair(0, 0), {half, half}, {-half, half}, {half, -half}, {-half, -half}}) {
						if (const std::optional<double> water = land.WaterAt(x + ax, z + az); water.has_value()) h = std::min(h, *water - 1.0);
					}
				}
				if (std::abs(away) < Land::RIVER_HALF_WIDTH + spacing * 1.3) h = std::min(h, Land::WATER_LEVEL - 1.5);
			}
			heights[j * WIDE + i] = h;
		}
	}
	mesh.vertices.reserve((N + 1) * (N + 5));
	mesh.indices.reserve((N * N + 4 * N) * 6);
	for (int j = 0; j <= N; j++) {
		for (int i = 0; i <= N; i++) {
			const int at = (j + 1) * WIDE + i + 1;
			const double dx = (heights[at + 1] - heights[at - 1]) / (2 * spacing), dz = (heights[at + WIDE] - heights[at - WIDE]) / (2 * spacing);
			const int x = x0 + i * step, z = z0 + j * step;
			const Vec2 p{x * Land::SPACING, z * Land::SPACING};
			Colour c = GroundColour(view, p, view.SampleHeight(x, z), std::sqrt(dx * dx + dz * dz), spacing);
			if (view.IsLocked(x, z)) c = Mix(c, {0.20f, 0.17f, 0.125f}, 0.55);
			mesh.AddVertex({p.x, heights[at], p.z}, Normalise({-dx, 1, -dz}), c, p.x / 8, p.z / 8);
		}
	}
	for (int j = 0; j < N; j++) {
		for (int i = 0; i < N; i++) {
			const uint32_t v = static_cast<uint32_t>(j * (N + 1) + i);
			/* The same diagonal as Terrain::HeightAt(). */
			mesh.indices.insert(mesh.indices.end(), {v, v + 1, v + N + 2, v, v + N + 2, v + N + 1});
		}
	}
	/* A skirt hides the gaps beside a tile with larger triangles. */
	for (int side = 0; side < 4; side++) {
		auto edge = [side](int k) { return static_cast<uint32_t>(side == 0 ? k : side == 1 ? k * (N + 1) + N : side == 2 ? N * (N + 1) + N - k : (N - k) * (N + 1)); };
		for (int k = 0; k <= N; k++) {
			MeshData::Vertex v = mesh.vertices[edge(k)];
			v.pos[1] -= static_cast<float>(1 + spacing);
			mesh.vertices.push_back(v);
			if (k == 0) continue;
			const uint32_t low = static_cast<uint32_t>(mesh.vertices.size()) - 1, a = edge(k - 1), b = edge(k);
			mesh.indices.insert(mesh.indices.end(), {a, low - 1, low, a, low, b});
		}
	}

	if (key.level <= 2 && land.Plan() != nullptr) AddFences(model.crowns, view, key);
	if (key.level > 3) return model;
	for (int bz = key.z * step; bz < (key.z + 1) * step; bz++) {
		for (int bx = key.x * step; bx < (key.x + 1) * step; bx++) {
			uint32_t number = 0;
			for (const Tree &t : view.TreesIn(bx, bz)) {
				number++;
				const double ground = view.HeightAt(t.pos);
				if (key.level <= 1) {
					const double turn = t.pos.x * 1.7 + t.pos.z * 2.3;
					model.trees.push_back({Frame::Upright({t.pos.x, ground, t.pos.z}, std::fmod(turn, 2 * PI)), t.size, t.kind, static_cast<uint8_t>(static_cast<int>(std::abs(turn)) % TREE_VARIANTS)});
				} else if (key.level == 2 || number % 2 == 0) {
					AddCrown(model.crowns, t, ground, key.level == 2 ? 4 : 3, key.level == 2 ? 1.0 : 1.3);
				}
			}
		}
	}
	return model;
}

MeshData BuildRiverMesh(const Land &land, int river, double from, double to)
{
	MeshData mesh;
	constexpr int ACROSS = 4;
	constexpr double HALF = World::RIVER_HALF_WIDTH + 7, STEP = 16;
	const int rows = static_cast<int>(std::lround((to - from) / STEP));
	for (int r = 0; r <= rows; r++) {
		const double x = from + r * STEP;
		const Vec2 c{x, land.RiverCentre(river, x)};
		const double slope = (land.RiverCentre(river, x + 2) - land.RiverCentre(river, x - 2)) / 4;
		const Vec2 side = LeftOf(Vec2{1, slope} * (1 / std::sqrt(1 + slope * slope)));
		for (int k = 0; k <= ACROSS; k++) {
			const Vec2 p = c + side * (HALF * (2.0 * k / ACROSS - 1));
			mesh.AddVertex(Up3(p, World::WATER_LEVEL), {0, 1, 0}, {}, x / 14, k * (2 * HALF / 14) / ACROSS);
		}
	}
	for (int r = 0; r < rows; r++) {
		for (uint32_t k = 0; k < ACROSS; k++) {
			const uint32_t v = static_cast<uint32_t>(r) * (ACROSS + 1) + k;
			mesh.AddTriangle(v, v + 1, v + ACROSS + 2);
			mesh.AddTriangle(v, v + ACROSS + 2, v + ACROSS + 1);
		}
	}
	return mesh;
}

MeshData BuildPlanRibbon(const TrackPlan &plan) { return BuildRibbon(plan.alignment, plan.spans, plan.issues, 0.55, 1.9); }
MeshData BuildRoadRibbon(const RoadPlan &plan) { return plan.shape == nullptr ? MeshData{} : BuildRibbon(plan.shape->alignment, plan.shape->spans, plan.issues, 0.2, 3.5); }

MeshData BuildRibbon(const Alignment &a, const std::vector<StructureSpan> &spans, const std::vector<Issue> &issues, double inner, double outer)
{
	MeshData mesh;
	if (!a.IsValid()) return mesh;
	const double length = a.HorizontalLength();
	const int count = std::max(1, static_cast<int>(length / 2));
	for (int i = 0; i < count; i++) {
		const double s0 = length * i / count, s1 = length * (i + 1) / count, mid = (s0 + s1) / 2;
		Colour c{0.75f, 0.9f, 1.0f, 0.75f};
		if (StructureAt(spans, mid) == StructureType::Bridge) c = {1.0f, 0.72f, 0.25f, 0.8f};
		if (StructureAt(spans, mid) == StructureType::Tunnel) c = {0.72f, 0.5f, 1.0f, 0.8f};
		for (const Issue &issue : issues) {
			if (issue.type != IssueType::Money && s1 >= issue.from - 2 && s0 <= issue.to + 2) c = {1.0f, 0.10f, 0.06f, 0.9f};
		}
		const Frame f0 = Frame::OnTrack(a.AtStation(s0)), f1 = Frame::OnTrack(a.AtStation(s1));
		for (double side : {-1.0, 1.0}) {
			const double in = side * inner, out = side * outer;
			mesh.AddQuad(f0.At(in, 0.35, 0), f0.At(out, 0.35, 0), f1.At(out, 0.35, 0), f1.At(in, 0.35, 0), {0, 1, 0}, c);
		}
	}
	return mesh;
}

MeshData BuildEarthworkOverlay(const World &world, const std::vector<TerrainChange> &changes)
{
	MeshData mesh;
	const Terrain &t = world.Ground();
	auto find = [&changes](uint32_t index) -> const TerrainChange * {
		auto it = std::lower_bound(changes.begin(), changes.end(), index, [](const TerrainChange &c, uint32_t i) { return c.index < i; });
		return it != changes.end() && it->index == index ? &*it : nullptr;
	};
	for (const TerrainChange &c : changes) {
		const int x = t.ColumnOf(c.index), z = t.RowOf(c.index);
		if (x + 1 >= t.SamplesX() || z + 1 >= t.SamplesZ() || std::abs(c.after - c.before) < 60) continue;
		Vec3 p[4];
		double top[4];
		for (uint32_t k = 0; k < 4; k++) {
			const uint32_t index = c.index + (k == 1 || k == 2 ? 1 : 0) + (k >= 2 ? static_cast<uint32_t>(t.SamplesX()) : 0);
			const TerrainChange *change = find(index);
			const double now = t.RawHeight(index) / 1000.0;
			const double after = change == nullptr ? now : change->after / 1000.0;
			top[k] = std::max(now, after) + 0.12;
			p[k] = Up3(t.SamplePos(index), top[k]);
		}
		const Colour colour = c.after > c.before ? Colour{0.95f, 0.6f, 0.2f, 0.38f} : Colour{0.25f, 0.6f, 0.95f, 0.38f};
		mesh.AddQuad(p[0], p[1], p[2], p[3], {0, 1, 0}, colour);
	}
	return mesh;
}

VehicleMeshes BuildVehicleBody(VehicleKind kind, uint8_t colour)
{
	VehicleMeshes m;
	const Frame f;
	const VehicleSpec &spec = GetVehicleSpec(kind);
	const double half = spec.length / 2 - 0.55;
	const Colour black{0.03f, 0.03f, 0.032f};

	/* Buffers and couplings reach the full length, so the vehicles touch. */
	for (double end : {-1.0, 1.0}) {
		for (double x : {-0.87, 0.87}) {
			AddCylinder(m.metal, {x, 1.05, end * half}, {x, 1.05, end * (half + 0.45)}, 0.09, 0.09, 8, black);
			AddCylinder(m.metal, {x, 1.05, end * (half + 0.45)}, {x, 1.05, end * (half + 0.53)}, 0.23, 0.23, 12, black);
		}
		AddBox(m.metal, f, {-0.07, 0.93, std::min(end * half, end * (half + 0.55))}, {0.07, 1.05, std::max(end * half, end * (half + 0.55))}, black);
	}

	if (AddRollingStock(m, kind, CompanyPaint(colour))) return m;
	if (kind == VehicleKind::Locomotive) {
		const Colour green = CompanyPaint(colour), cream{0.60f, 0.52f, 0.36f}, grey{0.12f, 0.125f, 0.13f}, glass{0.02f, 0.03f, 0.035f}, red{0.38f, 0.03f, 0.02f};
		AddBox(m.metal, f, {-1.45, 0.85, -half}, {1.45, 1.2, half}, black);
		AddBox(m.metal, f, {-1.1, 0.35, -2.2}, {1.1, 0.9, 2.2}, black);
		/* Long hood, cab and short hood. */
		AddBox(m.paint, f, {-0.95, 1.2, -half + 0.7}, {0.95, 3.35, 1.7}, green);
		AddBox(m.paint, f, {-0.96, 2.05, -half + 0.69}, {0.96, 2.25, 1.7}, cream);
		AddBox(m.paint, f, {-0.95, 1.2, 4.3}, {0.95, 2.75, half - 0.5}, green);
		AddBox(m.paint, f, {-0.96, 2.05, 4.3}, {0.96, 2.25, half - 0.49}, cream);
		AddBox(m.paint, f, {-1.45, 1.2, 1.7}, {1.45, 3.65, 4.3}, green);
		AddBox(m.paint, f, {-1.46, 2.05, 1.69}, {1.46, 2.25, 4.31}, cream);
		AddBox(m.paint, f, {-1.55, 3.65, 1.5}, {1.55, 3.85, 4.5}, grey);
		AddBox(m.paint, f, {-1.0, 3.35, -half + 0.6}, {1.0, 3.45, 1.7}, grey);
		for (double x : {-1.0, 1.0}) {
			AddBox(m.metal, f, {x * 1.2 - 0.22, 2.8, 1.68}, {x * 1.2 + 0.22, 3.45, 1.70}, glass);
			AddBox(m.metal, f, {x * 0.72 - 0.55, 2.85, 4.29}, {x * 0.72 + 0.55, 3.45, 4.32}, glass);
			AddBox(m.metal, f, {std::min(x * 1.44, x * 1.47), 2.6, 2.0}, {std::max(x * 1.44, x * 1.47), 3.4, 2.9}, glass);
			AddBox(m.metal, f, {std::min(x * 1.44, x * 1.47), 2.6, 3.1}, {std::max(x * 1.44, x * 1.47), 3.4, 4.0}, glass);
			/* Grilles, handrails and lamps. */
			for (int i = 0; i < 9; i++) AddBox(m.metal, f, {std::min(x * 0.95, x * 0.98), 2.45, -5.4 + i * 0.6}, {std::max(x * 0.95, x * 0.98), 3.15, -5.0 + i * 0.6}, black);
			AddCylinder(m.metal, {x * 1.38, 2.2, -half + 0.3}, {x * 1.38, 2.2, 1.7}, 0.025, 0.025, 6, cream, false);
			AddCylinder(m.metal, {x * 1.38, 2.2, 4.3}, {x * 1.38, 2.2, half - 0.2}, 0.025, 0.025, 6, cream, false);
			for (double z = -half + 0.3; z < half; z += 1.65) {
				if (z > 1.4 && z < 4.5) continue;
				AddCylinder(m.metal, {x * 1.38, 1.2, z}, {x * 1.38, 2.2, z}, 0.022, 0.022, 6, cream, false);
			}
			for (double z : {-half + 0.69, half - 0.48}) AddCylinder(m.metal, {x * 0.65, 1.55, z - 0.04}, {x * 0.65, 1.55, z + 0.04}, 0.13, 0.13, 12, {0.9f, 0.88f, 0.75f});
		}
		AddBox(m.paint, f, {-1.45, 0.75, half - 0.05}, {1.45, 1.25, half + 0.02}, red);
		AddBox(m.paint, f, {-1.45, 0.75, -half - 0.02}, {1.45, 1.25, -half + 0.05}, red);
		AddCylinder(m.metal, {0, 3.4, -1.5}, {0, 3.75, -1.5}, 0.2, 0.18, 12, black);
		AddCylinder(m.metal, {0, 3.45, -4.6}, {0, 3.53, -4.6}, 0.62, 0.62, 20, black);
	} else {
		const Colour brown{0.21f, 0.062f, 0.033f}, rib{0.165f, 0.046f, 0.026f};
		const auto &load = GetCargoSpec(spec.cargo).colour;
		const Colour grain{load[0], load[1], load[2]};
		AddBox(m.metal, f, {-1.35, 0.85, -half}, {1.35, 1.15, half}, black);
		const double z0 = -half + 0.35, z1 = half - 0.35, top = 3.3, floor = 1.35, inset = 1.5;
		/* Open hopper with sloping ends. */
		for (double x : {-1.42, 1.42}) {
			const Vec3 out{x > 0 ? 1.0 : -1.0, 0, 0};
			m.paint.AddQuad({x, top, z0}, {x, top, z1}, {x, floor, z1 - inset}, {x, floor, z0 + inset}, out, brown);
			m.paint.AddQuad({x * 0.95, top, z0}, {x * 0.95, top, z1}, {x * 0.95, floor, z1 - inset}, {x * 0.95, floor, z0 + inset}, out * -1, brown);
			AddBox(m.paint, f, {x - 0.09, top - 0.1, z0}, {x + 0.09, top + 0.05, z1}, rib);
			for (int i = 0; i < 7; i++) {
				const double z = z0 + inset + 0.15 + (z1 - z0 - 2 * inset - 0.3) * i / 6;
				AddBox(m.paint, f, {x - 0.08, 1.1, z - 0.06}, {x + 0.08, top - 0.1, z + 0.06}, rib);
			}
		}
		for (double end : {-1.0, 1.0}) {
			const double zt = end > 0 ? z1 : z0, zb = zt - end * inset;
			const Vec3 n = Normalise({0, -inset, end * (top - floor)});
			m.paint.AddQuad({-1.42, top, zt}, {1.42, top, zt}, {1.42, floor, zb}, {-1.42, floor, zb}, n, brown);
			AddBox(m.paint, f, {-1.5, top - 0.1, zt - 0.08}, {1.5, top + 0.05, zt + 0.08}, rib);
			for (double x : {-1.2, 1.2}) m.metal.AddBeam({x, 1.15, zt - end * 0.1}, {x, top - 0.1, zt - end * 0.02}, 0.09, 0.09, black);
		}
		AddBox(m.paint, f, {-0.9, 0.7, -2.2}, {0.9, 1.35, 2.2}, rib);
		/* A load that is heaped along the middle. */
		const int steps = 14;
		for (int i = 0; i < steps; i++) {
			const double a0 = z0 + 0.1 + (z1 - z0 - 0.2) * i / steps, a1 = z0 + 0.1 + (z1 - z0 - 0.2) * (i + 1) / steps;
			auto crown = [&](int k) { return 3.05 + 0.42 * std::sin(PI * k / steps) + 0.05 * Hash01(static_cast<uint32_t>(k)); };
			for (double x : {-1.33, 1.33}) {
				m.load.AddQuad({0, crown(i), a0}, {0, crown(i + 1), a1}, {x, 3.0, a1}, {x, 3.0, a0}, Normalise({x * 0.25, 1, 0}), grain);
			}
		}
	}
	return m;
}

MeshData BuildBogie()
{
	MeshData m;
	const Frame f;
	const Colour black{0.035f, 0.035f, 0.037f}, dust{0.09f, 0.07f, 0.055f};
	for (double x : {-1.0, 1.0}) {
		AddBox(m, f, {x - 0.08, 0.42, -WHEELBASE / 2 - 0.35}, {x + 0.08, 0.68, WHEELBASE / 2 + 0.35}, black);
		for (double z : {-WHEELBASE / 2, WHEELBASE / 2}) AddBox(m, f, {x - 0.14, 0.3, z - 0.17}, {x + 0.14, 0.62, z + 0.17}, dust);
		for (double z : {-0.25, 0.0, 0.25}) AddCylinder(m, {x, 0.3, z}, {x, 0.62, z}, 0.09, 0.09, 8, dust);
		AddBox(m, f, {x - 0.12, 0.2, -0.4}, {x + 0.12, 0.31, 0.4}, black);
	}
	AddBox(m, f, {-1.0, 0.5, -0.25}, {1.0, 0.85, 0.25}, black);
	return m;
}

MeshData BuildWheelset()
{
	MeshData m;
	const Colour face{0.10f, 0.075f, 0.06f}, tread{0.55f, 0.55f, 0.56f};
	AddCylinder(m, {-0.75, 0, 0}, {0.75, 0, 0}, 0.08, 0.08, 10, face);
	for (double x : {-1.0, 1.0}) {
		/* The tread runs on the rail head, and the flange hangs inside it. */
		AddCylinder(m, {x * 0.70, 0, 0}, {x * 0.81, 0, 0}, WHEEL_RADIUS, WHEEL_RADIUS, 24, tread, false);
		AddCylinder(m, {x * 0.67, 0, 0}, {x * 0.70, 0, 0}, WHEEL_RADIUS + 0.03, WHEEL_RADIUS + 0.03, 24, face);
		AddCylinder(m, {x * 0.70, 0, 0}, {x * 0.80, 0, 0}, WHEEL_RADIUS - 0.05, WHEEL_RADIUS - 0.05, 24, face);
		/* Spokes make the rotation visible. */
		for (int i = 0; i < 3; i++) {
			const double a = PI * i / 3;
			const Vec3 d{0, std::cos(a) * 0.38, std::sin(a) * 0.38};
			m.AddBeam(Vec3{x * 0.805, 0, 0} - d, Vec3{x * 0.805, 0, 0} + d, 0.02, 0.07, {0.16f, 0.13f, 0.11f});
		}
	}
	return m;
}

void AddWindow(BuildingModel &m, Vec3 centre, Vec3 out, double width, double height)
{
	const Vec3 side = Cross({0, 1, 0}, out);
	const Colour frame{0.62f, 0.58f, 0.50f}, glass{0.025f, 0.035f, 0.045f};
	auto quad = [&](MeshData &mesh, double w, double h, double depth, Colour c) {
		const Vec3 o = centre + out * depth;
		mesh.AddQuad(o + side * -w + Vec3{0, -h, 0}, o + side * w + Vec3{0, -h, 0}, o + side * w + Vec3{0, h, 0}, o + side * -w + Vec3{0, h, 0}, out, c);
	};
	quad(m.walls, width / 2 + 0.1, height / 2 + 0.1, 0.03, frame);
	quad(m.glass, width / 2, height / 2, 0.05, glass);
	Frame f;
	f.origin = centre + Vec3{0, -height / 2 - 0.12, 0};
	f.right = side;
	f.forward = out;
	AddBox(m.walls, f, {-width / 2 - 0.15, -0.08, 0}, {width / 2 + 0.15, 0.04, 0.16}, frame);
}

void AddGabled(BuildingModel &m, double hx, double hz, double eaves, double ridge, Colour wall, Colour roof)
{
	const Frame f;
	const Colour plinth = wall * 0.6f;
	AddBox(m.walls, f, {-hx, -1.5, -hz}, {hx, eaves, hz}, wall);
	AddBox(m.walls, f, {-hx - 0.08, -1.5, -hz - 0.08}, {hx + 0.08, 0.5, hz + 0.08}, plinth);
	for (double z : {-hz, hz}) {
		const Vec3 n{0, 0, z > 0 ? 1.0 : -1.0};
		const uint32_t v = m.walls.AddVertex({-hx, eaves, z}, n, wall);
		m.walls.AddVertex({hx, eaves, z}, n, wall);
		m.walls.AddVertex({0, ridge, z}, n, wall);
		m.walls.AddTriangle(v, v + 1, v + 2);
	}
	const double over = 0.45;
	const double drop = (ridge - eaves) / hx * over;
	for (double x : {-1.0, 1.0}) {
		const Vec3 n = Normalise({x * (ridge - eaves), hx, 0});
		const Vec3 a{0, ridge + 0.16, -hz - over}, b{0, ridge + 0.16, hz + over}, c{x * (hx + over), eaves - drop + 0.16, hz + over}, d{x * (hx + over), eaves - drop + 0.16, -hz - over};
		m.roof.AddQuad(a, b, c, d, n, roof);
		const Vec3 down{0, -0.18, 0};
		m.roof.AddQuad(a + down, b + down, c + down, d + down, n * -1, roof * 0.5f);
		m.roof.AddQuad(c, d, d + down, c + down, {x, 0, 0}, roof * 0.7f);
		m.roof.AddQuad(b, c, c + down, b + down, {0, 0, 1}, roof * 0.7f);
		m.roof.AddQuad(a, d, d + down, a + down, {0, 0, -1}, roof * 0.7f);
	}
	AddBox(m.roof, f, {-0.14, ridge + 0.08, -hz - over}, {0.14, ridge + 0.28, hz + over}, roof * 0.75f);
}

BuildingModel BuildBuilding(const Building &b, uint32_t variant)
{
	BuildingModel m;
	const Frame f;
	/* Along the heading is z in the model. */
	const double hx = b.half_size.z, hz = b.half_size.x;
	const float shade = static_cast<float>(0.88 + 0.24 * Hash01(variant, 3));
	const Colour brick = Mix({0.42f, 0.265f, 0.175f}, {0.50f, 0.38f, 0.27f}, Hash01(variant, 4)) * shade;
	const Colour copper{0.17f, 0.36f, 0.30f}, tile{0.21f, 0.085f, 0.055f}, slate{0.085f, 0.095f, 0.11f};

	switch (b.kind) {
		case BuildingKind::House: {
			AddGabled(m, hx, hz, b.height, b.height + 3.3, brick, Hash01(variant, 5) < 0.6 ? tile : slate);
			for (double x : {-1.0, 1.0}) {
				for (double y : {1.75, 4.2}) {
					for (double z : {-0.62, 0.62}) AddWindow(m, {x * hx, y, z * hz}, {x, 0, 0}, 1.1, 1.35);
				}
			}
			for (double z : {-1.0, 1.0}) {
				for (double x : {-0.5, 0.5}) AddWindow(m, {x * hx, 4.2, z * hz}, {0, 0, z}, 0.95, 1.3);
				AddWindow(m, {0, 6.6, z * hz}, {0, 0, z}, 0.7, 0.9);
			}
			const double door = Hash01(variant, 6) < 0.5 ? 1 : -1;
			AddBox(m.walls, f, {std::min(door * hx, door * (hx + 0.08)), 0.1, -0.5}, {std::max(door * hx, door * (hx + 0.08)), 2.3, 0.5}, Mix({0.03f, 0.09f, 0.10f}, {0.20f, 0.03f, 0.02f}, Hash01(variant, 7)));
			AddBox(m.walls, f, {-0.35, b.height + 1.5, hz * 0.55}, {0.35, b.height + 4.5, hz * 0.55 + 0.7}, brick * 0.8f);
			break;
		}

		case BuildingKind::Mill: {
			const Colour mill = Colour{0.40f, 0.235f, 0.155f};
			AddGabled(m, hx, hz, b.height, b.height + 6, mill, copper);
			for (int floor = 0; floor < 4; floor++) {
				const double y = 2.6 + floor * 3.9;
				for (int i = 0; i < 8; i++) {
					for (double x : {-1.0, 1.0}) AddWindow(m, {x * hx, y, -hz + hz * 2 * (i + 0.5) / 8}, {x, 0, 0}, 1.5, 2.1);
				}
				for (int i = 0; i < 4; i++) {
					for (double z : {-1.0, 1.0}) AddWindow(m, {-hx + hx * 2 * (i + 0.5) / 4, y, z * hz}, {0, 0, z}, 1.4, 2.1);
				}
				AddBox(m.walls, f, {-hx - 0.12, y + 1.75, -hz - 0.12}, {hx + 0.12, y + 2.0, hz + 0.12}, mill * 0.8f);
			}
			/* Hoist house on the ridge, and a tall chimney. */
			AddBox(m.walls, f, {-2.2, b.height + 2, -3}, {2.2, b.height + 8.2, 3}, mill * 1.05f);
			AddBox(m.roof, f, {-2.6, b.height + 8.2, -3.4}, {2.6, b.height + 8.6, 3.4}, copper);
			AddWindow(m, {2.2, b.height + 6.6, 0}, {1, 0, 0}, 1.4, 1.6);
			AddWindow(m, {-2.2, b.height + 6.6, 0}, {-1, 0, 0}, 1.4, 1.6);
			AddBox(m.walls, f, {hx - 3.2, -1.5, hz - 0.2}, {hx, 5, hz + 3.6}, mill * 0.85f);
			AddCylinder(m.walls, {hx - 1.6, 5, hz + 1.7}, {hx - 1.6, 33, hz + 1.7}, 1.35, 0.85, 20, mill * 0.9f);
			AddCylinder(m.walls, {hx - 1.6, 31.6, hz + 1.7}, {hx - 1.6, 32.4, hz + 1.7}, 1.15, 1.15, 20, mill * 0.65f);
			break;
		}

		case BuildingKind::Warehouse:
			AddGabled(m, hx, hz, b.height, b.height + 4.2, Colour{0.36f, 0.20f, 0.135f}, slate);
			for (int i = 0; i < 5; i++) {
				const double z = -hz + hz * 2 * (i + 0.5) / 5;
				for (double x : {-1.0, 1.0}) {
					if (i % 2 == 0) {
						AddWindow(m, {x * hx, 5.6, z}, {x, 0, 0}, 1.8, 1.7);
					} else {
						AddBox(m.walls, f, {std::min(x * hx, x * (hx + 0.1)), 0, z - 1.5}, {std::max(x * hx, x * (hx + 0.1)), 3.6, z + 1.5}, {0.03f, 0.085f, 0.075f});
					}
				}
			}
			break;

		case BuildingKind::Barn:
			AddGabled(m, hx, hz, b.height, b.height + 4.8, {0.15f, 0.085f, 0.05f}, tile);
			for (double z : {-1.0, 1.0}) AddBox(m.walls, f, {-2.1, 0, std::min(z * hz, z * (hz + 0.1))}, {2.1, 4.4, std::max(z * hz, z * (hz + 0.1))}, {0.07f, 0.04f, 0.025f});
			break;

		case BuildingKind::Silo:
			AddCylinder(m.roof, {0, -1.5, 0}, {0, b.height, 0}, 3.3, 3.3, 28, {0.50f, 0.52f, 0.52f}, false);
			for (int i = 1; i < 8; i++) AddCylinder(m.roof, {0, b.height * i / 8, 0}, {0, b.height * i / 8 + 0.14, 0}, 3.37, 3.37, 28, {0.34f, 0.35f, 0.35f}, true);
			AddCylinder(m.roof, {0, b.height, 0}, {0, b.height + 2.1, 0}, 3.45, 0.35, 28, {0.42f, 0.44f, 0.44f});
			break;

		default: AddIndustryBuilding(m, b, variant); break;
	}
	return m;
}

void AddLeaves(MeshData &mesh, Vec3 centre, Vec3 size, Colour colour, uint32_t seed, int detail)
{
	const int rings = detail, sides = detail * 2;
	const uint32_t first = static_cast<uint32_t>(mesh.vertices.size());
	for (int r = 0; r <= rings; r++) {
		const double v = PI * r / rings;
		for (int s = 0; s <= sides; s++) {
			const double u = 2 * PI * s / sides;
			const Vec3 d{std::sin(v) * std::cos(u), std::cos(v), std::sin(v) * std::sin(u)};
			const double bump = ValueNoise({std::cos(u) * std::sin(v) * 2.3 + d.y * 1.7 + 20, std::sin(u) * std::sin(v) * 2.3 + d.y + 20}, seed) * 0.17
					+ ValueNoise({std::cos(u) * std::sin(v) * 6 + d.y * 4 + 60, std::sin(u) * std::sin(v) * 6 + d.y * 3 + 60}, seed + 1) * 0.12;
			const Vec3 p{d.x * size.x * (1 + bump), d.y * size.y * (1 + bump), d.z * size.z * (1 + bump)};
			/* Darker below and in the hollows, which reads as depth. */
			const float light = static_cast<float>(std::clamp(0.72 + d.y * 0.28 + bump * 1.5, 0.35, 1.3));
			mesh.AddVertex(centre + p, Normalise({d.x / size.x, d.y / size.y + 0.05, d.z / size.z}), colour * light);
		}
	}
	for (int r = 0; r < rings; r++) {
		for (int s = 0; s < sides; s++) {
			const uint32_t v = first + r * (sides + 1) + s;
			mesh.AddTriangle(v, v + 1, v + sides + 2);
			mesh.AddTriangle(v, v + sides + 2, v + sides + 1);
		}
	}
}

MeshData BuildTree(int kind, int variant)
{
	MeshData m;
	const uint32_t seed = static_cast<uint32_t>(kind * 10 + variant + 1);
	const Colour bark{0.095f, 0.068f, 0.045f};
	auto random = [seed, i = 0u]() mutable { return Hash01(seed * 131, i++); };

	if (kind == 0) {
		/* Pollarded willow: a thick short trunk with a round head. */
		const Colour leaf = Mix({0.165f, 0.215f, 0.075f}, {0.20f, 0.225f, 0.10f}, random());
		AddCylinder(m, {0, -0.6, 0}, {0.1, 2.7, 0}, 0.48, 0.42, 10, bark, false);
		AddLeaves(m, {0.1, 2.7, 0}, {0.7, 0.5, 0.7}, bark, seed, 6);
		for (int i = 0; i < 7; i++) {
			const double a = 2 * PI * (i + random() * 0.5) / 7;
			AddLeaves(m, {std::cos(a) * 1.15, 4.2 + random() * 0.8, std::sin(a) * 1.15}, {1.15, 1.7 + random() * 0.5, 1.15}, leaf, seed + i, 7);
		}
		AddLeaves(m, {0, 5.3, 0}, {1.4, 1.5, 1.4}, leaf, seed + 9, 8);
	} else if (kind == 1) {
		/* Broadleaf tree with a wide crown. */
		const Colour leaf = Mix({0.065f, 0.115f, 0.026f}, {0.125f, 0.145f, 0.035f}, random());
		AddCylinder(m, {0, -0.6, 0}, {0, 4.5, 0}, 0.34, 0.2, 8, bark, false);
		for (int i = 0; i < 6; i++) {
			const double a = 2 * PI * (i + random() * 0.6) / 6;
			const double r = 1.5 + random() * 0.6;
			AddLeaves(m, {std::cos(a) * r, 5 + random() * 1.6, std::sin(a) * r}, {1.9, 1.6 + random() * 0.4, 1.9}, leaf * static_cast<float>(0.88 + random() * 0.24), seed + i, 7);
		}
		AddLeaves(m, {0.2, 7.4, 0}, {2.1, 2.0, 2.1}, leaf * 1.08f, seed + 8, 8);
	} else if (kind == 3 || kind == 4) {
		/* Pine with some bare trunk, and spruce with branches to the ground. */
		const bool pine = kind == 3;
		const Colour needles = Mix({0.026f, 0.058f, 0.028f}, {0.045f, 0.080f, 0.040f}, random());
		AddCylinder(m, {0, -0.6, 0}, {0, 9.5, 0}, 0.26, 0.05, 8, bark, false);
		const int rings = pine ? 5 : 7;
		const double low = pine ? 3.2 : 0.9, reach = pine ? 2.0 : 2.5;
		for (int i = 0; i < rings; i++) {
			const double part = static_cast<double>(i) / rings, y = low + (10.2 - low) * part, r = reach * (1 - part * 0.82) * (0.92 + random() * 0.16);
			AddCylinder(m, {0, y, 0}, {(random() - 0.5) * 0.15, y + (10.6 - low) / rings * 1.55, (random() - 0.5) * 0.15}, r, 0.06, 9, needles * static_cast<float>(0.85 + random() * 0.3), true);
		}
	} else if (kind == 5) {
		/* Palm with a slightly bent trunk. */
		const Colour leaf = Mix({0.075f, 0.140f, 0.028f}, {0.120f, 0.170f, 0.045f}, random());
		const double lean = 0.5 + random();
		Vec3 last{0, -0.5, 0};
		for (int i = 1; i <= 5; i++) {
			const double t = i / 5.0;
			const Vec3 next{lean * t * t, 8.2 * t, 0};
			AddCylinder(m, last, next, 0.26 - 0.10 * (t - 0.2), 0.25 - 0.10 * t, 7, Colour{0.20f, 0.15f, 0.10f}, false);
			last = next;
		}
		for (int i = 0; i < 11; i++) {
			const double a = 2 * PI * (i + random() * 0.4) / 11, rise = 0.5 + random() * 0.6;
			const Vec3 way{std::cos(a), 0, std::sin(a)}, across{-way.z, 0, way.x};
			Vec3 from = last;
			for (int k = 1; k <= 4; k++) {
				const double t = k / 4.0, w0 = 0.42 * std::sin(PI * (t - 0.25) * 0.8 + 0.4), w1 = k == 4 ? 0.03 : 0.42 * std::sin(PI * t * 0.8 + 0.4);
				const Vec3 to = last + way * (3.2 * t) + Vec3{0, rise * std::sin(t * 2.2) * 1.1 - 2.1 * t * t, 0};
				for (double side : {-1.0, 1.0}) {
					const Vec3 droop{0, -0.16, 0};
					m.AddQuad(from, to, to + across * (side * w1) + droop, from + across * (side * w0) + droop, Normalise(Vec3{0, 1, 0} + across * (side * 0.4)), leaf);
				}
				from = to;
			}
		}
	} else if (kind == 6 || kind == 9) {
		/* Tall trees of the rainforest, and slim rubber trees with a light trunk. */
		const bool rubber = kind == 9;
		const Colour leaf = rubber ? Mix({0.060f, 0.120f, 0.030f}, {0.090f, 0.150f, 0.040f}, random()) : Mix({0.022f, 0.075f, 0.018f}, {0.050f, 0.115f, 0.028f}, random());
		AddCylinder(m, {0, -0.6, 0}, {0, 6.5, 0}, rubber ? 0.2 : 0.42, rubber ? 0.13 : 0.24, 8, rubber ? Colour{0.26f, 0.23f, 0.19f} : bark, false);
		if (rubber) AddCylinder(m, {0.15, 1.1, 0}, {0.15, 1.35, 0}, 0.12, 0.14, 7, {0.5f, 0.48f, 0.42f});
		const double wide = rubber ? 1.1 : 2.1;
		for (int i = 0; i < (rubber ? 4 : 7); i++) {
			const double a = 2 * PI * (i + random() * 0.7) / (rubber ? 4 : 7);
			AddLeaves(m, {std::cos(a) * wide, 6.3 + random() * 1.8, std::sin(a) * wide}, {wide * 0.95, 1.2 + random() * 0.4, wide * 0.95}, leaf * static_cast<float>(0.8 + random() * 0.4), seed + i, 7);
		}
		AddLeaves(m, {0, 8.6, 0}, {wide, 1.4, wide}, leaf * 1.15f, seed + 9, 8);
	} else if (kind == 7) {
		/* Cactus with two or three arms. */
		const Colour green = Mix({0.055f, 0.120f, 0.040f}, {0.095f, 0.150f, 0.060f}, random());
		AddCylinder(m, {0, -0.4, 0}, {0, 4.4, 0}, 0.36, 0.30, 11, green, true);
		AddLeaves(m, {0, 4.4, 0}, {0.3, 0.3, 0.3}, green, seed, 6);
		for (int i = 0; i < 2 + variant % 2; i++) {
			const double a = 2.4 * i + random(), y = 1.3 + random() * 1.1, tall = 1.1 + random() * 0.9;
			const Vec3 elbow{std::cos(a) * 1.0, y + 0.15, std::sin(a) * 1.0};
			AddCylinder(m, {0, y, 0}, elbow, 0.2, 0.2, 9, green, true);
			AddCylinder(m, elbow, elbow + Vec3{0, tall, 0}, 0.21, 0.17, 9, green, true);
			AddLeaves(m, elbow + Vec3{0, tall, 0}, {0.17, 0.2, 0.17}, green, seed + i, 5);
			AddLeaves(m, elbow, {0.22, 0.22, 0.22}, green, seed + i, 5);
		}
	} else if (kind == 8) {
		/* Low fruit tree. */
		const Colour leaf = Mix({0.060f, 0.130f, 0.022f}, {0.090f, 0.165f, 0.035f}, random());
		AddCylinder(m, {0, -0.4, 0}, {0, 2.4, 0}, 0.18, 0.13, 7, bark, false);
		for (int i = 0; i < 5; i++) {
			const double a = 2 * PI * (i + random() * 0.5) / 5;
			AddLeaves(m, {std::cos(a) * 0.95, 3.1 + random() * 0.6, std::sin(a) * 0.95}, {1.1, 1.0, 1.1}, leaf * static_cast<float>(0.88 + random() * 0.24), seed + i, 7);
		}
		for (int i = 0; i < 16; i++) {
			const double a = random() * 2 * PI, y = 2.6 + random() * 1.5;
			AddLeaves(m, {std::cos(a) * 1.95, y, std::sin(a) * 1.95}, {0.13, 0.13, 0.13}, {0.62f, 0.24f, 0.03f}, seed + i, 3);
		}
	} else if (kind == 10) {
		/* Sugar stick: a striped cane with a hook. */
		Vec3 last{0, -0.4, 0};
		for (int i = 0; i < 16; i++) {
			const double bend = std::max(0, i - 10) * 0.55;
			const Vec3 next = i < 11 ? Vec3{0, (i + 1) * 0.62, 0} : Vec3{1.1 - 1.1 * std::cos(bend), 6.8 + 1.1 * std::sin(bend), 0};
			AddCylinder(m, last, next, 0.3, 0.3, 10, i % 2 == 0 ? Colour{0.75f, 0.05f, 0.05f} : Colour{0.80f, 0.78f, 0.72f}, true);
			last = next;
		}
	} else if (kind == 11) {
		/* Lollipop with rings. */
		static constexpr Colour SWEET[] = {{0.75f, 0.08f, 0.12f}, {0.85f, 0.45f, 0.05f}, {0.10f, 0.45f, 0.65f}};
		AddCylinder(m, {0, -0.4, 0}, {0, 5, 0}, 0.14, 0.14, 8, {0.78f, 0.76f, 0.70f}, true);
		for (int i = 0; i < 4; i++) AddCylinder(m, {0, 6.6, -0.32 - i * 0.05}, {0, 6.6, 0.32 + i * 0.05}, 2.0 - i * 0.5, 2.0 - i * 0.5, 22, i % 2 == 0 ? SWEET[variant % 3] : Colour{0.80f, 0.78f, 0.72f}, true);
	} else if (kind == 12) {
		/* Candyfloss on a paper cone. */
		const Colour floss = Mix({0.80f, 0.32f, 0.45f}, {0.40f, 0.55f, 0.80f}, variant == 1 ? 1 : 0);
		AddCylinder(m, {0, -0.4, 0}, {0, 3.6, 0}, 0.1, 0.5, 9, {0.78f, 0.74f, 0.62f}, true);
		for (int i = 0; i < 6; i++) {
			const double a = 2 * PI * i / 6;
			AddLeaves(m, {std::cos(a) * 1.0, 4.6 + random() * 1.4, std::sin(a) * 1.0}, {1.35, 1.2, 1.35}, floss * static_cast<float>(0.92 + random() * 0.16), seed + i, 8);
		}
		AddLeaves(m, {0, 6.4, 0}, {1.4, 1.2, 1.4}, floss, seed + 9, 8);
	} else {
		/* Slim poplar. */
		const Colour leaf = Mix({0.075f, 0.125f, 0.030f}, {0.105f, 0.150f, 0.045f}, random());
		AddCylinder(m, {0, -0.6, 0}, {0, 4, 0}, 0.25, 0.16, 8, bark, false);
		for (int i = 0; i < 4; i++) {
			AddLeaves(m, {(random() - 0.5) * 0.5, 3.6 + i * 2.6, (random() - 0.5) * 0.5}, {1.35 - i * 0.17, 2.4, 1.35 - i * 0.17}, leaf, seed + i, 8);
		}
	}
	if (kind < 10) {
		for (MeshData::Vertex &v : m.vertices) {
			uint32_t bright = v.colour & 0xFF000000;
			for (int shift : {0, 8, 16}) bright |= std::min(255u, (v.colour >> shift & 255) * 3 / 2) << shift;
			v.colour = bright;
		}
	}
	return m;
}

MeshData BuildMarker()
{
	MeshData m;
	const int rings = 10, sides = 20;
	for (int r = 0; r <= rings; r++) {
		for (int s = 0; s <= sides; s++) {
			const double v = PI * r / rings, u = 2 * PI * s / sides;
			const Vec3 d{std::sin(v) * std::cos(u), std::cos(v), std::sin(v) * std::sin(u)};
			m.AddVertex(d, d, {});
		}
	}
	for (int r = 0; r < rings; r++) {
		for (int s = 0; s < sides; s++) {
			const uint32_t v = static_cast<uint32_t>(r * (sides + 1) + s);
			m.AddTriangle(v, v + 1, v + sides + 2);
			m.AddTriangle(v, v + sides + 2, v + sides + 1);
		}
	}
	return m;
}

/* ---- Signals and switches. ---- */

/** Foot of a mast beside the track, on the right of the trains, with z towards where they come from. */
static Frame SignalFoot(const World &world, const Signal &signal, bool reversed)
{
	TrackPose pose = world.GetSection(signal.section)->alignment.AtDistance(signal.at);
	if (!reversed) pose.heading = WrapAngle(pose.heading + PI);
	Frame f = Frame::Upright(pose.pos, pose.heading);
	f.origin = f.At(-2.5, 0, 0);
	return f;
}

Frame SignalLamp(const World &world, const Signal &signal, bool reversed, bool green)
{
	Frame f = SignalFoot(world, signal, reversed);
	if (signal.semaphore) {
		f.origin = f.At(0, 4.7, 0.12);
		return f;
	}
	f.origin = f.At(0, green ? 4.35 : 3.75, 0.16);
	return f;
}

MeshData BuildSignalArm(bool green)
{
	/* It points at the track. An arm that hangs down means that the train may go. */
	MeshData mesh;
	Frame f;
	const double angle = green ? 0.8 : 0;
	f.right = {std::cos(angle), -std::sin(angle), 0};
	f.up = {std::sin(angle), std::cos(angle), 0};
	const Colour red{0.55f, 0.03f, 0.02f}, white{0.75f, 0.75f, 0.71f};
	AddBox(mesh, f, {-0.35, -0.13, 0}, {1.35, 0.13, 0.04}, red);
	AddBox(mesh, f, {0.98, -0.131, -0.001}, {1.12, 0.131, 0.041}, white);
	AddBox(mesh, f, {-0.42, -0.2, -0.02}, {-0.12, 0.2, 0.02}, {0.03f, 0.03f, 0.032f});
	AddCylinder(mesh, f.At(-0.27, 0, 0.02), f.At(-0.27, 0, 0.06), 0.11, 0.11, 12, green ? Colour{0.10f, 0.8f, 0.3f} : Colour{0.9f, 0.06f, 0.03f}, true);
	return mesh;
}

MeshData BuildLamp(bool green)
{
	MeshData mesh;
	const Colour colour = green ? Colour{0.12f, 1, 0.3f} : Colour{1, 0.07f, 0.04f};
	AddCylinder(mesh, {0, 0, 0}, {0, 0, 0.05}, 0.17, 0.15, 14, colour, true);
	return mesh;
}

FacilityModel BuildSignalModel(const World &world, const Signal &signal)
{
	FacilityModel out;
	const Colour black{0.02f, 0.022f, 0.025f}, yellow{0.75f, 0.45f, 0.03f}, blue{0.05f, 0.16f, 0.5f}, white{0.7f, 0.7f, 0.66f};
	for (bool reversed : {false, true}) {
		if (!signal.Faces(reversed)) continue;
		const Frame f = SignalFoot(world, signal, reversed);
		const double ground = std::min(-0.4, world.Ground().HeightAt(f.origin.Flat()) - f.origin.y - 0.2);
		AddBox(out.matte, f, {-0.3, std::max(-1.6, ground), -0.3}, {0.3, -0.1, 0.3}, STONE);
		AddCylinder(out.steel, f.At(0, -0.1, 0), f.At(0, 4.8, 0), 0.07, 0.06, 10, {0.4f, 0.41f, 0.42f}, true);
		if (signal.semaphore) {
			/* The arm turns at the top, with a rod and a weight below it. */
			AddCylinder(out.steel, f.At(0, 4.8, 0), f.At(0, 5.35, 0), 0.06, 0.05, 10, {0.4f, 0.41f, 0.42f}, true);
			AddCylinder(out.steel, f.At(0, 5.35, 0), f.At(0, 5.6, 0), 0.09, 0.01, 10, {0.55f, 0.03f, 0.02f}, true);
			AddCylinder(out.steel, f.At(0, 4.7, 0), f.At(0, 4.7, 0.17), 0.05, 0.05, 8, DARK_STEEL, true);
			AddBox(out.steel, f, {-0.29, 0.6, 0.06}, {-0.26, 4.65, 0.09}, DARK_STEEL);
			AddBox(out.steel, f, {-0.42, 0.45, 0.03}, {-0.05, 0.65, 0.12}, DARK_STEEL);
		} else {
			AddBox(out.matte, f, {-0.3, 3.35, -0.02}, {0.3, 4.75, 0.14}, black);
		}
		if (!signal.semaphore) for (double y : {3.75, 4.35}) AddBox(out.matte, f, {-0.2, y + 0.18, 0.14}, {0.2, y + 0.22, 0.42}, black);
		/* A plate under the lamps shows the type. */
		auto plate = [&](double y, Colour colour) { AddBox(out.matte, f, {-0.26, y, 0.06}, {0.26, y + 0.28, 0.1}, colour); };
		if (signal.IsEntry()) plate(2.95, yellow);
		if (signal.IsExit()) plate(signal.IsEntry() ? 2.6 : 2.95, blue);
		if (signal.IsPath()) plate(2.95, white);
		if (signal.type == SignalType::PathOneWay) AddBox(out.matte, f, {-0.2, 3.05, 0.1}, {0.2, 3.13, 0.12}, {0.6f, 0.03f, 0.02f});
	}
	return out;
}

MeshData BuildSwitchStand(const World &world, NodeID node)
{
	MeshData mesh;
	const std::vector<TrackEnd> &ends = world.GetNetwork().nodes.at(node);
	for (bool side : {false, true}) {
		const TrackEnd *first = nullptr;
		int count = 0;
		for (const TrackEnd &e : ends) {
			if (e.side != side) continue;
			count++;
			if (first == nullptr) first = &e;
		}
		if (count < 2) continue;
		const TrackNode &n = world.Nodes().at(node);
		const Frame f = Frame::Upright({n.pos.x, n.height, n.pos.z}, first->heading);
		/* Rods between the blades, and a motor beside them. */
		for (double z : {1.2, 2.6}) AddBox(mesh, f, {-2.3, -0.15, z - 0.04}, {0.8, -0.09, z + 0.04}, {0.3f, 0.3f, 0.3f});
		AddBox(mesh, f, {-2.75, -0.3, 0.8}, {-2.05, 0.16, 3.0}, {0.5f, 0.36f, 0.05f});
		AddBox(mesh, f, {-2.65, 0.16, 0.9}, {-2.15, 0.2, 2.9}, DARK_STEEL);
	}
	return mesh;
}

} // namespace rf
