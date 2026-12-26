/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file planner.cpp Implementation of the construction checks and prices. */

#include "planner.h"
#include "world.h"

#include <map>
#include <cstdarg>
#include <cstdio>
#include <limits>
#include <unordered_map>

namespace rf {

/** Lowest and highest allowed ground, in millimetres, for samples near bridges and tunnels. */
struct HeightLimits {
	int32_t low = std::numeric_limits<int32_t>::min();
	int32_t high = std::numeric_limits<int32_t>::max();
};
using HeightLimitMap = std::unordered_map<uint32_t, HeightLimits>;

static std::string Format(const char *format, ...)
{
	char buffer[256];
	va_list args;
	va_start(args, format);
	std::vsnprintf(buffer, sizeof(buffer), format, args);
	va_end(args);
	return buffer;
}

double CurveSpeed(double curvature)
{
	const double k = std::abs(curvature);
	return k < 1e-9 ? rules::LINE_SPEED : std::min(rules::LINE_SPEED, std::sqrt(rules::LATERAL_ACCELERATION / k));
}

StructureType StructureAt(const std::vector<StructureSpan> &spans, double station)
{
	for (const StructureSpan &s : spans) {
		if (station <= s.to) return s.type;
	}
	return StructureType::Earth;
}

StructureType TrackPlan::StructureAt(double station) const
{
	return rf::StructureAt(this->spans, station);
}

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
			const Vec2 pos = terrain.SamplePos(index);
			if (Distance(pos, centre) <= radius) func(index, pos);
		}
	}
}

static int32_t ToMillimetres(double metres) { return static_cast<int32_t>(std::lround(metres * 1000)); }

/** Find where bridges and tunnels of existing tracks limit the ground height. */
static HeightLimitMap FindHeightLimits(const World &world, Vec2 low, Vec2 high)
{
	HeightLimitMap limits;
	for (const auto &[id, section] : world.Sections()) {
		for (const StructureSpan &span : section.spans) {
			if (span.type == StructureType::Earth) continue;
			for (double s = span.from; s < span.to; s += 2) {
				const Vec3 pos = section.alignment.AtStation(s).pos;
				if (pos.x < low.x - 8 || pos.z < low.z - 8 || pos.x > high.x + 8 || pos.z > high.z + 8) continue;
				ForSamplesNear(world.Ground(), pos.Flat(), 5, [&](uint32_t index, Vec2) {
					HeightLimits &l = limits[index];
					if (span.type == StructureType::Bridge) {
						l.high = std::min(l.high, ToMillimetres(pos.y - 2));
					} else {
						l.low = std::max(l.low, ToMillimetres(pos.y + 6.5));
					}
				});
			}
		}
	}
	return limits;
}

/** New shape of the ground along a track. */
struct Earthworks {
	std::vector<TerrainChange> changes; ///< Sorted by index.
	double cut = 0;
	double fill = 0;
	double worst = 0; ///< Metres by which protected ground would have to move.
	Vec2 worst_pos;
	double worst_station = 0;
};

/**
 * Make embankments and cuttings.
 * @param poses Track at even steps.
 * @param first Station of the first pose.
 * @param is_earth Does the track lie on the ground at a station?
 * @param is_wanted Should the ground next to a station change?
 * @param is_locked Does a sample carry something else?
 * @param is_near_join Is a place next to a track that this one joins?
 */
template <typename Tearth, typename Twanted, typename Tlocked, typename Tjoin>
static Earthworks ShapeGround(const World &world, const std::vector<TrackPose> &poses, double step, Tearth is_earth, Twanted is_wanted, Tlocked is_locked, Tjoin is_near_join, double first = 0)
{
	struct Nearest {
		double distance = std::numeric_limits<double>::infinity();
		double ground = 0;
		double station = 0;
	};
	Earthworks works;
	std::unordered_map<uint32_t, Nearest> samples;
	const Terrain &terrain = world.Ground();
	constexpr double CORE = rules::FORMATION_HALF_WIDTH;

	Vec2 low = poses[0].pos.Flat(), high = low;
	for (size_t i = 0; i < poses.size(); i++) {
		const TrackPose &pose = poses[i];
		const double station = first + step * static_cast<double>(i);
		low = {std::min(low.x, pose.pos.x), std::min(low.z, pose.pos.z)};
		high = {std::max(high.x, pose.pos.x), std::max(high.z, pose.pos.z)};
		if (!is_earth(station)) continue;

		const double formation = pose.pos.y - rules::BALLAST_DEPTH;
		const double depth = std::abs(formation - terrain.HeightAt(pose.pos.Flat()));
		const double reach = std::min(CORE + 6 + depth * 2.5, 60.0);
		const Vec2 dir = FromHeading(pose.heading);
		ForSamplesNear(terrain, pose.pos.Flat(), reach, [&](uint32_t index, Vec2 pos) {
			const Vec2 rel = pos - pose.pos.Flat();
			const double distance = Length(rel);
			Nearest &n = samples[index];
			if (distance >= n.distance) return;
			n.distance = distance;
			n.ground = formation + pose.grade * std::clamp(Dot(rel, dir), -step, step);
			n.station = station;
		});
	}
	if (samples.empty()) return works;

	const HeightLimitMap limits = FindHeightLimits(world, low - Vec2{60, 60}, high + Vec2{60, 60});
	for (const auto &[index, n] : samples) {
		if (!is_wanted(n.station)) continue;
		const double now = terrain.RawHeight(index) / 1000.0;
		const double out = std::max(0.0, n.distance - CORE);
		const double wanted = std::clamp(now, n.ground - out / rules::FILL_SLOPE, n.ground + out / rules::CUT_SLOPE);
		int32_t target = ToMillimetres(wanted);
		if (world.IsRiver(index)) continue;
		if (auto it = limits.find(index); it != limits.end()) target = std::clamp(target, it->second.low, std::max(it->second.low, it->second.high));

		const int32_t before = terrain.RawHeight(index);
		if (target == before) continue;
		if (is_locked(index)) {
			const double off = std::abs(target - before) / 1000.0;
			if (off > works.worst && off > 0.3 && !is_near_join(terrain.SamplePos(index))) {
				works.worst = off;
				works.worst_pos = terrain.SamplePos(index);
				works.worst_station = n.station;
			}
			continue;
		}
		works.changes.push_back({index, before, target});
	}
	std::sort(works.changes.begin(), works.changes.end(), [](const TerrainChange &a, const TerrainChange &b) { return a.index < b.index; });
	for (const TerrainChange &c : works.changes) {
		const double volume = (c.after - c.before) / 1000.0 * Terrain::SPACING * Terrain::SPACING;
		(volume > 0 ? works.fill : works.cut) += std::abs(volume);
	}
	return works;
}

/** Collects the parts of a track plan. */
class TrackPlanner {
public:
	TrackPlanner(const World &world, const TrackDraft &draft, CompanyID company, bool slip = false) : world(world), company(company), slip(slip) { this->plan.draft = draft; }

