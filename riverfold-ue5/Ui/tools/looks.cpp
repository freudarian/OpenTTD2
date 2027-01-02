// Riverfold: makes saved games in which everything new of the versions 37 to 39 can be seen, for pictures of it without a mouse (Scripts/dev.sh look).
// rv_looks FOLDER [WORDS]
// WORDS: only pictures with this in their name. See Sim/tools/scene.h.
#include "../../Sim/tools/scene.h"
#include "rv/forecast.h"
#include "rv/route.h"
#include "rv/scenic.h"
#include "rv/weather.h"
#include "rvui/company.h"
#include "rvui/first.h"
#include "rvui/medals.h"
#include "rvui/tools.h"
#include "rvui/vehicles.h"
#include "rvart/life.h"
#include "rvart/station.h"
#include "rvart/street.h"
#include <set>

using rvui::Window;

namespace rv { struct TestVehicles { // Years of a station at once, for its picture.
	static uint8_t Room(const World &w, const Slab &s) { return w.SquareFor(s, 3); }
	static void Set(World &w, const Slab &s) { w.SetSlab(s); const Vec2 p = s.HallAt().XY(), far{60, 60}; w.woods->Clear(p - far, p + far, [&](Vec2 q) { return s.OnSquare(q, 1); }); w.woods_copy = nullptr; }
	static Economy &Books(World &w) { return *w.economy; }
}; }

static std::string wanted;
constexpr double DEGREES = 57.29578;
static double TurnOf(Vec2 way) { return std::atan2(way.y, way.x) * DEGREES; }

/** A picture of a place, with what the game does first, and what one should see. */
static void Shot(const std::string &save, const std::string &name, Vec2 p, double turn, double far, double slope, const std::string &first, const std::string &shows)
{
	if (name.find(wanted) != std::string::npos) Picture(save, "here", p, turn, far, slope, 0, name, first, shows);
}
static std::string Open(Window window, uint32_t about = 0, int kind = 0, int tab = 0) { char t[80]; std::snprintf(t, sizeof t, "window %d %u %d %d", int(window), about, kind, tab); return t; }
/** The save is only written when one of its pictures is wanted. */
static void Keep(const std::string &save, const World &w)
{
	dates[save] = TextOf(w.Money()->Today());
	if (list.find(save + " ") == std::string::npos) return;
	const std::vector<uint8_t> bytes = Packed(w);
	Write(save, bytes);
	std::string why;
	Check(Unpack(bytes, Threads, why, {}, w.Map()) != nullptr, save + ": the game can open it " + why);
}

static const TownData &Largest(const World &w)
{
	const TownData *town = nullptr;
	for (auto &[id, t] : w.Cities()->list) if (!town || t.people > town->people) town = &t;
	return *town;
}
static void Months(World &w, int count, const std::function<void()> &each = {})
{
	const Parallel threads = Threads;
	for (int m = 0; m < count; m++) { if (each) each(); for (int i = 0; i < World::MONTH; i++) { w.Step(&threads); w.changed.clear(); } }
}
static uint32_t Stop(World &w, Vec2 p)
{
	StationDraft d; d.kind = StopKind::Bus; d.ax = Mm(p.x); d.ay = Mm(p.y); d.join = JOIN_NONE;
	const Result r = w.Do({1, BuildStation{d}}, Threads);
	return r.ok ? r.id : 0;
}
static bool Drive(World &w, uint32_t yard, uint16_t model, std::vector<uint32_t> stops, uint32_t *id = nullptr)
{
	std::vector<Order> way;
	for (uint32_t s : stops) way.emplace_back().target = s;
	const Result car = w.Do({1, TrafficCommand{BuyRoad{yard, model}}}, Threads);
	if (id) *id = car.id;
	return car.ok && w.Do({1, TrafficCommand{SetOrders{car.id, way}}}, Threads).ok && w.Do({1, TrafficCommand{RunTrain{car.id, true}}}, Threads).ok;
}
/** Stops along the streets of a town, so far from each other, and a depot. */
static uint32_t Stops(World &w, const TownData &t, size_t most, double apart, std::vector<uint32_t> &stops, std::vector<Vec2> &at)
{
	const Vec2 centre = t.Centre();
	const double wide = t.Radius();
	uint32_t yard = 0;
	for (int k = 0; k < 6000 && (stops.size() < most || !yard); k++) {
		const double far = wide * 0.8 * std::sqrt(Hash01(k, 1, 5)), a = 6.28 * Hash01(k, 2, 5);
		const Hit h = w.Net()->Nearest(centre + Vec2{Cos(a), Sin(a)} * far, 40, Kind::Road);
		if (!h.edge) continue;
		const Edge &e = *w.Net()->GetEdge(h.edge);
		const Vec2 p = e.path.At(h.s) + e.path.Direction(h.s).Left() * 6;
		bool free = true;
		for (Vec2 q : at) free &= (q - p).Length() > apart;
		if (!free) continue;
		if (stops.size() < most) { if (const uint32_t s = Stop(w, p)) { stops.push_back(s); at.push_back(p); } }
		else if ((yard = Shed(w, p))) at.push_back(p);
	}
	return yard;
}
static uint16_t Bus(int year, int climate = 0)
{
	for (size_t i = 0; i < RoadModels().size(); i++) if (const RoadModel &m = RoadModels()[i]; m.load == Cargo::People && !m.tram && OnSale(m, year, climate)) return uint16_t(i);
	return 0;
}
/** What the tool for lines says when somebody clicks at a and points at b. */
static rvui::Preview Drawn(const World &w, int tab, Vec2 a, Vec2 b)
{
	rvui::Bench bench; // As the game does it: with the key of the tool.
	bench.Key(w, rvui::Ask(), tab ? rvui::Deed::Road : rvui::Deed::Track);
	rvui::Hand hand = *bench.hand;
	rvui::Mouse m; m.at = a; m.over = true;
	for (const bool down : {true, false}) { m.down = down; hand = rvui::Use(w, hand, m).hand; }
	m.at = b; hand = rvui::Use(w, hand, m).hand;
	const rvui::Thought t = rvui::Think(w, hand);
	rvui::Preview p = t ? t.work(w.land) : rvui::Preview();
	p.ok &= p.shown && p.end; // The game waits for these two.
	return p;
}
static bool Says(const rvui::Preview &p, const char *fact) { return std::any_of(p.facts.begin(), p.facts.end(), [&](const rvui::Row &r) { return r.cells[0].text == fact; }); }
static std::string Draws(int tab, Vec2 a, Vec2 b) { char t[120]; std::snprintf(t, sizeof t, "line %d %.1f %.1f %.1f %.1f", tab, a.x, a.y, b.x, b.y); return t; }

/** A town: windows, stops, depots, steps, and each quality from the same place. */
static void InTown()
{
	World w = Begin(21, Climate::Mild, 1975);
	const TownData &t = Largest(w);
	std::vector<uint32_t> stops;
	std::vector<Vec2> at;
	const uint32_t yard = Stops(w, t, 3, 200, stops, at);
	Check(stops.size() == 3 && yard, "town: three stops and a depot");
	if (stops.size() < 3 || !yard) return;
	for (int i = 0; i < 4; i++) Check(Drive(w, yard, Bus(1975), {stops[size_t(i % 2)], stops[size_t(i % 2) + 1]}), "town: a bus");
	Months(w, 1);
	const std::string save = "look-town";
	for (size_t i = 0; i < 3; i++) Shot(save, "38-paths-" + std::to_string(i + 1), at[i], -40, 48, -38, "clean", "a bus stop in a town. Worn paths lead from it over the lawns to houses in other streets, when there are any. The corner beside the stop has a bench, a bin or flowers. No path goes through a house or a hedge");
	Shot(save, "38-depot-corner", at[3], 30, 48, -32, "near Corners", "a depot for buses. Its corners are dressed: barrels, a sign, a lamp. Nothing stands in the way of the gate");
	/* The first picture waits until a bus stands there. */
	const auto along = [&](Vec2 p) { const Hit h = w.Net()->Nearest(p, 200, Kind::Road); return h.edge ? TurnOf(w.Net()->GetEdge(h.edge)->path.Direction(h.s)) : 0; };
	if (std::string("41-boarding").find(wanted) != std::string::npos) Picture(save, "stands", at[1], along(at[1]) + 14, 24, -20, 240, "41-boarding", "clean", "a bus at its stop: people come out of its door and walk to a house, others walk from the shelter to the door. Nobody walks through the bus or the shelter");
	Shot(save, "41-smoke", t.Centre(), -55, 160, -20, "hour 8", "a cold morning in January: thin smoke rises from many chimneys of homes, not from all, and leans with the wind");
	Shot(save, "41-shops", at[1], along(at[1]) + 14, 36, -18, "hour 12", "a shopping street at noon: people on the pavement, and some go in and out of doors. Nobody stands in a wall or in a shop window");
	/* Walls with many windows, close by. */
	const BuildingPtr *high = nullptr;
	const auto all = w.Homes()->Near(t.Centre() - Vec2{600, 600}, t.Centre() + Vec2{600, 600});
	/** From where the camera looks at it: not from within the house on the other side of the street. */
	const auto free = [&](const BuildingPtr &b) {
		const double turn = (TurnOf(b->Front() * -1) + 25) / 57.29578;
		const Vec2 eye = b->p.XY() + b->Front() * (b->depth / 2) - Vec2{Cos(turn), Sin(turn)} * 25;
		return std::none_of(all.begin(), all.end(), [&](const BuildingPtr &o) { return (o->p.XY() - eye).Length() < std::max(o->width, o->depth) * 0.7 + 4; });
	};
	for (const BuildingPtr &b : all) if (b->town == t.id && (!high || b->floors * b->width > (*high)->floors * (*high)->width) && free(b)) high = &b;
	Check(high, "town: a large building with an open place before it");
	if (!high) return;
	const Vec2 front = (*high)->Front();
	const Vec2 middle = (*high)->p.XY();
	Shot(save, "37-windows-near", middle + front * ((*high)->depth / 2), TurnOf(front * -1) + 25, 26, -14, "clean", "the windows of the largest building from close by: blinds, curtains and plants, not all alike, and nothing flickers or lies in front of the glass");
	Shot(save, "37-windows-far", middle, TurnOf(front * -1) + 25, 110, -18, "clean", "the same building from 110 m: the windows still look different from each other");
	/* The street that lies highest above the land beside it: the same question as RvNear::Stairs. */
	double most = 0;
	Vec2 step, out;
	for (const EdgePtr &e : w.Net()->edges) if (e && e->kind == Kind::Road && !e->owner && SpecOf(e->road).Paved() && !SpecOf(e->road).path) for (double s = e->cut_a + 8; s < e->Length() - e->cut_b - 8; s += 4) for (double side : {-1.0, 1.0}) {
		const Vec2 way = e->path.Direction(s).Left() * side, p = e->path.At(s) + way * (SpecOf(e->road).half + SpecOf(e->road).side + 4);
		if (const double falls = e->Z(s) - w.land.Height(p.x, p.y); falls > most && falls < 3 && !w.Homes()->At(p, 5)) { most = falls; step = p; out = way; }
	}
	Check(most > 0.7, "town: a street above the land", most);
	Shot(save, "38-steps", step, TurnOf(out * -1) + 20, 34, -20, "near Stairs", "a street that runs above the land beside it: a wall or a bank with a railing, and steps down to the houses. No railing in front of a door, nothing in the air");
	static const char *const LEVELS[] = {"low", "medium", "high", "ultra"};
	for (int i = 0; i < 4; i++) for (const bool near : {false, true})
		Shot(save, std::string("38-quality-") + LEVELS[i] + (near ? "-near" : ""), near ? at[0] : t.Centre(), near ? 20 : -55, near ? 60 : 420, near ? -14 : -32, "quality " + std::to_string(i), std::string("the same place at the level ") + LEVELS[i] + ". All houses, trees and shadows are there at each level. Low has flat light and simpler models, Medium softer light, High and Ultra look nearly the same");
	Shot(save, "38-settings", t.Centre(), -55, 420, -32, Open(Window::Settings), "the settings with the part \"The picture\": Low, Medium, High and Ultra, with Ultra or the own choice pressed. All words fit on their buttons");
	Shot(save, "39-house-wishes", middle, TurnOf(front * -1) + 25, 110, -18, Open(Window::Building, (*high)->id), "the window of a building says what it needs to grow");
	Shot(save, "37-songs", t.Centre(), -55, 420, -32, "songs", "the small music player says \"Put MP3 files in the folder MP3 of the game.\" and has the button \"Open the folder\" (unless there are songs in that folder)");
	/* How the windows follow each other: step by step as a click does it, see "windows" in RvChecks.cpp. */
	if (!w.Roads()->vehicles.empty()) {
		const auto step = [&](const char *how, Window window, uint32_t about = 0, int kind = 0, int tab = 0) {
			rvui::Ask ask; ask.window = window; ask.about = about; ask.company = 1; ask.kind = uint8_t(kind); ask.tab = tab;
			if (window != Window::Game) Check(!rvui::Make(w, ask).gone, "windows: there is something to show in window " + std::to_string(int(window))); // That one is made by the shelf.
			char s[80]; std::snprintf(s, sizeof s, " %s:%d:%u:%d:%d", how, int(window), about, kind, tab);
			return std::string(s);
		};
		const uint32_t bus = w.Roads()->vehicles.begin()->first;
		constexpr int ROAD = int(rvui::Kind::Road);
		const auto shows = [&](const char *name, const std::string &steps, const char *what) { Shot(save, std::string("48-windows-") + name, t.Centre(), -55, 420, -32, "windows " + steps, what); };
		const std::string to_bus = step("open", Window::Town, t.id) + step("link", Window::Station, stops[1]) + step("link", Window::Vehicle, bus, ROAD);
		const std::string top = ". At the top of the screen are eight buttons, and the one that it belongs to is lit";
		shows("follow", "1" + to_bus, "one window, although a town, a station and a bus were opened after each other: the bus, with an arrow in its title that goes back to the station, and at its left side the pages of a bus");
		shows("pinned", "2" + step("open", Window::Town, t.id) + " pin" + step("link", Window::Station, stops[1]) + step("link", Window::Vehicle, bus, ROAD), "two windows: the town with its pin in, and beside it the bus with an arrow back. They don't lie over each other");
		shows("pages", "1" + step("open", Window::Towns) + step("page", Window::Industries), ("one window with the list of industries. At its left side are the pages for towns, industries, stations and waypoints, with the second one lit, and there is no arrow" + top).c_str());
		shows("company", "1" + step("open", Window::Company) + step("page", Window::Books), ("the income and costs of the company, with seven pages at the left side and the second one lit" + top).c_str());
		shows("game", "1" + step("open", Window::Game), ("the window of the game: save now, saved games, new game, main menu, goals, rivals and playing together, with its pages at the left side" + top).c_str());
		shows("bar", "1 bar:0", "the build bar for railways: one row of icons in the middle, right above the landscapes at the lower edge, with its name in the title. Nothing of it is cut off, and the land above it is free");
		shows("tool", "2 track", "the same row with the button for track lit, and the window with the choices for track at the right side. They don't lie over each other");
		shows("camera", "1" + step("open", Window::View, bus, ROAD, int(rvui::Way::Beside)), "a small window with its own camera that looks at a bus, sharp and with the same light as the land behind it");
	}
	Keep(save, w);
	int waits = 0;
	while (waits < 240 * 20 && !Happened(w, "stands", at[1])) { w.Step(); waits++; }
	Check(waits < 240 * 20, "town: a bus comes to its stop in time", waits / 20.0);
}

