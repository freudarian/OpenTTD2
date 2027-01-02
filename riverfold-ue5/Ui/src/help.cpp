// Riverfold: the help window. Each page is a picture, a few sentences, what the rules say about it now, and buttons. Docs/help.md says how to write one.
#include "garage.h"
#include "firm.h"
#include "knobs.h"
#include "rvui/camera.h"
#include "rvui/company.h"
#include "rvui/game.h"
#include "rvui/help.h"
#include "rvui/keys.h"
#include "rvui/tools.h"
#include "rv/harbour.h"
#include "rv/planes.h"
#include "rv/ships.h"
#include "rv/traffic.h"
#include "rv/train.h"
#include "rv/tuning.h"
#include <algorithm>

namespace rvui {

using namespace rv;

namespace {

/** What stands on the front page. `words`: what else somebody may search for. They are translated too. */
struct Leaf { const char *picture, *icon, *name, *tip, *words; };
const Leaf &LeafOf(Topic topic)
{
	static const Leaf ALL[] = {
		{"", "Help", "Help", "", ""},
		{"BusStop", "Bus", "Your first bus line", "The easiest beginning", "passengers, begin, start, lesson"},
		{"TruckYard", "Truck", "Trucks", "Goods by road", "freight, lorry, road"},
		{"TramStop", "Tram", "Trams", "Rails in the street", "streetcar, road"},
		{"StationVillage", "Train", "Your first railway", "From an industry to one that needs its goods", "train, track, begin, start"},
		{"HelpSignals", "Signal", "Signals", "More trains on one track", "red, wait, stuck, passing loop"},
		{"StationTown", "Station", "Stations", "How far they reach, and what makes them good", "stop, platform, rating, area"},
		{"HelpOrders", "Orders", "Orders", "Where a vehicle goes", "route, timetable, line, full load"},
		{"DepotRoad", "Depot", "Depots", "Where vehicles are bought and sold", "garage, buy, sell, shipyard, hangar"},
		{"DepotTrain", "Service", "Service and renewal", "So that vehicles keep going", "broken, repair, old, age, replace"},
		{"TruckHall", "Goods", "Cargo and pay", "What earns most", "income, price, distance, days, transfer"},
		{"HelpIndustry", "Industries", "Industries", "Who gives what, and who needs it", "mine, factory, farm, works, closed"},
		{"HelpTown", "Towns", "Towns", "How they grow, and what they think of you", "city, council, opinion, trees, houses"},
		{"DockHarbour", "Ship", "Ships", "Docks, shipyards and canals", "boat, ferry, harbour, lock, water"},
		{"AirportTown", "Aircraft", "Aircraft", "Airports and helicopters", "plane, flight, runway, noise"},
		{"Tunnel", "Raise", "Hills, bridges and tunnels", "Change the land, and build over and through it", "terrain, slope, flat, undo"},
		{"RoofLanding", "Money", "Money", "Loans, costs and debts", "bank, interest, profit, subsidy, bankrupt"},
		{"BridgeStone", "Camera", "Camera and map", "Look around", "view, turn, zoom, names, mouse"},
		{"HelpTime", "Clock", "Time and saving", "Pause, go faster, save", "speed, year, load, quit"},
		{"HelpTogether", "Players", "Playing together", "With friends, in one company or as rivals", "multiplayer, host, join, chat, internet"},
		{"HelpKeys", "Keyboard", "Mouse and keys", "What the buttons do", "keyboard, shortcut, wheel"},
	};
	static_assert(std::size(ALL) == size_t(Topic::COUNT));
	return ALL[size_t(topic) < size_t(Topic::COUNT) ? size_t(topic) : 0];
}

/** A page while it is written. */
struct Writing {
	const World *w;
	const Ask &ask;
	std::vector<Row> lines{}, facts{};
	std::vector<Button> shows{};
	std::vector<Topic> more{};

	int32_t Of(Setting s, int32_t otherwise = 0) const { return this->w ? this->w->Money()->settings[s] : otherwise; } ///< In the main menu no rules are chosen yet.
	int32_t Year() const { return this->w->Money()->Today().year; }
	int Land() const { return this->w->Map() ? int(this->w->Map()->Choices().climate) : 0; }
	Taste Likes() const { return this->ask.taste ? *this->ask.taste : Taste{}; }

