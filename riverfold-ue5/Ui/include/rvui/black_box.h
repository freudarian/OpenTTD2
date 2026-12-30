// Riverfold: what happened before the game stopped, in a file on this computer. Nothing is ever sent: the player can give the file to somebody. See Docs/reports.md.
#pragma once
#include "rv/world.h"
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <vector>

namespace rvui {

/**
 * While the game runs, each line goes to a small file at once, so that it is there whatever happens next. A game that ends well takes the file away.
 * One that is still there at the next start becomes a report. For the thread of the game, except Crash().
 */
class BlackBox {
public:
	static constexpr size_t MOST_REPORTS = 10;         ///< Older ones are removed.
	static constexpr uintmax_t PIECE = 192 * 1024;     ///< Bytes. The file has two pieces at most, and the older one is dropped.

	/** @param about Lines about the program and the computer, without names. An empty folder, or one where nobody can write: then nothing happens at all. */
	BlackBox(std::filesystem::path folder, std::vector<std::string> about);
	~BlackBox() = default;                             ///< Not Goodbye(): only who knows that all went well says that.
	BlackBox(const BlackBox &) = delete;
	BlackBox &operator=(const BlackBox &) = delete;

	void Note(const std::string &what);                ///< One line, with the seconds since the start before it.
	void Before(const rv::Command &command);           ///< Before it runs, because it may be the last one.
	void Refused(const std::string &why);              ///< The command before this was refused.
	void Goodbye();                                    ///< All is well. Later notes begin a new file.
	std::string Report();                              ///< A report now, because the player wants one. Its name, or empty.
	/** From the handler of a crash, on any thread: writes and nothing else. No memory is asked for. */
	static void Crash(const std::filesystem::path::value_type *file, const char *text) noexcept;
	const std::filesystem::path &File() const { return this->file; } ///< For Crash(). Empty: there is none.

	const std::string &Stopped() const { return this->stopped; } ///< The report about the last time, when that did not end well. Empty: it did.
	std::vector<std::string> Reports() const;          ///< Names of all reports, the newest first.
	bool Drop(const std::string &report);
	const std::filesystem::path &Folder() const { return this->folder; }

private:
	void Open();
	void Line(const std::string &text);
	void Missing();                                    ///< Whether the rules asked for something that was not there: such a game goes on, but it can be wrong in silence.
	std::string Collect(const std::filesystem::path &from, const char *why);
	std::filesystem::path folder;
	std::vector<std::string> about;
	std::string stopped;
	std::filesystem::path file;                        ///< The one that is written to.
	std::ofstream out;
	uintmax_t written = 0;
	int64_t began = 0;
	uint32_t missed_shown = 0;                         ///< rv::Missed(), as last written.
};

/** "BuildStation 00a3...": the kind, and the bytes as they go to other computers. Long ones are cut off. */
std::string LineOf(const rv::Command &command);
/** From such a line. Nothing: it was cut off, or it is no command. To play a report again. */
std::optional<rv::Command> CommandOf(const std::string &line);
/** Without any folder of this computer, because it can have a name in it. Only what lies below the folder of the game or the engine stays: "C:\Users\Ann\Riverfold\Saved" becomes "...\Riverfold\Saved". */
std::string WithoutPaths(const std::string &text);
std::string WithoutUser(std::string text); ///< Only the name of who uses the computer, and of an employer.

} // namespace rvui