/** Two years of food and goods: the town is larger, and its squares have more stalls. */
static void Shops()
{
	World w = Begin(21, Climate::Mild, 1975);
	const uint32_t id = Largest(w).id;
	const auto place = [&]() -> BuildingPtr {
		const TownData &t = w.Cities()->list.at(id);
		BuildingPtr best;
		for (const BuildingPtr &b : w.Homes()->Near(t.Centre() - Vec2{900, 900}, t.Centre() + Vec2{900, 900})) if ((b->kind == BuildingKind::Square || b->kind == BuildingKind::MarketHall) && (!best || b->kind == BuildingKind::Square)) best = b;
		return best;
	};
	const BuildingPtr square = place();
	Check(square != nullptr, "shops: a square");
	if (!square) return;
	const auto shoot = [&](const std::string &save, const std::string &name, const std::string &shows) {
		const Vec2 front = square->Front();
		Shot(save, name, square->p.XY(), TurnOf(front * -1) + 25, 50, -30, "clean", shows);
	};
	shoot("look-shops-empty", "38-shops-empty", "the square of a town that gets nothing: one stall or none");
	Keep("look-shops-empty", w);
	Months(w, 14, [&] { for (Cargo kind : {Cargo::Food, Cargo::Goods}) w.Service()->Got(id, 1, kind, w.Cities()->ShopNeed(w.Cities()->list.at(id)) / 12, w.Money()->clock.day); });
	Check(w.Cities()->Trade(w.Cities()->list.at(id)) > 800, "shops: they are full", w.Cities()->Trade(w.Cities()->list.at(id)));
	Check(w.Homes()->Find(square->id, square->p.XY()) != nullptr, "shops: the square is still there");
	shoot("look-shops-full", "38-shops-full", "the same square after a year of food and goods: more stalls, with awnings and wares. No stall stands in another or on the street");
	Shot("look-shops-full", "42-pigeons", square->p.XY(), TurnOf(square->Front() * -1), 15, -34, "birds Pigeon 11 5 20", "ten pigeons or more in the middle of the picture, on the paving of the square of a town: they walk and peck. None floats or stands in a stall or in a person");
	Shot("look-shops-full", "38-shops-window", square->p.XY(), -55, 420, -32, Open(Window::Town, id), "the window of the town says how full its shops are, and that it grows faster because of it");
	/* People by place: near offices, and in the smallest town. */
	const TownData &t = Largest(w), *village = &t;
	for (auto &[id, one] : w.Cities()->list) if (one.people < village->people) village = &one;
	const auto along = [&](Vec2 p) { const Hit h = w.Net()->Nearest(p, 200, Kind::Road); return h.edge ? TurnOf(w.Net()->GetEdge(h.edge)->path.Direction(h.s)) : 0; };
	int tall = 0;
	Vec2 offices;
	for (const BuildingPtr &b : w.Homes()->Near(t.Centre() - Vec2{900, 900}, t.Centre() + Vec2{900, 900})) if ((b->kind == BuildingKind::Offices || b->kind == BuildingKind::GlassTower) && !b->empty) {
		int floors = 0;
		const Vec2 p = b->p.XY() + b->Front() * (b->depth / 2 + 6);
		for (const BuildingPtr &o : w.Homes()->Near(p - Vec2{90, 90}, p + Vec2{90, 90})) if (o->kind == BuildingKind::Offices || o->kind == BuildingKind::GlassTower) floors += o->floors;
		if (floors > tall) { tall = floors; offices = p; }
	}
	Check(tall >= 12 && t.people >= 4000 && village->people < 1000, "shops: offices in a city, and a village", tall);
	Shot("look-shops-full", "42-offices", offices, along(offices) + 14, 40, -20, "hour 9 15 4", "a street with offices in the morning: many people in suits, and between them others as everywhere");
	Shot("look-shops-full", "42-village", village->Centre(), along(village->Centre()) + 14, 40, -20, "hour 11 3 0", "the same day in a village: pavements in the sun show their stones, and coats and colours of the land, nobody in a suit. In summer there are straw hats");
	Shot("look-shops-full", "43-city", offices, along(offices) + 14, 9, -12, "hour 9", "the same street from close by: dust at the foot of the walls, dark spots and cracks in pavement and asphalt, rough plaster that does not flicker, and it still looks cared for. People have elbows, their feet don't slide, and those who wait look around");
	Shot("look-shops-full", "43-offices", offices, along(offices) + 14, 110, -42, "hour 11", "the offices from above: paved squares with a fountain or a tree, benches and planters where lawns were. The slabs lie on the ground without gaps");
	Shot("look-shops-full", "43-village", village->Centre(), along(village->Centre()) + 40, 70, -32, "hour 11", "a village: a green with a pump and a bench, vegetable gardens, baskets with flowers on the lamp posts, aerials on some chimneys that all look the same way");
	Shot("look-shops-full", "43-village-near", village->Centre(), along(village->Centre()) + 14, 9, -12, "hour 11", "the street of the village from close by: no more dust or cracks than in version 42");
	/* Painted fields far from the next farm, town and road. */
	Vec2 field;
	float farm = 0;
	for (int k = 0; k < 4000; k++) {
		const Vec2 p = t.Centre() + Vec2{Hash01(k, 1, 9) - 0.5, Hash01(k, 2, 9) - 0.5} * 7000;
		float least = w.Net()->Nearest(p, 120, Kind::Road).edge || !w.Homes()->Near(p - Vec2{150, 150}, p + Vec2{150, 150}).empty() ? 0 : 1;
		for (int i = 0; i < 9 && least > farm; i++) { const Vec2 q = p + Vec2{i % 3 - 1.0, i / 3 - 1.0} * 120; const double h = w.land.Height(q.x, q.y); least = std::min(least, w.land.CoverAt(q.x, q.y, h).farm); }
		for (const SitePtr &one : *w.Money()->Sites()) if ((one->Middle() - p).Length() < 700) least = 0;
		if (least > farm) { farm = least; field = p; }
	}
	Check(farm > 0.55, "shops: painted fields", farm);
	Shot("look-shops-full", "43-hedges", field, -55, 170, -24, "hour 11", "fields between the farms: hedges with a tree here and there, low walls and wild strips stand exactly on the borders that are painted on the land, with a gap now and then");
	/* A small house of 60 years or more, near others that are old: its foot from close by. */
	const int year = DateOf(w.Money()->clock.day).year;
	BuildingPtr old;
	const Vec3 sun = DaylightAt(0, {.hold = 11}).sun;
	double most = 0;
	for (auto &[id, one] : w.Cities()->list) for (const BuildingPtr &b : w.Homes()->Near(one.Centre() - Vec2{700, 700}, one.Centre() + Vec2{700, 700})) if ((b->kind == BuildingKind::Cottage || b->kind == BuildingKind::WingHouse || b->kind == BuildingKind::Farmhouse) && !b->empty && b->Front().Dot({sun.x, sun.y}) > 0.45) { // Its front in the sun: dirt in the shade looks like shadow.
		double worn = 0;
		for (const BuildingPtr &o : w.Homes()->Near(b->p.XY() - Vec2{25, 25}, b->p.XY() + Vec2{25, 25})) worn += std::min((year - o->year) / 70.0, 1.0);
		if (year - b->year >= 60 && worn > most) { most = worn; old = b; }
	}
	Check(old != nullptr, "shops: old houses beside each other", most);
	if (old) Shot("look-shops-full", "42-worn", old->p.XY() + old->Front() * (old->depth / 2), TurnOf(old->Front() * -1) + 25, 9, -14, "hour 11", "the front of an old house in the sun, with the pavement before it: dust and splashes at the foot of the walls, faded paint, grass along them, here and there a vine. Nothing grows before a door or a window, and it is not too much");
	Keep("look-shops-full", w);
}

/** Industries that are busy: ways and people at work, and new buildings beside the old ones. */
static void AtWork()
{
	World w = Begin(21, Climate::Mild, 1960);
	Economy &e = const_cast<Economy &>(*w.Money());
	const auto busy = [&] {
		for (auto &[id, i] : e.industries) {
			i.level = 3000; i.warned = -1; i.last_taken = e.clock.day;
			i.past.resize(24);
			for (Industry::Month &m : i.past) { m.made.fill(100); m.could.fill(100); m.taken.fill(100); m.used.fill(1000); }
		}
	};
	const Industry *half = nullptr;
	for (int m = 0; m < 6 * 12 && !half; m++) {
		Months(w, 1, busy);
		for (auto &[id, i] : e.industries) for (const WorksSite::Part &p : i.site->parts) if (const double b = p.Built(e.clock.day); p.since > 0 && b > 0.35 && b < 0.7) half = &i;
	}
	Check(half != nullptr, "works: something is being built");
	if (!half) return;
	busy();
	const std::string save = "look-works";
	const WorksSite::Part *fresh = &half->site->parts.back();
	Shot(save, "38-works-grow", fresh->p.XY(), -50, 48, -40, "clean", "an industry that did well gets another building: a fence, a scaffold and a wall that is half as high as it will be, on the land of the industry");
	Shot(save, "38-works-grow-far", half->site->Middle(), -50, 210, -30, "clean", "the same industry as a whole. The new building does not stand in another one");
	int found = 0;
	std::set<Works> seen;
	for (auto &[id, i] : e.industries) if ((i.kind == Works::CoalMine || i.kind == Works::Sawmill || i.kind == Works::Farm) && seen.insert(i.kind).second) {
		found++;
		Shot(save, std::string("37-works-ways-") + std::to_string(found), i.site->Middle(), -40, 110, -30, "clean", std::string(SpecOf(i.kind).name) + ", busy, by day: worn ways between its parts and people at work on them. Nobody walks through a wall, and no way hangs above the land");
		if (i.kind == Works::Farm) Shot(save, "39-fields", i.site->Middle(), 40, 480, -24, "clean", "a farm with its fields: rows on the fields, fresh green grass, warm deep daylight with clear shadows");
	}
	Check(found > 1, "works: a mine, a sawmill or a farm", found);
	/* The meadows of three farms: cows, sheep or pigs, and hens before the barns. */
	int farms = 0;
	for (auto &[id, i] : e.industries) if (i.kind == Works::Farm && farms < 3) for (const WorksSite::Part &p : i.site->parts) if (p.kind == PartKind::Yard) {
		const std::string name = "49-farm-" + std::to_string(++farms);
		Shot(save, name + "-near", p.p.XY(), 40, 30, -24, "hour 11", "the meadow of a busy farm: cows, sheep with goats among them, or pigs, those of the pack. Each has a head, a tail, a coat and four feet on the grass; some graze, some look around, none lies there as if it had fallen, and none is upside down, smeared or sunk. The wind pump stands free of the fence");
		if (farms == 1) Shot(save, name + "-far", p.p.XY(), 40, 210, -24, "hour 11", "the same meadow from 210 m: our own animals, in the same colours and places. None is a white lump");
		break;
	}
	Check(farms > 0, "works: farms with a meadow", farms);
	Keep(save, w);
}

/** Woods from where a game begins, 700 m away. They are the same that the game finds, because their place only follows from the land: AnimalsOn in RvAnimals.cpp. */
static void Forest()
{
	const World w = Begin(21, Climate::Mild, 1960);
	const auto trees = w.Trees();
	std::vector<Vec2> deer;
	constexpr double CELL = art::LIFE_CELL;
	for (int x = -28; x < 28; x++) for (int y = -28; y < 28; y++) {
		const Vec2 low{x * CELL, y * CELL}, top = low + Vec2{CELL, CELL};
		art::LifeSpot spot;
		spot.trees = std::min(1.0, trees->In(low, top).size() / 160.0);
		int wet = 0;
		for (int i = 0; i < 64; i++) wet += w.land.Water(low.x + (i % 8 + .5) * 16, low.y + (i / 8 + .5) * 16) != Terrain::NO_WATER;
		spot.water = wet / 64.0; spot.houses = std::min(1.0, w.Homes()->Near(low, top).size() / 25.0);
		for (const art::Herd &h : art::AnimalsIn(x, y, spot)) if (h.kind == art::Animal::Deer) deer.push_back({h.middle.x, h.middle.y});
	}
	/* The place with the most herds in the picture. */
	size_t most = 0;
	Vec2 best;
	for (const Vec2 &p : deer) if (const size_t n = std::ranges::count_if(deer, [&](const Vec2 &q) { return (q - p).Length() < 260; }); n > most) { most = n; best = p; }
	Check(most > 1, "forest: herds of deer near each other", double(most));
	Shot("look-forest", "49-forest-700", best, 40, 700, -35, "hour 11", "woods from where a game begins: deer stand at their edges, small but there. " + std::to_string(most) + " herds live within 260 m of the middle");
	Shot("look-forest", "49-forest-250", best, 40, 250, -30, "hour 11", "the same woods from 250 m: a herd in or near the middle");
	Keep("look-forest", w);
}

/** A track along the most beautiful land, and lines that are only being drawn: with a view, and beyond the money. */
static void Lines()
{
	World w = Begin(12, Climate::Mild, 1960);
	const Vec2 reach = w.Map()->Half() - Vec2{600, 600};
	const auto place = [&](int k, int what) { return Vec2{(Hash01(k, what, 3) * 2 - 1) * reach.x, (Hash01(k, what, 4) * 2 - 1) * reach.y}; };
	const auto dry = [&](Vec2 p) { return w.land.Height(p.x, p.y) > 2 && w.land.Water(p.x, p.y) == Terrain::NO_WATER; };
	const std::string save = "look-line";
	/* The line that is drawn: about 3 km in one piece, dry at both ends, with as much view as there is. */
	Vec2 a, b;
	int best = 0;
	for (int k = 0; k < 3000; k++) {
		const Vec2 p = place(k, 1);
		const double turn = 6.28 * Hash01(k, 5, 6);
		const Vec2 q = p + Vec2{Cos(turn), Sin(turn)} * 2600;
		if (!w.Map()->Inside(q.x, q.y, 300) || !dry(p) || !dry(q)) continue;
		int view = 0, wet = 0;
		for (int i = 0; i <= 26; i++) { const Vec2 r = p + (q - p) * (i / 26.0); view += ScenicPay(ViewAt(w.land, w.Trees().get(), r)); wet += !dry(r); }
		if (view <= best || wet > 4) continue;
		const rvui::Preview drawn = Drawn(w, 0, p, q);
		if (!drawn.ok || !Says(drawn, "View")) continue;
		best = view; a = p; b = q;
	}
	Check(best > 0, "line: one with a view", best);
	const double turn = TurnOf(b - a) + 60;
	Shot(save, "37-view-drawn", (a + b) * 0.5, turn, 2300, -42, Draws(0, a, b) + " View", "a track that is being drawn over beautiful land. The words beside its end have a line \"View\", and each beautiful stretch has a small sign");
	Shot(save, "37-view-colours", (a + b) * 0.5, turn, 2300, -42, "wash " + std::to_string(int(rvui::Wash::Scenic)), "colours for beautiful land: strongest along water and hills, with an explanation in the window beside it");
	/* A railway that is there, through hills and along water, for its banks and a lookout. */
	std::vector<uint32_t> line;
	int beauty = 0;
	for (int k = 0; k < 40; k++) {
		RouteWish wish; wish.kind = Kind::Track; wish.a = place(k, 7); wish.b = place(k, 9);
		const double far = (wish.a - wish.b).Length();
		if (!dry(wish.a) || !dry(wish.b) || far < 2000 || far > 5000) continue;
		const std::vector<uint32_t> made = Lay(w, wish);
		int here = 0;
		for (uint32_t id : made) if (const Edge *e = w.Net()->GetEdge(id)) for (double s = 0; s < e->Length(); s += 50) here += ScenicPay(ViewAt(w.land, w.Trees().get(), e->path.At(s)));
		if (here > beauty) { beauty = here; line = made; }
	}
	Check(!line.empty(), "line: a railway through beautiful land", beauty);
	if (line.empty()) return;
	Vec2 steep, view, way{1, 0}, along{1, 0};
	double most = 0;
	int far = 0;
	for (uint32_t id : line) if (const Edge *e = w.Net()->GetEdge(id)) for (double s = 20; s < e->Length() - 20; s += 10) {
		const Vec2 p = e->path.At(s), left = e->path.Direction(s).Left();
		if (e->bridge[std::min(e->bridge.size() - 1, size_t(s / e->Spacing()))]) continue;
		for (double side : {-1.0, 1.0}) if (const double up = std::abs(w.land.Height(p.x + left.x * side * 12, p.y + left.y * side * 12) - e->Z(s)); up > most && up < 6) { most = up; steep = p; way = left * side; }
		if (const int v = ScenicPay(ViewAt(w.land, w.Trees().get(), p)); v > far) { far = v; view = p; along = left; }
	}
	Check(most > 2, "line: a bank beside it", most);
	Shot(save, "37-banks", steep, TurnOf(way) + 35, 34, -16, "near Slopes", "the bank beside a track: flowers, stones, bushes, or a wall where it is steep. All of it stands on the land, and nothing on the track");
	for (const double side : {0.0, 180.0}) Shot(save, side ? "37-lookout-back" : "37-lookout", view, TurnOf(along) + side + 30, 40, -22, "near Views", "a small lookout beside the track with a railing and a bench, level, some metres away from the track, with nothing right before it. From both sides");
	Keep(save, w);
	/* Too little money for all of it: about half. */
	Company &me = const_cast<Economy &>(*w.Money()).companies.at(1);
	const rvui::Preview free = Drawn(w, 0, a, b);
	w.Do({1, EconomyCommand{ChangeSetting{Setting::Unlimited, 0}}}, Threads);
	me.years.back().start += free.cost.value_or(0) / 2 - me.cash; // Or the save counts as damaged.
	me.cash = free.cost.value_or(0) / 2; me.loan = const_cast<Economy &>(*w.Money()).settings[Setting::MostLoan] * 100LL;
	const rvui::Preview poor = Drawn(w, 0, a, b);
	Check(poor.lacks > 0 && !poor.beyond.empty(), "line: the money ends halfway " + poor.problem, double(poor.lacks) / 100);
	Shot("look-poor", "37-stripes", (a + b) * 0.5, turn, 2300, -42, Draws(0, a, b), "a track that costs twice the money there is. The half beyond the money has crimson stripes, the price is red, and beside it stands how much is missing. One can tell it from the plain red of a line that cannot be built");
	Shot("look-poor", "37-stripes-near", b, turn, 260, -34, Draws(0, a, b), "the same stripes from close by");
	Keep("look-poor", w);
}

