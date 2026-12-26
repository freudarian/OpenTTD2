/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file road.cpp Implementation of the road network and the planning of roads. */

#include "road.h"
#include "bridge.h"
#include "road_vehicle.h"
#include "world.h"

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <limits>
#include <tuple>

namespace rf {

static std::string Format(const char *format, ...)
{
	char buffer[256];
	va_list args;
	va_start(args, format);
	std::vsnprintf(buffer, sizeof(buffer), format, args);
	va_end(args);
	return buffer;
}

static int32_t ToMillimetres(double metres) { return static_cast<int32_t>(std::lround(metres * 1000)); }

double RoadCurveSpeed(double curvature)
{
	/* A passenger in a bus still finds 2 m/s2 to the side comfortable enough. */
	const double k = std::abs(curvature);
	return k < 1e-6 ? 1e3 : std::sqrt(2 / k);
}

double DistanceToBox(Vec2 p, Vec2 pos, double heading, Vec2 half_size)
{
	const Vec2 along = FromHeading(heading), rel = p - pos;
	const double dx = std::max(0.0, std::abs(Dot(rel, along)) - half_size.x);
	const double dz = std::max(0.0, std::abs(Dot(rel, LeftOf(along))) - half_size.z);
	return Length(Vec2{dx, dz});
}

/* ---- Finding things. ---- */

void AreaIndex::Remove(uint32_t id, Vec2 low, Vec2 high)
{
	this->ForCells(low, high, [&](uint32_t cell) {
		auto it = this->cells.find(cell);
		if (it == this->cells.end()) return;
		std::erase(it->second, id);
		if (it->second.empty()) this->cells.erase(it);
	});
}

std::vector<uint32_t> AreaIndex::Find(Vec2 low, Vec2 high) const
{
	std::vector<uint32_t> found;
	this->ForCells(low, high, [&](uint32_t cell) {
		auto it = this->cells.find(cell);
		if (it != this->cells.end()) found.insert(found.end(), it->second.begin(), it->second.end());
	});
	std::sort(found.begin(), found.end());
	found.erase(std::unique(found.begin(), found.end()), found.end());
	return found;
}

/* ---- The network. ---- */

double Road::HeadingFrom(RoadNodeID node) const
{
	return node == this->start ? this->At(0).heading : WrapAngle(this->At(this->Length()).heading + PI);
}

/** A curve as points at even steps. */
struct Trace {
	std::vector<Vec3> points;
	double step = 0;
	Vec2 low, high;

	Trace(const Alignment &alignment, double from, double to, double wanted_step = 2)
	{
		const size_t steps = std::max<size_t>(1, static_cast<size_t>(std::ceil((to - from) / wanted_step)));
		this->step = (to - from) / static_cast<double>(steps);
		this->points.reserve(steps + 1);
		for (size_t i = 0; i <= steps; i++) this->points.push_back(alignment.AtStation(from + this->step * static_cast<double>(i)).pos);
		this->low = this->high = this->points[0].Flat();
		for (const Vec3 &p : this->points) {
			this->low = {std::min(this->low.x, p.x), std::min(this->low.z, p.z)};
			this->high = {std::max(this->high.x, p.x), std::max(this->high.z, p.z)};
		}
	}