	TrackPlan Run()
	{
		std::optional<double> start_grade, end_grade;
		if (!this->ConnectEnds(start_grade, end_grade)) return std::move(this->plan);

		this->plan.alignment = Alignment(this->plan.draft.points, start_grade, end_grade);
		const Alignment &a = this->plan.alignment;
		if (!a.IsValid() || a.HorizontalLength() < 20) {
			Issue issue{IssueType::TooShort};
			if (!this->plan.draft.points.empty()) issue.at = this->HandlePos(0);
			issue.message = "The track is too short.";
			issue.fix = "Place the handles at least 20 m apart.";
			this->plan.alignment = {};
			this->plan.issues.push_back(std::move(issue));
			return std::move(this->plan);
		}

		this->count = static_cast<size_t>(std::ceil(a.HorizontalLength())) + 1;
		this->step = a.HorizontalLength() / static_cast<double>(this->count - 1);
		for (size_t i = 0; i < this->count; i++) this->poses.push_back(a.AtStation(this->step * static_cast<double>(i)));

		if (!this->CheckInsideMap()) return std::move(this->plan);
		this->CheckCorners();
		this->CheckGrades();
		this->CheckCrossings();
		this->ChooseStructures();
		this->CheckBuildings();
		this->CheckLand();
		CheckTrackAgainstTowns(this->world, this->plan, this->company);
		this->CheckFacilities();
		this->PlanEarthworks();
		this->FindTrees();
		this->AddCosts();
		this->plan.design_speed = CurveSpeed(1 / a.TightestRadius());
		return std::move(this->plan);
	}

private:
	const World &world;
	CompanyID company;
	bool slip; ///< It stays within a crossing.
	TrackPlan plan;
	size_t count = 0;
	double step = 1;
	std::vector<TrackPose> poses;
	int switches = 0;
	bool start_switch = false;
	bool end_switch = false;
	double start_apart = 0; ///< Up to this station the track runs beside the one it leaves.
	double end_apart = 0;   ///< The same, counted from the end.
	double start_wide = 0;  ///< Up to this station they share an embankment.
	double end_wide = 0;
	std::vector<Vec2> level_crossings;
	std::vector<uint8_t> force_bridge;
	std::vector<uint8_t> force_tunnel;

	double Station(size_t i) const { return this->step * static_cast<double>(i); }

	Vec3 HandlePos(size_t i) const
	{
		const ControlPoint &p = this->plan.draft.points[i];
		return {p.pos.x, p.height, p.pos.z};
	}

	/** Move the ends of the draft onto the tracks they connect to. */
	bool ConnectEnds(std::optional<double> &start_grade, std::optional<double> &end_grade)
	{
		TrackDraft &draft = this->plan.draft;
		if (draft.points.size() < 2) return true;
		const bool has_start = draft.start_node != INVALID_ID || draft.start_on.section != INVALID_ID;
		const bool has_end = draft.end_node != INVALID_ID || draft.end_on.section != INVALID_ID;

		auto refuse = [&](size_t end, std::string message, std::string fix) {
			Issue issue{IssueType::Join, 0, 0, this->HandlePos(end)};
			issue.control = static_cast<int>(end);
			issue.message = std::move(message);
			issue.fix = std::move(fix);
			this->plan.issues.push_back(std::move(issue));
		};
		auto connect = [&](NodeID node, const TrackJoin &on, size_t end, size_t next, bool &is_switch) -> std::optional<double> {
			const std::optional<TrackPose> open = this->world.JoinPose(node, on, draft.points[next].pos);
			if (!open.has_value()) {
				refuse(end, "No other track can join here.", "Start from a track end, from the middle of a track, or from free ground.");
				return {};
			}
			const SectionID old_id = node != INVALID_ID ? this->world.Nodes().at(node).sections[0] : on.section;
			const TrackSection &old = *this->world.GetSection(old_id);
			if (old.owner != this->company) {
				refuse(end, "This track belongs to another company.", "Keep your own track next to it.");
				return {};
			}
			is_switch = node == INVALID_ID || this->world.Nodes().at(node).sections.size() > 1;
			if (is_switch) this->switches++;
			if (node == INVALID_ID) {
				const double length = old.alignment.Length();
				if (on.distance < rules::JOINT_SPACING || on.distance > length - rules::JOINT_SPACING) refuse(end, "This is too close to the next joint.", "Join at the joint itself, or 12 m away from it.");
				for (const auto &[id, f] : this->world.Facilities()) {
					if (f.section == old_id && on.distance > f.from - 4 && on.distance < f.to + 4) refuse(end, f.name + " is here.", "Place the switch before or after it.");
				}
				for (const auto &[id, s] : this->world.Signals()) {
					if (s.section == old_id && std::abs(on.distance - s.at) < 8) refuse(end, "There is a signal here.", "Place the switch at least 8 m away from it, or remove the signal.");
				}
				const double station = old.alignment.StationFromDistance(on.distance);
				for (double off : {-15.0, 0.0, 15.0}) {
					if (rf::StructureAt(old.spans, std::clamp(station + off, 0.0, old.alignment.HorizontalLength())) == StructureType::Earth) continue;
					refuse(end, "A switch cannot be built on a bridge or in a tunnel.", "Place it on solid ground.");
					break;
				}
			}
			draft.points[end].pos = open->pos.Flat();
			draft.points[end].height = open->pos.y;

			const Vec2 out = FromHeading(open->heading);
			const Vec2 to_next = draft.points[next].pos - draft.points[end].pos;
			const double angle = Atan2(Cross(out, to_next), Dot(out, to_next));
			if (std::abs(angle) > rules::JOIN_ANGLE) {
				Issue issue{IssueType::Join, 0, 0, this->HandlePos(end)};
				issue.value = std::abs(angle);
				issue.limit = rules::JOIN_ANGLE;
				issue.control = static_cast<int>(next);
				issue.message = Format("The new track leaves the old one at an angle of %.1f degrees.", std::abs(angle) * 180 / PI);
				issue.fix = "Place the next handle straight ahead of the old track. Snapping does this for you.";
				this->plan.issues.push_back(std::move(issue));
			} else if (draft.points.size() > 2 || !(has_start && has_end)) {
				draft.points[next].pos = draft.points[end].pos + out * Dot(out, to_next);
				/* Beside the old track, the new one keeps its slope. */
				if (is_switch && draft.points.size() > 2) draft.points[next].height = open->pos.y + open->grade * std::max(0.0, Dot(out, to_next));
			}
			return open->grade;
		};

		if (draft.start_node != INVALID_ID && draft.start_node == draft.end_node) draft.end_node = INVALID_ID;
		if (draft.start_node != INVALID_ID) draft.start_on = {};
		if (draft.end_node != INVALID_ID) draft.end_on = {};
		if (has_start) {
			start_grade = connect(draft.start_node, draft.start_on, 0, 1, this->start_switch);
			if (!start_grade.has_value()) return false;
		}
		if (has_end) {
			end_grade = connect(draft.end_node, draft.end_on, draft.points.size() - 1, draft.points.size() - 2, this->end_switch);
			if (!end_grade.has_value()) return false;
			*end_grade = -*end_grade;
		}
		if (draft.start_on.section != INVALID_ID && draft.start_on.section == draft.end_on.section && std::abs(draft.start_on.distance - draft.end_on.distance) < 2 * rules::JOINT_SPACING) {
			refuse(0, "Both ends join the same place.", "Place the second switch further along the track.");
		}
		return true;
	}

	bool CheckInsideMap()
	{
		constexpr double MARGIN = 20;
		for (size_t i = 0; i < this->count; i++) {
			const Vec3 &p = this->poses[i].pos;
			if (p.x >= MARGIN && p.z >= MARGIN && p.x <= this->world.Ground().SizeX() - MARGIN && p.z <= this->world.Ground().SizeZ() - MARGIN) continue;
			Issue issue{IssueType::OutsideMap, this->Station(i), this->Station(i), p};
			issue.message = "The track leaves the map.";
			issue.fix = "Keep it at least 20 m from the edge.";
			this->plan.issues.push_back(std::move(issue));
			return false;
		}
		return true;
	}

