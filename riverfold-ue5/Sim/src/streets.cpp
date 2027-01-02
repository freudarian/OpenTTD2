// Riverfold: lanes and turns, as they follow from the roads, and what is built beside roads.
#include "rv/hinder.h"
#include "rv/ring.h"
#include "rv/roadwork.h"
#include "rv/tuning.h"
#include "rv/safe.h"
#include <algorithm>

namespace rv {

using namespace tune;

/* ---------------------------------------------------------------- One road */

static std::vector<uint32_t> RoadsAt(const Network &net, const Node &n)
{
	std::vector<uint32_t> out;
	for (uint32_t id : n.edges) if (const Edge *e = net.GetEdge(id); e && e->kind == Kind::Road && !SpecOf(e->road).path) out.push_back(id); // Vehicles don't see paths.
	std::sort(out.begin(), out.end());
	out.erase(std::unique(out.begin(), out.end()), out.end());
	return out;
}
/** Whether vehicles need room at this end of a road, also when there is no crossing: to turn around, or to get into other lanes where the road goes on in one direction only. */
static bool NeedsRoom(const Network &net, const Edge &e, uint32_t node)
{
	int arms = 0;
	bool other = false;
	for (uint32_t id : RoadsAt(net, *net.GetNode(node))) {
		const Edge &o = *net.GetEdge(id);
		arms += (o.a == node) + (o.b == node); // One that comes back to the same crossing counts twice.
		if (id != e.id) other = (o.one_way != 0) != (e.one_way != 0) || (e.one_way && ((e.one_way > 0) == (e.b == node)) == ((o.one_way > 0) == (o.b == node)));
	}
	return arms == 1 || (arms == 2 && other);
}

std::shared_ptr<const Street> Lanes::MakeStreet(const Edge &e) const
{
	auto out = std::make_shared<Street>();
	const RoadSpec &spec = SpecOf(e.road);
	out->length = e.Length();
	const double turn = std::min(END_ROOM, e.Length() / 3);
	out->from = std::max(e.cut_a, NeedsRoom(*this->net, e, e.a) ? turn : 0);
	out->to = e.Length() - std::max(e.cut_b, NeedsRoom(*this->net, e, e.b) ? turn : 0);
	if (out->to < out->from + 0.5) out->from = out->to = (out->from + out->to) / 2;
	const int all = OnRing(e) ? 1 : e.one_way && e.road != RoadKind::Highway ? spec.lanes * 2 : spec.lanes;
	out->lanes[1] = e.one_way >= 0 ? all : 0;
	out->lanes[0] = e.one_way <= 0 ? all : 0;
	out->speed = spec.kmh / 3.6;
	out->rank = e.road == RoadKind::Highway ? 5 : e.road == RoadKind::Avenue ? 4 : e.road == RoadKind::Country ? 3 : e.road == RoadKind::Street ? 2 : 1;
	if (OnRing(e)) out->rank = 6;
	out->cars = spec.cars;
	out->tram = e.tram || (!spec.cars && !spec.path);
	out->plain = !e.one_way && spec.lanes == 1 && spec.cars;
	double s = 0;
	for (const Arc &a : e.path.arcs) {
		if (a.curve != 0) if (const double v = std::sqrt(ROAD_PULL / std::abs(a.curve)); v < out->speed) out->slow.push_back({s, s + a.length, v});
		s += a.length;
	}
	if (e.bridge_kind != BridgeKind::Auto) for (size_t i = 0; i < e.bridge.size(); i++) {
		if (e.bridge[i] != uint8_t(Bed::Bridge)) continue;
		const double v = SpecOf(e.bridge_kind).speed / 3.6, from = std::max(0.0, (double(i) - 0.5) * e.Spacing()), to = std::min(e.Length(), (double(i) + 0.5) * e.Spacing());
		if (v >= out->speed) break;
		if (!out->slow.empty() && out->slow.back().speed == v && out->slow.back().to > from - 0.01) out->slow.back().to = to; else out->slow.push_back({from, to, v});
	}
	std::vector<double> cross = e.crossings;
	std::sort(cross.begin(), cross.end());
	for (double c : cross) {
		const Hit h = this->net->Nearest(e.path.At(c), 2.5, Kind::Track);
		if (!h.edge) continue;
		if (out->gates.empty() || c - GATE_ROOM > out->gates.back().to + 8) out->gates.push_back({c - GATE_ROOM, c + GATE_ROOM, {}});
		out->gates.back().to = c + GATE_ROOM; // Tracks beside each other make one level crossing: no bus fits between them.
		out->gates.back().rails.push_back({h.edge, h.s});
	}
	for (const Leaf &l : e.leaves) out->gates.push_back({l.s - l.half - LEAF_BARRIER, l.s + l.half + LEAF_BARRIER, {}, l.id});
	return out;
}

std::vector<LampArm> Lanes::Arms(const Lanes *before, const std::vector<LampArm> &old) const
{
	if (before && before->streets->left_hand != this->streets->left_hand) before = nullptr;
	static const Lanes none(std::make_shared<Network>(), std::make_shared<Streets>(), nullptr);
	std::vector<uint32_t> roads; ///< Of which something may have changed.
	const Lanes &was = before ? *before : none;
	this->street.Differences(was.street, [&](size_t id) { roads.push_back(uint32_t(id)); });
	this->crossing.Differences(was.crossing, [&](size_t id) { if (const Node *n = this->net->GetNode(uint32_t(id))) roads.insert(roads.end(), n->edges.begin(), n->edges.end()); });
	std::sort(roads.begin(), roads.end());
	roads.erase(std::unique(roads.begin(), roads.end()), roads.end());

	std::vector<LampArm> out;
	out.reserve(old.size() + 16);
	size_t next = 0;
	auto keep = [&](uint32_t to) { for (; before && next < old.size() && old[next].edge < to; next++) out.push_back(old[next]); };
	for (uint32_t id : roads) {
		keep(id);
		while (next < old.size() && old[next].edge == id) next++;
		const Edge *e = this->net->GetEdge(id);
		const Street *s = this->Of(id);
		if (!e || !s) continue;
		for (const bool forward : {false, true}) {
			const Way w{id, forward};
			const Crossing *c = s->lanes[forward] ? this->At(this->EndOf(w)) : nullptr;
			if (!c || c->open || c->ring || c->arms < 3) continue;
			const double end = this->End(w), at = this->OnEdge(w, end);
			const Vec2 d = this->Direction(w, end), p = e->path.At(at) + d.Left() * (this->Kerb() * SpecOf(e->road).half);
			out.push_back({c->node, id, forward, s->lanes[forward] > 1, SpecOf(e->road).kerb, {p.x, p.y, e->Z(at)}, d * -1});
		}
	}
	keep(UINT32_MAX);
	return out;
}

double Lanes::OffsetOf(Lane l) const
{
	const Edge &e = this->Get(l.edge);
	const Street &s = *this->Of(l.edge);
	const double n = s.lanes[l.forward];
	/* From the middle of the road to the kerb: lanes of one direction lie on one side, those of a one-way road around the middle. */
	return this->Kerb() * ((e.one_way ? n / 2 : n) - 0.5 - l.index) * SpecOf(e.road).lane;
}

Vec3 Lanes::Point(Lane l, double s, double aside) const
{
	const Edge &e = this->Get(l.edge);
	const double at = std::clamp(this->OnEdge(l, s), 0.0, e.Length());
	Vec2 d = e.path.Direction(at);
	if (!l.forward) d = d * -1;
	const Vec2 p = e.path.At(at) + d.Left() * (this->OffsetOf(l) + aside);
	return {p.x, p.y, e.Z(at)};
}

/* ---------------------------------------------------------------- One crossing */

/** A smooth way from one lane to another. */
static void Draw(Turn &t, Vec3 a, Vec2 da, Vec3 b, Vec2 db, bool back)
{
	const double wide = (b.XY() - a.XY()).Length();
	/* Around a corner this comes close to a part of a circle. Turning around needs a loop. */
	const double pull = back ? std::max(8.0, wide * 0.8) : wide * 0.39;
	const Vec2 p1 = a.XY() + da * pull, p2 = b.XY() - db * pull;
	auto at = [&](double u) {
		const double v = 1 - u, h = SmoothStep(0, 1, u);
		const Vec2 p = a.XY() * (v * v * v) + p1 * (3 * v * v * u) + p2 * (3 * v * u * u) + b.XY() * (u * u * u);
		return Vec3{p.x, p.y, Lerp(a.z, b.z, h)};
	};
	constexpr int FINE = 48;
	std::vector<Vec3> fine;
	std::vector<double> along{0};
	for (int i = 0; i <= FINE; i++) { fine.push_back(at(double(i) / FINE)); if (i) along.push_back(along.back() + (fine[i].XY() - fine[i - 1].XY()).Length()); }
	t.length = std::max(along.back(), 0.01);
	const int parts = std::max(1, int(std::ceil(t.length)));
	size_t k = 0;
	for (int i = 0; i <= parts; i++) {
		const double s = along.back() * i / parts;
		while (k + 2 < along.size() && along[k + 1] < s) k++;
		const double piece = along[k + 1] - along[k], u = piece > 1e-9 ? std::clamp((s - along[k]) / piece, 0.0, 1.0) : 0;
		t.line.push_back({Lerp(fine[k].x, fine[k + 1].x, u), Lerp(fine[k].y, fine[k + 1].y, u), Lerp(fine[k].z, fine[k + 1].z, u)});
	}
	t.bend = Atan2(da.Cross(db), da.Dot(db));
	double tight = 1e9;
	for (size_t i = 2; i + 2 < t.line.size(); i += 2) {
		const Vec2 u = t.line[i].XY() - t.line[i - 2].XY(), v = t.line[i + 2].XY() - t.line[i].XY();
		const double lu = u.Length(), lv = v.Length(), turn = std::abs(u.Cross(v)) / std::max(lu * lv, 1e-9);
		if (turn > 1e-4) tight = std::min(tight, (lu + lv) / 2 / turn);
	}
	t.speed = std::clamp(std::sqrt(TURN_PULL * tight), 2.5, 40.0);
	t.back = back;
}

std::shared_ptr<const Crossing> Lanes::MakeCrossing(const Node &node) const
{
	auto out = std::make_shared<Crossing>();
	out->node = node.id;
	std::vector<Way> in; // Towards the crossing.
	for (uint32_t id : RoadsAt(*this->net, node)) {
		const Edge &e = this->Get(id);
		if (e.b == node.id) in.push_back({id, true});
		if (e.a == node.id) in.push_back({id, false});
		for (double at : {0.0, e.Length()}) if ((at == 0 ? e.a : e.b) == node.id && e.OnBridge(at)) out->flat = false;
	}
	out->arms = int(in.size());
	for (const Way &w : in) out->ring |= OnRing(this->Get(w.edge));
	out->open = in.size() <= 2;
	for (const Way &w : in) {
		const int have = this->LanesOf(w);
		if (!have) continue;
		const double end = this->End(w);
		const Vec2 before = this->Direction(w, end);
		/* Where one can go from here. */
		struct Exit { Way to; double bend; bool back; };
		std::vector<Exit> exits;
		for (const Way &o : in) {
			const Way to{o.edge, !o.forward};
			const bool back = o == w;
			if (!this->LanesOf(to)) continue;
			const Vec2 after = this->Direction(to, this->Begin(to));
			exits.push_back({to, Atan2(before.Cross(after), before.Dot(after)) * this->Kerb(), back});
		}
		/* Where a road only goes on, nobody turns around, unless it goes on as a one-way road from the other side. */
		if (in.size() == 2 && exits.size() == 2) std::erase_if(exits, [](const Exit &x) { return x.back; });
		int choices = 0;
		for (const Exit &x : exits) choices += !x.back;
		for (int i = 0; i < have; i++) for (const Exit &x : exits) {
			const int there = this->LanesOf(x.to);
			int to;
			auto add = [&](bool rails) {
				Turn t;
				t.from = Lane(w, i); t.to = Lane(x.to, to); t.rails = rails;
				Draw(t, this->Point(t.from, end), before, this->Point(t.to, this->Begin(x.to)), this->Direction(x.to, this->Begin(x.to)), x.back);
				out->turns.push_back(std::move(t));
			};
			/* Rails lie at the kerb, so a tram also turns to the far side from there. */
			const bool far = !x.back && choices > 1 && x.bend < -0.6;
			if (far && i == 0 && std::max(have, there) > 1 && this->Of(w.edge)->tram && this->Of(x.to.edge)->tram) { to = 0; add(true); }
			/* The lane at the kerb for the corner beside it, the one in the middle for the far corner and for turning around, all for going on. */
			if (x.back || far) { if (i != have - 1) continue; to = there - 1; }
			else if (choices > 1 && x.bend > 0.6) { if (i != 0) continue; to = 0; }
			else to = std::min(i, there - 1);
			add(false);
		}
	}
	/* Which ones touch. */
	std::vector<Turn> &all = out->turns;
	for (size_t i = 0; i < all.size(); i++) for (size_t k = 0; k < all.size(); k++) {
		if (i == k) continue;
		double last = -1;
		const double step = all[i].length / double(all[i].line.size() - 1);
		for (size_t p = 0; p < all[i].line.size(); p++) for (const Vec3 &q : all[k].line) {
			const double dx = all[i].line[p].x - q.x, dy = all[i].line[p].y - q.y;
			if (dx * dx + dy * dy < TOUCH_ROAD * TOUCH_ROAD) { last = double(p) * step; break; }
		}
		if (last >= 0) all[i].meets.push_back({uint16_t(k), std::min(last + step, all[i].length)});
	}
	/* When one of two sees the other, both do. */
	for (size_t i = 0; i < all.size(); i++) for (const Turn::Meet &m : std::vector<Turn::Meet>(all[i].meets)) if (!all[m.other].Meets(i)) all[m.other].meets.push_back({uint16_t(i), all[m.other].length});
	return out;
}

/* ---------------------------------------------------------------- All of them */

Lanes::Lanes(NetworkPtr n, StreetsPtr s, const Lanes *before) : net(std::move(n)), streets(std::move(s))
{
	const Network &now = *this->net;
	if (before && before->streets->left_hand != this->streets->left_hand) before = nullptr;
	/* What did not change is shared with the one before, a page at a time. */
	if (before) { this->street = before->street; this->crossing = before->crossing; }
	this->street.resize(now.edges.size());
	this->crossing.resize(now.nodes.size());
	static const Network none;
	const Network &old = before ? *before->net : none;

	std::vector<uint32_t> roads, places; ///< Of which something may have changed.
	auto edge_same = [&](uint32_t id) { return old.GetEdge(id) == now.GetEdge(id); };
	/* Where a road just goes on, the other one matters too. */
	auto around = [&](uint32_t node) { if (const Node *n = now.GetNode(node)) for (uint32_t e : n->edges) roads.push_back(e); };
	now.edges.Differences(old.edges, [&](size_t id) {
		roads.push_back(uint32_t(id));
		if (const Edge *e = now.GetEdge(uint32_t(id))) for (uint32_t node : {e->a, e->b}) if (const Node *n = now.GetNode(node); n && n->edges.size() == 2) around(node);
	});
	now.nodes.Differences(old.nodes, [&](size_t id) { places.push_back(uint32_t(id)); around(uint32_t(id)); });
	/* The number of a track below it may be another one now. */
	if (before) for (const auto &page : before->street_pages) roads.insert(roads.end(), page->level.begin(), page->level.end());
	auto once = [](std::vector<uint32_t> &v) { std::sort(v.begin(), v.end()); v.erase(std::unique(v.begin(), v.end()), v.end()); };
	once(roads);
	for (uint32_t id : roads) {
		if (id >= now.edges.size()) continue;
		const Edge *e = now.GetEdge(id);
		std::shared_ptr<const Street> next = e && e->kind == Kind::Road ? this->MakeStreet(*e) : nullptr;
		if (!next && !this->street[id]) continue;
		const Street *was = this->street[id].get();
		if (!edge_same(id) || !was || !next || was->from != next->from || was->to != next->to) if (e) { places.push_back(e->a); places.push_back(e->b); }
		this->street.Change(id) = std::move(next);
	}
	once(places);
	for (uint32_t id : places) {
		if (id >= now.nodes.size()) continue;
		const Node *at = now.GetNode(id);
		bool road = false;
		if (at) for (uint32_t e : at->edges) road |= now.GetEdge(e)->kind == Kind::Road;
		if (road) this->crossing.Change(id) = this->MakeCrossing(*at); else if (this->crossing[id]) this->crossing.Change(id) = nullptr;
	}

	/* What the pages come to. */
	this->street_pages.resize(this->street.Pages());
	int count = 0;
	for (size_t p = 0; p < this->street_pages.size(); p++) {
		std::shared_ptr<const StreetPage> &page = this->street_pages[p];
		if (before && this->street.SamePage(before->street, p)) page = before->street_pages[p];
		else {
			auto made = std::make_shared<StreetPage>();
			for (size_t i = 0; i < this->street.PAGE; i++) {
				const size_t id = p * this->street.PAGE + i;
				made->at[i] = made->lanes;
				const Street *x = id < this->street.size() ? this->street[id].get() : nullptr;
				if (!x) continue;
				made->lanes += x->lanes[0] + x->lanes[1];
				made->fastest = std::max(made->fastest, x->speed);
				if (!x->gates.empty()) made->gated.push_back(uint32_t(id));
				if (!now.GetEdge(uint32_t(id))->crossings.empty()) made->level.push_back(uint32_t(id));
			}
			page = std::move(made);
		}
		this->street_start.push_back(count);
		count += page->lanes;
		this->fastest = std::max(this->fastest, page->fastest);
		this->gated.insert(this->gated.end(), page->gated.begin(), page->gated.end());
	}
	this->crossing_pages.resize(this->crossing.Pages());
	for (size_t p = 0; p < this->crossing_pages.size(); p++) {
		std::shared_ptr<const CrossingPage> &page = this->crossing_pages[p];
		if (before && this->crossing.SamePage(before->crossing, p)) page = before->crossing_pages[p];
		else {
			auto made = std::make_shared<CrossingPage>();
			for (size_t i = 0; i < this->crossing.PAGE; i++) {
				const size_t id = p * this->crossing.PAGE + i;
				made->at[i] = made->turns;
				if (const Crossing *x = id < this->crossing.size() ? this->crossing[id].get() : nullptr) made->turns += int(x->turns.size());
			}
			page = std::move(made);
		}
		this->crossing_start.push_back(count);
		count += page->turns;
	}
	this->queues = count;
}

void Lanes::TurnsFrom(Lane from, Way to, std::vector<uint16_t> &out, bool tram) const
{
	out.clear();
	const Crossing *c = this->At(this->EndOf(from));
	if (!c) return;
	for (size_t i = 0; i < c->turns.size(); i++) {
		const Turn &t = c->turns[i];
		if (!(t.from == from) || (to.edge && !(static_cast<const Way &>(t.to) == to))) continue;
		if (tram ? from.index == 0 && t.to.index > 0 : t.rails) continue;
		out.push_back(uint16_t(i));
	}
}
const Turn *Lanes::Find(Lane from, Lane to) const
{
	if (!this->Of(from.edge)) return nullptr;
	const Crossing *c = this->At(this->EndOf(from));
	if (c) for (const Turn &t : c->turns) if (t.from == from && t.to == to) return &t;
	return nullptr;
}

/* ---------------------------------------------------------------- Planning */

namespace {

struct StreetBuilder {
	const Place &place;
	const Lanes &lanes;
	const Layout &stations;
	uint8_t company;
	const RoadDraft &draft;
	const Surroundings *around;
	RoadPlan plan;
	std::shared_ptr<Streets> now;
	Reds reds{false};

