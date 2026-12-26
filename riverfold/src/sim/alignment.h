/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file alignment.h The exact shape of a track: straights, transitions, arcs and vertical curves. */

#ifndef RIVERFOLD_SIM_ALIGNMENT_H
#define RIVERFOLD_SIM_ALIGNMENT_H

#include "vec.h"

#include <optional>
#include <vector>

namespace rf {

/**
 * A handle the player places. The first and last handle are the ends of the track.
 * At each handle in between, two straights meet, and the track rounds the corner with
 * a transition, an arc and a transition.
 */
struct ControlPoint {
	Vec2 pos;
	double height = 0; ///< Rail height in metres.
	double radius = 0; ///< Arc radius in metres, or 0 for the largest that fits.

	bool operator==(const ControlPoint &) const = default;
};

/** Position and direction of the track at one place. */
struct TrackPose {
	Vec3 pos;
	double heading = 0;   ///< Direction of travel in radians, from east towards north.
	double grade = 0;     ///< Rise per horizontal metre.
	double curvature = 0; ///< Signed, in 1/m. Positive turns left.

	/** Unit vector along the track, including the slope. */
	Vec3 Forward() const;
};

/** A piece of the horizontal alignment, along which the curvature changes linearly. */
struct Element {
	double start = 0;     ///< Station where the element starts.
	double length = 0;
	double k0 = 0;        ///< Curvature at the start.
	double k1 = 0;        ///< Curvature at the end.
	Vec2 origin;          ///< Position at the start.
	double heading = 0;   ///< Heading at the start.
};

/** How the track rounds one handle. */
struct Corner {
	double deflection = 0;    ///< Signed change of direction.
	double radius = 0;        ///< Arc radius, 0 when the handle lies on a straight.
	double tangent = 0;       ///< Length used on the straight at each side of the handle.
	double available = 0;     ///< Length available on the straight at each side of the handle.
	double tangent_ratio = 0; ///< tangent / radius for this deflection.
	double station = 0;       ///< Station of the middle of the corner.
	double from = 0;          ///< Station where the corner starts.
	double to = 0;            ///< Station where the corner ends.
};

/** A point where the grade changes. */
struct GradePoint {
	double station = 0;
	double height = 0;
	double half_length = 0; ///< Half the length of the vertical curve.
	int control = -1;       ///< Handle that set this height, or -1 for an eased end.
};

/**
 * A stretch that was made flatter for a platform, after the track was built. Between "start" and "end"
 * the slope is even. At each side a ramp leads back to the old height and slope.
 */
struct Levelling {
	double from = 0;  ///< Stations.
	double start = 0;
	double end = 0;
	double to = 0;
	double from_height = 0;
	double from_grade = 0;
	double ramp_before = 0; ///< Grade in the middle of the first ramp.
	double grade = 0;       ///< Between start and end.
	double ramp_after = 0;
	double to_grade = 0;

	static constexpr double RADIUS = 800; ///< Of the vertical curves in the ramps.

	/** Do the vertical curves fit in the ramps, and are all values possible? */
	bool IsSane(double length) const;
	void Evaluate(double station, double &height, double &slope) const;
};

/**
 * Find the grade for the middle of a ramp.
 * @param length Length of the ramp.
 * @param rise Difference in height between the ends.
 * @param before Grade where the ramp starts.
 * @param after Grade where the ramp ends.
 * @param limit Steepest grade that is allowed.
 */
std::optional<double> FindRampGrade(double length, double rise, double before, double after, double limit);

/**
 * Track centre line with exact position, direction and curvature.
 * A "station" is the horizontal distance from the start. A "distance" is measured along the
 * sloping rail, so a train that covers 10 m of distance per second really moves at 10 m/s.
 */
class Alignment {
public:
	static constexpr double MAX_AUTO_RADIUS = 3000;
	static constexpr double VERTICAL_RADIUS = 1500; ///< Wanted radius of vertical curves.

	Alignment() = default;

	/**
	 * Work out the track through the given handles.
	 * @param points At least two handles.
	 * @param start_grade Grade to join at the start, if the track continues an existing one.
	 * @param end_grade Grade to join at the end.
	 * @param levellings Stretches that were made flatter. Later ones win.
	 */
	explicit Alignment(std::vector<ControlPoint> points, std::optional<double> start_grade = {}, std::optional<double> end_grade = {}, std::vector<Levelling> levellings = {});

	bool IsValid() const { return !this->elements.empty(); }
	double HorizontalLength() const { return this->window_length; }
	double Length() const { return this->length; }

	/**
	 * The stretch between two stations. It keeps exactly the same shape, so a track can be split for a switch.
	 * Stations and distances start again at 0. The handles, corners and levellings stay those of the whole track.
	 */
	Alignment Part(double from, double to) const;
	double Offset() const { return this->window_start; } ///< Station of the whole track where this part starts.
	double WholeLength() const { return this->horizontal_length; }

	TrackPose AtStation(double station) const;
	TrackPose AtDistance(double distance) const { return this->AtStation(this->StationFromDistance(distance)); }
	double StationFromDistance(double distance) const;
	double DistanceFromStation(double station) const;

	/** Tightest radius on the track, or infinity for a straight track. */
	double TightestRadius() const;
	/** Steepest grade between the handles, always positive. */
	double SteepestGrade() const;

	const std::vector<ControlPoint> &Points() const { return this->points; }
	const std::vector<Element> &Elements() const { return this->elements; }
	const std::vector<Corner> &Corners() const { return this->corners; } ///< One for each handle.
	const std::vector<GradePoint> &GradePoints() const { return this->grade_points; }
	const std::vector<Levelling> &Levellings() const { return this->levellings; }
	bool Overlaps() const { return this->overlaps; } ///< Do two corners need the same piece of straight?

private:
	std::vector<ControlPoint> points;
	std::vector<Element> elements;
	std::vector<Corner> corners;
	std::vector<GradePoint> grade_points;
	std::vector<Levelling> levellings;
	std::vector<double> distances; ///< Distance at each multiple of table_step.
	double table_step = 1;
	double horizontal_length = 0; ///< Of the whole track.
	double window_start = 0;      ///< The part that this is.
	double window_length = 0;
	double window_distance = 0;   ///< Distance where the part starts.
	double length = 0;
	bool overlaps = false;

	void BuildHorizontal();
	void BuildVertical(std::optional<double> start_grade, std::optional<double> end_grade);
	void BuildDistances();
	double WholeDistance(double station) const;
	void EvaluateHeight(double station, double &height, double &grade) const;
};

/** tangent / radius of a corner with transitions, for a given change of direction. */
double CornerTangentRatio(double deflection);

} // namespace rf

#endif /* RIVERFOLD_SIM_ALIGNMENT_H */