	/** Boxes with some space around them. */
	Vec2 Low(double space) const { return this->low - Vec2{space, space}; }
	Vec2 High(double space) const { return this->high + Vec2{space, space}; }
	bool IsNear(Vec2 p, double space) const { return p.x >= this->low.x - space && p.z >= this->low.z - space && p.x <= this->high.x + space && p.z <= this->high.z + space; }
};

/** Call a function with the distances along both curves for each place where they cross. */
template <typename Tfunc>
static void ForIntersections(const Trace &a, const Trace &b, Tfunc func)
{
	for (size_t i = 0; i + 1 < a.points.size(); i++) {
		const Vec2 p = a.points[i].Flat(), d = a.points[i + 1].Flat() - p;
		if (!b.IsNear(p, a.step + b.step)) continue;
		for (size_t j = 0; j + 1 < b.points.size(); j++) {
			const Vec2 q = b.points[j].Flat(), rel = q - p;
			if (std::abs(rel.x) + std::abs(rel.z) > 2 * (a.step + b.step)) continue;
			const Vec2 e = b.points[j + 1].Flat() - q;
			const double cross = Cross(d, e);
			if (std::abs(cross) < 1e-9) continue;
			const double t = Cross(rel, e) / cross, u = Cross(rel, d) / cross;
			if (t >= 0 && t < 1 && u >= 0 && u < 1) func(a.step * (static_cast<double>(i) + t), b.step * (static_cast<double>(j) + u));
		}
	}
}

static Trace TraceRoad(const Road &road) { return Trace(road.shape->alignment, road.from, road.to); }

/** Space around a road in the index. */
static constexpr double INDEX_SPACE = 8;

const Road *RoadNetwork::Get(RoadID id) const
{
	auto it = this->roads.find(id);
	return it == this->roads.end() ? nullptr : &it->second;
}

const RoadNode *RoadNetwork::GetNode(RoadNodeID id) const
{
	auto it = this->nodes.find(id);
	return it == this->nodes.end() ? nullptr : &it->second;
}

RoadNetwork::Place RoadNetwork::Closest(Vec2 pos, double reach) const
{
	Place best;
	best.distance = reach;
	for (RoadID id : this->Near(pos - Vec2{reach, reach}, pos + Vec2{reach, reach})) {
		const Road &road = this->roads.at(id);
		const Trace trace = TraceRoad(road);
		for (size_t i = 0; i + 1 < trace.points.size(); i++) {
			const Vec2 a = trace.points[i].Flat(), d = trace.points[i + 1].Flat() - a;
			const double t = std::clamp(Dot(pos - a, d) / std::max(Dot(d, d), 1e-9), 0.0, 1.0);
			const double distance = Distance(pos, a + d * t);
			if (distance < best.distance) best = {id, trace.step * (static_cast<double>(i) + t), distance};
		}
	}
	return best;
}

void RoadNetwork::Add(RoadID id, const Road &road)
{
	for (const auto &[node, at] : {std::pair(road.start, 0.0), std::pair(road.end, road.Length())}) {
		RoadNode &n = this->nodes[node];
		const Vec3 pos = road.At(at).pos;
		if (n.roads.empty()) {
			n.pos = pos.Flat();
			n.height = pos.y;
		}
		n.roads.insert(std::upper_bound(n.roads.begin(), n.roads.end(), id), id);
	}
	const Trace trace = TraceRoad(road);
	this->index.Add(id, trace.Low(INDEX_SPACE), trace.High(INDEX_SPACE));
	this->roads.emplace(id, road);
}

void RoadNetwork::Remove(RoadID id)
{
	auto it = this->roads.find(id);
	for (RoadNodeID node : {it->second.start, it->second.end}) {
		auto n = this->nodes.find(node);
		if (n == this->nodes.end()) continue; // Both ends were the same.
		std::erase(n->second.roads, id);
		if (n->second.roads.empty()) this->nodes.erase(n);
	}
	const Trace trace = TraceRoad(it->second);
	this->index.Remove(id, trace.Low(INDEX_SPACE), trace.High(INDEX_SPACE));
	std::erase_if(this->crossings, [id](const LevelCrossing &c) { return c.road == id; });
	this->roads.erase(it);
}

void RoadNetwork::DropCrossings(SectionID section)
{
	std::erase_if(this->crossings, [section](const LevelCrossing &c) { return c.section == section; });
}

void RoadNetwork::ReplaceShape(const std::shared_ptr<const RoadShape> &from, const std::shared_ptr<const RoadShape> &to)
{
	for (auto &[id, road] : this->roads) {
		if (road.shape == from) road.shape = to;
	}
}

void RoadNetwork::ChangeOwner(CompanyID from, CompanyID to)
{
	for (auto &[id, road] : this->roads) {
		if (road.owner == from) road.owner = to;
		if (road.tram && road.tram_owner == from) road.tram_owner = to;
	}
}

void RoadNetwork::FindCrossings(const World &world, const std::vector<RoadID> &changed)
{
	const size_t before = this->crossings.size();
	for (RoadID id : changed) {
		auto it = this->roads.find(id);
		if (it == this->roads.end()) continue;
		std::erase_if(this->crossings, [id](const LevelCrossing &c) { return c.road == id; });
		if (world.Sections().empty()) continue;
		const Road &road = it->second;
		const Trace trace = TraceRoad(road);
		for (SectionID section_id : world.SectionsNear(trace.Low(2), trace.High(2))) {
			const TrackSection &section = *world.GetSection(section_id);
			ForIntersections(trace, Trace(section.alignment, 0, section.alignment.HorizontalLength()), [&](double at, double section_at) {
				const Vec3 p = road.At(at).pos;
				if (std::abs(p.y - section.alignment.AtStation(section_at).pos.y) > rules::ROAD_LEVEL + 0.2) return;
				if (road.StructureAt(at) != StructureType::Earth || StructureAt(section.spans, section_at) != StructureType::Earth) return;
				this->crossings.push_back({id, at, section_id, section_at, p.Flat()});
			});
		}
	}
	if (this->crossings.empty() && before == 0) return;
	std::sort(this->crossings.begin(), this->crossings.end(), [](const LevelCrossing &a, const LevelCrossing &b) { return std::tie(a.road, a.road_at, a.section, a.section_at) < std::tie(b.road, b.road_at, b.section, b.section_at); });
}

/* ---- Planning. ---- */

/** Call a function for each ground sample within a distance of a point. */
template <typename Tfunc>
static void ForSamplesNear(const Terrain &terrain, Vec2 centre, double radius, Tfunc func)
{
	const int x0 = std::max(0, static_cast<int>(std::ceil((centre.x - radius) / Terrain::SPACING)));
	const int x1 = std::min(terrain.SamplesX() - 1, static_cast<int>(std::floor((centre.x + radius) / Terrain::SPACING)));
	const int z0 = std::max(0, static_cast<int>(std::ceil((centre.z - radius) / Terrain::SPACING)));
	const int z1 = std::min(terrain.SamplesZ() - 1, static_cast<int>(std::floor((centre.z + radius) / Terrain::SPACING)));
	for (int z = z0; z <= z1; z++) {
		for (int x = x0; x <= x1; x++) {
			const uint32_t index = terrain.Index(x, z);
			func(index, terrain.SamplePos(index));
		}
	}
}

/** Call a function for each standing tree in the blocks around a box. */
template <typename Tfunc>
static void ForTreesNear(const World &world, Vec2 low, Vec2 high, Tfunc func)
{
	constexpr double SIZE = Terrain::CHUNK_CELLS * Terrain::SPACING;
	const Terrain &terrain = world.Ground();
	const int x1 = std::min(terrain.ChunksX() - 1, static_cast<int>(high.x / SIZE)), z1 = std::min(terrain.ChunksZ() - 1, static_cast<int>(high.z / SIZE));
	for (int z = std::max(0, static_cast<int>(low.z / SIZE)); z <= z1; z++) {
		for (int x = std::max(0, static_cast<int>(low.x / SIZE)); x <= x1; x++) {
			world.ForTreesIn(static_cast<uint32_t>(z * terrain.BlocksX() + x), [&](TreeID id, const Tree &tree) {
				if (tree.pos.x >= low.x && tree.pos.z >= low.z && tree.pos.x <= high.x && tree.pos.z <= high.z) func(id, tree);
			});
		}
	}
}

std::vector<uint32_t> TreesNear(const World &world, Vec2 pos, double heading, Vec2 half_size, double space)
{
	std::vector<uint32_t> trees;
	const double reach = Length(half_size) + space;
	ForTreesNear(world, pos - Vec2{reach, reach}, pos + Vec2{reach, reach}, [&](TreeID id, const Tree &tree) {
		if (DistanceToBox(tree.pos, pos, heading, half_size) <= space) trees.push_back(id);
	});
	return trees;
}

PadPlan PlanPad(const World &world, Vec2 pos, double heading, Vec2 half_size, double height, double reach)
{
	PadPlan plan;
	const Terrain &terrain = world.Ground();
	const Vec2 along = FromHeading(heading), across = LeftOf(along);
	ForSamplesNear(terrain, pos, Length(half_size) + reach + 4, [&](uint32_t index, Vec2 p) {
		const Vec2 rel = p - pos;
		const double dx = std::max(0.0, std::abs(Dot(rel, along)) - half_size.x), dz = std::max(0.0, std::abs(Dot(rel, across)) - half_size.z);
		const double out = std::max(0.0, Length(Vec2{dx, dz}) - 3);
		if (out > reach) return;
		const int32_t before = terrain.RawHeight(index);
		const double now = before / 1000.0;
		const int32_t after = ToMillimetres(std::clamp(now, height - out / rules::FILL_SLOPE, height + out / rules::CUT_SLOPE));
		if (after == before) return;
		if (world.IsLocked(index) || world.IsRiver(index)) {
			if (out == 0) plan.gap = std::max(plan.gap, height - now);
			return;
		}
		if (out == 0) plan.worst = std::max(plan.worst, std::abs(after - before) / 1000.0);
		plan.terrain.push_back({index, before, after});
	});
	return plan;
}

/** Collects the parts of a road plan. */
class RoadPlanner {
public:
	RoadPlanner(const World &world, const RoadDraft &draft, CompanyID company) : world(world), roads(world.Roads()), company(company) { this->plan.draft = draft; }

