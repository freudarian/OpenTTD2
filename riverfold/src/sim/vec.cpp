/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */


/** @file vec.cpp Functions for angles with the same result on each computer. */

#include "vec.h"

namespace rf {

/** Sine of an angle from -pi/4 to pi/4, from its power series. */
static double SinSmall(double a)
{
	const double q = a * a;
	double sum = 0;
	for (int n = 19; n >= 3; n -= 2) sum = (1 + sum) * -q / (n * (n - 1));
	return a + a * sum;
}

/** Cosine of an angle from -pi/4 to pi/4. */
static double CosSmall(double a)
{
	const double q = a * a;
	double sum = 0;
	for (int n = 20; n >= 2; n -= 2) sum = (1 + sum) * -q / (n * (n - 1));
	return 1 + sum;
}

/** Take out quarter turns. The standard defines remainder() exactly. */
static int Reduce(double &angle)
{
	const double turn = std::remainder(angle, 2 * PI);
	const double quarters = std::floor(turn / (PI / 2) + 0.5);
	angle = turn - quarters * (PI / 2);
	return static_cast<int>(quarters) & 3;
}

double Sin(double angle)
{
	switch (Reduce(angle)) {
		case 0: return SinSmall(angle);
		case 1: return CosSmall(angle);
		case 2: return -SinSmall(angle);
		default: return -CosSmall(angle);
	}
}

double Cos(double angle)
{
	switch (Reduce(angle)) {
		case 0: return CosSmall(angle);
		case 1: return -SinSmall(angle);
		case 2: return -CosSmall(angle);
		default: return SinSmall(angle);
	}
}

/** Arctangent of a number from 0 to 1. */
static double AtanSmall(double t)
{
	/* Halve the angle twice, so that the series is short. */
	for (int i = 0; i < 2; i++) t = t / (1 + std::sqrt(1 + t * t));
	const double q = t * t;
	double sum = 0;
	for (int n = 23; n >= 1; n -= 2) sum = 1.0 / n - q * sum;
	return 4 * t * sum;
}

double Atan2(double y, double x)
{
	const double ax = std::abs(x), ay = std::abs(y);
	if (ax == 0 && ay == 0) return 0;
	double angle = ay <= ax ? AtanSmall(ay / ax) : PI / 2 - AtanSmall(ax / ay);
	if (x < 0) angle = PI - angle;
	return y < 0 ? -angle : angle;
}

} // namespace rf
