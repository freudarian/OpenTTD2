// Riverfold: how towns choose new streets.
//
// A town looks for an empty place that no street reaches yet, and draws a street to it from the nearest one. It goes on
// until it meets another street, if there is one ahead. So the town fills up like a leaf with veins: blocks where there
// is room, and few dead ends. The plan itself is the same as for a player, with the same limits.
#include "rv/station.h"
#include "rv/town.h"

namespace rv {

static double Share(Random &r) { return r.Below(1000001) / 1e6; }
static int32_t Mm(double metres) { return int32_t(std::lround(metres * 1000)); }
static Vec2 Way(double turn) { return {Cos(turn), Sin(turn)}; }

/** Distance between streets that run beside each other: two rows of houses with gardens. */
static double GapOf(const TownData &t, Vec2 p)
{
	double base = t.pattern == Pattern::LargeBlocks ? 76 : t.pattern == Pattern::SmallBlocks ? 50 : 46;
	return base + RulesOf(t.lay, t.roomy).gap + (ZoneAt(t, p) >= Zone::Edge ? 8 : 0);
}

/** Small bridges and gentle slopes only. */
static bool Fine(const TownLand &w, const Plan &plan)
{
	if (!plan.ok || plan.grade > 0.088) return false;
	double bridge = 0;
	for (uint8_t s : plan.state) bridge += s == 1;
	if (bridge * plan.length / double(plan.state.size()) > 36) return false;
	if (plan.radius < 24) return false;
	for (uint32_t id : plan.fresh) if (!plan.after->GetEdge(id)->crossings.empty() && !w.rules.crossings) return false;
	/* Not over the square of a station. */
	if (w.around && w.around->layout) for (uint32_t id : plan.fresh) {
		const Edge &e = *plan.after->GetEdge(id);
		for (auto &[n, s] : w.around->layout->slabs) if (s.square && (s.HallAt().XY() - e.path.At(e.Length() / 2)).Length() < e.Length() / 2 + 60) for (Vec2 q : e.line) if (s.OnSquare(q, RulesOf(e).side + 0.3)) return false;
	}
	/* Its bank must not bury the house next to it. */
	for (uint32_t id : plan.fresh) {
		const Edge &e = *plan.after->GetEdge(id);
		for (size_t k = 0; k < e.line.size(); k += 2) {
			if (e.On(double(k) * e.Length() / double(e.line.size() - 1)) != Bed::Ground) continue;
			const Vec2 q = e.line[k], wide{LONGEST, LONGEST};
			const double z = e.z[k] - RulesOf(e).drop;
			for (const BuildingPtr &b : w.buildings.Near(q - wide, q + wide)) if (z > b->p.z + 0.3 + std::max(0.0, b->Distance(q) - RulesOf(e).flat) * 0.5) return false;
		}
	}
	/* No sharp corners between streets: houses need room there. */
	for (uint32_t id : plan.touched) {
		const Node &n = *plan.after->GetNode(id);
		if (n.edges.size() > 4) return false;
		for (size_t i = 0; i < n.edges.size(); i++) for (size_t k = i + 1; k < n.edges.size(); k++) if (plan.after->GetEdge(n.edges[i])->Away(id).Dot(plan.after->GetEdge(n.edges[k])->Away(id)) > 0.62) return false;
	}
	return true;
}

static bool Frozen(const TownLand &w, Vec2 p)
{
	for (const District &d : w.districts) if ((d.frozen || d.wish == Wish::Empty || d.wish == Wish::Park) && d.Has(p)) return true;
	return false;
}

bool PlanMainStreet(const TownLand &w, TownData &town, double length, Plan &out)
{
	const Vec2 c = town.Centre();
	double best = 1e18;
	const double first = Share(town.random) * PI;
	Draft choice;
	for (int k = 0; k < 24; k++) {
		/* The direction with the gentlest land, a little shorter if it must be. */
		double turn = first + k * PI / 12, part = k < 12 ? 1 : 0.6;
		Vec2 way = Way(turn), a = c - way * (length * 0.5 * part), b = c + way * (length * 0.5 * part);
		double rough = part < 1 ? 25 : 0, before = w.land.Height(a.x, a.y);
		for (int i = 1; i <= 12; i++) {
			Vec2 q = Vec2{Lerp(a.x, b.x, i / 12.0), Lerp(a.y, b.y, i / 12.0)};
			double z = w.land.Height(q.x, q.y);
			rough += std::abs(z - before) + (w.land.Water(q.x, q.y, z) != Terrain::NO_WATER || z < 1 ? 40 : 0);
			before = z;
		}
		if (rough >= best) continue;
		Draft d;
		d.ax = Mm(a.x); d.ay = Mm(a.y); d.bx = Mm(b.x); d.by = Mm(b.y);
		Plan plan = MakePlan(w.land, w.net, {}, d, w.around);
		if (!Fine(w, plan)) continue;
		best = rough; choice = d; town.axis = turn;
	}
	if (best > 1e17) return false;
	out = MakePlan(w.land, w.net, {}, choice, w.around);
	return out.ok;
}

bool PlanStreet(const TownLand &w, TownData &town, double reach, Plan &out)
{
	struct Idea { double score; int number; Draft draft; };
	std::vector<Idea> ideas;
	Random &r = town.random;
	const Vec2 c = town.Centre();
	for (int n = 0; n < 34; n++) {
		double u = Share(r);
		double v = Share(r);
		double wobble = Share(r) - 0.5;
		double more = Share(r);
		double luck = Share(r);
		Vec2 q = c + Way(v * 2 * PI) * (reach * std::sqrt(u));
		if (std::abs(q.x) > w.land.Reach().x - 70 || std::abs(q.y) > w.land.Reach().y - 70 || Frozen(w, q)) continue;
		/* Large towns become more regular at their edge. */
		const bool regular = town.lay != TownLay::Toy && (town.pattern >= Pattern::SmallBlocks || (town.pattern == Pattern::Joined && (q - c).Length() > 180));
		const double gap = GapOf(town, q);
		Hit h = w.net.Nearest(q, 170, Kind::Road);
		if (h.edge == 0 || h.distance < gap * 0.8) continue;
		const Edge &e = *w.net.GetEdge(h.edge);
		const double block = town.pattern == Pattern::LargeBlocks ? 104 : 72;
		if (regular) {
			/* Whole blocks from the corner, so that streets meet each other. */
			h.s = e.Length() < block * 1.6 ? (h.s < e.Length() / 2 ? 0 : e.Length()) : std::round(h.s / block) * block;
			if (h.s > e.Length() - block * 0.4) h.s = e.Length();
		}
		if (e.OnBridge(h.s)) continue;
		uint32_t node = h.s < 27 ? e.a : h.s > e.Length() - 27 ? e.b : 0;
		Vec2 a = node ? w.net.GetNode(node)->p.XY() : e.path.At(h.s), way = (q - a).Unit();
		if (!node) { Vec2 across = e.path.Direction(h.s).Left(); way = way.Dot(across) > 0 ? across : across * -1; }
		bool ahead = false;
		if (node) {
			const Node &corner = *w.net.GetNode(node);
			if (corner.edges.size() >= 4) continue;
			ahead = corner.edges.size() == 1;
			bool sharp = false;
			for (uint32_t id : corner.edges) sharp |= w.net.GetEdge(id)->Away(node).Dot(way) > (ahead ? regular ? 0.3 : -0.5 : 0.35);
			if (sharp) continue;
			/* At a crossing go straight on, or at a right angle. */
			if (!ahead || regular) { Vec2 d = w.net.GetEdge(corner.edges[0])->Away(node); way = std::abs(d.Dot(way)) > 0.7 ? d * -1 : d.Left().Dot(way) > 0 ? d.Left() : d.Left() * -1; }
		} else if (!regular) { double turn = Atan2(way.y, way.x) + wobble * (town.lay == TownLay::Desert ? 0.7 : 0.35); way = Way(turn); }
		double length = std::clamp(h.distance + 12 + 45 * more, town.lay == TownLay::Desert ? 38.0 : 48.0, 150.0);
		if (regular) length = block;
		Vec2 b = a + way * length;

		/* Another street ahead: join it, so that a block closes. */
		bool joined = false;
		const double look = town.pattern == Pattern::Loose ? 62 : 76;
		for (double far = 40; far <= length + look && !joined; far += 9) {
			Vec2 p = a + way * far;
			Hit j = w.net.Nearest(p, 15, Kind::Road);
			if (j.edge == 0 || (j.edge == h.edge && std::abs(j.s - h.s) < 60)) continue;
			const Edge &o = *w.net.GetEdge(j.edge);
			if (o.OnBridge(j.s)) break;
			uint32_t end = j.s < 30 ? o.a : j.s > o.Length() - 30 ? o.b : 0;
			if (end && w.net.GetNode(end)->edges.size() >= 4) break;
			Vec2 to = end ? w.net.GetNode(end)->p.XY() : o.path.At(j.s);
			if ((to - a).Length() < 40 || (to - a).Unit().Dot(way) < 0.86) break;
			b = to; joined = true;
		}
		length = (b - a).Length();
		/* Not close beside another street. */
		bool close = false;
		for (double t = 24; t < length + (joined ? -20 : 20) && !close; t += 8) {
			Vec2 p = a + (b - a).Unit() * t;
			double least = std::min({gap * 0.86, t * 0.8, joined ? (length - t) * 0.8 : 1e9});
			close = w.net.Nearest(p, least, Kind::Road).edge != 0;
		}
		if (close || Frozen(w, b)) continue;
		double za = w.land.Height(a.x, a.y), zb = w.land.Height(b.x, b.y), steep = std::abs(zb - za) / length;
		if (steep > 0.10 || zb < 1.2) continue;
		if (std::abs(b.x) > w.land.Reach().x - 60 || std::abs(b.y) > w.land.Reach().y - 60) continue;
		Idea idea;
		idea.number = n;
		idea.score = 0.9 * (b - c).Length() / reach + 7 * steep - (joined ? 0.55 : 0) + 0.35 * luck + (ahead ? -0.25 : 0);
		Draft &d = idea.draft;
		d.ax = Mm(a.x); d.ay = Mm(a.y); d.bx = Mm(b.x); d.by = Mm(b.y);
		d.straight = regular;
		/* The kind of street that a player wished for here. */
		for (const District &wish : w.districts) if (wish.road && wish.Has((a + b) * 0.5)) d.road = SpecOf(RoadKind(wish.road - 1)).from <= w.year ? RoadKind(wish.road - 1) : RoadKind::Street;
		/* Side streets in the desert are narrow. What goes on from a wider one stays as wide. */
		if (town.lay == TownLay::Desert && d.road == RoadKind::Street && !(ahead && e.road == RoadKind::Street)) d.road = RoadKind::Lane;
		if (!regular && !ahead) { Vec2 out_way = Way(Atan2(way.y, way.x) + wobble * (town.lay == TownLay::Toy ? 1.5 : 0.5)); d.has_dir = true; d.dx = Mm(a.x + out_way.x * 40); d.dy = Mm(a.y + out_way.y * 40); }
		/* In the toy world a street that goes on winds as well. */
		if (ahead && town.lay == TownLay::Toy) { const Vec2 on = w.net.GetEdge(w.net.GetNode(node)->edges[0])->Away(node) * -1; d.has_dir = true; d.dx = Mm(a.x + on.x * 40); d.dy = Mm(a.y + on.y * 40); }
		ideas.push_back(idea);
	}
	std::sort(ideas.begin(), ideas.end(), [](const Idea &x, const Idea &y) { return x.score != y.score ? x.score < y.score : x.number < y.number; });
	for (size_t i = 0; i < ideas.size() && i < 5; i++) {
		out = MakePlan(w.land, w.net, {}, ideas[i].draft, w.around);
		if (Fine(w, out)) return true;
	}
	return false;
}

bool PlanTunnel(const TownLand &w, TownData &town, double reach, Plan &out)
{
	Random &r = town.random;
	const Vec2 c = town.Centre();
	/* A few in a large town, one in a small one. */
	int have = 0;
	for (uint32_t id : w.net.Near(c.x - reach * 1.6, c.y - reach * 1.6, c.x + reach * 1.6, c.y + reach * 1.6)) {
		const Edge &e = *w.net.GetEdge(id);
		if (e.kind != Kind::Road || e.road == RoadKind::Highway) continue;
		for (double s = 10; s < e.Length(); s += 20) if (e.InTunnel(s)) { have++; break; }
	}
	if (have > town.people / 5000) return false;
	struct Idea { double score; int number; Draft draft; };
	std::vector<Idea> ideas;
	for (int n = 0; n < 30; n++) {
		const double u = Share(r);
		const double v = Share(r);
		const Vec2 q = c + Way(v * 2 * PI) * (reach * std::sqrt(0.1 + 0.9 * u));
		const Hit h = w.net.Nearest(q, 120, Kind::Road);
		if (h.edge == 0) continue;
		const Edge &e = *w.net.GetEdge(h.edge);
		if (!HasDoors(e.road) || e.On(h.s) != Bed::Ground) continue;
		const uint32_t node = h.s < 27 ? e.a : h.s > e.Length() - 27 ? e.b : 0;
		const Vec2 a = node ? w.net.GetNode(node)->p.XY() : e.path.At(h.s);
		Vec2 way = node ? e.Away(node) * -1 : e.path.Direction(h.s).Left() * ((q - a).Dot(e.path.Direction(h.s).Left()) < 0 ? -1 : 1);
		if (node) {
			const Node &corner = *w.net.GetNode(node);
			if (corner.edges.size() >= 4) continue;
			bool sharp = false;
			for (uint32_t id : corner.edges) sharp |= w.net.GetEdge(id)->Away(node).Dot(way) > 0.35;
			if (sharp) continue;
		}
		/* Up against a hill, and down again behind it. */
		const double za = w.land.Height(a.x, a.y);
		double top = za;
		for (double far = 20; far <= 500; far += 10) {
			const Vec2 b = a + way * far;
			if (std::abs(b.x) > w.land.Reach().x - 70 || std::abs(b.y) > w.land.Reach().y - 70) break;
			const double z = w.land.Height(b.x, b.y);
			if (w.land.Water(b.x, b.y, z) != Terrain::NO_WATER || z < 1.2) break;
			top = std::max(top, z);
			if (far < 90 || top < std::max(za, z) + 9 || std::abs(z - za) > far * 0.09) continue;
			/* There must be room for houses, and no street yet. */
			const Vec2 on = b + way * 45, left = b + way.Left() * 45, right = b - way.Left() * 45;
			double rough = 0;
			for (Vec2 p : {on, left, right}) rough = std::max(rough, std::abs(w.land.Height(p.x, p.y) - z));
			if (rough > 5) continue;
			if (Frozen(w, b) || (b - c).Length() > reach * 1.6 || w.net.Nearest(b, 60, Kind::Road).edge) break;
			Idea idea;
			idea.number = n;
			idea.score = far / 100 + rough / 5 + (b - c).Length() / reach;
			Draft &d = idea.draft;
			d.ax = Mm(a.x); d.ay = Mm(a.y); d.bx = Mm(b.x); d.by = Mm(b.y);
			d.straight = d.steady = true;
			d.wish = Draft::Wish::Structures;
			ideas.push_back(idea);
			break;
		}
	}
	std::sort(ideas.begin(), ideas.end(), [](const Idea &x, const Idea &y) { return x.score != y.score ? x.score < y.score : x.number < y.number; });
	for (size_t i = 0; i < ideas.size() && i < 3; i++) {
		out = MakePlan(w.land, w.net, {}, ideas[i].draft, w.around);
		if (Fine(w, out) && out.tunnel_length > 20) return true;
	}
	return false;
}

bool PlanAgain(const TownLand &w, const Draft &draft, Plan &out)
{
	out = MakePlan(w.land, w.net, {}, draft, w.around);
	return Fine(w, out);
}

} // namespace rv
