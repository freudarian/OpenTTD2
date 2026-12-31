// Riverfold: the console for makers: a panel that drops over the upper part of the screen, with what the game tells and a line to type in. See Docs/makers.md.
//
//     one for each player:   Console console;  console.version = "Riverfold, version 32";
//     a key (Deed::Console): console.open = !console.open;        // Only when Taste::makers is on. The game goes on behind it.
//     while it is open:      letters to Put(), the arrows, Page Up and Page Down to Press();
//     Enter:                 const std::string line = console.Enter();
//                            Act act = console.Run(world, ask, line);   // On a world that stands still. Then carry out the act, as of a button.
//     whatever is told:      console.Tell(Voice::Warning, text);  and now and then console.Watch(world);
//     to draw:               ConsolePage(console, look, kit)
//     when `logs` is on:     add Fresh() to the file, a few times in a second at most.
// No command changes the world, except what goes to a server: see `server`.
#pragma once
#include "rvui/page.h"
#include <deque>

namespace rvui {

/** Who speaks, for the colour. */
enum class Voice : uint8_t { Answer, Typed, Game, Good, Warning, Fault, Chat, COUNT };

class Console {
public:
	struct Line { std::string text; Voice voice = Voice::Answer; };
	enum class Key : uint8_t { Earlier, Later, PageUp, PageDown, Oldest, Newest, Finish, COUNT }; ///< Finish: the rest of the word, as Tab.
	static constexpr size_t MOST = 2000, PAST = 100, LONGEST = 1000, UNSAVED = 1 << 20; ///< Lines, lines that were typed, bytes of a line, and bytes that wait for the file.

	bool open = false;
	bool logs = false;                     ///< Everything also goes to a file.
	std::string version;
	/** What stands behind "server", or the password of its managers: Together::ToServer. Run() puts it into Act::run. */
	rv::SafeFunction<std::string(const std::string &line, bool password)> server;
	rv::SafeFunction<std::vector<std::string>()> players; ///< One line for each. Nothing: a game alone.

	void Tell(Voice voice, const std::string &text);
	void Watch(const rv::World &world);    ///< What stories and rivals of makers noted since the last time.
	void Put(char32_t letter);             ///< 8 takes one back.
	void Press(Key key);
	std::string Enter();                   ///< What was typed. It is shown, and kept for the arrows.
	Act Run(const rv::World &world, const Ask &ask, const std::string &line);
	std::string Fresh();                   ///< Of what goes to the file: all since the last time.

	const std::deque<Line> &Lines() const { return this->lines; }
	const std::string &Typed() const { return this->field.text; }
	bool Secret() const { return this->secret; } ///< The next line is a password. It is shown as dots, and never told, kept or written.
	size_t Up() const { return this->up; } ///< So many of the newest lines are below the panel.
	size_t page = 10;                      ///< Lines in the panel: ConsolePage says it.
	uint64_t stamp = 0;                    ///< Changes with everything that can be seen.

	struct Command { const char *word, *use, *help; };
	static const std::vector<Command> &Commands();
	/** The words of a line. What stands between " and " is one. */
	static std::vector<std::string> Words(const std::string &line);

private:
	std::deque<Line> lines;
	std::deque<std::string> past;
	std::map<uint32_t, std::vector<std::string>> noted;
	bool watched = false;
	struct Typing { std::string text; } field;
	bool secret = false;
	std::string draft;                     ///< What was typed before the arrows.
	size_t at = 0, up = 0;                 ///< At: so many lines back in the past. 0: a new one.
	std::string unsaved;
	void Say(const std::string &text, Voice voice = Voice::Answer) { this->Tell(voice, text); }
	void Usage(const Command &c) { this->Say(std::string("Use it like this: ") + c.use, Voice::Warning); }
};

/** The panel. look.wide and look.tall: how large it is, in units. */
Page ConsolePage(Console &console, const PageLook &look, Kit &kit);

} // namespace rvui
