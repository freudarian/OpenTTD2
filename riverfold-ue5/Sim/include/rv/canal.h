// Riverfold: locks at work. Ships ask, wait, sail in, and go up or down with the water. See Docs/canals.md.
#pragma once
#include "rv/network.h"
#include <map>

namespace rv {

/** What a ship is doing at a lock. It tells this in every step, from the moment when it waits until it is out. */
enum class AtLock : uint8_t {
	Wait,     ///< Before the gate. It may sail in when the answer is yes.
	Enter,    ///< Sailing in. The gate behind it stays open.
	Inside,   ///< It lies still between the gates. It may sail out when the answer is yes.
	Leave,    ///< Sailing out. After this it says nothing more.
	COUNT
};

/** One lock with ships, or with its water not low yet. All others rest with low water and closed gates. */
struct Chamber {
	double low = 0, high = 0, water = 0;
	int32_t lower_gate = 0, upper_gate = 0;   ///< 0: closed, up to GATE_TICKS: open.
	uint32_t ship = 0;                        ///< Whose turn it is. 0: nobody.
	bool upper = false;                       ///< Which side it needs now: the high water, or the low water.
	int32_t silent = 0;                       ///< Steps since that ship said something, or since anybody was here.
	struct Asking { uint32_t ship = 0; bool upper = false; int32_t waited = 0, silent = 0; template <class S, class A> static void Fields(S &s, A &a) { a(s.ship, s.upper, s.waited, s.silent); } };
	std::vector<Asking> queue;                ///< In the order in which they came.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.low, s.high, s.water, s.lower_gate, s.upper_gate, s.ship, s.upper, s.silent, s.queue); }
};

class Locks {
public:
	static constexpr int GATE_TICKS = 60;     ///< Three seconds for a gate.
	static constexpr double RISE = 0.0125;    ///< Metres in a step: four metres in 16 seconds.
	static constexpr int FORGET = 100;        ///< Steps without a word, after which a ship counts as gone.
	static constexpr int PATIENCE = 1200;     ///< A minute. Until then a ship on the side where the water stands goes first, because that saves water and time.
	static constexpr int REST = 600;          ///< Steps without ships until the water goes down.

	/** @param upper The ship is on the side of the high water, or comes from there. @return Whether it may go on. */
	bool Use(const Lock &lock, uint32_t ship, bool upper, AtLock what);
	void Step();
	double Water(const Lock &lock) const;     ///< In the chamber now.
	const Chamber *Find(uint32_t lock) const { auto c = this->chambers.find(lock); return c == this->chambers.end() ? nullptr : &c->second; } ///< Null: at rest.
	bool Busy(uint32_t lock) const { const Chamber *c = this->Find(lock); return c && c->ship; }
	bool Healthy() const;

	std::map<uint32_t, Chamber> chambers;     ///< By the id of the lock.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.chambers); }
};

/* ---------------------------------------------------------------- Rivers */

/** Makes a stretch of a river deeper and wider, from the place nearest to a to the place nearest to b. Or a new river between them, that finds its own way down. */
struct RiverDraft {
	int32_t ax = 0, ay = 0, bx = 0, by = 0;   ///< Millimetres.
	int32_t width = 30, depth = 40;           ///< Metres, and decimetres. A river that is wider already stays so.
	bool fresh = false;                       ///< A new river. One end lies in water. Only in Creative.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.ax, s.ay, s.bx, s.by, s.width, s.depth, s.fresh); }
};
constexpr int RIVER_WIDEST = 80, RIVER_DEEPEST = 90, RIVER_LEAST = 12; ///< Metres, decimetres, metres.
struct RiverPlan {
	bool ok = false;
	std::string problem;                      ///< For the player.
	Vec3 where;                               ///< The place of the problem.
	std::vector<Vec3> line;                   ///< The middle of the river, at the height of its water.
	std::vector<double> half;                 ///< Half its new width, for each point.
	double length = 0;
	int64_t cost = 0;
	int trees = 0;                            ///< That have to go. They are in the price.
	Channel channel;
	std::vector<Corridor> banks;              ///< One after the other, each as wide as the river is there.
};
/** Safe on any thread. @param around World::Around(). */
RiverPlan PlanRiver(const Terrain &land, const Network &net, const RiverDraft &draft, const Surroundings &around);

} // namespace rv
