// Riverfold: vehicles of all four kinds in one way, for the windows. Not for the game.
#pragma once
#include "rvui/vehicles.h"
#include "rv/safe.h"

namespace rvui {

using rv::Unit;

/** What the rules want to know when they put something into words. They change nothing here, but they ask for the whole world as it is during a step. */
struct Eyes {
	const rv::World &world;
	rv::Place place;
	rv::Dispatch::Scene scene;
	explicit Eyes(const rv::World &w) : world(w), place(w.Here()), scene{const_cast<rv::Economy &>(*w.Money()), const_cast<rv::Stations &>(*w.Stops()), this->place, const_cast<rv::Locks *>(&w.Sluices()), const_cast<rv::Leaves *>(&w.Openings())} {}
	Eyes(const Eyes &) = delete;
};

/** A model of any kind, as the windows show it. */
struct Model {
	std::string name, about;
	const char *icon = "";
	const char *what = "";                 ///< "engine", "wagon", "bus"
	int32_t from = 0, until = 0, life = 0, kmh = 0, power = 0, pull = 0, tonnes = 0, length = 0, reliability = 0, room = 0, mail = 0;
	int64_t price = 0, running = 0;        ///< Cents, before difficulty and the rise of costs.
	rv::Cargo load = rv::NOTHING;
	uint32_t looks = 0;
	bool leads = true;                     ///< Not a wagon.
	int32_t partner = -1;
	rv::Rail needs = rv::Rail::Plain;
	bool tram = false, cab = true;         ///< Cab: at both ends. Without it a tram needs a loop or a yard with bays where its rails end.
	int32_t runway = 0, range = 0;
	bool Takes(rv::Cargo kind) const { return this->room > 0 && rv::Known(kind) && (kind == this->load || (this->looks >> int(rv::SpecOf(kind).look) & 1)); }
};
size_t ModelsOf(Kind kind);                ///< How many there are.
Model ModelOf(Kind kind, uint16_t model);  ///< Its name is that of the maker. See Dispatch::ModelName.

const rv::Dispatch &AllOf(const rv::World &w, Kind kind);
const Unit *Find(const rv::World &w, Kind kind, uint32_t id); ///< Null: gone.
void Each(const rv::World &w, Kind kind, uint8_t company, const rv::SafeFunction<void(Kind, const Unit &)> &visit); ///< Kind::All: every kind.
std::string StatusOf(const Eyes &eyes, Kind kind, const Unit &u);
std::string NoRoom(const rv::World &w, Kind kind, const Unit &u, uint32_t *where = nullptr); ///< Why it carries something round and round: no industry on its line has room for that. Empty: it has. Where: the station.
int32_t BuiltOf(Kind kind, const Unit &u); ///< Day of its oldest engine.
int32_t LifeOf(Kind kind, const Unit &u);  ///< Years.
int64_t ValueOf(const rv::World &w, Kind kind, const Unit &u);
Vec2 PlaceOf(const rv::World &w, Kind kind, const Unit &u);
std::vector<uint16_t> ModelsIn(Kind kind, const Unit &u); ///< In order, with each wagon.
const char *IconOf(Kind kind, const Unit &u);
rv::Cargo KindOf(const Unit &u);           ///< What it carries most of. NOTHING: it has no room.

const char *Word(Kind kind, bool many = false); ///< "train"
const char *ShedWord(Kind kind);           ///< "depot"
struct Shed { uint32_t id = 0; Kind kind = Kind::Train; uint8_t company = 0; std::string name; Vec2 p; bool tram = false; };
std::vector<Shed> ShedsOf(const rv::World &w, Kind kind, uint8_t company); ///< Where vehicles are bought: depots, shipyards, airports with a hangar.
/** Ask::filter of the shop. From BASKET on: models of the new train, each one more than its number. */
enum ShopFilter : size_t { WHAT, CARGO, HIDDEN, SHOWN, BASKET };
std::string NotHere(const rv::World &w, uint8_t company, const Shed &shed, uint16_t model); ///< Why this company can't buy it here, apart from the money. Empty: it can.
std::string GroupName(const rv::World &w, Kind kind, uint32_t group);
/** Waypoints, buoys and points for aircraft: all of a kind that a company may use. */
struct Beacon { uint32_t id = 0; std::string name; Vec2 p; };
std::vector<Beacon> BeaconsOf(const rv::World &w, Kind kind, uint8_t company);
bool Within(const rv::Dispatch &all, uint32_t group, uint32_t in); ///< In this group, or in one inside it.
std::string Natural(const std::string &name); ///< For sorting: "Train 9" comes before "Train 10".
Ask About(const Ask &from, Window window, Kind kind, uint32_t id); ///< Another window, for the same player.

std::optional<Vec3> GoalOf(const rv::World &w, Kind kind, const rv::Order &o); ///< Where an order goes. Nothing for a question and the nearest depot, and for what is gone. The height is not always known.
int32_t BetterFor(const rv::World &w, Kind kind, uint8_t company, uint16_t model); ///< The newest model for sale that can take its place, and is worse in nothing that a line needs. -1: none.
double Until(const rv::World &w, Kind kind, const Unit &u, Vec2 to); ///< About how many seconds it still needs, from the distance and its speed.
int32_t RoomOf(Kind kind, uint16_t model, rv::Cargo cargo); ///< Room of one such model for this cargo.
int64_t RenewCost(const rv::World &w, Kind kind, const Unit &u); ///< Cents that RenewNow takes, less what the old one brings. 0: nothing to renew.
inline Tone Profit(int64_t cents) { return cents < 0 ? Tone::Bad : cents > 0 ? Tone::Good : Tone::Dim; }

/** A command that every kind of vehicle knows, for this kind. */
template <class T> rv::Command Tell(const Ask &ask, Kind kind, T what)
{
	switch (kind) {
		case Kind::Road: return By(ask, rv::TrafficCommand{std::move(what)});
		case Kind::Ship: return By(ask, rv::ShipCommand{std::move(what)});
		case Kind::Plane: return By(ask, rv::PlaneCommand{std::move(what)});
		default: return By(ask, rv::TrainCommand{std::move(what)});
	}
}

std::string MoveOrder(const rv::World &w, const Ask &ask, int from, int to, Act &act); ///< In orders.cpp: another place in the list. Gives why not, or nothing.

/* Shared by the window of a vehicle and that of a depot: see vehicle.cpp. */
rv::Command SellAll(const Ask &ask, Kind kind, uint32_t id);
rv::Command CopyOf(const Ask &ask, Kind kind, uint32_t id, uint32_t shed, bool share);
rv::Command RefitFor(const Ask &ask, Kind kind, uint32_t id, rv::Cargo cargo);
std::string NoGoal(const rv::World &w, Kind kind, const Unit &u); ///< Why a vehicle in a depot cannot leave: it has no orders. Empty: it can.
std::string NotStanding(Kind kind, const Unit &u); ///< Why it cannot be changed now. Empty: it can.
std::vector<Option> Refits(const rv::World &w, Kind kind, const Unit &u);
Button RefitButton(const rv::World &w, const Ask &ask, Kind kind, const Unit &u, int32_t id);
Button Rename(const Ask &ask, int32_t id, const std::string &now, const std::string &tip, rv::SafeFunction<rv::Command(const std::string &)> make);

} // namespace rvui