	RoadPlan Run()
	{
		RoadDraft &draft = this->plan.draft;
		if (draft.points.size() < 2) return this->TooShort();
		if (!this->ConnectEnd(draft.start, draft.points.front(), 0) || !this->ConnectEnd(draft.end, draft.points.back(), draft.points.size() - 1)) return std::move(this->plan);
		if (draft.start.node != INVALID_ID && draft.start.node == draft.end.node) return this->TooShort();

		this->alignment = Alignment(draft.points);
		if (!this->alignment.IsValid() || this->alignment.HorizontalLength() < rules::ROAD_MIN_LENGTH) return this->TooShort();
		if (!this->CheckInsideMap()) return std::move(this->plan);
		this->FindMeets();
		this->Trace();
		this->CheckCorners();
		this->CheckGrades();
		this->CheckAngles();
		this->CheckSpace();
		if (const std::optional<double> hit = HitsAqueduct(this->world, this->alignment, rules::ROAD_CLEARANCE)) this->AddIssue(IssueType::WaterClearance, *hit, *hit, this->alignment.AtStation(*hit).pos, "An aqueduct is in the way.", "Lead the road lower below it, or above it.");
		this->ChooseStructures();
		this->CheckBuildings();
		this->CheckLand();
		if (this->company == 0 && !this->plan.issues.empty()) return std::move(this->plan); // A town just tries something else.
		this->ShapeGround();
		this->FindTrees();
		this->AddCosts();

		auto shape = std::make_shared<RoadShape>();
		shape->points = this->plan.draft.points;
		shape->spans = std::move(this->spans);
		shape->alignment = std::move(this->alignment);
		this->plan.shape = std::move(shape);
		return std::move(this->plan);
	}

private:
	/** A way near the new road. */
	struct Neighbour {
		bool track;
		uint32_t id;
		rf::Trace trace;
	};

	const World &world;
	const RoadNetwork &roads;
	CompanyID company;
	RoadPlan plan;
	Alignment alignment;
	std::vector<StructureSpan> spans;
	std::vector<Neighbour> neighbours;
	std::vector<TrackPose> poses;
	std::vector<uint8_t> force_bridge, force_tunnel;
	double step = 1;

	double Station(size_t i) const { return this->step * static_cast<double>(i); }

	Issue &AddIssue(IssueType type, double from, double to, Vec3 at, std::string message, std::string fix)
	{
		Issue issue{type, from, to, at};
		issue.message = std::move(message);
		issue.fix = std::move(fix);
		return this->plan.issues.emplace_back(std::move(issue));
	}

	RoadPlan TooShort()
	{
		Vec3 at;
		if (!this->plan.draft.points.empty()) at = {this->plan.draft.points[0].pos.x, this->plan.draft.points[0].height, this->plan.draft.points[0].pos.z};
		this->AddIssue(IssueType::TooShort, 0, 0, at, "The road is too short.", Format("Make it at least %.0f m long.", rules::ROAD_MIN_LENGTH));
		return std::move(this->plan);
	}

	/** Move an end onto what it connects to. */
	bool ConnectEnd(RoadEnd &end, ControlPoint &point, size_t control)
	{
		auto fail = [&](const char *message, const char *fix) {
			this->AddIssue(IssueType::Join, 0, 0, {point.pos.x, point.height, point.pos.z}, message, fix).control = static_cast<int>(control);
			return false;
		};
		if (end.road != INVALID_ID) {
			const Road *road = this->roads.Get(end.road);
			if (road == nullptr || !(end.at >= 0 && end.at <= road->Length())) return fail("There is no road here any more.", "Choose another place.");
			/* Close to a junction, use that one. */
			if (end.at < rules::ROAD_MIN_LENGTH && end.at <= road->Length() / 2) {
				end = {road->start};
			} else if (road->Length() - end.at < rules::ROAD_MIN_LENGTH) {
				end = {road->end};
			} else {
				if (road->StructureAt(end.at) != StructureType::Earth) return fail("There can be no junction on a bridge or in a tunnel.", "Connect to the road beside it.");
				const Vec3 pos = road->At(end.at).pos;
				point.pos = pos.Flat();
				point.height = pos.y;
				end.node = INVALID_ID;
				return true;
			}
		}
		if (end.node == INVALID_ID) return true;
		const RoadNode *node = this->roads.GetNode(end.node);
		if (node == nullptr) return fail("There is no road here any more.", "Choose another place.");
		if (node->roads.size() >= rules::ROAD_MAX_ARMS) return fail("This junction is full.", "Connect to the road a little further on.");
		point.pos = node->pos;
		point.height = node->height;
		return true;
	}

	bool CheckInsideMap()
	{
		constexpr double MARGIN = 20;
		const rf::Trace trace(this->alignment, 0, this->alignment.HorizontalLength(), 8);
		if (trace.low.x >= MARGIN && trace.low.z >= MARGIN && trace.high.x <= this->world.Ground().SizeX() - MARGIN && trace.high.z <= this->world.Ground().SizeZ() - MARGIN) return true;
		this->AddIssue(IssueType::OutsideMap, 0, 0, trace.points[0], "The road leaves the map.", "Keep it at least 20 m from the edge.");
		return false;
	}

	/** Roads that touch the place where an end connects. */
	bool IsAttached(const RoadEnd &end, const Neighbour &n) const
	{
		if (n.track) return false;
		if (end.road != INVALID_ID) return n.id == end.road;
		if (end.node == INVALID_ID) return false;
		const Road &road = *this->roads.Get(n.id);
		return road.start == end.node || road.end == end.node;
	}

	/** Is a crossing with a neighbour here only the junction at the end? */
	bool IsAtEnd(const Neighbour &n, double station, double reach) const
	{
		return (station < reach && this->IsAttached(this->plan.draft.start, n)) ||
			(station > this->alignment.HorizontalLength() - reach && this->IsAttached(this->plan.draft.end, n));
	}

	TrackPose PoseOn(const Neighbour &n, double at) const
	{
		return n.track ? this->world.GetSection(n.id)->alignment.AtStation(at) : this->roads.Get(n.id)->At(at);
	}

	StructureType StructureOn(const Neighbour &n, double at) const
	{
		return n.track ? rf::StructureAt(this->world.GetSection(n.id)->spans, at) : this->roads.Get(n.id)->StructureAt(at);
	}

