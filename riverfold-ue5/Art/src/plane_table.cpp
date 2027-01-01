// Riverfold: rules for the aircraft behind the toys, from the Sparrow to the Snowy owl.
#include "plane_liner.h"
#include <algorithm>

namespace rv::art {

double Fuselage::Size(double x, double &shift) const
{
	double f = 1;
	shift = 0;
	const double t = (this->length / 2 - x) / this->nose, u = (x + this->length / 2) / this->tail;
	if (t < 1) { const double n = std::pow(std::max(0.0, 1 - std::pow(1 - std::max(0.0, t), 2)), this->blunt); shift -= (1 - n) * this->droop * this->tall; f = n; }
	if (u < 1) { const double n = this->end + (1 - this->end) * std::pow(std::sin(Pi / 2 * std::max(0.0, u)), .95); shift += (1 - n) * this->lift * this->tall; f = std::min(f, n); }
	return this->waist > 0 ? f * (1 - this->waist * std::exp(-std::pow((x - this->waist_x) / (this->length * .13), 2))) : f;
}
V3 Fuselage::P(double x, double a) const
{
	double shift;
	const double f = this->Size(x, shift), full = this->square == 2 ? 1 : std::pow(std::pow(std::abs(std::cos(a)), this->square) + std::pow(std::abs(std::sin(a)), this->square), -1 / this->square), q = std::sin(a) * full, c = std::cos(a) * full;
	double up = 1;
	if (this->hump > 0 && q > 0) {
		/* It begins right behind the nose, and gets lower slowly behind. */
		const double in = std::clamp((this->hump1 - x) / 5.0, 0.0, 1.0), back = std::clamp((x - this->hump0) / 11.0, 0.0, 1.0);
		up += this->hump * (in * in * (3 - 2 * in)) * (back * back * (3 - 2 * back));
	}
	return {x, this->wide * f * c * (up > 1 ? 1 - .10 * (up - 1) * q : 1), this->z + shift + this->tall * f * q * up};
}
double Fuselage::AngleAt(double x, double height) const
{
	double low = -Pi / 2, high = Pi / 2;
	for (int i = 0; i < 40; i++) { const double m = (low + high) / 2; (this->P(x, m).z < height ? low : high) = m; }
	return (low + high) / 2;
}

const std::vector<Liner> &Liners()
{
	const int three = piece::PROP_THREE, four = piece::PROP_FOUR, six = piece::PROP_SIX, eight = piece::PROP_EIGHT, big = piece::JET_ROUND, thin = piece::JET_THIN, teeth = piece::JET_TEETH;
	static const Paint *L = &air::Livery, *T = &air::Trim, *S = &air::Silver, *D = &air::Black;
	static const std::vector<Liner> all = {
		{.plane = Plane::Starling, .size = {19.7, 29, 5.2}, .wide = 1.2, .tall = 1.28, .z = 2.45, .nose = 3.0, .tail = 10.2, .lift = .45, .blunt = .46,
			.wing = {3.5, 4.5, .10, 3.6, 4.2, 1.4, 1.62, 1.25, .15}, .fin = {-5.4, 3.7, .75, 1.5}, .stab = {-6.9, 2.6, .28, 4.1, 1.0}, .windows = {-4.6, 4.2, 1.15, .30, .24}, .skin = S,
			.stripes = {{8.4, -.12, -3, -.10, -3, .10, 8.4, .02, L}, {-3, -.10, -9.0, .45, -9.0, .80, -3, .10, L, 0, -.1}, {7.2, .95, -6.0, .95, -6.0, 1.5708, 7.2, 1.5708, T}},
			.props = {{2.95, 1.9, .74, 4.4, 1.75, three, true, .30}}, .gear = {0, 2.7, 2.95, .95, .7, 2, false, false, .12}, .door_x = -5.3, .door_z = 1.75, .engine = S},
		{.plane = Plane::Crane, .size = {28.6, 35.8, 8.4}, .wide = 1.58, .tall = 1.62, .z = 3.35, .nose = 4.0, .tail = 13, .lift = .42, .blunt = .48,
			.wing = {5.6, 6.0, .09, 5.0, 5.3, 1.6, 2.3, 1.9, .14}, .fin = {-8.6, 4.6, .66, 2.0}, .stab = {-9.9, 3.3, .22, 6.0, 1.5}, .windows = {-7.4, 8.4, 1.22, .24, .25}, .belly = S, .belly_to = -.10,
			.stripes = {{13.3, -.34, 9.0, -.10, 9.0, .52, 13.3, -.12, L}, {9.0, -.10, -11.5, .10, -11.5, .62, 9.0, .52, L}},
			.props = {{4.7, 1.8, .80, 5.2, 1.95, three, true, .25}, {9.3, 1.7, .78, 4.6, 1.95, three, true, .22}}, .gear = {10.6, 1.9, 4.7, 1.12, 1.0, 2, false}, .door_x = -9.0, .door_z = 2.75, .engine = S},
		{.plane = Plane::Lark, .size = {26.1, 28.6, 8.2}, .wide = 1.6, .tall = 1.62, .z = 3.2, .nose = 4.4, .tail = 11, .lift = .48, .blunt = .55,
			.wing = {4.0, 5.0, .10, 3.9, 4.5, 1.5, 2.15, 1.5, .13}, .fin = {-7.4, 4.8, .55, 2.1}, .stab = {-8.9, 2.9, .22, 5.2, 1.4}, .windows = {-6.0, 7.2, 1.62, .30, .46}, .belly = S, .belly_to = -.22,
			.stripes = {{12.2, -.16, -11.4, -.16, -12.2, .0, 12.2, -.02, L}, {10.4, .66, -11.8, .66, -12.1, .80, 10.4, .78, L}},
			.props = {{3.9, 2.9, .44, 6.2, 1.5, four, false, .28}, {7.5, 2.7, .42, 5.6, 1.5, four, false, .26}}, .gear = {9.4, 1.2, 3.9, 1.05, 1.0, 2, false}, .door_x = 8.9, .door_z = 2.6, .engine = T},
		{.plane = Plane::Jackdaw, .size = {14.8, 13.4, 4.0}, .wide = .84, .tall = .88, .z = 1.62, .nose = 4.2, .tail = 5.6, .droop = .5, .lift = .5, .blunt = .68,
			.wing = {.9, 2.9, .14, 2.0, 2.5, 1.5, .98, .32, .10}, .tips = Tips::Tanks, .fin = {-3.5, 3.0, .62, 1.5}, .stab = {-5.3, 1.5, .34, 2.15, .9, true}, .windows = {1.5, 2.9, 1.0, .27, .22}, .belly = T,
			.stripes = {{6.8, -.25, -1.0, -.20, -1.0, .06, 6.8, -.14, L}, {-1.0, -.20, -6.6, .35, -6.6, 1.0, -1.0, .06, L, 0, -.12}, {6.6, -.40, -1.0, -.38, -1.0, -.30, 6.6, -.33, S}},
			.gear = {4.5, -.9, 1.25, .56, .48, 2, true}, .door_x = 4.0, .door_z = 1.05},
		{.plane = Plane::Plover, .size = {15.8, 19.8, 5.9}, .wide = .92, .tall = 1.02, .z = 2.0, .nose = 4.4, .tail = 6.6, .droop = .55, .lift = .62, .blunt = .85, .square = 2.7,
			.wing = {1.7, 2.1, 0, 4.0, 2.1, 1.9, 3.12, .18, .14}, .fin = {-4.9, 2.7, .50, 1.5}, .stab = {-5.9, 1.6, .02, 3.3, 1.4}, .windows = {-2.6, 3.0, .95, .27, .25}, .belly = L, .belly_to = .0,
			.stripes = {{-2.6, .0, -7.6, .0, -7.6, 1.5708, -5.0, 1.5708, L}, {-1.7, .0, -2.6, .0, -5.0, 1.5708, -4.1, 1.5708, D}},
			.props = {{2.95, 1.55, .36, 3.3, 1.28, three, false, -.16}}, .gear = {5.2, -.5, 1.55, .66, .62, 2, false, true}, .door_x = -3.5, .door_z = 1.15},
		{.plane = Plane::Sandpiper, .size = {30.5, 28.4, 11.3}, .wide = 1.88, .tall = 1.98, .z = 3.62, .nose = 4.3, .tail = 11.8,
			.wing = {5.4, 7.8, .56, 4.4, 4.7, 1.6, 2.4, 1.35}, .fin = {-7.6, 6.2, .78, 2.3}, .stab = {-9.8, 3.7, .56, 5.5, 1.3}, .windows = {-7.0, 9.2, .80}, .belly = S, .belly_to = -.30,
			.stripes = {{13.9, -.18, -6, -.10, -6, .14, 13.9, -.06, L}, {-6, -.10, -13.6, .55, -13.6, 1.5708, -6, .14, L, 0, -.25}, {13.9, .0, -4.6, .48, -4.6, .62, 13.9, .06, L, 0, .10}, {-4.6, .48, -9.6, 1.25, -8.8, 1.5708, -4.6, .62, L}},
			.jets = {{4.5, .62, thin, 2.3, 1.15}}, .gear = {9.9, -.9, 2.6, 1.28, 1.15}, .door_x = 10.5, .door_z = 3.05, .engine = S},
		{.plane = Plane::Bustard, .size = {55.5, 47.4, 17.7}, .wide = 2.98, .tall = 3.0, .z = 5.65, .nose = 7.0, .tail = 18.5, .lift = .5,
			.wing = {12.2, 15.5, .66, 7.8, 9.0, 3.0, 3.75, 2.3}, .fin = {-15.6, 9.2, .78, 4.0}, .stab = {-17.6, 6.6, .56, 10.4, 2.6}, .windows = {-15.2, 18.6, .84, .18, .25}, .belly = L, .belly_to = -.02,
			.stripes = {{26, .06, -17, .06, -17, .14, 26, .12, L}, {-17, -.02, -26.5, -.02, -26.5, 1.5708, -21, 1.5708, L, 1.2}},
			.jets = {{8.3, 1.45, big}}, .gear = {19.6, -1.6, 4.5, 1.92, 1.75, 4}, .door_x = 19.8, .door_z = 5.0, .engine = T},
		{.plane = Plane::Siskin, .size = {27.2, 27.1, 7.7}, .wide = 1.42, .tall = 1.42, .z = 2.42, .nose = 4.0, .tail = 10.6, .lift = .72,
			.wing = {2.0, 2.75, .0, 4.2, 2.75, 1.5, 3.98, .05, .15}, .fin = {-7.4, 5.0, .78, 2.4}, .stab = {-10.9, 1.9, .16, 3.6, 1.2, true}, .windows = {-6.6, 9.0, .82, .18, .24}, .belly = T,
			.stripes = {{-3.4, -1.5707, -11.5, -1.5707, -12.5, 1.5708, -8.6, 1.5708, L, 1.3}, {-2.0, -1.5707, -2.8, -1.5707, -8.0, 1.5708, -7.2, 1.5708, L, 1.3}, {-.9, -1.5707, -1.3, -1.5707, -6.5, 1.5708, -6.1, 1.5708, L, 1.3}},
			.props = {{4.0, 2.3, .50, 5.0, 1.95, six, false, -.18}}, .gear = {10.2, -.5, 2.0, .80, .76, 2, false}, .door_x = -8.7, .door_z = 1.75},
		{.plane = Plane::Partridge, .size = {27.2, 27.1, 7.7}, .wide = 1.42, .tall = 1.42, .z = 2.42, .nose = 4.0, .tail = 10.6, .lift = .72,
			.wing = {2.0, 2.75, .0, 4.2, 2.75, 1.5, 3.98, .05, .15}, .fin = {-7.4, 5.0, .78, 2.4}, .stab = {-10.9, 1.9, .16, 3.6, 1.2, true}, .windows = {0, 0, 0}, .belly = L, .belly_to = -.38,
			.stripes = {{-5.6, -.38, -12.5, -.38, -12.5, 1.5708, -8.4, 1.5708, L, .8}, {-4.5, -.38, -5.2, -.38, -8.0, 1.5708, -7.3, 1.5708, L, .8}, {1.6, .02, -1.2, .02, -2.0, .60, 1.0, .60, L}, {-1.8, .02, -4.2, .02, -5.0, .56, -2.6, .56, L}},
			.props = {{4.0, 2.3, .50, 5.0, 1.95, six, false, -.18}}, .gear = {10.2, -.5, 2.0, .80, .76, 2, false}, .door_x = -8.7, .door_z = 1.75},
		{.plane = Plane::Martlet, .size = {26.8, 21.2, 6.2}, .wide = 1.32, .tall = 1.34, .z = 2.34, .nose = 4.4, .tail = 9.2, .droop = .42, .lift = .55, .blunt = .58,
			.wing = {2.4, 5.6, .56, 3.0, 3.2, 1.2, 1.52, .85, .11}, .tips = Tips::Winglet, .fin = {-7.4, 4.4, .78, 2.3}, .stab = {-10.1, 2.1, .46, 3.1, 1.0, true}, .windows = {-4.4, 7.4, .78, .16, .20}, .belly = T,
			.stripes = {{11.0, -1.5707, -10.5, -1.5707, -12.6, .9, 11.0, -1.2, L, 0, .0}, {-8.0, .05, -12.6, .05, -12.6, 1.5708, -10.6, 1.5708, L}},
			.gear = {9.4, -2.1, 1.75, .82, .78}, .door_x = 9.2, .door_z = 1.95},
		{.plane = Plane::Toucan, .size = {54.9, 47.6, 15.9}, .wide = 2.5, .tall = 2.68, .z = 5.25, .nose = 6.6, .tail = 18,
			.wing = {12.4, 13.4, .60, 7.4, 7.8, 2.6, 3.7, 2.2}, .fin = {-15.2, 8.8, .80, 3.5}, .stab = {-18.2, 6.0, .58, 9.2, 2.2}, .windows = {0, 0, 0}, .belly = T, .belly_to = -.9,
			.stripes = {{22.0, .30, -10, .30, -14, 1.5708, 22.0, 1.5708, L}, {-10, .30, -13.0, -1.5707, -26.0, -1.5707, -26.0, .30, L}, {-10, .30, -26, .30, -26, 1.5708, -14, 1.5708, L}},
			.jets = {{7.7, 1.38, big}}, .gear = {18.9, -1.6, 4.4, 1.88, 1.68, 4}, .door_x = 21.4, .door_z = 4.7, .engine = T},
		{.plane = Plane::Condor, .size = {63.7, 60, 18.5}, .wide = 3.1, .tall = 3.1, .z = 5.85, .nose = 8.0, .tail = 20.5, .lift = .55,
			.wing = {14.0, 16.0, .64, 9.4, 9.4, 2.4, 3.9, 3.2}, .tips = Tips::Raked, .fin = {-18.4, 10.0, .80, 4.0}, .stab = {-20.6, 7.4, .60, 10.9, 2.5}, .windows = {0, 0, 0}, .belly = S, .belly_to = -.62,
			.stripes = {{-6, -.62, -31, .2, -31, 1.5708, -22, 1.5708, L, -4.5}, {29.6, -.62, -6, -.62, -12.2, -.12, 29.6, -.46, L}},
			.jets = {{9.6, 1.85, big}}, .gear = {22.8, -2.0, 5.2, 2.05, 1.85, 6}, .door_x = 23.0, .door_z = 5.15},
		{.plane = Plane::Merlin, .size = {36.3, 28.7, 10.6}, .wide = 1.52, .tall = 1.68, .z = 3.15, .nose = 4.6, .tail = 11.5, .droop = .38, .lift = .55, .blunt = .55,
			.wing = {6.4, 7.0, .54, 4.4, 4.3, 1.4, 2.1, 1.45}, .tips = Tips::Winglet, .fin = {-11.2, 5.9, .76, 2.3}, .stab = {-13.4, 3.5, .58, 5.5, 1.3}, .windows = {-10.0, 11.4, .80, .18, .25}, .belly = L, .skin = L, .belly_to = -.30,
			.stripes = {{-9.0, -.30, -17.5, .25, -17.5, 1.5708, -14.0, 1.5708, T, -2.0}, {16.4, -.26, -9.0, -.30, -10.6, -.16, 16.4, -.20, T}},
			.jets = {{4.5, .92, big}}, .gear = {13.0, -.9, 2.5, 1.16, 1.08}, .door_x = 12.9, .door_z = 2.65, .engine = T},
		{.plane = Plane::Tern, .size = {57, 60, 17}, .wide = 2.88, .tall = 2.96, .z = 5.55, .nose = 9.5, .tail = 20, .droop = .52, .lift = .55, .blunt = .62,
			.wing = {12.2, 14.0, .68, 8.6, 8.2, 2.0, 3.65, 5.4, .11, 1.7}, .tips = Tips::Raked, .fin = {-16.6, 8.8, .84, 3.2}, .stab = {-18.8, 6.6, .62, 9.8, 2.0}, .windows = {-15.0, 17.6, .98, .24, .36}, .belly = T, .belly_to = -.62,
			.stripes = {{27.6, -1.5707, 4, -1.5707, 4, -.50, 27.6, -1.0, L}, {4, -1.5707, -27, -1.5707, -27, 1.5708, 4, -.50, L, 0, -.42}},
			.jets = {{9.4, 1.72, teeth}}, .gear = {19.8, -2.0, 4.8, 1.95, 1.75, 4}, .door_x = 18.9, .door_z = 4.85},
		{.plane = Plane::Nightingale, .size = {37.6, 35.8, 11.8}, .wide = 1.96, .tall = 2.04, .z = 3.9, .nose = 4.8, .tail = 12.6, .droop = .34, .blunt = .52,
			.wing = {7.6, 9.2, .60, 5.6, 5.1, 1.8, 2.6, 1.6}, .tips = Tips::Tall, .fin = {-10.8, 6.8, .82, 2.4}, .stab = {-13.8, 4.0, .56, 6.3, 1.5}, .windows = {-9.6, 11.4, .80}, .belly = T, .belly_to = -.62,
			.stripes = {{9.0, -1.5707, -14.0, -1.5707, -17.6, .3, -4.0, -.34, L}, {-4.0, -.34, -17.6, .3, -17.8, 1.5708, -12.6, 1.5708, L, -1.2}, {-1.9, -.34, -3.1, -.34, -11.9, 1.5708, -11.0, 1.5708, L, -1.2}},
			.jets = {{5.7, 1.32, big}}, .gear = {13.0, -.9, 2.9, 1.42, 1.25}, .door_x = 13.1, .door_z = 3.25},
		{.plane = Plane::Goldcrest, .size = {23, 30, 7.2}, .wide = 1.28, .tall = 1.30, .z = 2.2, .nose = 4.4, .tail = 9.2, .droop = .5, .lift = .68, .blunt = .66,
			.wing = {1.7, 2.35, .0, 4.0, 2.35, 1.0, 3.66, .3, .14}, .tips = Tips::Winglet, .fin = {-6.2, 4.2, .70, 2.0}, .stab = {-9.2, 1.7, .16, 3.5, 1.0, true}, .windows = {-3.8, 6.2, 1.02, .28, .30}, .belly = L, .belly_to = -.06,
			.stripes = {{-5.0, -.06, -10.8, -.06, -10.8, 1.5708, -7.4, 1.5708, L, .6}},
			.props = {{3.7, 1.55, .32, 2.9, 1.42, six, false, -.14}, {7.0, 1.5, .30, 2.6, 1.42, six, false, -.14}}, .gear = {8.0, -.6, 1.85, .74, .70, 2, false}, .door_x = 7.7, .door_z = 1.6},
		{.plane = Plane::Kingfisher, .size = {35, 35, 11.2}, .wide = 1.86, .tall = 1.92, .z = 3.1, .nose = 5.6, .tail = 12.4, .droop = .46, .lift = .66, .blunt = .60,
			.wing = {2.6, 4.1, .08, 5.0, 3.9, 1.6, 5.1, .1, .14}, .tips = Tips::Winglet, .fin = {-9.6, 6.8, .74, 3.1}, .stab = {-14.0, 2.8, .30, 5.2, 1.5, true}, .windows = {3.2, 11.2, .80, .18, .25}, .belly = T,
			.stripes = {{2.6, -1.5707, -14.0, -1.5707, -16.5, 1.5708, -3.4, 1.5708, L, 2.4}, {3.7, -1.5707, 3.2, -1.5707, -2.8, 1.5708, -2.2, 1.5708, L, 2.4}},
			.props = {{4.5, 2.1, .44, 4.6, 1.62, eight, false, -.20}, {8.1, 2.0, .42, 4.2, 1.62, eight, false, -.20}, {11.7, 1.9, .40, 3.8, 1.62, eight, false, -.18}}, .gear = {12.4, -1.0, 2.5, 1.0, .98, 2, false}, .door_x = 12.5, .door_z = 2.35},
		{.plane = Plane::Dove, .size = {21, 28, 7.2}, .wide = 1.34, .tall = 1.36, .z = 2.25, .nose = 4.2, .tail = 7.4, .droop = .30, .lift = .80, .blunt = .52, .square = 2.8,
			.wing = {1.6, 2.6, .08, 4.2, 2.5, 1.1, 3.72, .45, .14}, .tips = Tips::Winglet, .fin = {0, 0, 0, 0}, .stab = {0, 0, 0, 0, 0}, .windows = {0, 0, 0}, .belly = T,
			.stripes = {{6.1, -1.5707, -6.0, -1.5707, -9.4, .1, 6.1, -.85, L}, {-5.4, .1, -9.6, .1, -9.6, 1.5708, -7.2, 1.5708, L}},
			.gear = {7.2, -.9, 1.9, .78, .70, 2, false}, .door_x = 5.0, .door_z = 1.1},
	};
	return all;
}

const Liner *LinerOf(Plane plane)
{
	if (plane == Plane::Marabou) plane = Plane::Condor; // The same aircraft without windows.
	for (const Liner &l : Liners()) if (l.plane == plane) return &l;
	return nullptr;
}
Fuselage BodyOf(const Liner &l)
{
	Fuselage f; f.length = l.size.length; f.wide = l.wide; f.tall = l.tall; f.z = l.z; f.nose = l.nose; f.tail = l.tail; f.droop = l.droop; f.lift = l.lift; f.blunt = l.blunt; f.square = l.square; f.end = .07;
	return f;
}

void PlanNew(std::vector<PlanePlan> &all)
{
	auto at = [&](Plane b) -> PlanePlan & { return all[static_cast<size_t>(b)]; };
	for (Plane plane = Plane::Sparrow; plane < Plane::End; plane = static_cast<Plane>(static_cast<int>(plane) + 1)) {
		const Liner *l = LinerOf(plane);
		if (!l) continue;
		PlanePlan &p = at(plane);
		const Fuselage f = BodyOf(*l);
		const double half = l->size.span / 2, L = l->size.length;
		p.size = l->size;
		for (const PropRow &q : l->props) for (double k : {1.0, -1.0}) p.screws.push_back({{WingX(*l, q.y) + q.ahead, k * q.y, WingZ(*l, q.y) + q.up}, q.screw, q.piece, k > 0});
		for (const JetRow &q : l->jets) for (double k : {1.0, -1.0}) { p.jets.push_back({{WingX(*l, q.y) + q.ahead * q.r, k * q.y, WingZ(*l, q.y) - q.drop * q.r}, q.r, LengthOf(q.piece) * q.r}); p.engine = q.piece; }
		if (l->gear.nose > 0) p.legs.push_back({l->gear.nose, 0, l->gear.nose_scale, 2});
		for (double k : {1.0, -1.0}) p.legs.push_back({l->gear.x, k * l->gear.y, l->gear.scale, l->gear.wheels});
		p.low = l->gear.low; p.fixed = l->gear.fixed; p.sit = l->gear.sit;
		p.tip = {WingX(*l, half - .2) - l->wing.tip_chord * .35, half - .2, WingZ(*l, half) + .06}; if (l->tips == Tips::Raked) p.tip.y = half * .90, p.tip.x = WingX(*l, half * .9) + .05, p.tip.z = WingZ(*l, half * .9);
		p.tail = {-L / 2 + .15, 0, f.P(-L / 2 + .15, 0).z};
		p.door = {l->door_x, f.P(l->door_x, f.AngleAt(l->door_x, l->door_z)).y, l->door_z};
		p.beacon = f.P(0, Pi / 2).z + (l->wing.z > l->z ? std::max(.0, l->wing.z - .12 + std::max(.32, l->tall * .30) - f.P(0, Pi / 2).z) : 0);
	}
	{ PlanePlan &p = at(Plane::Jackdaw); p.jets = {{{-3.3, 1.28, 2.18}, .44, .44 * ROUND}, {{-3.3, -1.28, 2.18}, .44, .44 * ROUND}}; p.engine = piece::JET_ROUND; }
	{ PlanePlan &p = at(Plane::Martlet); p.jets = {{{-5.2, 2.12, 3.02}, .72, .72 * ROUND}, {{-5.2, -2.12, 3.02}, .72, .72 * ROUND}}; p.engine = piece::JET_ROUND; }
	at(Plane::Bustard).jets.push_back({{-16.8, 0, 10.35}, 1.40, 9.8});
	for (double k : {1.0, -1.0}) at(Plane::Dove).screws.push_back({{-2.42, k * 3.5, 3.84}, 1.62, piece::PROP_SIX, k > 0});
	{ PlanePlan &p = at(Plane::Sparrow); p.size = {10.1, 13.5, 3.7}; p.screws = {{{4.84, 0, 1.95}, 1.42, piece::PROP_TWO, false}}; p.legs = {{2.4, 1.15, .78, 2}, {2.4, -1.15, .78, 2}}; p.fixed = true; p.sit = .13; p.tip = {2.0, 6.6, 3.5}; p.tail = {-4.7, 0, 2.2}; p.door = {1.6, .62, 1.55}; p.beacon = 2.8; }
	{ PlanePlan &p = at(Plane::Pelican); p.size = {20.8, 32.9, 6.6}; p.screws = {{{4.65, 4.2, 4.57}, 2.05, piece::PROP_THREE, true}, {{4.65, -4.2, 4.57}, 2.05, piece::PROP_THREE, false}}; p.legs = {{2.5, 3.6, 1.1, 2}, {2.5, -3.6, 1.1, 2}}; p.fixed = true; p.sit = .09; p.tip = {1.3, 16.2, 5.0}; p.tail = {-10.2, 0, 3.6}; p.door = {-6.2, 1.5, 1.65}; p.beacon = 5.1; }
	{ PlanePlan &p = at(Plane::Mayfly); p.size = {18, 19, 5.5}; p.fixed = true; p.legs = {{1.1, 2.15, .66, 2}, {1.1, -2.15, .66, 2}}; p.rotor = {1.3, 0, 4.9}; p.rotor_r = 9.4; p.blades = piece::ROTOR_FIVE; p.tip = {1.1, 2.6, 1.3}; p.tail = {-7.85, 0, 4.75}; p.door = {5.5, 1.1, 1.75}; p.beacon = 4.35; }
	{ PlanePlan &p = at(Plane::Hawkmoth); p.size = {16.7, 13.8, 5}; p.legs = {{5.6, 0, .48, 2}, {.4, 1.12, .56, 2}, {.4, -1.12, .56, 2}}; p.rotor = {1.55, 0, 4.46}; p.rotor_r = 6.8; p.blades = piece::ROTOR_FIVE; p.tip = {.6, 1.42, 1.35}; p.tail = {-7.6, 0, 4.25}; p.door = {3.9, 1.1, 1.1}; p.beacon = 3.65; }
	{ PlanePlan &p = at(Plane::Hummingbird); p.size = {18, 23.6, 6.2}; p.legs = {{5.4, 0, .60, 2}, {-.9, 1.3, .64, 2}, {-.9, -1.3, .64, 2}}; p.screws = {{{.75, 7.55, 3.55}, 4.15, piece::PROP_THREE, true}, {{.75, -7.55, 3.55}, 4.15, piece::PROP_THREE, false}}; p.tilt = 2.0; p.tip = {1.45, 7.0, 3.62}; p.tail = {-8.5, 0, 3.0}; p.door = {4.8, 1.1, 1.2}; p.beacon = 3.6; }
	{ PlanePlan &p = at(Plane::Falcon); p.size = {61, 32, 11}; p.legs = {{13.5, 0, 1.45, 2}, {-6.6, 3.4, 1.55, 4}, {-6.6, -3.4, 1.55, 4}}; for (double k : {1.0, -1.0}) { p.jets.push_back({{-5.6, k * 4.9, 2.55}, .82, .82 * THIN}); p.jets.push_back({{-9.6, k * 8.4, 2.80}, .82, .82 * THIN}); } p.engine = piece::JET_THIN; p.tip = {-15.6, 15.5, 4.8}; p.tail = {-30.2, 0, 5.2}; p.door = {15.0, 1.4, 4.25}; p.beacon = 6.4; }
	{ PlanePlan &p = at(Plane::SnowyOwl); p.size = {42, 60, 14}; p.legs = {{13.6, 0, 1.75, 2}, {-4.2, 4.6, 1.85, 4}, {-4.2, -4.6, 1.85, 4}}; for (double k : {1.0, -1.0}) p.jets.push_back({{-9.4, k * 4.2, 8.9}, 1.55, 1.55 * ROUND}); p.engine = piece::JET_ROUND; p.tip = {-13.2, 28.6, 7.3}; p.tail = {-18.3, 0, 5.1}; p.door = {14.2, 5.35, 4.7}; p.beacon = 8.5; }
}

} // namespace rv::art
