// Riverfold: "What is here?" and the map window. See survey.h.
#include "rv/survey.h"
#include "rv/forecast.h"
#include "rv/roadwork.h"
#include "rv/safe.h"
#include <cstdarg>
#include <cstdio>
#include <set>

namespace rv {

static std::string Say(const char *format, ...)
{
	char text[400];
	va_list list;
	va_start(list, format);
	std::vsnprintf(text, sizeof text, format, list);
	va_end(list);
	return text;
}

static std::string GroundName(const Cover &g)
{
	const std::pair<float, const char *> all[] = {{g.forest, "Forest"}, {g.farm, "Farmland"}, {g.sand, "Sand"}, {g.town, "Town ground"}, {g.rock, "Rock"}, {g.marsh, "Marsh"}, {g.snow, "Snow"}, {g.desert, "Desert"}, {g.jungle, "Jungle"}};
	float best = 0.35f;
	const char *name = "Grass";
	for (auto &[much, what] : all) if (much > best) { best = much; name = what; }
	return name;
}

static std::string CompanyName(const Economy &e, uint8_t id)
{
	if (!id) return "nobody";
	auto c = e.companies.find(id);
	return c == e.companies.end() || c->second.name.empty() ? "Company " + std::to_string(id) : c->second.name;
}

int64_t RemovalPrice(const World &world, Vec2 p, uint8_t company, std::string &problem)
{
	problem.clear();
	if (!world.Money()) { problem = "There is nothing to remove here."; return 0; }
	const auto around = world.Around(company);
	const Target t = FindTarget(*world.Net(), *world.Houses(), p, around.get());
	const Economy &e = *world.Money();
	if (t.building) return e.Cost(PullPrice(*world.Cities()->buildings.Find(t.building, p)));
	if (t.edge) {
		const Edge &edge = *world.Net()->GetEdge(t.edge);
		if (edge.owner && edge.owner != company) { problem = "This belongs to " + CompanyName(e, edge.owner) + "."; return 0; }
		if (HoldsStop(*world.Stops()->Plan(), t.edge)) { problem = "There is a platform or a stop here. Remove that first."; return 0; }
		return e.Cost(std::llround(edge.Length()) * 5000);
	}
	if (t.wall) {
		const Wall &w = *rv::ItemOf(around->lands->walls, t.wall);
		if (w.company && w.company != company) { problem = "This belongs to " + CompanyName(e, w.company) + "."; return 0; }
		double metres = 0;
		for (size_t i = 1; i < w.line.size(); i++) metres += (w.line[i] - w.line[i - 1]).Length();
		return e.Cost(std::llround(metres) * (WALL_PRICE / 4));
	}
	problem = t.platform || t.depot || t.yard || t.harbour ? "Some money comes back." : "There is nothing to remove here.";
	return 0;
}

std::vector<Fact> WhatIsHere(const World &world, Vec2 p, uint8_t company)
{
	using About = Fact::About;
	std::vector<Fact> out;
	auto add = [&](About about, std::string text) { out.push_back({about, std::move(text)}); };
	if (!world.Money() || !world.Map() || !world.Map()->Inside(p.x, p.y)) return out;
	const Economy &e = *world.Money();
	const auto around = world.Around(company);
	const NetworkPtr net = world.Net();
	const Target t = FindTarget(*net, *world.Houses(), p, around.get());
	const Layout &layout = *world.Stops()->Plan();
	const int32_t day = e.clock.day;
	uint8_t owner = 0;
	bool thing = true;

	const Industry *works = nullptr;
	for (const SitePtr &s : *e.Sites()) if (s->Distance(p) < 0.5) if (auto i = e.industries.find(s->id); i != e.industries.end()) works = &i->second;
	const Landmark *mark = MarkAt(world.Map().get(), around->lands.get(), p, 0);
	uint32_t station = 0;
	if (t.platform) {
		if (auto b = layout.berths.find(t.platform); b != layout.berths.end()) station = b->second.station;
		if (auto s = layout.slabs.find(t.platform); s != layout.slabs.end()) station = s->second.station;
	}
	if (t.building) {
		const Building &b = *world.Cities()->buildings.Find(t.building, p);
		std::string name = Say("%s, built in %d", b.great == GreatStep::None ? SpecOf(b.kind).name : GreatOf(b.kind).name, b.year);
		if (name[0] >= 'a' && name[0] <= 'z') name[0] = char(name[0] - 32);
		add(About::Thing, name);
		if (b.Homes() + b.Jobs()) add(About::Work, b.empty ? "It stands empty" : b.Homes() && b.Jobs() ? Say("Room for %d people, and work for %d", b.Homes(), b.Jobs()) : b.Homes() ? Say("Room for %d people", b.Homes()) : Say("Work for %d people", b.Jobs()));
		if (const std::string why = world.Cities()->WhyOf(b, day); !why.empty()) add(About::Rule, why);
		if (b.kept) add(About::Rule, "Protected: the town leaves it alone");
	} else if (station) {
		auto s = world.Stops()->all.find(station);
		owner = rv::ItemOf(layout.owners, station);
		add(About::Thing, s == world.Stops()->all.end() ? "A station" : s->second.name);
	} else if (works) {
		add(About::Thing, works->name);
		add(About::Work, e.StatusOf(*works));
	} else if (t.depot || t.yard) {
		if (t.depot) if (auto d = around->rails->depots.find(t.depot); d != around->rails->depots.end()) { owner = d->second.company; add(About::Thing, d->second.name); }
		if (t.yard) if (auto y = around->streets->yards.find(t.yard); y != around->streets->yards.end()) { owner = y->second.company; add(About::Thing, y->second.name); }
	} else if (t.harbour) add(About::Thing, "A shipyard or a buoy");
	else if (t.wall) { const Wall &w = *rv::ItemOf(around->lands->walls, t.wall); owner = w.company; add(About::Thing, w.steps ? "Steps" : "A wall"); }
	else if (t.edge) {
		const Edge &edge = *net->GetEdge(t.edge);
		const double s = net->Nearest(p, 40, edge.kind, true).edge == edge.id ? net->Nearest(p, 40, edge.kind, true).s : NearestOf(edge, p).s;
		owner = edge.owner;
		if (edge.kind == Kind::Road) {
			const RoadSpec &spec = SpecOf(edge.road);
			add(About::Thing, std::string(spec.name) + (edge.tram && edge.road != RoadKind::Tramway ? " with tram rails" : "") + (edge.one_way ? ", one way" : ""));
			add(About::Limit, Say("At most %d km/h", spec.kmh));
			if (edge.toll) add(About::Rule, edge.toll == 1 ? "A low toll" : edge.toll == 2 ? "A normal toll" : "A high toll");
			if (!spec.path) if (const int jam = std::max(world.Roads()->JamOf({edge.id, true}), world.Roads()->JamOf({edge.id, false})); jam > 5) add(About::Limit, Say("Vehicles lose %d seconds here", jam));
		} else if (edge.kind == Kind::Track) {
			add(About::Thing, SpecOf(edge.rail).name);
			const double most = std::min(TrackSpeed(edge.rail, edge.path.Curve(s)), edge.BedSpeed(s));
			if (most < NO_LIMIT) add(About::Limit, Say("At most %d km/h", int(std::floor(most * 3.6 + 1e-6))));
			if (const double slope = std::abs(edge.Slope(s)); slope > 0.002) add(About::Limit, Say("Climbs %.1f%%", slope * 100));
		} else add(About::Thing, edge.LockNear(s) ? "A lock in a canal" : "A canal");
		if (edge.kind != Kind::Canal && edge.On(s) == Bed::Bridge) add(About::Bridge, Say("%s, %.0f m above the ground", SpecOf(edge.bridge_kind).name, std::max(0.0, edge.Z(s) - world.land.Height(p.x, p.y))));
		if (edge.kind != Kind::Canal && edge.On(s) == Bed::Tunnel) add(About::Bridge, Say("In a tunnel, %.0f m deep", std::max(0.0, world.land.Height(p.x, p.y) - edge.Z(s))));
	} else if (mark) { owner = mark->company; add(About::Thing, mark->name); }
	else thing = false;

	const uint8_t land_owner = world.Bought()->At(p);
	if (thing && !t.building && !works && (owner || !mark)) add(About::Owner, owner ? owner == company ? "It is yours" : "It belongs to " + CompanyName(e, owner) : "It belongs to the town");
	else if (land_owner) add(About::Owner, land_owner == company ? "Your land" : "Land of " + CompanyName(e, land_owner));
	const double z = world.land.Height(p.x, p.y), water = world.land.Water(p.x, p.y, z);
	if (water != Terrain::NO_WATER) add(About::Water, Say("Water, %.1f m deep", std::max(0.0, water - z)));
	else add(About::Ground, GroundName(world.land.CoverAt(p.x, p.y, z)));
	add(About::Height, Say("%.0f m above the sea", z));
	if (!thing) if (const int trees = world.Trees()->Count(p, 30); trees) add(About::Trees, Say(trees == 1 ? "One tree near by" : "%d trees within 30 m", trees));
	if (const TownData *town = world.Cities()->At(p, 300)) add(About::Town, "The council of " + town->name + " decides here. Your name is " + OpinionWord(town->OpinionOf(company)) + " there");
	/* Who serves this place already. */
	std::string by;
	std::set<uint32_t> known;
	int served = 0;
	for (auto &[id, b] : layout.berths) {
		if (b.Distance(p) > ReachOf(b)) continue;
		auto s = world.Stops()->all.find(b.station);
		if (s == world.Stops()->all.end() || !known.insert(b.station).second) continue;
		if (++served <= 3) by += (by.empty() ? "" : ", ") + s->second.name;
	}
	if (served) add(About::Station, "Served by " + by + (served > 3 ? Say(" and %d more", served - 3) : ""));
	std::string problem;
	if (const int64_t price = RemovalPrice(world, p, company, problem); problem.empty()) add(About::Price, Say("Demolishing costs %lld", (long long)(price / 100)));
	return out;
}

/* ---------------------------------------------------------------- The map */

static constexpr uint32_t INK_ROAD = 0xff5a5a5e, INK_TRACK = 0xff241f1c, INK_TRAM = 0xff7a5a34, INK_PATH = 0xffc9b48a, INK_CANAL = 0xff4f8fb8, INK_HOUSE = 0xffb5563c, INK_WORKS = 0xff6b5b7b, INK_FIELD = 0xff8a8a96, INK_STOP = 0xfff2f2f2, INK_LIGHT = 0xffd8443a, INK_MAST = 0xffb04a9a;
static constexpr uint32_t INK_GOOD = 0xff3c9a4a, INK_QUICK = 0xff9cc24a, INK_SAIL = 0xc03c9a8a, INK_CUT = 0xc0e0b83a, INK_SHOAL = 0xc0c8402e, INK_FAIR = 0xffe0b83a, INK_BAD = 0xffc8402e, INK_QUIET = 0xff9a9a9a, INK_OTHERS = 0xffe08a3a, INK_PEOPLE = 0xff3f6fd0, INK_BULK = 0xff4a3b2e, INK_GOODS = 0xffd08a2c, INK_OVER = 0xff8a4ab0, INK_WELL = 0xff2f5fb8, INK_LITTLE = 0xff7fc0e8, INK_LOSS = 0xffe06a1a, INK_NEW = 0xfff0e2a0;

const std::vector<MapKey> &KeysOf(MapView view)
{
	static const std::vector<MapKey> keys[int(MapView::COUNT)] = {
		{{"Roads", INK_ROAD}, {"Tracks", INK_TRACK}, {"Trams", INK_TRAM}, {"Paths", INK_PATH}, {"Canals", INK_CANAL}, {"Buildings", INK_HOUSE}, {"Industries", INK_WORKS}, {"Airports", INK_FIELD}, {"Stations", INK_STOP}, {"Lighthouses", INK_LIGHT}, {"Transmitters", INK_MAST}},
		{},
		{{"The council likes you", INK_GOOD}, {"Fair", INK_FAIR}, {"The council refuses much", INK_BAD}},
		{{"Served by you", INK_GOOD}, {"Only by others", INK_OTHERS}, {"By nobody", INK_QUIET}},
		{{"Flows", INK_GOOD}, {"Slow", INK_FAIR}, {"Stands still", INK_BAD}, {"Other roads", INK_QUIET}},
		{{"Most is taken away", INK_GOOD}, {"A part of it", INK_FAIR}, {"Hardly anything", INK_BAD}, {"Factories and users", INK_WORKS}},
		{{"People and mail", INK_PEOPLE}, {"Raw materials", INK_BULK}, {"Products and valuables", INK_GOODS}, {"Stations", INK_STOP}},
		{{"No limit, or above 120 km/h", INK_GOOD}, {"At most 120 km/h", INK_QUICK}, {"At most 80 km/h", INK_FAIR}, {"At most 50 km/h", INK_OTHERS}, {"At most 30 km/h", INK_BAD}},
		{{"Empty: a good place for the next line", INK_BAD}, {"Half full", INK_FAIR}, {"Full: the town grows faster", INK_GOOD}, {"Overfull: the town pays less", INK_OVER}},
		{{"Earns well: twice what it costs, or more", INK_WELL}, {"Earns a little", INK_LITTLE}, {"Loses money: a broken line", INK_LOSS}, {"Too new to tell", INK_NEW}, {"No line of yours", INK_QUIET}},
	};
	return keys[view < MapView::COUNT ? int(view) : 0];
}

std::vector<uint32_t> DrawMap(const World &world, MapView view, Vec2 low, Vec2 high, int width, int height, uint8_t company, const std::map<uint8_t, uint32_t> &companies, const MapHide &hide)
{
	std::vector<uint32_t> out(size_t(std::max(width, 0)) * size_t(std::max(height, 0)), 0);
	if (out.empty() || !world.Money() || high.x <= low.x || high.y <= low.y) return out;
	const double sx = width / (high.x - low.x), sy = height / (high.y - low.y);
	/* A thing is at least one pixel wide. */
	auto dot = [&](Vec2 p, double radius, uint32_t colour) {
		const double x = (p.x - low.x) * sx, y = (high.y - p.y) * sy, r = std::max(0.5, radius * sx);
		if (x < -r || y < -r || x > width + r || y > height + r) return;
		const int x0 = std::max(0, int(std::floor(x - r + 0.5))), x1 = std::min(width - 1, int(std::ceil(x + r - 0.5)) - (r <= 0.5)), y0 = std::max(0, int(std::floor(y - r + 0.5))), y1 = std::min(height - 1, int(std::ceil(y + r - 0.5)) - (r <= 0.5));
		for (int j = y0; j <= std::max(y1, r <= 0.5 ? std::min(y0, height - 1) : y1); j++) for (int i = x0; i <= std::max(x1, r <= 0.5 ? std::min(x0, width - 1) : x1); i++) if (r < 1.5 || (i + 0.5 - x) * (i + 0.5 - x) + (j + 0.5 - y) * (j + 0.5 - y) <= r * r) out[size_t(j) * size_t(width) + size_t(i)] = colour;
	};
	auto of = [&](uint8_t owner) { if (owner < 32 && hide.companies >> owner & 1) return INK_QUIET; auto c = companies.find(owner); return c == companies.end() ? INK_QUIET : 0xff000000 | c->second; };
	const Economy &e = *world.Money();
	const NetworkPtr net = world.Net();
	const Layout &layout = *world.Stops()->Plan();
	const double metre = 1 / sx;
	const bool owners = view == MapView::Owners;

	if (view == MapView::Towns) for (int j = 0; j < height; j++) for (int i = 0; i < width; i++) {
		/* A quarter of the points is enough for the area of a council. */
		if ((i | j) & 1) { out[size_t(j) * size_t(width) + size_t(i)] = out[size_t(j & ~1) * size_t(width) + size_t(i & ~1)]; continue; }
		if (const TownData *t = world.Cities()->At({low.x + (i + 0.5) / sx, high.y - (j + 0.5) / sy})) { const int32_t o = t->OpinionOf(company); out[size_t(j) * size_t(width) + size_t(i)] = (o >= 120 ? INK_GOOD : o >= -80 ? INK_FAIR : INK_BAD) & 0x90ffffff; }
	}
	if (view == MapView::Shops) {
		std::vector<Cargo> kinds = e.ShopCargo();
		std::erase_if(kinds, [&](Cargo c) { return std::binary_search(hide.cargo.begin(), hide.cargo.end(), c); });
		if (!kinds.empty()) for (auto &[id, t] : world.Cities()->list) {
			int32_t full = 0;
			for (Cargo c : kinds) full += world.Cities()->ShopFull(t, c) / int32_t(kinds.size());
			dot(t.Centre(), t.Radius(), (full > 1000 ? INK_OVER : full >= 750 ? INK_GOOD : full >= 250 ? INK_FAIR : INK_BAD) & 0x90ffffff);
		}
	}
	if (owners) for (auto &[place, owner] : world.Bought()->owner) dot(Lands::MiddleOf(place), Lands::SQUARE / 2.0, of(owner) & 0x90ffffff);
	for (const SitePtr &s : *e.Sites()) {
		uint32_t colour = owners ? INK_QUIET : INK_WORKS;
		if (view == MapView::Industries) if (auto i = e.industries.find(s->id); i != e.industries.end() && SpecOf(s->kind).type == WorksClass::Producer) { const int share = i->second.Carried(12); colour = share >= 50 ? INK_GOOD : share >= 15 ? INK_FAIR : INK_BAD; }
		if (view == MapView::Industries && std::binary_search(hide.works.begin(), hide.works.end(), s->kind)) colour = INK_QUIET;
		dot(s->Middle(), std::max(SpecOf(s->kind).half_width * 1.0, view == MapView::Industries ? 3 * metre : 1.5 * metre), colour);
	}
	/* Houses that somebody reaches: each stop marks the squares of 32 m around it. */
	std::map<std::pair<int, int>, uint8_t> reached;
	if (view == MapView::Service) for (auto &[id, b] : layout.berths) {
		const uint8_t who = rv::ItemOf(layout.owners, b.station) == company ? 2 : 1;
		const double r = ReachOf(b);
		Vec2 a = b.line[0], c = a;
		for (Vec2 q : b.line) { a = {std::min(a.x, q.x), std::min(a.y, q.y)}; c = {std::max(c.x, q.x), std::max(c.y, q.y)}; }
		for (int y = int(std::floor((a.y - r) / 32)); y <= int(std::floor((c.y + r) / 32)); y++) for (int x = int(std::floor((a.x - r) / 32)); x <= int(std::floor((c.x + r) / 32)); x++) {
			uint8_t &now = reached[{x, y}];
			if (now < who && b.Distance({x * 32.0 + 16, y * 32.0 + 16}) <= r) now = who;
		}
	}
	for (auto &[cell, list] : world.Cities()->buildings.Cells()) for (const BuildingPtr &b : *list) {
		uint32_t colour = view == MapView::Network ? INK_HOUSE : INK_QUIET;
		if (view == MapView::Service) if (auto r = reached.find({int(std::floor(b->p.x / 32)), int(std::floor(b->p.y / 32))}); r != reached.end()) colour = r->second == 2 ? INK_GOOD : r->second == 1 ? INK_OTHERS : INK_QUIET;
		dot(b->p.XY(), std::min(b->width, b->depth) / 2, colour);
	}
	const bool profit = view == MapView::Profit;
	const Earnings earns = profit ? EarningsOf(world, company) : Earnings();
	static constexpr uint32_t PAYS[] = {INK_NEW, INK_LITTLE, INK_WELL, INK_LOSS}; // As Earnings::Pay.
	const double dash = 8 * metre;
	for (Kind kind : {Kind::Canal, Kind::Road, Kind::Track}) for (const EdgePtr &edge : net->edges) {
		if (!edge || edge->kind != kind) continue;
		uint32_t colour = kind == Kind::Canal ? INK_CANAL : kind == Kind::Track ? INK_TRACK : SpecOf(edge->road).path ? INK_PATH : edge->tram ? INK_TRAM : INK_ROAD;
		if (owners) colour = edge->owner ? of(edge->owner) : INK_QUIET;
		else if (view == MapView::Traffic) {
			colour = INK_QUIET;
			if (kind == Kind::Road && edge->road != RoadKind::Footpath && edge->road != RoadKind::Cyclepath) { const int jam = std::max(world.Roads()->JamOf({edge->id, true}), world.Roads()->JamOf({edge->id, false})); colour = jam >= 30 ? INK_BAD : jam >= 10 ? INK_FAIR : INK_GOOD; }
		} else if (view != MapView::Network) colour = INK_QUIET;
		if (view == MapView::Speed && kind != Kind::Canal && !(kind == Kind::Road && SpecOf(edge->road).path)) {
			for (const LimitPiece &l : LimitsOn(*edge)) {
				colour = l.kmh == 0 || l.kmh > 120 ? INK_GOOD : l.kmh > 80 ? INK_QUICK : l.kmh > 50 ? INK_FAIR : l.kmh > 30 ? INK_OTHERS : INK_BAD;
				for (double s = l.from; s <= l.to; s += std::max(2.0, metre / 2)) dot(edge->path.At(s), RulesOf(*edge).side, colour);
			}
			continue;
		}
		const double half = RulesOf(*edge).side;
		const size_t step = size_t(std::max(1.0, metre / 2));
		for (size_t i = 0; i < edge->line.size(); i += step) dot(edge->line[i], half, colour);
		dot(edge->line.back(), half, colour);
	}
	/* On top of all other roads, and at least three pixels wide. */
	for (auto &[id, bit] : earns.edges) if (const Edge *edge = net->GetEdge(id)) EachPiece(bit, edge->Length(), dash, [&](double from, double to, Earnings::Pay pay) {
		for (double s = from; s <= to; s += std::max(2.0, metre / 2)) dot(edge->path.At(s), std::max(RulesOf(*edge).side, 1.5 * metre), PAYS[int(pay)]);
	});
	for (const Earnings::Way &way : earns.ways) { double far = 0; for (size_t i = 1; i < way.line.size(); i++) {
		const Vec2 a = way.line[i - 1], b = way.line[i];
		const double length = (b - a).Length();
		EachPiece({uint8_t(1 << int(way.pay)), far}, length, dash, [&](double from, double to, Earnings::Pay pay) { for (double s = from; s <= to; s += std::max(2.0, metre / 2)) dot(a + (b - a) * (s / length), 1.5 * metre, PAYS[int(pay)]); });
		far += length;
	} }
	if (view == MapView::Network) for (const Landmark *l : MarksIn(*world.Map(), world.Bought().get(), {-1e6, -1e6}, {1e6, 1e6})) dot(l->p, std::max(Landmark::ROUND, 1.5 / sx), LikeOf(l->kind) == LandmarkKind::Lighthouse ? INK_LIGHT : INK_MAST);
	if (view == MapView::Flows) {
		/* The largest last, so that it lies on top. A line is as wide as its flow, and lies to the right of the way it goes. */
		struct Line { int32_t much; Stations::Way way; };
		std::vector<Line> lines;
		for (auto &[way, flow] : world.Stops()->flows) if (flow.month > 0 && !std::binary_search(hide.cargo.begin(), hide.cargo.end(), way.kind)) lines.push_back({flow.month, way});
		std::sort(lines.begin(), lines.end(), [](const Line &a, const Line &b) { return a.much != b.much ? a.much < b.much : a.way < b.way; });
		for (const Line &l : lines) {
			auto a = world.Stops()->all.find(l.way.from), b = world.Stops()->all.find(l.way.to);
			if (a == world.Stops()->all.end() || b == world.Stops()->all.end()) continue;
			const Vec2 p{a->second.x / 1000.0, a->second.y / 1000.0}, q{b->second.x / 1000.0, b->second.y / 1000.0};
			const double pixels = std::min(8.0, 1 + std::sqrt(double(l.much) / 100) / 6), length = (q - p).Length();
			const Vec2 aside = (q - p).Unit().Left() * (-pixels / 2 * metre);
			const CargoGroup group = SpecOf(l.way.kind).group;
			const uint32_t colour = group == CargoGroup::People ? INK_PEOPLE : group == CargoGroup::Raw ? INK_BULK : INK_GOODS;
			const int steps = int(std::min(length / metre, 4.0 * (width + height))) + 1;
			for (int i = 0; i <= steps; i++) dot(p + (q - p) * (double(i) / steps) + aside, pixels / 2 * metre, colour);
		}
	}
	for (auto &[id, b] : layout.berths) {
		const uint32_t colour = owners ? of(rv::ItemOf(layout.owners, b.station)) : INK_STOP;
		for (Vec2 q : b.line) dot(q, std::max(3.0, metre), colour);
	}
	return out;
}

/* ---------------------------------------------------------------- Water */

const std::vector<MapKey> &KeysOfWater()
{
	static const std::vector<MapKey> keys{{"This ship can go here", INK_SAIL}, {"Open, but cut off", INK_CUT}, {"Too shallow, narrow or low", INK_SHOAL}};
	return keys;
}

std::vector<uint32_t> DrawWater(const World &world, const ShipSize &size, Vec2 low, Vec2 high, int width, int height, const Vec2 *from)
{
	std::vector<uint32_t> out(size_t(std::max(width, 0)) * size_t(std::max(height, 0)), 0);
	const SeaPtr sea = world.Fleet() ? world.Fleet()->SeaFor(size) : nullptr;
	if (out.empty() || !sea || high.x <= low.x || high.y <= low.y) return out;
	const Chart &chart = *sea->chart;
	const bool narrow = !FitsCanals(size);
	/* The water that belongs together, also through canals. */
	std::map<int, bool> joined;
	const int start = from ? sea->Nearest(*from, 200) : -1, home = start < 0 ? -1 : sea->part[size_t(start)];
	const Fairways *canals = narrow ? nullptr : world.Fleet()->Canals().get();
	auto reached = [&](int part) {
		if (!from) return true;
		if (home < 0) return false;
		auto [known, fresh] = joined.insert({part, false});
		if (fresh) known->second = part == home || (canals && Joined(*sea, canals, home, part));
		return known->second;
	};
	for (int j = 0; j < height; j++) for (int i = 0; i < width; i++) {
		const int at = chart.IndexOf({low.x + (i + 0.5) * (high.x - low.x) / width, high.y - (j + 0.5) * (high.y - low.y) / height});
		if (at < 0 || chart.depth[size_t(at)] == 0) continue;
		out[size_t(j) * size_t(width) + size_t(i)] = sea->room[size_t(at)] == 0 ? INK_SHOAL : reached(sea->part[size_t(at)]) ? INK_SAIL : INK_CUT;
	}
	/* Canals are not on the chart. */
	const double metre = (high.x - low.x) / width;
	for (const EdgePtr &e : world.Net()->edges) if (e && e->kind == Kind::Canal) for (double s = 0; s <= e->Length(); s += std::max(4.0, metre / 2)) {
		const Vec2 p = e->path.At(s), side = e->path.Direction(s).Left();
		for (double off = -CANAL_HALF; off <= CANAL_HALF; off += std::max(4.0, metre)) {
			const Vec2 q = p + side * off;
			const int x = int(std::floor((q.x - low.x) / metre)), y = int(std::floor((high.y - q.y) * height / (high.y - low.y)));
			if (x >= 0 && y >= 0 && x < width && y < height) out[size_t(y) * size_t(width) + size_t(x)] = narrow ? INK_SHOAL : INK_SAIL;
		}
	}
	return out;
}

/* ---------------------------------------------------------------- Vehicles */

std::vector<Dot> DotsOn(const World &world, Vec2 low, Vec2 high)
{
	std::vector<Dot> out;
	auto look = [&](const Dispatch *all, auto kind) {
		if (all) all->LookAll([&](const Unit &u, Vec3 p) {
			if (u.state == TrainState::InDepot || !(p.x >= low.x && p.y >= low.y && p.x <= high.x && p.y <= high.y)) return;
			Dot d;
			d.kind = kind(u); d.id = u.id; d.company = u.company; d.p = p;
			d.mood = u.state == TrainState::Broken || u.state == TrainState::Crashed || u.trouble != Unit::Trouble::None ? Dot::Mood::Trouble : u.stopped || u.state == TrainState::AtStation ? Dot::Mood::Stands : Dot::Mood::Drives;
			out.push_back(d);
		});
	};
	look(world.Rail(), [](const Unit &) { return Dot::Kind::Train; });
	look(world.Roads(), [](const Unit &u) {
		const RoadModel &m = RoadModels()[static_cast<const RoadVehicle &>(u).model];
		return m.tram ? Dot::Kind::Tram : SpecOf(m.load).group == CargoGroup::People ? Dot::Kind::Bus : Dot::Kind::Truck;
	});
	look(world.Fleet(), [](const Unit &) { return Dot::Kind::Ship; });
	look(world.Air(), [](const Unit &) { return Dot::Kind::Aircraft; });
	return out;
}

} // namespace rv