	void Line(const char *icon, std::string text) { Row r = Sentence(std::move(text)); r.cells[0].icon = icon; this->lines.push_back(std::move(r)); }
	void Note(const char *icon, std::string what, Cell much) { Row r = Fact(std::move(what), std::move(much)); r.cells[0].icon = icon; this->facts.push_back(std::move(r)); }
	void Costs(const char *icon, std::string what, int64_t base, Setting which = Setting::BuildingCosts) { if (this->w) this->Note(icon, std::move(what), Number(double(this->w->Money()->Cost(base, which)), Measure::Money)); }
	void Far(const char *icon, std::string what, double metres) { this->Note(icon, std::move(what), Number(metres, Measure::Metres)); }
	void Key(Deed deed) { if (const std::string key = KeyText(this->Likes(), deed); !key.empty()) this->Note(SpecOf(deed).icon, SpecOf(deed).name, Say(key)); }
	/** The cheapest model on sale that `fits`. */
	template <class Models, class F> void Cheapest(const char *icon, const char *what, const Models &models, F &&fits)
	{
		if (!this->w) return;
		const typename Models::value_type *best = nullptr;
		for (const auto &m : models) if (OnSale(m, this->Year(), this->Land()) && fits(m) && (!best || m.price < best->price)) best = &m;
		if (best) this->Note(icon, what, Say(std::string(best->name) + ", " + Cash(this->w->Money()->Cost(best->price))));
	}
	/** A button that opens a build bar, and lights up the one on it. */
	void Build(Window bar, BarItem item)
	{
		if (!this->w) return;
		const ItemLook look = LookOf(bar, item);
		Act a;
		a.show = Act::Show{bar, uint32_t(item)};
		Button b = Press(200 + int32_t(this->shows.size()), look.icon, look.name, std::string(look.tip), std::move(a));
		b.shape = Shape::Main;
		this->shows.push_back(Grey(b, this->Year() < look.from || !BarExists(*this->w, bar) ? "Not before " + std::to_string(std::max(look.from, FirstOf(bar))) : ""));
	}
	void Opens(Window window, const char *icon, const char *text, const char *tip, Kind kind = Kind::All, int32_t tab = 0)
	{
		if (!this->w) return;
		Ask a = Open(this->ask, window);
		a.kind = uint8_t(kind); a.tab = tab;
		this->shows.push_back(Press(200 + int32_t(this->shows.size()), icon, text, tip, Go(a)));
	}
	static int FirstOf(Window bar) { return bar == Window::AirBar ? LookOf(bar, BarItem::Airport).from : 0; }
};

constexpr int32_t REACH = 5000, SOME = 10; ///< For the prices of cargo: metres and units, as the title above them says.
std::string In(Knob::Shown shown, int32_t value) { Knob k; k.shown = shown; return TextOf(k, value); } ///< As the settings write it.
bool IsBus(const RoadModel &m) { return !m.tram && m.load == Cargo::People; }
bool IsTruck(const RoadModel &m) { return !m.tram && m.load != Cargo::People && m.load != Cargo::Mail; }

/** All pages. Short sentences, one thing in each. Numbers never stand in a sentence: they come from the rules, as a fact below it. */
void Write(Writing &p, Topic topic)
{
	using enum Topic;
	const World *w = p.w;
	switch (topic) {
		case Bus:
			p.Line("BusStop", "Put a stop in a street where many people live, and a second one some streets away.");
			p.Line("DepotRoad", "Build a depot beside the same road. Click on it, and buy a bus there.");
			p.Line("Orders", "Click on the bus, then on Orders, and then on both stops.");
			p.Line("Start", "Press Start. The bus goes from one stop to the other, again and again.");
			p.Line("Money", "Longer rides pay more. More buses on the line bring more people to its stops.");
			p.Far("People", "So far people walk to a stop", tune::REACH_BUS);
			p.Costs("BusStop", "A stop, on one side of the street", tune::STOP_PRICE);
			p.Costs("DepotRoad", "A depot", tune::YARD_PRICE);
			p.Cheapest("Bus", "The cheapest bus", RoadModels(), IsBus);
			p.Build(Window::RoadBar, BarItem::BusStop); p.Build(Window::RoadBar, BarItem::Depot);
			p.more = {Orders, Stations, Tram, Railway};
			break;
		case Truck:
			p.Line("TruckStop", "Put a truck stop beside an industry. The words beside the mouse say what comes from there.");
			p.Line("Industries", "The second stop goes where somebody needs these goods: another industry, or a town.");
			p.Line("DepotRoad", "Buy a truck in a depot, and choose there what it carries.");
			p.Line("FullLoad", "In its orders, let it wait at the first stop until it is full.");
			p.Line("Train", "For a lot of goods over a long way a train is better.");
			p.Far("TruckStop", "So far a truck stop reaches", tune::REACH_TRUCK);
			p.Costs("TruckStop", "A stop, on one side of the street", tune::STOP_PRICE);
			p.Cheapest("Truck", "The cheapest truck", RoadModels(), IsTruck);
			p.Build(Window::RoadBar, BarItem::TruckStop); p.Build(Window::RoadBar, BarItem::Depot); p.Build(Window::RoadBar, BarItem::WholeLine);
			p.more = {Cargo, Industries, Orders, Railway};
			break;
		case Tram:
			p.Line("TramRails", "Trams need rails. Tram track draws them, and Change roads puts them in a street that is there.");
			p.Line("TramStop", "Put two tram stops on the same rails, some streets away from each other.");
			p.Line("DepotTram", "The depot must stand beside the rails too.");
			p.Line("People", "A tram carries more people than a bus of its time, and it costs more.");
			p.Line("TurnRound", "A tram with a cab at both ends goes back by itself. Others need a loop at the end.");
			p.Costs("DepotTram", "A depot", tune::YARD_PRICE);
			p.Cheapest("Tram", "The cheapest tram", RoadModels(), [](const RoadModel &m) { return m.tram && m.load == rv::Cargo::People; });
			p.Build(Window::TramBar, BarItem::TramTrack); p.Build(Window::TramBar, BarItem::Change); p.Build(Window::TramBar, BarItem::TramStop); p.Build(Window::TramBar, BarItem::Depot);
			p.more = {Bus, Stations, Orders};
			break;
		case Railway:
			p.Line("Industries", "Choose an industry, and another one that needs what it makes.");
			p.Line("Track", "Draw a track between them. Whole line finds the way by itself.");
			p.Line("Station", "Build a station beside the track at both ends, and a depot.");
			p.Line("Train", "In the depot, buy an engine, and wagons for these goods.");
			p.Line("Orders", "Give the train both stations as orders, and press Start.");
			p.Line("Curve", "Wide bends and gentle slopes keep a train fast.");
			p.Far("Station", "So far a station reaches", tune::REACH_RAIL);
			p.Costs("Depot", "A depot", tune::DEPOT_PRICE);
			p.Cheapest("Train", "The cheapest engine", TrainModels(), [](const TrainModel &m) { return m.engine && (m.needs == Rail::Plain || m.needs == Rail::Electric); });
			p.Build(Window::RailBar, BarItem::WholeLine); p.Build(Window::RailBar, BarItem::Track); p.Build(Window::RailBar, BarItem::Station); p.Build(Window::RailBar, BarItem::Depot);
			p.more = {Signals, Industries, Cargo, Orders, Land};
			break;
		case Signals:
			p.Line("Track", "Without signals a whole line is for one train. All others wait.");
			p.Line("Signal", "Signals cut it into pieces. A train only goes on when the next piece is free.");
			p.Line("PathSignal", "Path signals are best nearly everywhere. Trains whose ways don't touch pass a junction together.");
			p.Line("TurnRound", "On a single track trains need a place to pass: a passing loop, with signals at both ends.");
			p.Line("Warning", "Put a signal before a switch. Right behind it, a train that waits would stand on the switch.");
			p.Costs("Signal", "A signal", tune::SIGNAL_PRICE);
			p.Far("Spacing", "The usual distance in a row", tune::SIGNAL_SPACE);
			p.Build(Window::RailBar, BarItem::Signals); p.Build(Window::RailBar, BarItem::Loop); p.Build(Window::RailBar, BarItem::SecondTrack);
			p.more = {Railway, Orders, Stations};
			break;
		case Stations:
			p.Line("Catchment", "A station serves the houses and industries around it. While you build, the land shows how far.");
			p.Line("Clock", "More comes to a station where vehicles stop often, are fast and are not old.");
			p.Line("Join", "A new part close to your station joins it. So people can change from a bus to a train.");
			p.Line("KeepSlope", "Platforms need land that is nearly level.");
			p.Line("Money", "Each part costs something every month. Take away what you don't use.");
			p.Far("Train", "Trains reach", tune::REACH_RAIL); p.Far("Ship", "Ships reach at least", DockOf(1).reach); p.Far("Truck", "Trucks reach", tune::REACH_TRUCK); p.Far("Bus", "Buses and trams reach", tune::REACH_BUS);
			p.Far("Join", "So close a new part joins", tune::JOIN_NEAR);
			p.Note("KeepSlope", "The steepest land for a platform", Number(tune::STATION_SLOPE, Measure::Percent));
			p.Costs("Calendar", "Each part, every month", tune::STATION_MONTH, Setting::RunningCosts);
			p.Opens(Window::Stations, "Station", "My stations", "All stations, with what waits there"); p.Build(Window::RailBar, BarItem::Station); p.Build(Window::RoadBar, BarItem::BusStop);
			p.more = {Cargo, Towns, Industries, Signals};
			break;
		case Orders:
			p.Line("Orders", "Click on a vehicle, then on Orders, and then on the stops, one after the other.");
			p.Line("TurnRound", "It goes through the list from top to bottom, and then begins again.");
			p.Line("FullLoad", "At each stop you can let it wait until it is full, or only take what is there.");
			p.Line("Shared", "Vehicles of one line can share their orders. Then a change holds for all of them.");
			p.Line("Waypoint", "A depot or a waypoint can be an order too.");
			p.Line("Timetable", "A timetable keeps the vehicles of a line apart.");
			p.Opens(Window::Fleet, "List", "My vehicles", "The list of all vehicles"); p.Build(Window::RailBar, BarItem::Waypoint);
			p.more = {Stations, Cargo, Service, Signals};
			break;
		case Depots:
			p.Line("Depot", "In a depot you buy, change and sell vehicles. Click on it to open its window.");
			p.Line("Street", "It stands beside a road or a track, and only vehicles that can get there come in.");
			p.Line("Ship", "Ships have a shipyard at the shore. Aircraft have the hangar of an airport.");
			p.Line("Start", "Start all lets everything that stands in it drive away.");
			p.Line("Service", "Vehicles also come to a depot for service.");
			p.Costs("Depot", "For trains", tune::DEPOT_PRICE); p.Costs("DepotRoad", "For buses and trucks", tune::YARD_PRICE); p.Costs("DepotTram", "For trams", tune::YARD_PRICE); p.Costs("Shipyard", "For ships", tune::SHIPYARD_PRICE);
			p.Build(Window::RailBar, BarItem::Depot); p.Build(Window::RoadBar, BarItem::Depot); p.Build(Window::TramBar, BarItem::Depot); p.Build(Window::WaterBar, BarItem::Shipyard);
			p.more = {Service, Bus, Railway, Ships, Aircraft};
			break;
		case Service:
			if (w && !p.Of(Setting::Breakdowns)) p.Line("Check", "In this game nothing breaks down.");
			else p.Line("Broken", "Without service a vehicle stops on its way more and more often.");
			p.Line("ToDepot", "It goes to a depot by itself when one is near its way. So build a depot beside each line.");
			p.Line("Age", "Each model is made for a number of years. After that it can be relied on less.");
			p.Line("Renew", "Renewal replaces old vehicles by new ones, for a whole group if you like.");
			p.Note("Service", "Usual time between two services", Number(tune::DAYS_SERVICE, Measure::Days));
			p.Opens(Window::Replace, "Renew", "Renewal", "Renew old vehicles and replace models", Kind::Train);
			p.more = {Depots, Orders, Money};
			break;
		case Topic::Cargo:
			p.Line("Money", "Pay depends on how much you bring, how far, and how soon.");
			p.Line("Ruler", "The straight way between the two stations counts. A detour earns nothing more.");
			p.Line("Clock", "Each cargo has its own time. Who comes later gets less.");
			p.Line("Mail", "Houses give passengers and mail. Industries give goods.");
			p.Line("Transfer", "One vehicle can bring cargo to a station, and another one can take it on from there.");
			if (w) {
				/* What somebody makes in this land and somebody else takes. */
				const Climate land = Climate(p.Land());
				std::vector<std::pair<int64_t, rv::Cargo>> pays;
				for (int n = 0; n < CargosEnd(); n++) if (const rv::Cargo c = rv::Cargo(n); c != NOTHING && (SpecOf(c).group == CargoGroup::People || (!MakersOf(c, land).empty() && (TownTakes(c) || !TakersOf(c, land).empty())))) pays.push_back({UnitPay(c, REACH, FairTicks(c, REACH), w->Money()->pay_index) * SOME, c});
				std::stable_sort(pays.begin(), pays.end(), [](const auto &a, const auto &b) { return a.first > b.first; });
				for (const auto &[cents, c] : pays) p.Note(IconOf(c), NameOf(c), Number(double(cents), Measure::Money));
			}
			p.Opens(Window::Graphs, "Graph", "Prices", "What each cargo earns when it takes longer", Kind::All, int32_t(GraphTab::Prices));
			p.more = {Industries, Stations, Orders, Money};
			break;
		case Industries:
			p.Line("Coal", "Mines, farms and forests give something. Others make something new of it.");
			if (w) p.Line("Industries", p.Of(Setting::RealStocks) ? "In this game a works needs all its supplies together, and a full one takes no more." : "A works takes all that you bring, and makes products of each supply by itself.");
			p.Line("Flows", "Bring its products on to the next one: each trip pays.");
			if (!w || p.Of(Setting::Production)) p.Line("Up", "A mine or a farm that is served well makes more as the years go by.");
			p.Line("Moon", "An industry that nobody serves falls silent, and some of them close.");
			p.Opens(Window::Industries, "Industries", "All industries", "What they give and need");
			p.Build(Window::RailBar, BarItem::WholeLine);
			p.more = {Topic::Cargo, Railway, Truck, Stations};
			break;
		case Towns:
			p.Line("Towns", "A town grows when vehicles stop there often. Stops in several parts of it help more.");
			if (!w || w->Cities()->rules.shops) p.Line("Shops", "It grows faster when its shops are full. Bring food and goods.");
			if (w && p.Land() == int(Climate::North)) p.Line("Snow", "In the snow a larger town only grows when it gets food.");
			if (w && p.Land() == int(Climate::South)) p.Line("Water", "In the desert a larger town only grows when it gets food and water.");
			p.Line("Happy", "Each town has an opinion of you. Good service and new trees make it better.");
			if (!w || p.Of(Setting::Councils)) p.Line("Sad", "Felling trees and pulling down houses make it worse, until the town allows no new station.");
			p.Line("Adverts", "In the window of a town you can ask for more, such as adverts or new buildings.");
			p.Opens(Window::Towns, "Towns", "All towns", "How they grow, and what they think of you"); p.Build(Window::LandBar, BarItem::Trees);
			p.more = {Bus, Stations, Money};
			break;
		case Ships:
			p.Line("Dock", "Put a dock at the shore near a town or an industry, and another one on the same water.");
			p.Line("Shipyard", "Build a shipyard on this water too. There you buy ships.");
			p.Line("Warning", "Large ships need deep and wide water. The words beside the mouse say which ones can't come.");
			p.Line("Canal", "A canal joins two waters. Locks and aqueducts come by themselves.");
			p.Line("Weight", "Ships are slow, but they carry a lot, and open water costs nothing.");
			p.Far("Catchment", "So far the smallest dock reaches", DockOf(1).reach);
			p.Costs("Dock", "The smallest dock", DockOf(1).price); p.Costs("Shipyard", "A shipyard", tune::SHIPYARD_PRICE);
			p.Cheapest("Ship", "The cheapest ship", ShipModels(), [](const ShipModel &) { return true; });
			p.Build(Window::WaterBar, BarItem::Dock); p.Build(Window::WaterBar, BarItem::Shipyard); p.Build(Window::WaterBar, BarItem::Canal);
			p.more = {Topic::Cargo, Stations, Orders};
			break;
		case Aircraft: {
			p.Line("Airport", "Build two airports, each beside a town, far away from each other.");
			p.Line("Hangar", "Click on the hangar of an airport. There you buy aircraft.");
			p.Line("Straight", "Large aircraft need a long runway, and so a large airport.");
			if (w && p.Of(Setting::AirportRule) == 1) p.Line("Noise", "A town only bears so much noise. A large airport needs a large town, or must lie farther away.");
			if (w && p.Of(Setting::AirportRule) == 2) p.Line("Towns", "A town only allows a number of airports.");
			p.Line("Money", "Aircraft are fast and dear, so they earn best on long ways.");
			if (w) {
				const FieldSpec *best = nullptr;
				for (int i = 1; i <= FIELDS; i++) if (const FieldSpec &f = FieldOf(i); f.length > 0 && p.Year() >= f.from && p.Year() <= f.until && (!best || f.price < best->price)) best = &f;
				if (best) { p.Costs("Airport", "The cheapest airport", best->price); p.Far("Catchment", "So far it reaches", best->reach); }
			}
			p.Note("Airport", "The first airports", Say(std::to_string(LookOf(Window::AirBar, BarItem::Airport).from)));
			p.Note("Helicopter", "The first helicopters", Say(std::to_string(LookOf(Window::AirBar, BarItem::Heliport).from)));
			p.Cheapest("Aircraft", "The cheapest aircraft", PlaneModels(), [](const PlaneModel &m) { return !m.Rises(); });
			p.Build(Window::AirBar, BarItem::Airport); p.Build(Window::AirBar, BarItem::Heliport);
			p.more = {Towns, Stations, Orders, Money};
			break;
		}
		case Land:
			p.Line("Bridge", "A road or a track goes over water on a bridge and through a hill in a tunnel, by itself while you draw.");
			p.Line("Raise", "Raise, lower, smooth or flatten the land: hold the left mouse button.");
			p.Line("Mouse", "Ctrl and the wheel change the size of the brush, or the height of a line.");
			p.Line("Money", "Much earth costs much money. The price stands beside the mouse before you build.");
			p.Line("Undo", "You can take back what you built within the last minute.");
			p.Costs("Fell", "Each tree that must go", TREE_PRICE);
			p.Key(Deed::Undo); p.Key(Deed::Larger); p.Key(Deed::Smaller);
			p.Build(Window::LandBar, BarItem::Raise); p.Build(Window::LandBar, BarItem::Flatten); p.Build(Window::RailBar, BarItem::Bridge); p.Build(Window::RailBar, BarItem::Tunnel);
			p.more = {Railway, Towns, Topic::Keys};
			break;
		case Money:
			if (p.Of(Setting::Unlimited)) p.Line("Money", "In this game you can always spend money.");
			p.Line("Loan", "Borrow money in the window of your company, and pay it back when you can. It costs interest.");
			p.Line("Report", "Income and costs shows what earns money, and what costs it.");
			p.Line("Calendar", "Vehicles, stations and tracks cost money all the time, also when nobody uses them.");
			if (!p.Of(Setting::Unlimited)) p.Line("Warning", "A company that stays in debt is sold. It gets three warnings before that.");
			if (!w || p.Of(Setting::Subsidies)) p.Line("Subsidy", "A subsidy pays extra to the company that connects the two places first.");
			if (w) {
				if (const Company *c = Firm(*w, p.ask.company)) p.Note("Loan", "Your loan", Number(double(c->loan), Measure::Money));
				p.Note("Loan", "The most that you can borrow", Number(double(w->Money()->MostLoan()), Measure::Money));
				p.Note("Report", "Interest in a year", Say(In(Knob::Shown::Hundredths, p.Of(Setting::Interest))));
				if (!p.Of(Setting::Unlimited)) p.Note("Warning", "Months in debt until it is sold", Number(tune::SALE_DEBT, Measure::Count));
			}
			p.Opens(Window::Company, "Headquarters", "My company", "Loan, colours and headquarters"); p.Opens(Window::Books, "Report", "Income and costs", "By year"); p.Opens(Window::Subsidies, "Subsidy", "Subsidies", "Connections that pay extra");
			p.Opens(Window::History, "Story", "History book", "The years of your company"); p.Opens(Window::Medals, "Medal", "Achievements", "Medals that you keep on this computer");
			p.more = {Topic::Cargo, Stations, Service};
			break;
		case Camera:
			p.Line("Mouse", p.Likes().steering.middle ? "Hold the middle mouse button to turn the camera, and the right one to move it." : "Hold the right mouse button to turn the camera, and the middle one to move it.");
			p.Line("Search", "The wheel goes nearer or farther, to the point under the mouse.");
			p.Line("Map", "The map shows all the land. A click brings you there.");
			p.Line("SeeThrough", "Trees and houses can become glass, so that you see what lies behind them.");
			p.Line("Info", "Click on anything to open its window: a town, a station, a vehicle.");
			p.Line("List", "The icons at the left side of a window open what belongs together, such as towns, industries and stations.");
			p.Line("Pinned", "The next thing you open takes the place of that window. The arrow in its title goes back, and the pin keeps the window there.");
			for (const Deed d : {Deed::Map, Deed::Names, Deed::NorthUp, Deed::Glass, Deed::HideAll, Deed::Here}) p.Key(d);
			p.Opens(Window::SeeThrough, "SeeThrough", "See through", "What becomes glass, and colours on the land"); p.Opens(Window::Photo, "Camera", "Take a picture", "Of the land, large and without windows");
			p.more = {Topic::Keys, Time};
			break;
		case Time:
			p.Line("Clock", "The buttons beside the date let the time go faster, or stand still.");
			p.Line("Pause", "While it stands still you can go on building.");
			p.Line("Save", "The game saves by itself. You can also save under a name of your own.");
			p.Line("Load", "All saved games stand in the game menu, also those that were saved by themselves.");
			if (w) p.Note("Calendar", "The calendar", Say(In(Knob::Shown::Pace, p.Of(Setting::DayLength))));
			if (const int32_t every = p.Likes().save_every) p.Note("Save", "Minutes until it saves by itself again", Number(every, Measure::Count));
			for (const Deed d : {Deed::Pause, Deed::Faster, Deed::Slower, Deed::Save, Deed::Load}) p.Key(d);
			p.Opens(Window::Settings, "Settings", "Settings", "How often it saves, and the rules of this game");
			p.more = {Camera, Topic::Keys, Together};
			break;
		case Together:
			p.Line("Host", "Click on Play together in the game menu, and then on Open. Now others can join your game.");
			p.Line("Copy", "Send them the invitation that you copy there. Games at home are found without it.");
			p.Line("Search", "There is also a list of public games. Your own game is only on it when you choose Open to everybody.");
			p.Line("Companies", "Each player can have a company, or several build together in one.");
			p.Line("Chat", "Write to everybody or to your company, and show a place on the map.");
			p.Line("Pause", "Who opened the game decides about pause, speed and rules.");
			p.Line("Load", "Who comes back later still has the same company.");
			p.Key(Deed::Chat);
			p.Opens(Window::League, "Companies", "All companies", "Who does best");
			p.more = {Money, Time};
			break;
		case Topic::Keys:
			p.Line("Mouse", "The left button uses the tool, or opens what you click on.");
			p.Line("Halt", "A short press of the right button ends a line, or puts the tool away.");
			p.Line("Close", "Escape closes what is open, and then shows the main menu.");
			p.Line("Keyboard", "Everything can be done with the mouse. Keys are only quicker, and you can change them.");
			for (const Deed d : {Deed::Forward, Deed::Left, Deed::Back, Deed::Right, Deed::TurnLeft, Deed::TurnRight, Deed::Road, Deed::Track, Deed::Station, Deed::Undo, Deed::Map, Deed::Pause, Deed::Save, Deed::CloseAll, Deed::Help, Deed::KeyList}) p.Key(d);
			p.shows.push_back(Press(200, "Keyboard", "All keys", "The whole list, where you can change them", Go(Open(p.ask, Window::Keys))));
			p.more = {Camera, Land, Time};
			break;
		default: break;
	}
}

/** What the page says about `find`, in the words that the player reads. Nothing: it is another page. */
std::optional<std::string> Says(const Writing &p, const Leaf &leaf, const std::string &find, const Language *tongue)
{
	auto hit = [&](const std::string &text) { return Found(text, find) || (tongue && Found(tongue->Say(text), find)); };
	if (hit(leaf.name) || hit(leaf.tip) || hit(leaf.words)) return leaf.tip;
	for (const auto *rows : {&p.lines, &p.facts}) for (const Row &r : *rows) if (hit(r.cells[0].text)) return r.cells[0].text;
	return {};
}

Topic OfKind(uint8_t kind, Topic otherwise)
{
	switch (Kind(kind)) { case Kind::Train: return Topic::Railway; case Kind::Road: return Topic::Bus; case Kind::Ship: return Topic::Ships; case Kind::Plane: return Topic::Aircraft; default: return otherwise; }
}

} // namespace

Ask HelpOn(const Ask &me, Topic topic) { return Open(me, Window::Help, uint32_t(topic)); }

Topic TopicOf(const Ask &a)
{
	using enum Window;
	const BarItem item = BarItem(a.about);
	switch (a.window) {
		case Fleet: case Shop: case Models: return OfKind(a.kind, Topic::Depots);
		case Shed: return Topic::Depots;
		case Vehicle: case Orders: case AddOrders: case Times: case Groups: return Topic::Orders;
		case Replace: case Advice: return Topic::Service;
		case Window::Map: case View: case SeeThrough: case Photo: case Here: return Topic::Camera;
		case Towns: case Town: case Building: case Districts: case District: case Trees: return Topic::Towns;
		case Industries: case Industry: case NewIndustry: case Chain: return Topic::Industries;
		case Window::Station: case Stations: case PlaceStation: return Topic::Stations;
		case Waypoint: return Topic::Orders;
		case Play: case Players: case Chat: case HouseRules: return Topic::Together;
		case Company: case Books: case Subsidies: case League: case History: case Medals: return Topic::Money;
		case Graphs: return a.tab == int32_t(GraphTab::Prices) ? Topic::Cargo : Topic::Money;
		case Window::Game: case Saves: return Topic::Time;
		case Keys: return Topic::Keys;
		case PlaceSignals: case CloseTrack: return Topic::Signals;
		case ChangeTrack: case RailBar: return Topic::Railway;
		case RoadBar: case ChangeRoad: case Crossing: return Topic::Bus;
		case TramBar: return Topic::Tram;
		case WaterBar: case PlaceDock: case River: return Topic::Ships;
		case AirBar: case PlaceAirport: case Airfield: return Topic::Aircraft;
		case PlaceIndustry: return Topic::Cargo;
		case PlaceHead: case PlaceTown: return Topic::Land;
		case LandBar: case Mould: case ShapeLand: case ClearArea: case Demolish: case ChangeBridge: return Topic::Land;
		case PlaceStop: return item == BarItem::TruckStop ? Topic::Truck : item == BarItem::TramStop ? Topic::Tram : Topic::Bus;
		case PlaceDepot: return item == BarItem::Shipyard ? Topic::Ships : Topic::Depots;
		case Draw: return item == BarItem::Loop || item == BarItem::SecondTrack ? Topic::Signals : item == BarItem::Bridge || item == BarItem::Tunnel ? Topic::Land
			: a.tab == 0 ? Topic::Railway : a.tab == 2 ? Topic::Tram : a.tab == 3 ? Topic::Ships : Topic::Bus;
		default: return Topic::None;
	}
}
Ask HelpHere(const Ask &me, const Hand *hand, const Ask *front)
{
	for (const Ask *a : {hand ? &hand->ask : nullptr, front}) if (a) if (const Topic t = TopicOf(*a); t != Topic::None) return HelpOn(me, t);
	return HelpOn(me);
}

NextStep Pointer(const Act::Show &show, Window open)
{
	NextStep s;
	s.text = "Here"; // Only so that it counts: nobody reads it.
	if (open != show.bar || !show.item) s.bar = show.bar;
	else s.press = [item = show.item](const Act &a) { return a.go && a.go->about == item && IsTool(a.go->window); };
	return s;
}

/** The lesson that teaches what a page tells. */
static Lesson LessonOn(Topic topic)
{
	switch (topic) {
		case Topic::Bus: return Lesson::Bus;
		case Topic::Truck: return Lesson::Freight;
		case Topic::Railway: return Lesson::Railway;
		case Topic::Signals: return Lesson::Signals;
		case Topic::Ships: return Lesson::Ship;
		case Topic::Aircraft: return Lesson::Aircraft;
		default: return Lesson::None;
	}
}

Sheet MakeHelp(const World *w, const Ask &ask)
{
	Sheet s;
	const Topic topic = Topic(ask.about < uint32_t(Topic::COUNT) ? ask.about : 0);
	const Leaf &leaf = LeafOf(topic);
	s.title = leaf.name; s.icon = leaf.icon;
	if (topic == Topic::None) {
		Part find, tiles;
		find.kind = tiles.kind = Part::Kind::Buttons;
		find.buttons.push_back(Search(1, ask, "a word"));
		for (int i = 1; i < int(Topic::COUNT); i++) {
			const Leaf &l = LeafOf(Topic(i));
			std::string tip = l.tip;
			if (!ask.find.empty()) {
				Writing p{w, ask};
				Write(p, Topic(i));
				const auto says = Says(p, l, ask.find, ask.taste ? ask.taste->tongue.get() : nullptr);
				if (!says) continue;
				tip = *says;
			}
			Ask page = ask;
			page.about = uint32_t(i);
			Button b = Press(10 + i, l.icon, l.name, tip, Go(page));
			b.picture = l.picture;
			tiles.buttons.push_back(std::move(b));
		}
		s.parts.push_back(std::move(find));
		if (!tiles.buttons.empty()) s.parts.push_back(std::move(tiles));
		else { Part none; none.rows.push_back(Sentence("No page has these letters. Try another word.", Tone::Dim)); s.parts.push_back(std::move(none)); }
		return s;
	}
	s.back = ask; s.back->about = 0;
	Writing p{w, ask};
	Write(p, topic);
	Part say, show, facts, more;
	say.picture = leaf.picture; say.rows = std::move(p.lines);
	s.parts.push_back(std::move(say));
	if (const Lesson l = LessonOn(topic); l != Lesson::None) {
		Ask a;
		a.window = Window::Lessons; a.company = ask.company; a.player = ask.player; a.about = uint32_t(l);
		Button b = Press(190, "Start", "Lesson", "Learn it by doing it, in a world of its own", Go(a));
		b.shape = Shape::Main;
		p.shows.insert(p.shows.begin(), std::move(b));
	}
	if (!p.shows.empty()) { show.kind = Part::Kind::Buttons; show.title = "Show me"; show.buttons = std::move(p.shows); s.parts.push_back(std::move(show)); }
	if (!p.facts.empty()) { facts.kind = Part::Kind::Facts; facts.title = topic == Topic::Cargo ? "Ten units over five kilometres, in time" : topic == Topic::Keys ? "Keys" : w ? "In this game" : "Good to know"; facts.rows = std::move(p.facts); s.parts.push_back(std::move(facts)); }
	more.kind = Part::Kind::Buttons; more.title = "See also";
	for (const Topic t : p.more) { Ask page = ask; page.about = uint32_t(t); more.buttons.push_back(Press(100 + int32_t(t), LeafOf(t).icon, LeafOf(t).name, LeafOf(t).tip, Go(page))); }
	s.parts.push_back(std::move(more));
	return s;
}

const std::vector<Maker> &HelpWindows()
{
	static const std::vector<Maker> LIST = {{Window::Help, "Help", [](const World &w, const Ask &ask) { return MakeHelp(&w, ask); }, false}};
	return LIST;
}

} // namespace rvui