/** Bus lines after more than a year: one that earns, and one to a field where nobody lives. */
static void Money()
{
	World w = Begin(23, Climate::Mild, 1960);
	const TownData &t = Largest(w);
	std::vector<uint32_t> stops;
	std::vector<Vec2> at;
	const uint32_t yard = Stops(w, t, 3, 350, stops, at);
	Check(stops.size() == 3 && yard, "money: three stops and a depot");
	if (stops.size() < 3 || !yard) return;
	/* A road out of the town. */
	uint32_t lonely = 0;
	for (int k = 0; k < 400 && !lonely; k++) {
		const double turn = 6.28 * k / 50;
		const Vec2 out{Cos(turn), Sin(turn)};
		const Hit h = w.Net()->Nearest(t.Centre() + out * t.Radius() * (1 - 0.1 * (k / 50)), 60, Kind::Road);
		if (!h.edge) continue;
		const Vec2 a = w.Net()->GetEdge(h.edge)->path.At(h.s), b = a + out * 900;
		if (!w.Map()->Inside(b.x, b.y, 200)) continue;
		Draft d; d.road = RoadKind::Country; d.ax = Mm(a.x); d.ay = Mm(a.y); d.bx = Mm(b.x); d.by = Mm(b.y);
		if (const Result r = w.Do({1, Build{d}}, Threads); r.ok) lonely = Stop(w, r.end.XY() - out * 40);
	}
	Check(lonely != 0, "money: a stop in the fields");
	for (int i = 0; i < 2; i++) Check(Drive(w, yard, Bus(1960), {stops[0], stops[1]}), "money: a bus in the town");
	for (int i = 0; i < 2 && lonely; i++) Check(Drive(w, yard, Bus(1960), {stops[2], lonely}), "money: a bus to the fields");
	Months(w, 15);
	const Earnings earns = EarningsOf(w, 1);
	int bits = 0;
	for (auto &[id, b] : earns.edges) bits |= b.pays;
	Check(bits & 1 << int(Earnings::Pay::Loses), "money: a line loses money", bits);
	Check(bits & (1 << int(Earnings::Pay::Little) | 1 << int(Earnings::Pay::Well)), "money: a line earns money", bits);
	Shot("look-money", "38-profit", t.Centre(), -70, 1500, -52, "wash " + std::to_string(int(rvui::Wash::Profit)), "colours of profit on the roads: one line earns, the one to the fields loses, and the window beside it explains the colours. Where both use one street, both colours are seen");
	Shot("look-money", "38-profit-near", at[0], -40, 220, -36, "wash " + std::to_string(int(rvui::Wash::Profit)), "the same colours from close by: they lie on the street, and do not flicker with it");
	/* What comes after the first line, and two windows. */
	const rvui::Ask me;
	const auto says = [&](const rvui::NextStep &s) { return s.text.find("railway") != std::string::npos; };
	Check(says(rvui::StepOf(w, me, nullptr, {})), "money: the strip speaks of a railway");
	rvui::Bench bench;
	bench.Key(w, me, rvui::Deed::Track);
	const rvui::NextStep track = rvui::StepOf(w, me, &*bench.hand, {bench.bar});
	Check(track.at.has_value(), "money: and then of where its track begins");
	Shot("look-money", "39-first-railway", t.Centre(), -70, 700, -36, "first 0", "above the build bars a strip of paper: the first line earns money, and now comes a railway, with what it can bring from where to where. A soft light around the button Railway");
	if (track.at) Shot("look-money", "39-first-railway-track", *track.at, -70, 700, -36, "first 1", "after a click on Track: the strip says where the track begins, and a soft light lies on the land there, beside the industry that it names");
	Shot("look-money", "37-prices", t.Centre(), -55, 420, -32, Open(Window::Graphs, 0, 0, int(rvui::GraphTab::Prices)), "the window with the prices: what each cargo earns when its trip takes longer and longer. All names fit, and no line leaves the picture");
	for (int m = 0; m < 24 && w.Money()->subsidies.empty(); m++) Months(w, 1);
	Check(!w.Money()->subsidies.empty(), "money: there is a subsidy", double(w.Money()->subsidies.size()));
	Shot("look-money", "37-subsidies", t.Centre(), -55, 420, -32, Open(Window::Subsidies), "the window with the subsidies: who asks for what and why, how far it is, and how much more it pays");
	Keep("look-money", w);
}

/** A whole track between two towns with a cheap and a flat way: the longest that can be seen well from above. */
static void Whole(const World &w, const std::vector<std::pair<double, std::pair<const TownData *, const TownData *>>> &pairs)
{
	rvui::Bench bench;
	bench.Key(w, {}, rvui::Deed::Track);
	rvui::Hand h = *bench.hand;
	h.ask.about = uint32_t(rvui::BarItem::WholeLine);
	h.line.on = h.line.ends = true;
	for (size_t i = pairs.size(); i-- > 0;) {
		const TownData &s = *pairs[i].second.first, &t = *pairs[i].second.second;
		const Vec2 on = (t.Centre() - s.Centre()).Unit(), a = h.line.from = s.Centre() + on * (s.Radius() + 150), b = h.line.to = t.Centre() - on * (t.Radius() + 150);
		const double far_apart = (b - a).Length();
		if (far_apart > 2500) continue;
		const rvui::Preview p = rvui::See(w, h);
		if (!p.ok || std::none_of(p.marks.begin(), p.marks.end(), [](const rvui::Mark &m) { return m.tone == rvui::Tone::Dim && m.points.size() > 1; })) continue;
		rvui::Mouse mouse;
		const std::array<int64_t, 2> prices = rvui::Use(w, h, mouse).hand.ask.prices;
		if (prices[0] == prices[1]) continue; // The flat way is the cheapest one here: then there is only one line to see.
		/* The line goes away from the camera in the left part of the picture: the windows stand in the middle and at the right. */
		Shot("look-connects", "42-whole-line", (a + b) * 0.5 - on * far_apart * 0.13 + on.Left() * far_apart * 0.33, TurnOf(b - a), far_apart * 1.15, -50, "whole" + Draws(0, a, b).substr(6), "a whole track from " + s.name + " to " + t.name + " before it is built: the chosen way as a ribbon on the land, the flat way beside it pale but well seen, and the window with \"Build it\" and both prices");
		return;
	}
	Check(false, "connects: a whole line with two ways");
}

/** A road that is being drawn and joins two towns, with a piece over the river between them when there is one. */
static void Connects()
{
	World w = Begin(6, Climate::Mild, 1960);
	std::vector<std::pair<double, std::pair<const TownData *, const TownData *>>> pairs;
	for (auto &[id, s] : w.Cities()->list) for (auto &[other, t] : w.Cities()->list) if (id < other) pairs.push_back({(s.Centre() - t.Centre()).Length() - s.Radius() - t.Radius(), {&s, &t}});
	std::sort(pairs.begin(), pairs.end());
	const auto edge = [&](const TownData &t, Vec2 to, int k) -> std::optional<Vec2> {
		const Vec2 p = t.Centre() + (to - t.Centre()).Unit() * t.Radius() * (1.0 - 0.12 * k);
		const Hit h = w.Net()->Nearest(p, 90, Kind::Road);
		if (!h.edge) return {};
		return w.Net()->GetEdge(h.edge)->path.At(h.s);
	};
	for (const auto &[far, two] : pairs) for (int i = 0; i < 6; i++) for (int j = 0; j < 6; j++) {
		const auto a = edge(*two.first, two.second->Centre(), i), b = edge(*two.second, two.first->Centre(), j);
		if (!a || !b) continue;
		const rvui::Preview p = Drawn(w, 1, *a, *b);
		if (!p.ok || !Says(p, "Connects")) continue;
		const double long_ = (*a - *b).Length();
		/* In the left part of the picture, as for a whole line, and with room for the words beside its end. */
		const Vec2 on = (*b - *a).Unit();
		const double high = std::max(500.0, long_ * 1.4);
		Shot("look-connects", "39-connects", (*a + *b) * 0.5 - on * high * 0.05 + on.Left() * high * 0.36, TurnOf(on), high, -50, Draws(1, *a, *b) + " Connects", "a road that is being drawn from " + two.first->name + " to " + two.second->name + ". The words beside its end have a line \"Connects\" with both names, and each town has a sign");
		Whole(w, pairs);
		Keep("look-connects", w);
		return;
	}
	Check(false, "connects: two towns that one road can join");
}

