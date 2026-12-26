/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file town_meshes.cpp Models of roads, houses and water. */

#include "mesh_tools.h"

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

/** How the windows of a large building look. */
enum class Front { Holes, Bands, Curtain };

/** Straight block with rows of windows on all sides. */
static void AddBlock(HouseModel &m, Vec3 low, Vec3 high, Colour wall, Front front, double storey, bool simple, Colour glass = {0.03f, 0.045f, 0.06f})
{
	const Frame f;
	AddBox(m.walls, f, low, high, wall);
	const int floors = std::max(1, static_cast<int>((high.y - std::max(0.0, low.y)) / storey));
	const double base = std::max(0.0, low.y), step = (high.y - base) / floors;
	const Vec3 mid = (low + high) * 0.5;
	for (int side = 0; side < 4; side++) {
		const Vec3 out = side == 0 ? Vec3{1, 0, 0} : side == 1 ? Vec3{0, 0, 1} : side == 2 ? Vec3{-1, 0, 0} : Vec3{0, 0, -1};
		const Vec3 along{out.z, 0, out.x};
		const double half = side % 2 == 0 ? (high.z - low.z) / 2 : (high.x - low.x) / 2, depth = side % 2 == 0 ? (high.x - low.x) / 2 : (high.z - low.z) / 2;
		auto pane = [&](double x0, double x1, double y0, double y1, double off, MeshData &mesh, Colour c) {
			const Vec3 o{mid.x + out.x * (depth + off), 0, mid.z + out.z * (depth + off)};
			mesh.AddQuad(o + along * x0 + Vec3{0, y0, 0}, o + along * x1 + Vec3{0, y0, 0}, o + along * x1 + Vec3{0, y1, 0}, o + along * x0 + Vec3{0, y1, 0}, out, c);
		};
		if (front == Front::Curtain) {
			pane(-half + 0.35, half - 0.35, base + 0.5, high.y - 0.8, 0.04, m.glass, glass);
			if (simple) continue;
			for (int i = 1; i < floors; i++) pane(-half + 0.35, half - 0.35, base + step * i - 0.12, base + step * i + 0.12, 0.07, m.walls, wall * 0.8f);
			const int bays = std::max(2, static_cast<int>(half * 2 / 2.2));
			for (int i = 1; i < bays; i++) pane(-half + half * 2 * i / bays - 0.05, -half + half * 2 * i / bays + 0.05, base + 0.5, high.y - 0.8, 0.09, m.walls, wall * 1.1f);
			continue;
		}
		for (int i = 0; i < floors; i++) {
			const double y0 = base + step * i + step * 0.3, y1 = base + step * i + step * 0.82;
			if (front == Front::Bands || simple) {
				pane(-half + 0.5, half - 0.5, y0, y1, 0.04, m.glass, glass);
				if (simple) continue;
				const int bays = std::max(2, static_cast<int>(half * 2 / 1.6));
				for (int k = 1; k < bays; k++) pane(-half + half * 2 * k / bays - 0.06, -half + half * 2 * k / bays + 0.06, y0, y1, 0.07, m.walls, wall * 0.9f);
			} else {
				const int bays = std::max(2, static_cast<int>(half * 2 / 2.6));
				for (int k = 0; k < bays; k++) {
					const double x = -half + half * 2 * (k + 0.5) / bays;
					pane(x - 0.72, x + 0.72, y0 - 0.12, y1 + 0.12, 0.03, m.walls, Colour{0.56f, 0.53f, 0.46f});
					pane(x - 0.58, x + 0.58, y0, y1, 0.05, m.glass, glass);
				}
			}
		}
	}
}

/** Edge around a flat roof, with a few things on it. */
static void AddFlatRoof(HouseModel &m, Vec3 low, Vec3 high, Colour edge, uint32_t seed, bool simple)
{
	const Frame f;
	const double y = high.y;
	AddBox(m.roof, f, {low.x - 0.15, y - 0.02, low.z - 0.15}, {high.x + 0.15, y + 0.3, high.z + 0.15}, edge);
	AddBox(m.roof, f, {low.x + 0.3, y + 0.28, low.z + 0.3}, {high.x - 0.3, y + 0.32, high.z - 0.3}, {0.12f, 0.12f, 0.115f});
	if (simple) return;
	const double w = high.x - low.x, d = high.z - low.z;
	auto spot = [&](uint32_t k) { return Vec3{low.x + w * (0.25 + 0.5 * Hash01(seed, k)), y + 0.3, low.z + d * (0.2 + 0.6 * Hash01(seed, k + 50))}; };
	Frame s;
	s.origin = spot(1);
	AddBox(m.roof, s, {-1.5, 0, -1.2}, {1.5, 2.3, 1.2}, edge * 0.85f);
	for (uint32_t i = 2; i < 5; i++) {
		s.origin = spot(i);
		AddBox(m.roof, s, {-0.7, 0, -0.5}, {0.7, 0.8, 0.5}, {0.34f, 0.35f, 0.35f});
	}
	if (y > 25) AddCylinder(m.steel, spot(1) + Vec3{0, 2.3, 0}, spot(1) + Vec3{0, 9, 0}, 0.08, 0.03, 6, {0.4f, 0.4f, 0.4f});
}

