// Riverfold: the window of a depot, shipyard or hangar, and the shop that belongs to it.
// Ask::about: the depot, or 0 for a list of all. Ask::picked: the wagons that are chosen, by RailCar::id.
#include "garage.h"
#include "places.h"
#include "rvui/shelf.h"
#include "rv/tuning.h"
#include "rv/safe.h"
#include <algorithm>
#include <cmath>
#include <set>

namespace rvui {

using namespace rv;

/* ---------------------------------------------------------------- Moving wagons */

namespace {
/** The trains in a depot, to try a move before it is asked. */
struct Siding {
	struct Car { uint32_t id; int32_t length; bool tied; };
	std::map<uint32_t, std::vector<Car>> trains;
	int32_t longest = 0;                   ///< Decimetres.
	static int32_t LengthOf(const std::vector<Car> &cars) { int32_t n = 0; for (const Car &c : cars) n += c.length; return n; }
	size_t At(uint32_t train, uint32_t car) const { const auto &t = rv::ItemOf(this->trains, train); return size_t(std::find_if(t.begin(), t.end(), [&](const Car &c) { return c.id == car; }) - t.begin()); }
	/** The chosen ones that stand beside each other: train, first, count. */
	struct Run { uint32_t train; std::vector<uint32_t> cars; };
	std::vector<Run> Runs(const std::vector<uint64_t> &picked) const
	{
		std::vector<Run> out;
		for (auto &[id, cars] : this->trains) {
			bool on = false;
			for (const Car &c : cars) {
				const bool is = std::binary_search(picked.begin(), picked.end(), uint64_t(c.id));
				if (is && !on) out.push_back({id, {}});
				if (is) out.back().cars.push_back(c.id);
				on = is;
			}
		}
		return out;
	}
	/** As the command does it. False: too long. */
	bool Move(uint32_t from, size_t first, size_t count, uint32_t to, size_t place)
	{
		std::vector<Car> &a = rv::ItemOf(this->trains, from);
		const std::vector<Car> moved(a.begin() + std::ptrdiff_t(first), a.begin() + std::ptrdiff_t(first + count));
		a.erase(a.begin() + std::ptrdiff_t(first), a.begin() + std::ptrdiff_t(first + count));
		std::vector<Car> &b = rv::ItemOf(this->trains, to);
		if (from == to && place > first) place = std::max(first, place - count);
		b.insert(b.begin() + std::ptrdiff_t(std::min(place, b.size())), moved.begin(), moved.end());
		if (LengthOf(b) > this->longest) return false;
		if (a.empty()) this->trains.erase(from);
		return true;
	}
};
}
/** All the chosen ones to one place in a train: before this car, or 0 for its end. */
static std::vector<Command> Gather(const Ask &ask, Siding &s, const std::vector<uint64_t> &picked, uint32_t to, uint32_t before, std::string &why)
{
	std::vector<Command> out;
	for (const Siding::Run &r : s.Runs(picked)) {
		const size_t first = s.At(r.train, r.cars[0]), place = before ? s.At(to, before) : rv::ItemOf(s.trains, to).size();
		if (r.train == to && place == first + r.cars.size()) continue;
		out.push_back(By(ask, TrainCommand{MoveCars{r.train, int32_t(first), int32_t(r.cars.size()), to, int32_t(place), false}}));
		if (!s.Move(r.train, first, r.cars.size(), to, place)) { why = "The train would be too long. The longest one is " + Count(s.longest / 10) + " m."; return {}; }
	}
	return out;
}
static std::vector<Command> NewTrain(const Ask &ask, Siding s, const std::vector<uint64_t> &picked, std::string &why)
{
	const std::vector<Siding::Run> runs = s.Runs(picked);
	if (runs.empty()) { why = "Choose wagons first: click on them."; return {}; }
	size_t many = 0;
	uint32_t from = runs[0].train;
	for (const Siding::Run &r : runs) { many += r.cars.size(); if (rv::ItemOf(s.trains, r.train).size() > rv::ItemOf(s.trains, from).size()) from = r.train; }
	if (many == rv::ItemOf(s.trains, from).size() && std::all_of(runs.begin(), runs.end(), [&](const Siding::Run &r) { return r.train == from; })) { why = "This is a train already."; return {}; }
	/* First beside each other, and then away together. */
	std::vector<Command> out;
	if (runs.size() > 1) out = Gather(ask, s, picked, from, 0, why);
	if (!why.empty()) return {};
	const std::vector<Siding::Run> now = s.Runs(picked);
	if (now.size() != 1 || now[0].cars.size() == rv::ItemOf(s.trains, from).size()) { why = "Leave something behind in one of the trains."; return {}; }
	out.push_back(By(ask, TrainCommand{MoveCars{from, int32_t(s.At(from, now[0].cars[0])), int32_t(many), 0, 0, false}}));
	return out;
}

/** With the set that it belongs to. */
static Ask PickSet(Ask ask, const std::vector<RailCar> &cars, size_t i)
{
	size_t a = i, b = i;
	while (a > 0 && cars[a - 1].tied) a--;
	while (b + 1 < cars.size() && cars[b].tied) b++;
	const bool on = Picked(ask, cars[i].id);
	for (size_t k = a; k <= b; k++) if (Picked(ask, cars[k].id) == on) ask = Pick(ask, cars[k].id);
	return ask;
}

static void Trains(const World &w, const Ask &ask, const Shed &shed, Sheet &s)
{
	const Railway &rail = *w.Rail();
	const Economy &e = *w.Money();
	const int32_t day = e.clock.day;
	Siding siding;
	siding.longest = e.settings[Setting::TrainLength] * 10;
	std::vector<const RealTrain *> here;
	for (auto &[id, t] : rail.trains) {
		if (t.state != TrainState::InDepot || t.depot != shed.id || t.company != ask.company) continue;
		here.push_back(&t);
		if (!t.stopped) continue;
		for (const RailCar &c : t.cars) siding.trains[id].push_back({c.id, TrainModels()[c.model].length, c.tied});
	}
	/* Only wagons that are still here. */
	Ask clean = ask;
	clean.picked.clear();
	for (uint64_t key : ask.picked) for (auto &[id, cars] : siding.trains) for (const auto &c : cars) if (c.id == key) clean = Pick(clean, key);
	const std::vector<uint64_t> &picked = clean.picked;
	Ask none = clean;
	none.picked.clear();

	Part yard;
	yard.kind = Part::Kind::Strip;
	yard.empty = "No train stands here. Buy one, or send one to this depot.";
	yard.total = int32_t(here.size());
	const int32_t count = std::max(1, std::min(ask.count, 200));
	yard.from = std::clamp(ask.from, 0, std::max(0, yard.total - count));
	s.from = yard.from;
	for (int32_t n = yard.from; n < std::min(yard.total, yard.from + count); n++) {
		const RealTrain &t = *here[size_t(n)];
		Row r;
		r.key = t.id;
		Cell name = Say(t.name, t.stopped ? Tone::Normal : Tone::Good);
		name.icon = IconOf(Kind::Train, t);
		name.tip = t.stopped ? (t.WhyNot().empty() ? "Ready to go. " : t.WhyNot() + " ") + Count(std::llround(t.made.length)) + " m, " + Count(std::llround(t.made.mass / 1000)) + " t, " + Count(t.made.power) + " kW" : "It is about to leave";
		name.key = uint64_t(t.id) << 32 | 3; // A guest's click finds it again: 0 would be the whole row.
		name.act = Go(About(ask, Window::Vehicle, Kind::Train, t.id));
		r.cells.push_back(name);
		auto gap = [&](uint32_t before) {
			Cell g;
			g.gap = true; g.key = uint64_t(before ? before : t.id) << 32 | (before ? 1 : 2); g.icon = "Down";
			if (picked.empty() || !t.stopped) { g.tip = t.stopped ? "Choose wagons first, then click where they must go" : "Stop the train first"; r.cells.push_back(g); return; }
			Siding tried = siding;
			std::string why;
			/* Before the next one that stays. */
			uint32_t to = before;
			if (to) { const auto &cars = rv::ItemOf(siding.trains, t.id); size_t i = siding.At(t.id, to); while (i < cars.size() && std::binary_search(picked.begin(), picked.end(), uint64_t(cars[i].id))) i++; to = i < cars.size() ? cars[i].id : 0; }
			Act a = Send(ask, Gather(ask, tried, picked, t.id, to, why));
			if (!why.empty()) g.tip = why;
			else if (a.commands.empty()) g.tip = "They stand here already";
			else { g.tip = "Put the chosen wagons here"; a.go = none; g.act = a; }
			r.cells.push_back(g);
		};
		for (size_t i = 0; i < t.cars.size(); i++) {
			const RailCar &c = t.cars[i];
			const TrainModel &m = TrainModels()[c.model];
			if (i == 0 || !t.cars[i - 1].tied) gap(c.id);
			Cell x = Say(m.engine || c.kind == NOTHING ? rail.ModelName(ask.company, c.model) : NameOf(c.kind));
			x.icon = m.engine || c.kind == NOTHING ? ModelOf(Kind::Train, c.model).icon : IconOf(c.kind);
			x.key = c.id; x.length = m.length; x.picked = std::binary_search(picked.begin(), picked.end(), uint64_t(c.id));
			const int32_t age = (day - c.built) / 365;
			x.tip = rail.ModelName(ask.company, c.model) + (c.kind != NOTHING && m.room ? ", room for " + CargoText(RoomFor(m, c.kind), c.kind) : "") + (m.engine ? ", " + Count(m.power) + " kW" + (m.kmh ? ", " + Count(m.kmh) + " km/h" : "") : "") + ", " + Count(m.tonnes) + " t, " + Count(age) + (age == 1 ? " year old" : " years old");
			{ RealTrain one; one.day = day; one.cars = {c}; x.tip += ", worth " + Cash(rail.ValueOf(one)); }
			if (m.engine && age >= m.life - 1) x.tone = Tone::Warning;
			if (t.stopped) x.act = Go(PickSet(clean, t.cars, i));
			r.cells.push_back(x);
		}
		gap(0);
		const std::string ready = t.WhyNot(), standing = NotStanding(Kind::Train, t);
		Button run = t.stopped ? Press(1, "Start", "", "Let it drive", Send(ask, {Tell(ask, Kind::Train, RunTrain{t.id, true})})) : Press(1, "Halt", "", "Keep it here", Send(ask, {Tell(ask, Kind::Train, RunTrain{t.id, false})}));
		if (t.stopped) Grey(Grey(run, ready), NoGoal(w, Kind::Train, t));
		r.buttons.push_back(run);
		Ask shop = About(ask, Window::Shop, Kind::Train, shed.id);
		shop.other = t.id;
		r.buttons.push_back(Grey(Press(2, "Plus", "", "Buy more wagons for " + t.name, Go(shop)), standing));
		Button refit = RefitButton(w, ask, Kind::Train, t, 3);
		refit.text.clear();
		r.buttons.push_back(refit);
		std::vector<uint64_t> whole;
		for (const RailCar &c : t.cars) whole.push_back(c.id);
		std::sort(whole.begin(), whole.end());
		Ask chosen = none;
		if (picked != whole) chosen.picked = whole;
		Button choose = Press(4, "Check", "", "Choose the whole train", Go(chosen));
		choose.pressed = picked == whole;
		r.buttons.push_back(Grey(choose, standing));
		Input i;
		i.need = Need::Sure; i.question = "Sell " + t.name + " for " + Cash(rail.ValueOf(t)) + "?";
		Button sell = Press(5, "Sell", "", "Sell the whole train for " + Cash(rail.ValueOf(t)), i, [act = Send(ask, {SellAll(ask, Kind::Train, t.id)}, "Sold")](const Given &) { return act; });
		sell.shape = Shape::Danger;
		r.buttons.push_back(Grey(sell, standing));
		yard.rows.push_back(std::move(r));
	}
	s.parts.push_back(std::move(yard));

	/* What to do with the chosen wagons. */
	Part work;
	work.kind = Part::Kind::Buttons;
	work.title = picked.empty() ? "" : Count(int64_t(picked.size())) + (picked.size() == 1 ? " wagon chosen" : " wagons chosen");
	const std::string first = picked.empty() ? "Choose wagons first: click on them." : "";
	const std::vector<Siding::Run> runs = siding.Runs(picked);
	{
		std::string why;
		Act a = Send(ask, NewTrain(ask, siding, picked, why), "A new train");
		a.go = none;
		Button b = Press(20, "Train", "New train", "Put the chosen wagons together as a new train", a);
		b.badge = "Plus";
		work.buttons.push_back(Grey(Grey(b, first), why));
	}
	{
		std::vector<Command> turn;
		for (const Siding::Run &r : runs) { const int32_t at = int32_t(siding.At(r.train, r.cars[0])); turn.push_back(By(ask, TrainCommand{MoveCars{r.train, at, int32_t(r.cars.size()), r.train, at, true}})); }
		work.buttons.push_back(Grey(Press(21, "TurnRound", "Turn round", "The other end to the front", Send(ask, turn)), first));
	}
	{
		std::map<int, std::pair<int, int64_t>> can;
		std::vector<std::array<uint32_t, 3>> cars; ///< Train, place and model.
		for (const Siding::Run &r : runs) for (uint32_t c : r.cars) { const uint32_t at = uint32_t(siding.At(r.train, c)); cars.push_back({r.train, at, rv::ItemOf(rv::ItemOf(rail.trains, r.train).cars, at).model}); }
		for (auto &[train, at, model] : cars) {
			const Model m = ModelOf(Kind::Train, uint16_t(model));
			for (int c = 0; c < CargosEnd(); c++) if (Cargo(c) != NOTHING && m.Takes(Cargo(c))) { can[c].first++; if (rv::ItemOf(rv::ItemOf(rail.trains, train).cars, at).kind != Cargo(c)) can[c].second += e.Cost(m.price / 12, Setting::BuildingCosts); }
		}
		Input i;
		i.need = Need::Pick; i.question = "What must the chosen wagons carry?";
		for (auto &[c, x] : can) {
			Option o{c, IconOf(Cargo(c)), NameOf(Cargo(c)) + (x.first < int(cars.size()) ? ", " + Count(x.first) + (x.first == 1 ? " wagon" : " wagons") : "") + (x.second ? ", " + Cash(x.second) : "")};
			o.why = e.CannotPay(ask.company, x.second); o.enabled = o.why.empty(); o.now = !x.second && x.first == int(cars.size());
			i.options.push_back(o);
		}
		Button b = Press(22, "Refit", "Refit", "Change the chosen wagons for another cargo", i, [ask, cars](const Given &g) {
			std::vector<Command> all;
			for (auto &[train, at, model] : cars) if (ModelOf(Kind::Train, uint16_t(model)).Takes(Cargo(g.number))) all.push_back(By(ask, TrainCommand{Refit{train, Cargo(g.number), int32_t(at)}}));
			return Send(ask, all, "Changed for another cargo");
		});
		Grey(b, first);
		if (i.options.size() < 2) Grey(b, "They can carry only one kind of cargo.");
		work.buttons.push_back(b);
	}
	{
		RealTrain sold;
		sold.day = day;
		std::vector<Command> all;
		/* From the back, so that the places of the others stay the same. */
		for (size_t i = runs.size(); i--;) {
			const int32_t at = int32_t(siding.At(runs[i].train, runs[i].cars[0]));
			all.push_back(By(ask, TrainCommand{SellCars{runs[i].train, at, int32_t(runs[i].cars.size())}}));
			for (size_t k = 0; k < runs[i].cars.size(); k++) sold.cars.push_back(rv::ItemOf(rv::ItemOf(rail.trains, runs[i].train).cars, size_t(at) + k));
		}
		Input i;
		i.need = Need::Sure; i.question = "Sell the chosen wagons for " + Cash(rail.ValueOf(sold)) + "?";
		Act a = Send(ask, all, "Sold");
		a.go = none;
		Button b = Press(23, "Sell", "Sell", "Sell the chosen wagons", i, [a](const Given &) { return a; });
		b.shape = Shape::Danger;
		work.buttons.push_back(Grey(b, first));
	}
	work.buttons.push_back(Grey(Press(24, "Clear", "", "Choose none", Go(none)), ask.picked.empty() ? "Nothing is chosen." : ""));
	s.parts.push_back(std::move(work));
}

static void Others(const World &w, const Ask &ask, const Shed &shed, Sheet &s)
{
	const Dispatch &all = AllOf(w, shed.kind);
	const int32_t day = w.Money()->clock.day;
	Part list;
	list.kind = Part::Kind::Table;
	list.empty = std::string("Nothing stands here. Buy ") + (shed.kind == Kind::Plane ? "an aircraft" : shed.kind == Kind::Ship ? "a ship" : "a vehicle") + ", or send one to this " + ShedWord(shed.kind) + ".";
	list.columns = {Title(ask, 1, "Name", "Road vehicle 1000", false, true), Title(ask, 2, "Model", "Westland Clipper 200", false, false), Title(ask, 3, "Carries", "copper ore", false, false), Title(ask, 4, "Age", "Age 25", true, false, "In years"), Title(ask, 5, "Worth", "$ 1,000,000", true)};
	std::vector<Item> items;
	Each(w, shed.kind, ask.company, [&](Kind k, const Unit &u) {
		if (u.state != TrainState::InDepot || u.depot != shed.id) return;
		Item i{u.id, 0, {}};
		switch (ask.sort) {
			case 2: i.text = all.ModelName(ask.company, ModelsIn(k, u)[0]); break;
			case 3: { const Cargo c = KindOf(u); i.text = c == NOTHING ? "" : SpecOf(c).name; break; }
			case 4: i.number = day - BuiltOf(k, u); break;
			case 5: i.number = double(ValueOf(w, k, u)); break;
			default: i.text = Natural(u.name);
		}
		items.push_back(i);
	});
	Choose(items, ask, ask.sort >= 1 && ask.sort <= 5 && ask.down, list);
	s.from = list.from;
	for (const Item &i : items) {
		const Unit &u = *Find(w, shed.kind, uint32_t(i.key));
		Row r;
		r.key = i.key;
		r.act = Go(About(ask, Window::Vehicle, shed.kind, u.id));
		Cell name = Say(u.name, u.stopped ? Tone::Normal : Tone::Good);
		name.icon = IconOf(shed.kind, u);
		const Cargo carries = KindOf(u);
		Cell cargo = Say(NameOf(carries));
		cargo.icon = IconOf(carries);
		const int32_t age = (day - BuiltOf(shed.kind, u)) / 365;
		r.cells = {name, Say(all.ModelName(ask.company, ModelsIn(shed.kind, u)[0])), cargo, Number(age, Measure::Count, age >= LifeOf(shed.kind, u) - 1 ? Tone::Warning : Tone::Normal), Number(double(ValueOf(w, shed.kind, u)), Measure::Money)};
		r.buttons.push_back(u.stopped ? Grey(Press(1, "Start", "", "Let it drive", Send(ask, {Tell(ask, shed.kind, RunTrain{u.id, true})})), NoGoal(w, shed.kind, u)) : Press(1, "Halt", "", "Keep it here", Send(ask, {Tell(ask, shed.kind, RunTrain{u.id, false})})));
		Button refit = RefitButton(w, ask, shed.kind, u, 3);
		refit.text.clear();
		r.buttons.push_back(refit);
		Input in;
		in.need = Need::Sure; in.question = "Sell " + u.name + " for " + Cash(ValueOf(w, shed.kind, u)) + "?";
		Button sell = Press(5, "Sell", "", "Sell it for " + Cash(ValueOf(w, shed.kind, u)), in, [act = Send(ask, {SellAll(ask, shed.kind, u.id)}, "Sold")](const Given &) { return act; });
		sell.shape = Shape::Danger;
		r.buttons.push_back(Grey(sell, NotStanding(shed.kind, u)));
		list.rows.push_back(std::move(r));
	}
	s.parts.push_back(std::move(list));
}

static Sheet AllSheds(const World &w, const Ask &ask)
{
	Sheet s;
	const Kind kind = Kind(ask.kind);
	std::vector<Shed> sheds = ShedsOf(w, kind, ask.company);
	s.title = "Depots, shipyards and hangars (" + Count(int64_t(sheds.size())) + ")"; s.icon = "Depot"; s.company = ask.company;
	std::map<uint64_t, int> inside;
	Each(w, kind, ask.company, [&](Kind k, const Unit &u) { if (u.state == TrainState::InDepot) inside[KeyOf(k, u.depot)]++; });
	Part kinds;
	kinds.kind = Part::Kind::Buttons;
	static const char *const ICONS[] = {"List", "Train", "Bus", "Ship", "Aircraft"}, *const NAMES[] = {"All", "Trains", "Road vehicles", "Ships", "Aircraft"};
	for (int k = 0; k < 5; k++) { Ask then = About(ask, Window::Shed, Kind(k), 0); then.sort = ask.sort; then.down = ask.down; Button b = Press(1 + k, ICONS[k], NAMES[k], std::string("Depots for ") + Word(Kind(k), true), Go(then)); b.shape = Shape::Tab; b.pressed = kind == Kind(k); kinds.buttons.push_back(b); }
	kinds.buttons.push_back(Search(10, ask, "a depot"));
	s.parts.push_back(kinds);
	Part list;
	list.kind = Part::Kind::Table;
	list.empty = "You have none yet. Build one with the depot tool.";
	list.columns = {Title(ask, 1, "Name", "Little Alderstead depot 2", false, true), Title(ask, 2, "Inside", "Inside", true, false, "How many vehicles are inside now"), Title(ask, 3, "Far away", "12,000 m", true, false, "From where you look now")};
	std::vector<Item> items;
	std::map<uint64_t, const Shed *> of;
	for (const Shed &d : sheds) {
		if (!Found(d.name, ask.find)) continue;
		const uint64_t key = KeyOf(d.kind, d.id);
		of[key] = &d;
		Item i{key, 0, {}};
		if (ask.sort == 2) i.number = inside[key]; else if (ask.sort == 3) i.number = (d.p - ask.eye).Length(); else i.text = Natural(d.name);
		items.push_back(i);
	}
	Choose(items, ask, ask.sort >= 1 && ask.sort <= 3 && ask.down, list);
	s.from = list.from;
	for (const Item &i : items) {
		const Shed &d = *of[i.key];
		Row r;
		r.key = i.key;
		r.act = Go(About(ask, Window::Shed, d.kind, d.id));
		Cell name = Say(d.name);
		name.icon = d.kind == Kind::Ship ? "Shipyard" : d.kind == Kind::Plane ? "Airport" : d.tram ? "Tram" : d.kind == Kind::Road ? "Bus" : "Train";
		/* In steps, so that the window does not change with each step of the camera. */
		r.cells = {name, Number(inside[i.key], Measure::Count, inside[i.key] ? Tone::Normal : Tone::Dim), Number(std::round((d.p - ask.eye).Length() / 500) * 500, Measure::Metres, Tone::Dim)};
		Act show;
		show.look = Look{d.p, 300};
		r.buttons.push_back(Press(1, "Place", "", "Show it", show));
		list.rows.push_back(r);
	}
	s.parts.push_back(std::move(list));
	return s;
}

static const Shed *ShedOf(const std::vector<Shed> &sheds, uint32_t id) { for (const Shed &d : sheds) if (d.id == id) return &d; return nullptr; }

/** Whether the nearest own stop of a depot for road vehicles is one for passengers. */
static bool ForPeople(const World &w, uint8_t company, const Shed &shed)
{
	if (shed.kind != Kind::Road || !w.Stops()) return false;
	const LayoutPtr plan = w.Stops()->Plan();
	double near = 3000;
	bool people = false;
	for (auto &[id, b] : plan->berths) {
		if (b.kind != StopKind::Bus && b.kind != StopKind::Truck) continue;
		if (const auto o = plan->owners.find(b.station); o == plan->owners.end() || o->second != company) continue;
		if (const double far = b.Distance(shed.p); far < near) { near = far; people = b.kind != StopKind::Truck; }
	}
	return people;
}
/** Why a vehicle that stands in a depot cannot leave yet: it would not know where to go. On the way it may always drive on. */
std::string NoGoal(const World &w, Kind kind, const Unit &u)
{
	if (u.state != TrainState::InDepot) return "";
	const auto &lists = AllOf(w, kind).lists;
	const auto l = lists.find(u.list);
	return l != lists.end() && !l->second.orders.empty() ? "" : "First give it orders. It does not know where to go.";
}

Sheet MakeShed(const World &w, const Ask &ask)
{
	Sheet s;
	const Kind kind = Kind(ask.kind);
	if (kind >= Kind::COUNT) { s.gone = true; return s; }
	if (!ask.about) return AllSheds(w, ask);
	s.back = About(ask, Window::Shed, kind, 0);
	const std::vector<Shed> sheds = kind == Kind::All ? std::vector<Shed>{} : ShedsOf(w, kind, ask.company);
	const Shed *d = ShedOf(sheds, ask.about);
	if (!d) { s.gone = true; return s; }
	s.title = d->name; s.company = ask.company; s.icon = kind == Kind::Ship ? "Shipyard" : kind == Kind::Plane ? "Airport" : "Depot";
	Part top;
	top.kind = Part::Kind::Buttons;
	Ask shop = About(ask, Window::Shop, kind, d->id);
	if (ForPeople(w, ask.company, *d)) shop = shop.With(CARGO, int32_t(Cargo::People) + 1); // Beside a bus stop nobody looks for a coal truck. "All cargo" is one click away.
	Button buy = Press(10, "Money", "Buy", std::string("Buy a new ") + (d->tram ? "tram" : Word(kind)), Go(shop));
	buy.shape = Shape::Main;
	top.buttons.push_back(buy);
	std::vector<Command> start, stop;
	int inside = 0;
	Each(w, kind, ask.company, [&](Kind k, const Unit &u) {
		if (u.state != TrainState::InDepot || u.depot != d->id) return;
		inside++;
		const bool ready = kind != Kind::Train || static_cast<const RealTrain &>(u).WhyNot().empty();
		if (u.stopped && ready && NoGoal(w, k, u).empty()) start.push_back(Tell(ask, k, RunTrain{u.id, true}));
		if (!u.stopped) stop.push_back(Tell(ask, k, RunTrain{u.id, false}));
	});
	const bool ready_here = !start.empty(), leaving = !stop.empty();
	Act all = Send(ask, std::move(start)), none = Send(ask, std::move(stop)); // Moved: a large depot has thousands of them.
	all.each = none.each = true;
	top.buttons.push_back(Grey(Press(11, "Start", "Start all", "Everything that is ready leaves", std::move(all)), !ready_here ? (inside ? "Nothing here is ready to leave." : "Nothing stands here.") : ""));
	top.buttons.push_back(Grey(Press(12, "Halt", "Stop all", "Keep everything here", std::move(none)), !leaving ? "Nothing here is about to leave." : ""));
	if (kind != Kind::Plane) {
		Input i;
		i.need = Need::Text; i.question = "New name"; i.text = d->name; i.filled = true;
		top.buttons.push_back(Press(13, "Edit", "Rename", "Give it another name", i, [ask, kind, id = d->id](const Given &g) { return Send(ask, {Tell(ask, kind, NameMark{id, g.text})}); }));
	}
	if (kind == Kind::Ship) if (std::optional<Button> dig = DeepenFor(w, ask, rv::Deepen{0, d->id, 0})) top.buttons.push_back(std::move(*dig));
	{
		/* Copy one from outside. */
		Input i;
		i.need = Need::Vehicle; i.number = int64_t(kind); i.question = std::string("Copy which ") + Word(kind) + "? Click on it, or choose. The new one stands here";
		std::vector<Item> units;
		Each(w, kind, ask.company, [&](Kind, const Unit &u) { if (kind != Kind::Road || static_cast<const RoadVehicle &>(u).Model().tram == d->tram) units.push_back({u.id, 0, Natural(u.name)}); });
		const size_t shown = std::min<size_t>(units.size(), 300); // Sorting thousands for a list that shows 300 costs too much.
		std::partial_sort(units.begin(), units.begin() + std::ptrdiff_t(shown), units.end(), [](const Item &a, const Item &b) { return a.text < b.text; });
		units.resize(shown);
		for (const Item &x : units) { const Unit &u = *Find(w, kind, uint32_t(x.key)); int64_t price = 0; for (uint16_t m : ModelsIn(kind, u)) price += w.Money()->Cost(ModelOf(kind, m).price, Setting::BuildingCosts); std::string gone; for (uint16_t m : ModelsIn(kind, u)) if (gone.empty()) gone = NotHere(w, ask.company, *d, m); if (gone.empty()) gone = w.Money()->CannotPay(ask.company, price); i.options.push_back({int64_t(u.id), IconOf(kind, u), u.name + ", " + Cash(price), gone.empty(), gone}); }
		for (int share = 0; share < 2; share++) {
			Button b = Press(15 + share, share ? "Shared" : "Copy", share ? "Copy, same orders" : "Copy", share ? "Buy one as another that you have, and share its orders" : "Buy one as another that you have, with the same orders in a list of its own", i, [ask, kind, shed = d->id, share](const Given &g) {
				Act a = Send(ask, {CopyOf(ask, kind, g.id ? g.id : uint32_t(g.number), shed, share != 0)}, "Bought. It waits for you to start it");
				return a;
			});
			top.buttons.push_back(Grey(b, i.options.empty() ? std::string("You have no ") + (d->tram ? "tram" : Word(kind)) + " to copy yet." : ""));
		}
	}
	{
		std::vector<Command> renew, sell;
		int64_t cost = 0, worth = 0;
		int moving = 0;
		Each(w, kind, ask.company, [&](Kind k, const Unit &u) {
			if (u.state != TrainState::InDepot || u.depot != d->id) return;
			if (!NotStanding(k, u).empty()) { moving++; return; }
			worth += ValueOf(w, k, u); sell.push_back(SellAll(ask, k, u.id));
			if (const int64_t c = RenewCost(w, k, u)) { cost += c; renew.push_back(Tell(ask, k, RenewNow{u.id})); }
		});
		const std::string none = !inside ? "Nothing stands here." : "Stop them first.";
		const size_t many = sell.size();
		auto sure = [&](int32_t id, const char *icon, std::string text, std::string tip, std::string question, std::vector<Command> commands, std::string done) {
			Input i;
			i.need = Need::Sure; i.question = std::move(question);
			Act a = Send(ask, std::move(commands), std::move(done));
			a.each = true;
			return Press(id, icon, std::move(text), std::move(tip), i, [a = std::move(a)](const Given &) { return a; });
		};
		const bool nothing = renew.empty();
		const size_t old = renew.size(); // Before they are moved away.
		Button now = sure(17, "Renew", "Renew all", "Everything that stands here becomes new now, or another model where a rule for replacement says so", "Renew " + Count(int64_t(old)) + " " + Word(kind, old != 1) + " for about " + Cash(cost) + "?", std::move(renew), "Renewed");
		top.buttons.push_back(Grey(Grey(Grey(std::move(now), many ? "" : none), nothing ? "They are all new, or their models are not for sale any more." : ""), w.Money()->CannotPay(ask.company, cost)));
		Button away = sure(18, "Sell", "Sell all", "Sell everything that stands here", "Sell " + Count(int64_t(many)) + " " + Word(kind, many != 1) + " for " + Cash(worth) + "?" + (moving ? " Those that are about to leave stay." : ""), std::move(sell), "Sold");
		away.shape = Shape::Danger;
		top.buttons.push_back(Grey(std::move(away), many ? "" : none));
	}
	{
		int64_t many = 0;
		const Dispatch &them = AllOf(w, kind);
		std::set<uint32_t> lists;
		for (auto &[id, l] : them.lists) if (l.company == ask.company) for (const Order &o : l.orders) if (o.kind == OrderKind::Depot && o.target == d->id) lists.insert(id);
		if (!lists.empty()) Each(w, kind, ask.company, [&](Kind, const Unit &u) { many += lists.contains(u.list); });
		top.buttons.push_back(Grey(Press(19, "Orders", Count(many) + " come here", "The vehicles that have this place in their orders", Go(About(ask, Window::Fleet, kind, 0).With(4, int32_t(d->id)))), many ? "" : "Nobody has this place in their orders."));
	}
	Act show;
	show.look = Look{d->p, 300};
	top.buttons.push_back(Press(14, "Place", "Show", "Show it on the map", show));
	s.parts.push_back(std::move(top));
	if (kind == Kind::Train) Trains(w, ask, *d, s); else Others(w, ask, *d, s);
	return s;
}

/* ---------------------------------------------------------------- The shop */


std::string NotHere(const World &w, uint8_t company, const Shed &d, uint16_t n)
{
	const Model m = ModelOf(d.kind, n);
	const Dispatch &all = AllOf(w, d.kind);
	const std::string name = "The " + all.ModelName(company, n);
	if (!all.Sells(company, n, w.Money()->Today().year)) return name + " is not for sale now.";
	if (d.kind == Kind::Train) {
		const NetworkPtr net = w.Net();
		const Node *node = net->GetNode(rv::ItemOf(w.Rail()->Plan()->depots, d.id).node);
		if (!node || node->edges.empty()) return "";
		const Rail track = net->GetEdge(node->edges[0])->rail;
		if (Carries(track, m.needs)) return "";
		return m.needs == Rail::Electric && SpecOf(track).like == Rail::Plain ? name + " needs wires above the track of this depot." : name + " runs on another kind of track: " + SpecOf(m.needs).name + ".";
	}
	if (d.kind == Kind::Road && m.tram != d.tram) return m.tram ? "Trams need a tram depot." : "This depot is only for trams.";
	if (d.kind == Kind::Ship) {
		const ShipSize &size = ShipModels()[n].size;
		if (!w.Fleet()->HasSea(size)) return "";
		const Sea *sea = w.Fleet()->SeaOf(size);
		if (!sea || sea->Nearest(rv::ItemOf(w.Fleet()->Harbour()->yards, d.id).Gate(), 40) < 0) return "The water at this shipyard is too shallow or too narrow for it.";
	}
	if (d.kind == Kind::Plane) {
		const PlaneModel &p = PlaneModels()[n];
		const Airport &field = rv::ItemOf(w.Stops()->Plan()->slabs, d.id).field;
		if (!p.Rises() && !field.runways) return "Only helicopters can use this field.";
		if (!Fits(FieldOf(field.size), p.span / 10.0, p.length / 10.0)) return "It is too large for the stands of this airport.";
	}
	return "";
}

Sheet MakeShop(const World &w, const Ask &given)
{
	Sheet s;
	Ask ask = given;
	const Kind kind = Kind(ask.kind);
	const std::vector<Shed> sheds = kind == Kind::All || kind >= Kind::COUNT ? std::vector<Shed>{} : ShedsOf(w, kind, ask.company);
	const Shed *d = ShedOf(sheds, ask.about);
	s.back = About(ask, Window::Shed, kind, ask.about);
	if (!d) { s.gone = true; return s; }
	const bool train = kind == Kind::Train;
	const Economy &e = *w.Money();
	const Dispatch &all = AllOf(w, kind);
	const int32_t year = e.Today().year;
	const auto seen = [&](uint16_t n) {
		Ride r{kind == Kind::Train ? Good::Train : kind == Kind::Road ? Good::Road : kind == Kind::Ship ? Good::Ship : Good::Aircraft, n, {}, w.Map() && w.Map()->Choices().climate == Climate::Toy};
		if (const auto me = e.companies.find(ask.company); me != e.companies.end()) {
			const auto own = me->second.liveries.find(LiveryOf(r.kind, n));
			r.colours = own != me->second.liveries.end() ? own->second : me->second.colours;
		}
		return r;
	};
	const Unit *into = train && ask.other ? Find(w, kind, ask.other) : nullptr;
	if (into && (into->company != ask.company || into->depot != d->id || into->state != TrainState::InDepot)) into = nullptr;
	s.title = into ? "More wagons for " + into->name : std::string("Buy a ") + (d->tram ? "tram" : kind == Kind::Road ? "bus or truck" : train ? "train" : Word(kind));
	if (kind == Kind::Plane) s.title = "Buy an aircraft";
	s.icon = "Money"; s.company = ask.company;
	const Cargo cargo = ask.Filter(CARGO) > 0 ? Cargo(ask.Filter(CARGO) - 1) : NOTHING;

	std::vector<Item> items;
	uint64_t used = 0;
	int hidden = 0;
	for (size_t i = 0; i < ModelsOf(kind); i++) {
		const uint16_t n = uint16_t(i);
		if (!all.Sells(ask.company, n, year)) continue;
		const Model m = ModelOf(kind, n);
		if (kind == Kind::Road && m.tram != d->tram) continue;
		/* The second half of a fixed set is sold with the first. */
		if (m.partner >= 0 && m.partner < int32_t(i)) continue;
		if (all.Hidden(ask.company, n)) { hidden++; if (!ask.Filter(HIDDEN)) continue; }
		for (int c = 0; c < std::min(64, CargosEnd()); c++) if (Cargo(c) != NOTHING && m.Takes(Cargo(c))) used |= 1ull << c;
		if (train && ask.Filter(WHAT) && (ask.Filter(WHAT) == 1) != m.leads) continue;
		if (cargo != NOTHING && !m.Takes(cargo) && !(train && m.leads)) continue;
		if (!Found(all.ModelName(ask.company, n), ask.find)) continue;
		Item it{i, 0, {}};
		switch (ask.sort) {
			case 1: it.text = Natural(all.ModelName(ask.company, n)); break;
			case 2: it.number = double(m.price); break;
			case 3: it.number = m.kmh; break;
			case 4: it.number = train && m.leads ? m.power : m.room; break;
			case 5: it.number = double(m.running); break;
			case 6: it.number = m.from; break;
			case 7: it.number = m.leads ? m.reliability : -1; break;
			case 8: it.number = m.pull; break;
			case 9: it.number = m.running > 0 ? double(m.power) / double(m.running) : 0; break;
			case 10: it.number = m.range; break;
			default: it.number = train && !m.leads ? 1 : 0; it.text = std::to_string(100000 - m.from); // Engines first, and the newest first.
		}
		items.push_back(it);
	}
	Part sieve;
	sieve.kind = Part::Kind::Buttons;
	if (train) sieve.buttons.push_back(Choice(1, ask, WHAT, "Filter", "Everything", "What to show", {{0, "", "Everything"}, {1, "Train", "Engines"}, {2, "Wagon", "Wagons"}}));
	std::vector<Option> cargos{{0, "", "All cargo"}};
	for (int c = 0; c < std::min(64, CargosEnd()); c++) if (used >> c & 1) cargos.push_back({c + 1, IconOf(Cargo(c)), NameOf(Cargo(c))});
	sieve.buttons.push_back(Choice(2, ask, CARGO, "Goods", "All cargo", "For which cargo", cargos));
	sieve.buttons.push_back(Search(3, ask, "a model"));
	Button show = Press(4, ask.Filter(HIDDEN) ? "Seen" : "Hidden", "Hidden ones", Count(hidden) + (hidden == 1 ? " model is hidden" : " models are hidden"), Go(ask.With(HIDDEN, !ask.Filter(HIDDEN))));
	show.pressed = ask.Filter(HIDDEN) != 0;
	if (!hidden && !show.pressed) Grey(show, "You have hidden no models here.");
	sieve.buttons.push_back(show);
	{
		Input i;
		i.need = Need::Pick; i.question = "Sort by what?";
		i.options = {{0, "Sort", "Engines first, the newest first"}, {1, "Sign", "Name"}, {2, "Money", "Price"}, {3, "Speed", "Top speed"}, {4, "Goods", train ? "Power, or room" : "Room"}, {5, "Calendar", "What it costs in a year"}, {6, "Age", "Year of introduction"}, {7, "Service", "Reliability"}};
		if (train) i.options.push_back({8, "Weight", "Pulling force"});
		if (train || kind == Kind::Road) i.options.push_back({9, "Power", "Power for what it costs in a year"});
		if (kind == Kind::Plane) i.options.push_back({10, "Place", "How far it flies"});
		for (Option &o : i.options) o.now = o.value == ask.sort;
		sieve.buttons.push_back(Press(6, "Sort", "Sort", "Sort the models. Choose the same once more for the other way round", i, [ask](const Given &g) { Ask then = ask; then.down = g.number == ask.sort ? !ask.down : g.number > 2 && g.number != 5; then.sort = int32_t(g.number); then.from = 0; return Go(then); }));
	}
	sieve.buttons.push_back(Press(5, "List", "All models", "New models, names, and which ones to hide", Go(About(ask, Window::Models, kind, 0))));
	s.parts.push_back(std::move(sieve));

	Part list;
	list.kind = Part::Kind::Table;
	list.empty = "Nothing fits this choice.";
	list.columns = {Title(ask, 1, "Model", "Westland Clipper 200", false, true), Title(ask, 2, "Price", "$ 1,000,000", true), Title(ask, 3, "Speed", "300 km/h", true), Title(ask, 4, train ? "Power or room" : "Room", "Power or room", true), Title(ask, 5, "In a year", "$ 100,000", true, false, "What it costs in a year")};
	static const char *const MORE[] = {"Since", "Reliable", "Pulls", "Power for cost", "Flies"};
	const bool more_of = ask.sort >= 6 && ask.sort <= 10;
	if (more_of) list.columns.push_back(Title(ask, ask.sort, MORE[ask.sort - 6], "12,000 km", true));
	int shown = ask.Filter(SHOWN) - 1;
	if (std::none_of(items.begin(), items.end(), [&](const Item &i) { return int(i.key) == shown; })) shown = -1; // Who asks for mail must not buy the bus from before by mistake.
	/* Without a wish the order above, not that of the number of the column. */
	Choose(items, ask, ask.sort >= 1 && ask.sort <= 10 && ask.down, list);
	s.from = list.from;
	if (shown < 0) shown = items.empty() ? -1 : int(items[0].key);
	for (const Item &i : items) {
		const uint16_t n = uint16_t(i.key);
		const Model m = ModelOf(kind, n);
		const std::string no = NotHere(w, ask.company, *d, n);
		Row r;
		r.key = i.key; r.picked = int(n) == shown;
		Ask then = ask;
		then.filter.resize(std::max<size_t>(then.filter.size(), BASKET)); then.filter[SHOWN] = n + 1;
		r.act = Go(then);
		Cell name = Say(all.ModelName(ask.company, n), no.empty() ? Tone::Normal : Tone::Dim);
		name.icon = m.icon; name.tip = no.empty() ? m.about : no;
		name.ride = seen(n);
		const int64_t price = e.Cost(m.price, Setting::BuildingCosts) + (m.partner >= 0 ? e.Cost(ModelOf(kind, uint16_t(m.partner)).price, Setting::BuildingCosts) : 0);
		Cell power = train && m.leads ? Say(Count(m.power) + " kW") : Number(m.room + (m.partner >= 0 ? ModelOf(kind, uint16_t(m.partner)).room : 0), Measure::Count);
		power.number = train && m.leads ? m.power : m.room; power.measure = Measure::Count;
		Cell speed = m.kmh ? Number(m.kmh, Measure::Speed) : Say("any");
		speed.measure = Measure::Speed;
		r.cells = {name, Number(double(price), Measure::Money, e.CannotPay(ask.company, price).empty() ? Tone::Normal : Tone::Bad), speed, power, Number(double(e.Cost(m.running, Setting::RunningCosts)), Measure::Money)};
		if (more_of) r.cells.push_back(ask.sort == 6 ? Say(std::to_string(m.from)) : ask.sort == 7 ? (m.leads ? Number(m.reliability / 1000.0, Measure::Percent) : Say("")) : ask.sort == 8 ? Say(m.pull ? Count(m.pull) + " kN" : "") : ask.sort == 9 ? Say(m.power && m.running > 0 ? std::to_string(std::lround(double(m.power) * 100000 / double(m.running))) + " W" : "") : Number(m.range, Measure::Metres));
		if (more_of && ask.sort == 9) r.cells.back().tip = "For each dollar that it costs in a year";
		r.buttons.push_back(Rename(ask, 1, name.text, "Give this model a name of your own", [ask, kind, n](const std::string &text) { return Tell(ask, kind, NameModel{n, text}); }));
		r.buttons.back().text.clear();
		const bool unseen = all.Hidden(ask.company, n);
		Button hide = Press(2, unseen ? "Hidden" : "Seen", "", unseen ? "Show it again when you buy" : "Hide it when you buy", Send(ask, {Tell(ask, kind, HideModel{n, !unseen})}));
		hide.pressed = unseen;
		r.buttons.push_back(hide);
		list.rows.push_back(std::move(r));
	}
	s.parts.push_back(std::move(list));

	auto price_of = [&](uint16_t n) { const Model m = ModelOf(kind, n); return e.Cost(m.price, Setting::BuildingCosts) + (m.partner >= 0 ? e.Cost(ModelOf(kind, uint16_t(m.partner)).price, Setting::BuildingCosts) : 0); };
	if (shown >= 0) {
		const uint16_t n = uint16_t(shown);
		const Model m = ModelOf(kind, n);
		Part facts;
		facts.kind = Part::Kind::Facts; facts.title = all.ModelName(ask.company, n);
		facts.rows.push_back(Fact("About", Say(m.about)));
		facts.rows.back().cells[1].ride = seen(n);
		if (all.ModelName(ask.company, n) != m.name) facts.rows.push_back(Fact("Made as", Say(m.name)));
		if (m.kmh) facts.rows.push_back(Fact("Highest speed", Number(m.kmh, Measure::Speed)));
		if (m.power) facts.rows.push_back(Fact("Power", Say(Count(m.power) + " kW" + (m.pull ? ", pulls " + Count(m.pull) + " kN" : ""))));
		if (m.tonnes) facts.rows.push_back(Fact("Weight", Number(m.tonnes, Measure::Tonnes)));
		if (m.room) {
			const Cargo load = cargo != NOTHING && m.Takes(cargo) ? cargo : m.load;
			std::string takes;
			for (int c = 0; c < CargosEnd(); c++) if (Cargo(c) != NOTHING && Cargo(c) != load && m.Takes(Cargo(c))) takes += (takes.empty() ? "" : ", ") + std::string(SpecOf(Cargo(c)).name);
			Row r = Fact("Room", Say(CargoText(RoomOf(kind, n, load), load) + (m.mail ? " and " + Count(m.mail) + " bags of mail" : "")));
			r.cells[1].icon = IconOf(load);
			facts.rows.push_back(r);
			if (!takes.empty()) facts.rows.push_back(Fact("Also for", Say(takes)));
		}
		facts.rows.push_back(Fact("Length", Say(std::to_string(m.length / 10) + "." + std::to_string(m.length % 10) + " m")));
		if (m.runway) facts.rows.push_back(Fact("Needs a runway of", Number(m.runway, Measure::Metres)));
		if (m.range) facts.rows.push_back(Fact("Flies as far as", Number(m.range, Measure::Metres)));
		if (m.tram) facts.rows.push_back(Fact("Cabs", m.cab ? Say("at both ends: it goes back where the rails end") : Say("one: it needs a loop or a yard with bays at the end", Tone::Warning)));
		if (m.leads) facts.rows.push_back(Fact("Reliable", Number(m.reliability / 1000.0, Measure::Percent)));
		facts.rows.push_back(Fact("Lasts about", Number(m.life, Measure::Years)));
		facts.rows.push_back(Fact("Sold", Say("from " + std::to_string(m.from) + (m.until < 3000 ? " until " + std::to_string(m.until) : ""))));
		if (std::string no = NotHere(w, ask.company, *d, n); !no.empty()) facts.rows.push_back(Fact("Not here", Say(no, Tone::Bad)));
		s.parts.push_back(std::move(facts));
	}

	int owned = 0;
	Each(w, kind, ask.company, [&](Kind, const Unit &) { owned++; });
	const int32_t most = std::min(e.settings[kind == Kind::Train ? Setting::MostTrains : kind == Kind::Road ? Setting::MostRoadVehicles : kind == Kind::Ship ? Setting::MostShips : Setting::MostAircraft], kind == Kind::Train ? w.Rail()->most_trains : kind == Kind::Road ? w.Roads()->most_vehicles : kind == Kind::Ship ? w.Fleet()->most_ships : 1 << 30);
	const std::string full = !into && owned >= most ? "You have " + Count(owned) + " " + Word(kind, true) + ". More are not allowed in this game." : "";
	Part buy;
	buy.kind = Part::Kind::Buttons;
	const std::string no = shown < 0 ? "Choose a model first." : NotHere(w, ask.company, *d, uint16_t(shown));
	if (!train) {
		Input i;
		Act a;
		const uint32_t shed = d->id;
		const uint16_t n = uint16_t(std::max(shown, 0));
		auto command = [ask, kind, shed, n](Cargo c) { return kind == Kind::Road ? By(ask, TrafficCommand{BuyRoad{shed, n, c}}) : kind == Kind::Ship ? By(ask, ShipCommand{BuyShip{shed, n, c}}) : By(ask, PlaneCommand{BuyPlane{shed, n, c}}); };
		auto bought = [ask, kind, command](Cargo c) { Act x = Send(ask, {command(c)}, "Bought. Give it orders, and start it"); x.go = About(ask, Window::Vehicle, kind, 0); x.about_new = true; return x; };
		/* With a cargo in the filter it is bought for that. */
		const Model m = ModelOf(kind, n);
		const Cargo with = cargo != NOTHING && cargo != m.load && m.Takes(cargo) ? cargo : NOTHING;
		Button b = Press(10, "Money", "Buy", shown < 0 ? "Buy it" : "Buy the " + all.ModelName(ask.company, n) + (with != NOTHING ? std::string(" for ") + SpecOf(with).name : "") + ", " + Cash(price_of(n)), bought(with));
		b.shape = Shape::Main;
		Grey(Grey(b, no), full);
		if (shown >= 0) Grey(b, e.CannotPay(ask.company, price_of(n)));
		buy.buttons.push_back(b);
	} else {
		/* A train is put together first, and then bought at once. */
		std::vector<uint16_t> basket;
		for (size_t i = BASKET; i < ask.filter.size(); i++) if (ask.filter[i] > 0 && size_t(ask.filter[i]) <= ModelsOf(kind)) basket.push_back(uint16_t(ask.filter[i] - 1));
		Ask more = ask;
		more.filter.resize(std::max<size_t>(more.filter.size(), BASKET));
		if (shown >= 0) more.filter.push_back(shown + 1);
		const int32_t had = into ? int32_t(std::lround(static_cast<const RealTrain *>(into)->made.length * 10)) : 0;
		auto length = [&](uint16_t n) { const Model m = ModelOf(kind, n); return m.length + (m.partner >= 0 ? ModelOf(kind, uint16_t(m.partner)).length : 0); };
		int32_t long_now = had;
		int64_t cost = 0;
		int32_t power = 0, kmh = 0;
		for (uint16_t n : basket) { const Model m = ModelOf(kind, n); long_now += length(n); cost += price_of(n); power += m.power + (m.partner >= 0 ? ModelOf(kind, uint16_t(m.partner)).power : 0); if (m.kmh) kmh = kmh ? std::min(kmh, m.kmh) : m.kmh; }
		const int32_t longest = e.settings[Setting::TrainLength] * 10;
		Button add = Press(10, "Plus", "Add", "Put it at the end of the new train", Go(more));
		Grey(add, no);
		if (shown >= 0 && long_now + length(uint16_t(shown)) > longest) Grey(add, "The train would be too long. The longest one is " + Count(longest / 10) + " m.");
		if (basket.size() >= 100) Grey(add, "This is enough for one time.");
		buy.buttons.push_back(add);
		Act a = Send(ask, {By(ask, TrainCommand{BuyTrain{d->id, basket, into ? into->id : 0}})}, "Bought");
		a.go = About(ask, Window::Shed, kind, d->id);
		/* With a cargo in the filter its wagons are changed for that at once, as with the other vehicles. */
		if (bool other = false; cargo != NOTHING && !into) {
			for (uint16_t n : basket) if (const Model m = ModelOf(kind, n); !m.leads && m.load != cargo && m.Takes(cargo)) other = true;
			if (other) a.with_new = [ask, kind, cargo](uint32_t id) { return std::vector<Command>{RefitFor(ask, kind, id, cargo)}; };
		}
		Button b = Press(11, "Money", "Buy", basket.empty() ? "Buy the train" : "Buy it for " + Cash(cost), a);
		b.shape = Shape::Main;
		if (basket.empty()) Grey(b, "Add an engine and wagons first.");
		for (uint16_t n : basket) Grey(b, NotHere(w, ask.company, *d, n));
		if (into) Grey(b, NotStanding(kind, *into));
		buy.buttons.push_back(Grey(Grey(b, full), e.CannotPay(ask.company, cost)));
		Ask empty = ask;
		if (empty.filter.size() > BASKET) empty.filter.resize(BASKET);
		buy.buttons.push_back(Grey(Press(12, "Clear", "", "Begin again", Go(empty)), basket.empty() ? "Nothing was added yet." : ""));
		Part strip;
		strip.kind = Part::Kind::Strip;
		strip.title = into ? "To be added to " + into->name : "The new train";
		strip.empty = "Choose a model above and add it. An engine first, then the wagons.";
		if (!basket.empty()) {
			Row r;
			r.key = 1;
			r.cells.push_back(Say(Count((long_now + 5) / 10) + " m, " + (power ? Count(power) + " kW, " : "") + Cash(cost)));
			for (size_t i = 0; i < basket.size(); i++) {
				const Model m = ModelOf(kind, basket[i]);
				Cell c = Say(all.ModelName(ask.company, basket[i]));
				c.icon = m.icon; c.key = i + 1; c.length = length(basket[i]); c.tip = "Click to take it out again";
				Ask less = ask;
				size_t at = BASKET, seen = 0;
				for (; at < less.filter.size(); at++) if (less.filter[at] > 0 && size_t(less.filter[at]) <= ModelsOf(kind) && seen++ == i) break;
				if (at < less.filter.size()) less.filter.erase(less.filter.begin() + std::ptrdiff_t(at));
				c.act = Go(less);
				r.cells.push_back(c);
			}
			strip.rows.push_back(r);
			strip.total = 1;
		}
		s.parts.push_back(std::move(strip));
	}
	s.parts.push_back(std::move(buy));
	return s;
}

} // namespace rvui
