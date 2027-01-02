// Riverfold: windows about the game itself: settings, what is here, stories, rivals, add-ons and languages. See Docs/windows.md.
#pragma once
#include "rv/addon.h"
#include "rv/language.h"
#include "rvui/company.h"

namespace rvui {

/* ---------------------------------------------------------------- In a game */

Sheet MakeSettings(const rv::World &world, const Ask &ask); ///< All settings. Ask::tab: SettingsTab. The first tab is what the player likes, from Ask::taste. Ask::find looks through all tabs.
/** One place on the land. Make the Ask with HereAt. */
Sheet MakeHere(const rv::World &world, const Ask &ask);
Ask HereAt(Ask ask, Vec2 p);

Sheet MakeStory(const rv::World &world, const Ask &ask);    ///< Goals, scores and pages of the scenario.
Sheet MakePage(const rv::World &world, const Ask &ask);     ///< One page. Ask::about: which one, 0: the first that is open. The picture is Tale().pages.at(Cell::key).picture, a PNG.
Sheet MakeScripts(const rv::World &world, const Ask &ask);  ///< Stories and rivals that players wrote. Ask::other: the notes of one of them.
Sheet MakeRivals(const rv::World &world, const Ask &ask);   ///< Companies of the computer: what they do, and their settings.
Sheet MakeScenario(const rv::World &world, const Ask &ask); ///< The editor. Ask::tab: ScenarioTab.
Sheet MakeGoalMaker(const rv::World &world, const Ask &ask); ///< Ask::about: a goal.
Sheet MakePageMaker(const rv::World &world, const Ask &ask); ///< Ask::about: a page.
Sheet MakeCreative(const rv::World &world, const Ask &ask); ///< Money, year, disasters. Ask::about: an industry.
Sheet MakeUsedAddOns(const rv::World &world, const Ask &ask); ///< The add-ons of the game that runs. They cannot change any more.

/** You: music, sounds and colours, of this player alone. Without Ask::taste there is no such tab, and 0 shows Game. */
enum class SettingsTab : int32_t { You, Game, Money, Land, Towns, Roads, Trains, Others, Rivals, COUNT };
enum class ScenarioTab : int32_t { Story, Goals, Pages, Begin, COUNT };

const std::vector<Maker> &GameWindows();

/* ---------------------------------------------------------------- Without a world, in the main menu */

rv::MapChoices UsualMap();                 ///< The land of a new game when nobody chose another: as MapChoices begins, with names of real places.

/** What this computer has, and how the next game begins. The game keeps it. */
struct Shelf {
	rv::Settings settings;                 ///< For NewGame.
	rv::TownRules towns;
	std::vector<std::string> addons;       ///< The text of each addon.txt that was found.
	std::vector<rv::Preset> presets;
	std::vector<rv::Language> languages;   ///< Without English.
	rv::MapChoices map = UsualMap();       ///< The land of the next game: the window NewGame.
	std::shared_ptr<const struct Sketch> sketch; ///< Its picture, when that is ready: see start.h.
	std::shared_ptr<const struct Image> lands; ///< A small picture of each of Lands(), from DrawLands() of start.h.
	std::vector<std::string> reports;      ///< BlackBox::Reports().
	double memory = 0;                     ///< Gigabytes that this computer has. 0: not known.
	std::vector<Best> best;                ///< Results of all games that ended on this computer, for Window::Scores.
	Best last;                             ///< The one of now, when a game ended since the start.
	bool menu = false;                     ///< No game is played behind it: its windows are pages of each other.
	bool stopped = false;                  ///< The last time did not end well: open Window::Reports over the menu once.
};
/** Settings, AddOns and Languages. In a game too for Languages. */
Sheet Make(const Shelf &shelf, const Ask &ask);
/** Commands from that sheet go here and not to a world. False: it is not for the shelf. */
bool Do(Shelf &shelf, const rv::Command &command);
/** What the player chose in the window of add-ons: for UseAddOns(). In its order. */
std::vector<rv::UsedAddOn> ChosenOf(const Shelf &shelf, const Ask &ask);
Ask Chosen(const Shelf &shelf, Ask ask, const rv::Preset &preset); ///< To begin with what the player had the last time.
rv::Preset PresetOf(const Shelf &shelf, const Ask &ask, std::string name);
/** Ask::about of the window of languages: 0 English, or one more than the place in Shelf::languages. */
Sheet MakeLanguages(const Shelf &shelf, const Ask &ask);
Sheet MakeCredits(const Ask &ask);                     ///< In credits.cpp. Tabs: the game, music, sounds, and TermsPage to read again.
Sheet MakeReports(const Shelf &shelf, const Ask &ask); ///< In black_box.cpp.
Sheet MakeScores(const Shelf &shelf, const Ask &ask);  ///< In compare.cpp.

} // namespace rvui
