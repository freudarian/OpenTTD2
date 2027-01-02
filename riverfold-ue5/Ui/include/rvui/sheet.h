// Riverfold: the shared form of all windows. A window is plain data: what to show, and what each click does.
// Nothing here knows about pixels, fonts or Unreal. See Docs/windows.md.
//
//     Ask ask;                          // Which window, and how the player looks at it. The game keeps this.
//     Sheet sheet = Make(world, ask);   // What to draw.
//     a click on a button, a cell, a row or the title of a column gives an Act:
//         send act.commands to the world; when act.go is set, ask = *act.go; when act.look is set, move the camera.
//     a button whose `input` needs something: ask for that first, then act = button.then(given).
//
// These names are in namespace rvui, because rv has other things called Ask, Row and Part. Don't write `using namespace rvui`.
#pragma once
#include "rv/language.h"
#include "rv/sound.h"
#include "rv/world.h"
#include "rv/safe.h"
#include <array>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace rvui {

using rv::Vec2;
using rv::Vec3;

/** Every window has a fixed number. Never change one: the game may keep it. */
enum class Window : uint16_t {
	None = 0,
	/* 1 to 99: vehicles. See vehicles.h. */
	Fleet = 1, Vehicle = 2, Shed = 3, Shop = 4, Groups = 5, Replace = 6, Times = 7, Models = 8,
	Orders = 9,
	/* 100 to 199: map, towns, industries, news and playing together. */
	Map = 100,                             ///< The buttons and the legend beside the map itself: see map.h.
	Towns = 101, Town = 102, Building = 103, Districts = 104, District = 105,
	Industries = 106, Industry = 107, NewIndustry = 108, News = 109,
	Station = 114, Stations = 115, Chain = 116,
	Waypoint = 117,                        ///< Also buoys and points for aircraft. Ask::kind says which, about is its number. 0: a list of all.
	Play = 110, Players = 111, Chat = 112, HouseRules = 113, ///< Only from Together::Make: see together.h.
	/* 200 to 299: the own company. See company.h. */
	Company = 200, FaceMaker = 201, Books = 202, Subsidies = 203, Graphs = 204, League = 205, Final = 206,
	Scores = 222,                          ///< The best results of all games. Only from the shelf: see game.h.
	History = 224,                         ///< The book that the company writes by itself. Ask::about: of which company, 0 the own one. Ask::tab: 0 the first page, then each year.
	Medals = 225,                          ///< Achievements: see medals.h. In the main menu too, from the shelf.
	Credits = 226,                         ///< Who made what comes from others, and what the player agreed to. Only from the shelf: see game.h.
	Finds = 223,                           ///< What can be found on the web. Only from Finds::Make: see finds.h.
	/* 300 to 399: tools and their panels. See tools.h. */
	AddOrders = 318,                       ///< Orders with the tool to click on stops in the hand: see tools.h.
	Tools = 300, ChangeTrack = 301, ChangeRoad = 302, ChangeBridge = 303, ClearArea = 304, Crossing = 305, CloseTrack = 306, ShapeLand = 307, Trees = 308,
	Land = 309, Signs = 310, River = 311, Beside = 312, Improve = 313, Airfield = 314, Points = 315, Demolish = 316,
	Music = 317,                           ///< The small player. See music.h.
	Saves = 118,                           ///< Saved games. Only from GameLoop::Make: see loop.h.
	Keys = 319,                            ///< See keys.h.
	/* The build bars, and the tools on them. See bars.h. */
	RailBar = 320, RoadBar = 321, TramBar = 322, WaterBar = 323, AirBar = 324, LandBar = 325,
	Draw = 326, PlaceDepot = 327, PlaceStation = 328, PlaceStop = 329, PlaceSignals = 330, PlaceDock = 331, PlaceAirport = 332, Mould = 333,
	NewGame = 334,                         ///< The next world, from the shelf: see start.h.
	Reports = 335,                         ///< What happened before the game stopped, from the shelf: see black_box.h.
	Advice = 336,                          ///< A vehicle that needs attention, with a remedy: see notes.h.
	Objects = 337,                         ///< Things in the landscape: those of add-ons, and in Creative also lighthouses and transmitters.
	Houses = 339,                          ///< Only in Creative: a building of a chosen kind, beside a street.
	Speeds = 340,                          ///< How long each part of the game takes, for makers: see pace.h.
	PlaceHead = 341, PlaceIndustry = 342, PlaceTown = 343, ///< From the windows of the company, the industries and the towns. Ask::about of PlaceIndustry: its kind.
	Inspect = 338,                         ///< All that the game knows about one thing, for makers: see makers.h.
	Help = 350,                            ///< Pages to look things up: see help.h.
	Lessons = 351, Tales = 352,            ///< To begin a lesson or a scenario: see lessons.h. Only from GameLoop::Make, as Saves.
	/* And the game itself. See game.h. */
	Game = 227,                            ///< The game itself: saved games, goals, rivals, and the main menu.
	Settings = 207, Here = 208, Story = 209, Page = 210, Scripts = 211, Rivals = 212, Scenario = 213, GoalMaker = 214, PageMaker = 215, AddOns = 216, Languages = 217, Creative = 218,
	/* Looking. See camera.h. */
	View = 219, Photo = 220, SeeThrough = 221,
};