	Vec2 Mouse() const { return {this->draft.x / 1000.0, this->draft.y / 1000.0}; }
	bool Fail(Vec3 where, const std::string &text) { if (this->plan.problem.empty()) { this->plan.problem = text; this->plan.where = where; } return false; }
	bool FailHere(const std::string &text) { return this->Fail({this->Mouse().x, this->Mouse().y, 0}, text); }

	std::string NameFor(Vec2 p, const char *what) const
	{
		const TownSpot *near = nullptr;
		double best = 1e18;
		for (const TownSpot &t : this->place.towns) if (double d = (t.centre - p).Length(); d < best) { best = d; near = &t; }
		std::string base = near ? near->name + " " + what : what, name = base;
		auto used = [&] {
			for (auto &[id, d] : this->now->yards) if (d.name == name) return true;
			for (auto &[id, w] : this->now->points) if (w.name == name) return true;
			return false;
		};
		for (int n = 2; used(); n++) name = base + " " + std::to_string(n);
		return name;
	}

	bool PutYard(bool tram)
	{
		const Network &net = *this->lanes.net;
		const Hit h = net.Nearest(this->Mouse(), 30, Kind::Road);
		if (!h.edge) return this->FailHere("Put a depot beside a road.");
		const Edge &e = *net.GetEdge(h.edge);
		const Street &street = *this->lanes.Of(h.edge);
		if (e.owner && e.owner != this->company) return this->Fail(e.At(h.s), "This road belongs to another company.");
		if (SpecOf(e.road).path) return this->Fail(e.At(h.s), "No vehicle comes on this path. Put the depot beside a road.");
		if (tram && !street.tram) return this->Fail(e.At(h.s), "A tram depot needs a road with rails.");
		if (!tram && !street.cars) return this->Fail(e.At(h.s), "Only trams drive here. Choose a tram depot.");
		if (e.road == RoadKind::Highway) return this->Fail(e.At(h.s), "Nothing can drive out on to a highway. Put the depot beside another road.");
		const double lo = street.from + YARD_CLEAR, hi = street.to - YARD_CLEAR;
		if (lo > hi) return this->Fail(e.At(h.s), "This piece of road is too short for a depot.");
		Yard y;
		y.id = this->now->next++; y.company = this->company; y.tram = tram; y.edge = h.edge; y.s = std::clamp(h.s, lo, hi);
		const Vec2 along = e.path.Direction(y.s);
		y.side = along.Cross(this->Mouse() - e.path.At(y.s)) >= 0 ? 1 : -1;
		const Vec3 on = e.At(y.s);
		y.in = along.Left() * y.side;
		const RoadSpec &spec = SpecOf(e.road);
		const Vec2 gate = on.XY() + y.in * (spec.half + spec.side);
		y.p = {gate.x, gate.y, on.z + KERB};
		this->plan.outline = Outline::Of(gate + y.in * (YARD_DEEP / 2), y.in * -1, YARD_WIDE, YARD_DEEP, y.p.z);
		if (!this->lanes.LanesOf({y.edge, (y.side == 1) == (this->lanes.Kerb() == 1)})) return this->Fail(on, "On a one-way road vehicles only reach the other side. Put the depot there.");
		if (std::abs(e.Slope(y.s)) > STOP_SLOPE) return this->Fail(on, "The road is too steep here for a depot.");
		if (std::abs(e.path.Curve(y.s)) > 1 / 40.0) return this->Fail(on, "The bend is too sharp here for a depot.");
		for (double at : {y.s - YARD_WIDE / 2, y.s, y.s + YARD_WIDE / 2}) if (e.On(at) != Bed::Ground) return this->Fail(on, "A depot beside a bridge or in a tunnel is not possible.");
		for (double c : e.crossings) if (std::abs(c - y.s) < YARD_CLEAR + GATE_ROOM) return this->Fail(on, "Too close to a level crossing.");
		for (auto &[id, b] : this->stations.berths) if (b.edge == h.edge && b.from < y.s + 9 && b.to > y.s - 9) return this->Fail(on, "Too close to a stop: waiting vehicles would stand before the gate.");
		for (auto &[id, o] : this->now->yards) if (o.edge == h.edge && std::abs(o.s - y.s) < YARD_WIDE + 1 && o.side == y.side) return this->Fail(on, "There is another depot here.");
		/* Ordinary houses can go when the player says so, as for a roundabout: in the middle of a town there is hardly any other place. */
		std::vector<BuildingPtr> &houses = this->plan.houses;
		Surroundings rest;
		if (this->around) { rest = *this->around; rest.buildings = nullptr; }
		bool good = true;
		for (double a : {-YARD_WIDE / 2, 0.0, YARD_WIDE / 2}) for (double d : {2.5, YARD_DEEP / 2, YARD_DEEP}) {
			const Vec2 p = gate + along * a + y.in * d;
			const Vec3 q{p.x, p.y, y.p.z};
			/* Of the outer ones half lies outside. */
			const Vec2 m = gate + along * (a * 2 / 3) + y.in * (YARD_DEEP * (d < 3 ? 1 : d < YARD_DEEP ? 3 : 5) / 6);
			const Vec3 square{m.x, m.y, y.p.z};
			auto red = [&](const std::string &why, Hindrance::Why kind) { good = this->Fail(q, why); return this->reds.Spot(square, along, YARD_WIDE / 3, YARD_DEEP / 3, kind); };
			if (this->place.Wet(p)) if (!red("There is water where the depot would stand.", Hindrance::Why::Water)) return false;
			if (std::abs(this->place.Height(p) - y.p.z) > STATION_CUT) if (!red("The ground is too high or too low here for a depot.", Hindrance::Why::Steep)) return false;
			for (uint32_t id : net.Near(p.x - 14, p.y - 14, p.x + 14, p.y + 14)) {
				if (id == h.edge) continue;
				const Edge &o = *net.GetEdge(id);
				const double wide = o.kind == Kind::Road ? SpecOf(o.road).half + SpecOf(o.road).side : RulesOf(o.kind).side;
				for (size_t i = 0; i < o.line.size(); i++) if (const Vec2 l = o.line[i]; (l - p).Length() < wide + 1) if (good = this->Fail(q, o.kind == Kind::Road ? "There is a road where the depot would stand." : o.kind == Kind::Canal ? "There is a canal where the depot would stand." : "There is a track where the depot would stand."); !this->reds.Line(o, i)) return false;
			}
			for (const House &house : this->place.houses) if (std::abs(house.p.x - p.x) < 40 && (house.p.XY() - p).Length() < 2 + 7 * house.size) if (good = this->Fail(q, "There is a house where the depot would stand."); !this->reds.House(house)) return false;
			if (OnPlatform(this->stations, p, 2)) if (!red("There is a platform where the depot would stand.", Hindrance::Why::Station)) return false;
			if (OnYard(*this->now, p, 0.5)) if (!red("There is another depot here.", Hindrance::Why::Station)) return false;
			if (this->around) if (const char *what = rest.InTheWay(q, 2)) if (good = this->Fail(q, std::string("There is ") + char(what[0] + 32) + (what + 1) + " where the depot would stand."); !this->reds.Thing(rest, q, 2, along, YARD_WIDE / 3, YARD_DEEP / 3)) return false;
			if (this->around && this->around->buildings) for (const BuildingPtr &b : this->around->buildings->Near(p - Vec2{LONGEST, LONGEST}, p + Vec2{LONGEST, LONGEST})) {
				if (b->Distance(p) >= 2 || std::find(houses.begin(), houses.end(), b) != houses.end()) continue;
				if (SpecOf(b->kind).once || b->great != GreatStep::None) { good = this->Fail(q, "An important building of the town stands where the depot would be."); if (!this->reds.House(*b)) return false; continue; }
				houses.push_back(b);
			}
		}
		if (!houses.empty() && !this->draft.houses) for (const BuildingPtr &b : houses) this->reds.House(*b);
		if (!good) return false;
		if (!houses.empty() && !this->draft.houses) return this->Fail(houses[0]->p, houses.size() == 1 ? "There is a house where the depot would stand." : std::to_string(houses.size()) + " houses would have to go for this depot.");
		y.name = this->NameFor(gate, tram ? "Tram Depot" : "Road Depot");
		this->now->yards[y.id] = y;
		this->plan.fresh = y.id;
		this->plan.cost = YARD_PRICE;
		for (const BuildingPtr &b : houses) this->plan.cost += PullPrice(*b);
		this->plan.pads = PadsOf(y);
		return true;
	}