/** Docks and airports in the look of their world, and what is special there. */
static void Worlds(Climate climate, const std::string &word)
{
	World w = Begin(6, climate, 1975);
	const std::string save = "look-" + word;
	Random r{5};
	const Vec2 reach = w.Map()->Half() - Vec2{400, 400};
	const auto place = [&] { const double x = r.Below(100001) / 50000.0 - 1; const double y = r.Below(100001) / 50000.0 - 1; return Vec2{x * reach.x, y * reach.y}; };
	uint32_t dock = 0, airport = 0;
	Vec2 port, field, water;
	for (int k = 0; k < 60000 && !dock; k++) {
		const Vec2 p = place();
		if (w.land.Water(p.x, p.y) == Terrain::NO_WATER) continue;
		StationDraft d;
		d.kind = StopKind::Dock; d.ax = d.bx = Mm(p.x); d.ay = d.by = Mm(p.y); d.bays = 2; d.join = JOIN_NONE;
		if (const Result built = w.Do({1, BuildStation{d}}, Threads); built.ok) dock = built.id;
	}
	Check(dock != 0, word + ": a dock");
	for (auto &[id, b] : w.Stops()->Plan()->berths) if (b.station == dock && !b.line.empty()) { port = b.line[b.line.size() / 2]; water = MooringAt(b, DockLength(b) / 2, 10).before; }
	for (int k = 0; k < 20000 && !airport; k++) {
		const Vec2 p = place();
		const double turn = r.Below(6283) / 1000.0;
		StationDraft d;
		d.kind = StopKind::Air; d.bays = 2; d.ax = Mm(p.x); d.ay = Mm(p.y); d.dx = Mm(p.x + Cos(turn) * 100); d.dy = Mm(p.y + Sin(turn) * 100); d.has_dir = true; d.join = JOIN_NONE;
		if (const Result built = w.Do({1, BuildStation{d}}, Threads); built.ok) { airport = built.id; field = p; }
	}
	Check(airport != 0, word + ": an airport");
	if (climate == Climate::North) for (auto &[id, b] : w.Stops()->Plan()->slabs) if (b.dock && !b.rig) { // Where RvAnimals.cpp puts them.
		const Vec2 out = b.Direction(b.Length() / 2).Left();
		Shot(save, "42-gulls", b.At(b.Length() / 2).XY() + out * (b.width / 2 + 34), TurnOf(out) + 50, 80, -14, "birds Seagull 11 3 50", "gulls over the water before a dock: they glide, turn and come down on the water, and none flies through the quay or a ship");
		break;
	}
	if (dock) Shot(save, "38-dock-" + word, port, TurnOf(port - water) + 35, 100, -24, "clean", "a harbour in the look of its world (" + word + "): its own hall, crane and quay, worn concrete, and people at work. It stands the right way round, with its quay at the water");
	if (airport) Shot(save, "38-airport-" + word, field, -45, 330, -28, "clean", "an airport in the look of its world (" + word + "): its own tower and hall, and nothing on the runway");
	uint32_t yards = 0;
	for (int k = 0; k < 60000 && !yards; k++) {
		const Vec2 p = place();
		if (w.land.Water(p.x, p.y) != Terrain::NO_WATER) if (const Result built = w.Do({1, BuildHarbour{{HarbourTool::Shipyard, Mm(p.x), Mm(p.y)}}}, Threads); built.ok) yards = built.id;
	}
	Check(yards != 0, word + ": a shipyard");
	for (auto &[id, y] : w.Fleet()->Harbour()->yards) if (id == yards) Shot(save, "40-shipyard-" + word, y.p, TurnOf(y.out * -1) + 35, 110, -20, "clean", "a shipyard in the look of its world (" + word + "), from the water: its own hall and roof, no gap between the roof and the front beam, and a ship inside");
	for (auto &[id, i] : w.Money()->industries) if (LikeOf(i.kind) == Works::WaterTower) { Shot(save, "43-water-tower", i.site->Middle(), -55, 90, -24, "clean", "a water tower between the houses of a town in the desert: beside the street and not in it, and no house stands in it"); break; }
	const TownData &home = Largest(w);
	std::vector<uint32_t> bus;
	std::vector<Vec2> kerb;
	Stops(w, home, 1, 100, bus, kerb);
	Check(!bus.empty(), word + ": a bus stop");
	/* Along the street, so that no house stands before the camera. */
	const Hit street = bus.empty() ? Hit{} : w.Net()->Nearest(kerb[0], 40, Kind::Road);
	if (!bus.empty()) Shot(save, "40-stop-" + word, kerb[0], TurnOf(w.Net()->GetEdge(street.edge)->path.Direction(street.s)) + 14, 24, -20, "clean", "a bus stop with the shelter of its world (" + word + "), beside the street and not in it");
	bool head = false;
	for (int k = 0; k < 4000 && !head; k++) {
		const double a = k * 2.4, far = home.Radius() + k * 0.3;
		const Vec2 p = home.Centre() + Vec2{Cos(a), Sin(a)} * far;
		if (!w.Do({1, EconomyCommand{PlaceHead{Mm(p.x), Mm(p.y), 0}}}, Threads).ok) continue;
		head = true;
		/* It grows with the years of a good company. The picture wants the largest one at once. */
		const_cast<Economy *>(w.Money())->companies.at(1).head.size = 4;
		Shot(save, "40-head-" + word, p, -50, 120, -24, "clean", "the largest headquarters in the look of its world (" + word + "): it stands on its ground, also on a slope, and nothing of it hangs in the air");
	}
	Check(head, word + ": headquarters");
	if (climate == Climate::South) {
		/* The building with the highest foundation. */
		BuildingPtr high;
		for (auto &[id, t] : w.Cities()->list) for (const BuildingPtr &b : w.Homes()->Near(t.Centre() - Vec2{700, 700}, t.Centre() + Vec2{700, 700})) if (!high || b->base > high->base) high = b;
		Shot(save, "37-foundation", high->p.XY() + high->Front() * -high->depth * 0.5, TurnOf(high->Front()) + 30, 42, -12, "clean", "the building with the highest foundation, from behind: long wooden boards or a wall down to the land, not stretched, and no gap at a corner");
		const TownData &t = Largest(w);
		Shot(save, "37-wooden-walls", t.Centre(), -55, 85, -20, "clean", "wooden houses in the south: boards of the same width everywhere, and corners that are closed");
		const std::optional<Vec2> sand = Sand(w);
		Check(sand.has_value(), word + ": bare desert");
		if (sand) Shot(save, "39-desert-near", *sand, -60, 30, -16, "clean", "the ground of the desert from close by: sand with stones and dry plants, and no green grass");
		if (sand) Shot(save, "39-desert", *sand, -60, 420, -20, "clean", "the same desert from further away: one can tell it from a dry meadow, and no straight edge or pattern lies in it");
	}
	if (climate == Climate::Toy) {
		/* The first bridge of stone that fits over a river. */
		bool built = false;
		for (const River &river : w.Map()->Rivers()) for (size_t i = 1; i + 1 < river.points.size() && !built; i++) {
			const Vec2 p = river.points[i].p.XY(), along = (river.points[i + 1].p.XY() - river.points[i - 1].p.XY()).Unit();
			Draft d;
			const Vec2 a = p + along.Left() * 90, b = p - along.Left() * 90;
			d.road = RoadKind::Country; d.ax = Mm(a.x); d.ay = Mm(a.y); d.bx = Mm(b.x); d.by = Mm(b.y); d.straight = d.steady = true; d.a_up = d.b_up = 5000; d.bridge = BridgeKind::Stone;
			if (river.points[i].lake || !w.Do({1, Build{d}}, Threads).ok) continue;
			built = true;
			Shot(save, "39-toy-bridge", p, TurnOf(along) + 25, 70, -14, "clean", "a stone bridge in the toy world: coloured blocks and no grey stone");
		}
		Check(built, "toy: a stone bridge");
		const TownData &t = Largest(w);
		std::vector<uint32_t> stops;
		std::vector<Vec2> at;
		const uint32_t yard = Stops(w, t, 2, 300, stops, at);
		std::vector<uint32_t> cars;
		for (size_t m = 0; m < RoadModels().size() && yard && stops.size() == 2 && cars.size() < 3; m++) if (const RoadModel &car = RoadModels()[m]; car.load == Cargo::People && !car.tram && OnSale(car, 1975, int(climate)) && !OnSale(car, 1975, 0)) { uint32_t id = 0; if (Drive(w, yard, uint16_t(m), stops, &id)) cars.push_back(id); }
		Check(!cars.empty(), "toy: vehicles that are only sold there", double(cars.size()));
		for (int i = 0; i < 30 * 20; i++) w.Step();
		for (size_t i = 0; i < cars.size(); i++) Shot(save, "38-toy-bus-" + std::to_string(i + 1), t.Centre(), 35, 13, -14, "follow " + std::to_string(cars[i]), "a vehicle that only the toy world has, on the road: wheels, lamps and doors stand where they should, and the wheels touch the street");
		if (yard) Shot(save, "38-toy-shop-road", t.Centre(), -55, 420, -32, Open(Window::Shop, yard, int(rvui::Kind::Road)), "the shop of a depot for road vehicles in the toy world, with its own vehicles and a picture of each");
		uint32_t shed = 0;
		for (int k = 0; k < 4000 && !shed; k++) {
			const Vec2 p = place();
			const Result track = w.Do(Line(Kind::Track, p, p + Vec2{140, 0}), Threads);
			if (!track.ok) continue;
			RailDraft d; d.tool = RailTool::Depot; d.ax = d.bx = track.end.x > p.x ? Mm(track.end.x) : Mm(p.x); d.ay = d.by = Mm(p.y);
			if (const Result made = w.Do({1, BuildRails{d}}, Threads); made.ok) shed = w.Rail()->Map()->rails->depots.rbegin()->first;
		}
		Check(shed != 0, "toy: a depot for trains");
		if (shed) Shot(save, "38-toy-shop-rail", t.Centre(), -55, 420, -32, Open(Window::Shop, shed, int(rvui::Kind::Train)), "the shop of a depot for trains in the toy world");
	}
	Keep(save, w);
}

/** All roads and tracks so near to a place are high bridges. */
static bool Decks(const World &w, Vec2 p, double far)
{
	int count = 0;
	for (uint32_t id : w.Net()->Near(p.x - far, p.y - far, p.x + far, p.y + far)) {
		const Edge &e = *w.Net()->GetEdge(id);
		for (double s = 0; s <= e.Length(); s += 2) if (const Vec3 q = e.At(s); (q.XY() - p).Length() < far) { if (!e.OnBridge(s) || q.z - w.land.Height(q.x, q.y) < 7) return false; count++; }
	}
	return count > 0;
}
/** Junctions on bridges. */
static void OnDecks()
{
	World w = Begin(6, Climate::Mild, 1990);
	const std::string save = "look-decks", walls = ". Railings on both sides, but none across a way, and nothing flickers where two decks meet";
	const Vec2 reach = w.Map()->Half() - Vec2{800, 800};
	int k = 0;
	/* A bridge of 400 m, 10 m above land without houses, and a second line that starts on it or lies across it. */
	const auto pair = [&](const std::string &name, Kind kind, Vec2 a, Vec2 b, double up, Vec2 mid = {}) {
		for (; k < 20000; k++) {
			const Vec2 p{(Hash01(k, 1, 46) * 2 - 1) * reach.x, (Hash01(k, 2, 46) * 2 - 1) * reach.y}, far{420, 420};
			if (!w.Homes()->Near(p - far, p + far).empty() || !w.Net()->Near(p.x - 420, p.y - 420, p.x + 420, p.y + 420).empty() || w.Trees()->Count(p, 60) > 3) continue;
			const auto line = [&](Vec2 from, Vec2 to, double high) { Draft d; d.kind = kind; d.steady = true; d.a_up = 10000; d.b_up = Mm(high); d.ax = Mm(p.x + from.x); d.ay = Mm(p.y + from.y); d.bx = Mm(p.x + to.x); d.by = Mm(p.y + to.y); return w.Do({1, Build{d}}, Threads).ok; };
			if (!line({-200, 0}, {200, 0}, 10)) continue;
			/* The price decides what is a bridge: on a hill only the ends were one, and the picture showed a street on the grass. */
			if (line(a, b, up) && Decks(w, p + mid, 45)) return p;
			w.Do({1, Undo{}}, Threads);
		}
		Check(false, "decks: a place for " + name);
		return Vec2{};
	};
	const Vec2 street = pair("a street", Kind::Road, {0, 0}, {60, -190}, 10), rail = pair("a switch", Kind::Track, {-150, 0}, {190, -60}, 10, {-90, 0}), cross = pair("a crossing", Kind::Track, {60, -190}, {-60, 190}, 10);
	for (const Vec2 p : {street, rail}) Check(std::any_of(w.Net()->nodes.begin(), w.Net()->nodes.end(), [&](const auto &n) { return n && n->edges.size() > 2 && (n->p.XY() - p).Length() < 200; }), "decks: the second line joins the first");
	Shot(save, "46-deck-street", street, 60, 75, -32, "clean", "a street that splits on a bridge, from above: one surface with its lines and pavements" + walls);
	Shot(save, "46-deck-street-below", street, 35, 26, 20, "clean", "the same junction from below: walls, an underside without holes and square pillars that stand in the ground, and the three bridges begin right behind it");
	Shot(save, "46-deck-switch", rail + Vec2{-90, 0}, 30, 60, -30, "clean", "a track that splits on a bridge: one wide deck that becomes two" + walls);
	Shot(save, "46-deck-cross", cross, 50, 50, -34, "clean", "two tracks that cross on a bridge: both go through" + walls);
	Keep(save, w);
}

/** A tool from its bar, used as a player does it. @param option A button in its window, or 0. @return What the last click did, or why it did nothing. */
static Result Uses(World &w, rvui::Window bar, rvui::BarItem item, int option, const std::vector<Vec2> &at)
{
	rvui::Bench bench;
	rvui::Ask me;
	me.player = 1; // As in the commands here, so that Undo is theirs.
	bench.Open(w, me, bar);
	const auto press = [&](const rvui::Ask &page, int id, bool in_bar) {
		const rvui::Sheet sheet = rvui::Make(w, page);
		for (const rvui::Part &part : sheet.parts) for (const rvui::Button &b : part.buttons) if (b.id == id && b.enabled) return bench.Click(w, b.act, in_bar);
		return false;
	};
	Result r;
	r.message = "there is no such button";
	if (!press(bench.bar, int(item), true) || !bench.hand || (option && !press(bench.hand->ask, option, false))) return r;
	r.message.clear();
	for (const Vec2 p : at) for (const bool down : {false, true, false}) {
		rvui::Mouse m; m.at = p; m.over = true; m.down = down;
		const rvui::Reply reply = rvui::Use(w, *bench.hand, m);
		bench.hand = reply.hand;
		if (!reply.say.empty()) r.message = reply.say;
		for (const Command &c : reply.act.commands) r = w.Do(c, Threads);
	}
	if (r.ok || item != rvui::BarItem::WholeLine) return r;
	const rvui::Preview seen = rvui::See(w, *bench.hand);
	if (seen.ok || seen.problem.empty()) r.message.clear(); else r.message = seen.problem;
	return r;
}

/** Tools that the game itself takes from their bars and uses, for "try" in RvChecks.cpp. Here they are tried first, and taken back: the saved game has none of it. */
static void Tools()
{
	World w = Begin(6, Climate::Mild, 1990);
	const std::string save = "look-tools";
	const Vec2 reach = w.Map()->Half() - Vec2{600, 600};
	int k = 0;
	const auto attempt = [&](const std::string &name, const char *what, rvui::Window bar, rvui::BarItem item, int option, const std::vector<Vec2> &at, Vec2 look, double turn, double far, const std::string &shows) {
		if (Happened(w, what, look) || !Uses(w, bar, item, option, at).ok) return false;
		const bool good = Happened(w, what, look);
		w.Do({1, Undo{}}, Threads);
		if (!good || Happened(w, what, look)) return false;
		int number = 0;
		while (rvui::Bars()[size_t(number)].bar != bar) number++;
		std::string first = "try " + std::to_string(number) + " " + std::to_string(int(item)) + " " + std::to_string(option) + " built";
		for (const Vec2 p : at) { char t[60]; std::snprintf(t, sizeof t, " %.2f %.2f", p.x, p.y); first += t; }
		if (name.find(wanted) != std::string::npos) Picture(save, what, look, turn, far, -34, 10, name, first, shows);
		return true;
	};
	const auto find = [&](const std::string &name, double room, const std::function<bool(Vec2)> &fits) {
		for (const int end = k + 20000; k < end; k++) {
			const Vec2 p{(Hash01(k, 1, 47) * 2 - 1) * reach.x, (Hash01(k, 2, 47) * 2 - 1) * reach.y}, far{room, room};
			if (w.Homes()->Near(p - far, p + far).empty() && w.Net()->Near(p.x - room, p.y - room, p.x + room, p.y + room).empty() && fits(p)) return;
		}
		Check(false, "tools: a place for " + name);
	};
	const auto line = [&](Kind kind, RoadKind road, Vec2 a, Vec2 b) { Draft d; d.kind = kind; d.road = road; d.ax = Mm(a.x); d.ay = Mm(a.y); d.bx = Mm(b.x); d.by = Mm(b.y); return w.Do({1, Build{d}}, Threads).ok; };
	using I = rvui::BarItem;
	find("a lane", 200, [&](Vec2 p) { return attempt("46-try-lane", "lane", Window::RoadBar, I::Road, 100 + int(RoadKind::Lane), {p - Vec2{45, 0}, p + Vec2{45, 0}}, p, 60, 70, "a narrow lane of 90 m, drawn with its button in the window of the tool Road. That window is open, and \"Lane\" is pressed in it"); });
	find("a road beside a railway", 300, [&](Vec2 p) {
		if (!line(Kind::Track, RoadKind::Street, p - Vec2{150, 0}, p + Vec2{150, 0})) return false;
		for (double off = 4; off < 14; off += 0.5) if (attempt("46-try-beside", "road", Window::RoadBar, I::Road, 100, {p + Vec2{-90, off}, p + Vec2{90, off}}, p + Vec2{0, off}, 40, 60, "a street as close beside a railway as it can be: nothing of the one lies on the other")) { std::printf("      %.1f m from the middle of the track\n", off); return true; }
		w.Do({1, Undo{}}, Threads);
		return false;
	});
	find("a bridge over a highway", 300, [&](Vec2 p) {
		if (!line(Kind::Road, RoadKind::Highway, p - Vec2{150, 0}, p + Vec2{150, 0})) return false;
		for (double far = 90; far < 200; far += 20) if (attempt("46-try-over", "over", Window::RoadBar, I::Bridge, 100, {p - Vec2{0, far}, p + Vec2{0, far}}, p, 35, 120, "a bridge for a road over a highway, made with the tool Bridge: the highway goes on below it, and no crossing was made")) return true;
		w.Do({1, Undo{}}, Threads);
		return false;
	});
	find("an airport", 300, [&](Vec2 p) { return attempt("46-try-airport", "airport", Window::AirBar, I::Airport, 0, {p}, p, 30, 420, "an airport that was just placed with its tool"); });
	find("a dock", 250, [&](Vec2 p) {
		if (w.land.Water(p.x, p.y) != Terrain::NO_WATER) return false;
		for (int i = 0; i < 8; i++) { // To the water, and then along its edge.
			const Vec2 out{Cos(i * 0.785398), Sin(i * 0.785398)};
			for (double s = 10; s < 120; s += 10) if (const Vec2 q = p + out * s; w.land.Water(q.x, q.y) != Terrain::NO_WATER) { if (attempt("46-try-dock", "dock", Window::WaterBar, I::Dock, 0, {q}, q, TurnOf(out * -1), 130, "a dock that was just placed with its tool, half on the land and half over the water")) return true; break; }
		}
		return false;
	});
	/* A whole line whose last piece is too short to begin with: the game stopped there in version 45 (Layer::Crosses in route.cpp). Few places are like that, so the search begins shortly before one. */
	static const std::vector<House> NO_HOUSES;
	bool refused = false;
	for (int n = 355; n < 1000 && !refused; n++) {
		const Vec2 p{(Hash01(n, 1, 48) * 2 - 1) * reach.x, (Hash01(n, 2, 48) * 2 - 1) * reach.y};
		if (!line(Kind::Track, RoadKind::Street, p - Vec2{200, 0}, p + Vec2{200, 0})) continue;
		for (int j = 0; j < 4 && !refused; j++) {
			const double a = 6.28 * Hash01(n, j, 50), far = 200 + 900 * Hash01(n, j, 51);
			const Vec2 from = p + Vec2{Cos(a), Sin(a)} * far, to = p + Vec2{380 * Hash01(n, j, 52) - 190, 0};
			LineWish wish;
			wish.like.kind = Kind::Track; wish.points = {from, to};
			const WholeLine found = FindLine(w.land, *w.Net(), NO_HOUSES, *w.Around(1), wish);
			if (found.plans.size() < 2 || !found.plans.back().line.empty()) continue;
			const Result r = Uses(w, Window::RailBar, I::WholeLine, 0, {from, to});
			if (r.ok || r.message.empty()) continue;
			refused = true;
			std::printf("      %d, %d: %s\n", n, j, r.message.c_str());
			char first[120]; std::snprintf(first, sizeof first, "try 0 %d 0 refused %.2f %.2f %.2f %.2f", int(I::WholeLine), from.x, from.y, to.x, to.y);
			const Vec2 on = (to - from).Unit();
			const double high = (to - from).Length() * 1.5; // In the left part of the picture, as in Connects.
			Shot(save, "46-try-refused", (from + to) * 0.5 - on * high * 0.05 + on.Left() * high * 0.36, TurnOf(on), high, -50, first, "a whole line that can't be built: a red line to its end, and beside the mouse why not. The game goes on");
		}
		if (!refused) w.Do({1, Undo{}}, Threads);
	}
	Check(refused, "tools: a whole line whose last piece is refused");
	Keep(save, w);
}