/** What can be made see-through, and which names float above the land. */
enum class Thing : uint8_t { Trees, Houses, Industries, Stations, Bridges, Wires, COUNT };
enum class Wash : uint8_t { None, Speed, Slopes, Owners, Traffic, Served, Noise, Ships, Heights, Access, Scenic, Profit, Docks, COUNT }; ///< Colours on the land: see wash.h.
enum class See : uint8_t { Solid, Glass, Hidden, COUNT };
enum class Tag : uint8_t { Towns, Stations, Waypoints, Signs, Money, Loading, COUNT }; ///< Money: costs and income that rise. Loading: how full a vehicle is.

/** What a player likes. It belongs to the player and this computer, not to a world or a saved game: the game keeps it in its own settings. */
struct OwnState;
enum class MusicFrom : uint8_t { Riverfold, Mine, Both, COUNT };

/** What a new order for a station does. */
struct NewOrders {
	rv::Loading load = rv::Loading::Available;
	bool calls = false;                    ///< Trains: also stops at own stations on the way.
	uint8_t place = 1;                     ///< Trains: 0 near, 1 middle, 2 far on the platform.
	bool operator==(const NewOrders &) const = default;
};
/** The mouse and the camera: see mouse.h. */
struct Steering {
	enum class Edge : uint8_t { Off, Full, Always, COUNT } edge = Edge::Off; ///< Move at the edge of the screen. Full: only when the game fills the whole screen.
	bool middle = false;                   ///< The middle button turns the camera and the right one moves it. Usual: the other way round.
	int32_t move = 100, turn = 100, wheel = 100; ///< Per cent of the usual speed, from SLOWEST to FASTEST.
	bool wheel_back = false, tilt_back = false; ///< The other way round.
	static constexpr int32_t SLOWEST = 25, FASTEST = 300;
	bool operator==(const Steering &) const = default;
};
/** What the graphics card does: see "The screen" in likes.md. */
struct Display {
	bool window = false;                   ///< In a window that can be pulled. Usual: the whole screen.
	int32_t sharp = 67;                    ///< How much of each picture is really drawn, per cent along each side: one of SHARP. The rest is guessed from the pictures before.
	static constexpr int32_t SHARP[] = {50, 58, 67, 77, 100};
	enum class Level : uint8_t { Low, Medium, High, Ultra, Most, COUNT }; ///< The same five as in Unreal. Ultra is what the game was made with, Most is for pictures.
	Level shadows = Level::Ultra, glow = Level::Ultra, mirrors = Level::Ultra, edges = Level::Ultra, air = Level::Ultra; ///< Shadows, soft light, reflections, smooth edges, and clouds with the finish of the picture.
	Level reach = Level::Ultra;            ///< How far small things are seen.
	bool choose = false;                   ///< The game looks which quality this computer can show, and then turns this off: see Chooser in quality.h.
	int32_t most = 0;                      ///< Pictures per second, one of MOST. 0: as many as there can be.
	static constexpr int32_t MOST[] = {0, 30, 60, 90, 120, 144};
	bool wait = false;                     ///< Each picture waits for the screen, so that none is torn.
	bool light = true;                     ///< Light that is thrown back by land and houses, as fine as `glow` says.
	bool meter = false;                    ///< Pictures per second in the corner.
	bool operator==(const Display &) const = default;
};
/** How texts are written: see style.h. */
struct Style {
	enum class Units : uint8_t { Metric, Imperial, COUNT } units = Units::Metric;
	enum class Days : uint8_t { DayMonth, MonthDay, Numbers, YearFirst, COUNT } days = Days::DayMonth; ///< "3 Mar 1925", "Mar 3, 1925", "03-03-1925", "1925-03-03".
	enum class Groups : uint8_t { Comma, Dot, Space, COUNT } groups = Groups::Comma; ///< "1,250.5", "1.250,5", "1 250.5".
	std::string sign = "$";                ///< Of money.
	bool behind = false;                   ///< "1,250 kr"
	int32_t rate = 100;                    ///< So much of this money is shown for 100 dollars, 1 to MOST_RATE. Only shown: the rules always count in dollars, so that players with different money see the same game.
	static constexpr int32_t MOST_RATE = 1000000;
	bool operator==(const Style &) const = default;
};

