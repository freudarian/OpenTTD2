// Riverfold: the window of one vehicle.
#include "garage.h"
#include "rv/tuning.h"
#include <algorithm>
#include <cmath>

namespace rvui {

using namespace rv;

static Tone Profit(int64_t cents) { return cents < 0 ? Tone::Bad : cents > 0 ? Tone::Good : Tone::Dim; }
/** A question before something that cannot be undone. */
static Button Sure(int32_t id, const char *icon, std::string text, std::string tip, std::string question, Act act)
{
	Input i;
	i.need = Need::Sure; i.question = std::move(question);
	Button b = Press(id, icon, std::move(text), std::move(tip), i, [act = std::move(act)](const Given &) { return act; });
	b.shape = Shape::Danger;
	return b;
}

Command SellAll(const Ask &ask, Kind kind, uint32_t id)
{
	switch (kind) {
		case Kind::Road: return By(ask, TrafficCommand{SellRoad{id}});
		case Kind::Ship: return By(ask, ShipCommand{SellShip{id}});
		case Kind::Plane: return By(ask, PlaneCommand{SellPlane{id}});
		default: return By(ask, TrainCommand{SellCars{id, 0, 0}});
	}
}
static Command CopyOf(const Ask &ask, Kind kind, uint32_t id, uint32_t shed, bool share)
{
	switch (kind) {
		case Kind::Road: return By(ask, TrafficCommand{CopyRoad{id, shed, share}});
		case Kind::Ship: return By(ask, ShipCommand{CopyShip{id, shed, share}});
		case Kind::Plane: return By(ask, PlaneCommand{CopyPlane{id, shed, share}});
		default: return By(ask, TrainCommand{CopyTrain{id, shed, share}});
	}
}
Command RefitFor(const Ask &ask, Kind kind, uint32_t id, Cargo cargo)
{
	switch (kind) {
		case Kind::Road: return By(ask, TrafficCommand{RefitRoad{id, cargo}});
		case Kind::Ship: return By(ask, ShipCommand{RefitShip{id, cargo}});
		case Kind::Plane: return By(ask, PlaneCommand{RefitPlane{id, cargo}});
		default: return By(ask, TrainCommand{Refit{id, cargo, -1}});
	}
}
std::string NotStanding(Kind kind, const Unit &u) { return u.state == TrainState::InDepot && u.stopped ? "" : std::string("It must stand still in a ") + ShedWord(kind) + " first."; }

/** For which cargo it can be changed, and what that costs. */
std::vector<Option> Refits(const World &w, Kind kind, const Unit &u)
{
	std::vector<Option> out;
	const std::vector<uint16_t> models = ModelsIn(kind, u);
	const Economy &e = *w.Money();
	for (int c = 0; c < CargosEnd(); c++) {
		const Cargo cargo = Cargo(c);
		if (cargo == NOTHING || !Known(cargo)) continue;
		int64_t cost = 0;
		int can = 0, have = 0;
		for (size_t i = 0; i < models.size(); i++) {
			const Model m = ModelOf(kind, models[i]);
			if (!m.Takes(cargo)) continue;
			can++;
			const Cargo now = kind == Kind::Train ? static_cast<const RealTrain &>(u).cars[i].kind : kind == Kind::Road ? static_cast<const RoadVehicle &>(u).kind : kind == Kind::Ship ? static_cast<const Ship &>(u).kind : static_cast<const Plane &>(u).kind;
			if (now == cargo) have++; else cost += e.Cost(m.price / 12, Setting::BuildingCosts);
		}
		if (!can) continue;
		Option o{c, IconOf(cargo), NameOf(cargo) + (can < int(models.size()) && kind == Kind::Train ? ", " + Count(can) + (can == 1 ? " wagon" : " wagons") : "") + (cost ? ", " + Cash(cost) : "")};
		o.now = have == can;
		if (std::string why = e.CannotPay(u.company, cost); !why.empty()) { o.enabled = false; o.why = why; }
		out.push_back(o);
	}
	return out;
}
Button RefitButton(const World &w, const Ask &ask, Kind kind, const Unit &u, int32_t id)
{
	Input i;
	i.need = Need::Pick; i.question = "What must " + u.name + " carry?"; i.options = Refits(w, kind, u);
	Button b = Press(id, "Refit", "Refit", "Change it for another cargo", i, [ask, kind, u = u.id](const Given &g) { return Send(ask, {RefitFor(ask, kind, u, Cargo(g.number))}, "Changed for another cargo"); });
	if (i.options.size() < 2) Grey(b, "It can carry only one kind of cargo.");
	return Grey(b, NotStanding(kind, u));
}
Button Rename(const Ask &ask, int32_t id, const std::string &now, const std::string &tip, std::function<Command(const std::string &)> make)
{
	Input i;
	i.need = Need::Text; i.question = "New name. Leave it empty for the usual one"; i.text = now;
	return Press(id, "Edit", "Name", tip, i, [ask, make = std::move(make)](const Given &g) { return Send(ask, {make(g.text)}); });
}

static const char *const TROUBLE[] = {"", "It finds no way to its goal. Look for a gap in the way there, or for a signal in the wrong direction.", "It has no orders, so it has nowhere to go.", "Its orders never arrive anywhere.", "It finds no depot.", "It is too heavy for the slope."};

Sheet MakeVehicle(const World &w, const Ask &ask)
{
	Sheet s;
	const Kind kind = Kind(ask.kind);
	Ask back = About(ask, Window::Fleet, kind < Kind::COUNT ? kind : Kind::All, 0);
	s.back = back;
	const Unit *found = kind < Kind::COUNT ? Find(w, kind, ask.about) : nullptr;
	if (!found) { s.gone = true; return s; }
	const Unit &u = *found;
	const bool mine = u.company == ask.company, wreck = u.state == TrainState::Crashed;
	const Dispatch &all = AllOf(w, kind);
	const Economy &e = *w.Money();
	const Eyes eyes(w);
	const OrderList *list = nullptr;
	if (auto l = all.lists.find(u.list); l != all.lists.end()) list = &l->second;
	int sharing = 0;
	Each(w, kind, u.company, [&](Kind, const Unit &x) { sharing += x.list == u.list; });
	s.title = u.name; s.icon = IconOf(kind, u); s.company = u.company;

	Part now;
	now.rows.push_back(Sentence(StatusOf(eyes, kind, u), wreck ? Tone::Bad : Tone::Normal));
	if (u.trouble != Unit::Trouble::None && u.trouble < Unit::Trouble::COUNT) now.rows.push_back(Sentence(TROUBLE[size_t(u.trouble)], Tone::Bad));
	if (!u.caller.why.empty()) now.rows.push_back(Sentence(u.caller.why, Tone::Warning));
	const Jam *jam = nullptr;
	if (kind == Kind::Train) for (const Jam &j : w.Rail()->jams) if (std::find(j.trains.begin(), j.trains.end(), u.id) != j.trains.end()) jam = &j;
	if (jam) now.rows.push_back(Sentence(jam->why, Tone::Warning));
	if (mine && list) for (const std::string &odd : all.OddOf(*list, eyes.scene)) now.rows.push_back(Sentence(odd, Tone::Warning));
	s.parts.push_back(std::move(now));

	Part work;
	work.kind = Part::Kind::Buttons;
	Act show;
	show.look = Look{PlaceOf(w, kind, u), 250, u.id, uint8_t(kind)};
	const std::string no = wreck ? "It is wrecked." : "";
	if (mine) {
		std::string ready;
		if (kind == Kind::Train) ready = static_cast<const RealTrain &>(u).WhyNot();
		Button run = u.stopped ? Press(1, "Start", "Start", "Let it drive", Send(ask, {Tell(ask, kind, RunTrain{u.id, true})})) : Press(1, "Halt", "Stop", "Let it stop", Send(ask, {Tell(ask, kind, RunTrain{u.id, false})}));
		run.shape = Shape::Main;
		Grey(run, no);
		if (u.stopped) Grey(run, ready);
		work.buttons.push_back(run);
	}
	work.buttons.push_back(Press(2, "Camera", "Follow", "The camera goes with it", show));
	if (mine) {
		work.buttons.push_back(Press(3, "Orders", "Orders", sharing > 1 ? Count(sharing) + " " + Word(kind, true) + " share these orders" : "Where it goes, and what it does there", Go(About(ask, Window::Orders, kind, u.id))));
		work.buttons.push_back(Press(4, "Timetable", "Timetable", "Times, and distances between the vehicles of a line", Go(About(ask, Window::Times, kind, u.id))));
		const bool inside = u.state == TrainState::InDepot;
		const std::string shed = ShedWord(kind);
		const std::string in = inside ? "It is in a " + shed + " already." : "";
		if (inside) work.buttons.push_back(Press(5, "Depot", "Open the " + shed, "See what else stands there", Go(About(ask, Window::Shed, kind, u.depot))));
		Button stay = Press(6, "ToDepot", "To a " + shed, u.to_depot && u.stay ? "It is on its way to a " + shed + ". Click to let it go on" : "Send it to the nearest " + shed + ", and stay there", Send(ask, {Tell(ask, kind, SendToDepot{u.id, true})}));
		stay.pressed = u.to_depot && u.stay;
		work.buttons.push_back(Grey(Grey(stay, no), in));
		Button service = Press(7, "Service", "Service", u.to_depot && !u.stay ? "It is on its way to a service. Click to let it go on" : "A service in the nearest " + shed + ", and then it goes on", Send(ask, {Tell(ask, kind, SendToDepot{u.id, false})}));
		service.pressed = u.to_depot && !u.stay;
		work.buttons.push_back(Grey(Grey(service, no), in));
		Button skip = Press(8, "SkipOrder", "Next order", "Skip the order of now", Send(ask, {Tell(ask, kind, SkipTo{u.id, -1})}));
		if (!list || list->orders.empty()) Grey(skip, "It has no orders.");
		work.buttons.push_back(Grey(skip, no));
		if (kind == Kind::Train) {
			const RealTrain &t = static_cast<const RealTrain &>(u);
			Button turn = Press(9, "TurnRound", "Turn round", "It stops and goes back", Send(ask, {By(ask, TrainCommand{TurnTrain{u.id}})}));
			turn.pressed = t.turn_after;
			if (inside || t.state == TrainState::AtStation) Grey(turn, "It can turn round on the track.");
			else if (t.Tail() < 0 || (t.aim == Aim::Depot && t.head > t.claim)) Grey(turn, "It is partly in the depot.");
			work.buttons.push_back(Grey(turn, no));
			Button pass = Press(10, "PassSignal", "Pass the signal", "Pass the next red signal, slowly and on sight. This can end in an accident", Send(ask, {By(ask, TrainCommand{PassRed{u.id}})}));
			pass.shape = Shape::Danger; pass.pressed = t.force;
			if (t.state != TrainState::Driving || !t.blocker) Grey(pass, "It does not wait at a red signal.");
			else if (t.blocker == Railway::BRIDGE) Grey(pass, "The bridge before it is open for a ship.");
			work.buttons.push_back(Grey(pass, no));
			if (jam) {
				Button solve = Press(11, "Warning", "Solve the jam", jam->turn == u.id ? "It turns round and lets the others pass" : "Another train turns round and lets this one pass", Send(ask, {By(ask, TrainCommand{SolveJam{jam->turn}})}, "One train goes back"));
				if (!jam->turn) Grey(solve, "None of these trains can go back.");
				else if (auto o = w.Rail()->trains.find(jam->turn); o == w.Rail()->trains.end() || o->second.company != ask.company) Grey(solve, "The train that can go back belongs to another company.");
				work.buttons.push_back(solve);
			}
		} else if (kind == Kind::Road) {
			const RoadVehicle &v = static_cast<const RoadVehicle &>(u);
			Button turn = Press(9, "TurnRound", "Turn round", "At the next crossing with enough room", Send(ask, {By(ask, TrafficCommand{TurnRoad{u.id}})}));
			if (v.Model().tram) Grey(turn, "A tram follows its rails.");
			if (v.state != TrainState::Driving || v.way.empty() || v.way.back().type != Strip::Type::Lane) Grey(turn, "It is not on the road.");
			work.buttons.push_back(Grey(turn, no));
		}
	}
	s.parts.push_back(std::move(work));

	if (mine) {
		Part more;
		more.kind = Part::Kind::Buttons;
		more.buttons.push_back(Rename(ask, 20, u.name, "Give it another name", [ask, kind, id = u.id](const std::string &name) { return Tell(ask, kind, NameTrain{id, name}); }));
		if (wreck) Grey(more.buttons.back(), no);
		more.buttons.push_back(RefitButton(w, ask, kind, u, 21));
		{
			Input i;
			i.need = Need::Pick; i.question = "Into which group?";
			i.options.push_back({0, "", "No group"});
			for (auto &[id, g] : all.groups) if (g.company == ask.company) i.options.push_back({id, "Group", g.name, true, "", false, g.colour});
			for (Option &o : i.options) o.now = o.value == u.group;
			Button b = Press(22, "Group", u.group ? GroupName(w, kind, u.group) : "Group", "Put it into a group", i, [ask, kind, id = u.id](const Given &g) { return Send(ask, {Tell(ask, kind, JoinGroup{id, uint32_t(g.number)})}); });
			if (i.options.size() < 2) Grey(b, "You have no groups yet. Make one in the window for groups.");
			more.buttons.push_back(Grey(b, no));
		}
		for (int share = 0; share < 2; share++) {
			const std::vector<Shed> sheds = ShedsOf(w, kind, ask.company);
			int64_t cost = 0;
			std::string gone;
			for (uint16_t m : ModelsIn(kind, u)) { cost += e.Cost(ModelOf(kind, m).price, Setting::BuildingCosts); if (!all.Sells(ask.company, m, e.Today().year)) gone = "The " + all.ModelName(ask.company, m) + " is not for sale any more."; }
			Input i;
			i.need = Need::Pick; i.question = std::string("In which ") + ShedWord(kind) + "? It costs " + Cash(cost);
			const bool tram = kind == Kind::Road && static_cast<const RoadVehicle &>(u).Model().tram;
			/* The nearest first. */
			std::vector<const Shed *> near;
			for (const Shed &d : sheds) if (kind != Kind::Road || d.tram == tram) near.push_back(&d);
			const Vec2 at = PlaceOf(w, kind, u);
			std::stable_sort(near.begin(), near.end(), [&](const Shed *a, const Shed *b) { return (a->p - at).Length() < (b->p - at).Length(); });
			for (const Shed *d : near) i.options.push_back({d->id, "Depot", d->name, true, "", d->id == u.depot});
			Button b = Press(23 + share, share ? "Shared" : "Copy", share ? "Copy, same orders" : "Copy", share ? "Buy another one that shares its orders" : "Buy another one with a list of orders of its own", i, [ask, kind, id = u.id, share](const Given &g) {
				Act a = Send(ask, {CopyOf(ask, kind, id, uint32_t(g.number), share != 0)}, "Bought. It waits for you to start it");
				a.go = About(ask, Window::Vehicle, kind, 0); a.about_new = true;
				return a;
			});
			if (near.empty()) Grey(b, std::string("You have no ") + ShedWord(kind) + " for it.");
			Grey(b, gone);
			more.buttons.push_back(Grey(b, e.CannotPay(ask.company, cost)));
		}
		Act sold = Send(ask, {SellAll(ask, kind, u.id)}, "Sold");
		sold.go = back;
		more.buttons.push_back(Sure(25, "Sell", "Sell", "It brings " + Cash(ValueOf(w, kind, u)), "Sell " + u.name + " for " + Cash(ValueOf(w, kind, u)) + "?", sold));
		Grey(Grey(more.buttons.back(), no), NotStanding(kind, u));
		{
			int32_t usual = tune::DAYS_SERVICE;
			if (auto h = all.habits.find(ask.company); h != all.habits.end()) usual = h->second.service;
			Input i;
			i.need = Need::Number; i.question = "Days between two services. 0: as all others, " + Count(usual) + " days"; i.number = u.service_days; i.most = 3650; i.step = 10; i.measure = Measure::Days;
			Button b = Press(26, "Calendar", "Service interval", u.service_days ? "Each " + Count(u.service_days) + " days" : "As all others: each " + Count(usual) + " days", i, [ask, kind, id = u.id](const Given &g) { return Send(ask, {Tell(ask, kind, ServiceEvery{id, int32_t(g.number)})}); });
			if (e.settings[Setting::Breakdowns] == 0) Grey(b, "Nothing breaks down in this game, so no service is needed.");
			more.buttons.push_back(Grey(b, no));
		}
		if (kind == Kind::Train && list) {
			/* A platform for this line only. */
			const LayoutPtr plan = w.Stops()->Plan();
			Input i;
			i.need = Need::Pick; i.question = "Which platform is only for trains with these orders? Choose it again to open it for all";
			std::map<uint32_t, bool> kept;
			for (auto &[id, b] : plan->berths) {
				if (b.kind != StopKind::Rail || std::none_of(list->orders.begin(), list->orders.end(), [&](const Order &o) { return o.kind == OrderKind::Station && o.target == b.station; })) continue;
				if (auto o = plan->owners.find(b.station); o == plan->owners.end() || o->second != ask.company) continue;
				int number = 1;
				for (auto &[other, x] : plan->berths) if (other < id && x.station == b.station && x.kind == StopKind::Rail) number++;
				Option o{id, "Station", w.Stops()->all.at(b.station).name + ", platform " + Count(number)};
				auto k = w.Rail()->kept.find(id);
				o.now = k != w.Rail()->kept.end() && k->second == u.list;
				if (k != w.Rail()->kept.end() && !o.now && w.Rail()->lists.contains(k->second)) { o.enabled = false; o.why = "It is kept for another line."; }
				kept[id] = o.now;
				i.options.push_back(o);
			}
			if (!i.options.empty()) more.buttons.push_back(Grey(Press(27, "Locked", "Own platform", "Keep a platform free for this line", i, [ask, kept, id = u.id](const Given &g) {
				auto k = kept.find(uint32_t(g.number));
				return Send(ask, {By(ask, TrainCommand{KeepPlatform{uint32_t(g.number), k != kept.end() && k->second ? 0 : id}})});
			}), no));
		}
		s.parts.push_back(std::move(more));
	}

	/* What is aboard. */
	std::map<Cargo, std::pair<int64_t, int64_t>> aboard;
	for (const Hold &h : u.holds) { aboard[h.kind].first += h.load.Amount(); aboard[h.kind].second += h.room; }
	Part load;
	load.kind = Part::Kind::Facts; load.title = "Aboard";
	for (auto &[cargo, x] : aboard) {
		if (!x.second) continue;
		Cell c = Say(Count(x.first) + " of " + Count(x.second) + (*SpecOf(cargo).unit ? std::string(" ") + SpecOf(cargo).unit : ""));
		c.share = std::min(1.0, double(x.first) / double(x.second)); c.number = double(x.first);
		Row r = Fact(NameOf(cargo), c);
		r.cells[0].icon = IconOf(cargo);
		load.rows.push_back(r);
	}
	if (!load.rows.empty()) s.parts.push_back(std::move(load));

	const int32_t day = e.clock.day, age = (day - BuiltOf(kind, u)) / 365, life = LifeOf(kind, u);
	int64_t running = 0;
	std::map<uint16_t, int> of;
	std::vector<uint16_t> models = ModelsIn(kind, u);
	for (uint16_t m : models) { running += ModelOf(kind, m).running; of[m]++; }
	Part facts;
	facts.kind = Part::Kind::Facts; facts.title = "Facts";
	std::string made;
	for (uint16_t m : models) if (int n = of[m]) { made += (made.empty() ? "" : ", ") + (n > 1 ? Count(n) + " x " : "") + all.ModelName(u.company, m); of[m] = 0; }
	facts.rows.push_back(Fact(kind == Kind::Train ? "Put together from" : "Model", Say(made.empty() ? "Nothing yet" : made)));
	facts.rows.push_back(Fact("This year", Number(double(u.earned - u.cost), Measure::Money, Profit(u.earned - u.cost))));
	facts.rows.push_back(Fact("Last year", Number(double(u.earned_before - u.cost_before), Measure::Money, Profit(u.earned_before - u.cost_before))));
	facts.rows.push_back(Fact("Costs in a year", Number(double(e.Cost(running, Setting::RunningCosts)), Measure::Money)));
	facts.rows.push_back(Fact("Age", Say(Count(age) + " of about " + Count(life) + " years", age >= life ? Tone::Bad : age >= life - 1 ? Tone::Warning : Tone::Normal)));
	Cell trust = Number(u.reliability / 1e6, Measure::Percent, u.reliability < 500000 ? Tone::Warning : Tone::Normal);
	trust.share = std::clamp(u.reliability / 1e6, 0.0, 1.0);
	trust.tip = "It goes down until the next service";
	facts.rows.push_back(Fact("Reliable", trust));
	facts.rows.push_back(Fact("Last service", Say(Date(u.serviced) + (u.breakdowns ? ", " + Count(u.breakdowns) + (u.breakdowns == 1 ? " defect since then" : " defects since then") : ""))));
	facts.rows.push_back(Fact("Highest speed", Number(u.kmh, Measure::Speed)));
	if (kind == Kind::Train) {
		const auto &m = static_cast<const RealTrain &>(u).made;
		facts.rows.push_back(Fact("Length", Number(m.length, Measure::Metres)));
		facts.rows.push_back(Fact("Weight", Number(m.mass / 1000, Measure::Tonnes)));
		facts.rows.push_back(Fact("Power", Say(Count(m.power) + " kW")));
	}
	facts.rows.push_back(Fact("Worth", Number(double(ValueOf(w, kind, u)), Measure::Money)));
	if (sharing > 1) facts.rows.push_back(Fact("Same orders", Say(Count(sharing) + " " + Word(kind, true) + (list && !list->name.empty() ? ", " + list->name : ""))));
	s.parts.push_back(std::move(facts));
	return s;
}

} // namespace rvui
