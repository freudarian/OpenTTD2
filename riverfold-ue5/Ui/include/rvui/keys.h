// Riverfold: one table of all that a key can do, the player's own keys, and a window that shows and changes them. Without Unreal. See Docs/keys.md.
//
//     Keyboard keyboard;                                  // One for each player.
//     each picture:   std::vector<std::string> down;
//                     for (const std::string &name : keyboard.Watch(taste)) if (that key is down, or was just pressed) down.push_back(name);
//                     Keyboard::Now now = keyboard.Step(taste, down, scopes, typing);
//                     if (now.Held(Deed::Forward)) ...;   for (Deed d : now.hit) ...;
//
// The names of keys are those of Unreal's FKey: "W", "One", "SpaceBar", "LeftControl".
#pragma once
#include "rvui/sheet.h"
#include <bitset>

namespace rvui {

/** Everything that has a key. Kept by its word (see SpecOf), so the order may change. */
enum class Deed : uint16_t {
	/* The camera. */
	Forward, Back, Left, Right, TurnLeft, TurnRight, Quicker, Nearer, Farther, Follow, Drive, Home, NorthUp,
	KeepPlace1, KeepPlace2, KeepPlace3, KeepPlace4, GoPlace1, GoPlace2, GoPlace3, GoPlace4,
	/* What is shown. */
	Names, Glass, GlassTrees, GlassHouses, GlassIndustries, GlassStations, GlassBridges, GlassWires, Light, HideAll, Picture,
	/* Tools. */
	Raise, Lower, Smooth, Flatten, Road, Track, Station, Depot, Signal, Train, Remove, AllTools, Here, Undo, Redo, Price,
	/* While a road or a track is drawn, or land is shaped. */
	NextKind, Straight, Steady, Bridge, Opens, Beside, OneWay, Rails, Higher, Deeper, Larger, Smaller,
	/* While something is placed: a depot, a station, signals. */
	TurnIt, TurnBack, More, Fewer, NextSort, KeepApart, DeepWater,
	/* Windows. */
	Help, KeyList, Map, Money, Towns, Industries, Stations, News, Vehicles, Trains, RoadVehicles, Ships, Aircraft, Groups, Company, Graphs, League, Subsidies, Goals, Settings, Chat, Credits, CloseAll, Inspect, Console, ///< The last two only with Taste::makers. The console is a matter of the game: see console.h.
	/* The game. */
	Pause, Faster, Slower, Save, Load,
	/* Music. */
	Player, NextSong, LastSong, PauseSong, Mute,
	COUNT
};
/** Where a key works. Two deeds can have the same key when they never work at the same time. */
enum class Scope : uint8_t { Always, Drawing, DrawRoad, DrawTrack, Brush, Placing, COUNT }; ///< Drawing: a road or a track. Placing: a depot, a station or signals.
constexpr uint32_t BitOf(Scope s) { return 1u << int(s); }
constexpr uint32_t WITH_NOTHING = BitOf(Scope::Always), WITH_ROAD = WITH_NOTHING | BitOf(Scope::Drawing) | BitOf(Scope::DrawRoad), WITH_TRACK = WITH_NOTHING | BitOf(Scope::Drawing) | BitOf(Scope::DrawTrack), WITH_BRUSH = WITH_NOTHING | BitOf(Scope::Brush), WITH_PLACE = WITH_NOTHING | BitOf(Scope::Placing); ///< For Keyboard::Step: what is in the hand.
enum class DeedGroup : uint8_t { Camera, View, Tools, Drawing, Windows, Game, Music, COUNT };

struct DeedSpec {
	Deed deed;
	const char *word;                      ///< In the file of the player. Never change it.
	DeedGroup group;
	Scope scope;
	bool held;                             ///< It works as long as the key is down. Otherwise once for each press.
	const char *icon, *name, *tip;
	const char *first, *second;            ///< The usual keys, as CodeOf writes them. "" for none.
};
const DeedSpec &SpecOf(Deed deed);

/** A key, with those that must be held with it. */
struct Chord {
	std::string key;                       ///< Empty: none.
	bool ctrl = false, shift = false, alt = false;
	bool operator==(const Chord &) const = default;
	explicit operator bool() const { return !this->key.empty(); }
	std::string Text() const;              ///< For a player: "Ctrl + Shift + K".
};
std::string CodeOf(const Chord &chord);    ///< "Ctrl+Shift+K", for files and Given::text.
Chord ChordFrom(const std::string &code);  ///< None when it makes no sense.

using KeyTable = std::array<std::array<Chord, 2>, size_t(Deed::COUNT)>;
KeyTable KeysOf(const Taste &taste);       ///< Usual ones, and those of the player. No two that work at the same time are equal.
std::string KeyText(const Taste &taste, Deed deed); ///< "K", for a tip or a button. Empty: it has none.
/** The player wants this. @param place 0 or 1. Who had this key loses it. @param lost Gets those. @return Why not. Empty: done. */
std::string Assign(Taste &taste, Deed deed, int place, const Chord &chord, std::vector<Deed> *lost = nullptr);
/** For the settings that the game keeps: one line for each deed with other keys than usual. */
std::string TextOfKeys(const Taste &taste);
void ReadKeys(Taste &taste, const std::string &text); ///< What makes no sense is left out.

class Keyboard {
public:
	struct Now {
		std::vector<Deed> hit;             ///< Pressed just now: do it once.
		std::bitset<size_t(Deed::COUNT)> held;
		bool Held(Deed d) const { return this->held[size_t(d)]; }
		bool Hit(Deed d) const { for (Deed x : this->hit) if (x == d) return true; return false; }
	};
	const std::vector<std::string> &Watch(const Taste &taste); ///< All keys that mean something. While a key is asked for: AllKeys().
	/** @param scopes WITH_ROAD and so on. @param typing A field has the keyboard: nothing works. Escape stays with the game. */
	Now Step(const Taste &taste, const std::vector<std::string> &down, uint32_t scopes, bool typing);
	/** For Need::Key: the code of what the player pressed, or nothing yet. Call it instead of Step while the question is open. A key such as Shift counts when it is let go alone. */
	std::string Catch(const std::vector<std::string> &down);
private:
	void Take(const Taste &taste);
	bool ready = false;
	std::map<std::string, std::array<std::string, 2>> own;
	KeyTable table;
	std::vector<std::string> watch, before;
	std::string alone;                     ///< For Catch: a key such as Shift that was pressed without another.
	bool caught = false;
};
const std::vector<std::string> &AllKeys(); ///< Those that may be chosen.

/** The window that belongs to a deed: open it, or close it when it is open already. Nothing: the deed is no window. */
std::optional<Ask> WindowOf(Deed deed, const Ask &from);
/** What a deed does that is no matter of the game itself: windows, undo, redo and the music. Nothing: the game does it. */
std::optional<Act> ActOf(Deed deed, const Ask &from);
Sheet MakeKeys(const Ask &ask);            ///< Ask::tab: 0 all, or one more than a DeedGroup. Needs Ask::taste. Also in the main menu.
Part KeyHelp(const Taste &taste, uint32_t scopes); ///< A short list for the corner of the picture: what helps now. Facts.
const std::vector<Maker> &KeyWindows();

} // namespace rvui
