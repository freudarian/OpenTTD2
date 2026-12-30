// Riverfold: one track through all its pieces, and how a part of it becomes level.
#include "rv/run.h"
#include "rv/rails.h"
#include "rv/station.h"
#include <algorithm>
#include <cstdio>

namespace rv {

Run::Run(const Network &net, const Layout &layout, const Rails *rails, uint8_t company, uint32_t edge, double s, bool on_from) : net(net), layout(layout), rails(rails), company(company)
{
	const Edge *first = net.GetEdge(edge);
	if (!first || first->kind != Kind::Track || (first->owner && first->owner != company)) return;
	std::vector<Link> before, after;
	std::set<uint32_t> seen{edge};
	auto walk = [&](uint32_t node, uint32_t from, double done, std::vector<Link> &out, bool &open) {
		while (done < RUN_REACH) {
			const Node &n = *net.GetNode(node);
			if (n.edges.size() == 1) {
				open = true;
				if (rails) for (auto &[id, d] : rails->depots) open &= d.node != node;
				return;
			}
			if (n.edges.size() != 2) return;
			const uint32_t id = n.edges[0] == from ? n.edges[1] : n.edges[0];
			const Edge *e = net.GetEdge(id);
			if (!e || e->kind != Kind::Track || e->a == e->b || (e->owner && e->owner != company) || seen.contains(id)) return;
			if (net.GetEdge(from)->Away(node).Dot(e->Away(node)) > -0.95) return; // Two ends that only lie at the same place.
			seen.insert(id);
			out.push_back({id, e->a != node, 0, e->Length()});
			done += e->Length();
			node = e->a == node ? e->b : e->a;
			from = id;
		}
	};
	const double ahead = on_from ? first->Length() - s : s;
	walk(on_from ? first->a : first->b, edge, first->Length() - ahead, before, this->free[0]);
	walk(on_from ? first->b : first->a, edge, ahead, after, this->free[1]);
	for (size_t i = before.size(); i-- > 0;) { this->links.push_back(before[i]); this->links.back().turned = !before[i].turned; }
	this->links.push_back({edge, !on_from, 0, first->Length()});
	const size_t mine = this->links.size() - 1;
	this->links.insert(this->links.end(), after.begin(), after.end());
	for (Link &l : this->links) { l.at = this->length; this->length += l.length; }
	this->start = this->OnRun(this->links[mine], s);
	const int count = std::max(3, int(this->length / 2) + 1);
	this->step = this->length / (count - 1);
	this->z.resize(size_t(count));
	size_t k = 0;
	for (int i = 0; i < count; i++) {
		const double u = std::min(i * this->step, this->length);
		while (k + 1 < this->links.size() && u > this->links[k + 1].at) k++;
		this->z[size_t(i)] = net.GetEdge(this->links[k].edge)->Z(std::clamp(this->Inside(this->links[k], u), 0.0, this->links[k].length));
	}
	this->held.assign(size_t(count), -1);
}

const Run::Link &Run::LinkAt(double u) const
{
	size_t k = 0;
	while (k + 1 < this->links.size() && u > this->links[k + 1].at) k++;
	return this->links[k];
}
Vec3 Run::At(double u) const { const Link &l = this->LinkAt(u); return this->net.GetEdge(l.edge)->At(std::clamp(this->Inside(l, u), 0.0, l.length)); }
Bed Run::On(double u) const { const Link &l = this->LinkAt(u); return this->net.GetEdge(l.edge)->On(std::clamp(this->Inside(l, u), 0.0, l.length)); }

Path Run::Part(double from, double to) const
{
	Path out;
	for (const Link &l : this->links) {
		const double lo = std::max(0.0, from - l.at), hi = std::min(l.length, to - l.at);
		if (hi - lo < 1e-6) continue;
		const Path &path = this->net.GetEdge(l.edge)->path;
		out.Append(l.turned ? path.Reversed().Part(lo, hi) : path.Part(lo, hi));
	}
	return out;
}

double Run::Nearest(Vec2 p, double &distance) const
{
	distance = 1e18;
	double u = 0;
	for (const Link &l : this->links) if (const Hit h = NearestOf(*this->net.GetEdge(l.edge), p); h.distance < distance) { distance = h.distance; u = this->OnRun(l, h.s); }
	return u;
}

/** Bridges, crossings and platforms keep their height. @param with Tracks that move together with this one. */
bool Run::HeldAt(const Edge &e, double s, const std::set<uint32_t> &with) const
{
	if (e.On(s) != Bed::Ground) return true;
	for (auto &[id, b] : this->layout.berths) if (b.edge == e.id && b.kind != StopKind::Air && b.kind != StopKind::Dock && s > b.from - 1 && s < b.to + 1) return true;
	const Vec3 p = e.At(s);
	for (uint32_t id : this->net.Near(p.x - 12, p.y - 12, p.x + 12, p.y + 12)) {
		if (id == e.id || with.contains(id)) continue;
		const Edge &o = *this->net.GetEdge(id);
		/* The way over a level crossing is flat for some metres. */
		if (o.kind == Kind::Road) for (double c : o.crossings) if ((o.path.At(c) - p.XY()).Length() < 7) return true;
		const Hit h = NearestOf(o, p.XY());
		const double up = o.Z(h.s) - p.z;
		if (h.distance > RulesOf(e).side + RulesOf(o).side || std::abs(up) > 14) continue;
		if (std::abs(up) > 3 || h.distance < 3.5) return true;
	}
	return false;
}
bool Run::Held(int i) const
{
	int8_t &known = this->held[size_t(i)];
	if (known < 0) {
		std::set<uint32_t> with;
		for (const Link &l : this->links) with.insert(l.edge);
		const Link &l = this->LinkAt(std::min(i * this->step, this->length));
		const Edge &e = *this->net.GetEdge(l.edge);
		known = this->HeldAt(e, std::clamp(this->Inside(l, i * this->step), 0.0, l.length), with);
	}
	return known;
}

Run::Level Run::MakeLevel(double from, double to) const
{
	Level out;
	const Rules &rules = RulesOf(Kind::Track);
	const int last = int(this->z.size()) - 1, i0 = std::clamp(int(from / this->step) - 1, 0, last - 1), i1 = std::clamp(int(std::ceil(to / this->step)) + 1, i0 + 1, last); // One step more, so that it is level up to its ends.
	auto text = [](const char *format, auto... values) { char t[300]; std::snprintf(t, sizeof t, format, values...); return std::string(t); };
	double low = 1e18, high = -1e18;
	for (int i = i0; i <= i1; i++) { low = std::min(low, this->z[i]); high = std::max(high, this->z[i]); }
	out.slope = (high - low) / std::max(1.0, (i1 - i0) * this->step);
	out.from = out.to = from;
	out.heights = this->z;
	out.z = (low + high) / 2;
	if (high - low < 0.01) { out.ok = true; return out; }

	/* What inside it needs its height decides about the height of all. */
	bool must = false;
	double hold = 0;
	for (int i = i0; i <= i1; i++) if ((i == 0 && !this->free[0]) || (i == last && !this->free[1]) || this->Held(i)) {
		if (must && std::abs(this->z[i] - hold) > 0.05) {
			out.problem = text("The track climbs %.1f%% here, and a bridge, a crossing or a switch keeps it at this height, so it cannot become level.", out.slope * 100);
			return out;
		}
		if (!must) hold = this->z[i];
		must = true;
	}
	std::vector<double> tries;
	if (must) tries.push_back(hold);
	else for (int k = 0; k <= 12; k++) { tries.push_back(out.z + k * 0.5); if (k) tries.push_back(out.z - k * 0.5); }

	double least = 1e18; // The missing length of the best try.
	/* A short ramp first, so that as little as possible changes. */
	for (double reach : {120.0, 240.0, 480.0, 960.0, RUN_REACH}) {
		const int lo = std::max(0, i0 - int(reach / this->step)), hi = std::min(last, i1 + int(reach / this->step));
		for (double z : tries) {
			bool near = true;
			for (int i = i0; i <= i1 && near; i++) near = std::abs(this->z[i] - z) < 7;
			if (!near) continue;
			/* The next place on each side that keeps its height must be far enough away. */
			double missing = 0;
			auto look = [&](int way) {
				const int edge = way < 0 ? i0 : i1, stop = way < 0 ? lo : hi, end = way < 0 ? 0 : last;
				for (int i = edge; i != stop + way; i += way) {
					if (i == edge && i != end) continue;
					const bool open = i == end && this->free[way < 0 ? 0 : 1];
					if (i != stop && !this->Held(i)) continue;
					if (open && !this->Held(i)) return;
					const double room = std::abs(i - edge) * this->step, need = std::abs(this->z[i] - z) / rules.grade;
					if (need > room) missing = std::max(missing, need - room);
				}
			};
			look(-1); look(1);
			if (missing > 0) { least = std::min(least, missing); continue; }

			ProfileWish wish;
			wish.spacing = this->step; wish.limit = rules.grade; wish.soft = rules.soft;
			wish.ground.assign(this->z.begin() + lo, this->z.begin() + hi + 1);
			const int n = hi - lo;
			wish.fixed[0] = this->z[lo]; wish.fixed[n] = this->z[hi];
			auto slope = [&](int i) { const int a = std::max(0, i - 1), b = std::min(last, i + 1); return (this->z[b] - this->z[a]) / ((b - a) * this->step); };
			wish.has_start = lo > 0 || !this->free[0]; wish.has_end = hi < last || !this->free[1];
			wish.start = lo == 0 ? (this->z[1] - this->z[0]) / this->step : slope(lo); wish.end = hi == last ? (this->z[last] - this->z[last - 1]) / this->step : slope(hi);
			for (int i = lo + 1; i < hi; i++) if ((i < i0 || i > i1) && this->Held(i)) wish.fixed[i - lo] = this->z[i];
			for (int side : {0, 1}) if (side ? hi == last && this->free[1] : lo == 0 && this->free[0]) {
				/* A loose end comes along as far as it has to. */
				const double room = std::max(0.0, (side ? hi - i1 : i0 - lo) * this->step - rules.soft) * rules.grade * 0.9;
				wish.fixed[side ? n : 0] = std::clamp(side ? this->z[hi] : this->z[lo], z - room, z + room);
			}
			for (int i = std::max(i0, lo); i <= std::min(i1, hi); i++) wish.fixed[i - lo] = z;
			if (lo == i0) wish.has_start = false;
			if (hi == i1) wish.has_end = false;
			const std::vector<double> made = Profile(wish);
			double worst = 0;
			for (int i = 0; i < n; i++) worst = std::max(worst, std::abs(made[i + 1] - made[i]) / this->step);
			if (worst > rules.grade * 1.04) { least = std::min(least, std::max(10.0, (worst / rules.grade - 1) * 200)); continue; }
			std::copy(made.begin(), made.end(), out.heights.begin() + lo);
			out.z = z; out.from = lo == 0 ? -1 : lo * this->step; out.to = hi == last ? this->length + 1 : hi * this->step; out.ok = true; // The last bit of a millimetre must not leave out an end.
			return out;
		}
	}
	out.short_of = least < 1e17 ? std::max(10.0, std::ceil(least / 10) * 10) : 0;
	out.problem = text("The track climbs %.1f%% here, and a platform is level. The climb beside it can be %.1f%% at most, so it needs about %.0f m more before the next switch, bridge, crossing or platform.", out.slope * 100, rules.grade * 100, std::max(10.0, out.short_of));
	return out;
}

double Run::HeightAt(const Level &level, double u) const
{
	const double at = std::clamp(u / this->step, 0.0, double(this->z.size() - 1));
	const size_t i = std::min(size_t(at), this->z.size() - 2);
	return Lerp(level.heights[i], level.heights[i + 1], at - double(i));
}

/** The tracks beside it go up and down by the same. False when one of them can't: then nothing was changed. */
bool Run::Shift(const Level &level, Network &after, std::set<uint32_t> &moved) const
{
	std::set<uint32_t> with;
	for (const Link &l : this->links) with.insert(l.edge);
	std::vector<uint32_t> todo;
	const size_t own = with.size();
	auto change = [&](double u) { const double at = std::clamp(u / this->step, 0.0, double(this->z.size() - 1)); const size_t i = std::min(size_t(at), this->z.size() - 2); return this->HeightAt(level, u) - Lerp(this->z[i], this->z[i + 1], at - double(i)); };
	for (int i = int(level.from / this->step); i <= int(level.to / this->step + 0.5) && i < int(this->z.size()); i += 3) {
		if (std::abs(level.heights[i] - this->z[i]) < 0.02) continue;
		const Vec3 p = this->At(std::min(i * this->step, this->length));
		for (uint32_t id : this->net.Near(p.x - 8, p.y - 8, p.x + 8, p.y + 8)) {
			const Edge &o = *this->net.GetEdge(id);
			if (o.kind != Kind::Track || with.contains(id)) continue;
			if (const Hit h = NearestOf(o, p.XY()); h.distance < 2 * RulesOf(o).flat + 0.6 && std::abs(o.Z(h.s) - p.z) < 1.5) { with.insert(id); todo.push_back(id); }
		}
	}
	if (todo.empty()) return true;
	std::vector<std::shared_ptr<Edge>> made;
	std::map<uint32_t, double> nodes;
	while (!todo.empty()) {
		const uint32_t id = todo.back();
		todo.pop_back();
		if (with.size() > own + 12) return false;
		const Edge &e = *this->net.GetEdge(id);
		if (e.owner && e.owner != this->company) return false;
		auto now = std::make_shared<Edge>(e);
		const double space = e.Spacing();
		for (size_t i = 0; i < e.z.size(); i++) {
			double far;
			const double u = this->Nearest(e.line[i], far);
			/* Where the run itself ends there is nothing left to follow. */
			const double by = u <= 0 && !this->free[0] ? 0 : u >= this->length && !this->free[1] ? 0 : change(u);
			if (std::abs(by) < 1e-6) continue;
			if (std::abs(by) > 0.005 && (far > 14 || this->HeldAt(e, std::min(double(i) * space, e.Length()), with))) return false;
			now->z[i] += by;
		}
		for (size_t i = 0; i + 1 < now->z.size(); i++) if (const double is = std::abs(now->z[i + 1] - now->z[i]) / space; is > RulesOf(e).grade * 1.06 && is > std::abs(e.z[i + 1] - e.z[i]) / space + 1e-4) return false;
		for (int end : {0, 1}) {
			const uint32_t node = end ? e.b : e.a;
			const double z = end ? now->z.back() : now->z.front();
			if (std::abs(z - (end ? e.z.back() : e.z.front())) < 1e-9) continue;
			if (this->rails) for (auto &[n, d] : this->rails->depots) if (d.node == node) return false;
			nodes.emplace(node, z);
			for (uint32_t other : this->net.GetNode(node)->edges) if (!with.contains(other)) { with.insert(other); todo.push_back(other); }
		}
		made.push_back(now);
	}
	/* All that meet at a node have exactly its height. */
	for (auto &e : made) {
		if (auto n = nodes.find(e->a); n != nodes.end()) e->z.front() = n->second;
		if (auto n = nodes.find(e->b); n != nodes.end()) e->z.back() = n->second;
	}
	for (auto &e : made) { bool same = true; const Edge &old = *this->net.GetEdge(e->id); for (size_t i = 0; i < old.z.size(); i++) same &= old.z[i] == e->z[i]; if (same) continue; moved.insert(e->id); after.Replace(e); }
	for (auto &[id, z] : nodes) { auto n = std::make_shared<Node>(*after.GetNode(id)); n->p.z = z; after.nodes.Change(id) = n; }
	return true;
}

std::string Run::Apply(const Level &level, Network &after, std::vector<uint32_t> &changed, double &earth) const
{
	std::set<uint32_t> moved;
	if (!this->Shift(level, after, moved)) {
		/* It stays. That is only possible where both have their own bed. */
		const double side = RulesOf(Kind::Track).side;
		std::set<uint32_t> own;
		for (const Link &l : this->links) own.insert(l.edge);
		for (int i = int(level.from / this->step); i <= int(level.to / this->step + 0.5) && i < int(this->z.size()); i++) {
			if (std::abs(level.heights[i] - this->z[i]) < 0.3) continue;
			const Vec3 p = this->At(std::min(i * this->step, this->length));
			for (uint32_t id : this->net.Near(p.x - 8, p.y - 8, p.x + 8, p.y + 8)) {
				const Edge &o = *this->net.GetEdge(id);
				if (o.kind != Kind::Track || own.contains(id)) continue;
				const Hit h = NearestOf(o, p.XY());
				if (h.distance > 2 * side || std::abs(o.Z(h.s) - p.z) > 3) continue;
				if (std::abs(level.heights[i] - o.Z(h.s)) > std::max(1.0, std::abs(this->z[i] - o.Z(h.s)) + 0.3)) return "The track beside this one is not level here, and it cannot follow. Build the platform where both are level.";
			}
		}
	}
	std::map<uint32_t, double> nodes; // Both pieces that meet there get exactly the same height.
	for (const Link &l : this->links) {
		if (l.at > level.to || l.at + l.length < level.from) continue;
		const Edge &e = *this->net.GetEdge(l.edge);
		auto now = std::make_shared<Edge>(e);
		const double space = e.Spacing();
		bool other = false;
		for (size_t i = 0; i < e.z.size(); i++) {
			const double u = this->OnRun(l, std::min(double(i) * space, l.length));
			if (u < level.from || u > level.to) continue;
			const double z = this->HeightAt(level, u);
			if (std::abs(z - e.z[i]) < 1e-6) continue;
			now->z[i] = z;
			other = true;
		}
		if (!other) continue;
		for (int end : {0, 1}) {
			const uint32_t node = end ? e.b : e.a;
			double &mine = end ? now->z.back() : now->z.front();
			const double z = mine = nodes.emplace(node, mine).first->second;
			if (after.GetNode(node)->p.z == z) continue;
			auto n = std::make_shared<Node>(*after.GetNode(node));
			n->p.z = z;
			after.nodes.Change(node) = n;
		}
		after.Replace(now);
		moved.insert(l.edge);
	}
	for (uint32_t id : moved) {
		const Edge &was = *this->net.GetEdge(id), &is = *after.GetEdge(id);
		for (size_t i = 0; i < is.z.size(); i++) earth += EarthPrice(std::abs(is.z[i] - was.z[i])) * is.Spacing() * 2 * RulesOf(is).flat;
		changed.push_back(id);
	}
	return "";
}

} // namespace rv
