/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file town_meshes.cpp Models of roads, houses and water. */

#include "mesh_tools.h"
#include "art/houses.h"
#include "sim/parallel.h"

namespace rf {

static constexpr Colour ASPHALT{0.075f, 0.077f, 0.08f};
static constexpr Colour PAVEMENT{0.33f, 0.315f, 0.285f};
static constexpr Colour KERB{0.42f, 0.41f, 0.38f};
static constexpr Colour PAINT{0.62f, 0.61f, 0.56f};
static constexpr Colour GRAVEL{0.21f, 0.18f, 0.135f};
static constexpr double CARRIAGEWAY = 3.5; ///< Half the width of both lanes.
static constexpr double PAVEMENT_HEIGHT = 0.13;

void MeshData::Append(const MeshData &other, const Frame &f)
{
	const uint32_t first = static_cast<uint32_t>(this->vertices.size());
	this->vertices.reserve(this->vertices.size() + other.vertices.size());
	for (Vertex v : other.vertices) {
		const Vec3 p = f.At(v.pos[0], v.pos[1], v.pos[2]);
		const Vec3 n = f.right * v.normal[0] + f.up * v.normal[1] + f.forward * v.normal[2];
		v.pos[0] = static_cast<float>(p.x); v.pos[1] = static_cast<float>(p.y); v.pos[2] = static_cast<float>(p.z);
		v.normal[0] = static_cast<float>(n.x); v.normal[1] = static_cast<float>(n.y); v.normal[2] = static_cast<float>(n.z);
		this->vertices.push_back(v);
	}
	this->indices.reserve(this->indices.size() + other.indices.size());
	for (uint32_t i : other.indices) this->indices.push_back(first + i);
}

/* ---- Roads. ---- */

/** Road at a junction, seen from there. */
struct RoadArm {
	RoadID id;
	double heading;
	double left = 0;  ///< Half the tangent of the angle to the next road on the left, as cotangent: where the edges meet.
	double right = 0;
};

/** Roads of a node, counterclockwise, with the places where their edges meet. */
static std::vector<RoadArm> ArmsOf(const World &world, RoadNodeID node)
{
	std::vector<RoadArm> arms;
	for (RoadID id : world.Roads().GetNode(node)->roads) arms.push_back({id, world.Roads().Get(id)->HeadingFrom(node)});
	std::sort(arms.begin(), arms.end(), [](const RoadArm &a, const RoadArm &b) { return a.heading < b.heading; });
	if (arms.size() < 2) return arms;
	for (size_t i = 0; i < arms.size(); i++) {
		RoadArm &a = arms[i], &b = arms[(i + 1) % arms.size()];
		double angle = b.heading - a.heading;
		if (angle <= 0) angle += 2 * PI;
		/* Two edges at a distance w from the middle of their roads meet at w / tan(angle / 2). */
		a.left = b.right = std::clamp(std::cos(angle / 2) / std::max(0.05, std::sin(angle / 2)), -1.5, 4.0);
	}
	return arms;
}

/** Point beside a road, at a distance from its end. Before the end, the road goes straight on. */
static Vec3 Beside(const Road &road, bool from_end, double at, double left, double up)
{
	const double length = road.Length(), inside = std::clamp(at, 0.0, length);
	const TrackPose pose = road.At(from_end ? length - inside : inside);
	const Vec2 along = FromHeading(from_end ? pose.heading + PI : pose.heading), side = LeftOf(along);
	const Vec2 p = pose.pos.Flat() + along * (at - inside) + side * left;
	return {p.x, pose.pos.y + up, p.z};
}

static void AddPoleLamp(MeshData &mesh, Vec3 foot, Vec2 towards)
{
	const Vec3 out{towards.x, 0, towards.z};
	AddCylinder(mesh, foot, foot + Vec3{0, 6.2, 0}, 0.09, 0.06, 6, DARK_STEEL, false);
	mesh.AddBeam(foot + Vec3{0, 6.15, 0}, foot + Vec3{0, 6.35, 0} + out * 1.5, 0.08, 0.08, DARK_STEEL);
	mesh.AddBeam(foot + Vec3{0, 6.3, 0} + out * 1.2, foot + Vec3{0, 6.35, 0} + out * 1.95, 0.24, 0.12, {0.7f, 0.66f, 0.5f});
}

/* ---- Tram tracks. ---- */

/** Points on a way of trams, and the direction to the right of it at each. */
struct TramWay {
	std::vector<Vec3> points;
	std::vector<Vec2> right;
};

/** Rails in the street and the wire above them. */
static void AddTramRails(const TramWay &way, TownModel &out)
{
	const Colour groove{0.03f, 0.03f, 0.031f}, rail{0.42f, 0.42f, 0.43f};
	for (size_t i = 0; i + 1 < way.points.size(); i++) {
		const Vec3 &a = way.points[i], &b = way.points[i + 1];
		const Vec2 r = way.right[i], s = way.right[i + 1];
		auto strip = [&](MeshData &to, double x0, double x1, double y, Colour colour) {
			to.AddQuad({a.x + r.x * x0, a.y + y, a.z + r.z * x0}, {a.x + r.x * x1, a.y + y, a.z + r.z * x1}, {b.x + s.x * x1, b.y + y, b.z + s.z * x1}, {b.x + s.x * x0, b.y + y, b.z + s.z * x0}, {0, 1, 0}, colour);
		};
		for (double x : {-0.72, 0.72}) {
			strip(out.matte, x - 0.1, x + 0.1, 0.062, groove);
			strip(out.steel, x - 0.045, x + 0.035, 0.068, rail);
		}
		if (Distance(a, b) > 0.05) out.steel.AddBeam(a + Vec3{0, 5.3, 0}, b + Vec3{0, 5.3, 0}, 0.03, 0.03, DARK_STEEL);
	}
}

static double TurnReach(const Road &road) { return std::min(rules::ROAD_TURN_REACH, road.Length() / 2); }

/** Rails on both sides of a road, up to where they turn. */
static void AddTramRoad(const Road &road, TownModel &out)
{
	const double length = road.Length(), reach = TurnReach(road);
	const int count = std::max(1, static_cast<int>(std::ceil((length - 2 * reach) / 4)));
	for (double side : {-rules::ROAD_LANE, rules::ROAD_LANE}) {
		TramWay way;
		for (int i = 0; i <= count; i++) {
			const TrackPose pose = road.At(reach + (length - 2 * reach) * i / count);
			way.right.push_back(LeftOf(FromHeading(pose.heading)) * -1);
			way.points.push_back({pose.pos.x + way.right.back().x * side, pose.pos.y, pose.pos.z + way.right.back().z * side});
		}
		AddTramRails(way, out);
	}
	/* Poles on both sides, with a wire between them. They stand between the lamps. */
	for (double s = std::min(length / 2, 28.0); s < length - 6; s += 28) {
		if (road.StructureAt(s) != StructureType::Earth) continue;
		const Vec3 a = Beside(road, false, s, CARRIAGEWAY + 0.5, 0), b = Beside(road, false, s, -CARRIAGEWAY - 0.5, 0);
		for (const Vec3 &foot : {a, b}) AddCylinder(out.steel, foot, foot + Vec3{0, 6, 0}, 0.08, 0.06, 6, DARK_STEEL, true);
		out.steel.AddBeam(a + Vec3{0, 5.6, 0}, b + Vec3{0, 5.6, 0}, 0.025, 0.025, DARK_STEEL);
	}
}

/** The ways of trams over a node, with the same curves as in PoseOf(). */
static void AddTramJunction(const World &world, RoadNodeID node, TownModel &out)
{
	struct Arm { const Road *road; bool from_end; };
	std::vector<Arm> arms;
	for (RoadID id : world.Roads().GetNode(node)->roads) {
		const Road &road = *world.Roads().Get(id);
		if (!road.tram) continue;
		if (road.start == node) arms.push_back({&road, false});
		if (road.end == node) arms.push_back({&road, true});
	}
	auto place = [](const Arm &arm, double at, bool leaving, Vec3 &pos, Vec2 &along) {
		const TrackPose pose = arm.road->At(arm.from_end ? arm.road->Length() - at : at);
		along = FromHeading(arm.from_end ? pose.heading + PI : pose.heading) * (leaving ? 1.0 : -1.0);
		const Vec2 p = pose.pos.Flat() - LeftOf(along) * rules::ROAD_LANE;
		pos = {p.x, pose.pos.y, p.z};
	};
	for (size_t i = 0; i < arms.size(); i++) {
		for (size_t j = 0; j < arms.size(); j++) {
			if (i == j && arms.size() > 1) continue; // Trams only turn back at the end of their tracks.
			const double own = TurnReach(*arms[i].road), next = TurnReach(*arms[j].road), reach = std::min(own, next), pull = i == j ? reach * 1.3 : reach * 2 / 3;
			TramWay way;
			Vec3 a, d;
			Vec2 from, to;
			auto add = [&](Vec3 p, Vec2 along) {
				way.points.push_back(p);
				way.right.push_back(LeftOf(along * (1 / std::max(0.001, Length(along)))) * -1);
			};
			place(arms[i], own, false, a, from);
			if (own > reach + 0.01) add(a, from);
			place(arms[i], reach, false, a, from);
			place(arms[j], reach, true, d, to);
			const Vec3 b{a.x + from.x * pull, a.y, a.z + from.z * pull}, c{d.x - to.x * pull, d.y, d.z - to.z * pull};
			constexpr int STEPS = 10;
			for (int k = 0; k <= STEPS; k++) {
				const double t = static_cast<double>(k) / STEPS, u = 1 - t;
				const Vec3 slope = (b - a) * (3 * u * u) + (c - b) * (6 * u * t) + (d - c) * (3 * t * t);
				add(a * (u * u * u) + b * (3 * u * u * t) + c * (3 * u * t * t) + d * (t * t * t), slope.Flat());
			}
			if (next > reach + 0.01) {
				place(arms[j], next, true, d, to);
				add(d, to);
			}
			AddTramRails(way, out);
		}
	}
}

static void AddRoadMesh(const World &world, RoadID id, const Road &road, bool simple, TownModel &out)
{
	const Alignment &a = road.shape->alignment;
	const double length = road.Length();
	const bool street = road.town != INVALID_ID;
	const double lift = simple ? 0.25 : 0; // Large triangles of the ground must not cover it.

	double left_start = 0, right_start = 0, left_end = 0, right_end = 0;
	size_t arms_start = 0, arms_end = 0;
	for (bool end : {false, true}) {
		const std::vector<RoadArm> arms = ArmsOf(world, end ? road.end : road.start);
		(end ? arms_end : arms_start) = arms.size();
		for (const RoadArm &arm : arms) {
			if (arm.id != id) continue;
			/* A ring has both ends at one node. */
			if (road.start == road.end && std::abs(WrapAngle(arm.heading - (end ? road.At(length).heading + PI : road.At(0).heading))) > 0.01) continue;
			(end ? right_end : left_start) = arm.left; // Left and right change places at the other end.
			(end ? left_end : right_start) = arm.right;
		}
	}
	for (double *at : {&left_start, &right_start, &left_end, &right_end}) *at = std::min(*at, length * 0.45 / rules::ROAD_HALF_WIDTH);

	const double step = simple ? 12 : 3;
	Extrude(out.matte, a, road.from, road.to, step, {{-CARRIAGEWAY, lift, ASPHALT}, {0, lift + 0.05, ASPHALT * 1.12f}, {CARRIAGEWAY, lift, ASPHALT}});

	/* Pavements in towns, and verges elsewhere. They end where those of the next road begin. */
	const Colour top = street ? PAVEMENT : GRAVEL;
	const double high = street ? PAVEMENT_HEIGHT : -0.03;
	for (double side : {1.0, -1.0}) {
		const double begin = side > 0 ? left_start : right_start, stop = side > 0 ? left_end : right_end;
		struct Row { Vec3 inner, outer; };
		std::vector<Row> rows;
		auto add = [&](double at, bool from_end) {
			const double s = from_end ? -side : side; // Left of the way out is right of the way back.
			rows.push_back({Beside(road, from_end, at * CARRIAGEWAY, s * CARRIAGEWAY, lift + high), Beside(road, from_end, at * rules::ROAD_HALF_WIDTH, s * rules::ROAD_HALF_WIDTH, lift + high)});
		};
		add(begin, false);
		const double from = std::max(0.0, begin * rules::ROAD_HALF_WIDTH), to = length - std::max(0.0, stop * rules::ROAD_HALF_WIDTH);
		const int count = std::max(1, static_cast<int>(std::ceil((to - from) / step)));
		for (int i = 0; i <= count; i++) {
			const double at = from + (to - from) * i / count;
			rows.push_back({Beside(road, false, at, side * CARRIAGEWAY, lift + high), Beside(road, false, at, side * rules::ROAD_HALF_WIDTH, lift + high)});
		}
		add(stop, true);
		for (size_t i = 0; i + 1 < rows.size(); i++) {
			const Row &p = rows[i], &q = rows[i + 1];
			if (Distance(p.outer, q.outer) + Distance(p.inner, q.inner) < 0.01) continue;
			out.matte.AddQuad(p.inner, p.outer, q.outer, q.inner, {0, 1, 0}, top);
			if (simple) continue;
			Vec2 along = q.inner.Flat() - p.inner.Flat();
			if (Length(along) < 0.001) along = q.outer.Flat() - p.outer.Flat();
			const Vec2 l = LeftOf(along * (side / std::max(0.001, Length(along))));
			const Vec3 outward{l.x, 0, l.z}, down{0, -2, 0}, kerb{0, -PAVEMENT_HEIGHT - 0.03, 0};
			out.matte.AddQuad(p.outer, q.outer, q.outer + down, p.outer + down, outward, top * 0.7f);
			if (!street) continue;
			out.matte.AddQuad(p.inner, q.inner, q.inner + kerb, p.inner + kerb, outward * -1, KERB);
			const Vec3 up{0, 0.012, 0};
			out.matte.AddQuad(p.inner + up, q.inner + up, q.inner + up + outward * 0.18, p.inner + up + outward * 0.18, {0, 1, 0}, KERB);
		}
	}

	/* Bridges and tunnels. */
	for (const StructureSpan &span : road.shape->spans) {
		const double s0 = std::max(road.from, span.from), s1 = std::min(road.to, span.to);
		if (s1 <= s0 || span.type == StructureType::Earth) continue;
		constexpr double W = rules::ROAD_HALF_WIDTH;
		if (span.type == StructureType::Bridge) {
			Extrude(out.matte, a, s0, s1, step, {{-W, -1.3, STONE_DARK}, {-W, 1.0, STONE}, {-W + 0.3, 1.0, STONE}, {-W + 0.3, 0, STONE_DARK}});
			Extrude(out.matte, a, s0, s1, step, {{W - 0.3, 0, STONE_DARK}, {W - 0.3, 1.0, STONE}, {W, 1.0, STONE}, {W, -1.3, STONE_DARK}});
			Extrude(out.matte, a, s0, s1, step, {{W, -1.3, STONE_DARK}, {-W, -1.3, STONE_DARK}});
			const int bays = std::max(1, static_cast<int>(std::lround((span.to - span.from) / 22)));
			for (int i = 0; i <= bays; i++) {
				const double s = span.from + (span.to - span.from) * i / bays;
				if (s < s0 || s > s1) continue;
				const TrackPose pose = a.AtStation(s);
				/* Not on a track or another road below. */
				bool taken = false;
				for (SectionID other : world.SectionsNear(pose.pos.Flat() - Vec2{7, 7}, pose.pos.Flat() + Vec2{7, 7})) {
					const Alignment &t = world.GetSection(other)->alignment;
					for (double d = 0; d < t.HorizontalLength() && !taken; d += 3) taken = Distance(t.AtStation(d).pos.Flat(), pose.pos.Flat()) < 7.5;
				}
				if (taken) continue;
				const Frame f = Frame::Upright(pose.pos, pose.heading);
				const double ground = world.Ground().HeightAt(pose.pos.Flat()) - pose.pos.y - 2;
				if (ground < -1.3) AddBox(out.matte, f, {-W + 0.8, ground, -0.7}, {W - 0.8, -1.3, 0.7}, STONE);
			}
		} else {
			std::vector<ProfilePoint> arch{{W, -0.3, STONE_DARK * 0.5f}};
			for (int i = 0; i <= 10; i++) {
				const double angle = PI * i / 10;
				arch.push_back({W * std::cos(angle), 1.6 + 3.9 * std::sin(angle), STONE_DARK * 0.5f});
			}
			arch.push_back({-W, -0.3, STONE_DARK * 0.5f});
			Extrude(out.matte, a, s0, s1, step, arch);
			for (double end : {span.from, span.to}) {
				if (end < s0 || end > s1) continue;
				const Frame f = Frame::OnTrack(a.AtStation(end));
				AddBox(out.matte, f, {-9, -1.5, -0.7}, {-W, 7.2, 0.7}, STONE);
				AddBox(out.matte, f, {W, -1.5, -0.7}, {9, 7.2, 0.7}, STONE);
				AddBox(out.matte, f, {-W, 5.5, -0.7}, {W, 7.2, 0.7}, STONE);
				AddBox(out.matte, f, {-9.3, 7.2, -0.9}, {9.3, 7.6, 0.9}, STONE_DARK);
			}
		}
	}
	if (simple) return;
	if (road.tram) AddTramRoad(road, out);

	/* Dashes in the middle, and a crossing for people at each junction. */
	const double gap_start = arms_start > 2 ? std::max({0.0, left_start, right_start}) * CARRIAGEWAY + 1 : 0;
	const double gap_end = arms_end > 2 ? std::max({0.0, left_end, right_end}) * CARRIAGEWAY + 1 : 0;
	const bool walk_start = street && arms_start > 2 && length > 30, walk_end = street && arms_end > 2 && length > 30;
	auto stripe = [&](double s0, double s1, double x0, double x1) {
		const Frame f = Frame::OnTrack(road.At(s0)), g = Frame::OnTrack(road.At(s1));
		const double y0 = 0.066 - 0.05 * std::abs(x0) / CARRIAGEWAY, y1 = 0.066 - 0.05 * std::abs(x1) / CARRIAGEWAY;
		out.matte.AddQuad(f.At(x0, y0, 0), f.At(x1, y1, 0), g.At(x1, y1, 0), g.At(x0, y0, 0), f.up, PAINT);
	};
	const double line_from = gap_start + (walk_start ? 4.5 : 0), line_to = length - gap_end - (walk_end ? 4.5 : 0);
	for (double s = line_from + 1; s + 2.5 < line_to; s += 6) stripe(s, s + 2.5, -0.07, 0.07);
	for (bool end : {false, true}) {
		if (!(end ? walk_end : walk_start)) continue;
		const double s = end ? length - gap_end - 3.2 : gap_start + 0.4;
		for (int i = 0; i < 6; i++) stripe(s, s + 2.8, -3.1 + i * 1.1, -2.5 + i * 1.1);
	}

	if (road.one_way != 0) {
		for (double s = std::min(length / 2, 12.0); s < length - 4; s += 36) {
			Frame f = Frame::OnTrack(road.At(s));
			if (road.one_way < 0) {
				f.right = f.right * -1;
				f.forward = f.forward * -1;
			}
			auto flat = [&](Vec2 a, Vec2 b, Vec2 c, Vec2 d) { out.matte.AddQuad(f.At(a.x, 0.085, a.z), f.At(b.x, 0.085, b.z), f.At(c.x, 0.085, c.z), f.At(d.x, 0.085, d.z), f.up, PAINT); };
			for (double x : {-1.8, 1.8}) {
				flat({x - 0.12, -2}, {x + 0.12, -2}, {x + 0.12, 0.6}, {x - 0.12, 0.6});
				flat({x - 0.55, 0.6}, {x + 0.55, 0.6}, {x, 2.2}, {x, 2.2});
			}
		}
	}
	if (world.HasRoadWorks(id)) {
		/* Barriers across both ends, cones, and a trench in between. */
		const Colour orange{0.80f, 0.22f, 0.02f}, white{0.72f, 0.70f, 0.66f}, earth{0.12f, 0.085f, 0.055f};
		for (bool end : {false, true}) {
			const double s = end ? std::max(length * 0.6, length - 9) : std::min(length * 0.4, 9.0);
			const Frame f = Frame::OnTrack(road.At(s));
			for (double x : {-3.6, 3.6}) AddBox(out.steel, f, {x - 0.05, 0, -0.35}, {x + 0.05, 1.15, 0.35}, DARK_STEEL);
			for (int i = 0; i < 10; i++) AddBox(out.matte, f, {-4 + i * 0.8, 0.8, -0.05}, {-3.2 + i * 0.8, 1.1, 0.05}, i % 2 == 0 ? orange : white);
			AddBox(out.matte, f, {-0.12, 1.15, -0.1}, {0.12, 1.4, 0.1}, {0.95f, 0.5f, 0.05f});
		}
		for (double s = 13; s < length - 12; s += 6) {
			const Frame f = Frame::OnTrack(road.At(s));
			for (double x : {-0.4, 3.6}) {
				AddCylinder(out.matte, f.At(x, 0.04, 0), f.At(x, 0.7, 0), 0.2, 0.05, 8, orange);
				AddCylinder(out.matte, f.At(x, 0.3, 0), f.At(x, 0.45, 0), 0.155, 0.115, 8, white);
			}
			const Frame g = Frame::OnTrack(road.At(std::min(s + 6, length - 9)));
			out.matte.AddQuad(f.At(0.3, 0.075, 0), f.At(3, 0.075, 0), g.At(3, 0.075, 0), g.At(0.3, 0.075, 0), f.up, earth);
			if (static_cast<int>(s) % 4 == 1) AddLeaves(out.matte, f.At(1.7, 0, 2), {1.1, 0.7, 1.3}, earth * 1.3f, static_cast<uint32_t>(s), 6);
		}
	}

	if (street) {
		int lamp = 0;
		for (double s = 14; s < length - 8; s += 28, lamp++) {
			if (road.StructureAt(s) != StructureType::Earth) continue;
			const double side = lamp % 2 == 0 ? 1 : -1;
			const Vec3 foot = Beside(road, false, s, side * (CARRIAGEWAY + 0.45), high), middle = Beside(road, false, s, 0, 0);
			const Vec2 in = middle.Flat() - foot.Flat();
			AddPoleLamp(out.steel, foot, in * (1 / Length(in)));
		}
	}
}

/** Fill the outer side of a bend at a node, and the round end of a road. */
static void AddJunction(const World &world, RoadNodeID id, const RoadNode &node, bool simple, TownModel &out)
{
	const std::vector<RoadArm> arms = ArmsOf(world, id);
	const Vec3 centre{node.pos.x, node.height + (simple ? 0.25 : 0) + 0.04, node.pos.z};
	const bool street = std::any_of(arms.begin(), arms.end(), [&](const RoadArm &a) { return world.Roads().Get(a.id)->town != INVALID_ID; });
	auto at = [&](double heading, double distance, double up) { const Vec2 p = node.pos + FromHeading(heading) * distance; return Vec3{p.x, centre.y + up, p.z}; };
	if (arms.size() == 1) {
		/* A half round to turn. */
		constexpr int SIDES = 8;
		for (int i = 0; i < SIDES; i++) {
			const double h0 = arms[0].heading + PI / 2 + PI * i / SIDES, h1 = h0 + PI / SIDES;
			const uint32_t v = out.matte.AddVertex(centre, {0, 1, 0}, ASPHALT);
			out.matte.AddVertex(at(h0, CARRIAGEWAY, -0.04), {0, 1, 0}, ASPHALT);
			out.matte.AddVertex(at(h1, CARRIAGEWAY, -0.04), {0, 1, 0}, ASPHALT);
			out.matte.AddTriangle(v, v + 1, v + 2);
			const double up = street ? PAVEMENT_HEIGHT - 0.04 : -0.07;
			out.matte.AddQuad(at(h0, CARRIAGEWAY, up), at(h0, rules::ROAD_HALF_WIDTH, up), at(h1, rules::ROAD_HALF_WIDTH, up), at(h1, CARRIAGEWAY, up), {0, 1, 0}, street ? PAVEMENT : GRAVEL);
		}
		return;
	}
	for (size_t i = 0; i < arms.size(); i++) {
		const RoadArm &a = arms[i], &b = arms[(i + 1) % arms.size()];
		if (a.left >= -0.01) continue;
		const Vec3 p = at(a.heading + PI / 2, CARRIAGEWAY, -0.04), q = at(b.heading - PI / 2, CARRIAGEWAY, -0.04);
		const Vec2 corner = node.pos + LeftOf(FromHeading(a.heading)) * CARRIAGEWAY + FromHeading(a.heading) * (a.left * CARRIAGEWAY);
		out.matte.AddQuad(centre, p, {corner.x, p.y, corner.z}, q, {0, 1, 0}, ASPHALT);
	}
}

static void AddLevelCrossing(const World &world, const LevelCrossing &c, TownModel &out)
{
	const TrackSection *section = world.GetSection(c.section);
	const Road *road = world.Roads().Get(c.road);
	if (section == nullptr || road == nullptr) return;
	const Colour plank{0.13f, 0.095f, 0.065f}, white{0.66f, 0.66f, 0.62f}, red{0.5f, 0.03f, 0.02f};
	const Alignment &a = section->alignment;
	const double from = std::max(0.0, c.section_at - 4.5), to = std::min(a.HorizontalLength(), c.section_at + 4.5);
	Extrude(out.matte, a, from, to, 3, {{-0.65, -0.02, plank}, {0.65, -0.02, plank}});
	for (double side : {-1.0, 1.0}) Extrude(out.matte, a, from, to, 3, {{side > 0 ? 0.85 : -2.6, side > 0 ? -0.02 : -0.12, plank}, {side > 0 ? 2.6 : -0.85, side > 0 ? -0.12 : -0.02, plank}});
	const double angle = std::abs(std::sin(WrapAngle(road->At(c.road_at).heading - a.AtStation(c.section_at).heading)));
	const double back = 4.0 / std::max(0.4, angle) + 1.5;
	for (double way : {-1.0, 1.0}) {
		const double s = c.road_at + way * back;
		if (s < 0 || s > road->Length()) continue;
		const TrackPose pose = road->At(s);
		Frame f = Frame::Upright(pose.pos, way > 0 ? pose.heading : pose.heading + PI); // z points away from the track.
		f.origin = f.At(4.3, 0, 0);
		AddCylinder(out.steel, f.At(0, 0, 0), f.At(0, 3.4, 0), 0.06, 0.05, 8, white, true);
		for (double turn : {-1.0, 1.0}) {
			out.matte.AddBeam(f.At(-0.55, 3.2 - 0.32 * turn, 0.1), f.At(0.55, 3.2 + 0.32 * turn, 0.1), 0.03, 0.16, white);
			AddBox(out.matte, f, {0.2 * turn - 0.1, 2.35, 0.08}, {0.2 * turn + 0.1, 2.55, 0.14}, red);
		}
		AddBox(out.matte, f, {-0.4, 2.28, 0.02}, {0.4, 2.62, 0.08}, DARK_STEEL);
		AddBox(out.steel, f, {-8.6 - 0.18, -0.3, -0.18}, {-8.6 + 0.18, 1.15, 0.18}, white); // Motor of the barrier. The posts are at 4.3 on both sides.
	}
}

/* ---- Houses. x points to the street, and z along it. ---- */

struct HouseModel : BuildingModel {
	MeshData leaves;
	MeshData steel;
};

/** Building that is not finished yet. */
static void AddBuildingSite(HouseModel &m, const HouseSpec &spec, uint8_t stage, bool simple)
{
	const Frame f;
	const double hx = spec.half_size.z, hz = spec.half_size.x;
	const Colour earth{0.20f, 0.145f, 0.09f}, concrete{0.37f, 0.365f, 0.345f}, wood{0.33f, 0.23f, 0.12f};
	AddBox(m.walls, f, {-hx, -0.8, -hz}, {hx, 0.08, hz}, earth);
	AddBox(m.walls, f, {-hx + 1, -0.8, -hz + 1}, {hx - 1, 0.25, hz - 1}, concrete);
	const double top = stage == 0 ? 0 : stage == 1 ? spec.height * 0.5 : spec.height;
	if (stage == 0 && !simple) {
		AddBox(m.walls, f, {hx - 2.4, 0, -hz + 0.6}, {hx - 0.8, 1.0, -hz + 2.6}, {0.34f, 0.15f, 0.09f});
		for (int i = 0; i < 5; i++) AddBox(m.walls, f, {-hx + 1.4, 0.25 + i * 0.12, hz - 2.6}, {hx - 2.5, 0.35 + i * 0.12, hz - 1.6 - (i % 2) * 0.2}, wood);
		AddLeaves(m.walls, {-hx + 2.2, 0.1, -hz + 2.4}, {1.8, 1.2, 1.8}, earth, 5, 6);
		return;
	}
	/* Floors on columns, and poles around them. */
	const int floors = std::max(1, static_cast<int>(std::lround(spec.height / 3.6)));
	const double step = spec.height / floors;
	for (int i = 1; i * step <= top + 0.01; i++) AddBox(m.walls, f, {-hx + 1, i * step - 0.25, -hz + 1}, {hx - 1, i * step, hz - 1}, concrete);
	for (double x : {-1.0, 1.0}) {
		for (double z : {-1.0, 0.0, 1.0}) AddBox(m.walls, f, {x * (hx - 1.4) - 0.2, 0, z * (hz - 1.4) - 0.2}, {x * (hx - 1.4) + 0.2, top, z * (hz - 1.4) + 0.2}, concrete);
	}
	if (stage == 2) AddBox(m.walls, f, {-hx + 1.3, 0, -hz + 1.3}, {hx - 1.3, top - 0.3, hz - 1.3}, Colour{0.33f, 0.20f, 0.135f});
	if (simple) return;
	const Colour pole{0.38f, 0.36f, 0.30f};
	const int poles = std::max(2, static_cast<int>(hz * 2 / 3));
	for (double x : {-hx + 0.3, hx - 0.3}) {
		for (int i = 0; i <= poles; i++) {
			const double z = -hz + 0.4 + (hz * 2 - 0.8) * i / poles;
			m.steel.AddBeam({x, 0, z}, {x, top + 1.2, z}, 0.07, 0.07, pole);
		}
		for (double y = 2; y < top + 1; y += 2.2) AddBox(m.steel, f, {x - 0.35, y - 0.05, -hz + 0.4}, {x + 0.35, y, hz - 0.4}, wood);
	}
}

/* ---- Squares of a town. ---- */

static uint64_t Join(uint64_t a, uint64_t b) { return (a ^ b) * 0x100000001B3ull + 0x9E3779B97F4A7C15ull; }

/** Which square holds this place? */
static bool IsInCell(Vec2 p, int x, int z) { return static_cast<int>(std::floor(p.x / TOWN_CELL)) == x && static_cast<int>(std::floor(p.z / TOWN_CELL)) == z; }

/** Call functions for everything that belongs to a square. */
template <typename Thouse, typename Troad, typename Tcrossing>
static void ForTownCell(const World &world, int x, int z, Thouse do_house, Troad do_road, Tcrossing do_crossing)
{
	const Vec2 low{x * TOWN_CELL, z * TOWN_CELL}, high = low + Vec2{TOWN_CELL, TOWN_CELL};
	for (HouseID id : world.HousesNear(low, high)) {
		if (const House &h = world.Houses().at(id); IsInCell(h.pos, x, z)) do_house(id, h);
	}
	for (RoadID id : world.Roads().Near(low, high)) {
		const Road &road = *world.Roads().Get(id);
		if (!IsInCell(road.At(road.Length() / 2).pos.Flat(), x, z)) continue;
		do_road(id, road);
	}
	for (const LevelCrossing &c : world.Roads().Crossings()) {
		if (IsInCell(c.pos, x, z)) do_crossing(c);
	}
}

/** Add finished triangles, with a colour for the whole material. */
static void AppendPart(MeshData &to, const art::Part &part, Colour colour, const Frame &f)
{
	MeshData mesh;
	mesh.vertices.reserve(part.vertices.size());
	for (const art::Part::Vertex &v : part.vertices) {
		mesh.AddVertex({v.pos[0], v.pos[1], v.pos[2]}, {v.normal[0], v.normal[1], v.normal[2]}, {v.colour[0] * colour.r, v.colour[1] * colour.g, v.colour[2] * colour.b}, v.uv[0], v.uv[1]);
	}
	/* The engine wants the other order of corners. */
	mesh.indices = part.indices;
	for (size_t i = 0; i + 2 < mesh.indices.size(); i += 3) std::swap(mesh.indices[i + 1], mesh.indices[i + 2]);
	to.Append(mesh, f);
}

HouseParts SplitModel(const art::Model &model)
{
	HouseParts parts;
	for (size_t i = 0; i < art::MATERIALS; i++) if (!model.parts[i].indices.empty()) AppendPart(parts[i], model.parts[i], {1, 1, 1}, {});
	return parts;
}

MeshData FlattenModel(const art::Model &model)
{
	/* From far away a texture is only its average colour. */
	static constexpr Colour AVERAGE[] = {
		{0.540f, 0.192f, 0.107f}, {0.770f, 0.595f, 0.356f}, {0.659f, 0.565f, 0.397f}, {0.856f, 0.856f, 0.856f}, {0.812f, 0.812f, 0.812f}, {0.135f, 0.189f, 0.277f}, {0.570f, 0.144f, 0.057f}, {0.601f, 0.601f, 0.601f},
		{0.891f, 0.891f, 0.891f}, {0.088f, 0.121f, 0.157f}, {0.218f, 0.425f, 0.072f}, {0.204f, 0.325f, 0.058f}, {0.642f, 0.559f, 0.445f}, {0.240f, 0.119f, 0.055f}, {0.258f, 0.456f, 0.084f}, {1, 1, 1},
	};
	static_assert(std::size(AVERAGE) == art::MATERIALS);
	MeshData mesh;
	for (size_t i = 0; i < art::MATERIALS; i++) if (!model.parts[i].indices.empty()) AppendPart(mesh, model.parts[i], AVERAGE[i], {});
	return mesh;
}

/** Call a function for each finished house in a part of a square. */
template <typename Tfunc>
static void ForPart(const World &world, int x, int z, int part, Tfunc func)
{
	const Vec2 low{x * TOWN_CELL + (part % TOWN_PARTS) * TOWN_CELL / TOWN_PARTS, z * TOWN_CELL + (part / TOWN_PARTS) * TOWN_CELL / TOWN_PARTS}, high = low + Vec2{TOWN_CELL / TOWN_PARTS, TOWN_CELL / TOWN_PARTS};
	for (HouseID id : world.HousesNear(low, high)) {
		const House &h = world.Houses().at(id);
		if (h.IsFinished() && h.pos.x >= low.x && h.pos.x < high.x && h.pos.z >= low.z && h.pos.z < high.z) func(id, h);
	}
}

uint64_t HousesState(const World &world, int x, int z, int part)
{
	uint64_t state = 0;
	ForPart(world, x, z, part, [&](HouseID id, const House &h) {
		state = Join(state, uint64_t{id} << 8 | h.type);
		const Terrain &ground = world.Ground();
		const Vec2 half = GetHouseSpec(h.type).half_size;
		/* Fences and steps follow the ground. */
		for (double dx : {-half.x, half.x}) for (double dz : {-half.x, half.x}) state = Join(state, static_cast<uint64_t>(static_cast<int64_t>(std::lround(ground.PeekHeightAt(h.pos + Vec2{dx, dz}) * 20))));
	});
	return state;
}

HouseParts BuildHouses(const World &world, int x, int z, int part, bool near_by)
{
	HouseParts parts;
	const Vec3 corner{x * TOWN_CELL, 0, z * TOWN_CELL};
	std::vector<const House *> houses;
	ForPart(world, x, z, part, [&](HouseID, const House &h) { houses.push_back(&h); });
	std::vector<art::Model> models(houses.size());
	ForAll(houses.size(), 2, [&](size_t i) { models[i] = art::BuildHouse(world, *houses[i], near_by ? art::Detail::Near : art::Detail::Middle); });
	for (size_t k = 0; k < houses.size(); k++) {
		const House &h = *houses[k];
		const art::Model &model = models[k];
		const Frame f = Frame::Upright(Vec3{h.pos.x, h.height, h.pos.z} - corner, h.heading);
		for (size_t i = 0; i < art::MATERIALS; i++) if (!model.parts[i].indices.empty()) AppendPart(parts[i], model.parts[i], {1, 1, 1}, f);
	}
	return parts;
}

uint64_t TownCellState(const World &world, int x, int z)
{
	uint64_t state = 0;
	ForTownCell(world, x, z,
		[&](HouseID id, const House &h) { state = Join(state, uint64_t{id} << 8 | h.stage); },
		[&](RoadID id, const Road &road) { state = Join(Join(state, id), world.Roads().GetNode(road.start)->roads.size() * 16 + world.Roads().GetNode(road.end)->roads.size() + static_cast<uint64_t>(road.one_way + 1) * 4096 + (world.HasRoadWorks(id) ? 65536 : 0) + (road.tram ? 131072 : 0));
			for (RoadNodeID node : {road.start, road.end}) for (RoadID other : world.Roads().GetNode(node)->roads) state = Join(state, world.Roads().Get(other)->tram ? other : 0);
		 },
		[&](const LevelCrossing &c) { state = Join(Join(state, c.road), c.section); });
	return state;
}

TownModel BuildTownCell(const World &world, int x, int z, bool simple, bool with_houses)
{
	TownModel model, whole;
	const Vec3 corner{x * TOWN_CELL, 0, z * TOWN_CELL};
	ForTownCell(world, x, z,
		[&](HouseID, const House &h) {
			const Frame f = Frame::Upright(Vec3{h.pos.x, h.height, h.pos.z} - corner, h.heading);
			if (h.IsFinished()) {
				if (!with_houses) return;
				model.matte.Append(FlattenModel(art::BuildHouse(world, h, art::Detail::Far)), f);
				return;
			}
			HouseModel house;
			AddBuildingSite(house, GetHouseSpec(h.type), h.stage, simple);
			model.matte.Append(house.walls, f);
			const Vec2 half = GetHouseSpec(h.type).half_size;
			AddFoundation(model.matte, world.Ground(), Frame::Upright({h.pos.x, h.height, h.pos.z}, h.heading), f, half.z, half.x, {0.12f, 0.155f, 0.05f});
			model.matte.Append(house.roof, f);
			model.glass.Append(house.glass, f);
			model.leaves.Append(house.leaves, f);
			model.steel.Append(house.steel, f);
		},
		[&](RoadID id, const Road &road) {
			AddRoadMesh(world, id, road, simple, whole);
			/* The road with the lowest number draws the junction. */
			for (RoadNodeID node : {road.start, road.end}) {
				const RoadNode &n = *world.Roads().GetNode(node);
				if (*std::min_element(n.roads.begin(), n.roads.end()) == id) {
					AddJunction(world, node, n, simple, whole);
					if (!simple) AddTramJunction(world, node, whole);
				}
				if (road.start == road.end) break;
			}
		},
		[&](const LevelCrossing &c) { if (!simple) AddLevelCrossing(world, c, whole); });
	Frame back;
	back.origin = corner * -1;
	model.matte.Append(whole.matte, back);
	model.steel.Append(whole.steel, back);
	model.glass.Append(whole.glass, back);
	return model;
}

/* ---- Water of new maps. ---- */

MeshData BuildFlowMesh(const River &river, size_t from, size_t to)
{
	MeshData mesh;
	constexpr uint32_t ACROSS = 4;
	double along = static_cast<double>(from) * 16;
	for (size_t i = from; i <= to; i++) {
		const RiverPoint &p = river.points[i];
		const Vec2 way = river.points[std::min(i + 1, river.points.size() - 1)].pos - river.points[i == 0 ? 0 : i - 1].pos;
		const Vec2 side = LeftOf(way * (1 / std::max(0.01, Length(way))));
		const double half = p.half_width + 5;
		if (i > from) along += Distance(p.pos, river.points[i - 1].pos);
		for (uint32_t k = 0; k <= ACROSS; k++) {
			const double offset = half * (2.0 * k / ACROSS - 1);
			const Vec2 at = p.pos + side * offset;
			mesh.AddVertex({at.x, p.surface, at.z}, {0, 1, 0}, {}, along / 14, offset / 14);
		}
	}
	for (size_t r = 0; r < to - from; r++) {
		for (uint32_t k = 0; k < ACROSS; k++) {
			const uint32_t v = static_cast<uint32_t>(r) * (ACROSS + 1) + k;
			mesh.AddTriangle(v, v + 1, v + ACROSS + 2);
			mesh.AddTriangle(v, v + ACROSS + 2, v + ACROSS + 1);
		}
	}
	return mesh;
}

MeshData BuildLakeMesh(const Land &land, const Lake &lake)
{
	MeshData mesh;
	constexpr double CELL = 16;
	const int nx = std::max(1, static_cast<int>(std::ceil((lake.high.x - lake.low.x) / CELL))), nz = std::max(1, static_cast<int>(std::ceil((lake.high.z - lake.low.z) / CELL)));
	std::vector<uint8_t> wet(static_cast<size_t>(nx + 1) * (nz + 1));
	for (int j = 0; j <= nz; j++) {
		for (int i = 0; i <= nx; i++) {
			const std::optional<double> water = land.WaterAt(lake.low + Vec2{i * CELL, j * CELL});
			wet[static_cast<size_t>(j) * (nx + 1) + i] = water.has_value() && std::abs(*water - lake.level) < 0.3;
		}
	}
	/* Only where the lake is, because the land beside it can be lower. */
	std::vector<uint32_t> numbers(wet.size(), UINT32_MAX);
	auto vertex = [&](int i, int j) {
		uint32_t &n = numbers[static_cast<size_t>(j) * (nx + 1) + i];
		if (n == UINT32_MAX) {
			const Vec2 p = lake.low + Vec2{i * CELL, j * CELL};
			n = mesh.AddVertex({p.x, lake.level, p.z}, {0, 1, 0}, {}, p.x / 14, p.z / 14);
		}
		return n;
	};
	for (int j = 0; j < nz; j++) {
		for (int i = 0; i < nx; i++) {
			const size_t at = static_cast<size_t>(j) * (nx + 1) + i;
			if (!wet[at] && !wet[at + 1] && !wet[at + nx + 1] && !wet[at + nx + 2]) continue;
			const uint32_t a = vertex(i, j), b = vertex(i + 1, j), c = vertex(i + 1, j + 1), d = vertex(i, j + 1);
			mesh.AddTriangle(a, b, c);
			mesh.AddTriangle(a, c, d);
		}
	}
	return mesh;
}

MeshData BuildSeaMesh(Vec2 low, Vec2 high)
{
	MeshData mesh;
	constexpr int N = 8;
	for (int j = 0; j <= N; j++) {
		for (int i = 0; i <= N; i++) {
			const Vec2 p{low.x + (high.x - low.x) * i / N, low.z + (high.z - low.z) * j / N};
			mesh.AddVertex({p.x, Land::WATER_LEVEL, p.z}, {0, 1, 0}, {}, p.x / 14, p.z / 14);
		}
	}
	for (uint32_t j = 0; j < N; j++) {
		for (uint32_t i = 0; i < N; i++) {
			const uint32_t v = j * (N + 1) + i;
			mesh.AddTriangle(v, v + 1, v + N + 2);
			mesh.AddTriangle(v, v + N + 2, v + N + 1);
		}
	}
	return mesh;
}

} // namespace rf
