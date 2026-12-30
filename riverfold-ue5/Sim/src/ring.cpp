// Riverfold: roundabouts.
#include "rv/ring.h"
#include "rv/roadwork.h"
#include "rv/tuning.h"
#include <algorithm>

namespace rv {

using namespace tune;

bool OnRing(const Edge &e)
{
	return e.kind == Kind::Road && e.one_way && e.road == RoadKind::Street && e.path.arcs.size() == 1 && std::abs(e.path.arcs[0].curve) > 1 / (RING_LARGEST + 1);
}

struct RingBuilder {
	const Place &place;
	const Lanes &lanes;
	const LayoutPtr &stations;
	uint8_t company;
	const Surroundings *around;
	bool pull;                             ///< Houses may go.
	RingPlan plan;

	bool Fail(Vec3 where, const std::string &text) { this->plan.problem = text; this->plan.where = where; return false; }

	struct Arm { uint32_t edge; bool start; double s; Vec2 p; double angle; uint32_t node = 0; };

	/** Along a road from its crossing: where it leaves the circle. Below 0: it never does. */
	static double Leaves(const Edge &e, bool start, Vec2 middle, double radius)
	{
		const double length = e.Length();
		auto out = [&](double s) { return (e.path.At(start ? s : length - s) - middle).Length() - radius; };
		double s = 0;
		while (s < length && out(s) < 0) s += 1;
		if (s >= length) return -1;
		double low = s - 1, high = s;
		for (int i = 0; i < 30; i++) { const double half = (low + high) / 2; (out(half) < 0 ? low : high) = half; }
		return high;
	}