	/** Find what the road crosses, and move the road up or down to meet it. */
	void FindMeets()
	{
		const rf::Trace own(this->alignment, 0, this->alignment.HorizontalLength());
		const Vec2 low = own.Low(16), high = own.High(16);
		for (RoadID id : this->roads.Near(low, high)) this->neighbours.push_back({false, id, TraceRoad(*this->roads.Get(id))});
		for (SectionID id : this->world.SectionsNear(low, high)) {
			const Alignment &a = this->world.GetSection(id)->alignment;
			this->neighbours.push_back({true, id, rf::Trace(a, 0, a.HorizontalLength())});
		}
		for (const Neighbour &n : this->neighbours) {
			ForIntersections(own, n.trace, [&](double station, double other_at) {
				if (this->IsAtEnd(n, station, 14)) return;
				const Vec3 pos = this->PoseOn(n, other_at).pos;
				const double above = this->alignment.AtStation(station).pos.y - pos.y;
				if (std::abs(above) > rules::ROAD_ADJUST || this->StructureOn(n, other_at) != StructureType::Earth) return;
				this->plan.meets.push_back({station, n.track, n.id, other_at, pos.y, pos.Flat()});
			});
		}
		std::sort(this->plan.meets.begin(), this->plan.meets.end(), [](const RoadMeet &a, const RoadMeet &b) { return std::tie(a.station, a.track, a.id, a.other_at) < std::tie(b.station, b.track, b.id, b.other_at); });

		/* A handle on a straight changes the height and not the route, when the corners keep their radius. */
		std::vector<ControlPoint> points = this->plan.draft.points;
		const std::vector<Corner> corners = this->alignment.Corners();
		for (size_t i = 1; i + 1 < points.size(); i++) points[i].radius = corners[i].radius;
		std::vector<std::pair<size_t, const RoadMeet *>> handles;
		size_t added = 0;
		for (const RoadMeet &meet : this->plan.meets) {
			const TrackPose pose = this->alignment.AtStation(meet.station);
			if (std::abs(pose.pos.y - meet.height) <= 0.02) continue;
			size_t next = 1;
			while (next + 1 < corners.size() && corners[next].station < meet.station) next++;
			const bool in_corner = meet.station > corners[next].from - 1 || meet.station < corners[next - 1].to + 1;
			if (in_corner) continue;
			points.insert(points.begin() + static_cast<ptrdiff_t>(next + added), {pose.pos.Flat(), meet.height, 0});
			handles.emplace_back(next + added, &meet);
			added++;
		}
		if (handles.empty()) return;
		/* The vertical curve rounds the top off, so make up for that. */
		Alignment moved(points);
		for (int round = 0; round < 6 && moved.IsValid(); round++) {
			for (const auto &[i, meet] : handles) points[i].height += meet->height - moved.AtStation(meet->station).pos.y;
			moved = Alignment(points);
		}
		if (!moved.IsValid()) return;
		this->alignment = std::move(moved);
		this->plan.draft.points = std::move(points);
	}

	void Trace()
	{
		const size_t steps = static_cast<size_t>(std::ceil(this->alignment.HorizontalLength() / 2));
		this->step = this->alignment.HorizontalLength() / static_cast<double>(steps);
		this->poses.reserve(steps + 1);
		for (size_t i = 0; i <= steps; i++) this->poses.push_back(this->alignment.AtStation(this->Station(i)));
	}

	void CheckCorners()
	{
		const auto &corners = this->alignment.Corners();
		for (size_t i = 1; i + 1 < corners.size(); i++) {
			const Corner &c = corners[i];
			if (c.radius == 0 || (c.radius >= rules::ROAD_MIN_RADIUS - 1e-6 && std::abs(c.deflection) < 2.9)) continue;
			Issue &issue = this->AddIssue(IssueType::Radius, c.from, c.to, this->alignment.AtStation(c.station).pos,
				Format("The bend at handle %d has a radius of %.0f m. The minimum is %.0f m.", static_cast<int>(i) + 1, c.radius, rules::ROAD_MIN_RADIUS), "Move the handles further apart, or make the turn less sharp.");
			issue.value = c.radius;
			issue.limit = rules::ROAD_MIN_RADIUS;
			issue.control = static_cast<int>(i);
		}
		if (this->alignment.Overlaps()) this->AddIssue(IssueType::Overlap, 0, this->alignment.HorizontalLength(), this->poses[0].pos, "Two bends need the same piece of road.", "Choose a smaller radius, or move the handles further apart.");
	}

	void CheckGrades()
	{
		const auto &points = this->alignment.GradePoints();
		for (size_t i = 0; i + 1 < points.size(); i++) {
			const double rise = points[i + 1].height - points[i].height, run = points[i + 1].station - points[i].station;
			const double grade = std::abs(rise / run);
			if (grade <= rules::ROAD_MAX_GRADE + 1e-9) continue;
			Issue &issue = this->AddIssue(IssueType::Grade, points[i].station, points[i + 1].station, this->alignment.AtStation(points[i].station + run / 2).pos,
				Format("The slope reaches %.0f%%. The limit for a road is %.0f%%.", grade * 100, rules::ROAD_MAX_GRADE * 100), {});
			issue.value = grade;
			issue.limit = rules::ROAD_MAX_GRADE;
			issue.change = std::ceil(std::abs(rise) / rules::ROAD_MAX_GRADE - run);
			issue.control = points[rise > 0 ? i + 1 : i].control;
			issue.fix = Format("Make this stretch %.0f m longer, or let it climb along the hill.", issue.change);
		}
	}

	/** Two roads that leave a junction in almost the same direction would lie on top of each other. */
	void CheckAngles()
	{
		auto check = [&](const RoadEnd &end, double heading, double station) {
			std::vector<double> arms;
			if (end.road != INVALID_ID) {
				const double along = this->roads.Get(end.road)->At(end.at).heading;
				arms = {along, along + PI};
			} else if (end.node != INVALID_ID) {
				for (RoadID id : this->roads.GetNode(end.node)->roads) arms.push_back(this->roads.Get(id)->HeadingFrom(end.node));
			}
			for (double arm : arms) {
				const double angle = std::abs(WrapAngle(arm - heading));
				if (angle >= rules::ROAD_MIN_ANGLE) continue;
				Issue &issue = this->AddIssue(IssueType::Join, station, station, this->alignment.AtStation(station).pos,
					Format("The roads meet at an angle of only %.0f degrees.", angle * 180 / PI), Format("Make the angle at least %.0f degrees.", std::ceil(rules::ROAD_MIN_ANGLE * 180 / PI)));
				issue.value = angle;
				issue.limit = rules::ROAD_MIN_ANGLE;
				return;
			}
		};
		check(this->plan.draft.start, this->poses.front().heading, 0);
		check(this->plan.draft.end, this->poses.back().heading + PI, this->alignment.HorizontalLength());
	}

	/** Is there a meeting with this neighbour close to a station? */
	bool IsAtMeet(const Neighbour &n, double station, double reach) const
	{
		return std::any_of(this->plan.meets.begin(), this->plan.meets.end(), [&](const RoadMeet &m) {
			if (std::abs(m.station - station) > reach) return false;
			if (m.track == n.track && m.id == n.id) return true;
			/* The next piece of the same road or track. */
			return m.track == n.track && Distance(m.pos, n.trace.points.front().Flat()) < reach + 14;
		});
	}