	bool PutPoint()
	{
		const Hit h = this->lanes.net->Nearest(this->Mouse(), 12, Kind::Road);
		if (!h.edge) return this->FailHere("Put a waypoint on a road.");
		const Edge &e = this->lanes.Get(h.edge);
		if (e.owner && e.owner != this->company) return this->Fail(e.At(h.s), "This road belongs to another company.");
		for (auto &[id, w] : this->now->points) if (w.edge == h.edge && w.company == this->company && std::abs(w.s - h.s) < 20) return this->Fail(e.At(h.s), "There is a waypoint here already.");
		RoadPoint w;
		w.id = this->now->next++; w.company = this->company; w.edge = h.edge;
		w.s = std::clamp(h.s, std::min(1.0, e.Length() / 2), std::max(e.Length() - 1, e.Length() / 2));
		w.name = this->NameFor(e.At(h.s).XY(), "Waypoint");
		this->now->points[w.id] = w;
		this->plan.fresh = w.id;
		this->plan.cost = POINT_PRICE;
		return true;
	}

	bool Choose()
	{
		uint32_t node = 0;
		double best = 16;
		const Vec2 m = this->Mouse();
		for (uint32_t id : this->lanes.net->Near(m.x - 16, m.y - 16, m.x + 16, m.y + 16)) {
			const Edge &e = this->lanes.Get(id);
			if (e.kind != Kind::Road) continue;
			for (uint32_t n : {e.a, e.b}) if (const Crossing *c = this->lanes.At(n); c && !c->open) if (double d = (this->lanes.net->GetNode(n)->p.XY() - m).Length(); d < best) { best = d; node = n; }
		}
		if (!node) return this->FailHere("Choose a crossing of roads.");
		if (this->lanes.At(node)->ring) return this->FailHere("On a roundabout, who drives around goes first.");
		bool own = false, other = false;
		for (uint32_t id : this->lanes.net->GetNode(node)->edges) { const uint8_t owner = this->lanes.Get(id).owner; own |= owner == this->company; other |= owner && owner != this->company; }
		if (other && !own) return this->FailHere("This crossing belongs to another company.");
		const Rule old = this->now->rules.contains(node) ? rv::ItemOf(this->now->rules, node) : Rule::Auto;
		if (this->draft.rule >= Rule::COUNT || old == this->draft.rule) return this->FailHere("This crossing has that rule already.");
		if (this->draft.rule == Rule::Auto) this->now->rules.erase(node); else this->now->rules[node] = this->draft.rule;
		this->plan.fresh = node;
		this->plan.cost = this->draft.rule == Rule::Lights ? LIGHTS_PRICE : LIGHTS_PRICE / 10;
		return true;
	}