	void CheckCorners()
	{
		const Alignment &a = this->plan.alignment;
		for (size_t i = 1; i + 1 < a.Corners().size(); i++) {
			const Corner &c = a.Corners()[i];
			if (c.radius == 0) continue;
			const int handle = static_cast<int>(i);

			if (std::abs(c.deflection) > 2.9) {
				Issue issue{IssueType::Radius, c.from, c.to, this->HandlePos(i), 0, rules::MIN_RADIUS, 0, handle};
				issue.message = Format("The track doubles back at handle %d.", handle + 1);
				issue.fix = "Spread the turn over two or more handles.";
				this->plan.issues.push_back(std::move(issue));
				continue;
			}
			if (c.radius < rules::MIN_RADIUS - 1e-6) {
				Issue issue{IssueType::Radius, c.from, c.to, a.AtStation(c.station).pos, c.radius, rules::MIN_RADIUS, 0, handle};
				issue.message = Format("The bend at handle %d has a radius of %.0f m. The minimum is %.0f m.", handle + 1, c.radius, rules::MIN_RADIUS);
				const double needed = rules::MIN_RADIUS * c.tangent_ratio;
				if (c.available >= needed) {
					issue.fix = Format("There is room for it: set the radius to %.0f m or more.", rules::MIN_RADIUS);
				} else {
					/* A straight between two bends gives each of them only half of its length. */
					const auto &pts = this->plan.draft.points;
					const double before = Distance(pts[i - 1].pos, pts[i].pos), after = Distance(pts[i].pos, pts[i + 1].pos);
					const double add_before = std::max(0.0, needed * (i == 1 ? 1 : 2) - before);
					const double add_after = std::max(0.0, needed * (i + 2 == pts.size() ? 1 : 2) - after);
					issue.change = std::ceil(std::max(add_before, add_after));
					if (add_before > 0 && add_after > 0) {
						issue.fix = Format("Lengthen the track before it by %.0f m and after it by %.0f m, or make the turn less sharp.", std::ceil(add_before), std::ceil(add_after));
					} else {
						issue.fix = Format("Lengthen the track %s it by %.0f m, or make the turn less sharp.", add_before > 0 ? "before" : "after", issue.change);
					}
				}
				this->plan.issues.push_back(std::move(issue));
			}
		}
		if (a.Overlaps()) {
			for (size_t i = 0; i + 1 < a.Corners().size(); i++) {
				const double length = Distance(this->plan.draft.points[i].pos, this->plan.draft.points[i + 1].pos);
				const double needed = a.Corners()[i].tangent + a.Corners()[i + 1].tangent;
				if (needed <= length + 1e-6) continue;
				Issue issue{IssueType::Overlap, a.Corners()[i].station, a.Corners()[i + 1].station, a.AtStation(a.Corners()[i].to).pos, needed, length, std::ceil(needed - length), static_cast<int>(i)};
				issue.message = Format("The bends between handles %d and %d need %.0f m and have %.0f m.", static_cast<int>(i) + 1, static_cast<int>(i) + 2, needed, length);
				issue.fix = Format("Choose a smaller radius, or move the handles %.0f m further apart.", issue.change);
				this->plan.issues.push_back(std::move(issue));
			}
		}
	}

	void CheckGrades()
	{
		const Alignment &a = this->plan.alignment;
		const auto &gp = a.GradePoints();
		auto grade = [&gp](size_t i) { return (gp[i + 1].height - gp[i].height) / (gp[i + 1].station - gp[i].station); };

		for (size_t i = 0; i + 1 < gp.size(); i++) {
			const double g = grade(i);
			if (std::abs(g) <= rules::MAX_GRADE + 1e-9) continue;
			const double limit = std::copysign(rules::MAX_GRADE, g);

			/* The stretch reaches into the vertical curves until the grade is allowed again. */
			auto reach = [&](size_t point, double other) {
				if (other * limit > 0 && std::abs(other) > rules::MAX_GRADE) return gp[point].half_length;
				return gp[point].half_length * (2 * (limit - g) / (other - g) - 1);
			};
			const double from = i == 0 ? 0 : gp[i].station - reach(i, grade(i - 1));
			const double to = i + 2 == gp.size() ? gp[i + 1].station : gp[i + 1].station + reach(i + 1, grade(i + 1));

			const double run = gp[i + 1].station - gp[i].station;
			const double rise = std::abs(gp[i + 1].height - gp[i].height);
			Issue issue{IssueType::Grade, from, to, a.AtStation((from + to) / 2).pos, std::abs(g), rules::MAX_GRADE};
			issue.change = std::ceil(rise / rules::MAX_GRADE - run);
			issue.message = Format("Grade reaches %.1f%%. The limit is %.0f%%.", std::abs(g) * 100, rules::MAX_GRADE * 100);
			const size_t high = g > 0 ? i + 1 : i;
			issue.control = gp[high].control >= 0 ? gp[high].control : gp[g > 0 ? i : i + 1].control;
			const double lower = std::ceil((rise - run * rules::MAX_GRADE) * 10) / 10;
			if (gp[high].control >= 0) {
				issue.fix = Format("Extend the approach by %.0f m, or lower handle %d by %.1f m.", issue.change, gp[high].control + 1, lower);
			} else {
				issue.fix = Format("Extend the approach by %.0f m, or raise handle %d by %.1f m.", issue.change, issue.control + 1, lower);
			}
			this->plan.issues.push_back(std::move(issue));
		}

		for (size_t i = 1; i + 1 < gp.size(); i++) {
			const double change = std::abs(grade(i) - grade(i - 1));
			if (change < 0.003 || 2 * gp[i].half_length / change >= rules::MIN_VERTICAL_RADIUS) continue;
			const double needed = change * rules::MIN_VERTICAL_RADIUS / 2;
			Issue issue{IssueType::VerticalCurve, gp[i].station - gp[i].half_length, gp[i].station + gp[i].half_length, a.AtStation(gp[i].station).pos, 2 * gp[i].half_length / change, rules::MIN_VERTICAL_RADIUS, std::ceil((needed - gp[i].half_length) * 2), gp[i].control};
			issue.message = "The slope changes too suddenly here.";
			issue.fix = Format("Leave at least %.0f m more between the handles around this point.", issue.change);
			this->plan.issues.push_back(std::move(issue));
		}
	}

