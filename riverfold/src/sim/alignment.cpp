/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file alignment.cpp Implementation of the track geometry. */

#include "alignment.h"

#include <limits>

namespace rf {

/** Below this change of direction a handle counts as lying on a straight. */
static constexpr double MIN_DEFLECTION = 1e-6;

/** Angle turned in one transition. The arc keeps at least half of the corner. */
static double TransitionAngle(double deflection)
{
	return std::min(std::abs(deflection) / 4, 0.175);
}

/**
 * Position on a transition that starts straight and reaches curvature 1/radius.
 * Uses the power series of the Fresnel integrals, which converges fast for these small angles.
 * @param u Distance along the transition.
 * @param theta Angle turned after that distance.
 * @return Position along (x) and to the left of (z) the starting direction.
 */
static Vec2 TransitionOffset(double u, double theta)
{
	const double t2 = theta * theta;
	return {
		u * (1 - t2 / 10 * (1 - t2 / 21.6 * (1 - t2 / 43.333333333333336))),
		u * theta / 3 * (1 - t2 / 14 * (1 - t2 / 31.428571428571427 * (1 - t2 / 57.272727272727273)))
	};
}

double CornerTangentRatio(double deflection)
{
	const double delta = std::abs(deflection);
	if (delta < MIN_DEFLECTION) return 0;
	const double theta = TransitionAngle(delta);
	const Vec2 end = TransitionOffset(2 * theta, theta); // For radius 1 the transition is 2 * theta long.
	const double shift = end.z - (1 - Cos(theta));
	const double advance = end.x - Sin(theta);
	return (1 + shift) * Tan(delta / 2) + advance;
}

Vec3 TrackPose::Forward() const
{
	const double scale = 1 / std::sqrt(1 + this->grade * this->grade);
	return {Cos(this->heading) * scale, this->grade * scale, Sin(this->heading) * scale};
}

/** Position and heading at a distance u into an element. */
static void EvaluateElement(const Element &e, double u, Vec2 &pos, double &heading, double &curvature)
{
	curvature = e.k0 + (e.k1 - e.k0) * u / e.length;
	heading = e.heading + (e.k0 + curvature) / 2 * u;
	const Vec2 dir = FromHeading(e.heading);

	if (e.k0 == e.k1) {
		if (e.k0 == 0) {
			pos = e.origin + dir * u;
		} else {
			/* The chord of an arc, written so that it stays exact for large radii. */
			const double half = e.k0 * u / 2;
			pos = e.origin + FromHeading(e.heading + half) * (u * (std::abs(half) < 1e-9 ? 1 : Sin(half) / half));
		}
	} else if (e.k0 == 0) {
		const Vec2 local = TransitionOffset(u, curvature * u / 2);
		pos = e.origin + dir * local.x + LeftOf(dir) * local.z;
	} else {
		/* Leaving a corner: the same transition, seen from its straight end. */
		const double end_heading = e.heading + e.k0 / 2 * e.length;
		const Vec2 back = FromHeading(end_heading) * -1.0;
		const Vec2 right = LeftOf(back) * -1.0; // Mirrored, as it is walked backwards.
		const Vec2 whole = TransitionOffset(e.length, e.k0 * e.length / 2);
		const double rest = e.length - u;
		const Vec2 part = TransitionOffset(rest, curvature * rest / 2);
		pos = e.origin + back * (part.x - whole.x) + right * (part.z - whole.z);
	}
}

/** Height gained on a ramp with a vertical curve at each side. */
static double RampRise(double length, double before, double middle, double after)
{
	return middle * length - Levelling::RADIUS / 2 * ((middle - before) * std::abs(middle - before) + (middle - after) * std::abs(middle - after));
}

static double RampCurves(double before, double middle, double after)
{
	return Levelling::RADIUS * (std::abs(middle - before) + std::abs(middle - after));
}

std::optional<double> FindRampGrade(double length, double rise, double before, double after, double limit)
{
	double low = -limit, high = limit;
	for (int i = 0; i < 48; i++) {
		const double middle = (low + high) / 2;
		(RampRise(length, before, middle, after) < rise ? low : high) = middle;
	}
	const double middle = (low + high) / 2;
	if (std::abs(RampRise(length, before, middle, after) - rise) > 1e-6 || RampCurves(before, middle, after) > length) return {};
	return middle;
}

static void EvaluateRamp(double u, double length, double before, double middle, double after, double &height, double &grade)
{
	const double curve = Levelling::RADIUS * std::abs(middle - before), last = Levelling::RADIUS * std::abs(after - middle);
	if (u < curve) {
		grade = before + (middle - before) * u / curve;
		height += (before + grade) / 2 * u;
		return;
	}
	height += (before + middle) / 2 * curve + middle * (u - curve);
	grade = middle;
	const double into = u - (length - last);
	if (into <= 0 || last == 0) return;
	grade += (after - middle) * into / last;
	height += (grade - middle) / 2 * into;
}

void Levelling::Evaluate(double station, double &height, double &slope) const
{
	height = this->from_height;
	if (station < this->start) return EvaluateRamp(station - this->from, this->start - this->from, this->from_grade, this->ramp_before, this->grade, height, slope);
	height += RampRise(this->start - this->from, this->from_grade, this->ramp_before, this->grade) + this->grade * (std::min(station, this->end) - this->start);
	slope = this->grade;
	if (station > this->end) EvaluateRamp(station - this->end, this->to - this->end, this->grade, this->ramp_after, this->to_grade, height, slope);
}

bool Levelling::IsSane(double length) const
{
	/* Written so that it is false for NaN. */
	if (!(this->from >= 0 && this->start >= this->from && this->end > this->start && this->to >= this->end && this->to <= length + 1e-6 && std::abs(this->from_height) < 1000)) return false;
	for (double g : {this->from_grade, this->ramp_before, this->grade, this->ramp_after, this->to_grade}) {
		if (!(std::abs(g) < 0.1)) return false;
	}
	return RampCurves(this->from_grade, this->ramp_before, this->grade) <= this->start - this->from + 1e-6 && RampCurves(this->grade, this->ramp_after, this->to_grade) <= this->to - this->end + 1e-6;
}

Alignment::Alignment(std::vector<ControlPoint> points, std::optional<double> start_grade, std::optional<double> end_grade, std::vector<Levelling> levellings) :
	points(std::move(points)), levellings(std::move(levellings))
{
	if (this->points.size() < 2) return;
	for (size_t i = 1; i < this->points.size(); i++) {
		if (Distance(this->points[i - 1].pos, this->points[i].pos) < 1) return;
	}

	this->BuildHorizontal();
	this->BuildVertical(start_grade, end_grade);
	this->BuildDistances();
	this->window_length = this->horizontal_length;
	this->length = this->distances.back();
}

Alignment Alignment::Part(double from, double to) const
{
	Alignment part = *this;
	part.window_start = this->window_start + from;
	part.window_length = to - from;
	part.window_distance = this->WholeDistance(part.window_start);
	part.length = this->WholeDistance(part.window_start + part.window_length) - part.window_distance;
	return part;
}

void Alignment::BuildHorizontal()
{
	const size_t count = this->points.size();
	this->corners.assign(count, {});

	std::vector<double> headings(count - 1);
	std::vector<double> lengths(count - 1);
	for (size_t i = 0; i + 1 < count; i++) {
		const Vec2 d = this->points[i + 1].pos - this->points[i].pos;
		headings[i] = Atan2(d.z, d.x);
		lengths[i] = rf::Length(d);
	}

	for (size_t i = 1; i + 1 < count; i++) {
		Corner &c = this->corners[i];
		c.deflection = WrapAngle(headings[i] - headings[i - 1]);
		if (std::abs(c.deflection) < MIN_DEFLECTION) c.deflection = 0;
		/* A straight between two corners is shared between them. */
		const double before = (i == 1 ? lengths[i - 1] : lengths[i - 1] / 2);
		const double after = (i + 2 == count ? lengths[i] : lengths[i] / 2);
		c.available = std::min(before, after);
		c.tangent_ratio = CornerTangentRatio(c.deflection);
		if (c.deflection == 0) continue;
		c.radius = this->points[i].radius > 0 ? this->points[i].radius : std::min(c.available / c.tangent_ratio, MAX_AUTO_RADIUS);
		c.tangent = c.radius * c.tangent_ratio;
	}

	double station = 0;
	auto add = [&](double length, double k0, double k1, Vec2 origin, double heading) {
		if (length < 1e-9) return;
		this->elements.push_back({station, length, k0, k1, origin, heading});
		station += length;
	};

	for (size_t i = 0; i + 1 < count; i++) {
		const Vec2 dir = FromHeading(headings[i]);
		const double straight = lengths[i] - this->corners[i].tangent - this->corners[i + 1].tangent;
		if (straight < -1e-6) this->overlaps = true;
		add(std::max(0.0, straight), 0, 0, this->points[i].pos + dir * this->corners[i].tangent, headings[i]);

		Corner &c = this->corners[i + 1];
		c.from = station;
		if (c.radius > 0) {
			const double theta = TransitionAngle(c.deflection);
			const double transition = 2 * theta * c.radius;
			const double arc = (std::abs(c.deflection) - 2 * theta) * c.radius;
			const double k = std::copysign(1 / c.radius, c.deflection);
			Vec2 pos = this->points[i + 1].pos - dir * c.tangent;
			double heading = headings[i];
			double ignored;
			const struct { double length, k0, k1; } parts[] = {{transition, 0, k}, {arc, k, k}, {transition, k, 0}};
			for (const auto &[part, k0, k1] : parts) {
				add(part, k0, k1, pos, heading);
				EvaluateElement(this->elements.back(), part, pos, heading, ignored);
			}
		}
		c.to = station;
		c.station = (c.from + c.to) / 2;
	}
	this->horizontal_length = station;
}

void Alignment::BuildVertical(std::optional<double> start_grade, std::optional<double> end_grade)
{
	auto &gp = this->grade_points;
	for (size_t i = 0; i < this->points.size(); i++) {
		gp.push_back({this->corners[i].station, this->points[i].height, 0, static_cast<int>(i)});
	}

	/* Ease into the grade of the track that is being continued. */
	if (start_grade.has_value()) {
		const double at = std::min(30.0, gp[1].station / 3);
		gp.insert(gp.begin() + 1, {at, gp[0].height + *start_grade * at, 0, -1});
	}
	if (end_grade.has_value()) {
		const GradePoint last = gp.back();
		const double at = std::min(30.0, (last.station - gp[gp.size() - 2].station) / 3);
		gp.insert(gp.end() - 1, {last.station - at, last.height - *end_grade * at, 0, -1});
	}

	for (size_t i = 1; i + 1 < gp.size(); i++) {
		const double before = gp[i].station - gp[i - 1].station;
		const double after = gp[i + 1].station - gp[i].station;
		const double change = std::abs((gp[i + 1].height - gp[i].height) / after - (gp[i].height - gp[i - 1].height) / before);
		gp[i].half_length = std::min({change * VERTICAL_RADIUS / 2, i == 1 ? before : before / 2, i + 2 == gp.size() ? after : after / 2});
	}
}

void Alignment::BuildDistances()
{
	const size_t steps = std::max<size_t>(1, static_cast<size_t>(std::ceil(this->horizontal_length)));
	this->table_step = this->horizontal_length / static_cast<double>(steps);
	this->distances.reserve(steps + 1);
	this->distances.push_back(0);
	auto stretch = [this](double station) {
		double height, grade;
		this->EvaluateHeight(station, height, grade);
		return std::sqrt(1 + grade * grade);
	};
	for (size_t i = 0; i < steps; i++) {
		const double a = this->table_step * static_cast<double>(i);
		/* Simpson's rule. */
		const double add = this->table_step / 6 * (stretch(a) + 4 * stretch(a + this->table_step / 2) + stretch(a + this->table_step));
		this->distances.push_back(this->distances.back() + add);
	}
}

void Alignment::EvaluateHeight(double station, double &height, double &grade) const
{
	for (auto l = this->levellings.rbegin(); l != this->levellings.rend(); ++l) {
		if (station >= l->from && station <= l->to) return l->Evaluate(station, height, grade);
	}
	const auto &gp = this->grade_points;
	auto it = std::upper_bound(gp.begin() + 1, gp.end() - 1, station, [](double s, const GradePoint &p) { return s < p.station; });
	const size_t next = static_cast<size_t>(it - gp.begin());
	const GradePoint &a = gp[next - 1];
	const GradePoint &b = gp[next];
	const double g = (b.height - a.height) / (b.station - a.station);

	height = a.height + g * (station - a.station);
	grade = g;

	/* Add the parabola of a nearby vertical curve. */
	if (next >= 2 && station < a.station + a.half_length) {
		const GradePoint &p = gp[next - 2];
		const double change = g - (a.height - p.height) / (a.station - p.station);
		const double rest = a.station + a.half_length - station;
		height += change * rest * rest / (4 * a.half_length);
		grade -= change * rest / (2 * a.half_length);
	} else if (next + 1 < gp.size() && station > b.station - b.half_length) {
		const GradePoint &n = gp[next + 1];
		const double change = (n.height - b.height) / (n.station - b.station) - g;
		const double into = station - (b.station - b.half_length);
		height += change * into * into / (4 * b.half_length);
		grade += change * into / (2 * b.half_length);
	}
}

TrackPose Alignment::AtStation(double station) const
{
	station = this->window_start + std::clamp(station, 0.0, this->window_length);
	auto it = std::upper_bound(this->elements.begin() + 1, this->elements.end(), station, [](double s, const Element &e) { return s < e.start; });
	const Element &e = *(it - 1);

	TrackPose pose;
	Vec2 pos;
	EvaluateElement(e, std::min(station - e.start, e.length), pos, pose.heading, pose.curvature);
	pose.pos.x = pos.x;
	pose.pos.z = pos.z;
	this->EvaluateHeight(station, pose.pos.y, pose.grade);
	return pose;
}

double Alignment::DistanceFromStation(double station) const
{
	return this->WholeDistance(this->window_start + std::clamp(station, 0.0, this->window_length)) - this->window_distance;
}

double Alignment::WholeDistance(double station) const
{
	const double at = station / this->table_step;
	const size_t i = std::min(static_cast<size_t>(at), this->distances.size() - 2);
	return this->distances[i] + (this->distances[i + 1] - this->distances[i]) * (at - static_cast<double>(i));
}

double Alignment::StationFromDistance(double distance) const
{
	distance = this->window_distance + std::clamp(distance, 0.0, this->length);
	auto it = std::upper_bound(this->distances.begin() + 1, this->distances.end() - 1, distance);
	const size_t i = static_cast<size_t>(it - this->distances.begin()) - 1;
	return this->table_step * (static_cast<double>(i) + (distance - this->distances[i]) / (this->distances[i + 1] - this->distances[i])) - this->window_start;
}

double Alignment::TightestRadius() const
{
	double k = 0;
	for (const Element &e : this->elements) k = std::max({k, std::abs(e.k0), std::abs(e.k1)});
	return k == 0 ? std::numeric_limits<double>::infinity() : 1 / k;
}

double Alignment::SteepestGrade() const
{
	/* Vertical curves only blend between the grades at each side, so those are the extremes. */
	double steepest = 0;
	for (size_t i = 1; i < this->grade_points.size(); i++) {
		const GradePoint &a = this->grade_points[i - 1];
		const GradePoint &b = this->grade_points[i];
		steepest = std::max(steepest, std::abs(b.height - a.height) / (b.station - a.station));
	}
	return steepest;
}

} // namespace rf
