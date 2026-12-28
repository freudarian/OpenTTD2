// Riverfold: rare events that do some damage. Only with the setting Disasters. See Docs/scenarios.md.
#pragma once
#include "rv/archive.h"
#include "rv/math.h"

namespace rv {

/** New ones only at the end. */
enum class DisasterKind : uint8_t {
	Airship,   ///< Loses its gas, comes down outside a town and burns some trees.
	Visitors,  ///< Lights in the sky. They follow a truck, which stops for a while, or they land on a track and stay there for two months.
	Raid,      ///< Two aeroplanes without marks. A factory burns and has to be built again.
	CaveIn,    ///< The ground beside a mine sinks. The mine stands still, and makes less after it.
	Submarine, ///< Comes up, looks around and dives again. Nothing else.
	COUNT
};
struct Disaster {
	enum class Phase : uint8_t {
		Comes,     ///< Flies in, rises out of the water, or the ground trembles.
		Follows,   ///< Visitors above a truck.
		Falls,     ///< The airship.
		Stays,     ///< Burns, stands on the track, drops bombs, smokes, or looks around.
		Leaves,
		COUNT
	};
	uint32_t id = 0;
	DisasterKind kind = DisasterKind::Airship;
	Phase phase = Phase::Comes;
	int64_t begun = 0;                 ///< Tick of this phase.
	int32_t length = 1;                ///< Ticks of this phase.
	Vec3 from, to;                     ///< Its way in this phase.
	uint32_t target = 0;               ///< An industry, a road vehicle, or the row of the closed track.
	uint32_t seed = 0;                 ///< For the picture.
	/** Its place now. @param part Of the step that has begun, from 0 to 1, for the picture. */
	Vec3 Where(int64_t tick, double part = 0) const;
	double Part(int64_t tick, double part = 0) const { return std::clamp((double(tick - this->begun) + part) / this->length, 0.0, 1.0); } ///< Of the phase.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.id, s.kind, s.phase, s.begun, s.length, s.from.x, s.from.y, s.from.z, s.to.x, s.to.y, s.to.z, s.target, s.seed); }
};
struct Disasters {
	std::map<uint32_t, Disaster> now;
	uint32_t next = 1;
	int32_t quiet = 0;                 ///< Months since the last one.
	Random random;
	bool Healthy() const { for (auto &[id, d] : this->now) if (!id || id >= this->next || d.id != id || d.length < 1) return false; return true; }
	template <class S, class A> static void Fields(S &s, A &a) { a(s.now, s.next, s.quiet, s.random.state); }
};
bool InTime(DisasterKind kind, int32_t year);

} // namespace rv