	/** Look for tracks that pass over, under or through the new one. */
	void CheckCrossings()
	{
		this->force_bridge.assign(this->count, 0);
		this->force_tunnel.assign(this->count, 0);

		struct Sample {
			Vec3 pos;
			SectionID section;
			double station;
			double heading = 0;
		};
		std::unordered_multimap<int64_t, Sample> grid;
		constexpr double CELL = 5;
		auto key = [](int x, int z) { return (static_cast<int64_t>(x) << 32) ^ static_cast<uint32_t>(z); };
		auto insert = [&](const Sample &s) { grid.emplace(key(static_cast<int>(std::floor(s.pos.x / CELL)), static_cast<int>(std::floor(s.pos.z / CELL))), s); };

		for (const auto &[id, section] : this->world.Sections()) {
			for (double s = 0; s <= section.alignment.HorizontalLength(); s += 2) {
				const TrackPose pose = section.alignment.AtStation(s);
				insert({pose.pos, id, s, pose.heading});
			}
			const TrackPose last = section.alignment.AtStation(section.alignment.HorizontalLength());
			insert({last.pos, id, section.alignment.HorizontalLength(), last.heading});
		}
		/* Beside a switch, the tracks need some length to get away from each other. */
		auto nearest = [&](Vec3 p, double reach) {
			double best = std::numeric_limits<double>::infinity();
			const int cx = static_cast<int>(std::floor(p.x / CELL)), cz = static_cast<int>(std::floor(p.z / CELL)), n = static_cast<int>(std::ceil(reach / CELL));
			for (int dz = -n; dz <= n; dz++) {
				for (int dx = -n; dx <= n; dx++) {
					auto [begin, end] = grid.equal_range(key(cx + dx, cz + dz));
					for (auto it = begin; it != end; ++it) {
						if (std::abs(it->second.pos.y - p.y) < 2) best = std::min(best, Distance(it->second.pos.Flat(), p.Flat()));
					}
				}
			}
			return best;
		};
		for (bool end : {false, true}) {
			if (!(end ? this->end_switch : this->start_switch)) continue;
			double &apart = end ? this->end_apart : this->start_apart, &wide = end ? this->end_wide : this->start_wide;
			if (this->slip) {
				apart = wide = this->plan.alignment.HorizontalLength();
				continue;
			}
			const size_t most = std::min<size_t>(this->count, 260);
			size_t i = 0;
			while (i < most && nearest(this->poses[end ? this->count - 1 - i : i].pos, rules::TRACK_SPACING) < rules::TRACK_SPACING) i++;
			apart = this->Station(i);
			if (i == most) {
				Issue issue{IssueType::TrackClearance, 0, apart, this->poses[end ? this->count - i : i - 1].pos};
				issue.message = "The new track does not get away from the old one.";
				issue.fix = "Bend it to one side, or make it longer.";
				this->plan.issues.push_back(std::move(issue));
			}
			while (i < most && nearest(this->poses[end ? this->count - 1 - i : i].pos, 13) < 13) i += 4;
			wide = this->Station(i);
		}

		for (size_t i = 0; i < this->count; i += 2) insert({this->poses[i].pos, INVALID_ID, this->Station(i)});

		constexpr double LEVEL = 0.35, MIN_CROSSING = 0.12;
		bool almost_level = false;
		std::vector<double> gap(this->count, std::numeric_limits<double>::infinity());
		for (size_t i = 0; i < this->count; i++) {
			const Vec3 p = this->poses[i].pos;
			const int cx = static_cast<int>(std::floor(p.x / CELL)), cz = static_cast<int>(std::floor(p.z / CELL));
			for (int dz = -1; dz <= 1; dz++) {
				for (int dx = -1; dx <= 1; dx++) {
					auto [begin, end] = grid.equal_range(key(cx + dx, cz + dz));
					for (auto it = begin; it != end; ++it) {
						const Sample &s = it->second;
						if (Distance(s.pos.Flat(), p.Flat()) >= rules::TRACK_SPACING) continue;
						if (s.section == INVALID_ID && std::abs(s.station - this->Station(i)) < 30) continue;
						if (s.section != INVALID_ID && this->IsAtJoin(p, s.section)) continue;
						const double dy = p.y - s.pos.y;
						if (s.section != INVALID_ID && std::abs(dy) < 1.5) {
							if (this->start_switch && this->Station(i) <= this->start_apart) continue;
							if (this->end_switch && this->plan.alignment.HorizontalLength() - this->Station(i) <= this->end_apart) continue;
							/* At the same height, tracks can cross each other. */
							if (std::abs(dy) < LEVEL && std::abs(Sin(s.heading - this->poses[i].heading)) > MIN_CROSSING) {
								if (this->level_crossings.empty() || Distance(this->level_crossings.back(), p.Flat()) > 8) this->level_crossings.push_back(p.Flat());
								continue;
							}
							if (std::abs(Sin(s.heading - this->poses[i].heading)) > MIN_CROSSING) almost_level = true;
						}
						if (std::abs(dy) < std::abs(gap[i])) gap[i] = dy;

						const StructureType other = s.section == INVALID_ID ? StructureType::Earth : rf::StructureAt(this->world.GetSection(s.section)->spans, s.station);
						if (dy > 0 && other != StructureType::Tunnel) this->force_bridge[i] = 1;
						if (dy < 0 && s.section != INVALID_ID && other != StructureType::Bridge) this->force_tunnel[i] = 1;
					}
				}
			}
		}

		for (size_t i = 0; i < this->count; i++) {
			if (std::abs(gap[i]) >= rules::TRACK_CLEARANCE) continue;
			size_t last = i;
			size_t worst = i;
			while (last + 1 < this->count && std::abs(gap[last + 1]) < rules::TRACK_CLEARANCE) {
				last++;
				if (std::abs(gap[last]) < std::abs(gap[worst])) worst = last;
			}
			const double have = std::abs(gap[worst]);
			Issue issue{IssueType::TrackClearance, this->Station(i), this->Station(last), this->poses[worst].pos, have, rules::TRACK_CLEARANCE};
			issue.change = std::ceil((rules::TRACK_CLEARANCE - have) * 10) / 10;
			issue.message = Format("Only %.1f m between this track and the one it crosses. Trains need %.0f m.", have, rules::TRACK_CLEARANCE);
			issue.fix = Format("%s the track by %.1f m here.", gap[worst] >= 0 ? "Raise" : "Lower", issue.change);
			if (almost_level && have < 1.5) issue.fix = Format("%s it by %.1f m to cross on the level, or move it %.0f m up or down to cross on a bridge.", gap[worst] >= 0 ? "Lower" : "Raise", have, std::ceil(issue.change));
			this->plan.issues.push_back(std::move(issue));
			i = last;
		}
	}

	/** Platforms and depots need the ground beside their track. */
	void CheckFacilities()
	{
		for (const auto &[id, f] : this->world.Facilities()) {
			for (size_t i = 0; i < this->count; i++) {
				const Vec3 p = this->poses[i].pos;
				if (!f.Blocks(p.Flat(), rules::TRACK_SPACING / 2) || std::abs(p.y - f.height) >= rules::TRACK_CLEARANCE) continue;
				Issue issue{IssueType::Building, this->Station(i), this->Station(i), p};
				issue.message = "The track runs through " + f.name + ".";
				issue.fix = "Move it to the other side, or further away.";
				this->plan.issues.push_back(std::move(issue));
				break;
			}
		}
	}

	bool IsAtJoin(Vec3 p, SectionID section) const
	{
		const TrackSection *s = this->world.GetSection(section);
		for (NodeID node : {this->plan.draft.start_node, this->plan.draft.end_node}) {
			if (node == INVALID_ID || (s->start != node && s->end != node)) continue;
			if (Distance(p.Flat(), this->world.Nodes().at(node).pos) < 8) return true;
		}
		return false;
	}

