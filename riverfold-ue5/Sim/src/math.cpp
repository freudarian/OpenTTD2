// Riverfold: sine and its family, the same to the last bit on every computer.
#include "rv/math.h"

namespace rv {

/** Sine and cosine of an angle within an eighth of a turn. */
static double SinPart(double r)
{
	double q = r * r;
	return r * (1 + q * (-1.0 / 6 + q * (1.0 / 120 + q * (-1.0 / 5040 + q * (1.0 / 362880 + q * (-1.0 / 39916800 + q * (1.0 / 6227020800.0 - q / 1307674368000.0)))))));
}
static double CosPart(double r)
{
	double q = r * r;
	return 1 + q * (-0.5 + q * (1.0 / 24 + q * (-1.0 / 720 + q * (1.0 / 40320 + q * (-1.0 / 3628800 + q * (1.0 / 479001600 - q / 87178291200.0))))));
}

/** Takes away whole quarter turns. A quarter is split in two numbers, so that taking away many of them stays exact. */
static double Quarter(double x, int &quarter)
{
	constexpr double HIGH = 1.57079632673412561417, LOW = 6.07710050650619224932e-11;
	double n = std::floor(x / (PI / 2) + 0.5);
	quarter = int(int64_t(n) & 3);
	return (x - n * HIGH) - n * LOW;
}

double Sin(double x)
{
	int q;
	double r = Quarter(x, q), v = (q & 1) ? CosPart(r) : SinPart(r);
	return (q & 2) ? -v : v;
}

double Cos(double x)
{
	int q;
	double r = Quarter(x, q), v = (q & 1) ? SinPart(r) : CosPart(r);
	return (q == 1 || q == 2) ? -v : v;
}

double Tan(double x) { double c = Cos(x); return Sin(x) / c; }

double Atan2(double y, double x)
{
	double ax = std::abs(x), ay = std::abs(y);
	if (ax == 0 && ay == 0) return 0;
	/* Halve the angle twice, so that the series ends soon. */
	double t = std::min(ax, ay) / std::max(ax, ay);
	t = t / (1 + std::sqrt(1 + t * t));
	t = t / (1 + std::sqrt(1 + t * t));
	double q = t * t, sum = 0;
	for (int k = 25; k >= 1; k -= 2) sum = 1.0 / k - q * sum;
	double angle = 4 * t * sum;
	if (ay > ax) angle = PI / 2 - angle;
	if (x < 0) angle = PI - angle;
	return y < 0 ? -angle : angle;
}

double Acos(double x) { x = std::clamp(x, -1.0, 1.0); return Atan2(std::sqrt((1 - x) * (1 + x)), x); }

double Exp(double x)
{
	constexpr double LN2 = 0.69314718055994530942;
	if (x < -700) return 0;
	x = std::min(x, 700.0);
	double n = std::floor(x / LN2 + 0.5), r = x - n * LN2, sum = 1;
	for (int k = 14; k >= 1; k--) sum = 1 + r / k * sum;
	return std::ldexp(sum, int(n));
}

} // namespace rv