	/** Check the crossings, and the space to other roads and tracks. */
	void CheckSpace()
	{
		this->force_bridge.assign(this->poses.size(), 0);
		this->force_tunnel.assign(this->poses.size(), 0);

		double last = 0;
		for (const RoadMeet &meet : this->plan.meets) {
			const TrackPose pose = this->alignment.AtStation(meet.station);
			const Neighbour &n = *std::find_if(this->neighbours.begin(), this->neighbours.end(), [&](const Neighbour &o) { return o.track == meet.track && o.id == meet.id; });
			auto fail = [&](IssueType type, std::string message, std::string fix) { this->AddIssue(type, meet.station, meet.station, pose.pos, std::move(message), std::move(fix)); };
			const double other = this->PoseOn(n, meet.other_at).heading;
			const double angle = std::abs(Sin(pose.heading - other));
			if (angle < 0.55) {
				fail(IssueType::TrackClearance, meet.track ? "The road crosses the track at too small an angle." : "The roads cross at too small an angle.", "Cross it at more than 35 degrees.");
			} else if (std::abs(pose.pos.y - meet.height) > rules::ROAD_LEVEL) {
				fail(IssueType::TrackClearance, Format("The road is %.1f m too %s to cross here.", std::abs(pose.pos.y - meet.height), pose.pos.y > meet.height ? "high" : "low"), "Cross on a straight stretch, so that the road can meet the same height.");
			}
			if (meet.track) {
				const TrackSection &section = *this->world.GetSection(meet.id);
				if (this->company != 0 && section.owner != this->company && !this->world.Settings().cross_competitors) fail(IssueType::TrackClearance, "The track belongs to another company.", "Cross it on a bridge or in a tunnel.");
				if (meet.other_at < 12 || meet.other_at > section.alignment.HorizontalLength() - 12) fail(IssueType::TrackClearance, "The road crosses the track too close to a joint.", "Cross it at least 12 m further on.");
				const double distance = section.alignment.DistanceFromStation(meet.other_at);
				for (const auto &[id, f] : this->world.Facilities()) {
					if (f.section == meet.id && distance > f.from - 8 && distance < f.to + 8) fail(IssueType::Building, "The road runs through " + f.name + ".", "Cross the track further on.");
				}
			} else {
				const Road &road = *this->roads.Get(meet.id);
				if (meet.other_at < rules::ROAD_MIN_LENGTH || meet.other_at > road.Length() - rules::ROAD_MIN_LENGTH) fail(IssueType::Join, "The road crosses another one too close to a junction.", "End the road on that junction, and continue from there.");
				if (meet.station < rules::ROAD_MIN_LENGTH || meet.station > this->alignment.HorizontalLength() - rules::ROAD_MIN_LENGTH || (last > 0 && meet.station - last < rules::ROAD_MIN_LENGTH)) {
					fail(IssueType::Join, "Two junctions are too close together.", "Let the road end on the other road.");
				}
				last = meet.station;
			}
		}

		for (const Neighbour &n : this->neighbours) {
			const double space = n.track ? rules::ROAD_HALF_WIDTH + 2.5 : 2 * rules::ROAD_HALF_WIDTH - 1;
			const double over = n.track ? rules::TRACK_CLEARANCE : rules::ROAD_CLEARANCE;
			for (size_t i = 0; i < this->poses.size(); i++) {
				const Vec3 p = this->poses[i].pos;
				if (!n.trace.IsNear(p.Flat(), space)) continue;
				size_t closest = 0;
				double distance = space;
				for (size_t j = 0; j < n.trace.points.size(); j++) {
					const double d = Distance(n.trace.points[j].Flat(), p.Flat());
					if (d < distance) {
						distance = d;
						closest = j;
					}
				}
				if (distance >= space || this->IsAtEnd(n, this->Station(i), 26) || this->IsAtMeet(n, this->Station(i), n.track ? 17 : 26)) continue;
				const double above = p.y - n.trace.points[closest].y;
				const StructureType other = this->StructureOn(n, n.trace.step * static_cast<double>(closest));
				if (above >= over) {
					if (other != StructureType::Tunnel) this->force_bridge[i] = 1;
				} else if (above <= -rules::ROAD_CLEARANCE) {
					if (other != StructureType::Bridge) this->force_tunnel[i] = 1;
				} else {
					Issue &issue = this->AddIssue(IssueType::TrackClearance, this->Station(i), this->Station(i), p,
						n.track ? "The road is too close to a track." : "The road is too close to another road.", {});
					const double needed = above >= 0 ? over - above : rules::ROAD_CLEARANCE + above;
					issue.change = std::ceil(needed * 10) / 10;
					issue.fix = Format("Move it further away, %s it by %.1f m to pass %s, or cross at a sharper angle.", above >= 0 ? "raise" : "lower", issue.change, above >= 0 ? "above" : "below");
					break;
				}
			}
		}
	}

