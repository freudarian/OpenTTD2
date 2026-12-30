// Riverfold: add-ons: own vehicles, houses, industries and town names, written as a text. See Docs/add-ons.md.
//
// The add-ons of a game are chosen before it begins, and never change while it runs. All lists of things to buy and to build
// come from one Catalog, which holds what is built in and what the add-ons say. A saved game holds the texts of its add-ons, so it
// always opens, also for a player who joins and has none of them. Only pictures and sounds can be missing then.
#pragma once
#include "rv/archive.h"
#include "rv/industry.h"
#include "rv/planes.h"
#include "rv/ships.h"
#include "rv/station.h"
#include "rv/traffic.h"
#include "rv/train.h"
#include <deque>
#include <map>

namespace rv {

/** What an add-on can bring or change. */
enum class Good : uint8_t { Train, Road, Ship, Aircraft, House, Industry, Cargo, Names, Bridge, Track, Station, Object, COUNT };
const char *WordOf(Good kind); ///< "train", as in the text of an add-on.

/* ---------------------------------------------------------------- The text of one add-on */

struct AddOnProblem { std::string addon; int line = 0; std::string text; };

struct AddOn {
	struct Line { int number = 0; std::string word, rest; };
	struct Block { int line = 0; Good kind = Good::Train; bool change = false; std::string key; std::vector<Line> lines; };
	struct Need { std::string key; int32_t version = 1; };
	/** Something that the player can choose before the game. */
	struct Option { std::string key, name; int32_t normal = 0, least = 0, most = 1, step = 1; };
	/** A picture, a sound or a language. The rules only pass these on. The path is inside the folder of the add-on. */
	struct File { std::string kind, key, path; };
	std::string key, name, maker, license, about;
	int32_t version = 1;
	std::vector<Need> needs;
	std::vector<std::string> against;      ///< Cannot be used together with these.
	std::vector<Option> options;
	std::vector<Block> blocks;
	std::vector<File> files;
};
/** Reads the text (UTF-8). False: it cannot be used, and the problems say in which lines. */
bool ReadAddOn(const std::string &text, AddOn &out, std::vector<AddOnProblem> &problems);

/** An add-on in a game: its text, and what the player has chosen. */
struct UsedAddOn {
	std::string text;
	std::map<std::string, int32_t> chosen; ///< Of its options. Those that are not here are normal.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.text, s.chosen); }
};

/* ---------------------------------------------------------------- Everything that exists in a game */

/** Where a thing comes from, and how it looks. */
struct Origin {
	std::string key;                       ///< "kestrel", or "alps:edelweiss".
	int32_t like = 0;                      ///< The built-in one whose picture fits when it has none of its own.
	std::string picture;                   ///< A file of its add-on, or empty.
	int32_t addon = -1;                    ///< Its place in Catalog::addons. -1: built in.
};
struct NameParts { const char *name = ""; std::vector<const char *> first, last, river, coast, hill, before; };

/** Never changes, and is never deleted, so every thread can read it. */
struct Catalog {
	std::vector<UsedAddOn> used;
	std::vector<AddOn> addons;
	/** How many built-in trains, road vehicles, ships and aircraft stand before those of add-ons. Later versions of the game have more. In an older game those come behind the add-ons, so that every number means what it did. */
	using Counts = std::array<int32_t, 4>;
	Counts own{};
	uint64_t digest = 0;                   ///< Of the texts and what was chosen. 0: no add-ons.
	std::vector<TrainModel> trains;
	std::vector<RoadModel> roads;
	std::vector<ShipModel> ships;
	std::vector<PlaneModel> planes;
	std::vector<BuildingSpec> houses;      ///< In the place of BuildingKind::COUNT stands nothing real. The same for industries.
	std::vector<WorksSpec> works;
	std::vector<std::pair<int32_t, int32_t>> years; ///< In which each industry is built.
	std::vector<Slots> slots;
	std::vector<CargoSpec> cargos;
	std::vector<BridgeSpec> bridges;       ///< In the place of COUNT stands nothing real here too.
	std::vector<RailSpec> rails;
	std::vector<StyleSpec> styles;         ///< Of stations.
	std::vector<MarkSpec> marks;           ///< Objects in the landscape.
	std::vector<NameParts> names;          ///< Only those of add-ons. The first one is NameStyle(COUNT + 1).
	std::array<std::vector<Origin>, size_t(Good::COUNT)> from;
	std::deque<std::string> texts;         ///< Keeps what the names above point to.
	std::vector<std::string> log;          ///< What each add-on brought, changed and left out, in order. For makers.