	void ChooseStructures()
	{
		double bridge_from = 7, tunnel_from = 14;
		switch (this->plan.draft.mode) {
			case StructureMode::Auto: break;
			case StructureMode::Earth: bridge_from = tunnel_from = std::numeric_limits<double>::infinity(); break;
			case StructureMode::Viaduct: bridge_from = 1.5; break;
			case StructureMode::Tunnel: tunnel_from = 8; break;
		}
		const double bridge_until = std::min(bridge_from, 4.0);
		const double tunnel_until = 8;

		std::vector<StructureType> types(this->count, StructureType::Earth);
		std::vector<uint8_t> fixed(this->count, 0);
		std::vector<double> above(this->count);
		std::vector<uint8_t> wet(this->count, 0);
		std::vector<double> water(this->count, World::WATER_LEVEL); // Rivers and lakes can be higher than the sea.
		for (size_t i = 0; i < this->count; i++) {
			const Vec3 &p = this->poses[i].pos;
			const double ground = this->world.Ground().HeightAt(p.Flat());
			above[i] = p.y - ground;
			const Vec2 side = LeftOf(FromHeading(this->poses[i].heading)) * 4;
			const bool river = this->world.IsRiver(p.Flat()) || this->world.IsRiver(p.Flat() + side) || this->world.IsRiver(p.Flat() - side);

			if (river && above[i] < -6.5) {
				types[i] = StructureType::Tunnel;
				fixed[i] = 1;
			} else if (river) {
				types[i] = StructureType::Bridge;
				fixed[i] = 1;
				for (Vec2 at : {p.Flat(), p.Flat() + side, p.Flat() - side}) water[i] = std::max(water[i], this->world.WaterHeight(at));
				wet[i] = p.y < water[i] + rules::WATER_CLEARANCE;
			} else if (above[i] - rules::BALLAST_DEPTH > bridge_from) {
				types[i] = StructureType::Bridge;
			} else if (-above[i] > tunnel_from) {
				types[i] = StructureType::Tunnel;
			}
		}
		for (size_t i = 0; i < this->count; i++) {
			if (!this->force_bridge[i] && !this->force_tunnel[i]) continue;
			for (size_t j = i >= 6 ? i - 6 : 0; j < std::min(this->count, i + 7); j++) {
				types[j] = this->force_bridge[i] ? StructureType::Bridge : StructureType::Tunnel;
				fixed[j] = 1;
			}
		}

		for (size_t i = 0; i < this->count; i++) {
			if (!wet[i]) continue;
			size_t last = i;
			size_t worst = i;
			while (last + 1 < this->count && wet[last + 1]) {
				last++;
				if (this->poses[last].pos.y - water[last] < this->poses[worst].pos.y - water[worst]) worst = last;
			}
			const double have = this->poses[worst].pos.y - water[worst];
			Issue issue{IssueType::WaterClearance, this->Station(i), this->Station(last), this->poses[worst].pos, have, rules::WATER_CLEARANCE};
			issue.change = std::ceil((rules::WATER_CLEARANCE - have) * 10) / 10;
			issue.message = Format("The track is %.1f m above the river. Boats and floods need %.0f m.", have, rules::WATER_CLEARANCE);
			issue.fix = Format("Raise the track by %.1f m here.", issue.change);
			this->plan.issues.push_back(std::move(issue));
			i = last;
		}

		/* A bridge continues until the bank is close, and a tunnel until it is no longer covered. */
		if (this->plan.draft.mode != StructureMode::Earth) {
			auto extend = [&](size_t i, size_t from) {
				if (types[i] != StructureType::Earth) return;
				if (types[from] == StructureType::Bridge && above[i] - rules::BALLAST_DEPTH > bridge_until) types[i] = StructureType::Bridge;
				if (types[from] == StructureType::Tunnel && -above[i] > tunnel_until) types[i] = StructureType::Tunnel;
			};
			for (size_t i = 1; i < this->count; i++) extend(i, i - 1);
			for (size_t i = this->count - 1; i > 0; i--) extend(i - 1, i);
		}

		/* Fill gaps that are too short for earthworks, and drop structures that are too short to matter. */
		auto for_runs = [&](auto func) {
			for (size_t i = 0; i < this->count;) {
				size_t end = i + 1;
				while (end < this->count && types[end] == types[i]) end++;
				func(i, end);
				i = end;
			}
		};
		for_runs([&](size_t from, size_t end) {
			if (types[from] == StructureType::Earth && from > 0 && end < this->count && types[from - 1] == types[end] && end - from < 16) {
				std::fill(types.begin() + from, types.begin() + end, types[end]);
			}
		});
		for_runs([&](size_t from, size_t end) {
			if (types[from] == StructureType::Earth || end - from >= 12) return;
			if (std::any_of(fixed.begin() + from, fixed.begin() + end, [](uint8_t f) { return f != 0; })) return;
			std::fill(types.begin() + from, types.begin() + end, StructureType::Earth);
		});
		for_runs([&](size_t from, size_t end) {
			const double last = end == this->count ? this->plan.alignment.HorizontalLength() : this->Station(end);
			this->plan.spans.push_back({types[from], this->Station(from), last});
		});
	}

	/** Nobody can build on land that another company bought. Bridges and tunnels are fine. */
	void CheckLand()
	{
		for (size_t i = 0; i < this->count; i++) {
			const Vec3 &p = this->poses[i].pos;
			const CompanyID owner = this->world.LandOwnerNear(p.Flat(), 3, this->company);
			if (owner == 0 || this->plan.StructureAt(this->Station(i)) != StructureType::Earth) continue;
			Issue issue{IssueType::Building, this->Station(i), this->Station(i), p};
			issue.message = this->world.LandProblem(owner);
			issue.fix = "Bend the track around it, or cross it on a bridge.";
			this->plan.issues.push_back(std::move(issue));
			return;
		}
	}

	void CheckBuildings()
	{
		const auto &buildings = this->world.Buildings();
		Vec2 low = this->poses[0].pos.Flat(), high = low;
		for (size_t i = 0; i < this->count; i++) {
			const Vec3 &p = this->poses[i].pos;
			low = {std::min(low.x, p.x), std::min(low.z, p.z)};
			high = {std::max(high.x, p.x), std::max(high.z, p.z)};
		}
		for (uint32_t b = 0; b < buildings.size(); b++) {
			const Building &building = buildings[b];
			if (building.pos.x < low.x - 60 || building.pos.z < low.z - 60 || building.pos.x > high.x + 60 || building.pos.z > high.z + 60) continue;
			const Vec2 along = FromHeading(building.heading);
			const double top = this->world.Ground().HeightAt(building.pos) + building.height + 5;
			for (size_t i = 0; i < this->count; i++) {
				const Vec3 &p = this->poses[i].pos;
				const Vec2 rel = p.Flat() - building.pos;
				if (std::abs(rel.x) > 60 || std::abs(rel.z) > 60) continue;
				const double dx = std::max(0.0, std::abs(Dot(rel, along)) - building.half_size.x);
				const double dz = std::max(0.0, std::abs(Dot(rel, LeftOf(along))) - building.half_size.z);
				if (dx * dx + dz * dz > 16) continue;
				const StructureType type = this->plan.StructureAt(this->Station(i));
				if (type == StructureType::Tunnel || (type == StructureType::Bridge && p.y - 2 > top)) continue;

				this->plan.buildings.push_back(b);
				Issue issue{IssueType::Building, this->Station(i), this->Station(i), p};
				issue.message = Format("%s is in the way.", building.name.c_str());
				issue.fix = "Bend the track around it, or cross high above it on a bridge.";
				this->plan.issues.push_back(std::move(issue));
				break;
			}
		}
	}

	void PlanEarthworks()
	{
		Earthworks works = ShapeGround(this->world, this->poses, this->step,
			[this](double station) { return this->plan.StructureAt(station) == StructureType::Earth; },
			[](double) { return true; },
			[this](uint32_t index) { return this->world.IsLocked(index); },
			[this](Vec2 pos) { return this->IsNearJoin(pos); });
		this->plan.terrain = std::move(works.changes);
		this->plan.cut = works.cut;
		this->plan.fill = works.fill;
		if (works.worst > 0) {
			Issue issue{IssueType::ProtectedGround, works.worst_station, works.worst_station, {works.worst_pos.x, this->world.Ground().HeightAt(works.worst_pos), works.worst_pos.z}, works.worst, 0.3};
			issue.message = Format("The earthworks would move ground under a building or another track by %.1f m.", works.worst);
			issue.fix = "Move the track away from it, match its height, or use a bridge.";
			this->plan.issues.push_back(std::move(issue));
		}
	}