/** How a tool was set, under a name of the player. See Docs/bars.md, "Own favourites". */
struct Favourite {
	int32_t window = 0;                    ///< The tool: a Window.
	uint32_t about = 0;                    ///< Which button of the bar, as in Ask::about.
	int32_t tab = 0;
	std::vector<int32_t> filter;
	std::string name;                      ///< 1 to 40 letters.
	bool operator==(const Favourite &) const = default;
};
/** An achievement that the player has reached: see medals.h. */
struct Medal {
	int32_t what = 0, level = 0;           ///< A number of Feats(), and 1 bronze, 2 silver, 3 gold.
	int32_t year = 0;                      ///< In the game, and with which company.
	std::string company;
	bool operator==(const Medal &) const = default;
};
inline constexpr size_t FAVOURITES = 12;   ///< For each tool.

struct Taste {
	static constexpr int LOUDEST = 10;
	bool music = true;
	int32_t music_loud = 5;                ///< From 0 to LOUDEST.
	std::vector<int32_t> own;              ///< Only these of rv::Songs(), in order. Empty: all. For MusicWish::own.
	int32_t all_loud = 10;                 ///< Of all sounds together, the music not.
	std::array<int32_t, size_t(rv::SoundGroup::COUNT)> loud{10, 10, 10, 10, 10}; ///< Of each group of sounds.
	int32_t save_every = 10;               ///< Minutes between saving by itself. 0: only when a game is left. For GameLoop::Likes().
	int32_t save_slots = 3;                ///< So many of those are kept, 1 to 10.
	bool dark = false;                     ///< The evening colours of the windows. Light paper is usual.
	bool clear = false;                    ///< Colours with patterns for who is colour-blind: see ClearAt() of wash.h.
	int32_t size = 100;                    ///< Of all windows and their texts, in per cent: one of SIZES. The bars at the edges stay as they are.
	static constexpr int32_t SIZES[] = {80, 90, 100, 110, 125, 150};
	std::array<See, size_t(Thing::COUNT)> see{};
	Wash wash = Wash::None;                ///< Not kept: a game begins with the land as it is.
	bool near_mouse = true;                ///< While building, trees and houses near the mouse fade by themselves.
	std::array<bool, size_t(Tag::COUNT)> tags{true, true, true, true, true, true};
	bool mute = false;                     ///< No music for a moment: the song goes on, and the volume is kept.
	int32_t song = -1;                     ///< What plays now, for the window. The game fills these three in with Fill() of music.h. Not kept.
	int32_t second = 0;                    ///< Of that song.
	bool paused = false;
	MusicFrom from = MusicFrom::Riverfold;  ///< Whose songs play.
	std::map<std::string, std::array<std::string, 2>> keys; ///< Only other keys than usual: see TextOfKeys() of keys.h to keep them.
	std::shared_ptr<const rv::Language> tongue; ///< For a search in the words that the player reads. Null: English. The game fills it in. Not kept.
	std::shared_ptr<const OwnState> mine;  ///< The player's own songs, from OwnMusic::State() in own_music.h. Not kept.
	std::shared_ptr<const struct Album> kept; ///< Designs and faces for other games, from ReadKept() of kept.h. Not a choice, so not in the text of likes.h.
	std::vector<Favourite> favourites;     ///< In the order in which they were made.
	NewOrders orders;
	Steering steering;
	Display display;
	Style style;
	bool frames = true;                    ///< Windows open where they were: see frames.h.
	bool keep_tool = true;                 ///< A tool stays in the hand after something was built. Otherwise it is put away: see Bench in bars.h.
	bool year_books = true;                ///< At New Year the books of the company open by themselves: see notes.h.
	int32_t tip_wait = 350;                ///< Thousandths of a second that the mouse rests before a tip comes: one of TIP_WAITS.
	static constexpr int32_t TIP_WAITS[] = {0, 350, 700, 1500};
	bool first_line = true;                ///< One sentence above the build bars says what comes next, until the first line earns money: see first.h.
	bool news_runs = true;                 ///< Small news runs by at the lower edge. Otherwise each line stands there for a moment: see ticker.h.
	int32_t lessons = 0;                   ///< Those that the player has finished: a bit for each Lesson.
	std::vector<Medal> medals;             ///< Achievements. They stay when everything else is put back as usual.
	bool outline = true;                   ///< What lies under the mouse gets a soft outline: see select.h.
	bool makers = false;                   ///< Tools for makers: the console and the inspector. See makers.h.
	bool operator==(const Taste &) const = default;
};