	void ChooseStructures()
	{
		double bridge_from = 6, tunnel_from = 9;
		switch (this->plan.draft.mode) {
			case StructureMode::Auto: break;
			case StructureMode::Earth: bridge_from = tunnel_from = std::numeric_limits<double>::infinity(); break;
			case StructureMode::Viaduct: bridge_from = 1.5; break;
			case StructureMode::Tunnel: tunnel_from = 7; break;
		}
		const size_t count = this->poses.size();
		std::vector<StructureType> types(count, StructureType::Earth);
		std::vector<uint8_t> fixed(count, 0);
		size_t wet = count;
		for (size_t i = 0; i < count; i++) {
			const TrackPose &pose = this->poses[i];
			const Vec2 p = pose.pos.Flat(), side = LeftOf(FromHeading(pose.heading)) * 5;
			const double above = pose.pos.y - this->world.Ground().HeightAt(p);
			if (this->world.IsRiver(p) || this->world.IsRiver(p + side) || this->world.IsRiver(p - side)) {
				types[i] = above < -7 ? StructureType::Tunnel : StructureType::Bridge;
				fixed[i] = 1;
				const double height = pose.pos.y - this->world.WaterHeight(p);
				if (types[i] == StructureType::Bridge && height < rules::WATER_CLEARANCE && (wet == count || pose.pos.y < this->poses[wet].pos.y)) wet = i;
			} else if (above > bridge_from) {
				types[i] = StructureType::Bridge;
			} else if (-above > tunnel_from) {
				types[i] = StructureType::Tunnel;
			}
		}
		if (wet != count) {
			const double have = this->poses[wet].pos.y - this->world.WaterHeight(this->poses[wet].pos.Flat());
			Issue &issue = this->AddIssue(IssueType::WaterClearance, this->Station(wet), this->Station(wet), this->poses[wet].pos,
				Format("The road is %.1f m above the water. Boats and floods need %.0f m.", have, rules::WATER_CLEARANCE), {});
			issue.value = have;
			issue.limit = rules::WATER_CLEARANCE;
			issue.change = std::ceil((rules::WATER_CLEARANCE - have) * 10) / 10;
			issue.fix = Format("Raise the road by %.1f m here.", issue.change);
		}
		for (size_t i = 0; i < count; i++) {
			if (!this->force_bridge[i] && !this->force_tunnel[i]) continue;
			/* The slopes of the embankments beside a bridge must not reach what it crosses. */
			const Vec3 &p = this->poses[i].pos;
			const double space = this->force_bridge[i] ? 6 + std::max(0.0, p.y - this->world.Ground().HeightAt(p.Flat())) * rules::FILL_SLOPE : 4;
			const size_t reach = static_cast<size_t>(space / this->step);
			for (size_t j = i >= reach ? i - reach : 0; j < std::min(count, i + reach + 1); j++) {
				types[j] = this->force_bridge[i] ? StructureType::Bridge : StructureType::Tunnel;
				fixed[j] = 1;
			}
		}

		/* Fill short gaps between structures, and drop structures that are too short to matter. */
		auto for_runs = [&](auto func) {
			for (size_t i = 0; i < count;) {
				size_t end = i + 1;
				while (end < count && types[end] == types[i]) end++;
				func(i, end);
				i = end;
			}
		};
		for_runs([&](size_t from, size_t end) {
			if (types[from] != StructureType::Earth || from == 0 || end == count || types[from - 1] != types[end] || end - from >= 6) return;
			std::fill(types.begin() + static_cast<ptrdiff_t>(from), types.begin() + static_cast<ptrdiff_t>(end), types[end]);
		});
		for_runs([&](size_t from, size_t end) {
			if (types[from] == StructureType::Earth || end - from >= 5) return;
			if (std::any_of(fixed.begin() + static_cast<ptrdiff_t>(from), fixed.begin() + static_cast<ptrdiff_t>(end), [](uint8_t f) { return f != 0; })) return;
			std::fill(types.begin() + static_cast<ptrdiff_t>(from), types.begin() + static_cast<ptrdiff_t>(end), StructureType::Earth);
		});
		for_runs([&](size_t from, size_t end) {
			this->spans.push_back({types[from], this->Station(from), end == count ? this->alignment.HorizontalLength() : this->Station(end)});
		});
		ChooseBridges(this->world, this->alignment, this->spans, this->plan.draft.bridge, rules::FAST_ROAD, this->plan.issues);
		for (const RoadMeet &meet : this->plan.meets) {
			if (StructureAt(this->spans, meet.station) == StructureType::Earth) continue;
			this->AddIssue(IssueType::Join, meet.station, meet.station, this->alignment.AtStation(meet.station).pos, "Two ways cannot meet on a bridge or in a tunnel.", "Cross further on, or pass above it.");
		}
	}

	/** Nobody can build on land that another company bought. Bridges and tunnels are fine. */
	void CheckLand()
	{
		for (size_t i = 0; i < this->poses.size(); i++) {
			const CompanyID owner = this->world.LandOwnerNear(this->poses[i].pos.Flat(), rules::ROAD_HALF_WIDTH, this->company);
			if (owner == 0 || StructureAt(this->spans, this->Station(i)) != StructureType::Earth) continue;
			this->AddIssue(IssueType::Building, this->Station(i), this->Station(i), this->poses[i].pos, this->world.LandProblem(owner), "Bend the road around it, or cross it on a bridge.");
			return;
		}
	}

	void CheckBuildings()
	{
		const rf::Trace own(this->alignment, 0, this->alignment.HorizontalLength(), 4);
		/* Does the road touch a box on the ground? */
		auto check = [&](Vec2 pos, double heading, Vec2 half_size, double top, const std::string &name, const char *fix) {
			if (!own.IsNear(pos, Length(half_size) + 8)) return false;
			for (size_t i = 0; i < this->poses.size(); i++) {
				const Vec3 p = this->poses[i].pos;
				if (DistanceToBox(p.Flat(), pos, heading, half_size) >= rules::ROAD_HALF_WIDTH + 0.4) continue;
				const StructureType type = StructureAt(this->spans, this->Station(i));
				if (type == StructureType::Tunnel || (type == StructureType::Bridge && p.y - 2 > top)) continue;
				this->AddIssue(IssueType::Building, this->Station(i), this->Station(i), p, name + " is in the way.", fix);
				return true;
			}
			return false;
		};
		for (const Building &b : this->world.Buildings()) {
			if (own.IsNear(b.pos, 40)) check(b.pos, b.heading, b.half_size, this->world.Ground().HeightAt(b.pos) + b.height + 5, b.name, "Bend the road around it.");
		}
		for (HouseID id : this->world.HousesNear(own.Low(8), own.High(8))) {
			const House &h = this->world.Houses().at(id);
			const HouseSpec &spec = GetHouseSpec(h.type);
			if (check(h.pos, h.heading, spec.half_size, h.height + spec.height + 3, std::string("A building (") + spec.name + ")", "Bend the road around it, or demolish it first.")) this->plan.houses.push_back(id);
		}
		/* No junctions inside a stop, or in front of the door of a depot. */
		auto check_stop = [&](RoadID road, double at, double station) {
			const FacilityID f = RoadFacilityAt(this->world, road, at - 7, at + 7);
			if (f != INVALID_ID) this->AddIssue(IssueType::Building, station, station, this->alignment.AtStation(station).pos, this->world.Facilities().at(f).name + " is in the way.", "Join the road further away from it, or demolish it first.");
		};
		if (this->plan.draft.start.road != INVALID_ID) check_stop(this->plan.draft.start.road, this->plan.draft.start.at, 0);
		if (this->plan.draft.end.road != INVALID_ID) check_stop(this->plan.draft.end.road, this->plan.draft.end.at, this->alignment.HorizontalLength());
		for (const RoadMeet &meet : this->plan.meets) {
			if (!meet.track) check_stop(meet.id, meet.other_at, meet.station);
		}
		for (const auto &[id, f] : this->world.Facilities()) {
			if (!own.IsNear(f.pos, f.IsAirport() ? 100 + Length(f.AsAirport().HalfSize()) : 100)) continue;
			for (size_t i = 0; i < this->poses.size(); i++) {
				if (!f.Blocks(this->poses[i].pos.Flat(), rules::ROAD_HALF_WIDTH) || !f.IsAtLevel(this->poses[i].pos.y, rules::TRACK_CLEARANCE)) continue;
				this->AddIssue(IssueType::Building, this->Station(i), this->Station(i), this->poses[i].pos, "The road runs through " + f.name + ".", "Move it further away.");
				break;
			}
		}
	}

	/** Is a place part of a junction or level crossing? */
	bool IsNearJoin(Vec2 pos) const
	{
		constexpr double REACH = 18;
		const RoadDraft &draft = this->plan.draft;
		if ((draft.start.node != INVALID_ID || draft.start.road != INVALID_ID) && Distance(pos, draft.points.front().pos) < REACH) return true;
		if ((draft.end.node != INVALID_ID || draft.end.road != INVALID_ID) && Distance(pos, draft.points.back().pos) < REACH) return true;
		return std::any_of(this->plan.meets.begin(), this->plan.meets.end(), [&](const RoadMeet &m) { return Distance(pos, m.pos) < REACH; });
	}