/** A road that is built onto a crossing with traffic lights, and another such crossing beside it that stays as it is. */
static void Lights()
{
	World w = Begin(6, Climate::Mild, 1990);
	Months(w, 5); // No snow.
	const std::string save = "look-lights";
	const Vec2 reach = w.Map()->Half() - Vec2{600, 600}, next{0, 110}; // The camera looks along y, so the other crossing is behind the first one.
	const auto street = [&](Vec2 a, Vec2 b) { Draft d; d.kind = Kind::Road; d.road = RoadKind::Street; d.ax = Mm(a.x); d.ay = Mm(a.y); d.bx = Mm(b.x); d.by = Mm(b.y); return w.Do({1, Build{d}}, Threads).ok; };
	const auto lights = [&](Vec2 p) { return w.Do({1, BuildRoads{{RoadTool::Rule, Mm(p.x), Mm(p.y), Rule::Lights}}}, Threads).ok; };
	bool good = false;
	for (int k = 0; k < 20000 && !good; k++) {
		const Vec2 p{(Hash01(k, 1, 53) * 2 - 1) * reach.x, (Hash01(k, 2, 53) * 2 - 1) * reach.y}, far{260, 260};
		if (!w.Homes()->Near(p - far, p + far).empty() || !w.Net()->Near(p.x - 260, p.y - 260, p.x + 260, p.y + 260).empty() || w.Trees()->Count(p, 130) > 3) continue;
		double low = 1e9, high = -1e9;
		for (int i = -2; i <= 4; i++) for (int j = -2; j <= 2; j++) { const double z = w.land.Height(p.x + j * 45, p.y + i * 45); low = std::min(low, z); high = std::max(high, z); if (w.land.Water(p.x + j * 45, p.y + i * 45) != Terrain::NO_WATER) high = 1e9; }
		if (high - low > 4) continue;
		if (!street(p - Vec2{0, 90}, p + Vec2{0, 220}) || !street(p, p - Vec2{90, 0}) || !street(p + next, p + next - Vec2{90, 0}) || !lights(p) || !lights(p + next)) continue;
		const Parallel threads = Threads;
		for (int i = 0; i < 400; i++) { w.Step(&threads); w.changed.clear(); } // Every 200 steps the game looks where lights are wanted.
		const std::vector<Vec2> at{p + Vec2{50, 0}, p};
		if (!Happened(w, "lamps3", p) || !Happened(w, "lamps3", p + next)) continue;
		const Result r = Uses(w, rvui::Window::RoadBar, rvui::BarItem::Road, 100, at);
		good = r.ok && Happened(w, "lamps4", p) && Happened(w, "lamps3", p + next);
		if (r.ok) w.Do({1, Undo{}}, Threads);
		if (!good || !Happened(w, "lamps3", p)) { good = false; continue; }
		int number = 0;
		while (rvui::Bars()[size_t(number)].bar != rvui::Window::RoadBar) number++;
		std::string first = "try " + std::to_string(number) + " " + std::to_string(int(rvui::BarItem::Road)) + " 100 built";
		for (const Vec2 q : at) { char t[60]; std::snprintf(t, sizeof t, " %.2f %.2f", q.x, q.y); first += t; }
		const auto both = [&](const std::string &name, const char *what, const std::string &does, const std::string &shows) { if (name.find(wanted) != std::string::npos) Picture(save, what, p, 90, 75, -24, 10, name, does, shows); };
		both("49-lights-1", "lamps3", "clean", "a street with a side street to one side, and traffic lights at each of the three arms. Behind it a second crossing like it");
		both("49-lights-2", "lamps4", first, "the same place after a street was built onto the other side: now four arms, and lights at each of them, at the edge of the asphalt and not in the road or in the air. Those of the crossing behind it stand where they stood");
	}
	Check(good, "lights: a street built onto a crossing with traffic lights");
	Keep(save, w);
}

/** A van takes letters at a stop of the buses. */
static void Mail()
{
	World w = Begin(6, Climate::Mild, 1960);
	std::vector<uint32_t> stops;
	std::vector<Vec2> at;
	const uint32_t yard = Stops(w, Largest(w), 2, 300, stops, at);
	uint16_t model = 0;
	while (model < RoadModels().size() && (RoadModels()[model].load != Cargo::Mail || RoadModels()[model].tram || !OnSale(RoadModels()[model], 1960, 0))) model++;
	uint32_t van = 0;
	const bool runs = yard && stops.size() == 2 && model < RoadModels().size() && Drive(w, yard, Bus(1960), stops) && Drive(w, yard, model, stops, &van);
	Check(runs, "mail: a van with the orders of a bus");
	Months(w, 4); // Until letters wait.
	if (runs) Record("look-mail", "mail", w, 20 * 600, [&] { return w.Roads()->HeadOf(w.Roads()->vehicles.at(van)).XY(); }, 40, 30, -20, "46-mail-van", "a mail van that stands at a bus stop and has taken letters there");
}

/** From the driver's place into a depot and out, through a tunnel, and at the end of a line. The vehicles drive by themselves, so this looks for what happens in the next ten minutes. */
static void Rides(World &w)
{
	constexpr int S = int(1 / World::STEP + 0.5), ALL = 600 * S, EVERY = 10 * S, APART = 7 * S;
	struct Seen { Vec2 p; TrainState state = TrainState::InDepot; bool under = false; };
	struct Shown { int tick; const char *what, *name; bool drives; std::string shows; }; ///< When the picture is taken: 2 seconds after what it waits for.
	const Parallel threads = Threads;
	const auto step = [&](World &world) { world.Step(&threads); world.changed.clear(); };
	std::map<std::pair<bool, uint32_t>, std::vector<Seen>> ways; // A train or not, and its number.
	std::vector<std::shared_ptr<const Frozen>> saves;
	const auto watch = [&] { ways.clear(); saves.clear(); for (int i = 0; i < ALL; i++) {
		if (i % EVERY == 0) saves.push_back(w.Freeze());
		const auto see = [&](bool rail, const auto &all, const auto &list) {
			for (const auto &[id, u] : list) { const Vec3 p = all.HeadOf(u); auto &way = ways[{rail, id}]; way.resize(size_t(i)); way.push_back({p.XY(), u.state, w.land.Height(p.x, p.y) > p.z + 4}); }
		};
		see(true, *w.Rail(), w.Rail()->trains);
		see(false, *w.Roads(), w.Roads()->vehicles);
		step(w);
	} };
	watch();
	/* It counts when each picture comes after the game was saved and opened too, and no other vehicle is there first. */
	const auto good = [&](const std::string &save, uint32_t id, const std::vector<Seen> &way, const std::vector<Shown> &all) {
		const int from = (all[0].tick - 27 * S) / EVERY * EVERY;
		if (all[0].tick < 27 * S || all.back().tick >= int(way.size()) || way[size_t(from)].state == TrainState::InDepot) return false;
		for (size_t i = 1; i < all.size(); i++) if (all[i].tick < all[i - 1].tick + APART) return false;
		const std::vector<uint8_t> bytes = Pack(*saves[size_t(from / EVERY)], {}, 1, Threads);
		std::string why;
		const auto again = Unpack(bytes, Threads, why, {}, w.Map());
		if (!again) return false;
		int tick = from;
		for (const Shown &a : all) {
			const Vec2 p = way[size_t(a.tick - 2 * S)].p;
			while (tick < a.tick && !Happened(*again, a.what, p)) { step(*again); tick++; }
			if (tick >= a.tick || (way[size_t(tick)].p - p).Length() > 13) return false;
			for (const int end = tick + 2 * S; tick < end; tick++) step(*again);
		}
		dates[save] = TextOf(again->Money()->Today());
		Write(save, bytes);
		tick = from;
		for (const Shown &a : all) {
			const Vec2 p = way[size_t(a.tick - 2 * S)].p;
			Picture(save, a.what, p, a.drives ? 0 : 150, 60, -15, (a.tick - tick) / S + 30, a.name, (a.drives ? "drive " : "follow ") + std::to_string(id), a.shows);
			tick = a.tick;
		}
		return true;
	};
	const auto find = [&](const char *save, std::initializer_list<bool> rails, auto &&pictures) { // True: a train. The first kind that does it is taken.
		if (!wanted.empty() && std::string(save).find(wanted) == std::string::npos && wanted.find(save) == std::string::npos) return;
		for (const bool rail : rails) for (const auto &[who, way] : ways) if (who.first == rail) for (int i = 1; i < int(way.size()); i++) if (const std::vector<Shown> all = pictures(way, i); !all.empty() && good(save, who.second, way, all)) return;
		Check(false, std::string(save) + ": somebody rides there");
	};
	const auto until = [](const std::vector<Seen> &way, int i, auto &&ends) { while (i < int(way.size()) && !ends(way[size_t(i)])) i++; return i; };
	const auto began = [](const std::vector<Seen> &way, int i, TrainState state) { return way[size_t(i)].state == state && way[size_t(i - 1)].state != state; };
	find("48-ride-tunnel", {true, false}, [&](const auto &way, int i) -> std::vector<Shown> {
		if (!way[size_t(i)].under || way[size_t(i - 1)].under) return {};
		const int out = until(way, i, [](const Seen &s) { return !s.under; });
		return {{i - S, "passes", "48-ride-tunnel-in", true, "the mouth of a tunnel right in front of a train, bus or truck. The way goes into it, and the hill is not in the cab"},
			{(i + out) / 2, "passes", "48-ride-tunnel-inside", true, "in the tunnel: dark outside, with the walls around the way. The dashboard can be read, and nothing of the land above shows through"},
			{out + S, "passes", "48-ride-tunnel-out", true, "out of the tunnel again: the land is as bright as before it, not white and not dark"}};
	});
	const auto depot = [&](const char *const *names) { return [&, names](const auto &way, int i) -> std::vector<Shown> {
		if (!began(way, i, TrainState::InDepot)) return {};
		const int leaves = until(way, i, [](const Seen &s) { return s.state != TrainState::InDepot; }), out = until(way, leaves, [&](const Seen &s) { return (s.p - way[size_t(i)].p).Length() > 30; }) + 2 * S;
		int near = i;
		while (near > 0 && (way[size_t(near)].p - way[size_t(i)].p).Length() < 35) near--;
		return {{near, "passes", names[0], true, "on the way into its depot, with the open door in front"},
			{i + 2 * S, "inside", names[1], true, "the depot from outside while the vehicle stands in it. The camera is not in a wall, and no cab hangs in the air"},
			{out, "passes", names[2], true, "in the driver's place again, on the way out of the depot, and looking ahead"}};
	}; };
	static const char *const ROAD[] = {"48-ride-depot-in", "48-ride-depot-inside", "48-ride-depot-out"}, *const RAIL[] = {"48-ride-shed-in", "48-ride-shed-inside", "48-ride-shed-out"};
	find("48-ride-depot", {false}, depot(ROAD));
	find("48-ride-end", {true}, [&](const auto &way, int i) -> std::vector<Shown> {
		if (!began(way, i, TrainState::Turning)) return {};
		int stood = i;
		while (stood > 0 && (way[size_t(stood)].p - way[size_t(i - 1)].p).Length() < 30) stood--;
		const int turned = until(way, i, [](const Seen &s) { return s.state != TrainState::Turning; }), goes = until(way, turned, [&](const Seen &s) { return turned < int(way.size()) && (s.p - way[size_t(turned)].p).Length() > 15; }) + 2 * S;
		return {{stood - 8 * S, "passes", "48-ride-end-before", true, "an engine that comes to the end of its line"},
			{stood, "passes", "48-ride-end-before-outside", false, "the same train from outside: its front with the white lamps is at the end that goes ahead"},
			{goes, "passes", "48-ride-end-after-outside", false, "the same train after it turned round: again the front or cab with the white lamps is at the end that goes ahead, and the red ones are behind"},
			{goes + 8 * S, "passes", "48-ride-end-after", true, "in the driver's place at the other end, looking where the train goes now and not at its own cars"}};
	});
	/* Trains seldom go into a depot by themselves, so all are sent there, and then they go on. */
	std::vector<std::pair<uint8_t, uint32_t>> trains;
	for (const auto &[id, u] : w.Rail()->trains) if (u.Moves()) trains.push_back({u.company, id});
	for (const auto &[company, id] : trains) w.Do({company, TrainCommand{SendToDepot{id, false}}}, Threads);
	watch();
	find("48-ride-shed", {true}, depot(RAIL));
}

/** From the driver's place, with the head as far to both sides as it goes, and down. */
static void LookBack(const std::string &save, const std::string &name, Vec2 p, uint32_t id)
{
	const std::string drive = "drive " + std::to_string(id) + " 0 ", shows = ". Nothing of the own vehicle hangs in pieces, and no wall of it is missing";
	Shot(save, name + "-right", p, 0, 60, -20, drive + "200 0", "the driver looks to the right, as far as it goes: a little further than straight to the side" + shows);
	Shot(save, name + "-left", p, 0, 60, -20, drive + "-200 0", "the same to the left" + shows);
	Shot(save, name + "-down", p, 0, 60, -20, drive + "40 -60", "the driver looks at the floor beside the seat: a whole floor, without the land or the way below it");
}

