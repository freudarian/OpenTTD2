// Riverfold: scenarios: goals, a story in pages, a table of scores, and the sandbox. See Docs/scenarios.md.
#pragma once
#include "rv/economy.h"
#include <set>

namespace rv {

/** What a company has to do. New ones only at the end. */
enum class GoalKind : uint8_t {
	Carry,    ///< So much cargo, of one kind or all, from a place to a place, or from and to anywhere.
	Connect,  ///< So much in both directions between two places.
	Value,    ///< The company is worth so much, in cents.
	Cash,     ///< It has so much money of its own: without the loan, in cents.
	People,   ///< So many people live in a town, or on the whole map.
	Rating,   ///< Its performance, from 0 to 1,000.
	COUNT
};
struct Goal {
	uint32_t id = 0;
	GoalKind kind = GoalKind::Carry;
	int64_t amount = 0;
	Cargo cargo = NOTHING;   ///< NOTHING: all kinds.
	Party from, to;          ///< None: anywhere. People: `to` is the town.
	int32_t until = 0;       ///< The first day of the calendar when it is too late. 0: there is always time.
	bool must = true;        ///< Needed to win. When it fails the scenario is lost.
	bool again = false;      ///< Never done: it gives points for each `amount`.
	bool waits = false;      ///< Not there until a button brings it.
	int32_t points = 0;
	int64_t reward = 0;      ///< Cents.
	std::string text;        ///< In the words of the maker. Empty: see Story::TextOf.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.id, s.kind, s.amount); a.OrNone(s.cargo, NOTHING); a(s.from, s.to, s.until, s.must, s.again, s.waits, s.points, s.reward, s.text); }
};

struct PageButton {
	std::string text;
	uint32_t page = 0;       ///< Opens this page next. 0: only closes this one.
	uint32_t goal = 0;       ///< Brings this goal. 0: none.
	int64_t money = 0;       ///< Cents, also less than 0. A company that cannot pay can't press it.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.text, s.page, s.goal, s.money); }
};
/** One page of the story. Each company sees it once. */
struct StoryPage {
	enum class When : uint8_t { Start, Day, Done, Failed, Won, Lost, Called, COUNT }; ///< Done, Failed: a goal. Called: only by a button.
	uint32_t id = 0;
	std::string title;
	std::vector<std::string> text;    ///< Paragraphs.
	std::vector<uint8_t> picture;     ///< A PNG, or empty.
	When when = When::Start;
	uint32_t goal = 0;
	int32_t day = 0;                  ///< Of the calendar.
	bool look = false;                ///< The camera goes to x, y.
	int32_t x = 0, y = 0;             ///< Millimetres.
	std::vector<PageButton> buttons;  ///< Without any there is only one to close it.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.id, s.title, s.text, s.picture, s.when, s.goal, s.day, s.look, s.x, s.y, s.buttons); }
};
/** What somebody with so many points is called. */
struct Rank { int32_t points = 0; std::string name; template <class S, class A> static void Fields(S &s, A &a) { a(s.points, s.name); } };

/* ---------------------------------------------------------------- Commands, only for the host, but for PressButton */

struct SetStory { std::string title, maker; std::vector<std::string> about; std::vector<Rank> ranks; template <class S, class A> static void Fields(S &s, A &a) { a(s.title, s.maker, s.about, s.ranks); } };
struct PutGoal { Goal goal; bool drop = false; template <class S, class A> static void Fields(S &s, A &a) { a(s.goal, s.drop); } }; ///< Id 0: a new one.
struct PutPage { StoryPage page; bool drop = false; template <class S, class A> static void Fields(S &s, A &a) { a(s.page, s.drop); } }; ///< Id 0: a new one.
/** Makes the world as it is now the start of a scenario. Then save it: that file is the scenario. */
struct BeginStory {
	int32_t year = 1925;     ///< It begins on 1 January.
	bool clean = true;       ///< No companies, vehicles, stations and tracks. Roads and canals stay, for everybody. Otherwise each company keeps everything, with new books and the money of a new company.
	struct Rule { Setting setting = Setting::Creative; int32_t value = 0; template <class S, class A> static void Fields(S &s, A &a) { a(s.setting, s.value); } };
	std::vector<Rule> rules; ///< Also those that cannot change during a game. Not the climate.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.year, s.clean); a(s.rules); }
};
struct PressButton { uint32_t page = 0; uint8_t button = 0; template <class S, class A> static void Fields(S &s, A &a) { a(s.page, s.button); } }; ///< On a page that is open. Without buttons, 0 closes it.
/** Playing without the rules. The game remembers that it was used. */
struct Sandbox {
	enum class What : uint8_t {
		Money,       ///< The company gets `value` cents, or loses them.
		Year,        ///< The calendar goes to 1 January of the year `value`.
		Production,  ///< Industry `id` makes `value` thousandths of the normal amount.
		NoCrashes,   ///< With `value` 1 vehicles pass through each other.
		RemoveAll,   ///< With `value` 1 everybody can remove what belongs to others.
		Disaster,    ///< One of the kind `value` happens now.
		Play,        ///< The player goes on with company `id`. With `value` 0 nobody plays it any more, and its computer goes on.
		COUNT
	} what = What::Money;
	uint32_t id = 0;
	int64_t value = 0;
	template <class S, class A> static void Fields(S &s, A &a) { a(s.what, s.id, s.value); }
};
using StoryCommand = std::variant<SetStory, PutGoal, PutPage, BeginStory, PressButton, Sandbox>;

/* ---------------------------------------------------------------- State */

struct Progress {
	enum class State : uint8_t { Open, Done, Failed, COUNT } state = State::Open;
	int64_t have = 0, back = 0;       ///< Back: in the other direction, for Connect.
	int32_t day = 0;                  ///< Of the calendar, when it was done or failed.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.state, s.have, s.back, s.day); }
};
/** How it goes for one company. */
struct Career {
	enum class End : uint8_t { Playing, Won, Lost, COUNT } end = End::Playing;
	int32_t day = 0;
	std::map<uint32_t, Progress> goals; ///< Those that it has.
	std::vector<uint32_t> shown;      ///< All pages that it ever saw.
	std::vector<uint32_t> open;       ///< Pages that nobody has closed yet, the first one in front.
	template <class S, class A> static void Fields(S &s, A &a) { a(s.end, s.day, s.goals, s.shown, s.open); }
};
/** One line of the table of a scenario. */
struct Standing { uint8_t company = 0; std::string name; int64_t points = 0; int done = 0; Career::End end = Career::End::Playing; std::string rank; };

class Story {
public:
	std::string title, maker;
	std::vector<std::string> about;
	std::vector<Rank> ranks;          ///< The lowest first.
	std::map<uint32_t, Goal> goals;
	std::map<uint32_t, StoryPage> pages;
	uint32_t next = 1;                ///< One row of numbers for goals and pages.
	bool begun = false;               ///< Before that it is being made, and nothing is counted.
	std::map<uint8_t, Career> careers;
	/* The sandbox. */
	bool used = false;                ///< Results must say so.
	bool no_crashes = false, remove_all = false;

