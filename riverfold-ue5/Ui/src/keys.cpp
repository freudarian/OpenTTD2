// Riverfold: what each key does, the player's own keys, and the window for them.
#include "rvui/keys.h"
#include "rvui/game.h"
#include "rvui/vehicles.h"
#include "rv/safe.h"
#include <algorithm>
#include <sstream>

namespace rvui {

using namespace rv;

/* ---------------------------------------------------------------- The table */

/* On a Mac Unreal gives Cmd as Ctrl, and there Cmd + H and Cmd + M belong to macOS: hide the program, and put the window away. */
#ifdef __APPLE__
#define HIDE "Ctrl+Shift+H"
#define MUTE "Ctrl+Shift+M"
#else
#define HIDE "Ctrl+H"
#define MUTE "Ctrl+M"
#endif
static constexpr DeedSpec DEEDS[] = {
#define D(deed, word, group, scope, held, icon, name, tip, first, second) {Deed::deed, word, DeedGroup::group, Scope::scope, held, icon, name, tip, first, second},
	D(Forward, "forward", Camera, Always, true, "Up", "Forward", "Move the camera forward", "W", "Up")
	D(Back, "back", Camera, Always, true, "Down", "Back", "Move the camera back", "S", "Down")
	D(Left, "left", Camera, Always, true, "Back", "To the left", "Move the camera to the left", "A", "Left")
	D(Right, "right", Camera, Always, true, "Next", "To the right", "Move the camera to the right", "D", "Right")
	D(TurnLeft, "turn-left", Camera, Always, true, "Undo", "Turn to the left", "Turn around what you look at", "Q", "")
	D(TurnRight, "turn-right", Camera, Always, true, "Redo", "Turn to the right", "Turn around what you look at", "E", "")
	D(Quicker, "quicker", Camera, Always, true, "Fast", "Move faster", "Hold it while the camera moves", "LeftShift", "RightShift")
	D(Nearer, "nearer", Camera, Always, true, "Plus", "Nearer", "The wheel does this too", "Home", "")
	D(Farther, "farther", Camera, Always, true, "Minus", "Farther away", "The wheel does this too", "End", "")
	D(Follow, "follow", Camera, Always, false, "Look", "Follow", "Go along with the chosen vehicle, or stop that", "T", "")
	D(Drive, "drive", Camera, Always, false, "Drive", "Driver's seat", "Sit in the chosen vehicle, or get out", "Shift+T", "")
	D(Home, "home", Camera, Always, false, "Home", "Home", "To your headquarters, or where you began", "H", "")
	D(NorthUp, "north-up", Camera, Always, false, "Map", "Straight from above", "North at the top, for planning. Again: back to how it was", "Tab", "")
	D(KeepPlace1, "keep-place-1", Camera, Always, false, "Save", "Remember place 1", "Remember where the camera is", "Ctrl+One", "")
	D(KeepPlace2, "keep-place-2", Camera, Always, false, "Save", "Remember place 2", "Remember where the camera is", "Ctrl+Two", "")
	D(KeepPlace3, "keep-place-3", Camera, Always, false, "Save", "Remember place 3", "Remember where the camera is", "Ctrl+Three", "")
	D(KeepPlace4, "keep-place-4", Camera, Always, false, "Save", "Remember place 4", "Remember where the camera is", "Ctrl+Four", "")
	D(GoPlace1, "go-place-1", Camera, Always, false, "Place", "To place 1", "Back to the place that you remembered", "Alt+One", "")
	D(GoPlace2, "go-place-2", Camera, Always, false, "Place", "To place 2", "Back to the place that you remembered", "Alt+Two", "")
	D(GoPlace3, "go-place-3", Camera, Always, false, "Place", "To place 3", "Back to the place that you remembered", "Alt+Three", "")
	D(GoPlace4, "go-place-4", Camera, Always, false, "Place", "To place 4", "Back to the place that you remembered", "Alt+Four", "")

	D(Names, "names", View, Always, false, "Sign", "Names", "Show or hide the names above the land", "N", "")
	D(Glass, "glass", View, Always, true, "Hidden", "See through all", "Hold it: trees, houses and all else become glass", "C", "")
	D(GlassTrees, "glass-trees", View, Always, true, "Trees", "See through trees", "Hold it: trees become glass", "", "")
	D(GlassHouses, "glass-houses", View, Always, true, "House", "See through houses", "Hold it: houses become glass", "", "")
	D(GlassIndustries, "glass-industries", View, Always, true, "Industries", "See through industries", "Hold it: industries become glass", "", "")
	D(GlassStations, "glass-stations", View, Always, true, "Station", "See through stations", "Hold it: stations become glass", "", "")
	D(GlassBridges, "glass-bridges", View, Always, true, "Bridge", "See through bridges", "Hold it: bridges become glass", "", "")
	D(GlassWires, "glass-wires", View, Always, true, "Wires", "See through wires", "Hold it: wires become glass", "", "")
	D(Light, "light", View, Always, false, "Sun", "Better light", "Light that is more beautiful, or quicker to draw", "L", "")
	D(HideAll, "hide-all", View, Always, false, "Hidden", "Hide the windows", "Only the land. Again: they come back", HIDE, "")
	D(Picture, "picture", View, Always, false, "Camera", "Take a picture", "Opens the window for pictures", "F12", "")

	D(Raise, "raise", Tools, Always, false, "Raise", "Raise land", "Take this tool, or put it away", "One", "")
	D(Lower, "lower", Tools, Always, false, "Lower", "Lower land", "Take this tool, or put it away", "Two", "")
	D(Smooth, "smooth", Tools, Always, false, "Smooth", "Smooth land", "Take this tool, or put it away", "Three", "")
	D(Flatten, "flatten", Tools, Always, false, "Flatten", "Flatten land", "Take this tool, or put it away", "Four", "")
	D(Road, "road", Tools, Always, false, "Street", "Draw a road", "Take this tool, or put it away", "Five", "")
	D(Track, "track", Tools, Always, false, "Track", "Draw track", "Take this tool, or put it away", "Six", "")
	D(Station, "station", Tools, Always, false, "Station", "Build a station", "Take this tool, or put it away", "Seven", "")
	D(Depot, "depot", Tools, Always, false, "Depot", "Build a depot", "Take this tool, or put it away", "Eight", "")
	D(Signal, "signal", Tools, Always, false, "Signal", "Place signals", "Take this tool, or put it away", "Nine", "")
	D(Train, "train", Tools, Always, false, "Train", "Vehicles", "Take this tool, or put it away", "Zero", "")
	D(Remove, "remove", Tools, Always, false, "Bin", "Remove", "Take this tool, or put it away", "Delete", "")
	D(AllTools, "all-tools", Tools, Always, false, "Edit", "More tools", "The window with all other tools", "U", "")
	D(Here, "here", Tools, Always, false, "Info", "What is here?", "About the place below the mouse", "I", "")
	D(Undo, "undo", Tools, Always, false, "Undo", "Undo", "Takes back what you built last, within a minute", "Ctrl+Z", "")
	D(Redo, "redo", Tools, Always, false, "Redo", "Redo", "Builds again what you took back last", "Ctrl+Y", "Ctrl+Shift+Z")
	D(Price, "price", Tools, Always, true, "Money", "Only show the price", "Hold it: a click tells the price and builds nothing", "LeftAlt", "")

	D(NextKind, "next-kind", Drawing, Drawing, false, "Next", "Next kind", "Another kind of road or track", "K", "")
	D(Straight, "straight", Drawing, DrawRoad, false, "Highway", "Straight", "Straight pieces, or smooth bends", "X", "")
	D(Steady, "steady", Drawing, Drawing, false, "Slope", "Steady slope", "One slope over the whole piece", "G", "")
	D(Bridge, "bridge", Drawing, Drawing, false, "Bridge", "Next bridge", "Another kind of bridge", "B", "")
	D(Opens, "opens", Drawing, Drawing, false, "OpenBridge", "Bridges that open", "Low bridges that open for ships", "J", "")
	D(Beside, "beside", Drawing, Drawing, false, "Trees", "Beside the line", "The next of your designs beside the line", "V", "")
	D(OneWay, "one-way", Drawing, DrawRoad, false, "OneWay", "One way", "Traffic in one direction only", "O", "")
	D(Rails, "rails", Drawing, DrawRoad, false, "TramRails", "Tram rails", "With rails for trams", "Y", "")
	D(Higher, "higher", Drawing, Drawing, true, "Up", "End higher", "Lift the end of the line", "R", "PageUp")
	D(Deeper, "deeper", Drawing, Drawing, true, "Down", "End lower", "Let the end of the line down", "F", "PageDown")
	D(Larger, "larger", Drawing, Brush, true, "Plus", "Larger brush", "Ctrl and the wheel do this too", "RightBracket", "")
	D(Smaller, "smaller", Drawing, Brush, true, "Minus", "Smaller brush", "Ctrl and the wheel do this too", "LeftBracket", "")
	D(TurnIt, "turn-it", Drawing, Placing, false, "Redo", "Turn it", "What you place turns, or goes to the other side. Ctrl and the wheel do this too", "X", "")
	D(TurnBack, "turn-back", Drawing, Placing, false, "Undo", "Turn it back", "The other way round", "Shift+X", "")
	D(More, "more", Drawing, Placing, false, "Plus", "More", "More tracks or bays, or signals farther apart", "R", "PageUp")
	D(Fewer, "fewer", Drawing, Placing, false, "Minus", "Fewer", "Fewer tracks or bays, or signals closer together", "F", "PageDown")
	D(NextSort, "next-sort", Drawing, Placing, false, "Next", "Next kind", "Another kind of depot, stop or signal", "K", "")
	D(KeepApart, "keep-apart", Drawing, Placing, false, "Join", "Keep apart", "What you place becomes a station of its own, and joins none beside it", "J", "")
	D(DeepWater, "deep-water", Drawing, Placing, false, "River", "Deepen the water", "A dock or shipyard digs the water before it deep enough for the ships of today", "G", "")

	D(Help, "help", Windows, Always, false, "Help", "Help", "About the tool in your hand, or the window in front", "F1", "")
	D(KeyList, "keys", Windows, Always, false, "Keyboard", "Keys", "This list", "Shift+F1", "")
	D(Map, "map", Windows, Always, false, "Map", "Map", "The map of the whole land", "M", "")
	D(Money, "money", Windows, Always, false, "Money", "Money", "Income and costs", "F2", "")
	D(Towns, "towns", Windows, Always, false, "Towns", "Towns", "All towns", "F3", "")
	D(Industries, "industries", Windows, Always, false, "Industries", "Industries", "All industries", "F4", "")
	D(Stations, "stations", Windows, Always, false, "Station", "Stations", "All stations", "F6", "")
	D(News, "news", Windows, Always, false, "News", "News", "What happened", "F7", "")
	D(Vehicles, "vehicles", Windows, Always, false, "List", "All vehicles", "The list of all vehicles", "F10", "")
	D(Trains, "trains", Windows, Always, false, "Train", "Trains", "The list of trains", "Shift+One", "")
	D(RoadVehicles, "road-vehicles", Windows, Always, false, "Bus", "Road vehicles", "The list of buses, trucks and trams", "Shift+Two", "")
	D(Ships, "ships", Windows, Always, false, "Ship", "Ships", "The list of ships", "Shift+Three", "")
	D(Aircraft, "aircraft", Windows, Always, false, "Aircraft", "Aircraft", "The list of aircraft", "Shift+Four", "")
	D(Groups, "groups", Windows, Always, false, "Group", "Groups", "Groups of vehicles", "Shift+Five", "")
	D(Company, "company", Windows, Always, false, "Headquarters", "Company", "Your company", "Shift+Six", "")
	D(Graphs, "graphs", Windows, Always, false, "Graph", "Graphs", "How companies are doing", "Shift+Seven", "")
	D(League, "league", Windows, Always, false, "League", "League", "Who is the best", "Shift+Eight", "")
	D(Subsidies, "subsidies", Windows, Always, false, "Subsidy", "Subsidies", "Who pays extra for what", "Shift+Nine", "")
	D(Goals, "goals", Windows, Always, false, "Goals", "Goals", "Goals and pages of the story", "Shift+Zero", "")
	D(Settings, "settings", Windows, Always, false, "Settings", "Settings", "Sound, look and rules", "Ctrl+Comma", "")
	D(Chat, "chat", Windows, Always, false, "Chat", "Chat", "Talk with the other players", "Enter", "")
	D(Credits, "credits", Windows, Always, false, "Credits", "Credits", "Who made the sounds and the music", "F8", "")
	D(CloseAll, "close-all", Windows, Always, false, "Close", "Close all windows", "Close everything that is open", "BackSpace", "")
	D(Inspect, "inspect", Windows, Always, false, "Search", "Inspector", "All about one thing. Only when Tools for makers is on", "Ctrl+I", "")
	D(Console, "console", Windows, Always, false, "Edit", "Console", "Type commands. Only when Tools for makers is on", "Tilde", "")

	D(Pause, "pause", Game, Always, false, "Pause", "Pause", "The world stands still, or goes on", "P", "Pause")
	D(Faster, "faster", Game, Always, false, "Fast", "Faster", "Time goes faster", "Equals", "Add")
	D(Slower, "slower", Game, Always, false, "Play", "Slower", "Time goes slower", "Hyphen", "Subtract")
	D(Save, "save", Game, Always, false, "Save", "Save", "Save quickly", "F5", "Ctrl+S")
	D(Load, "load", Game, Always, false, "Load", "Load", "Back to what you saved quickly", "F9", "")

	D(Player, "player", Music, Always, false, "Music", "Music player", "The small window for the music", "Shift+M", "")
	D(NextSong, "next-song", Music, Always, false, "NextSong", "Next song", "Play another song", "Ctrl+Right", "")
	D(LastSong, "last-song", Music, Always, false, "PreviousSong", "Song before", "To the beginning, or to the song before", "Ctrl+Left", "")
	D(PauseSong, "pause-song", Music, Always, false, "Pause", "Pause the music", "Hold the song, or let it go on", "Ctrl+P", "")
	D(Mute, "mute", Music, Always, false, "Mute", "Mute", "No music for a moment", MUTE, "")
#undef D
};
static_assert(std::size(DEEDS) == size_t(Deed::COUNT));
static constexpr bool InOrder() { for (size_t i = 0; i < std::size(DEEDS); i++) if (size_t(DEEDS[i].deed) != i) return false; return true; }
static_assert(InOrder());
const DeedSpec &SpecOf(Deed deed) { return DEEDS[size_t(deed) < size_t(Deed::COUNT) ? size_t(deed) : 0]; }

/** Names as Unreal has them, and what stands on the key. */
struct KeyName { const char *name, *text; };
static const KeyName KEYS[] = {
	{"One", "1"}, {"Two", "2"}, {"Three", "3"}, {"Four", "4"}, {"Five", "5"}, {"Six", "6"}, {"Seven", "7"}, {"Eight", "8"}, {"Nine", "9"}, {"Zero", "0"},
	{"BackSpace", "Backspace"}, {"Tab", "Tab"}, {"Enter", "Enter"}, {"Pause", "Pause"}, {"SpaceBar", "Space"}, {"PageUp", "Page up"}, {"PageDown", "Page down"}, {"End", "End"}, {"Home", "Home"},
	{"Left", "Left arrow"}, {"Up", "Up arrow"}, {"Right", "Right arrow"}, {"Down", "Down arrow"}, {"Insert", "Insert"}, {"Delete", "Delete"},
	{"NumPadZero", "Number pad 0"}, {"NumPadOne", "Number pad 1"}, {"NumPadTwo", "Number pad 2"}, {"NumPadThree", "Number pad 3"}, {"NumPadFour", "Number pad 4"}, {"NumPadFive", "Number pad 5"}, {"NumPadSix", "Number pad 6"}, {"NumPadSeven", "Number pad 7"}, {"NumPadEight", "Number pad 8"}, {"NumPadNine", "Number pad 9"},
	{"Multiply", "Number pad *"}, {"Add", "Number pad +"}, {"Subtract", "Number pad -"}, {"Decimal", "Number pad ."}, {"Divide", "Number pad /"},
	{"F1", "F1"}, {"F2", "F2"}, {"F3", "F3"}, {"F4", "F4"}, {"F5", "F5"}, {"F6", "F6"}, {"F7", "F7"}, {"F8", "F8"}, {"F9", "F9"}, {"F10", "F10"}, {"F11", "F11"}, {"F12", "F12"},
	{"LeftShift", "Shift"}, {"RightShift", "Right Shift"}, {"LeftControl", "Ctrl"}, {"RightControl", "Right Ctrl"}, {"LeftAlt", "Alt"}, {"RightAlt", "Right Alt"},
	{"Semicolon", ";"}, {"Equals", "="}, {"Comma", ","}, {"Hyphen", "-"}, {"Period", "."}, {"Slash", "/"}, {"Tilde", "`"}, {"LeftBracket", "["}, {"Backslash", "\\"}, {"RightBracket", "]"}, {"Apostrophe", "'"},
	{"MiddleMouseButton", "Middle button"}, {"ThumbMouseButton", "Side button 1"}, {"ThumbMouseButton2", "Side button 2"},
};
const std::vector<std::string> &AllKeys()
{
	static const std::vector<std::string> LIST = [] { std::vector<std::string> out; for (char c = 'A'; c <= 'Z'; c++) out.push_back(std::string(1, c)); for (const KeyName &k : KEYS) out.push_back(k.name); return out; }();
	return LIST;
}
static bool IsKey(const std::string &name) { const auto &all = AllKeys(); return std::find(all.begin(), all.end(), name) != all.end(); }
static bool IsCtrl(const std::string &k) { return k == "LeftControl" || k == "RightControl"; }
static bool IsShift(const std::string &k) { return k == "LeftShift" || k == "RightShift"; }
static bool IsAlt(const std::string &k) { return k == "LeftAlt" || k == "RightAlt"; }
static bool Helps(const std::string &k) { return IsCtrl(k) || IsShift(k) || IsAlt(k); }

std::string Chord::Text() const
{
	if (!*this) return "";
	std::string key = this->key;
	for (const KeyName &k : KEYS) if (this->key == k.name) key = k.text;
	return std::string(this->ctrl ? "Ctrl + " : "") + (this->alt ? "Alt + " : "") + (this->shift ? "Shift + " : "") + key;
}
std::string CodeOf(const Chord &c) { return c ? std::string(c.ctrl ? "Ctrl+" : "") + (c.alt ? "Alt+" : "") + (c.shift ? "Shift+" : "") + c.key : ""; }
Chord ChordFrom(const std::string &code)
{
	Chord c;
	size_t at = 0;
	for (size_t plus; (plus = code.find('+', at)) != std::string::npos; at = plus + 1) {
		const std::string part = rv::Cut(code, at, plus - at);
		if (part == "Ctrl") c.ctrl = true; else if (part == "Shift") c.shift = true; else if (part == "Alt") c.alt = true; else return {};
	}
	c.key = rv::Cut(code, at);
	if (!IsKey(c.key)) return {};
	if (Helps(c.key)) c.ctrl = c.shift = c.alt = false;
	return c;
}

static bool Together(Scope a, Scope b)
{
	if (a == b || a == Scope::Always || b == Scope::Always) return true;
	auto draws = [](Scope s) { return s == Scope::DrawRoad || s == Scope::DrawTrack; };
	return (a == Scope::Drawing && draws(b)) || (b == Scope::Drawing && draws(a));
}
KeyTable KeysOf(const Taste &taste)
{
	KeyTable out;
	std::bitset<size_t(Deed::COUNT)> own;
	auto free = [&](size_t i, const Chord &c) { for (size_t k = 0; k < out.size(); k++) for (const Chord &x : out[k]) if (x == c && (k == i || Together(DEEDS[k].scope, DEEDS[i].scope))) return false; return true; };
	/* What the player chose comes first, and usual keys only where they are still free. */
	if (!taste.keys.empty()) for (size_t i = 0; i < out.size(); i++) if (auto k = taste.keys.find(DEEDS[i].word); k != taste.keys.end()) {
		own[i] = true;
		for (size_t p = 0; p < 2; p++) if (const Chord c = ChordFrom(k->second[p]); c && free(i, c)) out[i][p] = c;
	}
	for (size_t i = 0; i < out.size(); i++) if (!own[i]) for (size_t p = 0; p < 2; p++) if (const Chord c = ChordFrom(p ? DEEDS[i].second : DEEDS[i].first); c && (taste.keys.empty() || free(i, c))) out[i][p] = c;
	return out;
}
std::string KeyText(const Taste &taste, Deed deed)
{
	if (size_t(deed) >= size_t(Deed::COUNT)) return "";
	const KeyTable all = KeysOf(taste);
	const auto &two = all[size_t(deed)];
	return (two[0] ? two[0] : two[1]).Text();
}
static bool Usual(size_t i, const std::array<std::string, 2> &codes) { return codes[0] == DEEDS[i].first && codes[1] == DEEDS[i].second; }

std::string Assign(Taste &taste, Deed deed, int place, const Chord &chord, std::vector<Deed> *lost)
{
	const size_t me = size_t(deed);
	if (me >= size_t(Deed::COUNT) || place < 0 || place > 1) return "This does not exist.";
	if (chord && !IsKey(chord.key)) return "This key can't be used.";
	if (chord.alt && chord.key == "F4") return "Alt + F4 stops the game.";
	const KeyTable now = KeysOf(taste);
	std::array<std::string, 2> mine{CodeOf(now[me][0]), CodeOf(now[me][1])};
	const std::string code = CodeOf(chord);
	if (chord) for (size_t i = 0; i < now.size(); i++) {
		if (i == me || !Together(DEEDS[i].scope, DEEDS[me].scope)) continue;
		std::array<std::string, 2> other{CodeOf(now[i][0]), CodeOf(now[i][1])};
		bool had = false;
		for (std::string &x : other) if (x == code) { x.clear(); had = true; }
		if (!had) continue;
		if (lost) lost->push_back(Deed(i));
		/* Kept only when it was a choice: a usual key comes back by itself when it is free again. */
		if (auto k = taste.keys.find(DEEDS[i].word); k != taste.keys.end()) k->second = other;
	}
	if (chord && mine[size_t(1 - place)] == code) mine[size_t(1 - place)].clear();
	mine[size_t(place)] = code;
	if (Usual(me, mine)) taste.keys.erase(DEEDS[me].word); else taste.keys[DEEDS[me].word] = mine;
	return "";
}
std::string TextOfKeys(const Taste &taste)
{
	std::string out;
	for (auto &[word, two] : taste.keys) out += word + " = " + two[0] + " " + two[1] + "\n";
	return out;
}
void ReadKeys(Taste &taste, const std::string &text)
{
	taste.keys.clear();
	std::istringstream in(text);
	for (std::string line; std::getline(in, line);) {
		while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) line.pop_back();
		const size_t is = line.find(" = ");
		if (is == std::string::npos) continue;
		const std::string word = line.substr(0, is), rest = rv::Cut(line, is + 3);
		const size_t gap = rest.find(' ');
		if (std::none_of(std::begin(DEEDS), std::end(DEEDS), [&](const DeedSpec &d) { return word == d.word; })) continue;
		taste.keys[word] = {CodeOf(ChordFrom(rest.substr(0, gap))), gap == std::string::npos ? "" : CodeOf(ChordFrom(rv::Cut(rest, gap + 1)))};
	}
}