	void ShapeGround()
	{
		/* For each sample, only the closest pose counts. All in one number, because that sorts much faster. */
		constexpr double CORE = rules::ROAD_HALF_WIDTH + 1;
		constexpr uint64_t POSES = 1 << 20;
		const Terrain &terrain = this->world.Ground();
		std::vector<uint64_t> samples;
		for (size_t i = 0; i < std::min<size_t>(this->poses.size(), POSES); i++) {
			if (StructureAt(this->spans, this->Station(i)) != StructureType::Earth) continue;
			const Vec2 p = this->poses[i].pos.Flat();
			const double reach = CORE + 2 + std::min(30.0, std::abs(this->poses[i].pos.y - rules::ROAD_DEPTH - terrain.HeightAt(p)) * 2.5);
			ForSamplesNear(terrain, p, reach, [&](uint32_t index, Vec2 pos) {
				const double distance = Length(pos - p);
				if (distance <= reach) samples.push_back(static_cast<uint64_t>(index) << 32 | static_cast<uint64_t>(distance * 100) << 20 | i);
			});
		}
		std::sort(samples.begin(), samples.end());
		double worst = 0.5;
		Vec2 worst_pos;
		uint32_t worst_pose = 0;
		for (size_t i = 0; i < samples.size(); i++) {
			const uint32_t index = static_cast<uint32_t>(samples[i] >> 32), number = static_cast<uint32_t>(samples[i] % POSES);
			if (i > 0 && samples[i - 1] >> 32 == index) continue;
			const TrackPose &pose = this->poses[number];
			const Vec2 rel = terrain.SamplePos(index) - pose.pos.Flat();
			const double ground = pose.pos.y - rules::ROAD_DEPTH + pose.grade * std::clamp(Dot(rel, FromHeading(pose.heading)), -this->step, this->step);
			const double out = std::max(0.0, Length(rel) - CORE);
			const int32_t before = terrain.RawHeight(index);
			const int32_t after = ToMillimetres(std::clamp(before / 1000.0, ground - out / rules::FILL_SLOPE, ground + out / rules::CUT_SLOPE));
			if (after == before || this->world.IsRiver(index)) continue;
			if (this->world.IsLocked(index)) {
				const double off = std::abs(after - before) / 1000.0;
				if (off > worst && !this->IsNearJoin(terrain.SamplePos(index))) {
					worst = off;
					worst_pos = terrain.SamplePos(index);
					worst_pose = number;
				}
				continue;
			}
			this->plan.terrain.push_back({index, before, after});
			const double volume = (after - before) / 1000.0 * Terrain::SPACING * Terrain::SPACING;
			(volume > 0 ? this->plan.fill : this->plan.cut) += std::abs(volume);
		}
		if (worst > 0.5) {
			this->AddIssue(IssueType::ProtectedGround, this->Station(worst_pose), this->Station(worst_pose), {worst_pos.x, terrain.HeightAt(worst_pos), worst_pos.z},
				Format("The earthworks would move ground under a building, road or track by %.1f m.", worst), "Move the road away from it, match its height, or use a bridge.");
		}
	}

	void FindTrees()
	{
		const rf::Trace own(this->alignment, 0, this->alignment.HorizontalLength());
		const Terrain &terrain = this->world.Ground();
		ForTreesNear(this->world, own.Low(40), own.High(40), [&](TreeID id, const Tree &tree) {
			bool clear = false;
			for (size_t i = 0; i < this->poses.size() && !clear; i++) {
				const Vec3 p = this->poses[i].pos;
				if (std::abs(p.x - tree.pos.x) > 8 || std::abs(p.z - tree.pos.z) > 8 || Distance(p.Flat(), tree.pos) > 8) continue;
				const StructureType type = StructureAt(this->spans, this->Station(i));
				clear = type == StructureType::Earth || (type == StructureType::Bridge && p.y - terrain.HeightAt(tree.pos) < 16);
			}
			if (!clear) {
				const uint32_t index = terrain.Index(static_cast<int>(std::lround(tree.pos.x / Terrain::SPACING)), static_cast<int>(std::lround(tree.pos.z / Terrain::SPACING)));
				auto it = std::lower_bound(this->plan.terrain.begin(), this->plan.terrain.end(), index, [](const TerrainChange &c, uint32_t i) { return c.index < i; });
				clear = it != this->plan.terrain.end() && it->index == index && std::abs(it->after - it->before) > 250;
			}
			if (clear) this->plan.trees.push_back(id);
		});
	}