/** The open bus of 1926, which has no wall behind its driver. */
static void OldBus()
{
	World w = Begin(6, Climate::Mild, 1926);
	std::vector<uint32_t> stops;
	std::vector<Vec2> at;
	const uint32_t yard = Stops(w, Largest(w), 2, 300, stops, at);
	uint32_t bus = 0;
	const bool runs = yard && stops.size() == 2 && Drive(w, yard, Bus(1926), stops, &bus);
	Check(runs, "looking back: a bus of 1926");
	if (!runs) return;
	const Parallel threads = Threads;
	int tick = 0;
	const auto full = [&] { const auto &u = w.Roads()->vehicles.at(bus); int64_t n = 0; for (const Hold &h : u.holds) n += h.load.Amount(); return n > 0 && u.speed > 3; };
	for (; tick < 20 * 1800 && !full(); tick++) { w.Step(&threads); w.changed.clear(); }
	Check(full(), "looking back: somebody is on board", tick * World::STEP);
	const Vec2 p = w.Roads()->HeadOf(w.Roads()->vehicles.at(bus)).XY();
	Shot("look-back", "49-back-open-ahead", p, 0, 60, -20, "drive " + std::to_string(bus), "from the driver's place of an open bus with people on board: none of them is before the eyes");
	LookBack("look-back", "49-back-open", p, bus);
	Keep("look-back", w);
}

/** From the driver's place, of the vehicles of the rivals after three years. */
static void Drivers()
{
	MapChoices c;
	c.seed = 3; c.width = c.depth = 8; c.first_year = 1960;
	NewGame g;
	g.map = MapPlan::Make(c, Threads);
	g.settings[Setting::FirstYear] = 1960; g.settings[Setting::Rivals] = 7; g.settings[Setting::RivalMonths] = 1; g.settings[Setting::RivalSkill] = 2; g.settings[Setting::Unlimited] = 1;
	World w(g, Threads);
	Months(w, 36);
	/* One that drives fast: it stands in no depot and at no stop. */
	const auto drive = [&](const auto &list, const char *name, const char *shows, auto &&is, const char *rain = nullptr) {
		uint32_t id = 0;
		double most = 2;
		for (const auto &[i, u] : list) if (u.speed > most && is(u)) { most = u.speed; id = i; }
		Check(id, std::string("drivers: ") + name);
		if (id) Shot("look-drivers", name, Largest(w).Centre(), 0, 60, -20, "drive " + std::to_string(id), std::string("from the driver's place of ") + shows + ". One looks over its own front, in the colour of its company. The cab is neither black nor glaring, nothing of it trembles, and the bar at the top shows name, speed and load");
		if (id && rain) Shot("look-drivers", rain, Largest(w).Centre(), 0, 60, -20, "drive " + std::to_string(id) + " 4", std::string("the same place in ") + shows + ", in the rain: two wipers move over the glass, both the same way, and rest below it between two strokes at the most for a moment. The rain falls outside and not in the cab");
	};
	const auto any = [](const auto &) { return true; };
	const auto people = [](const auto &u) { return RoadModels()[u.model].load == Cargo::People; };
	drive(w.Roads()->vehicles, "47-driver-bus", "a bus", people, "48-driver-rain");
	drive(w.Roads()->vehicles, "47-driver-truck", "a truck", [&](const auto &u) { return !people(u); });
	drive(w.Rail()->trains, "47-driver-train", "an engine", any);
	/* The same engine again, stopped before a mast: four pictures, NAME-seat-lit, -seat-unlit, -outside-lit and -outside-unlit, and then the usual one. */
	uint32_t engine = 0;
	double fast = 2;
	for (const auto &[i, u] : w.Rail()->trains) if (u.speed > fast) { fast = u.speed; engine = i; }
	if (engine) Shot("look-drivers", "49-mast-train", Largest(w).Centre(), 145, 26, -14, "mast " + std::to_string(engine), "an engine from outside, stopped before a mast. Beside it four more: -seat-lit and -seat-unlit from its driver's place, with thin shadows of the arm of the mast over the bonnet in both, and -outside-lit and -outside-unlit. Each two are from the same place, and nothing floats in the second one");
	drive(w.Fleet()->ships, "47-driver-ship", "a ship, from its bridge", any);
	drive(w.Air()->planes, "47-driver-plane", "an aircraft", any);
	const auto back = [&](const auto &list, const std::string &name, auto &&is) {
		uint32_t id = 0;
		double most = 2;
		for (const auto &[i, u] : list) if (u.speed > most && is(u)) { most = u.speed; id = i; }
		Check(id, name);
		if (id) LookBack("look-drivers", "49-back-" + name, Largest(w).Centre(), id);
	};
	back(w.Roads()->vehicles, "bus", people); back(w.Rail()->trains, "train", any); back(w.Fleet()->ships, "ship", any); back(w.Air()->planes, "plane", any);
	Keep("look-drivers", w);
	if (wanted.empty() || wanted.find("48-ride") != std::string::npos || std::string("48-ride-").find(wanted) != std::string::npos) Rides(w);
}

/** The window with the colours of the company, and a bus and a mail van near each other that wear them. */
static void Paints()
{
	World w = Begin(6, Climate::Mild, 1960);
	std::vector<uint32_t> stops;
	std::vector<Vec2> at;
	const uint32_t yard = Stops(w, Largest(w), 2, 300, stops, at);
	uint16_t truck = 0;
	while (truck < RoadModels().size() && (RoadModels()[truck].load != Cargo::Mail || RoadModels()[truck].tram || !OnSale(RoadModels()[truck], 1960, 0))) truck++;
	uint32_t one = 0, other = 0;
	const bool runs = yard && stops.size() == 2 && truck < RoadModels().size() && Drive(w, yard, Bus(1960), stops, &one) && Drive(w, yard, truck, stops, &other);
	Check(runs, "colours: a bus and a mail van");
	if (!runs) return;
	const Parallel threads = Threads;
	const auto place = [&](uint32_t id) { return w.Roads()->HeadOf(w.Roads()->vehicles.at(id)).XY(); };
	const auto moves = [&](uint32_t id) { return w.Roads()->vehicles.at(id).speed > 1; };
	int tick = 0;
	for (; tick < 20 * 900 && !(moves(one) && moves(other) && (place(one) - place(other)).Length() < 40); tick++) { w.Step(&threads); w.changed.clear(); }
	Check(tick < 20 * 900, "colours: they are near each other", tick * World::STEP);
	const Vec2 p = (place(one) + place(other)) * .5;
	const auto shot = [&](const char *name, Paint paint, const char *shows) {
		Check(w.Do({1, EconomyCommand{paint}}, Threads).ok, std::string(name) + ": painted");
		const std::string save = std::string("look-") + name;
		Shot(save, name, p, 40, 45, -45, Open(Window::Company, 1, 0, int(rvui::CompanyTab::Colours)), shows);
		Keep(save, w);
	};
	const std::array<uint8_t, 2> was = w.Money()->companies.at(1).colours;
	const uint8_t first = uint8_t((was[0] + 5) % COLOURS), second = uint8_t((was[1] + 7) % COLOURS);
	Paint all, buses;
	all.first = first; all.second = was[1]; all.kind = Livery::COUNT;
	shot("48-colours-all", all, "another first colour for the whole company: the bus and the mail van wear it, and the first row of the window shows it");
	buses.first = uint8_t((first + 4) % COLOURS); buses.second = was[1]; buses.kind = Livery::Bus;
	shot("48-colours-bus", buses, "another colour for buses alone: only the bus has changed, and the mail van has the colour of the company");
	all.second = second;
	shot("48-colours-second", all, "another second colour for the company: the mail van shows it in its stripes or details, and the bus keeps both of its own");
}

/** What the add-on Toy box brings: a station, a track, a bridge and a tower. It must be the last one, because the add-on stays for the whole program. */
static void ToyBox()
{
	std::ifstream in(TOYS, std::ios::binary);
	const std::string text((std::istreambuf_iterator<char>(in)), {});
	std::vector<AddOnProblem> wrong;
	Check(UseAddOns({{text, {}}}, wrong), "box: the add-on");
	{
		World w = Begin(6, Climate::Mild, 1960);
		const std::string save = "look-toy-box";
		const auto number = [&](Good good, const char *key) { return Goods().Find(good, std::string("toy-box:") + key); };
		const int rail = number(Good::Track, "painted-track"), bridge = number(Good::Bridge, "block-bridge"), style = number(Good::Station, "block-station"), tower = number(Good::Object, "block-tower");
		Check(rail > 0 && bridge > 0 && style > 0 && tower > 0, "box: its things", rail);
		const Vec2 reach = w.Map()->Half() - Vec2{500, 500};
		bool stands = false, spans = false, marks = false;
		for (int k = 0; k < 20000 && !(stands && marks); k++) {
			const Vec2 p{(Hash01(k, 1, 3) * 2 - 1) * reach.x, (Hash01(k, 1, 4) * 2 - 1) * reach.y};
			if (!stands) {
				StationDraft d;
				d.style = StationStyle(style); d.ax = Mm(p.x); d.ay = Mm(p.y); d.bx = Mm(p.x + 120); d.by = Mm(p.y); d.join = JOIN_NONE;
				Draft track; track.kind = Kind::Track; track.rail = Rail(rail); track.ax = Mm(p.x - 60); track.bx = Mm(p.x + 180); track.ay = track.by = Mm(p.y);
				if (!w.Do({1, Build{track}}, Threads).ok) continue;
				d.along = true;
				if (!w.Do({1, BuildStation{d}}, Threads).ok) { w.Do({1, Undo{}}, Threads); continue; }
				stands = true;
				Shot(save, "37-box-station", p + Vec2{60, 0}, 60, 90, -24, "clean", "the station of the add-on Toy box: a building of coloured blocks beside its platform, the right way round");
				Shot(save, "37-box-track", p + Vec2{-30, 0}, 50, 16, -20, "clean", "the painted track of the add-on: its own sleepers, all the way, without a gap");
			} else if (w.Do({1, PutMark{LandmarkKind(tower), Mm(p.x), Mm(p.y), 0}}, Threads).ok) {
				marks = true;
				Shot(save, "37-box-tower", p, 40, 45, -16, "clean", "a tower of blocks from the add-on, on the ground and not in it");
			}
		}
		for (const River &river : w.Map()->Rivers()) for (size_t i = 1; i + 1 < river.points.size() && !spans; i++) {
			const Vec2 p = river.points[i].p.XY(), along = (river.points[i + 1].p.XY() - river.points[i - 1].p.XY()).Unit();
			const Vec2 a = p + along.Left() * 90, b = p - along.Left() * 90;
			Draft d; d.kind = Kind::Track; d.rail = Rail(rail); d.bridge = BridgeKind(bridge); d.steady = true; d.a_up = d.b_up = 6000;
			d.ax = Mm(a.x); d.ay = Mm(a.y); d.bx = Mm(b.x); d.by = Mm(b.y);
			if (river.points[i].lake || !w.Do({1, Build{d}}, Threads).ok) continue;
			spans = true;
			Shot(save, "37-box-bridge", p, TurnOf(along) + 25, 75, -14, "clean", "the bridge of the add-on: blocks from one bank to the other, with pillars below, and the track on top of it");
		}
		/* Its bus, from the driver's place. */
		std::vector<uint32_t> stops;
		std::vector<Vec2> at;
		const uint32_t yard = Stops(w, Largest(w), 2, 300, stops, at);
		uint32_t bus = 0;
		Check(yard && stops.size() == 2 && Drive(w, yard, Bus(1960), stops, &bus) && std::string(RoadModels()[Bus(1960)].name) == "Ladybird", "box: its bus");
		for (int i = 0; i < 4000 && w.Roads()->vehicles.at(bus).speed < 8; i++) w.Step();
		Shot(save, "48-box-driver", Largest(w).Centre(), 0, 60, -20, "drive " + std::to_string(bus), "from the driver's place of the bus of the add-on: a cab like that of the game's own bus, close behind the front, and nothing of the add-on's model in the picture. The other buses still have their model of blocks");
		Check(stands && spans && marks, "box: a station, a bridge and a tower", stands + 2 * spans + 4 * marks);
		Keep(save, w);
	}
	UseAddOns({}, wrong);
}

/** The coast beyond the edge, of the largest map and of a small one. */
static void Coast(int size)
{
	const World w = Begin(6, Climate::Mild, 1960, size);
	const Vec2 half = w.Map()->Half();
	const std::string name = size > 8 ? "large" : "small", save = "look-edge-" + name;
	const char *const shows = ": the land goes on beyond the edge of the map and ends in a coast. No straight line, no stripes, no hole between pieces of land";
	Shot(save, "39-edge-" + name + "-low", {half.x, 0}, 0, 2500, -14, "clean", "from the edge of a map of " + std::to_string(size) + " km towards the outside" + shows);
	Shot(save, "39-edge-" + name + "-corner", half, 45, 9000, -30, "clean", "over a corner" + std::string(shows));
	/* The largest map is wider than the picture, also from as far as one can go. So the camera stands over its edge. */
	Shot(save, "39-edge-" + name + "-all", {size > 8 ? half.x : 0, 0}, size > 8 ? 0 : -90, 32000, size > 8 ? -40 : -55, "clean", (size > 8 ? "over the edge of the map from as far as one can go" : "the whole land from as far as one can go") + std::string(shows));
	Keep(save, w);
}

/** A large airport beside a town, and a beach from a low height. Nothing stands between them and the camera. */
static void Free()
{
	World w = Begin(6, Climate::Mild, 1960);
	const Vec2 reach = w.land.Reach();
	const auto clear = [&](Vec2 p, double far) { return w.Homes()->Near(p - Vec2{far, far}, p + Vec2{far, far}).empty(); };
	/* Along the coast, with the sea on the left. */
	Vec2 beach, along;
	double best = 0;
	for (int k = 0; k < 60000; k++) {
		const Vec2 p{(Hash01(k, 1, 7) * 2 - 1) * (reach.x - 400), (Hash01(k, 2, 7) * 2 - 1) * (reach.y - 400)};
		const double z = w.land.Height(p.x, p.y);
		if (z < 0.3 || z > 2.5) continue;
		const double turn = 6.28 * Hash01(k, 3, 7);
		const Vec2 way{Cos(turn), Sin(turn)};
		double sand = 0;
		for (int i = -4; i <= 8; i++) {
			const Vec2 q = p + way * (i * 25.0), sea = q + way.Left() * 60;
			const double h = w.land.Height(q.x, q.y);
			if (h < 0.2 || h > 4 || w.land.Height(sea.x, sea.y) > -0.3) { sand = 0; break; }
			sand += w.land.CoverAt(q.x, q.y, h).sand;
		}
		if (sand > best && clear(p - way * 60, 120)) { best = sand; beach = p; along = way; }
	}
	Check(best > 0, "free: a beach", best);
	Shot("look-free", "39-beach-low", beach, TurnOf(along), 70, -9, "clean", "low over a beach, with the sea on the left: sand, foam and stones, and no wall or house before the camera");
	/* From the edge or a bay of the map towards the open sea: the way with the least land before it. */
	Vec2 sea, out;
	int least = 1000;
	const auto &map = *w.Map();
	for (int k = 0; k < 60000 && least; k++) {
		const Vec2 p{(Hash01(k, 4, 7) * 2 - 1) * (reach.x - 50), (Hash01(k, 5, 7) * 2 - 1) * (reach.y - 50)};
		const double turn = 6.28 * Hash01(k, 6, 7);
		if (map.Outland(p.x, p.y) > -0.5) continue;
		int land = 0;
		for (int side = -1; side <= 1 && land < least; side++) for (double far = -400; far < 20000; far += 200) land += map.Outland(p.x + Cos(turn + side * 0.1) * far, p.y + Sin(turn + side * 0.1) * far) > 0;
		if (land < least) { least = land; sea = p; out = {Cos(turn), Sin(turn)}; }
	}
	Check(least < 20, "free: a view over the sea", least);
	Shot("look-free", "40-sea-low", sea, TurnOf(out), 400, -5, "clean", "low over the sea towards the horizon: water up to the sky, without a dark blue band, a line or an edge where the sea ends");
	const Vec2 town = Largest(w).Centre();
	Shot("look-free", "40-mist", town, -60, 900, -12, "mist", "a town and the land behind it in thick mist: far things turn pale like the sky, not dark blue and not glaring white");
	StationDraft d;
	d.kind = StopKind::Air; d.bays = 3; d.join = JOIN_NONE; d.has_dir = true; d.ax = Mm(town.x + 900); d.ay = d.dy = Mm(town.y); d.dx = Mm(town.x + 1000);
	const StationSpot spot = NearestStation(w.Here(), w.Stops()->Plan(), 1, d, {-reach.x, -reach.y, reach.x, reach.y}, w.Around(1).get());
	const bool built = spot.found && w.Do({1, BuildStation{spot.draft}}, Threads).ok;
	Check(built, "free: a large airport", spot.moved);
	if (built) Shot("look-free", "39-airport", {spot.draft.ax / 1000.0, spot.draft.ay / 1000.0}, TurnOf({double(spot.draft.dx - spot.draft.ax), double(spot.draft.dy - spot.draft.ay)}) - 100, 330, -24, "clean", "a City airport from about 300 m, nothing before it: runway, stands, halls and tower lie level, and the land around comes up to them without a gap");
	Keep("look-free", w);
}

