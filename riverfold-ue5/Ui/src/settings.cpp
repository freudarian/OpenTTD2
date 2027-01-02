// Riverfold: all settings of a game, in groups. The same window before a game and during it.
#include "knobs.h"
#include "rvui/likes.h"
#include "rv/sound.h"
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
		{Setting::Unlimited, T::Game, Shown::Switch}, {Setting::Creative, T::Game, Shown::Switch}, {Setting::OldModels, T::Game, Shown::Switch},
		{Setting::StartLoan, T::Money, Shown::Thousands, 250}, {Setting::MostLoan, T::Money, Shown::Thousands, 250}, {Setting::Interest, T::Money, Shown::Hundredths, 25},
		{Setting::BuildingCosts, T::Money, Shown::Percent, 10}, {Setting::RunningCosts, T::Money, Shown::Percent, 10},
		{Setting::Inflation, T::Money, Shown::Switch}, {Setting::Recessions, T::Money, Shown::Switch}, {Setting::NetworkCosts, T::Money, Shown::Switch},
		{Setting::Subsidies, T::Money, Shown::Switch}, {Setting::SubsidyFactor, T::Money, Shown::Percent, 50}, {Setting::SubsidyYears, T::Money, Shown::Count}, {Setting::BuyHealthy, T::Money, Shown::Switch}, {Setting::Gifts, T::Money, Shown::Switch}, {Setting::FirstShare, T::Money, Shown::Percent, 5},
		{Setting::Industries, T::Land, Shown::Percent, 10}, {Setting::Production, T::Land, Shown::Words, 1, {"Frozen", "Gradual", "Lively"}}, {Setting::Founding, T::Land, Shown::Words, 1, {"No", "Choose a place", "Search for mines", "Both"}},
		{Setting::RealStocks, T::Land, Shown::Switch},
		{Setting::Disasters, T::Land, Shown::Switch}, {Setting::Flooding, T::Land, Shown::Switch},
		{Setting::Councils, T::Towns, Shown::Words, 1, {"Friendly", "Normal", "Strict"}}, {Setting::Bribes, T::Towns, Shown::Switch}, {Setting::TownRights, T::Towns, Shown::Switch}, {Setting::AirportRule, T::Towns, Shown::Words, 1, {"No limit", "By noise", "A number"}}, {Setting::AirportsPerTown, T::Towns, Shown::Count},
		{Setting::LevelCrossings, T::Roads, Shown::Switch}, {Setting::StopsForAll, T::Roads, Shown::Switch}, {Setting::Walking, T::Roads, Shown::Words, 1, {"Straight ahead", "Not over water", "Not over tracks"}}, {Setting::SharedLoading, T::Roads, Shown::Switch}, {Setting::MostRoadVehicles, T::Roads, Shown::Count, 50},
		{Setting::Breakdowns, T::Trains, Shown::Words, 1, {"None", "Few", "Many"}}, {Setting::TrainLength, T::Trains, Shown::Metres, 20}, {Setting::TrainWeight, T::Trains, Shown::Percent, 5}, {Setting::TrainHills, T::Trains, Shown::Percent, 10}, {Setting::SlowWagons, T::Trains, Shown::Switch}, {Setting::MostTrains, T::Trains, Shown::Count, 50},
		{Setting::AirPace, T::Others, Shown::Count}, {Setting::AirAccidents, T::Others, Shown::Words, 1, {"Never", "Rare", "As the risk is"}}, {Setting::AirRange, T::Others, Shown::Switch}, {Setting::MostAircraft, T::Others, Shown::Count, 50}, {Setting::MostShips, T::Others, Shown::Count, 50},
		{Setting::Rivals, T::Rivals, Shown::Count}, {Setting::RivalMonths, T::Rivals, Shown::Count}, {Setting::RivalSkill, T::Rivals, Shown::Words, 1, {"Careless", "Normal", "Sharp"}}, {Setting::RivalNature, T::Rivals, Shown::Words, 1, {"All kinds", "Buses in towns", "Buses between towns", "Trucks", "Trains", "Ships", "Aircraft"}},
		{Setting::RivalRoads, T::Rivals, Shown::Switch}, {Setting::RivalTrains, T::Rivals, Shown::Switch}, {Setting::RivalShips, T::Rivals, Shown::Switch}, {Setting::RivalAircraft, T::Rivals, Shown::Switch},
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
	town(105, "Full shops", "Shops with enough food and goods let a town grow faster. It pays less for more than it can sell.", towns.shops, normal.shops, {}, [](TownRules &r, int32_t v) { r.shops = uint8_t(v); });
	/* What only a world has. */
	if (w && w->Roads() && w->Rail() && w->Stops()) {
		auto more = [&](int32_t id, SettingsTab tab, const char *name, const char *help, int32_t value, int32_t usual, auto put) -> Knob & {
			Knob k;
			k.id = id; k.tab = tab; k.name = name; k.help = help; k.value = value; k.normal = usual; k.why = guest;
			k.set = [ask, put](int32_t v) -> rv::Command { return By(ask, put(v)); };
			out.push_back(std::move(k));
			return out.back();
		};
		Knob &cars = more(110, SettingsTab::Roads, "Private cars", "Per cent of the usual number, also of the horse carts before 1940.", w->Roads()->cars_percent, 100, [](int32_t v) { return TrafficCommand{CarsRule{v}}; });
		cars.most = 300; cars.step = 10; cars.shown = Shown::Percent;
		Knob &side = more(111, SettingsTab::Roads, "Drive on the left", "Only while there are no vehicles.", w->Roads()->Plan()->left_hand, 0, [](int32_t v) { return DriveSide{v != 0}; });
		if (side.why.empty() && !w->Roads()->vehicles.empty()) side.why = "There are vehicles already.";
		more(112, SettingsTab::Trains, "Turn when stuck", "Trains may turn around by themselves after a long wait at a signal.", w->Rail()->turn_when_stuck, 0, [](int32_t v) { return TrainCommand{ChooseTurning{v != 0}}; });
		for (Cargo c : {Cargo::People, Cargo::Mail}) more(c == Cargo::People ? 120 : 121, SettingsTab::Roads, c == Cargo::People ? "Travellers with a goal" : "Letters with an address", "They want to go to a certain station. Otherwise any station is good.", int32_t(w->Stops()->real >> int(c) & 1), 1, [c](int32_t v) { return StationCommand{GoalRule{c, v != 0}}; });
		/* The goods that somebody makes in this land and somebody else takes. */
		const Climate climate = w->Map() ? w->Map()->Choices().climate : Climate::Mild;
		for (int n = 0; n < std::min(CargosEnd(), 64); n++) if (const Cargo c = Cargo(n); c != NOTHING && c != Cargo::People && c != Cargo::Mail && !MakersOf(c, climate).empty() && (TownTakes(c) || !TakersOf(c, climate).empty())) {
			Knob &goods = more(130 + n, SettingsTab::Land, "", "", int32_t(w->Stops()->real >> n & 1), 0, [c](int32_t v) { return StationCommand{GoalRule{c, v != 0}}; });
			goods.name = CargoName(c) + " with a destination"; goods.help = "Each load wants to go to a certain station. Otherwise any place that takes it is good.";
		}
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
	auto to = [k](int32_t v) { return k.To(v); };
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
	const Act back = k.To(k.normal);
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

/** Music, sounds and colours: Ask::taste. */
static std::vector<Part> Likes(const Ask &ask, bool songs)
{
	const Taste now = *ask.taste;
	auto like = [](Taste t) { Act a; a.taste = std::move(t); return a; };
	auto loud = [&](int32_t id, const char *icon, const std::string &name, const std::string &tip, int32_t value, auto put) {
		Input in;
		in.need = Need::Number; in.question = tip; in.measure = Measure::Percent; in.least = 0; in.most = 100; in.step = 100 / Taste::LOUDEST; in.number = std::clamp(value, 0, Taste::LOUDEST) * in.step;
		Button b = Press(id, icon, name + ": " + (value ? std::to_string(in.number) + "%" : "off"), tip, in, [now, like, put](const Given &g) { Taste t = now; put(t, int32_t(std::clamp<int64_t>(g.number, 0, 100)) * Taste::LOUDEST / 100); return like(t); });
		b.shape = Shape::Slider;
		return b;
	};
	std::vector<Part> out(3);
	Part &music = out[0], &sounds = out[1], &look = out[2];
	music.kind = sounds.kind = look.kind = Part::Kind::Buttons;
	music.title = "Music"; sounds.title = "Sounds"; look.title = "Windows, keys and language";
	Taste other = now;
	other.music = !now.music;
	Button on = Press(30, now.music ? "Check" : "Music", now.music ? "On" : "Off", now.music ? "Turn the music off" : "Turn the music on", like(other));
	on.pressed = now.music;
	music.buttons.push_back(on);
	const std::string silent = now.music ? "" : "The music is off.";
	music.buttons.push_back(Grey(loud(31, "Music", "Volume", "Volume of the music", now.music_loud, [](Taste &t, int32_t v) { t.music_loud = v; }), silent));
	Act skip;
	skip.next_song = true;
	const std::vector<Song> &all = Songs();
	const bool plays = now.song >= 0 && size_t(now.song) < all.size();
	music.buttons.push_back(Press(33, "Play", "Music player", "A small window with the buttons for the music", Go(Open(ask, Window::Music))));
	music.buttons.push_back(Grey(Press(32, "NextSong", "Next song", plays ? "Now: " + all[size_t(now.song)].Name() + ", by " + all[size_t(now.song)].Artist() : "Play another song", skip), silent));

	static const char *const NAMES[] = {"Vehicles", "Surroundings", "Weather", "Events", "Building"}, *const ICONS[] = {"Train", "Industries", "Rain", "News", "Track"};
	static const char *const TIPS[] = {"Volume of engines, wheels and horns", "Volume of industries, towns and nature", "Volume of rain, wind and thunder", "Volume of arrivals, money and warnings", "Volume of building and clicks"};
	static_assert(std::size(NAMES) == size_t(SoundGroup::COUNT));
	sounds.buttons.push_back(loud(39, "Sound", "Everything", "Volume of all sounds together", now.all_loud, [](Taste &t, int32_t v) { t.all_loud = v; }));
	for (size_t i = 0; i < std::size(NAMES); i++) sounds.buttons.push_back(loud(40 + int32_t(i), ICONS[i], NAMES[i], TIPS[i], now.loud[i], [i](Taste &t, int32_t v) { t.loud[i] = v; }));

	for (const bool dark : {false, true}) {
		Taste t = now;
		t.dark = dark;
		Button b = Press(dark ? 51 : 50, dark ? "Moon" : "Sun", dark ? "Dark" : "Light", dark ? "Dark windows, for the evening" : "Windows of light paper", like(t));
		b.pressed = now.dark == dark;
		look.buttons.push_back(b);
	}
	Taste clearer = now;
	clearer.clear = !now.clear;
	Button clear = Press(99, "Colours", "Colour-blind mode", "For colour-blind players: the map, the land and their legends get colours that are easy to tell apart, each with its own pattern", like(clearer));
	clear.pressed = now.clear;
	look.buttons.push_back(clear);
	Input sizes;
	sizes.need = Need::Pick; sizes.question = "How large must windows and their texts be?";
	for (const int32_t size : Taste::SIZES) {
		Option o;
		o.value = size; o.text = std::to_string(size) + "%" + (size == 80 ? ", small" : size == 100 ? ", as usual" : size == 150 ? ", very large" : ""); o.now = size == now.size;
		sizes.options.push_back(o);
	}
	look.buttons.push_back(Press(54, "Search", "Size: " + std::to_string(now.size) + "%", "Larger or smaller windows and texts", sizes, [now, like](const Given &g) { Taste t = now; for (const int32_t size : Taste::SIZES) if (g.number == size) t.size = size; return like(t); }));
	Act tongue = Go(Open(ask, Window::Languages));
	look.buttons.push_back(Press(53, "Buttons", "Keys", "All keys, and to change them", Go(Open(ask, Window::Keys))));
	look.buttons.push_back(Press(52, "Language", "Language", "The language of all texts", tongue));
	look.buttons.push_back(Press(55, "Info", "Reports", "When something went wrong: what happened, to send it yourself", Go(Open(ask, Window::Reports))));
	for (Part &p : LikesOf(ask)) out.push_back(std::move(p));
	if (!songs) return out;
	/* Which songs may play. */
	Part list;
	list.kind = Part::Kind::Table; list.title = "Songs"; list.empty = "There is no music.";
	list.columns.resize(3);
	list.columns[0].title = "Song"; list.columns[0].grows = true;
	list.columns[1].title = "By"; list.columns[1].widest = "Somebody Somewhere";
	list.columns[2].title = "Length"; list.columns[2].widest = "10:00"; list.columns[2].right = true;
	for (size_t i = 0; i < all.size(); i++) {
		const bool in = now.own.empty() || std::find(now.own.begin(), now.own.end(), int32_t(i)) != now.own.end();
		Row r;
		r.key = i + 1; r.picked = plays && size_t(now.song) == i;
		Cell name = Say(all[i].Name(), in ? Tone::Normal : Tone::Dim);
		name.icon = r.picked ? "Play" : "Music";
		const int seconds = int(all[i].seconds + 0.5);
		Cell length = Number(all[i].seconds, Measure::Seconds, Tone::Dim);
		length.text = std::to_string(seconds / 60) + (seconds % 60 < 10 ? ":0" : ":") + std::to_string(seconds % 60);
		r.cells = {name, Say(all[i].Artist(), Tone::Dim), length};
		Taste t = now;
		if (t.own.empty()) for (size_t k = 0; k < all.size(); k++) t.own.push_back(int32_t(k));
		if (in) std::erase(t.own, int32_t(i)); else t.own.insert(std::lower_bound(t.own.begin(), t.own.end(), int32_t(i)), int32_t(i));
		const bool last = in && t.own.empty();
		if (t.own.size() == all.size()) t.own.clear();
		Button b = Press(1, in ? "Check" : "", in ? "" : "Off", in ? "Don't play this song" : "Play this song too", like(t));
		b.pressed = in;
		r.buttons.push_back(Grey(b, last ? "One song must stay. Turn the music off instead." : ""));
		list.rows.push_back(std::move(r));
	}
	list.total = int32_t(list.rows.size());
	out.push_back(std::move(list));
	return out;
}

static Sheet SheetOf(const World *w, const Settings &settings, const TownRules &towns, const Ask &given)
{
	static const char *const ICONS[] = {"Sound", "Game", "Money", "Industries", "Towns", "Bus", "Train", "Aircraft", "Rivals"}, *const NAMES[] = {"Your choices", "Game", "Money", "Land", "Towns", "Roads", "Trains", "Air and sea", "Rivals"};
	static const char *const TIPS[] = {"Music, sounds, and light or dark windows. Only for you", "Years, climate and Creative", "Loans, prices and subsidies", "Industries, disasters and water", "Growth, councils and airports", "Roads, stops and travellers", "Trains and breakdowns", "Aircraft and ships", "Companies of the computer"};
	Ask ask = given;
	const int32_t first = ask.taste ? 0 : 1;
	ask.tab = std::clamp(ask.tab, first, int32_t(SettingsTab::COUNT) - 1);
	Sheet s;
	s.title = SettingsTab(ask.tab) == SettingsTab::You ? "Settings" : w ? "Settings of this game" : "Settings of the new game"; s.icon = "Settings"; s.company = w ? ask.company : 0;
	Part tabs;
	tabs.kind = Part::Kind::Buttons;
	for (int i = first; i < int(SettingsTab::COUNT); i++) {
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
			if (which == Setting::Climate || which == Setting::FirstYear || which == Setting::LastYear || which == Setting::DayLength || which == Setting::BuildingCosts || which == Setting::Unlimited || which == Setting::Creative || (w && !SpecOf(which).later) || v == settings[which]) continue;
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

	/* What belongs to the player. While searching only what fits. */
	const bool own = SettingsTab(ask.tab) == SettingsTab::You && ask.find.empty() && !ask.Filter(0);
	if (ask.taste && (own || !ask.find.empty())) {
		std::vector<Part> parts = Likes(ask, own);
		if (!own) for (Part &p : parts) { const bool all_of = Found(p.title, ask.find); std::erase_if(p.buttons, [&](const Button &b) { return !all_of && !Found(b.text + " " + b.tip, ask.find); }); }
		for (Part &p : parts) if (!p.buttons.empty() || (own && !p.rows.empty())) s.parts.push_back(std::move(p));
		if (own) return s;
	}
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
Sheet MakeSettings(const World &w, const Ask &ask) { return SheetOf(&w, w.Money()->settings, w.Cities() ? w.Cities()->rules : TownRules{}, ask); }
Sheet MenuSettings(const Shelf &shelf, const Ask &ask) { return SheetOf(nullptr, shelf.settings, shelf.towns, ask); }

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
