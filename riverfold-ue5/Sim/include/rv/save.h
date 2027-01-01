// Riverfold: saving a whole game, and loading it again. See Docs/saving.md.
#pragma once
#include "rv/world.h"
#include <filesystem>

namespace rv {

/** A game at one moment. It never changes, and shares most of its memory with the game. */
struct Frozen {
	std::shared_ptr<const MapPlan> map;
	uint64_t map_digest = 0, tick = 0;
	Vec2 town;
	std::vector<std::pair<int, TilePtr>> tiles;
	NetworkPtr net;
	std::vector<Train> trains;
	std::map<uint8_t, uint32_t> train_of;
	std::shared_ptr<const Woods> woods;
	Scars scars;
	std::shared_ptr<const Painted> paint;
	Economy economy;
	Towns towns;
	Stations stations;
	Railway railway;
	std::shared_ptr<const Traffic> traffic;
	std::shared_ptr<const Ships> ships;
	std::shared_ptr<const Planes> planes;
	std::vector<TownSpot> spots;
	std::shared_ptr<const Lands> lands;
	std::map<uint32_t, Sign> signs;
	uint32_t next_sign = 1;
	std::map<uint32_t, Kept> kept;
	Locks locks;
	Leaves leaves;
	Flood flood;
	Story story;
	Disasters disasters;
	Rivals rivals;
	Scripts scripts;
	const Catalog *goods = nullptr;            ///< Its add-ons.
	uint8_t waits = 0;                         ///< 1: trains, 2: road vehicles, 4: ships, 8: aircraft must still look at new stations.
};

/** What the list of saved games shows. It stands at the start, so it can be read without the rest. */
struct SaveCard {
	struct AddOn {
		std::string name, version;
		template <class S, class A> static void Fields(S &s, A &a) { a(s.name, s.version); }
	};
	/* The game fills in these, but not the add-ons. */
	std::string name;
	int64_t saved = 0;               ///< Seconds since 1970.
	std::vector<uint8_t> picture;    ///< A PNG.
	std::vector<AddOn> add_ons;
	/* Pack() fills in these. */
	std::string company;             ///< Empty as long as it has no name.
	int64_t cash = 0;
	int32_t people = 0, towns = 0;   ///< On the whole map.
	int32_t day = 0;                 ///< Of the calendar, see DateOf().
	int32_t width = 0, depth = 0;    ///< Kilometres.
	Climate climate = Climate::Mild;
	uint64_t ticks = 0;              ///< Played time, in steps of 1/20 s.
	uint32_t version = 0;            ///< Of the rules that wrote it. Not in Fields: it comes before.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.name, s.saved, s.picture, s.add_ons, s.company, s.cash, s.people, s.towns, s.day, s.width, s.depth, s.climate, s.ticks); }
};

/** Writes a game as bytes. @param company Whose name and money the card shows. */
std::vector<uint8_t> Pack(const Frozen &game, SaveCard card, uint8_t company, const Parallel &parallel);
/** Reads only the card. The bytes may stop after it. False with a sentence for the player. */
bool ReadCard(const std::vector<uint8_t> &bytes, SaveCard &out, std::string &problem);
/** Another name on the card. Nothing else is touched. False with a sentence for the player. */
bool NameSave(std::vector<uint8_t> &bytes, const std::string &name, std::string &problem);
/** Makes the game again. Null with a sentence for the player. @param known A map that is already in memory. It is used if it is the same one. */
std::unique_ptr<World> Unpack(const std::vector<uint8_t> &bytes, const Parallel &parallel, std::string &problem, const MapProgress &progress = {}, std::shared_ptr<const MapPlan> known = nullptr);
/** A second world that goes on from there as the first one would, on any thread. It shares with the first what neither changes in place: streets, land, woods. Both need the same add-ons. Null: the parts don't fit together. */
std::unique_ptr<World> Thaw(const Frozen &game, const Parallel &parallel);

/** Where the previous save with this name goes. */
std::filesystem::path OlderSave(const std::filesystem::path &file);
/** Writes a file so that at every moment a good one is there: the new one, or the one before. */
/** @param proof The map of this game: then the bytes are first loaded again, and nothing is written when that fails. */
bool WriteSave(const std::filesystem::path &file, const std::vector<uint8_t> &bytes, std::string &problem, std::shared_ptr<const MapPlan> proof = nullptr, const Parallel &parallel = {});
bool WholeSave(const std::vector<uint8_t> &bytes);     ///< All its parts are there and fit their seals. A quick look: it makes no world of it.
bool WholeSave(const std::filesystem::path &file);
bool WriteWhole(const std::filesystem::path &file, const std::vector<uint8_t> &bytes, std::string &problem); ///< Onto the disk, and reads it again to compare. When something is wrong the file is gone.
bool ReadSave(const std::filesystem::path &file, std::vector<uint8_t> &out, std::string &problem);
bool ReadCard(const std::filesystem::path &file, SaveCard &out, std::string &problem); ///< Reads no more of the file than the card.

} // namespace rv