/** What a player learns in a world that was made for it: see lessons.h. None: the help for the first line in a game of one's own. */
enum class Lesson : uint8_t { None, Bus, Freight, Railway, Signals, Ship, Aircraft, COUNT };

/** How a player looks at a window. Equal questions about an equal world give equal answers. */
struct Ask {
	Window window = Window::None;
	uint8_t company = 1, player = 0;       ///< Who looks. All commands are made for them.
	uint32_t about = 0;                    ///< The vehicle, depot, town... that the window is about. 0: none, or all.
	uint32_t other = 0;                    ///< A second thing, such as the train that new wagons go into.
	uint8_t kind = 0;                      ///< What sort of thing `about` is, where numbers alone are not clear. For vehicles: Kind in vehicles.h.
	int32_t tab = 0;                       ///< The page of the window.
	int32_t from = 0, count = 24;          ///< Which rows of the long list: the game changes these when the wheel turns.
	int32_t sort = 0;                      ///< The number of the column. 0: as the window likes best.
	bool down = false;                     ///< The highest first.
	std::string find;                      ///< Only rows with these letters.
	std::vector<int32_t> filter;           ///< Choices of the filter buttons. Each window says what they mean.
	std::vector<uint64_t> picked;          ///< Rows or cells that the player has chosen, by key. In order.
	std::array<int64_t, 2> prices{-1, -1}; ///< Whole line: what the cheap and the flat way cost, in cents. -1: not known. The tool fills them in.
	Vec2 eye;                              ///< Where the camera looks, for "the nearest first". The game fills it in before each Make. Not a reason to draw again.
	bool host = true;                      ///< May use commands that only the host may give (rv::ForHost). False for guests in multiplayer.
	std::shared_ptr<const Taste> taste;    ///< For the settings: the game fills it in before each Make. Null: nothing about sound and colours is shown.
	int32_t Filter(size_t i) const { return i < this->filter.size() ? this->filter[i] : 0; } ///< 0: no choice.
	Ask With(size_t i, int32_t value) const { Ask a = *this; if (a.filter.size() <= i) a.filter.resize(i + 1); a.filter[i] = value; a.from = 0; return a; }
};

/** The meaning of a colour. The game chooses the colour itself: Dim is soft, Title a head, Warning gold. */
enum class Tone : uint8_t { Normal, Dim, Title, Good, Bad, Warning, Company, COUNT };
/** What a number is, for sorting, bars and graphs. The text is always there already, so nobody has to use this. */
enum class Measure : uint8_t { None, Count, Money, Percent, Speed, Metres, Tonnes, Days, Years, Seconds, COUNT }; ///< Money in cents, Speed in km/h.

/** To move the camera. */
struct Look {
	Vec2 p;
	double far = 500;                      ///< Metres from there.
	uint32_t follow = 0;                   ///< Go on with this vehicle, until the player moves the camera. 0: stay there.
	uint8_t kind = 0;                      ///< Of that vehicle, as in Ask.
	bool drive = false;                    ///< Not beside it, but in the place of its driver.
};

/** What a camera looks at. */
struct Subject {
	uint8_t kind = 0;                      ///< Of the vehicle, as in Ask. 0: a place.
	uint32_t id = 0;
	Vec2 p;                                ///< Of the place.
	double far = 200;                      ///< Metres from there.
};
/** How it moves. */
enum class Way : uint8_t { Round, Still, Beside, Behind, Above, Ride, COUNT }; ///< Ride: from its front. The last four are for vehicles.
/** A picture to take. The game writes the file. */
struct Shoot {
	enum class What : uint8_t { Screen, Clean, Map, COUNT } what = What::Clean; ///< Screen: with the windows. Clean: without them, and without names and marks. Map: the whole land from above, see TilesOf in camera.h.
	int32_t times = 1;                     ///< So many times as wide and as high as the screen.
	double metres = 4;                     ///< Of a Map: for each point of the picture.
};

/** Something for the game to write to a file of the player. */
struct Keep {
	enum class What : uint8_t { AddOnList, Scenario, Design, Face, Land, COUNT } what = What::AddOnList; ///< Scenario: save this game (Pack) among the scenarios. There is no text then. Design: what lies beside a line, see tools.h; without text it is thrown away. Face: the same for a face, see kept.h. Land: LandPicture() of heights.h as a file, without a text here.
	std::string name, text;
};