	void AddCosts()
	{
		if (this->company == 0) return;
		auto add = [this](const char *name, double quantity, const char *unit, double cost) {
			if (quantity <= 0) return;
			this->plan.costs.push_back({name, quantity, unit, this->world.ConstructionPrice(static_cast<Money>(std::llround(cost)))});
			this->plan.total += this->plan.costs.back().cost;
		};
		double bridge = 0, bridge_cost = 0, tunnel = 0, fields = 0;
		for (size_t i = 0; i + 1 < this->poses.size(); i++) {
			const StructureType type = StructureAt(this->spans, this->Station(i) + this->step / 2);
			if (type == StructureType::Tunnel) tunnel += this->step;
			if (type == StructureType::Earth && this->world.FieldAt(this->poses[i].pos.Flat()) != nullptr) fields += this->step;
			if (type != StructureType::Bridge) continue;
			bridge += this->step;
			const Vec3 &p = this->poses[i].pos;
			bridge_cost += this->step * (rules::ROAD_BRIDGE_PER_METRE * BridgePriceAt(this->spans, this->Station(i) + this->step / 2) + rules::BRIDGE_PER_METRE_HEIGHT * std::max(0.0, p.y - this->world.Ground().HeightAt(p.Flat())));
		}
		const double crossings = static_cast<double>(std::count_if(this->plan.meets.begin(), this->plan.meets.end(), [](const RoadMeet &m) { return m.track; }));
		add("Road surface", this->alignment.Length(), "m", this->alignment.Length() * rules::ROAD_PER_METRE);
		if (this->plan.draft.tram) add("Tram tracks", this->alignment.Length(), "m", this->alignment.Length() * rules::ROAD_PER_METRE * rules::TRAM_PER_METRE_FACTOR);
		add("Bridges", bridge, "m", bridge_cost);
		add("Tunnels", tunnel, "m", tunnel * rules::ROAD_TUNNEL_PER_METRE);
		add("Level crossings", crossings, "", crossings * 4000);
		add("Cuttings", this->plan.cut, "m3", this->plan.cut * rules::EARTH_PER_CUBIC_METRE);
		add("Embankments", this->plan.fill, "m3", this->plan.fill * rules::EARTH_PER_CUBIC_METRE);
		add("Clearing trees", static_cast<double>(this->plan.trees.size()), "", static_cast<double>(this->plan.trees.size()) * rules::PER_TREE);
		add("Clearing fields", fields, "m", fields * rules::FIELD_PER_METRE);
		if (!this->world.CanPay(this->company, this->plan.total)) {
			const Money balance = this->world.Balance(this->company);
			Issue &issue = this->AddIssue(IssueType::Money, 0, 0, this->poses[0].pos, Format("This costs %lld pounds more than you have.", static_cast<long long>(this->plan.total - balance)), "Follow the ground more closely, or shorten bridges and tunnels.");
			issue.value = static_cast<double>(this->plan.total);
			issue.limit = static_cast<double>(balance);
		}
	}
};

RoadPlan PlanRoad(const World &world, const RoadDraft &draft, CompanyID company)
{
	return RoadPlanner(world, draft, company).Run();
}

void CheckTrackAgainstTowns(const World &world, TrackPlan &plan, CompanyID company)
{
	if (const std::optional<double> hit = HitsAqueduct(world, plan.alignment, rules::TRACK_CLEARANCE)) {
		Issue issue{IssueType::WaterClearance, *hit, *hit, plan.alignment.AtStation(*hit).pos};
		issue.message = "An aqueduct is in the way.";
		issue.fix = "Lead the track lower below it, or above it.";
		plan.issues.push_back(std::move(issue));
	}
	if (world.Roads().Roads().empty() && world.Houses().empty()) return;
	const Trace own(plan.alignment, 0, plan.alignment.HorizontalLength());
	auto fail = [&](IssueType type, double station, std::string message, std::string fix) {
		Issue issue{type, station, station, plan.alignment.AtStation(station).pos};
		issue.message = std::move(message);
		issue.fix = std::move(fix);
		plan.issues.push_back(std::move(issue));
	};

	for (RoadID id : world.Roads().Near(own.Low(8), own.High(8))) {
		const Road &road = *world.Roads().Get(id);
		const Trace trace = TraceRoad(road);
		std::vector<double> level;
		bool failed = false;
		ForIntersections(own, trace, [&](double station, double at) {
			const TrackPose pose = plan.alignment.AtStation(station), other = road.At(at);
			const double above = pose.pos.y - other.pos.y;
			const StructureType type = plan.StructureAt(station), road_type = road.StructureAt(at);
			if (failed || type == StructureType::Tunnel) {
				if (!failed && above > -rules::ROAD_CLEARANCE - 1) failed = true, fail(IssueType::TrackClearance, station, "The tunnel is too close below a road.", "Lower the track here.");
				return;
			}
			if (above >= rules::ROAD_CLEARANCE) {
				if (type != StructureType::Bridge) failed = true, fail(IssueType::TrackClearance, station, "The embankment would block a road.", "Build a viaduct here.");
			} else if (above <= -rules::TRACK_CLEARANCE) {
				if (road_type != StructureType::Bridge) failed = true, fail(IssueType::TrackClearance, station, "The cutting would block a road.", "Build a tunnel here.");
			} else if (std::abs(above) <= rules::ROAD_LEVEL && type == StructureType::Earth && road_type == StructureType::Earth) {
				if (std::abs(Sin(pose.heading - other.heading)) < 0.55 || at < 6 || at > road.Length() - 6) {
					failed = true;
					fail(IssueType::TrackClearance, station, "The track crosses the road at too small an angle, or on a junction.", "Cross it at more than 35 degrees, between two junctions.");
				}
				if (const FacilityID f = RoadFacilityAt(world, id, at - 14, at + 14); f != INVALID_ID && !failed) {
					failed = true;
					fail(IssueType::TrackClearance, station, "The track is too close to " + world.Facilities().at(f).name + ".", "Cross the road further away from it.");
				}
				if (road.owner != 0 && road.owner != company && !world.Settings().cross_competitors && !failed) {
					failed = true;
					fail(IssueType::TrackClearance, station, "The road belongs to another company.", "Cross it on a bridge or in a tunnel.");
				}
				level.push_back(station);
				plan.crossings.push_back(pose.pos.Flat());
			} else {
				failed = true;
				fail(IssueType::TrackClearance, station, Format("The track is %.1f m %s the road.", std::abs(above), above > 0 ? "above" : "below"), Format("Match its height for a level crossing, or pass at least %.1f m above it.", rules::ROAD_CLEARANCE));
				plan.issues.back().change = std::abs(above);
			}
		});
		/* Beside a road there must be some space. */
		for (size_t i = 0; i < own.points.size() && !failed; i++) {
			const Vec3 p = own.points[i];
			const double station = own.step * static_cast<double>(i);
			if (!trace.IsNear(p.Flat(), rules::ROAD_HALF_WIDTH + 2.5) || plan.StructureAt(station) == StructureType::Tunnel) continue;
			if (std::any_of(level.begin(), level.end(), [station](double s) { return std::abs(s - station) < 17; })) continue;
			for (const Vec3 &q : trace.points) {
				if (Distance(p.Flat(), q.Flat()) >= rules::ROAD_HALF_WIDTH + 2.5 || p.y - q.y >= rules::ROAD_CLEARANCE || q.y - p.y >= rules::TRACK_CLEARANCE) continue;
				failed = true;
				fail(IssueType::TrackClearance, station, "The track is too close to a road.", "Move it further away, or pass above it.");
				break;
			}
		}
	}

	for (const auto &[road, id] : world.RoadFacilities()) {
		const Facility &f = world.Facilities().at(id);
		if (f.kind != FacilityKind::RoadDepot || !own.IsNear(f.pos, 20)) continue;
		for (size_t i = 0; i < own.points.size(); i++) {
			const double station = own.step * static_cast<double>(i);
			const StructureType type = plan.StructureAt(station);
			if (type == StructureType::Tunnel || (type == StructureType::Bridge && own.points[i].y - 2 > f.height + 8) || DistanceToBox(own.points[i].Flat(), f.pos, f.heading, ROAD_DEPOT_HALF_SIZE) >= 4) continue;
			fail(IssueType::Building, station, f.name + " is in the way.", "Bend the track around it, or demolish it first.");
			break;
		}
	}

	for (HouseID id : world.HousesNear(own.Low(8), own.High(8))) {
		const House &h = world.Houses().at(id);
		const HouseSpec &spec = GetHouseSpec(h.type);
		for (size_t i = 0; i < own.points.size(); i++) {
			const Vec3 p = own.points[i];
			const double station = own.step * static_cast<double>(i);
			const StructureType type = plan.StructureAt(station);
			if (type == StructureType::Tunnel || (type == StructureType::Bridge && p.y - 2 > h.height + spec.height + 3)) continue;
			if (DistanceToBox(p.Flat(), h.pos, h.heading, spec.half_size) >= 4) continue;
			fail(IssueType::Building, station, std::string("A building (") + spec.name + ") is in the way.", "Bend the track around it, demolish it first, or cross high above it on a bridge.");
			break;
		}
	}
}

} // namespace rf
