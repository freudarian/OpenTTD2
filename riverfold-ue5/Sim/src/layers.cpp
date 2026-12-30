// Riverfold: one line with many layers. See layers.h.
#include "rv/layers.h"

namespace rv {

const std::vector<Design> &OwnDesigns()
{
	using W = Layer::What;
	auto grass = [](int32_t wide) { Layer l; l.wide = wide; return l; };
	auto trees = [](int32_t wide, TreeKind kind = TreeKind::Mix) { Layer l; l.what = W::Trees; l.wide = wide; l.tree = kind; return l; };
	auto road = [](RoadKind kind) { Layer l; l.what = W::Road; l.road = kind; return l; };
	auto edge = [](W what) { Layer l; l.what = what; return l; };
	auto plots = [](int32_t wide, uint8_t wish = 0, uint8_t dense = 1) { Layer l; l.what = W::Plots; l.wide = wide; l.wish = wish; l.dense = dense; return l; };
	static const std::vector<Design> list = {
		{"River promenade", {grass(1000), road(RoadKind::Cyclepath), trees(8000), road(RoadKind::Footpath)}, {trees(8000)}},
		{"Green lane", {trees(7000)}, {trees(7000)}},
		{"City boulevard", {trees(7000), road(RoadKind::Tramway), grass(1500), road(RoadKind::Cyclepath)}, {trees(7000), road(RoadKind::Cyclepath)}},
		{"Stone quay", {trees(7000), road(RoadKind::Footpath), grass(1000), edge(W::Wall)}, {trees(7000)}},
		{"Steps to the water", {grass(1000), road(RoadKind::Cyclepath), trees(8000), edge(W::Steps)}, {trees(7000)}},
		{"New street", {plots(26000)}, {plots(26000)}},
		{"Garden street", {trees(5000), plots(30000, 1, 0)}, {trees(5000), plots(30000, 1, 0)}},
		{"Cycle road", {grass(1500), road(RoadKind::Cyclepath)}, {grass(1500), road(RoadKind::Cyclepath)}},
	};
	return list;
}

/** How much of a line stays free where it joins something, so that nothing beside it lies on that. */
static double CutAt(const Network &net, const Snap &snap, Vec2 along, double reach)
{
	double cut = 0;
	auto pass = [&](const Edge &e, Vec2 way, bool ends) {
		const double same = way.Dot(along);
		/* The line goes on from the end of this one, and so does everything beside it. */
		if (ends && same < -0.9) return;
		const double across = std::max(0.3, std::abs(way.Cross(along)));
		cut = std::max(cut, (RulesOf(e).side + 4 + reach * std::abs(same)) / across);
	};
	if (snap.type == Snap::OnEdge) if (const Edge *e = net.GetEdge(snap.id)) pass(*e, e->path.Direction(snap.s), false);
	if (snap.type == Snap::AtNode) if (const Node *n = net.GetNode(snap.id)) for (uint32_t id : n->edges) pass(*net.GetEdge(id), net.GetEdge(id)->Away(snap.id), true);
	return std::min(cut, 150.0);
}

LayerPlan LayOut(const Network &net, const Plan &line, const Design &design)
{
	LayerPlan out;
	if (!line.ok || line.line.size() < 2) { out.problem = line.problem.empty() ? "There is no line yet." : line.problem; return out; }
	if (line.draft.kind == Kind::Canal) { out.problem = "A canal can't have layers. Draw a road or a path beside it, and put the layers there."; return out; }
	constexpr double GAP = 1.0; // Between two things that are built.
	const double middle = RulesOf(line.draft.kind, line.draft.road).side;
	auto edge = [](const Layer &l) { return l.what == Layer::What::Wall || l.what == Layer::What::Steps; };
	struct Item { const Layer *layer; double at, half; };
	std::vector<Item> items;
	double reach = 0;
	for (int side = 0; side < 2; side++) {
		double x = middle;
		bool built = true;
		const std::vector<Layer> &layers = side ? design.left : design.right; // Vec2::Left() lies at the right hand: see EAST.
		if (layers.size() > 12) { out.problem = "A line can have at most 12 layers on each side."; return out; }
		for (const Layer &l : layers) {
			const bool builds = l.what == Layer::What::Road || l.what == Layer::What::Track;
			if (l.what == Layer::What::Road && (l.road >= RoadKind::COUNT || l.road == RoadKind::Highway)) { out.problem = "A highway can't be a layer. Draw it as the line itself."; return out; }
			if (&l != &layers.back() && edge(l)) { out.problem = "A wall or steps can only be the last layer of a side."; return out; }
			if (l.what >= Layer::What::COUNT || (!builds && (l.wide < 0 || l.wide > MOST_BESIDE))) { out.problem = "This layer has a wrong size."; return out; }
			if (l.what == Layer::What::Plots && l.wide < MIN_PLOTS) { out.problem = "Building plots must be at least 14 m deep."; return out; }
			const double half = builds ? l.what == Layer::What::Track ? 2.3 : RulesOf(Kind::Road, l.road).side : edge(l) ? 0.5 : l.wide / 2000.0;
			if (builds && built) x += GAP;
			const double at = x + half;
			(side ? out.left : out.right).push_back({side ? -x : x, side ? -(x + 2 * half) : x + 2 * half});
			x += 2 * half;
			built = builds;
			if (l.what != Layer::What::Grass) items.push_back({&l, side ? -at : at, half});
			if (x * 1000 > MOST_BESIDE) { out.problem = "Everything beside a line must be within 60 m of it."; return out; }
		}
		reach = std::max(reach, x);
	}
	auto mm = [](double metres) { return int32_t(std::llround(metres * 1000)); };
	const double length = line.path.length;
	const double a = CutAt(net, line.a, line.path.Direction(0), reach), b = CutAt(net, line.b, line.path.Direction(length) * -1, reach);
	if (length - a - b < 30 && !items.empty()) { out.problem = "This line is too short for its layers. Make it at least " + std::to_string(int(a + b + 31)) + " m long."; return out; }
	const Vec2 from = line.path.At(a), to = line.path.At(length - b);
	for (const Item &item : items) {
		const Layer &l = *item.layer;
		if (l.what == Layer::What::Trees) { out.rows.push_back({mm(item.at), l.wide, l.tree, mm(a), mm(b)}); continue; }
		if (l.what == Layer::What::Plots) { out.plots.push_back({mm(item.at), l.wide, l.wish, l.floors, l.dense, mm(a), mm(b)}); continue; }
		if (edge(l)) { out.walls.push_back({mm(item.at + (item.at < 0 ? -item.half : item.half)), l.what == Layer::What::Steps, mm(a), mm(b)}); continue; }
		Draft d;
		d.kind = l.what == Layer::What::Track ? Kind::Track : Kind::Road;
		if (d.kind == Kind::Road) { d.road = l.road; d.one_way = l.one_way; d.tram = l.tram; } else d.rail = l.rail;
		d.bridge = line.draft.bridge; d.wish = line.draft.wish;
		d.beside = Draft::Beside::Parallel;
		d.other = d.kind != line.draft.kind;
		d.ax = mm(from.x); d.ay = mm(from.y); d.bx = mm(to.x); d.by = mm(to.y);
		d.apart = mm(item.at);
		out.more.push_back(d);
	}
	return out;
}

} // namespace rv