	bool Remove()
	{
		for (auto &[id, y] : this->now->yards) {
			const Vec2 to = this->Mouse() - y.p.XY();
			const double deep = to.Dot(y.in);
			if (deep < -1 || deep > YARD_DEEP + 1 || std::abs(to.Cross(y.in)) > YARD_WIDE / 2 + 1) continue;
			if (y.company != this->company) return this->Fail(y.p, "This depot belongs to another company.");
			this->plan.cost = YARD_PRICE / 10;
			this->plan.fresh = id;
			this->now->yards.erase(id);
			return true;
		}
		const Hit h = this->lanes.net->Nearest(this->Mouse(), 12, Kind::Road);
		if (h.edge) for (auto &[id, w] : this->now->points) {
			if (w.edge != h.edge || std::abs(w.s - h.s) > 12) continue;
			if (w.company != this->company) continue;
			this->plan.cost = POINT_PRICE / 10;
			this->plan.fresh = id;
			this->now->points.erase(id);
			return true;
		}
		return this->FailHere("There is no road depot or waypoint of yours here.");
	}
};

} // namespace

RoadPlan PlanStreets(const Place &place, const LanesPtr &lanes, const LayoutPtr &stations, uint8_t company, const RoadDraft &draft, const Surroundings *around, bool show)
{
	StreetBuilder b{place, *lanes, *stations, company, draft, around, {}, std::make_shared<Streets>(*lanes->streets), Reds{show}};
	bool ok = false;
	switch (draft.tool) {
		case RoadTool::Yard: ok = b.PutYard(false); break;
		case RoadTool::TramYard: ok = b.PutYard(true); break;
		case RoadTool::Point: ok = b.PutPoint(); break;
		case RoadTool::Rule: ok = b.Choose(); break;
		case RoadTool::Remove: ok = b.Remove(); break;
		default: b.Fail({}, "Unknown tool."); break;
	}
	if (show && !ok && (draft.tool == RoadTool::Yard || draft.tool == RoadTool::TramYard)) b.plan.outline.blocked = b.reds.Take(b.plan.where, b.Mouse());
	if (!ok) return b.plan;
	if (around) b.plan.cost = b.plan.cost / 1000 * around->rate / 1000;
	b.plan.streets = b.now;
	b.plan.ok = true;
	return b.plan;
}

StreetsPtr FollowSplit(const StreetsPtr &streets, const Network &after, const std::map<uint32_t, std::vector<uint32_t>> &split)
{
	std::shared_ptr<Streets> now;
	auto change = [&]() -> Streets & { if (!now) now = std::make_shared<Streets>(*streets); return *now; };
	/* @param room Metres that must stay free of crossings. */
	auto follow = [&](uint32_t &edge, double &s, double room) {
		double at = 0;
		for (uint32_t part : rv::ItemOf(split, edge)) {
			const Edge &e = *after.GetEdge(part);
			if (s <= at + e.Length() + 0.001) {
				s = std::clamp(s - at, 0.0, e.Length());
				edge = part;
				return s >= e.cut_a + room && s <= e.Length() - e.cut_b - room;
			}
			at += e.Length();
		}
		return false;
	};
	for (auto &[id, y] : streets->yards) if (split.contains(y.edge)) { Yard &n = rv::ItemOf(change().yards, id); if (!follow(n.edge, n.s, YARD_CLEAR - 1)) return nullptr; }
	for (auto &[id, w] : streets->points) if (split.contains(w.edge)) { RoadPoint &n = rv::ItemOf(change().points, id); follow(n.edge, n.s, 0); if (split.contains(n.edge)) return nullptr; }
	for (auto &[edge, until] : streets->works) if (auto parts = split.find(edge); parts != split.end()) { Streets &n = change(); n.works.erase(edge); for (uint32_t p : parts->second) n.works[p] = until; }
	/* A crossing that is widened from the other end of a road. */
	for (auto &[id, y] : now ? now->yards : streets->yards) if (const Edge *e = after.GetEdge(y.edge); !e || y.s < e->cut_a + YARD_WIDE / 2 || y.s > e->Length() - e->cut_b - YARD_WIDE / 2) return nullptr;
	for (auto &[node, rule] : streets->rules) if (!after.GetNode(node)) change().rules.erase(node);
	return now ? StreetsPtr(now) : streets;
}

std::vector<Corridor> PadsOf(const Yard &y)
{
	/* Along the road, in the middle of the ground. */
	Corridor c{{}, {}, YARD_DEEP / 2, 0};
	const Vec2 along = y.in.Left();
	for (double a = -YARD_WIDE / 2; a <= YARD_WIDE / 2 + 0.01; a += YARD_WIDE / 8) { const Vec2 p = y.p.XY() + y.in * (YARD_DEEP / 2) + along * a; c.line.push_back({p.x, p.y, y.p.z}); c.bridge.push_back(0); }
	return {c};
}

bool InYard(const Yard &y, Vec2 p, double room)
{
	const Vec2 to = p - y.p.XY();
	const double deep = to.Dot(y.in);
	return deep > -room && deep < YARD_DEEP + room && std::abs(to.Cross(y.in)) < YARD_WIDE / 2 + room;
}

bool OnYard(const Streets &streets, Vec2 p, double room)
{
	for (auto &[id, y] : streets.yards) if (InYard(y, p, room)) return true;
	return false;
}

bool HoldsStreets(const Streets &streets, uint32_t edge)
{
	for (auto &[id, y] : streets.yards) if (y.edge == edge) return true;
	for (auto &[id, w] : streets.points) if (w.edge == edge) return true;
	return false;
}

StreetsPtr StreetsWithout(const StreetsPtr &now, const Streets &before, const Streets &after)
{
	auto out = std::make_shared<Streets>(*now);
	bool possible = true;
	auto print = [](const auto &x) { Hasher h; if constexpr (std::is_enum_v<std::remove_cvref_t<decltype(x)>>) h.Number(x); else h(x); return h.hash; };
	auto undo = [&](auto &have, const auto &was, const auto &became) {
		for (auto &[id, x] : was) {
			auto y = became.find(id);
			if (y != became.end() && print(y->second) == print(x)) continue;
			auto h = have.find(id);
			possible &= (h == have.end()) == (y == became.end()) && (h == have.end() || print(h->second) == print(y->second));
			have.insert_or_assign(id, x);
		}
		for (auto &[id, x] : became) if (!was.contains(id)) { auto h = have.find(id); possible &= h != have.end() && print(h->second) == print(x); have.erase(id); }
	};
	undo(out->yards, before.yards, after.yards);
	undo(out->points, before.points, after.points);
	undo(out->rules, before.rules, after.rules);
	return possible ? StreetsPtr(out) : nullptr;
}

bool FitsOn(const Streets &streets, const Network &net)
{
	auto road = [&](uint32_t id, double s) { const Edge *e = net.GetEdge(id); return e && e->kind == Kind::Road && s >= 0 && s <= e->Length(); };
	for (auto &[id, y] : streets.yards) if (y.id != id || !road(y.edge, y.s) || (y.side != 1 && y.side != -1)) return false;
	for (auto &[id, w] : streets.points) if (w.id != id || !road(w.edge, w.s)) return false;
	return true;
}

} // namespace rv