	bool IsNearJoin(Vec2 pos) const
	{
		for (NodeID node : {this->plan.draft.start_node, this->plan.draft.end_node}) {
			if (node != INVALID_ID && Distance(pos, this->world.Nodes().at(node).pos) < 16) return true;
		}
		if (this->start_switch && Distance(pos, this->poses.front().pos.Flat()) < this->start_wide + 16) return true;
		if (this->end_switch && Distance(pos, this->poses.back().pos.Flat()) < this->end_wide + 16) return true;
		for (Vec2 crossing : this->level_crossings) {
			if (Distance(pos, crossing) < 24) return true;
		}
		for (Vec2 crossing : this->plan.crossings) {
			if (Distance(pos, crossing) < 16) return true;
		}
		return false;
	}

	void FindTrees()
	{
		/* Look only at blocks near the track, and there only at the part of the track that is near. */
		const Terrain &terrain = this->world.Ground();
		std::map<uint32_t, std::vector<size_t>> blocks;
		constexpr double SIZE = Terrain::CHUNK_CELLS * Terrain::SPACING;
		for (size_t i = 0; i < this->count; i += 4) {
			const Vec3 &p = this->poses[i].pos;
			auto range = [](double at, int chunks) { return std::pair(std::max(0, static_cast<int>((at - 8) / SIZE)), std::min(chunks - 1, static_cast<int>((at + 8) / SIZE))); };
			const auto [x0, x1] = range(p.x, terrain.ChunksX());
			const auto [z0, z1] = range(p.z, terrain.ChunksZ());
			for (int z = z0; z <= z1; z++) {
				for (int x = x0; x <= x1; x++) blocks[static_cast<uint32_t>(z * terrain.BlocksX() + x)].push_back(i);
			}
		}
		for (const TerrainChange &c : this->plan.terrain) {
			/* The closest sample of a tree can be in the next block. */
			const int x = terrain.ColumnOf(c.index), z = terrain.RowOf(c.index);
			for (int dz : {0, 1}) {
				for (int dx : {0, 1}) {
					const int bx = std::max(0, x - dx) / Terrain::CHUNK_CELLS, bz = std::max(0, z - dz) / Terrain::CHUNK_CELLS;
					if (bx < terrain.ChunksX() && bz < terrain.ChunksZ()) blocks.try_emplace(static_cast<uint32_t>(bz * terrain.BlocksX() + bx));
				}
			}
		}

		for (const auto &[block, near_poses] : blocks) {
			this->world.ForTreesIn(block, [&](TreeID id, const Tree &tree) {
				const Vec2 pos = tree.pos;
				bool clear = false;
				for (size_t i : near_poses) {
					const Vec3 &p = this->poses[i].pos;
					if (std::abs(p.x - pos.x) > 8 || std::abs(p.z - pos.z) > 8 || Distance(p.Flat(), pos) > 8) continue;
					const StructureType type = this->plan.StructureAt(this->Station(i));
					clear = type == StructureType::Earth || (type == StructureType::Bridge && p.y - terrain.HeightAt(pos) < 16);
					if (clear) break;
				}
				if (!clear) {
					const uint32_t index = terrain.Index(static_cast<int>(std::lround(pos.x / Terrain::SPACING)), static_cast<int>(std::lround(pos.z / Terrain::SPACING)));
					auto it = std::lower_bound(this->plan.terrain.begin(), this->plan.terrain.end(), index, [](const TerrainChange &c, uint32_t i) { return c.index < i; });
					clear = it != this->plan.terrain.end() && it->index == index && std::abs(it->after - it->before) > 250;
				}
				if (clear) this->plan.trees.push_back(id);
			});
		}
	}

	void AddCosts()
	{
		const Alignment &a = this->plan.alignment;
		auto add = [this](const char *name, double quantity, const char *unit, double cost) {
			if (quantity <= 0) return;
			this->plan.costs.push_back({name, quantity, unit, static_cast<Money>(std::llround(cost))});
			this->plan.costs.back().cost = this->world.ConstructionPrice(this->plan.costs.back().cost);
			this->plan.total += this->plan.costs.back().cost;
		};

		double bridge = 0, bridge_cost = 0, tunnel = 0;
		for (const StructureSpan &span : this->plan.spans) {
			const double length = a.DistanceFromStation(span.to) - a.DistanceFromStation(span.from);
			if (span.type == StructureType::Tunnel) tunnel += length;
			if (span.type != StructureType::Bridge) continue;
			bridge += length;
			bridge_cost += length * rules::BRIDGE_PER_METRE;
			for (double s = span.from; s < span.to; s += 1) {
				const Vec3 pos = a.AtStation(s).pos;
				bridge_cost += std::min(1.0, span.to - s) * rules::BRIDGE_PER_METRE_HEIGHT * std::max(0.0, pos.y - this->world.Ground().HeightAt(pos.Flat()));
			}
		}
		add("Rails and ballast", a.Length(), "m", a.Length() * rules::RAIL_PER_METRE);
		add("Overhead wires", this->plan.draft.wires ? a.Length() : 0, "m", this->plan.draft.wires ? a.Length() * rules::WIRES_PER_METRE : 0);
		add("Switches", this->switches, "", static_cast<double>(this->switches * rules::SWITCH_PRICE));
		add("Bridges", bridge, "m", bridge_cost);
		add("Tunnels", tunnel, "m", tunnel * rules::TUNNEL_PER_METRE);
		add("Cuttings", this->plan.cut, "m3", this->plan.cut * rules::EARTH_PER_CUBIC_METRE);
		add("Embankments", this->plan.fill, "m3", this->plan.fill * rules::EARTH_PER_CUBIC_METRE);
		add("Clearing trees", static_cast<double>(this->plan.trees.size()), "", static_cast<double>(this->plan.trees.size()) * rules::PER_TREE);

		constexpr double STEP = 8;
		double fields = 0;
		for (double s = STEP / 2; s < a.Length(); s += STEP) {
			if (this->plan.StructureAt(s) == StructureType::Earth && this->world.FieldAt(a.AtStation(s).pos.Flat()) != nullptr) fields += STEP;
		}
		add("Clearing fields", fields, "m", fields * rules::FIELD_PER_METRE);

		const Money balance = this->world.Balance(this->company);
		if (!this->world.CanPay(this->company, this->plan.total)) {
			const Money short_by = this->plan.total - balance;
			Issue issue{IssueType::Money, 0, 0, this->poses[0].pos, static_cast<double>(this->plan.total), static_cast<double>(balance)};
			issue.message = Format("This costs %lld pounds more than you have.", static_cast<long long>(short_by));
			issue.fix = "Follow the ground more closely, or shorten bridges and tunnels.";
			this->plan.issues.push_back(std::move(issue));
		}
	}
};

TrackPlan PlanTrack(const World &world, const TrackDraft &draft, CompanyID company)
{
	return TrackPlanner(world, draft, company).Run();
}

