/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file vec.h Small vector types. The world is measured in metres: x is east, z is north, y is up. */

#ifndef RIVERFOLD_SIM_VEC_H
#define RIVERFOLD_SIM_VEC_H

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace rf {

constexpr double PI = 3.14159265358979323846;

/*
 * Sine, cosine and arctangent of the simulation. The ones of the system give different last digits on
 * different processors, and then two computers in one game would slowly drift apart. These use only
 * operations that the IEEE 754 standard fixes to the last bit.
 */
double Sin(double angle);
double Cos(double angle);
double Atan2(double y, double x);
inline double Tan(double angle) { return Sin(angle) / Cos(angle); }

/** Position or direction on the map. */
struct Vec2 {
	double x = 0;
	double z = 0;

	constexpr Vec2 operator+(Vec2 o) const { return {x + o.x, z + o.z}; }
	constexpr Vec2 operator-(Vec2 o) const { return {x - o.x, z - o.z}; }
	constexpr Vec2 operator*(double f) const { return {x * f, z * f}; }
	constexpr bool operator==(const Vec2 &) const = default;
};

constexpr double Dot(Vec2 a, Vec2 b) { return a.x * b.x + a.z * b.z; }
constexpr double Cross(Vec2 a, Vec2 b) { return a.x * b.z - a.z * b.x; }
inline double Length(Vec2 a) { return std::sqrt(Dot(a, a)); }
inline double Distance(Vec2 a, Vec2 b) { return Length(a - b); }
inline Vec2 FromHeading(double heading) { return {Cos(heading), Sin(heading)}; }
constexpr Vec2 LeftOf(Vec2 a) { return {-a.z, a.x}; }

/** Wrap an angle to the range [-pi, pi]. */
inline double WrapAngle(double a) { return std::remainder(a, 2 * PI); }

/** Position or direction in the world. */
struct Vec3 {
	double x = 0;
	double y = 0;
	double z = 0;

	constexpr Vec3 operator+(Vec3 o) const { return {x + o.x, y + o.y, z + o.z}; }
	constexpr Vec3 operator-(Vec3 o) const { return {x - o.x, y - o.y, z - o.z}; }
	constexpr Vec3 operator*(double f) const { return {x * f, y * f, z * f}; }
	constexpr Vec2 Flat() const { return {x, z}; }
};

constexpr double Dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline double Length(Vec3 a) { return std::sqrt(Dot(a, a)); }
inline double Distance(Vec3 a, Vec3 b) { return Length(a - b); }

using Money = int64_t; ///< Whole pounds.
using CompanyMask = uint16_t; ///< One bit for each company: bit 0 for company 1, and so on.

} // namespace rf

#endif /* RIVERFOLD_SIM_VEC_H */
