// Riverfold: the numbers of most aircraft behind the toys. The models and the rules read the same ones.
#pragma once
#include "plane_kit.h"

namespace rv::art {

enum class Tips : uint8_t { Round, Winglet, Tall, Raked, Tanks };
/** One colour over the skin on both sides, between four corners {x, angle}: below at the front, below at the back, above at the back, above at the front. */
struct Stripe { double x0, a0, x1, a1, x2, a2, x3, a3; const Paint *paint; double bow = 0, curl = 0; }; ///< `bow` bends the ends forward, and `curl` the long edges up.
struct PropRow { double y, ahead, r, length, screw; int piece; bool radial = false; double up = 0; };
struct JetRow { double y, r; int piece; double ahead = 1.4, drop = .8; }; ///< Below the wing, `ahead` of its front edge and `drop` below it, both as parts of r.
struct Liner {
	Plane plane;
	PlaneSize size;
	double wide, tall, z, nose, tail, droop = .30, lift = .62, blunt = .5, square = 2; ///< See Fuselage.
	struct { double x, chord, sweep, kink, kink_chord, tip_chord, z, rise, thick = .12, bend = 1; } wing; ///< x and z of its root. `sweep`: back for each metre out.
	Tips tips = Tips::Round;
	struct { double x, chord, sweep, tip_chord; } fin;                     ///< Up to size.high.
	struct { double x, chord, sweep, half, tip_chord; bool tee = false; } stab;
	struct { double x0, x1, step, wide = .17, high = .23; } windows;        ///< step 0: none.
	const Paint *belly = &air::Silver, *skin = &air::Trim;
	double belly_to = -.55;
	std::vector<Stripe> stripes{};
	std::vector<PropRow> props{};
	std::vector<JetRow> jets{};
	struct { double nose, x, y, scale, nose_scale; int wheels = 2; bool low = true, fixed = false; double sit = 0; } gear; ///< nose 0: it has a tail wheel.
	double door_x = 0, door_z = 0;
	const Paint *engine = &air::Livery;
};

constexpr double ROUND = 3.3, THIN = 6.6; ///< Length of a jet engine for each metre of its radius.
inline double LengthOf(int piece) { return piece == piece::JET_THIN ? THIN : ROUND; }

const std::vector<Liner> &Liners();
const Liner *LinerOf(Plane plane); ///< None for those with a shape of their own.
inline double WingX(const Liner &l, double y) { return l.wing.x - l.wing.sweep * y; }
inline double WingZ(const Liner &l, double y) { return l.wing.z + l.wing.rise * std::pow(y / (l.size.span / 2), l.wing.bend); }
Fuselage BodyOf(const Liner &l);

} // namespace rv::art