SlipPlan PlanSlip(const World &world, Vec2 pos, bool first, bool second, CompanyID company)
{
	SlipPlan plan;
	const Crossing *crossing = nullptr;
	double best = 20;
	for (const Crossing &c : world.GetNetwork().crossings) {
		const double distance = Distance(c.pos.Flat(), pos);
		if (distance >= best) continue;
		best = distance;
		crossing = &c;
	}
	if (crossing == nullptr || (!first && !second)) {
		plan.error = "A slip stands where two tracks cross at the same height.";
		return plan;
	}
	/* The order of the legs can change when something is built here, but the two curves must keep their names. So the second track is the one at the left, looking north. */
	struct Line {
		SectionID id;
		const TrackSection *section;
		double at;
		Vec2 along;
	} one, two;
	auto line = [&](int leg) {
		const Crossing::Leg &l = crossing->legs[leg];
		const TrackSection *section = world.GetSection(l.section);
		const double at = (l.from + l.to) / 2;
		return Line{l.section, section, at, FromHeading(section->alignment.AtDistance(at).heading)};
	};
	double along_one = 1, along_two = 1;
	for (int first_leg : {0, 1}) {
		one = line(first_leg);
		two = line(1 - first_leg);
		along_one = one.along.z > 0 || (one.along.z == 0 && one.along.x > 0) ? 1 : -1;
		along_two = Dot(one.along, two.along) * along_one < 0 ? -1 : 1;
		if (Cross(one.along, two.along) * along_one * along_two > 0) break;
	}
	const double angle = std::abs(Atan2(Cross(one.along, two.along), std::abs(Dot(one.along, two.along))));
	if (angle > rules::WIDEST_SLIP) {
		plan.error = Format("These tracks cross at %.0f degrees. Trains can only change between them up to %.0f degrees.", angle * 180 / PI, rules::WIDEST_SLIP * 180 / PI);
		return plan;
	}

	/* The switches lie as close to the crossing as the smallest curve allows. Beside bent tracks they need more room. */
	auto draft_from = [&](double reach, bool from_one) -> std::optional<TrackDraft> {
		TrackDraft d;
		const Line &from = from_one ? one : two, &to = from_one ? two : one;
		const double along_from = from_one ? along_one : along_two, along_to = from_one ? along_two : along_one;
		d.start_on = {from.id, from.at - reach * along_from};
		d.end_on = {to.id, to.at + reach * along_to};
		for (const TrackJoin &on : {d.start_on, d.end_on}) {
			if (on.distance < rules::JOINT_SPACING || on.distance > world.GetSection(on.section)->alignment.Length() - rules::JOINT_SPACING) return {};
		}
		const TrackPose start = from.section->alignment.AtDistance(d.start_on.distance), end = to.section->alignment.AtDistance(d.end_on.distance);
		const Vec2 out = FromHeading(start.heading) * along_from, in = FromHeading(end.heading) * along_to, between = end.pos.Flat() - start.pos.Flat();
		const double turn = Cross(out, in);
		if (std::abs(turn) < 0.02) return {};
		const double before = Cross(between, in) / turn, after = Cross(out, between) / turn;
		if (before < 5 || after < 5) return {};
		d.points = {{start.pos.Flat(), start.pos.y}, {start.pos.Flat() + out * before, (start.pos.y + end.pos.y) / 2}, {end.pos.Flat(), end.pos.y}};
		d.wires = one.section->HasWires() && two.section->HasWires();
		return d;
	};
	const double smallest = std::max(rules::JOINT_SPACING + 0.5, rules::MIN_RADIUS * 1.005 * CornerTangentRatio(angle));
	plan.error = Format("There is no room for the switches. Both tracks need about %.0f m without joints, stations and signals at each side of the crossing.", std::ceil(smallest + rules::JOINT_SPACING));
	for (double reach = smallest; reach < smallest * 3; reach *= 1.2) {
		std::vector<TrackPlan> tracks;
		for (bool from_one : {true, false}) {
			if (!(from_one ? first : second)) continue;
			const std::optional<TrackDraft> d = draft_from(reach, from_one);
			if (!d.has_value()) break;
			tracks.push_back(TrackPlanner(world, *d, company, true).Run());
			if (tracks.back().CanBuild()) continue;
			if (!tracks.back().issues.empty()) plan.error = tracks.back().issues.front().message;
			tracks.pop_back();
			break;
		}
		if (tracks.size() != static_cast<size_t>(first) + second) continue;
		plan.tracks = std::move(tracks);
		for (const TrackPlan &t : plan.tracks) plan.total += t.total;
		plan.error = world.CanPay(company, plan.total) ? "" : "There is not enough money for this.";
		break;
	}
	return plan;
}

/** Ramp at one side of a platform. */
struct Ramp {
	double length = 0;
	double middle = 0; ///< Grade.
	double grade = 0;  ///< Of the old track, where the ramp ends.
	double height = 0;
};