/** What the signs of the main menu do, and some buttons of the window Game: the numbers of ARvPlayer::PressSheet. */
enum class Start : int32_t { Continue = 0, New = 1, Choices = 2, SaveAndQuit = 3, Back = 4, Quit = 5, Saves = 6, Together = 7, Leave = 8, Languages = 10, Credits = 13, Scores = 16, Help = 17, Tales = 18, Lessons = 19, Finds = 20, Agree = 21, Medals = 23,
	/* Only in the window Game, while one is played. */
	Menu = 9, Console = 14, Inspect = 15, Save = 24 };

/** What a click does. All of it, in this order. */
struct Act {
	std::vector<rv::Command> commands;     ///< When one is refused, tell its message, and do nothing more.
	bool each = false;                     ///< The commands have nothing to do with each other: when one is refused, go on with the next. Tell the first message.
	std::string done;                      ///< To tell when all went well and the last result had no message of its own. May be empty.
	std::optional<Ask> go;                 ///< The window looks like this now, or another window opens.
	rv::SafeFunction<std::vector<rv::Command>(uint32_t)> with_new; ///< When all went well: these commands too, made with the id of the last result. A new point goes into the orders this way.
	bool calm = false;                     ///< When all goes well, don't tell what the results say: the player is still busy with more of the same. What went wrong is always told.
	bool about_new = false;                ///< Put the id of the last result in go->about: for what was just made.
	bool quiet = false;                    ///< A brush: do not tell when it is refused. The preview shows why.
	std::optional<Look> look;
	bool close = false;
	Window put_away = Window::None;        ///< When all went well and this tool is in the hand, it goes away: its work is done.
	rv::SafeFunction<std::string()> run;      ///< For playing together, which is not a command. Call it first, on the thread of the game. A text is what went wrong: tell it, and do nothing more.
	std::optional<Keep> keep;              ///< After the commands.
	std::optional<Shoot> shoot;
	std::optional<Taste> taste;            ///< The player likes this from now on. At once: a slider can be heard while it moves.
	bool next_song = false;                ///< Jukebox::Skip(). These three: Carry() of music.h does them.
	bool last_song = false;                ///< Jukebox::Back().
	std::optional<bool> pause_song;        ///< Jukebox::Pause().
	std::optional<rv::MapChoices> map;     ///< The land of the next game: put it in Shelf::map, and draw its picture again. See start.h.
	bool start = false;                    ///< Begin the next game: GameLoop::New(NextWorld(...)).
	bool open_music = false;               ///< Show OwnMusic::Folder() in the file window of the computer.
	enum class Reports : uint8_t { No, Folder, Write, Drop, COUNT } reports = Reports::No; ///< BlackBox: show its folder, Report(), or Drop(report). Afterwards fill the shelf again.
	std::string report;
	std::string copy;                      ///< Put this on the clipboard of the computer.
	std::string web;                       ///< Show this page in the browser of the computer. It begins with https://.
	struct Show { Window bar = Window::None; uint32_t item = 0; }; ///< A build bar, and the BarItem on it. 0: only the bar.
	std::optional<Show> show;              ///< Open this bar, and put a soft light around that button for some seconds: see Pointer() in help.h.
	std::optional<Start> start_at;         ///< What a sign of the main menu does: the game itself does it.
	bool frames_back = false;              ///< Frames::Clear(), and put the open windows where they usually are.
	bool Nothing() const { return !this->frames_back && !this->start_at && !this->show && this->copy.empty() && this->web.empty() && this->commands.empty() && !this->go && !this->look && !this->close && !this->run && !this->keep && !this->taste && !this->shoot && !this->next_song && !this->last_song && !this->pause_song && !this->open_music && this->reports == Reports::No && !this->map && !this->start; }
};

