// Riverfold: lengths of a body and its steps, for life.cpp and soft.cpp.
#pragma once
#include "rvart/shape.h"
#include <algorithm>
#include <cmath>

namespace rv::art::walk {

constexpr double THIGH = .42, SHIN = .44, SHOULDER = .53, HAND = .58;
constexpr double SHANK = .375, ANKLE = SHIN - SHANK, BALL = .09, HEEL = -.05; ///< From the knee to the ankle, from there to the ground, and from there to where a foot rolls.
constexpr V3 ELBOW{.012, 0, -.28};                                          ///< From the shoulder.

inline double Soft(double u) { u = std::clamp(u, 0.0, 1.0); return u * u * (3 - 2 * u); }

/**
 * One step after the other. A foot that carries stays where it is, and the knee follows from the hip and that foot, so that no foot slides.
 * Step k lands `step * k` metres from where somebody left, and the last two where they stop. At both ends the feet are ahead of the body, so that they start and stop with their feet together.
 */
struct Steps {
	double whole, step, feet; ///< `feet`: metres gone, as the feet count them.
	Steps(double done, double all, double least) : whole(std::max(.01, all)), step(this->whole / std::max(1.0, std::round(this->whole / least))), feet(done + .4 * this->step * (Soft(done / this->step) + Soft((done - this->whole) / this->step + 1))) {}
	struct Foot { double from, to, stands, swings; }; ///< Metres from the start of its last and its next place. How much of its time on the ground is over, and of its way through the air: 0 to 1.
	Foot Of(int i) const ///< 0 the left one, 1 the right one.
	{
		const double u = this->feet / this->step + .2, k = 2 * std::floor((u - i) / 2) + i, since = u - k;
		auto place = [&](double n) { return std::clamp(n * this->step, 0.0, this->whole); };
		return {place(k), place(k + 2), std::clamp(since / 1.2, 0.0, 1.0), std::clamp((since - 1.2) / .8, 0.0, 1.0)};
	}
};

} // namespace rv::art::walk