	bool Try(uint32_t node, double radius)
	{
		const Network &net = *this->lanes.net;
		const Node &n = *net.GetNode(node);
		const Vec2 middle = n.p.XY();
		std::vector<Arm> arms;
		for (uint32_t id : n.edges) {
			const Edge &e = *net.GetEdge(id);
			if (e.kind != Kind::Road) return this->Fail(n.p, "A track ends here.");
			if (e.a == e.b) return this->Fail(n.p, "A road comes back to this crossing.");
			if (e.owner && e.owner != this->company) return this->Fail(n.p, "One of these roads belongs to another company.");
			if (e.road == RoadKind::Highway || e.road == RoadKind::Tramway) return this->Fail(n.p, e.road == RoadKind::Highway ? "A highway cannot have a roundabout." : "Trams cannot drive over a roundabout.");
			if (SpecOf(e.road).path) return this->Fail(n.p, "A path cannot end on a roundabout. Let it join one of the roads.");
			if (e.tram) return this->Fail(n.p, "Trams cannot drive over a roundabout.");
			const bool start = e.a == node;
			const double s = Leaves(e, start, middle, radius);
			if (s < 0) return this->Fail(n.p, "One of these roads is too short for a roundabout.");
			const double at = start ? s : e.Length() - s;
			const Vec2 p = e.path.At(at), out = e.path.Direction(at) * (start ? 1 : -1);
			if (out.Dot((p - middle).Unit()) < 0.8) return this->Fail(e.At(at), "This road bends too much here for a roundabout.");
			for (double c = 0; c <= s + 12; c += 2) if (const double q = std::clamp(start ? c : e.Length() - c, 0.0, e.Length()); e.On(q) != Bed::Ground) return this->Fail(e.At(q), "A roundabout cannot stand on a bridge or in a tunnel.");
			for (double c : e.crossings) if ((start ? c : e.Length() - c) < s + 14) return this->Fail(e.At(c), "Too close to a level crossing.");
			for (auto &[berth, b] : this->stations->berths) if (b.edge == id && (start ? b.from : e.Length() - b.to) < s + 12) return this->Fail(e.At(b.from), "There is a stop where the roundabout would be.");
			for (auto &[yard, y] : this->lanes.streets->yards) if (y.edge == id && (start ? y.s : e.Length() - y.s) < s + YARD_CLEAR) return this->Fail(e.At(y.s), "Too close to a depot.");
			for (auto &[point, w] : this->lanes.streets->points) if (w.edge == id && (start ? w.s : e.Length() - w.s) < s + 1) return this->Fail(e.At(w.s), "There is a waypoint where the roundabout would be.");
			arms.push_back({id, start, at, p, Atan2(p.y - middle.y, p.x - middle.x)});
		}
		if (arms.size() < 3) return this->Fail(n.p, "A roundabout needs a crossing of three roads or more.");
		/* What stands in the way. */
		std::vector<BuildingPtr> houses;
		Surroundings rest;
		const Surroundings *around = this->around;
		const RoadSpec &spec = SpecOf(RoadKind::Street);
		const double wide = radius + spec.half + spec.side;
		for (const House &h : this->place.houses) if ((h.p.XY() - middle).Length() < wide + 1 + 7 * h.size) return this->Fail(h.p, "There is a house where the roundabout would be.");
		if (around && around->buildings) {
			const Vec2 far{wide + LONGEST, wide + LONGEST};
			for (const BuildingPtr &b : around->buildings->Near(middle - far, middle + far)) {
				if (b->Distance(middle) >= wide + 1 || n.p.z >= b->p.z + 4 + 3.3 * b->floors) continue;
				if (SpecOf(b->kind).once || b->great != GreatStep::None) return this->Fail(b->p, "An important building of the town stands where the roundabout would be.");
				houses.push_back(b);
			}
			rest = *around;
			rest.buildings = nullptr;
			around = &rest;
		}
		for (uint32_t id : net.Near(middle.x - wide - 6, middle.y - wide - 6, middle.x + wide + 6, middle.y + wide + 6)) {
			const Edge &e = *net.GetEdge(id);
			if (e.a == node || e.b == node) continue;
			const double side = e.kind == Kind::Road ? SpecOf(e.road).half + SpecOf(e.road).side : RulesOf(e.kind).side;
			for (size_t i = 0; i < e.line.size(); i++) if ((e.line[i] - middle).Length() < wide + side && std::abs(e.z[i] - n.p.z) < 7) return this->Fail(e.At(double(i) * e.Spacing()), e.kind == Kind::Road ? "Another road is too close." : e.kind == Kind::Canal ? "A canal is too close." : "A track is too close.");
		}
		for (int i = 0; i < 48; i++) for (double r : {radius - 6, radius, wide}) {
			const double a = i * PI / 24;
			const Vec2 p = middle + Vec2{Cos(a), Sin(a)} * std::max(r, 1.0);
			const Vec3 q{p.x, p.y, n.p.z};
			if (this->place.Wet(p)) return this->Fail(q, "There is water where the roundabout would be.");
			if (OnPlatform(*this->stations, p, 1)) return this->Fail(q, "There is a platform where the roundabout would be.");
			if (OnYard(*this->lanes.streets, p, 1)) return this->Fail(q, "There is a depot where the roundabout would be.");
			if (around) {
				if (const char *what = around->InTheWay(q, 1)) return this->Fail(q, std::string(what) + " stands where the roundabout would be.");
				if (around->ForeignLand(p, 1)) return this->Fail(q, "This land belongs to another company.");
			}
		}

		/* First the roads are divided. */
		std::sort(arms.begin(), arms.end(), [](const Arm &a, const Arm &b) { return a.angle != b.angle ? a.angle < b.angle : a.edge < b.edge; });
		RingPlan &p = this->plan;
		p = RingPlan{};
		p.divided = std::make_shared<Network>(net);
		std::vector<uint32_t> outer;
		for (Arm &a : arms) {
			std::vector<uint32_t> made;
			std::vector<uint32_t> &parts = p.split[a.edge];
			p.divided->Split(a.edge, {a.s}, made, parts);
			if (made.size() != 1 || parts.size() != 2) return this->Fail(n.p, "One of these roads is too short for a roundabout.");
			a.node = made[0];
			p.gone.push_back(parts[a.start ? 0 : 1]);
			outer.push_back(parts[a.start ? 1 : 0]);
		}
		for (const Arm &a : arms) UpdateCuts(*p.divided, a.node);
		UpdateCuts(*p.divided, node);
		p.layout = FollowSplit(this->stations, net, *p.divided, p.split);
		p.streets = FollowSplit(this->lanes.streets, *p.divided, p.split);
		if (!p.layout || !p.streets) return this->Fail(n.p, "Too close to a stop or a depot.");

		/* Then the ring. */
		p.after = std::make_shared<Network>(*p.divided);
		for (uint32_t id : p.gone) p.after->RemoveEdge(id);
		if (p.streets->rules.contains(node)) { auto s = std::make_shared<Streets>(*p.streets); s->rules.erase(node); p.streets = s; }
		const bool up = this->lanes.streets->left_hand; // The way in which the angle grows.
		for (size_t i = 0; i < arms.size(); i++) {
			const Arm &one = arms[i], &two = arms[(i + 1) % arms.size()];
			double turn = two.angle - one.angle;
			if (turn <= 0) turn += 2 * PI;
			if (turn > 1.6 * PI) return this->Fail(n.p, "All roads come from the same side. A roundabout needs them around it.");
			const double length = turn * radius;
			const Arm &from = up ? one : two, &to = up ? two : one;
			Path path;
			path.arcs.push_back({from.p, (from.p - middle).Unit().Left() * (up ? 1 : -1), (up ? 1 : -1) / radius, length});
			path.length = length;
			const double za = p.after->GetNode(from.node)->p.z, zb = p.after->GetNode(to.node)->p.z;
			if (std::abs(za - zb) > length * RING_SLOPE) return this->Fail(n.p, "The ground is too steep here for a roundabout.");
			const int count = std::max(3, int(std::ceil(length / 2)) + 1);
			std::vector<double> z;
			for (int k = 0; k < count; k++) z.push_back(Lerp(za, zb, double(k) / (count - 1)));
			const uint32_t id = p.after->AddEdge(Kind::Road, from.node, to.node, path, z, std::vector<uint8_t>(size_t(count), 0), 0);
			auto e = std::make_shared<Edge>(*p.after->GetEdge(id));
			e->one_way = 1;
			p.after->Replace(e);
			p.fresh.push_back(id);
		}
		for (const Arm &a : arms) {
			if (!UpdateCuts(*p.after, a.node)) return this->Fail(p.after->GetNode(a.node)->p, "Two roads meet too close beside each other here.");
			p.touched.push_back(a.node);
		}
		for (uint32_t id : p.fresh) { const Edge &e = *p.after->GetEdge(id); if (e.Length() - e.cut_a - e.cut_b < RING_ROOM) return this->Fail(e.At(e.Length() / 2), "Two roads meet too close beside each other for this size."); }
		for (uint32_t id : outer) { const Edge &e = *p.after->GetEdge(id); if (e.Length() - e.cut_a - e.cut_b < 8) return this->Fail(e.At(e.Length() / 2), "One of these roads is too short for a roundabout."); }
		p.radius = radius;
		p.cost = int64_t(std::lround(2 * PI * radius)) * RING_PRICE;
		for (const BuildingPtr &b : houses) p.cost += PullPrice(*b);
		p.houses = std::move(houses);
		if (this->around) p.cost = p.cost / 1000 * this->around->rate / 1000;
		if (!p.houses.empty() && !this->pull) { const std::vector<BuildingPtr> stand = p.houses; p = RingPlan{}; p.houses = stand; return this->Fail(stand[0]->p, stand.size() == 1 ? "A house would have to go for this roundabout." : std::to_string(stand.size()) + " houses would have to go for this roundabout."); }
		return p.ok = true;
	}
};

RingPlan PlanRing(const Place &place, const LanesPtr &lanes, const LayoutPtr &stations, uint8_t company, const RingDraft &draft, const Surroundings *around)
{
	RingBuilder b{place, *lanes, stations, company, around, draft.houses, {}};
	const Vec2 m{draft.x / 1000.0, draft.y / 1000.0};
	uint32_t node = 0;
	double best = 20;
	for (uint32_t id : lanes->net->Near(m.x - 20, m.y - 20, m.x + 20, m.y + 20)) {
		const Edge &e = lanes->Get(id);
		if (e.kind != Kind::Road) continue;
		for (uint32_t n : {e.a, e.b}) if (const Crossing *c = lanes->At(n); c && c->arms > 2) if (double d = (lanes->net->GetNode(n)->p.XY() - m).Length(); d < best) { best = d; node = n; }
	}
	if (!node) { b.Fail({m.x, m.y, 0}, "Choose a crossing of three roads or more."); return b.plan; }
	for (uint32_t id : lanes->net->GetNode(node)->edges) if (OnRing(lanes->Get(id))) { b.Fail(lanes->net->GetNode(node)->p, "This is a roundabout already."); return b.plan; }
	if (draft.radius) {
		if (draft.radius < RING_SMALLEST * 1000 || draft.radius > RING_LARGEST * 1000) b.Fail({m.x, m.y, 0}, "A roundabout has a radius of 16 to 40 m."); else b.Try(node, draft.radius / 1000.0);
		return b.plan;
	}
	/* The largest one, but one that spares houses is better. */
	RingPlan best_plan, none;
	for (double r = RING_USUAL; r >= RING_SMALLEST; r -= 4) {
		const bool ok = b.Try(node, r);
		if (ok && b.plan.houses.empty()) return b.plan;
		if (ok ? !best_plan.ok || b.plan.houses.size() < best_plan.houses.size() : !b.plan.houses.empty()) best_plan = b.plan;
	}
	if (best_plan.ok || !best_plan.houses.empty()) return best_plan;
	none.problem = b.plan.problem; none.where = b.plan.where;
	return none;
}

} // namespace rv
