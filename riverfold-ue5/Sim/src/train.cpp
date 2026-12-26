// Riverfold: a train that follows real curves, and slows down before bends, climbs and the end of the line.
#include "rv/world.h"

namespace rv {

namespace {
struct Spot { const Edge *edge; double s; bool forward; };
}

/** Finds a distance from the start of the path. */
static Spot Find(const Network &net, const std::deque<Train::Part> &path, double at)
{
	for (size_t i = 0; i < path.size(); i++) {
		const Edge *e = net.GetEdge(path[i].edge);
		if (at <= e->Length() || i + 1 == path.size()) {
			at = std::clamp(at, 0.0, e->Length());
			return {e, path[i].forward ? at : e->Length() - at, path[i].forward};
		}
		at -= e->Length();
	}
	return {};
}

void Train::Step(const Network &net)
{
	constexpr double DT = 0.05, BRAKE = 0.6, LOOK = 640, FASTEST = 28;
	/* Forget the track behind the last wagon. */
	while (this->path.size() > 1) {
		double first = net.GetEdge(this->path.front().edge)->Length();
		if (this->head - LENGTH - 5 < first) break;
		this->head -= first;
		this->path.pop_front();
	}
	double known = 0;
	for (Part p : this->path) known += net.GetEdge(p.edge)->Length();
	/* Choose the track ahead. A switch can only be taken in a smooth direction. */
	bool end = false;
	while (known < this->head + LOOK && !end) {
		Part last = this->path.back();
		const Edge &e = *net.GetEdge(last.edge);
		uint32_t node = last.forward ? e.b : e.a;
		Vec2 way = e.Away(node) * -1;
		std::vector<Part> choices;
		for (uint32_t id : net.GetNode(node)->edges) {
			const Edge &next = *net.GetEdge(id);
			if (id != e.id && next.kind == Kind::Track && next.Away(node).Dot(way) > 0.98) choices.push_back({id, next.a == node});
		}
		if (choices.empty()) { end = true; break; }
		size_t pick = choices.size() == 1 ? 0 : this->random.Below(uint32_t(choices.size()));
		this->path.push_back(choices[pick]);
		known += net.GetEdge(choices[pick].edge)->Length();
	}

	double allowed = FASTEST;
	if (end) allowed = std::min(allowed, std::sqrt(2 * BRAKE * std::max(0.0, known - 2 - this->head)));
	for (double d = -LENGTH; d < LOOK; d += 10) {
		if (this->head + d < 0 || this->head + d > known) continue;
		Spot at = Find(net, this->path, this->head + d);
		double curve = std::abs(at.edge->path.Curve(at.s)), safe = curve < 1e-6 ? FASTEST : std::min(FASTEST, std::sqrt(1.6 / curve));
		allowed = std::min(allowed, d <= 0 ? safe : std::sqrt(safe * safe + 2 * BRAKE * d));
	}
	Spot here = Find(net, this->path, this->head - LENGTH / 2);
	double climb = here.edge->Slope(std::min(here.s, here.edge->Length() - 0.01)) * (here.forward ? 1 : -1);
	double wanted = std::min(allowed, std::clamp(26 - climb * 500, 9.0, FASTEST));
	this->speed = std::max(0.0, this->speed + std::clamp(wanted - this->speed, -BRAKE * 1.25 * DT, 0.35 * DT));
	this->head = std::min(this->head + this->speed * DT, known);

	/* At the end of the line the train waits a little and goes back. */
	if (!end || this->speed > 0.15 || known - this->head > 4) { this->wait = 0; return; }
	this->speed = 0;
	if (++this->wait < 60) return;
	this->wait = 0;
	std::deque<Part> back;
	for (Part p : this->path) back.push_front({p.edge, !p.forward});
	this->path = back;
	this->head = known - (this->head - LENGTH);
	this->pushing = !this->pushing;
}

void Train::Place(const Network &net, int vehicle, double behind, Vec3 &front, Vec3 &back) const
{
	double middle = this->head - behind - ((this->pushing ? VEHICLES - 1 - vehicle : vehicle) + 0.5) * SPACING;
	auto at = [&](double s) { Spot spot = Find(net, this->path, s); return spot.edge->At(spot.s); };
	front = at(middle + BOGIES / 2);
	back = at(middle - BOGIES / 2);
	if (this->pushing) std::swap(front, back);
}

} // namespace rv