/** Shop windows with awnings along the street. */
static void AddShops(HouseModel &m, double hx, double hz, uint32_t seed, bool simple)
{
	const Frame f;
	static constexpr Colour AWNINGS[] = {{0.35f, 0.05f, 0.035f}, {0.04f, 0.16f, 0.09f}, {0.05f, 0.09f, 0.24f}, {0.45f, 0.27f, 0.05f}, {0.42f, 0.38f, 0.30f}};
	AddBox(m.glass, f, {hx, 0.5, -hz + 0.5}, {hx + 0.09, 2.9, hz - 0.5}, {0.05f, 0.06f, 0.06f});
	AddBox(m.walls, f, {hx, 2.9, -hz + 0.2}, {hx + 0.2, 3.5, hz - 0.2}, AWNINGS[seed % 5] * 0.7f);
	if (simple) return;
	const int shops = std::max(2, static_cast<int>(hz * 2 / 5));
	for (int i = 0; i < shops; i++) {
		const double z0 = -hz + hz * 2 * i / shops, z1 = -hz + hz * 2 * (i + 1) / shops;
		const Colour c = AWNINGS[(seed + i * 3) % 5];
		AddBox(m.walls, f, {hx, 0, z0 - (i == 0 ? 0 : 0.2)}, {hx + 0.18, 2.95, z0 + 0.25}, STONE);
		AddBox(m.walls, f, {hx, 0, z1 - 1.4}, {hx + 0.14, 2.4, z1 - 0.5}, c * 0.5f);
		if (Hash01(seed, 20 + i) < 0.7) {
			for (double lift : {0.0, 0.06}) m.walls.AddQuad({hx + 0.1, 3.0 + lift, z0 + 0.4}, {hx + 0.1, 3.0 + lift, z1 - 0.4}, {hx + 1.5, 2.45 + lift, z1 - 0.4}, {hx + 1.5, 2.45 + lift, z0 + 0.4}, Normalise({lift > 0 ? 0.4 : -0.4, lift > 0 ? 1.0 : -1.0, 0}), c);
		}
	}
}

static void AddGardenTree(HouseModel &m, double x, double z, double size, uint32_t seed, bool simple)
{
	AddCylinder(m.walls, {x, -0.3, z}, {x, 3 * size, z}, 0.18 * size, 0.12 * size, 6, {0.095f, 0.068f, 0.045f}, false);
	AddLeaves(m.leaves, {x, 4.4 * size, z}, {2.1 * size, 2.2 * size, 2.1 * size}, Mix({0.065f, 0.115f, 0.026f}, {0.125f, 0.145f, 0.035f}, Hash01(seed, 90)), seed, simple ? 4 : 7);
}

static void AddLawn(HouseModel &m, double x0, double x1, double z0, double z1, Colour c = {0.10f, 0.16f, 0.04f}) { AddBox(m.walls, {}, {x0, -0.7, z0}, {x1, 0.07, z1}, c); }

/** Statue on a base. */
static void AddStatue(HouseModel &m, double height)
{
	const Frame f;
	const Colour bronze{0.10f, 0.17f, 0.13f};
	AddBox(m.walls, f, {-1.6, -0.5, -1.6}, {1.6, 0.4, 1.6}, STONE);
	AddBox(m.walls, f, {-1.0, 0.4, -1.0}, {1.0, height * 0.45, 1.0}, STONE * 1.15f);
	const double y = height * 0.45, h = height * 0.55;
	AddCylinder(m.steel, {0, y, -0.18}, {0, y + h * 0.45, -0.12}, 0.16, 0.2, 8, bronze);
	AddCylinder(m.steel, {0.1, y, 0.18}, {0, y + h * 0.45, 0.12}, 0.16, 0.2, 8, bronze);
	AddCylinder(m.steel, {0, y + h * 0.42, 0}, {0, y + h * 0.8, 0}, 0.36, 0.28, 10, bronze);
	AddLeaves(m.steel, {0, y + h * 0.9, 0}, {0.2, 0.25, 0.2}, bronze, 3, 6);
	m.steel.AddBeam({0, y + h * 0.75, 0.25}, {0.9, y + h * 0.95, 0.5}, 0.14, 0.14, bronze);
	m.steel.AddBeam({0, y + h * 0.75, -0.25}, {0.1, y + h * 0.45, -0.5}, 0.14, 0.14, bronze);
}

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

