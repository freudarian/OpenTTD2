// Riverfold: a whole line, built only with clicks. It looks for a place where each click works, and says what must be there afterwards. See rvui/trial.h.
#include "garage.h"
#include "toolkit.h"
#include "rvui/trial.h"
#include "rv/harbour.h"
#include "rv/safe.h"
#include <algorithm>
#include <queue>

namespace rvui {

using namespace rv;
using Move = Trial::Move;
using What = Trial::What;
using View = Trial::View;

/* ---------------------------------------------------------------- Looking at the world */

static const Ask *Open(const View &v, Window window) { for (size_t i = v.open.size(); i-- > 0;) if (v.open[i].window == window) return &v.open[i]; return nullptr; }
static size_t Units(const View &v, Kind kind) { size_t n = 0; Each(v.world, kind, v.me.company, [&](Kind, const Unit &) { n++; }); return n; }
static size_t OrdersOf(const View &v, Kind kind, uint32_t id)
{
	const Unit *u = Find(v.world, kind, id);
	if (!u) return 0;
	const Dispatch &all = AllOf(v.world, kind);
	const auto l = all.lists.find(u->list);
	return l == all.lists.end() ? 0 : l->second.orders.size();
}
/** The places where vehicles stop. A new one near a station of the player belongs to that station, so counting stations is not enough. */
static size_t Stops(const View &v)
{
	size_t n = 0;
	const LayoutPtr plan = v.world.Stops()->Plan();
	for (auto &[id, b] : plan->berths) if (const auto o = plan->owners.find(b.station); o != plan->owners.end() && o->second == v.me.company) n++;
	return n;
}
static uint32_t Newest(const View &v)
{
	const LayoutPtr plan = v.world.Stops()->Plan();
	uint32_t last = 0, station = 0;
	for (auto &[id, b] : plan->berths) if (const auto o = plan->owners.find(b.station); id > last && o != plan->owners.end() && o->second == v.me.company) { last = id; station = b.station; }
	return station;
}
/** Where a player clicks to choose a station. */
static std::optional<Vec2> SpotOf(const View &v, uint32_t station)
{
	const LayoutPtr plan = v.world.Stops()->Plan();
	for (auto &[id, s] : plan->slabs) if (s.station == station) return s.At(s.Length() / 2).XY();
	for (auto &[id, b] : plan->berths) if (b.station == station) if (const Edge *e = v.world.Net()->GetEdge(b.edge)) return e->path.At((b.from + b.to) / 2);
	return {};
}
static Hand Pointing(const Hand &hand, Vec2 p) { Hand h = hand; h.at = h.from = p; h.over = true; h.down = false; h.far = 400; return h; }
/** Whether one click with the tool in the hand would do something here, without a question. */
static bool Works(const View &v, Vec2 p)
{
	if (!v.hand) return false;
	const Preview s = See(v.world, Pointing(*v.hand, p));
	return s.ok && s.sure.empty() && !s.ask;
}
/** And whether a station here would bring the cargo, or take it: the lines that a player reads beside the mouse. */
static bool Serves(const View &v, Vec2 p, Cargo cargo, bool brings, bool takes, double homes = 0)
{
	if (!v.hand) return false;
	const Preview s = See(v.world, Pointing(*v.hand, p));
	if (!s.ok || !s.sure.empty() || s.ask) return false;
	auto has = [&](const char *name) { for (const Row &r : s.facts) if (r.cells.size() > 1 && r.cells[0].text == name && Lower(r.cells[1].text).find(Lower(NameOf(cargo))) != std::string::npos) return true; return false; };
	if (homes > 0) { bool enough = false; for (const Row &r : s.facts) enough |= r.cells.size() > 1 && r.cells[0].text == "People close by" && r.cells[1].number >= homes; if (!enough) return false; }
	return (!brings || has("Brings")) && (!takes || has("Takes"));
}
/** Whether a line would come from one place to the other. */
static bool Runs(const View &v, Vec2 a, Vec2 b)
{
	if (!v.hand) return false;
	Hand h = Pointing(*v.hand, b);
	h.line = {}; h.line.on = true; h.line.from = a;
	return See(v.world, h).ok;
}
static double Off(Vec2 p, Vec2 a, Vec2 b)
{
	const Vec2 d = b - a;
	const double t = std::clamp((p - a).Dot(d) / std::max(1e-9, d.Dot(d)), 0.0, 1.0);
	return (a + d * t - p).Length();
}

/* ---------------------------------------------------------------- The parts of every line */

void Trial::Add(std::string name, rv::SafeFunction<std::optional<Move>(const View &)> move, rv::SafeFunction<bool(const View &)> done, bool slow) { this->steps.push_back({std::move(name), std::move(move), std::move(done), slow}); }
void Trial::Bar(Window bar)
{
	this->Add("a button opens the bar", [bar](const View &v) { Move m; m.what = What::Bar; m.open = v.me; m.open.window = bar; return m; }, [bar](const View &v) { return Open(v, bar) != nullptr; });
}
void Trial::Tool(BarItem item)
{
	this->Add("a button of the bar puts the tool in the hand", [item](const View &) {
		Move m;
		m.what = What::Press;
		m.press = [item](const Act &a) { return a.commands.empty() && a.go && a.go->about == uint32_t(item) && IsTool(a.go->window) && a.go->kind == 0; };
		return m;
	}, [item](const View &v) { return v.hand && v.hand->ask.about == uint32_t(item); });
}
/** Escape until nothing is left of the tool and its bar. */
void Trial::Away()
{
	auto escape = [](const View &) { Move m; m.what = What::Escape; return m; };
	this->Add("Escape puts the tool away", escape, [](const View &v) { return !v.hand; });
	this->Add("Escape closes the bar", escape, [](const View &v) { for (const BarLook &b : Bars()) if (Open(v, b.bar)) return false; return true; });
}
/** One click with the tool in the hand, as near as possible to an end of the line. */
void Trial::Station(int which, std::string name)
{
	this->Add(std::move(name), [this, which](const View &v) -> std::optional<Move> {
		Move m;
		m.what = What::Land;
		this->before = Stops(v);
		if (which == 0) this->stations.clear();
		std::vector<std::pair<double, Vec2>> places;
		if (this->way.size() == 1) places.push_back({0, this->way[0]});
		/* Along what was built. The stop is on the right of the road or beside the track, so the click too. */
		for (const EdgePtr &e : v.world.Net()->edges) {
			if (!e || e->kind == rv::Kind::Canal || (this->line == Line::Train) != (e->kind == rv::Kind::Track) || (this->line == Line::Truck && e->owner != v.me.company)) continue;
			if (this->line == Line::Tram && !e->tram && e->road != RoadKind::Tramway) continue;
			for (double s = 8; s < e->Length() - 8; s += 12) {
				const Vec2 p = e->path.At(s) + e->path.Direction(s).Left() * -2;
				double near = 1e9;
				for (size_t i = 0; i + 1 < this->way.size(); i++) near = std::min(near, Off(p, this->way[i], this->way[i + 1]));
				if (near < 30 && (p - this->ends[which]).Length() < 450) places.push_back({(p - this->ends[which]).Length(), p});
			}
		}
		std::sort(places.begin(), places.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
		for (auto &[far, p] : places) {
			/* Not so near to the first one that it would become the same station. */
			if (which && !this->stations.empty()) if (const auto first = SpotOf(v, this->stations[0]); first && (*first - p).Length() < 220) continue;
			if (Serves(v, p, this->cargo, !which || this->cargo == Cargo::People, which || this->cargo == Cargo::People)) { m.at = p; return m; }
		}
		return {};
	}, [this, which](const View &v) {
		if (Stops(v) <= this->before) return false;
		this->stations.resize(size_t(which) + 1);
		this->stations[size_t(which)] = Newest(v);
		return true;
	});
}
void Trial::Depot(Kind kind, std::string name)
{
	this->Add(std::move(name), [this, kind](const View &v) -> std::optional<Move> {
		Move m;
		m.what = What::Land;
		this->before = ShedsOf(v.world, kind, v.me.company).size();
		if (kind == Kind::Train) for (Vec2 p : {this->way.front(), this->way.back()}) if (Works(v, p)) { m.at = p; return m; }
		/* In the middle of a large town there are only a few places between the houses, so then it looks again, closer. */
		for (double each : {25.0, 5.0}) for (double far : {13.0, 18.0, 26.0, 45.0, 70.0, 100.0, 140.0, 180.0}) for (size_t i = 0; i + 1 < this->way.size(); i++) {
			const Vec2 a = this->way[i], d = this->way[i + 1] - a;
			for (double s = 20; s < d.Length() - 10; s += each) for (int side : {-1, 1}) if (const Vec2 p = a + d.Unit() * s + d.Unit().Left() * (side * far); Works(v, p)) { m.at = p; return m; }
		}
		return {};
	}, [this, kind](const View &v) {
		const std::vector<Shed> all = ShedsOf(v.world, kind, v.me.company);
		if (all.size() <= this->before) return false;
		for (const Shed &s : all) this->depot = std::max(this->depot, s.id);
		return true;
	});
}

/** The depot, its shop, and a vehicle for the cargo. */
void Trial::Buy(Kind kind, bool quick)
{
	const uint8_t sort = uint8_t(kind);
	auto shed = [this, kind](const View &v) -> std::optional<Shed> { for (const Shed &s : ShedsOf(v.world, kind, v.me.company)) if (s.id == this->depot) return s; return {}; };
	auto press = [](rv::SafeFunction<bool(const Act &)> is) { Move m; m.what = What::Press; m.press = std::move(is); return m; };
	/* With the tool still in the hand, or without it. */
	if (quick) this->Add("a click on the new depot opens it, and the tool goes away", [shed](const View &v) -> std::optional<Move> {
		const auto s = shed(v);
		if (!s || !v.hand) return {};
		Move m;
		m.what = What::Land; m.at = s->p; m.far = 200;
		return m;
	}, [this](const View &v) { const Ask *a = Open(v, Window::Shed); return a && a->about == this->depot && !v.hand; });
	else this->Add("a click on the depot opens it", [this, shed, sort](const View &v) -> std::optional<Move> {
		const auto s = shed(v);
		if (!s) return {};
		Move m;
		m.what = What::Open; m.at = s->p; m.far = 200; m.open = About(v.me, Window::Shed, Kind(sort), this->depot);
		return m;
	}, [this](const View &v) { const Ask *a = Open(v, Window::Shed); return a && a->about == this->depot; });
	this->Add("Buy opens the shop", [this, press](const View &) { return press([this](const Act &a) { return a.commands.empty() && a.go && a.go->window == Window::Shop && a.go->about == this->depot; }); }, [](const View &v) { return Open(v, Window::Shop) != nullptr; });
	/* The cargo first: then the shop shows only what can carry it, and changes it for that. */
	if (quick) this->Add("beside a stop for passengers the shop begins with what carries people", [](const View &) { return Move{}; }, [this](const View &v) { const Ask *a = Open(v, Window::Shop); return a && a->Filter(CARGO) == int(this->cargo) + 1; });
	else this->Add("the shop shows only what carries the cargo", [this, press](const View &) { return press([this](const Act &a) { return a.commands.empty() && a.go && a.go->window == Window::Shop && a.go->about == this->depot && a.go->Filter(CARGO) == int(this->cargo) + 1; }); }, [this](const View &v) { const Ask *a = Open(v, Window::Shop); return a && a->Filter(CARGO) == int(this->cargo) + 1; });
	/* An engine and wagons, or one vehicle: the first one that is sold here and takes the cargo. */
	auto choose = [=, this](std::string name, bool leads) {
		this->Add(std::move(name), [=, this](const View &v) -> std::optional<Move> {
			const auto s = shed(v);
			if (!s) return {};
			int best = -1;
			for (size_t n = 0; n < ModelsOf(kind); n++) {
				const Model m = ModelOf(kind, uint16_t(n));
				if (!NotHere(v.world, v.me.company, *s, uint16_t(n)).empty()) continue;
				if (kind == Kind::Train ? m.leads != leads || (leads ? m.partner >= 0 : !m.Takes(this->cargo)) : !(this->cargo == Cargo::People ? m.load == Cargo::People : m.Takes(this->cargo))) continue;
				/* What it is made for, before what it can be changed for. */
				if (best < 0 || (!leads && kind == Kind::Train && ModelOf(kind, uint16_t(best)).load != this->cargo && m.load == this->cargo)) best = int(n);
			}
			if (best < 0) return {};
			this->model = uint16_t(best);
			return press([best](const Act &a) { return a.commands.empty() && a.go && a.go->window == Window::Shop && a.go->Filter(SHOWN) == best + 1 && a.go->filter.size() >= BASKET; });
		}, [this](const View &v) { const Ask *a = Open(v, Window::Shop); return a && (a->Filter(SHOWN) == int(this->model) + 1); });
	};
	auto add = [=, this] {
		this->Add("Add puts it in the new train", [=, this](const View &v) -> std::optional<Move> {
			const Ask *now = Open(v, Window::Shop);
			if (!now) return {};
			const size_t had = this->before = std::max<size_t>(now->filter.size(), BASKET);
			return press([had](const Act &a) { return a.commands.empty() && a.go && a.go->window == Window::Shop && a.go->filter.size() == had + 1; });
		}, [this](const View &v) { const Ask *a = Open(v, Window::Shop); return a && a->filter.size() == this->before + 1; });
	};
	if (kind == Kind::Train) { choose("a click chooses an engine", true); add(); choose("a click chooses a wagon for the cargo", false); add(); add(); add(); }
	else choose("a click chooses a vehicle for the cargo", true);
	this->Add("Buy", [this, kind, press](const View &v) {
		this->before = Units(v, kind);
		return press([](const Act &a) {
			for (const Command &c : a.commands) {
				if (const auto *t = std::get_if<TrainCommand>(&c.what); t && std::holds_alternative<BuyTrain>(*t)) return true;
				if (const auto *t = std::get_if<TrafficCommand>(&c.what); t && std::holds_alternative<BuyRoad>(*t)) return true;
				if (const auto *t = std::get_if<ShipCommand>(&c.what); t && std::holds_alternative<BuyShip>(*t)) return true;
				if (const auto *t = std::get_if<PlaneCommand>(&c.what); t && std::holds_alternative<BuyPlane>(*t)) return true;
			}
			return false;
		});
	}, [this, kind](const View &v) {
		if (Units(v, kind) <= this->before) return false;
		this->vehicle = 0;
		Each(v.world, kind, v.me.company, [&](Kind, const Unit &u) { this->vehicle = std::max(this->vehicle, u.id); });
		return true;
	});
}
/** Its window, two stops, and off it goes. */
void Trial::Orders(Kind kind, bool quick)
{
	auto goes = [this](Window window) { return [this, window](const View &) { Move m; m.what = What::Press; m.press = [this, window](const Act &a) { return a.commands.empty() && a.go && a.go->window == window && a.go->about == this->vehicle; }; return m; }; };
	auto shows = [this](Window window) { return [this, window](const View &v) { const Ask *a = Open(v, window); return a && a->about == this->vehicle; }; };
	if (kind == Kind::Train) this->Add("a click on the train opens its window", goes(Window::Vehicle), shows(Window::Vehicle));
	else this->Add("the window of the new vehicle opens", [](const View &) { return Move{}; }, shows(Window::Vehicle));
	this->Add("a button opens its orders", goes(Window::Orders), shows(Window::Orders));
	this->Add("Add stops puts a tool in the hand", goes(Window::AddOrders), [](const View &v) { return v.hand && v.hand->ask.window == Window::AddOrders; });
	for (int i = 0; i < 2; i++) this->Add(i ? "a click on the second station" : "a click on the first station", [this, i, kind](const View &v) -> std::optional<Move> {
		this->before = OrdersOf(v, kind, this->vehicle);
		const auto p = size_t(i) < this->stations.size() ? SpotOf(v, this->stations[size_t(i)]) : std::nullopt;
		if (!p) return {};
		Move m;
		m.what = What::Land; m.at = *p;
		return m;
	}, [this, kind](const View &v) { return OrdersOf(v, kind, this->vehicle) == this->before + 1; });
	if (!quick) this->Add("Escape puts that tool away", [](const View &) { Move m; m.what = What::Escape; return m; }, [](const View &v) { return !v.hand; });
	this->Add("Start", [](const View &) {
		Move m;
		m.what = What::Press;
		m.press = [](const Act &a) {
			auto run = [](const auto *all) { const RunTrain *r = all ? std::get_if<RunTrain>(all) : nullptr; return r && r->run; };
			for (const Command &c : a.commands) if (run(std::get_if<TrainCommand>(&c.what)) || run(std::get_if<TrafficCommand>(&c.what)) || run(std::get_if<ShipCommand>(&c.what)) || run(std::get_if<PlaneCommand>(&c.what))) return true;
			return false;
		};
		return m;
	}, [this, kind](const View &v) { const Unit *u = Find(v.world, kind, this->vehicle); return u && !u->stopped && !v.hand; });
	this->Add("it leaves the depot", [this](const View &) { this->order = -1; this->changes = 0; Move m; m.days = 5; return m; }, [this, kind](const View &v) { const Unit *u = Find(v.world, kind, this->vehicle); return u && u->state != TrainState::InDepot; }, true);
	this->Add("it comes to both stations, and goes on", [](const View &) { Move m; m.days = 5; return m; }, [this, kind](const View &v) {
		const Unit *u = Find(v.world, kind, this->vehicle);
		if (!u) return false;
		if (u->order != this->order) { this->changes += this->order >= 0; this->order = u->order; }
		return this->changes >= 2;
	}, true);
	this->Add("it earns money", [](const View &) { Move m; m.days = 10; return m; }, [this, kind](const View &v) { const Unit *u = Find(v.world, kind, this->vehicle); return this->lonely || (u && u->earned + u->earned_before > 0); }, true);
}

/* ---------------------------------------------------------------- Where the line can be */

/** An industry and the nearest one that takes what it makes, with a line beside both. */
bool Trial::FindWorks(const View &v, double least, double most)
{
	struct Pair { double far; Vec2 a, b; double wide_a, wide_b; Cargo cargo; };
	std::vector<Pair> pairs;
	const auto &all = v.world.Money()->industries;
	auto wide = [](const Industry &i) { return double(std::max(SpecOf(i.kind).half_width, SpecOf(i.kind).half_depth)); };
	for (auto &[ia, a] : all) if (a.site && !a.gone && SpecOf(a.kind).siting != Siting::Offshore && a.state != WorkState::Building) for (const Cargo c : SlotsOf(a.kind).out) if (SlotsOf(a.kind).in.empty()) for (auto &[ib, b] : all) if (b.site && !b.gone && ib != ia && b.state != WorkState::Building && SlotsOf(b.kind).In(c) >= 0) {
		const double far = (a.site->Middle() - b.site->Middle()).Length();
		if (far >= least && far <= most) pairs.push_back({far, a.site->Middle(), b.site->Middle(), wide(a), wide(b), c});
	}
	std::sort(pairs.begin(), pairs.end(), [](const Pair &x, const Pair &y) { return x.far < y.far; });
	const double beyond = this->line == Line::Train ? 170 : 30;
	int looks = 0;
	for (const Pair &p : pairs) {
		const Vec2 d = (p.b - p.a).Unit(), left = d.Left();
		for (double more : {14.0, 40.0, 80.0}) for (int sa : {1, -1}) for (int sb : {1, -1}) {
			const Vec2 a = p.a + left * (sa * (p.wide_a + more)) - d * beyond, b = p.b + left * (sb * (p.wide_b + more)) + d * beyond;
			if (++looks > 600) return false;
			if (!Runs(v, a, b)) continue;
			this->way = {a, b}; this->cargo = p.cargo;
			this->ends[0] = a + d * beyond; this->ends[1] = b - d * beyond;
			return true;
		}
	}
	return false;
}
/** Streets of a town, from one side of its middle to the other. */
bool Trial::FindStreet(const View &v, bool rails)
{
	const NetworkPtr net = v.world.Net();
	const Place here = v.world.Here();
	std::vector<TownSpot> towns(here.towns.begin(), here.towns.end());
	std::sort(towns.begin(), towns.end(), [](const TownSpot &a, const TownSpot &b) { return a.people > b.people; });
	auto good = [&](const Edge &e) { return e.kind == rv::Kind::Road && !e.owner && !e.one_way && !SpecOf(e.road).path && e.road != RoadKind::Highway && !e.tram; };
	std::map<uint32_t, bool> can;
	auto takes = [&](const Edge &e) { if (!rails) return true; const auto [i, fresh] = can.try_emplace(e.id, false); if (fresh) i->second = Works(v, e.path.At(e.Length() / 2)); return i->second; };
	for (const TownSpot &town : towns) {
		std::vector<std::pair<double, uint32_t>> starts;
		for (const EdgePtr &e : net->edges) if (e && good(*e)) if (const double far = (net->GetNode(e->a)->p.XY() - town.centre).Length(); far < town.radius + 100) starts.push_back({std::abs(far - 200), e->a});
		std::sort(starts.begin(), starts.end());
		if (starts.size() > 12) starts.resize(12);
		for (auto &[far, from] : starts) {
			/* The shortest way to each crossing. */
			std::map<uint32_t, std::pair<double, uint32_t>> best{{from, {0, 0}}};
			std::priority_queue<std::pair<double, uint32_t>, std::vector<std::pair<double, uint32_t>>, std::greater<>> queue;
			queue.push({0, from});
			while (!queue.empty()) {
				const auto [length, at] = queue.top();
				queue.pop();
				if (length > best[at].first || length > 700) continue;
				if (length > 380) {
					std::vector<Vec2> back;
					for (uint32_t n = at; n != from;) { const Edge &e = *net->GetEdge(best[n].second); back.push_back(e.path.At(e.Length() / 2)); n = e.a == n ? e.b : e.a; }
					if (back.size() > 12 || back.size() < 2) continue;
					this->way.assign(back.rbegin(), back.rend());
					this->ends[0] = this->way.front(); this->ends[1] = this->way.back(); this->cargo = Cargo::People;
					if ((this->ends[0] - this->ends[1]).Length() > 260) return true;
				}
				for (uint32_t id : net->GetNode(at)->edges) if (const Edge &e = *net->GetEdge(id); good(e) && takes(e)) {
					const uint32_t next = e.a == at ? e.b : e.a;
					const double now = length + e.Length();
					if (const auto old = best.find(next); old == best.end() || now < old->second.first) { best[next] = {now, id}; queue.push({now, next}); }
				}
			}
		}
	}
	return false;
}
/** Two shores with only water between them, the first one near people. */
bool Trial::FindShores(const View &v)
{
	const Place here = v.world.Here();
	const Vec2 half = v.world.land.Reach();
	/* Deep enough, and no low bridge above it. */
	const ChartPtr chart = v.world.Fleet()->Water();
	auto water = [&](Vec2 p) { const int c = chart ? chart->IndexOf(p) : -1; return v.world.land.Water(p.x, p.y) != Terrain::NO_WATER && (c < 0 || chart->head[size_t(c)] >= 14); };
	struct Shore { Vec2 p, out; double town; };
	std::vector<Shore> shores;
	Random random;
	random.state = 7;
	for (int n = 0; n < 200000 && shores.size() < 1500; n++) {
		const Vec2 p{(random.Below(20001) / 10000.0 - 1) * (half.x - 200), (random.Below(20001) / 10000.0 - 1) * (half.y - 200)};
		if (water(p)) continue;
		for (int k = 0; k < 8; k++) if (const Vec2 out = WayOf(k * 3); water(p + out * 25) && water(p + out * 90) && water(p + out * 160)) {
			double town = 1e9;
			for (const TownSpot &t : here.towns) town = std::min(town, (t.centre - p).Length() - t.radius);
			shores.push_back({p + out * 12, out, town});
			break;
		}
	}
	std::sort(shores.begin(), shores.end(), [](const Shore &a, const Shore &b) { return a.town < b.town; });
	for (const bool people : {true, false}) {
	this->lonely = !people;
	/* First near homes, and only a few of all the others. */
	const size_t some = people ? size_t(std::count_if(shores.begin(), shores.end(), [](const Shore &s) { return s.town < 200; })) : std::min<size_t>(shores.size(), 400);
	std::map<size_t, bool> can;
	auto works = [&](size_t i) { const auto [at, fresh] = can.try_emplace(i, false); if (fresh) at->second = people ? Serves(v, shores[i].p, Cargo::People, true, true, 400) : Works(v, shores[i].p); return at->second; };
	for (size_t i = 0; i < some; i++) for (size_t j = i + 1; j < some; j++) {
		const Vec2 a = shores[i].p + shores[i].out * 100, b = shores[j].p + shores[j].out * 100;
		const double far = (a - b).Length();
		if (far < 600 || far > 4000) continue;
		bool free = true;
		for (double s = 0; s <= far && free; s += 20) free = water(a + (b - a) * (s / far));
		if (!free || !works(i) || !works(j)) continue;
		this->ends[0] = shores[i].p; this->ends[1] = shores[j].p; this->cargo = Cargo::People;
		/* The shipyard: on the shore near the first one. */
		this->way.clear();
		for (const Shore &s : shores) if (const double d = (s.p - shores[i].p).Length(); d > 120 && d < 1500 && (s.p - shores[j].p).Length() > 120) {
			const Vec2 q = s.p + s.out * 100;
			bool open = true;
			for (double t = 0; t <= (q - a).Length() && open; t += 20) open = water(a + (q - a) * (t / std::max(1.0, (q - a).Length())));
			if (open) this->way.push_back(s.p);
		}
		if (!this->way.empty()) return true;
	}
	}
	return false;
}
/** Level land beside two towns. */
bool Trial::FindFields(const View &v)
{
	const Place here = v.world.Here();
	std::vector<TownSpot> towns(here.towns.begin(), here.towns.end());
	std::sort(towns.begin(), towns.end(), [](const TownSpot &a, const TownSpot &b) { return a.people > b.people; });
	std::vector<Vec2> found;
	for (const TownSpot &t : towns) {
		bool near = false;
		for (Vec2 p : found) near |= (p - t.centre).Length() < 2500;
		if (near) continue;
		bool ok = false;
		for (double far = t.radius + 100; far < t.radius + 1300 && !ok; far += 150) for (int k = 0; k < 24 && !ok; k++) if (const Vec2 p = t.centre + WayOf(k) * far; Serves(v, p, Cargo::People, true, true, 400)) { found.push_back(p); ok = true; }
		if (found.size() == 2) { this->ends[0] = found[0]; this->ends[1] = found[1]; this->cargo = Cargo::People; return true; }
	}
	return false;
}

/* ---------------------------------------------------------------- The lines */

const char *Trial::NameOf(Line line) { static const char *const NAMES[] = {"bus", "truck", "train", "tram", "ship", "aircraft"}; return line < Line::COUNT ? NAMES[size_t(line)] : ""; }

Trial::Trial(Line line) : line(line)
{
	auto land = [](Vec2 p) { Move m; m.what = What::Land; m.at = p; return m; };
	auto edges = [](const View &v) { size_t n = 0; for (const EdgePtr &e : v.world.Net()->edges) n += e != nullptr; return n; };
	/* Draws the way that was found. */
	auto draw = [=, this](double least, double most) {
		this->Add("a click begins the line", [=, this](const View &v) -> std::optional<Move> { if (!this->FindWorks(v, least, most)) return {}; this->before = edges(v); return land(this->way.front()); }, [](const View &v) { return v.hand && v.hand->line.on && !v.hand->line.pulls; });
		this->Add("a second click builds it", [=, this](const View &) -> std::optional<Move> { return land(this->way.back()); }, [=, this](const View &v) { return edges(v) > this->before; });
		this->Add("Escape ends the line and keeps the tool", [](const View &) { Move m; m.what = What::Escape; return m; }, [](const View &v) { return v.hand && !v.hand->line.on; });
	};
	/* Two places that are clicked as they were found, far from each other. */
	auto place = [=, this](int which, std::string name) {
		this->Add(std::move(name), [=, this](const View &v) -> std::optional<Move> { this->before = Stops(v); return Works(v, this->ends[which]) ? std::optional(land(this->ends[which])) : std::nullopt; }, [=, this](const View &v) {
			if (Stops(v) <= this->before) return false;
			this->stations.resize(size_t(which) + 1);
			this->stations[size_t(which)] = Newest(v);
			return true;
		});
	};
	/* A search is no click: the next step fails when it found nothing. */
	auto search = [this](std::string name, rv::SafeFunction<bool(const View &)> find) { this->Add(std::move(name), [find](const View &v) { return find(v) ? std::optional(Move{}) : std::nullopt; }, [](const View &) { return true; }); };
	switch (line) {
		case Line::Bus:
			this->Bar(Window::RoadBar);
			this->Tool(BarItem::BusStop);
			search("there is a street for it", [this](const View &v) { return this->FindStreet(v, false); });
			this->Station(0, "a click on the street builds a stop"); this->Station(1, "and a second one");
			this->Tool(BarItem::Depot); this->Depot(Kind::Road, "a click beside the street builds a depot");
			this->Buy(Kind::Road, true); this->Orders(Kind::Road, true); // As few clicks as possible. The other lines put each tool away by hand.
			break;
		case Line::Truck:
			this->Bar(Window::RoadBar);
			this->Tool(BarItem::Road); draw(500, 3500);
			this->Tool(BarItem::TruckStop); this->Station(0, "a click on the road builds a truck stop at the first industry"); this->Station(1, "and one at the second");
			this->Tool(BarItem::Depot); this->Depot(Kind::Road, "a click beside the road builds a depot");
			this->Away(); this->Buy(Kind::Road); this->Orders(Kind::Road);
			break;
		case Line::Train:
			this->Bar(Window::RailBar);
			this->Tool(BarItem::Track); draw(900, 6000);
			this->Tool(BarItem::Station);
			this->Add("a button chooses 140 m", [](const View &) { Move m; m.what = What::Press; m.press = [](const Act &a) { return a.go && a.go->window == Window::PlaceStation && a.go->Filter(1) == 141; }; return m; }, [](const View &v) { return v.hand && v.hand->ask.Filter(1) == 141; });
			this->Station(0, "a click on the track builds a station at the first industry"); this->Station(1, "and one at the second");
			this->Tool(BarItem::Signals);
			this->Add("a click beside the track builds a signal", [=, this](const View &v) -> std::optional<Move> {
				this->before = v.world.Rail()->Plan()->signals.size();
				const Vec2 a = this->way.front(), d = this->way.back() - a;
				/* Between the stations. */
				for (int k = 0; k < 40; k++) if (const Vec2 p = a + d * (0.5 + (k % 2 ? 1 : -1) * k * 0.005) + d.Unit().Left() * -3; Works(v, p)) return land(p);
				return {};
			}, [this](const View &v) { return v.world.Rail()->Plan()->signals.size() > this->before; });
			this->Tool(BarItem::Depot); this->Depot(Kind::Train, "a click at the end of the track builds a depot");
			this->Away(); this->Buy(Kind::Train); this->Orders(Kind::Train);
			break;
		case Line::Tram:
			this->Bar(Window::TramBar);
			this->Tool(BarItem::Change);
			search("there are streets for rails", [this](const View &v) { return this->FindStreet(v, true); });
			for (size_t i = 0; i < 12; i++) this->Add(i ? "" : "clicks put rails in the streets", [=, this](const View &v) -> std::optional<Move> {
				/* A short way needs fewer clicks. */
				if (i >= this->way.size()) return Move{};
				const rv::Hit h = v.world.Net()->Nearest(this->way[i], 11, rv::Kind::Road, true);
				if (h.edge && v.world.Net()->GetEdge(h.edge)->tram) return Move{};
				return land(this->way[i]);
			}, [=, this](const View &v) { if (i >= this->way.size()) return true; const rv::Hit h = v.world.Net()->Nearest(this->way[i], 11, rv::Kind::Road, true); return h.edge && v.world.Net()->GetEdge(h.edge)->tram; });
			this->Tool(BarItem::TramStop); this->Station(0, "a click on the rails builds a stop"); this->Station(1, "and a second one");
			this->Tool(BarItem::Depot); this->Depot(Kind::Road, "a click beside the rails builds a depot");
			this->Buy(Kind::Road, true); this->Orders(Kind::Road, true);
			break;
		case Line::Ship:
			this->Bar(Window::WaterBar);
			this->Tool(BarItem::Dock);
			search("there are two shores for it", [this](const View &v) { return this->FindShores(v); });
			place(0, "a click on the shore builds a dock"); place(1, "and a second one");
			this->Tool(BarItem::Shipyard);
			this->Add("a click on the shore builds a shipyard", [=, this](const View &v) -> std::optional<Move> {
				this->before = ShedsOf(v.world, Kind::Ship, v.me.company).size();
				for (Vec2 p : this->way) if (Works(v, p)) return land(p);
				return {};
			}, [this](const View &v) { const auto all = ShedsOf(v.world, Kind::Ship, v.me.company); for (const Shed &s : all) this->depot = std::max(this->depot, s.id); return all.size() > this->before; });
			this->Away(); this->Buy(Kind::Ship); this->Orders(Kind::Ship);
			break;
		case Line::Aircraft:
			this->Bar(Window::AirBar);
			this->Tool(BarItem::Airport);
			search("there is level land beside two towns", [this](const View &v) { return this->FindFields(v); });
			place(0, "a click builds an airport");
			this->Add("its hangar is the depot", [](const View &) { return Move{}; }, [this](const View &v) { for (const Shed &s : ShedsOf(v.world, Kind::Plane, v.me.company)) this->depot = std::max(this->depot, s.id); return this->depot != 0; });
			place(1, "and a second one");
			this->Away(); this->Buy(Kind::Plane); this->Orders(Kind::Plane);
			break;
		case Line::COUNT: break;
	}
}

Move Trial::Next(const View &v)
{
	static constexpr int MOMENTS = 12, DAYS = 700;
	auto fail = [&](const std::string &why) { Move m; m.what = What::Failed; m.name = this->steps[this->at].name + ": " + why; this->report += "FAILED " + m.name + "\n"; return m; };
	while (this->at < this->steps.size()) {
		Step &s = this->steps[this->at];
		if (!this->asked) {
			const std::optional<Move> m = s.move(v);
			if (!m) return fail("no place for it was found, or something is missing");
			this->asked = true; this->tries = 0;
			if (m->what != What::Wait) { Move out = *m; out.name = s.name; return out; }
		}
		if (s.done(v)) {
			if (!s.name.empty()) this->report += "ok     " + s.name + "\n";
			this->at++; this->asked = false;
			continue;
		}
		Move wait;
		wait.name = s.name;
		if (s.slow) wait.days = 1;
		if (++this->tries > (s.slow ? DAYS : MOMENTS)) return fail("it did not happen");
		return wait;
	}
	Move m;
	m.what = What::Done;
	return m;
}

} // namespace rvui