/** What must be asked before a button can do its work. */
enum class Need : uint8_t {
	Nothing,
	Text,        ///< Given::text. `text` is what stands there now.
	Number,      ///< Given::number, from least to most in steps. `number` is what it is now. For Money in cents.
	Pick,        ///< Given::number is the `value` of one of the options.
	Sure,        ///< Yes or no: `question`. Only yes goes on.
	Place,       ///< Given::place: a click on the map.
	Vehicle,     ///< Given::id: a click on a vehicle, or on a row of a list of vehicles. When `number` is not 0, only of that kind (Kind in vehicles.h). When there are `options`, show them as well: the value of one is an id.
	Station,     ///< Given::id: a click on a station.
	Area,        ///< Given::area: 3 to 60 corners, each a click on the map. A double click or a click on the first one ends it.
	Key,         ///< Given::text is the code of a key, from Keyboard::Catch() of keys.h. `text` is that of now. Escape: nothing happens.
	File,        ///< Given::text is all that is in a file that the player chooses. `text` says which: "txt" or "png". With files.h the player picks one from a folder; READY opens that folder.
	COUNT
};
struct Option { int64_t value = 0; const char *icon = ""; std::string text{}; bool enabled = true; std::string why{}; bool now = false; int32_t colour = -1; }; ///< Now: what it is at this moment. Colour: a number in the palette for companies.
struct Input {
	Need need = Need::Nothing;
	std::string question;                  ///< Above the field, or what to click on.
	std::string text;
	int64_t number = 0, least = 0, most = 0, step = 1;
	Measure measure = Measure::None;
	std::string unit{};                    ///< Another one than that of `measure`, such as " mph", chosen by the player. `number` and its limits are in this unit then. TextOf() of style.h writes it all.
	Style style{};
	std::vector<Option> options;
	bool filled = false;                   ///< For Text: it may not be empty.
};
struct Given { std::string text; int64_t number = 0; Vec2 place; uint32_t id = 0; std::vector<Vec2> area{}; };

/** How a button looks. The game may show all of them as Normal. */
enum class Shape : uint8_t {
	Normal,
	Main,        ///< What most players want here.
	Danger,      ///< It takes something away.
	Tab,         ///< One of the pages of the window. Tabs stand together in the first part.
	Slider,      ///< For Need::Number: a bar with a value.
	Arrows,      ///< For Need::Pick: the option of now between two arrows.
	Field,       ///< For Need::Text: a field to write in.
	COUNT
};
struct Button {
	int32_t id = 0;                        ///< Stable, and unique in its window. In a row: unique in that row.
	const char *icon = "";                 ///< Name of an art::Icon, or empty.
	const char *badge = "";                ///< Name of an art::Badge, or empty.
	std::string text;                      ///< On the button. May be empty when there is an icon.
	std::string tip;                       ///< What it does.
	bool enabled = true;
	std::string why;                       ///< When it is not enabled: the reason. Show it below the tip.
	bool pressed = false;                  ///< It is on, or it is the page that is shown.
	Shape shape = Shape::Normal;
	Act act;
	Input input;                           ///< When it needs something, `act` is empty and `then` makes it.
	rv::SafeFunction<Act(const Given &)> then;
	const char *picture = "";              ///< Name of a picture (rvart/choice.h), for a choice in a small window. Large, with the text below it. While there is none of that name, show the icon large.
	std::string key;                       ///< The key that does the same, to be written small in the corner: "Shift + X". May be empty.
	bool handy = false;                    ///< Of a tool: also at the bottom of the screen while it is in the hand. See HandyPage().
	Act Do(const Given &given = {}) const { return this->then ? this->then(given) : this->act; }
};

/** A portrait, for DrawFace of the models. */
struct Face { std::array<uint8_t, rv::FACE_PARTS> parts{}; std::array<uint8_t, 2> colours{}; };
/** A vehicle in the colours of its company, for ride.h. Model: a number of the rules. Toy: as the toy world dresses it. */
struct Ride { rv::Good kind{}; int32_t model = 0; std::array<uint8_t, 2> colours{}; bool toy = false; };
struct Cell {
	std::string text;
	const char *icon = "";                 ///< Before the text.
	Tone tone = Tone::Normal;
	uint8_t company = 0;                   ///< For Tone::Company, and for icons with an accent.
	int32_t colour = -1;                   ///< A spot in this colour of the palette for companies. -1: none.
	double number = 0;
	Measure measure = Measure::None;       ///< Not None: put it at the right side of its column.
	std::optional<Face> face;
	std::optional<Ride> ride;              ///< In a table before the text, in place of the icon. In facts large above all of them.
	double share = -1;                     ///< 0 to 1: a bar behind or below the text. Below 0: none.
	std::string tip;
	bool exact = false;                    ///< The same in every language: a title, or words that a licence asks for. `text` is never translated.
	uint64_t key = 0;                      ///< In a strip: what it is.
	bool picked = false;
	bool gap = false;                      ///< In a strip: a place between two things, where the picked ones can go. Small, or shown when something is dragged there.
	int32_t length = 0;                    ///< In a strip: how long the thing is, in decimetres, to draw wagons to scale. 0: as the text.
	std::optional<Act> act;                ///< A click on this cell. None: the click is for the row.
	int32_t rgb = -1;                      ///< A spot in exactly this colour, 0xRRGGBB, for legends. -1: none.
	bool picture = false;                  ///< Draw the picture of story page `key` here: Tale().pages.at(key).picture, a PNG. As wide as it fits.
};
struct Row {
	uint64_t key = 0;                      ///< Stable, so that the choice and the place in the list survive.
	std::vector<Cell> cells;               ///< One for each column. In a strip: as many as you like.
	std::vector<Button> buttons;           ///< At the right side, or when the pointer is on it.
	bool picked = false;
	int32_t depth = 0;                     ///< In a tree: how far to the right it begins.
	std::optional<Act> act;                ///< A click on the row.
};
struct Column {
	int32_t id = 0;                        ///< For Ask::sort. 0: cannot be sorted.
	std::string title, tip;
	std::string widest;                    ///< The longest text to expect, to measure its width.
	bool grows = false;                    ///< It gets the room that is left.
	bool right = false;                    ///< Numbers: at the right side.
	int32_t sorted = 0;                    ///< 1: this column decides, upwards. -1: downwards.
	std::optional<Act> act;                ///< A click on its title: sort, or the other way round.
};
struct Line { std::string name; Tone tone = Tone::Normal; uint8_t company = 0; std::vector<double> values; bool picked = false; int32_t colour = -1; }; ///< A value that is not a number (NaN) leaves a hole. Picked: the line that the player looks at, thicker and on top. Colour: one of the palette for companies, for lines that belong to no company.

