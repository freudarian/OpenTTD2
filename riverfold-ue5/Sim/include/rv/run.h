// Riverfold: one track through all its pieces, from switch to switch, and how a part of it becomes level.
#pragma once
#include "rv/network.h"
#include <set>

namespace rv {

struct Layout;
struct Rails;

/**
 * A player draws a track in pieces. A run is the whole track again: from a place on it to the next switch, depot, end, or track of somebody else on both sides,
 * but not further than RUN_REACH. Places on it are called u. Safe on any thread, as long as the network lives.
 */
class Run {
public:
	struct Link { uint32_t edge = 0; bool turned = false; double at = 0, length = 0; }; ///< Turned: u goes from b to a.

	/** @param edge,s A place on a track. @param rails For depots, or null. @param on_from u grows in this direction there. */
	Run(const Network &net, const Layout &layout, const Rails *rails, uint8_t company, uint32_t edge, double s, bool on_from = true);

	std::vector<Link> links;
	double length = 0, start = 0;          ///< Start: the u of the place that was asked for.
	bool Found() const { return !this->links.empty(); }
	const Link &LinkAt(double u) const;
	double Inside(const Link &l, double u) const { return l.turned ? l.at + l.length - u : u - l.at; } ///< The distance along that edge.
	double OnRun(const Link &l, double s) const { return l.turned ? l.at + l.length - s : l.at + s; }
	Vec3 At(double u) const;
	Bed On(double u) const;
	Path Part(double from, double to) const;
	double Nearest(Vec2 p, double &distance) const;

	/** A part of it at one height, with ramps on both sides that keep to the limit. */
	struct Level {
		bool ok = false;
		std::string problem;               ///< For the player, with the slope and the limit.
		double slope = 0;                  ///< Between the ends of the part, as it is now.
		double short_of = 0;               ///< Metres of ramp that are missing, about. 0: something else is wrong.
		double z = 0;                      ///< Of the part.
		double from = 0, to = 0;           ///< Everything outside this stays as it is.
		std::vector<double> heights;       ///< For each step of the run.
	};
	Level MakeLevel(double from, double to) const;

	/** Puts that into a network. Tracks close beside it go up and down with it where they can. @param changed Gets the edges, in order of id. @param earth Cents. Gives a reason when that is not possible. */
	std::string Apply(const Level &level, Network &after, std::vector<uint32_t> &changed, double &earth) const;

private:
	const Network &net;
	const Layout &layout;
	const Rails *rails;
	uint8_t company;
	double step = 2;
	bool free[2] = {false, false};         ///< The track just stops at this end, so it may go up and down there.
	std::vector<double> z;                 ///< For each step.
	mutable std::vector<int8_t> held;      ///< Whether something there needs the height that it has. -1: not looked yet.

	bool Held(int i) const;
	bool HeldAt(const Edge &e, double s, const std::set<uint32_t> &with) const;
	bool Shift(const Level &level, Network &after, std::set<uint32_t> &moved) const;
	double HeightAt(const Level &level, double u) const;
};

constexpr double RUN_REACH = 2200;         ///< Metres on each side.

} // namespace rv
