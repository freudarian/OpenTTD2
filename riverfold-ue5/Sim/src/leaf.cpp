// Riverfold: bridges that open for ships: where they may be, and how they work.
#include "rv/leaf.h"
#include "rv/addon.h"
#include "rv/tuning.h"
#include "rv/safe.h"
#include <algorithm>

namespace rv {

bool CanOpen(BridgeKind kind)
{
	/* An arch, cables or a tube hold the bridge from one end to the other. */
	return SpecOf(kind).room == 0 && LikeOf(kind) != BridgeKind::Tube;
}

bool LeafWithin(const Network &net, Vec2 p, double room)
{
	const double far = room + tune::LEAF_MOST;
	for (uint32_t id : net.Near(p.x - far, p.y - far, p.x + far, p.y + far)) for (const Edge &e = *net.GetEdge(id); const Leaf &l : e.leaves) {
		const Vec2 to = p - e.path.At(l.s), along = e.path.Direction(l.s);
		if ((to - along * std::clamp(to.Dot(along), -l.half, l.half)).Length() < room) return true;
	}
	return false;
}

const Leaf *Edge::LeafNear(double s, double room) const
{
	for (const Leaf &l : this->leaves) if (std::abs(l.s - s) < l.half + room) return &l;
	return nullptr;
}

void Leaves::Follow(const NetworkPtr &net)
{
	if (this->seen == net) return;
	this->seen = net;
	this->sites.clear();
	for (const EdgePtr &e : net->edges) if (e) for (const Leaf &l : e->leaves) {
		const Vec3 p = e->At(l.s);
		this->sites.push_back({l.id, e->id, l.s, l.half, DeckHalf(e->kind, e->road), l.room, p, e->path.Direction(l.s)});
	}
	std::erase_if(this->states, [&](auto &s) { return std::none_of(this->sites.begin(), this->sites.end(), [&](const LeafSite &x) { return x.id == s.first; }); });
}

bool Leaves::Ask(uint32_t leaf, bool below)
{
	LeafState &s = this->states[leaf];
	s.silent = 0;
	const bool open = s.angle == OPEN;
	if (below) s.clear = 0;
	return open && s.stood < LONGEST;
}

bool Leaves::ShutOn(uint32_t edge, double from, double to) const
{
	if (this->states.empty()) return false;
	for (const LeafSite &x : this->sites) if (x.edge == edge && x.s - x.half < to && x.s + x.half > from && this->Shut(x.id)) return true;
	return false;
}

void Leaves::Step(const SafeFunction<bool(const LeafSite &)> &empty)
{
	if (this->states.empty()) return;
	for (const LeafSite &x : this->sites) {
		auto at = this->states.find(x.id);
		if (at == this->states.end()) continue;
		LeafState &s = at->second;
		s.silent = std::min(s.silent + 1, 1000);
		s.clear = std::min(s.clear + 1, 1000);
		const bool below = s.clear < FORGET, wanted = s.silent < FORGET && s.stood < LONGEST;
		if (!s.shut) {
			if (s.rest > 0) s.rest--;
			if (below || (wanted && s.rest == 0)) { s.shut = true; s.warned = s.stood = 0; }
			else if (s.rest == 0 && s.silent >= FORGET) this->states.erase(at);
			continue;
		}
		s.warned = std::min(s.warned + 1, WARN);
		if (below || wanted) {
			if (s.angle < OPEN) { if (s.angle > 0 || (s.warned == WARN && empty(x))) s.angle++; }
			else s.stood = std::min(s.stood + 1, LONGEST);
			continue;
		}
		if (s.angle > 0) { s.angle--; continue; }
		s.shut = false; s.warned = s.stood = 0; s.rest = REST;
	}
}

bool Leaves::Healthy() const
{
	for (auto &[id, s] : this->states) if (s.angle < 0 || s.angle > OPEN || s.warned < 0 || s.warned > WARN || s.stood < 0 || s.stood > LONGEST || s.rest < 0 || s.rest > REST || s.silent < 0 || s.silent > 1000 || s.clear < 0 || s.clear > 1000 || (!s.shut && s.angle > 0)) return false;
	return true;
}

} // namespace rv
