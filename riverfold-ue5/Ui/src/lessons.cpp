// Riverfold: lessons: their worlds, and the window to choose one. What they say while the player builds is in first.cpp. See rvui/lessons.h.
#include "toolkit.h"
#include "rvui/lessons.h"
#include "rvui/style.h"
#include "rv/safe.h"
#include <algorithm>

namespace rvui {

using namespace rv;

const Course &CourseOf(Lesson lesson)
{
	/* Places in The River Bend: Alderbend with its farm and its mill, and a bay far in the south. */
	static const Course ALL[] = {
		{"", "Help", "Lessons", "", "", ""},
		{"BusStop", "Bus", "Your first bus line", "Two stops, a depot and a bus. This is the easiest beginning.",
			"Bring people from one end of this town to the other, and earn money with it. Click on Roads.",
			"Well done, your first bus line earns money. Longer ways pay more, and a stop where buses come often gets more people.",
			{}, {Vec2{-75, 12287.1}, Vec2{-384, 12329.3}}, {-100.3, 12302.9}, {-230, 12305}, 420},
		{"TruckYard", "Truck", "Your first freight", "A road from a farm to a mill, and a truck that brings the grain.",
			"This farm grows grain, and the mill behind the town needs it. A truck can bring it there. Click on Roads.",
			"Well done, your truck earns money. The mill makes food of the grain. Bring that to a town, and it pays once more.",
			{Vec2{425.4, 13317.3}, Vec2{-446.5, 11486.7}}, {Vec2{409.8, 13289.3}, Vec2{-437.8, 11509.6}}, {383.5, 13259.7}, {430, 13280}, 700},
		{"StationVillage", "Train", "Your first railway", "A track with two stations, and a train with an engine and wagons.",
			"This farm grows grain, and the mill behind the town needs it. A train brings more of it than many trucks. Click on Railway.",
			"Well done, your railway earns money. When there is more grain than one train can take, it needs a second one. The lesson about signals shows how.",
			{Vec2{672.2, 13335.1}, Vec2{-482.6, 11345.6}}, {Vec2{588.1, 13194.3}, Vec2{-399.9, 11492.2}}, {672.2, 13335.1}, {560, 13250}, 800},
		{"HelpSignals", "Signal", "Two trains on one track", "The second train never gets out of the depot. Give it a place to pass, and signals.",
			"One train drives here. A second one waits in the depot until the whole track is free, and that is never. They need a place to pass. Click on Railway.",
			"Well done, the trains passed each other, and both earn money. With more places to pass, more trains can use the same track.",
			{Vec2{187.2, 12499.5}, Vec2{-20.7, 12141.4}}, {}, {}, {83, 12320}, 700},
		{"DockHarbour", "Ship", "Your first ship", "Two docks, a shipyard and a ship. The water needs no road.",
			"Ships carry much and need no road, only a dock on each side. Click on Water.",
			"Well done, your ship is on its way. People only come to a dock after a ship was there, so the first money takes a while. The buttons beside the date let the time go faster.",
			{}, {Vec2{-1659, -11934.7}, Vec2{-3264.3, -15312.4}}, {-1848.6, -11991.6}, {-1700, -11960}, 800},
		{"AirportTown", "Aircraft", "Your first aircraft", "Two airports and an aircraft that flies between them.",
			"Aircraft are fast and dear. They earn most with many people and long ways. Click on Air.",
			"Well done, your aircraft is on its way. The first flights are nearly empty, because people only come to an airport after an aircraft was there. The buttons beside the date let the time go faster.",
			{}, {Vec2{188.5, 12388.3}, Vec2{1530.9, 15223.7}}, {}, {190, 12390}, 900},
	};
	static_assert(std::size(ALL) == size_t(Lesson::COUNT));
	return ALL[size_t(lesson) < size_t(Lesson::COUNT) ? size_t(lesson) : 0];
}

/* ---------------------------------------------------------------- The worlds */

/** For the lesson about signals: one track, a station at both ends, and two trains. Without signals the second one never gets out of the depot. */
static std::string TwoTrains(World &w, const Parallel &parallel)
{
	const Course &c = CourseOf(Lesson::Railway);
	const Vec2 along = (c.line[1] - c.line[0]).Unit();
	std::string wrong;
	auto run = [&](auto what) { const Result r = w.Do({1, std::move(what)}, parallel); if (!r.ok && wrong.empty()) wrong = r.message; return r.id; };
	Draft track;
	track.kind = rv::Kind::Track;
	track.ax = Mm(c.line[0].x); track.ay = Mm(c.line[0].y); track.bx = Mm(c.line[1].x); track.by = Mm(c.line[1].y);
	run(Build{track});
	/* The cheapest engine of the year, and wagons for grain. */
	const auto &models = TrainModels();
	const int32_t year = w.Money()->Today().year;
	auto cheapest = [&](auto fits) { size_t best = models.size(); for (size_t i = 0; i < models.size(); i++) if (OnSale(models[i], year) && models[i].needs == Rail::Plain && fits(models[i]) && (best == models.size() || models[i].price < models[best].price)) best = i; return uint16_t(best); };
	const uint16_t engine = cheapest([](const TrainModel &m) { return m.engine; }), wagon = cheapest([](const TrainModel &m) { return !m.engine && m.load == Cargo::Grain; });
	if (engine >= models.size() || wagon >= models.size()) return "No trains are sold in this year.";
	uint32_t stations[2] = {};
	for (int i : {0, 1}) {
		const Vec2 a = c.stops[size_t(i)] - along * 60, b = c.stops[size_t(i)] + along * 60;
		StationDraft stop;
		stop.along = true; stop.join = JOIN_NONE;
		stop.ax = Mm(a.x); stop.ay = Mm(a.y); stop.bx = Mm(b.x); stop.by = Mm(b.y);
		stations[i] = run(BuildStation{stop});
	}
	RailDraft shed;
	shed.tool = RailTool::Depot; shed.ax = Mm(c.shed.x); shed.ay = Mm(c.shed.y);
	const uint32_t depot = run(BuildRails{shed});
	Order farm, mill;
	farm.target = stations[0]; mill.target = stations[1];
	for (int i = 0; i < 2; i++) {
		const uint32_t train = run(TrainCommand{BuyTrain{depot, {engine, wagon, wagon, wagon, wagon}, 0}});
		run(TrainCommand{SetOrders{train, {farm, mill}}});
		run(TrainCommand{RunTrain{train, true}});
	}
	return wrong;
}

NewWorld WorldFor(Lesson lesson)
{
	NewWorld n;
	n.lesson = lesson;
	n.make = [](const Parallel &parallel) {
		NewGame game = TheFirstGame(parallel);
		/* As much money as somebody needs who tries something, and nobody and nothing that comes in between. */
		for (const auto &[what, value] : {std::pair{Setting::FirstYear, 1960}, {Setting::Unlimited, 1}, {Setting::Rivals, 0}, {Setting::Breakdowns, 0}, {Setting::Disasters, 0}}) game.settings[what] = value;
		return game;
	};
	if (lesson == Lesson::Signals) n.then = TwoTrains;
	return n;
}

Switches SwitchesOf(const World &w, uint8_t company)
{
	static constexpr double WAITS_IN = 150; // Metres: a train that waits must stand before the switch, and not in the next loop.
	Switches out;
	const auto &signals = w.Rail()->Plan()->signals;
	for (const NodePtr &n : w.Net()->nodes) {
		if (!n || n->edges.size() != 3) continue;
		const Edge *first = w.Net()->GetEdge(n->edges[0]);
		if (!first || first->kind != rv::Kind::Track || first->owner != company) continue;
		out.all++;
		int guards = 0;
		for (const auto &[id, s] : signals) if (const Edge *e = s.company == company ? w.Net()->GetEdge(s.edge) : nullptr) {
			const Vec2 way = n->p.XY() - e->path.At(s.s);
			guards += way.Length() < WAITS_IN && e->path.Direction(s.s).Dot(way) * (s.forward ? 1 : -1) > 0;
		}
		if (guards < 2 && !out.bare) out.bare = n->p.XY();
	}
	return out;
}

/* ---------------------------------------------------------------- The window */

Button GameLoop::Begins(int32_t id, std::string text, rv::SafeFunction<NewWorld()> world)
{
	Act go;
	go.close = true;
	go.run = [this, world = std::move(world)] { this->New(world()); return std::string(); };
	Button b = Press(id, "Start", std::move(text), "In a world of its own", go);
	if (!this->menu) {
		b.input.need = Need::Sure; b.input.question = this->Own() ? "Leave this game? It is saved first." : "Leave this game? It goes on without you.";
		b.then = [go](const Given &) { return go; };
	}
	b.shape = Shape::Main;
	return b;
}

Sheet GameLoop::MakeLessons(const Ask &ask)
{
	Sheet s;
	s.title = "Lessons"; s.icon = "Help";
	const Lesson chosen = Lesson(ask.about < uint32_t(Lesson::COUNT) ? ask.about : 0);
	const int32_t done = ask.taste ? ask.taste->lessons : 0;
	Part say, tiles;
	say.rows.push_back(Sentence("Learn by doing: a light shows each step. A lesson has a world of its own, with as much money as you need."));
	tiles.kind = Part::Kind::Buttons;
	for (int i = 1; i < int(Lesson::COUNT); i++) {
		const Course &c = CourseOf(Lesson(i));
		Ask one = ask;
		one.about = uint32_t(i);
		Button b = Press(10 + i, c.icon, c.name, done >> i & 1 ? "You have finished this lesson" : c.about, Go(one));
		b.picture = c.picture; b.pressed = Lesson(i) == chosen;
		if (done >> i & 1) b.badge = "Check";
		tiles.buttons.push_back(std::move(b));
	}
	s.parts.push_back(std::move(say));
	s.parts.push_back(std::move(tiles));
	if (chosen == Lesson::None) return s;
	Part about, go;
	about.title = CourseOf(chosen).name;
	about.rows.push_back(Sentence(CourseOf(chosen).about));
	go.kind = Part::Kind::Buttons;
	go.buttons.push_back(this->Begins(2, "Begin this lesson", [chosen] { return WorldFor(chosen); }));
	s.parts.push_back(std::move(about));
	s.parts.push_back(std::move(go));
	return s;
}

} // namespace rvui