/** A picture that comes with the window. The first pixel is the one at the top on the left; 0xAARRGGBB. */
struct Image { int32_t wide = 0, high = 0; std::vector<uint32_t> pixels; uint64_t key = 0; }; ///< Another picture has another key.
/** A name on such a picture, such as that of a town on a map: below a dot at x and y, from 0 to 1. Not translated. */
struct MapLabel { double x = 0, y = 0; std::string text; };

/** A piece of a window. They stand below each other. */
struct Part {
	enum class Kind : uint8_t {
		Text,      ///< `rows` with one cell each: sentences, to be broken where they are too long.
		Facts,     ///< `rows` with two cells: what, and how much.
		Buttons,   ///< `buttons` beside each other, on a new line when there is no room.
		Table,     ///< `columns` and `rows`. A part of a long list: rows `from` to `from` + rows.size() of `total`.
		Strip,     ///< `rows` of things beside each other, such as the wagons of trains. The first cell of each row is its title.
		Graph,     ///< `lines`: all have as many values, one for each of `along`.
		Book,      ///< An open book with two pages: `title` in the letters of the logo at the left, `empty` at the right. `buttons`: in the lower corners, to turn the page. Rows go on in the next page; one with `depth` 1 begins it.
		           ///< One cell: a paragraph, a portrait, or with `picture` a photo of `subject` with its caption. Two: a date and what happened, or with a Measure a name and a number.
		Medals,    ///< `rows`: a medal each. First cell: its icon and name, `share` of the next step, and `key` 0 none, 1 bronze, 2 silver, 3 gold. Second cell: what stands below it.
		View,      ///< The land through a camera of its own: `subject` and `way`. A Chaser of camera.h moves it. With an `image`: that picture and no camera, as high as its shape asks for.
		COUNT
	} kind = Kind::Text;
	std::string title;                     ///< May be empty.
	std::vector<Column> columns;
	std::vector<Row> rows;
	std::vector<Button> buttons;           ///< For the other kinds: beside the title.
	int32_t from = 0, total = 0;
	std::string empty;                     ///< What to say when there are no rows.
	std::vector<Line> lines;
	std::vector<std::string> along;        ///< Below the graph. Empty texts: nothing there.
	Measure measure = Measure::None;       ///< Of the values.
	bool bars = false;                     ///< Bars instead of lines.
	Subject subject;
	Way way = Way::Round;
	std::shared_ptr<const Image> image;    ///< For Buttons: one picture for each of them, beside each other.
	std::vector<MapLabel> marks;              ///< On the image of a View. The first ones matter most: one that would lie over another is left out.
	enum class Side : uint8_t { Whole, Left, Right } side = Side::Whole; ///< Parts at the left and at the right stand beside each other, in a wide window.
	uint8_t faded = 0;                     ///< A photo in a Book: 0 in colour, 1 grey, 2 brown with lines, as the newspaper of its time.
	const char *picture = "";              ///< Of a Text: a picture (rvart/choice.h), large at the left side of the sentences.
};

