// Riverfold: stories and rivals written by players, in a small language of their own. See Docs/scripts.md.
//
// A script knows only whole numbers, texts and lists, and only the words of this game. It cannot reach files, the time or the
// line to other computers. Each call has a limit on its work, so it always ends. Every computer in a game works it out by itself.
#pragma once
#include "rv/archive.h"
#include "rv/math.h"
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace rv {

enum class ScriptKind : uint8_t { Story, Rival, COUNT };

/** What can happen. A script says `on start`, and so on. New ones only at the end. */
enum class Event : uint8_t { Start, Day, Month, Year, Button, Done, Failed, Joins, Think, Built, GaveUp, Closed, COUNT };
struct EventSpec { const char *name, *gives, *help; int kinds; }; ///< Kinds: 1 stories, 2 rivals, 3 both.
const EventSpec &SpecOf(Event event);

/** What a list can hold. */
struct Atom {
	bool text = false;
	int64_t number = 0;
	std::string words;
	bool operator==(const Atom &) const = default;
	template <class S, class A> static void Fields(S &s, A &a) { a(s.text, s.number, s.words); }
};
struct Value {
	bool many = false;
	Atom one;
	std::vector<Atom> list;
	Value() = default;
	Value(int64_t n) { this->one.number = n; }
	Value(std::string t) { this->one.text = true; this->one.words = std::move(t); }
	Value(std::vector<Atom> l) : many(true), list(std::move(l)) {}
	bool operator==(const Value &) const = default;
	template <class S, class A> static void Fields(S &s, A &a) { a(s.many, s.one, s.list); }
};

/** Everything that a script can ask or do. The names, parameters and explanations are in script.cpp. */
enum class Word : uint8_t {
	/* Of the language. */
	Count, Add, Has, Least, Most, Size, Root, Random, Pick, Money,
	/* Of the world, for everybody. */
	Year, MonthNow, Today, Date, Companies, Towns, Industries, Name, People, Distance, Makes, Taken, CargosOf, Takes, Opinion, Cash, Loan, Worth, Performance, Computer, Log,
	/* For stories. */
	Goal, DropGoal, Have, Page, News, Give, Win, Lose, Production,
	/* For rivals. */
	Me, CallMe, Ideas, IdeaKind, IdeaCargo, IdeaFrom, IdeaTo, IdeaLength, IdeaCost, IdeaProfit, Choose, Lines, LineKind, LineCargo, LineFrom, LineTo, LineProfit, LineVehicles, BuyFor, CloseLine, Borrow, Repay, CanSpend,
	COUNT
};
/** Its parameters as in a script: `amount cargo="" days=0`. Without = one is always needed. A name with [] is a list, $ a text, and * anything. */
struct WordSpec { const char *name, *parameters, *help; int kinds; int work; };
const WordSpec &SpecOf(Word word);

struct ScriptProblem { int line = 0; std::string text; };

/** A text that was understood. Never changes. */
struct Program {
	struct Node {
		enum class Type : uint8_t {
			Number, Text, Local, Keep, List, Item, Not, Minus, Plus, Less, Times, Over, Rest, Same, Other, Below, Above, AtMost, AtLeast, And, Or, Own, World,
			SetLocal, SetKeep, SetItem, SetKeepItem, If, While, For, Break, Next, Return, Block,
		} type = Type::Number;
		int line = 0;
		int64_t number = 0;               ///< Or which local, keep, function or word.
		std::string text;
		std::vector<int32_t> parts;       ///< -1: nothing.
	};
	struct Function { std::string name; int line = 0, parameters = 0, locals = 0; int32_t body = -1; };
	ScriptKind kind = ScriptKind::Story;
	std::string key, name, maker, about;
	int32_t version = 1;
	std::vector<Node> nodes;
	std::vector<Function> functions;
	std::vector<std::pair<std::string, Value>> keeps; ///< With what they are at the start.
	std::map<Event, int> events;          ///< Which function.
};
using ProgramPtr = std::shared_ptr<const Program>;

std::vector<std::string> LinesOf(const std::string &text); ///< For PutScript. Tabs become spaces.
/** Null when something is wrong. */
ProgramPtr ReadScript(const std::vector<std::string> &lines, std::vector<ScriptProblem> &problems);

/** The world behind the words. False: it does not work, and out says why. */
using Teller = std::function<bool(Word word, const std::vector<Value> &given, Value &out, std::string &why)>;

struct Script {
	static constexpr int64_t WORK = 20000;         ///< In one call.
	static constexpr int64_t MOST = 1000000000000000; ///< The largest number.
	static constexpr size_t LINES = 3000, LETTERS = 100000, LIST = 1000, TEXT = 2000, WAITING = 100, KEEPS = 250000, FAULTS = 20, NOTES = 50;
	struct Waiting { Event event = Event::Start; std::vector<int64_t> about; template <class S, class A> static void Fields(S &s, A &a) { a(s.event, s.about); } };
	struct Note { int32_t day = 0, line = 0; std::string text; template <class S, class A> static void Fields(S &s, A &a) { a(s.day, s.line, s.text); } };
	uint32_t id = 0;
	std::vector<std::string> lines;
	std::vector<Value> keeps;
	std::vector<Waiting> waiting;
	Random random;
	uint8_t company = 0;              ///< Of a rival. 0: it waits for a company.
	bool off = false;                 ///< By the host, or after too many faults.
	int32_t faults = 0;
	std::vector<Note> notes;          ///< What it wrote with log(), and its faults. For makers.
	std::vector<uint32_t> pages;      ///< Those that it made and that somebody still reads.
	ProgramPtr program;               ///< From the lines.

	/** How much room something takes among what a script keeps: its letters, and 4 for each thing. All together may take KEEPS. A text of LETTERS never begins with more. */
	static size_t RoomOf(const Atom &a) { return 4 + a.words.size(); }
	static size_t RoomOf(const Value &v) { size_t n = RoomOf(v.one); for (const Atom &a : v.list) n += RoomOf(a); return n; }
	size_t Room() const { size_t n = 0; for (const Value &v : this->keeps) n += RoomOf(v); return n; }
	/** Puts the text in, and begins from the start. */
	bool Read(std::vector<std::string> text, std::vector<ScriptProblem> &problems);
	void Restart();
	bool Hears(Event event) const { return this->program && this->program->events.contains(event); }
	void Happens(Event event, std::vector<int64_t> about = {}); ///< It is told later, in its turn.
	/** Lets it do something now. False: there was a fault, which is in the notes. */
	bool Call(Event event, const std::vector<int64_t> &about, const Teller &ask, int32_t day, int64_t *work = nullptr);
	void Write(int32_t day, int32_t line, const std::string &text);
	bool Healthy() const;
	template <class S, class A> static void Fields(S &s, A &a) { a(s.id, s.lines, s.keeps, s.waiting, s.random.state, s.company, s.off, s.faults, s.notes, s.pages); }
};

struct Scripts {
	static constexpr size_t MOST = 16;
	std::map<uint32_t, Script> all;
	uint32_t next = 1, turn = 0;      ///< Turn: the one that was told something the last time.
	int32_t day = 0;                  ///< Of the calendar, when they heard of a day the last time.
	bool Loaded();                    ///< Reads the texts again. False: something is wrong.
	Script *Of(uint8_t company);      ///< The one that leads this rival, or null.
	void Tell(ScriptKind kind, Event event, const std::vector<int64_t> &about = {});
	template <class S, class A> static void Fields(S &s, A &a) { a(s.all, s.next, s.turn, s.day); }
};

/* ---------------------------------------------------------------- Commands, only for the host */

struct PutScript { std::vector<std::string> lines; uint32_t id = 0; template <class S, class A> static void Fields(S &s, A &a) { a(s.lines, s.id); } }; ///< Id 0: a new one. Otherwise a new text for this one, which begins again.
struct DropScript { uint32_t id = 0; template <class S, class A> static void Fields(S &s, A &a) { a(s.id); } };
struct StopScript { uint32_t id = 0; bool stop = true; template <class S, class A> static void Fields(S &s, A &a) { a(s.id, s.stop); } }; ///< Or lets it go on, also after faults.
using ScriptCommand = std::variant<PutScript, DropScript, StopScript>;

} // namespace rv
