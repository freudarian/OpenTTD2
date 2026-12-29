// Riverfold: bridges that open for ships. A ship asks, the road or track over the bridge is closed, and when nobody is on it any more
// the part that opens goes up. See Docs/opening-bridges.md.
#pragma once
#include "rv/network.h"
#include <functional>
#include <map>

namespace rv {

/** Such a part, where it lies now. It follows from the network. */
struct LeafSite {
	uint32_t id = 0, edge = 0;
	double s = 0, half = 0;                   ///< Its middle along the edge, and half its length.
	double side = 0;                          ///< Half the width of the bridge.
	double room = 0;                          ///< Metres of air below it when it is closed.
	Vec3 p;                                   ///< Its middle.
	Vec2 along;                               ///< The direction of the edge there.
};

/** One that is at work. All others are closed, and take no time. */
struct LeafState {
	bool shut = false;                        ///< For the road or track: barriers down, signals red.
	int32_t angle = 0;                        ///< 0: closed, Leaves::OPEN: quite open.
	int32_t warned = 0;                       ///< Steps since the barriers went down.
	int32_t stood = 0;                        ///< Steps that it is quite open.
	int32_t rest = 0;                         ///< Steps until ships may ask again, because the road or track comes first.
	int32_t silent = 1000, clear = 1000;      ///< Steps since a ship asked, and since a ship was below it.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.shut, s.angle, s.warned, s.stood, s.rest, s.silent, s.clear); }
};

class Leaves {
public:
	static constexpr int OPEN = 160;          ///< Eight seconds to go up, and as long to come down.
	static constexpr int WARN = 60;           ///< Three seconds between the barriers and the first movement: who cannot stop any more passes.
	static constexpr int LONGEST = 1200;      ///< A minute. Then the road has its turn, also when more ships come.
	static constexpr int REST = 600;          ///< Half a minute for the road, before the next ship.
	static constexpr int FORGET = 20;         ///< Steps without a word, after which a ship counts as gone.

	/** In every step, from a ship that comes closer and has to wait before it. @param below It is there already, or cannot stop any more. @return Whether it may go on. */
	bool Ask(uint32_t leaf, bool below);
	bool Shut(uint32_t leaf) const { const LeafState *s = this->Find(leaf); return s && s->shut; } ///< For the road or track.
	bool ShutOn(uint32_t edge, double from, double to) const; ///< One that is shut lies between these places of an edge.
	const LeafState *Find(uint32_t leaf) const { auto s = this->states.find(leaf); return s == this->states.end() ? nullptr : &s->second; } ///< Null: at rest.
	double Up(uint32_t leaf) const { const LeafState *s = this->Find(leaf); return s ? double(s->angle) / OPEN : 0; } ///< 0 to 1, for the picture.
	/** After the ships. @param empty Nobody is on it, and nobody on a track has claimed it. */
	void Step(const std::function<bool(const LeafSite &)> &empty);
	void Follow(const NetworkPtr &net);       ///< Before each step. Only looks when the network is another one.
	const std::vector<LeafSite> &Sites() const { return this->sites; }
	bool Healthy() const;

	std::map<uint32_t, LeafState> states;     ///< By the id of the Leaf.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.states); }

private:
	NetworkPtr seen;
	std::vector<LeafSite> sites;              ///< In the order of the edges.
};

} // namespace rv