/* ---------------------------------------------------------------- The keyboard */

void Keyboard::Take(const Taste &taste)
{
	if (this->ready && this->own == taste.keys) return;
	this->ready = true; this->own = taste.keys; this->table = KeysOf(taste);
	this->watch = {"LeftShift", "RightShift", "LeftControl", "RightControl", "LeftAlt", "RightAlt"};
	for (const auto &two : this->table) for (const Chord &c : two) if (c && std::find(this->watch.begin(), this->watch.end(), c.key) == this->watch.end()) this->watch.push_back(c.key);
}
const std::vector<std::string> &Keyboard::Watch(const Taste &taste) { this->Take(taste); return this->watch; }

static bool Any(const std::vector<std::string> &list, bool (*is)(const std::string &)) { return std::any_of(list.begin(), list.end(), is); }

Keyboard::Now Keyboard::Step(const Taste &taste, const std::vector<std::string> &down, uint32_t scopes, bool typing)
{
	this->Take(taste);
	this->alone.clear(); this->caught = false;
	Now now;
	if (typing) { this->before = down; return now; }
	const bool ctrl = Any(down, IsCtrl), shift = Any(down, IsShift), alt = Any(down, IsAlt);
	auto works = [&](size_t i) { return (scopes & BitOf(DEEDS[i].scope)) != 0; };
	auto exact = [&](const Chord &c) { return Helps(c.key) || (c.ctrl == ctrl && c.shift == shift && c.alt == alt); };
	for (const std::string &key : down) {
		const bool fresh = std::find(this->before.begin(), this->before.end(), key) == this->before.end();
		bool sure = false; // Something has exactly this: Ctrl + S saves, and does not move the camera.
		for (size_t i = 0; i < this->table.size() && !sure; i++) if (works(i)) for (const Chord &c : this->table[i]) sure |= c.key == key && exact(c);
		for (size_t i = 0; i < this->table.size(); i++) if (works(i)) for (const Chord &c : this->table[i]) {
			if (c.key != key) continue;
			/* Whoever holds Shift to move faster can still use all other keys. Moving goes on whatever is held. */
			const bool fits = exact(c) || (!sure && (DEEDS[i].held ? (!c.ctrl || ctrl) && (!c.shift || shift) && (!c.alt || alt) : c.ctrl == ctrl && c.alt == alt && !c.shift));
			if (!fits) continue;
			if (DEEDS[i].held) now.held[i] = true; else if (fresh && !now.Hit(Deed(i))) now.hit.push_back(Deed(i));
		}
	}
	this->before = down;
	return now;
}
std::string Keyboard::Catch(const std::vector<std::string> &down)
{
	/* What was down when the question came does not count: the key or the click that asked it. */
	if (!this->caught) { this->caught = true; this->before = down; return ""; }
	std::string out;
	for (const std::string &key : down) {
		if (std::find(this->before.begin(), this->before.end(), key) != this->before.end() || !IsKey(key)) continue;
		if (Helps(key)) { this->alone = down.size() == 1 ? key : ""; continue; }
		out = CodeOf({key, Any(down, IsCtrl), Any(down, IsShift), Any(down, IsAlt)});
		break;
	}
	if (out.empty() && !this->alone.empty() && down.empty()) out = this->alone;
	if (!out.empty()) { this->alone.clear(); this->caught = false; }
	this->before = down;
	return out;
}

