// Riverfold: one set of icons for all tools, windows and buttons. Drawn by code, like the faces: the game makes textures from them.
#pragma once
#include "shape.h"
#include <cstdint>
#include <vector>

namespace rv::art {

/** New ones only at the end of a row. The cargos have the order of rv::Cargo, from Icon::People. */
#define RV_ART_ICONS(X) \
	/* Tools */ X(Look) X(Raise) X(Lower) X(Smooth) X(Flatten) X(Slope) X(Terrace) X(Cliff) X(Beach) X(River) X(Plant) X(Fell) X(Rock) X(Clear) X(Remove) X(Undo) X(Redo) X(BuyLand) X(Sign) X(Wall) X(Steps) X(Design) \
	/* Roads and tracks */ X(Street) X(Country) X(Avenue) X(Highway) X(Footpath) X(Cycleway) X(OneWay) X(TramRails) X(Track) X(Wires) X(Monorail) X(Maglev) X(Canal) X(Lock) X(Bridge) X(OpenBridge) X(Tunnel) X(LevelCrossing) X(Roundabout) X(TrafficLight) X(Priority) X(Toll) X(Convert) X(Closed) \
	/* Stations and what belongs to them */ X(Station) X(BusStop) X(TruckStop) X(Yard) X(Dock) X(Shipyard) X(Airport) X(Helipad) X(Depot) X(Signal) X(PathSignal) X(Waypoint) X(Buoy) X(Entrance) X(Hall) X(Catchment) \
	/* Vehicles */ X(Train) X(Diesel) X(Electric) X(Coach) X(Wagon) X(Bus) X(Truck) X(Tram) X(Ship) X(Aircraft) X(Helicopter) X(Car) X(MonorailTrain) X(MaglevTrain) \
	/* What a vehicle does */ X(Start) X(Halt) X(TurnRound) X(PassSignal) X(ToDepot) X(Refit) X(Service) X(Renew) X(Sell) X(Orders) X(SkipOrder) X(Shared) X(FullLoad) X(Unload) X(Transfer) X(Wait) X(Condition) X(Timetable) X(Group) X(Speed) X(Weight) X(Power) X(Age) X(Broken) X(Crash) X(Lost) \
	/* Windows */ X(Money) X(Loan) X(Towns) X(Industries) X(News) X(Companies) X(Headquarters) X(Game) X(Map) X(League) X(Graph) X(Subsidy) X(Report) X(Goals) X(Story) X(Settings) X(Sound) X(Music) X(Save) X(Load) X(Credits) X(Rivals) X(Addons) X(Language) X(Players) X(Chat) X(Host) X(Finish) \
	/* On all windows */ X(Pause) X(Play) X(Fast) X(Fastest) X(Close) X(Back) X(Next) X(Up) X(Down) X(Plus) X(Minus) X(Check) X(Search) X(Filter) X(Sort) X(List) X(Help) X(Info) X(Warning) X(Locked) X(Unlocked) X(Seen) X(Hidden) X(Camera) X(Home) X(Place) X(Copy) X(Edit) X(Colours) X(Dice) X(Bin) \
	/* Views of the map, and feelings */ X(Owners) X(Traffic) X(Flows) X(Happy) X(Fair) X(Sad) X(Person) X(House) X(Trees) \
	/* Weather and time */ X(Sun) X(Moon) X(Cloud) X(Rain) X(Storm) X(Snow) X(Fog) X(Spring) X(Summer) X(Autumn) X(Winter) X(Clock) X(Calendar) \
	/* Cargo */ X(People) X(Mail) X(Coal) X(IronOre) X(Stone) X(Wood) X(Grain) X(Animals) X(Fish) X(Oil) X(Steel) X(Planks) X(Fuel) X(Chemicals) X(Food) X(Goods) X(Valuables) X(Paper) X(Gold) X(Fruit) X(CopperOre) X(Copper) X(Rubber) X(Gems) X(Water) X(Buttons) X(Yarn) X(PaintCans) X(Moonberries) X(Kites) X(Plush) X(Jam) \
	/* The music player */ X(Mute) X(PreviousSong) X(NextSong) \
	/* What a company can ask of a town */ X(Adverts) X(RoadWorks) X(Statue) X(NewBuildings) X(Exclusive) X(Bribe) \
	/* More views, windows and settings */ X(Heights) X(Noise) X(SeeThrough) X(Pinned) X(RollUp) X(Unroll) X(FullScreen) X(Keyboard) X(Mouse) X(Currency) X(Quality) X(Feast) X(Disaster) X(Rules) \
	/* The bars to build with */ X(Aqueduct) X(TramStop) X(DepotRoad) X(DepotTram) X(Hangar) X(Rotate) X(Mirror) X(Straight) X(Curve) X(KeepSlope) X(Join) X(Spacing) X(Ruler) X(WaypointRoad) X(WaypointAir) X(ConvertRoad) \
	/* Beautiful land, full shops and great works of towns */ X(Scenic) X(Shops) X(Park) X(MarketHall) X(Theatre) X(Stadium) \
	/* A narrow road in the desert */ X(Lane) \
	/* The seat of the driver */ X(Drive) \
	/* Achievements */ X(Medal)

enum class Icon : uint16_t {
#define RV_ART_ICON(name) name,
	RV_ART_ICONS(RV_ART_ICON)
#undef RV_ART_ICON
	End
};
constexpr int ICONS = static_cast<int>(Icon::End);
/** A small sign in the lower right corner. So "new station" is Icon::Station with Badge::Plus. */
enum class Badge : uint8_t { None, Plus, Minus, Check, Cross, Arrow, Coin, Lock, Star, Gear, End };

struct IconArt {
	Icon icon = Icon::Look;
	Badge badge = Badge::None;
	int size = 64;                 ///< Pixels, square.
	V3 accent = Rgb(0xD2503C);     ///< Of vehicles, flags and roofs: the colour of a company, when the button is about one.
	double rim = .07;              ///< A light edge around it, so that it can be read on any ground. Half the picture is 1. 0: none.
	V3 edge = Rgb(0xFFF8E8);       ///< Its colour. On light paper a dark one is better, such as 0x5A4A42.
};
/** Four bytes for each pixel: red, green, blue (sRGB) and alpha, not multiplied, from the top row down. */
std::vector<uint8_t> DrawIcon(const IconArt &icon);
/** All icons in rows, for one texture: icon i lies at column i % columns and row i / columns. */
std::vector<uint8_t> DrawIcons(int size, int columns, int &width, int &height);
const char *NameOf(Icon icon); ///< Its name here, for lists and tests. Not for players.

} // namespace rv::art