static HouseModel BuildHouse(const House &house, bool simple)
{
	HouseModel m;
	const Frame f;
	const HouseSpec &spec = GetHouseSpec(house.type);
	if (!house.IsFinished()) {
		AddBuildingSite(m, spec, house.stage, simple);
		return m;
	}
	const double hx = spec.half_size.z, hz = spec.half_size.x, h = spec.height;
	const uint32_t seed = house.variant * 31u + house.type * 7u + static_cast<uint32_t>(house.pos.x) * 131u + static_cast<uint32_t>(house.pos.z) * 17u;
	auto random = [seed](uint32_t k) { return Hash01(seed, k); };
	static constexpr Colour BRICKS[] = {{0.40f, 0.20f, 0.13f}, {0.46f, 0.30f, 0.20f}, {0.52f, 0.44f, 0.33f}, {0.33f, 0.155f, 0.105f}, {0.56f, 0.52f, 0.44f}, {0.47f, 0.41f, 0.36f}};
	static constexpr Colour ROOFS[] = {{0.25f, 0.095f, 0.06f}, {0.20f, 0.08f, 0.055f}, {0.085f, 0.095f, 0.11f}, {0.12f, 0.115f, 0.11f}};
	static constexpr Colour TOYS[] = {{0.55f, 0.05f, 0.04f}, {0.05f, 0.20f, 0.55f}, {0.70f, 0.48f, 0.04f}, {0.08f, 0.42f, 0.12f}, {0.62f, 0.20f, 0.40f}, {0.70f, 0.28f, 0.04f}};
	const bool toy = spec.places == TOYLAND;
	const Colour brick = (toy ? TOYS[house.variant % 6] : BRICKS[house.variant % 6]) * static_cast<float>(0.9 + 0.2 * random(1)), roof = toy ? TOYS[(house.variant % 6 + 1 + house.variant / 6 % 5) % 6] : ROOFS[(house.variant / 6) % 4];
	const Colour stone{0.47f, 0.43f, 0.355f}, plaster = Mix({0.60f, 0.56f, 0.47f}, {0.50f, 0.42f, 0.33f}, random(2)), concrete{0.44f, 0.435f, 0.41f};
	const Colour door = Mix({0.03f, 0.09f, 0.10f}, {0.22f, 0.035f, 0.02f}, random(3));

	/** House with a pitched roof, for a piece of the street. */
	auto gabled = [&](double z0, double z1, double x0, double x1, double eaves, Colour wall, Colour tiles, bool ridge_along, uint32_t k) {
		BuildingModel part;
		const double half_z = (z1 - z0) / 2, half_x = (x1 - x0) / 2;
		const double rise = (ridge_along ? half_x : half_z) * 0.8;
		if (ridge_along) {
			AddGabled(part, half_x, half_z, eaves, eaves + rise, wall, tiles);
		} else {
			AddGabled(part, half_z, half_x, eaves, eaves + rise, wall, tiles);
		}
		Frame at;
		at.origin = {(x0 + x1) / 2, 0, (z0 + z1) / 2};
		Frame turned = at;
		if (!ridge_along) {
			turned.right = {0, 0, -1};
			turned.forward = {1, 0, 0};
		}
		m.walls.Append(part.walls, turned);
		m.roof.Append(part.roof, turned);
		BuildingModel windows;
		const int floors = std::max(1, static_cast<int>(eaves / 2.6)), bays = std::max(2, static_cast<int>(half_z * 2 / 2.6));
		const int entrance = static_cast<int>(Hash01(seed, k) * bays);
		for (int i = 0; i < floors; i++) {
			const double y = eaves / floors * (i + 0.55);
			for (int b = 0; b < bays; b++) {
				const double z = -half_z + half_z * 2 * (b + 0.5) / bays;
				if (simple) {
					AddBox(windows.glass, f, {half_x, y - 0.6, z - 0.5}, {half_x + 0.04, y + 0.6, z + 0.5}, {0.03f, 0.04f, 0.05f});
					continue;
				}
				if (i == 0 && b == entrance) {
					AddBox(windows.walls, f, {half_x, 0, z - 0.5}, {half_x + 0.09, 2.2, z + 0.5}, door);
					AddBox(windows.walls, f, {half_x, -0.6, z - 0.8}, {half_x + 0.7, 0.05, z + 0.8}, STONE);
				} else {
					AddWindow(windows, {half_x, y, z}, {1, 0, 0}, 1.05, 1.3);
				}
				AddWindow(windows, {-half_x, y, z}, {-1, 0, 0}, 1.0, 1.25);
			}
		}
		if (!simple) {
			AddBox(windows.walls, f, {-half_x * 0.45, eaves, half_z - 0.75}, {-half_x * 0.45 + 0.7, eaves + rise + 1.1, half_z - 0.15}, wall * 0.75f);
			if (ridge_along && half_z > 3) {
				for (double s : {-1.0, 1.0}) AddWindow(windows, {0, eaves * 0.6, s * half_z}, {0, 0, s}, 0.9, 1.2);
			}
		}
		m.walls.Append(windows.walls, at);
		m.glass.Append(windows.glass, at);
	};
	/** Office or flats with a flat roof. */
	auto block = [&](double x0, double x1, double z0, double z1, double y0, double y1, Colour wall, Front front, double storey, Colour glass = {0.03f, 0.045f, 0.06f}) {
		AddBlock(m, {x0, y0, z0}, {x1, y1, z1}, wall, front, storey, simple, glass);
		AddFlatRoof(m, {x0, y0, z0}, {x1, y1, z1}, wall * 0.85f, seed + static_cast<uint32_t>(y1), simple);
	};
	const Colour blue_glass{0.035f, 0.075f, 0.11f}, green_glass{0.03f, 0.085f, 0.075f}, gold_glass{0.11f, 0.075f, 0.03f};
	const Colour tint = house.variant % 3 == 0 ? blue_glass : house.variant % 3 == 1 ? green_glass : gold_glass;

	switch (house.type) {
		case 0: AddBox(m.walls, f, {-hx, -0.7, -hz}, {hx, 0.1, hz}, PAVEMENT); AddStatue(m, h); break;

		case 1: // Office tower on a wide foot.
			block(-hx, hx, -hz, hz, -1.5, 7, stone, Front::Curtain, 3.5, tint);
			block(-hx + 1.2, hx - 1.2, -hz + 1.2, hz - 1.2, 7, h, concrete, Front::Bands, 3.4, tint);
			break;
		case 2:
			block(-hx, hx, -hz, hz, -1.5, h, brick, Front::Holes, 3.6);
			AddShops(m, hx, hz, seed, simple);
			break;
		case 3: // Small flats with balconies.
			block(-hx, hx, -hz, hz, -1.5, h, plaster, Front::Holes, 3.2);
			if (!simple) {
				for (double y = h / 3; y < h - 1; y += h / 3) {
					for (double z : {-hz / 2, hz / 2}) {
						AddBox(m.walls, f, {hx, y - 0.1, z - 1.5}, {hx + 1.1, y + 0.05, z + 1.5}, concrete);
						AddBox(m.steel, f, {hx + 1.03, y, z - 1.5}, {hx + 1.1, y + 1.0, z + 1.5}, {0.25f, 0.27f, 0.28f});
					}
				}
			}
			break;
		case 4: { // Church, with the tower at the street.
			const double nave = 4.6;
			gabled(-hz + 0.6, hz - 0.6, -hx, hx - 4.4, h * 0.75, STONE * 1.1f, ROOFS[2], false, 5);
			AddBox(m.walls, f, {hx - 4.6, -1.5, -2.3}, {hx, h * 1.9, 2.3}, STONE * 1.15f);
			for (double y : {h * 0.75, h * 1.55}) {
				AddWindow(m, {hx, y, 0}, {1, 0, 0}, 1.1, 2.2);
				for (double z : {-1.0, 1.0}) AddWindow(m, {hx - 2.3, y, z * 2.3}, {0, 0, z}, 1.1, 2.2);
			}
			AddBox(m.walls, f, {hx, 0, -0.9}, {hx + 0.12, 2.8, 0.9}, {0.10f, 0.055f, 0.03f});
			/* Pointed spire with four sides. */
			const Vec3 tip{hx - 2.3, h * 1.9 + 9, 0};
			const Vec3 base[4] = {{hx + 0.2, h * 1.9, -2.5}, {hx + 0.2, h * 1.9, 2.5}, {hx - 4.8, h * 1.9, 2.5}, {hx - 4.8, h * 1.9, -2.5}};
			for (int i = 0; i < 4; i++) {
				const Vec3 a = base[i], b = base[(i + 1) % 4];
				const Vec3 mid = (a + b) * 0.5 - Vec3{hx - 2.3, h * 1.9, 0};
				const Vec3 n = Normalise({mid.x, 1, mid.z});
				const uint32_t v = m.roof.AddVertex(a, n, ROOFS[2]);
				m.roof.AddVertex(b, n, ROOFS[2]);
				m.roof.AddVertex(tip, n, ROOFS[2]);
				m.roof.AddTriangle(v, v + 1, v + 2);
			}
			m.steel.AddBeam(tip, tip + Vec3{0, 1.4, 0}, 0.1, 0.1, {0.5f, 0.38f, 0.1f});
			m.steel.AddBeam(tip + Vec3{0, 0.9, -0.4}, tip + Vec3{0, 0.9, 0.4}, 0.1, 0.1, {0.5f, 0.38f, 0.1f});
			(void)nave;
			break;
		}
		case 5: // Grand offices, in three steps.
			block(-hx, hx, -hz, hz, -1.5, h * 0.35, stone, Front::Holes, 3.8);
			block(-hx + 1.1, hx - 1.1, -hz + 1.1, hz - 1.1, h * 0.35, h * 0.75, stone, Front::Holes, 3.5);
			block(-hx + 2.4, hx - 2.4, -hz + 2.4, hz - 2.4, h * 0.75, h, stone, Front::Holes, 3.5);
			break;
		case 6: { // Curved offices: a glass drum.
			block(-hx, hx, -hz, hz, -1.5, 5, concrete, Front::Curtain, 5, tint);
			const double r = std::min(hx, hz) - 0.6;
			const int sides = simple ? 12 : 28;
			AddCylinder(m.glass, {0, 5, 0}, {0, h, 0}, r, r, sides, tint);
			for (double y = 5; y <= h; y += simple ? 10 : 3.5) AddCylinder(m.walls, {0, y - 0.3, 0}, {0, y + 0.3, 0}, r + 0.15, r + 0.15, sides, concrete);
			AddCylinder(m.roof, {0, h, 0}, {0, h + 1.2, 0}, r * 0.7, r * 0.7, sides, concrete * 0.8f);
			break;
		}
		case 7: { // Town houses in a row, each with its own colour.
			const int count = 3;
			for (int i = 0; i < count; i++) {
				const Colour wall = BRICKS[(house.variant + i * 2) % 6];
				gabled(-hz + hz * 2 * i / count, -hz + hz * 2 * (i + 1) / count, -hx + 0.5, hx - 0.5, h - 0.6 * (i % 2), wall, ROOFS[(house.variant + i) % 4], i % 2 == 0, 30 + i);
			}
			break;
		}
		case 8: // Hotel with a canopy and a sign.
			block(-hx, hx, -hz, hz, -1.5, 5, stone, Front::Curtain, 5, tint);
			block(-hx + 1, hx - 1, -hz + 0.5, hz - 0.5, 5, h, plaster, Front::Holes, 3.3);
			AddBox(m.walls, f, {hx, 3.6, -4}, {hx + 2.4, 4.0, 4}, {0.35f, 0.05f, 0.035f});
			AddBox(m.walls, f, {hx - 0.9, h * 0.45, hz - 2.4}, {hx + 0.4, h * 0.9, hz - 1.6}, {0.35f, 0.05f, 0.035f});
			break;
		case 9: AddLawn(m, -hx, hx, -hz, hz, PAVEMENT); AddStatue(m, h); if (!simple) { for (double z : {-hz + 1.5, hz - 1.5}) AddGardenTree(m, -hx + 1.5, z, 0.6, seed, simple); } break;
		case 10: { // Fountain.
			AddLawn(m, -hx, hx, -hz, hz, PAVEMENT);
			AddCylinder(m.walls, {0, -0.3, 0}, {0, 0.7, 0}, 4.0, 4.0, 24, STONE);
			AddCylinder(m.glass, {0, 0.6, 0}, {0, 0.74, 0}, 3.6, 3.6, 24, {0.05f, 0.10f, 0.12f});
			AddCylinder(m.walls, {0, 0.7, 0}, {0, 2.2, 0}, 0.4, 0.25, 10, STONE);
			AddCylinder(m.walls, {0, 2.0, 0}, {0, 2.4, 0}, 0.5, 1.4, 16, STONE);
			AddCylinder(m.steel, {0, 2.4, 0}, {0, h + 0.8, 0}, 0.12, 0.03, 6, {0.55f, 0.6f, 0.62f});
			break;
		}
		case 11: case 12: { // Park or garden.
			AddLawn(m, -hx, hx, -hz, hz);
			AddBox(m.walls, f, {-hx, -0.5, -0.8}, {hx, 0.1, 0.8}, {0.38f, 0.32f, 0.22f});
			if (house.type == 12) AddBox(m.walls, f, {-0.8, -0.5, -hz}, {0.8, 0.105, hz}, {0.38f, 0.32f, 0.22f});
			const int trees = house.type == 11 ? 5 : 3;
			for (int i = 0; i < trees; i++) {
				const double x = -hx + 1.8 + (hx * 2 - 3.6) * random(40 + i), side = i % 2 == 0 ? 1 : -1;
				AddGardenTree(m, x, side * (2.4 + (hz - 4) * random(50 + i)), 0.75 + 0.5 * random(60 + i), seed + i, simple);
			}
			if (!simple) {
				for (double x : {-hx + 0.3, hx - 0.3}) {
					for (double side : {-1.0, 1.0}) AddBox(m.leaves, f, {x - 0.35, -0.2, std::min(side * 1.2, side * (hz - 0.1))}, {x + 0.35, 0.9, std::max(side * 1.2, side * (hz - 0.1))}, {0.05f, 0.09f, 0.025f});
				}
				for (double z : {-1.5, 1.5}) AddBox(m.walls, f, {-1.0, 0.4, z - 0.25}, {1.0, 0.5, z + 0.25}, {0.2f, 0.13f, 0.07f});
			}
			break;
		}
		case 13: // Stone offices with a green roof.
			block(-hx, hx, -hz, hz, -1.5, h - 5, stone, Front::Holes, 3.7);
			AddBlock(m, {-hx + 1.2, h - 5, -hz + 1.2}, {hx - 1.2, h, hz - 1.2}, {0.17f, 0.34f, 0.27f}, Front::Holes, 5, simple);
			AddFlatRoof(m, {-hx + 1.2, h - 5, -hz + 1.2}, {hx - 1.2, h, hz - 1.2}, {0.17f, 0.34f, 0.27f}, seed, simple);
			AddShops(m, hx, hz, seed, simple);
			break;
		case 14: case 15:
			block(-hx, hx, -hz, hz, -1.5, h, house.type == 14 ? brick : plaster, Front::Holes, 3.6);
			AddShops(m, hx, hz, seed, simple);
			AddBox(m.walls, f, {hx - 0.1, h + 0.3, -hz * 0.4}, {hx + 0.1, h + 1.6, hz * 0.4}, brick * 0.9f);
			break;
		case 16: // Arcade with a glass roof.
			block(-hx, hx, -hz, -2.2, -1.5, h, brick, Front::Holes, 3.8);
			block(-hx, hx, 2.2, hz, -1.5, h, brick, Front::Holes, 3.8);
			for (double z : {-1.0, 1.0}) m.glass.AddQuad({-hx, h - 1.5, z * 2.3}, {hx, h - 1.5, z * 2.3}, {hx, h + 0.8, 0}, {-hx, h + 0.8, 0}, Normalise({0, 1, z}), {0.09f, 0.13f, 0.14f});
			AddBox(m.walls, f, {hx - 0.4, 4.2, -2.3}, {hx, 6, 2.3}, STONE);
			AddShops(m, hx, hz, seed, simple);
			break;
		case 17: block(-hx, hx, -hz, hz, -1.5, h, {0.30f, 0.32f, 0.33f}, Front::Curtain, 3.5, tint); break;
		case 18: { // Storehouse with large doors.
			AddBox(m.walls, f, {-hx, -1.5, -hz}, {hx, h, hz}, brick);
			AddFlatRoof(m, {-hx, -1.5, -hz}, {hx, h, hz}, brick * 0.8f, seed, simple);
			for (int i = 0; i < 3; i++) {
				const double z = -hz + hz * 2 * (i + 0.5) / 3;
				AddBox(m.walls, f, {hx, 0, z - 1.7}, {hx + 0.1, 3.8, z + 1.7}, {0.05f, 0.13f, 0.17f});
				if (!simple) for (double y : {6.0, 9.5}) AddWindow(m, {hx, y, z}, {1, 0, 0}, 2.2, 1.4);
			}
			break;
		}
		case 19: // Terraced offices: each part steps back.
			for (int i = 0; i < 4; i++) block(-hx, hx - i * (hx * 0.36), -hz + i * 0.5, hz - i * 0.5, i == 0 ? -1.5 : h * i / 4, h * (i + 1) / 4, concrete * 1.1f, Front::Bands, 3.4, tint);
			if (!simple) for (int i = 1; i < 4; i++) for (double z : {-hz * 0.5, hz * 0.5}) AddLeaves(m.leaves, {hx - i * (hx * 0.36) + hx * 0.18, h * i / 4 + 0.8, z}, {0.8, 0.8, 1.8}, {0.07f, 0.12f, 0.03f}, seed + i, 5);
			break;
		case 20: case 29: { // Stadium.
			AddLawn(m, -hx, hx, -hz, hz, {0.10f, 0.20f, 0.045f});
			const Colour stand = house.type == 20 ? brick : concrete;
			for (int side = 0; side < 4; side++) {
				const bool along_z = side % 2 == 0;
				const double sign = side < 2 ? 1 : -1, reach = along_z ? hx : hz, half = along_z ? hz : hx - 4.6;
				for (int row = 0; row < 4; row++) {
					const double outer = reach - 0.2, inner = reach - 1.4 - (3 - row) * 1.05, y = (row + 1) * h * 0.13;
					const Vec3 lo = along_z ? Vec3{std::min(sign * inner, sign * outer), -0.5, -half} : Vec3{-half, -0.5, std::min(sign * inner, sign * outer)};
					const Vec3 hi = along_z ? Vec3{std::max(sign * inner, sign * outer), y, half} : Vec3{half, y, std::max(sign * inner, sign * outer)};
					AddBox(m.walls, f, lo, hi, Mix(stand, {0.10f, 0.16f, 0.35f}, row % 2 * 0.5));
				}
				/* Roof over the stands. */
				const double y = h * 0.85, in = sign * (reach - 5.2), out = sign * (reach + 0.1);
				if (along_z) {
					AddBox(m.roof, f, {std::min(in, out), y, -half}, {std::max(in, out), y + 0.25, half}, {0.45f, 0.45f, 0.43f});
					AddBox(m.walls, f, {std::min(sign * (reach - 0.25), out), -0.5, -half}, {std::max(sign * (reach - 0.25), out), y, half}, stand);
				} else if (house.type == 29) {
					AddBox(m.roof, f, {-half, y, std::min(in, out)}, {half, y + 0.25, std::max(in, out)}, {0.45f, 0.45f, 0.43f});
				}
			}
			AddBox(m.walls, f, {-hx + 5.6, 0, -0.06}, {hx - 5.6, 0.09, 0.06}, PAINT);
			for (double x : {-1.0, 1.0}) {
				for (double z : {-1.0, 1.0}) {
					AddCylinder(m.steel, {x * (hx - 0.5), 0, z * (hz - 0.5)}, {x * (hx - 0.5), h * 1.5, z * (hz - 0.5)}, 0.2, 0.12, 6, DARK_STEEL);
					AddBox(m.steel, f, {x * (hx - 0.5) - 0.3, h * 1.5, z * (hz - 0.5) - 1.1}, {x * (hx - 0.5) + 0.3, h * 1.5 + 1.4, z * (hz - 0.5) + 1.1}, {0.7f, 0.68f, 0.55f});
				}
			}
			break;
		}
		case 21: gabled(-hz, -hz * 0.05, -hx + 0.6, hx - 0.6, h, brick, roof, true, 7); gabled(-hz * 0.05, hz, -hx + 0.6, hx - 0.6, h * 0.93, BRICKS[(house.variant + 2) % 6], roof, true, 8); break;
		case 22: gabled(-hz + 0.8, hz - 0.8, -hx + 0.4, hx - 0.9, h * 0.8, plaster, house.variant % 2 == 0 ? Colour{0.30f, 0.235f, 0.12f} : roof, true, 9); break;
		case 23: // Detached house with a garage or a tree.
			gabled(-hz + 0.4, hz * 0.35, -hx + 0.4, hx - 0.8, h, brick, roof, house.variant % 2 == 0, 10);
			if (house.variant % 3 == 0) {
				AddBox(m.walls, f, {-hx + 1.2, -1, hz * 0.35}, {hx - 1.4, 2.7, hz - 0.6}, brick * 0.92f);
				AddBox(m.roof, f, {-hx + 1, 2.7, hz * 0.35}, {hx - 1.2, 2.95, hz - 0.4}, {0.14f, 0.14f, 0.135f});
				AddBox(m.walls, f, {hx - 1.4, 0, hz * 0.35 + 0.4}, {hx - 1.33, 2.3, hz - 1}, {0.45f, 0.44f, 0.40f});
			} else {
				AddGardenTree(m, 0, hz * 0.75, 0.6 + 0.3 * random(8), seed, simple);
			}
			break;
		case 24: block(-hx, hx, -hz, hz, -1.5, h, house.variant % 2 == 0 ? plaster : brick, Front::Holes, 3.1); break;
		case 25:
			block(-hx, hx, -hz, hz, -1.5, 4.5, concrete, Front::Curtain, 4.5, tint);
			block(-hx + 0.8, hx - 0.8, -hz + 0.8, hz - 0.8, 4.5, h, {0.33f, 0.31f, 0.29f}, Front::Curtain, 3.4, tint);
			break;
		case 26: // Old department store with a small dome.
			block(-hx, hx, -hz, hz, -1.5, h, stone * 1.08f, Front::Holes, 4.2);
			AddShops(m, hx, hz, seed, simple);
			AddCylinder(m.walls, {hx - 2.4, h, hz - 2.4}, {hx - 2.4, h + 2.6, hz - 2.4}, 2.1, 2.1, 16, stone);
			AddLeaves(m.roof, {hx - 2.4, h + 2.6, hz - 2.4}, {2.2, 2.4, 2.2}, {0.17f, 0.34f, 0.27f}, 2, 10);
			break;
		case 27:
			block(-hx, hx, -hz, hz, -1.5, h, {0.52f, 0.49f, 0.43f}, Front::Bands, 5.2, tint);
			AddShops(m, hx, hz, seed, simple);
			AddBox(m.walls, f, {hx, h * 0.62, -hz * 0.55}, {hx + 0.35, h * 0.62 + 2, hz * 0.55}, {0.40f, 0.05f, 0.04f});
			break;
		case 28: { // Theatre with columns.
			gabled(-hz, hz, -hx, hx - 2, h * 0.8, stone, ROOFS[2], false, 11);
			AddBox(m.walls, f, {hx - 2.2, h * 0.62, -hz}, {hx + 0.3, h * 0.75, hz}, stone * 1.1f);
			AddBox(m.walls, f, {hx - 2.2, -0.8, -hz}, {hx + 0.6, 0.35, hz}, stone * 0.9f);
			for (int i = 0; i < 6; i++) AddCylinder(m.walls, {hx - 0.4, 0.3, -hz + 0.9 + (hz * 2 - 1.8) * i / 5}, {hx - 0.4, h * 0.62, -hz + 0.9 + (hz * 2 - 1.8) * i / 5}, 0.45, 0.36, simple ? 6 : 12, stone * 1.15f);
			break;
		}
		case 30:
			block(-hx, hx, -hz, hz, -1.5, h * 0.7, {0.42f, 0.44f, 0.45f}, Front::Curtain, 3.5, blue_glass);
			block(-hx + 0.6, hx * 0.2, -hz + 0.6, hz - 0.6, h * 0.7, h, {0.42f, 0.44f, 0.45f}, Front::Curtain, 3.5, blue_glass);
			break;
		case 31: // Cinema with a lit front.
			AddBox(m.walls, f, {-hx, -1.5, -hz}, {hx, h, hz}, plaster);
			AddFlatRoof(m, {-hx, -1.5, -hz}, {hx, h, hz}, plaster * 0.8f, seed, simple);
			AddBox(m.glass, f, {hx, 0.3, -hz + 1}, {hx + 0.08, 3.2, hz - 1}, {0.05f, 0.05f, 0.05f});
			AddBox(m.walls, f, {hx, 3.4, -hz + 0.6}, {hx + 1.8, 4.6, hz - 0.6}, {0.62f, 0.58f, 0.45f});
			AddBox(m.walls, f, {hx, 4.6, -0.8}, {hx + 0.7, h + 3, 0.8}, {0.42f, 0.05f, 0.04f});
			break;
		case 32: // Shopping centre around a glass hall.
			block(-hx, hx, -hz, -3, -1.5, h * 0.75, brick, Front::Bands, 4.6, tint);
			block(-hx, hx, 3, hz, -1.5, h * 0.75, brick, Front::Bands, 4.6, tint);
			AddBlock(m, {-hx + 1.5, -1.5, -3}, {hx - 1, h, 3}, {0.34f, 0.36f, 0.36f}, Front::Curtain, 4, simple, tint);
			for (double z : {-1.0, 1.0}) m.glass.AddQuad({-hx + 1.5, h, z * 3.1}, {hx - 1, h, z * 3.1}, {hx - 1, h + 2, 0}, {-hx + 1.5, h + 2, 0}, Normalise({0, 1.5, z}), {0.08f, 0.12f, 0.13f});
			break;
		default: block(-hx, hx, -hz, hz, -1.5, h, brick, Front::Holes, 3.4); break;
	}

	/* Paving or a lawn between the house and the street. */
	if (house.type == 21 || house.type == 22 || house.type == 23 || house.type == 7) {
		AddLawn(m, -hx, hx, -hz, hz);
	}
	return m;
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

TownModel BuildTownCell(const World &world, int x, int z, bool simple)
{
	TownModel model, whole;
	const Vec3 corner{x * TOWN_CELL, 0, z * TOWN_CELL};
	ForTownCell(world, x, z,
		[&](HouseID, const House &h) {
			const HouseModel house = BuildHouse(h, simple);
			const Frame f = Frame::Upright(Vec3{h.pos.x, h.height, h.pos.z} - corner, h.heading);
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