	Answer Do(uint8_t company, const SetStory &c);
	Answer Do(uint8_t company, const PutGoal &c, const Economy &economy, const std::vector<TownSpot> &towns);
	Answer Do(uint8_t company, const PutPage &c);
	Answer Do(uint8_t company, const PressButton &c, Economy &economy);
	void Begin();                     ///< Everything starts to count.
	void Count(const Handed &load);
	void Day(Economy &economy, const std::vector<TownSpot> &towns, const Outside &outside); ///< Once in each day of the money clock.

	/** Null when this company does not have this goal. */
	const Progress *Of(uint8_t company, uint32_t goal) const;
	/* For scripts. Company 0: everybody. */
	void GiveGoal(uint8_t company, uint32_t goal);
	void Open(uint8_t company, uint32_t page);
	bool End(uint8_t company, bool won, Economy &economy); ///< False: it has ended already.
	struct Ended { uint8_t company = 0; uint32_t goal = 0; bool done = false; };
	std::vector<Ended> ended;         ///< Goals, since a script heard of them. Empty between two steps.
	int64_t PointsOf(uint8_t company) const;
	std::vector<Standing> Table(const Economy &economy) const; ///< The best first.
	std::string TextOf(const Goal &goal, const Economy &economy, const std::vector<TownSpot> &towns) const; ///< One sentence.

	bool Healthy() const;
	uint64_t Digest() const { Hasher h; h(*this); return h.hash; }
	template <class S, class A> static void Fields(S &s, A &a) { a(s.title, s.maker, s.about, s.ranks, s.goals, s.pages, s.next, s.begun, s.careers, s.used, s.no_crashes, s.remove_all); }

	static constexpr size_t MOST_PICTURE = 300000; ///< Bytes.

private:
	void Show(Career &career, uint32_t page) const;
	void Give(Career &career, uint32_t goal) const;
	void Finish(uint8_t company, Career &career, const Goal &goal, Progress &progress, bool done, Economy &economy, const std::vector<TownSpot> &towns);
};

} // namespace rv
