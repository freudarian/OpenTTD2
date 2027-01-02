// Riverfold: the build bars, and what stays in the hand while a player builds. See Docs/bars.md.
#include "toolkit.h"
#include "rvui/bars.h"
#include "rvui/company.h"
#include <algorithm>

namespace rvui {

using namespace rv;

/* ---------------------------------------------------------------- What is on them */

namespace {
struct Entry {
	BarItem id;
	Window window;
	int tab;
	const char *icon, *name, *tip;
	Deed deed = Deed::COUNT;
	std::vector<std::pair<size_t, int>> set{}; ///< Choices that belong to this button: their number in Ask::filter, and the value.
	int from = 0;                          ///< Year.
};
struct Bar { Window window; std::vector<Entry> items; };
}
static const std::vector<Bar> &AllBars()
{
	using I = BarItem;
	using W = Window;
	static const Entry DEMOLISH{I::Demolish, W::Demolish, 0, "Remove", "Remove", "Take away one thing, with its price", Deed::Remove}, CLEAR{I::Clear, W::ClearArea, 0, "Clear", "Clear an area", "Take away many things at once"};
	static const Entry BRIDGE{I::ChangeBridge, W::ChangeBridge, 0, "Bridge", "Another bridge", "A faster or more beautiful one in the same place"};
	static const std::vector<Bar> ALL = {
		{W::RailBar, {
			{I::Track, W::Draw, 0, "Track", "Track", "Draw a track: a click for each point", Deed::Track},
			{I::WholeLine, W::Draw, 0, "Curve", "Whole line", "Click both ends. The game finds the way, and shows its price before you build"},
			{I::SecondTrack, W::Draw, 0, "Plus", "Second track", "Beside a track that is there"},
			{I::Loop, W::Draw, 0, "TurnRound", "Passing loop", "A second track that leaves yours and comes back, so that trains can pass"},
			{I::Slip, W::Draw, 0, "Join", "Slip", "Curves where two tracks cross, so that trains can change from one to the other"},
			DEMOLISH,
			{I::Depot, W::PlaceDepot, 0, "Depot", "Depot", "Here you buy trains", Deed::Depot},
			{I::Waypoint, W::Points, 0, "Waypoint", "Waypoint", "A place on the way, for orders"},
			{I::Station, W::PlaceStation, 0, "Station", "Station", "Platforms for trains", Deed::Station},
			{I::Signals, W::PlaceSignals, 0, "Signal", "Signals", "They keep trains apart", Deed::Signal},
			{I::Bridge, W::Draw, 0, "Bridge", "Bridge", "A bridge of the kind that you choose"},
			{I::Tunnel, W::Draw, 0, "Tunnel", "Tunnel", "Through a hill"},
			{I::Change, W::ChangeTrack, 0, "Convert", "Change tracks", "Put up wires, or make another kind of track"},
			{I::Entrance, W::Improve, 0, "Entrance", "Second entrance", "For a station, with a bridge over the tracks"},
			{I::CloseTrack, W::CloseTrack, 0, "Closed", "Close a track", "Keep trains out of a track for some time"},
			BRIDGE, CLEAR,
		}},
		{W::RoadBar, {
			{I::Road, W::Draw, 1, "Street", "Road", "Draw a road: a click for each point", Deed::Road},
			{I::WholeLine, W::Draw, 1, "Curve", "Whole road", "Click both ends. The game finds the way, and shows its price before you build"},
			DEMOLISH,
			{I::Depot, W::PlaceDepot, 1, "DepotRoad", "Depot", "Here you buy buses and trucks", Deed::Depot},
			{I::Waypoint, W::Points, 0, "WaypointRoad", "Waypoint", "A place on the way, for orders"},
			{I::BusStop, W::PlaceStop, 0, "BusStop", "Bus stop", "On the road, or a yard with bays"},
			{I::TruckStop, W::PlaceStop, 1, "TruckStop", "Truck stop", "Where trucks load and unload"},
			{I::Crossing, W::Crossing, 0, "TrafficLight", "Crossings", "Traffic lights, and who goes first"},
			{I::Roundabout, W::Crossing, 1, "Roundabout", "Roundabout", "In the place of a crossing"},
			{I::Bridge, W::Draw, 1, "Bridge", "Bridge", "A bridge of the kind that you choose"},
			{I::Tunnel, W::Draw, 1, "Tunnel", "Tunnel", "Through a hill"},
			{I::Change, W::ChangeRoad, 0, "ConvertRoad", "Change roads", "Another kind of road, one way, rails for trams or a toll"},
			{I::Paths, W::Draw, 1, "Footpath", "Paths", "For people on foot, and bicycles", Deed::COUNT, {{0, int(RoadKind::Footpath)}}},
			{I::YardHall, W::Improve, 1, "Hall", "Roof over bays", "Over the bays of a yard"},
			BRIDGE, CLEAR,
		}},
		{W::TramBar, {
			{I::TramTrack, W::Draw, 2, "TramRails", "Tram track", "Draw a track for trams, or a street with rails"},
			DEMOLISH,
			{I::Depot, W::PlaceDepot, 2, "DepotTram", "Depot", "Here you buy trams", Deed::Depot},
			{I::Waypoint, W::Points, 0, "WaypointRoad", "Waypoint", "A place on the way, for orders"},
			{I::TramStop, W::PlaceStop, 2, "TramStop", "Tram stop", "On the road, or a yard with bays", Deed::Station},
			{I::Bridge, W::Draw, 2, "Bridge", "Bridge", "A bridge of the kind that you choose"},
			{I::Tunnel, W::Draw, 2, "Tunnel", "Tunnel", "Through a hill"},
			{I::Change, W::ChangeRoad, 2, "ConvertRoad", "Change roads", "Put rails in a road that is there"},
			CLEAR,
		}},
		{W::WaterBar, {
			{I::Canal, W::Draw, 3, "Canal", "Canal", "Draw a canal. Locks and aqueducts come by themselves"},
			DEMOLISH,
			{I::Shipyard, W::PlaceDepot, 3, "Shipyard", "Shipyard", "Here you buy ships", Deed::Depot},
			{I::Dock, W::PlaceDock, 0, "Dock", "Dock", "Where ships load and unload", Deed::Station},
			{I::Buoy, W::Points, 0, "Buoy", "Buoy", "A place on the water, for orders"},
			{I::River, W::River, 0, "River", "River", "Make room for larger ships"},
			CLEAR,
		}},
		{W::AirBar, {
			{I::Airport, W::PlaceAirport, 0, "Airport", "Airport", "With a runway. Its hangar is the depot", Deed::Station, {}, 1919},
			{I::Heliport, W::PlaceAirport, 1, "Helipad", "Helicopters", "A field without a runway", Deed::COUNT, {}, 1948},
			{I::RoofLanding, W::Improve, 2, "Headquarters", "Roof landing", "For helicopters, on your headquarters", Deed::COUNT, {}, 1948},
			DEMOLISH,
			{I::AirPoint, W::Points, 1, "WaypointAir", "Point in the air", "Aircraft can fly over it, for orders"},
			{I::Airfield, W::Airfield, 0, "Convert", "Change an airport", "More stands, a longer runway, or close it for some time"},
		}},
		{W::LandBar, {
			{I::Raise, W::Mould, 0, "Raise", "Raise", "Higher land", Deed::Raise},
			{I::Lower, W::Mould, 1, "Lower", "Lower", "Deeper land", Deed::Lower},
			{I::Smooth, W::Mould, 2, "Smooth", "Smooth", "Take away bumps", Deed::Smooth},
			{I::Flatten, W::Mould, 3, "Flatten", "Flatten", "As high as where you begin", Deed::Flatten},
			{I::Shape, W::ShapeLand, 0, "Terrace", "Shapes", "Slopes, terraces, cliffs and beaches"},
			DEMOLISH,
			{I::BuyLand, W::Land, 0, "BuyLand", "Buy land", "So that nobody else builds there"},
			{I::Trees, W::Trees, 0, "Plant", "Trees", "Plant or fell trees"},
			{I::Sign, W::Signs, 0, "Sign", "Sign", "A name or a note on the map"},
			{I::Object, W::Objects, 0, "Statue", "Objects", "Things in the landscape, such as those of add-ons"},
			{I::Head, W::PlaceHead, 0, "Headquarters", "Headquarters", "Build or move your headquarters"},
			CLEAR,
		}},
	};
	return ALL;
}
static const Bar *BarFor(Window window) { for (const Bar &b : AllBars()) if (b.window == window) return &b; return nullptr; }
const std::vector<BarLook> &Bars()
{
	static const std::vector<BarLook> LIST = {
		{Window::RailBar, "Train", "Railway", "Tracks, depots, stations and signals", Deed::Track}, {Window::RoadBar, "Bus", "Roads", "Roads, depots, stops for buses and trucks", Deed::Road}, {Window::TramBar, "Tram", "Trams", "Rails in the road, depots and stops", Deed::COUNT},
		{Window::WaterBar, "Ship", "Water", "Canals, docks and shipyards", Deed::COUNT}, {Window::AirBar, "Aircraft", "Air", "Airports, and fields for helicopters", Deed::COUNT}, {Window::LandBar, "Raise", "Land", "Hills, trees, land and signs", Deed::Raise},
	};
	return LIST;
}
ItemLook LookOf(Window bar, BarItem item)
{
	if (const Bar *b = BarFor(bar)) for (const Entry &i : b->items) if (i.id == item) return {i.icon, i.name, i.tip, i.from};
	return {};
}
bool BarExists(const World &w, Window bar)
{
	const int32_t year = w.Money() ? w.Money()->Today().year : 0;
	if (bar == Window::TramBar) return year >= SpecOf(RoadKind::Tramway).from;
	if (bar == Window::AirBar) return year >= 1919;
	return BarFor(bar) != nullptr;
}
Window BarOf(BarItem item) { for (const Bar &b : AllBars()) for (const Entry &i : b.items) if (i.id == item) return b.window; return Window::None; }

/* ---------------------------------------------------------------- The bar as a window */

/* Ask::about: the chosen button. Ask::filter[0]: the kind of track or road. Ask::other: 1 when the switch "Remove mode" is on. */
static int32_t YearOf(const World &w) { return w.Money()->Today().year; }
static int KindNow(const Ask &bar, int32_t year)
{
	if (bar.window == Window::RailBar) { const int32_t wires = SpecOf(Rail::Electric).from; return Or(bar, 0, wires && year >= wires ? int(Rail::Electric) : int(Rail::Plain)); }
	return Or(bar, 0, 0);
}
/** The tool of a button, as it is without any choice of the player. */
static Ask Fresh(const Ask &bar, const Entry &i, int32_t year)
{
	Ask a = bar;
	a.window = i.window; a.tab = i.tab; a.about = uint32_t(i.id); a.other = 0; a.filter.clear(); a.picked.clear(); a.find.clear();
	a.kind = 0;
	for (const auto &[at, value] : i.set) a = a.With(at, value + 1);
	if (i.window == Window::Airfield) a.about = 0; // There it is a thing.
	const bool takes = i.window >= Window::Draw && i.window <= Window::PlaceAirport;
	if (takes && bar.other == 1) a.kind = 1;
	if (i.set.empty()) {
		if (i.window == Window::Draw && i.tab < 3) a = a.With(0, KindNow(bar, year) + 1);
		if (i.window == Window::PlaceDepot && i.tab == 0) a = a.With(1, KindNow(bar, year) + 1);
	}
	if (i.id == BarItem::Change && bar.window == Window::RailBar) a = a.With(0, KindNow(bar, year) + 1);
	return a;
}
static Sheet MakeBar(const World &w, const Ask &ask)
{
	const Bar &bar = *BarFor(ask.window);
	const int32_t year = YearOf(w);
	Sheet s;
	for (const BarLook &l : Bars()) if (l.bar == ask.window) { s.title = l.name; s.icon = l.icon; }
	s.company = ask.company; s.row = true;
	std::vector<Option> kinds;
	auto not_yet = [&](int32_t from) { return !from ? std::string("Nobody makes this yet.") : from > year ? "Not before " + std::to_string(from) + "." : std::string(); };
	auto add = [&](int value, const char *icon, const char *name, const std::string &no) { kinds.push_back({value, icon, name, no.empty(), no, false, -1}); };
	if (ask.window == Window::RailBar) {
		static const char *const ICONS[] = {"Track", "Wires", "Monorail", "Maglev"};
		for (int i = 0; i < int(Rail::COUNT); i++) add(i, ICONS[i], SpecOf(Rail(i)).name, i ? not_yet(SpecOf(Rail(i)).from) : "");
	} else if (ask.window == Window::RoadBar) {
		static const char *const ICONS[] = {"Street", "Country", "Avenue", "Highway"};
		for (int i = 0; i < 4; i++) add(i, ICONS[i], SpecOf(RoadKind(i)).name, not_yet(SpecOf(RoadKind(i)).from));
	} else if (ask.window == Window::TramBar) {
		add(0, "TramRails", "Tram track", not_yet(SpecOf(RoadKind::Tramway).from));
		add(1, "Street", "Street with rails", not_yet(SpecOf(RoadKind::Tramway).from));
	}
	if (!kinds.empty()) {
		Part p;
		p.kind = Part::Kind::Buttons;
		p.buttons.push_back(Menu(int32_t(BarItem::Kind), ask, 0, KindNow(ask, year), ask.window == Window::RailBar ? "The kind of track for all buttons here" : "The kind of road for all buttons here", std::move(kinds)));
		s.parts.push_back(std::move(p));
	}
	Part tools;
	tools.kind = Part::Kind::Buttons;
	for (const Entry &i : bar.items) {
		Button b = Press(int32_t(i.id), i.icon, i.name, i.tip, Go(Fresh(ask, i, year)));
		b.pressed = ask.about == uint32_t(i.id);
		if (i.deed != Deed::COUNT) KeyOn(b, ask, i.deed);
		tools.buttons.push_back(Grey(std::move(b), i.from > year ? not_yet(i.from) : ""));
	}
	s.parts.push_back(std::move(tools));
	Part last;
	last.kind = Part::Kind::Buttons;
	if (ask.window != Window::LandBar) {
		Ask off = ask;
		off.other = ask.other == 1 ? 0 : 1;
		Button b = Press(int32_t(BarItem::TakeAway), "Bin", "Remove mode", "While this is on, each tool takes away what it otherwise builds, and only that", Go(off));
		b.pressed = ask.other == 1;
		last.buttons.push_back(std::move(b));
	}
	Button undo = Press(int32_t(BarItem::Undo), "Undo", "Undo", "Takes back what you built last, within a minute", Send(ask, {By(ask, Undo{})}, "Taken back")), redo = Press(int32_t(BarItem::Redo), "Redo", "Redo", "Builds again what you took back last", Send(ask, {By(ask, Redo{})}, "Built again"));
	KeyOn(undo, ask, Deed::Undo); KeyOn(redo, ask, Deed::Redo);
	last.buttons.push_back(std::move(undo)); last.buttons.push_back(std::move(redo));
	s.parts.push_back(std::move(last));
	return s;
}
const std::vector<Maker> &BarWindows()
{
	static const std::vector<Maker> LIST = [] { std::vector<Maker> out; for (const BarLook &l : Bars()) out.push_back({l.bar, l.name, MakeBar, false}); return out; }();
	return LIST;
}

/* ---------------------------------------------------------------- What the player holds */

static uint32_t KeyOf(const Ask &bar, uint32_t item) { return uint32_t(bar.window) << 16 | item; }
void Bench::Leave()
{
	if (this->hand && this->hand->ask.window != Window::Beside && this->bar.window != Window::None && this->bar.about) this->kept[KeyOf(this->bar, this->bar.about)] = this->hand->ask;
	this->hand.reset();
	this->bar.about = 0;
}
void Bench::Take(const Ask &tool)
{
	Hand h;
	h.ask = tool;
	if (tool.window == Window::Draw && tool.tab < 3 && tool.about < uint32_t(BarItem::SecondTrack)) h.ask.picked = this->design;
	this->hand = h;
}
void Bench::Hold(const Ask &tool) { this->Leave(); this->Take(tool); }
void Bench::Open(const World &, const Ask &who, Window window)
{
	const bool same = window == this->bar.window;
	this->Leave();
	if (this->bar.window != Window::None) { this->bar.other = 0; this->bars[this->bar.window] = this->bar; }
	this->bar = {};
	if (same || !BarFor(window)) return;
	const auto old = this->bars.find(window);
	Ask a;
	a.window = window; a.company = who.company; a.player = who.player; a.host = who.host; a.taste = who.taste;
	if (old != this->bars.end() && old->second.company == who.company) a.filter = old->second.filter;
	this->bar = a;
}
bool Bench::Click(const World &w, const Act &act, bool in_bar)
{
	if (!act.commands.empty() || !act.go) return false;
	const Ask &go = *act.go;
	/* The bar itself: another kind, or the switch. The tool in the hand follows. */
	if (BarFor(go.window)) {
		if (go.window != this->bar.window) return false;
		const uint32_t item = this->bar.about;
		const bool kind = go.Filter(0) != this->bar.Filter(0);
		this->bar.filter = go.filter; this->bar.other = go.other;
		for (const Entry &i : BarFor(this->bar.window)->items) if (this->hand && uint32_t(i.id) == item) {
			const Ask fresh = Fresh(this->bar, i, YearOf(w));
			Hand &h = *this->hand;
			if (h.ask.kind != fresh.kind) { rvui::Cancel(h); h.ask.kind = fresh.kind; }
			if (kind && i.set.empty() && i.window == Window::Draw) h.ask = h.ask.With(0, fresh.Filter(0));
			if (kind && i.window == Window::PlaceDepot && i.tab == 0) h.ask = h.ask.With(1, fresh.Filter(1));
			if (kind && i.id == BarItem::Change && this->bar.window == Window::RailBar) h.ask = h.ask.With(0, fresh.Filter(0));
		}
		return true;
	}
	if (go.window == Window::Company || go.window == Window::Tools || !KitOf(go.window)) return false;
	/* A choice in the window of the tool, or what comes beside the line. */
	if (!in_bar && this->hand) {
		Ask &now = this->hand->ask;
		if (now.window == Window::Beside) this->design = go.picked;
		const bool other = go.window != now.window || go.tab != now.tab;
		if (go.window == Window::Beside && now.window == Window::Draw && this->bar.about) this->kept[KeyOf(this->bar, this->bar.about)] = now;
		now = go;
		if (other) { this->hand->line = {}; this->hand->ends.clear(); }
		return true;
	}
	/* A button of the bar. The one that is chosen puts the tool away. */
	uint32_t item = go.about;
	if (const Bar *b = BarFor(this->bar.window); b && go.window == Window::Airfield) item = uint32_t(BarItem::Airfield);
	const bool same = this->hand && item && item == this->bar.about;
	/* A bridge, a tunnel or a whole line is for the kind of road that is being drawn, and the other way around. */
	auto draws = [](uint32_t i) { return i == uint32_t(BarItem::Road) || i == uint32_t(BarItem::Bridge) || i == uint32_t(BarItem::Tunnel) || i == uint32_t(BarItem::WholeLine); };
	const int road = this->hand && this->bar.window == Window::RoadBar && draws(item) && draws(this->bar.about) ? this->hand->ask.Filter(0) : 0;
	this->Leave();
	if (same) return true;
	Ask tool = go;
	if (auto old = this->kept.find(KeyOf(this->bar, item)); this->bar.window != Window::None && old != this->kept.end() && old->second.company == go.company) {
		/* As it was left, but with the kind of track or road that the bar has now. */
		tool = old->second;
		tool.kind = go.kind; tool.taste = go.taste; tool.host = go.host;
		for (size_t i = 0; i < go.filter.size(); i++) if (go.filter[i]) tool = tool.With(i, go.filter[i]);
	}
	if (road) tool = tool.With(0, road);
	this->bar.about = item;
	this->Take(tool);
	return true;
}
void Bench::Built(const World &, bool ok)
{
	if (!this->hand) return;
	if (ok == this->hand->line.ends) this->hand->line = {}; // A whole line that could not be built stays, so that the player can lead it another way.
	if (!ok) return;
	const Taste *t = this->bar.taste ? this->bar.taste.get() : this->hand->ask.taste.get();
	/* A line goes on until the player ends it, and a brush until it is let go. */
	const Kit *k = KitOf(this->hand->ask.window);
	if (k && k->grip != Kit::Grip::Brush) this->hand->built = this->hand->at;
	if (t && !t->keep_tool && !this->hand->line.on && k && k->grip != Kit::Grip::Brush) this->Leave();
}
void Bench::PutAway(Window tool) { if (this->hand && this->hand->ask.window == tool) { rvui::Cancel(*this->hand); this->Leave(); } }
bool Bench::Cancel()
{
	if (this->hand) {
		/* From the window for what comes beside a line back to the line. */
		if (this->hand->ask.window == Window::Beside && this->bar.window != Window::None) {
			this->design = this->hand->ask.picked;
			const uint32_t item = this->bar.about;
			if (auto old = this->kept.find(KeyOf(this->bar, item)); old != this->kept.end()) { this->Take(old->second); return true; }
		}
		if (!rvui::Cancel(*this->hand)) this->Leave();
		return true;
	}
	if (this->bar.window == Window::None) return false;
	this->bar.other = 0; this->bars[this->bar.window] = this->bar;
	this->bar = {};
	return true;
}
void Bench::Remember(const Taste &taste)
{
	const auto t = std::make_shared<const Taste>(taste);
	this->bar.taste = t;
	if (this->hand) this->hand->ask.taste = t;
}
uint32_t Bench::Scopes() const
{
	if (!this->hand) return WITH_NOTHING;
	const Ask &a = this->hand->ask;
	const Kit *k = KitOf(a.window);
	if (!k) return WITH_NOTHING;
	if (a.window == Window::Draw) return a.tab == 1 || a.tab == 2 ? WITH_ROAD : WITH_TRACK;
	return k->grip == Kit::Grip::Brush ? WITH_BRUSH : k->turns || (a.window >= Window::PlaceDepot && a.window <= Window::PlaceAirport) ? WITH_PLACE : WITH_NOTHING;
}
bool Bench::Key(const World &w, const Ask &who, Deed deed)
{
	const Taste usual;
	/* What the window of the tool has on a button. */
	if (this->hand && SpecOf(deed).scope != Scope::Always) {
		if (SpecOf(deed).scope == Scope::Brush) { Wheel(*this->hand, deed == Deed::Larger ? 1 : -1); return true; }
		const std::string key = KeyText(this->hand->ask.taste ? *this->hand->ask.taste : usual, deed);
		if (key.empty()) return false;
		const Sheet s = Make(w, this->hand->ask);
		for (const Part &p : s.parts) for (const Button &b : p.buttons) if (b.key == key && b.enabled) {
			if (b.input.need == Need::Nothing) return this->Click(w, b.act, false);
			/* A menu: the next one that is possible. */
			if (b.input.need != Need::Pick) continue;
			const std::vector<Option> &list = b.input.options;
			size_t now = 0;
			while (now < list.size() && !list[now].now) now++;
			for (size_t i = 1; i < list.size(); i++) if (const Option &o = list[(now + i) % list.size()]; o.enabled) { Given g; g.number = o.value; return this->Click(w, b.then(g), false); }
		}
		return true;
	}
	/* The letters and numbers that take a tool: from the bar that is open, or else from the first that has it. */
	for (int pass = 0; pass < 2; pass++) for (const Bar &bar : AllBars()) {
		if ((bar.window == this->bar.window) != (pass == 0)) continue;
		for (const Entry &i : bar.items) if (i.deed == deed) {
			if (i.from > YearOf(w)) continue;
			if (pass) { this->Open(w, who, bar.window); }
			return this->Click(w, Go(Fresh(this->bar, i, YearOf(w))), true);
		}
	}
	return false;
}

} // namespace rvui