struct Sheet {
	std::string title;
	const char *icon = "";
	uint8_t company = 0;                   ///< Whose it is, for a band in its colour. 0: nobody's.
	bool gone = false;                     ///< What it was about no longer exists: close it, or go to `back`.
	std::optional<Ask> back;               ///< The window before it. None: only close.
	std::optional<Ask> help;               ///< The page of help about it, for the question mark in its title. Finish() fills it in.
	bool row = false;                      ///< A build bar: all its buttons as icons beside each other, as wide as they are together. The title says what the one below the mouse is.
	std::vector<Button> pages;             ///< The windows that belong together, for a strip of icons at its side: see PagesOf() in follow.h. A click opens one in the same place, also when the window is pinned.
	std::vector<Part> parts;
	int32_t from = 0;                      ///< Ask::from as it really is, when the list became shorter. Put it in your Ask.
	std::optional<Ask> is;                 ///< The window has found what it is about: put this in the place of your Ask, so that it stays with it.
	uint64_t stamp = 0;                    ///< Changes when something that can be seen changes. Draw again only then.
};

/* ---------------------------------------------------------------- For the game */

Sheet Make(const rv::World &world, const Ask &ask); ///< Any window. On a world that stands still: between two steps, or on a copy. An unknown window is `gone`.
Sheet Finish(Sheet sheet, const Ask &ask); ///< The way of writing that the player chose, the question mark, and the stamp: for a window that did not come from Make.
/** Changes only when the window would change. It is as quick as Make, because it is made of the same: when you want the sheet anyway, compare Sheet::stamp instead. */
uint64_t Stamp(const rv::World &world, const Ask &ask);
bool Slow(Window window);                  ///< Can take more than a millisecond in a large game: make it on a worker, some times in a second.

/* ---------------------------------------------------------------- For who makes a window */

/** Each group of windows gives a list of these. windows.cpp puts the lists together. */
struct Maker { Window window; const char *name; Sheet (*make)(const rv::World &, const Ask &); bool slow = false; };

std::string Cash(int64_t cents);           ///< "$ 1,250", "- $ 30"
std::string Count(int64_t number);         ///< "12,500"
std::string Percent(double share);         ///< 0.5: "50%"
std::string Date(int32_t day);             ///< "3 Mar 1925", for a narrow column.
std::string Clock(int64_t ticks);          ///< Real time at normal speed: "1:05"
std::string Lower(const std::string &text);
bool Found(const std::string &text, const std::string &find); ///< Without a difference between A and a. Nothing to find: always.
const char *IconOf(rv::Cargo cargo);
std::string CargoText(int64_t much, rv::Cargo cargo); ///< "12 tonnes of coal", "3 passengers"
std::string NameOf(rv::Cargo cargo);       ///< With a capital, for the beginning of a line. NOTHING: empty.

Cell Say(std::string text, Tone tone = Tone::Normal);
Cell Number(double number, Measure measure, Tone tone = Tone::Normal); ///< With its text.
Row Fact(std::string what, Cell much);
Row Sentence(std::string text, Tone tone = Tone::Normal);
Button Press(int32_t id, const char *icon, std::string text, std::string tip, Act act);
Button Press(int32_t id, const char *icon, std::string text, std::string tip, Input input, rv::SafeFunction<Act(const Given &)> then);
Button &Grey(Button &button, const std::string &why); ///< Not enabled when there is a reason.
inline Button Grey(Button &&button, const std::string &why) { Grey(button, why); return std::move(button); }
Act Send(const Ask &ask, std::vector<rv::Command> commands, std::string done = {});
Act Go(Ask ask);
template <class Command> rv::Command By(const Ask &ask, Command what) { return {ask.player, std::move(what), ask.company}; }

/** For a long list. Fill `items` with what passes the filter, give for each column a number or a text to sort by, and it chooses the rows. */
struct Item { uint64_t key; double number = 0; std::string text; };
/** Sorts, corrects Ask::from, and leaves the items that can be seen. Equal ones stand in the order of their keys. */
void Choose(std::vector<Item> &items, const Ask &ask, bool down, Part &part);
/** The titles, with what a click on them does. */
Column Title(const Ask &ask, int32_t id, std::string title, std::string widest, bool right = false, bool grows = false, std::string tip = {});
Button Choice(int32_t id, const Ask &ask, size_t filter, const char *icon, std::string text, std::string tip, std::vector<Option> options); ///< A menu for one number of Ask::filter.
Button Search(int32_t id, const Ask &ask, const std::string &what); ///< A field for Ask::find.
bool Picked(const Ask &ask, uint64_t key);
Ask Pick(Ask ask, uint64_t key);           ///< Chosen, or no longer chosen.
uint64_t DigestOf(const Sheet &sheet);
std::string Json(const Sheet &sheet);      ///< All that can be seen, for the tools that draw windows without the game.

} // namespace rvui