/* ---------------------------------------------------------------- What it does */

std::optional<Ask> WindowOf(Deed deed, const Ask &from)
{
	Ask a;
	a.company = from.company; a.player = from.player; a.eye = from.eye; a.host = from.host; a.taste = from.taste;
	auto open = [&](Window w, Kind kind = Kind::All) { a.window = w; a.kind = uint8_t(kind); return a; };
	switch (deed) {
		case Deed::Picture: return open(Window::Photo);
		case Deed::AllTools: return open(Window::Tools);
		case Deed::Help: return open(Window::Help); // The game asks HelpHere() first.
		case Deed::KeyList: return open(Window::Keys);
		case Deed::Money: return open(Window::Books);
		case Deed::Towns: return open(Window::Towns);
		case Deed::Industries: return open(Window::Industries);
		case Deed::Stations: return open(Window::Stations);
		case Deed::News: return open(Window::News);
		case Deed::Vehicles: return open(Window::Fleet);
		case Deed::Trains: return open(Window::Fleet, Kind::Train);
		case Deed::RoadVehicles: return open(Window::Fleet, Kind::Road);
		case Deed::Ships: return open(Window::Fleet, Kind::Ship);
		case Deed::Aircraft: return open(Window::Fleet, Kind::Plane);
		case Deed::Groups: return open(Window::Groups, Kind::Train);
		case Deed::Company: return open(Window::Company);
		case Deed::Graphs: return open(Window::Graphs);
		case Deed::League: return open(Window::League);
		case Deed::Subsidies: return open(Window::Subsidies);
		case Deed::Goals: return open(Window::Story);
		case Deed::Settings: return open(Window::Settings);
		case Deed::Chat: return open(Window::Chat);
		case Deed::Player: return open(Window::Music);
		case Deed::Inspect: if (from.taste && from.taste->makers) return open(Window::Inspect); return {};
		default: return {};
	}
}
std::optional<Act> ActOf(Deed deed, const Ask &from)
{
	if (auto a = WindowOf(deed, from)) return Go(*a);
	Act act;
	const Taste now = from.taste ? *from.taste : Taste{};
	switch (deed) {
		case Deed::Undo: return Send(from, {By(from, rv::Undo{})}, "Taken back");
		case Deed::Redo: return Send(from, {By(from, rv::Redo{})}, "Built again");
		case Deed::NextSong: act.next_song = true; return act;
		case Deed::LastSong: act.last_song = true; return act;
		case Deed::PauseSong: act.pause_song = !now.paused; return act;
		case Deed::Mute: { if (!from.taste) return {}; Taste t = now; t.mute = !t.mute; act.taste = t; return act; }
		default: return {};
	}
}

