// Riverfold: all settings of a game, in groups. The same window before a game and during it.
#include "knobs.h"
#include "rv/tuning.h"
#include <algorithm>

namespace rvui {

using namespace rv;
using Shown = Knob::Shown;

namespace {
struct Form { Setting which; SettingsTab tab; Shown shown; int32_t step = 1; std::vector<const char *> words{}; };
}
/** The rules explain numbers. Here they are words already, or have their unit. */
static std::string HelpOf(Setting which)
{
	switch (which) {
		case Setting::LastYear: return "The final result is shown after this year. You can go on after it.";
		case Setting::DayLength: return "How fast the calendar runs. Money and vehicles go on as usual.";
		case Setting::StartLoan: return "What a new company has borrowed.";
		case Setting::MostLoan: return "It rises with the costs.";
		case Setting::Interest: return "For each year.";
		case Setting::Walking: return "How people reach a station. Not over tracks: it needs an entrance on each side.";
		case Setting::AirportRule: return "As many as you like, only as much noise as a town bears, or a fixed number for each town.";
		case Setting::LevelCrossings: return "Whether new roads and tracks may cross at the same height. Otherwise only with a bridge or a tunnel.";
		case Setting::Flooding: return "Water runs into low land when its bank is dug away.";
		case Setting::RivalNature: return "What new rivals build.";
		default: return SpecOf(which).help;
	}
}
/** In the order of the window. */
static const std::vector<Form> &Forms()
{
	using T = SettingsTab;
	static const std::vector<Form> all = {
		{Setting::FirstYear, T::Game, Shown::Year}, {Setting::LastYear, T::Game, Shown::Year}, {Setting::DayLength, T::Game, Shown::Pace},
		{Setting::Climate, T::Game, Shown::Words, 1, {"Mild", "North", "South", "Toy world"}},
		{Setting::Unlimited, T::Game, Shown::Switch}, {Setting::Creative, T::Game, Shown::Switch},
		{Setting::StartLoan, T::Money, Shown::Thousands, 250}, {Setting::MostLoan, T::Money, Shown::Thousands, 250}, {Setting::Interest, T::Money, Shown::Hundredths, 25},
		{Setting::BuildingCosts, T::Money, Shown::Percent, 10}, {Setting::RunningCosts, T::Money, Shown::Percent, 10},
		{Setting::Inflation, T::Money, Shown::Switch}, {Setting::Recessions, T::Money, Shown::Switch}, {Setting::NetworkCosts, T::Money, Shown::Switch},
		{Setting::Subsidies, T::Money, Shown::Switch}, {Setting::SubsidyFactor, T::Money, Shown::Percent, 50}, {Setting::SubsidyYears, T::Money, Shown::Count}, {Setting::BuyHealthy, T::Money, Shown::Switch},
		{Setting::Industries, T::Land, Shown::Percent, 10}, {Setting::Production, T::Land, Shown::Words, 1, {"Frozen", "Smooth", "Lively"}}, {Setting::Founding, T::Land, Shown::Words, 1, {"No", "Choose a place", "Search for mines", "Both"}},
		{Setting::Disasters, T::Land, Shown::Switch}, {Setting::Flooding, T::Land, Shown::Switch},
		{Setting::Councils, T::Towns, Shown::Words, 1, {"Friendly", "Normal", "Strict"}}, {Setting::AirportRule, T::Towns, Shown::Words, 1, {"No limit", "By noise", "A number"}}, {Setting::AirportsPerTown, T::Towns, Shown::Count},
		{Setting::LevelCrossings, T::Roads, Shown::Switch}, {Setting::StopsForAll, T::Roads, Shown::Switch}, {Setting::Walking, T::Roads, Shown::Words, 1, {"Straight ahead", "Not over water", "Not over tracks"}}, {Setting::SharedLoading, T::Roads, Shown::Switch}, {Setting::MostRoadVehicles, T::Roads, Shown::Count, 50},
		{Setting::Breakdowns, T::Trains, Shown::Words, 1, {"None", "Few", "Many"}}, {Setting::TrainLength, T::Trains, Shown::Metres, 20}, {Setting::TrainWeight, T::Trains, Shown::Percent, 5}, {Setting::TrainHills, T::Trains, Shown::Percent, 10}, {Setting::SlowWagons, T::Trains, Shown::Switch}, {Setting::MostTrains, T::Trains, Shown::Count, 50},
		{Setting::AirPace, T::Others, Shown::Count}, {Setting::AirAccidents, T::Others, Shown::Words, 1, {"Never", "Rare", "As the risk is"}}, {Setting::AirRange, T::Others, Shown::Switch}, {Setting::MostAircraft, T::Others, Shown::Count, 50}, {Setting::MostShips, T::Others, Shown::Count, 50},
		{Setting::Rivals, T::Rivals, Shown::Count}, {Setting::RivalMonths, T::Rivals, Shown::Count}, {Setting::RivalSkill, T::Rivals, Shown::Words, 1, {"Careless", "Normal", "Sharp"}}, {Setting::RivalNature, T::Rivals, Shown::Words, 1, {"All kinds", "Buses in towns", "Buses between towns", "Trucks", "Trains", "Ships", "Aircraft"}},
	};
	return all;
}

std::vector<Knob> KnobsOf(const World *w, const Settings &settings, const TownRules &towns, const Ask &ask)
{
	std::vector<Knob> out;
	const std::string guest = ask.host ? "" : ONLY_HOST;
	auto same = [&](Setting s, int32_t v) { return settings[s] == v; };
	for (const Form &f : Forms()) {
		const SettingSpec &spec = SpecOf(f.which);
		Knob k;
		k.id = int32_t(f.which) + 1; k.tab = f.tab; k.name = spec.name; k.help = HelpOf(f.which);
		k.value = settings[f.which]; k.least = spec.least; k.most = spec.most; k.normal = spec.level[1]; k.step = f.step; k.shown = f.shown; k.words = f.words;
		k.set = [ask, which = f.which](int32_t v) { return By(ask, EconomyCommand{ChangeSetting{which, v}}); };
		if (w && !spec.later) k.why = "This is chosen before a game begins.";
		else if (!guest.empty()) k.why = guest;
		else if (f.which == Setting::AirportsPerTown && !same(Setting::AirportRule, 2)) k.why = "Only when airports near towns are a number.";
		else if ((f.which == Setting::SubsidyFactor || f.which == Setting::SubsidyYears) && same(Setting::Subsidies, 0)) k.why = "There are no subsidies.";
		else if (f.which == Setting::Climate) k.why = "The climate is chosen with the map.";
		out.push_back(std::move(k));
	}
	/* What the towns keep. */
	auto town = [&](int32_t id, const char *name, const char *help, int32_t value, int32_t normal, std::vector<const char *> words, void (*put)(TownRules &, int32_t)) {
		Knob k;
		k.id = id; k.tab = SettingsTab::Towns; k.name = name; k.help = help; k.value = value; k.normal = normal; k.why = guest;
		k.shown = words.empty() ? Shown::Switch : Shown::Words; k.most = words.empty() ? 1 : int32_t(words.size()) - 1; k.words = std::move(words);
		k.set = [ask, towns, put](int32_t v) { TownRules r = towns; put(r, v); return By(ask, TownCommand{ChangeTownRules{r}}); };
		out.push_back(std::move(k));
	};
	const TownRules normal;
	town(100, "Growth of towns", "How quickly towns grow when they are served well.", towns.growth, normal.growth, {"Not at all", "Slow", "Normal", "Fast", "Very fast"}, [](TownRules &r, int32_t v) { r.growth = v; });
	town(101, "Streets of towns", "The pattern in which new streets are laid.", int32_t(towns.pattern), int32_t(normal.pattern), {"Loose", "Joined", "Small blocks", "Large blocks"}, [](TownRules &r, int32_t v) { r.pattern = Pattern(v); });
	town(102, "Towns build streets", "Otherwise only players do.", towns.streets, normal.streets, {}, [](TownRules &r, int32_t v) { r.streets = uint8_t(v); });
	town(103, "Streets over tracks", "Whether new streets of towns may cross a track.", towns.crossings, normal.crossings, {}, [](TownRules &r, int32_t v) { r.crossings = uint8_t(v); });
	town(104, "New towns by companies", "Whether companies may found towns.", towns.founding, normal.founding, {}, [](TownRules &r, int32_t v) { r.founding = uint8_t(v); });
	/* What only a world has. */
	if (w && w->Roads() && w->Rail() && w->Stops()) {
		auto more = [&](int32_t id, SettingsTab tab, const char *name, const char *help, int32_t value, int32_t usual, auto put) -> Knob & {
			Knob k;
			k.id = id; k.tab = tab; k.name = name; k.help = help; k.value = value; k.normal = usual; k.why = guest;
			k.set = [ask, put](int32_t v) -> rv::Command { return By(ask, put(v)); };
			out.push_back(std::move(k));
			return out.back();
		};
		Knob &cars = more(110, SettingsTab::Roads, "Private cars", "Per cent of the usual number.", w->Roads()->cars_percent, 100, [](int32_t v) { return TrafficCommand{CarsRule{v}}; });
		cars.most = 300; cars.step = 10; cars.shown = Shown::Percent;
		Knob &side = more(111, SettingsTab::Roads, "Drive on the left", "Only while there are no vehicles.", w->Roads()->Plan()->left_hand, 0, [](int32_t v) { return DriveSide{v != 0}; });
		if (side.why.empty() && !w->Roads()->vehicles.empty()) side.why = "There are vehicles already.";
		more(112, SettingsTab::Trains, "Turn when stuck", "Trains may turn around by themselves after a long wait at a signal.", w->Rail()->turn_when_stuck, 0, [](int32_t v) { return TrainCommand{ChooseTurning{v != 0}}; });
		for (Cargo c : {Cargo::People, Cargo::Mail}) more(c == Cargo::People ? 120 : 121, SettingsTab::Roads, c == Cargo::People ? "Travellers with a goal" : "Letters with an address", "They want to go to a certain station. Otherwise any station is good.", int32_t(w->Stops()->real >> int(c) & 1), 1, [c](int32_t v) { return StationCommand{GoalRule{c, v != 0}}; });
	}
	return out;
}

std::string TextOf(const Knob &k, int32_t v)
{
	switch (k.shown) {
		case Shown::Switch: return v ? "Yes" : "No";
		case Shown::Words: return k.words[size_t(std::clamp<int32_t>(v - k.least, 0, int32_t(k.words.size()) - 1))];
		case Shown::Percent: return Count(v) + "%";
		case Shown::Hundredths: return std::to_string(v / 100) + "." + std::to_string(v / 10 % 10) + std::to_string(v % 10) + "%";
		case Shown::Thousands: return Cash(v * 100000ll);
		case Shown::Metres: return Count(v) + " m";
		case Shown::Year: return v ? std::to_string(v) : "Never";
		case Shown::Pace: return !v ? "Stands still" : v == tune::DAY_TICKS ? "15 minutes a year" : Count(int64_t(v) * 15 / tune::DAY_TICKS) + " minutes a year";
		default: return Count(v);
	}
}

static Button Changer(const Knob &k)
{
	const std::string tip = k.name + ": " + k.help;
	auto to = [set = k.set](int32_t v) { Act a; a.commands = {set(v)}; return a; };
	Button b;
	if (k.shown == Shown::Switch) {
		b = Press(1, k.value ? "Check" : "", k.value ? "Yes" : "No", tip, to(!k.value));
		b.pressed = k.value != 0;
	} else if (k.shown == Shown::Words || k.shown == Shown::Pace) {
		Input in;
		in.need = Need::Pick; in.question = k.name;
		std::vector<int32_t> values;
		if (k.shown == Shown::Words) for (int32_t v = k.least; v <= k.most; v++) values.push_back(v);
		else { for (int32_t v : {0, 1, 2, 4, 8, 16, 32, 64}) if (v * tune::DAY_TICKS <= k.most) values.push_back(v * tune::DAY_TICKS); if (std::find(values.begin(), values.end(), k.value) == values.end()) values.push_back(k.value); }
		for (int32_t v : values) { Option o{v, "", TextOf(k, v)}; o.now = v == k.value; in.options.push_back(o); }
		b = Press(1, "", TextOf(k, k.value), tip, in, [to](const Given &g) { return to(int32_t(g.number)); });
	} else {
		/* Money is asked for in cents, and everything else as it is. */
		const int64_t f = k.shown == Shown::Thousands ? 100000 : 1;
		Input in;
		in.need = Need::Number; in.question = k.name + (k.shown == Shown::Hundredths ? ", in hundredths of a per cent" : k.shown == Shown::Percent ? ", in per cent" : "");
		in.number = k.value * f; in.least = k.least * f; in.most = k.most * f; in.step = k.step * f; in.measure = f > 1 ? Measure::Money : k.shown == Shown::Metres ? Measure::Metres : Measure::Count;
		b = Press(1, "", TextOf(k, k.value), tip, in, [to, f](const Given &g) { return to(int32_t(g.number / f)); });
	}
	return Grey(b, k.why);
}
Row RowOf(const Knob &k)
{
	Row r;
	r.key = uint64_t(k.id);
	Cell name = Say(k.name, k.why.empty() ? Tone::Normal : Tone::Dim);
	name.tip = k.help;
	r.cells = {name, Say(k.help, Tone::Dim)};
	r.buttons.push_back(Changer(k));
	Act back;
	back.commands = {k.set(k.normal)};
	Button undo = Press(2, "Undo", "", "As usual: " + TextOf(k, k.normal), back);
	if (!k.why.empty()) Grey(undo, k.why); else Grey(undo, k.value == k.normal ? "This is as usual." : "");
	r.buttons.push_back(undo);
	return r;
}
Part KnobTable()
{
	Part list;
	list.kind = Part::Kind::Table; list.empty = "No setting with these letters.";
	list.columns.resize(2);
	list.columns[0].title = "Setting"; list.columns[0].widest = "New industries by companies";
	list.columns[1].title = "What it does"; list.columns[1].grows = true;
	return list;
}

static Sheet Window(const World *w, const Settings &settings, const TownRules &towns, const Ask &given)
{
	static const char *const ICONS[] = {"Game", "Money", "Industries", "Towns", "Bus", "Train", "Aircraft", "Rivals"}, *const NAMES[] = {"Game", "Money", "Land", "Towns", "Roads", "Trains", "Air and sea", "Rivals"};
	static const char *const TIPS[] = {"Years, climate and Creative", "Loans, prices and subsidies", "Industries, disasters and water", "Growth, councils and airports", "Roads, stops and travellers", "Trains and breakdowns", "Aircraft and ships", "Companies of the computer"};
	Ask ask = given;
	ask.tab = std::clamp(ask.tab, 0, int32_t(SettingsTab::COUNT) - 1);
	Sheet s;
	s.title = w ? "Settings of this game" : "Settings of the new game"; s.icon = "Settings"; s.company = w ? ask.company : 0;
	Part tabs;
	tabs.kind = Part::Kind::Buttons;
	for (int i = 0; i < int(SettingsTab::COUNT); i++) {
		Ask then = ask;
		then.tab = i; then.from = 0; then.find.clear(); then.filter.clear();
		Button b = Press(1 + i, ICONS[i], NAMES[i], TIPS[i], Go(then));
		b.pressed = ask.tab == i && ask.find.empty() && !ask.Filter(0); b.shape = Shape::Tab;
		tabs.buttons.push_back(b);
	}
	s.parts.push_back(std::move(tabs));

	const std::vector<Knob> all = KnobsOf(w, settings, towns, ask);
	Part tools;
	tools.kind = Part::Kind::Buttons;
	tools.buttons.push_back(Search(20, ask, "a setting"));
	int changed = 0;
	for (const Knob &k : all) changed += k.value != k.normal && k.id != int(Setting::Climate) + 1;
	Button only = Press(21, "Filter", "Changed (" + std::to_string(changed) + ")", "Only settings that are not as usual", Go(ask.With(0, !ask.Filter(0))));
	only.pressed = ask.Filter(0) != 0;
	tools.buttons.push_back(only);
	/* Only what can change now, and only when it is something else. */
	Input in;
	in.need = Need::Pick; in.question = "How difficult";
	static const char *const LEVELS[] = {"Easy", "Normal", "Hard"};
	std::array<std::vector<rv::Command>, 3> levels;
	int now = -1;
	for (int l = 0; l < 3; l++) {
		bool same = true;
		for (const Knob &k : all) if (k.id <= SETTINGS) {
			const Setting which = Setting(k.id - 1);
			const int32_t v = SpecOf(which).level[l];
			/* These are a matter of taste. */
			if (which == Setting::Climate || which == Setting::FirstYear || which == Setting::LastYear || which == Setting::DayLength || which == Setting::Unlimited || which == Setting::Creative || (w && !SpecOf(which).later) || v == settings[which]) continue;
			same = false;
			levels[size_t(l)].push_back(By(ask, EconomyCommand{ChangeSetting{which, v}}));
		}
		if (same) now = l;
		Option o{l, "", LEVELS[l]};
		o.now = same;
		in.options.push_back(o);
	}
	Button level = Press(22, "Goals", now < 0 ? "Own choice" : LEVELS[now], "Choose all of these at once: easy, normal or hard", in, [levels](const Given &g) { Act a; a.commands = levels[size_t(std::clamp<int64_t>(g.number, 0, 2))]; return a; });
	tools.buttons.push_back(Grey(level, ask.host ? "" : ONLY_HOST));
	s.parts.push_back(std::move(tools));

	Part list = KnobTable();
	std::vector<Row> rows;
	for (const Knob &k : all) {
		if (!ask.find.empty() ? !Found(k.name + " " + k.help, ask.find) : ask.Filter(0) ? k.value == k.normal || k.id == int(Setting::Climate) + 1 : k.tab != SettingsTab(ask.tab)) continue;
		rows.push_back(RowOf(k));
	}
	if (ask.Filter(0) && ask.find.empty()) list.empty = "Everything is as usual.";
	list.total = int32_t(rows.size());
	const int32_t count = std::max(1, ask.count);
	list.from = s.from = std::clamp(ask.from, 0, std::max(0, list.total - count));
	for (int32_t i = list.from; i < std::min(list.total, list.from + count); i++) list.rows.push_back(std::move(rows[size_t(i)]));
	s.parts.push_back(std::move(list));
	return s;
}
Sheet MakeSettings(const World &w, const Ask &ask) { return Window(&w, w.Money()->settings, w.Cities() ? w.Cities()->rules : TownRules{}, ask); }
Sheet MenuSettings(const Shelf &shelf, const Ask &ask) { return Window(nullptr, shelf.settings, shelf.towns, ask); }

bool Do(Shelf &shelf, const rv::Command &command)
{
	if (const EconomyCommand *e = std::get_if<EconomyCommand>(&command.what)) if (const ChangeSetting *c = std::get_if<ChangeSetting>(e)) {
		if (c->setting >= Setting::COUNT) return false;
		const SettingSpec &spec = SpecOf(c->setting);
		shelf.settings[c->setting] = std::clamp(c->value, spec.least, spec.most);
		return true;
	}
	if (const TownCommand *t = std::get_if<TownCommand>(&command.what)) if (const ChangeTownRules *c = std::get_if<ChangeTownRules>(t)) { shelf.towns = c->rules; return true; }
	return false;
}

} // namespace rvui
