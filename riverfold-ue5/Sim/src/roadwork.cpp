// Riverfold: changing a road that exists.
#include "rv/roadwork.h"
#include "rv/tuning.h"
#include "rv/world.h"
#include <set>

namespace rv {

void FitLand(Terrain &land, const Network &net, const std::vector<uint32_t> &edges, const std::vector<uint32_t> &nodes, const Parallel &parallel, std::vector<LandChange> &log, const std::vector<Corridor> &pads = {}); // world.cpp

static constexpr int64_t DIGGING = 4500, SIGNS = 600, RAILS_OUT = 1500; ///< Cents for each metre: digging up a road, signs and lines for one direction, taking out rails.

const char *NoRoom(const Network &net, const std::vector<House> &houses, const Edge &e, const Surroundings *around, Vec3 &where, std::vector<BuildingPtr> *pull)
{
	const double side = RulesOf(e).side, close = side + 0.05;
	Surroundings rest;
	if (around && pull) { rest = *around; rest.buildings = nullptr; }
	const Buildings *buildings = around && pull ? around->buildings.get() : nullptr;
	if (around && pull) around = &rest;
	for (size_t i = 0; i < e.line.size(); i++) {
		if (e.bridge[i] == uint8_t(Bed::Tunnel)) continue;
		const Vec2 p = e.line[i];
		const double s = double(i) * e.Spacing();
		where = {p.x, p.y, e.z[i]};
		for (const House &h : houses) if ((h.p.XY() - p).Length() < side + (h.kind == 3 ? 7.5 : 6) && e.z[i] < h.p.z + 16) return "A house stands too close to this road for that.";
		if (buildings) for (const BuildingPtr &b : buildings->Near(p - Vec2{LONGEST + close, LONGEST + close}, p + Vec2{LONGEST + close, LONGEST + close})) {
			if (b->Distance(p) >= close || e.z[i] >= b->p.z + 4 + 3.3 * b->floors) continue;
			if (SpecOf(b->kind).once || b->great != GreatStep::None) return "An important building of the town stands too close to this road for that.";
			if (std::none_of(pull->begin(), pull->end(), [&](const BuildingPtr &o) { return o->id == b->id; })) pull->push_back(b);
		}
		if (around) {
			if (const char *what = around->InTheWay(where, close)) return what == std::string("A house") ? "A house stands too close to this road for that." : what == std::string("A depot") ? "A depot stands too close to this road for that." : "A building stands too close to this road for that.";
			if (around->OnStation(where, side)) return "A platform is too close to this road for that.";
			if (e.bridge[i] == 0 && around->ForeignLand(p, side)) return "The land beside this road belongs to another company.";
		}
		const double reach = side + 14;
		for (uint32_t id : net.Near(p.x - reach, p.y - reach, p.x + reach, p.y + reach)) {
			if (id == e.id) continue;
			const Edge &o = *net.GetEdge(id);
			const Hit h = NearestOf(o, p);
			if (h.distance >= side + RulesOf(o).side + 0.8 || std::abs(o.Z(h.s) - e.z[i]) > 4.5) continue;
			/* Close to a crossing roads are close to each other. */
			bool meets = false;
			for (uint32_t node : {e.a, e.b}) meets |= (o.a == node || o.b == node) && (net.GetNode(node)->p.XY() - p).Length() < 70;
			if (o.kind == Kind::Track) for (double c : e.crossings) meets |= std::abs(c - s) < 45;
			if (!meets) return o.kind == Kind::Road ? "Another road is too close beside this one for that." : "A track is too close beside this road for that.";
		}
	}
	return nullptr;
}

bool ClearOfStops(const Layout &layout, uint32_t road, double s)
{
	for (auto &[id, b] : layout.berths) if (b.edge == road && s > b.from - tune::STOP_RAILS && s < b.to + tune::STOP_RAILS) return false;
	return true;
}

bool StopsFit(const Layout &layout, const Edge &e)
{
	for (double s : e.crossings) if (!ClearOfStops(layout, e.id, s)) return false;
	for (auto &[id, b] : layout.berths) if (b.edge == e.id && (b.from < e.cut_a - 0.01 || b.to > e.Length() - e.cut_b + 0.01)) return false;
	return true;
}

RoadChange PlanRoadChange(const Network &net, const std::vector<House> &houses, const ChangeRoad &c, const Surroundings *around)
{
	RoadChange plan;
	auto fail = [&](Vec3 where, const std::string &why) { plan.problem = why; plan.where = where; plan.after = nullptr; return plan; };
	const Vec2 a{c.ax / 1000.0, c.ay / 1000.0}, b{c.bx / 1000.0, c.by / 1000.0};
	const Hit from = net.Nearest(a, 11, Kind::Road, true), to = net.Nearest(b, 11, Kind::Road, true);
	if (from.edge == 0 || to.edge == 0) { const Vec2 p = from.edge ? b : a; return fail({p.x, p.y, 0}, "There is no road here."); }
	const RoadKind type = RoadKind(c.value);
	const RoadSpec &spec = SpecOf(type);
	const int32_t year = around ? around->year : 1930;
	if (c.what == ChangeRoad::What::Type && (c.value < 0 || c.value >= int8_t(RoadKind::COUNT))) return fail({a.x, a.y, 0}, "Choose a kind of road.");
	if (c.what == ChangeRoad::What::Type && year < spec.from) return fail({a.x, a.y, 0}, std::string(spec.name) + ": not before " + std::to_string(spec.from) + ".");
	if (c.what == ChangeRoad::What::Tram && c.value && year < SpecOf(RoadKind::Tramway).from) return fail({a.x, a.y, 0}, "Rails for trams: not before " + std::to_string(SpecOf(RoadKind::Tramway).from) + ".");
	std::vector<std::pair<uint32_t, bool>> way{{from.edge, to.s >= from.s}};
	if ((b - a).Length() >= 3) way = WayAlong(net, from, to, Kind::Road, 6000, false);
	if (way.empty()) return fail({b.x, b.y, 0}, "No road goes from the first place to this one, or it is more than 6 km.");

	auto after = std::make_shared<Network>(net);
	std::set<uint32_t> nodes;
	double cost = 0;
	for (auto [id, forward] : way) {
		const Edge &old = *net.GetEdge(id);
		const Vec3 middle = old.At(old.Length() / 2);
		auto now = std::make_shared<Edge>(old);
		const int8_t along = forward ? 1 : -1;
		switch (c.what) {
			case ChangeRoad::What::Type:
				if (old.road == type) continue;
				if (type == RoadKind::Highway && old.tram) return fail(middle, "Trams cannot use a highway. Take out their rails first.");
				if (spec.path && (old.tram || old.one_way)) return fail(middle, "First take out the rails of trams, and let people go both ways.");
				if (spec.path || type == RoadKind::Highway) for (uint32_t node : {old.a, old.b}) for (uint32_t o : net.GetNode(node)->edges) {
					const Edge &other = *net.GetEdge(o);
					if (o != id && other.kind == Kind::Road && (spec.path ? other.road == RoadKind::Highway : SpecOf(other.road).path)) return fail(net.GetNode(node)->p, "A path and a highway cannot meet.");
				}
				if (type == RoadKind::Highway && !old.crossings.empty()) return fail(old.At(old.crossings[0]), "A highway and a track cannot cross at the same height.");
				now->road = type;
				if (type == RoadKind::Highway && !old.one_way) now->one_way = along;
				if (type == RoadKind::Tramway) { now->tram = true; now->one_way = 0; }
				if (!spec.cars) now->toll = 0;
				break;
			case ChangeRoad::What::Flow:
				now->one_way = c.value == 0 ? 0 : c.value > 0 ? along : int8_t(-along);
				if (now->one_way == old.one_way) continue;
				if (old.road == RoadKind::Tramway) return fail(middle, "Trams drive both ways on their own track.");
				if (SpecOf(old.road).path) return fail(middle, "People go both ways on a path.");
				if (old.road == RoadKind::Highway && !now->one_way) return fail(middle, "A highway always has one direction. Make another road of it first.");
				break;
			case ChangeRoad::What::Toll:
				if (around && around->company && old.owner != around->company) return fail(middle, "You can only ask a toll on your own roads.");
				if (c.value < 0 || c.value > 3) return fail(middle, "Choose a toll: none, low, normal or high.");
				if (SpecOf(old.road).path || !SpecOf(old.road).cars) return fail(middle, "Nobody pays here.");
				now->toll = uint8_t(c.value);
				if (now->toll == old.toll) continue;
				break;
			default:
				now->tram = c.value != 0;
				if (now->tram == old.tram) continue;
				if (old.road == RoadKind::Highway) return fail(middle, "Trams cannot use a highway.");
				if (SpecOf(old.road).path) return fail(middle, "Trams cannot use a path.");
				if (old.road == RoadKind::Tramway) return fail(middle, "This track is only for trams. Make another road of it, or remove it.");
		}
		if (around && around->layout) for (auto &[n, b] : around->layout->berths) if (b.yard && b.edge == id) {
			if (b.rails && !now->tram) return fail(middle, "The yard for trams beside this road needs the rails. Remove that first.");
			if (now->one_way && now->one_way != old.one_way && around->streets && ((b.side == 1) == !around->streets->left_hand) != (now->one_way > 0)) return fail(middle, "In this direction nothing could reach the yard beside this road any more. Remove that first, or choose the other direction.");
			if (!b.rails && !SpecOf(now->road).cars) return fail(middle, "Nothing could reach the yard beside this road any more. Remove that first.");
		}
		if (now->one_way && now->one_way != old.one_way && around && around->streets) for (auto &[n, y] : around->streets->yards) if (y.edge == id && ((y.side == 1) == !around->streets->left_hand) != (now->one_way > 0)) return fail(middle, "In this direction nothing could leave the depot beside this road any more. Remove that first, or choose the other direction.");
		if (around && around->company && old.owner && old.owner != around->company) return fail(middle, "This road belongs to another company.");
		if (old.owner == 0 && around && around->company) {
			plan.town = true;
			if (now->road != old.road && ((type != RoadKind::Street && type != RoadKind::Avenue) || spec.lanes < SpecOf(old.road).lanes)) return fail(middle, "The town wants to keep this street, or get a wider one.");
		}
		plan.edges.push_back(id);
		const Rules &was = RulesOf(old), &rules = RulesOf(*now);
		if (now->road != old.road) {
			if (!HasDoors(type)) if (around && around->layout && HoldsStop(*around->layout, id)) return fail(middle, "There is a stop on this road. Remove that first.");
			double at = 0;
			for (const Arc &arc : old.path.arcs) {
				if (std::abs(arc.curve) > 1 / rules.radius + 1e-6) return fail(old.At(at + arc.length / 2), "This bend is too tight for that: " + std::to_string(std::llround(1 / std::abs(arc.curve))) + " m. It needs at least " + std::to_string(std::llround(rules.radius)) + " m.");
				at += arc.length;
			}
			for (size_t i = 0; i + 1 < old.z.size(); i++) if (rules.grade < was.grade && std::abs(old.z[i + 1] - old.z[i]) / old.Spacing() > rules.grade * 1.04) return fail(old.At(double(i) * old.Spacing()), "This road is too steep for that. At most " + std::to_string(std::llround(rules.grade * 100)) + "% is possible.");
			nodes.insert({old.a, old.b});
			plan.width |= rules.side != was.side;
			Vec3 where;
			if (rules.side > was.side) if (const char *why = NoRoom(net, houses, *now, around, where, &plan.houses)) return fail(where, why);
			if (rules.side > was.side && old.bridge_kind != BridgeKind::Auto) {
				std::vector<Vec3> line;
				for (size_t i = 0; i < old.line.size(); i++) line.push_back({old.line[i].x, old.line[i].y, old.z[i]});
				if (const std::string no = Unfit(old.bridge_kind, 3000, 0, 0, RoomBeside(net, rules.side, line, old.bridge, id)); !no.empty()) return fail(middle, no);
			}
			double ground = 0, high = 0, deep = 0;
			for (uint8_t bed : old.bridge) (bed == uint8_t(Bed::Bridge) ? high : bed == uint8_t(Bed::Tunnel) ? deep : ground) += old.Length() / double(old.bridge.size());
			cost += old.Length() * double(DIGGING) + ground * double(std::max<int64_t>(0, rules.price - was.price)) + (high * SpecOf(old.bridge_kind).price / 1000 + deep * 1.7) * double(std::max<int64_t>(0, rules.bridge - was.bridge));
			if (rules.side > was.side && around && around->woods) plan.trees += around->woods->CountAlong(old.Open(), rules.flat + 3);
		} else cost += old.Length() * double(c.what == ChangeRoad::What::Toll ? 0 : c.what == ChangeRoad::What::Flow ? SIGNS : now->tram ? TRAM_PRICE : RAILS_OUT);
		after->Replace(now);
	}
	if (plan.edges.empty()) return fail({a.x, a.y, 0}, "This road is like that already.");

	/* The crossings at its ends get another shape. */
	std::set<uint32_t> beside;
	for (uint32_t node : nodes) {
		const Vec3 p = net.GetNode(node)->p;
		if (!UpdateCuts(*after, node)) return fail(p, "There is not enough room for this crossing. The next one is too close.");
		if (!SoundCrossing(*after, node)) return fail(p, "These roads are too close beside each other for a crossing of that width.");
		plan.touched.push_back(node);
		beside.insert(after->GetNode(node)->edges.begin(), after->GetNode(node)->edges.end());
	}
	for (uint32_t id : beside) {
		const Edge &e = *after->GetEdge(id), &old = *net.GetEdge(id);
		if (around && around->layout && !StopsFit(*around->layout, e)) return fail(e.At(e.Length() / 2), "A stop is too close to the crossing for that. Remove it first.");
		for (double s : e.crossings) if (s < e.cut_a + 5 || s > e.Length() - e.cut_b - 5) return fail(e.At(s), "A track is too close to the crossing for that.");
		if ((e.cut_a > old.cut_a && !OnGround(e, 0, e.cut_a)) || (e.cut_b > old.cut_b && !OnGround(e, e.Length() - e.cut_b, e.Length()))) return fail(e.At(e.Length() / 2), "A bridge or a tunnel is too close to the crossing for that.");
	}
	if (!plan.houses.empty() && !c.houses) return fail(plan.houses[0]->p, plan.houses.size() == 1 ? "A house stands too close to this road for that. It would have to go." : std::to_string(plan.houses.size()) + " houses stand too close to this road for that. They would have to go.");
	plan.cost = std::llround(cost) + plan.trees * TREE_PRICE;
	for (const BuildingPtr &b : plan.houses) plan.cost += PullPrice(*b);
	if (around) plan.cost = plan.cost / 1000 * around->rate / 1000;
	plan.after = after;
	plan.ok = true;
	return plan;
}

Result World::Run(uint8_t player, const ChangeRoad &c, const Parallel &parallel)
{
	Result r;
	const RoadChange plan = PlanRoadChange(*this->net, *this->houses, c, this->LookAround({std::shared_ptr<void>(), this->woods.get()}, this->payer).get());
	if (!plan.ok) { r.message = plan.problem; return r; }
	if (this->traffic) if (r.message = this->traffic->Danger(*plan.after); !r.message.empty()) return r;
	const Edge &first = *this->net->GetEdge(plan.edges[0]);
	const Vec3 middle = first.At(first.Length() / 2);
	if (plan.town || !plan.houses.empty()) if (r.message = this->Council({c.bx / 1000.0, c.by / 1000.0}, plan.houses.empty() ? "road works" : "demolishing"); !r.message.empty()) return r;
	if (r.message = this->CannotPay(plan.cost); !r.message.empty()) return r;
	const int64_t cost = plan.cost - this->PullAll(player, plan.houses, r);
	r.end = middle;
	Past p;
	p.net_before = this->net;
	p.net_after = plan.after;
	std::vector<EdgePtr> before;
	for (uint32_t id : plan.edges) before.push_back(this->net->edges[id]);
	this->SetNet(plan.after);
	this->Pay(cost, p, r);
	r.cost = plan.cost;
	if (plan.width) {
		this->FreeLand(before, p.land);
		FitLand(this->land, *this->net, plan.edges, plan.touched, parallel, p.land);
		if (this->woods) {
			if (plan.trees > 0) this->Displease(p, middle.XY(), -plan.trees, 150);
			this->woods->Log(&p.woods);
			this->scars.Log(&p.scars);
			for (uint32_t id : plan.edges) {
				const Edge &e = *this->net->GetEdge(id);
				this->woods->ClearAlong(e.Open(), TreeRoom(e));
				this->scars.MarkAlong(e.Open(), RulesOf(e).flat + 3, this->woods->month);
			}
			this->woods->Log(nullptr);
			this->scars.Log(nullptr);
			this->woods_copy = nullptr;
		}
	}
	for (const LandChange &change : p.land) r.tiles.push_back(change.tile);
	this->Remember(player, std::move(p));
	if (!plan.houses.empty()) this->past[player].back().tied = true;
	r.ok = true;
	return r;
}

/** The houses go first. All of it is one step for undo, so what is built in their place is tied to them as well. */
int64_t World::PullAll(uint8_t player, const std::vector<BuildingPtr> &houses, Result &r)
{
	int64_t cost = 0;
	for (const BuildingPtr &b : houses) {
		const Result pulled = this->PullDown(player, b);
		if (b != houses[0]) this->past[player].back().tied = true;
		cost += pulled.cost;
		r.tiles.insert(r.tiles.end(), pulled.tiles.begin(), pulled.tiles.end());
	}
	return cost;
}

} // namespace rv