/* ---------------------------------------------------------------- The window */

static const char *const GROUPS[] = {"Camera", "View", "Tools", "Drawing", "Windows", "Game", "Music"}, *const GROUP_ICONS[] = {"Camera", "Look", "Edit", "Track", "List", "Game", "Music"};
static_assert(std::size(GROUPS) == size_t(DeedGroup::COUNT));
static std::string Where(Scope s) { return s == Scope::Drawing ? "While you draw a road or a track. " : s == Scope::DrawRoad ? "While you draw a road. " : s == Scope::DrawTrack ? "While you draw track. " : s == Scope::Brush ? "While you shape land. " : s == Scope::Placing ? "While you place something. " : ""; }

Sheet MakeKeys(const Ask &ask)
{
	Sheet s;
	s.title = "Keys"; s.icon = "Help"; s.company = ask.company;
	const Taste now = ask.taste ? *ask.taste : Taste{};
	const std::string cannot = ask.taste ? "" : "Keys can't be changed here.";
	const KeyTable keys = KeysOf(now);
	const int tab = std::clamp(ask.tab, 0, int(DeedGroup::COUNT));
	auto like = [](Taste t, std::string done = "") { Act a; a.taste = std::move(t); a.done = std::move(done); return a; };

	Part tabs;
	tabs.kind = Part::Kind::Buttons;
	for (int i = 0; i <= int(DeedGroup::COUNT); i++) {
		Ask to = ask;
		to.tab = i; to.from = 0; to.find.clear();
		Button b = Press(1 + i, i ? GROUP_ICONS[i - 1] : "List", i ? GROUPS[i - 1] : "All", i ? std::string("Keys for: ") + Lower(GROUPS[i - 1]) : "All keys", Go(to));
		b.shape = Shape::Tab; b.pressed = i == tab && ask.find.empty();
		tabs.buttons.push_back(std::move(b));
	}
	s.parts.push_back(std::move(tabs));
	Part work;
	work.kind = Part::Kind::Buttons;
	work.buttons.push_back(Search(20, ask, "a key"));
	Button only = Press(21, "Filter", "Changed (" + Count(int64_t(now.keys.size())) + ")", "Only what has other keys than usual", Go(ask.With(0, !ask.Filter(0))));
	only.pressed = ask.Filter(0) != 0;
	work.buttons.push_back(std::move(only));
	Input sure;
	sure.need = Need::Sure; sure.question = "All keys as they were at first?";
	work.buttons.push_back(Grey(Grey(Press(22, "Undo", "All as usual", "Forget all your own keys", sure, [now, like](const Given &) { Taste t = now; t.keys.clear(); return like(t); }), cannot), now.keys.empty() ? "All keys are as usual." : ""));
	s.parts.push_back(std::move(work));

	Part list;
	list.kind = Part::Kind::Table; list.empty = "Nothing with these letters.";
	list.columns.resize(2);
	list.columns[0].title = "What"; list.columns[0].widest = "See through industries";
	list.columns[1].title = "About"; list.columns[1].grows = true;
	std::vector<size_t> rows;
	for (size_t i = 0; i < keys.size(); i++) {
		const DeedSpec &d = DEEDS[i];
		if (ask.find.empty() ? tab && int(d.group) != tab - 1 : !Found(std::string(d.name) + " " + keys[i][0].Text() + " " + keys[i][1].Text(), ask.find)) continue;
		if (ask.Filter(0) && !now.keys.contains(d.word)) continue;
		rows.push_back(i);
	}
	list.total = int32_t(rows.size());
	const int32_t count = std::clamp(ask.count, 1, 500);
	list.from = std::clamp(ask.from, 0, std::max(0, list.total - count));
	s.from = list.from;
	for (int32_t n = list.from; n < std::min(list.total, list.from + count); n++) {
		const size_t i = rows[size_t(n)];
		const DeedSpec &d = DEEDS[i];
		Row r;
		r.key = i + 1;
		Cell name = Say(d.name, now.keys.contains(d.word) ? Tone::Title : Tone::Normal);
		name.icon = d.icon;
		r.cells = {name, Say(d.tip, Tone::Dim)};
		r.cells[1].tip = Where(d.scope) + d.tip + (d.held ? ". It works while you hold the key" : "");
		/* Its usual key, when another one has it now. */
		std::string taken;
		if (!now.keys.contains(d.word)) for (const char *code : {d.first, d.second}) if (const Chord c = ChordFrom(code); c && keys[i][0] != c && keys[i][1] != c) for (size_t k = 0; k < keys.size(); k++) if ((keys[k][0] == c || keys[k][1] == c) && Together(DEEDS[k].scope, d.scope)) taken = c.Text() + " is for \"" + DEEDS[k].name + "\" now";
		if (!taken.empty()) { r.cells[0].tone = Tone::Warning; r.cells[0].tip = taken; }
		for (int p = 0; p < 2; p++) {
			const Chord &c = keys[i][size_t(p)];
			Input in;
			in.need = Need::Key; in.question = std::string("Press a key for \"") + d.name + "\". Escape: leave it as it is"; in.text = CodeOf(c);
			Button b = Press(1 + p, "", c ? c.Text() : "-", c ? "Choose another key" : p ? "Choose a second key" : "Choose a key", in, [now, like, p, deed = d.deed](const Given &g) {
				Taste t = now;
				std::vector<Deed> lost;
				const Chord c = ChordFrom(g.text);
				Act no;
				if (!c) { no.done = "This key can't be used."; return no; }
				if (const std::string why = Assign(t, deed, p, c, &lost); !why.empty()) { no.done = why; return no; }
				std::string gone;
				const KeyTable after = KeysOf(t);
				for (Deed x : lost) if (!after[size_t(x)][0] && !after[size_t(x)][1]) gone += (gone.empty() ? "" : ", ") + std::string("\"") + SpecOf(x).name + "\"";
				return like(t, gone.empty() ? "" : c.Text() + " was for " + gone + ". That has no key now");
			});
			r.buttons.push_back(Grey(std::move(b), cannot));
		}
		const bool some = keys[i][0] || keys[i][1];
		Taste without = now, back = now;
		without.keys[d.word] = {"", ""};
		if (!*d.first && !*d.second) without.keys.erase(d.word);
		/* The usual keys come back to it, also from others that have them now. */
		back.keys.erase(d.word);
		for (int p = 0; p < 2; p++) if (const Chord c = ChordFrom(p ? d.second : d.first)) Assign(back, d.deed, p, c);
		r.buttons.push_back(Grey(Grey(Press(3, "Clear", "", "No key for this", like(without)), cannot), some ? "" : "It has no key."));
		r.buttons.push_back(Grey(Grey(Press(4, "Undo", "", "As usual: " + (*d.first ? ChordFrom(d.first).Text() + (*d.second ? " or " + ChordFrom(d.second).Text() : "") : std::string("no key")), like(back)), cannot), back.keys == now.keys ? "This is as usual." : ""));
		list.rows.push_back(std::move(r));
	}
	s.parts.push_back(std::move(list));

	if (ask.find.empty() && !ask.Filter(0)) {
		Part mouse;
		mouse.kind = Part::Kind::Facts; mouse.title = "The mouse, and what always stays";
		for (const auto &[what, does] : std::initializer_list<std::pair<const char *, const char *>>{
			{"Left button", "Use the tool, or open what you click on"}, {now.steering.middle ? "Hold the middle button" : "Hold the right button", "Turn and tilt the camera"}, {now.steering.middle ? "Hold the right button" : "Hold the middle button", "Pull the land along"}, {"Click with the right button", "End the line, or put the tool away"}, {"Wheel", "Nearer or farther, to the point under the mouse"},
			{"Ctrl + wheel", "Size of the brush, or height of the line"}, {"Escape", "Stop, close, and then the menu"}, {"Alt + F4", "Stop the game"}}) mouse.rows.push_back(Fact(what, Say(does)));
		s.parts.push_back(std::move(mouse));
	}
	s.stamp = DigestOf(s);
	return s;
}
Part KeyHelp(const Taste &taste, uint32_t scopes)
{
	Part p;
	p.kind = Part::Kind::Facts;
	const KeyTable keys = KeysOf(taste);
	auto one = [&](Deed d) { const auto &two = keys[size_t(d)]; return (two[0] ? two[0] : two[1]).Text(); };
	auto add = [&](std::initializer_list<Deed> deeds, const char *what) { std::string all; for (Deed d : deeds) if (const std::string t = one(d); !t.empty()) all += (all.empty() ? "" : "  ") + t; if (!all.empty()) p.rows.push_back(Fact(all, Say(what))); };
	if (scopes == WITH_NOTHING) {
		add({Deed::Forward, Deed::Left, Deed::Back, Deed::Right}, "Move");
		add({Deed::Quicker}, "Move faster");
		add({Deed::TurnLeft, Deed::TurnRight}, taste.steering.middle ? "Turn. Or hold the middle button" : "Turn. Or hold the right button");
		add({Deed::Road, Deed::Track, Deed::Station}, "Road, track, station");
		for (Deed d : {Deed::Undo, Deed::Map, Deed::Names, Deed::Pause, Deed::Save, Deed::Help}) add({d}, SpecOf(d).name);
	} else for (const DeedSpec &d : DEEDS) if (d.scope != Scope::Always && (scopes & BitOf(d.scope))) add({d.deed}, d.name);
	return p;
}
const std::vector<Maker> &KeyWindows()
{
	static const std::vector<Maker> LIST = {{Window::Keys, "Keys", [](const World &, const Ask &ask) { return MakeKeys(ask); }, false}};
	return LIST;
}

} // namespace rvui