/** Stations of each time with squares of each size, and the bank of a river. */
static void StationsOfTimes()
{
	World w = Begin(21, Climate::Mild, 2015);
	const std::string save = "look-stations", close = ". The doors reach the ground, and no grass or land comes through the paving";
	const struct { const char *name; int year, square, paved, renewed; std::string shows; } all[] = {
		{"44-square-1", 1900, 1, 1900, 0, "a small square before an old station: small stones, a bench or two and a lamp" + close},
		{"44-square-2", 1970, 2, 1970, 0, "a square of middle size from 1970: large slabs in two tones, rows of trees and a clock" + close},
		{"44-square-3", 2012, 3, 2014, 0, "the largest square, from 2014: long strips, hills of grass with a rim to sit on, tables, water jets and stands for bicycles" + close},
		{"44-station-1900", 1900, 1, 1900, 0, "a station of 1900: walls of brick or stone and a steep roof"},
		{"44-station-1970", 1970, 1, 1970, 0, "a station of 1970: a plain building of its time, not the one of 1900"},
		{"44-station-1998", 1998, 1, 1998, 0, "a station of 1998: much glass, not the one of 1970"},
		{"44-station-2012", 2012, 1, 2012, 0, "a station of 2012: a roof like a wave. It stands on its pillars, and nothing hangs in the air"},
		{"44-renewed-part", 1900, 2, 2014, 2014, "a station of 1900 that was modernised: the old building is still there, with a new part below a roof like a wave in place of its lower wing. No gap between them, and both stand on the ground"},
		{"44-renewed-whole", 1900, 2, 2014, 2014, "a station of 1900 that was modernised: nothing of the old building is left, all of it is new"}};
	const Vec2 reach = w.Map()->Half() - Vec2{500, 500};
	int k = 0;
	std::vector<Vec2> taken;
	for (const auto &one : all) {
		if (std::string(one.name).find(wanted) == std::string::npos) continue;
		bool found = false;
		for (; k < 20000 && !found; k++) {
			const Vec2 p{(Hash01(k, 1, 11) * 2 - 1) * reach.x, (Hash01(k, 2, 11) * 2 - 1) * reach.y}, far{130, 130};
			if (w.land.Water(p.x, p.y) != Terrain::NO_WATER || !w.Homes()->Near(p - far, p + far).empty() || !w.Net()->Near(p.x - 130, p.y - 130, p.x + 130, p.y + 130).empty() || w.Trees()->Count(p, 100) > 12) continue;
			if (std::any_of(taken.begin(), taken.end(), [&](Vec2 q) { return (q - p).Length() < 400; })) continue;
			const double a = 6.28 * Hash01(k, 3, 11);
			const Vec2 way = Vec2{Cos(a), Sin(a)} * 70;
			StationDraft d;
			d.ax = Mm((p - way).x); d.ay = Mm((p - way).y); d.bx = Mm((p + way).x); d.by = Mm((p + way).y); d.join = JOIN_NONE; d.style = StationStyle::Town;
			const Result r = w.Do({1, BuildStation{d}}, Threads);
			if (!r.ok) continue;
			for (auto &[id, old] : w.Stops()->Plan()->slabs) if (old.station == r.id && old.hall >= 0) {
				if (TestVehicles::Room(w, old) < one.square || (one.renewed && art::KeepsOldStation(id) != (one.name == std::string("44-renewed-part")))) break;
				Slab now = old;
				now.year = one.year; now.square = uint8_t(one.square); now.square_year = one.paved; now.renewed = one.renewed;
				TestVehicles::Set(w, now);
				found = true;
				taken.push_back(p);
				const Vec2 front = now.HallFront();
				Shot(save, one.name, now.HallAt().XY() + front * (one.square > 1 ? 14 : 6), TurnOf(front * -1) + 28, one.square > 1 ? 74 : 46, -26, "hour 11", one.shows);
				break;
			}
			if (!found) w.Do({1, Undo{}}, Threads);
		}
		Check(found, std::string("stations: a place for ") + one.name);
	}
	/* A river with many trees beside it, seen along its left bank from over the water. */
	int most = 0;
	Vec2 bank, along;
	for (const River &one : w.Map()->Rivers()) for (size_t i = 6; i + 6 < one.points.size(); i++) {
		const RiverPoint &p = one.points[i];
		const Vec2 way = one.points[i + 1].p.XY() - one.points[i - 1].p.XY(), far{150, 150};
		if (p.lake || p.width < 10 || p.width > 60 || way.Length() < 1) continue;
		const Vec2 at = p.p.XY() + way.Unit().Left() * (p.width / 2);
		const int trees = w.Trees()->Count(at, 60);
		if (trees <= most || !w.Map()->Inside(at.x, at.y, 400) || !w.Homes()->Near(at - far, at + far).empty() || !w.Net()->Near(at.x - 150, at.y - 150, at.x + 150, at.y + 150).empty()) continue;
		most = trees; bank = at; along = way.Unit();
	}
	Check(most > 10, "stations: a river with trees", most);
	Shot(save, "44-river", bank, TurnOf(along) + 20, 60, -17, "hour 11", "the bank of a river: behind the strip of reeds and stones groups of bushes, ferns and tall grass, and trees. Nothing grows in the water or floats over it");
	Keep(save, w);
}

/** Streets in the way of their region. In the south the ground below a town decides between desert and rainforest. */
static void Regions(Climate climate)
{
	World w = Begin(6, climate, 2010);
	const bool south = climate == Climate::South;
	const std::string save = south ? "look-region-south" : "look-region-north";
	const auto street = [&](TownLay lay, bool lane) {
		size_t most = 0;
		Vec2 at, way;
		for (auto &[id, t] : w.Cities()->list) if (t.lay == lay) for (uint32_t k : w.Net()->Near(t.Centre().x - t.Radius(), t.Centre().y - t.Radius(), t.Centre().x + t.Radius(), t.Centre().y + t.Radius())) {
			const Edge &e = *w.Net()->GetEdge(k);
			if (e.kind != Kind::Road || e.owner || !SpecOf(e.road).Paved() || (e.road == RoadKind::Lane) != lane || e.Length() < (lane ? 45 : 70)) continue;
			const Vec2 p = e.path.At(e.Length() / 2), d = e.path.Direction(e.Length() / 2);
			if (d.Dot(e.path.Direction(5)) < 0.98 || d.Dot(e.path.Direction(e.Length() - 5)) < 0.98) continue; // Straight, so that no house stands before the camera.
			if (const size_t n = w.Homes()->Near(p - Vec2{45, 45}, p + Vec2{45, 45}).size(); n > most) { most = n; at = p; way = d; }
		}
		return std::tuple(most, at, way);
	};
	const std::string clean = ". Roofs and walls meet, nothing flickers, and no house stands on the pavement";
	const auto shoot = [&](TownLay lay, bool lane, const std::string &name, const std::string &shows) {
		const auto [most, at, way] = street(lay, lane);
		Check(most > 3, "regions: " + name, double(most));
		Shot(save, name, at, TurnOf(way) + 4, lane ? 34 : 50, -22, "hour 11", shows + clean);
	};
	if (south) {
		shoot(TownLay::Desert, false, "44-street-desert", "a street in the desert: closed rows at the pavement, flat roofs, thick pale walls, screens before windows, old and new ones beside each other");
		shoot(TownLay::Rainforest, false, "44-street-rainforest", "a street in the rainforest: loose houses with a porch, wide roofs, some on stilts, old and new ones beside each other");
		shoot(TownLay::Desert, true, "45-lane", "a narrow lane in the desert, 8 m from wall to wall, with people on its narrow pavements and no trees or lamps");
	} else shoot(TownLay::Cold, false, "44-street-north", "a street in the cold world: loose houses of wood in yards, steep roofs, old and new ones beside each other");
	Keep(save, w);
}

/** Depots and a large airport of a region: in the desert and the rainforest of the south, and in the cold world. */
static void Ports(Climate climate)
{
	World w = Begin(7, climate, 2010);
	const std::string save = climate == Climate::South ? "look-ports-south" : "look-ports-north";
	const Vec2 reach = w.Map()->Half() - Vec2{400, 400};
	for (const char *word : climate == Climate::South ? std::vector<const char *>{"desert", "rainforest"} : std::vector<const char *>{"north"}) {
		const bool dry = word[0] == 'd';
		int k = 0;
		/* The next place of this kind of land, as the game tells them apart. The game asks this again where the building stands. */
		const auto here = [&](Vec2 p) { const Cover c = w.land.CoverAt(p.x, p.y, w.land.Height(p.x, p.y)); return climate != Climate::South || (c.jungle <= c.desert) == dry; };
		const auto place = [&] {
			for (;; k++) {
				const Vec2 p{(Hash01(k, 3, 9) * 2 - 1) * reach.x, (Hash01(k, 4, 9) * 2 - 1) * reach.y};
				if (!here(p) || !here(p + Vec2{140, 0})) continue;
				k++;
				return p;
			}
		};
		const std::string own = std::string(", in the look of its region (") + word + "): ";
		bool rail = false, road = false, air = false;
		for (int i = 0; i < 4000 && !rail; i++) {
			const Vec2 p = place();
			const Result track = w.Do(Line(Kind::Track, p, p + Vec2{140, 0}), Threads);
			if (!track.ok) continue;
			RailDraft d; d.tool = RailTool::Depot; d.ax = d.bx = Mm(track.end.x > p.x ? track.end.x : p.x); d.ay = d.by = Mm(p.y);
			if (!w.Do({1, BuildRails{d}}, Threads).ok) continue;
			const Depot &made = w.Rail()->Map()->rails->depots.rbegin()->second;
			if (!here(made.p.XY())) continue;
			rail = true;
			Shot(save, std::string("48-depot-rail-") + word, made.p.XY() + made.in * 12, TurnOf(made.in) + 40, 60, -18, "hour 11", "a depot for trains" + own + "its own walls and roof, no gap between them, and the track goes in through the gate");
		}
		for (int i = 0; i < 4000 && !road; i++) {
			const Vec2 p = place();
			if (!w.Do(Line(Kind::Road, p, p + Vec2{140, 0}), Threads).ok) continue;
			const uint32_t id = Shed(w, p + Vec2{70, 8});
			if (!id) continue;
			const Yard &made = w.Roads()->Map()->streets->yards.at(id);
			if (!here(made.p.XY())) continue;
			road = true;
			Shot(save, std::string("48-depot-road-") + word, made.p.XY() + made.in * 10, TurnOf(made.in) + 40, 48, -18, "hour 11", "a depot for buses and trucks" + own + "its own walls and roof, and its gate at the road");
		}
		for (int i = 0; i < 20000 && !air; i++) {
			const Vec2 p = place();
			const double turn = Hash01(i, 5, 9) * 6.28;
			StationDraft d;
			d.kind = StopKind::Air; d.bays = 4; d.ax = Mm(p.x); d.ay = Mm(p.y); d.dx = Mm(p.x + Cos(turn) * 100); d.dy = Mm(p.y + Sin(turn) * 100); d.has_dir = true; d.join = JOIN_NONE;
			const Result built = w.Do({1, BuildStation{d}}, Threads);
			if (!built.ok) continue;
			for (auto &[id, slab] : w.Stops()->Plan()->slabs) if (slab.station == built.id) {
				const Vec2 middle = slab.At(slab.Length() / 2).XY();
				air = true;
				Shot(save, std::string("48-airport-") + word, middle, TurnOf(slab.Direction(slab.Length() / 2).Left()) + 30, 420, -24, "hour 11", "an international airport" + own + "its own hangars and hall, nothing of another region between them, and nothing on the runway");
				break;
			}
		}
		Check(rail, std::string("ports: a rail depot, ") + word);
		Check(road, std::string("ports: a road depot, ") + word);
		Check(air, std::string("ports: an international airport, ") + word);
	}
	Keep(save, w);
}

/** An open meadow with a pasture that was mown. The place belongs to this map: found with Game/Check/far, which draws the same land. Another seed or size needs another place. */
static void Meadow()
{
	MapChoices c;
	c.seed = 7; c.width = c.depth = 16; c.first_year = 1960;
	NewGame g;
	g.map = MapPlan::Make(c, Threads);
	g.settings[Setting::FirstYear] = 1960; g.settings[Setting::Rivals] = 0; g.settings[Setting::Disasters] = 0;
	const World w(g, Threads);
	Shot("look-meadow", "48-meadow-150", {700, 970}, 90, 283, -32, "clean", "a meadow from 150 m: a mown pasture in the middle with lighter and darker lanes, patches and tufts around it, no green sheet, and no pattern that repeats");
	Shot("look-meadow", "48-meadow-400", {780, 950}, 90, 650, -38, "clean", "the same meadow from 400 m: soft patches as large as a house or a field, the lanes of the mown pasture, and a river behind it. Nothing like the spots of an army tent");
	Keep("look-meadow", w);
}