LevelPlan PlanLevelling(const World &world, SectionID id, double from, double to)
{
	LevelPlan plan;
	const TrackSection &section = *world.GetSection(id);
	const Alignment &a = section.alignment;
	constexpr double MAX_RAMP = 300, STEP = 4, OPEN_END = 60;

	/* A platform keeps the direction of the slope, but no more of it than is needed. */
	const double grade = std::clamp((a.AtStation(to).pos.y - a.AtStation(from).pos.y) / (to - from), -rules::LEVEL_GRADE, rules::LEVEL_GRADE);
	for (double s = from; s < to; s += 2) plan.before = std::max(plan.before, std::abs(a.AtStation(s).grade));
	plan.after = std::abs(grade);

	/* The ramps stay on the same embankment, and away from other platforms. */
	double low = 0, high = a.HorizontalLength();
	for (const StructureSpan &span : section.spans) {
		if (span.type == StructureType::Earth && span.from <= from && span.to >= to) {
			low = span.from;
			high = span.to;
		}
	}
	for (const auto &[facility, f] : world.Facilities()) {
		if (f.section != id) continue;
		const double f_from = a.StationFromDistance(f.from) - 4, f_to = a.StationFromDistance(f.to) + 4;
		if (f_to <= from) low = std::max(low, f_to);
		if (f_from >= to) high = std::min(high, f_from);
	}
	const bool free_start = low == 0 && from <= OPEN_END && world.Nodes().at(section.start).sections.size() == 1;
	const bool free_end = high == a.HorizontalLength() && high - to <= OPEN_END && world.Nodes().at(section.end).sections.size() == 1;

	/* The old track at every place where a ramp could end. */
	std::vector<TrackPose> before, after;
	for (double d = STEP; d <= std::min(MAX_RAMP, from - low); d += STEP) before.push_back(a.AtStation(from - d));
	for (double d = STEP; d <= std::min(MAX_RAMP, high - to); d += STEP) after.push_back(a.AtStation(to + d));

	const double middle = a.AtStation((from + to) / 2).pos.y, half = grade * (to - from) / 2;
	double best = std::numeric_limits<double>::infinity();
	Levelling level;
	/* Shift the platform up or down when that needs shorter ramps. Steeper ramps must save a good length. */
	for (double limit : {rules::MAX_GRADE, 0.035, rules::RAMP_GRADE}) {
		for (int shift = -40; shift <= 40; shift++) {
			const double height = middle + shift * 0.05, start_height = height - half, end_height = height + half;
			std::optional<Ramp> first, last;
			for (size_t i = 0; i < before.size() && !first.has_value(); i++) {
				const double length = STEP * static_cast<double>(i + 1);
				const auto g = FindRampGrade(length, start_height - before[i].pos.y, before[i].grade, grade, limit);
				if (g.has_value()) first = {length, *g, before[i].grade, before[i].pos.y};
			}
			for (size_t i = 0; i < after.size() && !last.has_value(); i++) {
				const double length = STEP * static_cast<double>(i + 1);
				const auto g = FindRampGrade(length, after[i].pos.y - end_height, grade, after[i].grade, limit);
				if (g.has_value()) last = {length, *g, after[i].grade, after[i].pos.y};
			}
			/* An open end can simply move up or down. */
			if (free_start && (!first.has_value() || first->length > from)) first = {from, grade, grade, start_height - grade * from};
			if (free_end && (!last.has_value() || last->length > high - to)) last = {high - to, grade, grade};
			if (!first.has_value() || !last.has_value()) continue;
			const double cost = first->length + last->length + std::abs(shift) + (limit - rules::MAX_GRADE) * 12000;
			if (cost >= best) continue;
			best = cost;
			level = {from - first->length, from, to, to + last->length, first->height, first->grade, first->middle, grade, last->middle, last->grade};
		}
	}
	if (best == std::numeric_limits<double>::infinity()) {
		plan.error = Format("The track is too steep here, at %.1f%%, and there is no room to level it.", plan.before * 100);
		plan.fix = "Move away from bridges, tunnels, other stations and joints in the track.";
		return plan;
	}

	std::vector<Levelling> levellings = a.Levellings();
	levellings.push_back(level);
	for (double *station : {&levellings.back().from, &levellings.back().start, &levellings.back().end, &levellings.back().to}) *station += a.Offset();
	plan.alignment = Alignment(section.draft.points, section.start_grade, section.end_grade, std::move(levellings));
	if (a.HorizontalLength() != a.WholeLength()) plan.alignment = plan.alignment.Part(a.Offset(), a.Offset() + a.HorizontalLength());
	plan.from = level.from;
	plan.to = level.to;

	/* Trains on tracks above or below still need their space. */
	const Vec3 centre = a.AtStation((from + to) / 2).pos;
	for (const auto &[other_id, other] : world.Sections()) {
		if (other_id == id) continue;
		for (double s = 0; s <= other.alignment.HorizontalLength(); s += 2) {
			const Vec3 q = other.alignment.AtStation(s).pos;
			if (Distance(q.Flat(), centre.Flat()) > MAX_RAMP + rules::TRACK_SPACING + (to - from) / 2) continue;
			for (double t = level.from; t <= level.to; t += 2) {
				const Vec3 p = plan.alignment.AtStation(t).pos;
				if (Distance(p.Flat(), q.Flat()) >= rules::TRACK_SPACING || std::abs(p.y - q.y) >= rules::TRACK_CLEARANCE) continue;
				if (std::abs(p.y - a.AtStation(t).pos.y) < 0.01) continue; // As it was.
				plan.error = "Another track is too close to level this one.";
				plan.fix = "Move further along the track.";
				return plan;
			}
		}
	}

	const double first = std::max(0.0, level.from - 60), last = std::min(a.HorizontalLength(), level.to + 60);
	const size_t count = static_cast<size_t>(std::ceil(last - first)) + 1;
	const double step = (last - first) / static_cast<double>(count - 1);
	std::vector<TrackPose> poses;
	for (size_t i = 0; i < count; i++) poses.push_back(plan.alignment.AtStation(first + step * static_cast<double>(i)));
	const std::vector<uint32_t> own = world.SamplesUnder(section);
	Earthworks works = ShapeGround(world, poses, step,
		[&](double station) { return StructureAt(section.spans, station) == StructureType::Earth; },
		[&](double station) { return station >= level.from && station <= level.to; },
		[&](uint32_t index) { return world.LocksOn(index) > (std::binary_search(own.begin(), own.end(), index) ? 1 : 0); },
		[](Vec2) { return false; }, first);
	if (works.worst > 0) {
		plan.error = "Levelling the ground here would move a building or another track.";
		plan.fix = "Move further along the track.";
		return plan;
	}
	plan.terrain = std::move(works.changes);
	plan.volume = works.cut + works.fill;
	return plan;
}

TerrainPlan PlanTerrain(const World &world, const TerrainBrush &brush, CompanyID company)
{
	TerrainPlan plan;
	const Terrain &terrain = world.Ground();
	const bool ramp = brush.mode == BrushMode::Ramp;
	if (brush.radius < 2 || brush.radius > 200 || !(brush.strength > 0)) {
		plan.error = "This brush size or strength is not possible.";
		return plan;
	}
	const Vec2 axis = ramp ? brush.ramp_end - brush.pos : Vec2{};
	const double axis_length = Length(axis);
	if (ramp && (axis_length < 4 || axis_length > 1000)) {
		plan.error = "Place the ends of the slope between 4 m and 1000 m apart.";
		return plan;
	}

	const double reach = brush.radius + axis_length / 2;
	const Vec2 centre = brush.pos + axis * 0.5;
	const HeightLimitMap limits = FindHeightLimits(world, centre - Vec2{reach, reach}, centre + Vec2{reach, reach});

	ForSamplesNear(terrain, centre, reach, [&](uint32_t index, Vec2 pos) {
		double along = 0;
		if (ramp) along = std::clamp(Dot(pos - brush.pos, axis) / (axis_length * axis_length), 0.0, 1.0);
		const double distance = Distance(pos, brush.pos + axis * along);
		if (distance > brush.radius) return;

		/* Full strength inside, then an even fade to the edge. */
		const double inner = brush.radius * (1 - std::clamp(brush.falloff, 0.0, 1.0));
		double weight = distance <= inner ? 1 : (brush.radius - distance) / (brush.radius - inner);
		weight = weight * weight * (3 - 2 * weight);

		const double now = terrain.RawHeight(index) / 1000.0;
		double wanted = now;
		const double share = std::min(1.0, brush.strength) * weight;
		switch (brush.mode) {
			case BrushMode::Raise: wanted = now + brush.strength * weight; break;
			case BrushMode::Lower: wanted = now - brush.strength * weight; break;
			case BrushMode::Flatten: wanted = now + (brush.height - now) * share; break;
			case BrushMode::Ramp: wanted = now + (brush.height + (brush.ramp_end_height - brush.height) * along - now) * share; break;
			case BrushMode::Smooth: {
				const int x = terrain.ColumnOf(index), z = terrain.RowOf(index);
				double sum = 0;
				int number = 0;
				for (int dz = -2; dz <= 2; dz++) {
					for (int dx = -2; dx <= 2; dx++) {
						if (x + dx < 0 || z + dz < 0 || x + dx >= terrain.SamplesX() || z + dz >= terrain.SamplesZ()) continue;
						sum += terrain.SampleHeight(x + dx, z + dz);
						number++;
					}
				}
				wanted = now + (sum / number - now) * share;
				break;
			}
		}

		const int32_t before = terrain.RawHeight(index);
		int32_t target = ToMillimetres(std::clamp(wanted, 0.0, 200.0));
		if (target == before) return;
		const CompanyID owner = world.LandOwner(pos);
		if (world.IsLocked(index) || world.IsRiver(index) || (owner != 0 && owner != company)) {
			plan.locked++;
			return;
		}
		if (auto it = limits.find(index); it != limits.end()) {
			/* Never make a tight spot worse, but allow edits that make it better. */
			const int32_t allowed = std::clamp(target, std::min(it->second.low, before), std::max(it->second.high, before));
			if (allowed != target) plan.locked++;
			target = allowed;
			if (target == before) return;
		}
		plan.changes.push_back({index, before, target});
		plan.volume += std::abs(target - before) / 1000.0 * Terrain::SPACING * Terrain::SPACING;
	});

	plan.total = world.ConstructionPrice(static_cast<Money>(std::llround(plan.volume * rules::EARTH_PER_CUBIC_METRE)));
	if (plan.changes.empty()) {
		plan.error = plan.locked > 0 ? "This ground is river bed or carries a track or building, so it stays as it is." : "Nothing to change here.";
	} else if (!world.CanPay(company, plan.total)) {
		plan.error = "There is not enough money for this.";
	}
	return plan;
}

} // namespace rf