	int Find(Good kind, const std::string &key) const; ///< By its key or its name. -1: there is none.
	/** All that can be said about a thing, in the words of an add-on. For makers: copy it, and change what you like. */
	std::string Describe(Good kind, int number) const;
};

const Catalog &Goods();                    ///< That of the game that runs now.
/** Puts add-ons in this order into a catalog. Null when something is wrong. */
std::unique_ptr<Catalog> MakeCatalog(const std::vector<UsedAddOn> &used, std::vector<AddOnProblem> &problems, const Catalog::Counts *own = nullptr); ///< Own: only for a saved game.
/** From now on Goods() has these. Not while a World exists, except when they are the same. Call it before MapPlan::Make for a new game. Unpack() does it by itself. */
bool UseAddOns(const std::vector<UsedAddOn> &used, std::vector<AddOnProblem> &problems, const Catalog::Counts *own = nullptr);
/** Counts the worlds, so that nobody takes away the models from under them. */
struct WorldHere { WorldHere(); ~WorldHere(); WorldHere(const WorldHere &) : WorldHere() {} WorldHere &operator=(const WorldHere &) { return *this; } };

const char *WhatIs(LandmarkKind kind);     ///< "A lighthouse", to begin a sentence with.

/** The built-in one whose picture fits. */
inline BuildingKind LikeOf(BuildingKind kind) { const auto &all = Goods().from[size_t(Good::House)]; return size_t(kind) < all.size() ? BuildingKind(all[size_t(kind)].like) : BuildingKind::Cottage; }
inline Works LikeOf(Works kind) { const auto &all = Goods().from[size_t(Good::Industry)]; return size_t(kind) < all.size() ? Works(all[size_t(kind)].like) : Works::Factory; }
inline BridgeKind LikeOf(BridgeKind kind) { const auto &all = Goods().from[size_t(Good::Bridge)]; return size_t(kind) < all.size() ? BridgeKind(all[size_t(kind)].like) : BridgeKind::Stone; }
inline Cargo LikeOf(Cargo kind) { const auto &all = Goods().from[size_t(Good::Cargo)]; return size_t(kind) < all.size() ? Cargo(all[size_t(kind)].like) : Cargo::Goods; }
inline StationStyle LikeOf(StationStyle style) { const auto &all = Goods().from[size_t(Good::Station)]; return size_t(style) < all.size() ? StationStyle(all[size_t(style)].like) : StationStyle::Village; }
inline LandmarkKind LikeOf(LandmarkKind kind) { const auto &all = Goods().from[size_t(Good::Object)]; return size_t(kind) < all.size() ? LandmarkKind(all[size_t(kind)].like) : LandmarkKind::Transmitter; }
inline Rail LikeOf(Rail kind) { return SpecOf(kind).like; }

inline std::pair<int32_t, int32_t> YearsOf(Works kind) { const auto &all = Goods().years; return all[std::min(size_t(kind), all.size() - 1)]; } ///< In which it is built.

/* ---------------------------------------------------------------- Lists that players keep */

/** A list of add-ons in their order, with what was chosen, under a name. */
struct Preset {
	struct Item { std::string key; int32_t version = 1; std::map<std::string, int32_t> chosen; };
	std::string name;
	std::vector<Item> items;
};
std::string WritePreset(const Preset &preset);
bool ReadPreset(const std::string &text, Preset &out);
/** Takes the texts from those on this computer. What is missing or older comes as a sentence for each. */
std::vector<UsedAddOn> Gather(const Preset &preset, const std::vector<std::string> &texts, std::vector<std::string> &missing);
/** An order in which everything stands behind what it needs. Otherwise as it was. */
void PutInOrder(std::vector<UsedAddOn> &used);

} // namespace rv