/** A cart from close by, and none drawn is a failure. There is one cart for about two hundred people in 1925, so a picture of any street mostly shows none: this one waits where one comes by. */
static void Carts()
{
	World w = Begin(6, Climate::Mild, 1925);
	const TownData &home = Largest(w);
	const Parallel threads = Threads;
	constexpr double NEAR = 35;
	const auto step = [&] { w.Step(&threads); w.changed.clear(); };
	const auto near = [&](Vec2 p) { for (auto &[id, c] : w.Roads()->cars) if (c.Cart()) if (Vec3 q; w.Roads()->Point(c, 0, q) && (q.XY() - p).Length() < NEAR) return true; return false; };
	/* The picture goes to where the cart is by then, so along the whole piece of street the camera must look past the houses, and not from within one. */
	constexpr double FAR = 22, SLOPE = -32, SIDE = 8;
	const auto free = [&](const Edge &e, double s, double turn) {
		const Vec2 back = Vec2{Cos(turn / DEGREES), Sin(turn / DEGREES)} * (FAR * Cos(SLOPE / DEGREES));
		const auto all = w.Homes()->Near(e.path.At(s) - Vec2{100, 100}, e.path.At(s) + Vec2{100, 100});
		for (double k = -NEAR; k <= NEAR; k += 5) for (int j = 0; j <= 6; j++) {
			const Vec2 eye = e.path.At(s + k) - back * (j / 6.0);
			for (const BuildingPtr &b : all) { const Vec2 d = eye - b->p.XY(), front = b->Front(); if (std::abs(d.Dot(front)) < b->depth / 2 + 1.5 && std::abs(d.Dot(front.Left())) < b->width / 2 + 1.5) return false; }
		}
		return true;
	};
	/* One that trots in the middle of a straight street. */
	double turn = 0;
	Vec2 at;
	bool found = false;
	int tick = 0;
	for (; tick < 20 * 600 && !found; tick++) {
		step();
		for (auto &[id, c] : w.Roads()->cars) {
			Vec3 q;
			if (!c.Cart() || c.speed < 2 || !w.Roads()->Point(c, 0, q) || (q.XY() - home.Centre()).Length() > home.Radius()) continue;
			const Hit h = w.Net()->Nearest(q.XY(), 12, Kind::Road);
			if (!h.edge) continue;
			const Edge &e = *w.Net()->GetEdge(h.edge);
			if (h.s < NEAR || h.s > e.Length() - NEAR || e.On(h.s) != Bed::Ground || e.path.Direction(h.s - NEAR).Dot(e.path.Direction(h.s + NEAR)) < .98) continue;
			at = e.path.At(h.s);
			for (double side : {SIDE, -SIDE, 180 + SIDE, 180 - SIDE}) if (!found && free(e, h.s, TurnOf(e.path.Direction(h.s)) + side)) { turn = TurnOf(e.path.Direction(h.s)) + side; found = true; }
			if (!found) continue;
			break;
		}
	}
	Check(found, "carts: one in a street of a town", tick * World::STEP);
	if (!found) return;
	/* Along the street: it goes on for three seconds before the picture is taken. */
	Shot("look-carts", "48-cart-near", at, turn, FAR, SLOPE, "birds " + art::PieceAt(art::piece::CART_SHAFTS).name + " 11 1 35", "a horse and cart in a street of 1925, from close by: one animal before the cart, feet and wheels on the street, the shafts at its sides");
	Keep("look-carts", w);
	/* The game waits 90 seconds for it, and after that the picture needs about three. */
	int longest = 0, now = 0;
	for (int i = 0; i < 20 * 90; i++) { step(); now = near(at) ? now + 1 : 0; longest = std::max(longest, now); }
	Check(longest * World::STEP > 4, "carts: one stays long enough for the picture", longest * World::STEP);
}

/** A company with seventy years behind it: a book with brown, grey and colour photos, and numbers that earn medals. Money has an end here, because otherwise nothing is earned. */
static void Seventy()
{
	MapChoices c;
	c.seed = 5; c.width = c.depth = 8; c.first_year = 1995;
	NewGame g;
	g.map = MapPlan::Make(c, Threads);
	g.settings[Setting::FirstYear] = 1995; g.settings[Setting::Rivals] = 0; g.settings[Setting::Disasters] = 0;
	World w(g, Threads);
	const TownData &town = Largest(w);
	std::vector<uint32_t> stops;
	std::vector<Vec2> at;
	const uint32_t yard = Stops(w, town, 2, 300, stops, at);
	const bool runs = yard && stops.size() == 2 && Drive(w, yard, Bus(1995), stops) && Drive(w, yard, Bus(1995), stops);
	Check(runs, "book: a bus line");
	if (!runs) return;
	Months(w, 4);
	/* What was before, by hand. Only for pictures: nobody played it. */
	Economy &e = TestVehicles::Books(w);
	Company &me = e.companies.at(1);
	std::deque<News> &book = e.history[1];
	std::vector<News> old;
	auto tell = [&](int year, int month, NewsKind kind, int number, Vec2 p, const std::string &text, const std::string &who = {}) {
		News &n = old.emplace_back();
		n.id = 1000000 + uint32_t(old.size()); n.day = DayOf(year, month, 12); n.kind = kind; n.weight = 0; n.actor = 1; n.number = number; n.x = Mm(p.x); n.y = Mm(p.y); n.text = text; n.who = who.empty() ? me.name : who;
	};
	const auto first = [](int kind, int model) { return kind * 1000 + model + 1; }; // As Dispatch::FirstWare, and one more.
	const std::string bus = town.name + " Market", train = town.name + " Central", truck = town.name + " Mill";
	const Vec2 centre = town.Centre();
	tell(1925, 6, NewsKind::FirstArrival, first(1, Bus(1925)), at[0], "The first bus arrives in " + bus + ". The people celebrate.", bus);
	tell(1925, 9, NewsKind::Milestone, int(Feat::Cargo) + int(Cargo::People), at[0], me.name + " delivers its first people.");
	tell(1925, 11, NewsKind::Milestone, int(Feat::Headquarters), centre, me.name + " builds its headquarters.");
	tell(1958, 2, NewsKind::FirstArrival, first(0, 0), at[1], "The first train arrives in " + train + ". The people celebrate.", train);
	tell(1958, 5, NewsKind::Milestone, int(Feat::Vehicles) + 3, {}, me.name + " has more than 100 vehicles.");
	tell(1958, 10, NewsKind::FirstArrival, first(1, Bus(1958)), at[0], "The first truck arrives in " + truck + ". The people celebrate.", truck);
	for (const News &n : book) old.push_back(n);
	book.assign(old.begin(), old.end());
	me.founded = DayOf(1925, 4, 2); me.delivered_ever += 2400000;
	const Date today = e.Today();
	const int before = (today.year - 1925) * 4 + (today.month - 1) / 3 - 1; // Whole quarters since April 1925.
	me.quarters.clear();
	for (int i = 0; i < before; i++) {
		Quarter q;
		q.income = (40000 + 9000ll * i) * 100; q.costs = -q.income * 7 / 10; q.delivered = 400 + 60 * i; q.rating = std::min(700, 150 + i * 2); q.value = 4000000ll * 100 + 30000ll * 100 * i; q.kinds = 7;
		me.quarters.push_back(q);
	}
	rvui::Ask ask;
	ask.window = Window::History; ask.company = 1;
	static const char *const LIKE[] = {"colour", "grey", "brown"}, *const SHOWS[] = {"a photo in colour of a bus stop in the town", "a photo without any colour", "a brown photo with fine lines over it, as an engraving"};
	for (int faded = 2; faded >= 0; faded--) {
		int page = 0;
		for (int tab = 1; tab < 200 && !page; tab++) { ask.tab = tab; const rvui::Sheet s = rvui::Make(w, ask); if (!s.parts.empty() && s.parts[0].faded == faded && (s.parts[0].subject.p.x || s.parts[0].subject.p.y)) page = tab; }
		Check(page > 0, std::string("book: a year with a photo in ") + LIKE[faded], page);
		Shot("look-book", std::string("48-book-") + LIKE[faded], centre, 30, 300, -40, Open(Window::History, 0, 0, page), std::string("the history book over the land: the numbers of a year at the left, what happened, and ") + SHOWS[faded]);
	}
	Check(rvui::FeatsOf(w, 1).counts, "book: medals can be earned here");
	rvui::Taste taste;
	std::vector<rvui::MedalNote> notes;
	rvui::Earn(rvui::FeatsOf(w, 1), taste, &notes);
	Check(!notes.empty(), "book: and some are", double(notes.size()));
	Keep("look-book", w);
}

/** What one sees before the click: the tool is in the hand, the mouse lies at a place, and nothing is built. "hold" in RvChecks.cpp. */
static void Places()
{
	World w = Begin(6, Climate::Mild, 1990);
	const std::string save = "look-places";
	const Vec2 reach = w.Map()->Half() - Vec2{900, 900};
	/* The first place, along a fixed row of them, where the tool says what the scene needs. */
	const auto hold = [&](const std::string &name, rvui::Ask ask, double far, double slope, const std::function<Vec2(Vec2)> &from, const std::function<bool(const rvui::Preview &)> &good, const std::string &shows) {
		if (name.find(wanted) == std::string::npos) return;
		for (int k = 0; k < 4000; k++) {
			rvui::Hand h;
			h.ask = ask; h.over = true;
			h.at = from(Vec2{(Hash01(k, 1, 61) * 2 - 1) * reach.x, (Hash01(k, 2, 61) * 2 - 1) * reach.y});
			if (std::abs(h.at.x) > reach.x || std::abs(h.at.y) > reach.y) continue;
			const rvui::Preview seen = rvui::See(w, h);
			if (!seen.shown || !seen.ghost || !good(seen)) continue;
			ask.filter.resize(5);
			char first[220];
			std::snprintf(first, sizeof first, "hold %d %u %d %d %d %d %d %.2f %.2f %s", int(ask.window), ask.about, ask.filter[0], ask.filter[1], ask.filter[2], ask.filter[3], ask.filter[4], h.at.x, h.at.y, seen.ok ? "fits" : "refused");
			Shot(save, name, h.at, 30, far, slope, first, shows);
			return;
		}
		Check(false, "places: " + name);
	};
	const auto same = [](Vec2 p) { return p; };
	/* To the water: from a dry place in eight directions. */
	const auto shore = [&](Vec2 p) {
		if (w.land.Water(p.x, p.y) == Terrain::NO_WATER) for (int i = 0; i < 8; i++) for (double s = 10; s < 300; s += 10) if (const Vec2 q = p + Vec2{Cos(i * 0.785398), Sin(i * 0.785398)} * s; w.land.Water(q.x, q.y) != Terrain::NO_WATER) return q;
		return Vec2{1e9, 1e9};
	};
	const auto ask = [](Window window, std::vector<int32_t> filter = {}, uint32_t about = 0) { rvui::Ask a; a.window = window; a.filter = std::move(filter); a.about = about; return a; };
	const auto fits = [](const rvui::Preview &p) { return p.ok && p.tone == rvui::Tone::Good; };
	const auto refused = [](const rvui::Preview &p) { return !p.ok && !p.lacks && !p.problem.empty(); };
	const std::string CLEAR = "half clear on the land, in its own colours, with a green line around its ground and a white arrow at its front. Nothing is built yet. At the bottom of the picture Turn and Turn back, with their keys";
	hold("49-place-dock", ask(Window::PlaceDock, {4}), 260, -38, shore, fits, "a harbour " + CLEAR + ". The water around it is coloured by its depth, with numbers in metres, and the panel says what the colours mean");
	const auto names = [](const rvui::Preview &p, const char *what) { return std::any_of(p.facts.begin(), p.facts.end(), [&](const rvui::Row &r) { return r.cells[0].text == what; }); };
	hold("49-place-shallow", ask(Window::PlaceDock, {4}), 260, -38, shore, [&](const rvui::Preview &p) { return p.ok && p.tone == rvui::Tone::Warning && names(p, "Too shallow for"); }, "a harbour that is possible but too shallow for some ships: the line around it is amber, the panel names the ships with the depth that they need and says what deepening would cost more. White dashes on the water show where a ship lies and which water must be deep");
	hold("49-place-deepened", ask(Window::PlaceDock, {4, 0, 0, 0, 2}), 260, -38, shore, [&](const rvui::Preview &p) { return fits(p) && std::any_of(p.marks.begin(), p.marks.end(), [](const rvui::Mark &m) { return m.shape == rvui::Mark::Shape::Word && m.tone == rvui::Tone::Good; }); }, "a harbour with \"Deepen the water\" pressed: the number in the dashed water is green, and the line around the harbour too");
	hold("49-place-head", ask(Window::PlaceHead), 150, -36, same, fits, "the headquarters " + CLEAR);
	hold("49-place-industry", ask(Window::PlaceIndustry, {}, uint32_t(Works::Sawmill)), 260, -38, same, fits, "a sawmill " + CLEAR);
	hold("49-place-airport", ask(Window::PlaceAirport, {5}), 900, -40, same, fits, "a large airport " + CLEAR);
	hold("49-place-station", ask(Window::PlaceStation, {5, 261}), 320, -38, same, fits, "a railway station with four tracks " + CLEAR);
	hold("49-place-refused", ask(Window::PlaceAirport, {5}), 900, -40, same, refused, "the same airport where it can't stand: the line around it is red, and the reason stands beside the mouse in words");
	Keep(save, w);
}

int main(int count, char **args)
{
	std::setvbuf(stdout, nullptr, _IONBF, 0);
	if (count < 2) { std::printf("rv_looks FOLDER [WORDS]\n"); return 1; }
	folder = args[1];
	if (count > 2) wanted = args[2];
	/* The words in the names of their pictures, so that only the worlds are made that are needed. */
	struct { std::vector<const char *> names; std::function<void()> make; } const all[] = {
		{{"37-windows-near", "37-windows-far", "37-songs", "38-paths", "38-depot-corner", "38-steps", "38-quality", "38-settings", "39-house-wishes", "41-", "48-windows-"}, InTown},
		{{"38-shops-empty", "38-shops-full", "38-shops-window", "42-pigeons", "42-offices", "42-village", "42-worn", "43-city", "43-offices", "43-village", "43-hedges"}, Shops},
		{{"37-works-ways", "38-works-grow", "39-fields", "49-farm-"}, AtWork}, {{"49-forest-"}, Forest},
		{{"37-view-drawn", "37-view-colours", "37-banks", "37-lookout", "37-stripes"}, Lines},
		{{"37-prices", "37-subsidies", "38-profit", "39-first-railway"}, Money},
		{{"39-connects", "42-whole-line"}, Connects},
		{{"38-dock-north", "38-airport-north", "40-shipyard-north", "40-stop-north", "40-head-north", "42-gulls"}, [] { Worlds(Climate::North, "north"); }},
		{{"37-foundation", "37-wooden-walls", "39-desert-near", "39-desert", "38-dock-south", "38-airport-south", "40-shipyard-south", "40-stop-south", "40-head-south", "43-water-tower"}, [] { Worlds(Climate::South, "south"); }},
		{{"38-dock-toy", "38-airport-toy", "40-shipyard-toy", "40-stop-toy", "40-head-toy", "38-toy", "39-toy-bridge"}, [] { Worlds(Climate::Toy, "toy"); }},
		{{"44-square-1", "44-square-2", "44-square-3", "44-station-1900", "44-station-1970", "44-station-1998", "44-station-2012", "44-renewed-part", "44-renewed-whole", "44-river"}, StationsOfTimes},
		{{"44-street-north"}, [] { Regions(Climate::North); }}, {{"44-street-desert", "44-street-rainforest", "45-lane"}, [] { Regions(Climate::South); }},
		{{"46-deck-street", "46-deck-switch", "46-deck-cross"}, OnDecks},
		{{"46-try-lane", "46-try-beside", "46-try-over", "46-try-airport", "46-try-dock", "46-try-refused"}, Tools}, {{"46-mail-van"}, Mail}, {{"49-lights-"}, Lights}, {{"49-place-"}, Places},
		{{"47-driver-", "48-driver-", "48-ride-", "49-mast-", "49-back-bus", "49-back-train", "49-back-ship", "49-back-plane"}, Drivers}, {{"49-back-open"}, OldBus}, {{"48-colours-"}, Paints}, {{"48-book-"}, Seventy}, {{"48-cart-"}, Carts}, {{"48-meadow-"}, Meadow},
		{{"48-depot-rail-north", "48-depot-road-north", "48-airport-north"}, [] { Ports(Climate::North); }},
		{{"48-depot-rail-desert", "48-depot-road-desert", "48-airport-desert", "48-depot-rail-rainforest", "48-depot-road-rainforest", "48-airport-rainforest"}, [] { Ports(Climate::South); }},
		{{"39-edge-small"}, [] { Coast(8); }}, {{"39-edge-large"}, [] { Coast(32); }},
		{{"39-beach-low", "39-airport", "40-sea-low", "40-mist"}, Free}, {{"37-box", "48-box"}, ToyBox}};
	for (const auto &s : all) if (std::any_of(s.names.begin(), s.names.end(), [](const std::string &n) { return n.find(wanted) != std::string::npos || wanted.find(n) != std::string::npos; })) { const double began = Now(); s.make(); std::printf("  %s: %.1f s\n", s.names[0], (Now() - began) / 1000); }
	Lists();
	std::printf("%d failed\n", failures);
	return failures != 0;
}
